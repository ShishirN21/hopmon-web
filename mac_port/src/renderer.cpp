#include "renderer.h"
#include <algorithm>
#include <cstddef>
#include <cstdio>

JRenderer* g_renderer = nullptr;

#ifdef __EMSCRIPTEN__
namespace {

struct GLES2State {
    GLuint progMesh = 0;
    GLint m_mvp = -1, m_mv = -1;
    GLint m_lightDir = -1, m_globalAmb = -1, m_lightDiff = -1, m_lightSpec = -1;
    GLint m_matDiff = -1, m_matAmb = -1, m_matSpec = -1, m_matEmis = -1, m_matShin = -1;
    GLint m_aPos = -1, m_aNorm = -1;

    GLuint progUnlit = 0;
    GLint u_mvp = -1, u_useTex = -1, u_tex = -1;
    GLint u_aPos = -1, u_aColor = -1, u_aUV = -1;

    GLuint dynVBO = 0;
    GLuint dynIBO = 0;
    D3DMATRIX ortho2D;
    bool initialized = false;

    static GLuint CompileShader(GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::fprintf(stderr, "Shader compile error: %s\n", log);
        }
        return s;
    }

    static GLuint LinkProgram(const char* vsSrc, const char* fsSrc) {
        GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
        GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
        GLuint p = glCreateProgram();
        glAttachShader(p, vs);
        glAttachShader(p, fs);
        glLinkProgram(p);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[512];
            glGetProgramInfoLog(p, sizeof(log), nullptr, log);
            std::fprintf(stderr, "Program link error: %s\n", log);
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        return p;
    }

    void Init() {
        if (initialized) return;
        const char* meshVS = R"(
            attribute vec3 aPos;
            attribute vec3 aNorm;
            uniform mat4 uMVP;
            uniform mat4 uMV;
            varying vec3 vNormView;
            varying vec3 vPosView;
            void main() {
                vec4 pv = uMV * vec4(aPos, 1.0);
                vPosView = pv.xyz;
                vNormView = mat3(uMV) * aNorm;
                gl_Position = uMVP * vec4(aPos, 1.0);
            }
        )";
        const char* meshFS = R"(
            precision mediump float;
            varying vec3 vNormView;
            varying vec3 vPosView;
            uniform vec3 uLightDirView;
            uniform vec3 uGlobalAmbient;
            uniform vec3 uLightDiffuse;
            uniform vec3 uLightSpecular;
            uniform vec4 uMatDiffuse;
            uniform vec4 uMatAmbient;
            uniform vec4 uMatSpecular;
            uniform vec4 uMatEmissive;
            uniform float uMatShininess;
            void main() {
                vec3 N = normalize(vNormView);
                vec3 L = normalize(uLightDirView);
                float NdotL = max(dot(N, L), 0.0);
                vec3 col = uMatEmissive.rgb
                         + uGlobalAmbient * uMatAmbient.rgb
                         + NdotL * uLightDiffuse * uMatDiffuse.rgb;
                if (NdotL > 0.0 && uMatShininess > 0.0) {
                    vec3 V = normalize(-vPosView);
                    vec3 H = normalize(L + V);
                    float sp = pow(max(dot(N, H), 0.0), uMatShininess);
                    col += sp * uLightSpecular * uMatSpecular.rgb;
                }
                gl_FragColor = vec4(clamp(col, 0.0, 1.0), uMatDiffuse.a);
            }
        )";
        progMesh = LinkProgram(meshVS, meshFS);
        m_mvp = glGetUniformLocation(progMesh, "uMVP");
        m_mv = glGetUniformLocation(progMesh, "uMV");
        m_lightDir = glGetUniformLocation(progMesh, "uLightDirView");
        m_globalAmb = glGetUniformLocation(progMesh, "uGlobalAmbient");
        m_lightDiff = glGetUniformLocation(progMesh, "uLightDiffuse");
        m_lightSpec = glGetUniformLocation(progMesh, "uLightSpecular");
        m_matDiff = glGetUniformLocation(progMesh, "uMatDiffuse");
        m_matAmb = glGetUniformLocation(progMesh, "uMatAmbient");
        m_matSpec = glGetUniformLocation(progMesh, "uMatSpecular");
        m_matEmis = glGetUniformLocation(progMesh, "uMatEmissive");
        m_matShin = glGetUniformLocation(progMesh, "uMatShininess");
        m_aPos = glGetAttribLocation(progMesh, "aPos");
        m_aNorm = glGetAttribLocation(progMesh, "aNorm");

        const char* unlitVS = R"(
            attribute vec3 aPos;
            attribute vec4 aColor;
            attribute vec2 aUV;
            uniform mat4 uMVP;
            varying vec4 vColor;
            varying vec2 vUV;
            void main() {
                vColor = aColor;
                vUV = aUV;
                gl_Position = uMVP * vec4(aPos, 1.0);
            }
        )";
        const char* unlitFS = R"(
            precision mediump float;
            varying vec4 vColor;
            varying vec2 vUV;
            uniform int uUseTex;
            uniform sampler2D uTex;
            void main() {
                vec4 c = vColor;
                if (uUseTex != 0) {
                    c *= texture2D(uTex, vUV);
                }
                gl_FragColor = c;
            }
        )";
        progUnlit = LinkProgram(unlitVS, unlitFS);
        u_mvp = glGetUniformLocation(progUnlit, "uMVP");
        u_useTex = glGetUniformLocation(progUnlit, "uUseTex");
        u_tex = glGetUniformLocation(progUnlit, "uTex");
        u_aPos = glGetAttribLocation(progUnlit, "aPos");
        u_aColor = glGetAttribLocation(progUnlit, "aColor");
        u_aUV = glGetAttribLocation(progUnlit, "aUV");

        glGenBuffers(1, &dynVBO);
        glGenBuffers(1, &dynIBO);

        D3DUtil_SetIdentityMatrix(ortho2D);
        ortho2D.m[0][0] = 2.0f / 640.0f;
        ortho2D.m[1][1] = -2.0f / 480.0f;
        ortho2D.m[2][2] = 1.0f;
        ortho2D.m[3][0] = -1.0f;
        ortho2D.m[3][1] = 1.0f;
        ortho2D.m[3][3] = 1.0f;

        initialized = true;
    }

    void Shutdown() {
        if (!initialized) return;
        if (dynVBO) { glDeleteBuffers(1, &dynVBO); dynVBO = 0; }
        if (dynIBO) { glDeleteBuffers(1, &dynIBO); dynIBO = 0; }
        if (progMesh) { glDeleteProgram(progMesh); progMesh = 0; }
        if (progUnlit) { glDeleteProgram(progUnlit); progUnlit = 0; }
        initialized = false;
    }
};

static GLES2State g_es2;

static void DrawSpriteQuadES2(GLuint tex, float x1, float y1, float x2, float y2, float v1, float v2) {
    struct SpriteVert {
        float x, y, z;
        uint8_t r, g, b, a;
        float u, v;
    };
    SpriteVert verts[4] = {
        {x1, y1, 0.0f, 255, 255, 255, 255, 0.0f, v1},
        {x2, y1, 0.0f, 255, 255, 255, 255, 1.0f, v1},
        {x2, y2, 0.0f, 255, 255, 255, 255, 1.0f, v2},
        {x1, y2, 0.0f, 255, 255, 255, 255, 0.0f, v2},
    };
    static const uint16_t idx[6] = {0, 1, 2, 0, 2, 3};

    glUseProgram(g_es2.progUnlit);
    glUniformMatrix4fv(g_es2.u_mvp, 1, GL_FALSE, &g_es2.ortho2D.m[0][0]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(g_es2.u_tex, 0);
    glUniform1i(g_es2.u_useTex, 1);

    glBindBuffer(GL_ARRAY_BUFFER, g_es2.dynVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_es2.dynIBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STREAM_DRAW);

    glEnableVertexAttribArray(g_es2.u_aPos);
    glVertexAttribPointer(g_es2.u_aPos, 3, GL_FLOAT, GL_FALSE, sizeof(SpriteVert), (void*)offsetof(SpriteVert, x));
    glEnableVertexAttribArray(g_es2.u_aColor);
    glVertexAttribPointer(g_es2.u_aColor, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(SpriteVert), (void*)offsetof(SpriteVert, r));
    glEnableVertexAttribArray(g_es2.u_aUV);
    glVertexAttribPointer(g_es2.u_aUV, 2, GL_FLOAT, GL_FALSE, sizeof(SpriteVert), (void*)offsetof(SpriteVert, u));

    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, 0);

    glDisableVertexAttribArray(g_es2.u_aPos);
    glDisableVertexAttribArray(g_es2.u_aColor);
    glDisableVertexAttribArray(g_es2.u_aUV);
}

} // namespace
#endif

static GLuint UploadRGBA(const ImageRGBA& img, bool linear, bool repeat) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width, img.height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, img.pixels.data());
    return tex;
}

// ============================================================================
// JTextureManager
// ============================================================================

JTextureManager::~JTextureManager() {
    Clear();
}

void JTextureManager::LoadTexture(uint16_t resId, bool transparentBlack) {
    if (m_textures.count(resId)) return;
    ImageRGBA img;
    if (!LoadBMP_RGBA(resId, img, false, transparentBlack)) return;
    JTexture jt;
    jt.width = img.width;
    jt.height = img.height;
    // Textures use GL_REPEAT (for 193 scrolling/tiling) and GL_NEAREST default
    jt.glTex = UploadRGBA(img, false, true);
    m_textures[resId] = jt;
}

GLuint JTextureManager::GetTexture(uint16_t resId) const {
    auto it = m_textures.find(resId);
    return it != m_textures.end() ? it->second.glTex : 0;
}

void JTextureManager::Clear() {
    for (auto& kv : m_textures) {
        if (kv.second.glTex) glDeleteTextures(1, &kv.second.glTex);
    }
    m_textures.clear();
}

// ============================================================================
// JSurface & JSurfaceList
// ============================================================================

JSurface::JSurface(uint16_t resId, bool useColorKey)
    : m_resId(resId), m_useColorKey(useColorKey) {
    ImageRGBA img;
    if (LoadBMP_RGBA(resId, img, useColorKey, false)) {
        m_width = img.width;
        m_height = img.height;
        m_glTex = UploadRGBA(img, false, false);
    }
}

JSurface::~JSurface() {
    if (m_glTex) glDeleteTextures(1, &m_glTex);
}

JSurfaceList::~JSurfaceList() {
    DestroyAllSurfaces();
}

void JSurfaceList::CreateSurface(uint16_t resId, int useColorKey) {
    if (GetByResId(resId)) return;
    m_surfaces.push_back(std::make_unique<JSurface>(resId, useColorKey != 0));
}

void JSurfaceList::DestroySurface(uint16_t resId) {
    m_surfaces.erase(
        std::remove_if(m_surfaces.begin(), m_surfaces.end(),
                       [resId](const auto& s) { return s->GetResID() == resId; }),
        m_surfaces.end()
    );
}

void JSurfaceList::DestroyAllSurfaces() {
    m_surfaces.clear();
}

JSurface* JSurfaceList::GetByResId(uint16_t resId) const {
    for (const auto& s : m_surfaces) {
        if (s->GetResID() == resId) return s.get();
    }
    return nullptr;
}

// ============================================================================
// JSprite & JNumber
// ============================================================================

JSprite::JSprite(JSurfaceList* surfList, uint16_t resId, int numFrames)
    : m_numFrames(numFrames > 0 ? numFrames : 1) {
    m_surface = surfList ? surfList->GetByResId(resId) : nullptr;
    if (m_surface) {
        m_width = m_surface->GetWidth();
        m_height = m_surface->GetHeight() / m_numFrames;
    }
}

void JSprite::Draw() {
    if (!m_surface || !m_surface->GetGLTex() || m_width <= 0 || m_height <= 0) return;
    int dw = (m_drawWidth >= 0) ? m_drawWidth : m_width;
    int dh = (m_drawHeight >= 0) ? m_drawHeight : m_height;
    float x1 = (float)GetPosIntX();
    float y1 = (float)GetPosIntY();
    float x2 = x1 + (float)dw;
    float y2 = y1 + (float)dh;

    float v1 = (float)(m_currentFrame * m_height) / (float)m_surface->GetHeight();
    float v2 = (float)((m_currentFrame + 1) * m_height) / (float)m_surface->GetHeight();

#ifdef __EMSCRIPTEN__
    DrawSpriteQuadES2(m_surface->GetGLTex(), x1, y1, x2, y2, v1, v2);
#else
    glBindTexture(GL_TEXTURE_2D, m_surface->GetGLTex());
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, v1); glVertex2f(x1, y1);
    glTexCoord2f(1.0f, v1); glVertex2f(x2, y1);
    glTexCoord2f(1.0f, v2); glVertex2f(x2, y2);
    glTexCoord2f(0.0f, v2); glVertex2f(x1, y2);
    glEnd();
#endif
}

void JSprite::DrawScaleXY(float sx, float sy) {
    if (!m_surface || !m_surface->GetGLTex() || m_width <= 0 || m_height <= 0) return;
    int sw = Round((float)m_width * sx);
    int sh = Round((float)m_height * sy);
    float x1 = (float)(GetCenterIntX() - sw / 2);
    float y1 = (float)(GetCenterIntY() - sh / 2);
    float x2 = x1 + (float)sw;
    float y2 = y1 + (float)sh;

    float v1 = (float)(m_currentFrame * m_height) / (float)m_surface->GetHeight();
    float v2 = (float)((m_currentFrame + 1) * m_height) / (float)m_surface->GetHeight();

#ifdef __EMSCRIPTEN__
    DrawSpriteQuadES2(m_surface->GetGLTex(), x1, y1, x2, y2, v1, v2);
#else
    glBindTexture(GL_TEXTURE_2D, m_surface->GetGLTex());
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, v1); glVertex2f(x1, y1);
    glTexCoord2f(1.0f, v1); glVertex2f(x2, y1);
    glTexCoord2f(1.0f, v2); glVertex2f(x2, y2);
    glTexCoord2f(0.0f, v2); glVertex2f(x1, y2);
    glEnd();
#endif
}

JNumber::JNumber(JSurfaceList* surfList, uint16_t resId, int numFrames) {
    m_sprite = std::make_unique<JSprite>(surfList, resId, numFrames);
}

void JNumber::Draw() {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", m_number);
    int len = (int)std::strlen(buf);
    int x = m_posX;
    int dw = GetDigitWidth();

    if (m_numDigits > 0 && len < m_numDigits) {
        int zeros = m_numDigits - len;
        for (int i = 0; i < zeros; ++i) {
            if (m_displayZero) {
                m_sprite->SetCurrentFrame(0);
                m_sprite->SetPosition(x, m_posY);
                m_sprite->Draw();
            }
            x += dw;
        }
    }
    for (int i = 0; i < len; ++i) {
        if (m_numDigits <= 0 || (len - i) <= m_numDigits) {
            int digit = buf[i] - '0';
            if (digit < 0 || digit > 9) digit = 0;
            m_sprite->SetCurrentFrame(digit);
            m_sprite->SetPosition(x, m_posY);
            m_sprite->Draw();
            x += dw;
        }
    }
}

// ============================================================================
// JRenderer
// ============================================================================

bool JRenderer::Init(const char* title, int width, int height) {
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    m_window = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!m_window) return false;

    m_glCtx = SDL_GL_CreateContext(m_window);
    if (!m_glCtx) return false;
#ifndef __EMSCRIPTEN__
    SDL_GL_SetSwapInterval(1);
#endif

    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(m_window, &dw, &dh);
    OnResize(dw, dh);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CW); // Left-handed D3D7 winding match

#ifdef __EMSCRIPTEN__
    g_es2.Init();
#else
    glEnable(GL_NORMALIZE);

    // Ambient 0xff898989
    float globalAmb[4] = {0x89 / 255.0f, 0x89 / 255.0f, 0x89 / 255.0f, 1.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmb);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
#endif

    D3DUtil_SetIdentityMatrix(m_worldMatrix);
    g_renderer = this;
    return true;
}

void JRenderer::Shutdown() {
    m_textures.Clear();
#ifdef __EMSCRIPTEN__
    g_es2.Shutdown();
#endif
    if (m_glCtx) {
        SDL_GL_DeleteContext(m_glCtx);
        m_glCtx = nullptr;
    }
    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
    g_renderer = nullptr;
}

void JRenderer::OnResize(int winW, int winH) {
    if (winW <= 0 || winH <= 0) return;
    // Maintain 4:3 aspect ratio
    float targetAspect = 640.0f / 480.0f;
    float curAspect = (float)winW / (float)winH;
    if (curAspect > targetAspect) {
        m_vpH = winH;
        m_vpW = (int)(winH * targetAspect);
        m_vpX = (winW - m_vpW) / 2;
        m_vpY = 0;
    } else {
        m_vpW = winW;
        m_vpH = (int)(winW / targetAspect);
        m_vpX = 0;
        m_vpY = (winH - m_vpH) / 2;
    }
}

void JRenderer::ToggleFullscreen() {
    m_fullscreen = !m_fullscreen;
    SDL_SetWindowFullscreen(m_window, m_fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(m_window, &dw, &dh);
    OnResize(dw, dh);
}

void JRenderer::BeginFrame() {
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glViewport(m_vpX, m_vpY, m_vpW, m_vpH);
    glScissor(m_vpX, m_vpY, m_vpW, m_vpH);
    glEnable(GL_SCISSOR_TEST);

    // D3D7 clear color: 0x002d1d62
    glClearColor(0x2D / 255.0f, 0x1D / 255.0f, 0x62 / 255.0f, 1.0f);
#ifdef __EMSCRIPTEN__
    glClearDepthf(1.0f);
#else
    glClearDepth(1.0);
#endif
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CW);
    glDisable(GL_BLEND);

    D3DUtil_SetIdentityMatrix(m_worldMatrix);
#ifndef __EMSCRIPTEN__
    glEnable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(&m_projMatrix.m[0][0]);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(&m_viewMatrix.m[0][0]);
    ApplyDirectionalLight();
#endif
}

void JRenderer::EndFrame() {
    glDisable(GL_SCISSOR_TEST);
    SDL_GL_SwapWindow(m_window);
}

void JRenderer::SetProjectionMatrix(const D3DMATRIX& proj) {
    m_projMatrix = proj;
}

void JRenderer::SetViewMatrix(const D3DMATRIX& view) {
    m_viewMatrix = view;
#ifndef __EMSCRIPTEN__
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(&m_viewMatrix.m[0][0]);
    ApplyDirectionalLight();
#endif
}

void JRenderer::ApplyDirectionalLight() {
#ifndef __EMSCRIPTEN__
    // D3DUtil_InitLight(light, D3DLIGHT_DIRECTIONAL, 0.77f, 0.1f, 0.5f, -1.0f, 0.5f)
    // D3D light dir is (0.5, -1.0, 0.5); OpenGL directional GL_POSITION points toward light.
    float pos[4]  = {-0.5f, 1.0f, -0.5f, 0.0f};
    float diff[4] = {0.77f, 0.77f, 0.77f, 1.0f};
    float amb[4]  = {0.0f, 0.0f, 0.0f, 1.0f};
    float spec[4] = {0.1f, 0.1f, 0.1f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diff);
    glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spec);
#endif
}

void JRenderer::SetWorldMatrix(const D3DMATRIX& world) {
    m_worldMatrix = world;
#ifndef __EMSCRIPTEN__
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(&m_viewMatrix.m[0][0]);
    glMultMatrixf(&world.m[0][0]);
#endif
}

void JRenderer::ResetWorldMatrix() {
    D3DUtil_SetIdentityMatrix(m_worldMatrix);
#ifndef __EMSCRIPTEN__
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(&m_viewMatrix.m[0][0]);
#endif
}

void JRenderer::Begin2D() {
#ifdef __EMSCRIPTEN__
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
#else
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 640.0, 480.0, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
#endif
}

void JRenderer::End2D() {
#ifdef __EMSCRIPTEN__
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
#else
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
#endif
}

// ============================================================================
// JObject3DBase
// ============================================================================

JObject3DBase::JObject3DBase(XApplication* app) : m_app(app) {}

void JObject3DBase::SetWorldPos(JAXIS axis, float val) {
    if (axis == JAXIS_X) m_worldPos.x = val;
    else if (axis == JAXIS_Y) m_worldPos.y = val;
    else if (axis == JAXIS_Z) m_worldPos.z = val;
}

void JObject3DBase::ShiftWorldPos(JAXIS axis, float delta) {
    if (axis == JAXIS_X) m_worldPos.x += delta;
    else if (axis == JAXIS_Y) m_worldPos.y += delta;
    else if (axis == JAXIS_Z) m_worldPos.z += delta;
}

void JObject3DBase::ShiftWorldPos_OnGround() {
    D3DVECTOR minB, maxB;
    GetBox(minB, maxB);
    m_worldPos.y = -minB.y;
}

bool JObject3DBase::CheckCollisionRadius(const JObject3DBase* other) const {
    if (!other) return false;
    return D3DFindDistance(m_worldPos, other->m_worldPos) < (m_collisionRadius + other->m_collisionRadius);
}

void JObject3DBase::ScaleTo(float s) {
    if (m_scaledSize != 0.0f) ScaleBy(1.0f / m_scaledSize);
    ScaleBy(s);
}

void JObject3DBase::RotateTo(JAXIS axis, float angle) {
    float cur = 0.0f;
    if (axis == JAXIS_X) cur = m_rotatedAngleX;
    else if (axis == JAXIS_Y) cur = m_rotatedAngleY;
    else if (axis == JAXIS_Z) cur = m_rotatedAngleZ;
    RotateBy(axis, -cur);
    RotateBy(axis, angle);
}

void JObject3DBase::SetWorldTransform() {
    D3DMATRIX w;
    D3DUtil_SetTranslateMatrix(w, m_worldPos.x, m_worldPos.y, m_worldPos.z);
    g_renderer->SetWorldMatrix(w);
}

void JObject3DBase::ResetWorldTransform() {
    g_renderer->ResetWorldMatrix();
}

// ============================================================================
// JObject3DX
// ============================================================================

JObject3DX::JObject3DX(XApplication* app, uint16_t resId) : JObject3DBase(app) {
    if (resId != 0xFFFF) {
        XMeshData mesh;
        if (LoadXMesh(resId, mesh)) {
            m_frames.push_back(std::move(mesh));
        }
    }
}

void JObject3DX::AppendExtraFrame(uint16_t resId) {
    if (m_frames.size() >= 10) return;
    XMeshData mesh;
    if (LoadXMesh(resId, mesh)) {
        // Apply accumulated base transforms if needed?
        // Note: in Hopmon, AppendExtraFrame is always called BEFORE RotateBy/ScaleBy in constructors!
        m_frames.push_back(std::move(mesh));
    }
}

void JObject3DX::TransformAllFrames(const D3DMATRIX& mat, bool transformNormals) {
    for (auto& mesh : m_frames) {
        for (auto& v : mesh.triVerts) {
            D3DMath_VectorMatrixMultiply(v.pos, v.pos, mat);
            if (transformNormals) {
                D3DMath_NormalMatrixMultiply(v.norm, v.norm, mat);
            }
        }
    }
}

void JObject3DX::Shift(const D3DVECTOR& delta) {
    D3DMATRIX m;
    D3DUtil_SetTranslateMatrix(m, delta.x, delta.y, delta.z);
    TransformAllFrames(m, false);
}

void JObject3DX::ScaleBy(float s) {
    D3DMATRIX m;
    D3DUtil_SetScaleMatrix(m, s, s, s);
    TransformAllFrames(m, false);
    m_scaledSize *= s;
}

void JObject3DX::RotateBy(JAXIS axis, float angle) {
    D3DMATRIX m;
    if (axis == JAXIS_X) { D3DUtil_SetRotateXMatrix(m, angle); m_rotatedAngleX += angle; }
    else if (axis == JAXIS_Y) { D3DUtil_SetRotateYMatrix(m, angle); m_rotatedAngleY += angle; }
    else { D3DUtil_SetRotateZMatrix(m, angle); m_rotatedAngleZ += angle; }
    TransformAllFrames(m, true);
}

void JObject3DX::GetBox(D3DVECTOR& minBox, D3DVECTOR& maxBox) const {
    if (m_frames.empty() || m_frames[0].triVerts.empty()) {
        minBox = maxBox = {0, 0, 0};
        return;
    }
    const auto& verts = m_frames[0].triVerts;
    minBox = maxBox = verts[0].pos;
    for (const auto& v : verts) {
        minBox.x = std::min(minBox.x, v.pos.x);
        minBox.y = std::min(minBox.y, v.pos.y);
        minBox.z = std::min(minBox.z, v.pos.z);
        maxBox.x = std::max(maxBox.x, v.pos.x);
        maxBox.y = std::max(maxBox.y, v.pos.y);
        maxBox.z = std::max(maxBox.z, v.pos.z);
    }
}

void JObject3DX::Render() {
    if (m_currentFrame < 0 || m_currentFrame >= (int)m_frames.size()) return;
    const XMeshData& mesh = m_frames[m_currentFrame];
    if (mesh.triVerts.empty()) return;

    SetWorldTransform();
#ifdef __EMSCRIPTEN__
    D3DMATRIX mv = g_renderer->GetWorldMatrix() * g_renderer->GetViewMatrix();
    D3DMATRIX mvp = mv * g_renderer->GetProjMatrix();

    D3DVECTOR lightDirView;
    D3DMath_NormalMatrixMultiply(lightDirView, D3DVECTOR(-0.5f, 1.0f, -0.5f), g_renderer->GetViewMatrix());
    lightDirView = Normalize(lightDirView);

    glUseProgram(g_es2.progMesh);
    glUniformMatrix4fv(g_es2.m_mvp, 1, GL_FALSE, &mvp.m[0][0]);
    glUniformMatrix4fv(g_es2.m_mv, 1, GL_FALSE, &mv.m[0][0]);
    glUniform3f(g_es2.m_lightDir, lightDirView.x, lightDirView.y, lightDirView.z);
    glUniform3f(g_es2.m_globalAmb, 0x89 / 255.0f, 0x89 / 255.0f, 0x89 / 255.0f);
    glUniform3f(g_es2.m_lightDiff, 0.77f, 0.77f, 0.77f);
    glUniform3f(g_es2.m_lightSpec, 0.1f, 0.1f, 0.1f);

    const std::vector<XMeshVertex>* vertsPtr = &mesh.triVerts;
    std::vector<XMeshVertex> flatVerts;
    if (m_flatShade) {
        flatVerts = mesh.triVerts;
        size_t numTris = mesh.triMatIdx.size();
        for (size_t t = 0; t < numTris; ++t) {
            D3DVECTOR n = flatVerts[t * 3 + 2].norm;
            flatVerts[t * 3 + 0].norm = n;
            flatVerts[t * 3 + 1].norm = n;
        }
        vertsPtr = &flatVerts;
    }

    glBindBuffer(GL_ARRAY_BUFFER, g_es2.dynVBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertsPtr->size() * sizeof(XMeshVertex)), vertsPtr->data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(g_es2.m_aPos);
    glVertexAttribPointer(g_es2.m_aPos, 3, GL_FLOAT, GL_FALSE, sizeof(XMeshVertex), (void*)offsetof(XMeshVertex, pos));
    glEnableVertexAttribArray(g_es2.m_aNorm);
    glVertexAttribPointer(g_es2.m_aNorm, 3, GL_FLOAT, GL_FALSE, sizeof(XMeshVertex), (void*)offsetof(XMeshVertex, norm));

    auto drawPass = [&](bool alphaPass) {
        if (alphaPass) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        } else {
            glDisable(GL_BLEND);
        }
        size_t numTris = mesh.triMatIdx.size();
        size_t t = 0;
        int lastMat = -1;
        while (t < numTris) {
            int mid = mesh.triMatIdx[t];
            const XMaterial& mat = mesh.materials[mid];
            bool isAlpha = mat.diffuse[3] < 0.999f;
            if (isAlpha != alphaPass) {
                ++t;
                continue;
            }
            size_t runStart = t;
            while (t < numTris && mesh.triMatIdx[t] == mid) {
                ++t;
            }
            if (mid != lastMat) {
                glUniform4fv(g_es2.m_matDiff, 1, mat.diffuse);
                glUniform4fv(g_es2.m_matAmb, 1, mat.ambient);
                glUniform4fv(g_es2.m_matSpec, 1, mat.specular);
                glUniform4fv(g_es2.m_matEmis, 1, mat.emissive);
                glUniform1f(g_es2.m_matShin, std::min(mat.power, 128.0f));
                lastMat = mid;
            }
            glDrawArrays(GL_TRIANGLES, (GLint)(runStart * 3), (GLsizei)((t - runStart) * 3));
        }
    };

    drawPass(false);
    if (mesh.hasAlpha) drawPass(true);

    glDisableVertexAttribArray(g_es2.m_aPos);
    glDisableVertexAttribArray(g_es2.m_aNorm);
    glDisable(GL_BLEND);
#else
    glEnable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glShadeModel(m_flatShade ? GL_FLAT : GL_SMOOTH);

    auto drawPass = [&](bool alphaPass) {
        if (alphaPass) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        } else {
            glDisable(GL_BLEND);
        }
        int lastMat = -1;
        bool started = false;
        size_t numTris = mesh.triMatIdx.size();
        for (size_t t = 0; t < numTris; ++t) {
            int mid = mesh.triMatIdx[t];
            const XMaterial& mat = mesh.materials[mid];
            bool isAlpha = mat.diffuse[3] < 0.999f;
            if (isAlpha != alphaPass) continue;

            if (mid != lastMat) {
                if (started) { glEnd(); started = false; }
                glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, mat.diffuse);
                glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, mat.ambient);
                glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat.specular);
                glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, mat.emissive);
                glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, std::min(mat.power, 128.0f));
                lastMat = mid;
                glBegin(GL_TRIANGLES);
                started = true;
            }
            for (int k = 0; k < 3; ++k) {
                const XMeshVertex& v = mesh.triVerts[t * 3 + k];
                glNormal3f(v.norm.x, v.norm.y, v.norm.z);
                glVertex3f(v.pos.x, v.pos.y, v.pos.z);
            }
        }
        if (started) glEnd();
    };

    drawPass(false);
    if (mesh.hasAlpha) drawPass(true);

    glDisable(GL_BLEND);
    glShadeModel(GL_SMOOTH);
#endif
    ResetWorldTransform();
}

// ============================================================================
// JObject3D & Rect/Shadow/Particle
// ============================================================================

JObject3D::JObject3D(XApplication* app, int vertexCount, int indexCount)
    : JObject3DBase(app), m_vertices((size_t)vertexCount), m_indices((size_t)indexCount, 0) {
    SetColor(255, 255, 255, 255);
}

void JObject3D::SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (auto& v : m_vertices) { v.r = r; v.g = g; v.b = b; v.a = a; }
}

void JObject3D::SetAlpha(uint8_t a) {
    for (auto& v : m_vertices) { v.a = a; }
}

void JObject3D::SetAlphaFactor(float f) {
    int a = Round(f * 255.0f);
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    SetAlpha((uint8_t)a);
}

void JObject3D::Shift(const D3DVECTOR& delta) {
    for (auto& v : m_vertices) {
        v.x += delta.x; v.y += delta.y; v.z += delta.z;
    }
}

void JObject3D::ScaleBy(float s) {
    for (auto& v : m_vertices) {
        v.x *= s; v.y *= s; v.z *= s;
    }
    m_scaledSize *= s;
}

void JObject3D::RotateBy(JAXIS axis, float angle) {
    D3DMATRIX m;
    if (axis == JAXIS_X) { D3DUtil_SetRotateXMatrix(m, angle); m_rotatedAngleX += angle; }
    else if (axis == JAXIS_Y) { D3DUtil_SetRotateYMatrix(m, angle); m_rotatedAngleY += angle; }
    else { D3DUtil_SetRotateZMatrix(m, angle); m_rotatedAngleZ += angle; }
    for (auto& v : m_vertices) {
        D3DVECTOR p(v.x, v.y, v.z);
        D3DMath_VectorMatrixMultiply(p, p, m);
        v.x = p.x; v.y = p.y; v.z = p.z;
    }
}

void JObject3D::GetBox(D3DVECTOR& minBox, D3DVECTOR& maxBox) const {
    if (m_vertices.empty()) { minBox = maxBox = {0, 0, 0}; return; }
    minBox = maxBox = {m_vertices[0].x, m_vertices[0].y, m_vertices[0].z};
    for (const auto& v : m_vertices) {
        minBox.x = std::min(minBox.x, v.x);
        minBox.y = std::min(minBox.y, v.y);
        minBox.z = std::min(minBox.z, v.z);
        maxBox.x = std::max(maxBox.x, v.x);
        maxBox.y = std::max(maxBox.y, v.y);
        maxBox.z = std::max(maxBox.z, v.z);
    }
}

void JObject3D::DrawPrimitives() {
#ifndef __EMSCRIPTEN__
    glDisable(GL_LIGHTING);
#endif

    GLuint glTex = (m_textureResId != 0) ? g_renderer->Textures().GetTexture(m_textureResId) : 0;
    if (glTex != 0) {
#ifdef __EMSCRIPTEN__
        glActiveTexture(GL_TEXTURE0);
#else
        glEnable(GL_TEXTURE_2D);
#endif
        glBindTexture(GL_TEXTURE_2D, glTex);
        if (m_filterState == FILTER_POINT) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        } else if (m_filterState == FILTER_LINEAR) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
    } else {
#ifndef __EMSCRIPTEN__
        glDisable(GL_TEXTURE_2D);
#endif
    }

    if (m_alphaState == ALPHA_PARTICLE) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
    } else if (m_alphaState == ALPHA_SHADOW) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ZERO, GL_SRC_COLOR);
        glDepthMask(GL_FALSE);
    } else if (m_alphaState == ALPHA_TRANSPARENT) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
    } else {
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }

#ifdef __EMSCRIPTEN__
    if (!m_vertices.empty() && !m_indices.empty()) {
        D3DMATRIX mvp = (g_renderer->GetWorldMatrix() * g_renderer->GetViewMatrix()) * g_renderer->GetProjMatrix();
        glUseProgram(g_es2.progUnlit);
        glUniformMatrix4fv(g_es2.u_mvp, 1, GL_FALSE, &mvp.m[0][0]);
        glUniform1i(g_es2.u_tex, 0);
        glUniform1i(g_es2.u_useTex, glTex != 0 ? 1 : 0);

        glBindBuffer(GL_ARRAY_BUFFER, g_es2.dynVBO);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m_vertices.size() * sizeof(LVertex)), m_vertices.data(), GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_es2.dynIBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m_indices.size() * sizeof(uint16_t)), m_indices.data(), GL_STREAM_DRAW);

        glEnableVertexAttribArray(g_es2.u_aPos);
        glVertexAttribPointer(g_es2.u_aPos, 3, GL_FLOAT, GL_FALSE, sizeof(LVertex), (void*)offsetof(LVertex, x));
        glEnableVertexAttribArray(g_es2.u_aColor);
        glVertexAttribPointer(g_es2.u_aColor, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(LVertex), (void*)offsetof(LVertex, r));
        glEnableVertexAttribArray(g_es2.u_aUV);
        glVertexAttribPointer(g_es2.u_aUV, 2, GL_FLOAT, GL_FALSE, sizeof(LVertex), (void*)offsetof(LVertex, tu));

        glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_SHORT, 0);

        glDisableVertexAttribArray(g_es2.u_aPos);
        glDisableVertexAttribArray(g_es2.u_aColor);
        glDisableVertexAttribArray(g_es2.u_aUV);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
#else
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBegin(GL_TRIANGLES);
    for (size_t i = 0; i < m_indices.size(); ++i) {
        const LVertex& v = m_vertices[m_indices[i]];
        glColor4ub(v.r, v.g, v.b, v.a);
        glTexCoord2f(v.tu, v.tv);
        glVertex3f(v.x, v.y, v.z);
    }
    glEnd();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
#endif
}

void JObject3D::Render() {
    SetWorldTransform();
    DrawPrimitives();
    ResetWorldTransform();
}

JObject3D_Rect::JObject3D_Rect(XApplication* app, float width, float height)
    : JObject3D(app, 4, 6) {
    float hw = width * 0.5f;
    float hh = height * 0.5f;
    m_vertices[0].x = -hw; m_vertices[0].y = 0.0f; m_vertices[0].z =  hh;
    m_vertices[1].x =  hw; m_vertices[1].y = 0.0f; m_vertices[1].z =  hh;
    m_vertices[2].x = -hw; m_vertices[2].y = 0.0f; m_vertices[2].z = -hh;
    m_vertices[3].x =  hw; m_vertices[3].y = 0.0f; m_vertices[3].z = -hh;

    m_indices = {0, 1, 3, 0, 3, 2};
}

void JObject3D_Rect::SetTexture(uint16_t resId, float u1, float v1, float u2, float v2) {
    JObject3D::SetTexture(resId);
    float tu1 = u1 + 0.0001f;
    float tv1 = v1 + 0.0001f;
    float tu2 = u2 - 0.0001f;
    float tv2 = v2 - 0.0001f;
    m_vertices[0].tu = tu1; m_vertices[0].tv = tv1;
    m_vertices[1].tu = tu2; m_vertices[1].tv = tv1;
    m_vertices[2].tu = tu1; m_vertices[2].tv = tv2;
    m_vertices[3].tu = tu2; m_vertices[3].tv = tv2;
}

void JObject3D_Rect::Render2(const D3DMATRIX& viewMatrix) {
    D3DMATRIX invView;
    D3DMath_MatrixInvert(invView, viewMatrix);
    invView.m[3][0] = m_worldPos.x;
    invView.m[3][1] = m_worldPos.y;
    invView.m[3][2] = m_worldPos.z;
    g_renderer->SetWorldMatrix(invView);
    DrawPrimitives();
    ResetWorldTransform();
}

JObject3D_Shadow::JObject3D_Shadow(XApplication* app, float width, float height)
    : JObject3D_Rect(app, width, height) {
    UsePerspective(1);
    SetAlphaState(ALPHA_SHADOW);
    SetFilterState(FILTER_LINEAR);
}

JObject3D_Particle::JObject3D_Particle(XApplication* app, float width, float height)
    : JObject3D_Rect(app, width, height) {
    RotateBy(JAXIS_X, -1.5707964f);
    UsePerspective(0);
    SetAlphaState(ALPHA_PARTICLE);
    SetFilterState(FILTER_LINEAR);
}
