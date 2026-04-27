/*
  ╔══════════════════════════════════════════════════════╗
  ║         FISH SURVIVAL GAME — OpenGL / FreeGLUT       ║
  ║         Compile Command (Linux/Mac):                 ║
  ║  g++ main.cpp -o fishgame -lGL -lGLU -lglut         ║
  ║         Compile Command (Windows MinGW):             ║
  ║  g++ main.cpp -o fishgame -lfreeglut -lopengl32     ║
  ║         -lglu32                                      ║
  ║  Controls: Arrow Keys / WASD to move                 ║
  ║  Eat WHITE-glowing fish. Avoid RED-glowing fish.     ║
  ║  R = Restart | ESC = Quit                            ║
  ╚══════════════════════════════════════════════════════╝
*/

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

// ============================================================
// SECTION 1: Includes, Constants, Structs
// ============================================================

static const int WINDOW_WIDTH = 1000;
static const int WINDOW_HEIGHT = 700;
static const int MAX_ENEMIES = 6;
static const int BUBBLE_COUNT = 15;
static const float PI = 3.14159265358979323846f;

struct Fish {
    float x, y;
    float scale;
    float speed;
    float angle;
    float r, g, b;
    int direction;
    bool alive;
    bool edible;
    bool dangerous;
};

struct Bubble {
    float x, y, radius, speed;
    bool active;
};

struct Player {
    float x, y;
    float scale;
    float vx, vy;
    float angle;
    int score;
    int fishEaten;
    bool alive;
};

struct Color {
    float r, g, b;
};

struct Point {
    float x, y;
};

static Player player;
static Fish enemies[MAX_ENEMIES];
static Bubble bubbles[BUBBLE_COUNT];
static float enemyRespawnTimer[MAX_ENEMIES];
static bool enemyRespawnPending[MAX_ENEMIES];
static bool keyState[256] = {false};
static bool specialKeyState[256] = {false};
static int playerFacing = 1;
static bool gameOver = false;
static int frameCounter = 0;

static const Color kEnemyPalette[] = {
    {0.98f, 0.33f, 0.25f},
    {0.98f, 0.84f, 0.18f},
    {0.72f, 0.32f, 0.92f},
    {0.28f, 0.86f, 0.40f},
    {0.96f, 0.35f, 0.67f},
    {0.22f, 0.86f, 0.95f}
};

void drawFishBody(const Fish &fish);
void drawFishEye(const Fish &fish);
void drawFishTail(const Fish &fish);
void drawFishFin(const Fish &fish);
void drawPlayer();
void drawEnemyFish();
void drawEnvironment();
void drawBubbles();
void updateGame();
bool checkCollision(const Fish &a, const Fish &b);
void spawnEnemy(int index);
void resetGame();

static float clampValue(float value, float minValue, float maxValue) {
    return std::max(minValue, std::min(value, maxValue));
}

static float randomFloat(float minValue, float maxValue) {
    return minValue + static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) * (maxValue - minValue);
}

static int randomInt(int minValue, int maxValue) {
    return minValue + (std::rand() % (maxValue - minValue + 1));
}

static float distanceBetween(float x1, float y1, float x2, float y2) {
    float dx = x1 - x2;
    float dy = y1 - y2;
    return std::sqrt(dx * dx + dy * dy);
}

static void drawBitmapString(float x, float y, void *font, const std::string &text) {
    glRasterPos2f(x, y);
    for (char character : text) {
        glutBitmapCharacter(font, character);
    }
}

static void drawCenteredBitmapString(float centerX, float y, void *font, const std::string &text, float approxCharWidth) {
    float textWidth = approxCharWidth * static_cast<float>(text.size());
    drawBitmapString(centerX - textWidth * 0.5f, y, font, text);
}

static Color darker(const Color &color, float factor) {
    return {color.r * factor, color.g * factor, color.b * factor};
}

static Color pickUnusedPaletteColor() {
    bool used[sizeof(kEnemyPalette) / sizeof(kEnemyPalette[0])] = {false};

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!enemies[i].alive) {
            continue;
        }

        for (std::size_t j = 0; j < sizeof(kEnemyPalette) / sizeof(kEnemyPalette[0]); ++j) {
            if (std::fabs(enemies[i].r - kEnemyPalette[j].r) < 0.001f &&
                std::fabs(enemies[i].g - kEnemyPalette[j].g) < 0.001f &&
                std::fabs(enemies[i].b - kEnemyPalette[j].b) < 0.001f) {
                used[j] = true;
            }
        }
    }

    std::vector<int> available;
    for (std::size_t i = 0; i < sizeof(kEnemyPalette) / sizeof(kEnemyPalette[0]); ++i) {
        if (!used[i]) {
            available.push_back(static_cast<int>(i));
        }
    }

    if (available.empty()) {
        return kEnemyPalette[randomInt(0, 5)];
    }

    return kEnemyPalette[available[randomInt(0, static_cast<int>(available.size()) - 1)]];
}

// ============================================================
// SECTION 2: Algorithm Implementations
//            - midpointCircle()
//            - bresenhamLine()
// ============================================================

static std::vector<Point> midpointCircle(int radius) {
    std::vector<Point> points;
    int x = 0;
    int y = radius;
    int decision = 1 - radius;

    auto pushSymmetric = [&points](int px, int py) {
        points.push_back({static_cast<float>(px), static_cast<float>(py)});
        points.push_back({static_cast<float>(-px), static_cast<float>(py)});
        points.push_back({static_cast<float>(px), static_cast<float>(-py)});
        points.push_back({static_cast<float>(-px), static_cast<float>(-py)});
        points.push_back({static_cast<float>(py), static_cast<float>(px)});
        points.push_back({static_cast<float>(-py), static_cast<float>(px)});
        points.push_back({static_cast<float>(py), static_cast<float>(-px)});
        points.push_back({static_cast<float>(-py), static_cast<float>(-px)});
    };

    while (x <= y) {
        pushSymmetric(x, y);
        ++x;
        if (decision < 0) {
            decision += 2 * x + 1;
        } else {
            --y;
            decision += 2 * (x - y) + 1;
        }
    }

    std::sort(points.begin(), points.end(), [](const Point &a, const Point &b) {
        float angleA = std::atan2(a.y, a.x);
        float angleB = std::atan2(b.y, b.x);
        if (angleA == angleB) {
            float distA = a.x * a.x + a.y * a.y;
            float distB = b.x * b.x + b.y * b.y;
            return distA < distB;
        }
        return angleA < angleB;
    });

    points.erase(std::unique(points.begin(), points.end(), [](const Point &a, const Point &b) {
        return std::fabs(a.x - b.x) < 0.001f && std::fabs(a.y - b.y) < 0.001f;
    }), points.end());

    return points;
}

static void bresenhamLine(int x0, int y0, int x1, int y1) {
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    glBegin(GL_POINTS);
    while (true) {
        glVertex2i(x0, y0);
        if (x0 == x1 && y0 == y1) {
            break;
        }

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
    glEnd();
}

static void drawFilledEllipseFromCircle(float cx, float cy, float rx, float ry, const Color &color, float alpha = 1.0f) {
    int baseRadius = std::max(6, static_cast<int>(std::ceil(std::max(rx, ry))));
    std::vector<Point> circlePoints = midpointCircle(baseRadius);
    float scaleX = rx / static_cast<float>(baseRadius);
    float scaleY = ry / static_cast<float>(baseRadius);

    glColor4f(color.r, color.g, color.b, alpha);
    glBegin(GL_POLYGON);
    for (const Point &point : circlePoints) {
        glVertex2f(cx + point.x * scaleX, cy + point.y * scaleY);
    }
    glEnd();
}

static void drawEllipseOutlineFromCircle(float cx, float cy, float rx, float ry, const Color &color, float alpha = 1.0f) {
    int baseRadius = std::max(6, static_cast<int>(std::ceil(std::max(rx, ry))));
    std::vector<Point> circlePoints = midpointCircle(baseRadius);
    float scaleX = rx / static_cast<float>(baseRadius);
    float scaleY = ry / static_cast<float>(baseRadius);

    glColor4f(color.r, color.g, color.b, alpha);
    glBegin(GL_LINE_LOOP);
    for (const Point &point : circlePoints) {
        glVertex2f(cx + point.x * scaleX, cy + point.y * scaleY);
    }
    glEnd();
}

static void drawFishMouth(const Fish &fish, float bodyLength, float bodyHeight) {
    int frontX = static_cast<int>(fish.direction > 0 ? fish.x + bodyLength * 0.44f : fish.x - bodyLength * 0.44f);
    int mouthY = static_cast<int>(fish.y - bodyHeight * 0.08f);
    int step = (fish.direction > 0) ? 1 : -1;

    glColor4f(0.98f, 0.98f, 0.98f, 0.9f);
    bresenhamLine(frontX, mouthY, frontX + step * 3, mouthY + 1);
    bresenhamLine(frontX + step * 3, mouthY + 1, frontX + step * 6, mouthY);
}

static float getCollisionRadius(const Fish &fish) {
    return 20.0f * fish.scale;
}

// ============================================================
// SECTION 3: Drawing — Environment
//            - drawBackground()
//            - drawSand()
//            - drawPlants()
//            - drawBubbles()
//            - drawCoral()
// ============================================================

static void drawBackground() {
    glBegin(GL_QUADS);
    glColor4f(0.0f, 0.0f, 0.16f, 1.0f);
    glVertex2i(0, WINDOW_HEIGHT);
    glVertex2i(WINDOW_WIDTH, WINDOW_HEIGHT);
    glColor4f(0.0f, 0.20f, 0.48f, 1.0f);
    glVertex2i(WINDOW_WIDTH, 0);
    glVertex2i(0, 0);
    glEnd();

    glColor4f(0.08f, 0.35f, 0.55f, 0.18f);
    for (int y = 80; y < WINDOW_HEIGHT - 60; y += 35) {
        bresenhamLine(0, y, WINDOW_WIDTH, y);
    }
}

static void drawSand() {
    glBegin(GL_QUADS);
    glColor4f(0.69f, 0.58f, 0.31f, 1.0f);
    glVertex2i(0, 0);
    glVertex2i(WINDOW_WIDTH, 0);
    glColor4f(0.80f, 0.71f, 0.38f, 1.0f);
    glVertex2i(WINDOW_WIDTH, 80);
    glVertex2i(0, 80);
    glEnd();
}

static void drawRock(float x, float y, float scale, const Color &color) {
    glColor4f(color.r, color.g, color.b, 1.0f);
    glBegin(GL_POLYGON);
    glVertex2f(x - 12.0f * scale, y + 2.0f * scale);
    glVertex2f(x - 7.0f * scale, y + 11.0f * scale);
    glVertex2f(x + 8.0f * scale, y + 13.0f * scale);
    glVertex2f(x + 14.0f * scale, y + 4.0f * scale);
    glVertex2f(x + 7.0f * scale, y - 4.0f * scale);
    glVertex2f(x - 8.0f * scale, y - 2.0f * scale);
    glEnd();
}

static void drawPlants() {
    const int baseX[5] = {120, 260, 420, 610, 810};
    const Color shades[5] = {
        {0.12f, 0.54f, 0.24f},
        {0.16f, 0.64f, 0.28f},
        {0.10f, 0.48f, 0.20f},
        {0.18f, 0.58f, 0.22f},
        {0.14f, 0.70f, 0.30f}
    };

    for (int i = 0; i < 5; ++i) {
        float x = static_cast<float>(baseX[i]);
        float y = 80.0f;

        glColor4f(shades[i].r, shades[i].g, shades[i].b, 1.0f);
        int dx = (i % 2 == 0) ? 18 : -18;
        int segmentTop = 150 + i * 10;
        bresenhamLine(static_cast<int>(x), static_cast<int>(y), static_cast<int>(x + dx), segmentTop - 15);
        bresenhamLine(static_cast<int>(x + dx), segmentTop - 15, static_cast<int>(x - dx / 2), segmentTop + 18);
        bresenhamLine(static_cast<int>(x - dx / 2), segmentTop + 18, static_cast<int>(x + dx), segmentTop + 48);
        bresenhamLine(static_cast<int>(x + dx), segmentTop + 48, static_cast<int>(x), segmentTop + 78);
        bresenhamLine(static_cast<int>(x), static_cast<int>(y + 10), static_cast<int>(x - dx / 3), segmentTop + 26);
        bresenhamLine(static_cast<int>(x + 5), static_cast<int>(y + 22), static_cast<int>(x + dx / 2), segmentTop + 36);
    }
}

static void drawCoral() {
    glColor4f(0.96f, 0.54f, 0.30f, 1.0f);
    glBegin(GL_POLYGON);
    glVertex2i(170, 80);
    glVertex2i(195, 132);
    glVertex2i(218, 80);
    glVertex2i(205, 98);
    glVertex2i(182, 98);
    glEnd();

    glColor4f(0.95f, 0.33f, 0.56f, 1.0f);
    glBegin(GL_POLYGON);
    glVertex2i(480, 80);
    glVertex2i(505, 138);
    glVertex2i(526, 80);
    glVertex2i(515, 104);
    glVertex2i(492, 106);
    glEnd();

    glColor4f(0.98f, 0.66f, 0.25f, 1.0f);
    glBegin(GL_POLYGON);
    glVertex2i(720, 80);
    glVertex2i(742, 126);
    glVertex2i(766, 80);
    glVertex2i(756, 104);
    glVertex2i(730, 101);
    glEnd();
}

void drawBubbles() {
    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        if (!bubbles[i].active) {
            continue;
        }

        drawFilledEllipseFromCircle(bubbles[i].x, bubbles[i].y, bubbles[i].radius, bubbles[i].radius, {0.88f, 0.96f, 1.0f}, 0.30f);
        drawEllipseOutlineFromCircle(bubbles[i].x, bubbles[i].y, bubbles[i].radius, bubbles[i].radius, {0.95f, 0.99f, 1.0f}, 0.55f);
        drawFilledEllipseFromCircle(bubbles[i].x - bubbles[i].radius * 0.25f,
                                    bubbles[i].y + bubbles[i].radius * 0.25f,
                                    bubbles[i].radius * 0.18f,
                                    bubbles[i].radius * 0.18f,
                                    {1.0f, 1.0f, 1.0f},
                                    0.65f);
    }
}

static void drawCausticLines() {
    glColor4f(0.65f, 0.90f, 1.0f, 0.11f);
    for (int y = 120; y < WINDOW_HEIGHT - 120; y += 58) {
        int offset = (frameCounter + y) % 70;
        bresenhamLine(25 + offset, y, WINDOW_WIDTH - 25 - offset, y);
    }
}

void drawEnvironment() {
    drawBackground();
    drawCausticLines();
    drawSand();
    drawRock(90.0f, 54.0f, 1.0f, {0.48f, 0.50f, 0.53f});
    drawRock(340.0f, 48.0f, 1.25f, {0.41f, 0.44f, 0.47f});
    drawRock(585.0f, 50.0f, 0.95f, {0.50f, 0.53f, 0.57f});
    drawRock(870.0f, 46.0f, 1.10f, {0.43f, 0.46f, 0.50f});
    drawPlants();
    drawCoral();
}

// ============================================================
// SECTION 4: Drawing — Fish
//            - drawFishBody()
//            - drawFishEye()
//            - drawFishTail()
//            - drawFishFin()
//            - drawPlayer()
//            - drawEnemyFish()
// ============================================================

static void drawFishCoreGlow(const Fish &fish, const Color &glowColor) {
    float bodyLength = 44.0f * fish.scale;
    float bodyHeight = 24.0f * fish.scale;
    drawEllipseOutlineFromCircle(fish.x, fish.y, bodyLength * 0.60f, bodyHeight * 0.60f, glowColor, 0.65f);
    drawEllipseOutlineFromCircle(fish.x, fish.y, bodyLength * 0.70f, bodyHeight * 0.70f, glowColor, 0.18f);
}

void drawFishBody(const Fish &fish) {
    float bodyLength = 44.0f * fish.scale;
    float bodyHeight = 24.0f * fish.scale;
    Color bodyColor = {fish.r, fish.g, fish.b};

    if (fish.edible) {
        drawFishCoreGlow(fish, {1.0f, 1.0f, 1.0f});
    } else if (fish.dangerous) {
        drawFishCoreGlow(fish, {1.0f, 0.18f, 0.18f});
    }

    drawFilledEllipseFromCircle(fish.x, fish.y, bodyLength * 0.58f, bodyHeight * 0.55f, bodyColor, 1.0f);
    drawFilledEllipseFromCircle(fish.x + 1.5f * fish.direction, fish.y - bodyHeight * 0.18f,
                                bodyLength * 0.34f, bodyHeight * 0.24f,
                                {1.0f, 1.0f, 1.0f}, 0.22f);
    drawFilledEllipseFromCircle(fish.x - 3.0f * fish.direction, fish.y + bodyHeight * 0.08f,
                                bodyLength * 0.22f, bodyHeight * 0.26f,
                                darker(bodyColor, 0.84f), 0.40f);
}

void drawFishEye(const Fish &fish) {
    float bodyLength = 44.0f * fish.scale;
    float bodyHeight = 24.0f * fish.scale;
    float eyeX = fish.x + fish.direction * bodyLength * 0.22f;
    float eyeY = fish.y + bodyHeight * 0.10f;
    float eyeRadius = std::max(2.0f, 3.6f * fish.scale);

    drawFilledEllipseFromCircle(eyeX, eyeY, eyeRadius, eyeRadius, {1.0f, 1.0f, 1.0f}, 1.0f);
    drawFilledEllipseFromCircle(eyeX + fish.direction * eyeRadius * 0.25f, eyeY - eyeRadius * 0.12f,
                                eyeRadius * 0.38f, eyeRadius * 0.38f,
                                {0.0f, 0.0f, 0.0f}, 1.0f);
}

void drawFishTail(const Fish &fish) {
    float bodyLength = 44.0f * fish.scale;
    float bodyHeight = 24.0f * fish.scale;
    Color tailColor = darker({fish.r, fish.g, fish.b}, 0.78f);
    float tailX = fish.x - fish.direction * bodyLength * 0.55f;

    glColor4f(tailColor.r, tailColor.g, tailColor.b, 1.0f);
    glBegin(GL_TRIANGLES);
    glVertex2f(tailX, fish.y);
    glVertex2f(tailX - fish.direction * bodyLength * 0.34f, fish.y + bodyHeight * 0.34f);
    glVertex2f(tailX - fish.direction * bodyLength * 0.34f, fish.y - bodyHeight * 0.34f);
    glEnd();
}

void drawFishFin(const Fish &fish) {
    float bodyLength = 44.0f * fish.scale;
    float bodyHeight = 24.0f * fish.scale;
    Color finColor = {fish.r, fish.g, fish.b};

    glColor4f(finColor.r, finColor.g, finColor.b, 0.52f);
    glBegin(GL_TRIANGLES);
    glVertex2f(fish.x - fish.direction * bodyLength * 0.02f, fish.y + bodyHeight * 0.48f);
    glVertex2f(fish.x + fish.direction * bodyLength * 0.10f, fish.y + bodyHeight * 0.78f);
    glVertex2f(fish.x + fish.direction * bodyLength * 0.22f, fish.y + bodyHeight * 0.42f);
    glEnd();

    glColor4f(finColor.r, finColor.g, finColor.b, 0.48f);
    glBegin(GL_TRIANGLES);
    glVertex2f(fish.x - fish.direction * bodyLength * 0.04f, fish.y - bodyHeight * 0.42f);
    glVertex2f(fish.x + fish.direction * bodyLength * 0.10f, fish.y - bodyHeight * 0.72f);
    glVertex2f(fish.x + fish.direction * bodyLength * 0.22f, fish.y - bodyHeight * 0.38f);
    glEnd();
}

static Fish makePlayerFishForDrawing() {
    Fish renderFish{};
    renderFish.x = player.x;
    renderFish.y = player.y;
    renderFish.scale = player.scale;
    renderFish.speed = 0.0f;
    renderFish.r = 0.15f;
    renderFish.g = 0.70f;
    renderFish.b = 1.0f;
    renderFish.direction = playerFacing;
    renderFish.alive = player.alive;
    renderFish.edible = false;
    renderFish.dangerous = false;
    renderFish.angle = player.angle;
    return renderFish;
}

static void drawFish(const Fish &fish) {
    if (!fish.alive) {
        return;
    }

    glPushMatrix();

    // Transformation order matters: translate to world position, rotate for direction banking, then scale the fish.
    glTranslatef(fish.x, fish.y, 0.0f);
    glRotatef(fish.angle, 0.0f, 0.0f, 1.0f);
    glScalef(fish.direction * fish.scale, fish.scale, 1.0f);

    Fish local = fish;
    local.x = 0.0f;
    local.y = 0.0f;
    local.direction = 1;

    drawFishBody(local);
    drawFishTail(local);
    drawFishFin(local);
    drawFishEye(local);
    drawFishMouth(local, 44.0f * local.scale, 24.0f * local.scale);

    glPopMatrix();
}

void drawPlayer() {
    drawFish(makePlayerFishForDrawing());
}

void drawEnemyFish() {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        drawFish(enemies[i]);
    }
}

// ============================================================
// SECTION 5: Game Logic
//            - updateGame()
//            - checkCollision()
//            - spawnEnemy()
//            - resetGame()
// ============================================================

void spawnEnemy(int index) {
    Fish enemy{};
    enemy.scale = randomFloat(0.5f, 2.5f);
    enemy.speed = 0.0f;
    enemy.direction = (randomInt(0, 1) == 0) ? 1 : -1;
    enemy.alive = true;
    enemy.edible = false;
    enemy.dangerous = false;

    if (enemy.scale > 1.5f) {
        enemy.speed = randomFloat(1.0f, 2.0f);
    } else if (enemy.scale < 1.0f) {
        enemy.speed = randomFloat(3.0f, 5.0f);
    } else {
        enemy.speed = randomFloat(2.0f, 3.5f);
    }

    Color chosenColor = pickUnusedPaletteColor();
    enemy.r = chosenColor.r;
    enemy.g = chosenColor.g;
    enemy.b = chosenColor.b;

    float bodyLength = 44.0f * enemy.scale;
    float margin = bodyLength * 0.65f + 20.0f;
    bool spawnLeft = (randomInt(0, 1) == 0);

    enemy.x = spawnLeft ? -margin : static_cast<float>(WINDOW_WIDTH) + margin;
    enemy.y = randomFloat(120.0f, WINDOW_HEIGHT - 120.0f);
    enemy.direction = spawnLeft ? 1 : -1;
    enemy.angle = randomFloat(-4.0f, 4.0f);

    enemies[index] = enemy;
    enemyRespawnPending[index] = false;
    enemyRespawnTimer[index] = 0.0f;
}

void resetGame() {
    player.x = WINDOW_WIDTH * 0.35f;
    player.y = WINDOW_HEIGHT * 0.52f;
    player.scale = 1.0f;
    player.vx = 0.0f;
    player.vy = 0.0f;
    player.angle = 0.0f;
    player.score = 0;
    player.fishEaten = 0;
    player.alive = true;
    playerFacing = 1;
    gameOver = false;
    frameCounter = 0;

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        enemyRespawnPending[i] = false;
        enemyRespawnTimer[i] = 0.0f;
        spawnEnemy(i);
    }

    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        bubbles[i].x = randomFloat(40.0f, WINDOW_WIDTH - 40.0f);
        bubbles[i].y = randomFloat(40.0f, WINDOW_HEIGHT - 100.0f);
        bubbles[i].radius = randomFloat(4.0f, 10.0f);
        bubbles[i].speed = randomFloat(0.8f, 2.2f);
        bubbles[i].active = true;
    }
}

bool checkCollision(const Fish &a, const Fish &b) {
    float dist = distanceBetween(a.x, a.y, b.x, b.y);
    float threshold = (getCollisionRadius(a) + getCollisionRadius(b)) * 0.75f;
    return dist < threshold;
}

static void updatePlayerState() {
    float inputX = 0.0f;
    float inputY = 0.0f;

    if (keyState['a'] || keyState['A'] || specialKeyState[GLUT_KEY_LEFT]) {
        inputX -= 1.0f;
    }
    if (keyState['d'] || keyState['D'] || specialKeyState[GLUT_KEY_RIGHT]) {
        inputX += 1.0f;
    }
    if (keyState['w'] || keyState['W'] || specialKeyState[GLUT_KEY_UP]) {
        inputY += 1.0f;
    }
    if (keyState['s'] || keyState['S'] || specialKeyState[GLUT_KEY_DOWN]) {
        inputY -= 1.0f;
    }

    float movementSpeed = 5.0f / (1.0f + (player.scale - 1.0f) * 0.16f);
    movementSpeed = clampValue(movementSpeed, 2.0f, 5.0f);

    float targetVX = inputX * movementSpeed;
    float targetVY = inputY * movementSpeed;

    player.vx += (targetVX - player.vx) * 0.22f;
    player.vy += (targetVY - player.vy) * 0.22f;

    if (std::fabs(player.vx) > 0.05f) {
        playerFacing = (player.vx >= 0.0f) ? 1 : -1;
    }

    player.angle = clampValue(player.vy * 4.0f, -18.0f, 18.0f);

    player.x += player.vx;
    player.y += player.vy;

    float playerRadius = getCollisionRadius({0.0f, 0.0f, player.scale, 0.0f, 0.0f, 0.0f, 1, true, false, false});
    float boundX = playerRadius + 15.0f;
    float boundY = playerRadius + 85.0f;

    player.x = clampValue(player.x, boundX, WINDOW_WIDTH - boundX);
    player.y = clampValue(player.y, boundY, WINDOW_HEIGHT - boundX);
}

static void updateBubblesLogic() {
    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        bubbles[i].y += bubbles[i].speed;
        bubbles[i].x += std::sin((bubbles[i].y + static_cast<float>(i) * 18.0f) * 0.02f) * 0.5f;

        if (bubbles[i].y - bubbles[i].radius > WINDOW_HEIGHT) {
            bubbles[i].x = randomFloat(40.0f, WINDOW_WIDTH - 40.0f);
            bubbles[i].y = randomFloat(0.0f, 70.0f);
            bubbles[i].radius = randomFloat(4.0f, 10.0f);
            bubbles[i].speed = randomFloat(0.8f, 2.2f);
        }
    }
}

static void updateEnemyAvailability() {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!enemies[i].alive) {
            continue;
        }

        enemies[i].edible = (player.scale > enemies[i].scale + 0.2f);
        enemies[i].dangerous = (enemies[i].scale > player.scale + 0.2f);
    }
}

static void updateEnemyMovement() {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!enemies[i].alive) {
            continue;
        }

        enemies[i].x += enemies[i].speed * static_cast<float>(enemies[i].direction);

        float bodyHalfWidth = 44.0f * enemies[i].scale * 0.60f;
        float minX = 20.0f + bodyHalfWidth;
        float maxX = WINDOW_WIDTH - 20.0f - bodyHalfWidth;

        if (enemies[i].x < minX) {
            enemies[i].x = minX;
            enemies[i].direction = 1;
        } else if (enemies[i].x > maxX) {
            enemies[i].x = maxX;
            enemies[i].direction = -1;
        }

        enemies[i].angle = clampValue(enemies[i].direction * enemies[i].speed * 0.35f, -8.0f, 8.0f);
    }
}

static void handleEnemyRespawns(float deltaSeconds) {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!enemyRespawnPending[i]) {
            continue;
        }

        enemyRespawnTimer[i] -= deltaSeconds;
        if (enemyRespawnTimer[i] <= 0.0f) {
            spawnEnemy(i);
        }
    }
}

static Fish makePlayerCollisionFish() {
    Fish fish{};
    fish.x = player.x;
    fish.y = player.y;
    fish.scale = player.scale;
    fish.speed = 0.0f;
    fish.r = 0.15f;
    fish.g = 0.70f;
    fish.b = 1.0f;
    fish.direction = playerFacing;
    fish.alive = true;
    fish.edible = false;
    fish.dangerous = false;
    fish.angle = player.angle;
    return fish;
}

static void processCollisions() {
    Fish playerFish = makePlayerCollisionFish();

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!enemies[i].alive) {
            continue;
        }

        if (!checkCollision(playerFish, enemies[i])) {
            continue;
        }

        if (player.scale > enemies[i].scale + 0.2f) {
            enemies[i].alive = false;
            enemies[i].edible = false;
            enemies[i].dangerous = false;
            enemyRespawnPending[i] = true;
            enemyRespawnTimer[i] = 2.0f;

            player.scale = clampValue(player.scale + 0.15f, 1.0f, 4.0f);
            player.score += 10;
            player.fishEaten += 1;
        } else if (enemies[i].scale > player.scale + 0.2f) {
            gameOver = true;
            player.alive = false;
            break;
        }
    }
}

void updateGame() {
    if (gameOver) {
        return;
    }

    updatePlayerState();
    updateEnemyAvailability();
    updateEnemyMovement();
    updateBubblesLogic();
    processCollisions();
    handleEnemyRespawns(0.016f);
    ++frameCounter;
}

// ============================================================
// SECTION 6: Input Handling
//            - keyDown()
//            - specialKeyDown()
// ============================================================

static void keyDown(unsigned char key, int, int) {
    keyState[key] = true;

    if (key == 'r' || key == 'R') {
        resetGame();
    }

    if (key == 27) {
        std::exit(0);
    }
}

static void keyUp(unsigned char key, int, int) {
    keyState[key] = false;
}

static void specialKeyDown(int key, int, int) {
    if (key >= 0 && key < 256) {
        specialKeyState[key] = true;
    }
}

static void specialKeyUp(int key, int, int) {
    if (key >= 0 && key < 256) {
        specialKeyState[key] = false;
    }
}

// ============================================================
// SECTION 7: OpenGL Callbacks
//            - display()
//            - timer()
//            - reshape()
// ============================================================

static void drawSizeBar() {
    const float barX = 30.0f;
    const float barY = WINDOW_HEIGHT - 92.0f;
    const float barWidth = 180.0f;
    const float barHeight = 14.0f;
    float fillWidth = (player.scale / 4.0f) * barWidth;

    glColor4f(1.0f, 1.0f, 1.0f, 0.18f);
    glBegin(GL_QUADS);
    glVertex2f(barX, barY);
    glVertex2f(barX + barWidth, barY);
    glVertex2f(barX + barWidth, barY + barHeight);
    glVertex2f(barX, barY + barHeight);
    glEnd();

    glColor4f(0.15f, 0.95f, 0.55f, 0.95f);
    glBegin(GL_QUADS);
    glVertex2f(barX, barY);
    glVertex2f(barX + fillWidth, barY);
    glVertex2f(barX + fillWidth, barY + barHeight);
    glVertex2f(barX, barY + barHeight);
    glEnd();

    glColor4f(1.0f, 1.0f, 1.0f, 0.85f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(barX, barY);
    glVertex2f(barX + barWidth, barY);
    glVertex2f(barX + barWidth, barY + barHeight);
    glVertex2f(barX, barY + barHeight);
    glEnd();
}

static void drawHud() {
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    std::ostringstream scoreText;
    scoreText << "SCORE: " << player.score;
    drawBitmapString(30.0f, WINDOW_HEIGHT - 30.0f, GLUT_BITMAP_HELVETICA_18, scoreText.str());

    drawSizeBar();

    std::ostringstream eatenText;
    eatenText << "FISH EATEN: " << player.fishEaten;
    drawBitmapString(WINDOW_WIDTH - 170.0f, WINDOW_HEIGHT - 30.0f, GLUT_BITMAP_HELVETICA_18, eatenText.str());

    glColor4f(1.0f, 1.0f, 1.0f, 0.92f);
    drawCenteredBitmapString(WINDOW_WIDTH * 0.5f, 20.0f, GLUT_BITMAP_HELVETICA_12,
                             "WHITE GLOW = Safe to Eat | RED GLOW = Danger!", 7.0f);
}

static void drawGameOverOverlay() {
    glColor4f(0.0f, 0.0f, 0.0f, 0.60f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(WINDOW_WIDTH, 0.0f);
    glVertex2f(WINDOW_WIDTH, WINDOW_HEIGHT);
    glVertex2f(0.0f, WINDOW_HEIGHT);
    glEnd();

    glColor4f(1.0f, 0.18f, 0.18f, 1.0f);
    drawCenteredBitmapString(WINDOW_WIDTH * 0.5f, WINDOW_HEIGHT * 0.53f, GLUT_BITMAP_TIMES_ROMAN_24, "GAME OVER", 14.0f);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    std::ostringstream scoreText;
    scoreText << "Score: " << player.score;
    drawCenteredBitmapString(WINDOW_WIDTH * 0.5f, WINDOW_HEIGHT * 0.47f, GLUT_BITMAP_HELVETICA_18, scoreText.str(), 10.0f);
    drawCenteredBitmapString(WINDOW_WIDTH * 0.5f, WINDOW_HEIGHT * 0.41f, GLUT_BITMAP_HELVETICA_18, "Press R to Restart", 10.0f);
}

static void display() {
    glClear(GL_COLOR_BUFFER_BIT);

    drawEnvironment();
    drawBubbles();
    drawEnemyFish();
    drawPlayer();
    drawHud();

    if (gameOver) {
        drawGameOverOverlay();
    }

    glutSwapBuffers();
}

static void timer(int value) {
    (void)value;
    updateGame();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

static void reshape(int width, int height) {
    if (height == 0) {
        height = 1;
    }

    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0.0, WINDOW_WIDTH, 0.0, WINDOW_HEIGHT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// ============================================================
// SECTION 8: main()
// ============================================================

static void initGame() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    resetGame();

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPointSize(2.0f);
    glLineWidth(1.0f);
}

int main(int argc, char **argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("Fish Survival Game - OpenGL FreeGLUT");

    initGame();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialKeyDown);
    glutSpecialUpFunc(specialKeyUp);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}