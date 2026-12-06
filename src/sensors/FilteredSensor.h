// FilteredSensor.h
#pragma once
#include <Arduino.h>
#include <math.h>

class FilteredSensor {
public:
    // alpha      — коэффициент сглаживания (0..1). Меньше = плавнее.
    // maxDelta   — макс. допустимый скачок за замер (защита от выбросов).
    // medianSize — размер окна медианы (3 или 5). 0 = отключить.
    // invalidVal — значение для отключенного датчика (обычно -127.0f).
    FilteredSensor(float alpha = 0.2f, float maxDelta = 1.0f, int medianSize = 3, float invalidVal = -127.0f)
        : _alpha(alpha), _maxDelta(maxDelta), _medianSize(constrain(medianSize, 0, 5)), _invalidVal(invalidVal) {
        for (int i = 0; i < 5; i++) _medianBuf[i] = 0.0f;
        _medianIdx = 0;
        _medianCount = 0;
    }

    // Основной метод обработки
    float process(float rawValue) {
        // 1. Проверка на полное отключение
        if (rawValue <= _invalidVal || rawValue > 150.0f) {
            _isValid = false;
            _filtered = _invalidVal;
            return _invalidVal;
        }

        // 2. Первое валидное значение
        if (!_isValid) {
            _isValid = true;
            _filtered = rawValue;
            _resetMedian(rawValue);
            return _filtered;
        }

        // 3. Медианный фильтр
        float medianValue = rawValue;
        if (_medianSize > 0) {
            medianValue = _updateMedian(rawValue);
        }

        // 4. Защита от резких скачков (если медиана не справилась)
        if (fabs(medianValue - _filtered) > _maxDelta) {
            return _filtered; // Игнорируем
        }

        // 5. Экспоненциальное сглаживание
        _filtered = _alpha * medianValue + (1.0f - _alpha) * _filtered;
        return _filtered;
    }

    bool isValid() const { return _isValid; }
    float value() const { return _filtered; }

    void reset() {
        _isValid = false;
        _filtered = _invalidVal;
        _medianIdx = 0;
        _medianCount = 0;
    }

private:
    void _resetMedian(float val) {
        if (_medianSize > 0) {
            for (int i = 0; i < _medianSize; i++) _medianBuf[i] = val;
            _medianIdx = 0;
            _medianCount = _medianSize;
        }
    }

    float _updateMedian(float val) {
        _medianBuf[_medianIdx] = val;
        _medianIdx = (_medianIdx + 1) % _medianSize;
        if (_medianCount < _medianSize) _medianCount++;

        // Копируем для сортировки
        float temp[5];
        for (int i = 0; i < _medianCount; i++) temp[i] = _medianBuf[i];
        
        // Сортировка вставками
        for (int i = 1; i < _medianCount; i++) {
            float key = temp[i];
            int j = i - 1;
            while (j >= 0 && temp[j] > key) {
                temp[j + 1] = temp[j];
                j--;
            }
            temp[j + 1] = key;
        }
        
        return temp[_medianCount / 2];
    }

    float _alpha;
    float _maxDelta;
    int   _medianSize;
    float _invalidVal;

    float _filtered = 0.0f;
    bool _isValid = false;
    
    float _medianBuf[5];
    int _medianIdx = 0;
    int _medianCount = 0;
};