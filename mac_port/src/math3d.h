#pragma once

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>

enum JAXIS {
    JAXIS_X = 0,
    JAXIS_Y = 1,
    JAXIS_Z = 2
};

struct D3DVECTOR {
    float x, y, z;
    D3DVECTOR() : x(0), y(0), z(0) {}
    D3DVECTOR(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    D3DVECTOR operator+(const D3DVECTOR& o) const { return {x + o.x, y + o.y, z + o.z}; }
    D3DVECTOR operator-(const D3DVECTOR& o) const { return {x - o.x, y - o.y, z - o.z}; }
    D3DVECTOR operator*(float s) const { return {x * s, y * s, z * s}; }
    D3DVECTOR& operator+=(const D3DVECTOR& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

struct D3DMATRIX {
    float m[4][4];
    D3DMATRIX() {
        std::memset(m, 0, sizeof(m));
        m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
    }
};

inline D3DMATRIX operator*(const D3DMATRIX& a, const D3DMATRIX& b) {
    D3DMATRIX out;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            out.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] +
                          a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
        }
    }
    return out;
}

inline void D3DUtil_SetIdentityMatrix(D3DMATRIX& mat) {
    std::memset(mat.m, 0, sizeof(mat.m));
    mat.m[0][0] = mat.m[1][1] = mat.m[2][2] = mat.m[3][3] = 1.0f;
}

inline void D3DUtil_SetScaleMatrix(D3DMATRIX& mat, float sx, float sy, float sz) {
    D3DUtil_SetIdentityMatrix(mat);
    mat.m[0][0] = sx;
    mat.m[1][1] = sy;
    mat.m[2][2] = sz;
}

inline void D3DUtil_SetTranslateMatrix(D3DMATRIX& mat, float tx, float ty, float tz) {
    D3DUtil_SetIdentityMatrix(mat);
    mat.m[3][0] = tx;
    mat.m[3][1] = ty;
    mat.m[3][2] = tz;
}

inline void D3DUtil_SetRotateXMatrix(D3DMATRIX& mat, float rads) {
    D3DUtil_SetIdentityMatrix(mat);
    float c = std::cosf(rads), s = std::sinf(rads);
    mat.m[1][1] = c;  mat.m[1][2] = s;
    mat.m[2][1] = -s; mat.m[2][2] = c;
}

inline void D3DUtil_SetRotateYMatrix(D3DMATRIX& mat, float rads) {
    D3DUtil_SetIdentityMatrix(mat);
    float c = std::cosf(rads), s = std::sinf(rads);
    mat.m[0][0] = c; mat.m[0][2] = -s;
    mat.m[2][0] = s; mat.m[2][2] = c;
}

inline void D3DUtil_SetRotateZMatrix(D3DMATRIX& mat, float rads) {
    D3DUtil_SetIdentityMatrix(mat);
    float c = std::cosf(rads), s = std::sinf(rads);
    mat.m[0][0] = c;  mat.m[0][1] = s;
    mat.m[1][0] = -s; mat.m[1][1] = c;
}

inline D3DVECTOR CrossProduct(const D3DVECTOR& a, const D3DVECTOR& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float DotProduct(const D3DVECTOR& a, const D3DVECTOR& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline D3DVECTOR Normalize(const D3DVECTOR& v) {
    float len = std::sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (len < 1e-8f) return {0, 0, 0};
    return {v.x / len, v.y / len, v.z / len};
}

// Left-handed D3D7 LookAt view matrix (row-vector convention)
inline void D3DUtil_SetViewMatrix(D3DMATRIX& mat, const D3DVECTOR& eye, const D3DVECTOR& at, const D3DVECTOR& up) {
    D3DVECTOR view = Normalize(at - eye);
    float dot = DotProduct(up, view);
    D3DVECTOR upVec = Normalize(up - view * dot);
    if (DotProduct(upVec, upVec) < 1e-6f) upVec = {0, 1, 0};
    D3DVECTOR right = CrossProduct(upVec, view);

    D3DUtil_SetIdentityMatrix(mat);
    mat.m[0][0] = right.x; mat.m[0][1] = upVec.x; mat.m[0][2] = view.x;
    mat.m[1][0] = right.y; mat.m[1][1] = upVec.y; mat.m[1][2] = view.y;
    mat.m[2][0] = right.z; mat.m[2][1] = upVec.z; mat.m[2][2] = view.z;
    mat.m[3][0] = -DotProduct(eye, right);
    mat.m[3][1] = -DotProduct(eye, upVec);
    mat.m[3][2] = -DotProduct(eye, view);
}

// Left-handed D3D7 projection matrix converted cleanly to OpenGL clip z in [-w, +w]
inline void D3DUtil_SetProjectionMatrix(D3DMATRIX& mat, float fov, float aspect, float zn, float zf) {
    std::memset(mat.m, 0, sizeof(mat.m));
    float h = std::cosf(fov * 0.5f) / std::sinf(fov * 0.5f);
    float w = aspect * h;
    mat.m[0][0] = w;
    mat.m[1][1] = h;
    mat.m[2][2] = (zf + zn) / (zf - zn);
    mat.m[2][3] = 1.0f;
    mat.m[3][2] = (-2.0f * zf * zn) / (zf - zn);
    mat.m[3][3] = 0.0f;
}

inline void D3DMath_VectorMatrixMultiply(D3DVECTOR& dest, const D3DVECTOR& src, const D3DMATRIX& mat) {
    float x = src.x * mat.m[0][0] + src.y * mat.m[1][0] + src.z * mat.m[2][0] + mat.m[3][0];
    float y = src.x * mat.m[0][1] + src.y * mat.m[1][1] + src.z * mat.m[2][1] + mat.m[3][1];
    float z = src.x * mat.m[0][2] + src.y * mat.m[1][2] + src.z * mat.m[2][2] + mat.m[3][2];
    float w = src.x * mat.m[0][3] + src.y * mat.m[1][3] + src.z * mat.m[2][3] + mat.m[3][3];
    if (std::fabsf(w) > 1e-8f) {
        dest.x = x / w;
        dest.y = y / w;
        dest.z = z / w;
    } else {
        dest = {x, y, z};
    }
}

inline void D3DMath_NormalMatrixMultiply(D3DVECTOR& dest, const D3DVECTOR& src, const D3DMATRIX& mat) {
    float x = src.x * mat.m[0][0] + src.y * mat.m[1][0] + src.z * mat.m[2][0];
    float y = src.x * mat.m[0][1] + src.y * mat.m[1][1] + src.z * mat.m[2][1];
    float z = src.x * mat.m[0][2] + src.y * mat.m[1][2] + src.z * mat.m[2][2];
    dest = {x, y, z};
}

inline bool D3DMath_MatrixInvert(D3DMATRIX& q, const D3DMATRIX& a) {
    // 4x4 matrix inverse
    float det = 0;
    const float* m = &a.m[0][0];
    float inv[16];
    inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (std::fabsf(det) < 1e-8f) return false;
    det = 1.0f / det;
    float* out = &q.m[0][0];
    for (int i = 0; i < 16; ++i) out[i] = inv[i] * det;
    return true;
}

inline float D3DFindDistance(const D3DVECTOR& a, const D3DVECTOR& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrtf(dx * dx + dy * dy + dz * dz);
}

inline int Round(float x) {
    return x >= 0.0f ? (int)(x + 0.5f) : (int)(x - 0.5f);
}

inline int Random(int maxVal) {
    if (maxVal <= 0) return 0;
    return std::rand() % maxVal;
}

inline D3DVECTOR GetVectorFromDir(int dir) {
    switch (dir) {
        case 0: return {0.0f, 0.0f, 1.0f};
        case 1: return {1.0f, 0.0f, 0.0f};
        case 2: return {0.0f, 0.0f, -1.0f};
        case 3: return {-1.0f, 0.0f, 0.0f};
        default: return {0.0f, 0.0f, 0.0f};
    }
}
