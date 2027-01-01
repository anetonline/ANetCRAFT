# Installing ANetCRAFT

## 1. Copy the files

Unpack the archive for your system into a folder of its own, for example
`/sbbs/xtrn/anetcraft/` (Linux, FreeBSD, macOS) or `C:\sbbs\xtrn\anetcraft\` (Windows).

| Archive | Use on |
|---|---|
| `anetcraft_v2.0.4_linux-x64-static.tar.gz` | 64-bit Linux (any distribution - no libraries needed) |
| `anetcraft_v2.0.4_linux-arm64-pi.tar.gz` | Raspberry Pi 3 or newer running 64-bit Raspberry Pi OS, other ARM64 Linux |
| `anetcraft_v2.0.4_win64.zip` | 64-bit Windows |
| `anetcraft_v2.0.4_win32.zip` | 32-bit Windows, or if the 64-bit one won't start |
| `anetcraft_v2.0.4_freebsd-x64.tar.gz` | 64-bit FreeBSD 14 or newer (no libraries needed) |
| `anetcraft_v2.0.4_macos.tar.gz` | macOS 11 or newer, Apple silicon or Intel |

On Linux, make sure the program is executable: `chmod +x anetcraft`.

The macOS program isn't signed with an Apple developer certificate. If macOS
refuses to open it after a download, run this once in its folder:
`xattr -d com.apple.quarantine anetcraft`.

The door is best started **in its own folder** (the "start-up directory").
It creates a `data/` folder there for the worlds, scores and settings; the BBS
user the door runs as needs write access to it. All nodes must run the door
from the **same folder**: that's how players meet in the shared world.

## 2. Add it to your BBS

ANetCRAFT reads a **DOOR32.SYS** drop file and talks to the caller's socket
through it. Pass the drop file with `-D`.

### Synchronet

**The quick way:** put the files in `xtrn/anetcraft`, go to Synchronet's `exec`
directory and run (`./jsexec` on Linux and other Unix systems)

    jsexec install-xtrn.js ../xtrn/anetcraft

or, as sysop while online, `;exec ?install-xtrn ../xtrn/anetcraft`. It reads the
door's `install-xtrn.ini`, asks which section you want it in, and adds it with
the settings below. If ANetCRAFT is already on your menu you don't need this:
just replace the program.

**By hand**, in SCFG > External Programs > Online Programs:

| Setting | Value |
|---|---|
| Name | `ANetCRAFT` |
| Internal Code | `ANETCRFT` |
| Start-up Directory | `../xtrn/anetcraft` |
| Command Line | `anetcraft%. -D %f` |
| Multiple Concurrent Users | Yes |
| Native Executable/Script | Yes |
| BBS Drop File Type | DOOR32.SYS |
| Place Drop File In | Node Directory |

Synchronet turns `%.` into `.exe` on Windows and into nothing elsewhere.

Either way Synchronet runs a native door works: with the caller's socket
named in DOOR32.SYS, or with the door's standard input/output connected to
the caller (DOOR32.SYS then says comm type 0, handle -1, and ANetCRAFT uses
stdio). Leave "Pause After Execution" off.

### Mystic

Menu command `D3` (DOOR32 door), data:
`/mystic/doors/anetcraft/anetcraft -D %Pdoor32.sys` (Windows: `anetcraft.exe -D %Pdoor32.sys`)
with the door's folder as the working directory.

### ENiGMA 1/2

```
anetcraft: {
    module: abracadabra
    config: {
        name: ANetCRAFT
        dropFileType: DOOR32
        cmd: /path/to/anetcraft/anetcraft
        args: [ "-D", "{dropFilePath}" ]
        cwd: /path/to/anetcraft
        io: stdio
    }
}
```

It has to be `io: stdio`: with `io: socket`, callers see a blank screen.

### Other BBS software

Anything that writes DOOR32.SYS (or another drop file OpenDoors reads:
DOOR.SYS, DORINFO1.DEF, CHAIN.TXT, SFDOORS.DAT, ...) will work. Point `-D`
at the drop file. Some systems write DOOR32.SYS with comm type 2 and
handle -1 to mean "use standard input/output"; ANetCRAFT recognises that and
uses stdio instead of a socket.

## 3. Try it locally

    ./anetcraft -L          (Windows: anetcraft.exe -L)

starts a local session in your own terminal (an 80x24 or larger window).

## What it keeps in `data/`

- `worlds/` - each caller's survival world and creative world (30 KB or so
  each), and the world everybody shares:
  - `together.sav` is the shared world, `xxxxxxxx-together.sav` each player's
    pack and progress in it. Delete `together.sav` while nobody is in it, and
    the next caller finds a new world (everyone starts it from nothing).
  - `together-*.live` is the shared world while somebody plays. It's made again
    when it's needed. Don't delete it while somebody is in it.
  - A world that can't be read is renamed to `.bad`, not thrown away.
- `scores.txt` - the best survivors, one line for each player, top 25. Creative
  worlds don't count.
- `anetcraft-scores.ans` - top 15 as an ANSI screen, rewritten whenever a score
  goes up. Show it from a menu or a logon script if you like.
- `players/` - each caller's display, sound and music settings.

Worlds are saved every minute, on leaving, and when a caller drops or runs out
of time. Back up `data/worlds/` with the rest of your BBS.

The shared world needs a folder on the BBS computer itself. If your nodes run on
several computers with the door on a network drive, let the door run on one of
them only.

### Upgrading from 1.0

2.0 is a new program: replace everything, in a folder of its own if you like.
Worlds from 1.0 can't be used. The options `--saves`, `-seed`, `-creative` and
`-mp` are gone; everything is in the menu.

## InterBBS score sharing (optional)

ANetCRAFT can share scores with other BBSes through the A-Net Score Hub,
https://scores.a-net.online (the same hub PUMPKO, ANetRACE, ANetFLIGHT and Ashline use).
A second page appears under Best survivors (Left / Right), with each player's BBS
beside their name.

**Turn it on** from the door's folder, once:

    ./anetcraft --enroll "Your BBS Name"     (Windows: anetcraft.exe --enroll "Your BBS Name")

Use the same 1-20 character BBS name you use everywhere else. This
registers your BBS with the hub and saves a private credential in
`hub/sync.json` (Linux: readable only by you). That's all. Never publish
or share that file.

- **Already enrolled for PUMPKO, ANetRACE, ANetFLIGHT or Ashline?** The hub won't enroll the
  same BBS name twice. Copy that game's `hub/sync.json` into ANetCRAFT's
  `hub/` folder and change `"game"` to `"anetcraft"`; the same identity
  works for every game.
- **Turn it off:** delete `hub/sync.json`. Nothing is sent without it.

**How scores travel.** When a player leaves a world with a
better score than before, the door appends it to
`data/interbbs-outbox.tsv`. When a caller enters and leaves the door,
`anetcraft --sync` runs in the background: it sends anything new, signed
with your credential, and downloads fresh InterBBS boards. A checkpoint
(`data/interbbs-sync.cursor`) only moves on once the hub has accepted a
score, so a dropped connection or a hub outage just means the next sync
sends it, and nothing can be counted twice. You can also run
`./anetcraft --sync` from cron or the Windows Task Scheduler.

**Requirements.** Linux and Raspberry Pi: `curl` (for HTTPS, using the
system's certificate store). FreeBSD: `pkg install curl`, and if you run
`--sync` from cron, make sure the crontab's `PATH` includes `/usr/local/bin`.
macOS: nothing extra (`curl` is included). Windows: nothing extra (it uses WinHTTP;
Windows 7 needs TLS 1.2 enabled and current root certificates).

**Diagnostics:** `./anetcraft --sync` prints what happened;
`./anetcraft --interbbs-test` only refreshes the boards (sends nothing).
Background syncs print nowhere, so the result of the last one is kept in
`data/interbbs-sync.log`.

## Requirements and notes

- Callers need an ANSI terminal of at least 80x24 with the CP437 character
  set (SyncTERM, NetRunner, Mystic/ENiGMA web clients, PuTTY with CP437...).
  Callers without ANSI are told so and can still choose to try.
- **HD** needs SyncTERM 1.10 or newer, or RGTerm, in an 80-column screen mode with
  8- or 9-pixel wide characters. Music needs SyncTERM 2.0 or RGTerm. The pictures are sent once per call and take about 470 KB
  (SyncTERM with JPEG XL; more without); the sounds (460 KB) and the music are
  kept in SyncTERM's cache for the next call, and are sent while the caller
  is in the menu.
- Walking in HD sends about 10 KB/s, and nothing at all is sent while nothing
  moves. On a slower line the door sends fewer frames instead of falling behind.
- The caller's time limit and inactivity timeout are enforced by OpenDoors.
- In Windows local mode (`-L`) OpenDoors' status line is turned off so the
  sysop's window shows the same 24 rows the caller sees.
