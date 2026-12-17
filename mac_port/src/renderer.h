#pragma once

#include "math3d.h"
#include "assets.h"
#include <SDL.h>
#ifdef __EMSCRIPTEN__
#include <GLES2/gl2.h>
#else
#include <OpenGL/gl.h>
#endif
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

class XApplication;

struct JTexture {
    GLuint glTex = 0;
    int width = 0;
    int height = 0;
};

class JTextureManager {
public:
    ~JTextureManager();
    void LoadTexture(uint16_t resId, bool transparentBlack);
    GLuint GetTexture(uint16_t resId) const;
    void Clear();
private:
    std::unordered_map<uint16_t, JTexture> m_textures;
};

class JSurface {
public:
    JSurface(uint16_t resId, bool useColorKey);
    ~JSurface();

    uint16_t GetResID() const { return m_resId; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    bool UseColorKey() const { return m_useColorKey; }
    GLuint GetGLTex() const { return m_glTex; }

private:
    uint16_t m_resId = 0;
    int m_width = 0;
    int m_height = 0;
    bool m_useColorKey = false;
    GLuint m_glTex = 0;
};

class JSurfaceList {
public:
    ~JSurfaceList();
    void CreateSurface(uint16_t resId, int useColorKey);
    void DestroySurface(uint16_t resId);
    void DestroyAllSurfaces();
    JSurface* GetByResId(uint16_t resId) const;
private:
    std::vector<std::unique_ptr<JSurface>> m_surfaces;
};

class JSprite {
public:
    JSprite(JSurfaceList* surfList, uint16_t resId, int numFrames);
    ~JSprite() = default;

    float GetPosX() const { return m_posX; }
    float GetPosY() const { return m_posY; }
    int GetPosIntX() const { return Round(m_posX); }
    int GetPosIntY() const { return Round(m_posY); }
    int GetCenterIntX() const { return GetPosIntX() + m_width / 2; }
    int GetCenterIntY() const { return GetPosIntY() + m_height / 2; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    int GetCurrentFrame() const { return m_currentFrame; }
    int GetNumFrames() const { return m_numFrames; }

    void SetPosition(int x, int y) { m_posX = (float)x; m_posY = (float)y; }
    void SetPosX(int x) { m_posX = (float)x; }
    void SetPosY(int y) { m_posY = (float)y; }
    void ShiftPosX(float dx) { m_posX += dx; }
    void ShiftPosY(float dy) { m_posY += dy; }
    void SetCenterPos(int cx, int cy) { m_posX = (float)(cx - m_width / 2); m_posY = (float)(cy - m_height / 2); }
    void SetCurrentFrame(int frame) { m_currentFrame = frame; }
    void IncrCurrentFrame() { if (m_numFrames > 0) m_currentFrame = (m_currentFrame + 1) % m_numFrames; }
    void SetDrawSize(int w, int h) { m_drawWidth = w; m_drawHeight = h; }

    void Draw();
    void DrawScale(float s) { DrawScaleXY(s, s); }
    void DrawScaleX(float sx) { DrawScaleXY(sx, 1.0f); }
    void DrawScaleY(float sy) { DrawScaleXY(1.0f, sy); }
    void DrawScaleXY(float sx, float sy);

private:
    JSurface* m_surface = nullptr;
    float m_posX = 0.0f;
    float m_posY = 0.0f;
    int m_width = 0;
    int m_height = 0;
    int m_drawWidth = -1;
    int m_drawHeight = -1;
    int m_currentFrame = 0;
    int m_numFrames = 1;
};

class JNumber {
public:
    JNumber(JSurfaceList* surfList, uint16_t resId, int numFrames);
    ~JNumber() = default;

    void SetPosition(int x, int y) { m_posX = x; m_posY = y; }
    void SetDisplayZero(int v) { m_displayZero = v; }
    void SetNumDigits(int n) { m_numDigits = n; }
    void SetNumber(int n) { m_number = n; }

    int GetPosX() const { return m_posX; }
    int GetPosY() const { return m_posY; }
    int GetDigitWidth() const { return m_sprite->GetWidth() / 3; }
    int GetWidth() const { return GetDigitWidth() * m_numDigits; }
    int GetHeight() const { return m_sprite->GetHeight(); }

    void Draw();

private:
    std::unique_ptr<JSprite> m_sprite;
    int m_posX = 0;
    int m_posY = 0;
    int m_displayZero = 1;
    int m_numDigits = 0;
    int m_number = 0;
};

// Global/Renderer state accessors used by 3D objects
class JRenderer {
public:
    bool Init(const char* title, int width, int height);
    void Shutdown();

    void OnResize(int winW, int winH);
    void ToggleFullscreen();

    void BeginFrame();
    void EndFrame();

    void SetProjectionMatrix(const D3DMATRIX& proj);
    void SetViewMatrix(const D3DMATRIX& view);
    const D3DMATRIX& GetViewMatrix() const { return m_viewMatrix; }
    void SetWorldMatrix(const D3DMATRIX& world);
    void ResetWorldMatrix();

    void Begin2D();
    void End2D();

    const D3DMATRIX& GetProjMatrix() const { return m_projMatrix; }
    const D3DMATRIX& GetWorldMatrix() const { return m_worldMatrix; }

    JTextureManager& Textures() { return m_textures; }
    SDL_Window* Window() const { return m_window; }
    int LogicalWidth() const { return 640; }
    int LogicalHeight() const { return 480; }

private:
    SDL_Window* m_window = nullptr;
    SDL_GLContext m_glCtx = nullptr;
    bool m_fullscreen = false;
    int m_vpX = 0, m_vpY = 0, m_vpW = 640, m_vpH = 480;
    D3DMATRIX m_projMatrix;
    D3DMATRIX m_viewMatrix;
    D3DMATRIX m_worldMatrix;
    JTextureManager m_textures;

    void ApplyDirectionalLight();
};

extern JRenderer* g_renderer;

// ============================================================================
// 3D Object Hierarchy (matching JObject3DBase, JObject3DX, JObject3D, etc.)
// ============================================================================

class JObject3DBase {
public:
    JObject3DBase(XApplication* app);
    virtual ~JObject3DBase() = default;

    void SetWorldPos(JAXIS axis, float val);
    void SetWorldPos(const D3DVECTOR& pos) { m_worldPos = pos; }
    void ShiftWorldPos(JAXIS axis, float delta);
    void ShiftWorldPos(const D3DVECTOR& delta) { m_worldPos += delta; }
    void ShiftWorldPos_OnGround();
    D3DVECTOR GetWorldPos() const { return m_worldPos; }
    void SetCollisionRadius(float r) { m_collisionRadius = r; }
    float GetCollisionRadius() const { return m_collisionRadius; }
    bool CheckCollisionRadius(const JObject3DBase* other) const;
    void ScaleTo(float s);
    void RotateTo(JAXIS axis, float angle);

    virtual void Shift(const D3DVECTOR& delta) = 0;
    virtual void ScaleBy(float s) = 0;
    virtual void RotateBy(JAXIS axis, float angle) = 0;
    virtual void GetBox(D3DVECTOR& minBox, D3DVECTOR& maxBox) const = 0;
    virtual void Render() = 0;

protected:
    XApplication* m_app = nullptr;
    D3DVECTOR m_worldPos;
    float m_collisionRadius = 0.0f;
    float m_rotatedAngleX = 0.0f;
    float m_rotatedAngleY = 0.0f;
    float m_rotatedAngleZ = 0.0f;
    float m_scaledSize = 1.0f;

    void SetWorldTransform();
    void ResetWorldTransform();
};

class JObject3DX : public JObject3DBase {
public:
    JObject3DX(XApplication* app, uint16_t resId);
    ~JObject3DX() override = default;

    void AppendExtraFrame(uint16_t resId);
    void SetCurrentFrame(int frame) { m_currentFrame = frame; }
    void SetFlatShade(int flat) { m_flatShade = flat; }

    void Shift(const D3DVECTOR& delta) override;
    void ScaleBy(float s) override;
    void RotateBy(JAXIS axis, float angle) override;
    void GetBox(D3DVECTOR& minBox, D3DVECTOR& maxBox) const override;
    void Render() override;

private:
    int m_currentFrame = 0;
    int m_flatShade = 0;
    std::vector<XMeshData> m_frames;

    void TransformAllFrames(const D3DMATRIX& mat, bool transformNormals);
};

class JObject3D : public JObject3DBase {
public:
    enum FILTER_STATE {
        FILTER_NONE = 0,
        FILTER_POINT = 1,
        FILTER_LINEAR = 2
    };
    enum ALPHA_STATE {
        ALPHA_NONE = 0,
        ALPHA_PARTICLE = 1,
        ALPHA_SHADOW = 2,
        ALPHA_TRANSPARENT = 3
    };

    struct LVertex {
        float x = 0, y = 0, z = 0;
        uint8_t r = 255, g = 255, b = 255, a = 255;
        float tu = 0, tv = 0;
    };

    JObject3D(XApplication* app, int vertexCount, int indexCount);
    ~JObject3D() override = default;

    void Shift(const D3DVECTOR& delta) override;
    void ScaleBy(float s) override;
    void RotateBy(JAXIS axis, float angle) override;
    void GetBox(D3DVECTOR& minBox, D3DVECTOR& maxBox) const override;
    void Render() override;

    void SetTexture(uint16_t resId) { m_textureResId = resId; }
    void SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void SetAlpha(uint8_t a);
    void SetAlphaFactor(float f);
    int GetVertexCount() const { return (int)m_vertices.size(); }
    LVertex& Vertex(int i) { return m_vertices[i]; }
    const LVertex& Vertex(int i) const { return m_vertices[i]; }
    int GetIndexCount() const { return (int)m_indices.size(); }
    void SetIndexAt(int i, uint16_t val) { m_indices[i] = val; }

    void UsePerspective(int v) { m_usePerspective = v; }
    void SetAlphaState(ALPHA_STATE s) { m_alphaState = s; }
    void SetFilterState(FILTER_STATE s) { m_filterState = s; }

protected:
    std::vector<LVertex> m_vertices;
    std::vector<uint16_t> m_indices;
    uint16_t m_textureResId = 0;
    int m_usePerspective = 0;
    ALPHA_STATE m_alphaState = ALPHA_NONE;
    FILTER_STATE m_filterState = FILTER_NONE;

    void DrawPrimitives();
};

class JObject3D_Rect : public JObject3D {
public:
    JObject3D_Rect(XApplication* app, float width, float height);
    void SetTexture(uint16_t resId, float u1, float v1, float u2, float v2);
    void Render2(const D3DMATRIX& viewMatrix);
};

class JObject3D_Shadow : public JObject3D_Rect {
public:
    JObject3D_Shadow(XApplication* app, float width, float height);
};

class JObject3D_Particle : public JObject3D_Rect {
public:
    JObject3D_Particle(XApplication* app, float width, float height);
};

class JObject3DList {
public:
    void Append(std::unique_ptr<JObject3DBase> obj) { m_list.push_back(std::move(obj)); }
    void Empty() { m_list.clear(); }
    void RotateAll(JAXIS axis, float angle) {
        for (auto& o : m_list) if (o) o->RotateBy(axis, angle);
    }
    void Render() {
        for (auto& o : m_list) if (o) o->Render();
    }
private:
    std::vector<std::unique_ptr<JObject3DBase>> m_list;
};
