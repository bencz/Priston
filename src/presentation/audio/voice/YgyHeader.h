#pragma once
#ifndef __GLOBALHEADER_H__
#define __GLOBALHEADER_H__




#include <windows.h>

#if defined(PRISTON_ENABLE_LEGACY_VOICE_CHAT) && defined(_WIN32)
#define VOICE_CHAT
#include "presentation/audio/voice/memmap/memmap.h"
#include "presentation/audio/voice/Packet/PacketStruct.h"
#include "presentation/audio/voice/Packet/Packet.h"
#include "presentation/audio/voice/Process/Process.h"
#include "presentation/audio/voice/Util.h"
#endif

#ifndef __YOUDEBUG
#define __YOUDEBUG
#endif

extern BOOL bCheckClan;  

/*
#ifndef CLANLIST_DEBUG
#define CLANLIST_DEBUG
#endif
*/
#endif