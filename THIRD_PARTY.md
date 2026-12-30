# Third-party notices

- LovyanGFX 1.2.7, copyright lovyan03 and contributors. FreeBSD/BSD and MIT components.
  https://github.com/lovyan03/LovyanGFX/tree/1.2.7
  Notices: reference/LovyanGFX-license.txt. Japanese efont: reference/efont-COPYRIGHT.txt.
- TinyGPSPlus 1.1.0, copyright 2008-2024 Mikal Hart and contributors. LGPL 2.1 or later.
  Source in third_party/TinyGPSPlus/src; initializes pending quality and mode before first GGA/RMC.
  https://github.com/mikalhart/TinyGPSPlus
- Arduino-ESP32 2.0.17, Espressif Systems and Arduino contributors. LGPL 2.1 or later
  for the Arduino core; individual files may use other permissive licenses.
  Used core and Arduino library sources are included unchanged in third_party/arduino-esp32.
  https://github.com/espressif/arduino-esp32/tree/2.0.17
  The underlying ESP-IDF components, ROM and binary SDK libraries retain their original
  licenses. Full framework and SDK are available through the pinned PlatformIO package
  framework-arduinoespressif32 3.20017.241212+sha.dcc1105b.
  https://github.com/espressif/esp-idf/tree/v4.4.7
- Station data: Seo-4d696b75 and contributors, CC BY-SA 4.0. See DATA_LICENSE.md.

The unmodified LGPL portions and all application source are provided for rebuilding
and replacing the linked library versions using platformio.ini. The binary is not
locked by secure boot or flash encryption. Do not interpret a successful build as
hardware validation. The source station CSV and generation script reproduce the
embedded station records.

## Power-on phrase
“えきめもぉっち！” synthesized using pyopenjtalk-plus with HTS Voice "Mei" (mei_normal),
released by MMDAgent Project Team, Copyright (c) 2009–2013 Nagoya Institute of
Technology, Department of Computer Science, CC BY 3.0 https://creativecommons.org/licenses/by/3.0/
Pitch, vowel duration, speed, sample rate and levels adjusted. See reference/HTS-Mei-LICENSE.txt.
