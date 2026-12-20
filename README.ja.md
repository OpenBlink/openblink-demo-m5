# OpenBlink Demo M5 (日本語)

[![English](https://img.shields.io/badge/language-English-blue.svg)](README.md)
[![中文](https://img.shields.io/badge/language-中文-red.svg)](README.zh-CN.md)
[![日本語](https://img.shields.io/badge/language-日本語-green.svg)](README.ja.md)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/OpenBlink/openblink-demo-m5)

## OpenBlink とは

**_OpenBlink_** は **_ViXion Blink_** からフォークされたオープンソースプロジェクトです。

- 高い生産性を持つ軽量言語 Ruby を使用して組み込みデバイスを開発できます。
- プログラムの書き換えとデバッグコンソールは完全にワイヤレスです。（BluetoothLE）
- 書き換え時間は 0.1 秒未満で、マイクロプロセッサの再起動を必要としません。（これを「Blink」と呼んでいます）

## ビルドと書き込み

ESP-IDF 5.5 以降を `idf.py` または ESP-IDF の VS Code 拡張から使います。CI は ESP-IDF 5.5.7 を使用します。両機種のクリーンビルドを確認していないため、PlatformIO の設定は削除しました。

`src/idf_component.yml` の開発用 Git オーバーライドには Component Manager **3.1.3** を使います。ESP-IDF 5.5 用には専用の SDK を用意してください。標準では 2.x に固定されるため、有効化した SDK の `$IDF_PATH/tools/requirements/requirements.core.txt` で `idf-component-manager~=2.2` を `idf-component-manager==3.1.3` に置き換えてから実行します。

```sh
export IDF_PYTHON_CHECK_CONSTRAINTS=no
python -m pip install idf-component-manager==3.1.3
```

[mruby 4.1.1 のリリースアーカイブ](https://github.com/mruby/mruby/releases/download/4.1.1/mruby-4.1.1.tar.gz)を `rake` でビルドし、`bin` を `PATH` に追加します。`mrbc --version` が `RITE0400` を表示することを確認してください。組み込み Ruby バイトコードはビルド時に生成します。

```sh
git clone https://github.com/OpenBlink/openblink-demo-m5.git
cd openblink-demo-m5
idf.py set-target esp32s3  # M5 StampS3。M5 ATOM は esp32
idf.py build
idf.py -p PORT flash monitor
```

更新やロールバック時にフラッシュ全体を消去しないでください。新しい保存先は NVS の `openblink/slot1_v4` と `openblink/slot2_v4` です。旧キー `openblink/slot2` は読み取り専用で、新しいスロット 2 と初期化マーカーがない場合のみ参照します。RITE0300、破損、読み取りエラー時は保存データを残したまま工場プログラムを実行します。`Blink.factory_reset!` は新キーのみ消去し、旧キーへのフォールバックを無効化して再起動します。`R` は再起動のみです。NVS 区画は変更していません。15 KiB は転送上限であり、最大サイズの2件を保存できるとは限りません。

信頼できる **RITE0400** バイトコードのみ使用してください。開発用依存は [CVE-2026-86547 の修正](https://www.cve.org/CVERecord?id=CVE-2026-86547)前です。信頼できないバイトコードや接続相手には使用しないでください。Registry 公開は保留中です。

## ドキュメント

より詳細なドキュメントについては、[doc ディレクトリ](./doc)をご確認ください。
コードベースの理解を助ける AI 駆動の包括的なドキュメントは、[DeepWiki](https://deepwiki.com/OpenBlink/openblink-demo-m5)をご覧ください。

## mruby/c LED 制御 API

OpenBlink は mruby/c を通じて基板上の RGB LED を制御するためのシンプルな API を提供しています。

### 利用可能なクラスとメソッド

#### LED クラス

- `LED.set([r, g, b])` - RGB LED の色を設定します。各値は 0〜255 の間である必要があります。

### 例：LED 点滅コード

異なる色で LED を点滅させる簡単な例です：

```ruby
# RGB LED 点滅例
while true do
  # 赤
  LED.set([255, 0, 0])
  sleep 1

  # 緑
  LED.set([0, 255, 0])
  sleep 1

  # 青
  LED.set([0, 0, 255])
  sleep 1

end
```

この例は以下を示しています：

- `LED.set`メソッドを使用した RGB LED 色の設定
- RGB 値を指定するための配列の使用
