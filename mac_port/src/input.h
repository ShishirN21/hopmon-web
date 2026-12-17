#pragma once

#include <SDL.h>
#include <cstdint>

// DirectInput DIK_* key codes used by Hopmon
constexpr int DIK_ESCAPE      = 1;
constexpr int DIK_RETURN      = 28;
constexpr int DIK_LCONTROL    = 29;
constexpr int DIK_LSHIFT      = 42;
constexpr int DIK_Z           = 44;
constexpr int DIK_X           = 45;
constexpr int DIK_RSHIFT      = 54;
constexpr int DIK_NUMPADENTER = 156;
constexpr int DIK_RCONTROL    = 157;
constexpr int DIK_UP          = 200;
constexpr int DIK_LEFT        = 203;
constexpr int DIK_RIGHT       = 205;
constexpr int DIK_DOWN        = 208;

class JDInput {
public:
    JDInput();
    ~JDInput();

    bool Create();
    void Destroy();
    void UpdateInputState();

    // Inject immediate key down/up from SDL events so quick taps aren't lost
    void OnKeyEvent(SDL_Scancode scancode, bool down);
    void OnControllerEvent();
    void ClearKeys();

    bool GetKeyboardState(int dik) const;
    bool GetKeyboardPressed(int dik) const;
    bool GetKeyboardReleased(int dik) const;

    bool GetJoyButtonState(int joyIdx, int btn) const;
    bool GetJoyButtonPressed(int joyIdx, int btn) const;
    bool GetJoyDirState(int joyIdx, int dir) const;
    bool GetJoyDirPressed(int joyIdx, int dir) const;

private:
    uint8_t m_liveKeys[256];
    uint8_t m_currKeys[256];
    uint8_t m_prevKeys[256];

    bool m_currJoyDir[4];
    bool m_prevJoyDir[4];
    bool m_currJoyBtn[4];
    bool m_prevJoyBtn[4];

    SDL_GameController* m_controller = nullptr;
    void OpenFirstController();
};
