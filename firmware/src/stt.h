#pragma once
#include <stddef.h>

// ボタン押下時に呼ぶ: マイク初期化・バッファ確保
void stt_recording_begin();

// loop内から呼ぶ: 約0.1秒分をチャンク録音（約100msブロック）
// 最大録音時間(10秒)に達したらfalseを返す
bool stt_recording_append();

// ボタン離し時に呼ぶ: 録音停止してwhisper.cppへ送信
// 戻り値: true=成功, result に転写テキストが入る
bool stt_transcribe(char* result, size_t max_len);
