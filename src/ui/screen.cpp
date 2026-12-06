#include "ui/screen.h"

Screen g_pendingScreen = SCREEN_MAIN;

Screen screenNext(Screen s) {
    switch (s) {
        case SCREEN_MAIN:         return SCREEN_GRAPH;
        case SCREEN_GRAPH:        return SCREEN_SENSORS;
        case SCREEN_GRAPH_SETTINGS: return SCREEN_GRAPH;
        case SCREEN_SENSORS:      return SCREEN_GRAPH;
        case SCREEN_SETTINGS:     return SCREEN_MAIN;
        case SCREEN_SENSOR_ROLES: return SCREEN_SETTINGS;
        case SCREEN_CURVE_POINTS: return SCREEN_SETTINGS;
        case SCREEN_TEXT_INPUT: return SCREEN_SETTINGS;
    }
    return SCREEN_MAIN;
}