# Bare-Metal Automated Beverage Dispenser (ESP32-C3 / RISC-V)

> [Versión en Español](README.es.md)

**100% bare-metal embedded C firmware** for the **ESP32-C3 (RISC-V)** microcontroller—built without FreeRTOS, ESP-IDF, Arduino, or HAL libraries. All hardware control (GPIO, 12-bit SAR ADC, UART telemetry, and Watchdog Timers) is implemented via direct memory-mapped register access, custom RISC-V startup assembly (`crt0.S`), and a custom linker script (`linker.ld`).

Developed for **Digital Systems II (Sistemas Digitales 2)** at **Universidad Argentina de la Empresa (UADE)** by **Felipe Fradusco** & **Nicolás Ferrando Mayer**.

---

## Key Highlights

- **Pure Bare-Metal C & RISC-V Assembly:** Custom `_start` entry point (`crt0.S`), `.bss` zeroing, `.data` copy from Flash to DRAM, and custom memory layout (`linker.ld`).
- **Direct Memory-Mapped Register Control:** Manual configuration of `GPIO`, `APB_SARADC` (12-bit one-time conversion), `UART0` (baud rate, 8N1 framing, TX FIFO), and `TIMG0`/`TIMG1`/`RTC_CNTL` watchdogs.
- **3-State Finite State Machine (FSM):** Deterministic control flow (`WAIT_CUP → SELECT_DRINK → DISPENSE`) handling cup detection, drink selection, tank safety interlock, and solenoid relay actuation.
- **Hardware-Firmware Debugging:** Resolved erratic relay/LED switching caused by high-impedance boot pins via safe pre-enable output initialization and incremental bring-up.

---

## System Architecture

```mermaid
flowchart LR
    LDR["LDR Sensor<br/>(GPIO0 / ADC1_CH0)"] --> MCU["ESP32-C3<br/>(RISC-V Bare-Metal)"]
    POT["Potentiometer<br/>(GPIO1 / ADC1_CH1)"] --> MCU
    BTN["Confirm Button<br/>(GPIO19 / Digital In)"] --> MCU
    TANK["Capacitive Tank Sensor<br/>(GPIO9 / Digital In)"] --> MCU

    MCU --> RLA["Relay A · Valve A<br/>(GPIO4)"]
    MCU --> RLB["Relay B · Valve B<br/>(GPIO5)"]
    MCU --> LED["Selection LED<br/>(GPIO10)"]
    MCU --> UART["UART0 Telemetry<br/>(115200 8N1)"]
```

## Finite State Machine (FSM)

```mermaid
stateDiagram-v2
    [*] --> WAIT_CUP
    WAIT_CUP --> SELECT_DRINK : Cup detected (LDR < threshold)
    SELECT_DRINK --> WAIT_CUP : Cup removed
    SELECT_DRINK --> DISPENSE : Button pressed & Tank OK
    DISPENSE --> SELECT_DRINK : Button released / Tank low
    DISPENSE --> WAIT_CUP : Cup removed (Relays OFF)
```

---

## Hardware Pinout

| Peripheral / Function | Pin | Mode | Description |
| :--- | :--- | :--- | :--- |
| **Cup Sensor (LDR)** | `GPIO0` | Analog Input (`ADC1_CH0`) | Voltage divider detecting cup presence |
| **Drink Selector (Pot)** | `GPIO1` | Analog Input (`ADC1_CH1`) | Selects Drink A (`< 2048`) or Drink B (`>= 2048`) |
| **Relay A (Solenoid)** | `GPIO4` | Digital Output | Controls Beverage A valve |
| **Relay B (Solenoid)** | `GPIO5` | Digital Output | Controls Beverage B valve |
| **Tank Level Sensor** | `GPIO9` | Digital Input | Safety interlock preventing dry dispensing |
| **Selection LED** | `GPIO10` | Digital Output | Visual indicator of selected beverage |
| **Confirm Button** | `GPIO19` | Digital Input (active-low) | Triggers dispensing while held |

---

## Memory-Mapped Peripherals Used

| Peripheral | Base Address | Key Registers Programmed |
| :--- | :--- | :--- |
| **GPIO** | `0x60004000` | `GPIO_OUT_W1TS`, `GPIO_OUT_W1TC`, `GPIO_ENABLE_W1TS`, `GPIO_ENABLE_W1TC`, `GPIO_IN` |
| **APB SARADC** | `0x60040000` | `APB_SARADC_ONETIME_SAMPLE_REG`, `APB_SARADC_1_DATA_STATUS_REG` |
| **UART0** | `0x60000000` | `UART_FIFO_REG`, `UART_CLKDIV_REG`, `UART_STATUS_REG`, `UART_CONF0_REG` |
| **TIMG0 / TIMG1 WDT** | `0x6001F000` / `0x60020000` | `WDTCONFIG0..5`, `WDTFEED`, `WDTWPROTECT` |
| **RTC / Super WDT** | `0x60008000` | `RTC_CNTL_WDTCONFIG0`, `RTC_CNTL_WDTWPROTECT`, `RTC_CNTL_SWD_CONF` |

---

## Repository Structure

```text
dispenser-baremetal/
├── src/
│   ├── main.c                   # Bare-metal drivers (WDT, GPIO, ADC, UART) & 3-state FSM
│   └── startup.S                # Minimal alternative startup assembly
├── crt0.S                       # RISC-V startup routine (stack, gp, .bss, .data -> main)
├── linker.ld                    # Custom ESP32-C3 memory layout (IRAM, DRAM, IROM, DROM)
├── build.sh                     # Freestanding riscv32-esp-elf-gcc build script
├── flash.sh                     # Flash helper script
└── README.md / README.es.md     # Bilingual documentation
```

---

## Build & Flash

### Prerequisites
- `riscv32-esp-elf-gcc` (RISC-V toolchain, e.g. from ESP-IDF)
- `esptool.py`
- ESP32-C3 DevKit board

### Compile & Flash
```bash
# Export RISC-V toolchain environment
. $HOME/esp/esp-idf/export.sh

# Build ELF and flashable BIN image
./build.sh

# Flash to ESP32-C3
./flash.sh /dev/ttyUSB0

# Monitor UART0 telemetry (115200 baud)
python3 -m serial.tools.miniterm /dev/ttyUSB0 115200
```
