#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
${CXX:-g++} -std=c++17 -Wall -Wextra -Isrc tests/podcast_test.cpp src/PodcastLibrary.cpp -lcurl -lexpat -o "$work/test"
"$work/test"
${CXX:-g++} -std=c++17 -Wall -Wextra -Isrc tests/podcast_index_test.cpp src/PodcastIndex.cpp src/PodcastLibrary.cpp -lcurl -lexpat -o "$work/index-test"
"$work/index-test"
${CXX:-g++} -std=c++17 -Wall -Wextra -Isrc tests/audio_header_test.cpp src/PodcastLibrary.cpp -lcurl -lexpat -o "$work/header-test"
"$work/header-test"
${CXX:-g++} -std=c++17 -Wall -Wextra -Isrc tests/podcast_history_test.cpp -o "$work/history-test"
"$work/history-test"
${CXX:-g++} -std=c++17 -Wall -Wextra -Isrc tests/opml_test.cpp src/PodcastLibrary.cpp -lcurl -lexpat -o "$work/opml-test"
"$work/opml-test"
