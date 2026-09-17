#pragma once

#include "platform/Types.h"

// Existing zero/nonzero run format. Function names and wire representation are preserved.
int EecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int size );
int DecodeCompress( BYTE *lpSrcData , BYTE *lpDestData );
int DecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int dCount );
int EecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int size , int DestSize );
