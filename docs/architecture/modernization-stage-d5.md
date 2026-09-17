# D5 — Organização mecânica dos domínios do jogo

Branch: `modernization/stage-d5-game-domains`, baseada na D4 (`a10308f`).
Esta entrega continua a estrutura do [PLANO.MD](../../PLANO.MD). A numeração D5
identifica o incremento; não significa que todas as tarefas de sombras ou de
organização já terminaram. D4 e D5 foram aprovadas pelo usuário e integradas/publicadas na main
pelo merge `9c1aec0`.

## Estrutura entregue

Foram realocados 221 arquivos, sem diretórios de encaminhamento nos caminhos
antigos. `HoBaram`, `TJBOY` e `sinbaram` deixaram de ser domínios físicos.

| Conteúdo de origem | Destino |
| --- | --- |
| HoBaram: efeitos, partículas, controladores, scripts e matemática de efeitos | `presentation/effects/{controllers,script,math}` e raiz de effects |
| HoBaram: login, abertura, party, texto | `presentation/ui/{login,party,text}` |
| HoBaram: céu, animação, pets | `presentation/environment`, `assets/animation`, `game/actors/pets` |
| TJBOY: clãs e serviços | `game/social/clan`, `game/social/clan/services` |
| TJBOY: voz e vídeo | `presentation/audio/voice`, `presentation/media` |
| sinbaram: inicialização e agregadores | `app` |
| sinbaram: entidades, skills, itens, quests, trade, eventos, warps | `game/{actors,skills,items,quests,social/trade,world}` |
| sinbaram: efeitos, interface e ajuda | `presentation/effects`, `presentation/ui`, `presentation/ui/help` |
| character.cpp/h, field.cpp/h, SkillSub.cpp/h | `game/actors`, `game/world`, `game/skills` |

O [manifesto de movimentos](stage-d5-source-moves.json) contém cada caminho de
origem/destino e hashes do checkpoint anterior às extrações. Includes locais,
listas explícitas CMake e consumidores foram atualizados. Arquivos mistos de UI
e regras continuam mistos internamente: a localização física não demonstra que
essa separação já foi realizada. Voz continua opcional e desabilitada no build
validado. Sete includes não resolvidos já existiam em variantes inativas; estão
identificados no manifesto e não foram substituídos por arquivos fictícios.

A exclusão de `src/smtoase` feita pelo usuário está incorporada. O experimento
não participava dos targets ativos. Foram removidas 22 pastas vazias da árvore
de fontes, inclusive as antigas origens e o esqueleto vazio de `src/engine`.

## Decomposição dos arquivos

- `game/world/fields`: 45 pares `.cpp/.h`, um por mapa fixo, com nomes derivados
  dos assets existentes. `InitField` continua zerando o mesmo array, atribuindo
  os mesmos IDs e chamando as configurações na ordem original. `cnt` é passado
  por referência, preservando suas atribuições. O mapa personalizado, a contagem
  final e o remapeamento de servidor permanecem em `game/world/field.cpp`.
  A ordem é importante: `AddGate` também escreve no mapa de destino.
- `game/skills/classes`: oito pares para Mechanician, Fighter, Pikeman, Archer,
  Knight, Atalanta, Priestess e Magician. Foram extraídas 128 entradas de skills
  e `F_ZenithFromServer(int)`, mantendo nomes, assinaturas e corpos. Estado e
  auxiliares compartilhados permanecem em `handlers`; os headers originais
  incluem as declarações das classes e mantêm as tabelas existentes.
- `assets/models/PatternCache.cpp`: métodos de `smPATTERN` extraídos de
  `character.cpp`. As instâncias globais continuam na unidade original, na mesma
  ordem. Não houve mudança de ownership, algoritmo de cache ou formato do modelo.

Monstros/NPCs individuais são descritos por dados e usam `smCHAR`; não foi criada
uma classe C++ artificial por nome de entidade. `character.cpp` ainda contém
ciclo de vida, movimento, animação, combate e desenho; sua decomposição adicional
continua pendente. As oito classes de skills são fronteiras reais já presentes
nas declarações, não novas regras ou hierarquias de gameplay.

O [manifesto de extrações](stage-d5-source-extractions.json) identifica os 175
blocos, seus hashes, mapa ou símbolo e destino. Todos preservam os bytes do bloco
original. Além disso, os auxiliares restantes de skills foram comparados com o
original após retirar as funções extraídas; 256 arquivos movidos/consumidores
permanecem idênticos exceto pelos caminhos de include. Nenhum asset, texto de
monstro/NPC, shader ou código de TestEngine foi alterado.

## Validação

- Cliente e servidor Linux Release compilam e fazem link.
- A auditoria do compile database preserva todos os targets e definições `-D`
  anteriores. As 54 unidades adicionais têm os mesmos dois papéis e flags dos
  arquivos de origem; `_W_SERVER` não foi separado por pasta.
- Comparação executável de `InitField` antes/depois: sete cenários idênticos.
  A sonda usa a função real, normaliza ponteiros de portais em índices e nomes
  de objetos em conteúdo, e compara todos os 256 registros, além de `FieldCount`
  e `CustomField`. Cobre padrão, extensão compartilhada e mapas personalizados
  dungeon/ice/forest com objetos estáticos e animados. Hashes de evidência abaixo
  são específicos desse build GNU/Linux x64, não formatos de arquivo.
- Suíte CTest: 42/42 no OpenGL offscreen por software.
- MinGW x64: validação sintática de 58 unidades (54 novas + quatro fontes
  de origem), nos papéis cliente e servidor. Não equivale a link/execução nativa
  do cliente Windows, nem cobre as opções regionais/voz desabilitadas.

| Cenário | FieldCount / CustomField | Hash antes = depois |
| --- | --- | --- |
| Padrão / nome personalizado vazio | 45 / 0 | `c6ae95887dd00b56` |
| Padrão com extensão compartilhada | 45 / 0 | `4b0c56073455fa37` |
| Personalizado dungeon | 46 / 45 | `96255b9db3e76180` |
| Personalizado ice | 46 / 45 | `77196472834ca710` |
| Personalizado forest | 46 / 45 | `e8c8149df0c63e31` |
| Personalizado forest com extensão compartilhada | 46 / 45 | `9be936776dc51e5c` |

Os avisos existentes de arrays/const-correctness continuam pendentes de revisão
separada. Não se atribui ganho de FPS a esta mudança mecânica. Para aprovação em
jogo, conferir login/HUD, transição entre mapas, portais, uso de skills e
carregamento de personagens/equipamentos. Não foram usados subagentes.

## Próximas fronteiras

1. Separar recursos/animação/apresentação restantes de `game/actors/character.cpp`,
   mantendo estado e ordem de inicialização.
2. Dividir tabelas/descrições/dispatch de skills sem modificar índices ou efeitos.
3. Separar os blocos restantes de bootstrap/mensagens/câmera em `app/WinMain.cpp`.
4. Continuar inventário de `playmain`, `playsub`, rede, persistência e arquivos
   mistos de inventário/clãs antes de extrair seus blocos.

O mapa atual é [code-map.md](code-map.md); a lista física regenerada é
[source-index.md](source-index.md). Os documentos de D4 e anteriores são
registros das respectivas entregas, com caminhos de seus checkpoints.
