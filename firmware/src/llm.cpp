#include "llm.h"
#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ─── 会話履歴管理 ─────────────────────────────────────────
#define HISTORY_MAX 6  // 直近3往復 (user+assistant×3)

static struct {
    char role[12];
    char content[256];
} s_history[HISTORY_MAX];

static int s_history_len = 0;

static void history_push(const char* role, const char* content) {
    if (s_history_len < HISTORY_MAX) {
        strncpy(s_history[s_history_len].role, role, 11);
        strncpy(s_history[s_history_len].content, content, 255);
        s_history_len++;
    } else {
        // 先頭2件（1往復）を削除してシフト
        memmove(s_history, s_history + 2, sizeof(s_history[0]) * (HISTORY_MAX - 2));
        s_history_len = HISTORY_MAX - 2;
        strncpy(s_history[s_history_len].role, role, 11);
        strncpy(s_history[s_history_len].content, content, 255);
        s_history_len++;
    }
}

void llm_reset() {
    s_history_len = 0;
    Serial.println("[LLM] 会話履歴リセット");
}

// ─── Ollama /api/chat 呼び出し ────────────────────────────
bool llm_chat(const char* user_input, char* response, size_t max_len) {
    // ─ JSONリクエスト構築 ─
    JsonDocument doc;
    doc["model"]  = OLLAMA_MODEL;
    doc["stream"] = false;

    JsonArray messages = doc["messages"].to<JsonArray>();

    JsonObject sys = messages.add<JsonObject>();
    sys["role"]    = "system";
    sys["content"] = LLM_SYSTEM_PROMPT;

    for (int i = 0; i < s_history_len; i++) {
        JsonObject msg = messages.add<JsonObject>();
        msg["role"]    = s_history[i].role;
        msg["content"] = s_history[i].content;
    }

    JsonObject user_msg = messages.add<JsonObject>();
    user_msg["role"]    = "user";
    user_msg["content"] = user_input;

    String req_body;
    serializeJson(doc, req_body);
    Serial.printf("[LLM] リクエスト %u bytes\n", req_body.length());

    // ─ HTTP送信 ─
    String url = String("http://") + SERVER_IP + ":" + OLLAMA_PORT + "/api/chat";
    HTTPClient http;
    http.begin(url);
    http.setTimeout(HTTP_TIMEOUT_LLM);
    http.addHeader("Content-Type", "application/json");

    int code = http.POST(req_body);
    Serial.printf("[LLM] HTTP %d\n", code);

    if (code != 200) {
        Serial.printf("[LLM] エラー: %d %s\n", code, http.errorToString(code).c_str());
        http.end();
        return false;
    }

    String body = http.getString();
    http.end();

    // JSON パース
    JsonDocument resp_doc;
    DeserializationError err = deserializeJson(resp_doc, body);
    if (err) {
        Serial.printf("[LLM] JSON パースエラー: %s\n", err.c_str());
        return false;
    }

    const char* content = resp_doc["message"]["content"];
    if (!content || strlen(content) == 0) {
        Serial.println("[LLM] 空の応答");
        return false;
    }

    strncpy(response, content, max_len - 1);
    response[max_len - 1] = '\0';

    // 履歴に追加
    history_push("user",      user_input);
    history_push("assistant", response);

    Serial.printf("[LLM] 応答: %s\n", response);
    return true;
}
