cmake_minimum_required(VERSION 3.20)
project(BO1Zombies_iOS LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_TESTS "Compilar testes unitarios dos subsistemas" ON)
option(BUILD_IOS_MACH_O "Forcar target arm64-apple-ios no Clang" OFF)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/metal_angle
    ${CMAKE_CURRENT_SOURCE_DIR}/ios_app
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
    if(BUILD_IOS_MACH_O)
        add_compile_options(-target arm64-apple-ios -ffreestanding)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# Biblioteca Estática Integrada do Motor (Fases 2-9)
add_library(bo1z_engine STATIC
    src/bo1_memory.cpp
    src/bo1_math.cpp
    src/bo1_cmd.cpp
    src/bo1_zlib.cpp
    src/bo1_fastfile.cpp
    src/bo1_asset_loaders.cpp
    src/bo1_map_loader.cpp
    src/bo1_ios_import.cpp
    src/bo1_audio_vfx.cpp
    src/bo1_metal_pipeline.cpp
    src/bo1_engine.cpp
    src/bo1_diagnostics.cpp
    src/xcode_gen.cpp
    src/demo_world.cpp
    src/gameplay_fps.cpp
    src/polishing_optimization.cpp
    src/bo1_entity.cpp
    src/bo1_gamestate.cpp
    src/bo1_events.cpp
    src/bo1_zones.cpp
    src/bo1_spawner.cpp
    src/bo1_assets.cpp
    src/bo1_player_weapons.cpp
    metal_angle/metal_scene_poc.cpp
)

# Runtime PoC (Fase 2)
add_executable(bo1z_runtime_poc src/bo1_runtime_poc.cpp)
target_link_libraries(bo1z_runtime_poc PRIVATE bo1z_engine m)

# App Test Harness (Fase 3)
add_executable(bo1z_app_test_harness src/bo1z_app_test_harness.cpp)
target_link_libraries(bo1z_app_test_harness PRIVATE bo1z_engine m)

# Harness de Validação Física (Fase 4)
add_executable(bo1_device_validation_harness src/bo1_device_validation_harness.cpp)
target_link_libraries(bo1_device_validation_harness PRIVATE bo1z_engine m)

# Harness de Demonstração 3D Independente (Fase 5A)
add_executable(demo_3d_independence_harness src/demo_3d_independence_harness.cpp)
target_link_libraries(demo_3d_independence_harness PRIVATE bo1z_engine m)

# Harness de Gameplay FPS e Zombies (Fase 5B)
add_executable(gameplay_fps_harness src/gameplay_fps_harness.cpp)
target_link_libraries(gameplay_fps_harness PRIVATE bo1z_engine m)

# Harness de Polimento e Estresse A16 (Fase 6)
add_executable(polishing_stress_harness src/polishing_stress_harness.cpp)
target_link_libraries(polishing_stress_harness PRIVATE bo1z_engine m)

# Runtime Integrado do Motor (Fase 7)
add_executable(phase7_integrated_runtime src/phase7_integrated_runtime.cpp)
target_compile_options(phase7_integrated_runtime PRIVATE -UNDEBUG)
target_link_libraries(phase7_integrated_runtime PRIVATE bo1z_engine m)

# Runtime Integrado de Assets e Mapas (Fase 8)
add_executable(phase8_integrated_runtime src/phase8_integrated_runtime.cpp)
target_compile_options(phase8_integrated_runtime PRIVATE -UNDEBUG)
target_link_libraries(phase8_integrated_runtime PRIVATE bo1z_engine m)

# Demo Jogável FPS Independente (Fase 9)
add_executable(phase9_playable_demo src/phase9_playable_demo.cpp)
target_compile_options(phase9_playable_demo PRIVATE -UNDEBUG)
target_link_libraries(phase9_playable_demo PRIVATE bo1z_engine m)

if(BUILD_TESTS)
    foreach(test_target
        test_ptr32_abi
        test_memory_low4gb
        test_hunk_allocator
        test_fastfile_loader
        test_metal_pipeline
        test_entity_system
        test_gamestate_events
        test_zones_spawner
        test_assets_weapons_metal
        test_fastfile_v2_integrity
        test_assets_textures_models_map
        test_gameplay_integration
        test_ios_stability_audit
    )
        add_executable(${test_target} tests/${test_target}.cpp)
        target_compile_options(${test_target} PRIVATE -UNDEBUG)
        target_link_libraries(${test_target} PRIVATE bo1z_engine m)
    endforeach()
endif()
