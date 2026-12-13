#pragma once
// Carrier schematic, GPIO numbers (not physical header pad numbers).
namespace pins {
constexpr int GPS_RX=2, GPS_TX=3, GPS_RESET=4;
constexpr int BCLK=5, LRC=6, AUDIO_DATA=7;
constexpr int BELL=8, VOICE=9, VOL_UP=10, VOL_DOWN=11;
constexpr int LCD_MOSI=45, LCD_CLK=40, LCD_CS=42, LCD_DC=41;
constexpr int LCD_RESET=39, LCD_BL=46;
constexpr int SD_CLK=14, SD_CMD=15, SD_D0=16;
}
