#include "ui/ui_sensor_roles.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "sensors/sensor_manager.h"

#include "ui/ui_fonts.h"

// ==============================================================
//  СОСТОЯНИЕ
// ==============================================================
static int  _selected = 0;
static bool _editing  = false;
static SensorRole _pendingRole = ROLE_UNASSIGNED;

void sensorRolesReset() {
    _selected = 0;
    _editing  = false;
    _pendingRole = ROLE_UNASSIGNED;
}

int sensorRolesGetSelected() { return _selected; }

// ==============================================================
//  РОЛЬ → СТРОКА
// ==============================================================
static const char* roleName(SensorRole r) {
    switch (r) {
        case ROLE_SUPPLY:        return "ПОД. СО";
        case ROLE_RETURN:        return "ОБР.КОТЛА";       //ОБР. КОТЛА";
        case ROLE_BOILER_SUPPLY: return "ПОД.КОТЛА";
        case ROLE_DHW:           return "ГВС";
        case ROLE_OUTDOOR_LOCAL: return "УЛИЦА";
        case ROLE_ROOM:          return "КОМНАТА";
        default:                 return "—";
    }
}

// ==============================================================
//  СЛЕДУЮЩАЯ / ПРЕДЫДУЩАЯ РОЛЬ
// ==============================================================
static SensorRole nextRole(SensorRole r) {
    switch (r) {
        case ROLE_UNASSIGNED:    return ROLE_SUPPLY;
        case ROLE_SUPPLY:        return ROLE_RETURN;
        case ROLE_RETURN:        return ROLE_BOILER_SUPPLY;
        case ROLE_BOILER_SUPPLY: return ROLE_DHW;
        case ROLE_DHW:           return ROLE_OUTDOOR_LOCAL;
        case ROLE_OUTDOOR_LOCAL: return ROLE_ROOM;
        case ROLE_ROOM:          return ROLE_UNASSIGNED;
    }
    return ROLE_UNASSIGNED;
}

static SensorRole prevRole(SensorRole r) {
    switch (r) {
        case ROLE_UNASSIGNED:    return ROLE_ROOM;
        case ROLE_SUPPLY:        return ROLE_UNASSIGNED;
        case ROLE_RETURN:        return ROLE_SUPPLY;
        case ROLE_BOILER_SUPPLY: return ROLE_RETURN;
        case ROLE_DHW:           return ROLE_BOILER_SUPPLY;
        case ROLE_OUTDOOR_LOCAL: return ROLE_DHW;
        case ROLE_ROOM:          return ROLE_OUTDOOR_LOCAL;
    }
    return ROLE_UNASSIGNED;
}

// ==============================================================
//  ОТРИСОВКА
// ==============================================================
void drawSensorRolesScreen(LGFX_Sprite& spr) {
    spr.fillSprite(COL_BG);
    spr.setFont(&Verdana_cyr_24px);
    spr.setTextDatum(TL_DATUM);

    int w = spr.width();
    int h = spr.height();

    // ===== Заголовок =====
    spr.fillRect(0, 0, w, 22, COL_PANEL);
    spr.setTextSize(0.65);
    spr.setTextColor(COL_VALUE, COL_PANEL);
    spr.setCursor(6, 4);
    spr.print("< РОЛИ ДАТЧИКОВ");

    // Счётчик справа в шапке
    spr.setTextDatum(TR_DATUM);
    spr.setTextSize(0.65);
    spr.setTextColor(COL_DIM, COL_PANEL);
    spr.setCursor(w - 6, 4);
    spr.print(String(_selected + 1) + "/" + String(g_sensorCount + 1));
    spr.setTextDatum(TL_DATUM);

    // ===== Список =====
    int y = 32;
    int rowH = 30;
    spr.setTextSize(0.65);

    for (int i = 0; i < g_sensorCount; i++) {
        Sensor& s = g_sensors[i];
        bool active = (i == _selected);

        String addr = SensorManager::addressToString(s.address);
        addr = addr.substring(addr.length() - 6);

        String val = s.isValid() ? String(s.value, 1) : "--.-";

        // Роль: при правке активного — показываем pending
        String role = (active && _editing)
                      ? roleName(_pendingRole)
                      : roleName(s.role);

        // Цвет строки
        uint16_t col;
        if (active && _editing) col = COL_EDIT;
        else if (active)        col = COL_ACTIVE;
        else if (!s.present)    col = COL_DIM;
        else if (!s.isValid())  col = COL_ERROR;
        else if (s.isStale())   col = COL_WARN;
        else                    col = COL_TEXT;

        spr.setTextColor(col, COL_BG);

        spr.setCursor(6, y);
        spr.print(addr);

        spr.setCursor(110, y);
        spr.print(val);

        spr.setCursor(180, y);
        spr.print(role);

        y += rowH;
    }

    if (g_sensorCount == 0) {
        spr.setTextColor(COL_ERROR, COL_BG);
        spr.setCursor(6, y);
        spr.print("Датчики не найдены");
        y += rowH;
    }

    // Пункт «Назад»
    bool backActive = (_selected == g_sensorCount);
    spr.setTextColor(backActive ? COL_ACTIVE : COL_TEXT, COL_BG);
    spr.setCursor(6, y);
    spr.print("< Назад");

    // ===== Подсказка =====
    spr.setTextSize(0.5);
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setCursor(6, h - 20);
    if (_editing) {
        spr.print("Крути: сменить | Нажми: сохранить | Двойное: отмена");
    } else if (_selected < g_sensorCount) {
        spr.print("Крути: выбор | Нажми: правка");
    } else {
        spr.print("Нажми: выход в настройки");
    }
}

// ==============================================================
//  ВВОД
// ==============================================================
void sensorRolesOnRotate(int delta) {
    if (delta == 0) return;

    if (_editing) {
        // Меняем ТОЛЬКО _pendingRole — g_sensors НЕ трогаем
        int steps = abs(delta);
        for (int i = 0; i < steps; i++) {
            if (delta > 0) _pendingRole = nextRole(_pendingRole);
            else           _pendingRole = prevRole(_pendingRole);
        }
    } else {
        // Перебор датчиков
        _selected += delta;
        if (_selected < 0) _selected = 0;
        if (_selected > g_sensorCount) _selected = g_sensorCount;
    }
}

void sensorRolesOnShort() {
    if (_editing) {
        // ПРИМЕНЯЕМ роль к датчику
        if (_selected < g_sensorCount) {
            sensors.setRole(_selected, _pendingRole);
            Serial.printf("[ROLE] applied idx=%d role=%d\n",
                          _selected, (int)_pendingRole);
        }
        _editing = false;
        return;
    }

    if (_selected < g_sensorCount) {
        // Вход в правку — запоминаем текущую роль
        _editing = true;
        _pendingRole = g_sensors[_selected].role;
    }
    // Если «Назад» — выход обрабатывается в input_handler
}

void sensorRolesOnDouble() {
    if (_editing) {
        // ОТМЕНА — выходим без применения
        _editing = false;
        return;
    }
    // выход в input_handler
}

void sensorRolesOnLong() {
    // выход в input_handler
}