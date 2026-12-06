#include "ui/ui_sensors.h"
#include "ui/ui_helpers.h"
#include "config.h"
#include "state.h"
#include "sensors/sensor_manager.h"
#include "ui/ui_fonts.h"

// ==============================================================
//  Роль → строка
// ==============================================================
static const char* roleName(SensorRole r) {
    switch (r) {
        case ROLE_SUPPLY:        return "ПОД. СО";
        case ROLE_RETURN:        return "ОБР.КОТЛА"; //ОБРАТКА";
        case ROLE_BOILER_SUPPLY: return "ПОД.КОТЛА";
        case ROLE_DHW:           return "ГВС";
        case ROLE_OUTDOOR_LOCAL: return "УЛИЦА";
        case ROLE_ROOM:          return "КОМНАТА";
        default:                 return "НЕ НАЗН";
    }
}

// ==============================================================
//  Статус → цвет и символ (только аномалии цветные)
// ==============================================================
static void sensorStatus(const Sensor& s, uint16_t& color, const char*& mark) {
    if (!s.present) {
        color = COL_DIM;   mark = "---"; return;
    }
    if (!s.isValid()) {
        color = COL_ERROR; mark = "ERR"; return;
    }
    if (s.isStale()) {
        color = COL_WARN;  mark = "OLD"; return;
    }
    color = COL_OK;  mark = "OK";
}

// ==============================================================
//  ЭКРАН ДАТЧИКОВ
// ==============================================================
void drawSensorsScreen(LGFX_Sprite& spr) {
    spr.fillSprite(COL_BG);
    spr.setTextDatum(TL_DATUM);
    spr.setFont(FONT_TITLE);
    //spr.setFont(FONT_HINT);


    int w = spr.width();
    int h = spr.height();

    // ===== Заголовок =====
    spr.fillRect(0, 0, w, 22, COL_PANEL);
    spr.setTextDatum(TL_DATUM);
    spr.setTextSize(SIZE_TITLE_75);
    spr.setTextColor(COL_VALUE, COL_PANEL);
    spr.setCursor(6, 4);
    spr.print("ДАТЧИКИ");

    spr.setTextColor(COL_TEXT, COL_PANEL);
    spr.setCursor(160, 4);
    spr.print("Найдено: ");
    spr.print(g_sensorCount);

    // ===== Заголовки колонок =====
    spr.setTextDatum(TL_DATUM);
    spr.setFont(FONT_HINT);
    spr.setTextSize(SIZE_HINT_55);
    spr.setTextColor(COL_DIM, COL_BG);

    int y = 30;
    spr.setCursor(6,   y); spr.print("РОЛЬ");
    spr.setCursor(90,  y); spr.print("АДРЕС");
    spr.setCursor(180, y); spr.print("T");
    spr.setCursor(245, y); spr.print("СТ");

    y += 18;

    // ===== Список датчиков =====
    const int rowH = 26;
    for (int i = 0; i < g_sensorCount && i < 7; i++) {
        const Sensor& s = g_sensors[i];

        uint16_t statusColor;
        const char* statusMark;
        sensorStatus(s, statusColor, statusMark);

        // Роль: назначена — COL_VALUE (циан), не назначена — COL_DIM
        spr.setTextSize(SIZE_HINT_65);
        spr.setTextColor(s.role == ROLE_UNASSIGNED ? COL_DIM : COL_VALUE, COL_BG);
        spr.setCursor(6, y + 2);
        spr.print(roleName(s.role));

        // Короткий адрес — данные, белый
        String addr = SensorManager::addressToString(s.address);
        addr = addr.substring(addr.length() - 6);
        spr.setTextColor(COL_TEXT, COL_BG);
        spr.setCursor(90, y + 2);
        spr.print(addr);

        // Температура — данные, белый (если валидно)
        spr.setCursor(190, y + 2);
        if (s.isValid()) {
            spr.setTextColor(COL_TEXT, COL_BG);
            spr.print(String(s.value, 1));
        } else {
            spr.setTextColor(COL_DIM, COL_BG);
            spr.print("--.-");
        }

        // Статус — цветной (норма/ошибка/устарело)
        spr.setTextColor(statusColor, COL_BG);
        spr.setCursor(252, y + 2);
        spr.print(statusMark);

        y += rowH;
    }

    // Если датчиков нет — ошибка красная
    if (g_sensorCount == 0) {
        drawCenter(spr, 90, "Датчики не найдены", COL_ERROR, 1.0f);
    }

    // ===== Подсказка =====
    drawHint(spr, h - 18, "Двойное: назад в главное меню");
}