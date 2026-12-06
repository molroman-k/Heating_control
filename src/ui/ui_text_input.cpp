#include "ui/ui_text_input.h"
#include "ui/ui_helpers.h"
#include "config.h"

#include "ui/ui_fonts.h"

// ==============================================================
//  СОСТОЯНИЕ
// ==============================================================
static bool    _active   = false;
static String  _buffer   = "";
static String  _title    = "";
static String  _subtitle = "";
static String  _charset  = "";
static String  _hint     = "";
static uint8_t _maxLen   = 32;
static int     _position = 0;
static TextInputSaveCb _onSave = nullptr;

// ==============================================================
//  ОТКРЫТИЕ
// ==============================================================
void textInputBegin(const char* title,
                    const char* subtitle,
                    const char* charset,
                    uint8_t maxLen,
                    const String& initial,
                    const char* hint,
                    TextInputSaveCb onSave) {
    _active   = true;
    _title    = title    ? title    : "";
    _subtitle = subtitle ? subtitle : "";
    _charset  = charset  ? charset  : "";
    _hint     = hint     ? hint     : "";
    _maxLen   = maxLen;
    _buffer   = initial;
    _position = 0;
    _onSave   = onSave;

    if (_buffer.length() > _maxLen) {
        _buffer = _buffer.substring(0, _maxLen);
    }
}

bool textInputIsActive() { return _active; }

// ==============================================================
//  ТЕКУЩИЙ СИМВОЛ
// ==============================================================
static char currentChar() {
    if (_position >= _buffer.length()) return _charset[0];
    return _buffer[_position];
}

// ==============================================================
//  СДВИГ СИМВОЛА
// ==============================================================
static char shiftChar(char c, int delta) {
    int idx = _charset.indexOf(c);
    if (idx < 0) idx = 0;
    int len = _charset.length();
    if (len == 0) return c;
    idx = (idx + delta + len) % len;
    return _charset[idx];
}

// ==============================================================
//  ОТРИСОВКА
// ==============================================================
void drawTextInputScreen(LGFX_Sprite& spr) {
    spr.fillSprite(TFT_BLACK);
    spr.setFont(&Verdana_cyr_24px);
    spr.setTextDatum(TL_DATUM);

    int w = spr.width();
    int h = spr.height();

    // ===== Заголовок =====
    spr.fillRect(0, 0, w, 22, TFT_NAVY);
    spr.setTextSize(0.65);
    spr.setTextColor(TFT_CYAN, TFT_NAVY);
    spr.setCursor(6, 4);
    spr.print("< ");
    spr.print(_title);
    if (_subtitle.length() > 0) {
        spr.setTextColor(TFT_DARKGREY, TFT_NAVY);
        spr.print(" ");
        spr.print(_subtitle);
    }

// ===== Буфер =====
    const int cellW   = 18;    // ширина ячейки
    const int cellH   = 32;    // высота ячейки
    const int startX  = 4;
    const int startY  = 50;

    int x = startX;
    int y = startY;

    spr.setTextSize(0.85);
    spr.setTextDatum(MC_DATUM);   // центрируем символ в ячейке

    for (int i = 0; i < _maxLen && i < 40; i++) {
        char c;
        bool isCursor = (i == _position);
        bool hasChar  = (i < _buffer.length());

        if (hasChar) {
            c = _buffer[i];
        } else {
            c = '_';
        }

        // Фон ячейки
        if (isCursor) {
            spr.fillRect(x, y, cellW, cellH, TFT_NAVY);
        } else {
            spr.fillRect(x, y, cellW, cellH, TFT_BLACK);
        }

        // Цвет символа
        if (isCursor) {
            spr.setTextColor(TFT_ORANGE, TFT_NAVY);
        } else if (hasChar) {
            spr.setTextColor(TFT_WHITE, TFT_BLACK);
        } else {
            spr.setTextColor(TFT_DARKGREY, TFT_BLACK);
        }

        // Рисуем символ в центре ячейки
        spr.setCursor(x + cellW / 2, y + cellH / 2);
        spr.print(c);

        x += cellW;

        // Перенос строки
        if (x + cellW > w - 4) {
            x = startX;
            y += cellH + 2;
        }
    }

    // Возвращаем датум
    spr.setTextDatum(TL_DATUM);

    // ===== Текущий символ =====
    spr.setTextSize(0.65);
    spr.setTextColor(TFT_YELLOW, TFT_BLACK);
    spr.setCursor(6, 145);
    spr.print("Символ: ");
    char c = currentChar();
    spr.print(c);

    spr.setTextColor(TFT_DARKGREY, TFT_BLACK);
    spr.print("  (вариантов: ");
    spr.print(_charset.length());
    spr.print(")");

    // ===== Подсказка-пример =====
    if (_hint.length() > 0) {
        spr.setTextSize(0.6);
        spr.setTextColor(TFT_YELLOW, TFT_BLACK);
        spr.setCursor(6, 175);
        spr.print(_hint);
    }

    // ===== Подсказка управления =====
    spr.setTextSize(0.5);
    spr.setTextColor(TFT_DARKGREY, TFT_BLACK);
    spr.setCursor(6, h - 26);
    spr.print("Крути: символ | Нажми: дальше");
    spr.setCursor(6, h - 14);
    spr.print("Двойное: назад | Долгое: сохранить");
}

// ==============================================================
//  ВРАЩЕНИЕ
// ==============================================================
void textInputOnRotate(int delta) {
    if (!_active || delta == 0) return;

    char c = currentChar();
    c = shiftChar(c, delta);

    if (_position < _buffer.length()) {
        _buffer[_position] = c;
    } else {
        _buffer += c;
    }
}

// ==============================================================
//  КОРОТКОЕ
// ==============================================================
void textInputOnShort() {
    if (!_active) return;

    _position++;

    if (_position >= _maxLen) {
        // Дошли до конца — автосохранение
        textInputOnLong();
    }
}

// ==============================================================
//  ДВОЙНОЕ — НАЗАД
// ==============================================================
void textInputOnDouble() {
    if (!_active) return;

    if (_position > 0) {
        _position--;
        if (_position < _buffer.length()) {
            _buffer.remove(_position);
        }
    }
}

// ==============================================================
//  ДОЛГОЕ — СОХРАНИТЬ
// ==============================================================
void textInputOnLong() {
    if (!_active) return;

    if (_onSave) {
        _onSave(_buffer);
    }
    _active = false;
    _buffer = "";
    _title  = "";
    _subtitle = "";
    _charset = "";
    _hint = "";
    _position = 0;
}