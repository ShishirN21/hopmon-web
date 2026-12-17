#include "game_entities.h"
#include "game_map.h"
#include "game_screens.h"
#include <cmath>
#include <cstdlib>
#include <vector>

static void SetAtlasRandom3x3(JObject3D_Rect* rect) {
    static const float uv[4] = {0.0f, 0.333333f, 0.666667f, 1.0f};
    int r = Random(9);
    int col = r % 3;
    int row = r / 3;
    rect->SetTexture(160, uv[col], uv[row], uv[col + 1], uv[row + 1]);
}

// ============================================================================
// XPac
// ============================================================================

XPac::XPac(XGameObject* game) : JObject3DX(game->App(), 148), m_game(game) {
    m_shadow = std::make_unique<JObject3D_Shadow>(game->App(), 40.0f, 40.0f);
    AppendExtraFrame(149);
    AppendExtraFrame(150);
    AppendExtraFrame(199);
    RotateBy(JAXIS_X, -1.5707964f);
    ScaleBy(45.0f);
    SetCollisionRadius(13.0f);
    m_shadow->SetTexture(163, 0.0f, 0.0f, 1.0f, 1.0f);
    m_state = WAIT;
}

void XPac::Render() {
    if (m_state == NON) return;
    JObject3DX::Render();
    if (m_shadow) {
        m_shadow->SetWorldPos(D3DVECTOR(m_worldPos.x, 1.0f, m_worldPos.z));
        m_shadow->Render();
    }
}

void XPac::Reset() {
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    RotateTo(JAXIS_Y, 0.0f);
    m_faceDirection = 0;
    m_moveDirection = 0;
    SetCurrentFrame(0);
    m_fireEnergy = 0;
    m_state = WAIT;
    m_localTime = 0;
}

void XPac::SetFaceDirection(int dir) {
    m_faceDirection = dir;
    float ang = 0.0f;
    if (dir == 1) ang = 1.5707964f;
    else if (dir == 2) ang = 3.1415927f;
    else if (dir == 3) ang = 4.712389f;
    RotateTo(JAXIS_Y, ang);
}

void XPac::StartMoving(int dir) {
    if (dir < 0 || m_state != WAIT) return;
    SetFaceDirection(dir);
    m_moveDirection = dir;
    int tx = m_mapPosX, tz = m_mapPosZ;
    if (dir == 0) tz--;
    else if (dir == 1) tx++;
    else if (dir == 2) tz++;
    else if (dir == 3) tx--;

    if (!m_game->Map()->IsBlocked_Pac(tx, tz)) {
        m_game->App()->SoundList()->Play(255, 100, 0);
        m_refrencePos = m_worldPos;
        m_mapPosX = tx;
        m_mapPosZ = tz;
        m_pacMoveFrame = (uint32_t)(m_game->CrystalList()->GetTakenCount() * 3 + 40);
        m_state = MOVE;
        m_localTime = 0;
    }
}

void XPac::StartArrow(int dir) {
    if (dir < 0 || m_state != WAIT) return;
    m_moveDirection = dir;
    int tx = m_mapPosX, tz = m_mapPosZ;
    if (dir == 0) tz--;
    else if (dir == 1) tx++;
    else if (dir == 2) tz++;
    else if (dir == 3) tx--;

    if (!m_game->Map()->IsBlocked_Pac(tx, tz)) {
        SetCurrentFrame(3);
        m_refrencePos = m_worldPos;
        m_mapPosX = tx;
        m_mapPosZ = tz;
        m_state = ON_ARROW;
        m_localTime = 0;
    }
}

void XPac::StartDying() {
    if (m_state == NON || m_state == DYING) return;
    m_game->App()->MidiList()->Stop();
    m_game->App()->SoundList()->Play(239, 100, 0);
    m_game->Camera()->StartGameOver();
    m_game->CrystalList()->StartGameOver();
    SetCurrentFrame(3);
    m_refrencePos = m_worldPos;
    m_state = DYING;
    m_localTime = 0;
}

void XPac::ProcessRotate(uint32_t elapsed) {
    if (m_state == LEVEL_COMPLETED) {
        RotateBy(JAXIS_Y, (float)elapsed * 0.0698132f);
    } else if (m_state == DYING) {
        float ang = (float)elapsed * 0.139626f;
        if (m_faceDirection == 0) RotateBy(JAXIS_X, -ang);
        else if (m_faceDirection == 2) RotateBy(JAXIS_X, ang);
        else if (m_faceDirection == 1) RotateBy(JAXIS_Z, ang);
        else if (m_faceDirection == 3) RotateBy(JAXIS_Z, -ang);
    }
}

void XPac::ProcessFrame() {
    m_localTime++;
    if (m_fireEnergy < 1000) {
        m_fireEnergy += 3;
        if (m_fireEnergy > 1000) {
            m_game->App()->SoundList()->Play(254, 100, 0);
            m_fireEnergy = 1000;
        }
    }

    if (m_state == MOVE) {
        float horizDist = 0.0f;
        float vertY = 0.0f;
        if (m_localTime < m_pacMoveFrame) {
            float t = (float)m_localTime / (float)m_pacMoveFrame;
            horizDist = t * m_game->Map()->GetChipSize();
            vertY = std::sinf(t * 3.1415927f) * 15.0f;
            uint32_t step = m_pacMoveFrame / 5;
            if (m_localTime < 2 * step) SetCurrentFrame(1);
            else if (m_localTime < 3 * step) SetCurrentFrame(0);
            else SetCurrentFrame(2);
        } else {
            horizDist = m_game->Map()->GetChipSize();
            vertY = 0.0f;
            SetCurrentFrame(0);
        }
        m_worldPos = m_refrencePos + GetVectorFromDir(m_moveDirection) * horizDist + D3DVECTOR(0.0f, vertY, 0.0f);
        if (m_localTime >= m_pacMoveFrame) {
            m_state = WAIT;
            m_localTime = 0;
        }
    } else if (m_state == ON_ARROW) {
        float horizDist = (m_localTime < 20)
            ? ((float)m_localTime / 20.0f) * m_game->Map()->GetChipSize()
            : m_game->Map()->GetChipSize();
        m_worldPos = m_refrencePos + GetVectorFromDir(m_moveDirection) * horizDist;
        if (m_localTime >= 20) {
            SetCurrentFrame(0);
            m_state = WAIT;
            m_localTime = 0;
        }
    } else if (m_state == LEVEL_COMPLETED) {
        ShiftWorldPos(JAXIS_Y, 0.7f);
        if (m_worldPos.y > 500.0f) {
            m_game->ParticleList()->CreatePacVanish(m_worldPos);
            m_game->StartProcess(1);
            m_state = NON;
        }
    } else if (m_state == DYING) {
        float yOff = std::sinf(((float)m_localTime / 200.0f) * 3.1415927f) * 140.0f;
        m_worldPos = m_refrencePos + D3DVECTOR(0.0f, yOff, 0.0f);
        if ((m_worldPos.y - m_collisionRadius) < 0.0f) {
            m_game->ParticleList()->CreateEnemyExplode(m_worldPos);
            m_game->StartProcess(2);
            m_state = NON;
        }
    }

    if (m_state == WAIT) {
        if (m_game->Map()->IsWarpZone(m_mapPosX, m_mapPosZ)) {
            if (m_localTime > 0 && (m_localTime % 80) == 0) {
                if (m_game->CrystalList()->GetCrystalLeft() == 0) {
                    m_game->App()->SoundList()->Play(240, 100, 0);
                    m_game->Camera()->StartLevelCompleted();
                    SetCurrentFrame(3);
                    m_state = LEVEL_COMPLETED;
                    m_localTime = 0;
                } else {
                    m_game->CrystalList()->DoVanishCrystal();
                }
            }
        } else if (m_game->Map()->IsArrow(m_mapPosX, m_mapPosZ)) {
            StartArrow(m_game->Map()->GetArrowDirection(m_mapPosX, m_mapPosZ));
        }
    }
}

// ============================================================================
// XPacFire & XPacFireList
// ============================================================================

XPacFire::XPacFire(XGameObject* game, int dir)
    : JObject3D_Particle(game->App(), 24.0f, 24.0f), m_game(game), m_direction(dir) {
    SetCollisionRadius(8.0f);
    m_state = MOVE;
    m_localTime = 0;
}

void XPacFire::SetTextureRandomly() {
    SetAtlasRandom3x3(this);
}

void XPacFire::ProcessFrame() {
    m_localTime++;
    if (m_state == MOVE) {
        ShiftWorldPos(GetVectorFromDir(m_direction) * 2.5f);
        int mx = m_game->Map()->ConvertPosXToMapX(m_worldPos.x);
        int mz = m_game->Map()->ConvertPosZToMapZ(m_worldPos.z);
        if (m_game->Map()->IsBlocked_Fire(mx, mz)) {
            m_state = NON;
            m_localTime = 0;
        }
    }
}

void XPacFire::Render2(const D3DMATRIX& viewMatrix) {
    if (m_state == NON) return;
    JObject3D_Rect::SetTexture(161, 0.0f, 0.0f, 1.0f, 1.0f);
    JObject3D_Rect::Render2(viewMatrix);
    SetTextureRandomly();
    JObject3D_Rect::Render2(viewMatrix);
    SetTextureRandomly();
    JObject3D_Rect::Render2(viewMatrix);
}

XPacFireList::XPacFireList(XGameObject* game) : m_game(game) {}
XPacFireList::~XPacFireList() { Empty(); }

int XPacFireList::GetNullIndex() const {
    for (int i = 0; i < MAX_FIRES; ++i) {
        if (!m_fireArray[i]) return i;
    }
    return -1;
}

void XPacFireList::CreateFire() {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_game->App()->SoundList()->Play(238, 100, 0);
    int dir = m_game->Pac()->GetFaceDirection();
    auto f = std::make_unique<XPacFire>(m_game, dir);
    f->SetWorldPos(m_game->Pac()->GetWorldPos());
    f->ShiftWorldPos(GetVectorFromDir(dir) * 20.0f);
    m_fireArray[idx] = std::move(f);
}

void XPacFireList::Empty() {
    for (auto& f : m_fireArray) f.reset();
}

void XPacFireList::CheckCollisionWithEnemy() {
    for (int i = 0; i < MAX_FIRES; ++i) {
        XPacFire* fire = m_fireArray[i].get();
        if (!fire || fire->GetState() == XPacFire::NON) continue;
        for (int j = 0; j < XEnemyList::MAX_ENEMIES; ++j) {
            XEnemyBase* enemy = m_game->EnemyList()->GetAt(j);
            if (!enemy || enemy->GetState() == XEnemyBase::NON || enemy->GetState() == XEnemyBase::DYING) continue;
            if (enemy->CheckCollisionRadius(fire)) {
                if (enemy->Breakable()) {
                    enemy->DecreaseShield(fire->GetDirection());
                }
                m_game->ParticleList()->CreatePacFireHit(fire->GetWorldPos());
                fire->SetState(XPacFire::NON);
            }
        }
    }
}

void XPacFireList::ProcessFrame() {
    for (int i = 0; i < MAX_FIRES; ++i) {
        if (m_fireArray[i]) {
            m_fireArray[i]->ProcessFrame();
            if (m_fireArray[i]->GetState() == XPacFire::NON) m_fireArray[i].reset();
        }
    }
}

void XPacFireList::Render(const D3DMATRIX& viewMatrix) {
    for (auto& f : m_fireArray) if (f) f->Render2(viewMatrix);
}

// ============================================================================
// XCrystal & XCrystalList
// ============================================================================

XCrystal::XCrystal(XGameObject* game) : JObject3DX(game->App(), 171), m_game(game) {
    m_shadow = std::make_unique<JObject3D_Shadow>(game->App(), 20.0f, 20.0f);
    m_shadow->SetTexture(163, 0.0f, 0.0f, 1.0f, 1.0f);
    RotateBy(JAXIS_X, -1.5707964f);
    ScaleBy(30.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 30.0f);
    SetCollisionRadius(8.0f);
    SetFlatShade(1);
    m_state = PROCESS;
}

void XCrystal::Render() {
    if (m_state == NON) return;
    JObject3DX::Render();
    if (m_state == PROCESS && m_shadow) {
        m_shadow->SetWorldPos(D3DVECTOR(m_worldPos.x, 1.0f, m_worldPos.z));
        m_shadow->Render();
    }
}

void XCrystal::StartTaken(int pos) {
    m_game->App()->SoundList()->Play(232, 100, 0);
    m_takenPosition = pos;
    m_state = TAKEN;
    m_localTime = 0;
}

void XCrystal::StartVanishing() {
    m_game->App()->SoundList()->Play(233, 100, 0);
    m_state = VANISHING;
    m_localTime = 0;
}

void XCrystal::StartGameOver() {
    float rad = (float)Random(360) * 0.0174533f;
    m_dirVector = D3DVECTOR(std::sinf(rad), 0.0f, std::cosf(rad));
    m_referencePos = m_worldPos;
    m_state = GAME_OVER;
    m_localTime = 0;
}

void XCrystal::ProcessRotate(uint32_t elapsed) {
    if (m_state == PROCESS) {
        RotateBy(JAXIS_Y, (float)elapsed * 0.0122173f);
    } else if (m_state == VANISHING || m_state == GAME_OVER) {
        RotateBy(JAXIS_Y, (float)elapsed * 0.0698132f);
    }
}

void XCrystal::ProcessFrame() {
    m_localTime++;
    if (m_state == TAKEN) {
        m_worldPos = m_game->Pac()->GetWorldPos();
        ShiftWorldPos(JAXIS_Y, (float)(m_takenPosition - 1) * 12.0f + 20.0f);
    } else if (m_state == VANISHING) {
        ShiftWorldPos(JAXIS_Y, 0.8f);
        if (m_worldPos.y > 800.0f) {
            m_state = NON;
            m_localTime = 0;
        }
    } else if (m_state == GAME_OVER) {
        float horiz = ((float)m_localTime / 160.0f) * 160.0f;
        float y = (m_localTime < 160)
            ? std::sinf(((float)m_localTime / 160.0f) * 3.1415927f) * 60.0f
            : (float)(m_localTime - 160) * -1.4f;
        m_worldPos = m_referencePos + m_dirVector * horiz + D3DVECTOR(0.0f, y, 0.0f);
        if (m_worldPos.y < -20.0f) {
            m_state = NON;
            m_localTime = 0;
        }
    }
}

XCrystalList::XCrystalList(XGameObject* game) : m_game(game) {}
XCrystalList::~XCrystalList() { Empty(); }

int XCrystalList::GetNullIndex() const {
    for (int i = 0; i < MAX_CRYSTALS; ++i) {
        if (!m_crystalArray[i]) return i;
    }
    return -1;
}

XCrystal* XCrystalList::CreateCrystal() {
    int idx = GetNullIndex();
    if (idx < 0) return nullptr;
    m_crystalArray[idx] = std::make_unique<XCrystal>(m_game);
    m_crystalLeft++;
    return m_crystalArray[idx].get();
}

void XCrystalList::Empty() {
    for (auto& c : m_crystalArray) c.reset();
    m_takenCount = 0;
    m_crystalLeft = 0;
}

void XCrystalList::CheckCollisionWithPac() {
    XPac::STATE ps = m_game->Pac()->GetState();
    if (ps == XPac::NON || ps == XPac::WAIT || ps == XPac::LEVEL_COMPLETED || ps == XPac::DYING) return;
    for (auto& c : m_crystalArray) {
        if (!c || c->GetState() != XCrystal::PROCESS) continue;
        if (m_game->Pac()->CheckCollisionRadius(c.get())) {
            m_takenCount++;
            c->StartTaken(m_takenCount);
        }
    }
}

void XCrystalList::DoVanishCrystal() {
    if (m_takenCount <= 0) return;
    for (auto& c : m_crystalArray) {
        if (c && c->GetState() == XCrystal::TAKEN && c->GetTakenPosition() == m_takenCount) {
            c->StartVanishing();
            m_takenCount--;
            m_crystalLeft--;
            break;
        }
    }
}

void XCrystalList::StartGameOver() {
    for (auto& c : m_crystalArray) {
        if (c && c->GetState() == XCrystal::TAKEN) {
            c->StartGameOver();
            m_takenCount--;
        }
    }
}

void XCrystalList::ProcessRotate(uint32_t elapsed) {
    for (auto& c : m_crystalArray) if (c) c->ProcessRotate(elapsed);
}

void XCrystalList::ProcessFrame() {
    for (auto& c : m_crystalArray) {
        if (c) {
            c->ProcessFrame();
            if (c->GetState() == XCrystal::NON) c.reset();
        }
    }
}

void XCrystalList::Render() {
    for (auto& c : m_crystalArray) if (c) c->Render();
}

// ============================================================================
// XParticleBase & Subclasses & XParticleList
// ============================================================================

XParticleBase::XParticleBase(XGameObject* game, float size, const D3DVECTOR& pos)
    : JObject3D_Particle(game->App(), size, size), m_game(game), m_refrencePos(pos) {
    SetWorldPos(pos);
}

void XParticleBase::Render2(const D3DMATRIX& viewMatrix) {
    if (m_state != NON) JObject3D_Rect::Render2(viewMatrix);
}

XParticle_EnemyExplode::XParticle_EnemyExplode(XGameObject* game, const D3DVECTOR& pos)
    : XParticleBase(game, 50.0f, pos) {
    JObject3D_Rect::SetTexture(162, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XParticle_EnemyExplode::ProcessFrame() {
    m_localTime++;
    if (m_localTime < 120) {
        float t = (float)m_localTime / 120.0f;
        ScaleTo(1.0f - t);
        SetWorldPos(m_refrencePos + m_dirVector * (std::sinf(t * 1.5707964f) * 55.0f));
    } else {
        m_state = NON;
    }
}

XParticle_EnemyFireSmokePurple::XParticle_EnemyFireSmokePurple(XGameObject* game, const D3DVECTOR& pos)
    : XParticleBase(game, 18.0f, pos) {
    JObject3D_Rect::SetTexture(170, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XParticle_EnemyFireSmokePurple::ProcessFrame() {
    m_localTime++;
    if (m_localTime < 50) ScaleTo(1.0f - (float)m_localTime / 50.0f);
    else m_state = NON;
}

XParticle_EnemyFireSmokeGreen::XParticle_EnemyFireSmokeGreen(XGameObject* game, const D3DVECTOR& pos)
    : XParticleBase(game, 17.0f, pos) {
    JObject3D_Rect::SetTexture(183, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XParticle_EnemyFireSmokeGreen::ProcessFrame() {
    m_localTime++;
    if (m_localTime < 50) ScaleTo(1.0f - (float)m_localTime / 50.0f);
    else m_state = NON;
}

XParticle_PacFireHit::XParticle_PacFireHit(XGameObject* game, float size, const D3DVECTOR& pos, uint32_t lifeFrames)
    : XParticleBase(game, size, pos), m_processFrame(lifeFrames), m_renderCount(2) {}

void XParticle_PacFireHit::SetTextureRandomly() {
    SetAtlasRandom3x3(this);
}

void XParticle_PacFireHit::ProcessFrame() {
    m_localTime++;
    if (m_localTime < m_processFrame) {
        ScaleTo(1.0f - ((float)m_localTime / (float)m_processFrame) * 0.8f);
        m_renderCount = (m_localTime < m_processFrame / 2) ? 2 : 1;
    } else {
        m_state = NON;
    }
}

void XParticle_PacFireHit::RenderParticle(const D3DMATRIX& viewMatrix) {
    if (m_state == NON) return;
    for (uint32_t i = 0; i < m_renderCount; ++i) {
        SetTextureRandomly();
        JObject3D_Rect::Render2(viewMatrix);
    }
}

XParticleList::XParticleList(XGameObject* game) : m_game(game) {}
XParticleList::~XParticleList() { Empty(); }

void XParticleList::Empty() {
    for (auto& p : m_particleArray) p.reset();
    m_arrayPointer = 0;
}

int XParticleList::GetNextIndex() {
    int idx = m_arrayPointer;
    m_arrayPointer = (uint16_t)((m_arrayPointer + 1) % MAX_PARTICLES);
    return idx;
}

void XParticleList::ProcessFrame() {
    for (auto& p : m_particleArray) {
        if (p) {
            p->ProcessFrame();
            if (p->GetState() == XParticleBase::NON) p.reset();
        }
    }
}

void XParticleList::Render(const D3DMATRIX& viewMatrix) {
    for (auto& p : m_particleArray) if (p) p->RenderParticle(viewMatrix);
}

void XParticleList::CreateEnemyExplode(const D3DVECTOR& pos) {
    uint8_t vol = m_game->GetVolumeOfPosition(pos);
    m_game->App()->SoundList()->Play(235, vol, 0);
    for (int i = 0; i < 30; ++i) {
        int idx = GetNextIndex();
        float theta = (float)Random(180) * 0.0174533f;
        float phi = (float)Random(360) * 0.0174533f;
        D3DVECTOR dv(std::sinf(phi) * std::cosf(theta), std::sinf(theta), std::cosf(phi) * std::cosf(theta));
        auto p = std::make_unique<XParticle_EnemyExplode>(m_game, pos);
        p->SetDirVector(dv);
        m_particleArray[idx] = std::move(p);
    }
}

void XParticleList::CreateEnemyFireSmokePurple(const D3DVECTOR& pos) {
    int idx = GetNextIndex();
    m_particleArray[idx] = std::make_unique<XParticle_EnemyFireSmokePurple>(m_game, pos);
}

void XParticleList::CreateEnemyFireSmokeGreen(const D3DVECTOR& pos) {
    int idx = GetNextIndex();
    m_particleArray[idx] = std::make_unique<XParticle_EnemyFireSmokeGreen>(m_game, pos);
}

void XParticleList::CreatePacFireHit(const D3DVECTOR& pos) {
    uint8_t vol = m_game->GetVolumeOfPosition(pos);
    m_game->App()->SoundList()->Play(234, vol, 0);
    int idx = GetNextIndex();
    m_particleArray[idx] = std::make_unique<XParticle_PacFireHit>(m_game, 70.0f, pos, 16);
}

void XParticleList::CreatePacVanish(const D3DVECTOR& pos) {
    m_game->App()->SoundList()->Play(241, 100, 0);
    int idx = GetNextIndex();
    m_particleArray[idx] = std::make_unique<XParticle_PacFireHit>(m_game, 150.0f, pos, 150);
}

// ============================================================================
// XEnemyFireBase & Subclasses & XEnemyFireList
// ============================================================================

XEnemyFireBase::XEnemyFireBase(XGameObject* game, float size, const D3DVECTOR& pos)
    : JObject3D_Particle(game->App(), size, size), m_game(game), m_refrencePos(pos) {
    SetWorldPos(pos);
    SetCollisionRadius(7.0f);
}

void XEnemyFireBase::Render2(const D3DMATRIX& viewMatrix) {
    if (m_state != NON) JObject3D_Rect::Render2(viewMatrix);
}

XEnemyFire_CannonUp::XEnemyFire_CannonUp(XGameObject* game, const D3DVECTOR& pos)
    : XEnemyFireBase(game, 18.0f, pos) {
    JObject3D_Rect::SetTexture(169, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XEnemyFire_CannonUp::ProcessFrame() {
    m_localTime++;
    float t = (float)m_localTime / 200.0f;
    float horiz = t * m_distance;
    float vertY = std::sinf(t * 3.1415927f) * 100.0f;
    m_worldPos = m_refrencePos + m_dirVector * horiz + D3DVECTOR(0.0f, vertY, 0.0f);
    if ((m_localTime % 8) == 0) {
        m_game->ParticleList()->CreateEnemyFireSmokePurple(m_worldPos);
    }
    if (m_worldPos.y < 0.0f) m_state = NON;
}

XEnemyFire_Cannon::XEnemyFire_Cannon(XGameObject* game, const D3DVECTOR& pos)
    : XEnemyFireBase(game, 18.0f, pos) {
    JObject3D_Rect::SetTexture(169, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XEnemyFire_Cannon::ProcessFrame() {
    m_localTime++;
    ShiftWorldPos(m_dirVector * 1.6f);
    if ((m_localTime % 8) == 0) {
        m_game->ParticleList()->CreateEnemyFireSmokePurple(m_worldPos);
    }
    if (m_localTime > 15) {
        int mx = m_game->Map()->ConvertPosXToMapX(m_worldPos.x);
        int mz = m_game->Map()->ConvertPosZToMapZ(m_worldPos.z);
        if (m_game->Map()->IsBlocked_Fire(mx, mz)) m_state = NON;
    }
}

XEnemyFire_UFO::XEnemyFire_UFO(XGameObject* game, const D3DVECTOR& pos)
    : XEnemyFireBase(game, 17.0f, pos), m_dirVector(0.0f, -1.0f, 0.0f) {
    JObject3D_Rect::SetTexture(182, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XEnemyFire_UFO::ProcessFrame() {
    m_localTime++;
    ShiftWorldPos(m_dirVector * 1.2f);
    if ((m_localTime % 9) == 0) {
        m_game->ParticleList()->CreateEnemyFireSmokeGreen(m_worldPos);
    }
    if (m_turned == 0 && m_worldPos.y < 20.0f) {
        int fx = m_game->Map()->ConvertPosXToMapX(m_worldPos.x);
        int fz = m_game->Map()->ConvertPosZToMapZ(m_worldPos.z);
        int px = m_game->Pac()->GetMapPosX();
        int pz = m_game->Pac()->GetMapPosZ();
        int dx = std::abs(px - fx);
        int dz = std::abs(pz - fz);
        int dir = 0;
        if (dx == 0 && dz == 0) dir = Random(4);
        else if (dx > dz) dir = (px > fx) ? 1 : 3;
        else if (dx < dz) dir = (pz > fz) ? 2 : 0;
        else dir = (Random(2) == 0) ? ((px > fx) ? 1 : 3) : ((pz > fz) ? 2 : 0);
        m_dirVector = GetVectorFromDir(dir);
        m_turned = 1;
    }
    if (m_turned != 0 && m_localTime > 15) {
        int mx = m_game->Map()->ConvertPosXToMapX(m_worldPos.x);
        int mz = m_game->Map()->ConvertPosZToMapZ(m_worldPos.z);
        if (m_game->Map()->IsBlocked_Fire(mx, mz)) m_state = NON;
    }
}

XEnemyFire_Steam::XEnemyFire_Steam(XGameObject* game, const D3DVECTOR& pos)
    : XEnemyFireBase(game, 18.0f, pos) {
    SetAlphaState(ALPHA_TRANSPARENT);
    SetFilterState(FILTER_POINT);
    JObject3D_Rect::SetTexture(220, 0.0f, 0.0f, 1.0f, 1.0f);
}

void XEnemyFire_Steam::ProcessFrame() {
    m_localTime++;
    if (m_localTime < 80) {
        float t = (float)m_localTime / 80.0f;
        m_worldPos.y = m_refrencePos.y + t * 120.0f;
        SetAlphaFactor((1.0f - t) * 0.9f + 0.1f);
    } else {
        m_state = NON;
    }
}

XEnemyFireList::XEnemyFireList(XGameObject* game) : m_game(game) {}
XEnemyFireList::~XEnemyFireList() { Empty(); }

int XEnemyFireList::GetNullIndex() const {
    for (int i = 0; i < MAX_FIRES; ++i) {
        if (!m_fireArray[i]) return i;
    }
    return -1;
}

void XEnemyFireList::Empty() {
    for (auto& f : m_fireArray) f.reset();
}

void XEnemyFireList::CheckCollisionWithPac() {
    XPac::STATE ps = m_game->Pac()->GetState();
    if (ps == XPac::NON || ps == XPac::LEVEL_COMPLETED || ps == XPac::DYING) return;
    for (auto& f : m_fireArray) {
        if (!f || f->GetState() == XEnemyFireBase::NON) continue;
        if (m_game->Pac()->CheckCollisionRadius(f.get())) {
            f->SetState(XEnemyFireBase::NON);
            m_game->Pac()->StartDying();
            break;
        }
    }
}

void XEnemyFireList::ProcessFrame() {
    for (auto& f : m_fireArray) {
        if (f) {
            f->ProcessFrame();
            if (f->GetState() == XEnemyFireBase::NON) f.reset();
        }
    }
}

void XEnemyFireList::Render(const D3DMATRIX& viewMatrix) {
    for (auto& f : m_fireArray) if (f) f->Render2(viewMatrix);
}

void XEnemyFireList::CreateCannonUpFire(const D3DVECTOR& pos) {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_game->App()->SoundList()->Play(244, m_game->GetVolumeOfPosition(pos), 0);
    float a = (float)Random(360) * 0.0174533f;
    auto f = std::make_unique<XEnemyFire_CannonUp>(m_game, pos);
    f->SetValues(D3DVECTOR(std::sinf(a), 0.0f, std::cosf(a)), 45.0f);
    m_fireArray[idx] = std::move(f);
}

void XEnemyFireList::CreateVolcanoFire(const D3DVECTOR& pos) {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_game->App()->SoundList()->Play(244, m_game->GetVolumeOfPosition(pos), 0);
    float a = (float)Random(360) * 0.0174533f;
    auto f = std::make_unique<XEnemyFire_CannonUp>(m_game, pos);
    f->SetValues(D3DVECTOR(std::sinf(a), 0.0f, std::cosf(a)), 80.0f);
    m_fireArray[idx] = std::move(f);
}

void XEnemyFireList::CreateCannonFire(const D3DVECTOR& pos, int dir) {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_game->App()->SoundList()->Play(243, m_game->GetVolumeOfPosition(pos), 0);
    auto f = std::make_unique<XEnemyFire_Cannon>(m_game, pos);
    f->SetValues(GetVectorFromDir(dir));
    m_fireArray[idx] = std::move(f);
}

void XEnemyFireList::CreateUFOFire(const D3DVECTOR& pos) {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_game->App()->SoundList()->Play(243, m_game->GetVolumeOfPosition(pos), 0);
    m_fireArray[idx] = std::make_unique<XEnemyFire_UFO>(m_game, pos);
}

void XEnemyFireList::CreateSteamFire(const D3DVECTOR& pos) {
    int idx = GetNullIndex();
    if (idx < 0) return;
    m_fireArray[idx] = std::make_unique<XEnemyFire_Steam>(m_game, pos);
}

// ============================================================================
// XEnemyBase & All 10 Enemy Subclasses & XEnemyList
// ============================================================================

XEnemyBase::XEnemyBase(XGameObject* game, uint16_t resId)
    : JObject3DX(game->App(), resId), m_game(game) {
    m_shadow = std::make_unique<JObject3D_Shadow>(game->App(), 1.0f, 1.0f);
    m_shadow->SetTexture(163, 0.0f, 0.0f, 1.0f, 1.0f);
    m_state = WAIT;
}

void XEnemyBase::Render() {
    if (m_state == NON) return;
    JObject3DX::Render();
    if (m_shadow) {
        m_shadow->SetWorldPos(D3DVECTOR(m_worldPos.x, 1.0f, m_worldPos.z));
        m_shadow->Render();
    }
}

void XEnemyBase::SetDirection(int dir) {
    if (m_faceToDir) {
        float ang = 0.0f;
        if (dir == 1) ang = 1.57079637f;
        else if (dir == 2) ang = 3.14159274f;
        else if (dir == 3) ang = 4.71238899f;
        RotateTo(JAXIS_Y, ang);
    }
    m_direction = dir;
}

void XEnemyBase::StartMoving(int dir) {
    if (m_state != WAIT) return;
    int nx = m_mapPosX, nz = m_mapPosZ;
    if (dir == 0) nz--;
    else if (dir == 1) nx++;
    else if (dir == 2) nz++;
    else if (dir == 3) nx--;

    m_game->Map()->UpdateEnemyMap(m_mapPosX, m_mapPosZ, nx, nz);
    m_mapPosX = nx;
    m_mapPosZ = nz;
    SetDirection(dir);
    m_refrencePos = m_worldPos;
    m_state = MOVE;
    m_localTime = 0;
}

void XEnemyBase::StartDying(int hitDir) {
    m_game->Map()->ZeroEnemyMap(m_mapPosX, m_mapPosZ);
    SetCurrentFrame(0);
    SetDirection((hitDir + 2) & 3);
    m_refrencePos = m_worldPos;
    m_state = DYING;
    m_localTime = 0;
}

void XEnemyBase::StartFiring() {
    m_refrencePos = m_worldPos;
    m_state = FIRE;
    m_localTime = 0;
}

void XEnemyBase::DecreaseShield(int hitDir) {
    m_shield -= 1;
    if (m_shield <= 0) StartDying(hitDir);
}

void XEnemyBase::ProcessRotate(uint32_t count) {
    if (m_state == DYING) SubProcessDyingRotate(count);
    else if (m_state == MOVE) SubProcessMoveRotate(count);
    else if (m_state == FIRE) SubProcessFireRotate(count);
}

void XEnemyBase::SubProcessDyingRotate(uint32_t count) {
    float ang = (float)count * 0.139626339f;
    if (m_direction == 0) RotateBy(JAXIS_X, -ang);
    else if (m_direction == 2) RotateBy(JAXIS_X, ang);
    else if (m_direction == 1) RotateBy(JAXIS_Z, ang);
    else if (m_direction == 3) RotateBy(JAXIS_Z, -ang);
}

void XEnemyBase::ProcessFrame() {
    m_localTime++;
    if (m_state == DYING) SubProcessDying();
    else if (m_state == MOVE) SubProcessMove();
    else if (m_state == FIRE) SubProcessFire();
    if (m_state == WAIT) SubProcessWait();
}

void XEnemyBase::SubProcessDying() {
    float offsetY = std::sinf(((float)m_localTime / 160.0f) * 3.14159274f) * 120.0f;
    SetWorldPos(m_refrencePos + D3DVECTOR(0.0f, offsetY, 0.0f));
    if (m_worldPos.y - m_collisionRadius < 0.0f) {
        m_game->ParticleList()->CreateEnemyExplode(m_worldPos);
        m_state = NON;
        m_localTime = 0;
    }
}

bool XEnemyBase::IsBlocked(int dir) const {
    int nx = m_mapPosX, nz = m_mapPosZ;
    if (dir == 0) nz--;
    else if (dir == 1) nx++;
    else if (dir == 2) nz++;
    else if (dir == 3) nx--;
    return m_game->Map()->IsBlocked_Enemy(nx, nz);
}

int XEnemyBase::FindDirectionToPac() const {
    int px = m_game->Pac()->GetMapPosX();
    int pz = m_game->Pac()->GetMapPosZ();
    int dx = std::abs(px - m_mapPosX);
    int dz = std::abs(pz - m_mapPosZ);
    if (dx == 0 && dz == 0) return -1;
    if (dx > dz) return (px > m_mapPosX) ? 1 : 3;
    if (dx < dz) return (pz > m_mapPosZ) ? 2 : 0;
    return (Random(2) == 0) ? ((px > m_mapPosX) ? 1 : 3) : ((pz > m_mapPosZ) ? 2 : 0);
}

void XEnemyBase::DefaultProcessWait() {
    int right = (m_direction + 1) & 3;
    int back  = (m_direction + 2) & 3;
    int left  = (m_direction + 3) & 3;

    int cand[5];
    int count = 0;
    if (!IsBlocked(m_direction)) { cand[count++] = m_direction; cand[count++] = m_direction; }
    if (!IsBlocked(right)) cand[count++] = right;
    if (!IsBlocked(left))  cand[count++] = left;
    int toPac = FindDirectionToPac();
    if (toPac >= 0 && toPac != back && !IsBlocked(toPac)) cand[count++] = toPac;

    if (count <= 0) {
        if (!IsBlocked(back)) StartMoving(back);
    } else {
        StartMoving(cand[Random(count)]);
    }
}

// --- Ghost ---
XEnemy_Ghost::XEnemy_Ghost(XGameObject* game) : XEnemyBase(game, 157) {
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(50.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 9.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 1;
    SetDirection(Random(4));
    m_breakable = 1;
    m_shield = 1;
}

void XEnemy_Ghost::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < 60) ? ((float)m_localTime / 60.0f) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    if (m_localTime >= 60) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XEnemy_Ghost::SubProcessWait() { DefaultProcessWait(); }

// --- Cube ---
XEnemy_Cube::XEnemy_Cube(XGameObject* game) : XEnemyBase(game, 329) {
    AppendExtraFrame(164);
    SetCurrentFrame(1);
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(63.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 10.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 0;
    SetDirection(Random(4));
    m_breakable = 1;
    m_shield = 2;
}

void XEnemy_Cube::SubProcessMoveRotate(uint32_t count) {
    float ang = (float)count * 0.0268512201f;
    if (m_direction == 0) RotateBy(JAXIS_X, ang);
    else if (m_direction == 2) RotateBy(JAXIS_X, -ang);
    else if (m_direction == 1) RotateBy(JAXIS_Z, -ang);
    else if (m_direction == 3) RotateBy(JAXIS_Z, ang);
}

void XEnemy_Cube::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < 65) ? ((float)m_localTime / 65.0f) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    SetCurrentFrame(m_shield <= 1 ? 0 : 1);
    if (m_localTime >= 65) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XEnemy_Cube::SubProcessWait() { DefaultProcessWait(); }

// --- Kurage ---
XEnemy_Kurage::XEnemy_Kurage(XGameObject* game) : XEnemyBase(game, 175) {
    AppendExtraFrame(174);
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(80.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 0;
    SetDirection(Random(4));
    m_breakable = 1;
    m_shield = 1;
}

void XEnemy_Kurage::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float distXZ = cs, hopY = 0.0f;
    if (m_localTime < 80) {
        float t = (float)m_localTime / 80.0f;
        distXZ = t * cs;
        hopY = std::sinf(t * 3.14159274f) * 47.0f;
        SetCurrentFrame(1);
    } else {
        SetCurrentFrame(0);
    }
    D3DVECTOR v = GetVectorFromDir(m_direction) * distXZ;
    v.y = hopY;
    SetWorldPos(m_refrencePos + v);
    if (m_localTime >= 80) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XEnemy_Kurage::SubProcessWait() {
    if (m_localTime > 20) DefaultProcessWait();
}

// --- UFO ---
XEnemy_UFO::XEnemy_UFO(XGameObject* game) : XEnemyBase(game, 173) {
    m_shadow->ScaleBy(50.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(60.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 100.0f);
    SetCollisionRadius(18.0f);
    m_faceToDir = 0;
    SetDirection(Random(4));
    m_breakable = 0;
    m_shield = 1;
    m_countDownToFire = Random(6) + 3;
}

void XEnemy_UFO::SubProcessMoveRotate(uint32_t count) {
    RotateBy(JAXIS_Y, (float)count * 0.0174532924f);
}

void XEnemy_UFO::SubProcessFireRotate(uint32_t count) {
    RotateBy(JAXIS_Y, (float)count * 0.04363323f);
}

void XEnemy_UFO::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < 100) ? ((float)m_localTime / 100.0f) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    if (m_localTime >= 100) {
        m_moveCount++;
        m_state = WAIT;
        m_localTime = 0;
    }
}

bool XEnemy_UFO::IsBlocked_UFO(int dir) const {
    int nx = m_mapPosX, nz = m_mapPosZ;
    if (dir == 0) nz--;
    else if (dir == 1) nx++;
    else if (dir == 2) nz++;
    else if (dir == 3) nx--;
    return m_game->Map()->IsBlocked_UFO(nx, nz);
}

void XEnemy_UFO::StartMoving_UFO(int dir) {
    if (m_state != WAIT) return;
    int nx = m_mapPosX, nz = m_mapPosZ;
    if (dir == 0) nz--;
    else if (dir == 1) nx++;
    else if (dir == 2) nz++;
    else if (dir == 3) nx--;
    m_game->Map()->UpdateUFOMap(m_mapPosX, m_mapPosZ, nx, nz);
    m_mapPosX = nx;
    m_mapPosZ = nz;
    SetDirection(dir);
    m_refrencePos = m_worldPos;
    m_state = MOVE;
    m_localTime = 0;
}

void XEnemy_UFO::SubProcessWait() {
    if (m_moveCount >= 3) {
        m_moveCount = 0;
        m_countDownToFire -= 1;
        if (m_countDownToFire <= 0) {
            m_countDownToFire = Random(5) + 2;
            if (!m_game->Map()->IsBlocked_Fire(m_mapPosX, m_mapPosZ)) {
                m_game->App()->SoundList()->Play(319, m_game->GetVolumeOfPosition(m_worldPos), 0);
                StartFiring();
                return;
            }
        }
    }
    int dir = m_direction;
    if (Random(2) == 0) {
        int d = FindDirectionToPac();
        dir = (d >= 0) ? d : Random(4);
    } else {
        dir = Random(4);
    }
    if (IsBlocked_UFO(dir)) dir = Random(4);
    if (!IsBlocked_UFO(dir)) StartMoving_UFO(dir);
}

void XEnemy_UFO::SubProcessFire() {
    if (m_localTime == 170) {
        m_game->EnemyFireList()->CreateUFOFire(m_worldPos);
    }
    if (m_localTime >= 300) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

// --- Sesame ---
XEnemy_Sesame::XEnemy_Sesame(XGameObject* game) : XEnemyBase(game, 330) {
    AppendExtraFrame(331);
    AppendExtraFrame(210);
    AppendExtraFrame(212);
    SetCurrentFrame(2);
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(53.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 9.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 1;
    SetDirection(Random(4));
    m_breakable = 1;
    m_shield = 2;
    m_moveCountDown = Random(15) + 15;
}

void XEnemy_Sesame::SubProcessMove() {
    int baseFrame = (m_shield > 1) ? 2 : 0;
    uint32_t moveFrames = 70;
    if (m_movePhase == 0) {
        moveFrames = 70;
        SetCurrentFrame(m_localTime < 35 ? baseFrame : baseFrame + 1);
    } else {
        moveFrames = 25;
        SetCurrentFrame(baseFrame + 1);
    }
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < moveFrames) ? ((float)m_localTime / (float)moveFrames) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    if (m_localTime >= moveFrames) {
        m_moveCountDown -= 1;
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XEnemy_Sesame::SubProcessWait() {
    int baseFrame = (m_shield > 1) ? 2 : 0;
    if (m_movePhase == 0) {
        if (m_moveCountDown <= 0) m_movePhase = 1;
        else DefaultProcessWait();
    } else if (m_movePhase == 1) {
        SetCurrentFrame(baseFrame);
        if (m_localTime >= 250) {
            m_moveCountDown = 10;
            m_movePhase = 2;
        }
    } else {
        if (m_moveCountDown <= 0) {
            m_moveCountDown = Random(15) + 15;
            m_movePhase = 0;
        }
        DefaultProcessWait();
    }
}

// --- NeedleBall ---
XNeedleBall::XNeedleBall(XGameObject* game, int dir) : XEnemyBase(game, 165) {
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(30.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 0;
    SetDirection(dir);
    m_breakable = 0;
    m_shield = 1;
}

void XNeedleBall::SubProcessMoveRotate(uint32_t count) {
    float ang = (float)count * 0.0314159282f;
    if (m_direction == 0) RotateBy(JAXIS_X, ang);
    else if (m_direction == 2) RotateBy(JAXIS_X, -ang);
    else if (m_direction == 1) RotateBy(JAXIS_Z, -ang);
    else if (m_direction == 3) RotateBy(JAXIS_Z, ang);
}

void XNeedleBall::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < 50) ? ((float)m_localTime / 50.0f) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    if (m_localTime >= 50) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XNeedleBall::SubProcessWait() {
    int order[4] = {m_direction, (m_direction + 1) & 3, (m_direction + 3) & 3, (m_direction + 2) & 3};
    for (int d : order) {
        if (!IsBlocked(d)) { StartMoving(d); break; }
    }
}

// --- NeedleBallFast ---
XNeedleBallFast::XNeedleBallFast(XGameObject* game, int dir) : XEnemyBase(game, 179) {
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(30.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    SetCollisionRadius(15.0f);
    m_faceToDir = 0;
    SetDirection(dir);
    m_breakable = 0;
    m_shield = 1;
}

void XNeedleBallFast::SubProcessMoveRotate(uint32_t count) {
    float ang = (float)count * 0.0448798947f;
    if (m_direction == 0) RotateBy(JAXIS_X, ang);
    else if (m_direction == 2) RotateBy(JAXIS_X, -ang);
    else if (m_direction == 1) RotateBy(JAXIS_Z, -ang);
    else if (m_direction == 3) RotateBy(JAXIS_Z, ang);
}

void XNeedleBallFast::SubProcessMove() {
    float cs = m_game->Map()->GetChipSize();
    float dist = (m_localTime < 35) ? ((float)m_localTime / 35.0f) * cs : cs;
    SetWorldPos(m_refrencePos + GetVectorFromDir(m_direction) * dist);
    if (m_localTime >= 35) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XNeedleBallFast::SubProcessWait() {
    int order[4] = {m_direction, (m_direction + 1) & 3, (m_direction + 3) & 3, (m_direction + 2) & 3};
    for (int d : order) {
        if (!IsBlocked(d)) { StartMoving(d); break; }
    }
}

// --- NeedleBox ---
XNeedleBox::XNeedleBox(XGameObject* game) : XEnemyBase(game, 178) {
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(35.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 60.0f);
    SetCollisionRadius(15.0f);
    m_breakable = 0;
    m_shield = 1;
}

void XNeedleBox::SubProcessMove() {
    float dropY = 0.0f;
    if (m_localTime < 200) {
        dropY = 0.0f;
    } else if (m_localTime < 240) {
        dropY = 60.0f - std::cosf(((float)(m_localTime - 200) / 40.0f) * 1.57079637f) * 60.0f;
    } else if (m_localTime < 390) {
        if (m_localTime == 240) {
            m_game->App()->SoundList()->Play(245, m_game->GetVolumeOfPosition(m_worldPos), 0);
        }
        dropY = 60.0f;
    } else if (m_localTime < 540) {
        dropY = 60.0f - (float)(m_localTime - 390) * 0.4f;
    }
    SetWorldPos(m_refrencePos + D3DVECTOR(0.0f, -dropY, 0.0f));
    if (m_localTime >= 540) {
        m_state = WAIT;
        m_localTime = 0;
    }
}

void XNeedleBox::SubProcessWait() {
    m_refrencePos = m_worldPos;
    m_state = MOVE;
    m_localTime = 0;
}

// --- NeedleBoxDrop ---
XNeedleBoxDrop::XNeedleBoxDrop(XGameObject* game) : XEnemyBase(game, 177) {
    m_shadow->ScaleBy(40.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(35.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 60.0f);
    SetCollisionRadius(15.0f);
    m_breakable = 0;
    m_shield = 1;
}

void XNeedleBoxDrop::SubProcessMove() {
    float dropY = 0.0f;
    if (m_localTime < 80) {
        dropY = 0.0f;
    } else if (m_localTime < 120) {
        dropY = 60.0f - std::cosf(((float)(m_localTime - 80) / 40.0f) * 1.57079637f) * 60.0f;
    } else {
        if (m_localTime == 120) {
            m_game->App()->SoundList()->Play(245, m_game->GetVolumeOfPosition(m_worldPos), 0);
        }
        dropY = 60.0f;
    }
    SetWorldPos(m_refrencePos + D3DVECTOR(0.0f, -dropY, 0.0f));
}

void XNeedleBoxDrop::SubProcessWait() {
    if (m_game->Pac()->GetMapPosX() == m_mapPosX && m_game->Pac()->GetMapPosZ() == m_mapPosZ) {
        m_refrencePos = m_worldPos;
        m_state = MOVE;
        m_localTime = 0;
    }
}

// --- Gate ---
XGate::XGate(XGameObject* game, int dir) : XEnemyBase(game, 180) {
    m_shadow->ScaleBy(0.0f);
    RotateBy(JAXIS_X, -1.57079637f);
    ScaleBy(35.0f);
    ShiftWorldPos_OnGround();
    SetCollisionRadius(10.0f);
    m_faceToDir = 1;
    SetDirection(dir);
    m_breakable = 1;
    m_shield = 1;
}

// --- XEnemyList ---
XEnemyList::XEnemyList(XGameObject* game) : m_game(game) {}
XEnemyList::~XEnemyList() { Empty(); }

int XEnemyList::GetNullIndex() const {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!m_enemyArray[i]) return i;
    }
    return -1;
}

XEnemyBase* XEnemyList::CreateEnemy(uint8_t type) {
    int idx = GetNullIndex();
    if (idx < 0) return nullptr;
    std::unique_ptr<XEnemyBase> e;
    switch (type) {
        case 'a': e = std::make_unique<XEnemy_Ghost>(m_game); break;
        case 'b': e = std::make_unique<XEnemy_Cube>(m_game); break;
        case 'c': e = std::make_unique<XEnemy_Kurage>(m_game); break;
        case 'd': e = std::make_unique<XEnemy_UFO>(m_game); break;
        case 'e': e = std::make_unique<XEnemy_Sesame>(m_game); break;
        case 'm': e = std::make_unique<XNeedleBall>(m_game, 0); break;
        case 'n': e = std::make_unique<XNeedleBall>(m_game, 2); break;
        case 'o': e = std::make_unique<XNeedleBallFast>(m_game, 0); break;
        case 'p': e = std::make_unique<XNeedleBallFast>(m_game, 2); break;
        case 'q': e = std::make_unique<XNeedleBox>(m_game); break;
        case 'r': e = std::make_unique<XNeedleBoxDrop>(m_game); break;
        case 'x': e = std::make_unique<XGate>(m_game, 0); break;
        case 'y': e = std::make_unique<XGate>(m_game, 1); break;
        default: return nullptr;
    }
    XEnemyBase* raw = e.get();
    m_enemyArray[idx] = std::move(e);
    return raw;
}

void XEnemyList::Empty() {
    for (auto& e : m_enemyArray) e.reset();
}

void XEnemyList::CheckCollisionWithPac() {
    XPac::STATE ps = m_game->Pac()->GetState();
    if (ps == XPac::NON || ps == XPac::LEVEL_COMPLETED || ps == XPac::DYING) return;
    for (auto& e : m_enemyArray) {
        if (!e || e->GetState() == XEnemyBase::NON || e->GetState() == XEnemyBase::DYING) continue;
        if (m_game->Pac()->CheckCollisionRadius(e.get())) {
            m_game->Pac()->StartDying();
            break;
        }
    }
}

void XEnemyList::ProcessRotate(uint32_t count) {
    for (auto& e : m_enemyArray) if (e) e->ProcessRotate(count);
}

void XEnemyList::ProcessFrame() {
    for (auto& e : m_enemyArray) {
        if (e) {
            e->ProcessFrame();
            if (e->GetState() == XEnemyBase::NON) e.reset();
        }
    }
}

void XEnemyList::Render() {
    for (auto& e : m_enemyArray) if (e) e->Render();
}
