#pragma once

enum Screen {
    SCREEN_MAIN,
    SCREEN_SENSORS,
    SCREEN_GRAPH,
    SCREEN_GRAPH_SETTINGS,
    SCREEN_SETTINGS,
    SCREEN_SENSOR_ROLES,
    SCREEN_CURVE_POINTS,
    SCREEN_TEXT_INPUT
};

Screen screenNext(Screen s);

extern Screen g_pendingScreen;