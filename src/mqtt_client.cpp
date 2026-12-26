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
static void mqttPublishParams();   
static void reconnect();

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
// Каскадный регулятор (мастер-ПИД)
    {"roomKp",      &cfg.roomKp, PT_FLOAT, 0, 100},
    {"roomKi",      &cfg.roomKi, PT_FLOAT, 0, 10},
    {"roomKd",      &cfg.roomKd, PT_FLOAT, 0, 100},
    {"roomMaxCorr", &cfg.roomMaxCorr, PT_FLOAT, 0, 20},    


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
// ==============================================================
//  ЗАДАЧА MQTT (FreeRTOS)
// ==============================================================
void mqttTask(void * parameter) {
    Serial.println("[MQTT] Задача запущена");
    
    for (;;) {
        // Если MQTT выключен — спим
        if (!cfg.mqttEnabled) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        
        // Если Wi-Fi нет — спим
        if (WiFi.status() != WL_CONNECTED) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        
        // Если MQTT не подключён — пытаемся подключиться
        if (!mqtt.connected()) {
            reconnect();
            vTaskDelay(pdMS_TO_TICKS(500)); // пауза после попытки
            continue;
        }
        
        // Если подключён — обрабатываем входящие и публикуем
        mqtt.loop();
        
        if (millis() - lastPublish > T_MQTT_PUBLISH) {
            lastPublish = millis();
            mqttPublishStatus();
        }
        
        // Небольшая пауза, чтобы не грузить CPU
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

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

   // ===== Перезагрузка контроллера =====
    if (paramName == "reboot") {
        if (value == "true" || value == "1" || value == "on") {
            Serial.println("[MQTT] Команда перезагрузки получена!");
            mqtt.publish(topicStatus().c_str(), "{\"msg\":\"Rebooting...\"}", false); // отправить последнее сообщение
            delay(500); // дать MQTT отправить сообщение
            ESP.restart();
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

     // ===== 1.5. Обработка точек пользовательского графика =====
    if (paramName == "curve") {
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, value);
        if (!err) {
            JsonArray pts = doc["points"];
            if (pts.size() == CURVE_POINTS) {
                for (int i = 0; i < CURVE_POINTS; i++) {
                    cfg.curve[i].outdoor = pts[i]["outdoor"].as<float>();
                    cfg.curve[i].supply  = pts[i]["supply"].as<float>();
                }
                // Автоматически переключаем на пользовательский график
                cfg.curveType = CURVE_CUSTOM;
                Serial.println("[MQTT] Точки графика обновлены, тип = CUSTOM");
                markSettingsDirty();
                mqttPublishConfig();
                mqttPublishParams();
            } else {
                Serial.printf("[MQTT] curve: неверное количество точек (%d, нужно %d)\n", pts.size(), CURVE_POINTS);
            }
        } else {
            Serial.printf("[MQTT] curve: ошибка JSON (%s)\n", err.c_str());
        }
        return;  // выходим, чтобы не искать в таблице
    }


    if (found) {
        // Специальные действия после изменения
        if (paramName == "Kp" || paramName == "Ki" || paramName == "Kd" || 
            paramName == "roomKp" || paramName == "roomKi" || paramName == "roomKd" || 
            paramName == "roomMaxCorr") {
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
            int decimals = 2; // по умолчанию (температуры)
            
            // 🔴 Коэффициенты ПИД (основные и мастер) — 5 знаков
            if (params[i].ptr == (void*)&cfg.Kp ||
                params[i].ptr == (void*)&cfg.Ki ||
                params[i].ptr == (void*)&cfg.Kd ||
                params[i].ptr == (void*)&cfg.roomKp ||
                params[i].ptr == (void*)&cfg.roomKi ||
                params[i].ptr == (void*)&cfg.roomKd) {
                decimals = 5;
            }
            // 🔴 Максимальная коррекция — 1 знак (обычно 3.0)
            else if (params[i].ptr == (void*)&cfg.roomMaxCorr) {
                decimals = 1;
            }
            // 🔴 Мёртвая зона — 2 знака (обычно 0.1)
            else if (params[i].ptr == (void*)&cfg.roomDeadband) {
                decimals = 2;
            }
            // 🔴 Температуры (fallbackTemp, summerHigh и т.д.) — 1 знак
            else {
                decimals = 1;
            }

            valueStr = String(*(float*)params[i].ptr, decimals);
        } else if (params[i].type == PT_INT) {
            valueStr = String(*(int*)params[i].ptr);
        } else if (params[i].type == PT_BOOL) {
            valueStr = (*(bool*)params[i].ptr) ? "true" : "false";
        }

        mqtt.publish(topic.c_str(), valueStr.c_str(), true); // retained = true
    }
     // ===== Публикация точек пользовательского графика =====
    // Формируем JSON вида: {"points":[{"outdoor":-35,"supply":75},...]}
    String curveJson = "{\"points\":[";
    for (int i = 0; i < CURVE_POINTS; i++) {
        if (i > 0) curveJson += ",";
        curveJson += "{\"outdoor\":" + String(cfg.curve[i].outdoor, 1) + ",";
        curveJson += "\"supply\":" + String(cfg.curve[i].supply, 1) + "}";
    }
    curveJson += "]}";
    
    // Публикуем в отдельный топик config/curve (retained = true)
    mqtt.publish((topicConfig() + "/curve").c_str(), curveJson.c_str(), true);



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

    const float LAT = 52.573665;
    const float LON = 85.312410;

    HTTPClient http;
    String url = "https://api.weather.yandex.ru/v2/informers?lat=" + String(LAT, 6) + "&lon=" + String(LON, 6);

    http.begin(url);
    http.setTimeout(3000);
    http.addHeader("X-Yandex-Weather-Key", cfg.apiKey);
    http.addHeader("User-Agent", "ESP32-Heating-Controller");
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        DynamicJsonDocument doc(2048);
        DeserializationError err = deserializeJson(doc, payload);
        http.end();

        if (err) return false;

        if (doc.containsKey("fact") && doc["fact"].containsKey("temp")) {
            float t = doc["fact"]["temp"].as<float>();
            if (t > -50 && t < 60) {
                Serial.printf("[WEATHER] OK (Yandex): %.1f C\n", t);
                rt.temp_out = t;
                rt.weatherValid = true;
                rt.lastWeatherSuccess = millis();
                return true;
            }
        }
    } else {
        Serial.printf("[WEATHER] Yandex HTTP code: %d\n", httpCode);
    }

    http.end();
    rt.weatherValid = false;
    return false;
}

// ==============================================================
//  ЗАПРОС ПОГОДЫ (периодический)
// ==============================================================
// ==============================================================
//  ЗАПРОС ПОГОДЫ ЯНДЕКС (REST API v2, захардкожено)
// ==============================================================
float getWeather() {
    if (WiFi.status() != WL_CONNECTED) return -999.0f;
    if (strlen(cfg.apiKey) == 0)       return -999.0f;

    // Координаты дома (Бийск)
    const float LAT = 52.573665;
    const float LON = 85.312410;

    HTTPClient http;
    String url = "https://api.weather.yandex.ru/v2/informers?lat=" + String(LAT, 6) + "&lon=" + String(LON, 6);

    http.begin(url);
    http.setTimeout(3000); // 3 секунды
    
    // Яндекс требует ключ в заголовке
    http.addHeader("X-Yandex-Weather-Key", cfg.apiKey);

    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        DynamicJsonDocument doc(2048);
        DeserializationError err = deserializeJson(doc, payload);
        http.end();

        if (err) {
            Serial.printf("[WEATHER] JSON error: %s\n", err.c_str());
            return -999.0f;
        }

        // У Яндекса температура в doc["fact"]["temp"]
        if (doc.containsKey("fact") && doc["fact"].containsKey("temp")) {
            float t = doc["fact"]["temp"].as<float>();
            if (t > -50 && t < 60) return t;
        }
    } else {
        Serial.printf("[WEATHER] HTTP error: %d\n", httpCode);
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

    StaticJsonDocument<1280> doc;

    // ===== Температуры =====
    doc["temp_out"]        = serialized(String(rt.temp_out, 1));
    doc["temp_out_local"]  = serialized(String(rt.temp_out_local, 1));
    doc["temp_supply"]     = serialized(String(rt.temp_in, 1));
    doc["temp_return"]     = serialized(String(rt.temp_return, 1));
    doc["temp_boiler"]     = serialized(String(rt.temp_boiler, 1));
    doc["temp_dhw"]        = serialized(String(rt.temp_dhw, 1));
    doc["temp_room"]       = serialized(String(rt.temp_room, 1));
    doc["temp_room_local"]  = serialized(String(rt.temp_room_local, 1));
    doc["temp_room_remote"] = serialized(String(rt.temp_room_remote, 1));
    doc["room_hum"]  = serialized(String(rt.room_hum_remote, 1));
    doc["room_batt"] = serialized(String(rt.room_battery_remote, 0));
    // ===== Управление =====
    doc["target"]          = serialized(String(rt.target_supply, 1));
    doc["room_correction"] = serialized(String(rt.roomCorrectionApplied, 1));
        float valvePercent = (cfg.valveType == VALVE_THERMAL)
        ? rt.valve_power_percent
        : map(rt.current_pulse_ms, 0, cfg.valveTravelTime, 0, 100);
    doc["valve"] = serialized(String(valvePercent, 1)); // 1 знак после запятой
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
        o["raw"] = serialized(String(s.rawValue, 1)); // ← СЫРОЕ ЗНАЧЕНИЕ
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