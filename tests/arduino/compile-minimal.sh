#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
  echo "Usage: $0 TINYCBOR_EMBEDDED_SOURCE [minimal|named_methods|configurable_gpio|analog_gpio|custom_service]" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cli=${ARDUINO_CLI:-arduino-cli}
source_dir=$1
sketch=${2:-minimal}
case "$sketch" in
  minimal|named_methods|configurable_gpio|analog_gpio|custom_service) ;;
  *)
    echo "Unknown sketch: $sketch" >&2
    exit 2
    ;;
esac
cli_root=$root
cli_work=$work

if [[ $(uname -s) == CYGWIN* ]]; then
  # Cygwin runs the staging script; Arduino CLI is a native Windows executable.
  source_dir=$(cygpath -u "$source_dir")
  if [[ -z ${ARDUINO_CLI:-} ]] && ! command -v "$cli" >/dev/null 2>&1; then
    cli="${ProgramFiles:-C:/Program Files}/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
  fi
  if [[ $cli == */* || $cli == *\\* ]]; then
    cli=$(cygpath -u "$cli")
  fi
  if ! command -v "$cli" >/dev/null 2>&1; then
    echo "Arduino CLI not found. Set ARDUINO_CLI to the path to arduino-cli.exe." >&2
    exit 2
  fi
  cli_root=$(cygpath -am "$root")
  cli_work=$(cygpath -am "$work")
fi

bash "$root/tests/stage-tinycbor.sh" "$source_dir" "$work/TinyCBOR-Embedded"
"$cli" compile \
  --fqbn "${FQBN:-arduino:avr:nano:cpu=atmega328}" \
  --library "$cli_root" --library "$cli_work/TinyCBOR-Embedded" \
  --build-path "$cli_work/build" \
  --build-property compiler.c.extra_flags=-Werror=implicit-function-declaration \
  "$cli_root/examples/$sketch"
