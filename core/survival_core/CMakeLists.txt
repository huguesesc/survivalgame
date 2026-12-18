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

include(CTest)
if(BUILD_TESTING)
    foreach(name IN ITEMS test_inventory_invariants test_simulation_stealth test_input_abstraction
                          test_combat_medical test_vehicles_mobility)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE survival_core)
        core_settings(${name})
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
endif()
