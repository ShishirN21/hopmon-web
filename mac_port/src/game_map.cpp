#include "game_map.h"
#include "game_entities.h"
#include "game_screens.h"
#include "assets.h"
#include <algorithm>
#include <cmath>

uint16_t GetMapResId(XApplication* app) {
    static const uint16_t world0[15] = {
        284, 277, 278, 279, 280, 281, 282, 283, 276, 265, 266, 267, 268, 269, 270
    };
    int world = app->GetCurrentWorld();
    int sub = app->GetCurrentLevel() % 15;
    if (world == 0) return world0[sub];
    if (world == 1) return (uint16_t)(285 + sub);
    if (world == 2) return (uint16_t)(300 + sub);
    return 284;
}

static uint16_t GetMapTextureIdForWorld(int world) {
    if (world == 0) return 156;
    if (world == 1) return 251;
    return 252;
}

static void SetFloorUVs(JObject3D_Rect* rect, uint16_t texId, uint8_t ch) {
    switch (ch) {
        case '!': rect->SetTexture(texId, 0.75f, 0.25f, 1.0f, 0.5f); break;
        case '[': rect->SetTexture(texId, 0.0f,  0.5f,  0.25f, 0.75f); break;
        case '>': rect->SetTexture(texId, 0.25f, 0.5f,  0.5f,  0.75f); break;
        case ']': rect->SetTexture(texId, 0.5f,  0.5f,  0.75f, 0.75f); break;
        case '<': rect->SetTexture(texId, 0.75f, 0.5f,  1.0f,  0.75f); break;
        case '#': rect->SetTexture(texId, 0.0f,  0.25f, 0.25f, 0.5f); break;
        case '=': rect->SetTexture(texId, 0.25f, 0.25f, 0.5f,  0.5f); break;
        case '*': rect->SetTexture(texId, 0.5f,  0.25f, 0.75f, 0.5f); break;
        default:  rect->SetTexture(texId, 0.0f,  0.0f,  0.25f, 0.25f); break;
    }
}

// ============================================================================
// XCamera
// ============================================================================

XCamera::XCamera(XApplication* /*app*/) {
    ResetForTitle();
}

void XCamera::ResetForGame(XPac* pac) {
    m_distance = 420.0f;
    m_verticalAngle = 0.785398f;
    m_horizontalAngle = 3.14159f;
    m_viewDir = 0;
    D3DVECTOR p = pac ? pac->GetWorldPos() : D3DVECTOR(0, 0, 0);
    m_lookAtPos = m_refPos = D3DVECTOR(p.x, 0.0f, p.z);
    UpdateViewMatrix();
    m_state = WAIT;
    m_localTime = 0;
}

void XCamera::ResetForTitle() {
    m_distance = 500.0f;
    m_verticalAngle = 0.0f;
    m_horizontalAngle = 3.14159f;
    m_viewDir = 0;
    m_lookAtPos = m_refPos = D3DVECTOR(0.0f, 0.0f, 0.0f);
    UpdateViewMatrix();
    m_state = WAIT;
    m_localTime = 0;
}

void XCamera::DoSetTransform() {
    g_renderer->SetViewMatrix(m_viewMatrix);
}

void XCamera::StartRotatingLeft() {
    m_viewDir = (m_viewDir + 3) & 3;
    m_state = ROTATE_LEFT;
    m_localTime = 0;
}

void XCamera::StartRotatingRight() {
    m_viewDir = (m_viewDir + 1) & 3;
    m_state = ROTATE_RIGHT;
    m_localTime = 0;
}

void XCamera::StartLevelCompleted() {
    m_state = LEVEL_COMPLETED;
    m_localTime = 0;
}

void XCamera::StartGameOver() {
    m_state = GAME_OVER;
    m_localTime = 0;
}

void XCamera::IncrVerticalAngle(uint32_t frames) {
    m_verticalAngle = std::min(m_verticalAngle + (float)frames * 0.00872665f, 1.4208f);
}

void XCamera::DecrVerticalAngle(uint32_t frames) {
    m_verticalAngle = std::max(m_verticalAngle - (float)frames * 0.00872665f, 0.2f);
}

void XCamera::ProcessFrame(XPac* pac) {
    m_localTime++;
    D3DVECTOR p = pac ? pac->GetWorldPos() : D3DVECTOR(0, 0, 0);
    if (m_state == WAIT) {
        m_lookAtPos = m_refPos = D3DVECTOR(p.x, 0.0f, p.z);
        UpdateViewMatrix();
    } else if (m_state == ROTATE_LEFT || m_state == ROTATE_RIGHT) {
        m_horizontalAngle += (m_state == ROTATE_LEFT) ? -0.0261799f : +0.0261799f;
        m_lookAtPos = m_refPos = D3DVECTOR(p.x, 0.0f, p.z);
        UpdateViewMatrix();
        if (m_localTime >= 60) {
            m_state = WAIT;
            m_localTime = 0;
        }
    } else if (m_state == LEVEL_COMPLETED) {
        m_lookAtPos.y += 0.7f;
        m_refPos.y += 0.7f;
        m_distance = std::max(m_distance - 0.5f, 140.0f);
        m_verticalAngle = std::min(m_verticalAngle + 0.00122173f, 1.4208f);
        m_horizontalAngle += -0.00872665f;
        UpdateViewMatrix();
    } else if (m_state == GAME_OVER) {
        m_distance += 0.5f;
        m_verticalAngle = std::min(m_verticalAngle + 0.00122173f, 1.4208f);
        m_horizontalAngle += -0.00872665f;
        UpdateViewMatrix();
    }
}

void XCamera::UpdateViewMatrix() {
    float yOff = std::sinf(m_verticalAngle) * m_distance;
    float xzDist = std::cosf(m_verticalAngle) * m_distance;
    D3DVECTOR eye(
        m_refPos.x + std::sinf(m_horizontalAngle) * xzDist,
        m_refPos.y + yOff,
        m_refPos.z + std::cosf(m_horizontalAngle) * xzDist
    );
    D3DUtil_SetViewMatrix(m_viewMatrix, eye, m_lookAtPos, D3DVECTOR(0.0f, 1.0f, 0.0f));
}

// ============================================================================
// XMapObjectBase & Subclasses
// ============================================================================

XMapObjectBase::XMapObjectBase(XGameObject* game, uint16_t resId)
    : JObject3DX(game->App(), resId), m_game(game) {
    m_shadow = std::make_unique<JObject3D_Shadow>(game->App(), 1.0f, 1.0f);
    m_shadow->SetTexture(163, 0.0f, 0.0f, 1.0f, 1.0f);
    RotateBy(JAXIS_X, -1.5707964f);
    m_state = PROCESS;
    m_localTime = 0;
    m_direction = -1;
}

void XMapObjectBase::Render() {
    if (m_state == NON) return;
    JObject3DX::Render();
    if (m_shadow) {
        m_shadow->SetWorldPos(D3DVECTOR(m_worldPos.x, 1.0f, m_worldPos.z));
        m_shadow->Render();
    }
}

void XMapObjectBase::SetDirection(int dir, int rotate) {
    if (rotate) {
        float ang = 0.0f;
        if (dir == 1) ang = 1.5707964f;
        else if (dir == 2) ang = 3.1415927f;
        else if (dir == 3) ang = 4.712389f;
        RotateTo(JAXIS_Y, ang);
    }
    m_direction = dir;
}

XVolcano::XVolcano(XGameObject* game) : XMapObjectBase(game, 176) {
    m_shadow->ScaleBy(0.0f);
    ScaleBy(135.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 2.0f);
}

void XVolcano::ProcessFrame() {
    m_localTime++;
    if (m_localTime >= 1500 && m_localTime < 2500) {
        if ((m_localTime % 50) == 0) {
            m_game->EnemyFireList()->CreateVolcanoFire(
                D3DVECTOR(m_worldPos.x, m_worldPos.y + 20.0f, m_worldPos.z)
            );
        }
    }
    if (m_localTime >= 2500) m_localTime = 0;
}

XCannonUp::XCannonUp(XGameObject* game) : XMapObjectBase(game, 166) {
    m_shadow->ScaleBy(60.0f);
    ScaleBy(80.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    RotateTo(JAXIS_Y, 4.712389f);
}

void XCannonUp::ProcessFrame() {
    m_localTime++;
    if ((m_localTime % 200) == 0) {
        m_game->EnemyFireList()->CreateCannonUpFire(
            D3DVECTOR(m_worldPos.x, m_worldPos.y + 10.0f, m_worldPos.z)
        );
    }
}

XCannon::XCannon(XGameObject* game, int dir) : XMapObjectBase(game, 172) {
    m_shadow->ScaleBy(55.0f);
    ScaleBy(80.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
    SetDirection(dir, 1);
}

void XCannon::ProcessFrame() {
    m_localTime++;
    if ((m_localTime % 450) == 0) {
        m_game->EnemyFireList()->CreateCannonFire(m_worldPos, m_direction);
    }
}

XPole::XPole(XGameObject* game) : XMapObjectBase(game, 167) {
    m_shadow->ScaleBy(60.0f);
    ScaleBy(120.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
}

XShortPole::XShortPole(XGameObject* game) : XMapObjectBase(game, 315) {
    m_shadow->ScaleBy(55.0f);
    ScaleBy(145.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
}

XTree::XTree(XGameObject* game) : XMapObjectBase(game, 168) {
    m_shadow->ScaleBy(90.0f);
    ScaleBy(130.0f);
    ShiftWorldPos_OnGround();
    ShiftWorldPos(JAXIS_Y, 3.0f);
}

XSteam::XSteam(XGameObject* game) : XMapObjectBase(game, 0xFFFF) {
    m_shadow->ScaleBy(0.0f);
    SetWorldPos(JAXIS_Y, 0.0f);
}

void XSteam::ProcessFrame() {
    m_localTime++;
    if (m_localTime == 200) {
        uint8_t vol = m_game->GetVolumeOfPosition(m_worldPos);
        m_game->App()->SoundList()->Play(318, vol, 0);
    }
    if (m_localTime > 200 && (m_localTime % 10) == 0) {
        m_game->EnemyFireList()->CreateSteamFire(m_worldPos);
    }
    if (m_localTime > 400) m_localTime = 0;
}

// ============================================================================
// XMapObjectList
// ============================================================================

XMapObjectList::XMapObjectList(XGameObject* game) : m_game(game) {}
XMapObjectList::~XMapObjectList() { Empty(); }

int XMapObjectList::GetNullIndex() const {
    for (int i = 0; i < MAX_OBJS; ++i) {
        if (!m_objArray[i]) return i;
    }
    return -1;
}

XMapObjectBase* XMapObjectList::CreateMapObject(uint8_t ch) {
    if (ch == 'Z') return nullptr;
    int idx = GetNullIndex();
    if (idx < 0) return nullptr;

    std::unique_ptr<XMapObjectBase> obj;
    switch (ch) {
        case 'A': obj = std::make_unique<XCannonUp>(m_game); break;
        case 'N': obj = std::make_unique<XCannon>(m_game, 0); break;
        case 'E': obj = std::make_unique<XCannon>(m_game, 1); break;
        case 'S': obj = std::make_unique<XCannon>(m_game, 2); break;
        case 'W': obj = std::make_unique<XCannon>(m_game, 3); break;
        case 'V': obj = std::make_unique<XVolcano>(m_game); break;
        case '!': obj = std::make_unique<XSteam>(m_game); break;
        case 'P': {
            int w = m_game->App()->GetCurrentWorld();
            if (w == 0) obj = std::make_unique<XPole>(m_game);
            else if (w == 1) obj = std::make_unique<XTree>(m_game);
            else obj = std::make_unique<XShortPole>(m_game);
            break;
        }
        default: return nullptr;
    }
    XMapObjectBase* raw = obj.get();
    m_objArray[idx] = std::move(obj);
    return raw;
}

void XMapObjectList::Empty() {
    for (auto& o : m_objArray) o.reset();
}

void XMapObjectList::ProcessRotate(uint32_t elapsed) {
    for (auto& o : m_objArray) if (o) o->ProcessRotate(elapsed);
}

void XMapObjectList::ProcessFrame() {
    for (auto& o : m_objArray) {
        if (o) {
            o->ProcessFrame();
            if (o->GetState() == XMapObjectBase::NON) o.reset();
        }
    }
}

void XMapObjectList::Render() {
    for (auto& o : m_objArray) if (o) o->Render();
}

// ============================================================================
// Shared Wall/Floor Geometry Helper
// ============================================================================

static void BuildWallsIntoList(XApplication* app, JObject3DList& list,
                               const std::vector<uint8_t>& mapArray,
                               int mapSizeX, int mapSizeZ, float chipSize,
                               uint16_t texId, int heightLevel,
                               int mx, int mz, float wx, float wz) {
    float y = (float)(heightLevel - 1) * chipSize + chipSize * 0.5f;
    auto at = [&](int x, int z) -> uint8_t {
        if (x < 0 || x >= mapSizeX || z < 0 || z >= mapSizeZ) return '.';
        return mapArray[z * mapSizeX + x];
    };
    auto toInt = [](uint8_t ch) -> int {
        return (ch >= '1' && ch <= '3') ? (ch - '0') : 0;
    };

    if (toInt(at(mx - 1, mz)) - heightLevel < 0) {
        auto r = std::make_unique<JObject3D_Rect>(app, chipSize, chipSize);
        r->SetTexture(texId, 0.5f, 0.0f, 0.75f, 0.25f);
        r->UsePerspective(1);
        r->RotateBy(JAXIS_Y, 1.5707964f);
        r->RotateBy(JAXIS_Z, 1.5707964f);
        r->Shift(D3DVECTOR(wx - chipSize * 0.5f, y, wz));
        list.Append(std::move(r));
    }
    if (toInt(at(mx + 1, mz)) - heightLevel < 0) {
        auto r = std::make_unique<JObject3D_Rect>(app, chipSize, chipSize);
        r->SetTexture(texId, 0.75f, 0.0f, 1.0f, 0.25f);
        r->UsePerspective(1);
        r->RotateBy(JAXIS_Y, -1.5707964f);
        r->RotateBy(JAXIS_Z, -1.5707964f);
        r->Shift(D3DVECTOR(wx + chipSize * 0.5f, y, wz));
        list.Append(std::move(r));
    }
    if (toInt(at(mx, mz - 1)) - heightLevel < 0) {
        auto r = std::make_unique<JObject3D_Rect>(app, chipSize, chipSize);
        r->SetTexture(texId, 0.75f, 0.0f, 1.0f, 0.25f);
        r->UsePerspective(1);
        r->RotateBy(JAXIS_Y, 3.1415927f);
        r->RotateBy(JAXIS_X, 1.5707964f);
        r->Shift(D3DVECTOR(wx, y, wz + chipSize * 0.5f));
        list.Append(std::move(r));
    }
    if (toInt(at(mx, mz + 1)) - heightLevel < 0) {
        auto r = std::make_unique<JObject3D_Rect>(app, chipSize, chipSize);
        r->SetTexture(texId, 0.5f, 0.0f, 0.75f, 0.25f);
        r->UsePerspective(1);
        r->RotateBy(JAXIS_X, -1.5707964f);
        r->Shift(D3DVECTOR(wx, y, wz - chipSize * 0.5f));
        list.Append(std::move(r));
    }
}

// ============================================================================
// XPreviewMap
// ============================================================================

XPreviewMap::XPreviewMap(XApplication* app, uint16_t resId) : m_app(app) {
    m_chipSize = 10.0f;
    m_mapTextureId = GetMapTextureIdForWorld(app->GetCurrentWorld());
    m_mapObject = std::make_unique<JObject3DList>();
    LoadMapArray(resId);
    CreateMapObject();
    m_mapObject->RotateAll(JAXIS_X, -0.5235988f);
}

void XPreviewMap::ProcessFrame(uint32_t elapsed) {
    if (!m_mapObject) return;
    m_mapObject->RotateAll(JAXIS_X, +0.5235988f);
    m_mapObject->RotateAll(JAXIS_Y, (float)elapsed * 0.005235988f);
    m_mapObject->RotateAll(JAXIS_X, -0.5235988f);
}

void XPreviewMap::Render() {
    if (m_mapObject) m_mapObject->Render();
}

void XPreviewMap::LoadMapArray(uint16_t resId) {
    auto raw = LoadMapLines(resId);
    std::vector<std::string> lines;
    int maxLen = 0;
    for (const auto& l : raw) {
        if (l.empty() || l[0] == '_') break;
        lines.push_back(l);
        if ((int)l.size() > maxLen) maxLen = (int)l.size();
    }
    m_mapSizeX = maxLen + 2;
    m_mapSizeZ = (int)lines.size() + 2;
    m_mapArray.assign((size_t)m_mapSizeX * (size_t)m_mapSizeZ, '.');
    for (int z = 1; z < m_mapSizeZ - 1; ++z) {
        const auto& l = lines[z - 1];
        for (int x = 1; x < m_mapSizeX - 1; ++x) {
            if (x - 1 < (int)l.size()) {
                m_mapArray[z * m_mapSizeX + x] = (uint8_t)l[x - 1];
            }
        }
    }
}

int XPreviewMap::ConvertMapItemToInt(uint8_t ch) const {
    return (ch >= '1' && ch <= '3') ? (ch - '0') : 0;
}

void XPreviewMap::CreateFloor(uint8_t ch, float wx, float wz) {
    auto r = std::make_unique<JObject3D_Rect>(m_app, m_chipSize, m_chipSize);
    SetFloorUVs(r.get(), m_mapTextureId, ch);
    r->UsePerspective(1);
    r->Shift(D3DVECTOR(wx, 0.0f, wz));
    m_mapObject->Append(std::move(r));
}

void XPreviewMap::CreateWalls(int heightLevel, int mx, int mz, float wx, float wz) {
    BuildWallsIntoList(m_app, *m_mapObject, m_mapArray, m_mapSizeX, m_mapSizeZ,
                       m_chipSize, m_mapTextureId, heightLevel, mx, mz, wx, wz);
}

void XPreviewMap::CreateMapObject() {
    for (int z = 0; z < m_mapSizeZ; ++z) {
        for (int x = 0; x < m_mapSizeX; ++x) {
            float wx = (float)x * m_chipSize + m_chipSize * 0.5f - ((float)m_mapSizeX * m_chipSize) * 0.5f;
            float wz = (float)(m_mapSizeZ - z) * m_chipSize - m_chipSize * 0.5f - ((float)m_mapSizeZ * m_chipSize) * 0.5f;
            int idx = z * m_mapSizeX + x;
            uint8_t ch = m_mapArray[idx];
            if (ch == '.') continue;
            if (ch == '@' || ch == '$') {
                m_mapArray[idx] = '-';
                CreateFloor('-', wx, wz);
            } else if (ch >= 'A' && ch <= 'Z') {
                CreateFloor('-', wx, wz);
            } else if (ch >= 'a' && ch <= 'z') {
                m_mapArray[idx] = '-';
                CreateFloor('-', wx, wz);
            } else if (ch == '-' || ch == '+' || ch == '!' || ch == '[' || ch == ']' ||
                       ch == '>' || ch == '<' || ch == '#' || ch == '=' || ch == '*') {
                CreateFloor(ch, wx, wz);
            } else if (ch >= '1' && ch <= '3') {
                int h = ch - '0';
                for (int lv = 1; lv <= h; ++lv) CreateWalls(lv, x, z, wx, wz);
                auto top = std::make_unique<JObject3D_Rect>(m_app, m_chipSize, m_chipSize);
                top->SetTexture(m_mapTextureId, 0.25f, 0.0f, 0.5f, 0.25f);
                top->UsePerspective(1);
                top->Shift(D3DVECTOR(wx, (float)h * m_chipSize, wz));
                m_mapObject->Append(std::move(top));
            }
        }
    }
}

// ============================================================================
// XMap
// ============================================================================

XMap::XMap(XApplication* app, uint16_t resId, XPac* pac, XEnemyList* enemyList,
           XMapObjectList* mapObjList, XCrystalList* crystalList) : m_app(app) {
    m_chipSize = 40.0f;
    m_mapTextureId = GetMapTextureIdForWorld(app->GetCurrentWorld());
    m_mapObject = std::make_unique<JObject3DList>();
    LoadMapArray(resId);
    CreateMapObject(pac, enemyList, mapObjList, crystalList);
    CreateBackground();
}

void XMap::Render() {
    if (m_background) m_background->Render();
    if (m_mapObject) m_mapObject->Render();
}

void XMap::LoadMapArray(uint16_t resId) {
    auto raw = LoadMapLines(resId);
    std::vector<std::string> lines;
    int maxLen = 0;
    for (const auto& l : raw) {
        if (l.empty() || l[0] == '_') break;
        lines.push_back(l);
        if ((int)l.size() > maxLen) maxLen = (int)l.size();
    }
    m_mapSizeX = maxLen + 2;
    m_mapSizeZ = (int)lines.size() + 2;
    size_t total = (size_t)m_mapSizeX * (size_t)m_mapSizeZ;
    m_mapArray.assign(total, '.');
    m_enemyMapArray.assign(total, '0');
    m_ufoMapArray.assign(total, '0');
    for (int z = 1; z < m_mapSizeZ - 1; ++z) {
        const auto& l = lines[z - 1];
        for (int x = 1; x < m_mapSizeX - 1; ++x) {
            if (x - 1 < (int)l.size()) {
                m_mapArray[z * m_mapSizeX + x] = (uint8_t)l[x - 1];
            }
        }
    }
}

void XMap::CreateFloor(uint8_t ch, float wx, float wz) {
    auto r = std::make_unique<JObject3D_Rect>(m_app, m_chipSize, m_chipSize);
    SetFloorUVs(r.get(), m_mapTextureId, ch);
    r->UsePerspective(1);
    r->Shift(D3DVECTOR(wx, 0.0f, wz));
    m_mapObject->Append(std::move(r));
}

void XMap::CreateWalls(int heightLevel, int mx, int mz, float wx, float wz) {
    BuildWallsIntoList(m_app, *m_mapObject, m_mapArray, m_mapSizeX, m_mapSizeZ,
                       m_chipSize, m_mapTextureId, heightLevel, mx, mz, wx, wz);
}

int XMap::ConvertMapItemToInt(uint8_t ch) const {
    return (ch >= '1' && ch <= '3') ? (ch - '0') : 0;
}

void XMap::CreateMapObject(XPac* pac, XEnemyList* enemyList,
                           XMapObjectList* mapObjList, XCrystalList* crystalList) {
    for (int z = 0; z < m_mapSizeZ; ++z) {
        for (int x = 0; x < m_mapSizeX; ++x) {
            float wx = (float)x * m_chipSize + m_chipSize * 0.5f - ((float)m_mapSizeX * m_chipSize) * 0.5f;
            float wz = (float)(m_mapSizeZ - z) * m_chipSize - m_chipSize * 0.5f - ((float)m_mapSizeZ * m_chipSize) * 0.5f;
            int idx = z * m_mapSizeX + x;
            uint8_t ch = m_mapArray[idx];
            if (ch == '.') continue;

            if (ch == '@') {
                if (pac) {
                    pac->SetWorldPos(JAXIS_X, wx);
                    pac->SetWorldPos(JAXIS_Z, wz);
                    pac->SetMapPos(x, z);
                }
                m_mapArray[idx] = '-';
                CreateFloor('-', wx, wz);
            } else if (ch == '$') {
                if (crystalList) {
                    XCrystal* c = crystalList->CreateCrystal();
                    if (c) {
                        c->SetWorldPos(JAXIS_X, wx);
                        c->SetWorldPos(JAXIS_Z, wz);
                    }
                }
                m_mapArray[idx] = '-';
                CreateFloor('-', wx, wz);
            } else if (ch >= 'A' && ch <= 'Z') {
                if (mapObjList) {
                    XMapObjectBase* obj = mapObjList->CreateMapObject(ch);
                    if (obj) {
                        obj->SetWorldPos(JAXIS_X, wx);
                        obj->SetWorldPos(JAXIS_Z, wz);
                    }
                }
                CreateFloor('-', wx, wz);
                if (ch == 'V') {
                    for (int dz = -1; dz <= 1; ++dz) {
                        for (int dx = -1; dx <= 1; ++dx) {
                            if (dx == 0 && dz == 0) continue;
                            int nx = x + dx, nz = z + dz;
                            if (!IsOutsideMap(nx, nz)) {
                                m_mapArray[nz * m_mapSizeX + nx] = 'Z';
                            }
                        }
                    }
                }
            } else if (ch >= 'a' && ch <= 'z') {
                if (enemyList) {
                    XEnemyBase* e = enemyList->CreateEnemy(ch);
                    if (e) {
                        e->SetWorldPos(JAXIS_X, wx);
                        e->SetWorldPos(JAXIS_Z, wz);
                        e->SetMapPos(x, z);
                    }
                }
                if (ch == 'd') m_ufoMapArray[idx] = ch;
                else m_enemyMapArray[idx] = ch;
                m_mapArray[idx] = '-';
                CreateFloor('-', wx, wz);
            } else if (ch == '-' || ch == '+' || ch == '!' || ch == '[' || ch == ']' ||
                       ch == '>' || ch == '<' || ch == '#' || ch == '=' || ch == '*') {
                CreateFloor(ch, wx, wz);
                if (ch == '!' && mapObjList) {
                    XMapObjectBase* obj = mapObjList->CreateMapObject('!');
                    if (obj) {
                        obj->SetWorldPos(JAXIS_X, wx);
                        obj->SetWorldPos(JAXIS_Z, wz);
                    }
                }
            } else if (ch >= '1' && ch <= '3') {
                int h = ch - '0';
                for (int lv = 1; lv <= h; ++lv) CreateWalls(lv, x, z, wx, wz);
                auto top = std::make_unique<JObject3D_Rect>(m_app, m_chipSize, m_chipSize);
                top->SetTexture(m_mapTextureId, 0.25f, 0.0f, 0.5f, 0.25f);
                top->UsePerspective(1);
                top->Shift(D3DVECTOR(wx, (float)h * m_chipSize, wz));
                m_mapObject->Append(std::move(top));
            }
        }
    }
}

void XMap::CreateBackground() {
    float bgW = (float)(m_mapSizeX + 4) * m_chipSize;
    float bgH = (float)(m_mapSizeZ + 4) * m_chipSize;
    m_background = std::make_unique<JObject3D_Rect>(m_app, bgW, bgH);
    m_background->ShiftWorldPos(JAXIS_Y, -100.0f);
    m_background->SetTexture(193, 0.0f, 0.0f, (float)(m_mapSizeX + 4), (float)(m_mapSizeZ + 4));
    m_background->UsePerspective(1);
    m_background->SetFilterState(JObject3D::FILTER_LINEAR);
}

bool XMap::IsOutsideMap(int x, int z) const {
    return x < 0 || x >= m_mapSizeX || z < 0 || z >= m_mapSizeZ;
}

bool XMap::IsBlocked_Pac(int x, int z) const {
    if (IsOutsideMap(x, z)) return true;
    int idx = z * m_mapSizeX + x;
    uint8_t t = m_mapArray[idx];
    uint8_t e = m_enemyMapArray[idx];
    if (t == '.' || (t >= 'A' && t <= 'Z') || (t >= '1' && t <= '3')) return true;
    if (e == 'x' || e == 'y') return true;
    return false;
}

bool XMap::IsBlocked_Fire(int x, int z) const {
    if (IsOutsideMap(x, z)) return true;
    uint8_t t = m_mapArray[z * m_mapSizeX + x];
    return (t >= 'A' && t <= 'Z') || (t >= '1' && t <= '3');
}

bool XMap::IsBlocked_Enemy(int x, int z) const {
    if (IsOutsideMap(x, z)) return true;
    int idx = z * m_mapSizeX + x;
    uint8_t t = m_mapArray[idx];
    uint8_t e = m_enemyMapArray[idx];
    if (t == '.' || t == '+' || (t >= 'A' && t <= 'Z') || (t >= '1' && t <= '3')) return true;
    if (e != '0') return true;
    return false;
}

bool XMap::IsBlocked_UFO(int x, int z) const {
    if (IsOutsideMap(x, z)) return true;
    int idx = z * m_mapSizeX + x;
    uint8_t t = m_mapArray[idx];
    uint8_t u = m_ufoMapArray[idx];
    if (t == '.' || t == 'P' || t == '3' || u != '0') return true;
    return false;
}

bool XMap::IsWarpZone(int x, int z) const {
    if (IsOutsideMap(x, z)) return false;
    return m_mapArray[z * m_mapSizeX + x] == '*';
}

bool XMap::IsArrow(int x, int z) const {
    if (IsOutsideMap(x, z)) return false;
    uint8_t t = m_mapArray[z * m_mapSizeX + x];
    return t == '[' || t == ']' || t == '<' || t == '>';
}

int XMap::GetArrowDirection(int x, int z) const {
    if (IsOutsideMap(x, z)) return -1;
    switch (m_mapArray[z * m_mapSizeX + x]) {
        case '[': return 0;
        case '>': return 1;
        case ']': return 2;
        case '<': return 3;
        default:  return -1;
    }
}

int XMap::ConvertPosXToMapX(float posX) const {
    return (int)((posX + ((float)m_mapSizeX * m_chipSize) * 0.5f) / m_chipSize);
}

int XMap::ConvertPosZToMapZ(float posZ) const {
    return (m_mapSizeZ - 1) - (int)((posZ + ((float)m_mapSizeZ * m_chipSize) * 0.5f) / m_chipSize);
}

void XMap::UpdateEnemyMap(int oldX, int oldZ, int newX, int newZ) {
    if (IsOutsideMap(oldX, oldZ) || IsOutsideMap(newX, newZ)) return;
    int o = oldZ * m_mapSizeX + oldX;
    int n = newZ * m_mapSizeX + newX;
    m_enemyMapArray[n] = m_enemyMapArray[o];
    m_enemyMapArray[o] = '0';
}

void XMap::ZeroEnemyMap(int x, int z) {
    if (IsOutsideMap(x, z)) return;
    m_enemyMapArray[z * m_mapSizeX + x] = '0';
}

void XMap::UpdateUFOMap(int oldX, int oldZ, int newX, int newZ) {
    if (IsOutsideMap(oldX, oldZ) || IsOutsideMap(newX, newZ)) return;
    int o = oldZ * m_mapSizeX + oldX;
    int n = newZ * m_mapSizeX + newX;
    m_ufoMapArray[n] = m_ufoMapArray[o];
    m_ufoMapArray[o] = '0';
}
