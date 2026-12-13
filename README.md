# SlothSlot: Autoboot cartridges

I made SlothSlot for my New Nintendo 3DS XL. Insert a cartridge at the HOME Menu, and the game starts by itself about half a second later. It's a 616-byte Luma3DS patch for the HOME Menu, with a small app to turn it on or off. **Version 1.0.1 is out.**

[![On my New 3DS XL: a cartridge goes in at the HOME Menu and the game starts by itself](docs/demo.gif)](https://youtu.be/8PNbD6_YziA)

[Watch on YouTube](https://youtu.be/8PNbD6_YziA)

## Install

<img src="docs/qr-cia.png" width="180" align="right" alt="QR code for the latest SlothSlot.cia">

You need Luma3DS with **Enable game patching** turned on, and the **USA HOME Menu (System Settings shows 11.17.0-50U)**. To turn the option on, hold **SELECT** while powering on, select it, then press **START** to save and boot.

1. Scan the QR code with FBI (**Remote Install → Scan QR Code**), or install `SlothSlot.cia` from the [latest release](https://github.com/Gogo-Fogo/SlothSlot/releases/latest).
2. Open **SlothSlot** from the HOME Menu. It checks the Luma option and your HOME Menu version.
3. Press **A** to install. The app writes the patch to a temporary file, checks it, and only then puts it in place.
4. Press **X** to restart now, or restart later. The patch loads at boot.

> [!IMPORTANT]
> Luma applies the patch without checking the version, so on any other HOME Menu the console would crash at boot. The app refuses to install on any other version. EUR and JPN need their own addresses; see [DEVELOPING.md](DEVELOPING.md).

**Universal-Updater:** add the store with [this QR code](docs/qr-unistore.png) or `https://raw.githubusercontent.com/Gogo-Fogo/SlothSlot/main/SlothSlot.unistore`. It shows when a new version is out.

**SD card:** only if System Settings shows 11.17.0-50U. Extract `SlothSlot-<version>-SD.zip` to the root of the SD card. It holds the patch (`luma/titles/0004003000008F02/code.ips`), the on/off app for the Homebrew Launcher (`3ds/SlothSlot/SlothSlot.3dsx`) and the license. If `luma/titles/0004003000008F02/code.ips` already exists, another HOME Menu patch is installed. Stop there: only one can be used.

## Using it

Go to the HOME Menu with the slot empty, then insert a 3DS cartridge. It still works while you're scrolling. Holding buttons or the Circle Pad doesn't stop it: if they moved the cursor, SlothSlot puts it back on the cartridge first. If you open another app right after inserting, that app wins. A cartridge that's already in at boot isn't launched; take it out and insert it again.

It waits for screen transitions to finish. It does nothing if a folder is open, if 2.5 seconds pass without a chance to launch, or while a game or app is running.

Open the **SlothSlot** app to turn it off or on. Tap the switch or press **A**. It takes effect at the next insertion, with no restart. **Y** twice uninstalls, **X** restarts, and **B** exits. The sloth stays awake while auto-launch is on and dozes off when it's off.

## Design notes

- **Inside the HOME Menu, not the input driver.** The first version replaced the console's input module and tapped the cartridge's icon for you. The patch now calls HOME's own "open" routine, the one the A button uses. It doesn't run in the background, so games run exactly as before. If something goes wrong, only HOME is affected, and holding SELECT at boot turns patching off.
- **0.6 seconds, not ten.** The old module watched the screen and recognised the cartridge in 184 of 225 test frames. The patch reads HOME's own record of the cartridge and starts it 0.6 seconds after HOME sees it.
- **616 bytes.** The old module was 72 KB plus an IR patch. The patch is small enough to check by hand. It clashes with no input mod, and it needs only Luma's game patching.
- **Safe installs.** The app never replaces or removes a file it doesn't recognise. It updates an earlier SlothSlot patch in place and removes the old AutoCart/SlothSlot input module only when the files match known builds.
- **One version at a time.** The patch hooks exact addresses in one HOME Menu version, so each region and HOME update needs its own support.

## Screenshots

| The app, in Azahar | The 3D banner on the HOME Menu |
| --- | --- |
| ![The SlothSlot app on both screens](docs/app.png) | ![The sloth spins in front of a dark leafy panel](docs/banner.gif) |

*On the console, the app's text uses the system font.*

## After a system update

A system update can replace the HOME Menu. If it does, open the SlothSlot app **before restarting**. It will say that the HOME Menu is no longer supported. Press **Y** twice to remove the patch.

If the HOME Menu already crashes at boot, power off, put the SD card in a PC and delete `/luma/titles/0004003000008F02/code.ips`.

To remove SlothSlot, open the app, press **Y** twice and restart. You can then delete the app in System Settings → Data Management. By hand, delete `/luma/titles/0004003000008F02/code.ips` and `/3ds/SlothSlot/` from the SD card.

## Limits

- USA HOME Menu 11.17.0-50U only. Tested on a New 3DS XL. The app also runs in Azahar's Old 3DS mode, but I haven't tested the patch on a real Old 3DS.
- If the game needs an update and the console can't reach the update server, the 3DS shows its usual error (for example 005-4270 on a region-changed console). Install the update with FBI, or turn wireless off.
- Removing a cartridge while its game is running crashes the game, as it does without SlothSlot.

## Tools and credits

Built with [devkitARM](https://devkitpro.org/), [libctru](https://github.com/devkitPro/libctru), [citro2d](https://github.com/devkitPro/citro2d), [citro3d](https://github.com/devkitPro/citro3d) and [tex3ds](https://github.com/devkitPro/tex3ds), packaged with [makerom](https://github.com/3DSGuy/Project_CTR) and [bannertool](https://github.com/carstene1ns/3ds-bannertool), and tested in [Azahar](https://azahar-emu.org/) and on a New 3DS XL. I dump the HOME Menu with [GodMode9](https://github.com/d0k3/GodMode9) and use [Ghidra](https://ghidra-sre.org/) for reverse engineering. Development uses an AI-assisted pipeline with [Claude Code](https://claude.com/claude-code).

- [Luma3DS](https://github.com/LumaTeam/Luma3DS): applies the patch to the HOME Menu at boot.
- [pycgfx](https://github.com/skyfloogle/pycgfx) by skyfloogle: converts the spinning 3D banner to CGFX (MIT).

The art and sound are drawn by `settings/make_art.py`. SlothSlot is MIT licensed; see [LICENSE](LICENSE). To build it yourself, see [DEVELOPING.md](DEVELOPING.md).

Use **Watch → Custom → Releases** on GitHub to hear about new versions.

[SlothSlot on Gogo's Tools](https://gogo-fogo.github.io/gogos-ports/tools.html) · [tsvetanski.com](https://www.tsvetanski.com/)
