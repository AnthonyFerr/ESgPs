#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>

class Adafruit_GFX;
class XPT2046_Touchscreen;

class TextEdit {
    Adafruit_GFX& gfx;
    XPT2046_Touchscreen& touch;
    String msg = "";
    bool hasMessage = false;
    int pos_x;
    int pos_y;
    int size;
    uint16_t color;

public:
    TextEdit(int pos_x, int pos_y, int size, uint16_t color,
             Adafruit_GFX& gfx, XPT2046_Touchscreen& touch)
        : gfx(gfx), touch(touch) {
            this->pos_x = pos_x;
            this->pos_y = pos_y;
            this->size = size;
            this->color = color;
        }
    void write(const String& newMsg) {
        remove();
        msg = newMsg;
        gfx.setCursor(pos_x, pos_y);
        gfx.setTextSize(size);
        gfx.setTextColor(color); // RGB565 white
        gfx.print(msg.c_str());
        hasMessage = true;
    }
    void remove() {
        if (!hasMessage) {
            return;
        }
        gfx.setCursor(pos_x, pos_y);
        gfx.setTextSize(size);
        gfx.setTextColor(0x0000); // RGB565 black
        gfx.print(msg.c_str());
        hasMessage = false;
    }
};
