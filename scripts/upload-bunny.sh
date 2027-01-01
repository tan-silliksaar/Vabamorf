#!/usr/bin/env bash
# Upload the versioned WASM module and descriptive files to Bunny Storage.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RELEASE_DIR="$ROOT/release"
VERSION="$(sed -n 's/.*SPELL_ABI_VERSION = \([0-9][0-9]*\).*/\1/p' "$ROOT/wasm/spell_abi.h" | head -n1)"
WASM_NAME="vabamorf-${VERSION}.wasm"
DOC_NAME="vabamorf-${VERSION}.md"
DEST_BASE="https://storage.bunnycdn.com/eestiword/vabamorf"

if [[ -z "${BUNNY_KEY:-}" ]]; then
  echo "BUNNY_KEY is required" >&2
  exit 1
fi

upload() {
  local file="$1"
  local name="$2"
  local content_type="$3"
  if [[ ! -f "$file" ]]; then
    echo "missing $file" >&2
    exit 1
  fi
  echo "Uploading $name"
  curl --fail --silent --show-error \
    --request PUT \
    --url "${DEST_BASE}/${name}" \
    --header "AccessKey: ${BUNNY_KEY}" \
    --header "Content-Type: ${content_type}" \
    --upload-file "$file"
  echo
}

upload "$RELEASE_DIR/$WASM_NAME" "$WASM_NAME" "application/wasm"
upload "$RELEASE_DIR/$DOC_NAME" "$DOC_NAME" "text/markdown; charset=utf-8"
