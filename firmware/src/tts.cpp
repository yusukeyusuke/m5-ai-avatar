#include "tts.h"
#include "config.h"
#include <M5Unified.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// URLエンコード (UTF-8テキスト用)
static String url_encode(const char* str) {
    String encoded;
    const char* hex = "0123456789ABCDEF";
    for (const uint8_t* p = (const uint8_t*)str; *p; p++) {
        if ((*p >= 'A' && *p <= 'Z') ||
            (*p >= 'a' && *p <= 'z') ||
            (*p >= '0' && *p <= '9') ||
            *p == '-' || *p == '_' || *p == '.' || *p == '~') {
            encoded += (char)*p;
        } else {
            encoded += '%';
            encoded += hex[(*p >> 4) & 0xF];
            encoded += hex[*p & 0xF];
        }
    }
    return encoded;
}

// ─── VOICEVOX audio_query 取得 ───────────────────────────
static String voicevox_audio_query(const char* text) {
    String url = String("http://") + SERVER_IP + ":" + VOICEVOX_PORT
               + "/audio_query?text=" + url_encode(text)
               + "&speaker=" + VOICEVOX_SPEAKER;

    Serial.printf("[TTS] audio_query URL: %s\n", url.c_str());

    HTTPClient http;
    http.begin(url);
    http.setTimeout(HTTP_TIMEOUT_TTS);

    int code = http.POST("");
    Serial.printf("[TTS] audio_query HTTP %d\n", code);

    if (code != 200) {
        Serial.printf("[TTS] audio_query エラー: %d %s\n", code, http.errorToString(code).c_str());
        http.end();
        return "";
    }

    String body = http.getString();
    http.end();
    return body;
}

// ─── VOICEVOX synthesis (WAV取得 → スピーカー再生) ───────
static bool voicevox_synthesis_and_play(const String& audio_query_json) {
    String url = String("http://") + SERVER_IP + ":" + VOICEVOX_PORT
               + "/synthesis?speaker=" + VOICEVOX_SPEAKER;

    HTTPClient http;
    http.begin(url);
    http.setTimeout(HTTP_TIMEOUT_TTS);
    http.addHeader("Content-Type", "application/json");

    int code = http.POST((String)audio_query_json);
    Serial.printf("[TTS] synthesis HTTP %d\n", code);

    if (code != 200) {
        Serial.printf("[TTS] synthesis エラー: %d\n", code);
        http.end();
        return false;
    }

    // WAVデータをヒープに受信
    int wav_len = http.getSize();
    Serial.printf("[TTS] WAVサイズ: %d bytes\n", wav_len);

    // サイズ不明(-1)の場合は最大512KBで確保
    uint32_t buf_size = (wav_len > 0) ? (uint32_t)wav_len : 524288;

    uint8_t* wav_buf = (uint8_t*)malloc(buf_size);
    if (!wav_buf) {
        Serial.println("[TTS] WAVバッファ確保失敗");
        http.end();
        return false;
    }

    WiFiClient* stream = http.getStreamPtr();
    uint32_t received  = 0;
    uint32_t deadline  = millis() + HTTP_TIMEOUT_TTS;

    while ((wav_len < 0 || received < (uint32_t)wav_len) && millis() < deadline) {
        int avail = stream->available();
        if (avail > 0) {
            int to_read = min((uint32_t)avail, buf_size - received);
            received += stream->read(wav_buf + received, to_read);
        } else {
            if (!http.connected()) break;
            delay(1);
        }
    }
    http.end();

    Serial.printf("[TTS] 受信完了 %u bytes, 再生中...\n", received);

    if (received < 44) {
        Serial.println("[TTS] WAVデータが短すぎます");
        free(wav_buf);
        return false;
    }

    // Mic.end()後にSpeaker.begin()を呼んで確実に有効化
    M5.Mic.end();
    M5.Speaker.begin();
    M5.Speaker.setVolume(200);
    M5.Speaker.playWav(wav_buf, received);
    while (M5.Speaker.isPlaying()) {
        M5.update();
        delay(10);
    }

    free(wav_buf);
    Serial.println("[TTS] 再生完了");
    return true;
}

// ─── 公開API ─────────────────────────────────────────────
bool tts_speak(const char* text) {
    Serial.printf("[TTS] 合成開始: %s\n", text);

    // 長すぎる場合は先頭100文字に切り詰め（URLが長くなりすぎないように）
    char truncated[101];
    strncpy(truncated, text, 100);
    truncated[100] = '\0';

    String query = voicevox_audio_query(truncated);
    if (query.isEmpty()) return false;

    return voicevox_synthesis_and_play(query);
}
