# Organização das skills

As pastas identificam o dono do código. Os nomes, assinaturas, IDs e regras do
jogo continuam os mesmos, e os fontes permanecem compartilhados entre cliente
e servidor via `_W_SERVER`.

```text
skills/
  tempskron/
    TempskronSkills.h
    mechanician/MechanicianSkills.cpp + .h
    fighter/FighterSkills.cpp + .h
    pikeman/PikemanSkills.cpp + .h
    archer/ArcherSkills.cpp + .h
  morion/
    MorionSkills.h
    knight/KnightSkills.cpp + .h
    atalanta/AtalantaSkills.cpp + .h
    priestess/PriestessSkills.cpp + .h
    magician/MagicianSkills.cpp + .h
  shared/
    SkillUseState.cpp + .h
    ContinuousSkills.cpp
    ActorSkillActivation.cpp
    ActorSkillEvents.cpp
  monsters/
    MonsterSkillExecution.cpp
```

- Cada pasta de classe contém os handlers `F_*` e suas declarações. Magician
  também possui `F_ZenithFromServer`. O agrupamento corresponde às declarações
  originais de Tempskron e Morayion (agora nomeada `morion` no caminho).
- Os headers na raiz de cada tribo agregam as classes e conservam as declarações
  das tabelas/auxiliares existentes. Eles ainda têm declarações compartilhadas;
  sua posição não representa encapsulamento completo.
- `SkillUseState` e `ContinuousSkills` conservam o estado, validação, consumo e
  manutenção de skills já existentes. Não são cópias por classe/tribo.
- `ActorSkillActivation` e `ActorSkillEvents` atendem várias classes. Seus
  switches continuam inteiros, com os mesmos casos, efeitos e pontos de chamada.
  Extraí-los por classe exige preservar variáveis locais, fallthrough e a ordem
  das operações; isso permanece um trabalho identificado, não uma divisão já feita.
- `monsters` contém a execução própria de ataques/skills dos monstros. Não foi
  criada uma classe C++ por nome de monstro: as entidades continuam nos dados.

Os arquivos `sinSkill`, `sinSkill_Info`, `sinTable` e `SkillSub` na raiz ainda
concentram coordenação, UI, tabelas e auxiliares de várias classes. Sua próxima
quebra deve atribuir cada bloco ao domínio correto; não se deve colocar um
arquivo compartilhado arbitrariamente dentro de uma classe.

As unidades são listadas explicitamente em `cmake/GameSources.cmake`. A pasta
não determina o executável, a ordem de execução ou uma alteração nas regras.
