#pragma once
#include <Arduino.h>

// ==============================================================
//  ПИНЫ
// ==============================================================
#define PIN_ONE_WIRE      32
#define PIN_PUMP_RELAY    33//13
//#define PIN_VALVE_PWM     12
#define PIN_VALVE_OPEN   12   // канал 1 — открытие (уже есть)
#define PIN_VALVE_CLOSE   14               // канал 2 — закрытие
#define PIN_TFT_BL        15
#define PIN_TFT_CS        5
#define PIN_TFT_RST       21
#define PIN_TFT_DC        22
#define PIN_TFT_MOSI      23
#define PIN_TFT_SCLK      18
#define PIN_ENC_CLK       26
#define PIN_ENC_DT        27
#define PIN_ENC_BTN       4

// ==============================================================
//  ДИСПЛЕЙ
// ==============================================================
constexpr int   TFT_WIDTH        = 240;
constexpr int   TFT_HEIGHT       = 320;
constexpr uint32_t TFT_SPI_FREQ  = 27000000;



// ==============================================================
//  ЦВЕТОВАЯ ПАЛИТРА (High Performance HMI, ISA-101)
//  Принцип: цвет — только для аномалий. Данные — белые.
// ==============================================================

// Фон
#define COL_BG          0x1082   // RGB(16,16,16) — тёмно-серый
#define COL_PANEL       0x0841   // RGB(8,8,8) — панели
#define COL_GRID        0x39E7   // RGB(60,60,60) — сетка графика

// Текст
#define COL_TEXT        0xFFFF   // белый — основной
#define COL_DIM         0x8410   // серый — приглушённый

// Акценты (ISA-101)
#define COL_ACTIVE      0x07FF   // циан — активный выбор
#define COL_EDIT        0xFFE0   // жёлтый — редактирование
#define COL_MANUAL      0x4410   // синий — ручной режим

// Статусы (только для аномалий!)
#define COL_OK          0x07E0   // зелёный — норма
#define COL_ERROR       0xF800   // красный — ошибка/защита
#define COL_WARN        0xFD20   // оранжевый — предупреждение

// Данные
#define COL_VALUE       0xFFFF   // белый — значения
#define COL_VALVE       0xFFFF   // белый — клапан

// График (отдельный экран)
#define COL_GRAPH_OUT    0x07FF  // циан — улица
#define COL_GRAPH_SUPPLY 0xFFE0  // жёлтый — подача
#define COL_GRAPH_TARGET 0x07E0  // зелёный — уставка

// ==============================================================
//  КОМНАТА И ЗАЩИТА ОБРАТКИ
// ==============================================================
constexpr float DEF_ROOM_SETPOINT = 22.0f;
constexpr float DEF_ROOM_DEADBAND = 0.5f;
constexpr float DEF_ROOM_CORRECT  = 5.0f;
constexpr float DEF_ROOM_MAX_CORR = 10.0f;

constexpr float DEF_MIN_RETURN_TEMP = 40.0f;
constexpr float RETURN_TEMP_HYST    = 3.0f;   // гистерезис
constexpr float ROOM_SETPOINT_MIN = 15.0f, ROOM_SETPOINT_MAX = 30.0f;
constexpr float ROOM_DEADBAND_MIN = 0.1f,  ROOM_DEADBAND_MAX = 2.0f;
constexpr float ROOM_CORRECT_MIN  = 0.0f,  ROOM_CORRECT_MAX  = 20.0f;
constexpr float ROOM_MAX_CORR_MIN = 0.0f,  ROOM_MAX_CORR_MAX = 30.0f;
constexpr float MIN_RETURN_MIN    = 20.0f, MIN_RETURN_MAX    = 70.0f;


// ==============================================================
//  ГРАФИК
// ==============================================================
constexpr int GRAPH_PARAMS      = 9;
constexpr int GRAPH_COLORS      = 16;
constexpr int GRAPH_POINTS_24H  = 60;
constexpr int GRAPH_POINTS_1H   = 60;
constexpr unsigned long GRAPH_INT_24H = 1440000;  // 24 мин
constexpr unsigned long GRAPH_INT_1H  = 60000;    // 1 мин

// Палитра цветов (16 различимых на тёмном фоне)
constexpr uint16_t GRAPH_PALETTE[GRAPH_COLORS] = {
    0xFFFF,  // 0  Белый
    0xFFE0,  // 1  Жёлтый
    0x07FF,  // 2  Циан
    0x07E0,  // 3  Зелёный
    0xF800,  // 4  Красный
    0xFD20,  // 5  Оранжевый
    0xF81F,  // 6  Маджента
    0xFC18,  // 7  Розовый
    0x7FE0,  // 8  Салатовый
    0x7D7F,  // 9  Голубой
    0xFEA0,  // 10 Золотой
    0x07F0,  // 11 Бирюзовый
    0xB5DF,  // 12 Лавандовый
    0xFDD7,  // 13 Персиковый
    0x9FF3,  // 14 Мятный
    0xC618,  // 15 Светло-серый
};

constexpr const char* GRAPH_COLOR_NAMES[GRAPH_COLORS] = {
    "Белый", "Жёлтый", "Циан", "Зелёный",
    "Красный", "Оранжевый", "Маджента", "Розовый",
    "Салатовый", "Голубой", "Золотой", "Бирюзовый",
    "Лавандовый", "Персиковый", "Мятный", "Св. серый"
};

constexpr const char* GRAPH_PARAM_NAMES[GRAPH_PARAMS] = {
    "Улица", "Подача", "Уставка", "Комната",
    "Обр.котла", "Под.котла", "Коррекция", "ГВС", "Клапан"
};
constexpr int GRAPH_MAX_ACTIVE = 4;

// ==============================================================
//  СЕТЬ / MQTT / NTP
// ==============================================================
#define AP_NAME  "TEPLO"
#define AP_PASS  "12345678"
constexpr const char* MQTT_HOST = "broker-cn.emqx.io";
constexpr uint16_t    MQTT_PORT   = 1883;
constexpr const char* NTP_SERVER  = "pool.ntp.org";
constexpr long        GMT_OFFSET  = 25200;   // UTC+7 (Бийск)
constexpr int         DST_OFFSET  = 0;




// ==============================================================
//  ИСТОЧНИКИ УЛИЦЫ И КОМНАТЫ
// ==============================================================
enum OutdoorSource : uint8_t {
    OUTDOOR_PRIORITY_LOCAL    = 0,   // локальный → интернет → аварийный
    OUTDOOR_PRIORITY_INTERNET = 1    // интернет → локальный → аварийный
};
constexpr int DEF_OUTDOOR_SOURCE = OUTDOOR_PRIORITY_LOCAL;

enum RoomSource : uint8_t {
    ROOM_PRIORITY_LOCAL  = 0,   // локальный → удалённый
    ROOM_PRIORITY_REMOTE = 1    // удалённый → локальный
};
constexpr int DEF_ROOM_SOURCE = ROOM_PRIORITY_LOCAL;

// ==============================================================
//  ТАЙМИНГИ (мс)
// ==============================================================
constexpr unsigned long T_SENSOR_READ      = 3000;
constexpr unsigned long T_SENSOR_STALE = 30000;   // 30 сек — данные устарели
constexpr uint8_t       SENSOR_ERR_MAX = 5;       // 5 ошибок подряд = нет связи
constexpr unsigned long T_WEATHER_READ     = 3600000;   // 60 минут (1 час)
constexpr unsigned long T_NTP_RETRY        = 60000;     // 1 мин
constexpr unsigned long T_MQTT_PUBLISH     = 10000;     // 30 сек
constexpr unsigned long T_MQTT_RECONNECT   = 5000;
constexpr unsigned long T_DISPLAY_REFRESH  = 250;
constexpr unsigned long T_BACKLIGHT_TIMEOUT= 600000;    // 10 мин
constexpr unsigned long T_SAVE_DEBOUNCE    = 5000;      // 5 сек

// ==============================================================
//  ИСТОРИЯ
// ==============================================================
constexpr int HISTORY_SIZE_24H       = 48;
constexpr unsigned long HISTORY_INT_24H = 1800000;      // 30 мин
constexpr int HISTORY_SIZE_1H        = 60;
constexpr unsigned long HISTORY_INT_1H  = 60000;        // 1 мин

// ==============================================================
//  КРИВАЯ
// ==============================================================
constexpr int CURVE_POINTS = 4;

// ==============================================================
//  ГРАНИЦЫ ЗНАЧЕНИЙ (для валидации и UI)
// ==============================================================
constexpr float TEMP_INVALID_MIN   = -50.0f;
constexpr float TEMP_INVALID_MAX   = 150.0f;
constexpr float OUTDOOR_MIN        = -50.0f;
constexpr float OUTDOOR_MAX        = 60.0f;

constexpr float KP_MIN = 0.0f,   KP_MAX = 1000.0f;
constexpr float KI_MIN = 0.0f,   KI_MAX = 1000.0f;
constexpr float KD_MIN = 0.0f,   KD_MAX = 1000.0f;

// ==============================================================
//  КЛАПАН
// ==============================================================
constexpr int DEF_VALVE_TRAVEL   = 30000;   // 30 сек
constexpr int VALVE_TRAVEL_MIN   = 1000;    // 3 сек
constexpr int VALVE_TRAVEL_MAX   = 300000;   // 300 сек
constexpr int VALVE_TRAVEL_STEP  = 1000;     // 1 сек

constexpr int DEF_MIN_PULSE      = 1000;     // 3 сек
constexpr int MIN_PULSE_MIN      = 500;      // 0.5 сек
constexpr int MIN_PULSE_MAX      = 30000;    // 30 сек
constexpr int MIN_PULSE_STEP     = 500;      // 0.5 сек

constexpr int DEF_MAX_PULSE      = 0;        // 0 = авто (= valveTravelTime)
constexpr int MAX_PULSE_MIN      = 0;
constexpr int MAX_PULSE_MAX      = 300000;
constexpr int MAX_PULSE_STEP     = 500;
// Клапан: время прогрева/остывания воска
constexpr int START_DELAY_MIN   = 10000;   // 10 сек
constexpr int START_DELAY_MAX   = 180000;  // 180 сек
constexpr int START_DELAY_STEP  = 5000;    // 5 сек

constexpr int TCLOSE_MIN        = 5000;    // 5 сек
constexpr int TCLOSE_MAX        = 120000;  // 120 сек
constexpr int TCLOSE_STEP       = 5000;    // 5 сек


constexpr int DEF_MIN_SWITCH_INT = 10;       // 10 сек
constexpr int MIN_SWITCH_INT_MIN = 0;
constexpr int MIN_SWITCH_INT_MAX = 120;      // 2 мин
constexpr int MIN_SWITCH_INT_STEP= 1;

constexpr float FALLBACK_MIN = 20.0f, FALLBACK_MAX = 90.0f;
constexpr float SUMMER_HI_MIN = 5.0f, SUMMER_HI_MAX = 35.0f;
constexpr float SUMMER_LO_MIN = 5.0f, SUMMER_LO_MAX = 35.0f;

// ==============================================================
//  ЗНАЧЕНИЯ ПО УМОЛЧАНИЮ
// ==============================================================
constexpr float DEF_KP = 5.0f;
constexpr float DEF_KI = 0.1f;
constexpr float DEF_KD = 1.0f;
constexpr float DEF_SUMMER_HIGH  = 18.0f;
constexpr float DEF_SUMMER_LOW   = 16.0f;
constexpr float DEF_FALLBACK     = 55.0f;
// ==============================================================
//  ТИПЫ / ENUM'Ы
// ==============================================================
enum SeasonMode : uint8_t {
    AUTO_SEASON = 0,
    SUMMER_FORCED,
    WINTER_FORCED
};

// Роли датчиков (пока используем, расширим на Этапе 2)
enum SensorRole : uint8_t {
    ROLE_UNASSIGNED = 0,
    ROLE_SUPPLY,          // подача СО (в систему отопления)
    ROLE_RETURN,          // обратка котла
    ROLE_BOILER_SUPPLY,   // подача котла (выход из котла)
    ROLE_DHW,             // бойлер ГВС
    ROLE_OUTDOOR_LOCAL,   // улица (локальный датчик)
    ROLE_ROOM             // комната
};

enum ValveType : uint8_t {
    VALVE_THERMAL = 0,
    VALVE_3POINT  = 1
};

enum CurveType : uint8_t {
    CURVE_EXTREME = 0,
    CURVE_STANDARD,
    CURVE_ECONOMY,
    CURVE_SOFT,
    CURVE_CUSTOM
};

constexpr int CURVE_PRESET_COUNT = 4;