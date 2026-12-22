// AVKrobotics — Полная логика автоматики парогенератора (STM32F091RC + FreeRTOS)
#include "app_tasks.h"
#include "lcd1602_i2c.h"
#include "lcd_cyr.h"
#include <stdio.h>
#include <string.h>

static I2C_HandleTypeDef *hi2c_lcd;
static ADC_HandleTypeDef *hadc_sensor;

#define ADC_FILTER_KOEF  0.20f

osThreadId_t sensorsTaskHandle;
osThreadId_t displayTaskHandle;
osMutexId_t lcdMutexHandle;

static struct {
    char lines[7][24];
    uint8_t no_water_bak_flag;
} shared_display_data;

const osThreadAttr_t sensorsTask_attributes = {
  .name = "sensorsTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

const osThreadAttr_t displayTask_attributes = {
  .name = "displayTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

const osMutexAttr_t lcdMutex_attributes = {
  "lcdMutex",
  osMutexRecursive,
  NULL,
  0
};

void StartSensorsTask(void *argument);
void StartDisplayTask(void *argument);
static float Read_ADC_Voltage(void);

void App_Tasks_Init(I2C_HandleTypeDef *hi2c_p, ADC_HandleTypeDef *hadc_p) {
    hi2c_lcd = hi2c_p;
    hadc_sensor = hadc_p;

    lcdMutexHandle = osMutexNew(&lcdMutex_attributes);
    sensorsTaskHandle = osThreadNew(StartSensorsTask, NULL, &sensorsTask_attributes);
    displayTaskHandle = osThreadNew(StartDisplayTask, NULL, &displayTask_attributes);
}

static float Read_ADC_Voltage(void) {
    uint32_t adc_value = 0;
    HAL_ADC_Start(hadc_sensor);
    if (HAL_ADC_PollForConversion(hadc_sensor, 10) == HAL_OK) {
        adc_value = HAL_ADC_GetValue(hadc_sensor);
    }
    HAL_ADC_Stop(hadc_sensor);
    return ((float)adc_value * 3.3f) / 4095.0f;
}

/* Настройка PB5 (Нагрев) и PB6 (Помпа) как выходов Push-Pull */
static void Init_Actuator_Outputs(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5 | GPIO_PIN_6, GPIO_PIN_RESET);
    GPIO_InitStruct.Pin   = GPIO_PIN_5 | GPIO_PIN_6;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

void StartSensorsTask(void *argument) {
    (void)argument;
    Init_Actuator_Outputs();

    float raw_voltage = 0.0f;
    static float filtered_voltage = -1.0f;
    float pressure_kpa = 100.0f;
    char temp_buf[32];

    uint8_t  heater_state   = 0; // PB5
    uint8_t  pump_state     = 0; // PB6
    uint8_t  fault_latched  = 0; // Флаг защёлки аварии
    uint32_t tmr_5s_ms      = 0; // Таймер 5 сек (п. 8: B90=1 && B91=1)
    uint32_t tmr_20s_ms     = 0; // Таймер 20 сек (п. 9: B40=1 нет воды в баке)
    uint32_t tmr_120s_ms    = 0; // Таймер перезапуска через 120 сек

    for (;;) {
        // 1. Чтение АЦП (PA0) через шунт 150 Ом -> ток 4..20 мА -> давление 100..400 кПа
        raw_voltage = Read_ADC_Voltage();
        if (filtered_voltage < 0.0f) filtered_voltage = raw_voltage;
        filtered_voltage = filtered_voltage + ADC_FILTER_KOEF * (raw_voltage - filtered_voltage);

        float current_ma = (filtered_voltage / 150.0f) * 1000.0f;
        if (current_ma <= 4.0f) {
            pressure_kpa = 100.0f;
        } else {
            pressure_kpa = 100.0f + ((current_ma - 4.0f) * (300.0f / 16.0f));
        }
        if (pressure_kpa < 100.0f) pressure_kpa = 100.0f;
        if (pressure_kpa > 400.0f) pressure_kpa = 400.0f;

        // 2. Чтение входов датчиков (0V = 0, +3V = 1)
        uint8_t b40_bak  = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_2) == GPIO_PIN_SET) ? 1 : 0; // PB2
        uint8_t b90_gen1 = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_3) == GPIO_PIN_SET) ? 1 : 0; // PB3
        uint8_t b91_gen2 = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4) == GPIO_PIN_SET) ? 1 : 0; // PB4

        // 3. Обработка таймера перезапуска 120 сек после аварии (п. 9)
        if (fault_latched == 1) {
            heater_state = 0;
            pump_state   = 0;
            tmr_120s_ms += 200;
            if (tmr_120s_ms >= 120000) { // Перезапуск системы через 120 секунд
                fault_latched = 0;
                tmr_5s_ms     = 0;
                tmr_20s_ms    = 0;
                tmr_120s_ms   = 0;
            }
        } else {
            // Пункт 7: Уровень воды парогенератора B90 (PB3) -> Помпа PB6
            if (b90_gen1 == 0) {
                pump_state = 0; // Вода в норме -> выключить помпу
            } else {
                pump_state = 1; // Воды мало -> включить помпу
            }

            // Пункт 9: Проверка воды в баке B40 (PB2)
            if (b40_bak == 0) {
                tmr_20s_ms = 0; // Вода в баке есть
            } else {
                pump_state = 1; // Включаем подкачку, но если за 20 сек вода не появилась -> Авария!
                tmr_20s_ms += 200;
                if (tmr_20s_ms >= 20000) {
                    pump_state    = 0;
                    heater_state  = 0;
                    fault_latched = 1;
                    tmr_120s_ms   = 0;
                }
            }

            // Пункт 8: Авария перелива / конфликта датчиков (B90 == 1 && B91 == 1 в течение 5 сек)
            if (b90_gen1 == 1 && b91_gen2 == 1) {
                tmr_5s_ms += 200;
                if (tmr_5s_ms >= 5000) {
                    heater_state  = 0;
                    pump_state    = 0;
                    fault_latched = 1;
                    tmr_120s_ms   = 0;
                }
            } else {
                tmr_5s_ms = 0;
            }

            // Пункт 6: Гистерезис давления пара (< 340 кПа -> PB5=1, > 380 кПа -> PB5=0)
            if (fault_latched == 0) {
                if (pressure_kpa > 380.0f) {
                    heater_state = 0;
                } else if (pressure_kpa < 340.0f) {
                    heater_state = 1;
                }
            }
        }

        // Применяем состояния на физические выходы PB5 (Нагрев) и PB6 (Помпа)
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, heater_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, pump_state   ? GPIO_PIN_SET : GPIO_PIN_RESET);

        // 4. Обновляем строки для дисплея (пункты 1..6)
        if (osMutexAcquire(lcdMutexHandle, osWaitForever) == osOK) {
            shared_display_data.no_water_bak_flag = (b40_bak == 1 || fault_latched == 1) ? 1 : 0;

            // 1. Вода Бака (PB2: 0V -> "+", +3V -> "-")
            memcpy(shared_display_data.lines[0], (b40_bak == 0) ? "Bo" CYR_D "a " CYR_B "aka +     " : "Bo" CYR_D "a " CYR_B "aka -     ", 16);

            // 2. Вода Генератора 1 (PB3: 0V -> "+", +3V -> "-")
            memcpy(shared_display_data.lines[1], (b90_gen1 == 0) ? "Bo" CYR_D "a" CYR_G "eHepaT.1+" : "Bo" CYR_D "a" CYR_G "eHepaT.1-", 16);

            // 3. Вода Генератора 2 / Авария (PB4: 0V -> "+", +3V -> "Авария +")
            memcpy(shared_display_data.lines[2], (b91_gen2 == 0) ? "Bo" CYR_D "a" CYR_G "eHepaT.2+" : "ABAP" CYR_U "A +       ", 16);

            // 4. Нагрев Генератора (выход PB5)
            memcpy(shared_display_data.lines[3], (heater_state == 1) ? "Ha" CYR_G "peB " CYR_G "eHepaT.+" : "Ha" CYR_G "peB " CYR_G "eHepaT.-", 16);

            // 5. Помпа Генератора (выход PB6)
            memcpy(shared_display_data.lines[4], (pump_state == 1) ? CYR_P "omna " CYR_G "eHepaT. +" : CYR_P "omna " CYR_G "eHepaT. -", 16);

            // 6. Давление АЦП (PA0) в кПа
            snprintf(temp_buf, sizeof(temp_buf), CYR_D "aB" CYR_L ". %.0f kPa   ", pressure_kpa);
            memcpy(shared_display_data.lines[5], temp_buf, 16);

            // 7. Строка состояния входов/выходов для 4-й строки
            snprintf(temp_buf, sizeof(temp_buf), "B:%d G1:%d G2:%d H:%d P:%d",
                     b40_bak, b90_gen1, b91_gen2, heater_state, pump_state);
            memcpy(shared_display_data.lines[6], temp_buf, 20);

            osMutexRelease(lcdMutexHandle);
        }

        osDelay(200);
    }
}
