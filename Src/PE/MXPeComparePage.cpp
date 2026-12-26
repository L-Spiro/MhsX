#include "MXPeComparePage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <commdlg.h>

namespace mx {

	namespace {

		typedef CPeCompare												P;

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													Hex8( uint64_t _ui64Value ) { return CPeFormat::Hex( _ui64Value, 8 ); }

		std::wstring													Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		std::wstring													Trimmed( const std::wstring &_wsText ) {
			size_t sStart = 0, sEnd = _wsText.size();
			while ( sStart < sEnd && (_wsText[sStart] == L' ' || _wsText[sStart] == L'\t' || _wsText[sStart] == L'"') ) { ++sStart; }
			while ( sEnd > sStart && (_wsText[sEnd-1] == L' ' || _wsText[sEnd-1] == L'\t' || _wsText[sEnd-1] == L'"') ) { --sEnd; }
			return _wsText.substr( sStart, sEnd - sStart );
		}

		const uint8_t													g_ui8Tiles[4] = { P::MX_S_CHANGED, P::MX_S_REMOVED, P::MX_S_ADDED, P::MX_S_SAME };

	}	// namespace

	// == Functions.
	CPeComparePage::~CPeComparePage() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeComparePage::SetPeObject( const CPeObject * _poPeObject ) {
		StopJob();
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_rResult = P::MX_RESULT();
			m_bHasResult = false;
			m_spA.reset();
			m_spB.reset();
			m_wsOtherPath.clear();
			m_sSel = SIZE_MAX;
			m_swsMessage.clear();
			if ( !m_ptItems && !CreateChildren() ) { return false; }
			FillChoices();
			FillItems();
			FillTables();
			UpdateDetails();
			UpdateButtons();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Compares this file with another file.
	 *
	 * \param _wsPath The other file.
	 **/
	void CPeComparePage::CompareWith( const std::wstring &_wsPath ) {
		const std::wstring wsPath = Trimmed( _wsPath );
		if ( !m_ppoPeObject || wsPath.empty() ) {
			m_swsMessage = _DEC_WS_FD42D889_Choose_a_file_to_compare_with__pick_an_open_file__type_a_path__or_click_Browse_;
			m_bMessageError = true;
			Layout();
			return;
		}
		StopJob();
		try {
			if ( m_pwOther ) {
				m_bUpdating = true;
				::SetWindowTextW( m_pwOther->Wnd(), wsPath.c_str() );
				m_bUpdating = false;
			}
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			spJob->wsPathA = m_ppoPeObject->GetPath();
			spJob->wsPathB = wsPath;
			m_tThread = std::thread( [spJob]() {
				try {
					spJob->spA = std::make_shared<CPeObject>();
					spJob->spB = std::make_shared<CPeObject>();
					if ( !spJob->spA->LoadImageFromFile( spJob->wsPathA.c_str() ) ) { spJob->wsError = _DEC_WS_498AEC49_This_file_could_not_be_opened_again_for_the_comparison_; }
					else if ( !spJob->spB->LoadImageFromFile( spJob->wsPathB.c_str() ) ) { spJob->wsError = _DEC_WS_41695563_The_other_file_could_not_be_opened__or_it_is_not_a_PE_file_; }
					else { spJob->bOk = P::Compare( (*spJob->spA), (*spJob->spB), spJob->abCancel, spJob->aui32Progress, spJob->rResult ); }
				}
				catch ( ... ) {
					spJob->bOk = false;
					if ( spJob->wsError.empty() ) { spJob->wsError = _DEC_WS_13222D57_The_comparison_stopped_because_of_an_internal_error_; }
				}
				spJob->abDone = true;
			} );
			m_spJob = spJob;
			m_swsMessage.clear();
			::SetTimer( Wnd(), MX_JOB_TIMER, 80, NULL );
		}
		catch ( ... ) {
			m_swsMessage = _DEC_WS_8E8EC918_The_comparison_could_not_be_started_;
			m_bMessageError = true;
		}
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns the state of the comparison.
	 **/
	CSecureWString CPeComparePage::StatusText() const {
		if ( m_spJob ) { return _DEC_WS_E354CD08_Comparing + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 ) / 10 ) + _DEC_WS_99063BCA__; }
		if ( !m_bHasResult ) { return _DEC_WS_92850997_No_comparison; }
		if ( m_rResult.bIdentical ) { return _DEC_WS_9D8B859F_Identical_to_ + CSecureWString( FileName( m_wsOtherPath ) ); }
		return _DEC_WS_457F592C_Compared_with_ + CSecureWString( FileName( m_wsOtherPath ) ) + CPeFormat::Dot() + CPeFormat::Dec( m_rResult.sCounts[P::MX_S_CHANGED] ) + _DEC_WS_A2CB5FBB__changed + CPeFormat::Dot() +
			CPeFormat::Dec( m_rResult.sCounts[P::MX_S_REMOVED] + m_rResult.sCounts[P::MX_S_ADDED] ) + _DEC_WS_13CFD409__in_one_file_only;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary, the differences, the sections, and the byte runs.
	 **/
	CSecureWString CPeComparePage::ToText() const {
		CSecureWString swsNl;
		swsNl.push_back( L'\r' );
		swsNl.push_back( L'\n' );
		if ( !m_bHasResult ) { return _DEC_WS_0ADE38FB_No_comparison_has_been_made_ + swsNl; }
		CSecureWString swsRet = _DEC_WS_17D68564_This_file__ + CSecureWString( m_rResult.wsPathA ) + swsNl + _DEC_WS_E971A63B_Other_file__ + CSecureWString( m_rResult.wsPathB ) + swsNl;
		swsRet += m_rResult.bIdentical ? _DEC_WS_F5ED62BE_The_files_are_identical_ + swsNl : CPeFormat::Dec( m_rResult.sCounts[P::MX_S_CHANGED] ) + _DEC_WS_BF63C044__changed__ +
			CPeFormat::Dec( m_rResult.sCounts[P::MX_S_REMOVED] ) + _DEC_WS_8703D25C__only_in_this_file__ + CPeFormat::Dec( m_rResult.sCounts[P::MX_S_ADDED] ) + _DEC_WS_08549EB9__only_in_the_other_file_ + swsNl;
		swsRet += swsNl;
		const std::pair<CSecureWString, CPeTable *> pTables[] = { { _DEC_WS_9741D8B1_Differences, m_ptItems }, { _DEC_WS_D2E021CE_Sections, m_ptSections }, { _DEC_WS_3A855D79_Differing_byte_runs, m_ptRuns } };
		for ( const auto & aT : pTables ) {
			if ( !aT.second || !aT.second->RowCount() ) { continue; }
			swsRet += aT.first + swsNl + aT.second->ToText() + swsNl;
		}
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeComparePage::CreateChildren() {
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
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0 );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};
		auto fCol = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bMono, bool _bStretch, bool _bText ) {
			CPeTable::MX_COLUMN cCol;
			cCol.swsTitle = _swsTitle;
			cCol.iWidth = _iWidth;
			cCol.bMono = _bMono;
			cCol.bStretch = _bStretch;
			cCol.bTextSort = _bText;
			return cCol;
		};
		auto fTable = [&]( WORD _wId, const std::vector<CPeTable::MX_COLUMN> &_vCols, const CSecureWString &_swsEmpty ) -> CPeTable * {
			CPeTable * ptRet = new( std::nothrow ) CPeTable( ChildLayout( _wId, WS_TABSTOP | WS_VSCROLL ), this );
			if ( !ptRet ) { return nullptr; }
			ptRet->SetColumns( _vCols );
			ptRet->SetSortable( true );
			ptRet->SetMultiSelect( true );
			ptRet->SetEmptyText( _swsEmpty );
			ptRet->SetOnContextMenu( [this, ptRet]( INT _iX, INT _iY ) {
				try {
					return TableMenu( ptRet, _iX, _iY );
				}
				catch ( ... ) { return true; }
			} );
			return ptRet;
		};

		m_pwOther = fNative( LSW_LT_COMBOBOX, MX_CI_OTHER, CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 0 );
		m_pwBrowse = fButton( MX_CI_BROWSE, _DEC_WS_7B719F09_Browse + Ellipsis() );
		m_pwCompare = fButton( MX_CI_COMPARE, _DEC_WS_727431C1_Compare );
		m_pwOpenOther = fButton( MX_CI_OPEN_OTHER, _DEC_WS_34335F3B_Open_Other_in_PE_Works );
		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		m_pwShow = fNative( LSW_LT_COMBOBOX, MX_CI_SHOW, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwCategory = fNative( LSW_LT_COMBOBOX, MX_CI_CATEGORY, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwNoise = fNative( LSW_LT_CHECK, MX_CI_NOISE, BS_AUTOCHECKBOX, 0 );
		m_pwFind = fNative( LSW_LT_EDIT, MX_CI_FIND, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_ptItems = fTable( MX_CI_ITEMS, { fCol( _DEC_WS_7CAC602A_Status, 120, false, false, false ), fCol( _DEC_WS_FF3A7B97_Category, 120, false, false, true ), fCol( _DEC_WS_BF298A20_Item, 300, false, true, true ),
			fCol( _DEC_WS_9509A0B5_This_File, 220, true, false, true ), fCol( _DEC_WS_7136BB32_Other_File, 220, true, false, true ) }, _DEC_WS_DAEA8DAE_No_items_match_ );
		m_ppgDetails = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_DETAILS ), this );
		m_pwDetailButtons[0] = fButton( MX_CI_HEX_THIS, _DEC_WS_554014B7_Open_in_Hex );
		m_pwDetailButtons[1] = fButton( MX_CI_HEX_OTHER, _DEC_WS_60DADA4B_Open_Other_in_Hex );
		m_pwDetailButtons[2] = fButton( MX_CI_COPY, _DEC_WS_ED8814BC_Copy );
		m_ptSections = fTable( MX_CI_SECTIONS, { fCol( _DEC_WS_E2CE4373_Section, 130, false, false, true ), fCol( _DEC_WS_7CAC602A_Status, 110, false, false, false ), fCol( _DEC_WS_A50379BB_Raw__This_, 100, true, false, false ),
			fCol( _DEC_WS_F9FFAA7F_Raw__Other_, 100, true, false, false ), fCol( _DEC_WS_C5FFA7D8_Differing_Bytes, 120, true, false, false ), fCol( _DEC_WS_2B77A290_Similarity, 90, true, false, false ),
			fCol( _DEC_WS_F8F28FC8_Characteristics, 200, true, true, false ) }, _DEC_WS_6F8F8E16_Compare_with_another_file_to_see_the_section_pairs_ );
		m_ptRuns = fTable( MX_CI_RUNS, { fCol( _DEC_WS_7A0DC64C_File_Offset, 100, true, false, false ), fCol( _DEC_WS_06D19B84_Length, 80, true, false, false ), fCol( _DEC_WS_6352BAFA_Differing, 80, true, false, false ),
			fCol( _DEC_WS_E8E041FB_In_This_File, 220, false, true, true ), fCol( _DEC_WS_E02F3E44_In_Other_File, 200, false, false, true ), fCol( _DEC_WS_FF8EBEDA_Bytes__This_, 190, true, false, true ),
			fCol( _DEC_WS_C3107676_Bytes__Other_, 190, true, false, true ) }, _DEC_WS_FD04A05D_No_differing_bytes_at_the_same_offsets_ );
		if ( !m_pwOther || !m_pwBrowse || !m_pwCompare || !m_pwOpenOther || !m_ptsTabs || !m_pwShow || !m_pwCategory || !m_pwNoise || !m_pwFind || !m_ptItems || !m_ppgDetails ||
			!m_pwDetailButtons[0] || !m_pwDetailButtons[1] || !m_pwDetailButtons[2] || !m_ptSections || !m_ptRuns ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_9741D8B1_Differences, _DEC_WS_D2E021CE_Sections, _DEC_WS_25E1FB7C_Byte_Runs } );
		m_ptsTabs->SetSelected( MX_T_DIFFERENCES, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				Layout();
			}
			catch ( ... ) {}
		} );
		{
			const CSecureWString swsShow[2] = { _DEC_WS_9741D8B1_Differences, _DEC_WS_C4228BE9_All_items };
			for ( const auto & aS : swsShow ) { ::SendMessageW( m_pwShow->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aS.c_str()) ); }
			::SendMessageW( m_pwShow->Wnd(), CB_SETCURSEL, 0, 0 );
			const CSecureWString swsAll = _DEC_WS_EBF98CA5_All_categories;
			::SendMessageW( m_pwCategory->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsAll.c_str()) );
			for ( uint8_t I = 0; I < P::MX_C_TOTAL; ++I ) {
				const CSecureWString swsCat = CSecureWString( P::CategoryName( I ) );
				::SendMessageW( m_pwCategory->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsCat.c_str()) );
			}
			::SendMessageW( m_pwCategory->Wnd(), CB_SETCURSEL, 0, 0 );
		}
		::SetWindowTextW( m_pwNoise->Wnd(), CSecureWString( _DEC_WS_868D2571_Hide_build_specific_values ).c_str() );
		::SendMessageW( m_pwFind->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_DBD58C25_Find_an_item_or_value ).c_str()) );
		m_ptItems->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				m_sSel = _ui32Id < m_rResult.vItems.size() ? size_t( _ui32Id ) : SIZE_MAX;
				UpdateDetails();
				UpdateButtons();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptItems->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id >= m_rResult.vItems.size() ) { return; }
			const P::MX_ITEM & iItem = m_rResult.vItems[_ui32Id];
			if ( iItem.bOffsetA ) { OpenHex( false, iItem.ui64OffsetA, iItem.ui64LengthA ); }
			else if ( iItem.bOffsetB ) { OpenHex( true, iItem.ui64OffsetB, iItem.ui64LengthB ); }
		} );
		m_ptSections->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id >= m_rResult.vSections.size() ) { return; }
			const P::MX_SECTION & sSect = m_rResult.vSections[_ui32Id];
			if ( sSect.sA != SIZE_MAX ) { OpenHex( false, sSect.ui64OffsetA + (sSect.bFirstDiff ? sSect.ui64FirstDiff : 0), 1 ); }
			else if ( sSect.sB != SIZE_MAX ) { OpenHex( true, sSect.ui64OffsetB, 1 ); }
		} );
		m_ptRuns->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id < m_rResult.vRanges.size() ) { OpenHex( false, m_rResult.vRanges[_ui32Id].ui64Offset, m_rResult.vRanges[_ui32Id].ui64Length ); }
		} );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeComparePage::Layout() {
		if ( !m_ptItems || !m_ptRuns || !m_pwDetailButtons[2] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		m_vLabels.clear();
		m_vTiles.clear();
		m_rProgress = LSW_RECT();
		HDC hDc = ::GetDC( Wnd() );
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		const int iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		HDWP hDwp = ::BeginDeferWindowPos( 20 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) { hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		auto fShow = [&]( CWidget * _pwControl, bool _bShow ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
			if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
		};
		auto fLabel = [&]( int _iX, int _iY, int _iW, int _iH, const CSecureWString &_swsText, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			MX_LABEL lLabel;
			lLabel.iX = _iX;
			lLabel.iY = _iY;
			lLabel.iW = _iW;
			lLabel.iH = _iH;
			lLabel.swsText = _swsText;
			lLabel.fFont = _fFont;
			lLabel.crColor = _crColor;
			lLabel.uiFormat = _uiFormat;
			m_vLabels.push_back( lLabel );
		};
		auto fNote = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText, COLORREF _crColor ) {
			if ( _swsText.empty() ) { return; }
			int iH = FontHeight( MX_F_SMALL );
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( MX_F_SMALL ) );
				RECT rCalc = { 0, 0, std::max( _iW, 1 ), 10 };
				::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
				iH = std::max( int( rCalc.bottom - rCalc.top ), FontHeight( MX_F_SMALL ) );
			}
			fLabel( _iX, _iY, _iW, iH, _swsText, MX_F_SMALL, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			_iY += iH + Scale( 8 );
		};
		const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad, iInner = iRight - iLeft;
		int iY = iSummaryBottom + Scale( 14 );
		{
			const int iTop = iY;
			iY += iPad;
			const CSecureWString swsWith = _DEC_WS_76BF0F80_Compare_with_;
			const int iLabW = (hDc ? TextWidth( hDc, swsWith.c_str(), MX_F_NORMAL ) : Scale( 90 )) + Scale( 8 );
			fLabel( iLeft, iY, iLabW, iCtrlH, swsWith, MX_F_NORMAL, cColors.crText, 0 );
			const int iBrowseW = ButtonWidth( m_pwBrowse ), iCompW = ButtonWidth( m_pwCompare ) + Scale( 10 ), iOpenW = ButtonWidth( m_pwOpenOther );
			const int iOtherW = std::max( iRight - iLeft - iLabW - iBrowseW - iCompW - iOpenW - Scale( 8 ) * 3, Scale( 160 ) );
			int iX = iLeft + iLabW;
			fPlace( m_pwOther, iX, iY, iOtherW, Scale( 300 ) );
			iX += iOtherW + Scale( 8 );
			fPlace( m_pwBrowse, iX, iY + (iCtrlH - iButtonH) / 2, iBrowseW, iButtonH );
			iX += iBrowseW + Scale( 8 );
			fPlace( m_pwCompare, iX, iY + (iCtrlH - iButtonH) / 2, iCompW, iButtonH );
			iX += iCompW + Scale( 8 );
			fPlace( m_pwOpenOther, iX, iY + (iCtrlH - iButtonH) / 2, iOpenW, iButtonH );
			iY += std::max( iCtrlH, iButtonH ) + Scale( 10 );
			if ( m_spJob ) {
				const uint32_t ui32Prog = std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 );
				m_rProgress = LSW_RECT( iLeft, iY, iRight, iY + Scale( 6 ) );
				iY += Scale( 12 );
				fNote( iLeft, iY, iInner, _DEC_WS_E354CD08_Comparing + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( ui32Prog / 10 ) + _DEC_WS_E489616E_____Both_files_are_read__neither_is_executed_, cColors.crSubtle );
			}
			else if ( m_swsMessage.size() ) { fNote( iLeft, iY, iInner, m_swsMessage, m_bMessageError ? cColors.crWarning : cColors.crGood ); }
			else if ( !m_bHasResult ) { fNote( iLeft, iY, iInner, _DEC_WS_FE95E01B_Pick_a_file_that_is_open_in_another_tab__type_a_path__or_click_Browse__then_click_Compare___Comparing_two_builds_of_the_same_program_works_best_, cColors.crSubtle ); }
			else {
				CSecureWString swsState = m_rResult.bIdentical ? _DEC_WS_AD18C353_The_files_are_byte_for_byte_identical_ :
					CPeFormat::Dec( m_rResult.ui64DiffBytes ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rResult.ui64Common ) + _DEC_WS_42514AEE__bytes_differ_at_the_same_offsets__in_ + CPeFormat::Dec( m_rResult.vRanges.size() ) +
					(m_rResult.bRangesCapped ? _DEC_WS_120495FF___runs_ : _DEC_WS_F3108644__runs_) + (m_rResult.ui64SizeA != m_rResult.ui64SizeB ? _DEC_WS_D47BD81F___The_files_have_different_sizes__so_byte_runs_after_the_first_inserted_or_removed_data_are_misaligned__the_structural_comparison_is_more_meaningful_ : CSecureWString());
				fNote( iLeft, iY, iInner, swsState, m_rResult.bIdentical ? cColors.crGood : cColors.crSubtle );
			}
			m_rToolCard = LSW_RECT( iMargin, iTop, iMargin + iWidth, iY + iPad - Scale( 6 ) );
			iY = m_rToolCard.bottom + Scale( 14 );
		}
		if ( m_bHasResult ) {
			const int iTileGap = Scale( 10 );
			const int iTileW = std::max( (iWidth - iTileGap * 3) / 4, Scale( 90 ) );
			const int iTileH = FontHeight( MX_F_TITLE ) + FontHeight( MX_F_SMALL ) + Scale( 18 );
			int iX = iMargin, iRowY = iY;
			for ( size_t I = 0; I < 4; ++I ) {
				if ( iX > iMargin && iX + iTileW > iMargin + iWidth + Scale( 2 ) ) {
					iX = iMargin;
					iRowY += iTileH + iTileGap;
				}
				MX_TILE tTile;
				tTile.rRect = LSW_RECT( iX, iRowY, iX + iTileW, iRowY + iTileH );
				tTile.ui8Status = g_ui8Tiles[I];
				m_vTiles.push_back( tTile );
				iX += iTileW + iTileGap;
			}
			iY = iRowY + iTileH + Scale( 14 );
		}
		const int iCardTop = iY;
		iY += iPad;
		fPlace( m_ptsTabs, iLeft, iY, iInner, CPeTabStrip::PreferredHeight() );
		iY += CPeTabStrip::PreferredHeight() + Scale( 12 );
		const size_t sTab = m_ptsTabs->Selected();
		const bool bDiff = sTab == MX_T_DIFFERENCES, bSect = sTab == MX_T_SECTIONS, bRuns = sTab == MX_T_BYTES;
		fShow( m_pwShow, bDiff );
		fShow( m_pwCategory, bDiff );
		fShow( m_pwNoise, bDiff );
		fShow( m_pwFind, bDiff );
		fShow( m_ptItems, bDiff );
		fShow( m_ptSections, bSect );
		fShow( m_ptRuns, bRuns );
		const bool bDetails = bDiff && m_sSel < m_rResult.vItems.size();
		fShow( m_ppgDetails, bDetails );
		for ( auto aB : m_pwDetailButtons ) { fShow( aB, bDetails ); }
		if ( bDiff ) {
			int iX = iLeft;
			fPlace( m_pwShow, iX, iY, Scale( 130 ), Scale( 200 ) );
			iX += Scale( 138 );
			fPlace( m_pwCategory, iX, iY, Scale( 150 ), Scale( 360 ) );
			iX += Scale( 158 );
			const int iNoiseW = Scale( 200 );
			fPlace( m_pwNoise, iX, iY, iNoiseW, iCtrlH );
			iX += iNoiseW + Scale( 8 );
			fPlace( m_pwFind, iX, iY, std::max( iRight - iX, Scale( 120 ) ), iCtrlH );
			iY += iCtrlH + Scale( 8 );
			fNote( iLeft, iY, iInner, _DEC_WS_A1372B95_Showing_ + CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rResult.vItems.size() ) +
				_DEC_WS_4F95FD35__items____Only_in_this__items_exist_only_in_the_file_open_in_this_tab___Only_in_other__items_exist_only_in_the_file_it_is_compared_with_, cColors.crSubtle );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptItems->RowCount(), 6, 18 ) );
			fPlace( m_ptItems, iLeft, iY, iInner, iTableH );
			iY += iTableH + Scale( 12 );
			if ( bDetails ) {
				const int iGridH = std::max( m_ppgDetails->PreferredHeight( iInner ), Scale( 24 ) );
				fPlace( m_ppgDetails, iLeft, iY, iInner, iGridH );
				iY += iGridH + Scale( 10 );
				int iBX = iLeft;
				for ( size_t I = 0; I < 3; ++I ) {
					const int iW = ButtonWidth( m_pwDetailButtons[I] );
					fPlace( m_pwDetailButtons[I], iBX, iY, iW, iButtonH );
					iBX += iW + Scale( 8 );
				}
				iY += iButtonH;
			}
		}
		else if ( bSect ) {
			fNote( iLeft, iY, iInner, _DEC_WS_1848020B_Sections_are_paired_by_name___Similarity_compares_raw_data_byte_by_byte_at_the_same_position_in_each_section___Double_click_a_section_to_open_its_first_difference_, cColors.crSubtle );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptSections->RowCount(), 4, 20 ) );
			fPlace( m_ptSections, iLeft, iY, iInner, iTableH );
			iY += iTableH;
		}
		else {
			fNote( iLeft, iY, iInner, _DEC_WS_26934BF9_Runs_of_bytes_that_differ_at_the_same_file_offset__equal_bytes_up_to_16_apart_are_merged_into_one_run____Double_click_a_run_to_select_it_in_Deus_Hex_Machina_, cColors.crSubtle );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRuns->RowCount(), 4, 20 ) );
			fPlace( m_ptRuns, iLeft, iY, iInner, iTableH );
			iY += iTableH;
		}
		m_rCard = LSW_RECT( iMargin, iCardTop, iMargin + iWidth, iY + iPad );
		iY = m_rCard.bottom + iMargin;
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the list of files to compare with.
	 **/
	void CPeComparePage::FillChoices() {
		if ( !m_pwOther || !m_ppoPeObject ) { return; }
		const std::wstring wsText = ControlText( m_pwOther );
		m_bUpdating = true;
		::SendMessageW( m_pwOther->Wnd(), CB_RESETCONTENT, 0, 0 );
		std::vector<std::wstring> vPaths;
		try {
			if ( m_fPaths ) { vPaths = m_fPaths(); }
		}
		catch ( ... ) { vPaths.clear(); }
		const std::wstring wsSelf = Lower( m_ppoPeObject->GetPath() );
		for ( const auto & aP : vPaths ) {
			if ( aP.empty() || Lower( aP ) == wsSelf ) { continue; }
			::SendMessageW( m_pwOther->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aP.c_str()) );
		}
		::SetWindowTextW( m_pwOther->Wnd(), wsText.c_str() );
		m_bUpdating = false;
	}

	/**
	 * Collects the result of a finished comparison.
	 **/
	void CPeComparePage::FinishJob() {
		if ( !m_spJob ) {
			::KillTimer( Wnd(), MX_JOB_TIMER );
			return;
		}
		if ( !m_spJob->abDone ) {
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			return;
		}
		::KillTimer( Wnd(), MX_JOB_TIMER );
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		std::shared_ptr<MX_JOB> spJob = m_spJob;
		m_spJob.reset();
		if ( spJob->wsError.size() ) {
			m_swsMessage = CSecureWString( spJob->wsError );
			m_bMessageError = true;
		}
		else if ( spJob->rResult.bCancelled ) {
			m_swsMessage = _DEC_WS_3C87E82B_The_comparison_was_cancelled_;
			m_bMessageError = true;
		}
		else {
			m_rResult = std::move( spJob->rResult );
			m_bHasResult = true;
			m_wsOtherPath = spJob->wsPathB;
			m_spA = spJob->spA;
			m_spB = spJob->spB;
			try {
				if ( m_spA ) { m_amA.Prepare( (*m_spA) ); }
				if ( m_spB ) { m_amB.Prepare( (*m_spB) ); }
			}
			catch ( ... ) {}
			m_sSel = SIZE_MAX;
			m_swsMessage.clear();
			FillItems();
			FillTables();
			UpdateDetails();
		}
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Stops the running job and waits for the worker.
	 **/
	void CPeComparePage::StopJob() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		m_spJob.reset();
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_JOB_TIMER ); }
	}

	/**
	 * Determines whether an item passes the filters.
	 *
	 * \param _sItem The item.
	 * \return Returns true if the item is shown.
	 **/
	bool CPeComparePage::Matches( size_t _sItem ) const {
		if ( _sItem >= m_rResult.vItems.size() ) { return false; }
		const P::MX_ITEM & iItem = m_rResult.vItems[_sItem];
		if ( m_ui32Status < P::MX_S_TOTAL ) {
			if ( iItem.ui8Status != m_ui32Status ) { return false; }
		}
		else if ( !m_bShowAll && iItem.ui8Status == P::MX_S_SAME ) { return false; }
		if ( m_bHideNoise && iItem.bExpected ) { return false; }
		if ( m_ui32Category < P::MX_C_TOTAL && iItem.ui8Category != m_ui32Category ) { return false; }
		if ( m_wsFind.size() ) {
			const std::wstring * pwsFields[4] = { &iItem.wsItem, &iItem.wsA, &iItem.wsB, &iItem.wsNote };
			bool bMatch = false;
			for ( size_t I = 0; I < 4 && !bMatch; ++I ) { bMatch = Lower( (*pwsFields[I]) ).find( m_wsFind ) != std::wstring::npos; }
			if ( !bMatch ) { return false; }
		}
		return true;
	}

	/**
	 * Applies the filters and fills the items table.
	 **/
	void CPeComparePage::FillItems() {
		if ( !m_ptItems ) { return; }
		const MX_COLORS & cColors = Colors();
		const CSecureWString swsDash = CPeFormat::Dash();
		m_vShown.clear();
		for ( size_t I = 0; I < m_rResult.vItems.size(); ++I ) {
			if ( Matches( I ) ) { m_vShown.push_back( I ); }
		}
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			const P::MX_ITEM & iItem = m_rResult.vItems[sIdx];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			rRow.vCells = { CSecureWString( P::StatusName( iItem.ui8Status ) ) + (iItem.bExpected && iItem.ui8Status == P::MX_S_CHANGED ? _DEC_WS_50C8B728___build_ : CSecureWString()),
				CSecureWString( P::CategoryName( iItem.ui8Category ) ), CSecureWString( iItem.wsItem ), iItem.wsA.size() ? CSecureWString( iItem.wsA ) : swsDash, iItem.wsB.size() ? CSecureWString( iItem.wsB ) : swsDash };
			rRow.vSortKeys = { iItem.ui8Status, iItem.ui8Category, sIdx, 0, 0 };
			const COLORREF crS = (iItem.bExpected && iItem.ui8Status == P::MX_S_CHANGED) ? cColors.crSubtle : StatusColor( iItem.ui8Status );
			rRow.vColors = { crS };
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptItems->SetRows( vRows );
		if ( m_sSel < m_rResult.vItems.size() && std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) != m_vShown.end() ) { m_ptItems->SetSelectedId( uint32_t( m_sSel ), false ); }
		m_bUpdating = false;
	}

	/**
	 * Fills the sections and byte-run tables.
	 **/
	void CPeComparePage::FillTables() {
		if ( !m_ptSections || !m_ptRuns ) { return; }
		const MX_COLORS & cColors = Colors();
		const CSecureWString swsDash = CPeFormat::Dash();
		{
			std::vector<CPeTable::MX_ROW> vRows;
			for ( size_t I = 0; I < m_rResult.vSections.size(); ++I ) {
				const P::MX_SECTION & sSect = m_rResult.vSections[I];
				const bool bBoth = sSect.sA != SIZE_MAX && sSect.sB != SIZE_MAX;
				const uint32_t ui32Pct10 = uint32_t( sSect.dSimilarity * 1000.0 + 0.5 );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				CSecureWString swsChars = sSect.sA != SIZE_MAX ? Hex8( sSect.ui32CharsA ) : swsDash;
				if ( bBoth && sSect.ui32CharsA != sSect.ui32CharsB ) { swsChars += _DEC_WS_EE7E8757____ + Hex8( sSect.ui32CharsB ); }
				else if ( !bBoth && sSect.sB != SIZE_MAX ) { swsChars = Hex8( sSect.ui32CharsB ); }
				rRow.vCells = { CSecureWString( sSect.wsName.size() ? sSect.wsName : std::wstring( _DEC_WS_B2C6BC54__unnamed_ ) ), CSecureWString( P::StatusName( sSect.ui8Status ) ),
					sSect.sA != SIZE_MAX ? CPeFormat::Dec( sSect.ui64RawA ) : swsDash, sSect.sB != SIZE_MAX ? CPeFormat::Dec( sSect.ui64RawB ) : swsDash,
					bBoth ? CPeFormat::Dec( sSect.ui64DiffBytes ) : swsDash, bBoth ? CSecureWString( CPeFormat::Dec( ui32Pct10 / 10 ) + _DEC_WS_0ED4E242__ + CPeFormat::Dec( ui32Pct10 % 10 ) + _DEC_WS_99063BCA__ ) : swsDash, swsChars };
				rRow.vSortKeys = { I, sSect.ui8Status, sSect.ui64RawA, sSect.ui64RawB, sSect.ui64DiffBytes, ui32Pct10, sSect.ui32CharsA };
				rRow.vColors = { CLR_INVALID, StatusColor( sSect.ui8Status ) };
				vRows.push_back( rRow );
			}
			m_ptSections->SetRows( vRows );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			vRows.reserve( m_rResult.vRanges.size() );
			for ( size_t I = 0; I < m_rResult.vRanges.size(); ++I ) {
				const P::MX_RANGE & rRun = m_rResult.vRanges[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				const bool bBytes = I < 2000;
				rRow.vCells = { Hex8( rRun.ui64Offset ), CPeFormat::Dec( rRun.ui64Length ), CPeFormat::Dec( rRun.ui64Differing ),
					m_spA ? CSecureWString( m_amA.Locate( rRun.ui64Offset ) ) : swsDash, m_spB ? CSecureWString( m_amB.Locate( rRun.ui64Offset ) ) : swsDash,
					(bBytes && m_spA) ? BytesText( (*m_spA), rRun.ui64Offset, rRun.ui64Length ) : swsDash, (bBytes && m_spB) ? BytesText( (*m_spB), rRun.ui64Offset, rRun.ui64Length ) : swsDash };
				rRow.vSortKeys = { rRun.ui64Offset, rRun.ui64Length, rRun.ui64Differing, 0, 0, 0, 0 };
				rRow.vColors = { CLR_INVALID, CLR_INVALID, cColors.crWarning };
				vRows.push_back( rRow );
			}
			m_ptRuns->SetRows( vRows );
		}
	}

	/**
	 * Fills the details of the selected item.
	 **/
	void CPeComparePage::UpdateDetails() {
		if ( !m_ppgDetails ) { return; }
		if ( m_sSel >= m_rResult.vItems.size() ) {
			m_ppgDetails->SetGroups( {} );
			return;
		}
		const P::MX_ITEM & iItem = m_rResult.vItems[m_sSel];
		const CSecureWString swsDash = CPeFormat::Dash();
		CPePropertyGrid::MX_GROUP gItem;
		gItem.swsTitle = CSecureWString( iItem.wsItem );
		gItem.vProperties.push_back( { _DEC_WS_7CAC602A_Status, CSecureWString( P::StatusName( iItem.ui8Status ) ), false } );
		gItem.vProperties.push_back( { _DEC_WS_FF3A7B97_Category, CSecureWString( P::CategoryName( iItem.ui8Category ) ), false } );
		gItem.vProperties.push_back( { _DEC_WS_353B0F8B_This_file, iItem.wsA.size() ? CSecureWString( iItem.wsA ) : swsDash, true } );
		gItem.vProperties.push_back( { _DEC_WS_D104140C_Other_file, iItem.wsB.size() ? CSecureWString( iItem.wsB ) : swsDash, true } );
		if ( iItem.bOffsetA ) { gItem.vProperties.push_back( { _DEC_WS_8794DD83_Offset_in_this_file, Hex8( iItem.ui64OffsetA ) + (iItem.ui64LengthA ? _DEC_WS_43865999___ + CPeFormat::Dec( iItem.ui64LengthA ) + _DEC_WS_C1D51046__bytes : CSecureWString()), true } ); }
		if ( iItem.bOffsetB ) { gItem.vProperties.push_back( { _DEC_WS_DF6D33EC_Offset_in_other_file, Hex8( iItem.ui64OffsetB ) + (iItem.ui64LengthB ? _DEC_WS_43865999___ + CPeFormat::Dec( iItem.ui64LengthB ) + _DEC_WS_C1D51046__bytes : CSecureWString()), true } ); }
		if ( iItem.bExpected ) { gItem.vProperties.push_back( { _DEC_WS_B0DC2CAF_Build_specific, _DEC_WS_EBA35169_Yes__this_value_normally_differs_between_builds_, false } ); }
		gItem.swsNote = CSecureWString( iItem.wsNote );
		m_ppgDetails->SetGroups( { gItem } );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeComparePage::UpdateButtons() {
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		if ( m_pwCompare ) {
			const CSecureWString swsText = m_spJob ? _DEC_WS_51BAC044_Cancel : _DEC_WS_727431C1_Compare;
			if ( ControlText( m_pwCompare ) != std::wstring( swsText ) ) { ::SetWindowTextW( m_pwCompare->Wnd(), swsText.c_str() ); }
		}
		fEnable( m_pwOpenOther, m_bHasResult && m_wsOtherPath.size() );
		const bool bSel = m_sSel < m_rResult.vItems.size();
		fEnable( m_pwDetailButtons[0], bSel && m_rResult.vItems[m_sSel].bOffsetA );
		fEnable( m_pwDetailButtons[1], bSel && m_rResult.vItems[m_sSel].bOffsetB );
		fEnable( m_pwDetailButtons[2], bSel );
	}

	/**
	 * Asks for the other file.
	 **/
	void CPeComparePage::Browse() {
		const CSecureWString swsExe = _DEC_WS_EDDD547B_Executable_files;
		const CSecureWString swsExePat = _DEC_WS_79191C65___exe___dll___sys___ocx___cpl___scr___drv___efi___mui___winmd;
		const CSecureWString swsAll = _DEC_WS_230922FD_All_files;
		const CSecureWString swsAllPat = _DEC_WS_1A27DADE____;
		std::wstring wsFilter;
		for ( const CSecureWString * pswsPart : { &swsExe, &swsExePat, &swsAll, &swsAllPat } ) {
			wsFilter += (*pswsPart);
			wsFilter.push_back( L'\0' );
		}
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
		if ( !::GetOpenFileNameW( &ofnFile ) ) { return; }
		CompareWith( std::wstring( ofnFile.lpstrFile ) );
	}

	/**
	 * Selects bytes of one of the files in Deus Hex Machina.
	 *
	 * \param _bOther True for the other file.
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The number of bytes.
	 **/
	void CPeComparePage::OpenHex( bool _bOther, uint64_t _ui64Offset, uint64_t _ui64Size ) {
		if ( !m_fOnAction ) { return; }
		const uint64_t ui64FileSize = _bOther ? m_rResult.ui64SizeB : (m_ppoPeObject ? m_ppoPeObject->FileSize() : 0);
		if ( _ui64Offset >= ui64FileSize ) { return; }
		m_fOnAction( _bOther ? MX_A_RANGE_IN_OTHER_HEX : MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( std::min<uint64_t>( _ui64Size, ui64FileSize - _ui64Offset ), 1 ) );
	}

	/**
	 * Shows a context menu for a table.
	 *
	 * \param _ptTable The table.
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeComparePage::TableMenu( CPeTable * _ptTable, INT _iX, INT _iY ) {
		if ( !_ptTable ) { return false; }
		const uint32_t ui32Id = _ptTable->SelectedId();
		bool bThis = false, bOther = false, bSection = false;
		uint64_t ui64OffA = 0, ui64LenA = 0, ui64OffB = 0, ui64LenB = 0;
		size_t sSectA = SIZE_MAX;
		if ( _ptTable == m_ptItems && ui32Id < m_rResult.vItems.size() ) {
			const P::MX_ITEM & iItem = m_rResult.vItems[ui32Id];
			bThis = iItem.bOffsetA;
			bOther = iItem.bOffsetB;
			ui64OffA = iItem.ui64OffsetA;
			ui64LenA = iItem.ui64LengthA;
			ui64OffB = iItem.ui64OffsetB;
			ui64LenB = iItem.ui64LengthB;
		}
		else if ( _ptTable == m_ptSections && ui32Id < m_rResult.vSections.size() ) {
			const P::MX_SECTION & sSect = m_rResult.vSections[ui32Id];
			bThis = sSect.sA != SIZE_MAX && sSect.ui64RawA;
			bOther = sSect.sB != SIZE_MAX && sSect.ui64RawB;
			ui64OffA = sSect.ui64OffsetA + (sSect.bFirstDiff ? sSect.ui64FirstDiff : 0);
			ui64OffB = sSect.ui64OffsetB + (sSect.bFirstDiff ? sSect.ui64FirstDiff : 0);
			ui64LenA = ui64LenB = 1;
			bSection = sSect.sA != SIZE_MAX;
			sSectA = sSect.sA;
		}
		else if ( _ptTable == m_ptRuns && ui32Id < m_rResult.vRanges.size() ) {
			bThis = bOther = true;
			ui64OffA = ui64OffB = m_rResult.vRanges[ui32Id].ui64Offset;
			ui64LenA = ui64LenB = m_rResult.vRanges[ui32Id].ui64Length;
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		fItem( 1, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bThis );
		fItem( 2, _DEC_WS_DA593764_Open__Other_File_in_Deus_Hex_Machina, bOther );
		if ( _ptTable == m_ptSections ) { fItem( 3, _DEC_WS_6820FB96_Go_to__Section, bSection ); }
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 4, _DEC_WS_C282575D__Copy_Selected_Rows, _ptTable->SelectedIds().size() != 0 );
		fItem( 5, _DEC_WS_A8FF5079_Copy__Table, _ptTable->RowCount() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( _ptTable->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : { OpenHex( false, ui64OffA, ui64LenA ); break; }
			case 2 : { OpenHex( true, ui64OffB, ui64LenB ); break; }
			case 3 : {
				if ( m_fOnAction && sSectA != SIZE_MAX ) { m_fOnAction( MX_A_SECTION, sSectA, 0 ); }
				break;
			}
			case 4 : { CopyText( Wnd(), _ptTable->SelectedText() ); break; }
			case 5 : { CopyText( Wnd(), _ptTable->ToText() ); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Reads up to 8 bytes as hexadecimal text.
	 *
	 * \param _poPe The file.
	 * \param _ui64Offset The file offset.
	 * \param _ui64Length The number of bytes wanted.
	 * \return Returns the bytes, followed by an ellipsis if there are more.
	 **/
	CSecureWString CPeComparePage::BytesText( const CPeObject &_poPe, uint64_t _ui64Offset, uint64_t _ui64Length ) {
		if ( _ui64Offset >= _poPe.FileSize() ) { return CPeFormat::Dash(); }
		const uint32_t ui32Len = uint32_t( std::min<uint64_t>( std::min<uint64_t>( _ui64Length, 8 ), _poPe.FileSize() - _ui64Offset ) );
		uint8_t ui8Buf[8] = {};
		if ( !ui32Len || !_poPe.ReadFileBytes( _ui64Offset, ui8Buf, ui32Len ) ) { return CPeFormat::Dash(); }
		CSecureWString swsRet;
		for ( uint32_t I = 0; I < ui32Len; ++I ) {
			const uint8_t ui8Hi = uint8_t( ui8Buf[I] >> 4 ), ui8Lo = uint8_t( ui8Buf[I] & 0xF );
			if ( I ) { swsRet.push_back( L' ' ); }
			swsRet.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'A' + (ui8Hi - 10) ) );
			swsRet.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'A' + (ui8Lo - 10) ) );
		}
		if ( _ui64Length > 8 ) { swsRet += _DEC_WS_E96CCF45__ + Ellipsis(); }
		return swsRet;
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui8Status The status (CPeCompare::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeComparePage::StatusColor( uint8_t _ui8Status ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui8Status ) {
			case P::MX_S_CHANGED : { return cColors.crWarning; }
			case P::MX_S_ADDED : { return cColors.crAccent; }
			case P::MX_S_REMOVED : { return RGB( 0x8A, 0x63, 0xD2 ); }
			default : { return cColors.crGood; }
		}
	}

	/**
	 * Gets the file name of a path.
	 *
	 * \param _wsPath The path.
	 * \return Returns the part after the last separator.
	 **/
	std::wstring CPeComparePage::FileName( const std::wstring &_wsPath ) {
		const size_t sSlash = _wsPath.find_last_of( std::wstring( { L'\\', L'/' } ) );
		return sSlash == std::wstring::npos ? _wsPath : _wsPath.substr( sSlash + 1 );
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeComparePage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Measures and optionally draws the summary under the title.
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeComparePage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( !m_ppoPeObject ) { return iY; }
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
		};
		std::vector<MX_PART> vParts = {
			{ _DEC_WS_6E515798_This_file_, CSecureWString( FileName( m_ppoPeObject->GetPath() ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( m_ppoPeObject->FileSize() ) + _DEC_WS_0FCE4654__bytes_ },
		};
		if ( m_bHasResult ) { vParts.push_back( { _DEC_WS_1D697E00_Other_file_, CSecureWString( FileName( m_wsOtherPath ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( m_rResult.ui64SizeB ) + _DEC_WS_0FCE4654__bytes_ } ); }
		int iX = iMargin;
		for ( const auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = std::min( TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_BOLD ), iWidth - iLabW - Scale( 5 ) );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, iX + iLabW + Scale( 5 ) + iValW, iDy + iSmallH ), MX_F_BOLD, cColors.crText, uiLine );
			}
			iX += iLabW + Scale( 5 ) + iValW + Scale( 20 );
		}
		return iY + iSmallH;
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeComparePage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = ControlText( _pwButton );
		int iW = Scale( 72 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeComparePage::ControlText( const CWidget * _pwControl ) {
		std::wstring wsRet;
		if ( !_pwControl || !_pwControl->Wnd() ) { return wsRet; }
		const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
		if ( iLen <= 0 || iLen > 32768 ) { return wsRet; }
		wsRet.resize( size_t( iLen ) + 1 );
		const int iGot = ::GetWindowTextW( _pwControl->Wnd(), wsRet.data(), iLen + 1 );
		wsRet.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
		return wsRet;
	}

	/**
	 * Draws the control.
	 **/
	void CPeComparePage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_F6E0861B_File_Comparison;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = m_bHasResult ? (m_rResult.bIdentical ? _DEC_WS_13E6FEB1_Identical : _DEC_WS_EEF60240_Different) : _DEC_WS_4E1C0837_Structural_and_byte_comparison;
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, (m_bHasResult && m_rResult.bIdentical) ? cColors.crGood : cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		auto fCard = [&]( const LSW_RECT &_rCard ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rToolCard );
		fCard( m_rCard );
		if ( m_rProgress.right > m_rProgress.left && m_spJob ) {
			LSW_RECT rTrack( m_rProgress.left, fY( m_rProgress.top ), m_rProgress.right, fY( m_rProgress.bottom ) );
			FillRoundRect( _hDc, rTrack, Scale( 3 ), cColors.crCard, cColors.crBorder, false );
			const int iFill = int( int64_t( rTrack.Width() ) * std::min<uint32_t>( m_spJob->aui32Progress.load(), 1000 ) / 1000 );
			if ( iFill > 0 ) {
				LSW_RECT rFill( rTrack.left, rTrack.top, rTrack.left + iFill, rTrack.bottom );
				FillRoundRect( _hDc, rFill, Scale( 3 ), cColors.crAccent, cColors.crAccent, false );
			}
		}
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const MX_TILE & tTile = m_vTiles[I];
			LSW_RECT rTile( tTile.rRect.left, fY( tTile.rRect.top ), tTile.rRect.right, fY( tTile.rRect.bottom ) );
			if ( rTile.bottom < _rClient.top || rTile.top > _rClient.bottom ) { continue; }
			size_t sCount = 0;
			for ( const auto & aItem : m_rResult.vItems ) {
				if ( aItem.ui8Status == tTile.ui8Status && !(m_bHideNoise && aItem.bExpected) ) { ++sCount; }
			}
			const COLORREF crStatus = StatusColor( tTile.ui8Status );
			const bool bActive = m_ui32Status == tTile.ui8Status;
			const COLORREF crFill = bActive ? Blend( crStatus, cColors.crBack, 0.85 ) : (I == m_sHoverTile ? cColors.crHover : cColors.crBack);
			FillRoundRect( _hDc, rTile, Scale( 6 ), crFill, bActive ? crStatus : cColors.crBorder, true );
			LSW_RECT rBar( rTile.left + Scale( 1 ), rTile.top + Scale( 6 ), rTile.left + Scale( 4 ), rTile.bottom - Scale( 6 ) );
			::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( crStatus ) );
			const CSecureWString swsCount = CPeFormat::Dec( sCount );
			LSW_RECT rNum( rTile.left + Scale( 12 ), rTile.top + Scale( 6 ), rTile.right - Scale( 8 ), rTile.top + Scale( 6 ) + FontHeight( MX_F_TITLE ) );
			Text( _hDc, swsCount.c_str(), rNum, MX_F_TITLE, sCount ? crStatus : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			LSW_RECT rName( rTile.left + Scale( 12 ), rNum.bottom + Scale( 2 ), rTile.right - Scale( 8 ), rTile.bottom - Scale( 4 ) );
			const CSecureWString swsName = CSecureWString( P::StatusName( tTile.ui8Status ) );
			Text( _hDc, swsName.c_str(), rName, MX_F_SMALL, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		for ( auto & aLabel : m_vLabels ) {
			const LSW_RECT rLabel( aLabel.iX, fY( aLabel.iY ), aLabel.iX + aLabel.iW, fY( aLabel.iY ) + aLabel.iH );
			if ( rLabel.bottom < _rClient.top || rLabel.top > _rClient.bottom ) { continue; }
			const COLORREF crText = aLabel.crColor == CLR_INVALID ? cColors.crSubtle : aLabel.crColor;
			Text( _hDc, aLabel.swsText.c_str(), rLabel, aLabel.fFont, crText, aLabel.uiFormat ? aLabel.uiFormat : (DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX) );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			switch ( _wId ) {
				case MX_CI_OTHER : {
					if ( _wCtrlCode == CBN_DROPDOWN ) { FillChoices(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_BROWSE : {
					Browse();
					return LSW_H_HANDLED;
				}
				case MX_CI_COMPARE : {
					if ( m_spJob ) { m_spJob->abCancel = true; }
					else {
						std::wstring wsPath = ControlText( m_pwOther );
						const LRESULT lrSel = ::SendMessageW( m_pwOther->Wnd(), CB_GETCURSEL, 0, 0 );
						if ( wsPath.empty() && lrSel >= 0 ) {
							const LRESULT lrLen = ::SendMessageW( m_pwOther->Wnd(), CB_GETLBTEXTLEN, WPARAM( lrSel ), 0 );
							if ( lrLen > 0 && lrLen < 32768 ) {
								wsPath.resize( size_t( lrLen ) + 1 );
								::SendMessageW( m_pwOther->Wnd(), CB_GETLBTEXT, WPARAM( lrSel ), reinterpret_cast<LPARAM>(wsPath.data()) );
								wsPath.resize( size_t( lrLen ) );
							}
						}
						CompareWith( wsPath );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_OTHER : {
					if ( m_fOnAction && m_wsOtherPath.size() ) { m_fOnAction( MX_A_OPEN_OTHER, 0, 0 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SHOW : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_bShowAll = ::SendMessageW( m_pwShow->Wnd(), CB_GETCURSEL, 0, 0 ) == 1;
						m_ui32Status = P::MX_S_TOTAL;
						FillItems();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CATEGORY : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwCategory->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Category = (lrSel > 0 && lrSel <= LRESULT( P::MX_C_TOTAL )) ? uint32_t( lrSel - 1 ) : uint32_t( P::MX_C_TOTAL );
						FillItems();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_NOISE : {
					m_bHideNoise = ::SendMessageW( m_pwNoise->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
					FillItems();
					Layout();
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsFind = Lower( Trimmed( ControlText( m_pwFind ) ) );
						FillItems();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_HEX_THIS : {
					if ( m_sSel < m_rResult.vItems.size() && m_rResult.vItems[m_sSel].bOffsetA ) { OpenHex( false, m_rResult.vItems[m_sSel].ui64OffsetA, m_rResult.vItems[m_sSel].ui64LengthA ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_HEX_OTHER : {
					if ( m_sSel < m_rResult.vItems.size() && m_rResult.vItems[m_sSel].bOffsetB ) { OpenHex( true, m_rResult.vItems[m_sSel].ui64OffsetB, m_rResult.vItems[m_sSel].ui64LengthB ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY : {
					if ( m_ppgDetails && m_sSel < m_rResult.vItems.size() ) { CopyText( Wnd(), m_ppgDetails->ToText() ); }
					return LSW_H_HANDLED;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_TIMER.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_JOB_TIMER ) { return LSW_H_CONTINUE; }
		try {
			FinishJob();
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		try {
			const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
			for ( const auto & aTile : m_vTiles ) {
				const LSW_RECT & rR = aTile.rRect;
				if ( iX < rR.left || iX >= rR.right || iY < rR.top || iY >= rR.bottom ) { continue; }
				m_ui32Status = m_ui32Status == aTile.ui8Status ? uint32_t( P::MX_S_TOTAL ) : uint32_t( aTile.ui8Status );
				if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_T_DIFFERENCES, false ); }
				FillItems();
				Layout();
				return LSW_H_HANDLED;
			}
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
		size_t sTile = SIZE_MAX;
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const LSW_RECT & rR = m_vTiles[I].rRect;
			if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom ) { sTile = I; }
		}
		if ( sTile != SIZE_MAX ) { ::SetCursor( ::LoadCursorW( NULL, IDC_HAND ) ); }
		if ( sTile != m_sHoverTile ) {
			m_sHoverTile = sTile;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHoverTile != SIZE_MAX ) {
			m_sHoverTile = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeComparePage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
