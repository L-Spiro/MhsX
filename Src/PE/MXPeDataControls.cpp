#include "MXPeDataControls.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <climits>

namespace mx {

	// == CPeImageMap.
	/**
	 * Sets the content.
	 *
	 * \param _swsTitle The title at the top left.
	 * \param _vRows The bars.
	 * \param _vLegend The legend shown under the bars.
	 * \param _swsHint The text shown at the top right while nothing is hovered.
	 **/
	void CPeImageMap::SetContent( const CSecureWString &_swsTitle, const std::vector<MX_ROW> &_vRows,
		const std::vector<MX_LEGEND> &_vLegend, const CSecureWString &_swsHint ) {
		m_swsTitle = _swsTitle;
		m_vRows = _vRows;
		m_vLegend = _vLegend;
		m_swsHint = _swsHint;
		m_sHotRow = m_sHotSeg = SIZE_MAX;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Highlights the parts with a given ID.
	 *
	 * \param _ui32Id The ID, or 0xFFFFFFFF to highlight nothing.
	 **/
	void CPeImageMap::SetSelectedId( uint32_t _ui32Id ) {
		if ( _ui32Id == m_ui32Selected ) { return; }
		m_ui32Selected = _ui32Id;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height the control needs at a given width.
	 *
	 * \param _iWidth The width of the control in pixels.
	 * \return Returns the height in pixels.
	 **/
	int CPeImageMap::PreferredHeight( int _iWidth ) const {
		const int iRows = int( m_vRows.size() );
		int iH = BarsTop() + iRows * BarHeight() + std::max( iRows - 1, 0 ) * BarGap();
		if ( m_vLegend.size() ) {
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				const int iPad = Scale( 14 );
				int iBottom = iH + Scale( 12 );
				LegendRects( hDc, iPad + LabelWidth( hDc ), std::max( _iWidth - iPad, iPad + 1 ), iH + Scale( 12 ), iBottom );
				::ReleaseDC( Wnd(), hDc );
				iH = iBottom;
			}
			else { iH += Scale( 12 ) + FontHeight( MX_F_SMALL ); }
		}
		return iH + Scale( 14 );
	}

	/**
	 * Computes the position of each legend entry.
	 *
	 * \param _hDc A device context used to measure the text.
	 * \param _iLeft The left edge of the legend.
	 * \param _iRight The right edge of the legend.
	 * \param _iTop The top of the first line of the legend.
	 * \param _iBottom Receives the bottom of the last line of the legend.
	 * \return Returns the rectangle of each entry (swatch and text).
	 **/
	std::vector<LSW_RECT> CPeImageMap::LegendRects( HDC _hDc, int _iLeft, int _iRight, int _iTop, int &_iBottom ) const {
		std::vector<LSW_RECT> vRects;
		const int iSwatch = Scale( 10 );
		const int iH = FontHeight( MX_F_SMALL );
		const int iLineH = iH + Scale( 6 );
		int iX = _iLeft, iY = _iTop;
		for ( auto & aEntry : m_vLegend ) {
			const int iW = iSwatch + Scale( 6 ) + TextWidth( _hDc, aEntry.swsText.c_str(), MX_F_SMALL ) + Scale( 2 );
			if ( iX > _iLeft && iX + iW > _iRight ) {
				iX = _iLeft;
				iY += iLineH;
			}
			vRects.push_back( LSW_RECT( iX, iY, iX + iW, iY + iH ) );
			iX += iW + Scale( 16 );
		}
		_iBottom = vRects.size() ? iY + iH : _iTop;
		return vRects;
	}

	/**
	 * Fills a rectangle with a color and, optionally, diagonal stripes.
	 *
	 * \param _hDc The device context.
	 * \param _rRect The rectangle.
	 * \param _crColor The color.
	 * \param _bHatched If true, stripes are drawn over the color.
	 **/
	void CPeImageMap::FillPart( HDC _hDc, const LSW_RECT &_rRect, COLORREF _crColor, bool _bHatched ) {
		if ( _bHatched ) {
			::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( Blend( _crColor, RGB( 0xFF, 0xFF, 0xFF ), 0.55 ) ) );
			HBRUSH hbHatch = ::CreateHatchBrush( HS_BDIAGONAL, _crColor );
			if ( hbHatch ) {
				const int iOldMode = ::SetBkMode( _hDc, TRANSPARENT );
				::FillRect( _hDc, &_rRect, hbHatch );
				::SetBkMode( _hDc, iOldMode );
				::DeleteObject( hbHatch );
			}
		}
		else { ::FillRect( _hDc, &_rRect, lsw::CBase::BrushCache().Brush( _crColor ) ); }
	}

	/**
	 * Gets the width of the label column.
	 *
	 * \param _hDc A device context used to measure the labels.
	 * \return Returns the width in pixels.
	 **/
	int CPeImageMap::LabelWidth( HDC _hDc ) const {
		int iW = 0;
		for ( auto & aRow : m_vRows ) { iW = std::max( iW, TextWidth( _hDc, aRow.swsLabel.c_str(), MX_F_SMALL ) ); }
		return iW ? iW + Scale( 12 ) : 0;
	}

	/**
	 * Gets the rectangle of a bar.
	 *
	 * \param _sRow The bar.
	 * \param _rClient The client rectangle.
	 * \param _iLabelW The width of the label column.
	 * \return Returns the rectangle of the bar.
	 **/
	LSW_RECT CPeImageMap::BarRect( size_t _sRow, const LSW_RECT &_rClient, int _iLabelW ) const {
		const int iPad = Scale( 14 );
		const int iTop = BarsTop() + int( _sRow ) * (BarHeight() + BarGap());
		return LSW_RECT( _rClient.left + iPad + _iLabelW, iTop, std::max<LONG>( _rClient.right - iPad, _rClient.left + iPad + _iLabelW + 1 ), iTop + BarHeight() );
	}

	/**
	 * Gets the horizontal extent of a part.
	 *
	 * \param _sRow The bar.
	 * \param _sSeg The part.
	 * \param _rBar The rectangle of the bar.
	 * \param _iLeft Receives the left edge.
	 * \param _iRight Receives the right edge.
	 * \return Returns false if the part does not exist.
	 **/
	bool CPeImageMap::SegmentSpan( size_t _sRow, size_t _sSeg, const LSW_RECT &_rBar, int &_iLeft, int &_iRight ) const {
		_iLeft = _iRight = int( _rBar.left );
		if ( _sRow >= m_vRows.size() ) { return false; }
		const MX_ROW & rRow = m_vRows[_sRow];
		if ( _sSeg >= rRow.vSegments.size() || !rRow.ui64Total ) { return false; }
		const double dW = double( _rBar.Width() );
		const uint64_t ui64Start = std::min( rRow.vSegments[_sSeg].ui64Start, rRow.ui64Total );
		const uint64_t ui64End = std::min( ui64Start + std::min( rRow.vSegments[_sSeg].ui64Size, rRow.ui64Total ), rRow.ui64Total );
		_iLeft = int( _rBar.left ) + int( dW * double( ui64Start ) / double( rRow.ui64Total ) );
		_iRight = int( _rBar.left ) + int( dW * double( ui64End ) / double( rRow.ui64Total ) );
		if ( _iRight - _iLeft < Scale( 3 ) ) {
			_iRight = std::min<int>( _iLeft + Scale( 3 ), int( _rBar.right ) );
			_iLeft = std::max<int>( _iRight - Scale( 3 ), int( _rBar.left ) );
		}
		return true;
	}

	/**
	 * Finds the part at a point.
	 *
	 * \param _iX The horizontal position in client coordinates.
	 * \param _iY The vertical position in client coordinates.
	 * \param _sRow Receives the bar, or SIZE_MAX.
	 * \param _sSeg Receives the part, or SIZE_MAX.
	 * \return Returns true if a part is at the point.
	 **/
	bool CPeImageMap::HitTest( int _iX, int _iY, size_t &_sRow, size_t &_sSeg ) const {
		_sRow = _sSeg = SIZE_MAX;
		HDC hDc = ::GetDC( Wnd() );
		const int iLabelW = hDc ? LabelWidth( hDc ) : Scale( 64 );
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		const LSW_RECT rClient = ClientRect();
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			const LSW_RECT rBar = BarRect( I, rClient, iLabelW );
			if ( _iY < rBar.top || _iY >= rBar.bottom || _iX < rBar.left || _iX >= rBar.right ) { continue; }
			size_t sBest = SIZE_MAX;
			for ( size_t J = 0; J < m_vRows[I].vSegments.size(); ++J ) {
				int iL, iR;
				if ( SegmentSpan( I, J, rBar, iL, iR ) && _iX >= iL && _iX < iR ) { sBest = J; }
			}
			if ( sBest != SIZE_MAX ) {
				_sRow = I;
				_sSeg = sBest;
				return true;
			}
			return false;
		}
		return false;
	}

	/**
	 * Gets the top of the first bar.
	 *
	 * \return Returns the top of the first bar in client coordinates.
	 **/
	int CPeImageMap::BarsTop() {
		return Scale( 12 ) + FontHeight( MX_F_BOLD ) + Scale( 10 );
	}

	/**
	 * Draws the control.
	 **/
	void CPeImageMap::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iPad = Scale( 14 );
		const int iLabelW = LabelWidth( _hDc );

		const int iTitleW = TextWidth( _hDc, m_swsTitle.c_str(), MX_F_BOLD );
		LSW_RECT rTitle( _rClient.left + iPad, Scale( 12 ), _rClient.right - iPad, Scale( 12 ) + FontHeight( MX_F_BOLD ) );
		Text( _hDc, m_swsTitle.c_str(), rTitle, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		LSW_RECT rInfo( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
		const bool bHot = m_sHotRow < m_vRows.size() && m_sHotSeg < m_vRows[m_sHotRow].vSegments.size();
		const uint32_t ui32HotId = bHot ? m_vRows[m_sHotRow].vSegments[m_sHotSeg].ui32Id : 0xFFFFFFFF;
		if ( bHot ) {
			Text( _hDc, m_vRows[m_sHotRow].vSegments[m_sHotSeg].swsDetails.c_str(), rInfo, MX_F_SMALL, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		else {
			Text( _hDc, m_swsHint.c_str(), rInfo, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}

		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			const MX_ROW & rRow = m_vRows[I];
			const LSW_RECT rBar = BarRect( I, _rClient, iLabelW );
			LSW_RECT rLabel( _rClient.left + iPad, rBar.top, rBar.left - Scale( 4 ), rBar.bottom );
			Text( _hDc, rRow.swsLabel.c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			FillRoundRect( _hDc, rBar, Scale( 4 ), cColors.crPanel, cColors.crBorder, true );
			for ( size_t J = 0; J < rRow.vSegments.size(); ++J ) {
				const MX_SEGMENT & sSeg = rRow.vSegments[J];
				int iL, iR;
				if ( !SegmentSpan( I, J, rBar, iL, iR ) ) { continue; }
				LSW_RECT rSeg( iL, rBar.top + 1, iR, rBar.bottom - 1 );
				if ( rSeg.Width() <= 0 ) { continue; }
				const bool bThisHot = (I == m_sHotRow && J == m_sHotSeg) || (ui32HotId != 0xFFFFFFFF && sSeg.ui32Id == ui32HotId);
				const COLORREF crSeg = bThisHot ? Blend( sSeg.crColor, RGB( 0xFF, 0xFF, 0xFF ), 0.25 ) : sSeg.crColor;
				FillPart( _hDc, rSeg, crSeg, sSeg.bHatched );
				if ( rSeg.Width() > Scale( 3 ) ) {
					LSW_RECT rDiv( rSeg.right - 1, rSeg.top, rSeg.right, rSeg.bottom );
					::FillRect( _hDc, &rDiv, lsw::CBase::BrushCache().Brush( cColors.crBack ) );
				}
				const int iTextW = TextWidth( _hDc, sSeg.swsLabel.c_str(), MX_F_SMALL );
				if ( iTextW && iTextW + Scale( 8 ) <= rSeg.Width() && !sSeg.bHatched ) {
					const double dLum = 0.299 * GetRValue( crSeg ) + 0.587 * GetGValue( crSeg ) + 0.114 * GetBValue( crSeg );
					Text( _hDc, sSeg.swsLabel.c_str(), rSeg, MX_F_SMALL, dLum < 150.0 ? RGB( 0xFF, 0xFF, 0xFF ) : RGB( 0x1A, 0x1A, 0x1A ), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
				}
			}
			auto fOutline = [&]( int _iL, int _iR, COLORREF _crColor ) {
				LSW_HPEN hpPen( PS_SOLID, std::max( Scale( 2 ), 1 ), _crColor );
				LSW_SELECTOBJECT soPen( _hDc, hpPen.hPen );
				LSW_SELECTOBJECT soBrush( _hDc, ::GetStockObject( NULL_BRUSH ) );
				::Rectangle( _hDc, _iL, rBar.top, std::max( _iR, _iL + 2 ), rBar.bottom );
			};
			auto fOutlineId = [&]( uint32_t _ui32Id, COLORREF _crColor ) {
				int iMinL = INT_MAX, iMaxR = INT_MIN;
				for ( size_t J = 0; J < rRow.vSegments.size(); ++J ) {
					int iL, iR;
					if ( rRow.vSegments[J].ui32Id != _ui32Id || !SegmentSpan( I, J, rBar, iL, iR ) ) { continue; }
					iMinL = std::min( iMinL, iL );
					iMaxR = std::max( iMaxR, iR );
				}
				if ( iMinL < iMaxR ) { fOutline( iMinL, iMaxR, _crColor ); }
			};
			if ( ui32HotId != 0xFFFFFFFF && ui32HotId != m_ui32Selected ) { fOutlineId( ui32HotId, cColors.crSubtle ); }
			else if ( ui32HotId == 0xFFFFFFFF && I == m_sHotRow && m_sHotSeg < rRow.vSegments.size() ) {
				int iL, iR;
				if ( SegmentSpan( I, m_sHotSeg, rBar, iL, iR ) ) { fOutline( iL, iR, cColors.crSubtle ); }
			}
			if ( m_ui32Selected != 0xFFFFFFFF ) { fOutlineId( m_ui32Selected, cColors.crText ); }
		}

		if ( m_vLegend.size() ) {
			const int iY = BarsTop() + int( m_vRows.size() ) * BarHeight() + std::max( int( m_vRows.size() ) - 1, 0 ) * BarGap() + Scale( 12 );
			int iBottom = iY;
			const std::vector<LSW_RECT> vRects = LegendRects( _hDc, _rClient.left + iPad + iLabelW, std::max<int>( _rClient.right - iPad, _rClient.left + iPad + iLabelW + 1 ), iY, iBottom );
			const int iSwatch = Scale( 10 );
			for ( size_t I = 0; I < m_vLegend.size() && I < vRects.size(); ++I ) {
				const LSW_RECT & rEntry = vRects[I];
				LSW_RECT rSwatch( rEntry.left, rEntry.top + (rEntry.Height() - iSwatch) / 2, rEntry.left + iSwatch, rEntry.top + (rEntry.Height() - iSwatch) / 2 + iSwatch );
				FillPart( _hDc, rSwatch, m_vLegend[I].crColor, m_vLegend[I].bHatched );
				LSW_RECT rText( rSwatch.right + Scale( 6 ), rEntry.top, rEntry.right, rEntry.bottom );
				Text( _hDc, m_vLegend[I].swsText.c_str(), rText, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeImageMap::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		size_t sRow, sSeg;
		HitTest( _pCursorPos.x, _pCursorPos.y, sRow, sSeg );
		if ( sRow != m_sHotRow || sSeg != m_sHotSeg ) {
			m_sHotRow = sRow;
			m_sHotSeg = sSeg;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeImageMap::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHotRow != SIZE_MAX ) {
			m_sHotRow = m_sHotSeg = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeImageMap::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		size_t sRow, sSeg;
		if ( HitTest( _pCursorPos.x, _pCursorPos.y, sRow, sSeg ) ) {
			const uint32_t ui32Id = m_vRows[sRow].vSegments[sSeg].ui32Id;
			if ( ui32Id != 0xFFFFFFFF && m_fOnSelect ) { m_fOnSelect( ui32Id ); }
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_SETCURSOR.
	 **/
	CWidget::LSW_HANDLED CPeImageMap::SetCursor( CWidget * /*_pwControl*/, WORD _wHitTest, WORD /*_wIdent*/ ) {
		if ( _wHitTest == HTCLIENT && m_sHotRow < m_vRows.size() && m_sHotSeg < m_vRows[m_sHotRow].vSegments.size() &&
			m_vRows[m_sHotRow].vSegments[m_sHotSeg].ui32Id != 0xFFFFFFFF ) {
			::SetCursor( ::LoadCursorW( NULL, IDC_HAND ) );
			return LSW_H_HANDLED;
		}
		return LSW_H_CONTINUE;
	}


	// == CPeTable.
	/**
	 * Sets the columns.  The rows are removed.
	 *
	 * \param _vColumns The columns.
	 **/
	void CPeTable::SetColumns( const std::vector<MX_COLUMN> &_vColumns ) {
		m_vColumns = _vColumns;
		m_vRows.clear();
		m_sSel = m_sHot = SIZE_MAX;
		m_sSortCol = SIZE_MAX;
		m_bSortDesc = false;
		UpdateContent();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Sets the rows.  The selection is kept if its row is still present.
	 *
	 * \param _vRows The rows.
	 **/
	void CPeTable::SetRows( const std::vector<MX_ROW> &_vRows ) {
		const uint32_t ui32Sel = SelectedId();
		m_vRows = _vRows;
		m_sSel = m_sHot = m_sAnchor = SIZE_MAX;
		if ( m_sMarked.size() ) {
			std::set<uint32_t> sKeep;
			for ( auto & aRow : m_vRows ) {
				if ( m_sMarked.count( aRow.ui32Id ) ) { sKeep.insert( aRow.ui32Id ); }
			}
			m_sMarked.swap( sKeep );
		}
		Sort();
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			if ( ui32Sel != 0xFFFFFFFF && m_vRows[I].ui32Id == ui32Sel ) {
				m_sSel = I;
				break;
			}
		}
		UpdateContent();
		if ( m_sSel != SIZE_MAX ) { EnsureVisible( m_sSel ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Selects the row with a given ID.
	 *
	 * \param _ui32Id The ID of the row, or 0xFFFFFFFF to select nothing.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeTable::SetSelectedId( uint32_t _ui32Id, bool _bNotify ) {
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			if ( m_vRows[I].ui32Id == _ui32Id ) {
				Select( I, _bNotify );
				return;
			}
		}
		if ( m_sSel != SIZE_MAX ) {
			m_sSel = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
	}

	/**
	 * Gets the ID of the selected row.
	 *
	 * \return Returns the ID of the selected row, or 0xFFFFFFFF if nothing is selected.
	 **/
	uint32_t CPeTable::SelectedId() const {
		return m_sSel < m_vRows.size() ? m_vRows[m_sSel].ui32Id : 0xFFFFFFFF;
	}

	/**
	 * Sets the sort column and direction and re-sorts the rows.
	 *
	 * \param _sColumn The column, or SIZE_MAX to keep the rows in ID order.
	 * \param _bDescending If true, the rows are sorted in descending order.
	 **/
	void CPeTable::SetSort( size_t _sColumn, bool _bDescending ) {
		m_sSortCol = _sColumn < m_vColumns.size() ? _sColumn : SIZE_MAX;
		m_bSortDesc = _bDescending;
		const uint32_t ui32Sel = SelectedId();
		Sort();
		m_sSel = SIZE_MAX;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			if ( ui32Sel != 0xFFFFFFFF && m_vRows[I].ui32Id == ui32Sel ) {
				m_sSel = I;
				break;
			}
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Makes the table a tree: the first column is indented by depth and shows expanders, and sorting is disabled.
	 *
	 * \param _bTree If true, the rows are drawn as a tree.
	 **/
	void CPeTable::SetTree( bool _bTree ) {
		m_bTree = _bTree;
		if ( _bTree ) {
			m_bSortable = false;
			m_sSortCol = SIZE_MAX;
			m_bSortDesc = false;
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed to show a number of rows.
	 *
	 * \param _sRows The number of rows.
	 * \return Returns the height in pixels.
	 **/
	int CPeTable::HeightForRows( size_t _sRows ) {
		return HeaderHeight() + int( std::max<size_t>( std::min<size_t>( _sRows, 4096 ), 1 ) ) * RowHeight() + 1;
	}

	/**
	 * Gets the table as tab-separated text (the header and every row).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeTable::ToText() const {
		CSecureWString swsText;
		for ( size_t I = 0; I < m_vColumns.size(); ++I ) {
			if ( I ) { swsText.push_back( L'\t' ); }
			swsText += m_vColumns[I].swsTitle;
		}
		swsText.push_back( L'\r' );
		swsText.push_back( L'\n' );
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			swsText += RowText( I );
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
		}
		return swsText;
	}

	/**
	 * Gets the height of a row.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeTable::RowHeight() {
		return std::max( FontHeight( MX_F_NORMAL ), FontHeight( MX_F_MONO ) ) + Scale( 10 );
	}

	/**
	 * Gets the height of the header.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeTable::HeaderHeight() {
		return FontHeight( MX_F_SMALL ) + Scale( 12 );
	}

	/**
	 * Gets the edges of the columns.
	 *
	 * \param _iWidth The width of the client area.
	 * \return Returns the left edge of each column followed by the right edge of the last column.
	 **/
	std::vector<int> CPeTable::ColumnEdges( int _iWidth ) const {
		std::vector<int> vEdges;
		vEdges.reserve( m_vColumns.size() + 1 );
		const int iPad = Scale( 8 );
		const int iAvail = std::max( _iWidth - iPad * 2, 1 );
		int iFixed = 0;
		size_t sStretch = 0;
		for ( auto & aCol : m_vColumns ) {
			iFixed += Scale( std::max( aCol.iWidth, 8 ) );
			if ( aCol.bStretch ) { ++sStretch; }
		}
		const double dShrink = iFixed > iAvail ? double( iAvail ) / double( iFixed ) : 1.0;
		const int iExtra = (iFixed < iAvail && sStretch) ? (iAvail - iFixed) / int( sStretch ) : 0;
		int iX = iPad;
		for ( auto & aCol : m_vColumns ) {
			vEdges.push_back( iX );
			int iW = int( double( Scale( std::max( aCol.iWidth, 8 ) ) ) * dShrink );
			if ( aCol.bStretch ) { iW += iExtra; }
			iX += std::max( iW, 1 );
		}
		vEdges.push_back( iX );
		return vEdges;
	}

	/**
	 * Gets a row as tab-separated text.
	 *
	 * \param _sIdx The row.
	 * \return Returns the text.
	 **/
	CSecureWString CPeTable::RowText( size_t _sIdx ) const {
		CSecureWString swsText;
		if ( _sIdx >= m_vRows.size() ) { return swsText; }
		for ( size_t I = 0; I < m_vRows[_sIdx].vCells.size(); ++I ) {
			if ( I ) { swsText.push_back( L'\t' ); }
			if ( I == 0 && m_bTree ) {
				for ( uint32_t J = 0; J < m_vRows[_sIdx].ui32Indent && J < 64; ++J ) {
					swsText.push_back( L' ' );
					swsText.push_back( L' ' );
				}
			}
			swsText += m_vRows[_sIdx].vCells[I];
			if ( I < m_vRows[_sIdx].vNotes.size() && m_vRows[_sIdx].vNotes[I].size() ) {
				swsText.push_back( L' ' );
				swsText.push_back( L'(' );
				swsText += m_vRows[_sIdx].vNotes[I];
				swsText.push_back( L')' );
			}
		}
		return swsText;
	}

	/**
	 * Sorts the rows by the sort column.
	 **/
	void CPeTable::Sort() {
		if ( m_sSortCol >= m_vColumns.size() ) {
			std::stable_sort( m_vRows.begin(), m_vRows.end(), []( const MX_ROW &_rA, const MX_ROW &_rB ) { return _rA.ui32Id < _rB.ui32Id; } );
			return;
		}
		const size_t sCol = m_sSortCol;
		const bool bDesc = m_bSortDesc;
		const bool bText = m_vColumns[sCol].bTextSort;
		std::stable_sort( m_vRows.begin(), m_vRows.end(), [sCol, bDesc, bText]( const MX_ROW &_rA, const MX_ROW &_rB ) {
			int iCmp = 0;
			if ( !bText && sCol < _rA.vSortKeys.size() && sCol < _rB.vSortKeys.size() ) {
				iCmp = _rA.vSortKeys[sCol] < _rB.vSortKeys[sCol] ? -1 : (_rA.vSortKeys[sCol] > _rB.vSortKeys[sCol] ? 1 : 0);
			}
			else {
				const wchar_t wcEmpty[1] = { 0 };
				const wchar_t * pwcA = sCol < _rA.vCells.size() ? _rA.vCells[sCol].c_str() : wcEmpty;
				const wchar_t * pwcB = sCol < _rB.vCells.size() ? _rB.vCells[sCol].c_str() : wcEmpty;
				const int iRes = ::CompareStringOrdinal( pwcA, -1, pwcB, -1, TRUE );
				iCmp = iRes == CSTR_LESS_THAN ? -1 : (iRes == CSTR_GREATER_THAN ? 1 : 0);
			}
			if ( !iCmp ) { return _rA.ui32Id < _rB.ui32Id; }
			return bDesc ? iCmp > 0 : iCmp < 0;
		} );
	}

	/**
	 * Finds the row at a point.
	 *
	 * \param _iY The vertical position in client coordinates.
	 * \return Returns the row or SIZE_MAX.
	 **/
	size_t CPeTable::RowAt( int _iY ) const {
		const int iTop = HeaderHeight();
		if ( _iY < iTop ) { return SIZE_MAX; }
		const int iRow = (_iY - iTop + m_iScrollY) / std::max( RowHeight(), 1 );
		return (iRow >= 0 && size_t( iRow ) < m_vRows.size()) ? size_t( iRow ) : SIZE_MAX;
	}

	/**
	 * Enables or disables selecting several rows (Ctrl+click, Shift+click, and Ctrl+A).
	 *
	 * \param _bMulti If true, several rows can be selected.
	 **/
	void CPeTable::SetMultiSelect( bool _bMulti ) {
		m_bMulti = _bMulti;
		if ( !m_bMulti ) { m_sMarked.clear(); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the IDs of the selected rows.
	 *
	 * \return Returns the IDs in display order (the focused row alone unless several rows are selected).
	 **/
	std::vector<uint32_t> CPeTable::SelectedIds() const {
		std::vector<uint32_t> vRet;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			if ( I == m_sSel || (m_bMulti && m_sMarked.count( m_vRows[I].ui32Id )) ) { vRet.push_back( m_vRows[I].ui32Id ); }
		}
		return vRet;
	}

	/**
	 * Selects every row (multi-select tables only).
	 **/
	void CPeTable::SelectAll() {
		if ( !m_bMulti || m_vRows.empty() ) { return; }
		for ( auto & aRow : m_vRows ) { m_sMarked.insert( aRow.ui32Id ); }
		if ( m_sSel >= m_vRows.size() ) { Select( 0, true ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the text of the selected rows.
	 *
	 * \return Returns one line per selected row, with tab-separated cells.
	 **/
	CSecureWString CPeTable::SelectedText() const {
		CSecureWString swsRet;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			if ( I == m_sSel || (m_bMulti && m_sMarked.count( m_vRows[I].ui32Id )) ) {
				if ( swsRet.size() ) {
					swsRet.push_back( L'\r' );
					swsRet.push_back( L'\n' );
				}
				swsRet += RowText( I );
			}
		}
		return swsRet;
	}

	/**
	 * Selects a row.
	 *
	 * \param _sIdx The row.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeTable::Select( size_t _sIdx, bool _bNotify ) {
		if ( _sIdx >= m_vRows.size() ) { return; }
		const bool bChanged = _sIdx != m_sSel;
		m_sSel = _sIdx;
		EnsureVisible( _sIdx );
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( bChanged && _bNotify && m_fOnSelect ) { m_fOnSelect( m_vRows[_sIdx].ui32Id ); }
	}

	/**
	 * Gets the horizontal span of the expander of a tree row.
	 *
	 * \param _sIdx The row.
	 * \param _iLeft Receives the left edge in client coordinates.
	 * \param _iRight Receives the right edge in client coordinates.
	 * \return Returns true if the row has an expander.
	 **/
	bool CPeTable::ExpanderSpan( size_t _sIdx, int &_iLeft, int &_iRight ) const {
		if ( !m_bTree || _sIdx >= m_vRows.size() || m_vRows[_sIdx].ui8Expander == MX_E_NONE || m_vColumns.empty() ) { return false; }
		const std::vector<int> vEdges = ColumnEdges( int( ClientRect().Width() ) );
		if ( vEdges.size() < 2 ) { return false; }
		_iLeft = vEdges[0] + Scale( 8 ) / 2 + int( std::min<uint32_t>( m_vRows[_sIdx].ui32Indent, 64 ) ) * IndentWidth();
		_iRight = _iLeft + IndentWidth();
		return true;
	}

	/**
	 * Gets the width of one level of tree indentation.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeTable::IndentWidth() {
		return Scale( 18 );
	}

	/**
	 * Scrolls so that a row is visible.
	 *
	 * \param _sIdx The row.
	 **/
	void CPeTable::EnsureVisible( size_t _sIdx ) {
		if ( _sIdx >= m_vRows.size() ) { return; }
		const int iView = std::max( int( ClientRect().Height() ) - HeaderHeight(), 0 );
		const int iTop = int( _sIdx ) * RowHeight();
		const int iBottom = iTop + RowHeight();
		if ( iTop < m_iScrollY ) { SetScrollY( iTop ); }
		else if ( iBottom > m_iScrollY + iView ) { SetScrollY( iBottom - iView ); }
	}

	/**
	 * Recomputes the height of the content.
	 **/
	void CPeTable::UpdateContent() {
		SetContentHeight( HeaderHeight() + int( m_vRows.size() ) * RowHeight() );
	}

	/**
	 * Draws the control.
	 **/
	void CPeTable::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const std::vector<int> vEdges = ColumnEdges( int( _rClient.Width() ) );
		const int iHeader = HeaderHeight();
		const int iRowH = RowHeight();
		const int iCellPad = Scale( 8 );
		const int iSwatch = Scale( 10 );

		if ( m_vRows.empty() ) {
			LSW_RECT rEmpty( _rClient.left + iCellPad, iHeader, _rClient.right - iCellPad, iHeader + iRowH );
			Text( _hDc, m_swsEmpty.c_str(), rEmpty, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		const size_t sFirst = size_t( std::max( m_iScrollY / std::max( iRowH, 1 ), 0 ) );
		for ( size_t I = sFirst; I < m_vRows.size(); ++I ) {
			const int iTop = iHeader + int( I ) * iRowH - m_iScrollY;
			if ( iTop > _rClient.bottom ) { break; }
			const MX_ROW & rRow = m_vRows[I];
			LSW_RECT rRowRect( _rClient.left, iTop, _rClient.right, iTop + iRowH );
			if ( I != m_sSel && m_bMulti && m_sMarked.count( rRow.ui32Id ) ) {
				::FillRect( _hDc, &rRowRect, lsw::CBase::BrushCache().Brush( cColors.crSelected ) );
			}
			else if ( I == m_sSel ) {
				::FillRect( _hDc, &rRowRect, lsw::CBase::BrushCache().Brush( cColors.crSelected ) );
				LSW_RECT rBar( rRowRect.left, rRowRect.top, rRowRect.left + Scale( 3 ), rRowRect.bottom );
				::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
				if ( m_bFocused ) {
					LSW_RECT rFocus = rRowRect;
					::InflateRect( &rFocus, -Scale( 1 ), -Scale( 1 ) );
					::DrawFocusRect( _hDc, &rFocus );
				}
			}
			else if ( I == m_sHot ) {
				::FillRect( _hDc, &rRowRect, lsw::CBase::BrushCache().Brush( cColors.crHover ) );
			}
			LSW_RECT rLine( rRowRect.left, rRowRect.bottom - 1, rRowRect.right, rRowRect.bottom );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.55 ) ) );
			for ( size_t J = 0; J < m_vColumns.size() && J + 1 < vEdges.size(); ++J ) {
				LSW_RECT rCell( vEdges[J] + iCellPad / 2, rRowRect.top, vEdges[J+1] - iCellPad / 2, rRowRect.bottom );
				if ( J == 0 && m_bTree ) {
					rCell.left += int( std::min<uint32_t>( rRow.ui32Indent, 64 ) ) * IndentWidth();
					if ( rRow.ui8Expander != MX_E_NONE && Font( MX_F_ICON ) ) {
						const wchar_t wcArrow[2] = { rRow.ui8Expander == MX_E_EXPANDED ? wchar_t( 0xE70D ) : wchar_t( 0xE76C ), 0 };
						LSW_RECT rArrow( rCell.left, rCell.top, std::min<LONG>( rCell.left + IndentWidth(), rCell.right ), rCell.bottom );
						Text( _hDc, wcArrow, rArrow, MX_F_ICON, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					}
					rCell.left = std::min<LONG>( rCell.left + IndentWidth(), rCell.right );
				}
				if ( J == 0 && rRow.bSwatch ) {
					LSW_RECT rSwatch( rCell.left, rCell.top + (iRowH - iSwatch) / 2, rCell.left + iSwatch, rCell.top + (iRowH - iSwatch) / 2 + iSwatch );
					FillRoundRect( _hDc, rSwatch, Scale( 2 ), rRow.crSwatch, rRow.crSwatch, false );
					rCell.left += iSwatch + Scale( 8 );
				}
				if ( J < rRow.vCells.size() ) {
					const COLORREF crCell = (J < rRow.vColors.size() && rRow.vColors[J] != CLR_INVALID) ? rRow.vColors[J] : cColors.crText;
					const MX_FONTS fFont = m_vColumns[J].bMono ? MX_F_MONO : (m_vColumns[J].bBold ? MX_F_BOLD : MX_F_NORMAL);
					if ( J < rRow.vIcons.size() && rRow.vIcons[J] && Font( MX_F_ICON ) ) {
						const wchar_t wcIcon[2] = { rRow.vIcons[J], 0 };
						LSW_RECT rIcon( rCell.left, rCell.top, std::min<LONG>( rCell.left + Scale( 18 ), rCell.right ), rCell.bottom );
						Text( _hDc, wcIcon, rIcon, MX_F_ICON, crCell, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
						rCell.left = rIcon.right + Scale( 2 );
					}
					const bool bNote = J < rRow.vNotes.size() && rRow.vNotes[J].size() && !m_vColumns[J].bRight;
					if ( bNote && rCell.right > rCell.left ) {
						const int iMainW = TextWidth( _hDc, rRow.vCells[J].c_str(), fFont );
						const int iNoteW = TextWidth( _hDc, rRow.vNotes[J].c_str(), MX_F_SMALL );
						const int iAvail = int( rCell.Width() );
						int iMainShown = iMainW;
						if ( iMainW + Scale( 8 ) + iNoteW > iAvail ) { iMainShown = std::max( iAvail - Scale( 8 ) - iNoteW, std::min( iMainW, iAvail * 3 / 5 ) ); }
						LSW_RECT rMain( rCell.left, rCell.top, std::min<LONG>( rCell.left + iMainShown, rCell.right ), rCell.bottom );
						Text( _hDc, rRow.vCells[J].c_str(), rMain, fFont, crCell, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
						LSW_RECT rNote( rMain.right + Scale( 8 ), rCell.top, rCell.right, rCell.bottom );
						if ( rNote.right > rNote.left ) {
							Text( _hDc, rRow.vNotes[J].c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
						}
					}
					else {
						Text( _hDc, rRow.vCells[J].c_str(), rCell, fFont, crCell,
							(m_vColumns[J].bRight ? DT_RIGHT : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
					}
				}
			}
		}

		LSW_RECT rHeader( _rClient.left, _rClient.top, _rClient.right, _rClient.top + iHeader );
		::FillRect( _hDc, &rHeader, lsw::CBase::BrushCache().Brush( cColors.crPanel ) );
		LSW_RECT rHeaderLine( rHeader.left, rHeader.bottom - 1, rHeader.right, rHeader.bottom );
		::FillRect( _hDc, &rHeaderLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		for ( size_t J = 0; J < m_vColumns.size() && J + 1 < vEdges.size(); ++J ) {
			LSW_RECT rCell( vEdges[J] + iCellPad / 2, rHeader.top, vEdges[J+1] - iCellPad / 2, rHeader.bottom - 1 );
			const bool bSorted = J == m_sSortCol;
			if ( bSorted && Font( MX_F_ICON ) ) {
				const int iArrow = Scale( 12 );
				LSW_RECT rArrow = rCell;
				if ( m_vColumns[J].bRight ) {
					rArrow.right = rArrow.left + iArrow;
					rCell.left += iArrow;
				}
				else {
					rArrow.left = rArrow.right - iArrow;
					rCell.right -= iArrow;
				}
				const wchar_t wcArrow[2] = { m_bSortDesc ? wchar_t( 0xE70D ) : wchar_t( 0xE70E ), 0 };
				Text( _hDc, wcArrow, rArrow, MX_F_ICON, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			Text( _hDc, m_vColumns[J].swsTitle.c_str(), rCell, bSorted ? MX_F_BOLD : MX_F_SMALL, bSorted ? cColors.crText : cColors.crSubtle,
				(m_vColumns[J].bRight ? DT_RIGHT : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeTable::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateContent();
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeTable::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		if ( _pCursorPos.y < HeaderHeight() ) {
			if ( !m_bSortable ) { return LSW_H_HANDLED; }
			const std::vector<int> vEdges = ColumnEdges( int( ClientRect().Width() ) );
			for ( size_t J = 0; J < m_vColumns.size() && J + 1 < vEdges.size(); ++J ) {
				if ( _pCursorPos.x >= vEdges[J] && _pCursorPos.x < vEdges[J+1] ) {
					if ( m_sSortCol == J ) { m_bSortDesc = !m_bSortDesc; }
					else {
						m_sSortCol = J;
						m_bSortDesc = false;
					}
					const uint32_t ui32Sel = SelectedId();
					Sort();
					m_sSel = SIZE_MAX;
					for ( size_t I = 0; I < m_vRows.size(); ++I ) {
						if ( ui32Sel != 0xFFFFFFFF && m_vRows[I].ui32Id == ui32Sel ) {
							m_sSel = I;
							break;
						}
					}
					if ( m_sSel != SIZE_MAX ) { EnsureVisible( m_sSel ); }
					::InvalidateRect( Wnd(), NULL, FALSE );
					if ( m_fOnSort ) { m_fOnSort(); }
					break;
				}
			}
			return LSW_H_HANDLED;
		}
		const size_t sClicked = RowAt( _pCursorPos.y );
		int iLeft = 0, iRight = 0;
		if ( ExpanderSpan( sClicked, iLeft, iRight ) && _pCursorPos.x >= iLeft && _pCursorPos.x < iRight ) {
			if ( m_fOnToggle ) { m_fOnToggle( m_vRows[sClicked].ui32Id, m_vRows[sClicked].ui8Expander == MX_E_COLLAPSED ); }
			return LSW_H_HANDLED;
		}
		if ( m_bMulti && sClicked < m_vRows.size() ) {
			const bool bCtrl = (::GetKeyState( VK_CONTROL ) & 0x8000) != 0;
			const bool bShift = (::GetKeyState( VK_SHIFT ) & 0x8000) != 0;
			if ( bShift && m_sAnchor < m_vRows.size() ) {
				if ( !bCtrl ) { m_sMarked.clear(); }
				const size_t sLo = std::min( m_sAnchor, sClicked ), sHi = std::max( m_sAnchor, sClicked );
				for ( size_t I = sLo; I <= sHi; ++I ) { m_sMarked.insert( m_vRows[I].ui32Id ); }
				Select( sClicked, true );
				::InvalidateRect( Wnd(), NULL, FALSE );
				return LSW_H_HANDLED;
			}
			if ( bCtrl ) {
				if ( m_sMarked.empty() && m_sSel < m_vRows.size() ) { m_sMarked.insert( m_vRows[m_sSel].ui32Id ); }
				const uint32_t ui32Id = m_vRows[sClicked].ui32Id;
				if ( m_sMarked.count( ui32Id ) && sClicked != m_sSel ) { m_sMarked.erase( ui32Id ); }
				else {
					m_sMarked.insert( ui32Id );
					Select( sClicked, true );
				}
				m_sAnchor = sClicked;
				::InvalidateRect( Wnd(), NULL, FALSE );
				return LSW_H_HANDLED;
			}
			m_sMarked.clear();
			m_sAnchor = sClicked;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		Select( sClicked, true );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDBLCLK.
	 **/
	CWidget::LSW_HANDLED CPeTable::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		const size_t sRow = RowAt( _pCursorPos.y );
		int iLeft = 0, iRight = 0;
		if ( ExpanderSpan( sRow, iLeft, iRight ) && _pCursorPos.x >= iLeft && _pCursorPos.x < iRight ) {
			if ( m_fOnToggle ) { m_fOnToggle( m_vRows[sRow].ui32Id, m_vRows[sRow].ui8Expander == MX_E_COLLAPSED ); }
			return LSW_H_HANDLED;
		}
		if ( sRow < m_vRows.size() && m_fOnActivate ) { m_fOnActivate( m_vRows[sRow].ui32Id ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeTable::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sHot = RowAt( _pCursorPos.y );
		if ( sHot != m_sHot ) {
			m_sHot = sHot;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeTable::MouseLeave() {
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
	CWidget::LSW_HANDLED CPeTable::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( m_vRows.empty() ) { return LSW_H_CONTINUE; }
		const size_t sPage = size_t( std::max( (int( ClientRect().Height() ) - HeaderHeight()) / std::max( RowHeight(), 1 ), 1 ) );
		const size_t sLast = m_vRows.size() - 1;
		const size_t sCur = m_sSel < m_vRows.size() ? m_sSel : 0;
		if ( m_bMulti && _uiKeyCode != VK_CONTROL && _uiKeyCode != VK_SHIFT && _uiKeyCode != VK_RETURN && !((::GetKeyState( VK_CONTROL ) & 0x8000) && (_uiKeyCode == 'A' || _uiKeyCode == 'C')) ) {
			if ( m_sMarked.size() ) {
				m_sMarked.clear();
				::InvalidateRect( Wnd(), NULL, FALSE );
			}
		}
		switch ( _uiKeyCode ) {
			case VK_UP : {
				Select( m_sSel < m_vRows.size() ? (sCur ? sCur - 1 : 0) : 0, true );
				return LSW_H_HANDLED;
			}
			case VK_DOWN : {
				Select( m_sSel < m_vRows.size() ? std::min( sCur + 1, sLast ) : 0, true );
				return LSW_H_HANDLED;
			}
			case VK_PRIOR : {
				Select( sCur > sPage ? sCur - sPage : 0, true );
				return LSW_H_HANDLED;
			}
			case VK_NEXT : {
				Select( std::min( sCur + sPage, sLast ), true );
				return LSW_H_HANDLED;
			}
			case VK_HOME : {
				Select( 0, true );
				return LSW_H_HANDLED;
			}
			case VK_END : {
				Select( sLast, true );
				return LSW_H_HANDLED;
			}
			case VK_RETURN : {
				if ( m_sSel < m_vRows.size() && m_fOnActivate ) { m_fOnActivate( m_vRows[m_sSel].ui32Id ); }
				return LSW_H_HANDLED;
			}
			case VK_RIGHT : {
				if ( !m_bTree || m_sSel >= m_vRows.size() ) { break; }
				if ( m_vRows[m_sSel].ui8Expander == MX_E_COLLAPSED ) {
					if ( m_fOnToggle ) { m_fOnToggle( m_vRows[m_sSel].ui32Id, true ); }
				}
				else if ( m_vRows[m_sSel].ui8Expander == MX_E_EXPANDED && m_sSel + 1 < m_vRows.size() && m_vRows[m_sSel+1].ui32Indent > m_vRows[m_sSel].ui32Indent ) {
					Select( m_sSel + 1, true );
				}
				return LSW_H_HANDLED;
			}
			case VK_LEFT : {
				if ( !m_bTree || m_sSel >= m_vRows.size() ) { break; }
				if ( m_vRows[m_sSel].ui8Expander == MX_E_EXPANDED ) {
					if ( m_fOnToggle ) { m_fOnToggle( m_vRows[m_sSel].ui32Id, false ); }
				}
				else if ( m_vRows[m_sSel].ui32Indent ) {
					for ( size_t I = m_sSel; I-- > 0; ) {
						if ( m_vRows[I].ui32Indent < m_vRows[m_sSel].ui32Indent ) {
							Select( I, true );
							break;
						}
					}
				}
				return LSW_H_HANDLED;
			}
			case 'C' : {
				if ( (::GetKeyState( VK_CONTROL ) & 0x8000) && m_sSel < m_vRows.size() ) {
					CopyText( Wnd(), SelectedText() );
					return LSW_H_HANDLED;
				}
				break;
			}
			case 'A' : {
				if ( m_bMulti && (::GetKeyState( VK_CONTROL ) & 0x8000) ) {
					SelectAll();
					return LSW_H_HANDLED;
				}
				break;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_CONTEXTMENU.
	 **/
	CWidget::LSW_HANDLED CPeTable::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		if ( _iX != -1 || _iY != -1 ) {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			const size_t sRow = RowAt( pPt.y );
			if ( sRow < m_vRows.size() ) {
				if ( !(m_bMulti && m_sMarked.count( m_vRows[sRow].ui32Id )) ) {
					m_sMarked.clear();
					m_sAnchor = sRow;
				}
				Select( sRow, true );
				::InvalidateRect( Wnd(), NULL, FALSE );
			}
		}
		if ( m_fOnContextMenu && m_fOnContextMenu( _iX, _iY ) ) { return LSW_H_HANDLED; }
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		const CSecureWString swsCopyRow = _DEC_WS_D1E05FED__Copy_Row;
		const CSecureWString swsCopyAll = _DEC_WS_465831B9_Copy__All_Rows;
		::AppendMenuW( hMenu, MF_STRING | (m_sSel < m_vRows.size() ? 0 : MF_GRAYED), 1, swsCopyRow.c_str() );
		::AppendMenuW( hMenu, MF_STRING | (m_vRows.size() ? 0 : MF_GRAYED), 2, swsCopyAll.c_str() );
		if ( _iX == -1 && _iY == -1 ) {
			POINT pPt = { 0, HeaderHeight() };
			if ( m_sSel < m_vRows.size() ) { pPt.y += int( m_sSel ) * RowHeight() - m_iScrollY + RowHeight(); }
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		if ( iCmd == 1 ) { CopyText( Wnd(), SelectedText() ); }
		else if ( iCmd == 2 ) { CopyText( Wnd(), ToText() ); }
		return LSW_H_HANDLED;
	}


	// == CPePropertyGrid.
	/**
	 * Sets the groups.
	 *
	 * \param _vGroups The groups.
	 **/
	void CPePropertyGrid::SetGroups( const std::vector<MX_GROUP> &_vGroups ) {
		m_vGroups = _vGroups;
		m_sHotGroup = m_sHotProp = SIZE_MAX;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed at a given width.
	 *
	 * \param _iWidth The width in pixels.
	 * \return Returns the height in pixels.
	 **/
	int CPePropertyGrid::PreferredHeight( int _iWidth ) const {
		int iH = 0;
		Arrange( _iWidth, iH );
		return iH;
	}

	/**
	 * Gets every group as text.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPePropertyGrid::ToText() const {
		CSecureWString swsText;
		for ( auto & aGroup : m_vGroups ) {
			swsText += aGroup.swsTitle;
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
			for ( auto & aProp : aGroup.vProperties ) {
				swsText += aProp.swsLabel;
				swsText.push_back( L':' );
				swsText.push_back( L' ' );
				swsText += aProp.swsValue;
				swsText.push_back( L'\r' );
				swsText.push_back( L'\n' );
			}
			if ( aGroup.swsNote.size() ) {
				swsText += aGroup.swsNote;
				swsText.push_back( L'\r' );
				swsText.push_back( L'\n' );
			}
		}
		return swsText;
	}

	/**
	 * Computes the position of every title and pair.
	 *
	 * \param _iWidth The width in pixels.
	 * \param _iHeight Receives the height needed.
	 * \return Returns the positions.
	 **/
	std::vector<CPePropertyGrid::MX_CELL> CPePropertyGrid::Arrange( int _iWidth, int &_iHeight ) const {
		std::vector<MX_CELL> vCells;
		const int iGap = Scale( 24 );
		const size_t sCols = (m_vGroups.size() >= 2 && _iWidth >= Scale( 600 )) ? 2 : 1;
		const int iColW = std::max( (_iWidth - iGap * int( sCols - 1 )) / int( sCols ), 1 );
		std::vector<int> vY( sCols, 0 );
		for ( size_t I = 0; I < m_vGroups.size(); ++I ) {
			const size_t sCol = I % sCols;
			const int iX = int( sCol ) * (iColW + iGap);
			int & iY = vY[sCol];
			if ( iY ) { iY += Scale( 14 ); }
			vCells.push_back( { I, SIZE_MAX, LSW_RECT( iX, iY, iX + iColW, iY + TitleHeight() ) } );
			iY += TitleHeight();
			for ( size_t J = 0; J < m_vGroups[I].vProperties.size(); ++J ) {
				vCells.push_back( { I, J, LSW_RECT( iX, iY, iX + iColW, iY + PropertyHeight() ) } );
				iY += PropertyHeight();
			}
			if ( m_vGroups[I].swsNote.size() ) {
				iY += Scale( 8 );
				const int iNoteH = NoteHeight( m_vGroups[I].swsNote, iColW );
				vCells.push_back( { I, SIZE_MAX - 1, LSW_RECT( iX, iY, iX + iColW, iY + iNoteH ) } );
				iY += iNoteH;
			}
		}
		_iHeight = 0;
		for ( auto aY : vY ) { _iHeight = std::max( _iHeight, aY ); }
		return vCells;
	}

	/**
	 * Finds the pair at a point.
	 *
	 * \param _iX The horizontal position in client coordinates.
	 * \param _iY The vertical position in client coordinates.
	 * \param _sGroup Receives the group.
	 * \param _sProp Receives the pair.
	 * \return Returns true if a pair is at the point.
	 **/
	bool CPePropertyGrid::HitTest( int _iX, int _iY, size_t &_sGroup, size_t &_sProp ) const {
		_sGroup = _sProp = SIZE_MAX;
		int iH = 0;
		const std::vector<MX_CELL> vCells = Arrange( int( ClientRect().Width() ), iH );
		for ( auto & aCell : vCells ) {
			if ( aCell.sProp >= m_vGroups[aCell.sGroup].vProperties.size() ) { continue; }
			if ( _iX >= aCell.rRect.left && _iX < aCell.rRect.right && _iY >= aCell.rRect.top && _iY < aCell.rRect.bottom ) {
				_sGroup = aCell.sGroup;
				_sProp = aCell.sProp;
				return true;
			}
		}
		return false;
	}

	/**
	 * Gets the height of the title of a group.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPePropertyGrid::TitleHeight() {
		return FontHeight( MX_F_SMALL ) + Scale( 10 );
	}

	/**
	 * Gets the height of a pair.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPePropertyGrid::PropertyHeight() {
		return std::max( FontHeight( MX_F_NORMAL ), FontHeight( MX_F_MONO ) ) + Scale( 10 );
	}

	/**
	 * Gets the height of the box of a note.
	 *
	 * \param _swsNote The text of the note.
	 * \param _iWidth The width of the box.
	 * \return Returns the height in pixels.
	 **/
	int CPePropertyGrid::NoteHeight( const CSecureWString &_swsNote, int _iWidth ) const {
		const int iPadV = Scale( 8 );
		int iTextH = FontHeight( MX_F_NORMAL );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			LSW_SELECTOBJECT soFont( hDc, Font( MX_F_NORMAL ) );
			RECT rCalc = { 0, 0, std::max( _iWidth - Scale( 26 ), Scale( 20 ) ), 0 };
			::DrawTextW( hDc, _swsNote.c_str(), -1, &rCalc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
			iTextH = std::clamp( int( rCalc.bottom - rCalc.top ), FontHeight( MX_F_NORMAL ), FontHeight( MX_F_NORMAL ) * 40 );
			::ReleaseDC( Wnd(), hDc );
		}
		return iTextH + iPadV * 2;
	}

	/**
	 * Draws the control.
	 **/
	void CPePropertyGrid::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		int iH = 0;
		const std::vector<MX_CELL> vCells = Arrange( int( _rClient.Width() ), iH );
		const COLORREF crLine = Blend( cColors.crBack, cColors.crBorder, 0.55 );
		for ( auto & aCell : vCells ) {
			const MX_GROUP & gGroup = m_vGroups[aCell.sGroup];
			if ( aCell.sProp == SIZE_MAX ) {
				LSW_RECT rTitle = aCell.rRect;
				Text( _hDc, gGroup.swsTitle.c_str(), rTitle, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
				LSW_RECT rLine( rTitle.left, rTitle.bottom - 1, rTitle.right, rTitle.bottom );
				::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
				continue;
			}
			if ( aCell.sProp >= gGroup.vProperties.size() ) {
				const COLORREF crBar = gGroup.crNote == CLR_INVALID ? cColors.crAccent : gGroup.crNote;
				FillRoundRect( _hDc, aCell.rRect, Scale( 4 ), Blend( cColors.crBack, crBar, 0.08 ), Blend( cColors.crBack, crBar, 0.35 ), true );
				LSW_RECT rBar( aCell.rRect.left, aCell.rRect.top + Scale( 1 ), aCell.rRect.left + Scale( 3 ), aCell.rRect.bottom - Scale( 1 ) );
				::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( crBar ) );
				LSW_RECT rNote( aCell.rRect.left + Scale( 14 ), aCell.rRect.top + Scale( 8 ), aCell.rRect.right - Scale( 12 ), aCell.rRect.bottom - Scale( 8 ) );
				Text( _hDc, gGroup.swsNote.c_str(), rNote, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_TOP | DT_WORDBREAK );
				continue;
			}
			const MX_PROPERTY & pProp = gGroup.vProperties[aCell.sProp];
			LSW_RECT rRow = aCell.rRect;
			if ( aCell.sGroup == m_sHotGroup && aCell.sProp == m_sHotProp ) {
				::FillRect( _hDc, &rRow, lsw::CBase::BrushCache().Brush( cColors.crHover ) );
			}
			LSW_RECT rLine( rRow.left, rRow.bottom - 1, rRow.right, rRow.bottom );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( crLine ) );
			const int iLabelW = std::min( Scale( 150 ), int( rRow.Width() ) * 2 / 5 );
			LSW_RECT rLabel( rRow.left + Scale( 4 ), rRow.top, rRow.left + iLabelW, rRow.bottom );
			Text( _hDc, pProp.swsLabel.c_str(), rLabel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			LSW_RECT rValue( rRow.left + iLabelW + Scale( 8 ), rRow.top, rRow.right - Scale( 4 ), rRow.bottom );
			Text( _hDc, pProp.swsValue.c_str(), rValue, pProp.bMono ? MX_F_MONO : MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPePropertyGrid::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		size_t sGroup, sProp;
		HitTest( _pCursorPos.x, _pCursorPos.y, sGroup, sProp );
		if ( sGroup != m_sHotGroup || sProp != m_sHotProp ) {
			m_sHotGroup = sGroup;
			m_sHotProp = sProp;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPePropertyGrid::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHotGroup != SIZE_MAX ) {
			m_sHotGroup = m_sHotProp = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDBLCLK.
	 **/
	CWidget::LSW_HANDLED CPePropertyGrid::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		size_t sGroup, sProp;
		if ( HitTest( _pCursorPos.x, _pCursorPos.y, sGroup, sProp ) ) { CopyText( Wnd(), m_vGroups[sGroup].vProperties[sProp].swsValue ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_CONTEXTMENU.
	 **/
	CWidget::LSW_HANDLED CPePropertyGrid::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		size_t sGroup = SIZE_MAX, sProp = SIZE_MAX;
		if ( _iX != -1 || _iY != -1 ) {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			HitTest( pPt.x, pPt.y, sGroup, sProp );
		}
		else {
			POINT pPt = { 0, 0 };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		const bool bProp = sGroup < m_vGroups.size() && sProp < m_vGroups[sGroup].vProperties.size();
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		const CSecureWString swsCopy = _DEC_WS_3B6187DD__Copy_Value;
		const CSecureWString swsCopyBoth = _DEC_WS_07618232_Copy__Label_and_Value;
		const CSecureWString swsCopyAll = _DEC_WS_04D2B449_Copy__All_Properties;
		::AppendMenuW( hMenu, MF_STRING | (bProp ? 0 : MF_GRAYED), 1, swsCopy.c_str() );
		::AppendMenuW( hMenu, MF_STRING | (bProp ? 0 : MF_GRAYED), 2, swsCopyBoth.c_str() );
		::AppendMenuW( hMenu, MF_STRING | (m_vGroups.size() ? 0 : MF_GRAYED), 3, swsCopyAll.c_str() );
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		if ( iCmd == 1 && bProp ) { CopyText( Wnd(), m_vGroups[sGroup].vProperties[sProp].swsValue ); }
		else if ( iCmd == 2 && bProp ) {
			CSecureWString swsText = m_vGroups[sGroup].vProperties[sProp].swsLabel;
			swsText.push_back( L':' );
			swsText.push_back( L' ' );
			swsText += m_vGroups[sGroup].vProperties[sProp].swsValue;
			CopyText( Wnd(), swsText );
		}
		else if ( iCmd == 3 ) { CopyText( Wnd(), ToText() ); }
		return LSW_H_HANDLED;
	}

	// == CPeTabStrip.
	/**
	 * Sets the tabs.
	 *
	 * \param _vTabs The text of each tab.
	 **/
	void CPeTabStrip::SetTabs( const std::vector<CSecureWString> &_vTabs ) {
		m_vTabs = _vTabs;
		if ( m_sSel >= m_vTabs.size() ) { m_sSel = 0; }
		m_sHot = SIZE_MAX;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Selects a tab.
	 *
	 * \param _sIdx The tab.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeTabStrip::SetSelected( size_t _sIdx, bool _bNotify ) {
		if ( _sIdx >= m_vTabs.size() ) { return; }
		const bool bChanged = _sIdx != m_sSel;
		m_sSel = _sIdx;
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( bChanged && _bNotify && m_fOnSelect ) { m_fOnSelect( _sIdx ); }
	}

	/**
	 * Gets the height the control needs.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeTabStrip::PreferredHeight() {
		return FontHeight( MX_F_NORMAL ) + Scale( 16 );
	}

	/**
	 * Gets the rectangle of each tab.
	 *
	 * \param _hDc A device context used to measure the text.
	 * \return Returns the rectangles.
	 **/
	std::vector<LSW_RECT> CPeTabStrip::TabRects( HDC _hDc ) const {
		std::vector<LSW_RECT> vRects;
		const LSW_RECT rClient = ClientRect();
		int iX = 0;
		for ( auto & aTab : m_vTabs ) {
			const int iW = std::max( TextWidth( _hDc, aTab.c_str(), MX_F_BOLD ), TextWidth( _hDc, aTab.c_str(), MX_F_NORMAL ) ) + Scale( 24 );
			vRects.push_back( LSW_RECT( iX, 0, iX + iW, rClient.bottom ) );
			iX += iW;
		}
		return vRects;
	}

	/**
	 * Finds the tab at a point.
	 *
	 * \param _iX The horizontal position in client coordinates.
	 * \return Returns the tab or SIZE_MAX.
	 **/
	size_t CPeTabStrip::TabAt( int _iX ) const {
		HDC hDc = ::GetDC( Wnd() );
		if ( !hDc ) { return SIZE_MAX; }
		const std::vector<LSW_RECT> vRects = TabRects( hDc );
		::ReleaseDC( Wnd(), hDc );
		for ( size_t I = 0; I < vRects.size(); ++I ) {
			if ( _iX >= vRects[I].left && _iX < vRects[I].right ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Draws the control.
	 **/
	void CPeTabStrip::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		LSW_RECT rLine( _rClient.left, _rClient.bottom - 1, _rClient.right, _rClient.bottom );
		::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		const std::vector<LSW_RECT> vRects = TabRects( _hDc );
		for ( size_t I = 0; I < vRects.size() && I < m_vTabs.size(); ++I ) {
			LSW_RECT rTab = vRects[I];
			const bool bSel = I == m_sSel;
			if ( !bSel && I == m_sHot ) {
				LSW_RECT rHot( rTab.left, rTab.top, rTab.right, rTab.bottom - 1 );
				::FillRect( _hDc, &rHot, lsw::CBase::BrushCache().Brush( cColors.crHover ) );
			}
			Text( _hDc, m_vTabs[I].c_str(), rTab, bSel ? MX_F_BOLD : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			if ( bSel ) {
				LSW_RECT rUnder( rTab.left + Scale( 4 ), rTab.bottom - Scale( 3 ), rTab.right - Scale( 4 ), rTab.bottom );
				::FillRect( _hDc, &rUnder, lsw::CBase::BrushCache().Brush( cColors.crAccent ) );
				if ( m_bFocused ) {
					LSW_RECT rFocus( rTab.left + Scale( 2 ), rTab.top + Scale( 2 ), rTab.right - Scale( 2 ), rTab.bottom - Scale( 4 ) );
					::DrawFocusRect( _hDc, &rFocus );
				}
			}
		}
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeTabStrip::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		const size_t sTab = TabAt( _pCursorPos.x );
		if ( sTab != SIZE_MAX ) { SetSelected( sTab, true ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeTabStrip::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sHot = TabAt( _pCursorPos.x );
		if ( sHot != m_sHot ) {
			m_sHot = sHot;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeTabStrip::MouseLeave() {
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
	CWidget::LSW_HANDLED CPeTabStrip::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		if ( m_vTabs.empty() ) { return LSW_H_CONTINUE; }
		if ( _uiKeyCode == VK_LEFT ) {
			SetSelected( m_sSel ? m_sSel - 1 : m_vTabs.size() - 1, true );
			return LSW_H_HANDLED;
		}
		if ( _uiKeyCode == VK_RIGHT ) {
			SetSelected( (m_sSel + 1) % m_vTabs.size(), true );
			return LSW_H_HANDLED;
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
