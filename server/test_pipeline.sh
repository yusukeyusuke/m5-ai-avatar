#!/bin/bash
# パイプライン疎通確認スクリプト
# whisper.cpp / Ollama / VOICEVOX が正常に動作するかテストします
# 実行方法: chmod +x test_pipeline.sh && ./test_pipeline.sh

set -e

WHISPER_HOST="localhost"
WHISPER_PORT=8080
OLLAMA_HOST="localhost"
OLLAMA_PORT=11434
VOICEVOX_HOST="localhost"
VOICEVOX_PORT=50021
VOICEVOX_SPEAKER=3   # ずんだもん(ノーマル)=3, 四国めたん=2
OLLAMA_MODEL="qwen2.5:7b"  # 利用するモデル名に合わせて変更

PASS=0
FAIL=0

ok()   { echo "  [OK] $1"; PASS=$((PASS+1)); }
fail() { echo "  [NG] $1"; FAIL=$((FAIL+1)); }

echo "============================================"
echo "  AIスタックちゃん パイプライン疎通テスト"
echo "============================================"
echo ""

# ────────────────────────────────────────
# 1. whisper.cpp ヘルスチェック
# ────────────────────────────────────────
echo "[1] whisper.cpp STT サービス確認 (port $WHISPER_PORT)"
if curl -sf "http://$WHISPER_HOST:$WHISPER_PORT/health" >/dev/null; then
  ok "whisper.cpp 起動中"
else
  fail "whisper.cpp に接続できません → start_whisper.sh を実行してください"
fi

# ────────────────────────────────────────
# 2. Ollama ヘルスチェック
# ────────────────────────────────────────
echo ""
echo "[2] Ollama LLM サービス確認 (port $OLLAMA_PORT)"
if curl -sf "http://$OLLAMA_HOST:$OLLAMA_PORT/api/tags" >/dev/null; then
  ok "Ollama 起動中"

  # モデルの存在確認
  if curl -sf "http://$OLLAMA_HOST:$OLLAMA_PORT/api/tags" | grep -q "\"$OLLAMA_MODEL\""; then
    ok "モデル '$OLLAMA_MODEL' 利用可能"
  else
    fail "モデル '$OLLAMA_MODEL' が見つかりません → ollama pull $OLLAMA_MODEL"
  fi
else
  fail "Ollama に接続できません → ollama serve を実行してください"
fi

# ────────────────────────────────────────
# 3. VOICEVOX ヘルスチェック
# ────────────────────────────────────────
echo ""
echo "[3] VOICEVOX TTS サービス確認 (port $VOICEVOX_PORT)"
if curl -sf "http://$VOICEVOX_HOST:$VOICEVOX_PORT/version" >/dev/null; then
  VX_VER=$(curl -s "http://$VOICEVOX_HOST:$VOICEVOX_PORT/version")
  ok "VOICEVOX 起動中 (ver: $VX_VER)"
else
  fail "VOICEVOX に接続できません → start_voicevox.sh を実行してください"
fi

# ────────────────────────────────────────
# 4. Ollama 推論テスト
# ────────────────────────────────────────
echo ""
echo "[4] Ollama 推論テスト"
LLM_RESPONSE=$(curl -sf "http://$OLLAMA_HOST:$OLLAMA_PORT/api/chat" \
  -H "Content-Type: application/json" \
  -d "{
    \"model\": \"$OLLAMA_MODEL\",
    \"stream\": false,
    \"messages\": [
      {\"role\": \"system\", \"content\": \"あなたはAIスタックちゃんです。M5Stackの上で動くかわいいAIアシスタントです。短く元気に答えてください。\"},
      {\"role\": \"user\", \"content\": \"自己紹介して\"}
    ]
  }" 2>/dev/null || echo "")

if [ -n "$LLM_RESPONSE" ]; then
  CONTENT=$(echo "$LLM_RESPONSE" | python3 -c "import sys,json; d=json.load(sys.stdin); print(d['message']['content'])" 2>/dev/null || echo "$LLM_RESPONSE")
  ok "LLM 応答取得成功"
  echo "     応答: $CONTENT"
else
  fail "LLM 応答なし"
  CONTENT=""
fi

# ────────────────────────────────────────
# 5. VOICEVOX 音声合成テスト
# ────────────────────────────────────────
echo ""
echo "[5] VOICEVOX 音声合成テスト"
TEST_TEXT="${CONTENT:-こんにちは！私はAIスタックちゃんです！}"
# 長すぎる場合は先頭50文字に切り詰め
TEST_TEXT="${TEST_TEXT:0:50}"

AUDIO_QUERY=$(curl -sf \
  -X POST \
  "http://$VOICEVOX_HOST:$VOICEVOX_PORT/audio_query?text=$(python3 -c "import urllib.parse,sys; print(urllib.parse.quote(sys.argv[1]))" "$TEST_TEXT")&speaker=$VOICEVOX_SPEAKER" \
  2>/dev/null || echo "")

if [ -n "$AUDIO_QUERY" ]; then
  WAV_FILE="/tmp/aistackchan_test.wav"
  HTTP_STATUS=$(curl -s -o "$WAV_FILE" -w "%{http_code}" \
    -X POST \
    "http://$VOICEVOX_HOST:$VOICEVOX_PORT/synthesis?speaker=$VOICEVOX_SPEAKER" \
    -H "Content-Type: application/json" \
    -d "$AUDIO_QUERY" 2>/dev/null || echo "000")

  if [ "$HTTP_STATUS" = "200" ] && [ -s "$WAV_FILE" ]; then
    WAV_SIZE=$(wc -c < "$WAV_FILE")
    ok "音声合成成功 (${WAV_SIZE} bytes → $WAV_FILE)"
    # 再生できる場合は自動再生
    if command -v aplay &>/dev/null; then
      echo "     -> aplay で再生します"
      aplay "$WAV_FILE" 2>/dev/null &
    elif command -v paplay &>/dev/null; then
      echo "     -> paplay で再生します"
      paplay "$WAV_FILE" 2>/dev/null &
    fi
  else
    fail "音声合成失敗 (HTTP $HTTP_STATUS)"
  fi
else
  fail "audio_query 失敗"
fi

# ────────────────────────────────────────
# 結果まとめ
# ────────────────────────────────────────
echo ""
echo "============================================"
echo "  結果: OK=$PASS / NG=$FAIL"
echo "============================================"

if [ "$FAIL" -eq 0 ]; then
  echo "  すべてのサービスが正常です！M5Stack実装に進めます。"
else
  echo "  上記の [NG] 項目を修正してから再実行してください。"
fi
echo ""
