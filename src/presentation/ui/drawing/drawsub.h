#ifndef	_DRAWSUB_HEADER

#define _DRAWSUB_HEADER

#include <vector>

#define	dsARRAY_LEFT	0
#define	dsARRAY_TOP		0
#define	dsARRAY_RIGHT	1
#define	dsARRAY_BOTTOM	2


extern int	dsDrawOffsetArray;

extern int	dsDrawOffset_X;
extern int	dsDrawOffset_Y;


int dsTextLineOut( HDC hdc , int x, int y, LPCTSTR lpszString , int nCount );		//문자열 출력
class UiTextLabel;
// The same text into a label (RenderDevice::DrawUiTextLabel), with the same draw offset.
int dsTextLineOut( UiTextLabel &label , int x, int y, LPCTSTR lpszString , int nCount );
int dsGetDrawOffset( int *sx , int *sy );		//메뉴 좌표 보정
int dsMenuCursorPos( POINT *lpCursorPos , int Mode );	//메뉴커서 시물레이션

//색깔있는 상자 그린다
int dsDrawColorBox( DWORD Color ,int x, int y, int sizeX, int sizeY );
int dsDrawColorBoxFloat( DWORD Color ,float x, float y, float sizeX, float sizeY );

//그림 출력
int dsDrawTexImage( int Mat , int x, int y, int w, int h , DWORD Transp , int specular = 0);

int dsDrawTexImageFloat( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular =0 );
// The texture repeated repeatU by repeatV times over the rectangle (wrapped, point sampled): the image of that many
// whole copies drawn side by side, in one quad.
int dsDrawTexImageFloatTiled( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular ,
	float repeatU , float repeatV );
int dsDrawTexImageTiled( int Mat , int x, int y, int w, int h , int repeatU , int repeatV , DWORD Transp );
// A box of 16-pixel tiles: corners, edges and centre from materials (top-left, top, top-right, left, centre, right,
// bottom-left, bottom, bottom-right), each edge and the centre one quad repeating its tile; a box narrower than two
// tiles keeps one quad a tile, as drawn tile by tile.
struct TexBoxQuad
{
	int material, x, y, w, h, repeatU, repeatV;
};
void TexBoxQuads( const int ( &materials )[ 9 ] , int x, int y, int tilesX, int tilesY , std::vector<TexBoxQuad> &quads );
void dsDrawTexBox( const int ( &materials )[ 9 ] , int x, int y, int tilesX, int tilesY , DWORD Transp );

int dsDrawTexImage( int Mat, int x, int y, int w, int h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp);
int dsDrawTexImageFloat( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp);

int dsDrawTexImageFloatColor( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, DWORD dwColor );

#endif