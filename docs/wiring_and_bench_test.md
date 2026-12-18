# Wiring Guide & Bench Verification Checklist

Complete pin-to-pin wiring reference for **Smart OBD-II Automotive Gauge** (matching `firmware/main/app_config.h`) and a staged power-up checklist to verify hardware safely before vehicle installation.

![Wiring Diagram](wiring_diagram.png)

---

## 1. Master ESP32-S3 Pinout Table

| Subsystem | Module / Pin | ESP32-S3 Pin | `app_config.h` Macro | Notes |
|---|---|---|---|---|
| **TFT Display (SPI2)** | `MOSI` (SDI) | `GPIO 11` | `PIN_TFT_MOSI` | 40 MHz SPI2 DMA |
| | `SCK` (CLK) | `GPIO 12` | `PIN_TFT_SCLK` | |
| | `MISO` (SDO) | `GPIO 13` | `PIN_TFT_MISO` | Optional readback |
| | `CS` | `GPIO 10` | `PIN_TFT_CS` | |
| | `DC` (A0) | `GPIO 9` | `PIN_TFT_DC` | |
| | `RESET` | `GPIO 14` | `PIN_TFT_RST` | |
| | `LED` (Backlight) | `GPIO 15` *(via 2N3906)* | `PIN_TFT_BL_PWM` | Active-low 5 kHz LEDC PWM (see §2) |
| | `VCC` / `GND` | `5V` (or `3.3V`) / `GND` | — | Check module `J1` jumper (open = `5V` via onboard LDO, closed = `3.3V`) |
| **Rotary Encoder (KY-040)** | `CLK` | `GPIO 16` | `PIN_ENC_CLK` | Quadrature ISR (internal pull-up) |
| | `DT` | `GPIO 17` | `PIN_ENC_DT` | Quadrature ISR (internal pull-up) |
| | `SW` | `GPIO 21` | `PIN_ENC_SW` | Active-low push button |
| | `+` (`VCC`) / `GND` | **`3.3V`** / `GND` | — | **Must use 3.3V** (never 5V on ESP32-S3 GPIOs) |
| **Light Sensor (BH1750)** | `SDA` | `GPIO 8` | `PIN_I2C_SDA` | I²C0, 100 kHz |
| | `SCL` | `GPIO 18` | `PIN_I2C_SCL` | I²C0, 100 kHz |
| | `ADDR` (`ADD`) | `GND` | — | Sets I²C address to `0x23` (`BH1750_I2C_ADDR`) |
| | `VCC` / `GND` | `3.3V` / `GND` | — | |
| **CAN Transceiver (SN65HVD230)** | `CTX` (`D`) | `GPIO 4` | `PIN_CAN_TX` | Native TWAI TX (500 kbps) |
| | `CRX` (`R`) | `GPIO 5` | `PIN_CAN_RX` | Native TWAI RX (500 kbps) |
| | `VCC` / `GND` | **`3.3V`** / `GND` | — | SN65HVD230 is a 3.3V transceiver |
| | `CANH` / `CANL` | OBD-II Pin 6 / Pin 14 | — | Twisted pair recommended |
| **Battery Monitor (ADC1)** | Divider midpoint | `GPIO 1` | `PIN_BATT_ADC` | `ADC1_CH0`, 100kΩ / 22kΩ + 100nF (see §4) |

---

## 2. Backlight High-Side PWM Switch (2N3906 PNP)

`board_backlight.c` drives `GPIO 15` with **inverted (active-low)** 5 kHz PWM (`0` = 100% brightness, `1023` = OFF).

> **Important:** Connect the 2N3906 **Emitter to `3.3V`** (not `5V`). Because ESP32-S3 GPIOs output `3.3V` max, a `5V` emitter would leave $V_{BE} = -1.7\text{V}$ and prevent the PNP from turning completely OFF.

**2N3906 TO-92 Pinout** *(flat face toward you, legs pointing down: Left = `E`, Middle = `B`, Right = `C`)*:
- **Emitter (`E`)** → `3.3V` rail
- **Base (`B`)** → `1 kΩ` resistor → `GPIO 15` (`PIN_TFT_BL_PWM`)
  - *Recommended:* add a `10 kΩ` pull-up resistor between **Base (`B`)** and **`3.3V`** so the screen stays dark during reset/boot before LEDC initializes.
- **Collector (`C`)** → ILI9341 `LED` pin

---

## 3. Automotive Power & Protection Stage (12V → 5V)

```text
OBD-II Pin 16 (+12V) ──▶ [ 2A Fuse ] ──▶ [ 1N5819 (▶|) ] ──┬──▶ [ Buck 6–100V → 5V ] ──▶ ESP32-S3 5V
                                                           │
                                                     [ P6KE18A TVS ]  (cathode/band to +12V, anode to GND)
                                                           │
                                                   [ 100kΩ / 22kΩ ] ──▶ GPIO 1 (PIN_BATT_ADC)
                                                           │
OBD-II Pin 4 & 5 (GND) ────────────────────────────────────┴──▶ Common GND (Buck GND + ESP32-S3 GND)
```

- **1N5819 Schottky diode:** Silver cathode band faces **toward the Buck/TVS** (blocks reverse polarity).
- **P6KE18A TVS diode:** Cathode band connects to the **+12V protected rail**, anode to **GND** (clamps load-dump spikes above ~18V).
- **USB Bench Safety Rule:** Never power the ESP32-S3 from both the **5V Buck** and a **PC USB cable** at the same time unless an isolation Schottky diode is inline on the Buck 5V output.

---

## 4. Battery Voltage Divider (`GPIO 1` / `ADC1_CH0`)

Matches `app_config.h` (`BATT_DIVIDER_R_TOP_OHM = 100000.0f`, `BATT_DIVIDER_R_BOT_OHM = 22000.0f`):

- **Top resistor (`R_top`):** `100 kΩ` from the protected +12V rail (after fuse & `1N5819`) to **ADC Node**.
- **Bottom resistor (`R_bot`):** `22 kΩ` from **ADC Node** to `GND`.
- **Filter capacitor:** `100 nF` ceramic capacitor from **ADC Node** to `GND` (filters alternator ripple).
- **ADC Node** → `GPIO 1`.

**Expected voltages at `GPIO 1`:**
- `11.6V` (sleep cutoff `BATT_LOW_SLEEP_CUTOFF_V`) → **`2.09V`**
- `12.6V` (engine off, healthy battery) → **`2.27V`**
- `14.4V` (alternator charging) → **`2.60V`**
- `16.0V` (over-voltage margin) → **`2.89V`** *(safely under ESP32-S3 3.3V limit)*

---

## 5. Staged Bench Verification Checklist

Follow these stages in order—**do not wire everything at once before verifying power rails.**

### Stage 1 — Power Rail Test (No ESP32 Connected)
- [ ] Apply 12V bench supply to the input side of the 2A fuse + GND.
- [ ] Measure **Buck output** with a multimeter: verify **`5.0V ± 0.1V`** (adjust trimpot if adjustable).
- [ ] Measure **ADC divider midpoint** with a multimeter: at `12.0V` input, verify **`~2.16V`** (must be `< 3.0V`).
- [ ] Disconnect 12V power before wiring logic components.

### Stage 2 — ESP32-S3 Bare USB Flash
- [ ] Ensure `firmware/main/app_config.h` has `APP_USE_MOCK_ECU 1` and `APP_ENABLE_REAL_DEEP_SLEEP 0`.
- [ ] Connect ESP32-S3 via USB-C to PC and flash:
  ```powershell
  cd firmware
  idf.py set-target esp32s3
  idf.py build flash monitor
  ```
- [ ] Confirm Serial Monitor prints `Smart OBD-II Gauge booting...` and `Transport initialized: MOCK ECU simulator`.

### Stage 3 — Display & Backlight (`ILI9341` + `2N3906`)
- [ ] Unplug USB, wire the ILI9341 SPI pins (`GPIO 9–14`) and `2N3906` backlight stage (`GPIO 15`).
- [ ] Reconnect USB and verify all 3 Motorsport screens auto-cycle every 5 seconds in crisp 320×240 landscape without color inversion or mirroring.

### Stage 4 — Controls & Auto-Dimming (`KY-040` + `BH1750`)
- [ ] Unplug USB, wire `KY-040` (`GPIO 16, 17, 21` on `3.3V`) and `BH1750` (`GPIO 8, 18` on `3.3V`, `ADDR → GND`).
- [ ] Reconnect USB and confirm Serial Monitor prints `BH1750 ambient light sensor online (addr 0x23)`.
- [ ] Cover the BH1750 with your hand and shine a phone flashlight on it: verify smooth backlight dimming and automatic **Night ↔ Day** theme switch (`<120 Lux` / `>250 Lux`).
- [ ] Turn the KY-040 knob to switch screens manually (stops auto-cycle), short-press to toggle Day/Night, and hold 2 seconds twice on the DTC screen to confirm `ECU confirmed DTCs cleared`.

### Stage 5 — Vehicle CAN Bus Transition
- [ ] Wire `SN65HVD230` (`GPIO 4` TX, `GPIO 5` RX, `3.3V`, `GND`) and OBD-II J1962 (`Pin 6` CANH, `Pin 14` CANL, `Pin 16` +12V, `Pin 4/5` GND).
- [ ] Note on `120 Ω` termination: Most SN65HVD230 boards include an onboard `120 Ω` resistor; on a vehicle bus that is already terminated at both ends (`~60 Ω` measured between Pin 6 and Pin 14 with ignition OFF), test communication first—if bus errors appear, remove the onboard `120 Ω` resistor on the transceiver.
- [ ] Set `APP_USE_MOCK_ECU 0` (and `APP_DEMO_AUTO_CYCLE_SCREENS 0`) in `firmware/main/app_config.h`, rebuild, and flash before plugging into the car.
