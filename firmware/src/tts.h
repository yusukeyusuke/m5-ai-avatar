#pragma once
#include <stddef.h>

// テキストをVOICEVOXで音声合成し、M5Stackスピーカーで再生する
// 戻り値: true=成功
bool tts_speak(const char* text);
