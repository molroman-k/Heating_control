#include "storage.h"
#include <Preferences.h>

static Preferences prefs;

// ==============================================================
//  ЗАГРУЗКА ПО УМОЛЧАНИЮ (если ключа нет)
// ==============================================================
static void loadDefaults() {
    cfg = Config();   // значения по умолчанию из state.h
}

// ==============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ==============================================================
void storageBegin() {
    prefs.begin("heating", false);
}

// ==============================================================
//  ЗАГРУЗКА
// ==============================================================
void storageLoad() {
    loadDefaults();

    if (!prefs.isKey("Kp")) return;   // первый запуск — оставляем defaults

    cfg.Kp = prefs.getFloat("Kp", cfg.Kp);
    cfg.Ki = prefs.getFloat("Ki", cfg.Ki);
    cfg.Kd = prefs.getFloat("Kd", cfg.Kd);

    cfg.valveTravelTime   = prefs.getInt("valveTravel", cfg.valveTravelTime);
    cfg.valveType         = prefs.getInt("valveType",   cfg.valveType);
    cfg.valveInverted     = prefs.getBool("valveInv",   cfg.valveInverted);
    cfg.minPulseTime      = prefs.getInt("minPulse",    cfg.minPulseTime);
    cfg.maxPulseTime      = prefs.getInt("maxPulse",    cfg.maxPulseTime);
    cfg.minSwitchInterval = prefs.getInt("minSwitch",   cfg.minSwitchInterval);
    cfg.curveType         = prefs.getInt("curveType",   cfg.curveType);

    cfg.weatherEnabled = prefs.getBool("weatherEn", true);
    cfg.tVTStartDelay = prefs.getInt("tVTStart", 60000);
    cfg.tVTClose = prefs.getInt("tVTClose", 30000);
    cfg.roomKp = prefs.getFloat("roomKp", 2.0f);
    cfg.roomKi = prefs.getFloat("roomKi", 0.01f);
    cfg.roomKd = prefs.getFloat("roomKd", 0.0f);
    cfg.roomMaxCorr = prefs.getFloat("roomMaxCorr", 5.0f);


    // Кривая
    for (int i = 0; i < CURVE_POINTS; i++) {
        char k[12];
        snprintf(k, sizeof(k), "cOut%d", i);
        cfg.curve[i].outdoor = prefs.getFloat(k, cfg.curve[i].outdoor);
        snprintf(k, sizeof(k), "cSup%d", i);
        cfg.curve[i].supply  = prefs.getFloat(k, cfg.curve[i].supply);
    }
    cfg.selectedPreset = prefs.getInt("preset", cfg.selectedPreset);
    cfg.outdoorSource = prefs.getInt("outdoorSrc", cfg.outdoorSource);
    cfg.seasonMode = (int)prefs.getUChar("season", (uint8_t)cfg.seasonMode);
    cfg.summerTempHigh = prefs.getFloat("sumHigh", cfg.summerTempHigh);
    cfg.summerTempLow  = prefs.getFloat("sumLow",  cfg.summerTempLow);

    cfg.manual_mode = prefs.getBool("manual", cfg.manual_mode);
    cfg.fallbackTemp= prefs.getFloat("fallback", cfg.fallbackTemp);

        // MQTT
    cfg.mqttEnabled = prefs.getBool("mqttEn", true);
    prefs.getString("deviceId", String(cfg.deviceId)).toCharArray(cfg.deviceId, sizeof(cfg.deviceId));
    prefs.getString("mqttHost", String(cfg.mqttHost)).toCharArray(cfg.mqttHost, sizeof(cfg.mqttHost));
    cfg.mqttPort = prefs.getInt("mqttPort", 1883);
    prefs.getString("mqttUser", String(cfg.mqttUser)).toCharArray(cfg.mqttUser, sizeof(cfg.mqttUser));
    prefs.getString("mqttPass", String(cfg.mqttPass)).toCharArray(cfg.mqttPass, sizeof(cfg.mqttPass));

    // Погода
    prefs.getString("city",   String(cfg.city)).toCharArray(cfg.city, sizeof(cfg.city));
    prefs.getString("apiKey", String(cfg.apiKey)).toCharArray(cfg.apiKey, sizeof(cfg.apiKey));
    cfg.roomSetpoint     = prefs.getFloat("roomSetpoint", cfg.roomSetpoint);
    cfg.roomDeadband     = prefs.getFloat("roomDeadband", cfg.roomDeadband);
    cfg.roomCorrection   = prefs.getFloat("roomCorrect",  cfg.roomCorrection);
    cfg.roomMaxCorrect   = prefs.getFloat("roomMaxCorr",  cfg.roomMaxCorrect);
    cfg.returnProtectEn  = prefs.getBool ("retProtEn",    cfg.returnProtectEn);
    cfg.minReturnTemp    = prefs.getFloat("minRetTemp",   cfg.minReturnTemp);
    cfg.requestConfigPortal = prefs.getBool("reqCfgPortal", false);
    cfg.roomSource    = prefs.getInt("roomSource", DEF_ROOM_SOURCE);
    cfg.roomCorrectEn = prefs.getBool("roomCorrectEn", false);
    cfg.roomSetpoint   = prefs.getFloat("roomSetpoint", DEF_ROOM_SETPOINT);
    cfg.roomDeadband   = prefs.getFloat("roomDeadband", DEF_ROOM_DEADBAND);
    cfg.roomCorrection = prefs.getFloat("roomCorrect",  DEF_ROOM_CORRECT);
    cfg.roomMaxCorrect = prefs.getFloat("roomMaxCorr",  DEF_ROOM_MAX_CORR);
    
        // График
    for (int i = 0; i < GRAPH_PARAMS; i++) {
        char key[16];
        snprintf(key, sizeof(key), "gphEn%d", i);
        cfg.graphParamEn[i] = prefs.getBool(key, cfg.graphParamEn[i]);
        snprintf(key, sizeof(key), "gphCol%d", i);
        cfg.graphParamColor[i] = prefs.getUShort(key, cfg.graphParamColor[i]);
        // Валидация индекса цвета
        if (cfg.graphParamColor[i] >= GRAPH_COLORS) {
            cfg.graphParamColor[i] = 0;
        }
    }

    // Валидация
    if (cfg.valveTravelTime < VALVE_TRAVEL_MIN || cfg.valveTravelTime > VALVE_TRAVEL_MAX)
        cfg.valveTravelTime = DEF_VALVE_TRAVEL;
    if (cfg.valveType < 0 || cfg.valveType > 1)
        cfg.valveType = VALVE_THERMAL;
    if (cfg.minPulseTime < MIN_PULSE_MIN || cfg.minPulseTime > MIN_PULSE_MAX)
        cfg.minPulseTime = DEF_MIN_PULSE;
    if (cfg.maxPulseTime < MAX_PULSE_MIN || cfg.maxPulseTime > MAX_PULSE_MAX)
        cfg.maxPulseTime = DEF_MAX_PULSE;
    if (cfg.minSwitchInterval < MIN_SWITCH_INT_MIN || cfg.minSwitchInterval > MIN_SWITCH_INT_MAX)
        cfg.minSwitchInterval = DEF_MIN_SWITCH_INT;
    if (cfg.curveType < 0 || cfg.curveType > CURVE_CUSTOM)
        cfg.curveType = CURVE_STANDARD;
    if (cfg.outdoorSource < 0 || cfg.outdoorSource > 2)
    cfg.outdoorSource = DEF_OUTDOOR_SOURCE;

    Serial.println("[storage] настройки загружены");
}

// ==============================================================
//  СОХРАНЕНИЕ
// ==============================================================
void storageSave() {
    prefs.putFloat("Kp", cfg.Kp);
    prefs.putFloat("Ki", cfg.Ki);
    prefs.putFloat("Kd", cfg.Kd);

    prefs.putInt("valveTravel", cfg.valveTravelTime);
    prefs.putInt("valveType",   cfg.valveType);
    prefs.putBool("valveInv",   cfg.valveInverted);
    prefs.putInt("minPulse",    cfg.minPulseTime);
    prefs.putInt("maxPulse",    cfg.maxPulseTime);
    prefs.putInt("minSwitch",   cfg.minSwitchInterval);
    prefs.putInt("curveType",   cfg.curveType);
    for (int i = 0; i < CURVE_POINTS; i++) {
        char k[12];
        snprintf(k, sizeof(k), "cOut%d", i);
        prefs.putFloat(k, cfg.curve[i].outdoor);
        snprintf(k, sizeof(k), "cSup%d", i);
        prefs.putFloat(k, cfg.curve[i].supply);
    }
    prefs.putInt("preset", cfg.selectedPreset);

    prefs.putBool("weatherEn", cfg.weatherEnabled);
    prefs.putInt("tVTStart", cfg.tVTStartDelay);
    prefs.putInt("tVTClose", cfg.tVTClose);
    prefs.putFloat("roomKp", cfg.roomKp);
    prefs.putFloat("roomKi", cfg.roomKi);
    prefs.putFloat("roomKd", cfg.roomKd);
    prefs.putFloat("roomMaxCorr", cfg.roomMaxCorr);

    prefs.putUChar("season",  (uint8_t)cfg.seasonMode);
    prefs.putFloat("sumHigh", cfg.summerTempHigh);
    prefs.putFloat("sumLow",  cfg.summerTempLow);

    prefs.putBool("manual",   cfg.manual_mode);
    prefs.putFloat("fallback",cfg.fallbackTemp);

    // MQTT
    prefs.putBool("mqttEn",     cfg.mqttEnabled);
    prefs.putString("deviceId", cfg.deviceId);
    prefs.putString("mqttHost", cfg.mqttHost);
    prefs.putInt("mqttPort",    cfg.mqttPort);
    prefs.putString("mqttUser", cfg.mqttUser);
    prefs.putString("mqttPass", cfg.mqttPass);

    prefs.putString("city",   cfg.city);
    prefs.putString("apiKey", cfg.apiKey);
    prefs.putInt("outdoorSrc", cfg.outdoorSource);
    prefs.putFloat("roomSetpoint", cfg.roomSetpoint);
    prefs.putFloat("roomDeadband", cfg.roomDeadband);
    prefs.putFloat("roomCorrect",  cfg.roomCorrection);
    prefs.putFloat("roomMaxCorr",  cfg.roomMaxCorrect);
    prefs.putBool ("retProtEn",    cfg.returnProtectEn);
    prefs.putFloat("minRetTemp",   cfg.minReturnTemp);
    prefs.putBool("reqCfgPortal", cfg.requestConfigPortal);
    prefs.putInt("roomSource",   cfg.roomSource);
    prefs.putBool("roomCorrectEn", cfg.roomCorrectEn);
    prefs.putFloat("roomSetpoint", cfg.roomSetpoint);
    prefs.putFloat("roomDeadband", cfg.roomDeadband);
    prefs.putFloat("roomCorrect",  cfg.roomCorrection);
    prefs.putFloat("roomMaxCorr",  cfg.roomMaxCorrect);

        // График
    for (int i = 0; i < GRAPH_PARAMS; i++) {
        char key[16];
        snprintf(key, sizeof(key), "gphEn%d", i);
        prefs.putBool(key, cfg.graphParamEn[i]);
        snprintf(key, sizeof(key), "gphCol%d", i);
        prefs.putUShort(key, cfg.graphParamColor[i]);
    }

    Serial.println("[storage] настройки сохранены");
}