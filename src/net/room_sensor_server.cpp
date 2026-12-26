#include "net/room_sensor_server.h"
#include "config.h"
#include "state.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

static WebServer _srv(80);
static bool _srvStarted = false;

// Обработчик /sensor?t=235&h=40&b=85
static void _handleSensor() {
    if (_srv.hasArg("t")) {
        float raw = _srv.arg("t").toFloat();
        // OpenBeken SHT3X шлёт *10 (235 = 23.5°C)
        float t = (raw > 100.0f) ? (raw / 10.0f) : raw;
        if (t > TEMP_INVALID_MIN && t < TEMP_INVALID_MAX) {
            rt.temp_room_remote = t;
            rt.lastRoomRemoteMs = millis();
        }
    }
    if (_srv.hasArg("h")) {
        rt.room_hum_remote = _srv.arg("h").toFloat();
    }
    if (_srv.hasArg("b")) {
        rt.room_battery_remote = _srv.arg("b").toFloat();
    }

    _srv.send(200, "text/plain", "OK");

    Serial.printf("[ROOM-WIFI] T=%.2f H=%.1f B=%.1f\n",
                  rt.temp_room_remote, rt.room_hum_remote, rt.room_battery_remote);
}

void roomSensorBegin() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[ROOM-WIFI] Wi-Fi нет, сервер не запущен");
        return;
    }
    if (_srvStarted) return;  // уже запущен

    if (MDNS.begin("heating")) {
        MDNS.addService("http", "tcp", 80);
        Serial.println("[ROOM-WIFI] mDNS: http://heating.local");
    }
    _srv.on("/sensor", _handleSensor);
    _srv.begin();
    _srvStarted = true;
    Serial.println("[ROOM-WIFI] Веб-сервер запущен (порт 80)");
}

void roomSensorLoop() {
    // Если Wi-Fi есть, а сервер не запущен — запускаем
    if (!_srvStarted && WiFi.status() == WL_CONNECTED) {
        roomSensorBegin();
    }

    // Если Wi-Fi нет — не трогаем сервер
    if (WiFi.status() != WL_CONNECTED) return;

    _srv.handleClient();
}