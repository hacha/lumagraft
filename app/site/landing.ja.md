# LUMAGRAFT

Lumagraft は、M-VAVE FM-1 をビデオシンセサイザーにするファームウェアです。小さなノードをつないだ鎖で映像をその場で組み立て、ノブと鍵盤で演奏します。映像は FM-1 の画面に出るほか、USB カメラとしてコンピューターに送られます。音は出ません。

ライブコーディングのビデオシンセ [hydra](https://hydra.ojack.xyz)（Olivia Jack 作）の強い影響を受けていて、ノードは hydra の関数にならっています。画面に出る名前は、フォークの [hacha/hydra-synth](https://github.com/hacha/hydra-synth) にならっています。コードは書きません。鍵盤でノードを入れ、ノブで動かします。

![演奏中の FM-1 の画面。青と橙の波が万華鏡のように折り返された映像の下に、鎖 osc、kaleid、noi、mod と、kaleid のノブ 3 つが並んでいる](../manual/img/screen-playing.png "FM-1 の画面に映る Lumagraft")

これはバージョン {{VERSION}} です。インストールは自己責任です。

> **光の点滅:** Lumagraft は、速く点滅する映像を作ることがあります。光過敏性てんかんのある人に影響することがあります。見る人に知らせて、注意して使ってください。ブラウザーで試すときも同じです。[くわしくはマニュアルへ](../manual/ja/#s7)。

- [ブラウザーで試す](../emu/)。画面と操作パネルがここで動くので、FM-1 がなくてもかまいません。
- FM-1 を USB でつなぎ、Chrome か Edge から[インストール](../install/)します。
- [マニュアル](../manual/ja/)では、画面、操作、ノード、保存を説明しています。
- コマンドラインでインストールするときは、[{{PKG}} をダウンロード](../firmware/{{PKG}})します。サブモジュールを含めたソースのフォルダーで、ファイルの場所を指定して `python3 base/tools/fm1_install.py {{PKG}}` を実行します。mido と python-rtmidi が必要です。
- [ソース](https://github.com/hacha/lumagraft)は GPL-3.0-only です。

## できること

- 41 種類のノード（SOURCE、GEOMETRY、COLOR、BLEND、MODULATE の 5 グループ）を、24 個までの鎖に組む。
- 4 つのバッファーを混ぜる。映像を自分自身に戻すこともできる。
- 段の列、LFO、引き金の鍵でノブを動かす。
- ストロボ、フリーズ、グリッチなどのエフェクトをかける。
- テンポをタップする。MIDI クロックに合わせることもできる。
- 組んだ内容を 4 つのスロットに保存する。

## インストールの前に

**スロットの保存場所:** Lumagraft がスロットを置く場所に、ほかのファームウェアがデータを保存していることがあります。その場合、片方で保存すると、もう片方のデータを上書きしてしまいます。スロットのバックアップは、まだできません。マニュアルの[スロット](../manual/ja/#s14)を参照してください。

**純正ファームウェアに戻す:** M-VAVE からダウンロードしたファイルを使って、[インストーラー](../install/)で戻せます。Lumagraft を入れた FM-1 ではまだ確かめていません。マニュアルの[困ったとき](../manual/ja/#s15)を参照してください。

## クレジット

- [fm1-base](https://github.com/charlesvestal/fm1-base)（MPL-2.0）と felucca-bsp の上に作られていて、どちらも Leo Kuroshita（Hügelton Instruments）の Felucca に由来します。
- ノードは、Olivia Jack と貢献者たちの [hydra](https://github.com/hydra-synth/hydra) と、フォークの [hacha/hydra-synth](https://github.com/hacha/hydra-synth) の関数にならっています。コードは使っていません。
- Charles Vestal の fm1-base のテンプレートから始めました。テンプレートから取ったファイルは、MPL-2.0 の表記をそのまま残しています。
- JPEG エンコーダーと USB カメラは、[Synthesthetic](https://github.com/michaeljsmalley/synthesthetic)（GPL-3.0-only）に由来します。

M-VAVE と FM-1 はそれぞれの所有者の商標です。Lumagraft は M-VAVE とは関係ありません。
