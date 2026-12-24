# Firmware & Driver Architecture

This document details the bare-metal register abstractions, SPI protocol framing, and peripheral drivers implemented for the **STM32F410RB** SPI Master and **Arduino** SPI Slave.

---

## 1. Layered Firmware Architecture

```mermaid
flowchart TB
    subgraph STM32["STM32F410RB Master (Bare-Metal C)"]
        MAIN["Application: Main.c"]
        SPIDRV["SPI Driver: spi_driver.c / .h"]
        GPIODRV["GPIO & EXTI Driver: interrupt_driver.c / .h"]
        MCU["MCU Register Map: stm32f410rb.h"]
        MAIN --> SPIDRV
        MAIN --> GPIODRV
        SPIDRV --> MCU
        GPIODRV --> MCU
    end

    subgraph ARDUINO["Arduino Slave (AVR C/C++)"]
        LOOP["Application: SPI_Receive.ino"]
        AVRSPI["AVR SPI Registers: SPCR / SPSR / SPDR"]
        UART["Serial Console: 9600 baud"]
        LOOP --> AVRSPI
        LOOP --> UART
    end

    STM32 -- "SPI Mode 0 (NSS, SCK, MOSI) via 3.3V-5V Shifter" --> ARDUINO
```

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

```mermaid
sequenceDiagram
    participant Btn as "User Button (PC13)"
    participant Master as "STM32F410RB (SPI2 Master)"
    participant Slave as "Arduino (SPI Slave)"
    participant Serial as "Serial Monitor (9600)"

    Slave->>Slave: "SPI_SlaveInit() -> SPCR = (1 << SPE)"
    Slave->>Serial: "Slave waiting for ss to go low"
    Note over Slave: "Blocks on while(digitalRead(SS))"

    Btn->>Master: "Button Pressed (PC13 == 0)"
    Master->>Master: "delay() (500,000 loop cycles)"
    Master->>Slave: "SPI_PeripheralControl(SPI2, 1) -> SPE=1, NSS LOW (SSOE=1)"
    Master->>Slave: "SPI_SEND_DATA(&Length, 1) -> 0x05"
    Slave->>Slave: "dataLen = SPI_SlaveReceive() -> 5"
    loop "5 bytes (i = 0 .. 4)"
        Master->>Slave: "SPI_SEND_DATA(user[i]) -> 'H', 'e', 'l', 'l', 'o'"
        Slave->>Slave: "dataBuff[i] = SPI_SlaveReceive()"
    end
    Master->>Master: "Wait SPI_BSY_FLAG == 0"
    Master->>Slave: "SPI_PeripheralControl(SPI2, 0) -> SPE=0, NSS HIGH"
    Slave->>Slave: "dataBuff[5] = '\\0'"
    Slave->>Serial: "Prints 'Rcvd: Hello' & 'Length: 5'"
```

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
