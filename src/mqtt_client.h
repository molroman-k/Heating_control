#pragma once
#include <Arduino.h>

void mqttBegin();
void mqttLoop();
bool mqttConnected();

void mqttPublishStatus();
void mqttPublishConfig();

bool  weatherCheck();
float getWeather();
void mqttTask(void * parameter);