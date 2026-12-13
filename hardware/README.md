# 43 × 43 mm 専用基板

gerber/ に単板の製造データと、同一基板を2×2に並べた86 × 86 mmのVカット版を収録。面付け版は単板と別製品として注文します。parts/ はKiCadの部品ライブラリ、ロゴ、モデルです。完成基板の編集用 .kicad_pcb / .kicad_sch は未収録です。

| 信号 | ESP側 |
|---|---|
| GPS TX → ESP RX / ESP TX → GPS RX | GPIO2 / GPIO3 |
| GPS RESET | GPIO4 |
| MAX98357A BCLK / LRC / DIN | GPIO5 / GPIO6 / GPIO7 |
| BELL / ANN スライド（GNDでON） | GPIO8 / GPIO9 |
| VOL＋ / VOL－ | GPIO10 / GPIO11 |

J1＝外部5V、J2＝GND。PCのUSBで給電する際は外部5Vを外すこと。GPS電源は3.3V。スピーカーはアンプのSPK＋とSPK－間に接続し、SPK－をGNDにつながないこと。

Waveshareのシンボル／フットプリントは parts/ に展開済みです。3Dモデルと資料を含む元のZIPは、python hardware/parts/Waveshare_archive/restore.py で再結合できます（SHA-256検証付き）。
