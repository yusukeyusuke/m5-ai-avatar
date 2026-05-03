#!/bin/bash
# whisper.cpp サーバー起動スクリプト
# 実行方法: chmod +x start_whisper.sh && ./start_whisper.sh

WHISPER_DIR="$HOME/whisper.cpp"
MODEL_DIR="$WHISPER_DIR/models"
MODEL_NAME="ggml-large-v3.bin"
PORT=8080

# モデルの存在確認
if [ ! -f "$MODEL_DIR/$MODEL_NAME" ]; then
  echo "エラー: モデルが見つかりません: $MODEL_DIR/$MODEL_NAME"
  echo "先に setup_whisper.sh を実行してください"
  exit 1
fi

echo "=== whisper.cpp サーバー起動 ==="
echo "  ポート  : $PORT"
echo "  モデル  : $MODEL_NAME"
echo "  言語    : 日本語 (ja)"
echo "  スレッド: $(nproc)"
echo ""
echo "接続テスト例:"
echo '  curl http://localhost:'"$PORT"'/health'
echo ""

exec "$WHISPER_DIR/build/bin/whisper-server" \
  --model "$MODEL_DIR/$MODEL_NAME" \
  --host 0.0.0.0 \
  --port "$PORT" \
  --language ja \
  --threads "$(nproc)"
