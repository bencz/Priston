# Grand Smash: missing material after effect directory enumeration

The Windows client crash reproduced on 2026-09-17 after casting Grand Smash.
The matched executable/map and WER dump identify
`AssaSkillWeaponMotionBlur::Start` + `0x83` (RVA `0x8fd33`). The faulting
instruction dereferences the null result of
`AssaSearchRes("ft3_boneCrash.bmp", SMMAT_BLEND_LAMP)`.

The BMP exists at `Effect/AssaEffect/Skill3Texture/ft3_boneCrash.bmp`, but the
dump's 193-entry Assa resource catalog contains no `Skill3Texture` entries.
The startup loading log confirms that omission. This crash does not occur
inside Lua execution.

`ExistAseFile` used an uninitialized extension buffer while examining directory
entries, including `.` and `..`. After it returned from a directory containing
SMD files, the next invocation could reuse `smd` from the stack and report that
a texture-only directory also contained models. `LoadResFile` then deliberately
skipped that directory's BMP/TGA files. An isolated copy of the original scanner
reproduced `models=true, textures=true` when alternating the real `Skill3Mesh`
and `Skill3Texture` directories.

The scanner now skips directories, takes an extension only from the current
filename, handles failed enumeration and closes the search handle on every
successful-open path. It was extracted into `EffectResourceFiles.cpp` so the
same implementation can be tested independently. The surrounding resource
walker also handles invalid searches and initializes its extension buffer.

Grand Smash checks a missing material before dereferencing it and expires the
unavailable visual effect safely. The normal path still loads the original
material. On the rebuilt client, `AssaLoadingFile.txt` now includes
`Skill3Texture/ft3_boneCrash.bmp` and the other texture files from that folder.

`effect-resource-files` repeatedly scans model, texture-only, empty and missing
directories, including a directory whose name ends in `.smd`, extensionless
files, and mixed-case ASE/SMD extensions. It covers 1,000 alternating cycles.
The shared fix applies to Windows and Linux; it does not depend on DX11 or
OpenGL behavior.

Validation: Windows x64 Release passed 25/25 tests; Linux x64 Release/OpenGL
passed 47/47, including 18 GPU-labelled tests. The user then cast Grand Smash
in-game with the rebuilt client and confirmed that it worked without crashing.
