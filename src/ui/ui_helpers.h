#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>

// ==============================================================
//  ХЕЛПЕРЫ ДЛЯ ОТРИСОВКИ UI
// ==============================================================

// Статус-строка сверху: время, WiFi, MQTT, режим, сезон, улица
void drawStatusBar(LGFX_Sprite& spr, bool wifiOk, bool mqttOk,
                   const String& timeStr, bool manual, int seasonState,
                   float outdoorTemp, bool outdoorValid);

// Строка «label — value — unit» с выравниванием по правому краю
void drawRow(LGFX_Sprite& spr, int x, int y, int w,
             const char* label, const String& value,
             const char* unit, uint16_t labelColor, uint16_t valueColor);

// Горизонтальная шкала (0..100%)
void drawBar(LGFX_Sprite& spr, int x, int y, int w, int h,
             int percent, uint16_t color);

// Подсказка внизу экрана
void drawHint(LGFX_Sprite& spr, int y, const char* text);

// Центрированная строка
void drawCenter(LGFX_Sprite& spr, int y, const char* text,
                uint16_t color, float size = 1.0f);
// Плитка: заголовок, значение, единица, подпись
void drawTile(LGFX_Sprite& spr,
              int x, int y, int w, int h,
              const char* title,
              const String& value,
              const char* unit,
              const char* subtitle,
              uint16_t titleColor,
              uint16_t valueColor,
              uint16_t subtitleColor);

void drawTileValvePump(LGFX_Sprite& spr,
                       int x, int y, int w, int h);