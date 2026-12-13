#pragma once
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstring>
constexpr double TWO_PI=6.28318530717958647692;
inline double radians(double d){return d*0.01745329251994329577;}
inline double degrees(double d){return d*57.295779513082320876;}
inline double sq(double d){return d*d;}
unsigned long millis();

using byte=uint8_t;
