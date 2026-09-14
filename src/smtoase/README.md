# smtoase — Conversor SMD/SMB → ASE (Priston Tale)

Converte os modelos binários do Priston Tale (engine **smLib3d**) de volta para
o formato texto **ASCII Scene Export (.ASE)** do 3ds Max, legível por 3ds Max,
Blender (import ASE), Noesis etc.

## O que ele entende

Os arquivos `.smd`/`.smb` são um *dump* cru das classes C++ do engine, gravado
por um binário 32-bit. O conversor reproduz esse layout exato (ver
`smd_format.h`, com `static_assert` validando cada tamanho contra arquivos
reais) e reconstrói a cena.

Há **dois formatos** com a mesma extensão `.smd`, distinguidos pela string
mágica no início:

| Mágica                       | Tipo                         | Conteúdo |
|------------------------------|------------------------------|----------|
| `SMD Model data Ver 0.62`    | **Modelo** (personagem/objeto) | malha(s), materiais, hierarquia de nós, animação TM, skinning |
| `SMD Stage data Ver 0.72`    | **Stage** (mapa/cenário)     | geometria mesclada, materiais, luzes |

A extensão `.smb` é um arquivo no formato *Model* contendo os **ossos** (Bip) —
usado para reconstruir a posição em mundo de malhas com *skinning* (physique).

### O que é exportado

- **Geometria**: vértices, faces, coordenadas de textura (UV) e normais.
  - Modelos: os vértices são levados de volta ao espaço de mundo aplicando a TM
    do nó (estático) ou a TM do osso correspondente (skinning), revertendo a
    transformação por `inv(TM)` que o engine faz ao importar o ASE.
  - Stages: vértices já estão em mundo; o conversor desfaz a troca Y↔Z e a
    inversão da coordenada V que o engine aplica.
- **Materiais**: emitidos como um material `Multi/Sub-Object`; cada submaterial
  carrega o nome do bitmap difuso (`*BITMAP`), mapa de opacidade, cor difusa,
  transparência e *self-illumination*. Cada face referencia o submaterial via
  `*MESH_MTLID`.
- **Animação** (modelos): bloco `*TM_ANIMATION` com `*CONTROL_POS_TRACK`,
  `*CONTROL_ROT_TRACK` (convertido de quaternion para eixo-ângulo) e
  `*CONTROL_SCALE_TRACK`.
- **Luzes** (stages): cada luz vira um `*LIGHTOBJECT` Omni com posição, cor e
  alcance.

## Uso

```
smtoase <arquivo.smd> [saida.ase] [opcoes]
```

| Opção            | Efeito |
|------------------|--------|
| `--smb <arq.smb>`| Esqueleto p/ malhas com skinning. Se omitido, tenta `<arquivo>.smb`. |
| `--no-smb`       | Ignora o SMB (malha com physique sai em espaço de osso). |
| `--bones`        | Também exporta os ossos (Bip) do SMB como nós. |
| `--quiet`        | Menos mensagens. |

Exemplos:

```
smtoase char\monster\ArmBeetle\ArmBeetle.smd
smtoase Field\Ricarten\village-2.smd village.ase
smtoase Field\Ricarten\v-ani01.smd          # exporta a animação
```

## Compilar

Com o Visual Studio instalado:

```
build.bat            (x86, release — padrão)
build.bat x64
build.bat debug
```

Ou, num *Developer Command Prompt*:

```
cl /nologo /EHsc /std:c++17 /O2 smtoase.cpp
```

> Como o layout dos arquivos usa ponteiros de 4 bytes (binário 32-bit original),
> o conversor define todas as structs com `uint32_t` no lugar de ponteiros — por
> isso funciona tanto compilado em **x86** quanto **x64**.

## Limitações conhecidas (v1)

- Os *scripts* de material codificados no nome original do material no ASE
  (`wind:`, `anim2:`, `water:`, `BLEND_ALPHA:` …) não são totalmente
  reconstruídos — o `ScriptState` cru não é guardado no SMD; apenas `BlendType`
  e flags derivadas sobrevivem.
- Parâmetros de UV por material (offset/tiling/angle) já vêm "assados" nas UVs
  por face; não são reemitidos no bloco de mapa.
- UVs são gravadas como 3 por face (sem deduplicação) — válido, porém redundante.
- A seção de "área/zona" do stage (grid de colisão) é ignorada.
