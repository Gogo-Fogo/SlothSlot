"""Build SlothSlot: host tests, the HOME Menu patch, the settings app and the CIA.

Outputs go to dist/. The work tree is rebuilt from scratch in ../.local/SlothSlot; keep QA
runs elsewhere (for example ../.local/SlothSlot-qa) because that folder is deleted each build.

The patch build needs the decompressed code.bin of the USA HOME Menu v30720, dumped from your
own console. It is only read to check every hooked instruction and is never copied into the
outputs. Pass its path in SLOTHSLOT_HOME_CODE, or put it at the default path below.
"""
from pathlib import Path
import subprocess as sp, shutil, hashlib, sys, zipfile, re, os
root = Path(__file__).resolve().parent
local = root.parent / '.local'
out = root / 'dist'
image = 'patapon-ctr-packaging:1'
test_image = 'devkitpro/devkitarm:20260610'
version = re.search(r'SLOTHSLOT_VERSION_STRING "([^"]+)"', (root / 'src/version.h').read_text()).group(1)
home_code = Path(os.environ.get('SLOTHSLOT_HOME_CODE', local / 'SlothSlot-research/home-usa/exefs/code.bin'))
if not home_code.is_file():
    sys.exit(f'HOME Menu code.bin not found at {home_code}. Set SLOTHSLOT_HOME_CODE.')


def docker(*args, **kw):
    return sp.run(['docker', 'run', '--rm', '--network', 'none', *args], check=True, **kw)


# 1. Host tests: SHA-256 and Luma config parsing.
docker('-v', f'{root}:/src:ro', test_image, 'bash', '-c',
       'g++ -std=c++17 -O2 -Wall -Wextra -Werror /src/test.cpp -o /tmp/test && /tmp/test')

# 2. Fresh work tree with the shared headers.
out.mkdir(exist_ok=True)
local.mkdir(exist_ok=True)
work = local / 'SlothSlot'
if work.exists():
    shutil.rmtree(work)
(work / 'source').mkdir(parents=True)
(work / 'romfs').mkdir()
for p in (root / 'src').glob('*.h'):
    shutil.copy(p, work / 'source')

# 3. HOME Menu patch. build_home_patch.py refuses any code.bin that is not USA HOME v30720.
patch = work / 'romfs/code.ips'
sp.run([sys.executable, root / 'homepatch/build_home_patch.py', home_code, patch], check=True)

# 4. Art, and the 3D banner: the sloth sprite spinning in front of a dark panel, converted to CGFX
# with pycgfx (MIT, pinned; cloned into ../.local on the first build).
sp.run([sys.executable, root / 'settings/make_art.py', work], check=True)
pycgfx_pin = '1f78850086f3a77c41e07162e842f97a5bf3c18a'
pycgfx = local / 'pycgfx'
if not (pycgfx / 'main.py').is_file():
    sp.run(['git', 'clone', '-q', 'https://github.com/skyfloogle/pycgfx.git', str(pycgfx)], check=True)
sp.run(['git', '-C', str(pycgfx), 'checkout', '-q', pycgfx_pin], check=True)
env = dict(os.environ)
if sp.run([sys.executable, '-c', 'import gltflib'], capture_output=True).returncode != 0:
    deps = local / 'pycgfx-deps'
    if not (deps / 'gltflib').is_dir():
        sp.run([sys.executable, '-m', 'pip', 'install', '-q', '--target', str(deps), 'gltflib'], check=True)
    env['PYTHONPATH'] = str(deps)
sp.run([sys.executable, root / 'settings/make_banner.py', pycgfx, work], check=True, env=env)
docs = root / 'docs'
docs.mkdir(exist_ok=True)
for name in ['icon.png', 'banner_front.png']:
    shutil.copy(work / name, docs / name)

# 5. Settings app, installer and CIA.
major, minor, micro = (int(x) for x in version.split('.'))
cia_ver = major << 10 | minor << 4 | micro  # makerom -ver: the title version FBI and updaters compare
docker('-v', f'{work}:/work/SlothSlot', '-v', f'{root / "settings"}:/settings:ro',
       '-e', f'CIA_VER={cia_ver}', '-w', '/work/SlothSlot', image, 'bash', '-c', r'''
set -e
export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
printf -- '--atlas -f rgba8 -z auto\nui_bg.png\nui_leaves.png\nui_sloth.png\n' > ui.t3s
tex3ds -i ui.t3s -o ui.t3x
bin2s -H ui_t3x.h ui.t3x > ui_t3x.s
arm-none-eabi-gcc -c -march=armv6k -mfloat-abi=hard ui_t3x.s -o ui_t3x.o
build_settings() {
    local output=$1
    shift
    arm-none-eabi-gcc -g -O2 -Wall -Wextra -Werror -march=armv6k -mtune=mpcore -mfloat-abi=hard \
        -mtp=soft -mword-relocations -D__3DS__ -Isource -I. -I"$DEVKITPRO/libctru/include" \
        -specs=3dsx.specs /settings/main.c ui_t3x.o "$@" -L"$DEVKITPRO/libctru/lib" -lcitro2d -lcitro3d -lctru -lm -o "$output"
}
build_settings SlothSlotApp.elf
smdhtool --create "SlothSlot" "Autoboot cartridges" "SlothSlot" icon.png SlothSlot.smdh
3dsxtool SlothSlotApp.elf SlothSlot.3dsx --smdh=SlothSlot.smdh
build_settings SlothSlotInstaller.elf -DSLOTHSLOT_INSTALLER /settings/installer.c
bannertool makebanner -ci banner.cgfx -a banner.wav -o SlothSlot.bnr
makerom -f cia -target t -rsf /settings/SlothSlot.rsf -o SlothSlot.cia -elf SlothSlotInstaller.elf \
    -icon SlothSlot.smdh -banner SlothSlot.bnr -ver "$CIA_VER"
''')

# 6. dist/: release files, matching unstripped ELFs, a reproducible SD ZIP and build info.
for old in out.iterdir():
    if old.is_file():
        old.unlink()
ips = out / 'code.ips'
app = out / 'SlothSlot.3dsx'
cia = out / 'SlothSlot.cia'
shutil.copy(patch, ips)
shutil.copy(patch.with_suffix('.lst'), out / 'code.lst')
shutil.copy(work / app.name, app)
shutil.copy(work / cia.name, cia)
elfs = [out / 'SlothSlotApp.elf', out / 'SlothSlotInstaller.elf']
for elf in elfs:
    shutil.copy(work / elf.name, elf)
bundle = out / f'SlothSlot-{version}-SD.zip'
with zipfile.ZipFile(bundle, 'w', zipfile.ZIP_DEFLATED) as zip_out:
    for source, name in [(ips, 'luma/titles/0004003000008F02/code.ips'), (app, f'3ds/SlothSlot/{app.name}'),
                         (root / 'LICENSE', '3ds/SlothSlot/LICENSE.txt')]:
        info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
        info.external_attr = 0o644 << 16
        info.compress_type = zipfile.ZIP_DEFLATED
        zip_out.writestr(info, source.read_bytes())
image_id = sp.check_output(['docker', 'image', 'inspect', '-f', '{{.Id}}', image], text=True).strip()
git = sp.run(['git', '-C', root, 'describe', '--always', '--dirty'], capture_output=True, text=True).stdout.strip()
(out / 'BUILDINFO.txt').write_text(
    f'SlothSlot {version}\nsource {git or "unknown"}\n'
    f'home code.bin sha256 {hashlib.sha256(home_code.read_bytes()).hexdigest()} (USA v30720)\n'
    f'image {image} {image_id}\ntests {test_image}\n')
files = [ips, app, cia, bundle, *elfs, out / 'BUILDINFO.txt']
(out / 'SHA256SUMS').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.name + '\n' for p in files))
print((out / 'SHA256SUMS').read_text())
