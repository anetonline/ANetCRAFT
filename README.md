# ANetCRAFT Door (C / OpenDoors)

A Minecraft-style survival game playable over any ANSI BBS terminal --
mine, craft, build, fight, and explore four depth-tiered levels down
to a capstone boss fight. A ground-up rewrite of the original C#/.NET
door in C against [OpenDoors](https://github.com/theweirdo/OpenDoors),
the same library ANetBBS's RDQ3 and ANetCHESS doors use.

This is a **binary-only release** -- each package below contains a
ready-to-run door executable for one platform, no compiler or build
step required. Pick the package that matches your BBS server:

- `linux-x64-static` -- Linux x86-64 (statically linked, no
  dependencies to install)
- `linux-arm64-pi` -- Raspberry Pi 4+ / other ARM64 Linux
- `win64` -- Windows x64
- `win32` -- Windows x86 (32-bit)

## Registering with your BBS

Standard OpenDoors door -- reads `DOOR32.SYS`, `DOOR.SYS`, or
`DORINFO1.DEF`, whichever your BBS drops. Point the door command at
the binary with `-D<dropfiledir>`:

```
/path/to/anetcraft -D%Pdoor32.sys
```

Local testing without a real BBS session: `-L`.

## Starting a game

Every session opens on a menu: **Continue** your last save (shown only
if one exists, with its mode and day), **New Game -- Survival**,
**New Game -- Creative**, **Host Multiplayer**, **Join Multiplayer**, or
**Quit**. Starting a new game overwrites your save the next time you
save or quit.

Host starts a fresh shared survival world (the common case -- two
people starting a game together); Join connects to whichever door
session in the same save directory is currently hosting. Hosting from a
continued save, or in Creative mode, isn't in the menu -- use the
`-mp host` command-line flag below for that.

## Command-line options

| Flag | Purpose |
|---|---|
| `-D<path>` | Drop file directory (standard OpenDoors convention) |
| `-L` | Force local mode (no dropfile needed) -- for testing |
| `--saves <dir>` | Save directory (default: `saves`) |
| `-seed <n>` | Fixed world seed for a new game (default: random) |
| `-creative` | Skip the startup menu and jump straight into a brand-new Creative game (fly, instant-break, no hunger death) |
| `-mp host` | Skip straight to hosting -- still shows the startup menu so you can Continue/New Survival/New Creative as the host, not just a fresh survival world |
| `-mp guest` | Join a local multiplayer host (same `--saves` dir) -- skips the menu, joins the host's world directly |

## Controls

| Key | Action |
|---|---|
| A / D | Move left / right |
| W / Space | Jump (fly up in Creative) |
| S | Crouch/swim down (fly down in Creative) |
| Arrow keys | Move the mine/place cursor |
| F | Mine block, or attack a mob under the cursor |
| P | Place the selected hotbar item |
| E | Eat the selected hotbar item (if it's food) |
| 1-9 | Select hotbar slot |
| I | Inventory (arrows navigate, Enter swaps into the selected hotbar slot) |
| C | Crafting menu (arrows navigate, Enter crafts) |
| ? | Help -- a paginated, detailed reference (Left/Right or Space to page, ? or Esc to close) |
| Q | Quit -- asks to confirm, autosaves, then returns to the main menu (not a full exit) |

## Game features

- **Survival mode**: health + hunger, real death (full respawn at your
  starting point, hp/hunger restored, no item loss) and hostile mobs
  at night (zombie, skeleton, creeper -- creeper explodes after a
  short fuse if you stay close).
- **Creative mode**: fly freely, instant-break, no hunger/death.
- **Crafting**: a table (place one first) unlocks tools, weapons, and
  glass; four tool tiers (wood/stone/iron/diamond).
- **Four depth-tiered levels** -- Surface, Shallow Caves, Deep Caves,
  and The Depths -- each announced with a banner the first time you
  reach it. Reach The Depths with a diamond pickaxe and diamond sword
  ever crafted, and a one-time capstone Guardian encounter appears;
  defeating it is the game's actual win condition. First-time ore
  discoveries and mob kills are announced the same way, and are all
  tracked in your save so they persist across sessions.
- **Local multiplayer**: one host + one guest, real-time, sharing the
  same world -- `-mp host` / `-mp guest` pointed at the same
  `--saves` directory.
- **Save/load**: autosaves periodically and on quit; per-BBS-username
  save file.

## Version

ANetCRAFT Door (C/OpenDoors) v1.0 -- paired with ANetBBS and ANetSoftware
