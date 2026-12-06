#pragma once
#include <Arduino.h>

// ==============================================================
//  ТИПЫ ПУНКТОВ МЕНЮ
// ==============================================================
enum MenuType : uint8_t {
    MENU_GROUP,
    MENU_FLOAT,
    MENU_INT,
    MENU_ENUM,
    MENU_ACTION,
    MENU_INFO,
    MENU_BACK,
    MENU_CUSTOM     // ← новый: открывает внешний экран
};

struct MenuItem {
    const char* label;
    MenuType    type;
    void*       valuePtr;
    float       minVal;
    float       maxVal;
    float       step;

    const char* const* enumNames;
    uint8_t            enumCount;

    const char* (*infoGetter)();

    const MenuItem* children;
    uint8_t         childCount;
};

// ==============================================================
//  ДВИЖОК МЕНЮ
// ==============================================================
class Menu {
public:
    void begin(const MenuItem* root, uint8_t rootCount);

    void rotate(int delta);
    void shortPress();
    void doublePress();
    void longPress();

    bool isEditing() const { return _editing; }
    const MenuItem* currentMenu() const { return _stack[_depth]; }
    uint8_t currentCount() const { return _count[_depth]; }
    int  selectedIndex() const { return _selected[_depth]; }
    uint8_t depth() const { return _depth; }
    const char* currentGroupName() const { return _parentName[_depth]; }

    bool consumedDirty() { bool d = _dirty; _dirty = false; return d; }

private:
    static const uint8_t MAX_DEPTH = 4;

    const MenuItem* _stack[MAX_DEPTH]      = {nullptr};
    uint8_t         _count[MAX_DEPTH]      = {0};
    int             _selected[MAX_DEPTH]   = {0};
    const char*     _parentName[MAX_DEPTH] = {nullptr};

    uint8_t _depth   = 0;
    bool    _editing = false;
    bool    _dirty   = false;

    void openCurrent();
    void goBack();
};