#pragma once

#include "MessageQueue.hpp"
#include <string>
#include <thread>
#include <atomic>
#include <deque>
#include <windows.h>
#include <winhttp.h>

class AIProvider {
public:
    AIProvider(MessageQueue& queue);
    ~AIProvider();

    // Validasi API key / Ollama endpoint, start background thread.
    // Return false jika tidak ada backend AI yang tersedia (aplikasi tetap jalan dengan hardcoded).
    bool Initialize();

    // Stop background thread, cleanup WinHTTP handles.
    void Shutdown();

    // Trigger satu API call. Non-blocking — worker thread yang mengerjakan.
    // Aman dipanggil dari main thread kapan saja.
    void RequestAsync();

    // Kirim pesan user ke AI (mode chat). Non-blocking.
    // Worker thread kirim dengan conversation history, response masuk ke MessageQueue.
    void RequestWithUserMessage(const std::wstring& userMessage);

    // True jika API key dikonfigurasi DAN thread siap.
    bool IsReady() const { return m_ready.load(); }

    // True jika sedang ada request yang belum selesai.
    bool IsPending() const { return m_pendingRequest.load(); }

private:
    void ThreadLoop();
    bool CallAPI(std::wstring& result);
    std::wstring BuildRequestBody();
    std::wstring ExtractContent(const std::string& responseBody);

    // Parse URL jadi components (host, port, path, useTls)
    bool ParseEndpoint(const std::wstring& url,
                       std::wstring& host, INTERNET_PORT& port,
                       std::wstring& path, bool& useTls);

    MessageQueue& m_queue;
    std::thread m_thread;
    std::atomic<bool> m_running;
    std::atomic<bool> m_ready;
    std::atomic<bool> m_pendingRequest;

    // Conversation history: pair (user_msg, assistant_msg)
    // Max N pasang, FIFO. Hanya disentuh worker thread.
    std::deque<std::pair<std::wstring, std::wstring>> m_conversationHistory;

    // Pesan user yang menunggu diproses (mode chat)
    std::wstring m_userMessage;
    std::atomic<bool> m_isUserRequest;

    // Ditulis sekali di Initialize(), read-only di worker thread — aman tanpa mutex
    std::wstring m_endpoint;
    std::wstring m_apiKey;
    std::wstring m_model;
    std::wstring m_systemPrompt;
};
