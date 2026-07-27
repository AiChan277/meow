#pragma once

class OLEDSaver {
public:
    OLEDSaver();

    // Returns true if the visual state changed (meaning we need a redraw)
    bool Update(float dt);

    float GetOffsetX() const { return m_offsetX; }
    float GetOffsetY() const { return m_offsetY; }
    float GetCursorOffsetX() const { return m_cursorOffsetX; }
    float GetCursorOffsetY() const { return m_cursorOffsetY; }
    float GetScanlinePhase() const { return m_scanlinePhase; }
    float GetBrightnessModifier() const { return m_brightnessModifier; }
    float GetGlowIntensity() const { return m_glowIntensity; }

private:
    float m_shiftTimer;
    float m_nextShiftDelay;
    
    float m_brightnessTimer;
    float m_nextBrightnessDelay;

    float m_offsetX;
    float m_offsetY;
    float m_cursorOffsetX;
    float m_cursorOffsetY;
    float m_scanlinePhase;
    float m_brightnessModifier;
    float m_glowIntensity;

    float GetRandomShiftDelay();
    float GetRandomBrightnessDelay();
    void ApplyRandomShift();
    void ApplyRandomBrightness();
};
