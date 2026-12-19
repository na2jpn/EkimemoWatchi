# 全国版 microSD

[全国版SDパックの保存済みZIP](https://chatgpt.com/library?file_id=libfile_9891da0a13a88191a5de374ccb7ca7cc&account_id=personal)（元のChatGPTアカウントで取得）。サイズ 493,777,905 バイト。SHA-256: e41e9bff488fae2dcd6237f870139e5a72049be339465dfe51918a069a376e29。

FAT32のmicroSDHCに、展開した `ekimemo` フォルダーを直下にコピーします。全9,372駅、PCM16モノラル16 kHz。駅名・座標・通知の判定はSDなしでも動作します。音声はSDから再生します。SDデータの出典は [DATA_LICENSE.md](../DATA_LICENSE.md)、声は [HTS Voice Mei](../sdcard/ekimemo/AUDIO_CREDITS.txt)。

0.1.4では、保存済みZIPの `repeat_seconds=360` を旧初期値として300秒に読み替えます。再生成するカードは `repeat_seconds=300` です。設定ファイルの変更に伴い、再生成したZIP全体のハッシュは上記の保存済みZIPと異なります。音声の照合値は従来どおりです。

## 自分で再生成する

Python 3.12の仮想環境でリポジトリ直下から以下を実行します。音声モデルと辞書はPythonパッケージに含まれます。合成はローカルで行います。

```
python -m pip install -r tools/requirements-voice.txt
python tools/build_sd_pack.py
```

現在のOSとライブラリで生成したPCMを保存済みのファイル別SHA-256と比較します。標準出力に相違件数を表示します。全駅がそろった ZIP が dist/ にできます。ハッシュが異なる場合は同一の録音として配布せず個別に確認してください。

## 実機で試す

ファーム0.1.4で、音量の＋／－を同時長押し → ＋を3回 →「駅名音声を確認」で短く同時押し。GPS測位前は草加を再生します。スピーカーとSDが必要です。通常通知を音声付きにするにはANNをONにします。
