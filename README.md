# Smart OBD-II Automotive Gauge

[![Host Unit Tests & Sanitizers](https://github.com/netanelyitzhaki/smart-obd-gauge/actions/workflows/ci.yml/badge.svg)](https://github.com/netanelyitzhaki/smart-obd-gauge/actions/workflows/ci.yml)
![Language](https://img.shields.io/badge/C-C11-blue.svg)
![MCU](https://img.shields.io/badge/MCU-ESP32--S3-red.svg)
![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-green.svg)
![UI](https://img.shields.io/badge/UI-LVGL-orange.svg)
![License](https://img.shields.io/badge/License-MIT-lightgrey.svg)

A permanent dashboard-mounted smart automotive gauge built on **ESP32-S3**, **FreeRTOS**, and **LVGL**. It communicates directly with a vehicle's ECU over **CAN Bus (ISO 15765-4 / OBD-II)** to display real-time telemetry, diagnostic fuel trims, and active fault codes (DTCs) with hardware-level automotive power protection and automatic ambient dimming.

---

## UI Design (320×240 TFT / LVGL)

![UI Mockups](docs/ui_mockups.png)

* **1. Driving Screen:** High-contrast primary gauges for Coolant Temperature (`PID 0x05`), Boost / MAP (`PID 0x0B`), Battery Voltage (`PID 0x42`), and RPM bar (`PID 0x0C`) with visual threshold alerts.
* **2. Diagnostics Screen:** Real-time 2×3 telemetry grid for Short/Long-Term Fuel Trims (`STFT`, `LTFT`), Intake Air Temperature (`IAT`), Engine Load, Throttle Position (`TPS`), and Manifold Absolute Pressure (`MAP`).
* **3. DTC Alerts Screen:** Active stored trouble codes (`Mode 03`) decoded into standard SAE J2012 format (`P/C/B/Uxxxx`), with a long-press rotary encoder safeguard to clear DTCs (`Mode 04`).

---

## Software Architecture

![Software Architecture](docs/architecture.png)

### Key Engineering Decisions
* **Hardware-Decoupled Protocol Layer (`obd_protocol`):** Written in strict **C11** with zero dynamic memory allocation (`malloc`-free) and zero ESP-IDF dependencies. Compiles and runs natively on Linux hosts for fast iteration and continuous testing.
* **Automated Verification (CI):** Every push and pull request compiles with `-Wall -Wextra -Werror -pedantic` and runs host unit tests under **AddressSanitizer (ASan)** and **UndefinedBehaviorSanitizer (UBSan)**.
* **Transport HAL (`obd_transport`):** Abstracts the underlying CAN bus driver so the exact same polling and UI code can run against either a real vehicle (`ESP32 TWAI`) or a deterministic `Mock ECU` simulator on the bench.
* **Deterministic FreeRTOS IPC:** Telemetry updates flow from `obd_poller_task` to consumer tasks (`ui_task`, `power_mgr_task`) via fixed-size overwrite mailboxes (`xQueueOverwrite`), preventing stale data buildup or blocking.

---

## Hardware Stack & Automotive Power Design

| Subsystem | Component | Purpose |
|---|---|---|
| **MCU** | ESP32-S3-N16R8 | Dual-core Xtensa LX7, native TWAI (CAN) controller, 16MB Flash / 8MB PSRAM |
| **Display** | 2.8" ILI9341 SPI TFT (320×240) | Landscape dashboard display driven via SPI + LVGL |
| **CAN Interface** | SN65HVD230 | 3.3V CAN Bus transceiver for ISO 15765-4 communication |
| **User Controls** | KY-040 Rotary Encoder | Tactile screen switching, DTC scrolling, and long-press actions |
| **Auto-Dimming** | BH1750 + 2N3906 (PNP) | I²C ambient light sensing driving high-side PWM backlight control |
| **Power & Protection** | J1962 OBD-II, 2A Fuse, `1N5819`, `P6KE18A` TVS, 6–100V→5V Buck | Automotive 12V load-dump/transient clamping, reverse-polarity protection, and 5V regulation |
| **Battery Monitor** | 100kΩ / 20kΩ Divider + 100nF RC Filter | Safe 1:6 scaled ADC sensing for ignition-off detection & Deep Sleep entry |

---

## Repository Structure

```text
smart-obd-gauge/
├── firmware/
│   └── components/
│       └── obd_protocol/       # Pure C11 ISO 15765-4 PID & DTC parser
│           ├── include/
│           └── src/
├── tests/                      # Host-side C unit tests (ASan / UBSan)
├── docs/                       # UI mockups, architecture diagrams & schematics
├── .github/workflows/          # GitHub Actions CI pipeline
└── Makefile                    # Unified host test build target

---

## Project Roadmap

- [x] System architecture, automotive protection circuit design, and BOM verification
- [x] Pure C11 ISO 15765-4 PID & Mode 03/04 DTC parser (`obd_protocol`)
- [x] Host unit test suite with ASan/UBSan and GitHub Actions CI
- [x] Transport HAL (`obd_transport`) + deterministic Mock ECU simulator & TWAI CAN driver
- [x] Smart polling engine (`obd_telemetry`) with alert flags & Deep Sleep FSM
- [x] ESP-IDF S3 firmware skeleton with FreeRTOS tasks (`obd_poller`, `ui_task`, `power_mgr`) + CI firmware build
- [ ] LVGL 3-screen implementation + KY-040 & BH1750 drivers
- [ ] Bench verification, custom 3D-printed enclosure (Fusion 360), and in-vehicle CAN testing