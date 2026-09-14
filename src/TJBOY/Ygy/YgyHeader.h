#pragma once
#ifndef __GLOBALHEADER_H__
#define __GLOBALHEADER_H__




#include <windows.h>

#if defined(PRISTON_ENABLE_LEGACY_VOICE_CHAT) && defined(_WIN32)
#define VOICE_CHAT
#include "memmap/memmap.h"
#include "Packet/PacketStruct.h"
#include "Packet/Packet.h"
#include "Process/Process.h"
#include "Util.h"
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