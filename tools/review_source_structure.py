#!/usr/bin/env python3
"""Reproducible lexical triage of the source inventory, not a runtime profiler.

Comments and literals are masked, conditional branches remain visible. Function
ranges are heuristic (C++ macros/templates can confuse them); target membership
comes from audit_source_inventory.py, not from folder names.
"""
from __future__ import annotations

import argparse
import bisect
import hashlib
import json
import re
from collections import Counter
from pathlib import Path

LITERALS = re.compile(r'R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"|/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
FUNCTION = re.compile(r'(?P<name>(?:[A-Za-z_]\w*::)*~?[A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:const\s*|noexcept\s*|override\s*|final\s*)*\{')
CONTROLS = {'if', 'for', 'while', 'switch', 'catch', 'sizeof', 'alignof', 'decltype'}
SIGNALS = {
    'dx7_8_contract': r'\b(?:D3DRENDERSTATE_\w+|D3DTSS_\w+|D3DFVF_\w+|D3DPT_\w+|D3DTLVERTEX|DIRECTDRAWSURFACE|LPDIRECT(?:DRAW|3D)\w*|DDBLT\w*|DDSURFACEDESC\w*)\b',
    'draw_submit': r'\b(?:DrawPrimitive|DrawIndexedPrimitive|DrawTriangles|DrawIndexed|glDraw\w+|DrawInstanced|DrawIndexedInstanced)\s*\(',
    'simd_intrinsic': r'\b(?:_mm\w*|vld1q_\w+|vst1q_\w+)\s*\(',
    'allocation': r'\b(?:new\s+\w+|(?:malloc|calloc|realloc|make_shared|make_unique)\s*\()',
    'copy': r'\b(?:memcpy|memmove|CopyMemory)\s*\(',
    'sync': r'\b(?:EnterCriticalSection|WaitForSingleObject|WaitForMultipleObjects|SuspendThread|ResumeThread|CreateThread)\s*\(|\b(?:lock_guard|unique_lock)\s*<',
    'network_io': r'\b(?:recv|send|accept|poll|select|epoll_wait|kevent|WSARecv|WSASend|WSAAsyncSelect|WaitForSocket)\s*\(',
    'loops': r'\b(?:for|while)\s*\(',
}


def mask_source(text: str) -> str:
    return LITERALS.sub(lambda m: re.sub(r'[^\n]', ' ', m[0]), text)


def functions(masked: str) -> list[dict]:
    masked = re.sub(r'^[ \t]*#(?:[^\n\\]|\\[^\n]|\\\n)*',
                    lambda m: re.sub(r'[^\n]', ' ', m[0]), masked, flags=re.M)
    # Pair braces once, then map plausible signatures to their closing brace.
    stack = []
    pairs = {}
    for pos, char in enumerate(masked):
        if char == '{':
            stack.append(pos)
        elif char == '}' and stack:
            pairs[stack.pop()] = pos
    newlines = [i for i, char in enumerate(masked) if char == '\n']
    result = []
    previous_end = -1
    for match in FUNCTION.finditer(masked):
        name = match['name']
        if name in CONTROLS or match.start() < previous_end:
            continue
        opening = match.end() - 1
        closing = pairs.get(opening)
        if closing is None:
            continue
        start = bisect.bisect_left(newlines, match.start()) + 1
        end = bisect.bisect_left(newlines, closing) + 1
        result.append({'symbol': name, 'line': start, 'lines': end - start + 1})
        previous_end = closing
    return sorted(result, key=lambda item: (-item['lines'], item['line']))


def disposition(source: dict, ranges: list[dict], signals: dict) -> tuple[str, list[str]]:
    path, loc = source['path'], source['loc']
    notes = []
    if source['activity'] == 'not-in-compile-commands':
        notes.append('Confirmar plataforma/opção; ausência do build Linux não prova código morto.')
    if source['activity'] == 'shader-not-translation-unit':
        return 'shader', ['Comparar contrato GLSL/HLSL, precisão, alpha, luzes e custo por passe; tamanho não mede custo GPU.']
    if path.startswith('src/game/world/fields/'):
        return 'manter-definicao-de-field', ['Unidade de mapa já extraída; preservar dados, identificadores e ordem de registro.']
    if source['activity'] == 'header-not-translation-unit':
        if loc > 700:
            notes.append('Candidato a separar declarações por domínio; auditar layouts, macros e tabelas antes de mover.')
        else:
            notes.append('Manter interface coesa; não dividir apenas para reduzir linhas.')
        if signals['dx7_8_contract']:
            notes.append('Contrato gráfico antigo visível: migrar consumidores antes de excluir tipos.')
        return 'header-contrato-ou-dados', notes
    if loc > 2000 or (ranges and ranges[0]['lines'] > 400):
        action = 'candidato-a-extracao'
        notes.append('Auditar estado/callers; extrair responsabilidade inteira, sem repartir switches por quantidade de linhas.')
    else:
        action = 'manter-ate-evidencia'
        notes.append('Sem divisão automática por tamanho; conferir coesão antes de criar outro módulo.')
    if signals['dx7_8_contract']:
        notes.append('Migrar fachada DX7/8 para estados/comandos tipados, preservando ordenação e lifetime.')
    if signals['network_io'] or signals['sync']:
        notes.append('Medir espera/fila/contenda e preservar entrega/ownership antes de mudar concorrência.')
    if signals['simd_intrinsic']:
        notes.append('Auditar dispatch efetivo, opção scalar e equivalência numérica; intrínsecos não provam ganho.')
    if signals['allocation'] or signals['copy']:
        notes.append('Distinguir carga/parse do caminho por quadro antes de otimizar alocações/cópias.')
    if signals['loops'] and not signals['simd_intrinsic']:
        notes.append('Laços são apenas indícios; SIMD exige dados adequados e custo medido, sem alterar regras.')
    return action, notes


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inventory', type=Path, default=Path('docs/architecture/source-map.json'))
    parser.add_argument('--output', type=Path, default=Path('docs/architecture/source-review.json'))
    parser.add_argument('--markdown-output', type=Path, default=Path('docs/architecture/source-review.md'))
    parser.add_argument('--decisions', type=Path, default=Path('docs/architecture/source-review-decisions.json'))
    parser.add_argument('--file', help='Print one existing report entry without regenerating the inventory')
    args = parser.parse_args()
    if args.file:
        rows = json.loads(args.output.read_text())['files']
        matches = [row for row in rows if row['path'] == args.file]
        if not matches:
            parser.error('path is not present in the report')
        print(json.dumps(matches[0], indent=2, ensure_ascii=False))
        return
    inventory = json.loads(args.inventory.read_text())
    decisions = json.loads(args.decisions.read_text()) if args.decisions.exists() else {}
    rows = []
    for source in inventory['sources']:
        raw = Path(source['path']).read_bytes()
        masked = mask_source(raw.decode('latin1'))
        ranges = functions(masked)
        signals = {name: len(re.findall(pattern, masked)) for name, pattern in SIGNALS.items()}
        action, notes = disposition(source, ranges, signals)
        rows.append({key: source[key] for key in ('path', 'loc', 'activity', 'domain_suggestion')} | {
            'sha256': hashlib.sha256(raw).hexdigest(), 'review_level': 'lexical-structural',
            'function_candidates': ranges, 'signals': signals, 'disposition': action, 'notes': notes,
            'targeted_review': decisions.get(source['path']),
        })
    unknown = set(decisions) - {row['path'] for row in rows}
    if unknown:
        parser.error('decisions reference paths outside the inventory: ' + ', '.join(sorted(unknown)))
    directories = []
    for directory in sorted(Path('src').rglob('*')):
        if directory.is_dir():
            children = list(directory.iterdir())
            if len(children) == 1 and children[0].is_file():
                directories.append(str(directory))
    result = {'schema': 1, 'scope': ['src', 'Shared'], 'limitations': [
        'Structural triage only; not semantic review of every line or runtime profiling.',
        'Comments/literals excluded; disabled preprocessor branches included.',
        'Function ranges are heuristic; inspect each candidate before extraction.',
        'No automatic deletion, SIMD recommendation or runtime speedup follows from token counts.',
    ], 'source_count': len(rows), 'single_file_directories': directories, 'files': rows}
    args.output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n')
    lines = ['# Revisão estrutural arquivo por arquivo', '',
             'Gerado por `tools/review_source_structure.py`. Cobertura: `src/` e `Shared/`.',
             'Cada linha é triagem lexical/estrutural, não aprovação semântica nem medição de desempenho.',
             'Comentários/literais são excluídos; ramos condicionais desabilitados continuam contados.',
             'Funções/linhas são candidatos heurísticos. As decisões aprofundadas estão na [revisão D9](modernization-stage-d9-review.md).', '',
             'No JSON: todos os candidatos a funções, linhas, hashes, sinais e justificativas individuais.', '',
             '| Arquivo | Linhas | Build/artefato | Maior função candidata | DX7/8 / SIMD / aloc. | Triagem |',
             '| --- | ---: | --- | --- | ---: | --- |']
    for row in rows:
        first = row['function_candidates'][0] if row['function_candidates'] else None
        largest = f"{first['symbol']} @ {first['line']} ({first['lines']})" if first else '—'
        signals = row['signals']
        counts = f"{signals['dx7_8_contract']} / {signals['simd_intrinsic']} / {signals['allocation']}"
        decision = row['disposition']
        if row['targeted_review']:
            decision += ' + análise dirigida (JSON)'
        lines.append(f"| [{row['path']}](../../{row['path']}) | {row['loc']} | {row['activity']} | {largest} | {counts} | {decision} |")
    args.markdown_output.write_text('\n'.join(lines) + '\n')
    print(json.dumps({'sources': len(rows), 'dispositions': Counter(r['disposition'] for r in rows),
                      'single_file_directories': directories}, ensure_ascii=False))


if __name__ == '__main__':
    main()
