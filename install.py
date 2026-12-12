"""Install the SlothSlot HOME Menu patch over 3dsDL's Receive screen.

Usage: python install.py <3DS address> --usa-11.17

3dsDL cannot report the HOME Menu version, so you must confirm it yourself: the patch is only for
the USA HOME Menu v30720 (System Settings shows 11.17.0-50U). On any other version HOME would
crash at boot until /luma/titles/0004003000008F02/code.ips is deleted on a PC.

Like the app, it never replaces a file it does not recognise. It installs or updates the patch,
then removes the old AutoCart/SlothSlot input module pair only when both match known builds.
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


def known(name):
    """Hash list `name` from settings/installer.c, the app's copy, so both installers agree."""
    src = (root / 'settings/installer.c').read_text()
    block = re.search(name + r'\[\] = \{(.*?)\};', src, re.S).group(1)
    return set(re.findall(r'"([0-9a-f]{64})"', block))


def sha(data):
    return hashlib.sha256(data).hexdigest()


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

    if exists(PATCH):
        current = sha(read(PATCH))
        if current == sha(data):
            print('Patch already installed')
        elif current in known('knownPatches'):
            print('Updating an earlier SlothSlot patch')
        else:
            raise FileExistsError(f'{PATCH} belongs to something else; not replacing it')
    if not exists(PATCH) or sha(read(PATCH)) != sha(data):
        for folder in ['/luma/titles', '/luma/titles/0004003000008F02']:
            if names(folder) is None:
                call('folder', form={'path': folder})
        call('file?replace=1&path=' + quote(PATCH, safe=''), data)
        if read(PATCH) != data:
            raise IOError('Readback mismatch ' + PATCH)
        print('Verified', PATCH, len(data), sha(data))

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
