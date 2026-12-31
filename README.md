# SlothSlot: Autoboot cartridges

Insert a cartridge at the HOME Menu and SlothSlot starts it for you. It uses a small Luma3DS HOME Menu patch and an app with an on/off switch. **Version 1.1.0** retries when the cartridge tile is still loading and can coexist with compatible HOME Menu patches.

[![On my New 3DS XL: a cartridge goes in at the HOME Menu and the game starts by itself](docs/demo.gif)](https://youtu.be/8PNbD6_YziA)

[Watch on YouTube](https://youtu.be/8PNbD6_YziA)

## Install

<img src="docs/qr-cia.png" width="180" align="right" alt="QR code for the latest SlothSlot.cia">

You need Luma3DS with **Enable game patching** turned on, and the **USA HOME Menu (System Settings shows 11.17.0-50U)**. To turn the option on, hold **SELECT** while powering on, select it, then press **START** to save and boot.

1. Scan the QR code with FBI (**Remote Install → Scan QR Code**), or install `SlothSlot.cia` from the [latest release](https://github.com/Gogo-Fogo/SlothSlot/releases/latest).
2. Open **SlothSlot** from the HOME Menu. It checks the Luma option and your HOME Menu version.
3. Press **A** to install or upgrade. If **Other patch (OK)** appears, this combines SlothSlot with the existing patch. If **Conflicts** appears, the app keeps the existing file.
4. Press **X** to restart now, or restart later. The patch loads at boot.

> [!IMPORTANT]
> Luma applies the patch without checking the version, so on any other HOME Menu the console would crash at boot. The app refuses to install on any other version. EUR and JPN need their own addresses; see [DEVELOPING.md](DEVELOPING.md).

**Universal-Updater:** open **Settings → Select UniStore → +** and add the SlothSlot store with [this QR code](docs/qr-unistore.png) or `https://raw.githubusercontent.com/Gogo-Fogo/SlothSlot/main/SlothSlot.unistore`. The store downloads `SlothSlot.cia` from the public GitHub release. Open SlothSlot from HOME after the download to install or update the patch and restart.

**SD card:** for a fresh install on 11.17.0-50U only, extract the SD ZIP to the root of the SD card. If `luma/titles/0004003000008F02/code.ips` already exists, use the CIA installer so it can check and preserve compatible patches.

## Using it

Go to the HOME Menu with the slot empty, then insert a 3DS cartridge. It still works while you're scrolling. Holding buttons or the Circle Pad doesn't stop it: if they moved the cursor, SlothSlot puts it back on the cartridge first. If you open another app right after inserting, that app wins. A cartridge that's already in at boot isn't launched; take it out and insert it again.

It waits up to 10 seconds for the cartridge tile to load and for HOME to become ready. It waits while a folder is open or an app is suspended.

Open the **SlothSlot** app to turn it off or on. Tap the switch or press **A**. It takes effect at the next insertion, with no restart. **Y** twice uninstalls, **X** restarts, and **B** exits. The sloth stays awake while auto-launch is on and dozes off when it's off.

## Design notes

- **Inside the HOME Menu, not the input driver.** The first version replaced the console's input module and tapped the cartridge's icon for you. The patch now calls HOME's own "open" routine, the one the A button uses. It doesn't run in the background, so games run exactly as before. If something goes wrong, only HOME is affected, and holding SELECT at boot turns patching off.
- **Launch timing.** The patch uses HOME's cartridge events and waits at least 0.6 seconds before its first launch attempt.
- **Compatible patches.** The installer combines HOME Menu IPS patches whose writes do not overlap. Uninstall removes SlothSlot's records and preserves the other patch. PC tests verified this with the USA release of 3DS Home Menu Battery v1.2.0.
- **One version at a time.** The patch hooks exact addresses in one HOME Menu version, so each region and HOME update needs its own support.

## Screenshots

| The app, in Azahar | The 3D banner on the HOME Menu |
| --- | --- |
| ![The SlothSlot app on both screens](docs/app.png) | ![The sloth spins in front of a dark leafy panel](docs/banner.gif) |

*On the console, the app's text uses the system font.*

## After a system update

A system update can replace the HOME Menu. If it does, open the SlothSlot app **before restarting**. It will say that the HOME Menu is no longer supported. Press **Y** twice to remove the patch.

If the HOME Menu crashes at boot, power off, put the SD card in a PC and move `/luma/titles/0004003000008F02/code.ips` off the SD card. Keep the file if it contains another patch.

To remove SlothSlot, open the app, press **Y** twice and restart. This keeps any compatible HOME Menu patch you installed alongside it. You can then delete the app in System Settings → Data Management.

## Limits

- USA HOME Menu 11.17.0-50U only. The original and New 3DS use the same USA HOME Menu v30720 code. The previous release was tested on a New 3DS XL and its app ran in Azahar's Old 3DS mode. The cartridge launch patch still needs a test on an original 3DS or 3DS XL. [Original 3DS update report](https://yls8.mtheall.com/ninupdates/sysupdatedl/autodl_sysupdates/2023-05-23_00-00-33-ctr/menu/USA/v30720/0000008a.info) · [New 3DS update report](https://yls8.mtheall.com/ninupdates/sysupdatedl/autodl_sysupdates/2023-05-23_00-00-41-ktr/menu/USA/v30720/0000008a.info)
- If the game needs an update and the console can't reach the update server, the 3DS shows its usual error (for example 005-4270 on a region-changed console). Install the update with FBI, or turn wireless off.
- Removing a cartridge while its game is running crashes the game, as it does without SlothSlot.

## Tools and credits

Built with [devkitARM](https://devkitpro.org/), [libctru](https://github.com/devkitPro/libctru), [citro2d](https://github.com/devkitPro/citro2d), [citro3d](https://github.com/devkitPro/citro3d) and [tex3ds](https://github.com/devkitPro/tex3ds), packaged with [makerom](https://github.com/3DSGuy/Project_CTR) and [bannertool](https://github.com/carstene1ns/3ds-bannertool), and tested in [Azahar](https://azahar-emu.org/) and on a New 3DS XL. I dump the HOME Menu with [GodMode9](https://github.com/d0k3/GodMode9) and use [Ghidra](https://ghidra-sre.org/) for reverse engineering. Development uses an AI-assisted pipeline with [Claude Code](https://claude.com/claude-code).

- [Luma3DS](https://github.com/LumaTeam/Luma3DS): applies the patch to the HOME Menu at boot.
- [pycgfx](https://github.com/skyfloogle/pycgfx) by skyfloogle: converts the spinning 3D banner to CGFX (MIT).

The art and sound are drawn by `settings/make_art.py`. SlothSlot is MIT licensed; see [LICENSE](LICENSE). To build it yourself, see [DEVELOPING.md](DEVELOPING.md).

Use **Watch → Custom → Releases** on GitHub to hear about new versions.

[SlothSlot on Gogo's Tools](https://gogo-fogo.github.io/gogos-ports/tools.html) · [tsvetanski.com](https://www.tsvetanski.com/)
