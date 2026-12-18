#!/bin/bash
# PATINA (NINE HANDS | DSP) - compilation locale sous macOS (Xcode + CMake 3.22+ + Git)
cd "$(dirname "$0")"
cmake -B build -G Xcode && cmake --build build --config Release && \
echo "Done : build/Patina_artefacts/Release/VST3/Patina.vst3 (a copier dans ~/Library/Audio/Plug-Ins/VST3)"
