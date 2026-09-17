# D7 — Combate, skills e mensagens de atores

Branch: `modernization/stage-d7-actor-gameplay-domains`.
Aprovada pelo usuário, integrada e publicada na main pelo merge `5b27eec`.
A D6 foi aprovada, integrada e publicada na main pelo merge `f28c3f5`.
A referência de conteúdo para esta extração é `3800dd3`.

## Organização mecânica

`game/actors/character.cpp` passou de 11.722 para 3.503 linhas. Foram movidas
39 definições de funções para 11 unidades, preservando assinaturas, corpos,
condicionais, ordem interna, chamadas e estado. O `smCHAR::Main` continua inteiro
na origem e coordena as mesmas operações. Não há nova ordem de processamento.

| Destino | Blocos existentes |
| --- | --- |
| `game/combat/ActorAttack.cpp` | Resistência, teste de tiro, ShootingMain, PlayAttack e ataque por posição |
| `game/combat/ActorAttackEvents.cpp` | EventAttack |
| `game/combat/ActorAttackMessages.cpp` | XOR/reset da transmissão, SendTransAttack e contadores de proteção |
| `game/skills/shared/ActorSkillActivation.cpp` | ChargingSkill, BeginSkill e EndSkill |
| `game/skills/shared/ActorSkillEvents.cpp` | EventSkill, sem reordenar casos nem efeitos |
| `game/skills/monsters/MonsterSkillExecution.cpp` | BeginAttack_Monster, BeginSkill_Monster e EventSkill_Monster |
| `network/protocol/ActorPlayBuffers.cpp` | SavePlayBuff/2, MakePlayBuffFromPosi e MakePlayBuffFromRecvData |
| `network/protocol/ActorPlaySend.cpp` | Controle de atraso/distância e montagem/envio dos dados de movimento |
| `network/dispatch/ActorPlayReceive.cpp` | RecvPlayData/2 e aplicação de efeitos recebidos nos equipamentos |
| `network/protocol/ActorInfoMessages.cpp` | Montagem/aplicação/envio de informações de personagens |
| `game/social/clan/ActorClan.cpp` | UpdateCastleMasterClan e SetClanMaster_Player |

`ActorGameplayState.h` contém declarações emprestadas dos auxiliares e estado já
existentes. Os quatro macros compartilhados (`DISP_DAMAGE`,
`SUCCUBUS_CURSE_TIME`, `PKMODE_ABSORB`, `AGING_SUB_LEVEL`) foram movidos com os
mesmos valores. Contadores, tabela de Shadow Master, caches e demais globais
continuam definidos na unidade original; nenhuma instância foi duplicada.

Os novos arquivos mantêm a sequência de includes anterior. Métodos colocados em
`network` ainda acessam o jogo diretamente: essa localização organiza o código,
não significa que o protocolo já esteja isolado, modernizado ou convertido para
outro formato. `SendTransAttack` ficou em combate porque também calcula/aplica
regras. Todos os arquivos permanecem compartilhados entre cliente e servidor,
com `_W_SERVER` preservado. As declarações/layouts de `smCHAR` e dos pacotes não
foram alterados. Nenhum shader ou arquivo de TestEngine mudou.

## Organização por tribo e classe

Após o pedido do usuário, 24 arquivos de skills foram realocados sem mudar
código ou dados: `tempskron/{mechanician,fighter,pikeman,archer}` e
`morion/{knight,atalanta,priestess,magician}` possuem os pares cpp/h das classes.
Os agregadores de declarações ficam nas respectivas tribos. O estado e os
auxiliares comuns ficam em `shared`, e a execução de monstros em `monsters`.
Os dispatchers multiclasse permanecem explicitamente compartilhados; seus
switches não foram repartidos ou reordenados nesta etapa.

O [guia de skills](../../src/game/skills/README.md) descreve donos e pendências.
O [manifesto dos movimentos](stage-d7-skill-moves.json) registra os 24 caminhos
e 25 arquivos movidos/consumidores. Além de includes, apenas um comentário de
nome de arquivo foi atualizado. Não restaram as pastas vazias `classes` e
`handlers`. Os nomes públicos das funções e a ordem na lista CMake foram mantidos.

## Remoção dos projetos antigos

Conforme solicitado, foram excluídos os seis arquivos obsoletos na raiz:

- `Shared.vcxproj` e `Shared.vcxproj.filters`;
- `runmap3d.sln` e `runmap3d.vcproj`;
- `runmap3d.vcxproj` e `runmap3d.vcxproj.filters`.

Não havia referência a eles no build CMake ou ferramentas de build ativas.
`CMakeLists.txt`, presets e listas explícitas continuam sendo a configuração do
projeto. As referências documentais ao MSBuild antigo foram marcadas como
históricas; não foram removidos os fontes da biblioteca Shared.

## Verificação

O [manifesto de extrações](stage-d7-source-extractions.json) identifica cada
função por origem, destino, símbolo, linha, tamanho e SHA-256.

- As 39 definições mantêm exatamente os bytes originais. Retiradas apenas as
  extrações/macros registrados e o novo include, o restante de `character.cpp`
  também é idêntico à base.
- Os corpos das 39 funções, após pré-processamento GNU/Linux, são idênticos nos
  papéis cliente e servidor. A verificação inclui a expansão dos macros e os
  condicionais ativos.
- Cliente e servidor Linux Release compilam e fazem link após as extrações e a
  remoção dos projetos antigos.
- A auditoria do compile database preserva todos os targets/definições anteriores;
  as 11 unidades adicionais têm os mesmos dois papéis e flags da origem.
- 42/42 testes CTest passaram em OpenGL offscreen por software.
- 44/44 checagens sintáticas MinGW x64 passaram: 11 novas unidades, a origem e
  dez unidades de skills realocadas,
  para cliente e servidor com D3D11. Não equivale a link/execução nativa Windows
  ou à validação de todas as variantes regionais desabilitadas.

Não há otimização de algoritmos nem ganho de FPS atribuído a esta etapa. Para
aprovação em jogo, conferir ataques normais e à distância, skills, ataques de
monstros, movimento de outros jogadores, informações/equipamentos recebidos e
indicadores de clã. Não foram usados subagentes nem criadas pastas vazias.

## Próximo limite

O arquivo restante contém o Main de aproximadamente 2.900 linhas, armazenamento
global e alguns auxiliares. Dividir o interior desse Main exige mapear variáveis
locais e transições; não será tratado como simples corte de texto. Outros alvos
mecânicos permanecem em `WinMain`, `playmain`, `playsub`, inventário, efeitos e
`Server/OnSever`, conforme o plano e o [mapa atual](code-map.md).

A D7 aguarda validação em jogo antes de integração à main.
