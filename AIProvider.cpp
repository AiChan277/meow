#include "AIProvider.hpp"
#include "Config.hpp"
#include <random>
#include <sstream>
#include <cstdlib>
#include <chrono>

// === Utility: wstring ↔ UTF-8 conversion ===

static std::string ToUtf8(const std::wstring& ws) {
    if (ws.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string result(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &result[0], len, nullptr, nullptr);
    return result;
}

static std::wstring FromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring result(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &result[0], len);
    return result;
}

// Escape string untuk JSON string value (handle " \ \n \r \t)
static std::wstring EscapeJson(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() * 2);
    for (wchar_t c : s) {
        switch (c) {
        case L'"':  out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\n': out += L"\\n";  break;
        case L'\r': out += L"\\r";  break;
        case L'\t': out += L"\\t";  break;
        default:    out += c;       break;
        }
    }
    return out;
}

// === Constructor / Destructor ===

AIProvider::AIProvider(MessageQueue& queue)
    : m_queue(queue)
    , m_running(false)
    , m_ready(false)
    , m_pendingRequest(false)
    , m_isUserRequest(false)
    , m_endpoint(Config::AIApiEndpoint)
    , m_model(Config::AIModelName)
{
}

AIProvider::~AIProvider() {
    Shutdown();
}

// === Initialize ===

bool AIProvider::Initialize() {
    // Baca endpoint dan model dari env var (berlaku untuk semua provider)
    wchar_t epBuf[512] = {};
    if (GetEnvironmentVariableW(Config::AIEndpointEnvVar, epBuf, 512) > 0) {
        m_endpoint = epBuf;
    }
    wchar_t modelBuf[128] = {};
    if (GetEnvironmentVariableW(Config::AIModelEnvVar, modelBuf, 128) > 0) {
        m_model = modelBuf;
    }

    // Baca API key (opsional — Ollama tidak perlu)
    wchar_t keyBuf[256] = {};
    DWORD keyLen = GetEnvironmentVariableW(Config::AIApiKeyEnvVar, keyBuf, 256);
    if (keyLen > 0 && keyLen < 256) {
        m_apiKey = keyBuf;
    }
    // Tanpa API key = Ollama/local mode (tetap ready)

    m_systemPrompt = Config::AISystemPrompt;

    // Start worker thread
    m_running = true;
    m_ready = true;
    m_thread = std::thread(&AIProvider::ThreadLoop, this);

    return true;
}

void AIProvider::Shutdown() {
    if (m_running.load()) {
        m_running = false;
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }
}

// === Public API ===

void AIProvider::RequestAsync() {
    if (m_ready.load()) {
        m_isUserRequest = false;
        m_pendingRequest = true;
    }
}

void AIProvider::RequestWithUserMessage(const std::wstring& userMessage) {
    if (m_ready.load()) {
        // User message selalu prioritas — override pending auto request
        m_userMessage = userMessage;
        m_isUserRequest = true;
        m_pendingRequest = true;

        // Debug: tulis langsung ke file
        FILE* f = fopen("ai_debug.log", "a");
        if (f) {
            fprintf(f, "RequestWithUserMessage called, pendingRequest set to true\n");
            fclose(f);
        }
    }
}

// === Thread Loop ===

void AIProvider::ThreadLoop() {
    FILE* f = fopen("ai_debug.log", "a");
    if (f) { fprintf(f, "ThreadLoop started\n"); fclose(f); }

    while (m_running.load()) {
        if (m_pendingRequest.load()) {
            // Debug
            f = fopen("ai_debug.log", "a");
            if (f) { fprintf(f, "ThreadLoop: processing pending request\n"); fclose(f); }

            m_pendingRequest = false;

            bool isUserReq = m_isUserRequest.load();
            std::wstring userMsg;
            if (isUserReq) {
                userMsg = m_userMessage; // copy, aman — hanya worker thread akses setelah ini
            }

            f = fopen("ai_debug.log", "a");
            if (f) {
                fprintf(f, "ThreadLoop: isUserReq=%d, calling CallAPI...\n", isUserReq);
                fclose(f);
            }

            std::wstring aiMessage;
            bool apiOk = CallAPI(aiMessage);
            f = fopen("ai_debug.log", "a");
            if (f) {
                fprintf(f, "ThreadLoop: CallAPI returned %d, msgLen=%zu\n", apiOk, aiMessage.size());
                fclose(f);
            }
            if (apiOk && !aiMessage.empty()) {
                // Simpan ke conversation history (max N pasang)
                if (isUserReq && !userMsg.empty()) {
                    m_conversationHistory.push_back({userMsg, aiMessage});
                    if ((int)m_conversationHistory.size() > Config::ConversationHistoryMax) {
                        m_conversationHistory.pop_front();
                    }
                }
                m_queue.Push(aiMessage);
            }
        }
        // Sleep dalam potongan kecil agar responsif terhadap shutdown
        for (int i = 0; i < 10 && m_running.load() && !m_pendingRequest.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

// === WinHTTP API Call ===

#define DBG(fmt, ...) do { \
    FILE* _f = fopen("ai_debug.log", "a"); \
    if (_f) { fprintf(_f, "CallAPI: " fmt "\n", ##__VA_ARGS__); fclose(_f); } \
} while(0)

bool AIProvider::CallAPI(std::wstring& result) {
    std::wstring host;
    INTERNET_PORT port = 443;
    std::wstring path;
    bool useTls = true;

    DBG("parsing endpoint: %ls", m_endpoint.c_str());
    if (!ParseEndpoint(m_endpoint, host, port, path, useTls)) {
        DBG("ParseEndpoint FAILED");
        return false;
    }

    DBG("host=%ls, port=%d, path=%ls, tls=%d", host.c_str(), (int)port, path.c_str(), useTls);

    HINTERNET hSession = WinHttpOpen(
        L"Meow-RachelAI/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) {
        DBG("WinHttpOpen FAILED, err=%d", (int)GetLastError());
        return false;
    }

    WinHttpSetTimeouts(hSession,
        Config::AIRequestTimeoutMS,
        Config::AIRequestTimeoutMS,
        Config::AIRequestTimeoutMS,
        Config::AIRequestTimeoutMS
    );

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        DBG("WinHttpConnect FAILED, err=%d", (int)GetLastError());
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD flags = useTls ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"POST",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags
    );
    if (!hRequest) {
        DBG("WinHttpOpenRequest FAILED, err=%d", (int)GetLastError());
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // Build request body (UTF-8)
    std::wstring body = BuildRequestBody();
    std::string utf8Body = ToUtf8(body);
    DBG("request body size=%zu", utf8Body.size());

    // Headers
    std::wstring headers = L"Content-Type: application/json\r\n";
    if (!m_apiKey.empty()) {
        headers += L"Authorization: Bearer " + m_apiKey + L"\r\n";
    }

    BOOL ok = WinHttpSendRequest(
        hRequest,
        headers.c_str(),
        (DWORD)headers.size(),
        (LPVOID)utf8Body.c_str(),
        (DWORD)utf8Body.size(),
        (DWORD)utf8Body.size(),
        0
    );

    if (!ok) {
        DBG("WinHttpSendRequest FAILED, err=%d", (int)GetLastError());
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DBG("request sent, waiting for response...");

    ok = WinHttpReceiveResponse(hRequest, nullptr);
    if (!ok) {
        DBG("WinHttpReceiveResponse FAILED, err=%d", (int)GetLastError());
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // Baca response body
    std::string responseBody;
    DWORD bytesRead = 0;
    char buffer[4096];
    while (WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        responseBody.append(buffer, bytesRead);
    }

    DBG("response size=%zu", responseBody.size());

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (responseBody.empty()) {
        DBG("response body EMPTY");
        return false;
    }

    result = ExtractContent(responseBody);
    DBG("extracted content: %zu chars", result.size());
    return !result.empty();
}

// === JSON Request Body Builder ===

std::wstring AIProvider::BuildRequestBody() {
    std::wstring escapedSystem = EscapeJson(m_systemPrompt);

    std::wstring body;
    body += L"{";
    body += L"\"model\":\"" + EscapeJson(m_model) + L"\",";
    body += L"\"messages\":[";

    // System prompt
    body += L"{\"role\":\"system\",\"content\":\"" + escapedSystem + L"\"},";

    if (m_isUserRequest.load()) {
        // Mode chat: tambahkan conversation history
        for (const auto& [user, assistant] : m_conversationHistory) {
            body += L"{\"role\":\"user\",\"content\":\"" + EscapeJson(user) + L"\"},";
            body += L"{\"role\":\"assistant\",\"content\":\"" + EscapeJson(assistant) + L"\"},";
        }
        // Pesan user saat ini
        body += L"{\"role\":\"user\",\"content\":\"" + EscapeJson(m_userMessage) + L"\"}";
    } else {
        // Mode auto: random user prompt (seperti sebelumnya)
        static const std::wstring userPrompts[] = {
            L"Say something cute and random to your desktop user!",
            L"Comment on the current state of the computer in a fun way!",
            L"Share a random thought as a desktop AI companion!",
            L"Say something encouraging to the person using this computer!",
            L"Make a playful observation about technology or computers!",
            L"Send a short cheerful message with some anime vibes!",
            L"Pretend you just woke up from sleep mode. Say hi!",
            L"Give a mini system report in the cutest way possible!",
        };

        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, (int)(std::size(userPrompts) - 1));
        const std::wstring& userPrompt = userPrompts[dis(gen)];
        body += L"{\"role\":\"user\",\"content\":\"" + EscapeJson(userPrompt) + L"\"}";
    }

    body += L"],";
    body += L"\"max_tokens\":120,";
    body += L"\"temperature\":0.95";
    body += L"}";
    return body;
}

// === Manual JSON Content Extractor ===
// Ekstrak field "content" dari response chat completions API.
// Format: "choices":[{"message":{"content":"...teks..."}}]
// ponytail: manual extraction replaces 25000-line json.hpp. Re-evaluate if response shape changes.

std::wstring AIProvider::ExtractContent(const std::string& responseBody) {
    // Cari substring "content":
    const char* PATTERN = "\"content\":";
    size_t pos = responseBody.find(PATTERN);
    if (pos == std::string::npos) return {};

    pos += strlen(PATTERN);

    // Skip whitespace
    while (pos < responseBody.size() && (responseBody[pos] == ' ' || responseBody[pos] == '\t')) {
        pos++;
    }

    // Harus diawali quote
    if (pos >= responseBody.size() || responseBody[pos] != '"') return {};
    pos++; // lewati quote pembuka

    // Baca konten sampai quote penutup (handle escape \")
    std::string content;
    while (pos < responseBody.size()) {
        if (responseBody[pos] == '\\' && pos + 1 < responseBody.size()) {
            // Escape sequence
            char next = responseBody[pos + 1];
            if (next == '"') {
                content += '"';
                pos += 2;
            } else if (next == '\\') {
                content += '\\';
                pos += 2;
            } else if (next == 'n') {
                content += '\n';
                pos += 2;
            } else if (next == 'r') {
                content += '\r';
                pos += 2;
            } else if (next == 't') {
                content += '\t';
                pos += 2;
            } else if (next == 'u') {
                // Unicode escape \uXXXX — ekstrak 4 hex digit
                if (pos + 6 <= responseBody.size()) {
                    std::string hex = responseBody.substr(pos + 2, 4);
                    unsigned int codePoint = (unsigned int)std::stoul(hex, nullptr, 16);
                    if (codePoint < 0x80) {
                        content += (char)codePoint;
                    } else if (codePoint < 0x800) {
                        content += (char)(0xC0 | (codePoint >> 6));
                        content += (char)(0x80 | (codePoint & 0x3F));
                    } else {
                        content += (char)(0xE0 | (codePoint >> 12));
                        content += (char)(0x80 | ((codePoint >> 6) & 0x3F));
                        content += (char)(0x80 | (codePoint & 0x3F));
                    }
                    pos += 6;
                } else {
                    pos++;
                }
            } else {
                content += next;
                pos += 2;
            }
        } else if (responseBody[pos] == '"') {
            // Quote penutup — selesai
            break;
        } else {
            content += responseBody[pos];
            pos++;
        }
    }

    return FromUtf8(content);
}

// === URL Parser ===
// ponytail: manual parsing, no winhttp cracker dependency

bool AIProvider::ParseEndpoint(const std::wstring& url,
                                std::wstring& host, INTERNET_PORT& port,
                                std::wstring& path, bool& useTls) {
    size_t schemeEnd = url.find(L"://");
    if (schemeEnd == std::wstring::npos) return false;

    std::wstring scheme = url.substr(0, schemeEnd);
    useTls = (scheme == L"https");

    port = useTls ? 443 : 80;

    size_t hostStart = schemeEnd + 3;
    size_t pathStart = url.find(L'/', hostStart);

    std::wstring hostPort;
    if (pathStart == std::wstring::npos) {
        hostPort = url.substr(hostStart);
        path = L"/";
    } else {
        hostPort = url.substr(hostStart, pathStart - hostStart);
        path = url.substr(pathStart);
    }

    // Cek custom port (host:port)
    size_t portSep = hostPort.find(L':');
    if (portSep != std::wstring::npos) {
        host = hostPort.substr(0, portSep);
        port = (INTERNET_PORT)std::stoul(hostPort.substr(portSep + 1));
    } else {
        host = hostPort;
    }

    return !host.empty();
}
