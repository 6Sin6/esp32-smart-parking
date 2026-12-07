#include <cassert>
#include <cstdio>
#include <cstring>
#include <Arduino.h>
#include "../firmware/SmartParking/ParkingLogic.h"

uint32_t fakeClock = 0, fakeEcho = 0;
int fakeAdc = 0;
unsigned pulseCalls = 0, triggerCount = 0, buzzerHz = 0;
uint8_t levels[40]{}, modes[40]{};
FakeSerial Serial;
uint32_t millis() { return fakeClock; }
void digitalWrite(uint8_t pin, uint8_t value) {
  assert(pin < 40 && value <= HIGH);
  if (pin == 23 && value) ++triggerCount;
  levels[pin] = value;
  assert(levels[25] + levels[26] + levels[33] <= 1);
}
void pinMode(uint8_t pin, uint8_t mode) { assert(pin < 40); modes[pin] = mode; }
int digitalRead(uint8_t pin) { assert(pin == 13 || pin == 27); return levels[pin]; }
int analogRead(uint8_t pin) { assert(pin == 34); return fakeAdc; }
void analogReadResolution(unsigned bits) { assert(bits == 12); }
void tone(uint8_t pin, unsigned hz) { assert(pin == 14 && hz > 0); buzzerHz = hz; }
void noTone(uint8_t pin) { assert(pin == 14); buzzerHz = 0; }
void delayMicroseconds(unsigned us) { assert(us == 2 || us == 10); }
void delay(unsigned ms) { assert(ms <= 1); fakeClock += ms; }
uint32_t pulseIn(uint8_t pin, uint8_t level, uint32_t timeout) {
  assert(pin == 13 && level == HIGH && timeout == 25000);
  ++pulseCalls;
  if (fakeEcho == 0) fakeClock += timeout / 1000U;
  return fakeEcho;
}
void setup();
void loop();
using namespace parking;
uint32_t pulse(unsigned mm) { return (mm * 2000U + 171U) / 343U; }
void tick(uint32_t delta) { fakeClock += delta; loop(); }

void conversions_and_edges() {
  assert(echoToMm(0) == 0 && echoToMm(25000) == 0);
  assert(echoToMm(UINT32_MAX) == 0);
  for (unsigned m : {19U, 20U, 199U, 200U, 500U, 501U, 4000U, 4001U})
    assert(echoToMm(pulse(m)) == ((m < 20 || m > 4000) ? 0 : m));
  assert(classify(199) == Zone::Near && classify(200) == Zone::Mid);
  assert(classify(500) == Zone::Mid && classify(501) == Zone::Far);
}
void faults_hysteresis_and_overflow() {
  Distance d;
  d.sample(pulse(750), UINT32_MAX - 104U);
  d.sample(pulse(750), UINT32_MAX - 30U);
  assert(d.zone == Zone::Fault && !outputs(d, false, false, 0).green);
  d.sample(pulse(750), 43U);
  assert(d.zone == Zone::Far);
  d.sample(pulse(199), 118U);
  assert(d.zone == Zone::Near && outputs(d, false, false, 118).hz == 2500);
  d.sample(pulse(219), 193U);
  d.sample(pulse(900), 268U);
  d.sample(pulse(900), 343U);
  assert(d.zone == Zone::Near);
  d.sample(pulse(219), 418U);
  d.sample(pulse(220), 493U);
  d.sample(pulse(220), 568U);
  assert(d.zone == Zone::Near);
  d.sample(pulse(220), 643U);
  assert(d.zone == Zone::Mid);
  d.sample(pulse(520), 718U);
  d.sample(pulse(521), 793U);
  d.sample(pulse(521), 868U);
  assert(d.zone == Zone::Mid);
  d.sample(pulse(521), 943U);
  assert(d.zone == Zone::Far);
  d.sample(0, 1018);
  assert(d.zone == Zone::Fault && d.mm == 0);
  assert(outputs(d, false, false, 1018).red && !outputs(d, false, false, 1018).green);
  d.sample(pulse(900), 1093);
  d.sample(pulse(100), 1168);
  d.sample(pulse(900), 1243);
  assert(d.zone == Zone::Near); // conservative recovery
  d.expire(1542);
  assert(d.zone == Zone::Near);
  d.expire(1543);
  assert(d.zone == Zone::Fault);
}
void button_and_light() {
  Button b;
  b.init(true, 10);
  assert(!b.sample(true, 1000));
  assert(!b.sample(false, 1030) && !b.sample(false, 1065));
  assert(!b.sample(true, UINT32_MAX-10));
  assert(!b.sample(false, UINT32_MAX-5));
  assert(!b.sample(true, UINT32_MAX-3));
  assert(!b.sample(true, 30));
  assert(b.sample(true, 31));
  assert(!b.sample(true, 100));
  Ambient a;
  for (int v : {1080, 1079, 1080, 1080}) a.sample(v);
  assert(!a.dark);
  a.sample(1080);
  assert(a.dark);
  for (int v : {900, 901, 900, 900}) a.sample(v);
  assert(a.dark);
  a.sample(900);
  assert(!a.dark);
}
void firmware_entry_point() {
  fakeClock = UINT32_MAX - 135;
  fakeEcho = pulse(900);
  fakeAdc = 1800;
  levels[27] = HIGH;
  setup();
  assert(modes[23] == OUTPUT && modes[13] == INPUT_PULLDOWN && modes[27] == INPUT_PULLUP);
  assert(Serial.speed == 115200 && levels[33] == HIGH && buzzerHz == 1150);
  tick(0); tick(75);
  assert(levels[25] == LOW && Serial.tx.find("FAULT") != std::string::npos);
  tick(75);
  assert(levels[25] == HIGH && levels[32] == HIGH && buzzerHz == 0);
  assert(triggerCount == 3 && pulseCalls == 3);
  fakeEcho = pulse(150);
  tick(75);
  assert(levels[25] == LOW && levels[33] == HIGH && buzzerHz == 2500);
  // Real button input behaves as a single edge, and mute leaves indicators alone.
  levels[27] = LOW;
  tick(0); tick(35);
  assert(levels[33] == HIGH && buzzerHz == 0);

  // Input budget, unknown byte handling and nonblocking status output.
  for (unsigned i=0; i<35; ++i) Serial.rx.push_back('!');
  for (const char c : {'u', '\n', 'u', '\n', 's', '\r', '\n'})
    Serial.rx.push_back(static_cast<uint8_t>(c));
  Serial.room = 0;
  const auto writes = Serial.writes;
  const auto reads = Serial.reads;
  tick(0);
  assert(Serial.reads == reads + 16 && Serial.rx.size() == 26U);
  tick(0); // still discarding the oversized line; the mute cannot be bypassed
  assert(buzzerHz == 0);
  tick(0); tick(200);
  assert(Serial.rx.empty() && Serial.writes == writes);
  Serial.room = 128;
  tick(0);
  assert(Serial.writes == writes + 1 && Serial.tx.find("NEAR echo_mm=150") != std::string::npos);
  assert(Serial.tx.find("muted=0") != std::string::npos);

  // Stuck-high echo is rejected without triggering or calling pulseIn.
  levels[13] = HIGH;
  const auto before = pulseCalls, triggers = triggerCount;
  tick(75);
  assert(pulseCalls == before && triggerCount == triggers && levels[25] == LOW);
  tick(2001);
  assert(Serial.tx.find("FAULT echo_mm=0") != std::string::npos);
  // A missing pulse hits the timeout, then the loop is still live.
  levels[13] = LOW; fakeEcho = 0;
  uint32_t prior = fakeClock;
  tick(75);
  assert(pulseCalls == before + 1 && elapsed(fakeClock, prior) == 101);
}
int main() {
  conversions_and_edges();
  faults_hysteresis_and_overflow();
  button_and_light();
  firmware_entry_point();
  std::puts("PASS: conversion + bounds; urgent escalation + release hysteresis; fault recovery + stale data + wraparound; light + button; actual sketch setup/loop with simulated I/O, UART flood, timeout and stuck Echo.");
}
