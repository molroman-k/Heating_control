#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "ui/ui_fonts.h"


// ==============================================================
//  СТАТУС-СТРОКА
// ==============================================================
void drawStatusBar(LGFX_Sprite& spr, bool wifiOk, bool mqttOk,
                   const String& timeStr, bool manual, int seasonState,
                   float outdoorTemp, bool outdoorValid) {
    int w = spr.width();

    spr.fillRect(0, 0, w, 22, COL_PANEL);

    spr.setTextDatum(TL_DATUM);
    spr.setTextSize(SIZE_HINT_65);

    // Время
    spr.setTextColor(COL_TEXT, COL_PANEL);
    spr.setCursor(4, 4);
    spr.print(timeStr);

   // WiFi / OFFLINE
    if (rt.offlineMode) {
        spr.setTextColor(COL_WARN, COL_PANEL);   // оранжевый
        spr.setCursor(56, 4);
        spr.print("OFFL");
    } else {
        spr.setTextColor(wifiOk ? COL_OK : COL_ERROR, COL_PANEL);
        spr.setCursor(56, 4);
        spr.print(wifiOk ? "WiFi" : "wifi");
    }

    // MQTT
    spr.setTextColor(mqttOk ? COL_OK : COL_WARN, COL_PANEL);
    spr.setCursor(96, 4);
    spr.print(mqttOk ? "MQTT" : "mqtt");

    // Режим (ручной — синий по ISA-101, авто — зелёный)
    spr.setTextColor(manual ? COL_MANUAL : COL_OK, COL_PANEL);
    spr.setCursor(146, 4);
    spr.print(manual ? "РУЧН" : "АВТО");

    // Сезон
    const char* seasonStr = "";
    uint16_t seasonColor = COL_TEXT;
    switch (seasonState) {
        case 0: seasonStr = "А.ЗИМ"; seasonColor = COL_VALUE;   break;  // циан
        case 1: seasonStr = "А.ЛЕТ"; seasonColor = COL_WARN;    break;  // оранжевый
        case 2: seasonStr = "Р.ЛЕТ"; seasonColor = COL_WARN;    break;
        case 3: seasonStr = "Р.ЗИМ"; seasonColor = COL_VALUE;   break;
    }
    spr.setTextColor(seasonColor, COL_PANEL);
    spr.setCursor(196, 4);
    spr.print(seasonStr);

    // Улица
    spr.setTextColor(COL_TEXT, COL_PANEL);
    spr.setCursor(248, 4);
    spr.print("Ул: ");
    if (outdoorValid && outdoorTemp > -50) {
        spr.setTextColor(COL_VALUE, COL_PANEL);
        spr.print(String(outdoorTemp, 1));   // ← 1 знак
        spr.print("℃");
    } else {
        spr.setTextColor(COL_DIM, COL_PANEL);
        spr.print("--");
    }
}

// ==============================================================
//  ПЛИТКА (общая)
// ==============================================================
void drawTile(LGFX_Sprite& spr,
              int x, int y, int w, int h,
              const char* title,
              const String& value,
              const char* unit,
              const char* subtitle,
              uint16_t titleColor,
              uint16_t valueColor,
              uint16_t subtitleColor) {
    spr.drawRect(x, y, w, h, COL_PANEL);
    spr.setTextDatum(TL_DATUM);

    // Заголовок — крупнее
    spr.setTextSize(0.75);                       // ← было 0.65
    spr.setTextColor(titleColor, COL_BG);
    spr.setCursor(x + 8, y + 6);
    spr.print(title);

    // Значение — ещё крупнее
    spr.setTextSize(1.4);                        // ← было 1.2
    spr.setTextColor(valueColor, COL_BG);
    spr.setCursor(x + 8, y + 32);

    String text = value;
    if (unit && strlen(unit) > 0) {
        text += " ";
        text += unit;
    }
    spr.print(text);

    // Подпись — крупнее
    if (subtitle && strlen(subtitle) > 0) {
        spr.setTextSize(0.75);                   // ← было 0.6
        spr.setTextColor(subtitleColor, COL_BG);
        spr.setCursor(x + 8, y + h - 24);
        spr.print(subtitle);
    }
}

// ==============================================================
//  ПЛИТКА КЛАПАН / НАСОС
// ==============================================================
void drawTileValvePump(LGFX_Sprite& spr,
                       int x, int y, int w, int h) {
    spr.drawRect(x, y, w, h, COL_PANEL);

    int valvePercent;
    if (cfg.valveType == VALVE_THERMAL) {
        valvePercent = rt.valve_power_percent;   // ← для термопривода берём проценты напрямую
    } else {
        valvePercent = map(rt.current_pulse_ms, 0, cfg.valveTravelTime, 0, 100);  // ← для 3-точ
    }

    spr.setTextDatum(TL_DATUM);

    // Строка 1: Клапан + %
    spr.setTextSize(0.75);                       // ← было 0.6
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setCursor(x + 6, y + 6);
    spr.print("КЛАПАН");

    spr.setTextSize(1.4);                        // ← было 1.2
    spr.setTextColor(COL_TEXT, COL_BG);
    spr.setCursor(x + 6, y + 32);
    spr.print(String(valvePercent) + "%");

    // Строка 2: Насос (справа от клапана)
    spr.setTextSize(0.75);                       // ← было 0.6
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setCursor(x + w / 2 + 4, y + 6);
    spr.print("НАСОС");

    spr.setTextSize(1.4);                        // ← было 1.2
    spr.setTextColor(rt.pumpOn ? COL_OK : COL_ERROR, COL_BG);
    spr.setCursor(x + w / 2 + 8, y + 32);
    spr.print(rt.pumpOn ? "●" : "○");

    // Шкала клапана внизу
    drawBar(spr, x + 6, y + h - 18, w - 12, 10, valvePercent, COL_VALVE);
}

// ==============================================================
//  СТРОКА label | value unit
// ==============================================================
void drawRow(LGFX_Sprite& spr, int x, int y, int w,
             const char* label, const String& value,
             const char* unit, uint16_t labelColor, uint16_t valueColor) {
    spr.setTextDatum(TL_DATUM);
    spr.setTextSize(0.9);

    // Label — слева
    spr.setTextColor(labelColor, COL_BG);
    spr.setCursor(x, y);
    spr.print(label);

    // Value + unit — сразу после label с фиксированным отступом
    String text = value;
    if (unit && strlen(unit) > 0) {
        text += " ";
        text += unit;
    }

    const int GAP = 12;

    int labelW = spr.textWidth(label);

    spr.setTextColor(valueColor, COL_BG);
    spr.setCursor(x + labelW + GAP, y);
    spr.print(text);
}

// ==============================================================
//  ШКАЛА
// ==============================================================
void drawBar(LGFX_Sprite& spr, int x, int y, int w, int h,
             int percent, uint16_t color) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    spr.drawRect(x, y, w, h, COL_DIM);            // рамка — серая
    int fillW = ((w - 2) * percent) / 100;
    if (fillW > 0) {
        spr.fillRect(x + 1, y + 1, fillW, h - 2, color);
    }
}

// ==============================================================
//  ПОДСКАЗКА
// ==============================================================
void drawHint(LGFX_Sprite& spr, int y, const char* text) {
    spr.setTextDatum(TL_DATUM);
    spr.setTextSize(0.64);
    spr.setTextColor(COL_DIM, COL_BG);            // приглушённый
    spr.setCursor(6, y);
    spr.print(text);
}

// ==============================================================
//  ЦЕНТРИРОВАННАЯ СТРОКА
// ==============================================================
void drawCenter(LGFX_Sprite& spr, int y, const char* text,
                uint16_t color, float size) {
    spr.setTextDatum(TC_DATUM);
    spr.setTextSize(size);
    spr.setTextColor(color, COL_BG);
    spr.setCursor(spr.width() / 2, y);
    spr.print(text);
    spr.setTextDatum(TL_DATUM);
}