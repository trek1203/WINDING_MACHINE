#include "init.hpp"

static void init_RCC() // 100 MHz
    { 
        RCC->CR |= RCC_CR_HSEON; //External clocking 25MHz
        while(!(RCC->CR & RCC_CR_HSERDY)); //waiting for readiness
        FLASH->ACR = (FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_LATENCY_3WS);

        RCC->PLLCFGR = (25U << RCC_PLLCFGR_PLLM_Pos)    | // M = 25
                 (200U << RCC_PLLCFGR_PLLN_Pos)   | // N = 200
                 (0b00U << RCC_PLLCFGR_PLLP_Pos)  | // P = 2 
                 (4U << RCC_PLLCFGR_PLLQ_Pos)     | // Q = 4
                 RCC_PLLCFGR_PLLSRC_HSE; 

        RCC->CR |= RCC_CR_PLLON;
        while(!(RCC->CR & RCC_CR_PLLRDY));

        RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
        RCC->CFGR |= (RCC_CFGR_PPRE1_DIV2); 
        
        RCC->CFGR |= RCC_CFGR_SW_PLL;
        while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

        SystemCoreClock = 100000000UL;

        //GPIO
        RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN 
                  | RCC_AHB1ENR_GPIOBEN 
                  | RCC_AHB1ENR_GPIOCEN;

        // --- DMA2 --- //
        RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
        __DSB();

        // --- SYSCFG --- //
        RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN; 

        // --- TIMERS --- //
        RCC->APB1ENR |= RCC_APB1ENR_TIM2EN; // Timer 2
        RCC->APB1ENR |= RCC_APB1ENR_TIM3EN; // Timer 3
        RCC->APB1ENR |= RCC_APB1ENR_TIM4EN; // Timer 4
        RCC->APB1ENR |= RCC_APB1ENR_TIM5EN; // Timer 5

        // --- USART --- //
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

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

void INIT(void){
    init_RCC();
    init_LOG();
    init_LED();
    init_joystick();
    init_SPI();
    init_motor();
    init_switch();
    init_flash();
    init_estop();
    LOG_I("INIT", "Initialization complete");
}