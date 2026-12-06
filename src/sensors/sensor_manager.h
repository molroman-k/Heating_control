#pragma once
#include <Arduino.h>
#include "state.h"

class SensorManager {
public:
    // Назначить роль датчику по индексу (с автосбросом конфликта)
    void setRole(int index, SensorRole role);
    
    void applyRolesToRuntime();
    
    // Сохранить все роли в Preferences
    void saveRolesToPrefs();


    // Инициализация шины, поиск датчиков
    void begin();

    // Периодический опрос (вызывать в loop)
    void loop();

    // Принудительно опросить все датчики
    void readAll();

    // Получить датчик по роли (nullptr, если нет)
    Sensor* getByRole(SensorRole role);

    // Получить индекс датчика по роли (-1, если нет)
    int findByRole(SensorRole role) const;

    // Получить значение по роли (NAN, если нет)
    float getValueByRole(SensorRole role) const;

    // Найти датчик по адресу (индекс или -1)
    int findByAddress(const uint8_t* addr) const;

    // Человекочитаемая строка адреса
    static String addressToString(const uint8_t* addr);

    int count() const { return _count; }
    Sensor* at(int i) { return (i >= 0 && i < _count) ? &g_sensors[i] : nullptr; }

private:
    int _count = 0;
    unsigned long _lastRead = 0;
    // Неблокирующий опрос
    enum TempState { TEMP_IDLE, TEMP_WAITING };
    TempState _tempState = TEMP_IDLE;
    unsigned long _tempRequestTime = 0;
};
// Глобальный экземпляр для использования в main.cpp
extern SensorManager sensors;