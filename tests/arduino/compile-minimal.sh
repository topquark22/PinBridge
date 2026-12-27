#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 1 ]]; then
  echo "Usage: $0 TINYCBOR_SOURCE" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
bash "$root/tests/stage-tinycbor.sh" "$1" "$work/TinyCBOR"
"${ARDUINO_CLI:-arduino-cli}" compile \
  --fqbn "${FQBN:-arduino:avr:nano:cpu=atmega328}" \
  --library "$root" --library "$work/TinyCBOR" \
  --build-path "$work/build" \
  --build-property build.extra_flags=-DCBOR_EXTERNAL_CFG \
  --build-property compiler.c.extra_flags=-Werror=implicit-function-declaration \
  "$root/examples/minimal"
