#!/bin/sh
set -e
cd "$(dirname "$0")/.."
mkdir -p out
${CXX:-g++} -O3 -march=native -ffast-math -std=c++20 $(pkg-config --cflags freetype2) src/render.cpp -o out/render.new $(pkg-config --libs freetype2) -lpthread
mv out/render.new out/render
${CXX:-g++} -O2 -std=c++20 src/sound.cpp -o out/sound 2>/dev/null || true
