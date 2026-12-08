#include "control/control.h"
#include "control/curve.h"
#include "config.h"
#include "state.h"
#include "sensors/sensor_manager.h"

//#include <PID_v1.h>
#include <PID_v1_bc.h>

// ==============================================================
//  PID
// ==============================================================
static double _setpoint = 40, _input = 20, _output = 0;
static PID    _pid(&_input, &_output, &_setpoint,
                   cfg.Kp, cfg.Ki, cfg.Kd, DIRECT);

// 🔴 МАСТЕР-ПИД (по комнате)
static double _roomSetpoint = 22, _roomInput = 22, _roomOutput = 0;
static PID    _roomPid(&_roomInput, &_roomOutput, &_roomSetpoint,
                       cfg.roomKp, cfg.roomKi, cfg.roomKd, DIRECT);

// ==============================================================
//  СОСТОЯНИЕ
// ==============================================================
static bool          _summerState    = false;
static unsigned long _pwmPhaseStart  = 0;
static unsigned long _lastSwitchTime = 0;
static float frozenCorrection = 0.0f; // «Замороженная» коррекция мастер-ПИД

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
    _pid.SetOutputLimits(0, 15);
    _pid.SetSampleTime(5000);

    // 🔴 Инициализация мастер-ПИД
    _roomPid.SetMode(AUTOMATIC);
    _roomPid.SetOutputLimits(-cfg.roomMaxCorr, cfg.roomMaxCorr);
    _roomPid.SetSampleTime(30000); // 30 секунд — медленный контур!


    _pwmPhaseStart = millis();
    _lastSwitchTime = millis();
    _valvePosition = 0;
}

static void _resetPIDIntegral() {
    _output = 0; // ← принудительно обнуляем выход
    _pid.SetMode(MANUAL);
    _pid.SetMode(AUTOMATIC);
    _roomPid.SetMode(MANUAL);
    _roomPid.SetMode(AUTOMATIC);
    Serial.println("[PID] Интеграл сброшен");
}


void controlUpdatePID() {
    _pid.SetTunings(cfg.Kp, cfg.Ki, cfg.Kd);
    _roomPid.SetTunings(cfg.roomKp, cfg.roomKi, cfg.roomKd);
    _roomPid.SetOutputLimits(-cfg.roomMaxCorr, cfg.roomMaxCorr);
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
//  ТЕРМОЭЛЕКТРИЧЕСКИЙ (ШИМ с защитой PTC)
// ==============================================================
static void _updateThermal() {
    float power = rt.valve_power_percent;

    // Перевод в «нагрев» (НЗ/НО)
     float heatPercent;
    if (!cfg.valveInverted) {
        heatPercent = power;          // НЗ
    } else {
        heatPercent = 100 - power;    // НО
    }

    // Защита от 100% (не кипятим воск)
    if (heatPercent >= 100) {
        heatPercent = 95;
    }

    // Снятие питания
    if (heatPercent <= 0) {
        digitalWrite(PIN_VALVE_OPEN, LOW);
        digitalWrite(PIN_VALVE_CLOSE, LOW);
        return;
    }

    // Расчёт ШИМ
    unsigned long period = cfg.valveTravelTime;
    unsigned long now = millis();
    unsigned long onTime = (unsigned long)((heatPercent * (float)period) / 100.0f); 

    if (onTime < (unsigned long)cfg.minPulseTime) {
        onTime = cfg.minPulseTime;
        if (onTime > period) onTime = period;
    }
    if (cfg.maxPulseTime > 0 && onTime > (unsigned long)cfg.maxPulseTime) {
        onTime = cfg.maxPulseTime;
    }

    unsigned long elapsed = (now - _pwmPhaseStart) % period;
    bool active = (elapsed < onTime);

    digitalWrite(PIN_VALVE_OPEN, active ? HIGH : LOW);
    digitalWrite(PIN_VALVE_CLOSE, LOW);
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
    static bool wasManualOrSummer = false;

    if (cfg.manual_mode || _summerState) {
        if (!wasManualOrSummer) {
            _resetPIDIntegral();
             frozenCorrection = 0.0f; // ← СБРОС ЗАМОРОЗКИ
            wasManualOrSummer = true;
        }
        _updateValve();
        return;
    } else {
        wasManualOrSummer = false;
    }


   // ===== ЗАЩИТА ПО ОБРАТКЕ =====
    bool protect = _returnProtect();
    rt.returnProtectActive = protect;

    static bool wasProtect = false;

    if (protect) {
        if (!wasProtect) {
            _resetPIDIntegral();
             frozenCorrection = 0.0f; // ← СБРОС ЗАМОРОЗКИ
            wasProtect = true;
        }
        // Клапан закрыт, насос выключен
        rt.current_pulse_ms = 0;
        rt.valve_power_percent = 0;
        digitalWrite(PIN_PUMP_RELAY, LOW);
        rt.pumpOn = false;
        _updateValve();
        return;
    } else {
        wasProtect = false;
    }

    // ===== Цель по кривой =====
    if (rt.outdoorValid) {
        rt.target_supply = calcTarget(rt.temp_out);
    } else {
        rt.target_supply = cfg.fallbackTemp;
    }

       // ===== КАСКАДНЫЙ РЕГУЛЯТОР (МАСТЕР-ПИД) =====
    rt.roomCorrectionApplied = 0.0f;

    static bool wasRoomValid = false;
    bool roomValid = (cfg.roomCorrectEn && rt.temp_room > -50);

    if (!roomValid) {
        if (wasRoomValid) {
            // Датчик пропал или коррекция выключена — сбрасываем мастер-ПИД
            _roomPid.SetMode(MANUAL);
            _roomPid.SetMode(AUTOMATIC);
            frozenCorrection = 0.0f; // ← СБРАСЫВАЕМ ЗАМОРОЗКУ
            Serial.println("[CASCADE] Датчик комнаты пропал, мастер-ПИД сброшен");
            wasRoomValid = false;
        }
    } else {
        wasRoomValid = true;
        _roomSetpoint = cfg.roomSetpoint;
        _roomInput = rt.temp_room;
        
        float error = _roomSetpoint - _roomInput;
        
        if (fabs(error) > cfg.roomDeadband) {
            // Ошибка большая — корректируем и обновляем «заморозку»
            _roomPid.Compute();
            frozenCorrection = _roomOutput; // ← ЗАПОМИНАЕМ
            rt.roomCorrectionApplied = _roomOutput;
        } else {
            // Мёртвая зона: используем «замороженную» коррекцию
            rt.roomCorrectionApplied = frozenCorrection;
        }
        
        // Прибавляем коррекцию (замороженную или новую) к уставке
        rt.target_supply += rt.roomCorrectionApplied;
    }

    // 🔴 ЗАЩИТА ОТ НЕРЕАЛЬНОЙ УСТАВКИ
    rt.target_supply = constrain(rt.target_supply, 20.0f, 80.0f);


    // ===== PID =====
    _setpoint = rt.target_supply;
    _input    = rt.temp_in;

    _pid.Compute();

    if (cfg.valveType == VALVE_THERMAL) {
        // Для термопривода: выход ПИД (0-100) — это мощность нагрева
        rt.valve_power_percent = _output; // ← без (int), сохраняем десятые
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
        rt.valve_power_percent = (float)(ms * 100) / (float)cfg.valveTravelTime;
    } else {
        rt.current_pulse_ms = ms;
    }
}

void setPump(bool on) {
    digitalWrite(PIN_PUMP_RELAY, on ? HIGH : LOW);
    rt.pumpOn = on;
}