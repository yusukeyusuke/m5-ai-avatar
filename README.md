# AIスタックちゃん for M5Stack CoreS3 SE

M5Stack CoreS3 SE + ローカル Ubuntu PC (Ollama) で動く完全ローカルAIアシスタント。

---

## システム構成

```
Ubuntu PC
  ├── whisper.cpp  (STT: port 8080)
  ├── Ollama       (LLM: port 11434)  ← 既存
  └── VOICEVOX     (TTS: port 50021)

M5Stack CoreS3 SE
  └── WiFi経由でUbuntu PCと通信
```

---

## ステップ1: Ubuntu PC セットアップ

### 前提条件

- Ubuntu 20.04 以降
- Docker インストール済み（VOICEVOXに使用）
- Ollama インストール・起動済み
- GPU推奨（NVIDIA CUDA）

### 1-1. whisper.cpp のビルドとモデルダウンロード

```bash
cd server/
chmod +x setup_whisper.sh
./setup_whisper.sh
```

ビルドには5〜10分かかります。モデル(large-v3)は約3GB。  
軽くするなら `setup_whisper.sh` 内の `large-v3` を `medium` や `small` に変更可。

| モデル | サイズ | 日本語精度 | 速度 |
|--------|--------|-----------|------|
| large-v3 | 2.9GB | ◎ | 遅い |
| medium | 1.5GB | ○ | 中程度 |
| small | 466MB | △ | 速い |

### 1-2. VOICEVOX の起動（Docker）

```bash
chmod +x start_voicevox.sh
./start_voicevox.sh
```

初回はDockerイメージのダウンロードがあります（約2GB）。

**スピーカーID一覧（主要）:**

| ID | キャラクター | スタイル |
|----|-------------|---------|
| 2 | 四国めたん | ノーマル |
| 3 | ずんだもん | ノーマル |
| 8 | 春日部つむぎ | ノーマル |
| 10 | 雨晴はう | ノーマル |

> `start_voicevox.sh` 実行後に全スピーカー一覧が表示されます。

### 1-3. Ollama モデルの準備

```bash
# 推奨モデル (日本語品質とサイズのバランス)
ollama pull qwen2.5:7b

# 軽量モデル（RAM 4GB以下のPC向け）
ollama pull gemma3:4b
# または
ollama pull llama3.2:3b
```

### 1-4. 疎通確認テスト

3つのサービスをすべて起動してから:

```bash
# whisper.cpp サーバーを別ターミナルで起動
./start_whisper.sh

# テスト実行
chmod +x test_pipeline.sh
./test_pipeline.sh
```

**テスト結果: OK=5 / NG=0 が出たらステップ2へ**

---

## ステップ2: M5Stack CoreS3 SE 実装

> ステップ1完了後に着手

- PlatformIO プロジェクト構築
- マイク録音 → STT → LLM → TTS → 再生
- 表情アニメーション

---

## サービス起動順序（毎回）

```bash
# 1. Ollama（既に起動していれば不要）
ollama serve

# 2. whisper.cpp（別ターミナル）
cd ~/m5-aistackchan/server
./start_whisper.sh

# 3. VOICEVOX（別ターミナル）
cd ~/m5-aistackchan/server
./start_voicevox.sh
```

---

## ポート一覧

| サービス | ポート | 用途 |
|---------|--------|------|
| whisper.cpp | 8080 | 音声 → テキスト (STT) |
| Ollama | 11434 | テキスト生成 (LLM) |
| VOICEVOX | 50021 | テキスト → 音声 (TTS) |
