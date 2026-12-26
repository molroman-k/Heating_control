#pragma once
#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "sensors/FilteredSensor.h"   // подключаем наш класс


//br3ttb/PID@^1.2.1

// ==============================================================
//  ТОЧКА КРИВОЙ
// ==============================================================
struct CurvePoint {
    float outdoor;
    float supply;
};

// ==============================================================
//  КОНФИГУРАЦИЯ (сохраняется в Preferences)
// ==============================================================

struct Config {
    // ===== PID =====
    float Kp = DEF_KP;
    float Ki = DEF_KI;
    float Kd = DEF_KD;

    // ===== График =====
    bool     graphParamEn[GRAPH_PARAMS]    = {true, true, true, true, false, false, false, false, false};
    uint16_t graphParamColor[GRAPH_PARAMS] = {2, 1, 3, 0, 5, 6, 12, 4, 10}; 

    // ===== Коррекция по комнате (СТАРЫЕ ПОЛЯ) =====
    float roomSetpoint    = 22.0f;
    float roomDeadband    = 0.5f;
    float roomCorrection  = 5.0f;
    float roomMaxCorrect  = 10.0f;

    // ===== Защита по обратке =====
    bool  returnProtectEn = true;
    float minReturnTemp   = 40.0f;

    // ===== Клапан (СТАРЫЕ ПОЛЯ) =====
    int  valveType         = VALVE_THERMAL;
    bool valveInverted     = false;
    int  valveTravelTime   = DEF_VALVE_TRAVEL;
    int  minPulseTime      = DEF_MIN_PULSE;
    int  maxPulseTime      = DEF_MAX_PULSE;
    int  minSwitchInterval = DEF_MIN_SWITCH_INT;

    int outdoorSource = DEF_OUTDOOR_SOURCE;
    int roomSource = DEF_ROOM_SOURCE;
    bool roomCorrectEn = false;

    // ===== Кривая =====
    int  curveType = CURVE_STANDARD;
    CurvePoint curve[CURVE_POINTS] = {
        {-35, 75}, {-10, 58}, {0, 45}, {10, 35}
    };
    int selectedPreset = 0;

    // ===== Сезоны =====
    int   seasonMode      = AUTO_SEASON;
    float summerTempHigh  = DEF_SUMMER_HIGH;
    float summerTempLow   = DEF_SUMMER_LOW;

    // ===== Режим =====
    bool manual_mode = false;

    // ===== Аварийная подача =====
    float fallbackTemp = DEF_FALLBACK;

    // ===== MQTT =====
    bool mqttEnabled = true;
    char deviceId[24] = "";
    char mqttHost[64] = "broker-cn.emqx.io";
    int  mqttPort     = 1883;
    char mqttUser[32] = "";
    char mqttPass[64] = "";

    // ===== Погода (СТАРЫЕ ПОЛЯ) =====
    char city[32]    = "Biysk";
    char apiKey[64]  = "ee21fd12-7a39-4289-9ef8-2f5d9773600f";

    // ===== Wi-Fi =====
    bool requestConfigPortal = false;

    // ==============================================================
    //  🔴 НОВЫЕ ПОЛЯ — ТОЛЬКО ЗДЕСЬ, В КОНЦЕ СТРУКТУРЫ!
    // ==============================================================
    
    // Каскадный ПИД (мастер-контур по комнате)
    float roomKp = 2.0f;
    float roomKi = 0.01f;
    float roomKd = 0.0f;
    float roomMaxCorr = 5.0f;

    // Параметры термопривода (прогрев/остывание воска)
    int tVTStartDelay = 40000;
    int tVTClose = 60000;

    // Флаг включения погоды
    bool weatherEnabled = true;
};

// ==============================================================
//  ТЕКУЩЕЕ СОСТОЯНИЕ (не сохраняется)
// ==============================================================
struct Runtime {
    // Датчики
    float temp_out       = 0.0f;
    float temp_in        = 20.0f;
    float temp_return    = 0.0f;    // обратка котла (новое)
    float temp_boiler    = 0.0f;    // подача котла (новое)
    float temp_dhw       = 0.0f;    // бойлер ГВС (новое)
    float temp_room      = -127.0f;    // комната (новое)
    float temp_room_local  = -127.0f;
    float temp_room_remote = -127.0f;
    float room_hum_remote     = -1.0f;   // влажность (от WiFi-датчика)
    float room_battery_remote = -1.0f;   // заряд батареи (%)
    unsigned long lastRoomRemoteMs = 0;  // когда последний раз приходили данные
    int   roomSourceActive = 2;
    float roomCorrectionApplied = 0.0f;   // применённая коррекция, °C

    bool outdoorValid = false;   // итоговый флаг для UI
    bool returnProtectActive = false;   // защита сработала

    
    float temp_out_local = 0.0f;   // улица с локального датчика
    int   outdoorSourceActive = 0; // фактический источник (0=инет, 1=локальный, 2=fallback)

    float target_supply  = 40.0f;
    bool  weatherValid   = false;
    unsigned long lastWeatherSuccess = 0;   // ← время последнего успеха

    // Клапан / насос
    int   current_pulse_ms = 0;
    float valve_power_percent = 0.0f;   // 0..100, мощность для термопривода (с десятыми)
    bool  valve_output     = false;
    bool pumpOn = false;
    // Сезон
    bool  summerState = false;

    // PID
    double pidInput    = 20.0;
    double pidOutput   = 0.0;
    double pidSetpoint = 40.0;

    // Служебное
    bool  timeIsSet      = false;
    bool  backlightOn    = true;
    bool  offlineMode    = false;   // ← ДОБАВИТЬ: true = Wi-Fi нет, работаем автономно
    unsigned long lastActivity = 0;

    // UI
    bool  inSettings    = false;
    bool  editingValue  = false;
    bool  editingCurve  = false;
    int   subMenuIndex  = 0;
    int   editPointIndex= 0;
    int   editStep      = 0;
    bool  editOutdoor   = true;
    bool  showGraph     = false;
    bool  graph24h      = true;
};

// ==============================================================
//  ИСТОРИЯ (одна точка)
// ==============================================================
struct HistoryPoint {
    float outdoor;
    float supply;
    float target;
};

// ==============================================================
//  ДАТЧИК
// ==============================================================
constexpr int MAX_SENSORS = 8;    // максимум DS18B20 на шине

struct Sensor {
    uint8_t address[8] = {0};       // ROM-адрес DS18B20
    float   value      = -127.0f;   // текущее значение
    float   rawValue   = -127.0f;   // ← сырое значение (для отладки)
    SensorRole role    = ROLE_UNASSIGNED;
    bool    present    = false;
    FilteredSensor filter;   // ← ДОБАВИТЬ: фильтр для этого датчика

    // Статус достоверности
    uint32_t lastValidMs = 0;       // millis() последнего валидного чтения
    uint8_t  errorCount  = 0;       // счётчик ошибок подряд

    // Проверки
    bool isValid() const {
        return present
            && value > TEMP_INVALID_MIN
            && value < TEMP_INVALID_MAX
            && errorCount < SENSOR_ERR_MAX;
    }

    bool isStale() const {
        return lastValidMs > 0
            && (millis() - lastValidMs > T_SENSOR_STALE);
    }
};

// ==============================================================
//  ГЛОБАЛЬНЫЕ ЭКЗЕМПЛЯРЫ
// ==============================================================
extern Config  cfg;
extern Runtime rt;

extern Sensor g_sensors[MAX_SENSORS];
extern int    g_sensorCount;

// Настройки считаются "грязными" — сохраним через T_SAVE_DEBOUNCE
extern bool          g_settingsDirty;
extern unsigned long g_settingsDirtySince;

void markSettingsDirty();
void processDelayedSave();
inline SeasonMode seasonMode() { return (SeasonMode)cfg.seasonMode; }