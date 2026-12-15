#!/bin/sh
# Parses the application sources against tools/stubs so obvious mistakes are
# caught without a Haiku machine. This does NOT replace building on Haiku:
# the stubs are a hand-written subset of the real kits.

set -e
cd "$(dirname "$0")/.."

for file in src/main.cpp src/RadioWindow.cpp src/RadioView.cpp src/StreamWindow.cpp src/SettingsWindow.cpp src/RadioBrowser.cpp src/Player.cpp src/StreamSource.cpp src/AdapterIO.cpp src/Settings.cpp src/PodcastLibrary.cpp src/PodcastIndex.cpp src/PodcastWindow.cpp Canvas.cpp; do
	echo "checking $file"
	g++ -fsyntax-only -std=c++17 -Wall -Wextra -Wno-multichar -I. -Itools/stubs "$file"
done

echo "syntax check finished"
