Микроконтроллер -- STM32F411CEU6
Среда -- VScode
Программатор -- Jlink
Тулчейн -- arm-gcc-none-eabi
Генератор сборки -- CMake
Язык -- C++

src/display.* -- драйвер дисплея
src/init.* -- инициализация МК
src/interrupt.* -- прерывание, генерирующее LCD_Clk
src/main.* -- счётчик
src/spi.* -- драйвер программного SPI

diagramm/* -- диаграммы SPI и Clk, снятые лог. анализатором

.vscode/* -- настройки среды и дебагера

tools/* -- настройки jlink

vendor/* -- файлы производителя 

После копирования этого шаблона при необходимости очистить ${PROJECT_SOURCE_DIR}/build и выполнить команды сборки: 
cmake ..     -DCMAKE_TOOLCHAIN_FILE=../arm-gcc-toolchain.cmake     -DCMAKE_BUILD_TYPE=Debug -G Ninja
ninja


# Распиновка 

## Джойстики
```diff
+ Джойстик Back
+ 
+ GND -> GND
+ +5V -> +3.3V
+ vRy -> PA0
+ SW  -> PA6
+

- Джойстик Enter
-
- GND -> GND
- +5V -> +3.3V
- vRx -> PA1
- SW  -> PA2
```

## Дисплей
GND -> GND
Vcc -> +3.3V
SCL -> PA5
SDA -> PA7 
RST -> PB0
DC  -> PA4
CS  -> PA3
BL  -> GND

## Драйвера двигателей
```diff
+ Драйвер шпинделя
+
+ DIR  -> PB5
+ STP  -> PB4
+ SLP  -> +3.3V
+ RST  -> +3.3V
+ M2   -> +3.3V
+ M1   -> GND
+ M0   -> GND
+ EN   -> PA12
+ GND  -> GND
+ FLT  -> NC
+ 2A   -> Оранжевый
+ 1A   -> Белый
+ 1B   -> Жёлтый
+ 2B   -> Черный
+ GND  -> GND
+ Vmot -> +24VDC

- Драйвер намотчика
-
- DIR  -> PA15
- STP  -> PB3
- SLP  -> +3.3V
- RST  -> +3.3V
- M2   -> +3.3V
- M1   -> +3.3V
- M0   -> +3.3V
- EN   -> PA12
- GND  -> GND
- FLT  -> NC
- 2A   -> Жёлтый
- 1A   -> Красный
- 1B   -> Белый
- 2B   -> Чёрный
- GND  -> GND
- Vmot -> +24VDC
```
## UART
RXD -> PA9
GND -> GND

## Свитчи
GND -> Концевик -> PB10
GND -> Кнопка Старт -> PB1



# Редактирование

Для изменения коэф. деления драйвера шпинделя меняем: TIM4->ARR в init_motor(). При 1/32 делить не надо, при 1/16 делим на 2, при 1/8 делим на 4
    TIM4->ARR = ((12800 / 2) / 10 - 1) / 2 ; // Число шагов для одной десятой оборота шпинделя для /16