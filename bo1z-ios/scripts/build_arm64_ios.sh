#!/bin/bash
set -e

echo "================================================================="
echo "  BO1 ZOMBIES iOS: Compilacao da Engine (Fase 10) para ARM64 / iOS"
echo "================================================================="

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_ROOT/build_arm64"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

INCLUDES="-I$PROJECT_ROOT/include -I$PROJECT_ROOT/metal_angle"
FLAGS="-std=c++20 -O2 -Wall -Wno-unused-parameter"

SOURCES=(
    "bo1_memory"
    "bo1_math"
    "bo1_cmd"
    "bo1_zlib"
    "bo1_fastfile"
    "bo1_asset_loaders"
    "bo1_map_loader"
    "bo1_ios_import"
    "bo1_audio_vfx"
    "bo1_metal_pipeline"
    "bo1_engine"
    "bo1_diagnostics"
    "xcode_gen"
    "bo1_entity"
    "bo1_gamestate"
    "bo1_events"
    "bo1_zones"
    "bo1_spawner"
    "bo1_assets"
    "bo1_player_weapons"
)

echo "[1/4] Compilando unidades C++ com Clang para AArch64..."
OBJS=()
for name in "${SOURCES[@]}"; do
    clang++ -target aarch64-linux-gnu --sysroot=/usr/aarch64-linux-gnu $FLAGS $INCLUDES \
        -c "$PROJECT_ROOT/src/${name}.cpp" -o "${name}.o"
    OBJS+=("${name}.o")
done

clang++ -target aarch64-linux-gnu --sysroot=/usr/aarch64-linux-gnu $FLAGS $INCLUDES \
    -c "$PROJECT_ROOT/metal_angle/metal_scene_poc.cpp" -o metal_scene_poc.o
OBJS+=("metal_scene_poc.o")

echo "[2/4] Criando biblioteca estatica ARM64 (libbo1z_engine.a)..."
rm -f libbo1z_engine.a
llvm-ar rcs libbo1z_engine.a "${OBJS[@]}"

echo "[3/4] Compilando Mach-O arm64-apple-ios (Freestanding ABI Validation)..."
clang++ -target arm64-apple-ios -std=c++20 -O2 -ffreestanding $INCLUDES \
    -c "$PROJECT_ROOT/tests/test_macho_abi.cpp" -o test_macho_abi.o

echo "[4/4] Verificando formatos dos arquivos compilados:"
file bo1_map_loader.o
file libbo1z_engine.a
file test_macho_abi.o

echo ""
echo "Inspecionando simbolos de libbo1z_engine.a (Fases 8-10):"
llvm-nm --defined-only libbo1z_engine.a | grep -E "BO1_Zlib|DB_Validate|MapLoader_Populate|AudioVFX_Init|BO1_Engine_UnloadZone|BO1_Engine_HandleInterruption|MetalRenderer_GetDrawBatches" | head -n 25

echo ""
echo "================================================================="
echo "  COMPILACAO ARM64 (FASE 10) CONCLUIDA COM SUCESSO!"
echo "================================================================="
