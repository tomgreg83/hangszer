#!/bin/sh
# Builds the plug-in for this Mac and tests it (headless). With "install", also copies it to where Bitwig looks.
#   sh plugin/build_mac.sh           sh plugin/build_mac.sh install
set -e
cd "$(dirname "$0")/.."
FLAGS="-std=c++17 -O2 -Wall -arch arm64 -I thirdparty/clap/include"
BUNDLE="bin/HangszerTestTone.clap"
mkdir -p "$BUNDLE/Contents/MacOS"
cp plugin/Info.plist "$BUNDLE/Contents/Info.plist"
clang++ $FLAGS -bundle -fvisibility=hidden plugin/hangszer_clap.cpp -o "$BUNDLE/Contents/MacOS/HangszerTestTone"
codesign --force --sign - "$BUNDLE"
clang++ $FLAGS plugin/test_plugin.cpp -o bin/test_plugin
perl -e 'alarm 60; exec @ARGV' bin/test_plugin "$BUNDLE/Contents/MacOS/HangszerTestTone"
if [ "$1" = "install" ]; then
	mkdir -p "$HOME/Library/Audio/Plug-Ins/CLAP"
	rm -rf "$HOME/Library/Audio/Plug-Ins/CLAP/HangszerTestTone.clap"
	cp -R "$BUNDLE" "$HOME/Library/Audio/Plug-Ins/CLAP/"
	echo "installed in ~/Library/Audio/Plug-Ins/CLAP"
fi
