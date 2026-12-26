#include "MXPeCoffPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		typedef CPeCoff													C;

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
			while ( sStart < sEnd && (_wsText[sStart] == L' ' || _wsText[sStart] == L'\t') ) { ++sStart; }
			while ( sEnd > sStart && (_wsText[sEnd-1] == L' ' || _wsText[sEnd-1] == L'\t') ) { --sEnd; }
			return _wsText.substr( sStart, sEnd - sStart );
		}

		CSecureWString													RawHex( const uint8_t * _pui8Data, size_t _sLen ) {
			CSecureWString swsRet;
			for ( size_t I = 0; I < _sLen; ++I ) {
				const uint8_t ui8Hi = uint8_t( _pui8Data[I] >> 4 ), ui8Lo = uint8_t( _pui8Data[I] & 0xF );
				if ( I ) { swsRet.push_back( L' ' ); }
				swsRet.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'A' + (ui8Hi - 10) ) );
				swsRet.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'A' + (ui8Lo - 10) ) );
			}
			return swsRet;
		}

	}	// namespace

	// == Functions.
	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeCoffPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_cCoff.Load( (*m_ppoPeObject) );
			m_sSel = SIZE_MAX;
			if ( !m_ptsTabs && !CreateChildren() ) { return false; }
			FillAll();
			if ( m_ptsTabs ) {
				m_ptsTabs->SetTabs( { _DEC_WS_4D75A45D_File_Header, _DEC_WS_2D8092A4_Symbols__ + CPeFormat::Dec( m_cCoff.Symbols().size() ) + _DEC_WS_90B077E1__,
					_DEC_WS_753374E3_String_Table__ + CPeFormat::Dec( m_cCoff.Strings().size() ) + _DEC_WS_90B077E1__, _DEC_WS_EDAFF5C1_Section_Names,
					_DEC_WS_AB53236D_Relocations_ + CSecureWString( 1, L'&' ) + _DEC_WS_A719E1DE__Line_Numbers, _DEC_WS_63F8F044_Findings__ + CPeFormat::Dec( m_cCoff.Findings().size() ) + _DEC_WS_90B077E1__ } );
				m_ptsTabs->SetSelected( m_cCoff.Symbols().size() ? MX_T_SYMBOLS : MX_T_HEADER, false );
			}
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns the tab and the selection.
	 **/
	CSecureWString CPeCoffPage::StatusText() const {
		const auto & vSyms = m_cCoff.Symbols();
		CSecureWString swsRet = m_cCoff.HasSymbolTable() ? CPeFormat::Dec( vSyms.size() ) + _DEC_WS_3BF27899__COFF_symbols : CSecureWString( _DEC_WS_E881C3C8_No_COFF_symbol_table );
		if ( m_ptsTabs && m_ptsTabs->Selected() == MX_T_SYMBOLS && m_sSel < vSyms.size() ) {
			const C::MX_SYMBOL & sSym = vSyms[m_sSel];
			swsRet += CPeFormat::Dot() + _DEC_WS_70659EFF__ + CPeFormat::Dec( sSym.ui32Index ) + _DEC_WS_E96CCF45__ + DisplayName( sSym.sName, m_bDemangle );
			if ( sSym.bRva ) { swsRet += _DEC_WS_3BDE511A__at_RVA_ + Hex8( sSym.ui32Rva ); }
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the header, flags, symbols, strings, section names, relocations, and findings.
	 **/
	CSecureWString CPeCoffPage::ToText() const {
		CSecureWString swsNl;
		swsNl.push_back( L'\r' );
		swsNl.push_back( L'\n' );
		CSecureWString swsRet;
		if ( m_ppgHeader ) { swsRet += m_ppgHeader->ToText() + swsNl; }
		const std::pair<CSecureWString, CPeTable *> pTables[] = {
			{ _DEC_WS_F8F28FC8_Characteristics, m_ptFlags }, { _DEC_WS_103E7419_Symbols, m_ptSymbols }, { _DEC_WS_C060B037_String_table, m_ptStrings }, { _DEC_WS_2C6EDAC5_Section_names, m_ptNames },
			{ _DEC_WS_A88A45C6_Section_relocation_and_line_number_fields, m_ptRelocSummary }, { _DEC_WS_384BEBE1_Relocations_and_line_numbers, m_ptRelocs }, { _DEC_WS_2D6521D7_Findings, m_ptFindings },
		};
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
	bool CPeCoffPage::CreateChildren() {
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

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			}
			catch ( ... ) {}
		} );
		m_ppgHeader = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_HEADER ), this );
		m_ptFlags = fTable( MX_CI_FLAGS, { fCol( _DEC_WS_71C644A4_Flag, 270, true, false, true ), fCol( _DEC_WS_6F08E577_Bit, 70, true, false, false ), fCol( _DEC_WS_DE59633C_Set, 50, false, false, false ),
			fCol( _DEC_WS_F08CC99E_Meaning, 400, false, true, true ) }, _DEC_WS_A2865B82_No_flags_ );
		m_pwKind = fNative( LSW_LT_COMBOBOX, MX_CI_KIND, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwFind = fNative( LSW_LT_EDIT, MX_CI_FIND, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwDemangle = fNative( LSW_LT_CHECK, MX_CI_DEMANGLE, BS_AUTOCHECKBOX, 0 );
		m_ptSymbols = fTable( MX_CI_SYMBOLS, { fCol( _DEC_WS_41B24805_Index, 70, true, false, false ), fCol( _DEC_WS_FE11D138_Name, 300, false, true, true ), fCol( _DEC_WS_DCB67730_Value, 100, true, false, false ),
			fCol( _DEC_WS_E2CE4373_Section, 110, false, false, true ), fCol( _DEC_WS_2CECF817_Type, 90, false, false, true ), fCol( _DEC_WS_2C8A369B_Class, 120, false, false, true ), fCol( _DEC_WS_828F4A58_Aux, 45, true, false, false ),
			fCol( _DEC_WS_7D43A818_RVA, 100, true, false, false ), fCol( _DEC_WS_9BF613E7_Kind, 120, false, false, true ) }, _DEC_WS_47167418_No_symbols_match_ );
		m_ppgSymbol = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_SYMBOL ), this );
		{
			const CSecureWString swsTexts[5] = { _DEC_WS_8ACE6895_Open_Record_in_Hex, _DEC_WS_16C8DE24_Open_Address_in_Hex, _DEC_WS_31E7CDF5_Convert_Address, _DEC_WS_E97C3813_Go_to_Section, _DEC_WS_CCC670AF_Go_to_Referenced_Symbol };
			const WORD wIds[5] = { MX_CI_RECORD_HEX, MX_CI_ADDRESS_HEX, MX_CI_CONVERT, MX_CI_SECTION, MX_CI_REFERENCE };
			for ( size_t I = 0; I < 5; ++I ) {
				m_pwSymButtons[I] = fButton( wIds[I], swsTexts[I] );
				if ( !m_pwSymButtons[I] ) { return false; }
			}
		}
		m_ptStrings = fTable( MX_CI_STRINGS, { fCol( _DEC_WS_5EA6CFE6_Offset, 100, true, false, false ), fCol( _DEC_WS_06D19B84_Length, 70, true, false, false ), fCol( _DEC_WS_9912B79F_String, 360, false, true, true ),
			fCol( _DEC_WS_577A5C97_Used_By, 260, false, false, true ) }, _DEC_WS_8A0E83F4_The_image_has_no_string_table_ );
		m_ptNames = fTable( MX_CI_NAMES, { fCol( _DEC_WS_E2CE4373_Section, 70, true, false, false ), fCol( _DEC_WS_E13B84DD_Name_Field, 120, true, false, true ), fCol( _DEC_WS_15685126_Resolved_Name, 220, false, true, true ),
			fCol( _DEC_WS_7992C773_String_Offset, 110, true, false, false ), fCol( _DEC_WS_7CAC602A_Status, 220, false, false, true ) }, _DEC_WS_50E2019C_The_image_has_no_sections_ );
		m_ptRelocSummary = fTable( MX_CI_RELOC_SUMMARY, { fCol( _DEC_WS_E2CE4373_Section, 140, false, false, true ), fCol( _DEC_WS_DB18CB2C_PointerToRelocations, 150, true, false, false ),
			fCol( _DEC_WS_308C6EB5_NumberOfRelocations, 150, true, false, false ), fCol( _DEC_WS_2A137B15_PointerToLinenumbers, 150, true, false, false ), fCol( _DEC_WS_C187DE8C_NumberOfLinenumbers, 150, true, true, false ) },
			_DEC_WS_50E2019C_The_image_has_no_sections_ );
		m_ptRelocs = fTable( MX_CI_RELOCS, { fCol( _DEC_WS_E2CE4373_Section, 120, false, false, true ), fCol( _DEC_WS_9C989AA7_Record, 90, false, false, true ), fCol( _DEC_WS_7A0DC64C_File_Offset, 100, true, false, false ),
			fCol( _DEC_WS_C2F3561D_Address, 100, true, false, false ), fCol( _DEC_WS_E0FF3704_Symbol___Line, 260, false, true, true ), fCol( _DEC_WS_2CECF817_Type, 220, true, false, true ) },
			_DEC_WS_CE05D2D7_No_section_has_COFF_relocations_or_line_numbers__as_expected_for_an_image_ );
		m_ptFindings = fTable( MX_CI_FINDINGS, { fCol( _DEC_WS_0F16B33D_Severity, 90, false, false, false ), fCol( _DEC_WS_68A42AAA_Finding, 520, false, true, true ), fCol( _DEC_WS_7A0DC64C_File_Offset, 100, true, false, false ) },
			_DEC_WS_5C4095B6_No_findings_ );
		if ( !m_ppgHeader || !m_ptFlags || !m_pwKind || !m_pwFind || !m_pwDemangle || !m_ptSymbols || !m_ppgSymbol || !m_ptStrings || !m_ptNames || !m_ptRelocSummary || !m_ptRelocs || !m_ptFindings ) { return false; }
		{
			std::vector<CSecureWString> vKinds = { _DEC_WS_C1060363_All_kinds };
			for ( uint8_t I = 0; I < C::MX_SK_TOTAL; ++I ) { vKinds.push_back( CSecureWString( C::SymbolKindName( I ) ) ); }
			for ( const auto & aK : vKinds ) { ::SendMessageW( m_pwKind->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aK.c_str()) ); }
			::SendMessageW( m_pwKind->Wnd(), CB_SETCURSEL, 0, 0 );
		}
		::SendMessageW( m_pwFind->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_2F4E52E5_Find_a_symbol__index__or_address ).c_str()) );
		::SetWindowTextW( m_pwDemangle->Wnd(), CSecureWString( _DEC_WS_50FF0B3F_Demangle_C___names ).c_str() );
		::SendMessageW( m_pwDemangle->Wnd(), BM_SETCHECK, m_bDemangle ? BST_CHECKED : BST_UNCHECKED, 0 );

		m_ptSymbols->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				SelectSymbol( size_t( _ui32Id ), false );
			}
			catch ( ... ) {}
		} );
		m_ptSymbols->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				const auto & vSyms = m_cCoff.Symbols();
				if ( _ui32Id >= vSyms.size() ) { return; }
				if ( vSyms[_ui32Id].bFileOffset ) { OpenHex( vSyms[_ui32Id].ui64FileOffset, 1 ); }
				else { OpenHex( vSyms[_ui32Id].ui64Offset, 18 * (1 + uint64_t( vSyms[_ui32Id].vAux.size() )) ); }
			}
			catch ( ... ) {}
		} );
		m_ptStrings->SetOnActivate( [this]( uint32_t _ui32Id ) {
			const auto & vStrs = m_cCoff.Strings();
			if ( _ui32Id < vStrs.size() ) { OpenHex( m_cCoff.StringTableOffset() + vStrs[_ui32Id].ui32Offset, vStrs[_ui32Id].sText.size() + 1 ); }
		} );
		m_ptNames->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( m_fOnAction && m_ppoPeObject && _ui32Id < m_ppoPeObject->Sections().size() ) { m_fOnAction( MX_A_SECTION, _ui32Id, 0 ); }
		} );
		m_ptRelocSummary->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( m_fOnAction && m_ppoPeObject && _ui32Id < m_ppoPeObject->Sections().size() ) { m_fOnAction( MX_A_SECTION, _ui32Id, 0 ); }
		} );
		m_ptRelocs->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id & 0x80000000 ) {
				const size_t sLine = size_t( _ui32Id & 0x7FFFFFFF );
				if ( sLine < m_cCoff.Lines().size() ) { OpenHex( m_cCoff.Lines()[sLine].ui64Offset, 6 ); }
			}
			else if ( _ui32Id < m_cCoff.Relocations().size() ) { OpenHex( m_cCoff.Relocations()[_ui32Id].ui64Offset, 10 ); }
		} );
		m_ptFindings->SetOnActivate( [this]( uint32_t _ui32Id ) {
			const auto & vF = m_cCoff.Findings();
			if ( _ui32Id < vF.size() && vF[_ui32Id].bOffset ) { OpenHex( vF[_ui32Id].ui64Offset, std::max<uint64_t>( vF[_ui32Id].ui64Length, 1 ) ); }
		} );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeCoffPage::Layout() {
		if ( !m_ptsTabs || !m_ptFindings || !m_pwSymButtons[4] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		m_vLabels.clear();
		HDC hDc = ::GetDC( Wnd() );
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		const int iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const size_t sTab = m_ptsTabs->Selected();
		HDWP hDwp = ::BeginDeferWindowPos( 24 );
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
		const int iCardTop = iY;
		iY += iPad;
		fPlace( m_ptsTabs, iLeft, iY, iInner, CPeTabStrip::PreferredHeight() );
		iY += CPeTabStrip::PreferredHeight() + Scale( 12 );
		CWidget * pwAll[] = { m_ppgHeader, m_ptFlags, m_pwKind, m_pwFind, m_pwDemangle, m_ptSymbols, m_ppgSymbol, m_pwSymButtons[0], m_pwSymButtons[1], m_pwSymButtons[2],
			m_pwSymButtons[3], m_pwSymButtons[4], m_ptStrings, m_ptNames, m_ptRelocSummary, m_ptRelocs, m_ptFindings };
		std::vector<CWidget *> vShown;
		auto fUse = [&]( CWidget * _pwControl ) { vShown.push_back( _pwControl ); };
		switch ( sTab ) {
			case MX_T_HEADER : {
				fUse( m_ppgHeader );
				fUse( m_ptFlags );
				const int iGridH = std::max( m_ppgHeader->PreferredHeight( iInner ), Scale( 24 ) );
				fPlace( m_ppgHeader, iLeft, iY, iInner, iGridH );
				iY += iGridH + Scale( 14 );
				fLabel( iLeft, iY, iInner, FontHeight( MX_F_BOLD ) + Scale( 2 ), _DEC_WS_F8F28FC8_Characteristics, MX_F_BOLD, cColors.crText, 0 );
				iY += FontHeight( MX_F_BOLD ) + Scale( 8 );
				const int iTableH = CPeTable::HeightForRows( 16 );
				fPlace( m_ptFlags, iLeft, iY, iInner, iTableH );
				iY += iTableH;
				break;
			}
			case MX_T_SYMBOLS : {
				fUse( m_pwKind );
				fUse( m_pwFind );
				fUse( m_pwDemangle );
				fUse( m_ptSymbols );
				int iX = iLeft;
				fPlace( m_pwKind, iX, iY, Scale( 170 ), Scale( 300 ) );
				iX += Scale( 178 );
				const int iCheckW = Scale( 170 );
				const int iFindW = std::max( iRight - iX - iCheckW - Scale( 8 ), Scale( 120 ) );
				fPlace( m_pwFind, iX, iY, iFindW, iCtrlH );
				fPlace( m_pwDemangle, iX + iFindW + Scale( 10 ), iY, iCheckW, iCtrlH );
				iY += iCtrlH + Scale( 8 );
				if ( !m_cCoff.HasSymbolTable() ) {
					fNote( iLeft, iY, iInner, _DEC_WS_515854F3_The_image_has_no_COFF_symbol_table___Microsoft_linkers_never_write_one_for_images__GCC_and_MinGW_write_one_unless_the_image_is_stripped___s__, cColors.crSubtle );
				}
				else {
					fNote( iLeft, iY, iInner, _DEC_WS_A1372B95_Showing_ + CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_cCoff.Symbols().size() ) + _DEC_WS_E5AF6F0F__symbols__ +
						CPeFormat::Dec( m_cCoff.RecordsRead() ) + _DEC_WS_8A68CB66__records_including_auxiliary_records____Double_click_a_symbol_to_open_its_address_in_Deus_Hex_Machina_, cColors.crSubtle );
				}
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptSymbols->RowCount(), 6, 18 ) );
				fPlace( m_ptSymbols, iLeft, iY, iInner, iTableH );
				iY += iTableH + Scale( 12 );
				if ( m_sSel < m_cCoff.Symbols().size() ) {
					fUse( m_ppgSymbol );
					const int iGridH = std::max( m_ppgSymbol->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgSymbol, iLeft, iY, iInner, iGridH );
					iY += iGridH + Scale( 10 );
					int iBX = iLeft;
					for ( size_t I = 0; I < 5; ++I ) {
						fUse( m_pwSymButtons[I] );
						const int iW = ButtonWidth( m_pwSymButtons[I] );
						if ( iBX > iLeft && iBX + iW > iRight ) {
							iBX = iLeft;
							iY += iButtonH + Scale( 8 );
						}
						fPlace( m_pwSymButtons[I], iBX, iY, iW, iButtonH );
						iBX += iW + Scale( 8 );
					}
					iY += iButtonH;
				}
				break;
			}
			case MX_T_STRINGS : {
				fUse( m_ptStrings );
				if ( m_cCoff.StringTableOffset() ) {
					fNote( iLeft, iY, iInner, _DEC_WS_6522E5D2_String_table_at_file_offset_ + Hex8( m_cCoff.StringTableOffset() ) + _DEC_WS_D53C393E___declared_size_ + CPeFormat::Dec( m_cCoff.StringTableSize() ) +
						_DEC_WS_5361AD73__bytes___It_holds_symbol_names_longer_than_8_characters_and_long_section_names___n__, cColors.crSubtle );
				}
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptStrings->RowCount(), 4, 24 ) );
				fPlace( m_ptStrings, iLeft, iY, iInner, iTableH );
				iY += iTableH;
				break;
			}
			case MX_T_SECTION_NAMES : {
				fUse( m_ptNames );
				fNote( iLeft, iY, iInner, _DEC_WS_BDE307B8_Section_names_longer_than_8_characters_are_stored_as__n__where_n_is_a_decimal_offset_into_the_string_table___The_Windows_loader_ignores_section_names_, cColors.crSubtle );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptNames->RowCount(), 2, 24 ) );
				fPlace( m_ptNames, iLeft, iY, iInner, iTableH );
				iY += iTableH;
				break;
			}
			case MX_T_RELOCATIONS : {
				fUse( m_ptRelocSummary );
				fUse( m_ptRelocs );
				fNote( iLeft, iY, iInner, _DEC_WS_59275E44_COFF_relocations_and_line_numbers_belong_in_object_files___In_images_these_fields_should_be_0__the_loader_uses_base_relocations_instead_, cColors.crSubtle );
				const int iSumH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRelocSummary->RowCount(), 2, 12 ) );
				fPlace( m_ptRelocSummary, iLeft, iY, iInner, iSumH );
				iY += iSumH + Scale( 12 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRelocs->RowCount(), 3, 20 ) );
				fPlace( m_ptRelocs, iLeft, iY, iInner, iTableH );
				iY += iTableH;
				break;
			}
			default : {
				fUse( m_ptFindings );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptFindings->RowCount(), 3, 20 ) );
				fPlace( m_ptFindings, iLeft, iY, iInner, iTableH );
				iY += iTableH;
			}
		}
		for ( CWidget * pwC : pwAll ) { fShow( pwC, std::find( vShown.begin(), vShown.end(), pwC ) != vShown.end() ); }
		m_rCard = LSW_RECT( iMargin, iCardTop, iMargin + iWidth, iY + iPad );
		iY = m_rCard.bottom + iMargin;
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills every tab.
	 **/
	void CPeCoffPage::FillAll() {
		const MX_COLORS & cColors = Colors();
		const CPeObject & poPe = (*m_ppoPeObject);
		const MX_COFF_HEADER & chHdr = poPe.CoffHeader();
		const uint64_t ui64Coff = poPe.CoffHeaderOffset();
		const CSecureWString swsDash = CPeFormat::Dash();
		{
			CPePropertyGrid::MX_GROUP gHdr;
			gHdr.swsTitle = _DEC_WS_944E2AB0_IMAGE_FILE_HEADER;
			gHdr.vProperties.push_back( { _DEC_WS_2C7983E2_Signature, _DEC_WS_27C899E8_PE_signature_at_file_offset_ + Hex8( ui64Coff ), true } );
			gHdr.vProperties.push_back( { _DEC_WS_DAB8E618_Machine, CPeFormat::Hex( chHdr.Machine, 4 ) + _DEC_WS_EF331695___ + CPeFormat::MachineName( chHdr.Machine ), true } );
			gHdr.vProperties.push_back( { _DEC_WS_63A115CA_NumberOfSections, CPeFormat::Dec( chHdr.NumberOfSections ), true } );
			gHdr.vProperties.push_back( { _DEC_WS_52BE8619_TimeDateStamp, Hex8( chHdr.TimeDateStamp ) + _DEC_WS_EF331695___ + (chHdr.TimeDateStamp ? CPeFormat::DateText( chHdr.TimeDateStamp ) : CSecureWString( _DEC_WS_08BAF864__not_set_ )), true } );
			gHdr.vProperties.push_back( { _DEC_WS_1A0B4ED9_PointerToSymbolTable, Hex8( chHdr.PointerToSymbolTable ), true } );
			gHdr.vProperties.push_back( { _DEC_WS_5AE35422_NumberOfSymbols, CPeFormat::Dec( chHdr.NumberOfSymbols ) + (chHdr.NumberOfSymbols ? _DEC_WS_9DA53A07__records : CSecureWString()), true } );
			gHdr.vProperties.push_back( { _DEC_WS_C171929F_SizeOfOptionalHeader, CPeFormat::Dec( chHdr.SizeOfOptionalHeader ) + _DEC_WS_C1D51046__bytes, true } );
			gHdr.vProperties.push_back( { _DEC_WS_F8F28FC8_Characteristics, CPeFormat::Hex( chHdr.Characteristics, 4 ), true } );
			gHdr.swsNote = _DEC_WS_1A4E8749_Machine_is_at_file_offset_ + Hex8( ui64Coff + 4 ) + _DEC_WS_D7DC6E61___the_header_is_20_bytes_after_the_4_byte_PE_signature_;
			CPePropertyGrid::MX_GROUP gSym;
			gSym.swsTitle = _DEC_WS_7A4EDFAB_Symbol_and_string_tables;
			gSym.vProperties.push_back( { _DEC_WS_91A9EDEC_Symbol_table, m_cCoff.HasSymbolTable() ? CSecureWString( _DEC_WS_3201978B_Present ) : CSecureWString( _DEC_WS_0DB4A9F2_Absent ), false } );
			if ( m_cCoff.HasSymbolTable() ) {
				gSym.vProperties.push_back( { _DEC_WS_57F4F98B_Records_read, CPeFormat::Dec( m_cCoff.RecordsRead() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_cCoff.DeclaredSymbols() ), true } );
				gSym.vProperties.push_back( { _DEC_WS_103E7419_Symbols, CPeFormat::Dec( m_cCoff.Symbols().size() ), true } );
				gSym.vProperties.push_back( { _DEC_WS_C15DAFAF_Functions, CPeFormat::Dec( m_cCoff.KindCount( C::MX_SK_FUNCTION ) ), true } );
				gSym.vProperties.push_back( { _DEC_WS_7D78FF8A_Source_files, CPeFormat::Dec( m_cCoff.KindCount( C::MX_SK_FILE ) ), true } );
				gSym.vProperties.push_back( { _DEC_WS_C060B037_String_table, m_cCoff.StringTableOffset() ? CSecureWString( Hex8( m_cCoff.StringTableOffset() ) + _DEC_WS_43865999___ + CPeFormat::Dec( m_cCoff.StringTableSize() ) + _DEC_WS_C1D51046__bytes ) : swsDash, true } );
			}
			m_ppgHeader->SetGroups( { gHdr, gSym } );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto vFlags = C::Flags();
			for ( size_t I = 0; I < vFlags.size(); ++I ) {
				const bool bSet = (chHdr.Characteristics & vFlags[I].ui16Bit) != 0;
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { CSecureWString( vFlags[I].wsName ), CPeFormat::Hex( vFlags[I].ui16Bit, 4 ), bSet ? CSecureWString( 1, wchar_t( 0x2713 ) ) : CSecureWString(), CSecureWString( vFlags[I].wsMeaning ) };
				rRow.vSortKeys = { I, vFlags[I].ui16Bit, bSet ? 1ULL : 0ULL, 0 };
				const COLORREF crRow = bSet ? ((vFlags[I].bDeprecated) ? cColors.crWarning : cColors.crText) : cColors.crSubtle;
				rRow.vColors = { crRow, crRow, bSet ? cColors.crGood : crRow, crRow };
				vRows.push_back( rRow );
			}
			m_ptFlags->SetRows( vRows );
		}
		FillSymbols();
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vStrs = m_cCoff.Strings();
			const size_t sCap = std::min<size_t>( vStrs.size(), 200000 );
			for ( size_t I = 0; I < sCap; ++I ) {
				const C::MX_STRING & sStr = vStrs[I];
				CSecureWString swsUsers;
				for ( size_t sSect : sStr.vSections ) { swsUsers += (swsUsers.size() ? _DEC_WS_43865999___ : CSecureWString()) + _DEC_WS_D9F443D6_section_ + CPeFormat::Dec( sSect + 1 ); }
				for ( size_t U = 0; U < sStr.vSymbols.size() && U < 4; ++U ) { swsUsers += (swsUsers.size() ? _DEC_WS_43865999___ : CSecureWString()) + _DEC_WS_70659EFF__ + CPeFormat::Dec( sStr.vSymbols[U] ); }
				if ( sStr.vSymbols.size() > 4 ) { swsUsers += _DEC_WS_43865999___ + CSecureWString( 1, wchar_t( 0x2026 ) ); }
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { Hex8( sStr.ui32Offset ), CPeFormat::Dec( sStr.sText.size() ), CSecureWString( C::Wide( sStr.sText ) ) + (sStr.bTerminated ? CSecureWString() : _DEC_WS_EAC48B44____not_terminated_),
					swsUsers.size() ? swsUsers : swsDash };
				rRow.vSortKeys = { sStr.ui32Offset, sStr.sText.size(), 0, sStr.vSymbols.size() + sStr.vSections.size() };
				if ( swsUsers.empty() ) { rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, cColors.crSubtle }; }
				vRows.push_back( rRow );
			}
			m_ptStrings->SetRows( vRows );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vNames = m_cCoff.SectionNames();
			for ( size_t I = 0; I < vNames.size(); ++I ) {
				const C::MX_SECTION_NAME & snN = vNames[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				CSecureWString swsStatus = !snN.bLong ? CSecureWString( _DEC_WS_0A3BC45D_Short_name ) : (snN.bValid ? CSecureWString( _DEC_WS_6798D772_Resolved_from_the_string_table ) : CSecureWString( _DEC_WS_A2994045_Cannot_be_resolved ));
				rRow.vCells = { CPeFormat::Dec( I + 1 ), CSecureWString( C::Wide( snN.sRaw ) ), CSecureWString( C::Wide( snN.sResolved ) ), snN.bLong ? Hex8( snN.ui32StringOffset ) : swsDash, swsStatus };
				rRow.vSortKeys = { I, 0, 0, snN.bLong ? snN.ui32StringOffset : 0ULL, snN.bLong ? (snN.bValid ? 1ULL : 2ULL) : 0ULL };
				if ( snN.bLong && !snN.bValid ) { rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, cColors.crWarning }; }
				vRows.push_back( rRow );
			}
			m_ptNames->SetRows( vRows );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vSects = poPe.Sections();
			for ( size_t I = 0; I < vSects.size(); ++I ) {
				const auto & aS = vSects[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { SectionLabel( I ), Hex8( aS.PointerToRelocations ), CPeFormat::Dec( aS.NumberOfRelocations ), Hex8( aS.PointerToLinenumbers ), CPeFormat::Dec( aS.NumberOfLinenumbers ) };
				rRow.vSortKeys = { I, aS.PointerToRelocations, aS.NumberOfRelocations, aS.PointerToLinenumbers, aS.NumberOfLinenumbers };
				if ( aS.PointerToRelocations || aS.NumberOfRelocations || aS.PointerToLinenumbers || aS.NumberOfLinenumbers ) {
					rRow.vColors = { cColors.crWarning, cColors.crWarning, cColors.crWarning, cColors.crWarning, cColors.crWarning };
				}
				vRows.push_back( rRow );
			}
			m_ptRelocSummary->SetRows( vRows );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vRel = m_cCoff.Relocations();
			for ( size_t I = 0; I < vRel.size(); ++I ) {
				const C::MX_RELOCATION & rR = vRel[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { SectionLabel( rR.sSection ), _DEC_WS_7323AC4A_Relocation, Hex8( rR.ui64Offset ), Hex8( rR.ui32VirtualAddress ), SymbolNameAt( rR.ui32SymbolIndex ),
					CSecureWString( C::RelocationTypeName( chHdr.Machine, rR.ui16Type ) ) };
				rRow.vSortKeys = { rR.sSection, 0, rR.ui64Offset, rR.ui32VirtualAddress, rR.ui32SymbolIndex, rR.ui16Type };
				vRows.push_back( rRow );
			}
			const auto & vLines = m_cCoff.Lines();
			for ( size_t I = 0; I < vLines.size() && I < 0x7FFFFFFF; ++I ) {
				const C::MX_LINE & lL = vLines[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I ) | 0x80000000;
				rRow.vCells = { SectionLabel( lL.sSection ), _DEC_WS_7E6266FC_Line_number, Hex8( lL.ui64Offset ), lL.ui16Line ? Hex8( lL.ui32Address ) : swsDash,
					lL.ui16Line ? _DEC_WS_7CA2A3DC_Line_ + CPeFormat::Dec( lL.ui16Line ) : _DEC_WS_333FAFE1_Function_ + SymbolNameAt( lL.ui32Address ), swsDash };
				rRow.vSortKeys = { lL.sSection, 1, lL.ui64Offset, lL.ui32Address, lL.ui16Line, 0 };
				vRows.push_back( rRow );
			}
			m_ptRelocs->SetRows( vRows );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vF = m_cCoff.Findings();
			for ( size_t I = 0; I < vF.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				const uint8_t ui8S = vF[I].ui8Severity;
				rRow.vCells = { ui8S == C::MX_SV_ERROR ? CSecureWString( _DEC_WS_9C1C9375_Error ) : (ui8S == C::MX_SV_WARNING ? CSecureWString( _DEC_WS_8FF3A55A_Warning ) : CSecureWString( _DEC_WS_AFE59754_Information )),
					CSecureWString( vF[I].wsText ), vF[I].bOffset ? Hex8( vF[I].ui64Offset ) : swsDash };
				rRow.vSortKeys = { ui8S, 0, vF[I].bOffset ? vF[I].ui64Offset : UINT64_MAX };
				const COLORREF crS = ui8S == C::MX_SV_ERROR ? cColors.crBad : (ui8S == C::MX_SV_WARNING ? cColors.crWarning : cColors.crAccent);
				rRow.vColors = { crS };
				rRow.vIcons = { ui8S == C::MX_SV_ERROR ? wchar_t( 0xEA39 ) : (ui8S == C::MX_SV_WARNING ? wchar_t( 0xE7BA ) : wchar_t( 0xE946 )) };
				vRows.push_back( rRow );
			}
			m_ptFindings->SetRows( vRows );
		}
		UpdateSymbol();
		UpdateButtons();
	}

	/**
	 * Applies the filters and fills the symbols table.
	 **/
	void CPeCoffPage::FillSymbols() {
		if ( !m_ptSymbols ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vSyms = m_cCoff.Symbols();
		const CSecureWString swsDash = CPeFormat::Dash();
		m_vShown.clear();
		uint64_t ui64FindNum = 0;
		bool bFindNum = false;
		if ( m_wsFind.size() ) {
			std::wstring wsNum = m_wsFind;
			if ( wsNum.size() > 2 && wsNum[0] == L'0' && wsNum[1] == L'x' ) { wsNum = wsNum.substr( 2 ); }
			bFindNum = wsNum.size() && wsNum.size() <= 16;
			for ( wchar_t wcC : wsNum ) {
				const bool bHex = (wcC >= L'0' && wcC <= L'9') || (wcC >= L'a' && wcC <= L'f');
				if ( !bHex ) {
					bFindNum = false;
					break;
				}
				ui64FindNum = ui64FindNum * 16 + uint64_t( wcC <= L'9' ? wcC - L'0' : wcC - L'a' + 10 );
			}
		}
		const size_t sCap = 300000;
		for ( size_t I = 0; I < vSyms.size() && m_vShown.size() < sCap; ++I ) {
			const C::MX_SYMBOL & sSym = vSyms[I];
			if ( m_ui32Kind < C::MX_SK_TOTAL && sSym.ui8Kind != m_ui32Kind ) { continue; }
			if ( m_wsFind.size() ) {
				bool bMatch = Lower( C::Wide( sSym.sName ) ).find( m_wsFind ) != std::wstring::npos;
				if ( !bMatch && m_bDemangle && sSym.sName.size() > 2 ) { bMatch = Lower( DisplayName( sSym.sName, true ) ).find( m_wsFind ) != std::wstring::npos; }
				if ( !bMatch && m_wsFind[0] == L'#' ) { bMatch = std::to_wstring( sSym.ui32Index ) == m_wsFind.substr( 1 ); }
				if ( !bMatch && bFindNum ) { bMatch = (sSym.bRva && sSym.ui32Rva == ui64FindNum) || sSym.ui32Value == ui64FindNum; }
				if ( !bMatch ) { continue; }
			}
			m_vShown.push_back( I );
		}
		const bool bDemangle = m_bDemangle && m_vShown.size() <= 20000;
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			const C::MX_SYMBOL & sSym = vSyms[sIdx];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			const CSecureWString swsSect = (sSym.i16Section > 0) ? CPeFormat::Dec( uint64_t( sSym.i16Section ) ) + _DEC_WS_E96CCF45__ + SectionLabel( size_t( sSym.i16Section - 1 ) ) : CSecureWString( C::SectionNumberName( sSym.i16Section ) );
			rRow.vCells = { CPeFormat::Dec( sSym.ui32Index ), sSym.bNameValid ? DisplayName( sSym.sName, bDemangle ) : CSecureWString( _DEC_WS_74F424F0__invalid_name_offset_ ), Hex8( sSym.ui32Value ), swsSect,
				CSecureWString( C::TypeName( sSym.ui16Type ) ), CSecureWString( C::StorageClassName( sSym.ui8Class ) ), CPeFormat::Dec( sSym.ui8NumAux ), sSym.bRva ? Hex8( sSym.ui32Rva ) : swsDash,
				CSecureWString( C::SymbolKindName( sSym.ui8Kind ) ) };
			rRow.vSortKeys = { sSym.ui32Index, 0, sSym.ui32Value, uint64_t( int64_t( sSym.i16Section ) + 3 ), sSym.ui16Type, sSym.ui8Class, sSym.ui8NumAux, sSym.bRva ? sSym.ui32Rva : UINT64_MAX, 0 };
			if ( !sSym.bNameValid ) { rRow.vColors = { CLR_INVALID, cColors.crWarning }; }
			else if ( sSym.ui8Kind == C::MX_SK_FILE || sSym.ui8Kind == C::MX_SK_SECTION ) { rRow.vColors = { CLR_INVALID, cColors.crAccent }; }
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptSymbols->SetRows( vRows );
		if ( m_sSel < vSyms.size() && std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) != m_vShown.end() ) { m_ptSymbols->SetSelectedId( uint32_t( m_sSel ), false ); }
		m_bUpdating = false;
	}

	/**
	 * Fills the details of the selected symbol.
	 **/
	void CPeCoffPage::UpdateSymbol() {
		if ( !m_ppgSymbol ) { return; }
		const auto & vSyms = m_cCoff.Symbols();
		if ( m_sSel >= vSyms.size() ) {
			m_ppgSymbol->SetGroups( {} );
			return;
		}
		const C::MX_SYMBOL & sSym = vSyms[m_sSel];
		const CSecureWString swsDash = CPeFormat::Dash();
		CPePropertyGrid::MX_GROUP gSym;
		gSym.swsTitle = _DEC_WS_858806DC_Symbol__ + CPeFormat::Dec( sSym.ui32Index );
		gSym.vProperties.push_back( { _DEC_WS_FE11D138_Name, sSym.bNameValid ? CSecureWString( C::Wide( sSym.sName ) ) : CSecureWString( _DEC_WS_B93916D6__invalid_string_table_offset_ ), true } );
		const CSecureWString swsDem = DisplayName( sSym.sName, true );
		if ( sSym.bNameValid && swsDem != CSecureWString( C::Wide( sSym.sName ) ) ) { gSym.vProperties.push_back( { _DEC_WS_47DE17D1_Demangled, swsDem, false } ); }
		if ( sSym.bLongName ) { gSym.vProperties.push_back( { _DEC_WS_C54EC32B_Name_source, _DEC_WS_2042875F_String_table_offset_ + Hex8( sSym.ui32StringOffset ), true } ); }
		gSym.vProperties.push_back( { _DEC_WS_DCB67730_Value, Hex8( sSym.ui32Value ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( sSym.ui32Value ) + _DEC_WS_90B077E1__, true } );
		gSym.vProperties.push_back( { _DEC_WS_3F2DDA6F_SectionNumber, sSym.i16Section > 0 ? CPeFormat::Dec( uint64_t( sSym.i16Section ) ) + _DEC_WS_E1E89EA7___ + SectionLabel( size_t( sSym.i16Section - 1 ) ) + _DEC_WS_90B077E1__ :
			CSecureWString( C::SectionNumberName( sSym.i16Section ) ), true } );
		gSym.vProperties.push_back( { _DEC_WS_2CECF817_Type, CPeFormat::Hex( sSym.ui16Type, 4 ) + _DEC_WS_EF331695___ + CSecureWString( C::TypeName( sSym.ui16Type ) ), true } );
		gSym.vProperties.push_back( { _DEC_WS_60B3566D_StorageClass, CSecureWString( C::StorageClassName( sSym.ui8Class ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( sSym.ui8Class ) + _DEC_WS_90B077E1__, true } );
		gSym.vProperties.push_back( { _DEC_WS_9BF613E7_Kind, CSecureWString( C::SymbolKindName( sSym.ui8Kind ) ), false } );
		if ( sSym.bRva ) {
			gSym.vProperties.push_back( { _DEC_WS_7D43A818_RVA, Hex8( sSym.ui32Rva ), true } );
			if ( m_ppoPeObject ) { gSym.vProperties.push_back( { _DEC_WS_ACE3992B_VA, CPeFormat::Hex( m_ppoPeObject->ImageBase() + sSym.ui32Rva, m_ppoPeObject->Is64() ? 16 : 8 ), true } ); }
			gSym.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, sSym.bFileOffset ? Hex8( sSym.ui64FileOffset ) : CSecureWString( _DEC_WS_90B716F6_Not_backed_by_file_data ), true } );
		}
		if ( sSym.ui8Kind == C::MX_SK_FILE && sSym.ui32Value ) { gSym.vProperties.push_back( { _DEC_WS_0DCCD19D_Next_file_symbol, _DEC_WS_70659EFF__ + CPeFormat::Dec( sSym.ui32Value ), true } ); }
		gSym.vProperties.push_back( { _DEC_WS_9C989AA7_Record, Hex8( sSym.ui64Offset ) + _DEC_WS_43865999___ + CPeFormat::Dec( 18 * (1 + uint64_t( sSym.vAux.size() )) ) + _DEC_WS_C1D51046__bytes, true } );
		std::vector<CPePropertyGrid::MX_GROUP> vGroups = { gSym };
		for ( size_t A = 0; A < sSym.vAux.size() && A < 8; ++A ) {
			const C::MX_AUX & aAux = sSym.vAux[A];
			CPePropertyGrid::MX_GROUP gAux;
			gAux.swsTitle = _DEC_WS_49DFEE88_Auxiliary_record_ + CPeFormat::Dec( A + 1 ) + CPeFormat::Dot() + CSecureWString( C::AuxKindName( aAux.ui8Kind ) );
			switch ( aAux.ui8Kind ) {
				case C::MX_AK_FUNCTION : {
					gAux.vProperties.push_back( { _DEC_WS_0BEEE5FE_TagIndex, aAux.ui32TagIndex ? _DEC_WS_70659EFF__ + CPeFormat::Dec( aAux.ui32TagIndex ) + _DEC_WS_E96CCF45__ + SymbolNameAt( aAux.ui32TagIndex ) : CSecureWString( _DEC_WS_F4DBDF21_0 ), true } );
					gAux.vProperties.push_back( { _DEC_WS_31875000_TotalSize, Hex8( aAux.ui32TotalSize ), true } );
					gAux.vProperties.push_back( { _DEC_WS_733AF1AE_PointerToLinenumber, Hex8( aAux.ui32PointerToLinenumber ), true } );
					gAux.vProperties.push_back( { _DEC_WS_ED13FC4C_PointerToNextFunction, aAux.ui32PointerToNextFunction ? _DEC_WS_70659EFF__ + CPeFormat::Dec( aAux.ui32PointerToNextFunction ) + _DEC_WS_E96CCF45__ + SymbolNameAt( aAux.ui32PointerToNextFunction ) : CSecureWString( _DEC_WS_F4DBDF21_0 ), true } );
					break;
				}
				case C::MX_AK_BF_EF : {
					gAux.vProperties.push_back( { _DEC_WS_AC71D79B_Linenumber, CPeFormat::Dec( aAux.ui16Linenumber ), true } );
					gAux.vProperties.push_back( { _DEC_WS_ED13FC4C_PointerToNextFunction, aAux.ui32PointerToNextFunction ? _DEC_WS_70659EFF__ + CPeFormat::Dec( aAux.ui32PointerToNextFunction ) : CSecureWString( _DEC_WS_F4DBDF21_0 ), true } );
					break;
				}
				case C::MX_AK_WEAK : {
					gAux.vProperties.push_back( { _DEC_WS_0BEEE5FE_TagIndex, _DEC_WS_70659EFF__ + CPeFormat::Dec( aAux.ui32TagIndex ) + _DEC_WS_E96CCF45__ + SymbolNameAt( aAux.ui32TagIndex ), true } );
					gAux.vProperties.push_back( { _DEC_WS_F8F28FC8_Characteristics, CSecureWString( C::WeakSearchName( aAux.ui32Characteristics ) ), true } );
					break;
				}
				case C::MX_AK_FILE : {
					gAux.vProperties.push_back( { _DEC_WS_2EACE3D5_File_name, CSecureWString( C::Wide( sSym.sName ) ), true } );
					break;
				}
				case C::MX_AK_SECTION : {
					gAux.vProperties.push_back( { _DEC_WS_06D19B84_Length, Hex8( aAux.ui32Length ), true } );
					gAux.vProperties.push_back( { _DEC_WS_308C6EB5_NumberOfRelocations, CPeFormat::Dec( aAux.ui16NumberOfRelocations ), true } );
					gAux.vProperties.push_back( { _DEC_WS_C187DE8C_NumberOfLinenumbers, CPeFormat::Dec( aAux.ui16NumberOfLinenumbers ), true } );
					gAux.vProperties.push_back( { _DEC_WS_1F54FB2C_CheckSum, Hex8( aAux.ui32CheckSum ), true } );
					gAux.vProperties.push_back( { _DEC_WS_913C1A62_Number, aAux.ui16Number ? CPeFormat::Dec( aAux.ui16Number ) + _DEC_WS_E1E89EA7___ + SectionLabel( size_t( aAux.ui16Number - 1 ) ) + _DEC_WS_90B077E1__ : CSecureWString( _DEC_WS_F4DBDF21_0 ), true } );
					gAux.vProperties.push_back( { _DEC_WS_14548E74_Selection, CSecureWString( C::SelectionName( aAux.ui8Selection ) ), true } );
					break;
				}
				case C::MX_AK_CLR : {
					gAux.vProperties.push_back( { _DEC_WS_D2128E92_SymbolTableIndex, _DEC_WS_70659EFF__ + CPeFormat::Dec( aAux.ui32ClrIndex ) + _DEC_WS_E96CCF45__ + SymbolNameAt( aAux.ui32ClrIndex ), true } );
					break;
				}
				default : {}
			}
			gAux.vProperties.push_back( { _DEC_WS_70586CCA_Bytes, RawHex( aAux.ui8Raw, 18 ), true } );
			vGroups.push_back( gAux );
		}
		m_ppgSymbol->SetGroups( vGroups );
	}

	/**
	 * Selects a symbol.
	 *
	 * \param _sSymbol The position in Symbols(), or SIZE_MAX.
	 * \param _bShow If true, the filters are cleared when the symbol is hidden, and the Symbols tab is shown.
	 **/
	void CPeCoffPage::SelectSymbol( size_t _sSymbol, bool _bShow ) {
		m_sSel = _sSymbol < m_cCoff.Symbols().size() ? _sSymbol : SIZE_MAX;
		if ( _bShow && m_sSel != SIZE_MAX ) {
			if ( std::find( m_vShown.begin(), m_vShown.end(), m_sSel ) == m_vShown.end() ) {
				m_ui32Kind = C::MX_SK_TOTAL;
				m_wsFind.clear();
				m_bUpdating = true;
				if ( m_pwKind ) { ::SendMessageW( m_pwKind->Wnd(), CB_SETCURSEL, 0, 0 ); }
				if ( m_pwFind ) { ::SetWindowTextW( m_pwFind->Wnd(), std::wstring().c_str() ); }
				m_bUpdating = false;
				FillSymbols();
			}
			if ( m_ptsTabs && m_ptsTabs->Selected() != MX_T_SYMBOLS ) { m_ptsTabs->SetSelected( MX_T_SYMBOLS, false ); }
			if ( m_ptSymbols ) {
				m_bUpdating = true;
				m_ptSymbols->SetSelectedId( uint32_t( m_sSel ), false );
				m_bUpdating = false;
			}
		}
		UpdateSymbol();
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the symbol table index a symbol refers to.
	 *
	 * \param _sSymbol The position in Symbols().
	 * \return Returns the index, or UINT32_MAX.
	 **/
	uint32_t CPeCoffPage::Reference( size_t _sSymbol ) const {
		const auto & vSyms = m_cCoff.Symbols();
		if ( _sSymbol >= vSyms.size() ) { return UINT32_MAX; }
		const C::MX_SYMBOL & sSym = vSyms[_sSymbol];
		if ( sSym.ui8Kind == C::MX_SK_FILE && sSym.ui32Value ) { return sSym.ui32Value; }
		for ( const auto & aAux : sSym.vAux ) {
			if ( (aAux.ui8Kind == C::MX_AK_FUNCTION || aAux.ui8Kind == C::MX_AK_WEAK) && aAux.ui32TagIndex ) { return aAux.ui32TagIndex; }
			if ( (aAux.ui8Kind == C::MX_AK_FUNCTION || aAux.ui8Kind == C::MX_AK_BF_EF) && aAux.ui32PointerToNextFunction ) { return aAux.ui32PointerToNextFunction; }
			if ( aAux.ui8Kind == C::MX_AK_CLR && aAux.ui32ClrIndex ) { return aAux.ui32ClrIndex; }
		}
		return UINT32_MAX;
	}

	/**
	 * Gets the displayed name of a symbol.
	 *
	 * \param _sName The name.
	 * \param _bDemangle True to demangle C++ names.
	 * \return Returns the name.
	 **/
	CSecureWString CPeCoffPage::DisplayName( const std::string &_sName, bool _bDemangle ) {
		if ( _bDemangle && _sName.size() > 2 && _sName.size() < 4096 ) {
			try {
				std::string sDem;
				const std::string sTry = (_sName.size() > 3 && _sName[0] == '_' && _sName[1] == '_' && _sName[2] == 'Z') ? _sName.substr( 1 ) : _sName;
				if ( CDemangler::IsMangled( sTry ) && CDemangler::Demangle( sTry, sDem ) && sDem.size() ) { return CSecureWString( C::Wide( sDem ) ); }
			}
			catch ( ... ) {}
		}
		return CSecureWString( C::Wide( _sName ) );
	}

	/**
	 * Gets a symbol name by table index.
	 *
	 * \param _ui32Index The index.
	 * \return Returns the name, or the index.
	 **/
	CSecureWString CPeCoffPage::SymbolNameAt( uint32_t _ui32Index ) const {
		const size_t sPos = m_cCoff.FindByIndex( _ui32Index );
		if ( sPos == SIZE_MAX ) { return _DEC_WS_70659EFF__ + CPeFormat::Dec( _ui32Index ) + _DEC_WS_74F773F4___no_such_symbol_; }
		const C::MX_SYMBOL & sSym = m_cCoff.Symbols()[sPos];
		if ( sSym.ui32Index != _ui32Index ) { return _DEC_WS_70659EFF__ + CPeFormat::Dec( _ui32Index ) + _DEC_WS_EAB57DF5___an_auxiliary_record_of__ + CPeFormat::Dec( sSym.ui32Index ) + _DEC_WS_90B077E1__; }
		return DisplayName( sSym.sName, m_bDemangle );
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section (0-based).
	 * \return Returns the resolved name.
	 **/
	CSecureWString CPeCoffPage::SectionLabel( size_t _sSection ) const {
		const auto & vNames = m_cCoff.SectionNames();
		if ( _sSection >= vNames.size() ) { return _DEC_WS_3467FDF8__no_such_section_; }
		return CSecureWString( C::Wide( vNames[_sSection].sResolved ) );
	}

	/**
	 * Selects bytes in Deus Hex Machina.
	 *
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The number of bytes.
	 **/
	void CPeCoffPage::OpenHex( uint64_t _ui64Offset, uint64_t _ui64Size ) {
		if ( !m_fOnAction || !m_ppoPeObject || _ui64Offset >= m_ppoPeObject->FileSize() ) { return; }
		m_fOnAction( MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( std::min<uint64_t>( _ui64Size, m_ppoPeObject->FileSize() - _ui64Offset ), 1 ) );
	}

	/**
	 * Shows a context menu for a table.
	 *
	 * \param _ptTable The table.
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeCoffPage::TableMenu( CPeTable * _ptTable, INT _iX, INT _iY ) {
		if ( !_ptTable ) { return false; }
		const bool bSymbols = _ptTable == m_ptSymbols;
		const auto & vSyms = m_cCoff.Symbols();
		const uint32_t ui32Id = _ptTable->SelectedId();
		const bool bSym = bSymbols && ui32Id < vSyms.size();
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		if ( bSymbols ) {
			fItem( 1, _DEC_WS_56054F7E_Copy__Name, bSym );
			fItem( 2, _DEC_WS_84846299_Copy__Demangled_Name, bSym );
			fItem( 3, _DEC_WS_0E02BBB5_Copy__RVA, bSym && vSyms[ui32Id].bRva );
			fSep();
			fItem( 4, _DEC_WS_0BC57B3C_Open__Record_in_Deus_Hex_Machina, bSym );
			fItem( 5, _DEC_WS_97494F7C_Open__Address_in_Deus_Hex_Machina, bSym && vSyms[ui32Id].bFileOffset );
			fItem( 6, _DEC_WS_BA88F385_Con_vert_Address, bSym && vSyms[ui32Id].bRva );
			fItem( 7, _DEC_WS_6820FB96_Go_to__Section, bSym && vSyms[ui32Id].i16Section > 0 && m_ppoPeObject && size_t( vSyms[ui32Id].i16Section ) <= m_ppoPeObject->Sections().size() );
			fItem( 8, _DEC_WS_BD5E5C22_Go_to_Re_ferenced_Symbol, bSym && Reference( ui32Id ) != UINT32_MAX && m_cCoff.FindByIndex( Reference( ui32Id ) ) != SIZE_MAX );
			fSep();
		}
		fItem( 9, _DEC_WS_C282575D__Copy_Selected_Rows, _ptTable->SelectedIds().size() != 0 );
		fItem( 10, _DEC_WS_A8FF5079_Copy__Table, _ptTable->RowCount() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( _ptTable->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), CSecureWString( C::Wide( vSyms[ui32Id].sName ) ) ); break; }
			case 2 : { CopyText( Wnd(), DisplayName( vSyms[ui32Id].sName, true ) ); break; }
			case 3 : { CopyText( Wnd(), Hex8( vSyms[ui32Id].ui32Rva ) ); break; }
			case 4 : { OpenHex( vSyms[ui32Id].ui64Offset, 18 * (1 + uint64_t( vSyms[ui32Id].vAux.size() )) ); break; }
			case 5 : { OpenHex( vSyms[ui32Id].ui64FileOffset, 1 ); break; }
			case 6 : {
				if ( m_fOnAction ) { m_fOnAction( MX_A_ADDRESS, vSyms[ui32Id].ui32Rva, 0 ); }
				break;
			}
			case 7 : {
				if ( m_fOnAction ) { m_fOnAction( MX_A_SECTION, uint64_t( vSyms[ui32Id].i16Section - 1 ), 0 ); }
				break;
			}
			case 8 : { SelectSymbol( m_cCoff.FindByIndex( Reference( ui32Id ) ), true ); break; }
			case 9 : { CopyText( Wnd(), _ptTable->SelectedText() ); break; }
			case 10 : { CopyText( Wnd(), _ptTable->ToText() ); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Enables the symbol buttons.
	 **/
	void CPeCoffPage::UpdateButtons() {
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const auto & vSyms = m_cCoff.Symbols();
		const bool bSel = m_sSel < vSyms.size();
		fEnable( m_pwSymButtons[0], bSel );
		fEnable( m_pwSymButtons[1], bSel && vSyms[m_sSel].bFileOffset );
		fEnable( m_pwSymButtons[2], bSel && vSyms[m_sSel].bRva );
		fEnable( m_pwSymButtons[3], bSel && vSyms[m_sSel].i16Section > 0 && m_ppoPeObject && size_t( vSyms[m_sSel].i16Section ) <= m_ppoPeObject->Sections().size() );
		fEnable( m_pwSymButtons[4], bSel && Reference( m_sSel ) != UINT32_MAX && m_cCoff.FindByIndex( Reference( m_sSel ) ) != SIZE_MAX );
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeCoffPage::ContentWidth() const {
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
	int CPeCoffPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( !m_ppoPeObject ) { return iY; }
		const MX_COFF_HEADER & chHdr = m_ppoPeObject->CoffHeader();
		size_t sErrors = 0, sWarnings = 0;
		for ( const auto & aF : m_cCoff.Findings() ) {
			sErrors += aF.ui8Severity == C::MX_SV_ERROR ? 1 : 0;
			sWarnings += aF.ui8Severity == C::MX_SV_WARNING ? 1 : 0;
		}
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
			COLORREF													crColor;
		};
		const std::vector<MX_PART> vParts = {
			{ _DEC_WS_07B8168F_Machine_, CPeFormat::MachineName( chHdr.Machine ), cColors.crText },
			{ _DEC_WS_680039A9_Sections_, CPeFormat::Dec( chHdr.NumberOfSections ), cColors.crText },
			{ _DEC_WS_7075A08B_Symbols_, m_cCoff.HasSymbolTable() ? CPeFormat::Dec( m_cCoff.Symbols().size() ) : CSecureWString( _DEC_WS_7F9000CF_none ), cColors.crText },
			{ _DEC_WS_201BC890_Strings_, CPeFormat::Dec( m_cCoff.Strings().size() ), cColors.crText },
			{ _DEC_WS_81498E32_Characteristics_, CPeFormat::Hex( chHdr.Characteristics, 4 ), cColors.crText },
			{ _DEC_WS_0C941469_Findings_, CPeFormat::Dec( sErrors ) + _DEC_WS_4F5240FE__errors__ + CPeFormat::Dec( sWarnings ) + _DEC_WS_6893AF76__warnings, sErrors ? cColors.crBad : (sWarnings ? cColors.crWarning : cColors.crText) },
		};
		int iX = iMargin;
		for ( const auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_BOLD );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_BOLD, aPart.crColor, uiLine );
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
	int CPeCoffPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeCoffPage::ControlText( const CWidget * _pwControl ) {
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
	void CPeCoffPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_CE45EA99_COFF_Inspector;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = m_cCoff.HasSymbolTable() ? _DEC_WS_E8615B23_COFF_symbol_table_present : _DEC_WS_E881C3C8_No_COFF_symbol_table;
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		if ( m_rCard.right > m_rCard.left ) {
			LSW_RECT rCard( m_rCard.left, fY( m_rCard.top ), m_rCard.right, fY( m_rCard.bottom ) );
			if ( !(rCard.bottom < _rClient.top || rCard.top > _rClient.bottom) ) { FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true ); }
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
	CWidget::LSW_HANDLED CPeCoffPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeCoffPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			const auto & vSyms = m_cCoff.Symbols();
			const bool bSel = m_sSel < vSyms.size();
			switch ( _wId ) {
				case MX_CI_KIND : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwKind->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Kind = (lrSel > 0 && lrSel <= LRESULT( C::MX_SK_TOTAL )) ? uint32_t( lrSel - 1 ) : uint32_t( C::MX_SK_TOTAL );
						FillSymbols();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsFind = Lower( Trimmed( ControlText( m_pwFind ) ) );
						FillSymbols();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DEMANGLE : {
					m_bDemangle = ::SendMessageW( m_pwDemangle->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
					FillSymbols();
					UpdateSymbol();
					Layout();
					return LSW_H_HANDLED;
				}
				case MX_CI_RECORD_HEX : {
					if ( bSel ) { OpenHex( vSyms[m_sSel].ui64Offset, 18 * (1 + uint64_t( vSyms[m_sSel].vAux.size() )) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESS_HEX : {
					if ( bSel && vSyms[m_sSel].bFileOffset ) { OpenHex( vSyms[m_sSel].ui64FileOffset, 1 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_CONVERT : {
					if ( bSel && vSyms[m_sSel].bRva && m_fOnAction ) { m_fOnAction( MX_A_ADDRESS, vSyms[m_sSel].ui32Rva, 0 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SECTION : {
					if ( bSel && vSyms[m_sSel].i16Section > 0 && m_fOnAction ) { m_fOnAction( MX_A_SECTION, uint64_t( vSyms[m_sSel].i16Section - 1 ), 0 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_REFERENCE : {
					if ( bSel ) {
						const uint32_t ui32Ref = Reference( m_sSel );
						if ( ui32Ref != UINT32_MAX ) { SelectSymbol( m_cCoff.FindByIndex( ui32Ref ), true ); }
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeCoffPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
