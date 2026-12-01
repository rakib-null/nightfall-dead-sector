#ifndef HORROR_FPS_LEVELS_H
#define HORROR_FPS_LEVELS_H

#include <GL/freeglut.h>
#include <cmath>
#include <string>
#include <vector>
#include "textures.h"

namespace levels {

struct PropBox {
    float x, y, z;       // Center X, Z; base Y
    float sx, sy, sz;    // Full width, height, depth
    float r, g, b;       // Tint
    textures::TextureId tex;
    bool isGravestone;   // Optional rounded/sloped top visual
    bool isHazard;       // Optional red/yellow bunker trim
};

struct LevelConfig {
    int id;                     // 1..5
    std::string name;
    std::string difficulty;
    std::string weaponName;
    float arenaHalfSize;        // Square arena [-H, +H]
    float fogColor[4];
    float fogDensity;
    float ambientLight[4];
    float diffuseLight[4];
    bool flickeringLight;       // Level 2 asylum overhead flicker
    bool bloodMoon;             // Level 4 crimson moon
    int zombieCount;
    float zombieSpeed;
    float zombieMaxHp;
    int zombieDamagePercent;    // 10, 15, 20, 25, 30
    std::vector<PropBox> props;
};

inline void drawTexturedBox(float sx, float sy, float sz, float tileScale) {
    const float hx = sx * 0.5f;
    const float hy = sy * 0.5f;
    const float hz = sz * 0.5f;
    const float ux = sx * tileScale;
    const float uy = sy * tileScale;
    const float uz = sz * tileScale;

    glBegin(GL_QUADS);
        // Front (+Z)
        glNormal3f(0.0f, 0.0f, 1.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(-hx, -hy,  hz);
        glTexCoord2f(ux,   0.0f); glVertex3f( hx, -hy,  hz);
        glTexCoord2f(ux,   uy);   glVertex3f( hx,  hy,  hz);
        glTexCoord2f(0.0f, uy);   glVertex3f(-hx,  hy,  hz);

        // Back (-Z)
        glNormal3f(0.0f, 0.0f, -1.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f( hx, -hy, -hz);
        glTexCoord2f(ux,   0.0f); glVertex3f(-hx, -hy, -hz);
        glTexCoord2f(ux,   uy);   glVertex3f(-hx,  hy, -hz);
        glTexCoord2f(0.0f, uy);   glVertex3f( hx,  hy, -hz);

        // Left (-X)
        glNormal3f(-1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(-hx, -hy, -hz);
        glTexCoord2f(uz,   0.0f); glVertex3f(-hx, -hy,  hz);
        glTexCoord2f(uz,   uy);   glVertex3f(-hx,  hy,  hz);
        glTexCoord2f(0.0f, uy);   glVertex3f(-hx,  hy, -hz);

        // Right (+X)
        glNormal3f(1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f( hx, -hy,  hz);
        glTexCoord2f(uz,   0.0f); glVertex3f( hx, -hy, -hz);
        glTexCoord2f(uz,   uy);   glVertex3f( hx,  hy, -hz);
        glTexCoord2f(0.0f, uy);   glVertex3f( hx,  hy,  hz);

        // Top (+Y)
        glNormal3f(0.0f, 1.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(-hx,  hy,  hz);
        glTexCoord2f(ux,   0.0f); glVertex3f( hx,  hy,  hz);
        glTexCoord2f(ux,   uz);   glVertex3f( hx,  hy, -hz);
        glTexCoord2f(0.0f, uz);   glVertex3f(-hx,  hy, -hz);
    glEnd();
}

class LevelManager {
public:
    LevelManager() {
        buildAllLevels();
    }

    const LevelConfig& getLevel(int index) const {
        if (index < 0) index = 0;
        if (index >= static_cast<int>(allLevels.size())) {
            index = static_cast<int>(allLevels.size()) - 1;
        }
        return allLevels[static_cast<size_t>(index)];
    }

    int count() const {
        return static_cast<int>(allLevels.size());
    }

    void applyEnvironment(const LevelConfig& lvl, float elapsedTime) const {
        glClearColor(lvl.fogColor[0], lvl.fogColor[1], lvl.fogColor[2], 1.0f);

        glEnable(GL_FOG);
        glFogi(GL_FOG_MODE, GL_EXP2);
        glFogfv(GL_FOG_COLOR, lvl.fogColor);
        glFogf(GL_FOG_DENSITY, lvl.fogDensity);
        glHint(GL_FOG_HINT, GL_NICEST);

        // Compute ambient/diffuse with optional Level 2 horror light flicker
        float flicker = 1.0f;
        if (lvl.flickeringLight) {
            const float wave = std::sin(elapsedTime * 19.0f) * std::sin(elapsedTime * 7.3f);
            flicker = (wave > 0.55f) ? 0.25f : 1.0f;
        }

        GLfloat amb[4] = {
            lvl.ambientLight[0] * (0.65f + 0.35f * flicker),
            lvl.ambientLight[1] * (0.65f + 0.35f * flicker),
            lvl.ambientLight[2] * (0.65f + 0.35f * flicker),
            1.0f
        };
        GLfloat diff[4] = {
            lvl.diffuseLight[0] * flicker,
            lvl.diffuseLight[1] * flicker,
            lvl.diffuseLight[2] * flicker,
            1.0f
        };
        GLfloat pos[4] = { 0.35f, 1.0f, 0.25f, 0.0f };

        glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, diff);
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
    }

    // Resolve horizontal circle-vs-arena & circle-vs-prop collisions
    void resolveCollision(const LevelConfig& lvl, float& x, float& z, float radius) const {
        const float limit = lvl.arenaHalfSize - radius - 0.35f;
        if (x < -limit) x = -limit;
        if (x >  limit) x =  limit;
        if (z < -limit) z = -limit;
        if (z >  limit) z =  limit;

        for (size_t i = 0; i < lvl.props.size(); ++i) {
            const PropBox& p = lvl.props[i];
            const float minX = p.x - p.sx * 0.5f - radius;
            const float maxX = p.x + p.sx * 0.5f + radius;
            const float minZ = p.z - p.sz * 0.5f - radius;
            const float maxZ = p.z + p.sz * 0.5f + radius;

            if (x > minX && x < maxX && z > minZ && z < maxZ) {
                const float dl = x - minX;
                const float dr = maxX - x;
                const float db = z - minZ;
                const float df = maxZ - z;
                float m = dl;
                if (dr < m) m = dr;
                if (db < m) m = db;
                if (df < m) m = df;

                if (m == dl)      x = minX;
                else if (m == dr) x = maxX;
                else if (m == db) z = minZ;
                else              z = maxZ;
            }
        }
    }

    bool pointHitsProp(const LevelConfig& lvl, float x, float y, float z, float pad) const {
        if (y <= 0.05f) return true;
        const float H = lvl.arenaHalfSize;
        if (std::fabs(x) >= H - pad || std::fabs(z) >= H - pad) {
            return true;
        }
        for (size_t i = 0; i < lvl.props.size(); ++i) {
            const PropBox& p = lvl.props[i];
            if (x >= p.x - p.sx * 0.5f - pad && x <= p.x + p.sx * 0.5f + pad &&
                z >= p.z - p.sz * 0.5f - pad && z <= p.z + p.sz * 0.5f + pad &&
                y >= p.y - pad && y <= p.y + p.sy + pad) {
                return true;
            }
        }
        return false;
    }

    void renderArena(const LevelConfig& lvl, const textures::TextureManager& texMgr) const {
        const float H = lvl.arenaHalfSize;
        const float wallH = 6.5f;

        glEnable(GL_TEXTURE_2D);

        // Floor (subdivided so spotlight & fog look smooth across the ground)
        texMgr.bind(textures::TEX_FLOOR);
        glColor3f(0.85f, 0.85f, 0.88f);
        const int segs = 24;
        const float step = (H * 2.0f) / static_cast<float>(segs);
        const float uvStep = 1.0f;
        glNormal3f(0.0f, 1.0f, 0.0f);
        for (int ix = 0; ix < segs; ++ix) {
            const float x0 = -H + ix * step;
            const float x1 = x0 + step;
            glBegin(GL_QUAD_STRIP);
            for (int iz = 0; iz <= segs; ++iz) {
                const float z0 = -H + iz * step;
                glTexCoord2f(ix * uvStep,       iz * uvStep); glVertex3f(x0, 0.0f, z0);
                glTexCoord2f((ix + 1) * uvStep, iz * uvStep); glVertex3f(x1, 0.0f, z0);
            }
            glEnd();
        }

        // Perimeter Walls
        texMgr.bind(textures::TEX_WALL);
        glColor3f(0.75f, 0.75f, 0.78f);
        const float wallTileU = H * 0.5f;
        const float wallTileV = 2.0f;
        glBegin(GL_QUADS);
            // North (-Z)
            glNormal3f(0.0f, 0.0f, 1.0f);
            glTexCoord2f(0.0f,      0.0f);      glVertex3f(-H, 0.0f,  -H);
            glTexCoord2f(wallTileU, 0.0f);      glVertex3f( H, 0.0f,  -H);
            glTexCoord2f(wallTileU, wallTileV); glVertex3f( H, wallH, -H);
            glTexCoord2f(0.0f,      wallTileV); glVertex3f(-H, wallH, -H);

            // South (+Z)
            glNormal3f(0.0f, 0.0f, -1.0f);
            glTexCoord2f(0.0f,      0.0f);      glVertex3f( H, 0.0f,   H);
            glTexCoord2f(wallTileU, 0.0f);      glVertex3f(-H, 0.0f,   H);
            glTexCoord2f(wallTileU, wallTileV); glVertex3f(-H, wallH,  H);
            glTexCoord2f(0.0f,      wallTileV); glVertex3f( H, wallH,  H);

            // West (-X)
            glNormal3f(1.0f, 0.0f, 0.0f);
            glTexCoord2f(0.0f,      0.0f);      glVertex3f(-H, 0.0f,   H);
            glTexCoord2f(wallTileU, 0.0f);      glVertex3f(-H, 0.0f,  -H);
            glTexCoord2f(wallTileU, wallTileV); glVertex3f(-H, wallH, -H);
            glTexCoord2f(0.0f,      wallTileV); glVertex3f(-H, wallH,  H);

            // East (+X)
            glNormal3f(-1.0f, 0.0f, 0.0f);
            glTexCoord2f(0.0f,      0.0f);      glVertex3f( H, 0.0f,  -H);
            glTexCoord2f(wallTileU, 0.0f);      glVertex3f( H, 0.0f,   H);
            glTexCoord2f(wallTileU, wallTileV); glVertex3f( H, wallH,  H);
            glTexCoord2f(0.0f,      wallTileV); glVertex3f( H, wallH, -H);
        glEnd();

        // Arena Props / Obstacles
        for (size_t i = 0; i < lvl.props.size(); ++i) {
            const PropBox& p = lvl.props[i];
            texMgr.bind(p.tex);
            glColor3f(p.r, p.g, p.b);
            glPushMatrix();
            glTranslatef(p.x, p.y + p.sy * 0.5f, p.z);
            drawTexturedBox(p.sx, p.sy, p.sz, 0.35f);

            if (p.isGravestone) {
                glTranslatef(0.0f, p.sy * 0.5f + 0.14f, 0.0f);
                drawTexturedBox(p.sx * 0.72f, 0.28f, p.sz * 0.85f, 0.35f);
            }
            if (p.isHazard) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.85f, 0.22f, 0.12f);
                glTranslatef(0.0f, p.sy * 0.38f, 0.0f);
                drawTexturedBox(p.sx + 0.04f, 0.18f, p.sz + 0.04f, 1.0f);
                glEnable(GL_TEXTURE_2D);
            }
            glPopMatrix();
        }

        glDisable(GL_TEXTURE_2D);

        // Level 4 Blood Moon overhead
        if (lvl.bloodMoon) {
            glPushAttrib(GL_ENABLE_BIT);
            glDisable(GL_LIGHTING);
            glDisable(GL_FOG);
            glPushMatrix();
            glTranslatef(-18.0f, 22.0f, -34.0f);
            glColor3f(0.92f, 0.12f, 0.10f);
            glutSolidSphere(4.2, 20, 20);
            glPopMatrix();
            glPopAttrib();
        }
    }

private:
    std::vector<LevelConfig> allLevels;

    static PropBox makeProp(float x, float z, float sx, float sy, float sz,
                            float r, float g, float b, textures::TextureId tex,
                            bool grave = false, bool hazard = false) {
        PropBox p;
        p.x = x; p.y = 0.0f; p.z = z;
        p.sx = sx; p.sy = sy; p.sz = sz;
        p.r = r; p.g = g; p.b = b;
        p.tex = tex;
        p.isGravestone = grave;
        p.isHazard = hazard;
        return p;
    }

    void buildAllLevels() {
        allLevels.clear();

        // LEVEL 1: Midnight Courtyard | Tactical Pistol
        {
            LevelConfig l;
            l.id = 1;
            l.name = "Midnight Courtyard";
            l.difficulty = "Easy";
            l.weaponName = "Tactical Pistol";
            l.arenaHalfSize = 24.0f;
            l.fogColor[0] = 0.05f; l.fogColor[1] = 0.08f; l.fogColor[2] = 0.14f; l.fogColor[3] = 1.0f;
            l.fogDensity = 0.042f;
            l.ambientLight[0] = 0.16f; l.ambientLight[1] = 0.20f; l.ambientLight[2] = 0.28f; l.ambientLight[3] = 1.0f;
            l.diffuseLight[0] = 0.34f; l.diffuseLight[1] = 0.40f; l.diffuseLight[2] = 0.55f; l.diffuseLight[3] = 1.0f;
            l.flickeringLight = false;
            l.bloodMoon = false;
            l.zombieCount = 7;
            l.zombieSpeed = 2.6f;
            l.zombieMaxHp = 60.0f;
            l.zombieDamagePercent = 10;

            // Courtyard pillars + gravestones
            l.props.push_back(makeProp(-8.0f, -8.0f, 1.6f, 4.6f, 1.6f, 0.72f, 0.76f, 0.84f, textures::TEX_WALL));
            l.props.push_back(makeProp( 8.0f, -8.0f, 1.6f, 4.6f, 1.6f, 0.72f, 0.76f, 0.84f, textures::TEX_WALL));
            l.props.push_back(makeProp(-8.0f,  8.0f, 1.6f, 4.6f, 1.6f, 0.72f, 0.76f, 0.84f, textures::TEX_WALL));
            l.props.push_back(makeProp( 8.0f,  8.0f, 1.6f, 4.6f, 1.6f, 0.72f, 0.76f, 0.84f, textures::TEX_WALL));

            l.props.push_back(makeProp(-14.0f, -4.0f, 1.1f, 1.7f, 0.45f, 0.68f, 0.72f, 0.78f, textures::TEX_WALL, true));
            l.props.push_back(makeProp(-14.0f,  4.0f, 1.1f, 1.6f, 0.45f, 0.68f, 0.72f, 0.78f, textures::TEX_WALL, true));
            l.props.push_back(makeProp( 14.0f, -4.0f, 1.1f, 1.8f, 0.45f, 0.68f, 0.72f, 0.78f, textures::TEX_WALL, true));
            l.props.push_back(makeProp( 14.0f,  4.0f, 1.1f, 1.6f, 0.45f, 0.68f, 0.72f, 0.78f, textures::TEX_WALL, true));
            l.props.push_back(makeProp(  0.0f,-13.0f, 2.6f, 2.2f, 1.2f,  0.65f, 0.70f, 0.76f, textures::TEX_WALL, true));
            allLevels.push_back(l);
        }

        // LEVEL 2: Infected Asylum | Assault Rifle
        {
            LevelConfig l;
            l.id = 2;
            l.name = "Infected Asylum";
            l.difficulty = "Intermediate";
            l.weaponName = "Assault Rifle";
            l.arenaHalfSize = 25.0f;
            l.fogColor[0] = 0.04f; l.fogColor[1] = 0.11f; l.fogColor[2] = 0.06f; l.fogColor[3] = 1.0f;
            l.fogDensity = 0.052f;
            l.ambientLight[0] = 0.14f; l.ambientLight[1] = 0.24f; l.ambientLight[2] = 0.16f; l.ambientLight[3] = 1.0f;
            l.diffuseLight[0] = 0.30f; l.diffuseLight[1] = 0.52f; l.diffuseLight[2] = 0.32f; l.diffuseLight[3] = 1.0f;
            l.flickeringLight = true;
            l.bloodMoon = false;
            l.zombieCount = 11;
            l.zombieSpeed = 3.2f;
            l.zombieMaxHp = 80.0f;
            l.zombieDamagePercent = 15;

            // Asylum columns & clinical partition walls
            const float xs[4] = { -11.0f, -4.5f, 4.5f, 11.0f };
            for (int i = 0; i < 4; ++i) {
                l.props.push_back(makeProp(xs[i], -10.0f, 1.4f, 6.0f, 1.4f, 0.65f, 0.78f, 0.68f, textures::TEX_WALL));
                l.props.push_back(makeProp(xs[i],  10.0f, 1.4f, 6.0f, 1.4f, 0.65f, 0.78f, 0.68f, textures::TEX_WALL));
            }
            l.props.push_back(makeProp(-12.0f, 0.0f, 1.2f, 3.2f, 7.0f, 0.62f, 0.72f, 0.62f, textures::TEX_WALL));
            l.props.push_back(makeProp( 12.0f, 0.0f, 1.2f, 3.2f, 7.0f, 0.62f, 0.72f, 0.62f, textures::TEX_WALL));
            allLevels.push_back(l);
        }

        // LEVEL 3: Rusted Warehouse | Heavy Minigun
        {
            LevelConfig l;
            l.id = 3;
            l.name = "Rusted Warehouse";
            l.difficulty = "Hard";
            l.weaponName = "Heavy Minigun";
            l.arenaHalfSize = 26.0f;
            l.fogColor[0] = 0.14f; l.fogColor[1] = 0.08f; l.fogColor[2] = 0.04f; l.fogColor[3] = 1.0f;
            l.fogDensity = 0.046f;
            l.ambientLight[0] = 0.24f; l.ambientLight[1] = 0.17f; l.ambientLight[2] = 0.11f; l.ambientLight[3] = 1.0f;
            l.diffuseLight[0] = 0.54f; l.diffuseLight[1] = 0.36f; l.diffuseLight[2] = 0.20f; l.diffuseLight[3] = 1.0f;
            l.flickeringLight = false;
            l.bloodMoon = false;
            l.zombieCount = 16;
            l.zombieSpeed = 3.6f;
            l.zombieMaxHp = 100.0f;
            l.zombieDamagePercent = 20;

            // Warehouse crate stacks
            l.props.push_back(makeProp(-9.0f, -9.0f, 3.0f, 2.6f, 3.0f, 0.92f, 0.78f, 0.65f, textures::TEX_CRATE));
            l.props.push_back(makeProp( 9.0f, -9.0f, 3.2f, 3.2f, 2.8f, 0.88f, 0.74f, 0.60f, textures::TEX_CRATE));
            l.props.push_back(makeProp(-9.0f,  9.0f, 2.8f, 2.4f, 3.2f, 0.90f, 0.76f, 0.62f, textures::TEX_CRATE));
            l.props.push_back(makeProp( 9.0f,  9.0f, 3.0f, 3.0f, 3.0f, 0.92f, 0.78f, 0.64f, textures::TEX_CRATE));
            l.props.push_back(makeProp( 0.0f,-14.0f, 5.2f, 2.8f, 2.6f, 0.86f, 0.70f, 0.56f, textures::TEX_CRATE));
            l.props.push_back(makeProp(-15.0f, 0.0f, 2.6f, 3.4f, 5.2f, 0.86f, 0.70f, 0.56f, textures::TEX_CRATE));
            l.props.push_back(makeProp( 15.0f, 0.0f, 2.6f, 2.8f, 5.2f, 0.86f, 0.70f, 0.56f, textures::TEX_CRATE));
            allLevels.push_back(l);
        }

        // LEVEL 4: Blood Moon Ruins | Sniper Rifle
        {
            LevelConfig l;
            l.id = 4;
            l.name = "Blood Moon Ruins";
            l.difficulty = "Professional";
            l.weaponName = "Sniper Rifle";
            l.arenaHalfSize = 30.0f;
            l.fogColor[0] = 0.16f; l.fogColor[1] = 0.03f; l.fogColor[2] = 0.04f; l.fogColor[3] = 1.0f;
            l.fogDensity = 0.035f;
            l.ambientLight[0] = 0.28f; l.ambientLight[1] = 0.11f; l.ambientLight[2] = 0.12f; l.ambientLight[3] = 1.0f;
            l.diffuseLight[0] = 0.62f; l.diffuseLight[1] = 0.22f; l.diffuseLight[2] = 0.22f; l.diffuseLight[3] = 1.0f;
            l.flickeringLight = false;
            l.bloodMoon = true;
            l.zombieCount = 12;
            l.zombieSpeed = 3.9f;
            l.zombieMaxHp = 135.0f;
            l.zombieDamagePercent = 25;

            // Ruined stone watchtowers & broken arches
            l.props.push_back(makeProp(-14.0f, -14.0f, 3.2f, 7.2f, 3.2f, 0.76f, 0.58f, 0.58f, textures::TEX_WALL));
            l.props.push_back(makeProp( 14.0f, -14.0f, 3.2f, 6.4f, 3.2f, 0.76f, 0.58f, 0.58f, textures::TEX_WALL));
            l.props.push_back(makeProp(-14.0f,  14.0f, 3.2f, 5.8f, 3.2f, 0.76f, 0.58f, 0.58f, textures::TEX_WALL));
            l.props.push_back(makeProp( 14.0f,  14.0f, 3.2f, 7.6f, 3.2f, 0.76f, 0.58f, 0.58f, textures::TEX_WALL));
            l.props.push_back(makeProp(  0.0f, -12.0f, 4.5f, 2.2f, 1.4f, 0.70f, 0.55f, 0.55f, textures::TEX_WALL));
            l.props.push_back(makeProp(  0.0f,  12.0f, 4.5f, 2.2f, 1.4f, 0.70f, 0.55f, 0.55f, textures::TEX_WALL));
            allLevels.push_back(l);
        }

        // LEVEL 5: Containment Bunker | RPG-7 Launcher
        {
            LevelConfig l;
            l.id = 5;
            l.name = "Containment Bunker";
            l.difficulty = "Extreme";
            l.weaponName = "RPG-7 Launcher";
            l.arenaHalfSize = 28.0f;
            l.fogColor[0] = 0.16f; l.fogColor[1] = 0.05f; l.fogColor[2] = 0.03f; l.fogColor[3] = 1.0f;
            l.fogDensity = 0.044f;
            l.ambientLight[0] = 0.28f; l.ambientLight[1] = 0.14f; l.ambientLight[2] = 0.10f; l.ambientLight[3] = 1.0f;
            l.diffuseLight[0] = 0.65f; l.diffuseLight[1] = 0.30f; l.diffuseLight[2] = 0.18f; l.diffuseLight[3] = 1.0f;
            l.flickeringLight = false;
            l.bloodMoon = false;
            l.zombieCount = 18;
            l.zombieSpeed = 4.2f;
            l.zombieMaxHp = 150.0f;
            l.zombieDamagePercent = 30;

            // Heavy blast walls with red hazard stripes
            l.props.push_back(makeProp(-10.0f, -9.0f, 6.2f, 3.4f, 1.6f, 0.60f, 0.56f, 0.54f, textures::TEX_WALL, false, true));
            l.props.push_back(makeProp( 10.0f, -9.0f, 6.2f, 3.4f, 1.6f, 0.60f, 0.56f, 0.54f, textures::TEX_WALL, false, true));
            l.props.push_back(makeProp(-10.0f,  9.0f, 6.2f, 3.4f, 1.6f, 0.60f, 0.56f, 0.54f, textures::TEX_WALL, false, true));
            l.props.push_back(makeProp( 10.0f,  9.0f, 6.2f, 3.4f, 1.6f, 0.60f, 0.56f, 0.54f, textures::TEX_WALL, false, true));
            l.props.push_back(makeProp(-17.0f,  0.0f, 2.2f, 4.8f, 2.2f, 0.64f, 0.58f, 0.55f, textures::TEX_WALL, false, true));
            l.props.push_back(makeProp( 17.0f,  0.0f, 2.2f, 4.8f, 2.2f, 0.64f, 0.58f, 0.55f, textures::TEX_WALL, false, true));
            allLevels.push_back(l);
        }
    }
};

} // namespace levels

#endif // HORROR_FPS_LEVELS_H
