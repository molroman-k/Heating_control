#include "mqtt_client.h"
#include "state.h"
#include "config.h"
#include "storage.h"
#include "sensors/sensor_manager.h"
#include "control/control.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

static WiFiClient   wifiClient;
static PubSubClient mqtt(wifiClient);

static unsigned long lastPublish  = 0;
static unsigned long lastReconnect= 0;

// ==============================================================
//  ТОПИКИ
// ==============================================================
static String topicStatus() {
    return String("heating/") + cfg.deviceId + "/status";
}
static String topicConfig() {
    return String("heating/") + cfg.deviceId + "/config";
}
static String topicSet() {
    return String("heating/") + cfg.deviceId + "/set";
}
static String topicLwt() {
    return String("heating/") + cfg.deviceId + "/online";
}

// ==============================================================
//  ПРОТОТИПЫ
// ==============================================================
static void mqttPublishParams();   // ← ДОБАВИТЬ ЭТУ СТРОКУ

// ==============================================================
//  ТАБЛИЦА НАСТРАИВАЕМЫХ ПАРАМЕТРОВ
// ==============================================================
enum ParamType { PT_FLOAT, PT_INT, PT_BOOL, PT_ENUM };

struct MqttParam {
    const char* name;      // имя топика (например, "Kp")
    void*       ptr;       // указатель на поле в cfg
    ParamType   type;
    float       minVal;    // для валидации
    float       maxVal;
};

static const MqttParam params[] = {
    // PID
    {"Kp", &cfg.Kp, PT_FLOAT, 0, 1000},
    {"Ki", &cfg.Ki, PT_FLOAT, 0, 1000},
    {"Kd", &cfg.Kd, PT_FLOAT, 0, 1000},
    
    // Отопление
    {"fallbackTemp", &cfg.fallbackTemp, PT_FLOAT, 20, 90},
    {"summerHigh",   &cfg.summerTempHigh, PT_FLOAT, 5, 35},
    {"summerLow",    &cfg.summerTempLow, PT_FLOAT, 5, 35},
    
    // Коррекция по комнате
    {"roomSetpoint",   &cfg.roomSetpoint, PT_FLOAT, 15, 30},
    {"roomCorrectEn",  &cfg.roomCorrectEn, PT_BOOL, 0, 1},
    {"roomDeadband",   &cfg.roomDeadband, PT_FLOAT, 0.1, 2.0},
    {"roomCorrection", &cfg.roomCorrection, PT_FLOAT, 0, 20},
    {"roomMaxCorrect", &cfg.roomMaxCorrect, PT_FLOAT, 0, 30},
    {"roomSource",     &cfg.roomSource, PT_INT, 0, 1},
    
    // Защита обратки
    {"returnProtectEn", &cfg.returnProtectEn, PT_BOOL, 0, 1},
    {"minReturnTemp",   &cfg.minReturnTemp, PT_FLOAT, 20, 70},
    
    // Источник улицы
    {"outdoorSource", &cfg.outdoorSource, PT_INT, 0, 1},
    
    // Режимы
    {"manualMode", &cfg.manual_mode, PT_BOOL, 0, 1},
    {"seasonMode", &cfg.seasonMode, PT_INT, 0, 2},
    {"curveType",  &cfg.curveType, PT_INT, 0, 4},
    
    // Клапан
    {"valveTravelTime", &cfg.valveTravelTime, PT_INT, 5000, 300000},
    {"minPulseTime",    &cfg.minPulseTime, PT_INT, 500, 30000},
    {"maxPulseTime",    &cfg.maxPulseTime, PT_INT, 0, 300000},
    {"minSwitchInterval", &cfg.minSwitchInterval, PT_INT, 0, 120},
    {"valveInverted",   &cfg.valveInverted, PT_BOOL, 0, 1},
    {"tVTStartDelay", &cfg.tVTStartDelay, PT_INT, 10000, 180000},
    {"tVTClose",      &cfg.tVTClose,      PT_INT, 5000,  120000},
};
const int PARAMS_COUNT = sizeof(params) / sizeof(params[0]);


static void onMessage(char* topic, byte* payload, unsigned int len) {
    String t(topic);
    int lastSlash = t.lastIndexOf('/');
    if (lastSlash < 0) return;

    String paramName((char*)topic + lastSlash + 1);

    String value;
    value.reserve(len + 1);
    for (unsigned int i = 0; i < len; i++) {
        value += (char)payload[i];
    }
    value.trim();

    Serial.printf("[MQTT] set %s = %s\n", paramName.c_str(), value.c_str());

    // ===== 1. Обработка ручного управления (только в ручном режиме) =====
    if (paramName == "pump") {
        if (cfg.manual_mode) {
            controlSetPump(value == "on" || value == "true" || value == "1");
        }
        return;
    }
    if (paramName == "valve") {
        if (cfg.manual_mode) {
            controlSetValvePercent(value.toInt());
        }
        return;
    }

    // ===== 2. Обработка параметров из таблицы =====
    bool found = false;
    for (int i = 0; i < PARAMS_COUNT; i++) {
        if (paramName == params[i].name) {
            found = true;
            
            if (params[i].type == PT_FLOAT) {
                float v = value.toFloat();
                v = constrain(v, params[i].minVal, params[i].maxVal);
                *(float*)params[i].ptr = v;
            } 
            else if (params[i].type == PT_INT) {
                int v = value.toInt();
                v = constrain(v, (int)params[i].minVal, (int)params[i].maxVal);
                *(int*)params[i].ptr = v;
            } 
            else if (params[i].type == PT_BOOL) {
                *(bool*)params[i].ptr = (value == "true" || value == "1" || value == "on");
            }
            break;
        }
    }

    if (found) {
        // Специальные действия после изменения
        if (paramName == "Kp" || paramName == "Ki" || paramName == "Kd") {
            controlUpdatePID();
        }
        
        markSettingsDirty();
        mqttPublishConfig(); // Публикуем обновлённый конфиг
        mqttPublishParams();
    } else {
        Serial.printf("[MQTT] неизвестный параметр: %s\n", paramName.c_str());
    }
}

// ==============================================================
//  ПУБЛИКАЦИЯ ОТДЕЛЬНЫХ ПАРАМЕТРОВ (СИММЕТРИЯ)
// ==============================================================
static void mqttPublishParams() {
    if (!mqtt.connected()) return;

    for (int i = 0; i < PARAMS_COUNT; i++) {
        String topic = topicConfig() + "/" + params[i].name;
        String valueStr;

        if (params[i].type == PT_FLOAT) {
            valueStr = String(*(float*)params[i].ptr, 2);
        } else if (params[i].type == PT_INT) {
            valueStr = String(*(int*)params[i].ptr);
        } else if (params[i].type == PT_BOOL) {
            valueStr = (*(bool*)params[i].ptr) ? "true" : "false";
        }

        mqtt.publish(topic.c_str(), valueStr.c_str(), true); // retained = true
    }
}

// ==============================================================
//  ПРОВЕРКА API ПРИ СТАРТЕ
// ==============================================================
bool weatherCheck() {
    if (strlen(cfg.apiKey) == 0) {
        Serial.println("[WEATHER] API key не задан");
        return false;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WEATHER] WiFi не подключён");
        return false;
    }

    Serial.printf("[WEATHER] Проверка API: %s...\n", cfg.city);

    HTTPClient http;
    String url = "http://api.openweathermap.org/data/2.5/weather?q="
                 + String(cfg.city)
                 + "&units=metric&appid=" + String(cfg.apiKey);

    http.begin(url);
    http.setTimeout(7000);
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        DynamicJsonDocument doc(1024);
        DeserializationError err = deserializeJson(doc, payload);

        if (err) {
            Serial.printf("[WEATHER] JSON: %s\n", err.c_str());
            http.end();
            return false;
        }

        float t = doc["main"]["temp"].as<float>();
        const char* city = doc["name"].as<const char*>();
        http.end();

        if (t > -50 && t < 60) {
            Serial.printf("[WEATHER] OK: %s = %.1f C\n", city, t);
            rt.temp_out = t;
            rt.weatherValid = true;
            rt.lastWeatherSuccess = millis();
            return true;
        }
        return false;
    }

    if (httpCode == 401)      Serial.println("[WEATHER] 401 — неверный ключ");
    else if (httpCode == 404) Serial.printf("[WEATHER] 404 — %s не найден\n", cfg.city);
    else if (httpCode < 0)    Serial.printf("[WEATHER] ошибка соединения: %d\n", httpCode);
    else                      Serial.printf("[WEATHER] HTTP код: %d\n", httpCode);

    http.end();
    rt.weatherValid = false;
    return false;
}

// ==============================================================
//  ЗАПРОС ПОГОДЫ (периодический)
// ==============================================================
float getWeather() {
    if (WiFi.status() != WL_CONNECTED) return -999.0f;
    if (strlen(cfg.apiKey) == 0)       return -999.0f;

    HTTPClient http;
    String url = "http://api.openweathermap.org/data/2.5/weather?q="
                 + String(cfg.city)
                 + "&units=metric&appid=" + String(cfg.apiKey);

    http.begin(url);
    http.setTimeout(7000);
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        DynamicJsonDocument doc(1024);
        DeserializationError err = deserializeJson(doc, payload);
        http.end();

        if (err) {
            Serial.printf("[WEATHER] JSON: %s\n", err.c_str());
            return -999.0f;
        }
        if (!doc.containsKey("main") || !doc["main"].containsKey("temp")) {
            return -999.0f;
        }

        float t = doc["main"]["temp"].as<float>();
        if (t > -50 && t < 60) return t;
    } else if (httpCode == 401) {
        Serial.println("[WEATHER] 401");
    } else if (httpCode == 404) {
        Serial.println("[WEATHER] 404");
    } else if (httpCode < 0) {
        Serial.printf("[WEATHER] conn err: %d\n", httpCode);
    }

    http.end();
    return -999.0f;
}

// ==============================================================
//  ПОДКЛЮЧЕНИЕ
// ==============================================================
static void reconnect() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (millis() - lastReconnect < T_MQTT_RECONNECT) return;
    lastReconnect = millis();

    String clientId = String("esp32-") + cfg.deviceId + "-"
                    + String((uint32_t)ESP.getEfuseMac(), HEX);
    String lwt = topicLwt();

    Serial.print("[MQTT] подключаемся... ");
    bool ok = (strlen(cfg.mqttUser) > 0)
        ? mqtt.connect(clientId.c_str(), cfg.mqttUser, cfg.mqttPass,
                       lwt.c_str(), 0, true, "offline")
        : mqtt.connect(clientId.c_str(),
                       lwt.c_str(), 0, true, "offline");

    if (ok) {
        Serial.println("OK");
        mqtt.publish(lwt.c_str(), "online", true);

        String setSub = topicSet() + "/#";
        mqtt.subscribe(setSub.c_str());

        mqttPublishStatus();
        mqttPublishConfig();
        mqttPublishParams();
    } else {
        Serial.printf("FAIL rc=%d\n", mqtt.state());
    }
}

// ==============================================================
//  ПУБЛИКАЦИЯ СТАТУСА
// ==============================================================
void mqttPublishStatus() {
    if (!mqtt.connected()) return;

    StaticJsonDocument<1024> doc;

    // ===== Температуры =====
    doc["temp_out"]        = serialized(String(rt.temp_out, 1));
    doc["temp_out_local"]  = serialized(String(rt.temp_out_local, 1));
    doc["temp_supply"]     = serialized(String(rt.temp_in, 1));
    doc["temp_return"]     = serialized(String(rt.temp_return, 1));
    doc["temp_boiler"]     = serialized(String(rt.temp_boiler, 1));
    doc["temp_dhw"]        = serialized(String(rt.temp_dhw, 1));
    doc["temp_room"]       = serialized(String(rt.temp_room, 1));

    // ===== Управление =====
    doc["target"]          = serialized(String(rt.target_supply, 1));
    doc["room_correction"] = serialized(String(rt.roomCorrectionApplied, 1));
    int valvePercent = (cfg.valveType == VALVE_THERMAL)
        ? rt.valve_power_percent
        : map(rt.current_pulse_ms, 0, cfg.valveTravelTime, 0, 100);
    doc["valve"] = valvePercent;
    doc["pump"]            = rt.pumpOn ? "on" : "off";
    doc["mode"]            = cfg.manual_mode ? "manual" : "auto";
    doc["return_protect"]  = rt.returnProtectActive;
    doc["room_correct_en"] = cfg.roomCorrectEn;

    // ===== Источники =====
    doc["outdoor_src"]     = rt.outdoorSourceActive;
    doc["room_src"]        = rt.roomSourceActive;

    // ===== Сезон =====
    SeasonMode sm = (SeasonMode)cfg.seasonMode;
    doc["season"] = (sm == SUMMER_FORCED) ? "summer"
                  : (sm == WINTER_FORCED) ? "winter" : "auto";

    // ===== Сеть =====
    doc["wifi_rssi"]       = WiFi.RSSI();
    doc["uptime"]          = millis() / 1000;

    // ===== Все датчики =====
    JsonArray sensors = doc.createNestedArray("sensors");
    for (int i = 0; i < g_sensorCount; i++) {
        Sensor& s = g_sensors[i];
        JsonObject o = sensors.createNestedObject();
        o["addr"]  = SensorManager::addressToString(s.address);
        o["role"]  = (int)s.role;
        o["value"] = serialized(String(s.value, 1));
        o["valid"] = s.isValid();
        o["err"]   = s.errorCount;
    }

    char buf[1024];
    size_t n = serializeJson(doc, buf, sizeof(buf));
    mqtt.publish(topicStatus().c_str(), (const uint8_t*)buf, n, false);
}

// ==============================================================
//  ПУБЛИКАЦИЯ КОНФИГА
// ==============================================================
void mqttPublishConfig() {
    if (!mqtt.connected()) return;

    StaticJsonDocument<2048> doc;

    // ===== PID =====
    doc["Kp"] = serialized(String(cfg.Kp, 2));
    doc["Ki"] = serialized(String(cfg.Ki, 3));
    doc["Kd"] = serialized(String(cfg.Kd, 2));

    // ===== Клапан =====
    doc["valveTravel"] = cfg.valveTravelTime;
    doc["valveType"]   = cfg.valveType;
    doc["valveInv"]    = cfg.valveInverted;
    doc["minPulse"]    = cfg.minPulseTime;
    doc["maxPulse"]    = cfg.maxPulseTime;
    doc["minSwitch"]   = cfg.minSwitchInterval;

    // ===== Отопление =====
    doc["fallback"]   = serialized(String(cfg.fallbackTemp, 1));
    doc["summerHigh"] = serialized(String(cfg.summerTempHigh, 1));
    doc["summerLow"]  = serialized(String(cfg.summerTempLow, 1));

    // ===== Коррекция по комнате =====
    doc["roomSetpoint"]   = serialized(String(cfg.roomSetpoint, 1));
    doc["roomCorrectEn"]  = cfg.roomCorrectEn;
    doc["roomDeadband"]   = serialized(String(cfg.roomDeadband, 2));
    doc["roomCorrection"] = serialized(String(cfg.roomCorrection, 1));
    doc["roomMaxCorrect"] = serialized(String(cfg.roomMaxCorrect, 1));
    doc["roomSource"]     = cfg.roomSource;

    // ===== Защита обратки =====
    doc["returnProtectEn"] = cfg.returnProtectEn;
    doc["minReturnTemp"]   = serialized(String(cfg.minReturnTemp, 1));

    // ===== Источник улицы =====
    doc["outdoorSource"] = cfg.outdoorSource;

    // ===== Режимы =====
    doc["manual"]     = cfg.manual_mode;
    doc["seasonMode"] = cfg.seasonMode;

    // ===== Кривая =====
    JsonArray curve = doc.createNestedArray("curve");
    for (int i = 0; i < CURVE_POINTS; i++) {
        JsonObject p = curve.createNestedObject();
        p["outdoor"] = serialized(String(cfg.curve[i].outdoor, 1));
        p["supply"]  = serialized(String(cfg.curve[i].supply, 1));
    }

    char buf[2048];
    size_t n = serializeJson(doc, buf, sizeof(buf));
    mqtt.publish(topicConfig().c_str(), (const uint8_t*)buf, n, true);
}

// ==============================================================
//  API
// ==============================================================
void mqttBegin() {
    mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
    mqtt.setCallback(onMessage);
    mqtt.setBufferSize(2048);
    mqtt.setKeepAlive(30);
}

void mqttLoop() {
    // Если MQTT отключён — ничего не делаем
    if (!cfg.mqttEnabled) return;

    if (WiFi.status() != WL_CONNECTED) return;
    if (!mqtt.connected()) {
        reconnect();
        return;
    }
    mqtt.loop();

    if (millis() - lastPublish > T_MQTT_PUBLISH) {
        lastPublish = millis();
        mqttPublishStatus();
    }
}

bool mqttConnected() {
    return cfg.mqttEnabled && mqtt.connected();
}