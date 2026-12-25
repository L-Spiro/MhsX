#include "MXPeStringsPage.h"
#include "MXPeFormat.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		typedef CPeStrings												S;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													Grouped( uint64_t _ui64Value ) {
			CSecureWString swsNum = CPeFormat::Dec( _ui64Value );
			for ( size_t I = swsNum.size(); I > 3; I -= 3 ) { swsNum.insert( swsNum.begin() + (I - 3), L',' ); }
			return swsNum;
		}

		wchar_t															Fold( wchar_t _wcC ) {
			if ( _wcC >= L'A' && _wcC <= L'Z' ) { return wchar_t( _wcC + 32 ); }
			if ( _wcC < 0x80 ) { return _wcC; }
			if ( (_wcC >= 0xC0 && _wcC <= 0xDE && _wcC != 0xD7) || (_wcC >= 0x410 && _wcC <= 0x42F) ) { return wchar_t( _wcC + 32 ); }
			if ( _wcC >= 0x391 && _wcC <= 0x3A9 ) { return wchar_t( _wcC + 32 ); }
			if ( _wcC >= 0x100 && _wcC <= 0x17F && (_wcC & 1) == 0 ) { return wchar_t( _wcC + 1 ); }
			return _wcC;
		}

	}

	// == CPeStringsPreview.
	/**
	 * Sets what is drawn.
	 *
	 * \param _dData The data.
	 **/
	void CPeStringsPreview::SetData( const MX_DATA &_dData ) {
		m_dData = _dData;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed to draw everything.
	 *
	 * \param _iWidth The width.
	 * \return Returns the height in pixels.
	 **/
	int CPeStringsPreview::PreferredHeight( int _iWidth ) const {
		HDC hDc = ::GetDC( Wnd() );
		if ( !hDc ) { return Scale( 100 ); }
		const int iRet = Render( hDc, _iWidth, false );
		::ReleaseDC( Wnd(), hDc );
		return iRet;
	}

	/**
	 * Measures or draws wrapped text.
	 *
	 * \param _hDc The device context.
	 * \param _wsText The text.
	 * \param _rRect The rectangle (its height is ignored when measuring).
	 * \param _fFont The font.
	 * \param _crColor The color.
	 * \param _bDraw True to draw.
	 * \return Returns the height of the text.
	 **/
	int CPeStringsPreview::Wrapped( HDC _hDc, const std::wstring &_wsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, bool _bDraw ) const {
		if ( _wsText.empty() || !_hDc ) { return FontHeight( _fFont ); }
		LSW_SELECTOBJECT soFont( _hDc, Font( _fFont ) );
		RECT rCalc = { _rRect.left, _rRect.top, _rRect.right, _rRect.top + 10 };
		::DrawTextW( _hDc, _wsText.c_str(), int( _wsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_CALCRECT );
		const int iH = std::max( int( rCalc.bottom - rCalc.top ), FontHeight( _fFont ) );
		if ( _bDraw ) {
			LSW_SETTEXTCOLOR stcColor( _hDc, _crColor );
			LSW_SETBKMODE sbmMode( _hDc, TRANSPARENT );
			RECT rDraw = { _rRect.left, _rRect.top, _rRect.right, _rRect.top + iH };
			::DrawTextW( _hDc, _wsText.c_str(), int( _wsText.size() ), &rDraw, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX );
		}
		return iH;
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context (used for measuring when _bDraw is false).
	 * \param _iWidth The width.
	 * \param _bDraw True to draw.
	 * \return Returns the height of the content.
	 **/
	int CPeStringsPreview::Render( HDC _hDc, int _iWidth, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const int iMonoH = FontHeight( MX_F_MONO );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( _bDraw ) { Text( _hDc, _swsText.c_str(), _rRect, _fFont, _crColor, _uiFormat ); }
		};
		if ( !m_dData.bValid ) {
			const int iH = iSmallH * 2 + Scale( 8 );
			fText( m_dData.swsMessage, LSW_RECT( 0, 0, _iWidth, iH ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return iH;
		}
		int iY = 0;
		const int iPad = Scale( 10 );
		std::wstring wsVisible;
		wsVisible.reserve( m_dData.wsText.size() + 8 );
		for ( wchar_t wcC : m_dData.wsText ) {
			switch ( wcC ) {
				case L'\t' : { wsVisible.push_back( wchar_t( 0x2409 ) ); break; }
				case L'\r' : { wsVisible.push_back( wchar_t( 0x240D ) ); break; }
				case L'\n' : {
					wsVisible.push_back( wchar_t( 0x240A ) );
					wsVisible.push_back( L'\r' );
					wsVisible.push_back( L'\n' );
					break;
				}
				default : { wsVisible.push_back( wcC < 0x20 ? wchar_t( 0x2400 + wcC ) : wcC ); }
			}
		}
		if ( m_dData.bTextTruncated ) { wsVisible.push_back( wchar_t( 0x2026 ) ); }
		fText( _DEC_WS_9BB908F9_Text, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
		iY += iBoldH + Scale( 6 );
		{
			const LSW_RECT rInner( iPad, iY + iPad, _iWidth - iPad, iY + iPad );
			const int iTextH = Wrapped( _hDc, wsVisible, rInner, MX_F_MONO, cColors.crText, false );
			const LSW_RECT rBox( 0, iY, _iWidth, iY + iTextH + iPad * 2 );
			if ( _bDraw ) {
				FillRoundRect( _hDc, rBox, Scale( 5 ), cColors.crPanel, cColors.crBorder, true );
				Wrapped( _hDc, wsVisible, rInner, MX_F_MONO, cColors.crText, true );
			}
			iY = rBox.bottom + Scale( 14 );
		}
		const std::wstring wsLiteral = (m_dData.ui8Encoding == S::MX_E_UTF16 ? std::wstring( 1, L'L' ) : std::wstring()) + std::wstring( 1, L'"' ) + S::Escape( m_dData.wsText ) +
			std::wstring( 1, L'"' ) + (m_dData.bTextTruncated ? std::wstring( 1, wchar_t( 0x2026 ) ) : std::wstring());
		fText( _DEC_WS_F4B0BBAC_C_literal, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
		iY += iBoldH + Scale( 6 );
		iY += Wrapped( _hDc, wsLiteral, LSW_RECT( 0, iY, _iWidth, iY ), MX_F_MONO, cColors.crSubtle, _bDraw ) + Scale( 16 );

		fText( _DEC_WS_70586CCA_Bytes, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
		if ( _bDraw ) {
			const CSecureWString swsNote = _DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( m_dData.ui64Base + m_dData.sStringStart, 8 ) + CPeFormat::Dot() + CPeFormat::Dec( m_dData.sStringSize ) +
				_DEC_WS_C1D51046__bytes + CPeFormat::Dot() + _DEC_WS_296E023E_16_bytes_of_context_on_each_side;
			const int iTitleW = TextWidth( _hDc, _DEC_WS_70586CCA_Bytes.c_str(), MX_F_BOLD );
			fText( swsNote, LSW_RECT( iTitleW + Scale( 10 ), iY, _iWidth, iY + iBoldH ), MX_F_SMALL, cColors.crSubtle, uiLine );
		}
		iY += iBoldH + Scale( 8 );
		const int iChip = std::max( Scale( 20 ), iMonoH + Scale( 4 ) );
		const int iStep = iChip + Scale( 2 );
		const int iLabelW = TextWidth( _hDc, _DEC_WS_6528D9E9_0x00000000.c_str(), MX_F_MONO ) + Scale( 12 );
		const int iAsciiW = TextWidth( _hDc, _DEC_WS_A2006B64_0000000000000000.c_str(), MX_F_MONO ) + Scale( 16 );
		uint32_t ui32PerRow = 16;
		bool bAscii = true;
		if ( iLabelW + iStep * 16 + Scale( 6 ) + iAsciiW > _iWidth ) {
			if ( iLabelW + iStep * 16 + Scale( 6 ) <= _iWidth ) { bAscii = false; }
			else {
				ui32PerRow = 8;
				bAscii = iLabelW + iStep * 8 + Scale( 6 ) + iAsciiW / 2 <= _iWidth;
			}
		}
		const uint64_t ui64First = m_dData.ui64Base - (m_dData.ui64Base % ui32PerRow);
		const uint64_t ui64End = m_dData.ui64Base + m_dData.vBytes.size();
		const COLORREF crString = cColors.crAccent;
		const COLORREF crTerm = cColors.crDisabled;
		for ( uint64_t ui64Row = ui64First; ui64Row < ui64End; ui64Row += ui32PerRow ) {
			if ( _bDraw ) {
				fText( CPeFormat::Hex( ui64Row, 8 ), LSW_RECT( 0, iY, iLabelW, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
				CSecureWString swsAscii;
				for ( uint32_t I = 0; I < ui32PerRow; ++I ) {
					const uint64_t ui64Off = ui64Row + I;
					if ( ui64Off < m_dData.ui64Base || ui64Off >= ui64End ) {
						swsAscii.push_back( L' ' );
						continue;
					}
					const size_t sIdx = size_t( ui64Off - m_dData.ui64Base );
					const bool bIn = sIdx >= m_dData.sStringStart && sIdx < m_dData.sStringStart + m_dData.sStringSize;
					const bool bTerm = !bIn && sIdx >= m_dData.sStringStart + m_dData.sStringSize && sIdx < m_dData.sStringStart + m_dData.sStringSize + m_dData.sTerminator;
					const int iX = iLabelW + int( I ) * iStep + (I >= ui32PerRow / 2 ? Scale( 6 ) : 0);
					LSW_RECT rChip( iX, iY, iX + iChip, iY + iChip );
					const COLORREF crKind = bIn ? crString : (bTerm ? crTerm : cColors.crSubtle);
					FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crKind, bIn ? 0.24 : 0.06 ), Blend( cColors.crBack, crKind, bIn ? 0.5 : 0.2 ), true );
					const uint8_t ui8B = m_dData.vBytes[sIdx];
					fText( CSecureWString( CPeFormat::Hex( ui8B, 2 ).substr( 2 ) ), rChip, MX_F_MONO, bIn ? cColors.crText : cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					swsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
				}
				if ( bAscii ) {
					const int iAx = iLabelW + int( ui32PerRow ) * iStep + Scale( 14 );
					fText( swsAscii, LSW_RECT( iAx, iY, _iWidth, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
				}
			}
			iY += iStep;
		}
		iY += Scale( 6 );
		if ( _bDraw ) {
			int iX = 0;
			const int iDot = Scale( 8 );
			const std::pair<COLORREF, CSecureWString> pLegend[3] = { { crString, _DEC_WS_9912B79F_String }, { crTerm, _DEC_WS_C460914B_Terminator }, { cColors.crSubtle, _DEC_WS_2DE0BCE2_Context } };
			for ( auto & aItem : pLegend ) {
				const int iTextW = TextWidth( _hDc, aItem.second.c_str(), MX_F_SMALL );
				const int iDotY = iY + (iSmallH - iDot) / 2;
				FillRoundRect( _hDc, LSW_RECT( iX, iDotY, iX + iDot, iDotY + iDot ), iDot / 2, aItem.first, aItem.first, false );
				fText( aItem.second, LSW_RECT( iX + iDot + Scale( 6 ), iY, iX + iDot + Scale( 6 ) + iTextW, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iX += iDot + Scale( 6 ) + iTextW + Scale( 16 );
			}
		}
		return iY + iSmallH;
	}

	// == CPeStringsPage.
	CPeStringsPage::~CPeStringsPage() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Sets the PE file.  The scan starts the first time EnsureScanned() is called.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeStringsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_wsPath = m_ppoPeObject->GetPath();
			if ( !m_ptList && !CreateChildren() ) { return false; }
			FillLocations();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Starts the scan if it has not been started yet.
	 **/
	void CPeStringsPage::EnsureScanned() {
		if ( m_bStarted ) { return; }
		StartScan();
	}

	/**
	 * Gets the number of strings that pass the default filters (for the page badge).
	 *
	 * \return Returns the count, or SIZE_MAX if no scan has finished.
	 **/
	size_t CPeStringsPage::BadgeCount() const {
		return m_bHaveResult ? m_sBaselineCount : SIZE_MAX;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the scan or the selected string.
	 **/
	CSecureWString CPeStringsPage::StatusText() const {
		if ( m_spJob ) {
			const uint64_t ui64Total = std::max<uint64_t>( m_spJob->ui64Total, 1 );
			return _DEC_WS_10E0DB37_Scanning_for_strings + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( std::min<uint64_t>( m_spJob->aui64Progress * 100 / ui64Total, 100 ) ) + _DEC_WS_99063BCA__;
		}
		if ( !m_bHaveResult ) { return CSecureWString(); }
		CSecureWString swsRet = Grouped( m_vFiltered.size() ) + _DEC_WS_CA3410D6__of_ + Grouped( m_rResult.vStrings.size() ) + _DEC_WS_B5A208B4__strings;
		if ( m_sSelString < m_rResult.vStrings.size() ) {
			const S::MX_STRING & sString = m_rResult.vStrings[m_sSelString];
			swsRet += CPeFormat::Dot() + CPeFormat::Hex( sString.ui64Offset, 8 ) + CPeFormat::Dot() + CSecureWString( S::EncodingName( sString.ui8Encoding ) ) + CPeFormat::Dot() +
				Grouped( sString.ui32Chars ) + (sString.ui32Chars == 1 ? _DEC_WS_AA59509A__char : _DEC_WS_0B7EEC01__chars) + CPeFormat::Dot() + CSecureWString( S::CategoryName( sString.ui8Category ) );
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary and the shown strings.
	 **/
	CSecureWString CPeStringsPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_7B275369_Strings;
		AppendCrLf( swsRet );
		if ( !m_bHaveResult ) {
			swsRet += m_spJob ? (_DEC_WS_5528AAAA_Scanning + Ellipsis()) : _DEC_WS_29719871_Not_scanned_;
			AppendCrLf( swsRet );
			return swsRet;
		}
		swsRet += Grouped( m_vFiltered.size() ) + _DEC_WS_CA3410D6__of_ + Grouped( m_rResult.vStrings.size() ) + _DEC_WS_0EE331A7__strings_match_the_filters_;
		AppendCrLf( swsRet );
		AppendCrLf( swsRet );
		const CSecureWString swsTitles[6] = { m_ui32AddressMode == MX_AM_RVA ? _DEC_WS_7D43A818_RVA : (m_ui32AddressMode == MX_AM_PREFERRED_VA ? _DEC_WS_6CA0D601_Preferred_VA : _DEC_WS_7A0DC64C_File_Offset), _DEC_WS_913E9B19_Encoding,
			_DEC_WS_06D19B84_Length, _DEC_WS_A7E8EB9D_Location, _DEC_WS_FF3A7B97_Category, _DEC_WS_9912B79F_String };
		for ( size_t I = 0; I < 6; ++I ) {
			if ( I ) { swsRet.push_back( L'\t' ); }
			swsRet += swsTitles[I];
		}
		AppendCrLf( swsRet );
		const size_t sCount = std::min( m_vFiltered.size(), MX_MAX_ROWS );
		for ( size_t I = 0; I < sCount; ++I ) {
			const S::MX_STRING & sString = m_rResult.vStrings[m_vFiltered[I]];
			swsRet += AddressText( sString ) + CSecureWString( 1, L'\t' ) + CSecureWString( S::EncodingName( sString.ui8Encoding ) ) + CSecureWString( 1, L'\t' ) + CPeFormat::Dec( sString.ui32Chars ) + CSecureWString( 1, L'\t' ) +
				LocationName( sString.ui16Location ) + CSecureWString( 1, L'\t' ) + CSecureWString( S::CategoryName( sString.ui8Category ) ) + CSecureWString( 1, L'\t' ) +
				DisplayText( S::Text( m_rResult, sString ), (sString.ui8Flags & S::MX_SF_TRUNCATED) != 0 );
			AppendCrLf( swsRet );
		}
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeStringsPage::CreateChildren() {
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
		auto fCheck = [&]( WORD _wId, const CSecureWString &_swsText, bool _bChecked ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_CHECK, _wId, BS_AUTOCHECKBOX, 0 );
			if ( pwRet ) {
				::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() );
				::SendMessageW( pwRet->Wnd(), BM_SETCHECK, _bChecked ? BST_CHECKED : BST_UNCHECKED, 0 );
			}
			return pwRet;
		};
		auto fColumns = [&]( CPeTable * _ptTable, const std::vector<CSecureWString> &_vTitles, const std::vector<int> &_vWidths, size_t _sStretch, const std::vector<size_t> &_vMono ) {
			std::vector<CPeTable::MX_COLUMN> vColumns( _vTitles.size() );
			for ( size_t I = 0; I < vColumns.size(); ++I ) {
				vColumns[I].swsTitle = _vTitles[I];
				vColumns[I].iWidth = I < _vWidths.size() ? _vWidths[I] : 100;
				vColumns[I].bMono = std::find( _vMono.begin(), _vMono.end(), I ) != _vMono.end();
			}
			if ( _sStretch < vColumns.size() ) { vColumns[_sStretch].bStretch = true; }
			_ptTable->SetColumns( vColumns );
		};

		m_pwScanOptions = fButton( MX_CI_SCAN_OPTIONS, _DEC_WS_2810F5E1_Scan_Options + Ellipsis() );
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwCase = fCheck( MX_CI_CASE, _DEC_WS_2DB85CB8_Match_case, m_bCase );
		m_pwCategory = fNative( LSW_LT_COMBOBOX, MX_CI_CATEGORY, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwEncoding = fNative( LSW_LT_COMBOBOX, MX_CI_ENCODING, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwLocation = fNative( LSW_LT_COMBOBOX, MX_CI_LOCATION, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwSource = fNative( LSW_LT_COMBOBOX, MX_CI_SOURCE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwMinLength = fNative( LSW_LT_COMBOBOX, MX_CI_MIN_LENGTH, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwHideNoise = fCheck( MX_CI_HIDE_NOISE, _DEC_WS_1E6024E9_Hide_likely_noise, m_bHideNoise );
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwScanOptions || !m_pwFilter || !m_pwCase || !m_pwCategory || !m_pwEncoding || !m_pwLocation || !m_pwSource || !m_pwMinLength || !m_pwHideNoise || !m_pwAddresses ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_BB1EE674_Filter_strings + Ellipsis();
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		{
			std::vector<CSecureWString> vCats = { _DEC_WS_EBF98CA5_All_categories, _DEC_WS_08AF4225_Interesting_only };
			for ( uint8_t I = 0; I < S::MX_C_TOTAL; ++I ) { vCats.push_back( CSecureWString( S::CategoryName( I ) ) ); }
			fItems( m_pwCategory, vCats, m_ui32Category );
		}
		fItems( m_pwEncoding, { _DEC_WS_4CA8E757_All_encodings, _DEC_WS_266E1849_ASCII, _DEC_WS_0E813C50_UTF_8, _DEC_WS_7D255E5B_UTF_16LE }, m_ui32Encoding );
		fItems( m_pwSource, { _DEC_WS_BB8A3957_All_sources, _DEC_WS_9965222F_Inside_structures, _DEC_WS_5553935C_Structure_names, _DEC_WS_8C6D258C_Unattributed }, m_ui32Source );
		{
			std::vector<CSecureWString> vLens;
			static const uint32_t s_ui32Lens[] = { 3, 4, 5, 6, 8, 10, 12, 16, 24, 32, 64 };
			uint32_t ui32Sel = 0;
			for ( size_t I = 0; I < std::size( s_ui32Lens ); ++I ) {
				vLens.push_back( CPeFormat::Dec( s_ui32Lens[I] ) );
				if ( s_ui32Lens[I] == m_ui32MinLength ) { ui32Sel = uint32_t( I ); }
			}
			fItems( m_pwMinLength, vLens, ui32Sel );
		}
		fItems( m_pwAddresses, { _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_7D43A818_RVA, _DEC_WS_6CA0D601_Preferred_VA }, m_ui32AddressMode );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		m_ptList->SetSortable( true );
		m_ptList->SetMultiSelect( true );
		m_ptList->SetEmptyText( _DEC_WS_04A77285_No_strings_match_the_filters_ );
		m_ptList->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelString = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptList->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelString = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_STRING_IN_HEX, nullptr );
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ListMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );

		m_pwButtons[0] = fButton( MX_CI_STRING_IN_HEX, _DEC_WS_07E02B22_String_in_Hex );
		m_pwButtons[1] = fButton( MX_CI_FIND_REFERENCES, _DEC_WS_774D9475_Find_References );
		m_pwButtons[2] = fButton( MX_CI_COPY_STRING, _DEC_WS_A010F731_Copy_String );
		if ( !m_pwButtons[0] || !m_pwButtons[1] || !m_pwButtons[2] ) { return false; }

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_BD9B3216_Details, _DEC_WS_763816AC_Preview, _DEC_WS_D0432E4C_References, _DEC_WS_AD8E88F2_Statistics } );
		m_ptsTabs->SetSelected( MX_IT_DETAILS, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_pspPreview = new( std::nothrow ) CPeStringsPreview( ChildLayout( MX_CI_PREVIEW ), this );
		m_ptReferences = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_REFERENCES, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptStatistics = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_STATISTICS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwGoToOrigin = fButton( MX_CI_GO_TO_ORIGIN, _DEC_WS_B0F912E7_Go_to_Origin );
		m_pwReferenceInHex = fButton( MX_CI_REFERENCE_IN_HEX, _DEC_WS_30AA490C_Reference_in_Hex );
		if ( !m_ppgLeft || !m_ppgRight || !m_pspPreview || !m_ptReferences || !m_ptStatistics || !m_pwGoToOrigin || !m_pwReferenceInHex ) { return false; }

		fColumns( m_ptReferences, { _DEC_WS_A7E8EB9D_Location, _DEC_WS_E2CE4373_Section, _DEC_WS_9BF613E7_Kind }, { 170, 90, 320 }, 2, { 0 } );
		m_ptReferences->SetSortable( true );
		m_ptReferences->SetEmptyText( _DEC_WS_37AE0DF4_Click_Find_References_to_search_the_image_for_code_and_data_that_use_this_string_ );
		m_ptReferences->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelReference = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptReferences->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelReference = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_REFERENCE_IN_HEX, nullptr );
		} );

		fColumns( m_ptStatistics, { _DEC_WS_AC016BC1_Group, _DEC_WS_DCB67730_Value, _DEC_WS_7B275369_Strings, _DEC_WS_2EC7B25E_Share }, { 120, 260, 100, 90 }, 1, { 2, 3 } );
		m_ptStatistics->SetSortable( false );
		m_ptStatistics->SetEmptyText( _DEC_WS_EB31FF89_No_strings_ );
		m_ptStatistics->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vStats.size() ) { return; }
			const MX_STAT & sStat = m_vStats[_ui32Id];
			CWidget * pwCombo = nullptr;
			switch ( sStat.ui32Group ) {
				case 0 : { m_ui32Category = sStat.ui32Value; pwCombo = m_pwCategory; break; }
				case 1 : { m_ui32Encoding = sStat.ui32Value; pwCombo = m_pwEncoding; break; }
				case 2 : { m_ui32Location = sStat.ui32Value; pwCombo = m_pwLocation; break; }
				default : { m_ui32Source = sStat.ui32Value; pwCombo = m_pwSource; }
			}
			if ( pwCombo ) { ::SendMessageW( pwCombo->Wnd(), CB_SETCURSEL, sStat.ui32Value, 0 ); }
			try {
				ApplyFilter();
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		return true;
	}

	/**
	 * Starts a scan with m_oOptions (restarting a running one).
	 **/
	void CPeStringsPage::StartScan() {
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
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			const std::shared_ptr<const S::MX_LAYOUT> spLayout = std::make_shared<S::MX_LAYOUT>( S::BuildLayout( (*m_ppoPeObject) ) );
			spJob->ui64Total = spLayout->ui64FileSize;
			const std::wstring wsPath = m_wsPath;
			const S::MX_OPTIONS oOptions = m_oOptions;
			m_tThread = std::thread( [spJob, spLayout, wsPath, oOptions]() {
				try {
					spJob->bOk = S::Scan( wsPath, oOptions, (*spLayout), spJob->abCancel, spJob->aui64Progress, spJob->rResult );
				}
				catch ( ... ) {
					spJob->bOk = false;
					spJob->rResult = S::MX_RESULT();
				}
				spJob->abDone = true;
			} );
			m_spJob = spJob;
		}
		catch ( ... ) {
			m_spJob.reset();
			m_bFailed = true;
			Layout();
			return;
		}
		m_bRestart = false;
		::SetTimer( Wnd(), MX_SCAN_TIMER, 80, NULL );
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Collects the result of a finished scan.
	 **/
	void CPeStringsPage::FinishScan() {
		if ( !m_spJob ) {
			::KillTimer( Wnd(), MX_SCAN_TIMER );
			return;
		}
		if ( !m_spJob->abDone ) {
			::InvalidateRect( Wnd(), NULL, FALSE );
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			return;
		}
		::KillTimer( Wnd(), MX_SCAN_TIMER );
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		std::shared_ptr<MX_JOB> spJob = m_spJob;
		m_spJob.reset();
		if ( m_bRestart ) {
			StartScan();
			return;
		}
		try {
			if ( spJob->bOk ) {
				m_rResult = std::move( spJob->rResult );
				m_bHaveResult = true;
				m_bFailed = false;
			}
			else { m_bFailed = !m_bHaveResult; }
			m_sSelString = SIZE_MAX;
			m_vReferences.clear();
			m_sRefString = SIZE_MAX;
			BuildStatistics();
			ApplyFilter();
			UpdateInspector();
		}
		catch ( ... ) { m_bFailed = true; }
		Layout();
		if ( m_fOnScanned ) { m_fOnScanned(); }
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Fills the location drop-down from the sections.
	 **/
	void CPeStringsPage::FillLocations() {
		if ( !m_pwLocation || !m_ppoPeObject ) { return; }
		::SendMessageW( m_pwLocation->Wnd(), CB_RESETCONTENT, 0, 0 );
		std::vector<CSecureWString> vItems = { _DEC_WS_A64B761E_All_locations, _DEC_WS_38BE7619_Headers, _DEC_WS_76420522_Overlay, _DEC_WS_A1D9AD15_Unmapped_gaps };
		for ( size_t I = 0; I < m_ppoPeObject->Sections().size() && I < S::MX_L_HEADERS; ++I ) { vItems.push_back( LocationName( uint16_t( I ) ) ); }
		for ( auto & aItem : vItems ) { ::SendMessageW( m_pwLocation->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aItem.c_str()) ); }
		if ( m_ui32Location >= vItems.size() ) { m_ui32Location = MX_LF_ALL; }
		::SendMessageW( m_pwLocation->Wnd(), CB_SETCURSEL, m_ui32Location, 0 );
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeStringsPage::Layout() {
		if ( !m_ptList || !m_pwFilter || !m_pwCase || !m_pwCategory || !m_pwEncoding || !m_pwLocation || !m_pwSource || !m_pwMinLength || !m_pwHideNoise || !m_pwAddresses ||
			!m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_pspPreview || !m_ptReferences || !m_ptStatistics || !m_pwScanOptions || !m_pwGoToOrigin || !m_pwReferenceInHex ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const bool bReady = m_bHaveResult;
		int iLabelW[6] = {};
		int iCheckW[2] = { Scale( 100 ), Scale( 140 ) };
		int iBottom = Scale( 80 );
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				const CSecureWString swsLabels[6] = { _DEC_WS_7A9A0AA3_Category_, _DEC_WS_70F4A064_Encoding_, _DEC_WS_9A17312D_Location_, _DEC_WS_12E0A55A_Source_, _DEC_WS_9A72B4A1_Min_length_, _DEC_WS_AFE84ACB_Addresses_ };
				for ( size_t I = 0; I < 6; ++I ) { iLabelW[I] = TextWidth( hDc, swsLabels[I].c_str(), MX_F_NORMAL ); }
				iCheckW[0] = TextWidth( hDc, _DEC_WS_2DB85CB8_Match_case.c_str(), MX_F_NORMAL ) + Scale( 28 );
				iCheckW[1] = TextWidth( hDc, _DEC_WS_1E6024E9_Hide_likely_noise.c_str(), MX_F_NORMAL ) + Scale( 28 );
				iBottom = SummaryBottom( hDc, false );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		int iY = iBottom + Scale( 14 );
		HDWP hDwp = ::BeginDeferWindowPos( 32 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		auto fShow = [&]( CWidget * _pwControl, bool _bShow ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
			if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
		};
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 260 );
		{
			const int iW = ButtonWidth( m_pwScanOptions );
			const int iTitleH = FontHeight( MX_F_TITLE );
			fPlace( m_pwScanOptions, iMargin + iWidth - iW, Scale( 20 ) + (iTitleH - iButtonH) / 2, iW, iButtonH );
			::EnableWindow( m_pwScanOptions->Wnd(), m_ppoPeObject ? TRUE : FALSE );
		}
		const size_t sTab = bReady ? m_ptsTabs->Selected() : SIZE_MAX;
		CWidget * pwMain[] = { m_pwFilter, m_pwCase, m_pwCategory, m_pwEncoding, m_pwLocation, m_pwSource, m_pwMinLength, m_pwHideNoise, m_pwAddresses, m_ptList, m_pwButtons[0], m_pwButtons[1], m_pwButtons[2], m_ptsTabs };
		for ( auto aControl : pwMain ) { fShow( aControl, bReady ); }
		const S::MX_STRING * psString = (bReady && m_sSelString < m_rResult.vStrings.size()) ? &m_rResult.vStrings[m_sSelString] : nullptr;
		const bool bOrigin = psString && (psString->ui8Origin == S::MX_O_IMPORT_MODULE || psString->ui8Origin == S::MX_O_IMPORT_NAME || psString->ui8Origin == S::MX_O_EXPORT_NAME ||
			psString->ui8Origin == S::MX_O_SECTION_NAME);
		fShow( m_ppgLeft, sTab == MX_IT_DETAILS );
		fShow( m_ppgRight, sTab == MX_IT_DETAILS );
		fShow( m_pwGoToOrigin, sTab == MX_IT_DETAILS && bOrigin );
		fShow( m_pspPreview, sTab == MX_IT_PREVIEW );
		fShow( m_ptReferences, sTab == MX_IT_REFERENCES );
		fShow( m_pwReferenceInHex, sTab == MX_IT_REFERENCES );
		fShow( m_ptStatistics, sTab == MX_IT_STATISTICS );
		if ( !bReady ) {
			m_rToolbarCard = m_rListCard = m_rInspectorCard = LSW_RECT();
			m_vChips.clear();
			m_rMessageCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iPad * 2 + FontHeight( MX_F_BOLD ) + Scale( 10 ) + FontHeight( MX_F_NORMAL ) * 3 + Scale( 18 ) );
			iY = m_rMessageCard.bottom + iMargin;
			if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
			if ( iY != m_iContentH ) { SetContentHeight( iY ); }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return;
		}
		m_rMessageCard = LSW_RECT();

		{
			const int iLeft = iMargin + iPad;
			const int iRight = iMargin + iWidth - iPad;
			int iRow = iY + iPad;
			{
				const int iCatW = Scale( 160 ), iEncW = Scale( 130 );
				int iX = iRight - iEncW;
				fPlace( m_pwEncoding, iX, iRow, iEncW, iDrop );
				iX -= Scale( 8 ) + iLabelW[1];
				m_ptLabels[1] = { iX, iRow };
				iX -= Scale( 14 ) + iCatW;
				fPlace( m_pwCategory, iX, iRow, iCatW, iDrop );
				iX -= Scale( 8 ) + iLabelW[0];
				m_ptLabels[0] = { iX, iRow };
				iX -= Scale( 14 ) + iCheckW[0];
				fPlace( m_pwCase, iX, iRow, iCheckW[0], m_iCtrlH );
				fPlace( m_pwFilter, iLeft, iRow, std::max( iX - Scale( 12 ) - iLeft, Scale( 120 ) ), m_iCtrlH );
			}
			iRow += m_iCtrlH + Scale( 8 );
			{
				int iX = iLeft;
				m_ptLabels[2] = { iX, iRow };
				iX += iLabelW[2] + Scale( 8 );
				fPlace( m_pwLocation, iX, iRow, Scale( 150 ), iDrop );
				iX += Scale( 150 ) + Scale( 14 );
				m_ptLabels[3] = { iX, iRow };
				iX += iLabelW[3] + Scale( 8 );
				fPlace( m_pwSource, iX, iRow, Scale( 150 ), iDrop );
				iX += Scale( 150 ) + Scale( 14 );
				m_ptLabels[4] = { iX, iRow };
				iX += iLabelW[4] + Scale( 8 );
				fPlace( m_pwMinLength, iX, iRow, Scale( 64 ), iDrop );
				iX += Scale( 64 ) + Scale( 14 );
				fPlace( m_pwHideNoise, iX, iRow, iCheckW[1], m_iCtrlH );
				iX += iCheckW[1] + Scale( 14 );
				const int iAddrW = Scale( 120 );
				int iAddrX = std::max( iRight - iAddrW, iX + iLabelW[5] + Scale( 8 ) );
				if ( iAddrX + iAddrW > iRight ) {
					iRow += m_iCtrlH + Scale( 8 );
					iAddrX = iLeft + iLabelW[5] + Scale( 8 );
				}
				m_ptLabels[5] = { iAddrX - Scale( 8 ) - iLabelW[5], iRow };
				fPlace( m_pwAddresses, iAddrX, iRow, iAddrW, iDrop );
			}
			iRow += m_iCtrlH + Scale( 10 );
			m_iChipsY = iRow;
			iRow += FontHeight( MX_F_SMALL ) + Scale( 10 );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + iPad - Scale( 4 ) );
			iY = m_rToolbarCard.bottom + iGap;
		}
		{
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptList->RowCount(), 6, 16 ) );
			fPlace( m_ptList, iMargin + 1, iY + 1, iWidth - 2, iListH );
			m_iListFootY = iY + 1 + iListH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iListFootY + iFootH );
			iY = m_rListCard.bottom + iGap;
		}
		{
			const int iInner = iWidth - iPad * 2;
			const int iLeft = iMargin + iPad;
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
			fPlace( m_ptsTabs, iLeft, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
			m_iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iContentBottom = m_iContentTop;
			const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
			const int iSmallLine = FontHeight( MX_F_SMALL ) + Scale( 3 );
			if ( sTab == MX_IT_DETAILS ) {
				const int iColGap = Scale( 24 );
				const bool bTwo = iInner >= Scale( 640 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				const int iTop = m_iContentTop + iTitleH;
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iLeft, iTop, iColW, iLeftH );
				const int iRightX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 ) + iTitleH;
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, iRightX, iRightY, iColW, iRightH );
				int iRightBottom = iRightY + iRightH;
				if ( bOrigin ) {
					fPlace( m_pwGoToOrigin, iRightX, iRightBottom + Scale( 8 ), ButtonWidth( m_pwGoToOrigin ), iButtonH );
					iRightBottom += Scale( 8 ) + iButtonH;
				}
				iContentBottom = std::max( iTop + iLeftH, iRightBottom );
			}
			else if ( sTab == MX_IT_PREVIEW ) {
				const int iW = std::min( iInner, Scale( 900 ) );
				const int iH = m_pspPreview->PreferredHeight( iW );
				fPlace( m_pspPreview, iLeft, m_iContentTop, iW, iH );
				iContentBottom = m_iContentTop + iH;
			}
			else if ( sTab == MX_IT_REFERENCES ) {
				fPlace( m_pwReferenceInHex, iLeft, m_iContentTop, ButtonWidth( m_pwReferenceInHex ), iButtonH );
				const int iTableTop = m_iContentTop + iButtonH + Scale( 10 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptReferences->RowCount(), 3, 12 ) );
				fPlace( m_ptReferences, iLeft, iTableTop, iInner, iTableH );
				m_iNoteY = iTableTop + iTableH + Scale( 8 );
				iContentBottom = m_iNoteY + iSmallLine * 2;
			}
			else {
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptStatistics->RowCount(), 3, 28 ) );
				fPlace( m_ptStatistics, iLeft, m_iContentTop, iInner, iTableH );
				m_iNoteY = m_iContentTop + iTableH + Scale( 8 );
				iContentBottom = m_iNoteY + iSmallLine;
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Applies the filters and fills the list.
	 **/
	void CPeStringsPage::ApplyFilter() {
		m_vFiltered.clear();
		bool bSelShown = false;
		for ( size_t I = 0; I < m_rResult.vStrings.size(); ++I ) {
			if ( !Matches( I ) ) { continue; }
			m_vFiltered.push_back( uint32_t( I ) );
			if ( I == m_sSelString && m_vFiltered.size() <= MX_MAX_ROWS ) { bSelShown = true; }
		}
		if ( !bSelShown ) { m_sSelString = m_vFiltered.size() ? m_vFiltered[0] : SIZE_MAX; }
		FillList();
	}

	/**
	 * Determines whether a string passes the length and noise filters.
	 *
	 * \param _sString The string.
	 * \return Returns true if the string passes.
	 **/
	bool CPeStringsPage::PassesBaseline( const CPeStrings::MX_STRING &_sString ) const {
		if ( _sString.ui32Chars < m_ui32MinLength ) { return false; }
		if ( m_bHideNoise && (_sString.ui8Flags & S::MX_SF_NOISE) ) { return false; }
		return true;
	}

	/**
	 * Determines whether a string passes the filters.
	 *
	 * \param _sString The string.
	 * \return Returns true if the string matches.
	 **/
	bool CPeStringsPage::Matches( size_t _sString ) const {
		const S::MX_STRING & sString = m_rResult.vStrings[_sString];
		if ( !PassesBaseline( sString ) ) { return false; }
		switch ( m_ui32Encoding ) {
			case MX_EF_ASCII : { if ( sString.ui8Encoding != S::MX_E_ASCII ) { return false; } break; }
			case MX_EF_UTF8 : { if ( sString.ui8Encoding != S::MX_E_UTF8 ) { return false; } break; }
			case MX_EF_UTF16 : { if ( sString.ui8Encoding != S::MX_E_UTF16 ) { return false; } break; }
			default : {}
		}
		if ( m_ui32Category == MX_CF_INTERESTING && !(sString.ui8Flags & S::MX_SF_INTERESTING) ) { return false; }
		if ( m_ui32Category >= MX_CF_FIRST && sString.ui8Category != m_ui32Category - MX_CF_FIRST ) { return false; }
		switch ( m_ui32Location ) {
			case MX_LF_ALL : { break; }
			case MX_LF_HEADERS : { if ( sString.ui16Location != S::MX_L_HEADERS ) { return false; } break; }
			case MX_LF_OVERLAY : { if ( sString.ui16Location != S::MX_L_OVERLAY ) { return false; } break; }
			case MX_LF_UNMAPPED : { if ( sString.ui16Location != S::MX_L_UNMAPPED ) { return false; } break; }
			default : { if ( sString.ui16Location != m_ui32Location - MX_LF_FIRST ) { return false; } }
		}
		const bool bName = sString.ui8Origin == S::MX_O_IMPORT_MODULE || sString.ui8Origin == S::MX_O_IMPORT_NAME || sString.ui8Origin == S::MX_O_EXPORT_MODULE ||
			sString.ui8Origin == S::MX_O_EXPORT_NAME || sString.ui8Origin == S::MX_O_SECTION_NAME || sString.ui8Origin == S::MX_O_PDB_PATH;
		switch ( m_ui32Source ) {
			case MX_SF_STRUCTURES : { if ( sString.ui8Origin == S::MX_O_NONE || bName ) { return false; } break; }
			case MX_SF_NAMES : { if ( !bName ) { return false; } break; }
			case MX_SF_UNATTRIBUTED : { if ( sString.ui8Origin != S::MX_O_NONE ) { return false; } break; }
			default : {}
		}
		if ( m_wsFilter.empty() ) { return true; }
		if ( uint64_t( sString.ui32TextStart ) + sString.ui32TextLen > m_rResult.vText.size() ) { return false; }
		const wchar_t * pwcText = m_rResult.vText.data() + sString.ui32TextStart;
		const size_t sLen = sString.ui32TextLen;
		const size_t sNeedle = m_wsFilter.size();
		if ( sNeedle > sLen ) { return false; }
		for ( size_t I = 0; I + sNeedle <= sLen; ++I ) {
			size_t J = 0;
			if ( m_bCase ) {
				while ( J < sNeedle && pwcText[I+J] == m_wsFilter[J] ) { ++J; }
			}
			else {
				while ( J < sNeedle && Fold( pwcText[I+J] ) == m_wsFilter[J] ) { ++J; }
			}
			if ( J == sNeedle ) { return true; }
		}
		return false;
	}

	/**
	 * Fills the list from m_vFiltered.
	 **/
	void CPeStringsPage::FillList() {
		if ( !m_ptList ) { return; }
		const MX_COLORS & cColors = Colors();
		if ( m_ui32ColumnsMode != m_ui32AddressMode ) {
			m_ui32ColumnsMode = m_ui32AddressMode;
			const size_t sSortCol = m_ptList->SortColumn();
			const bool bDesc = m_ptList->SortDescending();
			std::vector<CPeTable::MX_COLUMN> vColumns( 6 );
			const bool bWide = m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject && m_ppoPeObject->Is64();
			const CSecureWString swsTitles[6] = { m_ui32AddressMode == MX_AM_RVA ? _DEC_WS_7D43A818_RVA : (m_ui32AddressMode == MX_AM_PREFERRED_VA ? _DEC_WS_6CA0D601_Preferred_VA : _DEC_WS_7A0DC64C_File_Offset), _DEC_WS_913E9B19_Encoding,
				_DEC_WS_06D19B84_Length, _DEC_WS_A7E8EB9D_Location, _DEC_WS_FF3A7B97_Category, _DEC_WS_9912B79F_String };
			const int iWidths[6] = { bWide ? 160 : 100, 80, 64, 90, 110, 400 };
			for ( size_t I = 0; I < 6; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[0].bMono = vColumns[2].bMono = true;
			vColumns[5].bStretch = vColumns[5].bTextSort = vColumns[1].bTextSort = vColumns[3].bTextSort = vColumns[4].bTextSort = true;
			m_ptList->SetColumns( vColumns );
			if ( sSortCol < 6 ) { m_ptList->SetSort( sSortCol, bDesc ); }
		}
		std::vector<CPeTable::MX_ROW> vRows;
		const size_t sCount = std::min( m_vFiltered.size(), MX_MAX_ROWS );
		vRows.reserve( sCount );
		for ( size_t I = 0; I < sCount; ++I ) {
			const uint32_t ui32Idx = m_vFiltered[I];
			const S::MX_STRING & sString = m_rResult.vStrings[ui32Idx];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = ui32Idx;
			rRow.vCells = { AddressText( sString ), CSecureWString( S::EncodingName( sString.ui8Encoding ) ), CPeFormat::Dec( sString.ui32Chars ), LocationName( sString.ui16Location ),
				CSecureWString( S::CategoryName( sString.ui8Category ) ), DisplayText( S::Text( m_rResult, sString ), (sString.ui8Flags & S::MX_SF_TRUNCATED) != 0 ) };
			rRow.vSortKeys = { sString.ui64Offset, sString.ui8Encoding, sString.ui32Chars, sString.ui16Location, sString.ui8Category, 0 };
			COLORREF crCat = CLR_INVALID;
			if ( sString.ui8Flags & S::MX_SF_INTERESTING ) { crCat = cColors.crAccent; }
			else if ( sString.ui8Flags & S::MX_SF_NOISE ) { crCat = cColors.crSubtle; }
			rRow.vColors = { cColors.crSubtle, cColors.crSubtle, CLR_INVALID, CLR_INVALID, crCat, (sString.ui8Flags & S::MX_SF_NOISE) ? cColors.crSubtle : CLR_INVALID };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelString != SIZE_MAX ) { m_ptList->SetSelectedId( uint32_t( m_sSelString ), false ); }
	}

	/**
	 * Computes the statistics and the chip counts.
	 **/
	void CPeStringsPage::BuildStatistics() {
		m_vStats.clear();
		for ( auto & aCount : m_sCategoryCounts ) { aCount = 0; }
		for ( auto & aCount : m_sEncodingCounts ) { aCount = 0; }
		m_sBaselineCount = m_sInterestingCount = m_sNoiseCount = 0;
		if ( !m_bHaveResult ) { return; }
		size_t * const sEnc = m_sEncodingCounts;
		size_t sOrigin[S::MX_O_TOTAL] = {}, sInteresting = 0;
		std::vector<size_t> vLoc( MX_LF_FIRST + (m_ppoPeObject ? std::min<size_t>( m_ppoPeObject->Sections().size(), S::MX_L_HEADERS ) : 0) );
		for ( auto & aString : m_rResult.vStrings ) {
			m_sNoiseCount += ((aString.ui8Flags & S::MX_SF_NOISE) && aString.ui32Chars >= m_ui32MinLength) ? 1 : 0;
			if ( !PassesBaseline( aString ) ) { continue; }
			++m_sBaselineCount;
			++m_sCategoryCounts[std::min<uint8_t>( aString.ui8Category, S::MX_C_TOTAL - 1 )];
			++sEnc[std::min<uint8_t>( aString.ui8Encoding, S::MX_E_TOTAL - 1 )];
			++sOrigin[std::min<uint8_t>( aString.ui8Origin, S::MX_O_TOTAL - 1 )];
			sInteresting += (aString.ui8Flags & S::MX_SF_INTERESTING) ? 1 : 0;
			size_t sLoc = MX_LF_UNMAPPED;
			if ( aString.ui16Location == S::MX_L_HEADERS ) { sLoc = MX_LF_HEADERS; }
			else if ( aString.ui16Location == S::MX_L_OVERLAY ) { sLoc = MX_LF_OVERLAY; }
			else if ( aString.ui16Location < S::MX_L_HEADERS ) { sLoc = MX_LF_FIRST + aString.ui16Location; }
			if ( sLoc < vLoc.size() ) { ++vLoc[sLoc]; }
		}
		auto fAdd = [&]( uint32_t _ui32Group, uint32_t _ui32Value, const CSecureWString &_swsName, size_t _sCount ) {
			if ( !_sCount ) { return; }
			MX_STAT sStat;
			sStat.ui32Group = _ui32Group;
			sStat.ui32Value = _ui32Value;
			sStat.swsName = _swsName;
			sStat.sCount = _sCount;
			m_vStats.push_back( sStat );
		};
		m_sInterestingCount = sInteresting;
		fAdd( 0, MX_CF_INTERESTING, _DEC_WS_23309F3C_Interesting__indicators_, sInteresting );
		for ( uint8_t I = 0; I < S::MX_C_TOTAL; ++I ) { fAdd( 0, MX_CF_FIRST + I, CSecureWString( S::CategoryName( I ) ), m_sCategoryCounts[I] ); }
		fAdd( 1, MX_EF_ASCII, _DEC_WS_266E1849_ASCII, sEnc[S::MX_E_ASCII] );
		fAdd( 1, MX_EF_UTF8, _DEC_WS_0E813C50_UTF_8, sEnc[S::MX_E_UTF8] );
		fAdd( 1, MX_EF_UTF16, _DEC_WS_7D255E5B_UTF_16LE, sEnc[S::MX_E_UTF16] );
		fAdd( 2, MX_LF_HEADERS, _DEC_WS_38BE7619_Headers, vLoc[MX_LF_HEADERS] );
		for ( size_t I = MX_LF_FIRST; I < vLoc.size(); ++I ) { fAdd( 2, uint32_t( I ), LocationName( uint16_t( I - MX_LF_FIRST ) ), vLoc[I] ); }
		fAdd( 2, MX_LF_OVERLAY, _DEC_WS_76420522_Overlay, vLoc[MX_LF_OVERLAY] );
		fAdd( 2, MX_LF_UNMAPPED, _DEC_WS_A1D9AD15_Unmapped_gaps, vLoc[MX_LF_UNMAPPED] );
		size_t sNames = 0, sInside = 0;
		for ( uint8_t I = 1; I < S::MX_O_TOTAL; ++I ) {
			const bool bName = I == S::MX_O_IMPORT_MODULE || I == S::MX_O_IMPORT_NAME || I == S::MX_O_EXPORT_MODULE || I == S::MX_O_EXPORT_NAME || I == S::MX_O_SECTION_NAME || I == S::MX_O_PDB_PATH;
			(bName ? sNames : sInside) += sOrigin[I];
		}
		fAdd( 3, MX_SF_NAMES, _DEC_WS_0E93B246_Structure_names__imports__exports__sections__PDB_, sNames );
		fAdd( 3, MX_SF_STRUCTURES, _DEC_WS_D319182A_Inside_structures__resources__metadata__debug_, sInside );
		fAdd( 3, MX_SF_UNATTRIBUTED, _DEC_WS_8C6D258C_Unattributed, sOrigin[S::MX_O_NONE] );
	}

	/**
	 * Fills the inspector for the selected tab.
	 **/
	void CPeStringsPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_pspPreview || !m_ptReferences || !m_ptStatistics ) { return; }
		const MX_COLORS & cColors = Colors();
		const size_t sTab = m_ptsTabs->Selected();
		UpdateButtons();
		if ( !m_bHaveResult ) { return; }
		const S::MX_STRING * psString = m_sSelString < m_rResult.vStrings.size() ? &m_rResult.vStrings[m_sSelString] : nullptr;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};

		if ( sTab == MX_IT_STATISTICS ) {
			const size_t sTotal = m_sBaselineCount;
			const CSecureWString swsGroups[4] = { _DEC_WS_FF3A7B97_Category, _DEC_WS_913E9B19_Encoding, _DEC_WS_A7E8EB9D_Location, _DEC_WS_58267A45_Source };
			std::vector<CPeTable::MX_ROW> vRows;
			uint32_t ui32LastGroup = 0xFFFFFFFF;
			for ( size_t I = 0; I < m_vStats.size(); ++I ) {
				const MX_STAT & sStat = m_vStats[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				const double dShare = sTotal ? double( sStat.sCount ) * 100.0 / double( sTotal ) : 0.0;
				rRow.vCells = { sStat.ui32Group != ui32LastGroup ? swsGroups[std::min<uint32_t>( sStat.ui32Group, 3 )] : CSecureWString(), sStat.swsName, Grouped( sStat.sCount ),
					CPeFormat::Fixed( dShare, 1 ) + _DEC_WS_99063BCA__ };
				rRow.vColors = { cColors.crSubtle, (sStat.ui32Group == 0 && sStat.ui32Value == MX_CF_INTERESTING) ? cColors.crAccent : CLR_INVALID, CLR_INVALID, cColors.crSubtle };
				ui32LastGroup = sStat.ui32Group;
				vRows.push_back( std::move( rRow ) );
			}
			m_ptStatistics->SetRows( vRows );
			return;
		}

		if ( sTab == MX_IT_REFERENCES ) {
			std::vector<CPeTable::MX_ROW> vRows;
			if ( m_sRefString == m_sSelString ) {
				for ( size_t I = 0; I < m_vReferences.size(); ++I ) {
					const S::MX_REFERENCE & rRef = m_vReferences[I];
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					rRow.vCells = { RvaText( rRef.ui32Rva ), (m_ppoPeObject && rRef.sSection < m_ppoPeObject->Sections().size()) ? LocationName( uint16_t( rRef.sSection ) ) : CPeFormat::Dash(),
						CSecureWString( S::ReferenceKindName( rRef.ui8Kind ) ) };
					rRow.vSortKeys = { rRef.ui32Rva, rRef.sSection, rRef.ui8Kind };
					vRows.push_back( std::move( rRow ) );
				}
			}
			m_ptReferences->SetEmptyText( m_sRefString == m_sSelString ? _DEC_WS_80871910_No_references_were_found_ : _DEC_WS_37AE0DF4_Click_Find_References_to_search_the_image_for_code_and_data_that_use_this_string_ );
			m_ptReferences->SetRows( vRows );
			if ( m_sSelReference >= vRows.size() ) { m_sSelReference = vRows.size() ? 0 : SIZE_MAX; }
			if ( m_sSelReference != SIZE_MAX ) { m_ptReferences->SetSelectedId( uint32_t( m_sSelReference ), false ); }
			UpdateButtons();
			return;
		}

		if ( sTab == MX_IT_PREVIEW ) {
			CPeStringsPreview::MX_DATA dData;
			if ( !psString || !m_ppoPeObject ) { dData.swsMessage = _DEC_WS_194F48C8_Select_a_string_; }
			else {
				const uint64_t ui64FileSize = m_ppoPeObject->FileSize();
				const uint64_t ui64Show = std::min<uint64_t>( psString->ui32Bytes, 8192 );
				const uint64_t ui64Start = psString->ui64Offset >= 16 ? psString->ui64Offset - 16 : 0;
				const uint64_t ui64End = std::min<uint64_t>( psString->ui64Offset + ui64Show + 16, ui64FileSize );
				if ( ui64End > ui64Start && psString->ui64Offset < ui64FileSize ) {
					dData.vBytes.resize( size_t( ui64End - ui64Start ) );
					if ( m_ppoPeObject->ReadFileBytes( ui64Start, dData.vBytes.data(), uint32_t( dData.vBytes.size() ) ) ) {
						dData.bValid = true;
						dData.ui64Base = ui64Start;
						dData.sStringStart = size_t( psString->ui64Offset - ui64Start );
						dData.sStringSize = size_t( std::min<uint64_t>( ui64Show, ui64End - psString->ui64Offset ) );
						dData.sTerminator = (psString->ui8Flags & S::MX_SF_TERMINATED) ? (psString->ui8Encoding == S::MX_E_UTF16 ? 2 : 1) : 0;
						dData.ui8Encoding = psString->ui8Encoding;
						dData.wsText = S::Decode( psString->ui8Encoding, dData.vBytes.data() + dData.sStringStart, dData.sStringSize );
						dData.bTextTruncated = ui64Show < psString->ui32Bytes;
					}
				}
				if ( !dData.bValid ) { dData.swsMessage = _DEC_WS_CFF636BE_The_bytes_could_not_be_read_from_the_file_; }
			}
			m_pspPreview->SetData( dData );
			return;
		}

		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;
		if ( psString ) {
			CPePropertyGrid::MX_GROUP gString;
			const std::wstring wsText = S::Text( m_rResult, (*psString) );
			const bool bLong = wsText.size() > 240;
			fProp( gString, _DEC_WS_9BB908F9_Text, DisplayText( bLong ? wsText.substr( 0, 240 ) : wsText, bLong || (psString->ui8Flags & S::MX_SF_TRUNCATED) ), false );
			fProp( gString, _DEC_WS_913E9B19_Encoding, CSecureWString( S::EncodingName( psString->ui8Encoding ) ), false );
			fProp( gString, _DEC_WS_757442DE_Characters, Grouped( psString->ui32Chars ), false );
			fProp( gString, _DEC_WS_70586CCA_Bytes, Grouped( psString->ui32Bytes ) + ((psString->ui8Flags & S::MX_SF_TERMINATED) ? _DEC_WS_20F09D48____null_terminator : _DEC_WS_7589F05F___not_null_terminated_), false );
			fProp( gString, _DEC_WS_FF3A7B97_Category, CSecureWString( S::CategoryName( psString->ui8Category ) ) + ((psString->ui8Flags & S::MX_SF_INTERESTING) ? _DEC_WS_71DB6449___interesting_ : CSecureWString()), false );
			CSecureWString swsQuality = CPeFormat::Dec( psString->ui8Quality ) + _DEC_WS_89FB3A86____100;
			if ( psString->ui8Flags & S::MX_SF_NOISE ) { swsQuality += _DEC_WS_25C40072___likely_noise__code_or_data_bytes_that_happen_to_be_printable_; }
			else if ( psString->ui8Quality >= 90 ) { swsQuality += _DEC_WS_45081385___clearly_a_string_; }
			fProp( gString, _DEC_WS_B30F328C_Quality, swsQuality, false );
			if ( psString->ui8Flags & S::MX_SF_TRUNCATED ) {
				gString.swsNote = _DEC_WS_474C7CFB_Only_the_first_ + Grouped( S::MX_MAX_STORED_CHARS ) + _DEC_WS_F3334A51__characters_are_kept_in_the_list__Copy_String__Preview__and_export_read_the_rest_from_the_file_;
				gString.crNote = cColors.crSubtle;
			}
			vLeft.push_back( gString );

			CPePropertyGrid::MX_GROUP gLocation;
			uint32_t ui32Rva = 0;
			const bool bMapped = StringRva( (*psString), ui32Rva );
			fProp( gLocation, _DEC_WS_7A0DC64C_File_Offset, CPeFormat::Hex( psString->ui64Offset, 8 ), true );
			fProp( gLocation, _DEC_WS_7D43A818_RVA, bMapped ? CPeFormat::Hex( ui32Rva, 8 ) : _DEC_WS_7A2707F0_Not_mapped, bMapped );
			fProp( gLocation, _DEC_WS_6CA0D601_Preferred_VA, bMapped ? CPeFormat::Hex( m_ppoPeObject->ImageBase() + ui32Rva, m_ppoPeObject->Is64() ? 16 : 8 ) : _DEC_WS_7A2707F0_Not_mapped, bMapped );
			CSecureWString swsLoc = LocationName( psString->ui16Location );
			if ( m_ppoPeObject && psString->ui16Location < m_ppoPeObject->Sections().size() ) {
				const uint32_t ui32Ch = m_ppoPeObject->Sections()[psString->ui16Location].Characteristics;
				std::vector<CSecureWString> vAttr;
				if ( ui32Ch & MX_IMAGE_SCN_MEM_EXECUTE ) { vAttr.push_back( _DEC_WS_D68EDA01_executable ); }
				if ( ui32Ch & MX_IMAGE_SCN_MEM_WRITE ) { vAttr.push_back( _DEC_WS_A7B0A02B_writable ); }
				if ( !(ui32Ch & MX_IMAGE_SCN_MEM_WRITE) && (ui32Ch & MX_IMAGE_SCN_MEM_READ) ) { vAttr.push_back( _DEC_WS_E63F5CC6_read_only ); }
				if ( vAttr.size() ) {
					swsLoc += _DEC_WS_E1E89EA7___;
					for ( size_t I = 0; I < vAttr.size(); ++I ) { swsLoc += (I ? _DEC_WS_43865999___ : CSecureWString()) + vAttr[I]; }
					swsLoc += _DEC_WS_90B077E1__;
				}
			}
			fProp( gLocation, _DEC_WS_A7E8EB9D_Location, swsLoc, false );
			fProp( gLocation, _DEC_WS_58267A45_Source, CSecureWString( S::OriginName( psString->ui8Origin ) ), false );
			const CSecureWString swsOrigin = OriginText( (*psString) );
			if ( swsOrigin.size() ) { fProp( gLocation, _DEC_WS_EDF0B549_Structure, swsOrigin, false ); }
			if ( psString->ui16Location == S::MX_L_OVERLAY ) {
				gLocation.swsNote = _DEC_WS_0AB0380F_The_overlay_is_not_mapped_by_the_loader__installers_and_self_extractors_often_keep_data_here_;
				gLocation.crNote = cColors.crSubtle;
			}
			vRight.push_back( gLocation );
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeStringsPage::UpdateButtons() {
		auto fEnable = []( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const S::MX_STRING * psString = (m_bHaveResult && m_sSelString < m_rResult.vStrings.size()) ? &m_rResult.vStrings[m_sSelString] : nullptr;
		uint32_t ui32Rva = 0;
		fEnable( m_pwButtons[0], psString != nullptr );
		fEnable( m_pwButtons[1], psString && StringRva( (*psString), ui32Rva ) );
		fEnable( m_pwButtons[2], psString != nullptr );
		fEnable( m_pwGoToOrigin, psString != nullptr );
		fEnable( m_pwReferenceInHex, m_sRefString == m_sSelString && m_sSelReference < m_vReferences.size() );
	}

	/**
	 * Finds references to the selected string.
	 **/
	void CPeStringsPage::FindReferences() {
		if ( !m_ppoPeObject || !m_bHaveResult || m_sSelString >= m_rResult.vStrings.size() ) { return; }
		uint32_t ui32Rva = 0;
		if ( !StringRva( m_rResult.vStrings[m_sSelString], ui32Rva ) ) { return; }
		HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		try {
			if ( !m_bRelocsLoaded ) {
				m_rRelocs.Load( (*m_ppoPeObject) );
				m_bRelocsLoaded = true;
			}
			m_vReferences = S::FindReferences( (*m_ppoPeObject), m_rRelocs, ui32Rva );
			m_sRefString = m_sSelString;
			m_sSelReference = SIZE_MAX;
		}
		catch ( ... ) {
			m_vReferences.clear();
			m_sRefString = m_sSelString;
		}
		::SetCursor( hOld );
		if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_REFERENCES, false ); }
		UpdateInspector();
		Layout();
	}

	/**
	 * Performs Go to Origin for a string.
	 *
	 * \param _sString The string.
	 * \return Returns true if the string has an origin to show.
	 **/
	bool CPeStringsPage::GoToOrigin( size_t _sString ) {
		if ( !m_fOnAction || !m_bHaveResult || _sString >= m_rResult.vStrings.size() ) { return false; }
		const S::MX_STRING & sString = m_rResult.vStrings[_sString];
		switch ( sString.ui8Origin ) {
			case S::MX_O_IMPORT_MODULE : { m_fOnAction( MX_A_GO_TO_IMPORT_MODULE, sString.ui32OriginIndex, 0 ); return true; }
			case S::MX_O_IMPORT_NAME : { m_fOnAction( MX_A_GO_TO_IMPORT, sString.ui32OriginIndex, 0 ); return true; }
			case S::MX_O_EXPORT_NAME : { m_fOnAction( MX_A_GO_TO_EXPORT, sString.ui32OriginIndex, 0 ); return true; }
			case S::MX_O_SECTION_NAME : { m_fOnAction( MX_A_GO_TO_SECTION, sString.ui32OriginIndex, 0 ); return true; }
			default : { return false; }
		}
	}

	/**
	 * Shows the Scan Options menu.
	 **/
	void CPeStringsPage::ScanOptionsMenu() {
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bChecked, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bChecked ? MF_CHECKED : 0) | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		const uint32_t ui32On = (m_oOptions.bAscii ? 1 : 0) + (m_oOptions.bUtf8 ? 1 : 0) + (m_oOptions.bUtf16 ? 1 : 0);
		fItem( 1, _DEC_WS_D38C6C56_Find__ASCII_strings, m_oOptions.bAscii, !(m_oOptions.bAscii && ui32On == 1) );
		fItem( 2, _DEC_WS_BD8740B8_Find_UTF__8_strings, m_oOptions.bUtf8, !(m_oOptions.bUtf8 && ui32On == 1) );
		fItem( 3, _DEC_WS_3DB8304E_Find_UTF_1_6LE_strings, m_oOptions.bUtf16, !(m_oOptions.bUtf16 && ui32On == 1) );
		fItem( 4, _DEC_WS_ACA43367_Accept__CJK_and_Hangul_in_UTF_16_strings, m_oOptions.bWideCjk, m_oOptions.bUtf16 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 5, _DEC_WS_25A22F3D__Rescan_Now, false, m_spJob == nullptr );
		if ( m_spJob ) { fItem( 6, _DEC_WS_F08FBB9B__Stop_Scanning, false, true ); }
		RECT rButton = {};
		if ( m_pwScanOptions ) { ::GetWindowRect( m_pwScanOptions->Wnd(), &rButton ); }
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_RIGHTALIGN, rButton.right, rButton.bottom, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : { m_oOptions.bAscii = !m_oOptions.bAscii; break; }
			case 2 : { m_oOptions.bUtf8 = !m_oOptions.bUtf8; break; }
			case 3 : { m_oOptions.bUtf16 = !m_oOptions.bUtf16; break; }
			case 4 : { m_oOptions.bWideCjk = !m_oOptions.bWideCjk; break; }
			case 5 : { break; }
			case 6 : {
				if ( m_spJob ) {
					m_bRestart = false;
					m_spJob->abCancel = true;
				}
				return;
			}
			default : { return; }
		}
		StartScan();
	}

	/**
	 * Shows the context menu of the list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeStringsPage::ListMenu( INT _iX, INT _iY ) {
		if ( !m_ptList || !m_ppoPeObject || !m_bHaveResult ) { return false; }
		std::vector<uint32_t> vIds = m_ptList->SelectedIds();
		std::sort( vIds.begin(), vIds.end() );
		vIds.erase( std::remove_if( vIds.begin(), vIds.end(), [this]( uint32_t _ui32Id ) { return _ui32Id >= m_rResult.vStrings.size(); } ), vIds.end() );
		const S::MX_STRING * psString = m_sSelString < m_rResult.vStrings.size() ? &m_rResult.vStrings[m_sSelString] : nullptr;
		bool bMapped = false;
		for ( uint32_t ui32Id : vIds ) {
			uint32_t ui32Rva = 0;
			bMapped = bMapped || StringRva( m_rResult.vStrings[ui32Id], ui32Rva );
		}
		uint32_t ui32SelRva = 0;
		const bool bSelMapped = psString && StringRva( (*psString), ui32SelRva );
		const bool bOrigin = psString && (psString->ui8Origin == S::MX_O_IMPORT_MODULE || psString->ui8Origin == S::MX_O_IMPORT_NAME || psString->ui8Origin == S::MX_O_EXPORT_NAME ||
			psString->ui8Origin == S::MX_O_SECTION_NAME);
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		const bool bAny = !vIds.empty();
		fItem( 1, _DEC_WS_474EFEAA__Copy_String, bAny );
		fItem( 2, _DEC_WS_ED7E4145_Copy_as_C__Literal, bAny );
		fItem( 3, _DEC_WS_6705F194_Copy__File_Offset, bAny );
		fItem( 4, _DEC_WS_0E02BBB5_Copy__RVA, bMapped );
		fItem( 5, _DEC_WS_E4B584D0_Copy__Preferred_VA, bMapped );
		fItem( 6, _DEC_WS_789954D1_Copy_R_ow, bAny );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 7, _DEC_WS_0D2831F4_Select__All, m_ptList->RowCount() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 8, _DEC_WS_4DBB8ED3_String_in__Hex, psString != nullptr );
		fItem( 9, _DEC_WS_4A0EB302_Find_Re_ferences, bSelMapped );
		fItem( 10, _DEC_WS_CEEF8CC8_Go_to_Se_ction, psString && psString->ui16Location < m_ppoPeObject->Sections().size() );
		fItem( 11, _DEC_WS_20A1A98E_Go_to_Ori_gin, bOrigin );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 12, _DEC_WS_4CFE300B_Show_Only_This_Ca_tegory, psString != nullptr );
		fItem( 13, _DEC_WS_23BEF088_Show_Only_This_Locatio_n, psString != nullptr );
		fItem( 14, _DEC_WS_7CD2DC14_Clear_All__Filters, true );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 15, _DEC_WS_A7725B51__Export_Selected_Strings + Ellipsis(), bAny );
		fItem( 16, _DEC_WS_295008FB_Export_All__Matching_Strings + Ellipsis(), m_vFiltered.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptList->Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fJoin = [&]( const std::function<CSecureWString ( size_t )> &_fFunc ) {
			CSecureWString swsRet;
			size_t sBytes = 0;
			for ( uint32_t ui32Id : vIds ) {
				const CSecureWString swsOne = _fFunc( ui32Id );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
				sBytes += swsOne.size();
				if ( sBytes > 32 * 1024 * 1024 ) { break; }
			}
			return swsRet;
		};
		auto fRefilter = [&]() {
			ApplyFilter();
			UpdateInspector();
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		};
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return CSecureWString( FullText( _sIdx ) ); } ) ); break; }
			case 2 : {
				CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) {
					const bool bWide = m_rResult.vStrings[_sIdx].ui8Encoding == S::MX_E_UTF16;
					return CSecureWString( (bWide ? std::wstring( 1, L'L' ) : std::wstring()) + std::wstring( 1, L'"' ) + S::Escape( FullText( _sIdx ) ) + std::wstring( 1, L'"' ) );
				} ) );
				break;
			}
			case 3 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return CPeFormat::Hex( m_rResult.vStrings[_sIdx].ui64Offset, 8 ); } ) ); break; }
			case 4 : {
				CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) {
					uint32_t ui32Rva = 0;
					return StringRva( m_rResult.vStrings[_sIdx], ui32Rva ) ? CPeFormat::Hex( ui32Rva, 8 ) : CSecureWString();
				} ) );
				break;
			}
			case 5 : {
				CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) {
					uint32_t ui32Rva = 0;
					return StringRva( m_rResult.vStrings[_sIdx], ui32Rva ) ? CPeFormat::Hex( m_ppoPeObject->ImageBase() + ui32Rva, m_ppoPeObject->Is64() ? 16 : 8 ) : CSecureWString();
				} ) );
				break;
			}
			case 6 : { CopyText( Wnd(), m_ptList->SelectedText() ); break; }
			case 7 : { m_ptList->SelectAll(); break; }
			case 8 : { Command( BN_CLICKED, MX_CI_STRING_IN_HEX, nullptr ); break; }
			case 9 : { FindReferences(); break; }
			case 10 : { if ( m_fOnAction && psString ) { m_fOnAction( MX_A_GO_TO_SECTION, psString->ui16Location, 0 ); } break; }
			case 11 : { GoToOrigin( m_sSelString ); break; }
			case 12 : {
				if ( !psString ) { break; }
				m_ui32Category = MX_CF_FIRST + psString->ui8Category;
				if ( m_pwCategory ) { ::SendMessageW( m_pwCategory->Wnd(), CB_SETCURSEL, m_ui32Category, 0 ); }
				fRefilter();
				break;
			}
			case 13 : {
				if ( !psString ) { break; }
				if ( psString->ui16Location == S::MX_L_HEADERS ) { m_ui32Location = MX_LF_HEADERS; }
				else if ( psString->ui16Location == S::MX_L_OVERLAY ) { m_ui32Location = MX_LF_OVERLAY; }
				else if ( psString->ui16Location == S::MX_L_UNMAPPED ) { m_ui32Location = MX_LF_UNMAPPED; }
				else { m_ui32Location = MX_LF_FIRST + psString->ui16Location; }
				if ( m_pwLocation ) { ::SendMessageW( m_pwLocation->Wnd(), CB_SETCURSEL, m_ui32Location, 0 ); }
				fRefilter();
				break;
			}
			case 14 : {
				m_ui32Category = MX_CF_ALL;
				m_ui32Encoding = MX_EF_ALL;
				m_ui32Location = MX_LF_ALL;
				m_ui32Source = MX_SF_ALL;
				m_wsFilter.clear();
				CWidget * pwCombos[] = { m_pwCategory, m_pwEncoding, m_pwLocation, m_pwSource };
				for ( auto aCombo : pwCombos ) {
					if ( aCombo ) { ::SendMessageW( aCombo->Wnd(), CB_SETCURSEL, 0, 0 ); }
				}
				if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
				fRefilter();
				break;
			}
			case 15 : { ExportStrings( vIds ); break; }
			case 16 : { ExportStrings( m_vFiltered ); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Exports strings to a file.
	 *
	 * \param _vStrings The strings.
	 **/
	void CPeStringsPage::ExportStrings( const std::vector<uint32_t> &_vStrings ) {
		if ( _vStrings.empty() || !m_ppoPeObject ) { return; }
		std::wstring wsFilter;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			wsFilter += _swsText;
			wsFilter.push_back( L'\0' );
		};
		fAdd( _DEC_WS_EE57A1D5_CSV____csv_ );
		fAdd( _DEC_WS_FA5B93F0___csv );
		fAdd( _DEC_WS_A4541FBB_TSV____tsv_ );
		fAdd( _DEC_WS_E3322605___tsv );
		fAdd( _DEC_WS_A8C628DB_JSON____json_ );
		fAdd( _DEC_WS_2347ECCF___json );
		fAdd( _DEC_WS_DC845DA5_Plain_text__one_string_per_line____txt_ );
		fAdd( _DEC_WS_EEC89EE2___txt );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsDefault = _DEC_WS_7B275369_Strings;
		std::copy( wsDefault.begin(), wsDefault.end(), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return; }
		const uint32_t ui32Format = std::min<uint32_t>( ofnFile.nFilterIndex ? ofnFile.nFilterIndex - 1 : 0, MX_XF_TEXT );
		std::wstring wsPath = ofnFile.lpstrFile;
		const CSecureWString swsExt[4] = { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv, _DEC_WS_F2909C21__json, _DEC_WS_82DF8146__txt };
		size_t sNameStart = 0;
		for ( size_t I = 0; I < wsPath.size(); ++I ) {
			if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sNameStart = I + 1; }
		}
		if ( wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += swsExt[ui32Format]; }
		HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );

		constexpr size_t sCols = 12;
		const CSecureWString swsTitles[sCols] = { _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_7D43A818_RVA, _DEC_WS_6CA0D601_Preferred_VA, _DEC_WS_913E9B19_Encoding, _DEC_WS_757442DE_Characters, _DEC_WS_70586CCA_Bytes, _DEC_WS_A7E8EB9D_Location,
			_DEC_WS_FF3A7B97_Category, _DEC_WS_58267A45_Source, _DEC_WS_B30F328C_Quality, _DEC_WS_CAC46EBE_Flags, _DEC_WS_9BB908F9_Text };
		const CSecureWString swsKeys[sCols] = { _DEC_WS_7E1D934D_fileOffset, _DEC_WS_EBE4EA92_rva, _DEC_WS_EE6D689B_preferredVa, _DEC_WS_6848F94F_encoding, _DEC_WS_3A29410E_characters, _DEC_WS_B19943CE_bytes, _DEC_WS_5E9E89CB_location,
			_DEC_WS_064C19C1_category, _DEC_WS_5F8A7F73_source, _DEC_WS_7CB20B10_quality, _DEC_WS_0B0541BA_flags, _DEC_WS_3B8BA7C7_text };
		auto fCells = [&]( uint32_t _ui32Idx ) {
			const S::MX_STRING & sString = m_rResult.vStrings[_ui32Idx];
			uint32_t ui32Rva = 0;
			const bool bMapped = StringRva( sString, ui32Rva );
			CSecureWString swsFlags;
			if ( sString.ui8Flags & S::MX_SF_INTERESTING ) { swsFlags += _DEC_WS_AC3BA1D6_interesting; }
			if ( sString.ui8Flags & S::MX_SF_NOISE ) { swsFlags += (swsFlags.size() ? _DEC_WS_E96CCF45__ : CSecureWString()) + _DEC_WS_FDA99629_noise; }
			if ( sString.ui8Flags & S::MX_SF_TERMINATED ) { swsFlags += (swsFlags.size() ? _DEC_WS_E96CCF45__ : CSecureWString()) + _DEC_WS_8506CF40_terminated; }
			std::vector<CSecureWString> vCells = {
				CPeFormat::Hex( sString.ui64Offset, 8 ), bMapped ? CPeFormat::Hex( ui32Rva, 8 ) : CSecureWString(),
				bMapped ? CPeFormat::Hex( m_ppoPeObject->ImageBase() + ui32Rva, m_ppoPeObject->Is64() ? 16 : 8 ) : CSecureWString(), CSecureWString( S::EncodingName( sString.ui8Encoding ) ),
				CPeFormat::Dec( sString.ui32Chars ), CPeFormat::Dec( sString.ui32Bytes ), LocationName( sString.ui16Location ), CSecureWString( S::CategoryName( sString.ui8Category ) ),
				CSecureWString( S::OriginName( sString.ui8Origin ) ), CPeFormat::Dec( sString.ui8Quality ), swsFlags, CSecureWString( FullText( _ui32Idx ) ) };
			return vCells;
		};
		std::wstring wsOut;
		const wchar_t wcQuote = L'"';
		auto fCsv = [&]( const CSecureWString &_swsCell ) {
			bool bQuote = false;
			for ( wchar_t wcChar : _swsCell ) { bQuote = bQuote || wcChar == L',' || wcChar == wcQuote || wcChar == L'\r' || wcChar == L'\n'; }
			if ( !bQuote ) {
				wsOut += _swsCell;
				return;
			}
			wsOut.push_back( wcQuote );
			for ( wchar_t wcChar : _swsCell ) {
				if ( wcChar == wcQuote ) { wsOut.push_back( wcQuote ); }
				wsOut.push_back( wcChar );
			}
			wsOut.push_back( wcQuote );
		};
		auto fJson = [&]( const CSecureWString &_swsText ) {
			wsOut.push_back( wcQuote );
			for ( wchar_t wcChar : _swsText ) {
				if ( wcChar == wcQuote || wcChar == L'\\' ) {
					wsOut.push_back( L'\\' );
					wsOut.push_back( wcChar );
				}
				else if ( wcChar < 0x20 ) { wsOut += CSecureWString( 1, L'\\' ) + _DEC_WS_F26D6A3E_u + CPeFormat::Hex( wcChar, 4 ).substr( 2 ); }
				else { wsOut.push_back( wcChar ); }
			}
			wsOut.push_back( wcQuote );
		};
		auto fNewLine = [&]() {
			wsOut.push_back( L'\r' );
			wsOut.push_back( L'\n' );
		};
		if ( ui32Format == MX_XF_JSON ) {
			wsOut.push_back( L'[' );
			fNewLine();
			for ( size_t I = 0; I < _vStrings.size(); ++I ) {
				if ( _vStrings[I] >= m_rResult.vStrings.size() ) { continue; }
				const std::vector<CSecureWString> vCells = fCells( _vStrings[I] );
				wsOut += _DEC_WS_955F13E4____;
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut += _DEC_WS_43865999___; }
					fJson( swsKeys[J] );
					wsOut += _DEC_WS_5F1EEC4E___;
					if ( J == 4 || J == 5 || J == 9 ) { wsOut += vCells[J]; }
					else if ( vCells[J].empty() && (J == 1 || J == 2) ) { wsOut += _DEC_WS_25CBFC4F_null; }
					else { fJson( vCells[J] ); }
				}
				wsOut.push_back( L'}' );
				if ( I + 1 < _vStrings.size() ) { wsOut.push_back( L',' ); }
				fNewLine();
			}
			wsOut.push_back( L']' );
			fNewLine();
		}
		else if ( ui32Format == MX_XF_TEXT ) {
			for ( uint32_t ui32Idx : _vStrings ) {
				if ( ui32Idx >= m_rResult.vStrings.size() ) { continue; }
				wsOut += S::Escape( FullText( ui32Idx ) );
				fNewLine();
			}
		}
		else {
			const wchar_t wcSep = ui32Format == MX_XF_CSV ? L',' : L'\t';
			for ( size_t J = 0; J < sCols; ++J ) {
				if ( J ) { wsOut.push_back( wcSep ); }
				if ( ui32Format == MX_XF_CSV ) { fCsv( swsTitles[J] ); }
				else { wsOut += swsTitles[J]; }
			}
			fNewLine();
			for ( uint32_t ui32Idx : _vStrings ) {
				if ( ui32Idx >= m_rResult.vStrings.size() ) { continue; }
				const std::vector<CSecureWString> vCells = fCells( ui32Idx );
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut.push_back( wcSep ); }
					if ( ui32Format == MX_XF_CSV ) { fCsv( vCells[J] ); }
					else {
						CSecureWString swsCell = J == sCols - 1 ? CSecureWString( S::Escape( vCells[J] ) ) : vCells[J];
						for ( auto & aChar : swsCell ) {
							if ( aChar == L'\t' || aChar == L'\r' || aChar == L'\n' ) { aChar = L' '; }
						}
						wsOut += swsCell;
					}
				}
				fNewLine();
			}
		}
		std::string sUtf8;
		if ( ui32Format != MX_XF_JSON ) {
			sUtf8.push_back( char( 0xEF ) );
			sUtf8.push_back( char( 0xBB ) );
			sUtf8.push_back( char( 0xBF ) );
		}
		if ( wsOut.size() ) {
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( std::min<size_t>( wsOut.size(), 0x7FFFFFFF ) ), NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = sUtf8.size();
				sUtf8.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( std::min<size_t>( wsOut.size(), 0x7FFFFFFF ) ), sUtf8.data() + sStart, iLen, NULL, NULL );
			}
		}
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = sUtf8.size() <= 0xFFFFFFFFULL && ::WriteFile( hFile, sUtf8.data(), DWORD( sUtf8.size() ), &dwWritten, NULL ) && dwWritten == sUtf8.size();
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		::SetCursor( hOld );
		m_bMessageError = !bOk;
		m_swsMessage = bOk ? (_DEC_WS_0BDFB6A3_Exported_ + Grouped( _vStrings.size() ) + (_vStrings.size() == 1 ? _DEC_WS_9E5CF0C7__string_to_ : _DEC_WS_B0BCF613__strings_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) :
			(_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the full text of a string, reading the file if the stored text was truncated.
	 *
	 * \param _sString The string.
	 * \return Returns the text (at most 1 MiB of bytes are decoded).
	 **/
	std::wstring CPeStringsPage::FullText( size_t _sString ) const {
		if ( _sString >= m_rResult.vStrings.size() ) { return std::wstring(); }
		const S::MX_STRING & sString = m_rResult.vStrings[_sString];
		if ( !(sString.ui8Flags & S::MX_SF_TRUNCATED) || !m_ppoPeObject ) { return S::Text( m_rResult, sString ); }
		const uint32_t ui32Size = std::min<uint32_t>( sString.ui32Bytes, 1024 * 1024 );
		std::vector<uint8_t> vBytes( ui32Size );
		if ( !m_ppoPeObject->ReadFileBytes( sString.ui64Offset, vBytes.data(), ui32Size ) ) { return S::Text( m_rResult, sString ); }
		return S::Decode( sString.ui8Encoding, vBytes.data(), vBytes.size() );
	}

	/**
	 * Gets the RVA of a string.
	 *
	 * \param _sString The string.
	 * \param _ui32Rva Receives the RVA.
	 * \return Returns true if the string is mapped.
	 **/
	bool CPeStringsPage::StringRva( const CPeStrings::MX_STRING &_sString, uint32_t &_ui32Rva ) const {
		if ( !m_ppoPeObject ) { return false; }
		const auto & vSections = m_ppoPeObject->Sections();
		if ( _sString.ui16Location < vSections.size() ) {
			const auto & aSect = vSections[_sString.ui16Location];
			const uint64_t ui64Delta = _sString.ui64Offset - aSect.PointerToRawData;
			const uint64_t ui64VSize = aSect.Misc.VirtualSize ? aSect.Misc.VirtualSize : aSect.SizeOfRawData;
			if ( _sString.ui64Offset < aSect.PointerToRawData || ui64Delta >= ui64VSize ) { return false; }
			_ui32Rva = uint32_t( aSect.VirtualAddress + ui64Delta );
			return true;
		}
		if ( _sString.ui16Location == S::MX_L_HEADERS && _sString.ui64Offset < m_ppoPeObject->SizeOfHeaders() ) {
			_ui32Rva = uint32_t( _sString.ui64Offset );
			return true;
		}
		return false;
	}

	/**
	 * Formats the address of a string for the current address mode.
	 *
	 * \param _sString The string.
	 * \return Returns the address, or a dash.
	 **/
	CSecureWString CPeStringsPage::AddressText( const CPeStrings::MX_STRING &_sString ) const {
		if ( m_ui32AddressMode == MX_AM_FILE_OFFSET ) { return CPeFormat::Hex( _sString.ui64Offset, 8 ); }
		uint32_t ui32Rva = 0;
		if ( !StringRva( _sString, ui32Rva ) ) { return CPeFormat::Dash(); }
		return RvaText( ui32Rva );
	}

	/**
	 * Formats an RVA for the current address mode.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the address.
	 **/
	CSecureWString CPeStringsPage::RvaText( uint32_t _ui32Rva ) const {
		if ( m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject ) { return CPeFormat::Hex( m_ppoPeObject->ImageBase() + _ui32Rva, m_ppoPeObject->Is64() ? 16 : 8 ); }
		if ( m_ui32AddressMode == MX_AM_FILE_OFFSET && m_ppoPeObject ) {
			uint64_t ui64Off = 0;
			if ( m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return CPeFormat::Hex( ui64Off, 8 ); }
			return CPeFormat::Dash();
		}
		return CPeFormat::Hex( _ui32Rva, 8 );
	}

	/**
	 * Gets the name of a location.
	 *
	 * \param _ui16Location The location (section index or CPeStrings::MX_LOCATION).
	 * \return Returns the name.
	 **/
	CSecureWString CPeStringsPage::LocationName( uint16_t _ui16Location ) const {
		switch ( _ui16Location ) {
			case S::MX_L_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			case S::MX_L_OVERLAY : { return _DEC_WS_76420522_Overlay; }
			case S::MX_L_UNMAPPED : { return _DEC_WS_DECEA565_Unmapped; }
			default : {}
		}
		if ( !m_ppoPeObject || _ui16Location >= m_ppoPeObject->Sections().size() ) { return CPeFormat::Dash(); }
		CSecureWString swsName;
		const auto & aSect = m_ppoPeObject->Sections()[_ui16Location];
		for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && aSect.Name[I]; ++I ) {
			const uint8_t ui8C = aSect.Name[I];
			swsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
		}
		if ( swsName.empty() ) { swsName = _DEC_WS_70659EFF__ + CPeFormat::Dec( _ui16Location + 1 ); }
		return swsName;
	}

	/**
	 * Describes the origin of a string (for example the DLL of an imported function).
	 *
	 * \param _sString The string.
	 * \return Returns the description.
	 **/
	CSecureWString CPeStringsPage::OriginText( const CPeStrings::MX_STRING &_sString ) const {
		if ( !m_ppoPeObject ) { return CSecureWString(); }
		const size_t sIdx = _sString.ui32OriginIndex;
		switch ( _sString.ui8Origin ) {
			case S::MX_O_IMPORT_NAME : {
				if ( sIdx >= m_ppoPeObject->ImportFunctions().size() ) { return CSecureWString(); }
				const auto & aFunc = m_ppoPeObject->ImportFunctions()[sIdx];
				const CSecureWString swsModule = aFunc.sModule < m_ppoPeObject->ImportModules().size() ? CPeFormat::Wide( m_ppoPeObject->ImportModules()[aFunc.sModule].sName ) : CPeFormat::Dash();
				return swsModule + _DEC_WS_9E6BFFD3__ + CPeFormat::Wide( aFunc.sName ) + _DEC_WS_64369FAC___hint_ + CPeFormat::Dec( aFunc.ui16Hint ) + _DEC_WS_90B077E1__;
			}
			case S::MX_O_IMPORT_MODULE : {
				if ( sIdx >= m_ppoPeObject->ImportModules().size() ) { return CSecureWString(); }
				const auto & aMod = m_ppoPeObject->ImportModules()[sIdx];
				return (aMod.bDelay ? _DEC_WS_BE7C7459_Delay_load_descriptor_ : _DEC_WS_8885514A_Import_descriptor_) + CPeFormat::Dec( aMod.ui32Index );
			}
			case S::MX_O_EXPORT_NAME : {
				const uint32_t ui32Base = m_ppoPeObject->ExportDescriptor() ? m_ppoPeObject->ExportDescriptor()->Base : 0;
				return _DEC_WS_89E5B31E_Ordinal_ + CPeFormat::Dec( uint64_t( ui32Base ) + sIdx );
			}
			case S::MX_O_SECTION_NAME : { return _DEC_WS_2A933F66_Section_header_ + CPeFormat::Dec( sIdx + 1 ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_ppoPeObject->Sections().size() ); }
			case S::MX_O_PDB_PATH : { return _DEC_WS_01499F96_Debug_directory_entry_ + CPeFormat::Dec( sIdx + 1 ); }
			default : { return CSecureWString(); }
		}
	}

	/**
	 * Gets the text shown in the String column (single line, control characters made visible).
	 *
	 * \param _wsText The text.
	 * \param _bTruncated True to append an ellipsis.
	 * \return Returns the text.
	 **/
	CSecureWString CPeStringsPage::DisplayText( const std::wstring &_wsText, bool _bTruncated ) {
		CSecureWString swsRet;
		swsRet.reserve( std::min<size_t>( _wsText.size(), 512 ) + 2 );
		for ( size_t I = 0; I < _wsText.size() && I < 512; ++I ) {
			const wchar_t wcC = _wsText[I];
			if ( wcC == L'\t' ) { swsRet.push_back( wchar_t( 0x2409 ) ); }
			else if ( wcC == L'\r' ) { swsRet.push_back( wchar_t( 0x240D ) ); }
			else if ( wcC == L'\n' ) { swsRet.push_back( wchar_t( 0x240A ) ); }
			else if ( wcC < 0x20 ) { swsRet.push_back( wchar_t( 0x2400 + wcC ) ); }
			else { swsRet.push_back( wcC ); }
		}
		if ( _bTruncated || _wsText.size() > 512 ) { swsRet.push_back( wchar_t( 0x2026 ) ); }
		return swsRet;
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeStringsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Measures and optionally draws the summary lines under the title.
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeStringsPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( !m_bHaveResult ) { return iY; }
		struct MX_PART {
			CSecureWString												swsLabel;
			CSecureWString												swsValue;
			bool														bWarning;
		};
		std::vector<MX_PART> vParts = {
			{ _DEC_WS_201BC890_Strings_, Grouped( m_sBaselineCount ), false },
			{ _DEC_WS_1B28A113_ASCII_, Grouped( m_sEncodingCounts[S::MX_E_ASCII] ), false },
			{ _DEC_WS_7F6BE6F7_UTF_8_, Grouped( m_sEncodingCounts[S::MX_E_UTF8] ), false },
			{ _DEC_WS_94CC4EE5_UTF_16_, Grouped( m_sEncodingCounts[S::MX_E_UTF16] ), false },
			{ _DEC_WS_6323A187_Interesting_, Grouped( m_sInterestingCount ), false },
			{ _DEC_WS_B307960D_Scanned_, CPeFormat::SizeShort( m_rResult.ui64Scanned ) + _DEC_WS_0660E66C__in_ + Grouped( m_rResult.ui64Milliseconds ) + _DEC_WS_DE53AA9E__ms, false },
		};
		if ( m_spJob ) {
			const uint64_t ui64Total = std::max<uint64_t>( m_spJob->ui64Total, 1 );
			vParts.insert( vParts.begin(), { _DEC_WS_3A3BD853_Rescanning_, CPeFormat::Dec( std::min<uint64_t>( m_spJob->aui64Progress * 100 / ui64Total, 100 ) ) + _DEC_WS_99063BCA__, true } );
		}
		if ( m_rResult.bLimit ) { vParts.push_back( { _DEC_WS_5E6FC4B9_Limit_, _DEC_WS_25E6F82F_Scan_stopped_after_ + Grouped( m_rResult.vStrings.size() ) + _DEC_WS_B5A208B4__strings, true } ); }
		if ( m_rResult.bReadError ) { vParts.push_back( { _DEC_WS_9F3F7D70_Warning_, _DEC_WS_671A13AB_The_file_could_not_be_read_completely, true } ); }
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
				Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_BOLD,
					aPart.bWarning ? cColors.crWarning : cColors.crText, uiLine );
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
	int CPeStringsPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeStringsPage::ControlText( const CWidget * _pwControl ) {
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
	void CPeStringsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_7B275369_Strings;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		if ( m_ppoPeObject ) {
			const CSecureWString swsChip = (m_ppoPeObject->Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + CPeFormat::Dot() + CPeFormat::MachineName( m_ppoPeObject->CoffHeader().Machine ) +
				CPeFormat::Dot() + CPeFormat::SizeShort( m_ppoPeObject->FileSize() );
			const int iChipX = rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 14 );
			const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
			const int iChipH = iSmallH + Scale( 8 );
			const int iChipY = rTitle.top + (int( rTitle.Height() ) - iChipH) / 2;
			LSW_RECT rChip( iChipX, iChipY, iChipX + iChipW, iChipY + iChipH );
			FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		SummaryBottom( _hDc, true );
		auto fCard = [&]( const LSW_RECT &_rCard, COLORREF _crFill ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), _crFill, cColors.crBorder, true );
		};
		auto fTop = [&]( const CWidget * _pwControl ) {
			RECT rCtl = {};
			if ( _pwControl && _pwControl->Wnd() ) { ::GetWindowRect( _pwControl->Wnd(), &rCtl ); }
			POINT ptTop = { rCtl.left, rCtl.top };
			::ScreenToClient( Wnd(), &ptTop );
			return ptTop;
		};
		if ( m_rMessageCard.right > m_rMessageCard.left ) {
			fCard( m_rMessageCard, cColors.crBack );
			CSecureWString swsHead, swsBody;
			if ( m_spJob ) {
				const uint64_t ui64Total = std::max<uint64_t>( m_spJob->ui64Total, 1 );
				const uint64_t ui64Done = std::min<uint64_t>( m_spJob->aui64Progress, ui64Total );
				swsHead = _DEC_WS_10E0DB37_Scanning_for_strings + Ellipsis();
				swsBody = CPeFormat::SizeShort( ui64Done ) + _DEC_WS_CA3410D6__of_ + CPeFormat::SizeShort( ui64Total ) + _DEC_WS_6B291944__scanned___The_file_is_read_on_a_background_thread__you_can_keep_working_;
				const int iBarY = fY( m_rMessageCard.bottom - iPad - Scale( 8 ) );
				LSW_RECT rBar( m_rMessageCard.left + iPad, iBarY, m_rMessageCard.right - iPad, iBarY + Scale( 6 ) );
				FillRoundRect( _hDc, rBar, Scale( 3 ), cColors.crPanel, cColors.crBorder, false );
				LSW_RECT rFill = rBar;
				rFill.right = rBar.left + LONG( double( rBar.Width() ) * double( ui64Done ) / double( ui64Total ) );
				if ( rFill.right > rFill.left ) { FillRoundRect( _hDc, rFill, Scale( 3 ), cColors.crAccent, cColors.crAccent, false ); }
			}
			else if ( m_bFailed ) {
				swsHead = _DEC_WS_D968F6D0_The_file_could_not_be_scanned;
				swsBody = _DEC_WS_01FF66DF_The_file_could_not_be_opened_or_read___It_may_have_been_moved__deleted__or_locked_by_another_program___Use_Scan_Options_to_try_again_;
			}
			else {
				swsHead = _DEC_WS_C0F594CF_Not_scanned_yet;
				swsBody = _DEC_WS_CB49E95F_Strings_are_extracted_the_first_time_this_page_is_shown___Use_Scan_Options_to_choose_the_encodings_and_start_a_scan_;
			}
			LSW_RECT rHead( m_rMessageCard.left + iPad, fY( m_rMessageCard.top + iPad ), m_rMessageCard.right - iPad, fY( m_rMessageCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 8 ), rHead.right, fY( m_rMessageCard.bottom - iPad - Scale( 14 ) ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		if ( !m_bHaveResult ) { return; }
		fCard( m_rToolbarCard, cColors.crBack );
		fCard( m_rListCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );
		{
			const CSecureWString swsLabels[6] = { _DEC_WS_7A9A0AA3_Category_, _DEC_WS_70F4A064_Encoding_, _DEC_WS_9A17312D_Location_, _DEC_WS_12E0A55A_Source_, _DEC_WS_9A72B4A1_Min_length_, _DEC_WS_AFE84ACB_Addresses_ };
			for ( size_t I = 0; I < 6; ++I ) {
				LSW_RECT rLabel( m_ptLabels[I].x, fY( m_ptLabels[I].y ), m_ptLabels[I].x + Scale( 140 ), fY( m_ptLabels[I].y ) + m_iCtrlH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}
		{
			m_vChips.clear();
			const int iChipH = iSmallH + Scale( 8 );
			const int iTop = m_iChipsY - Scale( 4 );
			int iX = m_rToolbarCard.left + iPad;
			const int iRight = m_rToolbarCard.right - iPad;
			std::vector<std::pair<uint32_t, size_t>> vChips;
			vChips.push_back( { MX_CF_INTERESTING, m_sInterestingCount } );
			static const uint8_t s_ui8Order[] = { S::MX_C_URL, S::MX_C_EMAIL, S::MX_C_IP, S::MX_C_REGISTRY, S::MX_C_PATH, S::MX_C_GUID, S::MX_C_BASE64, S::MX_C_FORMAT, S::MX_C_VERSION,
				S::MX_C_HEX, S::MX_C_TEXT, S::MX_C_IDENTIFIER, S::MX_C_OTHER };
			for ( uint8_t ui8Cat : s_ui8Order ) {
				if ( m_sCategoryCounts[ui8Cat] ) { vChips.push_back( { uint32_t( MX_CF_FIRST + ui8Cat ), m_sCategoryCounts[ui8Cat] } ); }
			}
			for ( auto & aChip : vChips ) {
				const CSecureWString swsName = aChip.first == MX_CF_INTERESTING ? _DEC_WS_2AA72E01_Interesting : CSecureWString( S::CategoryName( uint8_t( aChip.first - MX_CF_FIRST ) ) );
				const CSecureWString swsCount = Grouped( aChip.second );
				const int iNameW = TextWidth( _hDc, swsName.c_str(), MX_F_SMALL );
				const int iCountW = TextWidth( _hDc, swsCount.c_str(), MX_F_SMALL );
				const int iW = iNameW + iCountW + Scale( 26 );
				if ( iX + iW > iRight ) { break; }
				const bool bSel = m_ui32Category == aChip.first;
				const bool bIndicator = aChip.first == MX_CF_INTERESTING || (aChip.first >= MX_CF_FIRST && S::IsInteresting( uint8_t( aChip.first - MX_CF_FIRST ) ));
				const COLORREF crTone = bIndicator ? cColors.crAccent : cColors.crSubtle;
				LSW_RECT rChip( iX, fY( iTop ), iX + iW, fY( iTop ) + iChipH );
				FillRoundRect( _hDc, rChip, iChipH / 2, Blend( cColors.crBack, crTone, bSel ? 0.35 : 0.10 ), bSel ? crTone : Blend( cColors.crBack, crTone, 0.35 ), true );
				Text( _hDc, swsName.c_str(), LSW_RECT( iX + Scale( 10 ), rChip.top, iX + Scale( 10 ) + iNameW, rChip.bottom ), MX_F_SMALL, cColors.crText, uiLine );
				Text( _hDc, swsCount.c_str(), LSW_RECT( iX + Scale( 16 ) + iNameW, rChip.top, iX + iW - Scale( 6 ), rChip.bottom ), MX_F_SMALL, cColors.crSubtle, uiLine );
				m_vChips.push_back( { LSW_RECT( iX, iTop, iX + iW, iTop + iChipH ), aChip.first } );
				iX += iW + Scale( 6 );
			}
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			CSecureWString swsLeft = Grouped( m_vFiltered.size() ) + _DEC_WS_CA3410D6__of_ + Grouped( m_rResult.vStrings.size() ) + _DEC_WS_9FCB615A__strings_match;
			if ( m_vFiltered.size() > MX_MAX_ROWS ) { swsLeft += CPeFormat::Dot() + _DEC_WS_01162234_the_first_ + Grouped( MX_MAX_ROWS ) + _DEC_WS_ADB8FCB2__are_listed__refine_the_filters; }
			CSecureWString swsRight = m_swsMessage;
			if ( swsRight.empty() ) {
				const size_t sNoise = m_sNoiseCount;
				swsRight = m_bHideNoise ? (Grouped( sNoise ) + _DEC_WS_7C81B62D__likely_noise_strings_hidden) : (Grouped( sNoise ) + _DEC_WS_D9DF1EE8__likely_noise_strings_shown_dimmed);
			}
			const int iLeftW = TextWidth( _hDc, swsLeft.c_str(), MX_F_SMALL );
			Text( _hDc, swsLeft.c_str(), rFoot, MX_F_SMALL, m_vFiltered.size() > MX_MAX_ROWS ? cColors.crWarning : cColors.crSubtle, uiLine );
			LSW_RECT rRight = rFoot;
			rRight.left = std::min<LONG>( rFoot.right, rFoot.left + iLeftW + Scale( 16 ) );
			Text( _hDc, swsRight.c_str(), rRight, MX_F_SMALL, m_swsMessage.empty() ? cColors.crSubtle : (m_bMessageError ? cColors.crWarning : cColors.crGood), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		const S::MX_STRING * psString = m_sSelString < m_rResult.vStrings.size() ? &m_rResult.vStrings[m_sSelString] : nullptr;
		{
			const int iTop = fY( m_iInspectorHeadY );
			const CSecureWString swsHead = psString ? (_DEC_WS_6C4B0F5B_String_at_ + CPeFormat::Hex( psString->ui64Offset, 8 ) + CPeFormat::Dot() + CSecureWString( S::EncodingName( psString->ui8Encoding ) ) +
				CPeFormat::Dot() + Grouped( psString->ui32Chars ) + (psString->ui32Chars == 1 ? _DEC_WS_D9A4CF3C__character : _DEC_WS_34B81743__characters)) : _DEC_WS_A3B1E1A4_No_string_selected;
			const POINT ptButton = fTop( m_pwButtons[0] );
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, std::max<LONG>( m_rInspectorCard.left + iPad, ptButton.x - Scale( 12 ) ), iTop + iButtonH );
			Text( _hDc, swsHead.c_str(), rHead, psString ? MX_F_BOLD : MX_F_NORMAL, psString ? cColors.crText : cColors.crSubtle, uiLine );
		}
		const size_t sTab = m_ptsTabs ? m_ptsTabs->Selected() : SIZE_MAX;
		const int iLeft = m_rInspectorCard.left + iPad;
		const int iRight = m_rInspectorCard.right - iPad;
		const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
		auto fGridTitle = [&]( const CWidget * _pwGrid, const CSecureWString &_swsText ) {
			if ( !_pwGrid || !(::GetWindowLongW( _pwGrid->Wnd(), GWL_STYLE ) & WS_VISIBLE) ) { return; }
			const POINT ptGrid = fTop( _pwGrid );
			RECT rGrid = {};
			::GetWindowRect( _pwGrid->Wnd(), &rGrid );
			Text( _hDc, _swsText.c_str(), LSW_RECT( ptGrid.x, ptGrid.y - iTitleH, ptGrid.x + (rGrid.right - rGrid.left), ptGrid.y - Scale( 4 ) ), MX_F_BOLD, cColors.crText, uiLine );
		};
		auto fNote = [&]( int _iTop, const CSecureWString &_swsText, COLORREF _crColor ) {
			if ( _swsText.empty() ) { return; }
			Text( _hDc, _swsText.c_str(), LSW_RECT( iLeft, fY( _iTop ), iRight, fY( _iTop ) + iSmallH + Scale( 2 ) ), MX_F_SMALL, _crColor, uiLine );
		};
		if ( sTab == MX_IT_DETAILS && psString ) {
			fGridTitle( m_ppgLeft, _DEC_WS_9912B79F_String );
			fGridTitle( m_ppgRight, _DEC_WS_A7E8EB9D_Location );
		}
		else if ( sTab == MX_IT_REFERENCES ) {
			CSecureWString swsNote;
			if ( m_sRefString == m_sSelString ) {
				swsNote = Grouped( m_vReferences.size() ) + (m_vReferences.size() == 1 ? _DEC_WS_E47D361B__reference : _DEC_WS_918F7BD1__references);
				if ( m_vReferences.size() >= S::MX_MAX_REFERENCES ) { swsNote += _DEC_WS_AADDAABC___limit_reached_; }
				swsNote += _DEC_WS_B2819A8B____Relocated_pointers_and_immediates_are_exact__RIP_relative_matches_are_found_by_pattern_and_may_include_data_;
			}
			else { swsNote = _DEC_WS_F44338F9_The_search_covers_base_relocations__pointer_aligned_data__x86_push_mov_immediates__and_AMD64_RIP_relative_lea_mov_instructions_; }
			fNote( m_iNoteY, swsNote, cColors.crSubtle );
			fNote( m_iNoteY + iSmallH + Scale( 3 ), _DEC_WS_36B29575_Strings_that_are_only_reached_through_computed_addresses_or_other_modules_will_not_be_found_, cColors.crSubtle );
		}
		else if ( sTab == MX_IT_STATISTICS ) {
			fNote( m_iNoteY, _DEC_WS_EAAE1B6D_Counts_include_the_strings_that_pass_the_minimum_length_and_noise_filters___Double_click_a_row_to_filter_the_list_, cColors.crSubtle );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeStringsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeStringsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			auto fRefresh = [&]() {
				ApplyFilter();
				UpdateInspector();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			auto fReadFilter = [&]() {
				std::wstring wsText = ControlText( m_pwFilter );
				if ( !m_bCase ) {
					for ( auto & aChar : wsText ) { aChar = Fold( aChar ); }
				}
				m_wsFilter = wsText;
			};
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						fReadFilter();
						m_swsMessage.clear();
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CATEGORY : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Category = fSel( m_pwCategory, MX_CF_FIRST + S::MX_C_TOTAL - 1, MX_CF_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ENCODING : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Encoding = fSel( m_pwEncoding, MX_EF_UTF16, MX_EF_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_LOCATION : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Location = fSel( m_pwLocation, 0xFFFF, MX_LF_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SOURCE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Source = fSel( m_pwSource, MX_SF_UNATTRIBUTED, MX_SF_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_MIN_LENGTH : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						static const uint32_t s_ui32Lens[] = { 3, 4, 5, 6, 8, 10, 12, 16, 24, 32, 64 };
						const uint32_t ui32Sel = fSel( m_pwMinLength, uint32_t( std::size( s_ui32Lens ) - 1 ), 2 );
						m_ui32MinLength = s_ui32Lens[ui32Sel];
						if ( m_bHaveResult && m_ui32MinLength < m_rResult.oOptions.ui32MinLength ) {
							m_oOptions.ui32MinLength = m_ui32MinLength;
							StartScan();
							return LSW_H_HANDLED;
						}
						BuildStatistics();
						fRefresh();
						if ( m_fOnScanned ) { m_fOnScanned(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32AddressMode = fSel( m_pwAddresses, MX_AM_PREFERRED_VA, MX_AM_FILE_OFFSET );
						FillList();
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
			if ( _wCtrlCode != BN_CLICKED ) { return LSW_H_CONTINUE; }
			const S::MX_STRING * psString = (m_bHaveResult && m_sSelString < m_rResult.vStrings.size()) ? &m_rResult.vStrings[m_sSelString] : nullptr;
			switch ( _wId ) {
				case MX_CI_CASE : {
					m_bCase = m_pwCase && ::SendMessageW( m_pwCase->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
					fReadFilter();
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_HIDE_NOISE : {
					m_bHideNoise = m_pwHideNoise && ::SendMessageW( m_pwHideNoise->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
					BuildStatistics();
					fRefresh();
					if ( m_fOnScanned ) { m_fOnScanned(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SCAN_OPTIONS : {
					ScanOptionsMenu();
					return LSW_H_HANDLED;
				}
				case MX_CI_STRING_IN_HEX : {
					if ( m_fOnAction && psString ) { m_fOnAction( MX_A_RANGE_IN_HEX, psString->ui64Offset, std::max<uint32_t>( psString->ui32Bytes, 1 ) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_FIND_REFERENCES : {
					FindReferences();
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_STRING : {
					if ( psString ) {
						const std::wstring wsText = FullText( m_sSelString );
						if ( CopyText( Wnd(), CSecureWString( wsText ) ) ) {
							m_swsMessage = _DEC_WS_DA32D2F3_Copied_ + Grouped( wsText.size() ) + (wsText.size() == 1 ? _DEC_WS_21623A0A__character_ : _DEC_WS_E1354A7F__characters_);
							m_bMessageError = false;
							::InvalidateRect( Wnd(), NULL, FALSE );
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_ORIGIN : {
					GoToOrigin( m_sSelString );
					return LSW_H_HANDLED;
				}
				case MX_CI_REFERENCE_IN_HEX : {
					if ( !m_fOnAction || !m_ppoPeObject || m_sRefString != m_sSelString || m_sSelReference >= m_vReferences.size() ) { return LSW_H_HANDLED; }
					const S::MX_REFERENCE & rRef = m_vReferences[m_sSelReference];
					uint64_t ui64Off = 0;
					if ( m_ppoPeObject->RvaToFileOffset( rRef.ui32Rva, ui64Off ) ) {
						const uint32_t ui32Size = (rRef.ui8Kind == S::MX_RK_RELOCATION || rRef.ui8Kind == S::MX_RK_ABSOLUTE) ? (m_ppoPeObject->Is64() ? 8 : 4) : 4;
						m_fOnAction( MX_A_RANGE_IN_HEX, ui64Off, ui32Size );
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
	 * WM_TIMER.
	 **/
	CWidget::LSW_HANDLED CPeStringsPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_SCAN_TIMER ) { return LSW_H_CONTINUE; }
		try {
			FinishScan();
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeStringsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const int iX = _pCursorPos.x, iY = _pCursorPos.y + m_iScrollY;
		for ( auto & aChip : m_vChips ) {
			if ( iX >= aChip.first.left && iX < aChip.first.right && iY >= aChip.first.top && iY < aChip.first.bottom ) {
				m_ui32Category = m_ui32Category == aChip.second ? uint32_t( MX_CF_ALL ) : aChip.second;
				if ( m_pwCategory ) { ::SendMessageW( m_pwCategory->Wnd(), CB_SETCURSEL, m_ui32Category, 0 ); }
				try {
					ApplyFilter();
					UpdateInspector();
				}
				catch ( ... ) {}
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
				break;
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeStringsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
