cmake_minimum_required(VERSION 3.16)
project(nes_live LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g -gdwarf-4)
endif()

# 1. Shared flags and include paths
add_library(nes_common INTERFACE)
target_include_directories(nes_common INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/lib
)
target_compile_options(nes_common INTERFACE
    $<$<CONFIG:Release>:-O2>
    -Wall
    -Wextra
)
target_link_libraries(nes_common INTERFACE ${CMAKE_DL_LIBS})

# Optional code coverage instrumentation
option(ENABLE_COVERAGE "Enable gcov code coverage" OFF)
if(ENABLE_COVERAGE)
    target_compile_options(nes_common INTERFACE --coverage -O0 -g)
    target_link_options(nes_common INTERFACE --coverage)
endif()

# 2. Shared compiled library (used by both nes_live and nes_tests)
add_library(nes_core STATIC
    src/GameStreamer.cpp
    src/NesCore.cpp
    src/ZeldaGame.cpp
)
target_link_libraries(nes_core PUBLIC nes_common)

# Optional API docs + UML diagrams: `cmake --build build --target docs`
find_package(Doxygen OPTIONAL_COMPONENTS dot)
if(DOXYGEN_FOUND)
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Generating Doxygen docs in build/docs/html"
        VERBATIM)
endif()

# 3. Main FLTK executable
set(FLTK_SKIP_FLUID ON)
find_package(FLTK REQUIRED)

add_executable(nes_live
    src/nes_live.cpp
    include/GameWindow.hpp
    include/NesCanvas.hpp
    include/RamField.hpp
)
target_include_directories(nes_live PRIVATE ${FLTK_INCLUDE_DIRS})
target_link_libraries(nes_live PRIVATE nes_core ${FLTK_LIBRARIES})

# 4. GoogleTest executable (optional: skipped if GoogleTest isn't installed)
find_package(GTest)
if(GTest_FOUND)
    enable_testing()

    add_executable(nes_tests
        tests/GameStreamer_test.cpp
        tests/NesCore_test.cpp
        tests/ZeldaGame_test.cpp
    )
    target_link_libraries(nes_tests PRIVATE
        nes_core
        GTest::gtest_main
    )

    include(GoogleTest)
    # Run from the project root so the relative ROM/core/state paths resolve
    gtest_discover_tests(nes_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
else()
    message(STATUS "GoogleTest not found: nes_tests will not be built")
endif()
