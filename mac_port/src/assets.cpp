#include "assets.h"
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

static bool DirExists(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string FindAssetsRoot() {
    static std::string cached;
    if (!cached.empty()) return cached;

    char* base = SDL_GetBasePath();
    std::vector<std::string> candidates;
    if (base) {
        std::string b(base);
        SDL_free(base);
        candidates.push_back(b + "../Resources/assets");
        candidates.push_back(b + "assets");
        candidates.push_back(b + "../assets");
    }
    candidates.push_back("/assets");
    candidates.push_back("assets");
    candidates.push_back("mac_port/assets");

    for (const auto& c : candidates) {
        if (DirExists(c)) {
            cached = c;
            return cached;
        }
    }
    cached = "assets";
    return cached;
}

std::string AssetPath(const std::string& rel) {
    return FindAssetsRoot() + "/" + rel;
}

static bool ReadFileBytes(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    std::streamsize sz = f.tellg();
    f.seekg(0, std::ios::beg);
    out.resize((size_t)sz);
    return f.read(reinterpret_cast<char*>(out.data()), sz).good();
}

static uint16_t U16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
static uint32_t U32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
static int32_t  I32(const uint8_t* p) { return int32_t(U32(p)); }

bool LoadBMP_RGBA(uint16_t resId, ImageRGBA& out, bool colorKeyTopLeft, bool transparentBlack) {
    char rel[64];
    std::snprintf(rel, sizeof(rel), "bmp/%u.bmp", resId);
    std::vector<uint8_t> data;
    if (!ReadFileBytes(AssetPath(rel), data) || data.size() < 54) return false;
    if (data[0] != 'B' || data[1] != 'M') return false;

    uint32_t bfOffBits = U32(&data[10]);
    uint32_t biSize    = U32(&data[14]);
    int32_t  w         = I32(&data[18]);
    int32_t  hRaw      = I32(&data[22]);
    uint16_t bpp       = U16(&data[28]);
    uint32_t clrUsed   = U32(&data[46]);

    bool topDown = (hRaw < 0);
    int h = topDown ? -hRaw : hRaw;
    if (w <= 0 || h <= 0) return false;

    out.width = w;
    out.height = h;
    out.pixels.assign((size_t)w * (size_t)h * 4, 255);

    const uint8_t* pal = &data[14 + biSize];
    if (bpp <= 8 && clrUsed == 0) clrUsed = (1u << bpp);

    int rowBytes = ((w * bpp + 31) / 32) * 4;
    const uint8_t* pix = &data[bfOffBits];

    for (int y = 0; y < h; ++y) {
        int srcY = topDown ? y : (h - 1 - y);
        const uint8_t* row = pix + (size_t)srcY * (size_t)rowBytes;
        for (int x = 0; x < w; ++x) {
            uint8_t r = 0, g = 0, b = 0;
            if (bpp == 24) {
                b = row[x * 3 + 0];
                g = row[x * 3 + 1];
                r = row[x * 3 + 2];
            } else if (bpp == 8) {
                uint8_t idx = row[x];
                b = pal[idx * 4 + 0];
                g = pal[idx * 4 + 1];
                r = pal[idx * 4 + 2];
            } else if (bpp == 4) {
                uint8_t byte = row[x / 2];
                uint8_t idx = (x % 2 == 0) ? ((byte >> 4) & 0x0F) : (byte & 0x0F);
                b = pal[idx * 4 + 0];
                g = pal[idx * 4 + 1];
                r = pal[idx * 4 + 2];
            } else if (bpp == 32) {
                b = row[x * 4 + 0];
                g = row[x * 4 + 1];
                r = row[x * 4 + 2];
            }
            size_t dst = ((size_t)y * (size_t)w + (size_t)x) * 4;
            out.pixels[dst + 0] = r;
            out.pixels[dst + 1] = g;
            out.pixels[dst + 2] = b;
            out.pixels[dst + 3] = 255;
        }
    }

    if (colorKeyTopLeft && !out.pixels.empty()) {
        uint8_t kr = out.pixels[0], kg = out.pixels[1], kb = out.pixels[2];
        for (size_t i = 0; i < out.pixels.size(); i += 4) {
            if (out.pixels[i] == kr && out.pixels[i + 1] == kg && out.pixels[i + 2] == kb) {
                out.pixels[i + 3] = 0;
            }
        }
    } else if (transparentBlack) {
        for (size_t i = 0; i < out.pixels.size(); i += 4) {
            if (out.pixels[i] == 0 && out.pixels[i + 1] == 0 && out.pixels[i + 2] == 0) {
                out.pixels[i + 3] = 0;
            }
        }
    }
    return true;
}

// Tokenizer for DirectX ASCII .x files
namespace {
struct XParser {
    const std::string& src;
    size_t pos = 0;

    void SkipWS() {
        while (pos < src.size()) {
            char c = src[pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',' || c == ';') {
                ++pos;
            } else if (c == '#' || (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/')) {
                while (pos < src.size() && src[pos] != '\n') ++pos;
            } else {
                break;
            }
        }
    }

    std::string NextToken() {
        SkipWS();
        if (pos >= src.size()) return "";
        char c = src[pos];
        if (c == '{' || c == '}') {
            ++pos;
            return std::string(1, c);
        }
        size_t start = pos;
        while (pos < src.size()) {
            c = src[pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
                c == ',' || c == ';' || c == '{' || c == '}') break;
            ++pos;
        }
        return src.substr(start, pos - start);
    }

    int NextInt() {
        std::string t = NextToken();
        return t.empty() ? 0 : std::atoi(t.c_str());
    }

    float NextFloat() {
        std::string t = NextToken();
        return t.empty() ? 0.0f : std::strtof(t.c_str(), nullptr);
    }

    void SkipBlock() {
        int depth = 1;
        while (pos < src.size() && depth > 0) {
            std::string t = NextToken();
            if (t.empty()) break;
            if (t == "{") ++depth;
            else if (t == "}") --depth;
        }
    }
};
} // namespace

bool LoadXMesh(uint16_t resId, XMeshData& out) {
    char rel[64];
    std::snprintf(rel, sizeof(rel), "x/%u.x", resId);
    std::ifstream f(AssetPath(rel));
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string txt = ss.str();

    // Skip "xof ..." header line
    size_t nl = txt.find('\n');
    XParser p{txt, nl == std::string::npos ? 0 : nl + 1};

    std::vector<D3DVECTOR> verts;
    std::vector<std::vector<int>> faces;
    std::vector<int> faceMat;
    std::vector<D3DVECTOR> norms;
    std::vector<std::vector<int>> faceNorms;

    while (true) {
        std::string tok = p.NextToken();
        if (tok.empty()) break;
        if (tok == "Header") {
            while (p.NextToken() != "{" && p.pos < txt.size()) {}
            p.SkipBlock();
        } else if (tok == "Mesh") {
            // Optional name before '{'
            std::string nxt = p.NextToken();
            if (nxt != "{") nxt = p.NextToken();

            int nVerts = p.NextInt();
            verts.resize(nVerts);
            for (int i = 0; i < nVerts; ++i) {
                verts[i].x = p.NextFloat();
                verts[i].y = p.NextFloat();
                verts[i].z = p.NextFloat();
            }
            int nFaces = p.NextInt();
            faces.resize(nFaces);
            for (int i = 0; i < nFaces; ++i) {
                int cnt = p.NextInt();
                faces[i].resize(cnt);
                for (int k = 0; k < cnt; ++k) faces[i][k] = p.NextInt();
            }

            // Read nested MeshMaterialList / MeshNormals until closing '}' of Mesh
            while (true) {
                std::string sub = p.NextToken();
                if (sub.empty() || sub == "}") break;
                if (sub == "MeshMaterialList") {
                    std::string b = p.NextToken();
                    if (b != "{") b = p.NextToken();
                    int nMats = p.NextInt();
                    int nIdx = p.NextInt();
                    faceMat.resize(nIdx);
                    for (int i = 0; i < nIdx; ++i) faceMat[i] = p.NextInt();
                    while (true) {
                        std::string mt = p.NextToken();
                        if (mt.empty() || mt == "}") break;
                        if (mt == "Material") {
                            std::string mb = p.NextToken();
                            if (mb != "{") mb = p.NextToken();
                            XMaterial mat;
                            mat.diffuse[0] = p.NextFloat();
                            mat.diffuse[1] = p.NextFloat();
                            mat.diffuse[2] = p.NextFloat();
                            mat.diffuse[3] = p.NextFloat();
                            if (mat.diffuse[3] < 0.999f) out.hasAlpha = true;
                            for (int c = 0; c < 4; ++c) mat.ambient[c] = mat.diffuse[c];
                            mat.power = p.NextFloat();
                            mat.specular[0] = p.NextFloat();
                            mat.specular[1] = p.NextFloat();
                            mat.specular[2] = p.NextFloat();
                            mat.specular[3] = 1.0f;
                            mat.emissive[0] = p.NextFloat();
                            mat.emissive[1] = p.NextFloat();
                            mat.emissive[2] = p.NextFloat();
                            mat.emissive[3] = 1.0f;
                            // Skip optional inner blocks (TextureFilename)
                            while (true) {
                                std::string e = p.NextToken();
                                if (e.empty() || e == "}") break;
                                if (e == "{") p.SkipBlock();
                            }
                            out.materials.push_back(mat);
                        } else if (mt == "{") {
                            p.SkipBlock();
                        }
                    }
                    (void)nMats;
                } else if (sub == "MeshNormals") {
                    std::string b = p.NextToken();
                    if (b != "{") b = p.NextToken();
                    int nNorms = p.NextInt();
                    norms.resize(nNorms);
                    for (int i = 0; i < nNorms; ++i) {
                        norms[i].x = p.NextFloat();
                        norms[i].y = p.NextFloat();
                        norms[i].z = p.NextFloat();
                    }
                    int nFN = p.NextInt();
                    faceNorms.resize(nFN);
                    for (int i = 0; i < nFN; ++i) {
                        int cnt = p.NextInt();
                        faceNorms[i].resize(cnt);
                        for (int k = 0; k < cnt; ++k) faceNorms[i][k] = p.NextInt();
                    }
                    while (true) {
                        std::string e = p.NextToken();
                        if (e.empty() || e == "}") break;
                        if (e == "{") p.SkipBlock();
                    }
                } else if (sub == "{") {
                    p.SkipBlock();
                }
            }
        } else if (tok == "{") {
            p.SkipBlock();
        }
    }

    if (out.materials.empty()) {
        out.materials.push_back(XMaterial{});
    }

    for (size_t fi = 0; fi < faces.size(); ++fi) {
        const auto& fverts = faces[fi];
        if (fverts.size() < 3) continue;
        int matId = (fi < faceMat.size()) ? faceMat[fi] : 0;
        if (matId < 0 || matId >= (int)out.materials.size()) matId = 0;

        bool hasFN = (fi < faceNorms.size() && faceNorms[fi].size() == fverts.size());
        D3DVECTOR fallbackNorm = {0, 1, 0};
        if (!hasFN) {
            D3DVECTOR e1 = verts[fverts[1]] - verts[fverts[0]];
            D3DVECTOR e2 = verts[fverts[2]] - verts[fverts[0]];
            fallbackNorm = Normalize(CrossProduct(e1, e2));
        }

        auto getVert = [&](size_t k) -> XMeshVertex {
            XMeshVertex mv;
            mv.pos = verts[fverts[k]];
            if (hasFN && faceNorms[fi][k] >= 0 && faceNorms[fi][k] < (int)norms.size()) {
                mv.norm = norms[faceNorms[fi][k]];
            } else {
                mv.norm = fallbackNorm;
            }
            return mv;
        };

        for (size_t k = 1; k + 1 < fverts.size(); ++k) {
            out.triVerts.push_back(getVert(0));
            out.triVerts.push_back(getVert(k));
            out.triVerts.push_back(getVert(k + 1));
            out.triMatIdx.push_back(matId);
        }
    }
    return !out.triVerts.empty();
}

std::vector<std::string> LoadMapLines(uint16_t resId) {
    char rel[64];
    std::snprintf(rel, sizeof(rel), "map/%u.txt", resId);
    std::ifstream f(AssetPath(rel));
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

bool LoadWAV_PCM(uint16_t resId, std::vector<uint8_t>& outSamples, int& outFreq, int& outChannels, int& outBits) {
    char rel[64];
    std::snprintf(rel, sizeof(rel), "wav/%u.wav", resId);
    SDL_AudioSpec spec{};
    uint8_t* wavBuf = nullptr;
    uint32_t wavLen = 0;
    if (!SDL_LoadWAV(AssetPath(rel).c_str(), &spec, &wavBuf, &wavLen)) {
        return false;
    }
    // Convert everything cleanly to 22050 Hz, 16-bit signed stereo PCM for mixing
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                          AUDIO_S16LSB, 2, 22050) < 0) {
        SDL_FreeWAV(wavBuf);
        return false;
    }
    outSamples.resize((size_t)wavLen * (size_t)cvt.len_mult);
    std::memcpy(outSamples.data(), wavBuf, wavLen);
    SDL_FreeWAV(wavBuf);
    cvt.buf = outSamples.data();
    cvt.len = (int)wavLen;
    if (SDL_ConvertAudio(&cvt) < 0) return false;
    outSamples.resize((size_t)cvt.len_cvt);
    outFreq = 22050;
    outChannels = 2;
    outBits = 16;
    return true;
}
