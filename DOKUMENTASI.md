# Dokumentasi Kode Program — Meow

## Ringkasan Proyek

**Meow** adalah aplikasi Windows wallpaper interaktif yang merender terminal bergaya retro (CRT phosphor green) langsung di atas desktop background. Terminal ini menampilkan pesan dari karakter AI bernama "Rachel_AI" dengan animasi typewriter, efek visual CRT (scanlines + noise), deteksi perangkat USB, jam, dan sistem perlindungan OLED burn-in.

Lisensi: MIT — © 2026 Rachel

---

## Arsitektur Sistem

```
┌─────────────────────────────────────────────────────────────┐
│  main.cpp (Entry Point — WinMain)                           │
│  ├─ DesktopHost     → Window di atas desktop wallpaper      │
│  ├─ Renderer        → Direct2D + DirectWrite rendering      │
│  ├─ Terminal        → Grid karakter terminal virtual        │
│  ├─ MessageQueue    → Antrean pesan thread-safe             │
│  ├─ TypingAnimator  → Animasi typewriter karakter           │
│  ├─ EventManager    → Penjadwal event acak                  │
│  │   ├─ ClockProvider → Provider jam (setiap 10 menit)     │
│  │   └─ USBWatcher    → Deteksi plug/unplug USB             │
│  ├─ CRTPostEffect   → Efek scanline + noise overlay         │
│  └─ OLEDSaver       → Pixel shifting + brightness random    │
└─────────────────────────────────────────────────────────────┘
```

Loop utama:
1. Proses pesan Windows (PeekMessage / DispatchMessage)
2. Deteksi fullscreen app → skip render (hemat resource)
3. Deteksi device lost → reinit render target
4. Update semua subsystem (Terminal, Animator, EventManager, OLEDSaver)
5. Jika ada state berubah (`dirty`) → render frame baru
6. Jika idle > 2 detik → turun ke 3 FPS, jika tidak → 15 FPS

---

## File per File

### 1. `main.cpp` — Entry Point Aplikasi

**Fungsi:** `WinMain` — entry point aplikasi Windows GUI (bukan console).

**Flow:**
1. Set prioritas proses ke `BELOW_NORMAL_PRIORITY_CLASS` (tidak ganggu aplikasi lain)
2. Set DPI awareness ke `PER_MONITOR_AWARE_V2` (tampilan tajam di multi-monitor)
3. Inisialisasi `DesktopHost` — buat window di atas desktop
4. Inisialisasi `Renderer` — Direct2D + DirectWrite
5. Inisialisasi `CRTPostEffect` — efek scanline/noise
6. Hitung ukuran grid terminal dari ukuran layar (dikurangi padding 80px)
7. Buat `Terminal`, `MessageQueue`, `TypingAnimator`, `EventManager`, `OLEDSaver`
8. Trigger boot sequence (3 pesan pembuka + jam)
9. **Main loop:** proses message → update → render dengan adaptive FPS

**Fungsi bantu:**
- `Log()` — tulis ke `debug.log`
- `IsFullscreenAppRunning()` — deteksi aplikasi fullscreen via `SHQueryUserNotificationState`

---

### 2. `Config.hpp` — Konfigurasi Global

Semua konstanta terpusat dalam namespace `Config`:

| Kategori | Konstanta | Nilai | Fungsi |
|----------|-----------|-------|--------|
| FPS | `TargetFPS` | 15 | FPS saat ada animasi |
| FPS | `IdleFPS` | 3 | FPS saat idle (hemat resource) |
| Terminal | `CharWidth` / `CharHeight` | 12×24 px | Ukuran grid karakter |
| Terminal | `TypewriterDelayMinMS` / `MaxMS` | 30–100 ms | Delay acak animasi ketik |
| Terminal | `CursorBlinkIntervalMS` | 500 ms | Interval kedip kursor |
| OLED | `OLEDShiftIntervalMinSeconds` / `MaxSeconds` | 20–60 s | Interval pixel shift acak |
| OLED | `OLEDBrightnessIntervalMinSeconds` / `MaxSeconds` | 120–300 s | Interval brightness acak |
| Idle | `IdleThresholdSeconds` | 2.0 s | Waktu tunggu sebelum idle |
| Font | `FontFamily` | Consolas | Font monospace |
| Font | `FontSize` | 20.0f | Ukuran font |

---

### 3. `DesktopHost.hpp` / `.cpp` — Manajemen Window Desktop

**Peran utama:** Membuat window yang dirender **di atas wallpaper tapi di bawah icon desktop**.

**Teknik:** Teknik standar ala Wallpaper Engine / Lively Wallpaper:
1. Kirim pesan `0x052C` ke `Progman` → memicu Windows membuat `WorkerW` window
2. Cari `WorkerW` window yang mengandung `SHELLDLL_DefView`
3. Buat window kita sebagai **child** dari `WorkerW` → otomatis di atas wallpaper, di bawah icon

**Window ganda:**
- **Message window** (`HWND_MESSAGE`) — hanya untuk menerima pesan Windows (hidden)
- **Render window** (`WS_CHILD | WS_VISIBLE`) — window Direct2D yang dirender

**Reinit otomatis:** Saat `TaskbarCreated`, `WM_DISPLAYCHANGE`, `WM_SETTINGCHANGE`, atau `WM_DPICHANGED` terdeteksi, flag `m_needsReinit` di-set. Main loop akan menghancurkan dan membuat ulang render window.

**Render window proc:**
- `WM_NCHITTEST` → `HTTRANSPARENT` (click-through — klik menerus ke desktop)
- `WM_ERASEBKGND` → return 1 (skip background erase, Direct2D yang handle)

---

### 4. `WorkerW.hpp` / `.cpp` — Helper WorkerW

**Fungsi:**
- `SpawnWorkerW()` — Kirim `SendMessageTimeoutW(progman, 0x052C, ...)` untuk memicu Windows membuat WorkerW. Sleep 50ms setelahnya untuk beri waktu Explorer.
- `GetWorkerW()` — Enumerasi semua window top-level via `EnumWindows`, cari yang mengandung `SHELLDLL_DefView`. Find sibling `WorkerW`. Jika gagal, fallback ke `SHELLDLL_DefView` langsung.

---

### 5. `Renderer.hpp` / `.cpp` — Rendering Direct2D

**Peran:** Abstraksi rendering Direct2D + DirectWrite.

**Resource yang dibuat:**
- `ID2D1Factory` — factory Direct2D (single-threaded)
- `IDWriteFactory` — factory DirectWrite
- `ID2D1HwndRenderTarget` — render target ke window
- `ID2D1SolidColorBrush` — brush warna phosphor green `(0.2, 1.0, 0.2)` = hijau CRT
- `IDWriteTextFormat` — format teks (Consolas 20pt)

**Method kunci:**
- `Initialize(hwnd)` — Buat/daur ulang render target (factory hanya dibuat sekali, survive reinit)
- `DrawTextW(...)` — Render teks dengan alpha + brightness modifier (untuk OLED Saver)
- `DrawCursor(...)` — Render kursor blok
- `Clear()` — Bersihkan layar ke hijau sangat gelap `(0.02, 0.05, 0.02)`
- `EndDraw()` — Deteksi `D2DERR_RECREATE_TARGET` → trigger cleanup

---

### 6. `Terminal.hpp` / `.cpp` — Grid Terminal Virtual

**Peran:** Simulasi terminal karakter dalam grid `cols × rows`.

**State yang dikelola:**
- `m_lines` — `vector<wstring>` sejumlah baris terminal
- `m_cursorX`, `m_cursorY` — posisi kursor saat ini
- `m_cursorBlinkTimer` / `m_cursorVisible` — state kedip kursor

**Method kunci:**
- `AppendChar(c)` — Tambah satu karakter di posisi kursor. Handle newline (`\n`), carriage return (`\r`), dan line wrap otomatis.
- `NewLine()` — Pindah ke baris baru. **Alih-alih scroll**, layar di-clear saat kursor melebihi `rows`. Ini adalah pilihan desain — setiap "sesi" event menampilkan konten baru, bukan log bergulir.
- `Update(dt)` — Update timer kedip kursor (500ms interval)
- `Render(...)` — Render semua baris + kursor dengan offset dari OLEDSaver

---

### 7. `MessageQueue.hpp` / `.cpp` — Antrean Pesan Thread-Safe

**Peran:** Antrean `wstring` dengan mutex — jembatan antara producer (EventManager, USBWatcher, ClockProvider) dan consumer (TypingAnimator).

**Method:**
- `Push(msg)` — Tambah pesan ke antrean (thread-safe via `lock_guard`)
- `Pop()` — Ambil pesan depan, return `nullopt` jika kosong
- `IsEmpty()` — Cek apakah antrean kosong

---

### 8. `TypingAnimator.hpp` / `.cpp` — Animasi Typewriter

**Peran:** Ambil pesan dari `MessageQueue` satu per satu, tampilkan karakter demi karakter ke `Terminal` dengan delay acak.

**Flow per pesan:**
1. Pop pesan dari antrean
2. Tampilkan prefix `> ` di terminal
3. Loop: tampilkan 1 karakter, tunggu delay random 30–100ms
4. Setelah semua karakter tampil, tambahkan 2 newline (pemisah antar event)

**Randomisasi:** `std::mt19937` + `std::uniform_real_distribution` untuk timing natural.

---

### 9. `EventManager.hpp` / `.cpp` — Penjadwal Event Acak

**Peran:** Menjadwalkan event acak ke `MessageQueue`. Event internal (`TriggerRandomEvent`) dan eksternal (USBWatcher, ClockProvider).

**Inisialisasi:**
- Inisialisasi `USBWatcher` (tidak fatal jika gagal)
- Set delay event pertama secara acak

**Boot sequence (`TriggerBootSequence`):**
1. "Booting up! Wait for me..."
2. "Initializing subsystems... [DONE]"
3. "System ready! I'm here for you!"
4. Trigger jam (tampilkan waktu saat startup)

**Update loop:**
- Timer event: setiap 60–150 detik, trigger pesan acak dari pool 27+ pesan Rachel_AI
- Timer jam: setiap 600 detik (10 menit), trigger ClockProvider

**Pool pesan Rachel_AI:** Karakter AI dengan kepribadian anime/kawaii — pesan Jepang, Indonesia, dan Inggris dengan emoticon dan kaomoji.

---

### 10. `ClockProvider.hpp` / `.cpp` — Provider Jam

**Peran:** Format waktu sekarang (`HH:MM`) dalam format teks besar, push ke `MessageQueue`.

Menggunakan `std::time()` + `std::localtime()` + `std::put_time`.

---

### 11. `USBWatcher.hpp` / `.cpp` — Deteksi Perangkat USB

**Peran:** Monitor plug/unplug perangkat USB via `WM_DEVICECHANGE`.

**Implementasi:**
- Buat hidden message window (`HWND_MESSAGE`)
- Register device notification via `RegisterDeviceNotificationW` dengan `GUID_DEVINTERFACE_USB_DEVICE`
- `HandleDeviceChange`:
  - `DBT_DEVICEARRIVAL` → push pesan "USB device connected" + scanning descriptor
  - `DBT_DEVICEARRIVAL` dengan `DBT_DEVTYP_VOLUME` → push pesan dengan drive letter
  - `DBT_DEVICEREMOVECOMPLETE` → push pesan "USB device disconnected"

---

### 12. `CRTPostEffect.hpp` / `.cpp` — Efek Visual CRT

**Peran:** Overlay efek monitor CRT di atas render terminal.

**Dua layer efek:**
1. **Scanlines** — Garis horizontal semi-transparan setiap 4px, dengan phase offset dinamis
2. **Noise** — Bitmap 256×256 pixel noise grayscale acak, di-tile ke seluruh layar. Opacity diatur oleh `glowIntensity` dari OLEDSaver.

---

### 13. `OLEDSaver.hpp` / `.cpp` — Perlindungan OLED Burn-in

**Peran:** Mencegah burn-in di layar OLED dengan menggeser posisi render secara acak dan memvariasikan brightness.

**Dua mekanisme:**

| Mekanisme | Interval | Efek |
|-----------|----------|------|
| Pixel shift | 20–60 detik | Geser offset X/Y ±3px, kursor ±2px, scanline phase acak, glow intensity acak |
| Brightness | 120–300 detik | Variasi brightness multiplier 0.97–1.03 |

Semua offset diberikan ke `Terminal::Render()` dan `CRTPostEffect::Render()` sebagai parameter.

---

### 14. `build_err.txt` / `build_out.txt` / `err.txt` / `out.txt`

File log build dan output error. Kemungkinan artefak proses build, bukan bagian runtime.

---

### 15. `.gitignore`

Standar gitignore untuk proyek C++ Windows: mengabaikan file build (`*.exe`, `*.obj`, `*.dll`), direktori build, log, dan temporary files.

---

## Diagram Alur Data

```
USBWatcher ──┐
             │
ClockProvider ──┼──→ MessageQueue ──→ TypingAnimator ──→ Terminal ──┐
             │                                                        │
EventManager ──┘                                                      │
                                                                      │
                                          OLEDSaver ──→ offset/bright │
                                                                      │
                                                          ↓           │
                                          CRTPostEffect (scanlines+noise)
                                                          ↓
                                                     Renderer
                                                          ↓
                                                    DesktopHost window
                                                          ↓
                                                     Layar Desktop
```

## Cara Build

Proyek C++ Windows dengan Direct2D/DirectWrite. Build dengan Visual Studio atau CMake.

**Dependensi:**
- Windows SDK (minimal Windows 10)
- Direct2D (`d2d1.h`)
- DirectWrite (`dwrite.h`)
- User32, Shell32, Gdi32

**Linker flags minimal:**
```
d2d1.lib dwrite.lib windowscodecs.lib
```

---

## Poin Teknis Penting

1. **Thread safety:** MessageQueue satu-satunya komponen dengan mutex. Producer-consumer antar komponen.
2. **Device lost handling:** Renderer mendeteksi `D2DERR_RECREATE_TARGET`, main loop melakukan reinit penuh.
3. **Adaptive FPS:** 15 FPS saat aktif, 3 FPS saat idle > 2 detik. Saat fullscreen app terdeteksi, render di-skip total (sleep 500ms).
4. **Click-through:** Render window mengembalikan `HTTRANSPARENT` — tidak menangkap klik mouse, meneruskan ke desktop.
5. **No scroll — clear:** Terminal tidak scroll seperti terminal biasa. Saat kursor melebihi baris, layar di-clear. Ini pilihan desain agar setiap "sesi" event rapi.
6. **OLED protection:** Pixel shift periodik + variasi brightness mencegah burn-in di layar OLED.
