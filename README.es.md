# Dispenser Automático de Bebidas Bare-Metal (ESP32-C3 / RISC-V)

> [English Version](README.md)

Firmware **100% bare-metal en C** para el microcontrolador **ESP32-C3 (RISC-V)**, desarrollado sin sistema operativo ni frameworks (sin ESP-IDF, FreeRTOS ni Arduino). Todo el control de hardware (GPIO, ADC SAR de 12 bits, telemetría UART0 y Watchdog Timers) se realiza mediante acceso directo a registros mapeados en memoria, código de arranque en ensamblador RISC-V (`crt0.S`) y linker script propio (`linker.ld`).

Proyecto final de **Sistemas Digitales 2** — **Universidad Argentina de la Empresa (UADE)** — **Felipe Fradusco** y **Nicolás Ferrando Mayer**.

---

## Características Principales

- **Bare-Metal puro en C y Assembly RISC-V:** Rutina de arranque propia (`crt0.S`) con inicialización de stack, limpieza de `.bss`, copia de `.data` y mapa de memoria personalizado (`linker.ld`).
- **Control a nivel de registros:** Configuración manual de `GPIO`, `APB_SARADC` (conversión de 12 bits), `UART0` (baudrate, trama 8N1, FIFO TX) y deshabilitación de watchdogs (`TIMG0`, `TIMG1`, `RTC_CNTL`).
- **Máquina de Estados Finita (FSM) de 3 etapas:** Flujo determinístico (`WAIT_CUP → SELECT_DRINK → DISPENSE`) con detección de vaso, selección de bebida, bloqueo por nivel de tanque y control de electroválvulas por relé.
- **Resolución de fallas hardware/firmware:** Se eliminó la activación errática de relés/LEDs por pines en alta impedancia al arranque inicializando salidas en estado seguro previo al `ENABLE` y validando cada periférico de forma incremental.

---

## Arquitectura del Sistema

```mermaid
flowchart LR
    LDR["Sensor LDR<br/>(GPIO0 / ADC1_CH0)"] --> MCU["ESP32-C3<br/>(RISC-V Bare-Metal)"]
    POT["Potenciómetro<br/>(GPIO1 / ADC1_CH1)"] --> MCU
    BTN["Botón Confirmación<br/>(GPIO19 / Entrada)"] --> MCU
    TANK["Sensor Nivel Tanque<br/>(GPIO9 / Entrada)"] --> MCU

    MCU --> RLA["Relé A · Válvula A<br/>(GPIO4)"]
    MCU --> RLB["Relé B · Válvula B<br/>(GPIO5)"]
    MCU --> LED["LED Selección<br/>(GPIO10)"]
    MCU --> UART["Telemetría UART0<br/>(115200 8N1)"]
```

## Máquina de Estados (FSM)

```mermaid
stateDiagram-v2
    [*] --> WAIT_CUP
    WAIT_CUP --> SELECT_DRINK : Vaso detectado (LDR < umbral)
    SELECT_DRINK --> WAIT_CUP : Vaso retirado
    SELECT_DRINK --> DISPENSE : Botón presionado + Tanque OK
    DISPENSE --> SELECT_DRINK : Botón liberado / Tanque bajo
    DISPENSE --> WAIT_CUP : Vaso retirado (Relés OFF)
```

---

## Pinout del Hardware

| Periférico / Función | Pin | Modo | Descripción |
| :--- | :--- | :--- | :--- |
| **Sensor de Vaso (LDR)** | `GPIO0` | Entrada Analógica (`ADC1_CH0`) | Divisor resistivo para detección de vaso |
| **Selector de Bebida** | `GPIO1` | Entrada Analógica (`ADC1_CH1`) | Selecciona Bebida A (`< 2048`) o Bebida B (`>= 2048`) |
| **Relé A (Electroválvula)** | `GPIO4` | Salida Digital | Activa válvula de Bebida A |
| **Relé B (Electroválvula)** | `GPIO5` | Salida Digital | Activa válvula de Bebida B |
| **Sensor Nivel de Tanque** | `GPIO9` | Entrada Digital | Enclavamiento de seguridad ante tanque vacío |
| **LED de Selección** | `GPIO10` | Salida Digital | Indicador visual de bebida seleccionada |
| **Botón de Dispensado** | `GPIO19` | Entrada Digital (activo bajo) | Habilita el dispensado mientras se presiona |

---

## Compilación y Flasheo

```bash
# Exportar toolchain RISC-V (ESP-IDF)
. $HOME/esp/esp-idf/export.sh

# Compilar binario bare-metal
./build.sh

# Flashear en ESP32-C3
./flash.sh /dev/ttyUSB0

# Monitorear telemetría UART0 (115200 baud)
python3 -m serial.tools.miniterm /dev/ttyUSB0 115200
```
