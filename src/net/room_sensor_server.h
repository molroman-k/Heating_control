#pragma once
#include <Arduino.h>

// Инициализация (вызывается в setup() после Wi-Fi)
void roomSensorBegin();

// Периодический вызов (в loop())
void roomSensorLoop();