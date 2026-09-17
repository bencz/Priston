# D8 — Organização da raiz e responsabilidades de playsub

Branch: `modernization/stage-d8-root-domains`.
Base: D7 aprovada, integrada e publicada na main pelo merge `5b27eec`.
Escopo: organização mecânica, preservando C++17, regras, formatos, ordem das
chamadas e participação de cliente/servidor. Não há otimização de FPS neste lote.

## Movimentos por domínio

Os 66 arquivos C++/headers que estavam diretamente em `src` foram realocados.
Na raiz ficaram apenas `CMakeLists.txt` e `.gitignore`. O
[manifesto](stage-d8-source-moves.json) registra todos os caminhos e hashes de
137 arquivos movidos ou consumidores de includes. A ordem da lista CMake foi
mantida; os seis novos módulos foram adicionados explicitamente aos dois papéis.

| Destino | Origem / responsabilidade |
| --- | --- |
| `app`, `app/config` | playmain, timer, fileread e NetType |
| `core/text` | STRCLASS |
| `platform/input`, `security`, `settings`, `windows/diagnostics` | IME, proteções, armazenamento de configuração e minidump |
| `assets/models` | checkname; descarte de modelos extraído |
| `game/actors`, `actors/progression` | playmodel e tabela de níveis; cálculo de experiência extraído |
| `game/combat`, `items`, `quests`, `social/chat` | Damage, ItemForm, sinHaQuest e CurseFilter |
| `game/world`, `world/action` | playsub e ActionGame |
| `network/transport`, `protocol`, `dispatch` | smwsock/AreaServer, smPacket e netplay |
| `persistence/characters` | record |
| `presentation/camera`, `environment`, `effects`, `audio` | CAutoCamera, pbackground, Particle/makeshadow e effectsnd |
| `presentation/ui/{drawing,text,maps,events}` | Drawsub, fontes/textos, FullZoomMap e BellatraFontEffect |
| `compat/media` | avictrl; continua fora do build ativo |

`fileread` continua misturando configurações, modelos e definições de itens/NPCs.
`playmain` conserva simulação e apresentação. A localização não transforma esses
arquivos em módulos desacoplados. Código opcional/proprietário que já dependia de
headers ausentes permanece desabilitado; a lista lexical de includes não resolvidos
inclui também headers do sistema, não apenas SDKs ausentes.

## Extrações

`game/world/playsub.cpp` passou de 6.619 para 5.067 linhas: 1.553 linhas foram
extraídas e um include padrão foi explicitado. O
[manifesto de extrações](stage-d8-source-extractions.json) registra offsets,
linhas, hashes e símbolos de seis blocos, com 38 definições de funções
(37 nomes distintos, incluindo uma sobrecarga de DrawFieldMap).

| Unidade | Responsabilidade / proprietário |
| --- | --- |
| `game/actors/progression/Experience.cpp` | Tabela de níveis, XP, XOR e penalidade de morte; fórmulas e checksum intactos |
| `presentation/environment/Weather.cpp` | RainMaterial, inicialização e desenho do clima |
| `presentation/ui/LoadingIndicator.cpp` | Superfície do indicador, estado/quadro e abertura/fechamento |
| `assets/models/ModelRetirement.cpp` | Fila, índices e descarte de smDPAT; thread comentada continua desativada |
| `presentation/ui/maps/Minimap.cpp` | Texturas, limites, marcadores e controles do minimapa |
| `presentation/ui/drawing/TextureDrawing.cpp` | Estados e primitivas texturizadas compartilhadas |

Globais extraídas têm inicialização trivial por constantes/zero. As alocações,
liberações e chamadas continuam nas funções originais; nenhuma instância foi
copiada. O restante do estado e a definição das tabelas de `playmodel.h`
continuam na unidade original. Esse header contém definições e não deve ser
incluído em outros arquivos. Ficou diretamente em `game/actors`, evitando uma
pasta `appearance` com um único arquivo.

As declarações públicas continuam em `playsub.h`. Os novos cpp preservam o
contexto de includes, sem uma limpeza simultânea das dependências transitivas.
Próximas extrações devem separar aparência, validação de itens e codecs, e só
então revisar seus contratos e headers. Nenhuma pasta vazia foi criada ou mantida.

## Verificação e limites

- Os 137 registros de movimento/includes preservam os bytes fora dos caminhos
  de includes. Os seis blocos extraídos preservam os bytes integralmente; o
  restante preserva os bytes após descontar as extrações e o include `<cstring>`.
- As 38 definições têm corpos idênticos após pré-processamento Linux para
  cliente e servidor, incluindo condicionais ativos e expansão de macros.
- O compile database preserva todos os targets e definições anteriores. As seis
  unidades novas têm exatamente os papéis/definições de playsub nos dois executáveis.
- Cliente e servidor Linux Release compilam e fazem link.
- 42/42 CTest passaram com OpenGL offscreen por software, incluindo 18 testes GPU.
- 62/62 verificações sintáticas MinGW x64 passaram: 25 unidades ativas realocadas
  e seis novas, nos dois papéis com D3D11. Essa checagem revelou o include
  `<cstring>` ausente em playsub; o erro foi reproduzido na versão anterior à
  extração e a dependência foi explicitada. Não equivale a link/execução Windows.
- Inventário regenerado: 836 fontes/headers/shaders; 299 unidades presentes no
  build Linux configurado, 34 ausentes, 478 headers e 25 shaders.

Os hashes `sha256_after` do manifesto de movimentos registram o ponto após
realocação/includes e antes da extração; os hashes finais estão no inventário.
Não houve alterações de algoritmos, shaders, assets, TestEngine ou traduções.
As variantes regionais e SDKs opcionais desabilitados não foram todas compiladas.

Validação em jogo ainda pendente: carregamento/troca de mapa, minimapa e seus
marcadores/zoom, clima e progressão de XP. As equivalências estruturais não
substituem essa cobertura visual/interativa.
