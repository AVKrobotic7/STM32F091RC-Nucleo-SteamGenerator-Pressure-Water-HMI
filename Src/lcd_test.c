#include "lcd_test.h"
#include "lcd1602_i2c.h"
#include <stdio.h>
#include "lcd_cyr.h"


void LCD_RunPreTaskTest(I2C_HandleTypeDef *hi2c) {
    char buf1[20];
    char buf2[20];

    // 1. Ініціалізація дисплея
    LCD_Init(hi2c);
    HAL_Delay(100);

    // 2. Стартове повідомлення
    LCD_SetCursor(0, 0);
    LCD_SendString("ROM FONT TEST.. ");
    LCD_SetCursor(1, 0);
    LCD_SendString("START IN 2 SEC  ");
    HAL_Delay(2000);

    /*
     * 3. ЦИКЛ СКАНУВАННЯ ЗНАКОГЕНЕРАТОРА (0x00 ... 0xFF)
     * Виводимо блоки по 8 символів на кожен рядок (всього 16 символів на екран).
     * Показуємо початковий HEX-адрес блоку для зручності пошуку кирилиці за таблицею.
     */
    for (uint16_t block = 0x00; block <= 0xF0; block += 0x10) {

        // Очищаємо буфери
        for(int i=0; i<20; i++) { buf1[i] = ' '; buf2[i] = ' '; }

        // Формуємо префікс адреси для першого рядка (наприклад, "0x40: ")
        snprintf(buf1, sizeof(buf1), "0x%02X: ", block);
        // Заповнюємо наступні 8 знакомісць символами з пам'яті ROM дисплея
        for (uint8_t i = 0; i < 8; i++) {
            buf1[6 + i] = (char)(block + i);
        }
        buf1[14] = ' '; buf1[15] = ' '; buf1[16] = '\0';

        // Формуємо префікс адреси для другого рядка (наприклад, "0x48: ")
        snprintf(buf2, sizeof(buf2), "0x%02X: ", block + 8);
        // Заповнюємо символами
        for (uint8_t i = 0; i < 8; i++) {
            buf2[6 + i] = (char)(block + 8 + i);
        }
        buf2[14] = ' '; buf2[15] = ' '; buf2[16] = '\0';

        // Виводимо підготовлені масиви байт на дисплей безпосередньо через LCD_SendData,
        // щоб обійти будь-які перекодування UTF-8
        LCD_SetCursor(0, 0);
        for(int i = 0; i < 16; i++) {
            if (i < 6) LCD_SendData((uint8_t)buf1[i]); // Вивід тексту "0xXX: "
            else LCD_SendData((uint8_t)buf1[i]);       // Вивід сирого байту з ROM
        }

        LCD_SetCursor(1, 0);
        for(int i = 0; i < 16; i++) {
            if (i < 6) LCD_SendData((uint8_t)buf2[i]);
            else LCD_SendData((uint8_t)buf2[i]);
        }

        // Пауза 1 секунда між блоками символів
        HAL_Delay(1000);
    }

    // 4. Завершення тесту знакогенератора
    LCD_Clear();
    LCD_SetCursor(0, 0);
    LCD_SendString("TEST END. START ");
    LCD_SetCursor(1, 0);
    LCD_SendString("FREE_RTOS KERNEL");
    HAL_Delay(2000);
    LCD_Clear();
}

/**
 * @brief  Функція виведення технологічних екранів на дисплей (Латиниця + CGRAM Кирилиця)
 * @param  step: Номер екрана для відображення (0, 1 або 2)
 * @param  pressure: Поточне значення тиску в барах, зчитане з АЦП
 * @retval None
 */
void LCD_DisplayScreen(uint8_t step, float pressure) {
    char buf[20]; // Локальний буфер для формування динамічного рядка тиску

    switch (step) {
        case 0:
            // --- ЕКРАН 1: Вода Бака та Вода Генератора 1 ---
            LCD_SetCursor(0, 0);
            // "Вода Бака:  +" -> V,o,d,a,a,k,a - латиниця, CYR_B - кастомна 'Б'
            LCD_SendString("Voda " CYR_B "aka:  +   ");

            LCD_SetCursor(1, 0);
            // "Вода Генер.1 +" -> V,o,d,a,e,n,e,r - латиниця, CYR_G - кастомна 'Г'
            LCD_SendString("Voda " CYR_G "ener.1 +  ");
            break;

        case 1:
            // --- ЕКРАН 2: Вода Генератора 2 та Нагрів Генератора ---
            LCD_SetCursor(0, 0);
            // "Вода Генер.2 +"
            LCD_SendString("Voda " CYR_G "ener.2 +  ");

            LCD_SetCursor(1, 0);
            // "Нагрев Генер. +" -> N,a,r,e,v - латиниця, CYR_G - кастомна 'Г'
            LCD_SendString("Na" CYR_G "rev " CYR_G "ener. + ");
            break;

        case 2:
            // --- ЕКРАН 3: Помпа Генератора та Давление (АЦП) ---
            LCD_SetCursor(0, 0);
            // "Помпа Генер.  +" -> o,m,p,a - латиниця, CYR_P - кастомна 'П'
            LCD_SendString(CYR_P "ompa " CYR_G "ener.  + ");

            LCD_SetCursor(1, 0);
            // "Давл: X.XX bar" -> a,v,l,b,a,r - латиниця, CYR_D - кастомна 'Д'
            snprintf(buf, sizeof(buf), CYR_D "avl: %.2f bar   ", pressure);
            LCD_SendString(buf);
            break;

        default:
            // Захист від невідомого кроку
            break;
    }
}


