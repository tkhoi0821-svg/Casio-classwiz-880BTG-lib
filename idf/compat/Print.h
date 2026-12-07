#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>

class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t* buf, size_t n) { size_t k = 0; while (k < n && write(buf[k])) k++; return k; }
  size_t write(const char* s) { return s ? write((const uint8_t*)s, strlen(s)) : 0; }
  size_t write(const char* s, size_t n) { return write((const uint8_t*)s, n); }
  virtual void flush() {}

  size_t print(const char* s) { return write(s); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(unsigned char v, int base = 10) { return printNum((unsigned long)v, base, false); }
  size_t print(int v, int base = 10) { return printNum((long)v, base, v < 0 && base == 10); }
  size_t print(unsigned int v, int base = 10) { return printNum((unsigned long)v, base, false); }
  size_t print(long v, int base = 10) { return printNum(v, base, v < 0 && base == 10); }
  size_t print(unsigned long v, int base = 10) { return printNum(v, base, false); }
  size_t print(double v, int digits = 2);
  size_t println() { return write((const uint8_t*)"\r\n", 2); }
  size_t println(const char* s) { size_t n = print(s); return n + println(); }
  size_t println(char c) { size_t n = print(c); return n + println(); }
  size_t println(unsigned char v, int base = 10) { size_t n = print(v, base); return n + println(); }
  size_t println(int v, int base = 10) { size_t n = print(v, base); return n + println(); }
  size_t println(unsigned int v, int base = 10) { size_t n = print(v, base); return n + println(); }
  size_t println(long v, int base = 10) { size_t n = print(v, base); return n + println(); }
  size_t println(unsigned long v, int base = 10) { size_t n = print(v, base); return n + println(); }
  size_t println(double v, int digits = 2) { size_t n = print(v, digits); return n + println(); }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
  size_t vprintf(const char* fmt, va_list ap);

 private:
  size_t printNum(long v, int base, bool neg);
};
