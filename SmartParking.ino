#include <Arduino.h>
#include <stdio.h>
#include "ParkingLogic.h"

namespace {
constexpr uint8_t kTrig = 23, kEcho = 13, kLdr = 34, kButton = 27;
constexpr uint8_t kGreen = 25, kYellow = 26, kRed = 33, kWhite = 32, kBuzzer = 14;
constexpr uint32_t kSampleMs = 75, kReportMs = 2000, kSerialFloorMs = 250;
constexpr uint8_t kReadBudget = 16;
parking::Distance distance;
parking::Button button;
parking::Ambient ambient;
bool muted = false, statusRequested = false;
uint16_t currentHz = 0;
enum class LineState : uint8_t { Empty, OneByte, IgnoreToEol };
LineState lineState = LineState::Empty;
char commandByte = 0;
uint32_t lastSample = 0, lastReport = 0, lastWrite = 0;

int sampleLight() {
#if defined(PARKING_QEMU_SMOKE)
  // Espressif QEMU does not provide an ESP32 ADC conversion event.
  // This is only for the optional UART/boot smoke build, never the normal build.
  return 0;
#else
  return analogRead(kLdr);
#endif
}

void render(uint32_t now) {
  const auto state = parking::outputs(distance, ambient.dark, muted, now);
  // Clear old indicators first: green never overlaps the red/fault signal.
  if (!state.green) digitalWrite(kGreen, LOW);
  if (!state.yellow) digitalWrite(kYellow, LOW);
  if (!state.red) digitalWrite(kRed, LOW);
  if (state.green) digitalWrite(kGreen, HIGH);
  if (state.yellow) digitalWrite(kYellow, HIGH);
  if (state.red) digitalWrite(kRed, HIGH);
  digitalWrite(kWhite, state.white ? HIGH : LOW);
  if (state.hz != currentHz) {
    if (state.hz) tone(kBuzzer, state.hz);
    else noTone(kBuzzer);
    currentHz = state.hz;
  }
}

void report(uint32_t now) {
  char line[96];
  const int size = snprintf(line, sizeof(line), "%s echo_mm=%u dark=%u muted=%u\r\n",
      parking::name(distance.zone), static_cast<unsigned>(distance.mm),
      static_cast<unsigned>(ambient.dark), static_cast<unsigned>(muted));
  if (size > 0 && size < static_cast<int>(sizeof(line)) &&
      Serial.availableForWrite() >= size) {
    Serial.write(reinterpret_cast<const uint8_t *>(line), static_cast<size_t>(size));
    lastWrite = lastReport = now;
    statusRequested = false;
  }
}

void readCommands() {
  // One character followed by CR/LF. No unbounded line or partial execution.
  for (uint8_t i = 0; i < kReadBudget && Serial.available() > 0; ++i) {
    const int value = Serial.read();
    if (value < 0) break;
    if (value == '\n' || value == '\r') {
      if (lineState == LineState::OneByte) {
        switch (commandByte) {
          case 'm': case 'M': muted = true; break;
          case 'u': case 'U': muted = false; break;
          case 's': case 'S': statusRequested = true; break;
        }
      }
      lineState = LineState::Empty;
    } else if (lineState == LineState::Empty) {
      commandByte = static_cast<char>(value);
      lineState = LineState::OneByte;
    } else {
      lineState = LineState::IgnoreToEol;
    }
  }
}
} // namespace

void setup() {
  const uint8_t outs[] = {kTrig, kGreen, kYellow, kRed, kWhite, kBuzzer};
  for (const auto pin : outs) { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); }
  pinMode(kEcho, INPUT_PULLDOWN);
  pinMode(kButton, INPUT_PULLUP);
  analogReadResolution(12);
  Serial.begin(115200);
  const uint32_t now = millis();
  button.init(digitalRead(kButton) == LOW, now);
  distance.changed = now;
  lastSample = now - kSampleMs;
  lastWrite = now - kSerialFloorMs;
  lastReport = now - kReportMs;
  render(now);
}

void loop() {
  uint32_t now = millis();
  distance.expire(now);
  if (button.sample(digitalRead(kButton) == LOW, now)) muted = !muted;
  readCommands();
  render(now);
  if (parking::elapsed(now, lastSample) >= kSampleMs) {
    lastSample = now;
    // Do not trigger if Echo is already high (wiring fault or stuck sensor).
    uint32_t us = 0;
    if (digitalRead(kEcho) == LOW) {
      digitalWrite(kTrig, LOW);
      delayMicroseconds(2);
      digitalWrite(kTrig, HIGH);
      delayMicroseconds(10);
      digitalWrite(kTrig, LOW);
      us = pulseIn(kEcho, HIGH, parking::kEchoTimeoutUs);
    }
    now = millis();
    distance.sample(us, now);
    ambient.sample(sampleLight());
    render(now);
  }
  if ((statusRequested || parking::elapsed(now, lastReport) >= kReportMs) &&
      parking::elapsed(now, lastWrite) >= kSerialFloorMs) report(now);
  delay(1); // yield; no delays on the order of the blink/beep durations
}
