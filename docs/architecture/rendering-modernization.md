# Modernização do renderer

> Historical document: several paths and pipeline descriptions below predate the
> current CMake/domain migration. Use [the current code map](code-map.md) and
> [render pipeline](render-pipeline.md) for the active implementation. The bundled
> `Dependency/` SDK was removed; it is not required by the current build. The
> OpenGL and Direct3D 11 backends described below were also removed: Vulkan is
> the only renderer (see [vulkan-backend.md](vulkan-backend.md)), so OpenGL/D3D11
> statements here are history, not current behaviour.

O estado por etapa e as prioridades verificadas estão no
[mapa de progresso](modernization-progress.md). As tabelas históricas e a
arquitetura alvo abaixo não significam que cada técnica já esteja implementada.
O trabalho atual está na etapa D, após os incrementos de apresentação C1–C9.

## Decisão

O renderer final não deve ser uma cópia do fluxo atual nem do `TestEngine`.
O fluxo atual contém o contrato visual completo do jogo e a integração correta
com gameplay. O experimento demonstra recursos modernos, mas não implementa a
submissão de uma cena de MMO em escala e ainda possui trabalho local instável.

A arquitetura alvo é uma cena retida por frame, seguida por uma fila global de
renderização e um pequeno grafo de passes. OpenGL e D3D11 consomem o mesmo
snapshot, materiais e decisões de visibilidade. Nenhum código de gameplay deve
emitir estados Direct3D ou chamar um backend diretamente.

## Estado confirmado

| Área | Cliente atual | `TestEngine` | Arquitetura alvo |
|---|---|---|---|
| Integração do jogo | Completa | Cena de laboratório | Preservar no cliente |
| Materiais antigos | Até oito estágios, blend, alpha, animação e ordem | Simplificados no caminho legado | Converter uma vez para descritores tipados |
| Animação | GPU skinning já existe no caminho moderno | GPU skinning | Paletas reutilizadas, LOD e submissão em lote |
| Visibilidade | Culling por lote durante cada desenho | Culling por lote | Culling de entidade e lote antes dos passes |
| Luzes de mapas | Autoradas e aplicadas pela CPU legada | Não integradas | Luzes GPU em listas espaciais |
| Dia/noite | Sincronizado pelo servidor | Relógio local de 10 minutos | Snapshot derivado somente do relógio do jogo |
| Sombras | Polígonos projetados antigos | Três cascatas direcionais experimentais | Cascatas mais atlas local com orçamento |
| Materiais físicos | Ausentes | Normal, ORM e emissivo em assets novos | PBR explícito e caminho de conversão legado |
| MSAA | Solicitação de 4x com fallback; resolve D3D11 | Implementado | Perfil configurável e telemetria do modo efetivo |
| Escala de atores | Uma submissão por ator e material | Uma submissão por ator e material | LOD, instancing possível e animação compartilhada |

O `ModernRenderSystem` atual ainda desenha imediatamente. Ele conserva recursos
na GPU e faz culling de lotes, mas `DrawModernPattern`, `DrawModernStage` e
`DrawStageObject` atualizam e desenham no momento da chamada. Isso impede uma
ordenação global por pipeline/material e obriga qualquer passe de sombra a
revisitar o fluxo do jogo.

O `TestEngine` possui CSM, normal maps, materiais ORM, emissivo e iluminação
direcional. Ele ainda percorre atores individualmente e não possui instancing,
iluminação tiled/clustered ou as luzes `smLIGHT3D` dos mapas. Seu relógio não é
compatível com a autoridade do servidor. Essas partes são referências para
algoritmos e testes, não uma base que possa substituir o cliente diretamente.

## Autoridade de tempo e ambiente

O renderer não possui um relógio ou estado de mundo próprio. A integração atual
captura as luzes locais já resolvidas em `smRender.smRendLight` e
`smRender.smRendObjLight`, depois que `DynLightApply` e `SetStageDynLight`
aplicaram as regras existentes do jogo. As constantes direcionais atuais e o
futuro bloco de ambiente são derivados, uma vez por frame, de:

- `dwGameWorldTime + dwGameTimeOffset`, sincronizado pelos pacotes do servidor;
- `NightDayTime` e a transição suavizada em `DarkLevel`;
- `WeatherMode`, `DarkLevel_Fix`, estado do campo e overrides de `HoSky`;
- cor de fundo/neblina que já representa o mapa e o clima ativos.

O minuto inteiro continua vindo do servidor. Entre os ticks autoritativos de 800
ms, somente a apresentação interpola a fração do minuto. A direção solar fica em
ponto flutuante até chegar à matriz de sombra; apenas a iluminação por vértice
legada recebe uma cópia convertida para `POINT3D`. Isso evita que o arco solar
seja reduzido a poucas centenas de direções e avance em saltos visíveis.

Durante o dia, o vetor descreve um arco de leste para oeste com elevação máxima
ao meio-dia. Uma pequena componente transversal mantém uma sombra curta no pico,
e a elevação mínima de aproximadamente 25 graus evita que um texel cubra uma
faixa muito longa do chão ao amanhecer e ao entardecer. O renderer não avança
relógio próprio. Cor do sol e da lua, intensidade ambiente, neblina, exposição e
força das sombras continuam derivadas das entradas do jogo.
Retratos, seleção de personagem e previews usam um ambiente explicitamente
isolado para não receber luzes da cidade.

## Base integrada no cliente real

O frame do jogo agora termina o mundo, as transparências e os efeitos antes de
compor labels, retratos e HUD e chamar `Flip`. `RenderDevice` mantém um único
`BeginFrame` por apresentação e limpezas adicionais atingem o alvo de cena do
backend que está realmente ligado.

`StageShaderConstants` é um contrato único compartilhado por OpenGL e D3D11.
As luzes locais do jogo são convertidas para `FramePointLights` sem guardar
ponteiros ou estado de gameplay. A seleção no CPU testa alcance contra os bounds
de cada lote e envia no máximo oito fontes influentes ao shader. Atores com GPU
skinning usam a posição mundial do ator como volume de seleção. Esse limite evita
avaliar as 64 luzes gerais mais as 64 luzes de objeto em todos os vértices de
cada personagem.

Os grupos `HighModel`, `DefaultModel` e `LowModel` dos arquivos de índice agora
são seleções imutáveis associadas ao recurso GPU do ator. Cada variante é
construída uma vez e reutilizada pelo cache; seus nós deixam de passar pelo
desenho imediato e pelo recorte legado por objeto. Assim, o frustum não pode
eliminar somente o tronco ou os membros de um NPC na lateral da tela enquanto a
arma, enviada separadamente, continua visível.

Lamp halos use asynchronous, frame-distributed depth queries. The query measures
coverage over an 8x8 screen area, normalized by the active MSAA sample count.
Unknown sources start hidden; completed falling coverage applies immediately,
while reappearance is smoothed. Partial coverage retains a fractional result
without a synchronous GPU readback. Both core and halo use the smooth radial
`glow02` texture with bounded, authored-color diffuse intensity. They are neither
distance LODs nor visible/occluded replacement sprites: an occluded source adds
no glow. The lamp pass never writes scene depth and does not apply surface
lighting or SelfIllum's full-white override to emission. The exact exposure,
projection proxy, latency and lifetime contracts are documented in
[lighting and shadows](../engine/lighting-and-shadows.md#authored-map-lamps-and-lens-sprites)
and [depth visibility](render-pipeline.md#depth-visibility-smoothing).

O cliente real também possui agora um primeiro passe de sombras direcionais
cascateadas comum aos backends OpenGL e D3D11. `Winmain` publica uma estrutura
imutável já resolvida a partir de `dwGameHour`, `DarkLevel`, estado do campo,
`smGetRendLightVect` e posição do jogador. Essa estrutura contém somente direção,
força e foco; o renderer não duplica o relógio, o clima nem as regras de mapa.
Retratos, previews e UI encerram explicitamente o contexto de sombra do mundo.

São três depth maps de 3072² no perfil alto, com fallback de alocação para 2048².
Os volumes receptores cobrem raios de 350, 1250 e 5200 unidades; os volumes de
captura usam guard bands de 384, 1344 e 5376 e profundidades de 1800, 3200 e
7000. Os guard bands menores aumentam a densidade efetiva perto da câmera sem
cortar os receptores. O centro é estabilizado na grade de texels a partir de uma
origem local persistente, reposicionada somente após 4096 unidades. Enquanto o
sol se move, as três cascatas são atualizadas como um conjunto para que mapas
adjacentes nunca representem direções solares diferentes.

Os shaders reconstruem um filtro tent 5x5 com nove comparações bilineares e
compensação pela inclinação do receptor, e misturam a visibilidade nas bordas das
cascatas. Materiais cutout usam a mesma textura e animação de UV do passe
colorido, com o limiar estável de 60/255 validado no `TestEngine`. O filtro opera
sobre resultados de comparação em vez de profundidades, portanto uma abertura
da textura não apaga o oclusor vizinho.

Como o cliente ainda submete a cena imediatamente, os casters vistos no frame
são reaproveitados no fim dele e recebidos no frame seguinte. A geometria
estática conserva referências aos recursos GPU; poses animadas são copiadas para
uma única arena linear por frame, sem uma alocação por personagem. O shadow map
projetado antigo permanece como fallback em interiores sem sol ou quando o
sistema direcional não pode ser ativado. A seleção é feita pelo modo do frame,
não pela validade transitória das cascatas. Assim, uma inicialização ou rebase
não reinsere o círculo de `bshadow.bmp` sob players e NPCs enquanto o CSM é o
sistema selecionado. A latência de um frame da cena imediata desaparece quando
`RenderWorldSnapshot` preparar todos os passes antes do desenho colorido.

A participação de players e NPCs no passe direcional é independente do
`D3DRENDERSTATE_ZWRITEENABLE` herdado. Esse estado controla a composição do
passe colorido legado e pode estar desligado ao entrar no desenho seguinte; ele
não descreve se a entidade física projeta sombra. A passagem sólida do ator é
identificada pelo ajuste de alfa do próprio `smRender`, enquanto invisibilidade,
after-images e cópias projetadas, que usam alfa negativo, ficam fora da lista de
casters. A telemetria separa casters estáticos e de atores para tornar uma perda
desse caminho visível em captura de performance.

Objetos estáticos animados também são mantidos como casters dentro de uma região
limitada ao redor da câmera mesmo depois de saírem das células visíveis. O
frustum de cada cascata faz o descarte final. Assim, uma construção fora da tela
continua projetando a parte da sombra que ainda atravessa o chão visível sem
obrigar a atualização de todos os objetos carregados no mapa.

`DrawPatShadow` não é somente um passe de sombra: ele também conclui overlays de
armas, escudos, efeitos de expansão e pegadas. Por isso ele continua sendo
executado; somente o trecho da sombra projetada é desativado quando as cascatas
estão ativas para o frame. No OpenGL, o passe de profundidade restaura o VAO recebido e a UI
possui seu próprio VAO, impedindo que sombras, HUD e cursor dependam do estado
residual de outro passe.

Lotes opacos contíguos compartilham um draw no passe de sombra. Textura e alfa
continuam sendo avaliados separadamente somente para materiais cutout. Isso
remove atualizações redundantes de constantes e draws por material de cada ator
nas três cascatas, sem alterar a cobertura autorada. O bias do receptor é
0,00022 e o bias de rasterização volta aos valores pequenos validados pelo
`TestEngine`; os valores maiores usados anteriormente causavam perda de contato
e silhuetas grossas.

A atenuação desta primeira integração reproduz o domínio de cor e a queda
quadrática do renderer original. Normais, luz direcional, materiais físicos e
sombras entram sobre esse contrato; eles não substituem as regras atuais de
ativação noturna ou de efeitos.

## Auditoria de qualidade e desempenho de setembro de 2026

Esta auditoria separa defeitos já corrigidos de trabalho necessário para a meta
de qualidade. MSAA e shadow-map filtering resolvem problemas diferentes: 4x
MSAA suaviza cobertura das arestas da geometria no framebuffer, enquanto a
qualidade das sombras depende da densidade das cascatas, estabilidade da matriz,
bias e filtro PCF.

| Item auditado | Evidência | Estado | Próxima condição de aceite |
|---|---|---|---|
| Sombra circular de atores | O asset decodificado `bshadow.bmp` corresponde exatamente ao círculo visto sob players/NPCs | Corrigido: fallback escolhido pelo modo do frame | Nenhum decal circular durante CSM ativo; silhueta animada segue a mesma matriz do cenário |
| Bias solar | Cliente usava 0,0008 no receptor e `DepthBias=700` no D3D11; referência validada usa 0,00022 e 30 | Corrigido e igualado entre backends | Sem acne contínua, peter-panning ou perda de contato nos três níveis |
| Densidade do CSM | 2048² e guard bands largos reduziam a densidade perto da câmera | Perfil alto elevado a 3072² e volumes apertados; fallback 2048² | Capturas de movimento sem bandas ou ondas visíveis na distância de jogo |
| Custo de submissão das sombras | Cada material opaco gerava draw e upload de constantes em cada cascata | Corrigido: lotes opacos contíguos são agrupados | Telemetria deve confirmar redução de `shadowDraws` sem reduzir `shadowTris` válidos |
| MSAA OpenGL | Janela real solicita 4x, consulta `GL_SAMPLE_BUFFERS/GL_SAMPLES` e recua para 1x se o driver rejeitar | Implementado | Expor perfil no menu e guardar o valor efetivo no diagnóstico do usuário |
| MSAA D3D11 | Cena usa alvo multiamostrado e `ResolveSubresource`; swapchain permanece single-sample | Implementado | Expor perfil no menu e medir custo por resolução |
| Limite de frames | Apresentação dormia junto com o tick de 14 ms e segurava a seção crítica principal durante a espera | Corrigido na base: apresentação limitada a 144 Hz fora do lock, simulação preservada sem mudar sua cadência | Interpolar câmera, poses e efeitos entre snapshots; validar frame pacing no percentil 99 |
| Medição de GPU | Estatísticas atuais medem CPU e contadores, sem timestamp por passe | Pendente | Timestamp queries para shadow, world, transparências, pós e UI nos dois backends |
| Atualização do CSM | As três cascatas redesenham toda a lista de casters em cada apresentação | Pendente e principal risco para 144 FPS | Separar cache estático e casters dinâmicos; invalidar por movimento/luz sem reintroduzir passos solares |
| Estrutura do frame | Cena ainda é desenhada no momento das chamadas do gameplay | Pendente | `RenderWorldSnapshot`, culling global, ordenação e grafo de passes antes da rasterização |
| Atores em multidão | Há GPU skinning, mas uma submissão e paleta por ator/parte | Pendente | LOD de sombra, compartilhamento de pose distante e instancing medidos com 100/300/600 atores |
| Luzes locais | CPU escolhe até oito luzes por lote | Ponte funcional | Forward clustered com listas por tile/cluster e orçamento de sombras locais |
| Antialiasing temporal | Não há vetores de movimento nem histórico temporal de geometria/sombra | Pendente | TAA opcional após snapshots interpolados; rejeição de histórico para animação e transparências |
| Cor e materiais | Materiais legados preservados, PBR ainda não é o caminho principal do cliente | Pendente | Linear/sRGB explícito, HDR interno, BRDF, IBL, normal/ORM/emissivo e tone mapping |

A meta de apresentação é 144 FPS, limitada pela frequência do monitor quando
VSync está ativo. O orçamento por frame é 6,94 ms. A simulação preserva o passo
legado de 14 ms (aproximadamente 71,43 Hz, historicamente chamado de 70 FPS),
também usado pelo servidor; alterar esse passo afetaria movimento, rede, skills e
animações. A apresentação deve consumir dois snapshots e interpolar seus
estados. Até essa interpolação entrar, o renderer pode apresentar a 144 Hz, mas
poses e câmera ainda recebem novos estados no passo legado.

Os critérios mínimos de performance são: média abaixo de 6,0 ms de GPU e CPU de
render para reservar margem; percentil 99 abaixo de 6,94 ms; nenhuma leitura
síncrona de GPU no frame normal; e cenários repetíveis com 100, 300 e 600 atores,
luzes noturnas e efeitos. A resolução de sombra, quantidade de luzes com sombra,
LOD de atores e efeitos precisam de orçamentos independentes. A qualidade pode
degradar por prioridade estável quando o orçamento estourar, sem reduzir a taxa
da simulação ou ocultar entidades próximas.

## Luzes autoradas nos mapas

`smLIGHT3D` já contém posição, cor, alcance e flags. O parser de mapas reconhece
luzes dinâmicas, noturnas, de lente e de objeto. O novo caminho deve preservar
dois resultados distintos da mesma fonte:

1. A textura animada/trocada e o sprite de glow continuam como emissivo visual.
2. A luz é inserida na lista espacial do frame e ilumina geometria e atores.

`smLIGHT_TYPE_NIGHT` só contribui quando a transição noturna existente a ativa.
A intensidade acompanha o mesmo fator usado hoje durante crepúsculo e clima.
A cor do arquivo permanece autorada: masmorras podem usar outra paleta sem uma
regra especial no shader. `scDYNLIGHT` entra pelo mesmo contrato como luz
temporária, com duração e alcance fornecidos pelo efeito.

Uma fonte luminosa não implica automaticamente uma sombra. A lista visível pode
conter muitas luzes; o agendador escolhe poucas fontes com sombra usando
influência na câmera, área de tela, distância, estabilidade e prioridade
autoral. A seleção usa histerese para evitar que mapas de sombra pisquem entre
duas lâmpadas de pontuação semelhante.

Lâmpadas direcionadas devem receber orientação e ângulo de cone no formato novo
e usar uma região 2D do atlas. Luzes pontuais verdadeiras precisam de seis faces
de cubemap e ficam reservadas a poucas fontes importantes. Gerar seis passes
para cada lâmpada da cidade não é um custo aceitável.

## Cena e fila por frame

O gameplay publica identificadores e estado. A camada de cena resolve os
recursos e produz registros compactos:

```text
RenderWorldSnapshot
  camera + viewport + environment
  static instances
  skinned instances
  local lights
  decals and projected effects
  transparent effects
  UI draw list
```

Cada instância referencia mesh, material, transformação, bounds, pose e flags;
ela não contém ponteiros serializados de assets. A preparação executa, nesta
ordem:

1. frustum culling por entidade;
2. escolha de LOD por tamanho projetado e importância;
3. occlusion culling conservador para blocos estáticos e multidões;
4. construção das listas de luz por tile/cluster;
5. seleção e atualização dos casters de sombra;
6. ordenação de opacos por pipeline, material e mesh;
7. ordenação de transparências preservando as regras que dependem de ordem.

O destino recomendado é forward clustered. Ele atende MSAA, materiais opacos e
transparentes no mesmo modelo de luz e evita o custo de memória de um G-buffer
grande. O fallback OpenGL 3.3 pode construir listas de tiles na CPU; um caminho
de compute requer OpenGL 4.3 ou D3D11. A escolha final desse mínimo deve ser feita
com medições em hardware, sem criar dois resultados visuais diferentes.

## Grafo de passes

O frame alvo possui passes explícitos:

1. atualização necessária dos mapas de sombra direcionais e locais;
2. depth prepass quando a medição demonstrar ganho em cenas com alto overdraw;
3. opacos e cutouts com iluminação clustered;
4. decals e efeitos projetados;
5. transparências, água e partículas;
6. emissivos e coleta de bloom;
7. exposição, tone mapping, bloom e resolve de antialiasing;
8. UI em espaço de cor correto, após o tone mapping.

MSAA resolve bordas geométricas, mas não resolve sozinho shimmer de foliage,
normal maps e detalhes subpixel. Alpha-to-coverage e uma opção temporal podem
ser avaliados depois que vetores de movimento e histórico estável existirem.

## Sombras

As três cascatas direcionais já integradas formam a base do passe solar. A etapa
seguinte separa casters estáticos e dinâmicos no snapshot retido, elimina a
latência da ponte imediata e só reutiliza uma cascata distante quando câmera,
casters e direção da luz permanecerem dentro dos limites de estabilidade.

Personagens usam níveis de sombra:

- próximos: mesh animada no mapa direcional e, quando selecionada, luz local;
- médios: LOD de sombra ou atualização intercalada;
- distantes: somente cascata direcional simplificada;
- fora de contribuição visual: sem submissão de sombra.

Perfis iniciais para medição, não garantias de desempenho:

| Perfil | Cascatas solares | Luzes locais com sombra | Resolução local máxima |
|---|---:|---:|---:|
| Médio | 3 | 2 | 512 |
| Alto | 3 | 4 | 1024 |
| Ultra | 4 | 8 | 1024–2048 |

O atlas, a frequência de atualização e o número de casters possuem orçamento de
tempo e memória. Reduzir a qualidade segue prioridades estáveis, sem alterar a
simulação ou a distância em que o servidor envia entidades.

## Personagens em escala de MMO

`OTHER_PLAYER_MAX` permite 1024 slots, mas isso não significa desenhar 1024
personagens completos com todos os efeitos. A cena deve manter interesse e
representação separados:

- entidades fora do frustum não geram draw calls;
- tamanho projetado decide mesh, materiais, animação e sombra;
- partes de equipamento que compartilham mesh/material podem usar instancing;
- paletas iguais ou animações distantes podem compartilhar amostras;
- efeitos possuem limites por importância e área de tela;
- nomes e UI usam culling e agregação próprios.

Não se deve esconder jogadores próximos para cumprir um número de FPS. O
sistema reduz custo de detalhes e efeitos distantes de maneira previsível e
configurável.

## Remoção de DirectX 7/8

As constantes Direct3D presentes no código são hoje uma linguagem intermediária
acidental. A remoção ocorre nas fronteiras, nesta ordem:

1. criar `MaterialDescriptor`, `BlendMode`, `DepthMode`, `CullMode`,
   `TextureOperation` e `SamplerDescriptor` independentes de API;
2. converter `smMATERIAL` para esse descritor uma vez ao carregar o asset;
3. fazer a fila referenciar somente materiais modernos e chaves de pipeline;
4. migrar partículas, água, UI e efeitos projetados para comandos tipados;
5. remover chamadas `SetRenderState`/`SetTextureStageState` do gameplay;
6. apagar enums, structs pre-transformadas e emulação D3D7 quando não houver
   consumidores;
7. remover DirectDraw/DirectX 8 dos projetos e pacotes antigos restantes.

Durante a conversão, valores `D3DTOP_*` e `SMMAT_BLEND_*` são dados de entrada.
Eles não atravessam o frame e não fazem parte do novo formato de asset. SMD2,
SMB2 e seus sucessores gravam operações e texturas por identificadores
explícitos, nunca ponteiros locais.

## Materiais e qualidade de imagem

O formato novo deve declarar explicitamente base color, normal, ORM
(occlusion/roughness/metallic), emissivo, alpha mode e fatores escalares. Uma
convenção como `_r` pode ser aceita pela ferramenta de importação, mas o runtime
não procura arquivos por sufixo durante o frame. A ferramenta resolve a
convenção, valida dimensões/espaço de cor e grava a referência final.

O caminho PBR exige também:

- texturas base color/emissivo em sRGB e mapas de dados em linear;
- tangentes consistentes e normal maps validados;
- alvo HDR, exposição e tone mapping antes de bloom;
- probes de reflexão/IBL autorados por região;
- fallback definido para os materiais antigos já iluminados nos vértices.

Sombras e normal maps sem esse contrato podem aumentar contraste e artefatos,
mas não produzem uma imagem fisicamente coerente.

## Medição e critérios

`DevRenderStatistics=on` (ptReg.rgx) registra uma janela de 120 frames com tempo de CPU do
renderer, submissões de cenário/atores, draw calls de mundo, lotes testados e
rejeitados, triângulos, comandos de UI, memória residente de texturas, cascatas
atualizadas, draws e triângulos de sombra. Esse é o primeiro nível de
observabilidade. Timers GPU por pass e contadores de casters devem ser
adicionados ao render graph.

As comparações usam a mesma build, backend, resolução, câmera, rota, horário,
clima e população. Cenários mínimos:

- Ricarten de dia e à noite, com todas as lâmpadas;
- masmorra com luzes coloridas;
- floresta com foliage e monstros;
- 1, 50, 100, 300 e 500 personagens visíveis em uma cena sintética;
- combate com partículas, transparências e múltiplas fontes temporárias.

Para 60 FPS o frame completo possui 16,67 ms; para 120 FPS, 8,33 ms. O projeto
deve orçar CPU, sombras, opacos, transparências e pós-processamento dentro desses
limites e reduzir qualidade antes de ultrapassar persistentemente o orçamento.
Somente medições numa GPU suportada podem sustentar uma afirmação de ganho de
FPS.

Em 2026-09-15, um microbenchmark OpenGL 3.3 core na NVIDIA GeForce GTX 1050 Ti
(driver 580.178.04) executou cinco amostras alternadas após aquecimento, com 12
frames de 1.000 draws e `glFinish` ao final de cada amostra. Reconfigurar e
desabilitar os 10 atributos do cenário em cada draw teve mediana de 4,861 ms;
usar um VAO já preparado por recurso teve mediana de 1,143 ms. O runtime passou
a conservar esse layout nos recursos de cenário e atores. Este resultado mede
somente o custo isolado de submissão/execução desse padrão, não FPS do jogo.

Os projected primitives e efeitos também deixaram de transportar valores crus
de `D3DTOP_*` e `D3DTA_*` até os backends. A fachada `RenderDevice` traduz o
estado legado quando recebe `SetRenderState`/`SetTextureStageState`; o contrato
do frame usa operações, argumentos, culling, sampling e endereçamento tipados.
O OpenGL conserva os 14 atributos dessa geometria em um VAO próprio. No mesmo
hardware e metodologia acima, configurar/desabilitar esses atributos em 12.000
draws teve mediana de 6,511 ms, contra 1,221 ms usando o VAO. O diretório de
headers do SDK DirectX 8 também foi retirado dos include paths CMake: D3D11 usa
o SDK atual da plataforma, e o backend OpenGL não depende mais desse pacote.

No mesmo ensaio, trocar a sobrescrita do UBO pequeno por regiões paginadas com
`glBindBufferRange` aumentou a mediana de 4,414 ms para 48,447 ms. Essa tentativa
foi rejeitada e não integra o runtime; o dado fica registrado para impedir que a
mesma hipótese seja reaplicada sem um perfil diferente de hardware/carga.

## Sequência de entrega

1. telemetria de CPU/draw calls e cenas reproduzíveis;
2. snapshot de ambiente sincronizado e descritores de material tipados;
3. fila de opacos/cutouts sem alterar o resultado visual;
4. culling de entidade, LOD, cache de animação e redução de estado;
5. luzes locais sem sombra usando lista espacial;
6. CSM direcional e agendador de sombras locais;
7. HDR, emissivo, bloom e tone mapping;
8. normal/ORM/PBR e probes de reflexão;
9. migração de transparências, água, partículas e projected primitives;
10. remoção final da emulação e das dependências DirectX 7/8.

As etapas 2 a 4 são a fundação. Implementar primeiro um conjunto grande de
efeitos no fluxo imediato aumentaria o número de passes e draw calls que depois
precisariam ser reescritos.
