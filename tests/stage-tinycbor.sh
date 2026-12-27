#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
  echo "Usage: $0 TINYCBOR_EMBEDDED_SOURCE NEW_LIBRARY_DIRECTORY" >&2
  exit 2
fi
source_dir=$1
destination=$2
if [[ -e "$destination" ]]; then
  echo "Refusing to overwrite $destination" >&2
  exit 2
fi

# Stage the packaged dependency without replacing its configuration or headers.
if [[ ! -f "$source_dir/src/TinyCBOREmbedded.h" || ! -f "$source_dir/library.properties" ]]; then
  echo "Expected a TinyCBOR-Embedded Arduino library checkout." >&2
  exit 2
fi
mkdir -p "$destination"
cp -R "$source_dir/src" "$destination/"
cp "$source_dir/LICENSE" "$source_dir/library.properties" "$destination/"
