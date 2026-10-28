# Mapa atual do código

Este é o ponto de entrada da navegação durante a execução do [PLANO.MD](../../PLANO.MD).
Descreve o checkout CMake atual; documentos históricos com `src/client`,
`src/shared` ou `src/engine` não representam a estrutura física atual.

- [Índice de todos os fontes e shaders](source-index.md): caminho, linhas,
  domínio sugerido e participação no build configurado.
- [Inventário JSON](source-map.json): hashes, condicionais e candidatos locais
  de includes. Cobre `src/`, sem TestEngine, OriginalSource ou SDKs.
- [Revisão D9](modernization-stage-d9-review.md): divisões restantes, remoção DX7/8,
  pipeline, SIMD e avaliação de epoll/kqueue/IOCP.
- [Triagem por arquivo](source-review.md): 842 registros e 62 análises dirigidas;
  consultar um arquivo com `python3 tools/review_source_structure.py --file src/caminho.cpp`.
- [Pipeline de renderização](render-pipeline.md): ordem real, barreiras,
  proprietários e pontos que ainda exigem investigação.
- [Progresso das etapas](modernization-progress.md), [D4](modernization-stage-d4.md),
  [D5](modernization-stage-d5.md), [D6](modernization-stage-d6.md), [D7](modernization-stage-d7.md) [D8](modernization-stage-d8.md) e [D10](modernization-stage-d10.md).

The source index is a snapshot generated from the former Linux/OpenGL compile
database (it lists neither the Vulkan backend nor files added since; entries of
removed files were deleted). At generation it contained 858 files: 307
translation units present in that compile database, 30 absent from it, 496
headers and 25 shaders. Absence from the compile database **does not mean dead
code**: other operating systems and disabled options belong to that category.
Headers are not classified as inactive. Include candidates are lexical clues,
not a compiler-generated transitive dependency analysis. The map inventories
paths in these two directories; it does not prove function reachability or
ownership of every field. The separately linked source-review records describe
their own recorded source set, not the live source-index count.

## Build e fronteiras

| Entrada | Responsabilidade |
| --- | --- |
| `CMakeLists.txt`, `CMakePresets.json` | C++17, processo x64, backend e dependências da plataforma |
| `cmake/GameSources.cmake` | Lista explícita compilada por cliente e servidor; `_W_SERVER` preservado |
| `cmake/MeshSources.cmake` | Unidades de `smLib3d` pertencentes a PristonEngine |
| `src/render/CMakeLists.txt` | Cena, passes, recursos, adaptadores, backend Vulkan (`PristonVulkanCore`) e shaders SPIR-V |
| `src/core/CMakeLists.txt` | CPU dispatch e diagnóstico compartilhados |
| `src/platform/CMakeLists.txt` | Serviços selecionados por sistema operacional e host SDL |
| `src/CMakeLists.txt` | Executáveis, persistência, suporte compartilhado e fontes específicos de plataforma |

A localização de um arquivo não seleciona o papel do processo. Em particular,
`presentation/ui/GameHud.cpp` pertence aos dois executáveis, não à biblioteca
gráfica, porque ainda acessa estado do jogo. Não mover isso implicitamente para
PristonEngine por estar dentro de `presentation/`.

The supported build uses CMake and its explicit source lists. The renderer is
Vulkan on Windows and Linux, with no DirectX graphics dependency.
Game producers call the engine-owned API in `render/bridge/GameRenderDevice`:
typed states, bounded projected vertex layouts and native CPU image operations.
There is no old DirectDraw surface/state emulation. Material file codes remain
unchanged at the asset-decoding boundary. See the detailed
[render contracts](../engine/render-device-and-states.md#native-render-contracts).

## Domínios e ownership

| Domínio pretendido | Implementação atual / entradas de navegação | Proprietário ou limite |
| --- | --- | --- |
| app | `app/WinMain.cpp`, `WorldPresentation.cpp`, `PresentationPacing.cpp` | Bootstrap, mensagens, passo de simulação, câmera e composição; globais compartilhadas declaradas em ApplicationFrameState.h |
| core | `core/CpuFeatures`, `core/diagnostics` (Log, GameLog) e `core/text` (ScriptTokens, STRCLASS) | Detecção/dispatch de CPU, diagnóstico e tokens de script em bytes; tipos e matemática ainda têm donos em platform/render/smLib3d |
| platform | `platform/{sdl,posix,linux,windows,macos,win32_compat}` | Janela, entrada, arquivos, threads e serviços nativos; compatibilidade Win32 POSIX ainda existe |
| assets/legacy | `smLib3d/LegacyBinaryReader.h`, `smRead3d.cpp`, `smObj3d.cpp`, `serialization/LegacyRecordData.cpp` | Layouts persistidos de largura fixa; separar codec de recurso em memória sem alterar formatos |
| assets/models e animation | `assets/models/{PatternCache,ModelPreload}.cpp` (smPATTERN), `render/scene/RenderMesh.cpp`, recursos ActorResources dos backends | Cache/vida útil do modelo, seleção, pose e paleta; shared_ptr de geometria não representa uma entidade |
| assets/textures | `assets/textures/ImageDecode.cpp`, TextureCache/UiTextureCache dos backends, `smLib3d/smTexture.cpp` | Pixels decodificados, cache GPU e ponte com materiais existentes |
| render/scene | `RenderSystem`, `SceneCommands`, `WorldFrameResources`, `ShadowFrameResources`, `ClipVolume`, `SkinnedBounds` | Captura imutável por frame, referências de geometria/textura, bounds e visibilidade |
| render/passes | `WorldPass`, `SceneReplayPass`, `DirectionalShadowPass`, `PresentationPass` | Execução ordenada e transições; não avançam o relógio do mundo |
| render/materials e resources | Headers de material/constantes, caches e helpers de recursos | Contratos de alpha, textura, blend e lifetime; parte da alocação ainda mora nos backends |
| render/settings | `GraphicsSettings` (registro de opções gráficas, presets, leitura/escrita no ptReg.rgx) | Única declaração das opções; a janela de opções (presentation/ui) e o app só leem e gravam por ela |
| render/ui | `UiDrawList`, `UiSprite`, `UiBitmapFont` | Lista de desenho de tela e fonte bitmap que o engine consome; os produtores ficam em presentation/ui |
| render/backends e shaders | Vulkan (`backends/vulkan`); `shaders/*.{vert,frag,glsl}` compilados para SPIR-V | Objetos GPU, uploads, draws, consultas e programas incorporados ao executável |
| presentation/ui | `GameHud`, `RenderDebugOverlay`; produtores em `presentation/ui/{login,help,party,text}` | HUD/labels/retratos; parte dos produtores ainda escreve estado de jogo e precisa ser auditada |
| presentation/effects | `presentation/effects`, `presentation/effects/Particle.cpp`, `presentation/effects/makeshadow.cpp` | Efeitos e composição, com duração/cadência autoradas; produtores Particle/makeshadow agora no mesmo domínio |
| presentation/audio | `presentation/audio/voice`, `Sound/`, `presentation/audio/effectsnd.cpp` | Recursos e apresentação de áudio; efeitos em presentation/audio, wrapper Sound ainda pendente |
| presentation/actors | `ActorRender.cpp`, `ActorEffects.cpp`; barras em `presentation/ui/ActorHud.cpp` | Métodos de apresentação de smCHAR; chamadas e efeitos sobre estado preservados |
| game/actors e world | `game/actors/{character,ActorLoading,ActorLifecycle,ActorEquipment,ActorMovement,ActorAnimation}.cpp`, `game/world/field.cpp`, `game/world/fields`, `app/playmain.cpp`, `game/world/playsub.cpp`, `game/world/action/ActionGame.cpp` | Entidades, mapa, relógio e simulação; possuem trechos de apresentação misturados |
| game/combat e skills | `game/combat/ActorAttack*.cpp`, `game/skills/shared/ActorSkill*.cpp`, `game/skills/monsters/MonsterSkillExecution.cpp`, `game/combat/Damage.cpp`, `game/skills/{SkillSub,sinSkill}`, `game/skills/tempskron` e `game/skills/morion`, `Server/Svr_Damge.cpp` | Regras preservadas; não reorganizar decisões durante otimização gráfica |
| game/items, quests, social | `game/items` (inclui `WorldItem.cpp` para scITEM), `game/quests`, `game/social/{clan,trade}`, Server/PartySever e trechos de netplay/OnSever | Regras/UI/despacho misturados; separar por ownership com mapa de símbolos |
| network/transport | `network/transport/smwsock.cpp`, `network/transport/AreaServer.cpp`, `platform/win32_compat/Winsock.cpp`, `WinInt` | Conexões, buffers e workers; epoll/IOCP ainda não entregues |
| network/protocol e dispatch | `network/protocol/Actor{PlayBuffers,PlaySend,InfoMessages}.cpp`, `network/dispatch/ActorPlayReceive.cpp`, `network/protocol/smPacket.h`, `network/dispatch/netplay.cpp`, `Server/OnSever.cpp` | Layout/opcodes e despacho no ponto existente; não deduzir cliente/servidor pelo diretório |
| persistence | `Server/database`, `persistence/characters/record.cpp`, `Server/gameSQL.cpp`, serialização | Repositórios, fila de persistência e formatos de registro |
| render/bridge | `render/bridge/{GameRenderDevice,RenderTypes}` | Native game draw contracts, CPU images/text and scene capture; graphics API handles stay in backends |
| compat/render | `GameFilterEffect` | Game-level filter flags and logical target tags; actual composition belongs to shader passes |

Os nomes com `legacy` nos codecs identificam formatos antigos ainda usados pelos
assets, não uma exigência de executar DirectX antigo. Novos módulos de aplicação
e apresentação usam nomes do seu domínio. Uma classe nova só deve ser introduzida
quando houver estado e vida útil próprios, sem embrulhar as mesmas globais.

## Arquivos grandes e próxima extração

| Arquivo | Linhas aproximadas | Fronteira a auditar antes de extrair |
| --- | ---: | --- |
| `Server/OnSever.cpp` | 36155 | Bootstrap/sessões/despacho/persistência/mundo; preservar sequência dos handlers |
| `game/actors/character.cpp` | 3503 após D7 | Main e armazenamento global; combate, skills e replicação já extraídos |
| `presentation/effects/HoEffect.cpp` | 13814 | Ownership dos efeitos, atualização e produtores de comandos gráficos |
| `network/dispatch/netplay.cpp` | 12569 | Enquadramento/despacho e handlers por domínio, mantendo opcodes e ordem |
| `game/items/sinInvenTory.cpp` | 10902 | Estado/regras do inventário versus desenho/entrada |
| `presentation/effects/AssaParticle.cpp` | 10126 | Emissores, simulação de partículas, recursos e submissão |
| `app/WinMain.cpp` | ~3960 após D4 | Mensagens/IME, bootstrap/encerramento e ciclo/câmera; composição já extraída |
| `render/bridge/GameRenderDevice.cpp` | see source index | CPU images/fonts, typed draw state, asset-to-scene preparation and frame ownership |

As definições fixas de mapas já estão separadas em `game/world/fields`, e os
handlers das oito classes, agrupados por tribo, em `game/skills/tempskron` e `game/skills/morion`. A D6 separa nove blocos de
atores/itens/apresentação sem alterar a interface smCHAR. A D7 separa também
combate, skills, mensagens e atualização de clãs. O estado de atores continua
compartilhado; modelos/monstros individuais vêm dos dados, sem cpp por nome.

A D8 retirou os 66 arquivos C++/headers da raiz de `src`, deixando ali apenas
`CMakeLists.txt` e `.gitignore`. O [mapa de movimentos](stage-d8-source-moves.json)
permite localizar qualquer caminho antigo. `fileread.cpp` ficou em `app/config`,
mas ainda reúne leitores de modelos/itens/NPCs: a mudança física não conclui essa
separação. `app/playmain.cpp` também conserva responsabilidades mistas.

`game/world/playsub.cpp` passou de 6.619 para 5.067 linhas na D8. Os pontos de
entrada extraídos estão em:

| Unidade | Responsabilidade / estado |
| --- | --- |
| `game/actors/progression/Experience.cpp` | Experiência, níveis, tabela e penalidade de morte; fórmulas intactas |
| `presentation/environment/Weather.cpp` | Materiais e desenho de chuva; cadência intacta |
| `presentation/ui/LoadingIndicator.cpp` | Superfície, quadro e abertura/fechamento do indicador |
| `assets/models/ModelRetirement.cpp` | Fila de descarte existente; execução síncrona preservada |
| `presentation/ui/maps/Minimap.cpp` | Texturas, dimensões, marcadores e interação do minimapa |
| `presentation/ui/drawing/TextureDrawing.cpp` | Primitivas texturizadas e estados usados por vários produtores |

As declarações públicas permanecem em `game/world/playsub.h` nesta etapa.
A D10 reduz playsub.cpp de 5.067 para 3.745 linhas e playmodel.h de 1.126
para 18 linhas. O header agora declara as dez tabelas cuja única definição está
em `game/actors/ActorModelCatalog.cpp`. Aparência está em `ActorAppearance.cpp`,
preload em `assets/models/ModelPreload.cpp`, codecs genéricos em
`serialization/ZeroRunCodec.{cpp,h}` e o decoder com efeitos sobre poções em
`persistence/characters/PotionRecordDecode.cpp`. playsub.h encaminha o contrato
do codec; o restante conserva validação de itens e eventos. ChatTextLayout.h
agora pertence a `presentation/ui/text`; a pasta vazia `src/ui` foi removida.

Antes de mexer em um símbolo: localizar chamadores com `rg`, conferir o target
no índice, ler os condicionais e identificar quem destrói os recursos. Para
renderização, seguir o fluxo no documento do pipeline antes de deduplicar draws.

Regeneração após configurar o build:

```sh
python3 tools/audit_source_inventory.py --compile-commands build/compile_commands.json \
  --output docs/architecture/source-map.json \
  --markdown-output docs/architecture/source-index.md
```
