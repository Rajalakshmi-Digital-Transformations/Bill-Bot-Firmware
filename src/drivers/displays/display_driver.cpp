#include "display_driver.h"
#include "ui/images.h"
#include "ui/screens.h"

static const uint16_t screenWidth = 320;
static const uint16_t screenHeight = 240;
// uint16_t calData[5] = {189, 3416, 359, 3439, 1};

TFT_eSPI lcd = TFT_eSPI(); /* TFT entity */

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[screenWidth * screenHeight / 13];

/* display flash */
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    lcd.startWrite();
    lcd.setAddrWindow(area->x1, area->y1, w, h);
    lcd.pushColors((uint16_t *)&color_p->full, w * h, true);
    lcd.endWrite();

    lv_disp_flush_ready(disp);
}

// uint16_t touchX, touchY;
// /*touch read*/
// void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data)
// {

//     bool touched = lcd.getTouch(&touchX, &touchY, 600);
//     if (!touched)
//     {
//         data->state = LV_INDEV_STATE_REL;
//     }
//     else
//     {
//         data->state = LV_INDEV_STATE_PR;

//         /*set location*/
//         data->point.x = touchX;
//     }
// }

void setupDisplay()
{
    // Keep backlight off during panel init/clear
    pinMode(27, OUTPUT);
    digitalWrite(27, LOW);
    delay(50);

    // LCD init
    lcd.begin();
    lcd.setRotation(3);
    lcd.fillScreen(TFT_BLACK);
    // lcd.setTouch(calData);
    delay(100);
    // background light pin
    digitalWrite(27, HIGH);

    // lvgl init
    lv_init();

    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, screenWidth * screenHeight / 13);

    /* Initialize the display */
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    /* Change the following line to your display resolution */
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    /* Initialize the (dummy) input device driver */
    // static lv_indev_drv_t indev_drv;
    // lv_indev_drv_init(&indev_drv);
    // indev_drv.type = LV_INDEV_TYPE_POINTER;
    // indev_drv.read_cb = my_touchpad_read;
    // lv_indev_drv_register(&indev_drv);

    lcd.fillScreen(TFT_BLACK);

    ui_init();
    displayStatus("Loading...", 100);

    // Boot splash sequence: RIT -> Bill Bot -> RIT ONE -> Status
    lv_obj_t *rit_one_screen = lv_obj_create(0);
    lv_obj_set_pos(rit_one_screen, 0, 0);
    lv_obj_set_size(rit_one_screen, screenWidth, screenHeight);
    lv_obj_t *rit_one_img = lv_img_create(rit_one_screen);
    lv_img_set_src(rit_one_img, &img_rit_one);
    lv_obj_center(rit_one_img);

    auto waitSplash = [](unsigned long durationMs) {
        unsigned long start = millis();
        while (millis() - start < durationMs)
        {
            lv_timer_handler();
            delay(5);
        }
    };

    // rit_screen is loaded initially by ui_init()
    waitSplash(2500);

    lv_scr_load_anim(objects.bill_bot_screen, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
    waitSplash(2500);

    lv_scr_load_anim(rit_one_screen, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
    waitSplash(2500);

    lv_scr_load_anim(objects.status_screen, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
    waitSplash(500);
}

void displayStatus(String status, int milliseconds)
{
    set_var_status(status.c_str());
    if (objects.obj0 != NULL)
    {
        lv_label_set_text(objects.obj0, status.c_str());
    }
    unsigned long start = millis();
    while (millis() - start < milliseconds)
    {
        handleDisplay();
    }
    Serial.println(status + "(Display)");
}

void handleDisplay()
{
    lv_timer_handler();
    delay(5);
}

void resetDisplayForReboot()
{
    pinMode(27, OUTPUT);
    digitalWrite(27, LOW);
    lcd.fillScreen(TFT_BLACK);
    lcd.startWrite();
    lcd.writecommand(0x01); // ILI9341 SWRESET
    lcd.endWrite();
    delay(150);
}

LV_FONT_DECLARE(lv_font_montserrat_26);

String truncateCustomerName(String userName)
{
    if (userName.isEmpty())
    {
        return userName;
    }

    // Label width is 90% of 320 = 288 px.
    // Let's use a safe maximum width of 280 px to avoid wrapping.
    const int maxWidthPx = 280;
    String prefix = "Order for ";
    String testStr = prefix + userName;

    lv_point_t size;
    // Measure string using LVGL's text size calculation with Montserrat 26 font
    lv_txt_get_size(&size, testStr.c_str(), &lv_font_montserrat_26, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);

    // If it already fits, return it as is
    if (size.x <= maxWidthPx)
    {
        return userName;
    }

    // Otherwise, truncate character by character and append "..."
    for (int len = userName.length() - 1; len >= 1; len--)
    {
        // Safe UTF-8 truncation: avoid ending on a continuation byte
        int truncateAt = len;
        while (truncateAt > 0 && (userName[truncateAt] & 0xC0) == 0x80)
        {
            truncateAt--;
        }
        
        String truncated = userName.substring(0, truncateAt) + "...";
        testStr = prefix + truncated;
        lv_txt_get_size(&size, testStr.c_str(), &lv_font_montserrat_26, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        
        if (size.x <= maxWidthPx)
        {
            return truncated;
        }
        
        // Sync loop index in case we skipped continuation bytes
        len = truncateAt;
    }

    // Fallback if name is extremely long or font issues: return up to 5 chars + "..."
    return userName.substring(0, min((int)userName.length(), 5)) + "...";
}
