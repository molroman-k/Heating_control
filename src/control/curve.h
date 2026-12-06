#pragma once
#include <Arduino.h>
#include "state.h"

// Расчёт целевой подачи по кривой
float calcTarget(float outdoor);

// Получить активный набор точек
const CurvePoint* getActiveCurve();

// Правка пользовательской точки
void setCustomPoint(int idx, float outdoor, float supply);

// Выбор пресета
void applyPreset(int curveType);