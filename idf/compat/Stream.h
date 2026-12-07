#pragma once
#include "Print.h"

class Stream : public Print {
 public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  // Reads up to n bytes; waits at most the stream timeout (default 1 s) for each one, like Arduino.
  virtual size_t readBytes(char* buf, size_t n);
  size_t readBytes(uint8_t* buf, size_t n) { return readBytes((char*)buf, n); }
  void setTimeout(unsigned long ms) { _timeout = ms; }
 protected:
  int timedRead();
  unsigned long _timeout = 1000;
};

// Serial = the IDF console (UART or USB Serial/JTAG) through stdin / stdout. Reads never block.
class HardwareSerial : public Stream {
 public:
  void begin(unsigned long baud = 115200);
  void end() {}
  int available() override;
  int read() override;
  int peek() override;
  void flush() override;
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* buf, size_t n) override;
  using Print::write;
  operator bool() const { return true; }
 private:
  int _pk = -2;                                   // -2: nothing fetched yet, -1: nothing waiting
  int fetch();
};
extern HardwareSerial Serial;
