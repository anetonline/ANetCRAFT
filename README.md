<img width="1333" height="965" alt="image" src="https://github.com/user-attachments/assets/18f894f7-1e4f-47df-882b-e435c9fffd62" />

<img width="1326" height="979" alt="image" src="https://github.com/user-attachments/assets/770aab15-45f9-41a4-9c1b-d13bbeba1f91" />

# ANetCRAFT v2.0.4

**A game of digging, building and staying alive, for BBS systems** - by StingRay,
A-Net Online BBS (telnet `bbs.a-net.online:1337`, web `a-net.fyi`)

You start in a field with empty hands. Dig into a tree, make a pickaxe, and find a
place to spend the night. Below lie caves, ore, lava, and the hall of the Guardian.

- **HD in SyncTERM 1.10 or newer and RGTerm**: detailed blocks and creatures, smooth scrolling and real
  light. 24-bit and 256-color half-block displays, and 16-color ANSI for every
  other terminal.
- Sounds and six pieces of music (SyncTERM 2.0 or RGTerm).
- A new world for every player: plains, forest, desert and snow, with caves, ore,
  water, lava, and chests to find.
- Day and night, hunger, farming, cooking, armor, bows, beds, doors, ladders and
  buckets. Seven kinds of creatures and 16 goals.
- **Survival** to win, **Creative** to build.
- **Play together**: up to eight nodes in one shared world, with talk.
- Best survivors on your BBS, an ANSI bulletin, and optional InterBBS scores
  through the A-Net Score Hub.
- Only what changes is sent, and a slow line gets fewer frames, not lag.
- Built on [OpenDoors](https://github.com/RealDeuce/OpenDoors): DOOR32.SYS and
  every other drop file OpenDoors understands. Linux x86-64 and Raspberry Pi
  (ARM64) builds are fully static; Windows builds come in 32- and 64-bit; there
  are FreeBSD and macOS builds too.

## What's new in 2.0.4

- HD now works in RGTerm too. In SyncTERM 1.10a you can turn it on yourself; Auto
  stays with 24-bit color there, because moving pictures flicker in HD. SyncTERM 2.0
  is as it was.
- Fixes for a player who is on two nodes at once: the newest call carries on, and the
  older one says so and stops. Nobody gets locked out.
- On a slow line a caller no longer misses out on HD, sound and music because the
  terminal's answer came late.

## What's new in 2.0.3

- **Faster:** each screen update goes out at once, instead of waiting for the caller's
  computer to confirm the one before.
- **Windows:** faster for callers. The game no longer draws everything a second time
  in the window on the BBS computer, so that window stays blank during a call.
- If the BBS gave the caller's speed as 0 in DOOR32.SYS, the game ran on the BBS
  computer's own screen and the caller saw nothing. It now goes to the caller.

## What's new in 2.0.2

- **Synchronet sysops can install it with one command**: the package now has an
  `install-xtrn.ini`. See [the install guide](docs/INSTALL.md). Thanks to Rob Swindell for
  suggesting it.

## What's new in 2.0.1

- A line that paused for a second lost the rest of what was on its way: HD could
  switch itself off after a minute of waiting, or the screen was left garbled.
  Now the door waits for the line and carries on.

## What's new in 2.0.0

The game was written again from the ground up. The screen no longer flashes, and
all of the above is new or works properly for the first time. Worlds from 1.0 can't
be used.

| Document | For |
|---|---|
| [docs/INSTALL.md](docs/INSTALL.md) | Sysops: setting the door up on Synchronet, Mystic, ENiGMA and others |
| [docs/PLAYING.md](docs/PLAYING.md) | Players: controls, the first day, creatures, playing together |
| [docs/BUILDING.md](docs/BUILDING.md) | Building from source |

## License

ANetCRAFT is released under the MIT license, copyright (c) 2026 Jerry Reed
(StingRay): see [LICENSE](LICENSE).

The third-party code in `third_party/` keeps its own licenses.

OpenDoors is licensed under the GNU LGPL 2.1 (see
`docs/OPENDOORS-LICENSE.txt` in each release); the full source of ANetCRAFT and
the OpenDoors copy it was built with is in the `_source.zip` release archive.
