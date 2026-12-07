#pragma once
#include <stdint.h>
#include <stddef.h>
#include <deque>
#include <string>
enum : uint8_t {LOW, HIGH, INPUT_PULLDOWN, INPUT_PULLUP, OUTPUT};
extern uint32_t fakeClock, fakeEcho;
extern int fakeAdc;
extern unsigned pulseCalls, triggerCount;
extern uint8_t levels[40], modes[40];
extern unsigned buzzerHz;
struct FakeSerial {
  std::deque<uint8_t> rx;
  std::string tx;
  int room = 128;
  unsigned speed = 0, writes = 0, reads = 0;
  void begin(unsigned baud) { speed = baud; }
  int available() { return static_cast<int>(rx.size()); }
  int availableForWrite() { return room; }
  int read() { if (rx.empty()) return -1; const auto n=rx.front(); rx.pop_front(); ++reads; return n; }
  size_t write(const uint8_t* data, size_t size) {
    tx.append(reinterpret_cast<const char*>(data), size); ++writes; return size;
  }
};
extern FakeSerial Serial;
uint32_t millis();
void digitalWrite(uint8_t pin, uint8_t value);
void pinMode(uint8_t pin, uint8_t mode);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void analogReadResolution(unsigned bits);
void tone(uint8_t pin, unsigned hz);
void noTone(uint8_t pin);
void delayMicroseconds(unsigned us);
void delay(unsigned ms);
uint32_t pulseIn(uint8_t pin, uint8_t level, uint32_t timeout);
