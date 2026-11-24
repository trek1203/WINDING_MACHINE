#include "driver_flash.hpp"

static const char *TAG = "FLASH";

static constexpr uint32_t SECTOR_START_ADDR = 0x08060000; // Сектор 7
static constexpr uint32_t SECTOR_SIZE       = 131072;      // 128 КБ
static constexpr uint32_t FLASH_MAGIC_MARKER = 0xDEADBEEF;

system_settings_t sys_cfg = {}; // Системная конфигурация

// Пакет данных, записываемый во Flash (выравнивание по 4 байтам)
struct alignas(4) NvsRecord {
    uint32_t magic;
    system_settings_t payload;
    uint32_t crc32;

    // Автоматический паддинг: добивает размер всей структуры NvsRecord до кратности 16 байтам!
    // Формула: ((текущий_размер + 15) & ~15) вычисляет ближайшую верхнюю границу, кратную 16.
    static constexpr uint32_t RAW_SIZE = 4 + sizeof(system_settings_t) + 4;
    static constexpr uint32_t ALIGNED_SIZE = (RAW_SIZE + 15) & ~15; // Будет 160
    static constexpr uint32_t PADDING_WORDS = (ALIGNED_SIZE - RAW_SIZE) / 4; // Будет 2 слова

    uint32_t padding[PADDING_WORDS]; // Для кратности 16

    NvsRecord() 
        : magic(0xFFFFFFFFU)
        , payload{}
        , crc32(0)
    { // Инициализируем весь массив паддинга чистыми единицами для защиты Flash
        for (uint32_t i = 0; i < PADDING_WORDS; ++i) {
            padding[i] = 0xFFFFFFFFU;
        } 
    }
};

static constexpr uint32_t RECORD_SIZE = sizeof(NvsRecord);


void init_flash(){
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    
    if(!flash_read_latest(sys_cfg)){ 
        // Дефолтная инициализация всей системы при чистом секторе
        sys_cfg.coef = coef; // Дефолтные коэффициенты
        sys_cfg.active_coil_idx = 0;
        
        // Заполняем пустые безопасные слоты под датчики
        for(uint32_t i = 0; i < 5; ++i) {
            sys_cfg.coils[i].pos_start_x_steps = 0;
            sys_cfg.coils[i].pos_end_x_steps = 12800; // К примеру, 2 мм
            sys_cfg.coils[i].target_turns = 0;
        }

        if(flash_write_next(sys_cfg)) {
            LOG_W(TAG, "Initialized default system configuration and sensor slots in NVS");
        } else {
            LOG_E(TAG, "FATAL: NVS initialization failed");
        }
    } else {
        // Прокидываем коэффициенты обратно в extern-структуру 'coef' для совместимости с моторами
        if (sys_cfg.active_coil_idx >= 5U) {
            sys_cfg.active_coil_idx = 0U;
        }
        coef = sys_cfg.coef;

        // Рабочие параметры катушки
        coil_turns = sys_cfg.coils[sys_cfg.active_coil_idx].target_turns;
        coil_len_start = sys_cfg.coils[sys_cfg.active_coil_idx].pos_start_x_steps;
        coil_len_end = sys_cfg.coils[sys_cfg.active_coil_idx].pos_end_x_steps;
        
        LOG_I(TAG, "System settings loaded. Active profile sensor: %ld", sys_cfg.active_coil_idx);
    }
}

static bool flash_wait_ready() {
    volatile uint32_t timeout = 50000000;
    while ((FLASH->SR & FLASH_SR_BSY) && timeout) {
        timeout--;
    }
    return (timeout > 0);
}

static void flash_unlock(){
    if(FLASH->CR & FLASH_CR_LOCK){
        FLASH->KEYR = 0x45670123;
        FLASH->KEYR = 0xCDEF89AB;
    }
}

static bool flash_lock(){
    if (!flash_wait_ready()) return false;
    FLASH->CR |= FLASH_CR_LOCK;
    return true;
}

static bool flash_erase_sector7(){
    if (!flash_wait_ready()) return false; 

    taskENTER_CRITICAL(); // Запрещаем прерывания FreeRTOS на время стирания

    uint32_t acr_backup = FLASH->ACR;
    FLASH->ACR &= ~(FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN); // Блокируем кэши во время операций с flash

    FLASH->SR = FLASH_SR_PGSERR | FLASH_SR_PGPERR | FLASH_SR_PGAERR | FLASH_SR_WRPERR;

    FLASH->CR &= ~FLASH_CR_PSIZE;
    FLASH->CR |= (2U << FLASH_CR_PSIZE_Pos);

    FLASH->CR &= ~FLASH_CR_SNB;
    FLASH->CR |= (7U << FLASH_CR_SNB_Pos) | FLASH_CR_SER;  // Sector 7
    FLASH->CR |= FLASH_CR_STRT;     
    bool result = flash_wait_ready();

    if (FLASH->SR & (FLASH_SR_PGSERR | FLASH_SR_PGPERR | FLASH_SR_PGAERR | FLASH_SR_WRPERR)) {
        result = false;
    }

    FLASH->CR &= ~(FLASH_CR_SER | FLASH_CR_SNB);

    FLASH->ACR = acr_backup;

    taskEXIT_CRITICAL(); // Возвращаем прерывания
    return result;
}

[[maybe_unused]] static bool flash_write(){
    if(!flash_wait_ready()) return false;
    FLASH->CR |= FLASH_CR_PG;

    bool result = flash_wait_ready();
    return result;

}

static uint32_t flash_calculate_crc32(const system_settings_t &cfg) noexcept
{
    CRC->CR |= CRC_CR_RESET;
    const uint8_t *ptr = reinterpret_cast<const uint8_t *>(&cfg);
    constexpr uint32_t words = sizeof(system_settings_t) / 4U;

    for (uint32_t i = 0U; i < words; ++i) {
        uint32_t w = 0U;
        memcpy(&w, ptr + (i * 4U), sizeof(uint32_t));
        CRC->DR = w;
    }
    return CRC->DR;
}

bool flash_read_latest(system_settings_t &cfg)
{
    uint32_t current_addr = SECTOR_START_ADDR; // Начальный адрес 2го сектора
    const NvsRecord *latest_valid_record = nullptr;

    while(current_addr + RECORD_SIZE <= SECTOR_START_ADDR + SECTOR_SIZE){
        const NvsRecord *record = reinterpret_cast<const NvsRecord*>(current_addr);
        
        if(record->magic == FLASH_MAGIC_MARKER){
            if(flash_calculate_crc32(record->payload) == record->crc32){
                latest_valid_record = record;
            }
        } else if(record->magic == 0xFFFFFFFFU){
            break;
        }
        current_addr += RECORD_SIZE;
    }

    if(latest_valid_record != nullptr){ // Если нашли корректные данные
        memcpy(&cfg, &(latest_valid_record->payload), sizeof(system_settings_t));
        LOG_I(TAG, "NVS record successfully extracted from Flash");
        return true;
    }
    LOG_W(TAG, "Correct data not finded");
    return false;
}

bool flash_write_next(const system_settings_t &cfg)
{
    uint32_t current_addr = SECTOR_START_ADDR;
    uint32_t target_write_addr = 0;

    // Поиск свободного места под запись
    while(current_addr + RECORD_SIZE <= SECTOR_START_ADDR + SECTOR_SIZE)
    {
        const NvsRecord* record = reinterpret_cast<const NvsRecord*>(current_addr);
        if(record->magic == 0xFFFFFFFFU){
            target_write_addr = current_addr;
            break;
        }
        current_addr += RECORD_SIZE;
    }

    // Если сектор переполнен производим сброс
    if(target_write_addr == 0)
    {
        flash_unlock();
        if(!(flash_erase_sector7())){
            flash_lock();
            LOG_E(TAG, "NVS Sector 7 clear failed");
            return false;
        }
        flash_lock();
        target_write_addr = SECTOR_START_ADDR;
    }

    // Подготовка пакета в RAM
    NvsRecord local_record{};
    local_record.magic = FLASH_MAGIC_MARKER;
    memcpy(&local_record.payload, &cfg, sizeof(system_settings_t));
    local_record.crc32 = flash_calculate_crc32(cfg);

    // Запись
    flash_unlock();
    if(!flash_wait_ready()) { flash_lock(); LOG_E(TAG, "Write ERROR unlock"); return false; }

    taskENTER_CRITICAL(); // Запрещаем прерывания RTOS

    uint32_t acr_backup = FLASH->ACR;
    FLASH->ACR &= ~(FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN); // Блокируем кэши во время операций с flash

    FLASH->SR = FLASH_SR_PGSERR | FLASH_SR_PGPERR | FLASH_SR_PGAERR | FLASH_SR_WRPERR;
    FLASH->CR &= ~FLASH_CR_PSIZE;
    FLASH->CR |= FLASH_CR_PG | (2U << FLASH_CR_PSIZE_Pos);

    const uint32_t* src_ptr = reinterpret_cast<const uint32_t*>(&local_record);
    uint32_t* dest_ptr = reinterpret_cast<uint32_t*>(target_write_addr);
    constexpr uint32_t total_words = RECORD_SIZE / 4;

    bool write_success = true;
    for (uint32_t i = 0; i < total_words; ++i) {
        dest_ptr[i] = src_ptr[i]; 
        __DSB(); // Гарантируем завершение записи слова на шину до проверки FLASH->SR
        if (!flash_wait_ready()) {
            write_success = false;
            break;
        }
    }

    FLASH->CR &= ~FLASH_CR_PG;
    flash_lock();

    FLASH->ACR = acr_backup;

    taskEXIT_CRITICAL();

    if (write_success) {
        LOG_I(TAG, "NVS Update Complete");
    } else {
        LOG_E(TAG, "Write word error");
    }
    
    return write_success;
}