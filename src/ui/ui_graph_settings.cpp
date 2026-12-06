#include "ui/ui_graph_settings.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "storage.h"

#include "ui/ui_fonts.h"

// ==============================================================
//  СОСТОЯНИЕ
// ==============================================================
static int  _selected = 0;      // 0..17 (9 параметров × 2)
static bool _editing  = false;
static bool _editMessage = false;
static unsigned long _messageUntil = 0;

void graphSettingsReset() {
    _selected = 0;
    _editing  = false;
    _editMessage = false;
}

int graphSettingsGetSelected() { return _selected; }

// ==============================================================
//  ПОДСЧЁТ АКТИВНЫХ
// ==============================================================
static int _countActive() {
    int n = 0;
    for (int i = 0; i < GRAPH_PARAMS; i++) {
        if (cfg.graphParamEn[i]) n++;
    }
    return n;
}

// ==============================================================
//  ОТРИСОВКА
// ==============================================================
void drawGraphSettingsScreen(LGFX_Sprite& spr) {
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
    spr.print("< ПАРАМЕТРЫ ГРАФИКА");

    // ===== Список =====
    int totalItems = GRAPH_PARAMS * 2;
    int y = 26;
    int rowH = 22;
    spr.setTextSize(0.6);

     for (int i = 0; i < GRAPH_PARAMS; i++) {
        int itemParam = i * 2;        // вкл/выкл
        int itemColor = i * 2 + 1;    // цвет

        bool paramActive = (_selected == itemParam);
        bool colorActive = (_selected == itemColor);

        // ===== Левая часть: параметр =====
        uint16_t labelCol;
        if (paramActive && _editing) labelCol = COL_EDIT;
        else if (paramActive)        labelCol = COL_ACTIVE;
        else                         labelCol = COL_TEXT;

        spr.setTextColor(labelCol, COL_BG);

        // Указатель слева от параметра
        spr.setCursor(2, y);
        spr.print(paramActive ? "▶" : " ");

        // Чекбокс
        spr.setCursor(16, y);
        spr.print(cfg.graphParamEn[i] ? "●" : "○");

        // Название
        spr.setCursor(34, y);
        spr.print(GRAPH_PARAM_NAMES[i]);

        // ===== Правая часть: цвет =====
        uint16_t colorCol;
        if (colorActive && _editing) colorCol = COL_EDIT;
        else if (colorActive)        colorCol = COL_ACTIVE;
        else                         colorCol = COL_DIM;

        // Указатель перед квадратиком
        spr.setTextColor(colorCol, COL_BG);
        spr.setCursor(162, y);
        spr.print(colorActive ? "▶" : " ");

        // Квадратик — всегда своего цвета
        uint16_t cc = GRAPH_PALETTE[cfg.graphParamColor[i]];
        spr.fillRect(180, y + 4, 10, 10, cc);

        // Название цвета
        spr.setCursor(196, y);
        spr.print(GRAPH_COLOR_NAMES[cfg.graphParamColor[i]]);

        y += rowH;
    }

    // ===== Сообщение =====
    if (_editMessage && millis() < _messageUntil) {
        spr.setTextSize(0.55);
        spr.setTextColor(COL_ERROR, COL_BG);
        spr.setTextDatum(TC_DATUM);
        spr.setCursor(w / 2, h - 38);
        spr.print("Максимум 4 параметра!");
        spr.setTextDatum(TL_DATUM);
    }

    // ===== Подсказка =====
    spr.setTextSize(0.55);
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setTextDatum(TL_DATUM);
    spr.setCursor(6, h - 16);

    int param = _selected / 2;
    bool isColor = (_selected % 2) == 1;

    if (_editing) {
        if (isColor) {
            spr.print("Крути: цвет|Нажми: готово");
        } else {
            spr.print("Крути: вкл/выкл|Нажми: готово");
        }
        //spr.setCursor(6, h - 10);
        spr.print("|Долгое:выход");
    } else {
        spr.print("Крути: выбор|Нажми: правка");
        //spr.setCursor(6, h - 10);
        spr.print("|Долгое: выход");
    }

    // ===== Счётчик =====
    spr.setTextDatum(TR_DATUM);
    spr.setTextSize(0.5);
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setCursor(w - 30, h - 230);
    spr.print(String(_selected + 1) + "/" + String(totalItems));
    spr.setTextDatum(TL_DATUM);
}

// ==============================================================
//  ВВОД
// ==============================================================
void graphSettingsOnRotate(int delta) {
    if (delta == 0) return;

    int totalItems = GRAPH_PARAMS * 2;
    int param = _selected / 2;
    bool isColor = (_selected % 2) == 1;

    if (_editing) {
        if (isColor) {
            // Смена цвета
            int c = cfg.graphParamColor[param] + delta;
            if (c < 0) c = GRAPH_COLORS - 1;
            if (c >= GRAPH_COLORS) c = 0;
            cfg.graphParamColor[param] = c;
            markSettingsDirty();
        } else {
            // Вкл/выкл
            bool currentlyOn = cfg.graphParamEn[param];
            bool wantOn = currentlyOn;
            if (delta > 0) wantOn = true;
            if (delta < 0) wantOn = false;

            if (wantOn != currentlyOn) {
                if (wantOn && _countActive() >= GRAPH_MAX_ACTIVE) {
                    _editMessage = true;
                    _messageUntil = millis() + 1500;
                } else {
                    cfg.graphParamEn[param] = wantOn;
                    markSettingsDirty();
                }
            }
        }
    } else {
        // Перебор пунктов 0..17
        _selected += delta;
        if (_selected < 0) _selected = 0;
        if (_selected >= totalItems) _selected = totalItems - 1;
    }
}

void graphSettingsOnShort() {
    if (_editing) {
        _editing = false;   // выход из правки
    } else {
        _editing = true;    // вход в правку
    }
}

void graphSettingsOnDouble() {
    // Двойное — отмена
    if (_editing) {
        _editing = false;
    }
}

void graphSettingsOnLong() {
    // выход в input_handler
}