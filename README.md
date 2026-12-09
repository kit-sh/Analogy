# Analogy

学習済みニューラルネットワーク（ONNX）で波形を生成する、モノフォニックのソフトウェアシンセサイザーです。VST3 と スタンドアロンアプリ（macOS）として動作します。
モデルから生成される独自の倍音・質感、ベロシティによって変わる波形の揺らぎを活かし、暖かみのあるリードやベースサウンドを作ることができます。

[![Demo Video](https://img.youtube.com/vi/p0CDdE5XAfU/maxresdefault.jpg)](https://www.youtube.com/watch?v=p0CDdE5XAfU)

## 特徴

- **モデルで波形を生成する2オシレータ**：基本的な波形を学習したモデルが1周期分の波形を出力。Oct / Pitch / Fine / Level を個別に調整でき、生成された波形は画面に表示されます
- **フィルター**：Cutoff / Resonance と、専用のエンベロープ
- **ボリュームエンベロープ**（ADSR）
- **LFO**：波形（Sine / Triangle / Saw / Square）、Rate、Depth、Fade、Delay、Key Sync。ピッチ・カットオフ・音量それぞれにかけるかどうか個別に選択します。
- **グライド**、**ピッチベンド**、**マスターボリューム**
- **Boost** モデルに入力されるベロシティの値を変化させることで、出力される波形を変化させることができます。
- **プリセット**の保存・読み込み・削除
- 画面上の鍵盤と、外部 MIDI キーボードの両方で演奏できます

## 仕組み

- モデルの入力は位相に相当する値とベロシティの2つで、出力は2048サンプルの1周期分の波形です。学習時は位相を様々な値にし実行時は位相を 0.0 に固定して推論することで、ちょうど良い不完全さを生み出しています。
- 鍵盤を押したときに推論を行い、できた波形テーブルを線形補間で読み出して発音します

## 動作環境

- macOS 12 以降（**Apple Silicon のみ**）
- 形式：VST3 / スタンドアロン
- 動作確認：pluginval（strictness level 5）、FL STUDIO 2025、Bitwig Studio 6
- バージョン：JUCE 9.0.4、ONNX Runtime 1.30.1

## インストール

[Releases](https://github.com/kit-sh/Analogy/releases/tag/ver.1.1.0) から zip をダウンロードしてください。
公証がないので、使用する場合は設定から許可するか以下の手順を踏んで頂く必要があります。

**VST3**

```bash
# 展開した Analogy.vst3 を以下に置く
~/Library/Audio/Plug-Ins/VST3/

# 隔離属性を削除
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Analogy.vst3
```

置いたあと、DAW でプラグインを再スキャンしてください。

**スタンドアロン**

`Analogy.app` を `/Applications` などに置き、右クリックして「開く」を選びます。
または先程と同様にの手順を踏んで頂く必要があります。

```bash
xattr -dr com.apple.quarantine /Applications/Analogy.app
```

スタンドアロンで外部MIDIキーボードを使う場合は、起動後に `Options` でMIDI入力デバイスを有効にしてください。

## ビルド方法

必要なもの：CMake 3.22 以上、Xcode のコマンドラインツール

```bash
git clone --recurse-submodules https://github.com/kit-sh/Analogy.git
cd Analogy
```

**ONNX Runtime**：[公式の Releases](https://github.com/microsoft/onnxruntime/releases) から、macOS arm64のパッケージをダウンロードして、`lib/onnxruntime` に展開してください。次のファイルがあれば大丈夫だと思います。

```
lib/onnxruntime/include/onnxruntime_cxx_api.h
lib/onnxruntime/lib/libonnxruntime.dylib
```

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Analogy_Standalone Analogy_VST3
```


## 実装で工夫した点

**オブジェクト寿命とメモリ管理の最適化**
   - `Ort::Env` および `Ort::Session` の所有権を `AudioProcessor` 側に集約し、`SynthVoice` からは非所有ポインタ（`Ort::Session*`）で参照する構成に分離。
   - C++のメンバ破棄順序（宣言の逆順）を考慮し、`Ort::Env` → `Ort::Session` 配列 → `SynthVoice` の順に宣言することで、終了時のセグメンテーション違反（Exit code 139 / 138）を解消。

**スレッドセーフなONNXモデルの動的切り替え**
   - モデルのロードおよび `Ort::Session` の初期化はロック外で事前に実行し、ポインタ差し替えの一瞬のみ `juce::ScopedLock` で保護。`try-catch` による例外安全と合わせて、音切れやクラッシュを防ぎながらモデルを切り替え可能。

**クリックノイズの対策**
   - 鍵盤を重ねて弾いたときや、リリース中に次の音を弾いたときに出る、プツッというノイズを減らしました。エンベロープは、0 に戻さず現在の値から再開します。位相もリセットしません。LFO の出力、マスターボリューム、LFO の行き先のオン・オフには、スムージングをかけています。

**モノシンセとしての鍵盤の扱い**
   - 押されている鍵盤を覚えておき、最後に押した鍵を優先します。鍵盤が重なっているときは、エンベロープを再トリガーせず（レガート）、音程だけを滑らかに変えます。離したときに、まだ押されている鍵があれば、その音程に戻ります。

**モデルの読み込みをオーディオスレッドから分離する**
   - モデルの選択は、パラメーターとして管理しています。変更の通知を、メッセージスレッドに回して読み込み、完成したセッションの差し替えだけを、短いロックの中で行います。重い読み込み中も、音が途切れません。

**プリセットを壊れにくくする**
   - 状態は、パラメーターの値を XMLに書き出して保存します。モデルの選択は、番号に加えてファイル名も保存し、読み込むときに名前から探し直します。あとからモデルを増やしても、同じモデルが選ばれます。読み込み前に全パラメーターをデフォルトに戻すので、あとから足した項目が、前の値のまま残ることはありません。


## 既知の制限・今後の課題

- **推論をオーディオスレッドで行っています。** 鍵盤を押したときに推論するため、モデルが重いと、一瞬音が途切れることがあります。推論を別スレッドで行う、または、結果をキャッシュする形に改善する予定です
- 波形の表示は、鍵盤を押したときに更新されます（モデルを選んだだけでは変わりません）
- DAW のセッションに保存されるモデルの選択は番号です（プリセットはファイル名で照合します）。モデルのファイルを増減すると、古いセッションで別のモデルになることがあります
- モノフォニックです
- Apple Silicon専用で、Intel Macには未対応です
- 署名は仮署名で、公証は受けていません

## モデルについて

同梱の `.onnx`（`Models/`）は、スクリプトでその場で生成したサイン波・のこぎり波・矩形波・三角波のシンプルな波形だけで学習した自作のモデルです。外部のデータセットや、他者の音源は使用していません。

ファイル名は `synth_<波形>_<構造>_ep<エポック数>`という形式で、以下のようになっています。

| 部分 | 意味 |
|---|---|
| `sin` / `saw` / `square` / `triangle` | 学習した波形の種類 |
| `conv` / `mlp` | ネットワークの構造（畳み込み／全結合） |
| `ep150` など | 学習のエポック数 |
| `over` / `under` | 明らかに過学習、過小適合の場合に付けています |

自作のモデルを使用する場合、（位相(0.0〜1.0), ベロシティ(0.0〜1.0))を入力として2048サンプルの波形を出力するようにしてください。

## ライセンス

- ソースコード：AGPL-3.0（`LICENSE` を参照）
- 同梱モデル（`Models/`）：自作。ソースコードと同じ AGPL-3.0 で配布します
- 使用ライブラリ：[JUCE](https://juce.com/)（AGPL-3.0）、[ONNX Runtime](https://github.com/microsoft/onnxruntime)（MIT）


VST is a trademark of Steinberg Media Technologies GmbH, registered in Europe and other countries.

## 免責事項

本ソフトウェアは無保証で提供します（AGPL-3.0 の無保証・責任の制限の条項も参照してください）。使用によって生じた不具合や損害（データの損失、機器の損傷、聴覚への影響などを含む）について、作者は責任を負いません。ご自身の責任でお使いください。

音量が大きくなることがあるので、初めて鳴らすときは出力（Master）を下げ、スピーカーやヘッドホンの音量を小さくしてから確認してください。

## 生成AIの使用

一部のシステム部分のコーディング、GUIの周りの作成にLLMを使用しています。

## 作者

Shunsuke Kita / [GitHub](https://github.com/kit-sh) 
