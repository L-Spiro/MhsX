#include "MXPeControls.h"

#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>
#include <Base/LSWWndClassEx.h>

#include <algorithm>

namespace mx {

	// == Members.
	/** The window class shared by all PE Works controls. */
	ATOM CPeControl::m_aAtom = 0;

	/** The number of PE Works controls that exist. */
	uint32_t CPeControl::m_ui32Count = 0;

	/** The shared fonts. */
	HFONT CPeControl::m_hFonts[MX_F_TOTAL] = {};

	/** The heights of the shared fonts. */
	int CPeControl::m_iFontHeights[MX_F_TOTAL] = {};

	/** The shared colors. */
	CPeControl::MX_COLORS CPeControl::m_cColors = {};

	/** True once m_cColors has been filled. */
	bool CPeControl::m_bColors = false;

	/** The system DPI. */
	int CPeControl::m_iDpi = 0;

	CPeControl::CPeControl( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		lsw::CWidget( PrepareLayout( _wlLayout ), _pwParent, true, NULL, 0 ),
		m_bCanScroll( (_wlLayout.dwStyle & WS_VSCROLL) != 0 ) {
		if ( !m_ui32Count++ ) { CreateFonts(); }
	}
	CPeControl::~CPeControl() {
		if ( m_ui32Count && !--m_ui32Count ) { DestroyFonts(); }
	}

	// == Functions.
	/**
	 * Gets the shared colors.
	 *
	 * \return Returns the shared colors.
	 **/
	const CPeControl::MX_COLORS & CPeControl::Colors() {
		if ( !m_bColors ) {
			const COLORREF crBack = ::GetSysColor( COLOR_WINDOW );
			const COLORREF crText = ::GetSysColor( COLOR_WINDOWTEXT );
			const COLORREF crAccent = ::GetSysColor( COLOR_HIGHLIGHT );
			m_cColors.crBack = crBack;
			m_cColors.crText = crText;
			m_cColors.crSubtle = Blend( crText, crBack, 0.42 );
			m_cColors.crPanel = Blend( crBack, crText, 0.035 );
			m_cColors.crCard = Blend( crBack, crText, 0.022 );
			m_cColors.crBorder = Blend( crBack, crText, 0.15 );
			m_cColors.crHover = Blend( crBack, crText, 0.075 );
			m_cColors.crAccent = crAccent;
			m_cColors.crSelected = Blend( crBack, crAccent, 0.16 );
			m_cColors.crDisabled = Blend( crText, crBack, 0.62 );
			m_cColors.crGood = RGB( 0x10, 0x7C, 0x10 );
			m_cColors.crWarning = RGB( 0xC8, 0x82, 0x00 );
			m_cColors.crBad = RGB( 0xC4, 0x2B, 0x1C );
			m_bColors = true;
		}
		return m_cColors;
	}

	/**
	 * Gets a shared font.  The fonts exist while any PE Works control exists.
	 *
	 * \param _fFont The font.
	 * \return Returns the font (MX_F_ICON can be NULL).
	 **/
	HFONT CPeControl::Font( MX_FONTS _fFont ) {
		if ( _fFont >= MX_F_TOTAL ) { return NULL; }
		if ( !m_hFonts[MX_F_NORMAL] ) { CreateFonts(); }
		return m_hFonts[_fFont];
	}

	/**
	 * Scales a size given at 96 DPI to the system DPI.
	 *
	 * \param _iSize The size at 96 DPI.
	 * \return Returns the scaled size.
	 **/
	int CPeControl::Scale( int _iSize ) {
		if ( !m_iDpi ) {
			HDC hDc = ::GetDC( NULL );
			m_iDpi = hDc ? ::GetDeviceCaps( hDc, LOGPIXELSY ) : USER_DEFAULT_SCREEN_DPI;
			if ( hDc ) { ::ReleaseDC( NULL, hDc ); }
			if ( m_iDpi <= 0 ) { m_iDpi = USER_DEFAULT_SCREEN_DPI; }
		}
		return ::MulDiv( _iSize, m_iDpi, USER_DEFAULT_SCREEN_DPI );
	}

	/**
	 * Blends two colors.
	 *
	 * \param _crA The first color.
	 * \param _crB The second color.
	 * \param _dAmount How much of _crB to use (0-1).
	 * \return Returns the blended color.
	 **/
	COLORREF CPeControl::Blend( COLORREF _crA, COLORREF _crB, double _dAmount ) {
		_dAmount = std::clamp( _dAmount, 0.0, 1.0 );
		auto fMix = [&]( BYTE _bA, BYTE _bB ) { return BYTE( _bA + (double( _bB ) - double( _bA )) * _dAmount + 0.5 ); };
		return RGB( fMix( GetRValue( _crA ), GetRValue( _crB ) ), fMix( GetGValue( _crA ), GetGValue( _crB ) ), fMix( GetBValue( _crA ), GetBValue( _crB ) ) );
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _sStatus The status.
	 * \return Returns the color.
	 **/
	COLORREF CPeControl::StatusColor( MX_STATUS _sStatus ) {
		switch ( _sStatus ) {
			case MX_S_GOOD : { return Colors().crGood; }
			case MX_S_WARNING : { return Colors().crWarning; }
			case MX_S_BAD : { return Colors().crBad; }
			default : { return Colors().crDisabled; }
		}
	}

	/**
	 * Fills a rounded rectangle and optionally outlines it.
	 *
	 * \param _hDc The device context.
	 * \param _rRect The rectangle.
	 * \param _iRadius The corner radius.
	 * \param _crFill The fill color.
	 * \param _crBorder The border color.
	 * \param _bBorder If true, the border is drawn.
	 **/
	void CPeControl::FillRoundRect( HDC _hDc, const LSW_RECT &_rRect, int _iRadius, COLORREF _crFill, COLORREF _crBorder, bool _bBorder ) {
		if ( _rRect.Width() <= 0 || _rRect.Height() <= 0 ) { return; }
		LSW_HPEN hpPen( PS_SOLID, 1, _bBorder ? _crBorder : _crFill );
		LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
		LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( _crFill ) );
		::RoundRect( _hDc, _rRect.left, _rRect.top, _rRect.right, _rRect.bottom, _iRadius * 2, _iRadius * 2 );
	}

	/**
	 * Draws text in a rectangle.
	 *
	 * \param _hDc The device context.
	 * \param _pwcText The text.
	 * \param _rRect The rectangle.
	 * \param _fFont The font.
	 * \param _crColor The color.
	 * \param _uiFormat DrawTextW() flags.
	 **/
	void CPeControl::Text( HDC _hDc, const wchar_t * _pwcText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
		if ( !_pwcText || !(*_pwcText) ) { return; }
		LSW_SELECTOBJECT soFont( _hDc, Font( _fFont ) );
		LSW_SETTEXTCOLOR stcColor( _hDc, _crColor );
		LSW_SETBKMODE sbmMode( _hDc, TRANSPARENT );
		LSW_RECT rTmp = _rRect;
		::DrawTextW( _hDc, _pwcText, -1, &rTmp, _uiFormat | DT_NOPREFIX );
	}

	/**
	 * Measures the width of a line of text.
	 *
	 * \param _hDc The device context.
	 * \param _pwcText The text.
	 * \param _fFont The font.
	 * \return Returns the width of the text in pixels.
	 **/
	int CPeControl::TextWidth( HDC _hDc, const wchar_t * _pwcText, MX_FONTS _fFont ) {
		if ( !_pwcText || !(*_pwcText) ) { return 0; }
		LSW_SELECTOBJECT soFont( _hDc, Font( _fFont ) );
		SIZE sSize = {};
		::GetTextExtentPoint32W( _hDc, _pwcText, int( std::wcslen( _pwcText ) ), &sSize );
		return int( sSize.cx );
	}

	/**
	 * Gets the height of a line of text in a font.
	 *
	 * \param _fFont The font.
	 * \return Returns the height of the font in pixels.
	 **/
	int CPeControl::FontHeight( MX_FONTS _fFont ) {
		if ( _fFont >= MX_F_TOTAL ) { return 0; }
		if ( !m_hFonts[MX_F_NORMAL] ) { CreateFonts(); }
		return m_iFontHeights[_fFont];
	}

	/**
	 * Draws an icon from the icon font.  Nothing is drawn if the icon font is not installed.
	 *
	 * \param _hDc The device context.
	 * \param _wcIcon The icon (a character of Segoe MDL2 Assets).
	 * \param _rRect The rectangle in which to center the icon.
	 * \param _crColor The color.
	 **/
	void CPeControl::Icon( HDC _hDc, wchar_t _wcIcon, const LSW_RECT &_rRect, COLORREF _crColor ) {
		if ( !_wcIcon || !Font( MX_F_ICON ) ) { return; }
		const wchar_t wcText[2] = { _wcIcon, 0 };
		Text( _hDc, wcText, _rRect, MX_F_ICON, _crColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
	}

	/**
	 * Copies text to the clipboard.
	 *
	 * \param _hWnd The window that owns the clipboard while it is changed.
	 * \param _swsText The text.
	 * \return Returns true if the text was copied.
	 **/
	bool CPeControl::CopyText( HWND _hWnd, const CSecureWString &_swsText ) {
		if ( _swsText.empty() ) { return false; }
		try {
			lsw::LSW_CLIPBOARD cbClipBoard( _hWnd, true );
			return cbClipBoard.SetText( _swsText.c_str(), _swsText.size() );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Builds the layout of a child control of this class.
	 *
	 * \param _wId The ID of the control.
	 * \param _dwStyle The window style (WS_CHILD and WS_VISIBLE are added).
	 * \return Returns the layout.
	 **/
	LSW_WIDGET_LAYOUT CPeControl::ChildLayout( WORD _wId, DWORD _dwStyle ) {
		LSW_WIDGET_LAYOUT wlLayout = {};
		wlLayout.ltType = LSW_LT_WIDGET;
		wlLayout.wId = _wId;
		wlLayout.bEnabled = TRUE;
		wlLayout.dwWidth = 10;
		wlLayout.dwHeight = 10;
		wlLayout.dwStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | _dwStyle;
		return wlLayout;
	}

	/**
	 * Moves and sizes the control.
	 *
	 * \param _iX The new left position in the parent's client area.
	 * \param _iY The new top position in the parent's client area.
	 * \param _iW The new width.
	 * \param _iH The new height.
	 **/
	void CPeControl::Place( int _iX, int _iY, int _iW, int _iH ) {
		::SetWindowPos( Wnd(), NULL, _iX, _iY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
	}

	/**
	 * Sets the vertical scroll position (clamped to the content).
	 *
	 * \param _iY The new vertical scroll position in pixels.
	 **/
	void CPeControl::SetScrollY( int _iY ) {
		const LSW_RECT rClient = ClientRect();
		const int iMax = std::max( 0, m_iContentH - int( rClient.Height() ) );
		_iY = std::clamp( _iY, 0, iMax );
		if ( _iY == m_iScrollY ) { return; }
		m_iScrollY = _iY;
		if ( m_bCanScroll ) {
			SCROLLINFO siInfo = { sizeof( siInfo ) };
			siInfo.fMask = SIF_POS;
			siInfo.nPos = m_iScrollY;
			::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
		}
		Scrolled();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Releases the shared window class, fonts, and colors.  Called when PE Works shuts down.
	 **/
	void CPeControl::ShutDown() {
		DestroyFonts();
		m_bColors = false;
		m_aAtom = 0;
	}

	/**
	 * Sets the height of the scrollable content and updates the scroll bar.
	 *
	 * \param _iHeight The height of the content in pixels.
	 **/
	void CPeControl::SetContentHeight( int _iHeight ) {
		m_iContentH = std::max( _iHeight, 0 );
		const LSW_RECT rClient = ClientRect();
		const int iMax = std::max( 0, m_iContentH - int( rClient.Height() ) );
		const int iOld = m_iScrollY;
		m_iScrollY = std::clamp( m_iScrollY, 0, iMax );
		if ( m_bCanScroll ) {
			SCROLLINFO siInfo = { sizeof( siInfo ) };
			siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
			siInfo.nMin = 0;
			siInfo.nMax = std::max( m_iContentH - 1, 0 );
			siInfo.nPage = UINT( std::max<LONG>( rClient.Height(), 0 ) );
			siInfo.nPos = m_iScrollY;
			::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
		}
		if ( iOld != m_iScrollY ) { Scrolled(); }
	}

	/**
	 * WM_CTLCOLORSTATIC (gives native check boxes and labels the background of the control).
	 **/
	CWidget::LSW_HANDLED CPeControl::CtlColorStatic( HDC _hDc, CWidget * /*_pwControl*/, HBRUSH &_hBrush ) {
		const COLORREF crBack = BackColor();
		::SetBkColor( _hDc, crBack );
		::SetTextColor( _hDc, Colors().crText );
		_hBrush = lsw::CBase::BrushCache().Brush( crBack );
		return LSW_H_HANDLED;
	}

	/**
	 * Starts tracking the mouse so that MouseLeave() is called.
	 **/
	void CPeControl::TrackMouse() {
		if ( m_bTrackingMouse ) { return; }
		TRACKMOUSEEVENT tmeEvent = { sizeof( tmeEvent ) };
		tmeEvent.dwFlags = TME_LEAVE;
		tmeEvent.hwndTrack = Wnd();
		m_bTrackingMouse = ::TrackMouseEvent( &tmeEvent ) != FALSE;
	}

	/**
	 * WM_PAINT.
	 **/
	CWidget::LSW_HANDLED CPeControl::Paint() {
		LSW_BEGINPAINT bpPaint( Wnd() );
		const LSW_RECT rClient = ClientRect();
		if ( rClient.Width() <= 0 || rClient.Height() <= 0 || !bpPaint.hDc ) { return LSW_H_HANDLED; }
		HDC hDcMem = ::CreateCompatibleDC( bpPaint.hDc );
		HBITMAP hBmp = ::CreateCompatibleBitmap( bpPaint.hDc, int( rClient.Width() ), int( rClient.Height() ) );
		if ( hDcMem && hBmp ) {
			{
				LSW_SELECTOBJECT soBmp( hDcMem, hBmp );
				::FillRect( hDcMem, &rClient, lsw::CBase::BrushCache().Brush( BackColor() ) );
				Draw( hDcMem, rClient );
				::BitBlt( bpPaint.hDc, 0, 0, int( rClient.Width() ), int( rClient.Height() ), hDcMem, 0, 0, SRCCOPY );
			}
		}
		else {
			::FillRect( bpPaint.hDc, &rClient, lsw::CBase::BrushCache().Brush( BackColor() ) );
		}
		if ( hBmp ) { ::DeleteObject( hBmp ); }
		if ( hDcMem ) { ::DeleteDC( hDcMem ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_VSCROLL.
	 **/
	CWidget::LSW_HANDLED CPeControl::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget || !m_bCanScroll ) { return LSW_H_CONTINUE; }
		const int iPage = std::max( int( ClientRect().Height() ), 1 );
		const int iLine = Scale( 40 );
		int iNew = m_iScrollY;
		switch ( _uScrollType ) {
			case SB_LINEUP : { iNew -= iLine; break; }
			case SB_LINEDOWN : { iNew += iLine; break; }
			case SB_PAGEUP : { iNew -= iPage; break; }
			case SB_PAGEDOWN : { iNew += iPage; break; }
			case SB_TOP : { iNew = 0; break; }
			case SB_BOTTOM : { iNew = m_iContentH; break; }
			case SB_THUMBTRACK : {}		MX_FALLTHROUGH
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { iNew = siInfo.nTrackPos; }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		SetScrollY( iNew );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEWHEEL.
	 **/
	CWidget::LSW_HANDLED CPeControl::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		if ( !m_bCanScroll || m_iContentH <= int( ClientRect().Height() ) ) { return LSW_H_CONTINUE; }
		const int iDelta = GET_WHEEL_DELTA_WPARAM( _dwVirtKeys );
		UINT uiLines = 3;
		::SystemParametersInfoW( SPI_GETWHEELSCROLLLINES, 0, &uiLines, 0 );
		if ( uiLines == WHEEL_PAGESCROLL ) { uiLines = 10; }
		SetScrollY( m_iScrollY - ::MulDiv( iDelta, int( uiLines ) * Scale( 18 ), WHEEL_DELTA ) );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_SETFOCUS.
	 **/
	CWidget::LSW_HANDLED CPeControl::SetFocus( HWND /*_hPrevFocus*/ ) {
		m_bFocused = true;
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_KILLFOCUS.
	 **/
	CWidget::LSW_HANDLED CPeControl::KillFocus( HWND /*_hNewFocus*/ ) {
		m_bFocused = false;
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeControl::MouseLeave() {
		m_bTrackingMouse = false;
		return LSW_H_CONTINUE;
	}

	/**
	 * Registers the shared window class if needed and sets it in a layout.
	 *
	 * \param _wlLayout The layout.
	 * \return Returns a copy of the layout using the shared window class.
	 **/
	LSW_WIDGET_LAYOUT CPeControl::PrepareLayout( const LSW_WIDGET_LAYOUT &_wlLayout ) {
		if ( !m_aAtom ) {
			lsw::CWndClassEx wceEx;
			wceEx.SetInstance( lsw::CBase::GetThisHandle() );
			WCHAR szStr[19];
			mx::CUtilities::RandomString( szStr, std::size( szStr ) );
			wceEx.SetClassName( szStr );
			wceEx.SetStyle( CS_DBLCLKS );
			wceEx.SetBackgroundBrush( NULL );
			wceEx.SetWindPro( CWidget::WindowProc );
			wceEx.SetCursor( ::LoadCursorW( NULL, IDC_ARROW ) );
			m_aAtom = lsw::CBase::RegisterClassExW( wceEx.Obj() );
		}
		return _wlLayout.ChangeClass( reinterpret_cast<LPCWSTR>(m_aAtom) );
	}

	/**
	 * Creates the shared fonts.
	 **/
	void CPeControl::CreateFonts() {
		if ( m_hFonts[MX_F_NORMAL] ) { return; }
		LOGFONTW lfBase = lsw::CBase::NonClientMetrics().lfMessageFont;
		if ( !lfBase.lfHeight ) { lfBase.lfHeight = -Scale( 12 ); }
		const LONG lBase = lfBase.lfHeight < 0 ? -lfBase.lfHeight : lfBase.lfHeight;
		auto fMake = [&]( double _dScale, LONG _lWeight ) {
			LOGFONTW lfFont = lfBase;
			lfFont.lfHeight = -LONG( double( lBase ) * _dScale + 0.5 );
			lfFont.lfWeight = _lWeight;
			lfFont.lfQuality = CLEARTYPE_QUALITY;
			return ::CreateFontIndirectW( &lfFont );
		};
		m_hFonts[MX_F_NORMAL] = fMake( 1.0, FW_NORMAL );
		m_hFonts[MX_F_SMALL] = fMake( 0.92, FW_NORMAL );
		m_hFonts[MX_F_BOLD] = fMake( 1.0, FW_SEMIBOLD );
		m_hFonts[MX_F_HEADING] = fMake( 1.2, FW_SEMIBOLD );
		m_hFonts[MX_F_TITLE] = fMake( 1.75, FW_BOLD );

		{
			LOGFONTW lfIcon = lfBase;
			lfIcon.lfHeight = -LONG( double( lBase ) * 1.2 + 0.5 );
			lfIcon.lfWeight = FW_NORMAL;
			lfIcon.lfItalic = FALSE;
			lfIcon.lfCharSet = DEFAULT_CHARSET;
			lfIcon.lfQuality = CLEARTYPE_QUALITY;
			const CSecureWString swsFace = _DEC_WS_EE207214_Segoe_MDL2_Assets;
			const size_t sLen = std::min<size_t>( swsFace.size(), LF_FACESIZE - 1 );
			std::memcpy( lfIcon.lfFaceName, swsFace.c_str(), sLen * sizeof( wchar_t ) );
			lfIcon.lfFaceName[sLen] = L'\0';
			HFONT hIcon = ::CreateFontIndirectW( &lfIcon );
			if ( hIcon ) {
				HDC hDc = ::GetDC( NULL );
				bool bMatch = false;
				if ( hDc ) {
					wchar_t wcFace[LF_FACESIZE] = {};
					{
						LSW_SELECTOBJECT soFont( hDc, hIcon );
						::GetTextFaceW( hDc, LF_FACESIZE, wcFace );
					}
					bMatch = ::CompareStringOrdinal( wcFace, -1, lfIcon.lfFaceName, -1, TRUE ) == CSTR_EQUAL;
					::ReleaseDC( NULL, hDc );
				}
				if ( !bMatch ) {
					::DeleteObject( hIcon );
					hIcon = NULL;
				}
			}
			m_hFonts[MX_F_ICON] = hIcon;
		}

		{
			LOGFONTW lfMono = lfBase;
			lfMono.lfHeight = -LONG( double( lBase ) * 1.0 + 0.5 );
			lfMono.lfWeight = FW_NORMAL;
			lfMono.lfItalic = FALSE;
			lfMono.lfCharSet = DEFAULT_CHARSET;
			lfMono.lfQuality = CLEARTYPE_QUALITY;
			lfMono.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
			const CSecureWString swsFace = _DEC_WS_A4207D2F_Consolas;
			const size_t sLen = std::min<size_t>( swsFace.size(), LF_FACESIZE - 1 );
			std::memcpy( lfMono.lfFaceName, swsFace.c_str(), sLen * sizeof( wchar_t ) );
			lfMono.lfFaceName[sLen] = L'\0';
			m_hFonts[MX_F_MONO] = ::CreateFontIndirectW( &lfMono );
		}

		HDC hDc = ::GetDC( NULL );
		for ( size_t I = 0; I < MX_F_TOTAL; ++I ) {
			m_iFontHeights[I] = Scale( 16 );
			if ( hDc && m_hFonts[I] ) {
				LSW_SELECTOBJECT soFont( hDc, m_hFonts[I] );
				TEXTMETRICW tmMetrics = {};
				if ( ::GetTextMetricsW( hDc, &tmMetrics ) ) { m_iFontHeights[I] = int( tmMetrics.tmHeight ); }
			}
		}
		if ( hDc ) { ::ReleaseDC( NULL, hDc ); }
	}

	/**
	 * Destroys the shared fonts.
	 **/
	void CPeControl::DestroyFonts() {
		for ( size_t I = 0; I < MX_F_TOTAL; ++I ) {
			if ( m_hFonts[I] ) {
				::DeleteObject( m_hFonts[I] );
				m_hFonts[I] = NULL;
			}
		}
	}


	// == CPeNavList.
	/**
	 * Sets the badge of an item.
	 *
	 * \param _ui32Id The ID of the item.
	 * \param _swsBadge The badge text, or an empty string to remove the badge.
	 **/
	void CPeNavList::SetBadge( uint32_t _ui32Id, const CSecureWString &_swsBadge ) {
		for ( auto & aItem : m_vItems ) {
			if ( !aItem.bHeading && aItem.ui32Id == _ui32Id ) {
				aItem.swsBadge = _swsBadge;
				::InvalidateRect( Wnd(), NULL, FALSE );
				return;
			}
		}
	}

	/**
	 * Sets the items.
	 *
	 * \param _vItems The items.
	 **/
	void CPeNavList::SetItems( const std::vector<MX_ITEM> &_vItems ) {
		const uint32_t ui32Sel = SelectedId();
		m_vItems = _vItems;
		m_sSel = SIZE_MAX;
		m_sHot = SIZE_MAX;
		if ( ui32Sel != 0xFFFFFFFF ) { SetSelectedId( ui32Sel, false ); }
		UpdateContent();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Selects the item with a given page ID.
	 *
	 * \param _ui32Id The page ID.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeNavList::SetSelectedId( uint32_t _ui32Id, bool _bNotify ) {
		for ( size_t I = 0; I < m_vItems.size(); ++I ) {
			if ( !m_vItems[I].bHeading && m_vItems[I].ui32Id == _ui32Id ) {
				Select( I, _bNotify );
				return;
			}
		}
	}

	/**
	 * Gets the page ID of the selected item.
	 *
	 * \return Returns the page ID of the selected item, or 0xFFFFFFFF if nothing is selected.
	 **/
	uint32_t CPeNavList::SelectedId() const {
		return m_sSel < m_vItems.size() ? m_vItems[m_sSel].ui32Id : 0xFFFFFFFF;
	}

	/**
	 * Gets the rectangle of an item in client coordinates (scrolling applied).
	 *
	 * \param _sIdx The item.
	 * \return Returns the rectangle of the item.
	 **/
	LSW_RECT CPeNavList::ItemRect( size_t _sIdx ) const {
		const LSW_RECT rClient = ClientRect();
		int iY = Scale( 8 ) - m_iScrollY;
		for ( size_t I = 0; I < _sIdx && I < m_vItems.size(); ++I ) { iY += ItemHeight( I ); }
		return LSW_RECT( rClient.left, iY, rClient.right, iY + ItemHeight( _sIdx ) );
	}

	/**
	 * Gets the height of an item.
	 *
	 * \param _sIdx The item.
	 * \return Returns the height of the item in pixels.
	 **/
	int CPeNavList::ItemHeight( size_t _sIdx ) const {
		if ( _sIdx >= m_vItems.size() ) { return 0; }
		if ( m_vItems[_sIdx].bHeading ) { return std::max( Scale( 30 ), FontHeight( MX_F_SMALL ) + Scale( 14 ) ); }
		return std::max( Scale( 30 ), FontHeight( MX_F_NORMAL ) + Scale( 12 ) );
	}

	/**
	 * Finds the item at a point.
	 *
	 * \param _iX The horizontal position in client coordinates.
	 * \param _iY The vertical position in client coordinates.
	 * \return Returns the item or SIZE_MAX.
	 **/
	size_t CPeNavList::HitTest( int /*_iX*/, int _iY ) const {
		int iY = Scale( 8 ) - m_iScrollY;
		for ( size_t I = 0; I < m_vItems.size(); ++I ) {
			const int iH = ItemHeight( I );
			if ( _iY >= iY && _iY < iY + iH ) { return I; }
			iY += iH;
		}
		return SIZE_MAX;
	}

	/**
	 * Selects an item.
	 *
	 * \param _sIdx The item.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeNavList::Select( size_t _sIdx, bool _bNotify ) {
		if ( _sIdx >= m_vItems.size() || m_vItems[_sIdx].bHeading || !m_vItems[_sIdx].bEnabled ) { return; }
		const bool bChanged = _sIdx != m_sSel;
		m_sSel = _sIdx;
		EnsureVisible( _sIdx );
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( bChanged && _bNotify && m_fOnSelect ) { m_fOnSelect( m_vItems[_sIdx].ui32Id ); }
	}

	/**
	 * Scrolls so that an item is visible.
	 *
	 * \param _sIdx The item.
	 **/
	void CPeNavList::EnsureVisible( size_t _sIdx ) {
		if ( _sIdx >= m_vItems.size() ) { return; }
		const LSW_RECT rClient = ClientRect();
		const LSW_RECT rItem = ItemRect( _sIdx );
		if ( rItem.top < rClient.top ) { SetScrollY( m_iScrollY + rItem.top - rClient.top ); }
		else if ( rItem.bottom > rClient.bottom ) { SetScrollY( m_iScrollY + rItem.bottom - rClient.bottom ); }
	}

	/**
	 * Recomputes the height of the content.
	 **/
	void CPeNavList::UpdateContent() {
		int iH = Scale( 16 );
		for ( size_t I = 0; I < m_vItems.size(); ++I ) { iH += ItemHeight( I ); }
		SetContentHeight( iH );
	}

	/**
	 * Draws the control.
	 **/
	void CPeNavList::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iPad = Scale( 8 );
		const int iIconW = Scale( 28 );
		for ( size_t I = 0; I < m_vItems.size(); ++I ) {
			const LSW_RECT rItem = ItemRect( I );
			if ( rItem.bottom < _rClient.top || rItem.top > _rClient.bottom ) { continue; }
			const MX_ITEM & iItem = m_vItems[I];
			if ( iItem.bHeading ) {
				LSW_RECT rText( rItem.left + iPad + Scale( 6 ), rItem.top + Scale( 8 ), rItem.right - iPad, rItem.bottom );
				Text( _hDc, iItem.swsText.c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
				continue;
			}
			LSW_RECT rBack( rItem.left + iPad, rItem.top + Scale( 1 ), rItem.right - iPad, rItem.bottom - Scale( 1 ) );
			const bool bSel = I == m_sSel;
			if ( bSel ) {
				FillRoundRect( _hDc, rBack, Scale( 4 ), cColors.crSelected, cColors.crSelected, false );
				LSW_RECT rBar( rBack.left, rBack.top + Scale( 6 ), rBack.left + Scale( 3 ), rBack.bottom - Scale( 6 ) );
				FillRoundRect( _hDc, rBar, Scale( 1 ), cColors.crAccent, cColors.crAccent, false );
			}
			else if ( I == m_sHot && iItem.bEnabled ) {
				FillRoundRect( _hDc, rBack, Scale( 4 ), cColors.crHover, cColors.crHover, false );
			}
			if ( bSel && m_bFocused ) {
				LSW_RECT rFocus = rBack;
				::InflateRect( &rFocus, -Scale( 1 ), -Scale( 1 ) );
				::DrawFocusRect( _hDc, &rFocus );
			}
			const COLORREF crText = !iItem.bEnabled ? cColors.crDisabled : cColors.crText;
			const COLORREF crIcon = !iItem.bEnabled ? cColors.crDisabled : (bSel ? cColors.crAccent : cColors.crSubtle);
			LSW_RECT rIcon( rBack.left + Scale( 8 ), rBack.top, rBack.left + Scale( 8 ) + iIconW, rBack.bottom );
			Icon( _hDc, iItem.wcIcon, rIcon, crIcon );
			LSW_RECT rText( rIcon.right + Scale( 6 ), rBack.top, rBack.right - Scale( 6 ), rBack.bottom );
			if ( !iItem.swsBadge.empty() ) {
				const int iBadgeW = TextWidth( _hDc, iItem.swsBadge.c_str(), MX_F_SMALL ) + Scale( 12 );
				const int iBadgeH = FontHeight( MX_F_SMALL ) + Scale( 4 );
				const int iBadgeTop = rBack.top + (rBack.Height() - iBadgeH) / 2;
				LSW_RECT rBadge( rBack.right - Scale( 6 ) - iBadgeW, iBadgeTop, rBack.right - Scale( 6 ), iBadgeTop + iBadgeH );
				if ( rBadge.left > rText.left + Scale( 24 ) ) {
					const COLORREF crBadgeBack = bSel ? Blend( cColors.crSelected, cColors.crAccent, 0.18 ) : cColors.crHover;
					FillRoundRect( _hDc, rBadge, iBadgeH / 2, crBadgeBack, crBadgeBack, false );
					Text( _hDc, iItem.swsBadge.c_str(), rBadge, MX_F_SMALL, !iItem.bEnabled ? cColors.crDisabled : cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					rText.right = rBadge.left - Scale( 4 );
				}
			}
			Text( _hDc, iItem.swsText.c_str(), rText, bSel ? MX_F_BOLD : MX_F_NORMAL, crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		LSW_RECT rEdge( _rClient.right - 1, _rClient.top, _rClient.right, _rClient.bottom );
		::FillRect( _hDc, &rEdge, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeNavList::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateContent();
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeNavList::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		Select( HitTest( _pCursorPos.x, _pCursorPos.y ), true );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeNavList::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sHot = HitTest( _pCursorPos.x, _pCursorPos.y );
		if ( sHot != m_sHot ) {
			m_sHot = sHot;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeNavList::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeNavList::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		auto fStep = [&]( size_t _sFrom, int _iDir ) -> size_t {
			size_t sIdx = _sFrom;
			for ( size_t I = 0; I < m_vItems.size(); ++I ) {
				if ( _iDir < 0 ) {
					if ( sIdx == 0 || sIdx == SIZE_MAX ) { return _sFrom; }
					--sIdx;
				}
				else {
					sIdx = (sIdx == SIZE_MAX) ? 0 : sIdx + 1;
					if ( sIdx >= m_vItems.size() ) { return _sFrom; }
				}
				if ( !m_vItems[sIdx].bHeading && m_vItems[sIdx].bEnabled ) { return sIdx; }
			}
			return _sFrom;
		};
		switch ( _uiKeyCode ) {
			case VK_UP : {
				Select( fStep( m_sSel, -1 ), true );
				return LSW_H_HANDLED;
			}
			case VK_DOWN : {
				Select( fStep( m_sSel, 1 ), true );
				return LSW_H_HANDLED;
			}
			case VK_HOME : {
				Select( fStep( SIZE_MAX, 1 ), true );
				return LSW_H_HANDLED;
			}
			case VK_END : {
				size_t sLast = m_sSel;
				for ( size_t I = m_vItems.size(); I--; ) {
					if ( !m_vItems[I].bHeading && m_vItems[I].bEnabled ) {
						sLast = I;
						break;
					}
				}
				Select( sLast, true );
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}


	// == CPeInfoTile.
	/**
	 * Sets the text of the tile.
	 *
	 * \param _swsLabel The label.
	 * \param _swsValue The value.
	 * \param _swsNote A note shown under the value, or an empty string.
	 * \param _sStatus The status, shown as a dot before the note.
	 **/
	void CPeInfoTile::SetText( const CSecureWString &_swsLabel, const CSecureWString &_swsValue, const CSecureWString &_swsNote, MX_STATUS _sStatus ) {
		m_swsLabel = _swsLabel;
		m_swsValue = _swsValue;
		m_swsNote = _swsNote;
		m_sStatus = _sStatus;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height a tile needs.
	 *
	 * \param _bNote True if the tile has a note.
	 * \return Returns the height in pixels.
	 **/
	int CPeInfoTile::PreferredHeight( bool _bNote ) {
		int iH = Scale( 10 ) + FontHeight( MX_F_SMALL ) + Scale( 3 ) + FontHeight( MX_F_BOLD ) + Scale( 10 );
		if ( _bNote ) { iH += FontHeight( MX_F_SMALL ) + Scale( 2 ); }
		return iH;
	}

	/**
	 * Draws the control.
	 **/
	void CPeInfoTile::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rCard = _rClient;
		FillRoundRect( _hDc, rCard, Scale( 6 ), m_bHot ? cColors.crHover : cColors.crCard, cColors.crBorder, true );
		const int iPadX = Scale( 12 );
		int iY = rCard.top + Scale( 10 );
		LSW_RECT rLabel( rCard.left + iPadX, iY, rCard.right - iPadX, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsLabel.c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		iY = rLabel.bottom + Scale( 3 );
		LSW_RECT rValue( rCard.left + iPadX, iY, rCard.right - iPadX, iY + FontHeight( MX_F_BOLD ) );
		Text( _hDc, m_swsValue.c_str(), rValue, MX_F_BOLD, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		if ( !m_swsNote.empty() ) {
			iY = rValue.bottom + Scale( 2 );
			int iX = rCard.left + iPadX;
			if ( m_sStatus != MX_S_NONE ) {
				const int iDot = Scale( 7 );
				const int iDotY = iY + (FontHeight( MX_F_SMALL ) - iDot) / 2;
				LSW_RECT rDot( iX, iDotY, iX + iDot, iDotY + iDot );
				FillRoundRect( _hDc, rDot, iDot / 2, StatusColor( m_sStatus ), StatusColor( m_sStatus ), false );
				iX += iDot + Scale( 5 );
			}
			LSW_RECT rNote( iX, iY, rCard.right - iPadX, iY + FontHeight( MX_F_SMALL ) );
			Text( _hDc, m_swsNote.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * Gets the text of the tile ("Label: Value (Note)") for copying.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeInfoTile::ToText() const {
		CSecureWString swsText = m_swsLabel;
		swsText.push_back( L':' );
		swsText.push_back( L' ' );
		swsText += m_swsValue;
		if ( !m_swsNote.empty() ) {
			swsText.push_back( L' ' );
			swsText.push_back( L'(' );
			swsText += m_swsNote;
			swsText.push_back( L')' );
		}
		return swsText;
	}

	/**
	 * WM_LBUTTONDBLCLK.
	 **/
	CWidget::LSW_HANDLED CPeInfoTile::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		CopyText( Wnd(), m_swsValue );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_CONTEXTMENU.
	 **/
	CWidget::LSW_HANDLED CPeInfoTile::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		const CSecureWString swsCopy = _DEC_WS_3B6187DD__Copy_Value;
		const CSecureWString swsCopyAll = _DEC_WS_07618232_Copy__Label_and_Value;
		::AppendMenuW( hMenu, MF_STRING | (m_swsValue.empty() ? MF_GRAYED : 0), 1, swsCopy.c_str() );
		::AppendMenuW( hMenu, MF_STRING | (m_swsValue.empty() ? MF_GRAYED : 0), 2, swsCopyAll.c_str() );
		if ( _iX == -1 && _iY == -1 ) {
			POINT pPt = { 0, 0 };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		if ( iCmd == 1 ) { CopyText( Wnd(), m_swsValue ); }
		else if ( iCmd == 2 ) { CopyText( Wnd(), ToText() ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeInfoTile::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		TrackMouse();
		if ( !m_bHot ) {
			m_bHot = true;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeInfoTile::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_bHot ) {
			m_bHot = false;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}


	// == CPeLayoutBar.
	/**
	 * Sets the parts of the file.
	 *
	 * \param _vSegments The parts, which should not overlap.
	 * \param _ui64Total The size of the file.
	 * \param _swsStart The text under the left end of the bar.
	 * \param _swsEnd The text under the right end of the bar.
	 * \param _swsHint The text shown under the bar while nothing is hovered.
	 **/
	void CPeLayoutBar::SetSegments( const std::vector<MX_SEGMENT> &_vSegments, uint64_t _ui64Total,
		const CSecureWString &_swsStart, const CSecureWString &_swsEnd, const CSecureWString &_swsHint ) {
		m_vSegments = _vSegments;
		m_ui64Total = _ui64Total;
		m_swsStart = _swsStart;
		m_swsEnd = _swsEnd;
		m_swsHint = _swsHint;
		m_sHot = SIZE_MAX;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height the bar needs.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeLayoutBar::PreferredHeight() {
		return Scale( 34 ) + Scale( 6 ) + FontHeight( MX_F_SMALL ) + Scale( 4 ) + FontHeight( MX_F_NORMAL ) + Scale( 4 );
	}

	/**
	 * Gets the rectangle of the bar.
	 *
	 * \param _rClient The client rectangle.
	 * \return Returns the rectangle of the bar.
	 **/
	LSW_RECT CPeLayoutBar::BarRect( const LSW_RECT &_rClient ) const {
		return LSW_RECT( _rClient.left + 1, _rClient.top + 1, _rClient.right - 1, _rClient.top + 1 + Scale( 34 ) );
	}

	/**
	 * Gets the horizontal extent of a part.
	 *
	 * \param _sIdx The part.
	 * \param _rBar The rectangle of the bar.
	 * \param _iLeft Receives the left edge.
	 * \param _iRight Receives the right edge.
	 **/
	void CPeLayoutBar::SegmentSpan( size_t _sIdx, const LSW_RECT &_rBar, int &_iLeft, int &_iRight ) const {
		_iLeft = _iRight = int( _rBar.left );
		if ( _sIdx >= m_vSegments.size() || !m_ui64Total ) { return; }
		const double dW = double( _rBar.Width() );
		const uint64_t ui64Start = std::min( m_vSegments[_sIdx].ui64Start, m_ui64Total );
		const uint64_t ui64End = std::min( ui64Start + m_vSegments[_sIdx].ui64Size, m_ui64Total );
		_iLeft = int( _rBar.left ) + int( dW * double( ui64Start ) / double( m_ui64Total ) );
		_iRight = int( _rBar.left ) + int( dW * double( ui64End ) / double( m_ui64Total ) );
		if ( _iRight - _iLeft < Scale( 3 ) ) { _iRight = std::min<int>( _iLeft + Scale( 3 ), int( _rBar.right ) ); }
	}

	/**
	 * Draws the control.
	 **/
	void CPeLayoutBar::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const LSW_RECT rBar = BarRect( _rClient );
		FillRoundRect( _hDc, rBar, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
		for ( size_t I = 0; I < m_vSegments.size(); ++I ) {
			int iL, iR;
			SegmentSpan( I, rBar, iL, iR );
			LSW_RECT rSeg( iL, rBar.top + 1, iR, rBar.bottom - 1 );
			if ( rSeg.Width() <= 0 ) { continue; }
			const COLORREF crSeg = I == m_sHot ? Blend( m_vSegments[I].crColor, RGB( 0xFF, 0xFF, 0xFF ), 0.25 ) : m_vSegments[I].crColor;
			::FillRect( _hDc, &rSeg, lsw::CBase::BrushCache().Brush( crSeg ) );
			LSW_RECT rDiv( rSeg.right - 1, rSeg.top, rSeg.right, rSeg.bottom );
			::FillRect( _hDc, &rDiv, lsw::CBase::BrushCache().Brush( cColors.crBack ) );
			const int iTextW = TextWidth( _hDc, m_vSegments[I].swsLabel.c_str(), MX_F_SMALL );
			if ( iTextW && iTextW + Scale( 8 ) <= rSeg.Width() ) {
				const double dLum = 0.299 * GetRValue( crSeg ) + 0.587 * GetGValue( crSeg ) + 0.114 * GetBValue( crSeg );
				Text( _hDc, m_vSegments[I].swsLabel.c_str(), rSeg, MX_F_SMALL, dLum < 150.0 ? RGB( 0xFF, 0xFF, 0xFF ) : RGB( 0x1A, 0x1A, 0x1A ), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
		}
		if ( m_sHot < m_vSegments.size() ) {
			int iL, iR;
			SegmentSpan( m_sHot, rBar, iL, iR );
			LSW_RECT rHot( iL, rBar.top, iR, rBar.bottom );
			LSW_HPEN hpPen( PS_SOLID, std::max( Scale( 2 ), 1 ), cColors.crText );
			LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
			LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
			::Rectangle( _hDc, rHot.left, rHot.top, rHot.right, rHot.bottom );
		}

		int iY = rBar.bottom + Scale( 6 );
		LSW_RECT rAxis( rBar.left, iY, rBar.right, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsStart.c_str(), rAxis, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE );
		Text( _hDc, m_swsEnd.c_str(), rAxis, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_TOP | DT_SINGLELINE );
		iY = rAxis.bottom + Scale( 4 );
		LSW_RECT rDetails( rBar.left, iY, rBar.right, iY + FontHeight( MX_F_NORMAL ) );
		if ( m_sHot < m_vSegments.size() ) {
			Text( _hDc, m_vSegments[m_sHot].swsDetails.c_str(), rDetails, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		else {
			Text( _hDc, m_swsHint.c_str(), rDetails, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeLayoutBar::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const LSW_RECT rBar = BarRect( ClientRect() );
		size_t sHot = SIZE_MAX;
		if ( _pCursorPos.y >= rBar.top && _pCursorPos.y < rBar.bottom ) {
			for ( size_t I = m_vSegments.size(); I--; ) {
				int iL, iR;
				SegmentSpan( I, rBar, iL, iR );
				if ( _pCursorPos.x >= iL && _pCursorPos.x < iR ) {
					sHot = I;
					break;
				}
			}
		}
		if ( sHot != m_sHot ) {
			m_sHot = sHot;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeLayoutBar::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}


	// == CPeExpander.
	/**
	 * Sets the content of the card.
	 *
	 * \param _swsTitle The title.
	 * \param _swsSummary The summary shown at the right of the title row.
	 * \param _sSummaryStatus The status of the summary.
	 * \param _vLines The lines shown while expanded.
	 **/
	void CPeExpander::SetContent( const CSecureWString &_swsTitle, const CSecureWString &_swsSummary, MX_STATUS _sSummaryStatus,
		const std::vector<MX_LINE> &_vLines ) {
		m_swsTitle = _swsTitle;
		m_swsSummary = _swsSummary;
		m_sSummaryStatus = _sSummaryStatus;
		m_vLines = _vLines;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height the card needs in its current state.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeExpander::PreferredHeight() const {
		int iH = HeaderHeight();
		if ( m_bExpanded && m_vLines.size() ) { iH += int( m_vLines.size() ) * LineHeight() + Scale( 10 ); }
		return iH;
	}

	/**
	 * Expands or collapses the card.
	 *
	 * \param _bExpanded True to expand the card.
	 **/
	void CPeExpander::SetExpanded( bool _bExpanded ) {
		if ( _bExpanded == m_bExpanded ) { return; }
		m_bExpanded = _bExpanded;
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( m_fOnToggle ) { m_fOnToggle(); }
	}

	/**
	 * Gets the height of the title row.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeExpander::HeaderHeight() {
		return std::max( Scale( 38 ), FontHeight( MX_F_BOLD ) + Scale( 18 ) );
	}

	/**
	 * Gets the height of a line.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeExpander::LineHeight() {
		return std::max( Scale( 24 ), FontHeight( MX_F_NORMAL ) + Scale( 8 ) );
	}

	/**
	 * Builds the text of the card (title, summary, and lines) for copying.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeExpander::ToText() const {
		CSecureWString swsText = m_swsTitle;
		if ( !m_swsSummary.empty() ) {
			swsText.push_back( L':' );
			swsText.push_back( L' ' );
			swsText += m_swsSummary;
		}
		for ( size_t I = 0; I < m_vLines.size(); ++I ) {
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
			swsText.push_back( L'\t' );
			swsText += m_vLines[I].swsLabel;
			if ( !m_vLines[I].swsValue.empty() ) {
				swsText.push_back( L':' );
				swsText.push_back( L' ' );
				swsText += m_vLines[I].swsValue;
			}
		}
		return swsText;
	}

	/**
	 * Draws the control.
	 **/
	void CPeExpander::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		FillRoundRect( _hDc, _rClient, Scale( 6 ), cColors.crCard, cColors.crBorder, true );
		const int iHdr = HeaderHeight();
		LSW_RECT rHdr( _rClient.left + 1, _rClient.top + 1, _rClient.right - 1, _rClient.top + iHdr );
		if ( m_bHot ) {
			LSW_RECT rHot = rHdr;
			::InflateRect( &rHot, -Scale( 2 ), -Scale( 2 ) );
			FillRoundRect( _hDc, rHot, Scale( 5 ), cColors.crHover, cColors.crHover, false );
		}
		if ( m_bFocused ) {
			LSW_RECT rFocus = rHdr;
			::InflateRect( &rFocus, -Scale( 3 ), -Scale( 3 ) );
			::DrawFocusRect( _hDc, &rFocus );
		}
		const int iPadX = Scale( 12 );
		LSW_RECT rChevron( rHdr.left + Scale( 6 ), rHdr.top, rHdr.left + Scale( 6 ) + Scale( 22 ), rHdr.bottom );
		if ( Font( MX_F_ICON ) ) {
			Icon( _hDc, m_bExpanded ? wchar_t( 0xE70D ) : wchar_t( 0xE76C ), rChevron, cColors.crSubtle );
		}
		else {
			const wchar_t wcArrow[2] = { m_bExpanded ? wchar_t( 0x25BE ) : wchar_t( 0x25B8 ), 0 };
			Text( _hDc, wcArrow, rChevron, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}

		int iSummaryW = TextWidth( _hDc, m_swsSummary.c_str(), MX_F_NORMAL );
		const int iMaxSummary = std::max( 0, int( rHdr.Width() ) / 2 );
		iSummaryW = std::min( iSummaryW, iMaxSummary );
		LSW_RECT rSummary( rHdr.right - iPadX - iSummaryW, rHdr.top, rHdr.right - iPadX, rHdr.bottom );
		Text( _hDc, m_swsSummary.c_str(), rSummary, MX_F_NORMAL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		int iTitleRight = rSummary.left - Scale( 10 );
		if ( m_sSummaryStatus != MX_S_NONE && iSummaryW ) {
			const int iDot = Scale( 8 );
			LSW_RECT rDot( rSummary.left - Scale( 6 ) - iDot, rHdr.top + (rHdr.Height() - iDot) / 2, rSummary.left - Scale( 6 ), rHdr.top + (rHdr.Height() - iDot) / 2 + iDot );
			FillRoundRect( _hDc, rDot, iDot / 2, StatusColor( m_sSummaryStatus ), StatusColor( m_sSummaryStatus ), false );
			iTitleRight = rDot.left - Scale( 10 );
		}
		LSW_RECT rTitle( rChevron.right + Scale( 4 ), rHdr.top, iTitleRight, rHdr.bottom );
		Text( _hDc, m_swsTitle.c_str(), rTitle, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );

		if ( m_bExpanded && m_vLines.size() ) {
			LSW_RECT rDiv( rHdr.left + iPadX, rHdr.bottom, rHdr.right - iPadX, rHdr.bottom + 1 );
			::FillRect( _hDc, &rDiv, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			int iY = rHdr.bottom + Scale( 5 );
			const int iLineH = LineHeight();
			const int iLeft = rChevron.right + Scale( 4 );
			for ( size_t I = 0; I < m_vLines.size(); ++I ) {
				const MX_LINE & lLine = m_vLines[I];
				int iX = iLeft;
				if ( lLine.sStatus != MX_S_NONE ) {
					const int iDot = Scale( 7 );
					LSW_RECT rDot( iX, iY + (iLineH - iDot) / 2, iX + iDot, iY + (iLineH - iDot) / 2 + iDot );
					FillRoundRect( _hDc, rDot, iDot / 2, StatusColor( lLine.sStatus ), StatusColor( lLine.sStatus ), false );
				}
				iX += Scale( 7 ) + Scale( 8 );
				int iValueW = TextWidth( _hDc, lLine.swsValue.c_str(), MX_F_NORMAL );
				iValueW = std::min( iValueW, std::max( 0, int( rHdr.right - iPadX - iX ) * 3 / 5 ) );
				LSW_RECT rValue( rHdr.right - iPadX - iValueW, iY, rHdr.right - iPadX, iY + iLineH );
				Text( _hDc, lLine.swsValue.c_str(), rValue, MX_F_NORMAL, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
				LSW_RECT rLabel( iX, iY, (iValueW ? rValue.left - Scale( 12 ) : rHdr.right - iPadX), iY + iLineH );
				Text( _hDc, lLine.swsLabel.c_str(), rLabel, MX_F_NORMAL, iValueW ? cColors.crSubtle : cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
				iY += iLineH;
			}
		}
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeExpander::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		if ( _pCursorPos.y < HeaderHeight() ) { SetExpanded( !m_bExpanded ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeExpander::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const bool bHot = _pCursorPos.y < HeaderHeight();
		if ( bHot != m_bHot ) {
			m_bHot = bHot;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeExpander::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_bHot ) {
			m_bHot = false;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeExpander::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		switch ( _uiKeyCode ) {
			case VK_SPACE : {}		MX_FALLTHROUGH
			case VK_RETURN : {
				SetExpanded( !m_bExpanded );
				return LSW_H_HANDLED;
			}
			case VK_RIGHT : {
				SetExpanded( true );
				return LSW_H_HANDLED;
			}
			case VK_LEFT : {
				SetExpanded( false );
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_CONTEXTMENU.
	 **/
	CWidget::LSW_HANDLED CPeExpander::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		const CSecureWString swsToggle = m_bExpanded ? _DEC_WS_8EA46E08_C_ollapse : _DEC_WS_00832A66_E_xpand;
		const CSecureWString swsCopy = _DEC_WS_446FE619__Copy;
		::AppendMenuW( hMenu, MF_STRING | (m_vLines.empty() ? MF_GRAYED : 0), 1, swsToggle.c_str() );
		::AppendMenuW( hMenu, MF_STRING, 2, swsCopy.c_str() );
		if ( _iX == -1 && _iY == -1 ) {
			POINT pPt = { 0, 0 };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		if ( iCmd == 1 ) { SetExpanded( !m_bExpanded ); }
		else if ( iCmd == 2 ) { CopyText( Wnd(), ToText() ); }
		return LSW_H_HANDLED;
	}

}	// namespace mx
