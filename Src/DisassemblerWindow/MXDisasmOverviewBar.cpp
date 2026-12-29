#include "MXDisasmOverviewBar.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <algorithm>


namespace mx {

	CDisasmOverviewBar::CDisasmOverviewBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
		try {
			m_swsClasses[CDisasmDocument::MX_OC_UNREADABLE] = _DEC_WS_8CAEB9C5_Unreadable;
			m_swsClasses[CDisasmDocument::MX_OC_UNEXPLORED] = _DEC_WS_5E1FB99A_Unexplored;
			m_swsClasses[CDisasmDocument::MX_OC_DATA] = _DEC_WS_0DC15C5D_Data;
			m_swsClasses[CDisasmDocument::MX_OC_STRING] = _DEC_WS_9912B79F_String;
			m_swsClasses[CDisasmDocument::MX_OC_POINTER] = _DEC_WS_10AEAB2B_Code_pointer_or_import;
			m_swsClasses[CDisasmDocument::MX_OC_CODE] = _DEC_WS_7EB5C8DE_Code_outside_functions;
			m_swsClasses[CDisasmDocument::MX_OC_FUNCTION] = _DEC_WS_33D8746B_Function;
		}
		catch ( ... ) {}
	}

	// == Functions.
	/**
	 * Gets the height of the strip.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmOverviewBar::PreferredHeight() {
		return Scale( 20 );
	}

	/**
	 * Gets the color of an overview class.
	 *
	 * \param _ui8Class The CDisasmDocument::MX_OVERVIEW_CLASSES value.
	 * \return Returns the color.
	 **/
	COLORREF CDisasmOverviewBar::ClassColor( uint8_t _ui8Class ) {
		switch ( _ui8Class ) {
			case CDisasmDocument::MX_OC_UNEXPLORED : { return RGB( 0xC9, 0xBC, 0x9C ); }
			case CDisasmDocument::MX_OC_DATA : { return RGB( 0x9C, 0xA8, 0xB8 ); }
			case CDisasmDocument::MX_OC_STRING : { return RGB( 0x5F, 0xAE, 0x45 ); }
			case CDisasmDocument::MX_OC_POINTER : { return RGB( 0xD2, 0x6A, 0xD8 ); }
			case CDisasmDocument::MX_OC_CODE : { return RGB( 0xC2, 0x55, 0x38 ); }
			case CDisasmDocument::MX_OC_FUNCTION : { return RGB( 0x2E, 0x7C, 0xD6 ); }
			default : { return RGB( 0xE4, 0xE4, 0xE4 ); }
		}
	}

	/**
	 * Redraws the strip, summarizing the document again if it changed.
	 **/
	void CDisasmOverviewBar::Update() {
		if ( Wnd() ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
	}

	/**
	 * Gets the rectangle of the strip.
	 *
	 * \return Returns the rectangle.
	 **/
	LSW_RECT CDisasmOverviewBar::StripRect() const {
		LSW_RECT rRect = ClientRect();
		rRect.left += Scale( 8 );
		rRect.right -= Scale( 8 );
		rRect.top += Scale( 5 );
		rRect.bottom -= Scale( 4 );
		if ( rRect.right < rRect.left ) { rRect.right = rRect.left; }
		if ( rRect.bottom < rRect.top ) { rRect.bottom = rRect.top; }
		return rRect;
	}

	/**
	 * Summarizes the document again if it changed or the strip changed width.
	 **/
	void CDisasmOverviewBar::Summarize() {
		if ( !m_pdvhHost ) {
			m_vClasses.clear();
			return;
		}
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		const int iWidth = int( StripRect().Width() );
		if ( !ddDoc.Source() || iWidth <= 0 ) {
			m_vClasses.clear();
			m_ui64Size = 0;
			m_ui64Revision = 0;
			return;
		}
		if ( ddDoc.Revision() == m_ui64Revision && ddDoc.SpaceIndex() == m_sSpace && iWidth == m_iWidth && !m_vClasses.empty() ) { return; }
		m_ui64Revision = ddDoc.Revision();
		m_sSpace = ddDoc.SpaceIndex();
		m_iWidth = iWidth;
		ddDoc.Overview( size_t( iWidth ), m_vClasses, m_ui64First, m_ui64Size );
	}

	/**
	 * Gets the address at a horizontal position.
	 *
	 * \param _iX The horizontal position.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the strip shows addresses.
	 **/
	bool CDisasmOverviewBar::AddressAt( int _iX, uint64_t &_ui64Address ) const {
		const LSW_RECT rStrip = StripRect();
		const int iW = int( rStrip.Width() );
		if ( !m_ui64Size || iW <= 0 ) { return false; }
		const int iX = std::clamp( _iX - int( rStrip.left ), 0, iW - 1 );
		const long double ldFrac = (static_cast<long double>( iX ) + 0.5L) / static_cast<long double>( iW );
		uint64_t ui64Off = uint64_t( ldFrac * static_cast<long double>( m_ui64Size ) );
		if ( ui64Off >= m_ui64Size ) { ui64Off = m_ui64Size - 1; }
		_ui64Address = m_ui64First + ui64Off;
		return true;
	}

	/**
	 * Gets the horizontal position of an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the position.
	 **/
	int CDisasmOverviewBar::XOf( uint64_t _ui64Address ) const {
		const LSW_RECT rStrip = StripRect();
		if ( !m_ui64Size ) { return int( rStrip.left ); }
		const uint64_t ui64Off = _ui64Address < m_ui64First ? 0 : std::min( _ui64Address - m_ui64First, m_ui64Size );
		const long double ldFrac = static_cast<long double>( ui64Off ) / static_cast<long double>( m_ui64Size );
		return int( rStrip.left ) + int( ldFrac * static_cast<long double>( rStrip.Width() ) );
	}

	/**
	 * Describes the address under the mouse in the status bar.
	 *
	 * \param _iX The horizontal position of the mouse.
	 **/
	void CDisasmOverviewBar::Describe( int _iX ) {
		uint64_t ui64Address = 0;
		if ( !m_pdvhHost || !AddressAt( _iX, ui64Address ) ) { return; }
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const std::wstring wsDot( { L' ', wchar_t( 0x00B7 ), L' ' } );
			CSecureWString swsText = ddDoc.AddressText( ui64Address, true );
			const uint8_t ui8Class = ddDoc.OverviewClass( ui64Address );
			swsText += wsDot;
			swsText += m_swsClasses[std::min<uint8_t>( ui8Class, CDisasmDocument::MX_OC_TOTAL - 1 )];
			const uint32_t ui32Func = ddDoc.Analysis().FunctionAt( ui64Address );
			if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
				swsText += wsDot;
				swsText += ddDoc.FunctionName( ui32Func );
			}
			else if ( ui8Class != CDisasmDocument::MX_OC_UNREADABLE ) {
				CSecureWString swsName;
				int64_t i64Off = 0;
				if ( ddDoc.AddressToSymbol( ui64Address, swsName, i64Off ) && !swsName.empty() ) {
					swsText += wsDot;
					swsText += ddDoc.AddressName( ui64Address );
				}
			}
			m_pdvhHost->ViewStatus( swsText, false );
			m_bHoverText = true;
		}
		catch ( ... ) {}
	}

	/**
	 * Draws the strip.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmOverviewBar::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rLine = _rClient;
		rLine.top = rLine.bottom - 1;
		::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		Summarize();
		const LSW_RECT rStrip = StripRect();
		if ( m_vClasses.empty() || rStrip.Width() <= 0 ) {
			::FillRect( _hDc, &rStrip, lsw::CBase::BrushCache().Brush( Blend( cColors.crPanel, cColors.crBorder, 0.5 ) ) );
			return;
		}
		const int iW = int( rStrip.Width() );
		const size_t sCols = m_vClasses.size();
		int iRun = 0;
		for ( int I = 1; I <= iW; ++I ) {
			const size_t sA = std::min( size_t( iRun ) * sCols / size_t( iW ), sCols - 1 );
			const size_t sB = (I < iW) ? std::min( size_t( I ) * sCols / size_t( iW ), sCols - 1 ) : sCols;
			if ( I < iW && m_vClasses[sB] == m_vClasses[sA] ) { continue; }
			LSW_RECT rRun = rStrip;
			rRun.left = rStrip.left + iRun;
			rRun.right = rStrip.left + I;
			::FillRect( _hDc, &rRun, lsw::CBase::BrushCache().Brush( ClassColor( m_vClasses[sA] ) ) );
			iRun = I;
		}
		uint64_t ui64First = 0, ui64Last = 0, ui64Caret = 0;
		if ( m_pdvhHost && m_pdvhHost->ListingView( ui64First, ui64Last, ui64Caret ) ) {
			int iL = XOf( ui64First ), iR = XOf( ui64Last + 1 );
			if ( iR - iL < Scale( 3 ) ) {
				const int iMid = (iL + iR) / 2;
				iL = iMid - Scale( 3 ) / 2 - 1;
				iR = iL + Scale( 3 ) + 1;
			}
			iL = std::max( iL, int( rStrip.left ) - 1 );
			iR = std::min( iR, int( rStrip.right ) + 1 );
			LSW_HPEN hpPen( PS_SOLID, Scale( 2 ), cColors.crText );
			LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
			LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
			::Rectangle( _hDc, iL, int( rStrip.top ) - Scale( 2 ), iR, int( rStrip.bottom ) + Scale( 2 ) );
			const int iCaret = XOf( ui64Caret );
			const int iA = Scale( 4 );
			POINT pTri[3] = { { iCaret, int( rStrip.top ) }, { iCaret - iA, int( rStrip.top ) - iA - 1 }, { iCaret + iA, int( rStrip.top ) - iA - 1 } };
			LSW_HPEN hpTri( PS_SOLID, 1, cColors.crAccent );
			LSW_SELECTOBJECT soTri( _hDc, hpTri.hPen );
			LSW_SELECTOBJECT soFill( _hDc, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
			::Polygon( _hDc, pTri, 3 );
			LSW_RECT rCaret = rStrip;
			rCaret.left = iCaret;
			rCaret.right = iCaret + 1;
			::FillRect( _hDc, &rCaret, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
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
	CWidget::LSW_HANDLED CDisasmOverviewBar::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmOverviewBar::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		uint64_t ui64Address = 0;
		if ( !m_pdvhHost || !AddressAt( _pCursorPos.x, ui64Address ) ) { return LSW_H_HANDLED; }
		m_bDragging = true;
		::SetCapture( Wnd() );
		m_pdvhHost->GoTo( ui64Address, true );
		Describe( _pCursorPos.x );
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONUP.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmOverviewBar::LButtonUp( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		if ( m_bDragging ) {
			m_bDragging = false;
			if ( ::GetCapture() == Wnd() ) { ::ReleaseCapture(); }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmOverviewBar::MouseMove( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		TrackMouse();
		if ( m_bDragging && (_dwVirtKeys & MK_LBUTTON) && m_pdvhHost ) {
			uint64_t ui64Address = 0;
			if ( AddressAt( _pCursorPos.x, ui64Address ) ) { m_pdvhHost->GoTo( ui64Address, false ); }
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		Describe( _pCursorPos.x );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmOverviewBar::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_bHoverText && m_pdvhHost && !m_bDragging ) {
			m_bHoverText = false;
			m_pdvhHost->ViewStatus( CSecureWString(), false );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_CAPTURECHANGED.
	 *
	 * \param _pwNewCaptureOwner The window that gets the capture.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmOverviewBar::CaptureChanged( CWidget * /*_pwNewCaptureOwner*/ ) {
		m_bDragging = false;
		return LSW_H_HANDLED;
	}

}	// namespace mx
