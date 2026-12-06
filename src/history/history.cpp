#include "history/history.h"
#include "config.h"
#include "state.h"

// ==============================================================
//  БУФЕРЫ
// ==============================================================
GraphPoint g_history24h[GRAPH_POINTS_24H];
int        g_historyIdx24h    = 0;
bool       g_historyFilled24h = false;

GraphPoint g_history1h[GRAPH_POINTS_1H];
int        g_historyIdx1h    = 0;
bool       g_historyFilled1h = false;

// ==============================================================
//  ТАЙМЕРЫ
// ==============================================================
static unsigned long _last24h = 0;
static unsigned long _last1h  = 0;

// ==============================================================
//  СОХРАНИТЬ ТОЧКУ
// ==============================================================
static void _savePoint(GraphPoint* buf, int size,
                       int& idx, bool& filled,
                       float out, float sup, float tgt, float rm,
                       float ret, float blr, float corr, float dhw, float vlv) {
    buf[idx].outdoor     = out;
    buf[idx].supply      = sup;
    buf[idx].target      = tgt;
    buf[idx].room        = rm;
    buf[idx].return_temp = ret;
    buf[idx].boiler      = blr;
    buf[idx].correction  = corr;
    buf[idx].dhw         = dhw;
    buf[idx].valve       = vlv;

    idx++;
    if (idx >= size) {
        idx = 0;
        filled = true;
    }
}

// ==============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ==============================================================
void historyBegin() {
    historyClear();
    _last24h = millis();
    _last1h  = millis();

    // Сохраняем первую точку сразу
    float out  = rt.temp_out;
    float sup  = rt.temp_in;
    float tgt  = rt.target_supply;
    float rm   = rt.temp_room;
    float ret  = rt.temp_return;
    float blr  = rt.temp_boiler;
    float corr = rt.roomCorrectionApplied;
    float dhw  = rt.temp_dhw;
    float vlv = (float)map(rt.current_pulse_ms, 0, cfg.valveTravelTime, 0, 100);

    _savePoint(g_history24h, GRAPH_POINTS_24H,
               g_historyIdx24h, g_historyFilled24h,
               out, sup, tgt, rm, ret, blr, corr, dhw, vlv);
    _savePoint(g_history1h, GRAPH_POINTS_1H,
               g_historyIdx1h, g_historyFilled1h,
               out, sup, tgt, rm, ret, blr, corr, dhw, vlv);
}

// ==============================================================
//  ОЧИСТКА
// ==============================================================
void historyClear() {
    memset(g_history24h, 0, sizeof(g_history24h));
    memset(g_history1h,  0, sizeof(g_history1h));
    g_historyIdx24h    = 0;
    g_historyFilled24h = false;
    g_historyIdx1h     = 0;
    g_historyFilled1h  = false;
}

// ==============================================================
//  LOOP
// ==============================================================
void historyLoop() {
    unsigned long now = millis();

    // Данные для точки
    float out  = rt.temp_out;
    float sup  = rt.temp_in;
    float tgt  = rt.target_supply;
    float rm   = rt.temp_room;
    float ret  = rt.temp_return;
    float blr  = rt.temp_boiler;
    float corr = rt.roomCorrectionApplied;
    float dhw  = rt.temp_dhw;
    float vlv = (cfg.valveType == VALVE_THERMAL)
            ? (float)rt.valve_power_percent
            : (float)map(rt.current_pulse_ms, 0, cfg.valveTravelTime, 0, 100);

    // ===== 24 часа =====
    if (now - _last24h >= GRAPH_INT_24H) {
        _last24h = now;
        _savePoint(g_history24h, GRAPH_POINTS_24H,
                   g_historyIdx24h, g_historyFilled24h,
                   out, sup, tgt, rm, ret, blr, corr, dhw,vlv);
    }

    // ===== 1 час =====
    if (now - _last1h >= GRAPH_INT_1H) {
        _last1h = now;
        _savePoint(g_history1h, GRAPH_POINTS_1H,
                   g_historyIdx1h, g_historyFilled1h,
                   out, sup, tgt, rm, ret, blr, corr, dhw, vlv);
    }
}