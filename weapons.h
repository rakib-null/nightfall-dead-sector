#ifndef HORROR_FPS_WEAPONS_H
#define HORROR_FPS_WEAPONS_H

#include <GL/freeglut.h>
#include <cmath>
#include <vector>
#include "audio.h"
#include "textures.h"

namespace weapons {

enum WeaponType {
    WEAPON_PISTOL = 0,
    WEAPON_ASSAULT_RIFLE,
    WEAPON_MINIGUN,
    WEAPON_SNIPER,
    WEAPON_RPG7
};

struct WeaponStats {
    WeaponType type;
    const char* name;
    float fireCooldown;    // Seconds between shots
    float damage;          // Base body damage (headshot = 2x)
    bool automatic;
    float recoilKick;
    audio::SoundId fireSound;
};

struct RocketProjectile {
    bool active;
    float x, y, z;
    float vx, vy, vz;
    float life;
    struct TrailDot {
        float x, y, z;
        float age;
    };
    std::vector<TrailDot> trail;

    RocketProjectile() : active(false), x(0), y(0), z(0), vx(0), vy(0), vz(0), life(0) {}
};

struct ExplosionEffect {
    bool active;
    float x, y, z;
    float age;
    float maxAge;
    float maxRadius;

    ExplosionEffect() : active(false), x(0), y(0), z(0), age(0), maxAge(0.65f), maxRadius(7.5f) {}
};

inline WeaponStats getWeaponStats(WeaponType t) {
    switch (t) {
        case WEAPON_PISTOL:
            return { WEAPON_PISTOL, "Tactical Pistol", 0.28f, 32.0f, false, 0.08f, audio::SFX_PISTOL };
        case WEAPON_ASSAULT_RIFLE:
            return { WEAPON_ASSAULT_RIFLE, "Assault Rifle", 0.11f, 24.0f, true, 0.07f, audio::SFX_RIFLE };
        case WEAPON_MINIGUN:
            return { WEAPON_MINIGUN, "Heavy Minigun", 0.065f, 22.0f, true, 0.055f, audio::SFX_MINIGUN };
        case WEAPON_SNIPER:
            return { WEAPON_SNIPER, "Sniper Rifle", 0.78f, 95.0f, false, 0.18f, audio::SFX_SNIPER };
        case WEAPON_RPG7:
        default:
            return { WEAPON_RPG7, "RPG-7 Launcher", 1.15f, 185.0f, false, 0.24f, audio::SFX_RPG_LAUNCH };
    }
}

class WeaponSystem {
public:
    WeaponSystem()
        : current(WEAPON_PISTOL),
          cooldownTimer(0.0f),
          recoilOffset(0.0f),
          muzzleFlashTimer(0.0f),
          barrelSpinAngle(0.0f),
          barrelSpinSpeed(0.0f),
          bobPhase(0.0f),
          sniperZoomed(false) {}

    void setWeapon(WeaponType type) {
        current = type;
        cooldownTimer = 0.0f;
        recoilOffset = 0.0f;
        muzzleFlashTimer = 0.0f;
        barrelSpinSpeed = 0.0f;
        sniperZoomed = false;
        rockets.clear();
        explosions.clear();
    }

    WeaponType getWeapon() const { return current; }
    WeaponStats getStats() const { return getWeaponStats(current); }

    bool isSniperZoomed() const {
        return (current == WEAPON_SNIPER) && sniperZoomed;
    }

    void toggleSniperZoom() {
        if (current == WEAPON_SNIPER) {
            sniperZoomed = !sniperZoomed;
        }
    }

    void resetZoom() {
        sniperZoomed = false;
    }

    float getMuzzleFlashIntensity() const {
        return (muzzleFlashTimer > 0.0f) ? (muzzleFlashTimer / 0.06f) : 0.0f;
    }

    bool canFire() const {
        return cooldownTimer <= 0.0f;
    }

    void triggerFire(audio::SoundEngine& sound) {
        const WeaponStats st = getStats();
        cooldownTimer = st.fireCooldown;
        recoilOffset = st.recoilKick;
        muzzleFlashTimer = 0.06f;
        if (current == WEAPON_MINIGUN) {
            barrelSpinSpeed = 980.0f;
        }
        sound.play(st.fireSound);
    }

    void spawnRocket(float px, float py, float pz, float fx, float fy, float fz) {
        RocketProjectile r;
        r.active = true;
        r.x = px + fx * 0.9f;
        r.y = py + fy * 0.9f - 0.12f;
        r.z = pz + fz * 0.9f;
        const float speed = 28.0f;
        r.vx = fx * speed;
        r.vy = fy * speed;
        r.vz = fz * speed;
        r.life = 3.5f;
        rockets.push_back(r);
    }

    void spawnExplosion(float x, float y, float z, audio::SoundEngine& sound) {
        ExplosionEffect ex;
        ex.active = true;
        ex.x = x;
        ex.y = y;
        ex.z = z;
        ex.age = 0.0f;
        ex.maxAge = 0.65f;
        ex.maxRadius = 7.5f;
        explosions.push_back(ex);
        sound.play(audio::SFX_EXPLOSION);
    }

    void update(float dt, bool isMoving, bool holdingFire) {
        if (cooldownTimer > 0.0f) {
            cooldownTimer -= dt;
            if (cooldownTimer < 0.0f) cooldownTimer = 0.0f;
        }
        if (muzzleFlashTimer > 0.0f) {
            muzzleFlashTimer -= dt;
            if (muzzleFlashTimer < 0.0f) muzzleFlashTimer = 0.0f;
        }
        // Smooth recoil recovery
        recoilOffset -= recoilOffset * (dt * 11.0f);
        if (recoilOffset < 0.0005f) recoilOffset = 0.0f;

        // Weapon walk bobbing
        if (isMoving) {
            bobPhase += dt * 9.5f;
        } else {
            bobPhase += dt * 1.6f; // subtle idle breathing
        }

        // Minigun barrel rotation
        if (current == WEAPON_MINIGUN) {
            if (holdingFire) {
                barrelSpinSpeed = 980.0f;
            } else {
                barrelSpinSpeed -= dt * 520.0f;
                if (barrelSpinSpeed < 0.0f) barrelSpinSpeed = 0.0f;
            }
            barrelSpinAngle += barrelSpinSpeed * dt;
            if (barrelSpinAngle >= 360.0f) barrelSpinAngle -= 360.0f;
        }

        // Update active explosion effects
        for (size_t i = 0; i < explosions.size(); ++i) {
            if (!explosions[i].active) continue;
            explosions[i].age += dt;
            if (explosions[i].age >= explosions[i].maxAge) {
                explosions[i].active = false;
            }
        }
    }

    std::vector<RocketProjectile>& getRockets() { return rockets; }
    const std::vector<ExplosionEffect>& getExplosions() const { return explosions; }

    void renderWorldProjectilesAndExplosions() const {
        // Active RPG rockets + flame trails
        for (size_t i = 0; i < rockets.size(); ++i) {
            const RocketProjectile& r = rockets[i];
            if (!r.active) continue;

            // Glowing trail spheres
            glPushAttrib(GL_ENABLE_BIT);
            glDisable(GL_LIGHTING);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            for (size_t t = 0; t < r.trail.size(); ++t) {
                const float alpha = 1.0f - (r.trail[t].age / 0.35f);
                if (alpha <= 0.0f) continue;
                glPushMatrix();
                glTranslatef(r.trail[t].x, r.trail[t].y, r.trail[t].z);
                glColor4f(1.0f, 0.55f * alpha, 0.12f, alpha * 0.85f);
                glutSolidSphere(0.14f + r.trail[t].age * 0.55f, 8, 8);
                glPopMatrix();
            }
            glPopAttrib();

            // Rocket body
            glPushMatrix();
            glTranslatef(r.x, r.y, r.z);
            const float yaw = std::atan2(r.vx, r.vz) * 180.0f / 3.1415926f;
            const float horiz = std::sqrt(r.vx * r.vx + r.vz * r.vz);
            const float pitch = -std::atan2(r.vy, horiz) * 180.0f / 3.1415926f;
            glRotatef(yaw, 0.0f, 1.0f, 0.0f);
            glRotatef(pitch, 1.0f, 0.0f, 0.0f);

            glColor3f(0.28f, 0.34f, 0.24f);
            glPushMatrix();
            glScalef(0.11f, 0.11f, 0.65f);
            glutSolidCube(1.0);
            glPopMatrix();

            // Glowing exhaust core
            glPushAttrib(GL_ENABLE_BIT);
            glDisable(GL_LIGHTING);
            glColor3f(1.0f, 0.85f, 0.25f);
            glTranslatef(0.0f, 0.0f, -0.38f);
            glutSolidSphere(0.14, 8, 8);
            glPopAttrib();
            glPopMatrix();
        }

        // Expanding 3D explosions
        glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        for (size_t i = 0; i < explosions.size(); ++i) {
            const ExplosionEffect& ex = explosions[i];
            if (!ex.active) continue;
            const float u = ex.age / ex.maxAge;
            const float radius = 0.6f + u * ex.maxRadius;
            const float alpha = 1.0f - u;

            glPushMatrix();
            glTranslatef(ex.x, ex.y, ex.z);

            // Outer fiery blast sphere
            glColor4f(1.0f, 0.36f * alpha, 0.05f, alpha * 0.65f);
            glutSolidSphere(radius, 18, 18);

            // Bright inner core
            glColor4f(1.0f, 0.92f, 0.55f, alpha * 0.85f);
            glutSolidSphere(radius * 0.52f, 14, 14);
            glPopMatrix();
        }
        glDepthMask(GL_TRUE);
        glPopAttrib();
    }

    // Render detailed multi-part 3D gun viewmodel in camera space
    void renderViewmodel(const textures::TextureManager& texMgr, bool isMoving) const {
        if (isSniperZoomed()) {
            return; // Hide 3D weapon when looking through sniper scope
        }

        // Clear depth so viewmodel never clips into arena walls
        glClear(GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();

        // Subtle metallic specular highlights on weapons
        glPushAttrib(GL_LIGHTING_BIT | GL_ENABLE_BIT);
        const GLfloat spec[] = { 0.85f, 0.88f, 0.95f, 1.0f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
        glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 72.0f);

        // Local light so gun metal stays readable even in pitch-dark fog
        const GLfloat vmLightPos[] = { 0.4f, 0.8f, 0.6f, 0.0f };
        glLightfv(GL_LIGHT0, GL_POSITION, vmLightPos);

        const float bobAmp = isMoving ? 0.018f : 0.004f;
        const float bobX = std::cos(bobPhase) * bobAmp;
        const float bobY = std::fabs(std::sin(bobPhase)) * bobAmp;

        glTranslatef(0.30f + bobX, -0.28f - bobY, -0.62f + recoilOffset);
        glRotatef(recoilOffset * 42.0f, 1.0f, 0.0f, 0.0f);

        glEnable(GL_TEXTURE_2D);
        texMgr.bind(textures::TEX_GUNMETAL);

        switch (current) {
            case WEAPON_PISTOL:        drawPistol(); break;
            case WEAPON_ASSAULT_RIFLE: drawAssaultRifle(); break;
            case WEAPON_MINIGUN:       drawMinigun(); break;
            case WEAPON_SNIPER:        drawSniperRifle(); break;
            case WEAPON_RPG7:          drawRpg7(); break;
        }

        glDisable(GL_TEXTURE_2D);

        // Crisp 3D muzzle flash when firing
        if (muzzleFlashTimer > 0.0f) {
            drawMuzzleFlash();
        }

        glPopAttrib();
        glPopMatrix();
    }

private:
    WeaponType current;
    float cooldownTimer;
    float recoilOffset;
    float muzzleFlashTimer;
    float barrelSpinAngle;
    float barrelSpinSpeed;
    float bobPhase;
    bool sniperZoomed;

    std::vector<RocketProjectile> rockets;
    std::vector<ExplosionEffect> explosions;

    static void drawBox(float sx, float sy, float sz) {
        glPushMatrix();
        glScalef(sx, sy, sz);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    static void drawCylinderZ(float radius, float length, int slices) {
        GLUquadric* q = gluNewQuadric();
        gluQuadricTexture(q, GL_TRUE);
        gluCylinder(q, radius, radius, length, slices, 1);
        gluDeleteQuadric(q);
    }

    void drawPistol() const {
        // Upper tactical slide
        glColor3f(0.45f, 0.48f, 0.54f);
        glPushMatrix();
        glTranslatef(0.0f, 0.06f, -0.04f);
        drawBox(0.075f, 0.07f, 0.34f);
        glPopMatrix();

        // Lower frame
        glColor3f(0.24f, 0.26f, 0.30f);
        glPushMatrix();
        glTranslatef(0.0f, 0.01f, -0.02f);
        drawBox(0.068f, 0.045f, 0.30f);
        glPopMatrix();

        // Barrel muzzle
        glColor3f(0.20f, 0.22f, 0.26f);
        glPushMatrix();
        glTranslatef(0.0f, 0.06f, -0.25f);
        drawCylinderZ(0.018f, 0.08f, 10);
        glPopMatrix();

        // Angled grip
        glColor3f(0.18f, 0.19f, 0.22f);
        glPushMatrix();
        glTranslatef(0.0f, -0.09f, 0.09f);
        glRotatef(16.0f, 1.0f, 0.0f, 0.0f);
        drawBox(0.062f, 0.18f, 0.085f);
        glPopMatrix();

        // Tritium green front/rear iron sights
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.15f, 0.95f, 0.35f);
        glPushMatrix();
        glTranslatef(0.0f, 0.102f, -0.19f);
        drawBox(0.012f, 0.014f, 0.014f);
        glPopMatrix();
        glEnable(GL_TEXTURE_2D);
    }

    void drawAssaultRifle() const {
        // Upper & lower receiver
        glColor3f(0.36f, 0.39f, 0.44f);
        glPushMatrix();
        glTranslatef(0.0f, 0.03f, 0.0f);
        drawBox(0.085f, 0.11f, 0.44f);
        glPopMatrix();

        // Handguard / rail
        glColor3f(0.26f, 0.28f, 0.32f);
        glPushMatrix();
        glTranslatef(0.0f, 0.035f, -0.34f);
        drawBox(0.072f, 0.085f, 0.28f);
        glPopMatrix();

        // Long barrel + flash hider
        glColor3f(0.22f, 0.24f, 0.28f);
        glPushMatrix();
        glTranslatef(0.0f, 0.04f, -0.68f);
        drawCylinderZ(0.018f, 0.28f, 12);
        glPopMatrix();

        // Curved magazine
        glColor3f(0.20f, 0.22f, 0.25f);
        glPushMatrix();
        glTranslatef(0.0f, -0.11f, -0.08f);
        glRotatef(-14.0f, 1.0f, 0.0f, 0.0f);
        drawBox(0.052f, 0.20f, 0.09f);
        glPopMatrix();

        // Pistol grip
        glPushMatrix();
        glTranslatef(0.0f, -0.09f, 0.14f);
        glRotatef(18.0f, 1.0f, 0.0f, 0.0f);
        drawBox(0.055f, 0.15f, 0.075f);
        glPopMatrix();

        // Holographic optic
        glColor3f(0.18f, 0.20f, 0.24f);
        glPushMatrix();
        glTranslatef(0.0f, 0.115f, -0.02f);
        drawBox(0.058f, 0.062f, 0.12f);
        glPopMatrix();
    }

    void drawMinigun() const {
        // Heavy motor housing
        glColor3f(0.32f, 0.35f, 0.38f);
        glPushMatrix();
        glTranslatef(0.0f, -0.02f, 0.05f);
        drawCylinderZ(0.115f, 0.28f, 14);
        glPopMatrix();

        // Top carry handle
        glColor3f(0.20f, 0.22f, 0.25f);
        glPushMatrix();
        glTranslatef(0.0f, 0.13f, 0.12f);
        drawBox(0.035f, 0.03f, 0.22f);
        glPopMatrix();

        // Side ammo drum
        glColor3f(0.28f, 0.32f, 0.24f);
        glPushMatrix();
        glTranslatef(-0.14f, -0.07f, 0.12f);
        drawBox(0.12f, 0.16f, 0.18f);
        glPopMatrix();

        // 6 rotating barrels!
        glPushMatrix();
        glTranslatef(0.0f, -0.02f, -0.58f);
        glRotatef(barrelSpinAngle, 0.0f, 0.0f, 1.0f);
        glColor3f(0.50f, 0.53f, 0.58f);
        const float ringR = 0.062f;
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * (3.1415926f / 3.0f);
            glPushMatrix();
            glTranslatef(std::cos(a) * ringR, std::sin(a) * ringR, 0.0f);
            drawCylinderZ(0.015f, 0.65f, 8);
            glPopMatrix();
        }
        // Barrel clamp discs
        glColor3f(0.24f, 0.26f, 0.30f);
        glTranslatef(0.0f, 0.0f, 0.12f);
        drawCylinderZ(0.088f, 0.03f, 14);
        glTranslatef(0.0f, 0.0f, 0.32f);
        drawCylinderZ(0.088f, 0.03f, 14);
        glPopMatrix();
    }

    void drawSniperRifle() const {
        // Heavy chassis / receiver
        glColor3f(0.30f, 0.33f, 0.36f);
        glPushMatrix();
        glTranslatef(0.0f, 0.02f, 0.02f);
        drawBox(0.08f, 0.095f, 0.48f);
        glPopMatrix();

        // Long fluted barrel
        glColor3f(0.22f, 0.24f, 0.28f);
        glPushMatrix();
        glTranslatef(0.0f, 0.045f, -0.88f);
        drawCylinderZ(0.018f, 0.72f, 12);
        glPopMatrix();

        // Muzzle brake
        glColor3f(0.42f, 0.44f, 0.48f);
        glPushMatrix();
        glTranslatef(0.0f, 0.045f, -0.90f);
        drawBox(0.042f, 0.038f, 0.08f);
        glPopMatrix();

        // Telescopic sniper scope
        glColor3f(0.18f, 0.20f, 0.24f);
        glPushMatrix();
        glTranslatef(0.0f, 0.125f, -0.24f);
        drawCylinderZ(0.030f, 0.38f, 14);
        glPopMatrix();

        // Scope mount rings
        glPushMatrix();
        glTranslatef(0.0f, 0.085f, -0.12f);
        drawBox(0.035f, 0.05f, 0.035f);
        glTranslatef(0.0f, 0.0f, 0.16f);
        drawBox(0.035f, 0.05f, 0.035f);
        glPopMatrix();
    }

    void drawRpg7() const {
        // Main olive/steel launch tube
        glColor3f(0.32f, 0.38f, 0.28f);
        glPushMatrix();
        glTranslatef(0.0f, 0.04f, -0.52f);
        drawCylinderZ(0.055f, 0.92f, 14);
        glPopMatrix();

        // Wooden/polymer heat shield band
        glColor3f(0.45f, 0.28f, 0.16f);
        glPushMatrix();
        glTranslatef(0.0f, 0.04f, -0.18f);
        drawCylinderZ(0.064f, 0.34f, 14);
        glPopMatrix();

        // Front & rear grips
        glColor3f(0.20f, 0.20f, 0.22f);
        glPushMatrix();
        glTranslatef(0.0f, -0.07f, -0.15f);
        drawBox(0.042f, 0.14f, 0.06f);
        glTranslatef(0.0f, 0.0f, 0.22f);
        drawBox(0.042f, 0.14f, 0.06f);
        glPopMatrix();

        // Protruding RPG warhead (hidden while reloading)
        if (cooldownTimer < 0.35f) {
            glColor3f(0.24f, 0.34f, 0.20f);
            glPushMatrix();
            glTranslatef(0.0f, 0.04f, -0.56f);
            glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
            glutSolidCone(0.085, 0.26, 12, 4);
            glPopMatrix();
        }
    }

    void drawMuzzleFlash() const {
        glPushAttrib(GL_ENABLE_BIT);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);

        float zPos = -0.35f;
        float size = 0.12f;
        if (current == WEAPON_ASSAULT_RIFLE) { zPos = -0.74f; size = 0.16f; }
        else if (current == WEAPON_MINIGUN)  { zPos = -0.66f; size = 0.20f; }
        else if (current == WEAPON_SNIPER)   { zPos = -0.96f; size = 0.22f; }
        else if (current == WEAPON_RPG7)     { zPos = -0.62f; size = 0.28f; }

        glPushMatrix();
        glTranslatef(0.0f, 0.04f, zPos);
        glColor4f(1.0f, 0.82f, 0.22f, 0.92f);
        glutSolidSphere(size * 0.55f, 8, 8);

        glColor4f(1.0f, 0.45f, 0.08f, 0.75f);
        for (int i = 0; i < 4; ++i) {
            glRotatef(45.0f, 0.0f, 0.0f, 1.0f);
            glBegin(GL_TRIANGLES);
                glVertex3f(-size * 0.18f, 0.0f, 0.0f);
                glVertex3f( size * 0.18f, 0.0f, 0.0f);
                glVertex3f( 0.0f, size * 1.4f, 0.0f);
                glVertex3f(-size * 0.18f, 0.0f, 0.0f);
                glVertex3f( size * 0.18f, 0.0f, 0.0f);
                glVertex3f( 0.0f,-size * 1.4f, 0.0f);
            glEnd();
        }
        glPopMatrix();
        glPopAttrib();
    }
};

} // namespace weapons

#endif // HORROR_FPS_WEAPONS_H
