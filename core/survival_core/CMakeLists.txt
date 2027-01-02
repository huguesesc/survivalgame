cmake_minimum_required(VERSION 3.20)
project(survival_core LANGUAGES CXX)

function(core_settings name)
    set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /permissive- /EHsc /utf-8)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic $<$<NOT:$<CONFIG:Debug>>:-O2>)
    endif()
endfunction()

add_library(survival_core STATIC
    src/json.cpp src/inventory.cpp src/inventory_save.cpp
    src/simulation.cpp src/simulation_save.cpp src/input.cpp
    src/combat.cpp src/combat_save.cpp src/vehicles.cpp src/vehicles_save.cpp
    src/shelter.cpp src/shelter_save.cpp src/physiology.cpp src/physiology_save.cpp
    src/weather.cpp src/weather_save.cpp src/loot.cpp src/loot_save.cpp
    src/crafting.cpp src/crafting_save.cpp src/ai_director.cpp src/ai_director_save.cpp
    src/session_snapshot.cpp src/bodycam.cpp src/inventory_projection.cpp
    src/interaction.cpp src/slice.cpp
    src/audio_events.cpp src/replication.cpp src/ue_bridge.cpp src/pilot_table.cpp
    src/ballistics.cpp src/ballistics_save.cpp src/ai_tactics.cpp src/ai_tactics_save.cpp
    src/world_ledger.cpp src/world_ledger_save.cpp)
target_include_directories(survival_core PUBLIC include)
target_compile_features(survival_core PUBLIC cxx_std_20)
core_settings(survival_core)

option(BUILD_PERSISTENCE "Build separate atomic save adapter" ON)
if(BUILD_PERSISTENCE)
    add_library(survival_persistence STATIC ../survival_persistence/src/atomic_save.cpp)
    target_include_directories(survival_persistence PUBLIC ../survival_persistence/include)
    target_link_libraries(survival_persistence PUBLIC survival_core)
    core_settings(survival_persistence)

    add_executable(survival_headless_slice tools/survival_headless_slice.cpp tools/headless_slice.cpp)
    target_link_libraries(survival_headless_slice PRIVATE survival_persistence)
    core_settings(survival_headless_slice)

    add_executable(survival_soak_24h tools/survival_soak_24h.cpp tools/soak_24h.cpp tools/headless_slice.cpp)
    target_link_libraries(survival_soak_24h PRIVATE survival_persistence)
    core_settings(survival_soak_24h)
endif()

include(CTest)
add_library(survival_benchmarks STATIC tools/benchmark.cpp)
target_include_directories(survival_benchmarks PUBLIC tools)
target_link_libraries(survival_benchmarks PUBLIC survival_core)
core_settings(survival_benchmarks)
add_executable(survival_bench tools/survival_bench.cpp)
target_link_libraries(survival_bench PRIVATE survival_benchmarks)
core_settings(survival_bench)
if(NOT BUILD_TESTING)
    # Preserve library-only builds for engine consumers. The CLI remains an explicit target.
    set_target_properties(survival_bench survival_benchmarks PROPERTIES EXCLUDE_FROM_ALL YES)
endif()

if(BUILD_TESTING)
    function(core_test name library directory)
        add_executable(${name} ${directory}/${name}.cpp)
        target_include_directories(${name} PRIVATE tests)
        target_link_libraries(${name} PRIVATE ${library})
        core_settings(${name})
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    foreach(name IN ITEMS test_inventory_invariants test_simulation_stealth test_input_abstraction
                          test_combat_medical test_vehicles_mobility test_shelter_logistics
                          test_physiology_survival test_bodycam test_ue_contract
                          test_weather_cycle test_loot_scavenging test_crafting_repair test_ai_director
                          test_audio_events test_replication_protocol test_ballistics_attachments
                          test_ue_coop_audio_bridge)
        core_test(${name} survival_core tests)
    endforeach()
    target_compile_definitions(test_ue_contract PRIVATE
        REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../..")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        # False positive inside libstdc++ <regex> with GCC 14 and AddressSanitizer.
        target_compile_options(test_ue_contract PRIVATE -Wno-maybe-uninitialized)
    endif()
    core_test(test_performance_benchmarks survival_benchmarks tests)
    if(BUILD_PERSISTENCE)
        core_test(test_atomic_persistence survival_persistence ../survival_persistence/tests)
        core_test(test_ai_tactics survival_persistence tests)
        core_test(test_vertical_slice survival_persistence tests)
        core_test(test_world_ledger survival_persistence tests)
        core_test(test_headless_slice_60m survival_persistence tests)
        target_sources(test_headless_slice_60m PRIVATE tools/headless_slice.cpp)
        target_include_directories(test_headless_slice_60m PRIVATE tools)
        target_compile_definitions(test_headless_slice_60m PRIVATE
            REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../..")
        core_test(test_soak_24h_stability survival_persistence tests)
        target_sources(test_soak_24h_stability PRIVATE tools/soak_24h.cpp tools/headless_slice.cpp)
        target_include_directories(test_soak_24h_stability PRIVATE tools)
        core_test(test_medical_recovery_and_armor survival_persistence tests)
        target_sources(test_medical_recovery_and_armor PRIVATE tools/soak_24h.cpp tools/headless_slice.cpp)
        target_include_directories(test_medical_recovery_and_armor PRIVATE tools)
        target_compile_definitions(test_medical_recovery_and_armor PRIVATE
            REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../..")
        add_test(NAME survival_headless_slice_cli
                 COMMAND survival_headless_slice --trace-out headless_slice_trace.json)
    endif()
endif()
