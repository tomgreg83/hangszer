#!/bin/sh
# Builds the plug-in for the system it runs on (Mac, Windows or Linux) and tests it, without opening a
# window. With "install", also copies it to where a host looks for it.
#   sh plugin/build.sh           sh plugin/build.sh install
set -e
cd "$(dirname "$0")/.."
FLAGS="-std=c++17 -O2 -Wall -I thirdparty/clap/include"
mkdir -p bin
limit() { perl -e 'alarm 120; exec @ARGV' "$@"; }    # a test that hangs is stopped
case "$(uname -s)" in
Darwin)
	CXX=clang++
	FLAGS="$FLAGS -arch arm64"
	OUT=bin/HangszerSynth.clap
	PLUGIN=$OUT/Contents/MacOS/HangszerSynth
	rm -rf "$OUT/Contents/Resources"
	mkdir -p "$OUT/Contents/MacOS" "$OUT/Contents/Resources"
	cp plugin/Info.plist "$OUT/Contents/Info.plist"
	cp plugin/fonts/GUST-FONT-LICENSE.txt "$OUT/Contents/Resources/TeXGyreHeros-LICENSE.txt"    # the typeface's licence goes where it goes
	$CXX $FLAGS -fobjc-arc -bundle -fvisibility=hidden plugin/hangszer_clap.cpp plugin/panel_mac.mm -framework Cocoa -o "$PLUGIN"
	codesign --force --sign - "$OUT"
	TARGET="$HOME/Library/Audio/Plug-Ins/CLAP" ;;
Linux)
	CXX=g++
	OUT=bin/HangszerSynth.clap
	PLUGIN=$OUT
	$CXX $FLAGS -shared -fPIC -fvisibility=hidden plugin/hangszer_clap.cpp plugin/panel_x11.cpp -lX11 -o "$PLUGIN"
	cp plugin/fonts/GUST-FONT-LICENSE.txt bin/HangszerSynth-TeXGyreHeros-LICENSE.txt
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
	cp plugin/fonts/GUST-FONT-LICENSE.txt bin/HangszerSynth-TeXGyreHeros-LICENSE.txt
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
