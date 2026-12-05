#include "CasioMath.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const char* const FN_NAME[] = {"sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "ln", "log", "exp", "cbrt", "abs", "floor", "ceil",
                                      "mod", "gcd", "lcm", "ncr", "npr", "min", "max"};
struct Word { const char* name; uint8_t kind; };
static const Word WORDS[] = {{"sqrt", 100}, {"cbrt", 12}, {"asin", 3}, {"acos", 4}, {"atan", 5}, {"sinh", 6}, {"cosh", 7}, {"tanh", 8}, {"floor", 14}, {"ceil", 15},
                             {"sin", 0}, {"cos", 1}, {"tan", 2}, {"log", 10}, {"exp", 11}, {"abs", 13}, {"mod", 16}, {"gcd", 17}, {"lcm", 18}, {"ncr", 19},
                             {"npr", 20}, {"min", 21}, {"max", 22}, {"ln", 9}, {"Ans", 101}, {"pi", 102}};
static int varIdx(char c) {
  if (c >= 'A' && c <= 'F') return c - 'A';
  switch (c) { case 'M': return 6; case 'x': return 7; case 'y': return 8; case 'z': return 9; default: return -1; }
}
static inline bool mulOv(int64_t a, int64_t b, int64_t* r) { return __builtin_mul_overflow(a, b, r); }
static inline bool addOv(int64_t a, int64_t b, int64_t* r) { return __builtin_add_overflow(a, b, r); }
static int64_t igcd(int64_t a, int64_t b) { if (a < 0) a = -a; if (b < 0) b = -b; while (b) { int64_t t = a % b; a = b; b = t; } return a; }

void CasioMath::setVar(char name, double v) { int i = varIdx(name); if (i < 0) return; _vars[i] = v; _varEx[i] = false;
  if (v == floor(v) && fabs(v) < 1e15) { _varEx[i] = true; _varExv[i].p = (int64_t)v; _varExv[i].q = 1; _varExv[i].r = 1; _varExv[i].k = 0; } }
double CasioMath::var(char name) const { int i = varIdx(name); return i < 0 ? 0 : _vars[i]; }
bool CasioMath::exactParts(int64_t* p, int64_t* q, int64_t* r, int8_t* k) const { if (!_hasEx) return false; *p = _ex.p; *q = _ex.q; *r = _ex.r; *k = _ex.k; return true; }

int CasioMath::newNode(uint8_t type, int a, int b) {
  if (_nn >= MAX_NODES) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
  Node& n = _n[_nn]; n = Node(); n.type = type; n.a = a; n.b = b; return _nn++;
}
uint16_t CasioMath::addText(const char* s, int len) {
  if ((size_t)(_tn + len + 1) > sizeof(_txt)) { fail(STACK_ERROR, (int)(_p - _src)); return 0; }
  uint16_t o = _tn; memcpy(_txt + o, s, len); _txt[o + len] = 0; _tn += len + 1; return o;
}
void CasioMath::skipWs() { while (*_p == ' ') _p++; }
int CasioMath::opAt(const char* p, int* len) {
  uint8_t c = (uint8_t)p[0]; *len = 1;
  if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^') return c;
  if (c == 0xC3 && (uint8_t)p[1] == 0x97) { *len = 2; return '*'; }
  if (c == 0xC3 && (uint8_t)p[1] == 0xB7) { *len = 2; return '/'; }
  if (c == 0xE2 && (uint8_t)p[1] == 0x88 && (uint8_t)p[2] == 0x92) { *len = 3; return '-'; }
  return 0;
}
bool CasioMath::startsOperand() {
  skipWs(); uint8_t c = (uint8_t)*_p;
  if ((c >= '0' && c <= '9') || c == '.' || c == '(' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return true;
  if (c == 0xCF && (uint8_t)_p[1] == 0x80) return true;
  if (c == 0xE2 && (uint8_t)_p[1] == 0x88 && (uint8_t)_p[2] == 0x9A) return true;
  return false;
}
int CasioMath::parseExpr() {
  int l = parseTerm(); if (l < 0) return -1;
  for (;;) { skipWs(); int len; int op = opAt(_p, &len); if (op != '+' && op != '-') break;
    _p += len; int r = parseTerm(); if (r < 0) return -1; l = newNode(op == '+' ? N_ADD : N_SUB, l, r); if (l < 0) return -1; }
  return l;
}
int CasioMath::parseTerm() {
  int l = parseImplicit(); if (l < 0) return -1;
  for (;;) { skipWs(); int len; int op = opAt(_p, &len); if (op != '*' && op != '/') break;
    _p += len; int r = parseImplicit(); if (r < 0) return -1; l = newNode(op == '*' ? N_MUL : N_DIV, l, r); if (l < 0) return -1;
    if (op == '*') _n[l].flags = 1; }
  return l;
}
int CasioMath::parseImplicit() {
  int l = parseUnary(); if (l < 0) return -1;
  while (startsOperand()) { int r = parsePower(); if (r < 0) return -1; l = newNode(N_MUL, l, r); if (l < 0) return -1; }
  return l;
}
int CasioMath::parseUnary() {
  skipWs(); int len; int op = opAt(_p, &len);
  if (op == '-' || op == '+') { _p += len; if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
    int a = parseUnary(); _depth--; if (a < 0) return -1; return op == '-' ? newNode(N_NEG, a) : a; }
  return parsePower();
}
int CasioMath::parsePower() {
  int b = parsePostfix(); if (b < 0) return -1; skipWs();
  if (*_p == '^') { _p++; if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
    int e = parseUnary(); _depth--; if (e < 0) return -1; return newNode(N_POW, b, e); }
  return b;
}
int CasioMath::parsePostfix() {
  int a = parsePrimary(); if (a < 0) return -1;
  for (;;) { skipWs();
    if (*_p == '!') { _p++; a = newNode(N_FACT, a); }
    else if (*_p == '%') { _p++; a = newNode(N_PCT, a); }
    else if ((uint8_t)_p[0] == 0xC2 && ((uint8_t)_p[1] == 0xB2 || (uint8_t)_p[1] == 0xB3)) {
      bool sq = (uint8_t)_p[1] == 0xB2; _p += 2;
      int e = newNode(N_NUM); if (e < 0) return -1; _n[e].s = addText(sq ? "2" : "3", 1); _n[e].slen = 1; _n[e].num = sq ? 2 : 3;
      a = newNode(N_POW, a, e);
    } else break;
    if (a < 0) return -1;
  }
  return a;
}
int CasioMath::parsePrimary() {
  skipWs(); uint8_t c = (uint8_t)*_p;
  if (c == 0) { fail(SYNTAX_ERROR, (int)(_p - _src)); return -1; }
  if ((c >= '0' && c <= '9') || c == '.') {
    const char* s = _p; int digits = 0;
    while (*_p >= '0' && *_p <= '9') { _p++; digits++; }
    if (*_p == '.') { _p++; while (*_p >= '0' && *_p <= '9') { _p++; digits++; } }
    if (!digits) { fail(SYNTAX_ERROR, (int)(s - _src)); return -1; }
    if ((*_p == 'E' || *_p == 'e') && ((_p[1] >= '0' && _p[1] <= '9') || ((_p[1] == '-' || _p[1] == '+') && _p[2] >= '0' && _p[2] <= '9'))) { _p += 2; while (*_p >= '0' && *_p <= '9') _p++; }
    int len = (int)(_p - s); if (len > 30) { fail(SYNTAX_ERROR, (int)(s - _src)); return -1; }
    int n = newNode(N_NUM); if (n < 0) return -1;
    char buf[32]; memcpy(buf, s, len); buf[len] = 0;
    _n[n].s = addText(buf, len); _n[n].slen = (uint8_t)len; _n[n].num = strtod(buf, nullptr);
    return _st == OK ? n : -1;
  }
  if (c == '(') { _p++; if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
    int e = parseExpr(); _depth--; if (e < 0) return -1;
    skipWs(); if (*_p == ')') _p++; else if (*_p) { fail(SYNTAX_ERROR, (int)(_p - _src)); return -1; }
    return newNode(N_PAREN, e);
  }
  if (c == 0xCF && (uint8_t)_p[1] == 0x80) { _p += 2; return newNode(N_PI); }
  if (c == 0xE2 && (uint8_t)_p[1] == 0x88 && (uint8_t)_p[2] == 0x9A) {
    _p += 3; skipWs(); int a; if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
    if (*_p == '(') { _p++; a = parseExpr(); if (a >= 0) { skipWs(); if (*_p == ')') _p++; else if (*_p) { fail(SYNTAX_ERROR, (int)(_p - _src)); a = -1; } } }
    else a = parsePostfix();
    _depth--; if (a < 0) return -1; return newNode(N_SQRT, a);
  }
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
    for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++) {
      size_t L = strlen(WORDS[i].name); if (strncmp(_p, WORDS[i].name, L) != 0) continue;
      uint8_t kind = WORDS[i].kind;
      if (kind == 101) { _p += L; int n = newNode(N_ANS); if (n < 0) return -1; _n[n].s = addText("Ans", 3); _n[n].slen = 3; return n; }
      if (kind == 102) { _p += L; return newNode(N_PI); }
      if (kind == 100) {
        _p += L; skipWs(); if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; } int a;
        if (*_p == '(') { _p++; a = parseExpr(); if (a >= 0) { skipWs(); if (*_p == ')') _p++; else if (*_p) { fail(SYNTAX_ERROR, (int)(_p - _src)); a = -1; } } }
        else a = parsePostfix();
        _depth--; if (a < 0) return -1; return newNode(N_SQRT, a);
      }
      const char* q = _p + L; while (*q == ' ') q++; if (*q != '(') continue;
      _p = q + 1; if (++_depth > 40) { fail(STACK_ERROR, (int)(_p - _src)); return -1; }
      int a = parseExpr(); int b = -1;
      if (a >= 0 && kind >= F_MOD && kind < 100) { skipWs(); if (*_p == ',') { _p++; b = parseExpr(); } else fail(SYNTAX_ERROR, (int)(_p - _src)); if (b < 0) a = -1; }
      _depth--; if (a < 0) return -1;
      skipWs(); if (*_p == ')') _p++; else if (*_p) { fail(SYNTAX_ERROR, (int)(_p - _src)); return -1; }
      int n = newNode(b >= 0 ? N_FUNC2 : N_FUNC, a, b); if (n < 0) return -1; _n[n].fn = kind; return n;
    }
    if (c == 'e') { _p++; int n = newNode(N_E); if (n < 0) return -1; _n[n].s = addText("e", 1); _n[n].slen = 1; return n; }
    if (varIdx((char)c) >= 0) { _p++; int n = newNode(N_VAR); if (n < 0) return -1; char s[2] = {(char)c, 0}; _n[n].s = addText(s, 1); _n[n].slen = 1; _n[n].fn = (uint8_t)varIdx((char)c); return n; }
  }
  fail(SYNTAX_ERROR, (int)(_p - _src)); return -1;
}

static double toDeg(double x, CasioMath::Angle a) { return a == CasioMath::DEG ? x : a == CasioMath::RAD ? x * 180.0 / M_PI : x * 0.9; }
static double fromDeg(double d, CasioMath::Angle a) { return a == CasioMath::DEG ? d : a == CasioMath::RAD ? d * M_PI / 180.0 : d / 0.9; }
static double snapMod(double d, double step, double* off) { double r = fmod(d, 360.0); if (r < 0) r += 360.0; double q = floor(r / step + 0.5) * step; *off = fabs(r - q) < 1e-9 ? q : -1.0; return r; }
double CasioMath::ev(int n) {
  if (_st != OK) return 0;
  const Node& N = _n[n];
  switch (N.type) {
    case N_NUM: return N.num; case N_VAR: return _vars[N.fn]; case N_PI: return M_PI; case N_E: return M_E; case N_ANS: return _ans;
    case N_NEG: return -ev(N.a); case N_PAREN: return ev(N.a);
    case N_ADD: return ev(N.a) + ev(N.b); case N_SUB: return ev(N.a) - ev(N.b); case N_MUL: return ev(N.a) * ev(N.b);
    case N_DIV: { double a = ev(N.a), b = ev(N.b); if (b == 0) { _st = MATH_ERROR; return 0; } return a / b; }
    case N_POW: { double a = ev(N.a), b = ev(N.b); if (a == 0 && b <= 0) { _st = MATH_ERROR; return 0; } if (a < 0 && b != floor(b)) { _st = MATH_ERROR; return 0; } return pow(a, b); }
    case N_SQRT: { double a = ev(N.a); if (a < 0) { _st = MATH_ERROR; return 0; } return sqrt(a); }
    case N_FACT: { double a = ev(N.a); if (a < 0 || a != floor(a) || a > 170) { _st = MATH_ERROR; return 0; } double r = 1; for (int i = 2; i <= (int)a; i++) r *= i; return r; }
    case N_PCT: return ev(N.a) / 100.0;
    case N_FUNC: {
      double x = ev(N.a); if (_st != OK) return 0; double off;
      switch (N.fn) {
        case F_SIN: case F_COS: case F_TAN: {
          double d = snapMod(toDeg(x, _angle), 90.0, &off);
          if (off >= 0) { int m = (int)(off / 90.0) % 4;
            if (N.fn == F_SIN) { static const int s[4] = {0, 1, 0, -1}; return s[m]; }
            if (N.fn == F_COS) { static const int cc[4] = {1, 0, -1, 0}; return cc[m]; }
            if (m % 2 == 1) { _st = MATH_ERROR; return 0; } return 0; }
          double r = d * M_PI / 180.0; return N.fn == F_SIN ? sin(r) : N.fn == F_COS ? cos(r) : tan(r);
        }
        case F_ASIN: if (x < -1 || x > 1) { _st = MATH_ERROR; return 0; } return fromDeg(asin(x) * 180.0 / M_PI, _angle);
        case F_ACOS: if (x < -1 || x > 1) { _st = MATH_ERROR; return 0; } return fromDeg(acos(x) * 180.0 / M_PI, _angle);
        case F_ATAN: return fromDeg(atan(x) * 180.0 / M_PI, _angle);
        case F_SINH: return sinh(x); case F_COSH: return cosh(x); case F_TANH: return tanh(x);
        case F_LN: if (x <= 0) { _st = MATH_ERROR; return 0; } return log(x);
        case F_LOG: if (x <= 0) { _st = MATH_ERROR; return 0; } return log10(x);
        case F_EXP: return exp(x); case F_CBRT: return cbrt(x); case F_ABS: return fabs(x); case F_FLOOR: return floor(x); case F_CEIL: return ceil(x);
      }
      return 0;
    }
    case N_FUNC2: {
      double a = ev(N.a), b = ev(N.b); if (_st != OK) return 0;
      switch (N.fn) {
        case F_MOD: { if (b == 0) { _st = MATH_ERROR; return 0; } double r = fmod(a, b); if (r != 0 && ((r < 0) != (b < 0))) r += b; return r; }
        case F_GCD: case F_LCM: { if (a < 0 || b < 0 || a != floor(a) || b != floor(b) || a > 9e15 || b > 9e15) { _st = MATH_ERROR; return 0; }
          int64_t g = igcd((int64_t)a, (int64_t)b); if (N.fn == F_GCD) return (double)g; return g == 0 ? 0 : (double)((int64_t)a / g) * b; }
        case F_NCR: case F_NPR: { if (a < 0 || b < 0 || a != floor(a) || b != floor(b) || b > a || a > 1000) { _st = MATH_ERROR; return 0; }
          double r = 1; int n2 = (int)a, k = (int)b;
          if (N.fn == F_NPR) { for (int i = 0; i < k; i++) r *= (n2 - i); return r; }
          if (k > n2 - k) k = n2 - k;
          for (int i = 1; i <= k; i++) r = r * (n2 - k + i) / i;
          return floor(r + 0.5); }
        case F_MIN: return a < b ? a : b; case F_MAX: return a > b ? a : b;
      }
      return 0;
    }
  }
  return 0;
}

bool CasioMath::exNorm(Ex* e) {
  if (e->q == 0) return false;
  if (e->q < 0) { if (e->q == INT64_MIN || e->p == INT64_MIN) return false; e->q = -e->q; e->p = -e->p; }
  if (e->p == 0) { e->q = 1; e->r = 1; e->k = 0; return true; }
  if (e->r < 1 || e->r > 400000000LL) return false;
  int64_t r = e->r;
  for (int64_t i = 2; i * i <= r; i++) { int64_t sq = i * i; while (r % sq == 0) { r /= sq; if (mulOv(e->p, i, &e->p)) return false; } }
  e->r = r; int64_t g = igcd(e->p, e->q); if (g > 1) { e->p /= g; e->q /= g; }
  return e->k >= -4 && e->k <= 4;
}
double CasioMath::exVal(const Ex& e) { return (double)e.p / (double)e.q * sqrt((double)e.r) * pow(M_PI, e.k); }
bool CasioMath::exFromText(const Node& n, Ex* out) {
  const char* s = _txt + n.s; int64_t m = 0; int digits = 0, frac = 0; bool dot = false;
  for (; *s && *s != 'E' && *s != 'e'; s++) { if (*s == '.') { dot = true; continue; }
    if (mulOv(m, 10, &m) || addOv(m, *s - '0', &m)) return false;
    if (++digits > 17) return false;
    if (dot) frac++; }
  int e10 = 0; if (*s) e10 = atoi(s + 1); e10 -= frac;
  int64_t p = m, q = 1; if (e10 > 18 || e10 < -18) return false;
  for (int i = 0; i < (e10 > 0 ? e10 : -e10); i++) { if (e10 > 0) { if (mulOv(p, 10, &p)) return false; } else if (mulOv(q, 10, &q)) return false; }
  out->p = p; out->q = q; out->r = 1; out->k = 0; return exNorm(out);
}
static bool exAdd(const CasioMath::Ex& a, const CasioMath::Ex& b, CasioMath::Ex* out) {
  if (a.r != b.r || a.k != b.k) return false;
  int64_t g = igcd(a.q, b.q); if (g == 0) return false;
  int64_t q = a.q / g; if (mulOv(q, b.q, &q)) return false;
  int64_t t1, t2; if (mulOv(a.p, b.q / g, &t1) || mulOv(b.p, a.q / g, &t2) || addOv(t1, t2, &out->p)) return false;
  out->q = q; out->r = a.r; out->k = a.k; return CasioMath::exNorm(out);
}
static bool exMulE(const CasioMath::Ex& a, const CasioMath::Ex& b, CasioMath::Ex* out) {
  int64_t p, q, r; int k = (int)a.k + (int)b.k;
  if (mulOv(a.p, b.p, &p) || mulOv(a.q, b.q, &q) || mulOv(a.r, b.r, &r) || k < -127 || k > 127) return false;
  out->p = p; out->q = q; out->r = r; out->k = (int8_t)k; return CasioMath::exNorm(out);
}
static bool exPowInt(CasioMath::Ex a, int64_t n, CasioMath::Ex* out) {
  CasioMath::Ex r; r.p = 1; r.q = 1; r.r = 1; r.k = 0; bool inv = n < 0; if (inv) n = -n;
  for (int64_t i = 0; i < n; i++) if (!exMulE(r, a, &r)) return false;
  if (inv) { if (r.p == 0 || r.r != 1) return false;
    CasioMath::Ex rr; rr.p = r.q; rr.q = r.p; rr.r = 1; rr.k = 0; if (r.p < 0) { rr.p = -r.q; rr.q = -r.p; }
    out->p = rr.p; out->q = rr.q; out->r = 1; out->k = -r.k; return CasioMath::exNorm(out); }
  *out = r; return true;
}
bool CasioMath::trigExact(uint8_t fn, const Ex& arg, Ex* out) {
  if (_angle != DEG) return false;
  if (arg.r != 1 || arg.k != 0) return false;
  double deg = (double)arg.p / (double)arg.q; double m = deg / 15.0;
  if (fabs(m - floor(m + 0.5)) > 1e-9) return false;
  int step = ((int)floor(m + 0.5)) % 24; if (step < 0) step += 24;
  struct T { int64_t p, q, r; };
  static const T SIN[24] = {
    {0,1,1}, {0,1,1}, {1,2,1}, {1,2,2}, {1,2,3}, {0,1,1},
    {1,1,1}, {0,1,1}, {1,2,3}, {1,2,2}, {1,2,1}, {0,1,1},
    {0,1,1}, {0,1,1}, {-1,2,1}, {-1,2,2}, {-1,2,3}, {0,1,1},
    {-1,1,1}, {0,1,1}, {-1,2,3}, {-1,2,2}, {-1,2,1}, {0,1,1}};
  static const bool NOFORM[24] = {0,1,0,0,0,1, 0,1,0,0,0,1, 0,1,0,0,0,1, 0,1,0,0,0,1};
  if (NOFORM[step]) return false;
  int idx = step;
  if (fn == F_TAN) {
    CasioMath::Ex S; S.p = SIN[idx].p; S.q = SIN[idx].q; S.r = SIN[idx].r; S.k = 0;
    int cidx = (idx + 6) % 24; CasioMath::Ex C; C.p = SIN[cidx].p; C.q = SIN[cidx].q; C.r = SIN[cidx].r; C.k = 0;
    if (C.p == 0) return false;
    if (S.r == C.r) { out->p = S.p * C.q; out->q = S.q * C.p; out->r = 1; out->k = 0; return exNorm(out); }
    if (C.r == 1) { out->p = S.p * C.q; out->q = S.q * C.p; out->r = S.r; out->k = 0; return exNorm(out); }
    if (S.r == 1) { out->p = S.p * C.q * C.r; out->q = S.q * C.p; out->r = C.r; out->k = 0; return exNorm(out); }
    return false;
  }
  int useIdx = fn == F_SIN ? idx : (idx + 6) % 24;
  out->p = SIN[useIdx].p; out->q = SIN[useIdx].q; out->r = SIN[useIdx].r; out->k = 0; return exNorm(out);
}
bool CasioMath::ex(int n, Ex* out) {
  if (_st != OK) return false;
  const Node& N = _n[n];
  switch (N.type) {
    case N_NUM: return exFromText(N, out);
    case N_PI: *out = Ex{1, 1, 1, 1}; return true;
    case N_PAREN: return ex(N.a, out);
    case N_NEG: { Ex a; if (!ex(N.a, &a) || a.p == INT64_MIN) return false; out->p = -a.p; out->q = a.q; out->r = a.r; out->k = a.k; return exNorm(out); }
    case N_ADD: { Ex a, b; return ex(N.a, &a) && ex(N.b, &b) && exAdd(a, b, out); }
    case N_SUB: { Ex a, b; if (!ex(N.a, &a) || !ex(N.b, &b)) return false; if (b.p == INT64_MIN) return false; b.p = -b.p; return exAdd(a, b, out); }
    case N_MUL: { Ex a, b; return ex(N.a, &a) && ex(N.b, &b) && exMulE(a, b, out); }
    case N_DIV: { Ex a, b; if (!ex(N.a, &a) || !ex(N.b, &b) || b.p == 0) return false;
      Ex inv; inv.p = b.q; inv.q = b.p; inv.r = b.r; inv.k = (int8_t)-b.k; if (b.p < 0) { inv.p = -b.q; inv.q = -b.p; }
      if (b.r != 1) { int64_t nq; if (mulOv(inv.q, b.r, &nq)) return false; inv.q = nq; }
      if (!exNorm(&inv)) return false;
      return exMulE(a, inv, out); }
    case N_POW: { Ex a; if (!ex(N.a, &a)) return false;
      int bn = strip(N.b); bool neg = false; if (_n[bn].type == N_NEG) { neg = true; bn = strip(_n[bn].a); }
      if (_n[bn].type == N_NUM) { Ex be; if (!exFromText(_n[bn], &be) || be.r != 1 || be.q != 1) return false;
        int64_t ip = neg ? -be.p : be.p; if (ip < -6 || ip > 20) return false; return exPowInt(a, ip, out); }
      return false; }
    case N_SQRT: { Ex a; if (!ex(N.a, &a) || a.p < 0 || a.k != 0) return false;
      int64_t r; if (mulOv(a.p, a.q, &r)) return false;
      Ex t; t.p = 1; t.q = a.q; t.r = r; t.k = 0; if (!exNorm(&t)) return false; *out = t; return true; }
    case N_ABS: { Ex a; if (!ex(N.a, &a)) return false; if (a.p < 0) { if (a.p == INT64_MIN) return false; a.p = -a.p; } *out = a; return true; }
    case N_FACT: { Ex a; if (!ex(N.a, &a) || a.q != 1 || a.r != 1 || a.k != 0 || a.p < 0 || a.p > 20) return false;
      int64_t f = 1; for (int64_t i = 2; i <= a.p; i++) if (mulOv(f, i, &f)) return false; out->p = f; out->q = 1; out->r = 1; out->k = 0; return true; }
    case N_PCT: { Ex a; if (!ex(N.a, &a)) return false; Ex h; h.p = 1; h.q = 100; h.r = 1; h.k = 0; return exMulE(a, h, out); }
    case N_FUNC: { if (N.fn == F_ABS) { Ex a; if (!ex(N.a, &a)) return false; if (a.p < 0) { if (a.p == INT64_MIN) return false; a.p = -a.p; } *out = a; return true; }
      if (N.fn == F_SIN || N.fn == F_COS || N.fn == F_TAN) { Ex a; return ex(N.a, &a) && trigExact(N.fn, a, out); } return false; }
    case N_FUNC2: { if (N.fn != F_GCD && N.fn != F_LCM && N.fn != F_MOD) return false;
      Ex a, b; if (!ex(N.a, &a) || !ex(N.b, &b) || a.q != 1 || b.q != 1 || a.r != 1 || b.r != 1 || a.k || b.k) return false;
      if (N.fn == F_MOD) { if (b.p == 0) return false; int64_t r = a.p % b.p; if (r != 0 && ((r < 0) != (b.p < 0))) r += b.p; out->p = r; out->q = 1; out->r = 1; out->k = 0; return true; }
      int64_t g = igcd(a.p, b.p); if (N.fn == F_GCD) { out->p = g; out->q = 1; out->r = 1; out->k = 0; return true; }
      int64_t l; if (g == 0 || mulOv(a.p / g, b.p, &l)) return false; out->p = l < 0 ? -l : l; out->q = 1; out->r = 1; out->k = 0; return true; }
    default: return false;
  }
}
CasioMath::Status CasioMath::evaluate(const char* expr) {
  _nn = 0; _tn = 0; _st = OK; _errPos = 0; _depth = 0; _hasEx = false; _root = _resEx = _resDec = -1; _n[0] = Node();
  if (!expr || !*expr) { _st = SYNTAX_ERROR; return _st; }
  _src = expr; _p = expr;
  int root = parseExpr();
  if (_st == OK) { skipWs(); if (*_p) fail(SYNTAX_ERROR, (int)(_p - _src)); }
  if (_st != OK || root < 0) return _st;
  _root = root; _inputNodes = _nn; _val = ev(root);
  if (_st != OK) return _st;
  if (!isfinite(_val)) { _st = MATH_ERROR; return _st; }
  Ex e; if (ex(root, &e)) { _ex = e; _hasEx = true; double v = exVal(e); if (fabs(v - _val) > 1e-6 * (fabs(_val) + 1)) _hasEx = false; }
  return _st;
}
void CasioMath::formatDecimal(double v, char* out, size_t n, uint8_t digits) {
  if (!isfinite(v)) { snprintf(out, n, "Error"); return; }
  if (v == 0) { snprintf(out, n, "0"); return; }
  double av = fabs(v);
  if (av >= 1e10 || av < 1e-3) {
    int e10 = (int)floor(log10(av)); double mant = v / pow(10.0, e10);
    if (fabs(mant) >= 10) { mant /= 10; e10++; } else if (fabs(mant) < 1) { mant *= 10; e10--; }
    char m[32]; snprintf(m, sizeof(m), "%.*f", digits > 1 ? digits - 1 : 0, mant);
    size_t L = strlen(m); while (L > 1 && m[L - 1] == '0') m[--L] = 0; if (L > 0 && m[L - 1] == '.') m[--L] = 0;
    snprintf(out, n, "%sE%+03d", m, e10); return;
  }
  int whole = (int)floor(log10(av)) + 1; if (whole < 1) whole = 1;
  int dec = digits - whole; if (dec < 0) dec = 0; if (dec > 12) dec = 12;
  char buf[48]; snprintf(buf, sizeof(buf), "%.*f", dec, v);
  if (dec > 0) { char* e = buf + strlen(buf); while (e > buf && *(e - 1) == '0') *--e = 0; if (e > buf && *(e - 1) == '.') *--e = 0; }
  snprintf(out, n, "%s", buf);
}

int CasioMath::textNode(const char* s) { int n = newNode(N_TEXT); if (n < 0) return -1; int len = (int)strlen(s); _n[n].s = addText(s, len); _n[n].slen = (uint8_t)len; return n; }
int CasioMath::buildResult(bool exact) {
  _nn = _inputNodes;
  if (exact && _hasEx) {
    Ex e = _ex; int sign = e.p < 0 ? -1 : 1; int64_t p = e.p < 0 ? -e.p : e.p;
    int sq = -1;
    if (e.r != 1) { char b[24]; snprintf(b, sizeof(b), "%lld", (long long)e.r); int rn = newNode(N_NUM); _n[rn].s = addText(b, (int)strlen(b)); _n[rn].slen = (uint8_t)strlen(b); _n[rn].num = (double)e.r; sq = newNode(N_SQRT, rn); }
    int piN = -1;
    if (e.k != 0) { int pin = newNode(N_PI);
      if (e.k == 1) piN = pin;
      else { char b[8]; snprintf(b, sizeof(b), "%d", abs(e.k)); int en = newNode(N_NUM); _n[en].s = addText(b, (int)strlen(b)); _n[en].slen = (uint8_t)strlen(b); _n[en].num = abs(e.k); piN = newNode(N_POW, pin, en); } }
    int pn = -1;
    if (p != 1 || (sq < 0 && piN < 0)) { char b[24]; snprintf(b, sizeof(b), "%lld", (long long)p); pn = newNode(N_NUM); _n[pn].s = addText(b, (int)strlen(b)); _n[pn].slen = (uint8_t)strlen(b); _n[pn].num = (double)p; }
    int mag = pn; if (sq >= 0) mag = mag < 0 ? sq : newNode(N_MUL, mag, sq);
    if (piN >= 0) mag = mag < 0 ? piN : newNode(N_MUL, mag, piN);
    if (mag < 0) mag = textNode("1");
    int num = sign < 0 ? newNode(N_NEG, mag) : mag;
    if (e.q == 1) { _resEx = num; return num; }
    char qb[24]; snprintf(qb, sizeof(qb), "%lld", (long long)e.q); int qn = newNode(N_NUM); _n[qn].s = addText(qb, (int)strlen(qb)); _n[qn].slen = (uint8_t)strlen(qb); _n[qn].num = (double)e.q;
    _resEx = newNode(N_DIV, num, qn); return _resEx;
  }
  char buf[64]; formatDecimal(_val, buf, sizeof(buf)); _resDec = textNode(buf); return _resDec;
}
void CasioMath::metrics(CasioST75256& lcd) {
  _lcd = &lcd; int16_t fh = lcd.fontHeight();
  _m.fh = fh; _m.asc = fh > 8 ? fh - 2 : fh - 1; _m.axis = fh / 2; _m.half = (fh + 1) / 2; _m.pad = fh >= 20 ? 3 : fh >= 14 ? 2 : 1;
}
int16_t CasioMath::tw(const char* s, int len) { char b[64]; int n = len < 63 ? len : 63; memcpy(b, s, n); b[n] = 0; return _lcd->textWidth(b); }

CasioMath::Box CasioMath::mz(int n) {
  if (n < 0) return Box{0, _m.fh, _m.asc};
  const Node& N = _n[n];
  switch (N.type) {
    case N_NUM: case N_VAR: case N_ANS: case N_TEXT: return Box{tw(_txt + N.s, N.slen), _m.fh, _m.asc};
    case N_PI: return Box{(int16_t)(_m.fh >= 14 ? 9 : 6), _m.fh, _m.asc};   // pi ve bang net (font 5x7 khong co ky tu pi)
    case N_E: return Box{tw("e", 1), _m.fh, _m.asc};
    case N_PAREN: { Box a = mz(N.a); int16_t pw = tw("(", 1); return Box{(int16_t)(a.w + 2 * pw), a.h, a.base}; }
    case N_NEG: { Box a = mz(N.a); int16_t mw = tw("-", 1) + 1; return Box{(int16_t)(a.w + mw), a.h, a.base}; }
    case N_ADD: case N_SUB: { Box a = mz(N.a), b = mz(N.b); int16_t ow = tw("+", 1) + 2;
      int16_t base = a.base > b.base ? a.base : b.base; int16_t h = base + ((a.h - a.base) > (b.h - b.base) ? (a.h - a.base) : (b.h - b.base));
      return Box{(int16_t)(a.w + ow + b.w), h, base}; }
    case N_MUL: { Box a = mz(N.a), b = mz(N.b); int16_t ow = (N.flags & 1) ? (_m.fh >= 14 ? 7 : 5) + 2 : 1;
      int16_t base = a.base > b.base ? a.base : b.base; int16_t h = base + ((a.h - a.base) > (b.h - b.base) ? (a.h - a.base) : (b.h - b.base));
      return Box{(int16_t)(a.w + ow + b.w), h, base}; }
    case N_DIV: { Box a = mz(N.a), b = mz(N.b); int16_t w = (a.w > b.w ? a.w : b.w) + 2; int16_t h = a.h + b.h + 1; int16_t base = a.h + 1; return Box{w, h, base}; }
    case N_POW: { Box base_ = mz(N.a); Box e = mz(N.b); int16_t rise = _m.half;
      int16_t h = rise + e.h > base_.h ? rise + e.h : base_.h; int16_t base = base_.base;
      if (rise + e.h > base_.h) base = base_.base + (rise + e.h - base_.h);
      return Box{(int16_t)(base_.w + e.w + 1), h, base}; }
    case N_SQRT: { Box a = mz(N.a); int16_t h = a.h + _m.pad + 1; int16_t w = a.w + h / 2 + 2; return Box{w, h, (int16_t)(a.base + _m.pad + 1)}; }
    case N_ABS: { Box a = mz(N.a); return Box{(int16_t)(a.w + 6), a.h, a.base}; }
    case N_FACT: { Box a = mz(N.a); return Box{(int16_t)(a.w + tw("!", 1)), a.h, a.base}; }
    case N_PCT: { Box a = mz(N.a); return Box{(int16_t)(a.w + tw("%", 1)), a.h, a.base}; }
    case N_FUNC: case N_FUNC2: { const char* nm = FN_NAME[N.fn]; int16_t nw = tw(nm, (int)strlen(nm)); int16_t pw = tw("(", 1);
      Box a = mz(N.a); int16_t w = nw + pw + a.w; int16_t base = a.base, h = a.h;
      if (N.type == N_FUNC2) { Box b = mz(N.b); int16_t cw = tw(",", 1); w += cw + 1 + b.w;
        if (b.base > base) { h = (h - base) + b.base; base = b.base; } if ((b.h - b.base) > (h - base)) h = base + (b.h - b.base); }
      w += tw(")", 1); return Box{w, h, base}; }
    default: return Box{0, _m.fh, _m.asc};
  }
}
void CasioMath::putText(const char* s, int len, int16_t x, int16_t base) { char b[64]; int n = len < 63 ? len : 63; memcpy(b, s, n); b[n] = 0;
  _lcd->setTextColor(_col); _lcd->setCursor(x, (int16_t)(base - _m.asc)); _lcd->print(b); }
void CasioMath::opPlus(int16_t x, int16_t base)  { putText("+", 1, x, base); }
void CasioMath::opMinus(int16_t x, int16_t base) { _lcd->drawFastHLine(x, (int16_t)(base - _m.axis / 2), 5, _col); }
void CasioMath::opTimes(int16_t x, int16_t base) {            // dau x ve bang 2 duong cheo (font 5x7 khong co ky tu x)
  int16_t s = _m.fh >= 14 ? 6 : 4, hh = s / 2, cy = (int16_t)(base - _m.axis / 2);
  _lcd->drawLine(x, (int16_t)(cy - hh), (int16_t)(x + s), (int16_t)(cy + hh), _col);
  _lcd->drawLine(x, (int16_t)(cy + hh), (int16_t)(x + s), (int16_t)(cy - hh), _col);
}
void CasioMath::paren(bool left, int16_t x, int16_t top, int16_t bottom) {
  int16_t h = bottom - top; int16_t r = h / 3; if (r < 1) r = 1;
  if (left) { _lcd->drawArc(x + r, top + r, r, 180, 270, _col); _lcd->drawFastVLine(x, top + r, bottom - r - top, _col); _lcd->drawArc(x + r, bottom - r, r, 90, 180, _col); }
  else      { _lcd->drawArc(x - r, top + r, r, 270, 360, _col); _lcd->drawFastVLine(x, top + r, bottom - r - top, _col); _lcd->drawArc(x - r, bottom - r, r, 0, 90, _col); }
}
void CasioMath::dr(int n, int16_t x, int16_t base) {
  if (n < 0) return;
  const Node& N = _n[n];
  switch (N.type) {
    case N_NUM: case N_VAR: case N_ANS: case N_TEXT: putText(_txt + N.s, N.slen, x, base); return;
    case N_PI: { int16_t w = (_m.fh >= 14 ? 9 : 6) - 2, top = (int16_t)(base - _m.asc + 1), h = (int16_t)(_m.asc - 2); if (h < 3) h = 3;
      _lcd->drawFastHLine(x, top, w, _col); _lcd->drawFastVLine((int16_t)(x + 1), top, h, _col);
      _lcd->drawFastVLine((int16_t)(x + w - 2), top, (int16_t)(h - 1), _col); _lcd->drawFastHLine((int16_t)(x + w - 2), (int16_t)(top + h - 1), 2, _col); return; }
    case N_E: putText("e", 1, x, base); return;
    case N_PAREN: { int16_t pw = tw("(", 1); Box a = mz(N.a);
      paren(true, x, (int16_t)(base - a.base), (int16_t)(base - a.base + a.h));
      dr(N.a, (int16_t)(x + pw), base);
      paren(false, (int16_t)(x + pw + a.w + pw), (int16_t)(base - a.base), (int16_t)(base - a.base + a.h)); return; }
    case N_NEG: { opMinus(x, base); dr(N.a, (int16_t)(x + tw("-", 1) + 1), base); return; }
    case N_ADD: case N_SUB: { Box a = mz(N.a); int16_t ow = tw("+", 1) + 2;
      dr(N.a, x, base); int16_t ox = x + a.w + 1;
      if (N.type == N_ADD) opPlus(ox, base); else opMinus(ox, base);
      dr(N.b, (int16_t)(x + a.w + ow), base); return; }
    case N_MUL: { Box a = mz(N.a); dr(N.a, x, base);
      int16_t ow = (N.flags & 1) ? (_m.fh >= 14 ? 7 : 5) + 2 : 1;
      if (N.flags & 1) opTimes((int16_t)(x + a.w + 1), base);
      dr(N.b, (int16_t)(x + a.w + ow), base); return; }
    case N_DIV: { Box a = mz(N.a), b = mz(N.b); Box box = mz(n); int16_t w = box.w;
      int16_t ax = x + (w - a.w) / 2, bx = x + (w - b.w) / 2;
      dr(N.a, ax, (int16_t)(base - a.h + a.base - 1)); dr(N.b, bx, (int16_t)(base + b.base));
      _lcd->drawFastHLine(x, base, (int16_t)(w - 2), _col); return; }
    case N_POW: { Box a = mz(N.a); dr(N.a, x, base);
      int16_t ex = (int16_t)(x + a.w + 1); dr(N.b, ex, (int16_t)(base - _m.half)); return; }
    case N_SQRT: { Box box = mz(n); Box a = mz(N.a); int16_t h = box.h, top = (int16_t)(base - box.base), bottom = (int16_t)(top + h);
      int16_t legW = h / 2 + 1;
      _lcd->drawLine(x, (int16_t)(bottom - 2), (int16_t)(x + legW / 2), bottom, _col);
      _lcd->drawLine((int16_t)(x + legW / 2), bottom, (int16_t)(x + legW), top, _col);
      _lcd->drawFastHLine((int16_t)(x + legW), top, (int16_t)(box.w - legW), _col);
      dr(N.a, (int16_t)(x + legW + 1), (int16_t)(top + _m.pad + 1 + a.base)); return; }
    case N_ABS: { Box a = mz(N.a); int16_t top = (int16_t)(base - a.base);
      _lcd->drawFastVLine(x, top, a.h, _col); dr(N.a, (int16_t)(x + 3), base); _lcd->drawFastVLine((int16_t)(x + 3 + a.w), top, a.h, _col); return; }
    case N_FACT: { Box a = mz(N.a); dr(N.a, x, base); putText("!", 1, (int16_t)(x + a.w), base); return; }
    case N_PCT: { Box a = mz(N.a); dr(N.a, x, base); putText("%", 1, (int16_t)(x + a.w), base); return; }
    case N_FUNC: case N_FUNC2: { const char* nm = FN_NAME[N.fn]; int len = (int)strlen(nm); int16_t nw = tw(nm, len); int16_t pw = tw("(", 1);
      putText(nm, len, x, base);
      putText("(", 1, (int16_t)(x + nw), base);
      int16_t ax = (int16_t)(x + nw + pw);
      Box a = mz(N.a); dr(N.a, ax, base);
      int16_t cx = (int16_t)(ax + a.w);
      if (N.type == N_FUNC2) { putText(",", 1, cx, base); cx = (int16_t)(cx + tw(",", 1) + 1); Box b = mz(N.b); dr(N.b, cx, base); cx = (int16_t)(cx + b.w); }
      putText(")", 1, cx, base);
      return; }
    default: return;
  }
}
CasioMath::Box CasioMath::measureInput(CasioST75256& lcd) { metrics(lcd); return _root >= 0 ? mz(_root) : Box{0, _m.fh, _m.asc}; }
CasioMath::Box CasioMath::measureResult(CasioST75256& lcd, bool exact) { metrics(lcd); if (_root < 0) return Box{0, _m.fh, _m.asc}; int n = buildResult(exact && _hasEx); return mz(n); }
CasioMath::Box CasioMath::drawInput(CasioST75256& lcd, int16_t x, int16_t y, uint8_t color) {
  metrics(lcd); _col = color; if (_root < 0) return Box{0, _m.fh, _m.asc};
  Box b = mz(_root); dr(_root, x, (int16_t)(y + b.base)); return b;
}
CasioMath::Box CasioMath::drawResult(CasioST75256& lcd, int16_t x, int16_t y, bool exact, uint8_t color) {
  metrics(lcd); _col = color; if (_root < 0) return Box{0, _m.fh, _m.asc};
  int n = buildResult(exact && _hasEx); Box b = mz(n); dr(n, x, (int16_t)(y + b.base)); return b;
}
