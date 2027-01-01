#!/bin/sh
set -eu
export ARDUINO_DIRECTORIES_DATA="$PWD/build/data"
export ARDUINO_DIRECTORIES_DOWNLOADS="$PWD/build/downloads"
export ARDUINO_DIRECTORIES_USER="$PWD/build/user"
export ARDUINO_BUILD_CACHE_PATH="$PWD/build/cache"
export ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS=https://espressif.github.io/arduino-esp32/package_esp32_index.json
exec arduino-cli "$@"
