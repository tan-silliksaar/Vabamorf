#!/usr/bin/env bash
# Build the standalone Vabamorf spell-check WASM module.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WASM_DIR="$ROOT/wasm"
BUILD_DIR="$WASM_DIR/build"
RELEASE_DIR="$ROOT/release"
DICT="$ROOT/dct/binary/et.dct"
VERSION="$(sed -n 's/.*SPELL_ABI_VERSION = \([0-9][0-9]*\).*/\1/p' "$WASM_DIR/spell_abi.h" | head -n1)"
WASM_NAME="vabamorf-${VERSION}.wasm"
DOC_NAME="vabamorf-${VERSION}.md"

if ! command -v emcc >/dev/null 2>&1; then
  echo "emcc (Emscripten) is required" >&2
  exit 1
fi

mkdir -p "$BUILD_DIR" "$RELEASE_DIR"

python3 "$WASM_DIR/embed_dict.py" "$DICT" "$BUILD_DIR/et_dct.c"

FLAGS=(
  -O2
  -DNDEBUG
  -Dunix
  -std=gnu++11
  -fwasm-exceptions
  -fno-delete-null-pointer-checks
  -fdata-sections
  -ffunction-sections
)

compile_dir() {
  local src_dir="$1"
  local out_dir="$2"
  mkdir -p "$out_dir"
  local f
  for f in "$src_dir"/*.cpp; do
    emcc "${FLAGS[@]}" -c "$f" -o "$out_dir/$(basename "$f" .cpp).o"
  done
}

echo "Compiling libraries..."
compile_dir "$ROOT/lib/fsc" "$BUILD_DIR/fsc"
compile_dir "$ROOT/lib/etana" "$BUILD_DIR/etana"
compile_dir "$ROOT/lib/etyhh" "$BUILD_DIR/etyhh"
compile_dir "$ROOT/lib/proof" "$BUILD_DIR/proof"

echo "Compiling ABI wrapper..."
emcc "${FLAGS[@]}" -c "$WASM_DIR/spell_abi.cpp" -o "$BUILD_DIR/spell_abi.o"
emcc "${FLAGS[@]}" -c "$WASM_DIR/wasm_fopen.cpp" -o "$BUILD_DIR/wasm_fopen.o"
emcc -O2 -DNDEBUG -c "$BUILD_DIR/et_dct.c" -o "$BUILD_DIR/et_dct.o"

echo "Linking ${WASM_NAME}..."
emcc -O2 -DNDEBUG -fwasm-exceptions \
  "$BUILD_DIR/spell_abi.o" \
  "$BUILD_DIR/wasm_fopen.o" \
  "$BUILD_DIR/et_dct.o" \
  "$BUILD_DIR"/proof/*.o \
  "$BUILD_DIR"/etyhh/*.o \
  "$BUILD_DIR"/etana/*.o \
  "$BUILD_DIR"/fsc/*.o \
  -o "$RELEASE_DIR/$WASM_NAME" \
  --no-entry \
  -s STANDALONE_WASM=1 \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s INITIAL_MEMORY=33554432 \
  -s STACK_SIZE=1048576 \
  -s SUPPORT_LONGJMP=0 \
  -s EXPORTED_FUNCTIONS='["_spell_init","_spell_register_dict","_spell_alloc","_spell_free","_spell_check","_spell_suggest","_spell_suggestion_ptr","_spell_suggestion_len","_spell_version"]' \
  -Wl,--gc-sections

cp "$WASM_DIR/ABI.md" "$RELEASE_DIR/$DOC_NAME"
echo "Wrote $RELEASE_DIR/$WASM_NAME"
echo "Wrote $RELEASE_DIR/$DOC_NAME"
ls -l "$RELEASE_DIR/$WASM_NAME" "$RELEASE_DIR/$DOC_NAME"
