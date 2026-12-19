#pragma once
#include <stdint.h>
#include <stdio.h>

namespace eki {
// Advance on navigation polls even when the backlight is off. Unsigned
// subtraction keeps the phone-style clock running through millis() rollover.
class StationClock {
  static constexpr uint32_t day = 86400000UL;
  uint32_t jstMs = 0, lastMs = 0;
  bool ready = false;
public:
  void tick(uint32_t now) {
    jstMs = (jstMs + (now - lastMs) % day) % day;
    lastMs = now;
  }
  // TinyGPS++ stores UTC as hhmmsscc (centiseconds).
  void sync(uint32_t now, uint32_t utc, uint32_t age) {
    const unsigned hh = utc / 1000000, mm = utc / 10000 % 100, ss = utc / 100 % 100;
    if (hh >= 24 || mm >= 60 || ss >= 60 || age >= 3000) return;
    jstMs = ((((hh + 9) % 24 * 60 + mm) * 60 + ss) * 1000 + (utc % 100) * 10 + age) % day;
    lastMs = now;
    ready = true;
  }
  int seconds() const { return ready ? int(jstMs / 1000) : -1; }
  void format(char (&out)[9]) const {
    int s = seconds();
    if (s < 0) { snprintf(out, sizeof(out), "--:--:--"); return; }
    snprintf(out, sizeof(out), "%02d:%02d:%02d", s/3600, s/60%60, s%60);
  }
};
}
