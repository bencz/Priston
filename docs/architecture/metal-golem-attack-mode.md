# Metal Golem default attack mode

The Metal Golem previously spawned in manual mode (`HoSkillMode == 0`).
In this mode, the server only selects the owner's current attack target.
Read-only observation of the running server confirmed that it acquired that
target and entered `CHRMOTION_STATE_ATTACK` after the owner attacked. The user
confirmed this behavior and requested attacks without having to attack first.

Player-summoned Metal Golems now start in automatic mode (`HoSkillMode == 1`).
The existing server AI selects nearby enemies within sight, preserving its
distance, friendly-summon, clan, and owner-following checks. No asset, animation,
damage, packet-layout, or rendering changes are needed.

The client initializes the corresponding tooltip mode to Auto and resets it to
Auto on each cast, matching the server. Double-clicking the active skill icon
still switches between Manual and Auto. Fire Elemental and Wolverine retain
their existing defaults.

Validation: Release x64 client/server builds succeeded on Windows (DX11) and
Linux (OpenGL). Existing CTest suites passed: 25/25 on Windows and 47/47 on Linux.
The user also confirmed that the rebuilt client/server allow the Golem to start
combat without the owner attacking first.

Manual regression checks: summon near an enemy without attacking; verify acquisition,
attack animation and damage. Toggle to Manual and summon again; the new Golem
and tooltip should return to Auto.
