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

![3-Screen Telemetry UI Guide](docs/ui_screens_annotated.png)

* **1. Driving Screen:** Warm Obsidian (Night) / Warm Alabaster (Day) motorsport layout featuring a 28-segment LED RPM shift bar (`PID 0x0C`), OBD link status dot, Coolant Temperature (`PID 0x05`), Turbo Boost (`PID 0x0B`), Battery Voltage (`PID 0x42`), Estimated Gear & Speed (`PID 0x0D`), and Session Peak Hold (`PK`) with long-press reset.
* **2. Diagnostics Screen:** Real-time 2×3 telemetry grid with mini progress bars for Short/Long-Term Fuel Trims (`STFT`, `LTFT`), Intake Air Temperature (`IAT`), Engine Load, Throttle Position (`TPS`), and Manifold Absolute Pressure (`MAP`), plus live anomaly status alerts (`FUEL TRIM WARN` / `IAT HIGH`).
* **3. DTC Alerts Screen:** Active stored (`Mode 03`) and pending (`Mode 07`) trouble codes decoded via a built-in 65+ SAE J2012 dictionary (`P/C/B/Uxxxx`), with short-press launch into the Misfire SOP Wizard and long-press `Mode 04` DTC clear with confirmation.

### Guided Cylinder Misfire Diagnostic SOP Wizard

![Cylinder Misfire Diagnostic SOP Wizard](docs/misfire_wizard_sop.png)

An interactive 5-step isolation workflow controlled via the **KY-040 rotary encoder** that automates `Mode 04` DTC clearing and on-demand `Mode 03 + Mode 07` re-scans across coil-swap and spark-plug-swap tests to pinpoint whether a misfire (`P030x`) is caused by a faulty ignition coil, spark plug, or fuel injector / mechanical issue—while instantly flagging `P035x` coil-circuit and `P0300` random-misfire faults.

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

![Wiring Diagram](docs/wiring_diagram.png)

> For full pin-to-pin connections, 2N3906 backlight circuit notes, and the 5-stage power-up checklist, see [Wiring Guide & Bench Verification Checklist](docs/wiring_and_bench_test.md).

| Subsystem | Component | Purpose |
|---|---|---|
| **MCU** | ESP32-S3-N16R8 | Dual-core Xtensa LX7, native TWAI (CAN) controller, 16MB Flash / 8MB PSRAM |
| **Display** | 2.8" ILI9341 SPI TFT (320×240) | Landscape dashboard display driven via SPI + LVGL |
| **CAN Interface** | SN65HVD230 | 3.3V CAN Bus transceiver for ISO 15765-4 communication |
| **User Controls** | KY-040 Rotary Encoder | Tactile screen switching, DTC scrolling, and long-press actions |
| **Auto-Dimming** | BH1750 + 2N3906 (PNP) | I²C ambient light sensing driving high-side PWM backlight control |
| **Power & Protection** | J1962 OBD-II, 2A Fuse, `1N5819`, `P6KE18A` TVS, 6–100V→5V Buck | Automotive 12V load-dump/transient clamping, reverse-polarity protection, and 5V regulation |
| **Battery Monitor** | 100kΩ / 22kΩ Divider + 100nF RC Filter | Safe scaled ADC sensing (16V → ~2.88V) for ignition-off detection & Deep Sleep entry |

---

## Repository Structure

```text
smart-obd-gauge/
├── firmware/
│   ├── main/                       # FreeRTOS app entry, task wiring & pinout (app_config.h)
│   └── components/
│       ├── obd_protocol/           # Pure C11 ISO 15765-4 PID & Mode 03/04 DTC parser
│       ├── obd_transport/          # Transport HAL, Mock ECU simulator & ESP32 TWAI CAN driver
│       ├── obd_telemetry/          # Polling state machine, alert flags & sleep detection
│       ├── ui_lvgl/                # 3-screen Motorsport LVGL 8.4 UI, themes & state machine
│       └── board_drivers/          # KY-040 encoder, BH1750+LEDC PWM backlight, ADC & board_math
├── tests/                          # 5 host-side C11 unit test suites (ASan / UBSan)
├── docs/                           # UI mockups, architecture diagrams & schematics
├── .github/workflows/ci.yml        # Host unit tests + ESP32-S3 firmware build & Wokwi artifact
├── diagram.json                    # Wokwi virtual hardware schematic (ESP32-S3 + ILI9341 + KY-040)
├── wokwi.toml                      # Wokwi for VS Code simulator configuration
└── Makefile                        # Unified host test build target (`make test`)
```

---

## Wokwi Simulation (Bench Preview)

You can simulate the compiled ESP32-S3 firmware (FreeRTOS, LVGL 8.4, Mock ECU, KY-040 encoder, and battery ADC sleep trigger) directly in VS Code before hardware assembly:

1. Build locally (`cd firmware && idf.py build && idf.py merge-bin -o smart_obd_gauge_merged.bin`) **or** download the `smart-obd-gauge-wokwi-firmware` artifact from GitHub Actions into `firmware/build/`.
2. Open the repository in VS Code with the **Wokwi Simulator** extension installed.
3. Run **`Wokwi: Start Simulator`** from the Command Palette (`Ctrl+Shift+P`).

---

## Project Roadmap

- [x] System architecture, automotive protection circuit design, and BOM verification
- [x] Pure C11 ISO 15765-4 PID & Mode 03/04 DTC parser (`obd_protocol`)
- [x] Host unit test suite with ASan/UBSan and GitHub Actions CI
- [x] Transport HAL (`obd_transport`) + deterministic Mock ECU simulator & TWAI CAN driver
- [x] Smart polling engine (`obd_telemetry`) with alert flags & Deep Sleep FSM
- [x] ESP-IDF S3 firmware skeleton with FreeRTOS tasks (`obd_poller`, `ui_task`, `power_mgr`) + CI firmware build
- [x] LVGL 3-screen Motorsport UI (`ui_lvgl`) + KY-040, BH1750+PWM backlight & battery ADC drivers (`board_drivers`)
- [x] Wokwi ESP32-S3 interactive simulation & automated CI merged-firmware artifact
- [ ] Bench verification, custom 3D-printed enclosure (Fusion 360), and in-vehicle CAN testing