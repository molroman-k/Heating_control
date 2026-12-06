#include "sensors/sensor_manager.h"
#include "config.h"

#include <OneWire.h>
#include <DallasTemperature.h>
#include "FilteredSensor.h"   // подключаем наш класс

// ==============================================================
//  ГЛОБАЛЬНЫЕ
// ==============================================================
Sensor g_sensors[MAX_SENSORS];
int    g_sensorCount = 0;

static OneWire           oneWire(PIN_ONE_WIRE);
static DallasTemperature ds(&oneWire);
SensorManager sensors; // экземпляр, если нужен снаружи — через extern


#include <Preferences.h>


// ==============================================================
//  КЛЮЧ NVS ДЛЯ РОЛИ (макс 15 символов)
// ==============================================================
static String roleKey(const uint8_t* addr) {
    uint32_t h = 0x811C9DC5;   // FNV-1a
    for (int i = 0; i < 8; i++) {
        h ^= addr[i];
        h *= 0x01000193;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "r%08X", h);
    return String(buf);
}
// ==============================================================
//  РОЛИ ДАТЧИКОВ (сохранение/загрузка)
// ==============================================================
static void saveRoles() {
    Serial.printf("[ROLES] SAVE called, count=%d\n", g_sensorCount);
    Preferences p;
    if (!p.begin("roles", false)) {
        Serial.println("[ROLES] begin FAILED");
        return;
    }
    for (int i = 0; i < g_sensorCount; i++) {
        if (!g_sensors[i].present) continue;
        String key = roleKey(g_sensors[i].address);
        Serial.printf("[ROLES] put %s = %d\n", key.c_str(), (int)g_sensors[i].role);
        p.putUChar(key.c_str(), (uint8_t)g_sensors[i].role);
    }
    p.end();
    Serial.println("[ROLES] SAVE done");
}

static void loadRoles() {
    Serial.printf("[ROLES] LOAD called, count=%d\n", g_sensorCount);
    Preferences p;
    if (!p.begin("roles", true)) {
        Serial.println("[ROLES] begin FAILED");
        return;
    }
    for (int i = 0; i < g_sensorCount; i++) {
        if (!g_sensors[i].present) continue;
        String key = roleKey(g_sensors[i].address);
        if (p.isKey(key.c_str())) {
            g_sensors[i].role = (SensorRole)p.getUChar(key.c_str(), 0);
            Serial.printf("[ROLES] got %s = %d\n", key.c_str(), (int)g_sensors[i].role);
        } else {
            Serial.printf("[ROLES] NO KEY %s\n", key.c_str());
        }
    }
    p.end();
    Serial.println("[ROLES] LOAD done");
}

// ==============================================================
//  BEGIN
// ==============================================================
void SensorManager::begin() {
    ds.begin();
    ds.setWaitForConversion(false);   // ← неблокирующий режим
    delay(100);

    _count = ds.getDeviceCount();
    if (_count > MAX_SENSORS) _count = MAX_SENSORS;

    Serial.printf("[SENS] найдено датчиков: %d\n", _count);

    for (int i = 0; i < _count; i++) {
        if (!ds.getAddress(g_sensors[i].address, i)) {
            g_sensors[i].present = false;
            continue;
        }
        g_sensors[i].present = true;
        g_sensors[i].role    = ROLE_UNASSIGNED;
        g_sensors[i].value   = -127.0f;
        g_sensors[i].lastValidMs = 0;       // ← добавить
        g_sensors[i].errorCount  = 0;       // ← добавить
        Serial.printf("[SENS] %d: %s\n", i, addressToString(g_sensors[i].address).c_str());
    }

    g_sensorCount = _count;

    // Первое чтение
    loadRoles();

 // ===== Настройка фильтров по ролям =====
    for (int i = 0; i < g_sensorCount; i++) {
        switch (g_sensors[i].role) {
            case ROLE_OUTDOOR_LOCAL:
                // Улица: очень плавно, большая медиана
                g_sensors[i].filter = FilteredSensor(0.05f, 0.3f, 5, -127.0f);
                break;
            case ROLE_ROOM:
                // Комната: средне
                g_sensors[i].filter = FilteredSensor(0.3f, 0.8f, 3, -127.0f);
                break;
            case ROLE_SUPPLY:
                // Подача: быстро (датчик рядом с клапаном)
                g_sensors[i].filter = FilteredSensor(0.8f, 3.0f, 3, -127.0f); // ← ускорено
                break;
            case ROLE_RETURN:
            case ROLE_BOILER_SUPPLY:
                // Обратка/котёл: быстро (нужно видеть остывание/розжиг)
                g_sensors[i].filter = FilteredSensor(0.8f, 3.0f, 3, -127.0f); // ← ускорено
                break;
            case ROLE_DHW:
                // ГВС: средне (инерционнее)
                g_sensors[i].filter = FilteredSensor(0.5f, 2.0f, 3, -127.0f); // ← ускорено
                break;
            default:
                // Не назначен: по умолчанию
                g_sensors[i].filter = FilteredSensor(0.2f, 1.0f, 3, -127.0f);
                break;
        }
    }

    readAll();

    // ===== ОТЛАДКА: роли и статус после загрузки =====
    for (int i = 0; i < g_sensorCount; i++) {
    Sensor& s = g_sensors[i];
    Serial.printf("[SENS] %d: %s role=%d val=%.1f valid=%d stale=%d err=%d\n",
                  i,
                  addressToString(s.address).c_str(),
                  (int)s.role,
                  s.value,
                  s.isValid(),
                  s.isStale(),
                  s.errorCount);
    }
}

// ==============================================================
//  ОПРОС
// ==============================================================
void SensorManager::readAll() {
    if (_count == 0) return;

    ds.setWaitForConversion(true);   // временно — блокирующий
    ds.requestTemperatures();
    delay(750);
    ds.setWaitForConversion(false);  // обратно — неблокирующий

    uint32_t now = millis();

    for (int i = 0; i < _count; i++) {
        if (!g_sensors[i].present) continue;

        float raw = ds.getTempC(g_sensors[i].address);

        // ===== Обработка через фильтр =====
        float filtered = g_sensors[i].filter.process(raw);

        if (filtered > TEMP_INVALID_MIN && filtered < TEMP_INVALID_MAX) {
            g_sensors[i].value       = filtered;
            g_sensors[i].lastValidMs = now;
            g_sensors[i].errorCount  = 0;
        } else {
            // Невалидное чтение (или фильтр вернул -127)
            if (g_sensors[i].errorCount < 255) {
                g_sensors[i].errorCount++;
            }
            // Если ошибок слишком много — считаем, что связи нет
            if (g_sensors[i].errorCount >= SENSOR_ERR_MAX) {
                g_sensors[i].value = -127.0f;
            }
        }
    }
    applyRolesToRuntime();
}

// ==============================================================
//  РАЗЛОЖИТЬ ЗНАЧЕНИЯ ПО РОЛЯМ В rt
// ==============================================================
void SensorManager::applyRolesToRuntime() {
    Sensor* s;

    // Подача СО
    s = getByRole(ROLE_SUPPLY);
    rt.temp_in = (s && s->isValid()) ? s->value : -127.0f;

    // Обратка котла
    s = getByRole(ROLE_RETURN);
    rt.temp_return = (s && s->isValid()) ? s->value : -127.0f;

    // Подача котла
    s = getByRole(ROLE_BOILER_SUPPLY);
    rt.temp_boiler = (s && s->isValid()) ? s->value : -127.0f;

    // Бойлер ГВС
    s = getByRole(ROLE_DHW);
    rt.temp_dhw = (s && s->isValid()) ? s->value : -127.0f;

        // Улица (локальный)
    s = getByRole(ROLE_OUTDOOR_LOCAL);
    rt.temp_out_local = (s && s->isValid()) ? s->value : -127.0f;

    // Комната (локальный)
    s = getByRole(ROLE_ROOM);
    rt.temp_room_local = (s && s->isValid()) ? s->value : -127.0f;
}

// ==============================================================
//  LOOP
// ==============================================================
// ==============================================================
//  НЕБЛОКИРУЮЩИЙ ОПРОС В LOOP()
// ==============================================================
void SensorManager::loop() {
    if (_count == 0) return;

    unsigned long now = millis();

    switch (_tempState) {
        case TEMP_IDLE:
            // Пора запускать новое измерение?
            if (now - _lastRead >= T_SENSOR_READ) {
                ds.requestTemperatures();   // запуск без ожидания
                _tempRequestTime = now;
                _tempState = TEMP_WAITING;
            }
            break;

        case TEMP_WAITING:
            // Прошло 750 мс — читаем результат
            if (now - _tempRequestTime >= 750) {
                for (int i = 0; i < _count; i++) {
                    if (!g_sensors[i].present) continue;

                    float raw = ds.getTempC(g_sensors[i].address);

                    // ===== Обработка через фильтр =====
                    float filtered = g_sensors[i].filter.process(raw);

                    if (filtered > TEMP_INVALID_MIN && filtered < TEMP_INVALID_MAX) {
                        g_sensors[i].value       = filtered;
                        g_sensors[i].lastValidMs = now;
                        g_sensors[i].errorCount  = 0;
                    } else {
                        // Фильтр вернул -127 (датчик отключён или ошибка)
                        if (g_sensors[i].errorCount < 255) {
                            g_sensors[i].errorCount++;
                        }
                        if (g_sensors[i].errorCount >= SENSOR_ERR_MAX) {
                            g_sensors[i].value = -127.0f;
                        }
                    }
                }

                applyRolesToRuntime();

                _lastRead = now;
                _tempState = TEMP_IDLE;
            }
            break;
    }
}
// ==============================================================
//  ПОИСК
// ==============================================================
int SensorManager::findByRole(SensorRole role) const {
    for (int i = 0; i < _count; i++) {
        if (g_sensors[i].present && g_sensors[i].role == role) return i;
    }
    return -1;
}

Sensor* SensorManager::getByRole(SensorRole role) {
    int i = findByRole(role);
    return (i >= 0) ? &g_sensors[i] : nullptr;
}

float SensorManager::getValueByRole(SensorRole role) const {
    int i = findByRole(role);
    return (i >= 0) ? g_sensors[i].value : NAN;
}

int SensorManager::findByAddress(const uint8_t* addr) const {
    for (int i = 0; i < _count; i++) {
        if (!g_sensors[i].present) continue;
        bool match = true;
        for (int b = 0; b < 8; b++) {
            if (g_sensors[i].address[b] != addr[b]) { match = false; break; }
        }
        if (match) return i;
    }
    return -1;
}

// ==============================================================
//  УТИЛИТЫ
// ==============================================================
String SensorManager::addressToString(const uint8_t* addr) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X%02X%02X",
             addr[0], addr[1], addr[2], addr[3],
             addr[4], addr[5], addr[6], addr[7]);
    return String(buf);
}

void SensorManager::setRole(int index, SensorRole role) {
    if (index < 0 || index >= g_sensorCount) return;

    // Если роль уже занята другим датчиком — сбрасываем у него
    if (role != ROLE_UNASSIGNED) {
        for (int i = 0; i < g_sensorCount; i++) {
            if (i != index && g_sensors[i].role == role) {
                g_sensors[i].role = ROLE_UNASSIGNED;
            }
        }
    }

    g_sensors[index].role = role;
     // Перенастроить фильтр под новую роль
    switch (role) {
        case ROLE_OUTDOOR_LOCAL: g_sensors[index].filter = FilteredSensor(0.05f, 0.3f, 5, -127.0f); break;
        case ROLE_ROOM:          g_sensors[index].filter = FilteredSensor(0.2f, 0.8f, 3, -127.0f); break;
        case ROLE_SUPPLY:        g_sensors[index].filter = FilteredSensor(0.6f, 2.0f, 3, -127.0f); break;
        default:                 g_sensors[index].filter = FilteredSensor(0.3f, 1.0f, 3, -127.0f); break;
    }
    g_sensors[index].filter.reset();  // сбросить состояние
    saveRolesToPrefs();
    applyRolesToRuntime();   // ← добавить
}

void SensorManager::saveRolesToPrefs() {
    saveRoles();
}