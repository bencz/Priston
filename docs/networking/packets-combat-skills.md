# Packets: Combat, Skills & Damage

**Cross-links:**
- [docs/gameplay/combat-damage.md](../gameplay/combat-damage.md) — server-authoritative damage formula
- [docs/gameplay/skills.md](../gameplay/skills.md) — skill code constants
- [docs/gameplay/status-effects-and-buffs.md](../gameplay/status-effects-and-buffs.md) — buff time tracking
- [docs/networking/protocol-packets.md](protocol-packets.md) — overview & opcode table
- [docs/networking/client-netplay.md](client-netplay.md) — `rsTRANS_SERVER::RecvMessage` dispatch
- [docs/networking/wire-format-and-encryption.md](wire-format-and-encryption.md) — XOR stream cipher
- [docs/networking/server-architecture.md](server-architecture.md) — multi-socket topology

---

## 1. Packet Layer Conventions

Every packet starts with a fixed 8-byte header:

| Offset | Type | Meaning |
|--------|------|---------|
| 0 | `int` (4 B) | Total byte length of packet (includes header) |
| 4 | `int` (4 B) | Opcode — one of the `smTRANSCODE_*` constants |

All fields are little-endian (Windows x86). Game text is EUC-KR Korean.

All `smTRANSCODE_*` constants are defined in `src/network/protocol/smPacket.h` lines 19–498. Payload structs are also in `src/network/protocol/smPacket.h`.

**Sockets used in this document:**

| Socket variable | Direction | Purpose |
|-----------------|-----------|---------|
| `smWsockServer` / `smWsockExtendServer` | C↔S | Primary game server (NPC/monster attacks) |
| `smWsockUserServer` | C↔S | User-to-user PK/skill socket |
| `GetAreaServerSock()` | C→S | Area/zone server (range attacks, buffs) |
| `GetServerSock(lpChar->ServerCode)` | C→S | Per-target server socket (follows target) |
| `rsSendDataServer()` / `rsSendAreaServer()` | S→DataSvr / S→AreaSvr | Server-to-server relay |

Client-side receive dispatch: `rsTRANS_SERVER::RecvMessage` in `src/network/dispatch/netplay.cpp:1482`.
Server dispatch: `src/server/OnSever.cpp:21066` main switch, damage handlers in `src/server/Svr_Damge.cpp`.

---

## 2. Encryption & Anti-Cheat Layer

### 2.1 XOR Stream Cipher (transport layer)

`_PACKET_PASS_XOR` is defined unconditionally in `src/Language/language.h`:

```c
#define _PACKET_PASS_XOR  0xED
```

The rolling cipher XORs each byte against `rKey ^ bNear` where `rKey` accumulates and `bNear = prev_ciphertext_byte ^ 0xED` (the socket's `bEncXor`/`bDecXor`, initialised to the same value, in the v2 functions). A `#define _PACKET_PASS_XOR 0x33` inside `smwsock.cpp` belongs to the commented-out `zEncodePacket`/`zDecodePacket` and is not compiled. The cipher is implemented in C by `EncodePacket`/`DecodePacket` and `EncodePacket2`/`DecodePacket2` in `smwsock.cpp`.

The outer wrapper opcode `smTRANSCODE_ENCODE_PACKET` (`0x80010000`) carries the encrypted payload; `smTRANSCODE_ENCODE_PACKET2` (`0x90010000`) is a reserved wrapper code the current client and server do not use. The client strips the wrapper in `rsTRANS_SERVER::RecvMessage` (`src/network/dispatch/netplay.cpp`) before the inner opcode switch.

Replay prevention uses the per-socket counters in `smWINSOCK` (`EncPacketRecvCount`, `CheckEncRecvPacket`/`PushEncRecvPacket`); the cipher state is the socket's `dwEncPacketCode` and `bEncXor`/`bDecXor`.

### 2.2 Damage Packet Encode/Decode Module

New-format combat packets (`smTRANSCODE_ATTACK_DAMAGE`, `smTRANSCODE_RANGE_DAMAGE`, `smTRANSCODE_PROCESS_SKILL2`) are additionally obfuscated.

- `dm_EncodePacket(void *lpPacket)` / `dm_DecodePacket(DWORD dwObjectSerial, void *lpPacket)` (declared in `src/game/combat/damage.h`, implemented in `src/game/combat/Damage.cpp`) are the only encode path.
- Server decrypts with `dm_DecodePacket` using `lpPlayInfo->dwObjectSerial` as the key.
- The server-sent x86 encoder modules (`_USE_DYNAMIC_ENCODE`, `smTRANSCODE_DAMAGE_ENCODE_MEM`/`MEM2`) were removed: executing code received from the network is a remote-code-execution risk and the 32-bit blobs cannot run in the 64-bit client.

### 2.3 Legacy Checksum (`dwChkSum`) in old-format packets

Computed client-side, checked server-side at `src/server/Svr_Damge.cpp:155`:

```c
dwChkSum = Power * 2002 + (x * y * z)
```

Mismatch → `lpPlayInfo->BadPlayer = TRUE`, logs code `1820`.

### 2.4 `dwDamageChkSum` — Server-to-Victim delivery checksum

Appended by the server when relaying `smTRANSCODE_ATTACKDATA` to the victim. Computed by `dm_GetDamgeChkSum_S2V` (`src/game/combat/Damage.cpp:141–154`):

```c
DWORD dm_GetDamgeChkSum_S2V(TRANS_ATTACKDATA *p) {
    DWORD c = p->code;
    c += p->x ^ p->y ^ p->z;
    c ^= p->AttackState + p->AttackSize;
    c ^= p->Power << 5;
    c ^= p->dwChkSum;
    c ^= ((DWORD *)p->sRating)[0];
    c ^= 0x80516809;
    return c;
}
```

Client validates on receipt at `src/network/dispatch/netplay.cpp:1894–1906`; mismatch → `SendSetHackUser3(8580, ...)`.

### 2.5 `dm_GetDamgeChkSum` — New C→S single-target checksum

For `TRANS_ATTACKDATA2` (`src/game/combat/Damage.cpp:108–123`):

```c
DWORD dm_GetDamgeChkSum(TRANS_ATTACKDATA2 *p) {
    DWORD c = p->code;
    c += p->x ^ p->y ^ p->z;
    c += p->AttackCount ^ p->dwTime;
    c ^= ((DWORD *)p->Power)[0];
    c ^= ((DWORD *)p->Power2)[0];
    c ^= ((DWORD *)p->Critical)[0];
    c ^= ((DWORD *)p->MotionCount)[0];
    c += p->SkillCode;
    c ^= 0x68098051;
    return c;
}
```

### 2.6 `dm_GetRangeDamgeChkSum` — New C→S range/AoE checksum

For `TRANS_SKIL_ATTACKDATA2` (`src/game/combat/Damage.cpp:90–105`):

```c
DWORD dm_GetRangeDamgeChkSum(TRANS_SKIL_ATTACKDATA2 *p) {
    DWORD c = p->code;
    c += p->x ^ p->y ^ p->z;
    c += p->AttackCount ^ p->dwTime;
    c ^= ((DWORD *)p->Power)[0];
    c ^= ((DWORD *)p->Power2)[0];
    c ^= ((DWORD *)p->Critical)[0];
    c ^= ((DWORD *)p->MotionCount)[0];
    c += p->SkillCode;
    c ^= 0x65028086;
    return c;
}
```

### 2.7 `dm_GetCommandChkSum` — Skill/limit command checksum

Used by `smTRANSCODE_PROCESS_SKILL2`, `smTRANSCODE_LIMIT_DAMAGE`, `smTRANSCODE_WARNING_CLIENT`, `smTRANSCODE_WARNING_SKILL` (`src/game/combat/Damage.cpp:126–138`):

```c
DWORD dm_GetCommandChkSum(smTRANS_COMMAND *p, DWORD dwObjectSerial) {
    DWORD c = p->code & 0x037C70FF;
    c += dwObjectSerial << 5;
    c ^= p->WParam ^ p->SParam;
    c ^= p->code << 2;
    c ^= p->LParam ^ p->EParam;
    c ^= 0x009821CC;
    return c;
}
```

---

## 3. Opcode Reference Table (Combat & Skills)

All values from `src/network/protocol/smPacket.h` lines 19–498.

| Constant | Value | Direction | Socket | Description |
|----------|-------|-----------|--------|-------------|
| `smTRANSCODE_ATTACKDATA` | `0x48470030` | C→S | `GetServerSock(target->ServerCode)` | Old-format single-target attack + NPC click |
| `smTRANSCODE_ATTACKDATA2` | `0x50322040` | S→C | — | Encoded relay variant; client still accepts it, the server never sends it (§5) |
| `smTRANSCODE_SKIL_ATTACKDATA` | `0x48470035` | C→S | `GetAreaServerSock()` | Old-format range/AoE vs monsters |
| `smTRANSCODE_SKIL_ATTACKUSER` | `0x4847004E` | C→S | `smWsockUserServer` | Old-format range/AoE vs players (PK) |
| `smTRANSCODE_ATTACK_DAMAGE` | `0x50322000` | C→S | `GetServerSock(target->ServerCode)` | New-format single-target attack |
| `smTRANSCODE_RANGE_DAMAGE` | `0x50322010` | C→S | `GetAreaServerSock()` | New-format range/AoE attack |
| `smTRANSCODE_ATTACK_SLASH_LIST` | `0x503220E0` | S→C | Broadcast | Slash-skill target list |
| `smTRANSCODE_ATTACK_RESULT` | `0x50322020` | S→C | Attacker's socket | Critical-hit result to attacker |
| `smTRANSCODE_DISP_DAMAGE` | `0x50322030` | S→C | Victim's socket | Show final damage number |
| `smTRANSCODE_PROCESS_SKILL` | `0x50320A20` | C→S | `GetAreaServerSock()` | Skill activation (plain) |
| `smTRANSCODE_PROCESS_SKILL2` | `0x50320A30` | C→S | `GetAreaServerSock()` | Skill activation (encrypted + checksummed) |
| `smTRANSCODE_CANCEL_SKILL` | `0x50320A10` | C→S | `GetAreaServerSock()` | Cancel continuous skill |
| `smTRANSCODE_UPDATEL_SKILL` | `0x50320A40` | C→S | `GetAreaServerSock()` | Update skill effect parameters |
| `smTRANSCODE_PARTY_SKILL` | `0x50320A00` | S→C | Party members' sockets | Party-wide skill effect broadcast |
| `smTRANSCODE_DEAD_USER` | `0x50320E00` | C→S | Game server | Player death notification C→S |
| `smTRANSCODE_DEAD_PLAYER` | `0x48478800` | S→C | `lpsmSock` | Server forces client death state |
| `smTRANSCODE_VAMPRIC_CUSPID` | `0x484700D6` | S→C | `lpsmSock` | Vampiric Cuspid heal notification |
| `smTRANSCODE_VAMPRIC_CUSPID_EX` | `0x484700D7` | S→C | `lpsmSock` | Vampiric Cuspid EX notification |
| `smTRANSCODE_MANA_RECHARGING` | `0x484700D8` | S→C | `lpsmSock` | Mana recharging effect |
| `smTRANSCODE_TALARIA` | `0x484700DC` | S→C | `lpsmSock` | Talaria starts (WParam 1, LParam point) or ends (2) on the player |
| `smTRANSCODE_HEALING` | `0x484700D2` | S→C | Party members | Healing skill applied |
| `smTRANSCODE_GRAND_HEALING` | `0x484700D4` | S→C | Party members | Grand Healing (party heal) |
| `smTRANSCODE_HOLYMIND` | `0x484700D3` | S→C | Party members | Holy Mind (defence buff) |
| `smTRANSCODE_EFFECT_ITEM` | `0x48478000` | S→C | Piggybacked on PLAYDATA | Visual/state effect sub-packet (smEFFECT_ITEM) |
| `smTRANSCODE_SKILLDELAY_DATA` | `0x50320036` | S→C | Area server relay | Skill-delay premium item data (**CONFLICT** with PRIMEITEM_DATA4) |
| `smTRANSCODE_PRIMEITEM_DATA4` | `0x50320036` | S→C | Area server relay | Vampiric Cuspid EX item data (**CONFLICT** — handler commented out) |
| `smTRANSCODE_LIMIT_DAMAGE` | `0x50322050` | C→S | Game server | Client reports its own damage caps |
| `smTRANSCODE_SUCCESS_EVATION` | `0x50320A50` | S→C | Evader's socket | Dodge/evasion notification |
| `smTRANSCODE_RESISTANCE` | `0x50320A60` | C→S | Game server | Client reports elemental resistances |
| `smTRANSCODE_WARNING_CLIENT` | `0x50322060` | C→S | Game server | Client self-reports speed anomaly |
| `smTRANSCODE_WARNING_SKILL` | `0x50322080` | C→S | Game server | Client self-reports skill anomaly |
| `smTRANSCODE_FIX_ATTACK` | `0x48478700` | C→S | Game server | Client reports invalid attack position |
| `smTRANSCODE_REC_DAMAGEDATA` | `0x50320800` | S→DataSvr | Data server | Damage record log request |

---

## 4. `smTRANSCODE_ATTACKDATA` — Old-Format Single-Target Attack / NPC Click

**Opcode:** `0x48470030`  
**Direction:** Client → Server  
**Socket:** `GetServerSock(lpChar->ServerCode)` (enemy/NPC) or `smWsockUserServer` (PK)

### 4.1 Struct: `TRANS_ATTACKDATA` (`src/network/protocol/smPacket.h:790–804`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | Total packet byte length = 52 |
| 4 | `int` | `code` | `0x48470030` |
| 8 | `DWORD` | `dwDestObjectSerial` | Attacker's object serial |
| 12 | `DWORD` | `dwTarObjectSerial` | Target's object serial (monster or NPC) |
| 16 | `int` | `x` | Attacker position X (fixed-point `<<FLOATNS`) |
| 20 | `int` | `y` | Attacker position Y |
| 24 | `int` | `z` | Attacker position Z |
| 28 | `int` | `AttackState` | Attack type flags; high word = elemental attribute code; low word = mode (0=normal, 0x80=PK) |
| 32 | `int` | `AttackSize` | Attack hit radius in fixed-point units |
| 36 | `int` | `Power` | Client-computed raw damage value |
| 40 | `DWORD` | `dwChkSum` | `Power*2002 + (x*y*z)` |
| 44 | `short[2]` | `sRating[2]` | `[0]` = character level, `[1]` = attack rating |
| 48 | `DWORD` | `dwDamageChkSum` | S2V delivery checksum (populated by server on re-relay; 0 on initial C→S send) |

**Total size:** 52 bytes.

**Dual purpose — NPC click vs combat:**  
When `lpChar->smCharInfo.State == smCHAR_STATE_NPC` the server interprets this as an NPC menu interaction and handles shop/warehouse/skill-master/etc. in `Svr_Damge.cpp:471–693`. The `Power` field is ignored.  
When `State == smCHAR_STATE_ENEMY` the server applies damage.

### 4.2 Client Sender

Function: `QuickSendTransAttack` (`src/network/dispatch/netplay.cpp:8539–8596`)

**NOTE:** As of the current code, lines `8546–8548` contain `quit=1; return TRUE;` — the old-format send is **disabled** on the client. The active path is `dm_SendTransDamage` (new format, see §6.2).

### 4.3 Server Handler

**Function:** `rsRecvAttackData_Old` (`src/server/Svr_Damge.cpp:96–723`)  
**Dispatch:** `src/server/OnSever.cpp:21242–21245`

```c
case smTRANSCODE_ATTACKDATA:
    rsRecvAttackData_Old(lpPlayInfo, (TRANS_ATTACKDATA *)SockInfo->Buff, 0, 0);
```

`smTRANSCODE_ATTACKDATA` and `smTRANSCODE_SKIL_ATTACKDATA` (`rsRecvRangeAttackData_Old`) are both dispatched unconditionally, alongside `smTRANSCODE_ATTACK_DAMAGE`.

### 4.4 Server-Side Damage Pipeline (inside `rsRecvAttackData_Old`, `Svr_Damge.cpp:96–723`)

1. **Rate-limit check** (lines 132–153): ≥40 attacks in 5 seconds → `BadPlayer=TRUE`, log code `1823`.
2. **Checksum validation** (line 155–169): `Power*2002 + (x*y*z)` mismatch → `BadPlayer=TRUE`, log `1820`.
3. **Absolute power cap** (line 171–185): `Power >= 9000` → `BadPlayer=TRUE`, log `1821`.
4. **Playdata staleness** (line 188–191): last received play-movement packet >7 s ago → ignore.
5. **Distance check** (line 208–211): attacker–target distance >800 world units or Y-diff >100 → ignore.
6. **EnchantWeapon elemental bonus** (lines 262–301): if `dwSkill_EnchantWeapon_Time` active → adds elemental bonus to `Power` and sets elemental bits in `AttackState`.
7. **Elemental resistance** (lines 305–360): reads `smCharInfo.Resistance[regs-1]`, reduces `Power` proportionally.
8. **Absorption** (line 362): `cnt = Power - (Power * Absorption) / 100`.
9. **HolyValor undead bonus** (line 402): if target is undead-type and `dwSkill_HolyValor_Time` active → additional damage.
10. **HP update** (line 417): `lpChar->smCharInfo.Life[0] -= cnt`.
11. **Death trigger** (line 695): `Life[0] <= 0` → `SetMotionFromCode(CHRMOTION_STATE_DEAD)`.
12. **NPC click branch** (lines 471–691): opens shop/warehouse menus, queues item lists.
13. **PK path** (lines 706–720): target is a player → calls `rsSendAttackUser(lpPlayInfo, lpPlayInfo2, Power/PK_POWER_DIVIDE, 0x80)`.

`PK_POWER_DIVIDE = 5` — PvP damage is 1/5 of PvE damage.

### 4.5 Client Receiver of Relayed Attack

Dispatch at `src/network/dispatch/netplay.cpp:1907–1978`:

```c
case smTRANSCODE_ATTACKDATA2:   // 0x50322040 — netplay.cpp:1889
    // validate dwDamageChkSum via dm_GetDamgeChkSum_S2V; mismatch → SendSetHackUser3(8580)
    // fall-through:
case smTRANSCODE_ATTACKDATA:    // 0x48470030 — netplay.cpp:1907
    CheckInvenItemToServer();
    Record_RecvDamage(pData->smMySock, ((TRANS_ATTACKDATA *)pData->Buff)->Power);
    // fall-through to PLAYDATA handling
```

---

## 5. `smTRANSCODE_ATTACKDATA2` — S→C Encrypted Re-Delivery (not sent)

**Opcode:** `0x50322040`  
**Direction:** Server → Client (victim)

The current server never sends this opcode: server-to-client attack packets always go out as `smTRANSCODE_ATTACKDATA` carrying `dwDamageChkSum = dm_GetDamgeChkSum_S2V(&TransAttackData)`, without re-encoding. The client still accepts it: it decodes the `TRANS_ATTACKDATA` body with `dm_DecodePacket(0, ...)`, drops it on a `dm_GetDamgeChkSum_S2V` mismatch, and otherwise falls through to the `smTRANSCODE_ATTACKDATA` handler (§4.5).

---

## 6. `smTRANSCODE_ATTACK_DAMAGE` — New-Format Single-Target Attack

**Opcode:** `0x50322000`  
**Direction:** Client → Server  
**Socket:** `GetServerSock(lpChar->ServerCode)` or `smWsockUserServer`

### 6.1 Struct: `TRANS_ATTACKDATA2` (`src/network/protocol/smPacket.h:806–827`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | Packet size = 92 bytes |
| 4 | `int` | `code` | `0x50322000` |
| 8 | `DWORD` | `dwChkSum` | `dm_GetDamgeChkSum(this)` — computed last, after all fields set |
| 12 | `DWORD` | `dwDestObjectSerial` | Attacker's object serial |
| 16 | `DWORD` | `dwTarObjectSerial` | Target's object serial |
| 20 | `int` | `x` | Target position X |
| 24 | `int` | `y` | Target position Y |
| 28 | `int` | `z` | Target position Z |
| 32 | `int` | `AttackState` | Attack mode flags |
| 36 | `int` | `AttackSize` | Hit radius |
| 40 | `short[2]` | `Power[2]` | Min (`[0]`) / Max (`[1]`) weapon damage range (`Attack_Damage[0/1]`) |
| 44 | `short[2]` | `Power2[2]` | Bonus damage min/max (weapon-only bonus excluding skill multipliers) |
| 48 | `short[2]` | `Critical[2]` | `[0]` = `Critical_Hit` stat; `[1]` = primary stat (Str/Spi/Dex by class) |
| 52 | `int` | `SkillCode` | Skill code if skill-triggered attack, else 0 |
| 56 | `DWORD` | `dwTime` | `dwPlayTime` — client timestamp (replay-prevention) |
| 60 | `int` | `AttackCount` | `dmAttackCount` — monotonically increasing per-session counter |
| 64 | `short[2]` | `MotionCount[2]` | `lpCurPlayer->MotionEvent` — motion frame counter |
| 68 | `DWORD` | `dwWeaponCode` | `lpCurPlayer->dwActionItemCode` — equipped weapon item code |
| 72 | `short[2]` | `Area[2]` | `[0]` = stage field code (-1 if not on stage); `[1]` unused |
| 76 | `int[4]` | `Temp[4]` | Reserved, zeroed |

**Total size:** 92 bytes.

### 6.2 Client Sender

Function: `dm_SendTransDamage` (`src/game/combat/Damage.cpp:201–390`)

Key logic:
- `sinGetAccuracy` hit-chance check against `Defence`; miss → no packet.
- `Power[0/1]` from `lpCurPlayer->smCharInfo.Attack_Damage[0/1]`.
- `Power2[0/1]` = weapon-only bonus (excluding skill/other multipliers).
- `Critical[1]` = primary stat (Strength/Spirit/Dexterity per `JOB_CODE`).
- `dwChkSum = dm_GetDamgeChkSum(&TransAttackData)`.
- `dm_EncodePacket(&TransAttackData)` before `Send2`.
- On success: `dm_OpenFireAttack(lpChar, dwSkillCode)` to show first-hit HP bar.

### 6.3 Server Handler

**Function:** `rsRecvAttackData` (`src/server/Svr_Damge.cpp:4274–4420+`)  
**Dispatch:** `src/server/OnSever.cpp:21253–21256`

```c
case smTRANSCODE_ATTACK_DAMAGE:
    rsRecvAttackData(lpPlayInfo, (TRANS_ATTACKDATA2 *)SockInfo->Buff);
```

Server-side flow in `rsRecvAttackData`:

1. **Decrypt** (`Svr_Damge.cpp:4297`): `dm_DecodePacket(lpPlayInfo->dwObjectSerial, lpTransAttackData)`.
2. **Checksum** (`line 4300`): `dm_GetDamgeChkSum(p)` must match `p->dwChkSum`; mismatch → log `8500/1`, return.
3. **Replay prevention** (`lines 4318–4336`): `AttackCount` and `dwTime` must strictly exceed previously stored values. Exceptions: Falcon, Magnetic Sphere, Charging Strike, Shadow Master, Divine Piercing skills are exempt.
4. **Power cap** (`lines 4338–4379`): `Power[0]`, `Power[1]`, `Critical[0]` clamped to `sLimitDamage[0/1]` and `sLimitCritical[0]`; over-cap logged as `8510`.
5. **Skill bonuses**: `rsSetSkillAttack(lpPlayInfo, &TransAttackData)` and `rsSetSkillPlus(lpPlayInfo, &TransAttackData)` apply active-skill and ForceOrb modifiers.
6. **Random roll**: `TransAttackData.Power = GetRandomPos(Power[0], Power[1])`.
7. **Delegates to** `rsRecvAttackData_Old` for elemental resistance, absorption, HP application, death.

---

## 7. `smTRANSCODE_SKIL_ATTACKDATA` / `smTRANSCODE_RANGE_DAMAGE` — Range/AoE Attack

### 7.1 Old-Format: `smTRANSCODE_SKIL_ATTACKDATA` (`0x48470035`)

`SKIL_ATTACK_CHAR_MAX = 42` — maximum targets per AoE packet (`src/network/protocol/smPacket.h:831`).

**Struct: `TRANS_SKIL_ATTACKDATA`** (`src/network/protocol/smPacket.h:833–847`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | Variable: base size + `sizeof(DWORD)*TargetCount` + 16 |
| 4 | `int` | `code` | `0x48470035` |
| 8 | `DWORD` | `dwDestObjectSerial` | Attacker serial |
| 12 | `int` | `x` | Center-of-attack X |
| 16 | `int` | `y` | Center-of-attack Y |
| 20 | `int` | `z` | Center-of-attack Z |
| 24 | `int` | `AttackState` | Attack type: 0=normal, 100=fire, 101=lightning, 103=divine-lightning undead, 104=ice, 105=enchant-lightning, 106=poison |
| 28 | `int` | `AttackSize` | AoE radius |
| 32 | `int` | `Power` | Damage value |
| 36 | `DWORD` | `dwChkSum` | `Power*2002 + (x*y*z)` |
| 40 | `int` | `TargetCount` | Count of valid entries in `dwTarObjectSerial[]` (0–42) |
| 44 | `DWORD[42]` | `dwTarObjectSerial` | Target object serials (only `TargetCount` entries transmitted) |

**NOTE:** Client sender `Skil_RangeAttack` (`src/network/dispatch/netplay.cpp:8173–8256`) is **disabled**. Lines `8187–8188` contain `quit=1; return TRUE;` before any logic executes.

**Client sender (vs players/PK):** `Skil_RangeAttack_User` (`src/network/dispatch/netplay.cpp:8261–8326`), uses opcode `smTRANSCODE_SKIL_ATTACKUSER` (`0x4847004E`) and sends on `smWsockUserServer`.

**Server dispatch:**

```c
// src/server/OnSever.cpp:21247–21250
case smTRANSCODE_SKIL_ATTACKDATA:
    rsRecvRangeAttackData_Old(lpPlayInfo, (TRANS_SKIL_ATTACKDATA *)SockInfo->Buff, 0);

// src/server/OnSever.cpp:21264–21267
case smTRANSCODE_SKIL_ATTACKUSER:
    rsRecvRangeAttackUserData_Old(lpPlayInfo, (TRANS_SKIL_ATTACKDATA *)SockInfo->Buff);
```

**`rsRecvRangeAttackData_Old`** (`Svr_Damge.cpp:727–753`):
- Rate-tracks `Recv_AttackCount/Damage`.
- Checks `HideMode` (admin bypass).
- Calls `RecvRangeAttack(lpPlayInfo, lpTransSkilAttackData)`.
- Disconnects if `Power >= 1000`, log `1830`.

**`rsRecvRangeAttackUserData_Old`** (`Svr_Damge.cpp:756–810`):
- Delegates to `RecvRangeAttackUser`.

**`RecvRangeAttack_User`** (`Svr_Damge.cpp:1173–~2200`):
- Iterates `rsPlayInfo[CONNECTMAX]`, matches target serials.
- Per target: elemental resistance reduction, `AttackState`-dependent modifiers (fire/lightning/ice/poison/divine), skill-specific bonuses (MechanicBomb vs Mutant, Expansion vs Mutant, etc.).
- Calls `rsSendAttackUser(lpPlayInfo, lpPlayInfoVictim, damage, flags)` to relay damage to each victim.

### 7.2 New-Format: `smTRANSCODE_RANGE_DAMAGE` (`0x50322010`)

**Struct: `TRANS_SKIL_ATTACKDATA2`** (`src/network/protocol/smPacket.h:849–874`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | Variable |
| 4 | `int` | `code` | `0x50322010` |
| 8 | `DWORD` | `dwDestObjectSerial` | Attacker serial |
| 12 | `DWORD` | `dwChkSum` | `dm_GetRangeDamgeChkSum(this)` |
| 16 | `int` | `x` | AoE center X |
| 20 | `int` | `y` | AoE center Y |
| 24 | `int` | `z` | AoE center Z |
| 28 | `int` | `AttackState` | Attack type flags |
| 32 | `int` | `AttackSize` | AoE radius |
| 36 | `short[2]` | `Power[2]` | Min/Max damage range |
| 40 | `short[2]` | `Power2[2]` | Bonus damage min/max |
| 44 | `short[2]` | `Critical[2]` | Critical hit stats |
| 48 | `int` | `SkillCode` | Skill code |
| 52 | `DWORD` | `dwTime` | Client timestamp |
| 56 | `int` | `AttackCount` | Monotonic counter |
| 60 | `short[2]` | `MotionCount[2]` | Motion frame counter |
| 64 | `DWORD` | `dwWeaponCode` | Weapon item code |
| 68 | `short[2]` | `Area[2]` | Stage field code |
| 72 | `int[4]` | `Temp[4]` | Reserved |
| 88 | `DWORD` | `dwMainTargetObject` | Primary target serial |
| 92 | `int` | `TargetCount` | Target count (0–42) |
| 96 | `DWORD[42]` | `dwTarObjectSerial[42]` | Target serials |

**Client sender:** `dm_SendTransRangeDamage` (`src/game/combat/Damage.cpp:412–457`). Targets selected by `dm_SelectRange` / `dm_SelectRangeBox` / `dm_SelectDamageCount` (`Damage.cpp:462–`). Encoded with `dm_EncodePacket` before send on `GetAreaServerSock()`.

**Server dispatch (`src/server/OnSever.cpp:21258–21261`):**

```c
case smTRANSCODE_RANGE_DAMAGE:
    rsRecvRangeAttackData(lpPlayInfo, (TRANS_SKIL_ATTACKDATA2 *)SockInfo->Buff);
```

`rsRecvRangeAttackData` mirrors `rsRecvAttackData` structure: decrypt → checksum → replay check → power cap → iterate targets.

---

## 8. `smTRANSCODE_PROCESS_SKILL` / `smTRANSCODE_PROCESS_SKILL2` — Skill Activation

**Opcodes:**
- `smTRANSCODE_PROCESS_SKILL` = `0x50320A20` (plain, no additional encryption)
- `smTRANSCODE_PROCESS_SKILL2` = `0x50320A30` (encrypted + checksummed — active path)

**Direction:** Client → Server  
**Socket:** `GetAreaServerSock()`

### 8.1 Struct: `smTRANS_COMMAND` (`src/network/protocol/smPacket.h:983–992`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | 24 bytes |
| 4 | `int` | `code` | `0x50320A20` or `0x50320A30` |
| 8 | `int` | `LParam` | `dm_GetCommandChkSum(...)` result (stored here; temp = `dwObjectSerial` during computation) |
| 12 | `int` | `WParam` | `(dwSkillCode & 0xFF) | (point << 8)` |
| 16 | `int` | `SParam` | Optional param 1 (e.g. target serial for EnchantWeapon) |
| 20 | `int` | `EParam` | Optional param 2 (e.g. elemental type for EnchantWeapon) |

### 8.2 Client Sender (`src/network/dispatch/netplay.cpp:10401–10436`)

```c
int SendProcessSKillToServer(DWORD dwSkillCode, int point, int Param1, int Param2) {
    smTransCommand.code   = smTRANSCODE_PROCESS_SKILL2;
    smTransCommand.WParam = dwSkillCode | (point << 8);
    smTransCommand.LParam = lpCurPlayer->dwObjectSerial;   // temp placeholder for chksum calc
    smTransCommand.SParam = Param1;
    smTransCommand.EParam = Param2;
    smTransCommand.LParam = dm_GetCommandChkSum(&smTransCommand, lpCurPlayer->dwObjectSerial);
    dm_EncodePacket(&smTransCommand);
    GetAreaServerSock()->Send2(&smTransCommand, smTransCommand.size);
}
```

### 8.3 Server Handler (`src/server/OnSever.cpp:25257–25288`)

```c
case smTRANSCODE_PROCESS_SKILL:           // 0x50320A20
    rsRecvProcessSkill(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff);
    break;

case smTRANSCODE_PROCESS_SKILL2:          // 0x50320A30
    dm_DecodePacket(lpPlayInfo->dwObjectSerial, lpTransCommand);
    cnt = lpTransCommand->LParam;
    lpTransCommand->LParam = lpPlayInfo->dwObjectSerial;
    if (cnt == dm_GetCommandChkSum(lpTransCommand, lpPlayInfo->dwObjectSerial))
        rsRecvProcessSkill(lpPlayInfo, lpTransCommand);
    else
        rsRecordDamageError(lpPlayInfo, 8500, 3);
```

**Function:** `rsRecvProcessSkill` (`src/server/OnSever.cpp:31254–~31800`)

- `dwSkillCode = WParam & 0xFF`, `point = (WParam >> 8) & 0xF - 1`.
- `rsCheckSkillLevel(lpPlayInfo, dwSkillCode, point)` — mismatch → log `8850`.
- Large switch setting per-skill time/param fields on the `rsPLAYINFO` struct.
- Party skills (`SKILL_PLAY_HOLY_VALOR`, `SKILL_PLAY_GRAND_HEALING`, etc.) broadcast `smTRANSCODE_PARTY_SKILL` to all party members.

**Selected server state mutations (examples):**

| Skill | Fields set on `rsPLAYINFO` |
|-------|---------------------------|
| Automation (Mechanic) | `dwSkill_AutoMation_Time`, `dwSkill_AutoMation_Param` |
| Maximize (Mechanic) | `dwSkill_Maximize_Time`, `dwSkill_Maximize_Param` |
| Physical Absorb | `dwSkill_PhysicalAbsorb_Time`, `dwSkill_PhysicalAbsorb_Param` |
| Extreme Shield | `dwSkill_ExtreamShield_Time`, `dwSkill_ExtreamShield_Param` |
| Holy Body (Knight) | `dwSkill_HolyBody_Time`, `dwSkill_HolyBody_Param` |
| Holy Valor (Knight) | `dwSkill_HolyValor_Time`, `dwSkill_HolyValor_Param` |
| Holy Reflection | `dwSkill_HolyReflection_Time`, `dwSkill_HolyReflection_Param` |
| EnchantWeapon (Mage→target) | `lpPlayInfo2->dwSkill_EnchantWeapon_Time/Param` |
| Metal Armor (Archer) | `dwSkill_MetalArmor_Time`, `dwSkill_MetalArmor_Param` |
| Berserker | `dwSkill_Berserker_Time`, `dwSkill_Berserker_Param` |
| Vague | `dwSkill_Vague_Time`, `dwSkill_Vague_Param` (evasion %) |
| Godly Shield | `dwSkill_GodlyShied_Time`, `dwSkill_GodlyShied_Param` |
| Hall of Valhalla | `dwSkill_HallOfValhalla_Time`, `wSkill_HallOfValhalla_Param[2]` |
| Frost Javelin | `dwSkill_FrostJavelin_Time`, `dwSkill_FrostJavelin_Param` |
| Energy Shield | `dwSkill_EnergyShield_Time`, `dwSkill_EnergyShield_Param` |
| Vanish | `dwSkill_Vanish_Time`, `dwSkill_Vanish_Param` |
| Magnetic Sphere | `dwSkill_MagneticSphere_Time`, `dwSkill_MagneticSphere_Param` |
| Regeneration Field | `dwSkill_RegenerationField_Time` |
| Summon Muspell | `dwSkill_SummonMuspell_Time`, `dwSkill_SummonMuspell_Param` |

All time fields are set to `dwPlayServTime + <duration_ms>`.

---

## 9. `smTRANSCODE_CANCEL_SKILL` — Cancel Continuous Skill

**Opcode:** `0x50320A10`  
**Direction:** Client → Server  
**Socket:** `GetAreaServerSock()`

**Struct:** `smTRANS_COMMAND` (24 bytes)

| Field | Meaning |
|-------|---------|
| `WParam` | Skill play code (e.g. `SKILL_PLAY_METAL_GOLEM`), or `0` to cancel all active skills |
| `LParam`, `SParam`, `EParam` | Reserved (0) |

**Client sender:** `SendCancelSkillToServer` (`src/network/dispatch/netplay.cpp:10363–10378`).

**Client receiver** (`src/network/dispatch/netplay.cpp:3683–3698`):

```c
case smTRANSCODE_CANCEL_SKILL:
    switch (lpTransCommand->WParam) {
        case SKILL_PLAY_METAL_GOLEM:     cnt = SKILL_METAL_GOLEM;     break;
        case SKILL_PLAY_RECALL_WOLVERIN: cnt = SKILL_RECALL_WOLVERIN; break;
        case SKILL_PLAY_FIRE_ELEMENTAL:  cnt = SKILL_FIRE_ELEMENTAL;  break;
    }
    cSkill.CancelContinueSkill(cnt);
```

**Server handler:** `rsCancelSkill` (`src/server/OnSever.cpp:31075–31253`)  
**Dispatch:** `src/server/OnSever.cpp:25290`

- `WParam == 0`: zeroes ALL continuous skill time/param fields in `rsPLAYINFO`.
- `WParam == SKILL_PLAY_HOLY_VALOR`: clears only `dwSkill_HolyValor_Time`.
- Additional per-skill branches for all cancellable skills.

Also triggered server-side on `smTRANSCODE_DEAD_USER` (`OnSever.cpp:25355`) to clear all buffs on player death.

---

## 10. Opcode Conflict: `smTRANSCODE_PRIMEITEM_DATA4` vs `smTRANSCODE_SKILLDELAY_DATA`

**Both mapped to `0x50320036`** in `src/network/protocol/smPacket.h`:

```c
// smPacket.h:270
#define smTRANSCODE_PRIMEITEM_DATA4   0x50320036   // Vampiric Cuspid EX item handler

// smPacket.h:279
#define smTRANSCODE_SKILLDELAY_DATA   0x50320036   // Skill Delay premium item handler
```

**Server resolution in `src/server/OnSever.cpp:25641–25661`:**

```c
//   case smTRANSCODE_PRIMEITEM_DATA4:          // <<< COMMENTED OUT
//       rsRecvGameServer_PrimeItem4(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff);
//       break;

case smTRANSCODE_SKILLDELAY_DATA:              // 0x50320036 — WINS at runtime
    rsRecvAreaServerSkillDelayItem(lpPlayInfo, (smTRANS_COMMAND *)SockInfo->Buff);
    break;
```

**`SKILLDELAY_DATA` wins**. The `PRIMEITEM_DATA4` handler for Vampiric Cuspid EX is dead code.

Any packet with opcode `0x50320036` sent as a Vampiric Cuspid EX notification will be silently misrouted to the skill-delay handler.

**`rsRecvAreaServerSkillDelayItem`** (`OnSever.cpp:17319–17412`):
- Decode mask: `dwMaskKey = dwObjectSerial * (dwCode_Name << 3) ^ EParam`.
- Decodes `WParam` (item code), `LParam` (remaining duration), `SParam` (attribute data) using XOR mask.
- Sets `dwSkillDelay_Code`, `dwSkillDelay_Time`, `dwSkillDelay_Data` on `rsPLAYINFO`.

---

## 11. `smTRANSCODE_SKILLDELAY_DATA` — Skill-Delay Premium Item Packet

**Opcode:** `0x50320036` (see §10 for conflict)  
**Direction:** Server → Client (area server relay)  
**Socket:** Area server → client

**Struct:** `smTRANS_COMMAND` with XOR-masked fields.

**Server encoding** (`OnSever.cpp:17290–17305`):

```c
dwCodeKey = dwPlayServTime & 0x3FFFFFFF;
dwMaskKey = lpPlayInfo->dwObjectSerial * (lpPlayInfo->dwCode_Name << 3) ^ dwCodeKey;

smTransCommand.WParam = lpPlayInfo->dwSkillDelay_SaveCode  ^ dwMaskKey;  // item code
smTransCommand.LParam = (lpPlayInfo->dwSkillDelay_SaveTime - dwPlayServTime) ^ dwMaskKey; // duration ms
smTransCommand.SParam = lpPlayInfo->dwSkillDelay_SaveData  ^ dwMaskKey;  // attribute data
smTransCommand.EParam = dwCodeKey;   // key material for client to unmask
```

**Client decoding:**

```c
dwCodeKey = lpTransCommand->EParam;
dwMaskKey = dwObjectSerial * (dwCode_Name << 3) ^ dwCodeKey;
itemCode  = lpTransCommand->WParam ^ dwMaskKey;
duration  = lpTransCommand->LParam ^ dwMaskKey;
attrData  = lpTransCommand->SParam ^ dwMaskKey;
```

**Server `rsPLAYINFO` fields** (in `src/network/protocol/smPacket.h:1094–1679`):

| Field | Meaning |
|-------|---------|
| `dwSkillDelay_Code` | Active skill-delay item code |
| `dwSkillDelay_Time` | Expiry (`dwPlayServTime + duration`) |
| `dwSkillDelay_Data` | Item attribute data |
| `dwSkillDelay_SaveCode/SaveTime/SaveData` | Pending next item data |
| `dwSkillDelay_NextSetTime` | Next update send time (every 30 s) |

---

## 12. `smTRANSCODE_DEAD_USER` / `smTRANSCODE_DEAD_PLAYER` — Death

### 12.1 `smTRANSCODE_DEAD_USER` (`0x50320E00`) — C→S

**Direction:** Client → Server, game server socket.  
**Struct:** `smTRANS_COMMAND`

| Field | Meaning |
|-------|---------|
| `WParam` | Object serial of the entity that killed this player (for kill credit) |
| `LParam` | `1` = log-only (no game effects); `0` = full death processing |
| `SParam`, `EParam` | Reserved |

**Server handler (`src/server/OnSever.cpp:25315–25356`):**

1. If `LParam == 1`: `Record_DeadUser(...)` only — no game state changes.
2. Looks up killer by serial.
3. If killer is special NPC (DeathKnight/Kelvezu/Mokova): triggers `smCOMMNAD_USER_VALENTO`.
4. If castle battlefield: increments `lpPlayInfo2->sBlessCastle_Damage[1]` (kill counter).
5. Calls `rsCancelSkill(lpPlayInfo, &smTransCommand)` with `WParam=0` to clear all buffs.

### 12.2 `smTRANSCODE_DEAD_PLAYER` (`0x48478800`) — S→C

**Direction:** Server → Client.  
**Struct:** `smTRANS_COMMAND`

**Client handler (`src/network/dispatch/netplay.cpp:3587–3599`):**

```c
case smTRANSCODE_DEAD_PLAYER:
    lpCurPlayer->SetMotionFromCode(CHRMOTION_STATE_DEAD);
    sinSetLife(0);
    ReformCharForm();
    CharPlaySound(lpCurPlayer);
    DeadPlayerExp(lpCurPlayer);
    sinCheckQuest85Die();
    SaveGameData();
    ResetEnergyGraph(0);
```

---

## 13. `smTRANSCODE_VAMPRIC_CUSPID` / `_EX` — Vampiric Life Drain Notification

**Opcodes:**
- `smTRANSCODE_VAMPRIC_CUSPID` = `0x484700D6`
- `smTRANSCODE_VAMPRIC_CUSPID_EX` = `0x484700D7`

**Direction:** Server → Client (attacker)  
**Struct:** `smTRANS_COMMAND`

| Field | Meaning |
|-------|---------|
| `WParam` | HP amount restored |
| `LParam` | MP restored (if applicable) |

**Client handler (`src/network/dispatch/netplay.cpp:3573–3580`):**

```c
case smTRANSCODE_HEALING:
case smTRANSCODE_GRAND_HEALING:
case smTRANSCODE_VAMPRIC_CUSPID:
case smTRANSCODE_VAMPRIC_CUSPID_EX:
case smTRANSCODE_MANA_RECHARGING:
    SetPartyPosion((smTRANS_COMMAND *)pData->Buff);
```

All five opcodes share the `SetPartyPosion` handler which applies life/mana/stamina regeneration to the player or party.

**Note:** Vampiric Cuspid EX server-send path is impaired by the `0x50320036` opcode conflict (see §10). `dwTime_PrimeItem_VampCuspid_EX` is tracked in `rsPLAYINFO` but the send opcode collides with `SKILLDELAY_DATA`.

---

## 14. `smTRANSCODE_HEALING` / `smTRANSCODE_GRAND_HEALING` / `smTRANSCODE_HOLYMIND`

**Opcodes:**
- `smTRANSCODE_HEALING` = `0x484700D2`
- `smTRANSCODE_GRAND_HEALING` = `0x484700D4`
- `smTRANSCODE_HOLYMIND` = `0x484700D3`

**Direction:** Server → Client  
**Struct:** `smTRANS_COMMAND`

**Server dispatch (`src/server/OnSever.cpp:24962–24980`):**

```c
case smTRANSCODE_HEALING:
    rsPlayHealing(lpTransCommand);
    break;
case smTRANSCODE_GRAND_HEALING:
    rsPlayGrandHealing(lpPlayInfo, lpTransCommand);
    break;
case smTRANSCODE_HOLYMIND:
    rsPlayHolyMind(lpTransCommand);
    break;
```

**Client handler:** same `SetPartyPosion` path as Vampiric Cuspid (see §13).

---

## 15. `smEFFECT_ITEM` / `smTRANSCODE_EFFECT_ITEM` — Visual/Status Effect Sub-Packets

**Opcode:** `0x48478000` (and sub-opcodes below)  
**Direction:** Server → Client  
**Transport:** Appended after `smTRANS_PLAYDATA` as extension blocks; count in `smTRANS_PLAYDATA.bEventInfo[TRANS_PLAYDATA_EVENT_EXT]` (`src/network/protocol/smPacket.h:1818`). NOT sent as a standalone top-level packet.

### 15.1 Struct: `smEFFECT_ITEM` (`src/network/protocol/smPacket.h:1822–1831`)

| Byte offset | Type | Field | Meaning |
|-------------|------|-------|---------|
| 0 | `int` | `size` | 32 bytes |
| 4 | `int` | `code` | One of `smTRANSCODE_EFFECT_*` constants (see table below) |
| 8 | `DWORD` | `dwItemCode` | Effect-specific item or skill code |
| 12 | `int` | `ColorBlink` | Effect blink interval / secondary parameter |
| 16 | `short[4]` | `sColors[4]` | Effect color RGBA or score values |
| 24 | `DWORD` | `DispEffect` | Display effect flags |
| 28 | `DWORD` | `BlinkScale` | Blink scale factor |

**Total size:** 32 bytes.

### 15.2 Sub-opcode Dispatch (`src/game/actors/character.cpp:10085–10237`)

| Sub-opcode | Value | Client effect |
|------------|-------|---------------|
| `smTRANSCODE_EFFECT_ITEM` | `0x48478000` | `SetTransEffectItems()` — equipment visual |
| `smTRANSCODE_EFFECT_WEAPON` | `0x48478002` | `SetTransEffectWeapon()` — weapon glow |
| `smTRANSCODE_EFFECT_STUN` | `0x48478004` | `AssaParticle_Stune(4)` — stun particle |
| `smTRANSCODE_EFFECT_CURSE` | `0x48478006` | `StartEffect_Serqbus_Skill2()` — curse particle |
| `smTRANSCODE_EFFECT_ICE` | `0x48478008` | Sets `PlayDistortion`; if 0 → sets `AttackIce=1`, `ChkIceFlag` |
| `smTRANSCODE_EFFECT_POISION` | `0x4847800A` | Sets `DispPoison=1`, `ChkPoisonFlag` |
| `smTRANSCODE_EFFECT_VANISH` | `0x4847800C` | Sets `PlayVanish` and `PlayVague` from `dwItemCode`/`ColorBlink` |
| `smTRANSCODE_EFFECT_PERSHOP` | `0x4847800E` | Personal shop display; sets `dwTradeMsgCode` |
| `smTRANSCODE_EFFECT_LOWPET` | `0x4847800F` | Low-level pet icon (`g_LowLevelAddIdlePet`) |
| `smTRANSCODE_EFFECT_CLANMGR` | `0x48479000` | Sets `dwClanManageBit` |
| `smTRANSCODE_EFFECT_FORCEORB` | `0x48479010` | Sets `dwForceOrbCode`/`Time`, plays weapon-glow particle |
| `smTRANSCODE_EFFECT_CURSE_QUEST` | `0x48479011` | Sets `PlayCurseQuest=1` |
| `smTRANSCODE_EFFECT_BLESS_SCORE` | `0x48479012` | Sets `sBlessCastle_Damage[0/1]` from `sColors[0/1]` |
| `smTRANSCODE_EFFECT_KEEPSKILL` | `0x48479020` | Plays ongoing-skill visual (Force of Nature, Hall of Valhalla, Siege invincibility) |
| `smTRANSCODE_EFFECT_PCBANGPET` | `0x48478AE0` | PC-bang pet visual (`g_HoPCBangAddIdlePet`) |

---

## 16. `smTRANSCODE_LIMIT_DAMAGE` — Server-Side Damage Cap Negotiation

**Opcode:** `0x50322050`  
**Direction:** Client → Server  
**Socket:** Game server

**Struct:** `smTRANS_COMMAND` (encrypted + checksummed)

| Field | Meaning |
|-------|---------|
| `WParam` | `dm_GetCommandChkSum` result (placed in WParam; LParam temp=`dwObjectSerial` during calc) |
| `LParam` | `Attack_Damage[0]` — minimum weapon damage |
| `SParam` | `Attack_Damage[1]` — maximum weapon damage |
| `EParam` | `Critical_Hit` stat |

**Server handler (`src/server/OnSever.cpp:25374–25418`):**

1. Decrypts with `dm_DecodePacket`.
2. Verifies `dm_GetCommandChkSum`; mismatch → log `8500/4`.
3. On success:
   - `sLimitDamage[0] = (LParam * 120) / 100`
   - `sLimitDamage[1] = (SParam * 120) / 100`
   - `sLimitCritical[0] = (EParam * 120) / 100`
4. If no weapon (`LParam==0 && SParam==0`): hardcoded defaults `{12, 15}`, critical `5`.

Caps enforced in `rsRecvAttackData` (`Svr_Damge.cpp:4338–4379`).

---

## 17. `smTRANSCODE_SUCCESS_EVATION` — Dodge/Evasion Notification

**Opcode:** `0x50320A50`  
**Direction:** Server → Client (evader)

**Struct:** `smTRANS_COMMAND`

| Field | Meaning |
|-------|---------|
| `LParam` | Skill code that caused evasion (e.g. `SKILL_PLAY_VAGUE`, `SKILL_PLAY_HALL_OF_VALHALLA`, `SKILL_PLAY_SUMMON_MUSPELL`) or siege-scroll item code |
| `SParam` | Attacker's object serial |
| `WParam`, `EParam` | 0 |

Sent when skill-based or scroll-based evasion triggers inside `rsSendAttackUser` (`Svr_Damge.cpp:900–1095`).

---

## 18. `smTRANSCODE_ATTACK_RESULT` / `smTRANSCODE_DISP_DAMAGE`

### `smTRANSCODE_ATTACK_RESULT` (`0x50322020`) — S→C to attacker

Carries the server-computed critical-hit result back to the attacker (`src/network/dispatch/netplay.cpp:3734–3739`):

```c
case smTRANSCODE_ATTACK_RESULT:
    if (lpCurPlayer->AttackCritcal >= 0)
        lpCurPlayer->AttackCritcal = ((smTRANS_COMMAND *)pData->Buff)->WParam;
```

`WParam` = computed critical chance (0–70).

### `smTRANSCODE_DISP_DAMAGE` (`0x50322030`) — S→C to victim

Delivers the final applied damage number for on-screen display (`src/network/dispatch/netplay.cpp:3741–3744`):

```c
case smTRANSCODE_DISP_DAMAGE:
    LastAttackDamage = ((smTRANS_COMMAND *)pData->Buff)->WParam;
```

### `smTRANSCODE_ATTACK_SLASH_LIST` (`0x503220E0`) — S→C broadcast

Slash-skill target list broadcast to nearby clients (`src/network/dispatch/netplay.cpp:1980`):

```c
case smTRANSCODE_ATTACK_SLASH_LIST:
    memcpy(&Trans_SplashCharList, pData->Buff, pData->size);
```

---

## 19. Server-Authoritative Damage Pipeline Summary

```
Client                               Area/Game Server
  │                                        │
  ├──ATTACK_DAMAGE (0x50322000)──────────► │  rsRecvAttackData() [Svr_Damge.cpp:4274]
  │  dm_EncodePacket applied               │    1. dm_DecodePacket
  │                                        │    2. dm_GetDamgeChkSum verify
  │                                        │    3. AttackCount/dwTime monotonic check
  │                                        │    4. Clamp against sLimitDamage/sLimitCritical
  │                                        │    5. rsSetSkillAttack() / rsSetSkillPlus()
  │                                        │    6. GetRandomPos(Power[0], Power[1])
  │                                        │    ↓ rsRecvAttackData_Old() [Svr_Damge.cpp:96]
  │                                        │    7. Rate-limit / chksum / range checks
  │                                        │    8. Elemental resistance
  │                                        │    9. Absorption: cnt = Power - (Power*Abs)/100
  │                                        │   10. Buff reductions (MetalArmor, PhysicalAbsorb…)
  │                                        │   11. Evasion checks (Vague, HallOfValhalla…)
  │                                        │   12. Life[0] -= final_damage
  │                                        │   13. Life[0]<=0 → CHRMOTION_STATE_DEAD
  │◄──ATTACKDATA (S2V chksum)───────────── │  rsSendAttackUser() → victim socket (PK)
  │◄──ATTACK_RESULT (critical%)──────────── │  → attacker socket
  │◄──DISP_DAMAGE (final dmg)────────────── │  → victim socket
```

**Critical hit chance** (`GetCritical`, `Svr_Damge.cpp:3924–3959`):

```c
Result = Critical_Hit + ((lpPlayInfo->Level - lpChar->Level) * 25) / 100;
if (Result > 70) Result = 70;
```

Critical multiplier: 1.7× power when `(rand()%100) < Result`.

**Default damage table** (used when `BadPlayer==2 or 4`, `Svr_Damge.cpp:38–49`):

| Index | Min | Max |
|-------|-----|-----|
| 0 | 7 | 14 |
| 1 | 17 | 40 |
| 2 | 25 | 50 |
| 3 | 45 | 74 |
| 4 | 50 | 80 |
| 5 | 55 | 86 |
| 6 | 60 | 90 |
| 7 | 65 | 100 |
| 8–9 | 70 | 110 |

Index = `Level / 10`, clamped to `[1, 8]`.

---

## 20. Anti-Cheat Validation Checklist

| Check | File:Line | Action on failure |
|-------|-----------|-------------------|
| `dwChkSum = Power*2002 + (x*y*z)` (old format) | `Svr_Damge.cpp:155` | `BadPlayer=TRUE`, log 1820 |
| `Power >= 9000` | `Svr_Damge.cpp:171` | `BadPlayer=TRUE`, log 1821 |
| ≥40 attacks in 5 seconds | `Svr_Damge.cpp:132` | `BadPlayer=TRUE`, log 1823 |
| Distance > 800 world units or Y-diff > 100 | `Svr_Damge.cpp:208–211` | Silently ignore |
| Last movement packet > 7 s | `Svr_Damge.cpp:188` | Silently ignore |
| `dm_GetDamgeChkSum` mismatch (new format) | `Svr_Damge.cpp:4300` | Log 8500/1, return |
| `AttackCount`/`dwTime` not strictly increasing | `Svr_Damge.cpp:4318` | Return (replay) |
| `Power[0/1]` > `sLimitDamage[0/1]` | `Svr_Damge.cpp:4338` | Clamp + log 8510 |
| `dm_GetCommandChkSum` mismatch (PROCESS_SKILL2) | `OnSever.cpp:25274` | Log 8500/3 |
| `dm_GetDamgeChkSum_S2V` mismatch (C receives relay) | `netplay.cpp:1894` | `SendSetHackUser3(8580)` |
| `dm_GetCommandChkSum` mismatch (LIMIT_DAMAGE) | `OnSever.cpp:25390` | Log 8500/4 |
| AoE `Power >= 1000` | `Svr_Damge.cpp:741` | `DisconnectUser`, log 1830 |

---

## 21. Skill Cast Sequencing Diagram

```
Player activates continuous skill
    │
    ▼ SendProcessSKillToServer() [netplay.cpp:10401]
    │  WParam = skillCode | (point<<8)
    │  LParam = dm_GetCommandChkSum(...)
    │  dm_EncodePacket()
    │
    ├──PROCESS_SKILL2 (0x50320A30)──► Area Server [OnSever.cpp:25262]
    │                                  dm_DecodePacket → chksum verify
    │                                  ▼ rsRecvProcessSkill [OnSever.cpp:31254]
    │                                    Set skill time/param on rsPLAYINFO
    │                                    Party skills: broadcast PARTY_SKILL
    │
    ├──PARTY_SKILL (0x50320A00)──► each party member's client
    │
    [Skill active: time field checked against dwPlayServTime in damage handlers]
    [EnchantWeapon: sets field on TARGET player's rsPLAYINFO via SParam serial lookup]
    │
    ▼ Player cancels skill or dies
    │
    ├──CANCEL_SKILL (0x50320A10)──► Area Server [OnSever.cpp:25290]
    │                                ▼ rsCancelSkill [OnSever.cpp:31075]
    │                                  WParam=0: zero all skill time fields
    │                                  Per-skill WParam: clear specific skill
    │
    [On death: DEAD_USER triggers rsCancelSkill with WParam=0 at OnSever.cpp:25355]
```

---

## 22. Known Issues and Dead Code

1. **`smTRANSCODE_PRIMEITEM_DATA4` handler is dead**: The `rsRecvGameServer_PrimeItem4` call is commented out at `OnSever.cpp:25659–25661`. Any Vampiric Cuspid EX item logic using opcode `0x50320036` as `PRIMEITEM_DATA4` routes to the skill-delay handler instead (§10).

2. **`Skil_RangeAttack` old-format is disabled client-side**: Hard `quit=1; return TRUE` at `netplay.cpp:8187–8188`. Old-format `SKIL_ATTACKDATA` vs-monster send never executes. Active path is `dm_SendTransRangeDamage` → `RANGE_DAMAGE`.

3. **`QuickSendTransAttack` old-format is disabled client-side**: Hard `quit=1; return TRUE` at `netplay.cpp:8546–8548`. The old `ATTACKDATA` path is client-dead. Active path is `dm_SendTransDamage` → `ATTACK_DAMAGE`.

4. **Combat packet encoding is static**: `dm_EncodePacket`/`dm_DecodePacket` is the only encoding path; the server cannot push replacement encoders.

5. **Vampiric Cuspid EX time tracking broken**: `rsPLAYINFO` field `dwTime_PrimeItem_VampCuspid_EX` exists and is set by the item handler, but the S→C send uses opcode `0x50320036` which the server dispatch routes to `SKILLDELAY_DATA` handler. Vampiric Cuspid EX active-effect notification to the client is non-functional.

6. **`RecvRangeAttack_User` full PvP AoE handler** (`Svr_Damge.cpp:1173–~2200`): Large function (~1000 lines) with per-skill-code attack bonuses; full detail not traced in this document. Refer directly to source for individual skill-code branches.

7. **Healing opcode server-side senders** (`rsPlayHealing`, `rsPlayGrandHealing`, `rsPlayHolyMind` in `OnSever.cpp:24962–24980`): Exact `smTRANS_COMMAND` field mapping for these functions is not verified; assumed `WParam=HP_amount, LParam=MP_amount`.
