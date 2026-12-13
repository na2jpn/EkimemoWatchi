# 0.1.2
Target build passed. Region mapping checked for 9,372 unique station codes. Six geographic groups; full/app image, archive hashes checked. No on-device test of this revision.

# Validation — 0.1.1
Target build PASS; application image checksum and image hash validated with esptool 4.9.0.
Unchanged 0.1.0 boot/partition region, 0.1.1 app at 0x10000. ZIP CRCs and payload hashes checked. Physical station sign, menu preview and GPS tests pending.

Prior-release test record:

# Validation — 0.1.0

Completed 2026-12-14 JST.

- PlatformIO espressif32 6.12.0 / Arduino-ESP32 2.0.17: target build PASS.
- ESP32-S3 image checksums and validation hash: PASS, esptool 4.9.0.
- App binary size: 2,515,136 bytes. Linker flash use: 2,514,773 / 7,340,032 bytes.
- Static internal RAM: 47,436 / 327,680 bytes. Runtime station coordinates and optional
  SD station records additionally use PSRAM; hardware PSRAM operation is not tested.
- Full image at 0x0 contains the exact app bytes at 0x10000 and the partition table
  at 0x8000; output compared byte-for-byte.
- Pure C++ tests compiled with -Wall -Wextra -Werror and ASan/UBSan: PASS.
  LeakSanitizer is disabled because the execution host uses ptrace; address and
  undefined-behavior sanitizers remain enabled.
- Covered: initial station settlement, six-minute repeat, no repeat during GPS loss,
  candidate reset on GPS loss, 10m boundary hysteresis, interrupted candidate,
  millis() wraparound, spherical distances, Soka/Tokyo nearest-station lookup.
- WAV parser: valid PCM16, extra chunks and odd padding; malformed/truncated WAV,
  float PCM, unsupported bit depth/channel count, oversized chunks rejected.
- CSV parser: quoted comma, escaped quotes, empty kana, extra/missing columns,
  unclosed quote; all 9,372 actual normalized CSV rows match embedded names/codes.
- All station codes sorted/unique, names nonempty, coordinates in Japan range.
- Actual TinyGPSPlus 1.1.0 source: GN talker RMC/GGA fixtures PASS for coordinates,
  satellites, HDOP and GPS timestamp; bad checksum ignored.
- Python tools: syntax compilation PASS.

Not performed: physical flashing, physical LCD/SD/GPS/I2S/button tests,
Windows batch/PowerShell execution, audio output power measurement, and travel
through actual station boundaries. This is a build-verified first implementation,
not a claim of hardware qualification.

Source pin references: Waveshare ESP32-S3-LCD-1.47B official documentation and
provided LCD/SD demo. Carrier GPIO mapping taken from this project's schematic
and user's confirmed volume wiring (GPIO10 up / GPIO11 down).

To rerun core tests from this project folder:

    g++ -std=c++17 -Wall -Wextra -Werror -I include tests/core.cpp -o core-test
    ./core-test

To rerun GN NMEA test:

    g++ -std=c++17 -I tests/shim -I third_party/TinyGPSPlus/src tests/nmea.cpp third_party/TinyGPSPlus/src/TinyGPS++.cpp -o nmea-test
    ./nmea-test
