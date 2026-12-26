#include "MXPeAddressConverterPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <commctrl.h>
#include <set>

namespace mx {

	namespace {

		typedef CPeAddressMap											A;

		const UINT_PTR													g_uiptrInputSubclass = 0x4D58;

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		std::wstring													Trimmed( const std::wstring &_wsText ) {
			size_t sStart = 0, sEnd = _wsText.size();
			while ( sStart < sEnd && (_wsText[sStart] == L' ' || _wsText[sStart] == L'\t') ) { ++sStart; }
			while ( sEnd > sStart && (_wsText[sEnd-1] == L' ' || _wsText[sEnd-1] == L'\t') ) { --sEnd; }
			return _wsText.substr( sStart, sEnd - sStart );
		}

	}	// namespace

	// == Functions.
	CPeAddressConverterPage::~CPeAddressConverterPage() {
		if ( m_pwInput && m_pwInput->Wnd() ) { ::RemoveWindowSubclass( m_pwInput->Wnd(), InputProc, g_uiptrInputSubclass ); }
	}

	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeAddressConverterPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_amMap.Prepare( (*m_ppoPeObject) );
			m_vHistory.clear();
			m_bCur = false;
			m_wsError.clear();
			m_swsMessage.clear();
			if ( !m_ptHistory && !CreateChildren() ) { return false; }
			FillSections();
			FillHistory();
			const uint32_t ui32Ep = m_ppoPeObject->WinHeader().AddressOfEntryPoint;
			SetInputText( ui32Ep ? std::wstring( _DEC_WS_C03ED7F8_EntryPoint ) : std::wstring() );
			Reconvert();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Converts an address as if it had been typed, and adds it to the history.
	 *
	 * \param _ui8Kind The kind (CPeAddressMap::MX_KIND; not MX_K_AUTO).
	 * \param _ui64Value The address.
	 **/
	void CPeAddressConverterPage::ConvertAddress( uint8_t _ui8Kind, uint64_t _ui64Value ) {
		try {
			std::wstring wsPrefix;
			switch ( _ui8Kind ) {
				case A::MX_K_OFFSET : { wsPrefix = _DEC_WS_FBF09A48_off_; break; }
				case A::MX_K_VA : { wsPrefix = _DEC_WS_15D74EA4_va_; break; }
				default : { wsPrefix = _DEC_WS_0AE420BD_rva_; }
			}
			SetInputText( wsPrefix + m_amMap.Format( _ui64Value, _ui8Kind ) );
			Reconvert();
			AddToHistory();
		}
		catch ( ... ) {}
	}

	/**
	 * Moves the keyboard focus to the address box and selects its text.
	 **/
	void CPeAddressConverterPage::FocusInput() {
		if ( !m_pwInput || !m_pwInput->Wnd() ) { return; }
		::SetFocus( m_pwInput->Wnd() );
		::SendMessageW( m_pwInput->Wnd(), EM_SETSEL, 0, -1 );
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns the current conversion.
	 **/
	CSecureWString CPeAddressConverterPage::StatusText() const {
		if ( !m_bCur ) { return m_wsError.size() ? CSecureWString( m_wsError ) : CSecureWString( _DEC_WS_551E8E12_Type_an_address_to_convert ); }
		const CSecureWString swsDash = CPeFormat::Dash();
		return _DEC_WS_A05B2EC7_Offset_ + (m_rCur.bOffset ? CSecureWString( m_amMap.Format( m_rCur.ui64Offset, A::MX_K_OFFSET ) ) : swsDash) + CPeFormat::Dot() +
			_DEC_WS_FA7D14BB_RVA_ + (m_rCur.bRva ? CSecureWString( m_amMap.Format( m_rCur.ui64Rva, A::MX_K_RVA ) ) : swsDash) + CPeFormat::Dot() +
			_DEC_WS_457CD59C_VA_ + (m_rCur.bVa ? CSecureWString( m_amMap.Format( m_rCur.ui64Va, A::MX_K_VA ) ) : swsDash) + CPeFormat::Dot() + CSecureWString( ShortLocation( m_rCur ) );
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the current conversion, the history, and the section map.
	 **/
	CSecureWString CPeAddressConverterPage::ToText() const {
		CSecureWString swsRet;
		CSecureWString swsNl;
		swsNl.push_back( L'\r' );
		swsNl.push_back( L'\n' );
		if ( m_bCur ) {
			swsRet += _DEC_WS_F2CC2494_Conversion + swsNl;
			swsRet += CSecureWString( m_amMap.ResultText( m_rCur ) );
			swsRet += swsNl;
		}
		if ( m_vHistory.size() ) {
			std::vector<size_t> vAll;
			for ( size_t I = 0; I < m_vHistory.size(); ++I ) { vAll.push_back( I ); }
			swsRet += _DEC_WS_E80749D7_History + swsNl + HistoryText( vAll ) + swsNl;
		}
		if ( m_ptSections ) { swsRet += _DEC_WS_FDB146F4_Section_map + swsNl + m_ptSections->ToText(); }
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeAddressConverterPage::CreateChildren() {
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
		auto fItems = [&]( CWidget * _pwCombo, const std::vector<CSecureWString> &_vItems, uint32_t _ui32Sel ) {
			for ( const auto & aItem : _vItems ) { ::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
			::SendMessageW( _pwCombo->Wnd(), CB_SETCURSEL, _ui32Sel, 0 );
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

		m_pwMode = fNative( LSW_LT_COMBOBOX, MX_CI_MODE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwInput = fNative( LSW_LT_EDIT, MX_CI_INPUT, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwBase = fNative( LSW_LT_COMBOBOX, MX_CI_BASE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwConvert = fButton( MX_CI_CONVERT, _DEC_WS_9EEA9840_Add_to_History );
		m_pwPaste = fButton( MX_CI_PASTE, _DEC_WS_6A2BA0F9_Convert_Pasted_List );
		if ( !m_pwMode || !m_pwInput || !m_pwBase || !m_pwConvert || !m_pwPaste ) { return false; }
		fItems( m_pwMode, { _DEC_WS_178147BD_Auto_detect, _DEC_WS_7DA1C37A_File_offset, _DEC_WS_7D43A818_RVA, _DEC_WS_ACE3992B_VA }, 0 );
		fItems( m_pwBase, { _DEC_WS_A0692B77_Hexadecimal, _DEC_WS_95408A0F_Decimal }, 0 );
		::SendMessageW( m_pwInput->Wnd(), EM_SETLIMITTEXT, 1024, 0 );
		::SendMessageW( m_pwInput->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_MONO )), FALSE );
		::SendMessageW( m_pwInput->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_46315366_Address_or_expression__such_as_1000__va_140001000__or__text_20 ).c_str()) );
		::SetWindowSubclass( m_pwInput->Wnd(), InputProc, g_uiptrInputSubclass, reinterpret_cast<DWORD_PTR>(this) );

		m_ppgDetails = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_DETAILS ), this );
		if ( !m_ppgDetails ) { return false; }
		const CSecureWString swsButtons[4] = { _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_E97C3813_Go_to_Section, _DEC_WS_4FDA7DE8_Go_to_Structure, _DEC_WS_ED8814BC_Copy };
		const WORD wIds[4] = { MX_CI_OPEN_HEX, MX_CI_SECTION, MX_CI_STRUCTURE, MX_CI_COPY };
		for ( size_t I = 0; I < 4; ++I ) {
			m_pwButtons[I] = fButton( wIds[I], swsButtons[I] );
			if ( !m_pwButtons[I] ) { return false; }
		}

		m_ptHistory = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_HISTORY, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwClear = fButton( MX_CI_CLEAR, _DEC_WS_6F85D0F6_Clear_History );
		m_ptSections = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_SECTIONS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptHistory || !m_pwClear || !m_ptSections ) { return false; }
		m_ptHistory->SetColumns( {
			fCol( _DEC_WS_19E91DD3_Input, 170, true, false, true ),
			fCol( _DEC_WS_61B74C3D_As, 80, false, false, true ),
			fCol( _DEC_WS_7A0DC64C_File_Offset, 110, true, false, false ),
			fCol( _DEC_WS_7D43A818_RVA, 110, true, false, false ),
			fCol( _DEC_WS_ACE3992B_VA, 150, true, false, false ),
			fCol( _DEC_WS_A7E8EB9D_Location, 240, false, true, true ),
		} );
		m_ptHistory->SetSortable( true );
		m_ptHistory->SetMultiSelect( true );
		m_ptHistory->SetEmptyText( _DEC_WS_E075BB0F_Press_Enter_or_click_Add_to_History_to_keep_a_conversion_here_ );
		m_ptHistory->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				if ( _ui32Id < m_vHistory.size() ) {
					SetInputText( m_vHistory[_ui32Id].wsInput );
					Reconvert();
				}
			}
			catch ( ... ) {}
		} );
		m_ptHistory->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return HistoryMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		m_ptSections->SetColumns( {
			fCol( _DEC_WS_E2CE4373_Section, 110, false, false, true ),
			fCol( _DEC_WS_1015BB7E_Raw_Start, 105, true, false, false ),
			fCol( _DEC_WS_C6BEC4BD_Raw_End, 105, true, false, false ),
			fCol( _DEC_WS_3F59BEE9_Virtual_Start, 105, true, false, false ),
			fCol( _DEC_WS_66C9474A_Virtual_End, 105, true, false, false ),
			fCol( _DEC_WS_A05B2EC7_Offset_ + CSecureWString( 1, wchar_t( 0x2192 ) ) + _DEC_WS_03740128__RVA, 130, true, false, false ),
			fCol( _DEC_WS_01C52E62_Access, 70, true, true, false ),
		} );
		m_ptSections->SetSortable( true );
		m_ptSections->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				const auto & vMap = m_amMap.SectionMap();
				if ( _ui32Id < vMap.size() ) {
					SetInputText( _DEC_WS_0AE420BD_rva_ + m_amMap.Format( vMap[_ui32Id].ui64VirtStart, A::MX_K_RVA ) );
					Reconvert();
				}
			}
			catch ( ... ) {}
		} );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeAddressConverterPage::Layout() {
		if ( !m_ptHistory || !m_ptSections || !m_ppgDetails || !m_pwButtons[3] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iBoldH = FontHeight( MX_F_BOLD );
		m_vLabels.clear();
		m_vTiles.clear();
		m_rChip = LSW_RECT();
		HDC hDc = ::GetDC( Wnd() );
		auto fTextW = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		const int iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		HDWP hDwp = ::BeginDeferWindowPos( 16 );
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
		auto fNote = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText, COLORREF _crColor, MX_FONTS _fFont ) {
			if ( _swsText.empty() ) { return; }
			int iH = FontHeight( _fFont );
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( _fFont ) );
				RECT rCalc = { 0, 0, std::max( _iW, 1 ), 10 };
				::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
				iH = std::max( int( rCalc.bottom - rCalc.top ), FontHeight( _fFont ) );
			}
			fLabel( _iX, _iY, _iW, iH, _swsText, _fFont, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			_iY += iH + Scale( 6 );
		};

		int iY = iSummaryBottom + Scale( 14 );
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			int iNext = iY + iPad;
			const int iModeW = Scale( 130 ), iBaseW = Scale( 130 );
			const int iConvW = ButtonWidth( m_pwConvert ), iPasteW = ButtonWidth( m_pwPaste );
			int iX = iLeft;
			fPlace( m_pwMode, iX, iNext, iModeW, Scale( 300 ) );
			iX += iModeW + Scale( 8 );
			const int iFixed = iBaseW + iConvW + iPasteW + Scale( 8 ) * 3;
			int iInputW = iRight - iX - iFixed;
			bool bWrap = false;
			if ( iInputW < Scale( 220 ) ) {
				iInputW = iRight - iX;
				bWrap = true;
			}
			fPlace( m_pwInput, iX, iNext, iInputW, iCtrlH );
			if ( bWrap ) {
				iNext += iCtrlH + Scale( 8 );
				iX = iLeft;
			}
			else { iX += iInputW + Scale( 8 ); }
			fPlace( m_pwBase, iX, iNext, iBaseW, Scale( 200 ) );
			iX += iBaseW + Scale( 8 );
			fPlace( m_pwConvert, iX, iNext + (iCtrlH - iButtonH) / 2, iConvW, iButtonH );
			iX += iConvW + Scale( 8 );
			fPlace( m_pwPaste, iX, iNext + (iCtrlH - iButtonH) / 2, iPasteW, iButtonH );
			iNext += std::max( iCtrlH, iButtonH ) + Scale( 8 );
			CSecureWString swsHint;
			COLORREF crHint = cColors.crSubtle;
			if ( m_wsError.size() ) {
				swsHint = CSecureWString( m_wsError );
				crHint = cColors.crBad;
			}
			else if ( m_bCur ) {
				swsHint = _DEC_WS_0A0E2CF8_Interpreted_as_ + CSecureWString( A::KindName( m_rCur.ui8Kind ) ) + _DEC_WS_E96CCF45__ + CSecureWString( m_amMap.Format( m_rCur.ui64Input, m_rCur.ui8Kind ) ) +
					_DEC_WS_02A3DB64____Prefix_with_off___rva___or_va__to_choose__use______________for_decimal__and_symbols_such_as_ImageBase__EntryPoint__section_names__and_exports_;
			}
			else { swsHint = _DEC_WS_8720A693_Numbers_are_hexadecimal_unless_Decimal_is_selected___Prefix_with_off___rva___or_va__to_choose_the_kind_of_address_; }
			fNote( iLeft, iNext, iRight - iLeft, swsHint, crHint, MX_F_SMALL );
			m_rInputCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad - Scale( 6 ) );
			iY = m_rInputCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iInner = iRight - iLeft;
			int iNext = iY + iPad;
			const int iTileGap = Scale( 10 );
			const int iTileW = (iInner - iTileGap * 2) / 3;
			const int iTileH = FontHeight( MX_F_SMALL ) + FontHeight( MX_F_TITLE ) + Scale( 20 );
			const uint8_t ui8Kinds[3] = { A::MX_K_OFFSET, A::MX_K_RVA, A::MX_K_VA };
			if ( iTileW >= Scale( 150 ) ) {
				for ( size_t I = 0; I < 3; ++I ) {
					MX_TILE tTile;
					tTile.rRect = LSW_RECT( iLeft + int( I ) * (iTileW + iTileGap), iNext, iLeft + int( I ) * (iTileW + iTileGap) + iTileW, iNext + iTileH );
					tTile.ui8Kind = ui8Kinds[I];
					m_vTiles.push_back( tTile );
				}
				iNext += iTileH + Scale( 12 );
			}
			else {
				for ( size_t I = 0; I < 3; ++I ) {
					MX_TILE tTile;
					tTile.rRect = LSW_RECT( iLeft, iNext, iRight, iNext + iTileH );
					tTile.ui8Kind = ui8Kinds[I];
					m_vTiles.push_back( tTile );
					iNext += iTileH + Scale( 8 );
				}
				iNext += Scale( 4 );
			}
			if ( m_bCur ) {
				const CSecureWString swsRegion = CSecureWString( A::RegionName( m_rCur.ui8Region ) );
				const int iChipW = fTextW( swsRegion, MX_F_BOLD ) + Scale( 20 );
				const int iChipH = iBoldH + Scale( 10 );
				m_rChip = LSW_RECT( iLeft, iNext, iLeft + iChipW, iNext + iChipH );
				CSecureWString swsWhere = CSecureWString( ShortLocation( m_rCur ) );
				if ( swsWhere != swsRegion ) { fLabel( m_rChip.right + Scale( 10 ), iNext, iRight - m_rChip.right - Scale( 10 ), iChipH, swsWhere, MX_F_NORMAL, cColors.crText, 0 ); }
				iNext += iChipH + Scale( 10 );
				fShow( m_ppgDetails, true );
				const bool bTwo = iInner >= Scale( 760 );
				const int iColW = bTwo ? (iInner - Scale( 24 )) * 11 / 20 : iInner;
				const int iRightX = bTwo ? iLeft + iColW + Scale( 24 ) : iLeft;
				const int iRightW = bTwo ? iInner - iColW - Scale( 24 ) : iInner;
				const int iGridH = std::max( m_ppgDetails->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgDetails, iLeft, iNext, iColW, iGridH );
				int iRightY = bTwo ? iNext : iNext + iGridH + Scale( 12 );
				if ( m_vBytes.size() ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_7E3AAC77_Bytes_at_the_file_offset, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					for ( size_t L = 0; L < m_vBytes.size(); L += 16 ) {
						std::wstring wsLine = m_amMap.Format( m_rCur.ui64Offset + L, A::MX_K_OFFSET ).substr( 2 ) + _DEC_WS_EF331695___;
						std::wstring wsAscii;
						for ( size_t B = 0; B < 16; ++B ) {
							if ( L + B < m_vBytes.size() ) {
								const uint8_t ui8B = m_vBytes[L+B];
								const uint8_t ui8Hi = uint8_t( ui8B >> 4 ), ui8Lo = uint8_t( ui8B & 0xF );
								wsLine.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'A' + (ui8Hi - 10) ) );
								wsLine.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'A' + (ui8Lo - 10) ) );
								wsLine.push_back( L' ' );
								wsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
							}
							else { wsLine += _DEC_WS_69E69B98____; }
						}
						fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_MONO ) + Scale( 2 ), CSecureWString( wsLine + _DEC_WS_E96CCF45__ + wsAscii ), MX_F_MONO, cColors.crText, 0 );
						iRightY += FontHeight( MX_F_MONO ) + Scale( 2 );
					}
					iRightY += Scale( 10 );
				}
				if ( m_rCur.vNotes.size() ) {
					fLabel( iRightX, iRightY, iRightW, FontHeight( MX_F_SMALL ) + Scale( 2 ), _DEC_WS_C0DA8988_Notes, MX_F_SMALL, cColors.crSubtle, 0 );
					iRightY += FontHeight( MX_F_SMALL ) + Scale( 4 );
					for ( const auto & aNote : m_rCur.vNotes ) { fNote( iRightX, iRightY, iRightW, CSecureWString( aNote ), A::RegionMapped( m_rCur.ui8Region ) ? cColors.crText : cColors.crWarning, MX_F_NORMAL ); }
				}
				iNext = std::max( iNext + iGridH, iRightY ) + Scale( 10 );
				int iBX = iLeft;
				for ( size_t I = 0; I < 4; ++I ) {
					fShow( m_pwButtons[I], true );
					const int iW = ButtonWidth( m_pwButtons[I] );
					if ( iBX > iLeft && iBX + iW > iRight ) {
						iBX = iLeft;
						iNext += iButtonH + Scale( 8 );
					}
					fPlace( m_pwButtons[I], iBX, iNext, iW, iButtonH );
					iBX += iW + Scale( 8 );
				}
				iNext += iButtonH;
			}
			else {
				fShow( m_ppgDetails, false );
				for ( auto aButton : m_pwButtons ) { fShow( aButton, false ); }
				fNote( iLeft, iNext, iInner, m_wsError.size() ? _DEC_WS_DBC97F6E_Correct_the_address_to_see_where_it_lies_ : _DEC_WS_4D50AA9C_Type_a_file_offset__an_RVA__or_a_virtual_address_above_, cColors.crSubtle, MX_F_NORMAL );
			}
			m_rResultCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rResultCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			int iNext = iY + iPad;
			const CSecureWString swsHead = _DEC_WS_E80749D7_History + CPeFormat::Dot() + CPeFormat::Dec( m_vHistory.size() );
			fLabel( iLeft, iNext, iRight - iLeft, iBoldH + Scale( 2 ), swsHead, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 8 );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_vHistory.size(), 4, 12 ) );
			fPlace( m_ptHistory, iLeft, iNext, iRight - iLeft, iTableH );
			iNext += iTableH + Scale( 10 );
			const int iClearW = ButtonWidth( m_pwClear );
			fPlace( m_pwClear, iRight - iClearW, iNext, iClearW, iButtonH );
			const CSecureWString swsHint = m_swsMessage.size() ? m_swsMessage : _DEC_WS_236B1DC3_Double_click_an_entry_to_convert_it_again___Right_click_for_more_;
			const COLORREF crHint = m_swsMessage.size() ? (m_bMessageError ? cColors.crWarning : cColors.crGood) : cColors.crSubtle;
			fLabel( iLeft, iNext, std::max( iRight - iClearW - iLeft - Scale( 8 ), 0 ), iButtonH, swsHint, MX_F_SMALL, crHint, 0 );
			iNext += iButtonH;
			m_rHistoryCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rHistoryCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			int iNext = iY + iPad;
			fLabel( iLeft, iNext, iRight - iLeft, iBoldH + Scale( 2 ), _DEC_WS_C5FC0014_Section_Map, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 4 );
			fNote( iLeft, iNext, iRight - iLeft, _DEC_WS_86660EEB_RVA___file_offset_ + CSecureWString( 1, wchar_t( 0x2212 ) ) + _DEC_WS_FE06B259__PointerToRawData___VirtualAddress__for_the_part_of_a_section_that_is_backed_by_raw_data___Double_click_a_section_to_convert_its_start_,
				cColors.crSubtle, MX_F_SMALL );
			const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptSections->RowCount(), 2, 16 ) );
			fPlace( m_ptSections, iLeft, iNext, iRight - iLeft, iTableH );
			iNext += iTableH;
			m_rSectionCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rSectionCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Converts the text in the address box.
	 **/
	void CPeAddressConverterPage::Reconvert() {
		m_bCur = false;
		m_wsError.clear();
		m_vBytes.clear();
		const std::wstring wsText = Trimmed( ControlText( m_pwInput ) );
		if ( wsText.size() && m_ppoPeObject ) {
			uint64_t ui64Value = 0;
			uint8_t ui8Kind = A::MX_K_RVA;
			if ( m_amMap.Parse( wsText, m_ui8Mode, m_bHex, ui64Value, ui8Kind, m_wsError ) ) {
				m_rCur = m_amMap.Convert( ui64Value, ui8Kind );
				m_bCur = true;
				if ( m_rCur.bOffset && m_rCur.ui64Offset < m_ppoPeObject->FileSize() ) {
					const uint64_t ui64Avail = m_ppoPeObject->FileSize() - m_rCur.ui64Offset;
					m_vBytes.resize( size_t( std::min<uint64_t>( ui64Avail, 32 ) ) );
					if ( m_vBytes.size() && !m_ppoPeObject->ReadFileBytes( m_rCur.ui64Offset, m_vBytes.data(), uint32_t( m_vBytes.size() ) ) ) { m_vBytes.clear(); }
				}
			}
		}
		UpdateDetails();
		UpdateButtons();
		if ( m_ptSections ) {
			m_bUpdating = true;
			m_ptSections->SetSelectedId( (m_bCur && m_rCur.sSection != SIZE_MAX) ? uint32_t( m_rCur.sSection ) : 0xFFFFFFFF, false );
			m_bUpdating = false;
		}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Adds the current input to the history.
	 **/
	void CPeAddressConverterPage::AddToHistory() {
		const std::wstring wsText = Trimmed( ControlText( m_pwInput ) );
		if ( wsText.empty() || !m_bCur ) { return; }
		if ( m_vHistory.size() && m_vHistory[0].wsInput == wsText && m_vHistory[0].bOk && m_vHistory[0].rResult.ui8Kind == m_rCur.ui8Kind ) { return; }
		MX_HISTORY hEntry;
		hEntry.wsInput = wsText;
		hEntry.bOk = true;
		hEntry.rResult = m_rCur;
		m_vHistory.insert( m_vHistory.begin(), hEntry );
		if ( m_vHistory.size() > 2000 ) { m_vHistory.resize( 2000 ); }
		m_swsMessage.clear();
		FillHistory();
		Layout();
	}

	/**
	 * Converts each address listed on the clipboard and adds them to the history.
	 **/
	void CPeAddressConverterPage::ConvertClipboard() {
		std::wstring wsClip;
		if ( ::OpenClipboard( Wnd() ) ) {
			HANDLE hData = ::GetClipboardData( CF_UNICODETEXT );
			if ( hData ) {
				const wchar_t * pwcData = static_cast<const wchar_t *>(::GlobalLock( hData ));
				if ( pwcData ) {
					const size_t sMax = std::min<size_t>( ::GlobalSize( hData ) / sizeof( wchar_t ), 4 * 1024 * 1024 );
					size_t sLen = 0;
					while ( sLen < sMax && pwcData[sLen] ) { ++sLen; }
					try {
						wsClip.assign( pwcData, sLen );
					}
					catch ( ... ) { wsClip.clear(); }
					::GlobalUnlock( hData );
				}
			}
			::CloseClipboard();
		}
		const std::vector<std::wstring> vItems = A::SplitList( wsClip, 1000 );
		if ( vItems.empty() ) {
			SetMessage( _DEC_WS_15CEB60A_The_clipboard_has_no_addresses___Copy_addresses_separated_by_lines__commas__semicolons__or_tabs_, true );
			return;
		}
		size_t sOk = 0, sBad = 0;
		std::vector<MX_HISTORY> vNew;
		for ( const auto & aItem : vItems ) {
			MX_HISTORY hEntry;
			hEntry.wsInput = aItem;
			uint64_t ui64Value = 0;
			uint8_t ui8Kind = A::MX_K_RVA;
			if ( m_amMap.Parse( aItem, m_ui8Mode, m_bHex, ui64Value, ui8Kind, hEntry.wsError ) ) {
				hEntry.bOk = true;
				hEntry.rResult = m_amMap.Convert( ui64Value, ui8Kind );
				++sOk;
			}
			else { ++sBad; }
			vNew.push_back( std::move( hEntry ) );
		}
		std::reverse( vNew.begin(), vNew.end() );
		m_vHistory.insert( m_vHistory.begin(), vNew.begin(), vNew.end() );
		if ( m_vHistory.size() > 2000 ) { m_vHistory.resize( 2000 ); }
		FillHistory();
		SetMessage( _DEC_WS_14915015_Converted_ + CPeFormat::Dec( sOk ) + (sOk == 1 ? _DEC_WS_0C760DC0__address : _DEC_WS_25140A1E__addresses) +
			(sBad ? _DEC_WS_4605DD0F___ + CPeFormat::Dec( sBad ) + _DEC_WS_A2B4E04F__could_not_be_read : CSecureWString()) + _DEC_WS_0ED4E242__, sBad != 0 );
	}

	/**
	 * Fills the details of the current conversion.
	 **/
	void CPeAddressConverterPage::UpdateDetails() {
		if ( !m_ppgDetails ) { return; }
		if ( !m_bCur ) {
			m_ppgDetails->SetGroups( {} );
			return;
		}
		const CSecureWString swsDash = CPeFormat::Dash();
		const auto & vMap = m_amMap.SectionMap();
		CPePropertyGrid::MX_GROUP gWhere;
		gWhere.swsTitle = _DEC_WS_A7E8EB9D_Location;
		gWhere.vProperties.push_back( { _DEC_WS_08CEF440_Region, CSecureWString( A::RegionName( m_rCur.ui8Region ) ), false } );
		if ( m_rCur.sSection < vMap.size() ) {
			const auto & smS = vMap[m_rCur.sSection];
			gWhere.vProperties.push_back( { _DEC_WS_E2CE4373_Section, CSecureWString( smS.wsName ) + _DEC_WS_3836402A____ + CPeFormat::Dec( m_rCur.sSection + 1 ) + _DEC_WS_90B077E1__, false } );
			gWhere.vProperties.push_back( { _DEC_WS_8C07AA2A_Offset_in_section, CSecureWString( A::Hex( m_rCur.ui64SectionDelta, 1 ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( m_rCur.ui64SectionDelta ) + _DEC_WS_90B077E1__, true } );
			gWhere.vProperties.push_back( { _DEC_WS_04B15281_Raw_data, CSecureWString( m_amMap.Format( smS.ui64RawStart, A::MX_K_OFFSET ) ) + _DEC_WS_E96CCF45__ + CSecureWString( 1, wchar_t( 0x2013 ) ) + _DEC_WS_E96CCF45__ +
				CSecureWString( m_amMap.Format( smS.ui64RawStart + smS.ui64RawSize, A::MX_K_OFFSET ) ), true } );
			gWhere.vProperties.push_back( { _DEC_WS_F2669E2B_Virtual_range, CSecureWString( m_amMap.Format( smS.ui64VirtStart, A::MX_K_RVA ) ) + _DEC_WS_E96CCF45__ + CSecureWString( 1, wchar_t( 0x2013 ) ) + _DEC_WS_E96CCF45__ +
				CSecureWString( m_amMap.Format( smS.ui64VirtStart + smS.ui64VirtSize, A::MX_K_RVA ) ), true } );
		}
		if ( m_rCur.bField ) { gWhere.vProperties.push_back( { _DEC_WS_2A145A53_Header_field, CSecureWString( m_rCur.wsField ), false } ); }
		for ( const auto & aAlt : m_rCur.vAlternates ) {
			gWhere.vProperties.push_back( { _DEC_WS_E69314B9_Also_mapped_at, CSecureWString( m_amMap.Format( aAlt.ui64Rva, A::MX_K_RVA ) ) + _DEC_WS_E1E89EA7___ +
				(aAlt.sSection < vMap.size() ? CSecureWString( vMap[aAlt.sSection].wsName ) : CSecureWString( _DEC_WS_F7034F85_headers )) + _DEC_WS_90B077E1__, true } );
		}
		std::vector<CPePropertyGrid::MX_GROUP> vGroups = { gWhere };
		if ( m_rCur.vContext.size() ) {
			CPePropertyGrid::MX_GROUP gWhat;
			gWhat.swsTitle = _DEC_WS_713B9C89_What_is_here;
			for ( const auto & aF : m_rCur.vContext ) { gWhat.vProperties.push_back( { CSecureWString( aF.wsLabel ), CSecureWString( aF.wsValue ), false } ); }
			vGroups.push_back( gWhat );
		}
		m_ppgDetails->SetGroups( vGroups );
	}

	/**
	 * Fills the history table.
	 **/
	void CPeAddressConverterPage::FillHistory() {
		if ( !m_ptHistory ) { return; }
		const MX_COLORS & cColors = Colors();
		const CSecureWString swsDash = CPeFormat::Dash();
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vHistory.size() );
		for ( size_t I = 0; I < m_vHistory.size(); ++I ) {
			const MX_HISTORY & hE = m_vHistory[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			if ( !hE.bOk ) {
				rRow.vCells = { CSecureWString( hE.wsInput ), swsDash, swsDash, swsDash, swsDash, CSecureWString( hE.wsError ) };
				rRow.vSortKeys = { 0, 0, UINT64_MAX, UINT64_MAX, UINT64_MAX, 0 };
				rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, cColors.crBad };
			}
			else {
				const A::MX_RESULT & rR = hE.rResult;
				rRow.vCells = { CSecureWString( hE.wsInput ), CSecureWString( A::KindName( rR.ui8Kind ) ),
					rR.bOffset ? CSecureWString( m_amMap.Format( rR.ui64Offset, A::MX_K_OFFSET ) ) : swsDash,
					rR.bRva ? CSecureWString( m_amMap.Format( rR.ui64Rva, A::MX_K_RVA ) ) : swsDash,
					rR.bVa ? CSecureWString( m_amMap.Format( rR.ui64Va, A::MX_K_VA ) ) : swsDash,
					CSecureWString( ShortLocation( rR ) ) };
				rRow.vSortKeys = { 0, rR.ui8Kind, rR.bOffset ? rR.ui64Offset : UINT64_MAX, rR.bRva ? rR.ui64Rva : UINT64_MAX, rR.bVa ? rR.ui64Va : UINT64_MAX, 0 };
				rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, A::RegionMapped( rR.ui8Region ) ? CLR_INVALID : RegionColor( rR.ui8Region ) };
			}
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptHistory->SetRows( vRows );
		m_bUpdating = false;
		UpdateButtons();
	}

	/**
	 * Fills the section-map table.
	 **/
	void CPeAddressConverterPage::FillSections() {
		if ( !m_ptSections ) { return; }
		const auto & vMap = m_amMap.SectionMap();
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < vMap.size(); ++I ) {
			const auto & smS = vMap[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			std::wstring wsAccess;
			wsAccess += (smS.ui32Characteristics & 0x40000000) ? std::wstring( 1, L'R' ) : std::wstring( 1, L'-' );
			wsAccess += (smS.ui32Characteristics & 0x80000000) ? std::wstring( 1, L'W' ) : std::wstring( 1, L'-' );
			wsAccess += (smS.ui32Characteristics & 0x20000000) ? std::wstring( 1, L'X' ) : std::wstring( 1, L'-' );
			const bool bUp = smS.ui64VirtStart >= smS.ui64RawStart;
			const uint64_t ui64Delta = bUp ? smS.ui64VirtStart - smS.ui64RawStart : smS.ui64RawStart - smS.ui64VirtStart;
			const CSecureWString swsDelta = smS.ui64RawSize ? CSecureWString( bUp ? std::wstring( 1, L'+' ) : std::wstring( 1, wchar_t( 0x2212 ) ) ) + CSecureWString( A::Hex( ui64Delta, 1 ) ) : CPeFormat::Dash();
			rRow.vCells = { CSecureWString( smS.wsName.size() ? smS.wsName : std::wstring( _DEC_WS_B2C6BC54__unnamed_ ) ),
				smS.ui64RawSize ? CSecureWString( m_amMap.Format( smS.ui64RawStart, A::MX_K_OFFSET ) ) : CPeFormat::Dash(),
				smS.ui64RawSize ? CSecureWString( m_amMap.Format( smS.ui64RawStart + smS.ui64RawSize, A::MX_K_OFFSET ) ) : CPeFormat::Dash(),
				CSecureWString( m_amMap.Format( smS.ui64VirtStart, A::MX_K_RVA ) ),
				CSecureWString( m_amMap.Format( smS.ui64VirtStart + smS.ui64VirtSize, A::MX_K_RVA ) ),
				swsDelta, CSecureWString( wsAccess ) };
			rRow.vSortKeys = { I, smS.ui64RawStart, smS.ui64RawStart + smS.ui64RawSize, smS.ui64VirtStart, smS.ui64VirtStart + smS.ui64VirtSize, ui64Delta, smS.ui32Characteristics };
			vRows.push_back( rRow );
		}
		m_ptSections->SetRows( vRows );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeAddressConverterPage::UpdateButtons() {
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const bool bHex = m_bCur && m_rCur.bOffset && m_ppoPeObject && m_rCur.ui64Offset < m_ppoPeObject->FileSize();
		fEnable( m_pwButtons[0], bHex );
		fEnable( m_pwButtons[1], m_bCur && m_rCur.sSection != SIZE_MAX );
		fEnable( m_pwButtons[2], m_bCur && m_rCur.bField );
		fEnable( m_pwButtons[3], m_bCur );
		fEnable( m_pwConvert, m_bCur );
		fEnable( m_pwClear, m_vHistory.size() != 0 );
	}

	/**
	 * Sets the address box.
	 *
	 * \param _wsText The text.
	 **/
	void CPeAddressConverterPage::SetInputText( const std::wstring &_wsText ) {
		if ( !m_pwInput || !m_pwInput->Wnd() ) { return; }
		m_bUpdating = true;
		::SetWindowTextW( m_pwInput->Wnd(), _wsText.c_str() );
		m_bUpdating = false;
	}

	/**
	 * Opens the file offset of a conversion in Deus Hex Machina.
	 *
	 * \param _rRes The conversion.
	 **/
	void CPeAddressConverterPage::OpenInHex( const CPeAddressMap::MX_RESULT &_rRes ) {
		if ( !m_fOnAction || !_rRes.bOffset || !m_ppoPeObject || _rRes.ui64Offset >= m_ppoPeObject->FileSize() ) { return; }
		const uint64_t ui64Size = _rRes.bField ? std::max<uint64_t>( _rRes.ui32FieldSize, 1 ) : 1;
		m_fOnAction( MX_A_RANGE_IN_HEX, _rRes.bField ? _rRes.ui64FieldOffset : _rRes.ui64Offset, ui64Size );
	}

	/**
	 * Shows the section of a conversion on the Sections page.
	 *
	 * \param _rRes The conversion.
	 **/
	void CPeAddressConverterPage::GoToSection( const CPeAddressMap::MX_RESULT &_rRes ) {
		if ( !m_fOnAction || _rRes.sSection == SIZE_MAX ) { return; }
		m_fOnAction( MX_A_SECTION, _rRes.sSection, 0 );
	}

	/**
	 * Shows the history table's context menu.
	 *
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeAddressConverterPage::HistoryMenu( INT _iX, INT _iY ) {
		if ( !m_ptHistory ) { return false; }
		const uint32_t ui32Id = m_ptHistory->SelectedId();
		const bool bRow = ui32Id < m_vHistory.size();
		const std::vector<size_t> vSel = SelectedHistory();
		const MX_HISTORY hE = bRow ? m_vHistory[ui32Id] : MX_HISTORY();
		const A::MX_RESULT & rR = hE.rResult;
		const bool bOk = bRow && hE.bOk;
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		fItem( 1, _DEC_WS_736E03B8__Use_as_Input, bRow );
		fItem( 2, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bOk && rR.bOffset && m_ppoPeObject && rR.ui64Offset < m_ppoPeObject->FileSize() );
		fItem( 3, _DEC_WS_6820FB96_Go_to__Section, bOk && rR.sSection != SIZE_MAX );
		fSep();
		fItem( 4, _DEC_WS_12146221_Copy_File__Offset, bOk && rR.bOffset );
		fItem( 5, _DEC_WS_0E02BBB5_Copy__RVA, bOk && rR.bRva );
		fItem( 6, _DEC_WS_31E6B7AC_Copy__VA, bOk && rR.bVa );
		fItem( 7, _DEC_WS_3C94B025_Copy__Details, bOk );
		fItem( 8, _DEC_WS_C282575D__Copy_Selected_Rows, vSel.size() != 0 );
		fSep();
		fItem( 9, _DEC_WS_F1E48BC9_Re_move, vSel.size() != 0 );
		fItem( 10, _DEC_WS_9F4E54D4_C_lear_History, m_vHistory.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( m_ptHistory->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : {
				SetInputText( hE.wsInput );
				Reconvert();
				FocusInput();
				break;
			}
			case 2 : { OpenInHex( rR ); break; }
			case 3 : { GoToSection( rR ); break; }
			case 4 : { Copy( CSecureWString( m_amMap.Format( rR.ui64Offset, A::MX_K_OFFSET ) ), _DEC_WS_FB3D4CAD_file_offset ); break; }
			case 5 : { Copy( CSecureWString( m_amMap.Format( rR.ui64Rva, A::MX_K_RVA ) ), _DEC_WS_7D43A818_RVA ); break; }
			case 6 : { Copy( CSecureWString( m_amMap.Format( rR.ui64Va, A::MX_K_VA ) ), _DEC_WS_ACE3992B_VA ); break; }
			case 7 : { Copy( CSecureWString( m_amMap.ResultText( rR ) ), _DEC_WS_72260B8A_details ); break; }
			case 8 : { Copy( HistoryText( vSel ), _DEC_WS_38AA8EA7_selected_rows ); break; }
			case 9 : {
				std::set<size_t> sRemove( vSel.begin(), vSel.end() );
				std::vector<MX_HISTORY> vKeep;
				for ( size_t I = 0; I < m_vHistory.size(); ++I ) {
					if ( !sRemove.count( I ) ) { vKeep.push_back( m_vHistory[I] ); }
				}
				m_vHistory.swap( vKeep );
				FillHistory();
				Layout();
				break;
			}
			case 10 : {
				m_vHistory.clear();
				FillHistory();
				Layout();
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Gets the selected history entries.
	 *
	 * \return Returns the indices, in display order.
	 **/
	std::vector<size_t> CPeAddressConverterPage::SelectedHistory() const {
		std::vector<size_t> vRet;
		if ( !m_ptHistory ) { return vRet; }
		const std::vector<uint32_t> vSel = m_ptHistory->SelectedIds();
		const std::set<uint32_t> sSel( vSel.begin(), vSel.end() );
		for ( uint32_t ui32Id : m_ptHistory->RowIds() ) {
			if ( sSel.count( ui32Id ) && ui32Id < m_vHistory.size() ) { vRet.push_back( ui32Id ); }
		}
		return vRet;
	}

	/**
	 * Formats history entries as tab-separated text.
	 *
	 * \param _vEntries The entries.
	 * \return Returns the header line and one line per entry.
	 **/
	CSecureWString CPeAddressConverterPage::HistoryText( const std::vector<size_t> &_vEntries ) const {
		const CSecureWString swsTab( 1, L'\t' );
		CSecureWString swsNl;
		swsNl.push_back( L'\r' );
		swsNl.push_back( L'\n' );
		CSecureWString swsRet = _DEC_WS_19E91DD3_Input + swsTab + _DEC_WS_61B74C3D_As + swsTab + _DEC_WS_7A0DC64C_File_Offset + swsTab + _DEC_WS_7D43A818_RVA + swsTab + _DEC_WS_ACE3992B_VA + swsTab + _DEC_WS_A7E8EB9D_Location + swsNl;
		for ( size_t sE : _vEntries ) {
			if ( sE >= m_vHistory.size() ) { continue; }
			const MX_HISTORY & hE = m_vHistory[sE];
			const A::MX_RESULT & rR = hE.rResult;
			swsRet += CSecureWString( hE.wsInput ) + swsTab;
			if ( !hE.bOk ) {
				swsRet += swsTab + swsTab + swsTab + swsTab + CSecureWString( hE.wsError ) + swsNl;
				continue;
			}
			swsRet += CSecureWString( A::KindName( rR.ui8Kind ) ) + swsTab;
			swsRet += (rR.bOffset ? CSecureWString( m_amMap.Format( rR.ui64Offset, A::MX_K_OFFSET ) ) : CSecureWString()) + swsTab;
			swsRet += (rR.bRva ? CSecureWString( m_amMap.Format( rR.ui64Rva, A::MX_K_RVA ) ) : CSecureWString()) + swsTab;
			swsRet += (rR.bVa ? CSecureWString( m_amMap.Format( rR.ui64Va, A::MX_K_VA ) ) : CSecureWString()) + swsTab;
			swsRet += CSecureWString( ShortLocation( rR ) ) + swsNl;
		}
		return swsRet;
	}

	/**
	 * Gets the short location of a conversion.
	 *
	 * \param _rRes The conversion.
	 * \return Returns the section or region.
	 **/
	std::wstring CPeAddressConverterPage::ShortLocation( const CPeAddressMap::MX_RESULT &_rRes ) const {
		const auto & vMap = m_amMap.SectionMap();
		std::wstring wsRet;
		if ( _rRes.bField ) { wsRet = _rRes.wsField; }
		else if ( _rRes.sSection < vMap.size() ) {
			wsRet = (vMap[_rRes.sSection].wsName.size() ? vMap[_rRes.sSection].wsName : std::wstring( _DEC_WS_B2C6BC54__unnamed_ )) + _DEC_WS_8A124253____ + A::Hex( _rRes.ui64SectionDelta, 1 );
			for ( const auto & aF : _rRes.vContext ) {
				if ( aF.wsLabel != std::wstring( _DEC_WS_01C52E62_Access ) && aF.wsLabel != std::wstring( _DEC_WS_B438191E_Page ) ) {
					wsRet += _DEC_WS_43865999___ + aF.wsValue;
					break;
				}
			}
			if ( _rRes.ui8Region != A::MX_R_SECTION ) { wsRet += _DEC_WS_E1E89EA7___ + A::RegionName( _rRes.ui8Region ) + _DEC_WS_90B077E1__; }
		}
		else { wsRet = A::RegionName( _rRes.ui8Region ); }
		return wsRet;
	}

	/**
	 * Copies text to the clipboard and reports it.
	 *
	 * \param _swsText The text.
	 * \param _swsWhat What was copied.
	 **/
	void CPeAddressConverterPage::Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
		if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Sets the message shown under the history.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeAddressConverterPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		Layout();
	}

	/**
	 * Gets the color of a region.
	 *
	 * \param _ui8Region The region (CPeAddressMap::MX_REGION).
	 * \return Returns the color.
	 **/
	COLORREF CPeAddressConverterPage::RegionColor( uint8_t _ui8Region ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui8Region ) {
			case A::MX_R_HEADERS : {}				MX_FALLTHROUGH
			case A::MX_R_SECTION : { return cColors.crGood; }
			case A::MX_R_ZERO_FILL : {}				MX_FALLTHROUGH
			case A::MX_R_HEADER_PADDING : { return cColors.crAccent; }
			case A::MX_R_TRUNCATED : {}				MX_FALLTHROUGH
			case A::MX_R_OUTSIDE_IMAGE : {}			MX_FALLTHROUGH
			case A::MX_R_BELOW_BASE : {}			MX_FALLTHROUGH
			case A::MX_R_BEYOND_FILE : { return cColors.crBad; }
			default : { return cColors.crWarning; }
		}
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeAddressConverterPage::ContentWidth() const {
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
	int CPeAddressConverterPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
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
			{ _DEC_WS_45D66765_Image_base_, CSecureWString( m_amMap.Format( m_ppoPeObject->ImageBase(), A::MX_K_VA ) ) },
			{ _DEC_WS_A72A2F20_Size_of_image_, CSecureWString( A::Hex( m_ppoPeObject->SizeOfImage(), 1 ) ) },
			{ _DEC_WS_DBD3C124_Section_alignment_, CSecureWString( A::Hex( m_ppoPeObject->SectionAlignment(), 1 ) ) },
			{ _DEC_WS_2A08A6E3_File_alignment_, CSecureWString( A::Hex( m_ppoPeObject->FileAlignment(), 1 ) ) },
			{ _DEC_WS_A63472AE_File_size_, CPeFormat::Dec( m_ppoPeObject->FileSize() ) + _DEC_WS_C1D51046__bytes },
			{ _DEC_WS_4D08B468_ASLR_, (m_ppoPeObject->DllCharacteristics() & 0x0040) ? _DEC_WS_6D718AC6_yes__VAs_assume_the_preferred_base_ : _DEC_WS_67AA281F_no },
		};
		int iX = iMargin;
		for ( auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_BOLD );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_BOLD, cColors.crText, uiLine );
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
	int CPeAddressConverterPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeAddressConverterPage::ControlText( const CWidget * _pwControl ) {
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
	 * Handles keys typed in the address box.
	 *
	 * \param _hWnd The address box.
	 * \param _uMsg The message.
	 * \param _wParam The first parameter.
	 * \param _lParam The second parameter.
	 * \param _uIdSubclass The subclass ID.
	 * \param _dwRefData The page.
	 * \return Returns the result of the message.
	 **/
	LRESULT CALLBACK CPeAddressConverterPage::InputProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR /*_uIdSubclass*/, DWORD_PTR _dwRefData ) {
		CPeAddressConverterPage * pacpThis = reinterpret_cast<CPeAddressConverterPage *>(_dwRefData);
		switch ( _uMsg ) {
			case WM_KEYDOWN : {
				if ( _wParam == VK_RETURN && pacpThis && pacpThis->m_pwConvert && pacpThis->m_pwConvert->Wnd() ) {
					::PostMessageW( pacpThis->Wnd(), WM_COMMAND, MAKEWPARAM( MX_CI_CONVERT, BN_CLICKED ), reinterpret_cast<LPARAM>(pacpThis->m_pwConvert->Wnd()) );
					return 0;
				}
				break;
			}
			case WM_CHAR : {
				if ( _wParam == L'\r' ) { return 0; }
				break;
			}
			case WM_NCDESTROY : {
				::RemoveWindowSubclass( _hWnd, InputProc, g_uiptrInputSubclass );
				break;
			}
		}
		return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
	}

	/**
	 * Draws the control.
	 **/
	void CPeAddressConverterPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_D8124FEC_Address_Converter;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = _DEC_WS_7DA1C37A_File_offset + CPeFormat::Dot() + _DEC_WS_7D43A818_RVA + CPeFormat::Dot() + _DEC_WS_ACE3992B_VA;
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		auto fCard = [&]( const LSW_RECT &_rCard ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rInputCard );
		fCard( m_rResultCard );
		fCard( m_rHistoryCard );
		fCard( m_rSectionCard );
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const MX_TILE & tTile = m_vTiles[I];
			LSW_RECT rTile( tTile.rRect.left, fY( tTile.rRect.top ), tTile.rRect.right, fY( tTile.rRect.bottom ) );
			if ( rTile.bottom < _rClient.top || rTile.top > _rClient.bottom ) { continue; }
			bool bValid = false;
			uint64_t ui64Value = 0;
			if ( m_bCur ) {
				switch ( tTile.ui8Kind ) {
					case A::MX_K_OFFSET : {
						bValid = m_rCur.bOffset;
						ui64Value = m_rCur.ui64Offset;
						break;
					}
					case A::MX_K_RVA : {
						bValid = m_rCur.bRva;
						ui64Value = m_rCur.ui64Rva;
						break;
					}
					default : {
						bValid = m_rCur.bVa;
						ui64Value = m_rCur.ui64Va;
					}
				}
			}
			const bool bInput = m_bCur && m_rCur.ui8Kind == tTile.ui8Kind;
			const COLORREF crEdge = bInput ? cColors.crAccent : cColors.crBorder;
			FillRoundRect( _hDc, rTile, Scale( 6 ), (I == m_sHoverTile && bValid) ? cColors.crHover : cColors.crCard, crEdge, true );
			const CSecureWString swsName = CSecureWString( A::KindName( tTile.ui8Kind ) ) + (bInput ? _DEC_WS_58C13AA7____input_ : CSecureWString());
			LSW_RECT rName( rTile.left + Scale( 12 ), rTile.top + Scale( 6 ), rTile.right - Scale( 10 ), rTile.top + Scale( 6 ) + iSmallH + Scale( 2 ) );
			Text( _hDc, swsName.c_str(), rName, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
			const CSecureWString swsValue = bValid ? CSecureWString( m_amMap.Format( ui64Value, tTile.ui8Kind ) ) : CPeFormat::Dash();
			LSW_RECT rValue( rTile.left + Scale( 12 ), rName.bottom + Scale( 2 ), rTile.right - Scale( 10 ), rTile.bottom - Scale( 6 ) );
			Text( _hDc, swsValue.c_str(), rValue, MX_F_TITLE, bValid ? cColors.crText : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		if ( m_rChip.right > m_rChip.left && m_bCur ) {
			LSW_RECT rChip( m_rChip.left, fY( m_rChip.top ), m_rChip.right, fY( m_rChip.bottom ) );
			const COLORREF crRegion = RegionColor( m_rCur.ui8Region );
			FillRoundRect( _hDc, rChip, Scale( 4 ), Blend( crRegion, cColors.crBack, 0.85 ), crRegion, true );
			const CSecureWString swsRegion = CSecureWString( A::RegionName( m_rCur.ui8Region ) );
			Text( _hDc, swsRegion.c_str(), rChip, MX_F_BOLD, crRegion, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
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
	CWidget::LSW_HANDLED CPeAddressConverterPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeAddressConverterPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			switch ( _wId ) {
				case MX_CI_MODE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Sel = fSel( m_pwMode, 3, 0 );
						const uint8_t ui8Modes[4] = { A::MX_K_AUTO, A::MX_K_OFFSET, A::MX_K_RVA, A::MX_K_VA };
						m_ui8Mode = ui8Modes[ui32Sel];
						Reconvert();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_BASE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_bHex = fSel( m_pwBase, 1, 0 ) == 0;
						Reconvert();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_INPUT : {
					if ( _wCtrlCode == EN_CHANGE ) { Reconvert(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_CONVERT : {
					AddToHistory();
					return LSW_H_HANDLED;
				}
				case MX_CI_PASTE : {
					ConvertClipboard();
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_HEX : {
					if ( m_bCur ) { OpenInHex( m_rCur ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SECTION : {
					if ( m_bCur ) { GoToSection( m_rCur ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_STRUCTURE : {
					if ( m_bCur && m_rCur.bField && m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, m_rCur.ui64FieldOffset, m_rCur.ui32FieldSize ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY : {
					if ( m_bCur ) { Copy( CSecureWString( m_amMap.ResultText( m_rCur ) ), _DEC_WS_BD912744_conversion ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_CLEAR : {
					m_vHistory.clear();
					m_swsMessage.clear();
					FillHistory();
					Layout();
					return LSW_H_HANDLED;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeAddressConverterPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		try {
			const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
			for ( const auto & aTile : m_vTiles ) {
				const LSW_RECT & rR = aTile.rRect;
				if ( iX < rR.left || iX >= rR.right || iY < rR.top || iY >= rR.bottom || !m_bCur ) { continue; }
				switch ( aTile.ui8Kind ) {
					case A::MX_K_OFFSET : {
						if ( m_rCur.bOffset ) { Copy( CSecureWString( m_amMap.Format( m_rCur.ui64Offset, A::MX_K_OFFSET ) ), _DEC_WS_FB3D4CAD_file_offset ); }
						break;
					}
					case A::MX_K_RVA : {
						if ( m_rCur.bRva ) { Copy( CSecureWString( m_amMap.Format( m_rCur.ui64Rva, A::MX_K_RVA ) ), _DEC_WS_7D43A818_RVA ); }
						break;
					}
					default : {
						if ( m_rCur.bVa ) { Copy( CSecureWString( m_amMap.Format( m_rCur.ui64Va, A::MX_K_VA ) ), _DEC_WS_ACE3992B_VA ); }
					}
				}
				return LSW_H_HANDLED;
			}
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeAddressConverterPage::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
		size_t sTile = SIZE_MAX;
		for ( size_t I = 0; I < m_vTiles.size(); ++I ) {
			const LSW_RECT & rR = m_vTiles[I].rRect;
			if ( iX >= rR.left && iX < rR.right && iY >= rR.top && iY < rR.bottom ) { sTile = I; }
		}
		if ( sTile != SIZE_MAX && m_bCur ) { ::SetCursor( ::LoadCursorW( NULL, IDC_HAND ) ); }
		if ( sTile != m_sHoverTile ) {
			m_sHoverTile = sTile;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeAddressConverterPage::MouseLeave() {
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
	CWidget::LSW_HANDLED CPeAddressConverterPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
