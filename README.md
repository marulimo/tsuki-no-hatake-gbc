# Tsuki no Hatake | 月のはたけ

An offline Game Boy Color port of the original moon-farming puzzle.  
Water crops with air, grow chain reactions, and meet seven daily goals.  
Get the cartridge ROM from Releases, or build it with GBDK-2020.

## 月のはたけ ゲームボーイカラー版

月に不時着した主人公が、空気で作物を育てるパズルです。7日間、毎日の目標に挑みます。記録や音の設定はカートリッジに保存されます。エンディングでは「青へ、緑より」（演奏と歌 Suno）の録音が流れ、クリアすると「むずかしい」と「つきで ひゃくにち」が開きます。

[ブラウザーで遊べる Web 版](https://maru.limo/games/tsuki-no-hatake/)

![題の画面](docs/img/title.png)
![4株の連鎖と得点の式](docs/img/field.png)
![コロの店](docs/img/shop.png)

## 遊び方

作物のマスに空気を注ぎ、丸が全部うまると実ります。実った作物はとなりのマスに空気を吐くので、「あと1」のマスを並べると連鎖します。一度にたくさん実らせるほど点が増えます。目標に届くとタンクに残った空気がボンベに入り、翌日に向けて店で道具を買えます。

| ボタン | 操作 |
| --- | --- |
| 十字ボタン | 畑のマスやメニューを選ぶ |
| A | 注ぐ、決める、文を送る。連鎖の演出中は早送り |
| B | 作物の説明、店の説明の次ページ、メニューから戻る |
| SELECT | 畑で送風機を選ぶ。Aで確定 |
| START | 畑や店で一時停止、会話の場面をとばす |

## ROM の入手と起動

GitHub の [Releases](../../releases) から `tsuki-no-hatake.gbc` を入手します。自分でビルドした場合は `build/tsuki-no-hatake.gbc` を使います。

[SameBoy](https://sameboy.github.io/) などゲームボーイカラー対応のエミュレーターで `.gbc` ファイルを開きます。機種を指定する場合は Game Boy Color を選びます。キー割り当てはエミュレーターの設定で確認できます。

### ModRetro Chromatic

このカートリッジの形式はカラー専用、MBC5 + RAM + BATTERY（0x1B）、セーブ RAM 8 KiB、ROM 2 MiB です。書きこみには Codex Cartridge を使います。公式ガイドに沿って準備してください。[ModRetro の公式ガイド](https://support.modretro.com/en_us/chromatic-codex-edition-quickstart-guide-By1iOlcMg)

1. Chromatic Firmware Updater を使い、USB 接続した Chromatic 本体のファームウェアを更新します。
2. Updater で `Ctrl+I`（macOS は `Cmd+I`）を押し、Codex Edition のアクティベーションコードを入力して開発者モードを有効にします。
3. Codex Cartridge を装着し、公式ガイドの手順で `tsuki-no-hatake.gbc` を書きこみます。

## ビルド

GBDK-2020 4.6.0 と Python 3.13 を使います。生成済みの表・タイル・譜面・歌の 4 ビット PCM は `src/gen/` にあり、Web 版を持っていなくてもビルドできます。生成済みデータでビルドするときは Python の標準ライブラリと GBDK があれば足ります。[GBDK-2020 の配布ページ](https://github.com/gbdk-2020/gbdk-2020/releases)

PowerShell の例

```powershell
$env:GBDK_HOME = 'path/to/gbdk'
python tools/build_rom.py
python tools/check_rom.py build/tsuki-no-hatake.gbc
```

`GBDK_HOME` の既定値は `work/gbdk` です。Web 版の正本から生成し直す場合は Pillow、NumPy、Node.js、PATH 上の ffmpeg、美咲ゴシックの BDF も用意します。配布ファイルを展開し、`misaki_gothic.bdf` を指定します。[美咲フォントの X11 BDF 配布ページ](https://littlelimit.net/misaki.htm)

```powershell
python -m pip install Pillow numpy
$env:MISAKI_BDF = 'path/to/misaki_gothic.bdf'
$env:WEB_SRC = 'path/to/web'
python tools/build_rom.py
Remove-Item Env:WEB_SRC
```

## 検査

ルールの照合とボタン操作の再生は、`tools/oracle/` に同梱した Web 版の JavaScript を Node.js で実行します。PyBoy を使う検査には PyBoy と Pillow が必要です。文の検査と色差の計測には `MISAKI_BDF`、譜面と歌の照合には `WEB_SRC` を設定します。歌の検査には NumPy と ffmpeg も使います。

```powershell
$env:PYTHONDONTWRITEBYTECODE = '1'
python tools/build_rom.py
python tools/check_rom.py build/tsuki-no-hatake.gbc
python tools/test_rules.py
python tools/play_through.py
python tools/test_input.py
python tools/shots.py
python tools/gen_text.py --check
python tools/check_public.py
python tools/test_audio.py
python tools/test_song.py
python tools/test_rom_regressions.py
python tools/gen_scenes.py --report
python tools/gen_crops.py --preview
```

写真は `evidence/shots/` と `evidence/play/`、畑の曲とエンディングの歌の WAV は `evidence/audio/` に出力されます。

## ライセンス

- `src/`（`src/gen/` を除く）と `tools/` のプログラムには [MIT ライセンス](LICENSE) が適用されます。`tools/oracle/` には Web 版と同じルールの写しを収録しており、こちらも MIT です。
- `assets/`、`data/`、`docs/img/`、`evidence/`、`src/gen/` に含まれる絵・文・曲とその変換物（「青へ、緑より」の 4 ビット PCM を含む）、およびビルドした ROM は、本作を遊ぶため、またはビルドするために再配布できます。別の作品への流用はできません。
- 書体とツールチェーン固有のライセンスは [使用書体とビルドツール](docs/LICENSES.md) を参照してください。
