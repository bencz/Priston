# Revisão estrutural arquivo por arquivo

Gerado por `tools/review_source_structure.py`. Cobertura: `src/` e `Shared/`.
Cada linha é triagem lexical/estrutural, não aprovação semântica nem medição de desempenho.
Comentários/literais são excluídos; ramos condicionais desabilitados continuam contados.
Funções/linhas são candidatos heurísticos. As decisões aprofundadas estão na [revisão D9](modernization-stage-d9-review.md).

No JSON: todos os candidatos a funções, linhas, hashes, sinais e justificativas individuais.

| Arquivo | Linhas | Build/artefato | Maior função candidata | DX7/8 / SIMD / aloc. | Triagem |
| --- | ---: | --- | --- | ---: | --- |
| [Shared/src/Utils/utils.h](../../Shared/src/Utils/utils.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/Utils/utils_exception.cpp](../../Shared/src/Utils/utils_exception.cpp) | 1 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [Shared/src/Utils/utils_exception.h](../../Shared/src/Utils/utils_exception.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/Utils/utils_filesystem.cpp](../../Shared/src/Utils/utils_filesystem.cpp) | 30 | not-in-compile-commands | Utils_CreateFile @ 14 (17) | 0 / 0 / 0 | retain-until-evidence |
| [Shared/src/Utils/utils_filesystem.h](../../Shared/src/Utils/utils_filesystem.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/Utils/utils_logging.cpp](../../Shared/src/Utils/utils_logging.cpp) | 61 | active | Utils_Log @ 11 (39) | 0 / 0 / 0 | retain-until-evidence |
| [Shared/src/Utils/utils_logging.h](../../Shared/src/Utils/utils_logging.h) | 21 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/Utils/utils_string.cpp](../../Shared/src/Utils/utils_string.cpp) | 43 | active | GetWord @ 3 (20) | 0 / 0 / 0 | retain-until-evidence |
| [Shared/src/Utils/utils_string.h](../../Shared/src/Utils/utils_string.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/Utils/utils_testing.cpp](../../Shared/src/Utils/utils_testing.cpp) | 787 | active | GetTranscodeNameByOpcode @ 509 (279) | 0 / 0 / 0 | retain-until-evidence |
| [Shared/src/Utils/utils_testing.h](../../Shared/src/Utils/utils_testing.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [Shared/src/common.h](../../Shared/src/common.h) | 10 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_HoTextFile.h](../../src/Language/Argentina/a_HoTextFile.h) | 60 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_JobCode.h](../../src/Language/Argentina/a_JobCode.h) | 46 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_PartyMsg.h](../../src/Language/Argentina/a_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_QuestMsg.h](../../src/Language/Argentina/a_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_ServerMsg.h](../../src/Language/Argentina/a_ServerMsg.h) | 290 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_TalkText.h](../../src/Language/Argentina/a_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_TextMessage.h](../../src/Language/Argentina/a_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_VolText.h](../../src/Language/Argentina/a_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_clanText.h](../../src/Language/Argentina/a_clanText.h) | 197 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_sinCraftItem.h](../../src/Language/Argentina/a_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_sinMsg.h](../../src/Language/Argentina/a_sinMsg.h) | 759 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Argentina/a_sinSkill_Info.h](../../src/Language/Argentina/a_sinSkill_Info.h) | 789 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_HoTextFile.h](../../src/Language/Brazil/b_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_JobCode.h](../../src/Language/Brazil/b_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_PartyMsg.h](../../src/Language/Brazil/b_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_QuestMsg.h](../../src/Language/Brazil/b_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_ServerMsg.h](../../src/Language/Brazil/b_ServerMsg.h) | 282 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_TalkText.h](../../src/Language/Brazil/b_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_TextMessage.h](../../src/Language/Brazil/b_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_VolText.h](../../src/Language/Brazil/b_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_clanText.h](../../src/Language/Brazil/b_clanText.h) | 185 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_font.h](../../src/Language/Brazil/b_font.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_sinCraftItem.h](../../src/Language/Brazil/b_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_sinMsg.h](../../src/Language/Brazil/b_sinMsg.h) | 754 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Brazil/b_sinSkill_Info.h](../../src/Language/Brazil/b_sinSkill_Info.h) | 788 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_HoTextFile.h](../../src/Language/Chinese/C_HoTextFile.h) | 92 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_JobCode.h](../../src/Language/Chinese/C_JobCode.h) | 46 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_PartyMsg.h](../../src/Language/Chinese/C_PartyMsg.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_QuestMsg.h](../../src/Language/Chinese/C_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_ServerMsg.h](../../src/Language/Chinese/C_ServerMsg.h) | 281 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_TalkText.h](../../src/Language/Chinese/C_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_TextMessage.h](../../src/Language/Chinese/C_TextMessage.h) | 57 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_TimeLimit.h](../../src/Language/Chinese/C_TimeLimit.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_VolText.h](../../src/Language/Chinese/C_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_clanText.h](../../src/Language/Chinese/C_clanText.h) | 180 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_sinCraftItem.h](../../src/Language/Chinese/C_sinCraftItem.h) | 921 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_sinMsg.h](../../src/Language/Chinese/C_sinMsg.h) | 782 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Chinese/C_sinSkill_Info.h](../../src/Language/Chinese/C_sinSkill_Info.h) | 812 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/E_Set_EventSpawn.h](../../src/Language/English/E_Set_EventSpawn.h) | 50 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/E_TalkText.h](../../src/Language/English/E_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/E_VolText.h](../../src/Language/English/E_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_HoTextFile.h](../../src/Language/English/e_HoTextFile.h) | 63 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_JobCode.h](../../src/Language/English/e_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_PartyMsg.h](../../src/Language/English/e_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_QuestMsg.h](../../src/Language/English/e_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_ServerMsg.h](../../src/Language/English/e_ServerMsg.h) | 333 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_TextMessage.h](../../src/Language/English/e_TextMessage.h) | 101 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_clanText.h](../../src/Language/English/e_clanText.h) | 197 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_sinCraftItem.h](../../src/Language/English/e_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_sinMsg.h](../../src/Language/English/e_sinMsg.h) | 810 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/English/e_sinSkill_Info.h](../../src/Language/English/e_sinSkill_Info.h) | 789 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_HoTextFile.h](../../src/Language/Japanese/J_HoTextFile.h) | 74 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_JobCode.h](../../src/Language/Japanese/J_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_PartyMsg.h](../../src/Language/Japanese/J_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_ServerMsg.h](../../src/Language/Japanese/J_ServerMsg.h) | 326 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_Set_EventSpawn.h](../../src/Language/Japanese/J_Set_EventSpawn.h) | 50 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_TalkText.h](../../src/Language/Japanese/J_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_TextMessage.h](../../src/Language/Japanese/J_TextMessage.h) | 99 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_VolText.h](../../src/Language/Japanese/J_VolText.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_clanText.h](../../src/Language/Japanese/J_clanText.h) | 192 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_sinCraftItem.h](../../src/Language/Japanese/J_sinCraftItem.h) | 952 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_sinMsg.h](../../src/Language/Japanese/J_sinMsg.h) | 833 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/J_sinSkill_Info.h](../../src/Language/Japanese/J_sinSkill_Info.h) | 804 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/j_QuestMsg.h](../../src/Language/Japanese/j_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Japanese/j_font.h](../../src/Language/Japanese/j_font.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/K_TalkText.h](../../src/Language/Korean/K_TalkText.h) | 33 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/K_VolText.h](../../src/Language/Korean/K_VolText.h) | 54 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_JobCode.h](../../src/Language/Korean/k_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_PartyMsg.h](../../src/Language/Korean/k_PartyMsg.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_QuestMsg.h](../../src/Language/Korean/k_QuestMsg.h) | 84 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_ServerMsg.h](../../src/Language/Korean/k_ServerMsg.h) | 330 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_TextMessage.h](../../src/Language/Korean/k_TextMessage.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/Korean/k_clanText.h](../../src/Language/Korean/k_clanText.h) | 180 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/jts.cpp](../../src/Language/jts.cpp) | 726 | active | IsTHAI @ 419 (56) | 0 / 0 / 0 | retain-until-evidence |
| [src/Language/jts.h](../../src/Language/jts.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/language.h](../../src/Language/language.h) | 218 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_HoTextFile.h](../../src/Language/taiwan/T_HoTextFile.h) | 64 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_JobCode.h](../../src/Language/taiwan/T_JobCode.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_PartyMsg.h](../../src/Language/taiwan/T_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_ServerMsg.h](../../src/Language/taiwan/T_ServerMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_TextMessage.h](../../src/Language/taiwan/T_TextMessage.h) | 26 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_clanText.h](../../src/Language/taiwan/T_clanText.h) | 178 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_sinCraftItem.h](../../src/Language/taiwan/T_sinCraftItem.h) | 1004 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_sinMsg.h](../../src/Language/taiwan/T_sinMsg.h) | 218 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/taiwan/T_sinSkill_Info.h](../../src/Language/taiwan/T_sinSkill_Info.h) | 344 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_HoTextFile.h](../../src/Language/thai/th_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_JobCode.h](../../src/Language/thai/th_JobCode.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_PartyMsg.h](../../src/Language/thai/th_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_QuestMsg.h](../../src/Language/thai/th_QuestMsg.h) | 82 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_ServerMsg.h](../../src/Language/thai/th_ServerMsg.h) | 278 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_TalkText.h](../../src/Language/thai/th_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_TextMessage.h](../../src/Language/thai/th_TextMessage.h) | 96 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_VolText.h](../../src/Language/thai/th_VolText.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_clanText.h](../../src/Language/thai/th_clanText.h) | 184 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_sinCraftItem.h](../../src/Language/thai/th_sinCraftItem.h) | 770 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_sinMsg.h](../../src/Language/thai/th_sinMsg.h) | 742 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_sinSkill_Info.h](../../src/Language/thai/th_sinSkill_Info.h) | 774 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/thai/th_zhoon.h](../../src/Language/thai/th_zhoon.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_HoTextFile.h](../../src/Language/veitnam/v_HoTextFile.h) | 61 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_JobCode.h](../../src/Language/veitnam/v_JobCode.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_PartyMsg.h](../../src/Language/veitnam/v_PartyMsg.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_QuestMsg.h](../../src/Language/veitnam/v_QuestMsg.h) | 83 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_ServerMsg.h](../../src/Language/veitnam/v_ServerMsg.h) | 275 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_TalkText.h](../../src/Language/veitnam/v_TalkText.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_TextMessage.h](../../src/Language/veitnam/v_TextMessage.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_VolText.h](../../src/Language/veitnam/v_VolText.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_clanText.h](../../src/Language/veitnam/v_clanText.h) | 179 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_event.h](../../src/Language/veitnam/v_event.h) | 3 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_sinCraftItem.h](../../src/Language/veitnam/v_sinCraftItem.h) | 769 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_sinMsg.h](../../src/Language/veitnam/v_sinMsg.h) | 752 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Language/veitnam/v_sinSkill_Info.h](../../src/Language/veitnam/v_sinSkill_Info.h) | 779 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Park/HoMessageBox.cpp](../../src/Park/HoMessageBox.cpp) | 4146 | active | HoMessage::DrawCharacterMessage @ 1367 (619) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/Park/HoMessageBox.h](../../src/Park/HoMessageBox.h) | 179 | header-not-translation-unit | SetMessageFrameSelect @ 89 (4) | 0 / 0 / 0 | contract-header |
| [src/Server/AuditText.h](../../src/Server/AuditText.h) | 43 | header-not-translation-unit | RecordHackLogFile @ 31 (13) | 0 / 0 / 0 | contract-header |
| [src/Server/AutoDropItem.h](../../src/Server/AutoDropItem.h) | 102 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/BlessCastle.h](../../src/Server/BlessCastle.h) | 125 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/ClientFuncPos.cpp](../../src/Server/ClientFuncPos.cpp) | 432 | not-in-compile-commands | rsCompClientFuncMem2 @ 380 (52) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/ClientFuncPos.h](../../src/Server/ClientFuncPos.h) | 17 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/DllServer.cpp](../../src/Server/DllServer.cpp) | 2849 | not-in-compile-commands | LogSqlDataThreadProc @ 534 (512) | 0 / 0 / 3 | inspect-cohesion |
| [src/Server/DllServer.h](../../src/Server/DllServer.h) | 175 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/E_serverlog.h](../../src/Server/E_serverlog.h) | 180 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/Gamesql.h](../../src/Server/Gamesql.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/HackTrap.h](../../src/Server/HackTrap.h) | 62 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/OnSever.cpp](../../src/Server/OnSever.cpp) | 35492 | active | RecvMessage @ 20604 (4598) | 0 / 0 / 25 | inspect-cohesion + targeted contract review (JSON) |
| [src/Server/PartyMsg.h](../../src/Server/PartyMsg.h) | 38 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/PartySever.cpp](../../src/Server/PartySever.cpp) | 1070 | active | rsPLAYINFO::GetPartyExp @ 475 (101) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/PristonSQLDll.h](../../src/Server/PristonSQLDll.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/ServerMsg.h](../../src/Server/ServerMsg.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/Set_EventSpawn.h](../../src/Server/Set_EventSpawn.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/SqlStructuresh.h](../../src/Server/SqlStructuresh.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/Svr_Damge.cpp](../../src/Server/Svr_Damge.cpp) | 6225 | active | RecvRangeAttack @ 1643 (808) | 0 / 0 / 0 | inspect-cohesion |
| [src/Server/data/FixedNpcFile.cpp](../../src/Server/data/FixedNpcFile.cpp) | 194 | active | Load @ 130 (38) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/data/FixedNpcFile.h](../../src/Server/data/FixedNpcFile.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/database/AccountRepository.cpp](../../src/Server/database/AccountRepository.cpp) | 133 | active | InitializeSchema @ 39 (33) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/AccountRepository.h](../../src/Server/database/AccountRepository.h) | 38 | header-not-translation-unit | AccountRepository @ 27 (1) | 0 / 0 / 0 | contract-header |
| [src/Server/database/Database.cpp](../../src/Server/database/Database.cpp) | 51 | active | Transaction::~Transaction @ 22 (15) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/Database.h](../../src/Server/database/Database.h) | 65 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/database/DatabaseQueue.cpp](../../src/Server/database/DatabaseQueue.cpp) | 157 | active | DatabaseQueue::Run @ 65 (51) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/DatabaseQueue.h](../../src/Server/database/DatabaseQueue.h) | 73 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/database/GameDatabase.cpp](../../src/Server/database/GameDatabase.cpp) | 172 | active | InitializeServerSchema @ 74 (40) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/GameDatabase.h](../../src/Server/database/GameDatabase.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/database/PostgresDatabase.cpp](../../src/Server/database/PostgresDatabase.cpp) | 116 | not-in-compile-commands | Execute @ 43 (59) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/ServerPersistence.cpp](../../src/Server/database/ServerPersistence.cpp) | 837 | active | ParseItemLog @ 235 (54) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/database/SqliteDatabase.cpp](../../src/Server/database/SqliteDatabase.cpp) | 168 | active | Execute @ 47 (99) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/gameSQL.cpp](../../src/Server/gameSQL.cpp) | 49 | active | ACCOUNTDB::LogOn @ 30 (7) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/onserver.h](../../src/Server/onserver.h) | 502 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/openlive.cpp](../../src/Server/openlive.cpp) | 144 | active | RecvOpenLivePacket @ 41 (103) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/openlive.h](../../src/Server/openlive.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/serverlog.h](../../src/Server/serverlog.h) | 167 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/svrEventGame.h](../../src/Server/svrEventGame.h) | 217 | header-not-translation-unit | rsEventGame_State_Init @ 105 (112) | 0 / 0 / 1 | contract-header |
| [src/Server/svrEventSpawn.cpp](../../src/Server/svrEventSpawn.cpp) | 525 | active | rsEVENT_SPAWN::Order @ 393 (81) | 0 / 0 / 0 | retain-until-evidence |
| [src/Server/svrEventSpawn.h](../../src/Server/svrEventSpawn.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/svrHaQuest.h](../../src/Server/svrHaQuest.h) | 296 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Server/svr_Damage.h](../../src/Server/svr_Damage.h) | 40 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Sound/Dxwav.cpp](../../src/Sound/Dxwav.cpp) | 938 | active | ParseWave @ 74 (78) | 0 / 0 / 0 | retain-until-evidence |
| [src/Sound/Dxwav.h](../../src/Sound/Dxwav.h) | 72 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Sound/SHELL.H](../../src/Sound/SHELL.H) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Sound/STREAM.H](../../src/Sound/STREAM.H) | 162 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/Sound/Wave.cpp](../../src/Sound/Wave.cpp) | 723 | not-in-compile-commands | WaveOpenFile @ 47 (100) | 0 / 0 / 0 | retain-until-evidence |
| [src/Sound/Wave.h](../../src/Sound/Wave.h) | 58 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/WinInt/RingBuff.h](../../src/WinInt/RingBuff.h) | 90 | header-not-translation-unit | TotalPop @ 60 (22) | 0 / 0 / 0 | contract-header |
| [src/WinInt/WavIntHttp.cpp](../../src/WinInt/WavIntHttp.cpp) | 166 | active | Download @ 44 (30) | 0 / 0 / 0 | retain-until-evidence |
| [src/WinInt/WavIntHttp.h](../../src/WinInt/WavIntHttp.h) | 25 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/WinInt/WinIntThread.cpp](../../src/WinInt/WinIntThread.cpp) | 153 | active | CreateWinIntThread @ 49 (45) | 0 / 0 / 0 | retain-until-evidence |
| [src/WinInt/WinIntThread.h](../../src/WinInt/WinIntThread.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/WinInt/ZipLib.cpp](../../src/WinInt/ZipLib.cpp) | 296 | active | Encode @ 92 (41) | 0 / 0 / 0 | retain-until-evidence |
| [src/WinInt/ZipLib.h](../../src/WinInt/ZipLib.h) | 45 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/ApplicationFrameState.h](../../src/app/ApplicationFrameState.h) | 22 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/HoLinkHeader.cpp](../../src/app/HoLinkHeader.cpp) | 566 | active | hoDrawTexImageFloat @ 372 (102) | 0 / 0 / 2 | retain-until-evidence |
| [src/app/HoLinkHeader.h](../../src/app/HoLinkHeader.h) | 193 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/PresentationPacing.cpp](../../src/app/PresentationPacing.cpp) | 24 | active | PacePresentation @ 8 (16) | 0 / 0 / 0 | retain-until-evidence |
| [src/app/PresentationPacing.h](../../src/app/PresentationPacing.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/WinMain.cpp](../../src/app/WinMain.cpp) | 3871 | active | WndProc @ 1009 (852) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/app/WorldPresentation.cpp](../../src/app/WorldPresentation.cpp) | 397 | active | smPlayD3D @ 43 (355) | 0 / 0 / 0 | retain-until-evidence |
| [src/app/WorldPresentation.h](../../src/app/WorldPresentation.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/config/GameConfig.h](../../src/app/config/GameConfig.h) | 51 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/config/NetType.h](../../src/app/config/NetType.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/config/fileread.cpp](../../src/app/config/fileread.cpp) | 6738 | active | SetServerConfig @ 1287 (1151) | 0 / 0 / 1 | inspect-cohesion + targeted contract review (JSON) |
| [src/app/config/fileread.h](../../src/app/config/fileread.h) | 244 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/playmain.cpp](../../src/app/playmain.cpp) | 4925 | active | DrawEachPlayer @ 4309 (511) | 0 / 0 / 5 | inspect-cohesion + targeted contract review (JSON) |
| [src/app/playmain.h](../../src/app/playmain.h) | 296 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/sinLinkHeader.h](../../src/app/sinLinkHeader.h) | 87 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/sinMain.cpp](../../src/app/sinMain.cpp) | 535 | active | sinProc @ 321 (186) | 0 / 0 / 0 | retain-until-evidence |
| [src/app/sinMain.h](../../src/app/sinMain.h) | 88 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/sinSubMain.cpp](../../src/app/sinSubMain.cpp) | 5144 | active | sinWingItemQuestServer @ 4198 (640) | 0 / 0 / 1 | inspect-cohesion |
| [src/app/sinSubMain.h](../../src/app/sinSubMain.h) | 302 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/sinUtil.cpp](../../src/app/sinUtil.cpp) | 139 | active | haStringCenter @ 120 (20) | 0 / 0 / 3 | retain-until-evidence |
| [src/app/sinUtil.h](../../src/app/sinUtil.h) | 43 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/app/timer.cpp](../../src/app/timer.cpp) | 29 | active | GetSkipFrame @ 20 (9) | 0 / 0 / 0 | retain-until-evidence |
| [src/app/timer.h](../../src/app/timer.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/assets/animation/HoAnimData.cpp](../../src/assets/animation/HoAnimData.cpp) | 446 | active | HoAnimSequenceData::Load @ 48 (197) | 0 / 0 / 1 | retain-until-evidence |
| [src/assets/animation/HoAnimData.h](../../src/assets/animation/HoAnimData.h) | 151 | header-not-translation-unit | GetAnimInfo @ 72 (17) | 0 / 0 / 0 | contract-header |
| [src/assets/models/ModelIndex.cpp](../../src/assets/models/ModelIndex.cpp) | 261 | not-in-compile-commands | ConvertLegacy @ 194 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/assets/models/ModelIndex.h](../../src/assets/models/ModelIndex.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/assets/models/ModelMetadata.h](../../src/assets/models/ModelMetadata.h) | 113 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/assets/models/ModelPreload.cpp](../../src/assets/models/ModelPreload.cpp) | 457 | active | LoadOftenFullPattern @ 125 (86) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/assets/models/PatternCache.cpp](../../src/assets/models/PatternCache.cpp) | 293 | active | LoadCharacterModel @ 178 (115) | 0 / 0 / 0 | retain-until-evidence |
| [src/assets/models/PatternCache.h](../../src/assets/models/PatternCache.h) | 52 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/assets/models/checkname.h](../../src/assets/models/checkname.h) | 81 | header-not-translation-unit | c_CheckName @ 36 (46) | 0 / 0 / 1 | contract-header |
| [src/assets/textures/BlockCompression.cpp](../../src/assets/textures/BlockCompression.cpp) | 273 | active | DecompressBlocks @ 238 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/assets/textures/BlockCompression.h](../../src/assets/textures/BlockCompression.h) | 37 | header-not-translation-unit | BlockLevelBytes @ 21 (6) | 0 / 0 / 0 | contract-header |
| [src/assets/textures/CompressedTextureFile.cpp](../../src/assets/textures/CompressedTextureFile.cpp) | 175 | active | WriteCompressedTexture @ 83 (48) | 0 / 0 / 0 | retain-until-evidence |
| [src/assets/textures/CompressedTextureFile.h](../../src/assets/textures/CompressedTextureFile.h) | 45 | header-not-translation-unit | Bytes @ 29 (6) | 0 / 0 / 0 | contract-header |
| [src/assets/textures/ImageDecode.cpp](../../src/assets/textures/ImageDecode.cpp) | 337 | active | DecodeBmp @ 73 (130) | 0 / 0 / 0 | retain-until-evidence |
| [src/assets/textures/ImageDecode.h](../../src/assets/textures/ImageDecode.h) | 42 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/compat/render/GameFilterEffect.cpp](../../src/compat/render/GameFilterEffect.cpp) | 57 | active | SetFilterEffect @ 33 (25) | 0 / 0 / 0 | retain-until-evidence |
| [src/compat/render/GameFilterEffect.h](../../src/compat/render/GameFilterEffect.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/core/AngleTables.cpp](../../src/core/AngleTables.cpp) | 69 | not-in-compile-commands | initSinCos @ 45 (25) | 0 / 0 / 0 | retain-until-evidence |
| [src/core/AngleTables.h](../../src/core/AngleTables.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/core/CpuFeatures.cpp](../../src/core/CpuFeatures.cpp) | 245 | active | DetectCpuFeatures @ 123 (77) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/core/CpuFeatures.h](../../src/core/CpuFeatures.h) | 51 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/core/GameMath.cpp](../../src/core/GameMath.cpp) | 1794 | not-in-compile-commands | PointInTri @ 1157 (131) | 0 / 111 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/core/GameMath.h](../../src/core/GameMath.h) | 134 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/core/GameUnits.h](../../src/core/GameUnits.h) | 76 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/core/diagnostics/Log.cpp](../../src/core/diagnostics/Log.cpp) | 71 | active | Log::output @ 42 (30) | 0 / 0 / 0 | retain-until-evidence |
| [src/core/diagnostics/Log.h](../../src/core/diagnostics/Log.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/core/text/STRCLASS.CPP](../../src/core/text/STRCLASS.CPP) | 921 | active | CStrClass::Format @ 591 (198) | 0 / 0 / 1 | retain-until-evidence |
| [src/core/text/STRCLASS.H](../../src/core/text/STRCLASS.H) | 161 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/ActorAnimation.cpp](../../src/game/actors/ActorAnimation.cpp) | 470 | active | smCHAR::SetMotionFromCode @ 264 (190) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/ActorAppearance.cpp](../../src/game/actors/ActorAppearance.cpp) | 775 | active | CheckUserModel @ 547 (144) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/game/actors/ActorEquipment.cpp](../../src/game/actors/ActorEquipment.cpp) | 252 | active | smCHAR::SetTool @ 94 (158) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/ActorGameplayState.h](../../src/game/actors/ActorGameplayState.h) | 32 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/ActorInternalState.h](../../src/game/actors/ActorInternalState.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/ActorLifecycle.cpp](../../src/game/actors/ActorLifecycle.cpp) | 373 | active | smCHAR::Init @ 62 (276) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/ActorLoading.cpp](../../src/game/actors/ActorLoading.cpp) | 302 | active | smLoaderThreadProc @ 118 (96) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/ActorLoadingState.h](../../src/game/actors/ActorLoadingState.h) | 31 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/ActorModelCatalog.cpp](../../src/game/actors/ActorModelCatalog.cpp) | 1298 | active | — | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/game/actors/ActorMovement.cpp](../../src/game/actors/ActorMovement.cpp) | 345 | active | smCHAR::MoveAngle2 @ 130 (183) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/AnimationItems.cpp](../../src/game/actors/AnimationItems.cpp) | 184 | not-in-compile-commands | AnimationWeaponCode @ 150 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/AnimationItems.h](../../src/game/actors/AnimationItems.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/character.cpp](../../src/game/actors/character.cpp) | 3509 | active | smCHAR::Main @ 420 (2926) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/actors/character.h](../../src/game/actors/character.h) | 1008 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/pets/LowLevelPetSystem.cpp](../../src/game/actors/pets/LowLevelPetSystem.cpp) | 1027 | active | HoLowLevelPet::OnEvent @ 139 (551) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/actors/pets/LowLevelPetSystem.h](../../src/game/actors/pets/LowLevelPetSystem.h) | 176 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/pets/PCBangPetSystem.cpp](../../src/game/actors/pets/PCBangPetSystem.cpp) | 971 | active | HoPCBangPet::OnEvent @ 149 (462) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/actors/pets/PCBangPetSystem.h](../../src/game/actors/pets/PCBangPetSystem.h) | 199 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/playmodel.h](../../src/game/actors/playmodel.h) | 20 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/game/actors/progression/Experience.cpp](../../src/game/actors/progression/Experience.cpp) | 410 | active | GetDeathPenalty @ 58 (68) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/progression/Experience.h](../../src/game/actors/progression/Experience.h) | 54 | header-not-translation-unit | Percent @ 39 (8) | 0 / 0 / 0 | contract-header |
| [src/game/actors/progression/LevelTable.h](../../src/game/actors/progression/LevelTable.h) | 286 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/sinCharStatus.cpp](../../src/game/actors/sinCharStatus.cpp) | 1433 | active | cCHARSTATUS::Main @ 353 (96) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/actors/sinCharStatus.h](../../src/game/actors/sinCharStatus.h) | 117 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/actors/sinMonster.h](../../src/game/actors/sinMonster.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/combat/ActorAttack.cpp](../../src/game/combat/ActorAttack.cpp) | 958 | active | smCHAR::PlayAttack @ 350 (553) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/combat/ActorAttackEvents.cpp](../../src/game/combat/ActorAttackEvents.cpp) | 1108 | active | smCHAR::EventAttack @ 48 (1060) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/combat/ActorAttackMessages.cpp](../../src/game/combat/ActorAttackMessages.cpp) | 673 | active | smCHAR::SendTransAttack @ 82 (546) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/combat/Damage.cpp](../../src/game/combat/Damage.cpp) | 1311 | active | dm_SendTransDamage @ 215 (189) | 0 / 0 / 4 | retain-until-evidence |
| [src/game/combat/damage.h](../../src/game/combat/damage.h) | 59 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/HaPremiumItem.cpp](../../src/game/items/HaPremiumItem.cpp) | 1872 | active | cHaPremiumItem::UsePremiumItem @ 660 (679) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/items/HaPremiumItem.h](../../src/game/items/HaPremiumItem.h) | 165 | header-not-translation-unit | SetThirdEyesTime @ 135 (1) | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemConstants.h](../../src/game/items/ItemConstants.h) | 382 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemController.h](../../src/game/items/ItemController.h) | 91 | header-not-translation-unit | SetTooltipDisplay @ 32 (1) | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemForm.h](../../src/game/items/ItemForm.h) | 214 | header-not-translation-unit | rsGetRefromItemCode2 @ 122 (61) | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemForm2.h](../../src/game/items/ItemForm2.h) | 296 | header-not-translation-unit | rsGetRefromItemCode2 @ 205 (60) | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemTable.cpp](../../src/game/items/ItemTable.cpp) | 48 | not-in-compile-commands | InitializeItemTable @ 21 (27) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/ItemTable.h](../../src/game/items/ItemTable.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/ItemTypes.h](../../src/game/items/ItemTypes.h) | 234 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/WorldItem.cpp](../../src/game/items/WorldItem.cpp) | 241 | active | scITEM::Draw @ 160 (82) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Accessories.cpp](../../src/game/items/catalog/Accessories.cpp) | 302 | not-in-compile-commands | Accessories @ 298 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Accessories.h](../../src/game/items/catalog/Accessories.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Armors.cpp](../../src/game/items/catalog/Armors.cpp) | 103 | not-in-compile-commands | Armors @ 99 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Armors.h](../../src/game/items/catalog/Armors.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Consumables.cpp](../../src/game/items/catalog/Consumables.cpp) | 139 | not-in-compile-commands | Consumables @ 135 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Consumables.h](../../src/game/items/catalog/Consumables.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Crafting.cpp](../../src/game/items/catalog/Crafting.cpp) | 55 | not-in-compile-commands | Crafting @ 51 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Crafting.h](../../src/game/items/catalog/Crafting.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Currency.cpp](../../src/game/items/catalog/Currency.cpp) | 24 | not-in-compile-commands | Currency @ 20 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Currency.h](../../src/game/items/catalog/Currency.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Equipment.cpp](../../src/game/items/catalog/Equipment.cpp) | 143 | not-in-compile-commands | Equipment @ 139 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Equipment.h](../../src/game/items/catalog/Equipment.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/ItemCategory.h](../../src/game/items/catalog/ItemCategory.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Robes.cpp](../../src/game/items/catalog/Robes.cpp) | 89 | not-in-compile-commands | Robes @ 85 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Robes.h](../../src/game/items/catalog/Robes.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/SpecialItems.cpp](../../src/game/items/catalog/SpecialItems.cpp) | 489 | not-in-compile-commands | SpecialItems @ 485 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/SpecialItems.h](../../src/game/items/catalog/SpecialItems.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/catalog/Weapons.cpp](../../src/game/items/catalog/Weapons.cpp) | 364 | not-in-compile-commands | Weapons @ 360 (4) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/catalog/Weapons.h](../../src/game/items/catalog/Weapons.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinCraftItem_Client.h](../../src/game/items/sinCraftItem_Client.h) | 916 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinCraftItem_Server.h](../../src/game/items/sinCraftItem_Server.h) | 996 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinInvenTory.cpp](../../src/game/items/sinInvenTory.cpp) | 10842 | active | cINVENTORY::RButtonDown @ 1360 (1358) | 0 / 0 / 1 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/items/sinInvenTory.h](../../src/game/items/sinInvenTory.h) | 597 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinItem.cpp](../../src/game/items/sinItem.cpp) | 356 | active | cITEM::Init @ 67 (80) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/game/items/sinItem.h](../../src/game/items/sinItem.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinMakeItem.h](../../src/game/items/sinMakeItem.h) | 10 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/items/sinShop.cpp](../../src/game/items/sinShop.cpp) | 2837 | active | cSHOP::Draw @ 414 (386) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/items/sinShop.h](../../src/game/items/sinShop.h) | 313 | header-not-translation-unit | HasPendingPotionSale @ 198 (1) | 0 / 0 / 0 | contract-header |
| [src/game/items/tooltip/ItemTooltip.cpp](../../src/game/items/tooltip/ItemTooltip.cpp) | 1740 | not-in-compile-commands | cITEM::ShowItemInfo @ 4 (1707) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/items/tooltip/ItemTooltipRender.cpp](../../src/game/items/tooltip/ItemTooltipRender.cpp) | 512 | not-in-compile-commands | cITEM::DrawItemText @ 179 (332) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/items/tooltip/ItemTooltipSpecial.cpp](../../src/game/items/tooltip/ItemTooltipSpecial.cpp) | 476 | not-in-compile-commands | cITEM::ShowItemInfo2 @ 4 (471) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/quests/HaQuest.cpp](../../src/game/quests/HaQuest.cpp) | 903 | active | cHaQuest::showFuryQuest @ 758 (109) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/quests/HaQuest.h](../../src/game/quests/HaQuest.h) | 119 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/quests/HaQuestBoard.h](../../src/game/quests/HaQuestBoard.h) | 420 | header-not-translation-unit | SetQuestBoard @ 8 (411) | 0 / 0 / 0 | contract-header |
| [src/game/quests/sinHaQuest.cpp](../../src/game/quests/sinHaQuest.cpp) | 9 | active | sinHaQuest::sinHaQuest @ 3 (3) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/quests/sinHaQuest.h](../../src/game/quests/sinHaQuest.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/quests/sinQuest.cpp](../../src/game/quests/sinQuest.cpp) | 2162 | active | CheckChangeJob3QuestItem @ 723 (531) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/quests/sinQuest.h](../../src/game/quests/sinQuest.h) | 294 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/AnimationSkillCatalog.cpp](../../src/game/skills/AnimationSkillCatalog.cpp) | 262 | active | IsImportedCatalog @ 206 (24) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/AnimationSkillCatalog.h](../../src/game/skills/AnimationSkillCatalog.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/CompanionSkills.cpp](../../src/game/skills/CompanionSkills.cpp) | 164 | active | FindNearMonster @ 25 (47) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/CompanionSkills.h](../../src/game/skills/CompanionSkills.h) | 75 | header-not-translation-unit | AdvanceReturn @ 41 (15) | 0 / 0 / 0 | contract-header |
| [src/game/skills/SkillSub.cpp](../../src/game/skills/SkillSub.cpp) | 3940 | active | PlaySkillAttack @ 1370 (2206) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/skills/SkillSub.h](../../src/game/skills/SkillSub.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/monsters/MonsterSkillExecution.cpp](../../src/game/skills/monsters/MonsterSkillExecution.cpp) | 1100 | active | smCHAR::EventSkill_Monster @ 227 (873) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/skills/morion/MorionSkills.h](../../src/game/skills/morion/MorionSkills.h) | 453 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/morion/atalanta/AtalantaSkills.cpp](../../src/game/skills/morion/atalanta/AtalantaSkills.cpp) | 119 | active | F_T_Of_Valhalla @ 66 (14) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/morion/atalanta/AtalantaSkills.h](../../src/game/skills/morion/atalanta/AtalantaSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/morion/knight/KnightSkills.cpp](../../src/game/skills/morion/knight/KnightSkills.cpp) | 122 | active | F_Holy_Valor @ 33 (9) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/morion/knight/KnightSkills.h](../../src/game/skills/morion/knight/KnightSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/morion/magician/MagicianSkills.cpp](../../src/game/skills/morion/magician/MagicianSkills.cpp) | 151 | active | F_Agony @ 4 (19) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/morion/magician/MagicianSkills.h](../../src/game/skills/morion/magician/MagicianSkills.h) | 19 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/morion/priestess/PriestessSkills.cpp](../../src/game/skills/morion/priestess/PriestessSkills.cpp) | 110 | active | F_Virtual_Life @ 75 (9) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/morion/priestess/PriestessSkills.h](../../src/game/skills/morion/priestess/PriestessSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/shared/ActorSkillActivation.cpp](../../src/game/skills/shared/ActorSkillActivation.cpp) | 724 | active | smCHAR::BeginSkill @ 80 (594) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/skills/shared/ActorSkillEvents.cpp](../../src/game/skills/shared/ActorSkillEvents.cpp) | 1874 | active | smCHAR::EventSkill @ 48 (1826) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/skills/shared/ContinuousSkills.cpp](../../src/game/skills/shared/ContinuousSkills.cpp) | 409 | active | sinCheckSkillUseOk @ 63 (176) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/shared/SkillUseState.cpp](../../src/game/skills/shared/SkillUseState.cpp) | 315 | active | CheckContinueSkill @ 121 (151) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/shared/SkillUseState.h](../../src/game/skills/shared/SkillUseState.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/sinSkill.cpp](../../src/game/skills/sinSkill.cpp) | 7109 | active | cSKILL::ShowSkillInfo @ 1988 (3226) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/skills/sinSkill.h](../../src/game/skills/sinSkill.h) | 672 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/sinSkill_Info.cpp](../../src/game/skills/sinSkill_Info.cpp) | 712 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/sinSkill_Info.h](../../src/game/skills/sinSkill_Info.h) | 850 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/sinTable.h](../../src/game/skills/sinTable.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/tempskron/TempskronSkills.h](../../src/game/skills/tempskron/TempskronSkills.h) | 481 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/tempskron/archer/ArcherSkills.cpp](../../src/game/skills/tempskron/archer/ArcherSkills.cpp) | 397 | active | F_Scout_Hawk @ 6 (57) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/tempskron/archer/ArcherSkills.h](../../src/game/skills/tempskron/archer/ArcherSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/tempskron/fighter/FighterSkills.cpp](../../src/game/skills/tempskron/fighter/FighterSkills.cpp) | 413 | active | F_Raving @ 22 (60) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/tempskron/fighter/FighterSkills.h](../../src/game/skills/tempskron/fighter/FighterSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.cpp](../../src/game/skills/tempskron/mechanician/MechanicianSkills.cpp) | 496 | active | F_Physical_Absorption @ 123 (64) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.h](../../src/game/skills/tempskron/mechanician/MechanicianSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/skills/tempskron/pikeman/PikemanSkills.cpp](../../src/game/skills/tempskron/pikeman/PikemanSkills.cpp) | 396 | active | F_Jumping_Crash @ 119 (55) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/skills/tempskron/pikeman/PikemanSkills.h](../../src/game/skills/tempskron/pikeman/PikemanSkills.h) | 18 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/chat/CurseFilter.cpp](../../src/game/social/chat/CurseFilter.cpp) | 448 | active | ConvertStringTHAI @ 336 (68) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/chat/CurseFilter.h](../../src/game/social/chat/CurseFilter.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/ActorClan.cpp](../../src/game/social/clan/ActorClan.cpp) | 76 | active | UpdateCastleMasterClan @ 48 (17) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/BMPsmooth.cpp](../../src/game/social/clan/BMPsmooth.cpp) | 194 | active | bmpSAVE @ 93 (102) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/BMPsmooth.h](../../src/game/social/clan/BMPsmooth.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/GuideHelp.cpp](../../src/game/social/clan/GuideHelp.cpp) | 2081 | active | CGuideHelp::Main @ 153 (427) | 0 / 0 / 2 | inspect-cohesion |
| [src/game/social/clan/GuideHelp.h](../../src/game/social/clan/GuideHelp.h) | 138 | header-not-translation-unit | GetHelpN @ 72 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/Help.cpp](../../src/game/social/clan/Help.cpp) | 1394 | active | CHelp::dsDrawTexImageFloat @ 975 (193) | 0 / 0 / 2 | retain-until-evidence |
| [src/game/social/clan/Help.h](../../src/game/social/clan/Help.h) | 102 | header-not-translation-unit | GetHelpN @ 43 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_CJoin.cpp](../../src/game/social/clan/cE_CJoin.cpp) | 1058 | active | CLANEntity_JOIN::Main @ 50 (498) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/social/clan/cE_CJoin.h](../../src/game/social/clan/cE_CJoin.h) | 52 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_CViewClanInfo.cpp](../../src/game/social/clan/cE_CViewClanInfo.cpp) | 1253 | active | CViewClanInfo::SearchClan @ 423 (192) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/cE_CViewClanInfo.h](../../src/game/social/clan/cE_CViewClanInfo.h) | 125 | header-not-translation-unit | GetFlag @ 63 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_Cmake.cpp](../../src/game/social/clan/cE_Cmake.cpp) | 2800 | active | CLANEntity_make::Main @ 61 (1044) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/social/clan/cE_Cmake.h](../../src/game/social/clan/cE_Cmake.h) | 43 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_Notice.cpp](../../src/game/social/clan/cE_Notice.cpp) | 791 | active | CLANEntity_Notice::Main @ 54 (207) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/cE_Notice.h](../../src/game/social/clan/cE_Notice.h) | 63 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_Updatecldata.cpp](../../src/game/social/clan/cE_Updatecldata.cpp) | 83 | active | g_UpdateCldata_Close @ 50 (26) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/cE_Updatecldata.h](../../src/game/social/clan/cE_Updatecldata.h) | 21 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_chatlist.cpp](../../src/game/social/clan/cE_chatlist.cpp) | 2961 | active | CLANEntity_chatting::Main @ 537 (709) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/social/clan/cE_chatlist.h](../../src/game/social/clan/cE_chatlist.h) | 233 | header-not-translation-unit | SetBoxDraw @ 126 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_chip.cpp](../../src/game/social/clan/cE_chip.cpp) | 9906 | active | CLANEntity_chip::Draw @ 6180 (3725) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/social/clan/cE_chip.h](../../src/game/social/clan/cE_chip.h) | 74 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_deletecha.cpp](../../src/game/social/clan/cE_deletecha.cpp) | 992 | active | CLANEntity_deletecha::Main @ 58 (469) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/social/clan/cE_deletecha.h](../../src/game/social/clan/cE_deletecha.h) | 65 | header-not-translation-unit | GetHowDeleteChaFlag @ 39 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_isclanmember.cpp](../../src/game/social/clan/cE_isclanmember.cpp) | 376 | active | CLANEntity_IsClanMember::Main @ 59 (295) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/cE_isclanmember.h](../../src/game/social/clan/cE_isclanmember.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_nouser.cpp](../../src/game/social/clan/cE_nouser.cpp) | 517 | active | CLANEntity_nouser::menuInit @ 69 (444) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/social/clan/cE_nouser.h](../../src/game/social/clan/cE_nouser.h) | 40 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_report.cpp](../../src/game/social/clan/cE_report.cpp) | 231 | active | CLANEntity_report::Draw @ 158 (72) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/cE_report.h](../../src/game/social/clan/cE_report.h) | 52 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/cE_user.cpp](../../src/game/social/clan/cE_user.cpp) | 4199 | active | CLANEntity_user::Main @ 58 (1627) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/social/clan/cE_user.h](../../src/game/social/clan/cE_user.h) | 55 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/clan_Enti.cpp](../../src/game/social/clan/clan_Enti.cpp) | 3828 | active | CLANEntity::Main @ 143 (1148) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/social/clan/clan_Enti.h](../../src/game/social/clan/clan_Enti.h) | 236 | header-not-translation-unit | setParent @ 27 (1) | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/services/auth.cpp](../../src/game/social/clan/services/auth.cpp) | 4530 | active | WebDB_Thread::AUTH_proc_Updatcldata_Result @ 2872 (98) | 0 / 0 / 1 | inspect-cohesion |
| [src/game/social/clan/services/auth.h](../../src/game/social/clan/services/auth.h) | 370 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/services/isaocheck.cpp](../../src/game/social/clan/services/isaocheck.cpp) | 3924 | active | ISAOCHECK::makeClan @ 1507 (122) | 0 / 0 / 4 | inspect-cohesion |
| [src/game/social/clan/services/isaocheck.h](../../src/game/social/clan/services/isaocheck.h) | 199 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/tjScroll.cpp](../../src/game/social/clan/tjScroll.cpp) | 155 | active | TJBscrollWheel @ 23 (20) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/social/clan/tjScroll.h](../../src/game/social/clan/tjScroll.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/clan/tjclan.cpp](../../src/game/social/clan/tjclan.cpp) | 4050 | active | CLAN_MENU::Draw @ 1766 (516) | 0 / 0 / 1 | inspect-cohesion |
| [src/game/social/clan/tjclan.h](../../src/game/social/clan/tjclan.h) | 1406 | header-not-translation-unit | MakeDIBSection @ 1320 (39) | 0 / 0 / 1 | contract-header |
| [src/game/social/clan/tjclanDEF.h](../../src/game/social/clan/tjclanDEF.h) | 28 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/social/trade/sinTrade.cpp](../../src/game/social/trade/sinTrade.cpp) | 8890 | active | cTRADE::LButtonDown @ 1235 (887) | 0 / 0 / 3 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/social/trade/sinTrade.h](../../src/game/social/trade/sinTrade.h) | 622 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/world/GameTime.h](../../src/game/world/GameTime.h) | 53 | header-not-translation-unit | TimeOfDayMinutes @ 22 (6) | 0 / 0 / 0 | contract-header |
| [src/game/world/Stage.cpp](../../src/game/world/Stage.cpp) | 1016 | not-in-compile-commands | Stage::CheckNextMove @ 442 (146) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/Stage.h](../../src/game/world/Stage.h) | 104 | header-not-translation-unit | Ready @ 30 (1) | 0 / 0 / 0 | contract-header |
| [src/game/world/StageObjects.cpp](../../src/game/world/StageObjects.cpp) | 114 | not-in-compile-commands | StageObject::StageObject @ 17 (28) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/StageObjects.h](../../src/game/world/StageObjects.h) | 60 | header-not-translation-unit | Model @ 24 (1) | 0 / 0 / 0 | contract-header |
| [src/game/world/action/ActionGame.cpp](../../src/game/world/action/ActionGame.cpp) | 433 | active | ActionGameMain @ 59 (233) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/action/ActionGame.h](../../src/game/world/action/ActionGame.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/world/events/sinEvent.cpp](../../src/game/world/events/sinEvent.cpp) | 71 | active | sinSendEventItem @ 30 (41) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/events/sinEvent.h](../../src/game/world/events/sinEvent.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/world/events/sinSOD2.cpp](../../src/game/world/events/sinSOD2.cpp) | 2558 | active | cHASIEGE::DrawText @ 2203 (309) | 0 / 0 / 0 | inspect-cohesion |
| [src/game/world/events/sinSOD2.h](../../src/game/world/events/sinSOD2.h) | 301 | header-not-translation-unit | cSINSIEGE @ 60 (1) | 0 / 0 / 0 | contract-header |
| [src/game/world/field.cpp](../../src/game/world/field.cpp) | 1065 | active | InitField @ 527 (129) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/field.h](../../src/game/world/field.h) | 235 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/world/fields/Boss.cpp](../../src/game/world/fields/Boss.cpp) | 24 | active | ConfigureBoss @ 5 (19) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Boss.h](../../src/game/world/fields/Boss.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Castle.cpp](../../src/game/world/fields/Castle.cpp) | 39 | active | ConfigureCastle @ 5 (34) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Castle.h](../../src/game/world/fields/Castle.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dcave.cpp](../../src/game/world/fields/Dcave.cpp) | 41 | active | ConfigureDcave @ 5 (36) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dcave.h](../../src/game/world/fields/Dcave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert1.cpp](../../src/game/world/fields/Desert1.cpp) | 24 | active | ConfigureDesert1 @ 5 (19) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert1.h](../../src/game/world/fields/Desert1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert2.cpp](../../src/game/world/fields/Desert2.cpp) | 21 | active | ConfigureDesert2 @ 5 (16) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert2.h](../../src/game/world/fields/Desert2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert3.cpp](../../src/game/world/fields/Desert3.cpp) | 32 | active | ConfigureDesert3 @ 5 (27) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert3.h](../../src/game/world/fields/Desert3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert4.cpp](../../src/game/world/fields/Desert4.cpp) | 29 | active | ConfigureDesert4 @ 5 (24) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Desert4.h](../../src/game/world/fields/Desert4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon1.cpp](../../src/game/world/fields/Dungeon1.cpp) | 28 | active | ConfigureDungeon1 @ 5 (23) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon1.h](../../src/game/world/fields/Dungeon1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon2.cpp](../../src/game/world/fields/Dungeon2.cpp) | 35 | active | ConfigureDungeon2 @ 5 (30) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon2.h](../../src/game/world/fields/Dungeon2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon3.cpp](../../src/game/world/fields/Dungeon3.cpp) | 25 | active | ConfigureDungeon3 @ 5 (20) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon3.h](../../src/game/world/fields/Dungeon3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon4.cpp](../../src/game/world/fields/Dungeon4.cpp) | 94 | active | ConfigureDungeon4 @ 5 (89) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon4.h](../../src/game/world/fields/Dungeon4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon5.cpp](../../src/game/world/fields/Dungeon5.cpp) | 80 | active | ConfigureDungeon5 @ 5 (75) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon5.h](../../src/game/world/fields/Dungeon5.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon6.cpp](../../src/game/world/fields/Dungeon6.cpp) | 61 | active | ConfigureDungeon6 @ 5 (56) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon6.h](../../src/game/world/fields/Dungeon6.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon7.cpp](../../src/game/world/fields/Dungeon7.cpp) | 31 | active | ConfigureDungeon7 @ 5 (26) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon7.h](../../src/game/world/fields/Dungeon7.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon8.cpp](../../src/game/world/fields/Dungeon8.cpp) | 33 | active | ConfigureDungeon8 @ 5 (28) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon8.h](../../src/game/world/fields/Dungeon8.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon9.cpp](../../src/game/world/fields/Dungeon9.cpp) | 27 | active | ConfigureDungeon9 @ 5 (22) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Dungeon9.h](../../src/game/world/fields/Dungeon9.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/FieldDefinitionContext.h](../../src/game/world/fields/FieldDefinitionContext.h) | 33 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest1.cpp](../../src/game/world/fields/Forest1.cpp) | 26 | active | ConfigureForest1 @ 5 (21) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest1.h](../../src/game/world/fields/Forest1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest2.cpp](../../src/game/world/fields/Forest2.cpp) | 38 | active | ConfigureForest2 @ 5 (33) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest2.h](../../src/game/world/fields/Forest2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest3.cpp](../../src/game/world/fields/Forest3.cpp) | 50 | active | ConfigureForest3 @ 5 (45) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Forest3.h](../../src/game/world/fields/Forest3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForestVillage.cpp](../../src/game/world/fields/ForestVillage.cpp) | 31 | active | ConfigureForestVillage @ 5 (26) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForestVillage.h](../../src/game/world/fields/ForestVillage.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall1.cpp](../../src/game/world/fields/ForeverFall1.cpp) | 75 | active | ConfigureForeverFall1 @ 5 (70) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall1.h](../../src/game/world/fields/ForeverFall1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall2.cpp](../../src/game/world/fields/ForeverFall2.cpp) | 47 | active | ConfigureForeverFall2 @ 5 (42) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall2.h](../../src/game/world/fields/ForeverFall2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall3.cpp](../../src/game/world/fields/ForeverFall3.cpp) | 46 | active | ConfigureForeverFall3 @ 5 (41) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall3.h](../../src/game/world/fields/ForeverFall3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall4.cpp](../../src/game/world/fields/ForeverFall4.cpp) | 47 | active | ConfigureForeverFall4 @ 5 (42) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/ForeverFall4.h](../../src/game/world/fields/ForeverFall4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Greedy.cpp](../../src/game/world/fields/Greedy.cpp) | 56 | active | ConfigureGreedy @ 5 (51) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Greedy.h](../../src/game/world/fields/Greedy.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ice1.cpp](../../src/game/world/fields/Ice1.cpp) | 37 | active | ConfigureIce1 @ 5 (32) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ice1.h](../../src/game/world/fields/Ice1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ice2.cpp](../../src/game/world/fields/Ice2.cpp) | 29 | active | ConfigureIce2 @ 5 (24) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ice2.h](../../src/game/world/fields/Ice2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/IceUra.cpp](../../src/game/world/fields/IceUra.cpp) | 30 | active | ConfigureIceUra @ 5 (25) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/IceUra.h](../../src/game/world/fields/IceUra.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Iron1.cpp](../../src/game/world/fields/Iron1.cpp) | 46 | active | ConfigureIron1 @ 5 (41) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Iron1.h](../../src/game/world/fields/Iron1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Iron2.cpp](../../src/game/world/fields/Iron2.cpp) | 44 | active | ConfigureIron2 @ 5 (39) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Iron2.h](../../src/game/world/fields/Iron2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/LostIsland.cpp](../../src/game/world/fields/LostIsland.cpp) | 34 | active | ConfigureLostIsland @ 5 (29) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/LostIsland.h](../../src/game/world/fields/LostIsland.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/LostTemple.cpp](../../src/game/world/fields/LostTemple.cpp) | 23 | active | ConfigureLostTemple @ 5 (18) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/LostTemple.h](../../src/game/world/fields/LostTemple.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Mine1.cpp](../../src/game/world/fields/Mine1.cpp) | 24 | active | ConfigureMine1 @ 5 (19) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Mine1.h](../../src/game/world/fields/Mine1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/MorionCave.cpp](../../src/game/world/fields/MorionCave.cpp) | 51 | active | ConfigureMorionCave @ 5 (46) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/MorionCave.h](../../src/game/world/fields/MorionCave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Office.cpp](../../src/game/world/fields/Office.cpp) | 20 | active | ConfigureOffice @ 5 (15) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Office.h](../../src/game/world/fields/Office.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Pilai.cpp](../../src/game/world/fields/Pilai.cpp) | 115 | active | ConfigurePilai @ 5 (110) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Pilai.h](../../src/game/world/fields/Pilai.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/QuestIV.cpp](../../src/game/world/fields/QuestIV.cpp) | 21 | active | ConfigureQuestIV @ 5 (16) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/QuestIV.h](../../src/game/world/fields/QuestIV.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ricarten.cpp](../../src/game/world/fields/Ricarten.cpp) | 59 | active | ConfigureRicarten @ 5 (54) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ricarten.h](../../src/game/world/fields/Ricarten.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin1.cpp](../../src/game/world/fields/Ruin1.cpp) | 29 | active | ConfigureRuin1 @ 5 (24) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin1.h](../../src/game/world/fields/Ruin1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin2.cpp](../../src/game/world/fields/Ruin2.cpp) | 31 | active | ConfigureRuin2 @ 5 (26) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin2.h](../../src/game/world/fields/Ruin2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin3.cpp](../../src/game/world/fields/Ruin3.cpp) | 23 | active | ConfigureRuin3 @ 5 (18) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin3.h](../../src/game/world/fields/Ruin3.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin4.cpp](../../src/game/world/fields/Ruin4.cpp) | 22 | active | ConfigureRuin4 @ 5 (17) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Ruin4.h](../../src/game/world/fields/Ruin4.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Sod1.cpp](../../src/game/world/fields/Sod1.cpp) | 37 | active | ConfigureSod1 @ 5 (32) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Sod1.h](../../src/game/world/fields/Sod1.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Sod2.cpp](../../src/game/world/fields/Sod2.cpp) | 19 | active | ConfigureSod2 @ 5 (14) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/Sod2.h](../../src/game/world/fields/Sod2.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/TempskronCave.cpp](../../src/game/world/fields/TempskronCave.cpp) | 48 | active | ConfigureTempskronCave @ 5 (43) | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/fields/TempskronCave.h](../../src/game/world/fields/TempskronCave.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | retain-field-definition |
| [src/game/world/playsub.cpp](../../src/game/world/playsub.cpp) | 3755 | active | GetItemAbsorb @ 1576 (390) | 0 / 0 / 1 | inspect-cohesion + targeted contract review (JSON) |
| [src/game/world/playsub.h](../../src/game/world/playsub.h) | 318 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/game/world/sinWarpGate.cpp](../../src/game/world/sinWarpGate.cpp) | 421 | active | cSINWARPGATE::LButtonDown @ 212 (87) | 0 / 0 / 0 | retain-until-evidence |
| [src/game/world/sinWarpGate.h](../../src/game/world/sinWarpGate.h) | 85 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/network/dispatch/ActorPlayReceive.cpp](../../src/network/dispatch/ActorPlayReceive.cpp) | 793 | active | smCHAR::RecvPlayData2 @ 48 (445) | 0 / 0 / 0 | inspect-cohesion |
| [src/network/dispatch/netplay.cpp](../../src/network/dispatch/netplay.cpp) | 12285 | active | SendChatMessageToServer @ 4531 (600) | 0 / 0 / 4 | inspect-cohesion + targeted contract review (JSON) |
| [src/network/dispatch/netplay.h](../../src/network/dispatch/netplay.h) | 475 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/network/protocol/ActorInfoMessages.cpp](../../src/network/protocol/ActorInfoMessages.cpp) | 372 | active | smCHAR::FormSetPlayerInfo @ 48 (240) | 0 / 0 / 0 | retain-until-evidence |
| [src/network/protocol/ActorPlayBuffers.cpp](../../src/network/protocol/ActorPlayBuffers.cpp) | 324 | active | smCHAR::MakePlayBuffFromRecvData @ 197 (127) | 0 / 0 / 0 | retain-until-evidence |
| [src/network/protocol/ActorPlaySend.cpp](../../src/network/protocol/ActorPlaySend.cpp) | 797 | active | smCHAR::MakeTransPlayData @ 208 (460) | 0 / 0 / 0 | inspect-cohesion |
| [src/network/protocol/smPacket.h](../../src/network/protocol/smPacket.h) | 2608 | header-not-translation-unit | rsSERVER_CONFIG @ 2483 (4) | 0 / 0 / 0 | contract-header |
| [src/network/transport/AreaServer.cpp](../../src/network/transport/AreaServer.cpp) | 344 | active | AreaServer_ControlThread @ 79 (234) | 0 / 0 / 0 | retain-until-evidence |
| [src/network/transport/AreaServer.h](../../src/network/transport/AreaServer.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/network/transport/smwsock.cpp](../../src/network/transport/smwsock.cpp) | 3060 | active | smTransRecvThreadProc @ 299 (297) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/network/transport/smwsock.h](../../src/network/transport/smwsock.h) | 344 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/persistence/characters/PotionRecordDecode.cpp](../../src/persistence/characters/PotionRecordDecode.cpp) | 132 | active | DecodeCompress_ItemPotion @ 59 (74) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/persistence/characters/record.cpp](../../src/persistence/characters/record.cpp) | 5934 | active | rsRECORD_DBASE::ResotrRecordData @ 1325 (902) | 0 / 0 / 3 | inspect-cohesion + targeted contract review (JSON) |
| [src/persistence/characters/record.h](../../src/persistence/characters/record.h) | 347 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/AtomicFile.h](../../src/platform/AtomicFile.h) | 19 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/CrashHandler.h](../../src/platform/CrashHandler.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Crypto.h](../../src/platform/Crypto.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Directory.h](../../src/platform/Directory.h) | 11 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/FileSystem.h](../../src/platform/FileSystem.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Http.h](../../src/platform/Http.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Input.h](../../src/platform/Input.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Network.h](../../src/platform/Network.h) | 37 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Platform.h](../../src/platform/Platform.h) | 12 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/ServerConsole.h](../../src/platform/ServerConsole.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/System.h](../../src/platform/System.h) | 28 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/Types.h](../../src/platform/Types.h) | 50 | header-not-translation-unit | RuntimePointerKey32 @ 45 (5) | 0 / 0 / 0 | contract-header |
| [src/platform/Window.h](../../src/platform/Window.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/common/AssetPath.cpp](../../src/platform/common/AssetPath.cpp) | 131 | active | smFindFile @ 89 (43) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/common/Directory.cpp](../../src/platform/common/Directory.cpp) | 34 | active | ListDirectoryNames @ 9 (25) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/common/Http.cpp](../../src/platform/common/Http.cpp) | 103 | active | HttpGet @ 65 (38) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/common/ServerConsole.cpp](../../src/platform/common/ServerConsole.cpp) | 133 | active | ReportServerWorldLoaded @ 71 (30) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/input/Ime.cpp](../../src/platform/input/Ime.cpp) | 385 | active | ImeClass::OnButtonChangemode @ 300 (86) | 0 / 0 / 1 | retain-until-evidence |
| [src/platform/input/Ime.h](../../src/platform/input/Ime.h) | 72 | header-not-translation-unit | SetHWND @ 40 (1) | 0 / 0 / 0 | contract-header |
| [src/platform/linux/Crypto.cpp](../../src/platform/linux/Crypto.cpp) | 22 | active | DerivePasswordKey @ 14 (8) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/macos/Crypto.cpp](../../src/platform/macos/Crypto.cpp) | 20 | not-in-compile-commands | DerivePasswordKey @ 13 (7) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/posix/AtomicFile.cpp](../../src/platform/posix/AtomicFile.cpp) | 143 | active | WriteFileAtomically @ 77 (51) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/posix/CrashHandler.cpp](../../src/platform/posix/CrashHandler.cpp) | 92 | active | InstallCrashHandler @ 71 (21) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/posix/FileSystem.cpp](../../src/platform/posix/FileSystem.cpp) | 72 | active | ResolveCaseInsensitivePath @ 23 (48) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/posix/Network.cpp](../../src/platform/posix/Network.cpp) | 104 | active | WaitForSocket @ 59 (45) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/platform/posix/ServerMain.cpp](../../src/platform/posix/ServerMain.cpp) | 65 | active | main @ 27 (39) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/posix/System.cpp](../../src/platform/posix/System.cpp) | 68 | active | LocalTimeNow @ 14 (18) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/sdl/Capture.cpp](../../src/platform/sdl/Capture.cpp) | 85 | active | Capture @ 30 (56) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/sdl/ClientMain.cpp](../../src/platform/sdl/ClientMain.cpp) | 75 | active | QuoteArgument @ 15 (30) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/sdl/Dialogs.cpp](../../src/platform/sdl/Dialogs.cpp) | 24 | active | MessageBox @ 7 (18) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/sdl/Input.cpp](../../src/platform/sdl/Input.cpp) | 79 | active | CopyTextComposition @ 62 (10) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/sdl/SubsystemLease.h](../../src/platform/sdl/SubsystemLease.h) | 39 | header-not-translation-unit | Reset @ 26 (8) | 0 / 0 / 0 | contract-header |
| [src/platform/sdl/Window.cpp](../../src/platform/sdl/Window.cpp) | 1520 | active | EditControlProcedure @ 479 (149) | 0 / 0 / 1 | retain-until-evidence |
| [src/platform/security/npkcrypt.h](../../src/platform/security/npkcrypt.h) | 100 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/settings/smReg.cpp](../../src/platform/settings/smReg.cpp) | 239 | active | LoadRegistryFile @ 88 (47) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/settings/smreg.h](../../src/platform/settings/smreg.h) | 5 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/FileApi.cpp](../../src/platform/win32_compat/FileApi.cpp) | 316 | active | FindFirstFile @ 230 (50) | 0 / 0 / 2 | retain-until-evidence |
| [src/platform/win32_compat/Handle.h](../../src/platform/win32_compat/Handle.h) | 28 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/Imm.cpp](../../src/platform/win32_compat/Imm.cpp) | 147 | active | ImmSetCompositionWindow @ 110 (11) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/win32_compat/Profile.cpp](../../src/platform/win32_compat/Profile.cpp) | 254 | active | WritePrivateProfileString @ 190 (65) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/win32_compat/ThreadApi.cpp](../../src/platform/win32_compat/ThreadApi.cpp) | 366 | active | CreateThread @ 192 (42) | 0 / 0 / 1 | retain-until-evidence |
| [src/platform/win32_compat/Win32Core.h](../../src/platform/win32_compat/Win32Core.h) | 187 | header-not-translation-unit | strcpy_s @ 131 (10) | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/Winsock.cpp](../../src/platform/win32_compat/Winsock.cpp) | 319 | active | Run @ 111 (54) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/platform/win32_compat/Winsock.h](../../src/platform/win32_compat/Winsock.h) | 94 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/ZMOUSE.H](../../src/platform/win32_compat/ZMOUSE.H) | 8 | header-not-translation-unit | GET_WHEEL_DELTA_WPARAM @ 5 (4) | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/imm.h](../../src/platform/win32_compat/imm.h) | 105 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/io.h](../../src/platform/win32_compat/io.h) | 17 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/process.h](../../src/platform/win32_compat/process.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/tchar.h](../../src/platform/win32_compat/tchar.h) | 44 | header-not-translation-unit | _tcsrev @ 40 (5) | 0 / 0 / 0 | contract-header |
| [src/platform/win32_compat/windows.h](../../src/platform/win32_compat/windows.h) | 906 | header-not-translation-unit | WideCharToMultiByte @ 507 (58) | 0 / 0 / 2 | contract-header |
| [src/platform/windows/AtomicFile.cpp](../../src/platform/windows/AtomicFile.cpp) | 125 | not-in-compile-commands | WriteFileAtomically @ 50 (59) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/Capture.cpp](../../src/platform/windows/Capture.cpp) | 77 | not-in-compile-commands | Capture @ 23 (55) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/CrashHandler.cpp](../../src/platform/windows/CrashHandler.cpp) | 58 | not-in-compile-commands | InstallCrashHandler @ 32 (26) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/Crypto.cpp](../../src/platform/windows/Crypto.cpp) | 29 | not-in-compile-commands | DerivePasswordKey @ 15 (14) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/Display.cpp](../../src/platform/windows/Display.cpp) | 17 | not-in-compile-commands | DisplayRefreshRate @ 5 (12) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/FileSystem.cpp](../../src/platform/windows/FileSystem.cpp) | 28 | not-in-compile-commands | EnsureDirectory @ 14 (9) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/LegacyHeaders.h](../../src/platform/windows/LegacyHeaders.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/platform/windows/Network.cpp](../../src/platform/windows/Network.cpp) | 79 | not-in-compile-commands | WaitForSocket @ 45 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/System.cpp](../../src/platform/windows/System.cpp) | 62 | not-in-compile-commands | SleepUntil @ 40 (21) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/diagnostics/mini_dump.cpp](../../src/platform/windows/diagnostics/mini_dump.cpp) | 118 | not-in-compile-commands | Mini_Dump::WriteMiniDump @ 32 (82) | 0 / 0 / 0 | retain-until-evidence |
| [src/platform/windows/diagnostics/mini_dump.h](../../src/platform/windows/diagnostics/mini_dump.h) | 28 | header-not-translation-unit | VGetUserStreamArray @ 17 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/PresentationSettings.cpp](../../src/presentation/PresentationSettings.cpp) | 60 | active | EqualsAsciiIgnoreCase @ 10 (17) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/PresentationSettings.h](../../src/presentation/PresentationSettings.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/actors/ActorEffects.cpp](../../src/presentation/actors/ActorEffects.cpp) | 628 | active | smCHAR::DrawMotionBlurTool @ 317 (175) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/actors/ActorRender.cpp](../../src/presentation/actors/ActorRender.cpp) | 922 | active | smCHAR::Draw @ 343 (401) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/actors/ActorRenderSupport.h](../../src/presentation/actors/ActorRenderSupport.h) | 15 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/effectsnd.cpp](../../src/presentation/audio/effectsnd.cpp) | 1808 | active | WeaponPlaySound @ 1374 (179) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/audio/effectsnd.h](../../src/presentation/audio/effectsnd.h) | 584 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/MicVolume.cpp](../../src/presentation/audio/voice/MicVolume.cpp) | 239 | not-in-compile-commands | CMicVolume::GetDeviceCtrl @ 160 (53) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/audio/voice/MicVolume.h](../../src/presentation/audio/voice/MicVolume.h) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/Packet/Packet.cpp](../../src/presentation/audio/voice/Packet/Packet.cpp) | 201 | not-in-compile-commands | CPacket::Parsing @ 127 (65) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/audio/voice/Packet/Packet.h](../../src/presentation/audio/voice/Packet/Packet.h) | 41 | header-not-translation-unit | GetData @ 22 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/Packet/PacketStruct.h](../../src/presentation/audio/voice/Packet/PacketStruct.h) | 353 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/Process/Process.cpp](../../src/presentation/audio/voice/Process/Process.cpp) | 722 | not-in-compile-commands | CProcess::InitRemoteProcess @ 90 (114) | 0 / 0 / 1 | retain-until-evidence |
| [src/presentation/audio/voice/Process/Process.h](../../src/presentation/audio/voice/Process/Process.h) | 85 | header-not-translation-unit | GetbIsStart @ 56 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/Util.cpp](../../src/presentation/audio/voice/Util.cpp) | 193 | not-in-compile-commands | SocketError @ 51 (143) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/audio/voice/Util.h](../../src/presentation/audio/voice/Util.h) | 4 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/YgyHeader.h](../../src/presentation/audio/voice/YgyHeader.h) | 30 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/audio/voice/memmap/memmap.cpp](../../src/presentation/audio/voice/memmap/memmap.cpp) | 130 | not-in-compile-commands | CMemMap::InitMemoryMap @ 53 (41) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/audio/voice/memmap/memmap.h](../../src/presentation/audio/voice/memmap/memmap.h) | 44 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/camera/CAutoCamera.cpp](../../src/presentation/camera/CAutoCamera.cpp) | 845 | active | CAutoCamera::ReadASE_AutoCamera @ 143 (290) | 0 / 0 / 8 | retain-until-evidence |
| [src/presentation/camera/CAutoCamera.h](../../src/presentation/camera/CAutoCamera.h) | 90 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/AssaEffect.cpp](../../src/presentation/effects/AssaEffect.cpp) | 710 | active | MoveAssaEffect @ 202 (194) | 0 / 0 / 3 | retain-until-evidence |
| [src/presentation/effects/AssaEffect.h](../../src/presentation/effects/AssaEffect.h) | 536 | header-not-translation-unit | Main @ 204 (92) | 0 / 0 / 1 | contract-header |
| [src/presentation/effects/AssaParticle.cpp](../../src/presentation/effects/AssaParticle.cpp) | 9708 | active | cASSAPARTSHOT::Main @ 230 (362) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/presentation/effects/AssaParticle.h](../../src/presentation/effects/AssaParticle.h) | 1259 | header-not-translation-unit | SetPosLength @ 182 (4) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/AssaParticle7.cpp](../../src/presentation/effects/AssaParticle7.cpp) | 160 | active | AssaParticle7_Hit @ 57 (103) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/AssaParticle7.h](../../src/presentation/effects/AssaParticle7.h) | 22 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/AssaTestParticle.cpp](../../src/presentation/effects/AssaTestParticle.cpp) | 79 | active | sinAssaParticleTestKeyDown @ 39 (18) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/AssaTestParticle.h](../../src/presentation/effects/AssaTestParticle.h) | 26 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/AssaUtil.cpp](../../src/presentation/effects/AssaUtil.cpp) | 1000 | active | AssaAddFaceWorld @ 545 (165) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/AssaUtil.h](../../src/presentation/effects/AssaUtil.h) | 93 | header-not-translation-unit | AddData @ 57 (23) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/EffectResourceFiles.cpp](../../src/presentation/effects/EffectResourceFiles.cpp) | 32 | active | ExistAseFile @ 9 (24) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/EffectResourceFiles.h](../../src/presentation/effects/EffectResourceFiles.h) | 4 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoEffect.cpp](../../src/presentation/effects/HoEffect.cpp) | 13780 | active | HoEffectMgr::StartSkill @ 4347 (2219) | 0 / 0 / 256 | inspect-cohesion + targeted contract review (JSON) |
| [src/presentation/effects/HoEffect.h](../../src/presentation/effects/HoEffect.h) | 930 | header-not-translation-unit | SetPhysics @ 234 (17) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoLogic.cpp](../../src/presentation/effects/HoLogic.cpp) | 2972 | active | HoEffectShield::CreatePathFace @ 851 (332) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/effects/HoLogic.h](../../src/presentation/effects/HoLogic.h) | 328 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoMinMax.cpp](../../src/presentation/effects/HoMinMax.cpp) | 48 | active | RandomNumber @ 35 (14) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/HoMinMax.h](../../src/presentation/effects/HoMinMax.h) | 117 | header-not-translation-unit | RemoveQuotes @ 19 (12) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoNewParticle.cpp](../../src/presentation/effects/HoNewParticle.cpp) | 3203 | active | HoNewParticleEventSequence::Draw @ 2838 (278) | 0 / 0 / 22 | inspect-cohesion |
| [src/presentation/effects/HoNewParticle.h](../../src/presentation/effects/HoNewParticle.h) | 1624 | header-not-translation-unit | Main @ 547 (125) | 0 / 0 / 2 | contract-header |
| [src/presentation/effects/HoNewParticleLinkHeader.h](../../src/presentation/effects/HoNewParticleLinkHeader.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoNewParticleMgr.cpp](../../src/presentation/effects/HoNewParticleMgr.cpp) | 369 | active | HoNewParticleResMgr::LoadScript @ 58 (50) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/HoNewParticleMgr.h](../../src/presentation/effects/HoNewParticleMgr.h) | 117 | header-not-translation-unit | HoNewParticleMgr @ 64 (8) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoParticle.cpp](../../src/presentation/effects/HoParticle.cpp) | 2263 | active | HoParticleSystem::Start @ 218 (412) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/effects/HoParticle.h](../../src/presentation/effects/HoParticle.h) | 203 | header-not-translation-unit | SetParent @ 72 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/HoPhysics.cpp](../../src/presentation/effects/HoPhysics.cpp) | 226 | active | HoPhysicsDest::Start @ 75 (33) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/HoPhysics.h](../../src/presentation/effects/HoPhysics.h) | 129 | header-not-translation-unit | GetVector @ 111 (13) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/ParkFireCrackerTable.h](../../src/presentation/effects/ParkFireCrackerTable.h) | 31 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/Particle.cpp](../../src/presentation/effects/Particle.cpp) | 502 | active | smPARTICLE::SetParticle @ 68 (106) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/YameEffect.cpp](../../src/presentation/effects/YameEffect.cpp) | 233 | active | SetYameEffect @ 142 (92) | 0 / 0 / 3 | retain-until-evidence |
| [src/presentation/effects/YameEffect.h](../../src/presentation/effects/YameEffect.h) | 512 | header-not-translation-unit | Main @ 188 (120) | 0 / 0 / 1 | contract-header |
| [src/presentation/effects/controllers/HoEffectController.cpp](../../src/presentation/effects/controllers/HoEffectController.cpp) | 810 | active | HoEffectParticleController::Main @ 621 (62) | 0 / 0 / 7 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectController.h](../../src/presentation/effects/controllers/HoEffectController.h) | 529 | header-not-translation-unit | GetPos @ 355 (19) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectEvent.h](../../src/presentation/effects/controllers/HoEffectEvent.h) | 101 | header-not-translation-unit | SetFadeNextEvent @ 62 (6) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectMain.cpp](../../src/presentation/effects/controllers/HoEffectMain.cpp) | 462 | active | HoEffectMain::LuaBegin @ 77 (42) | 0 / 0 / 5 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectMain.h](../../src/presentation/effects/controllers/HoEffectMain.h) | 73 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectManager.cpp](../../src/presentation/effects/controllers/HoEffectManager.cpp) | 1569 | active | HoEffectType_MusPel::OnEvent @ 856 (186) | 0 / 0 / 1 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectManager.h](../../src/presentation/effects/controllers/HoEffectManager.h) | 414 | header-not-translation-unit | HoEffectType_MusPel @ 343 (17) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectModel.cpp](../../src/presentation/effects/controllers/HoEffectModel.cpp) | 286 | active | HoEffectTextureModel::UpdateView @ 132 (41) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectModel.h](../../src/presentation/effects/controllers/HoEffectModel.h) | 201 | header-not-translation-unit | HoEffectTextureNameProperty @ 36 (4) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectResMgr.cpp](../../src/presentation/effects/controllers/HoEffectResMgr.cpp) | 149 | active | HoEffectResManager::GetResMesh @ 56 (58) | 0 / 0 / 1 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectResMgr.h](../../src/presentation/effects/controllers/HoEffectResMgr.h) | 107 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectUtil.cpp](../../src/presentation/effects/controllers/HoEffectUtil.cpp) | 49 | active | RandomNumber @ 36 (14) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectUtil.h](../../src/presentation/effects/controllers/HoEffectUtil.h) | 54 | header-not-translation-unit | HoEffectMinMax @ 25 (4) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoEffectView.cpp](../../src/presentation/effects/controllers/HoEffectView.cpp) | 623 | active | UpdateCreateMesh @ 249 (161) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/controllers/HoEffectView.h](../../src/presentation/effects/controllers/HoEffectView.h) | 129 | header-not-translation-unit | SBillboardRenderInfo @ 72 (7) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoNewEffectFunction.cpp](../../src/presentation/effects/controllers/HoNewEffectFunction.cpp) | 900 | active | SkillMetalionImpulsionHit @ 13 (115) | 0 / 0 / 38 | retain-until-evidence |
| [src/presentation/effects/controllers/HoNewEffectFunction.h](../../src/presentation/effects/controllers/HoNewEffectFunction.h) | 66 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/controllers/HoNewEffectHeader.h](../../src/presentation/effects/controllers/HoNewEffectHeader.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/hoAssaParticleEffect.cpp](../../src/presentation/effects/hoAssaParticleEffect.cpp) | 6150 | active | ParkKelvezuSkill1 @ 4749 (126) | 0 / 0 / 166 | inspect-cohesion + targeted contract review (JSON) |
| [src/presentation/effects/hoAssaParticleEffect.h](../../src/presentation/effects/hoAssaParticleEffect.h) | 421 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/makeshadow.cpp](../../src/presentation/effects/makeshadow.cpp) | 306 | active | smVectMatrix @ 120 (137) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/makeshadow.h](../../src/presentation/effects/makeshadow.h) | 1 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/COLOR3.CPP](../../src/presentation/effects/math/COLOR3.CPP) | 21 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/math/COLOR3.H](../../src/presentation/effects/math/COLOR3.H) | 225 | header-not-translation-unit | Sat @ 56 (15) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/COLOR4.CPP](../../src/presentation/effects/math/COLOR4.CPP) | 21 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/math/MATRIX4.CPP](../../src/presentation/effects/math/MATRIX4.CPP) | 444 | active | matrix4::Rotate @ 99 (42) | 0 / 17 / 0 | retain-until-evidence |
| [src/presentation/effects/math/MATRIX4.H](../../src/presentation/effects/math/MATRIX4.H) | 216 | header-not-translation-unit | matrix4 @ 42 (11) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/POINT3.CPP](../../src/presentation/effects/math/POINT3.CPP) | 38 | active | point3::point3 @ 20 (19) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/math/POINT4.H](../../src/presentation/effects/math/POINT4.H) | 112 | header-not-translation-unit | point4 @ 29 (5) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/bSphere3.h](../../src/presentation/effects/math/bSphere3.h) | 101 | header-not-translation-unit | bSphere3 @ 44 (16) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/color4.h](../../src/presentation/effects/math/color4.h) | 319 | header-not-translation-unit | Sat @ 80 (19) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/lineSeg3.h](../../src/presentation/effects/math/lineSeg3.h) | 25 | header-not-translation-unit | lineSeg3 @ 19 (3) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/mathGlobal.h](../../src/presentation/effects/math/mathGlobal.h) | 46 | header-not-translation-unit | FastFabs @ 33 (6) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/math/point3.h](../../src/presentation/effects/math/point3.h) | 303 | header-not-translation-unit | Spherical @ 48 (8) | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/particle.h](../../src/presentation/effects/particle.h) | 27 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/script/PiScript.cpp](../../src/presentation/effects/script/PiScript.cpp) | 135 | active | PiScript::RegisterCommand @ 43 (37) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/script/PiScript.h](../../src/presentation/effects/script/PiScript.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/script/PiScriptLuaCommand.cpp](../../src/presentation/effects/script/PiScriptLuaCommand.cpp) | 308 | active | luaCommand_InitMeshName @ 72 (22) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/script/PiScriptLuaCommand.h](../../src/presentation/effects/script/PiScriptLuaCommand.h) | 47 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/script/lua/lauxlib.h](../../src/presentation/effects/script/lua/lauxlib.h) | 146 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/script/lua/lua.h](../../src/presentation/effects/script/lua/lua.h) | 392 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/script/lua/lualib.h](../../src/presentation/effects/script/lua/lualib.h) | 56 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sin3D.cpp](../../src/presentation/effects/sin3D.cpp) | 305 | active | cSIN3D::KeyDown @ 168 (69) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sin3D.h](../../src/presentation/effects/sin3D.h) | 65 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinAssaParticle.cpp](../../src/presentation/effects/sinAssaParticle.cpp) | 1312 | active | sinAssaParticleProcess @ 81 (145) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinAssaParticle.h](../../src/presentation/effects/sinAssaParticle.h) | 129 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinAssaSkillEffect.cpp](../../src/presentation/effects/sinAssaSkillEffect.cpp) | 1153 | active | sinAssaSkillEffectProcess @ 106 (176) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinAssaSkillEffect.h](../../src/presentation/effects/sinAssaSkillEffect.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinEffect.cpp](../../src/presentation/effects/sinEffect.cpp) | 669 | active | sinSetEffect @ 81 (115) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinEffect.h](../../src/presentation/effects/sinEffect.h) | 175 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinEffect2.cpp](../../src/presentation/effects/sinEffect2.cpp) | 1549 | active | sinActiveEffect2 @ 570 (176) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinEffect2.h](../../src/presentation/effects/sinEffect2.h) | 227 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinParticle.cpp](../../src/presentation/effects/sinParticle.cpp) | 1270 | active | SetInterEffectAging2 @ 346 (320) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinParticle.h](../../src/presentation/effects/sinParticle.h) | 116 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinPublicEffect.cpp](../../src/presentation/effects/sinPublicEffect.cpp) | 1288 | active | sinPublicEffectMove @ 126 (268) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/effects/sinPublicEffect.h](../../src/presentation/effects/sinPublicEffect.h) | 48 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinSkillEffect.cpp](../../src/presentation/effects/sinSkillEffect.cpp) | 2177 | active | sinSkillEffectMove @ 198 (417) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/effects/sinSkillEffect.h](../../src/presentation/effects/sinSkillEffect.h) | 69 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/effects/sinWingItem.h](../../src/presentation/effects/sinWingItem.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/environment/EnvironmentLighting.h](../../src/presentation/environment/EnvironmentLighting.h) | 158 | header-not-translation-unit | ResolveEnvironmentLighting @ 71 (48) | 0 / 0 / 0 | contract-header |
| [src/presentation/environment/HoSky.cpp](../../src/presentation/environment/HoSky.cpp) | 1208 | active | HoSky::Main @ 343 (208) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/environment/HoSky.h](../../src/presentation/environment/HoSky.h) | 201 | header-not-translation-unit | HoSkyDrawInfo @ 63 (19) | 0 / 0 / 0 | contract-header |
| [src/presentation/environment/SkyLighting.h](../../src/presentation/environment/SkyLighting.h) | 81 | header-not-translation-unit | Sample @ 31 (27) | 0 / 0 / 0 | contract-header |
| [src/presentation/environment/StageLighting.h](../../src/presentation/environment/StageLighting.h) | 50 | header-not-translation-unit | ResolveLampGlow @ 33 (8) | 0 / 0 / 0 | contract-header |
| [src/presentation/environment/Weather.cpp](../../src/presentation/environment/Weather.cpp) | 331 | active | DrawWeather @ 93 (236) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/environment/pbackground.cpp](../../src/presentation/environment/pbackground.cpp) | 327 | active | smBACKGROUND::Init @ 36 (226) | 0 / 0 / 1 | retain-until-evidence |
| [src/presentation/environment/pbackground.h](../../src/presentation/environment/pbackground.h) | 30 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/media/ParkDXPlayer.cpp](../../src/presentation/media/ParkDXPlayer.cpp) | 620 | active | CParkPlayer::LoadPlayerFile @ 470 (70) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/media/ParkDXPlayer.h](../../src/presentation/media/ParkDXPlayer.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/ActorHud.cpp](../../src/presentation/ui/ActorHud.cpp) | 188 | active | smCHAR::DrawStateBar @ 56 (66) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/GameHud.cpp](../../src/presentation/ui/GameHud.cpp) | 836 | active | DrawGameState @ 165 (671) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/GameHud.h](../../src/presentation/ui/GameHud.h) | 7 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/LoadingIndicator.cpp](../../src/presentation/ui/LoadingIndicator.cpp) | 131 | active | PresentLoadingLamp @ 61 (33) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/RenderDebugOverlay.cpp](../../src/presentation/ui/RenderDebugOverlay.cpp) | 215 | active | DrawRenderDebugOverlay @ 109 (106) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/RenderDebugOverlay.h](../../src/presentation/ui/RenderDebugOverlay.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/UiBitmapFont.cpp](../../src/presentation/ui/UiBitmapFont.cpp) | 138 | active | UiBitmapFont::Load @ 26 (51) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/UiBitmapFont.h](../../src/presentation/ui/UiBitmapFont.h) | 55 | header-not-translation-unit | Loaded @ 29 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/UiDrawList.h](../../src/presentation/ui/UiDrawList.h) | 110 | header-not-translation-unit | AddTriangles @ 91 (17) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/UiSprite.h](../../src/presentation/ui/UiSprite.h) | 34 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/drawing/Drawsub.cpp](../../src/presentation/ui/drawing/Drawsub.cpp) | 481 | active | dsDrawTexImageFloat @ 265 (118) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/drawing/TextureDrawing.cpp](../../src/presentation/ui/drawing/TextureDrawing.cpp) | 297 | active | psDrawTexImage2 @ 224 (72) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/drawing/drawsub.h](../../src/presentation/ui/drawing/drawsub.h) | 35 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/events/BellatraFontEffect.cpp](../../src/presentation/ui/events/BellatraFontEffect.cpp) | 890 | active | DrawBellatraFontEffect @ 626 (160) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/events/BellatraFontEffect.h](../../src/presentation/ui/events/BellatraFontEffect.h) | 190 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/help/sinHelp.cpp](../../src/presentation/ui/help/sinHelp.cpp) | 2992 | active | cSINHELP::DrawText @ 1638 (344) | 0 / 0 / 1 | inspect-cohesion |
| [src/presentation/ui/help/sinHelp.h](../../src/presentation/ui/help/sinHelp.h) | 232 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/help/sinHelpPet.cpp](../../src/presentation/ui/help/sinHelpPet.cpp) | 586 | active | cHELPPET::PetRandomBattleMessage @ 472 (66) | 0 / 0 / 1 | retain-until-evidence |
| [src/presentation/ui/help/sinHelpPet.h](../../src/presentation/ui/help/sinHelpPet.h) | 132 | header-not-translation-unit | cHELPPET @ 76 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/help/sinParkPcBangPet.cpp](../../src/presentation/ui/help/sinParkPcBangPet.cpp) | 596 | active | cPCBANGPET::PetRandomBattleMessage @ 479 (68) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/help/sinParkPcBangPet.h](../../src/presentation/ui/help/sinParkPcBangPet.h) | 132 | header-not-translation-unit | cPCBANGPET @ 76 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/help/sinPetMessage.cpp](../../src/presentation/ui/help/sinPetMessage.cpp) | 7 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/help/sinPetMessage.h](../../src/presentation/ui/help/sinPetMessage.h) | 6 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/login/HoLogin.cpp](../../src/presentation/ui/login/HoLogin.cpp) | 3637 | active | HoLogin::Draw @ 2705 (724) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/login/HoLogin.h](../../src/presentation/ui/login/HoLogin.h) | 273 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/login/HoOpening.cpp](../../src/presentation/ui/login/HoOpening.cpp) | 1869 | active | HoOpening::Main @ 1413 (455) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/login/HoOpening.h](../../src/presentation/ui/login/HoOpening.h) | 165 | header-not-translation-unit | SetConnectError @ 151 (1) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/maps/FullZoomMap.cpp](../../src/presentation/ui/maps/FullZoomMap.cpp) | 1681 | active | MainFullZoomMap @ 1534 (122) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/maps/FullZoomMap.h](../../src/presentation/ui/maps/FullZoomMap.h) | 29 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/maps/Minimap.cpp](../../src/presentation/ui/maps/Minimap.cpp) | 498 | active | DrawFieldMap @ 207 (88) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/party/HoParty.cpp](../../src/presentation/ui/party/HoParty.cpp) | 4963 | active | HoParty_KTJ::Draw @ 2918 (926) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/party/HoParty.h](../../src/presentation/ui/party/HoParty.h) | 193 | header-not-translation-unit | SetParty @ 125 (10) | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/resource.h](../../src/presentation/ui/resource.h) | 53 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/sinInterFace.cpp](../../src/presentation/ui/sinInterFace.cpp) | 3241 | active | cINTERFACE::Draw @ 527 (640) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/sinInterFace.h](../../src/presentation/ui/sinInterFace.h) | 198 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/sinMessageBox.cpp](../../src/presentation/ui/sinMessageBox.cpp) | 2688 | active | cMESSAGEBOX::LButtonDown @ 439 (341) | 0 / 0 / 0 | inspect-cohesion |
| [src/presentation/ui/sinMessageBox.h](../../src/presentation/ui/sinMessageBox.h) | 343 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/sinMsg.cpp](../../src/presentation/ui/sinMsg.cpp) | 891 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/sinMsg.h](../../src/presentation/ui/sinMsg.h) | 376 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/text/ChatTextLayout.h](../../src/presentation/ui/text/ChatTextLayout.h) | 77 | header-not-translation-unit | WrapChatText @ 14 (63) | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/presentation/ui/text/FontImage.cpp](../../src/presentation/ui/text/FontImage.cpp) | 174 | active | DrawFontBackToTexture2D @ 61 (40) | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/text/FontImage.h](../../src/presentation/ui/text/FontImage.h) | 16 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/text/HoTextFile.cpp](../../src/presentation/ui/text/HoTextFile.cpp) | 105 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/text/HoTextFile.h](../../src/presentation/ui/text/HoTextFile.h) | 20 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/presentation/ui/text/TextMessage.cpp](../../src/presentation/ui/text/TextMessage.cpp) | 57 | active | — | 0 / 0 / 0 | retain-until-evidence |
| [src/presentation/ui/text/TextMessage.h](../../src/presentation/ui/text/TextMessage.h) | 41 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/BackendTypes.h](../../src/render/backends/BackendTypes.h) | 89 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/RenderBackend.h](../../src/render/backends/RenderBackend.h) | 41 | header-not-translation-unit | ~IRenderBackend @ 22 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11ActorResources.h](../../src/render/backends/d3d11/D3D11ActorResources.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/render/backends/d3d11/D3D11EnvironmentProbe.cpp](../../src/render/backends/d3d11/D3D11EnvironmentProbe.cpp) | 242 | not-in-compile-commands | D3D11EnvironmentProbe::Initialize @ 84 (69) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11EnvironmentProbe.h](../../src/render/backends/d3d11/D3D11EnvironmentProbe.h) | 72 | header-not-translation-unit | ~D3D11EnvironmentProbe @ 24 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11FilterEffect.cpp](../../src/render/backends/d3d11/D3D11FilterEffect.cpp) | 689 | not-in-compile-commands | D3D11FilterEffect::ResizeSceneTarget @ 439 (123) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11FilterEffect.h](../../src/render/backends/d3d11/D3D11FilterEffect.h) | 118 | header-not-translation-unit | BloomTargetTexels @ 47 (11) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11GpuFrameProfiler.cpp](../../src/render/backends/d3d11/D3D11GpuFrameProfiler.cpp) | 170 | not-in-compile-commands | D3D11GpuFrameProfiler::Poll @ 112 (57) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11GpuFrameProfiler.h](../../src/render/backends/d3d11/D3D11GpuFrameProfiler.h) | 40 | header-not-translation-unit | Ready @ 25 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11Mesh.cpp](../../src/render/backends/d3d11/D3D11Mesh.cpp) | 284 | not-in-compile-commands | D3D11Mesh::UpdateDynamic @ 223 (60) | 0 / 0 / 4 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/backends/d3d11/D3D11Mesh.h](../../src/render/backends/d3d11/D3D11Mesh.h) | 62 | header-not-translation-unit | Empty @ 33 (4) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11PointShadowAtlas.cpp](../../src/render/backends/d3d11/D3D11PointShadowAtlas.cpp) | 236 | not-in-compile-commands | D3D11PointShadowAtlas::Initialize @ 87 (46) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11PointShadowAtlas.h](../../src/render/backends/d3d11/D3D11PointShadowAtlas.h) | 62 | header-not-translation-unit | TexelSize @ 35 (4) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp](../../src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp) | 396 | not-in-compile-commands | D3D11ProjectedPrimitiveRenderer::Initialize @ 81 (105) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h](../../src/render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h) | 81 | header-not-translation-unit | ResetStatistics @ 30 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11RenderBackend.cpp](../../src/render/backends/d3d11/D3D11RenderBackend.cpp) | 405 | not-in-compile-commands | D3D11RenderBackend::Initialize @ 89 (122) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11RenderBackend.h](../../src/render/backends/d3d11/D3D11RenderBackend.h) | 68 | header-not-translation-unit | SwapInterval @ 25 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11ResourceBackend.cpp](../../src/render/backends/d3d11/D3D11ResourceBackend.cpp) | 44 | not-in-compile-commands | D3D11ResourceBackend::UploadSkinned @ 7 (37) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11ResourceBackend.h](../../src/render/backends/d3d11/D3D11ResourceBackend.h) | 28 | header-not-translation-unit | LoadTexture @ 20 (5) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11ShadowMap.cpp](../../src/render/backends/d3d11/D3D11ShadowMap.cpp) | 126 | not-in-compile-commands | D3D11ShadowMap::Initialize @ 29 (44) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11ShadowMap.h](../../src/render/backends/d3d11/D3D11ShadowMap.h) | 53 | header-not-translation-unit | TexelSize @ 32 (5) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11SkinnedGeometry.h](../../src/render/backends/d3d11/D3D11SkinnedGeometry.h) | 21 | header-not-translation-unit | ~D3D11SkinnedGeometry @ 13 (5) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11StageRenderer.cpp](../../src/render/backends/d3d11/D3D11StageRenderer.cpp) | 1160 | not-in-compile-commands | D3D11StageRenderer::Initialize @ 227 (336) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/backends/d3d11/D3D11StageRenderer.h](../../src/render/backends/d3d11/D3D11StageRenderer.h) | 183 | header-not-translation-unit | VisibleBatch @ 136 (10) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11StageResources.h](../../src/render/backends/d3d11/D3D11StageResources.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11TextureCache.cpp](../../src/render/backends/d3d11/D3D11TextureCache.cpp) | 406 | not-in-compile-commands | D3D11TextureCache::Load @ 182 (58) | 0 / 0 / 1 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11TextureCache.h](../../src/render/backends/d3d11/D3D11TextureCache.h) | 81 | header-not-translation-unit | LoadLinear @ 56 (3) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11UiRenderer.cpp](../../src/render/backends/d3d11/D3D11UiRenderer.cpp) | 508 | not-in-compile-commands | D3D11UiRenderer::Initialize @ 110 (144) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11UiRenderer.h](../../src/render/backends/d3d11/D3D11UiRenderer.h) | 87 | header-not-translation-unit | ResetStatistics @ 28 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/d3d11/D3D11UiTextureCache.cpp](../../src/render/backends/d3d11/D3D11UiTextureCache.cpp) | 153 | not-in-compile-commands | D3D11UiTextureCache::UpdateFromRgba @ 86 (54) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/d3d11/D3D11UiTextureCache.h](../../src/render/backends/d3d11/D3D11UiTextureCache.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLActorResources.h](../../src/render/backends/opengl/OpenGLActorResources.h) | 17 | header-not-translation-unit | SkinnedVertexArray @ 11 (5) | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/render/backends/opengl/OpenGLEnvironmentProbe.cpp](../../src/render/backends/opengl/OpenGLEnvironmentProbe.cpp) | 180 | active | OpenGLEnvironmentProbe::Initialize @ 49 (64) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLEnvironmentProbe.h](../../src/render/backends/opengl/OpenGLEnvironmentProbe.h) | 55 | header-not-translation-unit | ~OpenGLEnvironmentProbe @ 26 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLFilterEffect.cpp](../../src/render/backends/opengl/OpenGLFilterEffect.cpp) | 491 | active | OpenGLFilterEffect::EnsureEffectTargets @ 249 (70) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLFilterEffect.h](../../src/render/backends/opengl/OpenGLFilterEffect.h) | 113 | header-not-translation-unit | BloomTargetTexels @ 44 (11) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLFunctions.cpp](../../src/render/backends/opengl/OpenGLFunctions.cpp) | 660 | active | InitializeOpenGLFunctions @ 102 (559) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/render/backends/opengl/OpenGLGpuFrameProfiler.cpp](../../src/render/backends/opengl/OpenGLGpuFrameProfiler.cpp) | 126 | active | OpenGLGpuFrameProfiler::Poll @ 90 (35) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLGpuFrameProfiler.h](../../src/render/backends/opengl/OpenGLGpuFrameProfiler.h) | 46 | header-not-translation-unit | Ready @ 25 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLHeaders.h](../../src/render/backends/opengl/OpenGLHeaders.h) | 384 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLMesh.cpp](../../src/render/backends/opengl/OpenGLMesh.cpp) | 261 | active | OpenGLMesh::Upload @ 126 (36) | 0 / 0 / 3 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/backends/opengl/OpenGLMesh.h](../../src/render/backends/opengl/OpenGLMesh.h) | 70 | header-not-translation-unit | Empty @ 34 (4) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLPointShadowAtlas.cpp](../../src/render/backends/opengl/OpenGLPointShadowAtlas.cpp) | 244 | active | OpenGLPointShadowAtlas::Initialize @ 71 (47) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLPointShadowAtlas.h](../../src/render/backends/opengl/OpenGLPointShadowAtlas.h) | 64 | header-not-translation-unit | TexelSize @ 35 (4) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp](../../src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp) | 440 | active | OpenGLProjectedPrimitiveRenderer::Initialize @ 87 (128) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h](../../src/render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h) | 81 | header-not-translation-unit | ResetStatistics @ 32 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLRenderBackend.cpp](../../src/render/backends/opengl/OpenGLRenderBackend.cpp) | 370 | active | OpenGLRenderBackend::InitializeWindow @ 130 (108) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLRenderBackend.h](../../src/render/backends/opengl/OpenGLRenderBackend.h) | 68 | header-not-translation-unit | Device @ 34 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLResourceBackend.cpp](../../src/render/backends/opengl/OpenGLResourceBackend.cpp) | 40 | active | OpenGLResourceBackend::UploadSkinned @ 6 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLResourceBackend.h](../../src/render/backends/opengl/OpenGLResourceBackend.h) | 28 | header-not-translation-unit | LoadTexture @ 20 (5) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLShadowMap.cpp](../../src/render/backends/opengl/OpenGLShadowMap.cpp) | 154 | active | OpenGLShadowMap::Initialize @ 16 (57) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLShadowMap.h](../../src/render/backends/opengl/OpenGLShadowMap.h) | 61 | header-not-translation-unit | TexelSize @ 37 (5) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLSkinnedGeometry.h](../../src/render/backends/opengl/OpenGLSkinnedGeometry.h) | 23 | header-not-translation-unit | ~OpenGLSkinnedGeometry @ 13 (6) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLStageRenderer.cpp](../../src/render/backends/opengl/OpenGLStageRenderer.cpp) | 1144 | active | OpenGLStageRenderer::Initialize @ 361 (199) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/backends/opengl/OpenGLStageRenderer.h](../../src/render/backends/opengl/OpenGLStageRenderer.h) | 171 | header-not-translation-unit | VisibleBatch @ 136 (13) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLStageResources.h](../../src/render/backends/opengl/OpenGLStageResources.h) | 8 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLTextureCache.cpp](../../src/render/backends/opengl/OpenGLTextureCache.cpp) | 297 | active | OpenGLTextureCache::Load @ 92 (62) | 0 / 0 / 1 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLTextureCache.h](../../src/render/backends/opengl/OpenGLTextureCache.h) | 73 | header-not-translation-unit | LoadLinear @ 58 (3) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLUiRenderer.cpp](../../src/render/backends/opengl/OpenGLUiRenderer.cpp) | 456 | active | OpenGLUiRenderer::Initialize @ 75 (121) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLUiRenderer.h](../../src/render/backends/opengl/OpenGLUiRenderer.h) | 76 | header-not-translation-unit | ResetStatistics @ 28 (1) | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLUiTextureCache.cpp](../../src/render/backends/opengl/OpenGLUiTextureCache.cpp) | 86 | active | OpenGLUiTextureCache::Upload @ 10 (24) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLUiTextureCache.h](../../src/render/backends/opengl/OpenGLUiTextureCache.h) | 39 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/backends/opengl/OpenGLVertexArray.cpp](../../src/render/backends/opengl/OpenGLVertexArray.cpp) | 106 | active | CreateSkinnedVertexArray @ 69 (36) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/backends/opengl/OpenGLVertexArray.h](../../src/render/backends/opengl/OpenGLVertexArray.h) | 34 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/bridge/GameRenderDevice.cpp](../../src/render/bridge/GameRenderDevice.cpp) | 2579 | active | UiImage::ReleaseTextDC @ 1148 (146) | 0 / 0 / 5 | inspect-cohesion + targeted contract review (JSON) |
| [src/render/bridge/GameRenderDevice.h](../../src/render/bridge/GameRenderDevice.h) | 228 | header-not-translation-unit | SubmitVertices @ 153 (5) | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/render/bridge/RenderTypes.h](../../src/render/bridge/RenderTypes.h) | 66 | header-not-translation-unit | ValidatePrimitiveCount @ 39 (27) | 0 / 0 / 0 | contract-header |
| [src/render/materials/EffectMaterials.cpp](../../src/render/materials/EffectMaterials.cpp) | 717 | not-in-compile-commands | EffectMaterialGroup::ChangeMaterialToAnimation @ 431 (68) | 0 / 0 / 2 | retain-until-evidence |
| [src/render/materials/EffectMaterials.h](../../src/render/materials/EffectMaterials.h) | 297 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/materials/MaterialDescriptor.h](../../src/render/materials/MaterialDescriptor.h) | 135 | header-not-translation-unit | DecodeAssetTextureOperation @ 91 (15) | 0 / 0 / 0 | contract-header |
| [src/render/passes/DirectionalShadowPass.cpp](../../src/render/passes/DirectionalShadowPass.cpp) | 286 | active | ModernRenderSystem::UpdateDirectionalShadows @ 198 (86) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/passes/EnvironmentProbePass.cpp](../../src/render/passes/EnvironmentProbePass.cpp) | 51 | active | ModernRenderSystem::UpdateEnvironmentProbe @ 11 (40) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/passes/FilterEffectSettings.h](../../src/render/passes/FilterEffectSettings.h) | 27 | header-not-translation-unit | ApplyFilterSettings @ 16 (10) | 0 / 0 / 0 | contract-header |
| [src/render/passes/LightingQuality.h](../../src/render/passes/LightingQuality.h) | 14 | header-not-translation-unit | ParsePointLightingQuality @ 10 (4) | 0 / 0 / 0 | contract-header |
| [src/render/passes/PointShadowPass.cpp](../../src/render/passes/PointShadowPass.cpp) | 411 | not-in-compile-commands | ModernRenderSystem::UpdatePointShadows @ 243 (168) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/passes/PresentationPass.cpp](../../src/render/passes/PresentationPass.cpp) | 226 | active | ModernRenderSystem::TestDepthVisibility @ 194 (31) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/passes/SceneReplayPass.cpp](../../src/render/passes/SceneReplayPass.cpp) | 140 | active | ModernRenderSystem::FlushWorld @ 60 (80) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/passes/ShadowMaterialPolicy.h](../../src/render/passes/ShadowMaterialPolicy.h) | 46 | header-not-translation-unit | ConfigureShadowReceiver @ 27 (19) | 0 / 0 / 0 | contract-header |
| [src/render/passes/WorldPass.cpp](../../src/render/passes/WorldPass.cpp) | 172 | active | ModernRenderSystem::DrawMesh @ 48 (31) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/profiling/CpuDurationScope.h](../../src/render/profiling/CpuDurationScope.h) | 36 | header-not-translation-unit | CpuDurationScope @ 20 (5) | 0 / 0 / 0 | contract-header |
| [src/render/profiling/FrameMetrics.cpp](../../src/render/profiling/FrameMetrics.cpp) | 325 | active | Run @ 158 (40) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/profiling/FrameMetrics.h](../../src/render/profiling/FrameMetrics.h) | 97 | header-not-translation-unit | ProjectedCpuSample @ 24 (4) | 0 / 0 / 0 | contract-header |
| [src/render/profiling/GameFrameTiming.h](../../src/render/profiling/GameFrameTiming.h) | 44 | header-not-translation-unit | FrameMetricsRequested @ 9 (8) | 0 / 0 / 0 | contract-header |
| [src/render/profiling/GpuFrameProfiler.h](../../src/render/profiling/GpuFrameProfiler.h) | 49 | header-not-translation-unit | GpuProfilePassBit @ 43 (5) | 0 / 0 / 0 | contract-header |
| [src/render/profiling/RenderDiagnostics.h](../../src/render/profiling/RenderDiagnostics.h) | 73 | header-not-translation-unit | Record @ 44 (22) | 0 / 0 / 0 | contract-header |
| [src/render/profiling/RenderFrameMetrics.h](../../src/render/profiling/RenderFrameMetrics.h) | 204 | header-not-translation-unit | Initialize @ 54 (38) | 0 / 0 / 0 | contract-header |
| [src/render/resources/BufferBounds.h](../../src/render/resources/BufferBounds.h) | 36 | header-not-translation-unit | TryD3D11ByteWidth @ 26 (9) | 0 / 0 / 0 | contract-header |
| [src/render/resources/CaptureImage.cpp](../../src/render/resources/CaptureImage.cpp) | 203 | active | Save @ 97 (44) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/resources/CaptureImage.h](../../src/render/resources/CaptureImage.h) | 23 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/resources/ConstantBufferCache.h](../../src/render/resources/ConstantBufferCache.h) | 36 | header-not-translation-unit | Commit @ 24 (5) | 0 / 0 / 0 | contract-header |
| [src/render/scene/AssetMesh.cpp](../../src/render/scene/AssetMesh.cpp) | 566 | not-in-compile-commands | ActorFrameMesh::InitializeAsset @ 193 (98) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/ClipVolume.cpp](../../src/render/scene/ClipVolume.cpp) | 55 | active | ClipVolume::ClipVolume @ 6 (18) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/ClipVolume.h](../../src/render/scene/ClipVolume.h) | 26 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header + targeted contract review (JSON) |
| [src/render/scene/DepthVisibility.h](../../src/render/scene/DepthVisibility.h) | 56 | header-not-translation-unit | Vertices @ 36 (19) | 0 / 0 / 0 | contract-header |
| [src/render/scene/MeshLod.cpp](../../src/render/scene/MeshLod.cpp) | 391 | active | BatchLodState::Apply @ 327 (55) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/MeshLod.h](../../src/render/scene/MeshLod.h) | 132 | header-not-translation-unit | Ready @ 73 (1) | 0 / 0 / 0 | contract-header |
| [src/render/scene/PointShadow.h](../../src/render/scene/PointShadow.h) | 163 | header-not-translation-unit | BuildPointShadowMatrix @ 135 (28) | 0 / 0 / 0 | contract-header |
| [src/render/scene/ProjectedGeometry.cpp](../../src/render/scene/ProjectedGeometry.cpp) | 4113 | not-in-compile-commands | ProjectedGeometry::AddStageVertex @ 919 (219) | 0 / 0 / 0 | inspect-cohesion + targeted contract review (JSON) |
| [src/render/scene/ProjectedGeometry.h](../../src/render/scene/ProjectedGeometry.h) | 545 | header-not-translation-unit | Next @ 485 (10) | 0 / 0 / 0 | contract-header |
| [src/render/scene/ProjectedPrimitive.h](../../src/render/scene/ProjectedPrimitive.h) | 43 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/scene/RenderMath.cpp](../../src/render/scene/RenderMath.cpp) | 375 | active | BuildDirectionalLightViewProjection @ 298 (75) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/RenderMath.h](../../src/render/scene/RenderMath.h) | 93 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/scene/RenderMesh.cpp](../../src/render/scene/RenderMesh.cpp) | 480 | active | SelectBatchPointLights @ 290 (98) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/RenderMesh.h](../../src/render/scene/RenderMesh.h) | 413 | header-not-translation-unit | SelectBatchLod @ 130 (7) | 0 / 0 / 0 | contract-header |
| [src/render/scene/RenderSystem.cpp](../../src/render/scene/RenderSystem.cpp) | 400 | active | ModernRenderSystem::EndFrame @ 190 (198) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/RenderSystem.h](../../src/render/scene/RenderSystem.h) | 383 | header-not-translation-unit | ShadowTargetTexels @ 72 (12) | 0 / 0 / 0 | contract-header |
| [src/render/scene/SceneCommands.cpp](../../src/render/scene/SceneCommands.cpp) | 61 | active | SceneCommands::Clear @ 45 (10) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/SceneCommands.h](../../src/render/scene/SceneCommands.h) | 79 | header-not-translation-unit | Entries @ 61 (1) | 0 / 0 / 0 | contract-header |
| [src/render/scene/ShadowBatchState.cpp](../../src/render/scene/ShadowBatchState.cpp) | 60 | active | CaptureShadowBatchState @ 30 (29) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/ShadowBatchState.h](../../src/render/scene/ShadowBatchState.h) | 83 | header-not-translation-unit | Excludes @ 43 (19) | 0 / 0 / 0 | contract-header |
| [src/render/scene/ShadowFrameResources.cpp](../../src/render/scene/ShadowFrameResources.cpp) | 118 | active | ShadowFrameResources::CaptureBatches @ 39 (41) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/ShadowFrameResources.h](../../src/render/scene/ShadowFrameResources.h) | 51 | header-not-translation-unit | Size @ 41 (1) | 0 / 0 / 0 | contract-header |
| [src/render/scene/SkinnedBounds.cpp](../../src/render/scene/SkinnedBounds.cpp) | 135 | active | SkinnedBounds::Build @ 10 (62) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/SkinnedBounds.h](../../src/render/scene/SkinnedBounds.h) | 35 | header-not-translation-unit | Clear @ 17 (1) | 0 / 0 / 0 | contract-header |
| [src/render/scene/WorldBatchState.cpp](../../src/render/scene/WorldBatchState.cpp) | 27 | active | CaptureWorldBatchState @ 7 (20) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/scene/WorldBatchState.h](../../src/render/scene/WorldBatchState.h) | 45 | header-not-translation-unit | WorldBatchDraws @ 32 (11) | 0 / 0 / 0 | contract-header |
| [src/render/scene/WorldFrameResources.cpp](../../src/render/scene/WorldFrameResources.cpp) | 144 | active | WorldFrameResources::CaptureBatches @ 50 (46) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/render/scene/WorldFrameResources.h](../../src/render/scene/WorldFrameResources.h) | 60 | header-not-translation-unit | Size @ 48 (1) | 0 / 0 / 0 | contract-header |
| [src/render/shaders/glsl/opengl_actor_interface.glsl](../../src/render/shaders/glsl/opengl_actor_interface.glsl) | 71 | shader-not-translation-unit | SkinDirections @ 36 (18) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_environment_fragment.glsl](../../src/render/shaders/glsl/opengl_environment_fragment.glsl) | 107 | shader-not-translation-unit | Specular @ 40 (32) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_filter_fragment.glsl](../../src/render/shaders/glsl/opengl_filter_fragment.glsl) | 133 | shader-not-translation-unit | main @ 102 (32) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_filter_vertex.glsl](../../src/render/shaders/glsl/opengl_filter_vertex.glsl) | 8 | shader-not-translation-unit | main @ 3 (6) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_material.glsl](../../src/render/shaders/glsl/opengl_material.glsl) | 16 | shader-not-translation-unit | ApplyTextureOperation @ 3 (14) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_pbr.glsl](../../src/render/shaders/glsl/opengl_pbr.glsl) | 123 | shader-not-translation-unit | ShadePbr @ 76 (48) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_point_shadow.glsl](../../src/render/shaders/glsl/opengl_point_shadow.glsl) | 84 | shader-not-translation-unit | PointShadowVisibility @ 1 (55) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_point_shadow_restore_fragment.glsl](../../src/render/shaders/glsl/opengl_point_shadow_restore_fragment.glsl) | 7 | shader-not-translation-unit | main @ 4 (4) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_point_shadow_restore_vertex.glsl](../../src/render/shaders/glsl/opengl_point_shadow_restore_vertex.glsl) | 8 | shader-not-translation-unit | main @ 4 (5) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_projected_fragment.glsl](../../src/render/shaders/glsl/opengl_projected_fragment.glsl) | 29 | shader-not-translation-unit | main @ 14 (16) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_projected_vertex.glsl](../../src/render/shaders/glsl/opengl_projected_vertex.glsl) | 33 | shader-not-translation-unit | main @ 22 (12) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_fragment.glsl](../../src/render/shaders/glsl/opengl_shadow_fragment.glsl) | 21 | shader-not-translation-unit | main @ 7 (15) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_receiver.glsl](../../src/render/shaders/glsl/opengl_shadow_receiver.glsl) | 202 | shader-not-translation-unit | DirectionalShadowTerm @ 130 (59) | 0 / 0 / 0 | shader + targeted contract review (JSON) |
| [src/render/shaders/glsl/opengl_shadow_skinned_vertex.glsl](../../src/render/shaders/glsl/opengl_shadow_skinned_vertex.glsl) | 20 | shader-not-translation-unit | main @ 12 (9) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_shadow_vertex.glsl](../../src/render/shaders/glsl/opengl_shadow_vertex.glsl) | 16 | shader-not-translation-unit | main @ 9 (8) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_constants.glsl](../../src/render/shaders/glsl/opengl_stage_constants.glsl) | 73 | shader-not-translation-unit | EvaluatePointLights @ 54 (15) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_fragment.glsl](../../src/render/shaders/glsl/opengl_stage_fragment.glsl) | 88 | shader-not-translation-unit | main @ 12 (77) | 0 / 0 / 0 | shader + targeted contract review (JSON) |
| [src/render/shaders/glsl/opengl_stage_fragment_interface.glsl](../../src/render/shaders/glsl/opengl_stage_fragment_interface.glsl) | 20 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_skinned_vertex.glsl](../../src/render/shaders/glsl/opengl_stage_skinned_vertex.glsl) | 86 | shader-not-translation-unit | main @ 30 (57) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_version.glsl](../../src/render/shaders/glsl/opengl_stage_version.glsl) | 5 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_stage_vertex.glsl](../../src/render/shaders/glsl/opengl_stage_vertex.glsl) | 77 | shader-not-translation-unit | main @ 26 (52) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_ui_fragment.glsl](../../src/render/shaders/glsl/opengl_ui_fragment.glsl) | 20 | shader-not-translation-unit | main @ 11 (10) | 0 / 0 / 0 | shader |
| [src/render/shaders/glsl/opengl_ui_vertex.glsl](../../src/render/shaders/glsl/opengl_ui_vertex.glsl) | 25 | shader-not-translation-unit | main @ 15 (11) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_actor_interface.hlsl](../../src/render/shaders/hlsl/d3d11_actor_interface.hlsl) | 69 | shader-not-translation-unit | SkinDirections @ 35 (18) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_environment.hlsl](../../src/render/shaders/hlsl/d3d11_environment.hlsl) | 117 | shader-not-translation-unit | Specular @ 49 (33) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_filter.hlsl](../../src/render/shaders/hlsl/d3d11_filter.hlsl) | 123 | shader-not-translation-unit | Downsample @ 54 (20) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_material.hlsl](../../src/render/shaders/hlsl/d3d11_material.hlsl) | 16 | shader-not-translation-unit | ApplyTextureOperation @ 3 (14) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_pbr.hlsl](../../src/render/shaders/hlsl/d3d11_pbr.hlsl) | 121 | shader-not-translation-unit | ShadePbr @ 74 (48) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_point_shadow.hlsl](../../src/render/shaders/hlsl/d3d11_point_shadow.hlsl) | 87 | shader-not-translation-unit | PointShadowVisibility @ 3 (56) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_point_shadow_restore.hlsl](../../src/render/shaders/hlsl/d3d11_point_shadow_restore.hlsl) | 19 | shader-not-translation-unit | register @ 3 (5) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_projected.hlsl](../../src/render/shaders/hlsl/d3d11_projected.hlsl) | 99 | shader-not-translation-unit | VSMain @ 61 (16) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_shadow.hlsl](../../src/render/shaders/hlsl/d3d11_shadow.hlsl) | 62 | shader-not-translation-unit | PSShadow @ 49 (14) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_shadow_receiver.hlsl](../../src/render/shaders/hlsl/d3d11_shadow_receiver.hlsl) | 199 | shader-not-translation-unit | DirectionalShadowTerm @ 125 (60) | 0 / 0 / 0 | shader + targeted contract review (JSON) |
| [src/render/shaders/hlsl/d3d11_stage.hlsl](../../src/render/shaders/hlsl/d3d11_stage.hlsl) | 83 | shader-not-translation-unit | VSMain @ 36 (48) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_stage_constants.hlsl](../../src/render/shaders/hlsl/d3d11_stage_constants.hlsl) | 70 | shader-not-translation-unit | register @ 1 (39) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_stage_fragment.hlsl](../../src/render/shaders/hlsl/d3d11_stage_fragment.hlsl) | 75 | shader-not-translation-unit | LodDitherKeeps @ 2 (6) | 0 / 0 / 0 | shader + targeted contract review (JSON) |
| [src/render/shaders/hlsl/d3d11_stage_skinned.hlsl](../../src/render/shaders/hlsl/d3d11_stage_skinned.hlsl) | 72 | shader-not-translation-unit | VSMain @ 20 (53) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_ui.hlsl](../../src/render/shaders/hlsl/d3d11_ui.hlsl) | 1 | shader-not-translation-unit | register @ 1 (1) | 0 / 0 / 0 | shader |
| [src/render/shaders/hlsl/d3d11_world_interface.hlsl](../../src/render/shaders/hlsl/d3d11_world_interface.hlsl) | 24 | shader-not-translation-unit | — | 0 / 0 / 0 | shader |
| [src/render/shared/ActorResources.h](../../src/render/shared/ActorResources.h) | 235 | header-not-translation-unit | UpdateAsset @ 131 (50) | 0 / 0 / 0 | contract-header |
| [src/render/shared/AssetTexturePreparation.cpp](../../src/render/shared/AssetTexturePreparation.cpp) | 188 | active | PrepareAssetTexture @ 53 (59) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/shared/AssetTexturePreparation.h](../../src/render/shared/AssetTexturePreparation.h) | 169 | header-not-translation-unit | Finish @ 128 (15) | 0 / 0 / 0 | contract-header |
| [src/render/shared/BatchTextures.h](../../src/render/shared/BatchTextures.h) | 139 | header-not-translation-unit | Update @ 34 (73) | 0 / 0 / 0 | contract-header |
| [src/render/shared/EnvironmentLighting.h](../../src/render/shared/EnvironmentLighting.h) | 19 | header-not-translation-unit | PopulateEnvironmentLighting @ 7 (12) | 0 / 0 / 0 | contract-header |
| [src/render/shared/EnvironmentProbe.cpp](../../src/render/shared/EnvironmentProbe.cpp) | 155 | active | BuildEnvironmentBrdf @ 115 (40) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/shared/EnvironmentProbe.h](../../src/render/shared/EnvironmentProbe.h) | 32 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/render/shared/GpuQueryFrameState.h](../../src/render/shared/GpuQueryFrameState.h) | 50 | header-not-translation-unit | StoreGpuTimestamp @ 42 (8) | 0 / 0 / 0 | contract-header |
| [src/render/shared/HdrComposition.h](../../src/render/shared/HdrComposition.h) | 134 | header-not-translation-unit | HalfToFloat @ 93 (30) | 0 / 0 / 0 | contract-header |
| [src/render/shared/ImageMapping.h](../../src/render/shared/ImageMapping.h) | 38 | header-not-translation-unit | ClipUiImageAxis @ 16 (22) | 0 / 0 / 0 | contract-header |
| [src/render/shared/MeshMetadata.h](../../src/render/shared/MeshMetadata.h) | 53 | header-not-translation-unit | CaptureMetadataInto @ 26 (11) | 0 / 0 / 0 | contract-header |
| [src/render/shared/PointShadowCache.h](../../src/render/shared/PointShadowCache.h) | 161 | header-not-translation-unit | Select @ 34 (57) | 0 / 0 / 0 | contract-header |
| [src/render/shared/PrimitiveGeometry.h](../../src/render/shared/PrimitiveGeometry.h) | 50 | header-not-translation-unit | ExpandPrimitive @ 25 (13) | 0 / 0 / 0 | contract-header |
| [src/render/shared/ProjectedMaterial.h](../../src/render/shared/ProjectedMaterial.h) | 35 | header-not-translation-unit | BuildProjectedMaterialConstants @ 20 (15) | 0 / 0 / 0 | contract-header |
| [src/render/shared/ProjectedPassBindings.h](../../src/render/shared/ProjectedPassBindings.h) | 66 | header-not-translation-unit | EndPass @ 23 (6) | 0 / 0 / 0 | contract-header |
| [src/render/shared/ShadowBatchTraversal.h](../../src/render/shared/ShadowBatchTraversal.h) | 141 | header-not-translation-unit | ReplayShadowBatches @ 16 (125) | 0 / 0 / 0 | contract-header |
| [src/render/shared/ShadowPassBindings.h](../../src/render/shared/ShadowPassBindings.h) | 70 | header-not-translation-unit | EndPass @ 19 (6) | 0 / 0 / 0 | contract-header |
| [src/render/shared/SkinningPaletteCache.h](../../src/render/shared/SkinningPaletteCache.h) | 55 | header-not-translation-unit | Acquire @ 32 (18) | 0 / 0 / 0 | contract-header |
| [src/render/shared/StageResources.h](../../src/render/shared/StageResources.h) | 98 | header-not-translation-unit | Upload @ 41 (26) | 0 / 0 / 0 | contract-header |
| [src/render/shared/StreamDrawStatistics.h](../../src/render/shared/StreamDrawStatistics.h) | 24 | header-not-translation-unit | Draw @ 18 (5) | 0 / 0 / 0 | contract-header |
| [src/render/shared/StreamRing.h](../../src/render/shared/StreamRing.h) | 41 | header-not-translation-unit | Allocate @ 22 (11) | 0 / 0 / 0 | contract-header |
| [src/render/shared/TexturePixels.cpp](../../src/render/shared/TexturePixels.cpp) | 315 | active | DownsampleRgba @ 59 (117) | 0 / 0 / 0 | retain-until-evidence |
| [src/render/shared/TexturePixels.h](../../src/render/shared/TexturePixels.h) | 92 | header-not-translation-unit | ForEachTextureMip @ 68 (24) | 0 / 0 / 0 | contract-header |
| [src/render/shared/TextureResidency.h](../../src/render/shared/TextureResidency.h) | 90 | header-not-translation-unit | ReleaseOwner @ 16 (23) | 0 / 0 / 0 | contract-header |
| [src/render/shared/UiTextureStore.h](../../src/render/shared/UiTextureStore.h) | 70 | header-not-translation-unit | LoadOpacity @ 40 (17) | 0 / 0 / 0 | contract-header |
| [src/render/shared/VideoMemoryBudget.h](../../src/render/shared/VideoMemoryBudget.h) | 92 | header-not-translation-unit | Update @ 36 (40) | 0 / 0 / 0 | contract-header |
| [src/render/shared/VisibilityQueries.h](../../src/render/shared/VisibilityQueries.h) | 65 | header-not-translation-unit | AdvanceVisibilityQueries @ 48 (17) | 0 / 0 / 0 | contract-header |
| [src/render/shared/WorldBatchOrder.h](../../src/render/shared/WorldBatchOrder.h) | 44 | header-not-translation-unit | Seek @ 21 (11) | 0 / 0 / 0 | contract-header |
| [src/render/shared/WorldMaterialStages.h](../../src/render/shared/WorldMaterialStages.h) | 102 | header-not-translation-unit | ConfigureTextureStages @ 53 (49) | 0 / 0 / 0 | contract-header |
| [src/serialization/LegacyRecordData.cpp](../../src/serialization/LegacyRecordData.cpp) | 264 | active | Decode @ 165 (41) | 0 / 0 / 0 | retain-until-evidence |
| [src/serialization/LegacyRecordData.h](../../src/serialization/LegacyRecordData.h) | 24 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/serialization/ZeroRunCodec.cpp](../../src/serialization/ZeroRunCodec.cpp) | 113 | active | EecodeCompress @ 6 (56) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/serialization/ZeroRunCodec.h](../../src/serialization/ZeroRunCodec.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/smLib3d/include/smLib3d/Asset.h](../../src/smLib3d/include/smLib3d/Asset.h) | 389 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/smLib3d/include/smLib3d/Library.h](../../src/smLib3d/include/smLib3d/Library.h) | 202 | header-not-translation-unit | Clear @ 120 (1) | 0 / 0 / 0 | contract-header |
| [src/smLib3d/include/smLib3d/Math.h](../../src/smLib3d/include/smLib3d/Math.h) | 87 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/smLib3d/src/Animation.cpp](../../src/smLib3d/src/Animation.cpp) | 490 | not-in-compile-commands | MergeSkeletons @ 219 (271) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/Asset.cpp](../../src/smLib3d/src/Asset.cpp) | 469 | not-in-compile-commands | Validate @ 208 (188) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/AtomicFilePosix.cpp](../../src/smLib3d/src/AtomicFilePosix.cpp) | 78 | not-in-compile-commands | AtomicWrite @ 10 (68) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/AtomicFileWindows.cpp](../../src/smLib3d/src/AtomicFileWindows.cpp) | 60 | not-in-compile-commands | AtomicWrite @ 16 (44) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/Binary.cpp](../../src/smLib3d/src/Binary.cpp) | 455 | not-in-compile-commands | detail::DecodeBinary @ 343 (90) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/FileIO.cpp](../../src/smLib3d/src/FileIO.cpp) | 43 | not-in-compile-commands | ReadFile @ 9 (34) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/FileIO.h](../../src/smLib3d/src/FileIO.h) | 9 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/smLib3d/src/GltfBackend.cpp](../../src/smLib3d/src/GltfBackend.cpp) | 3 | not-in-compile-commands | — | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/ImageCodec.cpp](../../src/smLib3d/src/ImageCodec.cpp) | 303 | not-in-compile-commands | DecodeImage @ 58 (87) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/ImageCodecBackend.cpp](../../src/smLib3d/src/ImageCodecBackend.cpp) | 50 | not-in-compile-commands | EncodeJpeg @ 45 (5) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/ImageCodecBackend.h](../../src/smLib3d/src/ImageCodecBackend.h) | 14 | header-not-translation-unit | — | 0 / 0 / 0 | contract-header |
| [src/smLib3d/src/ImportAse.cpp](../../src/smLib3d/src/ImportAse.cpp) | 1605 | not-in-compile-commands | ReadMesh @ 825 (331) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/ImportGlb.cpp](../../src/smLib3d/src/ImportGlb.cpp) | 628 | not-in-compile-commands | ImportGlb @ 514 (114) | 0 / 0 / 1 | retain-until-evidence |
| [src/smLib3d/src/ImportSupport.h](../../src/smLib3d/src/ImportSupport.h) | 254 | header-not-translation-unit | SourceQuaternion @ 189 (20) | 0 / 0 / 0 | contract-header |
| [src/smLib3d/src/ImportVersion1.cpp](../../src/smLib3d/src/ImportVersion1.cpp) | 818 | not-in-compile-commands | ReadAnimation @ 348 (189) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/Library.cpp](../../src/smLib3d/src/Library.cpp) | 501 | not-in-compile-commands | Load @ 263 (238) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/Math.cpp](../../src/smLib3d/src/Math.cpp) | 275 | not-in-compile-commands | Inverse @ 122 (61) | 0 / 0 / 0 | retain-until-evidence |
| [src/smLib3d/src/Pose.cpp](../../src/smLib3d/src/Pose.cpp) | 486 | not-in-compile-commands | Pose::Skin @ 396 (90) | 0 / 0 / 0 | retain-until-evidence + targeted contract review (JSON) |
| [src/smLib3d/src/Schema.h](../../src/smLib3d/src/Schema.h) | 191 | header-not-translation-unit | Fields @ 59 (16) | 0 / 0 / 0 | contract-header |
| [src/smLib3d/third_party/cgltf/cgltf.h](../../src/smLib3d/third_party/cgltf/cgltf.h) | 7175 | header-not-translation-unit | cgltf_free @ 1846 (285) | 0 / 0 / 1 | contract-header |
| [src/smLib3d/third_party/stb/stb_image.h](../../src/smLib3d/third_party/stb/stb_image.h) | 7988 | header-not-translation-unit | stbi__tga_load @ 5871 (204) | 0 / 129 / 2 | contract-header |
| [src/smLib3d/third_party/stb/stb_image_write.h](../../src/smLib3d/third_party/stb/stb_image_write.h) | 1724 | header-not-translation-unit | stbi_write_jpg_core @ 1398 (208) | 0 / 0 / 2 | contract-header |
