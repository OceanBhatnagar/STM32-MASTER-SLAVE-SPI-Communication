# Hardware Setup & Wiring Guide

This document describes the electrical connections, voltage-level translation, and logic analyzer probing used to connect the **3.3V STM32F410RB Nucleo** master to the **5V Arduino** slave.

---

## 1. System Hardware Topology

```mermaid
flowchart LR
    subgraph MASTER["STM32 Nucleo-F410RB (3.3V Logic)"]
        PC13["PC13: User Button (Input)"]
        PB12["PB12: SPI2_NSS (AF5)"]
        PB13["PB13: SPI2_SCK (AF5)"]
        PB15["PB15: SPI2_MOSI (AF5)"]
    end

    subgraph SHIFTER["Logic Level Shifter (3.3V <-> 5V)"]
        LV["LV Side (3.3V Reference)"]
        HV["HV Side (5V Reference)"]
        LV <--> HV
    end

    subgraph SLAVE["Arduino Board (5V Logic)"]
        D10["Pin 10: SS (Input)"]
        D13["Pin 13: SCK (Input)"]
        D11["Pin 11: MOSI (Input)"]
        D12["Pin 12: MISO (Output)"]
    end

    subgraph LA["24 MHz USB Logic Analyzer"]
        CH["D0 / D1 / D3 -> Saleae Logic 2"]
    end

    PB12 --> LV
    PB13 --> LV
    PB15 --> LV
    HV --> D10
    HV --> D13
    HV --> D11
    LV -. "Probed Signals" .-> CH
```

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

In the verified hardware setup ([Project Photograph.jpg](../Project%20Photograph.jpg) and [Logic_Analyzer.png](../Logic_Analyzer.png)):

- **Instrument:** 24 MHz 8-channel USB Logic Analyzer running **Saleae Logic 2** with the built-in **SPI** protocol analyzer.
- **Observed Channel Mapping in `Logic_Analyzer.png`:**
  - `D0`: `SPI - Clock` (`SCK`)
  - `D1`: `SPI - MOSI` (data bytes)
  - `D3`: `SPI - Enable` (`NSS` / Chip Select, active-low)
- **Verification Criteria:**
  1. `Enable` (`NSS`) transitions **LOW** before the first clock burst and returns **HIGH** after the final byte finishes shifting out (`BSY == 0`).
  2. `Clock` (`SCK`) idles **LOW** (`CPOL = 0`) and samples on the rising edge (`CPHA = 0`).
  3. The first transmitted byte encodes the payload length (`0x05`), followed by the 5 ASCII characters `"Hello"`.
