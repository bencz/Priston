# D9 — Revisão estrutural, renderização, SIMD e viabilidade de rede

Base de código: D8 `e032085`, publicada após a integração da D7 na main
(`5b27eec`). Branch desta revisão: `modernization/stage-d9-source-review`.
A D8 foi concluída antes desta revisão. O PLANO.MD continua sendo o contrato:
regras, cadência, protocolos, layouts e identidade visual preservados.

## Cobertura e utilidade para navegação

A [triagem por arquivo](source-review.md) cobre todos os **836 arquivos de
código, headers e shaders em src/ e Shared/** do inventário atual. São 299
unidades no compile database Linux, 34 fora dessa configuração, 478 headers e
25 shaders. TestEngine, assets, SDKs externos e arquivos históricos fora desse
escopo não foram tratados como produção.

Há duas profundidades distintas, registradas sem equipará-las:

- Todos os 836 arquivos foram percorridos pela análise lexical/estrutural:
  tamanho, maiores funções candidatas, includes/participação no build, referências
  DX7/8, intrínsecos, alocações, cópias, laços e sincronização. Comentários e
  literais são mascarados; ramos condicionais desabilitados ainda são contados.
- **55 arquivos** têm [anotações dirigidas](source-review-decisions.json) sobre
  responsabilidades, caminhos críticos, contratos ou próximos passos. A revisão
  do pipeline, transporte e dispatch abaixo se apoia em leitura desses caminhos.
  Não é uma auditoria semântica de todas as linhas de todos os 836 arquivos,
  nem demonstra ausência de bugs ou benefício de performance para cada um.

O scanner sinalizou 65 candidatos por tamanho de arquivo/função. Isso não é uma
ordem para criar 65 módulos: `OpenGLFunctions.cpp`, por exemplo, contém registro
coeso de funções, executado na inicialização. Uma função longa pode ser uma
lista de dados, e um arquivo curto pode estar no caminho mais caro do quadro.
Os limites de função são heurísticos, não uma AST C++ completa.

A organização ajuda LLMs e humanos a localizar responsabilidades e reduzir o
contexto necessário. O benefício não foi medido num benchmark de agentes.
A interface de smCHAR, vários headers agregadores e globais continuam acoplados;
portanto, a pasta não substitui a verificação de chamadores e ownership.

Para trabalhar sem carregar o inventário inteiro no contexto:

```sh
python3 tools/review_source_structure.py --file src/compat/render/GameRenderDevice.cpp
rg -n 'DrawModernPattern|PrepareStageObjectResources' src
```

Começar pelo [mapa atual](code-map.md), consultar a linha/registro do arquivo,
abrir a implementação e os chamadores, conferir seus targets CMake e selecionar
os testes daquele contrato. O JSON inclui hashes para detectar evidência velha.
Não interpretar contagem lexical de `new`, `Draw` ou intrínsecos como custo real.

## Próximas divisões mecânicas

| Arquivo / dimensão atual | Fronteira útil | Restrição |
| --- | --- | --- |
| `Server/OnSever.cpp`, 36.155 linhas | Sessões/bootstrap, despacho, persistência/log e mundo; RecvMessage tem ~4.687 linhas | Preservar autoridade, ordem dos handlers e opcodes; não paralelizar regras junto com transporte |
| `network/dispatch/netplay.cpp`, 12.569 | Framing/filas, montagem/envio e handlers de itens/social/mundo | O arquivo também aplica estado; mover o handler não muda o ponto de despacho |
| `app/config/fileread.cpp`, 6.781 | Configuração, índices/modelos, definições de itens e NPCs | Buffers estáticos `decode`/`line` compartilhados; não duplicar armazenamento silenciosamente |
| `game/world/playsub.cpp`, 5.067 | Aparência em actors, validação de itens em items, codecs em serialization, Bellatra em world/events | Manter tabelas/estado com um proprietário; D8 já extraiu seis responsabilidades |
| `app/playmain.cpp`, 5.154 | Apresentação de atores/cenário versus ciclo do mundo | Preservar avanço de animação, seleção e sombras de objetos fora da câmera |
| `app/WinMain.cpp`, 3.961 | Mensagens/entrada e ciclo de vida | Manter 14 ms de simulação, foco e ordem de encerramento/rede |
| `game/actors/character.cpp`, 3.503 | Fases do Main (~2.930 linhas) após mapa de variáveis/returns | Não repartir por número de linhas; há estado local e ordem temporal compartilhados |
| `persistence/characters/record.cpp`, 5.919 | Codec, validação e persistência | Layout binário e structs triviais preservados |
| `game/skills/sinSkill.cpp`, 7.101 | Tooltip/apresentação versus validação/execução | Manter tribo/classe; compartilhado apenas onde atravessa classes |
| `game/skills/SkillSub.cpp`, 3.927 | Dispatch de abertura/ataque e helpers por domínio/classe | Não reordenar fallthrough/custos/tempos |
| `presentation/effects/HoEffect.cpp`, 13.814 | Construção por família, ciclo de vida e submissão | Efeito igual não significa instância intercambiável |
| `AssaParticle.cpp` / `hoAssaParticleEffect.cpp` | Emissores, atualização, recursos e desenho | Primeiro medir alocação e overdraw; pools exigem lifetime comprovado |
| `sinInvenTory.cpp` / `sinItem.cpp` / `sinTrade.cpp` | Entrada/regras versus apresentação | Operações de inventário/troca não são alvo automático de SIMD |
| `game/social/clan/cE_chip.cpp` e telas próximas | Telas, máquina de estado e acesso social | Coesão/legibilidade, sem alegar ganho de FPS |
| `Park/HoMessageBox.cpp` | Mensagens/lojas para presentation/ui/text | Comparar fonte, recorte e alpha antes de compartilhar desenho |
| `compat/render/GameRenderDevice.cpp`, 2.576 | Ponte de cena, superfícies, texto e apresentação | Quebrar por proprietário facilita remover a API antiga sem mudar a imagem |
| `smLib3d/smRend3d.cpp`, 4.728 | Construção/clipping versus tradução de materiais | Fixed point e combinações de textura preservadas |

As linhas individuais, símbolos candidatos e ações estão no relatório por
arquivo. Fields já extraídos e handlers por classe não precisam de outra camada
de pastas ou de uma classe nova apenas para envolver funções existentes.

## Remoção completa de DX7/8

**O SDK Dependency foi removido, mas o contrato DX7/8 ainda não foi eliminado.**
O CMake ativo usa OpenGL ou D3D11; o backend Windows lista `d3d11`, `dxgi` e
`d3dcompiler`, não bibliotecas DX7/8. A fachada declara tipos como
`DIRECTDRAWSURFACE = GameSurface*`, enums D3DRENDERSTATE/D3DFVF e métodos
Blt/Lock/GetDC. Renomear esses símbolos não seria uma migração completa.

A busca lexical encontrou tokens do contrato em 79 arquivos: 46 unidades do
build Linux, 32 headers e uma unidade ausente dessa configuração. Isso inclui
definições e caminhos condicionais; não são 79 dependências de link ativas.
`compat/media/avictrl.cpp` e `presentation/media/amstream.h` ainda incluem
`ddraw.h`. São resíduos a verificar para exclusão; `ParkDXPlayer.cpp` ativo usa
FFmpeg/SDL e não deve ser removido pelo nome conter “DX”.

Ordem proposta, em commits independentes e verificáveis:

1. Separar o armazenamento de superfícies/pixels, fontes e ponte de cena da
   fachada. Fixar ownership/revisões/pins e os testes que representam cada uso.
2. Converter materiais na entrada para `MaterialDescriptor`/contratos tipados,
   mantendo operações multistage, blend, alpha, depth e ordenação.
3. Migrar produtores de UI/texto, vídeo, efeitos e geometria projetada para
   comandos tipados. Eliminar GetDC/Blt/Lock após o último consumidor migrar.
4. Remover os aliases/enums e os pontos de tradução que ficaram sem chamadores;
   excluir os resíduos de SDK com prova por include/símbolo/build de plataforma.
5. Fechar com build/link Windows e Linux, cenas comparáveis e busca automatizada
   que rejeite reintrodução do contrato antigo no caminho moderno.

Critério de término: sem includes/link DX7/8, sem superfícies/interfaces/enums
compatíveis usados como API interna e sem produtores dependendo do tradutor de
estados. Os codecs dos assets existentes podem continuar: formato antigo não
obriga uso de uma API gráfica antiga. D3D11 permanece backend suportado.

## Pipeline: confirmado versus hipótese

O [mapa do pipeline](render-pipeline.md) continua válido. A revisão confirma:

- Captura ordenada de mundo/atores/screen/projected; `CompleteWorld` executa
  sombras atuais antes do replay quando não houve barreira anterior. Um replay
  antecipado conserva o conjunto de sombras anterior para evitar mistura no quadro.
- Culling de batches já acontece antes do draw e da seleção de luzes. Atores
  têm bounds por pose e uploads de paleta adiados até existir lote visível.
  Portanto, “implementar frustum culling” do zero repetiria trabalho existente.
- Objetos fora da câmera podem projetar sombras no chão visível. O caminho da
  ponte conserva esses casters; usar exclusivamente o POV para todos os passes
  causaria desaparecimento de sombras.
- Os quatro percursos de materiais filtram combinações de late/reverse/renderLatter.
  Não implicam quatro draws por lote. O passe extra de opacidade e os draws das
  cascatas têm finalidades diferentes; não foram classificados como bug de duplicação.
- Snapshots de mesh compartilham ownership dos buffers GPU. Eles ainda copiam
  metadados de batches. Mundo e sombra capturam estado/pins separadamente e há
  cópia CPU da paleta para ambos; isso é oportunidade de medição, não prova de
  upload duplicado de toda a geometria.
- `ClearScene`, atualização de textura UI e `FlushUi` podem forçar replay.
  Atualizar pixels antes de consumir comandos antigos exige barreira ou versão
  imutável da textura. Remover FlushWorld indiscriminadamente seria incorreto.

| Hipótese a medir | Ponto de entrada | Evidência necessária antes de implementar |
| --- | --- | --- |
| Captura repete metadados/paletas para a mesma versão | WorldFrameResources, ShadowFrameResources, DirectionalShadowPass | Bytes CPU, identidade/versão/seleção, número de capturas e testes de mutação/eviction |
| Paletas/constantes geram espera no driver | StageRenderer GL/D3D11; glBufferSubData/Map e caches | Uploads, bytes, stalls e p95; comparar ring buffer/arena sem sobrescrever frame em voo |
| Atualizações de atlas quebram cena cedo | PresentationPass::UpdateUiTexture e produtores de fonte | Contagem e motivo de barreiras; frame snapshots antes/depois |
| Busca de luzes escala por lote | RenderMesh::SelectBatchPointLights | Até 128 candidatos e oito selecionadas; medir CPU e manter empates/ordem |
| Preparação de poses repete entre corpo/equipamentos/seleções | ActorResources/DrawModernPattern | Chave completa, frame, fala, seleção, escala e custo antes de compartilhar |
| UI chama Begin/End por comando screen | SceneReplayPass e UiRenderer | Runs adjacentes compatíveis, scissor/depth/blend e overdraw; sem ordenação global do alpha |
| Visibilidade pode ocorrer mais cedo | Captura e preparação de atores/cenário | Bounds conservadores disponíveis antes da pose; não pular simulação nem casters necessários |

Nenhum desses itens demonstra, isoladamente, que a GPU está recebendo o mesmo
trabalho indevidamente. Um identificador de submissão por entidade/seleção/versão,
passe, material e cascata permitirá provar repetição antes de removê-la.

## SIMD: o que existe e o que priorizar

Há intrínsecos explícitos em `smmatrix.cpp` e `smObj3d.cpp`. O primeiro contém
SSE/SSE2/SSE4.1; o segundo, transformação fixed point SSE4.1. `CpuFeatures`
verifica CPUID e XGETBV para AVX, mas o enum selecionável não tem AVX2 e não há
kernel `_mm256_*` explícito no escopo inventariado. Isso não exclui instruções
que o compilador possa gerar automaticamente.

**A opção `PRISTON_ENABLE_X86_SIMD` não controla esses guards/seletores.** Eles
consultam arquitetura/CPU, e x64 possui caminhos SSE incondicionais. Primeiro
corrigir o contrato da opção e registrar o kernel efetivamente escolhido; depois
comparar scalar/SSE/novos kernels. O skill de performance cita um documento de
CPU que não existe neste checkout; suas recomendações não foram usadas como
prova sobre a implementação atual.

Prioridade: matrizes/transformações já existentes, bounds por osso, teste de
volumes em lotes e seleção de candidatos a luz. Avaliar dados contíguos/SoA,
redução de trabalho repetido e largura de lote antes de adicionar ISA.
`SkinnedBounds` usa double e margem conservadora deliberadamente; não substituir
por float/FMA/fast-math sem provar a cobertura. Fixed point exige preservar
multiplicação, overflow, shifts e arredondamento. Não vetorizar regras/RNG,
parsing de strings, I/O ou UI apenas porque contêm laços.

Kernels por ISA devem ter fallback real, seleção única e flags locais, com
comparação numérica e microbenchmark. SSE4.1 já implementado pode superar AVX2
mal organizado em lotes pequenos; a escolha depende da medição.

## Rede: epoll/kqueue/IOCP são viáveis?

Interpretei “epool/kpool” como epoll/kqueue; um pool de workers é uma decisão
separada. **Vale prototipar o transporte por eventos para o servidor.** Não há
base para prometer melhora de FPS do cliente ou escolher a API sem medir carga.

O código atual confirma `AsyncSocketMonitor::Run` copiando um unordered_map,
chamando `WaitForSocket` por socket, que faz `poll` de um único descriptor, e
aguardando até 8 ms entre varreduras. Revision/rearm protege notificações contra
resultados antigos. `OnSever` chama `InitGameSocket(TRUE)`; `InitTransThread`
inicializa 400 workers de envio e 200 de recepção. Os handlers ainda são
entregues ao dispatcher do jogo. Esses custos/contratos justificam a investigação.

Para Linux, epoll permite esperar pelo conjunto registrado; inicialmente,
level-triggered reduz a diferença semântica em relação a poll. Edge-triggered
exige consumo até EAGAIN e disciplina de rearm. A documentação do
[Linux man-pages](https://man7.org/linux/man-pages/man7/epoll.7.html) fundamenta
esses contratos, não o ganho específico do Priston.

No Windows, [IOCP](https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports)
é uma alternativa para muitas operações assíncronas com concorrência limitada.
Completion de operação não é o mesmo contrato que readiness de socket; a
abstração deve possuir os buffers/overlapped até a conclusão/cancelamento.
No macOS/BSD, [kqueue](https://people.freebsd.org/~jlemon/papers/kqueue.pdf) é a
família correspondente a avaliar se essas plataformas integrarem a validação.
Não há motivo para implementar três backends simultaneamente sem essa demanda.

### Experimento local

[Microbenchmark](../../tools/benchmark_socket_readiness.cpp),
[CSV integral](d9-socket-readiness.csv) e
[ambiente](d9-socket-readiness-environment.json). i9-11900K, Linux x64, -O2;
socketpairs locais, conjunto estável, 16 varreduras de aquecimento, 128 medidas e
três repetições com ordem rotativa. Valores abaixo são medianas em **µs por
varredura**, não latência de pacote nem tempo do jogo.

| Sockets / prontos | poll individual | poll em lote | epoll LT |
| --- | ---: | ---: | ---: |
| 16 / 0 | 2,015 | 0,244 | 0,074 |
| 16 / 16 | 2,083 | 0,256 | 0,605 |
| 2.048 / 0 | 346,875 | 50,253 | 0,073 |
| 2.048 / 20 | 360,186 | 50,812 | 0,655 |
| 2.048 / 2.048 | 357,552 | 51,120 | 151,264 |

Todos os métodos conferem exatamente a quantidade esperada de sockets prontos.
Não inclui TCP, handshake, churn, criptografia, workers, cópia do mapa, locks,
espera bloqueante, kernel wakeup, processamento de payload ou simulação. Não
houve controle de frequência/isolamento de CPU; a variação por repetição está
no CSV. Epoll foi melhor nos conjuntos ociosos/esparsos; poll em lote venceu
quando todos estavam prontos. Não extrapolar as razões para throughput do MMO.

Sequência recomendada: harness integrado de framing/FIFO/close/backpressure;
protótipo Linux de espera conjunta preservando o dispatcher; medição de CPU,
context switches, memória, filas e p95/p99 de entrega em carga representativa;
só então substituição do pool antigo e expansão para IOCP. Preservar sequência
criptográfica, identificação por conexão/geração, mensagens parciais, fila cheia,
reuso de fd, desconexão e cancelamento. Não executar regras de combate nos
workers do reactor.

## Qualidade visual e orçamento

“AAA” não é um critério técnico fechado, nem consequência automática de mais
FPS, PBR, deferred rendering ou SIMD. Para este projeto, separar entregas
verificáveis: estabilidade temporal de sombras, alpha/folhagem/grades, iluminação
e cores consistentes entre backends, streaming sem travadas, frame pacing e
interfaces legíveis. Auditar sRGB/gamma e formatos antes de mudar iluminação;
modelos/texturas existentes não passam a fornecer normais/roughness por mudança
de pipeline. Preservar a direção artística e a qualidade atual do plano.

A meta continua 1% low >= 144 FPS (orçamento de ~6,94 ms) na referência, MSAA 8x,
100 atores e combate. Não foi demonstrada nesta revisão. Capturas noturnas com
zero shadow draws não comprovam o custo diurno. Futuras comparações precisam de
mesma rota/câmera/horário/população, backend, revisão, driver, resolução, MSAA e
trabalho GPU/CPU por passe; usar GPU real para qualquer alegação de ganho.

## Pastas e sequência de execução

Não criar diretórios por função, skill ou nome de monstro. Criar um diretório
quando representa um domínio/contrato reconhecível ou reúne módulos relacionados.
Um único arquivo não obriga apagar uma fronteira válida:

- `game/skills/monsters`: separado dos personagens por responsabilidade solicitada;
- `platform/linux` / `platform/macos`: fronteira de plataforma, mesmo com Crypto.cpp;
- `render/materials`: contrato central previsto no plano, manter;
- `src/ui/ChatTextLayout.h`: localização redundante; próximo movimento para
  `presentation/ui/text`, que já existe;
- `actors/appearance` não foi mantida na D8; playmodel.h ficou em actors.

Próximos incrementos: (1) dividir a fachada gráfica por proprietário e continuar
extrações de playsub/fileread; (2) fechar contrato scalar/dispatch; (3) instrumentar
barreiras/duplicações e otimizar apenas custo confirmado; (4) migrar produtores
para remover DX7/8; (5) prototipar reactor com equivalência e carga de rede.
Esses trabalhos podem evoluir por domínio, mas organização, alteração de
comportamento e otimização devem permanecer commits separados.

## Validação desta revisão

O relatório é reproduzível e valida que suas decisões referenciam arquivos do
inventário; hashes e quantidade de registros foram conferidos. O microbenchmark
compilou com -Wall/-Wextra e verificou a prontidão em cada varredura. Nenhum código
de runtime do cliente/servidor foi alterado na D9. A validação da D8 permanece
registrada separadamente: build cliente/servidor, 42 CTest e 62 checagens MinGW.
Não foram usados subagentes. Não há promessa de ganho sem medição integrada.

## Subsequent status

D8/D9 were approved, merged and pushed at `20251f4`. [D10](modernization-stage-d10.md)
implements the appearance/catalog/preload/codec split and ChatTextLayout move.
The 836-file figures above describe the D9 baseline; the current generated map
contains 842 files. The user has reopened shadow stability: banner shadows
tremble/form patches and jump with camera/player stationary. Investigation is
separate from these mechanical changes; previous D3 acceptance is not proof that
this newly reported case is resolved.
