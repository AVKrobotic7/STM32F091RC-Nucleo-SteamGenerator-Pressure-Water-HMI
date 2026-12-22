# STM32F091RC-Nucleo-SteamGenerator-Pressure-Water-HMI


> *"Mundus parvus, sed digitalis"* — **AVKrobotics**

## 🎯 Project Goal

**STM32F091RC-Nucleo-SteamGenerator-Pressure-Water-HMI** is an embedded safety and process controller built on the **STM32 NUCLEO-F091RC (MB1136-C05)** board (`STM32F091RCT6`, ARM Cortex-M0 @ `40 MHz`). The system monitors steam pressure (`100–400 kPa` via a `24 V` `4–20 mA` current-loop transmitter), tracks water levels across the supply tank and steam boiler, drives the heater and feedwater pump relays, and displays real-time Cyrillic status screens and scrolling fault alerts on a character I2C LCD (**HD44780 / PCF8574**).

---

## 📸 Hardware, P&ID Diagram & Live Display Photos

### P&ID Process Diagram, Control Schematic & Assembled Board

| P&ID (Pipes & Instruments Diagram) | Steam Generator Control Schematic | STM32F091RC Nucleo Board (`MB1136-C05`) |
| :---: | :---: | :---: |
| ![P&ID Diagram](docs/PID.jpg) | ![Control Schematic](docs/NucleoF091_shem.jpg) | ![Nucleo Board](docs/board.jpg) |

### Live Character LCD Operation (Cyrillic CGRAM + Scrolling Alarm)

| Screen 1: Tank & Boiler Level 1 | Screen 2: Boiler Level 2 & Heater | Screen 3: Pump & Steam Pressure | Screen 4: Low-Water Scrolling Alert |
| :---: | :---: | :---: | :---: |
| ![Display 1](docs/screen1.jpg) | ![Display 2](docs/screen2.jpg) | ![Display 3](docs/screen3.jpg) | ![Display 4](docs/screen4.jpg) |

---

## 🏗 System Architecture Diagram

### Interactive Mermaid Diagram (Top-Down)

*(A standalone vector version is also provided in `docs/architecture.svg`.)*

```mermaid
flowchart TD
    subgraph SENSORS ["1. Field Sensors & 24V Current Loop"]
        direction LR
        P_SENS["24V Pressure Transmitter (4–20 mA)<br/>150 Ω Shunt Resistor → 0.60V..3.00V (100..400 kPa)"]
        L_TANK["Tank Water Probe (B40)<br/>PB2 (0V = Present / +3V = Empty)"]
        L_GEN1["Boiler Level 1 Probe (B90)<br/>PB3 (0V = Normal / +3V = Low)"]
        L_GEN2["Boiler High/Fault Probe (B91)<br/>PB4 (0V = OK / +3V = Fault)"]
    end

    subgraph RTOS ["2. STM32F091RCT6 FreeRTOS Kernel (40 MHz PLL)"]
        direction TB
        T_SENS["Task 1: sensorsTask (osPriorityNormal, 200 ms Cycle)<br/>• Read_ADC_Voltage() + IIR Filter (α = 0.20) → kPa<br/>• Hysteresis Control: Heater PB5 ON < 340 kPa / OFF > 380 kPa<br/>• Pump PB6 Interlocks & Fault Timers (5s / 20s / 120s Restart)"]
        MUTEX{{"Recursive Mutex: lcdMutex<br/>Thread-Safe shared_display_data[7][24]"}}
        T_DISP["Task 2: displayTask (osPriorityNormal, 300 ms Cycle)<br/>• Cycles 3 Status Screens every 2.4 s (Lines 1 & 2)<br/>• Smooth Left-Scrolling Cyrillic Alarm on Line 3<br/>• Live Bitmask Telemetry on Line 4"]

        T_SENS -->|"Write Strings & Alarm Flag"| MUTEX
        MUTEX -->|"Zero-Tear Read"| T_DISP
    end

    subgraph ACTUATORS ["3. Power Actuators & Cyrillic HMI"]
        direction LR
        RELAYS["Power Outputs<br/>• PB5: Steam Heater Relay<br/>• PB6: Feedwater Pump Relay"]
        LCD["HD44780 / PCF8574 I2C LCD<br/>• PA9 (SCL) & PA10 (SDA)<br/>• 8 Custom CGRAM Cyrillic Glyphs"]
    end

    P_SENS -->|"PA0 (ADC_IN0)"| T_SENS
    L_TANK --> T_SENS
    L_GEN1 --> T_SENS
    L_GEN2 --> T_SENS
    T_SENS ==>|"GPIO Output"| RELAYS
    T_DISP ==>|"I2C1 (0x27 / 0x3F)"| LCD
```

---

## 🔌 Hardware Pinout & Control Logic (`NUCLEO-F091RC`)

| Signal / Module | Function | STM32F091 Pin | GPIO / Peripheral Mode | Logic States & Display Text |
| :--- | :--- | :--- | :--- | :--- |
| **Pressure Sensor (`4–20 mA`)** | Steam Pressure (`100–400 kPa`) | **`PA0`** | `ADC1_IN0` (Analog, `150 Ω` shunt) | `< 340 kPa` → Heater ON (`PB5=1`); `> 380 kPa` → Heater OFF (`PB5=0`) |
| **Tank Sensor (`B40`)** | Supply Tank Water Level | **`PB2`** | `GPIO_Input` | `0 V` → `"Вода Бака +"`; `+3 V` → `"Вода Бака -"` (Pump `PB6=1`, `20 s` fault → Heater OFF) |
| **Boiler Level 1 (`B90`)** | Working Boiler Water Level | **`PB3`** | `GPIO_Input` | `0 V` → `"Вода Генератора1 +"`; `+3 V` → `"Вода Генератора1 -"` (`PB6=1`) |
| **Boiler Level 2 (`B91`)** | Upper / Fault Boiler Level | **`PB4`** | `GPIO_Input` | `0 V` → `"Вода Генератора2 +"`; `+3 V` → `"Авария +"` (`5 s` when `B90=1 & B91=1` → Heater OFF) |
| **Heater Control** | Steam Generator Heater Relay | **`PB5`** | `GPIO_Output` (`Push-Pull`) | `1` (`+3 V`) → `"Нагрев Генератора +"`; `0` → `"Нагрев Генератора -"` |
| **Pump Control** | Feedwater Pump Relay | **`PB6`** | `GPIO_Output` (`Push-Pull`) | `1` (`+3 V`) → `"Помпа Генератора +"`; `0` → `"Помпа Генератора -"` |
| **I2C LCD (`SCL` / `SDA`)** | Character Display (`PCF8574`) | **`PA9` / `PA10`** | `I2C1` (`AF4`, `Pull-Up`) | Auto-detects `0x27` / `0x3F`, `5×8` CGRAM Cyrillic |
| **Debug UART (`TX` / `RX`)** | Virtual COM Port (ST-LINK) | **`PA2` / `PA3`** | `USART2` (`115200 bps`) | Diagnostic serial output |

---

## ⚙️ STM32CubeMX Project Configuration (`Projekt14.ioc`)

1. **MCU & Board Selection:**
   * Board: **`NUCLEO-F091RC` (`MB1136-C05`)**, MCU: **`STM32F091RCT6`** (`LQFP64`).
2. **Clock Configuration:**
   * Source: `HSI48` (`48 MHz`) → `PREDIV /6` (`8 MHz`) → `PLLMUL ×5` → **`SYSCLK = 40 MHz`**, `HCLK = 40 MHz`, `PCLK1 = 40 MHz`.
   * `I2C1` Clock Source: `HSI` (`8 MHz`), Timing register: `0x00201D2B` (`100 kHz` Standard Mode).
3. **Middleware → `FREERTOS` (`CMSIS_V2`):**
   * **Task 1:** Name = `sensorsTask`, Priority = `osPriorityNormal`, Stack = `256 Words` (`1024 B`), Entry = `StartSensorsTask`.
   * **Task 2:** Name = `displayTask`, Priority = `osPriorityNormal`, Stack = `256 Words` (`1024 B`), Entry = `StartDisplayTask`.
   * **Mutex:** Name = `lcdMutex` (Recursive Mutex protecting `shared_display_data`).
4. **Analog → `ADC` (`ADC1`):**
   * Channel `IN0` (`PA0`), `12-bit` resolution, Right Alignment, `ContinuousConvMode = ENABLE`.
5. **GPIO Configuration:**
   * Inputs: `PB2` (`B40`), `PB3` (`B90`), `PB4` (`B91`).
   * Outputs: `PB5` (Heater), `PB6` (Pump), `PA5` (`LD2` Green LED).

---

## 💻 Software Architecture & Automation Logic (`app_tasks.c`)

1. **4–20 mA Pressure Scaling & Hysteresis (`100–400 kPa`):**
   * Across a **`150 Ω`** precision shunt resistor, a `4–20 mA` loop produces **`0.60 V` (`4 mA` = `100 kPa` atmospheric baseline)** to **`3.00 V` (`20 mA` = `400 kPa` full scale)**.
   * Formula: `current_ma = (filtered_voltage / 150.0f) * 1000.0f`; `pressure_kpa = 100.0f + ((current_ma - 4.0f) * (300.0f / 16.0f))`.
   * **Heater Hysteresis:** Turns heater ON (`PB5 = 1`) when `pressure_kpa < 340.0f` (provided no active fault is latched) and turns heater OFF (`PB5 = 0`) when `pressure_kpa > 380.0f`.
2. **Safety Interlocks & Auto-Recovery Timers:**
   * **Boiler Water Level (`B90` / `PB3`):** When water drops (`PB3 == 1`), turns feedwater pump ON (`PB6 = 1`); when normal (`PB3 == 0`), turns pump OFF (`PB6 = 0`).
   * **Overfill / Sensor Conflict Fault (`B90 == 1 && B91 == 1`):** Starts a **5-second** timer; if both sensors remain active for `5 s`, latches an alarm, cuts heater power (`PB5 = 0`), and schedules a full system reset/recovery after **120 seconds**.
   * **Dry Supply Tank Fault (`B40 == 1` / `PB2 == 1`):** Starts a **20-second** timer; if tank remains empty for `20 s`, stops pump (`PB6 = 0`), cuts heater power (`PB5 = 0`), triggers the scrolling warning `"ВКЛЮЧИТЬ ПОДАЧУ ВОДЫ"` on Line 3, and restarts the cycle after **120 seconds**.
3. **Hardware Bring-Up Checklist:**
   * **Display Contrast:** If the backlight turns on without visible text (or shows solid blocks on Row 1), adjust the blue potentiometer on the `PCF8574` I2C backpack.
   * **Custom Cyrillic CGRAM (`lcd_cyr.c`):** Loads 8 custom 5×8 bitmaps (`Б, Г, Д, Ж, Ч, П, И, Л`) into CGRAM `0x40..0x7F` and resets cursor to DDRAM (`0x80`) so Cyrillic strings render cleanly without UTF-8 corruption.

---

## 👨‍💻 Author & Platform

* **Author:** AVKrobotics 
* **Location:** Kyiv, Ukraine
* **Hardware Platform:** STMicroelectronics **NUCLEO-F091RC (`MB1136-C05`)** (`STM32F091RCT6`, ARM Cortex-M0 @ `40 MHz`, `256 KB Flash`, `32 KB SRAM`) + **HD44780 / PCF8574 I2C LCD** + `24 V` `4–20 mA` Pressure Transmitter (`150 Ω` shunt)
* **IDE & Toolchain:** STM32CubeIDE / STM32CubeMX (`arm-none-eabi-gcc`, FreeRTOS CMSIS-RTOS v2)
* **Release Date:** December 22, 2026
