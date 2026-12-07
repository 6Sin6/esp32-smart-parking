# Test Results

| Check | Result |
| --- | --- |
| Native C++11 suite with strict compiler warnings and UBSan | Passed |
| Distance thresholds, immediate escalation, and hysteresis on release | Passed |
| Missing and stuck Echo, fault recovery, stale samples, and timer wraparound | Passed |
| Ambient indicator, button debounce, and noisy or oversized UART input | Passed |
| Actual Arduino setup and loop with simulated GPIO, UART, and clock | Passed |
| ESP32 Dev Module build with Arduino-ESP32 3.3.0 | Passed: 317,815 bytes of program storage and 21,040 bytes of global memory |
| Physical board, sensor accuracy, and signal levels | Not tested; requires a bench setup |

Run the native suite from the repository root with `bash tests/run.sh`. See [README.md](README.md) for build and bench instructions. A clean ESP32 build emitted one deprecation warning from the core's Touch API; the sketch does not use that API. The Wokwi diagram is included but was not run.

An optional Espressif QEMU build with `PARKING_QEMU_SMOKE` substitutes a constant for the ADC reading. That build booted and reported `FAULT echo_mm=0 dark=0 muted=0`, then stopped with a cache error in the ESP-IDF runtime. The full emulator run, including UART round-trip, is not counted as a pass. Do not enable the smoke-test flag on real hardware.
