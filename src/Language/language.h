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

// ���� ������ ���� nProtect ����(�����Ͻ� �ּ�ó�� �Ұ�)
//#define _nProtect_For_Debug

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

//����� - XignCode(Ŭ���̾�Ʈ)
//#define _XIGNCODE_CLIENT

//����� - XignCode(����)
// Xigncode removed: unsupported proprietary anti-cheat dependency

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

/*
#define _XTRAP_GUARD_4_

// Client Only
//#define _XTRAP_GUARD_4_CLIENT
// Server Only
#define _XTRAP_GUARD_4_SERVER

#ifdef _LANGUAGE_ENGLISH
#ifndef _LANGUAGE_PHILIPIN	// ����
//��������
//#define XTRAP_CONFIG_ARG "660970B4780BC97495046D9B49CFE86C26982C43E45EB71ED0EBD52B653028A4B5ED0F668266880479ED9823FEA453E5416381B615F50D6AFB14AE6F1CC4F2060F7D04245246E456FC27430F8D08395C0D626CD77F789837D3E3FE"
//#define XTRAP_CONFIG_ARG "660970B4780BC97495046D9B49CFE86C26982C43E45EB71ED0EBD52B653028A4B5ED0F668266880479ED9823FEA453E5416381B615F50D6AFB14AE6F1CC4F2060F7D04245246E455F424430F8309395FDA63F47655C2885B8F24CB52CD2077D5450754173004D064"
#define XTRAP_CONFIG_ARG "660970B4780BC97495046D9B49CFE862A0FBEEC020397AF4C5F5F7F0DCF06AC9DF6F6B8EFA87FEF21255E905DDB74729DF4187DB3ADFA693091D91520D705A2A0F7D04245246E403A925434DCE52760AC85982EDB4D41F3A3479AEF0760E08FB"      //ept Canada
#endif
#endif

#ifdef _LANGUAGE_PHILIPIN	// �ʸ���
#define XTRAP_CONFIG_ARG "660970B41809C97495046D9B49CFE86CC78E3473F9DBFC541E6EE5A7748E0A9E63F1D09E98040AA8FF77F824C5369AEF86BEB3C7CE78CE28060E0B1DC513F1190F7D04245246E403A925434DCE52760AC85982EDB4D41F3A3479AEF0760E28FBA4"      //PTP (Canada)
#endif

#ifdef _LANGUAGE_CHINESE	// �߱�
#define	XTRAP_CONFIG_ARG "660970B44809C974C2076D9B49CFE86CE7B6730B6592D6D043A7633F464B3148373E2AA62F794C9C3AC6A54F842114BDA9AA4686FDE775D7A7DF47E9E96170020F7D04245246E41FB1670C4E9549721940442A129864F074AF87C0C25CAD"	//XtrapD5
#endif

#ifdef _LANGUAGE_JAPANESE	// �Ϻ�
#define	XTRAP_CONFIG_ARG "660970B45809C97495046D9B49CFE862BF02397B1544E5315246D684F578221B05B5ECBCDCE6791C46115827B0E99B6C481F2634CCEBB187F8C54EA483AE0F7A0F7D04245246E456F724430C8E03395802AEEEF424136C654EBC3E302210AE6C57F2705D177457"
#endif

#ifdef _LANGUAGE_BRAZIL		// �����
#define	XTRAP_CONFIG_ARG "660970B4480BC97495046D9B44CFE86234DF5715CD081A535A5BEFCE20E570443BF3608A9C30F257FCF26965237FD82C5174ECA061610B220567DDF4D9A9CD7F0F7D04245246E403AA620352D4517343EAA58B79D1BC1BF5BD655EFEA86096230C112A024685"
#endif

#ifdef _LANGUAGE_ARGENTINA	// �Ƹ���Ƽ��
#define	XTRAP_CONFIG_ARG "660970B4960BC92295046D9B49CFE86C3E2F7A8EF7B49EFB8D695E95C86A4A7C62F31FF830D4DA63850008A5EDB7ABD7D0C2EAEE8DB8D6EFC459F98F4B6E15460F7D04245246E450F73B59089502245AF69A1ECBCCAEBDAF8453BD0A4A"
#endif

#ifdef _LANGUAGE_VEITNAM	// ��Ʈ��
#define	XTRAP_CONFIG_ARG "660970B4E809C97495046D9B49CFE86C57A09D4DAAE9D96CD9B72B69BDB38FA20194850D8EB8ABEFCF5F649B6378B51E3E044920C1EDB5F94CC1CF6598475E410F7D04245246E41FB1670C4E9540631B2783F86643B12A023E199E24FD11F0" //xtrap D5
#endif

#ifdef _LANGUAGE_THAI	// �±� �׽�Ʈ��(������)
#define	XTRAP_CONFIG_ARG "660970B4780BC97495046D9B49CFE86C26982C43E45EB71ED0EBD52B653028A4B5ED0F668266880479ED9823FEA453E5416381B615F50D6AFB14AE6F1CC4F2060F7D04245246E455F424430F8309395FDA63F47655C2885B8F24CB52CD2077D50F4316417054D77F"
#endif
*/

#define	_SECURITY_UPDATE

#ifdef	_LANGUAGE_ENGLISH		//C7
#ifndef	_LANGUAGE_PHILIPIN
#endif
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
