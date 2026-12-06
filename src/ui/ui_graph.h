#pragma once
#include <LovyanGFX.hpp>

void drawGraphScreen(LGFX_Sprite& spr);
void graphReset();
void graphOnRotate(int delta);
void graphOnShort();
void graphOnDouble();
void graphOnLong();
int  graphGetSelected();