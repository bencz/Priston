# Modernização do renderer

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
aplicaram as regras existentes do jogo. O futuro bloco de constantes direcionais
e de ambiente deve ser derivado, uma vez por frame, de:

- `dwGameWorldTime + dwGameTimeOffset`, sincronizado pelos pacotes do servidor;
- `NightDayTime` e a transição suavizada em `DarkLevel`;
- `WeatherMode`, `DarkLevel_Fix`, estado do campo e overrides de `HoSky`;
- cor de fundo/neblina que já representa o mapa e o clima ativos.

O renderer não avança relógio próprio. A direção e cor do sol, lua, intensidade
ambiente, neblina, exposição e força das sombras são derivadas dessas entradas.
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

Os halos de lâmpadas consultam a profundidade de forma assíncrona e distribuída
entre quadros. A consulta mede amostras cobertas em uma pequena área, normaliza
pelo MSAA efetivamente ativo e alimenta uma transição temporal contínua. A
passagem parcial atrás de paredes e outras bordas deixa de alternar uma resposta
binária visível/oculta, sem introduzir leitura síncrona da GPU.

A atenuação desta primeira integração reproduz o domínio de cor e a queda
quadrática do renderer original. Normais, luz direcional, materiais físicos e
sombras entram sobre esse contrato; eles não substituem as regras atuais de
ativação noturna ou de efeitos.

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

As três cascatas direcionais do experimento são uma base útil, após integrar a
cena real. O agendador separa casters estáticos e dinâmicos. A cascata próxima
pode atualizar todo frame; cascatas distantes e geometria estática podem ser
atualizadas com menor frequência quando sol e câmera mudarem pouco.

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

`PRISTON_RENDER_STATS=1` registra uma janela de 120 frames com tempo de CPU do
renderer, submissões de cenário/atores, draw calls de mundo, lotes testados e
rejeitados, triângulos, comandos de UI e memória residente de texturas. Esse é o
primeiro nível de observabilidade. Timers GPU por pass e contadores de uploads,
trocas de pipeline/material e casters devem ser adicionados ao render graph.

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
