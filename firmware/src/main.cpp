#include <M5Unified.h>
#include <WiFi.h>
#include "config.h"
#include "face.h"
#include "stt.h"
#include "llm.h"
#include "tts.h"

// ─── 状態定義 ────────────────────────────────────────────
enum class AppState {
    WIFI_CONNECT,
    IDLE,
    RECORDING,
    TRANSCRIBING,
    THINKING,
    SPEAKING,
    ERROR_STATE
};

static AppState s_state = AppState::WIFI_CONNECT;

// テキストバッファ（PSRAM）
static char* s_transcription = nullptr;
static char* s_response      = nullptr;
static const size_t TEXT_BUF  = 512;

// ─── WiFi 接続 ───────────────────────────────────────────
static bool wifi_connect() {
    Serial.printf("[WiFi] 接続中: %s\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    for (int i = 0; i < 30; i++) {
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[WiFi] 接続完了: %s\n", WiFi.localIP().toString().c_str());
            return true;
        }
        delay(500);
    }
    Serial.println("[WiFi] 接続タイムアウト");
    return false;
}

// ─── ステータステキスト表示 ──────────────────────────────
static void show_status(const char* msg, uint32_t color = 0xFFFFFF) {
    // 画面下部に短いステータステキストを重ね書き
    // (face_update() がフルリドローするので、face_update() 前に呼ぶ)
    Serial.printf("[STATUS] %s\n", msg);
    (void)color;  // face.cpp 側でカラー管理
}

// ─── メインループ処理（ステートマシン）──────────────────
static void process_state() {
    switch (s_state) {

    // ── WiFi接続 ──
    case AppState::WIFI_CONNECT:
        show_status("WiFi 接続中...");
        if (wifi_connect()) {
            s_state = AppState::IDLE;
            face_set(FaceState::IDLE);
            tts_speak("こんにちは！AIスタックちゃんだよ！ボタンを押して話しかけてね！");
        } else {
            s_state = AppState::ERROR_STATE;
            face_set(FaceState::ERROR);
        }
        break;

    // ── 待機中 ──
    case AppState::IDLE:
        // BtnA(左)またはBtnB(中央)どちらでも録音開始
        if (M5.BtnA.wasPressed() || M5.BtnB.wasPressed()) {
            stt_recording_begin();
            s_state = AppState::RECORDING;
            face_set(FaceState::LISTENING);
            show_status("録音中... (離したら停止)");
        }
        break;

    // ── 録音中（ボタン押している間チャンク録音）──
    case AppState::RECORDING: {
        bool can_continue = stt_recording_append();  // ~100msブロック
        M5.update();  // タッチパネルのボタン状態を必ず更新
        bool btn_held = M5.BtnA.isPressed() || M5.BtnB.isPressed();
        if (!btn_held || !can_continue) {
            Serial.printf("[REC] 止止: btn=%d continue=%d\n", btn_held, can_continue);
            s_state = AppState::TRANSCRIBING;
            face_set(FaceState::THINKING);
            show_status("認識中...");
        }
        break;
    }

    // ── 転写中（whisper.cpp へ送信）──
    case AppState::TRANSCRIBING: {
        bool ok = stt_transcribe(s_transcription, TEXT_BUF);
        if (ok && strlen(s_transcription) > 0) {
            s_state = AppState::THINKING;
            face_set(FaceState::THINKING);
            show_status(s_transcription);
        } else {
            Serial.println("[MAIN] 音声認識失敗 or 無音");
            s_state = AppState::IDLE;
            face_set(FaceState::IDLE);
        }
        break;
    }

    // ── LLM推論中 ──
    case AppState::THINKING: {
        bool ok = llm_chat(s_transcription, s_response, TEXT_BUF);
        if (ok) {
            s_state = AppState::SPEAKING;
            face_set(FaceState::SPEAKING);
        } else {
            Serial.println("[MAIN] LLM失敗");
            s_state = AppState::ERROR_STATE;
            face_set(FaceState::ERROR);
        }
        break;
    }

    // ── 音声発話中 ──
    case AppState::SPEAKING: {
        bool ok = tts_speak(s_response);
        if (!ok) {
            Serial.println("[MAIN] TTS失敗");
        }
        s_state = AppState::IDLE;
        face_set(FaceState::IDLE);
        break;
    }

    // ── エラー ──
    case AppState::ERROR_STATE:
        // ボタンBで再起動
        if (M5.BtnB.wasPressed()) {
            ESP.restart();
        }
        break;

    default:
        break;
    }
}

// ─── ワーカータスク (64KBスタック) ───────────────────────
// loopTaskのスタックはsdkconfig.hにより8KBに固定されるため、
// 重い処理（STT/LLM/TTS）は別タスクで実行する
static void worker_task(void*) {
    while (true) {
        M5.update();
        process_state();
        vTaskDelay(1);
    }
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    Serial.begin(115200);
    Serial.println("[MAIN] AIスタックちゃん 起動");

    // テキストバッファ確保 (PSRAMがあればPSRAM、なければ通常ヒープ)
    s_transcription = (char*)ps_malloc(TEXT_BUF);
    if (!s_transcription) s_transcription = (char*)malloc(TEXT_BUF);
    s_response = (char*)ps_malloc(TEXT_BUF);
    if (!s_response) s_response = (char*)malloc(TEXT_BUF);
    if (!s_transcription || !s_response) {
        Serial.println("[MAIN] メモリ確保失敗");
        M5.Display.fillScreen(TFT_RED);
        while (true) delay(1000);
    }
    memset(s_transcription, 0, TEXT_BUF);
    memset(s_response,      0, TEXT_BUF);

    // LCD輝度・向き
    M5.Display.setBrightness(200);
    M5.Display.setRotation(1);  // 横向き

    // スピーカー初期化
    M5.Speaker.begin();
    M5.Speaker.setVolume(180);

    // 表情初期化
    face_init();
    face_set(FaceState::IDLE);

    s_state = AppState::WIFI_CONNECT;

    // ワーカータスクを起動 (64KBスタック, Core1)
    xTaskCreatePinnedToCore(
        worker_task, "worker", 65536, nullptr, 5, nullptr, 1);
}

void loop() {
    // ワーカータスクに全処理を移譲したためここは空
    vTaskDelay(pdMS_TO_TICKS(1000));
}
