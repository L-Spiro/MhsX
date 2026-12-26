#include "MXPeWorksLayout.h"
#include "../PE/MXPeFileView.h"
#include "../PE/MXPeWorksWindow.h"
#include "../Utilities/MXUtilities.h"
#include "../Strings/MXStringDecoder.h"
#include "MXLayoutMacros.h"
#include "MXLayoutManager.h"

#include <Base/LSWBase.h>
//#include <Base/LSWWndClassEx.h>
//#include <Layout/LSWLayoutManager.h>

namespace mx {

#define MX_PEW_W				1460
#define MX_PEW_H				940
	// == Members.
	// The layout for the PE Works window.
	LSW_WIDGET_LAYOUT CPeWorksLayout::m_wlMainWindow[] = {
		{
			MX_PE_WORKS,							// ltType
			MX_PEW_MAINWINDOW,						// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			TRUE,									// bActive
			135,									// iLeft
			150,									// iTop
			MX_PEW_W,								// dwWidth
			MX_PEW_H,								// dwHeight
			WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPSIBLINGS | DS_3DLOOK | DS_SETFONT,				// dwStyle
			WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,	// dwStyleEx
			MX_MAKE_WCHAR( _T_D09DA91D_PE_Works ),	// pwcText
			_LEN_D09DA91D,							// sTextLen
			MX_PEW_NONE,							// dwParentId
			/*
			MX_PARENT_VCLEFT,						// pcLeftSizeExp
			MX_PARENT_VCRIGHT,						// pcRightSizeExp
			MX_PARENT_VCTOP,						// pcTopSizeExp
			MX_PARENT_VCBOTTOM,						// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			nullptr, 0,								// pcHeightSizeExp
			*/
		},
		{
			LSW_LT_STATUSBAR,						// ltType
			MX_PEW_STATUSBAR,						// wId
			STATUSCLASSNAMEW,						// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			0,										// dwWidth
			0,										// dwHeight
			WS_VISIBLE | WS_CHILD | SBARS_SIZEGRIP,	// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_PEW_MAINWINDOW,						// dwParentId

			nullptr, 0,								// pcLeftSizeExp
			nullptr, 0,								// pcRightSizeExp
			nullptr, 0,								// pcTopSizeExp
			nullptr, 0,								// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			nullptr, 0,								// pcHeightSizeExp
		},
#if 1
		{
			LSW_LT_REBAR,							// ltType
			MX_PEW_REBAR0,							// wId
			REBARCLASSNAMEW,						// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			m_wlMainWindow[0].dwWidth,				// dwWidth
			150,									// dwHeight
			//WS_CHILDWINDOW | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TBSTYLE_TRANSPARENT | TBSTYLE_REGISTERDROP | TBSTYLE_LIST | TBSTYLE_FLAT | CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_NORESIZE | CCS_NOMOVEY,
			WS_VISIBLE | WS_BORDER | WS_CHILD | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NOPARENTALIGN |
				RBS_VARHEIGHT | RBS_BANDBORDERS,		// dwStyle
			0,//WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_TOOLWINDOW,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_PEW_MAINWINDOW,						// dwParentId

			MX_PARENT_CLEFT,//MX_LOCK_LEFT,							// pcLeftSizeExp
			MX_PARENT_CRIGHT,							// pcRightSizeExp
			MX_PARENT_CTOP,							// pcTopSizeExp
			nullptr, 0,								// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			MX_FIXED_HEIGHT,						// pcHeightSizeExp
		},
		{
			LSW_LT_TOOLBAR,							// ltType
			MX_PEW_TOOLBAR0,						// wId
			TOOLBARCLASSNAMEW,						// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			0,										// dwWidth
			0,										// dwHeight
			WS_CHILD | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | WS_CLIPCHILDREN |
				WS_CLIPSIBLINGS | CCS_NODIVIDER | CCS_NORESIZE | WS_VISIBLE | CCS_ADJUSTABLE,									// dwStyle
			0,										// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_PEW_MAINWINDOW,						// dwParentId
		},
#endif
		{
			LSW_LT_TAB,								// ltType
			MX_PEW_TABS,							// wId
			nullptr,								// lpwcClass
			TRUE,									// bEnabled
			FALSE,									// bActive
			0,										// iLeft
			0,										// iTop
			255,									// dwWidth
			110,									// dwHeight
			WS_CHILDWINDOW | WS_VISIBLE | WS_TABSTOP | TCS_HOTTRACK | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,				// dwStyle
			WS_EX_ACCEPTFILES,						// dwStyleEx
			nullptr,								// pwcText
			0,										// sTextLen
			MX_PEW_MAINWINDOW,						// dwParentId

			MX_PARENT_VCLEFT,						// pcLeftSizeExp
			MX_PARENT_VCRIGHT,						// pcRightSizeExp
			MX_PARENT_VCTOP,						// pcTopSizeExp
			MX_PARENT_VCBOTTOM,						// pcBottomSizeExp
			nullptr, 0,								// pcWidthSizeExp
			nullptr, 0,								// pcHeightSizeExp
		},
	};

#undef MX_PEW_W
#undef MX_PEW_H

	// Menu bar items for the main window.
	LSW_MENU_ITEM CPeWorksLayout::m_miMenuBar[] = {
		//bIsSeperator	dwId						bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_PEW_MENU_FILE,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_854A6B8B__File, _LEN_854A6B8B ) },
		{ FALSE,		MX_PEW_MENU_EDIT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_88E08381__Edit, _LEN_88E08381 ) },
		{ FALSE,		MX_PEW_MENU_VIEW,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F728F615__View, _LEN_F728F615 ) },
		{ FALSE,		MX_PEW_MENU_TOOLS,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_8D2E41E6__Tools, _LEN_8D2E41E6 ) },
		/*{ FALSE,		MX_PEW_MENU_SEARCH,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_339FACEA__Search, _LEN_339FACEA ) },
		{ FALSE,		MX_PEW_MENU_WINDOW,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_0C8B8E90__Window, _LEN_0C8B8E90 ) },
		{ FALSE,		MX_PEW_MENU_HELP,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_01520137__Help, _LEN_01520137 ) },*/
	};

	// File menu.
	LSW_MENU_ITEM CPeWorksLayout::m_miFileMenu[] {
		//bIsSeperator	dwId						bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_PEW_OPENPE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AA07B047__Open_PE_File___, _LEN_AA07B047 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'O', MX_PEW_OPENPE } },
		{ FALSE,		MX_PEW_OPENRECENT,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EA79B404_Open__Recent, _LEN_EA79B404 ) },
		{ FALSE,		MX_PEW_OPEN_IN_HEX,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C37C02DF_Open_in_Deus__Hex_Machina, _LEN_C37C02DF ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'H', MX_PEW_OPEN_IN_HEX } },
		{ TRUE,			0,							FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_CLOSE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_74D51E55__Close, _LEN_74D51E55 ),													FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), 'W', MX_PEW_CLOSE } },
		{ FALSE,		MX_PEW_CLOSE_ALL,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_F3C763FB_Close_A_ll, _LEN_F3C763FB ),												FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'W', MX_PEW_CLOSE_ALL } },
	};

	/** The Edit menu. */
	LSW_MENU_ITEM CPeWorksLayout::m_miEditMenu[] = {
		//bIsSeperator	dwId							bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_PEW_COPY_PAGE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5913FE21_Copy__Page_as_Text, _LEN_5913FE21 ),										FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL | FSHIFT), 'C', MX_PEW_COPY_PAGE } },
		{ TRUE,			0,								FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_COPY_FIELD,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_05239A67_Copy__Field, _LEN_05239A67 ) },
		{ FALSE,		MX_PEW_COPY_VALUE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_43A1870B_Copy__Value, _LEN_43A1870B ) },
		{ FALSE,		MX_PEW_COPY_OFFSET,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EF323132_Copy__Offset, _LEN_EF323132 ) },
		{ FALSE,		MX_PEW_COPY_BYTES,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C928AB0C_Copy__Raw_Bytes, _LEN_C928AB0C ) },
		{ FALSE,		MX_PEW_COPY_DESC,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_03939D2C_Copy__Desc, _LEN_03939D2C ) },
		{ FALSE,		MX_PEW_COPY_ALL,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9B7D368F_Copy_A_ll, _LEN_9B7D368F ) },
		{ FALSE,		MX_PEW_COPY_FIELD_VALUE,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E9B5F487_Copy_F_ield__Value, _LEN_E9B5F487 ) },
		{ TRUE,			0,								FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_COPY_EXPAND_SELECTED,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BBEDF334_Expand_Selec_ted, _LEN_BBEDF334 ) },
		{ FALSE,		MX_PEW_COPY_EXPAND_ALL,			FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_465B3E6C_E_xpand_All, _LEN_465B3E6C ) },
		{ FALSE,		MX_PEW_COPY_COLLAPSE_SELECTED,	FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_89E206F0_C_ollapse_Selected, _LEN_89E206F0 ) },
		{ FALSE,		MX_PEW_COPY_COLLAPSE_ALL,		FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_99D9F557__Collapse_All, _LEN_99D9F557 ) },
	};

	/** The View menu. */
	LSW_MENU_ITEM CPeWorksLayout::m_miViewMenu[] = {
		//bIsSeperator	dwId																	bCheckable	bChecked	bEnabled	
		{ FALSE,		MX_PEW_BACK,															FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_34A422DF_Bac_k, _LEN_34A422DF ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_LEFT, MX_PEW_BACK } },
		{ FALSE,		MX_PEW_FORWARD,															FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EF7B7DDC__Forward, _LEN_EF7B7DDC ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FALT), VK_RIGHT, MX_PEW_FORWARD } },
		{ TRUE,			0,																		FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_OVERVIEW,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6C758303__Overview, _LEN_6C758303 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '1', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_OVERVIEW } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_STRUCTURE,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6118ECB4_PE__Structure, _LEN_6118ECB4 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '2', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_STRUCTURE } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_SECTIONS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A0201120__Sections, _LEN_A0201120 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '3', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_SECTIONS } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DATA_DIRECTORIES,				TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_24DCF933_Data_Di_rectories, _LEN_24DCF933 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '7', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DATA_DIRECTORIES } },
		{ TRUE,			0,																		FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_IMPORTS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_707FBF46__Imports, _LEN_707FBF46 ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '4', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_IMPORTS } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_EXPORTS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E4C4461A__Exports, _LEN_E4C4461A ),							FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '5', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_EXPORTS } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DEPENDENCIES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9504BFB0__Dependencies, _LEN_9504BFB0 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '6', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DEPENDENCIES } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RELOCATIONS,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_39BA1505_Re_locations, _LEN_39BA1505 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '9', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RELOCATIONS } },
		{ TRUE,			0,																		FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RESOURCES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_AD587B09_Reso_urces, _LEN_AD587B09 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '8', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RESOURCES } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_STRINGS,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_50C4ADAC_Stri_ngs, _LEN_50C4ADAC ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_ENTROPY,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_89CF563B_Entrop_y_Analysis, _LEN_89CF563B ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DISASSEMBLY,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_96E13B49_Disassembly, _LEN_96E13B49 ) },
		{ TRUE,			0,																		FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_EXCEPTIONS,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_1D391D06_E_xception_Table, _LEN_1D391D06 ),						FALSE,	{ static_cast<BYTE>(FVIRTKEY | FCONTROL), '0', MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_EXCEPTIONS } },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_TLS,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6106A9D5__TLS, _LEN_6106A9D5 ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_LOAD_CONFIG,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_2B39883E_Load_Confi_guration, _LEN_2B39883E ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DEBUG,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_3E7CC92C_De_bug_Information, _LEN_3E7CC92C ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_SIGNATURES,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_A1662C8A_Digit_al_Signatures, _LEN_A1662C8A ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RICH_HEADER,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5F9860DD_Ric_h_Header, _LEN_5F9860DD ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DOTNET,						TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_254DAD0D__NET_Ins_pector, _LEN_254DAD0D ) },
		{ TRUE,			0,																		FALSE,		FALSE,		TRUE,		nullptr,  0 },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_ADDRESS_CONVERTER,			TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_6473069F_Address__Converter, _LEN_6473069F ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_COMPARISON,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_29BAAEEA_File_Co_mparison, _LEN_29BAAEEA ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_VALIDATION,					TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BFD5C4B0__Validation, _LEN_BFD5C4B0 ) },
		{ FALSE,		MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_COFF,							TRUE,		FALSE,		TRUE,		MW_MENU_TXT( _T_CE45EA99_COFF_Inspector, _LEN_CE45EA99 ) },
	};

	// Tools menu.
	LSW_MENU_ITEM CPeWorksLayout::m_miToolsMenu[] = {
		//bIsSeperator	dwId																	bCheckable	bChecked	bEnabled
		{ FALSE,		MX_PEW_SYMBOL_SETTINGS,													FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_BEF6C5E7_Symbol__Settings___, _LEN_BEF6C5E7 ) },
	};

	// Menus.
	LSW_MENU_LAYOUT CPeWorksLayout::m_miMenus[] = {
		{
			MX_PEW_MENU_BAR,
			0,
			0,
			std::size( m_miMenuBar ),
			m_miMenuBar
		},
		{
			MX_PEW_FILE,
			MX_PEW_MENU_BAR,
			MX_PEW_MENU_FILE,
			std::size( m_miFileMenu ),
			m_miFileMenu
		},
		{
			MX_PEW_EDIT,
			MX_PEW_MENU_BAR,
			MX_PEW_MENU_EDIT,
			std::size( m_miEditMenu ),
			m_miEditMenu
		},
		{
			MX_PEW_VIEW,
			MX_PEW_MENU_BAR,
			MX_PEW_MENU_VIEW,
			std::size( m_miViewMenu ),
			m_miViewMenu
		},
		{
			MX_PEW_TOOLS,
			MX_PEW_MENU_BAR,
			MX_PEW_MENU_TOOLS,
			std::size( m_miToolsMenu ),
			m_miToolsMenu
		},
	};

	// == Functions.
	// Creates the PE Works window.
	CWidget * CPeWorksLayout::CreatePeWorksWindow( CWidget * _pwParent ) {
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
		CPeWorksWindow::PreparePeWorks();
		CWidget * pwThis = plmLayout->CreateWindowX( &vLayouts[0], std::size( m_wlMainWindow ),
			vMenus.size() ? &vMenus[0] : nullptr, vMenus.size(),
			_pwParent );
		CLayoutManager::CleanEncryptedStrings( sStringsW, sStrings );
		CLayoutManager::CleanEncryptedMenu( vMenuItems, vMenuStrings );

		return pwThis;
	}

}	// namespace mx
