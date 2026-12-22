#ifndef INC_LCD1602_I2C_H_
#define INC_LCD1602_I2C_H_

#include "stm32f0xx_hal.h"

// Адрес PCF8574 (обычно 0x27 или 0x3F, сдвинутый влево на 1 бит для HAL)
#define LCD_ADDR (0x27 << 1)

// Ми просто кажемо, що змінна існує десь в іншому місці
extern uint8_t Detected_Lcd_Addr;

void LCD_Init(I2C_HandleTypeDef *hi2c);
void LCD_SendCommand(uint8_t cmd);
void LCD_SendData(uint8_t data);
void LCD_SendString(char *str);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);

#endif /* INC_LCD1602_I2C_H_ */
