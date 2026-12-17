#pragma once

#include "math3d.h"
#include "renderer.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class XApplication;
class XGameObject;
class XPac;
class XEnemyList;
class XCrystalList;
class XMapObjectList;

uint16_t GetMapResId(XApplication* app);

class XCamera {
public:
    enum STATE {
        NON = 0,
        WAIT = 1,
        ROTATE_LEFT = 2,
        ROTATE_RIGHT = 3,
        LEVEL_COMPLETED = 4,
        GAME_OVER = 5
    };

    XCamera(XApplication* app);
    void ResetForGame(XPac* pac);
    void ResetForTitle();
    void DoSetTransform();

    STATE GetState() const { return m_state; }
    int GetViewDirection() const { return m_viewDir; }
    const D3DMATRIX& GetViewMatrix() const { return m_viewMatrix; }

    void StartRotatingLeft();
    void StartRotatingRight();
    void StartLevelCompleted();
    void StartGameOver();
    void IncrVerticalAngle(uint32_t frames);
    void DecrVerticalAngle(uint32_t frames);
    void ProcessFrame(XPac* pac);

private:
    STATE m_state = NON;
    uint32_t m_localTime = 0;
    D3DVECTOR m_lookAtPos;
    D3DVECTOR m_refPos;
    float m_distance = 420.0f;
    float m_verticalAngle = 0.785398f;
    float m_horizontalAngle = 3.14159f;
    int m_viewDir = 0;
    D3DMATRIX m_viewMatrix;

    void UpdateViewMatrix();
};

class XMapObjectBase : public JObject3DX {
public:
    enum STATE {
        NON = 0,
        PROCESS = 1
    };

    XMapObjectBase(XGameObject* game, uint16_t resId);
    ~XMapObjectBase() override = default;

    void Render() override;
    STATE GetState() const { return m_state; }
    void SetDirection(int dir, int rotate);
    virtual void ProcessRotate(uint32_t /*elapsed*/) {}
    virtual void ProcessFrame() {}

protected:
    XGameObject* m_game = nullptr;
    STATE m_state = PROCESS;
    uint32_t m_localTime = 0;
    int m_direction = -1;
    std::unique_ptr<JObject3D_Shadow> m_shadow;
};

class XVolcano : public XMapObjectBase {
public:
    XVolcano(XGameObject* game);
    void ProcessFrame() override;
};

class XCannonUp : public XMapObjectBase {
public:
    XCannonUp(XGameObject* game);
    void ProcessFrame() override;
};

class XCannon : public XMapObjectBase {
public:
    XCannon(XGameObject* game, int dir);
    void ProcessFrame() override;
};

class XPole : public XMapObjectBase {
public:
    XPole(XGameObject* game);
};

class XShortPole : public XMapObjectBase {
public:
    XShortPole(XGameObject* game);
};

class XTree : public XMapObjectBase {
public:
    XTree(XGameObject* game);
};

class XSteam : public XMapObjectBase {
public:
    XSteam(XGameObject* game);
    void ProcessFrame() override;
};

class XMapObjectList {
public:
    static constexpr int MAX_OBJS = 25;
    XMapObjectList(XGameObject* game);
    ~XMapObjectList();

    XMapObjectBase* CreateMapObject(uint8_t ch);
    void Empty();
    void ProcessRotate(uint32_t elapsed);
    void ProcessFrame();
    void Render();

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<XMapObjectBase> m_objArray[MAX_OBJS];
    int GetNullIndex() const;
};

class XPreviewMap {
public:
    XPreviewMap(XApplication* app, uint16_t resId);
    ~XPreviewMap() = default;

    void ProcessFrame(uint32_t elapsed);
    void Render();

private:
    XApplication* m_app = nullptr;
    std::vector<uint8_t> m_mapArray;
    std::unique_ptr<JObject3DList> m_mapObject;
    float m_chipSize = 10.0f;
    int m_mapSizeX = 0;
    int m_mapSizeZ = 0;
    uint16_t m_mapTextureId = 156;

    void LoadMapArray(uint16_t resId);
    void CreateMapObject();
    int ConvertMapItemToInt(uint8_t ch) const;
    void CreateFloor(uint8_t ch, float wx, float wz);
    void CreateWalls(int heightLevel, int mx, int mz, float wx, float wz);
};

class XMap {
public:
    XMap(XApplication* app, uint16_t resId, XPac* pac, XEnemyList* enemyList,
         XMapObjectList* mapObjList, XCrystalList* crystalList);
    ~XMap() = default;

    void ProcessFrame() {}
    void Render();

    float GetChipSize() const { return m_chipSize; }
    bool IsBlocked_Pac(int x, int z) const;
    bool IsBlocked_Fire(int x, int z) const;
    bool IsBlocked_Enemy(int x, int z) const;
    bool IsBlocked_UFO(int x, int z) const;
    bool IsWarpZone(int x, int z) const;
    bool IsArrow(int x, int z) const;
    int GetArrowDirection(int x, int z) const;

    int ConvertPosXToMapX(float posX) const;
    int ConvertPosZToMapZ(float posZ) const;

    void UpdateEnemyMap(int oldX, int oldZ, int newX, int newZ);
    void ZeroEnemyMap(int x, int z);
    void UpdateUFOMap(int oldX, int oldZ, int newX, int newZ);

private:
    XApplication* m_app = nullptr;
    std::vector<uint8_t> m_mapArray;
    std::vector<uint8_t> m_enemyMapArray;
    std::vector<uint8_t> m_ufoMapArray;
    std::unique_ptr<JObject3DList> m_mapObject;
    std::unique_ptr<JObject3D_Rect> m_background;
    float m_chipSize = 40.0f;
    int m_mapSizeX = 0;
    int m_mapSizeZ = 0;
    uint16_t m_mapTextureId = 156;

    bool IsOutsideMap(int x, int z) const;
    void LoadMapArray(uint16_t resId);
    void CreateMapObject(XPac* pac, XEnemyList* enemyList,
                         XMapObjectList* mapObjList, XCrystalList* crystalList);
    void CreateBackground();
    int ConvertMapItemToInt(uint8_t ch) const;
    void CreateFloor(uint8_t ch, float wx, float wz);
    void CreateWalls(int heightLevel, int mx, int mz, float wx, float wz);
};
