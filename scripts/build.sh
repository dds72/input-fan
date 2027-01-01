#!/bin/sh
set -eu
mkdir -p build
c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/InputFan tests/control.cpp firmware/InputFan/FanControl.cpp -o build/test-control
build/test-control
build/venv/bin/python scripts/create_update_key.py
build/venv/bin/python tests/update.py
sh scripts/arduino.sh compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashMode=dio,PartitionScheme=no_fs \
  --build-property "compiler.cpp.extra_flags=-I$PWD/build/ota-config" \
  --build-path build/c3 firmware/InputFan
