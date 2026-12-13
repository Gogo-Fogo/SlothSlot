<p align="center"><a href="https://gogo-fogo.github.io/gogos-ports/tools.html"><img src="docs/demo.gif" width="480" alt="On a New 3DS XL: a game card goes in at the HOME Menu and the game starts by itself"></a><br><sub>On my New 3DS XL. <a href="https://github.com/Gogo-Fogo/SlothSlot/releases/download/v1.0.0/SlothSlot-demo.mp4">Full video (40 s)</a></sub></p>

<h1 align="center">SlothSlot</h1>

<p align="center">Insert a 3DS game card at the HOME Menu and SlothSlot starts it for you.</p>

<p align="center">
  <a href="https://github.com/Gogo-Fogo/SlothSlot/releases/latest"><img src="https://img.shields.io/github/v/release/Gogo-Fogo/SlothSlot?label=release&color=7fd19b" alt="Latest release"></a>
  <a href="https://github.com/Gogo-Fogo/SlothSlot/releases"><img src="https://img.shields.io/github/downloads/Gogo-Fogo/SlothSlot/total?color=7fd19b" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/3DS-USA%2011.17.0--50U-2b5c45" alt="USA 11.17.0-50U">
  <img src="https://img.shields.io/badge/Luma3DS-game%20patching-2b5c45" alt="Needs Luma3DS game patching">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/Gogo-Fogo/SlothSlot?color=2b5c45" alt="MIT license"></a>
</p>

<table align="center">
  <tr>
    <td align="center"><img src="docs/app.png" width="300" alt="The SlothSlot app on both screens"><br><sub>The app in Azahar. On the console the text uses the system font.</sub></td>
    <td align="center" width="260">
      <img src="docs/qr-cia.png" width="200" alt="QR code for the latest SlothSlot.cia"><br>
      <b>Scan in FBI</b><br>
      <sub>Remote Install → Scan QR Code</sub><br><br>
      <a href="https://github.com/Gogo-Fogo/SlothSlot/releases/latest"><b>Download the latest release</b></a><br>
      <sub>Then open SlothSlot from the HOME Menu and press A.</sub>
    </td>
  </tr>
</table>

| | |
|---|---|
| Type | HOME Menu patch (`code.ips`, 616 bytes) and an on/off app |
| Install | `.cia` (recommended) or SD-card ZIP with a `.3dsx` app |
| Size | CIA 585 KB; installed on the SD card about 600 KB |
| Console | Tested on a New 3DS XL. The app also runs in Azahar's Old 3DS mode; the HOME patch is untested on an Old 3DS |
| System | USA 11.17.0-50U only, Luma3DS with game patching on |
| While you play | Doesn't run in the background: it only works inside the HOME Menu |
| App | 60 FPS (vsync), stereoscopic 3D, touch and buttons, both screens |
| HOME Menu | Spinning 3D banner and jingle |
| Online | None |
| AI use | Claude Code is part of the pipeline; see [How it's made](#how-its-made) |

SlothSlot is a small Luma3DS patch for the HOME Menu. When you insert a card, the HOME Menu already moves its cursor to the card. SlothSlot then presses "open" on it, the same way the A button does. It doesn't touch the input service, the screen or any other system module.

> [!IMPORTANT]
> The patch only works on the **USA HOME Menu v30720 (system 11.17.0-50U)**. Luma applies it without checking the version, so on any other version the HOME Menu would crash at boot. The app checks the version before installing and refuses otherwise. Tested on one New 3DS XL.

## Why a HOME Menu patch

The first version was a replacement input module built on Rehid. It watched the screen for the card's icon and tapped it for you. Rebuilding it inside the HOME Menu fixed its practical problems:

| | First version (input module) | Now (HOME Menu patch) |
|---|---|---|
| Time to start | Up to about ten seconds | 0.6 seconds after HOME sees the card |
| Size | 72 KB module plus an IR patch | 616 bytes |
| During your games | Ran inside the input driver every game uses | Nothing extra runs |
| Holding buttons or the Circle Pad | Cancelled the launch | Ignored; the cursor goes back to the card |
| How it finds the card | Matched the screen: 184 of 225 test frames | HOME's own record of the card |
| Other input mods (Rehid and others) | Couldn't be installed together | No clash |
| Luma options | External modules and game patching | Game patching only |
| If something goes wrong | Buttons could stop working everywhere | Only HOME is affected; hold SELECT at boot to turn patching off |
| Sharing | Blocked: Rehid has no license | All SlothSlot's own code |

The trade-off: the patch hooks exact places in one HOME Menu version, so each region and HOME update needs its own support (see [After a system update](#after-a-system-update)).

## Install

You need Luma3DS with **Enable game patching** turned on. Hold **SELECT** while powering on, turn it on, then press **START** to save and boot.

**With the CIA (recommended)**

1. Install `SlothSlot.cia` with FBI.
2. Open **SlothSlot** from the HOME Menu. It checks the Luma option and your HOME Menu version.
3. Press **A** to install. The app writes the patch to a temporary file, checks it, and only then puts it in place.
4. Press **X** to restart now, or restart later. The patch loads at boot.

**With a QR code**

In FBI, choose **Remote Install → Scan QR Code** and scan the QR code at the top of this page. It always downloads the latest release. Then continue from step 2.

In [Universal-Updater](https://github.com/Universal-Team/Universal-Updater), you can add the SlothSlot store with [this QR code](docs/qr-unistore.png) or the URL `https://raw.githubusercontent.com/Gogo-Fogo/SlothSlot/main/SlothSlot.unistore`. Universal-Updater shows when a new version is out.

**With the SD card**

Only if System Settings shows **11.17.0-50U**. Extract `SlothSlot-<version>-SD.zip` to the root of the SD card. It contains:

- `luma/titles/0004003000008F02/code.ips` (the HOME Menu patch)
- `3ds/SlothSlot/SlothSlot.3dsx` (the on/off app, for the Homebrew Launcher)
- `3ds/SlothSlot/LICENSE.txt`

If `luma/titles/0004003000008F02/code.ips` already exists, another HOME Menu patch is installed. Stop: only one can be used.

## Use

Go to the HOME Menu with the slot empty, then insert a 3DS game card. The game starts after about half a second.

- **Holding buttons or the Circle Pad doesn't stop it.** If they moved the cursor, SlothSlot puts it back on the card first.
- **Opening something else first wins.** If you open another app right after inserting, the card isn't launched.
- **A card that's already in at boot isn't launched.** Remove it and insert it again.
- It waits for screen transitions to finish. It does nothing if a folder is open, if 2.5 seconds pass without a chance to launch, or while a game or app is running.

## Settings

<p align="center"><img src="docs/banner.gif" width="448" alt="SlothSlot's 3D HOME Menu banner: the sloth spins in front of a dark leafy panel"><br><sub>The app's 3D banner on the HOME Menu.</sub></p>

Open **SlothSlot** from the HOME Menu (CIA) or the Homebrew Launcher (3DSX). Press the buttons or tap them on the touch screen. The top screen works with the 3D slider: the background sits behind the screen and the sloth pops out. The sloth is awake while auto-launch is on and dozes off when it's off.

| Button | Action |
|---|---|
| **A** | Turn auto-launch on or off. Takes effect at the next insertion, no restart needed. |
| **Y** | Uninstall (CIA only). Press **Y** a second time to confirm. |
| **X** | Restart now (CIA only, after installing, updating or uninstalling). |
| **B** | Exit. |

The switch is the file `/3ds/SlothSlot/disabled`: present means off.

The CIA updates an earlier SlothSlot patch in place. It also removes the old AutoCart/SlothSlot input module (`/luma/sysmodules/0004013000001D02.cxi` and `0004013000003302.ips`), but only when it recognises the files. It never replaces or removes files it doesn't recognise.

## After a system update

A system update can replace the HOME Menu. If it does, open the SlothSlot app **before restarting**: it shows that the HOME Menu is no longer supported. Press **Y** twice to remove the patch.

If the HOME Menu already crashes at boot, power off, put the SD card in a PC and delete `/luma/titles/0004003000008F02/code.ips`.

## Remove

Open the CIA app, press **Y** twice, and restart. Then delete the app in System Settings → Data Management if you like.

By hand: power off, take out the SD card and delete `/luma/titles/0004003000008F02/code.ips` and `/3ds/SlothSlot/`.

## Limits

- USA HOME Menu v30720 only. Other regions and versions need their own addresses (see [DEVELOPING.md](DEVELOPING.md)).
- If the game needs an update and the console can't reach the update server, the 3DS shows its usual error (for example 005-4270 on a region-changed console). Install the update with FBI or hShop, or turn wireless off.
- Removing a card while its game is running crashes the game, as it does without SlothSlot.

## Credits

- [Luma3DS](https://github.com/LumaTeam/Luma3DS) applies the patch to the HOME Menu at boot.
- The app uses [libctru](https://github.com/devkitPro/libctru), [citro2d](https://github.com/devkitPro/citro2d) and [citro3d](https://github.com/devkitPro/citro3d) (zlib license), built with devkitARM, makerom, bannertool and tex3ds.
- The 3D banner (the sloth spinning in front of a dark panel) is converted to CGFX with
  [pycgfx](https://github.com/skyfloogle/pycgfx) by Floogle (MIT). All art and sound are drawn by `settings/make_art.py`.

## How it's made

I use Claude Code to help find the hook points in the HOME Menu, write the patch and the app, and generate the art and sound. I use GodMode9 to dump the HOME Menu from my console and Ghidra to inspect it.

The app uses libctru, citro2d and citro3d. I build with devkitARM in Docker, make the banner with pycgfx, package with makerom and bannertool, and test builds in Azahar and on my New 3DS XL.

## License

MIT; see [LICENSE](LICENSE).

Building and testing: [DEVELOPING.md](DEVELOPING.md).
