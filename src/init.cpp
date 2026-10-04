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

static void init_joystick()
{
    //ADC: PA0 PA1
    GPIOA->MODER |= (0b11U << GPIO_MODER_MODE0_Pos) | (0b11U << GPIO_MODER_MODE1_Pos); // Analog mode
    // ADC: Clock
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN; 
    // --- DMA --- //
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
    while(DMA2_Stream0->CR & DMA_SxCR_EN);

    DMA2_Stream0->NDTR = 2; // X and Y 
    DMA2_Stream0->PAR = reinterpret_cast<uint32_t>(&(ADC1->DR));
    DMA2_Stream0->M0AR = (uint32_t)joystick_adc_buf;

    DMA2_Stream0->CR = 0;
    DMA2_Stream0->CR |= 0b000U << DMA_SxCR_CHSEL_Pos; // Channel 0;
    DMA2_Stream0->CR |= 0b01U << DMA_SxCR_MSIZE_Pos; // 16 bit
    DMA2_Stream0->CR |= 0b01U << DMA_SxCR_PSIZE_Pos; // 16 bit
    DMA2_Stream0->CR |= DMA_SxCR_MINC; // Increment
    DMA2_Stream0->CR |= DMA_SxCR_CIRC; // Circular mode
    DMA2_Stream0->CR |= DMA_SxCR_EN; // Enable

    // --- ADC --- //
    ADC->CCR |= 0b01U << ADC_CCR_ADCPRE_Pos; // Clock prescaler 4
    ADC1->SQR1 |= 0b0001U << ADC_SQR1_L_Pos; // 2 conversions
    ADC1->SQR3 |= 0U << ADC_SQR3_SQ1_Pos; // Sequence
    ADC1->SQR3 |= 1U << ADC_SQR3_SQ2_Pos;
    ADC1->SMPR2 |= (0b110U << ADC_SMPR2_SMP1_Pos) | (0b110U << ADC_SMPR2_SMP0_Pos); //144 cycles
    ADC1->CR1 |= ADC_CR1_SCAN; // Scan mode
    ADC1->CR2 |= ADC_CR2_DMA; // DMA enable
    ADC1->CR2 |= ADC_CR2_DDS;
    ADC1->CR2 |= ADC_CR2_CONT; // Continuous conversion mode
    ADC1->CR2 |= ADC_CR2_ADON; // ADC enable
    ADC1->CR2 |= ADC_CR2_SWSTART; // Start conversion

    // --- Buttons --- // 
    // PA2 PA6
    // GPIO
    GPIOA->PUPDR |= (0b01U << GPIO_PUPDR_PUPD6_Pos) | (0b01U << GPIO_PUPDR_PUPD2_Pos); // Pull-up
    // EXTI
    SYSCFG->EXTICR[0] &= ~(0xFU << (2 * 4)); 
    SYSCFG->EXTICR[1] &= ~(0xFU << ((6 - 4) * 4));
    EXTI->FTSR |= (EXTI_FTSR_TR6 | EXTI_FTSR_TR2); // Falling trigger
    EXTI->IMR |= (EXTI_IMR_MR6 | EXTI_IMR_MR2); // Interrupt enable;
    NVIC_SetPriority (EXTI2_IRQn, 6);
    NVIC_SetPriority (EXTI9_5_IRQn, 6);
    NVIC_EnableIRQ(EXTI2_IRQn);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}

static void init_motor()
{
    GPIOB->MODER |= (0b10U << GPIO_MODER_MODE4_Pos) | (0b10U << GPIO_MODER_MODE3_Pos); // PB3 && PB4 == Alternate func
    GPIOB->AFR[0] &= ~((0xFU << GPIO_AFRL_AFSEL3_Pos) | (0xFU << GPIO_AFRL_AFSEL4_Pos));
    GPIOB->AFR[0] |= (0b0001U << GPIO_AFRL_AFSEL3_Pos);
    GPIOB->AFR[0] |= (0b0010U << GPIO_AFRL_AFSEL4_Pos);
    GPIOB->OSPEEDR &= ~(GPIO_OSPEEDR_OSPEED3_Msk | GPIO_OSPEEDR_OSPEED4_Msk); // Очистка
    GPIOB->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED3_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED4_Pos);

    // PB3 X
    TIM2->PSC = 10 - 1; // 10 MHz
    TIM2->ARR = 1000 - 1; // Задает частоту
    TIM2->CCR2 = 500 - 1; // Заполнение

    TIM2->CCMR1 &= ~TIM_CCMR1_CC2S_Msk; // Канал 2 выход
    TIM2->CCMR1 |= (0b110U << TIM_CCMR1_OC2M_Pos); // PWM mode 1
    TIM2->CCMR1 |= TIM_CCMR1_OC2PE; // Preload
    TIM2->CR1 |= TIM_CR1_ARPE; // Буферизация
    
    // PB4 SP
    TIM3->PSC = 10 - 1; // 10 MHz
    TIM3->ARR = 1000 - 1; // Задает частоту
    TIM3->CCR1 = 500 - 1; // Заполнение

    TIM3->CCMR1 &= ~TIM_CCMR1_CC1S_Msk; // Канал 2 выход
    TIM3->CCMR1 |= (0b110U << TIM_CCMR1_OC1M_Pos); // PWM mode 1
    TIM3->CCMR1 |= TIM_CCMR1_OC1PE; // Preload
    TIM3->CR1 |= TIM_CR1_ARPE; // Буферизация

    // PA15 X DIR
    GPIOA->MODER &= ~(0b11U << GPIO_MODER_MODER15_Pos);
    GPIOA->MODER |= (0b01U << GPIO_MODER_MODER15_Pos); // Output
    GPIOA->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED15_Pos); // Fast speed
    GPIOA->BSRR |= GPIO_BSRR_BR15;
    // PB5 SP DIR
    GPIOB->MODER |= (0b01U << GPIO_MODER_MODER5_Pos); // Output
    GPIOB->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED5_Pos); // Fast speed
    GPIOB->BSRR |= GPIO_BSRR_BR5;
    // PA12 EN
    GPIOA->MODER |= (0b01U << GPIO_MODER_MODER12_Pos); // Output
    GPIOA->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED12_Pos); // Fast speed
    GPIOA->BSRR |= GPIO_BSRR_BS12;
}

void INIT(void){
    init_RCC();
    init_LOG();
    init_LED();
    init_joystick();
    init_SPI();
    init_motor();
    LOG_I("INIT", "Initialization complete");
}