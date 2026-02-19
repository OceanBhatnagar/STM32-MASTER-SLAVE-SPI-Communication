
#include<spi_driver.h>
#include<stdint.h>

void SPI_init(SPI_HANDLE_t *SPIHandle){

    // NULL CHECK
    if(SPIHandle == NULL || SPIHandle->pSPIx == NULL) return;

    // DISABLE SPI BEFORE CONFIGURATION
    SPIHandle->pSPIx->SPI_CR1 &= ~(1<<6);

    // RCC SPI CLOCK ENABLE based on instance
    if(SPIHandle->pSPIx == SPI1){
        uint32_t *RCC_SPI = (uint32_t*)0x40023844;  // APB2ENR
        *RCC_SPI &= ~(1<<12);
        *RCC_SPI |=  (1<<12);  // SPI1 bit 12
    }
    else if(SPIHandle->pSPIx == SPI2){
        uint32_t *RCC_SPI = (uint32_t*)0x40023840;  // APB1ENR
        *RCC_SPI &= ~(1<<14);
        *RCC_SPI |=  (1<<14);  // SPI2 bit 14
    }
    else if(SPIHandle->pSPIx == SPI5){
        uint32_t *RCC_SPI = (uint32_t*)0x40023844;  // APB2ENR
        *RCC_SPI &= ~(1<<20);
        *RCC_SPI |=  (1<<20);  // SPI5 bit 20
    }

    // CLEAR CR1 BEFORE CONFIGURATION
    uint32_t temp = 0;

    // DEVICE MODE — bit 2 (MSTR)
    temp |= SPIHandle->SPI_CONFIG.SPI_DeviceMode << 2;

    // BUS CONFIG
    if(SPIHandle->SPI_CONFIG.SPI_BusConfig == SPI_FULL_DUPLEX){
        temp &= ~(1<<15);        // BIDIMODE = 0
    }
    else if(SPIHandle->SPI_CONFIG.SPI_BusConfig == SPI_HALF_DUPLEX){
        temp |= (1<<15);         // BIDIMODE = 1
    }
    else if(SPIHandle->SPI_CONFIG.SPI_BusConfig == SPI_SIMPLEX_RX){
        temp &= ~(1<<15);        // BIDIMODE = 0
        temp |=  (1<<10);        // RXONLY = 1
    }

    // SPEED — BR bits [5:3]
    temp |= SPIHandle->SPI_CONFIG.SPI_Speed << 3;

    // DFF — bit 11
    temp |= SPIHandle->SPI_CONFIG.SPI_DFF << 11;

    // CPHA — bit 0
    temp |= SPIHandle->SPI_CONFIG.SPI_CPHA << 0;

    // CPOL — bit 1
    temp |= SPIHandle->SPI_CONFIG.SPI_CPOL << 1;

    // SSM — bit 9
    temp |= SPIHandle->SPI_CONFIG.SPI_SSM << 9;

    // WRITE TO CR1
    SPIHandle->pSPIx->SPI_CR1 = temp;
}

void SPI_PeripheralControl(SPI_REGDEF_t *pSPIx, uint8_t EnorDi){
    if(pSPIx == NULL) return;

    if(EnorDi == 1){
        pSPIx->SPI_CR1 |= (1<<6);   // SPE = 1
    }else{
        // WAIT FOR BSY TO CLEAR BEFORE DISABLING
        uint32_t timeout = 10000;
        while((pSPIx->SPI_SR & (1<<7)) && timeout > 0){
            timeout--;
        }
        pSPIx->SPI_CR1 &= ~(1<<6);  // SPE = 0 — NSS goes high
    }
}
void SSI_config(SPI_REGDEF_t *pSPIx,uint8_t EnorDi){
	if(EnorDi==1){
			pSPIx->SPI_CR1 |=(1<<8);
		}
		else{
			pSPIx->SPI_CR1 &=~(1<<8);
		}
}

void SSOE_config(SPI_REGDEF_t *pSPIx,uint8_t EnorDi){
	if(EnorDi==1){
				pSPIx->SPI_CR2 |=(1<<2);
			}
			else{
				pSPIx->SPI_CR2 &=~(1<<2);
			}
}

uint8_t SPI_GETFLAG(SPI_REGDEF_t *pSPIx, uint32_t FlagName){
    if(pSPIx == NULL) return FLAG_RESET;
    if((pSPIx->SPI_SR & FlagName) == FlagName){  // exact match safer
        return FLAG_SET;
    }
    return FLAG_RESET;
}

void SPI_SEND_DATA(SPI_REGDEF_t *pSPIx, uint8_t *TX_Buffer, uint32_t Len){
	 // NULL CHECK
    if(pSPIx == NULL || TX_Buffer == NULL || Len == 0) return;

    while(Len > 0){
    	 // WAIT UNTIL TXE FLAG IS SET
        while(SPI_GETFLAG(pSPIx, SPI_TXE_FLAG) == FLAG_RESET);

        if(pSPIx->SPI_CR1 & (1<<11)){
        	  // CHECK DFF BIT 11
            *(volatile uint16_t*)&pSPIx->SPI_DR = *((uint16_t*)TX_Buffer);
            TX_Buffer += 2;
            Len -= 2;
        }else{
        	 // 8BIT DFF
            *(volatile uint8_t*)&pSPIx->SPI_DR = *TX_Buffer;
            TX_Buffer++;
            Len--;
        }

        // CLEAR OVR FLAG — read DR then SR
        __attribute__((unused)) uint32_t temp;
        temp = pSPIx->SPI_DR;
        temp = pSPIx->SPI_SR;
    }

    // WAIT UNTIL BSY FLAG IS CLEARED
    while(SPI_GETFLAG(pSPIx, SPI_BSY_FLAG));
}
void SPI_RECEIVE_DATA(SPI_REGDEF_t *pSPIx, uint8_t *RX_Buffer, uint32_t Len){

    // NULL CHECK
    if(pSPIx == NULL || RX_Buffer == NULL || Len == 0) return;

    while(Len > 0){
        // WAIT UNTIL RXNE FLAG IS SET
        while(SPI_GETFLAG(pSPIx, SPI_RXE_FLAG) == FLAG_RESET);  // fixed macro name

        // CHECK DFF BIT 11
        if(pSPIx->SPI_CR1 & (1<<11)){
            // 16BIT DFF
            *((uint16_t*)RX_Buffer) = (uint16_t)pSPIx->SPI_DR;  // explicit cast
            RX_Buffer += 2;      // correct pointer advance
            Len -= 2;            // correct length decrement
        }
        else{
            // 8BIT DFF
            *RX_Buffer = *(volatile uint8_t*)&pSPIx->SPI_DR;  // force 8bit read
            RX_Buffer++;         // correct pointer advance
            Len--;               // correct length decrement
        }
    }
}

