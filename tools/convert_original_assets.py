"""Converts the original Priston Tale content to GLB with PristonGlbExport.

The game keeps meshes and rigs apart: a model descriptor (.inx, or its text
.ini/.inf) names a mesh (*모양파일), a motion SMB (*동작파일) or a link to the
descriptor that owns one (*파일연결, e.g. the player class rigs M#Bip.inx ->
m#.smb), and a talk SMB for NPC faces. Bodies, armors and heads swap; the rig
stays. The conversion follows that split:

  * one <mesh>.glb per mesh a descriptor names: skin bound to the descriptor's
    rig by joint names, no animation (the game binds it the same way)
  * one <motion>_rig.glb per motion SMB: rig and its single motion timeline,
    with the descriptor's motion table as Blender markers
  * one <talk>_rig.glb per talk SMB (clips "source" and "talk")
  * everything else: field stages (--stage); other SMD as models, a same-stem
    .smb tried as skeleton (field props with their _Bip rigs); ASE only when no
    same-stem SMD exists. SMB that no descriptor uses are not loaded by the game
    and are skipped.
  * character SMD (and tmABCD ASE) that no descriptor names go to _unreferenced/,
    player meshes bound to their class rig.

Outputs mirror the game folders, except player content (char/tmABCD/<class>)
and drop items (DropItens/<category>/<kind>, by item family code). Sources in
formats the engine does not read (stage Ver 1.01, newer encrypted models) are
skipped. _conversion_report.json holds every file's verification figures and
diagnostics. Only missing or failed outputs are redone unless --force is given;
--redo-using redoes the outputs made from or bound to a given source.
"""
import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

INX_SIZES = {95268: 172, 67084: 120}


def code_rigs():
    """Mesh and rig pairs the game code names in GetResMesh("mesh", "rig") calls."""
    pattern = re.compile(r'GetResMesh\(\s*"([^"]+)"\s*,\s*"([^"]+)"', re.S)
    source = Path(__file__).resolve().parents[1] / 'src'
    pairs = []
    for path in source.rglob('*.cpp'):
        for mesh, rig in pattern.findall(path.read_bytes().decode('cp949', 'replace')):
            pairs.append((mesh.replace('\\\\', '/'), rig.replace('\\\\', '/')))
    return pairs


CODE_RIGS = code_rigs()

# Player content in char/tmABCD is grouped per class, as the game tables do:
# armor rows (ActorModelCatalog), head descriptors (playmodel.h face tables)
# and the class codes of costume/special armor files (CA552_AS, DA397_FS).
ARMOR_ROWS = {'a': 'mechanician', 'b': 'fighter', 'c': 'pikeman', 'd': 'archer', 'e': 'assassin', 'f': 'job11',
              'ma': 'knight', 'mb': 'atalanta', 'mc': 'priestess', 'md': 'magician', 'me': 'shaman'}
HEAD_PREFIXES = {'tma': 'mechanician', 'tmb': 'fighter', 'tmc': 'pikeman', 'tfd': 'archer', 'tfe': 'assassin', 'tff': 'job11',
                 'mma': 'knight', 'mfb': 'atalanta', 'mfc': 'priestess', 'mmd': 'magician', 'mme': 'shaman'}
TRIBE_ROWS = {key[0] + key[2]: name for key, name in HEAD_PREFIXES.items()}
CLASS_CODES = {'as': 'archer', 'ss': 'assassin', 'at': 'atalanta', 'fs': 'fighter', 'gr': 'job11', 'ks': 'knight',
               'mg': 'magician', 'ms': 'mechanician', 'ps': 'pikeman', 'sc': 'priestess', 'xm': 'shaman'}


def player_slot(descriptor):
    """(class, 'bodies' or 'heads') of a char/tmABCD descriptor name, or None."""
    name = Path(descriptor).stem.lower()
    coded = re.match(r'^[a-z]{1,3}\d+_([a-z]{2})', name)
    if coded and coded.group(1) in CLASS_CODES:
        return CLASS_CODES[coded.group(1)], 'bodies'
    head = re.match(r'^([tm])([mf])h[-_]?([a-f])', name)
    if head:
        return HEAD_PREFIXES.get(''.join(head.groups())), 'heads'
    row = re.match(r'^c?(m?[a-f])\d', name)
    if row and row.group(1) in ARMOR_ROWS:
        return ARMOR_ROWS[row.group(1)], 'bodies'
    return None


def player_mesh_slot(mesh):
    """(class, 'bodies' or 'heads') of a char/tmABCD mesh name (6tmbA40, MfhB35, DA398MG), or None."""
    name = Path(mesh).stem.lower()
    coded = re.match(r'^[a-z]{1,3}\d+_?([a-z]{2})(_|$)', name)
    if coded and coded.group(1) in CLASS_CODES:
        return CLASS_CODES[coded.group(1)], 'bodies'
    # Tribe (t/m) and row letter decide the class; the gender letter is redundant (CmmbC0P is a priestess body).
    part = re.match(r'^[0-9cw]?([tm])[mf]([bh])[-_]?([a-f])', name)
    if part and part.group(1) + part.group(3) in TRIBE_ROWS:
        return TRIBE_ROWS[part.group(1) + part.group(3)], 'heads' if part.group(2) == 'h' else 'bodies'
    return player_slot(mesh)


def is_player(tree, path):
    return tree.relative(path).lower().startswith('char/tmabcd/')


# Drop item models are named after the item family (sinWA1 -> itWA101). Later
# tiers of a family repeat its digit parity (WS3 bows, WS4 swords).
DROP_FAMILIES = {
    'wa': 'weapons/axes', 'wc': 'weapons/claws', 'wd': 'weapons/daggers', 'wh': 'weapons/hammers',
    'wm': 'weapons/staffs', 'wn': 'weapons/phantoms', 'wp': 'weapons/polearms', 'ws': ('weapons/bows', 'weapons/swords'),
    'wt': 'weapons/javelins', 'wv': 'weapons/vambraces',
    'da': ('armor/armors', 'armor/robes'), 'db': 'armor/boots', 'dg': 'armor/gloves', 'ds': 'armor/shields',
    'ca': 'armor/costumes',
    'oa': ('accessories/amulets', 'accessories/armlets'), 'om': 'accessories/orbs', 'or': 'accessories/rings',
    'os': 'accessories/sheltoms',
    'pl': 'consumables/potions', 'pm': 'consumables/potions', 'ps': 'consumables/potions',
    'sd': 'consumables/sod_items', 'gp': ('consumables/summon_crystals', 'consumables/soul_stones'),
    'ec': 'crafting/ether_cores', 'fo': 'crafting/force_orbs', 'se': 'crafting/seals', 'ma': 'crafting/materials',
    'wr': 'crafting/recipes', 'dr': 'crafting/recipes',
    'bc': 'special/bless_castle', 'bi': 'special/premium', 'bs': 'special/bellatra_stones', 'ch': 'special/event',
    'sp': 'special/event', 'gf': 'special/gifts', 'pz': 'special/puzzles', 'qt': 'special/quest', 'qw': 'special/wings',
}
PR_KINDS = {'1': 'crafting/ores', '2': 'crafting/crystals', '3': 'crafting/runes', '4': 'crafting/runes',
            '5': 'crafting/runestones'}


def drop_folder(model):
    name = Path(model).stem.lower()
    if re.match(r'^itdr(coin|exp)', name):
        return 'currency'
    code = re.match(r'^l?i?t?([a-z]{2})(\d)', name)
    if not code:
        return '_unknown/' + Path(model).stem
    family, digit = code.groups()
    if family == 'pr' and digit in PR_KINDS:
        return PR_KINDS[digit]
    folder = DROP_FAMILIES.get(family)
    if isinstance(folder, tuple):
        return folder[(int(digit) + 1) % 2]
    return folder or '_unknown/' + (family + digit).upper()


def is_drop_item(tree, path):
    return tree.relative(path).lower().startswith('image/sinimage/items/dropitem/')


# Formats smLib3d reads; anything else (stage Ver 1.01, newer encrypted models)
# is not content of this game.
READABLE = (b'SMD Model data Ver 0.62', b'SMD Stage data Ver 0.72', b'SMD Stage data Ver 0.73',
            bytes([0xa5, 0x82, 0xac, 0x58, 0x15, 0x98, 0x29, 0x8c, 0x85, 0x9f, 0x12, 0xc8]))
skipped = set()


def readable(path):
    if path is None or path.suffix.lower() not in ('.smd', '.smb'):
        return True
    with open(path, 'rb') as file:
        head = file.read(24)
    if head.startswith(READABLE):
        return True
    skipped.add(path.as_posix().lower())
    return False


class Tree:
    """Case-insensitive view of one content root."""

    def __init__(self, root):
        self.root = Path(root)
        self.files = {}
        for path in self.root.rglob('*'):
            if path.is_file():
                self.files[path.relative_to(self.root).as_posix().lower()] = path

    def find(self, relative, extensions):
        stem = relative.replace('\\', '/').lower().rsplit('.', 1)[0] if '.' in relative.rsplit('/', 1)[-1] else relative.lower()
        for extension in extensions:
            found = self.files.get(stem + extension)
            if found:
                return found
        return None

    def relative(self, path):
        return path.relative_to(self.root).as_posix()


def game_text(raw):
    return raw.split(b'\0')[0].decode('cp949', 'replace').replace('\\', '/')


def read_inx(path):
    data = path.read_bytes()
    record = INX_SIZES.get(len(data))
    if not record:
        return None
    link_at = 192 + 3 * 68 + 512 * record + 12
    return {'model': game_text(data[0:64]), 'motion': game_text(data[64:128]), 'link': game_text(data[link_at:link_at + 64]),
            'talk_link': game_text(data[link_at + 64:link_at + 128]), 'talk_motion': game_text(data[link_at + 128:link_at + 192])}


def read_text_descriptor(path):
    text = path.read_bytes().decode('cp949', 'replace')
    keys = {'*모양파일': 'model', '*동작파일': 'motion', '*파일연결': 'link'}
    result = {'model': '', 'motion': '', 'link': '', 'talk_link': '', 'talk_motion': ''}
    for line in text.splitlines():
        parts = line.strip().split()
        if len(parts) >= 2 and parts[0] in keys and not result[keys[parts[0]]]:
            result[keys[parts[0]]] = parts[1].strip('"')
    return result


class Descriptors:
    def __init__(self, tree):
        self.tree = tree
        self.cache = {}

    def load(self, path):
        key = path.as_posix().lower()
        if key not in self.cache:
            fields = read_inx(path) if path.suffix.lower() == '.inx' else read_text_descriptor(path)
            self.cache[key] = (path, fields)
        return self.cache[key][1]

    def resolve(self, reference, owner, extensions):
        """A descriptor path is game-relative; text descriptors may name a bare file next to them."""
        if not reference:
            return None
        found = self.tree.find(reference, extensions)
        if found:
            return found
        local = (owner.parent / Path(reference.replace('\\', '/')).name)
        return self.tree.find(self.tree.relative(owner.parent) + '/' + local.name, extensions)

    def rig(self, path, fields, seen=None):
        """Motion SMB of a descriptor, following link files; with the descriptor holding its motion table."""
        seen = seen or set()
        if fields['motion']:
            return self.resolve(fields['motion'], path, ['.smb', '.ase']), path
        if fields['link'] and path.as_posix().lower() not in seen:
            seen.add(path.as_posix().lower())
            linked = self.resolve(fields['link'], path, ['.inx', '.ini', '.inf'])
            if linked:
                return self.rig(linked, self.load(linked), seen)
        return None, None

    def talk(self, path, fields):
        if fields['talk_motion']:
            return self.resolve(fields['talk_motion'], path, ['.smb', '.ase'])
        if fields['talk_link']:
            linked = self.resolve(fields['talk_link'], path, ['.inx', '.ini', '.inf'])
            if linked and linked != path:
                linked_fields = self.load(linked)
                if linked_fields['talk_motion']:
                    return self.resolve(linked_fields['talk_motion'], linked, ['.smb', '.ase'])
        return None


class_rigs = {}
class_rig_sources = {}


def jobs(root, output, only):
    tree = Tree(root)
    descriptors = Descriptors(tree)
    out = Path(output)
    result = {}

    def add(source, target, args):
        key = target.as_posix().lower()
        if key not in result:
            result[key] = (source, tree.root, target, args)

    def glb(path, suffix=''):
        relative = Path(tree.relative(path))
        return out / relative.with_name(relative.stem + suffix + '.glb')

    def player_glb(path, slot):
        folder = out / 'char' / 'tmABCD' / (slot[0] or 'other') / slot[1] if slot else out / 'char' / 'tmABCD' / 'other'
        return folder / (path.stem + '.glb')

    listed = sorted(tree.files.values())
    inx_stems = {p.with_suffix('').as_posix().lower() for p in listed if p.suffix.lower() == '.inx'}
    named_meshes, used_rigs = set(), set()
    deferred = []
    for path in listed:
        suffix = path.suffix.lower()
        if suffix not in ('.inx', '.ini', '.inf') or path.parts[len(tree.root.parts)].lower() != 'char':
            continue
        if suffix != '.inx' and path.with_suffix('').as_posix().lower() in inx_stems:
            continue
        fields = descriptors.load(path)
        if not fields or not fields['model']:
            continue
        mesh = descriptors.resolve(fields['model'], path, ['.smd', '.ase'])
        rig, owner = descriptors.rig(path, fields)
        talk = descriptors.talk(path, fields)
        if not readable(rig) or not readable(mesh):
            continue
        if not readable(talk):
            talk = None
        player = is_player(tree, path)
        slot = player_slot(path) if player else None
        if slot and slot[0] and rig:
            class_rig_sources.setdefault(slot[0], rig)
        manifest = player and not slot and fields['motion']
        if mesh:
            args = ['--no-animation']
            if rig:
                args += ['--skeleton', str(rig)]
            if suffix == '.inx':
                args += ['--index', str(path)]
            if manifest:
                # A class rig manifest names a base body the armor rows name too.
                deferred.append((mesh, args))
            else:
                named_meshes.add(mesh.as_posix().lower())
                add(mesh, player_glb(mesh, slot) if player else glb(mesh), args)
        if rig:
            used_rigs.add(rig.as_posix().lower())
            rig_args = ['--index', str(owner)] if owner.suffix.lower() == '.inx' else []
            if player:
                target = out / 'char' / 'tmABCD' / 'rigs' / (rig.stem + '_rig.glb')
                add(rig, target, rig_args)
                if slot and slot[0]:
                    class_rigs.setdefault(target.as_posix().lower(), (target, set()))[1].add(slot[0])
            else:
                add(rig, glb(rig, '_rig'), rig_args)
        if talk:
            used_rigs.add(talk.as_posix().lower())
            add(talk, glb(talk, '_rig'), ['--talk'])

    for mesh, args in deferred:
        if mesh.as_posix().lower() not in named_meshes:
            named_meshes.add(mesh.as_posix().lower())
            add(mesh, player_glb(mesh, None), args)

    smd_stems = {p.with_suffix('').as_posix().lower() for p in listed if p.suffix.lower() == '.smd'}
    # Meshes whose rig the game code names (pets, some effect birds).
    for mesh_reference, rig_reference in CODE_RIGS:
        mesh = tree.find(mesh_reference, ['.smd', '.ase'])
        rig = tree.find(rig_reference, ['.smb', '.ase'])
        if not mesh or not rig or mesh.with_suffix('') == rig.with_suffix(''):
            continue
        named_meshes.add(mesh.as_posix().lower())
        used_rigs.add(rig.as_posix().lower())
        add(mesh, glb(mesh), ['--no-animation', '--skeleton', str(rig)])
        add(rig, glb(rig, '_rig'), [])

    # Character meshes no descriptor names: kept apart, player meshes on their class rig.
    for path in listed:
        suffix = path.suffix.lower()
        key = path.as_posix().lower()
        if path.parts[len(tree.root.parts)].lower() != 'char' or key in named_meshes or key in used_rigs:
            continue
        player = is_player(tree, path)
        if suffix == '.ase':
            if not player or path.with_suffix('').as_posix().lower() in smd_stems:
                continue
        elif suffix != '.smd' or not readable(path):
            continue
        if player:
            slot = player_mesh_slot(path)
            folder = out / '_unreferenced' / 'char' / 'tmABCD' / (slot[0] or 'other' if slot else 'other')
            target = (folder / slot[1] if slot else folder) / (path.stem + '.glb')
            # Binding is by joint name; a mesh of unknown class binds to m1.
            rig = class_rig_sources.get(slot[0] if slot and slot[0] else 'mechanician')
            add(path, target, ['--no-animation', '--skeleton', str(rig)] if rig else [])
        else:
            add(path, out / '_unreferenced' / Path(tree.relative(path)).with_suffix('.glb'), [])

    for path in listed:
        suffix = path.suffix.lower()
        if suffix not in ('.smd', '.ase') or path.as_posix().lower() in named_meshes:
            continue
        # Character meshes load only through their descriptors, with its rig.
        if path.parts[len(tree.root.parts)].lower() == 'char':
            continue
        stem = path.with_suffix('').as_posix().lower()
        if suffix == '.ase':
            if stem in smd_stems or stem + '.smd' in named_meshes or path.as_posix().lower() in used_rigs:
                continue
            args = ['--stage'] if path.parts[len(tree.root.parts)].lower() == 'field' else []
        else:
            if not readable(path):
                continue
            with open(path, 'rb') as file:
                args = ['--stage'] if file.read(15) == b'SMD Stage data ' else []
        if is_drop_item(tree, path):
            add(path, out / 'DropItens' / drop_folder(path) / (path.stem + '.glb'), args)
        else:
            add(path, glb(path), args)

    selected = []
    for job in result.values():
        relative = tree.relative(job[0]).lower()
        if not only or any(relative.startswith(prefix.lower().replace('\\', '/')) for prefix in only):
            selected.append(job)
    return selected


NUMBER = r'([0-9.eE+-]+)'


def run(tool, job, timeout):
    source, root, target, args = job
    target.parent.mkdir(parents=True, exist_ok=True)
    started = time.time()
    try:
        process = subprocess.run([tool, str(source), '--content-root', str(root), '--output', str(target)] + args,
                                 capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=timeout)
        code, out, err = process.returncode, process.stdout, process.stderr
    except subprocess.TimeoutExpired:
        code, out, err = -1, '', 'timeout'
    entry = {'source': str(source), 'output': str(target), 'mode': ' '.join(a for a in args if not a.startswith(('F:', 'C:', '/'))) or 'model',
             'seconds': round(time.time() - started, 2), 'ok': code == 0}
    deviation = re.search(r'deviation: max ' + NUMBER + r', mean ' + NUMBER + r'.*?; (\d+) frames above 1 unit, (\d+) unpaired', out)
    if deviation:
        entry.update(max=float(deviation.group(1)), mean=float(deviation.group(2)),
                     outlier_frames=int(deviation.group(3)), unpaired=int(deviation.group(4)))
    semantics = re.search(r'(\d+) surface differences; lamps: (\d+) of (\d+).*?(\d+) flag differences', out)
    if semantics:
        entry.update(surface_differences=int(semantics.group(1)), lamps=int(semantics.group(2)),
                     source_lamps=int(semantics.group(3)), lamp_flag_differences=int(semantics.group(4)))
    summary = re.search(r': (\d+) nodes, (\d+) meshes, (\d+) triangles, (\d+) materials.*?(\d+) bytes', out)
    if summary:
        entry.update(nodes=int(summary.group(1)), meshes=int(summary.group(2)), triangles=int(summary.group(3)),
                     materials=int(summary.group(4)), bytes=int(summary.group(5)))
    diagnostics = [line for line in err.splitlines() if line.strip()]
    if diagnostics:
        entry['diagnostics'] = diagnostics[:40]
    return entry


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--tool', required=True, help='PristonGlbExport executable')
    parser.add_argument('--source', action='append', required=True,
                        help='original client root; repeat for more roots (later roots add only missing outputs)')
    parser.add_argument('--output', required=True)
    parser.add_argument('--only', action='append', help='relative source path prefixes to convert')
    parser.add_argument('--workers', type=int, default=3)
    parser.add_argument('--timeout', type=int, default=900)
    parser.add_argument('--force', action='store_true')
    parser.add_argument('--list', action='store_true', help='print the jobs without converting')
    parser.add_argument('--redo-using', action='append', default=[],
                        help='source file (e.g. a restored SMB): redo every output made from or bound to it')
    options = parser.parse_args()
    options.tool = str(Path(options.tool).resolve())
    options.source = [str(Path(root).resolve()) for root in options.source]
    options.output = str(Path(options.output).resolve())

    report_path = Path(options.output) / '_conversion_report.json'
    report = {}
    if report_path.exists():
        report = {entry['output']: entry for entry in json.loads(report_path.read_text(encoding='utf-8'))}
    redo = {Path(path).resolve().as_posix().lower() for path in options.redo_using}
    seen, work, converted_sources = set(), [], set()
    for root in options.source:
        root_sources = set()
        for job in jobs(root, options.output, options.only):
            key = job[2].as_posix().lower()
            source_key = Path(job[0]).relative_to(root).as_posix().lower()
            if key in seen or source_key in converted_sources:
                continue
            seen.add(key)
            root_sources.add(source_key)
            previous = report.get(str(job[2]))
            uses = {Path(job[0]).as_posix().lower()} | {Path(a).as_posix().lower() for a in job[3] if not a.startswith('--')}
            if options.force or not job[2].exists() or not previous or not previous['ok'] or uses & redo:
                work.append(job)
        converted_sources |= root_sources
    if skipped:
        print(f'{len(skipped)} sources skipped: format the engine does not read (stage Ver 1.01, newer encryption)', flush=True)
    # Outputs converted under an earlier layout move to their new path; each
    # earlier output serves one job, the others convert.
    previous_by_source = {}
    for output, entry in report.items():
        if entry['ok'] and Path(output).as_posix().lower() not in seen:
            previous_by_source.setdefault(entry['source'].lower(), []).append(output)
    moved = 0
    for job in [] if options.list or options.force else list(work):
        source, root, target, args = job
        candidates = previous_by_source.get(str(source).lower(), [])
        if not candidates:
            continue
        old = candidates.pop(0)
        if Path(old).exists() and not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            Path(old).replace(target)
        if not target.exists():
            continue
        entry = dict(report.pop(old))
        entry['output'] = str(target)
        report[str(target)] = entry
        work.remove(job)
        moved += 1
    if moved:
        print(f'{moved} earlier outputs moved to the new layout', flush=True)
    if options.list:
        for source, root, target, args in work:
            print(Path(source).relative_to(root), '->', Path(target).relative_to(options.output), ' '.join(args))
        print(f'{len(work)} jobs')
        return 0
    if not options.only:
        # Outputs of an earlier layout that this one no longer produces.
        for output, entry in list(report.items()):
            if Path(output).as_posix().lower() not in seen:
                Path(output).unlink(missing_ok=True)
                del report[output]
    print(f'{len(work)} files to convert', flush=True)
    done = 0

    def save():
        report_path.parent.mkdir(parents=True, exist_ok=True)
        report_path.write_text(json.dumps(sorted(report.values(), key=lambda e: e['output']), indent=1), encoding='utf-8')

    with concurrent.futures.ThreadPoolExecutor(options.workers) as pool:
        for entry in pool.map(lambda job: run(options.tool, job, options.timeout), work):
            report[entry['output']] = entry
            done += 1
            if not entry['ok'] or done % 100 == 0:
                state = 'ok' if entry['ok'] else 'FAILED'
                print(f"{done}/{len(work)} {state} {entry['source']}", flush=True)
            if done % 200 == 0:
                save()
    save()
    # Each class folder shows its rig; classes that share one link the same file.
    for target, classes in class_rigs.values():
        if not target.exists():
            continue
        for name in classes:
            link = target.parent.parent / name / target.name
            link.parent.mkdir(parents=True, exist_ok=True)
            link.unlink(missing_ok=True)
            os.link(target, link)
    for folder in sorted((p for p in Path(options.output).rglob('*') if p.is_dir()), key=lambda p: -len(p.parts)):
        if not any(folder.iterdir()):
            folder.rmdir()
    failed = [e for e in report.values() if not e['ok']]
    print(f'done: {len(report)} outputs, {len(failed)} failed', flush=True)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
