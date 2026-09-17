#include "serialization/ZeroRunCodec.h"

#include <cstring>


int EecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int size , int DestSize )
{
	int EncCounter;
	int cnt;
	int Counter;
	int pSet;
	BYTE c1,c2;
	int lsize;

	Counter = 0;
	EncCounter = 4;
	lsize = size-1;

	while(1) {		
		if ( Counter>=size ) break;
		if ( EncCounter>=DestSize ) break;

		c1 = lpSrcData[Counter];
		if ( Counter<lsize ) c2 = lpSrcData[Counter+1];
		else c2 = c1;

		if ( c1==0 && c2==0 ) {
			// 0 반복 횟수 구하여 압축
			for(cnt=0;cnt<0x7F;cnt++) {
				if ( Counter>=size ) break;
				if ( lpSrcData[Counter]!=0 ) break;
				Counter++;
			}
			if ( EncCounter>=DestSize ) break;
			lpDestData[EncCounter++]=cnt|0x80;
		}
		else {
			// 0이 아닌 데이타 반복 횟수 구하여 압축
			pSet = EncCounter;
			EncCounter++;

			for(cnt=0;cnt<0x7F;cnt++) {

				c1 = lpSrcData[Counter];
				if ( Counter<lsize ) c2 = lpSrcData[Counter+1];
				else c2 = c1;

				if ( Counter>=size ) break;
				if ( EncCounter>=DestSize ) break;
				if ( c1==0 && c2==0 ) break;
				lpDestData[EncCounter++]=lpSrcData[Counter++];
			}
			lpDestData[pSet]=cnt;
		}
	}

	//맨처음 DWORD는 압축된 길이
	((int *)lpDestData)[0] = EncCounter;

	return EncCounter;
}

int DecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int dCount )
{
	if(!lpSrcData || !lpDestData || dCount < 0)
		return 0;

	int size = 0;
	std::memcpy(&size, lpSrcData, sizeof(size));
	if(size < static_cast<int>(sizeof(size)) || size > 0x7FFFF)
		return 0;

	int counter = sizeof(size);
	int decoded = 0;
	while(counter < size)
	{
		const BYTE control = lpSrcData[counter++];
		const int length = control & 0x7F;
		if(control & 0x80)
		{
			for(int index = 0; index < length; ++index)
			{
				if(decoded >= dCount)
					return counter;
				lpDestData[decoded++] = 0;
			}
		}
		else
		{
			if(length > size - counter)
				return 0;
			for(int index = 0; index < length; ++index)
			{
				if(decoded >= dCount)
					return counter;
				lpDestData[decoded++] = lpSrcData[counter++];
			}
		}
	}
	return counter == size ? counter : 0;
}


int DecodeCompress( BYTE *lpSrcData , BYTE *lpDestData )
{
	return DecodeCompress(lpSrcData, lpDestData, 0x7FFFF);
}

//데이타 압축 ( Z/NZ 방식 )
int EecodeCompress( BYTE *lpSrcData , BYTE *lpDestData , int size )
{
	return EecodeCompress( lpSrcData , lpDestData , size , 0x7FFFF );
}
