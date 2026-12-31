# SlothSlot to-do

On 2026-12-12 SlothSlot moved from a Rehid-based input module (screen matching and injected taps) to a HOME Menu patch. The module's open items (Rehid license, matcher accuracy, sleep battery use) went with it.

## Before a public release

- [ ] Test the CIA end to end on the console: fresh install, update from the 2026-12-12 prototype patch, removal of the old module pair, two-press uninstall, **X** restart.
- [ ] Check the app's unsupported-version and stale screens (for example by temporarily changing `SLOTHSLOT_HOME_VERSION`).
- [ ] Bottom-screen art the right way round and banner with the 3D slider up (the emulator's screenshots come out black).
- [ ] More HOME Menu versions and regions (EUR, JPN; see "Porting" in DEVELOPING.md). USA v30720 only for now.

## r/3DSPorts Seal of Quality

Checklist: `console/guides/seal-of-quality-and-dev-picks.md` in the workspace.

- [x] 3D HOME Menu banner (spinning sprite) and jingle.
- [x] Settings UI with touch, custom graphics and both screens.
- [x] Stereoscopic 3D in the app (per-layer depth).
- [x] Simple install: one CIA, which checks the Luma option and HOME version.
- [x] "How it's made" (Claude Code in the pipeline) and credits in the README; MIT license.
- [x] Console test passed 2026-12-13 (works on the New 3DS XL). Frame rate isn't a criterion for a tool.
- [x] Public GitHub repo (required by r/3dshomebrew rule 11) and the v1.0.0 release with the CIA and SD ZIP.
- [x] QR codes (FBI CIA and UniStore) in the README; the website shows the CIA code once `releaseUrl` is set. Both resolve since v1.0.0.
- [x] UniStore entry (`SlothSlot.unistore`).
- [x] App runs in Azahar's Old 3DS mode (start, toggle, touch, animations).
- [ ] v1.1 hardware test on an original 3DS or 3DS XL running USA 11.17.0-50U with Luma game patching enabled.
- [ ] EUR/JPN HOME support.
- [ ] Post to the Seal thread with the megalist details (install type, size, perf, 3D, dual screen, online, AI use).

## Test on the console

- [x] Insert at idle HOME launches.
- [x] Held buttons and Circle Pad don't block it.
- [x] Card in at boot isn't launched.
- [x] Another app opened first wins.
- [x] Off switch works without a restart.
- [ ] A folder open when the card goes in: nothing should happen.
- [ ] DS card and a card with a pending system-update prompt.
- [ ] Sleep and wake with a card inserted.

### v1.1 on an original 3DS or 3DS XL

- [ ] Install the same CIA used on New 3DS, install the HOME Menu patch from the app, and reboot with the slot empty. Confirm a 3DS cartridge launches on insertion.
- [ ] Repeat with a quick remove and reinsert of the same cartridge, and during the return to HOME after closing a game. Verify each insertion launches once.
- [ ] Reboot with a cartridge inserted and wake from sleep with it still inserted. Verify each leaves HOME open. Turn auto-launch off and confirm a fresh insertion waits for manual launch. Turn it back on and repeat the launch test.
- [ ] With the USA battery percentage patch installed, install SlothSlot from the app and reboot. Verify the battery percentage and cartridge launch both work. Uninstall SlothSlot with **Y** twice and reboot. Verify the battery percentage still works and the original battery patch file is restored.

## Build and release

- [x] Git repository, `dist/` ignored.
- [x] Reproducible SD ZIP (fixed entry dates).
- [x] `build.py` runs the host tests first; QA folders live outside the work tree.
- [x] `BUILDINFO.txt` records the source commit, HOME `code.bin` hash and Docker image ID.
- [x] Release names: `SlothSlot.cia`, `SlothSlot-<version>-SD.zip`, `/3ds/SlothSlot/SlothSlot.3dsx`.

## Optional

- [ ] Card art with the dark plastic and keying tab, keeping the wide shape.
- [x] Custom 3D banner: the sloth sprite spins in front of a dark leafy panel (`settings/make_banner.py`). Check it on the console.
