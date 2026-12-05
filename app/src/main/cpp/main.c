#include "raylib.h"
#include "raymath.h"
#include <math.h>
#include <cstdlib>
#include <cstdio>

// ============================================================
//  CONSTANTS
// ============================================================
const int SCREEN_W = 1280;
const int SCREEN_H = 720;
const float GRAVITY = 30.0f;
const float FIGHTER_RADIUS = 1.0f;
const float ARENA_RADIUS = 14.0f;
const float PUNCH_RANGE = 3.0f;
const float KICK_RANGE = 3.5f;
const int MAX_PARTICLES = 400;
const int MAX_ROUNDS = 3;

// ============================================================
//  ENUMS
// ============================================================
enum FState { F_IDLE, F_PUNCH, F_KICK, F_SPECIAL, F_BLOCK, F_HIT, F_KO, F_DASH, F_TP_STRIKE, F_POUND };
enum GameState { GS_MENU, GS_CHARSELECT, GS_FIGHT, GS_ROUND_END, GS_MATCH_END };

// ============================================================
//  CHARACTER DEFINITIONS
// ============================================================
struct CharDef {
    const char* name;
    Color color;
    Color accent;
    float maxHealth;
    float maxEnergy;
    float speed;
    float power;
    float specialCost;
    int specialType;      // 0=fireball 1=dash 2=pound 3=teleport
    const char* specialName;
    const char* description;
};

const int NUM_CHARS = 4;
CharDef chars[NUM_CHARS] = {
    {"TITAN",  {60, 120, 200, 255}, {100, 180, 255, 255}, 140, 100, 5.5f, 1.4f, 50, 2, "GROUND POUND", "Heavy tank. High HP, slow."},
    {"BLAZE",  {220, 80, 40, 255},  {255, 150, 50, 255},  100, 120, 7.0f, 1.0f, 35, 0, "FIRE BALL",    "Balanced attacker."},
    {"FROST",  {100, 200, 220, 255},{180, 255, 255, 255}, 110, 110, 6.5f, 1.1f, 40, 1, "ICE DASH",     "Fast dasher with strike."},
    {"SHADOW", {100, 50, 120, 255}, {200, 100, 255, 255},  90, 130, 8.0f, 0.9f, 30, 3, "PHANTOM STRIKE","Glass cannon. Ultra fast."}
};

// ============================================================
//  PARTICLES
// ============================================================
struct Particle {
    Vector3 pos, vel;
    float life, maxLife, size;
    Color color;
    bool active;
};
Particle particles[MAX_PARTICLES];

void SpawnParticle(Vector3 pos, Vector3 vel, Color c, float life, float size) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            particles[i] = {pos, vel, life, life, size, c, true};
            return;
        }
    }
}

void BurstParticles(Vector3 pos, Color c, int count, float speed) {
    for (int i = 0; i < count; i++) {
        Vector3 v = {
            ((rand() % 100) - 50) / 50.0f * speed,
            (rand() % 100) / 50.0f * speed * 0.5f + speed * 0.3f,
            ((rand() % 100) - 50) / 50.0f * speed
        };
        SpawnParticle(pos, v, c, 0.5f + (rand() % 100) / 200.0f, 0.1f + (rand() % 100) / 500.0f);
    }
}

void UpdateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            particles[i].pos.x += particles[i].vel.x * dt;
            particles[i].pos.y += particles[i].vel.y * dt;
            particles[i].pos.z += particles[i].vel.z * dt;
            particles[i].vel.y -= GRAVITY * 0.5f * dt;
            particles[i].life -= dt;
            if (particles[i].life <= 0) particles[i].active = false;
        }
    }
}

void DrawParticles() {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            float t = particles[i].life / particles[i].maxLife;
            Color c = particles[i].color;
            c.a = (unsigned char)(255 * t);
            DrawSphere(particles[i].pos, particles[i].size * t + 0.05f, c);
        }
    }
}

void ClearParticles() {
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
}

// ============================================================
//  FIGHTER
// ============================================================
struct Fighter {
    Vector3 pos, vel;
    float health, maxHealth;
    float energy, maxEnergy;
    float speed, power, specialCost;
    int specialType;
    int facing;
    Color color, accent;
    int charIndex;
    FState state;
    float stateTimer, cooldown, hitFlash, animTime, attackAnim;
    bool isAI, hitReg;
    float aiTimer;
    int wins;
    bool projActive;
    Vector3 projPos, projVel;
    float projLife;
};

// ============================================================
//  GAME GLOBALS
// ============================================================
GameState gs = GS_MENU;
int playerCharIndex = 0;
int enemyCharIndex = 1;
int selCursor = 0;
Fighter player, enemy;
int roundNum = 1;
float roundEndTimer = 0;
float shakeAmount = 0;
int comboCount = 0;
float comboTimer = 0;
int matchWinner = 0;
Camera3D camera;
float camDist = 18.0f;
float camHeight = 9.0f;

float RandF() { return (float)(rand() % 1000) / 1000.0f; }
float DistXZ(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return sqrtf(dx*dx + dz*dz);
}

// ============================================================
//  INIT
// ============================================================
void InitFighter(Fighter& f, int charIdx, Vector3 startPos, bool ai) {
    CharDef& cd = chars[charIdx];
    f.charIndex = charIdx;
    f.pos = startPos;
    f.vel = {0, 0, 0};
    f.health = f.maxHealth = cd.maxHealth;
    f.energy = f.maxEnergy = cd.maxEnergy;
    f.speed = cd.speed;
    f.power = cd.power;
    f.specialCost = cd.specialCost;
    f.specialType = cd.specialType;
    f.color = cd.color;
    f.accent = cd.accent;
    f.facing = (startPos.x < 0) ? 1 : -1;
    f.state = F_IDLE;
    f.stateTimer = f.cooldown = f.hitFlash = f.attackAnim = 0;
    f.animTime = 0;
    f.isAI = ai;
    f.aiTimer = 0.5f;
    f.wins = 0;
    f.hitReg = false;
    f.projActive = false;
    f.projLife = 0;
}

void ResetRound(Fighter& p, Fighter& e) {
    InitFighter(p, p.charIndex, {-5, 0, 0}, false);
    InitFighter(e, e.charIndex, { 5, 0, 0}, true);
    p.wins = e.wins; p.wins = e.wins; // keep
    comboCount = 0;
    comboTimer = 0;
    ClearParticles();
}

// ============================================================
//  COMBAT
// ============================================================
void ApplyHit(Fighter& att, Fighter& tgt, float dmg, float knockX, float knockY,
              Vector3 hitPos, Color hitColor, float shake) {
    if (tgt.state == F_BLOCK) {
        tgt.energy = fmaxf(0, tgt.energy - 10);
        BurstParticles(hitPos, SKYBLUE, 8, 3);
        shakeAmount = fmaxf(shakeAmount, 0.15f);
        return;
    }
    if (tgt.state == F_KO) return;
    tgt.health -= dmg * att.power;
    tgt.hitFlash = 0.25f;
    tgt.vel.x = knockX * att.facing;
    tgt.vel.y = knockY;
    tgt.energy = fminf(tgt.maxEnergy, tgt.energy + 5);
    BurstParticles(hitPos, hitColor, 15, 6);
    shakeAmount = fmaxf(shakeAmount, shake);
    if (!att.isAI) {
        comboCount++;
        comboTimer = 2.0f;
    }
    if (tgt.health <= 0) {
        tgt.health = 0;
        tgt.state = F_KO;
        tgt.stateTimer = 5.0f;
        BurstParticles(hitPos, YELLOW, 40, 12);
        shakeAmount = 1.2f;
    } else {
        tgt.state = F_HIT;
        tgt.stateTimer = 0.35f;
    }
}

void TrySpecial(Fighter& f, Fighter& opp) {
    if (f.state != F_IDLE) return;
    if (f.cooldown > 0) return;
    if (f.energy < f.specialCost) return;
    f.energy -= f.specialCost;
    f.state = F_SPECIAL;
    f.stateTimer = 0.7f;
    f.cooldown = 0.8f;
    f.hitReg = false;

    if (f.specialType == 0) {           // FIRE BALL
        f.projActive = true;
        f.projPos = f.pos;
        f.projPos.y = 1.5f;
        f.projPos.x += f.facing * 1.5f;
        f.projVel = {(float)f.facing * 22.0f, 0, 0};
        f.projLife = 2.0f;
    } else if (f.specialType == 1) {    // ICE DASH
        f.state = F_DASH;
        f.stateTimer = 0.5f;
    } else if (f.specialType == 2) {    // GROUND POUND
        f.state = F_POUND;
        f.stateTimer = 0.8f;
        f.vel.y = 16.0f;
    } else if (f.specialType == 3) {    // PHANTOM STRIKE
        f.state = F_TP_STRIKE;
        f.stateTimer = 0.5f;
    }
}

void StartAttack(Fighter& f, FState s, float dur, float cost) {
    if (f.state != F_IDLE) return;
    if (f.cooldown > 0) return;
    if (f.energy < cost) return;
    f.state = s;
    f.stateTimer = dur;
    f.energy -= cost;
    f.cooldown = dur + 0.08f;
    f.hitReg = false;
    f.attackAnim = 0;
}

// ============================================================
//  AI
// ============================================================
void UpdateAI(Fighter& f, Fighter& opp, float dt) {
    if (f.state == F_KO || opp.state == F_KO) return;
    float d = DistXZ(f.pos, opp.pos);
    f.aiTimer -= dt;
    if (f.aiTimer > 0) return;
    if (f.state != F_IDLE && f.state != F_BLOCK) return;

    f.aiTimer = 0.15f + RandF() * 0.3f;

    Vector3 dir = {opp.pos.x - f.pos.x, 0, opp.pos.z - f.pos.z};
    float len = sqrtf(dir.x*dir.x + dir.z*dir.z);
    if (len > 0.01f) { dir.x /= len; dir.z /= len; }

    if (d > 8.0f) {
        if (f.energy >= f.specialCost && RandF() < 0.2f) {
            TrySpecial(f, opp);
        } else {
            f.vel.x += dir.x * f.speed * 4.5f;
            f.vel.z += dir.z * f.speed * 4.5f;
        }
    } else if (d > 4.0f) {
        float r = RandF();
        if (r < 0.25f && f.energy >= f.specialCost) {
            TrySpecial(f, opp);
        } else if (r < 0.7f) {
            f.vel.x += dir.x * f.speed * 5.0f;
            f.vel.z += dir.z * f.speed * 5.0f;
        } else {
            StartAttack(f, F_KICK, 0.4f, 10);
        }
    } else {
        float r = RandF();
        if (r < 0.35f) StartAttack(f, F_PUNCH, 0.3f, 5);
        else if (r < 0.6f) StartAttack(f, F_KICK, 0.4f, 10);
        else if (r < 0.8f && f.energy >= f.specialCost) TrySpecial(f, opp);
        else { f.state = F_BLOCK; f.stateTimer = 0.5f; }
    }
}

// ============================================================
//  FIGHTER UPDATE
// ============================================================
void UpdateFighter(Fighter& f, Fighter& opp, float dt) {
    f.animTime += dt;
    if (f.cooldown > 0) f.cooldown -= dt;
    if (f.hitFlash > 0) f.hitFlash -= dt;
    if (f.stateTimer > 0) f.stateTimer -= dt;
    if (f.attackAnim < 1.0f) f.attackAnim += dt * 4.0f;
    if (f.state == F_IDLE) f.energy = fminf(f.maxEnergy, f.energy + 8.0f * dt);

    if (opp.pos.x > f.pos.x) f.facing = 1;
    else if (opp.pos.x < f.pos.x) f.facing = -1;

    f.vel.y -= GRAVITY * dt;
    f.pos.y += f.vel.y * dt;
    if (f.pos.y <= 0) { f.pos.y = 0; f.vel.y = 0; }
    f.vel.x *= 0.85f;
    f.vel.z *= 0.85f;
    f.pos.x += f.vel.x * dt;
    f.pos.z += f.vel.z * dt;

    float dc = sqrtf(f.pos.x*f.pos.x + f.pos.z*f.pos.z);
    if (dc > ARENA_RADIUS - 1) {
        float s = (ARENA_RADIUS - 1) / dc;
        f.pos.x *= s; f.pos.z *= s;
    }

    if (f.stateTimer <= 0 && f.state != F_IDLE && f.state != F_KO
        && f.state != F_DASH && f.state != F_TP_STRIKE) {
        f.state = F_IDLE;
    }

    // ---- DASH ---- (special 1)
    if (f.state == F_DASH) {
        f.vel.x = f.facing * 28.0f;
        if (f.stateTimer <= 0) f.state = F_IDLE;
        if (!f.hitReg && DistXZ(f.pos, opp.pos) < 2.0f && opp.state != F_KO) {
            Vector3 hp = {(f.pos.x+opp.pos.x)/2, 1.5f, (f.pos.z+opp.pos.z)/2};
            ApplyHit(f, opp, 18, 8, 5, hp, f.accent, 0.6f);
            f.hitReg = true;
        }
    }

    // ---- TP STRIKE ---- (special 3)
    if (f.state == F_TP_STRIKE) {
        if (f.stateTimer > 0.25f) {
            f.pos.x = opp.pos.x - f.facing * 1.6f;
            f.pos.z = opp.pos.z;
        } else if (!f.hitReg) {
            if (DistXZ(f.pos, opp.pos) < 3.5f && opp.state != F_KO) {
                Vector3 hp = {(f.pos.x+opp.pos.x)/2, 1.5f, (f.pos.z+opp.pos.z)/2};
                ApplyHit(f, opp, 26, 6, 3, hp, f.accent, 0.9f);
                f.hitReg = true;
            }
        }
    }

    // ---- POUND ---- (special 2)
    if (f.state == F_POUND) {
        if (f.stateTimer <= 0.3f && !f.hitReg) {
            if (DistXZ(f.pos, opp.pos) < 6.0f && opp.state != F_KO) {
                Vector3 hp = f.pos; hp.y = 0.5f;
                ApplyHit(f, opp, 32, 12, 8, hp, ORANGE, 1.3f);
            }
            for (int i = 0; i < 24; i++) {
                float a = i * 6.283f / 24;
                Vector3 v = {cosf(a)*12, 4, sinf(a)*12};
                SpawnParticle(f.pos, v, ORANGE, 0.7f, 0.3f);
            }
            shakeAmount = 1.4f;
            f.hitReg = true;
        }
    }

    // ---- Normal attacks ----
    float d = DistXZ(f.pos, opp.pos);
    bool facingOpp = (opp.pos.x - f.pos.x) * f.facing > 0;

    if (!f.hitReg && facingOpp && opp.state != F_KO) {
        if (f.state == F_PUNCH && f.stateTimer < 0.25f && f.stateTimer > 0.1f && d < PUNCH_RANGE) {
            Vector3 hp = {(f.pos.x+opp.pos.x)/2, 1.5f, (f.pos.z+opp.pos.z)/2};
            ApplyHit(f, opp, 8, 400, 0, hp, YELLOW, 0.3f);
            f.hitReg = true;
        }
        if (f.state == F_KICK && f.stateTimer < 0.35f && f.stateTimer > 0.15f && d < KICK_RANGE) {
            Vector3 hp = {(f.pos.x+opp.pos.x)/2, 1.2f, (f.pos.z+opp.pos.z)/2};
            ApplyHit(f, opp, 14, 600, 2, hp, RED, 0.5f);
            f.hitReg = true;
        }
    }

    // ---- Projectile ----
    if (f.projActive) {
        f.projPos.x += f.projVel.x * dt;
        f.projPos.y += f.projVel.y * dt;
        f.projPos.z += f.projVel.z * dt;
        f.projLife -= dt;
        SpawnParticle(f.projPos, {0,0,0}, f.accent, 0.2f, 0.25f);
        if (DistXZ(f.projPos, opp.pos) < 1.5f && opp.state != F_KO) {
            ApplyHit(f, opp, 22, 700, 3, f.projPos, f.accent, 0.7f);
            BurstParticles(f.projPos, f.accent, 25, 9);
            f.projActive = false;
        }
        if (f.projLife <= 0) f.projActive = false;
    }

    // ---- Push apart ----
    if (d < FIGHTER_RADIUS * 2) {
        float push = (f.pos.x < opp.pos.x) ? -1 : 1;
        f.pos.x += push * 5.0f * dt;
    }
}

// ============================================================
//  3D DRAWING — FIGHTER
// ============================================================
void DrawFighter3D(Fighter& f) {
    Color c = f.color;
    if (f.hitFlash > 0) c = WHITE;
    if (f.state == F_KO) {
        // lying flat on ground
        DrawCube((Vector3){f.pos.x, 0.4f, f.pos.z + f.facing*0.5f}, 1.6f, 0.5f, 1.2f, c);
        DrawSphere((Vector3){f.pos.x - f.facing*1.2f, 0.4f, f.pos.z + f.facing*0.5f}, 0.35f, (Color){225,190,150,255});
        return;
    }

    float bob = (f.state == F_IDLE) ? sinf(f.animTime * 4) * 0.06f : 0;
    float y = f.pos.y + bob;

    // Shadow
    DrawCylinder((Vector3){f.pos.x, 0.02f, f.pos.z}, 1.3f, 1.3f, 0.02f, 16, Fade(BLACK, 0.45f));

    // Legs
    float legSpread = 0.28f;
    DrawCube((Vector3){f.pos.x - legSpread, y + 0.45f, f.pos.z}, 0.32f, 0.9f, 0.32f, c);
    DrawCube((Vector3){f.pos.x + legSpread, y + 0.45f, f.pos.z}, 0.32f, 0.9f, 0.32f, c);

    // Torso
    DrawCube((Vector3){f.pos.x, y + 1.35f, f.pos.z}, 0.9f, 0.9f, 0.55f, c);

    // Head
    DrawSphere((Vector3){f.pos.x, y + 2.15f, f.pos.z}, 0.36f, (Color){225, 190, 150, 255});
    // Eyes (facing direction)
    DrawSphere((Vector3){f.pos.x + f.facing*0.15f, y + 2.2f, f.pos.z + 0.25f}, 0.07f, BLACK);
    DrawSphere((Vector3){f.pos.x + f.facing*0.15f, y + 2.2f, f.pos.z - 0.25f}, 0.07f, BLACK);

    // Arms & fists — varies by state
    if (f.state == F_PUNCH) {
        float ext = 1.0f - (f.stateTimer > 0 ? f.stateTimer / 0.3f : 0);
        float reach = 0.5f + ext * 1.0f;
        DrawCube((Vector3){f.pos.x + f.facing*reach, y + 1.5f, f.pos.z}, 1.2f, 0.24f, 0.24f, c);
        DrawSphere((Vector3){f.pos.x + f.facing*(reach+0.55f), y + 1.5f, f.pos.z}, 0.22f, f.accent);
        // other arm at side
        DrawCube((Vector3){f.pos.x - f.facing*0.6f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
    } else if (f.state == F_KICK) {
        float ext = 1.0f - (f.stateTimer > 0 ? f.stateTimer / 0.4f : 0);
        float reach = 0.4f + ext * 1.3f;
        DrawCube((Vector3){f.pos.x + f.facing*reach, y + 0.7f, f.pos.z}, 1.4f, 0.28f, 0.32f, c);
        DrawSphere((Vector3){f.pos.x + f.facing*(reach+0.6f), y + 0.7f, f.pos.z}, 0.24f, f.accent);
        DrawCube((Vector3){f.pos.x - f.facing*0.55f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
        DrawCube((Vector3){f.pos.x + f.facing*0.55f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
    } else if (f.state == F_BLOCK) {
        DrawCube((Vector3){f.pos.x + f.facing*0.55f, y + 1.5f, f.pos.z}, 0.35f, 1.0f, 0.7f, Fade(SKYBLUE, 0.8f));
        DrawCube((Vector3){f.pos.x - f.facing*0.6f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
    } else if (f.state == F_SPECIAL || f.state == F_POUND) {
        // arms raised, glow
        DrawCube((Vector3){f.pos.x - 0.65f, y + 1.9f, f.pos.z}, 0.24f, 1.0f, 0.24f, c);
        DrawCube((Vector3){f.pos.x + 0.65f, y + 1.9f, f.pos.z}, 0.24f, 1.0f, 0.24f, c);
        DrawSphere((Vector3){f.pos.x - 0.65f, y + 2.45f, f.pos.z}, 0.25f, f.accent);
        DrawSphere((Vector3){f.pos.x + 0.65f, y + 2.45f, f.pos.z}, 0.25f, f.accent);
        DrawSphereWires((Vector3){f.pos.x, y + 1.5f, f.pos.z}, 1.6f, 10, 10, f.accent);
    } else {
        // idle
        DrawCube((Vector3){f.pos.x - 0.6f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
        DrawCube((Vector3){f.pos.x + 0.6f, y + 1.45f, f.pos.z}, 0.24f, 0.8f, 0.24f, c);
        DrawSphere((Vector3){f.pos.x - 0.6f, y + 1.0f, f.pos.z}, 0.20f, f.accent);
        DrawSphere((Vector3){f.pos.x + 0.6f, y + 1.0f, f.pos.z}, 0.20f, f.accent);
    }

    // Projectile
    if (f.projActive) {
        DrawSphere(f.projPos, 0.55f, f.accent);
        DrawSphereWires(f.projPos, 0.85f, 8, 8, YELLOW);
    }
}

// ============================================================
//  ARENA
// ============================================================
void DrawArena() {
    // Ground
    DrawPlane((Vector3){0, 0, 0}, (Vector2){80, 80}, (Color){35, 30, 45, 255});

    // Ring platform
    DrawCylinder((Vector3){0, 0.15f, 0}, ARENA_RADIUS, ARENA_RADIUS, 0.3f, 48, (Color){90, 65, 50, 255});
    DrawCylinderWires((Vector3){0, 0.15f, 0}, ARENA_RADIUS, ARENA_RADIUS, 0.3f, 48, (Color){200, 170, 100, 255});

    // Ring canvas pattern
    for (int r = 3; r < ARENA_RADIUS - 1; r += 3) {
        DrawCylinderWires((Vector3){0, 0.16f, 0}, r, r, 0.01f, 32, Fade(BLACK, 0.3f));
    }

    // Posts (4 corners of a square that circumscribes ring)
    float pr = ARENA_RADIUS - 0.5f;
    float px = pr * 0.707f;
    Vector3 posts[4] = {
        {-px, 0,  px}, { px, 0,  px},
        { px, 0, -px}, {-px, 0, -px}
    };
    for (int i = 0; i < 4; i++) {
        DrawCylinder((Vector3){posts[i].x, 0, posts[i].z}, 0.25f, 0.3f, 5.0f, 12, (Color){150, 30, 30, 255});
        DrawSphere((Vector3){posts[i].x, 5.2f, posts[i].z}, 0.35f, GOLD);
    }
    // Ropes
    Color ropeCols[3] = {RED, WHITE, BLUE};
    float heights[3] = {1.5f, 2.7f, 3.9f};
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        for (int h = 0; h < 3; h++) {
            Vector3 a = {posts[i].x, heights[h], posts[i].z};
            Vector3 b = {posts[j].x, heights[h], posts[j].z};
            DrawCylinderEx(a, b, 0.08f, 0.08f, 8, ropeCols[h]);
        }
    }
}

// ============================================================
//  CAMERA
// ============================================================
void UpdateCam() {
    Vector3 target = {(player.pos.x + enemy.pos.x) / 2, 1.6f, (player.pos.z + enemy.pos.z) / 2};
    float dx = enemy.pos.x - player.pos.x;
    float dz = enemy.pos.z - player.pos.z;
    float dist = sqrtf(dx*dx + dz*dz);
    float targetDist = fmaxf(14.0f, dist + 10.0f);
    camDist += (targetDist - camDist) * 0.05f;

    Vector3 off = {0, camHeight, camDist};
    if (shakeAmount > 0.01f) {
        off.x += (RandF() - 0.5f) * shakeAmount;
        off.y += (RandF() - 0.5f) * shakeAmount;
        off.z += (RandF() - 0.5f) * shakeAmount;
    }
    camera.position = {target.x + off.x, tar
