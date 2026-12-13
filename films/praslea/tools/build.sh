#!/bin/sh
# Builds the state exporter and the soundtrack, then writes out/gpu/* and out/sound.wav.
set -e
cd "$(dirname "$0")/.."
mkdir -p out
${CXX:-g++} -O2 -std=c++20 src/state.cpp -o out/state
${CXX:-g++} -O2 -std=c++20 src/sound.cpp -o out/sound
./out/state out/gpu
./out/sound out/sound.wav
