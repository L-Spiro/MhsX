#include "MXPeResourcePreview.h"

#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cmath>

namespace mx {

	CPeResourcePreview::~CPeResourcePreview() {
		Reset( MX_M_NONE );
	}

	// == Functions.
	/**
	 * Shows a message.
	 *
	 * \param _wsMessage The message.
	 **/
	void CPeResourcePreview::SetNone( const std::wstring &_wsMessage ) {
		Reset( MX_M_NONE );
		m_wsMessage = _wsMessage;
		SetContentHeight( 0 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows icon or cursor renditions.
	 *
	 * \param _vRenditions The renditions.
	 **/
	void CPeResourcePreview::SetImages( const std::vector<MX_RENDITION> &_vRenditions ) {
		Reset( MX_M_IMAGES );
		m_vRenditions = _vRenditions;
		m_vIcons.assign( m_vRenditions.size(), NULL );
		for ( size_t I = 0; I < m_vRenditions.size(); ++I ) {
			const MX_RENDITION & rRend = m_vRenditions[I];
			if ( rRend.bMissing || !rRend.spData || rRend.spData->size() < 8 || rRend.spData->size() > 0x4000000 ) { continue; }
			const uint32_t ui32W = std::clamp<uint32_t>( rRend.ui32Width, 1, 1024 );
			const uint32_t ui32H = std::clamp<uint32_t>( rRend.ui32Height, 1, 1024 );
			m_vIcons[I] = ::CreateIconFromResourceEx( const_cast<PBYTE>(rRend.spData->data()), DWORD( rRend.spData->size() ), rRend.bCursor ? FALSE : TRUE,
				0x00030000, int( ui32W ), int( ui32H ), LR_DEFAULTCOLOR );
		}
		m_sSelected = m_vRenditions.size() ? 0 : SIZE_MAX;
		SetContentHeight( 0 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows a DIB.
	 *
	 * \param _spData The RT_BITMAP payload.
	 **/
	void CPeResourcePreview::SetBitmap( const std::shared_ptr<const std::vector<uint8_t>> &_spData ) {
		Reset( MX_M_BITMAP );
		m_spData = _spData;
		if ( m_spData ) { m_diDib = CPeResourceFormats::ParseDib( (*m_spData) ); }
		SetContentHeight( 0 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows text.
	 *
	 * \param _wsText The text.
	 * \param _bXml If true, XML syntax is highlighted.
	 **/
	void CPeResourcePreview::SetText( const std::wstring &_wsText, bool _bXml ) {
		Reset( MX_M_TEXT );
		m_bXml = _bXml;
		std::wstring wsLine;
		for ( size_t I = 0; I <= _wsText.size() && m_vLines.size() < 1000000; ++I ) {
			const wchar_t wcChar = I < _wsText.size() ? _wsText[I] : L'\n';
			if ( wcChar == L'\n' ) {
				m_vLines.push_back( wsLine );
				wsLine.clear();
			}
			else if ( wcChar == L'\t' ) { wsLine.append( 4 - (wsLine.size() % 4), L' ' ); }
			else if ( wcChar != L'\r' && wsLine.size() < 4096 ) { wsLine.push_back( wcChar < 0x20 ? wchar_t( 0xB7 ) : wcChar ); }
		}
		if ( m_bXml ) {
			bool bInComment = false;
			m_vInComment.resize( m_vLines.size() );
			for ( size_t I = 0; I < m_vLines.size(); ++I ) {
				m_vInComment[I] = bInComment ? 1 : 0;
				XmlSpans( m_vLines[I], bInComment );
			}
		}
		m_iScrollY = 0;
		SetContentHeight( int( std::min<size_t>( m_vLines.size(), 2000000 ) ) * LineHeight() + Scale( 12 ) );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows a hex dump.
	 *
	 * \param _spData The bytes.
	 **/
	void CPeResourcePreview::SetHex( const std::shared_ptr<const std::vector<uint8_t>> &_spData ) {
		Reset( MX_M_HEX );
		m_spData = _spData;
		m_iScrollY = 0;
		const uint64_t ui64Lines = m_spData ? (m_spData->size() + 15) / 16 : 0;
		SetContentHeight( int( std::min<uint64_t>( ui64Lines * uint64_t( LineHeight() ) + uint64_t( Scale( 12 ) ), 0x7FFFFFF0 ) ) );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows a menu template.
	 *
	 * \param _mMenu The menu.
	 **/
	void CPeResourcePreview::SetMenu( const CPeResourceFormats::MX_MENU &_mMenu ) {
		Reset( MX_M_MENU );
		m_mMenu = _mMenu;
		const std::vector<size_t> vTops = MenuTops();
		m_sSelected = vTops.size() ? 0 : SIZE_MAX;
		SetContentHeight( 0 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows a dialog template.
	 *
	 * \param _dDialog The dialog.
	 **/
	void CPeResourcePreview::SetDialog( const CPeResourceFormats::MX_DIALOG &_dDialog ) {
		Reset( MX_M_DIALOG );
		m_dDialog = _dDialog;
		SetContentHeight( 0 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Sets the background of image views.
	 *
	 * \param _ui32Background The background (MX_BACKGROUND).
	 **/
	void CPeResourcePreview::SetBackground( uint32_t _ui32Background ) {
		m_ui32Background = std::min<uint32_t>( _ui32Background, MX_B_DARK );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Sets the zoom of image views.
	 *
	 * \param _ui32Zoom The zoom (MX_ZOOM).
	 **/
	void CPeResourcePreview::SetZoom( uint32_t _ui32Zoom ) {
		m_ui32Zoom = std::min<uint32_t>( _ui32Zoom, MX_Z_200 );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Selects a rendition, a top-level menu, or a dialog control.
	 *
	 * \param _sIndex The index, or SIZE_MAX.
	 **/
	void CPeResourcePreview::SetSelected( size_t _sIndex ) {
		m_sSelected = _sIndex;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed at a given width (image, bitmap, menu, and dialog views).
	 *
	 * \param _iWidth The width.
	 * \return Returns the height in pixels.
	 **/
	int CPeResourcePreview::PreferredHeight( int _iWidth ) const {
		switch ( m_ui32Mode ) {
			case MX_M_IMAGES : {
				std::vector<LSW_RECT> vTiles, vImages;
				return LayoutImages( _iWidth, vTiles, vImages );
			}
			case MX_M_BITMAP : {
				if ( !m_diDib.bValid ) { return Scale( 60 ); }
				int iW, iH;
				DrawnSize( uint32_t( m_diDib.i32Width ), uint32_t( std::abs( m_diDib.i32Height ) ), _iWidth - Scale( 24 ), true, iW, iH );
				return iH + Scale( 24 );
			}
			case MX_M_MENU : {
				const int iBar = FontHeight( MX_F_NORMAL ) + Scale( 12 );
				const int iItem = FontHeight( MX_F_NORMAL ) + Scale( 10 );
				size_t sRows = 0;
				for ( auto aTop : MenuTops() ) {
					const std::vector<size_t> vKids = MenuChildren( aTop );
					size_t sDeep = vKids.size();
					for ( auto aKid : vKids ) {
						if ( m_mMenu.vItems[aKid].bPopup ) { sDeep = std::max( sDeep, MenuChildren( aKid ).size() + 1 ); }
					}
					sRows = std::max( sRows, sDeep );
				}
				return Scale( 16 ) + iBar + int( std::min<size_t>( sRows, 64 ) ) * iItem + Scale( 24 );
			}
			case MX_M_DIALOG : {
				LSW_RECT rFrame, rClient;
				double dX, dY;
				int iFontH;
				LayoutDialog( _iWidth, rFrame, rClient, dX, dY, iFontH );
				return int( rFrame.bottom ) + Scale( 16 );
			}
			case MX_M_TEXT : {}		MX_FALLTHROUGH
			case MX_M_HEX : { return int( std::min<size_t>( LineCount(), 24 ) ) * LineHeight() + Scale( 12 ); }
			default : { return FontHeight( MX_F_NORMAL ) + Scale( 32 ); }
		}
	}

	/**
	 * Gets the number of lines of a text or hex view.
	 *
	 * \return Returns the number of lines.
	 **/
	size_t CPeResourcePreview::LineCount() const {
		if ( m_ui32Mode == MX_M_TEXT ) { return m_vLines.size(); }
		if ( m_ui32Mode == MX_M_HEX && m_spData ) { return (m_spData->size() + 15) / 16; }
		return 0;
	}

	/**
	 * Releases the icons and resets the view.
	 *
	 * \param _ui32Mode The new mode.
	 **/
	void CPeResourcePreview::Reset( uint32_t _ui32Mode ) {
		for ( size_t I = 0; I < m_vIcons.size(); ++I ) {
			if ( !m_vIcons[I] ) { continue; }
			if ( I < m_vRenditions.size() && m_vRenditions[I].bCursor ) { ::DestroyCursor( HCURSOR( m_vIcons[I] ) ); }
			else { ::DestroyIcon( m_vIcons[I] ); }
		}
		m_vIcons.clear();
		m_vRenditions.clear();
		m_spData.reset();
		m_diDib = CPeResourceFormats::MX_DIB_INFO();
		m_vLines.clear();
		m_vInComment.clear();
		m_mMenu = CPeResourceFormats::MX_MENU();
		m_dDialog = CPeResourceFormats::MX_DIALOG();
		m_wsMessage.clear();
		m_sSelected = SIZE_MAX;
		m_ui32Mode = _ui32Mode;
		m_iScrollY = 0;
	}

	/**
	 * Computes the tiles of the renditions.
	 *
	 * \param _iWidth The width of the control.
	 * \param _vTiles Receives the tile of each rendition.
	 * \param _vImages Receives the image rectangle within each tile.
	 * \return Returns the height needed.
	 **/
	int CPeResourcePreview::LayoutImages( int _iWidth, std::vector<LSW_RECT> &_vTiles, std::vector<LSW_RECT> &_vImages ) const {
		_vTiles.clear();
		_vImages.clear();
		const int iPad = Scale( 12 ), iGap = Scale( 12 ), iInner = Scale( 8 );
		const int iLabelH = FontHeight( MX_F_SMALL ) + Scale( 6 );
		const int iAvail = std::max( _iWidth - iPad * 2, Scale( 40 ) );
		int iX = iPad, iY = iPad, iRowH = 0;
		const bool bSingle = m_vRenditions.size() == 1;
		for ( auto & aRend : m_vRenditions ) {
			int iW, iH;
			if ( aRend.bMissing ) { iW = iH = Scale( 32 ); }
			else { DrawnSize( aRend.ui32Width, aRend.ui32Height, iAvail - iInner * 2, bSingle, iW, iH ); }
			const int iTileW = std::max( iW + iInner * 2, Scale( 64 ) );
			const int iTileH = iH + iInner * 2 + iLabelH;
			if ( iX > iPad && iX + iTileW > iPad + iAvail ) {
				iX = iPad;
				iY += iRowH + iGap;
				iRowH = 0;
			}
			_vTiles.push_back( LSW_RECT( iX, iY, iX + iTileW, iY + iTileH ) );
			const int iImgX = iX + (iTileW - iW) / 2;
			_vImages.push_back( LSW_RECT( iImgX, iY + iInner, iImgX + iW, iY + iInner + iH ) );
			iX += iTileW + iGap;
			iRowH = std::max( iRowH, iTileH );
		}
		for ( size_t I = 0; I < _vTiles.size(); ++I ) {
			const LONG lRowBottom = [&]() {
				LONG lBottom = _vTiles[I].bottom;
				for ( auto & aTile : _vTiles ) {
					if ( aTile.top == _vTiles[I].top ) { lBottom = std::max( lBottom, aTile.bottom ); }
				}
				return lBottom;
			}();
			const LONG lShift = (lRowBottom - _vTiles[I].bottom) / 2;
			::OffsetRect( &_vTiles[I], 0, lShift );
			::OffsetRect( &_vImages[I], 0, lShift );
		}
		return (m_vRenditions.empty() ? Scale( 40 ) : iY + iRowH) + iPad;
	}

	/**
	 * Gets the drawn size of an image.
	 *
	 * \param _ui32W The native width.
	 * \param _ui32H The native height.
	 * \param _iMaxW The widest the image may be.
	 * \param _bSingle True if only one image is shown.
	 * \param _iW Receives the width.
	 * \param _iH Receives the height.
	 **/
	void CPeResourcePreview::DrawnSize( uint32_t _ui32W, uint32_t _ui32H, int _iMaxW, bool _bSingle, int &_iW, int &_iH ) const {
		const double dW = double( std::clamp<uint32_t>( _ui32W, 1, 0x10000 ) ), dH = double( std::clamp<uint32_t>( _ui32H, 1, 0x10000 ) );
		double dScale = 1.0;
		switch ( m_ui32Zoom ) {
			case MX_Z_100 : { dScale = 1.0; break; }
			case MX_Z_200 : { dScale = 2.0; break; }
			default : {
				const double dBox = double( _bSingle ? Scale( 256 ) : Scale( 128 ) );
				dScale = std::min( 1.0, dBox / std::max( dW, dH ) );
				if ( _bSingle && std::max( dW, dH ) < double( Scale( 64 ) ) ) { dScale = double( Scale( 64 ) ) / std::max( dW, dH ); }
			}
		}
		if ( dW * dScale > double( std::max( _iMaxW, 8 ) ) ) { dScale = double( std::max( _iMaxW, 8 ) ) / dW; }
		_iW = std::max( int( dW * dScale ), 1 );
		_iH = std::max( int( dH * dScale ), 1 );
	}

	/**
	 * Fills a rectangle with the image background.
	 *
	 * \param _hDc The device context.
	 * \param _rRect The rectangle.
	 **/
	void CPeResourcePreview::FillBackground( HDC _hDc, const LSW_RECT &_rRect ) const {
		if ( m_ui32Background == MX_B_LIGHT ) {
			::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( RGB( 0xFF, 0xFF, 0xFF ) ) );
			return;
		}
		if ( m_ui32Background == MX_B_DARK ) {
			::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( RGB( 0x20, 0x22, 0x26 ) ) );
			return;
		}
		const int iCell = std::max( Scale( 8 ), 2 );
		::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( RGB( 0xFF, 0xFF, 0xFF ) ) );
		HBRUSH hDark = lsw::CBase::BrushCache().Brush( RGB( 0xE4, 0xE6, 0xEA ) );
		for ( LONG Y = _rRect.top; Y < _rRect.bottom; Y += iCell ) {
			for ( LONG X = _rRect.left; X < _rRect.right; X += iCell ) {
				if ( (((X - _rRect.left) / iCell) + ((Y - _rRect.top) / iCell)) & 1 ) {
					RECT rCell = { X, Y, std::min<LONG>( X + iCell, _rRect.right ), std::min<LONG>( Y + iCell, _rRect.bottom ) };
					::FillRect( _hDc, &rCell, hDark );
				}
			}
		}
	}

	/**
	 * Gets the menu items shown in the popup of a top-level item.
	 *
	 * \param _sTop The index of the top-level item.
	 * \return Returns the indices of its direct children.
	 **/
	std::vector<size_t> CPeResourcePreview::MenuChildren( size_t _sTop ) const {
		std::vector<size_t> vRet;
		if ( _sTop >= m_mMenu.vItems.size() || !m_mMenu.vItems[_sTop].bPopup ) { return vRet; }
		const uint32_t ui32Level = m_mMenu.vItems[_sTop].ui32Level;
		for ( size_t I = _sTop + 1; I < m_mMenu.vItems.size(); ++I ) {
			if ( m_mMenu.vItems[I].ui32Level <= ui32Level ) { break; }
			if ( m_mMenu.vItems[I].ui32Level == ui32Level + 1 ) { vRet.push_back( I ); }
		}
		return vRet;
	}

	/**
	 * Gets the indices of the top-level menu items.
	 *
	 * \return Returns the indices.
	 **/
	std::vector<size_t> CPeResourcePreview::MenuTops() const {
		std::vector<size_t> vRet;
		for ( size_t I = 0; I < m_mMenu.vItems.size(); ++I ) {
			if ( m_mMenu.vItems[I].ui32Level == 0 ) { vRet.push_back( I ); }
		}
		return vRet;
	}

	/**
	 * Computes the layout of the dialog view.
	 *
	 * \param _iWidth The width of the control.
	 * \param _rFrame Receives the frame of the dialog.
	 * \param _rClient Receives the client area.
	 * \param _dScaleX Receives pixels per horizontal dialog unit.
	 * \param _dScaleY Receives pixels per vertical dialog unit.
	 * \param _iFontH Receives the font height to draw with.
	 **/
	void CPeResourcePreview::LayoutDialog( int _iWidth, LSW_RECT &_rFrame, LSW_RECT &_rClient, double &_dScaleX, double &_dScaleY, int &_iFontH ) const {
		const int iPoint = m_dDialog.bFont && m_dDialog.ui16PointSize && m_dDialog.ui16PointSize < 72 ? m_dDialog.ui16PointSize : 9;
		int iFontH = ::MulDiv( iPoint, Scale( 96 ), 72 );
		double dBaseX = double( iFontH ) * 0.47, dBaseY = double( iFontH ) * 1.25;
		HDC hDc = ::GetDC( NULL );
		if ( hDc ) {
			const bool bFace = m_dDialog.wsFace.size() && m_dDialog.wsFace.size() < 32;
			HFONT hFont = ::CreateFontW( -iFontH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH,
				bFace ? m_dDialog.wsFace.c_str() : NULL );
			if ( hFont ) {
				HGDIOBJ hOld = ::SelectObject( hDc, hFont );
				TEXTMETRICW tmMetrics = {};
				::GetTextMetricsW( hDc, &tmMetrics );
				wchar_t wcAlpha[52];
				for ( int I = 0; I < 26; ++I ) {
					wcAlpha[I] = wchar_t( L'A' + I );
					wcAlpha[26+I] = wchar_t( L'a' + I );
				}
				SIZE sSize = {};
				::GetTextExtentPoint32W( hDc, wcAlpha, 52, &sSize );
				if ( sSize.cx > 0 ) { dBaseX = (double( sSize.cx ) / 26.0 + 1.0) / 2.0; }
				if ( tmMetrics.tmHeight > 0 ) { dBaseY = double( tmMetrics.tmHeight ); }
				::SelectObject( hDc, hOld );
				::DeleteObject( hFont );
			}
			::ReleaseDC( NULL, hDc );
		}
		const double dX = dBaseX / 4.0, dY = dBaseY / 8.0;
		const bool bCaption = (m_dDialog.ui32Style & 0x00C00000) == 0x00C00000;
		const int iBorder = Scale( 1 ) + ((m_dDialog.ui32Style & (0x00400000 | 0x00800000 | 0x00040000)) ? Scale( 3 ) : 0);
		const int iCaption = bCaption ? FontHeight( MX_F_NORMAL ) + Scale( 12 ) : 0;
		const double dCx = std::clamp<double>( m_dDialog.i16Cx, 10, 2000 ), dCy = std::clamp<double>( m_dDialog.i16Cy, 10, 2000 );
		double dScale = 1.0;
		const double dNeedW = dCx * dX + iBorder * 2;
		const double dAvail = double( std::max( _iWidth - Scale( 32 ), Scale( 100 ) ) );
		if ( dNeedW > dAvail ) { dScale = dAvail / dNeedW; }
		_dScaleX = dX * dScale;
		_dScaleY = dY * dScale;
		_iFontH = std::max( int( double( iFontH ) * dScale ), 6 );
		const int iW = int( dCx * _dScaleX ) + iBorder * 2;
		const int iH = int( dCy * _dScaleY ) + iBorder * 2 + iCaption;
		const int iLeft = std::max( (_iWidth - iW) / 2, Scale( 16 ) );
		_rFrame = LSW_RECT( iLeft, Scale( 16 ), iLeft + iW, Scale( 16 ) + iH );
		_rClient = LSW_RECT( _rFrame.left + iBorder, _rFrame.top + iBorder + iCaption, _rFrame.right - iBorder, _rFrame.bottom - iBorder );
	}

	/**
	 * Gets the rectangle of a dialog control.
	 *
	 * \param _sIndex The control.
	 * \param _rClient The client area of the dialog.
	 * \param _dScaleX Pixels per horizontal dialog unit.
	 * \param _dScaleY Pixels per vertical dialog unit.
	 * \return Returns the rectangle.
	 **/
	LSW_RECT CPeResourcePreview::ControlRect( size_t _sIndex, const LSW_RECT &_rClient, double _dScaleX, double _dScaleY ) const {
		const CPeResourceFormats::MX_DIALOG_ITEM & diItem = m_dDialog.vItems[_sIndex];
		const int iX = int( _rClient.left + diItem.i16X * _dScaleX );
		const int iY = int( _rClient.top + diItem.i16Y * _dScaleY );
		int iCy = diItem.i16Cy;
		if ( ControlClass( _sIndex ) == _DEC_WS_858D0AE9_combobox ) { iCy = std::min<int>( iCy, 14 ); }
		return LSW_RECT( iX, iY, iX + std::max( int( diItem.i16Cx * _dScaleX ), 1 ), iY + std::max( int( iCy * _dScaleY ), 1 ) );
	}

	/**
	 * Gets the lower-case class name of a dialog control.
	 *
	 * \param _sIndex The control.
	 * \return Returns the class name.
	 **/
	std::wstring CPeResourcePreview::ControlClass( size_t _sIndex ) const {
		if ( _sIndex >= m_dDialog.vItems.size() ) { return std::wstring(); }
		const CPeResourceFormats::MX_SZ_OR_ORD & sooClass = m_dDialog.vItems[_sIndex].sooClass;
		std::wstring wsClass = sooClass.bOrdinal ? CPeResourceFormats::ClassAtomName( sooClass.ui16Ordinal ) : sooClass.wsText;
		for ( auto & aChar : wsClass ) {
			if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar - L'A' + L'a' ); }
		}
		return wsClass;
	}

	/**
	 * Draws the image views.
	 **/
	void CPeResourcePreview::DrawImages( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rArea = _rClient;
		FillBackground( _hDc, rArea );
		std::vector<LSW_RECT> vTiles, vImages;
		LayoutImages( int( _rClient.Width() ), vTiles, vImages );
		const bool bDark = m_ui32Background == MX_B_DARK;
		for ( size_t I = 0; I < m_vRenditions.size() && I < vTiles.size(); ++I ) {
			const MX_RENDITION & rRend = m_vRenditions[I];
			LSW_RECT rTile = vTiles[I];
			const bool bSel = I == m_sSelected;
			if ( bSel ) { FillRoundRect( _hDc, rTile, Scale( 4 ), Blend( bDark ? RGB( 0x20, 0x22, 0x26 ) : RGB( 0xFF, 0xFF, 0xFF ), cColors.crAccent, 0.18 ), cColors.crAccent, true ); }
			const LSW_RECT & rImg = vImages[I];
			if ( rRend.bMissing ) {
				LSW_HPEN hpPen( PS_DOT, 1, RGB( 0xC4, 0x2B, 0x1C ) );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
				::Rectangle( _hDc, rImg.left, rImg.top, rImg.right, rImg.bottom );
				Text( _hDc, _DEC_WS_6464C2B0__.c_str(), rImg, MX_F_BOLD, RGB( 0xC4, 0x2B, 0x1C ), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			else if ( I < m_vIcons.size() && m_vIcons[I] ) {
				::DrawIconEx( _hDc, rImg.left, rImg.top, m_vIcons[I], int( rImg.Width() ), int( rImg.Height() ), 0, NULL, DI_NORMAL );
				if ( rRend.bCursor && rRend.ui32Width && rRend.ui32Height ) {
					const int iHx = int( rImg.left + double( rRend.ui16HotX ) * double( rImg.Width() ) / double( rRend.ui32Width ) );
					const int iHy = int( rImg.top + double( rRend.ui16HotY ) * double( rImg.Height() ) / double( rRend.ui32Height ) );
					LSW_HPEN hpPen( PS_SOLID, 1, RGB( 0xE0, 0x20, 0x20 ) );
					LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
					const int iArm = Scale( 6 );
					::MoveToEx( _hDc, iHx - iArm, iHy, NULL );
					::LineTo( _hDc, iHx + iArm + 1, iHy );
					::MoveToEx( _hDc, iHx, iHy - iArm, NULL );
					::LineTo( _hDc, iHx, iHy + iArm + 1 );
				}
			}
			else {
				LSW_HPEN hpPen( PS_DOT, 1, cColors.crSubtle );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
				::Rectangle( _hDc, rImg.left, rImg.top, rImg.right, rImg.bottom );
			}
			std::wstring wsLabel = rRend.bMissing ? (_DEC_WS_63E6E3CE_Missing__ + CPeResourceFormats::Dec( rRend.ui16Id )) :
				(CPeResourceFormats::Dec( rRend.ui32Width ) + _DEC_WS_17F1642E_____ + CPeResourceFormats::Dec( rRend.ui32Height ));
			LSW_RECT rLabel( rTile.left, rImg.bottom + Scale( 4 ), rTile.right, rTile.bottom );
			Text( _hDc, wsLabel.c_str(), rLabel, MX_F_SMALL, bDark ? RGB( 0xE8, 0xEA, 0xEE ) : RGB( 0x30, 0x34, 0x3A ), DT_CENTER | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		if ( m_vRenditions.empty() ) {
			Text( _hDc, _DEC_WS_2C552A5F_The_group_has_no_images_.c_str(), rArea, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
	}

	/**
	 * Draws the bitmap view.
	 **/
	void CPeResourcePreview::DrawBitmap( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		FillBackground( _hDc, _rClient );
		if ( !m_spData || !m_diDib.bValid || m_diDib.ui32HeaderSize < 40 ) {
			Text( _hDc, _DEC_WS_211A6A5D_The_bitmap_header_is_not_supported_.c_str(), _rClient, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			return;
		}
		const uint64_t ui64W = uint64_t( m_diDib.i32Width ), ui64H = uint64_t( std::abs( m_diDib.i32Height ) );
		const uint64_t ui64Avail = m_spData->size() - m_diDib.ui32BitsOffset;
		bool bOk = false;
		if ( m_diDib.ui32Compression == 0 || m_diDib.ui32Compression == 3 || m_diDib.ui32Compression == 6 ) {
			const uint64_t ui64Stride = ((ui64W * m_diDib.ui16BitCount + 31) / 32) * 4;
			bOk = m_diDib.ui16BitCount && ui64Stride * ui64H <= ui64Avail;
		}
		else if ( m_diDib.ui32Compression == 1 || m_diDib.ui32Compression == 2 ) { bOk = m_diDib.ui32ImageSize && m_diDib.ui32ImageSize <= ui64Avail && m_diDib.i32Height > 0; }
		if ( !bOk ) {
			Text( _hDc, _DEC_WS_BE946E90_The_pixel_data_is_incomplete_or_uses_an_unsupported_compression_.c_str(), _rClient, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			return;
		}
		int iW, iH;
		DrawnSize( uint32_t( ui64W ), uint32_t( ui64H ), int( _rClient.Width() ) - Scale( 24 ), true, iW, iH );
		const int iX = int( _rClient.left ) + (int( _rClient.Width() ) - iW) / 2;
		const int iY = int( _rClient.top ) + Scale( 12 );
		::SetStretchBltMode( _hDc, COLORONCOLOR );
		::StretchDIBits( _hDc, iX, iY, iW, iH, 0, 0, int( ui64W ), int( ui64H ), m_spData->data() + m_diDib.ui32BitsOffset,
			reinterpret_cast<const BITMAPINFO *>(m_spData->data()), DIB_RGB_COLORS, SRCCOPY );
	}

	/**
	 * Draws the text view.
	 **/
	void CPeResourcePreview::DrawTextView( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		::FillRect( _hDc, &_rClient, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.12 ) ) );
		const int iLineH = LineHeight();
		const int iPad = Scale( 8 );
		LSW_SELECTOBJECT soFont( _hDc, Font( MX_F_MONO ) );
		LSW_SETBKMODE sbmMode( _hDc, TRANSPARENT );
		const COLORREF crKinds[6] = { cColors.crText, RGB( 0x80, 0x80, 0x80 ), RGB( 0x1F, 0x5F, 0xC5 ), RGB( 0xB0, 0x3A, 0x2E ), RGB( 0x6B, 0x2F, 0xA8 ), RGB( 0x2E, 0x8B, 0x4F ) };
		const size_t sFirst = size_t( std::max( m_iScrollY / std::max( iLineH, 1 ), 0 ) );
		for ( size_t I = sFirst; I < m_vLines.size(); ++I ) {
			const int iY = iPad / 2 + int( I ) * iLineH - m_iScrollY;
			if ( iY > _rClient.bottom ) { break; }
			const std::wstring & wsLine = m_vLines[I];
			if ( !m_bXml ) {
				::SetTextColor( _hDc, cColors.crText );
				::TextOutW( _hDc, iPad, iY, wsLine.c_str(), int( wsLine.size() ) );
				continue;
			}
			bool bInComment = I < m_vInComment.size() && m_vInComment[I];
			int iX = iPad;
			for ( auto & aSpan : XmlSpans( wsLine, bInComment ) ) {
				if ( aSpan.sStart + aSpan.sLen > wsLine.size() || !aSpan.sLen ) { continue; }
				::SetTextColor( _hDc, crKinds[aSpan.ui8Kind < 6 ? aSpan.ui8Kind : 0] );
				::TextOutW( _hDc, iX, iY, wsLine.c_str() + aSpan.sStart, int( aSpan.sLen ) );
				SIZE sSize = {};
				::GetTextExtentPoint32W( _hDc, wsLine.c_str() + aSpan.sStart, int( aSpan.sLen ), &sSize );
				iX += sSize.cx;
				if ( iX > _rClient.right ) { break; }
			}
		}
	}

	/**
	 * Draws the hex view.
	 **/
	void CPeResourcePreview::DrawHex( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		::FillRect( _hDc, &_rClient, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.12 ) ) );
		if ( !m_spData || m_spData->empty() ) {
			Text( _hDc, _DEC_WS_F2488DC3_The_resource_has_no_bytes_.c_str(), _rClient, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			return;
		}
		const std::vector<uint8_t> & vData = (*m_spData);
		const int iLineH = LineHeight();
		const int iPad = Scale( 8 );
		LSW_SELECTOBJECT soFont( _hDc, Font( MX_F_MONO ) );
		LSW_SETBKMODE sbmMode( _hDc, TRANSPARENT );
		SIZE sChar = {};
		::GetTextExtentPoint32W( _hDc, _DEC_WS_F4DBDF21_0.c_str(), 1, &sChar );
		const int iCharW = std::max<int>( sChar.cx, 1 );
		const wchar_t wcDigits[17] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F', 0 };
		const int iOffDigits = vData.size() > 0xFFFFFF ? 8 : (vData.size() > 0xFFFF ? 6 : 4);
		const size_t sLines = (vData.size() + 15) / 16;
		const size_t sFirst = size_t( std::max( m_iScrollY / std::max( iLineH, 1 ), 0 ) );
		for ( size_t I = sFirst; I < sLines; ++I ) {
			const int iY = iPad / 2 + int( I ) * iLineH - m_iScrollY;
			if ( iY > _rClient.bottom ) { break; }
			std::wstring wsOff;
			for ( int J = iOffDigits - 1; J >= 0; --J ) { wsOff.push_back( wcDigits[((I * 16) >> (J * 4)) & 0xF] ); }
			::SetTextColor( _hDc, cColors.crSubtle );
			::TextOutW( _hDc, iPad, iY, wsOff.c_str(), int( wsOff.size() ) );
			std::wstring wsHex, wsAscii;
			for ( size_t J = 0; J < 16; ++J ) {
				const size_t sIdx = I * 16 + J;
				if ( J == 8 ) { wsHex.push_back( L' ' ); }
				if ( sIdx < vData.size() ) {
					wsHex.push_back( wcDigits[vData[sIdx]>>4] );
					wsHex.push_back( wcDigits[vData[sIdx]&0xF] );
					wsAscii.push_back( (vData[sIdx] >= 0x20 && vData[sIdx] < 0x7F) ? wchar_t( vData[sIdx] ) : L'.' );
				}
				else {
					wsHex.push_back( L' ' );
					wsHex.push_back( L' ' );
				}
				wsHex.push_back( L' ' );
			}
			::SetTextColor( _hDc, cColors.crText );
			const int iHexX = iPad + (iOffDigits + 2) * iCharW;
			::TextOutW( _hDc, iHexX, iY, wsHex.c_str(), int( wsHex.size() ) );
			::SetTextColor( _hDc, RGB( 0x6B, 0x2F, 0xA8 ) );
			::TextOutW( _hDc, iHexX + int( wsHex.size() + 1 ) * iCharW, iY, wsAscii.c_str(), int( wsAscii.size() ) );
		}
	}

	/**
	 * Draws the menu view.
	 **/
	void CPeResourcePreview::DrawMenu( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		::FillRect( _hDc, &_rClient, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.12 ) ) );
		const std::vector<size_t> vTops = MenuTops();
		if ( vTops.empty() ) {
			Text( _hDc, _DEC_WS_AB60082B_The_menu_has_no_items_.c_str(), _rClient, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			return;
		}
		const int iPad = Scale( 16 );
		const int iBarH = FontHeight( MX_F_NORMAL ) + Scale( 12 );
		const int iItemH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		LSW_RECT rBar( _rClient.left + iPad, _rClient.top + iPad, _rClient.right - iPad, _rClient.top + iPad + iBarH );
		FillRoundRect( _hDc, rBar, Scale( 3 ), RGB( 0xF5, 0xF6, 0xF8 ), cColors.crBorder, true );
		int iX = int( rBar.left ) + Scale( 6 );
		int iSelX = iX;
		for ( size_t I = 0; I < vTops.size(); ++I ) {
			const std::wstring wsText = StripMnemonic( m_mMenu.vItems[vTops[I]].wsText );
			const int iW = TextWidth( _hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 20 );
			LSW_RECT rItem( iX, rBar.top + Scale( 3 ), iX + iW, rBar.bottom - Scale( 3 ) );
			if ( I == m_sSelected ) {
				FillRoundRect( _hDc, rItem, Scale( 3 ), Blend( RGB( 0xFF, 0xFF, 0xFF ), cColors.crAccent, 0.2 ), cColors.crAccent, false );
				iSelX = iX;
			}
			Text( _hDc, wsText.c_str(), rItem, MX_F_NORMAL, (m_mMenu.vItems[vTops[I]].ui32State & 3) ? cColors.crDisabled : cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			iX += iW;
		}
		if ( m_sSelected >= vTops.size() ) { return; }
		auto fPopup = [&]( size_t _sParent, int _iLeft, int _iTop, int &_iRight, size_t &_sOpen, int &_iOpenY ) {
			const std::vector<size_t> vKids = MenuChildren( _sParent );
			int iTextW = Scale( 120 ), iAccelW = 0;
			for ( auto aKid : vKids ) {
				std::wstring wsText = StripMnemonic( m_mMenu.vItems[aKid].wsText );
				const size_t sTab = wsText.find( L'\t' );
				if ( sTab != std::wstring::npos ) {
					iAccelW = std::max( iAccelW, TextWidth( _hDc, wsText.substr( sTab + 1 ).c_str(), MX_F_NORMAL ) );
					wsText.resize( sTab );
				}
				iTextW = std::max( iTextW, TextWidth( _hDc, wsText.c_str(), MX_F_NORMAL ) );
			}
			const int iW = Scale( 28 ) + iTextW + Scale( 24 ) + iAccelW + Scale( 24 );
			LSW_RECT rPop( _iLeft, _iTop, _iLeft + iW, _iTop + int( std::max<size_t>( vKids.size(), 1 ) ) * iItemH + Scale( 8 ) );
			FillRoundRect( _hDc, rPop, Scale( 4 ), RGB( 0xFF, 0xFF, 0xFF ), cColors.crBorder, true );
			_sOpen = SIZE_MAX;
			int iY = int( rPop.top ) + Scale( 4 );
			for ( auto aKid : vKids ) {
				const CPeResourceFormats::MX_MENU_ITEM & miItem = m_mMenu.vItems[aKid];
				LSW_RECT rItem( rPop.left + Scale( 4 ), iY, rPop.right - Scale( 4 ), iY + iItemH );
				if ( miItem.bSeparator ) {
					LSW_RECT rLine( rItem.left + Scale( 8 ), (rItem.top + rItem.bottom) / 2, rItem.right - Scale( 8 ), (rItem.top + rItem.bottom) / 2 + 1 );
					::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
				}
				else {
					const bool bGray = (miItem.ui32State & 3) != 0;
					const COLORREF crText = bGray ? cColors.crDisabled : cColors.crText;
					if ( miItem.ui32State & 8 ) {
						LSW_RECT rCheck( rItem.left, rItem.top, rItem.left + Scale( 24 ), rItem.bottom );
						const wchar_t wcCheck[2] = { wchar_t( 0xE73E ), 0 };
						if ( Font( MX_F_ICON ) ) { Text( _hDc, wcCheck, rCheck, MX_F_ICON, crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE ); }
					}
					std::wstring wsText = StripMnemonic( miItem.wsText ), wsAccel;
					const size_t sTab = wsText.find( L'\t' );
					if ( sTab != std::wstring::npos ) {
						wsAccel = wsText.substr( sTab + 1 );
						wsText.resize( sTab );
					}
					LSW_RECT rText( rItem.left + Scale( 28 ), rItem.top, rItem.right - Scale( 24 ), rItem.bottom );
					Text( _hDc, wsText.c_str(), rText, MX_F_NORMAL, crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
					if ( wsAccel.size() ) { Text( _hDc, wsAccel.c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE ); }
					if ( miItem.bPopup ) {
						const wchar_t wcArrow[2] = { wchar_t( 0xE76C ), 0 };
						LSW_RECT rArrow( rItem.right - Scale( 22 ), rItem.top, rItem.right, rItem.bottom );
						if ( Font( MX_F_ICON ) ) { Text( _hDc, wcArrow, rArrow, MX_F_ICON, crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE ); }
						if ( _sOpen == SIZE_MAX ) {
							_sOpen = aKid;
							_iOpenY = iY;
						}
					}
				}
				iY += iItemH;
			}
			_iRight = int( rPop.right );
		};
		int iRight = 0, iOpenY = 0;
		size_t sOpen = SIZE_MAX;
		fPopup( vTops[m_sSelected], iSelX, int( rBar.bottom ) + Scale( 2 ), iRight, sOpen, iOpenY );
		if ( sOpen != SIZE_MAX ) {
			int iRight2 = 0, iOpenY2 = 0;
			size_t sOpen2 = SIZE_MAX;
			fPopup( sOpen, iRight - Scale( 2 ), iOpenY, iRight2, sOpen2, iOpenY2 );
		}
	}

	/**
	 * Draws the dialog view.
	 **/
	void CPeResourcePreview::DrawDialog( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		::FillRect( _hDc, &_rClient, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.12 ) ) );
		LSW_RECT rFrame, rClient;
		double dX, dY;
		int iFontH;
		LayoutDialog( int( _rClient.Width() ), rFrame, rClient, dX, dY, iFontH );
		const COLORREF crFace = RGB( 0xF0, 0xF0, 0xF0 );
		FillRoundRect( _hDc, rFrame, Scale( 2 ), crFace, RGB( 0x70, 0x74, 0x7A ), true );
		if ( rClient.top > rFrame.top + Scale( 4 ) ) {
			LSW_RECT rCap( rFrame.left + 1, rFrame.top + 1, rFrame.right - 1, rClient.top );
			::FillRect( _hDc, &rCap, lsw::CBase::BrushCache().Brush( RGB( 0xFF, 0xFF, 0xFF ) ) );
			LSW_RECT rTitle( rCap.left + Scale( 8 ), rCap.top, rCap.right - Scale( 30 ), rCap.bottom );
			Text( _hDc, m_dDialog.wsTitle.c_str(), rTitle, MX_F_NORMAL, RGB( 0x10, 0x10, 0x10 ), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			if ( m_dDialog.ui32Style & 0x00080000 ) {
				const wchar_t wcClose[2] = { wchar_t( 0xE8BB ), 0 };
				LSW_RECT rClose( rCap.right - Scale( 28 ), rCap.top, rCap.right, rCap.bottom );
				if ( Font( MX_F_ICON ) ) { Text( _hDc, wcClose, rClose, MX_F_ICON, RGB( 0x30, 0x30, 0x30 ), DT_CENTER | DT_VCENTER | DT_SINGLELINE ); }
			}
		}
		const std::wstring wsFace = m_dDialog.wsFace.size() && m_dDialog.wsFace.size() < 32 ? m_dDialog.wsFace : std::wstring();
		HFONT hFont = ::CreateFontW( -iFontH, 0, 0, 0, m_dDialog.ui16Weight >= 600 ? FW_BOLD : FW_NORMAL, m_dDialog.ui8Italic ? TRUE : FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, wsFace.size() ? wsFace.c_str() : NULL );
		HGDIOBJ hOldFont = hFont ? ::SelectObject( _hDc, hFont ) : NULL;
		LSW_SETBKMODE sbmMode( _hDc, TRANSPARENT );
		HRGN hClip = ::CreateRectRgn( rClient.left, rClient.top, rClient.right, rClient.bottom );
		if ( hClip ) { ::SelectClipRgn( _hDc, hClip ); }
		auto fText = [&]( const std::wstring &_wsText, LSW_RECT _rRect, UINT _uiFormat, COLORREF _crColor ) {
			if ( _wsText.empty() ) { return; }
			::SetTextColor( _hDc, _crColor );
			::DrawTextW( _hDc, _wsText.c_str(), int( _wsText.size() ), &_rRect, _uiFormat );
		};
		auto fBox = [&]( const LSW_RECT &_rRect, COLORREF _crFill, COLORREF _crBorder ) {
			::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( _crBorder ) );
			LSW_RECT rIn = _rRect;
			::InflateRect( &rIn, -1, -1 );
			if ( rIn.right > rIn.left && rIn.bottom > rIn.top ) { ::FillRect( _hDc, &rIn, lsw::CBase::BrushCache().Brush( _crFill ) ); }
		};
		const COLORREF crBorder = RGB( 0x7A, 0x7A, 0x7A ), crText = RGB( 0x10, 0x10, 0x10 ), crGray = RGB( 0x8C, 0x8C, 0x8C );
		for ( size_t I = 0; I < m_dDialog.vItems.size(); ++I ) {
			const CPeResourceFormats::MX_DIALOG_ITEM & diItem = m_dDialog.vItems[I];
			const LSW_RECT rCtl = ControlRect( I, rClient, dX, dY );
			const std::wstring wsClass = ControlClass( I );
			const std::wstring wsText = diItem.sooTitle.bOrdinal ? std::wstring() : StripMnemonic( diItem.sooTitle.wsText );
			const bool bVisible = (diItem.ui32Style & 0x10000000) != 0;
			const bool bDisabled = (diItem.ui32Style & 0x08000000) != 0;
			const COLORREF crItemText = bDisabled ? crGray : crText;
			if ( !bVisible ) {
				LSW_HPEN hpPen( PS_DOT, 1, crGray );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
				::Rectangle( _hDc, rCtl.left, rCtl.top, rCtl.right, rCtl.bottom );
			}
			else if ( wsClass == _DEC_WS_3A06AC3D_button ) {
				const uint32_t ui32Type = diItem.ui32Style & 0xF;
				if ( ui32Type == 7 ) {
					const int iTop = int( rCtl.top ) + iFontH / 2;
					LSW_HPEN hpPen( PS_SOLID, 1, RGB( 0xC8, 0xC8, 0xC8 ) );
					LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
					LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
					::Rectangle( _hDc, rCtl.left, iTop, rCtl.right, rCtl.bottom );
					if ( wsText.size() ) {
						SIZE sSize = {};
						::GetTextExtentPoint32W( _hDc, wsText.c_str(), int( wsText.size() ), &sSize );
						LSW_RECT rLabel( rCtl.left + Scale( 6 ), rCtl.top, std::min<LONG>( rCtl.left + Scale( 10 ) + sSize.cx, rCtl.right - Scale( 2 ) ), rCtl.top + iFontH + Scale( 2 ) );
						::FillRect( _hDc, &rLabel, lsw::CBase::BrushCache().Brush( crFace ) );
						rLabel.left += Scale( 2 );
						fText( wsText, rLabel, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX, crItemText );
					}
				}
				else if ( ui32Type == 2 || ui32Type == 3 || ui32Type == 4 || ui32Type == 5 || ui32Type == 6 || ui32Type == 9 ) {
					const int iBox = std::max( iFontH - Scale( 2 ), 6 );
					const int iMid = int( (rCtl.top + rCtl.bottom) / 2 );
					const bool bLeftText = (diItem.ui32Style & 0x20) != 0;
					LSW_RECT rBox( bLeftText ? rCtl.right - iBox : rCtl.left, iMid - iBox / 2, bLeftText ? rCtl.right : rCtl.left + iBox, iMid - iBox / 2 + iBox );
					if ( ui32Type == 4 || ui32Type == 9 ) {
						LSW_HPEN hpPen( PS_SOLID, 1, crBorder );
						LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
						LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( RGB( 0xFF, 0xFF, 0xFF ) ) );
						::Ellipse( _hDc, rBox.left, rBox.top, rBox.right, rBox.bottom );
					}
					else { fBox( rBox, RGB( 0xFF, 0xFF, 0xFF ), crBorder ); }
					LSW_RECT rLabel( bLeftText ? rCtl.left : rBox.right + Scale( 4 ), rCtl.top, bLeftText ? rBox.left - Scale( 4 ) : rCtl.right, rCtl.bottom );
					fText( wsText, rLabel, (bLeftText ? DT_RIGHT : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crItemText );
				}
				else if ( ui32Type <= 1 ) {
					FillRoundRect( _hDc, rCtl, Scale( 2 ), RGB( 0xFD, 0xFD, 0xFD ), ui32Type == 1 ? cColors.crAccent : RGB( 0xAD, 0xAD, 0xAD ), true );
					fText( wsText, rCtl, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crItemText );
				}
				else {
					LSW_HPEN hpPen( PS_DASH, 1, crGray );
					LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
					LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
					::Rectangle( _hDc, rCtl.left, rCtl.top, rCtl.right, rCtl.bottom );
					fText( wsText, rCtl, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crItemText );
				}
			}
			else if ( wsClass == _DEC_WS_8135DE1A_edit || wsClass.compare( 0, 8, _DEC_WS_122A00CC_richedit ) == 0 ) {
				fBox( rCtl, bDisabled ? crFace : RGB( 0xFF, 0xFF, 0xFF ), crBorder );
				LSW_RECT rIn = rCtl;
				::InflateRect( &rIn, -Scale( 3 ), -1 );
				fText( wsText, rIn, ((diItem.ui32Style & 4) ? DT_WORDBREAK : (DT_SINGLELINE | DT_VCENTER)) | DT_LEFT | DT_NOPREFIX, crItemText );
			}
			else if ( wsClass == _DEC_WS_80C02825_static ) {
				const uint32_t ui32Type = diItem.ui32Style & 0x1F;
				if ( ui32Type == 3 || ui32Type == 0x0E ) {
					LSW_RECT rIcon = rCtl;
					if ( ui32Type == 3 ) {
						const int iSize = std::max( iFontH * 2, 16 );
						rIcon.right = rIcon.left + iSize;
						rIcon.bottom = rIcon.top + iSize;
					}
					LSW_HPEN hpPen( PS_DOT, 1, crGray );
					LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
					LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( RGB( 0xE6, 0xE9, 0xEE ) ) );
					::Rectangle( _hDc, rIcon.left, rIcon.top, rIcon.right, rIcon.bottom );
					const std::wstring wsKind = ui32Type == 3 ? _DEC_WS_39C97F34_Icon_ : _DEC_WS_F9597444_Bitmap_;
					fText( wsKind + CPeResourceFormats::SzOrOrdText( diItem.sooTitle ), rIcon, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crGray );
				}
				else if ( ui32Type >= 4 && ui32Type <= 9 ) {
					const COLORREF crRect = (ui32Type == 4 || ui32Type == 7) ? RGB( 0x10, 0x10, 0x10 ) : ((ui32Type == 5 || ui32Type == 8) ? RGB( 0x80, 0x80, 0x80 ) : RGB( 0xFF, 0xFF, 0xFF ));
					if ( ui32Type <= 6 ) { ::FillRect( _hDc, &rCtl, lsw::CBase::BrushCache().Brush( crRect ) ); }
					else { fBox( rCtl, crFace, crRect ); }
				}
				else if ( ui32Type == 0x10 || ui32Type == 0x11 || ui32Type == 0x12 ) {
					LSW_HPEN hpPen( PS_SOLID, 1, RGB( 0xA0, 0xA0, 0xA0 ) );
					LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
					LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
					if ( ui32Type == 0x10 ) {
						::MoveToEx( _hDc, rCtl.left, rCtl.top, NULL );
						::LineTo( _hDc, rCtl.right, rCtl.top );
					}
					else if ( ui32Type == 0x11 ) {
						::MoveToEx( _hDc, rCtl.left, rCtl.top, NULL );
						::LineTo( _hDc, rCtl.left, rCtl.bottom );
					}
					else { ::Rectangle( _hDc, rCtl.left, rCtl.top, rCtl.right, rCtl.bottom ); }
				}
				else {
					UINT uiAlign = DT_LEFT;
					if ( ui32Type == 1 ) { uiAlign = DT_CENTER; }
					else if ( ui32Type == 2 ) { uiAlign = DT_RIGHT; }
					const bool bNoWrap = ui32Type == 0x0B || ui32Type == 0x0C;
					fText( wsText, rCtl, uiAlign | (bNoWrap ? DT_SINGLELINE : DT_WORDBREAK) | DT_NOPREFIX, crItemText );
				}
			}
			else if ( wsClass == _DEC_WS_53469B81_listbox || wsClass == _DEC_WS_FF29DEA1_syslistview32 || wsClass == _DEC_WS_9EB86CC7_systreeview32 ) {
				fBox( rCtl, RGB( 0xFF, 0xFF, 0xFF ), crBorder );
				LSW_RECT rIn = rCtl;
				::InflateRect( &rIn, -Scale( 3 ), -Scale( 2 ) );
				fText( diItem.sooClass.bOrdinal ? std::wstring() : diItem.sooClass.wsText, rIn, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crGray );
			}
			else if ( wsClass == _DEC_WS_858D0AE9_combobox ) {
				fBox( rCtl, RGB( 0xFF, 0xFF, 0xFF ), crBorder );
				const int iArrowW = std::min<int>( int( rCtl.Height() ), int( rCtl.Width() ) / 2 );
				LSW_RECT rArrow( rCtl.right - iArrowW, rCtl.top, rCtl.right, rCtl.bottom );
				const wchar_t wcArrow[2] = { wchar_t( 0xE70D ), 0 };
				if ( Font( MX_F_ICON ) ) { Text( _hDc, wcArrow, rArrow, MX_F_ICON, RGB( 0x40, 0x40, 0x40 ), DT_CENTER | DT_VCENTER | DT_SINGLELINE ); }
				LSW_RECT rIn( rCtl.left + Scale( 3 ), rCtl.top, rArrow.left, rCtl.bottom );
				fText( wsText, rIn, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, crItemText );
			}
			else if ( wsClass == _DEC_WS_579AB724_scrollbar ) { fBox( rCtl, RGB( 0xE8, 0xE8, 0xE8 ), RGB( 0xC0, 0xC0, 0xC0 ) ); }
			else if ( wsClass == _DEC_WS_B93E1F46_msctls_progress32 ) {
				fBox( rCtl, RGB( 0xE6, 0xE6, 0xE6 ), RGB( 0xBC, 0xBC, 0xBC ) );
				LSW_RECT rFill( rCtl.left + 1, rCtl.top + 1, rCtl.left + 1 + (rCtl.Width() - 2) * 2 / 5, rCtl.bottom - 1 );
				if ( rFill.right > rFill.left ) { ::FillRect( _hDc, &rFill, lsw::CBase::BrushCache().Brush( RGB( 0x06, 0xB0, 0x25 ) ) ); }
			}
			else {
				LSW_HPEN hpPen( PS_DASH, 1, RGB( 0x5B, 0x4B, 0xC4 ) );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, lsw::CBase::BrushCache().Brush( RGB( 0xF4, 0xF2, 0xFC ) ) );
				::Rectangle( _hDc, rCtl.left, rCtl.top, rCtl.right, rCtl.bottom );
				LSW_RECT rIn = rCtl;
				::InflateRect( &rIn, -Scale( 2 ), -1 );
				fText( wsText.size() ? wsText : CPeResourceFormats::SzOrOrdText( diItem.sooClass ), rIn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, RGB( 0x5B, 0x4B, 0xC4 ) );
			}
			if ( I == m_sSelected ) {
				LSW_RECT rSel = rCtl;
				::InflateRect( &rSel, Scale( 2 ), Scale( 2 ) );
				LSW_HPEN hpPen( PS_SOLID, std::max( Scale( 2 ), 1 ), cColors.crAccent );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
				::Rectangle( _hDc, rSel.left, rSel.top, rSel.right, rSel.bottom );
			}
		}
		::SelectClipRgn( _hDc, NULL );
		if ( hClip ) { ::DeleteObject( hClip ); }
		if ( hOldFont ) { ::SelectObject( _hDc, hOldFont ); }
		if ( hFont ) { ::DeleteObject( hFont ); }
		if ( m_dDialog.vItems.size() < m_dDialog.ui32DeclaredItems ) {
			LSW_RECT rNote( _rClient.left + Scale( 8 ), rFrame.bottom + Scale( 2 ), _rClient.right - Scale( 8 ), _rClient.bottom );
			Text( _hDc, (_DEC_WS_43266886_Only_ + CPeResourceFormats::Dec( m_dDialog.vItems.size() ) + _DEC_WS_CA3410D6__of_ + CPeResourceFormats::Dec( m_dDialog.ui32DeclaredItems ) + _DEC_WS_34B6AEDA__controls_could_be_read_).c_str(),
				rNote, MX_F_SMALL, RGB( 0xC4, 0x2B, 0x1C ), DT_CENTER | DT_TOP | DT_SINGLELINE );
		}
	}

	/**
	 * Splits a line of XML into highlighted spans.
	 *
	 * \param _wsLine The line.
	 * \param _bInComment True if the line starts inside a comment; receives the state at its end.
	 * \return Returns the spans.
	 **/
	std::vector<CPeResourcePreview::MX_SPAN> CPeResourcePreview::XmlSpans( const std::wstring &_wsLine, bool &_bInComment ) {
		std::vector<MX_SPAN> vSpans;
		size_t I = 0;
		const size_t sLen = _wsLine.size();
		auto fAdd = [&]( size_t _sStart, size_t _sEnd, uint8_t _ui8Kind ) {
			if ( _sEnd > _sStart ) { vSpans.push_back( { _sStart, _sEnd - _sStart, _ui8Kind } ); }
		};
		while ( I < sLen ) {
			if ( _bInComment ) {
				const size_t sEnd = _wsLine.find( _DEC_WS_2E9F4BE5____, I );
				if ( sEnd == std::wstring::npos ) {
					fAdd( I, sLen, 5 );
					return vSpans;
				}
				fAdd( I, sEnd + 3, 5 );
				I = sEnd + 3;
				_bInComment = false;
				continue;
			}
			if ( _wsLine.compare( I, 4, _DEC_WS_C7C3B248_____ ) == 0 ) {
				_bInComment = true;
				continue;
			}
			if ( _wsLine[I] == L'<' ) {
				size_t J = I + 1;
				if ( J < sLen && (_wsLine[J] == L'/' || _wsLine[J] == L'?' || _wsLine[J] == L'!') ) { ++J; }
				fAdd( I, J, 1 );
				const size_t sName = J;
				while ( J < sLen && _wsLine[J] != L' ' && _wsLine[J] != L'>' && _wsLine[J] != L'/' && _wsLine[J] != L'?' && _wsLine[J] != L'\t' ) { ++J; }
				fAdd( sName, J, 2 );
				while ( J < sLen && _wsLine[J] != L'>' ) {
					if ( _wsLine[J] == L'"' || _wsLine[J] == L'\'' ) {
						const wchar_t wcQuote = _wsLine[J];
						const size_t sClose = _wsLine.find( wcQuote, J + 1 );
						const size_t sEnd = sClose == std::wstring::npos ? sLen : sClose + 1;
						fAdd( J, sEnd, 4 );
						J = sEnd;
						continue;
					}
					const size_t sAttr = J;
					while ( J < sLen && _wsLine[J] != L'=' && _wsLine[J] != L'>' && _wsLine[J] != L'"' && _wsLine[J] != L'\'' ) { ++J; }
					fAdd( sAttr, J, 3 );
					if ( J < sLen && _wsLine[J] == L'=' ) {
						fAdd( J, J + 1, 1 );
						++J;
					}
				}
				if ( J < sLen ) {
					fAdd( J, J + 1, 1 );
					++J;
				}
				I = J;
				continue;
			}
			const size_t sNext = _wsLine.find( L'<', I );
			const size_t sEnd = sNext == std::wstring::npos ? sLen : sNext;
			fAdd( I, sEnd, 0 );
			I = sEnd;
		}
		return vSpans;
	}

	/**
	 * Removes the mnemonic ampersands from menu or control text.
	 *
	 * \param _wsText The text.
	 * \return Returns the text without single ampersands ("&&" becomes "&").
	 **/
	std::wstring CPeResourcePreview::StripMnemonic( const std::wstring &_wsText ) {
		std::wstring wsOut;
		for ( size_t I = 0; I < _wsText.size(); ++I ) {
			if ( _wsText[I] == L'&' ) {
				if ( I + 1 < _wsText.size() && _wsText[I+1] == L'&' ) {
					wsOut.push_back( L'&' );
					++I;
				}
				continue;
			}
			wsOut.push_back( _wsText[I] );
		}
		return wsOut;
	}

	/**
	 * Gets the height of a line of the text and hex views.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeResourcePreview::LineHeight() {
		return FontHeight( MX_F_MONO ) + Scale( 3 );
	}

	/**
	 * Draws the control.
	 **/
	void CPeResourcePreview::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		switch ( m_ui32Mode ) {
			case MX_M_IMAGES : { DrawImages( _hDc, _rClient ); break; }
			case MX_M_BITMAP : { DrawBitmap( _hDc, _rClient ); break; }
			case MX_M_TEXT : { DrawTextView( _hDc, _rClient ); break; }
			case MX_M_HEX : { DrawHex( _hDc, _rClient ); break; }
			case MX_M_MENU : { DrawMenu( _hDc, _rClient ); break; }
			case MX_M_DIALOG : { DrawDialog( _hDc, _rClient ); break; }
			default : {
				const MX_COLORS & cColors = Colors();
				::FillRect( _hDc, &_rClient, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.12 ) ) );
				LSW_RECT rText = _rClient;
				::InflateRect( &rText, -Scale( 12 ), -Scale( 8 ) );
				Text( _hDc, m_wsMessage.c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_WORDBREAK );
			}
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeResourcePreview::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		SetContentHeight( m_iContentH );
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeResourcePreview::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const POINT pPt = { _pCursorPos.x, _pCursorPos.y };
		size_t sHit = SIZE_MAX;
		if ( m_ui32Mode == MX_M_IMAGES ) {
			std::vector<LSW_RECT> vTiles, vImages;
			LayoutImages( int( ClientRect().Width() ), vTiles, vImages );
			for ( size_t I = 0; I < vTiles.size(); ++I ) {
				if ( ::PtInRect( &vTiles[I], pPt ) ) { sHit = I; }
			}
		}
		else if ( m_ui32Mode == MX_M_MENU ) {
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				const std::vector<size_t> vTops = MenuTops();
				const int iPad = Scale( 16 );
				const int iBarH = FontHeight( MX_F_NORMAL ) + Scale( 12 );
				int iX = iPad + Scale( 6 );
				if ( pPt.y >= iPad && pPt.y < iPad + iBarH ) {
					for ( size_t I = 0; I < vTops.size(); ++I ) {
						const int iW = TextWidth( hDc, StripMnemonic( m_mMenu.vItems[vTops[I]].wsText ).c_str(), MX_F_NORMAL ) + Scale( 20 );
						if ( pPt.x >= iX && pPt.x < iX + iW ) { sHit = I; }
						iX += iW;
					}
				}
				::ReleaseDC( Wnd(), hDc );
			}
		}
		else if ( m_ui32Mode == MX_M_DIALOG ) {
			LSW_RECT rFrame, rClient;
			double dX, dY;
			int iFontH;
			LayoutDialog( int( ClientRect().Width() ), rFrame, rClient, dX, dY, iFontH );
			for ( size_t I = m_dDialog.vItems.size(); I-- > 0; ) {
				const LSW_RECT rCtl = ControlRect( I, rClient, dX, dY );
				if ( ::PtInRect( &rCtl, pPt ) ) {
					if ( ControlClass( I ) == _DEC_WS_3A06AC3D_button && (m_dDialog.vItems[I].ui32Style & 0xF) == 7 && sHit == SIZE_MAX ) {
						sHit = I;
						continue;
					}
					sHit = I;
					break;
				}
			}
		}
		if ( sHit != SIZE_MAX ) {
			m_sSelected = sHit;
			::InvalidateRect( Wnd(), NULL, FALSE );
			if ( m_fOnSelect ) { m_fOnSelect( sHit ); }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeResourcePreview::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( !ScrollsInside() ) { return LSW_H_CONTINUE; }
		const int iPage = std::max( int( ClientRect().Height() ) - LineHeight(), LineHeight() );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - LineHeight() ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + LineHeight() ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
