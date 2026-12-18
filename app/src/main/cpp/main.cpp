#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <algorithm>

using namespace std;

struct Enemy {
    int x, y;
    int hp;
    bool alive = true;
};

const int WIDTH = 24;
const int HEIGHT = 12;

int playerX = WIDTH / 2;
int playerY = HEIGHT - 2;
int health = 100;
int score = 0;
int weapon = 1;
bool running = true;

vector<Enemy> enemies;

void spawnEnemy() {
    Enemy e;
    e.x = rand() % WIDTH;
    e.y = 0;
    e.hp = 2;
    enemies.push_back(e);
}

void draw() {
    cout << "\n\n========== LASER WARS ==========\n";
    cout << "Health: " << health << "   Score: " << score << "\n";
    cout << "Weapon: ";
    if (weapon == 1) cout << "Laser Pistol";
    else if (weapon == 2) cout << "Rapid Laser";
    else cout << "Energy Blast";
    cout << "\n";

    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            char cell = '.';

            if (x == playerX && y == playerY) cell = 'P';

            for (const auto& e : enemies) {
                if (e.alive && e.x == x && e.y == y) {
                    cell = 'E';
                    break;
                }
            }

            cout << cell << ' ';
        }
        cout << '\n';
    }

    cout << "--------------------------------\n";
    cout << "W/A/S/D: move | F: fire | 1/2/3: weapon | Q: quit\n";
    cout << "Action: ";
}

void fire() {
    int damage = (weapon == 3) ? 2 : 1;
    int range = (weapon == 3) ? 4 : HEIGHT;

    bool hit = false;
    for (auto& e : enemies) {
        if (!e.alive) continue;

        // The basic prototype fires upward in the player's column.
        if (e.x == playerX && e.y < playerY &&
            playerY - e.y <= range) {
            e.hp -= damage;
            hit = true;
            cout << "Laser hit an enemy!\n";

            if (e.hp <= 0) {
                e.alive = false;
                score += 10;
                cout << "Enemy destroyed! +10 points\n";
            }
            if (weapon != 2) break;
        }
    }

    if (!hit) cout << "Missed! Aim by moving into the enemy's column.\n";
}

void updateEnemies() {
    for (auto& e : enemies) {
        if (!e.alive) continue;

        // Enemies move toward the player's row.
        if (e.y < playerY) e.y++;

        if (e.y == playerY && e.x == playerX) {
            health -= 10;
            e.alive = false;
            cout << "You were hit! -10 health\n";
        }
    }

    enemies.erase(
        remove_if(enemies.begin(), enemies.end(),
                  [](const Enemy& e) { return !e.alive || e.y >= HEIGHT; }),
        enemies.end()
    );
}

int main() {
    srand(static_cast<unsigned int>(time(nullptr)));

    cout << "Welcome to LASER WARS!\n";
    cout << "Destroy the enemies and protect your health.\n";

    for (int i = 0; i < 4; ++i) spawnEnemy();

    while (running && health > 0) {
        draw();

        char action;
        cin >> action;
        action = static_cast<char>(tolower(static_cast<unsigned char>(action)));

        switch (action) {
            case 'w': if (playerY > 0) playerY--; break;
            case 's': if (playerY < HEIGHT - 1) playerY++; break;
            case 'a': if (playerX > 0) playerX--; break;
            case 'd': if (playerX < WIDTH - 1) playerX++; break;
            case 'f': fire(); break;
            case '1': weapon = 1; cout << "Laser Pistol selected.\n"; break;
            case '2': weapon = 2; cout << "Rapid Laser selected.\n"; break;
            case '3': weapon = 3; cout << "Energy Blast selected.\n"; break;
            case 'q': running = false; break;
            default: cout << "Unknown command.\n"; break;
        }

        if (running) {
            updateEnemies();
            if (rand() % 3 == 0 && enemies.size() < 8) spawnEnemy();
        }
    }

    if (health <= 0) cout << "\nGAME OVER! Final score: " << score << "\n";
    else cout << "\nThanks for playing! Final score: " << score << "\n";

    return 0;
}
