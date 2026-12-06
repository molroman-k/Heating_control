#include "control/curve.h"
#include "config.h"

// ==============================================================
//  ПРЕСЕТЫ (фиксированные)
// ==============================================================
static const CurvePoint PRESETS[CURVE_PRESET_COUNT][CURVE_POINTS] = {
    // Экстремальный
    {{-35, 80}, {-20, 68}, {-5, 57}, {10, 44}},
    // Стандарт
    {{-35, 75}, {-20, 65}, {-5, 50}, {10, 40}},
    // Экономичный
    {{-35, 70}, {-20, 60}, {-5, 45}, {10, 38}},
    // Мягкий
    {{-35, 65}, {-20, 58}, {0, 50},  {10, 35}}
};

// ==============================================================
//  АКТИВНАЯ КРИВАЯ
// ==============================================================
const CurvePoint* getActiveCurve() {
    if (cfg.curveType == CURVE_CUSTOM) {
        return cfg.curve;
    }
    if (cfg.curveType >= 0 && cfg.curveType < CURVE_PRESET_COUNT) {
        return PRESETS[cfg.curveType];
    }
    return cfg.curve;
}

// ==============================================================
//  РАСЧЁТ ЦЕЛЕВОЙ ПОДАЧИ
// ==============================================================
float calcTarget(float outdoor) {
    const CurvePoint* c = getActiveCurve();

    if (outdoor <= c[0].outdoor)                return c[0].supply;
    if (outdoor >= c[CURVE_POINTS-1].outdoor)   return c[CURVE_POINTS-1].supply;

    for (int i = 0; i < CURVE_POINTS - 1; i++) {
        if (outdoor >= c[i].outdoor && outdoor <= c[i+1].outdoor) {
            float t1 = c[i].outdoor, t2 = c[i+1].outdoor;
            float v1 = c[i].supply,  v2 = c[i+1].supply;
            if (t2 == t1) return v1;
            return v1 + (v2 - v1) * (outdoor - t1) / (t2 - t1);
        }
    }
    return 40.0;
}

// ==============================================================
//  ПРАВКА ПОЛЬЗОВАТЕЛЬСКОЙ ТОЧКИ
// ==============================================================
void setCustomPoint(int idx, float outdoor, float supply) {
    if (idx < 0 || idx >= CURVE_POINTS) return;
    cfg.curve[idx].outdoor = outdoor;
    cfg.curve[idx].supply  = supply;
    cfg.curveType = CURVE_CUSTOM;
}

// ==============================================================
//  ВЫБОР ПРЕСЕТА
// ==============================================================
void applyPreset(int curveType) {
    if (curveType < 0 || curveType > CURVE_CUSTOM) return;
    cfg.curveType = curveType;
}