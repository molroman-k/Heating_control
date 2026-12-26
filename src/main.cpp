#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "storage.h"
#include "mqtt_client.h"
#include "sensors/sensor_manager.h"
#include "ui/ui_main.h"
#include "ui/ui_sensors.h"
#include "input/input_handler.h"
#include "ui/ui_graph.h"
#include "ui/settings.h"
#include <WiFiManager.h>
#include <WiFi.h>
#include <time.h>
#include <LovyanGFX.hpp>
#include "ui/ui_fonts.h"
#include "ui/ui_sensor_roles.h"
#include "control/control.h"
#include "ui/ui_curve.h"
#include "ui/ui_text_input.h"
#include "history/history.h"
#include "ui/ui_graph_settings.h"
#include "ui/ui_wifi_choice.h"
//#include <utils.h>
#include <Preferences.h>
#include "net/room_sensor_server.h"


// ==============================================================
//  ДИСПЛЕЙ
// ==============================================================
class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel_instance;
    lgfx::Bus_SPI      _bus_instance;
public:
    LGFX() {
        auto cfg = _bus_instance.config();
                
        #ifdef VSPI_HOST
            cfg.spi_host = VSPI_HOST;
        #else
            cfg.spi_host = SPI2_HOST;
        #endif
        cfg.spi_mode = 0;
        cfg.freq_write = TFT_SPI_FREQ;
        cfg.pin_sclk = PIN_TFT_SCLK;
        cfg.pin_mosi = PIN_TFT_MOSI;
        cfg.pin_miso = -1;
        cfg.pin_dc   = PIN_TFT_DC;
        _bus_instance.config(cfg);
        _panel_instance.setBus(&_bus_instance);

        auto p = _panel_instance.config();
        p.pin_cs   = PIN_TFT_CS;
        p.pin_rst  = PIN_TFT_RST;
        p.panel_width  = TFT_WIDTH;
        p.panel_height = TFT_HEIGHT;
        p.offset_x = 0;
        p.offset_y = 0;
        p.invert   = true;
        _panel_instance.config(p);

        setPanel(&_panel_instance);
    }
};

static LGFX tft;
static LGFX_Sprite spr(&tft);

// ==============================================================
//  ЭКРАН ЗАГРУЗКИ
// ==============================================================
static void drawBootScreen(const char* line1, const char* line2 = nullptr,
                           uint16_t color = TFT_WHITE) {
    spr.fillSprite(TFT_BLACK);
    spr.setTextDatum(TL_DATUM);
    spr.setFont(FONT_MAIN);
    spr.setTextSize(SIZE_MAIN_100);
    spr.setTextColor(color, TFT_BLACK);
    spr.setCursor(20, 60);
    spr.print(line1);
    if (line2) {
        spr.setCursor(20, 100);
        spr.print(line2);
    }
    spr.pushSprite(0, 0);
}

    bool shouldSaveConfig = false;

    void saveConfigCallback() {
        Serial.println("[WiFi] Save config callback");
        shouldSaveConfig = true;
    }


// ==============================================================
//  SETUP
// ==============================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[BOOT] heating controller v3");



    // ===== Подсветка =====
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, HIGH);

    // ===== Дисплей =====
    tft.setAttribute(lgfx::attribute::utf8_switch, false);
    tft.init();
    tft.setRotation(1);

    spr.setColorDepth(8);
    if (!spr.createSprite(tft.width(), tft.height())) {
        Serial.println("ОШИБКА: не удалось создать спрайт!");
        delay(2000);
        ESP.restart();
    }
    spr.setFont(FONT_MAIN);
    spr.setTextWrap(false);

    drawBootScreen("Загрузка...", nullptr, TFT_CYAN);

    // ===== Настройки (ДО WiFi) =====
    storageBegin();
    storageLoad();
    inputBegin();



    // ===== Генерация уникального ID устройства =====
    if (strlen(cfg.deviceId) == 0) {
        uint64_t chipid = ESP.getEfuseMac();
        snprintf(cfg.deviceId, sizeof(cfg.deviceId),
                 "heating-%04X%08X",
                 (uint16_t)(chipid >> 32),
                 (uint32_t)chipid);
        storageSave();
        Serial.printf("[DEVICE] Сгенерирован ID: %s\n", cfg.deviceId);
    } else {
        Serial.printf("[DEVICE] ID: %s\n", cfg.deviceId);
    }

   

    
    // ===== Wi-Fi: запрос AP-режима =====
    if (cfg.requestConfigPortal) {
        spr.fillSprite(COL_BG);
        spr.setFont(FONT_TITLE);
        spr.setTextDatum(TL_DATUM);

        spr.setTextSize(SIZE_TITLE_80);
        spr.setTextColor(COL_ACTIVE, COL_BG);
        spr.setCursor(10, 15);
        spr.print("НАСТРОЙКА WI-FI");
        spr.setFont(FONT_HINT);
        spr.setTextSize(SIZE_HINT_60);
        spr.setTextColor(COL_TEXT, COL_BG);
        spr.setCursor(10, 55);
        spr.print("Подключитесь к сети:");
        spr.setFont(FONT_TITLE);
        spr.setTextSize(SIZE_TITLE_80);
        spr.setTextColor(COL_VALUE, COL_BG);
        spr.setCursor(10, 80);
        spr.print(AP_NAME);

        spr.setFont(FONT_HINT);
        spr.setTextSize(SIZE_HINT_60);
        spr.setTextColor(COL_TEXT, COL_BG);
        spr.setCursor(10, 115);
        spr.print("Пароль:");

        spr.setFont(FONT_TITLE);
        spr.setTextSize(SIZE_TITLE_80);
        spr.setTextColor(COL_VALUE, COL_BG);
        spr.setCursor(10, 140);
        spr.print(AP_PASS);

        spr.setFont(FONT_HINT);
        spr.setTextSize(SIZE_HINT_60);
        spr.setTextColor(COL_DIM, COL_BG);
        spr.setCursor(10, 180);
        spr.print("Откройте в браузере:");

        spr.setFont(FONT_TITLE);
        spr.setTextSize(SIZE_TITLE_75);
        spr.setTextColor(COL_VALUE, COL_BG);
        spr.setCursor(10, 205);
        spr.print("192.168.4.1");

        spr.pushSprite(0, 0);
        delay(5000);

        // Сброс флага и сохранение
        cfg.requestConfigPortal = false;
        storageSave();

        // Запуск AP
    WiFiManager wm;
    wm.setSaveConfigCallback(saveConfigCallback);
    wm.setConfigPortalTimeout(180);
    wm.startConfigPortal(AP_NAME, AP_PASS);

    Serial.println("[WiFi] Portal closed, saving...");
    delay(2000);    // ← дать NVS записаться
    ESP.restart();
    }

 // ===== Wi-Fi: обычное подключение =====
WiFiManager wifiManager;
wifiManager.setConnectTimeout(15);
wifiManager.setConfigPortalTimeout(180);

// ✅ Проверка через WiFiManager (не WiFi.SSID())
bool hasSaved = wifiManager.getWiFiIsSaved();
String savedSSID = hasSaved ? wifiManager.getWiFiSSID(true) : "";

Serial.printf("[WiFi] hasSaved=%d, savedSSID='%s'\n",
              hasSaved, savedSSID.c_str());

bool connected = false;
if (hasSaved) {
    drawBootScreen("Wi-Fi...", savedSSID.c_str(), TFT_CYAN);

    WiFi.mode(WIFI_STA);
    WiFi.begin();
    WiFi.setAutoReconnect(true);  // ← ESP32 сам будет пытаться подключиться в фоне

    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
        delay(200);
    }
    connected = (WiFi.status() == WL_CONNECTED);
}

    if (connected) {
        // ===== Подключились =====
        String ip = WiFi.localIP().toString();
        drawBootScreen("Wi-Fi OK", ip.c_str(), TFT_GREEN);
        Serial.printf("[WiFi] IP: %s\n", ip.c_str());
        rt.offlineMode = false;
        delay(800);
    } else {
        // ===== Экран выбора =====
        Serial.printf("[WiFi] Нет подключения (hasSaved=%d)\n", hasSaved);
        drawWifiChoiceScreen(spr,
                             hasSaved ? savedSSID.c_str() : nullptr,
                             hasSaved);

        WifiChoice choice = inputWaitWifiChoice(hasSaved, 30000); // 30 секунд таймаут

        if (choice == WIFI_CHOICE_PORTAL) {
            drawBootScreen("AP:" AP_NAME " PW:" AP_PASS, "IP: 192.168.4.1", TFT_YELLOW);
            wifiManager.setSaveConfigCallback(saveConfigCallback);
            wifiManager.startConfigPortal(AP_NAME, AP_PASS);

            Serial.println("[WiFi] Portal closed, saving...");
            delay(2000);
            ESP.restart();
        }

        // Offline
        rt.offlineMode = true;
        drawBootScreen("Offline", "Работаем автономно", TFT_ORANGE);
        delay(800);
    }

    if (WiFi.status() == WL_CONNECTED) {
        configTime(GMT_OFFSET, DST_OFFSET, NTP_SERVER);
        drawBootScreen("NTP...", nullptr, TFT_CYAN);
        Serial.print("[NTP] Синхронизация");

        struct tm timeinfo;
        int attempts = 0;
        while (!getLocalTime(&timeinfo, 1000) && attempts < 10) {
            Serial.print(".");
            attempts++;
        }

        if (attempts < 10) {
            Serial.printf("\n[NTP] OK: %02d:%02d:%02d\n",
                          timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
            rt.timeIsSet = true;
            drawBootScreen("NTP OK", nullptr, TFT_GREEN);
            delay(800);
        } else {
            Serial.println("\n[NTP] FAIL");
            drawBootScreen("NTP ошибка", nullptr, TFT_ORANGE);
            delay(1500);
        }
    }

    // ===== Датчики =====
    sensors.begin();
    historyBegin();

    // ===== Клапан / насос =====
    controlBegin();

    // ===== MQTT =====
    mqttBegin();
    roomSensorBegin();

     // ===== Запуск задачи MQTT (FreeRTOS) =====
    xTaskCreatePinnedToCore(
        mqttTask,      // Функция задачи
        "MQTT",        // Имя
        12288,          // Размер стека (12 КБ)
        NULL,          // Параметры
        1,             // Приоритет (низкий)
        NULL,          // Хэндл
        1              // Ядро 1 (не мешает основному на Ядре 0)
    );




    // ===== Проверка API (если есть ключ и Wi-Fi) =====
    if (strlen(cfg.apiKey) > 0 && WiFi.status() == WL_CONNECTED) {
        drawBootScreen("Проверка API...", nullptr, TFT_CYAN);
        if (weatherCheck()) {
            String t = String(rt.temp_out, 1) + " ℃";
            drawBootScreen("API OK", t.c_str(), TFT_GREEN);
            delay(1500);
        } else {
            drawBootScreen("API ошибка", "Без погоды", TFT_RED);
            delay(2000);
        }
    }

    // ===== Готово =====
    if (WiFi.status() == WL_CONNECTED) {
        drawBootScreen("Готово", WiFi.localIP().toString().c_str(), TFT_GREEN);
    } else {
        drawBootScreen("Готово", "Без Wi-Fi", TFT_ORANGE);
    }
    delay(1000);
}

// ==============================================================
//  LOOP
// ==============================================================
static unsigned long lastDisplay = 0;
static bool showSensors = false;      // временный переключатель
static unsigned long lastSwitch = 0;  // автопереключение для теста

void loop() {
    // ===== Проверка Wi-Fi =====
    static unsigned long lastWifiCheck = 0;
    static bool wifiWasConnected = true;

if (millis() - lastWifiCheck > 10000) {
    lastWifiCheck = millis();
    Serial.printf("[WiFi] status=%d, RSSI=%d\n", WiFi.status(), WiFi.RSSI());

    if (WiFi.status() != WL_CONNECTED) {
        if (wifiWasConnected) {
            Serial.println("[WiFi] Связь потеряна");
            wifiWasConnected = false;
        }
        // 🔴 БОЛЬШЕ НЕ ВЫЗЫВАЕМ WiFi.begin() — ESP32 переподключится сам
    } else {
        if (!wifiWasConnected) {
            Serial.printf("[WiFi] Восстановлено: %s\n",
                          WiFi.localIP().toString().c_str());
            wifiWasConnected = true;
            rt.timeIsSet = false;   // пересинхронизация NTP
            rt.offlineMode = false; // сброс offline-статуса
        }
    }
}

    // ===== Периодическое обновление погоды =====
    /*static unsigned long lastWeatherUpdate = 0;
    if (WiFi.status() == WL_CONNECTED &&
        (millis() - lastWeatherUpdate > T_WEATHER_READ || lastWeatherUpdate == 0)) {
        lastWeatherUpdate = millis();
        float t = getWeather();

        if (t > -50 && t < 60) {
            rt.temp_out = t;
            rt.weatherValid = true;
            rt.lastWeatherSuccess = millis();   // ← запомнить успех
            Serial.printf("[WEATHER] Обновлено: %.1f C\n", t);
        } else {
            Serial.println("[WEATHER] Ошибка — данные не получены");
            // НЕ сбрасываем weatherValid сразу — вдруг следующий запрос сработает
        }
    }
*/
    // ===== Watchdog: если данные устарели — сбросить флаг =====
    if (rt.weatherValid &&
        (millis() - rt.lastWeatherSuccess > 2 * T_WEATHER_READ)) {
        Serial.println("[WEATHER] Данные устарели — переход на локальный");
        rt.weatherValid = false;
    }


    //mqttLoop();
    sensors.loop();
    roomSensorLoop();
    historyLoop(); 
    inputLoop();
    controlLoop();

// ===== Отладка состояния (раз в 5 секунд) =====
    static unsigned long lastDebugPrint = 0;
    if (millis() - lastDebugPrint > 5000) {
        lastDebugPrint = millis();
        
        // Режим
        const char* mode = cfg.manual_mode ? "РУЧН" : 
                           (rt.summerState ? "ЛЕТО" : "АВТО");
        
        // Положение клапана (для термопривода — проценты, для 3-точ — время)
        float valvePos;
        if (cfg.valveType == VALVE_THERMAL) {
            valvePos = rt.valve_power_percent;
        } else {
            valvePos = (float)rt.current_pulse_ms / cfg.valveTravelTime * 100.0f;
        }
        
        // Насос
        const char* pump = rt.pumpOn ? "ВКЛ" : "ВЫКЛ";
        
        // Защита
        const char* prot = rt.returnProtectActive ? "ЗАЩИТА" : "OK";
        
        Serial.printf("[STATE] Режим=%s, Клапан=%.1f%%, Насос=%s, Защита=%s, Tподачи=%.1f, Tуставки=%.1f\n",
                      mode, valvePos, pump, prot, rt.temp_in, rt.target_supply);
    }




    processDelayedSave();


        // Раз в минуту проверяем NTP
    static unsigned long lastNtpCheck = 0;
    if (!rt.timeIsSet && millis() - lastNtpCheck > 60000) {
        lastNtpCheck = millis();
        struct tm timeinfo;
        if (getLocalTime(&timeinfo, 0)) {
            Serial.println("[NTP] время установлено");
            rt.timeIsSet = true;
        }
    }

    // Отрисовка
    static unsigned long lastDisplay = 0;
    unsigned long now = millis();
    if (now - lastDisplay > 200) {
        lastDisplay = now;

        switch (currentScreen()) {
            case SCREEN_MAIN:     drawMainScreen(spr);     break;
            case SCREEN_SENSORS:  drawSensorsScreen(spr);  break;
            case SCREEN_GRAPH:    drawGraphScreen(spr);    break;
            case SCREEN_SETTINGS: drawSettingsScreen(spr); break;
            case SCREEN_SENSOR_ROLES: drawSensorRolesScreen(spr);  break;
            case SCREEN_CURVE_POINTS: drawCurvePointsScreen(spr); break;
            case SCREEN_TEXT_INPUT: drawTextInputScreen(spr); break;
            case SCREEN_GRAPH_SETTINGS: drawGraphSettingsScreen(spr); break;
        }
        spr.pushSprite(0, 0);
    }
}