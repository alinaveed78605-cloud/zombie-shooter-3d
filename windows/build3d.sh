#!/bin/bash
# Builds windows/ZombieShooter3D.exe from ../src/main3d.cpp (run inside WSL)
set -e
cd "$(dirname "$0")"
MODE="-mwindows"; OUT=ZombieShooter3D.exe
[ "$1" = "test" ] && MODE="" && OUT=test3d.exe
x86_64-w64-mingw32-g++-posix -O2 -std=c++17 -Wall -Wextra -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-unused-function ../src/main3d.cpp -I../lib -L../lib/windows -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -static $MODE -o $OUT
echo "built windows/$OUT"
