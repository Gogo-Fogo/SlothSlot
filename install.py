"""Install the SlothSlot HOME Menu patch over 3dsDL's Receive screen.

Usage: python install.py <3DS address> --usa-11.17

3dsDL cannot report the HOME Menu version, so you must confirm it yourself: the patch is only for
the USA HOME Menu v30720 (System Settings shows 11.17.0-50U). On any other version HOME would
crash at boot until /luma/titles/0004003000008F02/code.ips is deleted on a PC.

Like the app, it preserves compatible HOME Menu IPS records and refuses overlapping patches.
It removes older AutoCart/SlothSlot input files only when they match known builds.
"""
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.parse import quote, urlencode
from ipaddress import IPv4Address
import hashlib, json, re, sys

root = Path(__file__).resolve().parent
dist = root / 'dist'
PATCH = '/luma/titles/0004003000008F02/code.ips'
OLD_MODULE = '/luma/sysmodules/0004013000001D02.cxi'
OLD_IR_PATCH = '/luma/sysmodules/0004013000003302.ips'
IPS_MAX_FILE_SIZE = 256 * 1024  # same limit as settings/ipspatch.h


def known(name):
    """Hash list `name` from settings/installer.c, the app's copy, so both installers agree."""
    src = (root / 'settings/installer.c').read_text()
    block = re.search(name + r'\[\] = \{(.*?)\};', src, re.S).group(1)
    return set(re.findall(r'"([0-9a-f]{64})"', block))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def parse_ips(data):
    """Parse an IPS patch into [(offset, expanded_size, raw_record_bytes)]."""
    if not 8 <= len(data) <= IPS_MAX_FILE_SIZE or data[:5] != b'PATCH':
        raise ValueError('Not a valid IPS file')
    recs, pos = [], 5
    while True:
        if pos + 3 > len(data):
            raise ValueError('Truncated IPS file')
        if data[pos:pos + 3] == b'EOF':
            if pos + 3 != len(data):
                raise ValueError('Unsupported trailing bytes after IPS EOF')
            return recs
        if pos + 5 > len(data):
            raise ValueError('Truncated IPS record')
        start = pos
        off = int.from_bytes(data[pos:pos + 3], 'big')
        sz = int.from_bytes(data[pos + 3:pos + 5], 'big')
        pos += 5
        if sz == 0:
            if pos + 3 > len(data):
                raise ValueError('Truncated IPS RLE record')
            rle_sz = int.from_bytes(data[pos:pos + 2], 'big')
            if rle_sz == 0:
                raise ValueError('Empty IPS RLE record')
            pos += 3
            recs.append((off, rle_sz, data[start:pos]))
        else:
            if sz > len(data) - pos:
                raise ValueError('Truncated IPS record data')
            pos += sz
            recs.append((off, sz, data[start:pos]))


def ips_expand(raw):
    sz = int.from_bytes(raw[3:5], 'big')
    if sz == 0:
        return bytes([raw[7]]) * int.from_bytes(raw[5:7], 'big')
    return raw[5:]


def merge_ips(existing, ours):
    """Return ('same'|'merged'|'mergeable', bytes_to_write). Raises ValueError on conflict/invalid."""
    if existing == ours:
        return 'same', ours
    el, pl = parse_ips(existing), parse_ips(ours)
    matched_ours, matched_any = set(), False
    for e_off, e_sz, e_raw in el:
        hit = False
        for idx, (p_off, p_sz, p_raw) in enumerate(pl):
            if e_off == p_off and e_sz == p_sz and ips_expand(e_raw) == ips_expand(p_raw):
                matched_ours.add(idx)
                matched_any = hit = True
                break
        if not hit:
            for p_off, p_sz, _ in pl:
                if e_off < p_off + p_sz and p_off < e_off + e_sz:
                    raise ValueError(f'Conflict at offset {e_off:#x} (VA {e_off + 0x100000:#x})')
    if len(matched_ours) == len(pl):
        return ('same' if len(el) == len(pl) else 'merged'), existing
    if matched_any:
        raise ValueError('Partial match with an existing SlothSlot patch')
    if len(existing) + len(ours) - 8 > IPS_MAX_FILE_SIZE:
        raise ValueError('Combined IPS exceeds the installer size limit')
    merged = b'PATCH' + b''.join(r for _, _, r in el) + b''.join(r for _, _, r in pl) + b'EOF'
    return 'mergeable', merged


def install(ip):
    if not ip.is_private:
        raise ValueError('Use a local 3dsDL address')

    def call(path, data=None, method=None, form=None):
        headers = {'X-Requested-With': '3dsDL'}
        if form is not None:
            data, method = urlencode(form).encode(), 'POST'
            headers['Content-Type'] = 'application/x-www-form-urlencoded'
        elif data is not None:
            method = method or 'PUT'
            headers['Content-Type'] = 'application/octet-stream'
        with urlopen(Request(f'http://{ip}/api/{path}', data=data, method=method or 'GET', headers=headers),
                     timeout=20) as response:
            return response.read()

    def names(folder):
        try:
            return {e['name'].lower() for e in json.loads(call('list?path=' + quote(folder, safe='')))['entries']}
        except Exception:
            return None  # folder missing

    def exists(path):
        folder, name = path.rsplit('/', 1)
        return name.lower() in (names(folder) or set())

    def read(path):
        return call('file?path=' + quote(path, safe=''))

    status = json.loads(call('status'))
    if status.get('access') != 'allowed' or not status.get('files'):
        raise RuntimeError('3dsDL not ready: choose Allow on the 3DS, then run again')
    if not re.search(r'^\s*enable_game_patching\s*=\s*1', read('/luma/config.ini').decode(), re.M):
        raise RuntimeError('Turn on "Enable game patching" in the Luma3DS config menu first')

    data = (dist / 'code.ips').read_bytes()
    if f'{sha(data)}  code.ips' not in (dist / 'SHA256SUMS').read_text().splitlines():
        raise ValueError('dist/code.ips does not match dist/SHA256SUMS; rebuild')

    to_write = data
    if exists(PATCH):
        existing = read(PATCH)
        current = sha(existing)
        if current == sha(data):
            print('Patch already installed')
        elif current in known('knownPatches'):
            print('Updating an earlier SlothSlot patch')
        else:
            rel, to_write = merge_ips(existing, data)
            if rel in ('same', 'merged'):
                print('Patch already installed' + (' (alongside another HOME Menu patch)' if rel == 'merged' else ''))
            else:
                print('Merging SlothSlot alongside the existing HOME Menu patch')
    if not exists(PATCH) or sha(read(PATCH)) != sha(to_write):
        for folder in ['/luma/titles', '/luma/titles/0004003000008F02']:
            if names(folder) is None:
                call('folder', form={'path': folder})
        call('file?replace=1&path=' + quote(PATCH, safe=''), to_write)
        if read(PATCH) != to_write:
            raise IOError('Readback mismatch ' + PATCH)
        print('Verified', PATCH, len(to_write), sha(to_write))

    # Old input module pair: IR patch first (alone it would turn off ZL/ZR), then the module.
    if exists(OLD_MODULE) and sha(read(OLD_MODULE)) in known('knownModules'):
        if exists(OLD_IR_PATCH) and sha(read(OLD_IR_PATCH)) in known('knownIrPatches'):
            call('delete', form={'path': OLD_IR_PATCH})
            print('Removed', OLD_IR_PATCH)
        call('delete', form={'path': OLD_MODULE})
        print('Removed', OLD_MODULE)
    print('Done. Exit 3dsDL to HOME, then restart the console.')


if __name__ == '__main__':
    if len(sys.argv) != 3 or sys.argv[2] != '--usa-11.17':
        sys.exit(__doc__)
    install(IPv4Address(sys.argv[1]))
