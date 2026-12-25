#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "BoardPins.h"
class Display: public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
public:
  Display() {
    _brightness=0; // Keep backlight off until the saved dimmer level is applied.
    auto b=bus.config();b.spi_host=SPI2_HOST;b.spi_mode=0;b.freq_write=40000000;
    b.pin_sclk=pins::LCD_CLK;b.pin_mosi=pins::LCD_MOSI;b.pin_miso=-1;b.pin_dc=pins::LCD_DC;
    b.spi_3wire=true;b.use_lock=true;b.dma_channel=SPI_DMA_CH_AUTO;bus.config(b);panel.setBus(&bus);
    auto p=panel.config();p.pin_cs=pins::LCD_CS;p.pin_rst=pins::LCD_RESET;p.pin_busy=-1;
    p.memory_width=240;p.memory_height=320;p.panel_width=172;p.panel_height=320;
    p.offset_x=34;p.offset_y=0;p.offset_rotation=0;p.invert=true;p.rgb_order=false;
    p.readable=false;p.bus_shared=false;panel.config(p);
    auto l=light.config();l.pin_bl=pins::LCD_BL;l.invert=false;l.freq=12000;l.pwm_channel=7;
    light.config(l);panel.setLight(&light);setPanel(&panel);
  }
};
