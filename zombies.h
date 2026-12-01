#ifndef HORROR_FPS_ZOMBIES_H
#define HORROR_FPS_ZOMBIES_H

#include <GL/freeglut.h>
#include <cmath>
#include <cstdlib>
#include <vector>
#include "levels.h"
#include "textures.h"

namespace zombies {

struct Zombie {
    bool alive;
    float x, y, z;
    float yawDeg;
    float hp;
    float maxHp;
    float speed;
    float animPhase;
    float hitFlashTimer;
    float attackCooldown;
    float deathFall; // 0 = standing, 90 = fallen on ground

    Zombie()
        : alive(true), x(0), y(0), z(0), yawDeg(0),
          hp(60), maxHp(60), speed(2.5f), animPhase(0),
          hitFlashTimer(0), attackCooldown(0), deathFall(0) {}
};

struct RayHitResult {
    bool hit;
    int zombieIndex;
    bool headshot;
    float distance;

    RayHitResult() : hit(false), zombieIndex(-1), headshot(false), distance(1e9f) {}
};

class ZombieManager {
public:
    void spawnForLevel(const levels::LevelConfig& lvl, float playerX, float playerZ) {
        list.clear();
        const float H = lvl.arenaHalfSize - 2.5f;

        for (int i = 0; i < lvl.zombieCount; ++i) {
            Zombie z;
            z.alive = true;
            z.maxHp = lvl.zombieMaxHp;
            z.hp = lvl.zombieMaxHp;
            z.speed = lvl.zombieSpeed * (0.88f + 0.24f * (static_cast<float>(std::rand() % 100) / 100.0f));
            z.animPhase = static_cast<float>(std::rand() % 628) * 0.01f;

            // Find a spawn location at least 11 units away from the player
            float sx = 0.0f, sz = 0.0f;
            for (int tries = 0; tries < 40; ++tries) {
                sx = -H + static_cast<float>(std::rand() % 1000) / 1000.0f * (2.0f * H);
                sz = -H + static_cast<float>(std::rand() % 1000) / 1000.0f * (2.0f * H);
                const float dx = sx - playerX;
                const float dz = sz - playerZ;
                if (dx * dx + dz * dz >= 121.0f) {
                    break;
                }
            }
            z.x = sx;
            z.y = 0.0f;
            z.z = sz;
            list.push_back(z);
        }
    }

    int aliveCount() const {
        int c = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].alive) ++c;
        }
        return c;
    }

    // Returns total damage dealt to player this frame (if any zombie attacked)
    int update(float dt, float playerX, float playerZ,
               const levels::LevelConfig& lvl, const levels::LevelManager& lvlMgr) {
        int totalPlayerDamage = 0;

        for (size_t i = 0; i < list.size(); ++i) {
            Zombie& z = list[i];

            if (z.hitFlashTimer > 0.0f) {
                z.hitFlashTimer -= dt;
                if (z.hitFlashTimer < 0.0f) z.hitFlashTimer = 0.0f;
            }

            if (!z.alive) {
                if (z.deathFall < 88.0f) {
                    z.deathFall += dt * 190.0f;
                    if (z.deathFall > 88.0f) z.deathFall = 88.0f;
                }
                continue;
            }

            if (z.attackCooldown > 0.0f) {
                z.attackCooldown -= dt;
            }

            const float dx = playerX - z.x;
            const float dz = playerZ - z.z;
            const float distSq = dx * dx + dz * dz;
            const float dist = std::sqrt(distSq);

            // Rotate via atan2 to always face player
            z.yawDeg = std::atan2(dx, dz) * 180.0f / 3.1415926f;

            // Chase player if outside melee range
            if (dist > 1.55f) {
                const float invD = 1.0f / (dist > 0.001f ? dist : 0.001f);
                z.x += dx * invD * z.speed * dt;
                z.z += dz * invD * z.speed * dt;
                z.animPhase += dt * z.speed * 2.4f;
            } else {
                z.animPhase += dt * 7.0f;
                if (z.attackCooldown <= 0.0f) {
                    totalPlayerDamage += lvl.zombieDamagePercent;
                    z.attackCooldown = 1.05f;
                }
            }

            // Soft separation from other zombies
            for (size_t j = 0; j < list.size(); ++j) {
                if (i == j || !list[j].alive) continue;
                const float sdx = z.x - list[j].x;
                const float sdz = z.z - list[j].z;
                const float d2 = sdx * sdx + sdz * sdz;
                if (d2 > 0.0001f && d2 < 1.35f) {
                    const float d = std::sqrt(d2);
                    const float push = (1.16f - d) * 0.5f;
                    z.x += (sdx / d) * push;
                    z.z += (sdz / d) * push;
                }
            }

            lvlMgr.resolveCollision(lvl, z.x, z.z, 0.55f);
        }

        return totalPlayerDamage;
    }

    // Ray-Sphere intersection for hitscan weapons (head sphere = 2x damage, torso sphere = 1x)
    RayHitResult raycastHit(float ox, float oy, float oz, float dx, float dy, float dz) const {
        RayHitResult best;
        for (size_t i = 0; i < list.size(); ++i) {
            const Zombie& z = list[i];
            if (!z.alive) continue;

            // Head sphere (centered at y = 1.88, radius = 0.34)
            float tHead = 0.0f;
            if (intersectRaySphere(ox, oy, oz, dx, dy, dz, z.x, 1.88f, z.z, 0.34f, tHead)) {
                if (tHead < best.distance) {
                    best.hit = true;
                    best.zombieIndex = static_cast<int>(i);
                    best.headshot = true;
                    best.distance = tHead;
                }
            }

            // Torso sphere (centered at y = 1.15, radius = 0.62)
            float tBody = 0.0f;
            if (intersectRaySphere(ox, oy, oz, dx, dy, dz, z.x, 1.15f, z.z, 0.62f, tBody)) {
                if (tBody < best.distance) {
                    best.hit = true;
                    best.zombieIndex = static_cast<int>(i);
                    best.headshot = false;
                    best.distance = tBody;
                }
            }
        }
        return best;
    }

    // Apply damage to a single zombie; returns true if killed
    bool applyDamage(int idx, float damage) {
        if (idx < 0 || idx >= static_cast<int>(list.size())) return false;
        Zombie& z = list[static_cast<size_t>(idx)];
        if (!z.alive) return false;
        z.hp -= damage;
        z.hitFlashTimer = 0.14f;
        if (z.hp <= 0.0f) {
            z.hp = 0.0f;
            z.alive = false;
            return true;
        }
        return false;
    }

    // Sphere-Sphere check for RPG rocket direct impact
    bool checkSphereHitAny(float sx, float sy, float sz, float radius) const {
        for (size_t i = 0; i < list.size(); ++i) {
            const Zombie& z = list[i];
            if (!z.alive) continue;
            const float dx = sx - z.x;
            const float dy = sy - 1.25f;
            const float dz = sz - z.z;
            const float sumR = radius + 0.72f;
            if (dx * dx + dy * dy + dz * dz <= sumR * sumR) {
                return true;
            }
        }
        return false;
    }

    // Sphere-Sphere Area-of-Effect splash damage for RPG explosion; returns kills count
    int applySplashDamage(float ex, float ey, float ez, float blastRadius, float maxDamage) {
        int kills = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            Zombie& z = list[i];
            if (!z.alive) continue;
            const float dx = ex - z.x;
            const float dy = ey - 1.15f;
            const float dz = ez - z.z;
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist <= blastRadius + 0.65f) {
                const float falloff = 1.0f - (dist / (blastRadius + 0.65f)) * 0.55f;
                if (applyDamage(static_cast<int>(i), maxDamage * falloff)) {
                    ++kills;
                }
            }
        }
        return kills;
    }

    void renderAll(const textures::TextureManager& texMgr) const {
        for (size_t i = 0; i < list.size(); ++i) {
            renderZombie(list[i], texMgr);
        }
    }

private:
    std::vector<Zombie> list;

    static bool intersectRaySphere(float ox, float oy, float oz,
                                   float dx, float dy, float dz,
                                   float cx, float cy, float cz, float r,
                                   float& outT) {
        const float lx = ox - cx;
        const float ly = oy - cy;
        const float lz = oz - cz;
        const float b = lx * dx + ly * dy + lz * dz;
        const float c = lx * lx + ly * ly + lz * lz - r * r;
        const float disc = b * b - c;
        if (disc < 0.0f) return false;
        const float sqrtD = std::sqrt(disc);
        float t = -b - sqrtD;
        if (t < 0.05f) t = -b + sqrtD;
        if (t < 0.05f) return false;
        outT = t;
        return true;
    }

    static void drawBox(float sx, float sy, float sz) {
        glPushMatrix();
        glScalef(sx, sy, sz);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    static void renderZombie(const Zombie& z, const textures::TextureManager& texMgr) {
        glPushMatrix();
        glTranslatef(z.x, z.y, z.z);
        glRotatef(z.yawDeg, 0.0f, 1.0f, 0.0f);

        // Collapse backwards on death
        if (!z.alive) {
            glTranslatef(0.0f, 0.15f, 0.0f);
            glRotatef(-z.deathFall, 1.0f, 0.0f, 0.0f);
        }

        const float legSwing = z.alive ? std::sin(z.animPhase) * 26.0f : 0.0f;
        const float armBob   = z.alive ? std::sin(z.animPhase * 0.8f) * 10.0f : 0.0f;

        glEnable(GL_TEXTURE_2D);
        texMgr.bind(textures::TEX_ZOMBIE_SKIN);

        if (z.hitFlashTimer > 0.0f) {
            glColor3f(1.0f, 0.45f, 0.45f);
        } else {
            glColor3f(0.82f, 0.92f, 0.78f);
        }

        // Left & Right swinging legs
        glPushMatrix();
        glTranslatef(-0.19f, 0.72f, 0.0f);
        glRotatef(legSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.36f, 0.0f);
        glColor3f(0.28f, 0.30f, 0.34f); // tattered dark trousers
        drawBox(0.24f, 0.72f, 0.26f);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(0.19f, 0.72f, 0.0f);
        glRotatef(-legSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.36f, 0.0f);
        glColor3f(0.28f, 0.30f, 0.34f);
        drawBox(0.24f, 0.72f, 0.26f);
        glPopMatrix();

        // Hunched torso
        glPushMatrix();
        glTranslatef(0.0f, 1.18f, 0.04f);
        glRotatef(11.0f, 1.0f, 0.0f, 0.0f);
        if (z.hitFlashTimer > 0.0f) glColor3f(1.0f, 0.35f, 0.35f);
        else glColor3f(0.42f, 0.48f, 0.40f);
        drawBox(0.62f, 0.78f, 0.34f);

        // Outstretched clawing arms
        if (z.hitFlashTimer > 0.0f) glColor3f(1.0f, 0.45f, 0.45f);
        else glColor3f(0.76f, 0.88f, 0.72f);

        glPushMatrix();
        glTranslatef(-0.42f, 0.24f, 0.05f);
        glRotatef(-82.0f + armBob, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.34f, 0.0f);
        drawBox(0.18f, 0.72f, 0.18f);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(0.42f, 0.24f, 0.05f);
        glRotatef(-82.0f - armBob, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.34f, 0.0f);
        drawBox(0.18f, 0.72f, 0.18f);
        glPopMatrix();

        // Head
        glPushMatrix();
        glTranslatef(0.0f, 0.62f, 0.05f);
        drawBox(0.42f, 0.44f, 0.42f);

        // Glowing emissive red eyes (pierce through the horror fog!)
        glDisable(GL_TEXTURE_2D);
        const GLfloat redGlow[] = { 1.0f, 0.08f, 0.05f, 1.0f };
        const GLfloat noGlow[]  = { 0.0f, 0.0f, 0.0f, 1.0f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, redGlow);
        glColor3f(1.0f, 0.12f, 0.08f);

        glPushMatrix();
        glTranslatef(-0.10f, 0.04f, 0.22f);
        glutSolidSphere(0.048, 8, 8);
        glTranslatef(0.20f, 0.0f, 0.0f);
        glutSolidSphere(0.048, 8, 8);
        glPopMatrix();

        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, noGlow);
        glPopMatrix(); // end head

        glPopMatrix(); // end torso
        glDisable(GL_TEXTURE_2D);

        // Mini floating health bar if damaged and still alive
        if (z.alive && z.hp < z.maxHp) {
            glPushAttrib(GL_ENABLE_BIT);
            glDisable(GL_LIGHTING);
            const float ratio = z.hp / z.maxHp;
            const float barW = 0.72f;
            glPushMatrix();
            glTranslatef(0.0f, 2.38f, 0.0f);
            glBegin(GL_QUADS);
                glColor3f(0.12f, 0.12f, 0.14f);
                glVertex3f(-barW * 0.5f, 0.0f, 0.0f);
                glVertex3f( barW * 0.5f, 0.0f, 0.0f);
                glVertex3f( barW * 0.5f, 0.09f, 0.0f);
                glVertex3f(-barW * 0.5f, 0.09f, 0.0f);

                glColor3f(0.95f * (1.0f - ratio) + 0.15f, 0.85f * ratio, 0.12f);
                glVertex3f(-barW * 0.5f, 0.01f, 0.01f);
                glVertex3f(-barW * 0.5f + barW * ratio, 0.01f, 0.01f);
                glVertex3f(-barW * 0.5f + barW * ratio, 0.08f, 0.01f);
                glVertex3f(-barW * 0.5f, 0.08f, 0.01f);
            glEnd();
            glPopMatrix();
            glPopAttrib();
        }

        glPopMatrix();
    }
};

} // namespace zombies

#endif // HORROR_FPS_ZOMBIES_H
