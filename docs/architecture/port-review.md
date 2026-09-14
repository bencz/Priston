# Revisão do port e correção do escopo

O objetivo é portar o jogo original. A importação inicial de TestEngine excedeu esse escopo: trouxe controladores de física, personagem, animação e configuração que não deveriam assumir as regras do Priston. Compilar bibliotecas isoladas também não equivale a portar seus consumidores originais.

## Responsabilidades verificadas no código

| Responsabilidade | Implementação que deve continuar responsável | Correção aplicada |
|---|---|---|
| Movimento, queda e decisões de colisão do personagem | `shared/character.cpp`: `smCHAR::MoveAngle2`, `MoveAngle`, estado de queda e chamadas a `smSTAGE3D::CheckNextMove` | Removida a pasta importada `engine/Physics`. Mantidas as consultas geométricas corrigidas de smLib3d; não são uma segunda simulação de física. |
| Escolha de movimentos, transições e avanço da animação | `shared/character.cpp`: `ChangeMotion`, `SetMotionFromCode`, atualização de `smCHAR` | Removidos `NativeCharacter` e seu controlador. Matrizes, skinning e leitura corrigida de motions continuam na engine; a decisão de qual movimento executar continua no jogo. |
| Dados e amostragem do experimento SMD2/SMB2 | `engine/Assets` para formato; `tools/AssetPipeline/Animation.*` para amostragem experimental | `PristonAssetAnimation` só é dependência de ferramentas/testes. O renderer não depende dela nem de `PristonAssets`. Extensões continuam `.smd`/`.smb`, com versão no header. |
| Configuração do jogo | `shared/game/GameConfig.h`, extraído do `smCONFIG` original; leitura original em `fileread` | Removido `engine/Settings`. O renderer informa dimensões de viewport explicitamente, separadas do centro de projeção usado pelos retratos/UI. |
| Dia/noite e iluminação de jogo | `shared/playmain.cpp`: `NightDayTime`, `DarkLevel`, atualização do ambiente | Removido `SceneLighting` com o relógio próprio do experimento. |
| Geometria, materiais, leitores FILE32 e SIMD | `engine/smLib3d`, `engine/Core/CpuFeatures.*` | Uma única smLib3d. Retirada a cópia antiga de `shared/smLib3d`, incluindo renderer DirectDraw/DX7. |
| Renderização | `engine/Render/opengl`, `engine/Render/d3d` | Mantidos backends, recursos, shaders, batching e UI necessários. Removidos BakedScene, NativeCharacter, UiFont e seletores de backends experimentais ausentes. |
| Tipos de itens e estado de sessão | `shared/game/ItemTypes.h`; `server/game/PlayerSession.h` | Dados compartilhados não incluem o controlador de inventário do client. A sessão do servidor saiu de `smPacket.h` e não deve ser serializada como pacote. |
| Operações monetárias originais | `server/game/PlayerMoney.cpp`, extraído de `PartySever.cpp` | Nenhum endereço é colocado em campo de pacote para registrar texto de auditoria. Cálculos usam intermediário de 64 bits e armazenamento final de 32 bits com limites explícitos. |

Também foram removidos utilitários importados sem consumidores: EngineShim, o `nettype.h` duplicado, Directory e AtomicFile. `TestEngine` e o experimento `src/smtoase` não são dependências dos targets do port.

Não existem diretórios `legacy`. Os arquivos originais estão diretamente sob `client`, `server` e `shared`. O mapa `cmake/LegacySourceMap.json` conserva hashes de origem e identifica extrações, substituições e remoções; um caminho nulo identifica um renderer antigo retirado, não um arquivo perdido.

## Rede: interface única e implementação por plataforma

O fluxo compilado é:

```text
client/network/ClientNetwork  ou  server/network/ServerNetwork
    -> shared/network/GameNetwork     conexões e despacho no loop do jogo
    -> shared/network/ReceivedPacket  pacote decodificado com posse do buffer
    -> shared/smwsock                  framing, fila e protocolo comum
    -> platform/network/Network.h     TCP, escuta e espera de disponibilidade
    -> windows/Network.cpp            Winsock e WSAPoll
       ou posix/Network.cpp           descritores POSIX e poll
          + linux/SocketOptions.cpp  MSG_NOSIGNAL
          + macos/SocketOptions.cpp  SO_NOSIGPIPE
```

CMake seleciona a implementação. Nenhum header público de rede expõe `SOCKET`, `HANDLE`, `sockaddr`, mensagens de janela ou headers do sistema operacional. `smwsock.*` não tem ramificações de plataforma. Existe uma única definição de `smWINSOCK`.

`GameNetwork` possui as conexões e executa callbacks na thread de simulação. As tentativas assíncronas usam no máximo oito workers, exclusivamente para resolução/conexão; a conclusão volta ao `Pump`. O timeout de conexão não limita a resolução DNS. O encerramento aguarda workers pendentes e descarta suas conclusões. Pacotes completos recebidos antes do EOF são despachados antes da limpeza da sessão. A fila de carregamento do client possui cópias dos pacotes e mantém a identidade da conexão viva até descartá-los, sem reutilizar um endereço para outra sessão.

O transporte oferece I/O não bloqueante, fila de envio limitada a 1 MiB, pacotes de até 8 KiB, escritas parciais e detecção de sequências repetidas. O codec preserva os envelopes padrão inglês e negociado; `Send3` conserva seu XOR regional. Esse protocolo original não é criptografia moderna. O transporte suporta IPv6, mas a camada do jogo aceita IPv4 enquanto os pacotes e ACLs originais ainda usam endereços de 32 bits.

### Consumidores originais alterados e limite de validação

| Consumidor | Alteração no fonte |
|---|---|
| `client/Winmain.cpp` | Inicialização pelo adapter do client, `Pump` no loop e encerramento explícito. Removidos eventos WSA/SWM e contadores de reativação de leitura. |
| `server/OnSever.cpp` | Adapter próprio do servidor, escuta pela API comum, despacho no loop e uma única rota de limpeza da sessão. Conexões entre servidores têm conclusão na thread do jogo, sem a antiga thread de transporte. |
| `shared/netplay.cpp`, `character.cpp` | Recebem `ReceivedPacket`; decodificação deixa de ser duplicada no handler. A fila de carregamento tem capacidade de 64 pacotes e posse dos dados. |
| `shared/AreaServer.cpp` | Atualização pelo loop do client, conexão assíncrona e descarte de conclusões de mapas anteriores. Mapa recebido decodificado com campos de 32 bits, contagem e tamanho validados. |
| Heartbeats de área | A origem do pacote identifica a conexão; nenhum ponteiro vai em `EParam`. A resposta de 52 bytes mantém o formato Win32 e usa padding zerado em um buffer próprio. |

Os adapters de cada papel, o serviço, codec e leitores de mensagens são compilados e exercitados com TCP real. O teste dos adapters fornece doubles dos handlers originais para verificar roteamento, thread e limpeza; **não compila os handlers completos**. `Winmain`, `OnSever`, `netplay`, `character` e `AreaServer` ainda não são targets compilados, devido às demais dependências do host/jogo.

Continuam pendentes a validação por família de todos os pacotes antes dos casts originais, a migração dos workers de login/persistência que acessam conexões diretamente, a temporização e os serviços de arquivo. A API do serviço exige a thread de simulação; os workers antigos devem entregar resultados a ela antes de habilitar o servidor completo. A fila com posse do buffer não torna seguros os demais casts e acessos de tamanho variável.

### Diretórios de execução

`cmake/RuntimeDirectories.cmake` concentra o destino por papel: `bin/Client` e `bin/Server`, sem subpastas Debug/Release. O debugger de Visual Studio e os schemes de Xcode usam o mesmo diretório de trabalho. As ferramentas de assets já são geradas em `bin/Client` e a ferramenta de banco em `bin/Server`; o helper também deve ser usado pelos hosts quando forem compiláveis. Testes unitários ficam no build; testes com INX reais executam em `bin/Client` usando caminhos relativos. Não foram criados executáveis fictícios de client/server nem modificados os INIs/assets existentes.

## Verificação de 32/64 bits

O prefixo original de `sinbaram/sinItem.h`, até o controlador `cITEM`, foi compilado com MinGW i686, usando o alias original `DIRECTDRAWSURFACE = LPDIRECTDRAWSURFACE4` e packing padrão. Os valores emitidos pelo compilador foram:

| Contrato | Valor em bytes |
|---|---:|
| `sizeof(sITEMINFO)` | 532 |
| `sizeof(sITEM)` | 788 |
| `sITEM.lpItem` / `lpTempItem` / `sItemInfo` | 224 / 252 / 256 |
| `sITEMINFO.Durability` / `Damage` / `dwCreateTime` | 20 / 100 / 492 |

Asserts em `ItemTypes.h` verificam esses valores em GCC Linux x64 e MinGW Windows x64. Os dois slots de imagem têm IDs de 32 bits, com zero para imagem não carregada; os consumidores antigos de superfícies do inventário ainda precisam ser adaptados. Preservar o layout não comprova que esses consumidores já funcionam.

`smCHAR_INFO` ainda contém ponteiro e é embutido por leitores/escritores originais. `record.cpp` ainda tem aritmética de endereço estreitada para DWORD. Esses formatos continuam pendentes: é necessário definir registros de disco/rede e converter para o estado de runtime, não aumentar seus campos nem usar packing global. O relatório lexical atualizado é `legacy-64bit-audit.json`; ele registra candidatos, não certifica ausência de problemas.

## Validação e limite do resultado

- Linux x64: 12 testes passaram, com warnings tratados como erro no build; contratos de engine, assets, SQLite, rede TCP, despacho/adapters, mapa/heartbeat, desenho original da UI e operações monetárias.
- OpenGL 3.3 core: compilação de shaders, sombras, pós-processamento e leitura de pixels da UI, incluindo brilho aditivo.
- MinGW x64: build de engine, ferramentas, rede e D3D11. No Wine, testes de TCP, despacho/adapters, mapa/heartbeat e de shaders/UI DirectX com leitura de pixels passaram. O inspetor Windows também leu um INX original executando diretamente em `bin/Client`.
- Itens: layout original Win32 comparado com asserts nos dois compiladores x64.
- macOS: backend POSIX com implementação específica de supressão de SIGPIPE preparado, mas sem build/execução em hardware Apple nesta validação.

O resultado ainda não é um client jogável ou servidor completo. Faltam os hosts, parte dos consumidores de renderização, os contratos binários restantes e a ligação dos serviços originais ao banco. Os adapters SQLite/libpq existem; as chamadas SQL Server/DLL antigas em `server` ainda precisam ser substituídas nos fluxos de autenticação e persistência.
