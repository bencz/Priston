/*----------------------------------------------------------------------------*
*		신규 튜토리얼 퀘스트 보상아이템 주기			
*-----------------------------------------------------------------------------*/
	switch( lpTransCommand->WParam )
	{
		//피곤한 창고지기
		case HAQUEST_CODE_ELEMENTARY_A:
			if ( lpTransCommand->LParam==1 )
			{
				rsPutItem( lpPlayInfo , sinQT1|sin15 );			//빵 준다
			}

			if ( lpTransCommand->LParam==2 ) {					//보상 아이템 직업 별로 지급
				dwItemCode = 0;

				switch( lpPlayInfo->smCharInfo.JOB_CODE )
				{
				case JOBCODE_MECHANICIAN:
					dwItemCode = sinWC1|sin02;					
					break;
				case JOBCODE_FIGHTER:
					dwItemCode = sinWA1|sin02;					
					break;
				case JOBCODE_PIKEMAN:
					dwItemCode = sinWP1|sin02;					
					break;
				case JOBCODE_ARCHER:
					dwItemCode = sinWS1|sin02;
					break;
				case JOBCODE_KNIGHT:
					dwItemCode = sinWS2|sin02;				
					break;
				case JOBCODE_ATALANTA:
					dwItemCode = sinWT1|sin02;			
					break;
				case JOBCODE_PRIESTESS:
					dwItemCode = sinWM1|sin01;		
					break;
				case JOBCODE_MAGICIAN:
					dwItemCode = sinWM1|sin01;		
					break;
				case JOBCODE_ASSASSIN:
					dwItemCode = sinWD1|sin02;
					break;
				case JOBCODE_SHAMAN:
					dwItemCode = sinWN1|sin01;
					break;
				case JOBCODE_MARTIALARTIST:
					dwItemCode = sinWV1|sin02;
					break;
				}
				if ( dwItemCode )
				{
					rsPutItem( lpPlayInfo , dwItemCode ,lpPlayInfo->smCharInfo.JOB_CODE);
				}
			}
			break;
		//두려운 기운
		case HAQUEST_CODE_ELEMENTARY_B:
			if ( lpTransCommand->LParam==2 ) {   //보상 아이템 암릿 
				rsPutItem( lpPlayInfo ,sinOA2|sin02,lpPlayInfo->smCharInfo.JOB_CODE);

			}
			break;
		//사탕 배달
		case HAQUEST_CODE_ELEMENTARY_C:
			if ( lpTransCommand->LParam==1 )  //사탕을 주다.
			{
				rsPutItem( lpPlayInfo ,sinQT1|sin14);
			}
			if ( lpTransCommand->LParam==2 )  //보상 아이템 물약
			{
				rsPutItem( lpPlayInfo ,sinPL1|sin01,10);   //생
				rsPutItem( lpPlayInfo ,sinPS1|sin01,10);   //근
				rsPutItem( lpPlayInfo ,sinPM1|sin01,10);   //기

			}
			break;
		//고블린 동산
		case HAQUEST_CODE_ELEMENTARY_D:
			if ( lpTransCommand->LParam==2 )  //보상 아이템 젬  
			{
				rsPutItem( lpPlayInfo ,sinOA1|sin06,lpPlayInfo->smCharInfo.JOB_CODE);   //젬 아뮬렛
				rsPutItem( lpPlayInfo ,sinOR1|sin06,lpPlayInfo->smCharInfo.JOB_CODE);   //젬링
				rsPutItem( lpPlayInfo ,sinOR1|sin06,lpPlayInfo->smCharInfo.JOB_CODE);   //젬링			
			}
			break;
		//언데드의 위협
		case HAQUEST_CODE_ELEMENTARY_E:
			if ( lpTransCommand->LParam==2 ) {  //보상 아이템 포스 
				rsPutItem( lpPlayInfo ,sinFO1|sin04);   //스파키 포스
				rsPutItem( lpPlayInfo ,sinFO1|sin04);   //스파키 포스
			}
			break;
		//외눈박이 괴물
		case HAQUEST_CODE_ELEMENTARY_F:
			if ( lpTransCommand->LParam==2 )  //보상 아이템 물약
			{
				rsPutItem( lpPlayInfo ,sinPL1|sin03,20);   //생
				rsPutItem( lpPlayInfo ,sinPS1|sin03,20);   //근
				rsPutItem( lpPlayInfo ,sinPM1|sin03,20);   //기
			}
			break;
		//잃어버린 망치
		case HAQUEST_CODE_ELEMENTARY_G:
			if ( lpTransCommand->LParam==2 )  //보상 아이템 포스
			{
				rsPutItem( lpPlayInfo ,sinFO1|sin06);   //트랜스 포스
				rsPutItem( lpPlayInfo ,sinFO1|sin06);   //트랜스 포스

			}

			break;
		case HAQUEST_CODE_FURYOFPHANTOM:
			if ( lpTransCommand->LParam==2 )
			{
				dwItemCode = Priston::FuryOfPhantomQuest::Weapon( lpTransCommand->SParam );
				if ( dwItemCode )
					rsPutItemUnique( lpPlayInfo , dwItemCode , lpPlayInfo->smCharInfo.JOB_CODE , ITEM_UNIQUE_CODE_QUEST );
			}
			break;
	}

	//lpPlayInfo->dwHaQuestItemCount ++;
