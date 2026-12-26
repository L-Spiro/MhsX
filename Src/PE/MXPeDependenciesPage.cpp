#include "MXPeDependenciesPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <deque>

namespace mx {

	namespace {

		/** The most rows the dependency tree shows. */
		const size_t													g_sMaxRows = 20000;

		/** The ID of the timer that polls the worker thread. */
		const UINT_PTR													g_uiptrTimer = 0x4450;

		/** The machines offered by the environment panel. */
		const uint16_t													g_ui16Machines[5] = { 0, MX_IMAGE_FILE_MACHINE_I386, MX_IMAGE_FILE_MACHINE_AMD64, MX_IMAGE_FILE_MACHINE_ARM64, MX_IMAGE_FILE_MACHINE_ARMNT };

		/**
		 * Appends a carriage return and a line feed.
		 *
		 * \param _swsText The text to which to append.
		 **/
		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		/**
		 * Appends " -> " (with an arrow) to a string.
		 *
		 * \param _swsText The text to which to append.
		 **/
		void															AppendArrow( CSecureWString &_swsText ) {
			_swsText.push_back( L' ' );
			_swsText.push_back( wchar_t( 0x2192 ) );
			_swsText.push_back( L' ' );
		}

		/**
		 * Gets the horizontal ellipsis as a string.
		 *
		 * \return Returns the ellipsis.
		 **/
		CSecureWString													Ellipsis() {
			return CSecureWString( 1, wchar_t( 0x2026 ) );
		}

	}	// namespace

	CPeDependenciesPage::~CPeDependenciesPage() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
	}

	// == Functions.
	/**
	 * Sets the PE file.  The analysis starts the first time EnsureAnalyzed() is called.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeDependenciesPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_wsPath = m_ppoPeObject->GetPath();
			if ( !m_ptTable && !CreateChildren() ) { return false; }
			m_swsSubtitle = _DEC_WS_FA17A6EA_Not_analyzed_yet;
			Rebuild();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Starts the analysis if it has not been started yet.
	 **/
	void CPeDependenciesPage::EnsureAnalyzed() {
		if ( m_bStarted ) { return; }
		StartAnalysis();
	}

	/**
	 * Gets the number of unique dependencies found by the last analysis.
	 *
	 * \return Returns the number of modules other than the analyzed file, or SIZE_MAX if no analysis has finished.
	 **/
	size_t CPeDependenciesPage::UniqueCount() const {
		if ( !m_bHaveResult || m_rResult.vNodes.empty() ) { return SIZE_MAX; }
		return m_rResult.vNodes.size() - 1;
	}

	/**
	 * Gets the text for the status bar (the environment and the status of the selected module).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDependenciesPage::StatusText() const {
		CSecureWString swsText = ProfileName();
		if ( m_spJob ) {
			swsText += CPeFormat::Dot();
			swsText += _DEC_WS_2798B928_Analyzing + Ellipsis();
			return swsText;
		}
		if ( m_sSelRow < m_vRows.size() && m_bHaveResult ) {
			swsText += CPeFormat::Dot();
			swsText += NodeName( m_vRows[m_sSelRow].sNode );
			swsText += CPeFormat::Dot();
			swsText += m_vRows[m_sSelRow].bCycle ? _DEC_WS_C60D23C9_Circular_reference : StatusName( RowStatus( m_vRows[m_sSelRow] ) );
		}
		return swsText;
	}

	/**
	 * Builds the page as text (the summary, the rows shown, and the inspector).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDependenciesPage::ToText() const {
		CSecureWString swsText = _DEC_WS_F23EAB75_Dependencies;
		AppendCrLf( swsText );
		swsText += m_swsSubtitle;
		AppendCrLf( swsText );
		swsText += _DEC_WS_2AB9586E_Environment__ + ProfileName();
		AppendCrLf( swsText );
		AppendCrLf( swsText );
		if ( m_ptTable ) { swsText += m_ptTable->ToText(); }
		if ( m_sSelRow < m_vRows.size() && m_bHaveResult ) {
			AppendCrLf( swsText );
			swsText += _DEC_WS_C6A80FFE_Selected_module__ + NodeName( m_vRows[m_sSelRow].sNode );
			AppendCrLf( swsText );
			if ( m_ptsTabs && m_ptsTabs->Selected() == MX_IT_DETAILS ) {
				if ( m_ppgProperties ) { swsText += m_ppgProperties->ToText(); }
			}
			else if ( m_ptDetail ) { swsText += m_ptDetail->ToText(); }
		}
		return swsText;
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::StatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case CPeDependencies::MX_S_ROOT : { return _DEC_WS_B222E5FC_Root_module; }
			case CPeDependencies::MX_S_RESOLVED : { return _DEC_WS_4EA2B199_Resolved; }
			case CPeDependencies::MX_S_MISSING_MODULE : { return _DEC_WS_8BAC2B14_Missing_module; }
			case CPeDependencies::MX_S_WRONG_MACHINE : { return _DEC_WS_EF57F647_Wrong_architecture; }
			case CPeDependencies::MX_S_MISSING_SYMBOLS : { return _DEC_WS_F06BB90F_Missing_symbols; }
			case CPeDependencies::MX_S_APISET_MAPPED : { return _DEC_WS_F102B5C7_API_Set_mapped; }
			case CPeDependencies::MX_S_APISET_UNRESOLVED : { return _DEC_WS_7D3F444C_Unresolved_API_Set; }
			case CPeDependencies::MX_S_INVALID_IMAGE : { return _DEC_WS_DC2FAF71_Malformed_image; }
			case CPeDependencies::MX_S_ACCESS_DENIED : { return _DEC_WS_40866B3D_Permission_denied; }
			default : { return _DEC_WS_32C11160_Incomplete; }
		}
	}

	/**
	 * Gets the name of a relationship.
	 *
	 * \param _ui32Relation The relationship (CPeDependencies::MX_RELATION).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::RelationName( uint32_t _ui32Relation ) {
		switch ( _ui32Relation ) {
			case CPeDependencies::MX_R_ROOT : { return _DEC_WS_B6C65665_Root; }
			case CPeDependencies::MX_R_DELAY : { return _DEC_WS_D994755F_Delay_load; }
			case CPeDependencies::MX_R_FORWARDER : { return _DEC_WS_A3A1FAAB_Forwarder; }
			case CPeDependencies::MX_R_APISET_HOST : { return _DEC_WS_55F7DA76_API_Set_Host; }
			default : { return _DEC_WS_26296DD2_Normal; }
		}
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeDependenciesPage::CreateChildren() {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return false; }
		auto fNative = [&]( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx, bool _bVisible ) -> CWidget * {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = _wType;
			wlLayout.wId = _wId;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 10;
			wlLayout.dwHeight = 10;
			wlLayout.dwStyle = WS_CHILD | WS_TABSTOP | (_bVisible ? WS_VISIBLE : 0) | _dwStyle;
			wlLayout.dwStyleEx = _dwStyleEx;
			CWidget * pwRet = plmLayout->CreateWidget( plmLayout->FixLayout( wlLayout ), this, TRUE, NULL, 0 );
			if ( pwRet && pwRet->Wnd() ) { ::SendMessageW( pwRet->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_NORMAL )), FALSE ); }
			return pwRet;
		};
		auto fAddItem = []( CWidget * _pwCombo, const CSecureWString &_swsText ) {
			::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_swsText.c_str()) );
		};
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText, bool _bVisible ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0, _bVisible );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};

		m_pwProfile = fNative( LSW_LT_COMBOBOX, MX_CI_PROFILE, CBS_DROPDOWNLIST | WS_VSCROLL, 0, true );
		if ( !m_pwProfile ) { return false; }
		FillProfiles();
		m_pwEnvironment = fButton( MX_CI_ENVIRONMENT, _DEC_WS_C0BA51F5_Environment + Ellipsis(), true );
		m_pwReanalyze = fButton( MX_CI_REANALYZE, _DEC_WS_5B13BBC8_Reanalyze, true );
		if ( !m_pwEnvironment || !m_pwReanalyze ) { return false; }

		m_pwView = fNative( LSW_LT_COMBOBOX, MX_CI_VIEW, CBS_DROPDOWNLIST | WS_VSCROLL, 0, true );
		if ( !m_pwView ) { return false; }
		fAddItem( m_pwView, _DEC_WS_FDEEFFFC_Dependency_Tree );
		fAddItem( m_pwView, _DEC_WS_8FD59C27_Unique_Modules );
		::SendMessageW( m_pwView->Wnd(), CB_SETCURSEL, m_ui32View, 0 );

		m_pwStatus = fNative( LSW_LT_COMBOBOX, MX_CI_STATUS, CBS_DROPDOWNLIST | WS_VSCROLL, 0, true );
		if ( !m_pwStatus ) { return false; }
		fAddItem( m_pwStatus, _DEC_WS_0355373D_All );
		fAddItem( m_pwStatus, _DEC_WS_77100013_Problems );
		fAddItem( m_pwStatus, _DEC_WS_4EA2B199_Resolved );
		fAddItem( m_pwStatus, _DEC_WS_8C002E22_Missing_Module );
		fAddItem( m_pwStatus, _DEC_WS_C7DEF460_Architecture_Mismatch );
		fAddItem( m_pwStatus, _DEC_WS_3FD68093_Missing_Symbols );
		fAddItem( m_pwStatus, _DEC_WS_C204DEDC_API_Set_Contracts );
		::SendMessageW( m_pwStatus->Wnd(), CB_SETCURSEL, m_ui32StatusFilter, 0 );

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, true );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_10730553_Filter_modules__paths__symbols + Ellipsis();
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		m_pwDelay = fNative( LSW_LT_CHECK, MX_CI_DELAY, BS_AUTOCHECKBOX, 0, true );
		if ( !m_pwDelay ) { return false; }
		::SetWindowTextW( m_pwDelay->Wnd(), _DEC_WS_75B86719_Include_Delay_loaded.c_str() );
		::SendMessageW( m_pwDelay->Wnd(), BM_SETCHECK, m_bIncludeDelay ? BST_CHECKED : BST_UNCHECKED, 0 );

		m_pwExpandAll = fButton( MX_CI_EXPAND_ALL, _DEC_WS_5399ED28_Expand_All, true );
		m_pwCollapseAll = fButton( MX_CI_COLLAPSE_ALL, _DEC_WS_FEE3E192_Collapse_All, true );
		if ( !m_pwExpandAll || !m_pwCollapseAll ) { return false; }

		m_pwEnv[0] = fNative( LSW_LT_COMBOBOX, MX_CI_ENV_MACHINE, CBS_DROPDOWNLIST | WS_VSCROLL, 0, false );
		if ( !m_pwEnv[0] ) { return false; }
		fAddItem( m_pwEnv[0], _DEC_WS_4676365D_Same_as_the_analyzed_file );
		fAddItem( m_pwEnv[0], _DEC_WS_A2B6FBAB_x86__I386_ );
		fAddItem( m_pwEnv[0], _DEC_WS_951D0CB4_x64__AMD64_ );
		fAddItem( m_pwEnv[0], _DEC_WS_125F3A9E_ARM64 );
		fAddItem( m_pwEnv[0], _DEC_WS_89874BAA_ARM__Thumb_2_ );
		m_pwEnv[1] = fNative( LSW_LT_COMBOBOX, MX_CI_ENV_CONTEXT, CBS_DROPDOWNLIST | WS_VSCROLL, 0, false );
		if ( !m_pwEnv[1] ) { return false; }
		fAddItem( m_pwEnv[1], _DEC_WS_19140D8E_Standard_search_order );
		fAddItem( m_pwEnv[1], _DEC_WS_24836A22_Standard_search_order_without_PATH );
		fAddItem( m_pwEnv[1], _DEC_WS_CDBCDE11_Application_and_additional_directories_only );
		const WORD wEdits[3] = { MX_CI_ENV_APP_DIR, MX_CI_ENV_SYSTEM_DIR, MX_CI_ENV_EXTRA_DIRS };
		for ( size_t I = 0; I < 3; ++I ) {
			m_pwEnv[2+I] = fNative( LSW_LT_EDIT, wEdits[I], ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
			if ( !m_pwEnv[2+I] ) { return false; }
		}
		{
			::SendMessageW( m_pwEnv[2]->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>((_DEC_WS_2764C2C3_The_analyzed_file___s_directory).c_str()) );
			::SendMessageW( m_pwEnv[3]->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>((_DEC_WS_8B4AE399_This_computer___s_system_directory_for_the_target).c_str()) );
			::SendMessageW( m_pwEnv[4]->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>((_DEC_WS_05A9E8A9_Directories_separated_by_semicolons).c_str()) );
		}
		m_pwEnv[5] = fNative( LSW_LT_CHECK, MX_CI_ENV_KNOWN_DLLS, BS_AUTOCHECKBOX, 0, false );
		if ( !m_pwEnv[5] ) { return false; }
		::SetWindowTextW( m_pwEnv[5]->Wnd(), _DEC_WS_15921AEC_Use_this_computer___s_Known_DLLs.c_str() );
		m_pwEnv[6] = fNative( LSW_LT_EDIT, MX_CI_ENV_APISET, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
		if ( !m_pwEnv[6] ) { return false; }
		::SendMessageW( m_pwEnv[6]->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>((_DEC_WS_B2E975E8_apisetschema_dll_in_the_system_directory).c_str()) );
		m_pwEnv[7] = fButton( MX_CI_ENV_CANCEL, _DEC_WS_51BAC044_Cancel, false );
		m_pwEnv[8] = fButton( MX_CI_ENV_APPLY, _DEC_WS_12F8086B_Apply____Reanalyze, false );
		if ( !m_pwEnv[7] || !m_pwEnv[8] ) { return false; }

		m_ptTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptTable ) { return false; }
		m_ptTable->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vRows.size() ) { return; }
			m_sSelRow = size_t( _ui32Id );
			m_sSelKey = m_vRows[m_sSelRow].sKey;
			m_sSelNode = m_vRows[m_sSelRow].sNode;
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptTable->SetOnToggle( [this]( uint32_t _ui32Id, bool _bExpand ) {
			if ( size_t( _ui32Id ) >= m_vRows.size() ) { return; }
			try {
				const std::string sKey = m_vRows[size_t( _ui32Id )].sKey;
				if ( _bExpand ) {
					m_sExpanded.insert( sKey );
					m_sFilterCollapsed.erase( sKey );
				}
				else {
					m_sExpanded.erase( sKey );
					if ( m_swsFilter.size() || m_ui32StatusFilter != MX_SF_ALL ) { m_sFilterCollapsed.insert( sKey ); }
				}
				Rebuild();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptTable->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vRows.size() || !m_vRows[size_t( _ui32Id )].bHasChildren ) { return; }
			try {
				const std::string sKey = m_vRows[size_t( _ui32Id )].sKey;
				if ( m_vRows[size_t( _ui32Id )].bExpanded ) {
					m_sExpanded.erase( sKey );
					if ( m_swsFilter.size() || m_ui32StatusFilter != MX_SF_ALL ) { m_sFilterCollapsed.insert( sKey ); }
				}
				else {
					m_sExpanded.insert( sKey );
					m_sFilterCollapsed.erase( sKey );
				}
				Rebuild();
				Layout();
			}
			catch ( ... ) {}
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_7E1C141E_Open_Module, _DEC_WS_BC9AAFE0_Go_to_Imports, _DEC_WS_62A07B9A_Locate_File };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fButton( WORD( MX_CI_OPEN_MODULE + I ), swsButtons[I], true );
			if ( !m_pwButtons[I] ) { return false; }
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_AEF4F7EB_Module_Details, _DEC_WS_236F84CB_Resolution_Trace, _DEC_WS_5390AB98_Required_Symbols, _DEC_WS_117ACD35_Required_By } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		m_ptDetail = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_DETAIL_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptDetail ) { return false; }
		::ShowWindow( m_ptDetail->Wnd(), SW_HIDE );
		m_ptDetail->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( !m_ptsTabs || m_ptsTabs->Selected() != MX_IT_REQUIRED_BY || size_t( _ui32Id ) >= m_vDetailEdges.size() ) { return; }
			const size_t sEdge = m_vDetailEdges[size_t( _ui32Id )];
			try {
				NavigateToEdge( sEdge );
			}
			catch ( ... ) {}
		} );
		UpdateToolbarState();
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeDependenciesPage::Layout() {
		if ( !m_ptTable || !m_pwFilter || !m_ppgProperties || !m_ptsTabs || !m_ptDetail || !m_pwProfile || !m_pwView || !m_pwStatus || !m_pwDelay ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 32 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		int iEnvLabelW = 0, iViewLabelW = 0, iStatusLabelW = 0, iCheckW = 0, iKnownW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iEnvLabelW = TextWidth( hDc, _DEC_WS_4C18B84A_Target_Environment.c_str(), MX_F_NORMAL );
				iViewLabelW = TextWidth( hDc, _DEC_WS_5ECF04B0_View.c_str(), MX_F_NORMAL );
				iStatusLabelW = TextWidth( hDc, _DEC_WS_7CAC602A_Status.c_str(), MX_F_NORMAL );
				iCheckW = TextWidth( hDc, _DEC_WS_75B86719_Include_Delay_loaded.c_str(), MX_F_NORMAL ) + Scale( 26 );
				iKnownW = TextWidth( hDc, _DEC_WS_15921AEC_Use_this_computer___s_Known_DLLs.c_str(), MX_F_NORMAL ) + Scale( 26 );
				::ReleaseDC( Wnd(), hDc );
			}
		}

		m_iToolbarH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 220 );
		const int iRowGap = Scale( 8 );
		const int iInner = iWidth - iPad * 2;
		const int iRow1 = iY + iPad;
		const int iRow2 = iRow1 + std::max( m_iToolbarH, iButtonH ) + iRowGap;
		{
			int iX = iMargin + iPad;
			m_ptLabels[0] = { iX, iRow1 };
			iX += iEnvLabelW + Scale( 8 );
			const int iProfileW = std::clamp( iInner / 4, Scale( 140 ), Scale( 260 ) );
			fPlace( m_pwProfile, iX, iRow1, iProfileW, iDrop );
			iX += iProfileW + Scale( 8 );
			const int iEnvW = ButtonWidth( m_pwEnvironment );
			fPlace( m_pwEnvironment, iX, iRow1, iEnvW, m_iToolbarH );
			iX += iEnvW + Scale( 6 );
			const int iReW = ButtonWidth( m_pwReanalyze );
			fPlace( m_pwReanalyze, iX, iRow1, iReW, m_iToolbarH );
			const int iViewW = Scale( 150 );
			const int iRight = iMargin + iWidth - iPad;
			fPlace( m_pwView, iRight - iViewW, iRow1, iViewW, iDrop );
			m_ptLabels[1] = { iRight - iViewW - Scale( 8 ) - iViewLabelW, iRow1 };

			iX = iMargin + iPad;
			m_ptLabels[2] = { iX, iRow2 };
			iX += iStatusLabelW + Scale( 8 );
			const int iStatusW = Scale( 170 );
			fPlace( m_pwStatus, iX, iRow2, iStatusW, iDrop );
			iX += iStatusW + Scale( 12 );
			int iR = iRight;
			const int iColW = ButtonWidth( m_pwCollapseAll );
			fPlace( m_pwCollapseAll, iR - iColW, iRow2, iColW, m_iToolbarH );
			iR -= iColW + Scale( 6 );
			const int iExpW = ButtonWidth( m_pwExpandAll );
			fPlace( m_pwExpandAll, iR - iExpW, iRow2, iExpW, m_iToolbarH );
			iR -= iExpW + Scale( 14 );
			fPlace( m_pwDelay, iR - iCheckW, iRow2, iCheckW, m_iToolbarH );
			iR -= iCheckW + Scale( 12 );
			fPlace( m_pwFilter, iX, iRow2, std::max( iR - iX, Scale( 80 ) ), m_iToolbarH );
		}
		m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow2 + m_iToolbarH + iPad );
		iY = m_rToolbarCard.bottom + iGap;

		m_vEnvLabels.clear();
		if ( m_bEnvOpen ) {
			const int iTop = iY;
			int iEY = iTop + iPad + FontHeight( MX_F_BOLD ) + Scale( 4 ) + FontHeight( MX_F_SMALL ) + Scale( 12 );
			const bool bTwo = iInner >= Scale( 640 );
			const int iLabelW = Scale( 150 );
			const int iColGap = Scale( 24 );
			const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
			const int iCtrlW = std::max( iColW - iLabelW, Scale( 80 ) );
			const int iLine = std::max( m_iToolbarH, iButtonH ) + iRowGap;
			auto fField = [&]( size_t _sCol, const CSecureWString &_swsLabel, CWidget * _pwControl, bool _bCombo, bool _bFull ) {
				const int iX = iMargin + iPad + int( _sCol ) * (iColW + iColGap);
				POINT pLabel = { iX, iEY };
				m_vEnvLabels.emplace_back( pLabel, _swsLabel );
				const int iW = _bFull ? (iInner - iLabelW) : iCtrlW;
				fPlace( _pwControl, iX + iLabelW, iEY, iW, _bCombo ? iDrop : m_iToolbarH );
			};
			fField( 0, _DEC_WS_A9C4A497_Target_Machine, m_pwEnv[0], true, false );
			if ( bTwo ) { fField( 1, _DEC_WS_61237505_Resolution_Context, m_pwEnv[1], true, false ); }
			else {
				iEY += iLine;
				fField( 0, _DEC_WS_61237505_Resolution_Context, m_pwEnv[1], true, false );
			}
			iEY += iLine;
			fField( 0, _DEC_WS_D00247B5_Application_Directory, m_pwEnv[2], false, false );
			if ( bTwo ) { fField( 1, _DEC_WS_D72B6BAC_System_Directory, m_pwEnv[3], false, false ); }
			else {
				iEY += iLine;
				fField( 0, _DEC_WS_D72B6BAC_System_Directory, m_pwEnv[3], false, false );
			}
			iEY += iLine;
			fField( 0, _DEC_WS_EE62A9D0_Additional_Directories, m_pwEnv[4], false, true );
			iEY += iLine;
			fPlace( m_pwEnv[5], iMargin + iPad + iLabelW, iEY, std::min( iKnownW, iCtrlW ), m_iToolbarH );
			m_vEnvLabels.emplace_back( POINT { iMargin + iPad, iEY }, _DEC_WS_3A7C48CA_Known_DLLs );
			if ( bTwo ) { fField( 1, _DEC_WS_8241E016_API_Set_Schema, m_pwEnv[6], false, false ); }
			else {
				iEY += iLine;
				fField( 0, _DEC_WS_8241E016_API_Set_Schema, m_pwEnv[6], false, false );
			}
			iEY += iLine + Scale( 4 );
			const int iApplyW = ButtonWidth( m_pwEnv[8] );
			const int iCancelW = ButtonWidth( m_pwEnv[7] );
			const int iRight = iMargin + iWidth - iPad;
			fPlace( m_pwEnv[8], iRight - iApplyW, iEY, iApplyW, iButtonH );
			fPlace( m_pwEnv[7], iRight - iApplyW - Scale( 8 ) - iCancelW, iEY, iCancelW, iButtonH );
			m_rEnvCard = LSW_RECT( iMargin, iTop, iMargin + iWidth, iEY + iButtonH + iPad );
			iY = m_rEnvCard.bottom + iGap;
		}
		else { m_rEnvCard = LSW_RECT( 0, 0, 0, 0 ); }

		{
			const int iTileGap = Scale( 10 );
			const int iTileH = Scale( 10 ) + FontHeight( MX_F_SMALL ) + Scale( 4 ) + FontHeight( MX_F_HEADING ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 10 );
			const size_t sCols = ((iWidth - iTileGap * 5) / 6 >= Scale( 130 )) ? 6 : 3;
			const int iTileW = (iWidth - iTileGap * int( sCols - 1 )) / int( sCols );
			for ( size_t I = 0; I < 6; ++I ) {
				const int iCol = int( I % sCols ), iRow = int( I / sCols );
				const int iX = iMargin + iCol * (iTileW + iTileGap);
				const int iTop = iY + iRow * (iTileH + iTileGap);
				m_rTiles[I] = LSW_RECT( iX, iTop, (iCol == int( sCols ) - 1) ? iMargin + iWidth : iX + iTileW, iTop + iTileH );
			}
			iY = m_rTiles[5].bottom + iGap;
		}

		const size_t sRows = std::clamp<size_t>( m_vRows.size(), 6, 18 );
		const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
		const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
		const int iTableH = CPeTable::HeightForRows( sRows );
		m_iTableHeadY = iY;
		fPlace( m_ptTable, iMargin + 1, iY + iHeadH, iWidth - 2, iTableH );
		m_iTableFootY = iY + iHeadH + iTableH;
		m_rTableCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iTableFootY + iFootH );
		iY = m_rTableCard.bottom + iGap;

		m_iInspectorHeadY = iY + iPad;
		const int iButtonsY = m_iInspectorHeadY + FontHeight( MX_F_NORMAL ) + Scale( 10 );
		{
			int iX = iMargin + iPad;
			for ( auto aButton : m_pwButtons ) {
				const int iW = ButtonWidth( aButton );
				fPlace( aButton, iX, iButtonsY, iW, iButtonH );
				iX += iW + Scale( 8 );
			}
		}
		const int iTabsTop = iButtonsY + iButtonH + Scale( 12 );
		fPlace( m_ptsTabs, iMargin + iPad, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
		const int iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
		int iContentH = 0;
		if ( m_ptsTabs->Selected() == MX_IT_DETAILS ) {
			iContentH = std::max( m_ppgProperties->PreferredHeight( iInner ), Scale( 24 ) );
			fPlace( m_ppgProperties, iMargin + iPad, iContentTop, iInner, iContentH );
		}
		else {
			iContentH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptDetail->RowCount(), 3, 12 ) );
			fPlace( m_ptDetail, iMargin + iPad, iContentTop, iInner, iContentH );
		}
		m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentTop + iContentH + iPad );
		iY = m_rInspectorCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Starts an analysis with the selected profile (cancelling a running one first).
	 **/
	void CPeDependenciesPage::StartAnalysis() {
		if ( !m_ppoPeObject || m_wsPath.empty() ) { return; }
		m_bStarted = true;
		if ( m_spJob ) {
			m_bRestart = true;
			m_spJob->abCancel = true;
			return;
		}
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		try {
			if ( !m_spEngine ) { m_spEngine = std::make_shared<CPeDependencies>(); }
			auto & vProfiles = CPeDependencies::Profiles();
			if ( m_sProfile >= vProfiles.size() ) { m_sProfile = 0; }
			const CPeDependencies::MX_ENVIRONMENT eEnv = vProfiles[m_sProfile];
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			std::shared_ptr<CPeDependencies> spEngine = m_spEngine;
			const std::wstring wsPath = m_wsPath;
			const bool bDelay = m_bIncludeDelay;
			m_tThread = std::thread( [spJob, spEngine, wsPath, eEnv, bDelay]() {
				try {
					spJob->bOk = spEngine->Analyze( wsPath, eEnv, bDelay, spJob->abCancel, spJob->rResult );
				}
				catch ( ... ) { spJob->bOk = false; }
				spJob->abDone = true;
			} );
			m_spJob = spJob;
			m_eEnvUsed = eEnv;
		}
		catch ( ... ) {
			m_spJob.reset();
			m_bFailed = true;
			return;
		}
		m_bRestart = false;
		::SetTimer( Wnd(), g_uiptrTimer, 60, NULL );
		m_swsSubtitle = _DEC_WS_2798B928_Analyzing + Ellipsis();
		UpdateToolbarState();
		if ( !m_bHaveResult ) {
			try {
				Rebuild();
			}
			catch ( ... ) {}
		}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Collects the result of a finished analysis.
	 **/
	void CPeDependenciesPage::FinishAnalysis() {
		if ( !m_spJob || !m_spJob->abDone ) { return; }
		::KillTimer( Wnd(), g_uiptrTimer );
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		std::shared_ptr<MX_JOB> spJob = m_spJob;
		m_spJob.reset();
		if ( m_bRestart ) {
			m_bRestart = false;
			StartAnalysis();
			return;
		}
		try {
			if ( spJob->bOk ) {
				m_rResult = std::move( spJob->rResult );
				m_bHaveResult = true;
				m_bFailed = false;
			}
			else if ( !spJob->rResult.bCancelled ) {
				m_rResult = CPeDependencies::MX_RESULT();
				m_bHaveResult = false;
				m_bFailed = true;
			}
			m_vNodeHay.clear();
			m_vEdgeHay.clear();
			if ( m_sExpanded.empty() ) { m_sExpanded.insert( std::string() ); }
			if ( m_bHaveResult ) {
				m_swsSubtitle.clear();
				if ( !spJob->bOk && spJob->rResult.bCancelled ) {
					m_swsSubtitle = _DEC_WS_42D488E5_The_new_analysis_was_stopped__showing_the_previous_result;
					m_swsSubtitle += CPeFormat::Dot();
				}
				m_swsSubtitle += CPeFormat::Dec( m_rResult.sDirect ) + _DEC_WS_C304520F__direct;
				m_swsSubtitle += CPeFormat::Dot();
				m_swsSubtitle += CPeFormat::Dec( m_rResult.vNodes.size() ? m_rResult.vNodes.size() - 1 : 0 ) + _DEC_WS_53B11136__unique;
				m_swsSubtitle += CPeFormat::Dot();
				m_swsSubtitle += CPeFormat::Dec( m_rResult.sProblems ) + (m_rResult.sProblems == 1 ? _DEC_WS_D6DFAE89__problem : _DEC_WS_8FBC2B21__problems);
				m_swsSubtitle += CPeFormat::Dot();
				m_swsSubtitle += CPeFormat::Dec( m_rResult.sApiSets ) + (m_rResult.sApiSets == 1 ? _DEC_WS_A66FE42D__API_Set : _DEC_WS_5E77FC9A__API_Sets);
				m_swsSubtitle += CPeFormat::Dot();
				m_swsSubtitle += _DEC_WS_193AF6CB_Static_analysis__no_module_was_loaded_or_run;
				if ( m_rResult.bTruncated ) {
					m_swsSubtitle += CPeFormat::Dot();
					m_swsSubtitle += _DEC_WS_C9A0A070_Stopped_at_the_size_limit;
				}
			}
			else if ( spJob->rResult.bCancelled ) { m_swsSubtitle = _DEC_WS_9B967659_The_analysis_was_stopped; }
			else { m_swsSubtitle = _DEC_WS_F8F14E32_The_file_could_not_be_analyzed; }
			Rebuild();
		}
		catch ( ... ) {}
		UpdateToolbarState();
		Layout();
		if ( m_fOnAnalyzed ) { m_fOnAnalyzed(); }
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Rebuilds the rows from the result, the view, and the filters.
	 **/
	void CPeDependenciesPage::Rebuild() {
		if ( !m_ptTable ) { return; }
		m_vRows.clear();
		m_sSelRow = SIZE_MAX;
		m_bRowsTruncated = false;
		if ( m_bHaveResult && m_rResult.vNodes.size() ) {
			const bool bFiltering = m_swsFilter.size() || m_ui32StatusFilter != MX_SF_ALL;
			if ( bFiltering ) { BuildHaystacks(); }
			if ( m_ui32View == MX_V_UNIQUE ) { BuildUnique(); }
			else { BuildTree( bFiltering ); }
			for ( size_t I = 0; I < m_vRows.size() && m_ui32View == MX_V_TREE; ++I ) {
				if ( m_vRows[I].sKey == m_sSelKey ) {
					m_sSelRow = I;
					break;
				}
			}
			for ( size_t I = 0; I < m_vRows.size() && m_sSelRow == SIZE_MAX; ++I ) {
				if ( m_vRows[I].sNode == m_sSelNode ) { m_sSelRow = I; }
			}
			if ( m_sSelRow == SIZE_MAX && m_vRows.size() ) { m_sSelRow = 0; }
			if ( m_sSelRow < m_vRows.size() ) {
				m_sSelKey = m_vRows[m_sSelRow].sKey;
				m_sSelNode = m_vRows[m_sSelRow].sNode;
			}
		}
		FillTable();
		UpdateToolbarState();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Builds the rows of the dependency tree.
	 *
	 * \param _bFiltering If true, rows are shown only on paths that lead to matches, and those paths are expanded.
	 **/
	void CPeDependenciesPage::BuildTree( bool _bFiltering ) {
		const auto & vNodes = m_rResult.vNodes;
		const auto & vEdges = m_rResult.vEdges;
		std::vector<uint8_t> vEdgeMatch;
		if ( _bFiltering ) {
			vEdgeMatch.assign( vEdges.size(), 0 );
			m_vSubtreeMatch.assign( vNodes.size(), 0 );
			std::deque<size_t> dQueue;
			for ( size_t I = 0; I < vEdges.size(); ++I ) {
				MX_VIEW_ROW vrTmp;
				vrTmp.sNode = vEdges[I].sTo;
				vrTmp.sEdge = I;
				if ( vEdges[I].sTo < vNodes.size() && Matches( vEdges[I].sTo, I, RowStatus( vrTmp ) ) ) {
					vEdgeMatch[I] = 1;
					if ( vEdges[I].sFrom < vNodes.size() && !m_vSubtreeMatch[vEdges[I].sFrom] ) {
						m_vSubtreeMatch[vEdges[I].sFrom] = 1;
						dQueue.push_back( vEdges[I].sFrom );
					}
				}
			}
			while ( dQueue.size() ) {
				const size_t sNode = dQueue.front();
				dQueue.pop_front();
				for ( auto aIn : vNodes[sNode].vIn ) {
					if ( aIn >= vEdges.size() ) { continue; }
					const size_t sFrom = vEdges[aIn].sFrom;
					if ( sFrom < vNodes.size() && !m_vSubtreeMatch[sFrom] ) {
						m_vSubtreeMatch[sFrom] = 1;
						dQueue.push_back( sFrom );
					}
				}
			}
		}

		struct MX_FRAME {
			size_t														sNode;
			size_t														sEdge;
			size_t														sParent;
			uint32_t													ui32Depth;
			std::string													sKey;
		};
		std::vector<MX_FRAME> vStack;
		vStack.push_back( { 0, SIZE_MAX, SIZE_MAX, 0, std::string() } );
		std::vector<uint8_t> vAutoExpanded( vNodes.size(), 0 );
		std::vector<size_t> vChildren;
		while ( vStack.size() ) {
			MX_FRAME fFrame = std::move( vStack.back() );
			vStack.pop_back();
			if ( m_vRows.size() >= g_sMaxRows ) {
				m_bRowsTruncated = true;
				break;
			}
			if ( fFrame.sNode >= vNodes.size() ) { continue; }
			MX_VIEW_ROW vrRow;
			vrRow.sNode = fFrame.sNode;
			vrRow.sEdge = fFrame.sEdge;
			vrRow.sParent = fFrame.sParent;
			vrRow.ui32Depth = fFrame.ui32Depth;
			vrRow.sKey = std::move( fFrame.sKey );
			for ( size_t P = fFrame.sParent; P < m_vRows.size(); P = m_vRows[P].sParent ) {
				if ( m_vRows[P].sNode == fFrame.sNode ) {
					vrRow.bCycle = true;
					break;
				}
			}
			if ( vrRow.bCycle && _bFiltering && !(fFrame.sEdge < vEdgeMatch.size() && vEdgeMatch[fFrame.sEdge]) ) { continue; }
			vChildren.clear();
			if ( !vrRow.bCycle ) {
				for ( auto aOut : vNodes[fFrame.sNode].vOut ) {
					if ( aOut >= vEdges.size() ) { continue; }
					if ( _bFiltering && !vEdgeMatch[aOut] && !(vEdges[aOut].sTo < vNodes.size() && m_vSubtreeMatch[vEdges[aOut].sTo]) ) { continue; }
					vChildren.push_back( aOut );
				}
			}
			vrRow.bHasChildren = vChildren.size() != 0;
			vrRow.bMatch = vrRow.bCycle ? true : Matches( vrRow.sNode, vrRow.sEdge, RowStatus( vrRow ) );
			if ( vrRow.bHasChildren ) {
				if ( _bFiltering ) {
					const bool bAuto = !vAutoExpanded[fFrame.sNode] && !m_sFilterCollapsed.count( vrRow.sKey );
					vrRow.bExpanded = bAuto || m_sExpanded.count( vrRow.sKey ) != 0;
					if ( vrRow.bExpanded ) { vAutoExpanded[fFrame.sNode] = 1; }
				}
				else { vrRow.bExpanded = m_sExpanded.count( vrRow.sKey ) != 0; }
			}
			const size_t sThis = m_vRows.size();
			const std::string sPrefix = vrRow.sKey;
			const bool bExpanded = vrRow.bExpanded;
			m_vRows.push_back( std::move( vrRow ) );
			if ( bExpanded ) {
				for ( size_t I = vChildren.size(); I-- > 0; ) {
					std::string sKey = sPrefix;
					sKey.push_back( '/' );
					sKey += std::to_string( vChildren[I] );
					vStack.push_back( { vEdges[vChildren[I]].sTo, vChildren[I], sThis, fFrame.ui32Depth + 1, std::move( sKey ) } );
				}
			}
		}
	}

	/**
	 * Builds the rows of the unique list.
	 **/
	void CPeDependenciesPage::BuildUnique() {
		const auto & vNodes = m_rResult.vNodes;
		for ( size_t I = 0; I < vNodes.size() && m_vRows.size() < g_sMaxRows; ++I ) {
			MX_VIEW_ROW vrRow;
			vrRow.sNode = I;
			if ( !Matches( I, SIZE_MAX, RowStatus( vrRow ) ) ) { continue; }
			vrRow.sKey = std::to_string( I );
			m_vRows.push_back( std::move( vrRow ) );
		}
	}

	/**
	 * Fills the table from m_vRows.
	 **/
	void CPeDependenciesPage::FillTable() {
		if ( !m_ptTable ) { return; }
		if ( m_ui32ColumnsView != m_ui32View ) {
			std::vector<CPeTable::MX_COLUMN> vColumns( 5 );
			vColumns[MX_DC_MODULE].swsTitle = _DEC_WS_C73074C5_Module___Dependency;
			vColumns[MX_DC_MODULE].iWidth = 230;
			vColumns[MX_DC_MODULE].bStretch = true;
			vColumns[MX_DC_MODULE].bTextSort = true;
			vColumns[MX_DC_STATUS].swsTitle = _DEC_WS_7CAC602A_Status;
			vColumns[MX_DC_STATUS].iWidth = 150;
			vColumns[MX_DC_MACHINE].swsTitle = _DEC_WS_DAB8E618_Machine;
			vColumns[MX_DC_MACHINE].iWidth = 70;
			vColumns[MX_DC_MACHINE].bTextSort = true;
			vColumns[MX_DC_RELATION].swsTitle = _DEC_WS_38359F58_Relationship;
			vColumns[MX_DC_RELATION].iWidth = 104;
			vColumns[MX_DC_RELATION].bTextSort = true;
			vColumns[MX_DC_PATH].swsTitle = _DEC_WS_E9675F39_Resolved_Path___Host;
			vColumns[MX_DC_PATH].iWidth = 260;
			vColumns[MX_DC_PATH].bStretch = true;
			vColumns[MX_DC_PATH].bTextSort = true;
			m_ptTable->SetColumns( vColumns );
			m_ptTable->SetTree( m_ui32View == MX_V_TREE );
			m_ptTable->SetSortable( m_ui32View != MX_V_TREE );
			m_ui32ColumnsView = m_ui32View;
		}
		if ( m_spJob && !m_bHaveResult ) { m_ptTable->SetEmptyText( _DEC_WS_2798B928_Analyzing + Ellipsis() ); }
		else if ( m_bFailed ) { m_ptTable->SetEmptyText( _DEC_WS_C6FB428C_The_file_could_not_be_analyzed_ ); }
		else if ( !m_bHaveResult ) { m_ptTable->SetEmptyText( _DEC_WS_923A4929_No_analysis_yet_ ); }
		else { m_ptTable->SetEmptyText( _DEC_WS_A32D8272_No_modules_match_ ); }

		const MX_COLORS & cColors = Colors();
		const auto & vNodes = m_rResult.vNodes;
		const auto & vEdges = m_rResult.vEdges;
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vRows.size() );
		m_sIssueRows = m_sApiSetRows = 0;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			const MX_VIEW_ROW & vrRow = m_vRows[I];
			if ( vrRow.sNode >= vNodes.size() ) { continue; }
			const CPeDependencies::MX_NODE & nNode = vNodes[vrRow.sNode];
			const CPeDependencies::MX_EDGE * peEdge = vrRow.sEdge < vEdges.size() ? &vEdges[vrRow.sEdge] : nullptr;
			const uint32_t ui32Status = RowStatus( vrRow );
			const bool bMissing = peEdge ? peEdge->ui32Missing != 0 : nNode.bMissingSymbols;
			if ( CPeDependencies::IsProblem( ui32Status ) || (bMissing && nNode.ui32Kind == CPeDependencies::MX_NK_APISET) ) { ++m_sIssueRows; }
			if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) { ++m_sApiSetRows; }

			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.ui32Indent = vrRow.ui32Depth;
			rRow.ui8Expander = vrRow.bHasChildren ? (vrRow.bExpanded ? CPeTable::MX_E_EXPANDED : CPeTable::MX_E_COLLAPSED) : CPeTable::MX_E_NONE;
			rRow.vCells.resize( 5 );
			rRow.vNotes.resize( 5 );
			rRow.vColors.assign( 5, CLR_INVALID );
			rRow.vIcons.assign( 5, wchar_t( 0 ) );
			rRow.vSortKeys.assign( 5, 0 );

			rRow.vCells[MX_DC_MODULE] = NodeName( vrRow.sNode );
			if ( vrRow.bCycle ) {
				rRow.vNotes[MX_DC_MODULE] = CSecureWString( 1, wchar_t( 0x21BB ) ) + _DEC_WS_00DCEBCF__circular_reference;
				rRow.vColors[MX_DC_MODULE] = cColors.crSubtle;
			}
			else if ( !vrRow.bMatch ) { rRow.vColors[MX_DC_MODULE] = cColors.crSubtle; }
			else if ( peEdge && peEdge->sName.size() && ::CompareStringOrdinal( CPeFormat::Wide( peEdge->sName ).c_str(), -1, rRow.vCells[MX_DC_MODULE].c_str(), -1, TRUE ) != CSTR_EQUAL ) {
				rRow.vNotes[MX_DC_MODULE] = _DEC_WS_892872F8_as_ + CPeFormat::Wide( peEdge->sName );
			}
			if ( vrRow.sNode == 0 ) { rRow.vIcons[MX_DC_MODULE] = wchar_t( 0xE8A5 ); }
			else if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) { rRow.vIcons[MX_DC_MODULE] = wchar_t( 0xE71B ); }
			else { rRow.vIcons[MX_DC_MODULE] = wchar_t( 0xE74C ); }

			rRow.vCells[MX_DC_STATUS] = vrRow.bCycle ? _DEC_WS_9BA79A1A_Circular : StatusName( ui32Status );
			rRow.vColors[MX_DC_STATUS] = vrRow.bCycle ? cColors.crSubtle : StatusColor( ui32Status );
			rRow.vIcons[MX_DC_STATUS] = vrRow.bCycle ? wchar_t( 0xE72C ) : StatusIcon( ui32Status );
			rRow.vSortKeys[MX_DC_STATUS] = ui32Status;
			if ( bMissing && nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) {
				rRow.vNotes[MX_DC_STATUS] = _DEC_WS_78AE8791_missing_symbols;
			}
			else if ( ui32Status == CPeDependencies::MX_S_MISSING_SYMBOLS && peEdge ) {
				rRow.vNotes[MX_DC_STATUS] = CPeFormat::Dec( peEdge->ui32Missing ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( peEdge->vSymbols.size() );
			}

			rRow.vCells[MX_DC_MACHINE] = nNode.ui16Machine ? CPeFormat::MachineName( nNode.ui16Machine ) : CPeFormat::Dash();
			if ( ui32Status == CPeDependencies::MX_S_WRONG_MACHINE ) { rRow.vColors[MX_DC_MACHINE] = StatusColor( ui32Status ); }

			if ( m_ui32View == MX_V_TREE ) {
				rRow.vCells[MX_DC_RELATION] = peEdge ? RelationName( peEdge->ui32Relation ) : RelationName( CPeDependencies::MX_R_ROOT );
				if ( peEdge && peEdge->ui32Relation == CPeDependencies::MX_R_DELAY ) { rRow.vColors[MX_DC_RELATION] = RGB( 0xC0, 0x5A, 0x0C ); }
			}
			else {
				bool bSeen[5] = {};
				CSecureWString swsRel;
				if ( vrRow.sNode == 0 ) { swsRel = RelationName( CPeDependencies::MX_R_ROOT ); }
				for ( auto aIn : nNode.vIn ) {
					if ( aIn >= vEdges.size() || vEdges[aIn].ui32Relation >= 5 || bSeen[vEdges[aIn].ui32Relation] ) { continue; }
					bSeen[vEdges[aIn].ui32Relation] = true;
					if ( swsRel.size() ) { swsRel += _DEC_WS_43865999___; }
					swsRel += RelationName( vEdges[aIn].ui32Relation );
				}
				rRow.vCells[MX_DC_RELATION] = swsRel;
			}

			if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) {
				if ( nNode.sApiSetHost.size() ) {
					CSecureWString swsHost;
					swsHost.push_back( wchar_t( 0x2192 ) );
					swsHost.push_back( L' ' );
					swsHost += CPeFormat::Wide( nNode.sApiSetHost );
					rRow.vCells[MX_DC_PATH] = swsHost;
					for ( auto aOut : nNode.vOut ) {
						if ( aOut < vEdges.size() && vEdges[aOut].ui32Relation == CPeDependencies::MX_R_APISET_HOST && vEdges[aOut].sTo < vNodes.size() && vNodes[vEdges[aOut].sTo].wsPath.size() ) {
							rRow.vNotes[MX_DC_PATH] = vNodes[vEdges[aOut].sTo].wsPath;
							break;
						}
					}
				}
				else {
					rRow.vCells[MX_DC_PATH] = _DEC_WS_2B8FF3D8_No_host_in_the_API_Set_schema;
					rRow.vColors[MX_DC_PATH] = cColors.crSubtle;
				}
			}
			else if ( nNode.wsPath.size() ) { rRow.vCells[MX_DC_PATH] = nNode.wsPath; }
			else {
				rRow.vCells[MX_DC_PATH] = _DEC_WS_70B5A349_Not_found;
				rRow.vColors[MX_DC_PATH] = cColors.crSubtle;
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_ptTable->SetRows( vRows );
		if ( m_sSelRow < m_vRows.size() ) { m_ptTable->SetSelectedId( uint32_t( m_sSelRow ), false ); }
		UpdateInspector();
	}

	/**
	 * Fills the inspector for the selected row and updates the buttons.
	 **/
	void CPeDependenciesPage::UpdateInspector() {
		if ( !m_ppgProperties || !m_ptsTabs || !m_ptDetail ) { return; }
		const size_t sTab = m_ptsTabs->Selected();
		::ShowWindow( m_ppgProperties->Wnd(), sTab == MX_IT_DETAILS ? SW_SHOW : SW_HIDE );
		::ShowWindow( m_ptDetail->Wnd(), sTab == MX_IT_DETAILS ? SW_HIDE : SW_SHOW );
		m_vDetailEdges.clear();

		const auto & vNodes = m_rResult.vNodes;
		const auto & vEdges = m_rResult.vEdges;
		const bool bSel = m_bHaveResult && m_sSelRow < m_vRows.size() && m_vRows[m_sSelRow].sNode < vNodes.size();
		std::wstring wsOpen, wsLocate;
		if ( bSel ) {
			const CPeDependencies::MX_NODE & nNode = vNodes[m_vRows[m_sSelRow].sNode];
			const CPeDependencies::MX_NODE * pnFile = &nNode;
			if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) {
				pnFile = nullptr;
				for ( auto aOut : nNode.vOut ) {
					if ( aOut < vEdges.size() && vEdges[aOut].ui32Relation == CPeDependencies::MX_R_APISET_HOST && vEdges[aOut].sTo < vNodes.size() ) {
						pnFile = &vNodes[vEdges[aOut].sTo];
						break;
					}
				}
			}
			if ( pnFile && pnFile->ui32Kind == CPeDependencies::MX_NK_PHYSICAL && pnFile->wsPath.size() ) {
				wsLocate = pnFile->wsPath;
				if ( pnFile != &vNodes[0] && (pnFile->ui32Status == CPeDependencies::MX_S_RESOLVED || pnFile->ui32Status == CPeDependencies::MX_S_MISSING_SYMBOLS ||
					pnFile->ui32Status == CPeDependencies::MX_S_WRONG_MACHINE || pnFile->ui32Status == CPeDependencies::MX_S_INCOMPLETE) ) { wsOpen = pnFile->wsPath; }
			}
		}
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), wsOpen.size() ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), (bSel && ImportEdge( m_sSelRow ) != SIZE_MAX) ? TRUE : FALSE ); }
		if ( m_pwButtons[2] ) { ::EnableWindow( m_pwButtons[2]->Wnd(), wsLocate.size() ? TRUE : FALSE ); }

		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( !bSel ) {
			m_ppgProperties->SetGroups( vGroups );
			m_ptDetail->SetColumns( std::vector<CPeTable::MX_COLUMN>() );
			return;
		}
		const MX_VIEW_ROW & vrRow = m_vRows[m_sSelRow];
		const CPeDependencies::MX_NODE & nNode = vNodes[vrRow.sNode];
		const CPeDependencies::MX_EDGE * peEdge = vrRow.sEdge < vEdges.size() ? &vEdges[vrRow.sEdge] : nullptr;
		const uint32_t ui32Status = RowStatus( vrRow );
		const COLORREF crSubtle = Colors().crSubtle;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fColumn = []( std::vector<CPeTable::MX_COLUMN> &_vColumns, const CSecureWString &_swsTitle, int _iWidth, bool _bStretch, bool _bMono ) {
			CPeTable::MX_COLUMN cColumn;
			cColumn.swsTitle = _swsTitle;
			cColumn.iWidth = _iWidth;
			cColumn.bStretch = _bStretch;
			cColumn.bMono = _bMono;
			cColumn.bTextSort = true;
			_vColumns.push_back( cColumn );
		};

		switch ( sTab ) {
			case MX_IT_TRACE : {
				std::vector<CPeTable::MX_COLUMN> vColumns;
				fColumn( vColumns, _DEC_WS_E38B5102_Step, 48, false, false );
				vColumns.back().bTextSort = false;
				fColumn( vColumns, _DEC_WS_58267A45_Source, 150, false, false );
				fColumn( vColumns, _DEC_WS_4A430CE7_Candidate, 300, true, false );
				fColumn( vColumns, _DEC_WS_FF01545E_Outcome, 190, false, false );
				m_ptDetail->SetColumns( vColumns );
				m_ptDetail->SetEmptyText( vrRow.sNode == 0 ? _DEC_WS_D316395B_The_analyzed_file_is_not_searched_for_ : _DEC_WS_2C433674_No_resolution_steps_were_recorded_ );
				std::vector<CPeTable::MX_ROW> vRows;
				for ( size_t I = 0; I < nNode.vTrace.size(); ++I ) {
					const auto & tsStep = nNode.vTrace[I];
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					rRow.vCells = { CPeFormat::Dec( I + 1 ), SourceName( tsStep.ui32Source ), tsStep.wsCandidate.size() ? CSecureWString( tsStep.wsCandidate ) : _DEC_WS_94B798A6_Not_listed, OutcomeName( tsStep ) };
					rRow.vSortKeys = { I, tsStep.ui32Source, 0, tsStep.ui32Outcome };
					COLORREF crOutcome = crSubtle;
					wchar_t wcIcon = 0;
					switch ( tsStep.ui32Outcome ) {
						case CPeDependencies::MX_O_ACCEPTED : {}				MX_FALLTHROUGH
						case CPeDependencies::MX_O_APISET_MAPPED : { crOutcome = StatusColor( CPeDependencies::MX_S_RESOLVED ); wcIcon = wchar_t( 0xE73E ); break; }
						case CPeDependencies::MX_O_MACHINE_MISMATCH : { crOutcome = StatusColor( CPeDependencies::MX_S_WRONG_MACHINE ); wcIcon = wchar_t( 0xE7BA ); break; }
						case CPeDependencies::MX_O_ACCESS_DENIED : {}			MX_FALLTHROUGH
						case CPeDependencies::MX_O_INVALID_IMAGE : {}			MX_FALLTHROUGH
						case CPeDependencies::MX_O_APISET_NO_HOST : {}			MX_FALLTHROUGH
						case CPeDependencies::MX_O_UNSUPPORTED : { crOutcome = StatusColor( CPeDependencies::MX_S_MISSING_MODULE ); wcIcon = wchar_t( 0xE783 ); break; }
						default : {}
					}
					rRow.vColors = { CLR_INVALID, CLR_INVALID, tsStep.wsCandidate.size() ? CLR_INVALID : crSubtle, crOutcome };
					rRow.vIcons = { 0, 0, 0, wcIcon };
					vRows.push_back( std::move( rRow ) );
				}
				m_ptDetail->SetRows( vRows );
				break;
			}
			case MX_IT_SYMBOLS : {
				std::vector<CPeTable::MX_COLUMN> vColumns;
				fColumn( vColumns, _DEC_WS_DDCE6D39_Requesting_Module, 150, false, false );
				fColumn( vColumns, _DEC_WS_EB6433CF_Symbol, 220, true, false );
				fColumn( vColumns, _DEC_WS_F7B0B433_Lookup, 72, false, false );
				fColumn( vColumns, _DEC_WS_14C6C425_Result, 120, false, false );
				fColumn( vColumns, _DEC_WS_C887A0FC_Forwarder___Host, 200, true, false );
				m_ptDetail->SetColumns( vColumns );
				m_ptDetail->SetEmptyText( _DEC_WS_C315F6D0_No_symbols_are_required_from_this_module_ );
				std::vector<size_t> vOrder;
				if ( peEdge ) { vOrder.push_back( vrRow.sEdge ); }
				for ( auto aIn : nNode.vIn ) {
					if ( aIn != vrRow.sEdge ) { vOrder.push_back( aIn ); }
				}
				std::vector<CPeTable::MX_ROW> vRows;
				for ( auto aEdge : vOrder ) {
					if ( aEdge >= vEdges.size() ) { continue; }
					const CSecureWString swsFrom = NodeName( vEdges[aEdge].sFrom );
					for ( auto & aSym : vEdges[aEdge].vSymbols ) {
						if ( vRows.size() >= 10000 ) { break; }
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( vRows.size() );
						rRow.vCells = { swsFrom, SymbolText( aSym ), aSym.bByOrdinal ? _DEC_WS_39F28E9F_Ordinal : _DEC_WS_FE11D138_Name, SymbolResultName( aSym.ui32Result ), CPeFormat::Wide( aSym.sDetail ) };
						const bool bBad = aSym.ui32Result != CPeDependencies::MX_SR_NOT_CHECKED && !aSym.bSatisfied;
						COLORREF crResult = crSubtle;
						wchar_t wcIcon = 0;
						if ( bBad ) {
							crResult = StatusColor( CPeDependencies::MX_S_MISSING_MODULE );
							wcIcon = wchar_t( 0xE783 );
						}
						else if ( aSym.ui32Result != CPeDependencies::MX_SR_NOT_CHECKED ) {
							crResult = StatusColor( CPeDependencies::MX_S_RESOLVED );
							wcIcon = wchar_t( 0xE73E );
						}
						rRow.vColors = { CLR_INVALID, bBad ? crResult : CLR_INVALID, CLR_INVALID, crResult, CLR_INVALID };
						rRow.vIcons = { 0, 0, 0, wcIcon, 0 };
						if ( aEdge == vrRow.sEdge && vOrder.size() > 1 ) { rRow.vNotes = { _DEC_WS_BFAB06FB_this_row }; }
						vRows.push_back( std::move( rRow ) );
					}
				}
				m_ptDetail->SetRows( vRows );
				break;
			}
			case MX_IT_REQUIRED_BY : {
				std::vector<CPeTable::MX_COLUMN> vColumns;
				fColumn( vColumns, _DEC_WS_DDCE6D39_Requesting_Module, 160, false, false );
				fColumn( vColumns, _DEC_WS_38359F58_Relationship, 104, false, false );
				fColumn( vColumns, _DEC_WS_5390AB98_Required_Symbols, 120, false, false );
				fColumn( vColumns, _DEC_WS_8A26E8A3_Dependency_Chain, 300, true, false );
				m_ptDetail->SetColumns( vColumns );
				m_ptDetail->SetEmptyText( vrRow.sNode == 0 ? _DEC_WS_40999FC3_The_analyzed_file_is_the_root_of_the_tree_ : _DEC_WS_81246782_No_module_requires_this_one_ );
				std::vector<CPeTable::MX_ROW> vRows;
				for ( auto aIn : nNode.vIn ) {
					if ( aIn >= vEdges.size() || vRows.size() >= 4096 ) { continue; }
					const CPeDependencies::MX_EDGE & eEdge = vEdges[aIn];
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( vRows.size() );
					std::vector<size_t> vChain = ShortestPath( eEdge.sFrom );
					vChain.push_back( aIn );
					CSecureWString swsCount = CPeFormat::Dec( eEdge.vSymbols.size() );
					if ( eEdge.ui32Missing ) { swsCount += _DEC_WS_E1E89EA7___ + CPeFormat::Dec( eEdge.ui32Missing ) + _DEC_WS_6E95F48E__missing_; }
					rRow.vCells = { NodeName( eEdge.sFrom ), RelationName( eEdge.ui32Relation ), swsCount, ChainText( vChain ) };
					rRow.vSortKeys = { 0, eEdge.ui32Relation, eEdge.vSymbols.size(), vChain.size() };
					rRow.vColors = { RGB( 0x1F, 0x6F, 0xC5 ), CLR_INVALID, eEdge.ui32Missing ? StatusColor( CPeDependencies::MX_S_MISSING_SYMBOLS ) : CLR_INVALID, crSubtle };
					if ( aIn == vrRow.sEdge ) { rRow.vNotes = { _DEC_WS_BFAB06FB_this_row }; }
					m_vDetailEdges.push_back( aIn );
					vRows.push_back( std::move( rRow ) );
				}
				m_ptDetail->SetRows( vRows );
				break;
			}
			default : {
				CPePropertyGrid::MX_GROUP gIdentity;
				gIdentity.swsTitle = _DEC_WS_50FC6AF6_Module_Identity;
				fProp( gIdentity, _DEC_WS_B9336CFD_Module_Name, NodeName( vrRow.sNode ), false );
				CSecureWString swsKind;
				switch ( nNode.ui32Kind ) {
					case CPeDependencies::MX_NK_APISET : { swsKind = _DEC_WS_253D69BF_API_Set_contract; break; }
					case CPeDependencies::MX_NK_PHYSICAL : { swsKind = vrRow.sNode == 0 ? _DEC_WS_B3EC0C6C_Analyzed_file : _DEC_WS_CBBD8BD5_Module_file; break; }
					default : { swsKind = _DEC_WS_24DB7098_Unresolved_name; }
				}
				fProp( gIdentity, _DEC_WS_93E38B92_Identity, swsKind, false );
				fProp( gIdentity, _DEC_WS_7CAC602A_Status, vrRow.bCycle ? _DEC_WS_C60D23C9_Circular_reference : StatusName( ui32Status ), false );
				if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) {
					fProp( gIdentity, _DEC_WS_B323CDE0_Host_Module, CPeFormat::Wide( nNode.sApiSetHost ), false );
					CSecureWString swsHostPath;
					for ( auto aOut : nNode.vOut ) {
						if ( aOut < vEdges.size() && vEdges[aOut].ui32Relation == CPeDependencies::MX_R_APISET_HOST && vEdges[aOut].sTo < vNodes.size() ) {
							swsHostPath = vNodes[vEdges[aOut].sTo].wsPath;
							break;
						}
					}
					fProp( gIdentity, _DEC_WS_8C5856EE_Host_Path, swsHostPath, false );
					fProp( gIdentity, _DEC_WS_BF224464_Schema, m_rResult.wsApiSetSchema.size() ? CSecureWString( m_rResult.wsApiSetSchema ) : CSecureWString(), false );
					fProp( gIdentity, _DEC_WS_4D8F4CCD_Schema_Version, m_rResult.ui32ApiSetVersion ? CPeFormat::Dec( m_rResult.ui32ApiSetVersion ) : _DEC_WS_B840A1B7_Not_readable, false );
				}
				else {
					fProp( gIdentity, _DEC_WS_401FA42F_Resolved_Path, nNode.wsPath, false );
					fProp( gIdentity, _DEC_WS_DAB8E618_Machine, nNode.ui16Machine ? (CPeFormat::MachineName( nNode.ui16Machine ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( nNode.ui16Machine, 4 ) + _DEC_WS_90B077E1__) : CSecureWString(), false );
					fProp( gIdentity, _DEC_WS_46860BA0_File_Version, nNode.wsVersion, false );
					fProp( gIdentity, _DEC_WS_84B3BF3D_Located_Via, nNode.ui32Source == CPeDependencies::MX_SRC_NONE ? _DEC_WS_727DD0BD_Not_located : SourceName( nNode.ui32Source ), false );
				}
				fProp( gIdentity, _DEC_WS_23938273_Search_Steps, CPeFormat::Dec( nNode.vTrace.size() ), false );
				vGroups.push_back( gIdentity );

				CPePropertyGrid::MX_GROUP gRel;
				gRel.swsTitle = _DEC_WS_38D3A2EB_Dependency_Relationship;
				if ( peEdge ) {
					fProp( gRel, _DEC_WS_0124FB4F_Requested_As, CPeFormat::Wide( peEdge->sName ), false );
					fProp( gRel, _DEC_WS_38359F58_Relationship, RelationName( peEdge->ui32Relation ), false );
					fProp( gRel, _DEC_WS_CADC4192_Requested_By, NodeName( peEdge->sFrom ), false );
					fProp( gRel, _DEC_WS_CD3CDF0E_Import_Descriptor, peEdge->ui32Descriptor != 0xFFFFFFFF ? (_DEC_WS_70659EFF__ + CPeFormat::Dec( peEdge->ui32Descriptor )) : CSecureWString(), false );
					fProp( gRel, _DEC_WS_5390AB98_Required_Symbols, CPeFormat::Dec( peEdge->vSymbols.size() ), false );
					fProp( gRel, _DEC_WS_3FD68093_Missing_Symbols, CPeFormat::Dec( peEdge->ui32Missing ), false );
				}
				else {
					fProp( gRel, _DEC_WS_38359F58_Relationship, vrRow.sNode == 0 ? RelationName( CPeDependencies::MX_R_ROOT ) : _DEC_WS_715EEC06_Several__unique_view_, false );
					size_t sSyms = 0, sMissing = 0;
					for ( auto aIn : nNode.vIn ) {
						if ( aIn < vEdges.size() ) {
							sSyms += vEdges[aIn].vSymbols.size();
							sMissing += vEdges[aIn].ui32Missing;
						}
					}
					fProp( gRel, _DEC_WS_5390AB98_Required_Symbols, CPeFormat::Dec( sSyms ), false );
					fProp( gRel, _DEC_WS_3FD68093_Missing_Symbols, CPeFormat::Dec( sMissing ), false );
				}
				fProp( gRel, _DEC_WS_117ACD35_Required_By, CPeFormat::Dec( nNode.vIn.size() ) + (nNode.vIn.size() == 1 ? _DEC_WS_EF376169__module : _DEC_WS_2F8F2196__modules), false );
				fProp( gRel, _DEC_WS_9A3E4298_Requires, CPeFormat::Dec( nNode.vOut.size() ) + (nNode.vOut.size() == 1 ? _DEC_WS_EF376169__module : _DEC_WS_2F8F2196__modules), false );
				fProp( gRel, _DEC_WS_8A26E8A3_Dependency_Chain, vrRow.sNode == 0 ? NodeName( 0 ) : ChainText( m_ui32View == MX_V_TREE ? RowChain( m_sSelRow ) : ShortestPath( vrRow.sNode ) ), false );
				gRel.swsNote = Diagnostic( m_sSelRow );
				gRel.crNote = vrRow.bCycle ? crSubtle : StatusColor( ui32Status );
				vGroups.push_back( gRel );
			}
		}
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Fills the profile drop-down from CPeDependencies::Profiles().
	 **/
	void CPeDependenciesPage::FillProfiles() {
		if ( !m_pwProfile ) { return; }
		const auto & vProfiles = CPeDependencies::Profiles();
		::SendMessageW( m_pwProfile->Wnd(), CB_RESETCONTENT, 0, 0 );
		for ( auto & aProfile : vProfiles ) {
			::SendMessageW( m_pwProfile->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aProfile.swsName.c_str()) );
		}
		if ( m_sProfile >= vProfiles.size() ) { m_sProfile = 0; }
		::SendMessageW( m_pwProfile->Wnd(), CB_SETCURSEL, WPARAM( m_sProfile ), 0 );
	}

	/**
	 * Loads the selected profile into the environment panel.
	 **/
	void CPeDependenciesPage::LoadEnvironmentPanel() {
		const auto & vProfiles = CPeDependencies::Profiles();
		if ( m_sProfile >= vProfiles.size() ) { return; }
		const CPeDependencies::MX_ENVIRONMENT & eEnv = vProfiles[m_sProfile];
		size_t sMachine = 0;
		for ( size_t I = 0; I < std::size( g_ui16Machines ); ++I ) {
			if ( g_ui16Machines[I] == eEnv.ui16Machine ) { sMachine = I; }
		}
		if ( m_pwEnv[0] ) { ::SendMessageW( m_pwEnv[0]->Wnd(), CB_SETCURSEL, WPARAM( sMachine ), 0 ); }
		if ( m_pwEnv[1] ) { ::SendMessageW( m_pwEnv[1]->Wnd(), CB_SETCURSEL, !eEnv.bSystemDirs ? 2 : (!eEnv.bPath ? 1 : 0), 0 ); }
		if ( m_pwEnv[2] ) { ::SetWindowTextW( m_pwEnv[2]->Wnd(), eEnv.wsAppDir.c_str() ); }
		if ( m_pwEnv[3] ) { ::SetWindowTextW( m_pwEnv[3]->Wnd(), eEnv.wsSystemDir.c_str() ); }
		if ( m_pwEnv[4] ) {
			std::wstring wsDirs;
			for ( auto & aDir : eEnv.vExtraDirs ) {
				if ( wsDirs.size() ) { wsDirs.push_back( L';' ); }
				wsDirs += aDir;
			}
			::SetWindowTextW( m_pwEnv[4]->Wnd(), wsDirs.c_str() );
		}
		if ( m_pwEnv[5] ) { ::SendMessageW( m_pwEnv[5]->Wnd(), BM_SETCHECK, eEnv.bKnownDlls ? BST_CHECKED : BST_UNCHECKED, 0 ); }
		if ( m_pwEnv[6] ) { ::SetWindowTextW( m_pwEnv[6]->Wnd(), eEnv.wsApiSetSchema.c_str() ); }
	}

	/**
	 * Reads the environment panel into the profiles (creating or updating the custom profile) and starts an analysis.
	 **/
	void CPeDependenciesPage::ApplyEnvironmentPanel() {
		auto & vProfiles = CPeDependencies::Profiles();
		if ( m_sProfile >= vProfiles.size() ) { m_sProfile = 0; }
		CPeDependencies::MX_ENVIRONMENT eEnv = vProfiles[m_sProfile];
		auto fTrim = []( std::wstring _wsText ) {
			while ( _wsText.size() && (_wsText.back() == L' ' || _wsText.back() == L'"' || _wsText.back() == L'\t') ) { _wsText.pop_back(); }
			while ( _wsText.size() && (_wsText.front() == L' ' || _wsText.front() == L'"' || _wsText.front() == L'\t') ) { _wsText.erase( _wsText.begin() ); }
			return _wsText;
		};
		const LRESULT lrMachine = m_pwEnv[0] ? ::SendMessageW( m_pwEnv[0]->Wnd(), CB_GETCURSEL, 0, 0 ) : 0;
		eEnv.ui16Machine = (lrMachine >= 0 && size_t( lrMachine ) < std::size( g_ui16Machines )) ? g_ui16Machines[size_t( lrMachine )] : 0;
		const LRESULT lrContext = m_pwEnv[1] ? ::SendMessageW( m_pwEnv[1]->Wnd(), CB_GETCURSEL, 0, 0 ) : 0;
		eEnv.bSystemDirs = lrContext != 2;
		eEnv.bPath = lrContext == 0 || lrContext < 0;
		eEnv.wsAppDir = fTrim( ControlText( m_pwEnv[2] ) );
		eEnv.wsSystemDir = fTrim( ControlText( m_pwEnv[3] ) );
		eEnv.vExtraDirs.clear();
		{
			const std::wstring wsDirs = ControlText( m_pwEnv[4] );
			size_t sStart = 0;
			while ( sStart <= wsDirs.size() && eEnv.vExtraDirs.size() < 64 ) {
				size_t sEnd = wsDirs.find( L';', sStart );
				if ( sEnd == std::wstring::npos ) { sEnd = wsDirs.size(); }
				const std::wstring wsDir = fTrim( wsDirs.substr( sStart, sEnd - sStart ) );
				if ( wsDir.size() ) { eEnv.vExtraDirs.push_back( wsDir ); }
				sStart = sEnd + 1;
			}
		}
		eEnv.bKnownDlls = m_pwEnv[5] && ::SendMessageW( m_pwEnv[5]->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
		eEnv.wsApiSetSchema = fTrim( ControlText( m_pwEnv[6] ) );
		if ( m_sProfile < 2 ) {
			eEnv.swsName = _DEC_WS_F22813AD_Custom;
			if ( vProfiles.size() < 3 ) { vProfiles.push_back( eEnv ); }
			else {
				eEnv.swsName = vProfiles[2].swsName;
				vProfiles[2] = eEnv;
			}
			m_sProfile = 2;
		}
		else { vProfiles[m_sProfile] = eEnv; }
		FillProfiles();
		ShowEnvironmentPanel( false );
		StartAnalysis();
	}

	/**
	 * Opens or closes the environment panel.
	 *
	 * \param _bOpen If true, the panel is shown.
	 **/
	void CPeDependenciesPage::ShowEnvironmentPanel( bool _bOpen ) {
		m_bEnvOpen = _bOpen;
		if ( _bOpen ) { LoadEnvironmentPanel(); }
		for ( auto aControl : m_pwEnv ) {
			if ( aControl ) { ::ShowWindow( aControl->Wnd(), _bOpen ? SW_SHOW : SW_HIDE ); }
		}
		Layout();
		if ( _bOpen && m_pwEnv[0] ) { ::SetFocus( m_pwEnv[0]->Wnd() ); }
	}

	/**
	 * Expands the first occurrence of every module.
	 **/
	void CPeDependenciesPage::ExpandAll() {
		if ( !m_bHaveResult || m_rResult.vNodes.empty() ) { return; }
		const auto & vNodes = m_rResult.vNodes;
		const auto & vEdges = m_rResult.vEdges;
		std::vector<uint8_t> vDone( vNodes.size(), 0 );
		std::vector<std::pair<size_t, std::string>> vStack;
		vStack.emplace_back( 0, std::string() );
		size_t sVisited = 0;
		while ( vStack.size() && sVisited < g_sMaxRows ) {
			std::pair<size_t, std::string> pTop = std::move( vStack.back() );
			vStack.pop_back();
			++sVisited;
			if ( pTop.first >= vNodes.size() || vDone[pTop.first] || vNodes[pTop.first].vOut.empty() ) { continue; }
			vDone[pTop.first] = 1;
			m_sExpanded.insert( pTop.second );
			const auto & vOut = vNodes[pTop.first].vOut;
			for ( size_t I = vOut.size(); I-- > 0; ) {
				if ( vOut[I] >= vEdges.size() ) { continue; }
				std::string sKey = pTop.second;
				sKey.push_back( '/' );
				sKey += std::to_string( vOut[I] );
				vStack.emplace_back( vEdges[vOut[I]].sTo, std::move( sKey ) );
			}
		}
	}

	/**
	 * Selects the row that shows a module under a requester, expanding the tree along the shortest path (tree view) or selecting the requester (unique view).
	 *
	 * \param _sEdge The edge from the requester to the module.
	 **/
	void CPeDependenciesPage::NavigateToEdge( size_t _sEdge ) {
		if ( !m_bHaveResult || _sEdge >= m_rResult.vEdges.size() ) { return; }
		const size_t sFrom = m_rResult.vEdges[_sEdge].sFrom;
		if ( m_ui32View == MX_V_TREE ) {
			const std::vector<size_t> vPath = ShortestPath( sFrom );
			std::string sKey;
			m_sExpanded.insert( sKey );
			m_sFilterCollapsed.erase( sKey );
			for ( auto aEdge : vPath ) {
				sKey.push_back( '/' );
				sKey += std::to_string( aEdge );
				m_sExpanded.insert( sKey );
				m_sFilterCollapsed.erase( sKey );
			}
			m_sSelKey = sKey;
		}
		else { m_sSelKey.clear(); }
		m_sSelNode = sFrom;
		Rebuild();
		if ( m_sSelRow >= m_vRows.size() || m_vRows[m_sSelRow].sNode != sFrom ) {
			m_ui32StatusFilter = MX_SF_ALL;
			m_swsFilter.clear();
			m_sFilterCollapsed.clear();
			if ( m_pwStatus ) { ::SendMessageW( m_pwStatus->Wnd(), CB_SETCURSEL, 0, 0 ); }
			if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			m_sSelNode = sFrom;
			Rebuild();
		}
		Layout();
		if ( m_ptTable ) { ::SetFocus( m_ptTable->Wnd() ); }
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the status shown for a row.
	 *
	 * \param _vrRow The row.
	 * \return Returns the status (CPeDependencies::MX_STATUS).
	 **/
	uint32_t CPeDependenciesPage::RowStatus( const MX_VIEW_ROW &_vrRow ) const {
		if ( _vrRow.sNode >= m_rResult.vNodes.size() ) { return CPeDependencies::MX_S_INCOMPLETE; }
		uint32_t ui32Status = m_rResult.vNodes[_vrRow.sNode].ui32Status;
		if ( _vrRow.sEdge < m_rResult.vEdges.size() && (ui32Status == CPeDependencies::MX_S_RESOLVED || ui32Status == CPeDependencies::MX_S_MISSING_SYMBOLS) ) {
			ui32Status = m_rResult.vEdges[_vrRow.sEdge].ui32Missing ? CPeDependencies::MX_S_MISSING_SYMBOLS : CPeDependencies::MX_S_RESOLVED;
		}
		return ui32Status;
	}

	/**
	 * Determines whether a row passes the Status filter and the filter text.
	 *
	 * \param _sNode The node.
	 * \param _sEdge The edge, or SIZE_MAX (the unique view checks every incoming edge).
	 * \param _ui32Status The status shown for the row.
	 * \return Returns true if the row matches.
	 **/
	bool CPeDependenciesPage::Matches( size_t _sNode, size_t _sEdge, uint32_t _ui32Status ) const {
		if ( _sNode >= m_rResult.vNodes.size() ) { return false; }
		const CPeDependencies::MX_NODE & nNode = m_rResult.vNodes[_sNode];
		const bool bMissing = _sEdge < m_rResult.vEdges.size() ? m_rResult.vEdges[_sEdge].ui32Missing != 0 : nNode.bMissingSymbols;
		switch ( m_ui32StatusFilter ) {
			case MX_SF_PROBLEMS : { if ( !CPeDependencies::IsProblem( _ui32Status ) && !bMissing ) { return false; } break; }
			case MX_SF_RESOLVED : { if ( _ui32Status != CPeDependencies::MX_S_RESOLVED ) { return false; } break; }
			case MX_SF_MISSING_MODULE : { if ( _ui32Status != CPeDependencies::MX_S_MISSING_MODULE ) { return false; } break; }
			case MX_SF_WRONG_MACHINE : { if ( _ui32Status != CPeDependencies::MX_S_WRONG_MACHINE ) { return false; } break; }
			case MX_SF_MISSING_SYMBOLS : { if ( !bMissing && _ui32Status != CPeDependencies::MX_S_MISSING_SYMBOLS ) { return false; } break; }
			case MX_SF_APISET : { if ( nNode.ui32Kind != CPeDependencies::MX_NK_APISET ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		if ( _sNode < m_vNodeHay.size() && m_vNodeHay[_sNode].find( m_swsFilter ) != CSecureWString::npos ) { return true; }
		if ( StatusName( _ui32Status ).find( m_swsFilter ) != CSecureWString::npos ) { return true; }
		if ( _sEdge < m_rResult.vEdges.size() ) {
			return _sEdge < m_vEdgeHay.size() && m_vEdgeHay[_sEdge].find( m_swsFilter ) != CSecureWString::npos;
		}
		for ( auto aIn : nNode.vIn ) {
			if ( aIn < m_vEdgeHay.size() && m_vEdgeHay[aIn].find( m_swsFilter ) != CSecureWString::npos ) { return true; }
		}
		return false;
	}

	/**
	 * Builds the searchable text of the nodes and edges if it has not been built.
	 **/
	void CPeDependenciesPage::BuildHaystacks() {
		if ( m_vNodeHay.size() == m_rResult.vNodes.size() && m_vEdgeHay.size() == m_rResult.vEdges.size() ) { return; }
		m_vNodeHay.assign( m_rResult.vNodes.size(), CSecureWString() );
		m_vEdgeHay.assign( m_rResult.vEdges.size(), CSecureWString() );
		auto fLower = []( CSecureWString &_swsText ) {
			if ( _swsText.size() ) { ::CharLowerBuffW( _swsText.data(), DWORD( _swsText.size() ) ); }
		};
		for ( size_t I = 0; I < m_rResult.vNodes.size(); ++I ) {
			const auto & nNode = m_rResult.vNodes[I];
			CSecureWString & swsHay = m_vNodeHay[I];
			swsHay = NodeName( I );
			swsHay.push_back( L'\n' );
			swsHay += nNode.wsPath;
			swsHay.push_back( L'\n' );
			swsHay += StatusName( nNode.ui32Status );
			swsHay.push_back( L'\n' );
			if ( nNode.ui16Machine ) { swsHay += CPeFormat::MachineName( nNode.ui16Machine ); }
			swsHay.push_back( L'\n' );
			swsHay += CPeFormat::Wide( nNode.sApiSetHost );
			swsHay.push_back( L'\n' );
			if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) { swsHay += _DEC_WS_253D69BF_API_Set_contract; }
			if ( I == 0 ) { swsHay += RelationName( CPeDependencies::MX_R_ROOT ); }
			fLower( swsHay );
		}
		for ( size_t I = 0; I < m_rResult.vEdges.size(); ++I ) {
			const auto & eEdge = m_rResult.vEdges[I];
			CSecureWString & swsHay = m_vEdgeHay[I];
			swsHay = CPeFormat::Wide( eEdge.sName );
			swsHay.push_back( L'\n' );
			swsHay += RelationName( eEdge.ui32Relation );
			for ( auto & aSym : eEdge.vSymbols ) {
				swsHay.push_back( L'\n' );
				swsHay += SymbolText( aSym );
				if ( aSym.sDetail.size() ) {
					swsHay.push_back( L' ' );
					swsHay += CPeFormat::Wide( aSym.sDetail );
				}
			}
			fLower( swsHay );
		}
	}

	/**
	 * Finds the shortest chain of edges from the analyzed file to a node.
	 *
	 * \param _sNode The node.
	 * \return Returns the edges, from the root.
	 **/
	std::vector<size_t> CPeDependenciesPage::ShortestPath( size_t _sNode ) const {
		std::vector<size_t> vRet;
		const auto & vNodes = m_rResult.vNodes;
		const auto & vEdges = m_rResult.vEdges;
		if ( _sNode >= vNodes.size() || _sNode == 0 ) { return vRet; }
		std::vector<size_t> vVia( vNodes.size(), SIZE_MAX );
		std::vector<uint8_t> vSeen( vNodes.size(), 0 );
		std::deque<size_t> dQueue;
		dQueue.push_back( 0 );
		vSeen[0] = 1;
		while ( dQueue.size() && !vSeen[_sNode] ) {
			const size_t sCur = dQueue.front();
			dQueue.pop_front();
			for ( auto aOut : vNodes[sCur].vOut ) {
				if ( aOut >= vEdges.size() ) { continue; }
				const size_t sTo = vEdges[aOut].sTo;
				if ( sTo >= vNodes.size() || vSeen[sTo] ) { continue; }
				vSeen[sTo] = 1;
				vVia[sTo] = aOut;
				dQueue.push_back( sTo );
			}
		}
		for ( size_t sCur = _sNode; sCur != 0 && sCur < vNodes.size() && vVia[sCur] != SIZE_MAX && vRet.size() < vNodes.size(); sCur = vEdges[vVia[sCur]].sFrom ) {
			vRet.push_back( vVia[sCur] );
		}
		std::reverse( vRet.begin(), vRet.end() );
		return vRet;
	}

	/**
	 * Formats a chain of edges as module names.
	 *
	 * \param _vEdges The edges, from the root.
	 * \return Returns the text.
	 **/
	CSecureWString CPeDependenciesPage::ChainText( const std::vector<size_t> &_vEdges ) const {
		CSecureWString swsText = NodeName( 0 );
		for ( auto aEdge : _vEdges ) {
			if ( aEdge >= m_rResult.vEdges.size() ) { continue; }
			AppendArrow( swsText );
			swsText += NodeName( m_rResult.vEdges[aEdge].sTo );
		}
		return swsText;
	}

	/**
	 * Gets the chain of edges that leads to a row.
	 *
	 * \param _sRow The row.
	 * \return Returns the edges, from the root.
	 **/
	std::vector<size_t> CPeDependenciesPage::RowChain( size_t _sRow ) const {
		std::vector<size_t> vRet;
		for ( size_t I = _sRow; I < m_vRows.size() && vRet.size() <= m_vRows.size(); I = m_vRows[I].sParent ) {
			if ( m_vRows[I].sEdge != SIZE_MAX ) { vRet.push_back( m_vRows[I].sEdge ); }
		}
		std::reverse( vRet.begin(), vRet.end() );
		return vRet;
	}

	/**
	 * Gets the edge Go to Imports uses for a row (an edge from the analyzed file with an import descriptor).
	 *
	 * \param _sRow The row.
	 * \return Returns the edge, or SIZE_MAX.
	 **/
	size_t CPeDependenciesPage::ImportEdge( size_t _sRow ) const {
		if ( _sRow >= m_vRows.size() ) { return SIZE_MAX; }
		const auto & vEdges = m_rResult.vEdges;
		const MX_VIEW_ROW & vrRow = m_vRows[_sRow];
		if ( vrRow.sEdge < vEdges.size() && vEdges[vrRow.sEdge].sFrom == 0 && vEdges[vrRow.sEdge].ui32Descriptor != 0xFFFFFFFF ) { return vrRow.sEdge; }
		if ( vrRow.sNode >= m_rResult.vNodes.size() ) { return SIZE_MAX; }
		for ( auto aIn : m_rResult.vNodes[vrRow.sNode].vIn ) {
			if ( aIn < vEdges.size() && vEdges[aIn].sFrom == 0 && vEdges[aIn].ui32Descriptor != 0xFFFFFFFF ) { return aIn; }
		}
		return SIZE_MAX;
	}

	/**
	 * Gets the name of a node.
	 *
	 * \param _sNode The node.
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::NodeName( size_t _sNode ) const {
		if ( _sNode >= m_rResult.vNodes.size() ) { return CPeFormat::Dash(); }
		const auto & nNode = m_rResult.vNodes[_sNode];
		if ( nNode.sName.size() ) { return CPeFormat::Wide( nNode.sName ); }
		const size_t sSlash = nNode.wsPath.find_last_of( _DEC_WS_FC063DFE___.c_str() );
		return CSecureWString( sSlash == std::wstring::npos ? nNode.wsPath : nNode.wsPath.substr( sSlash + 1 ) );
	}

	/**
	 * Gets the explanation of a row's status.
	 *
	 * \param _sRow The row.
	 * \return Returns the text.
	 **/
	CSecureWString CPeDependenciesPage::Diagnostic( size_t _sRow ) const {
		if ( _sRow >= m_vRows.size() || m_vRows[_sRow].sNode >= m_rResult.vNodes.size() ) { return CSecureWString(); }
		const MX_VIEW_ROW & vrRow = m_vRows[_sRow];
		const auto & nNode = m_rResult.vNodes[vrRow.sNode];
		const CPeDependencies::MX_EDGE * peEdge = vrRow.sEdge < m_rResult.vEdges.size() ? &m_rResult.vEdges[vrRow.sEdge] : nullptr;
		const uint32_t ui32Status = RowStatus( vrRow );
		const CSecureWString swsName = NodeName( vrRow.sNode );
		CSecureWString swsText;
		if ( vrRow.bCycle ) {
			swsText = swsName + _DEC_WS_5F90F224__already_appears_above_in_this_chain___Its_dependencies_are_not_repeated_here__the_cycle_does_not_stop_the_loader_by_itself_;
			return swsText;
		}
		switch ( ui32Status ) {
			case CPeDependencies::MX_S_ROOT : {
				swsText = _DEC_WS_505FB45B_This_is_the_analyzed_file___Its_dependencies_were_resolved_against_the_ + ProfileName() + _DEC_WS_102700A8__profile_without_loading_or_running_any_module_;
				break;
			}
			case CPeDependencies::MX_S_RESOLVED : {
				swsText = swsName + _DEC_WS_68D48674__was_found;
				if ( nNode.ui32Source != CPeDependencies::MX_SRC_NONE ) { swsText += _DEC_WS_4939ADD8__via_ + SourceName( nNode.ui32Source ); }
				swsText += _DEC_WS_3DDDEFB4___matches_the_target_machine__and_exports_every_symbol_ + (peEdge ? _DEC_WS_AB77796D_this_relationship_requires_ : _DEC_WS_5EF1D821_its_requesters_require_);
				break;
			}
			case CPeDependencies::MX_S_MISSING_MODULE : {
				swsText = _DEC_WS_395A01BE_No_file_named_ + swsName + _DEC_WS_60900254__was_found_in_any_location_of_the_search_order___The_Resolution_Trace_tab_lists_every_place_that_was_checked_;
				break;
			}
			case CPeDependencies::MX_S_WRONG_MACHINE : {
				swsText = _DEC_WS_F08FB507_Only_a_file_for_ + CPeFormat::MachineName( nNode.ui16Machine ) + _DEC_WS_AE606C94__was_found__ + CSecureWString( nNode.wsPath ) + _DEC_WS_72D9F208____but_the_target_requires_ +
					CPeFormat::MachineName( m_rResult.ui16Machine ) + _DEC_WS_C66C89E0____The_loader_would_reject_it_;
				break;
			}
			case CPeDependencies::MX_S_MISSING_SYMBOLS : {
				size_t sShown = 0;
				CSecureWString swsList;
				uint32_t ui32Missing = 0;
				for ( auto aIn : nNode.vIn ) {
					if ( aIn >= m_rResult.vEdges.size() || (peEdge && aIn != vrRow.sEdge) ) { continue; }
					for ( auto & aSym : m_rResult.vEdges[aIn].vSymbols ) {
						if ( aSym.ui32Result == CPeDependencies::MX_SR_NOT_CHECKED || aSym.bSatisfied ) { continue; }
						++ui32Missing;
						if ( sShown < 6 ) {
							if ( sShown ) { swsList += _DEC_WS_43865999___; }
							swsList += SymbolText( aSym );
							++sShown;
						}
					}
				}
				swsText = swsName + _DEC_WS_F2A2FC50__was_found__but_ + CPeFormat::Dec( ui32Missing ) + (ui32Missing == 1 ? _DEC_WS_EEAC1139__required_symbol_is : _DEC_WS_83310A0A__required_symbols_are) + _DEC_WS_2A41AE3B__not_exported__ + swsList;
				if ( ui32Missing > sShown ) { swsText += _DEC_WS_43865999___ + Ellipsis(); }
				swsText.push_back( L'.' );
				break;
			}
			case CPeDependencies::MX_S_APISET_MAPPED : {
				swsText = _DEC_WS_D65B0499_The_API_Set_contract_maps_to_ + CPeFormat::Wide( nNode.sApiSetHost ) + _DEC_WS_E49500EB__in_the_schema_;
				if ( peEdge ? peEdge->ui32Missing : nNode.bMissingSymbols ) { swsText += _DEC_WS_8FD287C2___The_host_does_not_export_every_symbol_requested_through_the_contract_; }
				break;
			}
			case CPeDependencies::MX_S_APISET_UNRESOLVED : {
				swsText = m_rResult.ui32ApiSetVersion == 6 ? _DEC_WS_77662173_The_API_Set_schema_has_no_host_for_this_contract_ : _DEC_WS_71AE268C_The_API_Set_schema_could_not_be_read__only_schema_version_6_is_supported___so_the_contract_could_not_be_mapped_;
				break;
			}
			case CPeDependencies::MX_S_INVALID_IMAGE : {
				swsText = _DEC_WS_22BA506B_A_file_was_found__ + CSecureWString( nNode.wsPath ) + _DEC_WS_77C7FAD2____but_it_is_not_a_valid_PE_image_;
				break;
			}
			case CPeDependencies::MX_S_ACCESS_DENIED : {
				swsText = _DEC_WS_22BA506B_A_file_was_found__ + CSecureWString( nNode.wsPath ) + _DEC_WS_F349146B____but_it_could_not_be_opened_for_reading_;
				break;
			}
			default : {
				swsText = _DEC_WS_D59C62B0_The_analysis_stopped_before_the_imports_of_this_module_were_examined_;
			}
		}
		if ( peEdge && peEdge->ui32Relation == CPeDependencies::MX_R_DELAY && CPeDependencies::IsProblem( ui32Status ) ) {
			swsText += _DEC_WS_83BF8403___This_is_a_delay_load_dependency__so_the_failure_would_occur_only_when_the_first_of_its_functions_is_called_;
		}
		return swsText;
	}

	/**
	 * Gets the name of the selected profile.
	 *
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::ProfileName() const {
		const auto & vProfiles = CPeDependencies::Profiles();
		return m_sProfile < vProfiles.size() ? vProfiles[m_sProfile].swsName : CSecureWString();
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeDependenciesPage::StatusColor( uint32_t _ui32Status ) const {
		switch ( _ui32Status ) {
			case CPeDependencies::MX_S_ROOT : { return Colors().crAccent; }
			case CPeDependencies::MX_S_RESOLVED : { return RGB( 0x2E, 0x8B, 0x4F ); }
			case CPeDependencies::MX_S_APISET_MAPPED : { return RGB( 0x6B, 0x4F, 0xBB ); }
			case CPeDependencies::MX_S_WRONG_MACHINE : {}		MX_FALLTHROUGH
			case CPeDependencies::MX_S_MISSING_SYMBOLS : { return RGB( 0xC0, 0x5A, 0x0C ); }
			case CPeDependencies::MX_S_INCOMPLETE : { return Colors().crSubtle; }
			default : { return RGB( 0xC4, 0x2B, 0x1C ); }
		}
	}

	/**
	 * Gets the icon of a status.
	 *
	 * \param _ui32Status The status (CPeDependencies::MX_STATUS).
	 * \return Returns the Segoe MDL2 Assets glyph.
	 **/
	wchar_t CPeDependenciesPage::StatusIcon( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case CPeDependencies::MX_S_ROOT : { return wchar_t( 0xE8A5 ); }
			case CPeDependencies::MX_S_RESOLVED : { return wchar_t( 0xE73E ); }
			case CPeDependencies::MX_S_APISET_MAPPED : { return wchar_t( 0xE71B ); }
			case CPeDependencies::MX_S_WRONG_MACHINE : {}		MX_FALLTHROUGH
			case CPeDependencies::MX_S_MISSING_SYMBOLS : { return wchar_t( 0xE7BA ); }
			case CPeDependencies::MX_S_INCOMPLETE : { return wchar_t( 0xE916 ); }
			default : { return wchar_t( 0xE783 ); }
		}
	}

	/**
	 * Gets the name of a search source.
	 *
	 * \param _ui32Source The source (CPeDependencies::MX_SOURCE).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::SourceName( uint32_t _ui32Source ) {
		switch ( _ui32Source ) {
			case CPeDependencies::MX_SRC_APISET : { return _DEC_WS_85EDE520_API_Set_schema; }
			case CPeDependencies::MX_SRC_KNOWN_DLLS : { return _DEC_WS_3A7C48CA_Known_DLLs; }
			case CPeDependencies::MX_SRC_APP_DIR : { return _DEC_WS_52F3C516_Application_directory; }
			case CPeDependencies::MX_SRC_SYSTEM_DIR : { return _DEC_WS_55DAE90F_System_directory; }
			case CPeDependencies::MX_SRC_SYSTEM16_DIR : { return _DEC_WS_94FC442E_16_bit_system_directory; }
			case CPeDependencies::MX_SRC_WINDOWS_DIR : { return _DEC_WS_8CD1AFC4_Windows_directory; }
			case CPeDependencies::MX_SRC_EXTRA_DIR : { return _DEC_WS_34CC6C99_Additional_directory; }
			case CPeDependencies::MX_SRC_PATH : { return _DEC_WS_3DC166BB_PATH; }
			case CPeDependencies::MX_SRC_DIRECT : { return _DEC_WS_7381886C_Explicit_path; }
			default : { return _DEC_WS_727DD0BD_Not_located; }
		}
	}

	/**
	 * Gets the name of a trace outcome.
	 *
	 * \param _tsStep The step.
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::OutcomeName( const CPeDependencies::MX_TRACE_STEP &_tsStep ) {
		switch ( _tsStep.ui32Outcome ) {
			case CPeDependencies::MX_O_NO_MAPPING : { return _tsStep.ui32Source == CPeDependencies::MX_SRC_APISET ? _DEC_WS_AB18D0EE_Not_in_the_schema : _DEC_WS_94B798A6_Not_listed; }
			case CPeDependencies::MX_O_NOT_FOUND : { return _DEC_WS_70B5A349_Not_found; }
			case CPeDependencies::MX_O_ACCEPTED : { return _DEC_WS_62F3D0C7_Found__accepted; }
			case CPeDependencies::MX_O_ACCESS_DENIED : { return _DEC_WS_501219C5_Found__permission_denied; }
			case CPeDependencies::MX_O_INVALID_IMAGE : { return _DEC_WS_DEA94BF2_Found__not_a_valid_image; }
			case CPeDependencies::MX_O_MACHINE_MISMATCH : { return _DEC_WS_391F8E5C_Found__skipped__ + CPeFormat::MachineName( _tsStep.ui16Machine ) + _DEC_WS_90B077E1__; }
			case CPeDependencies::MX_O_APISET_MAPPED : { return _DEC_WS_2FE5F929_Mapped_to_host; }
			case CPeDependencies::MX_O_APISET_NO_HOST : { return _DEC_WS_8CEDCA08_Contract_has_no_host; }
			case CPeDependencies::MX_O_UNSUPPORTED : { return _DEC_WS_3B8C6BB2_Schema_not_readable; }
			default : { return _DEC_WS_1683A055_Not_performed; }
		}
	}

	/**
	 * Gets the name of a symbol result.
	 *
	 * \param _ui32Result The result (CPeDependencies::MX_SYMBOL_RESULT).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDependenciesPage::SymbolResultName( uint32_t _ui32Result ) {
		switch ( _ui32Result ) {
			case CPeDependencies::MX_SR_FOUND : { return _DEC_WS_914FF472_Found; }
			case CPeDependencies::MX_SR_MISSING : { return _DEC_WS_3F1D4245_Missing; }
			case CPeDependencies::MX_SR_FORWARDED : { return _DEC_WS_57754FFA_Forwarded; }
			case CPeDependencies::MX_SR_HOST_MAPPED : { return _DEC_WS_7366FA7D_Host_Mapped; }
			default : { return _DEC_WS_64BE7016_Not_Checked; }
		}
	}

	/**
	 * Gets the text of a symbol (its name or "#ordinal").
	 *
	 * \param _sSymbol The symbol.
	 * \return Returns the text.
	 **/
	CSecureWString CPeDependenciesPage::SymbolText( const CPeDependencies::MX_SYMBOL &_sSymbol ) {
		if ( _sSymbol.bByOrdinal ) { return _DEC_WS_70659EFF__ + CPeFormat::Dec( _sSymbol.ui16Ordinal ); }
		return CPeFormat::Wide( _sSymbol.sName );
	}

	/**
	 * Gets the text of a combo box or edit control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeDependenciesPage::ControlText( const CWidget * _pwControl ) {
		std::wstring wsText;
		if ( !_pwControl || !_pwControl->Wnd() ) { return wsText; }
		const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
		if ( iLen <= 0 || iLen > 32767 ) { return wsText; }
		wsText.resize( size_t( iLen ) + 1 );
		const int iGot = ::GetWindowTextW( _pwControl->Wnd(), wsText.data(), iLen + 1 );
		wsText.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
		return wsText;
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeDependenciesPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeDependenciesPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeDependenciesPage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = _pwButton->GetTextW();
		int iW = Scale( 72 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Reads the filter text from the edit control.
	 **/
	void CPeDependenciesPage::ReadFilter() {
		std::wstring wsFilter = ControlText( m_pwFilter );
		while ( wsFilter.size() && wsFilter.back() == L' ' ) { wsFilter.pop_back(); }
		while ( wsFilter.size() && wsFilter.front() == L' ' ) { wsFilter.erase( wsFilter.begin() ); }
		if ( wsFilter.size() ) { ::CharLowerBuffW( wsFilter.data(), DWORD( wsFilter.size() ) ); }
		m_swsFilter = wsFilter;
	}

	/**
	 * Enables or disables the toolbar controls for the current state.
	 **/
	void CPeDependenciesPage::UpdateToolbarState() {
		const bool bTreeOps = m_bHaveResult && m_ui32View == MX_V_TREE && m_swsFilter.empty() && m_ui32StatusFilter == MX_SF_ALL;
		if ( m_pwExpandAll ) { ::EnableWindow( m_pwExpandAll->Wnd(), bTreeOps ? TRUE : FALSE ); }
		if ( m_pwCollapseAll ) { ::EnableWindow( m_pwCollapseAll->Wnd(), bTreeOps ? TRUE : FALSE ); }
		if ( m_pwReanalyze ) {
			const CSecureWString swsText = m_spJob ? _DEC_WS_1964B988_Stop : _DEC_WS_5B13BBC8_Reanalyze;
			if ( m_pwReanalyze->GetTextW() != std::wstring( swsText.c_str() ) ) { ::SetWindowTextW( m_pwReanalyze->Wnd(), swsText.c_str() ); }
			::EnableWindow( m_pwReanalyze->Wnd(), (m_ppoPeObject && m_wsPath.size()) ? TRUE : FALSE );
		}
	}

	/**
	 * Draws the control.
	 **/
	void CPeDependenciesPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_F23EAB75_Dependencies;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		{
			const CSecureWString swsEnv = _DEC_WS_2AB9586E_Environment__ + ProfileName();
			LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsEnv.c_str(), rNote, MX_F_NORMAL, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard, COLORREF _crFill ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), _crFill, cColors.crBorder, true );
		};
		fCard( m_rToolbarCard, cColors.crBack );
		if ( m_bEnvOpen ) { fCard( m_rEnvCard, Blend( cColors.crBack, cColors.crAccent, 0.03 ) ); }
		fCard( m_rTableCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );

		{
			const CSecureWString swsLabels[3] = { _DEC_WS_4C18B84A_Target_Environment, _DEC_WS_5ECF04B0_View, _DEC_WS_7CAC602A_Status };
			for ( size_t I = 0; I < 3; ++I ) {
				const int iTop = m_ptLabels[I].y - m_iScrollY;
				LSW_RECT rLabel( m_ptLabels[I].x, iTop, m_ptLabels[I].x + Scale( 200 ), iTop + m_iToolbarH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}

		if ( m_bEnvOpen ) {
			const int iTop = m_rEnvCard.top - m_iScrollY + iPad;
			LSW_RECT rHead( m_rEnvCard.left + iPad, iTop, m_rEnvCard.right - iPad, iTop + FontHeight( MX_F_BOLD ) );
			Text( _hDc, (_DEC_WS_2AB9586E_Environment__ + ProfileName()).c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
			LSW_RECT rHint( rHead.left, rHead.bottom + Scale( 4 ), rHead.right, rHead.bottom + Scale( 4 ) + FontHeight( MX_F_SMALL ) );
			const CSecureWString swsHint = m_sProfile < 2 ? _DEC_WS_093876AB_Built_in_profiles_are_not_changed__applying_saves_these_settings_as_the_Custom_profile___Empty_fields_use_this_computer___s_defaults_ :
				_DEC_WS_872F78EA_Empty_fields_use_this_computer___s_defaults___Directories_are_searched_in_the_order_shown__and_modules_are_only_read__never_loaded_;
			Text( _hDc, swsHint.c_str(), rHint, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
			for ( auto & aLabel : m_vEnvLabels ) {
				const int iLabelTop = aLabel.first.y - m_iScrollY;
				LSW_RECT rLabel( aLabel.first.x, iLabelTop, aLabel.first.x + Scale( 146 ), iLabelTop + m_iToolbarH );
				Text( _hDc, aLabel.second.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			}
		}

		{
			const bool bData = m_bHaveResult && m_rResult.vNodes.size();
			size_t sDelay = 0;
			if ( bData ) {
				for ( auto aOut : m_rResult.vNodes[0].vOut ) {
					if ( aOut < m_rResult.vEdges.size() && m_rResult.vEdges[aOut].ui32Relation == CPeDependencies::MX_R_DELAY ) { ++sDelay; }
				}
			}
			const CSecureWString swsLabels[6] = { _DEC_WS_0825C316_Direct_Dependencies, _DEC_WS_20431BF9_Unique_Dependencies, _DEC_WS_77100013_Problems, _DEC_WS_5FADB5FE_API_Sets, _DEC_WS_37FA89F6_Target_Architecture, _DEC_WS_702C0F81_Analysis_Method };
			CSecureWString swsValues[6], swsNotes[6];
			COLORREF crValues[6] = { cColors.crText, cColors.crText, cColors.crText, cColors.crText, cColors.crText, cColors.crText };
			if ( bData ) {
				swsValues[0] = CPeFormat::Dec( m_rResult.sDirect );
				swsNotes[0] = CPeFormat::Dec( sDelay ) + _DEC_WS_D12E2500__delay_loaded;
				swsValues[1] = CPeFormat::Dec( m_rResult.vNodes.size() - 1 );
				swsNotes[1] = m_rResult.bTruncated ? _DEC_WS_E54FAFF7_Size_limit_reached : _DEC_WS_6BF3DD82_Each_module_counted_once;
				swsValues[2] = CPeFormat::Dec( m_rResult.sProblems );
				crValues[2] = m_rResult.sProblems ? StatusColor( CPeDependencies::MX_S_MISSING_MODULE ) : StatusColor( CPeDependencies::MX_S_RESOLVED );
				swsNotes[2] = m_rResult.sProblems ? _DEC_WS_8721E3FE_See_the_Problems_filter : _DEC_WS_B26B2FCD_Everything_resolved;
				swsValues[3] = CPeFormat::Dec( m_rResult.sApiSets );
				swsNotes[3] = m_rResult.ui32ApiSetVersion ? (_DEC_WS_F5829C52_Schema_version_ + CPeFormat::Dec( m_rResult.ui32ApiSetVersion )) : _DEC_WS_3B8C6BB2_Schema_not_readable;
				swsValues[4] = CPeFormat::MachineName( m_rResult.ui16Machine );
				swsNotes[4] = m_eEnvUsed.ui16Machine ? _DEC_WS_2AFB14FC_Set_by_the_profile : _DEC_WS_4676365D_Same_as_the_analyzed_file;
			}
			else {
				for ( size_t I = 0; I < 5; ++I ) { swsValues[I] = CPeFormat::Dash(); }
				swsNotes[0] = m_spJob ? (_DEC_WS_2798B928_Analyzing + Ellipsis()) : CSecureWString();
			}
			swsValues[5] = _DEC_WS_876C2D13_Static;
			swsNotes[5] = _DEC_WS_26AA414C_Nothing_is_loaded_or_run;
			for ( size_t I = 0; I < 6; ++I ) {
				LSW_RECT rTile( m_rTiles[I].left, m_rTiles[I].top - m_iScrollY, m_rTiles[I].right, m_rTiles[I].bottom - m_iScrollY );
				if ( rTile.bottom < _rClient.top || rTile.top > _rClient.bottom ) { continue; }
				FillRoundRect( _hDc, rTile, Scale( 6 ), cColors.crCard, cColors.crBorder, true );
				int iTY = rTile.top + Scale( 10 );
				LSW_RECT rLabel( rTile.left + iPad, iTY, rTile.right - Scale( 8 ), iTY + FontHeight( MX_F_SMALL ) );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
				iTY = rLabel.bottom + Scale( 4 );
				LSW_RECT rValue( rLabel.left, iTY, rLabel.right, iTY + FontHeight( MX_F_HEADING ) );
				Text( _hDc, swsValues[I].c_str(), rValue, MX_F_HEADING, crValues[I], DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
				iTY = rValue.bottom + Scale( 2 );
				LSW_RECT rNote( rLabel.left, iTY, rLabel.right, iTY + FontHeight( MX_F_SMALL ) );
				Text( _hDc, swsNotes[I].c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
			}
		}

		{
			const int iHeadTop = m_iTableHeadY - m_iScrollY;
			const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
			LSW_RECT rHead( m_rTableCard.left + iPad, iHeadTop, m_rTableCard.right - iPad, iHeadTop + iHeadH );
			Text( _hDc, (m_ui32View == MX_V_TREE ? _DEC_WS_FDEEFFFC_Dependency_Tree : _DEC_WS_8FD59C27_Unique_Modules).c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			CSecureWString swsRows = CPeFormat::Dec( m_vRows.size() ) + (m_vRows.size() == 1 ? _DEC_WS_FA075FEB__row : _DEC_WS_2C2CF3A4__rows);
			if ( m_bRowsTruncated ) { swsRows += _DEC_WS_AADDAABC___limit_reached_; }
			if ( m_swsFilter.size() || m_ui32StatusFilter != MX_SF_ALL ) { swsRows += CPeFormat::Dot() + _DEC_WS_173477E1_filtered; }
			Text( _hDc, swsRows.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );

			const int iFootTop = m_iTableFootY - m_iScrollY;
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			LSW_RECT rFootLine( m_rTableCard.left + 1, iFootTop, m_rTableCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rFootLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rTableCard.left + iPad, iFootTop, m_rTableCard.right - iPad, iFootTop + iFootH );
			const CSecureWString swsRight = _DEC_WS_EAFA21DF_Resolved_against_profile__ + ProfileName();
			const int iRightW = TextWidth( _hDc, swsRight.c_str(), MX_F_SMALL );
			Text( _hDc, swsRight.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			const CSecureWString swsLeft = CPeFormat::Dec( m_sIssueRows ) + (m_sIssueRows == 1 ? _DEC_WS_7236E424__issue_row : _DEC_WS_277F1D3E__issue_rows) + CPeFormat::Dot() +
				CPeFormat::Dec( m_sApiSetRows ) + (m_sApiSetRows == 1 ? _DEC_WS_DB6421C1__API_Set_row : _DEC_WS_F7B6590C__API_Set_rows);
			LSW_RECT rLeft = rFoot;
			rLeft.right = std::max<LONG>( rLeft.left, rLeft.right - iRightW - Scale( 12 ) );
			Text( _hDc, swsLeft.c_str(), rLeft, MX_F_SMALL, m_sIssueRows ? StatusColor( CPeDependencies::MX_S_MISSING_MODULE ) : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}

		{
			const int iInspTop = m_iInspectorHeadY - m_iScrollY;
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 4 );
			const CSecureWString swsSel = _DEC_WS_ABBC3C3C_Selected_module_;
			const int iSelW = TextWidth( _hDc, swsSel.c_str(), MX_F_NORMAL );
			LSW_RECT rSel( m_rInspectorCard.left + iPad, iInspTop, m_rInspectorCard.left + iPad + iSelW, iInspTop + iLineH );
			Text( _hDc, swsSel.c_str(), rSel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			const bool bSel = m_bHaveResult && m_sSelRow < m_vRows.size();
			CSecureWString swsName = _DEC_WS_DFA2AFF1_None;
			COLORREF crName = cColors.crSubtle;
			if ( bSel ) {
				swsName = NodeName( m_vRows[m_sSelRow].sNode ) + CPeFormat::Dot() + (m_vRows[m_sSelRow].bCycle ? _DEC_WS_C60D23C9_Circular_reference : StatusName( RowStatus( m_vRows[m_sSelRow] ) ));
				crName = cColors.crText;
			}
			LSW_RECT rName( rSel.right + Scale( 8 ), iInspTop, m_rInspectorCard.right - iPad, iInspTop + iLineH );
			Text( _hDc, swsName.c_str(), rName, bSel ? MX_F_BOLD : MX_F_NORMAL, crName, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeDependenciesPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeDependenciesPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fFilterChanged = [this]() {
				m_sFilterCollapsed.clear();
				Rebuild();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			switch ( _wId ) {
				case MX_CI_PROFILE : {
					if ( _wCtrlCode == CBN_DROPDOWN ) {
						FillProfiles();
					}
					else if ( _wCtrlCode == CBN_SELCHANGE && m_pwProfile ) {
						const LRESULT lrSel = ::SendMessageW( m_pwProfile->Wnd(), CB_GETCURSEL, 0, 0 );
						if ( lrSel >= 0 && size_t( lrSel ) < CPeDependencies::Profiles().size() && size_t( lrSel ) != m_sProfile ) {
							m_sProfile = size_t( lrSel );
							if ( m_bEnvOpen ) { LoadEnvironmentPanel(); }
							StartAnalysis();
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ENVIRONMENT : {
					if ( _wCtrlCode == BN_CLICKED ) { ShowEnvironmentPanel( !m_bEnvOpen ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_REANALYZE : {
					if ( _wCtrlCode == BN_CLICKED ) {
						if ( m_spJob ) {
							m_bRestart = false;
							m_spJob->abCancel = true;
						}
						else { StartAnalysis(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_VIEW : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwView ) {
						const LRESULT lrSel = ::SendMessageW( m_pwView->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32View = lrSel == LRESULT( MX_V_UNIQUE ) ? MX_V_UNIQUE : MX_V_TREE;
						fFilterChanged();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STATUS : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwStatus ) {
						const LRESULT lrSel = ::SendMessageW( m_pwStatus->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32StatusFilter = (lrSel >= 0 && lrSel <= LRESULT( MX_SF_APISET )) ? uint32_t( lrSel ) : MX_SF_ALL;
						fFilterChanged();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						ReadFilter();
						fFilterChanged();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DELAY : {
					if ( _wCtrlCode == BN_CLICKED && m_pwDelay ) {
						const bool bDelay = ::SendMessageW( m_pwDelay->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
						if ( bDelay != m_bIncludeDelay ) {
							m_bIncludeDelay = bDelay;
							if ( m_bStarted ) { StartAnalysis(); }
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPAND_ALL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						ExpandAll();
						Rebuild();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_COLLAPSE_ALL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						m_sExpanded.clear();
						m_sExpanded.insert( std::string() );
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_MODULE : {}		MX_FALLTHROUGH
				case MX_CI_LOCATE_FILE : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_bHaveResult && m_sSelRow < m_vRows.size() && m_vRows[m_sSelRow].sNode < m_rResult.vNodes.size() ) {
						const auto & nNode = m_rResult.vNodes[m_vRows[m_sSelRow].sNode];
						std::wstring wsFile = nNode.wsPath;
						if ( nNode.ui32Kind == CPeDependencies::MX_NK_APISET ) {
							for ( auto aOut : nNode.vOut ) {
								if ( aOut < m_rResult.vEdges.size() && m_rResult.vEdges[aOut].ui32Relation == CPeDependencies::MX_R_APISET_HOST && m_rResult.vEdges[aOut].sTo < m_rResult.vNodes.size() ) {
									wsFile = m_rResult.vNodes[m_rResult.vEdges[aOut].sTo].wsPath;
									break;
								}
							}
						}
						if ( wsFile.size() ) { m_fOnAction( _wId == MX_CI_OPEN_MODULE ? MX_A_OPEN_MODULE : MX_A_LOCATE_FILE, wsFile, 0xFFFFFFFF ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_IMPORTS : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction ) {
						const size_t sEdge = ImportEdge( m_sSelRow );
						if ( sEdge < m_rResult.vEdges.size() ) { m_fOnAction( MX_A_GO_TO_IMPORTS, m_wsPath, m_rResult.vEdges[sEdge].ui32Descriptor ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ENV_CANCEL : {
					if ( _wCtrlCode == BN_CLICKED ) { ShowEnvironmentPanel( false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_ENV_APPLY : {
					if ( _wCtrlCode == BN_CLICKED ) { ApplyEnvironmentPanel(); }
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_TIMER.
	 **/
	CWidget::LSW_HANDLED CPeDependenciesPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != g_uiptrTimer ) { return LSW_H_CONTINUE; }
		FinishAnalysis();
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDependenciesPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDependenciesPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const int iPage = std::max( int( ClientRect().Height() ) - Scale( 40 ), Scale( 40 ) );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
