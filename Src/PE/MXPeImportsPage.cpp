#include "MXPeImportsPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		/**
		 * Appends a carriage return and a line feed.
		 *
		 * \param _swsText The text to which to append.
		 **/
		void														AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

	}	// namespace

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeImportsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_vFuncText.clear();
		m_vModuleNames.clear();
		m_sSelModule = SIZE_MAX;
		m_sSelFunction = SIZE_MAX;
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptModules && !CreateChildren() ) { return false; }
			const CPeObject & poPe = (*m_ppoPeObject);
			const auto & vModules = poPe.ImportModules();
			const auto & vFuncs = poPe.ImportFunctions();
			for ( auto & aModule : vModules ) {
				CSecureWString swsName = CPeFormat::Wide( aModule.sName );
				if ( swsName.empty() ) { swsName = _DEC_WS_B2C6BC54__unnamed_; }
				m_vModuleNames.push_back( swsName );
			}
			size_t sNamed = 0, sOrdinal = 0, sDelay = 0, sNormalModules = 0, sDelayModules = 0;
			for ( auto & aModule : vModules ) {
				if ( aModule.bDelay ) { ++sDelayModules; }
				else { ++sNormalModules; }
			}
			m_vFuncText.reserve( vFuncs.size() );
			for ( auto & aFunc : vFuncs ) {
				MX_FUNC_TEXT ftText;
				if ( aFunc.bBoundOnly ) {
					ftText.swsRaw = _DEC_WS_D57BF501_Bound_to_ + ThunkText( aFunc.ui64LookupValue );
				}
				else if ( aFunc.bByOrdinal ) {
					ftText.swsRaw = _DEC_WS_70659EFF__ + CPeFormat::Dec( aFunc.ui16Ordinal ) + _DEC_WS_F993FD98___ordinal_;
					++sOrdinal;
				}
				else {
					ftText.swsRaw = aFunc.sName.size() ? CPeFormat::Wide( aFunc.sName ) : _DEC_WS_EA707763__unreadable_name_;
					std::string sDemangled;
					if ( CDemangler::IsMangled( aFunc.sName ) && CDemangler::Demangle( aFunc.sName, sDemangled ) ) { ftText.swsDemangled = CPeFormat::Wide( sDemangled ); }
					++sNamed;
				}
				if ( aFunc.sModule < vModules.size() && vModules[aFunc.sModule].bDelay ) { ++sDelay; }
				m_vFuncText.push_back( ftText );
			}

			m_swsSubtitle = CPeFormat::Dec( vModules.size() );
			m_swsSubtitle += vModules.size() == 1 ? _DEC_WS_EF376169__module : _DEC_WS_2F8F2196__modules;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( vFuncs.size() );
			m_swsSubtitle += vFuncs.size() == 1 ? _DEC_WS_CB745F59__function : _DEC_WS_09725204__functions;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sNamed ) + _DEC_WS_01AC9F0F__named;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sOrdinal ) + _DEC_WS_F65C95D3__by_ordinal;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sDelay ) + _DEC_WS_D12E2500__delay_loaded;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( ThunkWidth() ) + _DEC_WS_6D0ACF7D__byte_thunks;

			if ( vModules.size() ) { m_sSelModule = 0; }
			Rebuild();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Gets the text for the status bar (the selected module and the address of the selected IAT entry).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::StatusText() const {
		if ( !m_ppoPeObject ) { return CSecureWString(); }
		const auto & vFuncs = m_ppoPeObject->ImportFunctions();
		if ( m_sSelFunction < vFuncs.size() ) {
			const auto & aFunc = vFuncs[m_sSelFunction];
			CSecureWString swsText = aFunc.sModule < m_vModuleNames.size() ? m_vModuleNames[aFunc.sModule] : CSecureWString();
			swsText += CPeFormat::Dot();
			swsText += _DEC_WS_53B997C4_IAT_;
			swsText += AddressText( aFunc.ui64AddressRva );
			return swsText;
		}
		return SelectedModuleName();
	}

	/**
	 * Builds the page as text (the summary, the functions shown, and the inspector).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::ToText() const {
		CSecureWString swsText = _DEC_WS_B728D480_Imports;
		AppendCrLf( swsText );
		swsText += m_swsSubtitle;
		AppendCrLf( swsText );
		AppendCrLf( swsText );
		swsText += SelectedModuleName();
		AppendCrLf( swsText );
		if ( m_ptFunctions ) { swsText += m_ptFunctions->ToText(); }
		if ( m_ppoPeObject && m_sSelFunction < m_ppoPeObject->ImportFunctions().size() && m_ppgProperties ) {
			AppendCrLf( swsText );
			swsText += _DEC_WS_CA483668_Selected_import__;
			swsText += ShownName( m_sSelFunction );
			AppendCrLf( swsText );
			swsText += m_ppgProperties->ToText();
		}
		return swsText;
	}

	/**
	 * Gets the file offset of the IAT entry of a function.
	 *
	 * \param _sFunction The index of the function.
	 * \param _ui64Offset Receives the file offset.
	 * \return Returns true if the entry is backed by file data.
	 **/
	bool CPeImportsPage::IatFileOffset( size_t _sFunction, uint64_t &_ui64Offset ) const {
		if ( !m_ppoPeObject || _sFunction >= m_ppoPeObject->ImportFunctions().size() ) { return false; }
		const auto & aFunc = m_ppoPeObject->ImportFunctions()[_sFunction];
		if ( !aFunc.ui64AddressRva ) { return false; }
		uint64_t ui64End;
		if ( !m_ppoPeObject->RvaToFileOffset( aFunc.ui64AddressRva, _ui64Offset ) ) { return false; }
		if ( !m_ppoPeObject->RvaToFileOffset( aFunc.ui64AddressRva + ThunkWidth() - 1, ui64End ) || ui64End != _ui64Offset + ThunkWidth() - 1 ) { return false; }
		return true;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeImportsPage::CreateChildren() {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return false; }
		auto fNative = [&]( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx ) -> CWidget * {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = _wType;
			wlLayout.wId = _wId;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 10;
			wlLayout.dwHeight = 10;
			wlLayout.dwStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | _dwStyle;
			wlLayout.dwStyleEx = _dwStyleEx;
			CWidget * pwRet = plmLayout->CreateWidget( plmLayout->FixLayout( wlLayout ), this, TRUE, NULL, 0 );
			if ( pwRet && pwRet->Wnd() ) { ::SendMessageW( pwRet->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_NORMAL )), FALSE ); }
			return pwRet;
		};
		auto fAddItem = []( CWidget * _pwCombo, const CSecureWString &_swsText ) {
			::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_swsText.c_str()) );
		};

		m_pwType = fNative( LSW_LT_COMBOBOX, MX_CI_TYPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwType ) { return false; }
		fAddItem( m_pwType, _DEC_WS_0355373D_All );
		fAddItem( m_pwType, _DEC_WS_26296DD2_Normal );
		fAddItem( m_pwType, _DEC_WS_0EC035E0_Delay_loaded );
		::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, m_ui32TypeFilter, 0 );

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_B28C128A_Filter_imports___;
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		m_pwDemangle = fNative( LSW_LT_CHECK, MX_CI_DEMANGLE, BS_AUTOCHECKBOX, 0 );
		if ( !m_pwDemangle ) { return false; }
		::SetWindowTextW( m_pwDemangle->Wnd(), _DEC_WS_AB8405CD_Demangle_C__.c_str() );
		::SendMessageW( m_pwDemangle->Wnd(), BM_SETCHECK, m_bDemangle ? BST_CHECKED : BST_UNCHECKED, 0 );

		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwAddresses ) { return false; }
		fAddItem( m_pwAddresses, _DEC_WS_7D43A818_RVA );
		fAddItem( m_pwAddresses, _DEC_WS_6CA0D601_Preferred_VA );
		fAddItem( m_pwAddresses, _DEC_WS_7A0DC64C_File_Offset );
		::SendMessageW( m_pwAddresses->Wnd(), CB_SETCURSEL, m_ui32AddressMode, 0 );

		m_ptModules = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_MODULES, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptModules ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 3 );
			vColumns[0].swsTitle = _DEC_WS_B9336CFD_Module_Name;
			vColumns[0].iWidth = 110;
			vColumns[0].bStretch = true;
			vColumns[0].bBold = true;
			vColumns[1].swsTitle = _DEC_WS_44186B66_Count;
			vColumns[1].iWidth = 52;
			vColumns[1].bRight = true;
			vColumns[2].swsTitle = _DEC_WS_2CECF817_Type;
			vColumns[2].iWidth = 56;
			m_ptModules->SetColumns( vColumns );
			m_ptModules->SetSortable( false );
			m_ptModules->SetEmptyText( _DEC_WS_A32D8272_No_modules_match_ );
		}
		m_ptModules->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelModule = _ui32Id ? size_t( _ui32Id - 1 ) : SIZE_MAX;
			try {
				RebuildFunctions();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );

		m_ptFunctions = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_FUNCTIONS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptFunctions ) { return false; }
		m_ptFunctions->SetEmptyText( _DEC_WS_770D6D0F_No_imported_functions_match_ );
		m_ptFunctions->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelFunction = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptFunctions->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, size_t( _ui32Id ) ); }
		} );
		m_ptFunctions->SetOnSort( [this]() {
			const size_t sCol = m_ptFunctions->SortColumn();
			m_sSortColumn = sCol < m_vColumnMap.size() ? m_vColumnMap[sCol] : SIZE_MAX;
			m_bSortDesc = m_ptFunctions->SortDescending();
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_EDF0B549_Structure, _DEC_WS_D36D2C54_Open_IAT_in_Hex, _DEC_WS_774D9475_Find_References };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_STRUCTURE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_31E94496_Function_Details, _DEC_WS_CD3CDF0E_Import_Descriptor, _DEC_WS_F5FF6C9E_Raw_Thunk_Data } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeImportsPage::Layout() {
		if ( !m_ptModules || !m_ptFunctions || !m_pwFilter || !m_ppgProperties || !m_ptsTabs || !m_pwType || !m_pwAddresses || !m_pwDemangle ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 14 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		int iTypeLabelW = 0, iAddrLabelW = 0, iCheckW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iTypeLabelW = TextWidth( hDc, _DEC_WS_2CECF817_Type.c_str(), MX_F_NORMAL );
				iAddrLabelW = TextWidth( hDc, _DEC_WS_ED3BF7B5_Addresses.c_str(), MX_F_NORMAL );
				iCheckW = TextWidth( hDc, _DEC_WS_AB8405CD_Demangle_C__.c_str(), MX_F_NORMAL ) + Scale( 26 );
				::ReleaseDC( Wnd(), hDc );
			}
		}

		m_iToolbarH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		m_iToolbarY = iY + iPad;
		m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iToolbarY + m_iToolbarH + iPad );
		{
			const int iDrop = Scale( 160 );
			int iX = iMargin + iPad;
			m_iLabelX[0] = iX;
			iX += iTypeLabelW + Scale( 8 );
			const int iTypeW = Scale( 116 );
			fPlace( m_pwType, iX, m_iToolbarY, iTypeW, iDrop );
			iX += iTypeW + Scale( 12 );
			int iRight = iMargin + iWidth - iPad;
			const int iAddrW = Scale( 124 );
			fPlace( m_pwAddresses, iRight - iAddrW, m_iToolbarY, iAddrW, iDrop );
			iRight -= iAddrW + Scale( 8 );
			m_iLabelX[1] = iRight - iAddrLabelW;
			iRight = m_iLabelX[1] - Scale( 18 );
			fPlace( m_pwDemangle, iRight - iCheckW, m_iToolbarY, iCheckW, m_iToolbarH );
			iRight -= iCheckW + Scale( 14 );
			fPlace( m_pwFilter, iX, m_iToolbarY, std::max( iRight - iX, Scale( 60 ) ), m_iToolbarH );
		}
		iY = m_rToolbarCard.bottom + iGap;

		const size_t sFuncs = m_ppoPeObject ? m_ppoPeObject->ImportFunctions().size() : 0;
		const size_t sMods = m_ppoPeObject ? m_ppoPeObject->ImportModules().size() + 1 : 1;
		const size_t sRows = std::clamp<size_t>( std::max( sFuncs, sMods ), 4, 14 );
		const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
		const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
		const int iTableH = CPeTable::HeightForRows( sRows );
		m_iPanelHeadY = iY;
		const int iTablesTop = iY + iHeadH;
		m_iSplitX = iMargin + std::clamp( iWidth * 3 / 10, Scale( 170 ), Scale( 300 ) );
		fPlace( m_ptModules, iMargin + 1, iTablesTop, m_iSplitX - iMargin - 1, iTableH );
		fPlace( m_ptFunctions, m_iSplitX + 1, iTablesTop, iMargin + iWidth - m_iSplitX - 2, iTableH );
		m_iPanelFootY = iTablesTop + iTableH;
		m_rMainCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iPanelFootY + iFootH );
		iY = m_rMainCard.bottom + iGap;

		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iInnerW = iWidth - iPad * 2;
		m_iInspectorHeadY = iY + iPad;
		{
			int iX = iMargin + iWidth - iPad;
			for ( size_t I = std::size( m_pwButtons ); I-- > 0; ) {
				const int iW = ButtonWidth( m_pwButtons[I] );
				iX -= iW;
				fPlace( m_pwButtons[I], iX, m_iInspectorHeadY, iW, iButtonH );
				iX -= Scale( 8 );
			}
		}
		const int iTabsTop = m_iInspectorHeadY + iButtonH + Scale( 10 );
		fPlace( m_ptsTabs, iMargin + iPad, iTabsTop, iInnerW, CPeTabStrip::PreferredHeight() );
		const int iPropsTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
		const int iPropsH = std::max( m_ppgProperties->PreferredHeight( iInnerW ), Scale( 24 ) );
		fPlace( m_ppgProperties, iMargin + iPad, iPropsTop, iInnerW, iPropsH );
		m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iPropsTop + iPropsH + iPad );
		iY = m_rInspectorCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the module browser and the function table from the current filters.
	 **/
	void CPeImportsPage::Rebuild() {
		if ( !m_ppoPeObject || !m_ptModules ) { return; }
		const auto & vModules = m_ppoPeObject->ImportModules();
		const auto & vFuncs = m_ppoPeObject->ImportFunctions();
		std::vector<size_t> vCounts( vModules.size(), 0 );
		for ( size_t I = 0; I < vFuncs.size(); ++I ) {
			const size_t sMod = vFuncs[I].sModule;
			if ( sMod < vModules.size() && TypeShown( sMod ) && Matches( I ) ) { ++vCounts[sMod]; }
		}
		std::vector<CPeTable::MX_ROW> vRows;
		CPeTable::MX_ROW rAll;
		rAll.ui32Id = 0;
		size_t sTotal = 0;
		std::vector<CPeTable::MX_ROW> vModuleRows;
		bool bSelShown = m_sSelModule == SIZE_MAX;
		for ( size_t I = 0; I < vModules.size(); ++I ) {
			if ( !TypeShown( I ) ) { continue; }
			if ( m_swsFilter.size() && !vCounts[I] ) {
				CSecureWString swsName = m_vModuleNames[I];
				if ( swsName.size() ) { ::CharLowerBuffW( swsName.data(), DWORD( swsName.size() ) ); }
				if ( swsName.find( m_swsFilter ) == CSecureWString::npos ) { continue; }
			}
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I + 1 );
			rRow.vCells.push_back( m_vModuleNames[I] );
			rRow.vCells.push_back( CPeFormat::Dec( vCounts[I] ) );
			rRow.vCells.push_back( vModules[I].bDelay ? _DEC_WS_735BAF9F_Delay : _DEC_WS_26296DD2_Normal );
			if ( vModules[I].bDelay ) { rRow.vColors = { CLR_INVALID, CLR_INVALID, RGB( 0xC0, 0x5A, 0x0C ) }; }
			vModuleRows.push_back( rRow );
			sTotal += vCounts[I];
			if ( I == m_sSelModule ) { bSelShown = true; }
		}
		rAll.vCells.push_back( _DEC_WS_47601F72_All_modules );
		rAll.vCells.push_back( CPeFormat::Dec( sTotal ) );
		rAll.vCells.push_back( CSecureWString() );
		vRows.push_back( rAll );
		vRows.insert( vRows.end(), vModuleRows.begin(), vModuleRows.end() );
		if ( !bSelShown ) { m_sSelModule = SIZE_MAX; }
		m_ptModules->SetRows( vRows );
		m_ptModules->SetSelectedId( m_sSelModule == SIZE_MAX ? 0 : uint32_t( m_sSelModule + 1 ), false );
		RebuildFunctions();
	}

	/**
	 * Selects a module in the module list, clearing the filters if they hide it.
	 *
	 * \param _sModule The index of the module in CPeObject::ImportModules().
	 * \return Returns true if the module exists.
	 **/
	bool CPeImportsPage::SelectModule( size_t _sModule ) {
		if ( !m_ppoPeObject || _sModule >= m_ppoPeObject->ImportModules().size() || _sModule >= m_vModuleNames.size() ) { return false; }
		try {
			if ( !TypeShown( _sModule ) ) {
				m_ui32TypeFilter = MX_TF_ALL;
				if ( m_pwType ) { ::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, 0, 0 ); }
			}
			if ( m_swsFilter.size() ) {
				m_swsFilter.clear();
				if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			}
			m_sSelModule = _sModule;
			Rebuild();
			Layout();
		}
		catch ( ... ) {}
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		return true;
	}

	/**
	 * Selects a function, selecting its module and clearing the filters if they hide it.
	 *
	 * \param _sFunction The index of the function in CPeObject::ImportFunctions().
	 * \return Returns true if the function exists.
	 **/
	bool CPeImportsPage::SelectFunction( size_t _sFunction ) {
		if ( !m_ppoPeObject || _sFunction >= m_ppoPeObject->ImportFunctions().size() ) { return false; }
		if ( !SelectModule( m_ppoPeObject->ImportFunctions()[_sFunction].sModule ) ) { return false; }
		try {
			m_sSelFunction = _sFunction;
			RebuildFunctions();
			Layout();
		}
		catch ( ... ) {}
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		return true;
	}

	/**
	 * Rebuilds the function table.
	 **/
	void CPeImportsPage::RebuildFunctions() {
		if ( !m_ppoPeObject || !m_ptFunctions ) { return; }
		const auto & vModules = m_ppoPeObject->ImportModules();
		const auto & vFuncs = m_ppoPeObject->ImportFunctions();
		const bool bAll = m_sSelModule == SIZE_MAX;

		std::vector<size_t> vMap = { MX_FC_INDEX, MX_FC_NAME };
		if ( bAll ) { vMap.push_back( MX_FC_MODULE ); }
		vMap.push_back( MX_FC_HINT );
		vMap.push_back( MX_FC_LOOKUP );
		vMap.push_back( MX_FC_ADDRESS );
		if ( vMap != m_vColumnMap ) {
			std::vector<CPeTable::MX_COLUMN> vColumns;
			for ( auto aCol : vMap ) {
				CPeTable::MX_COLUMN cColumn;
				switch ( aCol ) {
					case MX_FC_INDEX : {
						cColumn.swsTitle = _DEC_WS_70659EFF__;
						cColumn.iWidth = 44;
						break;
					}
					case MX_FC_NAME : {
						cColumn.swsTitle = _DEC_WS_C961FAAC_Imported_Function;
						cColumn.iWidth = 180;
						cColumn.bStretch = true;
						cColumn.bTextSort = true;
						break;
					}
					case MX_FC_MODULE : {
						cColumn.swsTitle = _DEC_WS_0B88231E_Module;
						cColumn.iWidth = 120;
						cColumn.bTextSort = true;
						break;
					}
					case MX_FC_HINT : {
						cColumn.swsTitle = _DEC_WS_278655E2_Hint___Ord_;
						cColumn.iWidth = 84;
						cColumn.bMono = true;
						break;
					}
					case MX_FC_LOOKUP : {
						cColumn.swsTitle = _DEC_WS_A428E800_ILT___INT;
						cColumn.iWidth = m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject->Is64() ? 150 : 104;
						cColumn.bMono = true;
						break;
					}
					default : {
						cColumn.swsTitle = _DEC_WS_056E84F4_IAT;
						cColumn.iWidth = m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject->Is64() ? 150 : 104;
						cColumn.bMono = true;
					}
				}
				vColumns.push_back( cColumn );
			}
			m_ptFunctions->SetColumns( vColumns );
			m_vColumnMap = vMap;
		}

		const COLORREF crOrdinal = RGB( 0xC0, 0x5A, 0x0C );
		const COLORREF crSubtle = Colors().crSubtle;
		std::vector<CPeTable::MX_ROW> vRows;
		m_sShown = m_sShownNamed = m_sShownOrdinal = 0;
		bool bSelShown = false;
		for ( size_t I = 0; I < vFuncs.size(); ++I ) {
			const auto & aFunc = vFuncs[I];
			if ( aFunc.sModule >= vModules.size() || !TypeShown( aFunc.sModule ) ) { continue; }
			if ( !bAll && aFunc.sModule != m_sSelModule ) { continue; }
			if ( !Matches( I ) ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			for ( auto aCol : m_vColumnMap ) {
				COLORREF crCell = CLR_INVALID;
				uint64_t ui64Key = 0;
				switch ( aCol ) {
					case MX_FC_INDEX : {
						rRow.vCells.push_back( CPeFormat::Dec( uint64_t( aFunc.ui32Index ) + 1 ) );
						ui64Key = (uint64_t( aFunc.sModule ) << 32) | aFunc.ui32Index;
						break;
					}
					case MX_FC_NAME : {
						rRow.vCells.push_back( ShownName( I ) );
						if ( aFunc.bByOrdinal ) { crCell = crOrdinal; }
						else if ( aFunc.bBoundOnly ) { crCell = crSubtle; }
						break;
					}
					case MX_FC_MODULE : {
						rRow.vCells.push_back( m_vModuleNames[aFunc.sModule] );
						break;
					}
					case MX_FC_HINT : {
						if ( aFunc.bByOrdinal ) {
							rRow.vCells.push_back( _DEC_WS_70659EFF__ + CPeFormat::Dec( aFunc.ui16Ordinal ) );
							crCell = crOrdinal;
							ui64Key = 0x100000000ULL | aFunc.ui16Ordinal;
						}
						else if ( aFunc.bBoundOnly || aFunc.vHintName.empty() ) {
							rRow.vCells.push_back( CPeFormat::Dash() );
							ui64Key = 0x200000000ULL;
						}
						else {
							rRow.vCells.push_back( CPeFormat::Hex( aFunc.ui16Hint, 4 ) );
							ui64Key = aFunc.ui16Hint;
						}
						break;
					}
					case MX_FC_LOOKUP : {
						rRow.vCells.push_back( AddressText( aFunc.ui64LookupRva ) );
						ui64Key = aFunc.ui64LookupRva;
						break;
					}
					default : {
						rRow.vCells.push_back( aFunc.ui64AddressRva ? AddressText( aFunc.ui64AddressRva ) : CPeFormat::Dash() );
						ui64Key = aFunc.ui64AddressRva;
					}
				}
				rRow.vColors.push_back( crCell );
				rRow.vSortKeys.push_back( ui64Key );
			}
			vRows.push_back( std::move( rRow ) );
			++m_sShown;
			if ( aFunc.bByOrdinal ) { ++m_sShownOrdinal; }
			else if ( !aFunc.bBoundOnly ) { ++m_sShownNamed; }
			if ( I == m_sSelFunction ) { bSelShown = true; }
		}
		size_t sSortPhys = SIZE_MAX;
		for ( size_t I = 0; I < m_vColumnMap.size(); ++I ) {
			if ( m_vColumnMap[I] == m_sSortColumn ) { sSortPhys = I; }
		}
		m_ptFunctions->SetSort( sSortPhys, m_bSortDesc );
		m_ptFunctions->SetRows( vRows );
		if ( !bSelShown ) { m_sSelFunction = vRows.size() ? size_t( vRows[0].ui32Id ) : SIZE_MAX; }
		if ( m_sSelFunction != SIZE_MAX ) {
			m_ptFunctions->SetSelectedId( uint32_t( m_sSelFunction ), false );
			if ( !bSelShown ) {
				m_sSelFunction = m_ptFunctions->SelectedId() == 0xFFFFFFFF ? SIZE_MAX : size_t( m_ptFunctions->SelectedId() );
			}
		}
		UpdateInspector();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the inspector for the selected function and updates the buttons.
	 **/
	void CPeImportsPage::UpdateInspector() {
		if ( !m_ppgProperties || !m_ptsTabs ) { return; }
		const bool bSel = m_ppoPeObject && m_sSelFunction < m_ppoPeObject->ImportFunctions().size();
		uint64_t ui64IatOff = 0;
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), bSel ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), (bSel && IatFileOffset( m_sSelFunction, ui64IatOff )) ? TRUE : FALSE ); }
		if ( m_pwButtons[2] ) { ::EnableWindow( m_pwButtons[2]->Wnd(), FALSE ); }
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( !bSel ) {
			m_ppgProperties->SetGroups( vGroups );
			return;
		}
		const CPeObject & poPe = (*m_ppoPeObject);
		const auto & aFunc = poPe.ImportFunctions()[m_sSelFunction];
		const auto & aModule = poPe.ImportModules()[aFunc.sModule];
		const MX_FUNC_TEXT & ftText = m_vFuncText[m_sSelFunction];
		const uint32_t ui32Width = ThunkWidth();
		const CSecureWString swsWidth = CPeFormat::Dec( ui32Width ) + (ui32Width == 8 ? _DEC_WS_13820DED__bytes__PE32__ : _DEC_WS_0FF1AA3B__bytes__PE32_);
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue;
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fRvaOrNone = [&]( uint32_t _ui32Rva ) {
			return _ui32Rva ? AddressText( _ui32Rva ) : CPeFormat::Dash();
		};
		const CSecureWString swsLookupMethod = aFunc.bBoundOnly ? _DEC_WS_01E3EE18_Bound__no_lookup_table_ : (aFunc.bByOrdinal ? _DEC_WS_B790C04E_By_ordinal : _DEC_WS_DC736939_By_name);
		const CSecureWString swsHintOrd = aFunc.bByOrdinal ? (_DEC_WS_89E5B31E_Ordinal_ + CPeFormat::Dec( aFunc.ui16Ordinal ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( aFunc.ui16Ordinal, 4 ) + _DEC_WS_90B077E1__) :
			(aFunc.vHintName.size() ? (_DEC_WS_DAFB260C_Hint_ + CPeFormat::Hex( aFunc.ui16Hint, 4 ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( aFunc.ui16Hint ) + _DEC_WS_90B077E1__) : CPeFormat::Dash());

		switch ( m_ptsTabs->Selected() ) {
			case MX_IT_DESCRIPTOR : {
				CPePropertyGrid::MX_GROUP gDesc;
				if ( aModule.bDelay ) {
					gDesc.swsTitle = _DEC_WS_9CDDFDE9_Delay_Load_Import_Descriptor;
					fProp( gDesc, _DEC_WS_0B88231E_Module, m_vModuleNames[aFunc.sModule], false );
					fProp( gDesc, _DEC_WS_441EA398_Descriptor_Address, AddressText( aModule.ui64DescRva ), true );
					fProp( gDesc, _DEC_WS_7EC69DA0_Attributes, CPeFormat::Hex( aModule.ui32Attributes, 8 ) + ((aModule.ui32Attributes & 1) ? _DEC_WS_D38EA247___fields_are_RVAs_ : _DEC_WS_85541D2A___fields_are_VAs__legacy_format_), false );
					fProp( gDesc, _DEC_WS_2D50E744_DLL_Name, fRvaOrNone( aModule.ui32NameRva ), true );
					fProp( gDesc, _DEC_WS_95718EF7_Module_Handle, fRvaOrNone( aModule.ui32ModuleHandleRva ), true );
					fProp( gDesc, _DEC_WS_CD14E41F_Import_Name_Table, fRvaOrNone( aModule.ui32LookupRva ), true );
					fProp( gDesc, _DEC_WS_BD881893_Import_Address_Table, fRvaOrNone( aModule.ui32AddressRva ), true );
					fProp( gDesc, _DEC_WS_A5A73FCB_Bound_IAT, fRvaOrNone( aModule.ui32BoundIatRva ), true );
					fProp( gDesc, _DEC_WS_27AB091E_Unload_IAT, fRvaOrNone( aModule.ui32UnloadIatRva ), true );
					fProp( gDesc, _DEC_WS_52BE8619_TimeDateStamp, CPeFormat::Hex( aModule.ui32TimeDateStamp, 8 ) + (aModule.ui32TimeDateStamp ? _DEC_WS_63D30442___bound_ : _DEC_WS_F73D61C3___not_bound_), false );
				}
				else {
					gDesc.swsTitle = _DEC_WS_CD3CDF0E_Import_Descriptor;
					fProp( gDesc, _DEC_WS_0B88231E_Module, m_vModuleNames[aFunc.sModule], false );
					fProp( gDesc, _DEC_WS_441EA398_Descriptor_Address, AddressText( aModule.ui64DescRva ), true );
					fProp( gDesc, _DEC_WS_FE11D138_Name, fRvaOrNone( aModule.ui32NameRva ), true );
					fProp( gDesc, _DEC_WS_19C4BF7F_OriginalFirstThunk, aModule.ui32OriginalFirstThunk ? AddressText( aModule.ui32OriginalFirstThunk ) : _DEC_WS_2B4DE5EB_0__none__FirstThunk_is_the_lookup_table_, true );
					fProp( gDesc, _DEC_WS_638DD947_FirstThunk, fRvaOrNone( aModule.ui32FirstThunk ), true );
					CSecureWString swsTime = CPeFormat::Hex( aModule.ui32TimeDateStamp, 8 );
					if ( !aModule.ui32TimeDateStamp ) { swsTime += _DEC_WS_F73D61C3___not_bound_; }
					else if ( aModule.ui32TimeDateStamp == 0xFFFFFFFF ) { swsTime += _DEC_WS_A6F7D32D___bound__see_the_bound_import_directory_; }
					else { swsTime += _DEC_WS_10327D6F___bound__ + CPeFormat::DateText( aModule.ui32TimeDateStamp ) + _DEC_WS_90B077E1__; }
					fProp( gDesc, _DEC_WS_52BE8619_TimeDateStamp, swsTime, false );
					fProp( gDesc, _DEC_WS_C37FB7F7_ForwarderChain, CPeFormat::Hex( aModule.ui32ForwarderChain, 8 ) + (aModule.ui32ForwarderChain == 0xFFFFFFFF ? _DEC_WS_30C58F17___no_forwarders_ : CSecureWString()), false );
				}
				vGroups.push_back( gDesc );

				CPePropertyGrid::MX_GROUP gMap;
				gMap.swsTitle = _DEC_WS_42669CD0_Table_Mapping;
				fProp( gMap, _DEC_WS_4CCF75D2_Descriptor, AddressText( aModule.ui64DescRva ), true );
				fProp( gMap, aModule.bDelay ? _DEC_WS_CD14E41F_Import_Name_Table : _DEC_WS_BC996DA8_Lookup_Table__ILT_, fRvaOrNone( aModule.ui32LookupRva ), true );
				fProp( gMap, _DEC_WS_2B33D545_Address_Table__IAT_, fRvaOrNone( aModule.ui32AddressRva ), true );
				fProp( gMap, _DEC_WS_AB4F32A6_DLL_Name_String, fRvaOrNone( aModule.ui32NameRva ), true );
				fProp( gMap, _DEC_WS_C15DAFAF_Functions, CPeFormat::Dec( aModule.ui32FunctionCount ), false );
				const uint64_t ui64Table = (uint64_t( aModule.ui32FunctionCount ) + 1) * ui32Width;
				fProp( gMap, _DEC_WS_AC35328C_Lookup_Table_Size, aModule.bLookupTerminated ? (CPeFormat::Dec( ui64Table ) + _DEC_WS_B784B10F__bytes__with_terminator_) :
					(CPeFormat::Dec( ui64Table - ui32Width ) + _DEC_WS_6A3207F2__bytes__no_terminator_found_), false );
				fProp( gMap, _DEC_WS_61FA29CA_Address_Table_Size, aModule.bAddressTerminated ? (CPeFormat::Dec( ui64Table ) + _DEC_WS_B784B10F__bytes__with_terminator_) :
					(CPeFormat::Dec( ui64Table - ui32Width ) + _DEC_WS_C78B7A46__bytes__terminator_is_not_zero_or_is_missing_), false );
				fProp( gMap, _DEC_WS_3CD1FD11_Terminating_Thunk, CPeFormat::Dec( ui32Width ) + _DEC_WS_45FD7AA7__bytes__lookup_ + ThunkText( 0 ) + _DEC_WS_22E6E47E___address_ + ThunkText( aModule.ui64AddressTerminator ), true );
				vGroups.push_back( gMap );
				break;
			}
			case MX_IT_RAW : {
				auto fThunkBytes = [&]( uint64_t _ui64Value ) {
					uint8_t ui8Bytes[8];
					for ( uint32_t I = 0; I < 8; ++I ) { ui8Bytes[I] = uint8_t( _ui64Value >> (I * 8) ); }
					return BytesText( ui8Bytes, ui32Width, 8 );
				};
				CPePropertyGrid::MX_GROUP gLookup;
				gLookup.swsTitle = aModule.bDelay ? _DEC_WS_9F9352BA_Import_Name_Table_Thunk : _DEC_WS_2795F73E_Import_Lookup_Thunk;
				fProp( gLookup, _DEC_WS_7A0DC64C_File_Offset, FileOffsetText( aFunc.ui64LookupRva ), true );
				fProp( gLookup, _DEC_WS_3EF5AD3F_Raw_Bytes, fThunkBytes( aFunc.ui64LookupValue ), true );
				fProp( gLookup, _DEC_WS_DCB67730_Value, ThunkText( aFunc.ui64LookupValue ), true );
				CSecureWString swsDecoded = swsLookupMethod;
				if ( aFunc.bByOrdinal ) { swsDecoded += _DEC_WS_E15EEC84____ + CPeFormat::Dec( aFunc.ui16Ordinal ); }
				else if ( !aFunc.bBoundOnly ) { swsDecoded += _DEC_WS_4AFA7042___hint_name_at_RVA_ + CPeFormat::Hex( aFunc.ui64HintNameRva, 8 ); }
				fProp( gLookup, _DEC_WS_A940B0B1_Lookup_Method, swsDecoded, false );
				fProp( gLookup, _DEC_WS_1B61EFC2_Thunk_Width, swsWidth, false );
				vGroups.push_back( gLookup );

				CPePropertyGrid::MX_GROUP gAddress;
				gAddress.swsTitle = _DEC_WS_0C67AD69_Import_Address_Thunk;
				fProp( gAddress, _DEC_WS_7A0DC64C_File_Offset, aFunc.ui64AddressRva ? FileOffsetText( aFunc.ui64AddressRva ) : CPeFormat::Dash(), true );
				fProp( gAddress, _DEC_WS_3EF5AD3F_Raw_Bytes, aFunc.bAddressRead ? fThunkBytes( aFunc.ui64AddressValue ) : CPeFormat::Dash(), true );
				fProp( gAddress, _DEC_WS_DCB67730_Value, aFunc.bAddressRead ? ThunkText( aFunc.ui64AddressValue ) : CPeFormat::Dash(), true );
				CSecureWString swsMeaning;
				if ( !aFunc.bAddressRead ) { swsMeaning = _DEC_WS_90B716F6_Not_backed_by_file_data; }
				else if ( aModule.bDelay ) { swsMeaning = _DEC_WS_1379E296_Delay_load_helper_thunk__replaced_when_the_function_is_first_called_; }
				else if ( aFunc.ui64AddressValue == aFunc.ui64LookupValue && !aFunc.bBoundOnly ) { swsMeaning = _DEC_WS_83682FAD_Same_as_the_lookup_thunk__unbound__filled_in_by_the_loader_; }
				else { swsMeaning = _DEC_WS_5B14A3DC_Differs_from_the_lookup_thunk__bound_address_; }
				fProp( gAddress, _DEC_WS_F08CC99E_Meaning, swsMeaning, false );
				fProp( gAddress, _DEC_WS_1B61EFC2_Thunk_Width, swsWidth, false );
				vGroups.push_back( gAddress );

				CPePropertyGrid::MX_GROUP gName;
				if ( aFunc.bByOrdinal ) {
					gName.swsTitle = _DEC_WS_FB1C4B01_Ordinal_Import;
					fProp( gName, _DEC_WS_7C2AE772_Encoded_Value, ThunkText( aFunc.ui64LookupValue ), true );
					fProp( gName, _DEC_WS_B175186C_Ordinal_Flag, (ui32Width == 8 ? _DEC_WS_ABF215F6_0x8000000000000000 : _DEC_WS_B6CDC25C_0x80000000) + _DEC_WS_79A8E277___set_, true );
					fProp( gName, _DEC_WS_39F28E9F_Ordinal, CPeFormat::Dec( aFunc.ui16Ordinal ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( aFunc.ui16Ordinal, 4 ) + _DEC_WS_90B077E1__, false );
					fProp( gName, _DEC_WS_EE2F117B_Hint_Name_Structure, _DEC_WS_E58DE8B0_None__imported_by_ordinal_, false );
				}
				else if ( aFunc.vHintName.size() >= 3 ) {
					gName.swsTitle = _DEC_WS_67F7B9FA_IMAGE_IMPORT_BY_NAME;
					fProp( gName, _DEC_WS_7A0DC64C_File_Offset, FileOffsetText( aFunc.ui64HintNameRva ), true );
					fProp( gName, _DEC_WS_3EF5AD3F_Raw_Bytes, BytesText( aFunc.vHintName.data(), aFunc.vHintName.size(), 48 ), true );
					fProp( gName, _DEC_WS_94F4AC6D_Hint, CPeFormat::Dec( aFunc.ui16Hint ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( aFunc.ui16Hint, 4 ) + _DEC_WS_90B077E1__, false );
					fProp( gName, _DEC_WS_FE11D138_Name, CPeFormat::Wide( aFunc.sName ), false );
					fProp( gName, _DEC_WS_C460914B_Terminator, _DEC_WS_76F9A4E4_1_byte__0x00__at_ + FileOffsetText( aFunc.ui64HintNameRva + aFunc.vHintName.size() - 1 ), false );
				}
				else {
					gName.swsTitle = _DEC_WS_67F7B9FA_IMAGE_IMPORT_BY_NAME;
					fProp( gName, _DEC_WS_7CAC602A_Status, aFunc.bBoundOnly ? _DEC_WS_00B0B901_Not_available__the_lookup_table_holds_bound_addresses_ : _DEC_WS_7FA55475_Could_not_be_read, false );
				}
				vGroups.push_back( gName );
				break;
			}
			default : {
				CPePropertyGrid::MX_GROUP gSymbol;
				gSymbol.swsTitle = _DEC_WS_3EED10F0_Imported_Symbol;
				fProp( gSymbol, _DEC_WS_0B88231E_Module, m_vModuleNames[aFunc.sModule], false );
				fProp( gSymbol, _DEC_WS_3CDEEE5E_Import_Type, aModule.bDelay ? _DEC_WS_0EC035E0_Delay_loaded : _DEC_WS_26296DD2_Normal, false );
				fProp( gSymbol, _DEC_WS_A940B0B1_Lookup_Method, swsLookupMethod, false );
				fProp( gSymbol, _DEC_WS_3C9886E5_Original_Name, (aFunc.bByOrdinal || aFunc.bBoundOnly) ? CPeFormat::Dash() : ftText.swsRaw, false );
				if ( ftText.swsDemangled.size() ) { fProp( gSymbol, _DEC_WS_99C22E0A_Demangled_Name, ftText.swsDemangled, false ); }
				fProp( gSymbol, _DEC_WS_EA58A3C4_Hint___Ordinal, swsHintOrd, false );
				fProp( gSymbol, _DEC_WS_B18F1492_Target_Address, TargetText( m_sSelFunction ), false );
				vGroups.push_back( gSymbol );

				CPePropertyGrid::MX_GROUP gThunks;
				gThunks.swsTitle = _DEC_WS_3D90929F_Thunk_Addresses;
				fProp( gThunks, _DEC_WS_62132F2B_Lookup_Table_Entry, AddressText( aFunc.ui64LookupRva ), true );
				fProp( gThunks, _DEC_WS_FD610495_Address_Table_Entry, aFunc.ui64AddressRva ? AddressText( aFunc.ui64AddressRva ) : CPeFormat::Dash(), true );
				fProp( gThunks, _DEC_WS_4472E783_Hint_Name_Entry, aFunc.vHintName.size() ? AddressText( aFunc.ui64HintNameRva ) : CPeFormat::Dash(), true );
				fProp( gThunks, _DEC_WS_776488CD_IAT_File_Offset, aFunc.ui64AddressRva ? FileOffsetText( aFunc.ui64AddressRva ) : CPeFormat::Dash(), true );
				fProp( gThunks, _DEC_WS_F6120CF9_IAT_Preferred_VA, aFunc.ui64AddressRva ? PreferredVaText( aFunc.ui64AddressRva ) : CPeFormat::Dash(), true );
				fProp( gThunks, _DEC_WS_1B61EFC2_Thunk_Width, swsWidth, false );
				vGroups.push_back( gThunks );
			}
		}
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Determines whether a module passes the Type filter.
	 *
	 * \param _sModule The index of the module.
	 * \return Returns true if the module's kind is shown.
	 **/
	bool CPeImportsPage::TypeShown( size_t _sModule ) const {
		if ( !m_ppoPeObject || _sModule >= m_ppoPeObject->ImportModules().size() ) { return false; }
		const bool bDelay = m_ppoPeObject->ImportModules()[_sModule].bDelay;
		switch ( m_ui32TypeFilter ) {
			case MX_TF_NORMAL : { return !bDelay; }
			case MX_TF_DELAY : { return bDelay; }
			default : { return true; }
		}
	}

	/**
	 * Determines whether a function matches the filter text.
	 *
	 * \param _sFunction The index of the function.
	 * \return Returns true if the function matches (or there is no filter text).
	 **/
	bool CPeImportsPage::Matches( size_t _sFunction ) const {
		if ( m_swsFilter.empty() ) { return true; }
		if ( !m_ppoPeObject || _sFunction >= m_ppoPeObject->ImportFunctions().size() ) { return false; }
		const auto & aFunc = m_ppoPeObject->ImportFunctions()[_sFunction];
		CSecureWString swsHay;
		if ( aFunc.sModule < m_vModuleNames.size() ) { swsHay += m_vModuleNames[aFunc.sModule]; }
		swsHay.push_back( L'\n' );
		swsHay += m_vFuncText[_sFunction].swsRaw;
		swsHay.push_back( L'\n' );
		swsHay += m_vFuncText[_sFunction].swsDemangled;
		swsHay.push_back( L'\n' );
		if ( aFunc.bByOrdinal ) {
			swsHay += _DEC_WS_70659EFF__ + CPeFormat::Dec( aFunc.ui16Ordinal );
			swsHay.push_back( L'\n' );
			swsHay += CPeFormat::Hex( aFunc.ui16Ordinal, 4 );
			swsHay.push_back( L'\n' );
		}
		else if ( aFunc.vHintName.size() ) {
			swsHay += CPeFormat::Hex( aFunc.ui16Hint, 4 );
			swsHay.push_back( L'\n' );
		}
		swsHay += AddressText( aFunc.ui64LookupRva );
		swsHay.push_back( L'\n' );
		swsHay += CPeFormat::Hex( aFunc.ui64LookupRva, 8 );
		swsHay.push_back( L'\n' );
		if ( aFunc.ui64AddressRva ) {
			swsHay += AddressText( aFunc.ui64AddressRva );
			swsHay.push_back( L'\n' );
			swsHay += CPeFormat::Hex( aFunc.ui64AddressRva, 8 );
		}
		if ( swsHay.size() ) { ::CharLowerBuffW( swsHay.data(), DWORD( swsHay.size() ) ); }
		return swsHay.find( m_swsFilter ) != CSecureWString::npos;
	}

	/**
	 * Gets the name shown for a function.
	 *
	 * \param _sFunction The index of the function.
	 * \return Returns the raw or demangled name, "#n (ordinal)", or the bound address.
	 **/
	CSecureWString CPeImportsPage::ShownName( size_t _sFunction ) const {
		if ( _sFunction >= m_vFuncText.size() ) { return CSecureWString(); }
		if ( m_bDemangle && m_vFuncText[_sFunction].swsDemangled.size() ) { return m_vFuncText[_sFunction].swsDemangled; }
		return m_vFuncText[_sFunction].swsRaw;
	}

	/**
	 * Formats an RVA in the selected address format.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text, or a dash if the address cannot be shown in the selected format.
	 **/
	CSecureWString CPeImportsPage::AddressText( uint64_t _ui64Rva ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return PreferredVaText( _ui64Rva ); }
			case MX_AM_FILE_OFFSET : { return FileOffsetText( _ui64Rva ); }
			default : { return CPeFormat::Hex( _ui64Rva, 8 ); }
		}
	}

	/**
	 * Formats an RVA as a file offset.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text, or a dash if the RVA is not backed by file data.
	 **/
	CSecureWString CPeImportsPage::FileOffsetText( uint64_t _ui64Rva ) const {
		uint64_t ui64Off;
		if ( !m_ppoPeObject || !m_ppoPeObject->RvaToFileOffset( _ui64Rva, ui64Off ) ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( ui64Off, 8 );
	}

	/**
	 * Formats an RVA as a preferred virtual address.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::PreferredVaText( uint64_t _ui64Rva ) const {
		if ( !m_ppoPeObject ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( m_ppoPeObject->ImageBase() + _ui64Rva, m_ppoPeObject->Is64() ? 16 : 8 );
	}

	/**
	 * Formats a thunk value in hexadecimal with the thunk's width.
	 *
	 * \param _ui64Value The value.
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::ThunkText( uint64_t _ui64Value ) const {
		return CPeFormat::Hex( _ui64Value, ThunkWidth() * 2 );
	}

	/**
	 * Formats bytes as space-separated hexadecimal pairs.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sLen The number of bytes.
	 * \param _sMax The most bytes to show (an ellipsis follows if there are more).
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::BytesText( const uint8_t * _pui8Bytes, size_t _sLen, size_t _sMax ) {
		CSecureWString swsText;
		const wchar_t wcDigits[17] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F', 0 };
		for ( size_t I = 0; I < _sLen && I < _sMax; ++I ) {
			if ( I ) { swsText.push_back( L' ' ); }
			swsText.push_back( wcDigits[_pui8Bytes[I]>>4] );
			swsText.push_back( wcDigits[_pui8Bytes[I]&0xF] );
		}
		if ( _sLen > _sMax ) {
			swsText.push_back( L' ' );
			swsText.push_back( wchar_t( 0x2026 ) );
		}
		return swsText;
	}

	/**
	 * Describes where the selected function's target address comes from.
	 *
	 * \param _sFunction The index of the function.
	 * \return Returns the text.
	 **/
	CSecureWString CPeImportsPage::TargetText( size_t _sFunction ) const {
		if ( !m_ppoPeObject || _sFunction >= m_ppoPeObject->ImportFunctions().size() ) { return CPeFormat::Dash(); }
		const auto & aFunc = m_ppoPeObject->ImportFunctions()[_sFunction];
		const auto & aModule = m_ppoPeObject->ImportModules()[aFunc.sModule];
		if ( !aFunc.bAddressRead ) { return _DEC_WS_8B4A55B8_Not_resolved__the_IAT_entry_is_not_in_the_file_; }
		if ( aModule.bDelay ) { return _DEC_WS_E15BF9A4_Not_resolved__delay_load_thunk_ + ThunkText( aFunc.ui64AddressValue ) + _DEC_WS_90B077E1__; }
		if ( aFunc.bBoundOnly || (aModule.ui32TimeDateStamp && aFunc.ui64AddressValue != aFunc.ui64LookupValue) ) {
			return _DEC_WS_AAA5C576_Bound_address_ + ThunkText( aFunc.ui64AddressValue ) + _DEC_WS_DBDB0A3E___valid_only_if_the_DLL_matches_its_bound_time_stamp_;
		}
		return _DEC_WS_7123E6CA_Not_resolved__file_on_disk__filled_in_by_the_loader_;
	}

	/**
	 * Gets the name of the module the filters and selection refer to.
	 *
	 * \return Returns the name of the selected module, or "All modules".
	 **/
	CSecureWString CPeImportsPage::SelectedModuleName() const {
		if ( m_sSelModule < m_vModuleNames.size() ) { return m_vModuleNames[m_sSelModule]; }
		return _DEC_WS_47601F72_All_modules;
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeImportsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeImportsPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows a given text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeImportsPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	void CPeImportsPage::ReadFilter() {
		CSecureWString swsFilter;
		if ( m_pwFilter ) {
			const int iLen = ::GetWindowTextLengthW( m_pwFilter->Wnd() );
			if ( iLen > 0 ) {
				swsFilter.resize( size_t( iLen ) + 1 );
				const int iGot = ::GetWindowTextW( m_pwFilter->Wnd(), swsFilter.data(), iLen + 1 );
				swsFilter.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
			}
		}
		while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
		while ( swsFilter.size() && swsFilter.front() == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
		if ( swsFilter.size() ) { ::CharLowerBuffW( swsFilter.data(), DWORD( swsFilter.size() ) ); }
		m_swsFilter = swsFilter;
	}

	/**
	 * Draws the control.
	 **/
	void CPeImportsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_B728D480_Imports;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		if ( m_ppoPeObject ) {
			CSecureWString swsDir;
			if ( m_ppoPeObject->HasImportDesc() ) {
				swsDir = _DEC_WS_4AC7C67D_Import_directory_RVA__ + CPeFormat::Hex( m_ppoPeObject->DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress, 8 );
			}
			else { swsDir = _DEC_WS_CC2A0835_No_import_directory; }
			LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsDir.c_str(), rNote, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard ) {
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rToolbarCard );
		fCard( m_rMainCard );
		fCard( m_rInspectorCard );

		{
			const int iTop = m_iToolbarY - m_iScrollY;
			LSW_RECT rType( m_iLabelX[0], iTop, m_iLabelX[0] + Scale( 80 ), iTop + m_iToolbarH );
			Text( _hDc, _DEC_WS_2CECF817_Type.c_str(), rType, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			LSW_RECT rAddr( m_iLabelX[1], iTop, m_iLabelX[1] + Scale( 120 ), iTop + m_iToolbarH );
			Text( _hDc, _DEC_WS_ED3BF7B5_Addresses.c_str(), rAddr, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		}

		if ( m_ppoPeObject ) {
			const int iHeadTop = m_iPanelHeadY - m_iScrollY;
			const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
			LSW_RECT rLeftHead( m_rMainCard.left + iPad, iHeadTop, m_iSplitX - iPad, iHeadTop + iHeadH );
			Text( _hDc, _DEC_WS_9804E7C9_Imported_modules.c_str(), rLeftHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			Text( _hDc, CPeFormat::Dec( m_ppoPeObject->ImportModules().size() ).c_str(), rLeftHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			LSW_RECT rRightHead( m_iSplitX + iPad, iHeadTop, m_rMainCard.right - iPad, iHeadTop + iHeadH );
			CSecureWString swsCount = CPeFormat::Dec( m_sShown ) + (m_sShown == 1 ? _DEC_WS_CB745F59__function : _DEC_WS_09725204__functions);
			const int iCountW = TextWidth( _hDc, swsCount.c_str(), MX_F_SMALL );
			Text( _hDc, swsCount.c_str(), rRightHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			LSW_RECT rModName = rRightHead;
			rModName.right = std::max<LONG>( rModName.left, rModName.right - iCountW - Scale( 12 ) );
			Text( _hDc, SelectedModuleName().c_str(), rModName, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );

			LSW_RECT rSplit( m_iSplitX, m_rMainCard.top - m_iScrollY + 1, m_iSplitX + 1, m_rMainCard.bottom - m_iScrollY - 1 );
			::FillRect( _hDc, &rSplit, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );

			const int iFootTop = m_iPanelFootY - m_iScrollY;
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			LSW_RECT rFootLine( m_rMainCard.left + 1, iFootTop, m_rMainCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rFootLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rLeftFoot( m_rMainCard.left + iPad, iFootTop, m_iSplitX - iPad, iFootTop + iFootH );
			CSecureWString swsBound;
			if ( m_ppoPeObject->HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT ) ) {
				size_t sBound = 0;
				for ( auto & aEntry : m_ppoPeObject->BoundImports() ) {
					if ( !aEntry.bForwarder ) { ++sBound; }
				}
				swsBound = _DEC_WS_46B47248_Bound_import_directory__present__ + CPeFormat::Dec( sBound ) + (sBound == 1 ? _DEC_WS_746BFBB2__DLL_ : _DEC_WS_F5FF7B64__DLLs_);
			}
			else { swsBound = _DEC_WS_982E44BC_Bound_import_directory__not_present; }
			Text( _hDc, swsBound.c_str(), rLeftFoot, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			LSW_RECT rRightFoot( m_iSplitX + iPad, iFootTop, m_rMainCard.right - iPad, iFootTop + iFootH );
			const CSecureWString swsResolution = _DEC_WS_F5303889_Resolution__not_checked;
			const int iResW = TextWidth( _hDc, swsResolution.c_str(), MX_F_SMALL );
			Text( _hDc, swsResolution.c_str(), rRightFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			CSecureWString swsCounts = CPeFormat::Dec( m_sShownNamed ) + _DEC_WS_12F632E4__by_name + CPeFormat::Dot() + CPeFormat::Dec( m_sShownOrdinal ) + _DEC_WS_F65C95D3__by_ordinal;
			LSW_RECT rCounts = rRightFoot;
			rCounts.right = std::max<LONG>( rCounts.left, rCounts.right - iResW - Scale( 12 ) );
			Text( _hDc, swsCounts.c_str(), rCounts, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );

			const int iInspTop = m_iInspectorHeadY - m_iScrollY;
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			int iButtonsW = 0;
			for ( auto aButton : m_pwButtons ) { iButtonsW += ButtonWidth( aButton ) + Scale( 8 ); }
			const CSecureWString swsSel = _DEC_WS_FD9E92F7_Selected_import_;
			const int iSelW = TextWidth( _hDc, swsSel.c_str(), MX_F_NORMAL );
			LSW_RECT rSel( m_rInspectorCard.left + iPad, iInspTop, m_rInspectorCard.left + iPad + iSelW, iInspTop + iButtonH );
			Text( _hDc, swsSel.c_str(), rSel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			LSW_RECT rName( rSel.right + Scale( 8 ), iInspTop, std::max<LONG>( rSel.right + Scale( 8 ), m_rInspectorCard.right - iPad - iButtonsW - Scale( 8 ) ), iInspTop + iButtonH );
			const bool bSel = m_sSelFunction < m_ppoPeObject->ImportFunctions().size();
			Text( _hDc, bSel ? ShownName( m_sSelFunction ).c_str() : _DEC_WS_DFA2AFF1_None.c_str(), rName, bSel ? MX_F_MONO : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle,
				DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeImportsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeImportsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						ReadFilter();
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TYPE : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwType ) {
						const LRESULT lrSel = ::SendMessageW( m_pwType->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32TypeFilter = (lrSel >= 0 && lrSel <= LRESULT( MX_TF_DELAY )) ? uint32_t( lrSel ) : MX_TF_ALL;
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwAddresses ) {
						const LRESULT lrSel = ::SendMessageW( m_pwAddresses->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32AddressMode = (lrSel >= 0 && lrSel <= LRESULT( MX_AM_FILE_OFFSET )) ? uint32_t( lrSel ) : MX_AM_RVA;
						m_vColumnMap.clear();
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DEMANGLE : {
					if ( _wCtrlCode == BN_CLICKED && m_pwDemangle ) {
						m_bDemangle = ::SendMessageW( m_pwDemangle->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
						RebuildFunctions();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STRUCTURE : {}		MX_FALLTHROUGH
				case MX_CI_OPEN_IAT : {}		MX_FALLTHROUGH
				case MX_CI_FIND_REFS : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelFunction != SIZE_MAX ) {
						m_fOnAction( uint32_t( MX_A_STRUCTURE + (_wId - MX_CI_STRUCTURE) ), m_sSelFunction );
					}
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeImportsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeImportsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
