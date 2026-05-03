#include "face.h"
#include <M5Unified.h>
#include <Avatar.h>

using namespace m5avatar;

static Avatar avatar;
static FaceState s_current_face = FaceState::IDLE;

// 口パクタスク用（SPEAKING中にmouthOpenRatioを動かす）
static TaskHandle_t s_lipsync_task = nullptr;
static volatile bool s_lipsync_running = false;

static void lipsync_task(void*) {
    float ratio = 0.0f;
    float dir   = 0.05f;
    while (s_lipsync_running) {
        ratio += dir;
        if (ratio >= 1.0f) { ratio = 1.0f; dir = -0.05f; }
        if (ratio <= 0.0f) { ratio = 0.0f; dir =  0.05f; }
        avatar.setMouthOpenRatio(ratio);
        vTaskDelay(pdMS_TO_TICKS(40));
    }
    avatar.setMouthOpenRatio(0.0f);
    vTaskDelete(nullptr);
}

void face_init() {
    avatar.init();
    avatar.setExpression(Expression::Neutral);
    Serial.println("[FACE] avatar 初期化完了");
}

void face_set(FaceState f) {
    if (f == s_current_face) return;
    s_current_face = f;

    // 口パクタスク停止
    if (s_lipsync_running) {
        s_lipsync_running = false;
        vTaskDelay(pdMS_TO_TICKS(100));  // タスク終了待ち
        s_lipsync_task = nullptr;
    }

    switch (f) {
    case FaceState::IDLE:
        avatar.setExpression(Expression::Neutral);
        break;
    case FaceState::LISTENING:
        avatar.setExpression(Expression::Neutral);
        break;
    case FaceState::THINKING:
        avatar.setExpression(Expression::Doubt);
        break;
    case FaceState::SPEAKING:
        avatar.setExpression(Expression::Happy);
        // 口パクタスク開始
        s_lipsync_running = true;
        xTaskCreatePinnedToCore(lipsync_task, "lipsync", 2048, nullptr, 1, &s_lipsync_task, 1);
        break;
    case FaceState::ERROR:
        avatar.setExpression(Expression::Sad);
        break;
    }
}

