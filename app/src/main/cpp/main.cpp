#include "raymob.h"
#include "raymath.h"
#include "rlgl.h"
#include <vector>
#include <cmath>

struct Particle { Vector3 pos, vel; Color col; float sz, life, maxL; };
struct Shockwave { Vector3 pos; float r, maxR, life; Color col; };
struct WaveShot { Vector3 pos, vel; bool active; float life; };

enum State { IDLE, MOVE, ATK, BLK, SLAM, FIN, STUN, KO };
struct Wrestler {
    Vector3 pos, vel;
    float ang, hp, maxHp, en, timer, anim, flash;
    bool hitReg, isP;
    State st;
    Color c1, c2;
};

static float ClampF(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

void DrawArena(float t, float fl) {
    float h = 6.2f, y = 1.0f;
    DrawCube({0, 0.42f, 0}, h * 2.1f, 0.84f, h * 2.1f, {20, 28, 52, 255});
    DrawCube({0, 0.50f, 0}, h * 2.14f, 0.16f, h * 2.14f, {215, 165, 35, 255});
    DrawCube({0, y - 0.06f, 0}, h * 2.0f, 0.12f, h * 2.0f, {230, 234, 242, 255});

    DrawCylinder({0, y + 0.02f, 0}, 2.2f, 2.2f, 0.02f, 32, {25, 45, 95, 255});
    DrawCylinder({0, y + 0.05f, 0}, 1.5f, 1.5f, 0.02f, 32, {200, 35, 45, 255});
    DrawCylinder({0, y + 0.08f, 0}, 0.9f, 0.9f, 0.02f, 32, {240, 190, 40, 255});

    Vector3 cr[4] = {{-h, y, -h}, {h, y, -h}, {h, y, h}, {-h, y, h}};
    Color rc[3] = {{220, 45, 55, 255}, {245, 245, 250, 255}, {35, 110, 235, 255}};
    for (int i = 0; i < 4; i++) {
        DrawCylinder({cr[i].x, y + 0.9f, cr[i].z}, 0.16f, 0.16f, 2.0f, 10, {180, 190, 205, 255});
        for (int r = 0; r < 3; r++) {
            float ry = y + 0.55f + r * 0.45f;
            Vector3 a = cr[i], b = cr[(i + 1) % 4];
            a.y = ry; b.y = ry;
            DrawCylinderEx(a, b, 0.045f, 0.045f, 8, rc[r]);
        }
    }
    DrawPlane({0, -0.05f, 0}, {50, 50}, {12, 14, 24, 255});
    DrawCube({0, 5.0f, -16.5f}, 11.0f, 6.0f, 0.5f, {15, 20, 35, 255});
    unsigned char g = (unsigned char)(160 + 75 * sinf(t * 3.0f));
    DrawCube({0, 5.0f, -16.1f}, 9.8f, 4.8f, 0.12f, {40, 120, g, 255});

    for (int z = -12; z <= 12; z += 2) {
        for (int x = -14; x <= 14; x += 2) {
            if (fabsf((float)x) < 8.5f && fabsf((float)z) < 8.5f) continue;
            float b = 0.25f * fabsf(sinf(t * 4.5f + x * 0.7f + z * 0.5f));
            Color sc = ((x + z) % 2 == 0) ? Color{200, 50, 60, 255} : Color{40, 110, 220, 255};
            DrawCube({(float)x, 0.65f + b, (float)z}, 0.6f, 1.1f, 0.6f, sc);
            DrawSphere({(float)x, 1.50f + b, (float)z}, 0.24f, {210, 175, 145, 255});
        }
    }

    rlDisableDepthMask();
    float sw = sinf(t * 1.1f) * 2.5f;
    unsigned char ba = (unsigned char)(26 + fl * 45);
    DrawCylinderEx({-8, 14, -8}, {sw, 1, 0}, 0.3f, 3.8f, 12, {80, 180, 255, ba});
    DrawCylinderEx({ 8, 14, -8}, {-sw, 1, 0}, 0.3f, 3.8f, 12, {255, 190, 80, ba});
    rlEnableDepthMask();
}

void DrawWrestler(const Wrestler& w, float t) {
    rlPushMatrix();
    rlTranslatef(w.pos.x, w.pos.y, w.pos.z);
    rlRotatef(w.ang * RAD2DEG, 0, 1, 0);

    float leg = 0, ra = -25, la = -25, lean = 0, by = 0;
    if (w.st == IDLE) { by = 0.05f * sinf(w.anim * 5); ra = -35 + 8 * sinf(w.anim * 5); }
    else if (w.st == MOVE) { leg = 38 * sinf(w.anim * 11); ra = -30 - 30 * sinf(w.anim * 11); la = -30 + 30 * sinf(w.anim * 11); }
    else if (w.st == ATK) { float p = 1.0f - (w.timer / 0.35f); ra = -95 * sinf(p * PI); lean = 18 * sinf(p * PI); }
    else if (w.st == BLK) { ra = -75; la = -75; lean = -10; }
    else if (w.st == SLAM) { ra = -140; la = -140; lean = 25; }
    else if (w.st == FIN) { ra = -160; la = -160; lean = 35 * sinf(t * 20); }
    else if (w.st == STUN) { lean = -28; ra = 20; la = 20; }
    else if (w.st == KO) { rlTranslatef(0, 0.25f, 0); rlRotatef(-90, 1, 0, 0); }

    Color sk = w.flash > 0 ? WHITE : Color{230, 185, 145, 255};
    Color g1 = w.flash > 0 ? RED : w.c1;
    Color g2 = w.flash > 0 ? ORANGE : w.c2;

    rlTranslatef(0, by, 0);

    for (int s = -1; s <= 1; s += 2) {
        rlPushMatrix();
        rlTranslatef(s * 0.22f, 0.75f, 0);
        rlRotatef(s * leg, 1, 0, 0);
        DrawCube({0, -0.35f, 0}, 0.28f, 0.70f, 0.28f, sk);
        DrawCube({0, -0.64f, 0.05f}, 0.32f, 0.26f, 0.38f, g2);
        rlPopMatrix();
    }

    rlPushMatrix();
    rlTranslatef(0, 0.85f, 0);
    rlRotatef(lean, 1, 0, 0);
    DrawCube({0, 0.05f, 0}, 0.72f, 0.30f, 0.44f, g1);
    DrawCube({0, 0.24f, 0}, 0.78f, 0.10f, 0.48f, {245, 200, 45, 255});
    DrawCube({0, 0.60f, 0}, 0.84f, 0.58f, 0.48f, sk);
    DrawSphere({-0.48f, 0.82f, 0}, 0.22f, g1);
    DrawSphere({ 0.48f, 0.82f, 0}, 0.22f, g1);
    DrawSphere({0, 1.18f, 0}, 0.26f, sk);
    DrawCylinder({0, 1.27f, 0}, 0.28f, 0.28f, 0.11f, 14, g1);
    DrawSphere({-0.09f, 1.18f, 0.24f}, 0.045f, w.isP ? SKYBLUE : RED);
    DrawSphere({ 0.09f, 1.18f, 0.24f}, 0.045f, w.isP ? SKYBLUE : RED);

    for (int s = -1; s <= 1; s += 2) {
        rlPushMatrix();
        rlTranslatef(s * 0.56f, 0.78f, 0);
        rlRotatef(s < 0 ? la : ra, 1, 0, 0);
        DrawCube({0, -0.32f, 0}, 0.24f, 0.64f, 0.24f, sk);
        DrawSphere({0, -0.66f, 0}, 0.16f, g2);
        rlPopMatrix();
    }
    if (w.st == BLK) {
        rlDisableDepthMask();
        DrawSphere({0, 0.55f, 0.35f}, 0.95f, {80, 200, 255, 65});
        rlEnableDepthMask();
    }
    rlPopMatrix();

    if (w.en >= 100 && w.st != KO) {
        rlDisableDepthMask();
        float ar = 0.85f + 0.12f * sinf(t * 8);
        DrawCylinder({0, 0.08f, 0}, ar, ar * 0.4f, 1.6f, 14, w.isP ? Color{255, 215, 0, 55} : Color{255, 40, 40, 55});
        rlEnableDepthMask();
    }
    rlPopMatrix();
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(0, 0, "3D Wrestling Championship");
    SetTargetFPS(60);

    std::vector<Particle> pts;
    std::vector<Shockwave> sws;
    std::vector<WaveShot> shots;

    auto Burst = [&](Vector3 o, Color c, int n, float sp) {
        for (int i = 0; i < n; i++) {
            float a = (float)GetRandomValue(0, 360) * DEG2RAD;
            float s = sp * ((float)GetRandomValue(40, 120) / 100.0f);
            pts.push_back({o, {cosf(a)*s, (float)GetRandomValue(20, 90)/10.0f, sinf(a)*s}, c, (float)GetRandomValue(8, 22)/100.0f, 0.55f, 0.55f});
        }
    };

    Wrestler p = {}, e = {};
    float s1CD = 0, s2CD = 0, aiCD = 1.2f, shake = 0, cine = 0, flash = 0, comboTimer = 0;
    int combo = 0, wins = 0;
    bool over = false, won = false;

    auto Reset = [&]() {
        p = {{-2.5f, 1, 0}, {0,0,0}, PI/2, 100, 100, 35, 0, 0, 0, false, true, IDLE, {25,115,240,255}, {240,190,35,255}};
        e = {{ 2.5f, 1, 0}, {0,0,0}, -PI/2, 120, 120, 0, 0, 0, 0, false, false, IDLE, {210,35,45,255}, {30,30,35,255}};
        pts.clear(); sws.clear(); shots.clear();
        s1CD = s2CD = shake = cine = flash = comboTimer = 0; combo = 0; aiCD = 1.2f; over = won = false;
    };
    Reset();

    Camera3D cam = {{0, 5, 9}, {0, 2, 0}, {0, 1, 0}, 45, CAMERA_PERSPECTIVE};

    while (!WindowShouldClose()) {
        float dt = ClampF(GetFrameTime(), 0.001f, 0.05f), t = (float)GetTime();
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight(), sc = ClampF(sh / 720.0f, 0.75f, 1.6f);

        Vector2 jC = {125 * sc, sh - 125 * sc}, jK = jC; float jR = 75 * sc, bR = 42 * sc;
        Vector2 bAtk = {sw - 95 * sc, sh - 105 * sc}, bBlk = {sw - 210 * sc, sh - 85 * sc};
        Vector2 bS1 = {sw - 195 * sc, sh - 195 * sc}, bS2 = {sw - 90 * sc, sh - 220 * sc}, bFin = {sw - 295 * sc, sh - 165 * sc};

        std::vector<Vector2> tp;
        for (int i = 0; i < GetTouchPointCount(); i++) tp.push_back(GetTouchPosition(i));
        if (tp.empty() && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) tp.push_back(GetMousePosition());

        Vector2 mv = {0, 0};
        bool pAtk = IsKeyPressed(KEY_J), pBlk = IsKeyDown(KEY_K), pS1 = IsKeyPressed(KEY_L), pS2 = IsKeyPressed(KEY_U), pFin = IsKeyPressed(KEY_SPACE);
        if (IsKeyDown(KEY_W)) mv.y -= 1; if (IsKeyDown(KEY_S)) mv.y += 1;
        if (IsKeyDown(KEY_A)) mv.x -= 1; if (IsKeyDown(KEY_D)) mv.x += 1;

        for (auto& pt : tp) {
            if (Vector2Distance(pt, jC) <= jR * 1.7f) {
                Vector2 d = Vector2Subtract(pt, jC);
                if (Vector2Length(d) > jR) d = Vector2Scale(Vector2Normalize(d), jR);
                jK = Vector2Add(jC, d); mv = {d.x / jR, d.y / jR};
            }
            if (CheckCollisionPointCircle(pt, bAtk, bR)) pAtk = true;
            if (CheckCollisionPointCircle(pt, bBlk, bR)) pBlk = true;
            if (CheckCollisionPointCircle(pt, bS1,  bR)) pS1  = true;
            if (CheckCollisionPointCircle(pt, bS2,  bR)) pS2  = true;
            if (CheckCollisionPointCircle(pt, bFin, bR * 1.15f)) pFin = true;
        }

        Rectangle rstRect = {sw * 0.5f - 130 * sc, sh * 0.58f, 260 * sc, 68 * sc};
        if (over) for (auto& pt : tp) if (CheckCollisionPointRec(pt, rstRect)) { Reset(); break; }

        s1CD = fmaxf(0, s1CD - dt); s2CD = fmaxf(0, s2CD - dt); aiCD = fmaxf(0, aiCD - dt);
        shake = fmaxf(0, shake - dt * 2.5f); flash = fmaxf(0, flash - dt * 2.0f); cine = fmaxf(0, cine - dt);
        if (comboTimer > 0) { comboTimer -= dt; if (comboTimer <= 0) combo = 0; }

        if (!over) {
            p.anim += dt; e.anim += dt;
            if (p.flash > 0) p.flash -= dt; if (e.flash > 0) e.flash -= dt;

            if (p.st == IDLE || p.st == MOVE || p.st == BLK) {
                if (pFin && p.en >= 100) {
                    p.st = FIN; p.timer = 0.85f; p.hitReg = false; p.en = 0; cine = 0.85f; flash = 1;
                    Burst({p.pos.x, p.pos.y + 1, p.pos.z}, GOLD, 30, 7.5f);
                } else if (pS1 && s1CD <= 0 && p.en >= 25) {
                    p.st = SLAM; p.timer = 0.65f; p.hitReg = false; p.en -= 25; s1CD = 3.5f;
                    Vector3 d = Vector3Normalize(Vector3Subtract(e.pos, p.pos));
                    p.vel = {d.x * 8.0f, 9.5f, d.z * 8.0f};
                } else if (pS2 && s2CD <= 0 && p.en >= 20) {
                    p.en -= 20; s2CD = 2.5f; p.st = ATK; p.timer = 0.28f; p.hitReg = true;
                    Vector3 d = Vector3Normalize(Vector3Subtract(e.pos, p.pos));
                    p.ang = atan2f(d.x, d.z);
                    shots.push_back({{p.pos.x, 2, p.pos.z}, Vector3Scale(d, 14), true, 1.5f});
                    Burst({p.pos.x, 2, p.pos.z}, SKYBLUE, 15, 5);
                } else if (pAtk) { p.st = ATK; p.timer = 0.35f; p.hitReg = false; }
                else if (pBlk) { p.st = BLK; }
                else if (Vector2Length(mv) > 0.15f) {
                    p.st = MOVE; p.pos.x += mv.x * 5.4f * dt; p.pos.z += mv.y * 5.4f * dt; p.ang = atan2f(mv.x, mv.y);
                } else p.st = IDLE;
            } else {
                p.timer -= dt;
                if (p.st == ATK && !p.hitReg && p.timer < 0.20f) {
                    p.hitReg = true;
                    if (Vector3Distance(p.pos, e.pos) < 2.3f) {
                        bool bk = (e.st == BLK);
                        e.hp = fmaxf(0, e.hp - (bk ? 3.0f : 10.0f)); e.flash = 0.15f; p.en = fminf(100, p.en + 15);
                        if (!bk) {
                            e.st = STUN; e.timer = 0.28f; shake = 0.25f; combo++; comboTimer = 2.0f;
                            Vector3 kb = Vector3Normalize(Vector3Subtract(e.pos, p.pos));
                            e.pos = Vector3Add(e.pos, Vector3Scale(kb, 0.45f));
                            Burst({e.pos.x, 2, e.pos.z}, ORANGE, 18, 6);
                        }
                    }
                } else if (p.st == SLAM) {
                    p.vel.y -= 26 * dt; p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
                    if (p.pos.y <= 1.0f) {
                        p.pos.y = 1.0f; p.vel = {0,0,0};
                        if (!p.hitReg) {
                            p.hitReg = true; shake = 0.55f;
                            sws.push_back({{p.pos.x, 1.08f, p.pos.z}, 0.4f, 4.5f, 0.45f, SKYBLUE});
                            Burst({p.pos.x, 1.2f, p.pos.z}, SKYBLUE, 35, 8.5f);
                            if (Vector3Distance(p.pos, e.pos) < 3.8f) {
                                e.hp = fmaxf(0, e.hp - 22); e.flash = 0.25f; e.st = STUN; e.timer = 0.55f;
                                combo++; comboTimer = 2.0f;
                            }
                        }
                        p.st = IDLE;
                    }
                } else if (p.st == FIN) {
                    Vector3 d = Vector3Normalize(Vector3Subtract(e.pos, p.pos)); p.ang = atan2f(d.x, d.z);
                    if (p.timer > 0.35f) {
                        p.pos = Vector3Add(p.pos, Vector3Scale(d, 10 * dt));
                        p.pos.y = 1.0f + sinf((0.85f - p.timer) * 6.0f) * 1.8f;
                    } else if (!p.hitReg) {
                        p.hitReg = true; p.pos.y = 1.0f; shake = 1.0f; flash = 1.0f;
                        sws.push_back({{e.pos.x, 1.08f, e.pos.z}, 0.5f, 6.8f, 0.65f, GOLD});
                        Burst({e.pos.x, 1.6f, e.pos.z}, GOLD, 65, 11);
                        if (Vector3Distance(p.pos, e.pos) < 4.5f) {
                            e.hp = fmaxf(0, e.hp - 48); e.flash = 0.4f; e.st = STUN; e.timer = 0.8f;
                            combo += 3; comboTimer = 2.5f;
                        }
                    }
                    if (p.timer <= 0) { p.pos.y = 1.0f; p.st = IDLE; }
                } else if (p.timer <= 0) p.st = IDLE;
            }

            if (e.st == IDLE || e.st == MOVE || e.st == BLK) {
                Vector3 tpv = Vector3Subtract(p.pos, e.pos); float dist = Vector3Length(tpv);
                Vector3 d = dist > 0.01f ? Vector3Scale(tpv, 1.0f / dist) : Vector3{0,0,1}; e.ang = atan2f(d.x, d.z);
                if (dist > 1.85f) { e.st = MOVE; e.pos = Vector3Add(e.pos, Vector3Scale(d, 3.6f * dt)); }
                else if (aiCD <= 0) {
                    int r = GetRandomValue(0, 100);
                    if (r < 20) { e.st = BLK; e.timer = 0.6f; aiCD = 1.0f; }
                    else if (r < 40 && e.en >= 30) { e.en -= 30; e.st = SLAM; e.timer = 0.65f; e.hitReg = false; e.vel = {d.x * 5, 8.5f, d.z * 5}; aiCD = 2.0f; }
                    else { e.st = ATK; e.timer = 0.42f; e.hitReg = false; aiCD = 1.15f; }
                } else e.st = IDLE;
            } else {
                e.timer -= dt;
                if (e.st == ATK && !e.hitReg && e.timer < 0.22f) {
                    e.hitReg = true;
                    if (Vector3Distance(p.pos, e.pos) < 2.2f) {
                        bool bk = (p.st == BLK); p.hp = fmaxf(0, p.hp - (bk ? 2.5f : 8.5f)); p.flash = 0.15f; e.en = fminf(100, e.en + 18);
                        if (!bk) { p.st = STUN; p.timer = 0.25f; shake = 0.25f; Burst({p.pos.x, 2, p.pos.z}, RED, 15, 5.5f); }
                        else { p.en = fminf(100, p.en + 10); Burst({p.pos.x, 2, p.pos.z}, SKYBLUE, 10, 4); }
                    }
                } else if (e.st == SLAM) {
                    e.vel.y -= 26 * dt; e.pos = Vector3Add(e.pos, Vector3Scale(e.vel, dt));
                    if (e.pos.y <= 1.0f) {
                        e.pos.y = 1.0f; e.vel = {0,0,0};
                        if (!e.hitReg) {
                            e.hitReg = true; shake = 0.45f; sws.push_back({{e.pos.x, 1.08f, e.pos.z}, 0.3f, 3.8f, 0.4f, RED});
                            Burst({e.pos.x, 1.2f, e.pos.z}, RED, 25, 7);
                            if (Vector3Distance(p.pos, e.pos) < 3.4f) { p.hp = fmaxf(0, p.hp - (p.st == BLK ? 6.0f : 16.0f)); p.flash = 0.2f; }
                        }
                        e.st = IDLE;
                    }
                } else if (e.timer <= 0) e.st = IDLE;
            }

            p.pos.x = ClampF(p.pos.x, -5.5f, 5.5f); p.pos.z = ClampF(p.pos.z, -5.5f, 5.5f);
            e.pos.x = ClampF(e.pos.x, -5.5f, 5.5f); e.pos.z = ClampF(e.pos.z, -5.5f, 5.5f);
            p.en = fminf(100, p.en + 3.5f * dt);
            if (e.hp <= 0) { e.st = KO; over = true; won = true; wins++; }
            else if (p.hp <= 0) { p.st = KO; over = true; won = false; }
        }

        for (auto& s : shots) {
            if (!s.active) continue;
            s.life -= dt; s.pos = Vector3Add(s.pos, Vector3Scale(s.vel, dt));
            if (s.life <= 0) s.active = false;
            if (Vector3Distance(s.pos, {e.pos.x, 2, e.pos.z}) < 1.3f) {
                s.active = false; e.hp = fmaxf(0, e.hp - 15); e.flash = 0.2f; e.st = STUN; e.timer = 0.35f; shake = 0.35f;
                combo++; comboTimer = 2.0f; Burst(s.pos, SKYBLUE, 25, 7);
            }
        }
        for (int i = (int)pts.size() - 1; i >= 0; i--) {
            pts[i].life -= dt; pts[i].vel.y -= 15 * dt; pts[i].pos = Vector3Add(pts[i].pos, Vector3Scale(pts[i].vel, dt));
            if (pts[i].life <= 0) pts.erase(pts.begin() + i);
        }
        for (int i = (int)sws.size() - 1; i >= 0; i--) {
            sws[i].life -= dt; sws[i].r += (sws[i].maxR - sws[i].r) * 8 * dt;
            if (sws[i].life <= 0) sws.erase(sws.begin() + i);
        }

        Vector3 mid = Vector3Scale(Vector3Add(p.pos, e.pos), 0.5f);
        float cd = cine > 0 ? 5.6f : ClampF(7.8f + Vector3Distance(p.pos, e.pos) * 0.5f, 7.8f, 12.2f);
        Vector3 shk = {shake * GetRandomValue(-100, 100) / 350.0f, shake * GetRandomValue(-100, 100) / 350.0f, 0};
        cam.target = Vector3Add({mid.x, 2.0f, mid.z}, shk);
        cam.position = Vector3Add({mid.x * 0.7f, cine > 0 ? 3.5f : 5.2f, mid.z + cd}, shk);

        BeginDrawing();
        ClearBackground({8, 10, 22, 255});
        BeginMode3D(cam);
            rlMatrixMode(RL_PROJECTION);
            rlLoadIdentity();
            double topP = 0.5 * tan(cam.fovy * 0.5 * DEG2RAD);
            double rightP = topP * (sw / sh);
            rlFrustum(-rightP, rightP, -topP, topP, 0.5, 120.0);
            rlMatrixMode(RL_MODELVIEW);

            DrawArena(t, flash);
            DrawWrestler(p, t);
            DrawWrestler(e, t);
            for (auto& s : shots) if (s.active) { DrawSphere(s.pos, 0.42f, SKYBLUE); }
            for (auto& w : sws) { Color c = w.col; c.a = (unsigned char)(200 * ClampF(w.life / 0.5f, 0, 1)); DrawCylinderWires(w.pos, w.r, w.r, 0.08f, 24, c); }
            for (auto& pt : pts) { Color c = pt.col; c.a = (unsigned char)(255 * ClampF(pt.life / pt.maxL, 0, 1)); DrawSphere(pt.pos, pt.sz, c); }
        EndMode3D();

        if (flash > 0.05f) DrawRectangle(0, 0, (int)sw, (int)sh, {255, 240, 180, (unsigned char)(flash * 90)});
        float bw = sw * 0.36f, bh = 22 * sc, ty = 24 * sc, ex = sw - 24 * sc - bw;
        DrawText(TextFormat("TITAN (WINS: %d)", wins), (int)(24 * sc), (int)(ty - 20 * sc), (int)(18 * sc), SKYBLUE);
        DrawRectangle((int)(24 * sc), (int)ty, (int)bw, (int)bh, {30, 35, 50, 220});
        DrawRectangle((int)(24 * sc), (int)ty, (int)(bw * (p.hp / p.maxHp)), (int)bh, p.hp > 35 ? GREEN : RED);
        DrawRectangle((int)(24 * sc), (int)(ty + bh + 8 * sc), (int)(bw * (p.en / 100.0f)), (int)(12 * sc), p.en >= 100 ? GOLD : Color{0, 200, 255, 255});
        DrawText("SHADOW (AI)", (int)ex, (int)(ty - 20 * sc), (int)(18 * sc), RED);
        DrawRectangle((int)ex, (int)ty, (int)bw, (int)bh, {30, 35, 50, 220});
        DrawRectangle((int)ex, (int)ty, (int)(bw * (e.hp / e.maxHp)), (int)bh, {220, 45, 55, 255});

        if (combo > 1) {
            const char* cTxt = TextFormat("COMBO x%d!", combo);
            int cfs = (int)(26 * sc);
            DrawText(cTxt, (int)(sw * 0.5f - MeasureText(cTxt, cfs) * 0.5f), (int)(65 * sc), cfs, GOLD);
        }

        DrawCircleV(jC, jR, {255, 255, 255, 35}); DrawCircleV(jK, 30 * sc, {100, 190, 255, 180});
        auto Btn = [&](Vector2 c, float r, Color col, const char* lbl) {
            DrawCircleV(c, r, col); DrawCircleLines((int)c.x, (int)c.y, r, WHITE);
            int fs = (int)(16 * sc); DrawText(lbl, (int)(c.x - MeasureText(lbl, fs) * 0.5f), (int)(c.y - fs * 0.5f), fs, WHITE);
        };
        Btn(bAtk, bR, {220, 50, 50, 175}, "HIT");
        Btn(bBlk, bR, {50, 120, 220, 175}, "BLOCK");
        Btn(bS1,  bR, s1CD <= 0 ? Color{230, 150, 20, 195} : Color{80, 80, 90, 140}, "SLAM");
        Btn(bS2,  bR, s2CD <= 0 ? Color{20, 180, 220, 1
