#include <GL/freeglut.h>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "audio.h"
#include "textures.h"
#include "levels.h"
#include "weapons.h"
#include "zombies.h"

namespace {

const float PI = 3.14159265f;
const float DEG_TO_RAD = PI / 180.0f;

enum GameState {
    STATE_PLAYING = 0,
    STATE_GAME_OVER,
    STATE_VICTORY
};

struct GameApp {
    int winWidth;
    int winHeight;
    bool keys[256];
    bool leftMouseDown;
    bool ignoreNextWarp;

    // Player FPP state
    float playerX;
    float playerY;
    float playerZ;
    float yawDeg;
    float pitchDeg;
    int playerHp;
    int chancesLeft;
    bool flashlightOn;

    // Level & scoring state
    int currentLevelIdx; // 0..4
    int score;
    int headshots;
    GameState state;

    // Visual feedback timers
    float damageFlashTimer;
    float hitmarkerTimer;
    bool hitmarkerHeadshot;
    float bannerTimer;
    std::string bannerTitle;
    std::string bannerSubtitle;

    // Timing / FPS
    int lastFrameMs;
    int fpsTimerMs;
    int frameCount;
    float currentFps;
    float elapsedSeconds;

    // Subsystems
    audio::SoundEngine sound;
    textures::TextureManager texMgr;
    levels::LevelManager levelMgr;
    weapons::WeaponSystem weaponSys;
    zombies::ZombieManager zombieMgr;

    GameApp()
        : winWidth(1280),
          winHeight(760),
          leftMouseDown(false),
          ignoreNextWarp(false),
          playerX(0.0f),
          playerY(1.75f),
          playerZ(16.0f),
          yawDeg(0.0f),
          pitchDeg(0.0f),
          playerHp(100),
          chancesLeft(3),
          flashlightOn(true),
          currentLevelIdx(0),
          score(0),
          headshots(0),
          state(STATE_PLAYING),
          damageFlashTimer(0.0f),
          hitmarkerTimer(0.0f),
          hitmarkerHeadshot(false),
          bannerTimer(0.0f),
          lastFrameMs(0),
          fpsTimerMs(0),
          frameCount(0),
          currentFps(60.0f),
          elapsedSeconds(0.0f) {
        for (int i = 0; i < 256; ++i) {
            keys[i] = false;
        }
    }
};

GameApp g;

void getCameraForward(float& fx, float& fy, float& fz) {
    const float yawRad = g.yawDeg * DEG_TO_RAD;
    const float pitchRad = g.pitchDeg * DEG_TO_RAD;
    fx = std::sin(yawRad) * std::cos(pitchRad);
    fy = std::sin(pitchRad);
    fz = -std::cos(yawRad) * std::cos(pitchRad);
}

void showBanner(const std::string& title, const std::string& subtitle, float duration) {
    g.bannerTitle = title;
    g.bannerSubtitle = subtitle;
    g.bannerTimer = duration;
}

void loadLevel(int levelIdx, bool resetChances, const std::string& customBanner = "") {
    if (levelIdx < 0) levelIdx = 0;
    if (levelIdx >= g.levelMgr.count()) levelIdx = g.levelMgr.count() - 1;

    g.currentLevelIdx = levelIdx;
    const levels::LevelConfig& lvl = g.levelMgr.getLevel(g.currentLevelIdx);

    g.playerX = 0.0f;
    g.playerY = 1.75f;
    g.playerZ = lvl.arenaHalfSize - 5.5f;
    g.yawDeg = 0.0f;
    g.pitchDeg = 0.0f;
    g.playerHp = 100;
    if (resetChances) {
        g.chancesLeft = 3;
    }
    g.state = STATE_PLAYING;
    g.damageFlashTimer = 0.0f;

    g.weaponSys.setWeapon(static_cast<weapons::WeaponType>(g.currentLevelIdx));
    g.zombieMgr.spawnForLevel(lvl, g.playerX, g.playerZ);

    if (!customBanner.empty()) {
        showBanner(customBanner, "Weapon: " + lvl.weaponName + "  |  Chances Left: " + std::to_string(g.chancesLeft), 2.8f);
    } else {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "LEVEL %d: %s (%s)", lvl.id, lvl.name.c_str(), lvl.difficulty.c_str());
        showBanner(buf, "Weapon: " + lvl.weaponName + "  |  Zombie Damage: " + std::to_string(lvl.zombieDamagePercent) + "%", 3.0f);
    }
}

void restartFullGame() {
    g.score = 0;
    g.headshots = 0;
    g.flashlightOn = true;
    loadLevel(0, true);
}

void fireCurrentWeapon() {
    if (g.state != STATE_PLAYING || !g.weaponSys.canFire()) {
        return;
    }

    g.weaponSys.triggerFire(g.sound);

    float fx = 0.0f, fy = 0.0f, fz = -1.0f;
    getCameraForward(fx, fy, fz);

    const weapons::WeaponStats st = g.weaponSys.getStats();

    if (st.type == weapons::WEAPON_RPG7) {
        g.weaponSys.spawnRocket(g.playerX, g.playerY, g.playerZ, fx, fy, fz);
        return;
    }

    // Hitscan Ray-Sphere intersection (with 2x headshot multiplier)
    const zombies::RayHitResult hit = g.zombieMgr.raycastHit(g.playerX, g.playerY, g.playerZ, fx, fy, fz);
    if (hit.hit) {
        const float dmg = hit.headshot ? (st.damage * 2.0f) : st.damage;
        const bool killed = g.zombieMgr.applyDamage(hit.zombieIndex, dmg);
        g.sound.play(audio::SFX_ZOMBIE_HIT);
        g.hitmarkerTimer = 0.22f;
        g.hitmarkerHeadshot = hit.headshot;

        if (killed) {
            g.score += hit.headshot ? 200 : 100;
            if (hit.headshot) {
                ++g.headshots;
            }
        }
    }
}

void updateRockets(float dt, const levels::LevelConfig& lvl) {
    std::vector<weapons::RocketProjectile>& rockets = g.weaponSys.getRockets();
    for (size_t i = 0; i < rockets.size(); ++i) {
        weapons::RocketProjectile& r = rockets[i];
        if (!r.active) continue;

        r.x += r.vx * dt;
        r.y += r.vy * dt;
        r.z += r.vz * dt;
        r.life -= dt;

        // Add glowing smoke/flame trail particle
        weapons::RocketProjectile::TrailDot dot;
        dot.x = r.x; dot.y = r.y; dot.z = r.z; dot.age = 0.0f;
        r.trail.push_back(dot);
        for (size_t t = 0; t < r.trail.size(); ++t) {
            r.trail[t].age += dt;
        }
        if (r.trail.size() > 28) {
            r.trail.erase(r.trail.begin());
        }

        const bool hitWorld = g.levelMgr.pointHitsProp(lvl, r.x, r.y, r.z, 0.28f);
        const bool hitZombie = g.zombieMgr.checkSphereHitAny(r.x, r.y, r.z, 0.45f);

        if (hitWorld || hitZombie || r.life <= 0.0f) {
            r.active = false;
            g.weaponSys.spawnExplosion(r.x, r.y, r.z, g.sound);
            const int kills = g.zombieMgr.applySplashDamage(r.x, r.y, r.z, 7.5f, 185.0f);
            if (kills > 0) {
                g.score += kills * 150;
                g.hitmarkerTimer = 0.30f;
                g.hitmarkerHeadshot = false;
            }
        }
    }
}

void updateGame(float dt) {
    g.elapsedSeconds += dt;

    if (g.damageFlashTimer > 0.0f) {
        g.damageFlashTimer -= dt;
        if (g.damageFlashTimer < 0.0f) g.damageFlashTimer = 0.0f;
    }
    if (g.hitmarkerTimer > 0.0f) {
        g.hitmarkerTimer -= dt;
        if (g.hitmarkerTimer < 0.0f) g.hitmarkerTimer = 0.0f;
    }
    if (g.bannerTimer > 0.0f) {
        g.bannerTimer -= dt;
        if (g.bannerTimer < 0.0f) g.bannerTimer = 0.0f;
    }

    if (g.state != STATE_PLAYING) {
        return;
    }

    const levels::LevelConfig& lvl = g.levelMgr.getLevel(g.currentLevelIdx);

    // Smooth WASD movement in camera horizontal plane
    const float yawRad = g.yawDeg * DEG_TO_RAD;
    const float fwdX = std::sin(yawRad);
    const float fwdZ = -std::cos(yawRad);
    const float rightX = std::cos(yawRad);
    const float rightZ = std::sin(yawRad);

    float moveX = 0.0f;
    float moveZ = 0.0f;
    if (g.keys['w']) { moveX += fwdX;   moveZ += fwdZ; }
    if (g.keys['s']) { moveX -= fwdX;   moveZ -= fwdZ; }
    if (g.keys['d']) { moveX += rightX; moveZ += rightZ; }
    if (g.keys['a']) { moveX -= rightX; moveZ -= rightZ; }

    const float moveLen = std::sqrt(moveX * moveX + moveZ * moveZ);
    const bool isMoving = (moveLen > 0.01f);
    if (isMoving) {
        const float speed = g.weaponSys.isSniperZoomed() ? 3.8f : 7.8f;
        g.playerX += (moveX / moveLen) * speed * dt;
        g.playerZ += (moveZ / moveLen) * speed * dt;
        g.levelMgr.resolveCollision(lvl, g.playerX, g.playerZ, 0.72f);
    }

    // Automatic weapons (AR & Minigun) fire continuously while Left Mouse is held
    if (g.leftMouseDown && g.weaponSys.getStats().automatic) {
        fireCurrentWeapon();
    }

    g.weaponSys.update(dt, isMoving, g.leftMouseDown);
    updateRockets(dt, lvl);

    // Update zombies & apply melee damage to player
    const int dmgTaken = g.zombieMgr.update(dt, g.playerX, g.playerZ, lvl, g.levelMgr);
    if (dmgTaken > 0) {
        g.playerHp -= dmgTaken;
        g.damageFlashTimer = 0.42f;
        g.sound.play(audio::SFX_PLAYER_HURT);

        if (g.playerHp <= 0) {
            g.playerHp = 0;
            g.chancesLeft -= 1;
            if (g.chancesLeft > 0) {
                loadLevel(g.currentLevelIdx, false, "YOU DIED! RETRYING LEVEL...");
                return;
            } else {
                g.state = STATE_GAME_OVER;
                g.weaponSys.resetZoom();
                return;
            }
        }
    }

    // Check level clear
    if (g.zombieMgr.aliveCount() == 0) {
        if (g.currentLevelIdx + 1 < g.levelMgr.count()) {
            loadLevel(g.currentLevelIdx + 1, true);
        } else {
            g.state = STATE_VICTORY;
            g.weaponSys.resetZoom();
        }
    }
}

void drawBitmapText(float x, float y, void* font, const char* text) {
    glRasterPos2f(x, y);
    for (const char* p = text; *p != '\0'; ++p) {
        glutBitmapCharacter(font, *p);
    }
}

void drawCenteredText(float centerX, float y, void* font, const char* text) {
    int pixelW = 0;
    for (const char* p = text; *p != '\0'; ++p) {
        pixelW += glutBitmapWidth(font, *p);
    }
    drawBitmapText(centerX - static_cast<float>(pixelW) * 0.5f, y, font, text);
}

void drawSniperScopeOverlay(int w, int h) {
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float radius = (h < w ? h : w) * 0.36f;

    // Subtle green-tinted night optics inside lens
    glColor4f(0.05f, 0.16f, 0.08f, 0.20f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= 64; ++i) {
        const float a = static_cast<float>(i) * (2.0f * PI / 64.0f);
        glVertex2f(cx + std::cos(a) * radius, cy + std::sin(a) * radius);
    }
    glEnd();

    // Solid black mask outside the circular scope aperture
    const float outerR = static_cast<float>(w + h);
    glColor4f(0.01f, 0.01f, 0.02f, 0.98f);
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 64; ++i) {
        const float a = static_cast<float>(i) * (2.0f * PI / 64.0f);
        const float ca = std::cos(a);
        const float sa = std::sin(a);
        glVertex2f(cx + ca * radius, cy + sa * radius);
        glVertex2f(cx + ca * outerR, cy + sa * outerR);
    }
    glEnd();

    // Crisp scope ring + mil-dot crosshairs
    glColor4f(0.08f, 0.08f, 0.08f, 1.0f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
        glVertex2f(cx - radius, cy); glVertex2f(cx + radius, cy);
        glVertex2f(cx, cy - radius); glVertex2f(cx, cy + radius);
    glEnd();

    // Mil-dot range ticks
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    for (int i = -4; i <= 4; ++i) {
        if (i == 0) continue;
        const float off = static_cast<float>(i) * (radius * 0.14f);
        glVertex2f(cx + off, cy - 6.0f); glVertex2f(cx + off, cy + 6.0f);
        glVertex2f(cx - 6.0f, cy + off); glVertex2f(cx + 6.0f, cy + off);
    }
    glEnd();

    // Glowing red center dot
    glPointSize(5.0f);
    glColor4f(1.0f, 0.12f, 0.10f, 1.0f);
    glBegin(GL_POINTS);
        glVertex2f(cx, cy);
    glEnd();

    glColor3f(0.95f, 0.30f, 0.25f);
    drawCenteredText(cx, cy - radius + 24.0f, GLUT_BITMAP_HELVETICA_12, "OPTIC ZOOM 4.0x  |  FOV 15 DEG");
}

void renderHUD() {
    const int w = g.winWidth;
    const int h = g.winHeight;
    const levels::LevelConfig& lvl = g.levelMgr.getLevel(g.currentLevelIdx);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_POINT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, static_cast<double>(w), 0.0, static_cast<double>(h));

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 1. Sniper Scope Overlay (Level 4 right-click zoom)
    if (g.state == STATE_PLAYING && g.weaponSys.isSniperZoomed()) {
        drawSniperScopeOverlay(w, h);
    } else if (g.state == STATE_PLAYING) {
        // Dynamic tactical crosshair
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;
        const float gap = 6.0f;
        const float len = 11.0f;
        glLineWidth(2.0f);
        glColor4f(0.15f, 0.96f, 0.45f, 0.88f);
        glBegin(GL_LINES);
            glVertex2f(cx - gap - len, cy); glVertex2f(cx - gap, cy);
            glVertex2f(cx + gap, cy);       glVertex2f(cx + gap + len, cy);
            glVertex2f(cx, cy - gap - len); glVertex2f(cx, cy - gap);
            glVertex2f(cx, cy + gap);       glVertex2f(cx, cy + gap + len);
        glEnd();
    }

    // Hitmarker X + HEADSHOT callout
    if (g.hitmarkerTimer > 0.0f && g.state == STATE_PLAYING) {
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;
        glLineWidth(2.4f);
        if (g.hitmarkerHeadshot) {
            glColor4f(1.0f, 0.18f, 0.14f, 0.95f);
        } else {
            glColor4f(1.0f, 0.95f, 0.85f, 0.90f);
        }
        glBegin(GL_LINES);
            glVertex2f(cx - 10, cy - 10); glVertex2f(cx - 4, cy - 4);
            glVertex2f(cx + 10, cy - 10); glVertex2f(cx + 4, cy - 4);
            glVertex2f(cx - 10, cy + 10); glVertex2f(cx - 4, cy + 4);
            glVertex2f(cx + 10, cy + 10); glVertex2f(cx + 4, cy + 4);
        glEnd();
        if (g.hitmarkerHeadshot) {
            glColor3f(1.0f, 0.22f, 0.18f);
            drawCenteredText(cx, cy + 26.0f, GLUT_BITMAP_HELVETICA_18, "HEADSHOT! 2x");
        }
    }

    // 2. Red translucent screen vignette flash when hit by a zombie
    if (g.damageFlashTimer > 0.0f) {
        const float alpha = (g.damageFlashTimer / 0.42f) * 0.46f;
        glColor4f(0.85f, 0.04f, 0.04f, alpha);
        glBegin(GL_QUADS);
            glVertex2f(0.0f, 0.0f);
            glVertex2f(static_cast<float>(w), 0.0f);
            glVertex2f(static_cast<float>(w), static_cast<float>(h));
            glVertex2f(0.0f, static_cast<float>(h));
        glEnd();
    }

    // 3. Top Horror HUD Header Bar
    glColor4f(0.04f, 0.05f, 0.07f, 0.78f);
    glBegin(GL_QUADS);
        glVertex2f(0.0f, static_cast<float>(h));
        glVertex2f(static_cast<float>(w), static_cast<float>(h));
        glVertex2f(static_cast<float>(w), static_cast<float>(h) - 42.0f);
        glVertex2f(0.0f, static_cast<float>(h) - 42.0f);
    glEnd();

    char topLeft[256];
    std::snprintf(
        topLeft, sizeof(topLeft),
        "LEVEL %d/5: %s [%s]  |  WEAPON: %s  |  ZOMBIE DMG: %d%%",
        lvl.id, lvl.name.c_str(), lvl.difficulty.c_str(),
        lvl.weaponName.c_str(), lvl.zombieDamagePercent
    );
    glColor3f(0.94f, 0.90f, 0.86f);
    drawBitmapText(16.0f, static_cast<float>(h) - 26.0f, GLUT_BITMAP_HELVETICA_18, topLeft);

    char topRight[160];
    std::snprintf(
        topRight, sizeof(topRight),
        "ZOMBIES: %d/%d  |  SCORE: %d  |  FPS: %.0f",
        g.zombieMgr.aliveCount(), lvl.zombieCount, g.score, g.currentFps
    );
    glColor3f(0.98f, 0.45f, 0.35f);
    drawBitmapText(static_cast<float>(w) - 325.0f, static_cast<float>(h) - 25.0f, GLUT_BITMAP_HELVETICA_12, topRight);

    // 4. Bottom-Left Panel: Color-coded Player Health Bar + 3 Chances Counter
    const float panelX = 18.0f;
    const float panelY = 18.0f;
    const float panelW = 310.0f;
    const float panelH = 84.0f;
    glColor4f(0.05f, 0.06f, 0.08f, 0.80f);
    glBegin(GL_QUADS);
        glVertex2f(panelX, panelY);
        glVertex2f(panelX + panelW, panelY);
        glVertex2f(panelX + panelW, panelY + panelH);
        glVertex2f(panelX, panelY + panelH);
    glEnd();

    // Health bar background
    const float barX = panelX + 14.0f;
    const float barY = panelY + 44.0f;
    const float barW = 220.0f;
    const float barH = 22.0f;
    glColor4f(0.18f, 0.18f, 0.22f, 0.95f);
    glBegin(GL_QUADS);
        glVertex2f(barX, barY);
        glVertex2f(barX + barW, barY);
        glVertex2f(barX + barW, barY + barH);
        glVertex2f(barX, barY + barH);
    glEnd();

    // Smooth Green -> Yellow -> Red health bar fill
    const float hpRatio = static_cast<float>(g.playerHp) / 100.0f;
    float hr = 0.0f, hg = 0.0f;
    if (hpRatio > 0.5f) {
        hr = (1.0f - hpRatio) * 2.0f;
        hg = 0.90f;
    } else {
        hr = 0.95f;
        hg = hpRatio * 1.8f;
    }
    glColor4f(hr, hg, 0.15f, 0.95f);
    glBegin(GL_QUADS);
        glVertex2f(barX + 2.0f, barY + 2.0f);
        glVertex2f(barX + 2.0f + (barW - 4.0f) * hpRatio, barY + 2.0f);
        glVertex2f(barX + 2.0f + (barW - 4.0f) * hpRatio, barY + barH - 2.0f);
        glVertex2f(barX + 2.0f, barY + barH - 2.0f);
    glEnd();

    char hpText[32];
    std::snprintf(hpText, sizeof(hpText), "%d%% HP", g.playerHp);
    glColor3f(0.96f, 0.96f, 0.96f);
    drawBitmapText(barX + barW + 10.0f, barY + 6.0f, GLUT_BITMAP_HELVETICA_12, hpText);

    // 3 Chances per Level indicators
    glColor3f(0.84f, 0.86f, 0.90f);
    char chanceText[48];
    std::snprintf(chanceText, sizeof(chanceText), "CHANCES: %d / 3", g.chancesLeft);
    drawBitmapText(barX, panelY + 16.0f, GLUT_BITMAP_HELVETICA_12, chanceText);

    for (int i = 0; i < 3; ++i) {
        const float px = barX + 120.0f + static_cast<float>(i) * 26.0f;
        const float py = panelY + 13.0f;
        if (i < g.chancesLeft) {
            glColor4f(0.95f, 0.22f, 0.22f, 0.95f);
        } else {
            glColor4f(0.25f, 0.25f, 0.28f, 0.70f);
        }
        glBegin(GL_QUADS);
            glVertex2f(px, py);
            glVertex2f(px + 18.0f, py);
            glVertex2f(px + 18.0f, py + 14.0f);
            glVertex2f(px, py + 14.0f);
        glEnd();
    }

    // 5. Bottom-Right Status & Controls Panel
    const float rW = 360.0f;
    const float rH = 62.0f;
    const float rX = static_cast<float>(w) - rW - 18.0f;
    const float rY = 18.0f;
    glColor4f(0.05f, 0.06f, 0.08f, 0.78f);
    glBegin(GL_QUADS);
        glVertex2f(rX, rY);
        glVertex2f(rX + rW, rY);
        glVertex2f(rX + rW, rY + rH);
        glVertex2f(rX, rY + rH);
    glEnd();

    char lightBuf[128];
    std::snprintf(
        lightBuf, sizeof(lightBuf),
        "FLASHLIGHT [F]: %s  %s",
        g.flashlightOn ? "ON" : "OFF",
        (g.currentLevelIdx == 3) ? " |  RIGHT-CLICK: SNIPER SCOPE" : ""
    );
    glColor3f(g.flashlightOn ? 0.98f : 0.55f, g.flashlightOn ? 0.92f : 0.55f, g.flashlightOn ? 0.45f : 0.60f);
    drawBitmapText(rX + 12.0f, rY + 38.0f, GLUT_BITMAP_HELVETICA_12, lightBuf);

    glColor3f(0.70f, 0.76f, 0.84f);
    drawBitmapText(rX + 12.0f, rY + 16.0f, GLUT_BITMAP_HELVETICA_12,
                   "[WASD] Move  [LMB] Fire  [1-5] Levels  [R] Restart  [ESC] Quit");

    // 6. Temporary Level / Retry Banner
    if (g.bannerTimer > 0.0f && g.state == STATE_PLAYING) {
        const float cx = w * 0.5f;
        const float by = h * 0.74f;
        glColor4f(0.05f, 0.02f, 0.02f, 0.78f);
        glBegin(GL_QUADS);
            glVertex2f(cx - 260.0f, by - 30.0f);
            glVertex2f(cx + 260.0f, by - 30.0f);
            glVertex2f(cx + 260.0f, by + 38.0f);
            glVertex2f(cx - 260.0f, by + 38.0f);
        glEnd();
        glColor3f(1.0f, 0.30f, 0.24f);
        drawCenteredText(cx, by + 12.0f, GLUT_BITMAP_HELVETICA_18, g.bannerTitle.c_str());
        glColor3f(0.92f, 0.92f, 0.94f);
        drawCenteredText(cx, by - 14.0f, GLUT_BITMAP_HELVETICA_12, g.bannerSubtitle.c_str());
    }

    // 7. GAME OVER / VICTORY Overlays
    if (g.state == STATE_GAME_OVER || g.state == STATE_VICTORY) {
        glColor4f(g.state == STATE_GAME_OVER ? 0.18f : 0.04f,
                  g.state == STATE_GAME_OVER ? 0.02f : 0.14f,
                  0.03f, 0.78f);
        glBegin(GL_QUADS);
            glVertex2f(0.0f, 0.0f);
            glVertex2f(static_cast<float>(w), 0.0f);
            glVertex2f(static_cast<float>(w), static_cast<float>(h));
            glVertex2f(0.0f, static_cast<float>(h));
        glEnd();

        const float cx = w * 0.5f;
        const float cy = h * 0.54f;
        if (g.state == STATE_GAME_OVER) {
            glColor3f(1.0f, 0.20f, 0.16f);
            drawCenteredText(cx, cy + 24.0f, GLUT_BITMAP_HELVETICA_18, "GAME OVER  -  ALL 3 CHANCES EXHAUSTED");
        } else {
            glColor3f(0.25f, 1.0f, 0.45f);
            drawCenteredText(cx, cy + 24.0f, GLUT_BITMAP_HELVETICA_18, "VICTORY!  CONTAINMENT BUNKER CLEARED");
        }

        char summary[128];
        std::snprintf(summary, sizeof(summary), "FINAL SCORE: %d   |   HEADSHOTS: %d", g.score, g.headshots);
        glColor3f(0.95f, 0.95f, 0.95f);
        drawCenteredText(cx, cy - 10.0f, GLUT_BITMAP_HELVETICA_18, summary);

        glColor3f(0.85f, 0.88f, 0.92f);
        drawCenteredText(cx, cy - 48.0f, GLUT_BITMAP_HELVETICA_12, "Press [R] to Restart from Level 1   |   Press [ESC] to Quit");
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

void displayCallback() {
    const levels::LevelConfig& lvl = g.levelMgr.getLevel(g.currentLevelIdx);
    g.levelMgr.applyEnvironment(lvl, g.elapsedSeconds);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glViewport(0, 0, g.winWidth, g.winHeight);

    // Dynamic FOV: 15 deg when sniper-zoomed on Level 4, 60 deg normally
    const float fov = g.weaponSys.isSniperZoomed() ? 15.0f : 60.0f;
    const float aspect = static_cast<float>(g.winWidth) / static_cast<float>(g.winHeight > 0 ? g.winHeight : 1);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(fov, aspect, 0.1f, 120.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float fx = 0.0f, fy = 0.0f, fz = -1.0f;
    getCameraForward(fx, fy, fz);

    gluLookAt(
        g.playerX, g.playerY, g.playerZ,
        g.playerX + fx, g.playerY + fy, g.playerZ + fz,
        0.0f, 1.0f, 0.0f
    );

    // Player Flashlight Spotlight (GL_LIGHT1) attached to camera position & forward vector
    if (g.flashlightOn) {
        glEnable(GL_LIGHT1);
        const GLfloat spotPos[4]  = { g.playerX, g.playerY - 0.12f, g.playerZ, 1.0f };
        const GLfloat spotDir[3]  = { fx, fy, fz };
        const GLfloat spotDiff[4] = { 1.0f, 0.96f, 0.84f, 1.0f };
        const GLfloat spotSpec[4] = { 0.8f, 0.8f, 0.7f, 1.0f };
        glLightfv(GL_LIGHT1, GL_POSITION, spotPos);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, spotDir);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, spotDiff);
        glLightfv(GL_LIGHT1, GL_SPECULAR, spotSpec);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 28.0f);
        glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 14.0f);
        glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 0.65f);
        glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.045f);
        glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.008f);
    } else {
        glDisable(GL_LIGHT1);
    }

    // Dynamic Muzzle Flash Point Light (GL_LIGHT2)
    const float flash = g.weaponSys.getMuzzleFlashIntensity();
    if (flash > 0.01f) {
        glEnable(GL_LIGHT2);
        const GLfloat flashPos[4]  = { g.playerX + fx * 0.9f, g.playerY - 0.1f, g.playerZ + fz * 0.9f, 1.0f };
        const GLfloat flashDiff[4] = { 1.0f * flash, 0.75f * flash, 0.28f * flash, 1.0f };
        glLightfv(GL_LIGHT2, GL_POSITION, flashPos);
        glLightfv(GL_LIGHT2, GL_DIFFUSE, flashDiff);
        glLightf(GL_LIGHT2, GL_LINEAR_ATTENUATION, 0.18f);
    } else {
        glDisable(GL_LIGHT2);
    }

    // Render 3D Horror World
    g.levelMgr.renderArena(lvl, g.texMgr);
    g.zombieMgr.renderAll(g.texMgr);
    g.weaponSys.renderWorldProjectilesAndExplosions();

    // Render 3D First-Person Multi-Part Weapon Viewmodel (uses fixed 60 deg projection)
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0f, aspect, 0.05f, 20.0f);
    const bool isMoving = (g.keys['w'] || g.keys['a'] || g.keys['s'] || g.keys['d']);
    g.weaponSys.renderViewmodel(g.texMgr, isMoving);

    // Render 2D Orthographic HUD
    renderHUD();

    glutSwapBuffers();

    // Update FPS counter
    ++g.frameCount;
    const int nowMs = glutGet(GLUT_ELAPSED_TIME);
    if (nowMs - g.fpsTimerMs >= 500) {
        g.currentFps = (static_cast<float>(g.frameCount) * 1000.0f) / static_cast<float>(nowMs - g.fpsTimerMs);
        g.frameCount = 0;
        g.fpsTimerMs = nowMs;
    }
}

void reshapeCallback(int w, int h) {
    g.winWidth = (w > 1) ? w : 1;
    g.winHeight = (h > 1) ? h : 1;
    glViewport(0, 0, g.winWidth, g.winHeight);
}

void keyboardDownCallback(unsigned char key, int /*x*/, int /*y*/) {
    const unsigned char low = static_cast<unsigned char>(std::tolower(key));
    g.keys[low] = true;

    if (key == 27) { // ESC
        g.sound.shutdown();
        glutLeaveMainLoop();
        return;
    }
    if (low == 'f') {
        g.flashlightOn = !g.flashlightOn;
    } else if (low == 'r') {
        restartFullGame();
    } else if (key >= '1' && key <= '5') {
        loadLevel(key - '1', true);
    }
}

void keyboardUpCallback(unsigned char key, int /*x*/, int /*y*/) {
    const unsigned char low = static_cast<unsigned char>(std::tolower(key));
    g.keys[low] = false;
}

void mouseButtonCallback(int button, int state, int /*x*/, int /*y*/) {
    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            g.leftMouseDown = true;
            fireCurrentWeapon();
        } else {
            g.leftMouseDown = false;
        }
    } else if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN) {
        if (g.state == STATE_PLAYING && g.currentLevelIdx == 3) {
            g.weaponSys.toggleSniperZoom();
        }
    }
}

void handleMouseLook(int x, int y) {
    const int cx = g.winWidth / 2;
    const int cy = g.winHeight / 2;

    if (g.ignoreNextWarp) {
        g.ignoreNextWarp = false;
        return;
    }

    const int dx = x - cx;
    const int dy = y - cy;
    if (dx == 0 && dy == 0) {
        return;
    }

    const float sens = g.weaponSys.isSniperZoomed() ? 0.055f : 0.16f;
    g.yawDeg += static_cast<float>(dx) * sens;
    g.pitchDeg -= static_cast<float>(dy) * sens;
    if (g.pitchDeg > 82.0f)  g.pitchDeg = 82.0f;
    if (g.pitchDeg < -82.0f) g.pitchDeg = -82.0f;

    g.ignoreNextWarp = true;
    glutWarpPointer(cx, cy);
}

void timerCallback(int /*value*/) {
    const int nowMs = glutGet(GLUT_ELAPSED_TIME);
    float dt = static_cast<float>(nowMs - g.lastFrameMs) / 1000.0f;
    g.lastFrameMs = nowMs;
    if (dt > 0.08f) dt = 0.08f;
    if (dt < 0.001f) dt = 0.016f;

    updateGame(dt);
    glutPostRedisplay();
    glutTimerFunc(16, timerCallback, 0);
}

void initOpenGL() {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    g.texMgr.init();
}

bool saveFramebufferBmp(const char* filepath) {
    const int w = g.winWidth;
    const int h = g.winHeight;
    const int rowStride = (w * 3 + 3) & ~3;
    const int imageSize = rowStride * h;
    std::vector<unsigned char> pixels(static_cast<size_t>(w * h * 3), 0);

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_FRONT);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    std::ofstream f(filepath, std::ios::binary);
    if (!f.is_open()) return false;

    unsigned char header[54] = { 0 };
    const int fileSize = 54 + imageSize;
    header[0] = 'B'; header[1] = 'M';
    header[2] = static_cast<unsigned char>(fileSize & 0xFF);
    header[3] = static_cast<unsigned char>((fileSize >> 8) & 0xFF);
    header[4] = static_cast<unsigned char>((fileSize >> 16) & 0xFF);
    header[5] = static_cast<unsigned char>((fileSize >> 24) & 0xFF);
    header[10] = 54;
    header[14] = 40;
    header[18] = static_cast<unsigned char>(w & 0xFF);
    header[19] = static_cast<unsigned char>((w >> 8) & 0xFF);
    header[20] = static_cast<unsigned char>((w >> 16) & 0xFF);
    header[21] = static_cast<unsigned char>((w >> 24) & 0xFF);
    header[22] = static_cast<unsigned char>(h & 0xFF);
    header[23] = static_cast<unsigned char>((h >> 8) & 0xFF);
    header[24] = static_cast<unsigned char>((h >> 16) & 0xFF);
    header[25] = static_cast<unsigned char>((h >> 24) & 0xFF);
    header[26] = 1;
    header[28] = 24;
    header[34] = static_cast<unsigned char>(imageSize & 0xFF);
    header[35] = static_cast<unsigned char>((imageSize >> 8) & 0xFF);
    header[36] = static_cast<unsigned char>((imageSize >> 16) & 0xFF);
    header[37] = static_cast<unsigned char>((imageSize >> 24) & 0xFF);
    f.write(reinterpret_cast<const char*>(header), 54);

    std::vector<unsigned char> row(static_cast<size_t>(rowStride), 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t src = static_cast<size_t>((y * w + x) * 3);
            row[static_cast<size_t>(x * 3 + 0)] = pixels[src + 2]; // B
            row[static_cast<size_t>(x * 3 + 1)] = pixels[src + 1]; // G
            row[static_cast<size_t>(x * 3 + 2)] = pixels[src + 0]; // R
        }
        f.write(reinterpret_cast<const char*>(row.data()), rowStride);
    }
    return true;
}

bool gCaptureMode = false;
int gCaptureStep = 0;

void captureTimerCallback(int /*value*/) {
    // Capture 6 curated gameplay scenes across all 5 levels & sniper scope
    switch (gCaptureStep) {
        case 0:
            loadLevel(0, true);
            g.bannerTimer = 0.0f;
            for (int i = 0; i < 45; ++i) updateGame(0.03f);
            displayCallback();
            saveFramebufferBmp("screenshots/fig1_level1_courtyard.bmp");
            break;
        case 1:
            loadLevel(1, true);
            g.bannerTimer = 0.0f;
            g.playerHp = 85;
            for (int i = 0; i < 40; ++i) updateGame(0.03f);
            displayCallback();
            saveFramebufferBmp("screenshots/fig2_level2_asylum.bmp");
            break;
        case 2:
            loadLevel(2, true);
            g.bannerTimer = 0.0f;
            g.playerHp = 65;
            for (int i = 0; i < 35; ++i) updateGame(0.03f);
            displayCallback();
            saveFramebufferBmp("screenshots/fig3_level3_warehouse.bmp");
            break;
        case 3:
            loadLevel(3, true);
            g.bannerTimer = 0.0f;
            g.pitchDeg = 6.0f;
            g.yawDeg = -12.0f;
            for (int i = 0; i < 30; ++i) updateGame(0.03f);
            displayCallback();
            saveFramebufferBmp("screenshots/fig4_level4_ruins.bmp");
            break;
        case 4:
            g.pitchDeg = 0.0f;
            g.yawDeg = 0.0f;
            g.weaponSys.toggleSniperZoom();
            displayCallback();
            saveFramebufferBmp("screenshots/fig5_level4_scope.bmp");
            g.weaponSys.resetZoom();
            break;
        case 5:
            loadLevel(4, true);
            g.bannerTimer = 0.0f;
            g.playerHp = 70;
            g.chancesLeft = 2;
            for (int i = 0; i < 25; ++i) updateGame(0.03f);
            g.weaponSys.spawnExplosion(0.0f, 1.4f, 6.0f, g.sound);
            g.weaponSys.update(0.18f, false, false);
            displayCallback();
            saveFramebufferBmp("screenshots/fig6_level5_bunker_rpg.bmp");
            break;
        default:
            g.sound.shutdown();
            glutLeaveMainLoop();
            return;
    }
    ++gCaptureStep;
    glutTimerFunc(120, captureTimerCallback, 0);
}

} // namespace

int main(int argc, char** argv) {
    std::srand(static_cast<unsigned int>(std::time(NULL)));

    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--capture-screenshots") {
            gCaptureMode = true;
        }
    }

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(g.winWidth, g.winHeight);
    glutInitWindowPosition(60, 40);
    glutCreateWindow("NIGHTFALL: DEAD SECTOR - 3D Horror Zombie FPP Shooter");

    initOpenGL();
    g.sound.init();
    loadLevel(0, true);

    glutSetCursor(GLUT_CURSOR_NONE);
    glutIgnoreKeyRepeat(1);
    g.ignoreNextWarp = true;
    glutWarpPointer(g.winWidth / 2, g.winHeight / 2);

    g.lastFrameMs = glutGet(GLUT_ELAPSED_TIME);
    g.fpsTimerMs = g.lastFrameMs;

    glutDisplayFunc(displayCallback);
    glutReshapeFunc(reshapeCallback);
    glutKeyboardFunc(keyboardDownCallback);
    glutKeyboardUpFunc(keyboardUpCallback);
    glutMouseFunc(mouseButtonCallback);
    glutPassiveMotionFunc(handleMouseLook);
    glutMotionFunc(handleMouseLook);
    if (gCaptureMode) {
        glutTimerFunc(250, captureTimerCallback, 0);
    } else {
        glutTimerFunc(16, timerCallback, 0);
    }

    glutMainLoop();
    g.sound.shutdown();
    return 0;
}
