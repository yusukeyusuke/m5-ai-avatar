#include "stt.h"
#include "config.h"
#include <M5Unified.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>

// 前方宣言
static bool post_wav_to_whisper(const uint8_t* wav_buf, uint32_t wav_len,
                                char* result, size_t result_max);

// ─── WAVヘッダ生成 ───────────────────────────────────────
static void write_wav_header(uint8_t* buf, uint32_t data_bytes) {
    uint32_t file_size    = data_bytes + 36;
    uint32_t byte_rate    = SAMPLE_RATE * CHANNELS * (SAMPLE_BITS / 8);
    uint16_t block_align  = CHANNELS * (SAMPLE_BITS / 8);

    // RIFF chunk
    memcpy(buf,      "RIFF", 4);
    memcpy(buf +  4, &file_size,   4);
    memcpy(buf +  8, "WAVE", 4);
    // fmt chunk
    memcpy(buf + 12, "fmt ", 4);
    uint32_t fmt_size = 16;  memcpy(buf + 16, &fmt_size, 4);
    uint16_t audio_fmt = 1;  memcpy(buf + 20, &audio_fmt, 2);
    uint16_t ch = CHANNELS;  memcpy(buf + 22, &ch, 2);
    uint32_t sr = SAMPLE_RATE; memcpy(buf + 24, &sr, 4);
    memcpy(buf + 28, &byte_rate, 4);
    memcpy(buf + 32, &block_align, 2);
    uint16_t bits = SAMPLE_BITS; memcpy(buf + 34, &bits, 2);
    // data chunk
    memcpy(buf + 36, "data", 4);
    memcpy(buf + 40, &data_bytes, 4);
}

// ─── I2S マイク初期化 ────────────────────────────────────
static void mic_init() {
    // CoreS3 SE: Mic/Speakerは同じI2S制御レイヤを使うため
    // 録音前にSpeaker.end()、再生前にMic.end()が必要
    M5.Speaker.end();
    auto cfg = M5.Mic.config();
    cfg.sample_rate    = SAMPLE_RATE;
    cfg.stereo         = false;
    cfg.dma_buf_count  = 8;
    cfg.dma_buf_len    = 256;
    cfg.magnification  = 32;  // ゲイン32倍
    M5.Mic.config(cfg);
    bool ok = M5.Mic.begin();
    Serial.printf("[MIC] begin: %s\n", ok ? "OK" : "FAIL");
}

static void mic_deinit() {
    M5.Mic.end();
}

// ─── 録音バッファ（グローバル, 最大10秒）────────────────
static const uint32_t MAX_REC_SECONDS = 10;
static const uint32_t MAX_REC_SAMPLES = SAMPLE_RATE * MAX_REC_SECONDS;
static const uint32_t APPEND_SAMPLES  = SAMPLE_RATE / 10;  // 0.1秒 = 1600サンプル

static int16_t* s_rec_buf     = nullptr;
static uint32_t s_rec_samples = 0;

// ─── 公開API ─────────────────────────────────────────────

void stt_recording_begin() {
    if (!s_rec_buf) {
        s_rec_buf = (int16_t*)ps_malloc(MAX_REC_SAMPLES * sizeof(int16_t));
        if (!s_rec_buf) s_rec_buf = (int16_t*)malloc(MAX_REC_SAMPLES * sizeof(int16_t));
    }
    s_rec_samples = 0;
    mic_init();
    // マイク安定待ち: 200ms待機（スタック節約のためdelay使用）
    delay(200);
    Serial.printf("[STT] 録音開始 (最大%ds)\n", MAX_REC_SECONDS);
}

bool stt_recording_append() {
    if (!s_rec_buf) return false;
    uint32_t remain = MAX_REC_SAMPLES - s_rec_samples;
    if (remain == 0) return false;  // 最大時間到達
    uint32_t chunk = (APPEND_SAMPLES < remain) ? APPEND_SAMPLES : remain;
    bool rec_ok = M5.Mic.record(s_rec_buf + s_rec_samples, chunk, SAMPLE_RATE);
    if (!rec_ok) {
        Serial.println("[MIC] record() 失敗");
        return false;
    }
    s_rec_samples += chunk;
    // 1秒ごとにログ出力
    if ((s_rec_samples % SAMPLE_RATE) < APPEND_SAMPLES) {
        Serial.printf("[STT] 録音中... %.0f秒\n", (float)s_rec_samples / SAMPLE_RATE);
    }
    return (s_rec_samples < MAX_REC_SAMPLES);
}

bool stt_transcribe(char* result, size_t max_len) {
    mic_deinit();
    Serial.printf("[STT] 録音終了 %.1f秒 (%u samples)\n",
                  (float)s_rec_samples / SAMPLE_RATE, s_rec_samples);

    if (s_rec_samples < SAMPLE_RATE / 2) {
        Serial.println("[STT] 録音が短すぎます (0.5秒未満)");
        return false;
    }

    // RMS音量チェック（幻覚防止）
    {
        int64_t sum = 0;
        for (uint32_t i = 0; i < s_rec_samples; i++) {
            sum += (int64_t)s_rec_buf[i] * s_rec_buf[i];
        }
        float rms = sqrtf((float)(sum / s_rec_samples));
        Serial.printf("[STT] 音量RMS: %.0f\n", rms);
        if (rms < 500.0f) {
            Serial.println("[STT] 音量が小さすぎます → スキップ (もっと大きな声でどうぞ)");
            return false;
        }
    }

    uint32_t pcm_bytes = s_rec_samples * sizeof(int16_t);
    uint32_t wav_bytes = pcm_bytes + 44;
    uint8_t* wav_buf = (uint8_t*)ps_malloc(wav_bytes);
    if (!wav_buf) wav_buf = (uint8_t*)malloc(wav_bytes);
    if (!wav_buf) {
        Serial.printf("[STT] WAVバッファ確保失敗 (%u bytes)\n", wav_bytes);
        return false;
    }

    write_wav_header(wav_buf, pcm_bytes);
    memcpy(wav_buf + 44, s_rec_buf, pcm_bytes);

    bool ok = post_wav_to_whisper(wav_buf, wav_bytes, result, max_len);
    free(wav_buf);

    if (ok) {
        Serial.printf("[STT] 転写結果: %s\n", result);
    }
    return ok;
}


// ─── multipart/form-data で WAV を whisper.cpp へ送信 ────
static bool post_wav_to_whisper(const uint8_t* wav_buf, uint32_t wav_len,
                                char* result, size_t result_max) {
    WiFiClient client;
    client.setTimeout(HTTP_TIMEOUT_STT / 1000);

    if (!client.connect(SERVER_IP, WHISPER_PORT)) {
        Serial.println("[STT] whisper サーバー接続失敗");
        return false;
    }
    Serial.println("[STT] 接続成功、送信中...");

    const char* boundary = "----M5AISCBoundary";
    String part_header =
        String("--") + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"file\"; filename=\"audio.wav\"\r\n"
        "Content-Type: audio/wav\r\n\r\n";
    String part_footer = String("\r\n--") + boundary + "--\r\n";

    uint32_t body_len = part_header.length() + wav_len + part_footer.length();
    Serial.printf("[STT] body_len=%u\n", body_len);

    // HTTP/1.0 で送信 (サーバーのchunked応答を回避)
    client.print("POST /inference HTTP/1.0\r\n");
    client.printf("Host: %s:%d\r\n", SERVER_IP, WHISPER_PORT);
    client.printf("Content-Type: multipart/form-data; boundary=%s\r\n", boundary);
    client.printf("Content-Length: %u\r\n", body_len);
    client.print("\r\n");
    client.print(part_header);

    // WAVを分割送信
    const uint32_t CHUNK = 4096;
    uint32_t sent = 0;
    while (sent < wav_len) {
        uint32_t sz = min(CHUNK, wav_len - sent);
        client.write(wav_buf + sent, sz);
        sent += sz;
    }
    client.print(part_footer);
    Serial.printf("[STT] 送信完了 %u bytes、応答待ち...\n", sent);

    // ステータス行 (最大60秒待つ)
    uint32_t deadline = millis() + HTTP_TIMEOUT_STT;
    while (!client.available() && millis() < deadline) delay(100);

    String status_line = client.readStringUntil('\n');
    status_line.trim();
    Serial.printf("[STT] HTTP応答: '%s'\n", status_line.c_str());

    bool ok = status_line.indexOf("200") >= 0;

    // ヘッダスキップ
    while (client.connected() || client.available()) {
        String line = client.readStringUntil('\n');
        line.trim();
        if (line.isEmpty()) break;
        Serial.printf("[STT] header: %s\n", line.c_str());
    }

    // ボディ読み取り (接続が閉じるまで)
    String body = "";
    deadline = millis() + 5000;
    while ((client.connected() || client.available()) && millis() < deadline) {
        if (client.available()) {
            body += client.readString();
        } else {
            delay(10);
        }
    }
    client.stop();

    Serial.printf("[STT] ボディ (%u bytes): %s\n", body.length(), body.c_str());

    if (!ok) {
        return false;
    }

    // JSON パース: {"text": "..."}
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body);
    if (err) {
        Serial.printf("[STT] JSON パースエラー: %s\n", err.c_str());
        return false;
    }

    const char* text = doc["text"];
    if (!text || strlen(text) == 0) {
        Serial.println("[STT] 空のテキスト");
        return false;
    }

    strncpy(result, text, result_max - 1);
    result[result_max - 1] = '\0';
    return true;
}
