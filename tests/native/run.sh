#!/usr/bin/env bash
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT

python3 "$root/tests/native/generate_vectors.py" "$build/vectors.h"
"${CXX:-g++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
  -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie \
  -DARDUINO_AVR_NANO -D__AVR_ATmega328P__ \
  -I"$root/src" -I"$root/tests/native/mock" -I"$build" \
  "$root/tests/native/test_foundation.cpp" \
  "$root/src/detail/SmpHeader.cpp" "$root/src/detail/SmpSerial.cpp" \
  "$root/src/detail/ServiceRegistry.cpp" "$root/src/detail/SmpDispatcher.cpp" \
  "$root/src/detail/NamedRegistry.cpp" "$root/src/detail/ArduinoSerialTransport.cpp" -o "$build/test_foundation"
"$build/test_foundation"
