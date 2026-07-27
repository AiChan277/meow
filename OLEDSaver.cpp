#include "OLEDSaver.hpp"
#include "Config.hpp"
#include <random>

OLEDSaver::OLEDSaver()
    : m_shiftTimer(0.0f),
      m_brightnessTimer(0.0f),
      m_offsetX(0.0f),
      m_offsetY(0.0f),
      m_cursorOffsetX(0.0f),
      m_cursorOffsetY(0.0f),
      m_scanlinePhase(0.0f),
      m_brightnessModifier(1.0f),
      m_glowIntensity(0.03f) {
    m_nextShiftDelay = GetRandomShiftDelay();
    m_nextBrightnessDelay = GetRandomBrightnessDelay();
}

float OLEDSaver::GetRandomShiftDelay() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(
        static_cast<float>(Config::OLEDShiftIntervalMinSeconds),
        static_cast<float>(Config::OLEDShiftIntervalMaxSeconds)
    );
    return dis(gen);
}

float OLEDSaver::GetRandomBrightnessDelay() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(
        static_cast<float>(Config::OLEDBrightnessIntervalMinSeconds),
        static_cast<float>(Config::OLEDBrightnessIntervalMaxSeconds)
    );
    return dis(gen);
}

void OLEDSaver::ApplyRandomShift() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> disOffset(-3.0f, 3.0f);
    std::uniform_real_distribution<float> disCursorOffset(-2.0f, 2.0f);
    std::uniform_real_distribution<float> disPhase(0.0f, 4.0f);
    std::uniform_real_distribution<float> disGlow(0.025f, 0.035f);

    m_offsetX = disOffset(gen);
    m_offsetY = disOffset(gen);
    m_cursorOffsetX = disCursorOffset(gen);
    m_cursorOffsetY = disCursorOffset(gen);
    m_scanlinePhase = disPhase(gen);
    m_glowIntensity = disGlow(gen);
}

void OLEDSaver::ApplyRandomBrightness() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> disBright(0.97f, 1.03f);

    m_brightnessModifier = disBright(gen);
}

bool OLEDSaver::Update(float dt) {
    bool dirty = false;

    m_shiftTimer += dt;
    if (m_shiftTimer >= m_nextShiftDelay) {
        m_shiftTimer -= m_nextShiftDelay;
        m_nextShiftDelay = GetRandomShiftDelay();
        ApplyRandomShift();
        dirty = true;
    }

    m_brightnessTimer += dt;
    if (m_brightnessTimer >= m_nextBrightnessDelay) {
        m_brightnessTimer -= m_nextBrightnessDelay;
        m_nextBrightnessDelay = GetRandomBrightnessDelay();
        ApplyRandomBrightness();
        dirty = true;
    }

    return dirty;
}
