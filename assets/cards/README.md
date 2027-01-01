# えきめもぉっち｜0.3.1 全国版と地域別原画（2027-01-01）

[188人の駅コード・元絵・ファイル名・SHA-256](index.csv)｜[関東の駅割り当て](../../docs/Kanto_35.csv)｜[北海道・東北の駅割り当て](../../docs/North_26.csv)｜[新潟・長野の駅割り当て](../../docs/Niigata_Nagano_13.csv)｜[北陸の駅割り当て](../../docs/Hokuriku_12.csv)｜[東海・山梨の駅割り当て](../../docs/Tokai_Yamanashi_23.csv)｜[関西の駅割り当て](../../docs/Kansai_24.csv)｜[中国地方の駅割り当て](../../docs/Chugoku_14.csv)｜[四国の駅割り当て](../../docs/Shikoku_10.csv)｜[九州・沖縄](../../docs/Kyushu_Okinawa_19.csv)

| 地域 | 採用版 | 実機用 | 制作用 |
| --- | --- | --- | --- |
| 0.3.1追加分 極楽駅（岐阜） | No.171 極楽ゆずき | [本体＋全国188枚](../../downloads/EkiW_031_Update.zip) | [透過原画](additions031/)・[割り当て](../../downloads/EkiW_031_additions.csv)・[表示見本](../../downloads/EkiW_031_Yuzuki.png) |
| 0.3.0追加分 10駅11人（東京は既存駅） | r4 | [本体＋全国187枚](../../downloads/EkiW_030_Update.zip) | [透過原画](additions030/)・[割り当て](../../downloads/EkiW_030_additions.csv)・[駅名大](../../downloads/EkiW_030_station.png)・[同サイズ](../../downloads/EkiW_030_equal.png) |
| 関東 33駅35人 | r4 | [本体＋関東のUSB更新](../../downloads/EkiW_027_Update.zip) | [35人の個別原画・表示見本・音声時間表・EKC](kanto/EkiW_025_Kanto35_r4.zip) |
| 北海道・東北 26駅26人 | r3 | [追加カードのUSB更新](../../downloads/EkiW_027_North_r3.zip) | [採用した原画シート7枚](north/)・[駅名大の見本](../../downloads/North_26_r3.png) |
| 新潟・長野 13駅13人 | r1 | [追加カードのUSB更新](../../downloads/EkiW_027_Niigata_Nagano.zip) | [13人の個別原画](niigata-nagano/)・[駅名大](../../downloads/Niigata_Nagano_13_station.png)・[同サイズ](../../downloads/Niigata_Nagano_13_equal.png) |
| 北陸 12駅12人 | r1 | [追加カードのUSB更新](../../downloads/EkiW_027_Hokuriku.zip) | [12人の個別原画](hokuriku/)・[駅名大](../../downloads/Hokuriku_12_station.png)・[同サイズ](../../downloads/Hokuriku_12_equal.png) |
| 東海・山梨 19駅23人 | r1 | [追加カードのUSB更新](../../downloads/EkiW_027_Tokai_Yamanashi.zip) | [23人の個別原画とペア原画](tokai-yamanashi/)・[駅名大](../../downloads/Tokai_Yamanashi_23_station.png)・[同サイズ](../../downloads/Tokai_Yamanashi_23_equal.png) |
| 関西 25駅24人 | r1 | [追加カードのUSB更新](../../downloads/EkiW_027_Kansai.zip) | [表情違いを含む25枚の原画](kansai/)・[駅名大](../../downloads/Kansai_24_station.png)・[同サイズ](../../downloads/Kansai_24_equal.png) |
| 中国地方 13駅14人 | r2 | [追加カードのUSB更新](../../downloads/EkiW_027_Chugoku_r2.zip) | [14人の個別原画](chugoku/)・[駅名大](../../downloads/Chugoku_14_r2_station.png)・[同サイズ](../../downloads/Chugoku_14_r2_equal.png) |
| 四国 9駅10人 | r2 | [追加カードのUSB更新](../../downloads/EkiW_027_Shikoku_r2.zip) | [10人の個別原画](shikoku/)・[駅名大](../../downloads/Shikoku_10_r2_station.png)・[同サイズ](../../downloads/Shikoku_10_r2_equal.png) |
| 九州・沖縄 19駅19人 | r2 | [追加カードのUSB更新](../../downloads/EkiW_027_Kyushu_Okinawa_r2.zip) | [個別原画](kyushu-okinawa/)・[駅名大](../../downloads/Kyushu_Okinawa_19_r2_station.png)・[同サイズ](../../downloads/Kyushu_Okinawa_19_r2_equal.png) |

## 復元方法（179駅188人・188枚）

- **microSDに直接コピー**：[188人一括版](../../downloads/EkiW_031_Cards188_SD.zip)を展開し、station（駅名大）またはequal（文字同寸）の一方を選びます。電源を切って取り出したSDの `/ekimemo/cards/` へ、選んだ方の `ekimemo/cards/` 内の188ファイルを追加・上書きします。音声・設定などは別です。カードの初期化や既存フォルダーの削除は不要です。
- **USB**：[全国版0.3.1](../../downloads/EkiW_031_Update.zip)の UPDATE_WINDOWS.cmd で一括更新。0.2.7のまま特定地域だけ追加したい場合は上表の地域別ZIPを使用します。
- **九州・沖縄**：博多にみつる、首里にいちほ、阿蘇白川にあそ。大分のおとはと那覇空港のれいるは仮設定です。
- **関東原画**：ファイル名の025は原画作成当時の版です。中の art は420×420の個別PNG、station と equal は画面見本。2種類のEKCは0.2.7同梱版と全70枚が一致します。導入時は上記の実機用を使ってください。
- **北海道・東北原画**：index.csv の # は左上から右へ数え、次の段に進む1始まりの位置です。r1-baseのみ3列、それ以外は2列。採用したのはr1から3人、r2から11人、r3から12人。シートの旧案・別表情は使いません。実機向けの切り取りと配置はr3のEKCを基準にしてください。
- **東海・山梨**：こどもの国（愛知）はマツカとウシオ、阿下喜はニナとケイ。蓮台寺の2枚目は[ナギサ・ミナトのペア原画](tokai-yamanashi/9950115_蓮台寺ナギサ・ミナト.png)を使用するため、索引では2人が同じファイルとハッシュを共有します。単独に戻す場合は地域版ZIPの optional/nagisa または optional/minato の該当レイアウトから 9950115_2.ekc を上書きします。
- **関西**：巽レンは北巽（笑顔）と南巽（ウインク）の2枚。駅ごとに索引を分け、人数は1人と数えます。木屋はかりは向日町、花形ひかるは我孫子道に仮設定しています。
- **中国地方**：初版からシャルロッテ、みづほ、つむぎ、ほたる、ちづ、みこと、ひめ、せとらの8人を描き直したr2。美談はみこと（9970207.ekc）、くに（9970207_2.ekc）の順です。江波・観音町は広島県、山口は山口県。備後ひばりは備後西城に仮設定しています。
- **四国**：新居浜はいずな（1180631.ekc）→ ありす（1180631_2.ekc）。いさな（EC02）はJR高知駅（1180134.ekc）で表示し、高知駅前では表示しません。朝倉あさみはとさでん交通の朝倉（9981820.ekc）です。
- **整合性**：ルートの SHA256SUMS.txt でZIPと原画、index.csv で展開後の各EKCを照合できます。2枚目のファイル名は末尾が `_2.ekc` です。[以前の157人一括版](../../downloads/EkiW_027_Cards157_SD.zip)・[147人一括版](../../downloads/EkiW_027_Cards147_SD.zip)・[133人一括版](../../downloads/EkiW_027_Cards133_SD.zip)・[109人一括版](../../downloads/EkiW_027_Cards109_SD.zip)・[86人一括版](../../downloads/EkiW_027_Cards86_SD.zip)・[74人一括版](../../downloads/EkiW_027_Cards74_SD.zip)と[61人一括版](../../downloads/EkiW_027_Cards61_SD.zip)も保存しています。旧版の EkiW_027_North_Lite.zip と North_26.jpg はr1の記録です。

イラストは個人用の非公式作品です。駅データの出典・利用条件は [DATA_LICENSE.md](../../DATA_LICENSE.md) を参照してください。
