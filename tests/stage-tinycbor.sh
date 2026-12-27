#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
  echo "Usage: $0 TINYCBOR_SOURCE NEW_LIBRARY_DIRECTORY" >&2
  exit 2
fi
source_dir=$1
destination=$2
if [[ -e "$destination" ]]; then
  echo "Refusing to overwrite $destination" >&2
  exit 2
fi

# This selection follows the TinyCBOR upgrade-7.1 classic Nano baseline.
# Do not copy pretty-printers, validation, JSON, wrappers or examples.
mkdir -p "$destination/src"
for file in cborencoder.c cborencoder_close_container_checked.c cborerrorstrings.c \
  cborparser.c cbor.h cborinternal_p.h cborinternalmacros_p.h compilersupport_p.h; do
  cp "$source_dir/src/$file" "$destination/src/"
done
cp "$source_dir/LICENSE" "$destination/"
cp "$source_dir/src/tinycbor-export.h.in" "$destination/src/tinycbor-export.h"
sed -e 's/@PROJECT_VERSION_MAJOR@/7/g' -e 's/@PROJECT_VERSION_MINOR@/1/g' \
  -e 's/@PROJECT_VERSION_PATCH@/0/g' \
  "$source_dir/src/tinycbor-version.h.in" > "$destination/src/tinycbor-version.h"
cat > "$destination/src/cbor_cfg.h" <<'CFG'
#ifndef CBOR_CFG_H
#define CBOR_CFG_H
#define CBOR_NO_FLOATING_POINT 1
#define CBOR_NO_PRETTY_API 1
#define CBOR_NO_VALIDATION_API 1
#define CBOR_PARSER_MAX_RECURSIONS 8
#endif
CFG
cat > "$destination/library.properties" <<'PROPERTIES'
name=TinyCBOR
version=7.1.0
author=TinyCBOR contributors
maintainer=TinyCBOR contributors
sentence=Staged minimal TinyCBOR C core for PinBridge development.
paragraph=Temporary AVR baseline; not a general Arduino package.
category=Data Processing
url=https://github.com/topquark22/tinycbor
architectures=avr
includes=cbor.h
PROPERTIES
