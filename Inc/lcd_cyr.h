#ifndef INC_LCD_CYR_H_
#define INC_LCD_CYR_H_

#include "stm32f0xx_hal.h"

// Зручні макроси-підміни для текстових рядків (номери осередків пам'яті CGRAM)
#define CYR_B   "\x00"  // Літера 'Б'
#define CYR_G   "\x01"  // Літера 'Г'
#define CYR_D   "\x02"  // Літера 'Д'
#define CYR_ZH  "\x03"  // Літера 'Ж'
//#define CYR_Z   "\x04"  // Літера 'З'
#define CYR_CH  "\x04"  // Літера 'Ч' (Нова літера)
#define CYR_P   "\x05"  // Літера 'П'
#define CYR_U   "\x06"  // Літера 'И'
#define CYR_L   "\x07"  // Літера 'Л'

// Функція для завантаження всього набору кирилиці в дисплей
void LCD_LoadCyrillicFonts(void);

#endif /* INC_LCD_CYR_H_ */
