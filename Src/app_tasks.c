//AVKrobotics
//AVKrobotics
#include "app_tasks.h"
#include "lcd1602_i2c.h"
#include "lcd_cyr.h"
#include <stdio.h>
#include <string.h>

// Локальні вказівники на периферію STM32
static I2C_HandleTypeDef *hi2c_lcd;
static ADC_HandleTypeDef *hadc_sensor;

#define ADC_FILTER_KOEF  0.20f

// Глобальні змінні для FreeRTOS
osThreadId_t sensorsTaskHandle;
osThreadId_t displayTaskHandle;
osMutexId_t lcdMutexHandle;

// Розширюємо структуру: додаємо прапорець аварії бака для дисплейного таска
static struct {
    char lines[7][24];
    uint8_t no_water_bak_flag;
} shared_display_data;

// Атрибути для створення задач (CMSIS-RTOS V2)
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

// Прототипи функцій
void StartSensorsTask(void *argument);
void StartDisplayTask(void *argument);
static float Read_ADC_Voltage(void);

// Функція ініціалізації завдань
void App_Tasks_Init(I2C_HandleTypeDef *hi2c_p, ADC_HandleTypeDef *hadc_p) {
    hi2c_lcd = hi2c_p;
    hadc_sensor = hadc_p;

    lcdMutexHandle = osMutexNew(&lcdMutex_attributes);

    sensorsTaskHandle = osThreadNew(StartSensorsTask, NULL, &sensorsTask_attributes);
    displayTaskHandle = osThreadNew(StartDisplayTask, NULL, &displayTask_attributes);
}

// Хелпер для зчитування АЦП
static float Read_ADC_Voltage(void) {
    uint32_t adc_value = 0;
    HAL_ADC_Start(hadc_sensor);
    if (HAL_ADC_PollForConversion(hadc_sensor, 10) == HAL_OK) {
        adc_value = HAL_ADC_GetValue(hadc_sensor);
    }
    HAL_ADC_Stop(hadc_sensor);
    return ((float)adc_value * 3.3f) / 4095.0f;
}

// ----------- ЗАДАЧА ОПРОСУ ДАТЧИКІВ -----------
void StartSensorsTask(void *argument) {
    (void)argument;
    float raw_voltage = 0.0f;
    static float filtered_voltage = -1.0f;
    float pressure_bar = 0.0f;
    char temp_buf[32];

    for(;;) {
        raw_voltage = Read_ADC_Voltage();

        if (filtered_voltage < 0.0f) {
            filtered_voltage = raw_voltage;
        }

        filtered_voltage = filtered_voltage + ADC_FILTER_KOEF * (raw_voltage - filtered_voltage);

        float current_ma = (filtered_voltage / 150.0f) * 1000.0f;
        if (current_ma <= 4.0f) {
            pressure_bar = 0.0f;
        } else {
            pressure_bar = (current_ma - 4.0f) * (4.0f / 16.0f);
        }

        if (pressure_bar < 0.0f) pressure_bar = 0.0f;
        if (pressure_bar > 4.0f) pressure_bar = 4.0f;

        // Зчитуємо логічні рівні датчиків
        uint8_t pin_bak  = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_2) == GPIO_PIN_SET) ? 1 : 0;
        uint8_t pin_gen1 = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_3) == GPIO_PIN_SET) ? 1 : 0;
        uint8_t pin_gen2 = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4) == GPIO_PIN_SET) ? 1 : 0;
        uint8_t pin_heat = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_SET) ? 1 : 0;
        uint8_t pin_pump = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_6) == GPIO_PIN_SET) ? 1 : 0;

        if (osMutexAcquire(lcdMutexHandle, osWaitForever) == osOK) {
            
            // Зберігаємо стан відсутності води (0 - немає води, 1 - є вода)
            shared_display_data.no_water_bak_flag = (pin_bak == 0) ? 1 : 0;

            // 1. Вода Бака (PB2)
            if (pin_bak == 1) {
                memcpy(shared_display_data.lines[0], "Bo" CYR_D "a " CYR_B "aka +     ", 16);
            } else {
                memcpy(shared_display_data.lines[0], "Bo" CYR_D "a " CYR_B "aka -     ", 16);
            }

            // 2. Вода Генератора 1 (PB3)
            if (pin_gen1 == 1) {
                memcpy(shared_display_data.lines[1], "Bo" CYR_D "a" CYR_G "eHepaT.1+", 16);
            } else {
                memcpy(shared_display_data.lines[1], "Bo" CYR_D "a" CYR_G "eHepaT.1-", 16);
            }

            // 3. Вода Генератора 2 / Аварія (PB4)
            if (pin_gen2 == 1) {
                memcpy(shared_display_data.lines[2], "Bo" CYR_D "a" CYR_G "eHepaT.2+", 16);
            } else {
                memcpy(shared_display_data.lines[2], "ABAP" CYR_U "A -       ", 16);
            }

            // 4. Нагрів (PB5)
            if (pin_heat == 1) {
                memcpy(shared_display_data.lines[3], "Ha" CYR_G "peB " CYR_G "eHepaT.+", 16);
            } else {
                memcpy(shared_display_data.lines[3], "Ha" CYR_G "peB " CYR_G "eHepaT.-", 16);
            }

            // 5. Помпа (PB6)
            if (pin_pump == 1) {
                memcpy(shared_display_data.lines[4], CYR_P "omna " CYR_G "eHepaT. +", 16);
            } else {
                memcpy(shared_display_data.lines[4], CYR_P "omna " CYR_G "eHepaT. -", 16);
            }

            // 6. Давление АЦП (PA0)
            snprintf(temp_buf, sizeof(temp_buf), CYR_D "aB" CYR_L ". %.2f bap   ", pressure_bar);
            memcpy(shared_display_data.lines[5], temp_buf, 16);

            // 7. Рівні датчиків для 4-го рядка
            snprintf(temp_buf, sizeof(temp_buf), "B:%d G1:%d G2:%d H:%d P:%d",
                     pin_bak, pin_gen1, pin_gen2, pin_heat, pin_pump);
            memcpy(shared_display_data.lines[6], temp_buf, 20);

            osMutexRelease(lcdMutexHandle);
        }

        osDelay(200);
    }
}

// ----------- ЗАДАЧА ВИВОДА НА ДИСПЛЕЙ -----------
void StartDisplayTask(void *argument) {
    (void)argument;

    LCD_Init(hi2c_lcd); 
    osDelay(20);
    LCD_LoadCyrillicFonts();
    osDelay(20);
    LCD_Clear();
    
    char local_line1[24] = {0};
    char local_line2[24] = {0};
    char local_line4[24] = {0};
    char local_scroll_line[24] = {0};

    // Рядок для скролінгу з використанням ваших макросів кирилиці: "Включити подачу води    "
    // Додано пробіли в кінці, щоб текст плавно заходив на нове коло
    const char scroll_text[] = "BK" CYR_L "IO"CYR_CH "uTu no" CYR_D "a"CYR_CH"Y Bo" CYR_D "u    ";
    const uint8_t scroll_text_len = sizeof(scroll_text) - 1; // Довжина без нуль-термінатора

    uint8_t current_step = 0;
    uint16_t step_timer = 0;   // Таймер зміни інформаційних екранів
    uint8_t scroll_pos = 0;    // Поточна позиція зсуву біжучого рядка
    uint8_t need_clear_row3 = 0;
    uint8_t active_alarm = 0;

    for(;;) {
        if (osMutexAcquire(lcdMutexHandle, osWaitForever) == osOK) {
            // Крокове копіювання даних кожні 2500 мс (300 мс * 8 засічок ~= 2400 мс)
            if (step_timer >= 8) {
                current_step = (current_step + 1) % 3;
                step_timer = 0;
            }

            memcpy(local_line1, shared_display_data.lines[current_step * 2], 16);
            memcpy(local_line2, shared_display_data.lines[(current_step * 2) + 1], 16);
            memcpy(local_line4, shared_display_data.lines[6], 20);
            active_alarm = shared_display_data.no_water_bak_flag;

            local_line1[16] = '\0';
            local_line2[16] = '\0';
            local_line4[20] = '\0';

            osMutexRelease(lcdMutexHandle);
        }

        // 1. Оновлення 1 та 2 рядків
        LCD_SetCursor(0, 0);
        LCD_SendString(local_line1);
        
        LCD_SetCursor(1, 0);
        LCD_SendString(local_line2);

        // 2. Логіка біжучого рядка для 3-го рядка
        if (active_alarm == 1) {
            need_clear_row3 = 1; // Позначаємо, що після зникнення аварії треба буде затерти рядок

            // Формуємо вікно відображення довжиною 20 символів
            for (uint8_t i = 0; i < 20; i++) {
                // Циклічний зсув індексу по масиву рядка
                uint8_t char_idx = (scroll_pos + i) % scroll_text_len;
                local_scroll_line[i] = scroll_text[char_idx];
            }
            local_scroll_line[20] = '\0';

            LCD_SetCursor(2, 0);
            LCD_SendString(local_scroll_line);

            // Крокуємо вліво
            scroll_pos = (scroll_pos + 1) % scroll_text_len;
        } else {
            // Якщо аварія зникла, один раз очищаємо 3-й рядок
            if (need_clear_row3 == 1) {
                LCD_SetCursor(2, 0);
                LCD_SendString("                    ");
                need_clear_row3 = 0;
                scroll_pos = 0; // Скидаємо позицію скролу на початок
            }
        }

        // 3. Оновлення 4-го рядка (Статуси датчиків)
        LCD_SetCursor(3, 0);
        LCD_SendString(local_line4);

        // Крок таймерів та затримка анімації скролу (300 мс — оптимально для очей)
        step_timer++;
        osDelay(300);
    }
}
