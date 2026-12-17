#include "game_screens.h"
#include "game_entities.h"
#include "game_map.h"
#include "save.h"
#include <algorithm>

bool CheckButtonPressed(const JDInput* dinput) {
    if (!dinput) return false;
    return dinput->GetKeyboardPressed(DIK_NUMPADENTER) ||
           dinput->GetKeyboardPressed(DIK_RETURN) ||
           dinput->GetKeyboardPressed(DIK_LSHIFT) ||
           dinput->GetKeyboardPressed(DIK_RSHIFT) ||
           dinput->GetKeyboardPressed(DIK_LCONTROL) ||
           dinput->GetKeyboardPressed(DIK_RCONTROL) ||
           dinput->GetKeyboardPressed(DIK_Z) ||
           dinput->GetKeyboardPressed(DIK_X) ||
           dinput->GetJoyButtonPressed(0, 0) ||
           dinput->GetJoyButtonPressed(0, 1);
}

// ============================================================================
// XProcessObject
// ============================================================================

XProcessObject::XProcessObject(XApplication* app) : m_app(app) {
    m_fadeLeft = std::make_unique<JSprite>(app->SurfaceList(), 195, 1);
    m_fadeRight = std::make_unique<JSprite>(app->SurfaceList(), 194, 1);
}

void XProcessObject::StartFadeIn(int type) {
    ResetFadeIn();
    m_processType = type;
    m_state = FADEIN;
    m_tick = 0;
}

void XProcessObject::StartFadeOut(int type) {
    ResetFadeOut();
    m_processType = type;
    m_state = FADEOUT;
    m_tick = 0;
}

void XProcessObject::StartProcess(int type) {
    m_processType = type;
    m_state = PROCESS;
    m_tick = 0;
}

void XProcessObject::ResetFadeIn() {
    int hw = m_app->GetScreenWidth() / 2;
    int h = m_app->GetScreenHeight();
    m_fadeLeft->SetDrawSize(hw, h);
    m_fadeLeft->SetPosition(0, 0);
    m_fadeRight->SetDrawSize(hw, h);
    m_fadeRight->SetPosition(hw, 0);
}

void XProcessObject::ResetFadeOut() {
    int hw = m_app->GetScreenWidth() / 2;
    int h = m_app->GetScreenHeight();
    m_fadeLeft->SetDrawSize(hw, h);
    m_fadeLeft->SetPosition(-hw, 0);
    m_fadeRight->SetDrawSize(hw, h);
    m_fadeRight->SetPosition(m_app->GetScreenWidth(), 0);
}

void XProcessObject::ProcessFadeIn() {
    ResetFadeIn();
    int t = std::clamp((int)m_tick - 20, 0, 100);
    float shift = ((float)t / 100.0f) * (float)(m_app->GetScreenWidth() / 2);
    m_fadeLeft->ShiftPosX(-shift);
    m_fadeRight->ShiftPosX(shift);
}

void XProcessObject::ProcessFadeOut() {
    ResetFadeOut();
    int t = std::min((int)m_tick, 100);
    float shift = ((float)t / 100.0f) * (float)(m_app->GetScreenWidth() / 2);
    m_fadeLeft->ShiftPosX(shift);
    m_fadeRight->ShiftPosX(-shift);
}

void XProcessObject::RenderFade() {
    if (m_state == FADEIN || m_state == FADEOUT) {
        m_fadeLeft->Draw();
        m_fadeRight->Draw();
    }
}

// ============================================================================
// XStatusDisplay
// ============================================================================

XStatusDisplay::XStatusDisplay(XGameObject* game) : m_game(game) {
    JSurfaceList* sl = game->App()->SurfaceList();
    m_textLevel = std::make_unique<JSprite>(sl, 185, 1);
    m_textCrystals = std::make_unique<JSprite>(sl, 188, 1);
    m_textFireReady = std::make_unique<JSprite>(sl, 189, 2);
    m_fireLED = std::make_unique<JSprite>(sl, 192, 2);
    m_numLevel = std::make_unique<JNumber>(sl, 186, 10);
    m_numCrystals = std::make_unique<JNumber>(sl, 186, 10);

    int x = 12;
    m_textLevel->SetPosition(x, 4);
    x += m_textLevel->GetWidth() + 8;
    m_numLevel->SetPosition(x, 5);
    m_numLevel->SetDisplayZero(1);
    m_numLevel->SetNumDigits(2);
    x += m_numLevel->GetDigitWidth() * 2 + 24;
    m_textCrystals->SetPosition(x, 4);
    x += m_textCrystals->GetWidth() + 8;
    m_numCrystals->SetPosition(x, 5);
    m_numCrystals->SetDisplayZero(1);
    m_numCrystals->SetNumDigits(2);
}

void XStatusDisplay::Draw() {
    m_textLevel->Draw();
    m_textCrystals->Draw();

    m_numLevel->SetNumber(m_game->App()->GetCurrentLevel() + 1);
    m_numLevel->Draw();

    m_numCrystals->SetNumber(m_game->CrystalList()->GetCrystalLeft());
    m_numCrystals->Draw();

    int x = m_game->App()->GetScreenWidth() - 286;
    int y = m_game->App()->GetScreenHeight() - 31;
    int bars = m_game->Pac()->GetFireEnergy() / 100;
    m_textFireReady->SetCurrentFrame(bars >= 10 ? 1 : 0);
    m_textFireReady->SetPosition(x, y);
    m_textFireReady->Draw();

    x += m_textFireReady->GetWidth() + 7;
    y += 3;
    for (int i = 0; i < 10; ++i) {
        m_fireLED->SetCurrentFrame(i < bars ? 1 : 0);
        m_fireLED->SetPosition(x, y);
        m_fireLED->Draw();
        x += m_fireLED->GetWidth() / 3 + 1;
    }
}

// ============================================================================
// XGameObject
// ============================================================================

XGameObject::XGameObject(XApplication* app) : XProcessObject(app) {
    JSurfaceList* sl = app->SurfaceList();
    sl->CreateSurface(188, 1);
    sl->CreateSurface(185, 1);
    sl->CreateSurface(189, 1);
    sl->CreateSurface(186, 1);
    sl->CreateSurface(192, 1);

    m_camera = std::make_unique<XCamera>(app);
    m_pac = std::make_unique<XPac>(this);
    m_enemyList = std::make_unique<XEnemyList>(this);
    m_mapObjList = std::make_unique<XMapObjectList>(this);
    m_pacFireList = std::make_unique<XPacFireList>(this);
    m_enemyFireList = std::make_unique<XEnemyFireList>(this);
    m_particleList = std::make_unique<XParticleList>(this);
    m_crystalList = std::make_unique<XCrystalList>(this);
    m_statusDisplay = std::make_unique<XStatusDisplay>(this);

    InitLevel();
}

XGameObject::~XGameObject() {
    JSurfaceList* sl = m_app->SurfaceList();
    sl->DestroySurface(188);
    sl->DestroySurface(185);
    sl->DestroySurface(189);
    sl->DestroySurface(186);
    sl->DestroySurface(192);
}

void XGameObject::InitLevel() {
    int world = m_app->GetCurrentWorld();
    m_app->MidiList()->Play(world == 0 ? 1 : (world == 1 ? 2 : 3));

    m_pac->Reset();
    m_enemyList->Empty();
    m_mapObjList->Empty();
    m_crystalList->Empty();
    m_pacFireList->Empty();
    m_enemyFireList->Empty();
    m_particleList->Empty();

    m_map = std::make_unique<XMap>(
        m_app, GetMapResId(m_app),
        m_pac.get(), m_enemyList.get(), m_mapObjList.get(), m_crystalList.get()
    );
    m_camera->ResetForGame(m_pac.get());
    StartFadeIn(0);
}

uint8_t XGameObject::GetVolumeOfPosition(const D3DVECTOR& pos) const {
    if (m_pac->GetState() == XPac::NON) return 0;
    float d = D3DFindDistance(pos, m_pac->GetWorldPos());
    if (d < 130.0f) return 100;
    if (d > 550.0f) return 0;
    return (uint8_t)(((550.0f - d) / 420.0f) * 30.0f) + 70;
}

void XGameObject::ProcessFrame(uint32_t elapsed) {
    if (m_state == NON) return;
    m_tick += elapsed;

    if (m_state == FADEIN) {
        ProcessFadeIn();
        if (m_tick >= 120) StartProcess(0);
    } else if (m_state == FADEOUT) {
        ProcessFadeOut();
        if (m_tick >= 120) {
            if (m_processType == 0) {
                m_app->SetState(XApplication::START_SELLEVEL);
                m_state = NON;
                return;
            } else {
                int lvl = m_app->GetCurrentLevel() + 1;
                m_app->SetCurrentLevel(lvl);
                if (lvl > m_app->GetMaxLevel()) {
                    m_app->SetCurrentLevel(0);
                    m_app->SetState(XApplication::START_ENDING);
                    m_state = NON;
                    return;
                } else {
                    if (lvl > m_app->GetMaxSelLevel()) {
                        m_app->SetMaxSelLevel(lvl);
                        m_app->SaveWinRegData();
                    }
                    if (!IsRegistered() && lvl > m_app->GetMaxFreeLevel()) {
                        m_app->SetState(XApplication::START_REGINFO);
                        m_state = NON;
                        return;
                    } else {
                        InitLevel();
                    }
                }
            }
        }
    } else if (m_state == PROCESS) {
        if (m_processType == 1 && m_tick > 300) {
            StartFadeOut(1);
        } else if (m_processType == 2 && m_tick > 300) {
            StartFadeOut(0);
        }
    }

    m_pac->ProcessRotate(elapsed);
    m_enemyList->ProcessRotate(elapsed);
    m_mapObjList->ProcessRotate(elapsed);
    m_crystalList->ProcessRotate(elapsed);

    for (uint32_t i = 0; i < elapsed; ++i) {
        m_enemyList->CheckCollisionWithPac();
        m_enemyFireList->CheckCollisionWithPac();
        m_crystalList->CheckCollisionWithPac();
        m_pacFireList->CheckCollisionWithEnemy();
        m_map->ProcessFrame();
        m_pac->ProcessFrame();
        m_camera->ProcessFrame(m_pac.get());
        m_crystalList->ProcessFrame();
        m_pacFireList->ProcessFrame();
        m_enemyFireList->ProcessFrame();
        m_particleList->ProcessFrame();
        m_enemyList->ProcessFrame();
        m_mapObjList->ProcessFrame();
    }

    JDInput* di = m_app->DInput();
    di->UpdateInputState();
    bool up    = di->GetKeyboardState(DIK_UP)    || di->GetJoyDirState(0, 0);
    bool right = di->GetKeyboardState(DIK_RIGHT) || di->GetJoyDirState(0, 1);
    bool down  = di->GetKeyboardState(DIK_DOWN)  || di->GetJoyDirState(0, 2);
    bool left  = di->GetKeyboardState(DIK_LEFT)  || di->GetJoyDirState(0, 3);
    bool fire  = di->GetKeyboardPressed(DIK_LSHIFT) || di->GetKeyboardPressed(DIK_RSHIFT) ||
                 di->GetKeyboardPressed(DIK_Z) || di->GetJoyButtonPressed(0, 0);
    bool camMod = di->GetKeyboardState(DIK_LCONTROL) || di->GetKeyboardState(DIK_RCONTROL) ||
                  di->GetKeyboardState(DIK_X) || di->GetJoyButtonState(0, 1);

    XPac::STATE ps = m_pac->GetState();
    if (ps == XPac::WAIT || ps == XPac::MOVE || ps == XPac::ON_ARROW) {
        if (di->GetKeyboardPressed(DIK_ESCAPE)) {
            m_pac->StartDying();
        }
        if (fire && m_pac->GetFireEnergy() >= 1000) {
            m_pacFireList->CreateFire();
            m_pac->ResetFireEnergy();
        }
        if (camMod) {
            if (up) m_camera->IncrVerticalAngle(elapsed);
            else if (down) m_camera->DecrVerticalAngle(elapsed);
        }
        if (m_camera->GetState() == XCamera::WAIT) {
            if (camMod) {
                if (right) m_camera->StartRotatingLeft();
                else if (left) m_camera->StartRotatingRight();
            } else {
                int inDir = -1;
                if (up) inDir = 0;
                else if (right) inDir = 1;
                else if (down) inDir = 2;
                else if (left) inDir = 3;
                if (inDir >= 0) {
                    int dir = (m_camera->GetViewDirection() + inDir) & 3;
                    if (ps == XPac::WAIT) m_pac->StartMoving(dir);
                    else if (ps == XPac::ON_ARROW) m_pac->SetFaceDirection(dir);
                }
            }
        }
    }
}

void XGameObject::Render() {
    if (m_state == NON) return;
    m_camera->DoSetTransform();
    m_map->Render();
    m_mapObjList->Render();
    m_crystalList->Render();
    m_enemyList->Render();
    m_pac->Render();
    m_particleList->Render(m_camera->GetViewMatrix());
    m_enemyFireList->Render(m_camera->GetViewMatrix());
    m_pacFireList->Render(m_camera->GetViewMatrix());

    g_renderer->Begin2D();
    m_statusDisplay->Draw();
    RenderFade();
    g_renderer->End2D();
}

// ============================================================================
// XTitleBackground
// ============================================================================

XTitleBackground::XTitleBackground(XApplication* app) {
    m_backUpper = std::make_unique<JObject3D_Rect>(app, 720.0f, 400.0f);
    m_backUpper->RotateBy(JAXIS_X, 3.1415927f);
    m_backUpper->ShiftWorldPos(JAXIS_Y, 120.0f);
    m_backUpper->UsePerspective(1);
    m_backUpper->SetFilterState(JObject3D::FILTER_POINT);

    m_backLower = std::make_unique<JObject3D_Rect>(app, 720.0f, 400.0f);
    m_backLower->ShiftWorldPos(JAXIS_Y, -120.0f);
    m_backLower->UsePerspective(1);
    m_backLower->SetFilterState(JObject3D::FILTER_LINEAR);
}

void XTitleBackground::ProcessFrame(uint32_t elapsed) {
    m_textureOffset += (float)elapsed * 0.02f;
}

void XTitleBackground::Render() {
    m_backUpper->SetTexture(193, 0.0f, m_textureOffset, 18.0f, m_textureOffset + 10.0f);
    m_backUpper->Render();
    m_backLower->SetTexture(193, 0.0f, -m_textureOffset, 18.0f, 10.0f - m_textureOffset);
    m_backLower->Render();
}

// ============================================================================
// XLogoObject
// ============================================================================

XLogoObject::XLogoObject(XApplication* app) : XProcessObject(app) {
    app->MidiList()->Stop();
    app->SurfaceList()->CreateSurface(316, 0);
    m_camera = std::make_unique<XCamera>(app);
    m_camera->ResetForTitle();
    m_logo = std::make_unique<JSprite>(app->SurfaceList(), 316, 1);
    m_backWhite = std::make_unique<JObject3D_Rect>(app, 600.0f, 600.0f);
    m_backWhite->RotateBy(JAXIS_X, -1.5707964f);
    m_backWhite->UsePerspective(0);
    m_backWhite->SetTexture(332, 0.0f, 0.0f, 1.0f, 1.0f);
    StartProcess(0);
}

XLogoObject::~XLogoObject() {
    m_app->SurfaceList()->DestroySurface(316);
}

void XLogoObject::ProcessFrame(uint32_t elapsed) {
    for (uint32_t i = 0; i < elapsed; ++i) {
        m_tick++;
        if (m_tick == 50) {
            m_app->SoundList()->Play(317, 100, 0);
        }
        if (m_tick >= 950) {
            m_app->SetState(XApplication::START_TITLE);
            m_state = NON;
            break;
        }
    }
    // Also allow skipping logo quickly with button/Escape? Keep original 950-tick or allow skip?
    // Let's keep exact original behavior, and also check input so Escape/Return doesn't skip accidentally unless desired:
    // Actually original XLogoObject just runs to 950 ticks (~9.5s, though let's check if key skips? No, original didn't check input).
}

void XLogoObject::Render() {
    m_camera->DoSetTransform();
    m_backWhite->Render();
    g_renderer->Begin2D();
    m_logo->SetCenterPos(m_app->GetScreenWidth() / 2, m_app->GetScreenHeight() / 2);
    m_logo->DrawScale(1.0f);
    g_renderer->End2D();
}

// ============================================================================
// XTitleObject
// ============================================================================

XTitleObject::XTitleObject(XApplication* app) : XProcessObject(app) {
    app->MidiList()->Play(0);
    JSurfaceList* sl = app->SurfaceList();
    sl->CreateSurface(208, 1);
    sl->CreateSurface(209, 1);
    sl->CreateSurface(219, 1);
    sl->CreateSurface(248, 1);
    sl->CreateSurface(247, 1);
    sl->CreateSurface(205, 1);
    sl->CreateSurface(201, 1);

    m_camera = std::make_unique<XCamera>(app);
    m_camera->ResetForTitle();
    m_pac = std::make_unique<JObject3DX>(app, 148);
    m_pac->RotateBy(JAXIS_X, -1.5707964f);
    m_pac->ScaleBy(170.0f);
    m_background = std::make_unique<XTitleBackground>(app);

    m_cursorLeft = std::make_unique<JSprite>(sl, 208, 2);
    m_cursorRight = std::make_unique<JSprite>(sl, 209, 2);
    m_menuItems[0] = std::make_unique<JSprite>(sl, 205, 2);
    m_menuItems[1] = std::make_unique<JSprite>(sl, 201, 2);
    m_textHopmon = std::make_unique<JSprite>(sl, 219, 1);
    m_textCopyright = std::make_unique<JSprite>(sl, 248, 1);
    m_textUnreg = std::make_unique<JSprite>(sl, 247, 1);

    m_cursorPos = -1;
    StartFadeIn(0);
}

XTitleObject::~XTitleObject() {
    JSurfaceList* sl = m_app->SurfaceList();
    sl->DestroySurface(208);
    sl->DestroySurface(209);
    sl->DestroySurface(219);
    sl->DestroySurface(248);
    sl->DestroySurface(247);
    sl->DestroySurface(205);
    sl->DestroySurface(201);
}

void XTitleObject::ProcessFrame(uint32_t elapsed) {
    m_tick += elapsed;
    if (m_state == FADEIN) {
        ProcessFadeIn();
        if (m_tick >= 120) {
            m_cursorPos = 0;
            StartProcess(0);
        }
    } else if (m_state == FADEOUT) {
        ProcessFadeOut();
        if (m_tick >= 120) {
            m_app->SetState(m_processType == 0 ? XApplication::START_SELLEVEL : XApplication::EXIT);
            m_state = NON;
            return;
        }
    }

    m_background->ProcessFrame(elapsed);
    m_pac->RotateBy(JAXIS_Y, (float)elapsed * 0.010472f);

    if (m_state == PROCESS) {
        int cf = ((m_tick % 50) < 25) ? 0 : 1;
        m_cursorLeft->SetCurrentFrame(cf);
        m_cursorRight->SetCurrentFrame(cf);

        JDInput* di = m_app->DInput();
        di->UpdateInputState();
        bool up   = di->GetKeyboardPressed(DIK_UP)   || di->GetJoyDirPressed(0, 0);
        bool down = di->GetKeyboardPressed(DIK_DOWN) || di->GetJoyDirPressed(0, 2);
        bool btn  = CheckButtonPressed(di);
        if (di->GetKeyboardPressed(DIK_ESCAPE)) {
            m_cursorPos = 1;
            btn = true;
        }
        if (up) {
            m_app->SoundList()->Play(236, 100, 0);
            m_cursorPos--;
            if (m_cursorPos < 0) m_cursorPos = 1;
        } else if (down) {
            m_app->SoundList()->Play(236, 100, 0);
            m_cursorPos++;
            if (m_cursorPos >= 2) m_cursorPos = 0;
        }
        if (btn) {
            m_app->SoundList()->Play(237, 100, 0);
            StartFadeOut(m_cursorPos == 0 ? 0 : 1);
        }
    }
}

void XTitleObject::Render() {
    m_camera->DoSetTransform();
    m_background->Render();
    m_pac->Render();

    g_renderer->Begin2D();
    int cx = m_app->GetScreenWidth() / 2;
    int topY = m_app->GetScreenHeight() / 2 - 240;

    m_textHopmon->SetCenterPos(cx, topY + 80);
    m_textHopmon->Draw();
    m_textCopyright->SetCenterPos(cx, topY + 150);
    m_textCopyright->Draw();

    int menuY = topY + 390;
    for (int i = 0; i < 2; ++i) {
        m_menuItems[i]->SetCenterPos(cx, menuY);
        m_menuItems[i]->SetCurrentFrame(m_cursorPos == i ? 1 : 0);
        m_menuItems[i]->Draw();
        menuY += m_menuItems[i]->GetHeight() + 8;
    }

    if (!IsRegistered()) {
        m_textUnreg->SetPosition(cx - 312, topY + 462);
        m_textUnreg->Draw();
    }

    if (m_state == PROCESS && m_cursorPos >= 0) {
        int lx = m_menuItems[m_cursorPos]->GetPosIntX() - m_cursorLeft->GetWidth() / 2 - 4;
        int rx = m_menuItems[m_cursorPos]->GetPosIntX() + m_menuItems[m_cursorPos]->GetWidth() + 4;
        int cy = m_menuItems[m_cursorPos]->GetPosIntY() + 2;
        m_cursorLeft->SetPosition(lx, cy);
        m_cursorLeft->Draw();
        m_cursorRight->SetPosition(rx, cy);
        m_cursorRight->Draw();
    }
    RenderFade();
    g_renderer->End2D();
}

// ============================================================================
// XSelectLevelObject
// ============================================================================

XSelectLevelObject::XSelectLevelObject(XApplication* app) : XProcessObject(app) {
    app->MidiList()->Play(0);
    JSurfaceList* sl = app->SurfaceList();
    sl->CreateSurface(208, 1);
    sl->CreateSurface(209, 1);
    sl->CreateSurface(206, 1);
    sl->CreateSurface(207, 1);
    sl->CreateSurface(247, 1);
    sl->CreateSurface(185, 1);
    sl->CreateSurface(320, 1);
    sl->CreateSurface(186, 1);
    sl->CreateSurface(205, 1);
    sl->CreateSurface(204, 1);
    sl->CreateSurface(200, 1);

    m_camera = std::make_unique<XCamera>(app);
    m_camera->ResetForTitle();
    m_background = std::make_unique<XTitleBackground>(app);
    m_cursorLeft = std::make_unique<JSprite>(sl, 208, 2);
    m_cursorRight = std::make_unique<JSprite>(sl, 209, 2);
    m_cursor2Left = std::make_unique<JSprite>(sl, 206, 2);
    m_cursor2Right = std::make_unique<JSprite>(sl, 207, 2);
    m_menuItems[0] = std::make_unique<JSprite>(sl, 205, 2);
    m_menuItems[1] = std::make_unique<JSprite>(sl, 204, 2);
    m_menuItems[2] = std::make_unique<JSprite>(sl, 200, 2);
    m_textUnreg = std::make_unique<JSprite>(sl, 247, 1);
    m_textLevel = std::make_unique<JSprite>(sl, 185, 1);
    m_levelLED = std::make_unique<JSprite>(sl, 320, 3);
    m_numLevel = std::make_unique<JNumber>(sl, 186, 10);
    m_numLevel->SetDisplayZero(1);
    m_numLevel->SetNumDigits(2);

    CreatePreviewMap();
    StartFadeIn(0);
}

XSelectLevelObject::~XSelectLevelObject() {
    JSurfaceList* sl = m_app->SurfaceList();
    sl->DestroySurface(208);
    sl->DestroySurface(209);
    sl->DestroySurface(206);
    sl->DestroySurface(207);
    sl->DestroySurface(247);
    sl->DestroySurface(185);
    sl->DestroySurface(320);
    sl->DestroySurface(186);
    sl->DestroySurface(205);
    sl->DestroySurface(204);
    sl->DestroySurface(200);
}

void XSelectLevelObject::CreatePreviewMap() {
    m_map = std::make_unique<XPreviewMap>(m_app, GetMapResId(m_app));
}

void XSelectLevelObject::ProcessFrame(uint32_t elapsed) {
    m_tick += elapsed;
    if (m_state == FADEIN) {
        ProcessFadeIn();
        if (m_tick >= 120) {
            m_cursorPos = 0;
            StartProcess(0);
        }
    } else if (m_state == FADEOUT) {
        ProcessFadeOut();
        if (m_tick >= 120) {
            if (m_processType == 0) {
                if (!IsRegistered() && m_app->GetCurrentLevel() > m_app->GetMaxFreeLevel()) {
                    m_app->SetState(XApplication::START_REGINFO);
                } else {
                    m_app->SetState(XApplication::START_GAME);
                }
            } else {
                m_app->SetCurrentLevel(0);
                m_app->SetState(XApplication::START_TITLE);
            }
            m_state = NON;
            return;
        }
    }

    m_background->ProcessFrame(elapsed);
    if (m_map) m_map->ProcessFrame(elapsed);

    if (m_state == PROCESS) {
        int cf = ((m_tick % 50) < 25) ? 0 : 1;
        m_cursorLeft->SetCurrentFrame(cf);
        m_cursorRight->SetCurrentFrame(cf);
        m_cursor2Left->SetCurrentFrame(cf);
        m_cursor2Right->SetCurrentFrame(cf);

        JDInput* di = m_app->DInput();
        di->UpdateInputState();
        bool up    = di->GetKeyboardPressed(DIK_UP)    || di->GetJoyDirPressed(0, 0);
        bool right = di->GetKeyboardPressed(DIK_RIGHT) || di->GetJoyDirPressed(0, 1);
        bool down  = di->GetKeyboardPressed(DIK_DOWN)  || di->GetJoyDirPressed(0, 2);
        bool left  = di->GetKeyboardPressed(DIK_LEFT)  || di->GetJoyDirPressed(0, 3);
        bool btn   = CheckButtonPressed(di);

        if (m_inSelectLevel) {
            if (di->GetKeyboardPressed(DIK_ESCAPE)) btn = true;
            if (left) {
                m_app->SoundList()->Play(236, 100, 0);
                int lvl = m_app->GetCurrentLevel() - 1;
                if (lvl < 0) lvl = m_app->GetMaxSelLevel();
                m_app->SetCurrentLevel(lvl);
                CreatePreviewMap();
            } else if (right) {
                m_app->SoundList()->Play(236, 100, 0);
                int lvl = m_app->GetCurrentLevel() + 1;
                if (lvl > m_app->GetMaxSelLevel()) lvl = 0;
                m_app->SetCurrentLevel(lvl);
                CreatePreviewMap();
            }
            if (btn) {
                m_app->SoundList()->Play(237, 100, 0);
                m_inSelectLevel = 0;
            }
        } else {
            if (di->GetKeyboardPressed(DIK_ESCAPE)) {
                m_cursorPos = 2;
                btn = true;
            }
            if (up) {
                m_app->SoundList()->Play(236, 100, 0);
                m_cursorPos--;
                if (m_cursorPos < 0) m_cursorPos = 2;
            } else if (down) {
                m_app->SoundList()->Play(236, 100, 0);
                m_cursorPos++;
                if (m_cursorPos >= 3) m_cursorPos = 0;
            }
            if (btn) {
                m_app->SoundList()->Play(237, 100, 0);
                if (m_cursorPos == 0) StartFadeOut(0);
                else if (m_cursorPos == 1) m_inSelectLevel = 1;
                else StartFadeOut(1);
            }
        }
    }
}

void XSelectLevelObject::Render() {
    m_camera->DoSetTransform();
    m_background->Render();
    if (m_map) m_map->Render();

    g_renderer->Begin2D();
    int cx = m_app->GetScreenWidth() / 2;
    int topY = m_app->GetScreenHeight() / 2 - 240;

    int x = cx - 76;
    int y = topY + 40;
    m_textLevel->SetPosition(x, y);
    m_textLevel->Draw();
    x += m_textLevel->GetWidth() + 8;

    m_numLevel->SetNumber(m_app->GetCurrentLevel() + 1);
    m_numLevel->SetPosition(x, y + 2);
    m_numLevel->Draw();

    int ledStep = m_levelLED->GetWidth() / 4;
    x = cx - (ledStep * m_app->GetMaxLevel()) / 2;
    y += m_numLevel->GetHeight() + 20;
    for (int i = 0; i <= m_app->GetMaxLevel(); ++i) {
        int frame = (i == m_app->GetCurrentLevel()) ? 2 : (i <= m_app->GetMaxSelLevel() ? 1 : 0);
        m_levelLED->SetCurrentFrame(frame);
        m_levelLED->SetPosition(x, y);
        m_levelLED->Draw();
        x += ledStep;
    }

    int menuY = topY + 350;
    for (int i = 0; i < 3; ++i) {
        m_menuItems[i]->SetCenterPos(cx, menuY);
        m_menuItems[i]->SetCurrentFrame(m_cursorPos == i ? 1 : 0);
        m_menuItems[i]->Draw();
        menuY += m_menuItems[i]->GetHeight() + 8;
    }

    if (!IsRegistered()) {
        m_textUnreg->SetPosition(cx - 312, topY + 462);
        m_textUnreg->Draw();
    }

    if (m_state == PROCESS) {
        if (m_inSelectLevel) {
            int lx = m_textLevel->GetPosIntX() - m_cursor2Right->GetWidth() / 2 - 6;
            int rx = m_numLevel->GetPosX() + m_numLevel->GetWidth() + 6;
            int cy = m_textLevel->GetPosIntY() + 2;
            m_cursor2Right->SetPosition(lx, cy);
            m_cursor2Right->Draw();
            m_cursor2Left->SetPosition(rx, cy);
            m_cursor2Left->Draw();
        } else if (m_cursorPos >= 0) {
            int lx = m_menuItems[m_cursorPos]->GetPosIntX() - m_cursorLeft->GetWidth() / 2 - 4;
            int rx = m_menuItems[m_cursorPos]->GetPosIntX() + m_menuItems[m_cursorPos]->GetWidth() + 4;
            int cy = m_menuItems[m_cursorPos]->GetPosIntY() + 2;
            m_cursorLeft->SetPosition(lx, cy);
            m_cursorLeft->Draw();
            m_cursorRight->SetPosition(rx, cy);
            m_cursorRight->Draw();
        }
    }
    RenderFade();
    g_renderer->End2D();
}

// ============================================================================
// XRegisterInfoObject
// ============================================================================

XRegisterInfoObject::XRegisterInfoObject(XApplication* app) : XProcessObject(app) {
    app->MidiList()->Play(3);
    JSurfaceList* sl = app->SurfaceList();
    sl->CreateSurface(208, 1);
    sl->CreateSurface(209, 1);
    sl->CreateSurface(200, 1);
    sl->CreateSurface(322, 0);
    sl->CreateSurface(323, 0);
    sl->CreateSurface(321, 0);

    m_camera = std::make_unique<XCamera>(app);
    m_camera->ResetForTitle();
    m_background = std::make_unique<XTitleBackground>(app);
    m_cursorLeft = std::make_unique<JSprite>(sl, 208, 2);
    m_cursorRight = std::make_unique<JSprite>(sl, 209, 2);
    m_menuBack = std::make_unique<JSprite>(sl, 200, 2);
    m_screenShot1 = std::make_unique<JSprite>(sl, 322, 1);
    m_screenShot2 = std::make_unique<JSprite>(sl, 323, 1);
    m_regInfo = std::make_unique<JSprite>(sl, 321, 1);
    StartFadeIn(0);
}

XRegisterInfoObject::~XRegisterInfoObject() {
    JSurfaceList* sl = m_app->SurfaceList();
    sl->DestroySurface(208);
    sl->DestroySurface(209);
    sl->DestroySurface(200);
    sl->DestroySurface(322);
    sl->DestroySurface(323);
    sl->DestroySurface(321);
}

void XRegisterInfoObject::ProcessFrame(uint32_t elapsed) {
    m_tick += elapsed;
    if (m_state == FADEIN) {
        ProcessFadeIn();
        if (m_tick >= 120) StartProcess(0);
    } else if (m_state == FADEOUT) {
        ProcessFadeOut();
        if (m_tick >= 120) {
            m_app->SetState(XApplication::START_SELLEVEL);
            m_state = NON;
            return;
        }
    }
    m_background->ProcessFrame(elapsed);
    if (m_state == PROCESS) {
        int cf = ((m_tick % 50) < 25) ? 0 : 1;
        m_cursorLeft->SetCurrentFrame(cf);
        m_cursorRight->SetCurrentFrame(cf);
        JDInput* di = m_app->DInput();
        di->UpdateInputState();
        if (CheckButtonPressed(di) || di->GetKeyboardPressed(DIK_ESCAPE)) {
            m_app->SoundList()->Play(237, 100, 0);
            StartFadeOut(0);
        }
    }
}

void XRegisterInfoObject::Render() {
    m_camera->DoSetTransform();
    m_background->Render();

    g_renderer->Begin2D();
    int cx = m_app->GetScreenWidth() / 2;
    int topY = m_app->GetScreenHeight() / 2 - 240;

    m_screenShot1->SetCenterPos(cx - 159, topY + 148);
    m_screenShot1->Draw();
    m_screenShot2->SetCenterPos(cx + 159, topY + 148);
    m_screenShot2->Draw();
    m_regInfo->SetCenterPos(cx, topY + 352);
    m_regInfo->Draw();
    m_menuBack->SetCenterPos(cx, topY + 448);
    m_menuBack->SetCurrentFrame(1);
    m_menuBack->Draw();

    if (m_state == PROCESS) {
        int lx = m_menuBack->GetPosIntX() - m_cursorLeft->GetWidth() / 2 - 4;
        int rx = m_menuBack->GetPosIntX() + m_menuBack->GetWidth() + 4;
        int cy = m_menuBack->GetPosIntY() + 2;
        m_cursorLeft->SetPosition(lx, cy);
        m_cursorLeft->Draw();
        m_cursorRight->SetPosition(rx, cy);
        m_cursorRight->Draw();
    }
    RenderFade();
    g_renderer->End2D();
}

// ============================================================================
// XEndingObject
// ============================================================================

XEndingObject::XEndingObject(XApplication* app) : XProcessObject(app) {
    app->MidiList()->Play(0);
    JSurfaceList* sl = app->SurfaceList();
    sl->CreateSurface(324, 1);
    sl->CreateSurface(325, 1);
    sl->CreateSurface(248, 1);

    m_camera = std::make_unique<XCamera>(app);
    m_camera->ResetForTitle();
    m_background = std::make_unique<XTitleBackground>(app);
    m_textCongra = std::make_unique<JSprite>(sl, 324, 1);
    m_textStaff = std::make_unique<JSprite>(sl, 325, 1);
    m_textCopyright = std::make_unique<JSprite>(sl, 248, 1);

    const uint16_t resIds[10] = {148, 157, 164, 175, 212, 173, 172, 166, 179, 177};
    const float mults[10] = {1.0f, 1.0f, 1.5f, 1.78f, 1.1f, 1.6f, 1.4f, 1.4f, 0.65f, 0.7f};
    for (int i = 0; i < 10; ++i) {
        m_chara[i] = std::make_unique<JObject3DX>(app, resIds[i]);
        m_chara[i]->RotateBy(JAXIS_X, -1.5707964f);
        m_charaMaxScale[i] = 180.0f * mults[i];
    }
    StartFadeIn(0);
}

XEndingObject::~XEndingObject() {
    JSurfaceList* sl = m_app->SurfaceList();
    sl->DestroySurface(324);
    sl->DestroySurface(325);
    sl->DestroySurface(248);
}

void XEndingObject::ProcessFrame(uint32_t elapsed) {
    m_tick += elapsed;
    if (m_state == FADEIN) {
        ProcessFadeIn();
        if (m_tick >= 120) StartProcess(0);
    } else if (m_state == FADEOUT) {
        ProcessFadeOut();
        if (m_tick >= 120) {
            m_app->SetState(XApplication::START_LOGO);
            m_state = NON;
            return;
        }
    }
    m_background->ProcessFrame(elapsed);

    if (m_state == PROCESS) {
        uint32_t cycle = m_tick % 8000;
        m_charaIndex = (int)(cycle / 800);
        uint32_t sub = cycle % 800;
        float scale = 1.0f;
        if (sub < 100) scale = ((float)sub / 100.0f) * m_charaMaxScale[m_charaIndex];
        else if (sub < 700) scale = m_charaMaxScale[m_charaIndex];
        else scale = ((float)(800 - sub) / 100.0f) * m_charaMaxScale[m_charaIndex];
        if (scale < 1.0f) scale = 1.0f;

        m_chara[m_charaIndex]->ScaleTo(scale);
        m_chara[m_charaIndex]->RotateBy(JAXIS_Y, (float)elapsed * 0.0139626f);

        JDInput* di = m_app->DInput();
        di->UpdateInputState();
        if (CheckButtonPressed(di) || di->GetKeyboardPressed(DIK_ESCAPE)) {
            m_app->SoundList()->Play(237, 100, 0);
            StartFadeOut(0);
        }
    }
}

void XEndingObject::Render() {
    m_camera->DoSetTransform();
    m_background->Render();
    if (m_charaIndex >= 0 && m_charaIndex < 10) m_chara[m_charaIndex]->Render();

    g_renderer->Begin2D();
    int cx = m_app->GetScreenWidth() / 2;
    int cy = m_app->GetScreenHeight() / 2;
    m_textCongra->SetCenterPos(cx, cy - 160);
    m_textCongra->Draw();
    m_textStaff->SetCenterPos(cx, cy + 60);
    m_textStaff->Draw();
    m_textCopyright->SetCenterPos(cx, cy + 190);
    m_textCopyright->Draw();
    RenderFade();
    g_renderer->End2D();
}

// ============================================================================
// XApplication
// ============================================================================

XApplication::XApplication() {
    m_surfaceList = std::make_unique<JSurfaceList>();
    LoadWinRegData();
}

XApplication::~XApplication() {
    m_processObj.reset();
    if (m_midiList) m_midiList->Stop();
    if (m_soundList) m_soundList->StopAll();
    SaveWinRegData();
}

void XApplication::LoadWinRegData() {
    m_maxSelLevel = LoadSavedMaxLevel();
    if (m_maxSelLevel < 0 || m_maxSelLevel > m_maxLevel) m_maxSelLevel = 0;
}

void XApplication::SaveWinRegData() {
    SaveMaxLevel(m_maxSelLevel);
}

void XApplication::OneTimeSceneInit() {
    auto& tm = g_renderer->Textures();
    tm.LoadTexture(156, false);
    tm.LoadTexture(251, false);
    tm.LoadTexture(252, false);
    tm.LoadTexture(160, false);
    tm.LoadTexture(161, false);
    tm.LoadTexture(169, false);
    tm.LoadTexture(170, false);
    tm.LoadTexture(182, false);
    tm.LoadTexture(183, false);
    tm.LoadTexture(220, true); // D3DTEXTR_TRANSPARENTBLACK
    tm.LoadTexture(162, false);
    tm.LoadTexture(163, false);
    tm.LoadTexture(193, false);
    tm.LoadTexture(332, false);
}

void XApplication::InitDeviceObjects() {
    D3DMATRIX proj;
    D3DUtil_SetProjectionMatrix(proj, 0.7330383f, 0.75f, 10.0f, 2000.0f);
    g_renderer->SetProjectionMatrix(proj);
}

bool XApplication::Create() {
    OneTimeSceneInit();
    InitDeviceObjects();

    m_dinput = std::make_unique<JDInput>();
    if (!m_dinput->Create()) return false;

    m_midiList = std::make_unique<JMidiList>();
    m_midiList->Append("Music01.mid");
    m_midiList->Append("Music02.mid");
    m_midiList->Append("Music03.mid");
    m_midiList->Append("Music04.mid");

    m_soundList = std::make_unique<JSoundList>();
    m_soundList->Create();
    const struct { uint16_t id; int cnt; } sounds[] = {
        {243, 4}, {244, 4}, {245, 4}, {318, 4}, {319, 2},
        {235, 1}, {234, 1}, {255, 1}, {238, 1}, {239, 1},
        {240, 1}, {241, 1}, {232, 1}, {233, 1}, {254, 1},
        {236, 1}, {237, 1}, {317, 1}
    };
    for (const auto& s : sounds) m_soundList->CreateSound(s.id, s.cnt);

    m_surfaceList->CreateSurface(195, 0);
    m_surfaceList->CreateSurface(194, 0);
    m_surfaceList->CreateSurface(191, 1);
    m_surfaceList->CreateSurface(187, 1);

    m_state = START_LOGO;
    return true;
}

void XApplication::TogglePause() {
    m_paused = !m_paused;
    if (m_paused) {
        if (m_midiList) m_midiList->Pause();
    } else {
        if (m_midiList) m_midiList->Resume();
    }
}

void XApplication::FrameMove(uint32_t frameCount) {
    if (m_paused) return;
    if (frameCount > 20) frameCount = 20;

    if (m_state == IN_PROCESS && m_processObj) {
        m_processObj->ProcessFrame(frameCount);
    } else if (m_state == START_LOGO) {
        m_processObj.reset();
        m_processObj = std::make_unique<XLogoObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == START_TITLE) {
        m_processObj.reset();
        m_processObj = std::make_unique<XTitleObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == START_SELLEVEL) {
        m_processObj.reset();
        m_processObj = std::make_unique<XSelectLevelObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == START_GAME) {
        m_processObj.reset();
        m_processObj = std::make_unique<XGameObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == START_REGINFO) {
        m_processObj.reset();
        m_processObj = std::make_unique<XRegisterInfoObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == START_ENDING) {
        m_processObj.reset();
        m_processObj = std::make_unique<XEndingObject>(this);
        m_state = IN_PROCESS;
    } else if (m_state == EXIT) {
        m_processObj.reset();
        m_quitRequested = true;
        m_state = NON;
    }
}

void XApplication::Render() {
    g_renderer->BeginFrame();
    if (m_state == IN_PROCESS && m_processObj) {
        m_processObj->Render();
    }
    g_renderer->EndFrame();
}
