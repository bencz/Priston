#pragma once

#include "windows.h"

using HIMC = void*;
using HKL = std::uintptr_t;
using LPDWORD = DWORD*;

struct CANDIDATELIST
{
    DWORD dwSize;
    DWORD dwStyle;
    DWORD dwCount;
    DWORD dwSelection;
    DWORD dwPageStart;
    DWORD dwPageSize;
    DWORD dwOffset[1];
};
using LPCANDIDATELIST = CANDIDATELIST*;

struct CANDIDATEFORM
{
    DWORD dwIndex;
    DWORD dwStyle;
    POINT ptCurrentPos;
    RECT rcArea;
};

struct COMPOSITIONFORM
{
    DWORD dwStyle;
    POINT ptCurrentPos;
    RECT rcArea;
};

struct LOGFONT
{
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[32];
};

constexpr DWORD GCS_COMPREADSTR = 0x0001;
constexpr DWORD GCS_COMPREADATTR = 0x0002;
constexpr DWORD GCS_COMPREADCLAUSE = 0x0004;
constexpr DWORD GCS_COMPSTR = 0x0008;
constexpr DWORD GCS_COMPATTR = 0x0010;
constexpr DWORD GCS_COMPCLAUSE = 0x0020;
constexpr DWORD GCS_RESULTREADSTR = 0x0200;
constexpr DWORD GCS_RESULTREADCLAUSE = 0x0400;
constexpr DWORD GCS_RESULTSTR = 0x0800;
constexpr DWORD GCS_RESULTCLAUSE = 0x1000;

constexpr DWORD IME_CMODE_ALPHANUMERIC = 0x0000;
constexpr DWORD IME_CMODE_NATIVE = 0x0001;
constexpr DWORD IME_CMODE_KATAKANA = 0x0002;
constexpr DWORD IME_CMODE_LANGUAGE = 0x0003;
constexpr DWORD IME_CMODE_FULLSHAPE = 0x0008;
constexpr DWORD IME_SMODE_PHRASEPREDICT = 0x0008;
constexpr DWORD IME_PROP_CANDLIST_START_FROM_1 = 0x0040;
constexpr DWORD IGP_PROPERTY = 0x00000004;

constexpr WPARAM IMN_CHANGECANDIDATE = 0x0003;
constexpr WPARAM IMN_SETCONVERSIONMODE = 0x0006;
constexpr WPARAM IMN_SETSENTENCEMODE = 0x0007;
constexpr WPARAM IMN_SETOPENSTATUS = 0x0008;
constexpr WPARAM IMN_OPENCANDIDATE = 0x0005;

constexpr DWORD CFS_DEFAULT = 0x0000;
constexpr DWORD CFS_RECT = 0x0001;
constexpr DWORD CFS_POINT = 0x0002;
constexpr DWORD CFS_CANDIDATEPOS = 0x0040;
constexpr UINT KLF_ACTIVATE = 0x00000001;

constexpr BYTE OUT_TT_ONLY_PRECIS = 7;
constexpr BYTE FF_ROMAN = 16;

HIMC ImmGetContext(HWND window);
BOOL ImmReleaseContext(HWND window, HIMC context);
LONG ImmGetCompositionString(HIMC context, DWORD index, void* buffer, DWORD capacity);
DWORD ImmGetCandidateList(HIMC context, DWORD index, CANDIDATELIST* list, DWORD capacity);
DWORD ImmGetCandidateListCount(HIMC context, DWORD* count);
BOOL ImmGetConversionStatus(HIMC context, DWORD* conversion, DWORD* sentence);
BOOL ImmSetConversionStatus(HIMC context, DWORD conversion, DWORD sentence);
BOOL ImmGetOpenStatus(HIMC context);
BOOL ImmSetOpenStatus(HIMC context, BOOL open);
UINT ImmGetDescription(HKL layout, char* description, UINT capacity);
DWORD ImmGetProperty(HKL layout, DWORD index);
BOOL ImmSetCandidateWindow(HIMC context, const CANDIDATEFORM* form);
BOOL ImmSetCompositionWindow(HIMC context, const COMPOSITIONFORM* form);
BOOL ImmSetCompositionFont(HIMC context, const LOGFONT* font);
BOOL ImmSimulateHotKey(HWND window, DWORD hotKey);
BOOL GetKeyboardLayoutName(char* name);
HKL LoadKeyboardLayout(const char* name, UINT flags);
