cmake_minimum_required(VERSION 3.20)
project(anetcraft C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# OpenDoors is vendored as a plain copy of github.com/RealDeuce/OpenDoors.
set(OPENDOORS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/OpenDoors)

# ANetCRAFT is a console door on every platform.  On Windows it must link
# OpenDoors::StaticConsole: with plain OpenDoors::Static it links fine but
# OpenDoors refuses to start under a console host.
if(WIN32)
    set(OPENDOORS_LINK_TARGET OpenDoors::StaticConsole)
else()
    set(OPENDOORS_LINK_TARGET OpenDoors::Static)
endif()

add_executable(anetcraft src/main.c src/seat.c src/items.c src/world.c src/sim.c src/view.c src/view_hd.c src/ui.c src/term.c src/caps.c src/inflate.c src/hd_data.c
    src/files.c src/prefs.c src/share.c src/scores.c src/ibbs.c src/snd.c src/sound_data.c src/music_data.c)
target_compile_options(anetcraft PRIVATE -Wall -Wextra)
if(AC_TESTING)
    target_compile_definitions(anetcraft PRIVATE AC_TESTING)
endif()
if(WIN32)
    # The resource object only defines resources, so a static library would
    # drop it; add it directly so the local window's toolbar icons appear.
    target_sources(anetcraft PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/OpenDoors/src/ODRes.rc)
    target_link_libraries(anetcraft PRIVATE winhttp)
else()
    target_link_libraries(anetcraft PRIVATE m)
endif()
target_link_libraries(anetcraft PRIVATE ${OPENDOORS_LINK_TARGET})

# The rules, played by robots without a terminal: cmake -DAC_TESTING=ON, then ctest.
if(AC_TESTING AND NOT WIN32)
    enable_testing()
    foreach(t soak complete together)
        add_executable(test-${t} tests/${t}.c src/sim.c src/world.c src/items.c src/files.c src/share.c)
        target_compile_options(test-${t} PRIVATE -UNDEBUG)
        target_link_libraries(test-${t} PRIVATE m)
        file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/run-${t})
    endforeach()
    add_test(NAME soak COMMAND test-soak 31 30000 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/run-soak)
    add_test(NAME complete COMMAND test-complete WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/run-complete)
    add_test(NAME together COMMAND test-together 6 10000 WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/run-together)
endif()
