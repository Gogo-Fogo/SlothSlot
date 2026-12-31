# Developing SlothSlot

## Layout

| Path | What it is |
|---|---|
| `homepatch/sloth_home.s` | HOME Menu cartridge event and idle hooks, including the on/off check |
| `homepatch/build_home_patch.py` | Checks the HOME `code.bin`, assembles the patch, writes `code.ips` |
| `src/setting.h`, `src/version.h` | SD paths, on/off setting, version, supported HOME Menu |
| `settings/main.c` | The SlothSlot app (3DSX and CIA): citro2d UI, stereoscopic top screen, touch buttons |
| `settings/installer.c` | CIA-only installer: HOME version check, staging, upgrade, rollback, uninstall |
| `settings/sha256.h`, `settings/lumaconfig.h`, `settings/ipspatch.h` | Header-only helpers, tested on the host |
| `settings/make_art.py` | Icon, banner textures, banner chime (stereo 32000 Hz or HOME plays it silent) and the app's UI layers (packed into `ui.t3x`) |
| `settings/make_banner.py` | 3D banner model: sloth sprite spinning in front of a dark panel, converted with pycgfx |
| `build.py` | Tests, builds the patch and the app into `dist/` |
| `test.cpp` | Host tests |
| `install.py` | Writes the patch to a console running 3dsDL |

## How the patch works

Luma loads `/luma/titles/0004003000008F02/code.ips` into the HOME Menu at boot. In v1.1 the patch uses the end of the padding after `.text` (0x305D10–0x305FFF), leaving the earlier space available to patches such as 3DS Home Menu Battery.

| Address | Replaces | Hook |
|---|---|---|
| 0x1F2BC0 | `mov r8, #0` in cartridge refresh | `sloth_event` records insertions and clears pending work on removal. |
| 0x296A4C | `ldr r0, =0x3fd4` in the idle frame update | `sloth_idle` waits at least 0.6 seconds, selects the cartridge tile and calls HOME's confirm routine. It retries while the tile is loading, up to 10 seconds from insertion. |

State lives in 24 bytes at 0x382F00, the unused tail of the last `.bss` page. The on/off check uses HOME's own `fs:USER` session and is cached per insertion.

Because the idle hook only runs while HOME is idle on the main menu, opening another app first naturally wins, and a launched game stops the countdown.

`build_home_patch.py` checks every hooked instruction, helper prologue and literal against the `code.bin` before it builds, so it can't produce a patch for a different HOME Menu. Research notes, the Ghidra export and crash dumps from the prototypes are in `../.local/SlothSlot-research/` (not in the repository: they contain Nintendo code).

### Porting to another HOME Menu

Dump that version's `code.bin` (for example with GodMode9), find the equivalent helpers and hook sites, and add a second address table. The app would then need a per-version patch in its RomFS and a table in `version.h`.

## Build

Needs Docker, Git, Python 3 with Pillow, the local `patapon-ctr-packaging:1` image (from `GogosPorts/patapon/tools/ctr-packaging.Dockerfile`; devkitARM, makerom, bannertool), and the decompressed `code.bin` of the USA HOME Menu v30720 dumped from your console. The first build clones pycgfx (pinned) into `../.local/` and installs `gltflib` there if your Python lacks it.

```powershell
$env:SLOTHSLOT_HOME_CODE = 'path\to\code.bin'   # default: ../.local/SlothSlot-research/home-usa/exefs/code.bin
python build.py
```

The script:

1. Runs `test.cpp` in `devkitpro/devkitarm:20260610` and stops on failure.
2. Builds the HOME patch into `../.local/SlothSlot/romfs/code.ips`. That folder is deleted and recreated every build, so keep QA runs elsewhere.
3. Draws the art, copies the README images to `docs/`, and builds the app, installer, banner and CIA.
   `docs/banner.gif` (cut from the site's banner render), `docs/demo.gif` (from the console demo video) and `docs/social.png` (the GitHub link preview, uploaded in the repo settings) are made by hand.
4. Writes `dist/`: `code.ips`, `code.lst` (patch disassembly), `SlothSlot.3dsx`, `SlothSlot.cia`, `SlothSlot-<version>-SD.zip`, the unstripped ELFs, `BUILDINFO.txt` (source commit, HOME `code.bin` hash, Docker image ID) and `SHA256SUMS`.

Everything except the CIA is reproducible byte for byte. The CIA gets a new random ticket on each build, so compare its contents with ctrtool instead (run ctrtool from PowerShell; under Git Bash it prints nothing).

## Releasing

- Bump `src/version.h`.
- Add the previous release's `code.ips` SHA-256 to `knownPatches` in `settings/installer.c`, so the new CIA (and `install.py`, which reads the same list) can update it.
- Bump the app version and store revision in `SlothSlot.unistore`. Keep the GitHub release asset named `SlothSlot.cia` so the store can download it.
- Check the CIA title version with ctrtool before publishing. The Windows MakeROM 0.19.0 binary produced 1.0.0 when given the packed version 1040. Windows MakeROM 0.18.4 produced the expected 1.1.0.
- Archive the `dist/` folder together with the release.

## Tests

```powershell
docker run --rm --network none -v "${PWD}:/work:ro" -w /work devkitpro/devkitarm:20260610 bash -c 'g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=undefined,bounds test.cpp -o /tmp/test && /tmp/test'
```

They cover SHA-256 test vectors, `config.ini` parsing, and IPS merge, conflict and uninstall behavior. The HOME Menu launch path needs hardware validation.

Confirmed on a New 3DS XL, USA 11.17.0-50U, 2026-12-12:

| Check | Result |
|---|---|
| Insert at an idle HOME | launches |
| Holding L + Circle Pad + X while inserting | launches |
| Card already in at boot | not launched |
| Opening another app right after inserting | that app opens, card not launched |
| Off switch, then back on, no restart | both work |

## Console testing over Wi-Fi

`python install.py <3dsDL address> --usa-11.17` checks 3dsDL and `/luma/config.ini`, installs or updates the patch, merges compatible IPS records and verifies the result. It removes older input module files that match known builds. Confirm the HOME Menu version first because 3dsDL can't report it. Exit 3dsDL to HOME before restarting.
