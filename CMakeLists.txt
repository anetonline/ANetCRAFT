cmake_minimum_required(VERSION 3.20)
project(anetcraft C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# OpenDoors builds its own shared+static libs and examples/tests by
# default -- ANetCRAFT only needs the static lib linked in. Same
# CACHE...FORCE pattern rdq3_opendoors/ANetCHESS use.
set(OPENDOORS_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(OPENDOORS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/OpenDoors)

# OpenDoors distinguishes Windows GUI vs. console executables at link
# time (OpenDoors::Static vs. OpenDoors::StaticConsole). Without
# StaticConsole on Windows, od_parse_cmd_line() refuses to run under a
# console host ("requires a Windows GUI executable") -- confirmed live
# on RDQ3/ANetCHESS via a real Wine run, not just a clean cross-compile.
# ANetCRAFT is a plain console door on every platform, same as those two.
if(WIN32)
    set(OPENDOORS_LINK_TARGET OpenDoors::StaticConsole)
else()
    set(OPENDOORS_LINK_TARGET OpenDoors::Static)
endif()

# Explicit file list, not a glob -- same reasoning as rdq3_opendoors's
# CMakeLists.txt: a stray file can never silently get pulled in or left
# out. Grows one entry per rewrite phase; Phase 0 is just the
# OpenDoors-session bootstrap proving the real-time tick loop works.
add_executable(anetcraft
    src/main.c
    src/door_init.c
    src/blockdefs.c
    src/world.c
    src/render.c
    src/input.c
    src/player.c
    src/physics.c
    src/mining.c
    src/ui.c
    src/mob.c
    src/progress.c
    src/save.c
    src/mp.c
)
target_link_libraries(anetcraft PRIVATE m)
target_link_libraries(anetcraft PRIVATE ${OPENDOORS_LINK_TARGET})
