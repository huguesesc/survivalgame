cmake_minimum_required(VERSION 3.20)
project(survival_core LANGUAGES CXX)

function(core_settings name)
    set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /permissive- /EHsc /utf-8)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -O2)
    endif()
endfunction()

add_library(survival_core STATIC
    src/json.cpp src/inventory.cpp src/inventory_save.cpp
    src/simulation.cpp src/simulation_save.cpp src/input.cpp
    src/combat.cpp src/combat_save.cpp src/vehicles.cpp src/vehicles_save.cpp)
target_include_directories(survival_core PUBLIC include)
target_compile_features(survival_core PUBLIC cxx_std_20)
core_settings(survival_core)

# M6 headless 60-minute vertical-slice stress harness (Package 7).
set(SURVIVAL_PILOT_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../data/gemenos_pilot")
add_executable(survival_headless_slice tools/survival_headless_slice.cpp)
target_link_libraries(survival_headless_slice PRIVATE survival_core)
target_compile_definitions(survival_headless_slice PRIVATE
    SURVIVAL_DEFAULT_DATA_DIR="${SURVIVAL_PILOT_DATA_DIR}")
core_settings(survival_headless_slice)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME test_headless_vertical_slice
             COMMAND survival_headless_slice --data-dir ${SURVIVAL_PILOT_DATA_DIR}
                     --seed 4242 --verify-determinism)
    foreach(name IN ITEMS test_inventory_invariants test_simulation_stealth test_input_abstraction
                          test_combat_medical test_vehicles_mobility)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE survival_core)
        core_settings(${name})
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
endif()
