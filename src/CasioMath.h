// CasioMath v0.1 - expression engine with Casio-style "natural display" for CasioST75256.   Author: GrayKazu
#pragma once
#include <Arduino.h>
#include "CasioST75256.h"

class CasioMath {
 public:
  enum Angle : uint8_t { DEG, RAD, GRAD };
  enum Status : uint8_t { OK, SYNTAX_ERROR, MATH_ERROR, STACK_ERROR };
  static const uint16_t MAX_NODES = 176;
  static const uint16_t CASIO_MAX_INPUT = 150;

  Status evaluate(const char* expr);
  Status status() const { return _st; }
  int16_t errorPos() const { return _errPos; }
  double value() const { return _val; }
  bool isExact() const { return _hasEx; }
  struct Ex { int64_t p, q, r; int8_t k; };
  bool exactParts(int64_t* p, int64_t* q, int64_t* r, int8_t* k) const;
  static bool exNorm(Ex* e);
  void setAngle(Angle a) { _angle = a; }
  Angle angle() const { return _angle; }
  void setVar(char name, double v);
  double var(char name) const;
  void commitAns() { if (_st == OK) { _ans = _val; _ansEx = _ex; _ansHasEx = _hasEx; } }
  double ans() const { return _ans; }

  static void formatDecimal(double v, char* out, size_t n, uint8_t digits = 10);

  struct Box { int16_t w, h, base; };
  Box measureInput(CasioST75256& lcd);
  Box measureResult(CasioST75256& lcd, bool exact = true);
  Box drawInput(CasioST75256& lcd, int16_t x, int16_t y, uint8_t color = 3);
  Box drawResult(CasioST75256& lcd, int16_t x, int16_t y, bool exact = true, uint8_t color = 3);

 private:
  enum NodeType : uint8_t { N_NUM, N_VAR, N_PI, N_E, N_ANS, N_NEG, N_ADD, N_SUB, N_MUL, N_DIV, N_POW, N_SQRT, N_FUNC, N_FUNC2,
                            N_FACT, N_PCT, N_PAREN, N_ABS, N_TEXT };
  enum Fn : uint8_t { F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH, F_LN, F_LOG, F_EXP, F_CBRT, F_ABS, F_FLOOR, F_CEIL,
                      F_MOD, F_GCD, F_LCM, F_NCR, F_NPR, F_MIN, F_MAX, F_COUNT };
  struct Node { uint8_t type = 0, fn = 0, flags = 0; int16_t a = -1, b = -1; uint16_t s = 0; uint8_t slen = 0; double num = 0; };
  struct Met { int16_t fh, asc, axis, half, pad; };

  int  newNode(uint8_t type, int a = -1, int b = -1);
  uint16_t addText(const char* s, int len);
  void skipWs();
  int  parseExpr(); int parseTerm(); int parseImplicit(); int parseUnary(); int parsePower(); int parsePostfix(); int parsePrimary();
  bool startsOperand();
  int  opAt(const char* p, int* len);
  bool fail(Status s, int pos) { if (_st == OK) { _st = s; _errPos = (int16_t)pos; } return false; }
  double ev(int n);
  bool   ex(int n, Ex* out);
  bool   trigExact(uint8_t fn, const Ex& arg, Ex* out);
  static double exVal(const Ex& e);
  bool   exFromText(const Node& n, Ex* out);
  int  strip(int n) const { while (_n[n].type == N_PAREN) n = _n[n].a; return n; }
  int  buildResult(bool exact);
  int  textNode(const char* s);
  Box  mz(int n);
  void dr(int n, int16_t x, int16_t base);
  void metrics(CasioST75256& lcd);
  int16_t tw(const char* s, int len);
  void putText(const char* s, int len, int16_t x, int16_t base);
  void opPlus(int16_t x, int16_t base); void opMinus(int16_t x, int16_t base); void opTimes(int16_t x, int16_t base);
  void paren(bool left, int16_t x, int16_t top, int16_t bottom);

  Node _n[MAX_NODES]; uint16_t _nn = 0; char _txt[256]; uint16_t _tn = 0;
  const char* _src = nullptr; const char* _p = nullptr; int _depth = 0;
  Status _st = SYNTAX_ERROR; int16_t _errPos = 0; int _root = -1, _resEx = -1, _resDec = -1, _inputNodes = 0;
  double _val = 0, _ans = 0, _vars[10] = {0}; Ex _ex, _ansEx; bool _hasEx = false, _ansHasEx = true; Angle _angle = DEG;
  bool _varEx[10] = {false}; Ex _varExv[10];
  CasioST75256* _lcd = nullptr; Met _m = {8, 7, 2, 2, 2}; uint8_t _col = 3;
};
