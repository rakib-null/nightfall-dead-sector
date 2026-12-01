#ifndef HORROR_FPS_TEXTURES_H
#define HORROR_FPS_TEXTURES_H

#include <GL/freeglut.h>
#include <cmath>
#include <cstdint>
#include <vector>

// Optional external image hook:
// Drop stb_image.h into this folder and compile with -DUSE_STB_IMAGE to override
// procedural textures with custom PNG/JPG files placed in assets/textures/.
#ifdef USE_STB_IMAGE
    #define STB_IMAGE_IMPLEMENTATION
    #include "stb_image.h"
#endif

namespace textures {

enum TextureId {
    TEX_FLOOR = 0,
    TEX_WALL,
    TEX_ZOMBIE_SKIN,
    TEX_GUNMETAL,
    TEX_CRATE,
    TEX_COUNT
};

class TextureManager {
public:
    TextureManager() {
        for (int i = 0; i < TEX_COUNT; ++i) {
            ids[i] = 0;
        }
    }

    void init() {
        glGenTextures(TEX_COUNT, ids);

        if (!tryLoadExternal(TEX_FLOOR, "assets/textures/floor.png")) {
            generateStoneFloor(ids[TEX_FLOOR]);
        }
        if (!tryLoadExternal(TEX_WALL, "assets/textures/wall.png")) {
            generateHorrorWall(ids[TEX_WALL]);
        }
        if (!tryLoadExternal(TEX_ZOMBIE_SKIN, "assets/textures/zombie.png")) {
            generateZombieSkin(ids[TEX_ZOMBIE_SKIN]);
        }
        if (!tryLoadExternal(TEX_GUNMETAL, "assets/textures/gunmetal.png")) {
            generateGunmetal(ids[TEX_GUNMETAL]);
        }
        if (!tryLoadExternal(TEX_CRATE, "assets/textures/crate.png")) {
            generateIndustrialCrate(ids[TEX_CRATE]);
        }
    }

    GLuint get(TextureId id) const {
        return ids[id];
    }

    void bind(TextureId id) const {
        glBindTexture(GL_TEXTURE_2D, ids[id]);
    }

private:
    GLuint ids[TEX_COUNT];

    static uint32_t hash2D(int x, int y, uint32_t seed) {
        uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                     static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    static float noise2D(int x, int y, uint32_t seed) {
        return static_cast<float>(hash2D(x, y, seed) & 0xFFFFu) / 65535.0f;
    }

    static uint8_t clampByte(float v) {
        if (v < 0.0f) return 0;
        if (v > 255.0f) return 255;
        return static_cast<uint8_t>(v);
    }

    static void uploadRGBA(GLuint texId, int size, const std::vector<uint8_t>& rgba) {
        glBindTexture(GL_TEXTURE_2D, texId);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, size, size, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    }

    bool tryLoadExternal(TextureId id, const char* path) {
#ifdef USE_STB_IMAGE
        int w = 0, h = 0, ch = 0;
        unsigned char* data = stbi_load(path, &w, &h, &ch, 4);
        if (!data) {
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, ids[id]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data);
        stbi_image_free(data);
        return true;
#else
        (void)id;
        (void)path;
        return false;
#endif
    }

    // 1. Grimy cracked stone slabs
    static void generateStoneFloor(GLuint texId) {
        const int S = 128;
        std::vector<uint8_t> img(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const int tileX = (x + ((y / 32) % 2) * 16) % 32;
                const int tileY = y % 32;
                const bool grout = (tileX <= 1 || tileY <= 1);
                const float grain = noise2D(x, y, 11) * 28.0f + noise2D(x / 4, y / 4, 29) * 32.0f;
                const float grime = std::sin(x * 0.09f) * std::cos(y * 0.08f) * 14.0f;

                float base = grout ? 24.0f : (58.0f + grain + grime);
                // Subtle dried blood / moss stain patches
                const float stain = noise2D(x / 16, y / 16, 77);
                float r = base * 0.94f;
                float g = base * 0.96f;
                float b = base * 0.92f;
                if (stain > 0.84f && !grout) {
                    r += 24.0f;
                    g -= 12.0f;
                    b -= 14.0f;
                }

                const size_t idx = static_cast<size_t>((y * S + x) * 4);
                img[idx + 0] = clampByte(r);
                img[idx + 1] = clampByte(g);
                img[idx + 2] = clampByte(b);
                img[idx + 3] = 255;
            }
        }
        uploadRGBA(texId, S, img);
    }

    // 2. Weathered horror concrete wall with grime streaks & cracks
    static void generateHorrorWall(GLuint texId) {
        const int S = 128;
        std::vector<uint8_t> img(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float coarse = noise2D(x / 8, y / 8, 101) * 36.0f;
                const float fine = noise2D(x, y, 211) * 22.0f;
                const float streak = noise2D(x / 2, 0, 307) * (1.0f - static_cast<float>(y) / S) * 32.0f;
                const bool seam = (y % 64 < 2) || (x % 64 < 2);

                float val = (seam ? 30.0f : 72.0f) + coarse + fine - streak;
                // Rust/blood drip near bottom
                const float drip = noise2D(x / 4, y / 16, 409);
                float r = val * 0.95f;
                float g = val * 0.93f;
                float b = val * 0.90f;
                if (y < 26 && drip > 0.65f) {
                    r *= 0.85f;
                    g *= 0.55f;
                    b *= 0.50f;
                }

                const size_t idx = static_cast<size_t>((y * S + x) * 4);
                img[idx + 0] = clampByte(r);
                img[idx + 1] = clampByte(g);
                img[idx + 2] = clampByte(b);
                img[idx + 3] = 255;
            }
        }
        uploadRGBA(texId, S, img);
    }

    // 3. Decayed blood-stained zombie skin
    static void generateZombieSkin(GLuint texId) {
        const int S = 128;
        std::vector<uint8_t> img(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float blotch = noise2D(x / 6, y / 6, 521);
                const float pores = noise2D(x, y, 613) * 26.0f;
                const float vein = std::fabs(std::sin(x * 0.16f + std::cos(y * 0.14f) * 2.2f));

                float r = 78.0f + pores + blotch * 22.0f;
                float g = 104.0f + pores + blotch * 34.0f;
                float b = 68.0f + pores * 0.8f;

                // Dark necrotic veins
                if (vein < 0.08f) {
                    r *= 0.55f;
                    g *= 0.65f;
                    b *= 0.55f;
                }
                // Blood splatters
                const float blood = noise2D(x / 10, y / 10, 733);
                if (blood > 0.76f) {
                    r = 148.0f + pores * 0.6f;
                    g = 22.0f;
                    b = 18.0f;
                }

                const size_t idx = static_cast<size_t>((y * S + x) * 4);
                img[idx + 0] = clampByte(r);
                img[idx + 1] = clampByte(g);
                img[idx + 2] = clampByte(b);
                img[idx + 3] = 255;
            }
        }
        uploadRGBA(texId, S, img);
    }

    // 4. Brushed metallic gunmetal
    static void generateGunmetal(GLuint texId) {
        const int S = 128;
        std::vector<uint8_t> img(S * S * 4);
        for (int y = 0; y < S; ++y) {
            const float rowBrush = noise2D(0, y, 811) * 24.0f;
            for (int x = 0; x < S; ++x) {
                const float micro = noise2D(x, y, 823) * 14.0f;
                const float sheen = std::sin(static_cast<float>(y) * 0.12f) * 10.0f;
                const float base = 74.0f + rowBrush + micro + sheen;

                const size_t idx = static_cast<size_t>((y * S + x) * 4);
                img[idx + 0] = clampByte(base * 0.94f);
                img[idx + 1] = clampByte(base * 0.98f);
                img[idx + 2] = clampByte(base * 1.06f);
                img[idx + 3] = 255;
            }
        }
        uploadRGBA(texId, S, img);
    }

    // 5. Rusted industrial crate / prop texture
    static void generateIndustrialCrate(GLuint texId) {
        const int S = 128;
        std::vector<uint8_t> img(S * S * 4);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const bool border = (x < 10 || x >= S - 10 || y < 10 || y >= S - 10);
                const bool diag = std::abs(x - y) < 6;
                const float grain = noise2D(x, y / 4, 919) * 28.0f;
                const float rust = noise2D(x / 8, y / 8, 977);

                float r = (border || diag) ? 84.0f : 110.0f;
                float g = (border || diag) ? 62.0f : 78.0f;
                float b = (border || diag) ? 44.0f : 50.0f;
                r += grain;
                g += grain * 0.7f;
                b += grain * 0.5f;

                if (rust > 0.72f) {
                    r += 34.0f;
                    g -= 12.0f;
                    b -= 16.0f;
                }

                const size_t idx = static_cast<size_t>((y * S + x) * 4);
                img[idx + 0] = clampByte(r);
                img[idx + 1] = clampByte(g);
                img[idx + 2] = clampByte(b);
                img[idx + 3] = 255;
            }
        }
        uploadRGBA(texId, S, img);
    }
};

} // namespace textures

#endif // HORROR_FPS_TEXTURES_H
