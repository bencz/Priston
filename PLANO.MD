# Modernização e organização do Priston: renderização, desempenho e segurança

## 1. Objetivo e diagnóstico confirmado

Regra absoluta: preservar o funcionamento do jogo. Não alterar fórmulas, danos, recompensas, colisões, RNG, limites de jogadores, autoridade do servidor, protocolos ou cadência da simulação. Manter os
condicionais _W_SERVER e os arquivos compartilhados, organizando por domínio, sem separar a implementação em árvores de cliente e servidor.

A referência de desempenho será i9-11900K + GTX 1050 Ti, 1920×1080, MSAA 8x e 100 atores visíveis com combate. Validar Linux e Windows x64, com OpenGL 4.5 e D3D11. Preservar a identidade visual e os assets
atuais.

“144 FPS mínimos” será medido como 1% low ≥ 144 FPS, acompanhado de média e tempos p95/p99. A qualidade permanecerá fixa: se a referência não alcançar a meta após as otimizações, apresentar os limites medidos
e o hardware necessário, sem reduzir qualidade silenciosamente.

A inspeção encontrou:

Área               Estado confirmado
━━━━━━━━━━━━━━━━━  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Organização        Aproximadamente 436 mil linhas em 613 arquivos C/C++; o maior arquivo tem 36 mil linhas.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Renderização       Backends OpenGL/D3D11 reais, GPU skinning, recursos persistentes, descarte de lotes e consultas de visibilidade assíncronas já existem.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Fluxo do quadro    Submissão ainda imediata; as sombras são atualizadas depois do passe colorido, que utiliza o resultado anterior.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Medição            Estatísticas atuais não medem tempo por passe na GPU e encerram a medição de CPU antes da apresentação. VSync é forçado e existe outro limitador de apresentação.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Sombras            Três cascatas, filtro PCF e descarte estático por volume já implementados. Não foi confirmado um erro geral de coordenadas entre GLSL e HLSL.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Memória            lpAttackDamageList usa new[] com liberações por delete, inclusive em encerramento de personagens e do castelo.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
64 bits            O build já exige x64; INX/SMD/SMB possuem conversões de formatos fixos. Falta auditar integralmente as fronteiras restantes.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
SIMD               SSE/SSE2/SSE4.1 estão em execução. AVX2 é detectado, mas não possui kernels correspondentes; a opção para desabilitar SIMD não controla efetivamente todos os caminhos.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Rede               O transporte com threads prevê 600 workers no servidor. A compatibilidade POSIX percorre sockets e consulta cada um individualmente.
─────────────────  ─────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Testes             Apenas cinco testes estão registrados no build atual; vários testes antigos referenciam uma arquitetura que já não corresponde ao projeto.

Achados dos agentes serão classificados como confirmados no caminho ativo, defeitos em caminhos inativos ou hipóteses de desempenho. Código comentado, arquivos excluídos do build e funções sem chamadores não
serão apresentados como falhas atuais.

## 2. Organização por domínio e contratos internos

Estrutura física pretendida:

  src/
    app/                    bootstrap, ciclo principal e integração
    core/                   tipos, matemática, SIMD e diagnóstico
    platform/               serviços Linux/Windows e integração SDL
    assets/
      legacy/               codecs INX/SMD/SMB e demais formatos existentes
      models/               recursos e caches de modelos
      textures/             decodificação e recursos de imagens
      animation/            avaliação de poses e paletas
    render/
      scene/                captura da cena, visibilidade e comandos
      passes/               sombras, mundo, transparências e composição
      materials/            contratos de materiais
      resources/            buffers, texturas e gerenciamento de vida útil
      shaders/glsl/
      shaders/hlsl/
      backends/opengl/
      backends/d3d11/
    presentation/
      ui/
      effects/
      audio/
    game/
      actors/
      world/
      combat/
      skills/
      items/
      quests/
      social/
    network/
      transport/
      protocol/
      dispatch/
    persistence/
    compat/                 adaptadores temporários



A localização de um domínio não determina o executável. Fontes compartilhadas continuarão compiladas com as definições de cada papel, preservando seus condicionais.

As extrações principais serão:

- OnSever.cpp: bootstrap, sessões, despacho, persistência, mundo e serviços dos domínios. Manipuladores de regras serão movidos sem reescrever suas decisões.
- character.cpp: recursos de personagens, carregamento, ciclo de vida, movimento, animação e apresentação, mantendo a interface inicial de smCHAR.
- netplay.cpp: montagem de mensagens e manipuladores por domínio, conservando opcodes, sequência e ponto de despacho.
- Renderização: separar integração com o jogo, gerenciamento de recursos, fontes, superfícies, tradução de estados e execução dos passes.

Cada lote de reorganização terá um mapa origem→destino, símbolos públicos, dependências, condicionais e proprietários dos recursos. Substituir o inventário por GLOB por listas explícitas, preservando
exatamente a participação atual nos dois executáveis.

Manter C++17 nesta etapa. Usar classes para responsabilidades e recursos com vida útil definida; RAII para buffers, sockets, threads e objetos GPU. Usar dados contíguos nos caminhos intensivos. Não introduzir
hierarquias extensas, virtualização por entidade ou shared_ptr indiscriminado.

Estruturas submetidas a memcpy, ZeroMemory ou serialização permanecerão triviais até que todos os seus usos sejam migrados. Movimentação de arquivos, alterações de comportamento técnico e otimizações ficarão
em mudanças separadas.

## 3. Implementação, em ordem

### Etapa A — Baseline, instrumentos e proteção das regras

Registrar o estado atual, incluindo as alterações locais já validadas. Atualizar o inventário de fontes ativas e adaptar os testes úteis à arquitetura real.

Introduzir:

- FrameMetrics: atualização, preparação, submissão, espera de GPU e apresentação separadas.
- Consultas GPU assíncronas por passe: cascatas, mundo, efeitos, pós-processamento e UI.
- Contadores de alocações, uploads, bytes transferidos, draws, mudanças de estado, seleção de luzes e utilização de memória.
- Captura/reprodução de cenas de apresentação, sem gerar ações ou alterar o servidor.

Os resultados identificarão executável, revisão, GPU/driver, backend, resolução, MSAA efetivo, população e configuração visual. A referência de desempenho exigirá driver e GPU reais; execução por software
servirá apenas para testes funcionais.

### Etapa B — Memória e fronteiras 64 bits

Corrigir primeiro as liberações incompatíveis do array de danos, auditando conjuntamente proprietários, referências emprestadas e encerramento do castelo. Preservar conteúdo, tamanho e processamento dos
danos.

Estender a análise para arrays, limites, recursos GPU, carregamento, efeitos, filas e encerramento de serviços. Corrigir caminhos inativos sem reativá-los inadvertidamente. Defeitos que exigirem decisões
sobre regras serão documentados e excluídos desta intervenção.

Consolidar codecs com inteiros de largura fixa, offsets validados e separação entre representação em memória e representação persistida. Manter os layouts binários existentes; um campo de 32 bits no arquivo
não impede um processo x64.

Não ampliar campos de pacote para acomodar ponteiros. Dados locais usarão referências ou identificadores internos apropriados; o formato transmitido permanecerá igual. Checksums e cópias baseados em sizeof de
estruturas nativas serão rastreados antes de qualquer alteração.

### Etapa C — Apresentação e preparação da cena

Separar o controle da apresentação do avanço do jogo. Preservar exatamente o passo existente de 14 ms, inclusive arredondamentos e política atual de atualização.

Substituir VSync obrigatório e limitador duplicado por uma configuração única de apresentação: sincronizado, limitado ou livre para benchmark.

Introduzir três contratos internos:

- RenderFrameScene: câmera, ambiente já resolvido pelo jogo, poses, luzes, recursos e geometria do quadro.
- DrawPacket: geometria, material, constantes e restrições de ordenação.
- RenderPassPlan: passes, alvos, dependências e transições explícitas.

A captura conservará a ordem e os efeitos colaterais das chamadas existentes. Somente os dados capturados poderão ser processados em paralelo; workers de renderização não modificarão objetos do jogo.

Executar sombras a partir das mesmas poses e do mesmo ambiente utilizados pelo mundo naquele quadro. Depois executar mundo, transparências/efeitos, composição, retratos e UI, com barreiras explícitas para
operações especiais.

### Etapa D — Shaders, sombras, iluminação e efeitos

Mover GLSL/HLSL para arquivos próprios e incorporar suas fontes ao executável durante o build, evitando dependência do diretório de execução. Manter declarações de constantes verificáveis por offsets,
tamanhos e testes de ambos os backends.

Preservar inicialmente os materiais autorados, operações de textura, alfa, neblina e interpretação de cores. A evolução visual será de estabilidade, precisão e acabamento; HDR/PBR e novos assets não fazem
parte desta etapa.

Para sombras:

- Manter inicialmente três cascatas de 3072² e o filtro atual no perfil de referência.
- Eliminar a defasagem de quadro com a preparação antecipada da cena.
- Reutilizar poses e listas de visibilidade; construir listas por cascata antes dos draws.
- Validar bounds animados e casters fora da tela que ainda afetam receptores visíveis.
- Tratar transições, contato, superfícies inclinadas, folhagem e movimento solar com capturas reproduzíveis.
- Reutilizar resultados estáticos apenas quando matriz, geometria, material e animação de opacidade permanecerem equivalentes.

Na iluminação, acelerar a busca das luzes existentes por índice espacial, preservando alcance, prioridade, desempate e resultado da seleção. Não inventar fontes nem alterar condições de ativação de mapas ou
habilidades.

Nos brilhos e efeitos, preservar consultas assíncronas, composição e ordenação. Remover trabalho duplicado, alocações transitórias e cópias desnecessárias sem reduzir emissores, alcance ou duração.

### Etapa E — Submissão GPU e CPU/SIMD

Adotar OpenGL 4.5 Core e D3D11, com verificação explícita das capacidades exigidas.

Separar constantes de quadro, material e objeto. Usar buffers de upload reutilizáveis: armazenamento persistente com fences no OpenGL e arenas dinâmicas com a disciplina apropriada de Map no D3D11. A
reutilização nunca poderá sobrescrever dados ainda consumidos pela GPU.

Ordenar somente grupos opacos cuja equivalência esteja comprovada. Preservar as restrições de transparências, efeitos, sky e UI. Aplicar instancing a recursos e materiais compatíveis, mantendo a pose de cada
instância.

Concentrar o dispatch SIMD em uma fronteira, com implementações escalares e especializadas em unidades de compilação próprias. Tornar a opção de desativação funcional.

Priorizar lotes de bounds/frustum, seleção de luzes, transformações de apresentação e preparação de paletas. Introduzir AVX2 somente nos kernels medidos e habilitá-lo após ganho reproduzível, sem regressão no
quadro. Não habilitar ISA avançada nem fast-math globalmente.

Cálculos relacionados à simulação exigirão equivalência exata. Tolerâncias numéricas serão permitidas apenas em apresentação, com limites documentados e comparação visual.

### Etapa F — Transporte de rede

Criar TransportService, ConnectionState e eventos de transporte independentes dos manipuladores do jogo.

Implementar:

- Linux: epoll com notificações por nível e despertar por eventfd.
- Windows: IOCP, operações sobrepostas e cancelamento com vida útil controlada.
- Uma thread de serviço de I/O por processo inicialmente; os manipuladores continuarão no ponto de despacho existente.

Preservar FIFO por conexão, enquadramento, criptografia, limites, leituras/escritas parciais, notificações e critérios de timeout. Buffers e operações pendentes terão proprietário explícito e proteção contra
reutilização de uma conexão já encerrada.

Substituir suspensão/retomada de workers por espera em eventos. Encerrar cooperativamente: solicitar parada, cancelar operações, consumir conclusões pendentes, juntar a thread e liberar recursos.

Não implementar kqueue nesta entrega, pois a validação obrigatória escolhida é Linux/Windows. Não aumentar os limites atuais de conexões.

### Etapa G — Remoção da fachada DX7/8

Migrar produtores gradualmente para os comandos tipados: UI, efeitos, primitivas projetadas, mundo e personagens. Usar os adaptadores apenas durante a transição.

A conclusão exige que os caminhos ativos deixem de depender de estados, FVF, superfícies e chamadas DX7/8. A interpretação de arquivos antigos continuará em codecs próprios, com nomes e tipos de formato, sem
restaurar dependências gráficas antigas.

## 4. Validação e critérios de aceite

Frente                  Validação obrigatória
━━━━━━━━━━━━━━━━━━━━━━  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Regras                  Reprodução de entradas e comparação de estado, RNG, dano, movimento, inventário e mensagens; nenhuma diferença funcional introduzida.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Arquivos e protocolo    Fixtures dos formatos existentes, tamanhos/offsets, leitura e escrita compatíveis, arquivos truncados e contagens inválidas.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Memória                 ASan/UBSan onde suportados; criação/destruição, login/logout, troca de mapa, efeitos, inventário e encerramento do castelo.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Concorrência            Testes direcionados com TSan no Linux e encerramento sob operações pendentes; nenhum acesso a recursos após liberação.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
SIMD                    Comparação escalar/especializada com negativos, extremos, alinhamento e aliasing; builds com dispatch habilitado e desabilitado.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Renderização            Linux/OpenGL e Windows/OpenGL/D3D11; céu, neblina, UI, transparência, contato de sombras, cascatas e atores próximos/distantes.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Rede                    Fragmentação, múltiplos pacotes por leitura, envio parcial, desconexão e reutilização de sockets; cargas de 64, 256 e até o limite configurado atual.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Desempenho              Cinco execuções de 60 segundos após aquecimento, incluindo cidade, exploração e fixture com 100 atores e efeitos registrados.
──────────────────────  ───────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
Estabilidade            Uma hora de carga de rede e ciclos repetidos de mapa/recursos, com memória e filas estabilizadas.

Antes da otimização, congelar os manifests das cenas: assets, poses, câmera, efeitos, população, resolução e configuração. A fixture de multidão utilizará apresentação capturada e instâncias locais de
renderização, sem modificar regras ou persistência do servidor.

O aceite de desempenho exigirá 1% low ≥ 144 FPS em cada cena obrigatória, com MSAA 8x confirmado. Registrar também tempos por passe e picos de carregamento separadamente. Um fallback de MSAA ou de resolução
das sombras não contará como aprovação do perfil máximo.

Testar somente em janela. A validação D3D11 exigirá execução real no Windows; compilação ou testes por software não substituirão a confirmação visual e de desempenho.

## 5. Entregas e controle da migração

Cada etapa produzirá mudanças pequenas e revisáveis, compilação dos dois executáveis, evidência de compatibilidade e comparação antes/depois quando houver otimização.

Entregáveis:

- Mapa completo de domínios, fontes ativas/inativas, dependências e ownership.
- Registro de defeitos confirmados separado de hipóteses de otimização.
- Contratos de renderização, transporte e formatos persistidos.
- Fixtures, telemetria e relatórios reproduzíveis.
- Código organizado, com adaptadores temporários removidos após a migração dos chamadores.

A ordem será baseline → segurança → extrações mecânicas → preparação da cena → shaders/passes → otimizações medidas → transporte → remoção final dos adaptadores. Reorganização e mudança de algoritmo nunca
serão misturadas no mesmo lote.

A qualidade de acabamento e a meta de desempenho orientarão o trabalho; a conclusão será baseada nas medições e testes acima, sem prometer que técnicas avançadas ou SIMD, isoladamente, garantam 144 FPS.
