# Pipeline de renderização atual

Fluxo levantado na D4, com os caminhos de apresentação atualizados na D8.
A organização mecânica preserva a ordem e as chamadas descritas aqui.
O cliente Linux executa OpenGL; Windows seleciona OpenGL ou D3D11. Esta revisão
não estabelece que todo chamador de efeitos/equipamentos foi validado.

## Do host à GPU

```mermaid
flowchart TD
    Host[SDL ClientMain ou WinMain nativo] --> Loop[app/WinMain: mensagens e pacing]
    Loop --> Tick[PlayD3D: passos existentes de 14 ms]
    Tick --> Camera[Preparação da câmera]
    Camera --> Opening{Modo de abertura?}
    Opening -->|sim| Login[DrawOpening e Flip]
    Opening -->|não| World[app/WorldPresentation: smPlayD3D]
    World --> Sky[Limpeza, luzes e céu]
    Sky --> Capture[Atores, cenário, alpha e overlays]
    Capture --> Complete[CompleteWorld]
    Complete --> Shadows[Cascatas atuais se não houve replay antecipado]
    Shadows --> Replay[Replay dos comandos em ordem]
    Replay --> Effects[Efeitos, partículas e mapa]
    Effects --> Hud[GameHud: labels, retratos, HUD e Flip]
    Hud --> End[EndFrame: replay restante e fallback de sombras]
    End --> Post[Composição e resolve]
    Post --> Ui[UI pendente]
    Ui --> Present[Present do backend]
```

O diagrama mostra a ordem lógica; alguns produtores submetem primitivas à fila
ordenada e outros acumulam UI final. Não se pode assumir que todas as chamadas
feitas dentro de GameHud são executadas pelo mesmo passe de UI.

1. `app/WinMain.cpp`: a iteração sem mensagens faz pacing, entra na seção crítica,
   executa `PlayD3D`, processa `PlayRecvMessageQue` e sai. PlayD3D mantém o passo
   de 14 ms, os controles de atraso e as exceções de foco/ParkPlayMode.
2. `app/WorldPresentation.cpp`: recupera superfícies, prepara câmera/luzes,
   limpa o alvo, desenha céu e publica a direção solar resolvida pelo jogo.
3. Os produtores permanecem na ordem **DrawPat3D -> DisplayStage ->
   DrawPat3D_Alpha -> DrawPatShadow**. DrawPatShadow também produz armas,
   escudos, efeitos e pegadas; não é apenas um segundo passe de sombra.
4. `compat/render/GameRenderDevice.cpp` prepara recursos e traduz as chamadas.
   `WorldPass.cpp` captura geometria, materiais, texturas, constantes e poses
   em WorldFrameResources e ShadowFrameResources. SceneCommands conserva a ordem
   intercalada de mundo, primitivas projetadas, tela, scissor, depth e consultas.
5. `SceneReplayPass.cpp::CompleteWorld` atualiza as cascatas antes do replay
   quando ainda não houve replay antecipado. Depois encerra coleta de casters.
   A iluminação autorada é restaurada antes dos efeitos e retratos.
6. Efeitos, sin3D, DrawPat2D, filtro e mapa mantêm seus pontos de execução.
   GameHud compõe labels/retratos/interface e chama Flip. O caminho de zoom usa
   VirtualDrawGameState. Abertura tem seu próprio DrawOpening/Flip.
7. Flip transfere a lista de UI e chama EndFrame. Este reproduz comandos
   restantes, executa o fallback pendente de sombras, aplica composição, desenha
   UI pendente e apresenta. O incremento de textura permanece depois do Flip.

## Barreiras reais versus nomes da fachada

| Operação | Efeito atual |
| --- | --- |
| BeginScene | Inicia o frame apenas se ainda não existe; depois marca sceneActive |
| EndScene | Apenas desmarca sceneActive; não apresenta nem força replay |
| CompleteWorld | Guarda contra repetição, resolve sombras/replay e encerra coleta |
| ClearScene | Reproduz a fila antes de limpar o alvo de cena |
| UpdateUiTexture | Reproduz a fila antes de modificar pixels usados por comandos capturados |
| FlushUi | Reproduz mundo antes de desenhar UI pendente |
| Resize | Reproduz mundo antes de mudar o backend |
| ClearDepth, Scissor, Visibility | Comandos ordenados enquanto há captura; execução imediata exige replay |
| Flip | Único encerramento/apresentação normal do frame; caminhos de abertura/recuperação têm chamadas próprias |

Uma barreira antes de CompleteWorld pode obrigar parte da cor a usar mapas de
sombra anteriores. Nesse caso, o código conserva esse conjunto durante o restante
da cena e atualiza os mapas no fallback de EndFrame para a apresentação seguinte.
Esse compromisso está implementado e coberto pelos testes de replay; remover
a defasagem desse caminho exige eliminar/replanejar a barreira, não trocar os
mapas no meio de uma cena parcialmente desenhada.

## Ownership e repetição de trabalho

- O jogo possui entidades, relógio, câmera, efeitos e seleção. A fila não pode
  usar ponteiros mutáveis como substituto de um snapshot da pose/material.
- WorldFrameResources retém recursos e copia os dados usados pelo replay.
  ShadowFrameResources/paletas mantêm a versão necessária às cascatas. Hoje há
  cópias CPU repetidas entre esses caminhos; é um candidato concreto à consolidação.
- Geometria persistente fica nos recursos dos backends. Um draw de cor e draws
  de cascatas consomem vistas distintas, portanto não são duplicados elimináveis
  apenas por apontarem para o mesmo mesh.
- As quatro travessias dos materiais selecionam grupos distintos. A segunda
  camada de opacidade e after-images podem exigir draws adicionais.
- `DrawPat3D_Alpha` altera temporariamente frame/alpha para desenhar after-images
  e depois restaura os valores. Deduplicar pelo ponteiro do personagem apagaria
  o efeito. A captura imutável precisa conservar cada pose.
- O bridge exclui casters já marcados na geração visível antes de adicionar
  objetos de cenário próximos fora da câmera. Sombras usam volumes de luz
  independentes do frustum da câmera.
- FlushWorld limpa comandos e snapshots após o replay. A revisão desses loops
  não encontrou uma repetição automática de toda a fila no mesmo frame.

## Acoplamentos encontrados e trabalho restante

| Achado confirmado no código | Consequência / ação |
| --- | --- |
| smPlayD3D escreve ActionGameMode e MoveMode | Não mover o produtor para worker nem antecipar sua execução; separar estado de apresentação após mapear consumidores |
| DrawGameState expira mensagens e modifica quit/disconnect | Extração de arquivo preserva os efeitos; torná-lo um consumidor puro exige migração de ownership |
| Filas de mundo/UI coexistem com barreiras de textura/clear | Classificar comandos e medir replaySegments antes de juntar passes |
| Pose/material são copiados para cor e sombra | Medir bytes/custo em multidão e consolidar snapshots sem mudar lifetime |
| Atores têm múltiplas poses/passagens intencionais | Auditar submissões por versão/pose/estado, não por endereço |
| Fachada de superfície/estado DX7/8 ainda é chamada | Migrar produtores para UiDrawList e comandos tipados, remover operações sem chamadores em seguida |

Não foram alterados ordem dos passes, regras, efeitos, política de transparência
ou shaders nesta extração D4. Uma leitura do pipeline não demonstra um ganho de
FPS. As próximas otimizações precisam comparar a mesma câmera, população, sol,
MSAA e assets, usando CPU/GPU e picos de frame.

## Entradas realocadas na D8

Clima está em `presentation/environment/Weather.cpp`; minimapa em
`presentation/ui/maps/Minimap.cpp`; desenho texturizado compartilhado em
`presentation/ui/drawing/TextureDrawing.cpp`; indicador de carregamento em
`presentation/ui/LoadingIndicator.cpp`. Os pontos de chamada permanecem nos
mesmos locais do fluxo. Esses produtores ainda passam pela fachada
`compat/render/GameRenderDevice`; movê-los não elimina os contratos DX7/8.

## Revisão D9 e próximo diagnóstico

A [revisão D9](modernization-stage-d9-review.md) conferiu captura/replay,
barreiras de textura/UI, quatro grupos de materiais, opacity pass, snapshots,
paletas e seleção de luzes. Não classificou os quatro percursos ou as cascatas
como duplicação por contagem de loops. As próximas métricas precisam identificar
entidade/seleção/versão, material, passe/cascata e motivo de barreira antes de
remover trabalho. O inventário de 836 arquivos inclui sinais lexicais; esses
sinais não são uma captura de GPU nem medição de tempo por função.

## Continuidade temporal das projeções

O filtro de sombras usa uma distribuição triangular contínua de 5x5, que cobre
6x6 centros de texels entre posições da grade. Cada texel é comparado com a
profundidade extrapolada do plano receptor naquele ponto, limitada a [0,1] e
ajustada por `kShadowReceiverDepthBias`. Compartilhar uma única referência entre
os quatro texels de uma comparação bilinear não preserva contatos inclinados.
DX11 usa nove gathers em feature level 10.1 ou superior; OpenGL usa
`GL_ARB_texture_gather` quando disponível. Os caminhos sem gather fazem leituras
pontuais equivalentes, preservando suporte a feature level 10.0 e OpenGL 3.3.

Cada cascata mantém DirectionalShadowSnapState em ModernRenderSystem. O estado
acumula deslocamento do foco nos eixos da luz e retém apenas a fase fracionária
do texel; rotação solar com foco parado não muda essa fase. Isso substitui o
alinhamento em torno de uma origem distante, que reproduzia saltos de um texel
após caminhar e parar. A fase reinicia ao desativar sombras, destruir o renderer
ou mudar o tamanho de texel. Matrizes e mapas continuam atualizados juntos no
mesmo passe, respeitando o fallback quando houve replay antecipado.
