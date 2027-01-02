#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 1 ]]; then
  echo "Usage: $0 TINYCBOR_EMBEDDED_SOURCE" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
firmware_version=$(sed -n 's/^version=//p' "$root/library.properties" | tr -d '\r')
if [[ -z $firmware_version ]]; then
  echo "Missing version in library.properties" >&2
  exit 2
fi
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
bash "$root/tests/stage-tinycbor.sh" "$1" "$build/TinyCBOR-Embedded"
cbor="$build/TinyCBOR-Embedded/src"
flags=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -DARDUINO=10819
  -DTINYCBOR_PROFILE=TINYCBOR_PROFILE_MINIMAL -DTINYCBOR_MAX_RECURSIONS=8)
objects=()
for src in "$cbor"/*.c; do
  obj="$build/$(basename "$src").o"
  "${CC:-gcc}" -std=c99 -Wall -Wextra -Werror=implicit-function-declaration \
    "${flags[@]}" -I"$cbor" -c "$src" -o "$obj"
  objects+=("$obj")
done
cppflags=(-std=c++11 -Wall -Wextra -Werror -pedantic "${flags[@]}"
  -DARDUINO_AVR_NANO -D__AVR_ATmega328P__
  -I"$root/src" -I"$root/tests/native/mock" -I"$cbor")
"${CXX:-g++}" "${cppflags[@]}" -x c++ -c "$root/examples/minimal/minimal.ino" -o "$build/minimal.o"
"${CXX:-g++}" "${cppflags[@]}" -x c++ -c "$root/examples/named_methods/named_methods.ino" -o "$build/named_methods.o"
for sketch in configurable_gpio analog_gpio custom_service; do
  "${CXX:-g++}" "${cppflags[@]}" -x c++ -c "$root/examples/$sketch/$sketch.ino" -o "$build/$sketch.o"
done
"${CXX:-g++}" "${cppflags[@]}" "-DPINBRIDGE_EXPECTED_VERSION=\"$firmware_version\"" -no-pie \
  "$root/tests/native/test_controller.cpp" "$root"/src/*.cpp "$root"/src/detail/*.cpp \
  "${objects[@]}" "$build/minimal.o" -o "$build/test_controller"
"$build/test_controller"
