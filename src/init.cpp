#include "init.hpp"

static void init_RCC() // 100 MHz
    { 
        RCC->CR |= RCC_CR_HSEON; //External clocking 25MHz
        while(!(RCC->CR & RCC_CR_HSERDY)); //waiting for readiness
        FLASH->ACR = (FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_LATENCY_1WS);
        RCC->CFGR |= RCC_CFGR_SW_HSE; //As main clocki>ng
        while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSE);
        SystemCoreClock = 25000000UL;

        //GPIO
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN 
                  | RCC_AHB1ENR_GPIOBEN 
                  | RCC_AHB1ENR_GPIOCEN;
}

static void init_LED() // PC13 LED
{
    GPIOC->MODER |= (0b01U << GPIO_MODER_MODER13_Pos);  // Output
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT13;
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED13_Msk; // Middle speed
    GPIOC->OSPEEDR |= (0b01U << GPIO_OSPEEDR_OSPEED13_Pos);   
}

static void init_SPI()
{
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    // --- GPIO --- //
    // PA5 (SCK) & PA7 (MOSI)
    GPIOA->MODER &= ~(GPIO_MODER_MODER5_Msk | GPIO_MODER_MODER7_Msk);
    GPIOA->MODER |= (0b10U << GPIO_MODER_MODER5_Pos) | (0b10U << GPIO_MODER_MODER7_Pos);
    GPIOA->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED5_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED7_Pos);
    GPIOA->AFR[0] &= ~((0xFU << (5 * 4)) | (0xFU << (7 * 4))); 
    GPIOA->AFR[0] |= (5U << (5 * 4)) | (5U << (7 * 4));      
    // PA3 (CS) & PA4 (DC)
    GPIOA->MODER &= ~(GPIO_MODER_MODER3_Msk | GPIO_MODER_MODER4_Msk);
    GPIOA->MODER |= (0b01U << GPIO_MODER_MODER3_Pos) | (0b01U << GPIO_MODER_MODER4_Pos); // Output
    GPIOA->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED3_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED4_Pos); // High speed
    // PB0 (RST)
    GPIOB->MODER &= ~GPIO_MODER_MODER0_Msk;
    GPIOB->MODER |= (0b01U << GPIO_MODER_MODER0_Pos); // Output
    GPIOB->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED0_Pos); // High speed
    // PA3 & PA4 & PB0 = 1
    GPIOA->BSRR |= GPIO_BSRR_BS3 | GPIO_BSRR_BS4;
    GPIOB->BSRR |= GPIO_BSRR_BS0;
    // --- SPI --- //
    SPI1->CR1 = 0;
    SPI1->CR1 |= (0b000U << SPI_CR1_BR_Pos); // SPI Speed
    SPI1->CR1 |= SPI_CR1_CPOL | SPI_CR1_CPHA; // Mode 3
    //SPI1->CR1 &= ~(SPI_CR1_CPOL | SPI_CR1_CPHA); // Mode 0
    SPI1->CR1 |= SPI_CR1_MSTR; // Master mode
    SPI1->CR1 |= SPI_CR1_SSM | SPI_CR1_SSI; // NSS off
    SPI1->CR2 |= SPI_CR2_TXDMAEN;
    SPI1->CR1 |= SPI_CR1_SPE; // Enable

    // --- DMA2 --- //
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    __DSB();
    DMA2_Stream5->CR &= ~DMA_SxCR_EN;
    while(DMA2_Stream5->CR & DMA_SxCR_EN);
    DMA2_Stream5->CR = 0;
    DMA2_Stream5->FCR = 0;
    DMA2_Stream5->CR |= ((0b011U << DMA_SxCR_CHSEL_Pos) | DMA_SxCR_MINC | (0b01U << DMA_SxCR_DIR_Pos) | DMA_SxCR_TCIE);
    //DMA2_Stream5->CR |= ((0b01U << DMA_SxCR_MSIZE_Pos) | (0b01U << DMA_SxCR_PSIZE_Pos));
    DMA2_Stream5->PAR = reinterpret_cast<uint32_t>(&(SPI1->DR));
    NVIC_SetPriority(DMA2_Stream5_IRQn, 6);
    NVIC_EnableIRQ(DMA2_Stream5_IRQn);
}

static void init_BUT()
{
    GPIOA->MODER &= ~(0b11U << (0 * 2)); 
    GPIOA->OTYPER &= ~(1U << 0);
    GPIOA->OSPEEDR &= ~(0b11U << (0 * 2));
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(0b11 << (0 * 2))) | (0b01U << (0 * 2));
}

void INIT(void){
    init_RCC();
    init_LED();
    init_SPI();
    init_BUT();
}