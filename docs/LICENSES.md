# 使用素材・書体・ビルドツール

## エンディングの歌

「青へ、緑より」（演奏と歌 Suno）の変換済み PCM は、本作を遊ぶため、またはビルドするために再配布できます。別の作品への流用はできません。

## 美咲ゴシック

美咲ゴシック 8×8（美咲フォント 2021-05-05版）。Copyright(C) 2002-2021 Num Kadoma。

配布元は [美咲フォントの X11 BDF 配布ページ](https://littlelimit.net/misaki.htm)。
配布物中の `misaki_gothic.bdf` を環境変数 `MISAKI_BDF` で指定し、
`python tools/gen_text.py` を実行すると ROM に使うタイルが生成される。

同梱 misaki.txt の「ライセンス」原文

```text
　These fonts are free softwares.
　Unlimited permission is granted to use, copy, and distribute it, with or without modification, either commercially and noncommercially.
　THESE FONTS ARE PROVIDED "AS IS" WITHOUT WARRANTY.

　これらのフォントはフリー（自由な）ソフトウエアです。
　あらゆる改変の有無に関わらず、また商業的な利用であっても、自由にご利用、複製、再配布することができますが、全て無保証とさせていただきます。
```

## GBDK-2020

GBDK-2020 4.6.0 を使用。GBDK ライブラリの GPLv2 リンク例外と、
ツールごとのライセンスは配布物の `licenses/` に記載されている。
リンク例外の原文は配布物の `licenses/LICENSE_GPLV2_LE`。
[GBDK-2020 配布元](https://github.com/gbdk-2020/gbdk-2020/releases)
