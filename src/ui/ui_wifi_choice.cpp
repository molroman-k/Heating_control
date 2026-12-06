#include "ui/ui_wifi_choice.h"
#include "config.h"
#include "ui/ui_fonts.h"

void drawWifiChoiceScreen(LGFX_Sprite& spr,
                          const char* savedSSID,
                          bool hasSaved) {
    spr.fillSprite(COL_BG);
    spr.setFont(&Verdana_cyr_24px);
    spr.setTextDatum(TL_DATUM);

    // ===== Заголовок =====
    spr.setTextSize(1);
    spr.setTextColor(COL_WARN, COL_BG);
    spr.setCursor(10, 15);
    spr.print(hasSaved ? "Wi-Fi НЕДОСТУПЕН" : "Wi-Fi НЕ НАСТРОЕН");

    // ===== Имя сети (если есть) =====
    if (hasSaved && savedSSID && savedSSID[0]) {
        spr.setTextSize(0.8);
        spr.setTextColor(COL_DIM, COL_BG);
        spr.setCursor(10, 50);
        spr.print("Сеть: ");
        spr.setTextColor(COL_TEXT, COL_BG);
        spr.print(savedSSID);
    }

    // ===== Подсказка =====
    spr.setTextSize(1);
    spr.setTextColor(COL_WARN, COL_BG);
    spr.setCursor(10, 90);
    spr.print("Нажми:");

        spr.setTextSize(0.85);
        // коротко — offline, долго — новая сеть
        spr.setTextColor(COL_WARN, COL_BG);
        spr.setCursor(10, 120);
        spr.print("коротко для работы offline");

        spr.setTextColor(COL_WARN, COL_BG);
        spr.setCursor(10, 150);
        spr.print("долго для настройки Wi-Fi");
    
          

    spr.pushSprite(0, 0);
}