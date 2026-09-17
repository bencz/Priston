# Revisão estrutural arquivo por arquivo

Gerado por `tools/review_source_structure.py`. Cobertura: `src/` e `Shared/`.
Cada linha é triagem lexical/estrutural, não aprovação semântica nem medição de desempenho.
Comentários/literais são excluídos; ramos condicionais desabilitados continuam contados.
Funções/linhas são candidatos heurísticos. As decisões aprofundadas estão na [revisão D9](modernization-stage-d9-review.md).

No JSON: todos os candidatos a funções, linhas, hashes, sinais e justificativas individuais.

| Arquivo | Linhas | Build/artefato | Maior função candidata | DX7/8 / SIMD / aloc. | Triagem |
| --- | ---: | --- | --- | ---: | --- |
| [Shared/src/Utils/utils.h](../../Shared/src/Utils/utils.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/Utils/utils_exception.cpp](../../Shared/src/Utils/utils_exception.cpp) | 1 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [Shared/src/Utils/utils_exception.h](../../Shared/src/Utils/utils_exception.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/Utils/utils_filesystem.cpp](../../Shared/src/Utils/utils_filesystem.cpp) | 30 | not-in-compile-commands | Utils_CreateFile @ 14 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [Shared/src/Utils/utils_filesystem.h](../../Shared/src/Utils/utils_filesystem.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/Utils/utils_logging.cpp](../../Shared/src/Utils/utils_logging.cpp) | 61 | active | Utils_Log @ 11 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [Shared/src/Utils/utils_logging.h](../../Shared/src/Utils/utils_logging.h) | 21 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/Utils/utils_string.cpp](../../Shared/src/Utils/utils_string.cpp) | 1 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [Shared/src/Utils/utils_string.h](../../Shared/src/Utils/utils_string.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/Utils/utils_testing.cpp](../../Shared/src/Utils/utils_testing.cpp) | 801 | active | GetTranscodeNameByOpcode @ 517 (285) | 0 / 0 / 0 | manter-ate-evidencia |
| [Shared/src/Utils/utils_testing.h](../../Shared/src/Utils/utils_testing.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [Shared/src/common.h](../../Shared/src/common.h) | 10 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_HoTextFile.h](../../src/Language/Argentina/a_HoTextFile.h) | 60 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_JobCode.h](../../src/Language/Argentina/a_JobCode.h) | 46 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_PartyMsg.h](../../src/Language/Argentina/a_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_QuestMsg.h](../../src/Language/Argentina/a_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_ServerMsg.h](../../src/Language/Argentina/a_ServerMsg.h) | 290 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_TalkText.h](../../src/Language/Argentina/a_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_TextMessage.h](../../src/Language/Argentina/a_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_VolText.h](../../src/Language/Argentina/a_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_clanText.h](../../src/Language/Argentina/a_clanText.h) | 197 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_sinCraftItem.h](../../src/Language/Argentina/a_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_sinMsg.h](../../src/Language/Argentina/a_sinMsg.h) | 759 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Argentina/a_sinSkill_Info.h](../../src/Language/Argentina/a_sinSkill_Info.h) | 789 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_HoTextFile.h](../../src/Language/Brazil/b_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_JobCode.h](../../src/Language/Brazil/b_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_PartyMsg.h](../../src/Language/Brazil/b_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_QuestMsg.h](../../src/Language/Brazil/b_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_ServerMsg.h](../../src/Language/Brazil/b_ServerMsg.h) | 282 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_TalkText.h](../../src/Language/Brazil/b_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_TextMessage.h](../../src/Language/Brazil/b_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_VolText.h](../../src/Language/Brazil/b_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_clanText.h](../../src/Language/Brazil/b_clanText.h) | 185 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_font.h](../../src/Language/Brazil/b_font.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_sinCraftItem.h](../../src/Language/Brazil/b_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_sinMsg.h](../../src/Language/Brazil/b_sinMsg.h) | 754 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Brazil/b_sinSkill_Info.h](../../src/Language/Brazil/b_sinSkill_Info.h) | 788 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_HoTextFile.h](../../src/Language/Chinese/C_HoTextFile.h) | 92 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_JobCode.h](../../src/Language/Chinese/C_JobCode.h) | 46 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_PartyMsg.h](../../src/Language/Chinese/C_PartyMsg.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_QuestMsg.h](../../src/Language/Chinese/C_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_ServerMsg.h](../../src/Language/Chinese/C_ServerMsg.h) | 281 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_TalkText.h](../../src/Language/Chinese/C_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_TextMessage.h](../../src/Language/Chinese/C_TextMessage.h) | 57 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_TimeLimit.h](../../src/Language/Chinese/C_TimeLimit.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_VolText.h](../../src/Language/Chinese/C_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_clanText.h](../../src/Language/Chinese/C_clanText.h) | 180 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_sinCraftItem.h](../../src/Language/Chinese/C_sinCraftItem.h) | 921 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_sinMsg.h](../../src/Language/Chinese/C_sinMsg.h) | 782 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Chinese/C_sinSkill_Info.h](../../src/Language/Chinese/C_sinSkill_Info.h) | 812 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/E_Set_EventSpawn.h](../../src/Language/English/E_Set_EventSpawn.h) | 50 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/E_TalkText.h](../../src/Language/English/E_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/E_VolText.h](../../src/Language/English/E_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_HoTextFile.h](../../src/Language/English/e_HoTextFile.h) | 63 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_JobCode.h](../../src/Language/English/e_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_PartyMsg.h](../../src/Language/English/e_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_QuestMsg.h](../../src/Language/English/e_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_ServerMsg.h](../../src/Language/English/e_ServerMsg.h) | 333 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_TextMessage.h](../../src/Language/English/e_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_clanText.h](../../src/Language/English/e_clanText.h) | 197 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_sinCraftItem.h](../../src/Language/English/e_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_sinMsg.h](../../src/Language/English/e_sinMsg.h) | 810 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/English/e_sinSkill_Info.h](../../src/Language/English/e_sinSkill_Info.h) | 789 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_HoTextFile.h](../../src/Language/Japanese/J_HoTextFile.h) | 74 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_JobCode.h](../../src/Language/Japanese/J_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_PartyMsg.h](../../src/Language/Japanese/J_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_ServerMsg.h](../../src/Language/Japanese/J_ServerMsg.h) | 326 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_Set_EventSpawn.h](../../src/Language/Japanese/J_Set_EventSpawn.h) | 50 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_TalkText.h](../../src/Language/Japanese/J_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_TextMessage.h](../../src/Language/Japanese/J_TextMessage.h) | 99 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_VolText.h](../../src/Language/Japanese/J_VolText.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_clanText.h](../../src/Language/Japanese/J_clanText.h) | 192 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_sinCraftItem.h](../../src/Language/Japanese/J_sinCraftItem.h) | 952 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_sinMsg.h](../../src/Language/Japanese/J_sinMsg.h) | 833 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/J_sinSkill_Info.h](../../src/Language/Japanese/J_sinSkill_Info.h) | 804 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/j_QuestMsg.h](../../src/Language/Japanese/j_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Japanese/j_font.h](../../src/Language/Japanese/j_font.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/K_TalkText.h](../../src/Language/Korean/K_TalkText.h) | 33 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/K_VolText.h](../../src/Language/Korean/K_VolText.h) | 54 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_JobCode.h](../../src/Language/Korean/k_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_PartyMsg.h](../../src/Language/Korean/k_PartyMsg.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_QuestMsg.h](../../src/Language/Korean/k_QuestMsg.h) | 84 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_ServerMsg.h](../../src/Language/Korean/k_ServerMsg.h) | 330 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_TextMessage.h](../../src/Language/Korean/k_TextMessage.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/Korean/k_clanText.h](../../src/Language/Korean/k_clanText.h) | 180 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/jts.cpp](../../src/Language/jts.cpp) | 726 | active | IsTHAI @ 419 (56) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/jts.h](../../src/Language/jts.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/language.h](../../src/Language/language.h) | 270 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_HoTextFile.h](../../src/Language/taiwan/T_HoTextFile.h) | 64 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_JobCode.h](../../src/Language/taiwan/T_JobCode.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_PartyMsg.h](../../src/Language/taiwan/T_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_ServerMsg.h](../../src/Language/taiwan/T_ServerMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_TextMessage.h](../../src/Language/taiwan/T_TextMessage.h) | 26 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_clanText.h](../../src/Language/taiwan/T_clanText.h) | 178 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_sinCraftItem.h](../../src/Language/taiwan/T_sinCraftItem.h) | 1004 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_sinMsg.h](../../src/Language/taiwan/T_sinMsg.h) | 218 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/taiwan/T_sinSkill_Info.h](../../src/Language/taiwan/T_sinSkill_Info.h) | 344 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_HoTextFile.h](../../src/Language/thai/th_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_JobCode.h](../../src/Language/thai/th_JobCode.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_PartyMsg.h](../../src/Language/thai/th_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_QuestMsg.h](../../src/Language/thai/th_QuestMsg.h) | 82 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_ServerMsg.h](../../src/Language/thai/th_ServerMsg.h) | 278 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_TalkText.h](../../src/Language/thai/th_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_TextMessage.h](../../src/Language/thai/th_TextMessage.h) | 96 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_VolText.h](../../src/Language/thai/th_VolText.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_clanText.h](../../src/Language/thai/th_clanText.h) | 184 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_sinCraftItem.h](../../src/Language/thai/th_sinCraftItem.h) | 770 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_sinMsg.h](../../src/Language/thai/th_sinMsg.h) | 742 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_sinSkill_Info.h](../../src/Language/thai/th_sinSkill_Info.h) | 774 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/thai/th_zhoon.h](../../src/Language/thai/th_zhoon.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_HoTextFile.h](../../src/Language/veitnam/v_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_JobCode.h](../../src/Language/veitnam/v_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_PartyMsg.h](../../src/Language/veitnam/v_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_QuestMsg.h](../../src/Language/veitnam/v_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_ServerMsg.h](../../src/Language/veitnam/v_ServerMsg.h) | 275 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_TalkText.h](../../src/Language/veitnam/v_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_TextMessage.h](../../src/Language/veitnam/v_TextMessage.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_VolText.h](../../src/Language/veitnam/v_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_clanText.h](../../src/Language/veitnam/v_clanText.h) | 179 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_event.h](../../src/Language/veitnam/v_event.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_sinCraftItem.h](../../src/Language/veitnam/v_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_sinMsg.h](../../src/Language/veitnam/v_sinMsg.h) | 752 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Language/veitnam/v_sinSkill_Info.h](../../src/Language/veitnam/v_sinSkill_Info.h) | 779 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Park/HoMessageBox.cpp](../../src/Park/HoMessageBox.cpp) | 4204 | active | HoMessage::DrawCharacterMessage @ 1425 (619) | 85 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/Park/HoMessageBox.h](../../src/Park/HoMessageBox.h) | 179 | header-not-translation-unit | SetMessageFrameSelect @ 89 (4) | 5 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/AuditText.h](../../src/Server/AuditText.h) | 43 | header-not-translation-unit | RecordHackLogFile @ 31 (13) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/AutoDropItem.h](../../src/Server/AutoDropItem.h) | 102 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/BlessCastle.h](../../src/Server/BlessCastle.h) | 125 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/ClientFuncPos.cpp](../../src/Server/ClientFuncPos.cpp) | 419 | not-in-compile-commands | rsCompClientFuncMem2 @ 367 (52) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/ClientFuncPos.h](../../src/Server/ClientFuncPos.h) | 17 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/DllServer.cpp](../../src/Server/DllServer.cpp) | 2888 | not-in-compile-commands | LogSqlDataThreadProc @ 521 (512) | 0 / 0 / 3 | candidato-a-extracao |
| [src/Server/DllServer.h](../../src/Server/DllServer.h) | 177 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/E_serverlog.h](../../src/Server/E_serverlog.h) | 186 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/Gamesql.h](../../src/Server/Gamesql.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/HackTrap.h](../../src/Server/HackTrap.h) | 62 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/OnSever.cpp](../../src/Server/OnSever.cpp) | 36155 | active | RecvMessage @ 20917 (4687) | 0 / 0 / 27 | candidato-a-extracao + análise dirigida (JSON) |
| [src/Server/PartyMsg.h](../../src/Server/PartyMsg.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/PartySever.cpp](../../src/Server/PartySever.cpp) | 1057 | active | rsPLAYINFO::GetPartyExp @ 462 (101) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/PristonSQLDll.h](../../src/Server/PristonSQLDll.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/ServerMsg.h](../../src/Server/ServerMsg.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/Set_EventSpawn.h](../../src/Server/Set_EventSpawn.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/SqlStructuresh.h](../../src/Server/SqlStructuresh.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/Svr_Damge.cpp](../../src/Server/Svr_Damge.cpp) | 6212 | active | RecvRangeAttack @ 1630 (808) | 0 / 0 / 0 | candidato-a-extracao |
| [src/Server/data/FixedNpcFile.cpp](../../src/Server/data/FixedNpcFile.cpp) | 194 | active | Load @ 130 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/data/FixedNpcFile.h](../../src/Server/data/FixedNpcFile.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/database/AccountRepository.cpp](../../src/Server/database/AccountRepository.cpp) | 133 | active | InitializeSchema @ 39 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/AccountRepository.h](../../src/Server/database/AccountRepository.h) | 38 | header-not-translation-unit | AccountRepository @ 27 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/database/Database.cpp](../../src/Server/database/Database.cpp) | 51 | active | Transaction::~Transaction @ 22 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/Database.h](../../src/Server/database/Database.h) | 65 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/database/DatabaseQueue.cpp](../../src/Server/database/DatabaseQueue.cpp) | 157 | active | DatabaseQueue::Run @ 65 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/DatabaseQueue.h](../../src/Server/database/DatabaseQueue.h) | 73 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/database/GameDatabase.cpp](../../src/Server/database/GameDatabase.cpp) | 161 | active | InitializeServerSchema @ 74 (29) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/GameDatabase.h](../../src/Server/database/GameDatabase.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/database/PostgresDatabase.cpp](../../src/Server/database/PostgresDatabase.cpp) | 116 | not-in-compile-commands | Execute @ 43 (59) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/ServerPersistence.cpp](../../src/Server/database/ServerPersistence.cpp) | 824 | active | ParseItemLog @ 222 (54) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/SqliteDatabase.cpp](../../src/Server/database/SqliteDatabase.cpp) | 168 | active | Execute @ 47 (99) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/gameSQL.cpp](../../src/Server/gameSQL.cpp) | 49 | active | ACCOUNTDB::LogOn @ 30 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/onserver.h](../../src/Server/onserver.h) | 501 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/openlive.cpp](../../src/Server/openlive.cpp) | 131 | active | RecvOpenLivePacket @ 28 (103) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/openlive.h](../../src/Server/openlive.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/serverlog.h](../../src/Server/serverlog.h) | 171 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/svrEventGame.h](../../src/Server/svrEventGame.h) | 217 | header-not-translation-unit | rsEventGame_State_Init @ 105 (112) | 0 / 0 / 1 | header-contrato-ou-dados |
| [src/Server/svrEventSpawn.cpp](../../src/Server/svrEventSpawn.cpp) | 512 | active | rsEVENT_SPAWN::Order @ 380 (81) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/svrEventSpawn.h](../../src/Server/svrEventSpawn.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/svrHaQuest.h](../../src/Server/svrHaQuest.h) | 296 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Server/svr_Damage.h](../../src/Server/svr_Damage.h) | 40 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Sound/Dxwav.cpp](../../src/Sound/Dxwav.cpp) | 944 | active | ParseWave @ 73 (78) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Dxwav.h](../../src/Sound/Dxwav.h) | 72 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Sound/SHELL.H](../../src/Sound/SHELL.H) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Sound/STREAM.H](../../src/Sound/STREAM.H) | 162 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/Sound/Wave.cpp](../../src/Sound/Wave.cpp) | 723 | not-in-compile-commands | WaveOpenFile @ 47 (100) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Wave.h](../../src/Sound/Wave.h) | 58 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/WinInt/RingBuff.h](../../src/WinInt/RingBuff.h) | 90 | header-not-translation-unit | TotalPop @ 60 (22) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/WinInt/WavIntHttp.cpp](../../src/WinInt/WavIntHttp.cpp) | 166 | active | Download @ 44 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/WinInt/WavIntHttp.h](../../src/WinInt/WavIntHttp.h) | 25 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/WinInt/WinIntThread.cpp](../../src/WinInt/WinIntThread.cpp) | 153 | active | CreateWinIntThread @ 49 (45) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/WinInt/WinIntThread.h](../../src/WinInt/WinIntThread.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/WinInt/ZipLib.cpp](../../src/WinInt/ZipLib.cpp) | 296 | active | Encode @ 92 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/WinInt/ZipLib.h](../../src/WinInt/ZipLib.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/ApplicationFrameState.h](../../src/app/ApplicationFrameState.h) | 22 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/HoLinkHeader.cpp](../../src/app/HoLinkHeader.cpp) | 535 | active | hoDrawTexImageFloat @ 333 (110) | 21 / 0 / 2 | manter-ate-evidencia |
| [src/app/HoLinkHeader.h](../../src/app/HoLinkHeader.h) | 180 | header-not-translation-unit | — | 5 / 0 / 0 | header-contrato-ou-dados |
| [src/app/PresentationPacing.cpp](../../src/app/PresentationPacing.cpp) | 24 | active | PacePresentation @ 8 (16) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/PresentationPacing.h](../../src/app/PresentationPacing.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/WinMain.cpp](../../src/app/WinMain.cpp) | 3961 | active | WndProc @ 1052 (861) | 8 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/WorldPresentation.cpp](../../src/app/WorldPresentation.cpp) | 382 | active | smPlayD3D @ 29 (353) | 2 / 0 / 0 | manter-ate-evidencia |
| [src/app/WorldPresentation.h](../../src/app/WorldPresentation.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/config/NetType.h](../../src/app/config/NetType.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/config/fileread.cpp](../../src/app/config/fileread.cpp) | 6781 | active | SetServerConfig @ 1248 (1192) | 0 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/config/fileread.h](../../src/app/config/fileread.h) | 244 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/playmain.cpp](../../src/app/playmain.cpp) | 5154 | active | DrawEachPlayer @ 4525 (511) | 10 / 0 / 11 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/playmain.h](../../src/app/playmain.h) | 300 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/sinLinkHeader.h](../../src/app/sinLinkHeader.h) | 74 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/sinMain.cpp](../../src/app/sinMain.cpp) | 535 | active | sinProc @ 321 (186) | 3 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinMain.h](../../src/app/sinMain.h) | 88 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/app/sinSubMain.cpp](../../src/app/sinSubMain.cpp) | 5161 | active | sinWingItemQuestServer @ 4215 (640) | 4 / 0 / 1 | candidato-a-extracao |
| [src/app/sinSubMain.h](../../src/app/sinSubMain.h) | 302 | header-not-translation-unit | — | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/app/sinUtil.cpp](../../src/app/sinUtil.cpp) | 139 | active | haStringCenter @ 120 (20) | 1 / 0 / 3 | manter-ate-evidencia |
| [src/app/sinUtil.h](../../src/app/sinUtil.h) | 43 | header-not-translation-unit | — | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/app/timer.cpp](../../src/app/timer.cpp) | 29 | active | GetSkipFrame @ 20 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/timer.h](../../src/app/timer.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/assets/animation/HoAnimData.cpp](../../src/assets/animation/HoAnimData.cpp) | 446 | active | HoAnimSequenceData::Load @ 48 (197) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/assets/animation/HoAnimData.h](../../src/assets/animation/HoAnimData.h) | 151 | header-not-translation-unit | GetAnimInfo @ 72 (17) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/assets/models/ModelPreload.cpp](../../src/assets/models/ModelPreload.cpp) | 478 | active | LoadOftenFullPattern @ 120 (86) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/assets/models/ModelRetirement.cpp](../../src/assets/models/ModelRetirement.cpp) | 147 | active | RemoveDynaPatternThreadProc @ 54 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/PatternCache.cpp](../../src/assets/models/PatternCache.cpp) | 248 | active | smPATTERN::LoadCharactor @ 153 (94) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/assets/models/checkname.h](../../src/assets/models/checkname.h) | 81 | header-not-translation-unit | c_CheckName @ 36 (46) | 0 / 0 / 1 | header-contrato-ou-dados |
| [src/assets/textures/ImageDecode.cpp](../../src/assets/textures/ImageDecode.cpp) | 288 | active | DecodeBmp @ 71 (111) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/ImageDecode.h](../../src/assets/textures/ImageDecode.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/compat/media/avictrl.cpp](../../src/compat/media/avictrl.cpp) | 262 | not-in-compile-commands | OpenVideoFile @ 95 (65) | 3 / 0 / 5 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/compat/media/avictrl.h](../../src/compat/media/avictrl.h) | 8 | header-not-translation-unit | — | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/compat/render/GameFilterEffect.cpp](../../src/compat/render/GameFilterEffect.cpp) | 115 | active | SetFilterEffect @ 72 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/compat/render/GameFilterEffect.h](../../src/compat/render/GameFilterEffect.h) | 33 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/compat/render/GameRenderDevice.cpp](../../src/compat/render/GameRenderDevice.cpp) | 2576 | active | RenderDevice::DrawPrimitive @ 1910 (232) | 75 / 0 / 7 | candidato-a-extracao + análise dirigida (JSON) |
| [src/compat/render/GameRenderDevice.h](../../src/compat/render/GameRenderDevice.h) | 334 | header-not-translation-unit | — | 91 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/core/CpuFeatures.cpp](../../src/core/CpuFeatures.cpp) | 245 | active | DetectCpuFeatures @ 123 (77) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/core/CpuFeatures.h](../../src/core/CpuFeatures.h) | 51 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/core/diagnostics/Log.cpp](../../src/core/diagnostics/Log.cpp) | 71 | active | Log::output @ 42 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/diagnostics/Log.h](../../src/core/diagnostics/Log.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/core/text/STRCLASS.CPP](../../src/core/text/STRCLASS.CPP) | 921 | active | CStrClass::Format @ 591 (198) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/core/text/STRCLASS.H](../../src/core/text/STRCLASS.H) | 161 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/ActorAnimation.cpp](../../src/game/actors/ActorAnimation.cpp) | 425 | active | smCHAR::SetMotionFromCode @ 216 (193) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorAppearance.cpp](../../src/game/actors/ActorAppearance.cpp) | 765 | active | CheckUserModel @ 537 (144) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/actors/ActorEquipment.cpp](../../src/game/actors/ActorEquipment.cpp) | 441 | active | smCHAR::SetTool @ 200 (241) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorGameplayState.h](../../src/game/actors/ActorGameplayState.h) | 32 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/ActorInternalState.h](../../src/game/actors/ActorInternalState.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/ActorLifecycle.cpp](../../src/game/actors/ActorLifecycle.cpp) | 370 | active | smCHAR::Init @ 47 (273) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorLoading.cpp](../../src/game/actors/ActorLoading.cpp) | 454 | active | smLoaderThreadProc @ 100 (217) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorLoadingState.h](../../src/game/actors/ActorLoadingState.h) | 31 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/ActorModelCatalog.cpp](../../src/game/actors/ActorModelCatalog.cpp) | 1172 | active | — | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/actors/ActorMovement.cpp](../../src/game/actors/ActorMovement.cpp) | 329 | active | smCHAR::MoveAngle2 @ 116 (181) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/character.cpp](../../src/game/actors/character.cpp) | 3503 | active | smCHAR::Main @ 410 (2930) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/actors/character.h](../../src/game/actors/character.h) | 1055 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/pets/LowLevelPetSystem.cpp](../../src/game/actors/pets/LowLevelPetSystem.cpp) | 1039 | active | HoLowLevelPet::OnEvent @ 131 (547) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/actors/pets/LowLevelPetSystem.h](../../src/game/actors/pets/LowLevelPetSystem.h) | 158 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/pets/PCBangPetSystem.cpp](../../src/game/actors/pets/PCBangPetSystem.cpp) | 1014 | active | HoPCBangPet::OnEvent @ 141 (458) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/actors/pets/PCBangPetSystem.h](../../src/game/actors/pets/PCBangPetSystem.h) | 181 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/playmodel.h](../../src/game/actors/playmodel.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/game/actors/progression/Experience.cpp](../../src/game/actors/progression/Experience.cpp) | 431 | active | GetDeathPenalty @ 45 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/progression/LevelTable.h](../../src/game/actors/progression/LevelTable.h) | 155 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/sinCharStatus.cpp](../../src/game/actors/sinCharStatus.cpp) | 1461 | active | cCHARSTATUS::Main @ 352 (96) | 4 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/sinCharStatus.h](../../src/game/actors/sinCharStatus.h) | 116 | header-not-translation-unit | — | 4 / 0 / 0 | header-contrato-ou-dados |
| [src/game/actors/sinMonster.h](../../src/game/actors/sinMonster.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/combat/ActorAttack.cpp](../../src/game/combat/ActorAttack.cpp) | 945 | active | smCHAR::PlayAttack @ 337 (553) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/ActorAttackEvents.cpp](../../src/game/combat/ActorAttackEvents.cpp) | 1095 | active | smCHAR::EventAttack @ 35 (1060) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/ActorAttackMessages.cpp](../../src/game/combat/ActorAttackMessages.cpp) | 660 | active | smCHAR::SendTransAttack @ 69 (546) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/Damage.cpp](../../src/game/combat/Damage.cpp) | 1298 | active | dm_SendTransDamage @ 202 (189) | 0 / 0 / 4 | manter-ate-evidencia |
| [src/game/combat/damage.h](../../src/game/combat/damage.h) | 59 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/HaPremiumItem.cpp](../../src/game/items/HaPremiumItem.cpp) | 1872 | active | cHaPremiumItem::UsePremiumItem @ 660 (679) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/HaPremiumItem.h](../../src/game/items/HaPremiumItem.h) | 165 | header-not-translation-unit | SetThirdEyesTime @ 135 (1) | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/ItemForm.h](../../src/game/items/ItemForm.h) | 214 | header-not-translation-unit | rsGetRefromItemCode2 @ 122 (61) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/ItemForm2.h](../../src/game/items/ItemForm2.h) | 296 | header-not-translation-unit | rsGetRefromItemCode2 @ 205 (60) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/WorldItem.cpp](../../src/game/items/WorldItem.cpp) | 231 | active | scITEM::Draw @ 138 (93) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinCraftItem_Client.h](../../src/game/items/sinCraftItem_Client.h) | 916 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/sinCraftItem_Server.h](../../src/game/items/sinCraftItem_Server.h) | 996 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/sinInvenTory.cpp](../../src/game/items/sinInvenTory.cpp) | 10902 | active | cINVENTORY::RButtonDown @ 1360 (1346) | 28 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/items/sinInvenTory.h](../../src/game/items/sinInvenTory.h) | 597 | header-not-translation-unit | — | 19 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/sinItem.cpp](../../src/game/items/sinItem.cpp) | 4434 | active | cITEM::ShowItemInfo @ 1759 (1707) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/items/sinItem.h](../../src/game/items/sinItem.h) | 725 | header-not-translation-unit | — | 5 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/sinMakeItem.h](../../src/game/items/sinMakeItem.h) | 10 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/items/sinShop.cpp](../../src/game/items/sinShop.cpp) | 2745 | active | cSHOP::Draw @ 410 (386) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/sinShop.h](../../src/game/items/sinShop.h) | 300 | header-not-translation-unit | — | 61 / 0 / 0 | header-contrato-ou-dados |
| [src/game/quests/HaQuest.cpp](../../src/game/quests/HaQuest.cpp) | 903 | active | cHaQuest::showFuryQuest @ 758 (109) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/HaQuest.h](../../src/game/quests/HaQuest.h) | 119 | header-not-translation-unit | — | 2 / 0 / 0 | header-contrato-ou-dados |
| [src/game/quests/HaQuestBoard.h](../../src/game/quests/HaQuestBoard.h) | 420 | header-not-translation-unit | SetQuestBoard @ 8 (411) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/quests/sinHaQuest.cpp](../../src/game/quests/sinHaQuest.cpp) | 9 | active | sinHaQuest::sinHaQuest @ 3 (3) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/sinHaQuest.h](../../src/game/quests/sinHaQuest.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/quests/sinQuest.cpp](../../src/game/quests/sinQuest.cpp) | 2162 | active | CheckChangeJob3QuestItem @ 723 (531) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/quests/sinQuest.h](../../src/game/quests/sinQuest.h) | 294 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/SkillSub.cpp](../../src/game/skills/SkillSub.cpp) | 3927 | active | PlaySkillAttack @ 1357 (2206) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/skills/SkillSub.h](../../src/game/skills/SkillSub.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/monsters/MonsterSkillExecution.cpp](../../src/game/skills/monsters/MonsterSkillExecution.cpp) | 1087 | active | smCHAR::EventSkill_Monster @ 214 (873) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/morion/MorionSkills.h](../../src/game/skills/morion/MorionSkills.h) | 453 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/morion/atalanta/AtalantaSkills.cpp](../../src/game/skills/morion/atalanta/AtalantaSkills.cpp) | 119 | active | F_T_Of_Valhalla @ 66 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/atalanta/AtalantaSkills.h](../../src/game/skills/morion/atalanta/AtalantaSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/morion/knight/KnightSkills.cpp](../../src/game/skills/morion/knight/KnightSkills.cpp) | 122 | active | F_Holy_Valor @ 33 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/knight/KnightSkills.h](../../src/game/skills/morion/knight/KnightSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/morion/magician/MagicianSkills.cpp](../../src/game/skills/morion/magician/MagicianSkills.cpp) | 151 | active | F_Agony @ 4 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/magician/MagicianSkills.h](../../src/game/skills/morion/magician/MagicianSkills.h) | 19 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/morion/priestess/PriestessSkills.cpp](../../src/game/skills/morion/priestess/PriestessSkills.cpp) | 110 | active | F_Virtual_Life @ 75 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/priestess/PriestessSkills.h](../../src/game/skills/morion/priestess/PriestessSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/shared/ActorSkillActivation.cpp](../../src/game/skills/shared/ActorSkillActivation.cpp) | 711 | active | smCHAR::BeginSkill @ 67 (594) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/shared/ActorSkillEvents.cpp](../../src/game/skills/shared/ActorSkillEvents.cpp) | 1861 | active | smCHAR::EventSkill @ 35 (1826) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/shared/ContinuousSkills.cpp](../../src/game/skills/shared/ContinuousSkills.cpp) | 409 | active | sinCheckSkillUseOk @ 63 (176) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/SkillUseState.cpp](../../src/game/skills/shared/SkillUseState.cpp) | 315 | active | CheckContinueSkill @ 121 (151) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/SkillUseState.h](../../src/game/skills/shared/SkillUseState.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/sinSkill.cpp](../../src/game/skills/sinSkill.cpp) | 7101 | active | cSKILL::ShowSkillInfo @ 1959 (3226) | 6 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/skills/sinSkill.h](../../src/game/skills/sinSkill.h) | 672 | header-not-translation-unit | — | 14 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/sinSkill_Info.cpp](../../src/game/skills/sinSkill_Info.cpp) | 712 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/sinSkill_Info.h](../../src/game/skills/sinSkill_Info.h) | 850 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/sinTable.h](../../src/game/skills/sinTable.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/tempskron/TempskronSkills.h](../../src/game/skills/tempskron/TempskronSkills.h) | 481 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/tempskron/archer/ArcherSkills.cpp](../../src/game/skills/tempskron/archer/ArcherSkills.cpp) | 397 | active | F_Scout_Hawk @ 6 (57) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/archer/ArcherSkills.h](../../src/game/skills/tempskron/archer/ArcherSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/tempskron/fighter/FighterSkills.cpp](../../src/game/skills/tempskron/fighter/FighterSkills.cpp) | 413 | active | F_Raving @ 22 (60) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/fighter/FighterSkills.h](../../src/game/skills/tempskron/fighter/FighterSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.cpp](../../src/game/skills/tempskron/mechanician/MechanicianSkills.cpp) | 496 | active | F_Physical_Absorption @ 123 (64) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.h](../../src/game/skills/tempskron/mechanician/MechanicianSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/skills/tempskron/pikeman/PikemanSkills.cpp](../../src/game/skills/tempskron/pikeman/PikemanSkills.cpp) | 396 | active | F_Jumping_Crash @ 119 (55) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/pikeman/PikemanSkills.h](../../src/game/skills/tempskron/pikeman/PikemanSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/chat/CurseFilter.cpp](../../src/game/social/chat/CurseFilter.cpp) | 448 | active | ConvertStringTHAI @ 336 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/chat/CurseFilter.h](../../src/game/social/chat/CurseFilter.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/ActorClan.cpp](../../src/game/social/clan/ActorClan.cpp) | 63 | active | UpdateCastleMasterClan @ 35 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/BMPsmooth.cpp](../../src/game/social/clan/BMPsmooth.cpp) | 194 | active | bmpSAVE @ 93 (102) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/BMPsmooth.h](../../src/game/social/clan/BMPsmooth.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/GuideHelp.cpp](../../src/game/social/clan/GuideHelp.cpp) | 2098 | active | CGuideHelp::Main @ 153 (427) | 17 / 0 / 2 | candidato-a-extracao |
| [src/game/social/clan/GuideHelp.h](../../src/game/social/clan/GuideHelp.h) | 138 | header-not-translation-unit | GetHelpN @ 72 (1) | 2 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/Help.cpp](../../src/game/social/clan/Help.cpp) | 1411 | active | CHelp::dsDrawTexImageFloat @ 975 (210) | 17 / 0 / 2 | manter-ate-evidencia |
| [src/game/social/clan/Help.h](../../src/game/social/clan/Help.h) | 102 | header-not-translation-unit | GetHelpN @ 43 (1) | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_CJoin.cpp](../../src/game/social/clan/cE_CJoin.cpp) | 1058 | active | CLANEntity_JOIN::Main @ 50 (498) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_CJoin.h](../../src/game/social/clan/cE_CJoin.h) | 52 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_CViewClanInfo.cpp](../../src/game/social/clan/cE_CViewClanInfo.cpp) | 1253 | active | CViewClanInfo::SearchClan @ 423 (192) | 1 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_CViewClanInfo.h](../../src/game/social/clan/cE_CViewClanInfo.h) | 125 | header-not-translation-unit | GetFlag @ 63 (1) | 2 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_Cmake.cpp](../../src/game/social/clan/cE_Cmake.cpp) | 2800 | active | CLANEntity_make::Main @ 61 (1044) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_Cmake.h](../../src/game/social/clan/cE_Cmake.h) | 43 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_Notice.cpp](../../src/game/social/clan/cE_Notice.cpp) | 791 | active | CLANEntity_Notice::Main @ 54 (207) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Notice.h](../../src/game/social/clan/cE_Notice.h) | 63 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_Updatecldata.cpp](../../src/game/social/clan/cE_Updatecldata.cpp) | 83 | active | g_UpdateCldata_Close @ 50 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Updatecldata.h](../../src/game/social/clan/cE_Updatecldata.h) | 21 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_chatlist.cpp](../../src/game/social/clan/cE_chatlist.cpp) | 2961 | active | CLANEntity_chatting::Main @ 537 (709) | 6 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_chatlist.h](../../src/game/social/clan/cE_chatlist.h) | 233 | header-not-translation-unit | SetBoxDraw @ 126 (1) | 15 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_chip.cpp](../../src/game/social/clan/cE_chip.cpp) | 9906 | active | CLANEntity_chip::Draw @ 6180 (3725) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/cE_chip.h](../../src/game/social/clan/cE_chip.h) | 74 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_deletecha.cpp](../../src/game/social/clan/cE_deletecha.cpp) | 992 | active | CLANEntity_deletecha::Main @ 58 (469) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_deletecha.h](../../src/game/social/clan/cE_deletecha.h) | 65 | header-not-translation-unit | GetHowDeleteChaFlag @ 39 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_isclanmember.cpp](../../src/game/social/clan/cE_isclanmember.cpp) | 376 | active | CLANEntity_IsClanMember::Main @ 59 (295) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_isclanmember.h](../../src/game/social/clan/cE_isclanmember.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_nouser.cpp](../../src/game/social/clan/cE_nouser.cpp) | 517 | active | CLANEntity_nouser::menuInit @ 69 (444) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_nouser.h](../../src/game/social/clan/cE_nouser.h) | 40 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_report.cpp](../../src/game/social/clan/cE_report.cpp) | 231 | active | CLANEntity_report::Draw @ 158 (72) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_report.h](../../src/game/social/clan/cE_report.h) | 52 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/cE_user.cpp](../../src/game/social/clan/cE_user.cpp) | 4199 | active | CLANEntity_user::Main @ 58 (1627) | 4 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/cE_user.h](../../src/game/social/clan/cE_user.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/clan_Enti.cpp](../../src/game/social/clan/clan_Enti.cpp) | 3828 | active | CLANEntity::Main @ 143 (1148) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/clan_Enti.h](../../src/game/social/clan/clan_Enti.h) | 236 | header-not-translation-unit | setParent @ 27 (1) | 37 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/services/auth.cpp](../../src/game/social/clan/services/auth.cpp) | 4530 | active | WebDB_Thread::AUTH_proc_Updatcldata_Result @ 2872 (98) | 0 / 0 / 1 | candidato-a-extracao |
| [src/game/social/clan/services/auth.h](../../src/game/social/clan/services/auth.h) | 370 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/services/isaocheck.cpp](../../src/game/social/clan/services/isaocheck.cpp) | 3924 | active | ISAOCHECK::makeClan @ 1507 (122) | 0 / 0 / 4 | candidato-a-extracao |
| [src/game/social/clan/services/isaocheck.h](../../src/game/social/clan/services/isaocheck.h) | 199 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/tjScroll.cpp](../../src/game/social/clan/tjScroll.cpp) | 155 | active | TJBscrollWheel @ 23 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/tjScroll.h](../../src/game/social/clan/tjScroll.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/clan/tjclan.cpp](../../src/game/social/clan/tjclan.cpp) | 4051 | active | CLAN_MENU::Draw @ 1766 (516) | 3 / 0 / 1 | candidato-a-extracao |
| [src/game/social/clan/tjclan.h](../../src/game/social/clan/tjclan.h) | 1406 | header-not-translation-unit | MakeDIBSection @ 1320 (39) | 2 / 0 / 1 | header-contrato-ou-dados |
| [src/game/social/clan/tjclanDEF.h](../../src/game/social/clan/tjclanDEF.h) | 28 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/social/trade/sinTrade.cpp](../../src/game/social/trade/sinTrade.cpp) | 8890 | active | cTRADE::LButtonDown @ 1235 (887) | 3 / 0 / 3 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/trade/sinTrade.h](../../src/game/social/trade/sinTrade.h) | 622 | header-not-translation-unit | — | 10 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/action/ActionGame.cpp](../../src/game/world/action/ActionGame.cpp) | 420 | active | ActionGameMain @ 46 (233) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/action/ActionGame.h](../../src/game/world/action/ActionGame.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/events/sinEvent.cpp](../../src/game/world/events/sinEvent.cpp) | 71 | active | sinSendEventItem @ 30 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/events/sinEvent.h](../../src/game/world/events/sinEvent.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/events/sinSOD2.cpp](../../src/game/world/events/sinSOD2.cpp) | 2555 | active | cHASIEGE::DrawText @ 2197 (312) | 11 / 0 / 0 | candidato-a-extracao |
| [src/game/world/events/sinSOD2.h](../../src/game/world/events/sinSOD2.h) | 301 | header-not-translation-unit | cSINSIEGE @ 60 (1) | 29 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/field.cpp](../../src/game/world/field.cpp) | 1011 | active | InitField @ 477 (123) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/field.h](../../src/game/world/field.h) | 231 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/fields/Boss.cpp](../../src/game/world/fields/Boss.cpp) | 24 | active | ConfigureBoss @ 5 (19) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Boss.h](../../src/game/world/fields/Boss.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Castle.cpp](../../src/game/world/fields/Castle.cpp) | 39 | active | ConfigureCastle @ 5 (34) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Castle.h](../../src/game/world/fields/Castle.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dcave.cpp](../../src/game/world/fields/Dcave.cpp) | 41 | active | ConfigureDcave @ 5 (36) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dcave.h](../../src/game/world/fields/Dcave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert1.cpp](../../src/game/world/fields/Desert1.cpp) | 24 | active | ConfigureDesert1 @ 5 (19) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert1.h](../../src/game/world/fields/Desert1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert2.cpp](../../src/game/world/fields/Desert2.cpp) | 21 | active | ConfigureDesert2 @ 5 (16) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert2.h](../../src/game/world/fields/Desert2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert3.cpp](../../src/game/world/fields/Desert3.cpp) | 32 | active | ConfigureDesert3 @ 5 (27) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert3.h](../../src/game/world/fields/Desert3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert4.cpp](../../src/game/world/fields/Desert4.cpp) | 29 | active | ConfigureDesert4 @ 5 (24) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert4.h](../../src/game/world/fields/Desert4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon1.cpp](../../src/game/world/fields/Dungeon1.cpp) | 28 | active | ConfigureDungeon1 @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon1.h](../../src/game/world/fields/Dungeon1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon2.cpp](../../src/game/world/fields/Dungeon2.cpp) | 35 | active | ConfigureDungeon2 @ 5 (30) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon2.h](../../src/game/world/fields/Dungeon2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon3.cpp](../../src/game/world/fields/Dungeon3.cpp) | 25 | active | ConfigureDungeon3 @ 5 (20) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon3.h](../../src/game/world/fields/Dungeon3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon4.cpp](../../src/game/world/fields/Dungeon4.cpp) | 94 | active | ConfigureDungeon4 @ 5 (89) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon4.h](../../src/game/world/fields/Dungeon4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon5.cpp](../../src/game/world/fields/Dungeon5.cpp) | 80 | active | ConfigureDungeon5 @ 5 (75) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon5.h](../../src/game/world/fields/Dungeon5.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon6.cpp](../../src/game/world/fields/Dungeon6.cpp) | 61 | active | ConfigureDungeon6 @ 5 (56) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon6.h](../../src/game/world/fields/Dungeon6.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon7.cpp](../../src/game/world/fields/Dungeon7.cpp) | 31 | active | ConfigureDungeon7 @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon7.h](../../src/game/world/fields/Dungeon7.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon8.cpp](../../src/game/world/fields/Dungeon8.cpp) | 33 | active | ConfigureDungeon8 @ 5 (28) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon8.h](../../src/game/world/fields/Dungeon8.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon9.cpp](../../src/game/world/fields/Dungeon9.cpp) | 27 | active | ConfigureDungeon9 @ 5 (22) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon9.h](../../src/game/world/fields/Dungeon9.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/FieldDefinitionContext.h](../../src/game/world/fields/FieldDefinitionContext.h) | 20 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest1.cpp](../../src/game/world/fields/Forest1.cpp) | 26 | active | ConfigureForest1 @ 5 (21) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest1.h](../../src/game/world/fields/Forest1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest2.cpp](../../src/game/world/fields/Forest2.cpp) | 38 | active | ConfigureForest2 @ 5 (33) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest2.h](../../src/game/world/fields/Forest2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest3.cpp](../../src/game/world/fields/Forest3.cpp) | 50 | active | ConfigureForest3 @ 5 (45) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest3.h](../../src/game/world/fields/Forest3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForestVillage.cpp](../../src/game/world/fields/ForestVillage.cpp) | 31 | active | ConfigureForestVillage @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForestVillage.h](../../src/game/world/fields/ForestVillage.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall1.cpp](../../src/game/world/fields/ForeverFall1.cpp) | 65 | active | ConfigureForeverFall1 @ 5 (60) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall1.h](../../src/game/world/fields/ForeverFall1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall2.cpp](../../src/game/world/fields/ForeverFall2.cpp) | 37 | active | ConfigureForeverFall2 @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall2.h](../../src/game/world/fields/ForeverFall2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall3.cpp](../../src/game/world/fields/ForeverFall3.cpp) | 46 | active | ConfigureForeverFall3 @ 5 (41) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall3.h](../../src/game/world/fields/ForeverFall3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall4.cpp](../../src/game/world/fields/ForeverFall4.cpp) | 47 | active | ConfigureForeverFall4 @ 5 (42) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall4.h](../../src/game/world/fields/ForeverFall4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Greedy.cpp](../../src/game/world/fields/Greedy.cpp) | 56 | active | ConfigureGreedy @ 5 (51) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Greedy.h](../../src/game/world/fields/Greedy.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice1.cpp](../../src/game/world/fields/Ice1.cpp) | 37 | active | ConfigureIce1 @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice1.h](../../src/game/world/fields/Ice1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice2.cpp](../../src/game/world/fields/Ice2.cpp) | 29 | active | ConfigureIce2 @ 5 (24) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice2.h](../../src/game/world/fields/Ice2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/IceUra.cpp](../../src/game/world/fields/IceUra.cpp) | 30 | active | ConfigureIceUra @ 5 (25) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/IceUra.h](../../src/game/world/fields/IceUra.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron1.cpp](../../src/game/world/fields/Iron1.cpp) | 46 | active | ConfigureIron1 @ 5 (41) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron1.h](../../src/game/world/fields/Iron1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron2.cpp](../../src/game/world/fields/Iron2.cpp) | 44 | active | ConfigureIron2 @ 5 (39) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron2.h](../../src/game/world/fields/Iron2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostIsland.cpp](../../src/game/world/fields/LostIsland.cpp) | 34 | active | ConfigureLostIsland @ 5 (29) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostIsland.h](../../src/game/world/fields/LostIsland.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostTemple.cpp](../../src/game/world/fields/LostTemple.cpp) | 23 | active | ConfigureLostTemple @ 5 (18) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostTemple.h](../../src/game/world/fields/LostTemple.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Mine1.cpp](../../src/game/world/fields/Mine1.cpp) | 24 | active | ConfigureMine1 @ 5 (19) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Mine1.h](../../src/game/world/fields/Mine1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/MorionCave.cpp](../../src/game/world/fields/MorionCave.cpp) | 51 | active | ConfigureMorionCave @ 5 (46) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/MorionCave.h](../../src/game/world/fields/MorionCave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Office.cpp](../../src/game/world/fields/Office.cpp) | 20 | active | ConfigureOffice @ 5 (15) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Office.h](../../src/game/world/fields/Office.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Pilai.cpp](../../src/game/world/fields/Pilai.cpp) | 102 | active | ConfigurePilai @ 5 (97) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Pilai.h](../../src/game/world/fields/Pilai.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/QuestIV.cpp](../../src/game/world/fields/QuestIV.cpp) | 21 | active | ConfigureQuestIV @ 5 (16) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/QuestIV.h](../../src/game/world/fields/QuestIV.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ricarten.cpp](../../src/game/world/fields/Ricarten.cpp) | 59 | active | ConfigureRicarten @ 5 (54) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ricarten.h](../../src/game/world/fields/Ricarten.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin1.cpp](../../src/game/world/fields/Ruin1.cpp) | 29 | active | ConfigureRuin1 @ 5 (24) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin1.h](../../src/game/world/fields/Ruin1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin2.cpp](../../src/game/world/fields/Ruin2.cpp) | 31 | active | ConfigureRuin2 @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin2.h](../../src/game/world/fields/Ruin2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin3.cpp](../../src/game/world/fields/Ruin3.cpp) | 23 | active | ConfigureRuin3 @ 5 (18) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin3.h](../../src/game/world/fields/Ruin3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin4.cpp](../../src/game/world/fields/Ruin4.cpp) | 22 | active | ConfigureRuin4 @ 5 (17) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin4.h](../../src/game/world/fields/Ruin4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod1.cpp](../../src/game/world/fields/Sod1.cpp) | 37 | active | ConfigureSod1 @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod1.h](../../src/game/world/fields/Sod1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod2.cpp](../../src/game/world/fields/Sod2.cpp) | 19 | active | ConfigureSod2 @ 5 (14) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod2.h](../../src/game/world/fields/Sod2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/TempskronCave.cpp](../../src/game/world/fields/TempskronCave.cpp) | 48 | active | ConfigureTempskronCave @ 5 (43) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/TempskronCave.h](../../src/game/world/fields/TempskronCave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/playsub.cpp](../../src/game/world/playsub.cpp) | 3745 | active | GetItemAbsorb @ 1568 (390) | 0 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/world/playsub.h](../../src/game/world/playsub.h) | 316 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/game/world/sinWarpGate.cpp](../../src/game/world/sinWarpGate.cpp) | 421 | active | cSINWARPGATE::LButtonDown @ 212 (87) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/sinWarpGate.h](../../src/game/world/sinWarpGate.h) | 85 | header-not-translation-unit | — | 3 / 0 / 0 | header-contrato-ou-dados |
| [src/network/dispatch/ActorPlayReceive.cpp](../../src/network/dispatch/ActorPlayReceive.cpp) | 792 | active | smCHAR::RecvPlayData2 @ 35 (457) | 0 / 0 / 0 | candidato-a-extracao |
| [src/network/dispatch/netplay.cpp](../../src/network/dispatch/netplay.cpp) | 12569 | active | SendChatMessageToServer @ 4568 (600) | 0 / 0 / 4 | candidato-a-extracao + análise dirigida (JSON) |
| [src/network/dispatch/netplay.h](../../src/network/dispatch/netplay.h) | 488 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/network/protocol/ActorInfoMessages.cpp](../../src/network/protocol/ActorInfoMessages.cpp) | 359 | active | smCHAR::FormSetPlayerInfo @ 35 (240) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/ActorPlayBuffers.cpp](../../src/network/protocol/ActorPlayBuffers.cpp) | 311 | active | smCHAR::MakePlayBuffFromRecvData @ 184 (127) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/ActorPlaySend.cpp](../../src/network/protocol/ActorPlaySend.cpp) | 784 | active | smCHAR::MakeTransPlayData @ 195 (460) | 0 / 0 / 0 | candidato-a-extracao |
| [src/network/protocol/smPacket.h](../../src/network/protocol/smPacket.h) | 2763 | header-not-translation-unit | rsSERVER_CONFIG @ 2638 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/network/transport/AreaServer.cpp](../../src/network/transport/AreaServer.cpp) | 331 | active | AreaServer_ControlThread @ 66 (234) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/transport/AreaServer.h](../../src/network/transport/AreaServer.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/network/transport/smwsock.cpp](../../src/network/transport/smwsock.cpp) | 3047 | active | smTransRecvThreadProc @ 286 (297) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/network/transport/smwsock.h](../../src/network/transport/smwsock.h) | 340 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/persistence/characters/PotionRecordDecode.cpp](../../src/persistence/characters/PotionRecordDecode.cpp) | 120 | active | DecodeCompress_ItemPotion @ 47 (74) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/persistence/characters/record.cpp](../../src/persistence/characters/record.cpp) | 5919 | active | rsRECORD_DBASE::ResotrRecordData @ 1310 (902) | 0 / 0 / 3 | candidato-a-extracao + análise dirigida (JSON) |
| [src/persistence/characters/record.h](../../src/persistence/characters/record.h) | 347 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/AtomicFile.h](../../src/platform/AtomicFile.h) | 19 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/CrashHandler.h](../../src/platform/CrashHandler.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Crypto.h](../../src/platform/Crypto.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Directory.h](../../src/platform/Directory.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/FileSystem.h](../../src/platform/FileSystem.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Http.h](../../src/platform/Http.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Input.h](../../src/platform/Input.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Network.h](../../src/platform/Network.h) | 37 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Platform.h](../../src/platform/Platform.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/ServerConsole.h](../../src/platform/ServerConsole.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/System.h](../../src/platform/System.h) | 25 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Types.h](../../src/platform/Types.h) | 50 | header-not-translation-unit | RuntimePointerKey32 @ 45 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/Window.h](../../src/platform/Window.h) | 21 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/common/AssetPath.cpp](../../src/platform/common/AssetPath.cpp) | 27 | active | NormalizeAssetPath @ 5 (12) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/Directory.cpp](../../src/platform/common/Directory.cpp) | 34 | active | ListDirectoryNames @ 9 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/Http.cpp](../../src/platform/common/Http.cpp) | 103 | active | HttpGet @ 65 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/ServerConsole.cpp](../../src/platform/common/ServerConsole.cpp) | 133 | active | ReportServerWorldLoaded @ 71 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/input/Ime.cpp](../../src/platform/input/Ime.cpp) | 385 | active | ImeClass::OnButtonChangemode @ 300 (86) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/input/Ime.h](../../src/platform/input/Ime.h) | 72 | header-not-translation-unit | SetHWND @ 40 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/linux/Crypto.cpp](../../src/platform/linux/Crypto.cpp) | 22 | active | DerivePasswordKey @ 14 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/macos/Crypto.cpp](../../src/platform/macos/Crypto.cpp) | 20 | not-in-compile-commands | DerivePasswordKey @ 13 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/AtomicFile.cpp](../../src/platform/posix/AtomicFile.cpp) | 143 | active | WriteFileAtomically @ 77 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/CrashHandler.cpp](../../src/platform/posix/CrashHandler.cpp) | 92 | active | InstallCrashHandler @ 71 (21) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/FileSystem.cpp](../../src/platform/posix/FileSystem.cpp) | 72 | active | ResolveCaseInsensitivePath @ 23 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/Network.cpp](../../src/platform/posix/Network.cpp) | 104 | active | WaitForSocket @ 59 (45) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/platform/posix/ServerMain.cpp](../../src/platform/posix/ServerMain.cpp) | 65 | active | main @ 27 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/System.cpp](../../src/platform/posix/System.cpp) | 62 | active | LocalTimeNow @ 13 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Capture.cpp](../../src/platform/sdl/Capture.cpp) | 85 | active | Capture @ 30 (56) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/ClientMain.cpp](../../src/platform/sdl/ClientMain.cpp) | 75 | active | QuoteArgument @ 15 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Dialogs.cpp](../../src/platform/sdl/Dialogs.cpp) | 24 | active | MessageBox @ 7 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Input.cpp](../../src/platform/sdl/Input.cpp) | 79 | active | CopyTextComposition @ 62 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Window.cpp](../../src/platform/sdl/Window.cpp) | 1514 | active | EditControlProcedure @ 479 (149) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/security/checkdll.cpp](../../src/platform/security/checkdll.cpp) | 134 | not-in-compile-commands | GetProcessModule @ 18 (76) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/security/cracker.cpp](../../src/platform/security/cracker.cpp) | 1004 | not-in-compile-commands | Start_nProtect @ 639 (117) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/security/cracker.h](../../src/platform/security/cracker.h) | 59 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/security/npkcrypt.h](../../src/platform/security/npkcrypt.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/settings/smReg.cpp](../../src/platform/settings/smReg.cpp) | 239 | active | LoadRegistryFile @ 88 (47) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/settings/smreg.h](../../src/platform/settings/smreg.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/FileApi.cpp](../../src/platform/win32_compat/FileApi.cpp) | 316 | active | FindFirstFile @ 230 (50) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/platform/win32_compat/Handle.h](../../src/platform/win32_compat/Handle.h) | 28 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/Imm.cpp](../../src/platform/win32_compat/Imm.cpp) | 147 | active | ImmSetCompositionWindow @ 110 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/Profile.cpp](../../src/platform/win32_compat/Profile.cpp) | 254 | active | WritePrivateProfileString @ 190 (65) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/ThreadApi.cpp](../../src/platform/win32_compat/ThreadApi.cpp) | 366 | active | CreateThread @ 192 (42) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/win32_compat/Win32Core.h](../../src/platform/win32_compat/Win32Core.h) | 187 | header-not-translation-unit | strcpy_s @ 131 (10) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/Winsock.cpp](../../src/platform/win32_compat/Winsock.cpp) | 319 | active | Run @ 111 (54) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/platform/win32_compat/Winsock.h](../../src/platform/win32_compat/Winsock.h) | 94 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/ZMOUSE.H](../../src/platform/win32_compat/ZMOUSE.H) | 8 | header-not-translation-unit | GET_WHEEL_DELTA_WPARAM @ 5 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/imm.h](../../src/platform/win32_compat/imm.h) | 105 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/io.h](../../src/platform/win32_compat/io.h) | 17 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/process.h](../../src/platform/win32_compat/process.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/tchar.h](../../src/platform/win32_compat/tchar.h) | 44 | header-not-translation-unit | _tcsrev @ 40 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/platform/win32_compat/windows.h](../../src/platform/win32_compat/windows.h) | 906 | header-not-translation-unit | WideCharToMultiByte @ 507 (58) | 0 / 0 / 2 | header-contrato-ou-dados |
| [src/platform/windows/AtomicFile.cpp](../../src/platform/windows/AtomicFile.cpp) | 125 | not-in-compile-commands | WriteFileAtomically @ 50 (59) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Capture.cpp](../../src/platform/windows/Capture.cpp) | 77 | not-in-compile-commands | Capture @ 23 (55) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/CrashHandler.cpp](../../src/platform/windows/CrashHandler.cpp) | 58 | not-in-compile-commands | InstallCrashHandler @ 32 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Crypto.cpp](../../src/platform/windows/Crypto.cpp) | 29 | not-in-compile-commands | DerivePasswordKey @ 15 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/FileSystem.cpp](../../src/platform/windows/FileSystem.cpp) | 28 | not-in-compile-commands | EnsureDirectory @ 13 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Network.cpp](../../src/platform/windows/Network.cpp) | 79 | not-in-compile-commands | WaitForSocket @ 45 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/System.cpp](../../src/platform/windows/System.cpp) | 35 | not-in-compile-commands | LocalTimeNow @ 10 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/diagnostics/mini_dump.cpp](../../src/platform/windows/diagnostics/mini_dump.cpp) | 118 | not-in-compile-commands | Mini_Dump::WriteMiniDump @ 32 (82) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/diagnostics/mini_dump.h](../../src/platform/windows/diagnostics/mini_dump.h) | 28 | header-not-translation-unit | VGetUserStreamArray @ 17 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/PresentationSettings.cpp](../../src/presentation/PresentationSettings.cpp) | 83 | active | ParseFrameRateLimit @ 28 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/PresentationSettings.h](../../src/presentation/PresentationSettings.h) | 29 | header-not-translation-unit | UsesVsync @ 18 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/actors/ActorEffects.cpp](../../src/presentation/actors/ActorEffects.cpp) | 620 | active | smCHAR::DrawMotionBlurTool @ 289 (195) | 2 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/actors/ActorRender.cpp](../../src/presentation/actors/ActorRender.cpp) | 1377 | active | smCHAR::Draw @ 293 (723) | 4 / 0 / 0 | candidato-a-extracao |
| [src/presentation/actors/ActorRenderSupport.h](../../src/presentation/actors/ActorRenderSupport.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/effectsnd.cpp](../../src/presentation/audio/effectsnd.cpp) | 1776 | active | WeaponPlaySound @ 1361 (179) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/effectsnd.h](../../src/presentation/audio/effectsnd.h) | 584 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/MicVolume.cpp](../../src/presentation/audio/voice/MicVolume.cpp) | 239 | not-in-compile-commands | CMicVolume::GetDeviceCtrl @ 160 (53) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/voice/MicVolume.h](../../src/presentation/audio/voice/MicVolume.h) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/Packet/Packet.cpp](../../src/presentation/audio/voice/Packet/Packet.cpp) | 201 | not-in-compile-commands | CPacket::Parsing @ 127 (65) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/voice/Packet/Packet.h](../../src/presentation/audio/voice/Packet/Packet.h) | 41 | header-not-translation-unit | GetData @ 22 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/Packet/PacketStruct.h](../../src/presentation/audio/voice/Packet/PacketStruct.h) | 353 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/Process/Process.cpp](../../src/presentation/audio/voice/Process/Process.cpp) | 722 | not-in-compile-commands | CProcess::InitRemoteProcess @ 90 (114) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/audio/voice/Process/Process.h](../../src/presentation/audio/voice/Process/Process.h) | 85 | header-not-translation-unit | GetbIsStart @ 56 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/Util.cpp](../../src/presentation/audio/voice/Util.cpp) | 193 | not-in-compile-commands | SocketError @ 51 (143) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/voice/Util.h](../../src/presentation/audio/voice/Util.h) | 4 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/YgyHeader.h](../../src/presentation/audio/voice/YgyHeader.h) | 30 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/audio/voice/memmap/memmap.cpp](../../src/presentation/audio/voice/memmap/memmap.cpp) | 130 | not-in-compile-commands | CMemMap::InitMemoryMap @ 53 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/voice/memmap/memmap.h](../../src/presentation/audio/voice/memmap/memmap.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/camera/CAutoCamera.cpp](../../src/presentation/camera/CAutoCamera.cpp) | 794 | active | CAutoCamera::ReadASE_AutoCamera @ 106 (283) | 0 / 0 / 8 | manter-ate-evidencia |
| [src/presentation/camera/CAutoCamera.h](../../src/presentation/camera/CAutoCamera.h) | 70 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/AssaEffect.cpp](../../src/presentation/effects/AssaEffect.cpp) | 651 | active | MoveAssaEffect @ 138 (194) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/presentation/effects/AssaEffect.h](../../src/presentation/effects/AssaEffect.h) | 525 | header-not-translation-unit | Main @ 190 (92) | 15 / 0 / 1 | header-contrato-ou-dados |
| [src/presentation/effects/AssaParticle.cpp](../../src/presentation/effects/AssaParticle.cpp) | 10126 | active | cASSAPARTSHOT::Main @ 245 (361) | 38 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/AssaParticle.h](../../src/presentation/effects/AssaParticle.h) | 1319 | header-not-translation-unit | SetPosLength @ 202 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/AssaParticle7.cpp](../../src/presentation/effects/AssaParticle7.cpp) | 160 | active | AssaParticle7_Hit @ 57 (103) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaParticle7.h](../../src/presentation/effects/AssaParticle7.h) | 22 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/AssaTestParticle.cpp](../../src/presentation/effects/AssaTestParticle.cpp) | 79 | active | sinAssaParticleTestKeyDown @ 39 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaTestParticle.h](../../src/presentation/effects/AssaTestParticle.h) | 26 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/AssaUtil.cpp](../../src/presentation/effects/AssaUtil.cpp) | 1350 | active | LoadResFile @ 146 (210) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/presentation/effects/AssaUtil.h](../../src/presentation/effects/AssaUtil.h) | 86 | header-not-translation-unit | AddData @ 50 (23) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoEffect.cpp](../../src/presentation/effects/HoEffect.cpp) | 13814 | active | HoEffectMgr::StartSkill @ 4431 (2218) | 25 / 0 / 256 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/HoEffect.h](../../src/presentation/effects/HoEffect.h) | 911 | header-not-translation-unit | SetPhysics @ 223 (17) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoLogic.cpp](../../src/presentation/effects/HoLogic.cpp) | 2956 | active | HoEffectShield::CreatePathFace @ 845 (332) | 6 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/HoLogic.h](../../src/presentation/effects/HoLogic.h) | 328 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoMinMax.cpp](../../src/presentation/effects/HoMinMax.cpp) | 48 | active | RandomNumber @ 35 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoMinMax.h](../../src/presentation/effects/HoMinMax.h) | 117 | header-not-translation-unit | RemoveQuotes @ 19 (12) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoNewParticle.cpp](../../src/presentation/effects/HoNewParticle.cpp) | 3288 | active | HoNewParticleEventSequence::Draw @ 2922 (279) | 4 / 0 / 22 | candidato-a-extracao |
| [src/presentation/effects/HoNewParticle.h](../../src/presentation/effects/HoNewParticle.h) | 1624 | header-not-translation-unit | Main @ 547 (125) | 0 / 0 / 2 | header-contrato-ou-dados |
| [src/presentation/effects/HoNewParticleLinkHeader.h](../../src/presentation/effects/HoNewParticleLinkHeader.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoNewParticleMgr.cpp](../../src/presentation/effects/HoNewParticleMgr.cpp) | 389 | active | HoNewParticleMgr::Start @ 241 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoNewParticleMgr.h](../../src/presentation/effects/HoNewParticleMgr.h) | 153 | header-not-translation-unit | HoNewParticleMgr @ 64 (8) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoParticle.cpp](../../src/presentation/effects/HoParticle.cpp) | 2288 | active | HoParticleSystem::Start @ 218 (412) | 2 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/HoParticle.h](../../src/presentation/effects/HoParticle.h) | 203 | header-not-translation-unit | SetParent @ 72 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/HoPhysics.cpp](../../src/presentation/effects/HoPhysics.cpp) | 226 | active | HoPhysicsDest::Start @ 75 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoPhysics.h](../../src/presentation/effects/HoPhysics.h) | 129 | header-not-translation-unit | GetVector @ 111 (13) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/ParkFireCrackerTable.h](../../src/presentation/effects/ParkFireCrackerTable.h) | 31 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/Particle.cpp](../../src/presentation/effects/Particle.cpp) | 489 | active | smPARTICLE::SetParticle @ 55 (106) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/YameEffect.cpp](../../src/presentation/effects/YameEffect.cpp) | 238 | active | SetYameEffect @ 147 (92) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/presentation/effects/YameEffect.h](../../src/presentation/effects/YameEffect.h) | 521 | header-not-translation-unit | Main @ 189 (120) | 15 / 0 / 1 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectController.cpp](../../src/presentation/effects/controllers/HoEffectController.cpp) | 810 | active | HoEffectParticleController::Main @ 621 (62) | 0 / 0 / 7 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectController.h](../../src/presentation/effects/controllers/HoEffectController.h) | 503 | header-not-translation-unit | GetPos @ 329 (19) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectEvent.h](../../src/presentation/effects/controllers/HoEffectEvent.h) | 101 | header-not-translation-unit | SetFadeNextEvent @ 62 (6) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectMain.cpp](../../src/presentation/effects/controllers/HoEffectMain.cpp) | 462 | active | HoEffectMain::LuaBegin @ 77 (42) | 0 / 0 / 5 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectMain.h](../../src/presentation/effects/controllers/HoEffectMain.h) | 82 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectManager.cpp](../../src/presentation/effects/controllers/HoEffectManager.cpp) | 1578 | active | HoEffectType_MusPel::OnEvent @ 871 (187) | 2 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectManager.h](../../src/presentation/effects/controllers/HoEffectManager.h) | 414 | header-not-translation-unit | HoEffectType_MusPel @ 343 (18) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectModel.cpp](../../src/presentation/effects/controllers/HoEffectModel.cpp) | 281 | active | HoEffectTextureModel::UpdateView @ 132 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectModel.h](../../src/presentation/effects/controllers/HoEffectModel.h) | 197 | header-not-translation-unit | HoEffectTextureNameProperty @ 34 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectResMgr.cpp](../../src/presentation/effects/controllers/HoEffectResMgr.cpp) | 215 | active | HoEffectResMesh::LoadingRes @ 86 (24) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectResMgr.h](../../src/presentation/effects/controllers/HoEffectResMgr.h) | 84 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectUtil.cpp](../../src/presentation/effects/controllers/HoEffectUtil.cpp) | 49 | active | RandomNumber @ 36 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectUtil.h](../../src/presentation/effects/controllers/HoEffectUtil.h) | 54 | header-not-translation-unit | HoEffectMinMax @ 25 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoEffectView.cpp](../../src/presentation/effects/controllers/HoEffectView.cpp) | 672 | active | UpdateCreateMesh @ 272 (173) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectView.h](../../src/presentation/effects/controllers/HoEffectView.h) | 101 | header-not-translation-unit | SBillboardRenderInfo @ 44 (7) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoNewEffectFunction.cpp](../../src/presentation/effects/controllers/HoNewEffectFunction.cpp) | 900 | active | SkillMetalionImpulsionHit @ 13 (115) | 0 / 0 / 38 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoNewEffectFunction.h](../../src/presentation/effects/controllers/HoNewEffectFunction.h) | 53 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/controllers/HoNewEffectHeader.h](../../src/presentation/effects/controllers/HoNewEffectHeader.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/hoAssaParticleEffect.cpp](../../src/presentation/effects/hoAssaParticleEffect.cpp) | 6158 | active | ParkKelvezuSkill1 @ 4741 (126) | 0 / 0 / 166 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/hoAssaParticleEffect.h](../../src/presentation/effects/hoAssaParticleEffect.h) | 421 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/makeshadow.cpp](../../src/presentation/effects/makeshadow.cpp) | 293 | active | smVectMatrix @ 107 (137) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/makeshadow.h](../../src/presentation/effects/makeshadow.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/COLOR3.CPP](../../src/presentation/effects/math/COLOR3.CPP) | 21 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/COLOR3.H](../../src/presentation/effects/math/COLOR3.H) | 225 | header-not-translation-unit | Sat @ 56 (15) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/COLOR4.CPP](../../src/presentation/effects/math/COLOR4.CPP) | 21 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/MATRIX4.CPP](../../src/presentation/effects/math/MATRIX4.CPP) | 386 | active | matrix4::Rotate @ 41 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/MATRIX4.H](../../src/presentation/effects/math/MATRIX4.H) | 216 | header-not-translation-unit | matrix4 @ 42 (11) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/POINT3.CPP](../../src/presentation/effects/math/POINT3.CPP) | 38 | active | point3::point3 @ 20 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/POINT4.H](../../src/presentation/effects/math/POINT4.H) | 112 | header-not-translation-unit | point4 @ 29 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/bSphere3.h](../../src/presentation/effects/math/bSphere3.h) | 101 | header-not-translation-unit | bSphere3 @ 44 (16) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/color4.h](../../src/presentation/effects/math/color4.h) | 319 | header-not-translation-unit | Sat @ 80 (19) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/lineSeg3.h](../../src/presentation/effects/math/lineSeg3.h) | 25 | header-not-translation-unit | lineSeg3 @ 19 (3) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/mathGlobal.h](../../src/presentation/effects/math/mathGlobal.h) | 46 | header-not-translation-unit | FastFabs @ 33 (6) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/math/point3.h](../../src/presentation/effects/math/point3.h) | 303 | header-not-translation-unit | Spherical @ 48 (8) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/particle.h](../../src/presentation/effects/particle.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/script/PiScript.cpp](../../src/presentation/effects/script/PiScript.cpp) | 135 | active | PiScript::RegisterCommand @ 43 (37) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScript.h](../../src/presentation/effects/script/PiScript.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/script/PiScriptLuaCommand.cpp](../../src/presentation/effects/script/PiScriptLuaCommand.cpp) | 308 | active | luaCommand_InitMeshName @ 72 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScriptLuaCommand.h](../../src/presentation/effects/script/PiScriptLuaCommand.h) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/script/lua/lauxlib.h](../../src/presentation/effects/script/lua/lauxlib.h) | 146 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/script/lua/lua.h](../../src/presentation/effects/script/lua/lua.h) | 392 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/script/lua/lualib.h](../../src/presentation/effects/script/lua/lualib.h) | 56 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sin3D.cpp](../../src/presentation/effects/sin3D.cpp) | 314 | active | cSIN3D::sinDrawTexture @ 242 (72) | 18 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sin3D.h](../../src/presentation/effects/sin3D.h) | 66 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinAssaParticle.cpp](../../src/presentation/effects/sinAssaParticle.cpp) | 1312 | active | sinAssaParticleProcess @ 81 (145) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaParticle.h](../../src/presentation/effects/sinAssaParticle.h) | 129 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinAssaSkillEffect.cpp](../../src/presentation/effects/sinAssaSkillEffect.cpp) | 1148 | active | sinAssaSkillEffectProcess @ 106 (171) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaSkillEffect.h](../../src/presentation/effects/sinAssaSkillEffect.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinEffect.cpp](../../src/presentation/effects/sinEffect.cpp) | 676 | active | sinSetEffect @ 74 (115) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect.h](../../src/presentation/effects/sinEffect.h) | 172 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinEffect2.cpp](../../src/presentation/effects/sinEffect2.cpp) | 1580 | active | sinActiveEffect2 @ 591 (176) | 16 / 0 / 2 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect2.h](../../src/presentation/effects/sinEffect2.h) | 217 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinParticle.cpp](../../src/presentation/effects/sinParticle.cpp) | 1256 | active | SetInterEffectAging2 @ 332 (320) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinParticle.h](../../src/presentation/effects/sinParticle.h) | 116 | header-not-translation-unit | — | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinPublicEffect.cpp](../../src/presentation/effects/sinPublicEffect.cpp) | 1394 | active | sinPublicEffectMove @ 126 (268) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinPublicEffect.h](../../src/presentation/effects/sinPublicEffect.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinSkillEffect.cpp](../../src/presentation/effects/sinSkillEffect.cpp) | 2360 | active | sinSkillEffectMove @ 197 (417) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/sinSkillEffect.h](../../src/presentation/effects/sinSkillEffect.h) | 69 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/effects/sinWingItem.h](../../src/presentation/effects/sinWingItem.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/environment/HoSky.cpp](../../src/presentation/environment/HoSky.cpp) | 1231 | active | HoSky::Main @ 365 (208) | 8 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/HoSky.h](../../src/presentation/environment/HoSky.h) | 193 | header-not-translation-unit | HoSkyDrawInfo @ 58 (19) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/environment/Weather.cpp](../../src/presentation/environment/Weather.cpp) | 319 | active | DrawWeather @ 81 (236) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/pbackground.cpp](../../src/presentation/environment/pbackground.cpp) | 415 | active | smBACKGROUND::Init @ 22 (319) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/presentation/environment/pbackground.h](../../src/presentation/environment/pbackground.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/media/ParkDXPlayer.cpp](../../src/presentation/media/ParkDXPlayer.cpp) | 617 | active | CParkPlayer::LoadPlayerFile @ 466 (70) | 2 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/media/ParkDXPlayer.h](../../src/presentation/media/ParkDXPlayer.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/media/amstream.h](../../src/presentation/media/amstream.h) | 2295 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/presentation/ui/ActorHud.cpp](../../src/presentation/ui/ActorHud.cpp) | 175 | active | smCHAR::DrawStateBar @ 43 (66) | 3 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/GameHud.cpp](../../src/presentation/ui/GameHud.cpp) | 829 | active | DrawGameState @ 157 (672) | 12 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/GameHud.h](../../src/presentation/ui/GameHud.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/LoadingIndicator.cpp](../../src/presentation/ui/LoadingIndicator.cpp) | 120 | active | PresentLoadingLamp @ 49 (34) | 2 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/RenderDebugOverlay.cpp](../../src/presentation/ui/RenderDebugOverlay.cpp) | 202 | active | DrawRenderDebugOverlay @ 109 (93) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/RenderDebugOverlay.h](../../src/presentation/ui/RenderDebugOverlay.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/UiBitmapFont.cpp](../../src/presentation/ui/UiBitmapFont.cpp) | 138 | active | UiBitmapFont::Load @ 26 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/UiBitmapFont.h](../../src/presentation/ui/UiBitmapFont.h) | 55 | header-not-translation-unit | Loaded @ 29 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/UiDrawList.h](../../src/presentation/ui/UiDrawList.h) | 110 | header-not-translation-unit | AddTriangles @ 91 (17) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/UiSprite.h](../../src/presentation/ui/UiSprite.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/drawing/Drawsub.cpp](../../src/presentation/ui/drawing/Drawsub.cpp) | 496 | active | dsDrawTexImageFloat @ 260 (130) | 61 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/drawing/TextureDrawing.cpp](../../src/presentation/ui/drawing/TextureDrawing.cpp) | 315 | active | psDrawTexImage2 @ 238 (76) | 40 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/drawing/drawsub.h](../../src/presentation/ui/drawing/drawsub.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/events/BellatraFontEffect.cpp](../../src/presentation/ui/events/BellatraFontEffect.cpp) | 834 | active | DrawBellatraFontEffect @ 575 (156) | 3 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/events/BellatraFontEffect.h](../../src/presentation/ui/events/BellatraFontEffect.h) | 190 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/help/sinHelp.cpp](../../src/presentation/ui/help/sinHelp.cpp) | 3005 | active | cSINHELP::DrawText @ 1637 (344) | 16 / 0 / 1 | candidato-a-extracao |
| [src/presentation/ui/help/sinHelp.h](../../src/presentation/ui/help/sinHelp.h) | 232 | header-not-translation-unit | — | 7 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/help/sinHelpPet.cpp](../../src/presentation/ui/help/sinHelpPet.cpp) | 585 | active | cHELPPET::PetRandomBattleMessage @ 471 (66) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/ui/help/sinHelpPet.h](../../src/presentation/ui/help/sinHelpPet.h) | 134 | header-not-translation-unit | cHELPPET @ 78 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/help/sinParkPcBangPet.cpp](../../src/presentation/ui/help/sinParkPcBangPet.cpp) | 595 | active | cPCBANGPET::PetRandomBattleMessage @ 478 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinParkPcBangPet.h](../../src/presentation/ui/help/sinParkPcBangPet.h) | 134 | header-not-translation-unit | cPCBANGPET @ 78 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/help/sinPetMessage.cpp](../../src/presentation/ui/help/sinPetMessage.cpp) | 7 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinPetMessage.h](../../src/presentation/ui/help/sinPetMessage.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/login/HoLogin.cpp](../../src/presentation/ui/login/HoLogin.cpp) | 3669 | active | HoLogin::Draw @ 2725 (736) | 5 / 0 / 1 | candidato-a-extracao |
| [src/presentation/ui/login/HoLogin.h](../../src/presentation/ui/login/HoLogin.h) | 272 | header-not-translation-unit | — | 2 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/login/HoOpening.cpp](../../src/presentation/ui/login/HoOpening.cpp) | 1874 | active | HoOpening::Main @ 1420 (453) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/login/HoOpening.h](../../src/presentation/ui/login/HoOpening.h) | 167 | header-not-translation-unit | SetConnectError @ 153 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/maps/FullZoomMap.cpp](../../src/presentation/ui/maps/FullZoomMap.cpp) | 1660 | active | MainFullZoomMap @ 1513 (122) | 17 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/maps/FullZoomMap.h](../../src/presentation/ui/maps/FullZoomMap.h) | 29 | header-not-translation-unit | — | 1 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/maps/Minimap.cpp](../../src/presentation/ui/maps/Minimap.cpp) | 485 | active | DrawFieldMap @ 194 (88) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/party/HoParty.cpp](../../src/presentation/ui/party/HoParty.cpp) | 4963 | active | HoParty_KTJ::Draw @ 2918 (926) | 9 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/party/HoParty.h](../../src/presentation/ui/party/HoParty.h) | 193 | header-not-translation-unit | SetParty @ 125 (10) | 7 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/resource.h](../../src/presentation/ui/resource.h) | 53 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/sinInterFace.cpp](../../src/presentation/ui/sinInterFace.cpp) | 3286 | active | cINTERFACE::Draw @ 498 (640) | 3 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/sinInterFace.h](../../src/presentation/ui/sinInterFace.h) | 198 | header-not-translation-unit | — | 36 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/sinMessageBox.cpp](../../src/presentation/ui/sinMessageBox.cpp) | 2694 | active | cMESSAGEBOX::LButtonDown @ 439 (341) | 8 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/sinMessageBox.h](../../src/presentation/ui/sinMessageBox.h) | 343 | header-not-translation-unit | — | 11 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/sinMsg.cpp](../../src/presentation/ui/sinMsg.cpp) | 891 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/sinMsg.h](../../src/presentation/ui/sinMsg.h) | 376 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/text/ChatTextLayout.h](../../src/presentation/ui/text/ChatTextLayout.h) | 77 | header-not-translation-unit | WrapChatText @ 14 (63) | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/presentation/ui/text/FontImage.cpp](../../src/presentation/ui/text/FontImage.cpp) | 159 | active | DrawFontBackToTexture2D @ 48 (40) | 2 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/FontImage.h](../../src/presentation/ui/text/FontImage.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/text/HoTextFile.cpp](../../src/presentation/ui/text/HoTextFile.cpp) | 105 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/HoTextFile.h](../../src/presentation/ui/text/HoTextFile.h) | 20 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/presentation/ui/text/TextMessage.cpp](../../src/presentation/ui/text/TextMessage.cpp) | 57 | active | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/TextMessage.h](../../src/presentation/ui/text/TextMessage.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/BackendTypes.h](../../src/render/backends/BackendTypes.h) | 75 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/RenderBackend.h](../../src/render/backends/RenderBackend.h) | 29 | header-not-translation-unit | ~IRenderBackend @ 13 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11ActorResources.cpp](../../src/render/backends/d3d11/D3D11ActorResources.cpp) | 481 | not-in-compile-commands | D3D11ActorResources::Update @ 203 (117) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/d3d11/D3D11ActorResources.h](../../src/render/backends/d3d11/D3D11ActorResources.h) | 117 | header-not-translation-unit | Mesh @ 55 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11FilterEffect.cpp](../../src/render/backends/d3d11/D3D11FilterEffect.cpp) | 550 | not-in-compile-commands | D3D11FilterEffect::ResizeSceneTarget @ 360 (163) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11FilterEffect.h](../../src/render/backends/d3d11/D3D11FilterEffect.h) | 73 | header-not-translation-unit | Settings @ 26 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11GpuFrameProfiler.cpp](../../src/render/backends/d3d11/D3D11GpuFrameProfiler.cpp) | 189 | not-in-compile-commands | D3D11GpuFrameProfiler::Poll @ 124 (64) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11GpuFrameProfiler.h](../../src/render/backends/d3d11/D3D11GpuFrameProfiler.h) | 45 | header-not-translation-unit | Ready @ 24 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11Mesh.cpp](../../src/render/backends/d3d11/D3D11Mesh.cpp) | 278 | not-in-compile-commands | D3D11Mesh::UpdateDynamic @ 212 (65) | 0 / 0 / 3 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/d3d11/D3D11Mesh.h](../../src/render/backends/d3d11/D3D11Mesh.h) | 61 | header-not-translation-unit | Empty @ 31 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp](../../src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp) | 402 | not-in-compile-commands | D3D11ProjectedPrimitiveRenderer::Initialize @ 97 (105) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h](../../src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h) | 65 | header-not-translation-unit | IssuedVisibilityQueries @ 25 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11RenderBackend.cpp](../../src/render/backends/d3d11/D3D11RenderBackend.cpp) | 266 | not-in-compile-commands | D3D11RenderBackend::Initialize @ 44 (54) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11RenderBackend.h](../../src/render/backends/d3d11/D3D11RenderBackend.h) | 51 | header-not-translation-unit | SwapInterval @ 22 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11ShadowMap.cpp](../../src/render/backends/d3d11/D3D11ShadowMap.cpp) | 123 | not-in-compile-commands | D3D11ShadowMap::Initialize @ 29 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11ShadowMap.h](../../src/render/backends/d3d11/D3D11ShadowMap.h) | 41 | header-not-translation-unit | TexelSize @ 23 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11SkinnedGeometry.h](../../src/render/backends/d3d11/D3D11SkinnedGeometry.h) | 21 | header-not-translation-unit | ~D3D11SkinnedGeometry @ 13 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11StageRenderer.cpp](../../src/render/backends/d3d11/D3D11StageRenderer.cpp) | 1181 | not-in-compile-commands | D3D11StageRenderer::Initialize @ 222 (295) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/d3d11/D3D11StageRenderer.h](../../src/render/backends/d3d11/D3D11StageRenderer.h) | 114 | header-not-translation-unit | VisibleBatch @ 78 (10) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11StageResources.cpp](../../src/render/backends/d3d11/D3D11StageResources.cpp) | 108 | not-in-compile-commands | D3D11StageResources::UpdateTextures @ 55 (52) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11StageResources.h](../../src/render/backends/d3d11/D3D11StageResources.h) | 33 | header-not-translation-unit | Mesh @ 21 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11TextureCache.cpp](../../src/render/backends/d3d11/D3D11TextureCache.cpp) | 448 | not-in-compile-commands | D3D11TextureCache::Load @ 309 (138) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11TextureCache.h](../../src/render/backends/d3d11/D3D11TextureCache.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11UiRenderer.cpp](../../src/render/backends/d3d11/D3D11UiRenderer.cpp) | 509 | not-in-compile-commands | D3D11UiRenderer::Initialize @ 118 (144) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11UiRenderer.h](../../src/render/backends/d3d11/D3D11UiRenderer.h) | 69 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/d3d11/D3D11UiTextureCache.cpp](../../src/render/backends/d3d11/D3D11UiTextureCache.cpp) | 174 | not-in-compile-commands | D3D11UiTextureCache::Upload @ 11 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/d3d11/D3D11UiTextureCache.h](../../src/render/backends/d3d11/D3D11UiTextureCache.h) | 37 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLActorResources.cpp](../../src/render/backends/opengl/OpenGLActorResources.cpp) | 453 | active | OpenGLActorResources::Update @ 185 (117) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/opengl/OpenGLActorResources.h](../../src/render/backends/opengl/OpenGLActorResources.h) | 116 | header-not-translation-unit | Mesh @ 54 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLFilterEffect.cpp](../../src/render/backends/opengl/OpenGLFilterEffect.cpp) | 298 | active | OpenGLFilterEffect::Apply @ 242 (55) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLFilterEffect.h](../../src/render/backends/opengl/OpenGLFilterEffect.h) | 49 | header-not-translation-unit | Settings @ 21 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLFunctions.cpp](../../src/render/backends/opengl/OpenGLFunctions.cpp) | 581 | active | InitializeOpenGLFunctions @ 90 (492) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/render/backends/opengl/OpenGLGpuFrameProfiler.cpp](../../src/render/backends/opengl/OpenGLGpuFrameProfiler.cpp) | 143 | active | OpenGLGpuFrameProfiler::Poll @ 102 (40) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLGpuFrameProfiler.h](../../src/render/backends/opengl/OpenGLGpuFrameProfiler.h) | 43 | header-not-translation-unit | Ready @ 23 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLHeaders.h](../../src/render/backends/opengl/OpenGLHeaders.h) | 338 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLMesh.cpp](../../src/render/backends/opengl/OpenGLMesh.cpp) | 247 | active | OpenGLMesh::Upload @ 133 (40) | 0 / 0 / 2 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/opengl/OpenGLMesh.h](../../src/render/backends/opengl/OpenGLMesh.h) | 69 | header-not-translation-unit | Empty @ 32 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp](../../src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp) | 401 | active | OpenGLProjectedPrimitiveRenderer::Initialize @ 90 (125) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h](../../src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h) | 69 | header-not-translation-unit | IssuedVisibilityQueries @ 27 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLRenderBackend.cpp](../../src/render/backends/opengl/OpenGLRenderBackend.cpp) | 245 | active | OpenGLRenderBackend::Initialize @ 59 (102) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLRenderBackend.h](../../src/render/backends/opengl/OpenGLRenderBackend.h) | 49 | header-not-translation-unit | Device @ 27 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLShadowMap.cpp](../../src/render/backends/opengl/OpenGLShadowMap.cpp) | 139 | active | OpenGLShadowMap::Initialize @ 16 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLShadowMap.h](../../src/render/backends/opengl/OpenGLShadowMap.h) | 43 | header-not-translation-unit | TexelSize @ 22 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLSkinnedGeometry.h](../../src/render/backends/opengl/OpenGLSkinnedGeometry.h) | 23 | header-not-translation-unit | ~OpenGLSkinnedGeometry @ 13 (6) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLStageRenderer.cpp](../../src/render/backends/opengl/OpenGLStageRenderer.cpp) | 1090 | active | OpenGLStageRenderer::Initialize @ 339 (164) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/backends/opengl/OpenGLStageRenderer.h](../../src/render/backends/opengl/OpenGLStageRenderer.h) | 107 | header-not-translation-unit | VisibleBatch @ 79 (13) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLStageResources.cpp](../../src/render/backends/opengl/OpenGLStageResources.cpp) | 118 | active | OpenGLStageResources::UpdateTextures @ 53 (64) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLStageResources.h](../../src/render/backends/opengl/OpenGLStageResources.h) | 35 | header-not-translation-unit | Mesh @ 21 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLTextureCache.cpp](../../src/render/backends/opengl/OpenGLTextureCache.cpp) | 383 | active | OpenGLTextureCache::Load @ 290 (92) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLTextureCache.h](../../src/render/backends/opengl/OpenGLTextureCache.h) | 50 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLUiRenderer.cpp](../../src/render/backends/opengl/OpenGLUiRenderer.cpp) | 452 | active | OpenGLUiRenderer::Initialize @ 72 (121) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLUiRenderer.h](../../src/render/backends/opengl/OpenGLUiRenderer.h) | 70 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLUiTextureCache.cpp](../../src/render/backends/opengl/OpenGLUiTextureCache.cpp) | 136 | active | OpenGLUiTextureCache::LoadWithOpacity @ 53 (43) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLUiTextureCache.h](../../src/render/backends/opengl/OpenGLUiTextureCache.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/backends/opengl/OpenGLVertexArray.cpp](../../src/render/backends/opengl/OpenGLVertexArray.cpp) | 85 | active | CreateVertexArray @ 10 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/opengl/OpenGLVertexArray.h](../../src/render/backends/opengl/OpenGLVertexArray.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/materials/MaterialDescriptor.h](../../src/render/materials/MaterialDescriptor.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/passes/DirectionalShadowPass.cpp](../../src/render/passes/DirectionalShadowPass.cpp) | 257 | active | ModernRenderSystem::UpdateDirectionalShadows @ 113 (128) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/FilterEffectSettings.h](../../src/render/passes/FilterEffectSettings.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/passes/PresentationPass.cpp](../../src/render/passes/PresentationPass.cpp) | 225 | active | ModernRenderSystem::TestDepthVisibility @ 186 (38) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/SceneReplayPass.cpp](../../src/render/passes/SceneReplayPass.cpp) | 100 | active | ModernRenderSystem::FlushWorld @ 44 (56) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/ShadowMaterialPolicy.h](../../src/render/passes/ShadowMaterialPolicy.h) | 30 | header-not-translation-unit | ConfigureShadowReceiver @ 22 (8) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/passes/WorldPass.cpp](../../src/render/passes/WorldPass.cpp) | 108 | active | ModernRenderSystem::DrawMesh @ 13 (18) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/profiling/CpuDurationScope.h](../../src/render/profiling/CpuDurationScope.h) | 24 | header-not-translation-unit | ~CpuDurationScope @ 13 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/profiling/FrameMetrics.cpp](../../src/render/profiling/FrameMetrics.cpp) | 259 | active | Run @ 139 (40) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/FrameMetrics.h](../../src/render/profiling/FrameMetrics.h) | 62 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/profiling/GameFrameTiming.h](../../src/render/profiling/GameFrameTiming.h) | 44 | header-not-translation-unit | FrameMetricsRequested @ 9 (8) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/profiling/GpuFrameProfiler.h](../../src/render/profiling/GpuFrameProfiler.h) | 48 | header-not-translation-unit | GpuProfilePassBit @ 42 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/profiling/RenderDiagnostics.h](../../src/render/profiling/RenderDiagnostics.h) | 67 | header-not-translation-unit | Record @ 38 (22) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/profiling/RenderFrameMetrics.h](../../src/render/profiling/RenderFrameMetrics.h) | 235 | header-not-translation-unit | Initialize @ 63 (51) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/resources/BufferBounds.h](../../src/render/resources/BufferBounds.h) | 36 | header-not-translation-unit | TryD3D11ByteWidth @ 26 (9) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/resources/CaptureImage.cpp](../../src/render/resources/CaptureImage.cpp) | 176 | active | DrawTimestamp @ 115 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/resources/CaptureImage.h](../../src/render/resources/CaptureImage.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/resources/ConstantBufferCache.h](../../src/render/resources/ConstantBufferCache.h) | 36 | header-not-translation-unit | Commit @ 24 (5) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/ClipVolume.cpp](../../src/render/scene/ClipVolume.cpp) | 50 | active | ClipVolume::ClipVolume @ 6 (18) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/ClipVolume.h](../../src/render/scene/ClipVolume.h) | 25 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados + análise dirigida (JSON) |
| [src/render/scene/DepthVisibility.h](../../src/render/scene/DepthVisibility.h) | 56 | header-not-translation-unit | Vertices @ 36 (19) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/ProjectedPrimitive.h](../../src/render/scene/ProjectedPrimitive.h) | 80 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/RenderMath.cpp](../../src/render/scene/RenderMath.cpp) | 251 | active | BuildDirectionalLightViewProjection @ 174 (75) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/RenderMath.h](../../src/render/scene/RenderMath.h) | 59 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/RenderMesh.cpp](../../src/render/scene/RenderMesh.cpp) | 1207 | active | BuildSkinnedMeshSource @ 309 (128) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/RenderMesh.h](../../src/render/scene/RenderMesh.h) | 287 | header-not-translation-unit | Contains @ 29 (6) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/RenderSystem.cpp](../../src/render/scene/RenderSystem.cpp) | 310 | active | ModernRenderSystem::EndFrame @ 135 (163) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/RenderSystem.h](../../src/render/scene/RenderSystem.h) | 272 | header-not-translation-unit | DirectionalShadowsActive @ 57 (8) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/SceneCommands.cpp](../../src/render/scene/SceneCommands.cpp) | 61 | active | SceneCommands::Clear @ 45 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/SceneCommands.h](../../src/render/scene/SceneCommands.h) | 79 | header-not-translation-unit | Entries @ 61 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/ShadowBatchState.cpp](../../src/render/scene/ShadowBatchState.cpp) | 33 | active | CaptureShadowBatchState @ 7 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ShadowBatchState.h](../../src/render/scene/ShadowBatchState.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/ShadowFrameResources.cpp](../../src/render/scene/ShadowFrameResources.cpp) | 90 | active | ShadowFrameResources::CaptureBatches @ 37 (31) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/ShadowFrameResources.h](../../src/render/scene/ShadowFrameResources.h) | 43 | header-not-translation-unit | Size @ 34 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/SkinnedBounds.cpp](../../src/render/scene/SkinnedBounds.cpp) | 109 | active | SkinnedBounds::Build @ 10 (51) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/SkinnedBounds.h](../../src/render/scene/SkinnedBounds.h) | 33 | header-not-translation-unit | Clear @ 16 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/WorldBatchState.cpp](../../src/render/scene/WorldBatchState.cpp) | 26 | active | CaptureWorldBatchState @ 7 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/WorldBatchState.h](../../src/render/scene/WorldBatchState.h) | 20 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/scene/WorldFrameResources.cpp](../../src/render/scene/WorldFrameResources.cpp) | 105 | active | WorldFrameResources::CaptureBatches @ 45 (27) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/WorldFrameResources.h](../../src/render/scene/WorldFrameResources.h) | 52 | header-not-translation-unit | Size @ 41 (1) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/render/shaders/glsl/opengl_actor_interface.glsl](../../src/render/shaders/glsl/opengl_actor_interface.glsl) | 14 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_filter_fragment.glsl](../../src/render/shaders/glsl/opengl_filter_fragment.glsl) | 40 | shader-not-translation-unit | main @ 15 (26) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_filter_vertex.glsl](../../src/render/shaders/glsl/opengl_filter_vertex.glsl) | 8 | shader-not-translation-unit | main @ 3 (6) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_projected_fragment.glsl](../../src/render/shaders/glsl/opengl_projected_fragment.glsl) | 81 | shader-not-translation-unit | ApplyColor @ 27 (14) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_projected_vertex.glsl](../../src/render/shaders/glsl/opengl_projected_vertex.glsl) | 33 | shader-not-translation-unit | main @ 22 (12) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_fragment.glsl](../../src/render/shaders/glsl/opengl_shadow_fragment.glsl) | 8 | shader-not-translation-unit | main @ 4 (5) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_receiver.glsl](../../src/render/shaders/glsl/opengl_shadow_receiver.glsl) | 127 | shader-not-translation-unit | EvaluateDirectionalShadow @ 85 (43) | 0 / 0 / 0 | shader + análise dirigida (JSON) |
| [src/render/shaders/glsl/opengl_shadow_skinned_vertex.glsl](../../src/render/shaders/glsl/opengl_shadow_skinned_vertex.glsl) | 13 | shader-not-translation-unit | main @ 6 (8) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_vertex.glsl](../../src/render/shaders/glsl/opengl_shadow_vertex.glsl) | 10 | shader-not-translation-unit | main @ 5 (6) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_constants.glsl](../../src/render/shaders/glsl/opengl_stage_constants.glsl) | 21 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_fragment.glsl](../../src/render/shaders/glsl/opengl_stage_fragment.glsl) | 46 | shader-not-translation-unit | main @ 17 (30) | 0 / 0 / 0 | shader + análise dirigida (JSON) |
| [src/render/shaders/glsl/opengl_stage_fragment_interface.glsl](../../src/render/shaders/glsl/opengl_stage_fragment_interface.glsl) | 13 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_skinned_vertex.glsl](../../src/render/shaders/glsl/opengl_stage_skinned_vertex.glsl) | 92 | shader-not-translation-unit | main @ 57 (36) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_version.glsl](../../src/render/shaders/glsl/opengl_stage_version.glsl) | 1 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_vertex.glsl](../../src/render/shaders/glsl/opengl_stage_vertex.glsl) | 70 | shader-not-translation-unit | main @ 36 (35) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_ui_fragment.glsl](../../src/render/shaders/glsl/opengl_ui_fragment.glsl) | 20 | shader-not-translation-unit | main @ 11 (10) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_ui_vertex.glsl](../../src/render/shaders/glsl/opengl_ui_vertex.glsl) | 25 | shader-not-translation-unit | main @ 15 (11) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_filter.hlsl](../../src/render/shaders/hlsl/d3d11_filter.hlsl) | 43 | shader-not-translation-unit | VSMain @ 12 (9) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_projected.hlsl](../../src/render/shaders/hlsl/d3d11_projected.hlsl) | 148 | shader-not-translation-unit | VSMain @ 61 (16) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_shadow.hlsl](../../src/render/shaders/hlsl/d3d11_shadow.hlsl) | 62 | shader-not-translation-unit | register @ 4 (18) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_shadow_receiver.hlsl](../../src/render/shaders/hlsl/d3d11_shadow_receiver.hlsl) | 116 | shader-not-translation-unit | EvaluateDirectionalShadow @ 74 (43) | 0 / 0 / 0 | shader + análise dirigida (JSON) |
| [src/render/shaders/hlsl/d3d11_stage.hlsl](../../src/render/shaders/hlsl/d3d11_stage.hlsl) | 111 | shader-not-translation-unit | VSMain @ 80 (32) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_stage_fragment.hlsl](../../src/render/shaders/hlsl/d3d11_stage_fragment.hlsl) | 37 | shader-not-translation-unit | ApplyTextureOperation @ 1 (14) | 0 / 0 / 0 | shader + análise dirigida (JSON) |
| [src/render/shaders/hlsl/d3d11_stage_skinned.hlsl](../../src/render/shaders/hlsl/d3d11_stage_skinned.hlsl) | 133 | shader-not-translation-unit | VSMain @ 101 (33) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_ui.hlsl](../../src/render/shaders/hlsl/d3d11_ui.hlsl) | 1 | shader-not-translation-unit | register @ 1 (1) | 0 / 0 / 0 | shader |
| [src/serialization/LegacyRecordData.cpp](../../src/serialization/LegacyRecordData.cpp) | 251 | active | Decode @ 152 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/serialization/LegacyRecordData.h](../../src/serialization/LegacyRecordData.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/serialization/ZeroRunCodec.cpp](../../src/serialization/ZeroRunCodec.cpp) | 113 | active | EecodeCompress @ 6 (56) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/serialization/ZeroRunCodec.h](../../src/serialization/ZeroRunCodec.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/LegacyBinaryReader.h](../../src/smLib3d/LegacyBinaryReader.h) | 108 | header-not-translation-unit | LegacyBinaryReader @ 16 (12) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/LegacyLoadContext.cpp](../../src/smLib3d/LegacyLoadContext.cpp) | 24 | active | LegacyLoadScope::LegacyLoadScope @ 13 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/LegacyLoadContext.h](../../src/smLib3d/LegacyLoadContext.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/ModelIndex.cpp](../../src/smLib3d/ModelIndex.cpp) | 242 | active | ConvertLegacy @ 175 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/ModelIndex.h](../../src/smLib3d/ModelIndex.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smFileFormat.h](../../src/smLib3d/smFileFormat.h) | 188 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smGeosub.h](../../src/smLib3d/smGeosub.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smJpeg.cpp](../../src/smLib3d/smJpeg.cpp) | 1417 | active | CJpeg::SaveJPG @ 768 (228) | 0 / 0 / 19 | manter-ate-evidencia |
| [src/smLib3d/smJpeg.h](../../src/smLib3d/smJpeg.h) | 144 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smMap3d.cpp](../../src/smLib3d/smMap3d.cpp) | 443 | active | MakeMapTable @ 210 (215) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/smMap3d.h](../../src/smLib3d/smMap3d.h) | 43 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smObj3d.cpp](../../src/smLib3d/smObj3d.cpp) | 2752 | active | smOBJ3D::TmAnimation @ 1249 (222) | 0 / 9 / 18 | candidato-a-extracao + análise dirigida (JSON) |
| [src/smLib3d/smObj3d.h](../../src/smLib3d/smObj3d.h) | 365 | header-not-translation-unit | HasNormalEndpoints @ 187 (4) | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smRead3d.cpp](../../src/smLib3d/smRead3d.cpp) | 3436 | active | ReadASE_GEOMOBJECT @ 1181 (648) | 0 / 0 / 36 | candidato-a-extracao |
| [src/smLib3d/smRead3d.h](../../src/smLib3d/smRead3d.h) | 84 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smRend3d.cpp](../../src/smLib3d/smRend3d.cpp) | 4728 | active | smRENDER3D::AddStageVertex @ 1033 (237) | 251 / 0 / 4 | candidato-a-extracao + análise dirigida (JSON) |
| [src/smLib3d/smSin.cpp](../../src/smLib3d/smSin.cpp) | 66 | active | initSinCos @ 45 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/smSin.h](../../src/smLib3d/smSin.h) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smStage3d.cpp](../../src/smLib3d/smStage3d.cpp) | 2278 | active | smSTAGE3D::CheckNextMove @ 578 (157) | 0 / 0 / 19 | candidato-a-extracao |
| [src/smLib3d/smStage3d.h](../../src/smLib3d/smStage3d.h) | 208 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smStgObj.cpp](../../src/smLib3d/smStgObj.cpp) | 290 | active | smSTAGE_OBJECT::AddObjectFile @ 172 (80) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/smStgObj.h](../../src/smLib3d/smStgObj.h) | 56 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smTexture.cpp](../../src/smLib3d/smTexture.cpp) | 1558 | active | smMATERIAL_GROUP::AddMaterial @ 776 (269) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/smLib3d/smTexture.h](../../src/smLib3d/smTexture.h) | 238 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smType.h](../../src/smLib3d/smType.h) | 703 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smd3d.h](../../src/smLib3d/smd3d.h) | 30 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smgeosub.cpp](../../src/smLib3d/smgeosub.cpp) | 614 | active | PointInTri @ 16 (131) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/smmatrix.cpp](../../src/smLib3d/smmatrix.cpp) | 1150 | active | D3DMath_QuaternionSlerp @ 555 (49) | 0 / 107 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/smLib3d/smmatrix.h](../../src/smLib3d/smmatrix.h) | 99 | header-not-translation-unit | — | 0 / 0 / 0 | header-contrato-ou-dados |
| [src/smLib3d/smrend3d.h](../../src/smLib3d/smrend3d.h) | 375 | header-not-translation-unit | — | 45 / 0 / 0 | header-contrato-ou-dados |
