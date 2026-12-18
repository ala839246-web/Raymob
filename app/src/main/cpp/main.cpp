#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cmath>
#include <algorithm>

struct Enemy {
    Vector3 pos;
    float hp = 3.0f;
    bool alive = true;
};

struct Shot {
    Vector3 pos;
    Vector3 dir;
    float life = 1.2f;
};

static float ClampFloat(float v, float lo, float hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

static void SpawnInitialEnemies(std::vector<Enemy> &enemies) {
    enemies.clear();
    for (int i = 0; i < 6; ++i) {
        float x = (float)GetRandomValue(-12, 12);
        float z = (float)GetRandomValue(-12, 12);
        if (fabsf(x) < 4.0f && fabsf(z) < 4.0f) z += 7.0f;
        enemies.push_back({ {x, 0.85f, z}, 3.0f, true });
    }
}

int main() {
    const int screenW = 1280;
    const int screenH = 720;
    InitWindow(screenW, screenH, "Laser Wars 3D");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    Camera3D camera = {};
    camera.position = { 0.0f, 5.0f, 8.0f };
    camera.target = { 0.0f, 1.0f, 0.0f };
    camera.up = { 0.0f, 1.0f, 0.0f };
    camera.fovy = 60.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    Vector3 player = { 0.0f, 0.9f, 0.0f };
    Vector3 facing = { 0.0f, 0.0f, -1.0f };
    float playerSpeed = 5.5f;
    float health = 100.0f;
    int score = 0;
    bool gameOver = false;

    std::vector<Enemy> enemies;
    std::vector<Shot> shots;
    SpawnInitialEnemies(enemies);

    // عصا تحكم لمس: النصف الأيسر للحركة.
    Vector2 joyOrigin = { 105.0f, (float)screenH - 115.0f };
    Vector2 joyNow = joyOrigin;
    bool joyActive = false;
    int joyTouchId = -1;
    const float joyRadius = 72.0f;

    // لمس النصف الأيمن: سحب للتصويب.
    bool aimTouchActive = false;
    int aimTouchId = -1;
    Vector2 lastAimTouch = { 0.0f, 0.0f };
    float aimYaw = 0.0f;
    float aimPitch = 0.0f;

    // زر إطلاق مخصص للأندرويد.
    Rectangle fireBtn = { (float)screenW - 185.0f, (float)screenH - 175.0f, 135.0f, 115.0f };
    Rectangle retryBtn = { (float)screenW / 2.0f - 120.0f, (float)screenH / 2.0f + 75.0f, 240.0f, 60.0f };

    float shootCooldown = 0.0f;
    float enemySpawnTimer = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        dt = ClampFloat(dt, 0.0f, 0.033f);

        if (!gameOver) {
            shootCooldown -= dt;
            enemySpawnTimer += dt;

            // تحكم لوحة المفاتيح للاختبار على الحاسوب.
            float moveX = 0.0f;
            float moveZ = 0.0f;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) moveX -= 1.0f;
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) moveX += 1.0f;
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) moveZ -= 1.0f;
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) moveZ += 1.0f;

            bool firePressed = IsKeyDown(KEY_SPACE) || IsMouseButtonDown(MOUSE_BUTTON_LEFT);

            int touchCount = GetTouchPointCount();
            bool foundJoy = false;
            bool foundAim = false;

            for (int i = 0; i < touchCount; ++i) {
                Vector2 p = GetTouchPosition(i);
                int id = GetTouchPointId(i);

                if (CheckCollisionPointRec(p, fireBtn)) {
                    firePressed = true;
                    continue;
                }

                if (p.x < screenW * 0.48f) {
                    if (!joyActive || id == joyTouchId) {
                        if (!joyActive) {
                            joyActive = true;
                            joyTouchId = id;
                            joyOrigin = p;
                        }
                        joyNow = p;
                        foundJoy = true;
                    }
                } else {
                    if (!aimTouchActive || id == aimTouchId) {
                        if (!aimTouchActive) {
                            aimTouchActive = true;
                            aimTouchId = id;
                            lastAimTouch = p;
                        } else {
                            float dx = p.x - lastAimTouch.x;
                            float dy = p.y - lastAimTouch.y;
                            aimYaw -= dx * 0.006f;
                            aimPitch = ClampFloat(aimPitch + dy * 0.004f, -0.45f, 0.45f);
                            lastAimTouch = p;
                        }
                        foundAim = true;
                    }
                }
            }

            if (!foundJoy || touchCount == 0) {
                joyActive = false;
                joyTouchId = -1;
            }
            if (!foundAim || touchCount == 0) {
                aimTouchActive = false;
                aimTouchId = -1;
            }

            if (joyActive) {
                Vector2 stick = Vector2Subtract(joyNow, joyOrigin);
                float length = Vector2Length(stick);
                if (length > joyRadius) stick = Vector2Scale(Vector2Normalize(stick), joyRadius);
                moveX += stick.x / joyRadius;
                moveZ += stick.y / joyRadius;
            }

            Vector3 forward = { sinf(aimYaw), 0.0f, -cosf(aimYaw) };
            Vector3 right = { cosf(aimYaw), 0.0f, sinf(aimYaw) };
            Vector3 movement = Vector3Add(Vector3Scale(right, moveX), Vector3Scale(forward, moveZ));
            if (Vector3Length(movement) > 1.0f) movement = Vector3Normalize(movement);

            player = Vector3Add(player, Vector3Scale(movement, playerSpeed * dt));
            player.x = ClampFloat(player.x, -18.0f, 18.0f);
            player.z = ClampFloat(player.z, -18.0f, 18.0f);
            if (Vector3Length(movement) > 0.05f) facing = Vector3Normalize(movement);

            Vector3 desiredCamera = Vector3Add(player, Vector3Add(Vector3Scale(forward, -7.0f), { 0.0f, 4.0f, 0.0f }));
            camera.position = Vector3Lerp(camera.position, desiredCamera, ClampFloat(dt * 6.0f, 0.0f, 1.0f));
            camera.target = Vector3Lerp(
                camera.target,
                Vector3Add(player, Vector3Add(Vector3Scale(forward, 5.0f + aimPitch * 5.0f), { 0.0f, 1.0f, 0.0f })),
                ClampFloat(dt * 8.0f, 0.0f, 1.0f)
            );

            if (firePressed && shootCooldown <= 0.0f) {
                Vector3 shotDir = Vector3Normalize(Vector3Add(forward, { 0.0f, aimPitch, 0.0f }));
                Vector3 muzzle = Vector3Add(player, Vector3Add(Vector3Scale(shotDir, 0.9f), { 0.0f, 0.45f, 0.0f }));
                shots.push_back({ muzzle, shotDir, 1.0f });
                shootCooldown = 0.18f;
            }

            for (auto &s : shots) {
                s.pos = Vector3Add(s.pos, Vector3Scale(s.dir, 22.0f * dt));
                s.life -= dt;
                for (auto &e : enemies) {
                    if (!e.alive) continue;
                    if (Vector3Distance(s.pos, e.pos) < 0.85f) {
                        e.hp -= 1.0f;
                        s.life = 0.0f;
                        if (e.hp <= 0.0f) {
                            e.alive = false;
                            score += 100;
                        }
                        break;
                    }
                }
            }
            shots.erase(std::remove_if(shots.begin(), shots.end(),
                [](const Shot &s) { return s.life <= 0.0f; }), shots.end());

            for (auto &e : enemies) {
                if (!e.alive) continue;
                Vector3 toPlayer = Vector3Subtract(player, e.pos);
                toPlayer.y = 0.0f;
                float dist = Vector3Length(toPlayer);
                if (dist > 1.25f) {
                    Vector3 dir = Vector3Scale(Vector3Normalize(toPlayer), 1.65f * dt);
                    e.pos = Vector3Add(e.pos, dir);
                } else {
                    health -= 12.0f * dt;
                }
            }

            if (enemySpawnTimer > 3.0f && enemies.size() < 10) {
                enemySpawnTimer = 0.0f;
                float x = (float)GetRandomValue(-16, 16);
                float z = (float)GetRandomValue(-16, 16);
                enemies.push_back({ {x, 0.85f, z}, 3.0f, true });
            }

            if (health <= 0.0f) {
                health = 0.0f;
                gameOver = true;
            }
        } else {
            bool restart = IsKeyPressed(KEY_R);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), retryBtn)) {
                restart = true;
            }
            for (int i = 0; i < GetTouchPointCount(); ++i) {
                if (CheckCollisionPointRec(GetTouchPosition(i), retryBtn)) {
                    restart = true;
                }
            }
            if (restart) {
                player = { 0.0f, 0.9f, 0.0f };
                facing = { 0.0f, 0.0f, -1.0f };
                aimYaw = 0.0f;
                aimPitch = 0.0f;
                health = 100.0f;
                score = 0;
                shots.clear();
                SpawnInitialEnemies(enemies);
                shootCooldown = 0.0f;
                enemySpawnTimer = 0.0f;
                joyActive = false;
                aimTouchActive = false;
                gameOver = false;
            }
        }

        BeginDrawing();
        ClearBackground({ 8, 15, 28, 255 });

        BeginMode3D(camera);
            DrawPlane({ 0.0f, 0.0f, 0.0f }, { 40.0f, 40.0f }, { 20, 34, 52, 255 });
            DrawGrid(40, 1.0f);
            DrawCubeWires({ 0.0f, 1.5f, -20.0f }, 40.0f, 3.0f, 0.4f, SKYBLUE);
            DrawCubeWires({ 0.0f, 1.5f, 20.0f }, 40.0f, 3.0f, 0.4f, SKYBLUE);
            DrawCubeWires({ -20.0f, 1.5f, 0.0f }, 0.4f, 3.0f, 40.0f, SKYBLUE);
            DrawCubeWires({ 20.0f, 1.5f, 0.0f }, 0.4f, 3.0f, 40.0f, SKYBLUE);

            DrawCube(player, 0.8f, 1.6f, 0.8f, BLUE);
            DrawCubeWires(player, 0.84f, 1.64f, 0.84f, SKYBLUE);
            DrawCylinder(Vector3Add(player, { 0.0f, 0.25f, 0.0f }), 0.16f, 0.16f, 0.65f, 10, GOLD);

            for (const auto &e : enemies) {
                if (!e.alive) continue;
                DrawCube(e.pos, 1.0f, 1.5f, 1.0f, MAROON);
                DrawCubeWires(e.pos, 1.05f, 1.55f, 1.05f, PINK);
            }
            for (const auto &s : shots) {
                DrawSphere(s.pos, 0.13f, SKYBLUE);
            }
        EndMode3D();

        DrawText("LASER WARS 3D", 20, 18, 28, SKYBLUE);
        DrawText(TextFormat("HP: %i", (int)health), 20, 58, 22, GREEN);
        DrawText(TextFormat("SCORE: %i", score), 20, 88, 22, GOLD);
        DrawText("Touch: left move | right aim | FIRE button", 20, screenH - 30, 18, RAYWHITE);

        if (joyActive) {
            DrawCircleV(joyOrigin, joyRadius, Fade(LIGHTGRAY, 0.25f));
            DrawCircleV(joyNow, 27.0f, Fade(SKYBLUE, 0.75f));
        } else {
            DrawCircle(105, screenH - 115, joyRadius, Fade(LIGHTGRAY, 0.15f));
            DrawCircle(105, screenH - 115, 27, Fade(SKYBLUE, 0.35f));
        }

        DrawRectangleRounded(fireBtn, 0.25f, 8, Fade(MAROON, 0.75f));
        DrawRectangleRoundedLinesEx(fireBtn, 0.25f, 8, 2.0f, PINK);
        DrawText("FIRE", (int)fireBtn.x + 34, (int)fireBtn.y + 42, 28, RAYWHITE);

        if (gameOver) {
            DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));
            DrawText("GAME OVER", screenW / 2 - 150, screenH / 2 - 65, 48, RED);
            DrawText(TextFormat("FINAL SCORE: %i", score), screenW / 2 - 125, screenH / 2 - 5, 26, GOLD);

            DrawRectangleRounded(retryBtn, 0.25f, 8, SKYBLUE);
            DrawText("RETRY", (int)retryBtn.x + 70, (int)retryBtn.y + 16, 28, BLACK);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
