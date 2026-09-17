//#define _LANGUAGE_KOREAN

//#define	_LANGUAGE_CHINESE
//#define	_LANGUAGE_CHINESE_FIELDLEVEL

//#define _LANGUAGE_JAPANESE
//#define _LANGUAGE_JAPANESE_FIELDLEVEL

//#define _LANGUAGE_JAPANESE_RING

//#define _LANGUAGE_TAIWAN

#ifndef _LANGUAGE_ENGLISH
#define _LANGUAGE_ENGLISH			 //�ʸ��������Ͻ� ���� �ּ� Ǯ��
#endif
//#define _LANGUAGE_PHILIPIN
//#define _LANGUAGE_PHILIPIN_FIELDLEVEL
#ifndef _LANGUAGE_ENGLISH_FIELDLEVEL
#define _LANGUAGE_ENGLISH_FIELDLEVEL
#endif

//#define _LANGUAGE_THAI
//#define _LANGUAGE_THAI_FIELDLEVEL		//���̾�2�� ���̽� ������
//#define _LANGUAGE_THAI_DELETE_RING
//#define _LANGUAGE_THAILOW				//�±��� ��Ŷ ���� Ƚ���� ���δ�.(����)
//#define _LANGUAGE_THAI_RING			//����ġ �̺�Ʈ �߶�Ÿ�� ���� �̺�Ʈ�� �����ؼ� �����(����)

//#define _LANGUAGE_VEITNAM
//#define _LANGUAGE_VEITNAM_FIELDLEVEL

//#define _LANGUAGE_ARGENTINA
//#define _LANGUAGE_ARGENTINA_FIELDLEVEL

//#define	_LANGUAGE_BRAZIL
//#define	_LANGUAGE_BRAZIL_FIELDLEVEL
//#define	_LANGUAGE_BRAZIL_FIELDLEVEL_CLOSE
//#define	_FINDHACK_IN_USER

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Ŭ���̾�Ʈ�� �α��� �ϸ鼭 �޴� ������ ���Ϸ� ����Ѵ�.
//#define  _LOG_
//#define szLOG_FILENAME "_log_.txt"

#if defined (_LOG_)
#include "stdio.h"
#define MAKELOG(description)					\
{												\
	FILE *fpc_log = NULL;						\
	fpc_log = fopen(szLOG_FILENAME,"a+t");		\
	if( fpc_log != NULL )						\
	{											\
		fprintf(fpc_log,"\n %s",(description)); \
		fclose(fpc_log);						\
		fpc_log = NULL;							\
	}											\
}
#else
#define MAKELOG(desciption)
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//â��� ����(�ʸ��� �Ϲ�����/��Ʈ��/�߱�/����)
#ifdef _LANGUAGE_VEITNAM
#define	_LANGUAGE_WINDOW	//��Ʈ��
#define	LOG_THE_PK
#else
#ifdef _LANGUAGE_ENGLISH
#define	_LANGUAGE_WINDOW	//����, �ʸ���
#else
#ifdef	_LANGUAGE_CHINESE	//�߱�
#define	_LANGUAGE_WINDOW
#else

#endif
#endif
#endif

#ifdef	_LANGUAGE_PHILIPIN
#define _DEATH_PANALTY			//(�ʸ��� �׻�/ Ÿ������ �������Ƽ�ø�)
#endif

//#define _DELETE_FUCKIN_ITEM		// �ӽ� ������ ����(OA121, OR121) �׽�Ʈ��

//#define	_DELETE_RING			//(�±�/�Ϻ�)

//#define	_BEGINNER_EVENT			//(�Ϻ� �ʺ�����Ʈ �߰�������)

//�߱��� ȫ�� ���� ( Ÿ�̿� ����� ���� ���� )
//#define _LANG_HONGKONG

#define	ATTACK_RATE		70	// ������̴�. 100���Ϸ�(�ʸ��� 25%) //  �庰 - ���� ���ݷ� ����
#define	DEFENSE_RATE	80	// ��

// �߱��� IME

#ifdef	_LANGUAGE_CHINESE
#define	_IME_ACTIVE
#endif

//smd ������ŷ ����
//#define _CHECK_MESH		//���� �ӽ� ��Ʈ���� ������


//�޸� ��ȣ ��� ����  // playsub.cpp���� #define	PLAYSUB_CHECKRESULT		�ڵ尪 ����� ���	
//#define	_SET_PROCTECT_MEM2

//���ο� ģ�� Ʈ���̵� ����
#define	_NEW_PARTRADE


//����� ��� ����� ���(GM ����)
#define	_WINMODE_DEBUG	// ���� ���ϰ� GM�� Ŭ���̾�Ʈ ���鶧�� �ּ��� Ǯ���ְ� �����. ���� �������� '//' ���ش�.



//�׼� ������
//#define	_TEST_SERVER

#ifdef	_LANGUAGE_CHINESE		//C7
#define	_PACKET_PASS_XOR	0xAE
#endif

#ifdef	_LANGUAGE_TAIWAN		//0x57
#define	_PACKET_PASS_XOR	0xCA
#endif

#ifdef	_LANGUAGE_ENGLISH
#define	_PACKET_PASS_XOR	0xED
#endif

#ifdef	_LANGUAGE_BRAZIL		
#define	_PACKET_PASS_XOR	0x6E
#endif

#ifdef	_LANGUAGE_ARGENTINA
#define	_PACKET_PASS_XOR	0x7A
#endif

#ifdef	_LANGUAGE_THAI
#define	_PACKET_PASS_XOR	0x6A
#endif

//64��Ʈ ����ġ ����
#define	_MODE_EXP64



#define	_SECURITY_UPDATE

#ifdef	_LANGUAGE_ENGLISH		//C7
#define _QUEST_CHAOS_WING
#define _ON_PRIVATE_SHOP
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define	_ON_MAP
#define	_ON_PET
#define	_CUSTOM_FONT
#endif

//�߱�
#ifdef	_LANGUAGE_CHINESE		//C7
#define _QUEST_CHAOS_WING
#define _ON_PRIVATE_SHOP
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define	_ON_MAP
#define	_ON_PET
#endif

#ifdef	_LANGUAGE_THAI			//C7
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define	_ON_MAP
#define _ON_PRIVATE_SHOP
#define	_ON_PET
#define _QUEST_CHAOS_WING
#define	_CUSTOM_FONT
#endif

#ifdef	_LANGUAGE_JAPANESE		//0x57
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define _QUEST_CHAOS_WING
#define	_ON_MAP
#define _ON_PRIVATE_SHOP
#define	_ON_PET
#endif

#ifdef	_LANGUAGE_KOREAN		//0x57
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define _QUEST_CHAOS_WING
#define	_ON_MAP
#define _ON_PRIVATE_SHOP
#define	_ON_PET
#endif

#ifdef	_LANGUAGE_BRAZIL
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
//#define _QUEST_CHAOS_WING
#define	_ON_MAP
#define _ON_PRIVATE_SHOP
#define	_ON_PET
#endif

#ifdef	_LANGUAGE_ARGENTINA
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
//#define _QUEST_CHAOS_WING
#define	_ON_MAP
#define _ON_PRIVATE_SHOP
#define	_ON_PET
#endif

#ifdef _LANGUAGE_VEITNAM
#define _LANGUAGE_ENGLISH_NEXTUP    //������ ������
#define _QUEST_CHAOS_WING
#define _ON_PRIVATE_SHOP
#define	_ON_MAP
#define	_ON_PET
#endif
