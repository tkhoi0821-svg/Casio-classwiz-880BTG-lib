// CasioPng - see CasioPng.h.   Author: GrayKazu
#include "CasioPng.h"
#include "CasioST75256.h"

struct CasioPng::Sink { int kind; CasioST75256* lcd; int16_t x0, y0; uint8_t darkest; };

static const uint16_t LBASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t  LEXT[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DBASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t  DEXT[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static const uint8_t  CLORDER[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};

CasioPng::~CasioPng() { freeBuffers(); }
void CasioPng::freeBuffers() {
  free(_win); free(_cur); free(_prev); free(_luma); free(_alpha);
  _win = _cur = _prev = _luma = _alpha = nullptr;
}
const char* CasioPng::errorName(Result r) {
  static const char* n[] = {"ok", "not a PNG", "unsupported PNG (interlaced?)", "damaged data", "out of memory", "too large"};
  return (unsigned)r < 6 ? n[r] : "?";
}

// ---- bit reader over the IDAT chunks ----
int CasioPng::getByte() {
  for (;;) {
    if (_s.chunkLeft) { if (_s.p >= _s.end) return -1; _s.chunkLeft--; return *_s.p++; }
    if (!_s.inIdat || _s.end - _s.p < 12) return -1;
    _s.p += 4;                                                   // CRC of the chunk just read (not checked)
    uint32_t len = ((uint32_t)_s.p[0] << 24) | ((uint32_t)_s.p[1] << 16) | ((uint32_t)_s.p[2] << 8) | _s.p[3];
    if (memcmp(_s.p + 4, "IDAT", 4)) { _s.inIdat = false; return -1; }
    _s.p += 8;
    size_t avail = (size_t)(_s.end - _s.p); _s.chunkLeft = len > avail ? (uint32_t)avail : len;
  }
}
int CasioPng::bits(int n) {
  while (_bitcnt < n) {
    int b = getByte();
    if (b < 0) { _eof = true; b = 0; }
    _bitbuf |= (uint32_t)b << _bitcnt; _bitcnt += 8;
  }
  int v = (int)(_bitbuf & ((1u << n) - 1)); _bitbuf >>= n; _bitcnt -= n;
  return v;
}

// ---- canonical Huffman (counts per length + symbols in code order) ----
void CasioPng::buildHuff(Huff& h, const uint8_t* lens, int n) {
  uint16_t offs[17];
  memset(h.count, 0, sizeof(h.count));
  for (int i = 0; i < n; i++) h.count[lens[i]]++;
  h.count[0] = 0;
  offs[1] = 0;
  for (int i = 1; i < 16; i++) offs[i + 1] = offs[i] + h.count[i];
  for (int i = 0; i < n; i++) if (lens[i]) h.sym[offs[lens[i]]++] = (uint16_t)i;
}
int CasioPng::decodeSym(const Huff& h) {
  int sum = 0, cur = 0, len = 0;
  do {
    cur = (cur << 1) + bits(1); len++;
    if (len > 15) return -1;
    sum += h.count[len]; cur -= h.count[len];
  } while (cur >= 0);
  return h.sym[sum + cur];
}

void CasioPng::emit(uint8_t b) {
  _win[_wp] = b; _wp = (_wp + 1) & 0x7FFF;
  if (_y >= _h) return;                                          // data after the last row: ignore
  _cur[_pos++] = b;
  if (_pos == _rowBytes + 1) endRow();
}

bool CasioPng::inflateAll() {
  int cmf = getByte(), flg = getByte();
  if (cmf < 0 || flg < 0 || (cmf & 15) != 8 || ((cmf << 8) | flg) % 31 || (flg & 0x20)) return false;
  static Huff fixedL, fixedD; static bool fixedReady = false;     // identical for everyone: built once
  if (!fixedReady) {
    uint8_t l[288]; int i = 0;
    for (; i < 144; i++) l[i] = 8;
    for (; i < 256; i++) l[i] = 9;
    for (; i < 280; i++) l[i] = 7;
    for (; i < 288; i++) l[i] = 8;
    buildHuff(fixedL, l, 288);
    uint8_t d[30]; for (i = 0; i < 30; i++) d[i] = 5; buildHuff(fixedD, d, 30);
    fixedReady = true;
  }
  for (;;) {
    int fin = bits(1), type = bits(2);
    if (type == 0) {
      _bitbuf = 0; _bitcnt = 0;
      int a = getByte(), b = getByte(), c = getByte(), d = getByte();
      if (a < 0 || b < 0 || c < 0 || d < 0) return false;
      int len = a | (b << 8), nlen = c | (d << 8);
      if ((len ^ 0xFFFF) != nlen) return false;
      for (int i = 0; i < len; i++) { int x = getByte(); if (x < 0) return false; emit((uint8_t)x); if (_failed) return false; }
    } else if (type == 1 || type == 2) {
      Huff dynL, dynD; const Huff* L = &fixedL; const Huff* D = &fixedD;
      if (type == 2) {
        int hlit = bits(5) + 257, hdist = bits(5) + 1, hclen = bits(4) + 4;
        if (hlit > 286 || hdist > 30) return false;
        uint8_t cl[19]; memset(cl, 0, sizeof(cl));
        for (int i = 0; i < hclen; i++) cl[CLORDER[i]] = (uint8_t)bits(3);
        Huff c; buildHuff(c, cl, 19);
        uint8_t lens[320]; int n = 0;
        while (n < hlit + hdist) {
          int s = decodeSym(c); if (s < 0 || _eof) return false;
          if (s < 16) lens[n++] = (uint8_t)s;
          else {
            int rep, val = 0;
            if (s == 16) { if (!n) return false; val = lens[n - 1]; rep = 3 + bits(2); }
            else if (s == 17) rep = 3 + bits(3); else rep = 11 + bits(7);
            if (n + rep > hlit + hdist) return false;
            while (rep--) lens[n++] = (uint8_t)val;
          }
        }
        buildHuff(dynL, lens, hlit); buildHuff(dynD, lens + hlit, hdist); L = &dynL; D = &dynD;
      }
      for (;;) {
        int s = decodeSym(*L);
        if (s < 0 || _eof) return false;
        if (s < 256) emit((uint8_t)s);
        else if (s == 256) break;
        else {
          s -= 257; if (s >= 29) return false;
          int len = LBASE[s] + bits(LEXT[s]);
          int ds = decodeSym(*D); if (ds < 0 || ds >= 30) return false;
          int dist = DBASE[ds] + bits(DEXT[ds]);
          for (int k = 0; k < len; k++) emit(_win[(_wp - dist) & 0x7FFF]);
        }
        if (_failed) return false;
        if (_y >= _h) return true;                                // all rows done
      }
    } else return false;
    if (fin || _y >= _h) return true;
    if (_eof) return false;
  }
}

// ---- one finished scanline: unfilter, to luma + alpha, hand to the sink ----
void CasioPng::endRow() {
  uint8_t ft = _cur[0]; uint8_t* x = _cur + 1; const uint8_t* up = _prev + 1; uint32_t n = _rowBytes, bpp = _bpp;
  switch (ft) {
    case 0: break;
    case 1: for (uint32_t i = bpp; i < n; i++) x[i] = (uint8_t)(x[i] + x[i - bpp]); break;
    case 2: for (uint32_t i = 0; i < n; i++) x[i] = (uint8_t)(x[i] + up[i]); break;
    case 3: for (uint32_t i = 0; i < n; i++) x[i] = (uint8_t)(x[i] + (((i >= bpp ? x[i - bpp] : 0) + up[i]) >> 1)); break;
    case 4:
      for (uint32_t i = 0; i < n; i++) {
        int a = i >= bpp ? x[i - bpp] : 0, b = up[i], c = i >= bpp ? up[i - bpp] : 0;
        int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
        x[i] = (uint8_t)(x[i] + ((pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c)));
      }
      break;
    default: _failed = true; return;
  }
  const uint32_t w = _w; const uint8_t d = _depth;
  for (uint32_t i = 0; i < w; i++) {
    uint8_t l = 0, a = 255;
    switch (_ctype) {
      case 0: {
        uint16_t v; uint8_t full8;
        if (d == 16) { v = (uint16_t)((x[2 * i] << 8) | x[2 * i + 1]); full8 = x[2 * i]; }
        else if (d == 8) { v = x[i]; full8 = x[i]; }
        else { uint32_t bi = i * d; uint8_t m = (uint8_t)((1 << d) - 1); v = (x[bi >> 3] >> (8 - d - (bi & 7))) & m; full8 = (uint8_t)(v * 255 / m); }
        l = full8; if (_hasKey && v == _keyG) a = 0;
        break; }
      case 2: {
        uint8_t r, g, b; uint16_t R, G, B;
        if (d == 16) { const uint8_t* p = x + 6 * i; r = p[0]; g = p[2]; b = p[4]; R = (uint16_t)((p[0] << 8) | p[1]); G = (uint16_t)((p[2] << 8) | p[3]); B = (uint16_t)((p[4] << 8) | p[5]); }
        else { const uint8_t* p = x + 3 * i; r = p[0]; g = p[1]; b = p[2]; R = r; G = g; B = b; }
        l = (uint8_t)((77 * r + 150 * g + 29 * b) >> 8);
        if (_hasKey && R == _keyR && G == _keyGc && B == _keyB) a = 0;
        break; }
      case 3: {
        uint8_t idx;
        if (d == 8) idx = x[i]; else { uint32_t bi = i * d; idx = (x[bi >> 3] >> (8 - d - (bi & 7))) & ((1 << d) - 1); }
        l = _pal[idx]; a = _palA[idx];
        break; }
      case 4: { const uint8_t* p = x + (d == 16 ? 4 : 2) * i; l = p[0]; a = p[d == 16 ? 2 : 1]; break; }
      case 6: {
        const uint8_t* p = x + (d == 16 ? 8 : 4) * i; int s = d == 16 ? 2 : 1;
        l = (uint8_t)((77 * p[0] + 150 * p[s] + 29 * p[2 * s]) >> 8); a = p[3 * s];
        break; }
    }
    _luma[i] = l; _alpha[i] = a;
  }
  if (_sink->kind == 0) {
    for (uint32_t i = 0; i < w; i++) { uint8_t a = _alpha[i]; if (a != 255) _luma[i] = (uint8_t)((_luma[i] * a + _bg * (255 - a) + 127) / 255); }
    _j.grayRow((uint16_t)_y, _luma);
  } else {
    int yy = _sink->y0 + (int)_y;
    if (yy >= 0 && yy < _sink->lcd->height()) {
      for (uint32_t i = 0; i < w; i++) {
        if (!_alpha[i]) continue;
        int dark = 255 - _luma[i];
        _sink->lcd->blendPixel((int16_t)(_sink->x0 + (int)i), (int16_t)yy, (uint8_t)((dark * _sink->darkest + 127) / 255), _alpha[i]);
      }
    }
  }
  uint8_t* t = _cur; _cur = _prev; _prev = t;
  _y++; _pos = 0;
}

// ---- chunk walk + setup + run ----
CasioPng::Result CasioPng::run(const uint8_t* png, size_t len, Sink* sink) {
  static const uint8_t SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (!png || len < 8 + 25 || memcmp(png, SIG, 8)) return ERR_FORMAT;
  const uint8_t* p = png + 8; const uint8_t* end = png + len;
  bool gotHdr = false; _hasKey = false; uint32_t idatLen = 0;
  memset(_pal, 0, sizeof(_pal)); memset(_palA, 255, sizeof(_palA));
  uint8_t palN = 0; bool havePal = false;
  auto be32 = [](const uint8_t* q) { return ((uint32_t)q[0] << 24) | ((uint32_t)q[1] << 16) | ((uint32_t)q[2] << 8) | q[3]; };
  for (;;) {
    if (end - p < 12) return ERR_FORMAT;
    uint32_t cl = be32(p); const uint8_t* ty = p + 4; const uint8_t* body = p + 8;
    if (cl > (size_t)(end - body)) { if (memcmp(ty, "IDAT", 4)) return ERR_DATA; }
    if (!memcmp(ty, "IHDR", 4)) {
      if (cl < 13) return ERR_FORMAT;
      _w = be32(body); _h = be32(body + 4); _depth = body[8]; _ctype = body[9];
      if (body[10] != 0 || body[11] != 0) return ERR_UNSUPPORTED;
      if (body[12] != 0) return ERR_UNSUPPORTED;                  // interlaced
      if (!_w || !_h || _w > 65535 || _h > 65535) return ERR_SIZE;
      bool ok = false;
      switch (_ctype) {
        case 0: ok = _depth == 1 || _depth == 2 || _depth == 4 || _depth == 8 || _depth == 16; break;
        case 2: case 4: case 6: ok = _depth == 8 || _depth == 16; break;
        case 3: ok = _depth == 1 || _depth == 2 || _depth == 4 || _depth == 8; break;
      }
      if (!ok) return ERR_FORMAT;
      gotHdr = true;
    } else if (!gotHdr) return ERR_FORMAT;
    else if (!memcmp(ty, "PLTE", 4)) {
      uint32_t n = cl / 3; if (n > 256) n = 256;
      for (uint32_t i = 0; i < n; i++) _pal[i] = (uint8_t)((77 * body[3 * i] + 150 * body[3 * i + 1] + 29 * body[3 * i + 2]) >> 8);
      palN = (uint8_t)(n ? n - 1 : 0); havePal = n > 0;
    } else if (!memcmp(ty, "tRNS", 4)) {
      if (_ctype == 3) { for (uint32_t i = 0; i < cl && i < 256; i++) _palA[i] = body[i]; }
      else if (_ctype == 0 && cl >= 2) { _hasKey = true; _keyG = (uint16_t)((body[0] << 8) | body[1]); }
      else if (_ctype == 2 && cl >= 6) { _hasKey = true; _keyR = (uint16_t)((body[0] << 8) | body[1]); _keyGc = (uint16_t)((body[2] << 8) | body[3]); _keyB = (uint16_t)((body[4] << 8) | body[5]); }
    } else if (!memcmp(ty, "IDAT", 4)) { idatLen = cl; break; }
    else if (!memcmp(ty, "IEND", 4)) return ERR_FORMAT;
    p = body + cl + 4; if (p > end) return ERR_FORMAT;
  }
  (void)palN;
  if (_ctype == 3 && !havePal) return ERR_FORMAT;
  uint32_t ch = _ctype == 0 ? 1 : _ctype == 2 ? 3 : _ctype == 3 ? 1 : _ctype == 4 ? 2 : 4;
  uint32_t bitsPerPixel = ch * _depth; _bpp = (uint8_t)(bitsPerPixel >= 8 ? bitsPerPixel / 8 : 1);
  _rowBytes = (_w * bitsPerPixel + 7) / 8;
  if (_rowBytes > (1u << 20)) return ERR_SIZE;
  if (sink->kind == 0) { CasioJpeg::Result r = _j.grayBegin((uint16_t)_w, (uint16_t)_h); if (r != CasioJpeg::OK) return r == CasioJpeg::ERR_MEMORY ? ERR_MEMORY : ERR_SIZE; }
  freeBuffers();
  _win = (uint8_t*)malloc(32768); _cur = (uint8_t*)malloc(_rowBytes + 2); _prev = (uint8_t*)malloc(_rowBytes + 2);
  _luma = (uint8_t*)malloc(_w); _alpha = (uint8_t*)malloc(_w);
  if (!_win || !_cur || !_prev || !_luma || !_alpha) { freeBuffers(); return ERR_MEMORY; }
  memset(_win, 0, 32768); memset(_prev, 0, _rowBytes + 2); memset(_cur, 0, _rowBytes + 2);
  _wp = 0; _pos = 0; _y = 0; _failed = false; _eof = false; _bitbuf = 0; _bitcnt = 0; _sink = sink;
  size_t avail = (size_t)(end - (p + 8));
  _s.p = p + 8; _s.end = end; _s.chunkLeft = idatLen > avail ? (uint32_t)avail : idatLen; _s.inIdat = true;
  bool ok = inflateAll();
  Result r = (ok && !_failed && _y == _h) ? OK : ERR_DATA;
  freeBuffers(); _sink = nullptr;
  return r;
}

CasioPng::Result CasioPng::info(const uint8_t* png, size_t len, uint32_t* w, uint32_t* h) {
  static const uint8_t SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (!png || len < 33 || memcmp(png, SIG, 8) || memcmp(png + 12, "IHDR", 4)) return ERR_FORMAT;
  uint32_t ww = ((uint32_t)png[16] << 24) | ((uint32_t)png[17] << 16) | ((uint32_t)png[18] << 8) | png[19];
  uint32_t hh = ((uint32_t)png[20] << 24) | ((uint32_t)png[21] << 16) | ((uint32_t)png[22] << 8) | png[23];
  if (w) *w = ww;
  if (h) *h = hh;
  _w = ww; _h = hh;
  return OK;
}
CasioPng::Result CasioPng::decode(const uint8_t* png, size_t len, uint8_t* out) {
  if (!out) return ERR_FORMAT;
  Sink s = {0, nullptr, 0, 0, 3};
  Result r = run(png, len, &s);
  if (r != OK) return r;
  return _j.grayEnd(out) == CasioJpeg::OK ? OK : ERR_MEMORY;
}
CasioPng::Result CasioPng::show(CasioST75256& lcd, const uint8_t* png, size_t len) {
  static uint8_t frame[CasioJpeg::FRAME_BYTES];
  Result r = decode(png, len, frame);
  if (r == OK) lcd.blitFrame2bpp(frame);
  return r;
}
CasioPng::Result CasioPng::drawAt(CasioST75256& lcd, int16_t x, int16_t y, const uint8_t* png, size_t len, uint8_t darkest) {
  Sink s = {1, &lcd, x, y, (uint8_t)(darkest > 3 ? 3 : darkest)};
  return run(png, len, &s);
}
