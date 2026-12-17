#pragma once

#include "math3d.h"
#include "renderer.h"
#include <cstdint>
#include <memory>

class XGameObject;

// ============================================================================
// XPac & XPacFire
// ============================================================================

class XPac : public JObject3DX {
public:
    enum STATE {
        NON = 0,
        WAIT = 1,
        MOVE = 2,
        ON_ARROW = 3,
        LEVEL_COMPLETED = 4,
        DYING = 5
    };

    XPac(XGameObject* game);
    ~XPac() override = default;

    void Render() override;
    void Reset();

    STATE GetState() const { return m_state; }
    int GetFaceDirection() const { return m_faceDirection; }
    void SetMapPos(int x, int z) { m_mapPosX = x; m_mapPosZ = z; }
    int GetMapPosX() const { return m_mapPosX; }
    int GetMapPosZ() const { return m_mapPosZ; }
    int GetFireEnergy() const { return m_fireEnergy; }
    void ResetFireEnergy() { m_fireEnergy = 0; }

    void SetFaceDirection(int dir);
    void StartMoving(int dir);
    void StartArrow(int dir);
    void StartDying();
    void ProcessRotate(uint32_t elapsed);
    void ProcessFrame();

private:
    XGameObject* m_game = nullptr;
    STATE m_state = WAIT;
    uint32_t m_localTime = 0;
    int m_mapPosX = -1;
    int m_mapPosZ = -1;
    int m_faceDirection = 0;
    int m_moveDirection = 0;
    D3DVECTOR m_refrencePos;
    std::unique_ptr<JObject3D_Shadow> m_shadow;
    uint32_t m_pacMoveFrame = 0;
    int m_fireEnergy = 0;
};

class XPacFire : public JObject3D_Particle {
public:
    enum STATE { NON = 0, MOVE = 1 };

    XPacFire(XGameObject* game, int dir);
    void Render2(const D3DMATRIX& viewMatrix);
    STATE GetState() const { return m_state; }
    void SetState(STATE s) { m_state = s; }
    int GetDirection() const { return m_direction; }
    void ProcessFrame();

private:
    XGameObject* m_game = nullptr;
    STATE m_state = MOVE;
    uint32_t m_localTime = 0;
    int m_direction = 0;

    void SetTextureRandomly();
};

class XPacFireList {
public:
    static constexpr int MAX_FIRES = 3;
    XPacFireList(XGameObject* game);
    ~XPacFireList();

    void CreateFire();
    void Empty();
    void CheckCollisionWithEnemy();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<XPacFire> m_fireArray[MAX_FIRES];
    int GetNullIndex() const;
};

// ============================================================================
// XCrystal & XCrystalList
// ============================================================================

class XCrystal : public JObject3DX {
public:
    enum STATE {
        NON = 0,
        PROCESS = 1,
        TAKEN = 2,
        VANISHING = 3,
        GAME_OVER = 4
    };

    XCrystal(XGameObject* game);
    ~XCrystal() override = default;

    void Render() override;
    STATE GetState() const { return m_state; }
    void SetState(STATE s) { m_state = s; }
    int GetTakenPosition() const { return m_takenPosition; }

    void StartTaken(int pos);
    void StartVanishing();
    void StartGameOver();
    void ProcessRotate(uint32_t elapsed);
    void ProcessFrame();

private:
    XGameObject* m_game = nullptr;
    STATE m_state = PROCESS;
    uint32_t m_localTime = 0;
    std::unique_ptr<JObject3D_Shadow> m_shadow;
    int m_takenPosition = 0;
    D3DVECTOR m_dirVector;
    D3DVECTOR m_referencePos;
};

class XCrystalList {
public:
    static constexpr int MAX_CRYSTALS = 30;
    XCrystalList(XGameObject* game);
    ~XCrystalList();

    XCrystal* CreateCrystal();
    void Empty();
    void CheckCollisionWithPac();
    void DoVanishCrystal();
    void StartGameOver();
    int GetTakenCount() const { return m_takenCount; }
    int GetCrystalLeft() const { return m_crystalLeft; }
    void ProcessRotate(uint32_t elapsed);
    void ProcessFrame();
    void Render();

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<XCrystal> m_crystalArray[MAX_CRYSTALS];
    int m_takenCount = 0;
    int m_crystalLeft = 0;
    int GetNullIndex() const;
};

// ============================================================================
// XParticle & XParticleList
// ============================================================================

class XParticleBase : public JObject3D_Particle {
public:
    enum STATE { NON = 0, PROCESS = 1 };

    XParticleBase(XGameObject* game, float size, const D3DVECTOR& pos);
    ~XParticleBase() override = default;

    void Render2(const D3DMATRIX& viewMatrix);
    STATE GetState() const { return m_state; }
    virtual void RenderParticle(const D3DMATRIX& viewMatrix) { Render2(viewMatrix); }
    virtual void ProcessFrame() = 0;

protected:
    XGameObject* m_game = nullptr;
    STATE m_state = PROCESS;
    uint32_t m_localTime = 0;
    D3DVECTOR m_refrencePos;
};

class XParticle_EnemyExplode : public XParticleBase {
public:
    XParticle_EnemyExplode(XGameObject* game, const D3DVECTOR& pos);
    void SetDirVector(const D3DVECTOR& dir) { m_dirVector = dir; }
    void ProcessFrame() override;
private:
    D3DVECTOR m_dirVector;
};

class XParticle_EnemyFireSmokePurple : public XParticleBase {
public:
    XParticle_EnemyFireSmokePurple(XGameObject* game, const D3DVECTOR& pos);
    void ProcessFrame() override;
};

class XParticle_EnemyFireSmokeGreen : public XParticleBase {
public:
    XParticle_EnemyFireSmokeGreen(XGameObject* game, const D3DVECTOR& pos);
    void ProcessFrame() override;
};

class XParticle_PacFireHit : public XParticleBase {
public:
    XParticle_PacFireHit(XGameObject* game, float size, const D3DVECTOR& pos, uint32_t lifeFrames);
    void RenderParticle(const D3DMATRIX& viewMatrix) override;
    void ProcessFrame() override;
private:
    uint32_t m_processFrame = 16;
    uint32_t m_renderCount = 2;
    void SetTextureRandomly();
};

class XParticleList {
public:
    static constexpr int MAX_PARTICLES = 150;
    XParticleList(XGameObject* game);
    ~XParticleList();

    void Empty();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);

    void CreateEnemyExplode(const D3DVECTOR& pos);
    void CreateEnemyFireSmokePurple(const D3DVECTOR& pos);
    void CreateEnemyFireSmokeGreen(const D3DVECTOR& pos);
    void CreatePacFireHit(const D3DVECTOR& pos);
    void CreatePacVanish(const D3DVECTOR& pos);

private:
    XGameObject* m_game = nullptr;
    uint16_t m_arrayPointer = 0;
    std::unique_ptr<XParticleBase> m_particleArray[MAX_PARTICLES];
    int GetNextIndex();
};

// ============================================================================
// XEnemyFire & XEnemyFireList
// ============================================================================

class XEnemyFireBase : public JObject3D_Particle {
public:
    enum STATE { NON = 0, MOVE = 1 };

    XEnemyFireBase(XGameObject* game, float size, const D3DVECTOR& pos);
    ~XEnemyFireBase() override = default;

    void Render2(const D3DMATRIX& viewMatrix);
    STATE GetState() const { return m_state; }
    void SetState(STATE s) { m_state = s; }
    virtual void ProcessFrame() = 0;

protected:
    XGameObject* m_game = nullptr;
    STATE m_state = MOVE;
    uint32_t m_localTime = 0;
    D3DVECTOR m_refrencePos;
};

class XEnemyFire_CannonUp : public XEnemyFireBase {
public:
    XEnemyFire_CannonUp(XGameObject* game, const D3DVECTOR& pos);
    void SetValues(const D3DVECTOR& dir, float dist) { m_dirVector = dir; m_distance = dist; }
    void ProcessFrame() override;
private:
    float m_distance = 45.0f;
    D3DVECTOR m_dirVector;
};

class XEnemyFire_Cannon : public XEnemyFireBase {
public:
    XEnemyFire_Cannon(XGameObject* game, const D3DVECTOR& pos);
    void SetValues(const D3DVECTOR& dir) { m_dirVector = dir; }
    void ProcessFrame() override;
private:
    D3DVECTOR m_dirVector;
};

class XEnemyFire_UFO : public XEnemyFireBase {
public:
    XEnemyFire_UFO(XGameObject* game, const D3DVECTOR& pos);
    void ProcessFrame() override;
private:
    D3DVECTOR m_dirVector;
    int m_turned = 0;
};

class XEnemyFire_Steam : public XEnemyFireBase {
public:
    XEnemyFire_Steam(XGameObject* game, const D3DVECTOR& pos);
    void ProcessFrame() override;
};

class XEnemyFireList {
public:
    static constexpr int MAX_FIRES = 60;
    XEnemyFireList(XGameObject* game);
    ~XEnemyFireList();

    void CheckCollisionWithPac();
    void Empty();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);

    void CreateCannonUpFire(const D3DVECTOR& pos);
    void CreateVolcanoFire(const D3DVECTOR& pos);
    void CreateCannonFire(const D3DVECTOR& pos, int dir);
    void CreateUFOFire(const D3DVECTOR& pos);
    void CreateSteamFire(const D3DVECTOR& pos);

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<XEnemyFireBase> m_fireArray[MAX_FIRES];
    int GetNullIndex() const;
};

// ============================================================================
// XEnemyBase, Subclasses & XEnemyList
// ============================================================================

class XEnemyBase : public JObject3DX {
public:
    enum STATE {
        NON = 0,
        WAIT = 1,
        MOVE = 2,
        FIRE = 3,
        DYING = 4
    };

    XEnemyBase(XGameObject* game, uint16_t resId);
    ~XEnemyBase() override = default;

    void Render() override;
    STATE GetState() const { return m_state; }
    int Breakable() const { return m_breakable; }
    void SetMapPos(int x, int z) { m_mapPosX = x; m_mapPosZ = z; }

    void SetDirection(int dir);
    void StartMoving(int dir);
    void StartDying(int hitDir);
    void StartFiring();
    void DecreaseShield(int hitDir);

    void ProcessRotate(uint32_t count);
    virtual void SubProcessDyingRotate(uint32_t count);
    virtual void SubProcessMoveRotate(uint32_t /*count*/) {}
    virtual void SubProcessFireRotate(uint32_t /*count*/) {}

    void ProcessFrame();
    virtual void SubProcessDying();
    virtual void SubProcessMove() {}
    virtual void SubProcessWait() {}
    virtual void SubProcessFire() {}

    bool IsBlocked(int dir) const;
    int FindDirectionToPac() const;
    void DefaultProcessWait();

protected:
    XGameObject* m_game = nullptr;
    STATE m_state = WAIT;
    uint32_t m_localTime = 0;
    int m_mapPosX = -1;
    int m_mapPosZ = -1;
    D3DVECTOR m_refrencePos;
    int m_direction = -1;
    std::unique_ptr<JObject3D_Shadow> m_shadow;
    int m_faceToDir = 1;
    int m_breakable = 1;
    int m_shield = 1;
};

class XEnemy_Ghost : public XEnemyBase {
public:
    XEnemy_Ghost(XGameObject* game);
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XEnemy_Cube : public XEnemyBase {
public:
    XEnemy_Cube(XGameObject* game);
    void SubProcessMoveRotate(uint32_t count) override;
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XEnemy_Kurage : public XEnemyBase {
public:
    XEnemy_Kurage(XGameObject* game);
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XEnemy_UFO : public XEnemyBase {
public:
    XEnemy_UFO(XGameObject* game);
    void SubProcessMoveRotate(uint32_t count) override;
    void SubProcessFireRotate(uint32_t count) override;
    void SubProcessMove() override;
    void SubProcessWait() override;
    void SubProcessFire() override;
private:
    int m_moveCount = 0;
    int m_countDownToFire = 3;
    void StartMoving_UFO(int dir);
    bool IsBlocked_UFO(int dir) const;
};

class XEnemy_Sesame : public XEnemyBase {
public:
    XEnemy_Sesame(XGameObject* game);
    void SubProcessMove() override;
    void SubProcessWait() override;
private:
    int m_moveCountDown = 0;
    int m_movePhase = 0;
};

class XNeedleBall : public XEnemyBase {
public:
    XNeedleBall(XGameObject* game, int dir);
    void SubProcessMoveRotate(uint32_t count) override;
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XNeedleBallFast : public XEnemyBase {
public:
    XNeedleBallFast(XGameObject* game, int dir);
    void SubProcessMoveRotate(uint32_t count) override;
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XNeedleBox : public XEnemyBase {
public:
    XNeedleBox(XGameObject* game);
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XNeedleBoxDrop : public XEnemyBase {
public:
    XNeedleBoxDrop(XGameObject* game);
    void SubProcessMove() override;
    void SubProcessWait() override;
};

class XGate : public XEnemyBase {
public:
    XGate(XGameObject* game, int dir);
};

class XEnemyList {
public:
    static constexpr int MAX_ENEMIES = 30;
    XEnemyList(XGameObject* game);
    ~XEnemyList();

    XEnemyBase* CreateEnemy(uint8_t type);
    XEnemyBase* GetAt(int i) const { return (i >= 0 && i < MAX_ENEMIES) ? m_enemyArray[i].get() : nullptr; }
    void Empty();
    void CheckCollisionWithPac();
    void ProcessRotate(uint32_t count);
    void ProcessFrame();
    void Render();

private:
    XGameObject* m_game = nullptr;
    std::unique_ptr<XEnemyBase> m_enemyArray[MAX_ENEMIES];
    int GetNullIndex() const;
};
