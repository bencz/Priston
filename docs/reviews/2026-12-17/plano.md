# Plano de melhorias — 2026-12-17

Consolida sete análises só de leitura feitas sobre o HEAD `f955eb8`: os commits do Etervale desde 2026-11-26 (GPU e
CPU), uma auditoria do renderizador Vulkan, uma auditoria de CPU do cliente e do servidor, os três bugs altos
conhecidos, os warnings do build Release do Visual Studio 2026 e um censo do que está pendente nos docs, notas e
código. Nada foi medido no Priston: todo ganho citado é estimativa tirada do código ou medição do Etervale na mesma
GTX 1050 Ti. Cada item começa por medir.

Regras que valem para todo o plano: as regras de jogo, fórmulas, tempos, a ordem dos sorteios de `rand()` e a
ordem por slot no servidor não mudam; formatos, protocolo e estruturas mudam livremente e os dados de usuário podem
ser apagados (ninguém joga o jogo); a validação é só no Windows enquanto o WSL estiver fora de uso.

Esforço: P até 1 dia, M 2 a 5 dias, G mais de uma semana.

## Andamento

Itens concluídos, com o commit que os fez. A coluna de cada tabela abaixo marca o item com **feito** e o commit.
Validação só no Windows enquanto o WSL estiver fora de uso.

| Item | Commit | Resumo |
|---|---|---|
| D1, D2, D3 | — | Decididos pelo dono em 2026-12-17: D1 sim; D2 sim se funcionar com vários jogadores online; D3 sim |
| B1 | `05d7ca2` | Só o servidor concede administração; o `hotuk.ini` não liga mais o debug |
| B3 | `39e2e69` | Handler OpenLive removido (código `720417`, IPs de admin e desligamento do servidor) |
| B4 | `39e2e69` | Fragmento de registro envia o cabeçalho real (20 bytes) e o receptor recusa fragmento curto |
| B5 | `39e2e69` | `CurseFilter` removido; `/couple` com `"%s"`; `GetConfigWord` limitado ao destino; corte DBCS do chat; `MonitorProc` com `LRESULT`; bloco `FD_SETSIZE` removido |
| Q1 | `c106e17` | `Sleep(600)` depois do logo removido |
| Q2 | `c106e17` | Índice de nomes por diretório (`FoldedEntries`) no lugar de listar a pasta a cada nome ausente |
| Q7 | `c106e17` | `TCP_NODELAY` em todo socket aceito e conectado |
| Q3 | `6535f2f` | Materiais do Assa carregam só as próprias texturas; o registro vale enquanto o grupo de materiais for o mesmo (Serial) |
| Q5 | `c7eac28` | A seleção de personagem carrega no primeiro Init do login, não antes da abertura |
| Q6 | — | Descartado: o dono não precisa do ícone de carregamento; nenhum cliente de referência tem o loadimg.bmp |
| B2 | `5dbc0b7` | Vazamento do tom do Shield Strike/Soul Sucker para todos os atores seguintes corrigido (causa provável dos personagens vermelhos; confirmar no jogo) |
| B6 | `a73300e` | Buffer zerado depois do tamanho do pacote e campos de texto terminados antes do dispatch (no lugar da tabela de recusa por opcode, que arriscaria tráfego legítimo) |
| B8 | `ffb7099` | Ataque em área contra jogadores só atinge quem está dentro da área (mesmo raio que o PvE usa nos monstros) |
| F1, F2 | `365fb20` | smCHAR_INFO sem ponteiro (MonsterDefinition no slot original); o save grava a struct inteira com layout fixado por static_assert e sem o fallback do layout nativo; conversor de versão 160 removido |
| F5 | `365fb20` | Save do personagem por WriteFileAtomically |
| F3 | `bbb4812` | Alças de imagem do sITEM zeradas ao sair e ao chegar (troca, armazém, crafting, loja); DecodeCompress sempre limitado ao destino |
| B9 | `a44f06e` | lpStgArea vira índice StgArea; _SOD_RESULT com PlayerSlot; Buff em bytes |
| F4 | `a44f06e` | BlessCastle.dat gravado com os ponteiros nulos, de forma atômica |
| B10 | `39e2e69` | Corte DBCS do chat com o byte sem sinal (junto do B5) |
| F6 | — | Descartado: nenhum formato em disco mudou de layout (o índice ocupa o slot original do ponteiro), então os saves continuam válidos |
| B7 | `a72d387` | Recompensa de quest entregue uma vez por personagem (QuestRewardLog no save, gravado pelo servidor) |
| B11 | `807ed1e` | Conserto cobrado pelo servidor (Payment::Repair, preço e durabilidade conferidos contra a definição) |
| Q4 | `5e6dea8` | INI de efeitos e scripts de partícula lidos uma vez por processo; a segunda InitEffect só refaz as texturas |
| Q8 | `27a6023` | Índice código→definições (40 laços), itens no chão e prazos de Elite/Talaria só quando vencem; Tier 5 segue por tick (regra da arena) |
| Q9 | `ffe7533` | Céu: sol/espaço/deck só onde aparecem, nuvens em 4 leituras; mundo 12,9→11,1 ms (200%) |
| Q10 | `8c5bdc2` | TAA: 0,08 até 0,5 px, 0,35 a 3 px; bordas no pan de caminhada 1,40→1,14× da referência |
| Q11 | `fe6182e` | Sombra de lâmpada por textureGather e nível c^1.4 por luz na CPU; mundo à noite 12,8→12,3 ms (200%) |
| Q12 | `5ced86e` | Programa por passe (filtro 14, motion blur 5, DOF 6); pós 19,2→18,5 ms (200%), imagem idêntica |
| Q13 | `0f825fe` | meshopt_optimizeVertexCache em lotes opacos e níveis de LOD (ACMR 3,0→0,64 na grade de teste) |
| Q14 | `e86c624` | Esfera de visibilidade por sequência de partículas em Draw (ganho de CPU não medido: nenhum benchmark desenha esses emissores) |
| Q15 | `c6618df` | Placas e balões em cache (UiTextLabel); 50 placas 1,4→0,5 ms de CPU, pixels idênticos; fase 3 completa |
| M1 (parcial) | `70bcbe7` | Crowd benchmark até 600 atores (41 ms de CPU por quadro ao meio-dia); stats por passe e HUD pendentes |
| M2 | `bddefc2` | Linha do tempo de inicialização e entrada no mundo no game.log (Utils_LogTimeline) |
| M3 | `434a95c` | Tempos do tick do servidor no game.log a cada 60 s (atraso, tick, srAutoPlayMain, srAutoTransPlay, RecvMessage; p50/p95/p99/máx) |
| M4 | `621e050` | cpuScope EvaluateModels e GetNodeTransform; fase 0 concluída exceto stats por passe e HUD do M1 |
| R1 | `3bdb760` | Paletas do quadro enviadas uma vez antes da gravação paralela, mat3x4, normais pelo cofator, sem mutex/cache de 128; 600 atores: submissão 46→22 ms de CPU |
| R2 | `bf04ea6` | Casters do sol fora da vista da câmera (varrida pela luz) pulados; falha aberta com probe local/ray scene; 987→879 draws, imagem idêntica |
| R3 | — | Descartado: medido sem ganho aqui: com 600 atores ao meio-dia a cascata 0 fica em 3,44 ms e a 1 em 1,769→1,762 ms (três rodadas alternadas, 100% e 200%); o culling aplicava (culling da face errada mudava 2.395 pixels) e a imagem ficava idêntica, mas a rasterização das sombras dos personagens não pesa neste motor; revertido |
| R4 | `2ff2797` | Snapshots compartilham a cópia dos lotes da geração (os estados seguem capturados a cada quadro); submissão −0,13 ms com 30 atores |
| R5 | `70441c6` | Imagem marcada pronta para amostragem (sampled_) pula a checagem por mip/camada: 0,42→0,20 ms somados entre threads; contador imageBarriers no F9/CSV |
| R6 | `2f40086` | Cascatas por qualidade: Low 1536/1536/1024, High 2048/2048/1024, Ultra 3072/3072/1536; padrão −0,64 ms GPU a 200% (sombras 1,16→0,57 ms) |
| R7 | `759d6f1` | StagePbrCoreFragment (80 vs 128 registradores) quando o material não usa parallax/camadas e o SSR não o alcança; village-2.glb: mundo 18,19→15,84 ms (200%) |
| R8 | `fa13427` | Cobertura 2D, saída antes do ruído de forma e marcha a no máximo 60 Hz: nuvens medium 1,07→0,28 ms e high 1,99→0,53 ms a ~147 FPS (0,86/1,59 ms a ≤60 FPS); histórico 97% com menos passos poupava 0,13 ms mas afinava as nuvens: não adotado |
| R9 | `3262157` | Clamp de 7 taps: volumétrico 1,37→1,23 ms de dia e 1,54→1,41 ms à noite (200%), imagem igual; corte da marcha pela profundidade do tile medido e não adotado (economia máxima 0,11 ms, máximo do tile custava 0,47 ms) |
| R10 | `38e2822` | Reconstrução pelas colunas da inversa sem os termos nulos (exata) e filtro separável: AO 3,32→3,08 ms (200%); profundidade em meia resolução medida e não adotada (+0,2 ms) |
| R11 | `bcc88d5` | Chamada de draw compara/reassocia só o bloco por draw depois do primeiro (view e luzes clusterizadas ficam); static_asserts dos campos por lote; submissão −0,14 ms (30 atores) e −0,21 ms (300) |
| R12 | — | Descartado: Descartado: medido sem ganho: com layout comum por família as trocas de layout caíram de 479 para 16 por quadro e as escritas de descritores de 3.204 para 2.638, mas o push seguiu em 0,66 ms e a submissão não mudou (30 e 300 atores, três rodadas); revertido |
| R13 | `303d01d` | Cache de clusters chaveado pela revisão da lista (0,46→0,19 ms de CPU dos workers com 300 atores à noite); snapshots compartilham uma cópia das luzes por quadro; submissão à noite 13,80→13,54 ms |
| R14 | — | Descartado: Descartado: a meta já está atingida: os programas outdoor medem 56 (Low e High) e 64 (Ultra) registradores, completos e de dois estágios (DevShaderStatistics, GTX 1050 Ti); as escalas por cascata da CPU poupariam só dois length() por cascata |
| R15 | `2abc77c` | Receitas dos pipelines criados (cache/vulkan-pipelines.list) compiladas em job ao criar cada programa; pipeline criado fora do lock do device; 1º quadro do benchmark: 30 pipelines (7 ms quente, 27 ms frio) → 0 no caminho do draw |
| R16 | `5f81768` | Filtro da sonda um nível por quadro (pico 0,30→0,14 ms, média 0,079→0,043 ms); cadência por tempo medida e não adotada (fase da sonda seguiria o relógio, ganho ~0,03 ms); exposição mantida: o nível 0 do bloom já está somado quando a exposição mede, e nenhuma instabilidade medida pedia outro passe |
| R17 | `dbf630e` | InstancePoseHistory persistente por instância; paletas do quadro em vetor ordenado; chave dos clusters em buffer por thread; barreiras em vetor do contexto: 268→64 e 1703→74 alocações por quadro; submissão à noite −0,14 ms (30) e −0,25 ms (300); lock no cache de clusters (corrida entre contextos) |
| R18 | `80eb260` | Composites do DOF e do volumétrico por blend no próprio alvo (sem alvo de tela cheia): DOF 3,33→2,85 ms, volumétrico 1,24→1,22 ms (200%); bloom em B10G11R11 1,39→1,24 ms; o quarter do BrightContrast fica em RGBA16F |
| R19 | — | Descartado: Descartado: medido sem ganho: o envio antecipado depois do CompleteWorld (segundo command buffer por quadro) não mudou o quadro com 600 atores (21,9 ms, CPU 20 e GPU 21) nem a latência início do quadro → GPU pronta (12,2 vs 12,1 ms com 30 atores; 43,1 vs 43,5 ms com 600), porque quase nada é gravado depois do CompleteWorld; a aquisição tardia exige reestruturar o início do quadro (o back buffer é limpo no BeginFrame) e ficaria limitada à espera da aquisição (≤1,3 ms do waitMs); revertido |
| R20 | `bd7ba41` | render-pipeline.md: sombras locais (4 emissores, faces por chave), RenderScale, lista de luzes em clusters, tiles do volumétrico (17 px a 1080p); fase 4 concluída |
| A1 | `7cd01e7` | Pose::EvaluateNodeWorld (cadeia do nó, mesmos bits que a pose inteira, 2.180 nós comparados); GetNodeTransform sem SocketPose: 12-13 µs → 1,2-1,5 µs por consulta |
| A2 | `37e36a4` | Cabeça no esqueleto do corpo adota a avaliação do corpo (Pose::SameEvaluation decidido em SetModels, AdoptEvaluation 0,45 µs contra 13 µs); a terceira pose da arma saiu com o A1 |
| A3 | `b7d352f` | Inversas da pele sob demanda (só o Skin da CPU as lê) e cursor de segmento com To() em cache por trilha: avaliação 13,4→6,4 µs, mesmos bits; chaves planas não feitas (o restante da amostragem é pequeno) |
| A4 | `e0d6eea` | Pose::Revision; EvaluateModels não reavalia entradas iguais e mantém a amostragem por intervalo (30/15 Hz por distância/fora da tela, só a raiz acompanha); paleta, limites e revisão por instância no recurso compartilhado (pose inalterada 0,2 µs contra 4,4 µs) |
| A5 | `c6f6dae` | EvaluateShownActors em DrawPat3D: ângulo e intervalo em série, poses em ParallelFor, Draw encontra a pose mostrada; 300 atores 2,35→0,57 ms; desenho, RendPoint/RendRect2D e mãos em série |
| A6 | `5628d7e` | Sequências de blend aditivo/multiplicativo sem escrita de profundidade desenham uma vez por estado (DrawCommutativeRun); 1000 sprites 788→6 draws, gravação 3,3→2,3 ms; alpha mantém a ordem |
| A7 | `1372d50` | Script Lua roda uma vez, chamadas Lua* gravadas e reproduzidas nos disparos seguintes sem ler/compilar (0,15→0,01 ms; 4,9 ms a frio) |
| A8 | `218a1a2` | Índice nome→script (2,7→0,11 µs) e TraceRing no lugar de std::list (1000 trilhas 31,5→3,6 µs/quadro); compilação única medida (11,7 µs, pior 44 µs) e não feita, os picos de 1-5 ms são leituras de textura (L6) |
| A9 | `2750bf2` | UiDrawList com um vetor de vértices e fusão de comandos de mesmo estado (2000 quads 1,13→0,95 ms); caixas de info de item/skill em 9 quads com borda inteira repetida (dsDrawTexBox), mesmos pixels |
| A10 | `e125bbf` | Chat em UiTextLabel por linha (12 linhas 0,8-1,3→0,1 ms/quadro); sessão de DC vazia 2,8→1,2 µs (limpeza na liberação, bounds sem rearmar, sem GdiFlush); cAssaEffectEnd limita as varreduras do pool (vazio 3,9 µs→0); Shield Strike emitido no tick (EmitTickEffects) |
| A11 | `7bde007` | ActorFlag mantém bitmap de ocupação (ActorSlots), 32 laços pelos slots ocupados (varredura fria 9,3→4,1 µs com 200 atores), cache serial→slot verificado (0,36→0,004 µs), PlayBuff/srTransBuff em ActorBuffer (smCHAR 22,8→9,5 KB) |
| A12 | `3ef93a2` | PacePresentation dorme até 1 ms antes do prazo e gira o resto (kSpinMargin): desvio 0,22-0,32→0,001-0,002 ms a 60/120/144 FPS |
| L1 | `53a01ff` | PristonColor preparada em jobs pelo AssetTexturePreparation com cadeia RGBA8 em cache/textures (DDS RGBA8); 9 texturas 7 ms→0,3 ms na thread chamadora |
| L2 | `396fd69` | PatternCache: carga fora do mutex com builds em andamento compartilhados, PreloadCharacterModel em job; FieldModels aprende os modelos de cada campo e pré-carrega ao carregar o estágio (Acero 6-147 ms→0,02 ms); LRU de aposentados com orçamento de 256 MB no lugar do anel de 33 |
| L3 | `81301a2` | LoadOften* como pré-cargas em jobs desde a abertura (decodificação INI thread_local, INX gravado atômico); 32 armaduras 2,3-2,6 s→0,7 s; cache de modelos mantido entre modos |
| L4 | `8d4418a` | estágio vizinho construído em job (LoadStage + props) e publicado na thread do jogo quando as texturas estão residentes; pedido 0,15–0,43 ms contra 9,7 ms síncronos no estágio de teste |
| L5 | `11b4e6a` | sons decodificados uma vez em job (int16/float canônico), mixer só das vozes ativas (32 vozes 0,39→0,11 ms), sons mudos saem antes da busca, BGM por streaming (abrir 24–31→0,2–0,3 ms) |
| L6 | `42082a1` | ReadTextures só dos slots enfileirados desde a última leitura (fila no registro, refeita no restore/novo renderer); bomba de mensagens reentrante e a fila de recepção adiada do netplay removidas |
| X1 | `05ea5d9` | tabela de kernels por backend escolhida pela CPU em execução (sem #if de conjunto de instruções); AVX2/AVX-512 detectados; produtos de matriz e conversões iguais ao escalar bit a bit (produto double 13,1→3,4 ns) |
| X2 | `05ea5d9` | tabela de kernels por backend escolhida pela CPU em execução (sem #if de conjunto de instruções); AVX2/AVX-512 detectados; produtos de matriz e conversões iguais ao escalar bit a bit (produto double 13,1→3,4 ns) |
| X3 | `05ea5d9` | tabela de kernels por backend escolhida pela CPU em execução (sem #if de conjunto de instruções); AVX2/AVX-512 detectados; produtos de matriz e conversões iguais ao escalar bit a bit (produto double 13,1→3,4 ns) |
| X9 | `3ea6648` | paleta (double→float com checagem de faixa) e limites da pele pelos kernels; entrada da paleta 13,3→4,2 ns, caixa de osso 18,2→11,1 ns |
| X10 | `d5a86e3` | culling de todos os lotes do passe de uma vez, uma caixa por faixa (AVX-512 16, cauda por máscara): 5,2→0,73 ns por caixa; mesmos 2.741 lotes e 3.539 faixas de sombra |
| X7 | `c085ac1` | chaves de rotação normalizadas uma vez por modelo (as chaves planas do A3): slerp 106→53 ns, mesmos bits; hypot/acos/sin ficam escalares por não terem forma vetorial de mesmo arredondamento (regra de jogo) |
| X12 | `fa6f772` | conversão das linhas da DIB de texto e extremidades da tinta num kernel: 0,79→0,13 ns por pixel (AVX-512), texto do login conferido |
| L7 | `3b56607` | orçamento de upload = 12% do intervalo médio entre quadros (0,5–4 ms; 2 ms a 60 FPS, 0,83 a 144) e no máximo 16 placas novas rasterizadas por quadro |
| L8 | `dce4b40` | decodificação BMP/TGA por formato por linha, paleta em tabela RGBA, mips de asset com tabela de 256 doubles; decode 613→449 ms, mips clássicos 389→142, de asset 1.169→448 (teste texture-decode com hashes) |
| X4 | `dce4b40` | kernels bgrToRgba, bgraToRgba (SSE4.1/AVX2/AVX-512/NEON) e averageRgbaQuads (SSE2/AVX2/AVX-512/NEON), idênticos byte a byte; corrigido o zero negativo nos produtos somados a partir de zero |
| S1 | `3dce0bc` | 70 varreduras e os dois anéis de difusão pelos slots ocupados (bitmaps de jogadores e monstros, lpsmSock rastreado); teste server-tick com hash do estado; difusão 66,6→27,0 Mciclos, busca de alvo 45,7→42,4 |
| S3 | `2bffac5` | serial→slot de monstro verificado contra Flag e serial (3,3–4,9→0,87 µs com 768 monstros, um quarto ausente); slot livre de menor índice pelo NextFree (S1); jogadores por serial/nome ficam na varredura (0,68 µs com 300; seriais podem repetir na reconexão) |
| S4 | `ddfb087` | 24 logs e as gravações da caixa postal pela FileWriteQueue (uma thread, em ordem; leitores esperam o arquivo); 75→0,5 µs por linha na thread do jogo |
| S5 | `0059b42` | tick no laço principal com timer de alta resolução (um por despertar, mesma cadência de 71,4/s); atraso médio 54→0,46 ms, p95 104→0,71 ms; falta a conferência do D2 com vários jogadores online |
| S6 | `9013696` | fila de saída por socket com coalescência (2.400 pacotes em ~340 envios), fila de recepção drenada pela janela no lugar do SendMessage por pacote, sem SWM_SENDSUCCESS; workers com sinal que não perde despertar; testes transport-server/client; login e entrada no mundo ao vivo |
| S8 | `fe34db3` | conta inexistente verificada contra hash que nenhuma senha casa e respondida como senha errada (-2, "Incorrect ID or password"); bloqueados só após a senha certa; workers de login = metade dos núcleos (2 a 16), 9 logins em ~330 ms em vez de 1,26 s; teste login-verification |
| S9 | `1f668de` | registrado em server-game-loop.md: a ordem dos sorteios do rand() é regra congelada (server-tick a confere), o MSVC guarda o estado do rand() por thread e o passo de IA custa ~0,6 Mcycles por tick; só trabalho sem sorteio sai da thread principal |
| W9 | `e815321` | preset windows-vulkan com Visual Studio 18 2026; docs passam -G só para o VS 2022 |
| W8 | `778854d` | testes de gameplay ligados nos presets windows-vulkan/linux-vulkan; testes com fixture sempre registrados com REQUIRED_FILES (sem fixture: Not Run = falha) e os de Python via PRISTON_TEST_PYTHON; teste test-registration; drops.py lê as 11 entradas com comentário |
| W2 | `c2fdb80` | códigos em Sell*ItemCode (DWORD) e definições em Sell*Item (sDEF_ITEMINFO*); sem C4312; shop-purchases liga duas vezes |
| W1 | `8a6d8c4` | 477 nomes do catálogo em inglês (390 do *Name, 87 traduzidos), 24 arquivos CP949 sem BOM, comentários ASCII nos UTF-8, /source-charset:.949 /execution-charset:.949, teste source-encoding, hash único; avisos únicos 2.396 → 197 |
| W3 | `3179673` | C4267 com lstrlen/casts (74), C4244/C4838/C4018 com casts, 20 locais sem uso removidos, stricmp→_stricmp (46); sobram só os avisos de Winsock (W4); FD_SETSIZE já não existia |
| W4 | `99b9e25` | ParseIPv4/FormatIPv4/ResolveIPv4 (inet_pton/inet_ntop/getaddrinfo) em platform/Network.h para Windows e POSIX, buffers por thread, WSAAsyncSelect num único ponto; build sem avisos; teste platform-ipv4 |
| W5 | `815203a` | /WX em todos os alvos MSVC e C4473-C4478, C4311/C4312/C4302, C4566/C4819/C4828 como erro; rebuild limpo passa; teste build-options; os equivalentes do GCC ficam para quando o Linux voltar |
| W6 | `d5426de` | Priston::Text::Copy/Append e std::snprintf com Capacity (só arrays); 2.833 → 158 chamadas sem limite (110 no DllServer.cpp a remover, 48 com destino ponteiro); montadores de caminho do record.cpp com tamanho; bugs de formato achados e corrigidos; testes bounded-text e bounded-text-calls; login ao vivo |
| W7 | `b36c1b9` | ramos de pré-processador mortos (USE_PROSTONTALE, voice chat, _MAC, 14 macros nunca definidas, #if 0: 9.922 linhas), DllServer.cpp, src/WinInt (download de IP fixo), voice chat, macOS, cabeçalhos de DirectSound, migrações de esquema v1→v2 e 931 blocos de código comentado (16.238 linhas); login ao vivo |

## 1. Decisões do dono

| # | Decisão | Origem |
|---|---|---|
| D1 | Debug decidido só pelo servidor: com `*DEBUG_IP`/`*DEBUG_ID` vazios só `AdminIP` tem debug (a decisão de 2026-10-27 mantinha `AdminMode` concedido pelo pacote) | Bug 1 |
| D2 | Tick do servidor a cada 14 ms de verdade, no lugar de rajadas de ~7 ticks a cada `WM_TIMER` de 100 ms; e se `dwPlayServTime` avança por tick | CPU servidor V9, Etervale `e9f1b4a` |
| D3 | Gerador próprio para a chave de cifra dos pacotes (hoje consome o `rand()` de gameplay a cada envio) | V17 |
| D4 | Manter o limitador de 30 atores (conta "submetido" como visível e esconde tudo além de 640 unidades) | C15 |
| D5 | Manter o relatório anti-trapaça de poções no tick do inventário | C17 |
| D6 | Catalogar os 86 códigos de drop fora de `sItem[]` (4.434 entradas, 230 `.inf`): muda a economia calibrada | Censo G1 |
| D7 | Itens com prazo que nunca expiram no cliente (`sinItem.cpp:322-340`): restaurar ou remover | Censo |
| D8 | Tetos fixos de atributo no servidor (resistência ±100, crítico 50, absorção, `OnSever.cpp:24256`) | Censo |
| D9 | Parser de `.inf` zera a velocidade de ataque e ignora `*이동속도` e `*매직` | Censo |
| D10 | `Enable_PKField_All` nunca verdadeiro e invertido num dos três pontos; opcode `0x50320036` duplicado | Censo |
| D11 | Pendências de `notes/review-2026-10-31.md:313-317` (Fury of Phantom 99/100, Vis Tenus, `SINITEM_TIME_5MINUTE`) | Censo |

## 2. Fase 0 — Medir antes

| # | Item | Esforço |
|---|---|---|
| M1 | **Parcial** (`70bcbe7`): 600 atores feitos; faltam `--pipeline-stats` por passe (consultas de estatística não aninham e World/Post gravam em secundários paralelos, exige `inheritedQueries`) e o modo HUD/retrato (o fixture não usa a ponte `RenderDevice`). Crowd benchmark com 600 atores (hoje no máximo 30, `CrowdRenderingBenchmark.cpp:559`), `--pipeline-stats` por passe (não existe) e um modo com HUD e retrato | M |
| M2 | **Feito** (`bddefc2`). Linha do tempo da inicialização e da entrada no mundo no `game.log` | P |
| M3 | **Feito** (`434a95c`). Tempo por tick do servidor com máximo e percentis, separando `srAutoPlayMain`, `srAutoTransPlay` e `RecvMessage`, e o atraso de início do tick | P |
| M4 | **Feito** (`621e050`). `cpuScope` em `EvaluateModels` e `GetNodeTransform` (a avaliação de pose não aparece em `actorPrepareMs`) | P |

## 3. Fase 1 — Bugs altos e segurança

| # | Item | Evidência | Esforço |
|---|---|---|---|
| B1 | **Feito** (`05d7ca2`). Login em debug e banimento de 24 h. `bin/Client/hotuk.ini:9` traz a linha mestra (`DebugMode=0x100`, que o filtro de IP não zera); o cliente envia `smTRANSCODE_ADMINMODE` e o servidor aceita `AdminMode=1` pela palavra do cliente. Correção: o cliente não declara debug, o servidor decide e avisa; `ADMINMODE` forjado mantém log e bloqueio. Antes, tirar o `quit` de `fileread.cpp:970-975` (modelo sem `.inx`) | `fileread.cpp:3025-3063`, `WinMain.cpp:484-510`, `OnSever.cpp:23094-23109, 31139-31198` | M |
| B2 | **Feito** (`5dbc0b7`). Personagens vermelhos, causa não confirmada. Mais provável: a tinta de gameplay (`AttackAnger`, `sAddColorEffect`) somada em luz linear no caminho de exterior (`stage.frag:392`), mais o vazamento de `cr/cg/cb` em `drawTool` (`ActorRender.cpp:662-668, 713-716`). Triagem: `DevRenderDebugView=albedo`, depois `lighting`, tirar o cursor do alvo, `LocalProbes=off` | relatório dos bugs | P a M |
| B3 | **Feito** (`39e2e69`). Handler de billing antigo com o código `720417` reescreve a lista de IPs admin e derruba o servidor: remover `RecvOpenLivePacket` | `openlive.cpp:110-131`, `OnSever.cpp:24081` | P |
| B4 | **Feito** (`39e2e69`). Envio de fragmento de registro lê 12 bytes além do pacote (`length + 32` com cabeçalho de 20) | `record.cpp:146`, `record.h:190-196` | P |
| B5 | **Feito** (`39e2e69`). Formato vindo de arquivo com overflow em `CurseFilter.cpp:80, 119, 155, 188` (e os 4 C4477); `wsprintf` com texto do jogador como formato em `/couple` (`OnSever.cpp:18019`); `GetConfigWord` lê além do fim (`fileread.cpp:109-128`); `MonitorProc` devolve `LONG` (`record.cpp:5535`) | relatório dos warnings | P |
| B6 | **Feito** (`a73300e`). Tabela de tamanho mínimo e máximo por opcode no dispatcher do servidor (141 `case`, uma checagem de tamanho) e terminação de cada string de pacote | `OnSever.cpp:20150-20185` | M |
| B7 | **Feito** (`a72d387`). Recompensas de quest só checam nível, a cada comando recebido | `OnSever.cpp:12435-12450` | M |
| B8 | **Feito** (`ffb7099`). PvP em área confia na lista de alvos e na potência do cliente (raio e exclusão de grupo/clã no servidor) | `Svr_Damge.cpp:1419-1424` | M |
| B9 | **Feito** (`a44f06e`). Ponteiros na rede: `lpStgArea` (o servidor envia `this` e desreferencia o que volta), `lpPlayInfo` em `_SOD_RESULT` | `OnSever.cpp:6392-6750, 20425-20438, 4630` | P |
| B10 | **Feito** (`39e2e69`). `szChatMessage[cnt] >= 0x80` com `char` com sinal é sempre falso; o corte ignora pares DBCS | `OnSever.cpp:20217, 20248` | P |
| B11 | **Feito** (`807ed1e`). Reparo calculado só no cliente | `sinInvenTory.cpp:6861-6876` | M |

## 4. Fase 2 — Formatos sem ponteiro (apagar os dados)

| # | Item | Esforço |
|---|---|---|
| F1 | **Feito** (`365fb20`). `smCHAR_INFO` sem `lpMonInfo` (vai para `smCHAR`); POD fixo igual em disco e rede, sem padding | M |
| F2 | **Feito** (`365fb20`). Registro de personagem novo campo a campo, larguras explícitas, EXP e `SaveTime` em int64, versão nova; sai `LegacyRecordData`, o fallback nativo, `GetCharInfoCode` sobre bytes nativos e `tools/convert_life_record.py` | G |
| F3 | **Feito** (`bbb4812`). Armazém e troca serializam slots com `sITEMINFO`; pacotes `*_SERVER` e `TRANS_BUY_SHOPITEM` sem `sITEM` (`lpItem`/`lpTempItem` voltam de outro processo hoje) | M |
| F4 | **Feito** (`a44f06e`). `BlessCastle.dat` serializado sem ponteiros; `smTRANS_COMMAND_BUFF::Buff` como `BYTE[]` | P |
| F5 | **Feito** (`365fb20`). Save atômico (temporário e renomear, `platform/AtomicFile.h`) | P |
| F6 | **Descartado**: nenhum formato em disco mudou de layout (o índice ocupa o slot original do ponteiro), então os saves continuam válidos. Apagar `bin/Server/DataServer/{userdata,userdata_backup,deleted,warehouse,userinfo}`, `LastError.dat`, `BlessCastle.dat` (servidor e cliente), `PostBox/*` e as tabelas com chave de personagem; `accounts` fica | P |

## 5. Fase 3 — Ganhos rápidos sem risco

| # | Item | Ganho | Esforço |
|---|---|---|---|
| Q1 | **Feito** (`c106e17`). Remover `Sleep(600)` depois do logo (`WinMain.cpp:2700-2702`) | 600 ms na inicialização | P |
| Q2 | **Feito** (`c106e17`). `ExistingSibling` varre o diretório inteiro quando o arquivo falta (mais de 1.100 varreduras, 3,6 milhões de entradas por entrada no mundo): retornar no Windows, índice no Linux (`Library.cpp:21-54`) | segundos, estimado | P |
| Q3 | **Feito** (`6535f2f`). `InitAssaEffect` roda três vezes e é quadrático; cada execução vaza 261 slots de material (cerca de 18 idas login↔abertura esgotam a tabela) | carga e defeito | P/M |
| Q4 | **Feito** (`5e6dea8`). `InitEffect` roda duas vezes e refaz o parsing de 190 `.ini` e 393 scripts (`WinMain.cpp:2947, 2769`) | carga | M |
| Q5 | **Feito** (`c7eac28`). `HoLogin` carrega a seleção de personagem antes da abertura (`HoLinkHeader.cpp:39-41`) | carga | P |
| Q6 | **Descartado**: o dono não precisa do ícone de carregamento; nenhum cliente de referência tem o loadimg.bmp. Lâmpada de carga aponta para `image\loadimg.bmp`, que não existe | percepção | P |
| Q7 | **Feito** (`c106e17`). `TCP_NODELAY` ao aceitar e ao conectar (nenhum socket tem) | 40-200 ms de latência em pacotes pequenos | P |
| Q8 | **Feito** (`27a6023`). Servidor: lista de itens vivos por área e menor prazo pendente (expiração varre 1.024 slots por área a cada tick); mapa código→índice para `FindDefaultItem` (cerca de 40 laços copiados); menor prazo para os três temporizadores por tick | base constante | P |
| Q9 | **Feito** (`ffe7533`). Shader do céu: termos do sol e do deck só quando visíveis, nuvens com 4 leituras no lugar de 9 (Etervale 1,24→0,55 ms) | GPU | P |
| Q10 | **Feito** (`8c5bdc2`). TAA mais nítido em movimento: peso 0,35 a 3 px com zona morta de 0,5 px (Etervale `bf876b2`) | qualidade | P |
| Q11 | **Feito** (`fe6182e`). Sombra de lâmpada com `textureGather` no lugar de 4 `texelFetch`; nível `pow(c,1.4)` calculado na CPU | GPU à noite | P |
| Q12 | **Feito** (`5ced86e`). Programas separados por passe para `filter.frag` (13 modos), `motion_blur.frag` (5) e `depth_of_field.frag` (6) | −0,1 a −0,2 ms | P/M |
| Q13 | **Feito** (`0f825fe`). `meshopt_optimizeVertexCache` nas malhas de personagem e nos LODs | GPU pequeno | P |
| Q14 | **Feito** (`e86c624`). Emissores de partícula com esfera de visibilidade só em `Draw` | CPU | P |
| Q15 | **Feito** (`c6618df`). Placas de nome e balões em cache por (texto, fonte, cor) no lugar de três sessões GDI e upload por quadro | 1,5-4 ms com 50 placas | M |

## 6. Fase 4 — Renderizador

| # | Item | Ganho | Esforço |
|---|---|---|---|
| R1 | **Feito** (`3bdb760`). Atlas de paletas por quadro (SSBO `mat3x4`, base por pose, normais derivadas, pose anterior pelo offset); sai `SkinningPaletteCache` (128 poses), o mutex e os chunks de 16 MB criados e destruídos a cada quadro | Etervale: draw 9,4→3,1 ms com 600 atores | G |
| R2 | **Feito** (`bf04ea6`). Descartar casters do sol cujos receptores a câmera não vê (planos do frustum afastados pelo filtro); falhar aberto no probe local e no ray scene | Etervale 58,9→67,6 FPS | M |
| R3 | **Descartado**: medido sem ganho aqui: com 600 atores ao meio-dia a cascata 0 fica em 3,44 ms e a 1 em 1,769→1,762 ms (três rodadas alternadas, 100% e 200%); o culling aplicava (culling da face errada mudava 2.395 pixels) e a imagem ficava idêntica, mas a rasterização das sombras dos personagens não pesa neste motor; revertido. Back-face culling dos personagens de face única nas cascatas | Etervale 83,6→86,0 FPS | P/M |
| R4 | **Feito** (`2ff2797`). Tabela de lotes do estágio imutável por geração, referenciada pelos snapshots (hoje copiada quatro vezes por quadro, com pin de textura por lote) | −0,5 a −1,5 ms CPU | M |
| R5 | **Feito** (`70441c6`). `PrepareDraw` com época "pronta para amostragem" por imagem no lugar de validar cada mip e camada por draw | −0,3 a −0,6 ms CPU | P/M |
| R6 | **Feito** (`2f40086`). Resolução das cascatas por preset e distância (3072² fixo hoje, cerca de 3× por eixo acima do pixel na cascata próxima) | −0,3 a −0,5 ms | M |
| R7 | **Feito** (`759d6f1`). Variante "PBR núcleo" sem parallax, coat, sheen, transmissão e SSR, com `texture` e bias no lugar de `textureGrad` | remake GLB | M |
| R8 | **Feito** (`fa13427`). Nuvens: saída antes do ruído de forma, cobertura 2D, marcha no máximo a 60 Hz, histórico de 97% | Etervale −0,4 a −0,8 ms | M |
| R9 | **Feito** (`3262157`). Volumétrico com clamp de 7 taps no lugar de 27 e marcha cortada pela profundidade do tile | −0,15 a −0,25 ms | P/M |
| R10 | **Feito** (`38e2822`). AO: profundidade linear em meia resolução, reconstrução por MAD, filtro separável | −0,1 a −0,3 ms | M |
| R11 | **Feito** (`bcc88d5`). Constantes do stage só do bloco que muda por lote; casters de sombra com bloco compacto | −0,2 a −0,5 ms CPU | M |
| R12 | **Descartado**: Descartado: medido sem ganho: com layout comum por família as trocas de layout caíram de 479 para 16 por quadro e as escritas de descritores de 3.204 para 2.638, mas o push seguiu em 0,66 ms e a submissão não mudou (30 e 300 atores, três rodadas); revertido. Layout de descritores comum por família de programas | CPU | M |
| R13 | **Feito** (`303d01d`). Chave do cache de luzes por revisão; lista de luzes por referência nos snapshots | CPU à noite | P |
| R14 | **Descartado**: Descartado: a meta já está atingida: os programas outdoor medem 56 (Low e High) e 64 (Ultra) registradores, completos e de dois estágios (DevShaderStatistics, GTX 1050 Ti); as escalas por cascata da CPU poupariam só dois length() por cascata. Receptor de sombra com escalas por cascata vindas da CPU (meta: ≤64 registradores no High/Ultra) | GPU | P/M |
| R15 | **Feito** (`2abc77c`). Pré-compilação de pipelines na carga, em job | engasgos | M |
| R16 | **Feito** (`5f81768`). Filtro das sondas um mip por quadro, cadência por tempo; exposição com nível intermediário | picos, qualidade | P |
| R17 | **Feito** (`dbf630e`). Histórico de pose por instância persistente; alocações e `std::function` por quadro | CPU | P/M |
| R18 | **Feito** (`80eb260`). Composites DOF e volumétrico no próprio alvo; bloom e intermediários em `B10G11R11` | GPU e VRAM | P/M |
| R19 | **Descartado**: Descartado: medido sem ganho: o envio antecipado depois do CompleteWorld (segundo command buffer por quadro) não mudou o quadro com 600 atores (21,9 ms, CPU 20 e GPU 21) nem a latência início do quadro → GPU pronta (12,2 vs 12,1 ms com 30 atores; 43,1 vs 43,5 ms com 600), porque quase nada é gravado depois do CompleteWorld; a aquisição tardia exige reestruturar o início do quadro (o back buffer é limpo no BeginFrame) e ficaria limitada à espera da aquisição (≤1,3 ms do waitMs); revertido. Submit sem espera após `CompleteWorld`, aquisição tardia do swapchain; `loadOp CLEAR`/`DONT_CARE` | CPU-bound | M |
| R20 | **Feito** (`bd7ba41`). Corrigir `render-pipeline.md:1103, 1233-1235, 1304, 1306, 1312` (contradizem o código) | docs | P |

Não portar agora: draws indiretos, tabela de texturas e arena estática (sem ganho medido no Etervale), céu só onde
aparece (bloqueio do depth prepass), cascata do meio alternada (só acima de 125 FPS).

## 7. Fase 5 — Animação e quadro do cliente

| # | Item | Ganho | Esforço |
|---|---|---|---|
| A1 | **Feito** (`7cd01e7`). Amostrador de cadeia única (nó e ancestrais) para `GetNodeTransform`: o rastro da arma faz 16 a 32 avaliações completas do esqueleto por ferramenta por quadro, os efeitos presos a ossos uma por efeito por tick | 1-3 ms atacando | P/M |
| A2 | **Feito** (`37e36a4`). Esqueleto avaliado uma vez quando corpo e cabeça compartilham `skeletonKey`; sem a terceira pose da arma | 1,5-10 ms com 30-100 jogadores armados | M |
| A3 | **Feito** (`b7d352f`). `Pose`: inversa afim só para os nós de pele, cursor por trilha, `To()` em cache, rig preparado com chaves planas; bit a bit igual (pontos de ataque e disparo vêm daqui; sem FMA) | Etervale 1,2→0,98 ms | G |
| A4 | **Feito** (`e0d6eea`). Pular a avaliação quando tick, raiz e estado não mudaram; paleta por instância com `deformationChanged` real; intervalo por distância e fora da tela (nunca na `SocketPose`) | CPU | M |
| A5 | **Feito** (`c6f6dae`). Visibilidade barata antes da pose, avaliação em `ParallelFor`, submissão em série; `RendPoint`/`RendRect2D` e matrizes das mãos continuam publicados | CPU | M/G |
| A6 | **Feito** (`5628d7e`). Sprites de efeito agrupados por material e blend (hoje um ciclo de geometria e um draw por sprite) | ~1 ms | M |
| A7 | **Feito** (`1372d50`). Efeitos Lua executados uma vez em protótipo (hoje relidos e compilados a cada disparo) | 0,1-0,5 ms por disparo | M |
| A8 | **Feito** (`218a1a2`). Emissor: mapa nome→script, script compilado uma vez, anel no lugar de `std::list` | picos de 1-5 ms | M/G |
| A9 | **Feito** (`2750bf2`). HUD: um vetor de vértices por `UiDrawList`, fusão de comandos, caixas desenhadas por borda inteira | alocação por quad | P/M |
| A10 | **Feito** (`e125bbf`). Chat em cache por mensagem; 17 sessões de DC vazias por quadro; pools de efeito com lista de vivos; Shield Strike criado no tick | CPU | P/M |
| A11 | **Feito** (`7bde007`). `chrOtherPlayer[1024]`: bitmap de ocupação e mapa serial→slot; `srTransBuff`/`PlayBuff` fora do struct | 0,1-0,5 ms | M |
| A12 | **Feito** (`3ef93a2`). Limitador de quadros: dormir até 1 ms antes e girar o resto (Etervale `15bebf6`) | precisão | P |

## 8. Fase 6 — Carga assíncrona

| # | Item | Esforço |
|---|---|---|
| L1 | **Feito** (`53a01ff`). Texturas `PristonColor` pelo `AssetTexturePreparation` em jobs, com cadeia de mips em `cache/textures` (hoje leitura, decodificação, mips e upload em série na thread chamadora) | M |
| L2 | **Feito** (`396fd69`). Modelos: LRU com orçamento, pré-carga dos monstros e NPCs do campo, carga em job (o anel de 33 descarta modelos no respawn; o mutex cobre o disco) | M/G |
| L3 | **Feito** (`81301a2`). Entrada no mundo: as cerca de 1.380 cargas de `LoadOften*` em `ParallelFor` a partir da escolha do personagem, cache entre modos | M |
| L4 | **Feito** (`8d4418a`). Estágio vizinho em cadeia de jobs com publicação atômica na thread do jogo (a aproximação de portal carrega o estágio inteiro no laço) | M/G |
| L5 | **Feito** (`11b4e6a`). Sons decodificados em job, sons mudos saem antes da busca, mixer em float; BGM por streaming | M |
| L6 | **Feito** (`42082a1`). `ReadTextures()` só das referências pendentes, sem bombeamento reentrante de mensagens | P |
| L7 | **Feito** (`3b56607`). Orçamento por quadro escalado pelo FPS (hoje 2 ms fixos) e teto de criações de textura de HUD | M |
| L8 | **Feito** (`dce4b40`). Decodificação BMP/TGA e mips com laços por formato e tabelas sRGB, saída idêntica byte a byte | M |

## 9. Fase 7 — Servidor

| # | Item | Esforço |
|---|---|---|
| S1 | **Feito** (`3dce0bc`). Vetores compactos de jogadores e monstros ativos em ordem de slot; depois grade espacial. Atende a busca de alvo (todos os monstros × 1.024 slots no mesmo tick a cada 64), `SendStgItems` (áreas × jogadores × 2.048 a cada 7,3 s), `SendStartPointFlag`, a difusão de estado e os envios "para quem está perto" | M |
| S2 | **Medido e não adotado**: no `server-tick` (300 jogadores, 768 monstros) a varredura de sobreposição (`Serv_CheckOtherPlayPosi`) é cerca de um quinto do passe de IA (~1 µs por chamada, uma falta de cache por `smCHAR`); o resto é o `Stage::CheckNextMove` dos monstros (dois terços). Prefetch oito entradas à frente ficou no ruído (mínimo 141 contra 156 Mciclos); um espelho SoA das posições teria de acompanhar ~74 escritas de `pX/pY/pZ` divididas com o cliente para manter o primeiro monstro encontrado (regra de jogo), e um retrato por passo divergiria quando um monstro altera outro no meio do passe. Sobreposição de monstros O(M²) por passo de IA: SoA por área, depois grade | M |
| S3 | **Feito** (`2bffac5`). Mapas serial→slot e nome→slot; pilha de slots livres com o menor primeiro | P/M |
| S4 | **Feito** (`ddfb087`). Log e caixa postal fora do tick (fila com thread escritora); hoje cada linha abre e fecha o arquivo dentro do lock | M |
| S5 | **Feito** (`0059b42`). Tick por temporizador de alta resolução, um tick por despertar (depende de D2) | M |
| S6 | **Feito** (`9013696`). Transporte: fila de saída por socket com coalescência, sem `SWM_SENDSUCCESS`, recepção drenada por tick; no cliente também (um pacote por socket por volta) | G |
| S7 | **Adiado**: é código só do Linux (camada `win32_compat`), e por ordem do dono (2026-12-17) não compilamos nem testamos no WSL por enquanto; fica para quando o Linux voltar. Linux: um `epoll` no lugar de copiar o mapa e um `poll` por socket a cada volta | M |
| S8 | **Feito** (`fe34db3`). Login: N threads de verificação e conta inexistente verificada contra um hash aleatório (hoje responde na hora e revela quais contas existem) | P/M |
| S9 | **Feito** (`1f668de`). Não paralelizar a simulação: `rand()` é global e a ordem dos sorteios é congelada | — |

## 10. Fase 8 — Warnings e higiene

O build Release do client e do server tem 652 locais únicos (os 10-15 mil são os mesmos multiplicados por alvo e
header).

| # | Item | Esforço |
|---|---|---|
| W1 | **Feito** (`8a6d8c4`). C4566 (67% do volume) vem só dos 7 catálogos de itens em UTF-8 com BOM, que o MSVC grava como `?`: nomes ASCII (386 do `*Name` do `OpenItem`, 74 manuais), hash único em `ItemOrganizationTests.cpp:101-106`, remover os 24 BOM, ASCII nos comentários dos 6 UTF-8 sem BOM, checagem de encoding no ctest; só então `/source-charset:.949 /execution-charset:.949`. Não usar `/utf-8`: quebraria as chaves CP949 comparadas com os dados | P/M |
| W2 | **Feito** (`c2fdb80`). C4312: separar `Sell*ItemCode` de `Sell*Item` (`fileread.cpp:4948-4980`, `smPacket.h:572-577`) | P |
| W3 | **Feito** (`3179673`). Zerar o `/W3`: `AssaUtil.h:65` sozinho dá 384 das 538 linhas de C4267; sobrecarga de `dsTextLineOut`; helper de narrowing; `stricmp`→`_stricmp`; C4101, C4838, C4018; bloco `FD_SETSIZE` | P/M |
| W4 | **Feito** (`99b9e25`). Winsock: `inet_pton`/`inet_ntop`/`getaddrinfo` (buffers estáticos com threads), um wrapper de `WSAAsyncSelect` | M |
| W5 | **Feito** (`815203a`). `/WX` nas bibliotecas que já estão em zero, depois nos executáveis com C4473-C4478, C4311/C4312/C4302, C4566/C4819/C4828 como erro; equivalentes no GCC | P/M |
| W6 | **Feito** (`d5426de`). 2.833 cópias e formatações sem limite (`wsprintf`, `lstrcpy`, `lstrcat`, `strcpy`, `sprintf`): helpers limitados por template, começando pela recepção do servidor (`OnSever.cpp`, `record.cpp`) | G |
| W7 | **Feito** (`b36c1b9`). Código morto: cerca de 15 mil linhas (`USE_PROSTONTALE`, blocos comentados), `DllServer.cpp`, voice chat, DirectSound, `src/WinInt` (thread de download com IP fixo), macOS, macros nunca definidas, migrações de esquema v1→v2 | M |
| W8 | **Feito** (`778854d`). 53 testes de gameplay desligados por padrão: ligar `PRISTON_BUILD_GAMEPLAY_TESTS` nos presets; testes que somem sem fixture passam a falhar; `drops.py` não enxerga 11 linhas do catálogo com comentário antes do nome | P |
| W9 | **Feito** (`e815321`). Preset `windows-vulkan` ainda declara "Visual Studio 17 2022" | P |

## 10b. SIMD (transversal às Fases 4 a 8)

O código já tem uma área própria para isso: `src/core/CpuFeatures.h/.cpp` detecta a CPU (arquitetura, núcleos, SSE a
SSE4.2, AVX, AVX2, FMA, BMI, NEON) e escolhe um `SimdBackend`, e `src/core/GameMath.cpp` despacha o produto de matrizes
fixas para SSE4.1 com `PRISTON_ENABLE_X86_SIMD` (`docs/engine/math-matrix-fixedpoint.md`). A CPU de desenvolvimento
(i9-11900K) tem AVX-512. Os kernels novos usam esse despacho em tempo de execução, escritos uma vez por largura como o
`PristonSimd` do Etervale (Vector128/256/512), com caminho escalar e NEON.

| # | Item | Esforço |
|---|---|---|
| X1 | **Feito** (`05ea5d9`). `CpuFeatures` detecta AVX-512 (F, BW, DQ, VL, e o suporte do sistema operacional pelo XCR0) e o `SimdBackend` ganha AVX2 e AVX-512 | P |
| X2 | **Feito** (`05ea5d9`). Um despacho comum (tabela de ponteiros escolhida uma vez em `InitializeCpuFeatures`) para os kernels abaixo, com teste de igualdade contra o escalar | P/M |
| X3 | **Feito** (`05ea5d9`). Animação (A3): produto de matrizes afins em `double` com SSE2/AVX2/AVX-512, mesma ordem de soma e sem FMA, bit a bit igual ao escalar (pontos de ataque e disparo vêm daí) | M |
| X4 | **Feito** (`dce4b40`). Texturas (L8): conversão BGR(A)→RGBA, mips e tabelas sRGB com AVX2/AVX-512, saída idêntica byte a byte | M |
| X5 | **Medido e não adotado**: depois do S1 a busca de alvo custa 42 Mciclos e a difusão 27 Mciclos em 1.800 ticks contra ~1.100 do passe de IA (4% e 2,5%); um retrato das posições dos jogadores seria exato (só o `RecvMessage` as escreve, entre ticks), mas o teto do ganho é esse; a sobreposição, a parte cara, não admite espelho exato (S2). Servidor (S1, S2): as varreduras de distância sobre os vetores compactos de jogadores e monstros em SIMD, preservando a ordem por slot e o primeiro encontrado | M |
| X6 | **Medido, sem vetorização própria**: 1.000 sprites por quadro custam AddFace2D 0,15 ms, clip 0,19 ms, GeomVertex2D 0,16 ms (≈40 ns por vértice com luz e cor) e RenderD3D 0,51 ms (gravação, não matemática); 5.000 partículas comuns 0,033 ms por quadro (6,7 ns cada); as do tipo rastro 0,18 ms, quase tudo nas matrizes de rotação e nos dois produtos em ponto fixo, que já usam os kernels SIMD (`05ea5d9`). A projeção vetorizada fica no X11, com os vértices das malhas legadas. Efeitos e partículas: transformação das faces dos emissores e das sprites em lote (A6, A8) | M |
| X7 | **Feito** (`c085ac1`). Pose: `Compose` (quaternion, escala e translação → matriz) e `Slerp` por trilha em lote, por nó (`Pose.cpp:127, 337`) | M |
| X8 | **Medido, não vetorizado**: uma inversão custa ~110 ns e, em tempo de execução, só `UpdateTransformed` (uma por malha dinâmica), `SetNodeWorldTransform` (uma por restrição), `InverseSkinMatrices` (skinning na CPU) e o rígido do `Skin` a chamam, alguns microssegundos por quadro; o resto é carga e importação. `smLib3d::Inverse` (Gauss-Jordan em `double`) da pele, dos encaixes e da importação (`Pose.cpp:476, 519, 597`, `Animation.cpp:624`) | M |
| X9 | **Feito** (`3ea6648`). Paleta do quadro: conversão `double`→`mat3x4` por osso (R1) e limites da paleta (`SkinnedBounds::Update`; o Etervale vetoriza os dois) | M |
| X10 | **Feito** (`d5a86e3`). Culling: `ClipVolume::Intersects` em lote (AABB contra 6 planos) para lotes e atores; atribuição das luzes aos clusters (R13) | M |
| X11 | **Medido, não vetorizado**: `AddObjectVertex` só serve dois pontos de efeitos (`ActorEffects.cpp:439`, `AssaParticle.cpp:2386`) com poucos vértices; as sprites, o caminho principal, foram medidas no X6 (≈40 ns por vértice com luz e cor, quatro vértices por sprite, ramos de luz por vértice). `ProjectedGeometry`: transformação em ponto fixo dos vértices das malhas legadas (efeitos, UI 3D) em lote pelos kernels de ponto fixo | M |
| X12 | **Feito** (`fa6f772`). Texto: conversão BGRA→RGBA da DIB e varredura das bordas de tinta (A10, `UiImage::ReleaseTextDC`) | P |
| X13 | **Medido, não vetorizado**: o callback inteiro custa 0,11 ms por 1.024 quadros de saída (~21 ms) com 32 vozes, ~0,5% de um núcleo, no thread de áudio, fora do quadro; vetorizar com os mesmos bits pede o cursor fracionário acumulado em série (somar i·passo arredonda diferente) e gathers de amostras int16. Áudio: mistura das vozes int16/float com interpolação e o clamp do callback (L5, `MixFrames`) | P/M |
| X14 | **Feito em parte com `05ea5d9`, resto medido frio**: os produtos (`smMatrixMult` em 26 pontos, `smEMatrixMult`, `smFMatrixMult`, `smDMatrixMult`) e as conversões float/fixo já usam os kernels; as inversas e quaternion↔matriz têm de 1 a 3 pontos de chamada cada, e as rotações são consultas às tabelas de seno. Restante da `GameMath`: inversas (`smMatrixInvert`, `smFMatrixInvert`, `smEMatrixInvert`), quaternion↔matriz e rotações, pelo despacho, depois de medir a frequência de chamada | M |
| X15 | **Medido e não adotado**: um kernel de altura por célula (SSE4.1, AVX2, AVX-512, NEON; a divisão inteira em `double`, exata para 32 bits) deu as mesmas alturas, mas com 2 a 24 faces por célula empatou ou perdeu para o escalar (2 faces 14,9 contra 40,5 ns no AVX-512; 24 faces 54,8 contra 55,5), que sai cedo pela faixa de z; só com 48 faces ganhou (110 contra 63 ns), e a consulta no mapa Boss não ficou mais rápida. Ficou o teste das alturas (`model-loading-client`: somas de `GetHeight`/`GetHeight2` numa grade e em 50.000 pontos iguais às do código por face). Estágio: transformação e células da colisão na carga (`Stage::BuildCells`) e as consultas de altura em lote, só onde o resultado for o mesmo bit a bit (regra de jogo) | M |

Os itens X7 a X15 vieram do levantamento de 2026-12-17 dos laços numéricos quentes, depois que o dono apontou que o
SIMD não acompanhava as fases. Todos usam a tabela de kernels escolhida pela CPU em execução (`docs/engine/simd-kernels.md`),
com teste de igualdade contra o escalar e medição antes e depois; um item sem ganho medido é registrado com o número.

Ordem: cada X anda com o item a que pertence. X3 e X6 ficaram para trás quando A3, A6 e A8 foram feitos e são
aplicados logo após L6, depois de X1 e X2; X4 acompanha L8 e X5 acompanha S1/S2.

Matemática que alimenta regra de jogo (`GetRadian2D`, `GetDistance`, pontos de encaixe) só muda de caminho se o
resultado for o mesmo bit a bit; a contração em FMA fica desligada nesses kernels.

## 11. Fase 9 — Lacunas de funcionalidade

| # | Item | Esforço |
|---|---|---|
| G1 | HUD com escala inteira sobre o espaço 800x600 (hoje só deslocado) | M |
| G2 | `Sleep(200)` com a janela em segundo plano trava o laço inteiro (`WinMain.cpp:2130`); limitar só a apresentação | P |
| G3 | Recuperação de `VK_ERROR_DEVICE_LOST` | M |
| G4 | Soft particles; câmera com colisão no estágio; vista de overdraw | M |
| G5 | Interação com NPC por opcode próprio (hoje o de dano); TLS no transporte (o XOR não protege) | M/G |
| G6 | Clãs sem backend (API PHP em `127.0.0.1:8080` inexistente) | G |
| G7 | Paridade de NPC e HUD com o original: checklist com capturas; atualizar o README, que é do commit inicial | M |
| G8 | Docs defasados: `port-review.md`, `cmake-migration.md`, as seções históricas de 44 docs, `tools-and-packaging.md`, `webserver-billing.md` | M |

## 12. Ordem sugerida

1. Fase 0 (medição) e as decisões D1-D3.
2. B1, B3, B4, B5, B9, Q1-Q7: correções pequenas com efeito grande.
3. B2 (uma execução de triagem) e Fase 2 (formatos), que apaga os dados de usuário uma vez.
4. R1-R5 e A1-A3, medidos contra a Fase 0.
5. Fase 6 (carga assíncrona) e Fase 7 (servidor).
6. Fase 8 em paralelo, arquivo a arquivo; Fase 9 por demanda.
