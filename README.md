# ESP32 Smart Parking

An offline, bench-top parking-assist prototype. An HC-SR04 measures distance,
an ESP32 decides which zone to show, and LEDs and a passive buzzer give feedback.
A light sensor adds a separate nighttime indicator.

[Русская инструкция](README.ru.md) · [Wiring](#2-wire-the-hardware) · [Build and flash](#3-build-and-flash) · [Test results](TEST-RESULTS.ru.md)

> This is a new portfolio implementation of an academic project concept. It is not a copy of the submitted coursework or a safety device. Do not connect it to a vehicle's electrical system or rely on it for maneuvering.

## What it does

| Input | Visual feedback | Sound |
| --- | --- | --- |
| Above 50 cm | Green LED blinks | Off |
| 20 to 50 cm | Yellow LED blinks | Slow beeps |
| Below 20 cm, within sensor range | Red LED blinks faster | Fast beeps |
| No valid echo or stuck Echo | Red and yellow alternate; no green | Distinct double beep |
| Low ambient light | White LED blinks independently | No change |

A nearer reading takes effect immediately. Returning to a safer zone requires
three matching readings and a 2 cm margin, so a single long echo cannot clear
an alert. At startup or after an echo fault, the firmware requires three valid
readings before leaving the fault state. The button mutes only the buzzer.

```mermaid
flowchart LR
  D["HC-SR04<br/>distance"] --> P["ESP32<br/>validation + zone logic"]
  L["LDR<br/>ambient light"] --> P
  B["Pushbutton<br/>mute"] --> P
  P --> I["Distance LEDs + white LED"]
  P --> S["Passive piezo buzzer"]
  P <-->|"115200 baud"| U["USB serial monitor"]
```

## 1. Gather the parts and software

**Hardware:** ESP32 Dev Module with a classic ESP32-WROOM-32, HC-SR04, a
photoresistor module with analog output (AO), green/yellow/red/white LEDs,
a small passive piezo buzzer, a normally open pushbutton, breadboard and
jumper wires, and a USB **data** cable. Set aside four **330 Ω** resistors,
one **220 Ω** resistor, and one each of **1.5 kΩ** and **2.2 kΩ**.

| Software | When you need it |
| --- | --- |
| [Arduino IDE](https://www.arduino.cc/en/software) + [Espressif ESP32 board package](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html) | Build, flash and open Serial Monitor. Tested with Arduino-ESP32 3.3.0. No extra Arduino libraries. |
| [Wokwi](https://docs.wokwi.com/) | Optional; try the example circuit without buying hardware. |
| [Arduino CLI](https://arduino.github.io/arduino-cli/) | Optional; reproduce the build from a terminal. |
| C++ compiler with UBSan (e.g. GCC on Linux or WSL) | Optional; run the automated logic tests. |

## 2. Wire the hardware

**Disconnect USB power before making changes.** The pin numbers below are
GPIO numbers, not physical header positions.

| Component | ESP32 connection |
| --- | --- |
| HC-SR04 VCC and GND | Regulated **5 V** and common ground |
| HC-SR04 TRIG | **GPIO23**. If reusing the older course wiring, move TRIG off GPIO12, a boot strapping pin. |
| HC-SR04 ECHO | **GPIO13 through the voltage divider below** |
| LDR module | **3.3 V**, GND, AO to **GPIO34**. Leave DO disconnected. |
| Button | **GPIO27** to GND when pressed; the firmware uses an internal pull-up. |
| Green, yellow, red, white LEDs | **GPIO25, 26, 33, 32**, respectively, each through its own **330 Ω** resistor to the anode; each cathode goes to GND. |
| Small passive piezo | **GPIO14** through **220 Ω** to piezo positive; negative to GND. A magnetic or higher-current buzzer needs a driver. |

1. Connect all grounds, then connect the sensor power pins. Check your
   board's pinout before using a 5 V pin; do not feed it from a second 5 V
   source while it is plugged into USB unless the board supports that setup.
2. Build the Echo divider first: **ECHO → 1.5 kΩ → junction → 2.2 kΩ → GND**.
   Connect **GPIO13 to the junction**. This gives about **3.0 V** from a 5 V
   Echo. **Never connect a 5 V Echo directly to the ESP32.**
3. Connect TRIG, AO, the button, LEDs and passive piezo as listed. Verify
   polarities and common ground. If you have a meter or oscilloscope, check
   the Echo divider output before connecting the junction to GPIO13.

![HC-SR04 Echo voltage divider: 1.5 kΩ from Echo to the GPIO13 junction and 2.2 kΩ from the junction to common ground](docs/echo-divider.svg)

## 3. Build and flash

1. In Arduino IDE, install **esp32 by Espressif Systems** in Boards Manager.
2. Open [`firmware/SmartParking/SmartParking.ino`](firmware/SmartParking/SmartParking.ino).
   Keep `ParkingLogic.h` beside the sketch.
3. Select **Tools → Board → ESP32 Dev Module**, choose the USB serial port,
   then click **Verify** and **Upload**. If no port appears, check the USB data
   cable and the USB-to-serial driver for your board.
4. Open **Serial Monitor** at **115200 baud**. Set line endings to **New Line**
   or **Both NL & CR**. Expect one status line every two seconds.

```text
MID echo_mm=400 dark=0 muted=0
```

Type `m` to mute, `u` to restore sound or `s` to request status. Send one
letter per line. The displayed zone can lag a **farther** reading by design;
`echo_mm` is the latest measurement, not necessarily the active zone.

<details>
<summary>Terminal build and Wokwi</summary>

From the repository root:

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.0 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn esp32:esp32:esp32 --warnings all --output-dir build firmware/SmartParking
```

For [Wokwi for VS Code](https://docs.wokwi.com/vscode/getting-started), build
first, then run **Wokwi: Start Simulator** from the repository directory.
For the web editor, create an ESP32 Arduino project, copy the sketch into
`sketch.ino`, and add `ParkingLogic.h` and `diagram.json`. Change the sensor
distance and lux in the editor. The diagram connects Echo directly **only
in simulation**; follow the divider diagram for real hardware.

</details>

## 4. Check the prototype

1. With a flat target and a ruler, try **100 → 40 → 15 → 40 → 100 cm**.
   Check that approaching changes the alert at once, while moving away
   requires stable readings.
2. Cover the light sensor and uncover it. The white LED should blink only
   in low light. If the module's reading is inverted or noisy, recalibrate
   the raw ADC thresholds in `Ambient::sample()` for your module.
3. Press the button: the buzzer should mute without changing the indicators.
4. Power down the breadboard, disconnect ECHO at the sensor, then power it
   up. Without a valid echo, expect the fault pattern, not green. Power down
   again before reconnecting.

```sh
bash tests/run.sh
```

The ESP32 build and native tests passed. Native tests drive the actual
`setup()` and `loop()` with simulated I/O and cover missing/stuck Echo,
thresholds, timer wraparound, button debounce, and noisy UART input. The
full QEMU run did not pass; Wokwi and a physical board were not run here.
An ultrasonic sensor also cannot reliably detect every soft, angled or
poorly reflecting surface.

## Project layout

- [`firmware/SmartParking/`](firmware/SmartParking/) — Arduino sketch and independently testable zone logic.
- [`diagram.json`](diagram.json), [`wokwi.toml`](wokwi.toml) — optional simulator setup.
- [`tests/`](tests/) — repeatable native tests with simulated inputs.
- [`docs/`](docs/) — wiring diagram.
