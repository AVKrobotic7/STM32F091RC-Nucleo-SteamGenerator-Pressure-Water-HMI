#ifndef INC_LCD_TEST_H_
#define INC_LCD_TEST_H_

#include "stm32f0xx_hal.h"

// Функция для запуска изолированного теста дисплея перед RTOS
void LCD_RunPreTaskTest(I2C_HandleTypeDef *hi2c);
void LCD_DisplayScreen(uint8_t step, float pressure);

#endif /* INC_LCD_TEST_H_ */
