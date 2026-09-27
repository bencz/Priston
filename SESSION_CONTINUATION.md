  Continue a modernização da engine de renderização neste checkout.

  Leia:
  - AGENTS.md
  - build/smlib3d-port/performance/STATE.md
  - build/smlib3d-port/performance/rendering-plan.md
  - docs/architecture/render-pipeline.md
  - docs/engine/lighting-and-shadows.md

  O checkpoint concluído e enviado é 5c51739. Confira o Git e o
  código atual antes de continuar; o STATE.md contém as validações,
  limitações e experimentos descartados.

  A próxima investigação é reduzir estados redundantes nas chamadas
  D3D11 DrawShadow/DrawSkinnedShadow e DrawShadowCasters.
  Analise e meça antes de implementar.

  Continue depois pelo plano maior, incluindo ProjectedGeometry.
  Podemos substituir a arquitetura antiga de rendering, preservando
  gameplay, tempos, NPCs/compras, efeitos e autoridade do servidor
  sobre tempo/clima. Reutilize os responsáveis existentes e revise
  cada alteração.

  A revisão completa e as próximas etapas estão explicitamente marcadas como ainda pendentes.