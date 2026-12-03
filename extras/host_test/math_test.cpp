#include <Arduino.h>
#include <SPI.h>
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; uint8_t SPIClass::transfer(uint8_t) { return 0; } void csEdge(int) {}
#include "CasioMath.h"
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 1e-6 * (fabs(b) + 1))
static double V(const char* s) { CasioMath m; CasioMath::Status st = m.evaluate(s); if (st != CasioMath::OK) { printf("  (eval '%s' -> status %d)\n", s, st); return NAN; } return m.value(); }
static CasioMath::Status S(const char* s) { CasioMath m; return m.evaluate(s); }
int main() {
  CHECK(NEAR(V("2+3*4"), 14)); CHECK(NEAR(V("(2+3)*4"), 20)); CHECK(NEAR(V("2^3^2"), 512));
  CHECK(NEAR(V("-2^2"), -4)); CHECK(NEAR(V("(-2)^2"), 4)); CHECK(NEAR(V("2-3-4"), -5));
  CHECK(NEAR(V("2(3+4)"), 14)); CHECK(NEAR(V("3(4)(5)"), 60)); CHECK(NEAR(V("2pi"), 2 * M_PI));
  CHECK(NEAR(V("1/2pi"), 1.0 / (2 * M_PI)));
  CHECK(NEAR(V("2sqrt(9)"), 6)); CHECK(NEAR(V("sqrt4"), 2)); CHECK(NEAR(V("\xE2\x88\x9A" "9"), 3));
  CHECK(NEAR(V("3!"), 6)); CHECK(NEAR(V("5!"), 120)); CHECK(NEAR(V("0!"), 1));
  CHECK(NEAR(V("50%"), 0.5)); CHECK(NEAR(V("200+10%"), 200.1));
  CHECK(NEAR(V("3\xC2\xB2"), 9)); CHECK(NEAR(V("2\xC2\xB3"), 8));
  CHECK(NEAR(V("2\xC3\x97" "3"), 6)); CHECK(NEAR(V("6\xC3\xB7" "2"), 3)); CHECK(NEAR(V("5\xE2\x88\x92" "2"), 3));
  CHECK(NEAR(V("sin(30)"), 0.5)); CHECK(NEAR(V("cos(60)"), 0.5)); CHECK(NEAR(V("tan(45)"), 1));
  CHECK(NEAR(V("asin(0.5)"), 30)); CHECK(NEAR(V("ln(e)"), 1)); CHECK(NEAR(V("log(100)"), 2));
  CHECK(NEAR(V("abs(-5)"), 5)); CHECK(NEAR(V("floor(3.7)"), 3)); CHECK(NEAR(V("ceil(3.1)"), 4));
  CHECK(NEAR(V("cbrt(27)"), 3)); CHECK(NEAR(V("exp(0)"), 1));
  CHECK(NEAR(V("gcd(12,18)"), 6)); CHECK(NEAR(V("lcm(4,6)"), 12)); CHECK(NEAR(V("mod(7,3)"), 1));
  CHECK(NEAR(V("ncr(5,2)"), 10)); CHECK(NEAR(V("npr(5,2)"), 20)); CHECK(NEAR(V("min(3,7)"), 3)); CHECK(NEAR(V("max(3,7)"), 7));
  { CasioMath m; m.setAngle(CasioMath::RAD); m.evaluate("sin(pi/2)"); CHECK(NEAR(m.value(), 1));
    m.setAngle(CasioMath::DEG); m.evaluate("sin(90)"); CHECK(NEAR(m.value(), 1)); }
  { CasioMath m; m.setVar('A', 5); m.evaluate("A*2"); CHECK(NEAR(m.value(), 10));
    m.evaluate("3+4"); m.commitAns(); m.evaluate("Ans*2"); CHECK(NEAR(m.value(), 14)); CHECK(NEAR(m.ans(), 7)); }
  CHECK(S("") == CasioMath::SYNTAX_ERROR); CHECK(S("2+") == CasioMath::SYNTAX_ERROR); CHECK(S("2+*3") == CasioMath::SYNTAX_ERROR);
  CHECK(S("2+)") == CasioMath::SYNTAX_ERROR); CHECK(S("sin(") == CasioMath::SYNTAX_ERROR); CHECK(S("@") == CasioMath::SYNTAX_ERROR);
  CHECK(S("1/0") == CasioMath::MATH_ERROR); CHECK(S("sqrt(-1)") == CasioMath::MATH_ERROR); CHECK(S("ln(-1)") == CasioMath::MATH_ERROR);
  CHECK(S("ln(0)") == CasioMath::MATH_ERROR); CHECK(S("(-8)^(1/3)") == CasioMath::MATH_ERROR); CHECK(S("asin(2)") == CasioMath::MATH_ERROR);
  CHECK(S("tan(90)") == CasioMath::MATH_ERROR); CHECK(S("(-1)!") == CasioMath::MATH_ERROR); CHECK(S("2.5!") == CasioMath::MATH_ERROR);
  { CasioMath m; CasioMath::Status st = m.evaluate("2+3@4"); CHECK(st == CasioMath::SYNTAX_ERROR && m.errorPos() == 3); }
  { char deep[400]; for (int i = 0; i < 199; i++) deep[i] = '-'; strcpy(deep + 199, "1"); CasioMath m; m.evaluate(deep); CHECK(m.status() == CasioMath::STACK_ERROR); }
  auto ex = [](const char* s) { CasioMath m; m.evaluate(s); return m.isExact(); };
  auto exs = [](const char* s, int64_t p, int64_t q, int64_t r, int k) {
    CasioMath m; m.evaluate(s); int64_t P, Q, R; int8_t K; bool ok = m.exactParts(&P, &Q, &R, &K);
    if (!ok || P != p || Q != q || R != r || K != k) { printf("  exact('%s') = %lld/%lld*sqrt(%lld)*pi^%d, want %lld/%lld*sqrt(%lld)*pi^%d (ok=%d)\n", s, (long long)P, (long long)Q, (long long)R, K, (long long)p, (long long)q, (long long)r, k, ok); return false; }
    return true; };
  CHECK(exs("1/2", 1, 2, 1, 0)); CHECK(exs("sqrt(8)", 2, 1, 2, 0)); CHECK(exs("1/sqrt(2)", 1, 2, 2, 0));
  CHECK(exs("2pi", 2, 1, 1, 1)); CHECK(exs("sin(30)", 1, 2, 1, 0)); CHECK(exs("cos(45)", 1, 2, 2, 0));
  CHECK(exs("tan(60)", 1, 1, 3, 0)); CHECK(exs("2^10", 1024, 1, 1, 0)); CHECK(exs("2^-1", 1, 2, 1, 0));
  CHECK(exs("sqrt(2)+sqrt(2)", 2, 1, 2, 0)); CHECK(!ex("sin(15)")); CHECK(!ex("sqrt(2)+sqrt(3)"));
  char b[64];
  CasioMath::formatDecimal(0.5, b, sizeof(b)); CHECK(strcmp(b, "0.5") == 0);
  CasioMath::formatDecimal(-12.5, b, sizeof(b)); CHECK(strcmp(b, "-12.5") == 0);
  printf(fails ? "MATH %d FAILED\n" : "MATH OK\n", fails); return fails;
}
