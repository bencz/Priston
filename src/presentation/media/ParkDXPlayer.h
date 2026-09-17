#pragma once
#ifndef __PARKDXPLAYER_H__
#define __PARKDXPLAYER_H__

#include <windows.h>
#include <memory>

class CParkPlayer
{
public:
	CParkPlayer();
	~CParkPlayer();
	CParkPlayer(const CParkPlayer&) = delete;
	CParkPlayer& operator=(const CParkPlayer&) = delete;

	void InitPlayer();
	BOOL LoadPlayerFile(HWND playWindow, char* fileName);
	void PlaySize(int x, int y, int cx, int cy);
	void PlayPlayer();
	void StopPlayer();
	void Present();

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};
#endif

extern CParkPlayer ParkDXPlay;
