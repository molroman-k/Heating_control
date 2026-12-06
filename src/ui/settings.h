#pragma once
#include <LovyanGFX.hpp>
#include "ui/menu.h"

// Экран настроек
void drawSettingsScreen(LGFX_Sprite& spr);

// Обработка ввода
void settingsOnRotate(int delta);
void settingsOnShort();
void settingsOnDouble();
void settingsOnLong();

// Внутреннее состояние — доступ к Menu для input_handler
Menu& settingsMenu();