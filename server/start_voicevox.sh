#!/bin/bash
# VOICEVOX サーバー起動スクリプト (Docker 使用)
# 実行方法: chmod +x start_voicevox.sh && ./start_voicevox.sh

PORT=50021
CONTAINER_NAME="voicevox"

echo "=== VOICEVOX サーバー起動 ==="

# Docker の存在確認
if ! command -v docker &>/dev/null; then
  echo "エラー: Docker が見つかりません"
  echo "インストール: https://docs.docker.com/engine/install/ubuntu/"
  exit 1
fi

# 既存コンテナの確認
if docker ps -a --format '{{.Names}}' | grep -q "^${CONTAINER_NAME}$"; then
  echo "  -> 既存コンテナを起動します"
  docker start "$CONTAINER_NAME"
else
  echo "  -> 新規コンテナを作成して起動します"

  # GPU (NVIDIA) が使える場合は GPU 版イメージを使用
  if command -v nvidia-smi &>/dev/null && docker info 2>/dev/null | grep -q "nvidia"; then
    echo "  -> GPU モードで起動"
    docker run -d \
      --name "$CONTAINER_NAME" \
      --rm \
      --gpus all \
      -p "${PORT}:50021" \
      voicevox/voicevox_engine:nvidia-latest
  else
    echo "  -> CPU モードで起動"
    docker run -d \
      --name "$CONTAINER_NAME" \
      -p "${PORT}:50021" \
      voicevox/voicevox_engine:cpu-latest
  fi
fi

echo ""
echo "起動確認中..."
for i in $(seq 1 20); do
  if curl -s "http://localhost:${PORT}/version" >/dev/null 2>&1; then
    echo "  -> VOICEVOX 起動完了！"
    echo ""
    echo "バージョン: $(curl -s http://localhost:${PORT}/version)"
    echo ""
    echo "利用可能なスピーカー一覧:"
    curl -s "http://localhost:${PORT}/speakers" | python3 -c "
import sys, json
speakers = json.load(sys.stdin)
for s in speakers:
    for style in s['styles']:
        print(f\"  ID={style['id']:3d}  {s['name']}({style['name']})\")
" 2>/dev/null || echo "  (python3 が無い場合: curl http://localhost:${PORT}/speakers)"
    break
  fi
  echo "  待機中... ($i/20)"
  sleep 2
done

echo ""
echo "テスト音声合成例:"
echo '  curl -s -X POST "http://localhost:'"$PORT"'/audio_query?text=こんにちは&speaker=3" | \'
echo '  curl -s -X POST "http://localhost:'"$PORT"'/synthesis?speaker=3" -H "Content-Type: application/json" -d @- -o test.wav'
