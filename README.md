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
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Register map, SPI framing sequence, and driver API reference.
- [docs/HARDWARE.md](docs/HARDWARE.md) — Full wiring diagram, level-shifter rail setup, and Logic Analyzer channel mapping.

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

```mermaid
flowchart LR
    subgraph STM32["STM32F410RB Master (3.3V)"]
        BTN["Button PC13 (Active-Low)"]
        MAIN["Main.c"]
        SPI_DRV["spi_driver.c (SPI2)"]
        GPIO_DRV["interrupt_driver.c (GPIOB/C)"]
        BTN --> MAIN
        MAIN --> SPI_DRV
        MAIN --> GPIO_DRV
    end

    LVL["Logic Level Shifter (3.3V <-> 5V)"]
    LA["24 MHz Logic Analyzer (Saleae Logic 2)"]

    subgraph ARD["Arduino Slave (5V)"]
        SPI_HW["AVR Hardware SPI (SPCR/SPSR/SPDR)"]
        INO["SPI_Receive.ino"]
        SER["Serial Monitor (9600 baud)"]
        SPI_HW --> INO --> SER
    end

    SPI_DRV -- "PB12(NSS), PB13(SCK), PB15(MOSI)" --> LVL
    LVL -- "Pin 10(SS), Pin 13(SCK), Pin 11(MOSI)" --> SPI_HW
    LVL -. "Probed Channels (D0, D1, D3)" .-> LA
```

### Button-Triggered Transaction Sequence

```mermaid
sequenceDiagram
    participant User as "User Button (PC13)"
    participant Master as "STM32F410RB (SPI2)"
    participant Slave as "Arduino (SPI Slave)"

    Slave->>Slave: "Wait while digitalRead(SS) is HIGH"
    User->>Master: "Press PC13 (reads 0)"
    Master->>Master: "Debounce delay (500,000 cycles)"
    Master->>Slave: "Enable SPI2 (SPE=1) -> NSS driven LOW"
    Master->>Slave: "Send 1-byte length (0x05)"
    Slave->>Slave: "dataLen = SPI_SlaveReceive()"
    Master->>Slave: "Send 5-byte payload ('H','e','l','l','o')"
    Slave->>Slave: "Store bytes in dataBuff[500]"
    Master->>Master: "Wait SPI_BSY_FLAG == 0"
    Master->>Slave: "Disable SPI2 (SPE=0) -> NSS returns HIGH"
    Slave->>Slave: "Print 'Rcvd: Hello' & 'Length: 5'"
```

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
1. Ensure the 3.3V–5V logic level shifter and common `GND` are wired per [docs/HARDWARE.md](docs/HARDWARE.md).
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
