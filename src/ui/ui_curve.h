#pragma once
#include <LovyanGFX.hpp>

void drawCurvePointsScreen(LGFX_Sprite& spr);

void curvePointsReset();

void curvePointsOnRotate(int delta);
void curvePointsOnShort();
void curvePointsOnDouble();
void curvePointsOnLong();
int curvePointsLevel();
int curvePointsSelected();
int curvePointsField();