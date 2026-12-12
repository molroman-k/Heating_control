#include "ui/settings.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "storage.h"
#include "ui/screen.h"
#include "ui/ui_sensor_roles.h"
#include "ui/ui_curve.h"
#include "control/curve.h"
#include "ui/ui_text_input.h"
#include <cstring>
#include "sensors/sensor_manager.h"
#include <WiFi.h>
#include <WiFiManager.h>

// ==============================================================
//  INFO-GETTER'Ы
// ==============================================================
static const char* infoIP() {
    static String s;
    s = WiFi.localIP().toString();
    return s.c_str();
}
static const char* infoVersion()  { return "v3.0-dev"; }
static const char* infoDeviceId() { return cfg.deviceId; }
static const char* infoEmpty()    { return "—"; }

// ==============================================================
//  ТАБЛИЦЫ ENUM
// ==============================================================

static const char* seasonNames[] = {"Авто", "Лето", "Зима"};
static const char* valveTypeNames[] = {"Термоэлектрический", "Поворотный"};
static const char* curveTypeNames[] = {
    "Экстремальный", "Стандарт", "Экономичный", "Мягкий", "Пользователь"
};

static const char* outdoorSrcNames[] = {
    "Провод. датчик",
    "API интернет"
};
static const char* roomSrcNames[] = {
    "Провод. датчик",
    "WiFi датчик"
};


// ==============================================================
//  ОПИСАНИЕ МЕНЮ
// ==============================================================

// ---- Группа: Режим работы ----
static const MenuItem menuMode[] = {
    {"Ручной режим", MENU_ACTION, &cfg.manual_mode, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Сезон", MENU_ENUM, &cfg.seasonMode, 0, 0, 1, seasonNames, 3, nullptr, nullptr, 0},
    {"< Назад",      MENU_BACK,   nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};

static const MenuItem menuHeating[] = {
    {"График отопл.",       MENU_ENUM,  &cfg.curveType,       0, 0, 1, curveTypeNames, 5, nullptr, nullptr, 0},
    {"Точки графика", MENU_CUSTOM, nullptr,             0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Порог лета",   MENU_FLOAT, &cfg.summerTempHigh,  5, 35, 0.1f, nullptr, 0, nullptr, nullptr, 0},
    {"Порог зимы",   MENU_FLOAT, &cfg.summerTempLow,   5, 35, 0.1f, nullptr, 0, nullptr, nullptr, 0},
    {"Коррекция комнаты",MENU_ACTION,&cfg.roomCorrectEn, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Уставка комнаты",  MENU_FLOAT, &cfg.roomSetpoint,  15, 30, 0.1f, nullptr, 0, nullptr, nullptr, 0},
    {"Зона нечувств.",   MENU_FLOAT, &cfg.roomDeadband,  0.1f, 2.0f, 0.1f, nullptr, 0, nullptr, nullptr, 0},
    {"Коэф. коррекции",  MENU_FLOAT, &cfg.roomCorrection, 0, 20, 0.1f, nullptr, 0, nullptr, nullptr, 0},
    {"Макс. коррекция",  MENU_FLOAT, &cfg.roomMaxCorrect, 0, 30, 0.5f, nullptr, 0, nullptr, nullptr, 0},
    {"Защита обратки", MENU_ACTION, &cfg.returnProtectEn, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Мин. обратка",   MENU_FLOAT,  &cfg.minReturnTemp, 20, 70, 0.5f, nullptr, 0, nullptr, nullptr, 0},
    {"Авар. подача", MENU_FLOAT, &cfg.fallbackTemp,   20, 90, 0.5f, nullptr, 0, nullptr, nullptr, 0},
    {"< Назад",      MENU_BACK,  nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};

// ---- Группа: PID и клапан ----
static const MenuItem menuPID[] = {
    {"Kp",             MENU_FLOAT, &cfg.Kp,               0, 100,   0.1f,  nullptr, 0, nullptr, nullptr, 0},
    {"Ki",             MENU_FLOAT, &cfg.Ki,               0,  10,   0.001f, nullptr, 0, nullptr, nullptr, 0},
    {"Kd",             MENU_FLOAT, &cfg.Kd,               0, 100,   0.01f,  nullptr, 0, nullptr, nullptr, 0},    
    {"< Назад",        MENU_BACK,  nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};

static const MenuItem menuValve[] = {
    {"Тип клапана",    MENU_ENUM,  &cfg.valveType,       0, 0, 1, valveTypeNames, 2, nullptr, nullptr, 0},
    {"Инверсия",       MENU_ACTION,&cfg.valveInverted,   0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
     {"Время цикла, с", MENU_INT,   &cfg.valveTravelTime, VALVE_TRAVEL_MIN, VALVE_TRAVEL_MAX, VALVE_TRAVEL_STEP, nullptr, 0, nullptr, nullptr, 0},
    {"Мин. импульс",   MENU_INT,   &cfg.minPulseTime,     MIN_PULSE_MIN, MIN_PULSE_MAX, MIN_PULSE_STEP, nullptr, 0, nullptr, nullptr, 0},
    {"Макс. импульс",  MENU_INT,   &cfg.maxPulseTime,     MAX_PULSE_MIN, MAX_PULSE_MAX, MAX_PULSE_STEP, nullptr, 0, nullptr, nullptr, 0},
    {"Мин. интервал (3-точ), с", MENU_INT, &cfg.minSwitchInterval, MIN_SWITCH_INT_MIN, MIN_SWITCH_INT_MAX, MIN_SWITCH_INT_STEP, nullptr, 0, nullptr, nullptr, 0},
    // 🔴 НОВЫЕ ПУНКТЫ
    {"Прогрев воска, с",   MENU_INT, &cfg.tVTStartDelay, START_DELAY_MIN, START_DELAY_MAX, START_DELAY_STEP, nullptr, 0, nullptr, nullptr, 0},
    {"Остывание воска, с", MENU_INT, &cfg.tVTClose,      TCLOSE_MIN,      TCLOSE_MAX,      TCLOSE_STEP,      nullptr, 0, nullptr, nullptr, 0},
    {"< Назад",        MENU_BACK,  nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};


// ---- Группа: Датчики ----
static const MenuItem menuSensors[] = {
    {"Роли датчиков",  MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Темп. улицы",   MENU_ENUM,  &cfg.outdoorSource, 0, 0, 1, outdoorSrcNames, 2, nullptr, nullptr, 0},
    {"Город",          MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"API-ключ",       MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"Темп. комнаты", MENU_ENUM,  &cfg.roomSource,    0, 0, 1, roomSrcNames,    2, nullptr, nullptr, 0},
       {"< Назад",        MENU_BACK,   nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};

// ---- Группа: MQTT ----
static const MenuItem menuNetwork[] = {
    {"MQTT",          MENU_ACTION, &cfg.mqttEnabled, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"ID", MENU_INFO,   nullptr, 0, 0, 0, nullptr, 0, infoDeviceId, nullptr, 0},
    {"MQTT брокер",   MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"MQTT порт",     MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"MQTT логин",    MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"MQTT пароль",   MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"< Назад",       MENU_BACK,   nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
};

// ---- Группа: Устройство ----
static const MenuItem menuDevice[] = {
    {"IP-адрес", MENU_INFO, nullptr, 0, 0, 0, nullptr, 0, infoIP,      nullptr, 0},
    {"Версия",   MENU_INFO, nullptr, 0, 0, 0, nullptr, 0, infoVersion, nullptr, 0},
    {"Сбросить и настроить Wi-Fi",  MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr,     nullptr, 0},
    {"Перезагрузить", MENU_CUSTOM, nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0},
    {"< Назад",  MENU_BACK, nullptr, 0, 0, 0, nullptr, 0, nullptr,     nullptr, 0},
};

// ---- Корень ----
static const MenuItem menuRoot[] = {
    {"Режим работы", MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuMode,    3},
    {"Отопление",    MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuHeating, 13},
    {"PID", MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuPID,     4},
    {"Клапан", MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuValve, 9},
    {"Датчики",      MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuSensors, 6},
    {"MQTT",  MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuNetwork, 7},
    {"Устройство",   MENU_GROUP, nullptr, 0, 0, 0, nullptr, 0, nullptr, menuDevice,  5},
    {"< Выход",      MENU_BACK,  nullptr, 0, 0, 0, nullptr, 0, nullptr, nullptr,     0},
};

// ==============================================================
//  ЭКЗЕМПЛЯР МЕНЮ
// ==============================================================
static Menu g_menu;
static bool g_menuInitialized = false;

Menu& settingsMenu() { return g_menu; }

// ==============================================================
//  CALLBACK'И ДЛЯ TEXT INPUT
// ==============================================================
static void onCitySaved(const String& value) {
    strncpy(cfg.city, value.c_str(), sizeof(cfg.city) - 1);
    cfg.city[sizeof(cfg.city) - 1] = '\0';
    markSettingsDirty();
    Serial.printf("[CITY] saved: %s\n", cfg.city);
}

static void onApiKeySaved(const String& value) {
    strncpy(cfg.apiKey, value.c_str(), sizeof(cfg.apiKey) - 1);
    cfg.apiKey[sizeof(cfg.apiKey) - 1] = '\0';
    markSettingsDirty();
    Serial.printf("[API] saved: %s\n", cfg.apiKey);
}

static void onMqttHostSaved(const String& value) {
    if (value.length() == 0) return;
    strncpy(cfg.mqttHost, value.c_str(), sizeof(cfg.mqttHost) - 1);
    cfg.mqttHost[sizeof(cfg.mqttHost) - 1] = '\0';
    markSettingsDirty();
    Serial.printf("[MQTT] host = %s\n", cfg.mqttHost);
}

static void onMqttPortSaved(const String& value) {
    int p = value.toInt();
    if (p > 0 && p < 65536) {
        cfg.mqttPort = p;
        markSettingsDirty();
        Serial.printf("[MQTT] port = %d\n", cfg.mqttPort);
    }
}

static void onMqttUserSaved(const String& value) {
    strncpy(cfg.mqttUser, value.c_str(), sizeof(cfg.mqttUser) - 1);
    cfg.mqttUser[sizeof(cfg.mqttUser) - 1] = '\0';
    markSettingsDirty();
}

static void onMqttPassSaved(const String& value) {
    strncpy(cfg.mqttPass, value.c_str(), sizeof(cfg.mqttPass) - 1);
    cfg.mqttPass[sizeof(cfg.mqttPass) - 1] = '\0';
    markSettingsDirty();
}


// ==============================================================
//  ОТРИСОВКА
// ==============================================================
void drawSettingsScreen(LGFX_Sprite& spr) {
    if (!g_menuInitialized) {
        g_menu.begin(menuRoot, sizeof(menuRoot) / sizeof(MenuItem));
        g_menuInitialized = true;
    }

    spr.fillSprite(COL_BG);                       // ← было TFT_BLACK
    int w = spr.width();
    int h = spr.height();

    const MenuItem* items = g_menu.currentMenu();
    int count = g_menu.currentCount();
    int sel   = g_menu.selectedIndex();
    bool editing = g_menu.isEditing();

    // ===== Шапка =====
    spr.fillRect(0, 0, w, 22, COL_PANEL);

    // Левая часть — НАСТРОЙКИ / имя группы
    spr.setTextDatum(TL_DATUM);            // ← TL, не ML
    spr.setTextSize(0.65);
    spr.setTextColor(COL_VALUE, COL_PANEL);
    spr.setCursor(6, 4);
    if (g_menu.depth() == 0) {
        spr.print("НАСТРОЙКИ");
    } else {
        spr.print("< ");
        const char* grp = g_menu.currentGroupName();
        spr.print(grp ? grp : "Меню");
    }

    // Правая часть — счётчик (тоже TL-семантика через TR)
    spr.setTextDatum(TR_DATUM);
    spr.setTextSize(0.65);                 // ← одинаковый размер
    spr.setTextColor(COL_DIM, COL_PANEL);
    spr.setCursor(w - 40, 4);               // ← одинаковый y
    spr.print(String(sel + 1) + "/" + String(count));

    // Сброс datum для дальнейшей отрисовки
    spr.setTextDatum(TL_DATUM);

    // ===== Прокрутка =====
    const int visibleItems = 6;
    const int rowH = 30;
    int startItem = 0;
    if (sel >= visibleItems) {
        startItem = sel - visibleItems + 1;
    }

    int y = 32;
    spr.setTextSize(0.8);

    for (int i = startItem; i < startItem + visibleItems && i < count; i++) {
        const MenuItem* it = &items[i];
        bool active = (i == sel);

        // Label
        spr.setTextDatum(ML_DATUM);
        if (active && editing) {
            spr.setTextColor(COL_EDIT, COL_BG);     // ← было TFT_ORANGE
        } else if (active) {
            spr.setTextColor(COL_ACTIVE, COL_BG);   // ← было TFT_YELLOW
        } else {
            spr.setTextColor(COL_TEXT, COL_BG);     // ← было TFT_WHITE
        }
        spr.setCursor(6, y + rowH / 2);
        spr.print(it->label);

        // ===== Value =====
        String value = "";

if (it->type == MENU_FLOAT && it->valuePtr) {
            float v = *(float*)it->valuePtr;
            int decimals = 1;   // по умолчанию 1 знак
            
            // Определяем точность по шагу изменения
            if (it->step >= 1.0f)       decimals = 0;
            else if (it->step >= 0.1f)  decimals = 1;
            else if (it->step >= 0.01f) decimals = 2;
            else if (it->step >= 0.001f)decimals = 3;
            
            value = String(v, decimals);
        } else if (it->type == MENU_INT && it->valuePtr) {
            int val = *(int*)it->valuePtr;
            if (it->valuePtr == (void*)&cfg.valveTravelTime) {
                value = String(val / 1000) + " с";
            } else if (it->valuePtr == (void*)&cfg.minPulseTime) {
                value = String(val / 1000.0, 1) + " с";
            } else if (it->valuePtr == (void*)&cfg.maxPulseTime) {
                value = (val == 0) ? "авто" : (String(val / 1000) + " с");
            } else if (it->valuePtr == (void*)&cfg.tVTStartDelay) {
                value = String(val / 1000) + " с";
            } else if (it->valuePtr == (void*)&cfg.tVTClose) {
                value = String(val / 1000) + " с";
            } else {
                value = String(val);
            }
        } else if (it->type == MENU_ENUM && it->valuePtr) {
            int idx = *(int*)it->valuePtr;
            if (idx >= 0 && idx < it->enumCount && it->enumNames) {
                value = it->enumNames[idx];
            }
        } else if (it->type == MENU_ACTION && it->valuePtr) {
            bool v = *(bool*)it->valuePtr;
            if (it->valuePtr == (void*)&cfg.valveInverted) {
                value = v ? "НО" : "НЗ";
            } else {
                value = v ? "ВКЛ" : "ВЫКЛ";
            }
        } else if (it->type == MENU_GROUP) {
            value = "▶";
        } else if (it->type == MENU_INFO && it->infoGetter) {
            value = it->infoGetter();
        }

        // ===== Отрисовка значения =====
        if (value.length() > 0) {
            if (active && editing) {
                spr.setTextColor(COL_EDIT, COL_BG);       // ← было TFT_ORANGE
            } else if (active) {
                spr.setTextColor(COL_VALUE, COL_BG);      // ← было TFT_CYAN
            } else {
                spr.setTextColor(COL_DIM, COL_BG);        // ← было TFT_DARKGREY
            }

            spr.setTextDatum(MR_DATUM);
            int textW = spr.textWidth(value);
            spr.setCursor(w - 6 - textW, y + rowH / 2);
            spr.print(value);
        }

        y += rowH;
    }

    // ===== Подсказка =====
// ===== Специальная подсказка для "Сбросить и настроить Wi-Fi" =====
const MenuItem* curItem = &items[sel];
if (curItem->type == MENU_CUSTOM &&
    strcmp(curItem->label, "Сбросить и настроить Wi-Fi") == 0) {
    spr.setTextSize(0.6);
    spr.setTextColor(COL_ACTIVE, COL_BG);
    spr.setCursor(6, h - 75);
    spr.print("Для настройки подключись к: ");
    spr.setCursor(6, h - 55);
    spr.print(AP_NAME);
    spr.setCursor(6, h - 35);
    spr.print("Пароль: " AP_PASS);
}
    
// Внизу — полная подсказка
spr.setTextDatum(TL_DATUM);
spr.setTextSize(0.55);
spr.setTextColor(COL_DIM, COL_BG);
spr.setCursor(6, h - 20);
if (editing) {
    spr.print("Крути: изменить | Нажми: выход");
} else {
    spr.print("Крути: выбор | Нажми: вход | Двойное: назад");
}
}

// ==============================================================
//  ОБРАБОТКА ВВОДА
// ==============================================================
void settingsOnRotate(int delta) {
    g_menu.rotate(delta);

    if (g_menu.consumedDirty()) {
        markSettingsDirty();
    }
}

void settingsOnShort() {
    const MenuItem* items = g_menu.currentMenu();
    int sel = g_menu.selectedIndex();
    const MenuItem* item = &items[sel];

    if (item->type == MENU_CUSTOM) {
                if (strcmp(item->label, "MQTT брокер") == 0) {
            textInputBegin("MQTT БРОКЕР", "(хост)",
                        " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-",
                        63, String(cfg.mqttHost),
                        "Пример: broker.emqx.io",
                        onMqttHostSaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        if (strcmp(item->label, "MQTT порт") == 0) {
            textInputBegin("MQTT ПОРТ", "(число)",
                        "0123456789",
                        5, String(cfg.mqttPort),
                        "Обычно 1883 или 8883",
                        onMqttPortSaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        if (strcmp(item->label, "MQTT логин") == 0) {
            textInputBegin("MQTT ЛОГИН", "",
                        " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",
                        31, String(cfg.mqttUser),
                        "Пусто = без логина",
                        onMqttUserSaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        if (strcmp(item->label, "MQTT пароль") == 0) {
            textInputBegin("MQTT ПАРОЛЬ", "",
                        " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-!@#$%",
                        63, String(cfg.mqttPass),
                        "Пусто = без пароля",
                        onMqttPassSaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        
        if (strcmp(item->label, "Перезагрузить") == 0) {
        ESP.restart();
        }
        
        if (strcmp(item->label, "Роли датчиков") == 0) {
            sensorRolesReset();
            g_pendingScreen = SCREEN_SENSOR_ROLES;
            return;
        }
        if (strcmp(item->label, "Точки графика") == 0) {
            curvePointsReset();
            g_pendingScreen = SCREEN_CURVE_POINTS;
            return;
        }
        if (strcmp(item->label, "Город") == 0) {
            textInputBegin("ГОРОД", "(латиница)",
                           " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ -,.",
                           32,
                           String(cfg.city),
                           "Пример: Biysk, Moscow",
                           onCitySaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        if (strcmp(item->label, "API-ключ") == 0) {
            textInputBegin("API-КЛЮЧ", "(hex)",
                           "0123456789abcdef",
                           32,
                           String(cfg.apiKey),
                           "32 hex-символа",
                           onApiKeySaved);
            g_pendingScreen = SCREEN_TEXT_INPUT;
            return;
        }
        if (strcmp(item->label, "Сбросить и настроить Wi-Fi") == 0) {
            // Ставим флаг и перезагружаемся.
            // Инструкция будет показана при загрузке (в setup()).
            cfg.requestConfigPortal = true;
            storageSave();
            delay(500);
            ESP.restart();
        }
        return;
    }

    g_menu.shortPress();
}

void settingsOnDouble() {
    g_menu.doublePress();
}

void settingsOnLong() {
    g_menu.longPress();
}