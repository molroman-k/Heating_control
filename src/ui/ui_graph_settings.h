#pragma once
#include <LovyanGFX.hpp>

void drawGraphSettingsScreen(LGFX_Sprite& spr);

void graphSettingsReset();
void graphSettingsOnRotate(int delta);
void graphSettingsOnShort();
void graphSettingsOnDouble();
void graphSettingsOnLong();

int graphSettingsGetSelected();