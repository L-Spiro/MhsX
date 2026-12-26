#include "MXDeuHexMachinaWindowLayout.h"
#include "../HexEditor/MXDeusHexMachinaWindow.h"
#include "../MemHack/MXWindowMemHack.h"
#include "../Utilities/MXUtilities.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutMacros.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>
//#include <Base/LSWWndClassEx.h>
//#include <Layout/LSWLayoutManager.h>

namespace mx {

#define MX_W_W				1460
#define MX_W_H				940
	// == Members.
	// The layout for the PE Works window.
	LSW_WIDGET_LAYOUT CDeusHexMachinaLayout::m_wlMainWindow[] = {
		{
			MX_DEUS_HEX_MACHINA,							// ltType
			MX_W_MAINWINDOW,								// wId
			nullptr,										// lpwcClass
			TRUE,											// bEnabled
			TRUE,											// bActive
			155,											// iLeft
			50,												// iTop
			MX_W_W,											// dwWidth
			MX_W_H,											// dwHeight
			WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPSIBLINGS | DS_3DLOOK | DS_SETFONT,				// dwStyle
			WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,														// dwStyleEx
			MX_MAKE_WCHAR( _T_BF7FD5A0_Deus_Hex_Machina ),	// pwcText
			_LEN_BF7FD5A0,									// sTextLen
			MX_W_NONE,										// dwParentId
		},
		{
			LSW_LT_STATUSBAR,								// ltType
			MX_W_STATUSBAR,									// wId
			STATUSCLASSNAMEW,								// lpwcClass
			TRUE,											// bEnabled
			FALSE,											// bActive
			0,												// iLeft
			0,												// iTop
			0,												// dwWidth
			0,												// dwHeight
			WS_VISIBLE | WS_CHILD | SBARS_SIZEGRIP,			// dwStyle
			0,												// dwStyleEx
			nullptr,										// pwcText
			0,												// sTextLen
			MX_W_MAINWINDOW,								// dwParentId

			nullptr, 0,										// pcLeftSizeExp
			nullptr, 0,										// pcRightSizeExp
			nullptr, 0,										// pcTopSizeExp
			nullptr, 0,										// pcBottomSizeExp
			nullptr, 0,										// pcWidthSizeExp
			nullptr, 0,										// pcHeightSizeExp
		},

		{
			LSW_LT_REBAR,									// ltType
			MX_W_REBAR0,									// wId
			REBARCLASSNAMEW,								// lpwcClass
			TRUE,											// bEnabled
			FALSE,											// bActive
			0,												// iLeft
			0,												// iTop
			m_wlMainWindow[0].dwWidth,						// dwWidth
			150,											// dwHeight
			WS_VISIBLE | WS_BORDER | WS_CHILD | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NOPARENTALIGN |
				RBS_VARHEIGHT | RBS_BANDBORDERS,			// dwStyle
			0,//WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_TOOLWINDOW,										// dwStyleEx
			nullptr,										// pwcText
			0,												// sTextLen
			MX_W_MAINWINDOW,								// dwParentId

			MX_PARENT_CLEFT,//MX_LOCK_LEFT,					// pcLeftSizeExp
			MX_PARENT_CRIGHT,								// pcRightSizeExp
			MX_PARENT_CTOP,									// pcTopSizeExp
			nullptr, 0,										// pcBottomSizeExp
			nullptr, 0,										// pcWidthSizeExp
			MX_FIXED_HEIGHT,								// pcHeightSizeExp
		},
		{
			LSW_LT_TOOLBAR,									// ltType
			MX_W_TOOLBAR0,									// wId
			TOOLBARCLASSNAMEW,								// lpwcClass
			TRUE,											// bEnabled
			FALSE,											// bActive
			0,												// iLeft
			0,												// iTop
			0,												// dwWidth
			0,												// dwHeight
			WS_CHILD | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NORESIZE | WS_VISIBLE | CCS_ADJUSTABLE,		// dwStyle
			0,												// dwStyleEx
			nullptr,										// pwcText
			0,												// sTextLen
			MX_W_MAINWINDOW,								// dwParentId
		},
		{
			LSW_LT_MULTISPLITTER,							// ltType
			MX_W_MAIN_SPLITTER,								// wId
			nullptr,										// lpwcClass
			TRUE,											// bEnabled
			FALSE,											// bActive
			0,												// iLeft
			0,												// iTop
			MX_W_W,											// dwWidth
			MX_W_H,											// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE,					// dwStyle
			0,												// dwStyleEx
			nullptr,										// pwcText
			0,												// sTextLen
			MX_W_MAINWINDOW,								// dwParentId

			MX_PARENT_VCLEFT,								// pcLeftSizeExp
			MX_PARENT_VCRIGHT,								// pcRightSizeExp
			MX_PARENT_VCTOP,								// pcTopSizeExp
			MX_PARENT_VCBOTTOM,								// pcBottomSizeExp
			nullptr, 0,										// pcWidthSizeExp
			nullptr, 0,										// pcHeightSizeExp
		},
		{
			LSW_LT_TAB,										// ltType
			MX_W_TABS,										// wId
			nullptr,										// lpwcClass
			TRUE,											// bEnabled
			FALSE,											// bActive
			0,												// iLeft
			0,												// iTop
			MX_W_W,											// dwWidth
			MX_W_H,											// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | TCS_HOTTRACK | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,				// dwStyle
			WS_EX_ACCEPTFILES,								// dwStyleEx
			nullptr,										// pwcText
			0,												// sTextLen
			MX_W_MAIN_SPLITTER,								// dwParentId

			MX_PARENT_VCLEFT,								// pcLeftSizeExp
			MX_PARENT_VCRIGHT,								// pcRightSizeExp
			MX_PARENT_VCTOP,								// pcTopSizeExp
			MX_PARENT_VCBOTTOM,								// pcBottomSizeExp
			nullptr, 0,										// pcWidthSizeExp
			nullptr, 0,										// pcHeightSizeExp
		},
	};

#undef MX_W_W
#undef MX_W_H

	// Menu bar items for the main window.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miMenuBar[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_MENU_FILE,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_854A6B8B__File, _LEN_854A6B8B ) },
		{ FALSE,		MX_M_MENU_EDIT,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_88E08381__Edit, _LEN_88E08381 ) },
		{ FALSE,		MX_M_MENU_SELECT,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CC9D9D8D__Select, _LEN_CC9D9D8D ) },
		{ FALSE,		MX_M_MENU_FIND,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CF72232_Fin_d, _LEN_9CF72232 ) },
		{ FALSE,		MX_M_MENU_VIEW,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F728F615__View, _LEN_F728F615 ) },
		{ FALSE,		MX_M_MENU_FORMAT,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DA97462D_F_ormat, _LEN_DA97462D ) },
		{ FALSE,		MX_M_MENU_SCRIPTS,								FALSE,		FALSE,		FALSE,		MW_MENU_TXT( _T_85EAC004_Scri_pts, _LEN_85EAC004 ) },
		{ FALSE,		MX_M_MENU_TEMPLATES,							FALSE,		FALSE,		FALSE,		MW_MENU_TXT( _T_6ED47C07_Temp_lates, _LEN_6ED47C07 ) },
		{ FALSE,		MX_M_MENU_TOOLS,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8D2E41E6__Tools, _LEN_8D2E41E6 ) },
		//{ FALSE,		MX_M_MENU_WINDOW,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_854A6B8B__File, _LEN_854A6B8B ) },
		{ FALSE,		MX_M_MENU_HELP,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_01520137__Help, _LEN_01520137 ) },
	};

	// File menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miFileMenu[] {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_FILE_NEW,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_08F2F449__New, _LEN_08F2F449 ) },
		{ FALSE,		MX_M_FILE_OPENFILE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2BEA22F9__Open_File, _LEN_2BEA22F9 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'O', MX_M_FILE_OPENFILE } },
		{ FALSE,		MX_M_FILE_OPENCURPROCESS,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3E14AB9A_Open__Current_Process, _LEN_3E14AB9A ),			false, },
		{ FALSE,		MX_M_FILE_OPENPROCESS,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_364A9A57_Open__Process, _LEN_364A9A57 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'P', MX_M_FILE_OPENPROCESS } },
		{ FALSE,		MX_M_FILE_OPENRECENT,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EA79B404_Open__Recent, _LEN_EA79B404 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FILE_SAVE,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5CB36745__Save, _LEN_5CB36745 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'S', MX_M_FILE_SAVE } },
		{ FALSE,		MX_M_FILE_SAVE_AS,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_034D4A63_Save__As___, _LEN_034D4A63 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'S', MX_M_FILE_SAVE_AS } },
		{ FALSE,		MX_M_FILE_SAVE_A_COPY,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EE6562A1_Save_a_Cop_y___, _LEN_EE6562A1 ) },
		{ FALSE,		MX_M_FILE_SAVE_SELECTION,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B78BF6D5_Save_Selec_tion___, _LEN_B78BF6D5 ) },
		{ FALSE,		MX_M_FILE_SAVE_ALL,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CD75926E_Sa_ve_All, _LEN_CD75926E ) },
		{ FALSE,		MX_M_FILE_CLOSE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_74D51E55__Close, _LEN_74D51E55 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'W', MX_M_FILE_CLOSE } },
		{ FALSE,		MX_M_FILE_CLOSE_ALL,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1D146047_C_lose_All, _LEN_1D146047 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), 'W', MX_M_FILE_CLOSE_ALL } },
		{ FALSE,		MX_M_FILE_REVERT_REFRESH,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1E3CFF84_Revert_Refres_h, _LEN_1E3CFF84 ),					false,	{ static_cast<BYTE>(FVIRTKEY), VK_F6, MX_M_FILE_REVERT_REFRESH } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FILE_SPECIAL,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2EF51FCB_Spec_ial, _LEN_2EF51FCB ) },
		{ FALSE,		MX_M_FILE_IMPORT_HEX,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CE0CAA04_I_mport_Hex___, _LEN_CE0CAA04 ) },
		{ FALSE,		MX_M_FILE_EXPORT_HEX,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_33C7BDA7__Export_Hex___, _LEN_33C7BDA7 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FILE_EXIT,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6ADD8CE5_E_xit, _LEN_6ADD8CE5 ) },
	};

	// File -> New menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miFileNewMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_FILE_NEW_TEXT_FILE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E8E120C8_New__Text_File, _LEN_E8E120C8 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'N', MX_M_FILE_NEW_TEXT_FILE } },
		{ FALSE,		MX_M_FILE_NEW_HEX_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_99EE2388_New__Hex_File, _LEN_99EE2388 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'N', MX_M_FILE_NEW_HEX_FILE } },
		{ FALSE,		MX_M_FILE_NEW_UNICODE_FILE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D9722ACF_New__Unicode_File, _LEN_D9722ACF ) },
		{ FALSE,		MX_M_FILE_NEW_UTF8_FILE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D9129A81_New_UTF__8_File, _LEN_D9129A81 ) },
		{ FALSE,		MX_M_FILE_NEW_C_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AA94A061_New__C_C___File, _LEN_AA94A061 ) },
		{ FALSE,		MX_M_FILE_NEW_HTML_FILE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_92AFDE30_New_HT_ML_File, _LEN_92AFDE30 ) },
		{ FALSE,		MX_M_FILE_NEW_PHP_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F7042DA0_New_PHP_File, _LEN_F7042DA0 ) },
		{ FALSE,		MX_M_FILE_NEW_XML_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_86EC20E3_New__XML_File, _LEN_86EC20E3 ) },
	};

	 // File -> Special menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miFileSpecialMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_FILE_RENAME_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C5BD4991__Rename_File___, _LEN_C5BD4991 ) },
		{ FALSE,		MX_M_FILE_DELETE_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_73ECC2A6__Delete_File, _LEN_73ECC2A6 ) },
	};

	// Edit menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miEditMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_EDIT_UNDO,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EAA5E669__Undo, _LEN_EAA5E669 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'Z', MX_M_EDIT_UNDO } },
		{ FALSE,		MX_M_EDIT_REDO,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7B273131__Redo, _LEN_7B273131 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'Y', MX_M_EDIT_REDO } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_CUT,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6E69B475_Cu_t, _LEN_6E69B475 ),								false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'X', MX_M_EDIT_CUT } },
		{ FALSE,		MX_M_EDIT_COPY,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_446FE619__Copy, _LEN_446FE619 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'C', MX_M_EDIT_COPY } },
		{ FALSE,		MX_M_EDIT_COPY_AS_,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F479063A_Cop_y_As, _LEN_F479063A ) },
		{ FALSE,		MX_M_EDIT_PASTE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FB82E709__Paste, _LEN_FB82E709 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'V', MX_M_EDIT_PASTE } },
		{ FALSE,		MX_M_EDIT_PASTE_SPECIAL,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5C3FAC38_Paste_Spec_ial___, _LEN_5C3FAC38 ) },
		{ FALSE,		MX_M_EDIT_DELETE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3DBE79B1_Delete, _LEN_3DBE79B1 ) },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_401DF7AF_Clip_board, _LEN_401DF7AF ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_INSERT_OVERWRITE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CB4B4FA5_Insert_O_verwrite, _LEN_CB4B4FA5 ) },
		{ FALSE,		MX_M_EDIT_REAL_TIME_FILE_EDITING,				TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_495A2EF7_Real_Time_Editing_in__Files, _LEN_495A2EF7 ) },
		{ FALSE,		MX_M_EDIT_REAL_TIME_RAM_TEXT_EDITING,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_43849E7E_Real_Time_Text_Editing_in_R_AM, _LEN_43849E7E ) },
		{ FALSE,		MX_M_EDIT_CLEAR_ALL_CHANGES,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A91F09F9_Clear_All_C_hange_Highlights, _LEN_A91F09F9 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_INSERT_COLOR,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B57D707F_Insert_Co_lor___, _LEN_B57D707F ) },
		{ FALSE,		MX_M_EDIT_INSERT_DATE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BB3A17D9_I_nsert_Data_Time, _LEN_BB3A17D9 ),				false,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F5, MX_M_EDIT_INSERT_DATE } },
		{ FALSE,		MX_M_EDIT_SET_FILE_SIZE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_90E4EE8E_Set_File_Si_ze___, _LEN_90E4EE8E ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_READ_ONLY,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_03A5AEDB_Read__Only, _LEN_03A5AEDB ) },
		{ FALSE,		MX_M_EDIT_KEEP_FILE_TIME,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_381FB8E7__Keep_File_Time, _LEN_381FB8E7 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_PROPERTIES,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CB94BF68_Prop_erties, _LEN_CB94BF68 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_RETURN, MX_M_EDIT_PROPERTIES } },
	};

	// Edit -> Copy As menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miEditCopyAsMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_EDIT_COPY_AS_HEX,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2F29967F__Copy_as_Hex_Text, _LEN_2F29967F ),				false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'C', MX_M_EDIT_COPY_AS_HEX } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_COPY_AS_DECIMAL,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1E422E7D_Copy_as__Decimal_Text, _LEN_1E422E7D ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_BINARY,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_83F240E0_Copy_as_B_inary_Text, _LEN_83F240E0 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_C,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CA6D9CC2_Copy_as_C_C_ode, _LEN_CA6D9CC2 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_JAVA,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_887AD3E5_Copy_as__Java_Code, _LEN_887AD3E5 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_PYTHON,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EB7A8579_Copy_as__Python_Code, _LEN_EB7A8579 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_C_STRING,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_803DA867_Copy_as_C__String, _LEN_803DA867 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_CS_STRING,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F284D201_Copy_as_C___String, _LEN_F284D201 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_JAVA_STRING,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C9AFCC7C_Copy_as_Ja_va_String, _LEN_C9AFCC7C ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_JS_STRING,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3977DA4F_Copy_as_Java_Script_String, _LEN_3977DA4F ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_PYTHON_STRING,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FAEB778D_Copy_as_Pyt_hon_String, _LEN_FAEB778D ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_8_BIT_HEX,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2CCFF31F_Copy_as_Intel__8_Bit_Hex_Code, _LEN_2CCFF31F ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_16_BIT_HEX,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EA9F97C5_Copy_as_Intel__16_Bit_Hex_Code, _LEN_EA9F97C5 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_32_BIT_HEX,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5BB5A94F_Copy_as_Intel__32_Bit_Hex_Code, _LEN_5BB5A94F ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_MOTOROLA_S19,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F0ED12D9_Copy_as_Motorola_S1_9_Records, _LEN_F0ED12D9 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_MOTOROLA_S28,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4E1EF640_Copy_as_Motorola_S_28_Records, _LEN_4E1EF640 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_MOTOROLA_S37,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6043708A_Copy_as_Motorola_S3_7_Records, _LEN_6043708A ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_HEX_EDITOR_AREAS,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DD2A433C_Copy_as_Hex_Edi_tor_Areas, _LEN_DD2A433C ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_WEB_PAGE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F20B9059_Copy_as_Web_Page___HTML_, _LEN_F20B9059 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_RICH_TEXT,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BDA0AEC0_Copy_as_Rich_Text_Format___RTF_, _LEN_BDA0AEC0 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_BASE64,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_887B0947_Copy_as__Base64, _LEN_887B0947 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_UUENCODING,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_43198F35_Copy_as__Uuencoding, _LEN_43198F35 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_COPY_AS_INT8,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F0B77A2C_Copy_as_Si_gned_Byte, _LEN_F0B77A2C ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_UINT8,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_28F72D0D_Copy_as_Unsigned_B_yte, _LEN_28F72D0D ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_INT16,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_22733CC4_Copy_as_Signed_Sh_ort, _LEN_22733CC4 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_UINT16,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A4F10B36_Copy_as_Unsigned__Short, _LEN_A4F10B36 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_INT32,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_097E3289_Copy_as_Signed_I_nt, _LEN_097E3289 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_UINT32,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_08B38BA4_Copy_as_Unsigned__Int, _LEN_08B38BA4 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_INT64,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_648FDCFB_Copy_as_Sign_ed_Int64, _LEN_648FDCFB ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_UINT64,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_83AF5F77_Copy_as_Unsigned_Int_64, _LEN_83AF5F77 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_COPY_AS_P16,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B4642DA6_Copy_as__Pointer_16, _LEN_B4642DA6 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_P32,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6CFFE652_Copy_as_P_ointer_32, _LEN_6CFFE652 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_P64,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_947FD0C5_Copy_as_Poin_ter_64, _LEN_947FD0C5 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_COPY_AS_FLOAT10,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2E839B08_Copy_as_Float10, _LEN_2E839B08 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_FLOAT11,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5984AB9E_Copy_as_Float11, _LEN_5984AB9E ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_BFLOAT,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7FB6B6AB_Copy_as_BFlo_at, _LEN_7FB6B6AB ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_FLOAT16,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C7E03E3D_Copy_as_Float16, _LEN_C7E03E3D ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_FLOAT32,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AC190447_Copy_as__Float32, _LEN_AC190447 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_FLOAT64,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6350B969_Copy_as_F_loat64, _LEN_6350B969 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_COPY_AS_PCM8,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1989F106_Copy_as_PCM8, _LEN_1989F106 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_PCM16,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_37E9D9E4_Copy_as_P_CM16, _LEN_37E9D9E4 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_PCM24,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AFE01407_Copy_as_PC_M24, _LEN_AFE01407 ) },
		{ FALSE,		MX_M_EDIT_COPY_AS_PCM32,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DA65533F_Copy_as_PCM3_2, _LEN_DA65533F ) },
	};

	// Edit -> Insert/Overwrite.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miEditInsertOverwriteMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_EDIT_INSERT_MODE,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_83EE6C49__Insert_Mode, _LEN_83EE6C49 ) },
		{ FALSE,		MX_M_EDIT_OVERWRITE_MODE,						TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_6052936D_Overwrite_Mo_de, _LEN_6052936D ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_INSERT_FILE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_899D8058_Insert__File___, _LEN_899D8058 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'I', MX_M_EDIT_INSERT_FILE } },
		{ FALSE,		MX_M_EDIT_INSERT_BYTES,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_09EEA57F_Insert__Bytes___, _LEN_09EEA57F ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'I', MX_M_EDIT_INSERT_BYTES } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_OVERWRITE_FILE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9BAF9C05__Overwrite_File___, _LEN_9BAF9C05 ) },
		{ FALSE,		MX_M_EDIT_OVERWRITE_BYTES,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B6216D76_O_verwrite_Bytes___, _LEN_B6216D76 ) },
	};

	// Edit -> Clipboard.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miEditClipboardMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_EDIT_CLIPBOARD_0,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3A4D976E__Windows_Clipboard, _LEN_3A4D976E ),				false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '0', MX_M_EDIT_CLIPBOARD_0 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_1,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0A341ACF_Clipboard__1, _LEN_0A341ACF ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '1', MX_M_EDIT_CLIPBOARD_1 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_2,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_933D4B75_Clipboard__2, _LEN_933D4B75 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '2', MX_M_EDIT_CLIPBOARD_2 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_3,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E43A7BE3_Clipboard__3, _LEN_E43A7BE3 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '3', MX_M_EDIT_CLIPBOARD_3 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_4,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7A5EEE40_Clipboard__4, _LEN_7A5EEE40 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '4', MX_M_EDIT_CLIPBOARD_4 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_5,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0D59DED6_Clipboard__5, _LEN_0D59DED6 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '5', MX_M_EDIT_CLIPBOARD_5 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_6,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_94508F6C_Clipboard__6, _LEN_94508F6C ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '6', MX_M_EDIT_CLIPBOARD_6 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_7,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E357BFFA_Clipboard__7, _LEN_E357BFFA ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '7', MX_M_EDIT_CLIPBOARD_7 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_8,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_73E8A26B_Clipboard__8, _LEN_73E8A26B ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '8', MX_M_EDIT_CLIPBOARD_8 } },
		{ FALSE,		MX_M_EDIT_CLIPBOARD_9,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_04EF92FD_Clipboard__9, _LEN_04EF92FD ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '9', MX_M_EDIT_CLIPBOARD_9 } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_EDIT_CLEAR_CLIPBOARDS,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5B958D68__Clear_All_Clipboards, _LEN_5B958D68 ) },
	};

	// Select menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miSelectMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_SELECT_SELECT_ALL,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0D2831F4_Select__All, _LEN_0D2831F4 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'A', MX_M_SELECT_SELECT_ALL } },
		{ FALSE,		MX_M_SELECT_WORD,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8175DD3D_Select__Word, _LEN_8175DD3D ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_OEM_PERIOD, MX_M_SELECT_WORD } },
		{ FALSE,		MX_M_SELECT_LINE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_93901CDA_Select__Line, _LEN_93901CDA ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'L', MX_M_SELECT_LINE } },
		{ FALSE,		MX_M_SELECT_SELECT_RANGE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2ED4F2F2__Select_Range___, _LEN_2ED4F2F2 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), 'A', MX_M_SELECT_SELECT_RANGE } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_SELECT_EXPAND_SELECTION,					FALSE,		FALSE,		FALSE,		MW_MENU_TXT( _T_48180F4F_E_xpand_Selection, _LEN_48180F4F ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_SELECT_REVSERSE_SELECTION,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D0352186__Reverse_Selection, _LEN_D0352186 ),				false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_OEM_7, MX_M_SELECT_REVSERSE_SELECTION } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_SELECT_MARK_SELECTION_START,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3AD86671__Mark_Selection_Start, _LEN_3AD86671 ),			false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_OEM_COMMA, MX_M_SELECT_MARK_SELECTION_START } },
		{ FALSE,		MX_M_SELECT_MARK_SELECTION_END,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_235B2698_Mark_Selection__End, _LEN_235B2698 ),				false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_OEM_PERIOD, MX_M_SELECT_MARK_SELECTION_END } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_SELECT_COLUMN_MODE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B29A2EA2__Column_Mode, _LEN_B29A2EA2 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FALT), 'C', MX_M_SELECT_COLUMN_MODE } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_SELECT_MOVE_SELECTION_BACK,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F1AEC748_Move_Selection__Back, _LEN_F1AEC748 ),				false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_LEFT, MX_M_SELECT_MOVE_SELECTION_BACK } },
		{ FALSE,		MX_M_SELECT_MOVE_SELECTION_FORWARD,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A3D4C6A9_Move_Selection__Forward, _LEN_A3D4C6A9 ),			false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FALT), VK_RIGHT, MX_M_SELECT_MOVE_SELECTION_FORWARD } },
	};

	// Find menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miFindMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_FIND_FIND,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6E0D9949__Find___, _LEN_6E0D9949 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'F', MX_M_FIND_FIND } },
		{ FALSE,		MX_M_FIND_FIND_NEXT,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F6024D9D_Find__Next, _LEN_F6024D9D ),							false,	{ static_cast<BYTE>(FVIRTKEY), VK_F3, MX_M_FIND_FIND_NEXT } },
		{ FALSE,		MX_M_FIND_FIND_PREV,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E0E59780_Find__Previous, _LEN_E0E59780 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_F3, MX_M_FIND_FIND_PREV } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_REPLACE,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0477761F__Replace, _LEN_0477761F ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'R', MX_M_FIND_REPLACE } },
		{ FALSE,		MX_M_FIND_REPLACE_NEXT,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6ADBABDA_Rep_lace_Next, _LEN_6ADBABDA ),							false,	{ static_cast<BYTE>(FVIRTKEY), VK_F4, MX_M_FIND_REPLACE_NEXT } },
		{ FALSE,		MX_M_FIND_REPLACE_PREV,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9EEEB248_Replace_Previo_us, _LEN_9EEEB248 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_F4, MX_M_FIND_REPLACE_PREV } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_FIND_STRINGS,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_813C2014_F_ind_Strings___, _LEN_813C2014 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_FIND_IN_FILES,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F593DB67_Fin_d_in_Files___, _LEN_F593DB67 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'F', MX_M_FIND_FIND_IN_FILES } },
		{ FALSE,		MX_M_FIND_REPLACE_IN_FILES,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3CAB5A45_R_eplace_in_Files___, _LEN_3CAB5A45 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'R', MX_M_FIND_REPLACE_IN_FILES } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_GOTO,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E37279C2__Goto___, _LEN_E37279C2 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'G', MX_M_FIND_GOTO } },
		{ FALSE,		MX_M_FIND_GOTO_AGAIN,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9367A5D7_G_oto_Again, _LEN_9367A5D7 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'G', MX_M_FIND_GOTO_AGAIN } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_ADD_BOOKMARK,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CB091DF0__Add_Edit_Bookmark, _LEN_CB091DF0 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'B', MX_M_FIND_ADD_BOOKMARK } },
		{ FALSE,		MX_M_FIND_TOGGLE_BOOKMARK,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_88AE7C0F_Toggle__Bookmark, _LEN_88AE7C0F ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_F2, MX_M_FIND_TOGGLE_BOOKMARK } },
		{ FALSE,		MX_M_FIND_NEXT_BOOKMARK,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C0CDF736_Ne_xt_Bookmark, _LEN_C0CDF736 ),							false,	{ static_cast<BYTE>(FVIRTKEY), VK_F2, MX_M_FIND_NEXT_BOOKMARK } },
		{ FALSE,		MX_M_FIND_PREV_BOOKMARK,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3D5BB1EB_Pre_vious_Bookmark, _LEN_3D5BB1EB ),							false,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F2, MX_M_FIND_PREV_BOOKMARK } },
		{ FALSE,		MX_M_FIND_CLEAR_BOOKMARKS,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B340003C__Clear_All_Bookmarks, _LEN_B340003C ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), VK_F2, MX_M_FIND_CLEAR_BOOKMARKS } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_JUMP_TO_TEMPLATE_VARIABLE,			FALSE,		FALSE,		FALSE,		MW_MENU_TXT( _T_FB0FF0BC__Jump_To_Template_Variable, _LEN_FB0FF0BC ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'J', MX_M_FIND_JUMP_TO_TEMPLATE_VARIABLE } },
		{ FALSE,		MX_M_FIND_JUMP_TO_MATCHING_BRACE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_12591B76_Jump_To__Matching_Brace_Tag, _LEN_12591B76 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_OEM_4, MX_M_FIND_JUMP_TO_MATCHING_BRACE } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FIND_PREV_SECTOR,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9F183C37_Previous__Sector, _LEN_9F183C37 ),							false,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_UP, MX_M_FIND_PREV_SECTOR } },
		{ FALSE,		MX_M_FIND_NEXT_SECTOR,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_86BCBF3D_Next_S_ector, _LEN_86BCBF3D ),							false,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_DOWN, MX_M_FIND_NEXT_SECTOR } },
	};

	// View menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_EDIT_AS_,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_530B68DF_E_dit_As, _LEN_530B68DF ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_FONT,									FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D9415549__Font, _LEN_D9415549 ) },
		{ FALSE,		MX_M_VIEW_CHARACTER_SET,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FEB84FB6__Character_Set, _LEN_FEB84FB6 ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AAFBF8FA__Addresses, _LEN_AAFBF8FA ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E1526D62__Line_Width, _LEN_E1526D62 ) },
		{ FALSE,		MX_M_VIEW_GROUP_BY,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1A28DD4F_Group__By, _LEN_1A28DD4F ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3618A863_Di_vision_Lines, _LEN_3618A863 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CC81C3B0_Lef_t_Area, _LEN_CC81C3B0 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2D68134B__Right_Area, _LEN_2D68134B ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7BB34DB6__Highlighting, _LEN_7BB34DB6 ) },
		{ FALSE,		MX_M_VIEW_RULER,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_05A83FE3_R_uler, _LEN_05A83FE3 ) },
		{ FALSE,		MX_M_VIEW_MINI_MAP,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8073DEAF_Mini_Ma_p, _LEN_8073DEAF ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0AF8B5FC__Status_Bar, _LEN_0AF8B5FC ) },
		{ FALSE,		MX_M_VIEW_ENDIAN,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6D380769__Endian, _LEN_6D380769 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_EMULATED_MEMORY,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1C143435_E_mulated_Memory, _LEN_1C143435 ),										false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'E', MX_M_VIEW_EMULATED_MEMORY } },
		{ FALSE,		MX_M_VIEW_EMULATOR_REFRESH,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_534A713A_Refresh_Emulat_or_Regions, _LEN_534A713A ) },
	};

	// View -> Edit As menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewEditAsMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_EDIT_AS_TEXT,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_325EFA5C__Text, _LEN_325EFA5C ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_HEX,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CC0956A__Hex, _LEN_9CC0956A ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_BINARY,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AD13BBF2_B_inary, _LEN_AD13BBF2 ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_SCRIPT,						TRUE,		FALSE,		FALSE,		MW_MENU_TXT( _T_9BEEF077__Script, _LEN_9BEEF077 ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_TEMPLATE,						TRUE,		FALSE,		FALSE,		MW_MENU_TXT( _T_1CD64D3B__Template, _LEN_1CD64D3B ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_EBCDIC,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_48C55E0B_E_BCDIC, _LEN_48C55E0B ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_UNICODE,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DB5BE63A__Unicode, _LEN_DB5BE63A ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_UTF8,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4524B804_UTF__8, _LEN_4524B804 ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_PROCESS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8EF74ACC__Process, _LEN_8EF74ACC ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_CODE,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7EC06D03__Code, _LEN_7EC06D03 ) },
		{ FALSE,		MX_M_VIEW_EDIT_AS_TAGGED,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7EE33C3D_Ta_gged, _LEN_7EE33C3D ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_EDIT_AS_TOGGLE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_711E6EA5__Toggle_Edit_As_Hex, _LEN_711E6EA5 ) },
	};

	// View -> Font menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewFontMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_FONT_CHANGE_FONT,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E06803BF_Change__Font___, _LEN_E06803BF ) },
		{ FALSE,		MX_M_VIEW_FONT_LINE_SPACING,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E2B38391_Set__Line_Spacing___, _LEN_E2B38391 ) },
		{ FALSE,		MX_M_VIEW_FONT_USE_DEFAULT_FONT,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6FF83190__Use_Default_Hex_Editor_Font, _LEN_6FF83190 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_FONT_ENLARGE_FONT,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5E30F3F6__Enlarge_Font, _LEN_5E30F3F6 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_ADD, MX_M_VIEW_FONT_ENLARGE_FONT } },
		{ FALSE,		MX_M_VIEW_FONT_SHRINK_FONT,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_97DD88C0__Shrink_Font, _LEN_97DD88C0 ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_SUBTRACT, MX_M_VIEW_FONT_SHRINK_FONT } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_FONT_RESET_FONT_SIZE,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D138DECB_Reset_Font_Si_ze, _LEN_D138DECB ) },
		{ FALSE,		MX_M_VIEW_FONT_RESET_FONT,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_557A8BF4__Reset_Font, _LEN_557A8BF4 ) },
	};

	// View -> Character Set menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewCharSetMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_CHAR_SET_ASCII_ANSI,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_470FBFA1_ASCII_A_NSI, _LEN_470FBFA1 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_UNICODE,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DB5BE63A__Unicode, _LEN_DB5BE63A ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_UTF8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4524B804_UTF__8, _LEN_4524B804 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		//{ FALSE,		MX_M_VIEW_CHAR_SET_CODEPAGE,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C677D49F__Code_Page___, _LEN_C677D49F ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_STANDARD,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9B41853F__Standard, _LEN_9B41853F ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_INTERNATIONAL,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4DD9B233__International, _LEN_4DD9B233 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_CHAR_SET_USE_DEFAULT_CHAR_SET,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_20990615_Use__Default_Char_Set_for_____Hex___, _LEN_20990615 ) },
	};

	// View -> Character Set -> Standard menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewCharSetStandardMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_CHAR_SET_ASCII,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_807BA8DC__ASCII, _LEN_807BA8DC ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_ASCII_ANSI,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_470FBFA1_ASCII_A_NSI, _LEN_470FBFA1 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_ASCII_OEM,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4A16753C_ASCII__OEM, _LEN_4A16753C ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_EBCDIC,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7CFB7587__EBCDIC, _LEN_7CFB7587 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_UNICODE,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DB5BE63A__Unicode, _LEN_DB5BE63A ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_UTF8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4524B804_UTF__8, _LEN_4524B804 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_MACINTOSH,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C15FE6DB__Macintosh, _LEN_C15FE6DB ) },
	};

	// View -> Character Set -> International menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewCharSetInternationalMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_CHAR_SET_ARABIC_WINDOWS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_70AA9B0F__Arabic__Windows_, _LEN_70AA9B0F ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_ARABIC_ISO,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9A84344E_Arabic___ISO_, _LEN_9A84344E ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_BALTIC_WINDOWS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AF65D397__Baltic__Windows_, _LEN_AF65D397 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_BALTIC_ISO,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_57BDB155_Ba_ltic__ISO_, _LEN_57BDB155 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CHINESE_SIMP,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0E858F99_Chinese__Si_mplified_, _LEN_0E858F99 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CHINESE_TRAD,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5C9EB386__Chinese__Traditional_, _LEN_5C9EB386 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CYRILLIC_WINDOWS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B322F1B2_Cy_rillic__Windows_, _LEN_B322F1B2 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8R,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DA02E6A6_Cyrillic__K_OI8_R_, _LEN_DA02E6A6 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CYRILLIC_KOI8U,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_46567AD6_Cyrillic__KOI_8_U_, _LEN_46567AD6 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_CYRILLIC_ISO,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A8A4B69A_C_yrillic__ISO_, _LEN_A8A4B69A ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_EASTERN_EUR_WINDOWS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0B5B5DE3__Eastern_Europe__Windows_, _LEN_0B5B5DE3 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_EASTERN_EUR_ISO,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_832DEC00_Eastern_Euro_pe__ISO_, _LEN_832DEC00 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_GREEK_WINDOWS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3F987D96__Greek__Windows_, _LEN_3F987D96 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_GREEK_ISO,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9A8AEB42_Greek__I_SO_, _LEN_9A8AEB42 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_HEBREW_WINDOWS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A1F17C4D__Hebrew__Windows_, _LEN_A1F17C4D ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_HEBREW_ISO,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E9850994_Hebre_w__ISO_, _LEN_E9850994 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_JAPANESE_JIS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EAF36EB9__Japanese__Shift_JIS_, _LEN_EAF36EB9 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_JAPANESE_EUC,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_14A26E2D_Japa_nese__EUC_JP_, _LEN_14A26E2D ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_KOREAN,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_163ABE8E__Korean, _LEN_163ABE8E ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_THAI,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C280ACCE__Thai, _LEN_C280ACCE ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_TURKISH_WINDOWS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9401B004_T_urkish__Windows_, _LEN_9401B004 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_TURKISH_ISO,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B51B4222_Turkish__IS_O_, _LEN_B51B4222 ) },
		{ FALSE,		MX_M_VIEW_CHAR_SET_VIETNAMESE,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E97EC64F__Vietnamese, _LEN_E97EC64F ) },
	};

	// View -> Addresses menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewAddressesMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_ADDRESSES_SHOW_LINE_NUMBERS_ADDRESSES,TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AA1A566C_Show_Line_Numbers_Addr_esses, _LEN_AA1A566C ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_95DC5454__Display_Format, _LEN_95DC5454 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_ADDRESSES_SET_STARTING_ADDRESS,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E47140EC_Set_St_arting_Address___, _LEN_E47140EC ) },
	};

	// View -> Addresses -> Display Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewAddressesDisplayMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F8B0A24D_Byte_Number___Hex_, _LEN_F8B0A24D ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A88B8F34_Byte_Number___Decimal_, _LEN_A88B8F34 ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_BYTE_OCT,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_113603DC_Byte_Number___Octal_, _LEN_113603DC ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_LINE_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FFAAE152__Line_Number__Decimal_, _LEN_FFAAE152 ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18B5D2F2_S_hort_Number__Hex_, _LEN_18B5D2F2 ) },
		{ FALSE,		MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS_SHORT_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C1493B68_Sho_rt_Number__Decimal_, _LEN_C1493B68 ) },
	};

	// View -> Line Width menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewLineWidthMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_4_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6A7D8A9E_Fixed__4_Bytes, _LEN_6A7D8A9E ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_8_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_ADDDE0EA_Fixed__8_Bytes, _LEN_ADDDE0EA ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_12_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D4A90CCA_Fixed__12_Bytes, _LEN_D4A90CCA ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_16_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_20E628D9_Fixed__16_Bytes, _LEN_20E628D9 ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_20_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CDB91A00_Fixed__20_Bytes, _LEN_CDB91A00 ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_40_BYTES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0BD61387_Fixed__40_Bytes, _LEN_0BD61387 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_AUTO,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1753251A__Auto_Width, _LEN_1753251A ) },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_CUSTOM,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D6D1EDA2__Custom_Width___, _LEN_D6D1EDA2 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LINE_WIDTH_DEFAULT,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5B534A5A_Use_Default_Line_Width_for_____Hex___, _LEN_5B534A5A ) },
	};

	// View -> Group By menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewGroupByMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_GROUP_BY_BYTE,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7DDCC05B__Byte__8_bits_, _LEN_7DDCC05B ) },
		{ FALSE,		MX_M_VIEW_GROUP_BY_SHORT,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_64F47C4E__Short__16_bits_, _LEN_64F47C4E ) },
		{ FALSE,		MX_M_VIEW_GROUP_BY_INT,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A47F6744__Int__32_bits_, _LEN_A47F6744 ) },
		{ FALSE,		MX_M_VIEW_GROUP_BY_INT64,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_94E24188__Int64__64_bits_, _LEN_94E24188 ) },
		{ FALSE,		MX_M_VIEW_GROUP_BY_CUSTOM,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_932B6BAC__Custom___, _LEN_932B6BAC ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_GROUP_BY_SWAP,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F54BB4DD_S_wap_Little_Endian_Bytes_by_Group, _LEN_F54BB4DD ) },
	};

	// View -> Division Lines menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewDivisionLinesMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_NONE,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_76455D54__None, _LEN_76455D54 ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_1_BYTE,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2350C298__1_Byte, _LEN_2350C298 ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_2_BYTES,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D4119E22__2_Bytes, _LEN_D4119E22 ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_4_BYTES,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B7C1AB18__4_Bytes, _LEN_B7C1AB18 ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_8_BYTES,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7061C16C__8_Bytes, _LEN_7061C16C ) },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_CUSTOM,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_932B6BAC__Custom___, _LEN_932B6BAC ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_DIVISION_LINES_SET_STARTING,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3646976F_Set_Starting_Division__Offset___, _LEN_3646976F ) },
	};

	// View -> Left Area menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewLeftAreaMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_LEFT_AREA_HEX,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CC0956A__Hex, _LEN_9CC0956A ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_CHAR,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_852B0A04__Char, _LEN_852B0A04 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_OCTAL,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F81D67E4__Octal, _LEN_F81D67E4 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_BINARY,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_418F9E48__Binary, _LEN_418F9E48 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_DECIMAL,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5217E1C9__Decimal, _LEN_5217E1C9 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_INT8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3315201B_Si_gned_Byte, _LEN_3315201B ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_UINT8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_334EF671_Unsigned_B_yte, _LEN_334EF671 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_INT16,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6CD8017A_Signed__Short, _LEN_6CD8017A ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_UINT16,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_92DB14E9_Unsigned_Sho_rt, _LEN_92DB14E9 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_INT32,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8764CF3C_Signed__Int, _LEN_8764CF3C ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_UINT32,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_116870EF__Unsigned_Int, _LEN_116870EF ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_INT64,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4B86553B_Signed_Int_64, _LEN_4B86553B ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_UINT64,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A557B365_Unsig_ned_Int64, _LEN_A557B365 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_POINTER16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E7EE4F02_Po_inter_16, _LEN_E7EE4F02 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_POINTER32,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_44D0ED8F_Pointer__32, _LEN_44D0ED8F ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_POINTER64,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CFA7175A_Point_er_64, _LEN_CFA7175A ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_FLOAT10,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BFC5DA04_Float1_0, _LEN_BFC5DA04 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_FLOAT11,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C8C2EA92_Float1_1, _LEN_C8C2EA92 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_BFLOAT16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E6508728__BFloat16, _LEN_E6508728 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_FLOAT16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A8609778_Flo_at16, _LEN_A8609778 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_FLOAT32,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7F17E8C9_Float_32, _LEN_7F17E8C9 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_FLOAT64,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_617EEE6C__Float64, _LEN_617EEE6C ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_PCM8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1441FD3F__PCM_8, _LEN_1441FD3F ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_PCM16,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_28CBA650_P_CM_16, _LEN_28CBA650 ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_PCM24,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E403F26B_PC_M_24, _LEN_E403F26B ) },
		{ FALSE,		MX_M_VIEW_LEFT_AREA_PCM32,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1A00F4A0_PCM_3_2, _LEN_1A00F4A0 ) },
	};

	// View -> Right Area menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewRightAreaMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_HEX,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CC0956A__Hex, _LEN_9CC0956A ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_CHAR,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_852B0A04__Char, _LEN_852B0A04 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_OCTAL,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F81D67E4__Octal, _LEN_F81D67E4 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_BINARY,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_418F9E48__Binary, _LEN_418F9E48 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_DECIMAL,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5217E1C9__Decimal, _LEN_5217E1C9 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_INT8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3315201B_Si_gned_Byte, _LEN_3315201B ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_UINT8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_334EF671_Unsigned_B_yte, _LEN_334EF671 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_INT16,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6CD8017A_Signed__Short, _LEN_6CD8017A ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_UINT16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_92DB14E9_Unsigned_Sho_rt, _LEN_92DB14E9 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_INT32,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8764CF3C_Signed__Int, _LEN_8764CF3C ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_UINT32,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_116870EF__Unsigned_Int, _LEN_116870EF ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_INT64,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4B86553B_Signed_Int_64, _LEN_4B86553B ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_UINT64,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A557B365_Unsig_ned_Int64, _LEN_A557B365 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_POINTER16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E7EE4F02_Po_inter_16, _LEN_E7EE4F02 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_POINTER32,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_44D0ED8F_Pointer__32, _LEN_44D0ED8F ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_POINTER64,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CFA7175A_Point_er_64, _LEN_CFA7175A ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_FLOAT10,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BFC5DA04_Float1_0, _LEN_BFC5DA04 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_FLOAT11,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C8C2EA92_Float1_1, _LEN_C8C2EA92 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_BFLOAT16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E6508728__BFloat16, _LEN_E6508728 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_FLOAT16,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A8609778_Flo_at16, _LEN_A8609778 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_FLOAT32,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7F17E8C9_Float_32, _LEN_7F17E8C9 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_FLOAT64,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_617EEE6C__Float64, _LEN_617EEE6C ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_PCM8,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1441FD3F__PCM_8, _LEN_1441FD3F ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_PCM16,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_28CBA650_P_CM_16, _LEN_28CBA650 ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_PCM24,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E403F26B_PC_M_24, _LEN_E403F26B ) },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_PCM32,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1A00F4A0_PCM_3_2, _LEN_1A00F4A0 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RIGHT_AREA_HIDE,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AD4C96B0__Hide, _LEN_AD4C96B0 ) },
	};

	// View -> Highlighting menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewHighlightMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_LINEFEED_CHARS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_128A6EB8__Linefeed_Characters, _LEN_128A6EB8 ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_ALPHA_CHARS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_105BA7AD__Alphanumeric_Characters, _LEN_105BA7AD ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_CONTROL_CHARS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0E674527__Control_Characters, _LEN_0E674527 ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_NON_ASCII,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B7878680_N_on_ASCII_Characters, _LEN_B7878680 ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_ZEROES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_62707C03__Zeros, _LEN_62707C03 ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_POINTERS,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4887B201__Pointers, _LEN_4887B201 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_SEL,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_488682EC_Auto__Highlight_Selection, _LEN_488682EC ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A217AC73_Auto_Highlight_Options, _LEN_A217AC73 ) },
	};

	// View -> Highlighting -> Auto-Highlight Options menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewHighlightAutoOpsMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_CASE,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B35F8BFD_Match__Case, _LEN_B35F8BFD ) },
		{ FALSE,		MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS_WORD,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6D9B37FA_Match__Whole_Word, _LEN_6D9B37FA ) },
	};

	// View -> Ruler menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewRulerMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_RULER_SHOW,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8A9236B5_Show__Ruler, _LEN_8A9236B5 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RULER_SHOW_LABELS,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_38AD007B_Show__Labels, _LEN_38AD007B ) },
		{ FALSE,		MX_M_VIEW_RULER_SHOW_ARROWS,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_57CBE724_Show__Arrows, _LEN_57CBE724 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_RULER_DISPLAY_FMT,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_95DC5454__Display_Format, _LEN_95DC5454 ) },
	};

	// View -> Ruler -> Display Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewRulerFmtMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_RULER_DISPLAY_FMT_HEX,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CC0956A__Hex, _LEN_9CC0956A ) },
		{ FALSE,		MX_M_VIEW_RULER_DISPLAY_FMT_DEC,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5217E1C9__Decimal, _LEN_5217E1C9 ) },
	};

	// View -> Mini Map menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewMiniMapMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_M_VIEW_MINI_MAP_SHOW,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D5B24A37__Show_Mini_Map, _LEN_D5B24A37 ) },
		{ FALSE,		MX_M_VIEW_MINI_MAP_OPTIONS,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_88AE254B_Mini_Map__Options___, _LEN_88AE254B ) },
	};

	// View -> Status Bar menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewStatusBarMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_POS_FORMAT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_12D71705_File__Position_Format, _LEN_12D71705 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FORMAT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0A21046B_File__Size_Format, _LEN_0A21046B ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FORMAT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A0AF5D5A_S_election_Size_Format, _LEN_A0AF5D5A ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VALUE_FORMAT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75C0E37F_Byte__Value_Format, _LEN_75C0E37F ) },
	};

	// View -> Status Bar -> File Position Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewStatusBarFilePosMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_HEX,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F8B0A24D_Byte_Number___Hex_, _LEN_F8B0A24D ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A88B8F34_Byte_Number___Decimal_, _LEN_A88B8F34 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_DEC_HEX,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75D47148_Byte_Number__Decimal_He_x_, _LEN_75D47148 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_BYTE_OCT,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_113603DC_Byte_Number___Octal_, _LEN_113603DC ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_LINE_DEC,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FFAAE152__Line_Number__Decimal_, _LEN_FFAAE152 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_HEX,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18B5D2F2_S_hort_Number__Hex_, _LEN_18B5D2F2 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_POS_FMT_SHORT_DEC,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C1493B68_Sho_rt_Number__Decimal_, _LEN_C1493B68 ) },
	};

	// View -> Status Bar -> File Size Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewStatusBarFileSizeMenu[] = {
		
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F8B0A24D_Byte_Number___Hex_, _LEN_F8B0A24D ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A88B8F34_Byte_Number___Decimal_, _LEN_A88B8F34 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_DEC_HEX,TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75D47148_Byte_Number__Decimal_He_x_, _LEN_75D47148 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_BYTE_OCT,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_113603DC_Byte_Number___Octal_, _LEN_113603DC ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_LINE_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FFAAE152__Line_Number__Decimal_, _LEN_FFAAE152 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18B5D2F2_S_hort_Number__Hex_, _LEN_18B5D2F2 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_SHORT_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C1493B68_Sho_rt_Number__Decimal_, _LEN_C1493B68 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_FILE_SIZE_FMT_COMMAS,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_97D96D25_Include_Com_mas, _LEN_97D96D25 ) },
	};

	// View -> Status Bar -> Selection Size Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewStatusBarSelSizeMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_HEX,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F8B0A24D_Byte_Number___Hex_, _LEN_F8B0A24D ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A88B8F34_Byte_Number___Decimal_, _LEN_A88B8F34 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_DEC_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75D47148_Byte_Number__Decimal_He_x_, _LEN_75D47148 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_BYTE_OCT,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_113603DC_Byte_Number___Octal_, _LEN_113603DC ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_LINE_DEC,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FFAAE152__Line_Number__Decimal_, _LEN_FFAAE152 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_HEX,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18B5D2F2_S_hort_Number__Hex_, _LEN_18B5D2F2 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_SEL_SIZE_FMT_SHORT_DEC,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C1493B68_Sho_rt_Number__Decimal_, _LEN_C1493B68 ) },
	};

	// View -> Status Bar -> Byte Value Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewStatusBarByteValueMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5217E1C9__Decimal, _LEN_5217E1C9 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_HEX,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9CC0956A__Hex, _LEN_9CC0956A ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6CDE7BC0_De_cimal_Hex, _LEN_6CDE7BC0 ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_DEC_HEX_BIN,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AF2D9A1F_Decimal_Hex__Binary, _LEN_AF2D9A1F ) },
		{ FALSE,		MX_M_VIEW_STATUS_BAR_BYTE_VAL_FMT_NONE,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_76455D54__None, _LEN_76455D54 ) },
	};

	// View -> Endian menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miViewEndianMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_VIEW_ENDIAN_LE,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_89DF1A9E__Little_Endian__Intel_, _LEN_89DF1A9E ) },
		{ FALSE,		MX_M_VIEW_ENDIAN_BE,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2381E8C6__Big_Endian__Motorola_, _LEN_2381E8C6 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_VIEW_ENDIAN_TOGGLE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8CE449C7__Toggle_Endian, _LEN_8CE449C7 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'E', MX_M_VIEW_ENDIAN_TOGGLE } },
	};

	// Format menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miFormatMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_FORMAT_UPPERCASE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5B53353D__Uppercase, _LEN_5B53353D ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'U', MX_M_FORMAT_UPPERCASE } },
		{ FALSE,		MX_M_FORMAT_LOWERCASE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3B0CDC1E__Lowercase, _LEN_3B0CDC1E ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'U', MX_M_FORMAT_LOWERCASE } },
		{ FALSE,		MX_M_FORMAT_CAPITALIZE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75171D41_C_apitalize, _LEN_75171D41 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FORMAT_DUPLICATE,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E087F80E_Du_plicate, _LEN_E087F80E ),						false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'D', MX_M_FORMAT_DUPLICATE } },
		{ FALSE,		MX_M_FORMAT_MOVE_LINES_UP,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18339527_M_ove_Lines_Up, _LEN_18339527 ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), VK_UP, MX_M_FORMAT_MOVE_LINES_UP } },
		{ FALSE,		MX_M_FORMAT_MOVE_LINES_DOWN,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D182ED9C__Move_Lines_Down, _LEN_D182ED9C ),					false,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), VK_DOWN, MX_M_FORMAT_MOVE_LINES_DOWN } },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FORMAT_TABIFY,								FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CE1B0D5A__Tabify, _LEN_CE1B0D5A ) },
		{ FALSE,		MX_M_FORMAT_UNTABIFY,							FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_291BFE29__Untabify, _LEN_291BFE29 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FORMAT_COMMENT_SELECTION,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2905B988__Comment_Selection, _LEN_2905B988 ) },
		{ FALSE,		MX_M_FORMAT_UNCOMMENT_SELECTION,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D524AE68_Uncomment__Selection, _LEN_D524AE68 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FORMAT_INCREASE_LINE_INDENT,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E013E416__Increase_Line_Indent, _LEN_E013E416 ) },
		{ FALSE,		MX_M_FORMAT_DECREASE_LINE_INDENT,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8A5CCCB5__Deccrease_Line_Indent, _LEN_8A5CCCB5 ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_FORMAT_DELETE_LINE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_25465489_Delete_Lin_e, _LEN_25465489 ) },
		{ FALSE,		MX_M_FORMAT_DELETE_BLANK_LINES,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_15E9AFA2_Delete__Blank_Lines, _LEN_15E9AFA2 ) },
		{ FALSE,		MX_M_FORMAT_DELETE_LEFT_WORD,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F2328AA0_Deleft_Le_ft_Word, _LEN_F2328AA0 ) },
		{ FALSE,		MX_M_FORMAT_DELETE_RIGHT_WORD,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CBC886D3_Delete_Ri_ght_Word, _LEN_CBC886D3 ) },
		{ FALSE,		MX_M_FORMAT_DELETE_TO_END_OF_LINE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0D9540DD_Delete_to_E_nd_of_Line, _LEN_0D9540DD ) },
		{ FALSE,		MX_M_FORMAT_TRIM_TRAILING_WHITESPACE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D5AB7255_T_rim_Trailing_Whitespace, _LEN_D5AB7255 ) },
	};

	// The menu shown by the arrow beside the toolbar's New button.
	LSW_MENU_LAYOUT CDeusHexMachinaLayout::m_mlFileNewDropDown = {
		MX_M_NEW,
		0,
		0,
		std::size( m_miFileNewMenu ),
		m_miFileNewMenu
	};

	// Tools menu.
	LSW_MENU_ITEM CDeusHexMachinaLayout::m_miToolsMenu[] = {
		//bIsSeperator	dwId											bCheckable	bChecked	bEnabled	lpwcText, stTextLen															bSkip	aHotkey
		{ FALSE,		MX_M_TOOLS_EXPRESSION_EVALUATOR,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7B97062A__Expression_Evaluator, _LEN_7B97062A ),				false,	{ static_cast<BYTE>(FVIRTKEY), VK_F8, MX_M_TOOLS_EXPRESSION_EVALUATOR } },
		{ FALSE,		MX_M_TOOLS_INSPECTOR,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B7ECDC67__Inspector, _LEN_B7ECDC67 ) },
		{ FALSE,		MX_M_TOOLS_FIND_RESULTS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0DD3ACDD_Find__Results, _LEN_0DD3ACDD ) },
		{ FALSE,		MX_M_TOOLS_BOOKMARKS,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BDE34CAC__Bookmarks, _LEN_BDE34CAC ) },
		{ TRUE,			0,												FALSE,		FALSE,		TRUE,		nullptr },
		{ FALSE,		MX_M_TOOLS_WINDOWS_CALCULATOR,					FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E1053BE4_Windows_C_alculator___, _LEN_E1053BE4 ) },
		{ FALSE,		MX_M_TOOLS_WINDOWS_NOTEPAD,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A16E1680_Windows__Notepad___, _LEN_A16E1680 ) },
	};

	// Menus.
	LSW_MENU_LAYOUT CDeusHexMachinaLayout::m_miMenus[] = {
		{
			MX_M_MENU_BAR,
			0,
			0,
			std::size( m_miMenuBar ),
			m_miMenuBar
		},

		{
			MX_M_FILE,
			MX_M_MENU_BAR,
			MX_M_MENU_FILE,
			std::size( m_miFileMenu ),
			m_miFileMenu
		},
		{
			MX_M_NEW,
			MX_M_FILE,
			MX_M_FILE_NEW,
			std::size( m_miFileNewMenu ),
			m_miFileNewMenu
		},
		{
			MX_M_SPECIAL,
			MX_M_FILE,
			MX_M_FILE_SPECIAL,
			std::size( m_miFileSpecialMenu ),
			m_miFileSpecialMenu
		},

		{
			MX_M_EDIT,
			MX_M_MENU_BAR,
			MX_M_MENU_EDIT,
			std::size( m_miEditMenu ),
			m_miEditMenu
		},
		{
			MX_M_COPY_AS,
			MX_M_EDIT,
			MX_M_EDIT_COPY_AS_,
			std::size( m_miEditCopyAsMenu ),
			m_miEditCopyAsMenu
		},
		{
			MX_M_INSERT_OVERWRITE,
			MX_M_EDIT,
			MX_M_EDIT_INSERT_OVERWRITE,
			std::size( m_miEditInsertOverwriteMenu ),
			m_miEditInsertOverwriteMenu
		},
		{
			MX_M_CLIPBOARD,
			MX_M_EDIT,
			MX_M_EDIT_CLIPBOARD_,
			std::size( m_miEditClipboardMenu ),
			m_miEditClipboardMenu
		},

		{
			MX_M_SELECT,
			MX_M_MENU_BAR,
			MX_M_MENU_SELECT,
			std::size( m_miSelectMenu ),
			m_miSelectMenu
		},

		{
			MX_M_FIND,
			MX_M_MENU_BAR,
			MX_M_MENU_FIND,
			std::size( m_miFindMenu ),
			m_miFindMenu
		},

		{
			MX_M_VIEW,
			MX_M_MENU_BAR,
			MX_M_MENU_VIEW,
			std::size( m_miViewMenu ),
			m_miViewMenu
		},
		{
			MX_M_EDIT_AS,
			MX_M_VIEW,
			MX_M_VIEW_EDIT_AS_,
			std::size( m_miViewEditAsMenu ),
			m_miViewEditAsMenu
		},
		{
			MX_M_FONT,
			MX_M_VIEW,
			MX_M_VIEW_FONT,
			std::size( m_miViewFontMenu ),
			m_miViewFontMenu
		},
		{
			MX_M_CHAR_SET,
			MX_M_VIEW,
			MX_M_VIEW_CHARACTER_SET,
			std::size( m_miViewCharSetMenu ),
			m_miViewCharSetMenu
		},
		{
			MX_M_CHAR_SET_STANDARD,
			MX_M_CHAR_SET,
			MX_M_VIEW_CHAR_SET_STANDARD,
			std::size( m_miViewCharSetStandardMenu ),
			m_miViewCharSetStandardMenu
		},
		{
			MX_M_CHAR_SET_INTERNATIONAL,
			MX_M_CHAR_SET,
			MX_M_VIEW_CHAR_SET_INTERNATIONAL,
			std::size( m_miViewCharSetInternationalMenu ),
			m_miViewCharSetInternationalMenu
		},
		

		{
			MX_M_ADDRESSES,
			MX_M_VIEW,
			MX_M_VIEW_ADDRESSES,
			std::size( m_miViewAddressesMenu ),
			m_miViewAddressesMenu
		},
		{
			MX_M_ADDRESSES_DISPLAY_FORMATS,
			MX_M_ADDRESSES,
			MX_M_VIEW_ADDRESSES_DISPLAY_FORMATS,
			std::size( m_miViewAddressesDisplayMenu ),
			m_miViewAddressesDisplayMenu
		},
		{
			MX_M_LINE_WIDTH,
			MX_M_VIEW,
			MX_M_VIEW_LINE_WIDTH,
			std::size( m_miViewLineWidthMenu ),
			m_miViewLineWidthMenu
		},
		{
			MX_M_GROUP_BY,
			MX_M_VIEW,
			MX_M_VIEW_GROUP_BY,
			std::size( m_miViewGroupByMenu ),
			m_miViewGroupByMenu
		},
		{
			MX_M_DIVISION_LINES,
			MX_M_VIEW,
			MX_M_VIEW_DIVISION_LINES,
			std::size( m_miViewDivisionLinesMenu ),
			m_miViewDivisionLinesMenu
		},
		{
			MX_M_LEFT_AREA,
			MX_M_VIEW,
			MX_M_VIEW_LEFT_AREA,
			std::size( m_miViewLeftAreaMenu ),
			m_miViewLeftAreaMenu
		},
		{
			MX_M_RIGHT_AREA,
			MX_M_VIEW,
			MX_M_VIEW_RIGHT_AREA,
			std::size( m_miViewRightAreaMenu ),
			m_miViewRightAreaMenu
		},
		{
			MX_M_HIGHLIGHTING,
			MX_M_VIEW,
			MX_M_VIEW_HIGHLIGHTING,
			std::size( m_miViewHighlightMenu ),
			m_miViewHighlightMenu
		},
		{
			MX_M_HIGHLIGHTING_AUTO_OPS,
			MX_M_HIGHLIGHTING,
			MX_M_VIEW_HIGHLIGHTING_AUTO_HIGHLIGHT_OPS,
			std::size( m_miViewHighlightAutoOpsMenu ),
			m_miViewHighlightAutoOpsMenu
		},
		{
			MX_M_RULER,
			MX_M_VIEW,
			MX_M_VIEW_RULER,
			std::size( m_miViewRulerMenu ),
			m_miViewRulerMenu
		},
		{
			MX_M_RULER_FMT,
			MX_M_RULER,
			MX_M_VIEW_RULER_DISPLAY_FMT,
			std::size( m_miViewRulerFmtMenu ),
			m_miViewRulerFmtMenu
		},
		{
			MX_M_MINI_MAP,
			MX_M_VIEW,
			MX_M_VIEW_MINI_MAP,
			std::size( m_miViewMiniMapMenu ),
			m_miViewMiniMapMenu
		},
		{
			MX_M_STATUS_BAR,
			MX_M_VIEW,
			MX_M_VIEW_STATUS_BAR,
			std::size( m_miViewStatusBarMenu ),
			m_miViewStatusBarMenu
		},
		{
			MX_M_STATUS_BAR_FILE_POS_FMT,
			MX_M_STATUS_BAR,
			MX_M_VIEW_STATUS_BAR_FILE_POS_FORMAT,
			std::size( m_miViewStatusBarFilePosMenu ),
			m_miViewStatusBarFilePosMenu
		},
		{
			MX_M_STATUS_BAR_FILE_SIZE_FMT,
			MX_M_STATUS_BAR,
			MX_M_VIEW_STATUS_BAR_FILE_SIZE_FORMAT,
			std::size( m_miViewStatusBarFileSizeMenu ),
			m_miViewStatusBarFileSizeMenu
		},
		{
			MX_M_STATUS_BAR_SEL_SIZE_FMT,
			MX_M_STATUS_BAR,
			MX_M_VIEW_STATUS_BAR_SEL_SIZE_FORMAT,
			std::size( m_miViewStatusBarSelSizeMenu ),
			m_miViewStatusBarSelSizeMenu
		},
		{
			MX_M_STATUS_BAR_BYTE_VALUE_FMT,
			MX_M_STATUS_BAR,
			MX_M_VIEW_STATUS_BAR_BYTE_VALUE_FORMAT,
			std::size( m_miViewStatusBarByteValueMenu ),
			m_miViewStatusBarByteValueMenu
		},
		{
			MX_M_ENDIAN,
			MX_M_VIEW,
			MX_M_VIEW_ENDIAN,
			std::size( m_miViewEndianMenu ),
			m_miViewEndianMenu
		},

		
		{
			MX_M_FORMAT,
			MX_M_MENU_BAR,
			MX_M_MENU_FORMAT,
			std::size( m_miFormatMenu ),
			m_miFormatMenu
		},
		{
			MX_M_TOOLS,
			MX_M_MENU_BAR,
			MX_M_MENU_TOOLS,
			std::size( m_miToolsMenu ),
			m_miToolsMenu
		},
	};

	// == Functions.
	// Creates the PE Works window.
	CWidget * CDeusHexMachinaLayout::CreateDeusHexMachinaWindow( CWidget * _pwParent, CWindowMemHack * _pmhMemHack ) {
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		CLayoutManager::UnencryptLayouts( m_wlMainWindow, std::size( m_wlMainWindow ),
			vLayouts,
			sStringsW,
			sStrings );

		std::vector<LSW_MENU_LAYOUT> vMenus;
		std::vector<std::vector<LSW_MENU_ITEM> *> vMenuItems;
		std::vector<std::vector<CSecureWString> *> vMenuStrings;
		CLayoutManager::UnencryptMenu( m_miMenus, std::size( m_miMenus ),
			vMenus,
			vMenuItems,
			vMenuStrings );


		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		CDeusHexMachinaWindow::PrepareWindow();
		CWidget * pwThis = plmLayout->CreateWindowX( &vLayouts[0], std::size( m_wlMainWindow ),
			vMenus.size() ? &vMenus[0] : nullptr, vMenus.size(),
			_pwParent, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(_pmhMemHack)) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		CLayoutManager::CleanEncryptedMenu( vMenuItems, vMenuStrings );

		return pwThis;
	}

}	// namespace mx
