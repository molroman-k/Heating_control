#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>

// Callback при сохранении
typedef void (*TextInputSaveCb)(const String& value);

// Открыть экран ввода строки
// title   — заголовок (например, "ГОРОД")
// subtitle— подсказка в шапке (например, "(латиница)")
// charset — набор допустимых символов
// maxLen  — максимальная длина
// initial — начальное значение
// hint    — пример-подсказка под полем (например, "Пример: Biysk")
// onSave  — callback при сохранении
void textInputBegin(const char* title,
                    const char* subtitle,
                    const char* charset,
                    uint8_t maxLen,
                    const String& initial,
                    const char* hint,
                    TextInputSaveCb onSave);

// Отрисовка
void drawTextInputScreen(LGFX_Sprite& spr);

// Ввод
void textInputOnRotate(int delta);
void textInputOnShort();
void textInputOnDouble();
void textInputOnLong();

// Состояние
bool textInputIsActive();