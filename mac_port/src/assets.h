#pragma once

#include "math3d.h"
#include <cstdint>
#include <string>
#include <vector>

struct ImageRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // RGBA8888, top-to-bottom
};

struct XMaterial {
    float diffuse[4]  = {1, 1, 1, 1};
    float ambient[4]  = {1, 1, 1, 1};
    float specular[4] = {0, 0, 0, 1};
    float emissive[4] = {0, 0, 0, 1};
    float power = 0.0f;
};

struct XMeshVertex {
    D3DVECTOR pos;
    D3DVECTOR norm;
};

struct XMeshData {
    std::vector<XMaterial> materials;
    // Per triangle: 3 vertices + material index
    std::vector<XMeshVertex> triVerts; // size = numTris * 3
    std::vector<int> triMatIdx;        // size = numTris
    bool hasAlpha = false;
};

std::string FindAssetsRoot();
std::string AssetPath(const std::string& rel);

bool LoadBMP_RGBA(uint16_t resId, ImageRGBA& out, bool colorKeyTopLeft, bool transparentBlack);
bool LoadXMesh(uint16_t resId, XMeshData& out);
std::vector<std::string> LoadMapLines(uint16_t resId);
bool LoadWAV_PCM(uint16_t resId, std::vector<uint8_t>& outSamples, int& outFreq, int& outChannels, int& outBits);
