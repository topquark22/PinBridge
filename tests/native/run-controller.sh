#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
  echo "Usage: $0 TINYCBOR_EMBEDDED_SOURCE [avr|esp8266]" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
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
case ${2:-avr} in
  avr) target=(-DARDUINO_AVR_NANO -D__AVR_ATmega328P__) ;;
  esp8266) target=(-DARDUINO_ARCH_ESP8266 -DARDUINO_ESP8266_NODEMCU) ;;
  *) echo "Unknown target: $2" >&2; exit 2 ;;
esac
cppflags=(-std=c++11 -Wall -Wextra -Werror -pedantic "${flags[@]}"
  "${target[@]}"
  -I"$root/src" -I"$root/tests/native/mock" -I"$cbor")
"${CXX:-g++}" "${cppflags[@]}" -x c++ -c "$root/examples/minimal/minimal.ino" -o "$build/minimal.o"
"${CXX:-g++}" "${cppflags[@]}" -x c++ -c "$root/examples/named_methods/named_methods.ino" -o "$build/named_methods.o"
"${CXX:-g++}" "${cppflags[@]}" -no-pie \
  "$root/tests/native/test_controller.cpp" "$root"/src/*.cpp "$root"/src/detail/*.cpp \
  "${objects[@]}" "$build/minimal.o" -o "$build/test_controller"
"$build/test_controller"
