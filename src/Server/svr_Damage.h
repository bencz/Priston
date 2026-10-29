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

// Next-hit damage bonus and monster sight change (%) of an active Vanish or Blind.
int StealthDamagePercent( rsPLAYINFO *lpPlayInfo );
int StealthSightPercent( rsPLAYINFO *lpPlayInfo );
// Whether an Advent Migal or Advent Midranda is active on the player.
bool rsHasShamanCompanion( rsPLAYINFO *lpPlayInfo );
// Haunt's drain and Soul Manacle's hold on a monster the Shaman's hit reached.
void rsShamanHitEffect( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , DWORD skillCode );
// Extra evasion of a timed buff (Vague, Alas): tells the player and returns true when the attack
// is evaded; clears the buff once it has expired.
bool rsBuffEvades( rsPLAYINFO *lpPlayInfo , DWORD &time , DWORD &param , const int *percent , DWORD play , DWORD attacker , const char *attackerName );
// Weakens a monster's attacks by `percent` for `seconds`, shortened by its bionic resistance (Holy Mind, Wisp).
void ApplyHolyMind( smCHAR *lpChar , int percent , int seconds );
// Damage roll of a Shaman spell from the caster's level, Spirit and (capped) weapon damage.
int SpellPower( rsPLAYINFO *lpPlayInfo , const SPELL_DAMAGE &spell , int spirit , const short weapon[2] );


//데미지 데이타 오류를 군서버 로그에 기록
int rsRecordDamageError( rsPLAYINFO *lpPlayInfo , smTRANS_COMMAND *lpTransCommand );
