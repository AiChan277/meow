#pragma once

#include <string>
#include <thread>
#include <atomic>
#include <functional>

// Forward declare COM interfaces (avoid pulling full sapi.h in header)
struct ISpRecognizer;
struct ISpRecoContext;
struct ISpRecoGrammar;
struct SPPHRASE;

class VoiceInput {
public:
    VoiceInput();
    ~VoiceInput();

    // Initialize SAPI, start background thread.
    // onRecognized: callback saat speech recognition berhasil (dipanggil dari worker thread).
    // Return false jika SAPI tidak tersedia (graceful degrade — keyboard tetap jalan).
    bool Initialize(std::function<void(const std::wstring&)> onRecognized);

    // Mulai listening (set dictation state ke ACTIVE)
    void StartListening();

    // Stop listening (set dictation state ke INACTIVE)
    void StopListening();

    // Apakah sedang listening?
    bool IsListening() const { return m_listening.load(); }

    // Cleanup — stop thread + release COM
    void Shutdown();

private:
    void ThreadLoop();
    void ProcessEvents();
    std::wstring ExtractPhraseText(struct SPPHRASE* pPhrase);

    std::function<void(const std::wstring&)> m_onRecognized;
    std::thread m_thread;
    std::atomic<bool> m_running;
    std::atomic<bool> m_listening;
    std::atomic<bool> m_initialized;

    // COM interfaces
    ISpRecognizer* m_recognizer;
    ISpRecoContext* m_context;
    ISpRecoGrammar* m_grammar;
};
