//######################################################################################
//작 성 일 : 2004-03-04 오전 11:10:56
//리 턴 값 :
//설    명 :
//작 성 자 : 오 영 석
//######################################################################################
#pragma once

//
extern int				g_iFzmCursorFocusGame;

extern int				g_iFzmCursorPosX;
extern int				g_iFzmCursorPosY;
extern int				g_FzmMouseButton[3];


//
extern void CreateBeforeFullZoomMap(void);

extern void DrawFzmImage( int dest_x, int dest_y, UiImageHandle image, int x, int y, int width, int height, bool useColorKey );
extern void DrawFzmBackToTexture2D( Priston::Render::TextureReference *hTexHandle, int X, int Y, int Angle, int HalfSize, int Blend );

extern int  SetFullZoomMap(int IsSet);
extern void DrawFullZoomMapCharPos(void);
extern void DrawFullZoomMap(void);
extern void MainFullZoomMap(void);
extern int  KeyFullZoomMap( WPARAM wParam );


