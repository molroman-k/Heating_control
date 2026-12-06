#include "ui/ui_curve.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "control/curve.h"

#include "ui/ui_fonts.h"

// ==============================================================
//  СОСТОЯНИЕ ЭКРАНА
// ==============================================================
static int  _level    = 0;   // 0 = список точек, 1 = редактирование точки
static int  _selected = 0;   // 0..3 — точки, 4 — «Назад»
static int  _field    = 0;   // 0 = outdoor, 1 = supply, 2 = Назад (в уровне 1)
static bool _editing  = false;

// ==============================================================
//  СБРОС
// ==============================================================
void curvePointsReset() {
    _level    = 0;
    _selected = 0;
    _field    = 0;
    _editing  = false;
}

// ==============================================================
//  ГРАНИЦЫ ДЛЯ ТОЧКИ
// ==============================================================
static void getBounds(int idx, bool outdoor, float& minV, float& maxV) {
    if (outdoor) {
        minV = (idx == 0) ? -50.0f : cfg.curve[idx-1].outdoor + 1.0f;
        maxV = (idx == CURVE_POINTS-1) ? 20.0f : cfg.curve[idx+1].outdoor - 1.0f;
    } else {
        minV = (idx == CURVE_POINTS-1) ? 20.0f : cfg.curve[idx+1].supply + 1.0f;
        maxV = (idx == 0) ? 90.0f : cfg.curve[idx-1].supply - 1.0f;
    }
}

// ==============================================================
//  НАЗВАНИЯ КРИВЫХ
// ==============================================================
static const char* curveName(int type) {
    switch (type) {
        case CURVE_EXTREME:  return "ЭКСТРЕМАЛЬНЫЙ";
        case CURVE_STANDARD: return "СТАНДАРТ";
        case CURVE_ECONOMY:  return "ЭКОНОМИЧНЫЙ";
        case CURVE_SOFT:     return "МЯГКИЙ";
        case CURVE_CUSTOM:   return "ПОЛЬЗОВАТЕЛЬ";
    }
    return "?";
}

// ==============================================================
//  ОТРИСОВКА
// ==============================================================
void drawCurvePointsScreen(LGFX_Sprite& spr) {
    spr.fillSprite(TFT_BLACK);
    spr.setFont(FONT_HINT);
    spr.setTextDatum(TL_DATUM);

    int w = spr.width();
    int h = spr.height();

    // ===== Заголовок =====
    spr.fillRect(0, 0, w, 22, TFT_NAVY);
    spr.setTextSize(SIZE_HINT_65);
    spr.setTextColor(TFT_CYAN, TFT_NAVY);
    spr.setCursor(6, 4);
    if (_level == 0) {
        spr.print("< ");
        spr.print(curveName(cfg.curveType));
    } else {
        spr.print("< ТОЧКА ");
        spr.print(_selected + 1);
        spr.print(" / ");
        spr.print(curveName(cfg.curveType));
    }

    // Активная кривая для отображения
    const CurvePoint* active = getActiveCurve();
    bool editable = (cfg.curveType == CURVE_CUSTOM);

    int y = 32;
    int rowH = 30;
    spr.setTextSize(SIZE_HINT_65);

    if (_level == 0) {
        // ===== Список точек =====
        for (int i = 0; i < CURVE_POINTS; i++) {
            bool active_row = (i == _selected);

            spr.setTextColor(active_row ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);

            spr.setCursor(6, y);
            spr.print(i + 1);
            spr.print(":");

            spr.setCursor(40, y);
            spr.print(active[i].outdoor, 0);
            spr.print(" C");

            spr.setCursor(140, y);
            spr.print("->");

            spr.setCursor(180, y);
            spr.print(active[i].supply, 0);
            spr.print(" C");

            y += rowH;
        }

        // «Назад»
        bool backActive = (_selected == CURVE_POINTS);
        spr.setTextColor(backActive ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
        spr.setCursor(6, y);
        spr.print("< Назад");

    } else {
        // ===== Редактирование точки =====
        struct { const char* label; float value; } fields[2] = {
            {"Улица:",  cfg.curve[_selected].outdoor},
            {"Подача:", cfg.curve[_selected].supply}
        };

        for (int i = 0; i < 2; i++) {
            bool active_f = (i == _field);

            spr.setTextColor(active_f ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
            spr.setCursor(6, y);
            spr.print(fields[i].label);

            spr.setCursor(120, y);
            if (active_f && _editing) {
                spr.setTextColor(TFT_ORANGE, TFT_BLACK);
            } else if (active_f) {
                spr.setTextColor(TFT_CYAN, TFT_BLACK);
            } else {
                spr.setTextColor(TFT_WHITE, TFT_BLACK);
            }
            spr.print(fields[i].value, 0);
            spr.print(" C");

            y += rowH;
        }

        // «Назад»
        bool backActive = (_field == 2);
        spr.setTextColor(backActive ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
        spr.setCursor(6, y);
        spr.print("< Назад");
    }

    // ===== Подсказка =====
    spr.setTextSize(SIZE_HINT_50);
    spr.setTextColor(TFT_DARKGREY, TFT_BLACK);
    spr.setCursor(6, h - 26);

    if (!editable) {
        // Фиксированная кривая — только просмотр
        spr.setTextColor(TFT_ORANGE, TFT_BLACK);
        spr.print("Только просмотр. Выберите Пользователь");
    } else if (_editing) {
        spr.print("Крути: изменить | Нажми: сохранить");
    } else if (_level == 0) {
        spr.print("Крути: выбор | Нажми: открыть точку");
    } else {
        spr.print("Крути: выбор | Нажми: правка");
    }
  spr.setFont(FONT_MAIN);  
}

// ==============================================================
//  ВРАЩЕНИЕ
// ==============================================================
void curvePointsOnRotate(int delta) {
    if (delta == 0) return;

    // Если кривая не пользовательская — только навигация, без правки
    if (cfg.curveType != CURVE_CUSTOM) {
        _editing = false;
    }

    if (_editing) {
        if (_field == 0) {
            float minV, maxV;
            getBounds(_selected, true, minV, maxV);
            float v = cfg.curve[_selected].outdoor + delta;
            if (v < minV) v = minV;
            if (v > maxV) v = maxV;
            cfg.curve[_selected].outdoor = v;
        } else if (_field == 1) {
            float minV, maxV;
            getBounds(_selected, false, minV, maxV);
            float v = cfg.curve[_selected].supply + delta;
            if (v < minV) v = minV;
            if (v > maxV) v = maxV;
            cfg.curve[_selected].supply = v;
        }
        markSettingsDirty();
        return;
    }

    if (_level == 0) {
        _selected += delta;
        if (_selected < 0) _selected = 0;
        if (_selected > CURVE_POINTS) _selected = CURVE_POINTS;
    } else {
        _field += delta;
        if (_field < 0) _field = 0;
        if (_field > 2) _field = 2;
    }
}

// ==============================================================
//  КОРОТКОЕ НАЖАТИЕ
// ==============================================================
void curvePointsOnShort() {
    if (_editing) {
        _editing = false;
        return;
    }

    if (_level == 0) {
        if (_selected == CURVE_POINTS) return;   // «Назад»
        _level = 1;
        _field = 0;
    } else {
        if (_field == 2) return;   // «Назад»
        // Запрет на правку не-пользовательской кривой
        if (cfg.curveType != CURVE_CUSTOM) return;
        _editing = true;
    }
}

void curvePointsOnDouble() {
    if (_editing) { _editing = false; return; }
    if (_level == 1) { _level = 0; return; }
}

void curvePointsOnLong() {
    // выход — в input_handler
}

// ==============================================================
//  ГЕТТЕРЫ
// ==============================================================
int curvePointsLevel()    { return _level; }
int curvePointsSelected() { return _selected; }
int curvePointsField()    { return _field; }