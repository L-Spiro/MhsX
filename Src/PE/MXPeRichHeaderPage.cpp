#include "MXPeRichHeaderPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXHashes.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeRichHeader											R;

		constexpr uint32_t												GROUP_FLAG = 0x80000000;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													EnDash() { return CSecureWString( 1, wchar_t( 0x2013 ) ); }

		CSecureWString													Times() { return CSecureWString( 1, wchar_t( 0x00D7 ) ); }

		CSecureWString													Quoted( const std::wstring &_wsText ) { return CSecureWString( 1, wchar_t( 0x201C ) ) + CSecureWString( _wsText ) + CSecureWString( 1, wchar_t( 0x201D ) ); }

		CSecureWString													Bytes( uint64_t _ui64Value ) { return CPeFormat::Dec( _ui64Value ) + _DEC_WS_4C8F16E1__B; }

		CSecureWString													Hex8( uint64_t _ui64Value ) { return CPeFormat::Hex( _ui64Value, 8 ); }

		CSecureWString													Percent( uint64_t _ui64Part, uint64_t _ui64Total ) {
			if ( !_ui64Total ) { return CPeFormat::Dash(); }
			return CPeFormat::Fixed( double( _ui64Part ) * 100.0 / double( _ui64Total ), 1 ) + _DEC_WS_99063BCA__;
		}

		CSecureWString													YesNo( bool _bValue ) { return _bValue ? _DEC_WS_4DAA7349_Yes : _DEC_WS_F22E0CBD_No; }

		CSecureWString													HexDigest( const uint8_t * _pui8Digest, size_t _sSize ) {
			CSecureWString swsRet;
			for ( size_t I = 0; I < _sSize; ++I ) {
				const uint8_t ui8B = _pui8Digest[I];
				swsRet.push_back( wchar_t( (ui8B >> 4) < 10 ? L'0' + (ui8B >> 4) : L'a' + (ui8B >> 4) - 10 ) );
				swsRet.push_back( wchar_t( (ui8B & 0xF) < 10 ? L'0' + (ui8B & 0xF) : L'a' + (ui8B & 0xF) - 10 ) );
			}
			return swsRet;
		}

		std::wstring													Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		std::vector<uint8_t>											Utf8( const std::wstring &_wsText, bool _bBom ) {
			std::vector<uint8_t> vRet;
			if ( _bBom ) { vRet = { 0xEF, 0xBB, 0xBF }; }
			if ( _wsText.empty() ) { return vRet; }
			const int iSrc = int( std::min<size_t>( _wsText.size(), 0x7FFFFFFF ) );
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), iSrc, NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = vRet.size();
				vRet.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), iSrc, reinterpret_cast<char *>(vRet.data() + sStart), iLen, NULL, NULL );
			}
			return vRet;
		}

		CSecureWString													Joined( const std::vector<CSecureWString> &_vCells, wchar_t _wcSep ) {
			CSecureWString swsRet;
			for ( size_t I = 0; I < _vCells.size(); ++I ) {
				if ( I ) { swsRet.push_back( _wcSep ); }
				bool bQuote = false;
				for ( wchar_t wcC : _vCells[I] ) { bQuote = bQuote || (_wcSep == L',' && (wcC == L',' || wcC == L'"')) || wcC == L'\t'; }
				if ( !bQuote ) {
					swsRet += _vCells[I];
					continue;
				}
				swsRet.push_back( L'"' );
				for ( wchar_t wcC : _vCells[I] ) {
					if ( wcC == L'"' ) { swsRet.push_back( L'"' ); }
					swsRet.push_back( wcC == L'\t' ? L' ' : wcC );
				}
				swsRet.push_back( L'"' );
			}
			return swsRet;
		}

		CSecureWString													JsonString( const std::wstring &_wsText ) {
			CSecureWString swsRet( 1, L'"' );
			for ( wchar_t wcC : _wsText ) {
				if ( wcC == L'"' || wcC == L'\\' ) {
					swsRet.push_back( L'\\' );
					swsRet.push_back( wcC );
				}
				else if ( wcC < 0x20 ) {
					swsRet.push_back( L'\\' );
					swsRet.push_back( L'u' );
					const uint32_t ui32Hi = (uint32_t( wcC ) >> 4) & 0xF, ui32Lo = uint32_t( wcC ) & 0xF;
					swsRet.push_back( L'0' );
					swsRet.push_back( L'0' );
					swsRet.push_back( wchar_t( ui32Hi < 10 ? L'0' + ui32Hi : L'a' + ui32Hi - 10 ) );
					swsRet.push_back( wchar_t( ui32Lo < 10 ? L'0' + ui32Lo : L'a' + ui32Lo - 10 ) );
				}
				else { swsRet.push_back( wcC ); }
			}
			swsRet.push_back( L'"' );
			return swsRet;
		}

		CSecureWString													SeverityName( uint8_t _ui8Severity ) {
			switch ( _ui8Severity ) {
				case R::MX_S_ERROR : { return _DEC_WS_9C1C9375_Error; }
				case R::MX_S_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
				default : { return _DEC_WS_AFE59754_Information; }
			}
		}

		std::wstring													SaveTextFile( HWND _hWnd, const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters,
			const std::vector<CSecureWString> &_vExtensions, const std::wstring &_wsDefault, const std::function<std::vector<uint8_t> ( uint32_t )> &_fData, bool &_bFailed ) {
			_bFailed = false;
			if ( _vFilters.empty() ) { return std::wstring(); }
			std::wstring wsFilter;
			for ( auto & aFilter : _vFilters ) {
				wsFilter += aFilter.first;
				wsFilter.push_back( L'\0' );
				wsFilter += aFilter.second;
				wsFilter.push_back( L'\0' );
			}
			wsFilter.push_back( L'\0' );
			std::wstring wsFile( 0x8000, L'\0' );
			std::wstring wsDefault = _wsDefault.substr( 0, 200 );
			for ( auto & aChar : wsDefault ) {
				if ( aChar < 0x20 || aChar == L'\\' || aChar == L'/' || aChar == L':' || aChar == L'*' || aChar == L'?' || aChar == L'"' || aChar == L'<' || aChar == L'>' || aChar == L'|' ) { aChar = L'_'; }
			}
			std::copy( wsDefault.begin(), wsDefault.end(), wsFile.begin() );
			OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
			ofnFile.hwndOwner = _hWnd;
			ofnFile.lpstrFile = wsFile.data();
			ofnFile.nMaxFile = DWORD( wsFile.size() );
			ofnFile.lpstrFilter = wsFilter.c_str();
			ofnFile.nFilterIndex = 1;
			ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
			if ( !::GetSaveFileNameW( &ofnFile ) ) { return std::wstring(); }
			const uint32_t ui32Format = std::min<uint32_t>( ofnFile.nFilterIndex ? ofnFile.nFilterIndex - 1 : 0, uint32_t( _vFilters.size() - 1 ) );
			std::wstring wsPath = ofnFile.lpstrFile;
			size_t sNameStart = 0;
			for ( size_t I = 0; I < wsPath.size(); ++I ) {
				if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sNameStart = I + 1; }
			}
			if ( ui32Format < _vExtensions.size() ) {
				const std::wstring wsExt = _vExtensions[ui32Format];
				const bool bHas = wsPath.size() >= wsExt.size() && Lower( wsPath.substr( wsPath.size() - wsExt.size() ) ) == Lower( wsExt );
				if ( !bHas && wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += wsExt; }
			}
			std::vector<uint8_t> vData;
			try {
				vData = _fData( ui32Format );
			}
			catch ( ... ) { vData.clear(); }
			bool bOk = false;
			if ( vData.size() ) {
				HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				if ( hFile != INVALID_HANDLE_VALUE ) {
					DWORD dwWritten = 0;
					bOk = vData.size() <= 0xFFFFFFFFULL && ::WriteFile( hFile, vData.data(), DWORD( vData.size() ), &dwWritten, NULL ) && dwWritten == vData.size();
					::CloseHandle( hFile );
					if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
				}
			}
			if ( !bOk ) {
				_bFailed = true;
				return wsPath;
			}
			return wsPath;
		}

	}	// namespace

	// == CPeRichBarChart.
	/**
	 * Sets the bars.
	 *
	 * \param _swsTitle The title.
	 * \param _vBars The bars.
	 * \param _swsEmpty The text shown when there are no bars.
	 **/
	void CPeRichBarChart::SetBars( const CSecureWString &_swsTitle, const std::vector<MX_BAR> &_vBars, const CSecureWString &_swsEmpty ) {
		m_swsTitle = _swsTitle;
		m_vBars = _vBars;
		m_swsEmpty = _swsEmpty;
		m_sHover = SIZE_MAX;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed to show every bar.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeRichBarChart::PreferredHeight() const {
		return BarsTop() + RowHeight() * int( std::max<size_t>( m_vBars.size(), 1 ) ) + Scale( 6 );
	}

	/**
	 * Gets the height of one bar row.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeRichBarChart::RowHeight() const { return FontHeight( MX_F_SMALL ) + Scale( 12 ); }

	/**
	 * Gets the top of the first bar row.
	 *
	 * \return Returns the offset from the top of the control.
	 **/
	int CPeRichBarChart::BarsTop() const { return FontHeight( MX_F_BOLD ) + Scale( 10 ); }

	/**
	 * Draws the control.
	 **/
	void CPeRichBarChart::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		Text( _hDc, m_swsTitle.c_str(), LSW_RECT( _rClient.left, _rClient.top, _rClient.right, _rClient.top + FontHeight( MX_F_BOLD ) + Scale( 4 ) ), MX_F_BOLD, cColors.crText, uiLine );
		const int iTop = _rClient.top + BarsTop();
		const int iRowH = RowHeight();
		if ( m_vBars.empty() ) {
			Text( _hDc, m_swsEmpty.c_str(), LSW_RECT( _rClient.left, iTop, _rClient.right, iTop + iRowH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			return;
		}
		uint64_t ui64Peak = 1, ui64Total = 0;
		int iLabelW = Scale( 60 );
		for ( const auto & aBar : m_vBars ) {
			ui64Peak = std::max( ui64Peak, aBar.ui64Value );
			ui64Total += aBar.ui64Value;
			iLabelW = std::max( iLabelW, TextWidth( _hDc, aBar.swsLabel.c_str(), MX_F_SMALL ) + Scale( 12 ) );
		}
		iLabelW = std::min<int>( iLabelW, int( _rClient.Width() ) * 2 / 5 );
		const int iValueW = Scale( 150 );
		const int iBarL = _rClient.left + iLabelW;
		const int iBarR = std::max<int>( iBarL + Scale( 20 ), int( _rClient.right ) - iValueW );
		for ( size_t I = 0; I < m_vBars.size(); ++I ) {
			const MX_BAR & bBar = m_vBars[I];
			const int iY = iTop + int( I ) * iRowH;
			if ( I == m_sHover ) {
				LSW_RECT rHover( _rClient.left, iY, _rClient.right, iY + iRowH );
				::FillRect( _hDc, &rHover, lsw::CBase::BrushCache().Brush( cColors.crHover ) );
			}
			Text( _hDc, bBar.swsLabel.c_str(), LSW_RECT( _rClient.left + Scale( 2 ), iY, iBarL - Scale( 8 ), iY + iRowH ), MX_F_SMALL, cColors.crText, uiLine );
			LSW_RECT rTrack( iBarL, iY + Scale( 4 ), iBarR, iY + iRowH - Scale( 4 ) );
			::FillRect( _hDc, &rTrack, lsw::CBase::BrushCache().Brush( cColors.crCard ) );
			const int iLen = bBar.ui64Value ? std::max( int( double( bBar.ui64Value ) / double( ui64Peak ) * double( iBarR - iBarL ) ), Scale( 2 ) ) : 0;
			if ( iLen ) {
				LSW_RECT rBar( iBarL, rTrack.top, iBarL + iLen, rTrack.bottom );
				::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( bBar.crColor ) );
			}
			CSecureWString swsValue = CPeFormat::Dec( bBar.ui64Value ) + _DEC_WS_EF331695___ + Percent( bBar.ui64Value, ui64Total );
			if ( bBar.swsNote.size() ) { swsValue += CPeFormat::Dot() + bBar.swsNote; }
			Text( _hDc, swsValue.c_str(), LSW_RECT( iBarR + Scale( 8 ), iY, _rClient.right, iY + iRowH ), MX_F_SMALL, I == m_sHover ? cColors.crText : cColors.crSubtle, uiLine );
		}
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeRichBarChart::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		size_t sHover = SIZE_MAX;
		const int iRel = _pCursorPos.y - BarsTop();
		if ( iRel >= 0 && RowHeight() > 0 ) {
			const size_t sRow = size_t( iRel / RowHeight() );
			if ( sRow < m_vBars.size() ) { sHover = sRow; }
		}
		if ( sHover != m_sHover ) {
			m_sHover = sHover;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeRichBarChart::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHover != SIZE_MAX ) {
			m_sHover = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	// == CPeRichHeaderPage.
	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeRichHeaderPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_rhRich = CPeRichHeader();
			m_rhRich.Load( (*m_ppoPeObject) );
			CalculateFingerprints();
			m_sSel = SIZE_MAX;
			m_sCollapsed.clear();
			m_swsMessage.clear();
			m_bMessageError = false;
			if ( !m_ptRecords && !CreateChildren() ) { return false; }
			FillStatic();
			FillRecords();
			if ( m_rhRich.Entries().size() ) { SelectRecord( m_vShown.size() ? m_vShown[0] : 0 ); }
			else { SelectRecord( SIZE_MAX ); }
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the header and the selected record.
	 **/
	CSecureWString CPeRichHeaderPage::StatusText() const {
		if ( !m_rhRich.Present() ) { return _DEC_WS_11E672EB_No_Rich_header; }
		CSecureWString swsRet = CPeFormat::Dec( m_rhRich.Entries().size() ) + (m_rhRich.Entries().size() == 1 ? _DEC_WS_7827D8D0__record : _DEC_WS_9DA53A07__records) + CPeFormat::Dot() +
			CPeFormat::Dec( m_rhRich.ObjectCount() ) + _DEC_WS_B322AEB2__objects + CPeFormat::Dot() + (m_rhRich.ChecksumValid() ? _DEC_WS_AF4144B5_checksum_valid : _DEC_WS_D5BB8A65_checksum_mismatch);
		if ( m_sSel < m_rhRich.Entries().size() ) {
			const R::MX_ENTRY & eE = m_rhRich.Entries()[m_sSel];
			swsRet += CPeFormat::Dot() + CSecureWString( R::ProductName( eE.ProdId() ) ) + _DEC_WS_1BC323AA__build_ + CSecureWString( std::to_wstring( eE.Build() ) ) + _DEC_WS_E96CCF45__ + Times() +
				_DEC_WS_E96CCF45__ + CPeFormat::Dec( eE.ui32Count );
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary, the records, and the findings.
	 **/
	CSecureWString CPeRichHeaderPage::ToText() const {
		std::vector<size_t> vAll( m_rhRich.Entries().size() );
		for ( size_t I = 0; I < vAll.size(); ++I ) { vAll[I] = I; }
		return ExportText( MX_EF_TEXT, vAll );
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeRichHeaderPage::CreateChildren() {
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
		auto fCombo = [&]( WORD _wId ) { return fNative( LSW_LT_COMBOBOX, _wId, CBS_DROPDOWNLIST | WS_VSCROLL, 0 ); };
		auto fColumns = [&]( CPeTable * _ptTable, const std::vector<CPeTable::MX_COLUMN> &_vColumns ) { _ptTable->SetColumns( _vColumns ); };
		auto fCol = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bRight, bool _bMono, bool _bStretch, bool _bText ) {
			CPeTable::MX_COLUMN cCol;
			cCol.swsTitle = _swsTitle;
			cCol.iWidth = _iWidth;
			cCol.bRight = _bRight;
			cCol.bMono = _bMono;
			cCol.bStretch = _bStretch;
			cCol.bTextSort = _bText;
			return cCol;
		};

		m_pwHeaderInHex = fButton( MX_CI_HEADER_IN_HEX, _DEC_WS_B7771B20_Header_in_Hex );
		m_pwExport = fButton( MX_CI_EXPORT, _DEC_WS_452013A2_Export + Ellipsis() );
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwCategory = fCombo( MX_CI_CATEGORY );
		m_pwGroup = fCombo( MX_CI_GROUP );
		if ( !m_pwHeaderInHex || !m_pwExport || !m_pwFilter || !m_pwCategory || !m_pwGroup ) { return false; }
		::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_736487E4_Filter_by_product__tool__toolset__or_build + Ellipsis() ).c_str()) );
		{
			std::vector<CSecureWString> vCats = { _DEC_WS_EBF98CA5_All_categories };
			for ( uint8_t I = 0; I < R::MX_C_TOTAL; ++I ) { vCats.push_back( CSecureWString( R::CategoryName( I ) ) ); }
			fItems( m_pwCategory, vCats, 0 );
		}
		fItems( m_pwGroup, { _DEC_WS_207C062A_No_grouping, _DEC_WS_AC840A47_Group_by_toolset, _DEC_WS_D53947F2_Group_by_category }, m_ui32Grouping );

		m_ptRecords = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_RECORDS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptRecords ) { return false; }
		fColumns( m_ptRecords, {
			fCol( _DEC_WS_1CF73D31_Product, 170, false, false, false, true ),
			fCol( _DEC_WS_80C191EF_Tool, 220, false, false, true, true ),
			fCol( _DEC_WS_C093FBBC_Toolset, 200, false, false, false, true ),
			fCol( _DEC_WS_7C61DDDF_Build, 70, true, false, false, false ),
			fCol( _DEC_WS_44186B66_Count, 70, true, false, false, false ),
			fCol( _DEC_WS_2EC7B25E_Share, 70, true, false, false, false ),
			fCol( _DEC_WS_7969045A_Comp_ID, 110, false, true, false, false ),
			fCol( _DEC_WS_FB9E4E8D_Product_ID, 90, false, true, false, false ),
			fCol( _DEC_WS_70659EFF__, 44, true, false, false, false ),
		} );
		m_ptRecords->SetSortable( true );
		m_ptRecords->SetMultiSelect( true );
		m_ptRecords->SetEmptyText( _DEC_WS_06972320_No_records_match_the_filter_ );
		m_ptRecords->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating || (_ui32Id & GROUP_FLAG) ) { return; }
			try {
				SelectRecord( size_t( _ui32Id ) );
			}
			catch ( ... ) {}
		} );
		m_ptRecords->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( (_ui32Id & GROUP_FLAG) || size_t( _ui32Id ) >= m_rhRich.Entries().size() ) { return; }
			RangeInHex( m_rhRich.Entries()[_ui32Id].ui64Offset, 8 );
		} );
		m_ptRecords->SetOnToggle( [this]( uint32_t _ui32Id, bool _bExpanded ) {
			try {
				const size_t sGroup = size_t( _ui32Id & ~GROUP_FLAG );
				if ( !(_ui32Id & GROUP_FLAG) || sGroup >= m_vGroups.size() ) { return; }
				const std::wstring wsName = m_vGroups[sGroup].swsName;
				if ( _bExpanded ) { m_sCollapsed.erase( wsName ); }
				else { m_sCollapsed.insert( wsName ); }
				FillRecords();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptRecords->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return RecordMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		m_pwRecordButtons[0] = fButton( MX_CI_RECORD_IN_HEX, _DEC_WS_EBD68EFE_Record_in_Hex );
		m_pwRecordButtons[1] = fButton( MX_CI_COPY_COMPID, _DEC_WS_483E88F5_Copy_Comp_ID );
		if ( !m_pwRecordButtons[0] || !m_pwRecordButtons[1] ) { return false; }

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_9C989AA7_Record, _DEC_WS_B594AA39_Toolchain, _DEC_WS_DEEF3F25_Integrity, _DEC_WS_F00FC586_Raw_Layout, _DEC_WS_95CAB708_Fingerprints } );
		m_ptsTabs->SetSelected( MX_T_RECORD, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) { Layout(); } );

		m_ppgRecord = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RECORD_GRID ), this );
		m_ppgEncoding = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RECORD_ENCODING ), this );
		m_prbcCategories = new( std::nothrow ) CPeRichBarChart( ChildLayout( MX_CI_CATEGORY_CHART ), this );
		m_prbcToolsets = new( std::nothrow ) CPeRichBarChart( ChildLayout( MX_CI_TOOLSET_CHART ), this );
		m_ppgToolchain = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_TOOLCHAIN_GRID ), this );
		m_ppgIntegrity = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_INTEGRITY_GRID ), this );
		m_ptFindings = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_FINDINGS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pimMap = new( std::nothrow ) CPeImageMap( ChildLayout( MX_CI_MAP ), this );
		m_ptDwords = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_DWORDS, WS_TABSTOP | WS_VSCROLL ), this );
		m_ppgFingerprints = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_FINGERPRINT_GRID ), this );
		if ( !m_ppgRecord || !m_ppgEncoding || !m_prbcCategories || !m_prbcToolsets || !m_ppgToolchain || !m_ppgIntegrity || !m_ptFindings || !m_pimMap || !m_ptDwords || !m_ppgFingerprints ) { return false; }

		fColumns( m_ptFindings, {
			fCol( _DEC_WS_0F16B33D_Severity, 100, false, false, false, true ),
			fCol( _DEC_WS_68A42AAA_Finding, 420, false, false, true, true ),
			fCol( _DEC_WS_7A0DC64C_File_Offset, 110, false, true, false, false ),
		} );
		m_ptFindings->SetSortable( true );
		m_ptFindings->SetEmptyText( _DEC_WS_42A9AB3A_No_problems_were_found_ );
		m_ptFindings->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id < m_rhRich.Findings().size() && m_rhRich.Findings()[_ui32Id].bOffset ) { RangeInHex( m_rhRich.Findings()[_ui32Id].ui64Offset, 4 ); }
		} );

		m_pimMap->SetOnSelect( [this]( uint32_t _ui32Id ) {
			try {
				if ( !m_ptDwords || !m_pimMap ) { return; }
				m_pimMap->SetSelectedId( _ui32Id );
				const auto & vDwords = m_rhRich.Dwords();
				uint64_t ui64Start = 0;
				switch ( _ui32Id ) {
					case 2 : { ui64Start = m_rhRich.Offset(); break; }
					case 3 : { ui64Start = m_rhRich.Offset() + 16; break; }
					case 4 : { ui64Start = m_rhRich.RichOffset(); break; }
					default : { return; }
				}
				for ( size_t I = 0; I < vDwords.size(); ++I ) {
					if ( vDwords[I].ui64Offset == ui64Start ) {
						m_ptDwords->SetSelectedId( uint32_t( I ), false );
						break;
					}
				}
			}
			catch ( ... ) {}
		} );
		fColumns( m_ptDwords, {
			fCol( _DEC_WS_7A0DC64C_File_Offset, 110, false, true, false, false ),
			fCol( _DEC_WS_51EFFC3D_Stored, 110, false, true, false, false ),
			fCol( _DEC_WS_D54DA36A_Decoded, 110, false, true, false, false ),
			fCol( _DEC_WS_F08CC99E_Meaning, 360, false, false, true, true ),
		} );
		m_ptDwords->SetSortable( false );
		m_ptDwords->SetEmptyText( _DEC_WS_67333112_There_is_no_Rich_header_to_decode_ );
		m_ptDwords->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id < m_rhRich.Dwords().size() ) { RangeInHex( m_rhRich.Dwords()[_ui32Id].ui64Offset, 4 ); }
		} );

		{
			const CSecureWString swsTexts[3] = { _DEC_WS_776E7E65_Copy_Rich_Hash, _DEC_WS_20A24831_Copy_SHA_256, _DEC_WS_AAEC6331_Copy_Comp_ID_Signature };
			for ( size_t I = 0; I < 3; ++I ) {
				m_pwCopyButtons[I] = fButton( WORD( MX_CI_COPY_HASH + I ), swsTexts[I] );
				if ( !m_pwCopyButtons[I] ) { return false; }
			}
		}
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeRichHeaderPage::Layout() {
		if ( !m_ptRecords || !m_ptsTabs || !m_pwCopyButtons[2] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iBoldH = FontHeight( MX_F_BOLD );
		m_vLabels.clear();
		HDC hDc = ::GetDC( Wnd() );
		auto fTextW = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		HDWP hDwp = ::BeginDeferWindowPos( 32 );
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

		const bool bPresent = m_rhRich.Present();
		{
			const int iTitleH = FontHeight( MX_F_TITLE );
			const int iTop = Scale( 20 ) + (iTitleH - iButtonH) / 2;
			const int iExportW = ButtonWidth( m_pwExport );
			const int iHexW = ButtonWidth( m_pwHeaderInHex );
			fPlace( m_pwExport, iMargin + iWidth - iExportW, iTop, iExportW, iButtonH );
			fPlace( m_pwHeaderInHex, iMargin + iWidth - iExportW - Scale( 8 ) - iHexW, iTop, iHexW, iButtonH );
		}
		int iY = iSummaryBottom + Scale( 14 );

		const std::vector<CWidget *> vMain = { m_pwFilter, m_pwCategory, m_pwGroup, m_ptRecords, m_pwRecordButtons[0], m_pwRecordButtons[1], m_ptsTabs };
		for ( auto aControl : vMain ) { fShow( aControl, bPresent ); }
		const size_t sTab = bPresent ? m_ptsTabs->Selected() : SIZE_MAX;
		struct MX_TAB_CONTROLS {
			size_t														sTab;
			std::vector<CWidget *>										vControls;
		};
		const MX_TAB_CONTROLS tcTabs[] = {
			{ MX_T_RECORD, { m_ppgRecord, m_ppgEncoding } },
			{ MX_T_TOOLCHAIN, { m_prbcCategories, m_prbcToolsets, m_ppgToolchain } },
			{ MX_T_INTEGRITY, { m_ppgIntegrity, m_ptFindings } },
			{ MX_T_LAYOUT, { m_pimMap, m_ptDwords } },
			{ MX_T_FINGERPRINTS, { m_ppgFingerprints, m_pwCopyButtons[0], m_pwCopyButtons[1], m_pwCopyButtons[2] } },
		};
		for ( auto & aTab : tcTabs ) {
			for ( auto aControl : aTab.vControls ) { fShow( aControl, aTab.sTab == sTab ); }
		}

		if ( !bPresent ) {
			m_rToolCard = m_rListCard = m_rTabCard = LSW_RECT();
			const int iLeft = iMargin + iPad, iInner = iWidth - iPad * 2;
			int iNext = iY + iPad;
			fLabel( iLeft, iNext, iInner, iBoldH + Scale( 4 ), _DEC_WS_4AA7CF97_This_file_has_no_Rich_header, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 10 );
			fNote( iLeft, iNext, iInner, _DEC_WS_453A641B_Microsoft___s_linker__LINK_EXE__writes_a_Rich_header_between_the_DOS_stub_and_the_PE_header_of_every_image_it_builds___Files_without_one_were_usually_produced_by_another_toolchain__such_as_GCC_or_MinGW__Clang_with_lld__Go__Rust_with_the_GNU_linker__Delphi__or_an_assembler_only_linker__or_the_header_was_removed_after_linking_to_hide_the_build_environment_, cColors.crText, MX_F_NORMAL );
			for ( const auto & aFind : m_rhRich.Findings() ) { fNote( iLeft, iNext, iInner, CSecureWString( aFind.wsText ), aFind.ui8Severity == R::MX_S_ERROR ? cColors.crBad : cColors.crWarning, MX_F_NORMAL ); }
			if ( m_rhRich.StubText().size() ) { fNote( iLeft, iNext, iInner, _DEC_WS_04883D8B_DOS_stub_message__ + Quoted( m_rhRich.StubText() ), cColors.crSubtle, MX_F_SMALL ); }
			m_rMessageCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rMessageCard.bottom + iMargin;
		}
		else {
			m_rMessageCard = LSW_RECT();
			{
				const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
				int iX = iLeft;
				const int iRowY = iY + iPad;
				const CSecureWString swsCat = _DEC_WS_7A9A0AA3_Category_, swsGroup = _DEC_WS_DF314AB7_View_;
				const int iFilterW = std::clamp( (iRight - iLeft) / 3, Scale( 160 ), Scale( 360 ) );
				fPlace( m_pwFilter, iX, iRowY, iFilterW, m_iCtrlH );
				iX += iFilterW + Scale( 16 );
				int iRowEnd = iRowY + m_iCtrlH;
				const int iCatLab = fTextW( swsCat, MX_F_NORMAL ) + Scale( 8 );
				const int iGroupLab = fTextW( swsGroup, MX_F_NORMAL ) + Scale( 8 );
				int iLineY = iRowY;
				if ( iX + iCatLab + Scale( 190 ) + Scale( 16 ) + iGroupLab + Scale( 170 ) > iRight ) {
					iX = iLeft;
					iLineY = iRowEnd + Scale( 8 );
					iRowEnd = iLineY + m_iCtrlH;
				}
				fLabel( iX, iLineY, iCatLab, m_iCtrlH, swsCat, MX_F_NORMAL, cColors.crText, 0 );
				iX += iCatLab;
				fPlace( m_pwCategory, iX, iLineY, Scale( 190 ), Scale( 300 ) );
				iX += Scale( 190 ) + Scale( 16 );
				fLabel( iX, iLineY, iGroupLab, m_iCtrlH, swsGroup, MX_F_NORMAL, cColors.crText, 0 );
				iX += iGroupLab;
				fPlace( m_pwGroup, iX, iLineY, Scale( 170 ), Scale( 300 ) );
				m_rToolCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRowEnd + iPad );
				iY = m_rToolCard.bottom + iGap;
			}
			{
				const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
				int iNext = iY + iPad;
				const CSecureWString swsHead = _DEC_WS_532061DA_Records + CPeFormat::Dot() + CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rhRich.Entries().size() ) +
					_DEC_WS_7F71CE15__shown + CPeFormat::Dot() + _DEC_WS_8110946C_in_the_order_the_linker_wrote_them;
				fLabel( iLeft, iNext, iRight - iLeft, iBoldH + Scale( 2 ), swsHead, MX_F_BOLD, cColors.crText, 0 );
				iNext += iBoldH + Scale( 8 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRecords->RowCount(), 4, 16 ) );
				fPlace( m_ptRecords, iLeft, iNext, iRight - iLeft, iTableH );
				iNext += iTableH + Scale( 10 );
				int iBX = iRight;
				for ( size_t I = 2; I-- > 0; ) {
					const int iW = ButtonWidth( m_pwRecordButtons[I] );
					iBX -= iW;
					fPlace( m_pwRecordButtons[I], iBX, iNext, iW, iButtonH );
					iBX -= Scale( 8 );
				}
				CSecureWString swsHint = m_swsMessage.size() ? m_swsMessage : _DEC_WS_F208CD3E_Double_click_a_record_to_select_its_8_bytes_in_Deus_Hex_Machina___Right_click_for_more_;
				const COLORREF crHint = m_swsMessage.size() ? (m_bMessageError ? cColors.crWarning : cColors.crGood) : cColors.crSubtle;
				fLabel( iLeft, iNext, std::max( iBX - iLeft - Scale( 8 ), 0 ), iButtonH, swsHint, MX_F_SMALL, crHint, 0 );
				iNext += iButtonH;
				m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
				iY = m_rListCard.bottom + iGap;
			}
			{
				const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
				const int iInner = iRight - iLeft;
				fPlace( m_ptsTabs, iLeft, iY + iPad, iInner, CPeTabStrip::PreferredHeight() );
				const int iTop = iY + iPad + CPeTabStrip::PreferredHeight() + Scale( 12 );
				int iBottom = iTop;
				const bool bTwo = iInner >= Scale( 760 );
				const int iColGap = Scale( 24 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				const int iRightX = bTwo ? iLeft + iColW + iColGap : iLeft;
				switch ( sTab ) {
					case MX_T_RECORD : {
						const int iGridH = std::max( m_ppgRecord->PreferredHeight( iColW ), Scale( 24 ) );
						fPlace( m_ppgRecord, iLeft, iTop, iColW, iGridH );
						const int iEncY = bTwo ? iTop : iTop + iGridH + Scale( 14 );
						const int iEncH = std::max( m_ppgEncoding->PreferredHeight( iColW ), Scale( 24 ) );
						fPlace( m_ppgEncoding, iRightX, iEncY, iColW, iEncH );
						iBottom = std::max( iTop + iGridH, iEncY + iEncH );
						break;
					}
					case MX_T_TOOLCHAIN : {
						const int iCatH = m_prbcCategories->PreferredHeight();
						fPlace( m_prbcCategories, iLeft, iTop, iColW, iCatH );
						const int iSetY = bTwo ? iTop : iTop + iCatH + Scale( 14 );
						const int iSetH = m_prbcToolsets->PreferredHeight();
						fPlace( m_prbcToolsets, iRightX, iSetY, iColW, iSetH );
						int iNext = std::max( iTop + iCatH, iSetY + iSetH ) + Scale( 16 );
						const int iGridH = std::max( m_ppgToolchain->PreferredHeight( iInner ), Scale( 24 ) );
						fPlace( m_ppgToolchain, iLeft, iNext, iInner, iGridH );
						iNext += iGridH + Scale( 10 );
						fNote( iLeft, iNext, iInner, _DEC_WS_A2C4A958_Counts_are_object_files__including_members_of_static_libraries__that_each_tool_produced___Imported_symbols_and_the_linker___s_own_record_are_left_out_of_the_charts___A_tilde_____marks_a_toolset_matched_to_the_nearest_known_release_rather_than_an_exact_build_, cColors.crSubtle, MX_F_SMALL );
						iBottom = iNext;
						break;
					}
					case MX_T_INTEGRITY : {
						const int iGridH = std::max( m_ppgIntegrity->PreferredHeight( iColW ), Scale( 24 ) );
						fPlace( m_ppgIntegrity, iLeft, iTop, iColW, iGridH );
						int iFindY = bTwo ? iTop : iTop + iGridH + Scale( 14 );
						fLabel( iRightX, iFindY, iColW, iBoldH + Scale( 2 ), _DEC_WS_2D6521D7_Findings, MX_F_BOLD, cColors.crText, 0 );
						iFindY += iBoldH + Scale( 6 );
						const int iFindH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptFindings->RowCount(), 3, 10 ) );
						fPlace( m_ptFindings, iRightX, iFindY, iColW, iFindH );
						iFindY += iFindH + Scale( 8 );
						fNote( iRightX, iFindY, iColW, _DEC_WS_E086231B_Double_click_a_finding_to_select_its_bytes_in_Deus_Hex_Machina_, cColors.crSubtle, MX_F_SMALL );
						iBottom = std::max( iTop + iGridH, iFindY );
						break;
					}
					case MX_T_LAYOUT : {
						const int iMapH = std::max( m_pimMap->PreferredHeight( iInner ), Scale( 60 ) );
						fPlace( m_pimMap, iLeft, iTop, iInner, iMapH );
						int iNext = iTop + iMapH + Scale( 14 );
						const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptDwords->RowCount(), 4, 14 ) );
						fPlace( m_ptDwords, iLeft, iNext, iInner, iTableH );
						iNext += iTableH + Scale( 10 );
						if ( m_rhRich.StubText().size() ) { fNote( iLeft, iNext, iInner, _DEC_WS_04883D8B_DOS_stub_message__ + Quoted( m_rhRich.StubText() ), cColors.crSubtle, MX_F_SMALL ); }
						fNote( iLeft, iNext, iInner, _DEC_WS_4EC2225B_Every_dword_from____DanS____up_to____Rich____is_stored_XOR_the_key_that_follows____Rich______Double_click_a_dword_to_select_it_in_Deus_Hex_Machina_, cColors.crSubtle, MX_F_SMALL );
						iBottom = iNext;
						break;
					}
					case MX_T_FINGERPRINTS : {
						const int iGridH = std::max( m_ppgFingerprints->PreferredHeight( iInner ), Scale( 24 ) );
						fPlace( m_ppgFingerprints, iLeft, iTop, iInner, iGridH );
						int iNext = iTop + iGridH + Scale( 12 );
						int iBX = iLeft;
						for ( auto aButton : m_pwCopyButtons ) {
							const int iW = ButtonWidth( aButton );
							fPlace( aButton, iBX, iNext, iW, iButtonH );
							iBX += iW + Scale( 8 );
						}
						iBottom = iNext + iButtonH;
						break;
					}
					default : {}
				}
				m_rTabCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iBottom + iPad );
				iY = m_rTabCard.bottom + iMargin;
			}
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Calculates the fingerprints.
	 **/
	void CPeRichHeaderPage::CalculateFingerprints() {
		m_swsMd5.clear();
		m_swsSha256.clear();
		m_swsRawMd5.clear();
		m_swsSignature.clear();
		if ( !m_rhRich.Present() ) { return; }
		{
			CHashes::MX_MD5 mMd5;
			mMd5.Update( m_rhRich.ClearData().data(), m_rhRich.ClearData().size() );
			uint8_t ui8Digest[16];
			mMd5.Final( ui8Digest );
			m_swsMd5 = HexDigest( ui8Digest, 16 );
		}
		{
			CHashes::MX_SHA256 sSha;
			sSha.Update( m_rhRich.ClearData().data(), m_rhRich.ClearData().size() );
			uint8_t ui8Digest[32];
			sSha.Final( ui8Digest );
			m_swsSha256 = HexDigest( ui8Digest, 32 );
		}
		{
			CHashes::MX_MD5 mMd5;
			mMd5.Update( m_rhRich.RawData().data(), m_rhRich.RawData().size() );
			uint8_t ui8Digest[16];
			mMd5.Final( ui8Digest );
			m_swsRawMd5 = HexDigest( ui8Digest, 16 );
		}
		for ( const auto & aE : m_rhRich.Entries() ) {
			if ( m_swsSignature.size() ) { m_swsSignature.push_back( L' ' ); }
			m_swsSignature += CPeFormat::Hex( aE.ProdId(), 4 ) + CSecureWString( 1, L':' ) + CSecureWString( std::to_wstring( aE.Build() ) ) +
				CSecureWString( 1, L':' ) + CSecureWString( std::to_wstring( aE.ui32Count ) );
		}
	}

	/**
	 * Applies the filter, the category, and the grouping, and fills the record table.
	 **/
	void CPeRichHeaderPage::FillRecords() {
		if ( !m_ptRecords ) { return; }
		const auto & vEntries = m_rhRich.Entries();
		m_vShown.clear();
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( Matches( I ) ) { m_vShown.push_back( I ); }
		}
		auto fRow = [&]( size_t _sRecord, uint32_t _ui32Indent ) {
			const R::MX_ENTRY & eE = vEntries[_sRecord];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( _sRecord );
			rRow.vCells = RecordCells( _sRecord );
			const uint8_t ui8Cat = R::Category( eE.ProdId() );
			const bool bObject = ui8Cat != R::MX_C_IMPORTS && ui8Cat != R::MX_C_LINKER;
			rRow.vSortKeys = { 0, 0, R::ToolsetRank( eE.ProdId(), eE.Build() ), eE.Build(), eE.ui32Count, bObject ? eE.ui32Count : 0, eE.ui32CompId, eE.ProdId(), _sRecord };
			rRow.bSwatch = true;
			rRow.crSwatch = CategoryColor( ui8Cat );
			rRow.ui32Indent = _ui32Indent;
			if ( !R::Known( eE.ProdId() ) ) { rRow.vColors = { Colors().crWarning }; }
			return rRow;
		};
		std::vector<CPeTable::MX_ROW> vRows;
		m_vGroups.clear();
		if ( m_ui32Grouping == MX_G_NONE ) {
			for ( size_t sRec : m_vShown ) { vRows.push_back( fRow( sRec, 0 ) ); }
		}
		else {
			for ( size_t sRec : m_vShown ) {
				const R::MX_ENTRY & eE = vEntries[sRec];
				std::wstring wsName;
				uint64_t ui64Rank = 0;
				if ( m_ui32Grouping == MX_G_TOOLSET ) {
					bool bExact = false;
					wsName = R::ToolsetName( eE.ProdId(), eE.Build(), bExact );
					if ( wsName.empty() ) { wsName = R::Kind( eE.ProdId() ) == R::MX_K_IMPORT ? std::wstring( _DEC_WS_6930E99B_Imported_symbols ) : std::wstring( _DEC_WS_36C68C59_Unidentified_toolset ); }
					ui64Rank = ~R::ToolsetRank( eE.ProdId(), eE.Build() );
				}
				else {
					const uint8_t ui8Cat = R::Category( eE.ProdId() );
					wsName = R::CategoryName( ui8Cat );
					ui64Rank = ui8Cat;
				}
				auto aIt = std::find_if( m_vGroups.begin(), m_vGroups.end(), [&]( const MX_TABLE_GROUP &_tgG ) { return std::wstring( _tgG.swsName ) == wsName; } );
				if ( aIt == m_vGroups.end() ) {
					MX_TABLE_GROUP tgGroup;
					tgGroup.swsName = CSecureWString( wsName );
					tgGroup.ui64Rank = ui64Rank;
					m_vGroups.push_back( tgGroup );
					aIt = m_vGroups.end() - 1;
				}
				aIt->ui64Rank = std::min( aIt->ui64Rank, ui64Rank );
				aIt->vRecords.push_back( sRec );
			}
			std::stable_sort( m_vGroups.begin(), m_vGroups.end(), []( const MX_TABLE_GROUP &_tgA, const MX_TABLE_GROUP &_tgB ) { return _tgA.ui64Rank < _tgB.ui64Rank; } );
			for ( size_t G = 0; G < m_vGroups.size(); ++G ) {
				const MX_TABLE_GROUP & tgGroup = m_vGroups[G];
				uint64_t ui64Count = 0, ui64Obj = 0;
				for ( size_t sRec : tgGroup.vRecords ) {
					ui64Count += vEntries[sRec].ui32Count;
					const uint8_t ui8Cat = R::Category( vEntries[sRec].ProdId() );
					if ( ui8Cat != R::MX_C_IMPORTS && ui8Cat != R::MX_C_LINKER ) { ui64Obj += vEntries[sRec].ui32Count; }
				}
				const bool bCollapsed = m_sCollapsed.count( std::wstring( tgGroup.swsName ) ) != 0;
				CPeTable::MX_ROW rGroup;
				rGroup.ui32Id = GROUP_FLAG | uint32_t( G );
				rGroup.vCells = { tgGroup.swsName, CPeFormat::Dec( tgGroup.vRecords.size() ) + (tgGroup.vRecords.size() == 1 ? _DEC_WS_7827D8D0__record : _DEC_WS_9DA53A07__records), CSecureWString(), CSecureWString(),
					CPeFormat::Dec( ui64Count ), Percent( ui64Obj, m_rhRich.ObjectCount() ), CSecureWString(), CSecureWString(), CSecureWString() };
				rGroup.vColors = { Colors().crText };
				rGroup.ui8Expander = bCollapsed ? CPeTable::MX_E_COLLAPSED : CPeTable::MX_E_EXPANDED;
				vRows.push_back( rGroup );
				if ( bCollapsed ) { continue; }
				for ( size_t sRec : tgGroup.vRecords ) { vRows.push_back( fRow( sRec, 1 ) ); }
			}
		}
		m_bUpdating = true;
		m_ptRecords->SetTree( m_ui32Grouping != MX_G_NONE );
		m_ptRecords->SetSortable( m_ui32Grouping == MX_G_NONE );
		m_ptRecords->SetRows( vRows );
		if ( m_sSel < vEntries.size() ) { m_ptRecords->SetSelectedId( uint32_t( m_sSel ), false ); }
		m_bUpdating = false;
	}

	/**
	 * Fills the tabs that do not depend on the selection.
	 **/
	void CPeRichHeaderPage::FillStatic() {
		if ( !m_ppgToolchain ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vEntries = m_rhRich.Entries();
		const CSecureWString swsDash = CPeFormat::Dash();
		const CSecureWString swsKeyLine = CPeFormat::Hex( m_rhRich.Key(), 8 );

		{
			std::vector<CPeRichBarChart::MX_BAR> vCats;
			uint64_t ui64ByCat[R::MX_C_TOTAL] = {};
			for ( const auto & aE : vEntries ) { ui64ByCat[R::Category( aE.ProdId() )] += aE.ui32Count; }
			for ( uint8_t I = 0; I < R::MX_C_TOTAL; ++I ) {
				if ( I == R::MX_C_IMPORTS || I == R::MX_C_LINKER || !ui64ByCat[I] ) { continue; }
				CPeRichBarChart::MX_BAR bBar;
				bBar.swsLabel = CSecureWString( R::CategoryName( I ) );
				bBar.ui64Value = ui64ByCat[I];
				bBar.crColor = CategoryColor( I );
				vCats.push_back( bBar );
			}
			std::stable_sort( vCats.begin(), vCats.end(), []( const CPeRichBarChart::MX_BAR &_bA, const CPeRichBarChart::MX_BAR &_bB ) { return _bA.ui64Value > _bB.ui64Value; } );
			m_prbcCategories->SetBars( _DEC_WS_4DC7527A_Objects_by_kind, vCats, _DEC_WS_D90BCB36_No_object_records_ );

			struct MX_SET {
				std::wstring											wsName;
				uint64_t												ui64Rank;
				uint64_t												ui64Count;
				bool													bExact;
			};
			std::vector<MX_SET> vSets;
			for ( const auto & aE : vEntries ) {
				const uint8_t ui8Cat = R::Category( aE.ProdId() );
				if ( ui8Cat == R::MX_C_IMPORTS || ui8Cat == R::MX_C_LINKER ) { continue; }
				bool bExact = false;
				std::wstring wsName = R::ToolsetName( aE.ProdId(), aE.Build(), bExact );
				if ( wsName.empty() ) { wsName = _DEC_WS_BDDF0800_Unidentified; }
				auto aIt = std::find_if( vSets.begin(), vSets.end(), [&]( const MX_SET &_sS ) { return _sS.wsName == wsName; } );
				if ( aIt == vSets.end() ) {
					vSets.push_back( { wsName, R::ToolsetRank( aE.ProdId(), aE.Build() ), 0, true } );
					aIt = vSets.end() - 1;
				}
				aIt->ui64Count += aE.ui32Count;
				aIt->bExact = aIt->bExact && bExact;
				aIt->ui64Rank = std::max( aIt->ui64Rank, R::ToolsetRank( aE.ProdId(), aE.Build() ) );
			}
			std::stable_sort( vSets.begin(), vSets.end(), []( const MX_SET &_sA, const MX_SET &_sB ) { return _sA.ui64Rank > _sB.ui64Rank; } );
			std::vector<CPeRichBarChart::MX_BAR> vBars;
			for ( size_t I = 0; I < vSets.size(); ++I ) {
				CPeRichBarChart::MX_BAR bBar;
				bBar.swsLabel = CSecureWString( vSets[I].wsName ) + (vSets[I].bExact ? CSecureWString() : CSecureWString( _DEC_WS_63E06A66___ ));
				bBar.ui64Value = vSets[I].ui64Count;
				bBar.crColor = I == 0 ? cColors.crAccent : CPeControl::Blend( cColors.crAccent, cColors.crBack, 0.45 );
				vBars.push_back( bBar );
			}
			m_prbcToolsets->SetBars( _DEC_WS_8DE4AEB7_Objects_by_toolset, vBars, _DEC_WS_D90BCB36_No_object_records_ );
		}

		{
			CPePropertyGrid::MX_GROUP gSummary;
			gSummary.swsTitle = _DEC_WS_B594AA39_Toolchain;
			const size_t sLink = m_rhRich.LinkerEntry();
			if ( sLink != SIZE_MAX ) {
				const R::MX_ENTRY & eL = vEntries[sLink];
				bool bExact = false;
				const std::wstring wsSet = R::ToolsetName( eL.ProdId(), eL.Build(), bExact );
				gSummary.vProperties.push_back( { _DEC_WS_6480558B_Linker, CSecureWString( R::ProductName( eL.ProdId() ) ) + _DEC_WS_E96CCF45__ + CSecureWString( R::ToolVersion( eL.ProdId(), eL.Build() ) ), true } );
				gSummary.vProperties.push_back( { _DEC_WS_92C1FB95_Linker_release, wsSet.size() ? CSecureWString( CSecureWString( wsSet ) + (bExact ? CSecureWString() : CSecureWString( _DEC_WS_63E06A66___ )) ) : swsDash, false } );
			}
			else { gSummary.vProperties.push_back( { _DEC_WS_6480558B_Linker, _DEC_WS_2E48978F_No_linker_record, false } ); }
			uint64_t ui64NewRank = 0, ui64OldRank = UINT64_MAX;
			size_t sNew = SIZE_MAX, sOld = SIZE_MAX;
			uint64_t ui64Imports = 0, ui64Implib = 0, ui64Asm = 0;
			bool bRes = false, bLtcg = false, bPgo = false;
			std::vector<uint32_t> vFamilies;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const R::MX_ENTRY & eE = vEntries[I];
				const uint8_t ui8Cat = R::Category( eE.ProdId() );
				switch ( ui8Cat ) {
					case R::MX_C_IMPORTS : { ui64Imports += eE.ui32Count; break; }
					case R::MX_C_IMPORT_LIBRARIES : { ui64Implib += eE.ui32Count; break; }
					case R::MX_C_ASSEMBLER : { ui64Asm += eE.ui32Count; break; }
					case R::MX_C_RESOURCES : { bRes = true; break; }
					case R::MX_C_LTCG : { bLtcg = true; break; }
					case R::MX_C_PGO : { bPgo = true; break; }
					default : {}
				}
				if ( ui8Cat <= R::MX_C_PGO ) {
					const uint64_t ui64Rank = R::ToolsetRank( eE.ProdId(), eE.Build() );
					if ( ui64Rank && ui64Rank > ui64NewRank ) {
						ui64NewRank = ui64Rank;
						sNew = I;
					}
					if ( ui64Rank && ui64Rank < ui64OldRank ) {
						ui64OldRank = ui64Rank;
						sOld = I;
					}
				}
				const uint32_t ui32F = R::Family( eE.ProdId() );
				if ( ui32F && ui8Cat <= R::MX_C_ASSEMBLER && std::find( vFamilies.begin(), vFamilies.end(), ui32F ) == vFamilies.end() ) { vFamilies.push_back( ui32F ); }
			}
			auto fCompiler = [&]( size_t _sRec ) -> CSecureWString {
				if ( _sRec >= vEntries.size() ) { return CPeFormat::Dash(); }
				const R::MX_ENTRY & eE = vEntries[_sRec];
				return CSecureWString( R::ProductName( eE.ProdId() ) ) + _DEC_WS_E96CCF45__ + CSecureWString( R::ToolVersion( eE.ProdId(), eE.Build() ) ) + _DEC_WS_E1E89EA7___ + ToolsetText( _sRec ) + _DEC_WS_90B077E1__;
			};
			gSummary.vProperties.push_back( { _DEC_WS_5A8011FC_Newest_compiler, fCompiler( sNew ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_44E0FF40_Oldest_compiler, fCompiler( sOld ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_EBE868D7_Toolset_generations, vFamilies.size() ? CPeFormat::Dec( vFamilies.size() ) : swsDash, false } );
			gSummary.vProperties.push_back( { _DEC_WS_7DA7F56F_Objects, CPeFormat::Dec( m_rhRich.ObjectCount() ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_121D1084_Assembler_objects, CPeFormat::Dec( ui64Asm ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_B1D8E649_Import_library_members, CPeFormat::Dec( ui64Implib ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_6930E99B_Imported_symbols, CPeFormat::Dec( ui64Imports ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_142C0258_Compiled_resources, YesNo( bRes ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_E8ACE09C_Link_time_code_generation, YesNo( bLtcg ), false } );
			gSummary.vProperties.push_back( { _DEC_WS_5588BD41_Profile_guided_optimization, YesNo( bPgo ), false } );
			m_ppgToolchain->SetGroups( { gSummary } );
		}

		{
			CPePropertyGrid::MX_GROUP gCheck;
			gCheck.swsTitle = _DEC_WS_2719BDCC_Checksum;
			gCheck.vProperties.push_back( { _DEC_WS_8FB22610_Stored_key, swsKeyLine, true } );
			gCheck.vProperties.push_back( { _DEC_WS_651FCEC9_Calculated, CPeFormat::Hex( m_rhRich.Checksum(), 8 ), true } );
			gCheck.vProperties.push_back( { _DEC_WS_14C6C425_Result, m_rhRich.ChecksumValid() ? _DEC_WS_4DC61AFB_Valid : _DEC_WS_F85B4C14_Mismatch, false } );
			gCheck.vProperties.push_back( { _DEC_WS_CA491992_Padding, m_rhRich.PaddingValid() ? _DEC_WS_00B101B9_Three_zero_dwords : _DEC_WS_FF237DE7_Not_zero, false } );
			gCheck.swsNote = m_rhRich.ChecksumValid() ?
				_DEC_WS_FB37434A_The_key_equals_the_checksum_of_the_DOS_header__without_e_lfanew___the_DOS_stub__and_every_record__so_the_header_is_consistent_with_the_bytes_before_it_ :
				_DEC_WS_6E5742DC_The_key_does_not_match___The_DOS_header__the_DOS_stub__or_the_records_were_edited_after_linking__or_the_Rich_header_was_copied_from_another_file_to_disguise_this_one_;
			gCheck.crNote = m_rhRich.ChecksumValid() ? cColors.crGood : cColors.crBad;
			CPePropertyGrid::MX_GROUP gPlace;
			gPlace.swsTitle = _DEC_WS_CA2AF7AD_Placement;
			gPlace.vProperties.push_back( { _DEC_WS_AAAA87B6____DanS____offset, Hex8( m_rhRich.Offset() ), true } );
			gPlace.vProperties.push_back( { _DEC_WS_FB3DEEB7____Rich____offset, Hex8( m_rhRich.RichOffset() ), true } );
			gPlace.vProperties.push_back( { _DEC_WS_57F28B54_Size, Bytes( m_rhRich.Size() ), false } );
			gPlace.vProperties.push_back( { _DEC_WS_56FF6AFD_PE_header__e_lfanew_, Hex8( m_rhRich.PeOffset() ), true } );
			gPlace.vProperties.push_back( { _DEC_WS_BC0E93B7_Space_after_the_header, m_rhRich.PeOffset() > m_rhRich.RichOffset() + 8 ? Bytes( m_rhRich.PeOffset() - (m_rhRich.RichOffset() + 8) ) : Bytes( 0 ), false } );
			gPlace.vProperties.push_back( { _DEC_WS_DFE10FB5_Nonzero_bytes_after_it, CPeFormat::Dec( m_rhRich.TrailingNonZero() ), false } );
			m_ppgIntegrity->SetGroups( { gCheck, gPlace } );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vFind = m_rhRich.Findings();
			for ( size_t I = 0; I < vFind.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { SeverityName( vFind[I].ui8Severity ), CSecureWString( vFind[I].wsText ), vFind[I].bOffset ? Hex8( vFind[I].ui64Offset ) : CPeFormat::Dash() };
				rRow.vSortKeys = { uint64_t( vFind[I].ui8Severity ), 0, vFind[I].bOffset ? vFind[I].ui64Offset : UINT64_MAX };
				const COLORREF crSev = vFind[I].ui8Severity == R::MX_S_ERROR ? cColors.crBad : (vFind[I].ui8Severity == R::MX_S_WARNING ? cColors.crWarning : cColors.crSubtle);
				rRow.vColors = { crSev };
				vRows.push_back( rRow );
			}
			m_ptFindings->SetRows( vRows );
		}

		{
			std::vector<CPeImageMap::MX_ROW> vRows;
			std::vector<CPeImageMap::MX_LEGEND> vLegend;
			if ( m_rhRich.Present() ) {
				const uint64_t ui64DanS = m_rhRich.Offset(), ui64Rich = m_rhRich.RichOffset();
				const uint64_t ui64End = std::max<uint64_t>( m_rhRich.PeOffset(), ui64Rich + 8 );
				const COLORREF crColors[6] = { RGB( 0x8B, 0x5C, 0xF6 ), RGB( 0x9C, 0xA3, 0xAF ), RGB( 0xE0, 0x8A, 0x3C ), RGB( 0x3B, 0x82, 0xF6 ), RGB( 0x3F, 0xA6, 0x6B ), RGB( 0xC8, 0xCC, 0xD2 ) };
				const CSecureWString swsNames[6] = { _DEC_WS_BE54C7A1_DOS_header, _DEC_WS_EAEB018A_DOS_stub, _DEC_WS_54E3844D_DanS___padding, _DEC_WS_532061DA_Records, _DEC_WS_2CC86A80_Rich___key, _DEC_WS_A677698D_Gap };
				const uint64_t ui64Starts[6] = { 0, 0x40, ui64DanS, std::min( ui64DanS + 16, ui64Rich ), ui64Rich, ui64Rich + 8 };
				const uint64_t ui64Ends[6] = { 0x40, ui64DanS, std::min( ui64DanS + 16, ui64Rich ), ui64Rich, ui64Rich + 8, ui64End };
				CPeImageMap::MX_ROW rRow;
				rRow.swsLabel = _DEC_WS_24C1D71A_Before_the_PE_header;
				rRow.ui64Total = ui64End;
				for ( uint32_t I = 0; I < 6; ++I ) {
					if ( ui64Ends[I] <= ui64Starts[I] ) { continue; }
					CPeImageMap::MX_SEGMENT sSeg;
					sSeg.ui64Start = ui64Starts[I];
					sSeg.ui64Size = ui64Ends[I] - ui64Starts[I];
					sSeg.crColor = crColors[I];
					sSeg.swsLabel = swsNames[I];
					sSeg.swsDetails = swsNames[I] + CPeFormat::Dot() + Hex8( ui64Starts[I] ) + EnDash() + Hex8( ui64Ends[I] ) + CPeFormat::Dot() + Bytes( sSeg.ui64Size );
					if ( I == 3 ) { sSeg.swsDetails += CPeFormat::Dot() + CPeFormat::Dec( vEntries.size() ) + _DEC_WS_BC3FC09F__records_of_8_bytes; }
					if ( I == 5 && m_rhRich.TrailingNonZero() ) { sSeg.swsDetails += CPeFormat::Dot() + CPeFormat::Dec( m_rhRich.TrailingNonZero() ) + _DEC_WS_A4AD5308__nonzero_bytes; }
					sSeg.ui32Id = I;
					sSeg.bHatched = I == 5;
					rRow.vSegments.push_back( sSeg );
					vLegend.push_back( { crColors[I], swsNames[I], I == 5 } );
				}
				vRows.push_back( rRow );
			}
			m_pimMap->SetContent( _DEC_WS_C7BDA1C7_DOS_area, vRows, vLegend, _DEC_WS_CF8BB03E_Hover_over_a_part_for_details__click_to_find_it_in_the_table_ );
		}
		{
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vDwords = m_rhRich.Dwords();
			for ( size_t I = 0; I < vDwords.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { Hex8( vDwords[I].ui64Offset ), CPeFormat::Hex( vDwords[I].ui32Encoded, 8 ), CPeFormat::Hex( vDwords[I].ui32Decoded, 8 ), CSecureWString( vDwords[I].wsMeaning ) };
				vRows.push_back( rRow );
			}
			m_ptDwords->SetRows( vRows );
		}
		{
			CPePropertyGrid::MX_GROUP gPrints;
			gPrints.swsTitle = _DEC_WS_95CAB708_Fingerprints;
			if ( m_rhRich.Present() ) {
				gPrints.vProperties.push_back( { _DEC_WS_7DB285F7_Rich_header_hash__MD5_, m_swsMd5, true } );
				gPrints.vProperties.push_back( { _DEC_WS_3CC272B0_SHA_256_of_the_decoded_header, m_swsSha256, true } );
				gPrints.vProperties.push_back( { _DEC_WS_1D885343_MD5_of_the_stored_header, m_swsRawMd5, true } );
				gPrints.vProperties.push_back( { _DEC_WS_E4688139_XOR_key, swsKeyLine, true } );
				gPrints.vProperties.push_back( { _DEC_WS_A1D817AC_Comp_ID_signature, m_swsSignature, true } );
			}
			gPrints.swsNote = _DEC_WS_F4044AD9_The_Rich_header_hash_is_the_MD5_of_the_decoded_bytes_from____DanS____up_to____Rich_____as_reported_by_VirusTotal_and_pefile___Files_built_by_the_same_project_on_the_same_build_machine_usually_share_it__which_makes_it_useful_for_grouping_related_binaries__the_XOR_key_also_depends_on_the_DOS_stub__so_it_changes_more_often___The_comp_id_signature_lists_product_build_count_for_every_record_;
			m_ppgFingerprints->SetGroups( { gPrints } );
		}
	}

	/**
	 * Fills the Record tab.
	 **/
	void CPeRichHeaderPage::UpdateRecord() {
		if ( !m_ppgRecord || !m_ppgEncoding ) { return; }
		const auto & vEntries = m_rhRich.Entries();
		if ( m_sSel >= vEntries.size() ) {
			CPePropertyGrid::MX_GROUP gEmpty;
			gEmpty.swsTitle = _DEC_WS_9C989AA7_Record;
			gEmpty.swsNote = _DEC_WS_1EC632BE_Select_a_record_to_see_what_it_means_;
			m_ppgRecord->SetGroups( { gEmpty } );
			m_ppgEncoding->SetGroups( {} );
			return;
		}
		const R::MX_ENTRY & eE = vEntries[m_sSel];
		const uint16_t ui16Prod = eE.ProdId();
		const uint8_t ui8Cat = R::Category( ui16Prod );
		const std::wstring wsVersion = R::ToolVersion( ui16Prod, eE.Build() );
		CPePropertyGrid::MX_GROUP gId;
		gId.swsTitle = _DEC_WS_93E38B92_Identity;
		gId.vProperties.push_back( { _DEC_WS_1CF73D31_Product, CSecureWString( R::ProductName( ui16Prod ) ), true } );
		gId.vProperties.push_back( { _DEC_WS_80C191EF_Tool, CSecureWString( R::ToolName( ui16Prod ) ), false } );
		gId.vProperties.push_back( { _DEC_WS_FF3A7B97_Category, CSecureWString( R::CategoryName( ui8Cat ) ), false } );
		gId.vProperties.push_back( { _DEC_WS_FB9E4E8D_Product_ID, CPeFormat::Hex( ui16Prod, 4 ) + _DEC_WS_E1E89EA7___ + CSecureWString( std::to_wstring( ui16Prod ) ) + _DEC_WS_90B077E1__, true } );
		gId.vProperties.push_back( { _DEC_WS_7C61DDDF_Build, CSecureWString( std::to_wstring( eE.Build() ) ), true } );
		gId.vProperties.push_back( { _DEC_WS_C6398644_Tool_version, wsVersion.size() ? CSecureWString( wsVersion ) : CPeFormat::Dash(), true } );
		gId.vProperties.push_back( { _DEC_WS_C093FBBC_Toolset, ToolsetText( m_sSel ), false } );
		gId.swsNote = CSecureWString( R::CountMeaning( ui16Prod ) );
		if ( !R::Known( ui16Prod ) ) {
			gId.swsNote += _DEC_WS_B450D162___This_product_ID_is_newer_than_the_table_of_known_tools__or_the_record_was_forged_;
			gId.crNote = Colors().crWarning;
		}
		CPePropertyGrid::MX_GROUP gEnc;
		gEnc.swsTitle = _DEC_WS_913E9B19_Encoding;
		gEnc.vProperties.push_back( { _DEC_WS_9C989AA7_Record, CPeFormat::Dec( m_sSel + 1 ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( vEntries.size() ), false } );
		gEnc.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, Hex8( eE.ui64Offset ), true } );
		gEnc.vProperties.push_back( { _DEC_WS_7969045A_Comp_ID, CPeFormat::Hex( eE.ui32CompId, 8 ), true } );
		gEnc.vProperties.push_back( { _DEC_WS_A8A260E3_Comp_ID_as_stored, CPeFormat::Hex( eE.ui32EncodedCompId, 8 ), true } );
		gEnc.vProperties.push_back( { _DEC_WS_44186B66_Count, CPeFormat::Dec( eE.ui32Count ), false } );
		gEnc.vProperties.push_back( { _DEC_WS_F0F919BC_Count_as_stored, CPeFormat::Hex( eE.ui32EncodedCount, 8 ), true } );
		const bool bObject = ui8Cat != R::MX_C_IMPORTS && ui8Cat != R::MX_C_LINKER;
		gEnc.vProperties.push_back( { _DEC_WS_A41F5BF0_Share_of_objects, bObject ? Percent( eE.ui32Count, m_rhRich.ObjectCount() ) : CPeFormat::Dash(), false } );
		gEnc.swsNote = _DEC_WS_A95130BE_The_comp_id_holds_the_product_ID_in_its_high_16_bits_and_the_build_in_its_low_16_bits___Both_dwords_are_stored_XOR_ + CPeFormat::Hex( m_rhRich.Key(), 8 ) + _DEC_WS_0ED4E242__;
		m_ppgRecord->SetGroups( { gId } );
		m_ppgEncoding->SetGroups( { gEnc } );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeRichHeaderPage::UpdateButtons() {
		const bool bSel = m_sSel < m_rhRich.Entries().size();
		const bool bPresent = m_rhRich.Present();
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		fEnable( m_pwHeaderInHex, bPresent );
		fEnable( m_pwExport, bPresent );
		fEnable( m_pwRecordButtons[0], bSel );
		fEnable( m_pwRecordButtons[1], bSel );
		for ( auto aButton : m_pwCopyButtons ) { fEnable( aButton, bPresent ); }
	}

	/**
	 * Selects a record.
	 *
	 * \param _sRecord The record, or SIZE_MAX.
	 **/
	void CPeRichHeaderPage::SelectRecord( size_t _sRecord ) {
		m_sSel = _sRecord < m_rhRich.Entries().size() ? _sRecord : SIZE_MAX;
		UpdateRecord();
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Determines whether a record passes the filter and the category.
	 *
	 * \param _sRecord The record.
	 * \return Returns true if the record is shown.
	 **/
	bool CPeRichHeaderPage::Matches( size_t _sRecord ) const {
		if ( _sRecord >= m_rhRich.Entries().size() ) { return false; }
		const R::MX_ENTRY & eE = m_rhRich.Entries()[_sRecord];
		if ( m_ui32Category < R::MX_C_TOTAL && R::Category( eE.ProdId() ) != m_ui32Category ) { return false; }
		if ( m_wsFilter.empty() ) { return true; }
		for ( const auto & aCell : RecordCells( _sRecord ) ) {
			if ( Lower( aCell ).find( m_wsFilter ) != std::wstring::npos ) { return true; }
		}
		return Lower( R::CategoryName( R::Category( eE.ProdId() ) ) ).find( m_wsFilter ) != std::wstring::npos ||
			Lower( R::ToolVersion( eE.ProdId(), eE.Build() ) ).find( m_wsFilter ) != std::wstring::npos;
	}

	/**
	 * Gets the cells of a record.
	 *
	 * \param _sRecord The record.
	 * \return Returns Product, Tool, Toolset, Build, Count, Share, Comp.ID, Product ID, and #.
	 **/
	std::vector<CSecureWString> CPeRichHeaderPage::RecordCells( size_t _sRecord ) const {
		if ( _sRecord >= m_rhRich.Entries().size() ) { return {}; }
		const R::MX_ENTRY & eE = m_rhRich.Entries()[_sRecord];
		const uint8_t ui8Cat = R::Category( eE.ProdId() );
		const bool bObject = ui8Cat != R::MX_C_IMPORTS && ui8Cat != R::MX_C_LINKER;
		return {
			CSecureWString( R::ProductName( eE.ProdId() ) ),
			CSecureWString( R::ToolName( eE.ProdId() ) ),
			ToolsetText( _sRecord ),
			CSecureWString( std::to_wstring( eE.Build() ) ),
			CPeFormat::Dec( eE.ui32Count ),
			bObject ? Percent( eE.ui32Count, m_rhRich.ObjectCount() ) : CPeFormat::Dash(),
			CPeFormat::Hex( eE.ui32CompId, 8 ),
			CPeFormat::Hex( eE.ProdId(), 4 ),
			CSecureWString( std::to_wstring( _sRecord + 1 ) ),
		};
	}

	/**
	 * Gets the toolset of a record, with a tilde when the build is not an exact match.
	 *
	 * \param _sRecord The record.
	 * \return Returns the toolset, or a dash.
	 **/
	CSecureWString CPeRichHeaderPage::ToolsetText( size_t _sRecord ) const {
		if ( _sRecord >= m_rhRich.Entries().size() ) { return CPeFormat::Dash(); }
		const R::MX_ENTRY & eE = m_rhRich.Entries()[_sRecord];
		bool bExact = false;
		const std::wstring wsName = R::ToolsetName( eE.ProdId(), eE.Build(), bExact );
		if ( wsName.empty() ) { return CPeFormat::Dash(); }
		return CSecureWString( wsName ) + (bExact ? CSecureWString() : CSecureWString( _DEC_WS_63E06A66___ ));
	}

	/**
	 * Gets the newest Visual Studio release named by the records.
	 *
	 * \return Returns the release, or an empty string.
	 **/
	CSecureWString CPeRichHeaderPage::NewestToolset() const {
		const auto & vEntries = m_rhRich.Entries();
		const size_t sLink = m_rhRich.LinkerEntry();
		if ( sLink != SIZE_MAX ) {
			const CSecureWString swsLink = ToolsetText( sLink );
			if ( swsLink != CPeFormat::Dash() ) { return swsLink; }
		}
		uint64_t ui64Best = 0;
		size_t sBest = SIZE_MAX;
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			const uint64_t ui64Rank = R::ToolsetRank( vEntries[I].ProdId(), vEntries[I].Build() );
			if ( ui64Rank > ui64Best ) {
				ui64Best = ui64Rank;
				sBest = I;
			}
		}
		return sBest == SIZE_MAX ? CSecureWString() : ToolsetText( sBest );
	}

	/**
	 * Shows the record table's context menu.
	 *
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeRichHeaderPage::RecordMenu( INT _iX, INT _iY ) {
		if ( !m_ptRecords ) { return false; }
		const uint32_t ui32Id = m_ptRecords->SelectedId();
		const bool bRow = !(ui32Id & GROUP_FLAG) && size_t( ui32Id ) < m_rhRich.Entries().size();
		std::vector<size_t> vSel;
		for ( uint32_t ui32S : m_ptRecords->SelectedIds() ) {
			if ( !(ui32S & GROUP_FLAG) && size_t( ui32S ) < m_rhRich.Entries().size() ) { vSel.push_back( size_t( ui32S ) ); }
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		fItem( 1, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bRow );
		fSep();
		fItem( 2, _DEC_WS_9809A04F_Copy_Comp__ID, bRow );
		fItem( 3, _DEC_WS_9DF8BF02_Copy__Product, bRow );
		fItem( 4, _DEC_WS_419C798F_Copy__Toolset, bRow );
		fItem( 5, _DEC_WS_D1E05FED__Copy_Row, bRow );
		fItem( 6, _DEC_WS_3D5EAE96_Copy_Selected__Rows, vSel.size() != 0 );
		fItem( 7, _DEC_WS_27FF0AA7_Copy__All_Records, m_rhRich.Entries().size() != 0 );
		fSep();
		fItem( 8, _DEC_WS_B0D6F5FA_Show_Only_This__Toolset, bRow );
		fItem( 9, _DEC_WS_7F29B171_Clear__Filter, m_wsFilter.size() || m_ui32Category < R::MX_C_TOTAL );
		fSep();
		fItem( 10, _DEC_WS_7EABE890_E_xport_Selected_Records + Ellipsis(), vSel.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( m_ptRecords->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		const std::vector<CSecureWString> vCells = bRow ? RecordCells( size_t( ui32Id ) ) : std::vector<CSecureWString>();
		std::sort( vSel.begin(), vSel.end() );
		switch ( iCmd ) {
			case 1 : { if ( bRow ) { RangeInHex( m_rhRich.Entries()[ui32Id].ui64Offset, 8 ); } break; }
			case 2 : { if ( vCells.size() > 6 ) { Copy( vCells[6], _DEC_WS_183E39AC_comp_id ); } break; }
			case 3 : { if ( vCells.size() > 0 ) { Copy( vCells[0], _DEC_WS_D34A04AD_product ); } break; }
			case 4 : { if ( vCells.size() > 2 ) { Copy( vCells[2], _DEC_WS_0F2EC220_toolset ); } break; }
			case 5 : { Copy( Joined( vCells, L'\t' ), _DEC_WS_8430F6DB_row ); break; }
			case 6 : { Copy( ExportText( MX_EF_TSV, vSel ), _DEC_WS_01A9A5E4_selected_records ); break; }
			case 7 : {
				std::vector<size_t> vAll( m_rhRich.Entries().size() );
				for ( size_t I = 0; I < vAll.size(); ++I ) { vAll[I] = I; }
				Copy( ExportText( MX_EF_TSV, vAll ), _DEC_WS_9C9D5846_records );
				break;
			}
			case 8 : {
				if ( !bRow || !m_pwFilter ) { break; }
				bool bExact = false;
				const std::wstring wsSet = R::ToolsetName( m_rhRich.Entries()[ui32Id].ProdId(), m_rhRich.Entries()[ui32Id].Build(), bExact );
				const std::wstring wsText = wsSet.size() ? wsSet : std::to_wstring( m_rhRich.Entries()[ui32Id].Build() );
				::SetWindowTextW( m_pwFilter->Wnd(), wsText.c_str() );
				break;
			}
			case 9 : {
				if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), std::wstring().c_str() ); }
				if ( m_pwCategory ) { ::SendMessageW( m_pwCategory->Wnd(), CB_SETCURSEL, 0, 0 ); }
				m_ui32Category = R::MX_C_TOTAL;
				m_wsFilter.clear();
				FillRecords();
				Layout();
				break;
			}
			case 10 : { Export( vSel ); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Builds an export.
	 *
	 * \param _ui32Format The format (MX_EXPORT_FORMAT).
	 * \param _vRecords The records to include.
	 * \return Returns the text.
	 **/
	CSecureWString CPeRichHeaderPage::ExportText( uint32_t _ui32Format, const std::vector<size_t> &_vRecords ) const {
		const auto & vEntries = m_rhRich.Entries();
		const std::vector<CSecureWString> vHeader = { _DEC_WS_70659EFF__, _DEC_WS_1CF73D31_Product, _DEC_WS_80C191EF_Tool, _DEC_WS_FF3A7B97_Category, _DEC_WS_C093FBBC_Toolset, _DEC_WS_0984BFD8_Tool_Version, _DEC_WS_FB9E4E8D_Product_ID, _DEC_WS_7C61DDDF_Build, _DEC_WS_44186B66_Count,
			_DEC_WS_2EC7B25E_Share, _DEC_WS_7969045A_Comp_ID, _DEC_WS_7A0DC64C_File_Offset };
		auto fCells = [&]( size_t _sRec ) {
			const R::MX_ENTRY & eE = vEntries[_sRec];
			const std::vector<CSecureWString> vC = RecordCells( _sRec );
			return std::vector<CSecureWString>( { vC[8], vC[0], vC[1], CSecureWString( R::CategoryName( R::Category( eE.ProdId() ) ) ), vC[2],
				CSecureWString( R::ToolVersion( eE.ProdId(), eE.Build() ) ), vC[7], vC[3], CSecureWString( std::to_wstring( eE.ui32Count ) ), vC[5], vC[6], Hex8( eE.ui64Offset ) } );
		};
		CSecureWString swsRet;
		switch ( _ui32Format ) {
			case MX_EF_CSV : {}
			case MX_EF_TSV : {
				const wchar_t wcSep = _ui32Format == MX_EF_TSV ? L'\t' : L',';
				swsRet = Joined( vHeader, wcSep );
				AppendCrLf( swsRet );
				for ( size_t sRec : _vRecords ) {
					if ( sRec >= vEntries.size() ) { continue; }
					swsRet += Joined( fCells( sRec ), wcSep );
					AppendCrLf( swsRet );
				}
				break;
			}
			case MX_EF_JSON : {
				const CSecureWString swsNl( 1, L'\n' );
				auto fKey = [&]( const CSecureWString &_swsIndent, const CSecureWString &_swsKey, const CSecureWString &_swsValue, bool _bComma ) {
					swsRet += _swsIndent + JsonString( _swsKey ) + _DEC_WS_5F1EEC4E___ + _swsValue + (_bComma ? CSecureWString( 1, L',' ) : CSecureWString()) + swsNl;
				};
				const CSecureWString swsI1( 2, L' ' ), swsI3( 6, L' ' );
				swsRet = CSecureWString( 1, L'{' ) + swsNl;
				fKey( swsI1, _DEC_WS_8C9F3610_file, JsonString( m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring() ), true );
				fKey( swsI1, _DEC_WS_FDBCAE17_present, m_rhRich.Present() ? _DEC_WS_FDFC4C8D_true : _DEC_WS_2BCD6830_false, true );
				fKey( swsI1, _DEC_WS_590ACAD0_offset, CSecureWString( std::to_wstring( m_rhRich.Offset() ) ), true );
				fKey( swsI1, _DEC_WS_F7C0246A_size, CSecureWString( std::to_wstring( m_rhRich.Size() ) ), true );
				fKey( swsI1, _DEC_WS_8A90ABA9_key, JsonString( CPeFormat::Hex( m_rhRich.Key(), 8 ) ), true );
				fKey( swsI1, _DEC_WS_DE6FDF9A_checksum, JsonString( CPeFormat::Hex( m_rhRich.Checksum(), 8 ) ), true );
				fKey( swsI1, _DEC_WS_F477E809_checksumValid, m_rhRich.ChecksumValid() ? _DEC_WS_FDFC4C8D_true : _DEC_WS_2BCD6830_false, true );
				fKey( swsI1, _DEC_WS_E2951350_richHash, JsonString( m_swsMd5 ), true );
				fKey( swsI1, _DEC_WS_5CC814F7_sha256, JsonString( m_swsSha256 ), true );
				swsRet += swsI1 + JsonString( _DEC_WS_9C9D5846_records ) + _DEC_WS_BF80158A____ + swsNl;
				size_t sDone = 0, sTotal = 0;
				for ( size_t sRec : _vRecords ) { sTotal += sRec < vEntries.size() ? 1 : 0; }
				for ( size_t sRec : _vRecords ) {
					if ( sRec >= vEntries.size() ) { continue; }
					const R::MX_ENTRY & eE = vEntries[sRec];
					bool bExact = false;
					const std::wstring wsSet = R::ToolsetName( eE.ProdId(), eE.Build(), bExact );
					swsRet += CSecureWString( 4, L' ' ) + CSecureWString( 1, L'{' ) + swsNl;
					fKey( swsI3, _DEC_WS_80736701_index, CSecureWString( std::to_wstring( sRec + 1 ) ), true );
					fKey( swsI3, _DEC_WS_D2192A48_compId, JsonString( CPeFormat::Hex( eE.ui32CompId, 8 ) ), true );
					fKey( swsI3, _DEC_WS_36799605_productId, CSecureWString( std::to_wstring( eE.ProdId() ) ), true );
					fKey( swsI3, _DEC_WS_BDA0F2DB_build, CSecureWString( std::to_wstring( eE.Build() ) ), true );
					fKey( swsI3, _DEC_WS_85D94462_count, CSecureWString( std::to_wstring( eE.ui32Count ) ), true );
					fKey( swsI3, _DEC_WS_D34A04AD_product, JsonString( R::ProductName( eE.ProdId() ) ), true );
					fKey( swsI3, _DEC_WS_20F33ED1_tool, JsonString( R::ToolName( eE.ProdId() ) ), true );
					fKey( swsI3, _DEC_WS_064C19C1_category, JsonString( R::CategoryName( R::Category( eE.ProdId() ) ) ), true );
					fKey( swsI3, _DEC_WS_0F2EC220_toolset, JsonString( wsSet ), true );
					fKey( swsI3, _DEC_WS_00D9FAAD_toolsetExact, bExact ? _DEC_WS_FDFC4C8D_true : _DEC_WS_2BCD6830_false, true );
					fKey( swsI3, _DEC_WS_BF1CD3C3_version, JsonString( R::ToolVersion( eE.ProdId(), eE.Build() ) ), true );
					fKey( swsI3, _DEC_WS_7E1D934D_fileOffset, CSecureWString( std::to_wstring( eE.ui64Offset ) ), false );
					++sDone;
					swsRet += CSecureWString( 4, L' ' ) + CSecureWString( 1, L'}' ) + (sDone < sTotal ? CSecureWString( 1, L',' ) : CSecureWString()) + swsNl;
				}
				swsRet += swsI1 + CSecureWString( 1, L']' ) + CSecureWString( 1, L',' ) + swsNl;
				swsRet += swsI1 + JsonString( _DEC_WS_D4134381_findings ) + _DEC_WS_BF80158A____ + swsNl;
				const auto & vFind = m_rhRich.Findings();
				for ( size_t I = 0; I < vFind.size(); ++I ) {
					swsRet += CSecureWString( 4, L' ' ) + CSecureWString( 1, L'{' ) + _DEC_WS_E96CCF45__ + JsonString( _DEC_WS_F660D16B_severity ) + _DEC_WS_5F1EEC4E___ + JsonString( SeverityName( vFind[I].ui8Severity ) ) + _DEC_WS_43865999___ +
						JsonString( _DEC_WS_3B8BA7C7_text ) + _DEC_WS_5F1EEC4E___ + JsonString( vFind[I].wsText ) + _DEC_WS_E96CCF45__ + CSecureWString( 1, L'}' ) + (I + 1 < vFind.size() ? CSecureWString( 1, L',' ) : CSecureWString()) + swsNl;
				}
				swsRet += swsI1 + CSecureWString( 1, L']' ) + swsNl + CSecureWString( 1, L'}' ) + swsNl;
				break;
			}
			default : {
				swsRet = _DEC_WS_17E6C914_Rich_Header;
				AppendCrLf( swsRet );
				if ( !m_rhRich.Present() ) {
					swsRet += _DEC_WS_60F5436A_This_file_has_no_Rich_header_;
					AppendCrLf( swsRet );
					for ( const auto & aF : m_rhRich.Findings() ) {
						swsRet += CSecureWString( aF.wsText );
						AppendCrLf( swsRet );
					}
					return swsRet;
				}
				auto fLine = [&]( const CSecureWString &_swsLabel, const CSecureWString &_swsValue ) {
					swsRet += _swsLabel + _DEC_WS_5F1EEC4E___ + _swsValue;
					AppendCrLf( swsRet );
				};
				fLine( _DEC_WS_A7E8EB9D_Location, Hex8( m_rhRich.Offset() ) + EnDash() + Hex8( m_rhRich.RichOffset() + 8 ) );
				fLine( _DEC_WS_57F28B54_Size, Bytes( m_rhRich.Size() ) );
				fLine( _DEC_WS_532061DA_Records, CPeFormat::Dec( vEntries.size() ) );
				fLine( _DEC_WS_7DA7F56F_Objects, CPeFormat::Dec( m_rhRich.ObjectCount() ) );
				fLine( _DEC_WS_E4688139_XOR_key, CPeFormat::Hex( m_rhRich.Key(), 8 ) );
				fLine( _DEC_WS_2719BDCC_Checksum, CPeFormat::Hex( m_rhRich.Checksum(), 8 ) + (m_rhRich.ChecksumValid() ? _DEC_WS_6CFAF43E___valid_ : _DEC_WS_5FFB13C2___mismatch_) );
				fLine( _DEC_WS_C093FBBC_Toolset, NewestToolset().size() ? NewestToolset() : CPeFormat::Dash() );
				fLine( _DEC_WS_474A5220_Rich_header_hash, m_swsMd5 );
				fLine( _DEC_WS_11F5C49E_SHA_256, m_swsSha256 );
				AppendCrLf( swsRet );
				swsRet += Joined( vHeader, L'\t' );
				AppendCrLf( swsRet );
				for ( size_t sRec : _vRecords ) {
					if ( sRec >= vEntries.size() ) { continue; }
					swsRet += Joined( fCells( sRec ), L'\t' );
					AppendCrLf( swsRet );
				}
				if ( m_rhRich.Findings().size() ) {
					AppendCrLf( swsRet );
					swsRet += _DEC_WS_2D6521D7_Findings;
					AppendCrLf( swsRet );
					for ( const auto & aF : m_rhRich.Findings() ) {
						swsRet += SeverityName( aF.ui8Severity ) + _DEC_WS_5F1EEC4E___ + CSecureWString( aF.wsText );
						AppendCrLf( swsRet );
					}
				}
			}
		}
		return swsRet;
	}

	/**
	 * Asks for a file and exports records.
	 *
	 * \param _vRecords The records to include.
	 **/
	void CPeRichHeaderPage::Export( const std::vector<size_t> &_vRecords ) {
		if ( !m_rhRich.Present() ) { return; }
		std::wstring wsName = m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring();
		const size_t sSlash = wsName.find_last_of( std::wstring( { L'\\', L'/' } ) );
		if ( sSlash != std::wstring::npos ) { wsName = wsName.substr( sSlash + 1 ); }
		wsName += _DEC_WS_1F85656F__Rich_Header;
		bool bFailed = false;
		const std::wstring wsPath = SaveTextFile( Wnd(), { { _DEC_WS_EE57A1D5_CSV____csv_, _DEC_WS_FA5B93F0___csv }, { _DEC_WS_EC1D9B45_Tab_separated_text____tsv_, _DEC_WS_E3322605___tsv }, { _DEC_WS_A8C628DB_JSON____json_, _DEC_WS_2347ECCF___json },
			{ _DEC_WS_A5D94803_Text_report____txt_, _DEC_WS_EEC89EE2___txt } }, { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv, _DEC_WS_F2909C21__json, _DEC_WS_82DF8146__txt }, wsName, [&]( uint32_t _ui32Format ) {
				return Utf8( ExportText( _ui32Format, _vRecords ), _ui32Format != MX_EF_JSON );
			}, bFailed );
		if ( wsPath.empty() ) { return; }
		if ( bFailed ) { SetMessage( _DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ), true ); }
		else { SetMessage( _DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( _vRecords.size() ) + (_vRecords.size() == 1 ? _DEC_WS_2A507174__record_to_ : _DEC_WS_E26018A4__records_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Selects a range in Deus Hex Machina.
	 *
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The size.
	 **/
	void CPeRichHeaderPage::RangeInHex( uint64_t _ui64Offset, uint64_t _ui64Size ) {
		if ( m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) ); }
	}

	/**
	 * Copies text to the clipboard and reports it.
	 *
	 * \param _swsText The text.
	 * \param _swsWhat What was copied.
	 **/
	void CPeRichHeaderPage::Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
		if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Sets the message shown under the record table.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeRichHeaderPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		Layout();
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeRichHeaderPage::ContentWidth() const {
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
	int CPeRichHeaderPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
			COLORREF													crColor;
		};
		const CSecureWString swsDash = CPeFormat::Dash();
		std::vector<MX_PART> vParts;
		if ( m_rhRich.Present() ) {
			const size_t sLink = m_rhRich.LinkerEntry();
			const CSecureWString swsSet = NewestToolset();
			vParts = {
				{ _DEC_WS_9A17312D_Location_, Hex8( m_rhRich.Offset() ) + EnDash() + Hex8( m_rhRich.RichOffset() + 8 ), cColors.crText },
				{ _DEC_WS_785F5159_Size_, Bytes( m_rhRich.Size() ), cColors.crText },
				{ _DEC_WS_725B2D94_Records_, CPeFormat::Dec( m_rhRich.Entries().size() ), cColors.crText },
				{ _DEC_WS_C97EED03_Objects_, CPeFormat::Dec( m_rhRich.ObjectCount() ), cColors.crText },
				{ _DEC_WS_4BEFD6B6_XOR_key_, CPeFormat::Hex( m_rhRich.Key(), 8 ), cColors.crText },
				{ _DEC_WS_86FBA119_Checksum_, m_rhRich.ChecksumValid() ? _DEC_WS_4DC61AFB_Valid : _DEC_WS_F85B4C14_Mismatch, m_rhRich.ChecksumValid() ? cColors.crGood : cColors.crBad },
				{ _DEC_WS_6E00ECC2_Linker_, sLink != SIZE_MAX ? CSecureWString( R::ToolVersion( m_rhRich.Entries()[sLink].ProdId(), m_rhRich.Entries()[sLink].Build() ) ) : swsDash, cColors.crText },
				{ _DEC_WS_A8C050DC_Built_with_, swsSet.size() ? swsSet : swsDash, cColors.crText },
			};
		}
		else {
			vParts = {
				{ _DEC_WS_C17E3D17_Rich_header_, _DEC_WS_FBBC5D1E_Not_present, cColors.crSubtle },
				{ _DEC_WS_D75447F4_PE_header__e_lfanew__, Hex8( m_rhRich.PeOffset() ), cColors.crText },
			};
		}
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
	int CPeRichHeaderPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeRichHeaderPage::ControlText( const CWidget * _pwControl ) {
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
	 * Gets the color of a category.
	 *
	 * \param _ui8Category The category (CPeRichHeader::MX_CATEGORY).
	 * \return Returns the color.
	 **/
	COLORREF CPeRichHeaderPage::CategoryColor( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case R::MX_C_C : { return RGB( 0x3B, 0x82, 0xF6 ); }
			case R::MX_C_CPP : { return RGB( 0x8B, 0x5C, 0xF6 ); }
			case R::MX_C_LTCG : { return RGB( 0x14, 0xB8, 0xA6 ); }
			case R::MX_C_PGO : { return RGB( 0xF5, 0x9E, 0x0B ); }
			case R::MX_C_ASSEMBLER : { return RGB( 0xE5, 0x53, 0x4B ); }
			case R::MX_C_RESOURCES : { return RGB( 0xEC, 0x48, 0x99 ); }
			case R::MX_C_IMPORT_LIBRARIES : { return RGB( 0x64, 0x74, 0x8B ); }
			case R::MX_C_IMPORTS : { return RGB( 0x9C, 0xA3, 0xAF ); }
			case R::MX_C_LINKER : { return RGB( 0x22, 0xC5, 0x5E ); }
			default : { return RGB( 0xA8, 0xA2, 0x9E ); }
		}
	}

	/**
	 * Draws the control.
	 **/
	void CPeRichHeaderPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_17E6C914_Rich_Header;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = _DEC_WS_625C00A6_Microsoft_linker_metadata;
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
		fCard( m_rMessageCard );
		fCard( m_rToolCard );
		fCard( m_rListCard );
		fCard( m_rTabCard );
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
	CWidget::LSW_HANDLED CPeRichHeaderPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeRichHeaderPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			const bool bSel = m_sSel < m_rhRich.Entries().size();
			switch ( _wId ) {
				case MX_CI_HEADER_IN_HEX : {
					if ( m_rhRich.Present() ) { RangeInHex( m_rhRich.Offset(), m_rhRich.Size() ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT : {
					std::vector<size_t> vAll( m_rhRich.Entries().size() );
					for ( size_t I = 0; I < vAll.size(); ++I ) { vAll[I] = I; }
					Export( vAll );
					return LSW_H_HANDLED;
				}
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsFilter = Lower( ControlText( m_pwFilter ) );
						while ( m_wsFilter.size() && m_wsFilter.back() == L' ' ) { m_wsFilter.pop_back(); }
						while ( m_wsFilter.size() && m_wsFilter.front() == L' ' ) { m_wsFilter.erase( m_wsFilter.begin() ); }
						FillRecords();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CATEGORY : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Sel = fSel( m_pwCategory, R::MX_C_TOTAL, 0 );
						m_ui32Category = ui32Sel == 0 ? uint32_t( R::MX_C_TOTAL ) : ui32Sel - 1;
						FillRecords();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_GROUP : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Grouping = fSel( m_pwGroup, MX_G_CATEGORY, MX_G_NONE );
						m_sCollapsed.clear();
						FillRecords();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_RECORD_IN_HEX : {
					if ( bSel ) { RangeInHex( m_rhRich.Entries()[m_sSel].ui64Offset, 8 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_COMPID : {
					if ( bSel ) { Copy( CPeFormat::Hex( m_rhRich.Entries()[m_sSel].ui32CompId, 8 ), _DEC_WS_183E39AC_comp_id ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_HASH : {
					Copy( m_swsMd5, _DEC_WS_474A5220_Rich_header_hash );
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_SHA256 : {
					Copy( m_swsSha256, _DEC_WS_11F5C49E_SHA_256 );
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_SIGNATURE : {
					Copy( m_swsSignature, _DEC_WS_11D67179_comp_id_signature );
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
	CWidget::LSW_HANDLED CPeRichHeaderPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeRichHeaderPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
