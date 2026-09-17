# Removal of obsolete anti-cheat integrations

After validating Quit Game, the proprietary XTrap, XignCode,
nProtect/GameGuard and nSprite integration code was removed from client and server sources.
These SDKs were already disabled in the active Windows x64 and Linux builds.

Removed code includes SDK includes/library pragmas, startup/heartbeat/shutdown
calls, configuration switches, conditional player state, packet declarations,
dispatch handlers, legacy log messages and commented SDK configurations.
The old window/process/module scanners (`cracker.cpp`, `cracker.h`,
`checkdll.cpp`) were not built and have also been deleted. Their unused
server scanner-list producer, configuration reader and packet types were
removed along with the no-op receive cases.

Existing packet numbers have not been renumbered or reused. Character/item
serialization and the active save/login/gameplay packets are unchanged. Removed
configuration fields belonged to the in-memory `rsSERVER_CONFIG`; its text
configuration reader no longer interprets the obsolete protection settings.

Authoritative server checks for character state, inventory consistency, trade,
damage and packet validity remain. Some legacy names such as `HackTrap` and
`RecordHackLogFile` belong to those active game checks, not to the removed SDKs.
Removing them indiscriminately would change gameplay and persistence behavior.

Historical architecture documents and `LegacySourceMap.json` still describe
the original imported tree. They are historical records, not active source or
build dependencies.
