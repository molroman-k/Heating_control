#pragma once
#include <LovyanGFX.hpp>

void drawSensorRolesScreen(LGFX_Sprite& spr);

void sensorRolesReset();
int  sensorRolesGetSelected();

void sensorRolesOnRotate(int delta);
void sensorRolesOnShort();
void sensorRolesOnDouble();
void sensorRolesOnLong();