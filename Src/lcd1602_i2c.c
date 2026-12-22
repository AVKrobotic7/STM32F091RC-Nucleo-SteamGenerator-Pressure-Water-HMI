#include "lcd1602_i2c.h"

static I2C_HandleTypeDef *Lcd_I2c;
//static uint8_t Detected_Lcd_Addr = 0; // Определится автоматически при старте
uint8_t Detected_Lcd_Addr = 0;

#define PIN_RS    (1 << 0)
#define PIN_RW    (1 << 1)
#define PIN_EN    (1 << 2)
#define BACKLIGHT (1 << 3)

// Низкоуровневая отправка одного полубайта с жестким стробированием EN
static void LCD_WriteNibble(uint8_t nibble, uint8_t flags, uint8_t addr) {
    uint8_t data = (nibble & 0xF0) | flags | BACKLIGHT;
    uint8_t buf[2];

    // Импульс EN = 1
    buf[0] = data | PIN_EN;
    // Импульс EN = 0
    buf[1] = data & ~PIN_EN;

    HAL_I2C_Master_Transmit(Lcd_I2c, addr, buf, 2, 50);
}

// Стандартная отправка байта (двумя полубайтами) в 4-битном режиме
static void LCD_Write4Bits(uint8_t value, uint8_t flags) {
    uint8_t up = (value & 0xF0) | flags | BACKLIGHT;
    uint8_t lo = ((value << 4) & 0xF0) | flags | BACKLIGHT;
    
    uint8_t data[4] = {
        up | PIN_EN,
        up & ~PIN_EN,
        lo | PIN_EN,
        lo & ~PIN_EN
    };
    HAL_I2C_Master_Transmit(Lcd_I2c, Detected_Lcd_Addr, data, 4, 50);
}

void LCD_SendCommand(uint8_t cmd) {
    LCD_Write4Bits(cmd, 0);
    HAL_Delay(1); // Даем время контроллеру обработать команду
}

void LCD_SendData(uint8_t data) {
    LCD_Write4Bits(data, PIN_RS);
    HAL_Delay(1);
}

void LCD_Init(I2C_HandleTypeDef *hi2c) {
    Lcd_I2c = hi2c;
    HAL_Delay(100); // Ожидание стабилизации питания дисплея

    // --- Автоопределение адреса I2C ---
    // Сканируем два стандартных адреса переходников PCF8574
    uint8_t possible_addrs[2] = { (0x27 << 1), (0x3F << 1) };
    Detected_Lcd_Addr = possible_addrs[0]; // По умолчанию

    for (uint8_t i = 0; i < 2; i++) {
        if (HAL_I2C_IsDeviceReady(Lcd_I2c, possible_addrs[i], 3, 50) == HAL_OK) {
            Detected_Lcd_Addr = possible_addrs[i];
            break;
        }
    }

    // --- Пошаговая программная инициализация HD44780/ST7066 в 4-битный режим ---
    // На этом этапе отправляем ТОЛЬКО одиночные верхние полубайты!
    LCD_WriteNibble(0x30, 0, Detected_Lcd_Addr);
    HAL_Delay(10);

    LCD_WriteNibble(0x30, 0, Detected_Lcd_Addr);
    HAL_Delay(2);

    LCD_WriteNibble(0x30, 0, Detected_Lcd_Addr);
    HAL_Delay(2);
    
    // Включаем 4-битный интерфейс
    LCD_WriteNibble(0x20, 0, Detected_Lcd_Addr);
    HAL_Delay(5);
    
    // --- Дисплей перешел в 4-битный режим. Настраиваем параметры ---
    LCD_SendCommand(0x28); // Режим: 4 бит, многострочный (подходит для 1602 и 1604)
    LCD_SendCommand(0x0C); // Дисплей включен, курсор выключен, мерцание выключено
    LCD_SendCommand(0x06); // Направление движения курсора - вправо

    LCD_Clear();
}

void LCD_Clear(void) {
    LCD_SendCommand(0x01);
    HAL_Delay(3); // Очистка DDRAM - самая долгая команда
}

void LCD_SetCursor(uint8_t row, uint8_t col) {
    uint8_t row_offsets[] = { 0x00, 0x40, 0x14, 0x54 };
    if (row > 3) row = 3;
    LCD_SendCommand(0x80 | (col + row_offsets[row]));
}

void LCD_SendString(char *str) {
    while (*str) {
        uint8_t c = (uint8_t)*str;
        if (c == 0xD0 || c == 0xD1) {
            str++;
            uint8_t n = (uint8_t)*str;
            if (!n) break;
            
            if (c == 0xD0) {
                if (n == 0x81) LCD_SendData(0xA2); // 'Ё'
                else if (n >= 0x90 && n <= 0xBF) {
                    LCD_SendData(n + 0x30); 
                }
            } else if (c == 0xD1) {
                if (n == 0x91) LCD_SendData(0xB5); // 'ё'
                else if (n >= 0x80 && n <= 0x8F) {
                    LCD_SendData(n + 0x70);
                }
            }
        } else {
            LCD_SendData(c);
        }
        str++;
    }
}
