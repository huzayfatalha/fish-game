# Fish Survival Game using OpenGL and FreeGLUT

A small 2D aquarium game for a computer graphics lab. The player controls a fish, eats smaller fish to grow, and avoids larger fish. The project is written in C++ with OpenGL and FreeGLUT.

## Features

- Manual graphics algorithms:
  - Midpoint Circle Algorithm for fish bodies and bubbles
  - Bresenham Line Algorithm for plants, fins, and aquarium borders
- 2D transformations with translation, rotation, and scaling
- Animation using `glutTimerFunc`
- Keyboard controls with arrow keys or WASD
- Score tracking and game over state
- Bitmap text UI

## Project Structure

- `src/main.cpp` - complete game source
- `CMakeLists.txt` - build configuration

## Controls

- `W`, `A`, `S`, `D` or arrow keys to move
- `R` to restart after game over
- `Esc` to exit

## Build Instructions

### Option 1: Direct MinGW Build

This is the simplest path on Windows if `g++` and FreeGLUT are installed:

```bash
g++ src/main.cpp -o FishSurvivalGame.exe -lfreeglut -lopengl32 -lglu32
```

### Option 2: CMake Build

If CMake is installed in your environment, you can also use:

```bash
cmake -S . -B build
cmake --build build
```

### Run

After building with MinGW, run:

```bash
FishSurvivalGame.exe
```

After building with CMake, the executable location depends on the generator:

```bash
build\\Debug\\FishSurvivalGame.exe
```

or

```bash
build\\FishSurvivalGame.exe
```

depending on your setup.

## Notes for Viva

- The fish body and bubbles use the Midpoint Circle Algorithm, implemented manually in `drawCircleMidpoint()`.
- Plants, fins, and borders use the Bresenham Line Algorithm, implemented manually in `drawLineBresenham()`.
- `glTranslatef`, `glRotatef`, and `glScalef` are applied inside `drawFish()`.
- `glutTimerFunc()` calls `updateGame()` every 16 ms to animate movement smoothly.
- Collision detection uses the distance formula.
