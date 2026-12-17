#pragma once

#include "audio.h"
#include "input.h"
#include "math3d.h"
#include "renderer.h"
#include <cstdint>
#include <memory>

class XCamera;
class XMap;
class XPreviewMap;
class XPac;
class XEnemyList;
class XMapObjectList;
class XPacFireList;
class XEnemyFireList;
class XParticleList;
class XCrystalList;
class XGameObject;
class XApplication;

bool CheckButtonPressed(const JDInput* dinput);
inline int IsRegistered() { return 1; }

class XProcessObject {
public:
    enum STATE {
        NON = 0,
        FADEIN = 1,
        FADEOUT = 2,
        PROCESS = 3
    };

    XProcessObject(XApplication* app);
    virtual ~XProcessObject() = default;

    virtual void ProcessFrame(uint32_t elapsed) = 0;
    virtual void Render() = 0;

    void StartFadeIn(int type);
    void StartFadeOut(int type);
    void StartProcess(int type);

protected:
    XApplication* m_app = nullptr;
    STATE m_state = NON;
    uint32_t m_tick = 0;
    std::unique_ptr<JSprite> m_fadeLeft;
    std::unique_ptr<JSprite> m_fadeRight;
    int m_processType = 0;

    void ProcessFadeIn();
    void ProcessFadeOut();
    void ResetFadeIn();
    void ResetFadeOut();
    void RenderFade();
};

class XStatusDisplay {
public:
    XStatusDisplay(XGameObject* game);
    void Draw();

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<JSprite> m_textLevel;
    std::unique_ptr<JSprite> m_textCrystals;
    std::unique_ptr<JSprite> m_textFireReady;
    std::unique_ptr<JSprite> m_fireLED;
    std::unique_ptr<JNumber> m_numLevel;
    std::unique_ptr<JNumber> m_numCrystals;
};

class XGameObject : public XProcessObject {
public:
    XGameObject(XApplication* app);
    ~XGameObject() override;

    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;
    void InitLevel();
    uint8_t GetVolumeOfPosition(const D3DVECTOR& pos) const;

    XApplication* App() const { return m_app; }
    XCamera* Camera() const { return m_camera.get(); }
    XMap* Map() const { return m_map.get(); }
    XPac* Pac() const { return m_pac.get(); }
    XEnemyList* EnemyList() const { return m_enemyList.get(); }
    XMapObjectList* MapObjList() const { return m_mapObjList.get(); }
    XPacFireList* PacFireList() const { return m_pacFireList.get(); }
    XEnemyFireList* EnemyFireList() const { return m_enemyFireList.get(); }
    XParticleList* ParticleList() const { return m_particleList.get(); }
    XCrystalList* CrystalList() const { return m_crystalList.get(); }

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<XMap> m_map;
    std::unique_ptr<XPac> m_pac;
    std::unique_ptr<XEnemyList> m_enemyList;
    std::unique_ptr<XMapObjectList> m_mapObjList;
    std::unique_ptr<XPacFireList> m_pacFireList;
    std::unique_ptr<XEnemyFireList> m_enemyFireList;
    std::unique_ptr<XParticleList> m_particleList;
    std::unique_ptr<XCrystalList> m_crystalList;
    std::unique_ptr<XStatusDisplay> m_statusDisplay;
};

class XTitleBackground {
public:
    XTitleBackground(XApplication* app);
    void ProcessFrame(uint32_t elapsed);
    void Render();

private:
    std::unique_ptr<JObject3D_Rect> m_backUpper;
    std::unique_ptr<JObject3D_Rect> m_backLower;
    float m_textureOffset = 0.0f;
};

class XLogoObject : public XProcessObject {
public:
    XLogoObject(XApplication* app);
    ~XLogoObject() override;
    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<JSprite> m_logo;
    std::unique_ptr<JObject3D_Rect> m_backWhite;
};

class XTitleObject : public XProcessObject {
public:
    XTitleObject(XApplication* app);
    ~XTitleObject() override;
    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<JObject3DX> m_pac;
    std::unique_ptr<XTitleBackground> m_background;
    std::unique_ptr<JSprite> m_cursorLeft;
    std::unique_ptr<JSprite> m_cursorRight;
    std::unique_ptr<JSprite> m_menuItems[2];
    std::unique_ptr<JSprite> m_textHopmon;
    std::unique_ptr<JSprite> m_textCopyright;
    std::unique_ptr<JSprite> m_textUnreg;
    int m_cursorPos = -1;
};

class XSelectLevelObject : public XProcessObject {
public:
    XSelectLevelObject(XApplication* app);
    ~XSelectLevelObject() override;
    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<XTitleBackground> m_background;
    std::unique_ptr<XPreviewMap> m_map;
    std::unique_ptr<JSprite> m_cursorLeft;
    std::unique_ptr<JSprite> m_cursorRight;
    std::unique_ptr<JSprite> m_cursor2Left;
    std::unique_ptr<JSprite> m_cursor2Right;
    std::unique_ptr<JSprite> m_menuItems[3];
    std::unique_ptr<JSprite> m_textUnreg;
    std::unique_ptr<JSprite> m_textLevel;
    std::unique_ptr<JSprite> m_levelLED;
    std::unique_ptr<JNumber> m_numLevel;
    int m_cursorPos = -1;
    int m_inSelectLevel = 0;

    void CreatePreviewMap();
};

class XRegisterInfoObject : public XProcessObject {
public:
    XRegisterInfoObject(XApplication* app);
    ~XRegisterInfoObject() override;
    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<XTitleBackground> m_background;
    std::unique_ptr<JSprite> m_cursorLeft;
    std::unique_ptr<JSprite> m_cursorRight;
    std::unique_ptr<JSprite> m_menuBack;
    std::unique_ptr<JSprite> m_screenShot1;
    std::unique_ptr<JSprite> m_screenShot2;
    std::unique_ptr<JSprite> m_regInfo;
};

class XEndingObject : public XProcessObject {
public:
    XEndingObject(XApplication* app);
    ~XEndingObject() override;
    void ProcessFrame(uint32_t elapsed) override;
    void Render() override;

private:
    std::unique_ptr<XCamera> m_camera;
    std::unique_ptr<JObject3DX> m_chara[10];
    std::unique_ptr<XTitleBackground> m_background;
    std::unique_ptr<JSprite> m_textCongra;
    std::unique_ptr<JSprite> m_textStaff;
    std::unique_ptr<JSprite> m_textCopyright;
    int m_charaIndex = -1;
    float m_charaMaxScale[10]{};
};

class XApplication {
public:
    enum STATE {
        NON = 0,
        EXIT = 1,
        IN_PROCESS = 2,
        START_LOGO = 3,
        START_TITLE = 4,
        START_SELLEVEL = 5,
        START_GAME = 6,
        START_REGINFO = 7,
        START_ENDING = 8
    };

    XApplication();
    ~XApplication();

    bool Create();
    void FrameMove(uint32_t frameCount);
    void Render();
    void TogglePause();
    bool IsPaused() const { return m_paused; }
    bool ShouldQuit() const { return m_quitRequested; }
    void ClearQuitAndReturnToTitle() { m_quitRequested = false; m_state = START_TITLE; }

    void SetState(STATE s) { m_state = s; }
    int GetCurrentWorld() const { return m_currentLevel / 15; }
    int GetCurrentLevel() const { return m_currentLevel; }
    void SetCurrentLevel(int lvl) { m_currentLevel = lvl; }
    int GetMaxSelLevel() const { return m_maxSelLevel; }
    void SetMaxSelLevel(int lvl) { m_maxSelLevel = lvl; }
    int GetMaxFreeLevel() const { return m_maxFreeLevel; }
    int GetMaxLevel() const { return m_maxLevel; }

    void SaveWinRegData();
    void LoadWinRegData();

    JDInput* DInput() const { return m_dinput.get(); }
    JMidiList* MidiList() const { return m_midiList.get(); }
    JSoundList* SoundList() const { return m_soundList.get(); }
    JSurfaceList* SurfaceList() const { return m_surfaceList.get(); }
    int GetScreenWidth() const { return 640; }
    int GetScreenHeight() const { return 480; }

private:
    int m_currentLevel = 0;
    int m_maxSelLevel = 0;
    int m_maxFreeLevel = 9;
    int m_maxLevel = 44;
    STATE m_state = NON;
    bool m_paused = false;
    bool m_quitRequested = false;

    std::unique_ptr<JDInput> m_dinput;
    std::unique_ptr<JMidiList> m_midiList;
    std::unique_ptr<JSoundList> m_soundList;
    std::unique_ptr<JSurfaceList> m_surfaceList;
    std::unique_ptr<XProcessObject> m_processObj;

    void OneTimeSceneInit();
    void InitDeviceObjects();
};
