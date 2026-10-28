"""Copies the assets another Priston Tale client has and ours lacks.

Some distributions XOR every byte of their asset files with a key (ChinaPT uses
0x82) but leave others plain (music, some images and texts), so each file is
decoded only when the decoded bytes have the format's signature, or form CP949
text, and the raw bytes do not. Files whose state cannot be told apart are
listed and not copied. Existing files are never overwritten, and the folder
case of an existing destination folder is kept.

Field/ and char/ go to bin/Client and bin/Server (the server loads stage
collision and monster models); the other asset folders to bin/Client only.
"""
import argparse
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHARED = ('Field', 'char')
CLIENT_ONLY = ('Effect', 'image', 'wav', 'StartImage', 'cSelect', 'rain', 'weapons')
SIGNATURES = {
    '.bmp': (b'BM', b'A8', b'C8'), '.tga': (b'G8', b'\x00\x00\x02', b'\x00\x00\x0a', b'\x00\x01\x01', b'\x00\x00\x03'),
    '.wav': (b'RIFF',), '.bgm': (b'RIFF', b'OggS', b'ID3'), '.smd': (b'SMD ',), '.smb': (b'SMD ',),
    '.ase': (b'*3DS',), '.png': (b'\x89PNG',), '.jpg': (b'\xff\xd8',), '.swf': (b'FWS', b'CWS', b'ZWS'),
    '.psd': (b'8BPS',), '.rar': (b'Rar!',),
}


def looks_valid(data, ext):
    if ext == '.tga' and len(data) >= 18 and not data.startswith(b'G8'):
        # TGA header: colour-map type 0 or 1, image type 1-3 or 9-11.
        return data[1] in (0, 1) and data[2] in (1, 2, 3, 9, 10, 11)
    if ext == '.inx':
        # Model index: binary records that start with the model's path.
        return len(data) >= 8 and all(48 <= b < 123 or b in (32, 46, 92, 95, 45) for b in data[:8])
    if ext in SIGNATURES:
        return any(data.startswith(s) for s in SIGNATURES[ext])
    sample = data[:65536]
    if not sample:
        return True
    try:
        text = sample.decode('cp949')
    except UnicodeDecodeError as error:
        # A sample cut through a two-byte character is still text.
        if error.start < len(sample) - 1:
            return False
        text = sample[:error.start].decode('cp949')
    control = sum(1 for c in text if ord(c) < 32 and c not in '\t\r\n\x1a')
    # Text has spaces or line breaks; XOR turns them into high bytes.
    spacing = sum(1 for c in text if c in ' \t\r\n')
    return control <= len(text) // 200 and (len(text) < 64 or spacing * 100 >= len(text))


def decode(data, ext, key):
    if key == 0:
        return data, 'plain'
    xored = bytes(b ^ key for b in data)
    raw_ok, xor_ok = looks_valid(data, ext), looks_valid(xored, ext)
    if xor_ok and not raw_ok:
        return xored, 'decoded'
    if raw_ok and not xor_ok:
        return data, 'plain'
    return None, 'ambiguous' if raw_ok else 'unreadable'


class Destination:
    """Case-insensitive view of a destination tree that keeps its folder case."""

    def __init__(self, root):
        self.root = Path(root)
        self.files = set()
        self.folders = {}
        for dirpath, _, names in os.walk(self.root):
            rel = Path(dirpath).relative_to(self.root)
            self.folders[rel.as_posix().lower()] = rel
            for name in names:
                self.files.add((rel / name).as_posix().lower())

    def has(self, rel):
        return rel.as_posix().lower() in self.files

    def target(self, rel):
        parts = list(rel.parts)
        for depth in range(len(parts) - 1, 0, -1):
            known = self.folders.get(Path(*parts[:depth]).as_posix().lower())
            if known is not None:
                return self.root / known / Path(*parts[depth:])
        return self.root / rel

    def add(self, rel):
        self.files.add(rel.as_posix().lower())
        for depth in range(1, len(rel.parts)):
            folder = Path(*rel.parts[:depth])
            self.folders.setdefault(folder.as_posix().lower(), folder)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('source', type=Path, help='root of the other client (e.g. F:/PristonTale/ChinaPT)')
    parser.add_argument('--key', type=lambda v: int(v, 0), default=0x82, help='XOR key of the source (default 0x82)')
    parser.add_argument('--client', type=Path, default=ROOT / 'bin/Client')
    parser.add_argument('--server', type=Path, default=ROOT / 'bin/Server')
    parser.add_argument('--include', action='append', default=[],
                        help='only copy paths under this folder (repeatable, e.g. Field, image/Sinimage/Items)')
    parser.add_argument('--exclude', action='append', default=[],
                        help='skip paths under this folder (repeatable), e.g. text-bearing UI of another language')
    parser.add_argument('--list', action='store_true', help='report what would be copied without writing')
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    for folder in (options.source, options.client, options.server):
        if not folder.is_dir():
            print(f'folder not found: {folder}', file=sys.stderr)
            return 1
    def under(rel, folders):
        text = rel.as_posix().lower() + '/'
        return any(text.startswith(folder.strip('/\\').replace('\\', '/').lower() + '/') for folder in folders)

    trees = {'client': Destination(options.client), 'server': Destination(options.server)}
    counts = {}
    problems = []
    for top in SHARED + CLIENT_ONLY:
        base = options.source / top
        if not base.is_dir():
            continue
        targets = ('client', 'server') if top in SHARED else ('client',)
        for path in sorted(p for p in base.rglob('*') if p.is_file()):
            rel = path.relative_to(options.source)
            if path.name.lower() == 'thumbs.db':
                continue
            if (options.include and not under(rel, options.include)) or under(rel, options.exclude):
                continue
            missing = [name for name in targets if not trees[name].has(rel)]
            if not missing:
                continue
            data, state = decode(path.read_bytes(), path.suffix.lower(), options.key)
            if data is None:
                problems.append(f'{state}: {rel.as_posix()}')
                continue
            for name in missing:
                destination = trees[name].target(rel)
                counts[(name, top, state)] = counts.get((name, top, state), 0) + 1
                if not options.list:
                    destination.parent.mkdir(parents=True, exist_ok=True)
                    destination.write_bytes(data)
                trees[name].add(rel)
    for (name, top, state), n in sorted(counts.items()):
        print(f'{name:6} {top:10} {state:8} {n}')
    for line in problems:
        print('  not copied,', line)
    print(('would copy ' if options.list else 'copied ') + str(sum(counts.values())) + f' files; {len(problems)} not copied')
    return 0


if __name__ == '__main__':
    sys.exit(main())
