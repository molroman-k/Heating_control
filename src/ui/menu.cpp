#include "ui/menu.h"
#include "state.h"

// ==============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ==============================================================
void Menu::begin(const MenuItem* root, uint8_t rootCount) {
    _depth = 0;
    _stack[0] = root;
    _count[0] = rootCount;
    _selected[0] = 0;
    _editing = false;
}

// ==============================================================
//  ОТКРЫТЬ ТЕКУЩИЙ ПУНКТ
// ==============================================================
void Menu::openCurrent() {
    const MenuItem* item = &_stack[_depth][_selected[_depth]];

    switch (item->type) {
        case MENU_GROUP:
            if (_depth + 1 < MAX_DEPTH && item->children) {
                _parentName[_depth + 1] = item->label;   // ← сохраняем имя группы
                _depth++;
                _stack[_depth]    = item->children;
                _count[_depth]    = item->childCount;
                _selected[_depth] = 0;
                _editing = false;
            }
            break;

        case MENU_FLOAT:
        case MENU_INT:
        case MENU_ACTION:
            _editing = !_editing;
            break;
        case MENU_ENUM:
            _editing = !_editing;
            break;

        case MENU_INFO:
            // ничего
            break;
        case MENU_CUSTOM:
            // Обрабатывается в settingsOnShort() — переход на внешний экран
            break;

        case MENU_BACK:
            goBack();
            break;
    }
}

// ==============================================================
//  НАЗАД
// ==============================================================
void Menu::goBack() {
    if (_editing) {
        _editing = false;
        return;
    }
    if (_depth > 0) {
        _depth--;
        _editing = false;
    }
    // на корне — выход в главный экран обрабатывает input_handler
}

// ==============================================================
//  ВРАЩЕНИЕ
// ==============================================================
void Menu::rotate(int delta) {
    if (delta == 0) return;

    const MenuItem* item = &_stack[_depth][_selected[_depth]];

    if (_editing) {
        // Редактирование значения
        if (item->type == MENU_FLOAT && item->valuePtr) {
            float* v = (float*)item->valuePtr;
            *v += delta * item->step;
            if (*v < item->minVal) *v = item->minVal;
            if (*v > item->maxVal) *v = item->maxVal;
            _dirty = true;
        } else if (item->type == MENU_INT && item->valuePtr) {
            int* v = (int*)item->valuePtr;
            *v += delta * (int)item->step;
            if (*v < (int)item->minVal) *v = (int)item->minVal;
            if (*v > (int)item->maxVal) *v = (int)item->maxVal;
            _dirty = true;
        } else if (item->type == MENU_ACTION && item->valuePtr) {
            // Переключатель — delta != 0 = toggle
            bool* b = (bool*)item->valuePtr;
            *b = !*b;
            _dirty = true;
        } else if (item->type == MENU_ENUM && item->valuePtr) {
            int* v = (int*)item->valuePtr;
            *v += delta;
            if (*v < 0) *v = 0;
            if (*v >= item->enumCount) *v = item->enumCount - 1;
            _dirty = true;
        }
        
        return;
    }

    // Навигация по пунктам
    _selected[_depth] += delta;
    if (_selected[_depth] < 0) _selected[_depth] = 0;
    if (_selected[_depth] >= _count[_depth]) _selected[_depth] = _count[_depth] - 1;
}

// ==============================================================
//  КОРОТКОЕ НАЖАТИЕ
// ==============================================================
void Menu::shortPress() {
    openCurrent();
}

// ==============================================================
//  ДВОЙНОЕ НАЖАТИЕ
// ==============================================================
void Menu::doublePress() {
    if (_editing) {
        _editing = false;
    } else {
        goBack();
    }
}

// ==============================================================
//  ДОЛГОЕ НАЖАТИЕ
// ==============================================================
void Menu::longPress() {
    // Выход на корень (в input_handler это = выход в главный экран)
    _depth = 0;
    _selected[0] = 0;
    _editing = false;
}