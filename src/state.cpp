#include "state.h"
#include "storage.h"

Config  cfg;
Runtime rt;

bool          g_settingsDirty      = false;
unsigned long g_settingsDirtySince = 0;

void markSettingsDirty() {
    g_settingsDirty = true;
    g_settingsDirtySince = millis();
}

void processDelayedSave() {
    if (g_settingsDirty && (millis() - g_settingsDirtySince > T_SAVE_DEBOUNCE)) {
        storageSave();
        g_settingsDirty = false;
    }
}