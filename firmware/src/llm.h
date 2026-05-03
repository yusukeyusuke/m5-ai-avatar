#pragma once
#include <stddef.h>

// Ollama /api/chat にリクエストし、応答テキストを返す
// 会話履歴は最大 HISTORY_MAX ターン保持
// 戻り値: true=成功, response に結果が入る
bool llm_chat(const char* user_input, char* response, size_t max_len);

// 会話履歴をリセット
void llm_reset();
