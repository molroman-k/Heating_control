#include "control/control.h"
#include "control/curve.h"
#include "config.h"
#include "state.h"
#include "sensors/sensor_manager.h"

#include <PID_v1.h>

// ==============================================================
//  PID
// ==============================================================
static double _setpoint = 40, _input = 20, _output = 0;
static PID    _pid(&_input, &_output, &_setpoint,
                   cfg.Kp, cfg.Ki, cfg.Kd, DIRECT);

// ==============================================================
//  СОСТОЯНИЕ
// ==============================================================
static bool          _summerState    = false;
static unsigned long _pwmPhaseStart  = 0;
static unsigned long _lastSwitchTime = 0;

// Текущее физическое положение клапана (для 3-точечного)
static int _valvePosition = 0;   // 0..valveTravelTime (мс «открытия»)

static bool          _waxIsHot = false;          // Расплавлен ли воск
static unsigned long _lastHeatOffTime = 0;       // Когда последний раз снимали питание
static float         _warmupStartTemp = -127.0f; // Температура на старте прогрева

// ==============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ==============================================================
void controlBegin() {
    pinMode(PIN_PUMP_RELAY, OUTPUT);
    digitalWrite(PIN_PUMP_RELAY, LOW);

    pinMode(PIN_VALVE_OPEN,  OUTPUT);
    pinMode(PIN_VALVE_CLOSE, OUTPUT);
    digitalWrite(PIN_VALVE_OPEN,  LOW);
    digitalWrite(PIN_VALVE_CLOSE, LOW);

    _pid.SetMode(AUTOMATIC);
    _pid.SetOutputLimits(0, 100);
    _pid.SetSampleTime(5000);

    _pwmPhaseStart = millis();
    _lastSwitchTime = millis();
    _valvePosition = 0;
}

void controlUpdatePID() {
    _pid.SetTunings(cfg.Kp, cfg.Ki, cfg.Kd);
}

void controlSetPump(bool on) {
    digitalWrite(PIN_PUMP_RELAY, on ? HIGH : LOW);
    rt.pumpOn = on;
}

void controlSetValvePercent(int percent) {
    if (percent < 0)   percent = 0;
    if (percent > 100) percent = 100;
    
    if (cfg.valveType == VALVE_THERMAL) {
        rt.valve_power_percent = percent;   // ← для термопривода
    } else {
        int pulse = (cfg.valveTravelTime * percent) / 100;
        rt.current_pulse_ms = pulse;        // ← для 3-точечного
    }
}


// ==============================================================
//  УПРАВЛЕНИЕ ВЫХОДАМИ (с учётом инверсии)
// ==============================================================
static void _setOpenOutput(bool active) {
    bool level = cfg.valveInverted ? !active : active;
    digitalWrite(PIN_VALVE_OPEN, level ? HIGH : LOW);
}

static void _setCloseOutput(bool active) {
    bool level = cfg.valveInverted ? !active : active;
    digitalWrite(PIN_VALVE_CLOSE, level ? HIGH : LOW);
}

// ==============================================================
//  ТЕРМОЭЛЕКТРИЧЕСКИЙ (ШИМ на канал «открыть»)
// ==============================================================
// ==============================================================
//  ТЕРМОЭЛЕКТРИЧЕСКИЙ (ШИМ с защитой PTC)
// ==============================================================
static void _updateThermal() {
    int power = rt.valve_power_percent;  // 0..100 (0=закрыть, 100=открыть)
    unsigned long now = millis();        // ← вынесено в начало, чтобы использовать в прогреве

    // ===== 1. Перевод в «нагрев» (0..100) =====
    int heatPercent;
    if (!cfg.valveInverted) {
        // НЗ: 100% мощности = открыт = греть
        heatPercent = power;
    } else {
        // НО: 0% мощности = закрыт = греть
        heatPercent = 100 - power;
    }

    // ===== 2. Защита от 100% (не кипятим воск) =====
    if (heatPercent >= 100) {
        heatPercent = 95;
    }

    // ===== 3. Если греть не надо — снимаем питание =====
    if (heatPercent <= 0) {
        digitalWrite(PIN_VALVE_OPEN, LOW);   // явно LOW, без инверсии!
        digitalWrite(PIN_VALVE_CLOSE, LOW);  // второй выход всегда LOW
        if (_waxIsHot) _lastHeatOffTime = now; // ← запоминаем время выключения
        return;
    }

    // ===== 3.5. Логика прогрева воска =====
    // Проверка: остыл ли воск?
    if (_waxIsHot) {
        if (now - _lastHeatOffTime > (unsigned long)cfg.tVTClose) {
            _waxIsHot = false;
            Serial.println("[VALVE] Воск застыл (переход в COLD)");
        }
    }

    // ===== 4. Период ШИМ =====
    unsigned long period = cfg.valveTravelTime;
    unsigned long onTime;

    if (!_waxIsHot) {
        // ===== РЕЖИМ ПРОГРЕВА (COLD) =====
        
        // Запоминаем температуру при старте прогрева
        if (_warmupStartTemp < -50.0f) {
            _warmupStartTemp = rt.temp_in;
            Serial.printf("[VALVE] Старт прогрева. T=%.1f\n", _warmupStartTemp);
        }
        
        // Проверяем, не начала ли расти температура (адаптивный выход)
        bool tempRising = (rt.temp_in - _warmupStartTemp > 0.3f);
        
        if (tempRising) {
            // Температура растёт — воск расплавился, прерываем прогрев
            _waxIsHot = true;
            _warmupStartTemp = -127.0f;
            Serial.println("[VALVE] Прогрев прерван (T выросла). HOT");
            onTime = (heatPercent * period) / 100;
        } else {
            // Греем полное время tStartDelay (но не больше периода)
            onTime = cfg.tVTStartDelay;
            if (onTime > period) onTime = period;
        }
    } else {
        // ===== РАБОЧИЙ РЕЖИМ (HOT) =====
        onTime = (heatPercent * period) / 100;
    }

    // ===== 5. Защита от коротких импульсов =====
    if (onTime < (unsigned long)cfg.minPulseTime) {
        onTime = cfg.minPulseTime;
        if (onTime > period) onTime = period;
    }

    // ===== 6. Защита от длинных импульсов =====
    if (cfg.maxPulseTime > 0 && onTime > (unsigned long)cfg.maxPulseTime) {
        onTime = cfg.maxPulseTime;
    }

    // ===== 7. Генерация ШИМ =====
    unsigned long elapsed = (now - _pwmPhaseStart) % period;
    bool active = (elapsed < onTime);

    // ===== 8. Выход =====
    // Для термопривода инверсия НЕ применяется к пину!
    // Мы уже учли её в heatPercent.
    digitalWrite(PIN_VALVE_OPEN, active ? HIGH : LOW);
    digitalWrite(PIN_VALVE_CLOSE, LOW);   // второй выход всегда выключен

    // Запоминаем время, когда питание было снято (для отслеживания остывания)
    if (!active && _waxIsHot) {
        _lastHeatOffTime = now;
    }
}

// ==============================================================
//  3-ТОЧЕЧНЫЙ (две фазы)
// ==============================================================
static void _update3Point() {
    // Целевая позиция
    int target = rt.current_pulse_ms;
    int maxPulse = (cfg.maxPulseTime == 0) ? cfg.valveTravelTime : cfg.maxPulseTime;
    if (target > maxPulse) target = maxPulse;
    if (target < cfg.minPulseTime) target = 0;

    // Защита от частых переключений
    unsigned long now = millis();
    if (now - _lastSwitchTime < (unsigned long)(cfg.minSwitchInterval * 1000)) {
        // Ещё рано — удерживаем текущее состояние
        return;
    }

    int diff = target - _valvePosition;

    if (diff > 0) {
        // Открываем
        _setOpenOutput(true);
        _setCloseOutput(false);
        delay(min(diff, 500));   // шаг 0.5 сек — чтобы не блокировать loop
        _valvePosition += min(diff, 500);
        _lastSwitchTime = millis();
    } else if (diff < 0) {
        // Закрываем
        _setOpenOutput(false);
        _setCloseOutput(true);
        delay(min(-diff, 500));
        _valvePosition -= min(-diff, 500);
        _lastSwitchTime = millis();
    } else {
        // На месте
        _setOpenOutput(false);
        _setCloseOutput(false);
    }
}

// ==============================================================
//  ОБНОВЛЕНИЕ КЛАПАНА
// ==============================================================
static void _updateValve() {
    if (cfg.valveType == VALVE_THERMAL) {
        _updateThermal();
    } else {
        _update3Point();
    }
}

// ==============================================================
//  СЕЗОНЫ
// ==============================================================
static void _updateSeason() {
    SeasonMode m = (SeasonMode)cfg.seasonMode;

    if (m == AUTO_SEASON) {
        if (rt.temp_out > cfg.summerTempHigh)      _summerState = true;
        else if (rt.temp_out < cfg.summerTempLow)  _summerState = false;
    } else if (m == SUMMER_FORCED) {
        _summerState = true;
    } else {
        _summerState = false;
    }

    rt.summerState = _summerState;
      // ===== В РУЧНОМ РЕЖИМЕ СЕЗОН НЕ УПРАВЛЯЕТ НАСОСОМ =====
    if (cfg.manual_mode) {
        return;   // ← ДОБАВИТЬ: выходим, не трогаем насос/клапан
    }

    if (_summerState) {
        digitalWrite(PIN_PUMP_RELAY, LOW);
        rt.pumpOn = false;
        rt.current_pulse_ms = 0;
        rt.valve_power_percent = 0;   // ← ДОБАВИТЬ
    } else if (!cfg.manual_mode) {
        digitalWrite(PIN_PUMP_RELAY, HIGH);
        rt.pumpOn = true;
    }
}

// ==============================================================
//  ВЫБОР ИСТОЧНИКА УЛИЧНОЙ ТЕМПЕРАТУРЫ
// ==============================================================
static void _updateOutdoorTemp() {
    Sensor* sLocal = sensors.getByRole(ROLE_OUTDOOR_LOCAL);
    bool localValid = (sLocal && sLocal->isValid());

    bool valid = false;

    if (cfg.outdoorSource == OUTDOOR_PRIORITY_LOCAL) {
        // Локальный → интернет
        if (localValid) {
            rt.temp_out = rt.temp_out_local;
            rt.outdoorSourceActive = 0;
            valid = true;
        } else if (rt.weatherValid) {
            rt.outdoorSourceActive = 1;
            valid = true;
        }
    } else {  // OUTDOOR_PRIORITY_INTERNET
        // Интернет → локальный
        if (rt.weatherValid) {
            rt.outdoorSourceActive = 1;
            valid = true;
        } else if (localValid) {
            rt.temp_out = rt.temp_out_local;
            rt.outdoorSourceActive = 0;
            valid = true;
        }
    }

    if (!valid) {
        rt.outdoorSourceActive = 2;
    }
    rt.outdoorValid = valid;
}

static void _updateRoomTemp() {
    bool localValid  = (rt.temp_room_local  > -50);
    bool remoteValid = (rt.temp_room_remote > -50);

    bool valid = false;

    if (cfg.roomSource == ROOM_PRIORITY_LOCAL) {
        if (localValid) {
            rt.temp_room = rt.temp_room_local;
            rt.roomSourceActive = 0;
            valid = true;
        } else if (remoteValid) {
            rt.temp_room = rt.temp_room_remote;
            rt.roomSourceActive = 1;
            valid = true;
        }
    } else {  // ROOM_PRIORITY_REMOTE
        if (remoteValid) {
            rt.temp_room = rt.temp_room_remote;
            rt.roomSourceActive = 1;
            valid = true;
        } else if (localValid) {
            rt.temp_room = rt.temp_room_local;
            rt.roomSourceActive = 0;
            valid = true;
        }
    }

    if (!valid) {
        rt.temp_room = -127.0f;
        rt.roomSourceActive = 2;
    }
}
// ==============================================================
//  ЗАЩИТА ПО ОБРАТКЕ КОТЛА
// ==============================================================
static bool _returnProtect() {
    // Если защита выключена — не срабатывает
    if (!cfg.returnProtectEn) return false;

    // Если датчик обратки не назначен или невалиден — не срабатывает
    Sensor* s = sensors.getByRole(ROLE_RETURN);
    if (!s || !s->isValid()) return false;

    float retTemp = s->value;

    // Гистерезис: 
    // Если защита уже сработала — снимаем только при +3°C
    // Если не сработала — включаем при < minReturnTemp

    if (rt.returnProtectActive) {
        // Защита активна — снимаем при temp >= min + гистерезис
        if (retTemp >= cfg.minReturnTemp + RETURN_TEMP_HYST) {
            Serial.printf("[PROT] Снята: обратка %.1f >= %.1f\n",
                          retTemp, cfg.minReturnTemp + RETURN_TEMP_HYST);
            return false;
        }
        return true;   // остаёмся в защите
    } else {
        // Защита не активна — включаем при temp < min
        if (retTemp < cfg.minReturnTemp) {
            Serial.printf("[PROT] Сработала: обратка %.1f < %.1f\n",
                          retTemp, cfg.minReturnTemp);
            return true;
        }
        return false;
    }
}

// ==============================================================
//  ОСНОВНОЙ ЦИКЛ
// ==============================================================
void controlLoop() {
    // ===== Выбор источников =====
    _updateOutdoorTemp();
    _updateRoomTemp();

    // ===== Сезоны =====
    _updateSeason();

    // ===== Ручной или лето =====
    if (cfg.manual_mode || _summerState) {
        _updateValve();
        return;
    }

    // ===== ЗАЩИТА ПО ОБРАТКЕ =====
    bool protect = _returnProtect();
    rt.returnProtectActive = protect;

    if (protect) {
        // Клапан закрыт, насос выключен
        rt.current_pulse_ms = 0;
        rt.valve_power_percent = 0;   // ← ДОБАВИТЬ
        digitalWrite(PIN_PUMP_RELAY, LOW);
        rt.pumpOn = false;
        _updateValve();
        return;
    }

    // ===== Цель по кривой =====
    if (rt.outdoorValid) {
        rt.target_supply = calcTarget(rt.temp_out);
    } else {
        rt.target_supply = cfg.fallbackTemp;
    }

    // Коррекция по комнате
    rt.roomCorrectionApplied = 0.0f;   // сброс по умолчанию

    if (cfg.roomCorrectEn && rt.temp_room > -50) {
        float delta = cfg.roomSetpoint - rt.temp_room;
        if (fabs(delta) > cfg.roomDeadband) {
            float corr = delta * cfg.roomCorrection;
            if (corr >  cfg.roomMaxCorrect) corr =  cfg.roomMaxCorrect;
            if (corr < -cfg.roomMaxCorrect) corr = -cfg.roomMaxCorrect;
            rt.target_supply += corr;
            rt.roomCorrectionApplied = corr;   // ← запоминаем
        }
    }

    // ===== PID =====
    _setpoint = rt.target_supply;
    _input    = rt.temp_in;

    _pid.Compute();

    if (cfg.valveType == VALVE_THERMAL) {
        // Для термопривода: выход ПИД (0-100) — это мощность нагрева
        rt.valve_power_percent = (int)_output;
    } else {
        // Для 3-точечного: выход ПИД (0-100) — это целевая позиция (время)
        rt.current_pulse_ms = (int)(_output * cfg.valveTravelTime / 100.0);
    }

    // ===== Клапан =====
    _updateValve();
}
// ==============================================================
//  РУЧНОЕ УПРАВЛЕНИЕ
// ==============================================================
void setValvePulse(int ms) {
    if (ms < 0) ms = 0;
    if (ms > cfg.valveTravelTime) ms = cfg.valveTravelTime;
    
    if (cfg.valveType == VALVE_THERMAL) {
        // Для термопривода: переводим время в проценты
        rt.valve_power_percent = (ms * 100) / cfg.valveTravelTime;
    } else {
        rt.current_pulse_ms = ms;
    }
}

void setPump(bool on) {
    digitalWrite(PIN_PUMP_RELAY, on ? HIGH : LOW);
    rt.pumpOn = on;
}