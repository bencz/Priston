#pragma once

int F_Melee_Mastery();		//밀리 마스터리 
int F_Fire_Attribute();		//파이어 어트리뷰트 
int F_Raving();				//레이빙 
int F_Impact();				//임펙트 
int F_Triple_Impact();		//트리플 임펙트 
int F_Brutal_Swing();		//부루탈 스윙
int F_Roar();				//로어 
int F_RageOfZecram();		//레이지 오브 자크람
int F_Concentration();		//컨센트레이션
int F_Avanging_Crash();		//어벤징 크래쉬
int F_Swift_Axe();			//스위푸트엑스
int F_Bone_Crash();			//본 크래쉬
int F_Destoryer();          //디스토리어
int F_Berserker();          //버서커
int F_Cyclone_Strike();     //싸이클론 스트라이크
int F_Boost_Health();       //부스트 헬스
int F_Down_Hit();
int F_Power_Dash();
int F_Mortal_Blow();
int F_Bloody_Berserker();

// The life each landed Raving strike costs: UseLife percent (to a tenth) of the most life.
int RavingLifeCost( int point , int maxLife );
