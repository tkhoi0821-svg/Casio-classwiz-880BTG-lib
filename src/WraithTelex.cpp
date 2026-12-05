#include "WraithTelex.h"
#include <string.h>

// forms: 0 a, 1 a-breve, 2 a-circ, 3 e, 4 e-circ, 5 i, 6 o, 7 o-circ, 8 o-horn, 9 u, 10 u-horn, 11 y;  tones: 0 none, 1 sac, 2 huyen, 3 hoi, 4 nga, 5 nang
static const uint16_t VOW[2][12][6] = {
  {{0x0061,0x00E1,0x00E0,0x1EA3,0x00E3,0x1EA1},
   {0x0103,0x1EAF,0x1EB1,0x1EB3,0x1EB5,0x1EB7},
   {0x00E2,0x1EA5,0x1EA7,0x1EA9,0x1EAB,0x1EAD},
   {0x0065,0x00E9,0x00E8,0x1EBB,0x1EBD,0x1EB9},
   {0x00EA,0x1EBF,0x1EC1,0x1EC3,0x1EC5,0x1EC7},
   {0x0069,0x00ED,0x00EC,0x1EC9,0x0129,0x1ECB},
   {0x006F,0x00F3,0x00F2,0x1ECF,0x00F5,0x1ECD},
   {0x00F4,0x1ED1,0x1ED3,0x1ED5,0x1ED7,0x1ED9},
   {0x01A1,0x1EDB,0x1EDD,0x1EDF,0x1EE1,0x1EE3},
   {0x0075,0x00FA,0x00F9,0x1EE7,0x0169,0x1EE5},
   {0x01B0,0x1EE9,0x1EEB,0x1EED,0x1EEF,0x1EF1},
   {0x0079,0x00FD,0x1EF3,0x1EF7,0x1EF9,0x1EF5}},
  {{0x0041,0x00C1,0x00C0,0x1EA2,0x00C3,0x1EA0},
   {0x0102,0x1EAE,0x1EB0,0x1EB2,0x1EB4,0x1EB6},
   {0x00C2,0x1EA4,0x1EA6,0x1EA8,0x1EAA,0x1EAC},
   {0x0045,0x00C9,0x00C8,0x1EBA,0x1EBC,0x1EB8},
   {0x00CA,0x1EBE,0x1EC0,0x1EC2,0x1EC4,0x1EC6},
   {0x0049,0x00CD,0x00CC,0x1EC8,0x0128,0x1ECA},
   {0x004F,0x00D3,0x00D2,0x1ECE,0x00D5,0x1ECC},
   {0x00D4,0x1ED0,0x1ED2,0x1ED4,0x1ED6,0x1ED8},
   {0x01A0,0x1EDA,0x1EDC,0x1EDE,0x1EE0,0x1EE2},
   {0x0055,0x00DA,0x00D9,0x1EE6,0x0168,0x1EE4},
   {0x01AF,0x1EE8,0x1EEA,0x1EEC,0x1EEE,0x1EF0},
   {0x0059,0x00DD,0x1EF2,0x1EF6,0x1EF8,0x1EF4}}
};
static const char FORM_B[12]   = {'a','a','a','e','e','i','o','o','o','u','u','y'};
static const uint8_t FORM_M[12] = {0, 2, 1, 0, 1, 0, 0, 1, 3, 0, 3, 0};       // modifier: 1 circumflex, 2 breve, 3 horn
static const char FORM_CODE[12] = {'a','1','2','e','3','i','o','4','5','u','6','y'};

struct Unit { char b; uint8_t mod, tone, up; };                               // b: lowercase letter; mod 4 = stroke (d only)

static int formOf(char b, uint8_t mod) {
  for (int f = 0; f < 12; f++) if (FORM_B[f] == b && FORM_M[f] == mod) return f;
  return -1;
}
static bool isV(const Unit& u) { return u.b == 'a' || u.b == 'e' || u.b == 'i' || u.b == 'o' || u.b == 'u' || u.b == 'y'; }

int WraithTelex::decode(const char* s, uint32_t* cp) {
  uint8_t c = (uint8_t)s[0];
  if (!c) return 0;
  if (c < 0x80) { *cp = c; return 1; }
  if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *cp = ((c & 0x1F) << 6) | (s[1] & 0x3F); return 2; }
  if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) { *cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); return 3; }
  *cp = c; return 1;                                                            // stray byte: treated as a non-letter
}
static bool unitOf(uint32_t cp, Unit* u) {
  if (cp < 0x80) {
    if (cp >= 'a' && cp <= 'z') { *u = {(char)cp, 0, 0, 0}; return true; }
    if (cp >= 'A' && cp <= 'Z') { *u = {(char)(cp + 32), 0, 0, 1}; return true; }
    return false;
  }
  if (cp == 0x111) { *u = {'d', 4, 0, 0}; return true; }
  if (cp == 0x110) { *u = {'d', 4, 0, 1}; return true; }
  for (int up = 0; up < 2; up++) for (int f = 0; f < 12; f++) for (int t = 0; t < 6; t++)
    if (VOW[up][f][t] == cp) { *u = {FORM_B[f], FORM_M[f], (uint8_t)t, (uint8_t)up}; return true; }
  return false;
}
bool WraithTelex::isLetter(uint32_t cp) { Unit u; return unitOf(cp, &u); }

static int putUtf8(char* o, uint32_t cp) {
  if (cp < 0x80) { o[0] = (char)cp; return 1; }
  if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
  o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[2] = (char)(0x80 | (cp & 0x3F)); return 3;
}

size_t WraithTelex::wordStart(const char* text, size_t cursor) {
  size_t p = cursor; int units = 0;
  while (p > 0 && units < 15) {
    size_t q = p - 1; while (q > 0 && ((uint8_t)text[q] & 0xC0) == 0x80) q--;
    uint32_t cp; if (decode(text + q, &cp) == 0 || !isLetter(cp)) break;
    p = q; units++;
  }
  return p;
}

// ---- Vietnamese syllable structure ----
static const char* const ONSETS[] = {"", "b", "c", "ch", "d", "D", "g", "gh", "gi", "h", "k", "kh", "l", "m", "n", "ng", "ngh", "nh", "p", "ph", "qu", "r", "s", "t", "th", "tr", "v", "x"};
static const char* const CODAS[] = {"", "c", "ch", "m", "n", "ng", "nh", "p", "t"};
static const char* const NUCLEI[] = {"a","1","2","e","3","i","o","4","5","u","6","y",
  "ai","ao","au","ay","2u","2y","eo","3u","ia","i3","iu","oa","o1","oe","oi","4i","5i","ua","u2","u3","ui","u4","u5","uy","6a","6i","65","6u","y3","ya",
  "i3u","y3u","oai","oay","oeo","oao","u2y","u4i","65i","65u","uy3","uyu","uya"};
static bool inList(const char* const* l, size_t n, const char* s) { for (size_t i = 0; i < n; i++) if (!strcmp(l[i], s)) return true; return false; }
#define IN(L, s) inList(L, sizeof(L) / sizeof(L[0]), s)

struct Shape { int vs, ve; bool hasVowel; };
static char consChar(const Unit& u) { return (u.b == 'd' && u.mod == 4) ? 'D' : u.b; }

// splits the units into onset / vowel group / coda; false when the letters cannot be (the start of) a Vietnamese syllable
static bool analyze(const Unit* u, int n, Shape* sh, bool strict = true) {
  int vs = -1;
  for (int i = 0; i < n; i++) {
    if (!isV(u[i])) continue;
    if (u[i].b == 'u' && u[i].mod == 0 && i > 0 && u[i - 1].b == 'q') continue;                          // "qu": the u belongs to the onset
    if (u[i].b == 'i' && u[i].mod == 0 && i > 0 && u[i - 1].b == 'g' && i + 1 < n && isV(u[i + 1])) continue;   // "gi" + vowel
    vs = i; break;
  }
  if (vs < 0) {                                                                    // no vowel yet: fine while it still looks like an onset
    sh->vs = sh->ve = n; sh->hasVowel = false;
    return true;
  }
  int ve = vs; while (ve < n && isV(u[ve])) ve++;
  for (int j = ve; j < n; j++) if (isV(u[j])) return false;                         // two vowel groups: not one syllable
  if (!strict) { sh->vs = vs; sh->ve = ve; sh->hasVowel = true; return true; }                // only split into parts (a transformation will fix the letters)
  char on[6], co[6], nu[6]; int k = 0;
  if (vs > 4) return false;
  for (int i = 0; i < vs; i++) on[k++] = consChar(u[i]);
  on[k] = 0; k = 0;
  if (n - ve > 3) return false;
  for (int i = ve; i < n; i++) co[k++] = consChar(u[i]);
  co[k] = 0; k = 0;
  if (ve - vs > 4) return false;
  for (int i = vs; i < ve; i++) { int f = formOf(u[i].b, u[i].mod); if (f < 0) return false; nu[k++] = FORM_CODE[f]; }
  nu[k] = 0;
  if (!IN(ONSETS, on) || !IN(CODAS, co) || !IN(NUCLEI, nu)) return false;
  sh->vs = vs; sh->ve = ve; sh->hasVowel = true;
  return true;
}
static bool toneOk(const Unit* u, int n, const Shape& sh, int tone) {
  if (tone == 0 || tone == 1 || tone == 5 || !sh.hasVowel) return true;
  char co[6]; int k = 0;
  for (int i = sh.ve; i < n && k < 4; i++) co[k++] = consChar(u[i]);
  co[k] = 0;
  return !(!strcmp(co, "c") || !strcmp(co, "ch") || !strcmp(co, "p") || !strcmp(co, "t"));      // stopped endings only take sac / nang
}
static int toneIndex(const Unit* u, const Shape& sh, int n, bool modern) {
  int vs = sh.vs, ve = sh.ve, len = ve - vs;
  if (len <= 0) return -1;
  for (int i = ve - 1; i >= vs; i--) if (u[i].mod != 0) return i;                  // a marked vowel (a-circ, o-horn ...) always carries the tone
  if (len == 1) return vs;
  if (len == 2) {
    char a = u[vs].b, b = u[vs + 1].b; bool coda = ve < n;
    bool pair = (a == 'o' && b == 'a') || (a == 'o' && b == 'e') || (a == 'u' && b == 'y');
    return (pair && (coda || !modern)) ? vs + 1 : vs;      // modern: hòa / khỏe / thủy, classic: hoà / khoẻ / thuỷ; closed syllables: toán, hoạt
  }
  return vs + 1;                                                                    // oai, uyu ...: the middle vowel
}
static int compose(Unit* u, int n, int tone, bool modern, char* out, size_t cap) {
  for (int i = 0; i < n; i++) u[i].tone = 0;
  Shape sh; int ti = -1;
  if (tone && analyze(u, n, &sh) && sh.hasVowel) ti = toneIndex(u, sh, n, modern);
  size_t o = 0;
  for (int i = 0; i < n; i++) {
    uint32_t cp;
    if (u[i].b == 'd' && u[i].mod == 4) cp = u[i].up ? 0x110 : 0x111;
    else if (isV(u[i])) { int f = formOf(u[i].b, u[i].mod); if (f < 0) f = formOf(u[i].b, 0); cp = VOW[u[i].up][f][i == ti ? tone : 0]; }
    else cp = u[i].up ? (uint32_t)(u[i].b - 32) : (uint32_t)u[i].b;
    if (o + 4 >= cap) return -1;
    o += putUtf8(out + o, cp);
  }
  out[o] = 0;
  return (int)o;
}
static bool structOk(const Unit* u, int n, int tone) { Shape sh; return analyze(u, n, &sh) && toneOk(u, n, sh, tone); }

static bool decodeWord(const char* word, size_t wl, Unit* u, int* nOut, int* toneOut) {
  int n = 0, tone = 0;
  for (size_t p = 0; p < wl && n < 15;) {                                            // decode the word, lift the tone off its vowel
    uint32_t cp; int l = WraithTelex::decode(word + p, &cp); if (!l) break;
    Unit x; if (!unitOf(cp, &x)) return false;
    if (x.tone) { tone = x.tone; x.tone = 0; }
    u[n++] = x; p += l;
  }
  if (n >= 15) return false;
  *nOut = n; *toneOut = tone;
  return true;
}
static int applyRules(const char* word, size_t wl, char key, uint8_t opts, char* out, size_t cap) {
  bool kUp = key >= 'A' && key <= 'Z';
  char k = kUp ? (char)(key + 32) : key;
  if (k < 'a' || k > 'z') return -1;
  Unit u[18]; int n = 0, tone = 0; bool modern = (opts & WraithTelex::MODERN_TONE) != 0;
  if (!decodeWord(word, wl, u, &n, &tone)) return -1;
  Unit lit = {k, 0, 0, (uint8_t)kUp};
  Shape sh;
  switch (k) {
    case 'a': case 'e': case 'o': {
      if (n == 0 || u[n - 1].b != k) return -1;
      if (u[n - 1].mod == 0) {                                                       // aa / ee / oo
        u[n - 1].mod = 1;
        if (!structOk(u, n, tone)) return -1;
      } else if (u[n - 1].mod == 1) { u[n - 1].mod = 0; u[n++] = lit; }               // aaa: back to "aa"
      else return -1;
      break;
    }
    case 'w': {
      if (!analyze(u, n, &sh, false)) return -1;
      if (!sh.hasVowel) {                                                            // a lone w becomes u-horn
        if (opts & WraithTelex::NO_INITIAL_W) return -1;
        u[n] = {'u', 3, 0, (uint8_t)kUp}; n++;
        if (!structOk(u, n, tone)) return -1;
        break;
      }
      int pair = -1, t = -1;
      for (int i = sh.vs; i + 1 < sh.ve; i++) if (u[i].b == 'u' && u[i].mod == 0 && u[i + 1].b == 'o' && u[i + 1].mod == 0) { pair = i; break; }
      if (pair >= 0) { u[pair].mod = 3; u[pair + 1].mod = 3; }                      // uow -> u-horn o-horn
      else {
        if (sh.ve - sh.vs == 2 && u[sh.vs].b == 'u' && u[sh.vs].mod == 0 && u[sh.vs + 1].b == 'a' && u[sh.vs + 1].mod == 0) t = sh.vs;   // "ua" + w: mua -> mu-horn a
        else for (int i = sh.ve - 1; i >= sh.vs; i--) if ((u[i].b == 'a' || u[i].b == 'o' || u[i].b == 'u') && u[i].mod == 0) { t = i; break; }
        if (t >= 0) u[t].mod = u[t].b == 'a' ? 2 : 3;
        else {                                                                       // nothing left to mark: a second w undoes the horn / breve and types the w
          bool any = false;
          for (int i = sh.vs; i < sh.ve; i++) if (u[i].mod == 2 || u[i].mod == 3) { u[i].mod = 0; any = true; }
          if (!any || n >= 15) return -1;
          if (n == 1 && u[0].b == 'u') { u[0] = lit; }                               // "ww": back to a plain w
          else u[n++] = lit;
          break;
        }
      }
      if (!structOk(u, n, tone)) return -1;
      break;
    }
    case 'd': {
      if (n != 1 || u[0].b != 'd') return -1;
      if (u[0].mod == 0) u[0].mod = 4;
      else { u[0].mod = 0; u[n++] = lit; }
      break;
    }
    case 's': case 'f': case 'r': case 'x': case 'j': case 'z': {
      if (!analyze(u, n, &sh) || !sh.hasVowel) return -1;
      int t = k == 's' ? 1 : k == 'f' ? 2 : k == 'r' ? 3 : k == 'x' ? 4 : k == 'j' ? 5 : 0;
      if (t == 0) { if (!tone) return -1; tone = 0; }                               // z clears the tone
      else if (t == tone) { tone = 0; if (n >= 15) return -1; u[n++] = lit; }       // same key twice: take the tone off and type the key
      else { if (!toneOk(u, n, sh, t)) return -1; tone = t; }
      break;
    }
    default: return -1;
  }
  return compose(u, n, tone, modern, out, cap);
}

int WraithTelex::apply(const char* word, size_t wl, char key, uint8_t opts, char* out, size_t cap) {
  int r = applyRules(word, wl, key, opts, out, cap);
  if (r >= 0) return r;
  // A plain letter: the word keeps its tone, but the right vowel for it can change once the letter is added
  // (hoa + j -> "họa", then t -> "hoạt"), so recompute the placement and only report a change when there is one.
  bool kUp = key >= 'A' && key <= 'Z'; char k = kUp ? (char)(key + 32) : key;
  if (k < 'a' || k > 'z') return -1;
  Unit u[18]; int n = 0, tone = 0;
  if (!decodeWord(word, wl, u, &n, &tone) || tone == 0 || n >= 14) return -1;
  u[n++] = {k, 0, 0, (uint8_t)kUp};
  if (!structOk(u, n, tone)) return -1;
  char tmp[64]; int len = compose(u, n, tone, (opts & MODERN_TONE) != 0, tmp, sizeof(tmp));
  if (len < 0 || (size_t)len + 1 > cap) return -1;
  if ((size_t)len == wl + 1 && !memcmp(tmp, word, wl) && tmp[wl] == key) return -1;      // identical to a plain append
  memcpy(out, tmp, len + 1);
  return len;
}
