"""Builds tests/assets_test/Client and tests/assets_test/Server from original content.

Tests that need game content read these copies, never bin/. The copies are the
original SMD/SMB/ASE files; tests load them the way the game does, so they may
be converted in place. Run this script again to restore the originals, for
example after a change of the native format. tests/assets_test/HQ is untouched.

Sources: bin/backup/Client (original client content), bin/backup_old/Client
for originals missing there (the DA126 drop model), and bin/Server for the
server data that has no backup (GameServer/Monster, GameServer/OpenItem).
Each test's needs follow its code; descriptors (.inx/.ini) are followed to
their mesh, rig, link, talk and head files, and models to the textures they name.
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

INX_SIZES = {95268: 172, 67084: 120}
TEXTURE = re.compile(rb'[A-Za-z0-9_\-\\/ .#()~]{1,160}?\.(?:bmp|tga|png|jpg|jpeg)', re.IGNORECASE)


class Tree:
    """Case-insensitive view of a content root."""

    def __init__(self, root):
        self.root = Path(root)
        self.files = {}
        for path in self.root.rglob('*'):
            if path.is_file():
                self.files[path.relative_to(self.root).as_posix().lower()] = path

    def find(self, relative):
        return self.files.get(relative.replace('\\', '/').strip('/').lower())

    def glob(self, prefix, suffixes=None):
        prefix = prefix.lower().rstrip('/') + '/'
        return [p for key, p in self.files.items() if key.startswith(prefix) and
                (suffixes is None or p.suffix.lower() in suffixes)]


class Plan:
    def __init__(self, sources):
        self.sources = sources
        self.copies = {}   # target relative path -> source path
        self.missing = set()

    def add(self, side, relative, tree=None, target=None):
        tree = tree or self.sources[side]
        path = tree.find(relative)
        if path is None:
            self.missing.add(f'{side}: {relative}')
            return None
        name = target or path.relative_to(tree.root).as_posix()
        self.copies[f'{side}/{name}'] = path
        return path

    def folder(self, side, relative, suffixes=None, tree=None):
        tree = tree or self.sources[side]
        found = tree.glob(relative, suffixes)
        if not found:
            self.missing.add(f'{side}: {relative}/')
        for path in found:
            self.copies[f'{side}/{path.relative_to(tree.root).as_posix()}'] = path

    def textures(self, side, model, tree=None):
        """Textures a model names, found the way ResolveTexturePath finds them."""
        tree = tree or self.sources[side]
        directory = Path(model.relative_to(tree.root).as_posix()).parent.as_posix()
        for match in set(TEXTURE.findall(model.read_bytes())):
            name = match.decode('latin-1').replace('\\', '/')
            for candidate in (name, f'{directory}/{name}', f'{directory}/{name.rsplit("/", 1)[-1]}'):
                if tree.find(candidate):
                    self.add(side, candidate, tree)
                    break

    def model(self, side, relative, tree=None):
        """A mesh or rig named by the game (.ase requests use the compiled .smd/.smb)."""
        tree = tree or self.sources[side]
        stem, _, extension = relative.replace('\\', '/').rpartition('.')
        for candidate in [relative] + [f'{stem}.{e}' for e in ('smd', 'smb', 'ase', 'glb') if e != extension.lower()]:
            path = tree.find(candidate)
            if path:
                self.add(side, candidate, tree)
                if path.suffix.lower() in ('.smd', '.ase'):
                    self.textures(side, path, tree)
                return path
        self.missing.add(f'{side}: {relative}')
        return None

    def descriptor(self, side, relative, tree=None, seen=None):
        """A .ini/.inx/.inf descriptor with its binary index and everything it names."""
        tree = tree or self.sources[side]
        seen = seen if seen is not None else set()
        stem = relative.replace('\\', '/').rsplit('.', 1)[0]
        if stem.lower() in seen:
            return
        seen.add(stem.lower())
        found = [self.add(side, f'{stem}.{e}', tree) for e in ('inx', 'ini', 'inf') if tree.find(f'{stem}.{e}')]
        if not found:
            self.missing.add(f'{side}: {relative}')
            return
        inx = tree.find(f'{stem}.inx')
        fields = ReadIndex(inx) if inx else ReadText(tree.find(f'{stem}.ini') or tree.find(f'{stem}.inf'))
        if fields.get('model'):
            self.model(side, fields['model'], tree)
        for key in ('motion', 'talk_motion'):
            if fields.get(key):
                self.model(side, fields[key].rsplit('.', 1)[0] + '.smb', tree)
        for key in ('sub', 'link', 'talk_link'):
            if fields.get(key):
                self.descriptor(side, fields[key], tree, seen)


def Text(raw):
    return raw.split(b'\0')[0].decode('cp949', 'replace').replace('\\', '/')


def ReadIndex(path):
    data = path.read_bytes()
    record = INX_SIZES.get(len(data))
    if not record:
        return {}
    link = 192 + 3 * 68 + 512 * record + 12
    return {'model': Text(data[0:64]), 'motion': Text(data[64:128]), 'sub': Text(data[128:192]),
            'link': Text(data[link:link + 64]), 'talk_link': Text(data[link + 64:link + 128]),
            'talk_motion': Text(data[link + 128:link + 192])}


def ReadText(path):
    keys = {'*모양파일': 'model', '*동작파일': 'motion', '*파일연결': 'link'}
    result = {}
    for line in path.read_bytes().decode('cp949', 'replace').splitlines():
        parts = line.strip().split()
        if len(parts) >= 2 and parts[0] in keys and keys[parts[0]] not in result:
            result[keys[parts[0]]] = parts[1].strip('"')
    return result


def SourceTable(text, name):
    """String rows of a two-dimensional C table in the game source."""
    start = text.index(name)
    body = text[text.index('{', start) + 1:]
    depth, row, rows = 1, [], []
    for token in re.finditer(r'"([^"]*)"|\{|\}', body):
        if token.group(0) == '{':
            depth += 1
            row = []
        elif token.group(0) == '}':
            depth -= 1
            if depth == 1:
                rows.append(row)
            if depth == 0:
                return rows
        elif depth == 2:
            # C string literals escape the path separator.
            row.append(token.group(1).replace('\\\\', '\\'))
    return rows


def Source(path):
    text = (ROOT / path).read_bytes().decode('cp949', 'replace')
    return re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', text, flags=re.S))


def plan_client(plan):
    client = plan.sources['Client']
    # item-image-alpha, gpu-item-image-alpha
    for number in (301, 302, 303, 304):
        plan.add('Client', f'image/Sinimage/Items/Defense/itda{number}.bmp', target=f'image/Sinimage/Items/Defense/itda{number}.bmp')
    # stage-field-assets
    for stage in ('Field/dungeon/dun-1.smd', 'Field/dungeon/dun-5.smd', 'Field/dungeon/dun-1-wheel.smd',
                  'Field/castle/castle.smd', 'Field/Boss/Boss.smd'):
        plan.add('Client', stage)
    # bgm-transitions
    for music in ('Field - Forest - DarkWood.bgm', 'Town 1 - Tempskron_Ricarten - When wind comes-o.bgm', 'Dungeon - Gloomy Heart.bgm'):
        plan.add('Client', f'wav/bgm/{music}')
    # weather-lighting
    plan.folder('Client', 'Effect/Sky')
    # animation-skills, class-skill-assets, mechanic-claw-animation-index
    for rig in range(1, 9):
        plan.add('Client', f'char/tmABCD/M{rig}Bip.inx')
    plan.add('Client', 'char/monster/Buma/Monbuma-boss.inx')
    # class-skill-assets
    plan.folder('Client', 'Effect/Particle/Script')
    for path in client.glob('Effect/Particle', {'.bmp', '.tga'}):
        if path.parent == client.root / 'Effect/Particle':
            plan.add('Client', path.relative_to(client.root).as_posix())
    for folder in ('image/Sinimage/skill/Assassin/Button', 'image/Sinimage/skill/Shaman/Button',
                   'wav/Effects/Skill/Tempskron', 'wav/Effects/Skill/Morion'):
        plan.folder('Client', folder)
    # morion-fields
    for area in ('forever-fall-02', 'forever-fall-01', 'pilai'):
        plan.model('Client', f'Field/forever-fall/{area}.smd')
    # armor-models: every body and head the test requests
    constants = {m.group(1): int(m.group(2), 16) for m in
                 re.finditer(r'#define\s+(sin\d\d)\s+0x([0-9A-Fa-f]+)', Source('src/game/items/ItemConstants.h'))}
    catalog = Source('src/game/actors/ActorModelCatalog.cpp')
    normal = SourceTable(catalog, 'char *szArmorNumFile[')
    comic = SourceTable(catalog, 'char *szArmorNumFile_Comic[')
    added = ['sin26', 'sin27', 'sin28', 'sin29', 'sin30', 'sin56', 'sin57', 'sin58']
    ordinals = ['sin21', 'sin22', 'sin23', 'sin24', 'sin25', 'sin31', 'sin55'] + added
    for row in range(8):
        for table in (normal, comic):
            for slot in [0, 1] + [constants[o] >> 8 for o in ordinals]:
                if slot < len(table[row]):
                    plan.descriptor('Client', 'char/tmABCD/' + table[row][slot])
    for face in ('szModel_MechFaceName', 'szModel_FighterFaceName', 'szModel_PikeFaceName', 'szModel_ArcherFaceName',
                 'szModel_KnightFaceName', 'szModel_AtalantaFaceName', 'szModel_PristessFaceName', 'szModel_MagicanFaceName'):
        head = SourceTable(catalog, f'char *{face}[')[0][0]
        plan.descriptor('Client', head)
    # armor-content: added armor/robe icons, drop models and tier bodies
    for category in ('DA126', 'DA127', 'DA128', 'DA129', 'DA301', 'DA302', 'DA303', 'DA304', 'da110'):
        for folder, extension in (('Defense', 'bmp'), ('DropItem', 'smd')):
            relative = f'image/Sinimage/Items/{folder}/it{category}.{extension}'
            # The only original of the DA126 drop model is in the older backup.
            tree = client if client.find(relative) else plan.sources['OlderClient']
            if extension == 'smd':
                plan.model('Client', relative, tree)
            else:
                plan.add('Client', relative, tree)
    for row in ('A', 'B', 'C', 'D', 'mA', 'mB'):
        for tier in range(25, 33):
            plan.descriptor('Client', f'char/tmABCD/{row}{tier:03d}.ini')
    # glb-export-original-*
    plan.model('Client', 'char/tmABCD/tmbA01.smd')
    plan.model('Client', 'char/tmABCD/m1.smb')
    for descriptor in ('char/monster/Acero/Acero.inx', 'char/npc/Ahin/Ahin.inx', 'char/tmABCD/A001.inx'):
        plan.descriptor('Client', descriptor)
    for stage in ('Field/Ricarten/village-2.smd', 'Field/Ricarten/v-ani01.smd'):
        plan.model('Client', stage)


def plan_server(plan):
    server = plan.sources['Server']
    client = plan.sources['Client']
    # server-item-use, wiki-*, armor-content: server item and monster definitions
    plan.folder('Server', 'GameServer/OpenItem', {'.txt', '.zhoon'})
    for path in server.glob('GameServer/Monster', {'.inf'}):
        if path.parent == server.root / 'GameServer/Monster':
            plan.add('Server', path.relative_to(server.root).as_posix())
    plan.add('Server', 'Field/forest/fore-3.smd', tree=client)
    # Models of the crystal monsters, matched by their exact *이름 as the server does.
    text =(ROOT / 'src/Server/OnSever.cpp').read_bytes().decode('cp949', 'replace')
    table = text[text.index('srCristalMonster[srCRISTAL_MAX] = {'):]
    table = table[:table.index('};')]
    crystals = set(re.findall(r'\{\s*"([^"]*)"', table))
    for path in server.glob('GameServer/Monster', {'.inf'}):
        if path.parent != server.root / 'GameServer/Monster':
            continue
        content = path.read_bytes().decode('cp949', 'replace')
        name = re.search(r'^\*이름\s+"([^"]*)"', content, re.M)
        model = re.search(r'^\*모양파일\s+"([^"]*)"', content, re.M)
        if name and model and name.group(1) in crystals:
            plan.descriptor('Server', model.group(1), tree=client)
    # thorn-crawler-assets
    for name in ('Monthorncrowler.inx', 'monthorncrowler.smb', 'monthorncrowler.smd'):
        plan.add('Server', f'char/monster/Monthorncrowler/{name}', tree=client)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--original-client', type=Path, default=ROOT / 'bin/backup/Client')
    parser.add_argument('--older-client', type=Path, default=ROOT / 'bin/backup_old/Client')
    parser.add_argument('--server', type=Path, default=ROOT / 'bin/Server')
    parser.add_argument('--output', type=Path, default=ROOT / 'tests/assets_test')
    parser.add_argument('--list', action='store_true', help='print the plan without copying')
    options = parser.parse_args()
    plan = Plan({'Client': Tree(options.original_client), 'Server': Tree(options.server),
                 'OlderClient': Tree(options.older_client)})
    plan_client(plan)
    plan_server(plan)
    total = sum(path.stat().st_size for path in plan.copies.values())
    print(f'{len(plan.copies)} files, {total / 1e6:.1f} MB')
    for entry in sorted(plan.missing):
        print('  not in the originals:', entry)
    if options.list:
        return 0
    for side in ('Client', 'Server'):
        shutil.rmtree(options.output / side, ignore_errors=True)
    for target, path in sorted(plan.copies.items()):
        destination = options.output / target
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, destination)
    print(f'copied to {options.output}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
