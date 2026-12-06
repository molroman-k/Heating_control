#include "ui/ui_graph.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "history/history.h"

#include "ui/ui_fonts.h"

// ==============================================================
//  СОСТОЯНИЕ ЭКРАНА
// ==============================================================
static int _selected = 0;

void graphReset() {
    _selected = 0;
}

int graphGetSelected() { return _selected; }

// ==============================================================
//  ПОЛУЧИТЬ ЗНАЧЕНИЕ ПАРАМЕТРА ИЗ ТОЧКИ
// ==============================================================
static float _getParamValue(const GraphPoint& p, int paramIdx) {
    switch (paramIdx) {
        case 0: return p.outdoor;
        case 1: return p.supply;
        case 2: return p.target;
        case 3: return p.room;
        case 4: return p.return_temp;
        case 5: return p.boiler;
        case 6: return p.correction;
        case 7: return p.dhw;
        case 8: return p.valve;
    }
    return 0.0f;
}

// ==============================================================
//  ПУНКТИРНЫЕ ЛИНИИ
// ==============================================================
static void _drawDashedH(LGFX_Sprite& spr, int x0, int x1,
                         int y, uint16_t color,
                         int dash = 3, int gap = 3) {
    for (int x = x0; x < x1; x += dash + gap) {
        int xe = x + dash - 1;
        if (xe > x1) xe = x1;
        spr.drawLine(x, y, xe, y, color);
    }
}

static void _drawDashedV(LGFX_Sprite& spr, int x, int y0, int y1,
                         uint16_t color,
                         int dash = 3, int gap = 3) {
    for (int y = y0; y < y1; y += dash + gap) {
        int ye = y + dash - 1;
        if (ye > y1) ye = y1;
        spr.drawLine(x, y, x, ye, color);
    }
}

// ==============================================================
//  ОТРИСОВКА ГРАФИКА
// ==============================================================
void drawGraphScreen(LGFX_Sprite& spr) {
    spr.fillSprite(COL_BG);
    spr.setFont(&Verdana_cyr_24px);
    spr.setTextDatum(TL_DATUM);

    int w = spr.width();
    int h = spr.height();

    // ===== Шапка: заголовок + легенда в одну строку =====
    spr.fillRect(0, 0, w, 22, COL_PANEL);

    // Заголовок слева
    spr.setTextSize(0.55);
    spr.setTextColor(COL_VALUE, COL_PANEL);
    spr.setTextDatum(TL_DATUM);
    spr.setCursor(4, 4);
    spr.print(rt.graph24h ? "◀ 24ч" : "◀ 1ч");

    // Легенда: только активные, в одну строку
    int legX = 50;
    spr.setTextSize(0.55);

    for (int prm = 0; prm < GRAPH_PARAMS; prm++) {
        if (!cfg.graphParamEn[prm]) continue;

        uint16_t color = GRAPH_PALETTE[cfg.graphParamColor[prm]];

        // Квадратик
        spr.fillRect(legX, 8, 6, 6, color);

        // Название
        spr.setTextColor(COL_TEXT, COL_PANEL);
        spr.setTextDatum(TL_DATUM);
        spr.setCursor(legX + 8, 4);
        spr.print(GRAPH_PARAM_NAMES[prm]);

        legX += 65;   // шаг между элементами
    }

    // ===== Данные =====
    GraphPoint* buf;
    int count, idx;
    bool filled;

    if (rt.graph24h) {
        buf = g_history24h; count = GRAPH_POINTS_24H;
        idx = g_historyIdx24h; filled = g_historyFilled24h;
    } else {
        buf = g_history1h; count = GRAPH_POINTS_1H;
        idx = g_historyIdx1h; filled = g_historyFilled1h;
    }

    int validPoints = filled ? count : idx;
    if (validPoints < 1) validPoints = 1;

 // ===== Автомасштаб (адаптивный) =====
    float minVal = 1000.0f, maxVal = -1000.0f;
    for (int i = 0; i < validPoints; i++) {
        int p = filled ? (idx + i) % count : i;
        for (int prm = 0; prm < GRAPH_PARAMS; prm++) {
            if (!cfg.graphParamEn[prm]) continue;
            float v = _getParamValue(buf[p], prm);
            if (v > -50 && v < 150) {
                if (v < minVal) minVal = v;
                if (v > maxVal) maxVal = v;
            }
        }
    }
    if (minVal > maxVal) { minVal = 0; maxVal = 40; }

    // Диапазон
    float range = maxVal - minVal;
    if (range < 1)   range = 1;
    if (range < 5)   range = 5;

    // Шаг сетки в зависимости от диапазона
    float step;
    if (range <= 2)       step = 0.5;
    else if (range <= 5)  step = 1;
    else if (range <= 10) step = 2;
    else if (range <= 20) step = 5;
    else                  step = 10;

    // Округляем до шага
    minVal = floor(minVal / step) * step;
    maxVal = ceil(maxVal / step) * step;

    // Гарантируем минимум 3 метки
    while ((maxVal - minVal) / step < 3) {
        step /= 2;
        if (step < 0.5) break;
    }

    // ===== Область графика — на всю ширину =====
    int left   = 4;
    int right  = w - 4;
    int top    = 26;
    int bottom = h - 36;
    int gw = right - left;
    int gh = bottom - top;

    spr.drawRect(left, top, gw, gh, COL_DIM);

    // ===== Сетка Y =====
    spr.setTextSize(0.55);
    spr.setTextColor(COL_TEXT, COL_BG);
    for (float y = minVal; y <= maxVal + 0.001; y += step) {
        int yPos = bottom - (int)((y - minVal) / (maxVal - minVal) * gh);
        if (yPos > top && yPos < bottom) {
            _drawDashedH(spr, left, right, yPos, COL_GRID);
            spr.setTextDatum(TL_DATUM);
            spr.setCursor(left + 3, yPos - 14);

            // Округление в зависимости от шага
            if (step < 1) {
                spr.print(y, 1);   // с десятыми
            } else {
                spr.print((int)y); // целое
            }
        }
    }
    // ===== Метки времени по X =====
    if (validPoints >= 2) {
        long secPerPoint = rt.graph24h ? (GRAPH_INT_24H / 1000)
                                       : (GRAPH_INT_1H / 1000);
        long totalSec = (validPoints - 1) * secPerPoint;

        // Базовый «идеальный» шаг по диапазону
        long baseStep;
        if (totalSec <= 10 * 60)        baseStep = 60;         // 1 мин
        else if (totalSec <= 30 * 60)   baseStep = 5 * 60;     // 5 мин
        else if (totalSec <= 2 * 3600)  baseStep = 15 * 60;    // 15 мин
        else if (totalSec <= 6 * 3600)  baseStep = 30 * 60;    // 30 мин
        else if (totalSec <= 12 * 3600) baseStep = 3600;       // 1 час
        else                            baseStep = 3 * 3600;   // 3 часа

        // Ограничение: не больше 6 меток
        const int MAX_LABELS = 6;
        long stepSec = baseStep;
        while ((totalSec / stepSec) + 1 > MAX_LABELS) {
            stepSec *= 2;
        }

        time_t now_sec = time(nullptr);

        // Идём от левого края (старое) к правому (текущее)
        for (long t = 0; t <= totalSec; t += stepSec) {
            float frac = (float)t / totalSec;       // 0 → left, 1 → right
            int xPos = left + (int)(frac * gw);
            if (xPos <= left || xPos >= right - 20) continue;

            _drawDashedV(spr, xPos, top, bottom, COL_GRID);

            // время в точке: (сейчас - totalSec) + t
            time_t mark_sec = (now_sec - totalSec) + t;
            struct tm tm_mark;
            localtime_r(&mark_sec, &tm_mark);

            char buf[8];
            snprintf(buf, sizeof(buf), "%02d:%02d",
                     tm_mark.tm_hour, tm_mark.tm_min);

            spr.setTextDatum(TL_DATUM);
            spr.setTextSize(0.55);
            spr.setTextColor(COL_DIM, COL_BG);
            spr.setCursor(xPos - 14, bottom + 2);
            spr.print(buf);
        }
    }
    // ===== Линии =====
    if (validPoints >= 2) {
        for (int prm = 0; prm < GRAPH_PARAMS; prm++) {
            if (!cfg.graphParamEn[prm]) continue;
            uint16_t color = GRAPH_PALETTE[cfg.graphParamColor[prm]];
            int prevX = -1, prevY = -1;

            for (int i = 0; i < validPoints; i++) {
                int p = filled ? (idx + i) % count : i;
                float v = _getParamValue(buf[p], prm);
                if (v <= -50) { prevX = -1; continue; }

                int x = left + (i * gw) / (validPoints - 1);
                int y = bottom - (int)((v - minVal) / (maxVal - minVal) * gh);
                y = constrain(y, top, bottom);

                if (prevX != -1 && prevY != -1) {
                    spr.drawLine(prevX, prevY, x, y, color);
                }
                prevX = x;
                prevY = y;
            }
        }
    }


    // ===== Подсказка (крупнее) =====
    spr.setTextSize(0.55);
    spr.setTextColor(COL_DIM, COL_BG);
    spr.setTextDatum(TL_DATUM);
    spr.setCursor(6, h - 16);
    spr.print("Нажми:24ч/1ч | Двойное:параметры");
}

// ==============================================================
//  ВВОД
// ==============================================================
void graphOnRotate(int delta) {
    // Пока ничего — можно добавить масштаб
}

void graphOnShort() {
    // Открыть настройку параметров графика
    // (реализуем в ui_graph_settings.cpp)
}

void graphOnDouble() { /* выход в input_handler */ }
void graphOnLong()   { /* выход в input_handler */ }