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

static float ClampF(float v, float lo, float hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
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

    for (int i = 0; i < 6; ++i) {
        float x = (float)GetRandomValue(-12, 12);
        float z = (float)GetRandomValue(-12, 12);
        if (fabsf(x) < 4.0f && fabsf(z) < 4.0f) z += 7.0f;
        enemies.push_back({ {x, 0.85f, z}, 3.0f, true });
    }

    // Touch joystick: hold the left half of the screen and drag.
    Vector2 joyOrigin = { 105.0f, (float)screenH - 115.0f };
    Vector2 joyNow = joyOrigin;
    bool joyActive = false;
    int joyTouchId = -1;
    const float joyRadius = 72.0f;

    // Right-side touch: drag to rotate aim; tap to fire.
    bool aimTouchActive = false;
    int aimTouchId = -1;
    Vector2 lastAimTouch = {0, 0};
    float aimYaw = 0.0f;
    float aimPitch = 0.0f;

    float shootCooldown = 0.0f;
    float enemySpawnTimer = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        dt = ClampF(dt, 0.0f, 0.033f);

        if (!gameOver) {
            shootCooldown -= dt;
            enemySpawnTimer += dt;

            // Keyboard fallback (also useful when testing on desktop).
            float moveX = 0.0f;
            float moveZ = 0.0f;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) moveX -= 1.0f;
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) moveX += 1.0f;
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) moveZ -= 1.0f;
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) moveZ += 1.0f;

            // Read Android touch points.
            int touchCount = GetTouchPointCount();
            for (int i = 0; i < touchCount; ++i) {
                Vector2 p = GetTouchPosition(i);
                int id = GetTouchPointId(i);

                if (p.x < screenW * 0.48f) {
                    if (!joyActive) {
                        joyActive = true;
                        joyTouchId = id;
                        joyOrigin = p;
                        joyNow = p;
                    }
                    if (id == joyTouchId) joyNow = p;
                } else {
                    if (!aimTouchActive) {
                        aimTouchActive = true;
                        aimTouchId = id;
                        lastAimTouch = p;
                    }
                    if (id == aimTouchId) {
                        float dx = p.x - lastAimTouch.x;
                        float dy = p.y - lastAimTouch.y;
                        aimYaw -= dx * 0.006f;
                        aimPitch = ClampF(aimPitch + dy * 0.004f, -0.45f, 0.45f);
                        lastAimTouch = p;
                    }
                }
            }
            if (touchCount == 0) {
                joyActive = false;
                joyTouchId = -1;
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

            // Frame-rate independent movement and smooth acceleration.
            player = Vector3Add(player, Vector3Scale(movement, playerSpeed * dt));
            player.x = ClampF(player.x, -18.0f, 18.0f);
            player.z = ClampF(player.z, -18.0f, 18.0f);
            if (Vector3Length(movement) > 0.05f) facing = Vector3Normalize(movement);

            // Camera smoothly follows the player and looks in the aim direction.
            Vector3 desiredCamera = Vector3Add(player, Vector3Add(Vector3Scale(forward, -7.0f), {0.0f, 4.0f, 0.0f}));
            camera.position = Vector3Lerp(camera.position, desiredCamera, ClampF(dt * 6.0f, 0.0f, 1.0f));
            camera.target = Vector3Lerp(camera.target, Vector3Add(player, Vector3Add(Vector3Scale(forward, 5.0f + aimPitch * 5.0f), {0.0f, 1.0f, 0.0f})), ClampF(dt * 8.0f, 0.0f, 1.0f));

            bool firePressed = IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            // On touch screens, a short tap on the right half fires.
            if (IsGestureDetected(GESTURE_TAP) && GetGestureDetected() == GESTURE_TAP) {
                Vector2 tap = GetTouchPosition(0);
                if (tap.x >= screenW * 0.48f) firePressed = true;
            }

            if (firePressed && shootCooldown <= 0.0f) {
                Vector3 shotDir = Vector3Normalize(Vector3Add(forward, {0.0f, aimPitch, 0.0f}));
                Vector3 muzzle = Vector3Add(player, Vector3Add(Vector3Scale(shotDir, 0.9f), {0.0f, 0.45f, 0.0f}));
                shots.push_back({muzzle, shotDir, 1.0f});
                shootCooldown = 0.18f;
            }

            // Move laser shots and check simple hit distances.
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

            // Enemies chase the player.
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

            // Keep the arena populated.
            if (enemySpawnTimer > 3.0f && enemies.size() < 10) {
                enemySpawnTimer = 0.0f;
                float x = (float)GetRandomValue(-16, 16);
                float z = (float)GetRandomValue(-16, 16);
                enemies.push_back({{x, 0.85f, z}, 3.0f, true});
            }

            if (health <= 0.0f) {
                health = 0.0f;
                gameOver = true;
            }
        }

        BeginDrawing();
        ClearBackground({8, 15, 28, 255});

        BeginMode3D(camera);
            DrawPlane({0.0f, 0.0f, 0.0f}, {40.0f, 40.0f}, {20, 34, 52, 255});
            DrawGrid(40, 1.0f);
            // Arena boundary walls.
            DrawCubeWires({0.0f, 1.5f, -20.0f}, 40.0f, 3.0f, 0.4f, SKYBLUE);
            DrawCubeWires({0.0f, 1.5f, 20.0f}, 40.0f, 3.0f, 0.4f, SKYBLUE);
            DrawCubeWires({-20.0f, 1.5f, 0.0f}, 0.4f, 3.0f, 40.0f, SKYBLUE);
            DrawCubeWires({20.0f, 1.5f, 0.0f}, 0.4f, 3.0f, 40.0f, SKYBLUE);

            // Player body and direction marker.
            DrawCube(player, 0.8f, 1.6f, 0.8f, BLUE);
            DrawCubeWires(player, 0.84f, 1.64f, 0.84f, SKYBLUE);
            DrawCylinder(Vector3Add(player, {0.0f, 0.25f, 0.0f}), 0.16f, 0.16f, 0.65f, 10, GOLD);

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
        DrawText("Touch: left side move | right side aim + tap to fire", 20, screenH - 30, 18, RAYWHITE);

        if (joyActive) {
            DrawCircleV(joyOrigin, joyRadius, Fade(LIGHTGRAY, 0.25f));
            DrawCircleV(joyNow, 27.0f, Fade(SKYBLUE, 0.75f));
        } else {
            DrawCircle(105, screenH - 115, joyRadius, Fade(LIGHTGRAY, 0.15f));
            DrawCircle(105, screenH - 115, 27, Fade(SKYBLUE, 0.35f));
        }

        if (gameOver) {
            DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.7f));
            DrawText("GAME OVER", screenW/2 - 150, screenH/2 - 30, 48, RED);
            DrawText("Close and relaunch to play again", screenW/2 - 190, screenH/2 + 30, 20, RAYWHITE);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
