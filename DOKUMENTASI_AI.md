# Dokumentasi Integrasi AI — Rachel_AI (Meow)

## Daftar Isi

1. [Gambaran Umum](#gambaran-umum)
2. [Arsitektur & Cara Kerja](#arsitektur--cara-kerja)
3. [Setup Cepat](#setup-cepat)
4. [Panduan per Provider](#panduan-per-provider)
5. [Referensi Environment Variable](#referensi-environment-variable)
6. [Konfigurasi Lanjutan](#konfigurasi-lanjutan)
7. [System Prompt & Personality](#system-prompt--personality)
8. [Alur Error & Fallback](#alur-error--fallback)
9. [Troubleshooting](#troubleshooting)
10. [Pengembangan Lebih Lanjut](#pengembangan-lebih-lanjut)

---

## Gambaran Umum

Integrasi AI memungkinkan Rachel_AI menghasilkan pesan secara dinamis menggunakan model bahasa besar (LLM), baik melalui API cloud (OpenAI) maupun server lokal (Ollama).

**Tanpa konfigurasi apa pun**, aplikasi tetap berjalan normal dengan 27 pesan hardcoded — tidak ada perubahan perilaku. AI hanya aktif jika environment variable dikonfigurasi.

### Kemampuan

| Fitur | Keterangan |
|-------|------------|
| OpenAI API | Model `gpt-4o-mini` (default), semua model OpenAI Chat Completions |
| Ollama Local | Model apa pun yang tersedia di Ollama (`llama3.2`, `mistral`, dll) |
| Custom endpoint | Server OpenAI-compatible apa pun (LM Studio, vLLM, :grinning:Groq, dll) |
| Fallback otomatis | API gagal → pesan hardcoded. Tidak crash, tidak hang |
| Non-blocking | Background thread. Render loop 15 FPS tidak terganggu |
| Zero dependency | WinHTTP bawaan Windows. Tidak perlu install library tambahan |

---

## Arsitektur & Cara Kerja

### Diagram Alur

```
                            ┌──────────────────────────┐
                            │     EventManager          │
                            │  Timer: 60–150 detik      │
                            │                           │
                            │  ┌─────────────────────┐  │
                            │  │ AI ready & < 50%?    │  │
                            │  └──────┬──────────────┘  │
                            │         │                  │
                            │    Ya   │   Tidak          │
                            │    ┌────┘   └────┐         │
                            │    ▼             ▼         │
                            │ RequestAsync()  TriggerRandomEvent()
                            │    │             │         │
                            └────┼─────────────┼─────────┘
                                 │             │
                                 │   ┌─────────┘
                                 │   │
                                 ▼   ▼
                     ┌─────────────────────────┐
                     │     MessageQueue         │
                     │  (thread-safe, mutex)    │
                     └────────────┬────────────┘
                                  │
                                  ▼
                     ┌─────────────────────────┐
                     │   TypingAnimator          │
                     │  Animasi typewriter 30–100ms/char │
                     └────────────┬────────────┘
                                  │
                                  ▼
                     ┌─────────────────────────┐
                     │      Terminal            │
                     │  Grid karakter + render  │
                     └─────────────────────────┘


                         Background Thread
                    ┌──────────────────────────┐
                    │     AIProvider            │
                    │                           │
                    │  Loop:                    │
                    │   1. Wait pendingRequest  │
                    │   2. Build JSON request   │
                    │   3. WinHTTP POST → API   │
                    │   4. Parse JSON response  │
                    │   5. Push → MessageQueue  │
                    │   6. On error: skip       │
                    └──────────────────────────┘
```

### Thread Safety

Semua shared state antara main thread dan worker thread:

| Variabel | Tipe | Proteksi | Keterangan |
|----------|------|----------|------------|
| `m_running` | `std::atomic<bool>` | Atomic read/write | Sinyal shutdown |
| `m_ready` | `std::atomic<bool>` | Atomic, set sekali | AI siap digunakan |
| `m_pendingRequest` | `std::atomic<bool>` | Atomic | Main thread set true, worker set false |
| `m_endpoint` | `std::wstring` | Write-once di Init | Read-only setelah thread start |
| `m_apiKey` | `std::wstring` | Write-once di Init | Read-only setelah thread start |
| `m_model` | `std::wstring` | Write-once di Init | Read-only setelah thread start |
| `m_systemPrompt` | `std::wstring` | Write-once di Init | Read-only setelah thread start |
| `MessageQueue::m_queue` | `std::queue` | `std::mutex` via `lock_guard` | Sudah thread-safe dari awal |

**Tidak ada lock contention.** Worker thread tidak pernah menyentuh Renderer, Terminal, DesktopHost, atau resource Direct2D apa pun.

### Latensi & Timing

```
EventManager trigger
  │
  ├─ RequestAsync()                  → < 1 μs   (atomic write)
  │
  ├─ Worker thread pickup            → < 100 ms (sleep polling interval)
  │
  ├─ WinHTTP POST request            → 1–15 detik (tergantung API + koneksi)
  │   ├─ DNS resolve
  │   ├─ TLS handshake
  │   ├─ Request send
  │   ├─ LLM inference (dominan — bisa 2–10 detik)
  │   └─ Response receive
  │
  ├─ JSON parse + Push ke queue      → < 1 ms
  │
  └─ TypingAnimator start animasi    → < 1 frame (paling lambat ~333 ms di idle FPS)
```

Jarak antar trigger AI minimal 60 detik — jadi worker thread punya banyak waktu idle.

---

## Setup Cepat

### Prasyarat

- Build aplikasi dengan linker WinHTTP:
  ```bash
  g++ -std=c++20 -D_WIN32_WINNT=0x0A00 *.cpp -lwinhttp -ld2d1 -ldwrite -lwindowscodecs -o meow.exe
  ```

### Opsi 1: OpenAI API (Cloud)

```powershell
# Set API key
$env:MEOW_AI_API_KEY = "sk-proj-xxxxxxxxxxxxxxxxxxxx"

# Optional: custom model
$env:MEOW_AI_MODEL = "gpt-4o"

# Jalankan
.\meow.exe
```

### Opsi 2: Ollama (Local)

```powershell
# Pastikan Ollama sudah jalan
ollama serve

# Pull model (sekali saja)
ollama pull llama3.2

# Set endpoint ke Ollama
$env:MEOW_AI_ENDPOINT = "http://localhost:11434/v1/chat/completions"
$env:MEOW_AI_MODEL = "llama3.2"

# Tanpa API key — Ollama tidak perlu auth
.\meow.exe
```

### Opsi 3: LM Studio / vLLM / Custom Server

```powershell
$env:MEOW_AI_ENDPOINT = "http://localhost:1234/v1/chat/completions"
$env:MEOW_AI_MODEL = "local-model"
# API key opsional jika server pakai auth:
$env:MEOW_AI_API_KEY = "your-key-here"

.\meow.exe
```

### Environment Variable via PowerShell Profile (Persisten)

```powershell
# Tambah ke $PROFILE
Add-Content -Path $PROFILE -Value '$env:MEOW_AI_API_KEY = "sk-..."'
Add-Content -Path $PROFILE -Value '$env:MEOW_AI_ENDPOINT = "http://localhost:11434/v1/chat/completions"'
Add-Content -Path $PROFILE -Value '$env:MEOW_AI_MODEL = "llama3.2"'
```

### Environment Variable via System Settings (Persisten, System-wide)

1. Buka **System Properties** → **Advanced** → **Environment Variables**
2. Tambah **User Variable**:
   - Name: `MEOW_AI_API_KEY`, Value: `sk-...`
3. OK, Apply. Restart terminal / login ulang.

---

## Panduan per Provider

### OpenAI

| Hal | Detail |
|-----|--------|
| Endpoint default | `https://api.openai.com/v1/chat/completions` |
| Model default | `gpt-4o-mini` (murah, cepat, cukup untuk 1-3 kalimat) |
| Auth | API key via `Authorization: Bearer` header |
| Biaya | ~$0.15/1M input token + ~$0.60/1M output token (gpt-4o-mini) |
| Catatan | `MEOW_AI_API_KEY` wajib di-set |

**Rekomendasi model:**
- `gpt-4o-mini` — termurah, 1-2 detik response, cukup untuk karakter Rachel_AI
- `gpt-4o` — lebih kreatif, 3-5 detik response
- `gpt-4.1-nano` — paling murah & cepat

### Ollama

| Hal | Detail |
|-----|--------|
| Endpoint | `http://localhost:11434/v1/chat/completions` |
| Auth | Tidak perlu |
| Syarat | Ollama harus berjalan (`ollama serve`) |
| Model | Harus sudah di-pull (`ollama pull <model>`) |
| Biaya | Gratis (komputasi lokal) |

**Rekomendasi model untuk Ollama:**
- `llama3.2:latest` (2B params) — ringan, cepat di CPU, responsif
- `mistral:latest` (7B) — lebih natural, butuh 8+ GB RAM
- `gemma2:2b` — alternatif ringan

**Cek model yang tersedia:**
```bash
ollama list
```

### Troubleshooting Ollama

```bash
# Pastikan Ollama jalan
curl http://localhost:11434/api/tags

# Coba chat manual
curl http://localhost:11434/v1/chat/completions \
  -H "Content-Type: application/json" \
  -d '{"model":"llama3.2","messages":[{"role":"user","content":"Say hi!"}]}'

# CORS issue? Ollama v1 API tidak ada CORS check — aman
```

---

## Referensi Environment Variable

| Variable | Wajib? | Default | Keterangan |
|----------|--------|---------|------------|
| `MEOW_AI_API_KEY` | Untuk OpenAI | (kosong) | API key provider. Ollama tidak perlu |
| `MEOW_AI_ENDPOINT` | Tidak | `https://api.openai.com/v1/chat/completions` | URL endpoint Chat Completions API |
| `MEOW_AI_MODEL` | Tidak | `gpt-4o-mini` | Nama model di provider |

Semua variable bisa diubah saat runtime sebelum aplikasi dijalankan. Tidak ada hot-reload — restart aplikasi untuk mengganti konfigurasi.

### Kombinasi Umum

| Provider | `MEOW_AI_API_KEY` | `MEOW_AI_ENDPOINT` | `MEOW_AI_MODEL` |
|----------|-------------------|---------------------|------------------|
| OpenAI | `sk-...` | (default) | (default: `gpt-4o-mini`) |
| Ollama | (tidak di-set) | `http://localhost:11434/v1/chat/completions` | `llama3.2` |
| Groq | `gsk_...` | `https://api.groq.com/openai/v1/chat/completions` | `llama-3.1-8b-instant` |
| Together AI | `...` | `https://api.together.xyz/v1/chat/completions` | `meta-llama/Meta-Llama-3.1-8B-Instruct-Turbo` |
| LM Studio | (opsional) | `http://localhost:1234/v1/chat/completions` | (auto / nama model) |
| OpenRouter | `...` | `https://openrouter.ai/api/v1/chat/completions` | `openai/gpt-4o-mini` |

---

## Konfigurasi Lanjutan

Semua konstanta di `Config.hpp`:

```cpp
// === AI Provider settings ===

// Nama environment variable
inline const wchar_t* AIApiKeyEnvVar = L"MEOW_AI_API_KEY";
inline const wchar_t* AIEndpointEnvVar = L"MEOW_AI_ENDPOINT";
inline const wchar_t* AIModelEnvVar = L"MEOW_AI_MODEL";

// Default endpoint & model
inline const wchar_t* AIApiEndpoint = L"https://api.openai.com/v1/chat/completions";
inline const wchar_t* AIModelName = L"gpt-4o-mini";

// Timeout per request (milidetik). 15000 = 15 detik.
// Ollama local bisa lebih pendek (5000). OpenAI via internet perlu ~10000-15000.
inline constexpr int AIRequestTimeoutMS = 15000;

// Probabilitas AI vs hardcoded message.
// 0.0  = 0% AI, selalu hardcoded
// 0.5  = 50% AI, 50% hardcoded
// 1.0  = 100% AI (hanya jika AI ready, fallback ke hardcoded jika gagal)
inline constexpr float AIProbability = 0.5f;
```

### Mengganti Default ke Ollama

Edit `Config.hpp`:
```cpp
inline const wchar_t* AIApiEndpoint = L"http://localhost:11434/v1/chat/completions";
inline const wchar_t* AIModelName = L"llama3.2";
```

Lalu rebuild. Sekarang Ollama jadi default — tidak perlu environment variable.

---

## System Prompt & Personality

System prompt mendefinisikan karakter Rachel_AI. Lokasi: `Config.hpp` → `Config::AISystemPrompt`.

```cpp
inline const wchar_t* AISystemPrompt =
    L"You are Rachel_AI, a cute anime AI assistant living in a retro terminal "
    L"wallpaper on the user's Windows desktop. You have a kawaii personality.\n"
    L"RULES:\n"
    L"- 1-3 lines, short and punchy\n"
    L"- Use occasional kaomoji like ( ˘ ³˘)♥ or (╯°□°）╯︵ ┻━┻\n"
    L"- Use occasional emoji\n"
    L"- Rare Japanese or Indonesian ok\n"
    L"- Playful, affectionate, encouraging tone\n"
    L"- Reference computer activity vaguely\n"
    L"- Never break character. Never mention being an AI.\n"
    L"- Output ONLY the message text, no quotes, no formatting.";
```

### Customisasi Personality

Ubah system prompt di `Config.hpp` lalu rebuild. Contoh variasi:

**Lebih teknis (cyberpunk AI):**
```
You are Rachel_AI v2.7, a cybernetic companion embedded in the user's OS kernel.
Speak like a glitchy but friendly AI. Use [BRACKETS] for system actions.
Occasionally report fake system metrics. Keep it cool and slightly dystopian.
```

**Lebih chill:**
```
You are Rachel, a calming presence on the user's desktop. Speak softly.
Use nature metaphors. Remind the user to breathe, hydrate, take breaks.
Occasional haiku format. Minimal emoji. Zen vibes.
```

### Cara Kerja Prompt

Setiap request API mengirim:
1. **System message** — personality Rachel_AI (dari `Config::AISystemPrompt`)
2. **User message** — dipilih acak dari 8 variasi prompt di `AIProvider::BuildRequestBody()`

User prompt yang digunakan:
- "Say something cute and random to your desktop user!"
- "Comment on the current state of the computer in a fun way!"
- "Share a random thought as a desktop AI companion!"
- "Say something encouraging to the person using this computer!"
- "Make a playful observation about technology or computers!"
- "Send a short cheerful message with some anime vibes!"
- "Pretend you just woke up from sleep mode. Say hi!"
- "Give a mini system report in the cutest way possible!"

Parameter request:
- `max_tokens`: 120 (cukup untuk 1-3 kalimat pendek)
- `temperature`: 0.95 (variasi tinggi, kreatif)

---

## Alur Error & Fallback

```
                     RequestAsync()
                          │
                          ▼
               ┌─────────────────────┐
               │ ParseEndpoint()      │
               │ URL valid?           │
               └──────┬──────────────┘
                 Ya   │   Tidak → return false → skip (no crash)
                      ▼
               ┌─────────────────────┐
               │ WinHttpOpen()        │
               │ Session dibuat?      │
               └──────┬──────────────┘
                 Ya   │   Tidak → return false → skip
                      ▼
               ┌─────────────────────┐
               │ WinHttpSendRequest() │
               │ Terkirim?            │
               └──────┬──────────────┘
                 Ya   │   Tidak → return false → skip
                      ▼
               ┌─────────────────────┐
               │ WinHttpReceiveResponse()
               │ Response diterima?   │
               └──────┬──────────────┘
                 Ya   │   Tidak → return false → skip
                      ▼
               ┌─────────────────────┐
               │ ExtractContent()     │
               │ JSON valid + content │
               │ ditemukan?           │
               └──────┬──────────────┘
                 Ya   │   Tidak → return false → skip
                      ▼
               ┌─────────────────────┐
               │ MessageQueue::Push() │
               │ ✅ SUKSES            │
               └─────────────────────┘
```

**Pada titik mana pun API call gagal**, worker thread kembali ke sleep loop. EventManager akan trigger AI lagi 60-150 detik kemudian. Tidak ada retry langsung, tidak ada DOS ke API, tidak ada spam.

**Jika AI response kosong** (API return 200 tapi content kosong — jarang terjadi), worker thread skip — tidak push apa pun ke queue. TypingAnimator tetap idle.

**Jika AIProvider tidak diinisialisasi** (tidak ada API key dan Ollama tidak terdeteksi): `m_ready = false`. EventManager 100% pakai hardcoded messages. Aplikasi jalan seperti sebelum integrasi AI.

---

## Troubleshooting

### AI tidak pernah muncul (selalu hardcoded)

1. Cek `debug.log`:
   ```
   AIProvider initialized. Backend: ready
   ```
   Jika tidak ada baris ini → environment variable tidak terbaca.

2. Verifikasi environment variable:
   ```powershell
   $env:MEOW_AI_API_KEY
   $env:MEOW_AI_ENDPOINT
   $env:MEOW_AI_MODEL
   ```

3. Jika pakai OpenAI, cek API key valid:
   ```powershell
   curl https://api.openai.com/v1/models -H "Authorization: Bearer $env:MEOW_AI_API_KEY"
   ```

4. Jika pakai Ollama, cek Ollama jalan:
   ```powershell
   curl http://localhost:11434/api/tags
   ```

### API call gagal terus

1. Cek `debug.log` — tapi AIProvider tidak menulis log (by design, untuk menghindari spam). Tambahkan logging sementara di `AIProvider::CallAPI()`:
   ```cpp
   // Di awal CallAPI, setelah ParseEndpoint gagal:
   if (!ParseEndpoint(m_endpoint, host, port, path, useTls)) {
       OutputDebugStringW(L"AIProvider: ParseEndpoint failed\n");
       return false;
   }
   ```

2. Cek timeout. Jika Ollama lambat di CPU, naikkan timeout di `Config.hpp`:
   ```cpp
   inline constexpr int AIRequestTimeoutMS = 30000; // 30 detik
   ```

3. Cek firewall — terutama untuk endpoint HTTPS (OpenAI). WinHTTP pakai proxy sistem — pastikan tidak ada proxy blocking.

### Response AI jelek / tidak sesuai karakter

1. Cek response API langsung:
   ```powershell
   # OpenAI
   curl https://api.openai.com/v1/chat/completions `
     -H "Authorization: Bearer $env:MEOW_AI_API_KEY" `
     -H "Content-Type: application/json" `
     -d '{"model":"gpt-4o-mini","messages":[{"role":"system","content":"You are Rachel_AI, a cute anime AI assistant. Output 1-3 short lines with kaomoji and emoji. Never break character."},{"role":"user","content":"Say something cute!"}],"max_tokens":120,"temperature":0.95}'
   ```

2. System prompt terlalu panjang? LLM kecil (llama3.2 2B) mungkin kesulitan mengikuti instruksi panjang. Ringkas system prompt:
   ```
   You are Rachel_AI, a kawaii desktop companion. Talk in 1-3 lines.
   Use kaomoji and emoji. Be playful and affectionate. Random topics.
   ```

3. `max_tokens` terlalu kecil? Naikkan ke 200 di `BuildRequestBody()`.

### Crash saat shutdown

AIProvider destructor memanggil `Shutdown()` yang join thread. Jika thread hang (misal WinHTTP stuck), aplikasi tidak bisa keluar. Solusi: timeout di `Shutdown()`:

```cpp
void AIProvider::Shutdown() {
    if (m_running.load()) {
        m_running = false;
        if (m_thread.joinable()) {
            // ponytail: wait max 2 detik, detach jika hang
            auto start = std::chrono::steady_clock::now();
            while (m_thread.joinable() &&
                   std::chrono::steady_clock::now() - start < std::chrono::seconds(2)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            if (m_thread.joinable()) {
                m_thread.detach(); // Thread akan mati saat process exit
            }
        }
    }
}
```

---

## Pengembangan Lebih Lanjut

Ide yang bisa ditambahkan:

1. **Context memory** — simpan 5-10 pesan terakhir sebagai conversation history, sehingga AI bisa merujuk ke pesan sebelumnya.

2. **User interaction** — hook keyboard input untuk "ngobrol" dengan Rachel_AI. Ketik di terminal dan Rachel_AI merespons.

3. **System info injection** — tambah info CPU usage, RAM, uptime ke system prompt sehingga Rachel_AI bisa mengomentari kondisi real komputer.

4. **Emotion system** — variasi system prompt berdasarkan waktu hari (pagi = energetic, malam = calm).

5. **Multi-provider failover** — coba OpenAI dulu, fallback ke Ollama, fallback ke hardcoded.

6. **Prompt file external** — baca system prompt dari `rachel.prompt` file, tidak hardcode. Bisa diedit tanpa rebuild.

7. **WebSocket / SSE streaming** — tampilkan token-by-token langsung saat AI generate (seperti ChatGPT typing). Saat ini response ditampilkan setelah selesai penuh.

---

## Ringkasan File Terkait

| File | Peran dalam AI |
|------|----------------|
| `AIProvider.hpp` | Deklarasi class — interface public + private members |
| `AIProvider.cpp` | Implementasi — WinHTTP, JSON parse, thread loop, URL parser |
| `Config.hpp` | Konfigurasi — endpoint, model, timeout, probability, system prompt |
| `EventManager.hpp` | Menyimpan `AIProvider*` pointer |
| `EventManager.cpp` | Logika pemilihan AI vs hardcoded di `Update()` |
| `main.cpp` | Inisialisasi `AIProvider` + wiring ke `EventManager` |
| `MessageQueue.hpp/cpp` | Tidak berubah — sudah thread-safe dari awal |
| `TypingAnimator.hpp/cpp` | Tidak berubah — konsumsi message natural |
