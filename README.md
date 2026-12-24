<div align="center">

# STM32 Master to Arduino Slave SPI Communication

**Bare-metal register-level STM32F410RB SPI & GPIO/EXTI drivers communicating with an AVR Arduino SPI slave via a 3.3V–5V logic level shifter, validated with a USB Logic Analyzer.**

[![MCU](https://img.shields.io/badge/MCU-STM32F410RB-03234B?style=for-the-badge&logo=stmicroelectronics&logoColor=white)](CODE/Drivers/Inc/stm32f410rb.h)
[![Slave](https://img.shields.io/badge/Slave-Arduino%20SPI-00979D?style=for-the-badge&logo=arduino&logoColor=white)](CODE/Arduino/SPI_Receive.ino)
[![Language](https://img.shields.io/badge/Firmware-Bare--Metal%20C-A8B9CC?style=for-the-badge&logo=c&logoColor=black)](CODE/Src/Main.c)
[![Protocol](https://img.shields.io/badge/Protocol-SPI%20Mode%200-FF6F00?style=for-the-badge)](#3-protocol--firmware-architecture)
[![Validation](https://img.shields.io/badge/Verified-Saleae%20Logic%202-2E7D32?style=for-the-badge)](#4-logic-analyzer-validation)
[![License](https://img.shields.io/badge/License-MIT-blue?style=for-the-badge)](LICENSE)

[Overview](#1-overview) • [Specifications](#2-at-a-glance-specifications) • [Architecture](#3-protocol--firmware-architecture) • [Hardware & Pinout](#4-hardware--pinout) • [Logic Analyzer](#5-logic-analyzer-validation) • [Build & Flash](#6-build-flash--usage) • [Repository Structure](#7-repository-structure)

</div>

---

<p align="center">
  <img src="Project%20Photograph.jpg" alt="STM32 Nucleo-F410RB, breadboard logic level shifter, 24 MHz logic analyzer, and Arduino SPI slave test bench" width="720">
</p>

---

## 1. Overview

This repository implements an end-to-end **SPI Master–Slave communication link** between an **STM32F410RB Nucleo** board (Master) and an **Arduino** board (Slave), without relying on STM32 HAL/CubeMX-generated peripheral drivers.

All STM32 register definitions (`GPIO`, `SPI`, `EXTI`, `SYSCFG`, `NVIC`), clock enables, and blocking data transfer routines are written directly against the STM32F410RB memory map in `CODE/Drivers/`. Pressing the STM32 user button (`PC13`) transmits a length-prefixed `"Hello"` frame over `SPI2` through a **3.3V-to-5V logic level shifter** to the Arduino, which decodes the stream via hardware `SPCR`/`SPSR`/`SPDR` registers and prints the result over UART (`9600` baud).

For deeper technical documentation, see:
- [docs/ARCHITECTURE.md](#reference-architecture) — Register map, SPI framing sequence, and driver API reference.
- [docs/HARDWARE.md](#reference-hardware) — Full wiring diagram, level-shifter rail setup, and Logic Analyzer channel mapping.

---

## 2. At-a-Glance Specifications

| Parameter | Configuration in Code | Source |
| :--- | :--- | :--- |
| **SPI Master MCU** | STM32F410RB (`SPI2` on `APB1`, `0x40003800U`) | [stm32f410rb.h](CODE/Drivers/Inc/stm32f410rb.h), [Main.c](CODE/Src/Main.c) |
| **SPI Slave Target** | Arduino (`SPCR = (1 << SPE)`, hardware slave mode) | [SPI_Receive.ino](CODE/Arduino/SPI_Receive.ino) |
| **SPI Mode & Frame** | Mode 0 (`CPOL = 0`, `CPHA = 0`), 8-bit DFF, Full-Duplex | [Main.c](CODE/Src/Main.c#L43-L55) |
| **Clock Prescaler** | `SPI_SCLK_DIV8` (`f_PCLK / 8`) | [spi_driver.h](CODE/Drivers/Inc/spi_driver.h#L71) |
| **Slave Select (NSS)** | Hardware managed (`SSM_HARDWARE`, `SSOE = 1` on `PB12`) | [Main.c](CODE/Src/Main.c#L52-L87) |
| **Trigger Input** | `PC13` User Button (active-low polling + loop debounce) | [Main.c](CODE/Src/Main.c#L72-L93) |
| **Transmitted Payload** | 1-byte length header (`0x05`) + `"Hello"` (5 bytes) | [Main.c](CODE/Src/Main.c#L80-L101) |
| **Arduino Serial Output** | UART at `9600` baud (`dataBuff[500]`) | [SPI_Receive.ino](CODE/Arduino/SPI_Receive.ino#L8-L48) |
| **Voltage Translation** | 3.3V (STM32) ↔ 5V (Arduino) Logic Level Shifter | [Project Photograph.jpg](Project%20Photograph.jpg) |

---

## 3. Protocol & Firmware Architecture

### System Signal & Driver Flow

<p align="center">
  <img src="docs/images/architecture_roadmap.png" alt="System Architecture & Engineering Stack" width="100%" />
</p>


### Button-Triggered Transaction Sequence


- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "Wait while digitalRead(SS) is HIGH"
- "User Button (PC13)" → "STM32F410RB (SPI2)" — "Press PC13 (reads 0)"
- "STM32F410RB (SPI2)" → "STM32F410RB (SPI2)" — "Debounce delay (500,000 cycles)"
- "STM32F410RB (SPI2)" → "Arduino (SPI Slave)" — "Enable SPI2 (SPE=1) -> NSS driven LOW"
- "STM32F410RB (SPI2)" → "Arduino (SPI Slave)" — "Send 1-byte length (0x05)"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "dataLen = SPI_SlaveReceive()"
- "STM32F410RB (SPI2)" → "Arduino (SPI Slave)" — "Send 5-byte payload ('H','e','l','l','o')"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "Store bytes in dataBuff[500]"
- "STM32F410RB (SPI2)" → "STM32F410RB (SPI2)" — "Wait SPI_BSY_FLAG == 0"
- "STM32F410RB (SPI2)" → "Arduino (SPI Slave)" — "Disable SPI2 (SPE=0) -> NSS returns HIGH"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "Print 'Rcvd: Hello' & 'Length: 5'"



---

## 4. Hardware & Pinout

### Master–Slave Wiring Map

| Signal | STM32F410RB (`GPIOB`) | STM32 Pin Config | Level Shifter | Arduino Pin | Arduino Config |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **NSS / SS** | `PB12` (`SPI2_NSS`) | `AF5`, Push-Pull, High Speed, `SSOE=1` | 3.3V ↔ 5V | `10` (`SPI_SS`) | `INPUT` |
| **SCK** | `PB13` (`SPI2_SCK`) | `AF5`, Push-Pull, High Speed, Mode 0 | 3.3V ↔ 5V | `13` (`SPI_SCK`) | `INPUT` |
| **MOSI** | `PB15` (`SPI2_MOSI`) | `AF5`, Push-Pull, High Speed | 3.3V ↔ 5V | `11` (`SPI_MOSI`) | `INPUT` |
| **MISO** | `PB14` (`SPI2_MISO`) | *(Commented out in `Main.c`)* | *(Optional)* | `12` (`SPI_MISO`) | `OUTPUT` |
| **Trigger** | `PC13` (`GPIOC`) | `GPIOMODE_INPUT`, `NOPULL` | — | — | — |

### Custom Register & Driver Highlights

- **`stm32f410rb.h`**: Defines `GPIO_REGDEF_t`, `SPI_REGDEF_t`, `EXTI_REGDEF_t`, `SYSCFG_REGDEF_t`, NVIC `ISER`/`ICER`/`Priority` pointers, and `IRQ_NO_SPI1`/`IRQ_NO_SPI2`.
- **`spi_driver.c`**: Implements `SPI_init` (clock enable for `SPI1`/`SPI2`/`SPI5` + `SPI_CR1`), `SPI_PeripheralControl` (with `BSY` timeout guard on disable), `SSI_config`, `SSOE_config`, `SPI_GETFLAG`, `SPI_SEND_DATA` (8/16-bit DFF + `OVR` clear), and `SPI_RECEIVE_DATA`.
- **`interrupt_driver.c`**: Implements `GPIO_init` (Standard + `EXTI` edge-triggered interrupt setup via `SYSCFG->EXTICR`), pin/port read/write/toggle, and NVIC IRQ config/priority/handling.

---

## 5. Logic Analyzer Validation

SPI signal integrity, chip-select framing, and timing were captured using a **24 MHz USB Logic Analyzer** and decoded in **Saleae Logic 2** with the **SPI** protocol analyzer enabled (`D0`: Clock, `D1`: MOSI, `D3`: Enable/NSS):

<p align="center">
  <img src="Logic_Analyzer.png" alt="Saleae Logic 2 SPI capture showing SCK, MOSI, Enable channels and decoded analyzer table" width="760">
</p>

---

## 6. Build, Flash & Usage

### Prerequisites
- **STM32CubeIDE** (or ARM GCC toolchain configured for `STM32F410RB`)
- **Arduino IDE** (targeting your 5V Arduino board, e.g., Arduino Uno)
- **Hardware**: STM32 Nucleo-F410RB, Arduino board, 3.3V–5V bidirectional logic level shifter, breadboard, jumper wires, and (optional) 24 MHz USB Logic Analyzer + Saleae Logic 2.

### Step 1 — Flash the Arduino Slave
1. Open [CODE/Arduino/SPI_Receive.ino](CODE/Arduino/SPI_Receive.ino) in **Arduino IDE**.
2. Select your Arduino board and COM port, then click **Upload**.
3. Open **Serial Monitor** at **9600 baud**. You should see:
   ```text
   Slave Initialized
   Slave waiting for ss to go low
   ```

### Step 2 — Build & Flash the STM32 Master
1. Create or open an STM32CubeIDE C project targeting **STM32F410RB**.
2. Add `CODE/Drivers/Inc` to the compiler include paths (`-I`) and include `CODE/Src/Main.c`, `CODE/Drivers/Src/spi_driver.c`, and `CODE/Drivers/Src/interrupt_driver.c` in the build.
3. Build the project and flash it to the **STM32 Nucleo-F410RB** via ST-LINK.

### Step 3 — Run & Verify
1. Ensure the 3.3V–5V logic level shifter and common `GND` are wired per [docs/HARDWARE.md](#reference-hardware).
2. Press the user button (`PC13`) on the Nucleo board.
3. Observe the Arduino Serial Monitor output:
   ```text
   Rcvd:
   Hello
   Length:5
   ```

---

## 7. Repository Structure

```text
STM32-MASTER-SLAVE-SPI-Communication/
├── CODE/
│   ├── Arduino/
│   │   └── SPI_Receive.ino            # Arduino hardware SPI slave receiver & UART logger
│   ├── Drivers/
│   │   ├── Inc/
│   │   │   ├── stm32f410rb.h          # STM32F410RB peripheral base addresses & register structs
│   │   │   ├── spi_driver.h           # SPI handle, config macros, and API prototypes
│   │   │   └── interrupt_driver.h     # GPIO/EXTI handle, mode macros, and API prototypes
│   │   └── Src/
│   │       ├── spi_driver.c           # Bare-metal SPI initialization & blocking TX/RX driver
│   │       └── interrupt_driver.c     # Bare-metal GPIO, EXTI, and NVIC driver
│   └── Src/
│       └── Main.c                     # STM32 SPI2 master application triggered by PC13 button
├── docs/
│   ├── ARCHITECTURE.md                # Register map, sequence flow, and API documentation
│   └── HARDWARE.md                    # Pinout table, level-shifter wiring, and LA setup
├── Logic_Analyzer.png                 # Saleae Logic 2 SPI waveform & protocol analyzer capture
├── Project Photograph.jpg             # Bench photo (Nucleo-F410RB, breadboard, LA, Arduino)
├── .gitignore                         # STM32CubeIDE, Arduino, and OS build ignores
├── LICENSE                            # MIT License (c) 2026 Ocean Bhatnagar
└── README.md                          # Project overview and documentation
```

---

## 8. Engineering Highlights & Roadmap

### Engineering Highlights
- **Zero-HAL Bare-Metal Drivers**: Direct manipulation of `RCC`, `GPIOx`, `SYSCFG`, `EXTI`, `NVIC`, and `SPIx` registers built from the STM32F410RB reference memory map.
- **Hardware NSS Synchronization**: Uses `SSOE` (`SPI_CR2` bit 2) combined with a `BSY`-flag guard inside `SPI_PeripheralControl()` so `NSS` frames every transaction cleanly without manual GPIO toggling.
- **Cross-Voltage Signal Integrity**: Bridges 3.3V ARM Cortex-M4 logic to 5V AVR logic cleanly, verified end-to-end with hardware protocol decoding.

### Planned Enhancements
- Implement the interrupt-driven SPI APIs already declared in `spi_driver.h` (`SPI_SEND_DATA_INTERRUPT`, `SPI_RECEIVE_DATA_INTERRUPT`, `SPI_IRQHandling`).
- Enable `PB14` (`SPI2_MISO`) for full-duplex bidirectional command/ACK exchange using `SPI_SlaveTransmit()`.
- Replace the busy-wait debounce loop in `Main.c` with EXTI interrupt handling on `PC13` via `interrupt_driver.c`.

---

<div align="center">

**Built by [Ocean Bhatnagar](https://github.com/OceanBhatnagar)** • Licensed under the [MIT License](LICENSE)

</div>


<a id="reference-architecture"></a>
<details>
<summary>Engineering reference — Architecture</summary>

# Firmware & Driver Architecture

This document details the bare-metal register abstractions, SPI protocol framing, and peripheral drivers implemented for the **STM32F410RB** SPI Master and **Arduino** SPI Slave.

---

## 1. Layered Firmware Architecture


- Application: Main.c → SPI Driver: spi_driver.c / .h
- Application: Main.c → GPIO & EXTI Driver: interrupt_driver.c / .h
- SPI Driver: spi_driver.c / .h → MCU Register Map: stm32f410rb.h
- GPIO & EXTI Driver: interrupt_driver.c / .h → MCU Register Map: stm32f410rb.h
- Application: SPI_Receive.ino → AVR SPI Registers: SPCR / SPSR / SPDR
- Application: SPI_Receive.ino → Serial Console: 9600 baud
- STM32F410RB Master (Bare-Metal C) -- "SPI Mode 0 (NSS, SCK, MOSI) via 3.3V-5V Shifter" → Arduino Slave (AVR C/C++)



---

## 2. STM32F410RB Register-Level Header (`stm32f410rb.h`)

The custom device header maps bus segments, peripheral base addresses, and NVIC registers without relying on STM32 HAL or CMSIS:

| Domain | Defined Base Addresses / Structs |
| :--- | :--- |
| **Memory Map** | `FLASH_BASEADDR` (`0x08000000U`), `SRAM_BASEADDR` (`0x20000000U`), `ROM_BASEADDR` (`0x1FFF0000U`) |
| **Bus Segments** | `APB1` (`0x40000000U`), `APB2` (`0x40010000U`), `AHB1` (`0x40020000U`) |
| **GPIO (`AHB1`)** | `GPIOA` (`0x40020000U`), `GPIOB` (`0x40020400U`), `GPIOC` (`0x40020800U`), `GPIOH` (`0x40021C00U`) via `GPIO_REGDEF_t` |
| **SPI (`APB1`/`APB2`)** | `SPI1` (`0x40013000U`), `SPI2` (`0x40003800U`), `SPI5` (`0x40015000U`) via `SPI_REGDEF_t` |
| **EXTI & SYSCFG (`APB2`)** | `EXTI` (`0x40013C00U`), `SYSCFG` (`0x40013800U`) via `EXTI_REGDEF_t` and `SYSCFG_REGDEF_t` |
| **NVIC** | `NVIC_ISER0..3` (`0xE000E100`+), `NVIC_ICER0..3` (`0xE000E180`+), `NVIC_Priority` (`0xE000E400`) |

---

## 3. SPI Frame & Communication Sequence

In `CODE/Src/Main.c`, the STM32 polls the onboard user button on `PC13` (active-low). Once pressed and software-debounced, it executes a length-prefixed SPI transaction in **Mode 0** (`CPOL = 0`, `CPHA = 0`) with 8-bit frames (`SPI_DFF_8B`) and `f_PCLK / 8` clock prescaler (`SPI_SCLK_DIV8`).


- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "SPI_SlaveInit() -> SPCR = (1 << SPE)"
- "Arduino (SPI Slave)" → "Serial Monitor (9600)" — "Slave waiting for ss to go low"
- Note on Slave: "Blocks on while(digitalRead(SS))"
- "User Button (PC13)" → "STM32F410RB (SPI2 Master)" — "Button Pressed (PC13 == 0)"
- "STM32F410RB (SPI2 Master)" → "STM32F410RB (SPI2 Master)" — "delay() (500,000 loop cycles)"
- "STM32F410RB (SPI2 Master)" → "Arduino (SPI Slave)" — "SPI_PeripheralControl(SPI2, 1) -> SPE=1, NSS LOW (SSOE=1)"
- "STM32F410RB (SPI2 Master)" → "Arduino (SPI Slave)" — "SPI_SEND_DATA(&Length, 1) -> 0x05"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "dataLen = SPI_SlaveReceive() -> 5"
- loop "5 bytes (i = 0 .. 4)"
- "STM32F410RB (SPI2 Master)" → "Arduino (SPI Slave)" — "SPI_SEND_DATA(user[i]) -> 'H', 'e', 'l', 'l', 'o'"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "dataBuff[i] = SPI_SlaveReceive()"
- end
- "STM32F410RB (SPI2 Master)" → "STM32F410RB (SPI2 Master)" — "Wait SPI_BSY_FLAG == 0"
- "STM32F410RB (SPI2 Master)" → "Arduino (SPI Slave)" — "SPI_PeripheralControl(SPI2, 0) -> SPE=0, NSS HIGH"
- "Arduino (SPI Slave)" → "Arduino (SPI Slave)" — "dataBuff[5] = '\\0'"
- "Arduino (SPI Slave)" → "Serial Monitor (9600)" — "Prints 'Rcvd: Hello' & 'Length: 5'"



---

## 4. Driver API Reference

### 4.1 SPI Driver (`spi_driver.h` / `spi_driver.c`)

| Function | Status | Description |
| :--- | :--- | :--- |
| `SPI_init(SPI_HANDLE_t *SPIHandle)` | Implemented | Disables `SPE`, enables `RCC` peripheral clock for `SPI1`/`SPI2`/`SPI5`, and configures `SPI_CR1` (`MSTR`, `BIDIMODE`/`RXONLY`, `BR[5:3]`, `DFF`, `CPOL`, `CPHA`, `SSM`). |
| `SPI_PeripheralControl(SPI_REGDEF_t *pSPIx, uint8_t EnorDi)` | Implemented | Sets `SPE` (`CR1` bit 6) to enable, or waits for `BSY` (`SR` bit 7, timeout `10000`) before clearing `SPE`. |
| `SSI_config(SPI_REGDEF_t *pSPIx, uint8_t EnorDi)` | Implemented | Sets or clears `SSI` (`CR1` bit 8) for software slave management. |
| `SSOE_config(SPI_REGDEF_t *pSPIx, uint8_t EnorDi)` | Implemented | Sets or clears `SSOE` (`CR2` bit 2) to enable hardware `NSS` output in master mode. |
| `SPI_GETFLAG(SPI_REGDEF_t *pSPIx, uint32_t FlagName)` | Implemented | Checks `SPI_TXE_FLAG` (`1<<1`), `SPI_RXE_FLAG` (`1<<0`), or `SPI_BSY_FLAG` (`1<<7`) in `SPI_SR`. |
| `SPI_SEND_DATA(SPI_REGDEF_t *pSPIx, uint8_t *TX_Buffer, uint32_t Len)` | Implemented | Blocking 8-bit or 16-bit (`DFF`) transmit loop; clears `OVR` via `SPI_DR`/`SPI_SR` read and waits for `BSY` clear. |
| `SPI_RECEIVE_DATA(SPI_REGDEF_t *pSPIx, uint8_t *RX_Buffer, uint32_t Len)` | Implemented | Blocking 8-bit or 16-bit (`DFF`) receive loop polling `SPI_RXE_FLAG`. |
| `SPI_IRQCONFIG`, `SPI_IRQPriority`, `SPI_IRQHandling`, `SPI_SEND_DATA_INTERRUPT`, `SPI_RECEIVE_DATA_INTERRUPT` | Declared in `.h` | Prototypes reserved for interrupt-driven non-blocking SPI transfers (not yet implemented in `spi_driver.c`). |

### 4.2 GPIO & EXTI Driver (`interrupt_driver.h` / `interrupt_driver.c`)

| Function | Status | Description |
| :--- | :--- | :--- |
| `GPIO_init(GPIO_HANDLE_t *pGPIOHandle)` | Implemented | Configures `MODER` (Input, Output, AltFunction, Analog) or `EXTI` edge triggers (`FTSR`/`RTSR`, `SYSCFG->EXTICR`, `EXTI->IMR`), plus `OSPEEDER`, `PUPDR`, `OTYPER`, and `AFR[0..1]`. |
| `GPIO_INPUT_PINREAD` / `GPIO_INPUT_PORTREAD` | Implemented | Reads single pin or full 16-bit port from `IDR`. |
| `GPIO_OUTPUT_PINWRITE` / `PORTWRITE` / `TOGGLEPIN` | Implemented | Writes or toggles pins via `ODR`. |
| `GPIO_IRQCONFIG` / `GPIO_IRQPriority` / `GPIO_IRQHandling` | Implemented | Configures NVIC `ISER`/`ICER`, interrupt priority registers, and clears pending `EXTI->PR` flag. |
| `GPIO_deinit(GPIO_REGDEF_t *pGPIOx)` | Declared in `.h` | Prototype reserved for peripheral reset (not yet implemented in `interrupt_driver.c`). |

### 4.3 Arduino Slave (`CODE/Arduino/SPI_Receive.ino`)

- **`SPI_SlaveInit()`**: Sets `SCK`, `MOSI`, `SS` as `INPUT`, `MISO` as `OUTPUT`, and sets `SPCR = (1 << SPE)` to enable AVR hardware SPI in slave mode.
- **`SPI_SlaveReceive()`**: Polls `while(!(SPSR & (1<<SPIF)))` and returns `SPDR`.
- **`SPI_SlaveTransmit(char data)`**: Helper to load `SPDR` and wait for `SPIF` (available for future full-duplex response).


</details>


<a id="reference-hardware"></a>
<details>
<summary>Engineering reference — Hardware</summary>

# Hardware Setup & Wiring Guide

This document describes the electrical connections, voltage-level translation, and logic analyzer probing used to connect the **3.3V STM32F410RB Nucleo** master to the **5V Arduino** slave.

---

## 1. System Hardware Topology


- LV Side (3.3V Reference) <→ HV Side (5V Reference)
- PB12: SPI2_NSS (AF5) → LV Side (3.3V Reference)
- PB13: SPI2_SCK (AF5) → LV Side (3.3V Reference)
- PB15: SPI2_MOSI (AF5) → LV Side (3.3V Reference)
- HV Side (5V Reference) → Pin 10: SS (Input)
- HV Side (5V Reference) → Pin 13: SCK (Input)
- HV Side (5V Reference) → Pin 11: MOSI (Input)



---

## 2. Pin-to-Pin Wiring Table

| Signal | STM32F410RB Pin | STM32 Configuration | Level Shifter | Arduino Pin | Arduino Direction |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **NSS / SS** (Chip Select) | `PB12` | `AF5` (`SPI2_NSS`), Push-Pull, High Speed, Hardware `SSOE=1` | LV ↔ HV | `10` (`SPI_SS`) | `INPUT` |
| **SCK** (Serial Clock) | `PB13` | `AF5` (`SPI2_SCK`), Push-Pull, High Speed, `CPOL=0`, `CPHA=0` | LV ↔ HV | `13` (`SPI_SCK`) | `INPUT` |
| **MOSI** (Master Out Slave In) | `PB15` | `AF5` (`SPI2_MOSI`), Push-Pull, High Speed | LV ↔ HV | `11` (`SPI_MOSI`) | `INPUT` |
| **MISO** (Master In Slave Out) | `PB14` *(commented out in `Main.c`)* | Reserved (`AF5`) | LV ↔ HV *(optional)* | `12` (`SPI_MISO`) | `OUTPUT` |
| **User Trigger Button** | `PC13` | `GPIOMODE_INPUT`, `NOPULL`, Active-Low | — | — | — |
| **Power & Ground** | `3V3` / `GND` | Reference rail for LV side + common ground | `LV = 3.3V`, `HV = 5V`, `GND` | `5V` / `GND` | Reference rail for HV side + common ground |

> [!IMPORTANT]
> **Voltage Compatibility:** The STM32F410RB operates at **3.3V** while standard AVR Arduino boards (e.g., Arduino Uno) operate at **5V**. Always route `NSS`, `SCK`, `MOSI` (and `MISO` if enabled) through the 3.3V-to-5V logic level shifter and tie both boards' `GND` rails together on the breadboard.

---

## 3. Logic Analyzer Setup & Capture Notes

In the verified hardware setup ([Project Photograph.jpg](Project%20Photograph.jpg) and [Logic_Analyzer.png](Logic_Analyzer.png)):

- **Instrument:** 24 MHz 8-channel USB Logic Analyzer running **Saleae Logic 2** with the built-in **SPI** protocol analyzer.
- **Observed Channel Mapping in `Logic_Analyzer.png`:**
  - `D0`: `SPI - Clock` (`SCK`)
  - `D1`: `SPI - MOSI` (data bytes)
  - `D3`: `SPI - Enable` (`NSS` / Chip Select, active-low)
- **Verification Criteria:**
  1. `Enable` (`NSS`) transitions **LOW** before the first clock burst and returns **HIGH** after the final byte finishes shifting out (`BSY == 0`).
  2. `Clock` (`SCK`) idles **LOW** (`CPOL = 0`) and samples on the rising edge (`CPHA = 0`).
  3. The first transmitted byte encodes the payload length (`0x05`), followed by the 5 ASCII characters `"Hello"`.


</details>
