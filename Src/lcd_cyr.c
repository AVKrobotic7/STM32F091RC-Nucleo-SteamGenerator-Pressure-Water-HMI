#include "lcd_cyr.h"
#include "lcd1602_i2c.h" // Підключаємо для доступу до LCD_SendCommand / LCD_SendData

// Окреме попіксельне малювання кожної літери (матриця 5х8)
static uint8_t font_Б[8] = { 0x1F, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x1E, 0x00 };
static uint8_t font_Г[8] = { 0x1F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00 };
static uint8_t font_Д[8] = { 0x0F, 0x09, 0x09, 0x09, 0x09, 0x1F, 0x11, 0x00 };
static uint8_t font_Ж[8] = { 0x11, 0x15, 0x15, 0x0E, 0x15, 0x15, 0x11, 0x00 };
//static uint8_t font_З[8] = { 0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E, 0x00 };
static uint8_t font_CH[8] = { 0x11, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x01, 0x00 }; // 4: Ч (Замінено замість З)
static uint8_t font_П[8] = { 0x1F, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x00 };
// Попіксельне малювання великої літери 'И' (матриця 5х8)
static uint8_t font_И[8] = { 0x11, 0x11, 0x13, 0x15, 0x19, 0x11, 0x11, 0x00 };
// Попіксельне малювання великої літери 'Л'
static uint8_t font_Л[8] = { 0x07, 0x09, 0x09, 0x09, 0x09, 0x09, 0x11, 0x00 };

// Допоміжна низькорівнева функція запису масиву байт у CGRAM за індексом (0-7)
static void LCD_CreateCustomChar(uint8_t location, uint8_t *charmap) {
    location &= 0x07; // Захист пам'яті (всього 8 комірок)
    
    // Команда 0x40 встановлює адресу лічильника CGRAM
    LCD_SendCommand(0x40 | (location << 3));
    
    // Записуємо 8 байт вертикальних ліній символу
    for (int i = 0; i < 8; i++) {
        LCD_SendData(charmap[i]);
    }
}

// Головна функція завантаження шрифтів
void LCD_LoadCyrillicFonts(void) {
    LCD_CreateCustomChar(0, font_Б);
    LCD_CreateCustomChar(1, font_Г);
    LCD_CreateCustomChar(2, font_Д);
    LCD_CreateCustomChar(3, font_Ж);
    //LCD_CreateCustomChar(4, font_З);
    LCD_CreateCustomChar(4, font_CH); // Слот 4 тепер віддано під Ч
    LCD_CreateCustomChar(5, font_П);
    // Завантажуємо літеру 'И' у шосту комірку
        LCD_CreateCustomChar(6, font_И);
    // Завантажуємо літеру 'Л' у сьому комірку
        LCD_CreateCustomChar(7, font_Л);
    
    // Важливо: після роботи з CGRAM потрібно повернути дисплей у режим DDRAM (вивід тексту),
    // інакше наступний текст почне ламати пам'ять шрифтів. Очищення або скидання курсору це робить.
    LCD_SendCommand(0x80); 
}
