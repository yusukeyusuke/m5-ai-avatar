#pragma once

// m5stack-avatar ライブラリを使った表情制御モジュール
// avatar は独自タスクで描画するため face_update() 不要

enum class FaceState {
    IDLE,       // 待機中 (Neutral + まばたき)
    LISTENING,  // 録音中 (Neutral, 目を少し開く)
    THINKING,   // 推論中 (Doubt)
    SPEAKING,   // 発話中 (Happy + 口パク)
    ERROR       // エラー (Sad)
};

void face_init();
void face_set(FaceState f);
// face_update() は不要 (avatar が内部タスクで自律描画)
