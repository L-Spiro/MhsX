#include "MXPeWorksWindow.h"

#include "../CodePages/MXCodePages.h"
#include "../HexEditor/MXDeusHexMachinaWindow.h"
#include "../Layouts/MXLayoutMacros.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Layouts/MXMainWindowLayout.h"
#include "../Layouts/MXPeWorksLayout.h"
#include "../Layouts/MXSymbolSettingsLayout.h"
#include "../MainWindow/MXMhsMainWindow.h"
#include "../Strings/MXStringDecoder.h"
#include "../Symbols/MXSymbolManager.h"
#include "../System/MXSystem.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>
#include <Base/LSWWndClassEx.h>
#include <Rebar/LSWRebar.h>
#include <ToolBar/LSWToolBar.h>
#include <TreeListView/LSWTreeListView.h>

#include <algorithm>
#include <commdlg.h>
#include <cstring>
#include <filesystem>
#include <memory>
#include <strsafe.h>

#define MW_HEX_PRINT			BytesToHexWithSpaces

#define MX_PRINT_FILE_OFFSET( DST, OFF, TYPE, SECURESTRING )															\
	SECURESTRING.SecureClear();																							\
	std::swprintf( DST, L"%s (%I64u)", CUtilities::ToHex( OFF, SECURESTRING, 8 ), OFF );								\
	OFF += sizeof( TYPE )


#define MW_PE_FIELD				0
#define MW_PE_VALUE				1
#define MW_PE_OFFSET			2
#define MW_PE_BYTES				3
#define MW_PE_DESC				4

namespace mx {

	// == Members.
	// The main window class.
	ATOM CPeWorksWindow::m_aAtom = 0;

	CPeWorksWindow::CPeWorksWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout.ChangeClass( reinterpret_cast<LPCWSTR>(m_aAtom) ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ) {
		struct MX_ICON {
			wchar_t							wcGlyph;
			wchar_t							wcFallback;
			COLORREF						crColor;
		};
		const MX_ICON iIcons[MX_I_TOTAL] = {
			{ wchar_t( 0xE8E5 ), wchar_t( 0x2197 ), RGB( 0xC8, 0x82, 0x00 ) },
			{ wchar_t( 0xE711 ), wchar_t( 0x2715 ), RGB( 0xC4, 0x2B, 0x1C ) },
			{ wchar_t( 0xE72B ), wchar_t( 0x2190 ), RGB( 0x2B, 0x57, 0x9A ) },
			{ wchar_t( 0xE72A ), wchar_t( 0x2192 ), RGB( 0x2B, 0x57, 0x9A ) },
			{ wchar_t( 0xE80F ), wchar_t( 0x2302 ), RGB( 0x00, 0x78, 0xD4 ) },
			{ wchar_t( 0xE8FD ), wchar_t( 0x2630 ), RGB( 0x00, 0x83, 0x7A ) },
			{ wchar_t( 0xE8A9 ), wchar_t( 0x25A4 ), RGB( 0x6B, 0x4F, 0xBB ) },
			{ wchar_t( 0xE896 ), wchar_t( 0x2193 ), RGB( 0x10, 0x7C, 0x10 ) },
			{ wchar_t( 0xE898 ), wchar_t( 0x2191 ), RGB( 0xCA, 0x50, 0x10 ) },
			{ wchar_t( 0xE91B ), wchar_t( 0x25A3 ), RGB( 0xC2, 0x39, 0xB3 ) },
			{ wchar_t( 0xE8D2 ), wchar_t( 0x00B6 ), RGB( 0x5C, 0x5C, 0x5C ) },
			{ wchar_t( 0xE72E ), wchar_t( 0x2713 ), RGB( 0xB8, 0x86, 0x0B ) },
			{ wchar_t( 0xE8F1 ), wchar_t( 0x25C6 ), RGB( 0x51, 0x2B, 0xD4 ) },
			{ wchar_t( 0xE73E ), wchar_t( 0x2714 ), RGB( 0x10, 0x7C, 0x10 ) },
			{ wchar_t( 0xE895 ), wchar_t( 0x21C4 ), RGB( 0x00, 0x63, 0xB1 ) },
			{ wchar_t( 0xE7C3 ), wchar_t( 0x2261 ), RGB( 0x6B, 0x69, 0xD6 ) },
			{ wchar_t( 0xE8AB ), wchar_t( 0x2260 ), RGB( 0xC2, 0x30, 0x5A ) },
			{ wchar_t( 0 ), wchar_t( 0 ), RGB( 0x37, 0x37, 0x37 ) },
			{ wchar_t( 0xE8C8 ), wchar_t( 0x29C9 ), RGB( 0x44, 0x44, 0x44 ) },
			{ wchar_t( 0xE70D ), wchar_t( 0x25BC ), RGB( 0x00, 0x63, 0xB1 ) },
			{ wchar_t( 0xE70E ), wchar_t( 0x25B2 ), RGB( 0x00, 0x63, 0xB1 ) },
		};
		int iSize = 24;
		HDC hScreen = ::GetDC( NULL );
		if ( hScreen ) {
			iSize = std::clamp( ::MulDiv( 24, ::GetDeviceCaps( hScreen, LOGPIXELSY ), 96 ), 16, 96 );
			::ReleaseDC( NULL, hScreen );
		}
		m_iImages.Create( iSize, iSize, ILC_COLOR32, MX_I_TOTAL, MX_I_TOTAL );
		const std::wstring wsHex( { L'0', L'x' } );
		for ( size_t I = 0; I < MX_I_TOTAL; ++I ) {
			HBITMAP hBitmap = GlyphBitmap( iIcons[I].wcGlyph, iIcons[I].wcFallback, wsHex, iIcons[I].crColor, iSize );
			m_iImageMap[I] = hBitmap ? m_iImages.Add( hBitmap ) : -1;
			if ( hBitmap ) { ::DeleteObject( hBitmap ); }
		}
	}
	CPeWorksWindow::~CPeWorksWindow() {
		for ( auto I = m_vTabs.size(); I--; ) {
			delete m_vTabs[I].ppoPeObject;
			m_vTabs[I].ppoPeObject = nullptr;
			// Widget destroyed already.
		}
	}

	// == Functions.
	// Loads a file.
	bool CPeWorksWindow::LoadFile( const wchar_t * _pwcFile ) {
		CTab * ptTab = GetTab();
		if ( !ptTab ) { return false; }

		MX_TAB tTab = {};
		tTab.ppoPeObject = new( std::nothrow ) CPeObject();
		if ( !tTab.ppoPeObject ) { return false; }
		if ( !tTab.ppoPeObject->LoadImageFromFile( _pwcFile ) ) {
			delete tTab.ppoPeObject;
			return false;
		}
		// 
		CSecureString sLeftSizeExp;
		mx::CStringDecoder::Decode( _T_2762F803_____P__VCL, _LEN_2762F803, sLeftSizeExp );
		CSecureString sRightSizeExp;
		mx::CStringDecoder::Decode( _T_DD6DC560_____P__VCR, _LEN_DD6DC560, sRightSizeExp );
		CSecureString sTopSizeExp;
		mx::CStringDecoder::Decode( _T_340E6055_____P__VCT, _LEN_340E6055, sTopSizeExp );
		CSecureString sBottomSizeExp;
		mx::CStringDecoder::Decode( _T_C0DAD504_____P__VCB, _LEN_C0DAD504, sBottomSizeExp );
		LSW_WIDGET_LAYOUT wlLayout = CPeControl::ChildLayout( static_cast<WORD>(CPeWorksLayout::MX_PEW_TAB_TREELIST_START + m_vTabs.size()), WS_CLIPCHILDREN );
		wlLayout.dwParentId = static_cast<DWORD>(ptTab->Id());
		wlLayout.pcLeftSizeExp = sLeftSizeExp.c_str();
		wlLayout.pcRightSizeExp = sRightSizeExp.c_str();
		wlLayout.pcTopSizeExp = sTopSizeExp.c_str();
		wlLayout.pcBottomSizeExp = sBottomSizeExp.c_str();
		tTab.pfvView = new( std::nothrow ) CPeFileView( wlLayout, ptTab );
		if ( !tTab.pfvView ) {
			delete tTab.ppoPeObject;
			return false;
		}
		if ( !tTab.pfvView->Initialize( tTab.ppoPeObject ) || !tTab.pfvView->Tree() ) {
			delete tTab.pfvView;
			delete tTab.ppoPeObject;
			return false;
		}
		tTab.ptWidget = tTab.pfvView->Tree();
		{
			CPeFileView * pfvHistoryView = tTab.pfvView;
			tTab.pfvView->SetOnPageChanged( [this, pfvHistoryView]() { PageChanged( pfvHistoryView ); } );
			tTab.vHistory.push_back( tTab.pfvView->Page() );
			tTab.sHistory = 0;
		}
		if ( tTab.pfvView->SectionsPage() ) {
			tTab.pfvView->SectionsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->SectionsPage()->SetOnAction( [this]( uint32_t _ui32Action, size_t _sSection ) { SectionAction( _ui32Action, _sSection ); } );
		}
		if ( tTab.pfvView->ImportsPage() ) {
			tTab.pfvView->ImportsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ImportsPage()->SetOnAction( [this]( uint32_t _ui32Action, size_t _sFunction ) { ImportAction( _ui32Action, _sFunction ); } );
		}
		if ( tTab.pfvView->ExportsPage() ) {
			tTab.pfvView->ExportsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ExportsPage()->SetOnAction( [this]( uint32_t _ui32Action, size_t _sEntry ) { ExportAction( _ui32Action, _sEntry ); } );
		}
		if ( tTab.pfvView->DataDirectoriesPage() ) {
			tTab.pfvView->DataDirectoriesPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->DataDirectoriesPage()->SetOnAction( [this]( uint32_t _ui32Action, size_t _sEntry ) { DataDirectoryAction( _ui32Action, _sEntry ); } );
		}
		if ( tTab.pfvView->ResourcesPage() ) {
			tTab.pfvView->ResourcesPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ResourcesPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size, const std::wstring &_wsPath ) {
				ResourceAction( _ui32Action, _ui64Offset, _ui64Size, _wsPath );
			} );
		}
		if ( tTab.pfvView->RelocationsPage() ) {
			tTab.pfvView->RelocationsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->RelocationsPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size ) {
				RelocationAction( _ui32Action, _ui64Offset, _ui64Size );
			} );
		}
		if ( tTab.pfvView->ExceptionsPage() ) {
			tTab.pfvView->ExceptionsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ExceptionsPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				ExceptionAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->DebugPage() ) {
			tTab.pfvView->DebugPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->DebugPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				DebugAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->TlsPage() ) {
			tTab.pfvView->TlsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->TlsPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				TlsAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->DisassemblyPage() ) {
			tTab.pfvView->DisassemblyPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->DisassemblyPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size ) {
				DisassemblyAction( _ui32Action, _ui64Offset, _ui64Size );
			} );
		}
		if ( tTab.pfvView->StringsPage() ) {
			tTab.pfvView->StringsPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->StringsPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				StringsAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->SignaturesPage() ) {
			tTab.pfvView->SignaturesPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->SignaturesPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				SignaturesAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->EntropyPage() ) {
			tTab.pfvView->EntropyPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->EntropyPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				EntropyAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->RichHeaderPage() ) {
			tTab.pfvView->RichHeaderPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->RichHeaderPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				RichHeaderAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->DotNetPage() ) {
			tTab.pfvView->DotNetPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->DotNetPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				DotNetAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->ValidationPage() ) {
			tTab.pfvView->ValidationPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ValidationPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				ValidationAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->AddressConverterPage() ) {
			tTab.pfvView->AddressConverterPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->AddressConverterPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				AddressAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->CoffPage() ) {
			tTab.pfvView->CoffPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->CoffPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				CoffAction( _ui32Action, _ui64Value, _ui64Size );
			} );
		}
		if ( tTab.pfvView->ComparePage() ) {
			tTab.pfvView->ComparePage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->ComparePage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				CompareAction( _ui32Action, _ui64Value, _ui64Size );
			} );
			tTab.pfvView->ComparePage()->SetPathProvider( [this]() {
				std::vector<std::wstring> vPaths;
				for ( const auto & aTab : m_vTabs ) {
					if ( aTab.ppoPeObject && aTab.ppoPeObject->GetPath().size() ) { vPaths.push_back( aTab.ppoPeObject->GetPath() ); }
				}
				return vPaths;
			} );
		}
		if ( tTab.pfvView->LoadConfigPage() ) {
			CPeFileView * pfvTabView = tTab.pfvView;
			tTab.pfvView->LoadConfigPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->LoadConfigPage()->SetOnAction( [this]( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
				LoadConfigAction( _ui32Action, _ui64Value, _ui64Size );
			} );
			tTab.pfvView->LoadConfigPage()->SetHasRelocation( [pfvTabView]( uint64_t _ui64Rva ) {
				return pfvTabView && pfvTabView->RelocationsPage() && pfvTabView->RelocationsPage()->FindTarget( _ui64Rva ) != SIZE_MAX;
			} );
		}
		if ( tTab.pfvView->DependenciesPage() ) {
			tTab.pfvView->DependenciesPage()->SetOnSelChanged( [this]() { UpdateToolbar(); } );
			tTab.pfvView->DependenciesPage()->SetOnAction( [this]( uint32_t _ui32Action, const std::wstring &_wsPath, uint32_t _ui32Descriptor ) {
				DependencyAction( _ui32Action, _wsPath, _ui32Descriptor );
			} );
		}


		TCITEMW tciItem = { 0 };
		tciItem.mask = TCIF_TEXT;
		tciItem.pszText = const_cast<LPWSTR>(std::wcsrchr( _pwcFile, L'\\' ));
		if ( tciItem.pszText == NULL ) { tciItem.pszText = const_cast<LPWSTR>(_pwcFile); }
		else { tciItem.pszText++; }

		tTab.ptWidget->BeginLargeUpdate();
		if ( !FillTree( tTab ) ) {
			delete tTab.pfvView;
			delete tTab.ppoPeObject;
			return false;
		}
		tTab.ptWidget->FinishUpdate();

		m_vTabs.insert( m_vTabs.begin(), tTab );
		if ( ptTab->InsertItem( 0, &tciItem, tTab.pfvView ) == -1 ) {
			m_vTabs.erase( m_vTabs.begin() );
			delete tTab.pfvView;
			delete tTab.ppoPeObject;
			return false;
		}

		ForceSizeUpdate();
		UpdateToolbar();

		return true;
	}

	// Gets the base tab control.
	CTab * CPeWorksWindow::GetTab() const {
		return const_cast<CTab *>(static_cast<const CTab *>(FindChild( CPeWorksLayout::MX_PEW_TABS )));
	}

	// WM_INITDIALOG.
	CWidget::LSW_HANDLED CPeWorksWindow::InitDialog() {
		CToolBar * plvToolBar = static_cast<CToolBar *>(FindChild( CPeWorksLayout::MX_PEW_TOOLBAR0 ));
		CRebar * plvRebar = static_cast<CRebar *>(FindChild( CPeWorksLayout::MX_PEW_REBAR0 ));

		plvToolBar->SetImageList( 0, m_iImages );
		const TBBUTTON bButtons[] = {
			// iBitmap							idCommand																fsState				fsStyle							bReserved	dwData	iString
			{ m_iImageMap[MX_I_OPENFILE],		CPeWorksLayout::MX_PEW_OPENPE,											TBSTATE_ENABLED,	BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_CLOSE],			CPeWorksLayout::MX_PEW_CLOSE,											0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ -1,								0,																		TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_BACK],			CPeWorksLayout::MX_PEW_BACK,											0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_FORWARD],		CPeWorksLayout::MX_PEW_FORWARD,											0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ -1,								0,																		TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_OVERVIEW],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_OVERVIEW,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_STRUCTURE],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_STRUCTURE,	0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_SECTIONS],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_SECTIONS,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_IMPORTS],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_IMPORTS,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_EXPORTS],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_EXPORTS,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_RESOURCES],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_RESOURCES,	0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_STRINGS],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_STRINGS,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_SIGNATURES],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_SIGNATURES,	0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_DOTNET],			CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_DOTNET,		0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_VALIDATION],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_VALIDATION,	0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_ADDRESS],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_ADDRESS_CONVERTER,	0,			BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_COFF],			CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_COFF,			0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_COMPARISON],		CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_COMPARISON,	0,					BTNS_AUTOSIZE | BTNS_CHECKGROUP,	{ 0 },		0,		0 },
			{ -1,								0,																		TBSTATE_ENABLED,	BTNS_SEP,						{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_HEX],			CPeWorksLayout::MX_PEW_OPEN_IN_HEX,										0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_COPY],			CPeWorksLayout::MX_PEW_COPY_PAGE,										0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_EXPAND],			CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL,									0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
			{ m_iImageMap[MX_I_COLLAPSE],		CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL,								0,					BTNS_AUTOSIZE,					{ 0 },		0,		0 },
		};

		plvToolBar->AddButtons( bButtons, std::size( bButtons ) );

		plvRebar->SetImageList( m_iImages );
		{
			LSW_REBARBANDINFO riRebarInfo;
			riRebarInfo.SetColors( ::GetSysColor( COLOR_BTNTEXT ), ::GetSysColor( COLOR_BTNFACE ) );
			riRebarInfo.SetStyle( RBBS_CHILDEDGE |
			  RBBS_FIXEDBMP );
			riRebarInfo.SetChild( plvToolBar->Wnd() );
			riRebarInfo.SetChildSize( plvToolBar->GetMinBoundingRect().Width(), plvToolBar->GetMinBoundingRect().Height() );
			riRebarInfo.SetId( CPeWorksLayout::MX_PEW_TOOLBAR0 );
			plvRebar->InsertBand( -1, riRebarInfo );
		}

	   LSW_RECT rRebarRect = ClientRect( this );
	   ::MoveWindow( plvRebar->Wnd(), 0, 0, rRebarRect.Width(), plvRebar->WindowRect( this ).Height(), FALSE );

		plvRebar->UpdateRects();



		// ==== STATUS BAR ==== //
		UpdateStatusParts();

		ForceSizeUpdate();
		UpdateToolbar();

		return LSW_H_CONTINUE;
	}

	// WM_COMMAND from control.
	CWidget::LSW_HANDLED CPeWorksWindow::Command( WORD _wCtrlCode, WORD _Id, CWidget * _pwSrc ) {
		switch ( _Id ) {
			case CPeWorksLayout::MX_PEW_OPENPE : {
				OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
				CSecureWString szFileName;
				szFileName.resize( 0xFFFF + 2 );
				CSecureWString wsFilter = _DEC_WS_2A6266F4_PE_Files____dll____exe__0__dll___exe_0All_Files_______0____0_0;

				ofnOpenFile.hwndOwner = Wnd();
				ofnOpenFile.lpstrFilter = wsFilter.c_str();
				ofnOpenFile.lpstrFile = &szFileName[0];
				ofnOpenFile.nMaxFile = DWORD( szFileName.size() );
				ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST;
				//ofnOpenFile.lpstrDefExt = L"";

				if ( ::GetOpenFileNameW( &ofnOpenFile ) ) {
					if ( !LoadFile( ofnOpenFile.lpstrFile ) ) {
					}
				}
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_FIELD : {
				CopyField( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_VALUE : {
				CopyValue( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_OFFSET : {
				CopyOffset( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_BYTES : {
				CopyBytes( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_DESC : {
				CopyDesc( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_ALL : {
				CopyAll( false );
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_FIELD_VALUE : {
				CopyFieldValue( false );
				break;
			}

			case CPeWorksLayout::MX_PEW_COPY_EXPAND_SELECTED : {
				CurTabExpandSelected();
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL : {
				CurTabExpandAll();
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_COLLAPSE_SELECTED : {
				CurTabCollapseSelected();
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL : {
				CurTabCollapseAll();
				break;
			}
			case CPeWorksLayout::MX_PEW_CLOSE : {
				CloseTab( CurrentTabIndex() );
				break;
			}
			case CPeWorksLayout::MX_PEW_CLOSE_ALL : {
				CloseAllTabs();
				break;
			}
			case CPeWorksLayout::MX_PEW_COPY_PAGE : {
				CopyPage();
				break;
			}
			case CPeWorksLayout::MX_PEW_BACK : {
				GoHistory( -1 );
				break;
			}
			case CPeWorksLayout::MX_PEW_FORWARD : {
				GoHistory( 1 );
				break;
			}
			case CPeWorksLayout::MX_PEW_OPEN_IN_HEX : {
				OpenInHex();
				break;
			}
			case CPeWorksLayout::MX_PEW_SYMBOL_SETTINGS : {
				CSymbolManager::MX_SETTINGS sSettings = CSymbolManager::Instance().Settings();
				if ( CSymbolSettingsLayout::CreateSymbolSettingsDialog( this, &sSettings ) ) { CSymbolManager::Instance().Settings() = sSettings; }
				break;
			}
			default : {
				if ( _Id >= CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE && _Id < CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_TOTAL ) {
					ShowPage( uint32_t( _Id - CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE ) );
				}
			}
		}
		return LSW_H_CONTINUE;
	}

	// WM_CLOSE.
	CWidget::LSW_HANDLED CPeWorksWindow::Close() {
		
		//::EndDialog( Wnd(), 0 );
		::DestroyWindow( Wnd() );
		//CUtilities::PrintTotalGuiObjects( GR_GDIOBJECTS );
		return LSW_H_HANDLED;
	}

	// WM_ERASEBKGND.
	CWidget::LSW_HANDLED CPeWorksWindow::EraseBkgnd( HDC _hDc ) {
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_INITMENUPOPUP.  Enables, disables, and checks the menu items.
	 *
	 * \param _hMenu The menu.
	 * \param _wPos The position of the menu.
	 * \param _bIsWindowMenu TRUE for the window menu.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CPeWorksWindow::InitMenuPopup( HMENU _hMenu, WORD /*_wPos*/, BOOL _bIsWindowMenu ) {
		if ( _bIsWindowMenu ) { return LSW_H_CONTINUE; }
		const CPeFileView * pfvView = CurrentView();
		const bool bStructure = StructureShown();
		bool bAnySel = false;
		if ( bStructure ) {
			const size_t sIdx = CurrentTabIndex();
			if ( sIdx < m_vTabs.size() && m_vTabs[sIdx].ptWidget ) {
				std::vector<HTREEITEM> vItems;
				bAnySel = m_vTabs[sIdx].ptWidget->GatherSelected( vItems, false ) != 0;
			}
		}
		for ( int I = ::GetMenuItemCount( _hMenu ); --I >= 0; ) {
			const UINT uiId = ::GetMenuItemID( _hMenu, I );
			switch ( uiId ) {
				case CPeWorksLayout::MX_PEW_OPENRECENT : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | MF_GRAYED );
					break;
				}
				case CPeWorksLayout::MX_PEW_BACK : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (CanGoHistory( -1 ) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_FORWARD : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (CanGoHistory( 1 ) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_OPEN_IN_HEX : {}				MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_CLOSE : {}						MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_CLOSE_ALL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (pfvView ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_PAGE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((pfvView && (pfvView->Page() == CPeFileView::MX_P_OVERVIEW || pfvView->Page() == CPeFileView::MX_P_SECTIONS || pfvView->Page() == CPeFileView::MX_P_IMPORTS || pfvView->Page() == CPeFileView::MX_P_EXPORTS || pfvView->Page() == CPeFileView::MX_P_DEPENDENCIES || pfvView->Page() == CPeFileView::MX_P_DATA_DIRECTORIES || pfvView->Page() == CPeFileView::MX_P_RESOURCES || pfvView->Page() == CPeFileView::MX_P_RELOCATIONS || pfvView->Page() == CPeFileView::MX_P_EXCEPTIONS || pfvView->Page() == CPeFileView::MX_P_LOAD_CONFIG || pfvView->Page() == CPeFileView::MX_P_DEBUG || pfvView->Page() == CPeFileView::MX_P_DISASSEMBLY || pfvView->Page() == CPeFileView::MX_P_TLS || pfvView->Page() == CPeFileView::MX_P_STRINGS || pfvView->Page() == CPeFileView::MX_P_SIGNATURES || pfvView->Page() == CPeFileView::MX_P_ENTROPY || pfvView->Page() == CPeFileView::MX_P_RICH_HEADER || pfvView->Page() == CPeFileView::MX_P_DOTNET || pfvView->Page() == CPeFileView::MX_P_VALIDATION || pfvView->Page() == CPeFileView::MX_P_ADDRESS_CONVERTER || pfvView->Page() == CPeFileView::MX_P_COFF || pfvView->Page() == CPeFileView::MX_P_COMPARISON)) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_FIELD : {}					MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_VALUE : {}					MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_OFFSET : {}				MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_BYTES : {}					MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_DESC : {}					MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_ALL : {}					MX_FALLTHROUGH
				case CPeWorksLayout::MX_PEW_COPY_FIELD_VALUE : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | (bAnySel ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_EXPAND_SELECTED : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bStructure && CurTabAnySelectedHasUnexpandedChildren()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bStructure && CurTabAnyHasUnexpandedChildren()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_COLLAPSE_SELECTED : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bStructure && CurTabAnySelectedHasExpandedChildren()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL : {
					::EnableMenuItem( _hMenu, uiId, MF_BYCOMMAND | ((bStructure && CurTabAnyHasExpandedChildren()) ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				default : {
					if ( uiId >= CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE && uiId < CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + CPeFileView::MX_P_TOTAL ) {
						const uint32_t ui32Page = uint32_t( uiId - CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE );
						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE | MIIM_FTYPE, .fType = MFT_RADIOCHECK,
							.fState = UINT( ((pfvView && CPeFileView::PageImplemented( ui32Page )) ? MFS_ENABLED : MFS_DISABLED) |
								((pfvView && pfvView->Page() == ui32Page) ? MFS_CHECKED : MFS_UNCHECKED) ) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					}
				}
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Called when the selected tab changes.
	 *
	 * \param _pwTab The tab control.
	 * \param _iTab The new tab.
	 * \param _lpnHdr The notification header.
	 **/
	void CPeWorksWindow::TabSelChanged( CWidget * /*_pwTab*/, int /*_iTab*/, LPNMHDR /*_lpnHdr*/ ) {
		UpdateToolbar();
	}

	/**
	 * Called when the mouse enters a tab.
	 * 
	 * \param _iIdx The tab the mouse began to hover over.
	 **/
	void CPeWorksWindow::TabMouseEnterTab( INT _iIdx ) {
		auto ptTab = GetTab();
		if ( ptTab ) {
			::RedrawWindow( ptTab->Wnd(), NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_FRAME | RDW_NOERASE );
		}
	}

	/**
	 * Called when the mouse leaves a tab.
	 * 
	 * \param _iIdx INdex of the tab the mouse left.
	 **/
	void CPeWorksWindow::TabMouseLeftTab( INT _iIdx ) {
		auto ptTab = GetTab();
		if ( ptTab ) {
			::RedrawWindow( ptTab->Wnd(), NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_FRAME | RDW_NOERASE );
		}
	}

	// Gets the status bar.
	CStatusBar * CPeWorksWindow::StatusBar() {
		return static_cast<CStatusBar *>(FindChild( CPeWorksLayout::MX_PEW_STATUSBAR ));
	}

	// Gets the status bar.
	const CStatusBar * CPeWorksWindow::StatusBar() const {
		return static_cast<const CStatusBar *>(FindChild( CPeWorksLayout::MX_PEW_STATUSBAR ));
	}

	// Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
	const LSW_RECT CPeWorksWindow::VirtualClientRect( const CWidget * pwChild ) const {
		LSW_RECT rTemp = ClientRect( this );
		const CRebar * plvRebar = static_cast<const CRebar *>(FindChild( CPeWorksLayout::MX_PEW_REBAR0 ));
		if ( plvRebar ) {
			LSW_RECT rRebar = plvRebar->ClientRect( this );
			rTemp.top += rRebar.Height();
		}

		const CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) {
			LSW_RECT rStatus = psbStatus->ClientRect( this );
			rTemp.bottom -= rStatus.Height();
		}
		return rTemp;
	}

	// Prepares to create the window.  Creates the atom if necessary.
	void CPeWorksWindow::PreparePeWorks() {
		if ( !m_aAtom ) {
			lsw::CWndClassEx wceEx;
			wceEx.SetInstance( lsw::CBase::GetThisHandle() );
			WCHAR szStr[23];
			mx::CUtilities::RandomString( szStr, std::size( szStr ) );
			wceEx.SetClassName( szStr );
			wceEx.SetBackgroundBrush( reinterpret_cast<HBRUSH>(CTLCOLOR_DLG + 1) );
			wceEx.SetWindPro( CWidget::WindowProc );
			m_aAtom = lsw::CBase::RegisterClassExW( wceEx.Obj() );
		}
	}

	// Closes down the PE Works library.
	void CPeWorksWindow::ShutDown() {
		m_aAtom = 0;
		CSymbolManager::Instance().Shutdown();
		CPeControl::ShutDown();
		CDemangler::ShutDown();
	}

	/**
	 * Gets the index of the current tab.
	 *
	 * \return Returns the index of the current tab, or SIZE_MAX if there is none.
	 **/
	size_t CPeWorksWindow::CurrentTabIndex() const {
		CTab * ptTab = GetTab();
		if ( !ptTab ) { return SIZE_MAX; }
		const int iSel = ptTab->GetCurSel();
		if ( iSel < 0 || size_t( iSel ) >= m_vTabs.size() ) { return SIZE_MAX; }
		return size_t( iSel );
	}

	/**
	 * Gets the view of the current tab.
	 *
	 * \return Returns the view of the current tab, or nullptr if there is none.
	 **/
	CPeFileView * CPeWorksWindow::CurrentView() const {
		const size_t sIdx = CurrentTabIndex();
		return sIdx < m_vTabs.size() ? m_vTabs[sIdx].pfvView : nullptr;
	}

	/**
	 * Shows a page in the current tab.
	 *
	 * \param _ui32Page The page (CPeFileView::MX_PAGES).
	 **/
	void CPeWorksWindow::ShowPage( uint32_t _ui32Page ) {
		CPeFileView * pfvView = CurrentView();
		if ( pfvView ) { pfvView->SetPage( _ui32Page, true ); }
		UpdateToolbar();
	}

	/**
	 * Records a page change in the history of the tab that owns a view.
	 *
	 * \param _pfvView The view whose page changed.
	 **/
	void CPeWorksWindow::PageChanged( CPeFileView * _pfvView ) {
		try {
			for ( auto & aTab : m_vTabs ) {
				if ( aTab.pfvView != _pfvView || !_pfvView ) { continue; }
				const uint32_t ui32Page = _pfvView->Page();
				if ( !m_bHistoryNav && (aTab.sHistory >= aTab.vHistory.size() || aTab.vHistory[aTab.sHistory] != ui32Page) ) {
					if ( aTab.sHistory + 1 < aTab.vHistory.size() ) { aTab.vHistory.resize( aTab.sHistory + 1 ); }
					aTab.vHistory.push_back( ui32Page );
					if ( aTab.vHistory.size() > 64 ) { aTab.vHistory.erase( aTab.vHistory.begin() ); }
					aTab.sHistory = aTab.vHistory.size() - 1;
				}
				break;
			}
		}
		catch ( ... ) {}
		UpdateToolbar();
	}

	/**
	 * Moves back or forward through the page history of the current tab.
	 *
	 * \param _iDelta -1 for Back, 1 for Forward.
	 **/
	void CPeWorksWindow::GoHistory( int _iDelta ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() || !CanGoHistory( _iDelta ) ) { return; }
		MX_TAB & tTab = m_vTabs[sTab];
		tTab.sHistory = _iDelta < 0 ? tTab.sHistory - 1 : tTab.sHistory + 1;
		m_bHistoryNav = true;
		if ( tTab.pfvView ) { tTab.pfvView->SetPage( tTab.vHistory[tTab.sHistory], true ); }
		m_bHistoryNav = false;
		UpdateToolbar();
	}

	/**
	 * Determines whether the current tab can move back or forward.
	 *
	 * \param _iDelta -1 for Back, 1 for Forward.
	 * \return Returns true if there is a page in that direction.
	 **/
	bool CPeWorksWindow::CanGoHistory( int _iDelta ) const {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		const MX_TAB & tTab = m_vTabs[sTab];
		if ( tTab.sHistory >= tTab.vHistory.size() ) { return false; }
		return _iDelta < 0 ? tTab.sHistory > 0 : tTab.sHistory + 1 < tTab.vHistory.size();
	}

	/**
	 * Opens the current file in Deus Hex Machina.
	 **/
	void CPeWorksWindow::OpenInHex() {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() || !m_vTabs[sTab].ppoPeObject || m_vTabs[sTab].ppoPeObject->GetPath().empty() ) { return; }
			CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
			if ( !pmmwMain ) { return; }
			pmmwMain->ShowDeusHexMachina();
			CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
			if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( m_vTabs[sTab].ppoPeObject->GetPath() ), 0, 1 ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Determines whether a font is installed.
	 *
	 * \param _wsFace The face name.
	 * \return Returns true if the font is installed.
	 **/
	bool CPeWorksWindow::FontInstalled( const std::wstring &_wsFace ) {
		HDC hDc = ::GetDC( NULL );
		if ( !hDc ) { return false; }
		LOGFONTW lfFont = {};
		lfFont.lfCharSet = DEFAULT_CHARSET;
		const size_t sLen = std::min<size_t>( _wsFace.size(), LF_FACESIZE - 1 );
		std::memcpy( lfFont.lfFaceName, _wsFace.c_str(), sLen * sizeof( wchar_t ) );
		lfFont.lfFaceName[sLen] = L'\0';
		bool bFound = false;
		::EnumFontFamiliesExW( hDc, &lfFont, []( const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM _lpParm ) -> int {
			(*reinterpret_cast<bool *>(_lpParm)) = true;
			return 0;
		}, reinterpret_cast<LPARAM>(&bFound), 0 );
		::ReleaseDC( NULL, hDc );
		return bFound;
	}

	/**
	 * Draws a toolbar icon: a glyph of Segoe MDL2 Assets (or of Segoe UI Symbol when that font is missing, as on Windows 7), or a short
	 *	text, as a premultiplied 32-bit bitmap.
	 *
	 * \param _wcGlyph The Segoe MDL2 Assets glyph, or 0 to draw _wsText.
	 * \param _wcFallback The Segoe UI Symbol glyph.
	 * \param _wsText The text drawn when _wcGlyph is 0.
	 * \param _crColor The color.
	 * \param _iSize The width and height in pixels.
	 * \return Returns the bitmap, which the caller must delete, or NULL.
	 **/
	HBITMAP CPeWorksWindow::GlyphBitmap( wchar_t _wcGlyph, wchar_t _wcFallback, const std::wstring &_wsText, COLORREF _crColor, int _iSize ) {
		if ( _iSize <= 0 || _iSize > 256 ) { return NULL; }
		static int s_iMdl2 = -1;
		if ( s_iMdl2 < 0 ) { s_iMdl2 = FontInstalled( _DEC_WS_EE207214_Segoe_MDL2_Assets ) ? 1 : 0; }
		BITMAPINFO biInfo = {};
		biInfo.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
		biInfo.bmiHeader.biWidth = _iSize;
		biInfo.bmiHeader.biHeight = -_iSize;
		biInfo.bmiHeader.biPlanes = 1;
		biInfo.bmiHeader.biBitCount = 32;
		biInfo.bmiHeader.biCompression = BI_RGB;
		void * pvBits = nullptr;
		HDC hScreen = ::GetDC( NULL );
		HBITMAP hBitmap = ::CreateDIBSection( hScreen, &biInfo, DIB_RGB_COLORS, &pvBits, NULL, 0 );
		HDC hDc = hScreen ? ::CreateCompatibleDC( hScreen ) : NULL;
		if ( hScreen ) { ::ReleaseDC( NULL, hScreen ); }
		if ( !hBitmap || !pvBits || !hDc ) {
			if ( hDc ) { ::DeleteDC( hDc ); }
			if ( hBitmap ) { ::DeleteObject( hBitmap ); }
			return NULL;
		}
		std::memset( pvBits, 0, size_t( _iSize ) * size_t( _iSize ) * 4 );
		std::wstring wsDraw;
		std::wstring wsFace;
		int iHeight = 0;
		LONG lWeight = FW_NORMAL;
		if ( !_wcGlyph ) {
			wsDraw = _wsText;
			wsFace = _DEC_WS_A4207D2F_Consolas;
			iHeight = _iSize * 3 / 4;
			lWeight = FW_BOLD;
		}
		else if ( s_iMdl2 ) {
			wsDraw = std::wstring( 1, _wcGlyph );
			wsFace = _DEC_WS_EE207214_Segoe_MDL2_Assets;
			iHeight = _iSize * 3 / 4;
		}
		else {
			wsDraw = std::wstring( 1, _wcFallback );
			wsFace = _DEC_WS_9CDD0C32_Segoe_UI_Symbol;
			iHeight = _iSize * 5 / 6;
		}
		LOGFONTW lfFont = {};
		lfFont.lfHeight = -iHeight;
		lfFont.lfWeight = lWeight;
		lfFont.lfCharSet = DEFAULT_CHARSET;
		lfFont.lfQuality = ANTIALIASED_QUALITY;
		const size_t sLen = std::min<size_t>( wsFace.size(), LF_FACESIZE - 1 );
		std::memcpy( lfFont.lfFaceName, wsFace.c_str(), sLen * sizeof( wchar_t ) );
		lfFont.lfFaceName[sLen] = L'\0';
		HFONT hFont = ::CreateFontIndirectW( &lfFont );
		HGDIOBJ hOldBitmap = ::SelectObject( hDc, hBitmap );
		HGDIOBJ hOldFont = hFont ? ::SelectObject( hDc, hFont ) : NULL;
		::SetBkMode( hDc, TRANSPARENT );
		::SetTextColor( hDc, RGB( 0xFF, 0xFF, 0xFF ) );
		RECT rDraw = { 0, 0, _iSize, _iSize };
		::DrawTextW( hDc, wsDraw.c_str(), int( wsDraw.size() ), &rDraw, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		::GdiFlush();
		if ( hOldFont ) { ::SelectObject( hDc, hOldFont ); }
		::SelectObject( hDc, hOldBitmap );
		if ( hFont ) { ::DeleteObject( hFont ); }
		::DeleteDC( hDc );
		uint8_t * pui8Px = static_cast<uint8_t *>(pvBits);
		const uint32_t ui32R = GetRValue( _crColor ), ui32G = GetGValue( _crColor ), ui32B = GetBValue( _crColor );
		for ( size_t I = 0; I < size_t( _iSize ) * size_t( _iSize ); ++I ) {
			uint8_t * pui8P = pui8Px + I * 4;
			const uint32_t ui32A = std::max( std::max( pui8P[0], pui8P[1] ), pui8P[2] );
			pui8P[0] = uint8_t( ui32B * ui32A / 255 );
			pui8P[1] = uint8_t( ui32G * ui32A / 255 );
			pui8P[2] = uint8_t( ui32R * ui32A / 255 );
			pui8P[3] = uint8_t( ui32A );
		}
		return hBitmap;
	}

	/**
	 * Handles TBN_GETINFOTIPW: supplies the tooltips of the toolbar buttons.  The text is decrypted only when it is needed.
	 *
	 * \param _pgitTip The notification data.  iItem is the command ID of the button.
	 * \return Returns LSW_H_HANDLED if text was supplied.
	 **/
	CWidget::LSW_HANDLED CPeWorksWindow::TbnGetInfoTip( LPNMTBGETINFOTIPW _pgitTip ) {
		if ( !_pgitTip || !_pgitTip->pszText || _pgitTip->cchTextMax <= 0 ) { return LSW_H_CONTINUE; }
		try {
			CSecureWString swsTip;
			const int iPage = _pgitTip->iItem - int( CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE );
			switch ( _pgitTip->iItem ) {
				case CPeWorksLayout::MX_PEW_OPENPE : { swsTip = _DEC_WS_34384767_Open_PE_File__Ctrl_O_; break; }
				case CPeWorksLayout::MX_PEW_CLOSE : { swsTip = _DEC_WS_4E621A6E_Close__Ctrl_W_; break; }
				case CPeWorksLayout::MX_PEW_BACK : { swsTip = _DEC_WS_7B329739_Back__Alt_Left_; break; }
				case CPeWorksLayout::MX_PEW_FORWARD : { swsTip = _DEC_WS_81A09AAB_Forward__Alt_Right_; break; }
				case CPeWorksLayout::MX_PEW_OPEN_IN_HEX : { swsTip = _DEC_WS_AB42E8DF_Open_in_Deus_Hex_Machina__Ctrl_H_; break; }
				case CPeWorksLayout::MX_PEW_COPY_PAGE : { swsTip = _DEC_WS_0F105BC4_Copy_Page_as_Text__Ctrl_Shift_C_; break; }
				case CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL : { swsTip = _DEC_WS_5399ED28_Expand_All; break; }
				case CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL : { swsTip = _DEC_WS_FEE3E192_Collapse_All; break; }
				default : {
					switch ( iPage ) {
						case CPeFileView::MX_P_OVERVIEW : { swsTip = _DEC_WS_31BFB602_Overview__Ctrl_1_; break; }
						case CPeFileView::MX_P_STRUCTURE : { swsTip = _DEC_WS_416C5D09_PE_Structure__Ctrl_2_; break; }
						case CPeFileView::MX_P_SECTIONS : { swsTip = _DEC_WS_C297C1B5_Sections__Ctrl_3_; break; }
						case CPeFileView::MX_P_IMPORTS : { swsTip = _DEC_WS_8BC6DACC_Imports__Ctrl_4_; break; }
						case CPeFileView::MX_P_EXPORTS : { swsTip = _DEC_WS_421A1981_Exports__Ctrl_5_; break; }
						case CPeFileView::MX_P_RESOURCES : { swsTip = _DEC_WS_9802B1AE_Resources__Ctrl_8_; break; }
						case CPeFileView::MX_P_STRINGS : { swsTip = _DEC_WS_7B275369_Strings; break; }
						case CPeFileView::MX_P_SIGNATURES : { swsTip = _DEC_WS_095750F7_Digital_Signatures; break; }
						case CPeFileView::MX_P_DOTNET : { swsTip = _DEC_WS_A9F06394__NET_Inspector; break; }
						case CPeFileView::MX_P_VALIDATION : { swsTip = _DEC_WS_59F158BE_Validation; break; }
						case CPeFileView::MX_P_ADDRESS_CONVERTER : { swsTip = _DEC_WS_D8124FEC_Address_Converter; break; }
						case CPeFileView::MX_P_COFF : { swsTip = _DEC_WS_CE45EA99_COFF_Inspector; break; }
						case CPeFileView::MX_P_COMPARISON : { swsTip = _DEC_WS_F6E0861B_File_Comparison; break; }
						default : { return LSW_H_CONTINUE; }
					}
				}
			}
			::wcsncpy_s( _pgitTip->pszText, static_cast<size_t>(_pgitTip->cchTextMax), swsTip.c_str(), _TRUNCATE );
			return LSW_H_HANDLED;
		}
		catch ( ... ) { return LSW_H_CONTINUE; }
	}

	/**
	 * Closes a tab.
	 *
	 * \param _sIdx The index of the tab.
	 **/
	void CPeWorksWindow::CloseTab( size_t _sIdx ) {
		CTab * ptTab = GetTab();
		if ( !ptTab || _sIdx >= m_vTabs.size() || _sIdx >= size_t( ptTab->GetItemCount() ) ) { return; }
		ptTab->DeleteItem( int( _sIdx ) );
		ChildTabClosed( ptTab, INT( _sIdx ) );
	}

	/**
	 * Closes every tab.
	 **/
	void CPeWorksWindow::CloseAllTabs() {
		for ( size_t I = m_vTabs.size(); I--; ) { CloseTab( I ); }
		UpdateToolbar();
	}

	/**
	 * Updates the toolbar buttons and the status bar to match the current tab and page.
	 **/
	void CPeWorksWindow::UpdateToolbar() {
		const CPeFileView * pfvView = CurrentView();
		const bool bStructure = StructureShown();
		CToolBar * ptbToolBar = static_cast<CToolBar *>(FindChild( CPeWorksLayout::MX_PEW_TOOLBAR0 ));
		if ( ptbToolBar && ptbToolBar->Wnd() ) {
			auto fEnable = [&]( WORD _wId, bool _bEnable ) {
				::SendMessageW( ptbToolBar->Wnd(), TB_ENABLEBUTTON, _wId, MAKELPARAM( _bEnable ? TRUE : FALSE, 0 ) );
			};
			auto fCheck = [&]( WORD _wId, bool _bCheck ) {
				::SendMessageW( ptbToolBar->Wnd(), TB_CHECKBUTTON, _wId, MAKELPARAM( _bCheck ? TRUE : FALSE, 0 ) );
			};
			fEnable( CPeWorksLayout::MX_PEW_CLOSE, pfvView != nullptr );
			fEnable( CPeWorksLayout::MX_PEW_BACK, CanGoHistory( -1 ) );
			fEnable( CPeWorksLayout::MX_PEW_FORWARD, CanGoHistory( 1 ) );
			fEnable( CPeWorksLayout::MX_PEW_OPEN_IN_HEX, pfvView != nullptr );
			static const uint32_t s_ui32Pages[] = { CPeFileView::MX_P_OVERVIEW, CPeFileView::MX_P_STRUCTURE, CPeFileView::MX_P_SECTIONS, CPeFileView::MX_P_IMPORTS, CPeFileView::MX_P_EXPORTS,
				CPeFileView::MX_P_RESOURCES, CPeFileView::MX_P_STRINGS, CPeFileView::MX_P_SIGNATURES, CPeFileView::MX_P_DOTNET, CPeFileView::MX_P_VALIDATION, CPeFileView::MX_P_ADDRESS_CONVERTER, CPeFileView::MX_P_COFF, CPeFileView::MX_P_COMPARISON };
			for ( uint32_t ui32Page : s_ui32Pages ) {
				const WORD wId = WORD( CPeWorksLayout::MX_PEW_VIEW_PAGE_BASE + ui32Page );
				fEnable( wId, pfvView != nullptr );
				fCheck( wId, pfvView && pfvView->Page() == ui32Page );
			}
			fEnable( CPeWorksLayout::MX_PEW_COPY_PAGE, pfvView && (pfvView->Page() == CPeFileView::MX_P_OVERVIEW || pfvView->Page() == CPeFileView::MX_P_SECTIONS || pfvView->Page() == CPeFileView::MX_P_IMPORTS || pfvView->Page() == CPeFileView::MX_P_EXPORTS || pfvView->Page() == CPeFileView::MX_P_DEPENDENCIES || pfvView->Page() == CPeFileView::MX_P_DATA_DIRECTORIES || pfvView->Page() == CPeFileView::MX_P_RESOURCES || pfvView->Page() == CPeFileView::MX_P_RELOCATIONS || pfvView->Page() == CPeFileView::MX_P_EXCEPTIONS || pfvView->Page() == CPeFileView::MX_P_LOAD_CONFIG || pfvView->Page() == CPeFileView::MX_P_DEBUG || pfvView->Page() == CPeFileView::MX_P_DISASSEMBLY || pfvView->Page() == CPeFileView::MX_P_TLS || pfvView->Page() == CPeFileView::MX_P_STRINGS || pfvView->Page() == CPeFileView::MX_P_SIGNATURES || pfvView->Page() == CPeFileView::MX_P_ENTROPY || pfvView->Page() == CPeFileView::MX_P_RICH_HEADER || pfvView->Page() == CPeFileView::MX_P_DOTNET || pfvView->Page() == CPeFileView::MX_P_VALIDATION || pfvView->Page() == CPeFileView::MX_P_ADDRESS_CONVERTER || pfvView->Page() == CPeFileView::MX_P_COFF || pfvView->Page() == CPeFileView::MX_P_COMPARISON) );
			fEnable( CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL, bStructure );
			fEnable( CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL, bStructure );
		}
		CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) {
			const size_t sIdx = CurrentTabIndex();
			const CPeObject * ppoPe = sIdx < m_vTabs.size() ? m_vTabs[sIdx].ppoPeObject : nullptr;
			CSecureWString swsParts[6];
			if ( ppoPe ) {
				swsParts[0] = CSecureWString( ppoPe->GetPath() );
				swsParts[1] = ppoPe->Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32;
				swsParts[2] = CPeFormat::MachineName( ppoPe->CoffHeader().Machine );
				swsParts[3] = _DEC_WS_B8B49E1F_Image_base_ + CPeFormat::Hex( ppoPe->ImageBase(), ppoPe->Is64() ? 16 : 8 );
				const CPeSectionsPage * pspPage = pfvView ? pfvView->SectionsPage() : nullptr;
				if ( pspPage && pfvView->Page() == CPeFileView::MX_P_SECTIONS && pspPage->SelectedSection() != SIZE_MAX ) {
					swsParts[4] = _DEC_WS_20822180_Section_ + pspPage->SectionNameW( pspPage->SelectedSection() );
				}
				else if ( pfvView && pfvView->ImportsPage() && pfvView->Page() == CPeFileView::MX_P_IMPORTS ) {
					swsParts[4] = pfvView->ImportsPage()->StatusText();
				}
				else if ( pfvView && pfvView->ExportsPage() && pfvView->Page() == CPeFileView::MX_P_EXPORTS ) {
					swsParts[4] = pfvView->ExportsPage()->StatusText();
				}
				else if ( pfvView && pfvView->DataDirectoriesPage() && pfvView->Page() == CPeFileView::MX_P_DATA_DIRECTORIES ) {
					swsParts[4] = pfvView->DataDirectoriesPage()->StatusText();
				}
				else if ( pfvView && pfvView->DependenciesPage() && pfvView->Page() == CPeFileView::MX_P_DEPENDENCIES ) {
					swsParts[4] = pfvView->DependenciesPage()->StatusText();
				}
				else if ( pfvView && pfvView->ResourcesPage() && pfvView->Page() == CPeFileView::MX_P_RESOURCES ) {
					swsParts[4] = pfvView->ResourcesPage()->StatusText();
				}
				else if ( pfvView && pfvView->RelocationsPage() && pfvView->Page() == CPeFileView::MX_P_RELOCATIONS ) {
					swsParts[4] = pfvView->RelocationsPage()->StatusText();
				}
				else if ( pfvView && pfvView->ExceptionsPage() && pfvView->Page() == CPeFileView::MX_P_EXCEPTIONS ) {
					swsParts[4] = pfvView->ExceptionsPage()->StatusText();
				}
				else if ( pfvView && pfvView->LoadConfigPage() && pfvView->Page() == CPeFileView::MX_P_LOAD_CONFIG ) {
					swsParts[4] = pfvView->LoadConfigPage()->StatusText();
				}
				else if ( pfvView && pfvView->DebugPage() && pfvView->Page() == CPeFileView::MX_P_DEBUG ) {
					swsParts[4] = pfvView->DebugPage()->StatusText();
				}
				else if ( pfvView && pfvView->TlsPage() && pfvView->Page() == CPeFileView::MX_P_TLS ) {
					swsParts[4] = pfvView->TlsPage()->StatusText();
				}
				else if ( pfvView && pfvView->DisassemblyPage() && pfvView->Page() == CPeFileView::MX_P_DISASSEMBLY ) {
					swsParts[4] = pfvView->DisassemblyPage()->StatusText();
				}
				else if ( pfvView && pfvView->StringsPage() && pfvView->Page() == CPeFileView::MX_P_STRINGS ) {
					swsParts[4] = pfvView->StringsPage()->StatusText();
				}
				else if ( pfvView && pfvView->SignaturesPage() && pfvView->Page() == CPeFileView::MX_P_SIGNATURES ) {
					swsParts[4] = pfvView->SignaturesPage()->StatusText();
				}
				else if ( pfvView && pfvView->EntropyPage() && pfvView->Page() == CPeFileView::MX_P_ENTROPY ) {
					swsParts[4] = pfvView->EntropyPage()->StatusText();
				}
				else if ( pfvView && pfvView->RichHeaderPage() && pfvView->Page() == CPeFileView::MX_P_RICH_HEADER ) {
					swsParts[4] = pfvView->RichHeaderPage()->StatusText();
				}
				else if ( pfvView && pfvView->DotNetPage() && pfvView->Page() == CPeFileView::MX_P_DOTNET ) {
					swsParts[4] = pfvView->DotNetPage()->StatusText();
				}
				else if ( pfvView && pfvView->ValidationPage() && pfvView->Page() == CPeFileView::MX_P_VALIDATION ) {
					swsParts[4] = pfvView->ValidationPage()->StatusText();
				}
				else if ( pfvView && pfvView->AddressConverterPage() && pfvView->Page() == CPeFileView::MX_P_ADDRESS_CONVERTER ) {
					swsParts[4] = pfvView->AddressConverterPage()->StatusText();
				}
				else if ( pfvView && pfvView->CoffPage() && pfvView->Page() == CPeFileView::MX_P_COFF ) {
					swsParts[4] = pfvView->CoffPage()->StatusText();
				}
				else if ( pfvView && pfvView->ComparePage() && pfvView->Page() == CPeFileView::MX_P_COMPARISON ) {
					swsParts[4] = pfvView->ComparePage()->StatusText();
				}
				swsParts[5] = _DEC_WS_64CEDE65_Read_only;
				if ( pfvView && pfvView->ResourcesPage() && pfvView->Page() == CPeFileView::MX_P_RESOURCES ) {
					const CSecureWString swsEdit = pfvView->ResourcesPage()->EditStateText();
					if ( swsEdit.size() ) { swsParts[5] = swsEdit; }
				}
				if ( pfvView && pfvView->RelocationsPage() && pfvView->Page() == CPeFileView::MX_P_RELOCATIONS ) { swsParts[5] = pfvView->RelocationsPage()->EditStateText(); }
			}
			const INT iParts = INT( ::SendMessageW( psbStatus->Wnd(), SB_GETPARTS, 0, 0 ) );
			for ( INT I = 0; I < iParts && I < INT( std::size( swsParts ) ); ++I ) { psbStatus->SetTextW( I, 0, swsParts[I].c_str() ); }
		}
	}

	/**
	 * Copies the current page as text (the Overview page, or every row of the PE Structure page).
	 *
	 * \return Returns true if anything was copied.
	 **/
	bool CPeWorksWindow::CopyPage() {
		const CPeFileView * pfvView = CurrentView();
		if ( !pfvView ) { return false; }
		if ( pfvView->Page() == CPeFileView::MX_P_OVERVIEW && pfvView->Overview() ) {
			return CPeControl::CopyText( Wnd(), pfvView->Overview()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_STRUCTURE ) { return CopyAll( false ); }
		if ( pfvView->Page() == CPeFileView::MX_P_SECTIONS && pfvView->SectionsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->SectionsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_IMPORTS && pfvView->ImportsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ImportsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_EXPORTS && pfvView->ExportsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ExportsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_DATA_DIRECTORIES && pfvView->DataDirectoriesPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->DataDirectoriesPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_DEPENDENCIES && pfvView->DependenciesPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->DependenciesPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_RESOURCES && pfvView->ResourcesPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ResourcesPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_RELOCATIONS && pfvView->RelocationsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->RelocationsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_EXCEPTIONS && pfvView->ExceptionsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ExceptionsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_LOAD_CONFIG && pfvView->LoadConfigPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->LoadConfigPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_DEBUG && pfvView->DebugPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->DebugPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_TLS && pfvView->TlsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->TlsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_DISASSEMBLY && pfvView->DisassemblyPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->DisassemblyPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_STRINGS && pfvView->StringsPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->StringsPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_SIGNATURES && pfvView->SignaturesPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->SignaturesPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_ENTROPY && pfvView->EntropyPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->EntropyPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_RICH_HEADER && pfvView->RichHeaderPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->RichHeaderPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_DOTNET && pfvView->DotNetPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->DotNetPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_VALIDATION && pfvView->ValidationPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ValidationPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_ADDRESS_CONVERTER && pfvView->AddressConverterPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->AddressConverterPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_COFF && pfvView->CoffPage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->CoffPage()->ToText() );
		}
		if ( pfvView->Page() == CPeFileView::MX_P_COMPARISON && pfvView->ComparePage() ) {
			return CPeControl::CopyText( Wnd(), pfvView->ComparePage()->ToText() );
		}
		return false;
	}

	/**
	 * Determines whether the PE Structure page of the current tab is shown.
	 *
	 * \return Returns true if the PE Structure page of the current tab is shown.
	 **/
	bool CPeWorksWindow::StructureShown() const {
		const CPeFileView * pfvView = CurrentView();
		return pfvView && pfvView->Page() == CPeFileView::MX_P_STRUCTURE && pfvView->Tree();
	}

	/**
	 * Performs an action of the Sections page on a section of the current tab.
	 *
	 * \param _ui32Action The action (CPeSectionsPage::MX_ACTIONS).
	 * \param _sSection The index of the section.
	 **/
	void CPeWorksWindow::SectionAction( uint32_t _ui32Action, size_t _sSection ) {
		try {
			switch ( _ui32Action ) {
				case CPeSectionsPage::MX_A_SHOW_IN_STRUCTURE : {
					ShowSectionInStructure( _sSection );
					break;
				}
				case CPeSectionsPage::MX_A_OPEN_IN_HEX : {
					OpenSectionInHex( _sSection );
					break;
				}
				case CPeSectionsPage::MX_A_OPEN_IN_DISASSEMBLER : {
					const size_t sTab = CurrentTabIndex();
					if ( sTab >= m_vTabs.size() ) { break; }
					const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
					if ( !ppoPe || _sSection >= ppoPe->Sections().size() ) { break; }
					const MX_IMAGE_SECTION_HEADER & ishSect = ppoPe->Sections()[_sSection];
					if ( !ishSect.SizeOfRawData ) { break; }
					OpenInDisassembler( ppoPe, ishSect.PointerToRawData, ishSect.SizeOfRawData, false );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the header of a section on the PE Structure page of the current tab and selects it.
	 *
	 * \param _sSection The index of the section.
	 * \return Returns true if the header was found.
	 **/
	bool CPeWorksWindow::ShowSectionInStructure( size_t _sSection ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		CPeFileView * pfvView = m_vTabs[sTab].pfvView;
		const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
		if ( !pfvView || !ppoPe || !pfvView->Tree() || _sSection >= ppoPe->Sections().size() ) { return false; }

		const LPARAM lpWanted = LPARAM( uint64_t( ppoPe->SectionsOffset() ) + uint64_t( _sSection ) * sizeof( MX_IMAGE_SECTION_HEADER ) );
		char cName[9] = {};
		std::memcpy( cName, ppoPe->Sections()[_sSection].Name, 8 );
		const std::wstring wsName = ee::CExpEval::StringToWString( cName );
		return SelectInStructure( sTab, lpWanted, 0, wsName );
	}

	/**
	 * Finds an item of the PE Structure tree of a tab by its file offset and text, then switches to the PE Structure page and selects it.
	 *
	 * \param _sTab The index of the tab.
	 * \param _lpOffset The file offset stored with the item.
	 * \param _sColumn The column whose text must match.
	 * \param _wsText The text the column must hold, or an empty string to match the first item with the offset.
	 * \return Returns true if the item was found.
	 **/
	bool CPeWorksWindow::SelectInStructure( size_t _sTab, LPARAM _lpOffset, size_t _sColumn, const std::wstring &_wsText ) {
		if ( _sTab >= m_vTabs.size() ) { return false; }
		CPeFileView * pfvView = m_vTabs[_sTab].pfvView;
		if ( !pfvView || !pfvView->Tree() ) { return false; }
		lsw::CTreeListView * ptlvTree = pfvView->Tree();
		HTREEITEM htiFound = NULL;
		for ( HTREEITEM htiItem = ptlvTree->GetNext( NULL ); htiItem; htiItem = ptlvTree->GetNext( htiItem ) ) {
			if ( ptlvTree->GetItemLParam( htiItem ) == _lpOffset && (_wsText.empty() || ptlvTree->GetItemText( htiItem, _sColumn ) == _wsText) ) {
				htiFound = htiItem;
				break;
			}
		}
		if ( !htiFound ) { return false; }

		pfvView->SetPage( CPeFileView::MX_P_STRUCTURE, true );
		for ( HTREEITEM htiParent = ptlvTree->GetItemParent( htiFound ); htiParent && htiParent != TVI_ROOT; htiParent = ptlvTree->GetItemParent( htiParent ) ) {
			ptlvTree->SetItemExpand( htiParent, TRUE );
		}
		ptlvTree->SetItemExpand( htiFound, TRUE );
		ptlvTree->UnselectAll();
		ptlvTree->SetItemSelection( htiFound, true );
		ptlvTree->BeginLargeUpdate();
		ptlvTree->FinishUpdate();

		int iIndex = 0;
		for ( HTREEITEM htiItem = ptlvTree->GetItemByIndex( 0 ); htiItem; htiItem = ptlvTree->GetNextByExpansion( htiItem ) ) {
			if ( htiItem == htiFound ) {
				::SendMessageW( ptlvTree->Wnd(), LVM_ENSUREVISIBLE, WPARAM( iIndex ), FALSE );
				break;
			}
			if ( ++iIndex < 0 ) { break; }
		}
		::InvalidateRect( ptlvTree->Wnd(), NULL, FALSE );
		UpdateToolbar();
		return true;
	}

	/**
	 * Performs an action of the Imports page on a function of the current tab.
	 *
	 * \param _ui32Action The action (CPeImportsPage::MX_ACTIONS).
	 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
	 **/
	void CPeWorksWindow::ImportAction( uint32_t _ui32Action, size_t _sFunction ) {
		try {
			switch ( _ui32Action ) {
				case CPeImportsPage::MX_A_STRUCTURE : {
					ShowImportInStructure( _sFunction );
					break;
				}
				case CPeImportsPage::MX_A_OPEN_IAT_IN_HEX : {
					OpenImportIatInHex( _sFunction );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the descriptor of an imported function on the PE Structure page of the current tab and selects it.
	 *
	 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
	 * \return Returns true if the descriptor was found.
	 **/
	bool CPeWorksWindow::ShowImportInStructure( size_t _sFunction ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
		if ( !ppoPe || _sFunction >= ppoPe->ImportFunctions().size() ) { return false; }
		const auto & aFunc = ppoPe->ImportFunctions()[_sFunction];
		if ( aFunc.sModule >= ppoPe->ImportModules().size() ) { return false; }
		const auto & aModule = ppoPe->ImportModules()[aFunc.sModule];
		if ( aModule.bDelay ) {
			const LPARAM lpDir = LPARAM( uint64_t( ppoPe->DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT ) * sizeof( MX_DATA_DIRECTORY ) );
			return SelectInStructure( sTab, lpDir, 0, std::wstring() );
		}
		const LPARAM lpDesc = LPARAM( uint64_t( ppoPe->ImportDescriptorOffset() ) + uint64_t( aModule.ui32Index ) * sizeof( MX_IMAGE_IMPORT_DESCRIPTOR ) );
		return SelectInStructure( sTab, lpDesc, MW_PE_VALUE, ee::CExpEval::StringToWString( aModule.sName ) );
	}

	/**
	 * Opens the file of the current tab in Deus Hex Machina and selects the IAT entry of an imported function.
	 *
	 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
	 * \return Returns true if the entry was selected.
	 **/
	bool CPeWorksWindow::OpenImportIatInHex( size_t _sFunction ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
		CPeFileView * pfvView = m_vTabs[sTab].pfvView;
		if ( !ppoPe || !pfvView || !pfvView->ImportsPage() || ppoPe->GetPath().empty() ) { return false; }
		uint64_t ui64Offset;
		if ( !pfvView->ImportsPage()->IatFileOffset( _sFunction, ui64Offset ) ) { return false; }
		CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
		if ( !pmmwMain ) { return false; }
		pmmwMain->ShowDeusHexMachina();
		CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
		if ( !pdhmwHex ) { return false; }
		return pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), ui64Offset, pfvView->ImportsPage()->ThunkWidth() );
	}

	/**
	 * Performs an action of the Exports page on an entry of the current tab.
	 *
	 * \param _ui32Action The action (CPeExportsPage::MX_ACTIONS).
	 * \param _sEntry The EAT index of the entry.
	 **/
	void CPeWorksWindow::ExportAction( uint32_t _ui32Action, size_t _sEntry ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->ExportsPage() || _sEntry >= ppoPe->ExportEntries().size() ) { return; }
			switch ( _ui32Action ) {
				case CPeExportsPage::MX_A_STRUCTURE : {
					uint64_t ui64Offset = 0;
					bool bFound = false;
					if ( ppoPe->ExportDescriptor() && ppoPe->RvaToFileOffset( uint64_t( ppoPe->ExportDescriptor()->AddressOfFunctions ) + uint64_t( _sEntry ) * 4, ui64Offset ) ) {
						bFound = SelectInStructure( sTab, LPARAM( ui64Offset ), 0, std::wstring() );
					}
					if ( !bFound ) { SelectInStructure( sTab, LPARAM( ppoPe->ExportDescriptorOffset() ), 0, std::wstring() ); }
					break;
				}
				case CPeExportsPage::MX_A_OPEN_IN_HEX : {
					uint64_t ui64Offset, ui64Size;
					if ( ppoPe->GetPath().empty() || !pfvView->ExportsPage()->HexTarget( _sEntry, ui64Offset, ui64Size ) ) { break; }
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), ui64Offset, ui64Size ); }
					break;
				}
				case CPeExportsPage::MX_A_RESOLVE_FORWARDER : {
					ResolveForwarder( _sEntry );
					break;
				}
				case CPeExportsPage::MX_A_OPEN_IN_DISASSEMBLER : {
					uint64_t ui64Offset, ui64Size;
					if ( !pfvView->ExportsPage()->HexTarget( _sEntry, ui64Offset, ui64Size ) ) { break; }
					OpenInDisassembler( ppoPe, ui64Offset, ui64Size, true );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Follows the forwarder of an export of the current tab to the export it finally names, opens that module in PE Works, and selects
	 *	the export.  Failures (missing modules or exports, API sets, architecture mismatches, and circular chains) are reported to the user.
	 *
	 * \param _sEntry The EAT index of the forwarded entry.
	 * \return Returns true if the forwarder was resolved.
	 **/
	bool CPeWorksWindow::ResolveForwarder( size_t _sEntry ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		const CPeObject * ppoStart = m_vTabs[sTab].ppoPeObject;
		CPeExportsPage * pepPage = m_vTabs[sTab].pfvView ? m_vTabs[sTab].pfvView->ExportsPage() : nullptr;
		if ( !ppoStart || !pepPage || _sEntry >= ppoStart->ExportEntries().size() || !ppoStart->ExportEntries()[_sEntry].bForwarder ) { return false; }

		auto fFail = [&]( const CSecureWString &_swsReason ) {
			pepPage->SetResolution( _sEntry, _DEC_WS_89C90DF0_Failed__ + _swsReason );
			lsw::CBase::MessageBoxError( Wnd(), _swsReason.c_str(), _DEC_WS_ADFCD676_Resolve_Forwarder.c_str() );
			return false;
		};
		auto fLower = []( std::string _sText ) {
			for ( auto & aChar : _sText ) {
				if ( aChar >= 'A' && aChar <= 'Z' ) { aChar = char( aChar - 'A' + 'a' ); }
			}
			return _sText;
		};

		std::filesystem::path pCurrent( ppoStart->GetPath() );
		const std::filesystem::path pStartDir = pCurrent.parent_path();
		std::vector<std::filesystem::path> vSystemDirs;
		{
			wchar_t wcDir[MAX_PATH+1] = {};
			UINT uiLen = 0;
			if ( !ppoStart->Is64() ) {
				uiLen = ::GetSystemWow64DirectoryW( wcDir, MAX_PATH );
				if ( uiLen && uiLen < MAX_PATH ) { vSystemDirs.push_back( std::filesystem::path( wcDir ) ); }
			}
			uiLen = ::GetSystemDirectoryW( wcDir, MAX_PATH );
			if ( uiLen && uiLen < MAX_PATH && vSystemDirs.empty() ) { vSystemDirs.push_back( std::filesystem::path( wcDir ) ); }
			uiLen = ::GetWindowsDirectoryW( wcDir, MAX_PATH );
			if ( uiLen && uiLen < MAX_PATH ) { vSystemDirs.push_back( std::filesystem::path( wcDir ) ); }
		}

		std::string sForwarder = ppoStart->ExportEntries()[_sEntry].sForwarder;
		CSecureWString swsChain = CPeFormat::Wide( sForwarder );
		std::vector<std::string> vVisited;
		std::unique_ptr<CPeObject> upTarget;
		std::filesystem::path pTarget;
		size_t sTargetEntry = SIZE_MAX;
		for ( uint32_t ui32Depth = 0; ; ++ui32Depth ) {
			if ( ui32Depth >= 32 ) { return fFail( _DEC_WS_7B279DC5_The_forwarding_chain_is_longer_than_32_links__ + swsChain ); }
			const std::string sKey = fLower( sForwarder );
			if ( std::find( vVisited.begin(), vVisited.end(), sKey ) != vVisited.end() ) { return fFail( _DEC_WS_BEA6657B_The_forwarding_chain_is_circular__ + swsChain ); }
			vVisited.push_back( sKey );

			const size_t sDot = sForwarder.rfind( '.' );
			if ( sDot == std::string::npos || sDot == 0 || sDot + 1 >= sForwarder.size() ) {
				return fFail( _DEC_WS_7F58CCB6_The_forwarder_string_is_not_in_MODULE_Symbol_form__ + CPeFormat::Wide( sForwarder ) );
			}
			const std::string sModule = sForwarder.substr( 0, sDot );
			const std::string sSymbol = sForwarder.substr( sDot + 1 );
			const std::string sModuleLower = fLower( sModule );
			if ( sModuleLower.compare( 0, 4, _DEC_S_07CFABB1_api_ ) == 0 || sModuleLower.compare( 0, 4, _DEC_S_79D20142_ext_ ) == 0 ) {
				return fFail( CPeFormat::Wide( sModule ) + _DEC_WS_5CCB1F73__is_an_API_set___The_loader_maps_it_to_a_host_DLL_through_the_API_set_schema__which_PE_Works_cannot_read_from_a_file_ );
			}
			std::wstring wsFile = CPeFormat::Wide( sModule ).c_str();
			if ( sModule.find( '.' ) == std::string::npos ) { wsFile += _DEC_WS_A33B6D35__dll.c_str(); }

			std::vector<std::filesystem::path> vDirs = { pCurrent.parent_path(), pStartDir };
			vDirs.insert( vDirs.end(), vSystemDirs.begin(), vSystemDirs.end() );
			std::filesystem::path pFound;
			for ( auto & aDir : vDirs ) {
				if ( aDir.empty() ) { continue; }
				std::error_code ecError;
				const std::filesystem::path pTry = aDir / wsFile;
				if ( std::filesystem::is_regular_file( pTry, ecError ) && !ecError ) {
					pFound = pTry;
					break;
				}
			}
			if ( pFound.empty() ) { return fFail( CSecureWString( wsFile ) + _DEC_WS_FDEC295B__was_not_found_next_to_the_file_or_in_the_system_directories_ ); }

			std::unique_ptr<CPeObject> upNext = std::make_unique<CPeObject>();
			if ( !upNext->LoadImageFromFile( pFound.c_str() ) ) { return fFail( CSecureWString( pFound.wstring() ) + _DEC_WS_EB4F6710__could_not_be_loaded_as_a_PE_file_ ); }
			if ( upNext->CoffHeader().Machine != ppoStart->CoffHeader().Machine ) {
				return fFail( CSecureWString( wsFile ) + _DEC_WS_86B6BD01__is_built_for_ + CPeFormat::MachineName( upNext->CoffHeader().Machine ) + _DEC_WS_D2DB27AE___but_the_forwarding_module_is_built_for_ +
					CPeFormat::MachineName( ppoStart->CoffHeader().Machine ) + _DEC_WS_0ED4E242__ );
			}
			size_t sFoundEntry = SIZE_MAX;
			if ( sSymbol[0] == '#' ) {
				uint64_t ui64Ord = 0;
				bool bValid = sSymbol.size() > 1 && sSymbol.size() <= 6;
				for ( size_t I = 1; I < sSymbol.size() && bValid; ++I ) {
					if ( sSymbol[I] < '0' || sSymbol[I] > '9' ) { bValid = false; }
					else { ui64Ord = ui64Ord * 10 + uint64_t( sSymbol[I] - '0' ); }
				}
				if ( !bValid || ui64Ord > 0xFFFF ) { return fFail( _DEC_WS_0CA1A055_The_forwarder_names_an_invalid_ordinal__ + CPeFormat::Wide( sSymbol ) ); }
				sFoundEntry = upNext->FindExportByOrdinal( uint32_t( ui64Ord ) );
			}
			else { sFoundEntry = upNext->FindExport( sSymbol ); }
			if ( sFoundEntry == SIZE_MAX ) { return fFail( CSecureWString( wsFile ) + _DEC_WS_FEAC77F3__does_not_export_ + CPeFormat::Wide( sSymbol ) + _DEC_WS_0ED4E242__ ); }

			const auto & aFound = upNext->ExportEntries()[sFoundEntry];
			if ( aFound.bForwarder ) {
				sForwarder = aFound.sForwarder;
				swsChain += _DEC_WS_E634FEC8______ + CPeFormat::Wide( sForwarder );
				pCurrent = pFound;
				continue;
			}
			upTarget = std::move( upNext );
			pTarget = pFound;
			sTargetEntry = sFoundEntry;
			break;
		}

		CSecureWString swsResult = _DEC_WS_02046FFB_Resolved_to_ + CSecureWString( pTarget.filename().wstring() );
		swsResult += _DEC_WS_21AB07AA___ordinal_ + CPeFormat::Dec( uint64_t( upTarget->ExportDescriptor() ? upTarget->ExportDescriptor()->Base : 0 ) + sTargetEntry );
		swsResult += _DEC_WS_DB54804D___RVA_ + CPeFormat::Hex( upTarget->ExportEntries()[sTargetEntry].ui32Rva, 8 );
		if ( vVisited.size() > 1 ) { swsResult += _DEC_WS_0905B591___via_ + swsChain + _DEC_WS_90B077E1__; }
		pepPage->SetResolution( _sEntry, swsResult );
		upTarget.reset();

		const size_t sTargetTab = OpenInPeWorks( pTarget.wstring() );
		if ( sTargetTab == SIZE_MAX ) { return fFail( CSecureWString( pTarget.wstring() ) + _DEC_WS_F85B0788__could_not_be_opened_in_PE_Works_ ); }
		if ( sTargetTab >= m_vTabs.size() || !m_vTabs[sTargetTab].pfvView ) { return false; }
		CPeFileView * pfvTarget = m_vTabs[sTargetTab].pfvView;
		pfvTarget->SetPage( CPeFileView::MX_P_EXPORTS, true );
		if ( pfvTarget->ExportsPage() ) { pfvTarget->ExportsPage()->SelectEntry( sTargetEntry ); }
		UpdateToolbar();
		return true;
	}

	/**
	 * Performs an action of the Dependencies page of the current tab.
	 *
	 * \param _ui32Action The action (CPeDependenciesPage::MX_ACTIONS).
	 * \param _wsPath The file of the module.
	 * \param _ui32Descriptor The index of the import descriptor in CPeObject::ImportModules() (for MX_A_GO_TO_IMPORTS).
	 **/
	void CPeWorksWindow::DependencyAction( uint32_t _ui32Action, const std::wstring &_wsPath, uint32_t _ui32Descriptor ) {
		try {
			switch ( _ui32Action ) {
				case CPeDependenciesPage::MX_A_OPEN_MODULE : {
					if ( _wsPath.empty() ) { break; }
					if ( OpenInPeWorks( _wsPath ) == SIZE_MAX ) {
						lsw::CBase::MessageBoxError( Wnd(), (CSecureWString( _wsPath ) + _DEC_WS_F85B0788__could_not_be_opened_in_PE_Works_).c_str(), _DEC_WS_7E1C141E_Open_Module.c_str() );
					}
					UpdateToolbar();
					break;
				}
				case CPeDependenciesPage::MX_A_GO_TO_IMPORTS : {
					CPeFileView * pfvView = CurrentView();
					if ( !pfvView || !pfvView->ImportsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_IMPORTS, true );
					pfvView->ImportsPage()->SelectModule( size_t( _ui32Descriptor ) );
					UpdateToolbar();
					break;
				}
				case CPeDependenciesPage::MX_A_LOCATE_FILE : {
					if ( _wsPath.empty() ) { break; }
					std::wstring wsArgs = _DEC_WS_F8CE29DA__select__.c_str();
					wsArgs += _wsPath;
					wsArgs.push_back( L'"' );
					::ShellExecuteW( Wnd(), nullptr, _DEC_WS_BE037055_explorer_exe.c_str(), wsArgs.c_str(), nullptr, SW_SHOWNORMAL );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Data Directories page on an entry of the current tab.
	 *
	 * \param _ui32Action The action (CPeDataDirectoriesPage::MX_ACTIONS).
	 * \param _sEntry The index of the data directory.
	 **/
	void CPeWorksWindow::DataDirectoryAction( uint32_t _ui32Action, size_t _sEntry ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->DataDirectoriesPage() || _sEntry >= MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES ) { return; }
			switch ( _ui32Action ) {
				case CPeDataDirectoriesPage::MX_A_STRUCTURE : {
					if ( _sEntry >= ppoPe->NumberOfRvaAndSizes() ) { break; }
					const LPARAM lpEntry = LPARAM( uint64_t( ppoPe->DataDirsOffset() ) + uint64_t( _sEntry ) * sizeof( MX_DATA_DIRECTORY ) );
					SelectInStructure( sTab, lpEntry, 0, std::wstring() );
					break;
				}
				case CPeDataDirectoriesPage::MX_A_OPEN_IN_HEX : {
					uint64_t ui64Offset, ui64Size;
					if ( ppoPe->GetPath().empty() || !pfvView->DataDirectoriesPage()->HexTarget( _sEntry, ui64Offset, ui64Size ) ) { break; }
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), ui64Offset, ui64Size ); }
					break;
				}
				case CPeDataDirectoriesPage::MX_A_GO_TO_PAGE : {
					if ( !CPeDataDirectoriesPage::HasPage( uint32_t( _sEntry ) ) ) { break; }
					pfvView->SetPage( _sEntry == MX_IMAGE_DIRECTORY_ENTRY_EXPORT ? CPeFileView::MX_P_EXPORTS : CPeFileView::MX_P_IMPORTS, true );
					UpdateToolbar();
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Resources page.
	 *
	 * \param _ui32Action The action (CPeResourcesPage::MX_ACTIONS).
	 * \param _ui64Offset The file offset (the lParam of a PE Structure item, or the start of the bytes to select).
	 * \param _ui64Size The number of bytes to select.
	 * \param _wsPath The file to open (MX_A_OPEN_FILE).
	 **/
	void CPeWorksWindow::ResourceAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size, const std::wstring &_wsPath ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->ResourcesPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeResourcesPage::MX_A_STRUCTURE : {
					if ( _ui64Offset >= ppoPe->FileSize() ) { break; }
					SelectInStructure( sTab, LPARAM( _ui64Offset ), 0, std::wstring() );
					break;
				}
				case CPeResourcesPage::MX_A_OPEN_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Offset >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Offset ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Offset, ui64Size ); }
					break;
				}
				case CPeResourcesPage::MX_A_OPEN_FILE : {
					if ( _wsPath.size() ) { OpenInPeWorks( _wsPath ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Relocations page.
	 *
	 * \param _ui32Action The action (CPeRelocationsPage::MX_ACTIONS).
	 * \param _ui64Offset The file offset (the lParam of a PE Structure item, or the start of the bytes to select).
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::RelocationAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->RelocationsPage() || _ui64Offset >= ppoPe->FileSize() ) { return; }
			switch ( _ui32Action ) {
				case CPeRelocationsPage::MX_A_STRUCTURE : {
					SelectInStructure( sTab, LPARAM( _ui64Offset ), 0, std::wstring() );
					break;
				}
				case CPeRelocationsPage::MX_A_RECORD_IN_HEX : {}	MX_FALLTHROUGH
				case CPeRelocationsPage::MX_A_TARGET_IN_HEX : {}	MX_FALLTHROUGH
				case CPeRelocationsPage::MX_A_FOLLOW_DATA : {}		MX_FALLTHROUGH
				case CPeRelocationsPage::MX_A_FOLLOW_CODE : {
					if ( ppoPe->GetPath().empty() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Offset ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Offset, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Exception Table page.
	 *
	 * \param _ui32Action The action (CPeExceptionsPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, PE Structure lParam, or section index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::ExceptionAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->ExceptionsPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeExceptionsPage::MX_A_STRUCTURE : {
					if ( _ui64Value < ppoPe->FileSize() ) { SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() ); }
					break;
				}
				case CPeExceptionsPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeExceptionsPage::MX_A_RECORD_IN_HEX : {}		MX_FALLTHROUGH
				case CPeExceptionsPage::MX_A_UNWIND_IN_HEX : {}		MX_FALLTHROUGH
				case CPeExceptionsPage::MX_A_CODE_IN_HEX : {
					OpenInHex( ppoPe, _ui64Value, _ui64Size );
					break;
				}
				case CPeExceptionsPage::MX_A_DISASSEMBLE : {
					OpenInDisassembler( ppoPe, _ui64Value, _ui64Size, true );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Load Configuration page.
	 *
	 * \param _ui32Action The action (CPeLoadConfigPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, PE Structure lParam, section index, RVA, or import index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::LoadConfigAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->LoadConfigPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeLoadConfigPage::MX_A_STRUCTURE : {
					if ( _ui64Value < ppoPe->FileSize() ) { SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() ); }
					break;
				}
				case CPeLoadConfigPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeLoadConfigPage::MX_A_GO_TO_RELOCATION : {
					if ( !pfvView->RelocationsPage() || !pfvView->RelocationsPage()->SelectTarget( _ui64Value ) ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_RELOCATIONS, true );
					UpdateToolbar();
					break;
				}
				case CPeLoadConfigPage::MX_A_GO_TO_IMPORT : {
					if ( _ui64Value >= ppoPe->ImportFunctions().size() || !pfvView->ImportsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_IMPORTS, true );
					pfvView->ImportsPage()->SelectFunction( size_t( _ui64Value ) );
					UpdateToolbar();
					break;
				}
				case CPeLoadConfigPage::MX_A_FIELD_IN_HEX : {}		MX_FALLTHROUGH
				case CPeLoadConfigPage::MX_A_TARGET_IN_HEX : {
					OpenInHex( ppoPe, _ui64Value, _ui64Size );
					break;
				}
				case CPeLoadConfigPage::MX_A_DISASSEMBLE : {
					OpenInDisassembler( ppoPe, _ui64Value, _ui64Size, true );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Debug Information page.
	 *
	 * \param _ui32Action The action (CPeDebugPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, PE Structure lParam, or section index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::DebugAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->DebugPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeDebugPage::MX_A_STRUCTURE : {
					if ( _ui64Value < ppoPe->FileSize() ) { SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() ); }
					break;
				}
				case CPeDebugPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeDebugPage::MX_A_RECORD_IN_HEX : {}		MX_FALLTHROUGH
				case CPeDebugPage::MX_A_DATA_IN_HEX : {}		MX_FALLTHROUGH
				case CPeDebugPage::MX_A_RANGE_IN_HEX : {
					OpenInHex( ppoPe, _ui64Value, _ui64Size );
					break;
				}
				case CPeDebugPage::MX_A_DISASSEMBLE : {
					OpenInDisassembler( ppoPe, _ui64Value, _ui64Size, true );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Thread Local Storage page.
	 *
	 * \param _ui32Action The action (CPeTlsPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, PE Structure lParam, section index, or RVA.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::TlsAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->TlsPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeTlsPage::MX_A_STRUCTURE : {
					if ( _ui64Value < ppoPe->FileSize() ) { SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() ); }
					break;
				}
				case CPeTlsPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeTlsPage::MX_A_GO_TO_RELOCATION : {
					if ( !pfvView->RelocationsPage() || !pfvView->RelocationsPage()->SelectTarget( _ui64Value ) ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_RELOCATIONS, true );
					UpdateToolbar();
					break;
				}
				case CPeTlsPage::MX_A_RANGE_IN_HEX : {
					OpenInHex( ppoPe, _ui64Value, _ui64Size );
					break;
				}
				case CPeTlsPage::MX_A_DISASSEMBLE : {
					OpenInDisassembler( ppoPe, _ui64Value, _ui64Size, true );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Strings page.
	 *
	 * \param _ui32Action The action (CPeStringsPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, section index, import index, or export index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::StringsAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->StringsPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeStringsPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeStringsPage::MX_A_GO_TO_IMPORT : {
					if ( _ui64Value >= ppoPe->ImportFunctions().size() || !pfvView->ImportsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_IMPORTS, true );
					pfvView->ImportsPage()->SelectFunction( size_t( _ui64Value ) );
					UpdateToolbar();
					break;
				}
				case CPeStringsPage::MX_A_GO_TO_IMPORT_MODULE : {
					if ( _ui64Value >= ppoPe->ImportModules().size() || !pfvView->ImportsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_IMPORTS, true );
					pfvView->ImportsPage()->SelectModule( size_t( _ui64Value ) );
					UpdateToolbar();
					break;
				}
				case CPeStringsPage::MX_A_GO_TO_EXPORT : {
					if ( _ui64Value >= ppoPe->ExportEntries().size() || !pfvView->ExportsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_EXPORTS, true );
					pfvView->ExportsPage()->SelectEntry( size_t( _ui64Value ) );
					UpdateToolbar();
					break;
				}
				case CPeStringsPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Digital Signatures page.
	 *
	 * \param _ui32Action The action (CPeSignaturesPage::MX_ACTIONS).
	 * \param _ui64Value The file offset.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::SignaturesAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->SignaturesPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeSignaturesPage::MX_A_STRUCTURE : {
					if ( _ui64Value < ppoPe->FileSize() ) { SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() ); }
					break;
				}
				case CPeSignaturesPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Entropy page.
	 *
	 * \param _ui32Action The action (CPeEntropyPage::MX_ACTIONS).
	 * \param _ui64Value The file offset or section index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::EntropyAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->EntropyPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeEntropyPage::MX_A_GO_TO_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() || !pfvView->SectionsPage() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true );
					UpdateToolbar();
					break;
				}
				case CPeEntropyPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Rich Header page.
	 *
	 * \param _ui32Action The action (CPeRichHeaderPage::MX_ACTIONS).
	 * \param _ui64Value The file offset.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::RichHeaderAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->RichHeaderPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeRichHeaderPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the .NET Inspector page.
	 *
	 * \param _ui32Action The action (CPeDotNetPage::MX_ACTIONS).
	 * \param _ui64Value The file offset.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::DotNetAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->DotNetPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeDotNetPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Validation page.
	 *
	 * \param _ui32Action The action (CPeValidationPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, or the related page (CPeValidation::MX_PAGE).
	 * \param _ui64Size The number of bytes to select, or the target on the related page.
	 **/
	void CPeWorksWindow::ValidationAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView || !pfvView->ValidationPage() ) { return; }
			switch ( _ui32Action ) {
				case CPeValidationPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				case CPeValidationPage::MX_A_GO_TO_PAGE : {
					uint32_t ui32Page = CPeFileView::MX_P_TOTAL;
					switch ( _ui64Value ) {
						case CPeValidation::MX_PG_OVERVIEW : { ui32Page = CPeFileView::MX_P_OVERVIEW; break; }
						case CPeValidation::MX_PG_STRUCTURE : { ui32Page = CPeFileView::MX_P_STRUCTURE; break; }
						case CPeValidation::MX_PG_SECTIONS : { ui32Page = CPeFileView::MX_P_SECTIONS; break; }
						case CPeValidation::MX_PG_DATA_DIRECTORIES : { ui32Page = CPeFileView::MX_P_DATA_DIRECTORIES; break; }
						case CPeValidation::MX_PG_IMPORTS : { ui32Page = CPeFileView::MX_P_IMPORTS; break; }
						case CPeValidation::MX_PG_EXPORTS : { ui32Page = CPeFileView::MX_P_EXPORTS; break; }
						case CPeValidation::MX_PG_DEPENDENCIES : { ui32Page = CPeFileView::MX_P_DEPENDENCIES; break; }
						case CPeValidation::MX_PG_RESOURCES : { ui32Page = CPeFileView::MX_P_RESOURCES; break; }
						case CPeValidation::MX_PG_RELOCATIONS : { ui32Page = CPeFileView::MX_P_RELOCATIONS; break; }
						case CPeValidation::MX_PG_EXCEPTIONS : { ui32Page = CPeFileView::MX_P_EXCEPTIONS; break; }
						case CPeValidation::MX_PG_TLS : { ui32Page = CPeFileView::MX_P_TLS; break; }
						case CPeValidation::MX_PG_LOAD_CONFIG : { ui32Page = CPeFileView::MX_P_LOAD_CONFIG; break; }
						case CPeValidation::MX_PG_DEBUG : { ui32Page = CPeFileView::MX_P_DEBUG; break; }
						case CPeValidation::MX_PG_SIGNATURES : { ui32Page = CPeFileView::MX_P_SIGNATURES; break; }
						case CPeValidation::MX_PG_ENTROPY : { ui32Page = CPeFileView::MX_P_ENTROPY; break; }
						case CPeValidation::MX_PG_DOTNET : { ui32Page = CPeFileView::MX_P_DOTNET; break; }
						case CPeValidation::MX_PG_RICH : { ui32Page = CPeFileView::MX_P_RICH_HEADER; break; }
						default : {}
					}
					if ( ui32Page == CPeFileView::MX_P_TOTAL || !CPeFileView::PageImplemented( ui32Page ) ) { break; }
					pfvView->SetPage( ui32Page, true );
					if ( ui32Page == CPeFileView::MX_P_SECTIONS && _ui64Size < ppoPe->Sections().size() && pfvView->SectionsPage() ) {
						pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Size ), true );
					}
					else if ( ui32Page == CPeFileView::MX_P_STRUCTURE && _ui64Size < ppoPe->FileSize() ) {
						SelectInStructure( sTab, LPARAM( _ui64Size ), 0, std::wstring() );
					}
					else if ( ui32Page == CPeFileView::MX_P_ENTROPY && _ui64Size < ppoPe->FileSize() && pfvView->EntropyPage() ) {
						pfvView->EntropyPage()->SelectOffset( _ui64Size );
					}
					UpdateToolbar();
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the Address Converter page.
	 *
	 * \param _ui32Action The action (CPeAddressConverterPage::MX_ACTIONS).
	 * \param _ui64Value The file offset or section index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::AddressAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			CPeFileView * pfvView = m_vTabs[sTab].pfvView;
			if ( !ppoPe || !pfvView ) { return; }
			switch ( _ui32Action ) {
				case CPeAddressConverterPage::MX_A_RANGE_IN_HEX : {
					if ( ppoPe->GetPath().empty() || _ui64Value >= ppoPe->FileSize() ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ppoPe->FileSize() - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), _ui64Value, ui64Size ); }
					break;
				}
				case CPeAddressConverterPage::MX_A_SECTION : {
					if ( _ui64Value >= ppoPe->Sections().size() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_SECTIONS, true );
					if ( pfvView->SectionsPage() ) { pfvView->SectionsPage()->SetSelectedSection( size_t( _ui64Value ), true ); }
					UpdateToolbar();
					break;
				}
				case CPeAddressConverterPage::MX_A_STRUCTURE : {
					if ( _ui64Value >= ppoPe->FileSize() ) { break; }
					pfvView->SetPage( CPeFileView::MX_P_STRUCTURE, true );
					SelectInStructure( sTab, LPARAM( _ui64Value ), 0, std::wstring() );
					UpdateToolbar();
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the COFF Inspector page.
	 *
	 * \param _ui32Action The action (CPeCoffPage::MX_ACTIONS).
	 * \param _ui64Value The file offset, section index, or RVA.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::CoffAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			switch ( _ui32Action ) {
				case CPeCoffPage::MX_A_RANGE_IN_HEX : {
					AddressAction( CPeAddressConverterPage::MX_A_RANGE_IN_HEX, _ui64Value, _ui64Size );
					break;
				}
				case CPeCoffPage::MX_A_SECTION : {
					AddressAction( CPeAddressConverterPage::MX_A_SECTION, _ui64Value, 0 );
					break;
				}
				case CPeCoffPage::MX_A_ADDRESS : {
					const size_t sTab = CurrentTabIndex();
					if ( sTab >= m_vTabs.size() || !m_vTabs[sTab].pfvView || !m_vTabs[sTab].pfvView->AddressConverterPage() ) { break; }
					CPeFileView * pfvView = m_vTabs[sTab].pfvView;
					pfvView->SetPage( CPeFileView::MX_P_ADDRESS_CONVERTER, true );
					pfvView->AddressConverterPage()->ConvertAddress( CPeAddressMap::MX_K_RVA, _ui64Value );
					UpdateToolbar();
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Performs an action of the File Comparison page.
	 *
	 * \param _ui32Action The action (CPeComparePage::MX_ACTIONS).
	 * \param _ui64Value The file offset or section index.
	 * \param _ui64Size The number of bytes to select.
	 **/
	void CPeWorksWindow::CompareAction( uint32_t _ui32Action, uint64_t _ui64Value, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() || !m_vTabs[sTab].pfvView || !m_vTabs[sTab].pfvView->ComparePage() ) { return; }
			const std::wstring wsOther = m_vTabs[sTab].pfvView->ComparePage()->OtherPath();
			switch ( _ui32Action ) {
				case CPeComparePage::MX_A_RANGE_IN_HEX : {
					AddressAction( CPeAddressConverterPage::MX_A_RANGE_IN_HEX, _ui64Value, _ui64Size );
					break;
				}
				case CPeComparePage::MX_A_RANGE_IN_OTHER_HEX : {
					if ( wsOther.empty() ) { break; }
					std::error_code ecError;
					const uint64_t ui64FileSize = uint64_t( std::filesystem::file_size( std::filesystem::path( wsOther ), ecError ) );
					if ( ecError || _ui64Value >= ui64FileSize ) { break; }
					const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ui64FileSize - _ui64Value ), 1 );
					CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
					if ( !pmmwMain ) { break; }
					pmmwMain->ShowDeusHexMachina();
					CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
					if ( pdhmwHex ) { pdhmwHex->OpenAndSelect( std::filesystem::path( wsOther ), _ui64Value, ui64Size ); }
					break;
				}
				case CPeComparePage::MX_A_SECTION : {
					AddressAction( CPeAddressConverterPage::MX_A_SECTION, _ui64Value, 0 );
					break;
				}
				case CPeComparePage::MX_A_OPEN_OTHER : {
					if ( wsOther.empty() ) { break; }
					OpenInPeWorks( wsOther );
					UpdateToolbar();
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Shows a file in PE Works, selecting its tab if it is already open and opening it otherwise.
	 *
	 * \param _wsPath The file.
	 * \return Returns the index of the file's tab, or SIZE_MAX if it could not be opened.
	 **/
	size_t CPeWorksWindow::OpenInPeWorks( const std::wstring &_wsPath ) {
		if ( _wsPath.empty() ) { return SIZE_MAX; }
		size_t sTargetTab = SIZE_MAX;
		const std::filesystem::path pTarget( _wsPath );
		for ( size_t I = 0; I < m_vTabs.size(); ++I ) {
			if ( !m_vTabs[I].ppoPeObject ) { continue; }
			std::error_code ecError;
			if ( std::filesystem::equivalent( std::filesystem::path( m_vTabs[I].ppoPeObject->GetPath() ), pTarget, ecError ) && !ecError ) {
				sTargetTab = I;
				break;
			}
		}
		if ( sTargetTab == SIZE_MAX ) {
			if ( !LoadFile( _wsPath.c_str() ) ) { return SIZE_MAX; }
			sTargetTab = 0;
		}
		CTab * ptTab = GetTab();
		if ( !ptTab || sTargetTab >= m_vTabs.size() ) { return SIZE_MAX; }
		ptTab->SetCurSel( int( sTargetTab ) );
		return sTargetTab;
	}

	/**
	 * Opens the file of the current tab in Deus Hex Machina and selects the raw data of a section.
	 *
	 * \param _sSection The index of the section.
	 * \return Returns true if the data was selected.
	 **/
	bool CPeWorksWindow::OpenSectionInHex( size_t _sSection ) {
		const size_t sTab = CurrentTabIndex();
		if ( sTab >= m_vTabs.size() ) { return false; }
		const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
		if ( !ppoPe || _sSection >= ppoPe->Sections().size() || ppoPe->GetPath().empty() ) { return false; }
		const MX_IMAGE_SECTION_HEADER & ishSect = ppoPe->Sections()[_sSection];
		if ( !ishSect.SizeOfRawData || ishSect.PointerToRawData >= ppoPe->FileSize() ) { return false; }
		const uint64_t ui64Size = std::min<uint64_t>( ishSect.SizeOfRawData, ppoPe->FileSize() - ishSect.PointerToRawData );

		CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
		if ( !pmmwMain ) { return false; }
		pmmwMain->ShowDeusHexMachina();
		CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
		if ( !pdhmwHex ) { return false; }
		return pdhmwHex->OpenAndSelect( std::filesystem::path( ppoPe->GetPath() ), ishSect.PointerToRawData, ui64Size );
	}

	/**
	 * Performs an action of the Disassembly page.
	 *
	 * \param _ui32Action The action (CPeDisassemblyPage::MX_ACTIONS).
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The number of bytes.
	 **/
	void CPeWorksWindow::DisassemblyAction( uint32_t _ui32Action, uint64_t _ui64Offset, uint64_t _ui64Size ) {
		try {
			const size_t sTab = CurrentTabIndex();
			if ( sTab >= m_vTabs.size() ) { return; }
			const CPeObject * ppoPe = m_vTabs[sTab].ppoPeObject;
			if ( !ppoPe ) { return; }
			switch ( _ui32Action ) {
				case CPeDisassemblyPage::MX_A_DISASSEMBLE : {}			MX_FALLTHROUGH
				case CPeDisassemblyPage::MX_A_DISASSEMBLE_SECTION : {
					OpenInDisassembler( ppoPe, _ui64Offset, _ui64Size, _ui32Action == CPeDisassemblyPage::MX_A_DISASSEMBLE );
					break;
				}
				case CPeDisassemblyPage::MX_A_OPEN_IN_HEX : {
					OpenInHex( ppoPe, _ui64Offset, _ui64Size );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Opens the file of a PE object in Deus Hex Machina and selects bytes.
	 *
	 * \param _ppoPe The PE object.
	 * \param _ui64Offset The file offset of the first byte.
	 * \param _ui64Size The number of bytes (clamped to the file; at least 1).
	 * \return Returns true if the bytes were selected.
	 **/
	bool CPeWorksWindow::OpenInHex( const CPeObject * _ppoPe, uint64_t _ui64Offset, uint64_t _ui64Size ) {
		if ( !_ppoPe || _ppoPe->GetPath().empty() || _ui64Offset >= _ppoPe->FileSize() ) { return false; }
		const uint64_t ui64Size = std::max<uint64_t>( std::min<uint64_t>( _ui64Size, _ppoPe->FileSize() - _ui64Offset ), 1 );
		CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
		if ( !pmmwMain ) { return false; }
		pmmwMain->ShowDeusHexMachina();
		CDeusHexMachinaWindow * pdhmwHex = pmmwMain->HexEditor();
		if ( !pdhmwHex ) { return false; }
		return pdhmwHex->OpenAndSelect( std::filesystem::path( _ppoPe->GetPath() ), _ui64Offset, ui64Size );
	}

	/**
	 * Opens the file of a PE object in the disassembler (unless it is open there already) and moves the caret to the address at
	 *	which a byte of the file is seen.  Files whose machine the disassembler does not decode are opened in Deus Hex Machina instead,
	 *	after the user is told why.
	 *
	 * \param _ppoPe The PE object.
	 * \param _ui64Offset The file offset of the byte.
	 * \param _ui64Size The number of bytes to select if the file is opened in Deus Hex Machina instead.
	 * \param _bFunction If true and the analysis did not find code at the address, a function is marked there.
	 * \return Returns true if the place was shown.
	 **/
	bool CPeWorksWindow::OpenInDisassembler( const CPeObject * _ppoPe, uint64_t _ui64Offset, uint64_t _ui64Size, bool _bFunction ) {
		if ( !_ppoPe || _ppoPe->GetPath().empty() || _ui64Offset >= _ppoPe->FileSize() ) { return false; }
		if ( CPeDisassemblyPage::ArchitectureOf( _ppoPe->CoffHeader().Machine ) == MX_DA_UNKNOWN ) {
			CSecureWString swsMsg = _DEC_WS_18DEFADC_The_Codefather_cannot_disassemble_code_for_this_machine_yet__;
			swsMsg += CPeFormat::MachineName( _ppoPe->CoffHeader().Machine );
			swsMsg += _DEC_WS_0A35C339____it_disassembles_x86_and_x86_64_executables___The_bytes_are_shown_in_Deus_Hex_Machina_instead_;
			lsw::CBase::MessageBoxError( Wnd(), swsMsg.c_str(), _DEC_WS_26FA28AE_Open_in_Disassembler.c_str() );
			return OpenInHex( _ppoPe, _ui64Offset, _ui64Size );
		}
		CMhsMainWindow * pmmwMain = static_cast<CMhsMainWindow *>(FindParent( mx::CMainWindowLayout::MX_MWI_MAINWINDOW ));
		if ( !pmmwMain ) { return false; }
		return pmmwMain->DisassembleFile( _ppoPe->GetPath(), _ui64Offset, _bFunction );
	}

	/**
	 * Sets the status-bar parts to fit the width of the window.
	 **/
	void CPeWorksWindow::UpdateStatusParts() {
		CStatusBar * psbStatus = StatusBar();
		if ( !psbStatus ) { return; }
		const LSW_RECT rClient = ClientRect( this );
		const INT iRight = INT( rClient.Width() ) - INT( psbStatus->ClientRect( this ).Height() );
		const INT iReadOnly = CPeControl::Scale( 80 );
		const INT iSection = CPeControl::Scale( 250 );
		const INT iBase = CPeControl::Scale( 190 );
		const INT iMachine = CPeControl::Scale( 90 );
		const INT iFormat = CPeControl::Scale( 60 );
		const CStatusBar::LSW_STATUS_PART spParts[] = {
			{ iRight - iReadOnly - iSection - iBase - iMachine - iFormat, TRUE },
			{ iRight - iReadOnly - iSection - iBase - iMachine, TRUE },
			{ iRight - iReadOnly - iSection - iBase, TRUE },
			{ iRight - iReadOnly - iSection, TRUE },
			{ iRight - iReadOnly, TRUE },
			{ iRight, TRUE },
		};
		psbStatus->SetParts( spParts, std::size( spParts ) );
	}

	// Fills a tree-list with the associated PE object's information.
	bool CPeWorksWindow::FillTree( MX_TAB &_tTab ) {
		lsw::CTreeListView * ptlTree = static_cast<lsw::CTreeListView *>(_tTab.ptWidget);
		if ( !ptlTree ) { return false; }
		ptlTree->SetSortable( false );
		// Create the header items.
		if ( !ptlTree->SetColumnText( mx::CStringDecoder::DecodeToWString( _T_LEN_D902CC4C_Field_Name ).c_str(), 0 ) ) { return false; }
		if ( !ptlTree->SetColumnWidth( 0, 230 ) ) { return false; }
		if ( !ptlTree->InsertColumn( mx::CStringDecoder::DecodeToWString( _T_LEN_DCB67730_Value ).c_str(), 450, -1 ) ) { return false; }
		if ( !ptlTree->InsertColumn( mx::CStringDecoder::DecodeToWString( _T_LEN_5EA6CFE6_Offset ).c_str(), 120, -1 ) ) { return false; }
		if ( !ptlTree->InsertColumn( mx::CStringDecoder::DecodeToWString( _T_LEN_3EF5AD3F_Raw_Bytes ).c_str(), 120, -1 ) ) { return false; }
		if ( !ptlTree->InsertColumn( mx::CStringDecoder::DecodeToWString( _T_LEN_EB78CFF1_Description ).c_str(), 850, -1 ) ) { return false; }

		//lValues << "MS-DOS Header" << "" << "" << "" << "The MS-DOS header.";
		//_T_LEN_A94A579A_MS_DOS_Header
		
		CSecureWString swsTemp;
		swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_A94A579A_MS_DOS_Header );
		TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
		HTREEITEM hItem = ptlTree->InsertItem( &isInsertMe );
		if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A614D0B8_The_MS_DOS_header_ ).c_str(), MW_PE_DESC ) ) { return false; }
		if ( !AddDosHeader( (*ptlTree), hItem, _tTab.ppoPeObject->DosHeader(), _tTab.ppoPeObject->DosHeaderOffset() ) ) { return false; }

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_4AD9AEB4_DOS_Stub );
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_639D4FEA_The_DOS_stub_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddDosStub( (*ptlTree), hItem, _tTab.ppoPeObject->DosStub(), _tTab.ppoPeObject->DosStubOffset() ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1E471600_COFF_Header );
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_10A8FDAA_The_Portable_Executable_signature_followed_by_the_COFF_header_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddCoffHeader( (*ptlTree), hItem, _tTab.ppoPeObject->CoffHeader(), _tTab.ppoPeObject->CoffHeaderOffset() ) ) { return false; }
		}

		{
			hItem = NULL;
			if ( _tTab.ppoPeObject->Is64() ) {
				
				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_E4E1FB09_PE_64_Header );
					isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
					hItem = ptlTree->InsertItem( &isInsertMe );
					if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_7794FFC7_The_64_bit_PE_header_ ).c_str(), MW_PE_DESC ) ) { return false; }

					if ( !AddOptHeader( (*ptlTree), hItem, _tTab.ppoPeObject->WinHeader(), (*_tTab.ppoPeObject), _tTab.ppoPeObject->ImageBase(), _tTab.ppoPeObject->WinHeaderOffset() ) ) { return false; }
					if ( !AddPe64Header( (*ptlTree), hItem, _tTab.ppoPeObject->Win64Header(), _tTab.ppoPeObject->WinXHeaderOffset() ) ) { return false; }
				}
			}
			else {
				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_6819B7C1_PE_32_Header );
					isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
					hItem = ptlTree->InsertItem( &isInsertMe );
					if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D0AB7AAF_The_32_bit_PE_header_ ).c_str(), MW_PE_DESC ) ) { return false; }

					if ( !AddOptHeader( (*ptlTree), hItem, _tTab.ppoPeObject->WinHeader(), (*_tTab.ppoPeObject), _tTab.ppoPeObject->ImageBase(), _tTab.ppoPeObject->WinHeaderOffset() ) ) { return false; }
					if ( !AddPe32Header( (*ptlTree), hItem, _tTab.ppoPeObject->Win32Header(), _tTab.ppoPeObject->WinXHeaderOffset() ) ) { return false; }
				}
			}
			if ( !AddDataDirectories( (*ptlTree), hItem, _tTab.ppoPeObject->DataDirectory(), (*_tTab.ppoPeObject), _tTab.ppoPeObject->ImageBase(), _tTab.ppoPeObject->DataDirsOffset() ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_174C06B4_Section_Headers );
			swsTemp += L" (" + std::to_wstring( _tTab.ppoPeObject->Sections().size() ) + L")";
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_3BB9BB87_Section_headers_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddSectionHeaders( (*ptlTree), hItem, _tTab.ppoPeObject->Sections(), _tTab.ppoPeObject->ImageBase(), _tTab.ppoPeObject->SectionsOffset() ) ) { return false; }
		}

		if ( !AddExports( (*ptlTree), TVI_ROOT, (*_tTab.ppoPeObject) ) ) { return false; }

		if ( _tTab.ppoPeObject->HasImportDesc() ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_CAD13458_Import_Descriptions );
			swsTemp += L" (" + std::to_wstring( _tTab.ppoPeObject->ImportDescriptor().size() ) + L")";
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_09C3C10A_Import_descriptors_ ).c_str(), MW_PE_DESC ) ) { return false; }
			uint32_t ui32Offset = _tTab.ppoPeObject->ImportDescriptorOffset();
			for ( size_t I = 0; I < _tTab.ppoPeObject->ImportDescriptor().size(); ++I ) {
				CHAR szTemp[_LEN_8FD2FEFE+16+1];
				std::sprintf( szTemp, mx::CStringDecoder::DecodeToString( _T_LEN_8FD2FEFE_IMAGE_IMPORT_DESCRIPTOR__u_ ).c_str(), static_cast<uint32_t>(I) );
				swsTemp = ee::CExpEval::StringToWString( szTemp );
				isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), ui32Offset, hItem );
				HTREEITEM hThisItem = ptlTree->InsertItem( &isInsertMe );
				ptlTree->SetItemLParam( hThisItem, LPARAM( ui32Offset + sizeof( MX_IMAGE_IMPORT_DESCRIPTOR ) * I ) );
				CSecureString sDllName;
				_tTab.ppoPeObject->ImportDllNameByIndex( I, sDllName );
				if ( !ptlTree->SetItemText( hThisItem, ee::CExpEval::StringToWString( sDllName ).c_str(), MW_PE_VALUE ) ) { return false; }
				if ( !AddImportDesc( (*ptlTree), hThisItem, (*_tTab.ppoPeObject->ImportDescriptor()[I]), (*_tTab.ppoPeObject), ui32Offset + sizeof( MX_IMAGE_IMPORT_DESCRIPTOR ) * I ) ) { return false; }
			}
		}

		if ( _tTab.ppoPeObject->HasResourceDesc() && _tTab.ppoPeObject->ResourceDescriptor() ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_A3E1BF2D_Resource_Description );
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A84061C4_Resource_descriptor_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddResourceDesc( (*ptlTree), hItem, (*_tTab.ppoPeObject->ResourceDescriptor()), (*_tTab.ppoPeObject), _tTab.ppoPeObject->ResourceDescriptorOffset() ) ) { return false; }
		}

		if ( _tTab.ppoPeObject->HasRelocDesc() ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C5B0D729_Base_Relocations );
			swsTemp += L" (" + std::to_wstring( _tTab.ppoPeObject->BaseRelocs().size() ) + L")";
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_54921101_Base_relocations_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddReloc( (*ptlTree), hItem, _tTab.ppoPeObject->BaseRelocs(), (*_tTab.ppoPeObject) ) ) { return false; }
		}

		if ( !AddExportedFunctions( (*ptlTree), TVI_ROOT, (*_tTab.ppoPeObject) ) ) { return false; }
		if ( !AddImportedFuncs( (*ptlTree), TVI_ROOT, (*_tTab.ppoPeObject) ) ) { return false; }

		if ( _tTab.ppoPeObject->HasResourceDesc() && _tTab.ppoPeObject->ResourceDescriptor() ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_6D97690D_Resources );
			isInsertMe = lsw::CTreeListView::DefaultItem( swsTemp.c_str() );
			hItem = ptlTree->InsertItem( &isInsertMe );
			if ( !ptlTree->SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_70080996_Resources_ ).c_str(), MW_PE_DESC ) ) { return false; }
			if ( !AddResourceTree( (*ptlTree), hItem, (*_tTab.ppoPeObject) ) ) { return false; }
		}


		std::vector<CPeObject::MX_EXTRACTED_RESOURCE> vResources;
		if ( _tTab.ppoPeObject->GetAllResources( vResources ) ) {
			// Failure is okay here.
			for ( size_t I = 0; I < vResources.size(); ++I ) {
				if ( vResources[I].vDirEntries.size() > 0 ) {
					switch ( vResources[I].vDirEntries[0].NameId ) {
						case static_cast<uint32_t>(reinterpret_cast<UINT_PTR>(RT_STRING)) : {
							DecodeString( (*ptlTree), TVI_ROOT, vResources[I], (*_tTab.ppoPeObject) );
							break;
						}
						case static_cast<uint32_t>(reinterpret_cast<UINT_PTR>(RT_VERSION)) : {
							DecodeVersion( (*ptlTree), TVI_ROOT, vResources[I], (*_tTab.ppoPeObject) );
#if 0
							// Print version information.
							struct MX_LANG_AND_CODEPAGE {
								WORD wLanguage;
								WORD wCodePage;
							} * placTranslate;
							if ( vResources[I].vResourceData.size() ) {
								std::vector<WCHAR> vStrPrint;
								try {
									vStrPrint.resize( vResources[I].vResourceData.size() + 1 );
								}
								catch ( const std::bad_alloc /*& _eE*/ ) { continue; }
								UINT uiTranLen = 0;
								if ( ::VerQueryValueW( &vResources[I].vResourceData[0], 
									mx::CStringDecoder::DecodeToWString( _T_LEN_0B68E21B___VarFileInfo__Translation ).c_str(),
									reinterpret_cast<LPVOID *>(&placTranslate),
									&uiTranLen ) ) {

									for ( size_t J = 0; J < (uiTranLen / sizeof( MX_LANG_AND_CODEPAGE )); J++ ) {
										HRESULT hrRes = ::StringCchPrintfW( &vStrPrint[0], vStrPrint.size(),
											L"\\StringFileInfo\\%04x%04x\\FileDescription",
											placTranslate[J].wLanguage,
											placTranslate[J].wCodePage );
										if ( SUCCEEDED( hrRes ) ) {
											UINT uiFinalLen = 0;
											wchar_t * pwcFileDescription;
											if ( ::VerQueryValueW( &vResources[I].vResourceData[0],
												&vStrPrint[0],
												reinterpret_cast<LPVOID *>(&pwcFileDescription),
												&uiFinalLen ) ) {
												int iscdjhc = 0;
											}
										}
										hrRes = ::StringCchPrintfW( &vStrPrint[0], vStrPrint.size(),
											L"\\StringFileInfo\\%04x%04x\\CompanyName",
											placTranslate[J].wLanguage,
											placTranslate[J].wCodePage );
										if ( SUCCEEDED( hrRes ) ) {
											UINT uiFinalLen = 0;
											wchar_t * pwcFileDescription;
											if ( ::VerQueryValueW( &vResources[I].vResourceData[0],
												&vStrPrint[0],
												reinterpret_cast<LPVOID *>(&pwcFileDescription),
												&uiFinalLen ) ) {
												int iscdjhc = 0;
											}
										}
										hrRes = ::StringCchPrintfW( &vStrPrint[0], vStrPrint.size(),
											L"\\StringFileInfo\\%04x%04x\\FileVersion",
											placTranslate[J].wLanguage,
											placTranslate[J].wCodePage );
										if ( SUCCEEDED( hrRes ) ) {
											UINT uiFinalLen = 0;
											wchar_t * pwcFileDescription;
											if ( ::VerQueryValueW( &vResources[I].vResourceData[0],
												&vStrPrint[0],
												reinterpret_cast<LPVOID *>(&pwcFileDescription),
												&uiFinalLen ) ) {
												int iscdjhc = 0;
											}
										}
									}
								}
							}

#endif
							break;
						}
						case static_cast<uint32_t>(reinterpret_cast<UINT_PTR>(RT_MANIFEST)) : {
							DecodeManifest( (*ptlTree), TVI_ROOT, vResources[I], (*_tTab.ppoPeObject) );
							break;
						}
					}
				}
			}
		}


		return true;
	}

	// Decodes a DOS header to a given parent.
	bool CPeWorksWindow::AddDosHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_DOS_HEADER &_dhHeader, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _dhHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _dhHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_dhHeader.STRUCTMEMBER, sizeof( _dhHeader.STRUCTMEMBER ), ssRaw );						\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_2C7983E2_Signature );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_8758FB73_Signature_MZ__Mark_Zbikowski__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _dhHeader.Signature, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CUtilities::BytesToCString( &_dhHeader.Signature, sizeof( _dhHeader.Signature ), ssCString, FALSE, FALSE );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			CUtilities::BytesToHexWithSpaces( &_dhHeader.Signature, sizeof( _dhHeader.Signature ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0987DADD_BytesInLastBlock );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_C0CA2E6A_The_number_of_bytes_in_the_last_block_of_the_program_that_are_actually_used__If_this_value_is_zero__then_the_entire_last_block_is_used__effectively_512__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( BytesInLastBlock );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_EBFCAB82_BlocksInFile );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_05C91C32_Number_of_blocks_in_the_file_that_are_part_of_the_EXE_file__If_BytesInLastBlock_is_non_zero__only_that_much_of_the_last_block_is_used_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( BlocksInFile );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_5BBBF36F_NumRelocs );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_92C687C0_Number_of_relocation_entries_stored_after_the_header__May_be_zero_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumRelocs );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1D508074_HeaderParagraphs );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_78057912_Number_of_paragraphs_in_the_header_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( HeaderParagraphs );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_3299877C_MinExtraParagraphs );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_49453E11_Number_of_paragraphs_of_additional_memory_that_the_program_will_need__This_is_the_equivalent_of_the_BSS_size_in_a_Unix_program_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinExtraParagraphs );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_613F9F98_MaxExtraParagraphs );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_B4D1192B_Maximum_number_of_paragraphs_of_additional_memory_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MaxExtraParagraphs );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_E2D112A7_StackSegment );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_38D3097D_Relative_value_of_the_stack_segment__This_value_is_added_to_the_segment_at_which_the_program_was_loaded__and_the_result_is_used_to_initialize_the_SS_register_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Ss );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BB244D9C_SP );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_767AAF96_Initial_value_of_the_SP_register_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Sp );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_2719BDCC_Checksum );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_CD12497E_Word_checksum__If_set_properly__the_16_bit_sum_of_all_words_in_the_file_should_be_zero__Usually_this_is_not_set_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Checksum );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0B09B747_IP );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_9055AA0B_Initial_value_of_the_IP_register_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Ip );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_68EF0E77_CS );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_5306E6C7_Initial_value_of_the_CS_register__relative_to_the_segment_where_the_program_was_loaded_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Cs );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_72D9B57B_OverlayNumber );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_1B543F7D_Overlay_number__A_value_of_0_implies_this_is_the_main_program_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( OverlayNumber );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_CA491992_Padding );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_101F5933_Padding_ ).c_str(), MW_PE_DESC );

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _dhHeader.Padding, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::BytesToCString( &_dhHeader.Padding, sizeof( _dhHeader.Padding ), ssCString, FALSE, FALSE );
			_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE );
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_dhHeader.Padding, sizeof( _dhHeader.Padding ), ssRaw );
			_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_06EE21A8_PeOffset );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AA2D1287_The_offset_from_the_start_of_the_file_to_the_relocation_pointer_table_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( PeOffset );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_3A62AF8F_OverlayNum );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A20CDC05_Overlays_are_sections_of_a_program_that_remain_on_disk_until_the_program_actually_requires_them_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( OverlayNum );
		}
		
		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes a DOS stub to a given parent.
	bool CPeWorksWindow::AddDosStub( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<uint8_t> &_vStub, uint64_t _uiStructOffset ) {
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_5AF0321B_Stub );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_0353637D_DOS_stub_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _vStub, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CUtilities::BytesToCString( &_vStub[0], _vStub.size(), ssCString, FALSE, FALSE );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			CUtilities::BytesToHexWithSpaces( &_vStub[0], _vStub.size(), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
	}

	// Decodes a COFF header to a given parent.
	bool CPeWorksWindow::AddCoffHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_HEADER &_chHeader, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _chHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _chHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_chHeader.STRUCTMEMBER, sizeof( _chHeader.STRUCTMEMBER ), ssRaw );						\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_EE8734B0_PeSignature );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_2653BF59_The_PE_header_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _chHeader.PeSignature, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CUtilities::BytesToCString( &_chHeader.PeSignature, sizeof( _chHeader.PeSignature ), ssCString, FALSE, FALSE );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			CUtilities::BytesToHexWithSpaces( &_chHeader.PeSignature, sizeof( _chHeader.PeSignature ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_DAB8E618_Machine );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_6894FFB8_Determines_for_what_machine_the_file_was_compiled_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _chHeader.Machine, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[64];
			CUtilities::MachineTypeToString( _chHeader.Machine, szTemp );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szTemp ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_chHeader.Machine, sizeof( _chHeader.Machine ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}
		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_63A115CA_NumberOfSections );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_1E47759C_Number_of_sections_that_are_described_at_the_end_of_the_PE_headers_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfSections );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_52BE8619_TimeDateStamp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_EE98A75B_32_bit_time_at_which_this_header_was_generated__DD_MM_YYYY_HH_MM_SS__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _chHeader.TimeDateStamp, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::CreateDateString( _chHeader.TimeDateStamp, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_chHeader.TimeDateStamp, sizeof( _chHeader.TimeDateStamp ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1A0B4ED9_PointerToSymbolTable );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A5FA5197_The_offset_of_the_symbol_table__in_bytes__or_zero_if_no_COFF_symbol_table_exists_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( PointerToSymbolTable );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_5AE35422_NumberOfSymbols );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_7C868567_The_number_of_symbols_in_the_symbol_table_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfSymbols );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C171929F_SizeOfOptionalHeader );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_1E295CF8_The_size_of_the_optional_header__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( SizeOfOptionalHeader );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F8F28FC8_Characteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_96C80FB7_The_characteristics_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _chHeader.Characteristics, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[48];
			std::sprintf( szTemp, " (%u, %s)", _chHeader.Characteristics, CUtilities::ToHex( _chHeader.Characteristics, 4 ) );

			ssCString.SecureClear();
			CUtilities::PeCharacteristicsToString( _chHeader.Characteristics, ssCString );
			ssCString.append( szTemp );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_chHeader.Characteristics, sizeof( _chHeader.Characteristics ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes a PE header to a given parent.
	bool CPeWorksWindow::AddOptHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOW_OPT &_cwoHeader, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _cwoHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_cwoHeader.STRUCTMEMBER, sizeof( _cwoHeader.STRUCTMEMBER ), ssRaw );				\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C8C7C62A_Magic );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D1140659_The_state_of_the_image_file_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.Magic, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[128];
			CHAR szMagic[64];
			CUtilities::PeMagicTypeToString( _cwoHeader.Magic, szMagic );
			std::sprintf( szBuffer, "%s (%u, %s)", szMagic, _cwoHeader.Magic, CUtilities::ToHex( _cwoHeader.Magic, 4 ) );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.Magic, sizeof( _cwoHeader.Magic ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_A61E71E1_MajorLinkerVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D38C901A_The_major_version_number_of_the_linker_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorLinkerVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_943F72F8_MinorLinkerVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_F7255C27_The_minor_version_number_of_the_linker_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorLinkerVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BB68F636_SizeOfCode );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_DDC027AE_The_size_of_the_code_section__in_bytes__or_the_sum_of_all_such_sections_if_there_are_multiple_code_sections_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.SizeOfCode, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwoHeader.SizeOfCode );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwoHeader.SizeOfCode, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.SizeOfCode, sizeof( _cwoHeader.SizeOfCode ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C0E5353E_SizeOfInitializedData );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_5355503B_The_size_of_the_initialized_data_section__in_bytes__or_the_sum_of_all_such_sections_if_there_are_multiple_initialized_data_sections_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.SizeOfInitializedData, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwoHeader.SizeOfInitializedData );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwoHeader.SizeOfInitializedData, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.SizeOfInitializedData, sizeof( _cwoHeader.SizeOfInitializedData ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_AC11E99C_SizeOfUninitializedData );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_870326AB_The_size_of_the_uninitialized_data_section__in_bytes__or_the_sum_of_all_such_sections_if_there_are_multiple_uninitialized_data_sections_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.SizeOfUninitializedData, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwoHeader.SizeOfUninitializedData );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwoHeader.SizeOfUninitializedData, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.SizeOfUninitializedData, sizeof( _cwoHeader.SizeOfUninitializedData ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_CD01EA3A_AddressOfEntryPoint );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_714C56C8_A_pointer_to_the_entry_point_function__relative_to_the_image_base_address_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.AddressOfEntryPoint, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			_poPeObject.RelocAddressToStringwithSection( _cwoHeader.AddressOfEntryPoint, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.AddressOfEntryPoint, sizeof( _cwoHeader.AddressOfEntryPoint ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_D793A5D3_BaseOfCode );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_57FB8D7A_A_pointer_to_the_beginning_of_the_code_section__relative_to_the_image_base_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwoHeader.BaseOfCode, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::ToHex( _cwoHeader.BaseOfCode, ssCString, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwoHeader.BaseOfCode, sizeof( _cwoHeader.BaseOfCode ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes a PE 32 header to a given parent.
	bool CPeWorksWindow::AddPe32Header( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOWS_PE32 &_cwpHeader, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _cwpHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_cwpHeader.STRUCTMEMBER, sizeof( _cwpHeader.STRUCTMEMBER ), ssRaw );				\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0D756628_BaseOfData );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E502C66C_A_pointer_to_the_beginning_of_the_data_section__relative_to_the_image_base_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.BaseOfData, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::ToHex( _cwpHeader.BaseOfData, ssCString, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.BaseOfData, sizeof( _cwpHeader.BaseOfData ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F7F61A55_ImageBase );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A251F072_The_preferred_address_of_the_first_byte_of_the_image_when_it_is_loaded_in_memory_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.ImageBase, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::ToHex( _cwpHeader.ImageBase, ssCString, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.ImageBase, sizeof( _cwpHeader.ImageBase ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_07ADF8BE_SectionAlignment );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_6EB72FFF_The_alignment_of_sections_loaded_in_memory__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( SectionAlignment );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_82D11DF7_FileAlignment );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_85CFFC4C_The_alignment_of_the_raw_data_of_sections_in_the_image_file__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( FileAlignment );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_10871E2F_MajorOperatingSystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D481ABDC_The_major_version_number_of_the_required_operating_system_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.MajorOperatingSystemVersion, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[32];
			std::sprintf( szTemp, "%u", _cwpHeader.MajorOperatingSystemVersion );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			std::sprintf( szTemp, " (%u.%u = ", _cwpHeader.MajorOperatingSystemVersion, _cwpHeader.MinorOperatingSystemVersion );
			ssCString.append( szTemp );
			CUtilities::WindowsVersion( _cwpHeader.MajorOperatingSystemVersion, _cwpHeader.MinorOperatingSystemVersion, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.MajorOperatingSystemVersion, sizeof( _cwpHeader.MajorOperatingSystemVersion ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BE137968_MinorOperatingSystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E8E4D323_The_minor_version_number_of_the_required_operating_system_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorOperatingSystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7185AF2B_MajorImageVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_C3E752F1_The_major_version_number_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorImageVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_88EA5507_MinorImageVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_DE88C902_The_minor_version_number_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorImageVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_CF63D31C_MajorSubsystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_4B2D03E8_The_major_version_number_of_the_subsystem_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorSubsystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BBD0084C_MinorSubsystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AFDBF601_The_minor_version_number_of_the_subsystem_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorSubsystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0BE89003_Win32VersionValue );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_28A62C8F_This_member_is_reserved_and_must_be_0_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Win32VersionValue );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F49FF776_SizeOfImage );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_68F7F519_The_size_of_the_image__in_bytes__including_all_headers_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfImage, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[32];
			std::sprintf( szTemp, "%u (", _cwpHeader.SizeOfImage );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			CUtilities::SizeString( _cwpHeader.SizeOfImage, ssCString );
			ssCString.push_back( ')' );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfImage, sizeof( _cwpHeader.SizeOfImage ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_97F1426A_SizeOfHeaders );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_51FDB88D_The_combined_size_of_the_e_lfanew_member_of_IMAGE_DOS_HEADER__4_byte_signature__size_of_IMAGE_FILE_HEADER__size_of_optional_header__and_the_size_of_all_section_headers_rounded_to_a_multiple_of_the_value_specified_in_the_FileAlignment_member_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeaders, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[32];
			std::sprintf( szTemp, "%u (", _cwpHeader.SizeOfHeaders );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			CUtilities::SizeString( _cwpHeader.SizeOfHeaders, ssCString );
			ssCString.push_back( ')' );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeaders, sizeof( _cwpHeader.SizeOfHeaders ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1F54FB2C_CheckSum );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_577C2717_The_image_file_checksum_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( CheckSum );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_2DC01B0D_Subsystem );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E530F84F_The_subsystem_required_to_run_this_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.Subsystem, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[64];
			CHAR szBuffer[96];
			CUtilities::PeSubSystemTypeToString( _cwpHeader.Subsystem, szTemp );
			std::sprintf( szBuffer, "%s (%u)", szTemp, _cwpHeader.Subsystem );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.Subsystem, sizeof( _cwpHeader.Subsystem ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_81818514_DllCharacteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_569D5C69_The_DLL_characteristics_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.DllCharacteristics, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[48];
			std::sprintf( szTemp, " (%u, %s)", _cwpHeader.DllCharacteristics, CUtilities::ToHex( _cwpHeader.DllCharacteristics, 4 ) );
			ssCString.SecureClear();
			CUtilities::PeDllCharacteristicsToString( _cwpHeader.DllCharacteristics, ssCString );
			ssCString.append( szTemp );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.DllCharacteristics, sizeof( _cwpHeader.DllCharacteristics ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_76D292D2_SizeOfStackReserve );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_976AC976_The_number_of_bytes_to_reserve_for_the_stack_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfStackReserve, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwpHeader.SizeOfStackReserve );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfStackReserve, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfStackReserve, sizeof( _cwpHeader.SizeOfStackReserve ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7A6E203E_SizeOfStackCommit );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_11985DB0_The_number_of_bytes_to_commit_for_the_stack_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfStackCommit, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwpHeader.SizeOfStackCommit );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfStackCommit, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfStackCommit, sizeof( _cwpHeader.SizeOfStackCommit ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F1DB2148_SizeOfHeapReserve );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AECDC551_The_number_of_bytes_to_reserve_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeapReserve, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwpHeader.SizeOfHeapReserve );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfHeapReserve, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeapReserve, sizeof( _cwpHeader.SizeOfHeapReserve ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7B7E68AF_SizeOfHeapCommit );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_212336AA_The_number_of_bytes_to_commit_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeapCommit, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _cwpHeader.SizeOfHeapCommit );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfHeapCommit, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeapCommit, sizeof( _cwpHeader.SizeOfHeapCommit ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1B0208B4_LoaderFlags );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_FD06EE87_Obsolete__If_bit_0_is_set__a_breakpoint_is_invoked_before_starting_the_process___If_bit_1_is_set__a_debugger_is_invoked_on_the_process_after_it_is_loaded_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( LoaderFlags );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_5A44785A_NumberOfRvaAndSizes );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_C6FBF31C_The_number_of_directory_entries_in_the_remainder_of_the_optional_header__Each_entry_describes_a_location_and_size_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfRvaAndSizes );
		}

		return true;
#undef MW_STANDARD_DATA_PRINT

	}

	// Decodes a PE 64 header to a given parent.
	bool CPeWorksWindow::AddPe64Header( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_COFF_WINDOWS_PE64 &_cwpHeader, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _cwpHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_cwpHeader.STRUCTMEMBER, sizeof( _cwpHeader.STRUCTMEMBER ), ssRaw );				\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F7F61A55_ImageBase );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A251F072_The_preferred_address_of_the_first_byte_of_the_image_when_it_is_loaded_in_memory_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.ImageBase, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::ToHex( _cwpHeader.ImageBase, ssCString, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.ImageBase, sizeof( _cwpHeader.ImageBase ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_07ADF8BE_SectionAlignment );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_6EB72FFF_The_alignment_of_sections_loaded_in_memory__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( SectionAlignment );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_82D11DF7_FileAlignment );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_85CFFC4C_The_alignment_of_the_raw_data_of_sections_in_the_image_file__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( FileAlignment );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_10871E2F_MajorOperatingSystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D481ABDC_The_major_version_number_of_the_required_operating_system_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.MajorOperatingSystemVersion, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[32];
			std::sprintf( szTemp, "%u", _cwpHeader.MajorOperatingSystemVersion );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			std::sprintf( szTemp, " (%u.%u = ", _cwpHeader.MajorOperatingSystemVersion, _cwpHeader.MinorOperatingSystemVersion );
			ssCString.append( szTemp );
			CUtilities::WindowsVersion( _cwpHeader.MajorOperatingSystemVersion, _cwpHeader.MinorOperatingSystemVersion, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.MajorOperatingSystemVersion, sizeof( _cwpHeader.MajorOperatingSystemVersion ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BE137968_MinorOperatingSystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E8E4D323_The_minor_version_number_of_the_required_operating_system_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorOperatingSystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7185AF2B_MajorImageVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_C3E752F1_The_major_version_number_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorImageVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_88EA5507_MinorImageVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_DE88C902_The_minor_version_number_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorImageVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_CF63D31C_MajorSubsystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_4B2D03E8_The_major_version_number_of_the_subsystem_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorSubsystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BBD0084C_MinorSubsystemVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AFDBF601_The_minor_version_number_of_the_subsystem_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorSubsystemVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0BE89003_Win32VersionValue );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_28A62C8F_This_member_is_reserved_and_must_be_0_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Win32VersionValue );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F49FF776_SizeOfImage );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_68F7F519_The_size_of_the_image__in_bytes__including_all_headers_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfImage, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[32];
			std::sprintf( szTemp, "%u (", _cwpHeader.SizeOfImage );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			CUtilities::SizeString( _cwpHeader.SizeOfImage, ssCString );
			ssCString.push_back( ')' );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfImage, sizeof( _cwpHeader.SizeOfImage ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_97F1426A_SizeOfHeaders );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_51FDB88D_The_combined_size_of_the_e_lfanew_member_of_IMAGE_DOS_HEADER__4_byte_signature__size_of_IMAGE_FILE_HEADER__size_of_optional_header__and_the_size_of_all_section_headers_rounded_to_a_multiple_of_the_value_specified_in_the_FileAlignment_member_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeaders, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[32];
			std::sprintf( szTemp, "%u (", _cwpHeader.SizeOfHeaders );
			ssCString.SecureClear();
			ssCString.append( szTemp );
			CUtilities::SizeString( _cwpHeader.SizeOfHeaders, ssCString );
			ssCString.push_back( ')' );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeaders, sizeof( _cwpHeader.SizeOfHeaders ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1F54FB2C_CheckSum );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_577C2717_The_image_file_checksum_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( CheckSum );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_2DC01B0D_Subsystem );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E530F84F_The_subsystem_required_to_run_this_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.Subsystem, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[64];
			CHAR szBuffer[96];
			CUtilities::PeSubSystemTypeToString( _cwpHeader.Subsystem, szTemp );
			std::sprintf( szBuffer, "%s (%u)", szTemp, _cwpHeader.Subsystem );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.Subsystem, sizeof( _cwpHeader.Subsystem ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_81818514_DllCharacteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_569D5C69_The_DLL_characteristics_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.DllCharacteristics, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[48];
			std::sprintf( szTemp, " (%u, %s)", _cwpHeader.DllCharacteristics, CUtilities::ToHex( _cwpHeader.DllCharacteristics, 4 ) );
			ssCString.SecureClear();
			CUtilities::PeDllCharacteristicsToString( _cwpHeader.DllCharacteristics, ssCString );
			ssCString.append( szTemp );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.DllCharacteristics, sizeof( _cwpHeader.DllCharacteristics ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_76D292D2_SizeOfStackReserve );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_976AC976_The_number_of_bytes_to_reserve_for_the_stack_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfStackReserve, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%I64u (", _cwpHeader.SizeOfStackReserve );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfStackReserve, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfStackReserve, sizeof( _cwpHeader.SizeOfStackReserve ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7A6E203E_SizeOfStackCommit );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_11985DB0_The_number_of_bytes_to_commit_for_the_stack_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfStackCommit, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%I64u (", _cwpHeader.SizeOfStackCommit );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfStackCommit, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfStackCommit, sizeof( _cwpHeader.SizeOfStackCommit ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F1DB2148_SizeOfHeapReserve );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AECDC551_The_number_of_bytes_to_reserve_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeapReserve, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%I64u (", _cwpHeader.SizeOfHeapReserve );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfHeapReserve, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeapReserve, sizeof( _cwpHeader.SizeOfHeapReserve ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_7B7E68AF_SizeOfHeapCommit );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_212336AA_The_number_of_bytes_to_commit_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _cwpHeader.SizeOfHeapCommit, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%I64u (", _cwpHeader.SizeOfHeapCommit );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _cwpHeader.SizeOfHeapCommit, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_cwpHeader.SizeOfHeapCommit, sizeof( _cwpHeader.SizeOfHeapCommit ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_1B0208B4_LoaderFlags );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_FD06EE87_Obsolete__If_bit_0_is_set__a_breakpoint_is_invoked_before_starting_the_process___If_bit_1_is_set__a_debugger_is_invoked_on_the_process_after_it_is_loaded_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( LoaderFlags );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_5A44785A_NumberOfRvaAndSizes );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_C6FBF31C_The_number_of_directory_entries_in_the_remainder_of_the_optional_header__Each_entry_describes_a_location_and_size_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfRvaAndSizes );
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes an array of data directories.
	bool CPeWorksWindow::AddDataDirectories( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<MX_DATA_DIRECTORY> &_vDataDirs, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset ) {
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		struct MX_DIRS {
			const CHAR * pcName;
			uint32_t ui32StrLen;

			const CHAR * pcDescName;
			uint32_t ui32DescStrLen;
		}
		static const aTable[MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES] = {
			{ _T_LEN_B4C7FDE2_DataDirectory_IMAGE_DIRECTORY_ENTRY_EXPORT_, _T_LEN_E00180C9_Export_directory_ },
			{ _T_LEN_207C04BE_DataDirectory_IMAGE_DIRECTORY_ENTRY_IMPORT_, _T_LEN_E9670B10_Import_directory_ },
			{ _T_LEN_E94D3397_DataDirectory_IMAGE_DIRECTORY_ENTRY_RESOURCE_, _T_LEN_43D2366B_Resource_directory_ },
			{ _T_LEN_352498F1_DataDirectory_IMAGE_DIRECTORY_ENTRY_EXCEPTION_, _T_LEN_7E617328_Exception_directory_ },
			{ _T_LEN_F1837EC1_DataDirectory_IMAGE_DIRECTORY_ENTRY_SECURITY_, _T_LEN_E318A398_Security_directory_ },
			{ _T_LEN_3918D7CF_DataDirectory_IMAGE_DIRECTORY_ENTRY_BASERELOC_, _T_LEN_3C63033E_Base_relocation_table_ },
			{ _T_LEN_35CDC213_DataDirectory_IMAGE_DIRECTORY_ENTRY_DEBUG_, _T_LEN_FC6D4DB9_Debug_directory_ },
			{ _T_LEN_B9A5B87A_DataDirectory_IMAGE_DIRECTORY_ENTRY_ARCHITECTURE_, _T_LEN_51010B52_Architecture_specific_data_ },
			{ _T_LEN_11FA74D4_DataDirectory_IMAGE_DIRECTORY_ENTRY_GLOBALPTR_, _T_LEN_2F9F4C35_Global_pointer_register_relative_virtual_address_ },
			{ _T_LEN_0A097252_DataDirectory_IMAGE_DIRECTORY_ENTRY_TLS_, _T_LEN_D218D979_Thread_local_storage_directory_ },
			{ _T_LEN_5F596E7F_DataDirectory_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG_, _T_LEN_5FC3427C_Load_configuration_directory_ },
			{ _T_LEN_15F78447_DataDirectory_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT_, _T_LEN_462CE6FA_Bound_import_directory_ },
			{ _T_LEN_EFE3F884_DataDirectory_IMAGE_DIRECTORY_ENTRY_IAT_, _T_LEN_ADA7D54A_Import_address_table_ },
			{ _T_LEN_261AB71E_DataDirectory_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT_, _T_LEN_493F6470_Delay_import_table_ },
			{ _T_LEN_716D9916_DataDirectory_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR_, _T_LEN_E80FA376_COM_descriptor_table_ },
			{ _T_LEN_B8592F2A_DataDirectory_15_, _T_LEN_F9026196_Reserved_ },
		};
		static const MX_DIRS aTableShort[MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES] = {
			{ _T_LEN_40866799_DataDirectory_EXPORT_, _T_LEN_E00180C9_Export_directory_ },
			{ _T_LEN_D43D9EC5_DataDirectory_IMPORT_, _T_LEN_E9670B10_Import_directory_ },
			{ _T_LEN_355C1DB1_DataDirectory_RESOURCE_, _T_LEN_43D2366B_Resource_directory_ },
			{ _T_LEN_E7F50C22_DataDirectory_EXCEPTION_, _T_LEN_7E617328_Exception_directory_ },
			{ _T_LEN_2D9250E7_DataDirectory_SECURITY_, _T_LEN_E318A398_Security_directory_ },
			{ _T_LEN_EBC9431C_DataDirectory_BASERELOC_, _T_LEN_3C63033E_Base_relocation_table_ },
			{ _T_LEN_A0E2E805_DataDirectory_DEBUG_, _T_LEN_FC6D4DB9_Debug_directory_ },
			{ _T_LEN_D2939E9D_DataDirectory_ARCHITECTURE_, _T_LEN_51010B52_Architecture_specific_data_ },
			{ _T_LEN_C32BE007_DataDirectory_GLOBALPTR_, _T_LEN_2F9F4C35_Global_pointer_register_relative_virtual_address_ },
			{ _T_LEN_D5802B5D_DataDirectory_TLS_, _T_LEN_D218D979_Thread_local_storage_directory_ },
			{ _T_LEN_022E7D2F_DataDirectory_LOAD_CONFIG_, _T_LEN_5FC3427C_Load_configuration_directory_ },
			{ _T_LEN_7EC1A2A0_DataDirectory_BOUND_IMPORT_, _T_LEN_462CE6FA_Bound_import_directory_ },
			{ _T_LEN_306AA18B_DataDirectory_IAT_, _T_LEN_ADA7D54A_Import_address_table_ },
			{ _T_LEN_4D2C91F9_DataDirectory_DELAY_IMPORT_, _T_LEN_493F6470_Delay_import_table_ },
			{ _T_LEN_B25F12F6_DataDirectory_COM_DESCRIPTOR_, _T_LEN_E80FA376_COM_descriptor_table_ },
			{ _T_LEN_B8592F2A_DataDirectory_15_, _T_LEN_F9026196_Reserved_ },
		};

		const MX_DIRS * pdUseMe = CUtilities::Options.bShortenEnumNames ? aTableShort : aTable;

		CHAR szTemp[64];
		for ( size_t I = 0; I < _vDataDirs.size(); ++I ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( pdUseMe[I].pcName, pdUseMe[I].ui32StrLen );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( pdUseMe[I].pcDescName, pdUseMe[I].ui32DescStrLen ).c_str(), MW_PE_DESC ) ) { return false; }

			std::sprintf( szTemp, mx::CStringDecoder::DecodeToString( _T_LEN_F1D4865E_VirtualAddress__s__Size__u ).c_str(), CUtilities::ToHex( _vDataDirs[I].VirtualAddress, 8 ), _vDataDirs[I].Size );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szTemp ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_vDataDirs[I], sizeof( _vDataDirs[I] ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			if ( _vDataDirs[I].VirtualAddress ) {
				AddDataDirectory( _tlTree, hItem, _vDataDirs[I], _poPeObject, _uiImageBase, _uiStructOffset );
			}

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _vDataDirs[I], swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }
		}
		::ZeroMemory( szTemp, sizeof( szTemp ) );
		
		return true;
	}

	// Decodes a data directory.
	bool CPeWorksWindow::AddDataDirectory( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_DATA_DIRECTORY &_ddDir, const mx::CPeObject &_poPeObject, uint64_t _uiImageBase, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _vDataDirs[I].STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _vDataDirs[I].STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_vDataDirs[I].STRUCTMEMBER, sizeof( _vDataDirs[I].STRUCTMEMBER ), ssRaw );				\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_823DF0EC_VirtualAddress );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			//if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_212336AA_The_number_of_bytes_to_commit_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ddDir.VirtualAddress, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			_poPeObject.RelocAddressToStringwithSection( _ddDir.VirtualAddress, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_ddDir.VirtualAddress, sizeof( _ddDir.VirtualAddress ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			CHAR szBuffer[32];
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_57F28B54_Size );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			//if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_212336AA_The_number_of_bytes_to_commit_for_the_local_heap_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ddDir.Size, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			if ( !_ddDir.Size ) {
				std::sprintf( szBuffer, "%u", _ddDir.Size );
			}
			else {
				std::sprintf( szBuffer, "%u (", _ddDir.Size );
			}
			ssCString.append( szBuffer );
			if ( _ddDir.Size ) {
				CUtilities::SizeString( _ddDir.Size, ssCString );
				ssCString.push_back( ')' );
			}
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_ddDir.Size, sizeof( _ddDir.Size ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			/*
			std::string sTemp;
			if ( !_ddDir.Size ) {
				std::sprintf( szBuffer, "%u", _ddDir.Size );
			}
			else {
				std::sprintf( szBuffer, "%u (", _ddDir.Size );
			}
			sTemp.append( szBuffer );
			if ( _ddDir.Size ) {
				CUtilities::SizeString( _ddDir.Size, sTemp );
				sTemp.push_back( ')' );
			}
			CUtilities::BytesToHex( &_ddDir.Size, sizeof( _ddDir.Size ), szBufferRaw );
			MX_PRINT_FILE_OFFSET( _uiStructOffset, _ddDir.Size );
			QList<QVariant> lValues;
			lValues << "Size" << sTemp.c_str() << szOffset << szBufferRaw << "";
			CTreeViewItem * ptviTemp = new CTreeViewItem( lValues, _ptviParent );
			_ptviParent->AppendChild( ptviTemp );*/
		}
		
		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes an array of MX_IMAGE_SECTION_HEADER objects.
	bool CPeWorksWindow::AddSectionHeaders( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<MX_IMAGE_SECTION_HEADER> &_vHeaders, uint64_t _uiImageBase, uint64_t _uiStructOffset ) {
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		for ( size_t I = 0; I < _vHeaders.size(); ++I ) {
			CHAR szTemp[16];
			::ZeroMemory( szTemp, sizeof( szTemp ) );
			std::memcpy( szTemp, _vHeaders[I].Name, 8 );
			swsTemp.SecureClear();
			swsTemp = ee::CExpEval::StringToWString( szTemp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );

			AddSectionHeader( _tlTree, hItem, _vHeaders[I], _uiImageBase, _uiStructOffset );

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _vHeaders[I], swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }
			/*
			QList<QVariant> lValues;
			lValues << szTemp << "" << "" << "" << "";
			CTreeViewItem * ptviTemp = new CTreeViewItem( lValues, _ptviParent );
			_ptviParent->AppendChild( ptviTemp );
			AddSectionHeader( ptviTemp, _vHeaders[I], _uiImageBase, _uiStructOffset );
			_uiStructOffset += sizeof( MX_IMAGE_SECTION_HEADER );
			*/
		}
		
		return true;
	}

	// Decodes an MX_IMAGE_SECTION_HEADER object.
	bool CPeWorksWindow::AddSectionHeader( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_SECTION_HEADER &_ishHeader, uint64_t _uiImageBase, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																			\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.STRUCTMEMBER, swsTemp );									\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }										\
	::wsprintf( wValue, L"%u", _ishHeader.STRUCTMEMBER );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }											\
	ssRaw.SecureClear();																								\
	CUtilities::MW_HEX_PRINT( &_ishHeader.STRUCTMEMBER, sizeof( _ishHeader.STRUCTMEMBER ), ssRaw );						\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{

			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_FE11D138_Name );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E9729511_Name_of_the_section_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.Name, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[16];
			::ZeroMemory( szTemp, sizeof( szTemp ) );
			std::memcpy( szTemp, _ishHeader.Name, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szTemp ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.Name, sizeof( _ishHeader.Name ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			::ZeroMemory( szTemp, sizeof( szTemp ) );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_82590091_PhysicalAddress_VirtualSize );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_687D994E_A_physical_address_or_the_total_size_of_the_section_when_loaded_into_memory__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.Misc.PhysicalAddress, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[32];
			std::sprintf( szTemp, "%s (%u)", CUtilities::ToHex( _ishHeader.Misc.PhysicalAddress, 8 ), _ishHeader.Misc.PhysicalAddress );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szTemp ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.Misc.PhysicalAddress, sizeof( _ishHeader.Misc.PhysicalAddress ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }


			::ZeroMemory( szTemp, sizeof( szTemp ) );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_823DF0EC_VirtualAddress );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_52747794_The_address_of_the_first_byte_of_the_section_when_loaded_into_memory__relative_to_the_image_base_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.VirtualAddress, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szTemp[32];
			CHAR szBuffer[48];
			std::sprintf( szBuffer, mx::CStringDecoder::DecodeToString( _T_LEN_03FE75A1__s___s_after_loading_ ).c_str(), CUtilities::ToHex( _ishHeader.VirtualAddress, 8 ),
				CUtilities::ToHex( _ishHeader.VirtualAddress + _uiImageBase, szTemp, std::size( szTemp ), 0 ) );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.VirtualAddress, sizeof( _ishHeader.VirtualAddress ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }


			::ZeroMemory( szTemp, sizeof( szTemp ) );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_22B670F2_SizeOfRawData );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_35B4F3B3_The_size_of_the_initialized_data_on_disk__in_bytes_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.SizeOfRawData, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szBuffer[32];
			ssCString.SecureClear();
			std::sprintf( szBuffer, "%u (", _ishHeader.SizeOfRawData );
			ssCString.append( szBuffer );
			CUtilities::SizeString( _ishHeader.SizeOfRawData, ssCString );
			ssCString.push_back( ')' );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_ishHeader.SizeOfRawData, sizeof( _ishHeader.SizeOfRawData ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_26594F0E_PointerToRawData );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_BEFD1219_A_file_pointer_to_the_first_page_within_the_COFF_file_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.PointerToRawData, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( CUtilities::ToHex( _ishHeader.PointerToRawData, 8 ) ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.PointerToRawData, sizeof( _ishHeader.PointerToRawData ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_DB18CB2C_PointerToRelocations );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_1951565D_A_file_pointer_to_the_beginning_of_the_relocation_entries_for_the_section_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.PointerToRelocations, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( CUtilities::ToHex( _ishHeader.PointerToRelocations, 8 ) ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.PointerToRelocations, sizeof( _ishHeader.PointerToRelocations ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_2A137B15_PointerToLinenumbers );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_8F6E3689_A_file_pointer_to_the_beginning_of_the_line_number_entries_for_the_section_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.PointerToLinenumbers, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( CUtilities::ToHex( _ishHeader.PointerToLinenumbers, 8 ) ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::BytesToHexWithSpaces( &_ishHeader.PointerToLinenumbers, sizeof( _ishHeader.PointerToLinenumbers ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_308C6EB5_NumberOfRelocations );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_A0244534_The_number_of_relocation_entries_for_the_section_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfRelocations );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C187DE8C_NumberOfLinenumbers );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_BBB99A66_The_number_of_line_number_entries_for_the_section_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfLinenumbers );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F8F28FC8_Characteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_96C80FB7_The_characteristics_of_the_image_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _ishHeader.Characteristics, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			CHAR szTemp[48];
			std::sprintf( szTemp, " (%u, %s)", _ishHeader.Characteristics, CUtilities::ToHex( _ishHeader.Characteristics, 4 ) );

			ssCString.SecureClear();
			CUtilities::PeSectionFlagsToString( _ishHeader.Characteristics, ssCString );
			ssCString.append( szTemp );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_ishHeader.Characteristics, sizeof( _ishHeader.Characteristics ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			::ZeroMemory( szTemp, sizeof( szTemp ) );
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes exports.
	bool CPeWorksWindow::AddExports( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject ) {
		if ( _poPeObject.ExportDescriptor() ) {
			CSecureWString swsTemp;
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_9B9AAE5F_Export_Description );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _poPeObject.ExportDescriptorOffset(), _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_903B70B6_Export_descriptor_ ).c_str(), MW_PE_DESC ) ) { return false; }

			AddExportDesc( _tlTree, hItem, _poPeObject );
		}
		
		return true;
	}

	// Decodes an MX_IMAGE_EXPORT_DIRECTORY object.
	bool CPeWorksWindow::AddExportDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																									\
	MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->STRUCTMEMBER, swsTemp );											\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }																\
	::wsprintf( wValue, L"%u", _poPeObject.ExportDescriptor()->STRUCTMEMBER );																	\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }																	\
	ssRaw.SecureClear();																														\
	CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->STRUCTMEMBER, sizeof( _poPeObject.ExportDescriptor()->STRUCTMEMBER ), ssRaw );	\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		uint64_t uiOffset = _poPeObject.ExportDescriptorOffset();
		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F8F28FC8_Characteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_059CBD2E_Unused_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Characteristics );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_52BE8619_TimeDateStamp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_EE98A75B_32_bit_time_at_which_this_header_was_generated__DD_MM_YYYY_HH_MM_SS__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->TimeDateStamp, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::CreateDateString( _poPeObject.ExportDescriptor()->TimeDateStamp, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->TimeDateStamp, sizeof( _poPeObject.ExportDescriptor()->TimeDateStamp ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_02E44089_MajorVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_059CBD2E_Unused_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B1CC01B6_MinorVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_059CBD2E_Unused_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_FE11D138_Name );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_FB9A87C7_Name_of_this_DLL_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->TimeDateStamp, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			
			CHAR szBuffer[48];
			std::sprintf( szBuffer, "%s (", CUtilities::ToHex( _poPeObject.ExportDescriptor()->Name, 8 ) );
			ssCString.SecureClear();
			ssCString = szBuffer;
			_poPeObject.GetExportDllName( ssCString );
			ssCString.push_back( ')' );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->Name, sizeof( _poPeObject.ExportDescriptor()->Name ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			ZeroMemory( szBuffer, sizeof( szBuffer ) );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_6086515F_Base );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_8132044F_The_starting_ordinal_number_for_exported_functions_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Base );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C6812A82_NumberOfFunctions );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_6FDEC421_The_number_of_elements_in_the_AddressOfFunctions_array_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfFunctions );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_DB1B0887_NumberOfNames );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D53E6B35_The_number_of_elements_in_the_AddressOfNames_array_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfNames );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_930A5325_AddressOfFunctions );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E6E545BC_Points_to_an_array_of_function_addresses_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->AddressOfFunctions, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			_poPeObject.RelocAddressToStringwithSection( _poPeObject.ExportDescriptor()->AddressOfFunctions, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->AddressOfFunctions, sizeof( _poPeObject.ExportDescriptor()->AddressOfFunctions ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_0B5CBD14_AddressOfNames );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_2E242588_Points_to_an_array_of_function_names_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->AddressOfNames, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			_poPeObject.RelocAddressToStringwithSection( _poPeObject.ExportDescriptor()->AddressOfNames, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->AddressOfNames, sizeof( _poPeObject.ExportDescriptor()->AddressOfNames ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_BE313889_AddressOfNameOrdinals );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_018C0EF7_Points_to_an_array_of_function_ordinals_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->AddressOfNameOrdinals, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			_poPeObject.RelocAddressToStringwithSection( _poPeObject.ExportDescriptor()->AddressOfNameOrdinals, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->AddressOfNameOrdinals, sizeof( _poPeObject.ExportDescriptor()->AddressOfNameOrdinals ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes an MX_IMAGE_IMPORT_DESCRIPTOR object.
	bool CPeWorksWindow::AddImportDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_IMPORT_DESCRIPTOR &_iidDesc, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																									\
	MX_PRINT_FILE_OFFSET( wValue, uiOffset, _poPeObject.ExportDescriptor()->STRUCTMEMBER, swsTemp );											\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }																\
	::wsprintf( wValue, L"%u", _poPeObject.ExportDescriptor()->STRUCTMEMBER );																	\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }																	\
	ssRaw.SecureClear();																														\
	CUtilities::MW_HEX_PRINT( &_poPeObject.ExportDescriptor()->STRUCTMEMBER, sizeof( _poPeObject.ExportDescriptor()->STRUCTMEMBER ), ssRaw );	\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F8F28FC8_Characteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_394E2D11_A_pointer_to_a_table_of_imported_functions_from_this_library_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _iidDesc.Characteristics, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			CHAR szBuffer[128];
			CHAR szTempOff1[32], szTempOff2[32];
			std::sprintf( szBuffer, mx::CStringDecoder::DecodeToString( _T_LEN_03E23EE2__s__file_offset__s_ ).c_str(),
				CUtilities::ToHex( _iidDesc.Characteristics, szTempOff1, std::size( szTempOff1 ), 8 ),
				CUtilities::ToHex( _poPeObject.RelocAddressToFileOffset( _iidDesc.Characteristics ), szTempOff2, std::size( szTempOff2 ), 8 ) );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_iidDesc.Characteristics, sizeof( _iidDesc.Characteristics ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			::ZeroMemory( szBuffer, sizeof( szBuffer ) );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_52BE8619_TimeDateStamp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_8A8664AD_32_bit_time_at_which_the_file_was_generated__DD_MM_YYYY_HH_MM_SS__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _iidDesc.TimeDateStamp, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::CreateDateString( _iidDesc.TimeDateStamp, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_iidDesc.TimeDateStamp, sizeof( _iidDesc.TimeDateStamp ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_C37FB7F7_ForwarderChain );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E6BA1924_Index_into_FirstThunk_of_a_forwarded_function_or_0xFFFFFFFF_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _iidDesc.ForwarderChain, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::ToHex( _iidDesc.ForwarderChain, ssCString, 8 );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_iidDesc.ForwarderChain, sizeof( _iidDesc.ForwarderChain ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_FE11D138_Name );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_AD65E47E_Relative_virtual_address_to_the_name_of_this_DLL_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _iidDesc.Name, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			uint32_t uiOffset;
			uint32_t uiIndex = _poPeObject.RelocAddrToRelocIndexAndOffset( _iidDesc.Name, uiOffset );
			ssCString.SecureClear();
			if ( uiIndex <= _poPeObject.SectionData().size() ) {
				CSecureString sTemp;
				while ( uiOffset < _poPeObject.SectionData()[uiIndex].vData.size() ) {
					CHAR cTemp = _poPeObject.SectionData()[uiIndex].vData[uiOffset++];
					if ( !cTemp ) { break; }
					sTemp.push_back( cTemp );
				}
				CUtilities::ToHex( _iidDesc.Name, ssCString, 8 );
				ssCString.push_back( ' ' );
				ssCString.push_back( '(' );
				ssCString.append( sTemp );
				ssCString.push_back( ')' );
			}
			else {
				CUtilities::ToHex( _iidDesc.Name, ssCString, 8 );
			}
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_iidDesc.Name, sizeof( _iidDesc.Name ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_638DD947_FirstThunk );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_8499D0FF_Relative_virtual_address_to_an_IMAGE_THUNK_DATA_union_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _iidDesc.FirstThunk, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CHAR szBuffer[64];
			CHAR szTempOff[32];
			std::sprintf( szBuffer, "%s (file offset %s)",
				CUtilities::ToHex( _iidDesc.FirstThunk, 8 ),
				CUtilities::ToHex( _poPeObject.RelocAddressToFileOffset( _iidDesc.FirstThunk ), szTempOff, std::size( szTempOff ), 8 ) );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szBuffer ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_iidDesc.FirstThunk, sizeof( _iidDesc.FirstThunk ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

			ZeroMemory( szBuffer, sizeof( szBuffer ) );
		}
		
		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes an MX_IMAGE_IMPORT_DESCRIPTOR object.
	bool CPeWorksWindow::AddResourceDesc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY &_irdDesc, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																									\
	MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _irdDesc.STRUCTMEMBER, swsTemp );															\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }																\
	::wsprintf( wValue, L"%u", _irdDesc.STRUCTMEMBER );																							\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }																	\
	ssRaw.SecureClear();																														\
	CUtilities::MW_HEX_PRINT( &_irdDesc.STRUCTMEMBER, sizeof( _irdDesc.STRUCTMEMBER ), ssRaw );	\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];
		
		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_F8F28FC8_Characteristics );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_059CBD2E_Unused_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( Characteristics );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_52BE8619_TimeDateStamp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_3FBE666B_32_bit_time_at_which_this_file_was_generated__DD_MM_YYYY_HH_MM_SS__ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _irdDesc.TimeDateStamp, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }

			ssCString.SecureClear();
			CUtilities::CreateDateString( _irdDesc.TimeDateStamp, ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_irdDesc.TimeDateStamp, sizeof( _irdDesc.TimeDateStamp ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_02E44089_MajorVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_3F42F050_Major_version_of_the_resource_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MajorVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B1CC01B6_MinorVersion );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_9749C186_Minor_version_of_the_resource_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( MinorVersion );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_D3BC7C71_NumberOfNamedEntries );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_2544B610_Number_of_entries_with_names_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfNamedEntries );
		}

		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B86CDFB9_NumberOfIdEntries );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_48C20C6B_Number_of_entries_with_ID_values_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MW_STANDARD_DATA_PRINT( NumberOfIdEntries );
		}
		
		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes the relocation table.
	bool CPeWorksWindow::AddReloc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const std::vector<CPeObject::MX_BASE_RELOC> &_vRelocs, const mx::CPeObject &_poPeObject ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																									\
	MX_PRINT_FILE_OFFSET( wValue, uiOffset, _vRelocs[I].pibrReloc->STRUCTMEMBER, swsTemp );														\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }																\
	::wsprintf( wValue, L"%u", _vRelocs[I].pibrReloc->STRUCTMEMBER );																			\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }																	\
	ssRaw.SecureClear();																														\
	CUtilities::MW_HEX_PRINT( &_vRelocs[I].pibrReloc->STRUCTMEMBER, sizeof( _vRelocs[I].pibrReloc->STRUCTMEMBER ), ssRaw );						\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }

		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		WCHAR wValue[64];
		uint64_t uiOffset = 0;

		for ( size_t I = 0; I < _vRelocs.size(); ++I ) {
			{
				uiOffset = _vRelocs[I].ui64FileOffset;
				swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_823DF0EC_VirtualAddress );
				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
				HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
				if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_70039ABB_Virtual_address_of_the_start_of_the_chunk_of_relocation_offsets_ ).c_str(), MW_PE_DESC ) ) { return false; }

				MX_PRINT_FILE_OFFSET( wValue, uiOffset, _vRelocs[I].pibrReloc->VirtualAddress, swsTemp );
				if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


				ssCString.SecureClear();
				_poPeObject.RelocAddressToStringwithSection( _vRelocs[I].pibrReloc->VirtualAddress, ssCString );
				if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
				ssRaw.SecureClear();
				CUtilities::MW_HEX_PRINT( &_vRelocs[I].pibrReloc->VirtualAddress, sizeof( _vRelocs[I].pibrReloc->VirtualAddress ), ssRaw );
				if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
			}

			{
				WCHAR swzTemp[128];
				int iLen = ::wsprintf( swzTemp, _DEC_WS_31984B07_SizeOfBlock___u_relocations_.c_str(), _vRelocs[I].uiTotal );
				swsTemp = swzTemp;
				ZeroMemory( swzTemp, sizeof( swzTemp[0] ) * iLen );
				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
				HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
				if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D862F717_Size_of_the_chunk_ ).c_str(), MW_PE_DESC ) ) { return false; }

				MW_STANDARD_DATA_PRINT( SizeOfBlock );

				AddReloc( _tlTree, hItem, _vRelocs[I], _poPeObject, uiOffset );
			}
		}
		
		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes the relocation offsets.
	bool CPeWorksWindow::AddReloc( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_BASE_RELOC &_brRelocs, const mx::CPeObject &_poPeObject, uint64_t _uiStructOffset ) {
		WCHAR wValue[64];
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		for ( uint32_t I = 0; I < _brRelocs.uiTotal; ++I ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_95CFA75D_TypeOffset );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), _uiStructOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_D2C02962_Type_and_offset_ ).c_str(), MW_PE_DESC ) ) { return false; }

			MX_PRINT_FILE_OFFSET( wValue, _uiStructOffset, _brRelocs.puiOffsets[I], swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			ssCString.SecureClear();
			CUtilities::PeRelocBaseToString( _brRelocs.puiOffsets[I] >> 12, ssCString );
			ssCString += " (";
			CUtilities::ToUnsigned( _brRelocs.puiOffsets[I] >> 12, ssCString );
			ssCString += "), ";
			_poPeObject.RelocAddressToStringwithSection( _brRelocs.pibrReloc->VirtualAddress + (_brRelocs.puiOffsets[I] & 0xFFF), ssCString );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_brRelocs.puiOffsets[I], sizeof( _brRelocs.puiOffsets[I] ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
	}

	// Decodes exported functions.
	bool CPeWorksWindow::AddExportedFunctions( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject ) {
		std::vector<CPeObject::MX_EXPORT> vList;
		_poPeObject.GetExports( vList );

		if ( vList.size() ) {
			WCHAR wValue[64];
			CSecureWString swsTemp;
			{
				swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_23932DDC_Exports );
				swsTemp += L" (" + std::to_wstring( vList.size() ) + L")";

				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
				HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
				if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_70039ABB_Virtual_address_of_the_start_of_the_chunk_of_relocation_offsets_ ).c_str(), MW_PE_DESC ) ) { return false; }
				if ( !AddExportedFunctions( _tlTree, hItem, _poPeObject, vList ) ) { return false; }
			}
		}

		return true;
	}

	// Decodes exported functions.
	bool CPeWorksWindow::AddExportedFunctions( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject, const std::vector<CPeObject::MX_EXPORT> &_vList ) {
		WCHAR wValue[64];
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;

		for ( size_t I = 0; I < _vList.size(); ++I ) {
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_9E965BE5_Address__Ordinal__Name );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), LPARAM( _vList[I].ui64FileOffsetEat ), _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );

			CHAR szHex0[32], szU0[32];
			CHAR szHex1[32], szU1[32];
			CHAR szHex2[32], szU2[32];
			CHAR szOffset[128];
			std::snprintf( szOffset, std::size( szOffset ), mx::CStringDecoder::DecodeToString( _T_LEN_7D6FFEED__s___s____s___s____s___s_ ).c_str(),
				CUtilities::ToHex( _vList[I].ui64FileOffsetAddr, szHex0, std::size( szHex0 ), 8 ), CUtilities::ToUnsigned( _vList[I].ui64FileOffsetAddr, szU0, std::size( szU0 ) ),
				CUtilities::ToHex( _vList[I].ui64FileOffsetOrd, szHex1, std::size( szHex1 ), 8 ), CUtilities::ToUnsigned( _vList[I].ui64FileOffsetOrd, szU1, std::size( szU1 ) ),
				CUtilities::ToHex( _vList[I].ui64FileOffsetName, szHex2, std::size( szHex2 ), 8 ), CUtilities::ToUnsigned( _vList[I].ui64FileOffsetName, szU2, std::size( szU2 ) ) );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( szOffset ).c_str(), MW_PE_OFFSET ) ) { return false; }



			ssCString.SecureClear();
			CUtilities::ToHex( _vList[I].uiAddress, ssCString, _poPeObject.Is64() ? 16 : 8 );
			ssCString.append( ", " );
			CUtilities::ToUnsigned( _vList[I].uiOrdinal, ssCString );
			ssCString.append( ", " );
			ssCString += _vList[I].sName;
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }

			ssRaw.SecureClear();
			CUtilities::BytesToHex( &_vList[I].uiAddress, sizeof( _vList[I].uiAddress ), ssRaw );
			ssRaw.push_back( ' ' );
			CUtilities::BytesToHex( &_vList[I].uiOrdinal, sizeof( _vList[I].uiOrdinal ), ssRaw );
			ssRaw.push_back( ' ' );
			CUtilities::BytesToHexWithSpaces( _vList[I].sName.c_str(), _vList[I].sName.size(), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
	}

	// Decodes all imports.
	bool CPeWorksWindow::AddImportedFuncs( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject ) {
		if ( _poPeObject.ImportDescriptor().size() > 1 ) {
			CSecureWString swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B728D480_Imports );
			swsTemp += L" (" + std::to_wstring( _poPeObject.ImportDescriptor().size() ) + L")";
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_F799DAB6_Function_imports_ ).c_str(), MW_PE_DESC ) ) { return false; }
			for ( size_t I = 0; I < _poPeObject.ImportDescriptor().size() - 1; ++I ) {
				if ( !AddImportedFuncs( _tlTree, hItem, I, _poPeObject ) ) { return false; }
			}
		}

		return true;
	}

	// Decodes imports from a given import directory.
	bool CPeWorksWindow::AddImportedFuncs( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, uint32_t _uiImportDir, const mx::CPeObject &_poPeObject ) {
		if ( _uiImportDir == _poPeObject.ImportDescriptor().size() - 1 ) { return true; }
		{
			std::vector<CPeObject::MX_IMPORT> vImports;
			_poPeObject.GetImportsFromImportDescByIndex( _uiImportDir, vImports );

			CSecureString ssTemp;
			_poPeObject.ImportDllNameByIndex( _uiImportDir, ssTemp );
			ssTemp += " (";
			CUtilities::ToUnsigned( vImports.size(), ssTemp );
			ssTemp += " functions)";
			CSecureWString swsTemp = ee::CExpEval::StringToWString( ssTemp );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
			
			for ( size_t I = 0; I < vImports.size(); ++I ) {
				AddImport( _tlTree, hItem, vImports[I], _poPeObject );
			}
		}
		return true;
	}

	// Decodes an import.
	bool CPeWorksWindow::AddImport( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_IMPORT &_iImport, const mx::CPeObject &_poPeObject ) {
		uint64_t uiOffset = _iImport.ui64FileOffset;
		{
			CSecureWString swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_3A0BEF98_Ordinal__Name );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );

			WCHAR wValue[64];
			MX_PRINT_FILE_OFFSET( wValue, uiOffset, _iImport.uiOrdinal, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


			
			CSecureString ssCString;
			CUtilities::ToHex( _iImport.uiOrdinal, ssCString, 4 );
			ssCString += std::string( ", " ) + _iImport.sName;
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }


			CSecureString ssRaw;
			if ( _iImport.bBound ) {
				uint8_t uiBuf[32];
				uint32_t uiSize = _poPeObject.Is64() ? sizeof( uint64_t ) : sizeof( uint32_t );
				_poPeObject.ReadRelocBytes( _poPeObject.FileOffsetToRelocAddress( _iImport.ui64FileOffset ), uiBuf, uiSize );
				CUtilities::BytesToHex( uiBuf, uiSize, ssRaw );
			}
			else {
				CUtilities::BytesToHex( &_iImport.uiOrdinal, sizeof( _iImport.uiOrdinal ), ssRaw );
				ssRaw += ' ';
				CUtilities::BytesToHexWithSpaces( _iImport.sName.c_str(), _iImport.sName.size(), ssRaw );
			}
			
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
		}

		return true;
	}

	// Decodes the resource tree.
	bool CPeWorksWindow::AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const mx::CPeObject &_poPeObject ) {
		if ( !_poPeObject.ResourceDescriptor() ) { return true; }
		uint32_t uiOffset;
		uint32_t uiIndex = _poPeObject.RelocAddrToRelocIndexAndOffset( _poPeObject.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress, uiOffset );
		return AddResourceTree( _tlTree, _tiParent, _poPeObject.ResourceDescriptor(), uiIndex, _poPeObject, 0 );
	}

	// Decodes the resource tree.
	bool CPeWorksWindow::AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY * _pirdDesc, uint32_t _uiSectionIndex, const mx::CPeObject &_poPeObject, uint32_t _uiLevel ) {
		uint32_t uiTotal = _pirdDesc->NumberOfNamedEntries + _pirdDesc->NumberOfIdEntries;

		const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * pirdeEntry = reinterpret_cast<const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY *>(_pirdDesc + 1);
		size_t sEndAddr = reinterpret_cast<size_t>(&_poPeObject.SectionData()[_uiSectionIndex].vData[0]) + _poPeObject.SectionData()[_uiSectionIndex].vData.size();
		for ( uint32_t I = 0; I < uiTotal; ++I, ++pirdeEntry ) {
			// Check bounds.
			if ( reinterpret_cast<size_t>(pirdeEntry + 1) > sEndAddr ) {
				// Trying to read past the section.  No way to continue.
				break;
			}
			if ( !AddResourceTree( _tlTree, _tiParent, pirdeEntry, _uiSectionIndex, _poPeObject, _uiLevel ) ) { return false; }
		}

		return true;
	}

	// Decodes the resource tree.
	bool CPeWorksWindow::AddResourceTree( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * _pirdeEntry, uint32_t _uiSectionIndex, const mx::CPeObject &_poPeObject, uint32_t _uiLevel ) {
#define MW_STANDARD_DATA_PRINT( STRUCTMEMBER )																									\
	MX_PRINT_FILE_OFFSET( wValue, uiOffset, pirdResDir->STRUCTMEMBER, swsTemp );																\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }																\
	::wsprintf( wValue, L"%u", pirdResDir->STRUCTMEMBER );																						\
	if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_VALUE ) ) { return false; }																	\
	ssRaw.SecureClear();																														\
	CUtilities::MW_HEX_PRINT( &pirdResDir->STRUCTMEMBER, sizeof( pirdResDir->STRUCTMEMBER ), ssRaw );											\
	if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }


		uint64_t uiOffset = reinterpret_cast<size_t>(_pirdeEntry) - reinterpret_cast<size_t>(&_poPeObject.SectionData()[_uiSectionIndex].vData[0]);
		uiOffset += _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset;
		HTREEITEM hItem = NULL;

		WCHAR wValue[64];
		CSecureWString swsTemp;
		CSecureString ssCString;
		CSecureString ssRaw;
		{
			swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_D531786A_NameId__Data );
			TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
			hItem = _tlTree.InsertItem( &isInsertMe );
			if ( !_tlTree.SetItemText( hItem, ((_pirdeEntry->NameId & 0x80000000) ?
				mx::CStringDecoder::DecodeToWString( _T_LEN_BA1310C1_Name_and_data_ ) :
				mx::CStringDecoder::DecodeToWString( _T_LEN_151FBE53_ID_and_data_ )).c_str(), MW_PE_DESC ) ) { return false; }

			
			ssCString.SecureClear();
			if ( _pirdeEntry->NameId & 0x80000000 ) {
				uiOffset = (_pirdeEntry->NameId & 0x7FFFFFFF) + _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset;
				ssCString += '\"';
				_poPeObject.GetSizedWideString( (_pirdeEntry->NameId & 0x7FFFFFFF) + _poPeObject.SectionData()[_uiSectionIndex].ui64RelocAddress, ssCString );
				ssCString += "\" (";
				CUtilities::ToHex( _pirdeEntry->NameId, ssCString, 8 );
				ssCString += ')';
			}
			else {
				uint16_t uiId = _pirdeEntry->NameId & 0xFFFF;
				if ( _uiLevel > 0 || !CUtilities::ResourceTypeToString( uiId, ssCString ) ) {
					CUtilities::ToUnsigned( uiId, ssCString );
				}
				else {
					ssCString += " (";
					CUtilities::ToUnsigned( uiId, ssCString );
					ssCString += ')';
				}
			}
			ssCString += ", ";
			CUtilities::ToHex( _pirdeEntry->Data, ssCString, 8 );

			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }


			ssRaw.SecureClear();
			CUtilities::MW_HEX_PRINT( &_pirdeEntry->NameId, sizeof( _pirdeEntry->NameId ), ssRaw );
			ssRaw += ',';
			ssRaw += ' ';
			CUtilities::MW_HEX_PRINT( &_pirdeEntry->Data, sizeof( _pirdeEntry->Data ), ssRaw );
			if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }


			MX_PRINT_FILE_OFFSET( wValue, uiOffset, MX_IMAGE_RESOURCE_DIRECTORY_ENTRY, swsTemp );
			if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }
		}

		if ( (_pirdeEntry->Data & 0x80000000) ) {
			// Points to an MX_IMAGE_RESOURCE_DIRECTORY.
			size_t sOffset = _pirdeEntry->Data & 0x7FFFFFFF;
			if ( sOffset + sizeof( MX_IMAGE_RESOURCE_DIRECTORY ) <= _poPeObject.SectionData()[_uiSectionIndex].vData.size() ) {
				const MX_IMAGE_RESOURCE_DIRECTORY * pirdResDir = reinterpret_cast<const MX_IMAGE_RESOURCE_DIRECTORY *>(&_poPeObject.SectionData()[_uiSectionIndex].vData[sOffset]);
				//AddResourceDesc( ptviTemp, (*pirdResDir), _poPeObject, sOffset + _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset );
				AddResourceTree( _tlTree, hItem, pirdResDir, _uiSectionIndex, _poPeObject, _uiLevel + 1 );
			}
		}
		else {
			size_t sOffset = _pirdeEntry->Data;
			if ( sOffset + sizeof( MX_IMAGE_RESOURCE_DATA_ENTRY ) <= _poPeObject.SectionData()[_uiSectionIndex].vData.size() ) {
				const MX_IMAGE_RESOURCE_DATA_ENTRY * pirdResDir = reinterpret_cast<const MX_IMAGE_RESOURCE_DATA_ENTRY *>(&_poPeObject.SectionData()[_uiSectionIndex].vData[sOffset]);
				uiOffset = _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset + sOffset;


				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B4404A69_OffsetToData );
					TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), uiOffset, _tiParent );
					HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
					if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_805143DD_Data_pointer_ ).c_str(), MW_PE_DESC ) ) { return false; }

					MX_PRINT_FILE_OFFSET( wValue, uiOffset, pirdResDir->OffsetToData, swsTemp );
					if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


					ssCString.SecureClear();
					_poPeObject.RelocAddressToStringwithSection( pirdResDir->OffsetToData, ssCString );
					if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
					ssRaw.SecureClear();
					CUtilities::MW_HEX_PRINT( &pirdResDir->OffsetToData, sizeof( pirdResDir->OffsetToData ), ssRaw );
					if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
				}

				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_57F28B54_Size );
					TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), sOffset, _tiParent );
					HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
					if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_469DC0E0_Size_of_the_resource_ ).c_str(), MW_PE_DESC ) ) { return false; }

					MW_STANDARD_DATA_PRINT( Size );
				}

				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_6CD26DB4_Code_page_ );
					TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), sOffset, _tiParent );
					HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
					
					MX_PRINT_FILE_OFFSET( wValue, uiOffset, pirdResDir->OffsetToData, swsTemp );
					if ( !_tlTree.SetItemText( hItem, wValue, MW_PE_OFFSET ) ) { return false; }


					ssCString.SecureClear();
					CSecureString sDesc;
					if ( CCodePages::CodePageToString( pirdResDir->CodePage, ssCString, sDesc ) ) {
						ssCString += " (";
						CUtilities::ToUnsigned( pirdResDir->CodePage, ssCString );
						ssCString += ')';
					}
					else {
						CUtilities::ToUnsigned( pirdResDir->CodePage, ssCString );
						sDesc = mx::CStringDecoder::DecodeToString( _T_LEN_6CD26DB4_Code_page_ );
					}
					if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssCString ).c_str(), MW_PE_VALUE ) ) { return false; }
					if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( sDesc ).c_str(), MW_PE_DESC ) ) { return false; }

					

					ssRaw.SecureClear();
					CUtilities::MW_HEX_PRINT( &pirdResDir->CodePage, sizeof( pirdResDir->CodePage ), ssRaw );
					if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( ssRaw ).c_str(), MW_PE_BYTES ) ) { return false; }
				}

				{
					swsTemp = mx::CStringDecoder::DecodeToWString( _T_LEN_B4D48994_Reserved );
					TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), sOffset, _tiParent );
					HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
					if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_F9026196_Reserved_ ).c_str(), MW_PE_DESC ) ) { return false; }

					MW_STANDARD_DATA_PRINT( Reserved );
				}

			}
		}

		return true;
#undef MW_STANDARD_DATA_PRINT
	}

	// Decodes an RT_STRING resource.
	bool CPeWorksWindow::DecodeString( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject ) {
		if ( _erResource.vResourceData.size() ) {
			// Block ID is level-2 NameId under RT_STRING; needed to compute the global String ID.
			uint32_t ui32BlockId = 0;
			if ( _erResource.vDirEntries.size() >= 2 ) {
				ui32BlockId = _erResource.vDirEntries[1].NameId;
			}


			const uint8_t * pui8Cur = _erResource.vResourceData.data();
			const uint8_t * pui8End = pui8Cur + _erResource.vResourceData.size();

			// Each block contains up to 16 UTF-16 strings.
			uint32_t ui32BaseId = ui32BlockId ? ((ui32BlockId - 1U) << 4) : 0U;

			CSecureWString swsTemp;
			{
				swsTemp = CreateResourceNameString( _erResource, _poPeObject );
				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
				_tiParent = _tlTree.InsertItem( &isInsertMe );
			}
			

			for ( uint32_t I = 0; I < 16; ++I ) {
				if ( pui8Cur + sizeof( uint16_t ) > pui8End ) { break; }

				uint16_t ui16Len = (*reinterpret_cast<const uint16_t *>(pui8Cur));
				pui8Cur += sizeof( uint16_t );

				if ( ui16Len == 0 ) { continue; }

				size_t stBytes = static_cast<size_t>(ui16Len) * sizeof( wchar_t );
				if ( pui8Cur + stBytes > pui8End ) { break; }

				swsTemp.SecureClear();
				const wchar_t * pwcCur = reinterpret_cast<const wchar_t *>(pui8Cur);
				swsTemp.assign( pwcCur, pwcCur + ui16Len );
				pui8Cur += stBytes;

				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( L"", -1, _tiParent );
				HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
				if ( !_tlTree.SetItemText( hItem, swsTemp.c_str(), MW_PE_VALUE ) ) { return false; }
			}

		}
		return true;
	}

	// Decodes an RT_VERSION resource.
	bool CPeWorksWindow::DecodeVersion( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject ) {
		CSecureWString swsTemp;
		
		// Print version information.
		struct MX_LANG_AND_CODEPAGE {
			WORD wLanguage;
			WORD wCodePage;
		} * placTranslate;
		if ( _erResource.vResourceData.size() ) {
			{
				swsTemp = CreateResourceNameString( _erResource, _poPeObject );
				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
				_tiParent = _tlTree.InsertItem( &isInsertMe );
				//if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_805143DD_Data_pointer_ ).c_str(), MW_PE_DESC ) ) { return false; }
			}
			
			UINT uiTranLen = 0;
			if ( ::VerQueryValueW( &_erResource.vResourceData[0], 
				mx::CStringDecoder::DecodeToWString( _T_LEN_0B68E21B___VarFileInfo__Translation ).c_str(),
				reinterpret_cast<LPVOID *>(&placTranslate),
				&uiTranLen ) ) {

				for ( size_t J = 0; J < (uiTranLen / sizeof( MX_LANG_AND_CODEPAGE )); J++ ) {
					UINT uiFinalLen = 0;
					wchar_t * pwcResult;
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_A6E8F47C_Comments );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_5E06B2C2_Additional_information_that_should_be_displayed_for_diagnostic_purposes_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_3115C37D_CompanyName );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E16635D5_Company_that_produced_the_file___for_example_____Microsoft_Corporation____or____Standard_Microsystems_Corporation__Inc_____This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_B91EDAA1_FileDescription );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_F7CD5803_File_description_to_be_presented_to_users__This_string_may_be_displayed_in_a_list_box_when_the_user_is_choosing_files_to_install___for_example_____Keyboard_Driver_for_AT_Style_Keyboards_____This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_B719A4B4_FileVersion );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_2DEB7619_Version_number_of_the_file___for_example_____3_10____or____5_00_RC2_____This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_4828FEFB_InternalName );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_3851A6C7_Internal_name_of_the_file__if_one_exists___for_example__a_module_name_if_the_file_is_a_dynamic_link_library__If_the_file_has_no_internal_name__this_string_should_be_the_original_filename__without_extension__This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_F319DD29_LegalCopyright );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_0D1FCEC4_Copyright_notices_that_apply_to_the_file__This_should_include_the_full_text_of_all_notices__legal_symbols__copyright_dates__and_so_on__This_string_is_optional_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_65795EB1_LegalTrademarks );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_5BD3D97F_Trademarks_and_registered_trademarks_that_apply_to_the_file__This_should_include_the_full_text_of_all_notices__legal_symbols__trademark_numbers__and_so_on__This_string_is_optional_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_208ABFC4_OriginalFilename );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_5572F2DA_Original_name_of_the_file__not_including_a_path__This_information_enables_an_application_to_determine_whether_a_file_has_been_renamed_by_a_user__The_format_of_the_name_depends_on_the_file_system_for_which_the_file_was_created__This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_A9B70282_PrivateBuild );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_F39E42BB_Information_about_a_private_version_of_the_file___for_example_____Built_by_TESTER1_on__TESTBED_____This_string_should_be_present_only_if_VS_FF_PRIVATEBUILD_is_specified_in_the_fileflags_parameter_of_the_root_block_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_D5C9130A_ProductName );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_580B70A2_Name_of_the_product_with_which_the_file_is_distributed__This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_268A34A0_ProductVersion );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_99215C51_Version_of_the_product_with_which_the_file_is_distributed___for_example_____3_10____or____5_00_RC2_____This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
					swsTemp.SecureClear();
					swsTemp = CreateStringFileInfoString( placTranslate[J].wLanguage, placTranslate[J].wCodePage, _T_LEN_BB227717_SpecialBuild );
					if ( ::VerQueryValueW( &_erResource.vResourceData[0],
						swsTemp.c_str(),
						reinterpret_cast<LPVOID *>(&pwcResult),
						&uiFinalLen ) ) {
						TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
						HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
						if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_924B47E9_Text_that_specifies_how_this_version_of_the_file_differs_from_the_standard_version___for_example_____Private_build_for_TESTER1_solving_mouse_problems_on_M250_and_M250E_computers_____This_string_should_be_present_only_if_VS_FF_SPECIALBUILD_is_specified_in_the_fileflags_parameter_of_the_root_block_ ).c_str(), MW_PE_DESC ) ) { return false; }
						if ( !_tlTree.SetItemText( hItem, pwcResult, MW_PE_VALUE ) ) { return false; }
					}
				}
			}
		}
		return true;
	}

	// Creates a StringFileInfo\LAND_CODEPAGE\%S string.
	CSecureWString CPeWorksWindow::CreateStringFileInfoString( WORD _wLang, WORD _wCodePage, const char * _pcEncodedString, size_t _sLen ) {
		std::vector<wchar_t> vBuffer;
		try { vBuffer.resize( _T_MAX_LEN * 3 ); }
		catch ( const std::bad_alloc /*& _eE*/ ) { return CSecureWString(); }

		CSecureWString swsFormat = _DEC_WS_E8883E36___StringFileInfo + _DEC_WS_CE7D2016____04x_04x__ + mx::CStringDecoder::DecodeToWString( _pcEncodedString, _sLen );
		if ( SUCCEEDED( ::StringCchPrintfW( &vBuffer[0], vBuffer.size(),
			(_DEC_WS_E8883E36___StringFileInfo + _DEC_WS_CE7D2016____04x_04x__ + mx::CStringDecoder::DecodeToWString( _pcEncodedString, _sLen )).c_str(),
			_wLang,
			_wCodePage ) ) ) {
			CSecureWString swRet = &vBuffer[0];
			for ( size_t I = vBuffer.size(); I--; ) {
				vBuffer[I] = 0;
			}
			return swRet;
		}
		return CSecureWString();
	}

	// Decodes an RT_MANIFEST resource.
	bool CPeWorksWindow::DecodeManifest( lsw::CTreeListView &_tlTree, HTREEITEM _tiParent, const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject ) {
		if ( _erResource.vResourceData.size() ) {
			CSecureWString swsTemp;
			{
				swsTemp = CreateResourceNameString( _erResource, _poPeObject );
				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
				_tiParent = _tlTree.InsertItem( &isInsertMe );
				//if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_805143DD_Data_pointer_ ).c_str(), MW_PE_DESC ) ) { return false; }
			}
			swsTemp.SecureClear();
			std::vector<CSecureString> vLines = CUtilities::StringToLines( std::string( reinterpret_cast<const char *>(&_erResource.vResourceData[0]), _erResource.vResourceData.size() ) );
			for ( size_t I = 0; I < vLines.size(); ++I ) {

				TVINSERTSTRUCTW isInsertMe = lsw::CTreeListView::DefaultItemLParam( swsTemp.c_str(), -1, _tiParent );
				HTREEITEM hItem = _tlTree.InsertItem( &isInsertMe );
				//if ( !_tlTree.SetItemText( hItem, mx::CStringDecoder::DecodeToWString( _T_LEN_E16635D5_Company_that_produced_the_file___for_example_____Microsoft_Corporation____or____Standard_Microsystems_Corporation__Inc_____This_string_is_required_ ).c_str(), MW_PE_DESC ) ) { return false; }
				if ( !_tlTree.SetItemText( hItem, ee::CExpEval::StringToWString( vLines[I] ).c_str(), MW_PE_VALUE ) ) { return false; }
			}
		}
		return true;

	}

	// Creates a resource name string given a directory stack.
	CSecureWString CPeWorksWindow::CreateResourceNameString( const CPeObject::MX_EXTRACTED_RESOURCE &_erResource, const mx::CPeObject &_poPeObject ) {
		CSecureString ssCString;

		ssCString.SecureClear();
		for ( size_t I = 0; I < _erResource.vDirEntries.size(); ++I ) {
			if ( _erResource.vDirEntries[I].NameId & 0x80000000 ) {
				uint32_t uiOffset;
				uint32_t uiIndex = _poPeObject.RelocAddrToRelocIndexAndOffset( _poPeObject.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress, uiOffset );
				//uiOffset = (_erResource.vDirEntries[I].NameId & 0x7FFFFFFF) + _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset;
				ssCString += '\"';
				_poPeObject.GetSizedWideString( (_erResource.vDirEntries[I].NameId & 0x7FFFFFFF) + _poPeObject.SectionData()[uiIndex].ui64RelocAddress, ssCString );
				ssCString += "\" (";
				CUtilities::ToHex( _erResource.vDirEntries[I].NameId, ssCString, 8 );
				ssCString += ')';
			}
			else {
				uint16_t uiId = _erResource.vDirEntries[I].NameId & 0xFFFF;
				if ( I > 0 || !CUtilities::ResourceTypeToString( uiId, ssCString ) ) {
					CUtilities::ToUnsigned( uiId, ssCString );
				}
				else {
					ssCString += " (";
					CUtilities::ToUnsigned( uiId, ssCString );
					ssCString += ')';
				}
			}
			ssCString += ", ";
			CUtilities::ToHex( _erResource.vDirEntries[I].Data, ssCString, 8 );

			ssCString += "\\";
		}
		return ee::CExpEval::StringToWString( ssCString );
	}

	// WM_CONTEXTMENU.
	CWidget::LSW_HANDLED CPeWorksWindow::ContextMenu( CWidget * _pwControl, INT _iX, INT _iY ) {
		const CPeFileView * pfvView = CurrentView();
		const bool bOverview = pfvView && pfvView->Overview() && _pwControl == pfvView->Overview() && pfvView->Page() == CPeFileView::MX_P_OVERVIEW;
		const bool bSections = pfvView && pfvView->SectionsPage() && _pwControl == pfvView->SectionsPage() && pfvView->Page() == CPeFileView::MX_P_SECTIONS;
		const bool bImports = pfvView && pfvView->ImportsPage() && _pwControl == pfvView->ImportsPage() && pfvView->Page() == CPeFileView::MX_P_IMPORTS;
		const bool bExports = pfvView && pfvView->ExportsPage() && _pwControl == pfvView->ExportsPage() && pfvView->Page() == CPeFileView::MX_P_EXPORTS;
		const bool bDependencies = pfvView && pfvView->DependenciesPage() && _pwControl == pfvView->DependenciesPage() && pfvView->Page() == CPeFileView::MX_P_DEPENDENCIES;
		const bool bDataDirs = pfvView && pfvView->DataDirectoriesPage() && _pwControl == pfvView->DataDirectoriesPage() && pfvView->Page() == CPeFileView::MX_P_DATA_DIRECTORIES;
		const bool bResources = pfvView && pfvView->ResourcesPage() && _pwControl == pfvView->ResourcesPage() && pfvView->Page() == CPeFileView::MX_P_RESOURCES;
		const bool bRelocations = pfvView && pfvView->RelocationsPage() && _pwControl == pfvView->RelocationsPage() && pfvView->Page() == CPeFileView::MX_P_RELOCATIONS;
		const bool bExceptions = pfvView && pfvView->ExceptionsPage() && _pwControl == pfvView->ExceptionsPage() && pfvView->Page() == CPeFileView::MX_P_EXCEPTIONS;
		const bool bLoadConfig = pfvView && pfvView->LoadConfigPage() && _pwControl == pfvView->LoadConfigPage() && pfvView->Page() == CPeFileView::MX_P_LOAD_CONFIG;
		const bool bDebug = pfvView && pfvView->DebugPage() && _pwControl == pfvView->DebugPage() && pfvView->Page() == CPeFileView::MX_P_DEBUG;
		const bool bTls = pfvView && pfvView->TlsPage() && _pwControl == pfvView->TlsPage() && pfvView->Page() == CPeFileView::MX_P_TLS;
		const bool bDisassembly = pfvView && pfvView->DisassemblyPage() && _pwControl == pfvView->DisassemblyPage() && pfvView->Page() == CPeFileView::MX_P_DISASSEMBLY;
		const bool bStrings = pfvView && pfvView->StringsPage() && _pwControl == pfvView->StringsPage() && pfvView->Page() == CPeFileView::MX_P_STRINGS;
		const bool bSignatures = pfvView && pfvView->SignaturesPage() && _pwControl == pfvView->SignaturesPage() && pfvView->Page() == CPeFileView::MX_P_SIGNATURES;
		const bool bEntropy = pfvView && pfvView->EntropyPage() && _pwControl == pfvView->EntropyPage() && pfvView->Page() == CPeFileView::MX_P_ENTROPY;
		const bool bRichHeader = pfvView && pfvView->RichHeaderPage() && _pwControl == pfvView->RichHeaderPage() && pfvView->Page() == CPeFileView::MX_P_RICH_HEADER;
		const bool bDotNet = pfvView && pfvView->DotNetPage() && _pwControl == pfvView->DotNetPage() && pfvView->Page() == CPeFileView::MX_P_DOTNET;
		const bool bValidation = pfvView && pfvView->ValidationPage() && _pwControl == pfvView->ValidationPage() && pfvView->Page() == CPeFileView::MX_P_VALIDATION;
		const bool bAddress = pfvView && pfvView->AddressConverterPage() && _pwControl == pfvView->AddressConverterPage() && pfvView->Page() == CPeFileView::MX_P_ADDRESS_CONVERTER;
		const bool bCoff = pfvView && pfvView->CoffPage() && _pwControl == pfvView->CoffPage() && pfvView->Page() == CPeFileView::MX_P_COFF;
		const bool bCompare = pfvView && pfvView->ComparePage() && _pwControl == pfvView->ComparePage() && pfvView->Page() == CPeFileView::MX_P_COMPARISON;
		if ( bOverview || bSections || bImports || bExports || bDependencies || bDataDirs || bResources || bRelocations || bExceptions || bLoadConfig || bDebug || bTls || bDisassembly || bStrings || bSignatures || bEntropy || bRichHeader || bDotNet || bValidation || bAddress || bCoff || bCompare ) {
			LSW_MENU_ITEM miMenuBar[] = {
				//bIsSeperator	dwId													bCheckable	bChecked	bEnabled	lpwcText, stTextLen												bSkip
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_PAGE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_5913FE21_Copy__Page_as_Text, _LEN_5913FE21 ),										FALSE },
			};
			const LSW_MENU_LAYOUT miMenus[] = {
				{
					MX_M_CONTEXT_MENU,
					0,
					0,
					std::size( miMenuBar ),
					miMenuBar
				},
			};
			mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
			plmLayout->CreatePopupMenuEx( this, miMenus, std::size( miMenus ), _iX, _iY );
			return LSW_H_HANDLED;
		}
		const bool bTree = pfvView && pfvView->Page() == CPeFileView::MX_P_STRUCTURE && pfvView->Tree() &&
			(_pwControl == pfvView->Tree() || _pwControl == pfvView);
		if ( bTree || (_pwControl && _pwControl->Id() == CPeWorksLayout::MX_PEW_TABS && StructureShown()) ) {
			bool bExpSel = CurTabAnySelectedHasUnexpandedChildren();
			bool bExpAll = CurTabAnyHasUnexpandedChildren();
			bool bColSel = CurTabAnySelectedHasExpandedChildren();
			bool bColAll = CurTabAnyHasExpandedChildren();
			LSW_MENU_ITEM miMenuBar[] = {
				//bIsSeperator	dwId													bCheckable	bChecked	bEnabled	lpwcText, stTextLen												bSkip
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_FIELD,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_05239A67_Copy__Field, _LEN_05239A67 ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_VALUE,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_43A1870B_Copy__Value, _LEN_43A1870B ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_OFFSET,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_EF323132_Copy__Offset, _LEN_EF323132 ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_BYTES,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_C928AB0C_Copy__Raw_Bytes, _LEN_C928AB0C ),		FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_DESC,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_03939D2C_Copy__Desc, _LEN_03939D2C ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_ALL,						FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_9B7D368F_Copy_A_ll, _LEN_9B7D368F ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_FIELD_VALUE,				FALSE,		FALSE,		TRUE,		MW_MENU_TXT( _T_E9B5F487_Copy_F_ield__Value, _LEN_E9B5F487 ),	FALSE },
				{ TRUE,			0,														FALSE,		FALSE,		TRUE,		nullptr,														FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_EXPAND_SELECTED,			FALSE,		FALSE,		bExpSel,	MW_MENU_TXT( _T_BBEDF334_Expand_Selec_ted, _LEN_BBEDF334 ),		FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_EXPAND_ALL,					FALSE,		FALSE,		bExpAll,	MW_MENU_TXT( _T_465B3E6C_E_xpand_All, _LEN_465B3E6C ),			FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_COLLAPSE_SELECTED,			FALSE,		FALSE,		bColSel,	MW_MENU_TXT( _T_89E206F0_C_ollapse_Selected, _LEN_89E206F0 ),	FALSE },
				{ FALSE,		CPeWorksLayout::MX_PEW_COPY_COLLAPSE_ALL,				FALSE,		FALSE,		bColAll,	MW_MENU_TXT( _T_99D9F557__Collapse_All, _LEN_99D9F557 ),		FALSE },
			};

			const LSW_MENU_LAYOUT miMenus[] = {
				{
					MX_M_CONTEXT_MENU,
					0,
					0,
					std::size( miMenuBar ),
					miMenuBar
				},
				/*{
					MX_MWMI_MENU_FILE,
					MX_MWMI_MENU_BAR,
					MX_MWMI_FILE,
					std::size( m_miFileMenu ),
					m_miFileMenu
				},*/
			};
			mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
			plmLayout->CreatePopupMenuEx( this, miMenus, std::size( miMenus ), _iX, _iY );
		}
		return lsw::CMainWindow::ContextMenu( _pwControl, _iX, _iY );
	}

	// Informs tha a child tab closed one of it headers.
	void CPeWorksWindow::ChildTabClosed( CWidget * _pwChild, INT _iTab ) {
		//CTab * ptTab = reinterpret_cast<CTab *>(_pwChild);
		if ( _iTab < m_vTabs.size() ) {
			delete m_vTabs[_iTab].ppoPeObject;
			m_vTabs.erase( m_vTabs.begin() + _iTab );
		}
		UpdateToolbar();
	}

	// Copies all of the given field in the current tab.
	bool CPeWorksWindow::CopyAny( INT _iIdx, bool _bCopyHidden ) {
		CTab * ptTab = GetTab();
		if ( !ptTab ) { return false; }

		int iSel = ptTab->GetCurSel();
		if ( iSel >= m_vTabs.size() ) { return false; }
		if ( !m_vTabs[iSel].ptWidget ) { return false; }
		std::vector<HTREEITEM> vItems;
		m_vTabs[iSel].ptWidget->GatherSelected( vItems, _bCopyHidden );
		CSecureWString swsString, swsTmp;
		for ( size_t I = 0; I < vItems.size(); ++I ) {
			if ( !m_vTabs[iSel].ptWidget->GetItemText( vItems[I], _iIdx, swsTmp ) ) { return false; }
			if ( swsString.size() ) {
				swsString.push_back( L'\r' );
				swsString.push_back( L'\n' );
			}
			swsString.append( swsTmp );
		}

		if ( swsString.size() ) {
			lsw::LSW_CLIPBOARD cbClipBoard( Wnd(), true );
			cbClipBoard.SetText( swsString.c_str(), swsString.size() );
		}
		return true;
	}

	// Copies all of the Field fields in the current tab.
	bool CPeWorksWindow::CopyField( bool _bCopyHidden ) {
		return CopyAny( MW_PE_FIELD, _bCopyHidden );
	}

	// Copies all of the Value fields in the current tab.
	bool CPeWorksWindow::CopyValue( bool _bCopyHidden ) {
		return CopyAny( MW_PE_VALUE, _bCopyHidden );
	}

	// Copies all of the Offset fields in the current tab.
	bool CPeWorksWindow::CopyOffset( bool _bCopyHidden ) {
		return CopyAny( MW_PE_OFFSET, _bCopyHidden );
	}

	// Copies all of the Raw Bytes fields in the current tab.
	bool CPeWorksWindow::CopyBytes( bool _bCopyHidden ) {
		return CopyAny( MW_PE_BYTES, _bCopyHidden );
	}

	// Copies all of the Description fields in the current tab.
	bool CPeWorksWindow::CopyDesc( bool _bCopyHidden ) {
		return CopyAny( MW_PE_DESC, _bCopyHidden );
	}

	// Copies all of the fields in the current tab.
	bool CPeWorksWindow::CopyAll( bool _bCopyHidden ) {
		CTab * ptTab = GetTab();
		if ( !ptTab ) { return false; }

		if ( ptTab->GetCurSel() >= m_vTabs.size() ) { return false; }
		if ( !m_vTabs[ptTab->GetCurSel()].ptWidget ) { return false; }
		std::vector<HTREEITEM> vItems;
		m_vTabs[ptTab->GetCurSel()].ptWidget->GatherSelected( vItems, _bCopyHidden );
		CSecureWString swsString, swsTmp;
		for ( size_t I = 0; I < vItems.size(); ++I ) {
			if ( swsString.size() ) {
				swsString.push_back( L'\r' );
				swsString.push_back( L'\n' );
			}
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_FIELD, swsTmp ) ) { return false; }
			swsString.append( swsTmp );

			swsString.push_back( L'\t' );
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_VALUE, swsTmp ) ) { return false; }
			swsString.append( swsTmp );

			swsString.push_back( L'\t' );
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_OFFSET, swsTmp ) ) { return false; }
			swsString.append( swsTmp );

			swsString.push_back( L'\t' );
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_BYTES, swsTmp ) ) { return false; }
			swsString.append( swsTmp );

			swsString.push_back( L'\t' );
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_DESC, swsTmp ) ) { return false; }
			swsString.append( swsTmp );
		}

		if ( swsString.size() ) {
			lsw::LSW_CLIPBOARD cbClipBoard( Wnd(), true );
			cbClipBoard.SetText( swsString.c_str(), swsString.size() );
		}
		return true;
	}

	// Copies all of the Field and Value fields in the format "Field: Format".
	bool CPeWorksWindow::CopyFieldValue( bool _bCopyHidden ) {
		CTab * ptTab = GetTab();
		if ( !ptTab ) { return false; }

		if ( ptTab->GetCurSel() >= m_vTabs.size() ) { return false; }
		if ( !m_vTabs[ptTab->GetCurSel()].ptWidget ) { return false; }
		std::vector<HTREEITEM> vItems;
		m_vTabs[ptTab->GetCurSel()].ptWidget->GatherSelected( vItems, _bCopyHidden );
		CSecureWString swsString, swsTmp;
		for ( size_t I = 0; I < vItems.size(); ++I ) {
			if ( swsString.size() ) {
				swsString.push_back( L'\r' );
				swsString.push_back( L'\n' );
			}
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_FIELD, swsTmp ) ) { return false; }
			swsString.append( swsTmp );

			swsString.push_back( L':' );
			swsString.push_back( L'\t' );
			if ( !m_vTabs[ptTab->GetCurSel()].ptWidget->GetItemText( vItems[I], MW_PE_VALUE, swsTmp ) ) { return false; }
			swsString.append( swsTmp );
		}

		if ( swsString.size() ) {
			lsw::LSW_CLIPBOARD cbClipBoard( Wnd(), true );
			cbClipBoard.SetText( swsString.c_str(), swsString.size() );
		}
		return true;
	}

}	// namespace mx


#undef MX_PRINT_FILE_OFFSET
#undef MW_PE_FIELD
#undef MW_PE_VALUE
#undef MW_PE_OFFSET
#undef MW_PE_BYTES
#undef MW_PE_DESC

#undef MW_HEX_PRINT
