#pragma once

// ─────────────────────────────────────────────
//  ★ ここを自分の環境に合わせて書き換えてください ★
// ─────────────────────────────────────────────

#include "config_local.h"  // WiFi SSID/パスワード (Git管理外)

// Ubuntu PC の IPアドレス
#define SERVER_IP     "192.168.50.54"

// 各サービスのポート
#define WHISPER_PORT  8080   // whisper.cpp STT
#define OLLAMA_PORT   11434  // Ollama LLM
#define VOICEVOX_PORT 50021  // VOICEVOX TTS

// LLMモデル名 (ollama list で確認)
#define OLLAMA_MODEL  "qwen2.5:7b"

// VOICEVOXスピーカーID
// 2=四国めたん 3=ずんだもん 8=春日部つむぎ 10=雨晴はう
#define VOICEVOX_SPEAKER 3

// ─────────────────────────────────────────────
//  録音設定
// ─────────────────────────────────────────────
// 録音時間（秒）
#define RECORD_SECONDS     5
// サンプリングレート
#define SAMPLE_RATE        16000
// ビット深度
#define SAMPLE_BITS        16
// チャンネル数 (モノラル)
#define CHANNELS           1

// WAVバッファサイズ (PSRAM使用)
// 16000Hz * 2byte * 5sec + WAVヘッダ44byte
#define WAV_BUF_SIZE       (SAMPLE_RATE * (SAMPLE_BITS/8) * CHANNELS * RECORD_SECONDS + 44)

// ─────────────────────────────────────────────
//  HTTP タイムアウト設定 (ms)
// ─────────────────────────────────────────────
#define HTTP_TIMEOUT_STT   90000   // STT: large-v3 CPUは遅いため90秒
#define HTTP_TIMEOUT_LLM   60000   // LLM: 推論時間
#define HTTP_TIMEOUT_TTS   15000   // TTS: VOICEVOXは比較的速い

// ─────────────────────────────────────────────
//  LLM システムプロンプト
// ─────────────────────────────────────────────
#define LLM_SYSTEM_PROMPT \
    "あなたはAIスタックちゃんです。M5Stackの上で動くかわいいAIアシスタントです。" \
    "明るく元気に、短く端的に答えてください（2〜3文以内）。" \
    "難しい言葉は使わず、親しみやすい口調で話してください。"
