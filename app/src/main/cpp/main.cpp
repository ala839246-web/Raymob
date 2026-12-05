#include "raymob.h"
#include "raymath.h"
#include "rlgl.h"
#include <vector>
#include <cmath>
#include <algorithm>

// ==========================================
// 1. هياكل البيانات (الجسيمات، الموجات، المصارعين)
// ==========================================
struct Particle {
    Vector3 pos;
    Vector3 vel;
    Color color;
    float size;
    float life;
    float maxLife;
};

struct Shockwave {
    Vector3 pos;
    float radius;
    float maxRadius;
    float life;
    Color color;
};

struct EnergyWave {
    Vector3 pos;
    Vector3 vel;
    bool fromPlayer;
    bool active;
    float life;
};

enum WrestlerState {
    STATE_IDLE,
    STATE_MOVE,
    STATE_ATTACK,
    STATE_BLOCK,
    STATE_SKILL_SLAM,
    STATE_FINISHER,
    STATE_HITSTUN,
    STATE_KO
};

struct Wrestler {
    Vector3 pos;
    Vector3 vel;
    float angle;
    float hp;
    float maxHp;
    float energy;       // من 0 إلى 100 (للمهارات والضربة القاضية)
    WrestlerState state;
    float stateTimer;
    float animTime;
    float hitFlash;
    bool hitRegistered;
    Color primaryColor;
    Color secondaryColor;
    bool isPlayer;
};

// ==========================================
// 2. دوال مساعدة للرسم ثلاثي الأبعاد والجمهور
// ==========================================
static float ClampF(float v, float mn, float mx) {
    return (v < mn) ? mn : (v > mx ? mx : v);
}

void DrawArenaEnvironment(float timeSec, float flashIntensity) {
    const float ringHalf = 6.2f;
    const float matY = 1.0f;

    // قاعدة الحلبة (Apron)
    DrawCube({0.0f, 0.45f, 0.0f}, ringHalf * 2.1f, 0.9f, ringHalf * 2.1f, Color{20, 28, 52, 255});
    DrawCube({0.0f, 0.50f, 0.0f}, ringHalf * 2.12f, 0.18f, ringHalf * 2.12f, Color{215, 165, 35, 255});

    // أرضية الحلبة (Mat)
    DrawCube({0.0f, matY - 0.05f, 0.0f}, ringHalf * 2.0f, 0.1f, ringHalf * 2.0f, Color{228, 232, 240, 255});

    // شعار دائري مضيء في منتصف الحلبة
    DrawCylinder({0.0f, matY + 0.005f, 0.0f}, 2.2f, 2.2f, 0.01f, 32, Color{25, 45, 95, 255});
    DrawCylinder({0.0f, matY + 0.01f, 0.0f}, 1.7f, 1.7f, 0.01f, 32, Color{200, 35, 45, 255});
    DrawCylinder({0.0f, matY + 0.015f, 0.0f}, 1.2f, 1.2f, 0.01f, 32, Color{240, 190, 40, 255});

    // الأعمدة الأربعة والوسائد (Turnbuckles)
    Vector3 corners[4] = {
        {-ringHalf, matY, -ringHalf},
        { ringHalf, matY, -ringHalf},
        { ringHalf, matY,  ringHalf},
        {-ringHalf, matY,  ringHalf}
    };
    Color cornerColors[4] = {
        Color{30, 100, 230, 255},
        Color{220, 40, 40, 255},
        Color{220, 40, 40, 255},
        Color{30, 100, 230, 255}
    };

    for (int i = 0; i < 4; i++) {
        Vector3 c = corners[i];
        DrawCylinder({c.x, matY + 0.9f, c.z}, 0.16f, 0.16f, 2.0f, 12, Color{180, 190, 205, 255});
        // وسائد الزوايا
        for (int r = 0; r < 3; r++) {
            float ry = matY + 0.55f + r * 0.45f;
            DrawCube({c.x * 0.96f, ry, c.z * 0.96f}, 0.28f, 0.22f, 0.28f, cornerColors[i]);
        }
    }

    // الحبال الثلاثة المضيئة حول الحلبة
    Color ropeColors[3] = {
        Color{220, 45, 55, 255},
        Color{240, 240, 245, 255},
        Color{35, 110, 235, 255}
    };
    for (int r = 0; r < 3; r++) {
        float ry = matY + 0.55f + r * 0.45f;
        for (int i = 0; i < 4; i++) {
            Vector3 a = corners[i];
            Vector3 b = corners[(i + 1) % 4];
            a.y = ry;
            b.y = ry;
            DrawCylinderEx(a, b, 0.045f, 0.045f, 8, ropeColors[r]);
        }
    }

    // أرضية الصالة المحيطة
    DrawPlane({0.0f, 0.0f, 0.0f}, {50.0f, 50.0f}, Color{12, 14, 24, 255});

    // منصة الدخول والشاشة العملاقة في الخلف (Titantron)
    DrawCube({0.0f, 0.35f, -11.5f}, 6.0f, 0.7f, 10.0f, Color{25, 28, 45, 255});
    DrawCube({0.0f, 5.0f, -16.5f}, 11.0f, 6.0f, 0.5f, Color{15, 20, 35, 255});
    unsigned char glow = (unsigned char)(160 + 75 * sinf(timeSec * 3.0f));
    DrawCube({0.0f, 5.0f, -16.2f}, 9.8f, 4.8f, 0.1f, Color{40, 120, glow, 255});

    // أعمدة نيون على جانبي المنصة
    for (int side = -1; side <= 1; side += 2) {
        DrawCube({side * 6.2f, 4.5f, -16.0f}, 0.5f, 9.0f, 0.5f, Color{240, 180, 30, 255});
    }

    // جمهور متحرك حول الحلبة
    for (int z = -12; z <= 12; z += 2) {
        for (int x = -14; x <= 14; x += 2) {
            if (fabsf((float)x) < 8.5f && fabsf((float)z) < 8.5f) continue;
            if (fabsf((float)x) < 4.0f && z < -6) continue; // ممر الدخول
            float bounce = 0.25f * fabsf(sinf(timeSec * 4.5f + x * 0.7f + z * 0.5f));
            Color shirt = ((x + z) % 4 == 0) ? Color{200, 50, 60, 255}
                        : ((x + z) % 3 == 0) ? Color{40, 110, 220, 255}
                                             : Color{70, 75, 95, 255};
            DrawCube({(float)x, 0.7f + bounce, (float)z}, 0.6f, 1.1f, 0.6f, shirt);
            DrawSphere({(float)x, 1.45f + bounce, (float)z}, 0.25f, Color{210, 175, 145, 255});
        }
    }

    // أضواء كاشفة (Spotlights) سينمائية من الأعلى
    float sway = sinf(timeSec * 1.1f) * 2.5f;
    unsigned char beamAlpha = (unsigned char)(28 + flashIntensity * 45);
    DrawCylinderEx({-8.0f, 14.0f, -8.0f}, {sway, 1.0f, 0.0f}, 0.3f, 3.8f, 12, Color{80, 180, 255, beamAlpha});
    DrawCylinderEx({ 8.0f, 14.0f, -8.0f}, {-sway, 1.0f, 0.0f}, 0.3f, 3.8f, 12, Color{255, 190, 80, beamAlpha});
}

void DrawWrestlerModel(const Wrestler& w, float timeSec) {
    rlPushMatrix();
    rlTranslatef(w.pos.x, w.pos.y, w.pos.z);
    rlRotatef(w.angle * RAD2DEG, 0.0f, 1.0f, 0.0f);

    // حساب حركات الأطراف حسب الحالة
    float legSwing = 0.0f;
    float rArmAngle = -20.0f;
    float lArmAngle = -20.0f;
    float torsoLean = 0.0f;
    float bounceY = 0.0f;

    if (w.state == STATE_IDLE) {
        bounceY = 0.05f * sinf(w.animTime * 5.0f);
        rArmAngle = -35.0f + 8.0f * sinf(w.animTime * 5.0f);
        lArmAngle = -35.0f - 8.0f * sinf(w.animTime * 5.0f);
    } else if (w.state == STATE_MOVE) {
        legSwing = 38.0f * sinf(w.animTime * 11.0f);
        rArmAngle = -30.0f - 30.0f * sinf(w.animTime * 11.0f);
        lArmAngle = -30.0f + 30.0f * sinf(w.animTime * 11.0f);
        bounceY = 0.06f * fabsf(sinf(w.animTime * 11.0f));
    } else if (w.state == STATE_ATTACK) {
        float p = 1.0f - (w.stateTimer / 0.35f);
        rArmAngle = -95.0f * sinf(p * PI);
        torsoLean = 18.0f * sinf(p * PI);
    } else if (w.state == STATE_BLOCK) {
        rArmAngle = -75.0f;
        lArmAngle = -75.0f;
        torsoLean = -10.0f;
    } else if (w.state == STATE_SKILL_SLAM) {
        rArmAngle = -140.0f;
        lArmAngle = -140.0f;
        torsoLean = 25.0f;
    } else if (w.state == STATE_FINISHER) {
        rArmAngle = -160.0f;
        lArmAngle = -160.0f;
        torsoLean = 35.0f * sinf(timeSec * 20.0f);
    } else if (w.state == STATE_HITSTUN) {
        torsoLean = -28.0f;
        rArmAngle = 20.0f;
        lArmAngle = 20.0f;
    } else if (w.state == STATE_KO) {
        rlTranslatef(0.0f, 0.25f, 0.0f);
        rlRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    }

    Color skin = (w.hitFlash > 0.0f) ? WHITE : Color{230, 185, 145, 255};
    Color gear1 = (w.hitFlash > 0.0f) ? RED : w.primaryColor;
    Color gear2 = (w.hitFlash > 0.0f) ? ORANGE : w.secondaryColor;

    // ظل المصارع على الحلبة
    if (w.state != STATE_KO) {
        DrawCylinder({0.0f, 0.02f - (w.pos.y - 1.0f), 0.0f}, 0.65f, 0.65f, 0.02f, 16, Color{0, 0, 0, 90});
    }

    // هالة الطاقة إذا كانت الضربة القاضية جاهزة (100%)
    if (w.energy >= 100.0f && w.state != STATE_KO) {
        float auraR = 0.85f + 0.12f * sinf(timeSec * 8.0f);
        DrawCylinder({0.0f, 0.05f, 0.0f}, auraR, auraR * 0.4f, 1.6f, 16,
                     w.isPlayer ? Color{255, 215, 0, 55} : Color{255, 40, 40, 55});
    }

    rlTranslatef(0.0f, bounceY, 0.0f);

    // الساق اليسرى
    rlPushMatrix();
    rlTranslatef(-0.22f, 0.75f, 0.0f);
    rlRotatef(legSwing, 1.0f, 0.0f, 0.0f);
    DrawCube({0.0f, -0.35f, 0.0f}, 0.28f, 0.72f, 0.28f, skin);
    DrawCube({0.0f, -0.62f, 0.04f}, 0.31f, 0.26f, 0.36f, gear2); // حذاء المصارعة
    rlPopMatrix();

    // الساق اليمنى
    rlPushMatrix();
    rlTranslatef(0.22f, 0.75f, 0.0f);
    rlRotatef(-legSwing, 1.0f, 0.0f, 0.0f);
    DrawCube({0.0f, -0.35f, 0.0f}, 0.28f, 0.72f, 0.28f, skin);
    DrawCube({0.0f, -0.62f, 0.04f}, 0.31f, 0.26f, 0.36f, gear2);
    rlPopMatrix();

    // الجذع + الحزام + الأكتاف + الرأس
    rlPushMatrix();
    rlTranslatef(0.0f, 0.85f, 0.0f);
    rlRotatef(torsoLean, 1.0f, 0.0f, 0.0f);

    // شورت وحزام البطولة
    DrawCube({0.0f, 0.05f, 0.0f}, 0.72f, 0.32f, 0.44f, gear1);
    DrawCube({0.0f, 0.22f, 0.0f}, 0.75f, 0.12f, 0.46f, Color{245, 200, 45, 255});

    // الصدر والعضلات
    DrawCube({0.0f, 0.58f, 0.0f}, 0.84f, 0.62f, 0.48f, skin);
    // دروع الكتف
    DrawSphere({-0.46f, 0.82f, 0.0f}, 0.22f, gear1);
    DrawSphere({ 0.46f, 0.82f, 0.0f}, 0.22f, gear1);

    // الرأس + القناع / العصابة
    DrawSphere({0.0f, 1.15f, 0.0f}, 0.26f, skin);
    DrawCylinder({0.0f, 1.22f, 0.0f}, 0.27f, 0.27f, 0.12f, 16, gear1);
    // العينان المضيئتان
    DrawSphere({-0.09f, 1.16f, 0.23f}, 0.045f, w.isPlayer ? SKYBLUE : RED);
    DrawSphere({ 0.09f, 1.16f, 0.23f}, 0.045f, w.isPlayer ? SKYBLUE : RED);

    // الذراع اليسرى
    rlPushMatrix();
    rlTranslatef(-0.52f, 0.78f, 0.0f);
    rlRotatef(lArmAngle, 1.0f, 0.0f, 0.0f);
    DrawCube({0.0f, -0.32f, 0.0f}, 0.24f, 0.66f, 0.24f, skin);
    DrawSphere({0.0f, -0.66f, 0.0f}, 0.15f, gear2); // قفاز
    rlPopMatrix();

    // الذراع اليمنى
    rlPushMatrix();
    rlTranslatef(0.52f, 0.78f, 0.0f);
    rlRotatef(rArmAngle, 1.0f, 0.0f, 0.0f);
    DrawCube({0.0f, -0.32f, 0.0f}, 0.24f, 0.66f, 0.24f, skin);
    DrawSphere({0.0f, -0.66f, 0.0f}, 0.15f, gear2);
    rlPopMatrix();

    // درع الطاقة عند الدفاع
    if (w.state == STATE_BLOCK) {
        DrawSphere({0.0f, 0.55f, 0.35f}, 0.95f, Color{80, 200, 255, 65});
    }

    rlPopMatrix(); // نهاية الجذع
    rlPopMatrix(); // نهاية المصارع
}

// ==========================================
// 3. البرنامج الرئيسي
// ==========================================
int main() {
    InitWindow(0, 0, "3D Wrestling Championship");
    SetTargetFPS(60);

    std::vector<Particle> particles;
    std::vector<Shockwave> shockwaves;
    std::vector<EnergyWave> energyWaves;

    auto SpawnBurst = [&](Vector3 origin, Color col, int count, float speed) {
        for (int i = 0; i < count; i++) {
            float a = (float)GetRandomValue(0, 360) * DEG2RAD;
            float sp = speed * ((float)GetRandomValue(40, 120) / 100.0f);
            float vy = (float)GetRandomValue(20, 90) / 10.0f;
            particles.push_back({
                origin,
                {cosf(a) * sp, vy, sinf(a) * sp},
                col,
                (float)GetRandomValue(8, 22) / 100.0f,
                0.55f,
                0.55f
            });
        }
    };

    Wrestler player = {};
    Wrestler enemy = {};
    float skill1CD = 0.0f;
    float skill2CD = 0.0f;
    float aiAttackCD = 0.0f;
    float camShake = 0.0f;
    float finisherCineTimer = 0.0f;
    float arenaFlash = 0.0f;
    bool matchOver = false;
    bool playerWon = false;

    auto ResetMatch = [&]() {
        player = {{ -2.5f, 1.0f, 0.0f }, {0,0,0}, PI / 2.0f, 100.0f, 100.0f, 35.0f,
                  STATE_IDLE, 0.0f, 0.0f, 0.0f, false, Color{25, 115, 240, 255}, Color{240, 190, 35, 255}, true};
        enemy  = {{  2.5f, 1.0f, 0.0f }, {0,0,0}, -PI / 2.0f, 120.0f, 120.0f, 0.0f,
                  STATE_IDLE, 0.0f, 0.0f, 0.0f, false, Color{210, 35, 45, 255}, Color{30, 30, 35, 255}, false};
        particles.clear();
        shockwaves.clear();
        energyWaves.clear();
        skill1CD = 0.0f;
        skill2CD = 0.0f;
        aiAttackCD = 1.2f;
        camShake = 0.0f;
        finisherCineTimer = 0.0f;
        arenaFlash = 0.0f;
        matchOver = false;
        playerWon = false;
    };
    ResetMatch();

    Camera3D camera = {};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        float timeSec = (float)GetTime();

        float sw = (float)GetScreenWidth();
        float sh = (float)GetScreenHeight();
        float uiScale = ClampF(sh / 720.0f, 0.75f, 1.6f);

        // مواقع أزرار التحكم باللمس
        Vector2 joyCenter = {125.0f * uiScale, sh - 125.0f * uiScale};
        float joyRadius = 75.0f * uiScale;

        Vector2 btnAttack   = {sw - 95.0f * uiScale,  sh - 105.0f * uiScale};
        Vector2 btnBlock    = {sw - 210.0f * uiScale, sh - 85.0f * uiScale};
        Vector2 btnSkill1   = {sw - 195.0f * uiScale, sh - 195.0f * uiScale};
        Vector2 btnSkill2   = {sw - 90.0f * uiScale,  sh - 220.0f * uiScale};
        Vector2 btnFinisher = {sw - 295.0f * uiScale, sh - 165.0f * uiScale};
        float btnR = 42.0f * uiScale;

        // قراءة اللمس + الماوس
        std::vector<Vector2> touches;
        int tCount = GetTouchPointCount();
        for (int i = 0; i < tCount; i++) {
            touches.push_back(GetTouchPosition(i));
        }
        if (tCount == 0 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            touches.push_back(GetMousePosition());
        }

        Vector2 moveInput = {0.0f, 0.0f};
        bool pressAttack = IsKeyPressed(KEY_J);
        bool holdBlock   = IsKeyDown(KEY_K);
        bool pressSkill1 = IsKeyPressed(KEY_L);
        bool pressSkill2 = IsKeyPressed(KEY_U);
        bool pressFinisher = IsKeyPressed(KEY_SPACE);

        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    moveInput.y -= 1.0f;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  moveInput.y += 1.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  moveInput.x -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) moveInput.x += 1.0f;

        Vector2 joyKnob = joyCenter;
        for (const auto& tp : touches) {
            // عصا التحكم اليسرى
            if (Vector2Distance(tp, joyCenter) <= joyRadius * 1.7f) {
                Vector2 diff = Vector2Subtract(tp, joyCenter);
                float len = Vector2Length(diff);
                if (len > joyRadius) diff = Vector2Scale(Vector2Normalize(diff), joyRadius);
                joyKnob = Vector2Add(joyCenter, diff);
                moveInput.x = diff.x / joyRadius;
                moveInput.y = diff.y / joyRadius;
            }
            if (CheckCollisionPointCircle(tp, btnAttack, btnR))   pressAttack = true;
            if (CheckCollisionPointCircle(tp, btnBlock, btnR))    holdBlock = true;
            if (CheckCollisionPointCircle(tp, btnSkill1, btnR))   pressSkill1 = true;
            if (CheckCollisionPointCircle(tp, btnSkill2, btnR))   pressSkill2 = true;
            if (CheckCollisionPointCircle(tp, btnFinisher, btnR * 1.15f)) pressFinisher = true;
        }

        // إعادة اللعب عند انتهاء المباراة
        Rectangle restartRect = {sw * 0.5f - 130.0f * uiScale, sh * 0.58f, 260.0f * uiScale, 68.0f * uiScale};
        if (matchOver) {
            for (const auto& tp : touches) {
                if (CheckCollisionPointRec(tp, restartRect)) {
                    ResetMatch();
                    break;
                }
            }
        }

        // تحديث المؤقتات
        if (skill1CD > 0.0f) skill1CD = fmaxf(0.0f, skill1CD - dt);
        if (skill2CD > 0.0f) skill2CD = fmaxf(0.0f, skill2CD - dt);
        if (aiAttackCD > 0.0f) aiAttackCD = fmaxf(0.0f, aiAttackCD - dt);
        if (camShake > 0.0f) camShake = fmaxf(0.0f, camShake - dt * 2.5f);
        if (arenaFlash > 0.0f) arenaFlash = fmaxf(0.0f, arenaFlash - dt * 2.0f);
        if (finisherCineTimer > 0.0f) finisherCineTimer = fmaxf(0.0f, finisherCineTimer - dt);

        // ==========================================
        // 4. منطق اللاعب والذكاء الاصطناعي
        // ==========================================
        if (!matchOver) {
            player.animTime += dt;
            enemy.animTime += dt;
            if (player.hitFlash > 0.0f) player.hitFlash -= dt;
            if (enemy.hitFlash > 0.0f) enemy.hitFlash -= dt;

            // --- تحديث اللاعب ---
            if (player.state == STATE_IDLE || player.state == STATE_MOVE || player.state == STATE_BLOCK) {
                if (pressFinisher && player.energy >= 100.0f) {
                    player.state = STATE_FINISHER;
                    player.stateTimer = 0.85f;
                    player.hitRegistered = false;
                    player.energy = 0.0f;
                    finisherCineTimer = 0.85f;
                    arenaFlash = 1.0f;
                    SpawnBurst({player.pos.x, player.pos.y + 1.0f, player.pos.z}, GOLD, 30, 7.5f);
                } else if (pressSkill1 && skill1CD <= 0.0f && player.energy >= 25.0f) {
                    player.state = STATE_SKILL_SLAM;
                    player.stateTimer = 0.65f;
                    player.hitRegistered = false;
                    player.energy -= 25.0f;
                    skill1CD = 3.5f;
                    Vector3 dir = Vector3Normalize(Vector3Subtract(enemy.pos, player.pos));
                    player.vel = {dir.x * 8.0f, 9.5f, dir.z * 8.0f};
                } else if (pressSkill2 && skill2CD <= 0.0f && player.energy >= 20.0f) {
                    player.energy -= 20.0f;
                    skill2CD = 2.5f;
                    player.state = STATE_ATTACK;
                    player.stateTimer = 0.28f;
                    player.hitRegistered = true;
                    Vector3 dir = Vector3Normalize(Vector3Subtract(enemy.pos, player.pos));
                    player.angle = atan2f(dir.x, dir.z);
                    energyWaves.push_back({{player.pos.x, 2.0f, player.pos.z}, Vector3Scale(dir, 14.0f), true, true, 1.5f});
                    SpawnBurst({player.pos.x, 2.0f, player.pos.z}, SKYBLUE, 15, 5.0f);
                } else if (pressAttack) {
                    player.state = STATE_ATTACK;
                    player.stateTimer = 0.35f;
                    player.hitRegistered = false;
                } else if (holdBlock) {
                    player.state = STATE_BLOCK;
                } else if (Vector2Length(moveInput) > 0.15f) {
                    player.state = STATE_MOVE;
                    float spd = 5.4f;
                    player.pos.x += moveInput.x * spd * dt;
                    player.pos.z += moveInput.y * spd * dt;
                    player.angle = atan2f(moveInput.x, moveInput.y);
                } else {
                    player.state = STATE_IDLE;
                }
            } else {
                player.stateTimer -= dt;
                if (player.state == STATE_ATTACK && !player.hitRegistered && player.stateTimer < 0.20f) {
                    player.hitRegistered = true;
                    float dist = Vector3Distance(player.pos, enemy.pos);
                    if (dist < 2.2f) {
                        bool blocked = (enemy.state == STATE_BLOCK);
                        float dmg = blocked ? 3.0f : 10.0f;
                        enemy.hp = fmaxf(0.0f, enemy.hp - dmg);
                        enemy.hitFlash = 0.15f;
                        player.energy = fminf(100.0f, player.energy + 15.0f);
                        if (!blocked) {
                            enemy.state = STATE_HITSTUN;
                            enemy.stateTimer = 0.28f;
                            camShake = 0.25f;
                            SpawnBurst({enemy.pos.x, 2.1f, enemy.pos.z}, ORANGE, 18, 6.0f);
                        } else {
                            SpawnBurst({enemy.pos.x, 2.0f, enemy.pos.z}, SKYBLUE, 10, 4.0f);
                        }
                    }
                } else if (player.state == STATE_SKILL_SLAM) {
                    player.vel.y -= 26.0f * dt;
                    player.pos = Vector3Add(player.pos, Vector3Scale(player.vel, dt));
                    if (player.pos.y <= 1.0f) {
                        player.pos.y = 1.0f;
                        player.vel = {0, 0, 0};
                        if (!player.hitRegistered) {
                            player.hitRegist
