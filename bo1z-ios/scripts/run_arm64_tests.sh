#!/bin/bash
set -e

echo "================================================================="
echo "  BO1 ZOMBIES iOS: Testes e Runtimes ARM64 via QEMU (Fases 2-10)"
echo "================================================================="

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_ROOT/build_tests_arm64"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

INCLUDES="-I$PROJECT_ROOT/include -I$PROJECT_ROOT/metal_angle"
CXX="aarch64-linux-gnu-g++"
FLAGS="-std=c++20 -O2 -Wall -Wno-unused-parameter"
QEMU="qemu-aarch64 -L /usr/aarch64-linux-gnu"

ENGINE_SRCS=(
    "$PROJECT_ROOT/src/bo1_memory.cpp"
    "$PROJECT_ROOT/src/bo1_math.cpp"
    "$PROJECT_ROOT/src/bo1_cmd.cpp"
    "$PROJECT_ROOT/src/bo1_zlib.cpp"
    "$PROJECT_ROOT/src/bo1_fastfile.cpp"
    "$PROJECT_ROOT/src/bo1_asset_loaders.cpp"
    "$PROJECT_ROOT/src/bo1_map_loader.cpp"
    "$PROJECT_ROOT/src/bo1_ios_import.cpp"
    "$PROJECT_ROOT/src/bo1_audio_vfx.cpp"
    "$PROJECT_ROOT/src/bo1_metal_pipeline.cpp"
    "$PROJECT_ROOT/src/bo1_engine.cpp"
    "$PROJECT_ROOT/src/bo1_diagnostics.cpp"
    "$PROJECT_ROOT/src/xcode_gen.cpp"
    "$PROJECT_ROOT/src/bo1_entity.cpp"
    "$PROJECT_ROOT/src/bo1_gamestate.cpp"
    "$PROJECT_ROOT/src/bo1_events.cpp"
    "$PROJECT_ROOT/src/bo1_zones.cpp"
    "$PROJECT_ROOT/src/bo1_spawner.cpp"
    "$PROJECT_ROOT/src/bo1_assets.cpp"
    "$PROJECT_ROOT/src/bo1_player_weapons.cpp"
)

TESTS=(
    "test_ptr32_abi"
    "test_memory_low4gb"
    "test_hunk_allocator"
    "test_fastfile_loader"
    "test_metal_pipeline"
    "test_entity_system"
    "test_gamestate_events"
    "test_zones_spawner"
    "test_assets_weapons_metal"
    "test_fastfile_v2_integrity"
    "test_assets_textures_models_map"
    "test_gameplay_integration"
    "test_ios_stability_audit"
)

for t in "${TESTS[@]}"; do
    echo ""
    echo "[TEST ARM64] Compilando e Executando ${t}..."
    $CXX $FLAGS $INCLUDES "$PROJECT_ROOT/tests/${t}.cpp" "${ENGINE_SRCS[@]}" -o "${t}" -lm
    $QEMU "./${t}"
done

echo ""
echo "[RUNTIME ARM64] Compilando e Executando phase7_integrated_runtime..."
$CXX $FLAGS $INCLUDES "$PROJECT_ROOT/src/phase7_integrated_runtime.cpp" "${ENGINE_SRCS[@]}" -o phase7_integrated_runtime -lm
$QEMU ./phase7_integrated_runtime

echo ""
echo "[RUNTIME ARM64] Compilando e Executando phase8_integrated_runtime..."
$CXX $FLAGS $INCLUDES "$PROJECT_ROOT/src/phase8_integrated_runtime.cpp" "${ENGINE_SRCS[@]}" -o phase8_integrated_runtime -lm
$QEMU ./phase8_integrated_runtime

echo ""
echo "[DEMO ARM64] Compilando e Executando phase9_playable_demo..."
$CXX $FLAGS $INCLUDES "$PROJECT_ROOT/src/phase9_playable_demo.cpp" "${ENGINE_SRCS[@]}" -o phase9_playable_demo -lm
$QEMU ./phase9_playable_demo

echo ""
echo "================================================================="
echo "  TODOS OS 13 TESTES E RUNTIMES (FASE 10) PASSARAM NO ARM64!"
echo "================================================================="
