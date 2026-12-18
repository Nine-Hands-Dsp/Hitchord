#!/bin/bash
set -e
cd "$(dirname "$0")"
cmake -B build -G Xcode
cmake --build build --config Release --target Hitchord_VST3
mkdir -p dist && cp -R build/Hitchord_artefacts/Release/VST3/Hitchord.vst3 dist/
codesign --force --deep --sign - dist/Hitchord.vst3
[ "$1" = install ] && cp -R dist/Hitchord.vst3 ~/Library/Audio/Plug-Ins/VST3/
echo "Termine : dist/Hitchord.vst3"
