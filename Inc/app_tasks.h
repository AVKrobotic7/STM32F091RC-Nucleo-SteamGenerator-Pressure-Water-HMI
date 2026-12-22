#ifndef INC_APP_TASKS_H_
#define INC_APP_TASKS_H_

#include "stm32f0xx_hal.h"
#include "cmsis_os.h"

// Структура для хранения 6 строк состояния (до 20 символов каждая)
typedef struct {
    char lines[6][40];
} DisplayData_t;

// Дескрипторы задач и мьютекса (чтобы к ним был доступ при старте планировщика)
extern osThreadId_t sensorsTaskHandle;
extern osThreadId_t displayTaskHandle;
extern osMutexId_t lcdMutexHandle;

// Функция для создания задач из main.c
void App_Tasks_Init(I2C_HandleTypeDef *hi2c_p, ADC_HandleTypeDef *hadc_p);

#endif /* INC_APP_TASKS_H_ */
