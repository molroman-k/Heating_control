#pragma once
#include <Arduino.h>
#include "ui/screen.h"

enum ButtonEvent : uint8_t {
    BEV_NONE = 0,
    BEV_SHORT,
    BEV_LONG,
    BEV_DOUBLE
};

// ===== Выбор режима Wi-Fi при старте =====
enum WifiChoice : uint8_t {
    WIFI_CHOICE_NONE = 0,
    WIFI_CHOICE_OFFLINE,
    WIFI_CHOICE_PORTAL
};

void inputBegin();
void inputLoop();
// hasSaved = true → сеть есть, но не подключились
//            false → сохранённой сети нет
WifiChoice inputWaitWifiChoice(bool hasSaved, uint32_t timeoutMs = 0);

Screen currentScreen();
void   setScreen(Screen s);