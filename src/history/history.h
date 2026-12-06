#pragma once
#include <Arduino.h>
#include "config.h"
#include "state.h"

// ==============================================================
//  ТОЧКА ИСТОРИИ
// ==============================================================
struct GraphPoint {
    float outdoor;      // улица
    float supply;       // подача
    float target;       // уставка
    float room;         // комната
    float return_temp;  // обратка
    float boiler;       // подача котла
    float correction;   // коррекция комнаты
    float dhw;          // ГВС
    float valve;        // ← клапан %
};

// ==============================================================
//  API
// ==============================================================
void historyBegin();
void historyLoop();

// Очистка (при сбросе)
void historyClear();

// Геттеры
extern GraphPoint g_history24h[GRAPH_POINTS_24H];
extern int        g_historyIdx24h;
extern bool       g_historyFilled24h;

extern GraphPoint g_history1h[GRAPH_POINTS_1H];
extern int        g_historyIdx1h;
extern bool       g_historyFilled1h;