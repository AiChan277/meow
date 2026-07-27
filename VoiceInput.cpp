#include "VoiceInput.hpp"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <sapi.h>
#include <chrono>

// ponytail: SAPI dictation recognizer, polling-based.
// No window messages, no Win32 events — just 100ms poll loop.
// If recognition quality is poor, switch to SetNotifyWin32Event pattern.

VoiceInput::VoiceInput()
    : m_running(false)
    , m_listening(false)
    , m_initialized(false)
    , m_recognizer(nullptr)
    , m_context(nullptr)
    , m_grammar(nullptr)
{
}

VoiceInput::~VoiceInput() {
    Shutdown();
}

bool VoiceInput::Initialize(std::function<void(const std::wstring&)> onRecognized) {
    m_onRecognized = std::move(onRecognized);

    m_running = true;
    m_thread = std::thread(&VoiceInput::ThreadLoop, this);

    // Tunggu sebentar untuk thread init
    for (int i = 0; i < 30 && !m_initialized.load() && m_running.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return m_initialized.load();
}

void VoiceInput::Shutdown() {
    if (m_running.load()) {
        m_running = false;
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }
}

void VoiceInput::StartListening() {
    if (m_grammar && m_initialized.load()) {
        m_grammar->SetDictationState(SPRS_ACTIVE);
        m_listening = true;
    }
}

void VoiceInput::StopListening() {
    if (m_grammar) {
        m_grammar->SetDictationState(SPRS_INACTIVE);
        m_listening = false;
    }
}

// === Thread Loop ===

void VoiceInput::ThreadLoop() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        m_initialized = false;
        return;
    }

    // Buat in-process recognizer
    hr = CoCreateInstance(CLSID_SpInprocRecognizer, nullptr, CLSCTX_ALL,
                          IID_ISpRecognizer, (void**)&m_recognizer);
    if (FAILED(hr) || !m_recognizer) {
        CoUninitialize();
        m_initialized = false;
        return;
    }

    // Buat reco context
    hr = m_recognizer->CreateRecoContext(&m_context);
    if (FAILED(hr) || !m_context) {
        m_recognizer->Release();
        m_recognizer = nullptr;
        CoUninitialize();
        m_initialized = false;
        return;
    }

    // Set interest: hanya recognition events
    ULONGLONG interest = SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_FALSE_RECOGNITION);
    m_context->SetInterest(interest, interest);

    // Buat grammar + load dictation
    hr = m_context->CreateGrammar(0, &m_grammar);
    if (FAILED(hr) || !m_grammar) {
        m_context->Release();
        m_context = nullptr;
        m_recognizer->Release();
        m_recognizer = nullptr;
        CoUninitialize();
        m_initialized = false;
        return;
    }

    // Load dictation topic (general speech recognition)
    hr = m_grammar->LoadDictation(nullptr, SPLO_STATIC);
    if (FAILED(hr)) {
        m_grammar->Release();
        m_grammar = nullptr;
        m_context->Release();
        m_context = nullptr;
        m_recognizer->Release();
        m_recognizer = nullptr;
        CoUninitialize();
        m_initialized = false;
        return;
    }

    m_initialized = true;

    // Main poll loop
    while (m_running.load()) {
        ProcessEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Cleanup
    if (m_grammar) {
        m_grammar->SetDictationState(SPRS_INACTIVE);
        m_grammar->Release();
        m_grammar = nullptr;
    }
    if (m_context) {
        m_context->Release();
        m_context = nullptr;
    }
    if (m_recognizer) {
        m_recognizer->Release();
        m_recognizer = nullptr;
    }
    CoUninitialize();
}

// === Event Processing ===

void VoiceInput::ProcessEvents() {
    if (!m_context) return;

    SPEVENT events[8];
    ULONG count = 0;

    HRESULT hr = m_context->GetEvents(std::size(events), events, &count);
    if (FAILED(hr)) return;

    for (ULONG i = 0; i < count; ++i) {
        switch (events[i].eEventId) {
        case SPEI_RECOGNITION:
            if (events[i].lParam && m_onRecognized) {
                ISpRecoResult* result = reinterpret_cast<ISpRecoResult*>(events[i].lParam);
                SPPHRASE* pPhrase = nullptr;
                if (SUCCEEDED(result->GetPhrase(&pPhrase)) && pPhrase) {
                    std::wstring text = ExtractPhraseText(pPhrase);
                    CoTaskMemFree(pPhrase);

                    if (!text.empty()) {
                        // Trim trailing whitespace/dot
                        while (!text.empty() && (text.back() == L' ' || text.back() == L'.')) {
                            text.pop_back();
                        }
                        if (!text.empty()) {
                            m_onRecognized(text);
                        }
                    }
                }
            }
            break;

        case SPEI_FALSE_RECOGNITION:
            // Abaikan false positives
            break;
        }
    }
}

// === Extract Phrase Text ===

std::wstring VoiceInput::ExtractPhraseText(SPPHRASE* pPhrase) {
    if (!pPhrase) return {};

    std::wstring result;

    if (pPhrase->Rule.ulCountOfElements > 0) {
        const SPPHRASEELEMENT* elements = pPhrase->pElements;
        for (ULONG i = 0; i < pPhrase->Rule.ulCountOfElements; ++i) {
            if (elements[i].pszDisplayText) {
                if (!result.empty() && result.back() != L' ') {
                    result += L' ';
                }
                result += elements[i].pszDisplayText;
            }
        }
    }

    return result;
}
