#include "input/input_handler.h"
#include "ui/settings.h"
#include "ui/ui_sensor_roles.h"
#include "ui/ui_curve.h"
#include "ui/ui_text_input.h"
#include "control/control.h"
#include "config.h"
#include "state.h"
#include "ui/ui_graph.h"
#include "ui/ui_graph_settings.h"
#include <EncButton.h>

// ==============================================================
//  ЭНКОДЕР + КНОПКА
// ==============================================================
static EncButton enc(PIN_ENC_CLK, PIN_ENC_DT, PIN_ENC_BTN);

// ==============================================================
//  ТЕКУЩИЙ ЭКРАН
// ==============================================================
static Screen _screen = SCREEN_MAIN;

Screen currentScreen() { return _screen; }
void   setScreen(Screen s) { _screen = s; }

// ==============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ==============================================================
void inputBegin() {
    _screen = SCREEN_MAIN;
    enc.setEncType(EB_STEP4_LOW);
    enc.setHoldTimeout(800);
    enc.setClickTimeout(400);
}

// ==============================================================
//  Главный экран
// ==============================================================
static void handleMain(int delta, ButtonEvent ev) {
    // Ручной режим — управление клапаном и насосом
    if (delta != 0 && cfg.manual_mode) {
        if (cfg.valveType == VALVE_THERMAL) {
            // Для термопривода: меняем проценты напрямую
            int newPct = rt.valve_power_percent + delta * 5;  // шаг 5%
            controlSetValvePercent(newPct);
            Serial.printf("[MAIN] valve_power_percent = %d\n", rt.valve_power_percent);  // ← отладка
        } else {
            // Для 3-точечного: меняем время
            int step = cfg.valveTravelTime / 20;
            setValvePulse(rt.current_pulse_ms + delta * step);
        }
    }

    switch (ev) {
        case BEV_SHORT:
            if (cfg.manual_mode) setPump(!rt.pumpOn);
            break;
        case BEV_DOUBLE: _screen = SCREEN_SENSORS;  break;
        case BEV_LONG:   _screen = SCREEN_SETTINGS; break;
        default: break;
    }
}

// ==============================================================
//  Экран датчиков
// ==============================================================
static void handleSensors(int delta, ButtonEvent ev) {
    switch (ev) {
        case BEV_DOUBLE: _screen = SCREEN_GRAPH;    break;
        case BEV_LONG:   _screen = SCREEN_SETTINGS; break;
        default: break;
    }
}

// ==============================================================
//  Экран графиков
// ==============================================================
static void handleGraph(int delta, ButtonEvent ev) {
    if (delta != 0) graphOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:
            rt.graph24h = !rt.graph24h;
            break;
        case BEV_DOUBLE:
            graphSettingsReset();
            _screen = SCREEN_GRAPH_SETTINGS;
            break;
        case BEV_LONG:
            _screen = SCREEN_SETTINGS;
            break;
        default: break;
    }
}

static void handleGraphSettings(int delta, ButtonEvent ev) {
    if (delta != 0) graphSettingsOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:  graphSettingsOnShort();  break;
        case BEV_DOUBLE: graphSettingsOnDouble(); break;
        case BEV_LONG:
            graphSettingsOnLong();
            _screen = SCREEN_GRAPH;
            break;
        default: break;
    }
}


// ==============================================================
//  Настройки
// ==============================================================
static void handleSettings(int delta, ButtonEvent ev) {
    if (delta != 0) settingsOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:
            settingsOnShort();
            break;
        case BEV_DOUBLE:
            settingsOnDouble();
            if (settingsMenu().depth() == 0 && !settingsMenu().isEditing()) {
                _screen = SCREEN_MAIN;
            }
            break;
        case BEV_LONG:
            settingsOnLong();
            _screen = SCREEN_MAIN;
            break;
        default: break;
    }
}

// ==============================================================
//  Экран ролей датчиков
// ==============================================================
static void handleSensorRoles(int delta, ButtonEvent ev) {
    if (delta != 0) sensorRolesOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:
            if (sensorRolesGetSelected() >= g_sensorCount) {
                _screen = SCREEN_SETTINGS;
            } else {
                sensorRolesOnShort();
            }
            break;
        case BEV_DOUBLE:
        case BEV_LONG:
            _screen = SCREEN_SETTINGS;
            break;
        default: break;
    }
}

// ==============================================================
//  Экран точек кривой
// ==============================================================
static void handleCurvePoints(int delta, ButtonEvent ev) {
    if (delta != 0) curvePointsOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:
            if (curvePointsLevel() == 0 && curvePointsSelected() == CURVE_POINTS) {
                _screen = SCREEN_SETTINGS;
            } else if (curvePointsLevel() == 1 && curvePointsField() == 2) {
                curvePointsOnDouble();
            } else {
                curvePointsOnShort();
            }
            break;
        case BEV_DOUBLE:
            curvePointsOnDouble();
            if (curvePointsLevel() == 0) _screen = SCREEN_SETTINGS;
            break;
        case BEV_LONG:
            _screen = SCREEN_SETTINGS;
            break;
        default: break;
    }
}

// ==============================================================
//  Экран ввода текста
// ==============================================================
static void handleTextInput(int delta, ButtonEvent ev) {
    if (delta != 0) textInputOnRotate(delta);

    switch (ev) {
        case BEV_SHORT:  textInputOnShort();  break;
        case BEV_DOUBLE: textInputOnDouble(); break;
        case BEV_LONG:   textInputOnLong();   break;
        default: break;
    }
    if (!textInputIsActive()) {
        _screen = SCREEN_SETTINGS;
    }
}

// ==============================================================
//  ЦЕНТРАЛЬНЫЙ ОБРАБОТЧИК
// ==============================================================
void inputLoop() {
    enc.tick();

    // --- Вращение ---
    int delta = 0;
    if (enc.turn()) delta = enc.dir();   // +1 или -1

    // --- Кнопка ---
    ButtonEvent ev = BEV_NONE;
    if (enc.click())        ev = BEV_SHORT;
    else if (enc.hold())    ev = BEV_LONG;
    else if (enc.hasClicks(2)) ev = BEV_DOUBLE;

    if (delta != 0) Serial.printf("[ENC] %d\n", delta);
    if (ev == BEV_SHORT)  Serial.println("[BTN] SHORT");
    if (ev == BEV_LONG)   Serial.println("[BTN] LONG");
    if (ev == BEV_DOUBLE) Serial.println("[BTN] DOUBLE");

    // --- Отложенный переход ---
    if (g_pendingScreen != SCREEN_MAIN && g_pendingScreen != _screen) {
        _screen = g_pendingScreen;
        g_pendingScreen = SCREEN_MAIN;
    }

    switch (_screen) {
    case SCREEN_MAIN:           handleMain(delta, ev);           break;
    case SCREEN_SENSORS:        handleSensors(delta, ev);        break;
    case SCREEN_GRAPH:          handleGraph(delta, ev);          break;
    case SCREEN_GRAPH_SETTINGS: handleGraphSettings(delta, ev);  break;   // ← ЭТО
    case SCREEN_SETTINGS:       handleSettings(delta, ev);       break;
    case SCREEN_SENSOR_ROLES:   handleSensorRoles(delta, ev);    break;
    case SCREEN_CURVE_POINTS:   handleCurvePoints(delta, ev);    break;
    case SCREEN_TEXT_INPUT:     handleTextInput(delta, ev);      break;
    }
}

// ==============================================================
//  ОЖИДАНИЕ ВЫБОРА WI-FI
// ==============================================================
WifiChoice inputWaitWifiChoice(bool hasSaved, uint32_t timeoutMs) {
    unsigned long t0 = millis();

    while (true) {
        enc.tick();

        
            // ===== сеть есть, но недоступна =====
            // коротко → offline, долго → портал
            if (enc.hold()) {
                Serial.println("[WIFI_CHOICE] PORTAL (hold)");
                return WIFI_CHOICE_PORTAL;
            }
            if (enc.click()) {
                Serial.println("[WIFI_CHOICE] OFFLINE (click)");
                return WIFI_CHOICE_OFFLINE;
            }
        
                   

        if (timeoutMs && (millis() - t0 > timeoutMs)) {
            Serial.println("[WIFI_CHOICE] TIMEOUT → OFFLINE");
            return WIFI_CHOICE_OFFLINE;
        }

        delay(10);
    }
}