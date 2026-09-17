#include "presentation/ui/text/TextMessage.h"

#include "Language/language.h"

#ifdef	_LANGUAGE_KOREAN
//////////////////// 한국어 - 기본 ////////////////////////////
#include "Language/Korean/k_TextMessage.h"
#include "Language/Korean/k_QuestMsg.h"
#endif

#ifdef	_LANGUAGE_CHINESE
//중국어
#include "Language/Chinese/C_TextMessage.h"
#include "Language/Chinese/C_QuestMsg.h"
#endif

#ifdef	_LANGUAGE_JAPANESE
//일본어
#include "Language/Japanese/J_TextMessage.h"
#include "Language/Japanese/j_QuestMsg.h"
#endif

#ifdef	_LANGUAGE_TAIWAN
//자유중국
#include "Language/taiwan/T_TextMessage.h"
#include "Language/Taiwan/T_QuestMsg.h"
#endif

#ifdef	_LANGUAGE_ENGLISH
//영국어
#include "Language/English/e_TextMessage.h"
#include "Language/English/e_QuestMsg.h"
#endif

#ifdef	_LANGUAGE_THAI
//태국어
#include "Language/thai/th_TextMessage.h"
#include "Language/thai/th_QuestMsg.h"
#endif

//베트남어
#ifdef _LANGUAGE_VEITNAM
#include "Language/veitnam/v_TextMessage.h"
#include "Language/veitnam/v_QuestMsg.h"
#endif

//브라질어
#ifdef _LANGUAGE_BRAZIL
#include "Language/Brazil/b_TextMessage.h"
#include "Language/Brazil/b_QuestMsg.h"
#endif

//아르헨티나어
#ifdef _LANGUAGE_ARGENTINA
#include "Language/Argentina/a_TextMessage.h"
#include "Language/Argentina/a_QuestMsg.h"
#endif