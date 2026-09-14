#pragma once

#include <windows.h>

// Stable sound-slot contract used by the original client.
#define NUM_SOUNDS 1700

extern char sangJuWav[NUM_SOUNDS][64];
extern char *sangJuWav2[NUM_SOUNDS];
extern int sangJuWav_F[NUM_SOUNDS];
extern BOOL wav_opt;
extern BOOL g_bSoundPresent;
extern BOOL g_bSoundPaused;

BOOL InitDX_Wav(HWND window);
void TermDX_Wav();
BOOL StopAllWav();

BOOL CreateBufferFromWaveFile(const char *fileName, DWORD buffer);
BOOL CreateBufferFromWaveFile2(const char *fileName, int buffer);
BOOL CreateBufferFromWavBUF(unsigned char *waveBuffer, unsigned int buffer);
BOOL sBufferClear(int buffer);

BOOL PlayWav(DWORD sound, DWORD flags = 0, DWORD volume = 400, DWORD frequency = 2205);
BOOL PlayWav2(DWORD sound, DWORD flags = 0, DWORD volume = 400, DWORD frequency = 2205);
BOOL PlayWav3(DWORD sound, DWORD flags = 0, DWORD volume = 400, DWORD frequency = 2205, DWORD pan = 400);
BOOL PlayWav_VolChange(DWORD sound, DWORD volume = 400);
BOOL PlayWav_FrequencyChange(DWORD sound, DWORD frequency = 2205);
BOOL PlayWav_PanChange(DWORD sound, DWORD pan = 400);
BOOL IsPlayWav(DWORD sound);
BOOL StopWav(int sound);

BOOL InitDX_Wav2(HWND window);
void TermDX_Wav2();
void allWAVE_playORstop(int flag);
BYTE getmouTH();

int BackMusic_Load(int stageNumber);
void BackMusicPlay();
void BackMusicClr();
void BackMusic_Stop();

BOOL Init_BGM(HWND window);
void Uninit_BGM();
BOOL OpenBGM(const char *fileName);
void PlayBGM();
void StopBGM();
void SetVolumeBGM(DWORD volume);

void InitDirectSound();
int isPlaying(int sound);

#define WAV_READY() PlayWav(1)
#define WAV_CLOCK() PlayWav(2)
#define WAV_SEND() PlayWav(3)
#define WAV_CLEAVE() PlayWav(4)
#define WAV_DRAP() PlayWav(5)
#define WAV_BANSA() PlayWav(6)
#define WAV_VICTOR1() PlayWav(7)
#define WAV_VICTOR2() PlayWav(8)
#define WAV_LOSS1() PlayWav(9)
#define WAV_LOSS2() PlayWav(10)
#define WAV_LOSS3() PlayWav(11)
#define WAV_LOSS4() PlayWav(12)
#define WAV_ENBALL1() PlayWav(13)
#define WAV_ENBALL2() PlayWav(14)
#define WAV_BALLDOWN1() PlayWav(15)
#define WAV_BALLDOWN2() PlayWav(16)
#define WAV_LINEDOWN() PlayWav(17)
#define WAV_JOJUN() PlayWav(18)
#define WAV_WIN_M() PlayWav(19)
#define WAV_LOSE_M() PlayWav(20)
