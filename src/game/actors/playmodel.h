#pragma once
#include "game/items/ItemConstants.h"
#include "game/skills/SkillSlots.h"
// Catalog storage is defined once in ActorModelCatalog.cpp.

#define	FACE_MODEL_MAX		7	//All full-time [0], the first full-time (1), the second full-time [2], the third full-time [3], two eolkeun version [4], [5] // bakjaewon - Add 2010 World events (soccer ball portion [6]) seven kinds
#define	HEAREPOTION_MAX		13	//Hair Potion maximum tint <Tint Hair Potion 060 809 seonggeun Modify>
// The face row of a job tier: tiers 1-4 have their own rows; tier 5 keeps tier 4's (the ePT client's
// tier-5 heads are not mapped yet).
inline int JobTierFaceRow( int changeJob )
{
	return changeJob<0 ? 0 : changeJob>CHANGE_JOB_MAX-1 ? CHANGE_JOB_MAX-1 : changeJob;
}
// Direct encoded item ordinal; sinNN intentionally contains a reserved gap.
#define	ARMOR_FILE_MAX		((sin58 >> 8) + 1)

extern char *szArmorDirectory;
extern char *szModel_FighterFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_MechFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_ArcherFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_PikeFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_KnightFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_AtalantaFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_PristessFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_MagicanFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_AssassinFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_ShamanFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];
extern char *szModel_MartialFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX];

typedef char *JobFaceTable[FACE_MODEL_MAX][HEAREPOTION_MAX];
JobFaceTable *GetJobFaceTable( int jobCode );
extern char *szArmorNumFile[][ARMOR_FILE_MAX];
extern char *szArmorNumFile_Comic[][ARMOR_FILE_MAX];
