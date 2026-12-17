#include "input.h"
#include <cstring>

static int ScancodeToDIK(SDL_Scancode sc) {
    switch (sc) {
        case SDL_SCANCODE_ESCAPE:      return DIK_ESCAPE;
        case SDL_SCANCODE_RETURN:      return DIK_RETURN;
        case SDL_SCANCODE_KP_ENTER:    return DIK_NUMPADENTER;
        case SDL_SCANCODE_LCTRL:       return DIK_LCONTROL;
        case SDL_SCANCODE_RCTRL:       return DIK_RCONTROL;
        case SDL_SCANCODE_LSHIFT:      return DIK_LSHIFT;
        case SDL_SCANCODE_RSHIFT:      return DIK_RSHIFT;
        case SDL_SCANCODE_Z:           return DIK_Z;
        case SDL_SCANCODE_X:           return DIK_X;
        case SDL_SCANCODE_UP:          return DIK_UP;
        case SDL_SCANCODE_LEFT:        return DIK_LEFT;
        case SDL_SCANCODE_RIGHT:       return DIK_RIGHT;
        case SDL_SCANCODE_DOWN:        return DIK_DOWN;
        default: return -1;
    }
}

JDInput::JDInput() {
    std::memset(m_liveKeys, 0, sizeof(m_liveKeys));
    std::memset(m_currKeys, 0, sizeof(m_currKeys));
    std::memset(m_prevKeys, 0, sizeof(m_prevKeys));
    std::memset(m_currJoyDir, 0, sizeof(m_currJoyDir));
    std::memset(m_prevJoyDir, 0, sizeof(m_prevJoyDir));
    std::memset(m_currJoyBtn, 0, sizeof(m_currJoyBtn));
    std::memset(m_prevJoyBtn, 0, sizeof(m_prevJoyBtn));
}

JDInput::~JDInput() {
    Destroy();
}

bool JDInput::Create() {
    OpenFirstController();
    return true;
}

void JDInput::Destroy() {
    if (m_controller) {
        SDL_GameControllerClose(m_controller);
        m_controller = nullptr;
    }
}

void JDInput::OpenFirstController() {
    if (m_controller) return;
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; ++i) {
        if (SDL_IsGameController(i)) {
            m_controller = SDL_GameControllerOpen(i);
            if (m_controller) break;
        }
    }
}

void JDInput::OnControllerEvent() {
    if (m_controller && !SDL_GameControllerGetAttached(m_controller)) {
        SDL_GameControllerClose(m_controller);
        m_controller = nullptr;
    }
    if (!m_controller) OpenFirstController();
}

void JDInput::OnKeyEvent(SDL_Scancode scancode, bool down) {
    int dik = ScancodeToDIK(scancode);
    if (dik >= 0 && dik < 256) {
        m_liveKeys[dik] = down ? 0x80 : 0x00;
    }
}

void JDInput::ClearKeys() {
    std::memset(m_liveKeys, 0, sizeof(m_liveKeys));
    std::memset(m_currKeys, 0, sizeof(m_currKeys));
    std::memset(m_prevKeys, 0, sizeof(m_prevKeys));
}

void JDInput::UpdateInputState() {
    std::memcpy(m_prevKeys, m_currKeys, sizeof(m_currKeys));
    std::memcpy(m_currKeys, m_liveKeys, sizeof(m_currKeys));

    // Also poll SDL keyboard state to stay in sync if focus changed
    int numKeys = 0;
    const uint8_t* sdlKeys = SDL_GetKeyboardState(&numKeys);
    auto syncKey = [&](SDL_Scancode sc, int dik) {
        if (sc < numKeys && sdlKeys[sc]) m_currKeys[dik] = 0x80;
    };
    syncKey(SDL_SCANCODE_ESCAPE, DIK_ESCAPE);
    syncKey(SDL_SCANCODE_RETURN, DIK_RETURN);
    syncKey(SDL_SCANCODE_KP_ENTER, DIK_NUMPADENTER);
    syncKey(SDL_SCANCODE_LCTRL, DIK_LCONTROL);
    syncKey(SDL_SCANCODE_RCTRL, DIK_RCONTROL);
    syncKey(SDL_SCANCODE_LSHIFT, DIK_LSHIFT);
    syncKey(SDL_SCANCODE_RSHIFT, DIK_RSHIFT);
    syncKey(SDL_SCANCODE_Z, DIK_Z);
    syncKey(SDL_SCANCODE_X, DIK_X);
    syncKey(SDL_SCANCODE_UP, DIK_UP);
    syncKey(SDL_SCANCODE_LEFT, DIK_LEFT);
    syncKey(SDL_SCANCODE_RIGHT, DIK_RIGHT);
    syncKey(SDL_SCANCODE_DOWN, DIK_DOWN);

    std::memcpy(m_prevJoyDir, m_currJoyDir, sizeof(m_currJoyDir));
    std::memcpy(m_prevJoyBtn, m_currJoyBtn, sizeof(m_currJoyBtn));
    std::memset(m_currJoyDir, 0, sizeof(m_currJoyDir));
    std::memset(m_currJoyBtn, 0, sizeof(m_currJoyBtn));

    if (m_controller && SDL_GameControllerGetAttached(m_controller)) {
        int lx = SDL_GameControllerGetAxis(m_controller, SDL_CONTROLLER_AXIS_LEFTX);
        int ly = SDL_GameControllerGetAxis(m_controller, SDL_CONTROLLER_AXIS_LEFTY);
        const int dead = 12000;
        m_currJoyDir[0] = (ly < -dead) || SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_DPAD_UP);
        m_currJoyDir[1] = (lx >  dead) || SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        m_currJoyDir[2] = (ly >  dead) || SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        m_currJoyDir[3] = (lx < -dead) || SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT);

        m_currJoyBtn[0] = SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_A) != 0;
        m_currJoyBtn[1] = SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_B) != 0 ||
                          SDL_GameControllerGetButton(m_controller, SDL_CONTROLLER_BUTTON_X) != 0;
    }
}

bool JDInput::GetKeyboardState(int dik) const {
    if (dik < 0 || dik >= 256) return false;
    return (m_currKeys[dik] & 0x80) != 0;
}

bool JDInput::GetKeyboardPressed(int dik) const {
    if (dik < 0 || dik >= 256) return false;
    return (m_prevKeys[dik] & 0x80) == 0 && (m_currKeys[dik] & 0x80) != 0;
}

bool JDInput::GetKeyboardReleased(int dik) const {
    if (dik < 0 || dik >= 256) return false;
    return (m_prevKeys[dik] & 0x80) != 0 && (m_currKeys[dik] & 0x80) == 0;
}

bool JDInput::GetJoyButtonState(int joyIdx, int btn) const {
    if (joyIdx != 0 || btn < 0 || btn >= 4) return false;
    return m_currJoyBtn[btn];
}

bool JDInput::GetJoyButtonPressed(int joyIdx, int btn) const {
    if (joyIdx != 0 || btn < 0 || btn >= 4) return false;
    return !m_prevJoyBtn[btn] && m_currJoyBtn[btn];
}

bool JDInput::GetJoyDirState(int joyIdx, int dir) const {
    if (joyIdx != 0 || dir < 0 || dir >= 4) return false;
    return m_currJoyDir[dir];
}

bool JDInput::GetJoyDirPressed(int joyIdx, int dir) const {
    if (joyIdx != 0 || dir < 0 || dir >= 4) return false;
    return !m_prevJoyDir[dir] && m_currJoyDir[dir];
}
