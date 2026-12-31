#include "MXPeFileView.h"

#include "../Layouts/MXLayoutManager.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

namespace mx {

	CPeFileView::~CPeFileView() {
		if ( m_sSymbolListener ) {
			CSymbolManager::Instance().RemoveListener( m_sSymbolListener );
			m_sSymbolListener = 0;
		}
	}

	// == Functions.
	/**
	 * Creates the page list and the pages.  Must be called once, after the view is created.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the view exists.
	 * \return Returns true if the pages were created.
	 **/
	bool CPeFileView::Initialize( const CPeObject * _poPeObject ) {
		if ( m_pnlNav || !_poPeObject ) { return false; }
		m_ppoPeObject = _poPeObject;
		try {
			m_pnlNav = new( std::nothrow ) CPeNavList( ChildLayout( MX_CI_NAV, WS_TABSTOP | WS_VSCROLL ), this );
			if ( !m_pnlNav ) { return false; }

			std::vector<CPeNavList::MX_ITEM> vItems;
			auto fHeading = [&]( const CSecureWString &_swsText ) {
				CPeNavList::MX_ITEM iItem;
				iItem.swsText = _swsText;
				iItem.bHeading = true;
				iItem.bEnabled = false;
				vItems.push_back( iItem );
			};
			auto fItem = [&]( uint32_t _ui32Page, wchar_t _wcIcon, const CSecureWString &_swsText ) {
				CPeNavList::MX_ITEM iItem;
				iItem.ui32Id = _ui32Page;
				iItem.wcIcon = _wcIcon;
				iItem.swsText = _swsText;
				iItem.bEnabled = PageImplemented( _ui32Page );
				switch ( _ui32Page ) {
					case MX_P_SECTIONS : {
						iItem.swsBadge = CPeFormat::Dec( m_ppoPeObject->Sections().size() );
						break;
					}
					case MX_P_IMPORTS : {
						const uint64_t ui64Dlls = uint64_t( m_ppoPeObject->ImportDllCount() ) + m_ppoPeObject->DelayImportDllCount();
						if ( ui64Dlls ) { iItem.swsBadge = CPeFormat::Dec( ui64Dlls ); }
						break;
					}
					case MX_P_EXPORTS : {
						if ( m_ppoPeObject->ExportCount() ) { iItem.swsBadge = CPeFormat::Dec( m_ppoPeObject->ExportCount() ); }
						break;
					}
					case MX_P_DATA_DIRECTORIES : {
						uint64_t ui64Present = 0;
						for ( uint32_t I = 0; I < MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES; ++I ) {
							if ( m_ppoPeObject->HasDirectory( I ) ) { ++ui64Present; }
						}
						if ( ui64Present ) { iItem.swsBadge = CPeFormat::Dec( ui64Present ); }
						break;
					}
					default : {}
				}
				vItems.push_back( iItem );
			};
			fHeading( _DEC_WS_BA0ADBA4_FILE );
			fItem( MX_P_OVERVIEW, wchar_t( 0xE80F ), _DEC_WS_1EB5B3ED_Overview );
			fItem( MX_P_STRUCTURE, wchar_t( 0xE8FD ), _DEC_WS_A4158BF9_PE_Structure );
			fItem( MX_P_SECTIONS, wchar_t( 0xE8A9 ), _DEC_WS_D2E021CE_Sections );
			fItem( MX_P_DATA_DIRECTORIES, wchar_t( 0xE8B7 ), _DEC_WS_BEA255EA_Data_Directories );
			fHeading( _DEC_WS_644FA234_LINKING );
			fItem( MX_P_IMPORTS, wchar_t( 0xE896 ), _DEC_WS_B728D480_Imports );
			fItem( MX_P_EXPORTS, wchar_t( 0xE898 ), _DEC_WS_23932DDC_Exports );
			fItem( MX_P_DEPENDENCIES, wchar_t( 0xE71B ), _DEC_WS_F23EAB75_Dependencies );
			fItem( MX_P_RELOCATIONS, wchar_t( 0xE8AB ), _DEC_WS_8D744429_Relocations );
			fHeading( _DEC_WS_72C98D3B_CONTENTS );
			fItem( MX_P_RESOURCES, wchar_t( 0xE91B ), _DEC_WS_6D97690D_Resources );
			fItem( MX_P_STRINGS, wchar_t( 0xE8D2 ), _DEC_WS_7B275369_Strings );
			fItem( MX_P_ENTROPY, wchar_t( 0xE9D2 ), _DEC_WS_8E943FCA_Entropy_Analysis );
			fItem( MX_P_DISASSEMBLY, wchar_t( 0xE943 ), _DEC_WS_96E13B49_Disassembly );
			fHeading( _DEC_WS_8927A858_METADATA );
			fItem( MX_P_EXCEPTIONS, wchar_t( 0xE7BA ), _DEC_WS_213551C2_Exception_Table );
			fItem( MX_P_TLS, wchar_t( 0xE9F5 ), _DEC_WS_3A5A5F39_TLS );
			fItem( MX_P_LOAD_CONFIG, wchar_t( 0xE713 ), _DEC_WS_FFEF4E12_Load_Configuration );
			fItem( MX_P_DEBUG, wchar_t( 0xEBE8 ), _DEC_WS_8F1EEB0B_Debug_Information );
			fItem( MX_P_SIGNATURES, wchar_t( 0xE72E ), _DEC_WS_095750F7_Digital_Signatures );
			fItem( MX_P_RICH_HEADER, wchar_t( 0xE946 ), _DEC_WS_17E6C914_Rich_Header );
			fItem( MX_P_DOTNET, wchar_t( 0xE8F1 ), _DEC_WS_A9F06394__NET_Inspector );
			fHeading( _DEC_WS_1DAE1CC7_TOOLS );
			fItem( MX_P_ADDRESS_CONVERTER, wchar_t( 0xE895 ), _DEC_WS_D8124FEC_Address_Converter );
			fItem( MX_P_COMPARISON, wchar_t( 0xE8AB ), _DEC_WS_F6E0861B_File_Comparison );
			fItem( MX_P_VALIDATION, wchar_t( 0xE73E ), _DEC_WS_59F158BE_Validation );
			fItem( MX_P_COFF, wchar_t( 0xE7C3 ), _DEC_WS_CE45EA99_COFF_Inspector );
			m_pnlNav->SetItems( vItems );
			m_pnlNav->SetSelectedId( MX_P_OVERVIEW, false );
			m_pnlNav->SetOnSelect( [this]( uint32_t _ui32Page ) { SetPage( _ui32Page ); } );

			m_popOverview = new( std::nothrow ) CPeOverviewPage( ChildLayout( MX_CI_OVERVIEW, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_popOverview ) { return false; }

			mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
			LSW_WIDGET_LAYOUT wlTree = {};
			wlTree.ltType = LSW_LT_TREELISTVIEW;
			wlTree.wId = MX_CI_TREE;
			wlTree.bEnabled = TRUE;
			wlTree.dwWidth = 10;
			wlTree.dwHeight = 10;
			wlTree.dwStyle = WS_CHILDWINDOW | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_ALIGNLEFT;
			wlTree.dwStyleEx = LVS_EX_FULLROWSELECT;
			m_ptlvTree = static_cast<lsw::CTreeListView *>(plmLayout->CreateWidget( plmLayout->FixLayout( wlTree ), this, TRUE, NULL, 0 ));
			if ( !m_ptlvTree ) { return false; }
			m_ptlvTree->InitControl( m_ptlvTree->Wnd() );

			m_pspSections = new( std::nothrow ) CPeSectionsPage( ChildLayout( MX_CI_SECTIONS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pspSections ) { return false; }
			::ShowWindow( m_pspSections->Wnd(), SW_HIDE );

			m_pipImports = new( std::nothrow ) CPeImportsPage( ChildLayout( MX_CI_IMPORTS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pipImports ) { return false; }
			::ShowWindow( m_pipImports->Wnd(), SW_HIDE );

			m_pepExports = new( std::nothrow ) CPeExportsPage( ChildLayout( MX_CI_EXPORTS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pepExports ) { return false; }
			::ShowWindow( m_pepExports->Wnd(), SW_HIDE );

			m_pddpDataDirectories = new( std::nothrow ) CPeDataDirectoriesPage( ChildLayout( MX_CI_DATA_DIRECTORIES, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pddpDataDirectories ) { return false; }
			::ShowWindow( m_pddpDataDirectories->Wnd(), SW_HIDE );

			m_prpResources = new( std::nothrow ) CPeResourcesPage( ChildLayout( MX_CI_RESOURCES, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_prpResources ) { return false; }
			::ShowWindow( m_prpResources->Wnd(), SW_HIDE );

			m_prpRelocations = new( std::nothrow ) CPeRelocationsPage( ChildLayout( MX_CI_RELOCATIONS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_prpRelocations ) { return false; }
			::ShowWindow( m_prpRelocations->Wnd(), SW_HIDE );

			m_pepExceptions = new( std::nothrow ) CPeExceptionsPage( ChildLayout( MX_CI_EXCEPTIONS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pepExceptions ) { return false; }
			::ShowWindow( m_pepExceptions->Wnd(), SW_HIDE );

			m_plcpLoadConfig = new( std::nothrow ) CPeLoadConfigPage( ChildLayout( MX_CI_LOAD_CONFIG, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_plcpLoadConfig ) { return false; }
			::ShowWindow( m_plcpLoadConfig->Wnd(), SW_HIDE );

			m_pdpDebug = new( std::nothrow ) CPeDebugPage( ChildLayout( MX_CI_DEBUG, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pdpDebug ) { return false; }
			::ShowWindow( m_pdpDebug->Wnd(), SW_HIDE );

			m_ptpTls = new( std::nothrow ) CPeTlsPage( ChildLayout( MX_CI_TLS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_ptpTls ) { return false; }
			::ShowWindow( m_ptpTls->Wnd(), SW_HIDE );

			m_pdpDisassembly = new( std::nothrow ) CPeDisassemblyPage( ChildLayout( MX_CI_DISASSEMBLY, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pdpDisassembly ) { return false; }
			::ShowWindow( m_pdpDisassembly->Wnd(), SW_HIDE );

			m_pspStrings = new( std::nothrow ) CPeStringsPage( ChildLayout( MX_CI_STRINGS, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pspStrings ) { return false; }
			::ShowWindow( m_pspStrings->Wnd(), SW_HIDE );
			m_pspStrings->SetOnScanned( [this]() {
				if ( m_pnlNav && m_pspStrings ) {
					const size_t sCount = m_pspStrings->BadgeCount();
					m_pnlNav->SetBadge( MX_P_STRINGS, sCount == SIZE_MAX ? CSecureWString() : CPeFormat::Dec( sCount ) );
				}
			} );

			m_pspSignatures = new( std::nothrow ) CPeSignaturesPage( ChildLayout( MX_CI_SIGNATURES, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pspSignatures ) { return false; }
			::ShowWindow( m_pspSignatures->Wnd(), SW_HIDE );

			m_pepEntropy = new( std::nothrow ) CPeEntropyPage( ChildLayout( MX_CI_ENTROPY, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pepEntropy ) { return false; }
			::ShowWindow( m_pepEntropy->Wnd(), SW_HIDE );

			m_prhpRichHeader = new( std::nothrow ) CPeRichHeaderPage( ChildLayout( MX_CI_RICH_HEADER, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_prhpRichHeader ) { return false; }
			::ShowWindow( m_prhpRichHeader->Wnd(), SW_HIDE );

			m_pdnpDotNet = new( std::nothrow ) CPeDotNetPage( ChildLayout( MX_CI_DOTNET, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pdnpDotNet ) { return false; }
			::ShowWindow( m_pdnpDotNet->Wnd(), SW_HIDE );

			m_pvpValidation = new( std::nothrow ) CPeValidationPage( ChildLayout( MX_CI_VALIDATION, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pvpValidation ) { return false; }
			::ShowWindow( m_pvpValidation->Wnd(), SW_HIDE );

			m_pacpAddress = new( std::nothrow ) CPeAddressConverterPage( ChildLayout( MX_CI_ADDRESS_CONVERTER, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pacpAddress ) { return false; }
			::ShowWindow( m_pacpAddress->Wnd(), SW_HIDE );

			m_pcpCoff = new( std::nothrow ) CPeCoffPage( ChildLayout( MX_CI_COFF, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pcpCoff ) { return false; }
			::ShowWindow( m_pcpCoff->Wnd(), SW_HIDE );

			m_pcpCompare = new( std::nothrow ) CPeComparePage( ChildLayout( MX_CI_COMPARISON, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pcpCompare ) { return false; }
			::ShowWindow( m_pcpCompare->Wnd(), SW_HIDE );

			m_pdpDependencies = new( std::nothrow ) CPeDependenciesPage( ChildLayout( MX_CI_DEPENDENCIES, WS_TABSTOP | WS_VSCROLL | WS_CLIPCHILDREN ), this );
			if ( !m_pdpDependencies ) { return false; }
			::ShowWindow( m_pdpDependencies->Wnd(), SW_HIDE );
			m_pdpDependencies->SetOnAnalyzed( [this]() {
				if ( m_pnlNav && m_pdpDependencies ) {
					const size_t sCount = m_pdpDependencies->UniqueCount();
					m_pnlNav->SetBadge( MX_P_DEPENDENCIES, sCount == SIZE_MAX ? CSecureWString() : CPeFormat::Dec( sCount ) );
				}
			} );

			m_popOverview->SetPeObject( m_ppoPeObject );
			m_pspSections->SetPeObject( m_ppoPeObject );
			m_pipImports->SetPeObject( m_ppoPeObject );
			m_pepExports->SetPeObject( m_ppoPeObject );
			m_pdpDependencies->SetPeObject( m_ppoPeObject );
			m_pddpDataDirectories->SetPeObject( m_ppoPeObject );
			m_prpResources->SetPeObject( m_ppoPeObject );
			m_prpRelocations->SetPeObject( m_ppoPeObject );
			m_pepExceptions->SetPeObject( m_ppoPeObject );
			if ( m_pepExceptions->EntryCount() ) { m_pnlNav->SetBadge( MX_P_EXCEPTIONS, CPeFormat::Dec( m_pepExceptions->EntryCount() ) ); }
			m_plcpLoadConfig->SetPeObject( m_ppoPeObject );
			if ( m_plcpLoadConfig->LoadConfig().Present() ) { m_pnlNav->SetBadge( MX_P_LOAD_CONFIG, CPeFormat::Dec( m_plcpLoadConfig->StoredCount() ) ); }
			if ( !m_sSymbolListener ) {
				m_sSymbolListener = CSymbolManager::Instance().AddListener( [this]( const std::wstring &_wsImagePath ) {
					if ( m_pdpDebug ) { m_pdpDebug->SymbolsChanged( _wsImagePath ); }
					if ( m_pepExceptions ) { m_pepExceptions->SymbolsChanged( _wsImagePath ); }
					if ( m_ptpTls ) { m_ptpTls->SymbolsChanged( _wsImagePath ); }
				} );
			}
			m_pdpDebug->SetPeObject( m_ppoPeObject );
			if ( m_pdpDebug->DebugInfo().Entries().size() ) { m_pnlNav->SetBadge( MX_P_DEBUG, CPeFormat::Dec( m_pdpDebug->DebugInfo().Entries().size() ) ); }
			m_ptpTls->SetPeObject( m_ppoPeObject );
			m_pdpDisassembly->SetPeObject( m_ppoPeObject, &m_ptpTls->Tls(), &m_pepExceptions->Exceptions() );
			if ( m_pdpDisassembly->Places().size() ) { m_pnlNav->SetBadge( MX_P_DISASSEMBLY, CPeFormat::Dec( m_pdpDisassembly->Places().size() ) ); }
			m_pspStrings->SetPeObject( m_ppoPeObject );
			m_pspSignatures->SetPeObject( m_ppoPeObject );
			m_pepEntropy->SetPeObject( m_ppoPeObject );
			m_prhpRichHeader->SetPeObject( m_ppoPeObject );
			if ( m_prhpRichHeader->RichHeader().Present() ) { m_pnlNav->SetBadge( MX_P_RICH_HEADER, CPeFormat::Dec( m_prhpRichHeader->RichHeader().Entries().size() ) ); }
			m_pdnpDotNet->SetPeObject( m_ppoPeObject );
			if ( m_pdnpDotNet->DotNet().Present() ) { m_pnlNav->SetBadge( MX_P_DOTNET, CPeFormat::Dec( m_pdnpDotNet->DotNet().Rows( CPeDotNet::MX_T_TYPEDEF ) ) ); }
			m_pvpValidation->SetPeObject( m_ppoPeObject );
			m_pacpAddress->SetPeObject( m_ppoPeObject );
			m_pcpCoff->SetPeObject( m_ppoPeObject );
			if ( m_pcpCoff->Coff().HasSymbolTable() ) { m_pnlNav->SetBadge( MX_P_COFF, CPeFormat::Dec( m_pcpCoff->Coff().Symbols().size() ) ); }
			m_pcpCompare->SetPeObject( m_ppoPeObject );
			m_pvpValidation->SetOnFinished( [this]() {
				if ( !m_pnlNav || !m_pvpValidation || !m_pvpValidation->HasReport() ) { return; }
				const auto & rReport = m_pvpValidation->Report();
				const size_t sProblems = rReport.sCounts[CPeValidation::MX_S_ERROR] + rReport.sCounts[CPeValidation::MX_S_WARNING];
				m_pnlNav->SetBadge( MX_P_VALIDATION, sProblems ? CPeFormat::Dec( sProblems ) : CSecureWString( 1, wchar_t( 0x2713 ) ) );
			} );
			if ( m_pspSignatures->Signatures().Present() ) { m_pnlNav->SetBadge( MX_P_SIGNATURES, CPeFormat::Dec( m_pspSignatures->Signatures().Signatures().size() ) ); }
			if ( m_ptpTls->Tls().Present() ) { m_pnlNav->SetBadge( MX_P_TLS, CPeFormat::Dec( m_ptpTls->Tls().CallbackCount() ) ); }
			if ( m_prpRelocations->FixupCount() ) { m_pnlNav->SetBadge( MX_P_RELOCATIONS, CPeFormat::Dec( m_prpRelocations->FixupCount() ) ); }
			if ( m_prpResources->EntryCount() ) { m_pnlNav->SetBadge( MX_P_RESOURCES, CPeFormat::Dec( m_prpResources->EntryCount() ) ); }
		}
		catch ( ... ) { return false; }
		Layout();
		SetPage( MX_P_OVERVIEW );
		return true;
	}

	/**
	 * Shows a page.
	 *
	 * \param _ui32Page The page (MX_PAGES).
	 * \param _bFocus If true, the page receives the keyboard focus.
	 * \return Returns false if the page is not implemented.
	 **/
	bool CPeFileView::SetPage( uint32_t _ui32Page, bool _bFocus ) {
		if ( !PageImplemented( _ui32Page ) ) { return false; }
		const bool bChanged = _ui32Page != m_ui32Page;
		m_ui32Page = _ui32Page;
		if ( m_pnlNav ) { m_pnlNav->SetSelectedId( _ui32Page, false ); }
		if ( m_popOverview ) { ::ShowWindow( m_popOverview->Wnd(), _ui32Page == MX_P_OVERVIEW ? SW_SHOW : SW_HIDE ); }
		if ( m_ptlvTree ) { ::ShowWindow( m_ptlvTree->Wnd(), _ui32Page == MX_P_STRUCTURE ? SW_SHOW : SW_HIDE ); }
		if ( m_pspSections ) { ::ShowWindow( m_pspSections->Wnd(), _ui32Page == MX_P_SECTIONS ? SW_SHOW : SW_HIDE ); }
		if ( m_pipImports ) { ::ShowWindow( m_pipImports->Wnd(), _ui32Page == MX_P_IMPORTS ? SW_SHOW : SW_HIDE ); }
		if ( m_pepExports ) { ::ShowWindow( m_pepExports->Wnd(), _ui32Page == MX_P_EXPORTS ? SW_SHOW : SW_HIDE ); }
		if ( m_pddpDataDirectories ) { ::ShowWindow( m_pddpDataDirectories->Wnd(), _ui32Page == MX_P_DATA_DIRECTORIES ? SW_SHOW : SW_HIDE ); }
		if ( m_prpResources ) { ::ShowWindow( m_prpResources->Wnd(), _ui32Page == MX_P_RESOURCES ? SW_SHOW : SW_HIDE ); }
		if ( m_prpRelocations ) { ::ShowWindow( m_prpRelocations->Wnd(), _ui32Page == MX_P_RELOCATIONS ? SW_SHOW : SW_HIDE ); }
		if ( m_pepExceptions ) { ::ShowWindow( m_pepExceptions->Wnd(), _ui32Page == MX_P_EXCEPTIONS ? SW_SHOW : SW_HIDE ); }
		if ( m_plcpLoadConfig ) { ::ShowWindow( m_plcpLoadConfig->Wnd(), _ui32Page == MX_P_LOAD_CONFIG ? SW_SHOW : SW_HIDE ); }
		if ( m_pdpDebug ) { ::ShowWindow( m_pdpDebug->Wnd(), _ui32Page == MX_P_DEBUG ? SW_SHOW : SW_HIDE ); }
		if ( m_ptpTls ) { ::ShowWindow( m_ptpTls->Wnd(), _ui32Page == MX_P_TLS ? SW_SHOW : SW_HIDE ); }
		if ( m_pdpDisassembly ) { ::ShowWindow( m_pdpDisassembly->Wnd(), _ui32Page == MX_P_DISASSEMBLY ? SW_SHOW : SW_HIDE ); }
		if ( m_pspSignatures ) { ::ShowWindow( m_pspSignatures->Wnd(), _ui32Page == MX_P_SIGNATURES ? SW_SHOW : SW_HIDE ); }
		if ( m_pepEntropy ) {
			::ShowWindow( m_pepEntropy->Wnd(), _ui32Page == MX_P_ENTROPY ? SW_SHOW : SW_HIDE );
			if ( _ui32Page == MX_P_ENTROPY ) { m_pepEntropy->EnsureAnalyzed(); }
		}
		if ( m_prhpRichHeader ) { ::ShowWindow( m_prhpRichHeader->Wnd(), _ui32Page == MX_P_RICH_HEADER ? SW_SHOW : SW_HIDE ); }
		if ( m_pdnpDotNet ) { ::ShowWindow( m_pdnpDotNet->Wnd(), _ui32Page == MX_P_DOTNET ? SW_SHOW : SW_HIDE ); }
		if ( m_pvpValidation ) {
			::ShowWindow( m_pvpValidation->Wnd(), _ui32Page == MX_P_VALIDATION ? SW_SHOW : SW_HIDE );
			if ( _ui32Page == MX_P_VALIDATION ) { m_pvpValidation->EnsureValidated(); }
		}
		if ( m_pacpAddress ) { ::ShowWindow( m_pacpAddress->Wnd(), _ui32Page == MX_P_ADDRESS_CONVERTER ? SW_SHOW : SW_HIDE ); }
		if ( m_pcpCoff ) { ::ShowWindow( m_pcpCoff->Wnd(), _ui32Page == MX_P_COFF ? SW_SHOW : SW_HIDE ); }
		if ( m_pcpCompare ) { ::ShowWindow( m_pcpCompare->Wnd(), _ui32Page == MX_P_COMPARISON ? SW_SHOW : SW_HIDE ); }
		if ( m_pspStrings ) {
			::ShowWindow( m_pspStrings->Wnd(), _ui32Page == MX_P_STRINGS ? SW_SHOW : SW_HIDE );
			if ( _ui32Page == MX_P_STRINGS ) { m_pspStrings->EnsureScanned(); }
		}
		if ( m_pdpDependencies ) {
			::ShowWindow( m_pdpDependencies->Wnd(), _ui32Page == MX_P_DEPENDENCIES ? SW_SHOW : SW_HIDE );
			if ( _ui32Page == MX_P_DEPENDENCIES ) { m_pdpDependencies->EnsureAnalyzed(); }
		}
		if ( _bFocus ) {
			if ( _ui32Page == MX_P_OVERVIEW && m_popOverview ) { ::SetFocus( m_popOverview->Wnd() ); }
			else if ( _ui32Page == MX_P_STRUCTURE && m_ptlvTree ) { ::SetFocus( m_ptlvTree->Wnd() ); }
			else if ( _ui32Page == MX_P_SECTIONS && m_pspSections ) { ::SetFocus( m_pspSections->Wnd() ); }
			else if ( _ui32Page == MX_P_IMPORTS && m_pipImports ) { ::SetFocus( m_pipImports->Wnd() ); }
			else if ( _ui32Page == MX_P_EXPORTS && m_pepExports ) { ::SetFocus( m_pepExports->Wnd() ); }
			else if ( _ui32Page == MX_P_DEPENDENCIES && m_pdpDependencies ) { ::SetFocus( m_pdpDependencies->Wnd() ); }
			else if ( _ui32Page == MX_P_DATA_DIRECTORIES && m_pddpDataDirectories ) { ::SetFocus( m_pddpDataDirectories->Wnd() ); }
			else if ( _ui32Page == MX_P_RESOURCES && m_prpResources ) { ::SetFocus( m_prpResources->Wnd() ); }
			else if ( _ui32Page == MX_P_RELOCATIONS && m_prpRelocations ) { ::SetFocus( m_prpRelocations->Wnd() ); }
			else if ( _ui32Page == MX_P_EXCEPTIONS && m_pepExceptions ) { ::SetFocus( m_pepExceptions->Wnd() ); }
			else if ( _ui32Page == MX_P_LOAD_CONFIG && m_plcpLoadConfig ) { ::SetFocus( m_plcpLoadConfig->Wnd() ); }
			else if ( _ui32Page == MX_P_DEBUG && m_pdpDebug ) { ::SetFocus( m_pdpDebug->Wnd() ); }
			else if ( _ui32Page == MX_P_TLS && m_ptpTls ) { ::SetFocus( m_ptpTls->Wnd() ); }
			else if ( _ui32Page == MX_P_DISASSEMBLY && m_pdpDisassembly ) { ::SetFocus( m_pdpDisassembly->Wnd() ); }
			else if ( _ui32Page == MX_P_STRINGS && m_pspStrings ) { ::SetFocus( m_pspStrings->Wnd() ); }
			else if ( _ui32Page == MX_P_SIGNATURES && m_pspSignatures ) { ::SetFocus( m_pspSignatures->Wnd() ); }
			else if ( _ui32Page == MX_P_ENTROPY && m_pepEntropy ) { ::SetFocus( m_pepEntropy->Wnd() ); }
			else if ( _ui32Page == MX_P_RICH_HEADER && m_prhpRichHeader ) { ::SetFocus( m_prhpRichHeader->Wnd() ); }
			else if ( _ui32Page == MX_P_DOTNET && m_pdnpDotNet ) { ::SetFocus( m_pdnpDotNet->Wnd() ); }
			else if ( _ui32Page == MX_P_VALIDATION && m_pvpValidation ) { ::SetFocus( m_pvpValidation->Wnd() ); }
			else if ( _ui32Page == MX_P_ADDRESS_CONVERTER && m_pacpAddress ) { m_pacpAddress->FocusInput(); }
			else if ( _ui32Page == MX_P_COFF && m_pcpCoff ) { ::SetFocus( m_pcpCoff->Wnd() ); }
			else if ( _ui32Page == MX_P_COMPARISON && m_pcpCompare ) { ::SetFocus( m_pcpCompare->Wnd() ); }
		}
		if ( bChanged && m_fOnPageChanged ) { m_fOnPageChanged(); }
		return true;
	}

	/**
	 * Positions the page list and the pages.
	 **/
	void CPeFileView::Layout() {
		const LSW_RECT rClient = ClientRect();
		const int iNav = NavWidth();
		const int iPageW = std::max( int( rClient.Width() ) - iNav, 0 );
		const int iH = int( rClient.Height() );
		if ( m_pnlNav ) { m_pnlNav->Place( 0, 0, iNav, iH ); }
		if ( m_popOverview ) { m_popOverview->Place( iNav, 0, iPageW, iH ); }
		if ( m_pspSections ) { m_pspSections->Place( iNav, 0, iPageW, iH ); }
		if ( m_pipImports ) { m_pipImports->Place( iNav, 0, iPageW, iH ); }
		if ( m_pepExports ) { m_pepExports->Place( iNav, 0, iPageW, iH ); }
		if ( m_pdpDependencies ) { m_pdpDependencies->Place( iNav, 0, iPageW, iH ); }
		if ( m_pddpDataDirectories ) { m_pddpDataDirectories->Place( iNav, 0, iPageW, iH ); }
		if ( m_prpResources ) { m_prpResources->Place( iNav, 0, iPageW, iH ); }
		if ( m_prpRelocations ) { m_prpRelocations->Place( iNav, 0, iPageW, iH ); }
		if ( m_pepExceptions ) { m_pepExceptions->Place( iNav, 0, iPageW, iH ); }
		if ( m_plcpLoadConfig ) { m_plcpLoadConfig->Place( iNav, 0, iPageW, iH ); }
		if ( m_pdpDebug ) { m_pdpDebug->Place( iNav, 0, iPageW, iH ); }
		if ( m_ptpTls ) { m_ptpTls->Place( iNav, 0, iPageW, iH ); }
		if ( m_pdpDisassembly ) { m_pdpDisassembly->Place( iNav, 0, iPageW, iH ); }
		if ( m_pspStrings ) { m_pspStrings->Place( iNav, 0, iPageW, iH ); }
		if ( m_pspSignatures ) { m_pspSignatures->Place( iNav, 0, iPageW, iH ); }
		if ( m_pepEntropy ) { m_pepEntropy->Place( iNav, 0, iPageW, iH ); }
		if ( m_prhpRichHeader ) { m_prhpRichHeader->Place( iNav, 0, iPageW, iH ); }
		if ( m_pdnpDotNet ) { m_pdnpDotNet->Place( iNav, 0, iPageW, iH ); }
		if ( m_pvpValidation ) { m_pvpValidation->Place( iNav, 0, iPageW, iH ); }
		if ( m_pacpAddress ) { m_pacpAddress->Place( iNav, 0, iPageW, iH ); }
		if ( m_pcpCoff ) { m_pcpCoff->Place( iNav, 0, iPageW, iH ); }
		if ( m_pcpCompare ) { m_pcpCompare->Place( iNav, 0, iPageW, iH ); }
		if ( m_ptlvTree ) { ::SetWindowPos( m_ptlvTree->Wnd(), NULL, iNav, 0, iPageW, iH, SWP_NOZORDER | SWP_NOACTIVATE ); }
	}

	/**
	 * Gets the width of the page list.
	 *
	 * \return Returns the width of the page list in pixels.
	 **/
	int CPeFileView::NavWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::min( Scale( 216 ), std::max( int( rClient.Width() ) * 2 / 5, Scale( 48 ) ) );
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeFileView::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		return LSW_H_CONTINUE;
	}

}	// namespace mx
