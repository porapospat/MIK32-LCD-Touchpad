/**
 * @file    touchpad.c
 * @brief   Драйвер тачпада и рисование по касанию
 */

/* Includes ------------------------------------------------------------------*/
#include "touchpad.h"

/* Private functions ---------------------------------------------------------*/
/**
 * @brief  Выбор тачпада на шине SPI 
 */
void touch_select(void)
{
    HAL_GPIO_WritePin(GPIO_CS, SLAVE_CS_ALL, __LOW); // сброс всех CS
    HAL_GPIO_WritePin(GPIO_CS, SLAVE_CS1, __HIGH);   // выбор тачпада 
}

/**
 * @brief  Снятие выбора тачпада
 */
void touch_unselect(void)
{
    HAL_GPIO_WritePin(GPIO_CS, SLAVE_CS_ALL, __LOW);
}

/**
 * @brief         Ограничение координат границами экрана
 * @param  x      Горизонтальная координата 
 * @param  y      Вертикальная координата 
 */
void touch_clamp_screen(int *x, int *y)
{
    if (*x < 0) {
        *x = 0;                   // левая граница
    }
    if (*y < 0) {
        *y = 0;                   // верхняя граница
    }
    if (*x >= TOUCH_SCREEN_H) {
        *x = TOUCH_SCREEN_H - 1;  // правая граница
    }
    if (*y >= TOUCH_SCREEN_W) {
        *y = TOUCH_SCREEN_W - 1;  // нижняя граница
    }
}

/**
 * @brief         Отрисовка точки касания 
 * @param  x      Горизонтальная координата 
 * @param  y      Вертикальная координата 
 */
void touch_draw_stamp(int x, int y)
{
    x -= TOUCH_DOT_SIZE / 2;
    y -= TOUCH_DOT_SIZE / 2;
    touch_clamp_screen(&x, &y);
    draw_rect(TOUCH_DOT_SIZE, TOUCH_DOT_SIZE, y, x, TOUCH_DRAW_COLOR);
}

/**
 * @brief         Линия между двумя точками (алгоритм Брезенхэма)
 * @param  x0     Начало, горизонталь
 * @param  y0     Начало, вертикаль
 * @param  x1     Конец, горизонталь
 * @param  y1     Конец, вертикаль
 */
void touch_stamp_line(int x0, int y0, int x1, int y1)
{
    int dx;
    int dy;
    int sx;
    int sy;
    int err;
    int e2;
    uint16_t steps = 0;

    dx = ABS(x1 - x0);
    sx = (x0 < x1) ? 1 : -1;
    dy = -ABS(y1 - y0);
    sy = (y0 < y1) ? 1 : -1;
    err = dx + dy;

    while (1) {
        touch_draw_stamp(x0, y0);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
        if (++steps > 600) {
            break;
        }
    }
}

/**
 * @brief         Усреднённое чтение пары Y/X 
 * @param  raw_x  Усреднённое сырое значение оси X
 * @param  raw_y  Усреднённое сырое значение оси Y
 * @return        1 — касание есть, 0 — нет валидных значений
 */
int touch_read_averaged(int *raw_x, int *raw_y)
{
    int32_t sum_x = 0;    
    int32_t sum_y = 0;    
    uint8_t valid = 0;

    touch_select();

    for (uint8_t i = 0; i < TOUCH_FILTER_SAMPLES; i++) {
        int vy = read_coordinate(READ_Y);  // сначала читаем Y
        int vx = read_coordinate(READ_X);  // затем X

        if (vx > 0 && vy > 0) {
            sum_x += vx;
            sum_y += vy;
            valid++;
        }
        HAL_DelayMs(TOUCH_FILTER_DELAY);  // пауза между измерениями
    }

    touch_unselect();

    if (valid == 0) {
        return 0;  // нет касания 
    }

    *raw_x = (int)(sum_x / valid);  // среднее по X
    *raw_y = (int)(sum_y / valid);  // среднее по Y
    return 1;
}

/**
 * @brief         Преобразование координат в пиксели экрана
 * @param  raw_x  Сырое значение оси X тачпада
 * @param  raw_y  Сырое значение оси Y тачпада
 * @param  sx     Горизонтальная координата на дисплее
 * @param  sy     Вертикальная координата на дисплее
 * @return        1 — координаты получены, 0 — касания нет
 */
int touch_raw_to_screen(int raw_x, int raw_y, int *sx, int *sy)
{
    int rx = raw_x;     int span_x;        
    int ry = raw_y;     int span_y;

    if (rx <= 0 || ry <= 0) {
        return 0;  // выход, если нет касания
    }

    /* ограничение значений допустимым диапазоном */
    if (rx < TOUCH_MIN_RAW_X) {
        rx = TOUCH_MIN_RAW_X;
    }
    if (rx > TOUCH_MAX_RAW) {
        rx = TOUCH_MAX_RAW;
    }
    if (ry < TOUCH_MIN_RAW_Y) {
        ry = TOUCH_MIN_RAW_Y;
    }
    if (ry > TOUCH_MAX_RAW) {
        ry = TOUCH_MAX_RAW;
    }

    span_x = TOUCH_MAX_RAW - TOUCH_MIN_RAW_X;  // диапазон по X
    span_y = TOUCH_MAX_RAW - TOUCH_MIN_RAW_Y;  // диапазон по Y
    if (span_x <= 0 || span_y <= 0) {
        return 0;
    }

    /* x  - горизонталь, y - вертикаль */
    *sx = (rx - TOUCH_MIN_RAW_X) * (TOUCH_SCREEN_H - 1) / span_x;
    *sy = (TOUCH_SCREEN_W - 1) - (ry - TOUCH_MIN_RAW_Y) * (TOUCH_SCREEN_W - 1) / span_y;

    return 1;
}

/**
 * @brief           Чтение одной координаты тачпада по SPI
 * @param  command  Команда чтения: READ_X (0xD0) или READ_Y (0x90)
 * @return          12-битное значение координат с тачпада, иначе -1 при ошибке SPI
 */
int read_coordinate(unsigned char command)
{
    int16_t value;
    // Подготовка пакета (Команда + 2 байта для приема)
    uint8_t master_output[] = {command, 0x00, 0x00};  // Тачпад отправляет 12-битные координваты, упакованные в 2 байта
    uint8_t master_input[3] = {0}; // Инициализируем нулями
    
    // Обмен данными по SPI (Блокирующий режим)
    HAL_StatusTypeDef SPI_Status = HAL_SPI_Exchange(&hspi1, master_output, master_input,
                                                    sizeof(master_output),
                                                    SPI_TIMEOUT_DEFAULT);  // отправка команды

    if (SPI_Status != HAL_OK) {
        xprintf("SPI_Error %d, OVR %d, MODF %d\n", SPI_Status,
                hspi1.ErrorCode & HAL_SPI_ERROR_OVR,
                hspi1.ErrorCode & HAL_SPI_ERROR_MODF);
        HAL_SPI_ClearError(&hspi1);
        return -1;  // ошибка обмена
    }

    /*Комбинирование 12 бит данных

    Байты 1 и 2 содержат 16 бит, из которых 12 бит - это полезная нагрузка (координата).
    Обычно 4 младших бита первого байта бесполезны, а 4 старших бита второго байта бесполезны.
    
    Собираем 12 бит: (master_input[1] << 4) | (master_input[2] >> 4)

    value = ((master_input[1] & 0x0F) << 8) | master_input[2]; // Простая сборка 16 бит

    Старший байт (master_input[1]) содержит 4 старших бита
    Младший байт (master_input[2]) содержит 8 младших бит*/

    value = (master_input[1] << 4) | (master_input[2] >> 4);

    return value;
}

/**
 * @brief           Усреднённое чтение одной оси (для button.c)
 * @param  command  Команда чтения: READ_X или READ_Y
 * @param  samples  Число замеров для усреднения
 * @return          Среднее значение координаты, иначе -1
 */
int read_filtered_coordinate(uint8_t command, uint8_t samples)
{
    int32_t sum = 0;
    uint8_t valid = 0;

    for (uint8_t i = 0; i < samples; i++) {
        int val = read_coordinate(command);
        if (val > 0) {   // только корректные измерения 
            sum += val;
            valid++;
        }
        HAL_DelayMs(2);  // пауза между измерениями
    }

    if (valid == 0) {
        return -1;       // соответственно нет данных
    }

    return sum / valid;  // среднее значение
}

/**
 * @brief          Линейное преобразование координаты в другой диапазон
 * @param  value   Исходное значение
 * @param  r1_max  Верхняя граница исходного диапазона
 * @param  r1_min  Нижняя граница исходного диапазона
 * @param  r2_max  Верхняя граница целевого диапазона
 * @param  r2_min  Нижняя граница целевого диапазона
 * @return         Преобразованное значение с ограничением по границам
 */
uint16_t transform(uint16_t value, uint16_t r1_max, uint16_t r1_min,
                   uint16_t r2_max, uint16_t r2_min)
{
    int scale;    
    int res;

    if (value <= r1_min) {
        return r2_min;  
    }
    if (value >= r1_max) {
        return r2_max; 
    }

    scale = (r2_max - r2_min) * 1000 / (r1_max - r1_min);  
    res = (value - r1_min) * scale / 1000;  // преобразование координат с тачпада в координаты экрана

    if (res < r2_min) {
        res = r2_min;  
    }
    if (res > r2_max) {
        res = r2_max; 
    }

    return res;
}

/**
 * @brief  Рисование линий при движении стилуса по экрану
 */
void touch_draw_lines(void)
{
    int x;    int raw_x;    int dx;    static int last_x = -1;
    int y;    int raw_y;    int dy;    static int last_y = -1;

    if (!touch_read_averaged(&raw_x, &raw_y) ||
        !touch_raw_to_screen(raw_x, raw_y, &x, &y)) {
        last_x = -1;
        last_y = -1;
        return;  // палец не на экране — сброс штриха
    }

    if (last_x >= 0) {
        dx = x - last_x;
        dy = y - last_y;
        if (dx * dx + dy * dy > TOUCH_MAX_JUMP_SQ) {
            /* скачок при отрыве — чтобыне тянуть линию через экран */
            last_x = -1;
            last_y = -1;
            touch_draw_stamp(x, y);  // только точка в новом месте
            return;
        }
        touch_stamp_line(last_x, last_y, x, y);  // продолжение штриха
    } else {
        touch_draw_stamp(x, y);  // первое касание — метка
    }

    last_x = x;  // запомнить для следующего кадра
    last_y = y;
}

/**
 * @brief  Обработка касания и отрисовка маркера 
 *
 * Рисует маркер (прямоугольник 10×10) в точке касания, если координаты
 * изменились больше чем на 20 пикселей
 */
void process_touchpad(void)
{
    int raw_x;    int sx;    static int last_raw_x = 0;
    int raw_y;    int sy;    static int last_raw_y = 0;

    if (!touch_read_averaged(&raw_x, &raw_y) ||
        !touch_raw_to_screen(raw_x, raw_y, &sx, &sy)) {
        return;  // выход, если нет касания
    }

    /* игнорировать "дрожание" при касании*/
    if (ABS(raw_x - last_raw_x) < TOUCH_NOISE_THRESHOLD &&
        ABS(raw_y - last_raw_y) < TOUCH_NOISE_THRESHOLD) {
        return;
    }

    last_raw_x = raw_x;
    last_raw_y = raw_y;

    /* маркер 10×10 */
    draw_rect(10, 10, sy, sx, TOUCH_DRAW_COLOR);
}
