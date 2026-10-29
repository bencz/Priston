#ifndef _HO_NEW_EFFECT_FUNCTION_H_
#define _HO_NEW_EFFECT_FUNCTION_H_

#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "network/transport/smwsock.h"
#include "game/actors/character.h"

void SkillMetalionImpulsionHit(smCHAR **pChar, int charCount);
void SkillMetalionCompulsion(smCHAR *pChar);
void SkillMetalionSphere(smCHAR *pChar, float time, float attackTime);
void SkillMetalionSphereDefence(POINT3D *curPos, POINT3D *desPos, bool flag = true);
void SkillMetalionGolem(smCHAR *pChar);

void SkillWarriorDestroyerBlade(smCHAR *pChar, float time);
void SkillWarriorDestroyerHit(POINT3D *pos);
void SkillWarriorBetserker(smCHAR *pChar, float time);
void SkillWarriorCycloneStrikeBlade(smCHAR *pChar, float time);
void SkillWeaponTrail(smCHAR *pChar, float time, const char *texture);
void SkillFighterBloodyBerserker(smCHAR *pChar, float time);
void SkillMechanicianHyperSonic(smCHAR *pChar);

void SkillLancelotAssassinEye(smCHAR *pChar, float time);
void SkillLancelotChargingStrike(smCHAR *pChar);
void SkillLancelotVague(smCHAR *pChar);

void SkillSagittarionPhoneixShot(smCHAR *pChar, POINT3D *curPos, POINT3D *desPos);
void SkillSagittarionForceOfNature1(smCHAR *pChar, float time); //시전까지 나오는거
void SkillSagittarionForceOfNature2(smCHAR *pChar, float time); //시전안나오고 유지 이펙트만 나오는거

void SkillSaintDivinePiercing(smCHAR *pChar);
void SkillSaintGodBless(smCHAR *pChar, float time);
void SkillSwordOfUstice(smCHAR *pChar);

void SkillValhallaHallOfValhalla1(smCHAR *pChar);
void SkillValhallaXRage(POINT3D *curPos, POINT3D *desPos);
void SkillFrostJavelin(POINT3D *curPos, POINT3D *desPos);
void SkillForstJavelinAttach(smCHAR *pChar, float time);
void SkillVengeance(POINT3D *curPos, POINT3D *desPos);

void SkillCelestialGlacialSpike(smCHAR *pChar);
void SkillCelestialRegnerationField(smCHAR *pChar, float time);
void SkillCelestialMusPel(smCHAR* pChar, float time, float attackTime);
void SkillCelestialRamiel(smCHAR* pChar, float time, float attackTime);
// The Shaman's Migal or Midranda following its owner for `time` seconds; one per owner and skill.
void SkillShamanCompanion(smCHAR* pChar, float time, int code);
void CelestialChainLighting(smCHAR **pChar, int count);
void SkillArchMageMeteo(POINT3D *desPos);
void SkillArchMageFireElementalHand(smCHAR *pChar);
void SkillArchMageFireElementalShot(POINT3D *curPos, POINT3D *desPos);

BOOL GetAssaCodeEffect(smCHAR *pChar, int code);

// 박철호
void Valento_PowerUp(smCHAR *pChar);
void Valento_Justice(smCHAR *pChar);

void ParkIncubusSummonerSkill(smCHAR *pChar);
void DevilBird_Skill(smCHAR *pChar);
#endif