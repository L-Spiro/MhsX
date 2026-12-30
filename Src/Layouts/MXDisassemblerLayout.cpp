#include "MXDisassemblerLayout.h"
#include "../DisassemblerWindow/MXDisassemblerWindow.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"
#include "MXLayoutMacros.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>
#include <Layout/LSWLayoutManager.h>


namespace mx {

#define MX_DW_W													1440
#define MX_DW_H													900

	// == Members.
	/** The layout of the window. */
	LSW_WIDGET_LAYOUT CDisassemblerLayout::m_wlMainWindow[] = {
		{
			MX_DISASSEMBLER,
			MX_W_MAINWINDOW,
			nullptr,
			TRUE,
			TRUE,
			120,
			80,
			MX_DW_W,
			MX_DW_H,
			WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | DS_3DLOOK | DS_SETFONT,
			WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,
			MX_MAKE_WCHAR( _T_881E0F73_The_Codefather ), _LEN_881E0F73,
			MX_W_NONE,
		},
		{
			LSW_LT_STATUSBAR,
			MX_W_STATUSBAR,
			STATUSCLASSNAMEW,
			TRUE,
			FALSE,
			0,
			0,
			0,
			0,
			WS_VISIBLE | WS_CHILD | SBARS_SIZEGRIP,
			0,
			nullptr,
			0,
			MX_W_MAINWINDOW,

			nullptr, 0,
			nullptr, 0,
			nullptr, 0,
			nullptr, 0,
			nullptr, 0,
			nullptr, 0,
		},
		{
			LSW_LT_REBAR,
			MX_W_REBAR0,
			REBARCLASSNAMEW,
			TRUE,
			FALSE,
			0,
			0,
			MX_DW_W,
			150,
			WS_VISIBLE | WS_BORDER | WS_CHILD | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NOPARENTALIGN |
				RBS_VARHEIGHT | RBS_BANDBORDERS,
			0,
			nullptr,
			0,
			MX_W_MAINWINDOW,

			MX_PARENT_CLEFT,
			MX_PARENT_CRIGHT,
			MX_PARENT_CTOP,
			nullptr, 0,
			nullptr, 0,
			MX_FIXED_HEIGHT,
		},
		{
			LSW_LT_TOOLBAR,
			MX_W_TOOLBAR0,
			TOOLBARCLASSNAMEW,
			TRUE,
			FALSE,
			0,
			0,
			0,
			0,
			WS_CHILD | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NORESIZE | WS_VISIBLE | CCS_ADJUSTABLE,
			0,
			nullptr,
			0,
			MX_W_MAINWINDOW,
		},
		{
			LSW_LT_MULTISPLITTER,
			MX_W_MAIN_SPLITTER,
			nullptr,
			TRUE,
			FALSE,
			0,
			0,
			MX_DW_W,
			MX_DW_H,
			WS_CHILDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
			0,
			nullptr,
			0,
			MX_W_MAINWINDOW,

			MX_PARENT_VCLEFT,
			MX_PARENT_VCRIGHT,
			MX_PARENT_VCTOP,
			MX_PARENT_VCBOTTOM,
			nullptr, 0,
			nullptr, 0,
		},
		{
			MX_DISASSEMBLER_LISTING,
			MX_W_LISTING,
			nullptr,
			TRUE,
			TRUE,
			0,
			0,
			MX_DW_W,
			MX_DW_H,
			WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | WS_CLIPSIBLINGS,
			0,
			nullptr,
			0,
			MX_W_MAIN_SPLITTER,

			MX_PARENT_VCLEFT,
			MX_PARENT_VCRIGHT,
			MX_PARENT_VCTOP,
			MX_PARENT_VCBOTTOM,
			nullptr, 0,
			nullptr, 0,
		},
	};

#undef MX_DW_H
#undef MX_DW_W

	/** The layout of a dockable pane (the ID, size, and title are set when it is created). */
	LSW_WIDGET_LAYOUT CDisassemblerLayout::m_wlDock[] = {
		{
			MX_DISASSEMBLER_DOCK,
			MX_W_NONE,
			nullptr,
			TRUE,
			TRUE,
			0,
			0,
			300,
			200,
			WS_VISIBLE,
			0,
			nullptr,
			0,
			0,

			MX_PARENT_VCLEFT,
			MX_PARENT_VCRIGHT,
			MX_PARENT_VCTOP,
			MX_PARENT_VCBOTTOM,
			nullptr, 0,
			nullptr, 0,
		},
	};

	/** The menu bar. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miMenuBar[] = {
		{ FALSE,		MX_M_MENU_FILE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_854A6B8B__File, _LEN_854A6B8B ) },
		{ FALSE,		MX_M_MENU_EDIT,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_88E08381__Edit, _LEN_88E08381 ) },
		{ FALSE,		MX_M_MENU_VIEW,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F728F615__View, _LEN_F728F615 ) },
		{ FALSE,		MX_M_MENU_NAVIGATE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D602C461__Navigate, _LEN_D602C461 ) },
		{ FALSE,		MX_M_MENU_SEARCH,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_339FACEA__Search, _LEN_339FACEA ) },
		{ FALSE,		MX_M_MENU_ANALYZE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EC33E56D__Analyze, _LEN_EC33E56D ) },
	};

	/** The File menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miFileMenu[] = {
		{ FALSE,		MX_M_FILE_OPEN,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0C694678__Open_File___, _LEN_0C694678 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'O', MX_M_FILE_OPEN } },
		{ FALSE,		MX_M_FILE_OPEN_RAW,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_60EDB1D5_Open__Raw_Binary___, _LEN_60EDB1D5 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'O', MX_M_FILE_OPEN_RAW } },
		{ FALSE,		MX_M_FILE_PROCESS,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_76C1C044_Disassemble__Process, _LEN_76C1C044 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'P', MX_M_FILE_PROCESS } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_FILE_SAVE_PATCHED,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D8C860FE__Save_Patched_File___, _LEN_D8C860FE ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'S', MX_M_FILE_SAVE_PATCHED } },
		{ FALSE,		MX_M_FILE_EXPORT_PATCHES,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_943649AB__Export_Patches___, _LEN_943649AB ) },
		{ FALSE,		MX_M_FILE_IMPORT_PATCHES,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9D50C272__Import_Patches___, _LEN_9D50C272 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_FILE_EXPORT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C992A606_E_xport___, _LEN_C992A606 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'E', MX_M_FILE_EXPORT } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_FILE_CLOSE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_74D51E55__Close, _LEN_74D51E55 ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'W', MX_M_FILE_CLOSE } },
	};

	/** The Edit menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miEditMenu[] = {
		{ FALSE,		MX_M_EDIT_COPY,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6917537F__Copy_Lines, _LEN_6917537F ) },
		{ FALSE,		MX_M_EDIT_COPY_ADDRESS,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_43FCD42E_Copy__Address, _LEN_43FCD42E ) },
		{ FALSE,		MX_M_EDIT_COPY_FUNCTION,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8C891AFF_Copy__Function, _LEN_8C891AFF ) },
		{ FALSE,		MX_M_EDIT_COPY_LS_CODE,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_FFC58029_Copy_Function_as__LS_code, _LEN_FFC58029 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_EDIT_RENAME,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BE4D191C__Rename___, _LEN_BE4D191C ) },
		{ FALSE,		MX_M_EDIT_COMMENT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_609308CF_Co_mment___, _LEN_609308CF ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_EDIT_OPERAND,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5A80DC1A_O_perand, _LEN_5A80DC1A ) },
		{ FALSE,		MX_M_EDIT_DATA,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A426AEF8__Data, _LEN_A426AEF8 ) },
		{ FALSE,		MX_M_EDIT_ENUMS,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A160690F__Enumerations___, _LEN_A160690F ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_EDIT_ASSEMBLE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F582AF0B_As_semble___, _LEN_F582AF0B ) },
		{ FALSE,		MX_M_EDIT_BYTES,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CE80D3C3_Edit_B_ytes___, _LEN_CE80D3C3 ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'E', MX_M_EDIT_BYTES } },
		{ FALSE,		MX_M_EDIT_NOP,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6C5562BF_Fill_with__NOPs, _LEN_6C5562BF ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_EDIT_REVERT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1D9C2136_Re_vert_Change, _LEN_1D9C2136 ) },
		{ FALSE,		MX_M_EDIT_REVERT_ALL,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3E21AEEA_Revert_All_C_hanges___, _LEN_3E21AEEA ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_EDIT_EXPORT_SELECTION,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_B58124E9_Export_Se_lection___, _LEN_B58124E9 ) },
	};

	/** The Operand menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miOperandMenu[] = {
		{ FALSE,		MX_M_OPERAND_DEFAULT,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EBB45285__Default, _LEN_EBB45285 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_OPERAND_HEX,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_473722EC__Hexadecimal, _LEN_473722EC ) },
		{ FALSE,		MX_M_OPERAND_DECIMAL,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DCF01BC3_D_ecimal, _LEN_DCF01BC3 ) },
		{ FALSE,		MX_M_OPERAND_BINARY,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_418F9E48__Binary, _LEN_418F9E48 ) },
		{ FALSE,		MX_M_OPERAND_CHAR,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_564B3DD8__Character, _LEN_564B3DD8 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_OPERAND_OFFSET,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_DE65BD9D__Offset, _LEN_DE65BD9D ) },
		{ FALSE,		MX_M_OPERAND_ENUM,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6478DA56_E_numeration___, _LEN_6478DA56 ) },
	};

	/** The Data menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miDataMenu[] = {
		{ FALSE,		MX_M_DATA_BYTE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9415C7F5__Byte, _LEN_9415C7F5 ) },
		{ FALSE,		MX_M_DATA_WORD,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CA24288A__Word, _LEN_CA24288A ) },
		{ FALSE,		MX_M_DATA_DWORD,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_75373EF4__Double_Word, _LEN_75373EF4 ) },
		{ FALSE,		MX_M_DATA_QWORD,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1DB2F10A__Quad_Word, _LEN_1DB2F10A ) },
		{ FALSE,		MX_M_DATA_FLOAT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AE71C104__Float, _LEN_AE71C104 ) },
		{ FALSE,		MX_M_DATA_DOUBLE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_049D763F_D_ouble, _LEN_049D763F ) },
		{ FALSE,		MX_M_DATA_POINTER,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3AEE3AF2__Pointer, _LEN_3AEE3AF2 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_DATA_STRING,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_19D1C5E4__String, _LEN_19D1C5E4 ) },
		{ FALSE,		MX_M_DATA_STRING16,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D61E55BF__UTF_16_String, _LEN_D61E55BF ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_DATA_ARRAY,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D3FD6B8F__Array___, _LEN_D3FD6B8F ) },
		{ FALSE,		MX_M_DATA_UNDEFINE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F9019B2D_U_ndefine_Data, _LEN_F9019B2D ) },
	};

	/** The View menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miViewMenu[] = {
		{ FALSE,		MX_M_VIEW_WORKSPACE,		TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_48A58DF5__Workspace, _LEN_48A58DF5 ),											FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '1', MX_M_VIEW_WORKSPACE } },
		{ FALSE,		MX_M_VIEW_INSPECTOR,		TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_55B9AE04_Instruction__Inspector, _LEN_55B9AE04 ),								FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '2', MX_M_VIEW_INSPECTOR } },
		{ FALSE,		MX_M_VIEW_REGISTERS,		TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_C4BA6FDA__Registers, _LEN_C4BA6FDA ),											FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '3', MX_M_VIEW_REGISTERS } },
		{ FALSE,		MX_M_VIEW_XREFS,			TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_5DA2814B_Cross__References, _LEN_5DA2814B ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '4', MX_M_VIEW_XREFS } },
		{ FALSE,		MX_M_VIEW_FLOW,				TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_A9E6D657_Control__Flow, _LEN_A9E6D657 ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '5', MX_M_VIEW_FLOW } },
		{ FALSE,		MX_M_VIEW_CALLS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EF2E63E4_C_all_Graph, _LEN_EF2E63E4 ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '6', MX_M_VIEW_CALLS } },
		{ FALSE,		MX_M_VIEW_CALLTREE,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A4DB2E78_Callers_and_Call_ees, _LEN_A4DB2E78 ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '7', MX_M_VIEW_CALLTREE } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_VIEW_NAMES,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_95E7D6D1__Names, _LEN_95E7D6D1 ),																FALSE,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F4, MX_M_VIEW_NAMES } },
		{ FALSE,		MX_M_VIEW_IMPORTS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_707FBF46__Imports, _LEN_707FBF46 ) },
		{ FALSE,		MX_M_VIEW_EXPORTS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_00FEB73A_E_xports, _LEN_00FEB73A ) },
		{ FALSE,		MX_M_VIEW_SEGMENTS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_210D3A15_Se_gments, _LEN_210D3A15 ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F7, MX_M_VIEW_SEGMENTS } },
		{ FALSE,		MX_M_VIEW_STRINGS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E69058D7_S_trings, _LEN_E69058D7 ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F12, MX_M_VIEW_STRINGS } },
		{ FALSE,		MX_M_VIEW_RESULTS,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_20C12F61_Search__Results, _LEN_20C12F61 ) },
		{ FALSE,		MX_M_VIEW_PATCHES,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_41FFFCAA_Patc_hes, _LEN_41FFFCAA ),																FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '8', MX_M_VIEW_PATCHES } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_VIEW_RESET_LAYOUT,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_48D4766C_Reset__Pane_Layout, _LEN_48D4766C ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_VIEW_OVERVIEW,			TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_F331E1AF__Overview_Strip, _LEN_F331E1AF ) },
		{ FALSE,		MX_M_VIEW_BYTES,			TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_C596DCD1_Show__Bytes, _LEN_C596DCD1 ) },
		{ FALSE,		MX_M_VIEW_ARROWS,			TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_FE38ADE9_Branch__Arrows, _LEN_FE38ADE9 ) },
		{ FALSE,		MX_M_VIEW_LOWERCASE,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1D512DC9__Lowercase_Mnemonics, _LEN_1D512DC9 ) },
		{ FALSE,		MX_M_VIEW_HARDWARE_NAMES,	TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_5227F1E4__Hardware_Register_Names, _LEN_5227F1E4 ) },
		{ FALSE,		MX_M_VIEW_STACK,			TRUE,		TRUE,		TRUE,		MW_MENU_TXT( _T_9B0EAE73__Stack_Pointer, _LEN_9B0EAE73 ) },
	};

	/** The Navigate menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miNavigateMenu[] = {
		{ FALSE,		MX_M_NAVIGATE_GOTO,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4E6E094F__Go_To___, _LEN_4E6E094F ),											FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'G', MX_M_NAVIGATE_GOTO } },
		{ FALSE,		MX_M_NAVIGATE_JUMP,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D52BA9F6__Jump_Anywhere___, _LEN_D52BA9F6 ),													FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'P', MX_M_NAVIGATE_JUMP } },
		{ FALSE,		MX_M_NAVIGATE_BACK,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_641B9CAC__Back, _LEN_641B9CAC ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_LEFT, MX_M_NAVIGATE_BACK } },
		{ FALSE,		MX_M_NAVIGATE_FORWARD,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EF7B7DDC__Forward, _LEN_EF7B7DDC ),											FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_RIGHT, MX_M_NAVIGATE_FORWARD } },
		{ FALSE,		MX_M_NAVIGATE_HISTORY,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_802C9DF6__History___, _LEN_802C9DF6 ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'H', MX_M_NAVIGATE_HISTORY } },
		{ FALSE,		MX_M_NAVIGATE_FOLLOW,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5B3DA2C0_F_ollow_Reference, _LEN_5B3DA2C0 ) },
		{ FALSE,		MX_M_NAVIGATE_XREFS,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_93131BB3_Show__Cross_References, _LEN_93131BB3 ) },
		{ FALSE,		MX_M_NAVIGATE_NEXT_USE,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_18453534_Next__Use_of_Highlighted_Word, _LEN_18453534 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_DOWN, MX_M_NAVIGATE_NEXT_USE } },
		{ FALSE,		MX_M_NAVIGATE_PREV_USE,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A68FC84F_Pre_vious_Use_of_Highlighted_Word, _LEN_A68FC84F ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_UP, MX_M_NAVIGATE_PREV_USE } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_NAVIGATE_NEXT_FUNCTION,	FALSE,	FALSE,		TRUE,		MW_MENU_TXT( _T_7CCF735F__Next_Function, _LEN_7CCF735F ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_DOWN, MX_M_NAVIGATE_NEXT_FUNCTION } },
		{ FALSE,		MX_M_NAVIGATE_PREV_FUNCTION,	FALSE,	FALSE,		TRUE,		MW_MENU_TXT( _T_D04468D4__Previous_Function, _LEN_D04468D4 ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), VK_UP, MX_M_NAVIGATE_PREV_FUNCTION } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_NAVIGATE_RESET,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AC019C0B__Reset_Vector, _LEN_AC019C0B ) },
		{ FALSE,		MX_M_NAVIGATE_NMI,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_D6481856_N_MI_Vector, _LEN_D6481856 ) },
		{ FALSE,		MX_M_NAVIGATE_IRQ,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C09497E8__IRQ_Vector, _LEN_C09497E8 ) },
		{ FALSE,		MX_M_NAVIGATE_PC,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_70D84D6E_Program__Counter, _LEN_70D84D6E ),									FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'J', MX_M_NAVIGATE_PC } },
	};

	/** The Analyze menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miAnalyzeMenu[] = {
		{ FALSE,		MX_M_ANALYZE_AGAIN,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_34140DD0__Analyze_Again, _LEN_34140DD0 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY), VK_F5, MX_M_ANALYZE_AGAIN } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_ANALYZE_CODE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3515F49D_Mark_as__Code, _LEN_3515F49D ) },
		{ FALSE,		MX_M_ANALYZE_DATA,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EFF33766_Mark_as__Data, _LEN_EFF33766 ) },
		{ FALSE,		MX_M_ANALYZE_FUNCTION,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_704F53F5_Create__Function, _LEN_704F53F5 ) },
		{ FALSE,		MX_M_ANALYZE_SWITCH_MODE,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_4B192471_Switch_ARM__Thumb, _LEN_4B192471 ) },
		{ FALSE,		MX_M_ANALYZE_UNDEFINE,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8CF71B62__Undefine, _LEN_8CF71B62 ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_ANALYZE_UNDOCUMENTED,	TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6499ACAE_Follow_Undocumented__Opcodes, _LEN_6499ACAE ) },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_ANALYZE_LIVE_SYNC,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EDD681C6__Live_Sync, _LEN_EDD681C6 ),											FALSE,	{ static_cast<BYTE>(FVIRTKEY), VK_F9, MX_M_ANALYZE_LIVE_SYNC } },
		{ FALSE,		MX_M_ANALYZE_FOLLOW_PC,		TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_69B01790_Follow__Program_Counter, _LEN_69B01790 ) },
	};

	/** The Search menu. */
	LSW_MENU_ITEM CDisassemblerLayout::m_miSearchMenu[] = {
		{ FALSE,		MX_M_SEARCH_FIND,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6E0D9949__Find___, _LEN_6E0D9949 ),																FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'F', MX_M_SEARCH_FIND } },
		{ FALSE,		MX_M_SEARCH_BYTES,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_7A8DC5CB_Find__Bytes___, _LEN_7A8DC5CB ),														FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), 'B', MX_M_SEARCH_BYTES } },
		{ FALSE,		MX_M_SEARCH_TEXT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_84516989_Find__Text_in_Listing___, _LEN_84516989 ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), 'T', MX_M_SEARCH_TEXT } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_SEARCH_NEXT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F6024D9D_Find__Next, _LEN_F6024D9D ),															FALSE,	{ static_cast<BYTE>(FVIRTKEY), VK_F3, MX_M_SEARCH_NEXT } },
		{ FALSE,		MX_M_SEARCH_PREVIOUS,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E0E59780_Find__Previous, _LEN_E0E59780 ),														FALSE,	{ static_cast<BYTE>(FVIRTKEY | FSHIFT), VK_F3, MX_M_SEARCH_PREVIOUS } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_M_SEARCH_STOP,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_40231B7E__Stop_Searching, _LEN_40231B7E ) },
	};

	/** The menus. */
	LSW_MENU_LAYOUT CDisassemblerLayout::m_miMenus[] = {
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
			MX_M_EDIT,
			MX_M_MENU_BAR,
			MX_M_MENU_EDIT,
			std::size( m_miEditMenu ),
			m_miEditMenu
		},
		{
			MX_M_OPERAND,
			MX_M_EDIT,
			MX_M_EDIT_OPERAND,
			std::size( m_miOperandMenu ),
			m_miOperandMenu
		},
		{
			MX_M_DATA,
			MX_M_EDIT,
			MX_M_EDIT_DATA,
			std::size( m_miDataMenu ),
			m_miDataMenu
		},
		{
			MX_M_VIEW,
			MX_M_MENU_BAR,
			MX_M_MENU_VIEW,
			std::size( m_miViewMenu ),
			m_miViewMenu
		},
		{
			MX_M_NAVIGATE,
			MX_M_MENU_BAR,
			MX_M_MENU_NAVIGATE,
			std::size( m_miNavigateMenu ),
			m_miNavigateMenu
		},
		{
			MX_M_ANALYZE,
			MX_M_MENU_BAR,
			MX_M_MENU_ANALYZE,
			std::size( m_miAnalyzeMenu ),
			m_miAnalyzeMenu
		},
		{
			MX_M_SEARCH,
			MX_M_MENU_BAR,
			MX_M_MENU_SEARCH,
			std::size( m_miSearchMenu ),
			m_miSearchMenu
		},
	};

	// == Functions.
	/**
	 * Creates the Disassembler window.
	 *
	 * \param _pwParent The parent.
	 * \param _pmhMemHack The MemHack object (for disassembling the emulated process).
	 * \return Returns the window, or nullptr on failure.
	 **/
	CWidget * CDisassemblerLayout::CreateDisassemblerWindow( CWidget * _pwParent, CWindowMemHack * _pmhMemHack ) {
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
		CDisassemblerWindow::PrepareWindow();
		CWidget * pwThis = plmLayout->CreateWindowX( &vLayouts[0], std::size( m_wlMainWindow ),
			vMenus.size() ? &vMenus[0] : nullptr, vMenus.size(),
			_pwParent, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(_pmhMemHack)) );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		CLayoutManager::CleanEncryptedMenu( vMenuItems, vMenuStrings );

		return pwThis;
	}

	/**
	 * Creates a dockable pane of the Disassembler window.
	 *
	 * \param _pwParent The dock target the pane is created in.
	 * \param _wId The ID of the pane.
	 * \param _swsTitle The title of the pane.
	 * \param _dwWidth The initial width.
	 * \param _dwHeight The initial height.
	 * \return Returns the pane, or nullptr on failure.
	 **/
	CWidget * CDisassemblerLayout::CreateDock( CWidget * _pwParent, WORD _wId, const CSecureWString &_swsTitle, DWORD _dwWidth, DWORD _dwHeight ) {
		std::vector<LSW_WIDGET_LAYOUT> vLayouts;
		std::vector<CSecureString> sStrings;
		std::vector<CSecureWString> sStringsW;
		CLayoutManager::UnencryptLayouts( m_wlDock, std::size( m_wlDock ),
			vLayouts,
			sStringsW,
			sStrings );
		if ( vLayouts.empty() ) { return nullptr; }
		vLayouts[0].wId = _wId;
		vLayouts[0].dwWidth = _dwWidth;
		vLayouts[0].dwHeight = _dwHeight;
		vLayouts[0].pwcText = _swsTitle.c_str();
		vLayouts[0].sTextLen = _swsTitle.size();
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		CWidget * pwThis = plmLayout ? plmLayout->CreateWindowX( &vLayouts[0], vLayouts.size(), nullptr, 0, _pwParent ) : nullptr;
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		return pwThis;
	}

}
