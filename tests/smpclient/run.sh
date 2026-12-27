#!/usr/bin/env bash
# Linux/Unix PTY-based cross-client conformance test.
set -euo pipefail

if [[ $# != 1 ]]; then
  echo "Usage: $0 TINYCBOR_SOURCE" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
bash "$root/tests/stage-tinycbor.sh" "$1" "$build/TinyCBOR"
cbor="$build/TinyCBOR/src"
flags=(-DCBOR_EXTERNAL_CFG)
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
"${CXX:-g++}" "${cppflags[@]}" -pthread \
  "$root/tests/smpclient/server.cpp" "$root"/src/*.cpp "$root"/src/detail/*.cpp \
  "${objects[@]}" -o "$build/server"
"${PYTHON:-python3}" "$root/tests/smpclient/interop.py" "$build/server"
