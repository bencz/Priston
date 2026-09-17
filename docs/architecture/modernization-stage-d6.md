# D6 — Decomposição mecânica de character.cpp

Branch: `modernization/stage-d6-actor-components`.
Base: D4/D5 aprovadas pelo usuário, integradas e publicadas na `main` pelo merge
`9c1aec0`. O conteúdo de `character.cpp` nessa base corresponde ao commit
`48105db`, identificado no manifesto para permitir conferência dos trechos.

## Entrega

`game/actors/character.cpp` passou de 15.732 para 11.722 linhas. Foram extraídas
64 definições de funções (62 nomes, incluindo duas sobrecargas), sem modificar
seus corpos. A classe `smCHAR`, suas declarações públicas e seu layout permanecem
em `game/actors/character.h`.

| Novo arquivo | Responsabilidade existente movida |
| --- | --- |
| `game/actors/ActorLoading.cpp` | Fila de carregamento, execução do loader, inicialização/fechamento de padrões, liberação de smDPAT e ligação de modelos ao ator |
| `game/actors/ActorLifecycle.cpp` | Construtor, destrutor, Init e Close de smCHAR |
| `game/actors/ActorEquipment.cpp` | Pontos de arma/ataque, associação de modelos e SetTool |
| `game/actors/ActorMovement.cpp` | Posição, destinos, ação, movimento angular e alternância andar/correr |
| `game/actors/ActorAnimation.cpp` | Árvore de ossos, padrões dinâmicos, seleção de movimentos e animação de fala |
| `presentation/actors/ActorRender.cpp` | Câmera existente, projeção, retrato de fala, blink, VirtualDraw, Draw e DrawShadow |
| `presentation/actors/ActorEffects.cpp` | Fumaça, efeitos nas mãos, marcas de gelo, buffers e desenho de motion blur |
| `presentation/ui/ActorHud.cpp` | Barras de estado e carregamento de skill |
| `game/items/WorldItem.cpp` | Métodos de scITEM: ciclo de vida, posição, recebimento e desenho de itens no chão |

A localização em `presentation` identifica o domínio predominante; não torna os
métodos puros nem muda quando são executados. Por exemplo, a expiração de itens
continua no mesmo ponto de `scITEM::Draw`, e o loader continua sendo chamado da
mesma forma síncrona por `CreateLoaderThread`. Não foram introduzidas threads,
novos estágios de renderização ou alteração da ordem de draws.

## Estado, dependências e ownership

- As instâncias `smBipPattern` e `smPattern`, a fila de loading, os contadores,
  a seção crítica, tabelas de equipamentos, nomes de ossos e demais globais
  continuam definidos em `character.cpp`. Sua ordem de construção não mudou.
- `ActorLoadingState.h` contém o mesmo layout de `smDATALOADER`, as mesmas
  constantes de capacidade/máscara e declarações emprestadas do estado da fila.
- `ActorInternalState.h` declara as globais de fala e associação de equipamentos
  usadas pelos métodos extraídos. Não define cópias nem novos proprietários.
- `ActorRenderSupport.h` declara helpers já existentes e os ângulos/cores
  compartilhados entre produtores gráficos. Não introduz uma nova API de backend.
- Os sete buffers/identificadores `static` de motion blur acompanharam seus
  únicos usuários para `ActorEffects.cpp`. Seus tipos são triviais, sem
  construtores; continuam com inicialização estática em zero e ligação interna.
- Os seis macros de distâncias, barras e tempo de item acompanharam os usuários,
  preservando exatamente os valores. As demais definições permanecem na origem.
- As novas unidades preservam a sequência de includes original. Reduzir os
  agregadores e dependências transitivas é uma tarefa posterior; a extração não
  afirma resolver todo o acoplamento.

Nenhuma regra, fórmula, RNG, formato de pacote/arquivo, asset ou shader mudou.
Nenhum arquivo de TestEngine foi alterado. Não foram usados subagentes e não há
novas pastas vazias.

## Validação

O [manifesto](stage-d6-source-extractions.json) contém origem, destino, símbolo,
linha de origem, tamanho e SHA-256 de cada bloco, além dos macros movidos.

- Os 66 blocos extraídos (64 funções, buffers privados e layout da fila) foram
  conferidos byte a byte com a origem. Retirados os blocos/macros registrados e
  os dois novos includes, o restante de `character.cpp` também é idêntico.
- As funções foram comparadas após pré-processamento GNU/Linux, nos dois papéis:
  os corpos resultantes são idênticos. Isso também verifica a expansão dos macros
  e condicionais ativos, além da simples identidade do texto original.
- Cliente e servidor Linux Release compilaram e fizeram link.
- A auditoria do compile database confirmou os targets e todas as definições
  anteriores. As nove novas unidades têm os mesmos dois papéis e flags de
  `character.cpp`; nenhuma foi movida implicitamente para PristonEngine.
- 42/42 testes CTest passaram em OpenGL offscreen por software.
- MinGW x64: 20/20 checagens sintáticas, correspondentes às nove unidades novas
  e à origem, com definições D3D11 de cliente e servidor. Não é um build/link
  nativo Windows nem cobre variantes regionais desabilitadas.

Não há ganho de FPS atribuído a esta reorganização. Validação em jogo ainda deve
cobrir seleção/login, movimento, troca de equipamentos/modelos, animações/fala,
sombras, efeitos, barras e itens no chão, incluindo expiração e carregamento.
A D6 foi aprovada pelo usuário e integrada/publicada na main no merge `f28c3f5`.

## Próxima fronteira

O arquivo restante ainda reúne `smCHAR::Main`, combate, eventos de skills,
replicação/recebimento de movimento e auxiliares de clãs. As próximas extrações
precisam mapear o estado compartilhado desses blocos e preservar seus pontos de
chamada. Não separar `_W_SERVER` em árvores de executáveis.
