#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "presentation/audio/effectsnd.h"
#include "Sound/Dxwav.h"

#include <SDL.h>
#include <iostream>
#include <stdexcept>

extern int PlayingBgmNum;
extern int LastMusicVolume;
extern char* szMusicFile[];

namespace
{
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

void Tick(DWORD now)
{
    dwPlayTime = now;
    BGM_Main();
}
}

int RunBgmTransitionTests()
{
    // Exercise the real game transition and decoder/mixer, with no sound device
    // or network requirement. No assets or configuration files are rewritten.
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    Require(Init_BGM(nullptr) != FALSE, "Cannot initialize dummy BGM device");
    smConfig.BGM_Mode = 1;
    Require(PlayBGM_Direct(BGM_CODE_FOREST) != FALSE, "Forest track did not load");
    Tick(100);
    Require(ChangeBGM(BGM_CODE_TOWN2) != FALSE, "Town transition did not start");
    Tick(3690);
    Require(LastMusicVolume == 1, "Fade did not reach its last volume step");
    Tick(3700);
    Require(PlayingBgmNum == BGM_CODE_TOWN2 && LastMusicVolume == 360,
        "Ricarten inherited the nearly silent volume from the forest fade");

    Tick(4000);
    ChangeBGM(BGM_CODE_FOREST);
    Tick(5000);
    ChangeBGM(BGM_CODE_DUNGEON);
    Tick(7600);
    Require(PlayingBgmNum == BGM_CODE_DUNGEON && LastMusicVolume == 360,
        "New destination restarted the fade or kept the previous volume");
    Require(!ChangeBGM(9999) && !PlayBGM_Direct(12) && !ChangeBGM(-2),
        "Invalid or null-sentinel track index accepted");

    Tick(0);
    ChangeBGM(BGM_CODE_FOREST);
    Tick(3600);
    Require(PlayingBgmNum == BGM_CODE_FOREST, "A fade starting at clock zero never completed");
    Tick(0xfffffff0u);
    ChangeBGM(BGM_CODE_TOWN2);
    Tick(static_cast<DWORD>(0xfffffff0u + 3600u));
    Require(PlayingBgmNum == BGM_CODE_TOWN2 && LastMusicVolume == 360,
        "Clock wrap broke transition");

    char* original = szMusicFile[BGM_CODE_FOREST];
    char missing[] = "__missing_bgm_transition_fixture__.wav";
    szMusicFile[BGM_CODE_FOREST] = missing;
    const int failed = PlayBGM_Direct(BGM_CODE_FOREST);
    szMusicFile[BGM_CODE_FOREST] = original;
    Require(!failed && PlayingBgmNum == -1, "Missing music was reported as playing");
    Require(ChangeBGM(BGM_CODE_FOREST) != FALSE, "Failed destination could not be retried");
    Tick(dwPlayTime + 3600u);
    Require(PlayingBgmNum == BGM_CODE_FOREST && LastMusicVolume == 360,
        "Recovering the same destination did not restore playback");

    ChangeBGM(-1);
    Tick(dwPlayTime + 3600u);
    Require(PlayingBgmNum == -1, "Stop request failed");
    PlayBGM_Direct(BGM_CODE_TOWN2);
    ChangeBGM(BGM_CODE_FOREST);
    smConfig.BGM_Mode = 0;
    Tick(dwPlayTime + 3600u);
    Require(PlayingBgmNum == -1, "Disabling BGM during fade started another track");
    Uninit_BGM();
    TermDX_Wav();
    std::cout << "BGM transition, volume, retargeting, failure and clock tests passed.\n";
    return 0;
}
