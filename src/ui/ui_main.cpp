#include "ui/ui_main.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "sensors/sensor_manager.h"
#include "ui/ui_fonts.h"
#include <WiFi.h>
#include <time.h>
#include "mqtt_client.h"

// ==============================================================
//  Время
// ==============================================================
static String getTimeString() {
    if (!rt.timeIsSet) return "--:--";
    struct tm t;
    if (!getLocalTime(&t, 0)) return "--:--";
    char buf[6];
    strftime(buf, sizeof(buf), "%H:%M", &t);
    return String(buf);
}

// ==============================================================
//  Сезон → код для статус-строки
// ==============================================================
static int seasonStateCode() {
    SeasonMode m = (SeasonMode)cfg.seasonMode;
    if (m == SUMMER_FORCED) return 2;
    if (m == WINTER_FORCED) return 3;
    return rt.summerState ? 1 : 0;
}

// ==============================================================
//  ГЛАВНЫЙ ЭКРАН
// ==============================================================
void drawMainScreen(LGFX_Sprite& spr) {
    spr.fillSprite(COL_BG);
    spr.setTextDatum(TL_DATUM);
    spr.setFont(FONT_HINT);

    int w = spr.width();
    int h = spr.height();

    // ===== Статус-бар (22 px) =====
    drawStatusBar(spr,
              WiFi.status() == WL_CONNECTED,
              mqttConnected(),             // ← реальный статус MQTT
              getTimeString(),
              cfg.manual_mode,
              seasonStateCode(),
              rt.temp_out,
              rt.outdoorValid);
    // ===== Плитки 2×2 =====
    const int topY    = 24;   // под статус-баром
    const int bottomY = h - 20;   // над подсказкой
    const int gap     = 2;
    const int tileW   = (w - gap) / 2;
    const int tileH   = (bottomY - topY - gap) / 2;

    int x1 = 0,           y1 = topY;
    int x2 = tileW + gap, y2 = topY;
    int x3 = 0,           y3 = topY + tileH + gap;
    int x4 = tileW + gap, y4 = topY + tileH + gap;

    // ===== Плитка 1: Подача =====
String supplyTarget = "Цель: " + String(rt.target_supply, 1);
String supplyTitle = "ПОДАЧА";
uint16_t supplyTitleColor = COL_DIM;

// Индикатор коррекции по комнате
if (cfg.roomCorrectEn && fabs(rt.roomCorrectionApplied) > 0.05f) {
    const char* arrow = (rt.roomCorrectionApplied > 0) ? "▲" : "▼";
    char buf[24];
    snprintf(buf, sizeof(buf), " %s%.1f", arrow, fabs(rt.roomCorrectionApplied));
    supplyTitle += buf;
    supplyTitleColor = COL_WARN;   // оранжевый
}

drawTile(spr, x1, y1, tileW, tileH,
         supplyTitle.c_str(),
         String(rt.temp_in, 1), "℃",
         supplyTarget.c_str(),
         supplyTitleColor,     // заголовок с коррекцией
         COL_TEXT,
         COL_DIM);

// ===== Плитка 2: Комната =====
String roomStr = (rt.temp_room > -50) ? String(rt.temp_room, 1) : "--.-";
String roomSetp = "Уст: " + String(cfg.roomSetpoint, 1);
drawTile(spr, x2, y2, tileW, tileH,
         "КОМНАТА",
         roomStr, "℃",
         roomSetp.c_str(),
         COL_DIM, COL_TEXT, COL_DIM);

// ===== Плитка 4: Обратка =====
String retStr = (rt.temp_return > -50) ? String(rt.temp_return, 1) : "--.-";

String protStr;
uint16_t protColor = COL_DIM;

if (rt.returnProtectActive) {
    protStr = "▲ ЗАЩИТА";
    protColor = COL_ERROR;
} else {
    protStr = "Мин: " + String(cfg.minReturnTemp, 0);
    protColor = COL_DIM;
}

drawTile(spr, x4, y4, tileW, tileH,
         "Обр.котла",
         retStr, "℃",
         protStr.c_str(),
         protColor,        // заголовок — красный при защите
         COL_TEXT,
         protColor);       // подпись — красный при защите

    // ===== Плитка 3: Клапан / Насос =====
    drawTileValvePump(spr, x3, y3, tileW, tileH);

    

    // ===== Подсказка (внизу) =====
    drawHint(spr, h - 16, "Долгое: настройки | Двойное: датчики");
}