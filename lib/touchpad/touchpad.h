/**
 * @file    touchpad.h
 * @brief   Драйвер тачпада и рисование по касанию
 */

#ifndef TOUCHPAD_H
#define TOUCHPAD_H

/* Includes ------------------------------------------------------------------*/
#include "lcd.h"
#include "bgpio.h"
#include "bus_spi.h"

/* Define --------------------------------------------------------------------*/
#define ABS(x)   ((x) > 0 ? (x) : -(x))

#define READ_Y                0x90       /* Команда SPI для чтения координаты Y */
#define READ_X                0xD0       /* Команда SPI для чтения координаты X */
#define TOUCH_DRAW_COLOR      0xF800     /* Цвет маркера касания (красный)      */

/* Калибровка сырых координат */
#define TOUCH_MIN_RAW_X       150       /* Минимум сырой координаты горизонтальной X */
#define TOUCH_MIN_RAW_Y       100       /* Минимум сырой координаты вертикальной Y */
#define TOUCH_MAX_RAW         2032      /* Максимум сырых координат */

#define TOUCH_SCREEN_H        320       /* Высота области касания */
#define TOUCH_SCREEN_W        480       /* Ширина области касания */

#define TOUCH_FILTER_SAMPLES  8         /* Число замеров для усреднения */
#define TOUCH_FILTER_DELAY    1         /* Величина задержки между измерениями */        
#define TOUCH_NOISE_THRESHOLD 20        /* Порог "дрожания" */
#define TOUCH_MAX_JUMP        60        /* Порог скачка координат (пиксели) */
#define TOUCH_MAX_JUMP_SQ     (TOUCH_MAX_JUMP * TOUCH_MAX_JUMP)
#define TOUCH_DOT_SIZE        3         /* Толщина штриха (пиксели)*/

/* Exported function prototypes ----------------------------------------------*/
/**
 * @brief  Выбор тачпада на шине SPI 
 */
void touch_select(void);

/**
 * @brief  Снятие выбора тачпада
 */
void touch_unselect(void);

/**
 * @brief         Усреднённое чтение пары Y/X 
 * @param  raw_x  Усреднённое сырое значение оси X
 * @param  raw_y  Усреднённое сырое значение оси Y
 * @return        1 — касание есть, 0 — нет валидных значений
 */
int touch_read_averaged(int *raw_x, int *raw_y);

/**
 * @brief         Преобразование координат в пиксели экрана
 * @param  raw_x  Сырое значение оси X тачпада
 * @param  raw_y  Сырое значение оси Y тачпада
 * @param  sx     Горизонтальная координата на дисплее
 * @param  sy     Вертикальная координата на дисплее
 * @return        1 — координаты получены, 0 — касания нет
 */
int touch_raw_to_screen(int raw_x, int raw_y, int *sx, int *sy);

/**
 * @brief         Ограничение координат границами экрана
 * @param  x      Горизонтальная координата 
 * @param  y      Вертикальная координата 
 */
void touch_clamp_screen(int *x, int *y);

/**
 * @brief         Отрисовка точки касания 
 * @param  x      Горизонтальная координата 
 * @param  y      Вертикальная координата 
 */
void touch_draw_stamp(int x, int y);

/**
 * @brief         Линия между двумя точками (алгоритм Брезенхэма, используется также для отрисовки окружностей)
 * @param  x0     Начало, горизонталь
 * @param  y0     Начало, вертикаль
 * @param  x1     Конец, горизонталь
 * @param  y1     Конец, вертикаль
 */
void touch_stamp_line(int x0, int y0, int x1, int y1);

/**
 * @brief           Чтение одной координаты тачпада по SPI
 * @param  command  Команда чтения: READ_X или READ_Y
 * @return          12-битное значение координаты, иначе -1 при ошибке
 */
int read_coordinate(unsigned char command);

/**
 * @brief           Усреднённое чтение одной оси
 * @param  command  Команда чтения: READ_X или READ_Y
 * @param  samples  Число замеров для усреднения
 * @return          Среднее значение координаты, иначе -1
 */
int read_filtered_coordinate(uint8_t command, uint8_t samples);

/**
 * @brief          Линейное преобразование координаты в другой диапазон
 * @param  value   Исходное значение
 * @param  r1_max  Верхняя граница исходного диапазона
 * @param  r1_min  Нижняя граница исходного диапазона
 * @param  r2_max  Верхняя граница целевого диапазона
 * @param  r2_min  Нижняя граница целевого диапазона
 * @return         Преобразованное значение с ограничением по границам
 */
uint16_t transform(uint16_t value, uint16_t r1_max, uint16_t r1_min, uint16_t r2_max, uint16_t r2_min);

/**
 * @brief  Рисование линий при движении стилуса по экрану
 */
void touch_draw_lines(void);

/**
 * @brief  Обработка касания и отрисовка маркера на экране
 */
void process_touchpad(void);

#endif /* TOUCHPAD_H */
