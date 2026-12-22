# ローカル制作ガイド

## 準備と動作確認（現在実行可能）

- Windows 11ではVisual Studio Build Toolsの「C++ によるデスクトップ開発」、CMake、Git、FFmpegを用意し、Developer PowerShellで作業します。ffmpeg.exe と ffprobe.exe のあるフォルダーをPATHに追加します。
- macOSでは未導入なら `xcode-select --install` を実行します。Homebrewを使う場合は `brew install cmake ffmpeg` で残りを導入します。

以下は両OS共通です。クローン済みならリポジトリ直下から3行目以降を実行します。

```sh
git clone https://github.com/junt74/ai-cinematic-pipeline.git
cd ai-cinematic-pipeline
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
ffmpeg -version
ffprobe -version
ffmpeg -hide_banner -h encoder=libx264
```

toolchain が Passed になればC++環境は準備完了です。最後のコマンドでエンコーダーが見つからない場合はlibx264対応のFFmpegを用意します。CMakeの生成器を変更するときは別のビルドディレクトリを指定してください。

## 3. 最小レンダラーを実装する

ここからはローカルでの開発仕様です。以下の previs コマンドは実装後に使えます。

1. src/previs.cpp を作り、CMakeLists.txt の末尾に `add_pipeline_tool(previs src/previs.cpp)` を追加します。引数はシーン名（test または pursuit）と出力ディレクトリの2つです。新規フォルダーを作成し、既存の連番があれば上書きせず終了させます。
2. 640×360、24 fps、10秒の test を作ります。フレーム番号 i は0〜239、時刻は `i / 24.0` 秒とし、PCの処理速度に依存させません。
3. Y軸を上、+Zを進行方向とします。地面は y=0、箱の中心は (0, 0.6, 0)、幅・高さ・奥行きは (1, 1.2, 2) m。カメラは (−4, 2, −6) から (4, 2, −6) へ移動し、箱の中心を注視します。
4. 垂直画角45度で透視投影します。箱の各面を三角形2枚に分け、カメラ手前の近クリップ面で切り、深度バッファで前後を判定します。地面は画素からの視線と平面の交点で描いても構いません。面ごとに明度を変え、背景は単色にします。
5. バイナリモードで frame_0000.ppm から連番保存します。ヘッダーは `P6\n640 360\n255\n`、続けて左上から行順にRGB各8ビットを書きます。書き込み失敗は終了コードで通知します。連番は10秒で約166 MBです。

準備欄のCMake構成とビルドを再実行します。WindowsのVisual Studio生成器では次を使います。

```powershell
.\build\Release\previs.exe test output/test
```

macOSのMakefilesやNinjaでは次を使います。Windowsの単一構成生成器では build 直下の previs.exe を使います。

```sh
./build/previs test output/test
```

両OS共通でMP4に変換し、実際に読めるフレーム数を確認します。

```sh
ffmpeg -n -framerate 24 -start_number 0 -i output/test/frame_%04d.ppm -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart output/test.mp4
ffprobe -v error -select_streams v:0 -count_frames -show_entries stream=width,height,avg_frame_rate,nb_read_frames,duration output/test.mp4
```

640×360、24/1、240枚、10秒が合格条件です。先頭・中央・末尾で箱の左右の見え方が切り替わり、接地面が浮かず、裏面が透けないか確認します。再試行時は連番とMP4の両方に新しい出力名を使います。

## 4. DESERT PURSUIT を撮る

test の描画処理を再利用し、pursuit に20秒（0〜479枚目）のワンカットを追加します。オレンジの箱が主人公、黒い箱が追跡車です。主人公の中心を (0, 0.6, 20t) とし、以下は主人公からの相対位置をメートルで表します。

| 秒 | 追跡車 (X, Z) | カメラ (X, Y, Z) | 見せたい動き |
|---|---|---|---|
| 0 | (2, −8) | (4, 3, −16) | 2台の距離を見せる |
| 5 | (2, −4) | (4, 2, −12) | 黒が追い上げる |
| 10 | (2, 0) | (1, 1, −7) | 横並びを見せる |
| 15 | (3, 2) | (−3, 2, −9) | 黒が前に出る |
| 20 | (5, −6) | (3, 3, −16) | 黒が右後方へ離脱する |

区間内の進行率 u を0〜1に正規化し、補間係数に `u*u*(3-2*u)` を使います。20秒は補間用の終点です。2台の中点を注視し、地面に疎らな目印を置いて速度を確認します。構図が決まったら目印を減らし、砂煙や光弾は本番用の文章で指定します。

1. 再ビルド後、手順3の実行例の `test output/test` を `pursuit output/pursuit` に置き換えます。
2. FFmpegとffprobeの例でも `output/test` をすべて `output/pursuit` に変更します。480枚、20秒を確認します。
3. 5秒ごとに一時停止し、2台の識別、見切れ、追い越す順序を確認します。重なりが長い場合はカメラのX座標を調整します。
4. 動画参照に対応した生成サービスで、利用権のある車体・背景の参考画像を添えます。入力尺に制限があればキーフレームの時刻で分割します。

### 本番用の指示例

> 参照動画からカメラの軌道、2台の位置関係、追い越しのタイミングを引き継ぐ。オレンジの箱を参考画像Aの主人公バイクに、黒い箱を画像Bの追跡バイクに置き換える。箱の形状と単色の地面は残さない。背景は画像Cの砂漠。終盤、追跡車が砂煙を上げながら右後方へ離脱する。カットを切り替えない。

本番映像は output/generated/ に原本を残します。生成後のfpsと尺を再確認し、修正箇所は本番側のフレーム番号で記録します。部分修正は別名で output/final/ に保存し、前後のフレームを含めて再生確認します。
