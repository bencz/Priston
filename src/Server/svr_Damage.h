//공격 수신 받음
int rsRecvAttackData_Old( rsPLAYINFO *lpPlayInfo , TRANS_ATTACKDATA *lpTransAttackData , smCHAR *lpTargetChar , int Type );
//공격 범위형 수신
int rsRecvRangeAttackData_Old( rsPLAYINFO *lpPlayInfo , TRANS_SKIL_ATTACKDATA *lpTransSkilAttackData , int Type );
//공격 범위형 유저 수신
int rsRecvRangeAttackUserData_Old( rsPLAYINFO *lpPlayInfo , TRANS_SKIL_ATTACKDATA *lpTransSkilAttackData );


//공격 수신 받음
int rsRecvAttackData( rsPLAYINFO *lpPlayInfo , TRANS_ATTACKDATA2 *lpTransAttackData );
//범위공격 수신 받음
int rsRecvRangeAttackData( rsPLAYINFO *lpPlayInfo , TRANS_SKIL_ATTACKDATA2 *lpTransRangeAttackData );;

//범위 공격 첵크섬
DWORD	dm_GetRangeDamgeChkSum( TRANS_SKIL_ATTACKDATA2 *lpTransSkilAttackData2 );
//범위 공격 첵크섬
DWORD	dm_GetDamgeChkSum( TRANS_ATTACKDATA2 *lpTransAttackData2 );
//코맨드 첵크섬
DWORD	dm_GetCommandChkSum( smTRANS_COMMAND *lpTransCommand , DWORD dwObjectSerial );

//레벨로 정상적인 스킬 코드인지 검사
int rsCheckSkillLevel( rsPLAYINFO *lpPlayInfo , DWORD dwSkillCode );
// Applies a skill to a single-target or an area attack; FALSE rejects the packet.
int rsSetSkillAttack( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , TRANS_ATTACKDATA *lpTransAttackData , TRANS_ATTACKDATA2 *lpTransAttackData2 );
int rsSetSkillRangeAttack( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , TRANS_ATTACKDATA *lpTransAttackData , TRANS_SKIL_ATTACKDATA *lpTransSkillAttackData , TRANS_SKIL_ATTACKDATA2 *lpTransRangeAttack );
int rsSetSkillPlus( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , TRANS_ATTACKDATA *lpTransAttackData , TRANS_ATTACKDATA2 *lpTransAttackData2 );
// The percent chance that the player's hit on the monster is critical.
int GetCritical( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , int Critical_Hit );
// A player an area attack names is hit only inside the attack's squared radius dAttackSize (world units).
int rsUserInAttackArea( int dx,int dy,int dz , rsPLAYINFO *lpTarget , int dAttackSize );

// Next-hit damage bonus and monster sight change (%) of an active Vanish or Blind.
int StealthDamagePercent( rsPLAYINFO *lpPlayInfo );
int StealthSightPercent( rsPLAYINFO *lpPlayInfo );
// Whether an Advent Migal or Advent Midranda is active on the player.
bool rsHasShamanCompanion( rsPLAYINFO *lpPlayInfo );
// Drains and holds of a skill hit that reached the monster; lifeBefore is its life before the hit.
void rsSkillHitEffect( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , DWORD skillCode , int lifeBefore );
// Extra evasion of a timed buff (Vague, Alas): tells the player and returns true when the attack
// is evaded; clears the buff once it has expired.
bool rsBuffEvades( rsPLAYINFO *lpPlayInfo , DWORD &time , DWORD &param , const int *percent , DWORD play , DWORD attacker , const char *attackerName );
// Weakens a monster's attacks by `percent` for `seconds`, shortened by its bionic resistance (Holy Mind, Wisp).
void ApplyHolyMind( smCHAR *lpChar , int percent , int seconds );
// Job tier (1-4) of a skill play byte whose class lists its tiers (the Martial Artist), 0 for the low-nibble rule.
int ClassSkillTier( DWORD play );
// Curse Lazy (Shaman) on a monster: wakes it from a stun and slows it for its time (point 0-9), and its play data
// shows the curse to the clients for as long.
void rsApplyCurseLazy( smCHAR *lpChar , int point );
// The level the player learned of their class's skill with this play byte (the highest of two skills sharing it);
// -1 when no skill of their class plays it.
int rsLearnedSkillPoint( const rsPLAYINFO *lpPlayInfo , DWORD play );
// A skill code from a client (play | level<<8 | param<<12) with the level no higher than the player learned; 0 when
// the skill is not learned. Plays of no skill of the player's class (pets, items) and Mourning of Pray, which party
// members repeat with the caster's level, keep theirs.
DWORD rsLearnedSkillCode( const rsPLAYINFO *lpPlayInfo , DWORD skillCode );
// War Cry (Martial Artist) on a monster: attack damage down, critical chance of its attackers up, for its time.
void rsApplyWarCry( smCHAR *lpChar , int point );
// Restores a monster whose War Cry ran out.
void rsUpdateWarCry( smCHAR *lpChar );
// A timed flat-absorption buff (Rain Maker, Nerves of Steel) takes its amount off an incoming hit; false when no
// damage is left. An expired buff is cleared.
bool rsAbsorbByBuff( DWORD &time , DWORD &param , const int *absorb , int &power );
// Damage roll of a Shaman spell from the caster's level, Spirit and (capped) weapon damage.
int SpellPower( rsPLAYINFO *lpPlayInfo , const SPELL_DAMAGE &spell , int spirit , const short weapon[2] );


//데미지 데이타 오류를 군서버 로그에 기록
int rsRecordDamageError( rsPLAYINFO *lpPlayInfo , smTRANS_COMMAND *lpTransCommand );
// Ends the Talaria buffs whose time is over and tells their players.
void rsUpdateTalaria();
// Gives back what Vis Tenus took from a monster when its time is over.
void rsUpdateVisTenus( smCHAR *lpChar );
// Spirit Elemental and Third Anima raise a spell's base damage bounds while they run.
void rsSpellBoost( rsPLAYINFO *lpPlayInfo , int &min , int &max );
