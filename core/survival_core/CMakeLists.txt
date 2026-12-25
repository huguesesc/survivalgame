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
    src/session_snapshot.cpp)
target_include_directories(survival_core PUBLIC include)
target_compile_features(survival_core PUBLIC cxx_std_20)
core_settings(survival_core)

option(BUILD_PERSISTENCE "Build separate atomic save adapter" ON)
if(BUILD_PERSISTENCE)
    add_library(survival_persistence STATIC ../survival_persistence/src/atomic_save.cpp)
    target_include_directories(survival_persistence PUBLIC ../survival_persistence/include)
    target_link_libraries(survival_persistence PUBLIC survival_core)
    core_settings(survival_persistence)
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
                          test_physiology_survival)
        core_test(${name} survival_core tests)
    endforeach()
    core_test(test_performance_benchmarks survival_benchmarks tests)
    if(BUILD_PERSISTENCE)
        core_test(test_atomic_persistence survival_persistence ../survival_persistence/tests)
    endif()
endif()
