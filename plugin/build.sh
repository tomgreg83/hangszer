#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
# GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
# Builds the plug-in for the system it runs on (Mac, Windows or Linux) and tests it, without opening a
# window. With "install", also copies it to where a host looks for it.
#   sh plugin/build.sh           sh plugin/build.sh install
set -e
cd "$(dirname "$0")/.."
FLAGS="-std=c++17 -O2 -Wall -I thirdparty/clap/include"
mkdir -p bin
limit() { perl -e 'alarm 120; exec @ARGV' "$@"; }    # a test that hangs is stopped
# The licences go wherever the built files go. $1: the folder and the start of the file names.
notices() {
	cp plugin/fonts/GUST-FONT-LICENSE.txt "$1TeXGyreHeros-LICENSE.txt"
	cp LICENSE "$1LICENSE.txt"
	cp ADDITIONAL_TERMS.md "$1ADDITIONAL_TERMS.txt"
	cp THIRD_PARTY.md "$1THIRD_PARTY.txt"
}
case "$(uname -s)" in
Darwin)
	CXX=clang++
	FLAGS="$FLAGS -arch arm64"
	OUT=bin/HangszerSynth.clap
	PLUGIN=$OUT/Contents/MacOS/HangszerSynth
	rm -rf "$OUT/Contents/Resources"
	mkdir -p "$OUT/Contents/MacOS" "$OUT/Contents/Resources"
	cp plugin/Info.plist "$OUT/Contents/Info.plist"
	notices "$OUT/Contents/Resources/"
	$CXX $FLAGS -fobjc-arc -bundle -fvisibility=hidden plugin/hangszer_clap.cpp plugin/panel_mac.mm -framework Cocoa -o "$PLUGIN"
	codesign --force --sign - "$OUT"
	TARGET="$HOME/Library/Audio/Plug-Ins/CLAP" ;;
Linux)
	CXX=g++
	OUT=bin/HangszerSynth.clap
	PLUGIN=$OUT
	$CXX $FLAGS -shared -fPIC -fvisibility=hidden plugin/hangszer_clap.cpp plugin/panel_x11.cpp -lX11 -o "$PLUGIN"
	notices bin/HangszerSynth-
	TARGET="$HOME/.clap" ;;
MINGW* | MSYS* | CYGWIN*)
	# Clang with Microsoft's libraries: their math is far quicker than MinGW's, which the synth leans on for every
	# sample. MinGW's g++ still works where there is no clang. Either way nothing extra is needed beside the plug-in.
	if command -v clang++ >/dev/null; then
		CXX=clang++
		FLAGS="$FLAGS -fms-runtime-lib=static -D_CRT_SECURE_NO_WARNINGS"
	else
		CXX=g++
		FLAGS="$FLAGS -static"
	fi
	echo "compiler: $($CXX --version | head -1)"
	OUT=bin/HangszerSynth.clap
	PLUGIN=$OUT
	$CXX $FLAGS -shared plugin/hangszer_clap.cpp plugin/panel_win.cpp -lgdi32 -luser32 -o "$PLUGIN"
	notices bin/HangszerSynth-
	limit() { "$@"; }
	TARGET="$LOCALAPPDATA/Programs/Common/CLAP" ;;
*)
	echo "no build for $(uname -s)"
	exit 1 ;;
esac
$CXX $FLAGS plugin/test_view.cpp -o bin/test_view
limit bin/test_view
$CXX $FLAGS plugin/test_plugin.cpp -o bin/test_plugin
limit bin/test_plugin "$PLUGIN"
if [ "$(uname -s)" = Darwin ]; then
	$CXX $FLAGS -fobjc-arc plugin/test_panel_mac.mm -framework Cocoa -o bin/test_panel
	limit bin/test_panel "$PLUGIN"
fi
if [ "$1" = "install" ]; then
	mkdir -p "$TARGET"
	rm -rf "$TARGET/HangszerSynth.clap"
	cp -R "$OUT" "$TARGET/"
	echo "installed in $TARGET"
fi
