#pragma once

#include <windows.h>

// Stable sound-slot contract used by the original client.
#define NUM_SOUNDS 4096

extern char sangJuWav[NUM_SOUNDS][64];
extern char *sangJuWav2[NUM_SOUNDS];
extern int sangJuWav_F[NUM_SOUNDS];
extern BOOL g_bSoundPresent;

void TermDX_Wav();
BOOL StopAllWav();

// Replaces the slot's sound with the file's, read and decoded on a job (false if the file cannot be opened); a play
// of the slot meanwhile starts once it is loaded.
BOOL CreateBufferFromWaveFile2(const char *fileName, int buffer);

// A slot never loaded is read from sangJuWav on a job: the play starts once loaded if that took under 250 ms.
BOOL PlayWav(DWORD sound, DWORD flags = 0, DWORD volume = 400, DWORD frequency = 2205);
BOOL PlayWav2(DWORD sound, DWORD flags = 0, DWORD volume = 400, DWORD frequency = 2205);
BOOL PlayWav_VolChange(DWORD sound, DWORD volume = 400);
// Playing, or waiting for its sound to load to play.
BOOL IsPlayWav(DWORD sound);
BOOL StopWav(int sound);

BOOL InitDX_Wav2(HWND window);
void TermDX_Wav2();

BOOL Init_BGM(HWND window);
void Uninit_BGM();
// Opens the music to stream it from its file: only its header is read here.
BOOL OpenBGM(const char *fileName);
void PlayBGM();
void StopBGM();
void SetVolumeBGM(DWORD volume);

void InitDirectSound();
int isPlaying(int sound);
