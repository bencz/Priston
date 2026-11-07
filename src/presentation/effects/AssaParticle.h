/*----------------------------------------------------------------------------*
*	파일명 :  AssaParticle
*	하는일 :  이펙트 
*	작성일 :  최종업데이트 2002년 12월
*	적성자 :  홍호동
*-----------------------------------------------------------------------------*/	

#ifndef _ASSA_PARTICLE_
#define _ASSA_PARTICLE_

#include <initializer_list>
#include <optional>

#include "presentation/effects/ActorRef.h"

#define ASSA_SHOT_LASER		100
#define ASSA_SHOT_SPARK		120
#define ASSA_SHOT_WATER		130
#define ASSA_SHOT_FIRE		140
#define ASSA_SHOT_ICE		150
#define ASSA_SHOT_BIGFIRE1	160
#define ASSA_SHOT_SPARK1    170

//박철호
#define ASSA_SHOT_LASER2	180
#define ASSA_SHOT_LASER3	190
#define ASSA_SHOT_PARKSPARK		200
#define ASSA_SHOT_RAY3			210
#define ASSA_SHOT_JUDGEMENT		220
// Grangium's spark (ePT 0x597429): the homing spark without a burst on arrival.
#define ASSA_SHOT_SPARK2		230

// The beam shots: a ray texture swept from the start to the destination.
constexpr bool AssaRayShot(int type)
{
	return type == ASSA_SHOT_LASER || type == ASSA_SHOT_LASER2 || type == ASSA_SHOT_LASER3 || type == ASSA_SHOT_RAY3 ||
		type == ASSA_SHOT_JUDGEMENT;
}

/*----------------------------------------------------------------------------*
*						  ASSAEFFECT 메인 클래스
* 파티클 관련 클래스...(직선으로 날라가는 이펙트)
* Laser:
* Spark:
*-----------------------------------------------------------------------------*/
class cASSAPARTSHOT : public cASSAEFFECT
{
public:
	cASSAPARTSHOT();
	~cASSAPARTSHOT();
	
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	void Start(POINT3D *pCurPosi, POINT3D *pDestPosi, int type);
	void Start(POINT3D *pCurPosi, POINT3D *pDestPosi, cASSAEFFECT *pEffect,int type = ASSA_SHOT_WATER);
	void Start(smCHAR *pChar, POINT3D *pDestPosi, int type);
	void SetChainLighting(smCHAR **pCharList, int count);
public:
	
	int		WidthStep;   //레이저 쏘기의 넓이..
	int		State;		 //작업용 상태...
	int		EffectType;		 //파티클 Type...
	int		TimeCount;   //이벤트 시간 체크용..
	
	cASSAEFFECT  *Effect; //이펙트의 정보를 알고 있어야 할경우..
	int			 PartNum;
	Priston::Render::Float3	Velocity;


	POINT3D     LocalPos;   //Local위치..
	POINT3D   LocalAngle; //현재월드상에서 쓰는 각도..
	POINT3D    DestAngle;  //목적 방향으로 전체적으로 돌릴때 쓰는 각도..
	POINT3D    ShootingAngle;

	bool	ChainLightingFlag;
	smCHAR *CharList[20];
	int		CharCount;
};


//전기용..(튀기는거)
class cASSAPARTSPARK : public cASSAEFFECT
{
public:
	cASSAPARTSPARK();
	~cASSAPARTSPARK();

	void Main();
	void Start(POINT3D *pCurPosi);
	void Start(POINT3D *pCurPosi, char *fileName);

	void Draw(POINT3D *pPosi, POINT3D *pAngle);

public:
	Priston::Render::Float3 Velocity;
};

struct WEAPON_PART_POS
{
	POINT3D pos[4];
	int		posCount;
};

#define	ENCHANT_WEAPON					80
#define ENCHANT_WEAPON_FIRE				100
#define ENCHANT_WEAPON_ICE				200
#define ENCHANT_WEAPON_LIGHT			300
#define ENCHANT_MEMBER_JIN				400
#define IMPULSION_LIGHT                 500

#define HOLY_ACTION						700
#define DRASTIC_ACTION					750
#define HOLY_VALOR_JANG					800
#define HOLY_VALOR_MEMBER				900
#define DRASTIC_SPIRIT_JANG				1000
#define DRASTIC_SPIRIT_MEMBER			1100
#define WINDY_ACTION					1200
#define HOLY_MIND_ATTACK				1300

#define STOP_PART_FLAG					1399
#define AGING_BODY						1400
#define FURY_EYE1						1401
#define CLAN_MONSTER_PART1				1402
#define PIGON_HAND_FIRE					1403
#define CLASS_UP_PART1					1404
#define IRON_MONSTER_CHAINGOLEM1		1405

#define IRON_MONSTER_RUNIC_GUARDIAN_HAND1 1406
#define SHELLTOM_WEAPON					  1407

// 박철호 추가 //
#define ICE_MONSTER_CHAOSKARA_STAFF		1408
#define ICE_MONSTER_VALENTO_BODY		1409
#define MONSTER_SPIDERTROOPER			1410
#define EFFECT_FIRECRACKER				1411
#define MONSTER_KELVEZU_CIRCLE			1412
#define NATURE_SNOW						1413

/////////////////

//캐릭터를 따라 다니는 이펙트들..
class cASSAChar : public cASSAEFFECT
{
public:
	cASSAChar();
	~cASSAChar();

	void Main();
	void Start(smCHAR *pChar, int code, int maxTime = 0, float delay = 0.f);
	void StopEffect();

	int			PartNum;
	int			PartNumExt1;
	
	int			EnchantPartNum[3];
	DWORD       ItemCode;
	bool        MyCharacterFlag;
	DWORD		Serial = 0;

	int			State;//상태용..

	int			EffectType;
	bool        FadeStopFlag;

	BOOL        FlagShow;
};


//캐릭터 아이템 유지 이펙트들..
class cASSAItem : public cASSAEFFECT
{
public:
	cASSAItem();
	~cASSAItem();

	void Main();
	void Start(smCHAR *character, int code);
	int  PartNum;
	void StopEffect();
	bool        MyCharacterFlag;
	BOOL        FlagShow;
	int			EffectType;

};



//캐릭터의 틀정 메시를 따라가는 파티클
//상태 종료 조건: 캐릭터가 죽었을 경우에 없어지고 계속 따라다니는 파티클
//화면 렌더 상태: 캐릭터가 안보일경우 화면에 렌더를 하지 않는다.
//현재 파티클은 캐릭터를 계속 따라간다.
class cAssaTraceCharMeshParticle : public cASSAEFFECT
{
public:
	cAssaTraceCharMeshParticle();
	~cAssaTraceCharMeshParticle();

	void Main();
	void Start(smCHAR *character, char *meshName, char *particleName, bool attachFlag = true, int liveTime = -1);
	void SetPosLength(int length)
	{
		Length = length;	//위치 보정용..
	}
	
	void SetScale(float scale)
	{
		Scale = scale;
	}
	
	
private:
	void End();

	ActorRef	Actor;
	BOOL		FlagShow;
	int			PartNum;
	smLib3d::Index SearchObj{smLib3d::NoIndex};

	bool		AttachFlag;

	int			Length;
	float		Scale;

	int			LiveTime;
	int			TimeCount;
	
};


//특정 지점으로 날라가는 오브젝트에 따라가는 파티클
//에니가 되는 특정 메시를 파티클이 쫒아 가다가 destPos 위치 근처에 가면 없어지는 파티클..
class cAssaTraceMeshDestParticle : public cASSAEFFECT
{
public:
	cAssaTraceMeshDestParticle();
	~cAssaTraceMeshDestParticle();

	void Main();
	void Draw(POINT3D *pPosi, POINT3D *pAngle);
	void Start(std::shared_ptr<const HoEffectResMesh> mesh, char *meshName, POINT3D *curPos, POINT3D *destPos, char *particleName);

	void SetRenderMesh(BOOL flag)
	{
		MeshRenderFlag = flag;
	}

private:
	int	PartNum;
	smLib3d::Index SearchObj{smLib3d::NoIndex};
	int CurFrame;

	POINT3D LocalPos;

	BOOL	MeshRenderFlag;
};


// A trail between two points of an actor, drawn over its last 32 animation samples, 30 frames apart. It ends
// when the actor closes or its slot holds another actor.
class AssaCharacterTrail : public cASSAEFFECT
{
public:
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	void SetDelay(int startDelay)
	{
		StartDelay = startDelay;
	}

protected:
	static constexpr int Samples = 32;

	bool StartTrail(smCHAR *character, int liveTime, const char *texture);
	// The trail's two points at an animation frame, in world fixed-point units.
	virtual bool Sample(smCHAR &actor, DWORD frame, const POINT3D &angle, smVERTEX &first, smVERTEX &second) = 0;

	ActorRef			Actor;
	std::optional<int>	Alpha;		// the tint alpha while the trail draws; none keeps the current one

private:
	int			LiveTime = 0;
	int			TimeCount = 0;
	int			StartDelay = 0;
	smVERTEX	Vertices[Samples * 2]{};
	smFACE		Faces[Samples * 2]{};
	smTEXLINK	TexLinks[Samples * 2]{};
};

// A blur between two nodes of an actor's body (monster and NPC weapon swings).
class cAssaMotionBlur : public AssaCharacterTrail
{
public:
	void Start(smCHAR *character, char *meshName1, char *meshName2, int liveTime = 140);
	void SetAlpha(int alpha)
	{
		Alpha = alpha;
	}
	void SetScale(float scale)
	{
		Scale = scale;
	}

private:
	bool Sample(smCHAR &actor, DWORD frame, const POINT3D &angle, smVERTEX &first, smVERTEX &second) override;

	smLib3d::Index SearchObj1{smLib3d::NoIndex};
	smLib3d::Index SearchObj2{smLib3d::NoIndex};
	float		Scale = 1.f;
};

//특정 2지점의 페이스 에니메이션
class cAssaTwoPointAni : public cASSAFACE
{
public:
	cAssaTwoPointAni();
	~cAssaTwoPointAni();

	void Main();
	//void Draw(POINT3D *pPosi, POINT3D *pAngle);

	void Start(smCHAR *character, char *meshName1, char *meshName2);

	smLib3d::Index SearchObj1{smLib3d::NoIndex};
	smLib3d::Index SearchObj2{smLib3d::NoIndex};
	BOOL		MyCharacterFlag;

	int			LiveTime;
	int			TimeCount;

	int			StartDelay;
};

//Fighter 3차 스킬
class AssaSkill3Concentration : public cASSAEFFECT
{
public:
	AssaSkill3Concentration();
	~AssaSkill3Concentration();
	void Start(smCHAR* character, int liveCount);
	void Main();
private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
};


class AssaSkill3SwiftAxe : public cASSAEFFECT
{
public:
	AssaSkill3SwiftAxe();
	~AssaSkill3SwiftAxe();
	void Start(smCHAR* character, int liveCount);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
	//int			LiveCount;
};

// The blade of the weapon in the actor's right hand.
class AssaSkillWeaponMotionBlur : public AssaCharacterTrail
{
public:
	void Start(smCHAR *character, int liveTime = 140, const char *texture = "ft3_boneCrash.bmp");

private:
	bool Sample(smCHAR &actor, DWORD frame, const POINT3D &angle, smVERTEX &first, smVERTEX &second) override;
};



//Archer 3차 스킬
class AssaSkill3BombShotExplision : public cASSAEFFECT
{
public:
	AssaSkill3BombShotExplision();
	~AssaSkill3BombShotExplision();
	void Start(POINT3D *pPosi, Priston::Render::Float3 *Velocity, Priston::Render::Float3 *Gravity);
	void Start(POINT3D *pPosi, Priston::Render::Float3 *Velocity, Priston::Render::Float3 *Gravity, char *particleName);

	void Main();

private:

	Priston::Render::Float3   Pos;
	Priston::Render::Float3	Velocity;
	Priston::Render::Float3   Gravity;
	
	int			ParticleID;
};

enum
{
	ELEMENTAL_FIRE = 0,
	ELEMENTAL_LIGHTING
};

class AssaSkill3ElementalShot : public cASSAEFFECT
{
public:
	AssaSkill3ElementalShot();
	~AssaSkill3ElementalShot();
	
	
	void Start(POINT3D* pCur, POINT3D* pDest, int type);
	void Main();

private:
	//Priston::Render::Float3	Velocity;
	int			ParticleID;
	POINT3D		ShootingAngle;
	int			Type;

};

// A particle script homing on a character; another script and a sound mark where it lands.
class AssaSkillParticleShot : public cASSAEFFECT
{
public:
	// carried: a second script that flies with the first (Piercing Ice, ePT 0x542924).
	void Start(POINT3D* pCur, smCHAR* target, const char* flight, const char* hit, DWORD hitSound, int yaw,
		const char* carried = nullptr);
	void Main();

private:
	int			Particles[2] = {-1, -1};
	smCHAR*		Target = nullptr;
	DWORD		TargetSerial = 0;
	const char*	HitParticle = nullptr;
	DWORD		HitSound = 0;
	float		Velocity[3] = {};
};

// A particle script carried along a straight line: each tick it moves by its velocity and its drift, for 200 ticks
// or until the script ends (ePT 0x536f3d).
class AssaMovingParticle : public cASSAEFFECT
{
public:
	AssaMovingParticle() = default;
	~AssaMovingParticle();
	AssaMovingParticle(const AssaMovingParticle &) = delete;
	AssaMovingParticle &operator=(const AssaMovingParticle &) = delete;

	void Start(const POINT3D &position, Priston::Render::Float3 velocity, Priston::Render::Float3 drift,
		const char *name);
	void Main();

private:
	int			Particle = -1;
	Priston::Render::Float3 Position{};
	Priston::Render::Float3 Velocity{};
	Priston::Render::Float3 Drift{};
};

// The sway of two points about a held weapon's blade: the radius swings between its bounds by a step per tick
// while the angle turns.
struct WeaponOrbitMotion
{
	int Radius;
	int MinRadius;
	int MaxRadius;
	int RadiusStep;
	int Turn;
	int Angle = 0;
	bool Widening = false;

	void Advance();
};

enum class WeaponOrbitHold { Held, OffHand, Unarmed };

// The two points the class-up glow and Hyper Sonic orbit along the held weapon (ePT 0x540b48): the blade's point by
// weapon kind, tilted for a two-handed hold, then the motion's radius to either side turned by its angle, carried by
// the hand's world matrix. An empty hand, or an off-hand weapon other than a bow, gives no points.
WeaponOrbitHold WeaponOrbitPoints(const smCHAR &actor, const WeaponOrbitMotion &motion, POINT3D (&points)[2]);

// Where an aura's particles sit: the actor's feet (the ePT aura, 0x54382d), or a bone, as the ePT tier-5 hand and
// weapon objects (0x543383 Final Spear, 0x541172 Evade Shot, 0x542110 Holy Benedic, 0x541e52 Crescent Moon). On a
// bone the first script follows by position and the others are attached to it.
enum class AuraAnchor { Feet, Weapon, LeftHand };

// An aura lasts its seconds plus the fade.
constexpr int AuraTicks(int seconds) { return (seconds + 2) * 70; }

// A skill's particle scripts on its actor. They fade over the last two seconds, or as soon as the actor closes, dies
// or stands in a village (ePT 0x5439c5), follow the actor and hide with it. Casting the same skill again on the same
// actor extends it instead of stacking.
class AssaSkillParticleAura : public cASSAEFFECT
{
public:
	static constexpr int MaxParticles = 4;
	static constexpr int FadeTicks = 140;

	AssaSkillParticleAura();
	~AssaSkillParticleAura();
	AssaSkillParticleAura(const AssaSkillParticleAura &) = delete;
	AssaSkillParticleAura &operator=(const AssaSkillParticleAura &) = delete;

	void Start(std::initializer_list<const char*> names, smCHAR* character, int ticks, DWORD code,
		AuraAnchor anchor = AuraAnchor::Feet);
	void Extend(int ticks);
	void Main();

	// The running aura of a skill on an actor, if any.
	static AssaSkillParticleAura* Find(const smCHAR* character, DWORD code);

private:
	void StartParticles();
	void EndParticles();
	void StopParticles();
	bool Attached(int particle) const { return Anchor != AuraAnchor::Feet && particle > 0; }
	POINT3D AnchorPosition(smCHAR& actor);

	ActorRef	Actor;
	AuraAnchor	Anchor = AuraAnchor::Feet;
	const char*	Names[MaxParticles]{};
	int			Particles[MaxParticles]{-1, -1, -1, -1};
	bool		Ending = false;		// the particles were told to fade (their scripts can live for minutes)
};

// Hyper Sonic's glow: two pairs of scripts orbit the held weapon for the buff's time with a faster, wider sway than
// the class-up glow (ePT 0x5409e6). It ends at once when the weapon leaves the hand or the actor dies, closes or
// enters a village, and with the buff.
class AssaSkillWeaponOrbit : public cASSAEFFECT
{
public:
	AssaSkillWeaponOrbit() = default;
	~AssaSkillWeaponOrbit();
	AssaSkillWeaponOrbit(const AssaSkillWeaponOrbit &) = delete;
	AssaSkillWeaponOrbit &operator=(const AssaSkillWeaponOrbit &) = delete;

	void Start(const char *first, const char *second, smCHAR *character, int ticks, DWORD code);
	void Main();

private:
	void End();

	ActorRef	Actor;
	int			Particles[4]{-1, -1, -1, -1};
	WeaponOrbitMotion Motion{1500, 500, 2000, 5, 140};
};

class AssaSkill3BombShot : public cASSAEFFECT
{
public:
	AssaSkill3BombShot();
	~AssaSkill3BombShot();

		
	void Draw(POINT3D *pPosi , POINT3D *pAngle);	
	void Start(POINT3D* pCur, POINT3D* pDest);
	void Main();

private:
	int			ParticleID;
	POINT3D     ShootingAngle;
};

class AssaSkill3Perforation : public cASSAEFFECT
{
public:
	AssaSkill3Perforation();
	~AssaSkill3Perforation();

	void Start(POINT3D* pCur, POINT3D* pDest);
	void Draw(POINT3D *pPosi , POINT3D *pAngle);

	void Main();
private:
	Priston::Render::Float3	Velocity;
	POINT3D		ShootingAngle;
	int			State;
	int			ParticleID;

	int			State1TimeCount;
};


//Mechanic 3차 스킬
class AssaSkill3MetalArmor : public cASSAEFFECT
{
public:
	AssaSkill3MetalArmor();
	~AssaSkill3MetalArmor();
	void Start(smCHAR* character, int liveCount);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;

	int			CurrentFrame;
	
	BOOL		EndFlag;
	int			MeshBlendStep;
};

class AssaSkill3SparkShield : public cASSAEFFECT
{
public:
	AssaSkill3SparkShield();
	~AssaSkill3SparkShield();

	void Start(smCHAR* character,int liveCount);
	void Main();
private:
	int		ParticleID;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;
	smLib3d::Index SearchObj{smLib3d::NoIndex};
};



class AssaSkill3Vanish : public cASSAEFFECT
{
public:
	AssaSkill3Vanish();
	~AssaSkill3Vanish();
	void Start(smCHAR* character);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
};


//PikeMan 3차 스킬



//Magician 3차 스킬
class AssaSkill3EnergyShield : public cASSAEFFECT
{
public:
	AssaSkill3EnergyShield();
	~AssaSkill3EnergyShield();

	void Start(smCHAR* character,int liveCount);
	void Main();
	void Draw(POINT3D *pPosi, POINT3D *pAngle);
private:
	int		ParticleID;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;

	int		CurrentFrame;
	int		MeshBlendStep;
};

class AssaSkill3EnergyShieldDefence : public cASSAEFFECT
{
public:
	AssaSkill3EnergyShieldDefence();
	~AssaSkill3EnergyShieldDefence();

	void Start(smCHAR* character);
	void Main();
private:
	int		ParticleID;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;
};


class AssaSkill3SpiritElemental : public cASSAEFFECT
{
public:
	AssaSkill3SpiritElemental();
	~AssaSkill3SpiritElemental();
	void Start(smCHAR* character, int liveCount);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);


private:
	int			ParticleID;

	int			MaxFrame;
	int			CurrentFrame;
	smLib3d::Index ObjBip{smLib3d::NoIndex};
	
	
	
	int		ParticleIDExt1;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;
};

enum
{
	DANCING_MAINTAIN = 1,		//유지 상태
	DANCING_ATTACK_START1,	    //공격 명령이 들어 왔을 경우.
	DANCING_ATTACK_START2,      //공격 위치에 칼이 위치 했을 경우.
	DANCING_ATTACK_PROCESS,	    //공격 상태
	DANCING_ATTACK_HIT,         //공격 타격	
	DANCING_RETURN			    //리턴 상태
};

class AssaSkill3DancingSword : public cASSAEFFECT
{
public:
	AssaSkill3DancingSword();
	~AssaSkill3DancingSword();
	void Start(smCHAR* character, int type,int liveCount, int level);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);

private:
    void CaptureEmitterPosition(int emitter, const POINT3D &origin);
    smLib3d::Index ObjBip[4]{smLib3d::NoIndex, smLib3d::NoIndex, smLib3d::NoIndex, smLib3d::NoIndex};
    POINT3D EmitterPositions[4]{};
	int			ParticleID1;
	int			ParticleID2;
	int			ParticleID3;
	int			ParticleID4;


	BOOL		MyCharacterFlag;
	int			CurrentFrame;

	int			State;

	POINT3D		AttackDest;
	POINT3D		AttackLocalPosi;
	POINT3D		AttackAngle;

	float		DetectionLength;


	int			Type;
	BOOL        EndFlag;

	int			AttackTime;	//공격할 타임 스템프
	smCHAR		*AttackMonster;

	int			FrameSpeed;
	BOOL		FrameSpeedFlag;
};



//Night 3차 스킬
class AssaSkill3DivineInhalation : public cASSAEFFECT
{
public:
	AssaSkill3DivineInhalation();
	~AssaSkill3DivineInhalation();

	void Start(smCHAR* character,int liveCount);
	void Main();
private:
	int		ParticleID;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;
	smLib3d::Index SearchObj{smLib3d::NoIndex};
};



class AssaSkill3HolyIncantationShot : public cASSAEFFECT
{
public:
	AssaSkill3HolyIncantationShot();
	~AssaSkill3HolyIncantationShot();
	
	
	void Start(smCHAR *character);
	void Main();

private:
	int		ParticleID;
	BOOL	MyCharacterFlag;
};

//Night 유지 파티클
//몬스터 머리에 생기는 파티클
class AssaSkill3HolyIncantationPart : public cASSAEFFECT
{
public:
	AssaSkill3HolyIncantationPart();
	~AssaSkill3HolyIncantationPart();
	
	void Start(smCHAR* character, int liveCount);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
};



//Night 3차 스킬
class AssaSkill3HolyIncantationPartHand : public cASSAEFFECT
{
public:
	AssaSkill3HolyIncantationPartHand();
	~AssaSkill3HolyIncantationPartHand();

	void Start(smCHAR* character,int liveCount);
	void Main();
private:
	int		ParticleID;
	int		ParticleIDExt;
	BOOL	MyCharacterFlag;
	BOOL    EndFlag;
	smLib3d::Index SearchObj{smLib3d::NoIndex};
};

class AssaSkill3FlameBrandish : public cASSAEFFECT
{
public:
	AssaSkill3FlameBrandish();
	~AssaSkill3FlameBrandish();
	void Start(smCHAR* character);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);


private:
	int			ParticleID[7];
	
	int			MaxFrame;
	int			CurrentFrame;
	smLib3d::Index ObjBip[7];
};
	

//Priestess 스킬
class AssaSkill3VigorBall : public cASSAEFFECT
{
public:
	AssaSkill3VigorBall();
	~AssaSkill3VigorBall();

	void Start(POINT3D* pCur, smCHAR* destChar, Priston::Render::Float3* velocity, int delay);
	void Main();

private:
	int			ParticleID;
	int			ParticleIDExt1;
	Priston::Render::Float3	Velocity;
	smCHAR		*DestChar;
	Priston::Render::Float3   Pos;
};

class AssaSkill3ResurrectionShot : public cASSAEFFECT
{
public:
	AssaSkill3ResurrectionShot();
	~AssaSkill3ResurrectionShot();
	void Start(smCHAR* character, int delay);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);


private:
	int			ParticleID;
	int			ParticleIDExt1;

	int			MaxFrame{};
	int			CurrentFrame;

	smLib3d::Index ObjBip{smLib3d::NoIndex};
	int			Delay;			//딜레이 할시간..
	int			TimeCount;		//총 흐른 시간..
	
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
	int			MeshBlendStep{};
};

class AssaSkill3ResurrectionPart : public cASSAEFFECT
{
public:
	AssaSkill3ResurrectionPart();
	~AssaSkill3ResurrectionPart();
	
	void Start(smCHAR* character, int liveCount);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
};


class AssaSkill3Extinction : public cASSAEFFECT
{
public:
	AssaSkill3Extinction();
	~AssaSkill3Extinction();
	
	void Start(smCHAR* character);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
};


class AssaSkillVirtualLifeMember : public cASSAEFFECT
{
public:
	AssaSkillVirtualLifeMember();
	~AssaSkillVirtualLifeMember();
	void Start(smCHAR* character, int liveCount);
	void Main();
	


private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	
	BOOL		EndFlag;
};

//Atalanta
class AssaSkillTriumphOfValhallaPart : public cASSAEFFECT
{
public:
	AssaSkillTriumphOfValhallaPart();
	~AssaSkillTriumphOfValhallaPart();
	void Start(smCHAR* character, int liveCount);
	void StartHallOfValhalla(smCHAR* character, int liveCount);
	void Main();

private:
	int			ParticleID;
	int			ParticleIDExt;
	BOOL		MyCharacterFlag;

	smLib3d::Index ObjBip{smLib3d::NoIndex};
	smLib3d::Index ObjBipExt{smLib3d::NoIndex};
	BOOL		EndFlag;
};

class AssaSkillTriumphOfValhallaShot : public cASSAEFFECT
{
public:
	AssaSkillTriumphOfValhallaShot();
	~AssaSkillTriumphOfValhallaShot();

	void Start(smCHAR* curChar, smCHAR* destChar, Priston::Render::Float3* velocity, int liveCount);
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	void Main();

private:
	int			ParticleID;
	//int			ParticleIDExt1;
	Priston::Render::Float3	Velocity;
	smCHAR		*DestChar;
	Priston::Render::Float3   Pos;
	int			LiveCount;

	smLib3d::Index SearchObj{smLib3d::NoIndex};
};


class AssaSkill3LightingJavelin : public cASSAEFFECT
{
public:
	AssaSkill3LightingJavelin();
	~AssaSkill3LightingJavelin();

private:
	int			AnimationID[4];
	int			AniDelay;
	int			AniIndex;

	POINT3D		ShootingAngle;
	int			ParticleID;
	const char*	HitBurst = nullptr;

public:
	void StartShort(POINT3D *pCur, POINT3D *pDest);
	// hitBurst: the script of the sparks where it lands (Thunder Roop's arrow, ePT 0x595868).
	void Start(POINT3D* pCur, POINT3D* pDest, const char* hitBurst);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
};

class AssaSkill3StormJavelin : public cASSAEFFECT
{
public:
	AssaSkill3StormJavelin();
	~AssaSkill3StormJavelin();

private:
	int			TextureID[6];
	int			TextureIDExt1;		

	int			AniDelay;
	int			AniIndex;

	POINT3D		ShootingAngle;
	int			ParticleID;
	
public:
	void Start(POINT3D* pCur, POINT3D* pDest);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	int			BlendStep;


	POINT3D		ScalePosExt;
	Priston::Render::Float3   ScalePosExtStep;
};



class AssaSkill3SplitJavelin : public cASSAEFFECT
{
public:
	AssaSkill3SplitJavelin();
	~AssaSkill3SplitJavelin();

private:
	POINT3D		ShootingAngle;
	int			CurrentFrame;
	int			Delay;
	int			BlendStep;


public:
	void Start(POINT3D* pCur, POINT3D* pDest, int delay);
	void Main();
	void Draw(POINT3D* pPosi, POINT3D *pAngle);
};






//전업 무기 파티클
class AssaClassUpWeapon : public cASSAEFFECT
{
public:
	AssaClassUpWeapon();
	~AssaClassUpWeapon();

	void Start(smCHAR* character);
	void Main();
private:
	void End();

	int			ParticleIDGroup[4];
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
	WeaponOrbitMotion Motion{1500, 1000, 1600, 10, 70};
};


//Fighter 3차 스킬
class AssaNatureSnow : public cASSAEFFECT
{
public:
	AssaNatureSnow();
	~AssaNatureSnow();
	void Start();
	void Main();
	// Stops the flakes' source; the born flakes play out.
	void Stop();
private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
};


//Runic Guardian 이펙트
class AssaRunicGuardianShot : public cASSAEFFECT
{
public:
	AssaRunicGuardianShot();
	~AssaRunicGuardianShot();
	void Start(POINT3D *pCur, POINT3D *pDest);
	void Main();

private:
	int			ParticleID;
	POINT3D     ShootingAngle;
};

/*
//Runic Guardian 이펙트
class AssaRunicGuardianBossShot : public cASSAEFFECT
{
public:
	AssaRunicGuardianBossShot();
	~AssaRunicGuardianBossShot();

	//void Start(smCHAR* curChar, smCHAR* destChar, Priston::Render::Float3* velocity, int liveCount);
	void Start(POINT3D *pShotPos, POINT3D *pAttackPos, Priston::Render::Float3* velocity);//, int liveCount);
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	void Main();

private:
	int			ParticleID;
	
	Priston::Render::Float3	Velocity;
	int			LiveCount;
	
	Priston::Render::Float3	CurPos;
	Priston::Render::Float3   AttackPos;
};
*/
/*
class AssaRunicGuardinaBossSkill : public cASSAEFFECT
{
public:
	AssaRunicGuardianBossSkill();
	~AssaRunicGuardianBossSkill();

	void	Start(smCHAR* pChar);
	void    
	int		ParticleID;
};
*/

class AssaRunicGuardianBossSkill : public cASSAEFFECT
{
public:
	AssaRunicGuardianBossSkill();
	~AssaRunicGuardianBossSkill();
	void Start(smCHAR* character, int liveCount);
	void Main();

private:
	int			ParticleID;
	BOOL		MyCharacterFlag;
	BOOL		EndFlag;
	int			ShotBlendType;
};


class AssaRunicGuardianBossShot : public cASSAEFFECT
{
public:
	AssaRunicGuardianBossShot();
	~AssaRunicGuardianBossShot();
	
	void Start(POINT3D *pShotPos, POINT3D *pAttackPos, Priston::Render::Float3* velocity, int BlendType = SMMAT_BLEND_INVSHADOW);
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	void Main();
	
	void SetHitFlag(bool flag) { HitEffectFlag = flag; }
private:
	int			ParticleID;
	
	Priston::Render::Float3	Velocity;
	int			LiveCount;
	
	Priston::Render::Float3	CurPos;
	Priston::Render::Float3   AttackPos;
	bool		HitEffectFlag;
};

class AssaRunicGuardianBossHit : public cASSAEFFECT
{
public:
	AssaRunicGuardianBossHit();
	~AssaRunicGuardianBossHit();

	void Start(POINT3D* pCur, smCHAR* destChar, Priston::Render::Float3* velocity, int delay, smCHAR **charList = NULL, int charCount = 0);
	void Main();
    
private:
	int			ParticleID;
	int			ParticleIDExt1;
	Priston::Render::Float3	Velocity;
	smCHAR		*DestChar;
	Priston::Render::Float3   Pos;

	smCHAR      *CharList[100];
	int			CharCount;
    int			TempMyIndex;


};


class AssaSkyParticle : public cASSAEFFECT
{
public:
	AssaSkyParticle();
	~AssaSkyParticle();

	void Start(POINT3D* pCur, POINT3D* pDest, int delay = 0);
	void Main();
	void SetDelay(int delay);
private:
	int			ParticleID;
	Priston::Render::Float3   Pos;
    Priston::Render::Float3   Velocity;
	int			TimeCount;

	int			Delay;
	bool		ParticleSpawnFlag;
};


class AssaRunicGuardianLight : public cASSAEFFECT
{
public:
	AssaRunicGuardianLight();
	~AssaRunicGuardianLight();

private:
	int			AnimationID[3];
	int			AniDelay;
	int			AniIndex;
	
	int			ParticleID1 = -1;
	int         ParticleID2 = -1;

    smCHAR		*pCurChar;
	smCHAR      *pDestChar;

	bool		CurMyCharacterFlag;
	bool		DestMyCharacterFlag;

	smLib3d::Index ObjBip1{smLib3d::NoIndex};

	POINT3D     CurPos;
	POINT3D     DesPos;
    bool		StopFlag;

public:
	void Start(smCHAR* pCurChar, smCHAR* pDesChar, bool ObjectFlag = false, bool firstPartFlag = false, bool secondPartFlag = false);
	void Main();
	void Draw(POINT3D *pPosi , POINT3D *pAngle);
	bool GetCameraCoord(POINT3D &world);
	bool AddFace2DLine(POINT3D *curPos, POINT3D *desPos, int width, int matNum);
};


class AssaShelltomShot : public cASSAEFFECT
{
public:
	AssaShelltomShot();
	~AssaShelltomShot();

	void Start(POINT3D* pCur, POINT3D* pDest, int shellType = 0);
	void Draw(POINT3D *pPosi , POINT3D *pAngle);

	void Main();
private:
	int			ParticleID;
	POINT3D     ShootingAngle;
	int			m_ShellType;
	float VelocityY;
};


class AssaShelltomUpWeapon : public cASSAEFFECT
{
public:
	AssaShelltomUpWeapon();
	~AssaShelltomUpWeapon();

	void	Start(smCHAR *pCharacter, int timeCount);
	void	Main();
	
	BOOL	GetCameraCoord(POINT3D &world);
	BOOL	AddFace2DLine(POINT3D *curPos, POINT3D *desPos, int width, int matNum);
    
private:
	BOOL	MyCharacterFlag;
	BOOL	EndFlag;
	
	int		ZPos[2];
	int		ParticleID[2];
	int		TimeCount;

};

class AssaShelltomUpWeapon1 : public cASSAEFFECT
{
public:
	AssaShelltomUpWeapon1();
	~AssaShelltomUpWeapon1();

	void	Start(smCHAR *pCharacter, int timeCount);
	void	Main();
	void	Draw(POINT3D *pPosi , POINT3D *pAngle);

private:
	BOOL	MyCharacterFlag;
	BOOL	EndFlag;

	int		TimeCount;
	int		MaterialNum;
	
	POINT3D		LocalPos;	//회전이 시작될 Local의 위치
	int			LocalAngle;

	BOOL		LocalPosTransFlag;

};

#define	MAX_WEAPON_POS	10
class AssaShelltomUpWeapon2 : public cASSAEFFECT
{
public:
	AssaShelltomUpWeapon2();
	~AssaShelltomUpWeapon2();

	void	Start(smCHAR *pCharacter, int timeCount, int shellTomCode);
	void	Main();
	void	Draw(POINT3D *pPosi, POINT3D *pAngle);

private:
	BOOL	EndFlag;
	BOOL	MyCharacterFlag;
	//int		TimeCount;
	int		MaterialNum;
	
	int		Width;
	BOOL	ScaleFlag;
	int		ScaleWidth;

	int		WeaponPosCount;
	POINT3D	WeaponPos[MAX_WEAPON_POS];

	int			GlowWidth;
	int			GlowPosIndex;
	BOOL		GlowFlag;
	smFACE2D	GlowFace;
};


// 박철호
class ParkAssaChaosKaraMeteo : public cASSAEFFECT
{
public:
	ParkAssaChaosKaraMeteo();
	~ParkAssaChaosKaraMeteo();

	void Start(POINT3D* pCur, POINT3D* pDest, int delay = 0);
	void Main();
	void SetDelay(int delay);
private:
	int			ParticleID;
	Priston::Render::Float3   Pos;
    Priston::Render::Float3   Velocity;
	int			TimeCount;

	int			Delay;
	bool		ParticleSpawnFlag;
};

// 박철호	(리자드포크)
class ParkAssaLizardfolk : public cASSAEFFECT
{
public:
	ParkAssaLizardfolk();
	~ParkAssaLizardfolk();

private:
	POINT3D		ShootingAngle;
	int			CurrentFrame;
	int			Delay;
	int			BlendStep;


public:
	void Start(POINT3D* pCur, POINT3D* pDest, int delay);
	void Main();
	void Draw(POINT3D* pPosi, POINT3D *pAngle);
};

// 박철호  (메테오 범용적인거)
class AssaSkyMeteoParticle : public cASSAEFFECT
{
public:
	AssaSkyMeteoParticle();
	~AssaSkyMeteoParticle();

	void Start(POINT3D* pCur, POINT3D* pDest, int delay = 0, int nType = 0);
	void Main();
	void SetDelay(int delay);
private:
	int			ParticleID;
	Priston::Render::Float3   Pos;
    Priston::Render::Float3   Velocity;
	int			TimeCount;

	int			Delay;
	bool		ParticleSpawnFlag;
	int			nEffectType;
};

#endif


