# SPDX-License-Identifier: Apache-2.0
"""Make a deterministic source archive. Never traverse a working tree to export files."""
import hashlib
import io
import json
import os
import posixpath
from pathlib import Path, PurePosixPath
import re
import stat
import zipfile
import xml.etree.ElementTree as ET

import fixture

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = 'SOURCE_FILES.txt'
TONE = 'vectors/ten-seconds.opus'
VERSION = '0.8.0'
# Only these reviewed demo captures may enter a release.
SCREENSHOTS = {
    'docs/bench/voice-assembly.jpg': '25e9833e209062dbfb7ca8960145ead1e4b3366958bff6926163c01dd7b9400b',
    'docs/bench/voice-top.jpg': '50d583ea0346fbc22c28bac8fc4d5daa2acfc305021909f78cfbac101056c5fe',
    'docs/bench/voice-slot.jpg': '24e58ff72cf76c2ec0805d3e94e442b62afa91b5ae667ab2b6457058b17bd7ca',

    'docs/bench/uno-board.jpg': 'd019921e6a537915bcc4efb8b54cca0a72e1836e877b3bbc6ac995662dbae248',
    'docs/bench/max4466.jpg': '9b52b9f85e72ee209e7b9321239d6879d2c3b23ba8468c6a615343d67d0a0e44',
    'docs/bench/jumper-mm.jpg': '6cf3924db25d3244283cc664b9e98fc86ccd7b02d97125810ed6de32235e97e5',
    'docs/bench/pi-board.jpg': 'f53978c9e1b9afb2f91c84d6265d130076bd3f10e73ccb9c936006c90aad377b',
    'docs/bench/pi-power.jpg': 'b7d4ce5420972cd19eee123a643a48dc715985f09711de39aabbe595ff7afb80',
    'docs/bench/pi-card.jpg': '4f2554c7b3bd0e394e2bef4b5ac2795093d13dc7c0629a1f87e6d11948cb96fa',
    "docs/bench/pi-assembly.jpg": "4257f41a267c59e43f3f2a82b8a20a7f3c25f253a48dffcc27bbf7da84902ce1",
    "docs/bench/pi-detail.jpg": "26a90d6c8451659d6e899f23228ca68d2ee3993efa4a6606ffe1aa2c6303d98f",
    "docs/bench/pi-top.jpg": "5cc40afbc8ccac3590e48168f330fa256c92c16a78778bf9c9786c1a027097e4",
    "docs/bench/uno-assembly.jpg": "9c086fecc5edbff4ed4c89b9ba015ea4df59cc31f4e5cf3e84827addb0757a67",
    "docs/bench/uno-detail.jpg": "d4d9da934acbdf284657e3380cf1f726e56ca775224a68a1ced269ceed2e7c73",
    "docs/bench/uno-top.jpg": "080cef4572448d9ea24d3355d9de87c8d4858b193d04e4fa7c4f0355400307c9",
    # Phone recording walkthrough and original assembly renderings.
    "docs/bench/assembly.jpg": "f3144a9052e4dcf4924f7c695911e3325ad0a73efbee1d307b66177c0f446051",
    "docs/bench/board.jpg": "dc13fdc4962b40f6da9668a3bd7a44c008a438e26ef7bdba7e61de286ce86e42",
    "docs/bench/bread.jpg": "485f019042d6c46ff4c378fd91fcd5bb99f4f4e15ab15248485394dccbe1c0d5",
    "docs/bench/detail.jpg": "658d449ea7fa77963c496972305579836a30f24d967ee832b9bfa8e4a95dda2b",
    "docs/bench/jumper.jpg": "9b5c4327131fc2428c7492027b660855f210b17f8291c57988d85d50d57f531a",
    "docs/bench/mic.jpg": "4e33b9ca5a892aebdc18dcff3ca511f2d2b5e7d3c2517de959e58b0f3eabf203",
    "docs/bench/ohm.jpg": "d54dfd215e79836470aca0472898acc8c264e0a813e0b14e2caa0b6e12ddecea",
    "docs/bench/press.jpg": "150f89a1c14eec0740ebf6aae1c210705edf64d7ac6a603fd4eaf6dec8293bfc",
    "docs/bench/top.jpg": "c92501a6759da1e9563cfb13cb51482766c9844af4a279f1cbaee210c4641ec7",
    "docs/bench/usb.jpg": "2d1ffc8da7e4ae30963de05f55fffef3b33a05e72c3ad7c30fd3f2da5bb714e0",
    "docs/screens/phone-mic-en.png": "6afe75b817fdd6f7bb2577959a559ba9574e1b908a78eb9669cb6db4ecad1b3b",
    "docs/screens/phone-mic-ko.png": "2fc085fc2d6f4f38704dc8f518c89fb5e180e48423ad5f227f4e9ad016b10752",
    "docs/screens/phone-ready-en.png": "031b55ad3f518cfea2045a4be1b8351e8e203669115a70b47bd790b4227f7c5f",
    "docs/screens/phone-ready-ko.png": "6648c0cedcd2a7205908d37f8544e40583eba3d238bc338f7ea8289ef896dae8",
    "docs/screens/phone-start-en.png": "c6203d9cf93a8cf43409ad1b2fba5672fc63014c368c1890d615859498b03f68",
    "docs/screens/phone-start-ko.png": "189e644a58855811c16f616110ee4c8eb271b86a8624c2729d0153813d6f335b",
    # Public installer with simulated console, and app tour fixtures.
    "docs/screens/choose-en.png": "f2408941ef58708b67a50c5bad7519c0bb22adfa6d06e7f6203d2f0ed8dd4b14",
    "docs/screens/choose-ko.png": "f64ad742ede14574200c0bf87c5b82c943751160936ea988b81b3f5a473f63fa",
    "docs/screens/console-en.png": "34175d755bc69fdc356eba132ab4760440ffeedfd1a0b5258869751db05dba4d",
    "docs/screens/console-ko.png": "87ee34ecd37a84fa9746eb61a27e08ab4bc806b5a154b2e9070ae0992f1313cc",
    "docs/screens/install-en.png": "d6a14d55001218e608b5bdf265ecc20b79c5949ee70a48232f4a452937547ff8",
    "docs/screens/install-ko.png": "f61433c261e5be6c7aaf9fbd1fb913a77f5a2d9fa1eb62b61639681e0ea50c6f",
    "docs/screens/speech-en.png": "01452d430d0f55f66c3388b71d5f04578975da7ae78b055817ed0fc30e50e032",
    "docs/screens/speech-ko.png": "7573e16f81859e34562c547a53df0cd0560d116b4b1a0c40f138a4872a3afab6",
    "docs/screens/switch-en.png": "860e7eb029f0f32132f921376306f06bb2ebd02269f92af9725cee1e22e518ea",
    "docs/screens/switch-ko.png": "c36edcdf1940bf54b4e73ec3954b28adedd42be7061978858bd13536145113be",
    "docs/screens/tour-en.png": "c6203d9cf93a8cf43409ad1b2fba5672fc63014c368c1890d615859498b03f68",
    "docs/screens/tour-ko.png": "189e644a58855811c16f616110ee4c8eb271b86a8624c2729d0153813d6f335b",
    'docs/screens/ai-key-en.png': '0143ea54a591749966e6c5526480119cfac8c6b35c52d6d83052ec9957238a64',
    'docs/screens/ai-key-ko.png': '9b23ed24963612ae10a7a120e30a33fad0e3055f5a199b13e2fb66785a89bbbf',
    'docs/screens/ai-overview-en.png': 'e3b5c30252afcb70142ae16a7cc3d9305c9968cb24517f663a8ab17ee1236ca9',
    'docs/screens/ai-overview-ko.png': '63754c37c9c390cf1938c5017d2755a105f0cbf0fe841e815feae2ddb040156a',
    'docs/screens/ai-setup-en.png': 'bf0b3e9c869e18c141e36397cc332067bd9169cd8cd68e8259602ba79751cb4f',
    'docs/screens/ai-setup-ko.png': '2b6fc8a1e9e2ac72d8eed282748e0601d233d16cd98159d8c672b73339d7939c',
    'docs/screens/coach-en.png': 'e74ba4545e01ceecded6384a9f5cf0d40b5640b5c719e741ee2e9db38e567737',
    'docs/screens/coach-ko.png': '02ea1810ce0d4334e035c5bef96345db6940660ba4e2196573a1874ea130f19c',
    'docs/screens/interpret-en.png': '6f208d2c5e4d22c8f3b1a9295d1076e676b38e0be333e497fdd2221a189216c5',
    'docs/screens/interpret-ko.png': '5bf3519fa67183bb6c0e0063bca8a2f20122795f61c6bddca8af0481689a2e0a',
    'docs/screens/minutes-en.png': '59f48e8cc99e8104678d63b7812ddf6f51491d94107759df414a3e2f4d052ab4',
    'docs/screens/minutes-ko.png': 'b8bb47c6ed9024855ed5be74731a6540c5e75d1fbff160ecb6eb9f82eab04ceb',
    'docs/screens/partner-en.png': 'e51692959832a493ee3924092117e2d36a5366792bc3c580c7cd7ebab8d0e8d6',
    'docs/screens/partner-ko.png': '55a6e63549b7e20292fd94004e247f5a92dbb826b2c83260085ca4fff629ea96',
    'docs/screens/summary-en.png': '25479a3dbbc6853caa65f7ee71ca85c649e0d2a3055db1abe7496d61047e4110',
    'docs/screens/summary-ko.png': 'bacfbf7a1db07c96e4357b71cbd8b450847f401c2501baef76ce4a13548b8664',
    'docs/screens/transcript-en.png': '1f3ff94c06c25cc2e39ae4410676ec19af01b0d90974da145a1fad73a29e8769',
    'docs/screens/transcript-ko.png': '201190a6597288df5d2db4da3b11fcc7b11ce6f65456d6516f113c18117e0930',
}
BOARD_GUIDES = {f'docs/{board}{suffix}.md' for board in ('BOARDS', 'ARDUINO', 'RASPBERRY_PI', 'LIVE')
                for suffix in ('', '.en')}
MANDATORY = BOARD_GUIDES | set(SCREENSHOTS) | {MANIFEST, 'LICENSE', 'README.md', 'kit.py', 'SECURITY.md', 'AGENTS.md', 'CLAUDE.md',
             'THIRD_PARTY.md', 'protocol/profile.json', 'protocol/lx.cddl', '.gitignore', TONE,
             'scripts/distribution.py', 'scripts/trial.py', 'tests/trial_test.py',
             'dart/pubspec.yaml', 'docs/PORTING.md', 'docs/TESTING.md', 'docs/AI.md', 'docs/AI.en.md'}
NAMES = {'esp/lx_fat_cache.cmake', 'examples/UnoMic/UnoMic.ino', '.gitignore', 'LICENSE', MANIFEST, 'dart/pubspec.lock', 'dart/pubspec.yaml',
         'reference/python/requirements.txt', 'reference/python/windows.txt',
         'web/installer.html', 'web/install.js', 'web/package-lock.txt', 'web/bundle.mjs',
         'web/test.mjs', 'Start-PC.cmd', 'examples/esp32s3/main/Kconfig.projbuild'}
SUFFIXES = {'.c', '.h', '.cpp', '.dart', '.py', '.md', '.svg', '.json', '.csv', '.cddl'}
EXTRA = {'CMakeLists.txt', 'sdkconfig.button', 'sdkconfig.live', 'sdkconfig.defaults',
         'sdkconfig.pdm', 'sdkconfig.inmp441', 'sdkconfig.usb', 'sdkconfig.arduino'}
LIMIT = 1024 * 1024


def require(valid, error):
    if not valid:
        raise ValueError(error)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check_name(name):
    if name in NAMES or name == TONE or name in SCREENSHOTS:
        return
    path = PurePosixPath(name)
    require(not name.lower().startswith('out/') and
            (path.suffix != '.json' or name in ('protocol/cases.json', 'protocol/profile.json')),
            'Keep field observations outside the SDK archive')
    require(re.fullmatch(r'[a-zA-Z0-9_][a-zA-Z0-9_./-]{0,165}', name) and
            str(path) == name and not path.is_absolute() and
            all(not p.startswith('.') and not p.endswith('.') and
                not re.fullmatch(r'(?i:con|prn|aux|nul|com[0-9]|lpt[0-9])(?:\..*)?', p)
                for p in path.parts), 'Invalid relative source name')
    require(path.suffix in SUFFIXES or path.name in EXTRA, 'Unexpected source type')


def check_svg(text):
    require('<!' not in text and '<?' not in text, 'Unsupported SVG declaration')
    try:
        root = ET.fromstring(text)
    except ET.ParseError as error:
        raise ValueError('Invalid SVG drawing') from error
    ns = '{http://www.w3.org/2000/svg}'
    tags = {ns + k for k in 'svg title desc rect g text path circle defs linearGradient stop pattern'.split()}
    attrs = set(('aria-label aria-labelledby id role class viewBox width height x x1 x2 y y1 y2 rx ry cx cy r d '
                 'fill opacity stroke stroke-width stroke-linejoin stroke-linecap stroke-dasharray text-anchor '
                 'font-family font-weight font-size patternUnits offset stop-color transform').split())
    require(root.tag == ns + 'svg', 'Expected an SVG drawing')
    for node in root.iter():
        require(node.tag in tags and set(node.attrib) <= attrs, 'Unexpected SVG element or attribute')
        for name, value in node.attrib.items():
            if name in {'stroke', 'fill', 'stop-color'}:
                require(re.fullmatch(r'#[0-9a-fA-F]{3,8}|none|white|url\(#[A-Za-z0-9_-]+\)', value), 'Unsafe paint')
            else:
                require(not re.search(r'(?i)url\s*\(|\\|://', value), 'External SVG reference')


def get_file(root, name):
    check_name(name)
    current = root
    for part in PurePosixPath(name).parts:
        current /= part
        require(not current.is_symlink(), 'Symbolic link in source tree')
    info = current.stat()
    require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and 0 < info.st_size <= LIMIT,
            'Expected one regular, nonempty source file')
    with current.open('rb') as f:
        actual = os.fstat(f.fileno())
        require(os.path.samestat(info, actual), 'File changed during inspection')
        data = f.read(LIMIT + 1)
        require(len(data) == info.st_size, 'Source size changed during inspection')
    if name in SCREENSHOTS:
        require(digest(data) == SCREENSHOTS[name], 'Unexpected app capture')
        return data
    if name == TONE:
        require(digest(data) == fixture.SHA, 'Unexpected audio')
        require(fixture.inspect(data)['valid_samples'] == 160000, 'Example duration changed')
        return data
    text = data.decode('utf-8')
    require(not re.search(r'[\x00-\x08\x0b\x0c\x0e-\x1f\x7f\u202a-\u202e\u2066-\u2069]', text),
            'Binary or hidden text in ' + name)
    for rule in (r'-----BEGIN (?:[A-Z]+ )*PRIVATE KEY-----', r'-----BEGIN CERTIFICATE-----\s+[A-Za-z0-9+/]{32}',
                 r'(?i)(?:github_pat_|gh[pousr]_)[a-z0-9_]{20,}', r'AKIA[0-9A-Z]{16}',
                 r'(?i)https?://[^/\s@]+:[^/\s@]+@', r'(?i)\b(?:[a-f0-9]{2}:){5}[a-f0-9]{2}\b',
                 r'/(?:Users|home)/[\w.-]+/', r'(?i)\b[A-Z]:\\Users\\'):
        require(not re.search(rule, text), 'Remove credentials or local identifiers in ' + name)
    if name.endswith('.svg'):
        check_svg(text)
    return data


# The external thumbnails belong to the sellers. The offline reader
# uses our own local renderings and never downloads shop content.
BILLING_SCREENS = (
    "https://phandonggiang.com/bai-viet/api/277651dd9898131a.webp",
    "https://phandonggiang.com/bai-viet/api/6ae2ee008a43756d.webp",
    "https://ke1gtech.com/wp-content/uploads/2025/08/P20.webp",
    "https://ke1gtech.com/wp-content/uploads/2025/08/P21.webp",
    "https://cdn.analyticsvidhya.com/wp-content/uploads/2024/10/Credit-Balance.webp",
)

SHOP_PHOTOS = {
    "https://ae-pic-a1.aliexpress-media.com/kf/S52d97b1fbda14e939cff9ab8b7fb0cccE.jpg_120x120q75.jpg": "docs/bench/uno-board.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/Sfaeeca4e16ad4c6e83191d08c82bb282o.jpg_120x120q75.jpg": "docs/bench/max4466.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/Se190f641b76b41f8ab79a7533d68da7cA.jpg_120x120q75.jpg": "docs/bench/jumper-mm.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S2128c7fb23904f80be0a8c13de31ec56g.jpg_120x120q75.jpg": "docs/bench/pi-board.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S207ef29ffe7b431bb4974f039d753898j.jpg_120x120q75.jpg": "docs/bench/pi-power.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S6cb79be046b14fb488b4bdecb4e830172.jpg_120x120q75.jpg": "docs/bench/pi-card.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/U6d4dac3648e64af89147b9e4d278a20bn.png_120x120q75.jpg": "docs/bench/board.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S4510c78fa4ab46acb6b421dfbf91f1696.jpg_120x120q75.jpg": "docs/bench/mic.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg": "docs/bench/press.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg": "docs/bench/bread.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S71bbf130435441dfb2fd199c78d92f7ey.jpg_120x120q75.jpg": "docs/bench/jumper.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/S9fbc9264d67e4845beea1cf91a369d8cH.jpg_120x120q75.jpg": "docs/bench/ohm.jpg",
    "https://ae-pic-a1.aliexpress-media.com/kf/H4b7651d3546d43b594247bdb7036537aF.jpg_120x120q75.jpg": "docs/bench/usb.jpg"
}


def check_links(files):
    """Check the simple inline links and explicit anchors used by the offline guides."""
    for name, data in files.items():
        if not name.endswith('.md'):
            continue
        # GitHub galleries use explicit column and image widths. Check their
        # HTML sources against the same approved captures as Markdown links.
        for tag in re.findall(r'<img\b[^>]*>', data.decode(), re.I):
            picture = re.fullmatch(r'<img src="([^"]+)" alt="[^"<>]+" width="100%">', tag)
            target = posixpath.join(posixpath.dirname(name), picture[1]) if picture else ''
            require(name in ('README.md', 'README.en.md', 'docs/AI.md', 'docs/AI.en.md') and
                    target in SCREENSHOTS and target in files, 'Unexpected gallery image in ' + name)
        for image, ref in re.findall(r'(!?)\[[^\]\n]*\]\(([^)\n]+)\)', data.decode()):
            error = 'Check link in ' + name + ': ' + ref
            if ref.startswith('https://'):
                if image:
                    shop = (name in ('docs/ESP32.md', 'docs/ESP32.en.md', 'docs/ARDUINO.md',
                                     'docs/ARDUINO.en.md', 'docs/RASPBERRY_PI.md',
                                     'docs/RASPBERRY_PI.en.md') and ref in SHOP_PHOTOS
                            and SHOP_PHOTOS[ref] in files)
                    billing = name in ('docs/AI.md', 'docs/AI.en.md') and ref in BILLING_SCREENS
                    require(shop or billing, error)
                else:
                    require('@' not in ref.split('/')[2], error)
                continue
            path, _, fragment = ref.partition('#')
            require(not path.startswith('/') and ':' not in path and '\\' not in path, error)
            dest = posixpath.normpath(posixpath.join(posixpath.dirname(name), path)) if path else name
            if path.endswith('/'):
                require(not image and not fragment and any(n.startswith(dest + '/') for n in files), error)
            else:
                require(dest in files and (not image or dest.endswith('.svg') or dest in SCREENSHOTS), error)
            if fragment:
                require(dest.endswith('.md') and f'id="{fragment}"' in files[dest].decode(), error)


def collect(root):
    root = Path(root)
    require(root.is_dir() and not root.is_symlink(), 'Expected a real source directory')
    raw = get_file(root, MANIFEST)
    names = raw.decode('ascii').splitlines()
    require(names == sorted(names) and len(names) == len({n.lower() for n in names}) and
            len(names) <= 500 and MANDATORY <= set(names), 'Incomplete, duplicated or unsorted source list')
    files = {name: raw if name == MANIFEST else get_file(root, name) for name in names}
    require(sum(map(len, files.values())) <= 9 * LIMIT, 'Source bundle too large')
    profile = json.loads(files['protocol/profile.json'])
    require(profile['wire'] == 2 and profile['stage'] == 'release' and profile['version'] == VERSION and
            profile['sample'] == dict(file=TONE, bytes=len(files[TONE]), sha256=digest(files[TONE]),
                                      samples16k=160000, duration_ms=10000), 'Unexpected release profile')
    require(('version: ' + VERSION) in files['dart/pubspec.yaml'].decode().splitlines(), 'SDK version mismatch')
    require(b'Apache License' in files['LICENSE'] and b'Version 2.0' in files['LICENSE'], 'Missing license')
    check_links(files)
    return files


def archive(files):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, 'w', compression=zipfile.ZIP_STORED) as package:
        for name in sorted(files):
            check_name(name)
            item = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            item.create_system = 3
            item.external_attr = (stat.S_IFREG | 0o644) << 16
            package.writestr(item, files[name])
    return buffer.getvalue()


def emit(path, data):
    path = Path(path)
    require(path.suffix == '.zip' and path.parent.is_dir(), 'Choose a new .zip in an existing folder')
    fd = os.open(path, os.O_WRONLY | os.O_EXCL | os.O_CREAT, 0o600)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
    except Exception:
        path.unlink(missing_ok=True)
        raise


def run(output=None):
    files = collect(ROOT)
    data = archive(files)
    print('Audited', len(files), 'listed source files · SHA-256', digest(data))
    if output is not None:
        if Path(output).resolve().is_relative_to(ROOT):
            raise ValueError('Keep output outside the SDK directory')
        emit(output, data)
        print('Created local source ZIP. No upload.')
