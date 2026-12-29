# Building ANetCRAFT

ANetCRAFT is C99 with CMake. OpenDoors is vendored in `third_party/OpenDoors`
(a copy of https://github.com/RealDeuce/OpenDoors, commit `2325949`,
December 2026) and built as part of the project. The copy carries two fixes:
`patches/opendoors-telnet-cr.patch`, so Enter works with one press over a telnet
socket, and `patches/opendoors-send-stall.patch`, so a line that pauses for a
second doesn't lose output. Apply both with `git apply` if you swap in a fresh
OpenDoors.

## Everything at once (from Linux)

    util/build_all.sh
    util/make_release.sh 2.0.2

`build_all.sh` builds the four release targets below (skipping any whose
compiler isn't installed); `make_release.sh` strips and packages them, with
the docs, into `releases/anetcraft_v2.0.2/`, plus a source archive.

Compilers used: `gcc`, `aarch64-linux-gnu-gcc`, `x86_64-w64-mingw32-gcc`,
`i686-w64-mingw32-gcc` (Debian/Ubuntu packages `gcc`,
`gcc-aarch64-linux-gnu`, `gcc-mingw-w64`).

The FreeBSD and macOS programs are built and played by GitHub
(`.github/workflows/build.yml`), which keeps them as `anetcraft-freebsd` and
`anetcraft-macos`. To package them too, before `make_release.sh`:

    gh run download RUN_ID -n anetcraft-freebsd -D build-freebsd
    gh run download RUN_ID -n anetcraft-macos -D build-macos
    chmod +x build-freebsd/anetcraft build-macos/anetcraft

## One target at a time

| Target | Commands |
|---|---|
| Native (development) | `cmake -S . -B build && cmake --build build` |
| Linux x86-64, static | `cmake -S . -B build-static -DCMAKE_EXE_LINKER_FLAGS=-static && cmake --build build-static` |
| Raspberry Pi / ARM64, static | `cmake -S . -B build-pi -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-toolchain.cmake -DCMAKE_EXE_LINKER_FLAGS=-static && cmake --build build-pi` |
| Windows 64-bit | `cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-toolchain.cmake && cmake --build build-win` |
| Windows 32-bit | `cmake -S . -B build-win32 -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686-toolchain.cmake && cmake --build build-win32` |

The static Linux builds print a linker warning about `getpwuid` from inside
OpenDoors. It is harmless: OpenDoors only uses it to look up the local user
name in local mode.

## Things that matter

- **Windows must link `OpenDoors::StaticConsole`** (CMakeLists.txt does this).
  With plain `OpenDoors::Static` the program links but OpenDoors refuses to
  start in a console.
- **CP437 glyphs are written as `\xNN` escapes**, never typed as Unicode, so
  the binary sends single CP437 bytes. Every source file is plain ASCII.
- **Input is read with `GETIN_RAW`** and arrow-key escape sequences are
  decoded in `src/term.c`. OpenDoors' own translation mode copies every byte
  that arrives within 250 ms of an ESC into a 10-byte static buffer without a
  bounds check (`ODGetIn.c`, `szCurrentSequence`), which an ESC followed by a
  burst of keys overflows. ANetCRAFT never uses that path.
- All screen output goes through one function (`scr_flush` in `src/term.c`),
  which never sends a bare line feed and never writes the bottom-right cell.

## Test build

    cmake -S . -B build-test -DAC_TESTING=ON && cmake --build build-test

A test build reads these from the environment: `AC_SEED=n` (the world), `AC_TICK=n`
(the time; a day is 14400), `AC_AT=x,y`, `AC_LAIR=1` (at the Guardian's door),
`AC_KIT=id*n,...` (things in the pack), `AC_HP=n` and `AC_WEAK=1` (a weak
Guardian). Release builds ignore them.

## Tests

    ctest --test-dir build-test --output-on-failure
    tests/play.py build-static/anetcraft        plays it over a socket like a BBS

`soak` plays at random and checks the rules and the saves, `complete` checks that
the game can be played from an empty pack to a beaten Guardian, and `together`
puts several players in the shared world at once and kills one of them.

## Art and sound

Everything is drawn and synthesized by the scripts in `tools/`, and the results
are in `src/`, so a normal build doesn't need them. To change something:
`python3 tools/make_art.py`, `tools/make_sounds.py`, `tools/make_music.py`
(Python 3 with NumPy and Pillow; the art also needs `cjxl` from libjxl).

## Source layout

| File | What |
|---|---|
| `src/main.c` | OpenDoors set-up, drop files, the menu, keys, the game's clock |
| `src/items.c` | every block and item, and what can be made of them |
| `src/world.c` | making the world, light, water, lava, plants |
| `src/sim.c` | the rules: players, creatures, digging, fighting, saves |
| `src/share.c` | the shared world: a file every node maps into memory, ticked under a lock |
| `src/view.c`, `view_hd.c` | the same world in 16 colors and half blocks, and in HD |
| `src/ui.c` | the pack, crafting, chests, help, goals |
| `src/term.c` | screen buffer, changed-cells-only output, keys and gamepads, frame pacing |
| `src/caps.c` | finds out what the terminal can do; sends the HD art |
| `src/snd.c` | sounds and music |
| `src/scores.c`, `prefs.c`, `files.c` | scores, player settings, safe file writes |
| `src/ibbs.c` | InterBBS score sharing |
| `src/*_data.c`, `hd.h`, `sound_ids.h` | generated by `tools/` |
