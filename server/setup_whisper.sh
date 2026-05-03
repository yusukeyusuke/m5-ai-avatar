#!/bin/bash
# whisper.cpp サーバーセットアップスクリプト
# Ubuntu PC (ローカルサーバー) 用
# 実行方法: chmod +x setup_whisper.sh && ./setup_whisper.sh

set -e

WHISPER_DIR="$HOME/whisper.cpp"
MODEL_DIR="$WHISPER_DIR/models"
MODEL_NAME="ggml-large-v3.bin"

echo "=== whisper.cpp セットアップ開始 ==="

# 依存パッケージのインストール
echo "[1/4] 依存パッケージをインストール中..."
sudo apt-get update -q
sudo apt-get install -y build-essential cmake git libsdl2-dev

# GPU (CUDA) が使える場合は CUDA ツールキットも確認
if command -v nvcc &>/dev/null; then
  echo "  -> CUDA 検出済み: GPU ビルドを有効化します"
  CUDA_FLAG="-DGGML_CUDA=ON"
else
  echo "  -> CUDA 未検出: CPU ビルドで進めます"
  CUDA_FLAG=""
fi

# whisper.cpp をクローン or 更新
echo "[2/4] whisper.cpp をセットアップ中..."
if [ -d "$WHISPER_DIR" ]; then
  echo "  -> 既存ディレクトリを更新します"
  cd "$WHISPER_DIR" && git pull
else
  git clone https://github.com/ggml-org/whisper.cpp "$WHISPER_DIR"
  cd "$WHISPER_DIR"
fi

# ビルド
echo "[3/4] ビルド中..."
cmake -B build $CUDA_FLAG
cmake --build build --config Release -j$(nproc)

# モデルダウンロード
echo "[4/4] モデルをダウンロード中..."
mkdir -p "$MODEL_DIR"
if [ ! -f "$MODEL_DIR/$MODEL_NAME" ]; then
  # large-v3 は高精度だが重い。軽くするなら medium や small に変更
  bash "$WHISPER_DIR/models/download-ggml-model.sh" large-v3
  echo "  -> large-v3 ダウンロード完了"
else
  echo "  -> モデルは既に存在します: $MODEL_DIR/$MODEL_NAME"
fi

echo ""
echo "=== セットアップ完了 ==="
echo ""
echo "サーバー起動コマンド:"
echo "  $WHISPER_DIR/build/bin/whisper-server \\"
echo "    --model $MODEL_DIR/$MODEL_NAME \\"
echo "    --host 0.0.0.0 \\"
echo "    --port 8080 \\"
echo "    --language ja \\"
echo "    --threads $(nproc)"
echo ""
echo "または start_whisper.sh を実行してください"
