# SENTINEL V1.0 — ESP32-S3 N16R8 Pin Mapping & Wiring Architecture

> **Status:** Provisional (pending physical board inspection and bench verification in Phase 1).

---

## 1. ESP32-S3 N16R8 Board Constraints

- **Logic Level:** **3.3 V** (GPIO pins are **NOT** 5 V tolerant).
- **Flash / PSRAM:** 16 MB Flash (`N16`) + 8 MB **Octal** SPI PSRAM (`R8`).
- **Reserved / Restricted GPIOs (DO NOT USE):**
  - **GPIO 26–32:** Internal SPI Flash.
  - **GPIO 35, 36, 37:** Internal Octal PSRAM (`R8` variant) — unavailable on N16R8.
  - **GPIO 19, 20:** Native USB D- / D+ (avoid if using USB-OTG/JTAG).
  - **GPIO 43, 44:** `UART0` TX/RX (keep free for USB-UART serial monitor & flashing).
  - **Strapping Pins (avoid external pulls):** GPIO 0 (boot mode), GPIO 3 (JTAG), GPIO 45 (VDD_SPI 1.8V/3.3V select), GPIO 46 (boot/ROM log).
- **ADC Rule:** Use **ADC1 (GPIO 1–10)** for all analog inputs. Avoid ADC2 (GPIO 11–20) because Wi-Fi usage can interfere with ADC2 readings.

---

## 2. Verified Provisional GPIO Mapping

All proposed pins from the specification were checked against ESP32-S3 N16R8 constraints: **zero internal GPIO, strapping, ADC, or I2C address conflicts found.**

| Module | Signal | ESP32-S3 GPIO | Peripheral / Notes |
|---|---|---|---|
| **MPU6050** | SDA | **GPIO 8** | I2C0 SDA (shared bus, addr `0x68` / `0x69`) |
| **MPU6050** | SCL | **GPIO 9** | I2C0 SCL (shared bus) |
| **MAX30102** | SDA | **GPIO 8** | I2C0 SDA (shared bus, addr `0x57` — no conflict) |
| **MAX30102** | SCL | **GPIO 9** | I2C0 SCL (shared bus) |
| **NEO-6M GPS** | GPS RX ← ESP32 TX | **GPIO 18** | UART1 TX (3.3 V logic) |
| **NEO-6M GPS** | GPS TX → ESP32 RX | **GPIO 17** | UART1 RX (3.3 V logic) |
| **SIM900A GSM** | GSM RX ← ESP32 TX | **GPIO 16** | UART2 TX (**verify level shifting!**) |
| **SIM900A GSM** | GSM TX → ESP32 RX | **GPIO 15** | UART2 RX (**verify level shifting!**) |
| **Active Buzzer** | Control | **GPIO 4** | Digital OUT → NPN transistor / N-MOSFET driver |
| **Emergency Button** | Input | **GPIO 5** | Digital IN (`INPUT_PULLUP`, active LOW to GND) |
| **MQ-3 Alcohol** | Analog Out (`AO`) | **GPIO 1** | `ADC1_CH0` (Wi-Fi safe) — **via voltage divider** |
| **Battery Monitor** | Sense | **GPIO 2** | `ADC1_CH1` (Wi-Fi safe) — **via voltage divider** |

*(Optional MicroSD for Phase 5/later: SPI pins such as GPIO 10–13 are currently free if needed.)*

---

## 3. Critical Electrical & Hardware Requirements

1. **I2C Pull-Ups (GPIO 8, 9):** Both MPU6050 and MAX30102 breakout boards often include onboard pull-up resistors (typically 4.7 kΩ or 10 kΩ to 3.3 V or VIN). Verify both boards run at **3.3 V** and combined parallel pull-up resistance stays ≥ ~2 kΩ.
2. **SIM900A Power & Logic Levels:**
   - **Power:** SIM900A draws up to **2 A** current bursts during GSM transmission. Power it from a dedicated **4.0 V–4.2 V (or 5 V if board has onboard LDO)** buck converter capable of ≥ 2 A–3 A with a large decoupling capacitor (e.g., 470 µF–1000 µF low-ESR) near the module. **Never** power SIM900A from the ESP32 3.3 V or 5 V pin.
   - **Logic:** Standard SIM900A modules have 2.8 V native UART or 5 V-tolerant breakout shifters. Measure `TXD` idle voltage before connecting to GPIO 15; use a bidirectional level shifter or resistor divider if > 3.3 V.
3. **Buzzer Driver (GPIO 4):** Drive the active buzzer through an NPN transistor (e.g., 2N2222 / S8050 with 1 kΩ base resistor) or logic-level N-MOSFET, plus a flyback diode if inductive/electromagnetic.
4. **MQ-3 Analog Divider (GPIO 1):** MQ-3 heater requires **5 V** (~150 mA). Its `AO` pin can swing up to 5 V. Use a voltage divider (e.g., `R1 = 10 kΩ` top, `R2 = 15 kΩ` bottom → max 3.0 V) before GPIO 1.
5. **Battery Voltage Divider (GPIO 2):** Size `R1/R2` so max battery voltage scales below **2.5 V–3.0 V** at GPIO 2 (within ESP32-S3 ADC1 linear range at 11 dB attenuation).
6. **Automotive Power Protection:** Input from vehicle 12 V–14.4 V must include an inline fuse, reverse-polarity diode/MOSFET, TVS diode for load-dump/transients, and an automotive-grade buck converter to 5 V / 3.3 V.
7. **Common Ground:** Tie GND of ESP32-S3, sensors, SIM900A, buzzer driver, and power supply together.

---

## 4. Missing Hardware Information (Verify Before Wiring)

Please confirm the following physical hardware details before Phase 1–5 wiring:
1. **Exact ESP32-S3 N16R8 DevKit pinout**: Does your board expose GPIOs `1, 2, 4, 5, 8, 9, 15, 16, 17, 18` on its headers, and is its USB port connected via `UART0` (CH340/CP2102) or native USB (`GPIO 19/20`)?
2. **SIM900A breakout board variant**: Does your module include onboard 3.3 V/5 V UART level shifting and an onboard 5 V→4.1 V regulator, or is it a bare 4.0 V module? Also confirm **2G GSM coverage** on your chosen Bangladesh SIM operator.
3. **Backup battery & power source**: What battery chemistry/voltage will be used (e.g., 1S 3.7 V Li-Ion 18650, 2S, or 12 V SLA) and which DC-DC buck converter/charging module (e.g., TP4056, LM2596, XL4015) do you have?
4. **Active buzzer rating**: Is your buzzer 3.3 V or 5 V, and do you have an NPN transistor (e.g., 2N2222/S8050) + 1 kΩ resistor?
