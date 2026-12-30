#include "MXDisasmPanels.h"
#include "../Layouts/MXDisassemblerLayout.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <commctrl.h>
#include <cwctype>


namespace mx {

	namespace {

		/** The ID of the subclass of edit boxes. */
		constexpr UINT_PTR													MX_EDIT_SUBCLASS = 0x4D58;

		/**
		 * Makes text lowercase.
		 *
		 * \param _wsText The text.
		 * \return Returns the lowercase text.
		 **/
		std::wstring														Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & wcC : wsRet ) { wcC = wchar_t( std::towlower( wcC ) ); }
			return wsRet;
		}

		/**
		 * Formats a value as a hexadecimal number written the way the instruction set of a document writes numbers ($1F, 1Fh).
		 *
		 * \param _ddDoc The document.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text.
		 **/
		std::wstring														Hex( const CDisasmDocument &_ddDoc, uint64_t _ui64Value, uint32_t _ui32Digits ) {
			std::wstring wsRet;
			if ( _ddDoc.Arch() ) { _ddDoc.Arch()->AppendNumber( wsRet, _ui64Value, _ui32Digits ); }
			else {
				wsRet.push_back( L'$' );
				CDisasmDocument::AppendHex( wsRet, _ui64Value, _ui32Digits );
			}
			return wsRet;
		}

		/**
		 * Determines whether a document shows 6502 code.
		 *
		 * \param _ddDoc The document.
		 * \return Returns true if the instruction set is the 6502 or the 2A03.
		 **/
		bool																Is6502( const CDisasmDocument &_ddDoc ) {
			return _ddDoc.Arch() && (_ddDoc.Arch()->Architecture() == MX_DA_6502 || _ddDoc.Arch()->Architecture() == MX_DA_2A03);
		}

	}	// namespace


	// == CDisasmDock.
	CDisasmDock::CDisasmDock( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CDockable( _wlLayout.AddStyle( WS_CLIPCHILDREN ), _pwParent, _bCreateWidget, _hMenu, _ui64Data ) {
	}

	/**
	 * Sets the panel shown in the pane (a child of the pane).
	 *
	 * \param _pwContent The panel.
	 **/
	void CDisasmDock::SetContent( CWidget * _pwContent ) {
		m_pwContent = _pwContent;
		PlaceContent();
	}

	/**
	 * Handles WM_SIZE.  Fills the pane with the panel.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmDock::Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) {
		const LSW_HANDLED hRet = lsw::CDockable::Size( _wParam, _lWidth, _lHeight );
		PlaceContent();
		return hRet;
	}

	/**
	 * Handles WM_WINDOWPOSCHANGED.  Keeps the panel filling the pane even when the pane is docked or floated without a WM_SIZE.
	 *
	 * \param _pwpPos The new position.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmDock::WindowPosChanged( const WINDOWPOS * _pwpPos ) {
		const LSW_HANDLED hRet = lsw::CDockable::WindowPosChanged( _pwpPos );
		PlaceContent();
		return hRet;
	}

	/**
	 * Informs the pane that a child was removed.
	 *
	 * \param _pwChild The child.
	 **/
	void CDisasmDock::ChildWasRemoved( const CWidget * _pwChild ) {
		if ( m_pwContent && m_pwContent == _pwChild ) { m_pwContent = nullptr; }
		lsw::CDockable::ChildWasRemoved( _pwChild );
	}

	/**
	 * Places the panel.
	 **/
	void CDisasmDock::PlaceContent() {
		if ( !m_pwContent || !m_pwContent->Wnd() || !Wnd() ) { return; }
		const LSW_RECT rClient = ClientRect( this );
		const int iW = std::max<int>( int( rClient.Width() ), 0 ), iH = std::max<int>( int( rClient.Height() ), 0 );
		LSW_RECT rNow;
		::GetWindowRect( m_pwContent->Wnd(), &rNow );
		POINT pTopLeft = { rNow.left, rNow.top };
		::ScreenToClient( Wnd(), &pTopLeft );
		if ( pTopLeft.x == rClient.left && pTopLeft.y == rClient.top && int( rNow.Width() ) == iW && int( rNow.Height() ) == iH ) { return; }
		::SetWindowPos( m_pwContent->Wnd(), NULL, rClient.left, rClient.top, iW, iH, SWP_NOZORDER | SWP_NOACTIVATE );
		::InvalidateRect( m_pwContent->Wnd(), NULL, FALSE );
	}


	// == CDisasmPanel.
	/**
	 * Gets the color of a token.
	 *
	 * \param _ui8Kind The MX_DIS_TOKEN_KIND.
	 * \return Returns the color.
	 **/
	COLORREF CDisasmPanel::TokenColor( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_DTK_SYMBOL : { return RGB( 0x00, 0x5A, 0x9E ); }
			case MX_DTK_ADDRESS : { return RGB( 0x8A, 0x4B, 0x08 ); }
			case MX_DTK_IMMEDIATE : { return RGB( 0x09, 0x86, 0x58 ); }
			case MX_DTK_REGISTER : { return RGB( 0x6B, 0x4F, 0xBB ); }
			case MX_DTK_KEYWORD : {}
			case MX_DTK_OPERATOR : { return Colors().crSubtle; }
			default : { return Colors().crText; }
		}
	}

	/**
	 * Gets the color of a mnemonic.
	 *
	 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
	 * \param _bUndocumented True for undocumented opcodes.
	 * \return Returns the color.
	 **/
	COLORREF CDisasmPanel::MnemonicColor( uint8_t _ui8Highlight, bool _bUndocumented ) {
		if ( _bUndocumented ) { return RGB( 0xC8, 0x5A, 0x00 ); }
		switch ( _ui8Highlight ) {
			case MX_DHL_JUMP : { return RGB( 0x1A, 0x5F, 0xB4 ); }
			case MX_DHL_CALL : { return RGB( 0x8E, 0x24, 0xAA ); }
			case MX_DHL_RETURN : { return RGB( 0xC4, 0x2B, 0x1C ); }
			case MX_DHL_STACK : { return RGB( 0x00, 0x7A, 0x72 ); }
			case MX_DHL_SYSTEM : {}
			case MX_DHL_IO : { return RGB( 0xB2, 0x3A, 0x48 ); }
			case MX_DHL_SUSPICIOUS : {}
			case MX_DHL_BAD : { return RGB( 0xC8, 0x5A, 0x00 ); }
			default : { return Colors().crText; }
		}
	}

	/**
	 * Makes runs from the text and tokens of an instruction.
	 *
	 * \param _ltText The text of a line.
	 * \param _vRuns Receives the runs.
	 **/
	void CDisasmPanel::LineRuns( const CDisasmDocument::MX_LINE_TEXT &_ltText, std::vector<MX_RUN> &_vRuns ) {
		_vRuns.clear();
		_vRuns.push_back( Run( _ltText.wsMnemonic, MnemonicColor( _ltText.ui8Highlight, _ltText.bUndocumented ) ) );
		_vRuns.back().ui8Kind = MX_DTK_MNEMONIC;
		if ( _ltText.wsOperands.empty() ) { return; }
		_vRuns.push_back( Run( std::wstring( 1, L' ' ), Colors().crText ) );
		size_t sPos = 0;
		for ( const auto & dtTok : _ltText.vTokens ) {
			if ( dtTok.ui32Start >= _ltText.wsOperands.size() ) { break; }
			if ( dtTok.ui32Start > sPos ) { _vRuns.push_back( Run( _ltText.wsOperands.substr( sPos, dtTok.ui32Start - sPos ), Colors().crText ) ); }
			const std::wstring wsTok = _ltText.wsOperands.substr( dtTok.ui32Start, dtTok.ui32Length );
			_vRuns.push_back( Run( wsTok, TokenColor( dtTok.ui8Kind ) ) );
			_vRuns.back().ui8Kind = dtTok.ui8Kind;
			sPos = dtTok.ui32Start + wsTok.size();
		}
		if ( sPos < _ltText.wsOperands.size() ) { _vRuns.push_back( Run( _ltText.wsOperands.substr( sPos ), Colors().crText ) ); }
	}

	/**
	 * Draws rows.
	 *
	 * \param _hDc The device context.
	 * \param _iX The left of the rows.
	 * \param _iY The top of the first row.
	 * \param _iWidth The width of the rows.
	 * \param _iLabelW The width of the labels.
	 * \return Returns the bottom of the last row.
	 **/
	int CDisasmPanel::DrawRows( HDC _hDc, int _iX, int _iY, int _iWidth, int _iLabelW ) const {
		const MX_COLORS & cColors = Colors();
		for ( const auto & rRow : m_vRows ) {
			const int iH = RowHeight( rRow );
			LSW_RECT rRect;
			rRect.left = _iX;
			rRect.right = _iX + _iWidth;
			rRect.top = _iY;
			rRect.bottom = _iY + iH;
			if ( rRow.bWide ) { DrawRuns( _hDc, rRow.vValue, _iX, _iY, iH, _iX + _iWidth, MX_F_MONO ); }
			else if ( rRow.swsLabel.empty() ) {
				LSW_RECT rHead = rRect;
				rHead.top += Scale( 6 );
				Text( _hDc, rRow.swsHeading.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
				LSW_RECT rLine = rRect;
				rLine.top = rRect.bottom - 1;
				::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			}
			else {
				LSW_RECT rLabel = rRect;
				rLabel.right = _iX + _iLabelW - Scale( 6 );
				Text( _hDc, rRow.swsLabel.c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
				DrawRuns( _hDc, rRow.vValue, _iX + _iLabelW, _iY, iH, _iX + _iWidth, rRow.bMono ? MX_F_MONO : MX_F_NORMAL );
			}
			_iY += iH;
		}
		return _iY;
	}

	/**
	 * Gets the height of the rows.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmPanel::RowsHeight() const {
		int iH = 0;
		for ( const auto & rRow : m_vRows ) { iH += RowHeight( rRow ); }
		return iH;
	}

	/**
	 * Gets the height of a row.
	 *
	 * \param _rRow The row.
	 * \return Returns the height.
	 **/
	int CDisasmPanel::RowHeight( const MX_ROW &_rRow ) {
		if ( _rRow.bWide ) { return FontHeight( MX_F_MONO ) + Scale( 4 ); }
		if ( _rRow.swsLabel.empty() ) { return FontHeight( MX_F_BOLD ) + Scale( 16 ); }
		return std::max( FontHeight( MX_F_MONO ), FontHeight( MX_F_NORMAL ) ) + Scale( 8 );
	}

	/**
	 * Draws runs of text.
	 *
	 * \param _hDc The device context.
	 * \param _vRuns The runs.
	 * \param _iX The left.
	 * \param _iY The top.
	 * \param _iH The height of the line.
	 * \param _iMaxX The right edge.
	 * \param _fFont The font.
	 * \return Returns the right of the text.
	 **/
	int CDisasmPanel::DrawRuns( HDC _hDc, const std::vector<MX_RUN> &_vRuns, int _iX, int _iY, int _iH, int _iMaxX, MX_FONTS _fFont, const CDisasmViewHost * _pdvhMark ) {
		LSW_SELECTOBJECT soFont( _hDc, Font( _fFont ) );
		::SetBkMode( _hDc, TRANSPARENT );
		const int iFontH = FontHeight( _fFont );
		const int iTextY = _iY + (_iH - iFontH) / 2;
		for ( const auto & rRun : _vRuns ) {
			if ( rRun.wsText.empty() ) { continue; }
			if ( _iX >= _iMaxX ) { break; }
			SIZE sSize = {};
			::GetTextExtentPoint32W( _hDc, rRun.wsText.c_str(), int( rRun.wsText.size() ), &sSize );
			const int iPad = rRun.crBack != CLR_INVALID ? Scale( 5 ) : 0;
			if ( rRun.crBack != CLR_INVALID ) {
				LSW_RECT rChip;
				rChip.left = _iX;
				rChip.right = _iX + sSize.cx + iPad * 2;
				rChip.top = iTextY - Scale( 2 );
				rChip.bottom = iTextY + iFontH + Scale( 2 );
				FillRoundRect( _hDc, rChip, Scale( 3 ), rRun.crBack, rRun.crBack, false );
			}
			else if ( _pdvhMark && rRun.ui8Kind != MX_DTK_TEXT && _pdvhMark->HighlightMatches( rRun.wsText, rRun.ui8Kind ) ) {
				LSW_RECT rMark;
				rMark.left = _iX - 1;
				rMark.right = std::min( _iX + int( sSize.cx ) + 1, _iMaxX );
				rMark.top = iTextY - Scale( 1 );
				rMark.bottom = iTextY + iFontH + Scale( 1 );
				::FillRect( _hDc, &rMark, lsw::CBase::BrushCache().Brush( HighlightColor() ) );
			}
			RECT rClip = { _iX, _iY, _iMaxX, _iY + _iH };
			::SetTextColor( _hDc, rRun.crColor );
			::ExtTextOutW( _hDc, _iX + iPad, iTextY, ETO_CLIPPED, &rClip, rRun.wsText.c_str(), UINT( rRun.wsText.size() ), NULL );
			_iX += sSize.cx + iPad * 2 + (iPad ? Scale( 3 ) : 0);
		}
		return _iX;
	}

	/**
	 * Creates a native child control.
	 *
	 * \param _wType The LSW_LAYOUTTYPES of the control.
	 * \param _wId The ID.
	 * \param _dwStyle The style.
	 * \param _dwStyleEx The extended style.
	 * \return Returns the control, or nullptr.
	 **/
	CWidget * CDisasmPanel::Native( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx ) {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return nullptr; }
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
	}

	/**
	 * Gets the text of a native control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	CSecureWString CDisasmPanel::ControlText( const CWidget * _pwControl ) {
		CSecureWString swsRet;
		if ( !_pwControl || !_pwControl->Wnd() ) { return swsRet; }
		const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
		if ( iLen <= 0 || iLen > 8192 ) { return swsRet; }
		swsRet.resize( size_t( iLen ) + 1 );
		const int iGot = ::GetWindowTextW( _pwControl->Wnd(), &swsRet[0], iLen + 1 );
		swsRet.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
		return swsRet;
	}


	// == CDisasmContextBar.
	CDisasmContextBar::CDisasmContextBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsLabels[0] = _DEC_WS_2C2712A4_CPU;
			m_swsLabels[1] = _DEC_WS_57DD42FB_Address_space;
			m_swsLabels[2] = _DEC_WS_78521044_Bank;
			m_pwSpace = Native( LSW_LT_COMBOBOX, MX_CI_SPACE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
			m_pwBank = Native( LSW_LT_COMBOBOX, MX_CI_BANK, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
			m_pwGoTo = Native( LSW_LT_EDIT, MX_CI_GOTO, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			m_pwLive = Native( LSW_LT_CHECK, MX_CI_LIVE, BS_AUTOCHECKBOX, 0 );
			m_pwFollow = Native( LSW_LT_CHECK, MX_CI_FOLLOW, BS_AUTOCHECKBOX, 0 );
			if ( m_pwGoTo ) {
				::SendMessageW( m_pwGoTo->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_E834299E_Go_to_an_address__a_symbol__or_an_expression_such_as_start_3__Ctrl_G____ ).c_str()) );
				::SendMessageW( m_pwGoTo->Wnd(), EM_SETLIMITTEXT, 256, 0 );
				::SetWindowSubclass( m_pwGoTo->Wnd(), GoToProc, MX_EDIT_SUBCLASS, reinterpret_cast<DWORD_PTR>(this) );
			}
			if ( m_pwLive ) { ::SetWindowTextW( m_pwLive->Wnd(), CSecureWString( _DEC_WS_AA168E89_Live_Sync ).c_str() ); }
			if ( m_pwFollow ) { ::SetWindowTextW( m_pwFollow->Wnd(), CSecureWString( _DEC_WS_F1C346A3_Follow_PC ).c_str() ); }
		}
		catch ( ... ) {}
		LayOut();
	}
	CDisasmContextBar::~CDisasmContextBar() {
		if ( m_pwGoTo && m_pwGoTo->Wnd() ) { ::RemoveWindowSubclass( m_pwGoTo->Wnd(), GoToProc, MX_EDIT_SUBCLASS ); }
	}

	/**
	 * Updates the controls from the document.
	 *
	 * \param _bLive True if Live Sync is on.
	 * \param _bFollow True if Follow PC is on.
	 **/
	void CDisasmContextBar::Update( bool _bLive, bool _bFollow ) {
		if ( !m_pdvhHost ) { return; }
		m_bUpdating = true;
		bool bLayOut = false;
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const CDisasmSource * pdsSource = ddDoc.Source();
			CSecureWString swsCpu;
			if ( ddDoc.IsCodeSpace() && ddDoc.Arch() ) {
				swsCpu = ddDoc.Arch()->Name();
			}
			else {
				swsCpu = std::wstring( 1, wchar_t( 0x2014 ) );
			}
			if ( swsCpu != m_swsCpu ) {
				m_swsCpu = swsCpu;
				bLayOut = true;
			}
			std::vector<CSecureWString> vNames;
			if ( pdsSource ) {
				for ( size_t I = 0; I < pdsSource->Spaces(); ++I ) {
					CDisasmSource::MX_SPACE sSpace;
					if ( pdsSource->Space( I, sSpace ) ) { vNames.push_back( sSpace.swsName ); }
				}
			}
			if ( m_pwSpace && !::SendMessageW( m_pwSpace->Wnd(), CB_GETDROPPEDSTATE, 0, 0 ) ) {
				if ( vNames != m_vSpaceNames ) {
					m_vSpaceNames = vNames;
					::SendMessageW( m_pwSpace->Wnd(), CB_RESETCONTENT, 0, 0 );
					for ( const auto & swsName : vNames ) { ::SendMessageW( m_pwSpace->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsName.c_str()) ); }
				}
				SelectItem( m_pwSpace, vNames.empty() ? -1 : int( ddDoc.SpaceIndex() ) );
				EnableControl( m_pwSpace, vNames.size() > 1 );
			}
			const uint32_t ui32Banks = pdsSource ? std::min<uint32_t>( pdsSource->Banks( ddDoc.SpaceIndex() ), 4096 ) : 0;
			if ( m_pwBank && !::SendMessageW( m_pwBank->Wnd(), CB_GETDROPPEDSTATE, 0, 0 ) ) {
				if ( ui32Banks != m_ui32Banks ) {
					m_ui32Banks = ui32Banks;
					::SendMessageW( m_pwBank->Wnd(), CB_RESETCONTENT, 0, 0 );
					for ( uint32_t I = 0; I < ui32Banks; ++I ) {
						std::wstring wsItem;
						CDisasmDocument::AppendHex( wsItem, I, ui32Banks > 0x100 ? 3 : 2 );
						::SendMessageW( m_pwBank->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wsItem.c_str()) );
					}
				}
				SelectItem( m_pwBank, ui32Banks ? int( pdsSource->Bank( ddDoc.SpaceIndex() ) ) : -1 );
				EnableControl( m_pwBank, ui32Banks > 1 );
			}
			const bool bLiveSource = pdsSource && pdsSource->Live();
			if ( m_pwLive ) {
				EnableControl( m_pwLive, bLiveSource );
				CheckControl( m_pwLive, _bLive && bLiveSource );
			}
			if ( m_pwFollow ) {
				EnableControl( m_pwFollow, bLiveSource );
				CheckControl( m_pwFollow, _bFollow && bLiveSource );
			}
			if ( m_pwGoTo ) { EnableControl( m_pwGoTo, pdsSource != nullptr ); }
		}
		catch ( ... ) {}
		m_bUpdating = false;
		if ( bLayOut ) {
			LayOut();
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
	}

	/**
	 * Selects an item of a combo box if it is not already selected.
	 *
	 * \param _pwCombo The combo box.
	 * \param _iSel The item to select (-1 for none).
	 **/
	void CDisasmContextBar::SelectItem( CWidget * _pwCombo, int _iSel ) {
		if ( !_pwCombo || !_pwCombo->Wnd() ) { return; }
		if ( int( ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) ) != _iSel ) { ::SendMessageW( _pwCombo->Wnd(), CB_SETCURSEL, WPARAM( _iSel ), 0 ); }
	}

	/**
	 * Enables or disables a control if its state differs.
	 *
	 * \param _pwControl The control.
	 * \param _bEnable True to enable the control.
	 **/
	void CDisasmContextBar::EnableControl( CWidget * _pwControl, bool _bEnable ) {
		if ( !_pwControl || !_pwControl->Wnd() ) { return; }
		if ( (::IsWindowEnabled( _pwControl->Wnd() ) != FALSE) != _bEnable ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
	}

	/**
	 * Checks or unchecks a check box if its state differs.
	 *
	 * \param _pwControl The check box.
	 * \param _bCheck True to check the box.
	 **/
	void CDisasmContextBar::CheckControl( CWidget * _pwControl, bool _bCheck ) {
		if ( !_pwControl || !_pwControl->Wnd() ) { return; }
		const LRESULT lrWant = _bCheck ? BST_CHECKED : BST_UNCHECKED;
		if ( ::SendMessageW( _pwControl->Wnd(), BM_GETCHECK, 0, 0 ) != lrWant ) { ::SendMessageW( _pwControl->Wnd(), BM_SETCHECK, WPARAM( lrWant ), 0 ); }
	}

	/**
	 * Gives the keyboard focus to the Go To box and selects its text.
	 **/
	void CDisasmContextBar::FocusGoTo() {
		if ( !m_pwGoTo || !m_pwGoTo->Wnd() ) { return; }
		::SetFocus( m_pwGoTo->Wnd() );
		::SendMessageW( m_pwGoTo->Wnd(), EM_SETSEL, 0, -1 );
	}

	/**
	 * Gets the height of the band.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmContextBar::PreferredHeight() {
		return std::max( FontHeight( MX_F_NORMAL ) + Scale( 22 ), Scale( 40 ) );
	}

	/**
	 * Places the controls.
	 **/
	void CDisasmContextBar::LayOut() {
		if ( !Wnd() ) { return; }
		const LSW_RECT rClient = ClientRect();
		const int iH = int( rClient.Height() );
		const int iCtlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iY = std::max( (iH - iCtlH) / 2, 0 );
		const int iGap = Scale( 8 );
		HDC hDc = ::GetDC( Wnd() );
		auto fW = [&]( const std::wstring &_wsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _wsText.c_str(), _fFont ) : Scale( 60 ); };
		int iX = Scale( 12 );
		m_iLabelX[0] = iX;
		iX += fW( m_swsLabels[0], MX_F_SMALL ) + Scale( 6 ) + fW( m_swsCpu.empty() ? std::wstring( 1, L' ' ) : std::wstring( m_swsCpu ), MX_F_BOLD ) + Scale( 22 );
		m_iLabelX[1] = iX;
		iX += fW( m_swsLabels[1], MX_F_SMALL ) + Scale( 6 );
		auto fPlace = [&]( CWidget * _pwCtl, int _iW, int _iHgt ) {
			if ( !_pwCtl || !_pwCtl->Wnd() ) { return; }
			LSW_RECT rNow;
			::GetWindowRect( _pwCtl->Wnd(), &rNow );
			::MapWindowPoints( NULL, Wnd(), reinterpret_cast<POINT *>(&rNow), 2 );
			const bool bCombo = _pwCtl == m_pwSpace || _pwCtl == m_pwBank;
			if ( rNow.left != iX || rNow.top != iY || int( rNow.Width() ) != _iW || (!bCombo && int( rNow.Height() ) != _iHgt) ) {
				if ( !bCombo || !::SendMessageW( _pwCtl->Wnd(), CB_GETDROPPEDSTATE, 0, 0 ) ) {
					::SetWindowPos( _pwCtl->Wnd(), NULL, iX, iY, _iW, _iHgt, SWP_NOZORDER | SWP_NOACTIVATE );
				}
			}
			iX += _iW + iGap;
		};
		fPlace( m_pwSpace, Scale( 150 ), iCtlH + Scale( 200 ) );
		iX += Scale( 8 );
		m_iLabelX[2] = iX;
		iX += fW( m_swsLabels[2], MX_F_SMALL ) + Scale( 6 );
		fPlace( m_pwBank, Scale( 64 ), iCtlH + Scale( 240 ) );
		iX += Scale( 8 );
		const int iChecks = Scale( 92 ) * 2 + iGap * 2 + Scale( 12 );
		const int iGoW = std::clamp( int( rClient.Width() ) - iX - iChecks, Scale( 120 ), Scale( 460 ) );
		fPlace( m_pwGoTo, iGoW, iCtlH );
		iX += Scale( 8 );
		fPlace( m_pwLive, Scale( 92 ), iCtlH );
		fPlace( m_pwFollow, Scale( 92 ), iCtlH );
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
	}

	/**
	 * Draws the band.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmContextBar::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rLine = _rClient;
		rLine.top = rLine.bottom - 1;
		::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		LSW_RECT rText = _rClient;
		rText.bottom -= 1;
		rText.left = m_iLabelX[0];
		Text( _hDc, m_swsLabels[0].c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		const int iCpuX = m_iLabelX[0] + TextWidth( _hDc, m_swsLabels[0].c_str(), MX_F_SMALL ) + Scale( 6 );
		const int iCpuW = TextWidth( _hDc, m_swsCpu.c_str(), MX_F_BOLD );
		LSW_RECT rChip;
		rChip.left = iCpuX;
		rChip.right = iCpuX + iCpuW + Scale( 14 );
		rChip.top = (int( _rClient.Height() ) - FontHeight( MX_F_BOLD )) / 2 - Scale( 4 );
		rChip.bottom = rChip.top + FontHeight( MX_F_BOLD ) + Scale( 8 );
		FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crSelected, Blend( cColors.crSelected, cColors.crAccent, 0.35 ), true );
		LSW_RECT rCpu = rChip;
		rCpu.left += Scale( 7 );
		Text( _hDc, m_swsCpu.c_str(), rCpu, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		rText.left = m_iLabelX[1];
		Text( _hDc, m_swsLabels[1].c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		rText.left = m_iLabelX[2];
		Text( _hDc, m_swsLabels[2].c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmContextBar::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		LayOut();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND from the controls.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The ID of the control.
	 * \param _pwSrc The control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmContextBar::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating || !m_pdvhHost ) { return LSW_H_CONTINUE; }
		switch ( _wId ) {
			case MX_CI_SPACE : {
				if ( _wCtrlCode == CBN_SELCHANGE && m_pwSpace ) {
					const LRESULT lrSel = ::SendMessageW( m_pwSpace->Wnd(), CB_GETCURSEL, 0, 0 );
					if ( lrSel >= 0 ) { m_pdvhHost->SpaceChosen( size_t( lrSel ) ); }
				}
				return LSW_H_HANDLED;
			}
			case MX_CI_BANK : {
				if ( _wCtrlCode == CBN_SELCHANGE && m_pwBank ) {
					const LRESULT lrSel = ::SendMessageW( m_pwBank->Wnd(), CB_GETCURSEL, 0, 0 );
					if ( lrSel >= 0 ) { m_pdvhHost->BankChosen( uint32_t( lrSel ) ); }
				}
				return LSW_H_HANDLED;
			}
			case MX_CI_LIVE : {
				if ( _wCtrlCode == BN_CLICKED ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_LIVE_SYNC ); }
				return LSW_H_HANDLED;
			}
			case MX_CI_FOLLOW : {
				if ( _wCtrlCode == BN_CLICKED ) { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_ANALYZE_FOLLOW_PC ); }
				return LSW_H_HANDLED;
			}
			default : { return LSW_H_CONTINUE; }
		}
	}

	/**
	 * Handles keys typed into the Go To box.
	 *
	 * \param _hWnd The window.
	 * \param _uMsg The message.
	 * \param _wParam The first parameter.
	 * \param _lParam The second parameter.
	 * \param _uIdSubclass The subclass ID.
	 * \param _dwRefData The CDisasmContextBar.
	 * \return Returns the result of the message.
	 **/
	LRESULT CALLBACK CDisasmContextBar::GoToProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData ) {
		CDisasmContextBar * pdcbThis = reinterpret_cast<CDisasmContextBar *>(_dwRefData);
		switch ( _uMsg ) {
			case WM_GETDLGCODE : {
				if ( _wParam == VK_RETURN || _wParam == VK_ESCAPE ) { return DLGC_WANTALLKEYS | ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam ); }
				break;
			}
			case WM_KEYDOWN : {
				if ( _wParam == VK_RETURN && pdcbThis && pdcbThis->m_pdvhHost ) {
					const CSecureWString swsText = ControlText( pdcbThis->m_pwGoTo );
					if ( pdcbThis->m_pdvhHost->GoToText( swsText ) ) {
						::SendMessageW( _hWnd, EM_SETSEL, 0, -1 );
						pdcbThis->m_pdvhHost->FocusListing();
					}
					return 0;
				}
				if ( _wParam == VK_ESCAPE && pdcbThis && pdcbThis->m_pdvhHost ) {
					pdcbThis->m_pdvhHost->FocusListing();
					return 0;
				}
				break;
			}
			case WM_CHAR : {
				if ( _wParam == L'\r' || _wParam == 0x1B ) { return 0; }
				break;
			}
			case WM_NCDESTROY : {
				::RemoveWindowSubclass( _hWnd, GoToProc, _uIdSubclass );
				break;
			}
			default : {}
		}
		return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
	}


	// == CDisasmWorkspacePanel.
	CDisasmWorkspacePanel::CDisasmWorkspacePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsSections[MX_S_SPACES] = _DEC_WS_369A3CEB_Address_Spaces;
			m_swsSections[MX_S_ENTRIES] = _DEC_WS_1D36EC9B_Entry_Points;
			m_swsSections[MX_S_FUNCTIONS] = _DEC_WS_C15DAFAF_Functions;
			m_swsSections[MX_S_LABELS] = _DEC_WS_B27D0727_Labels;
			m_swsEmpty = _DEC_WS_81C19DBE_No_file_or_process_is_open_;
			m_pwFilter = Native( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			if ( m_pwFilter ) {
				::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_E3A9521E_Filter_functions_and_labels ).c_str()) );
				::SendMessageW( m_pwFilter->Wnd(), EM_SETLIMITTEXT, 128, 0 );
			}
		}
		catch ( ... ) {}
	}
	CDisasmWorkspacePanel::~CDisasmWorkspacePanel() {
	}

	/**
	 * Sets the description of the source.
	 *
	 * \param _swsTitle The name of the source.
	 * \param _swsDetails The details.
	 **/
	void CDisasmWorkspacePanel::SetSourceInfo( const CSecureWString &_swsTitle, const CSecureWString &_swsDetails ) {
		m_swsTitle = _swsTitle;
		m_swsDetails = _swsDetails;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the rows if the document changed.
	 *
	 * \param _bForce If true, the rows are rebuilt even if the document did not change.
	 **/
	void CDisasmWorkspacePanel::Update( bool _bForce ) {
		if ( !m_pdvhHost ) { return; }
		if ( _bForce || m_pdvhHost->DisasmDocument().Revision() != m_ui64Revision ) { Rebuild(); }
	}

	/**
	 * Marks the function that holds the caret.
	 *
	 * \param _ui64Address The address of the caret.
	 **/
	void CDisasmWorkspacePanel::SetCaret( uint64_t _ui64Address ) {
		if ( !m_pdvhHost ) { return; }
		const CDisasmAnalysis & daAnalysis = m_pdvhHost->DisasmDocument().Analysis();
		const uint32_t ui32Func = daAnalysis.FunctionAt( _ui64Address );
		const uint64_t ui64Func = ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ? UINT64_MAX : daAnalysis.Functions()[ui32Func].ui64Start;
		if ( ui64Func == m_ui64CaretFunc ) { return; }
		m_ui64CaretFunc = ui64Func;
		for ( auto & iItem : m_vItems ) {
			if ( iItem.ui8Section == MX_S_FUNCTIONS ) { iItem.bCurrent = iItem.ui64Value == ui64Func; }
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the items.
	 **/
	void CDisasmWorkspacePanel::Rebuild() {
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			m_ui64Revision = ddDoc.Revision();
			const std::wstring wsFilter = Lower( ControlText( m_pwFilter ) );
			auto fPass = [&]( const std::wstring &_wsText ) { return wsFilter.empty() || Lower( _wsText ).find( wsFilter ) != std::wstring::npos; };
			std::vector<MX_ITEM> vItems;
			const CDisasmSource * pdsSource = ddDoc.Source();
			for ( uint8_t S = 0; S < MX_S_TOTAL && pdsSource; ++S ) {
				std::vector<MX_ITEM> vSection;
				switch ( S ) {
					case MX_S_SPACES : {
						for ( size_t I = 0; I < pdsSource->Spaces(); ++I ) {
							CDisasmSource::MX_SPACE sSpace;
							if ( !pdsSource->Space( I, sSpace ) ) { continue; }
							MX_ITEM iItem;
							iItem.swsText = sSpace.swsName;
							iItem.wsRight = Hex( ddDoc, sSpace.ui64First, 4 );
							iItem.wsRight.push_back( wchar_t( 0x2013 ) );
							iItem.wsRight += Hex( ddDoc, sSpace.Last(), 4 );
							iItem.ui64Value = I;
							iItem.ui8Section = S;
							iItem.bCurrent = I == ddDoc.SpaceIndex();
							vSection.push_back( iItem );
						}
						break;
					}
					case MX_S_ENTRIES : {
						for ( const auto & eEntry : ddDoc.Analysis().Entries() ) {
							MX_ITEM iItem;
							if ( eEntry.ui8Kind == CDisasmAnalysis::MX_EK_OTHER ) {
								iItem.swsText = ddDoc.SourceName( eEntry.ui64Address );
								if ( iItem.swsText.empty() ) { continue; }
							}
							else { iItem.swsText = ddDoc.EntryName( eEntry.ui8Kind ); }
							iItem.wsRight = ddDoc.AddressText( eEntry.ui64Address, true );
							iItem.ui64Value = eEntry.ui64Address;
							iItem.ui8Section = S;
							vSection.push_back( iItem );
						}
						break;
					}
					case MX_S_FUNCTIONS : {
						const auto & vFuncs = ddDoc.Analysis().Functions();
						for ( uint32_t I = 0; I < uint32_t( vFuncs.size() ); ++I ) {
							MX_ITEM iItem;
							iItem.swsText = ddDoc.FunctionName( I );
							if ( !fPass( iItem.swsText ) ) { continue; }
							iItem.wsRight = ddDoc.AddressText( vFuncs[I].ui64Start, true );
							iItem.ui64Value = vFuncs[I].ui64Start;
							iItem.ui8Section = S;
							iItem.bCurrent = vFuncs[I].ui64Start == m_ui64CaretFunc;
							vSection.push_back( iItem );
						}
						break;
					}
					case MX_S_LABELS : {
						std::vector<std::pair<uint64_t, CSecureWString>> vLabels;
						ddDoc.UserLabels( vLabels );
						for ( const auto & pLabel : vLabels ) {
							if ( !fPass( pLabel.second ) ) { continue; }
							MX_ITEM iItem;
							iItem.swsText = pLabel.second;
							iItem.wsRight = ddDoc.AddressText( pLabel.first, true );
							iItem.ui64Value = pLabel.first;
							iItem.ui8Section = S;
							vSection.push_back( iItem );
						}
						break;
					}
					default : {}
				}
				if ( S == MX_S_LABELS && vSection.empty() ) { continue; }
				MX_ITEM iHeader;
				iHeader.swsText = m_swsSections[S];
				iHeader.wsRight = std::to_wstring( vSection.size() );
				iHeader.ui8HeaderOf = S;
				vItems.push_back( iHeader );
				if ( !m_bCollapsed[S] ) { vItems.insert( vItems.end(), vSection.begin(), vSection.end() ); }
			}
			m_vItems.swap( vItems );
		}
		catch ( ... ) { m_vItems.clear(); }
		m_sSel = std::min( m_sSel, m_vItems.size() ? m_vItems.size() - 1 : size_t( 0 ) );
		if ( m_vItems.empty() ) { m_sSel = SIZE_MAX; }
		m_sHot = SIZE_MAX;
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the top of the list.
	 *
	 * \return Returns the top of the list in client coordinates.
	 **/
	int CDisasmWorkspacePanel::ListTop() const {
		return Scale( 8 ) + FontHeight( MX_F_BOLD ) + FontHeight( MX_F_SMALL ) + Scale( 18 ) + Scale( 8 ) + FontHeight( MX_F_NORMAL ) + Scale( 10 ) + Scale( 8 );
	}

	/**
	 * Gets the height of an item.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmWorkspacePanel::ItemHeight() {
		return FontHeight( MX_F_NORMAL ) + Scale( 9 );
	}

	/**
	 * Gets the item at a point.
	 *
	 * \param _iY The vertical position.
	 * \return Returns the index of the item, or SIZE_MAX.
	 **/
	size_t CDisasmWorkspacePanel::ItemAt( int _iY ) const {
		if ( _iY < ListTop() ) { return SIZE_MAX; }
		const size_t sIdx = m_sTop + size_t( (_iY - ListTop()) / std::max( ItemHeight(), 1 ) );
		return sIdx < m_vItems.size() ? sIdx : SIZE_MAX;
	}

	/**
	 * Activates an item.
	 *
	 * \param _sIdx The index of the item.
	 **/
	void CDisasmWorkspacePanel::ActivateItem( size_t _sIdx ) {
		if ( _sIdx >= m_vItems.size() || !m_pdvhHost ) { return; }
		const MX_ITEM iItem = m_vItems[_sIdx];
		if ( iItem.ui8HeaderOf < MX_S_TOTAL ) {
			m_bCollapsed[iItem.ui8HeaderOf] = !m_bCollapsed[iItem.ui8HeaderOf];
			Rebuild();
			return;
		}
		if ( iItem.ui8Section == MX_S_SPACES ) { m_pdvhHost->SpaceChosen( size_t( iItem.ui64Value ) ); }
		else { m_pdvhHost->GoTo( iItem.ui64Value, true ); }
	}

	/**
	 * Updates the scroll bar.
	 **/
	void CDisasmWorkspacePanel::UpdateScroll() {
		const int iListH = int( ClientRect().Height() ) - ListTop();
		const size_t sPage = size_t( std::max( iListH / std::max( ItemHeight(), 1 ), 1 ) );
		const size_t sMax = m_vItems.size() > sPage ? m_vItems.size() - sPage : 0;
		m_sTop = std::min( m_sTop, sMax );
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		siInfo.nMin = 0;
		siInfo.nMax = int( m_vItems.size() ? m_vItems.size() - 1 : 0 );
		siInfo.nPage = UINT( sPage );
		siInfo.nPos = int( m_sTop );
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
	}

	/**
	 * Scrolls.
	 *
	 * \param _sTop The new first visible item.
	 **/
	void CDisasmWorkspacePanel::ScrollTo( size_t _sTop ) {
		m_sTop = _sTop;
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Draws the panel.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmWorkspacePanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		LSW_RECT rCard;
		rCard.left = Scale( 8 );
		rCard.right = iW - Scale( 8 );
		rCard.top = Scale( 8 );
		rCard.bottom = rCard.top + FontHeight( MX_F_BOLD ) + FontHeight( MX_F_SMALL ) + Scale( 18 );
		FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		LSW_RECT rText = rCard;
		rText.left += Scale( 10 );
		rText.right -= Scale( 10 );
		rText.top += Scale( 7 );
		rText.bottom = rText.top + FontHeight( MX_F_BOLD );
		if ( m_swsTitle.empty() ) {
			rText.bottom = rCard.bottom - Scale( 7 );
			Text( _hDc, m_swsEmpty.c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}
		else {
			Text( _hDc, m_swsTitle.c_str(), rText, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			rText.top = rText.bottom + Scale( 2 );
			rText.bottom = rText.top + FontHeight( MX_F_SMALL );
			Text( _hDc, m_swsDetails.c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}

		const int iTop = ListTop();
		const int iIh = ItemHeight();
		HRGN hClip = ::CreateRectRgn( 0, iTop, iW, int( _rClient.bottom ) );
		if ( hClip ) { ::SelectClipRgn( _hDc, hClip ); }
		for ( size_t I = m_sTop; I < m_vItems.size(); ++I ) {
			const int iY = iTop + int( I - m_sTop ) * iIh;
			if ( iY >= int( _rClient.bottom ) ) { break; }
			const MX_ITEM & iItem = m_vItems[I];
			LSW_RECT rRow;
			rRow.left = Scale( 4 );
			rRow.right = iW - Scale( 4 );
			rRow.top = iY;
			rRow.bottom = iY + iIh;
			const bool bHeader = iItem.ui8HeaderOf < MX_S_TOTAL;
			if ( I == m_sSel && m_bFocused ) { FillRoundRect( _hDc, rRow, Scale( 4 ), cColors.crSelected, cColors.crSelected, false ); }
			else if ( iItem.bCurrent ) { FillRoundRect( _hDc, rRow, Scale( 4 ), Blend( cColors.crPanel, cColors.crSelected, 0.7 ), cColors.crSelected, false ); }
			else if ( I == m_sHot ) { FillRoundRect( _hDc, rRow, Scale( 4 ), cColors.crHover, cColors.crHover, false ); }
			LSW_RECT rLeft = rRow;
			if ( bHeader ) {
				LSW_RECT rIcon = rRow;
				rIcon.left += Scale( 4 );
				rIcon.right = rIcon.left + Scale( 14 );
				Icon( _hDc, m_bCollapsed[iItem.ui8HeaderOf] ? wchar_t( 0xE76C ) : wchar_t( 0xE70D ), rIcon, cColors.crSubtle );
				rLeft.left = rIcon.right + Scale( 4 );
				rLeft.right -= Scale( 40 );
				Text( _hDc, iItem.swsText.c_str(), rLeft, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
				LSW_RECT rRight = rRow;
				rRight.right -= Scale( 8 );
				Text( _hDc, iItem.wsRight.c_str(), rRight, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
			else {
				const int iRightW = TextWidth( _hDc, iItem.wsRight.c_str(), MX_F_MONO );
				rLeft.left += Scale( 26 );
				rLeft.right -= iRightW + Scale( 14 );
				Text( _hDc, iItem.swsText.c_str(), rLeft, MX_F_NORMAL, iItem.bCurrent ? cColors.crAccent : cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
				LSW_RECT rRight = rRow;
				rRight.right -= Scale( 8 );
				Text( _hDc, iItem.wsRight.c_str(), rRight, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
		}
		::SelectClipRgn( _hDc, NULL );
		if ( hClip ) { ::DeleteObject( hClip ); }
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::Size( WPARAM /*_wParam*/, LONG _lWidth, LONG /*_lHeight*/ ) {
		if ( m_pwFilter && m_pwFilter->Wnd() ) {
			const int iY = Scale( 8 ) + FontHeight( MX_F_BOLD ) + FontHeight( MX_F_SMALL ) + Scale( 18 ) + Scale( 8 );
			::SetWindowPos( m_pwFilter->Wnd(), NULL, Scale( 8 ), iY, std::max<int>( int( _lWidth ) - Scale( 16 ), Scale( 40 ) ), FontHeight( MX_F_NORMAL ) + Scale( 10 ), SWP_NOZORDER | SWP_NOACTIVATE );
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND from the filter box.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The ID of the control.
	 * \param _pwSrc The control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( _wId == MX_CI_FILTER && _wCtrlCode == EN_CHANGE && m_pdvhHost ) {
			m_sTop = 0;
			Rebuild();
			return LSW_H_HANDLED;
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_VSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( ItemHeight(), 1 ), 1 ) );
		size_t sNew = m_sTop;
		switch ( _uScrollType ) {
			case SB_LINEUP : { sNew = sNew ? sNew - 1 : 0; break; }
			case SB_LINEDOWN : { ++sNew; break; }
			case SB_PAGEUP : { sNew = sNew > sPage ? sNew - sPage : 0; break; }
			case SB_PAGEDOWN : { sNew += sPage; break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { sNew = size_t( std::max( siInfo.nTrackPos, 0 ) ); }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		ScrollTo( sNew );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		const int iMove = ::MulDiv( -GET_WHEEL_DELTA_WPARAM( _dwVirtKeys ), 3, WHEEL_DELTA );
		if ( iMove < 0 ) { ScrollTo( m_sTop > size_t( -iMove ) ? m_sTop - size_t( -iMove ) : 0 ); }
		else { ScrollTo( m_sTop + size_t( iMove ) ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const size_t sIdx = ItemAt( _pCursorPos.y );
		if ( sIdx == SIZE_MAX ) { return LSW_H_HANDLED; }
		m_sSel = sIdx;
		ActivateItem( sIdx );
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sIdx = ItemAt( _pCursorPos.y );
		if ( sIdx != m_sHot ) {
			m_sHot = sIdx;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_KEYDOWN.
	 *
	 * \param _uiKeyCode The key.
	 * \param _uiFlags The flags.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmWorkspacePanel::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( m_vItems.empty() ) { return LSW_H_CONTINUE; }
		size_t sSel = m_sSel == SIZE_MAX ? 0 : m_sSel;
		switch ( _uiKeyCode ) {
			case VK_UP : { sSel = sSel ? sSel - 1 : 0; break; }
			case VK_DOWN : { sSel = std::min( sSel + 1, m_vItems.size() - 1 ); break; }
			case VK_RETURN : {}
			case VK_SPACE : {
				ActivateItem( sSel );
				return LSW_H_HANDLED;
			}
			default : { return LSW_H_CONTINUE; }
		}
		m_sSel = sSel;
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( ItemHeight(), 1 ), 1 ) );
		if ( m_sSel < m_sTop ) { ScrollTo( m_sSel ); }
		else if ( m_sSel >= m_sTop + sPage ) { ScrollTo( m_sSel - sPage + 1 ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}


	// == CDisasmInspectorPanel.
	CDisasmInspectorPanel::CDisasmInspectorPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsEditLabels[0] = _DEC_WS_CF667FEC_Label;
			m_swsEditLabels[1] = _DEC_WS_5BC96BF0_Comment;
			m_swsEmpty = _DEC_WS_692F897D_Select_a_line_to_inspect_it_;
			m_pwLabel = Native( LSW_LT_EDIT, MX_CI_LABEL, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			m_pwComment = Native( LSW_LT_EDIT, MX_CI_COMMENT, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			for ( CWidget * pwEdit : { m_pwLabel, m_pwComment } ) {
				if ( !pwEdit ) { continue; }
				::SendMessageW( pwEdit->Wnd(), EM_SETLIMITTEXT, pwEdit == m_pwLabel ? 256 : 1024, 0 );
				::SetWindowSubclass( pwEdit->Wnd(), EditProc, MX_EDIT_SUBCLASS, reinterpret_cast<DWORD_PTR>(this) );
			}
			if ( m_pwComment ) { ::SendMessageW( m_pwComment->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_305BE679_Add_a_comment____ ).c_str()) ); }
		}
		catch ( ... ) {}
		Inspect( 0, false );
	}
	CDisasmInspectorPanel::~CDisasmInspectorPanel() {
		for ( CWidget * pwEdit : { m_pwLabel, m_pwComment } ) {
			if ( pwEdit && pwEdit->Wnd() ) { ::RemoveWindowSubclass( pwEdit->Wnd(), EditProc, MX_EDIT_SUBCLASS ); }
		}
	}

	/**
	 * Shows the item at an address.
	 *
	 * \param _ui64Address The address.
	 * \param _bValid False if there is nothing to show.
	 **/
	void CDisasmInspectorPanel::Inspect( uint64_t _ui64Address, bool _bValid ) {
		const bool bSame = m_bValid && _bValid && m_ui64Address == _ui64Address;
		m_ui64Address = _ui64Address;
		m_bValid = _bValid && m_pdvhHost && m_pdvhHost->DisasmDocument().Source();
		m_vRows.clear();
		m_vTitle.clear();
		m_vChips.clear();
		try {
			if ( m_bValid ) {
				const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
				const CDisasmSource * pdsSource = ddDoc.Source();
				const MX_COLORS & cColors = Colors();
				auto fRow = [&]( const CSecureWString &_swsLabel, const std::vector<MX_RUN> &_vValue, bool _bMono = true ) {
					MX_ROW rRow;
					rRow.swsLabel = _swsLabel;
					rRow.vValue = _vValue;
					rRow.bMono = _bMono;
					m_vRows.push_back( rRow );
				};
				auto fText = [&]( const CSecureWString &_swsLabel, const std::wstring &_wsValue, bool _bMono = true ) {
					fRow( _swsLabel, { Run( _wsValue, cColors.crText ) }, _bMono );
				};
				auto fHeading = [&]( const CSecureWString &_swsText ) {
					MX_ROW rRow;
					rRow.swsHeading = _swsText;
					m_vRows.push_back( rRow );
				};
				const size_t sLine = ddDoc.LineOf( _ui64Address );
				const uint8_t ui8Kind = sLine == SIZE_MAX ? uint8_t( CDisasmDocument::MX_LK_GAP ) : ddDoc.Lines()[sLine].ui8Kind;
				CDisasmDocument::MX_LINE_TEXT ltText;
				if ( sLine != SIZE_MAX ) { ddDoc.LineText( sLine, ltText ); }
				LineRuns( ltText, m_vTitle );
				if ( ltText.wsMnemonic.empty() ) { m_vTitle.clear(); }

				fHeading( _DEC_WS_A7E8EB9D_Location );
				fText( _DEC_WS_C2F3561D_Address, ddDoc.AddressText( _ui64Address, true ) );
				const uint32_t ui32Bank = pdsSource ? pdsSource->BankAt( ddDoc.SpaceIndex(), _ui64Address ) : uint32_t( CDisasmSource::MX_SV_NO_BANK );
				if ( ui32Bank != CDisasmSource::MX_SV_NO_BANK ) {
					std::wstring wsBank;
					CDisasmDocument::AppendHex( wsBank, ui32Bank, 2 );
					fText( _DEC_WS_78521044_Bank, wsBank );
				}
				uint64_t ui64Offset = 0;
				if ( pdsSource && pdsSource->FileOffset( ddDoc.SpaceIndex(), _ui64Address, ui64Offset ) ) {
					std::wstring wsOff( { L'0', L'x' } );
					CDisasmDocument::AppendHex( wsOff, ui64Offset, 6 );
					fText( _DEC_WS_7DA1C37A_File_offset, wsOff );
				}
				const uint32_t ui32Func = ddDoc.Analysis().FunctionAt( _ui64Address );
				if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
					std::wstring wsFunc = ddDoc.FunctionName( ui32Func );
					const uint64_t ui64Start = ddDoc.Analysis().Functions()[ui32Func].ui64Start;
					if ( _ui64Address != ui64Start ) {
						wsFunc.push_back( L'+' );
						CDisasmDocument::AppendHex( wsFunc, _ui64Address - ui64Start, 1 );
					}
					fRow( _DEC_WS_33D8746B_Function, { Run( wsFunc, LabelColor() ) } );
				}
				const auto pRefs = ddDoc.Analysis().XrefsTo( _ui64Address );
				if ( pRefs.second > pRefs.first ) { fText( _DEC_WS_D0432E4C_References, std::to_wstring( pRefs.second - pRefs.first ), false ); }

				MX_DIS_INSTRUCTION diInstr;
				if ( ui8Kind == CDisasmDocument::MX_LK_CODE && ddDoc.Decode( _ui64Address, diInstr ) ) {
					fHeading( _DEC_WS_FD266E81_Instruction );
					fText( _DEC_WS_70586CCA_Bytes, ltText.wsBytes );
					const CSecureWString swsForm = ddDoc.FormName( diInstr );
					if ( !swsForm.empty() ) { fText( Is6502( ddDoc ) ? CSecureWString( _DEC_WS_4C44F2FA_Addressing ) : CSecureWString( _DEC_WS_775FA86D_Sizes ), swsForm, false ); }
					if ( ltText.bTarget ) {
						fRow( _DEC_WS_41C32ACA_Target, { Run( ddDoc.AddressName( ltText.ui64Target ), LabelColor() ), Run( std::wstring( 1, L' ' ), cColors.crText ), Run( ddDoc.AddressText( ltText.ui64Target, true ), cColors.crSubtle ) } );
					}
					if ( diInstr.tTiming.ui16Cycles ) {
						std::wstring wsCycles = std::to_wstring( diInstr.tTiming.ui16Cycles );
						std::vector<MX_RUN> vCycles = { Run( wsCycles, cColors.crText ) };
						if ( diInstr.tTiming.ui16PageCross ) { vCycles.push_back( Run( CSecureWString( _DEC_WS_38A335C6____1_if_a_page_is_crossed ), cColors.crSubtle ) ); }
						if ( diInstr.tTiming.ui16BranchTaken ) {
							vCycles.push_back( Run( CSecureWString( _DEC_WS_5DE253D5____1_if_taken ), cColors.crSubtle ) );
							if ( diInstr.tTiming.ui16BranchTaken > 1 ) { vCycles.push_back( Run( CSecureWString( _DEC_WS_D4BEF5E5____1_more_across_a_page ), cColors.crSubtle ) ); }
						}
						fRow( _DEC_WS_75148E12_Cycles, vCycles );
					}

					std::vector<MX_RUN> vFlags;
					const std::vector<CDisasmArch::MX_FLAG> vArchFlags = ddDoc.Arch() ? ddDoc.Arch()->StatusFlags() : std::vector<CDisasmArch::MX_FLAG>();
					for ( size_t I = 0; I < vArchFlags.size(); ++I ) {
						MX_RUN rRun = Run( std::wstring( 1, vArchFlags[I].wcLetter ), cColors.crDisabled );
						const uint64_t ui64F = vArchFlags[I].ui64Status;
						if ( ui64F && (diInstr.ui64FlagsSet & ui64F) ) {
							rRun.crColor = RGB( 0xFF, 0xFF, 0xFF );
							rRun.crBack = cColors.crGood;
						}
						else if ( ui64F && (diInstr.ui64FlagsCleared & ui64F) ) {
							rRun.crColor = RGB( 0xFF, 0xFF, 0xFF );
							rRun.crBack = cColors.crBad;
						}
						else if ( ui64F && (diInstr.ui64FlagsWritten & ui64F) ) {
							rRun.crColor = RGB( 0x7A, 0x45, 0x00 );
							rRun.crBack = RGB( 0xFF, 0xE2, 0xA8 );
						}
						else if ( ui64F && (diInstr.ui64FlagsRead & ui64F) ) {
							rRun.crColor = RGB( 0x0B, 0x4F, 0x8C );
							rRun.crBack = RGB( 0xD6, 0xE8, 0xFA );
						}
						vFlags.push_back( rRun );
					}
					fRow( _DEC_WS_CAC46EBE_Flags, vFlags );
					auto fRegs = [&]( const MX_DIS_REGISTER * _prRegs, uint8_t _ui8Count ) {
						std::wstring wsRegs;
						for ( uint8_t I = 0; I < _ui8Count && I < MX_DL_MAX_REGISTERS; ++I ) {
							if ( !wsRegs.empty() ) {
								wsRegs.push_back( L',' );
								wsRegs.push_back( L' ' );
							}
							if ( ddDoc.Arch() ) { wsRegs += ddDoc.Arch()->RegisterName( _prRegs[I].ui32Id, MX_DCA_UPPER ); }
						}
						if ( wsRegs.empty() ) { wsRegs.push_back( wchar_t( 0x2014 ) ); }
						return wsRegs;
					};
					fRow( _DEC_WS_098143B5_Reads, { Run( fRegs( diInstr.rRead, diInstr.ui8ReadCount ), TokenColor( MX_DTK_REGISTER ) ) } );
					fRow( _DEC_WS_E70BED22_Writes, { Run( fRegs( diInstr.rWritten, diInstr.ui8WrittenCount ), TokenColor( MX_DTK_REGISTER ) ) } );
					if ( diInstr.bStackKnown && diInstr.i64StackChange ) {
						std::wstring wsStack;
						wsStack.push_back( diInstr.i64StackChange < 0 ? wchar_t( 0x2212 ) : L'+' );
						wsStack += std::to_wstring( diInstr.i64StackChange < 0 ? -diInstr.i64StackChange : diInstr.i64StackChange );
						fText( _DEC_WS_8069546E_Stack, wsStack );
					}
					CSecureWString swsFlow;
					switch ( diInstr.ui8Flow ) {
						case MX_DFL_JUMP : { swsFlow = _DEC_WS_0781A928_Jump; break; }
						case MX_DFL_JUMP_COND : { swsFlow = _DEC_WS_BB6C98D4_Conditional_branch; break; }
						case MX_DFL_CALL : { swsFlow = _DEC_WS_C3C036D5_Call__pushes_the_return_address_; break; }
						case MX_DFL_RETURN : { swsFlow = _DEC_WS_B4DA5AE5_Return_from_subroutine; break; }
						case MX_DFL_RETURN_INTERRUPT : { swsFlow = _DEC_WS_BE6B8D25_Return_from_interrupt; break; }
						case MX_DFL_INTERRUPT : { swsFlow = Is6502( ddDoc ) ? CSecureWString( _DEC_WS_03A1E8F2_Software_interrupt__through__FFFE_ ) : CSecureWString( _DEC_WS_602829DD_Software_interrupt_or_system_call ); break; }
						case MX_DFL_HALT : { swsFlow = _DEC_WS_103F7DC2_Halts_the_CPU; break; }
						case MX_DFL_LOOP : { swsFlow = _DEC_WS_BE18A7B0_Loop__decrements_the_count_and_branches_; break; }
						case MX_DFL_REPEAT : { swsFlow = _DEC_WS_8C24EA7C_Repeats_while_the_count_is_not_0; break; }
						case MX_DFL_EXCEPTION : { swsFlow = _DEC_WS_85C6FEB9_Always_raises_an_exception; break; }
						default : {}
					}
					if ( !swsFlow.empty() ) { fText( _DEC_WS_F2F2794E_Flow, swsFlow, false ); }
					if ( diInstr.ui8DelaySlots && diInstr.ui8Flow != MX_DFL_NONE ) {
						const CSecureWString swsSlot = (diInstr.ui32FlowFlags & MX_DFF_ANNULLED) ?
							CSecureWString( _DEC_WS_D22003B3_The_next_instruction_runs_only_if_the_branch_is_taken ) :
							CSecureWString( _DEC_WS_7667CF75_The_next_instruction_runs_before_the_jump_takes_effect );
						fText( _DEC_WS_A80C7594_Delay_slot, swsSlot, false );
					}
					if ( diInstr.ui64Warnings & MX_DW_UNDOCUMENTED ) { m_vChips.emplace_back( _DEC_WS_59A17A40_Undocumented, cColors.crWarning ); }
					if ( diInstr.ui64Warnings & MX_DW_UNSTABLE ) { m_vChips.emplace_back( _DEC_WS_1ED01247_Unstable, cColors.crBad ); }
					if ( diInstr.ui64Warnings & MX_DW_PAGE_WRAP ) { m_vChips.emplace_back( _DEC_WS_768BA303_Wraps_within_the_page, cColors.crWarning ); }
					if ( diInstr.ui64Warnings & MX_DW_SELF_BRANCH ) { m_vChips.emplace_back( _DEC_WS_5760689E_Loops_on_itself, cColors.crWarning ); }
					if ( diInstr.ui64Warnings & MX_DW_PRIVILEGED ) { m_vChips.emplace_back( _DEC_WS_A4DB7F05_Privileged, cColors.crBad ); }
					if ( diInstr.ui64Warnings & MX_DW_RESERVED_BITS ) { m_vChips.emplace_back( _DEC_WS_7A644533_Reserved_bits_set, cColors.crWarning ); }
					if ( diInstr.ui64Warnings & MX_DW_IO ) { m_vChips.emplace_back( _DEC_WS_2C44877B_Port_I_O, cColors.crWarning ); }
					if ( diInstr.ui32Effects & MX_DEF_ATOMIC ) { m_vChips.emplace_back( _DEC_WS_3A5A614F_Atomic, RGB( 0x0B, 0x5C, 0x9E ) ); }
					if ( diInstr.ui32Effects & MX_DEF_MEMORY_WRITE ) { m_vChips.emplace_back( _DEC_WS_C7FE1B0D_Writes_memory, RGB( 0xB2, 0x5E, 0x00 ) ); }
					else if ( diInstr.ui32Effects & MX_DEF_MEMORY_READ ) { m_vChips.emplace_back( _DEC_WS_0371BD19_Reads_memory, RGB( 0x0B, 0x5C, 0x9E ) ); }

					const CDisasmDataFlow::MX_STEP * psStep = ddDoc.FlowAt( _ui64Address );
					if ( psStep && ddDoc.Arch() && ddDoc.Arch()->Lifter() ) {
						const CLsLifter * pllLifter = ddDoc.Arch()->Lifter();
						fHeading( _DEC_WS_B0CE4711_Data_Flow );
						std::vector<MX_RUN> vStack;
						if ( psStep->bStack ) { vStack.push_back( Run( ddDoc.StackText( psStep->i64Stack ), cColors.crText ) ); }
						else { vStack.push_back( Run( CSecureWString( _DEC_WS_629B9E5B_Unknown ), cColors.crSubtle ) ); }
						const CDisasmDataFlow::MX_RESULT * prFlow = ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ? ddDoc.FunctionFlow( ui32Func ) : nullptr;
						if ( prFlow && prFlow->i64Lowest < 0 ) {
							vStack.push_back( Run( CSecureWString( _DEC_WS_EE27AC74___frame_ ), cColors.crSubtle ) );
							vStack.push_back( Run( ddDoc.StackText( -prFlow->i64Lowest ).substr( 1 ), cColors.crSubtle ) );
						}
						if ( prFlow && prFlow->ui32Purge && pllLifter->ReturnAddressBytes() < 8 ) {
							vStack.push_back( Run( CSecureWString( _DEC_WS_55937957___returns_removing_ ), cColors.crSubtle ) );
							vStack.push_back( Run( std::to_wstring( prFlow->ui32Purge ), cColors.crSubtle ) );
						}
						fRow( _DEC_WS_8069546E_Stack, vStack );
						const auto & vRegs = pllLifter->Registers();
						size_t sShown = 0;
						for ( const auto & kKnown : psStep->vKnown ) {
							if ( kKnown.ui32Register >= vRegs.size() || sShown++ >= MX_L_KNOWN ) { continue; }
							const CLsCode::MX_REGISTER & rReg = vRegs[kKnown.ui32Register];
							const std::wstring wsName = pllLifter->RegisterName( CLsCode::Reg( rReg.ui64Offset, std::max<uint32_t>( kKnown.ui8Bytes, 1 ) ) );
							std::vector<MX_RUN> vValue = { Run( Hex( ddDoc, kKnown.ui64Value, uint32_t( kKnown.ui8Bytes ) * 2 ), cColors.crText ) };
							CSecureWString swsSym;
							int64_t i64Off = 0;
							if ( kKnown.ui64Value > 0xFF && ddDoc.Space().Contains( kKnown.ui64Value ) && ddDoc.AddressToSymbol( kKnown.ui64Value, swsSym, i64Off ) && !i64Off ) {
								vValue.push_back( Run( std::wstring( 2, L' ' ), cColors.crText ) );
								vValue.push_back( Run( std::wstring( swsSym ), LabelColor() ) );
							}
							fRow( CSecureWString( wsName ), vValue );
						}
						if ( psStep->vKnown.empty() ) { fText( _DEC_WS_837A6095_Registers, CSecureWString( _DEC_WS_47842CF2_None_known ), false ); }
						if ( ddDoc.TracksBanks() ) {
							const uint32_t ui32Mapped = ddDoc.FlowBank( psStep->bBankBefore );
							if ( ui32Mapped != CDisasmSource::MX_SV_NO_BANK ) {
								std::wstring wsMapped;
								CDisasmDocument::AppendHex( wsMapped, ui32Mapped, 2 );
								fText( _DEC_WS_70B811DD_Bank_mapped, wsMapped );
							}
							else { fText( _DEC_WS_70B811DD_Bank_mapped, CSecureWString( _DEC_WS_629B9E5B_Unknown ), false ); }
							const CDisasmDocument::MX_FAR_REF * pfrFar = ddDoc.FarRef( _ui64Address );
							if ( pfrFar ) {
								std::wstring wsFar = ddDoc.AddressText( pfrFar->ui64To, true );
								wsFar += CSecureWString( _DEC_WS_E83FDFD6__in_bank_ );
								CDisasmDocument::AppendHex( wsFar, pfrFar->ui32Bank, 2 );
								fText( _DEC_WS_6B9C9AE5_Reaches, wsFar );
								m_vChips.emplace_back( _DEC_WS_85FB9D66_Other_bank, cColors.crWarning );
							}
						}
						if ( psStep->ui8Target != CDisasmDataFlow::MX_TK_NONE ) {
							fRow( _DEC_WS_4EA2B199_Resolved, { Run( ddDoc.AddressName( psStep->ui64Target ), LabelColor() ), Run( std::wstring( 1, L' ' ), cColors.crText ),
								Run( ddDoc.AddressText( psStep->ui64Target, true ), cColors.crSubtle ) } );
						}
					}
					if ( ddDoc.Analysis().TailCall( _ui64Address ) ) { m_vChips.emplace_back( _DEC_WS_98E5BDC0_Tail_call, RGB( 0x0B, 0x5C, 0x9E ) ); }

					CLsCode::MX_TRANSLATION tTrans;
					if ( ddDoc.Arch() && ddDoc.Lift( _ui64Address, tTrans ) ) {
						fHeading( _DEC_WS_FBDDBE1B_LS_code );
						std::vector<std::wstring> vLines;
						CLsPrinter::Translation( tTrans, ddDoc.Arch()->Lifter(), vLines );
						if ( vLines.empty() ) { fText( _DEC_WS_B1CC94C4_Effect, CSecureWString( _DEC_WS_DFA2AFF1_None ), false ); }
						for ( size_t I = 0; I < vLines.size() && I < MX_L_LS_LINES; ++I ) {
							MX_ROW rRow;
							rRow.vValue = LsRuns( vLines[I] );
							rRow.bWide = true;
							m_vRows.push_back( rRow );
						}
						if ( vLines.size() > MX_L_LS_LINES ) {
							MX_ROW rRow;
							std::wstring wsMore( 1, wchar_t( 0x2026 ) );
							wsMore.push_back( L' ' );
							wsMore += std::to_wstring( vLines.size() - MX_L_LS_LINES );
							wsMore += CSecureWString( _DEC_WS_EC152AE0__more__Edit_____Copy_Function_as_LS_code_shows_all_ );
							rRow.vValue = { Run( wsMore, cColors.crSubtle ) };
							rRow.bWide = true;
							m_vRows.push_back( rRow );
						}
						if ( !tTrans.bExact ) { fText( _DEC_WS_6F8F552A_Note, CSecureWString( _DEC_WS_0C568C72_Some_effects_are_approximated ), false ); }
					}
				}
				else if ( ui8Kind == CDisasmDocument::MX_LK_DEFINED || ui8Kind == CDisasmDocument::MX_LK_STRING ) {
					uint64_t ui64Item = 0;
					uint32_t ui32Count = 0;
					const uint8_t ui8Type = ddDoc.DataTypeAt( _ui64Address, ui64Item, ui32Count );
					const CSecureWString swsTypes[CDisasmDocument::MX_DT_TOTAL] = { _DEC_WS_7C2DB2EC_Undefined, _DEC_WS_3DF23550_Byte, _DEC_WS_63C3DA2F_Word, _DEC_WS_325B9851_Double_word, _DEC_WS_FA40517B_Quad_word,
						_DEC_WS_08647191_Float, _DEC_WS_DD4BF7D9_Double, _DEC_WS_FDB95134_Pointer, _DEC_WS_9912B79F_String, _DEC_WS_3ADB5CA2_UTF_16_string };
					fHeading( _DEC_WS_FD15B47F_Data_Item );
					std::wstring wsType = ui8Type < CDisasmDocument::MX_DT_TOTAL ? std::wstring( swsTypes[ui8Type] ) : std::wstring();
					if ( ui8Type == CDisasmDocument::MX_DT_STRING || ui8Type == CDisasmDocument::MX_DT_STRING16 ) {
						wsType += CSecureWString( _DEC_WS_43865999___ );
						wsType += std::to_wstring( ui32Count ? ui32Count - 1 : 0 );
						wsType += CSecureWString( _DEC_WS_34B81743__characters );
					}
					else if ( ui32Count > 1 ) {
						wsType.push_back( L' ' );
						wsType.push_back( wchar_t( 0x00D7 ) );
						wsType.push_back( L' ' );
						wsType += std::to_wstring( ui32Count );
					}
					fText( _DEC_WS_2CECF817_Type, wsType, false );
					uint64_t ui64DefStart = 0;
					CDisasmDocument::MX_DATA_DEF ddDef;
					fText( _DEC_WS_FBB2DB53_Defined_by, ddDoc.DataDefAt( _ui64Address, ui64DefStart, ddDef ) ? CSecureWString( _DEC_WS_5E263EF6_You ) :
						(ui8Kind == CDisasmDocument::MX_LK_STRING ? CSecureWString( _DEC_WS_93C4D332_String_search ) : CSecureWString( _DEC_WS_D832197C_The_size_the_code_reads_it_with )), false );
					if ( ui64Item != _ui64Address ) { fRow( _DEC_WS_BF298A20_Item, { Run( ddDoc.AddressName( ui64Item ), LabelColor() ) } ); }
					if ( ui8Kind == CDisasmDocument::MX_LK_STRING ) {
						MX_ROW rRow;
						rRow.vValue = { Run( ltText.wsOperands, TokenColor( MX_DTK_STRING ) ) };
						rRow.bWide = true;
						m_vRows.push_back( rRow );
					}
				}
				else if ( ui8Kind == CDisasmDocument::MX_LK_DATA || ui8Kind == CDisasmDocument::MX_LK_FILL || ui8Kind == CDisasmDocument::MX_LK_POINTER ) {
					uint8_t ui8Bytes[8] = {};
					const size_t sGot = ddDoc.Analysis().Read( _ui64Address, ui8Bytes, 8 );
					if ( sGot ) {
						fHeading( _DEC_WS_0DC15C5D_Data );
						std::wstring wsByte = Hex( ddDoc, ui8Bytes[0], 2 );
						wsByte.append( 2, L' ' );
						wsByte += std::to_wstring( ui8Bytes[0] );
						wsByte.append( 2, L' ' );
						wsByte += std::to_wstring( int( int8_t( ui8Bytes[0] ) ) );
						fText( _DEC_WS_3DF23550_Byte, wsByte );
						std::wstring wsBits;
						for ( int I = 7; I >= 0; --I ) {
							wsBits.push_back( (ui8Bytes[0] >> I) & 1 ? L'1' : L'0' );
							if ( I == 4 ) { wsBits.push_back( L' ' ); }
						}
						fText( _DEC_WS_C14CEC33_Binary, wsBits );
						const uint32_t ui32Ptr = ddDoc.Arch() ? ddDoc.Arch()->PointerBytes() : 2;
						auto fValue = [&]( const CSecureWString &_swsLabel, uint32_t _ui32Bytes ) {
							if ( sGot < _ui32Bytes ) { return; }
							uint64_t ui64V = 0;
							for ( uint32_t I = _ui32Bytes; I--; ) { ui64V = (ui64V << 8) | ui8Bytes[I]; }
							std::vector<MX_RUN> vRuns = { Run( Hex( ddDoc, ui64V, _ui32Bytes * 2 ), cColors.crText ) };
							if ( _ui32Bytes == ui32Ptr ) {
								vRuns.push_back( Run( std::wstring( 2, L' ' ), cColors.crText ) );
								vRuns.push_back( Run( ddDoc.AddressName( ui64V ), LabelColor() ) );
							}
							fRow( _swsLabel, vRuns );
						};
						fValue( _DEC_WS_63C3DA2F_Word, 2 );
						if ( ui32Ptr >= 4 ) { fValue( _DEC_WS_89E4A399_Dword, 4 ); }
						if ( ui32Ptr >= 8 ) { fValue( _DEC_WS_21E4BB6B_Qword, 8 ); }
					}
				}
			}
		}
		catch ( ... ) {
			m_vRows.clear();
			m_vTitle.clear();
			m_vChips.clear();
		}
		if ( m_pwLabel && m_pwComment ) {
			const bool bEdit = m_bValid;
			::EnableWindow( m_pwLabel->Wnd(), bEdit );
			::EnableWindow( m_pwComment->Wnd(), bEdit );
			if ( bEdit ) {
				const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
				const HWND hFocus = ::GetFocus();
				if ( !bSame || hFocus != m_pwLabel->Wnd() ) { ::SetWindowTextW( m_pwLabel->Wnd(), ddDoc.UserLabel( _ui64Address ).c_str() ); }
				if ( !bSame || hFocus != m_pwComment->Wnd() ) { ::SetWindowTextW( m_pwComment->Wnd(), ddDoc.UserComment( _ui64Address ).c_str() ); }
				CSecureWString swsAuto;
				int64_t i64Off = 0;
				if ( !ddDoc.AddressToSymbol( _ui64Address, swsAuto, i64Off ) || i64Off ) { swsAuto = _DEC_WS_10DA7CFA_Name_this_address__N_; }
				::SendMessageW( m_pwLabel->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(swsAuto.c_str()) );
			}
			else {
				::SetWindowTextW( m_pwLabel->Wnd(), std::wstring().c_str() );
				::SetWindowTextW( m_pwComment->Wnd(), std::wstring().c_str() );
			}
		}
		int iH = Scale( 12 ) + FontHeight( MX_F_HEADING ) + Scale( 8 );
		if ( !m_vChips.empty() ) { iH += FontHeight( MX_F_SMALL ) + Scale( 12 ); }
		iH += RowsHeight() + Scale( 10 );
		m_iEditsY = iH;
		iH += (FontHeight( MX_F_SMALL ) + Scale( 4 ) + FontHeight( MX_F_NORMAL ) + Scale( 10 ) + Scale( 8 )) * 2 + Scale( 8 );
		SetContentHeight( iH );
		LayOut();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gives the keyboard focus to the label box.
	 **/
	void CDisasmInspectorPanel::FocusLabel() {
		if ( !m_pwLabel || !m_bValid ) { return; }
		SetScrollY( m_iEditsY );
		::SetFocus( m_pwLabel->Wnd() );
		::SendMessageW( m_pwLabel->Wnd(), EM_SETSEL, 0, -1 );
	}

	/**
	 * Gives the keyboard focus to the comment box.
	 **/
	void CDisasmInspectorPanel::FocusComment() {
		if ( !m_pwComment || !m_bValid ) { return; }
		SetScrollY( m_iEditsY );
		::SetFocus( m_pwComment->Wnd() );
		::SendMessageW( m_pwComment->Wnd(), EM_SETSEL, 0, -1 );
	}

	/**
	 * Places the edit boxes.
	 **/
	void CDisasmInspectorPanel::LayOut() {
		if ( !Wnd() ) { return; }
		const int iW = int( ClientRect().Width() );
		int iY = m_iEditsY - ScrollY();
		const int iEditH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		for ( CWidget * pwEdit : { m_pwLabel, m_pwComment } ) {
			iY += FontHeight( MX_F_SMALL ) + Scale( 4 );
			if ( pwEdit && pwEdit->Wnd() ) { ::SetWindowPos( pwEdit->Wnd(), NULL, Scale( 12 ), iY, std::max( iW - Scale( 24 ), Scale( 40 ) ), iEditH, SWP_NOZORDER | SWP_NOACTIVATE ); }
			iY += iEditH + Scale( 8 );
		}
	}

	/**
	 * Applies the text of an edit box.
	 *
	 * \param _wId The ID of the box.
	 **/
	void CDisasmInspectorPanel::Apply( WORD _wId ) {
		if ( !m_pdvhHost || !m_bValid ) { return; }
		if ( _wId == MX_CI_LABEL ) { m_pdvhHost->LabelEdited( m_ui64Address, ControlText( m_pwLabel ) ); }
		else if ( _wId == MX_CI_COMMENT ) { m_pdvhHost->CommentEdited( m_ui64Address, ControlText( m_pwComment ) ); }
	}

	/**
	 * Colors a line of LS-code.
	 *
	 * \param _wsLine The line.
	 * \return Returns the runs.
	 **/
	std::vector<CDisasmPanel::MX_RUN> CDisasmInspectorPanel::LsRuns( const std::wstring &_wsLine ) {
		const MX_COLORS & cColors = Colors();
		std::vector<MX_RUN> vRuns;
		size_t I = 0;
		while ( I < _wsLine.size() ) {
			const wchar_t wcC = _wsLine[I];
			size_t J = I + 1;
			COLORREF crColor = cColors.crText;
			if ( wcC == L'0' && I + 1 < _wsLine.size() && (_wsLine[I+1] == L'x' || _wsLine[I+1] == L'X') ) {
				while ( J < _wsLine.size() && std::iswxdigit( _wsLine[J] ) ) { ++J; }
				if ( J < _wsLine.size() && (_wsLine[J] == L'x' || _wsLine[J] == L'X') ) { ++J; }
				while ( J < _wsLine.size() && std::iswxdigit( _wsLine[J] ) ) { ++J; }
				crColor = TokenColor( MX_DTK_IMMEDIATE );
			}
			else if ( std::iswalpha( wcC ) || wcC == L'_' ) {
				bool bUpper = std::iswupper( wcC ) != 0;
				while ( J < _wsLine.size() && (std::iswalnum( _wsLine[J] ) || _wsLine[J] == L'_') ) {
					bUpper = bUpper || std::iswupper( _wsLine[J] );
					++J;
				}
				const bool bTemp = wcC == L't' && J > I + 1 && std::iswdigit( _wsLine[I+1] );
				if ( bTemp ) { crColor = cColors.crSubtle; }
				else if ( bUpper ) { crColor = TokenColor( MX_DTK_REGISTER ); }
				else { crColor = TokenColor( MX_DTK_MNEMONIC ); }
			}
			else if ( std::iswdigit( wcC ) ) {
				while ( J < _wsLine.size() && std::iswdigit( _wsLine[J] ) ) { ++J; }
				crColor = cColors.crSubtle;
			}
			else {
				while ( J < _wsLine.size() && !std::iswalnum( _wsLine[J] ) && _wsLine[J] != L'_' ) { ++J; }
				crColor = TokenColor( MX_DTK_OPERATOR );
			}
			if ( !vRuns.empty() && vRuns.back().crColor == crColor ) { vRuns.back().wsText.append( _wsLine, I, J - I ); }
			else { vRuns.push_back( Run( _wsLine.substr( I, J - I ), crColor ) ); }
			I = J;
		}
		return vRuns;
	}

	/**
	 * Draws the panel.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmInspectorPanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		int iY = Scale( 12 ) - ScrollY();
		if ( !m_bValid ) {
			LSW_RECT rText = _rClient;
			rText.left = Scale( 12 );
			rText.top = Scale( 12 );
			rText.bottom = rText.top + FontHeight( MX_F_NORMAL ) + Scale( 6 );
			Text( _hDc, m_swsEmpty.c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}
		else {
			if ( !m_vTitle.empty() ) { DrawRuns( _hDc, m_vTitle, Scale( 12 ), iY, FontHeight( MX_F_HEADING ) + Scale( 4 ), iW - Scale( 12 ), MX_F_HEADING ); }
			iY += FontHeight( MX_F_HEADING ) + Scale( 8 );
			if ( !m_vChips.empty() ) {
				int iX = Scale( 12 );
				for ( const auto & pChip : m_vChips ) {
					const int iTw = TextWidth( _hDc, pChip.first.c_str(), MX_F_SMALL );
					LSW_RECT rChip;
					rChip.left = iX;
					rChip.right = iX + iTw + Scale( 14 );
					rChip.top = iY;
					rChip.bottom = iY + FontHeight( MX_F_SMALL ) + Scale( 6 );
					if ( rChip.right > iW - Scale( 8 ) ) { break; }
					FillRoundRect( _hDc, rChip, Scale( 9 ), Blend( cColors.crBack, pChip.second, 0.14 ), Blend( cColors.crBack, pChip.second, 0.5 ), true );
					Text( _hDc, pChip.first.c_str(), rChip, MX_F_SMALL, pChip.second, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					iX = rChip.right + Scale( 6 );
				}
				iY += FontHeight( MX_F_SMALL ) + Scale( 12 );
			}
			const int iLabelW = std::min( Scale( 92 ), iW / 3 );
			DrawRows( _hDc, Scale( 12 ), iY, iW - Scale( 24 ), iLabelW );
		}
		int iEditY = m_iEditsY - ScrollY();
		for ( size_t I = 0; I < 2; ++I ) {
			LSW_RECT rLabel = _rClient;
			rLabel.left = Scale( 12 );
			rLabel.top = iEditY;
			rLabel.bottom = iEditY + FontHeight( MX_F_SMALL ) + Scale( 4 );
			Text( _hDc, m_swsEditLabels[I].c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX );
			iEditY = rLabel.bottom + FontHeight( MX_F_NORMAL ) + Scale( 10 ) + Scale( 8 );
		}
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmInspectorPanel::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		SetContentHeight( m_iContentH );
		LayOut();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles keys typed into the edit boxes.
	 *
	 * \param _hWnd The window.
	 * \param _uMsg The message.
	 * \param _wParam The first parameter.
	 * \param _lParam The second parameter.
	 * \param _uIdSubclass The subclass ID.
	 * \param _dwRefData The CDisasmInspectorPanel.
	 * \return Returns the result of the message.
	 **/
	LRESULT CALLBACK CDisasmInspectorPanel::EditProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData ) {
		CDisasmInspectorPanel * pdipThis = reinterpret_cast<CDisasmInspectorPanel *>(_dwRefData);
		switch ( _uMsg ) {
			case WM_GETDLGCODE : {
				if ( _wParam == VK_RETURN || _wParam == VK_ESCAPE ) { return DLGC_WANTALLKEYS | ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam ); }
				break;
			}
			case WM_KEYDOWN : {
				if ( (_wParam == VK_RETURN || _wParam == VK_ESCAPE) && pdipThis && pdipThis->m_pdvhHost ) {
					const WORD wId = WORD( ::GetDlgCtrlID( _hWnd ) );
					if ( _wParam == VK_RETURN ) { pdipThis->Apply( wId ); }
					else { pdipThis->Inspect( pdipThis->m_ui64Address, pdipThis->m_bValid ); }
					pdipThis->m_pdvhHost->FocusListing();
					return 0;
				}
				break;
			}
			case WM_CHAR : {
				if ( _wParam == L'\r' || _wParam == 0x1B ) { return 0; }
				break;
			}
			case WM_NCDESTROY : {
				::RemoveWindowSubclass( _hWnd, EditProc, _uIdSubclass );
				break;
			}
			default : {}
		}
		return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
	}


	// == CDisasmRegistersPanel.
	CDisasmRegistersPanel::CDisasmRegistersPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsEmpty = _DEC_WS_F639517F_Registers_appear_while_disassembling_a_running_emulator_with_Live_Sync_on_;
			m_swsFlags = _DEC_WS_1E1A74A6_Status_flags;
			m_swsInstruction = _DEC_WS_B534221E_Current_instruction;
			m_swsStartsAt = _DEC_WS_88FCFDB2_Starts_at;
			m_swsCycle = _DEC_WS_7147FE97_Cycle;
			m_swsNoInstruction = _DEC_WS_F9276D6A_The_emulator_does_not_report_where_the_current_instruction_starts__so_PC__which_can_point_into_the_middle_of_an_instruction__is_used_instead_;
			m_swsStates[0] = _DEC_WS_9B44409B_Mid_instruction;
			m_swsStates[1] = _DEC_WS_790EC47A_Interrupt;
			m_swsStates[2] = _DEC_WS_915C9049_Reset;
			m_swsStates[3] = _DEC_WS_86C6C5CB_Halted;
			m_swsStates[4] = _DEC_WS_D9D87D22_Stalled;
		}
		catch ( ... ) {}
	}

	/**
	 * Shows registers.
	 *
	 * \param _cCpu The registers.
	 * \param _bAvailable True if the source can supply registers.
	 **/
	void CDisasmRegistersPanel::SetCpu( const CDisasmDocument::MX_CPU &_cCpu, bool _bAvailable ) {
		m_cPrev = m_cCpu;
		m_cCpu = _cCpu;
		m_bAvailable = _bAvailable;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Draws the panel.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmRegistersPanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		bool bAny = false;
		const CDisasmArch * pdaArch = m_pdvhHost ? m_pdvhHost->DisasmDocument().Arch() : nullptr;
		const uint32_t ui32Regs = pdaArch ? uint32_t( std::min<size_t>( { size_t( m_cCpu.ui32Count ), pdaArch->Registers().size(), size_t( CDisasmDocument::MX_DL_CPU_REGISTERS ) } ) ) : 0;
		for ( uint32_t I = 0; I < ui32Regs; ++I ) { bAny = bAny || m_cCpu.bValid[I]; }
		if ( !m_bAvailable || !bAny || !pdaArch ) {
			LSW_RECT rText = _rClient;
			rText.left = Scale( 12 );
			rText.right = iW - Scale( 12 );
			rText.top = Scale( 12 );
			LSW_SELECTOBJECT soFont( _hDc, Font( MX_F_NORMAL ) );
			::SetTextColor( _hDc, cColors.crSubtle );
			::SetBkMode( _hDc, TRANSPARENT );
			::DrawTextW( _hDc, m_swsEmpty.c_str(), -1, &rText, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const std::vector<CDisasmArch::MX_REGISTER> & vRegs = pdaArch->Registers();
		const int iCols = iW >= Scale( 300 ) ? 3 : 2;
		const int iGap = Scale( 8 );
		const int iCardW = (iW - Scale( 24 ) - iGap * (iCols - 1)) / iCols;
		const int iCardH = FontHeight( MX_F_SMALL ) + FontHeight( MX_F_HEADING ) + Scale( 16 );
		int iIdx = 0;
		for ( uint32_t ui32Reg = 0; ui32Reg < ui32Regs; ++ui32Reg ) {
			const int iX = Scale( 12 ) + (iIdx % iCols) * (iCardW + iGap);
			const int iY = Scale( 12 ) + (iIdx / iCols) * (iCardH + iGap);
			++iIdx;
			LSW_RECT rCard;
			rCard.left = iX;
			rCard.right = iX + iCardW;
			rCard.top = iY;
			rCard.bottom = iY + iCardH;
			const bool bChanged = m_cCpu.bValid[ui32Reg] && m_cPrev.bValid[ui32Reg] && m_cPrev.ui64Values[ui32Reg] != m_cCpu.ui64Values[ui32Reg];
			FillRoundRect( _hDc, rCard, Scale( 6 ), bChanged ? Blend( cColors.crBack, cColors.crWarning, 0.12 ) : cColors.crCard, cColors.crBorder, true );
			LSW_RECT rName = rCard;
			rName.left += Scale( 10 );
			rName.top += Scale( 6 );
			rName.bottom = rName.top + FontHeight( MX_F_SMALL );
			Text( _hDc, vRegs[ui32Reg].swsName.c_str(), rName, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			LSW_RECT rValue = rCard;
			rValue.left += Scale( 10 );
			rValue.top = rName.bottom + Scale( 2 );
			rValue.bottom = rCard.bottom - Scale( 6 );
			std::wstring wsValue;
			if ( m_cCpu.bValid[ui32Reg] ) { wsValue = Hex( ddDoc, m_cCpu.ui64Values[ui32Reg], std::max<uint32_t>( vRegs[ui32Reg].ui16Bits / 4, 2 ) ); }
			else { wsValue.push_back( wchar_t( 0x2014 ) ); }
			Text( _hDc, wsValue.c_str(), rValue, MX_F_HEADING, bChanged ? cColors.crBad : cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			if ( m_cCpu.bValid[ui32Reg] && vRegs[ui32Reg].ui8Role != CDisasmArch::MX_RR_PROGRAM_COUNTER && vRegs[ui32Reg].ui16Bits <= 16 ) {
				LSW_RECT rDec = rValue;
				rDec.right -= Scale( 8 );
				Text( _hDc, std::to_wstring( m_cCpu.ui64Values[ui32Reg] ).c_str(), rDec, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
		}
		int iY = Scale( 12 ) + ((iIdx + iCols - 1) / iCols) * (iCardH + iGap) + Scale( 4 );
		LSW_RECT rHead = _rClient;
		rHead.left = Scale( 12 );
		rHead.top = iY;
		rHead.bottom = iY + FontHeight( MX_F_BOLD ) + Scale( 4 );
		Text( _hDc, m_swsFlags.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		iY = rHead.bottom + Scale( 6 );
		const std::vector<CDisasmArch::MX_FLAG> & vFlags = pdaArch->StatusFlags();
		const uint32_t ui32Status = pdaArch->RegisterWithRole( CDisasmArch::MX_RR_STATUS );
		const bool bStatus = ui32Status < ui32Regs && m_cCpu.bValid[ui32Status];
		const uint64_t ui64P = bStatus ? m_cCpu.ui64Values[ui32Status] : 0;
		const int iFlags = std::max( int( vFlags.size() ), 1 );
		const int iChip = std::max( std::min( (iW - Scale( 24 ) - Scale( 4 ) * (iFlags - 1)) / iFlags, Scale( 30 ) ), Scale( 12 ) );
		for ( int I = 0; I < int( vFlags.size() ); ++I ) {
			const bool bSet = bStatus && ((ui64P >> vFlags[size_t( I )].ui8Bit) & 1);
			LSW_RECT rChip;
			rChip.left = Scale( 12 ) + I * (iChip + Scale( 4 ));
			rChip.right = rChip.left + iChip;
			rChip.top = iY;
			rChip.bottom = iY + iChip;
			FillRoundRect( _hDc, rChip, Scale( 4 ), bSet ? cColors.crAccent : cColors.crCard, bSet ? cColors.crAccent : cColors.crBorder, true );
			const wchar_t wcF[2] = { vFlags[size_t( I )].wcLetter, 0 };
			Text( _hDc, wcF, rChip, MX_F_BOLD, bSet ? RGB( 0xFF, 0xFF, 0xFF ) : cColors.crDisabled, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}

		iY += iChip + Scale( 14 );
		LSW_RECT rInstrHead = _rClient;
		rInstrHead.left = Scale( 12 );
		rInstrHead.top = iY;
		rInstrHead.bottom = iY + FontHeight( MX_F_BOLD ) + Scale( 4 );
		Text( _hDc, m_swsInstruction.c_str(), rInstrHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		iY = rInstrHead.bottom + Scale( 6 );
		if ( !m_cCpu.bInstruction ) {
			LSW_RECT rNote = _rClient;
			rNote.left = Scale( 12 );
			rNote.right = iW - Scale( 12 );
			rNote.top = iY;
			LSW_SELECTOBJECT soFont( _hDc, Font( MX_F_SMALL ) );
			::SetTextColor( _hDc, cColors.crSubtle );
			::SetBkMode( _hDc, TRANSPARENT );
			::DrawTextW( _hDc, m_swsNoInstruction.c_str(), -1, &rNote, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		const CDisasmSource::MX_INSTRUCTION & iInstr = m_cCpu.iInstruction;
		const int iRowH = FontHeight( MX_F_HEADING ) + Scale( 4 );
		LSW_RECT rLabel = _rClient;
		rLabel.left = Scale( 12 );
		rLabel.right = rLabel.left + std::min( Scale( 80 ), iW / 3 );
		rLabel.top = iY;
		rLabel.bottom = iY + iRowH;
		Text( _hDc, m_swsStartsAt.c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		LSW_RECT rAddr = rLabel;
		rAddr.left = rLabel.right;
		rAddr.right = iW - Scale( 12 );
		std::wstring wsAddr;
		if ( iInstr.ui32Flags & CDisasmSource::MX_IF_RESET ) { wsAddr.push_back( wchar_t( 0x2014 ) ); }
		else { wsAddr = Hex( ddDoc, iInstr.ui64Address, ddDoc.AddressDigits() ); }
		Text( _hDc, wsAddr.c_str(), rAddr, MX_F_HEADING, cColors.crAccent, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		if ( iInstr.ui64Cycles ) {
			std::wstring wsCycle = m_swsCycle.c_str();
			wsCycle.push_back( L' ' );
			wsCycle += std::to_wstring( iInstr.ui64Cycles );
			Text( _hDc, wsCycle.c_str(), rAddr, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}
		iY = rLabel.bottom + Scale( 6 );
		int iX = Scale( 12 );
		const COLORREF crStates[5] = { cColors.crWarning, RGB( 0x0B, 0x5C, 0x9E ), cColors.crBad, cColors.crBad, RGB( 0xB2, 0x5E, 0x00 ) };
		for ( uint32_t I = 0; I < 5; ++I ) {
			if ( !(iInstr.ui32Flags & (1U << I)) ) { continue; }
			const int iTw = TextWidth( _hDc, m_swsStates[I].c_str(), MX_F_SMALL );
			LSW_RECT rState;
			rState.left = iX;
			rState.right = iX + iTw + Scale( 14 );
			rState.top = iY;
			rState.bottom = iY + FontHeight( MX_F_SMALL ) + Scale( 6 );
			if ( rState.right > iW - Scale( 8 ) ) { break; }
			FillRoundRect( _hDc, rState, Scale( 9 ), Blend( cColors.crBack, crStates[I], 0.14 ), Blend( cColors.crBack, crStates[I], 0.5 ), true );
			Text( _hDc, m_swsStates[I].c_str(), rState, MX_F_SMALL, crStates[I], DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			iX = rState.right + Scale( 6 );
		}
	}

	/**
	 * Handles WM_LBUTTONDBLCLK (going to the address in PC).
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmRegistersPanel::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		uint64_t ui64Address = 0;
		bool bExact = false;
		if ( m_pdvhHost && m_cCpu.CurrentInstruction( ui64Address, bExact ) ) { m_pdvhHost->GoTo( ui64Address, true ); }
		return LSW_H_HANDLED;
	}


	// == CDisasmXrefPanel.
	CDisasmXrefPanel::CDisasmXrefPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsColumns[0] = _DEC_WS_19280E4E_From;
			m_swsColumns[1] = _DEC_WS_2CECF817_Type;
			m_swsColumns[2] = _DEC_WS_FD266E81_Instruction;
			m_swsColumns[3] = _DEC_WS_33D8746B_Function;
			m_swsEmpty = _DEC_WS_7F68D6AC_Nothing_refers_to_this_address_;
		}
		catch ( ... ) {}
	}

	/**
	 * Shows the references to an address.
	 *
	 * \param _ui64Address The address.
	 * \param _bValid False if there is nothing to show.
	 **/
	void CDisasmXrefPanel::ShowReferencesTo( uint64_t _ui64Address, bool _bValid ) {
		const bool bSame = m_bShown && _bValid && m_ui64Shown == _ui64Address;
		m_ui64Shown = _ui64Address;
		m_bShown = _bValid;
		m_vRefs.clear();
		m_swsHeading.clear();
		if ( !bSame ) {
			m_sTop = 0;
			m_sSel = SIZE_MAX;
		}
		m_sHot = SIZE_MAX;
		try {
			if ( _bValid && m_pdvhHost && m_pdvhHost->DisasmDocument().Source() ) {
				const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
				const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
				m_swsHeading = _DEC_WS_B513A573_References_to_;
				m_swsHeading += ddDoc.AddressName( _ui64Address );
				m_swsHeading.push_back( L' ' );
				m_swsHeading.push_back( L'(' );
				m_swsHeading += ddDoc.AddressText( _ui64Address, true );
				m_swsHeading.push_back( L')' );
				const auto pRange = daAnalysis.XrefsTo( _ui64Address );
				for ( size_t I = pRange.first; I < pRange.second && m_vRefs.size() < 20000; ++I ) {
					const CDisasmAnalysis::MX_XREF & xRef = daAnalysis.Xrefs()[I];
					MX_REF rRef;
					rRef.ui64From = xRef.ui64From;
					rRef.bUp = xRef.ui64From < _ui64Address;
					const uint32_t ui32Func = daAnalysis.FunctionAt( xRef.ui64From );
					if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
						rRef.wsWhere = ddDoc.FunctionName( ui32Func );
						const uint64_t ui64Start = daAnalysis.Functions()[ui32Func].ui64Start;
						rRef.wsFrom = rRef.wsWhere;
						if ( xRef.ui64From != ui64Start ) {
							rRef.wsFrom.push_back( L'+' );
							CDisasmDocument::AppendHex( rRef.wsFrom, xRef.ui64From - ui64Start, 1 );
						}
					}
					else { rRef.wsFrom = ddDoc.AddressName( xRef.ui64From ); }
					rRef.wsKind = ddDoc.XrefKindName( xRef.ui8Kind );
					if ( xRef.bIndexed ) {
						rRef.wsKind.push_back( L' ' );
						rRef.wsKind.push_back( wchar_t( 0x00B7 ) );
						rRef.wsKind.push_back( L' ' );
						rRef.wsKind += CSecureWString( _DEC_WS_F6298F46_table );
					}
					const size_t sLine = ddDoc.LineOf( xRef.ui64From );
					CDisasmDocument::MX_LINE_TEXT ltText;
					if ( sLine != SIZE_MAX && ddDoc.LineText( sLine, ltText ) ) { LineRuns( ltText, rRef.vInstr ); }
					m_vRefs.push_back( rRef );
				}
				m_swsHeading.append( 2, L' ' );
				m_swsHeading.push_back( wchar_t( 0x00B7 ) );
				m_swsHeading.append( 2, L' ' );
				m_swsHeading += std::to_wstring( m_vRefs.size() );
			}
		}
		catch ( ... ) { m_vRefs.clear(); }
		if ( m_sSel != SIZE_MAX && m_sSel >= m_vRefs.size() ) { m_sSel = SIZE_MAX; }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height of a row.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmXrefPanel::RowHeight() {
		return std::max( FontHeight( MX_F_MONO ), FontHeight( MX_F_NORMAL ) ) + Scale( 7 );
	}

	/**
	 * Gets the top of the list.
	 *
	 * \return Returns the top.
	 **/
	int CDisasmXrefPanel::ListTop() {
		return Scale( 8 ) + FontHeight( MX_F_BOLD ) + Scale( 8 ) + FontHeight( MX_F_SMALL ) + Scale( 8 );
	}

	/**
	 * Gets the row at a point.
	 *
	 * \param _iY The vertical position.
	 * \return Returns the index of the row, or SIZE_MAX.
	 **/
	size_t CDisasmXrefPanel::RowAt( int _iY ) const {
		if ( _iY < ListTop() ) { return SIZE_MAX; }
		const size_t sIdx = m_sTop + size_t( (_iY - ListTop()) / std::max( RowHeight(), 1 ) );
		return sIdx < m_vRefs.size() ? sIdx : SIZE_MAX;
	}

	/**
	 * Updates the scroll bar.
	 **/
	void CDisasmXrefPanel::UpdateScroll() {
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( RowHeight(), 1 ), 1 ) );
		const size_t sMax = m_vRefs.size() > sPage ? m_vRefs.size() - sPage : 0;
		m_sTop = std::min( m_sTop, sMax );
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		siInfo.nMin = 0;
		siInfo.nMax = int( m_vRefs.size() ? m_vRefs.size() - 1 : 0 );
		siInfo.nPage = UINT( sPage );
		siInfo.nPos = int( m_sTop );
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
	}

	/**
	 * Draws the panel.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmXrefPanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		LSW_RECT rHead = _rClient;
		rHead.left = Scale( 12 );
		rHead.right = iW - Scale( 12 );
		rHead.top = Scale( 8 );
		rHead.bottom = rHead.top + FontHeight( MX_F_BOLD );
		Text( _hDc, m_swsHeading.empty() ? m_swsEmpty.c_str() : m_swsHeading.c_str(), rHead, MX_F_BOLD, m_swsHeading.empty() ? cColors.crSubtle : cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		const int iColFrom = Scale( 30 ), iColType = iColFrom + std::max( iW / 5, Scale( 140 ) ), iColInstr = iColType + Scale( 120 ), iColFunc = std::max( iColInstr + Scale( 220 ), iW - Scale( 170 ) );
		LSW_RECT rCols = _rClient;
		rCols.top = rHead.bottom + Scale( 6 );
		rCols.bottom = ListTop() - Scale( 2 );
		::FillRect( _hDc, &rCols, lsw::CBase::BrushCache().Brush( cColors.crPanel ) );
		const int iColX[4] = { iColFrom, iColType, iColInstr, iColFunc };
		for ( size_t I = 0; I < 4; ++I ) {
			LSW_RECT rCol = rCols;
			rCol.left = iColX[I];
			Text( _hDc, m_swsColumns[I].c_str(), rCol, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}
		if ( !m_swsHeading.empty() && m_vRefs.empty() ) {
			LSW_RECT rText = _rClient;
			rText.left = Scale( 12 );
			rText.top = ListTop() + Scale( 4 );
			rText.bottom = rText.top + RowHeight();
			Text( _hDc, m_swsEmpty.c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			return;
		}
		const int iRh = RowHeight();
		for ( size_t I = m_sTop; I < m_vRefs.size(); ++I ) {
			const int iY = ListTop() + int( I - m_sTop ) * iRh;
			if ( iY >= int( _rClient.bottom ) ) { break; }
			const MX_REF & rRef = m_vRefs[I];
			LSW_RECT rRow;
			rRow.left = Scale( 4 );
			rRow.right = iW - Scale( 4 );
			rRow.top = iY;
			rRow.bottom = iY + iRh;
			if ( I == m_sSel ) { FillRoundRect( _hDc, rRow, Scale( 4 ), m_bFocused ? cColors.crSelected : Blend( cColors.crBack, cColors.crSelected, 0.55 ), cColors.crSelected, false ); }
			else if ( I == m_sHot ) { FillRoundRect( _hDc, rRow, Scale( 4 ), cColors.crHover, cColors.crHover, false ); }
			LSW_RECT rIcon = rRow;
			rIcon.left = Scale( 8 );
			rIcon.right = iColFrom - Scale( 4 );
			const wchar_t wcArrow[2] = { rRef.bUp ? wchar_t( 0x2191 ) : wchar_t( 0x2193 ), 0 };
			Text( _hDc, wcArrow, rIcon, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			LSW_RECT rCell = rRow;
			rCell.left = iColFrom;
			rCell.right = iColType - Scale( 8 );
			Text( _hDc, rRef.wsFrom.c_str(), rCell, MX_F_MONO, LabelColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			rCell.left = iColType;
			rCell.right = iColInstr - Scale( 8 );
			Text( _hDc, rRef.wsKind.c_str(), rCell, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			DrawRuns( _hDc, rRef.vInstr, iColInstr, iY, iRh, iColFunc - Scale( 8 ), MX_F_MONO, m_pdvhHost );
			rCell.left = iColFunc;
			rCell.right = iW - Scale( 8 );
			Text( _hDc, rRef.wsWhere.c_str(), rCell, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_VSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( RowHeight(), 1 ), 1 ) );
		switch ( _uScrollType ) {
			case SB_LINEUP : { m_sTop = m_sTop ? m_sTop - 1 : 0; break; }
			case SB_LINEDOWN : { ++m_sTop; break; }
			case SB_PAGEUP : { m_sTop = m_sTop > sPage ? m_sTop - sPage : 0; break; }
			case SB_PAGEDOWN : { m_sTop += sPage; break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { m_sTop = size_t( std::max( siInfo.nTrackPos, 0 ) ); }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		const int iMove = ::MulDiv( -GET_WHEEL_DELTA_WPARAM( _dwVirtKeys ), 3, WHEEL_DELTA );
		if ( iMove < 0 ) { m_sTop = m_sTop > size_t( -iMove ) ? m_sTop - size_t( -iMove ) : 0; }
		else { m_sTop += size_t( iMove ); }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != SIZE_MAX ) { m_sSel = sIdx; }
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDBLCLK.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != SIZE_MAX && m_pdvhHost ) { m_pdvhHost->GoTo( m_vRefs[sIdx].ui64From, true ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != m_sHot ) {
			m_sHot = sIdx;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_KEYDOWN.
	 *
	 * \param _uiKeyCode The key.
	 * \param _uiFlags The flags.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmXrefPanel::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( m_vRefs.empty() ) { return LSW_H_CONTINUE; }
		size_t sSel = m_sSel == SIZE_MAX ? 0 : m_sSel;
		switch ( _uiKeyCode ) {
			case VK_UP : { sSel = sSel ? sSel - 1 : 0; break; }
			case VK_DOWN : { sSel = std::min( sSel + 1, m_vRefs.size() - 1 ); break; }
			case VK_RETURN : {
				if ( m_pdvhHost ) { m_pdvhHost->GoTo( m_vRefs[sSel].ui64From, true ); }
				return LSW_H_HANDLED;
			}
			default : { return LSW_H_CONTINUE; }
		}
		m_sSel = sSel;
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( RowHeight(), 1 ), 1 ) );
		if ( m_sSel < m_sTop ) { m_sTop = m_sSel; }
		else if ( m_sSel >= m_sTop + sPage ) { m_sTop = m_sSel - sPage + 1; }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}


	// == CDisasmFlowPanel.
	CDisasmFlowPanel::CDisasmFlowPanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsEmpty[0] = _DEC_WS_D50AA156_Open_something_to_disassemble_to_see_its_control_flow_;
			m_swsEmpty[1] = _DEC_WS_F9EDEB9C_Move_the_caret_into_a_function_to_see_its_control_flow_;
			m_swsEmpty[2] = _DEC_WS_577E1514_This_function_is_too_large_to_draw_;
			m_swsEmpty[3] = _DEC_WS_0436E193_The_control_flow_could_not_be_drawn_;
			m_swsWords[0] = _DEC_WS_2DFED239__blocks;
			m_swsWords[1] = _DEC_WS_5EA24A33__instructions;
			m_swsWords[2] = _DEC_WS_10622E66__entry_;
			m_swsWords[3] = _DEC_WS_BE43EFCA_does_not_return;
			m_swsWords[4] = _DEC_WS_03C21ECF_jumps_to_an_unknown_address;
			m_swsWords[5] = _DEC_WS_1BDFEF14__more_instructions;
			m_swsWords[6] = _DEC_WS_39B58FA4_stops;
			m_swsWords[7] = _DEC_WS_F357C4AA__block;
			m_swsWords[8] = _DEC_WS_73D94D2D__instruction;
			m_swsCallWords[0] = _DEC_WS_09725204__functions;
			m_swsCallWords[1] = _DEC_WS_AAEF0F07__calls;
			m_swsCallWords[2] = _DEC_WS_5289D776__callers;
			m_swsCallWords[3] = _DEC_WS_5DE6D747_more_calls_are_not_shown;
			m_swsCallWords[4] = _DEC_WS_863C63F6_Group_of_;
			m_swsCallWords[5] = _DEC_WS_CB745F59__function;
			m_swsCallWords[6] = _DEC_WS_EA29283B__call;
			m_swsCallWords[7] = _DEC_WS_EE5F30E6__caller;
			m_swsCallWords[8] = _DEC_WS_7E2E1A2F__center_;
			m_swsCallWords[9] = _DEC_WS_FEC6411C_Double_click_to_expand;
		}
		catch ( ... ) {}
	}
	CDisasmFlowPanel::~CDisasmFlowPanel() {
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_T_REBUILD ); }
	}

	/**
	 * Shows the graph of the function that holds the caret, and marks the instruction at the caret.
	 *
	 * \param _ui64Address The address of the caret.
	 * \param _bValid False if there is no caret.
	 **/
	void CDisasmFlowPanel::ShowCaret( uint64_t _ui64Address, bool _bValid ) {
		m_ui64Caret = _ui64Address;
		m_bCaret = _bValid && m_pdvhHost && m_pdvhHost->DisasmDocument().Source();
		if ( !m_bCaret ) {
			if ( !m_bBuilt || m_ui8Result != CDisasmFlowGraph::MX_BR_NO_FUNCTION || !m_dfgGraph.Blocks().empty() ) { Rebuild( false ); }
			return;
		}
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
		const uint32_t ui32Func = ddDoc.IsCodeSpace() ? daAnalysis.FunctionAt( _ui64Address ) : uint32_t( CDisasmAnalysis::MX_AV_NO_FUNCTION );
		const bool bFunc = ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION && ui32Func < daAnalysis.Functions().size();
		const uint64_t ui64Func = bFunc ? daAnalysis.Functions()[ui32Func].ui64Start : 0;
		bool bSame = false;
		if ( m_bBuilt ) {
			switch ( m_ui8Result ) {
				case CDisasmFlowGraph::MX_BR_OK : {}
				case CDisasmFlowGraph::MX_BR_TOO_LARGE : { bSame = bFunc && ui64Func == m_ui64Function; break; }
				case CDisasmFlowGraph::MX_BR_NO_FUNCTION : { bSame = !bFunc; break; }
				default : {}
			}
		}
		if ( !bSame ) {
			if ( m_bPending && Wnd() ) { ::KillTimer( Wnd(), MX_T_REBUILD ); }
			m_bPending = false;
			Rebuild( false );
			return;
		}
		if ( ddDoc.Revision() != m_ui64Revision ) {
			const uint64_t ui64Now = ::GetTickCount64();
			if ( m_ui64BuildTime >= MX_FPL_SLOW_BUILD && ui64Now - m_ui64BuildTick < MX_FPL_REBUILD_DELAY ) {
				if ( !m_bPending && Wnd() && ::SetTimer( Wnd(), MX_T_REBUILD, MX_FPL_REBUILD_DELAY, NULL ) ) { m_bPending = true; }
			}
			else {
				Rebuild( true );
				return;
			}
		}
		const size_t sBlock = ShownBlockOf( _ui64Address );
		m_sCaretBlock = sBlock;
		if ( sBlock != SIZE_MAX && sBlock < m_vText.size() ) {
			const std::vector<uint64_t> & vAddrs = m_vText[sBlock].vAddresses;
			auto aIt = std::upper_bound( vAddrs.begin(), vAddrs.end(), _ui64Address );
			const size_t sRow = (aIt == vAddrs.begin() || m_vText[sBlock].bCollapsed) ? SIZE_MAX : size_t( aIt - vAddrs.begin() ) - 1;
			EnsureVisible( sBlock, sRow, false );
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the graph (after options that change the text of instructions change).
	 **/
	void CDisasmFlowPanel::Refresh() {
		if ( m_bBuilt ) { Rebuild( true ); }
	}

	/**
	 * Sets what the pane draws.
	 *
	 * \param _ui8Mode The MX_FLOW_MODES value.
	 **/
	void CDisasmFlowPanel::SetMode( uint8_t _ui8Mode ) {
		const uint8_t ui8Mode = _ui8Mode == MX_FM_CALLS ? uint8_t( MX_FM_CALLS ) : uint8_t( MX_FM_FLOW );
		if ( ui8Mode == m_ui8Mode ) { return; }
		m_ui8Mode = ui8Mode;
		try {
			if ( m_ui8Mode == MX_FM_CALLS ) {
				m_swsEmpty[0] = _DEC_WS_736DA92A_Open_something_to_disassemble_to_see_its_call_graph_;
				m_swsEmpty[1] = _DEC_WS_1CBB41C1_Move_the_caret_into_a_function_to_see_what_calls_it_and_what_it_calls_;
				m_swsEmpty[2] = _DEC_WS_6F879F4C_This_call_graph_is_too_large_to_draw_;
				m_swsEmpty[3] = _DEC_WS_4C137515_The_call_graph_could_not_be_drawn_;
			}
			else {
				m_swsEmpty[0] = _DEC_WS_D50AA156_Open_something_to_disassemble_to_see_its_control_flow_;
				m_swsEmpty[1] = _DEC_WS_F9EDEB9C_Move_the_caret_into_a_function_to_see_its_control_flow_;
				m_swsEmpty[2] = _DEC_WS_577E1514_This_function_is_too_large_to_draw_;
				m_swsEmpty[3] = _DEC_WS_0436E193_The_control_flow_could_not_be_drawn_;
			}
		}
		catch ( ... ) {}
		if ( m_bBuilt ) { Rebuild( false ); }
	}

	/**
	 * Builds the graph and the text of its blocks, then lays it out.
	 *
	 * \param _bKeepView If true, the zoom and scroll position are kept (the same function was rebuilt).
	 **/
	void CDisasmFlowPanel::Rebuild( bool _bKeepView ) {
		const uint64_t ui64Start = ::GetTickCount64();
		m_bBuilt = true;
		m_wsFunction.clear();
		m_dfgFull.Clear();
		m_vCallNodes.clear();
		m_ui8Result = CDisasmFlowGraph::MX_BR_NO_FUNCTION;
		try {
			BuildFull();
		}
		catch ( ... ) {
			m_dfgFull.Clear();
			m_ui8Result = CDisasmFlowGraph::MX_BR_FAILED;
		}
		Arrange();
		m_ui64BuildTick = ::GetTickCount64();
		m_ui64BuildTime = m_ui64BuildTick - ui64Start;
		if ( !_bKeepView ) {
			m_dZoom = 1.0;
			m_iScrollX = 0;
			m_iScrollY = 0;
		}
		UpdateScroll();
		if ( !_bKeepView && m_ui8Result == CDisasmFlowGraph::MX_BR_OK ) {
			const size_t sShow = m_sCaretBlock != SIZE_MAX ? m_sCaretBlock : m_dfgGraph.Entry();
			if ( sShow < m_dfgGraph.Blocks().size() ) { EnsureVisible( sShow, SIZE_MAX, true ); }
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Builds the whole graph (the control flow, or the neighborhood in the call graph).
	 **/
	void CDisasmFlowPanel::BuildFull() {
		if ( !m_bCaret || !m_pdvhHost || !m_pdvhHost->DisasmDocument().Source() ) { return; }
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		m_ui64Revision = ddDoc.Revision();
		if ( m_ui8Mode == MX_FM_FLOW ) {
			m_ui8Result = m_dfgFull.Build( ddDoc, m_ui64Caret );
			m_ui64Function = m_dfgFull.Start();
			if ( m_dfgFull.Function() != CDisasmAnalysis::MX_AV_NO_FUNCTION ) { m_wsFunction = ddDoc.FunctionName( m_dfgFull.Function() ); }
			return;
		}
		const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
		const uint32_t ui32Func = ddDoc.IsCodeSpace() ? daAnalysis.FunctionAt( m_ui64Caret ) : uint32_t( CDisasmAnalysis::MX_AV_NO_FUNCTION );
		if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION || ui32Func >= daAnalysis.Functions().size() ) { return; }
		m_ui64Function = daAnalysis.Functions()[ui32Func].ui64Start;
		m_wsFunction = ddDoc.FunctionName( ui32Func );
		const CDisasmCallGraph & dcgCalls = ddDoc.Calls();
		std::vector<CDisasmCallGraph::MX_GRAPH_NODE> vNodes;
		std::vector<CDisasmCallGraph::MX_GRAPH_EDGE> vEdges;
		if ( !dcgCalls.Neighborhood( ui32Func, m_oCalls, vNodes, vEdges ) ) {
			m_ui8Result = CDisasmFlowGraph::MX_BR_FAILED;
			return;
		}
		std::vector<CDisasmFlowGraph::MX_BLOCK> vBlocks( vNodes.size() );
		m_vCallNodes.resize( vNodes.size() );
		for ( size_t I = 0; I < vNodes.size(); ++I ) {
			CDisasmFlowGraph::MX_BLOCK & bBlock = vBlocks[I];
			m_vCallNodes[I] = vNodes[I].ui32Node;
			bBlock.ui64Start = dcgCalls.Address( daAnalysis, vNodes[I].ui32Node );
			bBlock.ui64End = bBlock.ui64Start;
			if ( dcgCalls.IsFunction( vNodes[I].ui32Node ) ) {
				const CDisasmAnalysis::MX_FUNCTION & fFunc = daAnalysis.Functions()[vNodes[I].ui32Node];
				bBlock.ui64End = fFunc.ui64End;
				if ( fFunc.bNoReturn ) { bBlock.ui8Flags |= CDisasmFlowGraph::MX_BF_NO_RETURN; }
			}
			else { bBlock.ui8Flags |= CDisasmFlowGraph::MX_BF_EXTERNAL; }
			if ( !vNodes[I].i32Depth ) { bBlock.ui8Flags |= CDisasmFlowGraph::MX_BF_ENTRY; }
			if ( vNodes[I].bMore ) { bBlock.ui8Flags |= CDisasmFlowGraph::MX_BF_INDIRECT; }
		}
		std::vector<CDisasmFlowGraph::MX_EDGE> vOut;
		vOut.reserve( vEdges.size() );
		for ( const auto & geEdge : vEdges ) {
			CDisasmFlowGraph::MX_EDGE eEdge;
			eEdge.ui32From = geEdge.ui32From;
			eEdge.ui32To = geEdge.ui32To;
			switch ( geEdge.ui8Kind ) {
				case CDisasmCallGraph::MX_CK_TAIL : { eEdge.ui8Kind = CDisasmFlowGraph::MX_EK_JUMP; break; }
				case CDisasmCallGraph::MX_CK_POINTER : { eEdge.ui8Kind = CDisasmFlowGraph::MX_EK_CASE; break; }
				default : { eEdge.ui8Kind = CDisasmFlowGraph::MX_EK_NEXT; }
			}
			if ( geEdge.ui32Count > 1 ) {
				eEdge.wsLabel.push_back( wchar_t( 0x00D7 ) );
				eEdge.wsLabel += std::to_wstring( geEdge.ui32Count );
			}
			vOut.push_back( std::move( eEdge ) );
		}
		m_dfgFull.SetGraph( std::move( vBlocks ), std::move( vOut ), 0 );
		m_ui8Result = CDisasmFlowGraph::MX_BR_OK;
	}

	/**
	 * Collapses the groups, makes the text of the blocks drawn, and lays them out.
	 **/
	void CDisasmFlowPanel::Arrange() {
		m_vText.clear();
		m_vSelected.clear();
		m_vShownAs.clear();
		m_sHotBlock = SIZE_MAX;
		m_sHotRow = SIZE_MAX;
		m_sCaretBlock = SIZE_MAX;
		m_dfgGraph.Clear();
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK || !m_pdvhHost ) { return; }
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const std::vector<CDisasmFlowGraph::MX_BLOCK> & vFull = m_dfgFull.Blocks();
			std::vector<MX_GROUP_STATE> * pvStates = Groups();
			std::vector<CDisasmFlowGraph::MX_GROUP> vGroups;
			if ( pvStates ) {
				std::map<uint64_t, uint32_t> mByStart;
				for ( uint32_t B = 0; B < uint32_t( vFull.size() ); ++B ) { mByStart.emplace( vFull[B].ui64Start, B ); }
				vGroups.resize( pvStates->size() );
				for ( size_t G = 0; G < pvStates->size(); ++G ) {
					vGroups[G].bCollapsed = (*pvStates)[G].bCollapsed;
					for ( uint64_t ui64Member : (*pvStates)[G].vMembers ) {
						auto aIt = mByStart.find( ui64Member );
						if ( aIt != mByStart.end() ) { vGroups[G].vMembers.push_back( aIt->second ); }
					}
					if ( vGroups[G].vMembers.size() < 2 ) { vGroups[G].bCollapsed = false; }
				}
			}
			std::vector<CDisasmFlowGraph::MX_BLOCK> vBlocks;
			std::vector<CDisasmFlowGraph::MX_EDGE> vEdges;
			size_t sEntry = SIZE_MAX;
			std::vector<uint32_t> vGroupOf;
			if ( !CDisasmFlowGraph::Collapse( vFull, m_dfgFull.Edges(), m_dfgFull.Entry(), vGroups, vBlocks, vEdges, sEntry, m_vShownAs, vGroupOf ) ) {
				m_ui8Result = CDisasmFlowGraph::MX_BR_FAILED;
				return;
			}
			m_dfgGraph.SetGraph( std::move( vBlocks ), std::move( vEdges ), sEntry );
			const std::vector<CDisasmFlowGraph::MX_BLOCK> & vShown = m_dfgGraph.Blocks();
			m_vText.resize( vShown.size() );
			m_vSelected.assign( vShown.size(), 0 );
			std::vector<uint32_t> vExpandedGroup( vFull.size(), UINT32_MAX );
			for ( uint32_t G = 0; G < uint32_t( vGroups.size() ); ++G ) {
				if ( vGroups[G].bCollapsed ) { continue; }
				for ( uint32_t ui32Member : vGroups[G].vMembers ) {
					if ( ui32Member < vExpandedGroup.size() && vExpandedGroup[ui32Member] == UINT32_MAX ) { vExpandedGroup[ui32Member] = G; }
				}
			}
			HDC hDc = ::GetDC( Wnd() );
			int iCharW = Scale( 8 );
			if ( hDc ) {
				const wchar_t wcZero[2] = { L'0', 0 };
				iCharW = std::max( TextWidth( hDc, wcZero, MX_F_MONO ), 1 );
			}
			const int iPadX = Scale( 10 );
			const CDisasmCallGraph * pdcgCalls = m_ui8Mode == MX_FM_CALLS ? &ddDoc.Calls() : nullptr;
			const std::wstring wsDot( { L' ', wchar_t( 0x00B7 ), L' ' } );
			auto fSubtle = [&]( std::vector<MX_RUN> &_vRow, const std::wstring &_wsText ) { _vRow.push_back( Run( _wsText, Colors().crSubtle ) ); };
			for ( size_t B = 0; B < vShown.size(); ++B ) {
				const CDisasmFlowGraph::MX_BLOCK & bBlock = vShown[B];
				MX_BLOCK_TEXT & btText = m_vText[B];
				const std::wstring wsPlain = ddDoc.AddressText( bBlock.ui64Start, false );
				btText.wsAddress = wsPlain;
				size_t sZeros = 0;
				while ( btText.wsAddress.size() - sZeros > 8 && btText.wsAddress[sZeros] == L'0' ) { ++sZeros; }
				btText.wsAddress.erase( 0, sZeros );
				btText.wsName = ddDoc.AddressName( bBlock.ui64Start );
				if ( btText.wsName == wsPlain || btText.wsName == ddDoc.AddressText( bBlock.ui64Start, true ) ) { btText.wsName.clear(); }
				size_t sChars = 0;
				const uint32_t ui32Group = B < vGroupOf.size() ? vGroupOf[B] : UINT32_MAX;
				if ( ui32Group != UINT32_MAX && pvStates && ui32Group < pvStates->size() ) {
					btText.ui32Group = ui32Group;
					btText.bCollapsed = true;
					btText.wsName = (*pvStates)[ui32Group].wsTitle;
					btText.vAddresses = bBlock.vInstructions;
					const size_t sMembers = vGroups[ui32Group].vMembers.size();
					if ( m_ui8Mode == MX_FM_CALLS ) {
						for ( size_t M = 0; M < sMembers && btText.vRows.size() < 8; ++M ) {
							btText.vRows.emplace_back();
							std::wstring wsMember = ddDoc.AddressName( vFull[vGroups[ui32Group].vMembers[M]].ui64Start );
							btText.vRows.back().push_back( Run( wsMember, LabelColor() ) );
							btText.vRows.back().back().ui8Kind = MX_DTK_SYMBOL;
							sChars = std::max( sChars, wsMember.size() );
						}
						btText.sHidden = sMembers - btText.vRows.size();
					}
					else {
						btText.vRows.emplace_back();
						std::wstring wsInfo = std::to_wstring( sMembers );
						wsInfo += m_swsWords[0];
						wsInfo += wsDot;
						wsInfo += std::to_wstring( bBlock.vInstructions.size() );
						wsInfo += bBlock.vInstructions.size() == 1 ? m_swsWords[8] : m_swsWords[1];
						fSubtle( btText.vRows.back(), wsInfo );
						sChars = wsInfo.size();
					}
					btText.wsNote = m_swsCallWords[9];
				}
				else if ( m_ui8Mode == MX_FM_CALLS ) {
					const size_t sFull = size_t( std::find( m_vShownAs.begin(), m_vShownAs.end(), uint32_t( B ) ) - m_vShownAs.begin() );
					if ( sFull < vExpandedGroup.size() && vExpandedGroup[sFull] != UINT32_MAX && pvStates ) {
						btText.ui32Group = vExpandedGroup[sFull];
						btText.wsTag = (*pvStates)[btText.ui32Group].wsTitle;
					}
					if ( pdcgCalls && sFull < m_vCallNodes.size() && pdcgCalls->IsFunction( m_vCallNodes[sFull] ) ) {
						const uint32_t ui32Node = m_vCallNodes[sFull];
						btText.wsName = ddDoc.FunctionName( ui32Node );
						const CDisasmAnalysis::MX_FUNCTION & fFunc = ddDoc.Analysis().Functions()[ui32Node];
						btText.vRows.emplace_back();
						std::wstring wsInfo = std::to_wstring( fFunc.ui32Instructions );
						wsInfo += fFunc.ui32Instructions == 1 ? m_swsWords[8] : m_swsWords[1];
						const size_t sCallers = pdcgCalls->Callers( ui32Node ).size(), sCallees = pdcgCalls->Callees( ui32Node ).size();
						wsInfo += wsDot;
						wsInfo += std::to_wstring( sCallers );
						wsInfo += sCallers == 1 ? m_swsCallWords[7] : m_swsCallWords[2];
						wsInfo += wsDot;
						wsInfo += std::to_wstring( sCallees );
						wsInfo += sCallees == 1 ? m_swsCallWords[6] : m_swsCallWords[1];
						fSubtle( btText.vRows.back(), wsInfo );
						sChars = wsInfo.size();
					}
					if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_INDIRECT ) { btText.wsNote = m_swsCallWords[3]; }
				}
				else {
					const size_t sFull = size_t( std::find( m_vShownAs.begin(), m_vShownAs.end(), uint32_t( B ) ) - m_vShownAs.begin() );
					if ( sFull < vExpandedGroup.size() && vExpandedGroup[sFull] != UINT32_MAX && pvStates ) {
						btText.ui32Group = vExpandedGroup[sFull];
						btText.wsTag = (*pvStates)[btText.ui32Group].wsTitle;
					}
					btText.vAddresses = bBlock.vInstructions;
					const size_t sShownRows = std::min<size_t>( bBlock.vInstructions.size(), MX_FPL_MAX_ROWS );
					btText.sHidden = bBlock.vInstructions.size() - sShownRows;
					std::vector<CDisasmDocument::MX_LINE_TEXT> vLines( sShownRows );
					size_t sMnemonic = 0;
					for ( size_t I = 0; I < sShownRows; ++I ) {
						const size_t sLine = ddDoc.LineOf( bBlock.vInstructions[I] );
						if ( sLine == SIZE_MAX || !ddDoc.LineText( sLine, vLines[I] ) ) { vLines[I] = CDisasmDocument::MX_LINE_TEXT(); }
						sMnemonic = std::max( sMnemonic, std::min<size_t>( vLines[I].wsMnemonic.size(), MX_FPL_MAX_MNEMONIC ) );
					}
					btText.vRows.resize( sShownRows );
					for ( size_t I = 0; I < sShownRows; ++I ) {
						LineRuns( vLines[I], btText.vRows[I] );
						if ( !btText.vRows[I].empty() && btText.vRows[I][0].wsText.size() < sMnemonic && vLines[I].wsOperands.size() ) {
							btText.vRows[I][0].wsText.resize( sMnemonic, L' ' );
						}
						size_t sRow = 0;
						for ( const auto & rRun : btText.vRows[I] ) { sRow += rRun.wsText.size(); }
						sChars = std::max( sChars, sRow );
					}
				}
				int iW = int( sChars ) * iCharW;
				if ( hDc ) {
					int iTitle = TextWidth( hDc, btText.wsAddress.c_str(), MX_F_MONO );
					if ( !btText.wsName.empty() ) { iTitle += Scale( 10 ) + TextWidth( hDc, btText.wsName.c_str(), MX_F_MONO ); }
					if ( btText.bCollapsed ) { iTitle += Scale( 18 ); }
					if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_ENTRY ) { iTitle += Scale( 6 ) + TextWidth( hDc, (m_ui8Mode == MX_FM_CALLS ? m_swsCallWords[8] : m_swsWords[2]).c_str(), MX_F_SMALL ); }
					if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL ) { iTitle += Scale( 16 ); }
					if ( !btText.wsTag.empty() ) { iTitle += Scale( 10 ) + TextWidth( hDc, btText.wsTag.c_str(), MX_F_SMALL ); }
					iW = std::max( iW, iTitle );
					const CSecureWString * pswsNote = EndNote( B );
					if ( pswsNote ) { iW = std::max( iW, TextWidth( hDc, pswsNote->c_str(), MX_F_SMALL ) ); }
					else if ( !btText.wsNote.empty() ) { iW = std::max( iW, TextWidth( hDc, btText.wsNote.c_str(), MX_F_SMALL ) ); }
				}
				iW = std::clamp( iW + iPadX * 2, Scale( 110 ), Scale( 640 ) );
				int iH = TitleHeight();
				if ( !(bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL) || btText.bCollapsed || RowsOf( B ) ) { iH += int( RowsOf( B ) ) * RowHeight() + Scale( 6 ); }
				m_dfgGraph.SetBlockSize( B, iW, iH );
			}
			CDisasmFlowGraph::MX_METRICS mMetrics;
			mMetrics.i32NodeGap = Scale( 34 );
			mMetrics.i32LayerGap = Scale( 34 );
			mMetrics.i32TrackGap = Scale( 7 );
			mMetrics.i32LaneGap = Scale( 10 );
			mMetrics.i32Margin = Scale( 16 );
			mMetrics.i32LabelHeight = FontHeight( MX_F_MONO ) + Scale( 4 );
			mMetrics.i32Arrow = Scale( 7 );
			mMetrics.i32PortInset = Scale( 18 );
			int32_t i32Widest = Scale( 40 );
			for ( size_t E = 0; E < m_dfgGraph.Edges().size(); ++E ) {
				const std::wstring & wsLabel = m_dfgGraph.Edges()[E].wsLabel;
				if ( wsLabel.empty() ) { continue; }
				const int32_t i32W = (hDc ? TextWidth( hDc, wsLabel.c_str(), MX_F_MONO ) : int32_t( wsLabel.size() ) * iCharW) + Scale( 12 );
				m_dfgGraph.SetLabelWidth( E, i32W );
				i32Widest = std::max( i32Widest, i32W );
			}
			mMetrics.i32LabelWidth = i32Widest;
			if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
			m_dfgGraph.Layout( mMetrics );
			m_sCaretBlock = ShownBlockOf( m_ui64Caret );
		}
		catch ( ... ) {
			m_vText.clear();
			m_vSelected.clear();
			m_dfgGraph.Clear();
			m_ui8Result = CDisasmFlowGraph::MX_BR_FAILED;
		}
	}

	/**
	 * Gets the block drawn for an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the block in m_dfgGraph, or SIZE_MAX.
	 **/
	size_t CDisasmFlowPanel::ShownBlockOf( uint64_t _ui64Address ) const {
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK ) { return SIZE_MAX; }
		size_t sFull = SIZE_MAX;
		if ( m_ui8Mode == MX_FM_CALLS ) {
			if ( !m_pdvhHost ) { return SIZE_MAX; }
			const uint32_t ui32Func = m_pdvhHost->DisasmDocument().Analysis().FunctionAt( _ui64Address );
			if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { return SIZE_MAX; }
			for ( size_t I = 0; I < m_vCallNodes.size(); ++I ) {
				if ( m_vCallNodes[I] == ui32Func ) {
					sFull = I;
					break;
				}
			}
		}
		else { sFull = m_dfgFull.BlockOf( _ui64Address ); }
		if ( sFull >= m_vShownAs.size() ) { return SIZE_MAX; }
		return m_vShownAs[sFull];
	}

	/**
	 * Gets the groups of the graph shown.
	 *
	 * \return Returns the groups, or nullptr if there are none.
	 **/
	std::vector<CDisasmFlowPanel::MX_GROUP_STATE> * CDisasmFlowPanel::Groups() {
		auto aIt = m_mGroups.find( GroupKey() );
		if ( aIt == m_mGroups.end() || aIt->second.empty() ) { return nullptr; }
		return &aIt->second;
	}

	/**
	 * Groups the selected blocks (and the members of selected groups) into a new collapsed group.
	 **/
	void CDisasmFlowPanel::GroupSelected() {
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK || !m_pdvhHost ) { return; }
		try {
			std::vector<MX_GROUP_STATE> & vStates = m_mGroups[GroupKey()];
			std::vector<uint64_t> vMembers;
			std::vector<uint32_t> vAbsorbed;
			const std::vector<CDisasmFlowGraph::MX_BLOCK> & vFull = m_dfgFull.Blocks();
			for ( size_t F = 0; F < vFull.size() && F < m_vShownAs.size(); ++F ) {
				const uint32_t ui32Shown = m_vShownAs[F];
				if ( ui32Shown >= m_vSelected.size() || !m_vSelected[ui32Shown] ) { continue; }
				vMembers.push_back( vFull[F].ui64Start );
				if ( ui32Shown < m_vText.size() && m_vText[ui32Shown].ui32Group != UINT32_MAX ) { vAbsorbed.push_back( m_vText[ui32Shown].ui32Group ); }
			}
			std::sort( vMembers.begin(), vMembers.end() );
			vMembers.erase( std::unique( vMembers.begin(), vMembers.end() ), vMembers.end() );
			if ( vMembers.size() < 2 ) {
				if ( m_pdvhHost ) { m_pdvhHost->ViewStatus( _DEC_WS_A9EAAAA2_Ctrl_click_two_or_more_blocks_to_choose_what_to_group__then_press_G_, true ); }
				return;
			}
			std::sort( vAbsorbed.begin(), vAbsorbed.end() );
			vAbsorbed.erase( std::unique( vAbsorbed.begin(), vAbsorbed.end() ), vAbsorbed.end() );
			for ( size_t I = vAbsorbed.size(); I--; ) {
				if ( vAbsorbed[I] < vStates.size() ) { vStates.erase( vStates.begin() + vAbsorbed[I] ); }
			}
			for ( auto & gsState : vStates ) {
				auto aEnd = std::remove_if( gsState.vMembers.begin(), gsState.vMembers.end(), [&]( uint64_t _ui64A ) { return std::binary_search( vMembers.begin(), vMembers.end(), _ui64A ); } );
				gsState.vMembers.erase( aEnd, gsState.vMembers.end() );
			}
			vStates.erase( std::remove_if( vStates.begin(), vStates.end(), []( const MX_GROUP_STATE &_gsS ) { return _gsS.vMembers.size() < 2; } ), vStates.end() );
			MX_GROUP_STATE gsNew;
			gsNew.vMembers = vMembers;
			gsNew.bCollapsed = true;
			gsNew.wsTitle = m_swsCallWords[4];
			gsNew.wsTitle += std::to_wstring( vMembers.size() );
			gsNew.wsTitle += m_ui8Mode == MX_FM_CALLS ? m_swsCallWords[0] : m_swsWords[0];
			vStates.push_back( std::move( gsNew ) );
		}
		catch ( ... ) {}
		Arrange();
		UpdateScroll();
		if ( m_sCaretBlock != SIZE_MAX ) { EnsureVisible( m_sCaretBlock, SIZE_MAX, false ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Collapses or expands a group, or removes it.
	 *
	 * \param _ui32Group The index of the group.
	 * \param _ui32Command MX_FC_COLLAPSE, MX_FC_EXPAND, or MX_FC_UNGROUP.
	 **/
	void CDisasmFlowPanel::ChangeGroup( uint32_t _ui32Group, uint32_t _ui32Command ) {
		std::vector<MX_GROUP_STATE> * pvStates = Groups();
		if ( !pvStates || _ui32Group >= pvStates->size() ) { return; }
		switch ( _ui32Command ) {
			case MX_FC_COLLAPSE : { (*pvStates)[_ui32Group].bCollapsed = true; break; }
			case MX_FC_EXPAND : { (*pvStates)[_ui32Group].bCollapsed = false; break; }
			case MX_FC_UNGROUP : { pvStates->erase( pvStates->begin() + _ui32Group ); break; }
			default : { return; }
		}
		Arrange();
		UpdateScroll();
		if ( m_sCaretBlock != SIZE_MAX ) { EnsureVisible( m_sCaretBlock, SIZE_MAX, false ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Collapses or expands every group.
	 *
	 * \param _bCollapse True to collapse, false to expand.
	 **/
	void CDisasmFlowPanel::ChangeAllGroups( bool _bCollapse ) {
		std::vector<MX_GROUP_STATE> * pvStates = Groups();
		if ( !pvStates ) { return; }
		for ( auto & gsState : (*pvStates) ) { gsState.bCollapsed = _bCollapse; }
		Arrange();
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the color that marks a group.
	 *
	 * \param _ui32Group The index of the group.
	 * \return Returns the color.
	 **/
	COLORREF CDisasmFlowPanel::GroupColor( uint32_t _ui32Group ) {
		const COLORREF crColors[] = { RGB( 0x2E, 0x7C, 0xD6 ), RGB( 0xD8, 0x7B, 0x1E ), RGB( 0x2F, 0x9E, 0x5B ), RGB( 0xB0, 0x3A, 0xA8 ), RGB( 0xC4, 0x3B, 0x3B ), RGB( 0x1E, 0x9A, 0xA8 ) };
		return crColors[_ui32Group%std::size( crColors )];
	}

	/**
	 * Gets the minimap: where it is drawn and how much it shrinks the graph.
	 *
	 * \param _rMap Receives the rectangle, in client coordinates.
	 * \param _dScale Receives the scale of the graph in the minimap.
	 * \return Returns true if the minimap is shown.
	 **/
	bool CDisasmFlowPanel::Minimap( LSW_RECT &_rMap, double &_dScale ) const {
		if ( !m_bMinimap || m_ui8Result != CDisasmFlowGraph::MX_BR_OK || m_dfgGraph.Width() <= 0 || m_dfgGraph.Height() <= 0 ) { return false; }
		const LSW_RECT rGraph = GraphRect();
		const int iViewW = int( rGraph.Width() ), iViewH = int( rGraph.Height() );
		if ( double( m_dfgGraph.Width() ) * m_dZoom <= iViewW && double( m_dfgGraph.Height() ) * m_dZoom <= iViewH ) { return false; }
		const int iMaxW = std::min( Scale( 200 ), iViewW / 3 ), iMaxH = std::min( Scale( 160 ), iViewH / 3 );
		if ( iMaxW < Scale( 40 ) || iMaxH < Scale( 30 ) ) { return false; }
		_dScale = std::min( double( iMaxW ) / double( m_dfgGraph.Width() ), double( iMaxH ) / double( m_dfgGraph.Height() ) );
		const int iW = std::max( int( std::ceil( m_dfgGraph.Width() * _dScale ) ), Scale( 12 ) ), iH = std::max( int( std::ceil( m_dfgGraph.Height() * _dScale ) ), Scale( 12 ) );
		const int iMargin = Scale( 10 );
		_rMap.right = rGraph.right - iMargin;
		_rMap.bottom = rGraph.bottom - iMargin;
		_rMap.left = _rMap.right - iW;
		_rMap.top = _rMap.bottom - iH;
		return true;
	}

	/**
	 * Draws the minimap.
	 *
	 * \param _hDc The device context.
	 **/
	void CDisasmFlowPanel::DrawMinimap( HDC _hDc ) const {
		LSW_RECT rMap;
		double dScale = 1.0;
		if ( !Minimap( rMap, dScale ) ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iPad = Scale( 4 );
		LSW_RECT rFrame = rMap;
		rFrame.left -= iPad;
		rFrame.top -= iPad;
		rFrame.right += iPad;
		rFrame.bottom += iPad;
		FillRoundRect( _hDc, rFrame, Scale( 4 ), cColors.crCard, cColors.crBorder, true );
		const std::vector<CDisasmFlowGraph::MX_BLOCK> & vBlocks = m_dfgGraph.Blocks();
		const COLORREF crBlock = Blend( cColors.crBorder, cColors.crSubtle, 0.45 );
		for ( size_t B = 0; B < vBlocks.size(); ++B ) {
			const CDisasmFlowGraph::MX_BLOCK & bBlock = vBlocks[B];
			LSW_RECT rBlock;
			rBlock.left = rMap.left + LONG( bBlock.i32X * dScale );
			rBlock.top = rMap.top + LONG( bBlock.i32Y * dScale );
			rBlock.right = std::max<LONG>( rMap.left + LONG( (bBlock.i32X + bBlock.i32Width) * dScale ), rBlock.left + 1 );
			rBlock.bottom = std::max<LONG>( rMap.top + LONG( (bBlock.i32Y + bBlock.i32Height) * dScale ), rBlock.top + 1 );
			COLORREF crFill = crBlock;
			if ( B == m_sCaretBlock ) { crFill = cColors.crAccent; }
			else if ( B < m_vText.size() && m_vText[B].ui32Group != UINT32_MAX ) { crFill = GroupColor( m_vText[B].ui32Group ); }
			else if ( B < m_vSelected.size() && m_vSelected[B] ) { crFill = Blend( cColors.crAccent, cColors.crBack, 0.5 ); }
			::FillRect( _hDc, &rBlock, lsw::CBase::BrushCache().Brush( crFill ) );
		}
		double dX0, dY0, dX1, dY1;
		const LSW_RECT rGraph = GraphRect();
		ToGraph( rGraph.left, rGraph.top, dX0, dY0 );
		ToGraph( rGraph.right, rGraph.bottom, dX1, dY1 );
		const int iL = std::max( int( rMap.left + dX0 * dScale ), int( rFrame.left ) ), iT = std::max( int( rMap.top + dY0 * dScale ), int( rFrame.top ) );
		const int iR = std::min( int( rMap.left + dX1 * dScale ), int( rFrame.right ) ), iB = std::min( int( rMap.top + dY1 * dScale ), int( rFrame.bottom ) );
		LSW_HPEN hpPen( PS_SOLID, Scale( 2 ), cColors.crAccent );
		LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
		LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
		::Rectangle( _hDc, iL, iT, std::max( iR, iL + 3 ), std::max( iB, iT + 3 ) );
	}

	/**
	 * Scrolls so that the point of the graph under a point of the minimap is in the center.
	 *
	 * \param _iX The horizontal position, in client coordinates.
	 * \param _iY The vertical position, in client coordinates.
	 **/
	void CDisasmFlowPanel::CenterOnMinimap( int _iX, int _iY ) {
		LSW_RECT rMap;
		double dScale = 1.0;
		if ( !Minimap( rMap, dScale ) || dScale <= 0.0 ) { return; }
		const double dGx = std::clamp( double( _iX - rMap.left ) / dScale, 0.0, double( m_dfgGraph.Width() ) );
		const double dGy = std::clamp( double( _iY - rMap.top ) / dScale, 0.0, double( m_dfgGraph.Height() ) );
		const LSW_RECT rGraph = GraphRect();
		ScrollTo( int( std::lround( dGx * m_dZoom - rGraph.Width() / 2.0 ) ), int( std::lround( dGy * m_dZoom - rGraph.Height() / 2.0 ) ) );
	}

	/**
	 * Goes to a block (the start of a function, in call graphs).
	 *
	 * \param _sBlock The index of the block in m_dfgGraph.
	 **/
	void CDisasmFlowPanel::GoToBlock( size_t _sBlock ) {
		if ( !m_pdvhHost || _sBlock >= m_dfgGraph.Blocks().size() ) { return; }
		const CDisasmFlowGraph::MX_BLOCK & bBlock = m_dfgGraph.Blocks()[_sBlock];
		if ( _sBlock < m_vText.size() && m_vText[_sBlock].bCollapsed && m_ui8Mode == MX_FM_CALLS ) { return; }
		m_pdvhHost->GoTo( bBlock.ui64Start, true );
	}

	/**
	 * Shows the context menu and runs the command chosen.
	 *
	 * \param _iX The horizontal position, in screen coordinates.
	 * \param _iY The vertical position, in screen coordinates.
	 * \param _sBlock The block under the mouse, or SIZE_MAX.
	 **/
	void CDisasmFlowPanel::ShowMenu( int _iX, int _iY, size_t _sBlock ) {
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		HMENU hCallers = NULL, hCallees = NULL;
		try {
			const bool bGraph = m_ui8Result == CDisasmFlowGraph::MX_BR_OK;
			size_t sSelected = 0;
			for ( uint8_t ui8Sel : m_vSelected ) { sSelected += ui8Sel ? 1 : 0; }
			const uint32_t ui32Group = (_sBlock < m_vText.size()) ? m_vText[_sBlock].ui32Group : UINT32_MAX;
			const bool bCollapsed = ui32Group != UINT32_MAX && m_vText[_sBlock].bCollapsed;
			const std::vector<MX_GROUP_STATE> * pvStates = Groups();
			const bool bAnyGroups = pvStates && !pvStates->empty();
			auto fItem = [&]( HMENU _hMenu, UINT _uiId, const CSecureWString &_swsText, const wchar_t * _pwcKey, bool _bEnabled, bool _bChecked ) {
				std::wstring wsText = _swsText;
				if ( _pwcKey ) {
					wsText.push_back( L'\t' );
					wsText += _pwcKey;
				}
				::AppendMenuW( _hMenu, MF_STRING | (_bEnabled ? MF_ENABLED : MF_GRAYED) | (_bChecked ? MF_CHECKED : MF_UNCHECKED), _uiId, wsText.c_str() );
			};
			const wchar_t wcCtrlG[] = { L'G', 0 };
			const wchar_t wcM[] = { L'M', 0 }, wcF[] = { L'F', 0 }, wcZero[] = { L'0', 0 }, wcEnter[] = { L'E', L'n', L't', L'e', L'r', 0 };
			if ( _sBlock != SIZE_MAX && bGraph && !(m_ui8Mode == MX_FM_CALLS && bCollapsed) ) {
				fItem( hMenu, MX_FC_GO, m_ui8Mode == MX_FM_CALLS ? CSecureWString( _DEC_WS_D2363704__Go_to_Function ) : CSecureWString( _DEC_WS_0707802E__Go_to_Block ), wcEnter, true, false );
				::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
			}
			fItem( hMenu, MX_FC_GROUP, m_ui8Mode == MX_FM_CALLS ? CSecureWString( _DEC_WS_4F4CE95D_G_roup_Selected_Functions ) : CSecureWString( _DEC_WS_65904D2C_G_roup_Selected_Blocks ), wcCtrlG, bGraph && sSelected >= 2, false );
			fItem( hMenu, bCollapsed ? MX_FC_EXPAND : MX_FC_COLLAPSE, bCollapsed ? CSecureWString( _DEC_WS_9A88F216__Expand_Group ) : CSecureWString( _DEC_WS_4679D1FC__Collapse_Group ), nullptr, ui32Group != UINT32_MAX, false );
			fItem( hMenu, MX_FC_UNGROUP, _DEC_WS_B2CAAF5A__Ungroup, nullptr, ui32Group != UINT32_MAX, false );
			fItem( hMenu, MX_FC_EXPAND_ALL, _DEC_WS_9708C270_E_xpand_All_Groups, nullptr, bAnyGroups, false );
			fItem( hMenu, MX_FC_COLLAPSE_ALL, _DEC_WS_A2DAA016_C_ollapse_All_Groups, nullptr, bAnyGroups, false );
			::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
			fItem( hMenu, MX_FC_MINIMAP, _DEC_WS_F9DC5A81_Show__Minimap, wcM, true, m_bMinimap );
			fItem( hMenu, MX_FC_FIT, _DEC_WS_624081BD__Fit_in_Pane, wcF, bGraph, false );
			fItem( hMenu, MX_FC_ACTUAL, _DEC_WS_0DB03F3A__Actual_Size, wcZero, bGraph, false );
			if ( m_ui8Mode == MX_FM_CALLS ) {
				::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
				hCallers = ::CreatePopupMenu();
				hCallees = ::CreatePopupMenu();
				if ( hCallers && hCallees ) {
					const CSecureWString swsLevels[5] = { CSecureWString( _DEC_WS_DFA2AFF1_None ), CSecureWString( _DEC_WS_09DD60A4_1_Level ), CSecureWString( _DEC_WS_44337279_2_Levels ), CSecureWString( _DEC_WS_889972E7_3_Levels ), CSecureWString( _DEC_WS_825C7BFE_4_Levels ) };
					for ( UINT I = 0; I <= 4; ++I ) {
						fItem( hCallers, MX_FC_CALLERS + I, swsLevels[I], nullptr, true, m_oCalls.ui32CallerDepth == I );
						if ( I ) { fItem( hCallees, MX_FC_CALLEES + I, swsLevels[I], nullptr, true, m_oCalls.ui32CalleeDepth == I ); }
					}
					::AppendMenuW( hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hCallers), CSecureWString( _DEC_WS_1ADE2AF0_C_allers ).c_str() );
					hCallers = NULL;
					::AppendMenuW( hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hCallees), CSecureWString( _DEC_WS_D6C64E16_Call_ees ).c_str() );
					hCallees = NULL;
				}
				fItem( hMenu, MX_FC_OUTSIDE, _DEC_WS_1A2ADF0B_Show_Calls_to__Imports_and_Other_Code, nullptr, true, m_oCalls.bOutside );
			}
			const UINT uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, _iX, _iY, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			hMenu = NULL;
			if ( hCallers ) { ::DestroyMenu( hCallers ); }
			if ( hCallees ) { ::DestroyMenu( hCallees ); }
			const LSW_RECT rGraph = GraphRect();
			const int iCx = int( rGraph.left + rGraph.Width() / 2 ), iCy = int( rGraph.top + rGraph.Height() / 2 );
			switch ( uiCmd ) {
				case MX_FC_GO : { GoToBlock( _sBlock ); break; }
				case MX_FC_GROUP : { GroupSelected(); break; }
				case MX_FC_COLLAPSE : {}
				case MX_FC_EXPAND : {}
				case MX_FC_UNGROUP : { ChangeGroup( ui32Group, uiCmd ); break; }
				case MX_FC_COLLAPSE_ALL : { ChangeAllGroups( true ); break; }
				case MX_FC_EXPAND_ALL : { ChangeAllGroups( false ); break; }
				case MX_FC_MINIMAP : {
					m_bMinimap = !m_bMinimap;
					::InvalidateRect( Wnd(), NULL, FALSE );
					break;
				}
				case MX_FC_FIT : { SetZoom( FitZoom(), iCx, iCy ); break; }
				case MX_FC_ACTUAL : { SetZoom( 1.0, iCx, iCy ); break; }
				case MX_FC_OUTSIDE : {
					m_oCalls.bOutside = !m_oCalls.bOutside;
					Rebuild( false );
					break;
				}
				default : {
					if ( uiCmd >= MX_FC_CALLERS && uiCmd <= MX_FC_CALLERS + 4 ) {
						m_oCalls.ui32CallerDepth = uiCmd - MX_FC_CALLERS;
						Rebuild( false );
					}
					else if ( uiCmd > MX_FC_CALLEES && uiCmd <= MX_FC_CALLEES + 4 ) {
						m_oCalls.ui32CalleeDepth = uiCmd - MX_FC_CALLEES;
						Rebuild( false );
					}
				}
			}
		}
		catch ( ... ) {
			if ( hMenu ) { ::DestroyMenu( hMenu ); }
			if ( hCallers ) { ::DestroyMenu( hCallers ); }
			if ( hCallees ) { ::DestroyMenu( hCallees ); }
		}
	}

	/**
	 * Gets the height of the heading.
	 *
	 * \return Returns the height, in pixels.
	 **/
	int CDisasmFlowPanel::HeaderHeight() {
		return FontHeight( MX_F_BOLD ) + Scale( 14 );
	}

	/**
	 * Gets the height of the title row of a block.
	 *
	 * \return Returns the height, in unmagnified pixels.
	 **/
	int CDisasmFlowPanel::TitleHeight() {
		return std::max( FontHeight( MX_F_MONO ), FontHeight( MX_F_SMALL ) ) + Scale( 10 );
	}

	/**
	 * Gets the height of an instruction row of a block.
	 *
	 * \return Returns the height, in unmagnified pixels.
	 **/
	int CDisasmFlowPanel::RowHeight() {
		return FontHeight( MX_F_MONO ) + Scale( 3 );
	}

	/**
	 * Gets the number of rows drawn in a block (instructions, the note of left-out instructions, and the note of how the block ends).
	 *
	 * \param _sBlock The index of the block.
	 * \return Returns the number of rows.
	 **/
	size_t CDisasmFlowPanel::RowsOf( size_t _sBlock ) const {
		if ( _sBlock >= m_vText.size() ) { return 0; }
		return m_vText[_sBlock].vRows.size() + (m_vText[_sBlock].sHidden ? 1 : 0) + ((EndNote( _sBlock ) || !m_vText[_sBlock].wsNote.empty()) ? 1 : 0);
	}

	/**
	 * Gets the note drawn at the bottom of a block about how it ends.
	 *
	 * \param _sBlock The index of the block.
	 * \return Returns the note, or nullptr.
	 **/
	const CSecureWString * CDisasmFlowPanel::EndNote( size_t _sBlock ) const {
		if ( _sBlock >= m_dfgGraph.Blocks().size() ) { return nullptr; }
		if ( _sBlock < m_vText.size() && m_vText[_sBlock].bCollapsed ) { return nullptr; }
		const uint8_t ui8Flags = m_dfgGraph.Blocks()[_sBlock].ui8Flags;
		if ( ui8Flags & CDisasmFlowGraph::MX_BF_NO_RETURN ) { return &m_swsWords[3]; }
		if ( m_ui8Mode == MX_FM_CALLS ) { return nullptr; }
		if ( ui8Flags & CDisasmFlowGraph::MX_BF_INDIRECT ) { return &m_swsWords[4]; }
		if ( ui8Flags & CDisasmFlowGraph::MX_BF_STOP ) { return &m_swsWords[6]; }
		return nullptr;
	}

	/**
	 * Gets the area in which the graph is drawn.
	 *
	 * \return Returns the area, in client coordinates.
	 **/
	LSW_RECT CDisasmFlowPanel::GraphRect() const {
		LSW_RECT rRect = ClientRect();
		rRect.top = std::min<LONG>( rRect.top + HeaderHeight(), rRect.bottom );
		return rRect;
	}

	/**
	 * Gets the horizontal scroll position actually used (negative to center a narrow graph).
	 *
	 * \return Returns the offset, in pixels.
	 **/
	int CDisasmFlowPanel::OriginX() const {
		const int iView = int( GraphRect().Width() );
		const int iContent = int( std::ceil( double( m_dfgGraph.Width() ) * m_dZoom ) );
		if ( iContent <= iView ) { return -(iView - iContent) / 2; }
		return std::clamp( m_iScrollX, 0, iContent - iView );
	}

	/**
	 * Gets the vertical scroll position actually used (negative to center a short graph).
	 *
	 * \return Returns the offset, in pixels.
	 **/
	int CDisasmFlowPanel::OriginY() const {
		const int iView = int( GraphRect().Height() );
		const int iContent = int( std::ceil( double( m_dfgGraph.Height() ) * m_dZoom ) );
		if ( iContent <= iView ) { return -(iView - iContent) / 2; }
		return std::clamp( m_iScrollY, 0, iContent - iView );
	}

	/**
	 * Converts a point of the client area to a point of the graph.
	 *
	 * \param _iX The horizontal position in the client area.
	 * \param _iY The vertical position in the client area.
	 * \param _dX Receives the horizontal position in the graph.
	 * \param _dY Receives the vertical position in the graph.
	 **/
	void CDisasmFlowPanel::ToGraph( int _iX, int _iY, double &_dX, double &_dY ) const {
		const LSW_RECT rGraph = GraphRect();
		_dX = double( _iX - rGraph.left + OriginX() ) / m_dZoom;
		_dY = double( _iY - rGraph.top + OriginY() ) / m_dZoom;
	}

	/**
	 * Finds the block and row under a point of the client area.
	 *
	 * \param _iX The horizontal position.
	 * \param _iY The vertical position.
	 * \param _sBlock Receives the block, or SIZE_MAX.
	 * \param _sRow Receives the row of an instruction, or SIZE_MAX for the title (or the notes) of the block.
	 * \return Returns true if a block is under the point.
	 **/
	bool CDisasmFlowPanel::HitTest( int _iX, int _iY, size_t &_sBlock, size_t &_sRow ) const {
		_sBlock = SIZE_MAX;
		_sRow = SIZE_MAX;
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK ) { return false; }
		const LSW_RECT rGraph = GraphRect();
		if ( _iY < rGraph.top || _iY >= rGraph.bottom || _iX < rGraph.left || _iX >= rGraph.right ) { return false; }
		LSW_RECT rMap;
		double dScale = 1.0;
		if ( Minimap( rMap, dScale ) && _iX >= rMap.left - Scale( 4 ) && _iX < rMap.right + Scale( 4 ) && _iY >= rMap.top - Scale( 4 ) && _iY < rMap.bottom + Scale( 4 ) ) { return false; }
		double dX, dY;
		ToGraph( _iX, _iY, dX, dY );
		const std::vector<CDisasmFlowGraph::MX_BLOCK> & vBlocks = m_dfgGraph.Blocks();
		for ( size_t B = vBlocks.size(); B--; ) {
			const CDisasmFlowGraph::MX_BLOCK & bBlock = vBlocks[B];
			if ( dX < bBlock.i32X || dX >= bBlock.i32X + bBlock.i32Width || dY < bBlock.i32Y || dY >= bBlock.i32Y + bBlock.i32Height ) { continue; }
			_sBlock = B;
			const double dRow = dY - double( bBlock.i32Y + TitleHeight() );
			if ( dRow >= 0.0 && B < m_vText.size() && !m_vText[B].bCollapsed ) {
				const size_t sRow = size_t( dRow / double( std::max( RowHeight(), 1 ) ) );
				if ( sRow < m_vText[B].vRows.size() ) { _sRow = sRow; }
			}
			return true;
		}
		return false;
	}

	/**
	 * Scrolls so that a block (or one of its rows) is in view.
	 *
	 * \param _sBlock The block.
	 * \param _sRow The row, or SIZE_MAX for the title of the block.
	 * \param _bCenter If true, the block is centered horizontally and placed near the top even if part of it is in view.
	 **/
	void CDisasmFlowPanel::EnsureVisible( size_t _sBlock, size_t _sRow, bool _bCenter ) {
		if ( _sBlock >= m_dfgGraph.Blocks().size() ) { return; }
		const CDisasmFlowGraph::MX_BLOCK & bBlock = m_dfgGraph.Blocks()[_sBlock];
		const LSW_RECT rGraph = GraphRect();
		const int iViewW = int( rGraph.Width() ), iViewH = int( rGraph.Height() );
		const int iMargin = Scale( 12 );
		const double dZ = m_dZoom;
		int iX = m_iScrollX, iY = m_iScrollY;
		const int iLeft = int( bBlock.i32X * dZ ), iRight = int( (bBlock.i32X + bBlock.i32Width) * dZ );
		int iTop = int( bBlock.i32Y * dZ ), iBottom = int( (bBlock.i32Y + std::min( bBlock.i32Height, TitleHeight() + RowHeight() * 3 )) * dZ );
		if ( _sRow != SIZE_MAX ) {
			iTop = int( (bBlock.i32Y + TitleHeight() + int( _sRow ) * RowHeight()) * dZ );
			iBottom = iTop + int( RowHeight() * dZ );
		}
		if ( _bCenter ) {
			iX = (iLeft + iRight) / 2 - iViewW / 2;
			iY = int( bBlock.i32Y * dZ ) - iMargin;
		}
		else {
			if ( iRight - iLeft + iMargin * 2 > iViewW || iLeft - iMargin < iX ) { iX = iLeft - iMargin; }
			else if ( iRight + iMargin > iX + iViewW ) { iX = iRight + iMargin - iViewW; }
			if ( iTop - iMargin < iY ) { iY = iTop - iMargin; }
			else if ( iBottom + iMargin > iY + iViewH ) { iY = iBottom + iMargin - iViewH; }
		}
		ScrollTo( iX, iY );
	}

	/**
	 * Sets the magnification, keeping a point of the client area over the same point of the graph.
	 *
	 * \param _dZoom The magnification.
	 * \param _iAnchorX The horizontal position of the point.
	 * \param _iAnchorY The vertical position of the point.
	 **/
	void CDisasmFlowPanel::SetZoom( double _dZoom, int _iAnchorX, int _iAnchorY ) {
		const double dZoom = std::clamp( _dZoom, 0.15, 2.5 );
		if ( std::fabs( dZoom - m_dZoom ) < 1e-9 ) { return; }
		double dX, dY;
		ToGraph( _iAnchorX, _iAnchorY, dX, dY );
		m_dZoom = dZoom;
		const LSW_RECT rGraph = GraphRect();
		ScrollTo( int( std::lround( dX * dZoom - double( _iAnchorX - rGraph.left ) ) ), int( std::lround( dY * dZoom - double( _iAnchorY - rGraph.top ) ) ) );
	}

	/**
	 * Gets the magnification that shows the whole graph (at most 100%).
	 *
	 * \return Returns the magnification.
	 **/
	double CDisasmFlowPanel::FitZoom() const {
		const LSW_RECT rGraph = GraphRect();
		if ( m_dfgGraph.Width() <= 0 || m_dfgGraph.Height() <= 0 ) { return 1.0; }
		return std::min( { 1.0, double( rGraph.Width() ) / double( m_dfgGraph.Width() ), double( rGraph.Height() ) / double( m_dfgGraph.Height() ) } );
	}

	/**
	 * Scrolls to a position (which is clamped).
	 *
	 * \param _iX The horizontal position.
	 * \param _iY The vertical position.
	 **/
	void CDisasmFlowPanel::ScrollTo( int _iX, int _iY ) {
		const LSW_RECT rGraph = GraphRect();
		const int iMaxX = std::max( int( std::ceil( double( m_dfgGraph.Width() ) * m_dZoom ) ) - int( rGraph.Width() ), 0 );
		const int iMaxY = std::max( int( std::ceil( double( m_dfgGraph.Height() ) * m_dZoom ) ) - int( rGraph.Height() ), 0 );
		m_iScrollX = std::clamp( _iX, 0, iMaxX );
		m_iScrollY = std::clamp( _iY, 0, iMaxY );
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Updates the scroll bars.
	 **/
	void CDisasmFlowPanel::UpdateScroll() {
		if ( m_bUpdatingScroll || !Wnd() ) { return; }
		m_bUpdatingScroll = true;
		const LSW_RECT rGraph = GraphRect();
		const int iContentW = int( std::ceil( double( m_dfgGraph.Width() ) * m_dZoom ) );
		const int iContentH = int( std::ceil( double( m_dfgGraph.Height() ) * m_dZoom ) );
		m_iScrollX = std::clamp( m_iScrollX, 0, std::max( iContentW - int( rGraph.Width() ), 0 ) );
		m_iScrollY = std::clamp( m_iScrollY, 0, std::max( iContentH - int( rGraph.Height() ), 0 ) );
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		siInfo.nMin = 0;
		siInfo.nMax = std::max( iContentW - 1, 0 );
		siInfo.nPage = UINT( std::max<LONG>( rGraph.Width(), 0 ) );
		siInfo.nPos = m_iScrollX;
		::SetScrollInfo( Wnd(), SB_HORZ, &siInfo, TRUE );
		siInfo.nMax = std::max( iContentH - 1, 0 );
		siInfo.nPage = UINT( std::max<LONG>( rGraph.Height(), 0 ) );
		siInfo.nPos = m_iScrollY;
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
		m_bUpdatingScroll = false;
	}

	/**
	 * Gets the color of an edge.
	 *
	 * \param _ui8Kind The CDisasmFlowGraph::MX_EDGE_KINDS.
	 * \return Returns the color.
	 **/
	COLORREF CDisasmFlowPanel::EdgeColor( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case CDisasmFlowGraph::MX_EK_TRUE : { return RGB( 0x10, 0x8A, 0x3E ); }
			case CDisasmFlowGraph::MX_EK_FALSE : { return RGB( 0xC4, 0x2B, 0x1C ); }
			case CDisasmFlowGraph::MX_EK_CASE : { return RGB( 0x8E, 0x24, 0xAA ); }
			case CDisasmFlowGraph::MX_EK_JUMP : { return RGB( 0x1A, 0x5F, 0xB4 ); }
			default : { return Blend( Colors().crSubtle, Colors().crText, 0.25 ); }
		}
	}

	/**
	 * Draws a block.
	 *
	 * \param _hDc The device context.
	 * \param _sBlock The index of the block.
	 **/
	void CDisasmFlowPanel::DrawBlock( HDC _hDc, size_t _sBlock ) const {
		if ( _sBlock >= m_vText.size() || _sBlock >= m_dfgGraph.Blocks().size() ) { return; }
		const MX_COLORS & cColors = Colors();
		const CDisasmFlowGraph::MX_BLOCK & bBlock = m_dfgGraph.Blocks()[_sBlock];
		const MX_BLOCK_TEXT & btText = m_vText[_sBlock];
		const bool bExternal = (bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL) != 0;
		const bool bCaret = _sBlock == m_sCaretBlock;
		const bool bSelected = _sBlock < m_vSelected.size() && m_vSelected[_sBlock];
		const bool bGroup = btText.ui32Group != UINT32_MAX;
		const COLORREF crGroup = bGroup ? GroupColor( btText.ui32Group ) : cColors.crBorder;
		LSW_RECT rBlock;
		rBlock.left = bBlock.i32X;
		rBlock.top = bBlock.i32Y;
		rBlock.right = bBlock.i32X + bBlock.i32Width;
		rBlock.bottom = bBlock.i32Y + bBlock.i32Height;
		const int iRadius = Scale( 5 );
		COLORREF crFill = bExternal ? Blend( cColors.crPanel, cColors.crBack, 0.5 ) : cColors.crCard;
		if ( btText.bCollapsed ) { crFill = Blend( cColors.crCard, crGroup, 0.1 ); }
		FillRoundRect( _hDc, rBlock, iRadius, crFill, btText.bCollapsed ? crGroup : (bExternal ? Blend( cColors.crBorder, cColors.crSubtle, 0.5 ) : cColors.crBorder), true );
		const int iTitleH = TitleHeight();
		if ( bSelected ) {
			LSW_RECT rSel = rBlock;
			rSel.left += Scale( 2 );
			rSel.right -= Scale( 2 );
			rSel.top += Scale( 2 );
			rSel.bottom = rBlock.top + iTitleH;
			FillRoundRect( _hDc, rSel, Scale( 3 ), cColors.crSelected, cColors.crSelected, false );
		}
		if ( bGroup && !btText.bCollapsed ) {
			LSW_RECT rStripe = rBlock;
			rStripe.right = rStripe.left + Scale( 4 );
			rStripe.top += Scale( 2 );
			rStripe.bottom -= Scale( 2 );
			::FillRect( _hDc, &rStripe, lsw::CBase::BrushCache().Brush( crGroup ) );
		}
		if ( bCaret || bSelected || btText.bCollapsed || (bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_ENTRY) ) {
			COLORREF crRing = Blend( cColors.crBorder, cColors.crAccent, 0.5 );
			if ( btText.bCollapsed ) { crRing = crGroup; }
			if ( bSelected ) { crRing = Blend( cColors.crAccent, cColors.crBack, 0.35 ); }
			if ( bCaret ) { crRing = cColors.crAccent; }
			LSW_HPEN hpPen( PS_SOLID, (bCaret || bSelected || btText.bCollapsed) ? 2 : 1, crRing );
			LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
			LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
			::RoundRect( _hDc, rBlock.left, rBlock.top, rBlock.right, rBlock.bottom, iRadius * 2, iRadius * 2 );
		}
		const int iPadX = Scale( 10 );
		LSW_RECT rText = rBlock;
		rText.left += iPadX;
		rText.right -= iPadX;
		rText.bottom = rText.top + iTitleH;
		if ( !btText.wsTag.empty() ) {
			const int iTagW = std::min( TextWidth( _hDc, btText.wsTag.c_str(), MX_F_SMALL ), int( rText.Width() ) / 2 );
			LSW_RECT rTag = rText;
			rTag.left = rTag.right - iTagW;
			Text( _hDc, btText.wsTag.c_str(), rTag, MX_F_SMALL, crGroup, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			rText.right = rTag.left - Scale( 6 );
		}
		if ( btText.bCollapsed ) {
			const wchar_t wcBox[3] = { wchar_t( 0x229E ), L' ', 0 };
			Text( _hDc, wcBox, rText, MX_F_MONO, crGroup, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			rText.left += TextWidth( _hDc, wcBox, MX_F_MONO );
		}
		else if ( bExternal ) {
			const wchar_t wcArrow[3] = { wchar_t( 0x2192 ), L' ', 0 };
			Text( _hDc, wcArrow, rText, MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			rText.left += TextWidth( _hDc, wcArrow, MX_F_MONO );
		}
		const bool bNamed = !btText.wsName.empty();
		Text( _hDc, btText.wsAddress.c_str(), rText, MX_F_MONO, bNamed ? cColors.crSubtle : LabelColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		if ( bNamed ) {
			rText.left += TextWidth( _hDc, btText.wsAddress.c_str(), MX_F_MONO ) + Scale( 10 );
			Text( _hDc, btText.wsName.c_str(), rText, MX_F_MONO, LabelColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			rText.left += TextWidth( _hDc, btText.wsName.c_str(), MX_F_MONO );
		}
		if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_ENTRY ) {
			rText.left += Scale( 6 );
			Text( _hDc, (m_ui8Mode == MX_FM_CALLS ? m_swsCallWords[8] : m_swsWords[2]).c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		if ( bExternal && !btText.bCollapsed && btText.vRows.empty() && btText.wsNote.empty() ) { return; }

		const int iRowH = RowHeight();
		const int iRight = rBlock.right - iPadX;
		size_t sCaretRow = SIZE_MAX;
		if ( bCaret && !btText.bCollapsed && m_ui8Mode == MX_FM_FLOW ) {
			auto aIt = std::upper_bound( btText.vAddresses.begin(), btText.vAddresses.end(), m_ui64Caret );
			if ( aIt != btText.vAddresses.begin() ) { sCaretRow = size_t( aIt - btText.vAddresses.begin() ) - 1; }
		}
		int iY = rBlock.top + iTitleH;
		for ( size_t I = 0; I < btText.vRows.size(); ++I, iY += iRowH ) {
			LSW_RECT rRow;
			rRow.left = rBlock.left + Scale( 3 );
			rRow.right = rBlock.right - Scale( 3 );
			rRow.top = iY;
			rRow.bottom = iY + iRowH;
			if ( I == sCaretRow ) { FillRoundRect( _hDc, rRow, Scale( 3 ), cColors.crSelected, cColors.crSelected, false ); }
			else if ( _sBlock == m_sHotBlock && I == m_sHotRow && m_ui8Mode == MX_FM_FLOW ) { FillRoundRect( _hDc, rRow, Scale( 3 ), cColors.crHover, cColors.crHover, false ); }
			DrawRuns( _hDc, btText.vRows[I], rBlock.left + iPadX, iY, iRowH, iRight, MX_F_MONO, m_pdvhHost );
		}
		LSW_RECT rNote = rBlock;
		rNote.left += iPadX;
		rNote.right = iRight;
		if ( btText.sHidden ) {
			rNote.top = iY;
			rNote.bottom = iY + iRowH;
			std::wstring wsMore( 1, wchar_t( 0x2026 ) );
			wsMore.push_back( L' ' );
			wsMore += std::to_wstring( btText.sHidden );
			wsMore += m_swsWords[5];
			Text( _hDc, wsMore.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			iY += iRowH;
		}
		const CSecureWString * pswsNote = EndNote( _sBlock );
		if ( pswsNote ) {
			rNote.top = iY;
			rNote.bottom = iY + iRowH;
			Text( _hDc, pswsNote->c_str(), rNote, MX_F_SMALL, (bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_NO_RETURN) ? EdgeColor( CDisasmFlowGraph::MX_EK_FALSE ) : cColors.crSubtle,
				DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		else if ( !btText.wsNote.empty() ) {
			rNote.top = iY;
			rNote.bottom = iY + iRowH;
			Text( _hDc, btText.wsNote.c_str(), rNote, MX_F_SMALL, btText.bCollapsed ? crGroup : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * Draws the heading.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmFlowPanel::DrawHeading( HDC _hDc, const LSW_RECT &_rClient ) const {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rHead = _rClient;
		rHead.bottom = std::min<LONG>( rHead.top + HeaderHeight(), _rClient.bottom );
		::FillRect( _hDc, &rHead, lsw::CBase::BrushCache().Brush( cColors.crPanel ) );
		LSW_RECT rLine = rHead;
		rLine.top = rHead.bottom - 1;
		::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		LSW_RECT rText = rHead;
		rText.left += Scale( 12 );
		rText.right -= Scale( 12 );
		std::wstring wsZoom = std::to_wstring( int( std::lround( m_dZoom * 100.0 ) ) );
		wsZoom.push_back( L'%' );
		const int iZoomW = TextWidth( _hDc, wsZoom.c_str(), MX_F_SMALL );
		LSW_RECT rZoom = rText;
		rZoom.left = rZoom.right - iZoomW;
		if ( m_ui8Result == CDisasmFlowGraph::MX_BR_OK ) { Text( _hDc, wsZoom.c_str(), rZoom, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE ); }
		rText.right = rZoom.left - Scale( 8 );
		if ( m_wsFunction.empty() ) { return; }
		Text( _hDc, m_wsFunction.c_str(), rText, MX_F_BOLD, LabelColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK ) { return; }
		rText.left += TextWidth( _hDc, m_wsFunction.c_str(), MX_F_BOLD ) + Scale( 10 );
		if ( rText.left >= rText.right ) { return; }
		const bool bCalls = m_ui8Mode == MX_FM_CALLS;
		const size_t sBlocks = bCalls ? m_dfgFull.Blocks().size() : m_dfgFull.InternalBlocks(), sInstrs = bCalls ? m_dfgFull.Edges().size() : m_dfgFull.Instructions();
		std::wstring wsInfo( 1, wchar_t( 0x00B7 ) );
		wsInfo.push_back( L' ' );
		wsInfo += std::to_wstring( sBlocks );
		if ( bCalls ) { wsInfo += sBlocks == 1 ? m_swsCallWords[5] : m_swsCallWords[0]; }
		else { wsInfo += sBlocks == 1 ? m_swsWords[7] : m_swsWords[0]; }
		wsInfo.push_back( L' ' );
		wsInfo.push_back( wchar_t( 0x00B7 ) );
		wsInfo.push_back( L' ' );
		wsInfo += std::to_wstring( sInstrs );
		if ( bCalls ) { wsInfo += sInstrs == 1 ? m_swsCallWords[6] : m_swsCallWords[1]; }
		else { wsInfo += sInstrs == 1 ? m_swsWords[8] : m_swsWords[1]; }
		Text( _hDc, wsInfo.c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
	}

	/**
	 * Draws the panel.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmFlowPanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		DrawHeading( _hDc, _rClient );
		const LSW_RECT rGraph = GraphRect();
		if ( rGraph.Width() <= 0 || rGraph.Height() <= 0 ) { return; }
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK || m_dfgGraph.Blocks().empty() ) {
			size_t sText = 1;
			if ( !m_pdvhHost || !m_pdvhHost->DisasmDocument().Source() ) { sText = 0; }
			else if ( m_ui8Result == CDisasmFlowGraph::MX_BR_TOO_LARGE ) { sText = 2; }
			else if ( m_ui8Result == CDisasmFlowGraph::MX_BR_FAILED ) { sText = 3; }
			LSW_RECT rText = rGraph;
			rText.left += Scale( 16 );
			rText.right -= Scale( 16 );
			Text( _hDc, m_swsEmpty[sText].c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			return;
		}

		std::vector<HPEN> vPens;
		try {
			const int iSaved = ::SaveDC( _hDc );
			::IntersectClipRect( _hDc, rGraph.left, rGraph.top, rGraph.right, rGraph.bottom );
			::SetGraphicsMode( _hDc, GM_ADVANCED );
			XFORM xForm;
			xForm.eM11 = FLOAT( m_dZoom );
			xForm.eM12 = 0.0f;
			xForm.eM21 = 0.0f;
			xForm.eM22 = FLOAT( m_dZoom );
			xForm.eDx = FLOAT( rGraph.left - OriginX() );
			xForm.eDy = FLOAT( rGraph.top - OriginY() );
			::SetWorldTransform( _hDc, &xForm );
			double dX0, dY0, dX1, dY1;
			ToGraph( rGraph.left, rGraph.top, dX0, dY0 );
			ToGraph( rGraph.right, rGraph.bottom, dX1, dY1 );
			auto fVisible = [&]( double _dL, double _dT, double _dR, double _dB ) { return _dR >= dX0 && _dL <= dX1 && _dB >= dY0 && _dT <= dY1; };

			const std::vector<CDisasmFlowGraph::MX_EDGE> & vEdges = m_dfgGraph.Edges();
			const std::vector<CDisasmFlowGraph::MX_BLOCK> & vBlocks = m_dfgGraph.Blocks();
			const uint8_t ui8Kinds[5] = { CDisasmFlowGraph::MX_EK_NEXT, CDisasmFlowGraph::MX_EK_JUMP, CDisasmFlowGraph::MX_EK_TRUE, CDisasmFlowGraph::MX_EK_FALSE, CDisasmFlowGraph::MX_EK_CASE };
			for ( size_t I = 0; I < 10; ++I ) {
				vPens.push_back( ::CreatePen( PS_SOLID, I < 5 ? 0 : 2, EdgeColor( ui8Kinds[I%5] ) ) );
			}
			const int iArrow = Scale( 7 );
			std::vector<POINT> vPoints;
			for ( int iPass = 0; iPass < 2; ++iPass ) {
				for ( const auto & eEdge : vEdges ) {
					const bool bHot = m_sCaretBlock != SIZE_MAX && (eEdge.ui32From == m_sCaretBlock || eEdge.ui32To == m_sCaretBlock);
					if ( bHot != (iPass == 1) || eEdge.vPoints.size() < 2 ) { continue; }
					double dL = eEdge.vPoints[0].i32X, dR = dL, dT = eEdge.vPoints[0].i32Y, dB = dT;
					for ( const auto & pPoint : eEdge.vPoints ) {
						dL = std::min( dL, double( pPoint.i32X ) );
						dR = std::max( dR, double( pPoint.i32X ) );
						dT = std::min( dT, double( pPoint.i32Y ) );
						dB = std::max( dB, double( pPoint.i32Y ) );
					}
					if ( !fVisible( dL, dT, dR, dB ) ) { continue; }
					const size_t sPen = std::min<size_t>( eEdge.ui8Kind, 4 ) + (bHot ? 5 : 0);
					const COLORREF crEdge = EdgeColor( eEdge.ui8Kind );
					vPoints.clear();
					for ( const auto & pPoint : eEdge.vPoints ) { vPoints.push_back( { pPoint.i32X, pPoint.i32Y } ); }
					vPoints.back().y -= iArrow / 2;
					{
						LSW_SELECTOBJECT soPen( _hDc, vPens[sPen] ? static_cast<HGDIOBJ>(vPens[sPen]) : ::GetStockObject( BLACK_PEN ) );
						::Polyline( _hDc, vPoints.data(), int( vPoints.size() ) );
					}
					const POINT pTip = { eEdge.vPoints.back().i32X, eEdge.vPoints.back().i32Y };
					const POINT pArrow[3] = { pTip, { pTip.x - iArrow / 2, pTip.y - iArrow }, { pTip.x + iArrow / 2, pTip.y - iArrow } };
					const size_t sThin = std::min<size_t>( eEdge.ui8Kind, 4 );
					LSW_SELECTOBJECT soPen( _hDc, vPens[sThin] ? static_cast<HGDIOBJ>(vPens[sThin]) : ::GetStockObject( BLACK_PEN ) );
					LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( crEdge ) );
					::Polygon( _hDc, pArrow, 3 );
				}
			}

			for ( size_t B = 0; B < vBlocks.size(); ++B ) {
				const CDisasmFlowGraph::MX_BLOCK & bBlock = vBlocks[B];
				if ( !fVisible( bBlock.i32X, bBlock.i32Y, bBlock.i32X + bBlock.i32Width, bBlock.i32Y + bBlock.i32Height ) ) { continue; }
				DrawBlock( _hDc, B );
			}

			const int iLabelH = FontHeight( MX_F_MONO ) + Scale( 4 );
			for ( const auto & eEdge : vEdges ) {
				if ( eEdge.wsLabel.empty() ) { continue; }
				const int iW = eEdge.i32LabelWidth > 0 ? eEdge.i32LabelWidth : Scale( 48 );
				LSW_RECT rChip;
				rChip.left = eEdge.pLabel.i32X - iW / 2;
				rChip.right = rChip.left + iW;
				rChip.top = eEdge.pLabel.i32Y - iLabelH / 2;
				rChip.bottom = rChip.top + iLabelH;
				if ( !fVisible( rChip.left, rChip.top, rChip.right, rChip.bottom ) ) { continue; }
				const COLORREF crEdge = EdgeColor( eEdge.ui8Kind );
				FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crEdge, 0.12 ), crEdge, true );
				Text( _hDc, eEdge.wsLabel.c_str(), rChip, MX_F_MONO, crEdge, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			::RestoreDC( _hDc, iSaved );
			DrawMinimap( _hDc );
		}
		catch ( ... ) {}
		for ( HPEN hPen : vPens ) {
			if ( hPen ) { ::DeleteObject( hPen ); }
		}
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_VSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const int iPage = std::max( int( GraphRect().Height() ) - Scale( 20 ), Scale( 20 ) );
		int iY = m_iScrollY;
		switch ( _uScrollType ) {
			case SB_LINEUP : { iY -= Scale( 40 ); break; }
			case SB_LINEDOWN : { iY += Scale( 40 ); break; }
			case SB_PAGEUP : { iY -= iPage; break; }
			case SB_PAGEDOWN : { iY += iPage; break; }
			case SB_TOP : { iY = 0; break; }
			case SB_BOTTOM : { iY = INT_MAX / 2; break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { iY = siInfo.nTrackPos; }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		ScrollTo( m_iScrollX, iY );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_HSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::HScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const int iPage = std::max( int( GraphRect().Width() ) - Scale( 20 ), Scale( 20 ) );
		int iX = m_iScrollX;
		switch ( _uScrollType ) {
			case SB_LINELEFT : { iX -= Scale( 40 ); break; }
			case SB_LINERIGHT : { iX += Scale( 40 ); break; }
			case SB_PAGELEFT : { iX -= iPage; break; }
			case SB_PAGERIGHT : { iX += iPage; break; }
			case SB_LEFT : { iX = 0; break; }
			case SB_RIGHT : { iX = INT_MAX / 2; break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_HORZ, &siInfo ) ) { iX = siInfo.nTrackPos; }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		ScrollTo( iX, m_iScrollY );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL (scrolls; with Shift, scrolls sideways; with Ctrl, zooms).
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor, in screen coordinates.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		const int iDelta = GET_WHEEL_DELTA_WPARAM( _dwVirtKeys );
		const WORD wKeys = GET_KEYSTATE_WPARAM( _dwVirtKeys );
		if ( wKeys & MK_CONTROL ) {
			POINT pPoint = { _pCursorPos.x, _pCursorPos.y };
			::ScreenToClient( Wnd(), &pPoint );
			SetZoom( m_dZoom * std::pow( 1.15, double( iDelta ) / double( WHEEL_DELTA ) ), pPoint.x, pPoint.y );
			return LSW_H_HANDLED;
		}
		const int iMove = ::MulDiv( iDelta, Scale( 60 ), WHEEL_DELTA );
		if ( wKeys & MK_SHIFT ) { ScrollTo( m_iScrollX - iMove, m_iScrollY ); }
		else { ScrollTo( m_iScrollX, m_iScrollY - iMove ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEHWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor, in screen coordinates.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::MouseHWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		ScrollTo( m_iScrollX + ::MulDiv( GET_WHEEL_DELTA_WPARAM( _dwVirtKeys ), Scale( 60 ), WHEEL_DELTA ), m_iScrollY );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		LSW_RECT rMap;
		double dScale = 1.0;
		if ( Minimap( rMap, dScale ) && _pCursorPos.x >= rMap.left - Scale( 4 ) && _pCursorPos.x < rMap.right + Scale( 4 ) && _pCursorPos.y >= rMap.top - Scale( 4 ) && _pCursorPos.y < rMap.bottom + Scale( 4 ) ) {
			m_bMinimapDrag = true;
			::SetCapture( Wnd() );
			CenterOnMinimap( _pCursorPos.x, _pCursorPos.y );
			return LSW_H_HANDLED;
		}
		m_bPressed = true;
		m_bPanning = false;
		m_pPress = { _pCursorPos.x, _pCursorPos.y };
		m_pPressScroll = { m_iScrollX, m_iScrollY };
		::SetCapture( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONUP (a click that did not pan goes to the instruction under the mouse).
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::LButtonUp( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		if ( m_bMinimapDrag ) {
			m_bMinimapDrag = false;
			if ( ::GetCapture() == Wnd() ) { ::ReleaseCapture(); }
			return LSW_H_HANDLED;
		}
		const bool bClick = m_bPressed && !m_bPanning;
		m_bPressed = false;
		m_bPanning = false;
		if ( ::GetCapture() == Wnd() ) { ::ReleaseCapture(); }
		if ( !bClick || !m_pdvhHost ) { return LSW_H_HANDLED; }
		size_t sBlock, sRow;
		const bool bHit = HitTest( _pCursorPos.x, _pCursorPos.y, sBlock, sRow );
		if ( _dwVirtKeys & MK_CONTROL ) {
			if ( bHit && sBlock < m_vSelected.size() ) { m_vSelected[sBlock] = m_vSelected[sBlock] ? 0 : 1; }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return LSW_H_HANDLED;
		}
		bool bHadSelection = false;
		for ( auto & ui8Sel : m_vSelected ) {
			bHadSelection = bHadSelection || ui8Sel;
			ui8Sel = 0;
		}
		if ( bHadSelection ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
		if ( !bHit ) { return LSW_H_HANDLED; }
		const CDisasmFlowGraph::MX_BLOCK & bBlock = m_dfgGraph.Blocks()[sBlock];
		if ( m_ui8Mode == MX_FM_CALLS || (sBlock < m_vText.size() && m_vText[sBlock].bCollapsed) ) {
			if ( sBlock < m_vSelected.size() ) { m_vSelected[sBlock] = 1; }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return LSW_H_HANDLED;
		}
		if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL ) { return LSW_H_HANDLED; }
		const uint64_t ui64Address = (sRow != SIZE_MAX && sBlock < m_vText.size() && sRow < m_vText[sBlock].vAddresses.size()) ? m_vText[sBlock].vAddresses[sRow] : bBlock.ui64Start;
		m_pdvhHost->GoTo( ui64Address, true );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDBLCLK (follows a block outside the function, or switches between 100% and the whole graph).
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		size_t sBlock, sRow;
		if ( HitTest( _pCursorPos.x, _pCursorPos.y, sBlock, sRow ) ) {
			if ( sBlock < m_vText.size() && m_vText[sBlock].bCollapsed ) {
				ChangeGroup( m_vText[sBlock].ui32Group, MX_FC_EXPAND );
				return LSW_H_HANDLED;
			}
			if ( m_ui8Mode == MX_FM_CALLS || (m_dfgGraph.Blocks()[sBlock].ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL) ) { GoToBlock( sBlock ); }
			return LSW_H_HANDLED;
		}
		if ( m_ui8Result != CDisasmFlowGraph::MX_BR_OK ) { return LSW_H_HANDLED; }
		const double dFit = FitZoom();
		SetZoom( std::fabs( m_dZoom - 1.0 ) < 1e-6 && dFit < 1.0 ? dFit : 1.0, _pCursorPos.x, _pCursorPos.y );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		if ( m_bMinimapDrag ) {
			CenterOnMinimap( _pCursorPos.x, _pCursorPos.y );
			return LSW_H_HANDLED;
		}
		if ( m_bPressed ) {
			const int iDx = _pCursorPos.x - m_pPress.x, iDy = _pCursorPos.y - m_pPress.y;
			if ( !m_bPanning && (std::abs( iDx ) > ::GetSystemMetrics( SM_CXDRAG ) || std::abs( iDy ) > ::GetSystemMetrics( SM_CYDRAG )) ) {
				m_bPanning = true;
				::SetCursor( ::LoadCursorW( NULL, IDC_SIZEALL ) );
			}
			if ( m_bPanning ) { ScrollTo( m_pPressScroll.x - iDx, m_pPressScroll.y - iDy ); }
			return LSW_H_HANDLED;
		}
		size_t sBlock, sRow;
		HitTest( _pCursorPos.x, _pCursorPos.y, sBlock, sRow );
		if ( sBlock != m_sHotBlock || sRow != m_sHotRow ) {
			m_sHotBlock = sBlock;
			m_sHotRow = sRow;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHotBlock != SIZE_MAX ) {
			m_sHotBlock = SIZE_MAX;
			m_sHotRow = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CAPTURECHANGED.
	 *
	 * \param _pwNewCaptureOwner The window that has the mouse now.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::CaptureChanged( CWidget * /*_pwNewCaptureOwner*/ ) {
		m_bMinimapDrag = false;
		m_bPressed = false;
		m_bPanning = false;
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_SETCURSOR.
	 *
	 * \param _pwControl The window under the cursor.
	 * \param _wHitTest The hit-test code.
	 * \param _wIdent The message that caused it.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::SetCursor( CWidget * _pwControl, WORD _wHitTest, WORD /*_wIdent*/ ) {
		if ( _pwControl != this || _wHitTest != HTCLIENT ) { return LSW_H_CONTINUE; }
		LPCWSTR pwcCursor = IDC_ARROW;
		if ( m_bPanning ) { pwcCursor = IDC_SIZEALL; }
		else if ( m_sHotBlock != SIZE_MAX ) { pwcCursor = IDC_HAND; }
		::SetCursor( ::LoadCursorW( NULL, pwcCursor ) );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_KEYDOWN.
	 *
	 * \param _uiKeyCode The key.
	 * \param _uiFlags The flags.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const LSW_RECT rGraph = GraphRect();
		const int iCx = int( rGraph.left + rGraph.Width() / 2 ), iCy = int( rGraph.top + rGraph.Height() / 2 );
		const int iLine = Scale( 40 );
		switch ( _uiKeyCode ) {
			case VK_LEFT : { ScrollTo( m_iScrollX - iLine, m_iScrollY ); break; }
			case VK_RIGHT : { ScrollTo( m_iScrollX + iLine, m_iScrollY ); break; }
			case VK_UP : { ScrollTo( m_iScrollX, m_iScrollY - iLine ); break; }
			case VK_DOWN : { ScrollTo( m_iScrollX, m_iScrollY + iLine ); break; }
			case VK_PRIOR : { ScrollTo( m_iScrollX, m_iScrollY - std::max( int( rGraph.Height() ) - iLine, iLine ) ); break; }
			case VK_NEXT : { ScrollTo( m_iScrollX, m_iScrollY + std::max( int( rGraph.Height() ) - iLine, iLine ) ); break; }
			case VK_HOME : {
				if ( m_dfgGraph.Entry() < m_dfgGraph.Blocks().size() ) { EnsureVisible( m_dfgGraph.Entry(), SIZE_MAX, true ); }
				break;
			}
			case VK_ADD : {}
			case VK_OEM_PLUS : { SetZoom( m_dZoom * 1.2, iCx, iCy ); break; }
			case VK_SUBTRACT : {}
			case VK_OEM_MINUS : { SetZoom( m_dZoom / 1.2, iCx, iCy ); break; }
			case '0' : {}
			case VK_NUMPAD0 : { SetZoom( 1.0, iCx, iCy ); break; }
			case 'F' : { SetZoom( FitZoom(), iCx, iCy ); break; }
			case 'M' : {
				m_bMinimap = !m_bMinimap;
				::InvalidateRect( Wnd(), NULL, FALSE );
				break;
			}
			case 'G' : {
				if ( ::GetKeyState( VK_CONTROL ) < 0 ) { return LSW_H_CONTINUE; }
				GroupSelected();
				break;
			}
			case VK_RETURN : {
				size_t sTarget = SIZE_MAX;
				for ( size_t I = 0; I < m_vSelected.size(); ++I ) {
					if ( m_vSelected[I] ) {
						sTarget = I;
						break;
					}
				}
				if ( sTarget != SIZE_MAX && sTarget < m_vText.size() && m_vText[sTarget].bCollapsed ) { ChangeGroup( m_vText[sTarget].ui32Group, MX_FC_EXPAND ); }
				else if ( sTarget != SIZE_MAX ) { GoToBlock( sTarget ); }
				else if ( m_pdvhHost ) { m_pdvhHost->FocusListing(); }
				break;
			}
			case VK_ESCAPE : {
				if ( m_pdvhHost ) { m_pdvhHost->FocusListing(); }
				break;
			}
			default : { return LSW_H_CONTINUE; }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_TIMER.
	 *
	 * \param _uiptrId The timer.
	 * \param _tpProc The callback.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_T_REBUILD ) { return LSW_H_CONTINUE; }
		::KillTimer( Wnd(), MX_T_REBUILD );
		m_bPending = false;
		if ( m_bBuilt && m_bCaret ) { Rebuild( true ); }
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CONTEXTMENU.
	 *
	 * \param _pwControl The control.
	 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
	 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmFlowPanel::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		size_t sBlock = SIZE_MAX, sRow = SIZE_MAX;
		if ( _iX == -1 && _iY == -1 ) {
			for ( size_t I = 0; I < m_vSelected.size(); ++I ) {
				if ( m_vSelected[I] ) {
					sBlock = I;
					break;
				}
			}
			const LSW_RECT rGraph = GraphRect();
			POINT pPt = { rGraph.left + Scale( 20 ), rGraph.top + Scale( 20 ) };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		else {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			if ( HitTest( pPt.x, pPt.y, sBlock, sRow ) && sBlock < m_vSelected.size() && !m_vSelected[sBlock] ) {
				const bool bCtrl = ::GetKeyState( VK_CONTROL ) < 0;
				if ( !bCtrl ) {
					for ( auto & ui8Sel : m_vSelected ) { ui8Sel = 0; }
				}
				m_vSelected[sBlock] = 1;
				::InvalidateRect( Wnd(), NULL, FALSE );
			}
		}
		ShowMenu( _iX, _iY, sBlock );
		return LSW_H_HANDLED;
	}

}	// namespace mx
