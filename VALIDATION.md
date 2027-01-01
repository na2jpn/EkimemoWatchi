# 0.3.1 全国版（2027-01-01）

- ESP32-S3向けビルド、esptoolのアプリ検証、全国9,372駅のホストテストに合格。
- 47都道府県・179駅・188人。駅名大と同サイズ各188枚のSHA-256を対応表と照合。
- PC上でC++の受信処理を検証。0.3.0から同じレイアウトなら両方とも書き込み1枚（9952406.ekc）・一致187枚。新規188枚、再適用時は一致188枚。駅名大から同サイズは187枚更新・一致1枚。設定と音声を維持。模擬COMで古い応答の無視とSDエラー時の停止を確認。
- 0.3.1の実機・実走は未確認。実走確認済みの安定版は0.2.7。

# 0.3.0 全国版（2027-01-01）

- 47都道府県・178駅・187人。駅名大と同サイズを各187枚、駅コード、表示順、ファイル名、SHA-256で照合。追加分は11人、10駅（うち東京は既存駅）。
- 丸地にころは青い貨物コンテナ付きのr4。確認版r4からファーム、原画11枚、SDカード用データの変更なし。
- PC上でC++の受信処理を検証。5分割の新規書き込み187、再適用時は一致187、同サイズへの切り替えは書き込み186・一致1。設定と音声を維持。模擬COMでは古い応答を無視し、SDエラーで転送停止。
- 0.3.0の実機・実走は未確認。実走確認済みの安定版は0.2.7。

# 0.2.9 のぞみ（2027-01-01）

- 初回測位60秒の境界、操作中の表示優先、駅名標への復帰と再測位時の表示、GPS受信と全国9,372駅のホストテストに合格。
- ESP32-S3向けビルドとesptoolの検証に合格。アプリ2,842,576バイト。SDカードの更新は不要。正式版の実機・実走は未確認。

# 0.2.8 全国版（2026-12-30）｜実機・実走は未確認

- 起動画面修正版：配布アプリ内のRGB565データ（320×172）を元の0.2.8と比較。差分は右上の旧バージョンラベル内の674画素のみ。メニュー表示用のVERSIONは0.2.8。
- 九州・沖縄r2：19人。初版の10人を差し替え、残り9人の絵と両レイアウトを維持。四国までの157枚とも一致を確認。
- 全国：47都道府県169駅176人。駅コードと名称を reference/station.csv に照合。巽レンの2駅、蓮台寺のペアを含む索引177行。駅名大・同サイズ各176枚のEKC形式、ハッシュを照合。
- ESP32-S3実機向けにPlatformIO 6.1.18、Espressif32 6.12.0、Arduino 2.0.17、LovyanGFX 1.2.7、同梱TinyGPSPlusでビルド。アプリ2,732,448バイト、esptool 4.9.0のチェックサムとハッシュ検証成功。ブートローダー、パーティションおよびフル版の先頭64KiBは0.2.7と同じ。
- Linux上でcore、feedback、nmea（同梱修正版）、usb_sd.py、usb_retry.py、pack.pyに合格。配布版TinyGPSPlusではGGA前の測位品質初期化テストに失敗するため、リポジトリの修正版を使用。実際のビルド依存ファイルも確認。
- 5組の実データでC++受信処理を検証。新規176、再適用は一致176、同サイズへ変更時は更新175・一致1。破損した組は書き込み前に拒否。音声・設定維持。模擬COMで本体＋SD、SDのみ、ファームのみ、古い応答の無視、2組目のエラーで停止を確認。
- 次の実機確認：Windowsから更新し、途中の4回は起動音なし、最終組でSD OK 5 / 5、PCでSD OK 176 / 176、通常起動、GPS設定、江見の見本と対象駅での表示を確認する。

# 0.2.7 — Stable baseline — 2026-12-29

**Road test (external GPS).** The tester reported that the earlier discrepancy between station notifications and 駅メモ！ check-ins was resolved on the route driven. At a supported station, entering the area triggered the character display and sound effect during normal operation. On this basis, 0.2.7 is the stable baseline for future changes.

This was a qualitative field test. The earlier Bōsō result (roughly 50 discrepancies in 160 stations) was from a separate test. No station count or error rate was reported for this run, and it did not establish coverage of all 33 supported stations.

## Build, transfer and device checks

- ESP32-S3 app 2,718,640 bytes. Verified checksum and validation hash with esptool 4.9.0. No change to bootloader or partition table. The app0 slot spans [0x10000,0x710000); the 3,166,824-byte card pack starts at 0x380000.
- Run python3 tests/pack.py from the project root. Linux host test using the release pack builder and C++ installer: 20 matching files retained, 15 written; rerun retained 35; alternate layout replaced 34. All files match the originals. A bit flip in the last card stops the install before any card is changed. Configuration and audio preserved. Tested combined, firmware-only and card-only command construction with mocked esptool and device query.
- Hardware test (Windows, ESP32-S3 USB-Serial/JTAG, esptool 4.9.0): one session wrote the app in 14.8 s and the 35-card pack in 11.1 s. Both flash hashes verified. The device rebooted, played the startup voice, and displayed 友荷なより in the 江見 demo.
- Still unverified on hardware: the LCD result `SD OK 35 / 35` and whether a subsequent power cycle skips installation. The 江見 card was already present from the earlier transfer, so the demo confirms SD reading and display but cannot establish that all 35 files were installed.

# 0.2.6 — 2026-12-29

- Windows uploader r2 (same 0.2.6 firmware): Linux PTY tests passed for 35 images and simulated loss of one byte in two consecutive sessions. Received ERR TIMEOUT, reconnected twice, skipped the valid file, and finished with exact SD contents. No hardware confirmation of this fix.
- ESP32-S3 app 2,714,784 bytes, esptool 4.9.0 checksum and validation hash verified. Preserved 0.2.5 full-image prefix through 0xFFFF. App-only update is at 0x10000.
- Linux PTY, Python/pyserial and firmware UsbSd receiver on a temporary filesystem: 35 writes, 35 skips on second run, 34 replacements and 1 identical file for equal text size. Untouched audio and configuration. Checked invalid destination, broken CRC, invalid EKC, incomplete transfer and recovery between renames. Run python3 tests/usb_sd.py with g++ and pyserial installed.
- Host regression with station sign, delay for long announcements, 5/15/45/75 s character rotation, 180 s display timeout, 300 s repeat, sound off and on, missing images and 9,372 station navigation.
- No hardware test. Verify Windows COM reconnection, actual FAT32 writes, SD OK message and 江見 display on device.

# 0.2.5 — 2026-12-29

- ESP32-S3 app 2,700,128 bytes, esptool 4.9.0 checksum and validation hash verified. Same bootloader and partition layout as 0.2.4.
- Host simulation of the actual loop and card scheduler with stub peripherals under UBSan: audible/mute, volume overlay, missing, truncated, corrupt and mismatched data, display timeout, 5-minute repeat, 5/15/45/75 s rotation and timer rollover. A simulated 6101 ms announcement delayed the first card until playback ended plus a 160 ms drain margin.
- Checked 31 station WAV durations in the original nationwide SD ZIP against a 600 ms chime. Longest: 宇都宮駅東口 3.105 s + 0.600 s = 3.705 s. File durations exclude hardware latency.
- Not tested on hardware. Check LCD layout, audio, SD reads and timing in the device.

# 0.2.4 — 2026-12-29

- ESP32-S3, Arduino 2.0.17 (qio_opi), LovyanGFX 1.2.7, vendored TinyGPSPlus. App: 2,698,432 bytes. esptool 4.9.0 verified checksum and validation hash. The RGB565 frame and version were checked in the app; bootloader and partition layout retained.
- Host simulation with stubbed LCD, GPS and audio, using the firmware loop, display selection and navigation logic under UBSan. Both audible and muted runs held the title for four minutes without repeated image writes. Menu close and timeout, volume overlay expiry and preview expiry returned to the title. The first confirmed station replaced a temporary overlay; subsequent GPS loss retained the sign and the display timeout resumed. Station-data failure remained visible.
- Not flashed to hardware. Check physical button input, LCD and audio timing on the device.

# 0.2.3 — 2026-12-29

- ESP32-S3, Arduino 2.0.17 (qio_opi), LovyanGFX 1.2.7, vendored TinyGPSPlus. App: 2,698,272 bytes. esptool 4.9.0 verified the checksum and validation hash. Bootloader and partition layout retained from 0.2.2.
- The preview decodes the built-in 320 × 172 RGB565 frame from the top-label-50mm artwork. All 110,080 frame bytes matched the compiled app. No SD asset is needed.
- Host checks of the startup gate passed with silent, normal, extended and stalled audio, volume zero and millis rollover. The normal display interval is 2 s from first display; the audio timeout is 2.5 s from playback start.
- Not flashed to hardware. Check actual panel colors, rotation, audio and transition to GPS/station display on the device.

# 0.2.2 — 2026-12-25

- ESP32-S3, Arduino 2.0.17 (qio_opi), LovyanGFX 1.2.7, vendored TinyGPSPlus. 2,587,120 bytes; esptool 4.9.0 checksum and validation hash valid. Host core, NMEA and feedback tests passed with UBSan.
- Route 4, northbound and southbound at 30/50/70 km/h (synthetic 1 Hz). Old: 北千住 → 小菅 → 五反野 → 梅島 → 西新井 → 竹ノ塚. New: 北千住 → 五反野 → 梅島 → 竹ノ塚. Reverse order southbound. Both omitted stations still win at their actual coordinates.
- Raw spherical nearest intervals, before hysteresis: 小菅 ~203 m, 西新井 ~200 m along the sampled road. GRS80 ellipsoidal distances still select both. These are lengths of sections, not measured GPS errors. Boso samples compare algorithms only; no app telemetry or driver track available.
- Source for road test coordinates: 国土地理院「地理院地図Vector（仮称）提供実験」ベクトルタイルを加工 (https://github.com/gsi-cyberjapan/gsimaps-vector-experiment ; experimental_bvmap, z16 Route 4 and z14 Boso). Station attribution: DATA_LICENSE.md.
- Tested dimmer before first sync, midnight, 06:00, 17:00, level changes, disable and daytime window. No physical flash, LCD brightness measurement, or live check-in verification.

# 0.2.1 — 2026-12-23

- ESP32-S3 build (Arduino 2.0.17, LovyanGFX 1.2.7, TinyGPSPlus 1.1.0): 2,601,328 byte application. esptool image checksum and validation hash valid.
- ASan + UBSan host NMEA tests (leak detection disabled): profiles, baud transition/fallback, interleaved GSV, incomplete pages, duplicate satellites, blank fields, signal drop, 60 s snapshot, stale data, clock rollover.
- Host navigation/audio tests and a simulated display using the firmware loop: stayed lit through 413 s without a fix, 180 s timeout, wake and render before notification, 300 s reminder, recovery and all switch combinations.
- No on-device measurements of acquisition time, RF, wiring, or display. Receiver startup state may persist across tests. Compare repeated runs.

# 0.2.0 — 2026-12-23

- ESP32-S3 (Arduino 2.0.17, LovyanGFX 1.2.7, TinyGPSPlus 1.1.0 with pending fix quality and mode initialized). App 2,596,880 bytes; esptool 4.9.0 checksum and validation hash valid.
- Host tests: navigation, feedback, NMEA. UBSan NMEA test covers unfixed RMC/GGA, GSV-only and invalid data, time wrap, PCAS checksums, disabled configuration, successful baud change, ignored command and fallback, warm startup at 115200, search and RX rate calculation.
- Hardware and elapsed time to a usable fix are unverified. No claim of faster satellite acquisition. Receiver-side settings require a working TX path.

# 0.1.9 — 2026-12-23

- ESP32-S3 (Arduino 2.0.17, LovyanGFX 1.2.7, TinyGPSPlus 1.1.0) built. App 2,595,008 bytes, esptool 4.9.0 image checksum and validation hash valid.
- UBSan host tests: core, feedback and NMEA (including GSV, invalid checksums, PCAS04 modes, time rollover, loss counters and initial confirmation beep gate) passed.
- Simulated LCD and audio using updateNavigation, showStation and loop: entering and repeating with all four switch combinations, drawing before audio, 1 ms elapsed while painting, 180 s on / 300 s repeat, no alerts until GPS recovery passed.
- No physical receiver, TTFF, power, display, RF or sound measurement. No claim of a measured speedup.

# 0.1.8 — 2026-12-21
Extended the sustained vowel in えきめもーっち！ by 103 ms and smoothed the amplitude envelope.
ESP32-S3 app 2,589,008 bytes. esptool 4.9.0 checksum and hash valid.
Startup: 25,481 mono PCM16 samples at 22,050 Hz. Mock I2S test passed (ANN, mute, no SD,
partial writes, cancel, driver failure and sample comparison). Hardware listening test pending.

# 0.1.7 — 2026-12-21
ESP32-S3 build, Arduino 2.0.17. App 2,584,464 bytes, esptool 4.9.0 checksum and hash valid.
Startup: 23,210 samples of 22,050 Hz mono PCM16, identical to the WAV data in the preview.
Mock I2S with partial/zero writes passed for both ANN states, volume 0/5/30/70/100, no SD access,
all stereo samples, stop and I2S error. Host core, NMEA, feedback and mocked audio tests passed with UBSan.
No physical board, LCD, speaker or GPS test.

# 0.1.6 — 2026-12-21
ESP32-S3 toolchain as in 0.1.5. esptool 4.9.0 app validation: checksum and SHA-256 passed, 2,537,744 bytes.
Host tests/feedback.cpp passed with UBSan. At 70%, PCM RMS compared with 0.1.5: Soka 1.98687x, chime 2.00006x. At 100% chime 1.48927x. Checked mixing, extreme samples, full and partial buffers, RMS/peak limits, volume steps and mute.
No hardware tests or acoustic/electrical measurements.

# 0.1.5 — 2026-12-21

- ESP32-S3 target build using the same direct Arduino 2.0.17 recipe as 0.1.3. esptool 4.9.0: valid checksum and SHA-256. App size: 2,537,152 bytes.
- Host tests: core, nmea and feedback passed. Sample 2100216.wav at 70%: digital RMS ratio 3.00072 (+9.54 dB) versus 0.1.4. Tested beep duration and mixing at 8, 16, 22.05, 44.1 and 48 kHz, mute and volume range, timeout and rollover.
- No physical LCD, loudness, output power or GPS acquisition tests. GPS acquisition settings are unchanged.

# 0.1.4 — 2026-12-19
ESP32-S3 build passed with the same toolchain as 0.1.3. esptool image checksum and hash valid.
Host tests: consecutive 5 and 10 minute deadlines, station change, GPS loss/recovery, legacy SD setting, rollover.
Mocked notification branch checked all four BELL/ANN combinations for periodic and station-change events, including LCD and menu state. No on-device or acoustic test.

# 0.1.3 — 2026-12-19
- ESP32-S3 firmware built with Espressif Xtensa GCC 8.4 (2021r2 patch5), Arduino-ESP32 2.0.17 platform recipes, LovyanGFX 1.2.7, TinyGPSPlus 1.1.0. Direct build with these dependencies; PlatformIO registry unavailable on the build host.
- esptool 4.9.0: bootloader and 2,531,072-byte app image checksum and hash valid. Original bootloader and partition table verified. Full image contents compared at 0, 0x8000, 0xe000 and 0x10000.
- Host tests passed: NMEA RMC/GGA parsing, UTC→JST conversion, lost signal, stale timestamps, midnight and millis rollover, GPS resync. Navigation kept 草加 through loss without stale alerts. Station lookup, hysteresis, repeat, WAV parser and 9,372 station CSV records passed.
- Windows flasher Python command dry run with mocked subprocess: 9 and COM9 select COM9, app-only update at 0x10000. Initial flash selects full image at 0.
- No physical flashing, LCD, GPS or audio test of 0.1.3. For a quick LCD check use the menu's 駅名標の見本 before first fix. For a live test, confirm a station outdoors and move indoors until the pin changes. The time should continue without a new announcement from stale coordinates.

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

## 0.2.7用 キャラ保存版（2026-12-30）

- 関東r4の原画ZIPと0.2.7の更新ZIP、リポジトリのSHA256SUMS.txtで、両レイアウト35枚ずつの内容が一致。北海道・東北r3の両レイアウト26枚ずつも内蔵マニフェストと照合。
- SD復元用ZIPの59駅61人×2組はファイル名の重複なし。全122枚のEKC1ヘッダ、駅コード、サイズ、FNV-1a、展開後のバイト一致を確認。r2からr3へのPC上のパック試験は各レイアウト12枚更新・14枚保持、再適用で26枚保持。北海道・東北の実機・実走は未確認。

## 0.2.7用 北陸追加カード（2026-12-30）

- 富山3人、石川2人、福井7人。PC上のCardPackテストで両レイアウトとも既存74枚を変更せず12枚を追加し、再適用時は12枚を保持。北陸版の実機USB更新・実走は未確認。
- SD復元版は84駅86人×2組。全172枚のEKC1ヘッダー、駅コード、サイズ、索引のSHA-256を照合し、展開後に旧74人版・北陸版の各ファイルとバイト単位で一致することを確認。

## 0.2.7用 新潟・長野追加カード（2026-12-30）

- 承認版13人の個別原画、駅コード、駅名大・同サイズを保存。PC上のCardPackテストで両レイアウトとも13枚追加・既存61枚のバイト一致、再適用時は13枚保持。新潟・長野版の実機USB更新・実走は未確認。
- 72駅74人のSD復元用ZIPは2組148枚。旧61人版・新規13人版と展開後の全バイト、索引のSHA-256、各EKC1ヘッダーの駅コードとサイズを照合。

## 0.2.7用 北海道・東北追加カード r1（2026-12-29）

- 26駅の駅コードを reference/station.csv と照合。関東35枚と同名ファイルなし。両レイアウトとも1枚90,444バイト（EKC1、314×144 RGB565）。全52ファイルを0.2.7の CharacterCard::decode で読み込み、FNV、帯の色置換、中央の白丸を確認。
- 追加ZIPの tools/flash.py と tools/sd_update.py で生成した各2,352,504バイトのパックを、0.2.7の tests/pack.cpp の期待件数を26に変更したホスト試験に通した。CRC破損時は書き込み前に中断。新規26枚、同一パック再適用で26枚一致、破損ファイルを1枚だけ置換。既存の江見カードと設定の内容を維持。
- USB応答とesptoolを模擬し、COM番号入力・選択肢1/2・書込先0x380000・ステージ確認失敗時の中止を確認。実機USB、実カード、今回の26駅の走行は未確認。関東版の実走結果とは区別する。

## 0.2.7用 東海・山梨追加カード（2026-12-30）

- 静岡6人、愛知7人、岐阜2人、三重4人、山梨4人。19駅23人、蓮台寺の2枚目がペアのため22枚。地域版ZIPの82ファイルを承認時のデータと照合。
- PC上で駅名大・同サイズの両方をCardPackで確認。既存86枚を変更せず22枚を追加し、再適用で22枚を保持。単独差し替え用4ファイルは別途形式を検証。実機でのUSB転送・実走は未確認。
- SD復元版は103駅109人で108枚×2組。216枚のEKC1ヘッダー、サイズ、駅コード、内部チェックサムと索引のSHA-256を検証。旧86人版および追加版とバイト単位で一致。

## 0.2.7用 関西追加カード（2026-12-30）

- 滋賀2人、京都5人、大阪6人、兵庫4人、奈良4人、和歌山3人。巽レンは北巽・南巽で別の表情を使い、25駅24人・25枚。地域版ZIPの85ファイルを承認時のデータと照合。
- PC上で駅名大・同サイズの両方をCardPackで確認。既存108枚を維持して25枚を追加し、再適用時は25枚すべてを保持。関西版の実機USB転送・実走は未確認。
- SD復元版は128駅133人・133枚×2組。索引は巽レンの2駅と蓮台寺のペアをそれぞれ別行で記録し、計134行（見出しを除く）。266枚のEKCを旧109人版および関西版とバイト単位で照合し、形式・駅コード・チェックサム・索引のSHA-256を検証。

## 0.2.7用 中国地方追加カード r2（2026-12-30）

- 鳥取3人、島根3人、岡山2人、広島4人、山口2人。美談に2人を割り当て、13駅14人・14枚。地域版ZIPの全52ファイルを承認版と照合。
- PC上で駅名大・同サイズとも、関西までの133枚を保持して14枚を追加。初版からの更新では8枚を差し替え、残る6枚を保持。再適用時は14枚すべてを保持。実機USB転送・実走は未確認。
- SD復元版は141駅147人・147枚×2組。索引は巽レンの2駅と蓮台寺のペアをそれぞれ別行で記録し、見出しを除き148行。294枚のEKCを旧133人版および中国地方r2版とバイト単位で照合し、形式・駅コード・チェックサム・索引のSHA-256を検証。

## 0.2.7用 四国追加カード r2（2026-12-30）

- 徳島2人、香川1人、愛媛3人、高知4人。新居浜に2人を割り当て、9駅10人・10枚。四国版ZIPの全40ファイルを承認版と照合。
- PC上で駅名大・同サイズとも、中国地方までの147枚を保持して10枚を追加。初版から同じ文字サイズで更新するとJR高知駅のいさな1枚を追加し、9枚を保持。再適用では10枚すべてを保持。実機USB転送・実走は未確認。
- SD復元版は150駅157人・157枚×2組。索引は巽レンの2駅と蓮台寺のペアをそれぞれ別行で記録し、見出しを除き158行。314枚のEKCを旧147人版および四国r2版とバイト単位で照合し、形式・駅コード・チェックサム・索引のSHA-256を検証。
