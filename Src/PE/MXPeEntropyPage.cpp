#include "MXPeEntropyPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeEntropyExportDialog.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeEntropy												E;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													EnDash() { return CSecureWString( 1, wchar_t( 0x2013 ) ); }

		CSecureWString													Bytes( uint64_t _ui64Value ) { return CPeFormat::Dec( _ui64Value ) + _DEC_WS_4C8F16E1__B; }

		CSecureWString													Ent( double _dValue ) { return CSecureWString( E::EntropyText( _dValue ) ); }

		CSecureWString													Percent( uint64_t _ui64Part, uint64_t _ui64Total ) {
			if ( !_ui64Total ) { return CPeFormat::Dash(); }
			return CPeFormat::Fixed( double( _ui64Part ) * 100.0 / double( _ui64Total ), 2 ) + _DEC_WS_99063BCA__;
		}

		CSecureWString													WindowSizeName( uint32_t _ui32Size ) {
			return _ui32Size >= 1024 ? (CPeFormat::Dec( _ui32Size / 1024 ) + _DEC_WS_D154E251__KiB) : (CPeFormat::Dec( _ui32Size ) + _DEC_WS_4C8F16E1__B);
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

		std::wstring													Folded( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		COLORREF														RegionColor( uint8_t _ui8Kind ) {
			switch ( _ui8Kind ) {
				case E::MX_RK_HEADERS : { return RGB( 0x8B, 0x5C, 0xF6 ); }
				case E::MX_RK_SECTION : { return RGB( 0x3B, 0x82, 0xF6 ); }
				case E::MX_RK_TRAILING : { return RGB( 0x14, 0xB8, 0xA6 ); }
				case E::MX_RK_CERTIFICATES : { return RGB( 0xE5, 0x53, 0x4B ); }
				default : { return RGB( 0x9C, 0xA3, 0xAF ); }
			}
		}

		void															DashedH( HDC _hDc, int _iX0, int _iX1, int _iY, COLORREF _crColor, int _iDash, int _iGap ) {
			HBRUSH hBrush = lsw::CBase::BrushCache().Brush( _crColor );
			for ( int X = _iX0; X < _iX1; X += _iDash + _iGap ) {
				RECT rSeg = { X, _iY, std::min( X + _iDash, _iX1 ), _iY + 1 };
				::FillRect( _hDc, &rSeg, hBrush );
			}
		}

		void															DashedV( HDC _hDc, int _iX, int _iY0, int _iY1, COLORREF _crColor, int _iDash, int _iGap ) {
			HBRUSH hBrush = lsw::CBase::BrushCache().Brush( _crColor );
			for ( int Y = _iY0; Y < _iY1; Y += _iDash + _iGap ) {
				RECT rSeg = { _iX, Y, _iX + 1, std::min( Y + _iDash, _iY1 ) };
				::FillRect( _hDc, &rSeg, hBrush );
			}
		}

	}	// namespace

	// == CPeEntropyGraph.
	/**
	 * Sets the data.
	 *
	 * \param _spResult The analysis (may be null).
	 * \param _vRegions The regions.
	 **/
	void CPeEntropyGraph::SetData( const std::shared_ptr<const CPeEntropy::MX_RESULT> &_spResult, const std::vector<CPeEntropy::MX_REGION> &_vRegions ) {
		const bool bNewScope = !m_spResult || !_spResult || m_spResult->pParams.ui64Start != _spResult->pParams.ui64Start || m_spResult->pParams.ui64Size != _spResult->pParams.ui64Size;
		m_spResult = _spResult;
		m_vRegions = _vRegions;
		for ( auto & aReg : m_vRegions ) { aReg.hHistogram = CPeEntropy::MX_HISTOGRAM(); }
		m_sHover = SIZE_MAX;
		if ( m_spResult && m_sSelected >= m_spResult->vWindows.size() ) { m_sSelected = SIZE_MAX; }
		uint64_t ui64S0 = 0, ui64S1 = 0;
		if ( Scope( ui64S0, ui64S1 ) ) {
			if ( bNewScope || m_ui64View0 < ui64S0 || m_ui64View1 > ui64S1 || m_ui64View1 <= m_ui64View0 ) {
				m_ui64View0 = ui64S0;
				m_ui64View1 = ui64S1;
			}
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Sets the display options.
	 *
	 * \param _dLow The low threshold.
	 * \param _dHigh The high threshold.
	 * \param _ui32Display The display mode (MX_DISPLAY).
	 * \param _bBoundaries True to draw region boundaries.
	 **/
	void CPeEntropyGraph::SetOptions( double _dLow, double _dHigh, uint32_t _ui32Display, bool _bBoundaries ) {
		m_dLow = _dLow;
		m_dHigh = _dHigh;
		m_ui32Display = _ui32Display;
		m_bBoundaries = _bBoundaries;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Sets the message shown when there is no data.
	 *
	 * \param _swsMessage The message.
	 **/
	void CPeEntropyGraph::SetMessage( const CSecureWString &_swsMessage ) {
		m_swsMessage = _swsMessage;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Selects a window.
	 *
	 * \param _sWindow The window, or SIZE_MAX.
	 **/
	void CPeEntropyGraph::SetSelection( size_t _sWindow ) {
		m_sSelected = _sWindow;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Highlights a range (for example the selected region or run).
	 *
	 * \param _ui64Start The first file offset.
	 * \param _ui64End The end (0 for none).
	 **/
	void CPeEntropyGraph::SetHighlight( uint64_t _ui64Start, uint64_t _ui64End ) {
		m_ui64High0 = _ui64Start;
		m_ui64High1 = _ui64End;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the scope of the analysis.
	 *
	 * \param _ui64Start Receives the first offset.
	 * \param _ui64End Receives the end.
	 * \return Returns true if there is a scope.
	 **/
	bool CPeEntropyGraph::Scope( uint64_t &_ui64Start, uint64_t &_ui64End ) const {
		if ( !m_spResult || !m_spResult->bOk || !m_spResult->pParams.ui64Size ) { return false; }
		_ui64Start = m_spResult->pParams.ui64Start;
		_ui64End = m_spResult->pParams.ui64Start + m_spResult->pParams.ui64Size;
		return true;
	}

	/**
	 * Sets the visible range.
	 *
	 * \param _ui64Start The first visible file offset.
	 * \param _ui64End The end of the visible range.
	 * \param _bNotify True to call the view callback.
	 **/
	void CPeEntropyGraph::SetView( uint64_t _ui64Start, uint64_t _ui64End, bool _bNotify ) {
		uint64_t ui64S0 = 0, ui64S1 = 0;
		if ( !Scope( ui64S0, ui64S1 ) ) { return; }
		const uint64_t ui64MinSpan = std::min<uint64_t>( std::max<uint64_t>( m_spResult->pParams.ui32Window, 64 ), ui64S1 - ui64S0 );
		uint64_t ui64Span = std::clamp<uint64_t>( _ui64End > _ui64Start ? _ui64End - _ui64Start : ui64MinSpan, ui64MinSpan, ui64S1 - ui64S0 );
		uint64_t ui64A = std::clamp<uint64_t>( _ui64Start, ui64S0, ui64S1 - ui64Span );
		m_ui64View0 = ui64A;
		m_ui64View1 = ui64A + ui64Span;
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( _bNotify && m_fOnView ) { m_fOnView(); }
	}

	/**
	 * Zooms around a file offset.
	 *
	 * \param _dFactor Less than 1 to zoom in, more than 1 to zoom out.
	 * \param _ui64Center The file offset that stays in place.
	 **/
	void CPeEntropyGraph::Zoom( double _dFactor, uint64_t _ui64Center ) {
		if ( m_ui64View1 <= m_ui64View0 ) { return; }
		const double dSpan = double( m_ui64View1 - m_ui64View0 );
		const uint64_t ui64C = std::clamp( _ui64Center, m_ui64View0, m_ui64View1 );
		const double dFrac = double( ui64C - m_ui64View0 ) / dSpan;
		const double dNew = std::max( dSpan * _dFactor, 1.0 );
		const double dStart = double( ui64C ) - dFrac * dNew;
		const uint64_t ui64Start = dStart <= 0.0 ? 0 : uint64_t( dStart );
		SetView( ui64Start, ui64Start + uint64_t( dNew ), true );
	}

	/**
	 * Shows the whole analysis scope.
	 **/
	void CPeEntropyGraph::ResetZoom() {
		uint64_t ui64S0 = 0, ui64S1 = 0;
		if ( Scope( ui64S0, ui64S1 ) ) { SetView( ui64S0, ui64S1, true ); }
	}

	/**
	 * Determines whether the whole scope is visible.
	 *
	 * \return Returns true if the view is not zoomed.
	 **/
	bool CPeEntropyGraph::IsFullView() const {
		uint64_t ui64S0 = 0, ui64S1 = 0;
		if ( !Scope( ui64S0, ui64S1 ) ) { return true; }
		return m_ui64View0 <= ui64S0 && m_ui64View1 >= ui64S1;
	}

	/**
	 * Gets the height needed for a display mode.
	 *
	 * \param _ui32Display The display mode (MX_DISPLAY).
	 * \return Returns the height in pixels.
	 **/
	int CPeEntropyGraph::PreferredHeight( uint32_t _ui32Display ) {
		const int iSmall = FontHeight( MX_F_SMALL );
		const int iFixed = iSmall + Scale( 10 ) + Scale( 22 ) + iSmall + Scale( 10 );
		switch ( _ui32Display ) {
			case MX_D_HEATMAP : { return iFixed + Scale( 44 ); }
			case MX_D_CURVE : { return iFixed + Scale( 200 ); }
			default : { return iFixed + Scale( 200 ) + Scale( 18 ); }
		}
	}

	/**
	 * Gets the plot rectangle.
	 *
	 * \param _rClient The client rectangle.
	 * \return Returns the area of the curve (or the heatmap alone).
	 **/
	LSW_RECT CPeEntropyGraph::PlotRect( const LSW_RECT &_rClient ) const {
		const int iSmall = FontHeight( MX_F_SMALL );
		const int iTop = _rClient.top + iSmall + Scale( 10 );
		const int iBottom = _rClient.bottom - (Scale( 22 ) + iSmall + Scale( 10 )) - (m_ui32Display == MX_D_BOTH ? Scale( 18 ) : 0);
		return LSW_RECT( _rClient.left + Scale( 30 ), iTop, std::max<LONG>( _rClient.right - Scale( 6 ), _rClient.left + Scale( 40 ) ), std::max( iBottom, iTop + Scale( 10 ) ) );
	}

	/**
	 * Converts an x coordinate to a file offset.
	 *
	 * \param _iX The x coordinate.
	 * \param _rPlot The plot rectangle.
	 * \return Returns the offset.
	 **/
	uint64_t CPeEntropyGraph::XToOffset( int _iX, const LSW_RECT &_rPlot ) const {
		const int iW = std::max<int>( int( _rPlot.Width() ), 1 );
		const double dF = std::clamp( double( _iX - _rPlot.left ) / double( iW ), 0.0, 1.0 );
		return m_ui64View0 + uint64_t( dF * double( m_ui64View1 - m_ui64View0 ) );
	}

	/**
	 * Converts a file offset to an x coordinate.
	 *
	 * \param _ui64Offset The offset.
	 * \param _rPlot The plot rectangle.
	 * \return Returns the x coordinate.
	 **/
	int CPeEntropyGraph::OffsetToX( uint64_t _ui64Offset, const LSW_RECT &_rPlot ) const {
		if ( m_ui64View1 <= m_ui64View0 ) { return _rPlot.left; }
		const double dF = (double( _ui64Offset ) - double( m_ui64View0 )) / double( m_ui64View1 - m_ui64View0 );
		return _rPlot.left + int( std::clamp( dF, -0.01, 1.01 ) * double( _rPlot.Width() ) );
	}

	/**
	 * Gets the color of a class.
	 *
	 * \param _ui8Class The class (CPeEntropy::MX_CLASS).
	 * \return Returns the color.
	 **/
	COLORREF CPeEntropyGraph::ClassColor( uint8_t _ui8Class ) {
		switch ( _ui8Class ) {
			case CPeEntropy::MX_C_LOW : { return RGB( 0x3F, 0xA6, 0x6B ); }
			case CPeEntropy::MX_C_HIGH : { return RGB( 0xE0, 0x8A, 0x3C ); }
			default : { return RGB( 0x5B, 0x9B, 0xD5 ); }
		}
	}

	/**
	 * Draws the control.
	 **/
	void CPeEntropyGraph::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iSmall = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		{
			const CSecureWString swsTitle = _DEC_WS_33DC2C9B_Entropy_by_file_offset;
			Text( _hDc, swsTitle.c_str(), LSW_RECT( _rClient.left, _rClient.top, _rClient.right, _rClient.top + iSmall + Scale( 4 ) ), MX_F_BOLD, cColors.crText, uiLine );
			int iX = _rClient.right - Scale( 4 );
			for ( int I = 2; I >= 0; --I ) {
				const CSecureWString swsName( CPeEntropy::ClassName( uint8_t( I ) ) );
				const int iTw = TextWidth( _hDc, swsName.c_str(), MX_F_SMALL );
				iX -= iTw;
				Text( _hDc, swsName.c_str(), LSW_RECT( iX, _rClient.top, iX + iTw + Scale( 2 ), _rClient.top + iSmall + Scale( 4 ) ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iX -= Scale( 14 );
				LSW_RECT rDot( iX, _rClient.top + Scale( 4 ), iX + Scale( 10 ), _rClient.top + Scale( 14 ) );
				FillRoundRect( _hDc, rDot, Scale( 2 ), ClassColor( uint8_t( I ) ), ClassColor( uint8_t( I ) ), false );
				iX -= Scale( 12 );
			}
		}
		const LSW_RECT rPlot = PlotRect( _rClient );
		uint64_t ui64S0 = 0, ui64S1 = 0;
		if ( !Scope( ui64S0, ui64S1 ) || m_spResult->vWindows.empty() || m_ui64View1 <= m_ui64View0 ) {
			Text( _hDc, m_swsMessage.size() ? m_swsMessage.c_str() : _DEC_WS_923A4929_No_analysis_yet_.c_str(), rPlot, MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			return;
		}
		const auto & vWin = m_spResult->vWindows;
		const bool bCurve = m_ui32Display != MX_D_HEATMAP;
		const bool bHeat = m_ui32Display != MX_D_CURVE;
		const int iCols = std::max<int>( int( rPlot.Width() ), 1 );
		std::vector<float> vMin( iCols, 9.0f ), vMax( iCols, -1.0f );
		std::vector<double> vSum( iCols, 0.0 );
		std::vector<uint32_t> vCnt( iCols, 0 );
		{
			const uint64_t ui64Span = m_ui64View1 - m_ui64View0;
			auto aIt = std::lower_bound( vWin.begin(), vWin.end(), m_ui64View0 > CPeEntropy::MAX_WINDOW ? m_ui64View0 - CPeEntropy::MAX_WINDOW : 0,
				[]( const CPeEntropy::MX_WINDOW &_wWin, uint64_t _ui64V ) { return _wWin.ui64Offset < _ui64V; } );
			for ( ; aIt != vWin.end(); ++aIt ) {
				const uint64_t ui64Mid = aIt->ui64Offset + aIt->ui32Size / 2;
				if ( ui64Mid < m_ui64View0 ) { continue; }
				if ( ui64Mid >= m_ui64View1 ) { break; }
				const int iC = std::min( int( double( ui64Mid - m_ui64View0 ) / double( ui64Span ) * iCols ), iCols - 1 );
				vMin[iC] = std::min( vMin[iC], aIt->fEntropy );
				vMax[iC] = std::max( vMax[iC], aIt->fEntropy );
				vSum[iC] += aIt->fEntropy;
				++vCnt[iC];
			}
		}
		auto fY = [&]( double _dH ) { return rPlot.bottom - int( std::clamp( _dH, 0.0, 8.0 ) / 8.0 * double( rPlot.Height() - 1 ) ) - 1; };
		const int iStripTop = bCurve ? rPlot.bottom + Scale( 6 ) : rPlot.top;
		const int iHeatBottom = bCurve ? iStripTop + (bHeat ? Scale( 12 ) : 0) : rPlot.bottom;
		const int iRegTop = iHeatBottom + Scale( 4 );
		const int iRegBottom = iRegTop + Scale( 16 );

		if ( m_ui64High1 > m_ui64High0 && m_ui64High1 > m_ui64View0 && m_ui64High0 < m_ui64View1 ) {
			LSW_RECT rHigh( std::max<LONG>( OffsetToX( m_ui64High0, rPlot ), rPlot.left ), rPlot.top, std::min<LONG>( std::max( OffsetToX( m_ui64High1, rPlot ), OffsetToX( m_ui64High0, rPlot ) + 2 ), rPlot.right ), iRegBottom );
			::FillRect( _hDc, &rHigh, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crAccent, 0.10 ) ) );
		}
		if ( bCurve ) {
			for ( int I = 0; I <= 8; I += 2 ) {
				const int iY = fY( double( I ) );
				LSW_RECT rGrid( rPlot.left, iY, rPlot.right, iY + 1 );
				::FillRect( _hDc, &rGrid, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.5 ) ) );
				const CSecureWString swsNum = CPeFormat::Dec( uint64_t( I ) );
				Text( _hDc, swsNum.c_str(), LSW_RECT( _rClient.left, iY - iSmall / 2, rPlot.left - Scale( 8 ), iY + iSmall / 2 + 1 ), MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			}
			DashedH( _hDc, rPlot.left, rPlot.right, fY( m_dLow ), ClassColor( CPeEntropy::MX_C_LOW ), Scale( 5 ), Scale( 4 ) );
			DashedH( _hDc, rPlot.left, rPlot.right, fY( m_dHigh ), ClassColor( CPeEntropy::MX_C_HIGH ), Scale( 5 ), Scale( 4 ) );
		}
		if ( m_bBoundaries ) {
			for ( const auto & aReg : m_vRegions ) {
				if ( aReg.ui64Offset <= m_ui64View0 || aReg.ui64Offset >= m_ui64View1 ) { continue; }
				DashedV( _hDc, OffsetToX( aReg.ui64Offset, rPlot ), rPlot.top, iRegBottom, Blend( cColors.crBack, cColors.crSubtle, 0.6 ), Scale( 2 ), Scale( 3 ) );
			}
		}
		if ( bCurve ) {
			HPEN hPen = ::CreatePen( PS_SOLID, std::max( Scale( 2 ) * 3 / 4, 1 ), RGB( 0x5B, 0x9B, 0xD5 ) );
			HPEN hThin = ::CreatePen( PS_SOLID, 1, Blend( cColors.crBack, RGB( 0x5B, 0x9B, 0xD5 ), 0.55 ) );
			if ( hPen && hThin ) {
				HGDIOBJ hOld = ::SelectObject( _hDc, hThin );
				for ( int C = 0; C < iCols; ++C ) {
					if ( vCnt[C] > 1 && vMax[C] - vMin[C] > 0.05f ) {
						::MoveToEx( _hDc, rPlot.left + C, fY( vMax[C] ), NULL );
						::LineTo( _hDc, rPlot.left + C, fY( vMin[C] ) + 1 );
					}
				}
				::SelectObject( _hDc, hPen );
				bool bFirst = true;
				for ( int C = 0; C < iCols; ++C ) {
					if ( !vCnt[C] ) { continue; }
					const int iY = fY( vSum[C] / vCnt[C] );
					if ( bFirst ) {
						::MoveToEx( _hDc, rPlot.left + C, iY, NULL );
						bFirst = false;
					}
					else { ::LineTo( _hDc, rPlot.left + C, iY ); }
				}
				::SelectObject( _hDc, hOld );
			}
			if ( hPen ) { ::DeleteObject( hPen ); }
			if ( hThin ) { ::DeleteObject( hThin ); }
		}
		if ( bHeat ) {
			int iLastClass = -1;
			for ( int C = 0; C < iCols; ++C ) {
				int iClass = iLastClass;
				if ( vCnt[C] ) { iClass = CPeEntropy::Classify( vSum[C] / vCnt[C], m_dLow, m_dHigh ); }
				else {
					const size_t sNear = CPeEntropy::NearestWindow( vWin, XToOffset( rPlot.left + C, rPlot ) );
					if ( sNear != SIZE_MAX ) { iClass = CPeEntropy::Classify( vWin[sNear].fEntropy, m_dLow, m_dHigh ); }
				}
				if ( iClass < 0 ) { continue; }
				iLastClass = iClass;
				LSW_RECT rCol( rPlot.left + C, iStripTop, rPlot.left + C + 1, iHeatBottom );
				::FillRect( _hDc, &rCol, lsw::CBase::BrushCache().Brush( ClassColor( uint8_t( iClass ) ) ) );
			}
		}
		for ( const auto & aReg : m_vRegions ) {
			const uint64_t ui64A = aReg.ui64Offset, ui64B = aReg.ui64Offset + aReg.ui64Size;
			if ( ui64B <= m_ui64View0 || ui64A >= m_ui64View1 ) { continue; }
			const int iX0 = std::max<int>( OffsetToX( ui64A, rPlot ), rPlot.left );
			const int iX1 = std::min<int>( std::max( OffsetToX( ui64B, rPlot ), iX0 + 1 ), rPlot.right );
			const COLORREF crReg = RegionColor( aReg.ui8Kind );
			LSW_RECT rReg( iX0, iRegTop, iX1, iRegBottom );
			FillRoundRect( _hDc, rReg, Scale( 2 ), Blend( cColors.crBack, crReg, 0.35 ), Blend( cColors.crBack, crReg, 0.6 ), iX1 - iX0 > 3 );
			const CSecureWString swsName( aReg.wsName );
			if ( iX1 - iX0 > TextWidth( _hDc, swsName.c_str(), MX_F_SMALL ) + Scale( 8 ) ) {
				Text( _hDc, swsName.c_str(), LSW_RECT( iX0 + Scale( 4 ), iRegTop, iX1 - Scale( 2 ), iRegBottom ), MX_F_SMALL, cColors.crText, uiLine );
			}
		}
		if ( m_sSelected < vWin.size() ) {
			const CPeEntropy::MX_WINDOW & wSel = vWin[m_sSelected];
			const uint64_t ui64Mid = wSel.ui64Offset + wSel.ui32Size / 2;
			if ( ui64Mid >= m_ui64View0 && ui64Mid < m_ui64View1 ) {
				const int iX = OffsetToX( ui64Mid, rPlot );
				DashedV( _hDc, iX, rPlot.top, iRegBottom, cColors.crText, Scale( 2 ), Scale( 2 ) );
				if ( bCurve ) {
					const int iY = fY( wSel.fEntropy );
					LSW_RECT rDot( iX - Scale( 4 ), iY - Scale( 4 ), iX + Scale( 4 ) + 1, iY + Scale( 4 ) + 1 );
					FillRoundRect( _hDc, rDot, Scale( 4 ), cColors.crBack, cColors.crText, true );
				}
			}
		}
		{
			const int iLabY = iRegBottom + Scale( 4 );
			for ( int I = 0; I <= 3; ++I ) {
				const uint64_t ui64Off = m_ui64View0 + (m_ui64View1 - m_ui64View0) / 3 * uint64_t( I );
				const CSecureWString swsOff = CPeFormat::Hex( I == 3 ? m_ui64View1 : ui64Off, 6 );
				const int iTw = TextWidth( _hDc, swsOff.c_str(), MX_F_MONO );
				const int iX = I == 0 ? rPlot.left : (I == 3 ? rPlot.right - iTw : rPlot.left + int( rPlot.Width() ) * I / 3 - iTw / 2);
				Text( _hDc, swsOff.c_str(), LSW_RECT( iX, iLabY, iX + iTw + Scale( 2 ), iLabY + iSmall + Scale( 4 ) ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}
		if ( m_sHover < vWin.size() ) {
			const CPeEntropy::MX_WINDOW & wHov = vWin[m_sHover];
			const CSecureWString swsTip = CPeFormat::Hex( wHov.ui64Offset, 8 ) + CPeFormat::Dot() + Ent( wHov.fEntropy ) + _DEC_WS_7B620FE4__bits_byte + CPeFormat::Dot() + Bytes( wHov.ui32Size );
			const int iTw = TextWidth( _hDc, swsTip.c_str(), MX_F_SMALL ) + Scale( 14 );
			const int iX = OffsetToX( wHov.ui64Offset + wHov.ui32Size / 2, rPlot );
			LSW_RECT rTip( std::clamp<int>( iX + Scale( 10 ), rPlot.left, std::max<int>( rPlot.right - iTw, rPlot.left ) ), rPlot.top + Scale( 2 ), 0, 0 );
			rTip.right = rTip.left + iTw;
			rTip.bottom = rTip.top + iSmall + Scale( 8 );
			FillRoundRect( _hDc, rTip, Scale( 4 ), cColors.crCard, cColors.crBorder, true );
			Text( _hDc, swsTip.c_str(), rTip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}
	}

	/**
	 * Draws the graph into RGB pixels.
	 *
	 * \param _iWidth The width.
	 * \param _iHeight The height.
	 * \param _ui64Start The first file offset to draw.
	 * \param _ui64End The end of the range to draw.
	 * \param _vRgb Receives rows of RGB pixels, top first.
	 * \return Returns true if the graph was drawn.
	 **/
	bool CPeEntropyGraph::Render( int _iWidth, int _iHeight, uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint8_t> &_vRgb ) {
		_vRgb.clear();
		if ( _iWidth <= 0 || _iHeight <= 0 || _iWidth > 8000 || _iHeight > 4000 ) { return false; }
		HDC hScreen = ::GetDC( Wnd() );
		if ( !hScreen ) { return false; }
		HDC hMem = ::CreateCompatibleDC( hScreen );
		BITMAPINFO biInfo = {};
		biInfo.bmiHeader.biSize = sizeof( biInfo.bmiHeader );
		biInfo.bmiHeader.biWidth = _iWidth;
		biInfo.bmiHeader.biHeight = -_iHeight;
		biInfo.bmiHeader.biPlanes = 1;
		biInfo.bmiHeader.biBitCount = 32;
		biInfo.bmiHeader.biCompression = BI_RGB;
		void * pvBits = nullptr;
		HBITMAP hBmp = hMem ? ::CreateDIBSection( hScreen, &biInfo, DIB_RGB_COLORS, &pvBits, NULL, 0 ) : NULL;
		bool bOk = false;
		if ( hMem && hBmp && pvBits ) {
			HGDIOBJ hOld = ::SelectObject( hMem, hBmp );
			const uint64_t ui64V0 = m_ui64View0, ui64V1 = m_ui64View1;
			const size_t sHover = m_sHover;
			m_sHover = SIZE_MAX;
			if ( _ui64End > _ui64Start ) {
				m_ui64View0 = _ui64Start;
				m_ui64View1 = _ui64End;
			}
			const LSW_RECT rAll( 0, 0, _iWidth, _iHeight );
			::FillRect( hMem, &rAll, lsw::CBase::BrushCache().Brush( Colors().crBack ) );
			::SetBkMode( hMem, TRANSPARENT );
			const LSW_RECT rInner( Scale( 12 ), Scale( 10 ), _iWidth - Scale( 12 ), _iHeight - Scale( 6 ) );
			try {
				Draw( hMem, rInner );
			}
			catch ( ... ) {}
			::GdiFlush();
			m_ui64View0 = ui64V0;
			m_ui64View1 = ui64V1;
			m_sHover = sHover;
			try {
				_vRgb.resize( size_t( _iWidth ) * size_t( _iHeight ) * 3 );
				const uint8_t * pui8Src = static_cast<const uint8_t *>(pvBits);
				for ( size_t I = 0; I < size_t( _iWidth ) * size_t( _iHeight ); ++I ) {
					_vRgb[I*3+0] = pui8Src[I*4+2];
					_vRgb[I*3+1] = pui8Src[I*4+1];
					_vRgb[I*3+2] = pui8Src[I*4+0];
				}
				bOk = true;
			}
			catch ( ... ) { _vRgb.clear(); }
			::SelectObject( hMem, hOld );
		}
		if ( hBmp ) { ::DeleteObject( hBmp ); }
		if ( hMem ) { ::DeleteDC( hMem ); }
		::ReleaseDC( Wnd(), hScreen );
		return bOk;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeEntropyGraph::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		m_bDown = true;
		m_bPanning = false;
		m_iDownX = _pCursorPos.x;
		m_ui64DownView0 = m_ui64View0;
		::SetCapture( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONUP.
	 **/
	CWidget::LSW_HANDLED CPeEntropyGraph::LButtonUp( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		if ( !m_bDown ) { return LSW_H_CONTINUE; }
		m_bDown = false;
		if ( ::GetCapture() == Wnd() ) { ::ReleaseCapture(); }
		if ( m_bPanning ) {
			m_bPanning = false;
			return LSW_H_HANDLED;
		}
		if ( m_spResult && m_spResult->vWindows.size() ) {
			const LSW_RECT rPlot = PlotRect( ClientRect() );
			const size_t sWin = CPeEntropy::NearestWindow( m_spResult->vWindows, XToOffset( _pCursorPos.x, rPlot ) );
			if ( sWin != SIZE_MAX ) {
				m_sSelected = sWin;
				::InvalidateRect( Wnd(), NULL, FALSE );
				if ( m_fOnSelect ) { m_fOnSelect( sWin ); }
			}
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeEntropyGraph::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const LSW_RECT rPlot = PlotRect( ClientRect() );
		if ( m_bDown ) {
			const int iDx = _pCursorPos.x - m_iDownX;
			if ( !m_bPanning && std::abs( iDx ) > Scale( 4 ) ) { m_bPanning = true; }
			if ( m_bPanning && m_ui64View1 > m_ui64View0 ) {
				const uint64_t ui64Span = m_ui64View1 - m_ui64View0;
				const double dShift = double( iDx ) / double( std::max<LONG>( rPlot.Width(), 1 ) ) * double( ui64Span );
				const double dStart = double( m_ui64DownView0 ) - dShift;
				const uint64_t ui64Start = dStart <= 0.0 ? 0 : uint64_t( dStart );
				SetView( ui64Start, ui64Start + ui64Span, true );
			}
			return LSW_H_HANDLED;
		}
		size_t sHover = SIZE_MAX;
		if ( m_spResult && m_spResult->vWindows.size() && _pCursorPos.x >= rPlot.left && _pCursorPos.x < rPlot.right ) {
			sHover = CPeEntropy::NearestWindow( m_spResult->vWindows, XToOffset( _pCursorPos.x, rPlot ) );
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
	CWidget::LSW_HANDLED CPeEntropyGraph::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHover != SIZE_MAX ) {
			m_sHover = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSEWHEEL.
	 **/
	CWidget::LSW_HANDLED CPeEntropyGraph::MouseWheel( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) {
		if ( !m_spResult || m_spResult->vWindows.empty() ) { return LSW_H_CONTINUE; }
		const int iDelta = GET_WHEEL_DELTA_WPARAM( _dwVirtKeys );
		if ( !iDelta ) { return LSW_H_HANDLED; }
		POINT ptCursor = { _pCursorPos.x, _pCursorPos.y };
		::ScreenToClient( Wnd(), &ptCursor );
		const LSW_RECT rPlot = PlotRect( ClientRect() );
		const double dNotches = double( iDelta ) / double( WHEEL_DELTA );
		if ( GET_KEYSTATE_WPARAM( _dwVirtKeys ) & MK_SHIFT ) {
			const double dSpan = double( m_ui64View1 - m_ui64View0 );
			const double dStart = double( m_ui64View0 ) - dNotches * dSpan * 0.1;
			const uint64_t ui64Start = dStart <= 0.0 ? 0 : uint64_t( dStart );
			SetView( ui64Start, ui64Start + (m_ui64View1 - m_ui64View0), true );
		}
		else { Zoom( std::pow( 0.8, dNotches ), XToOffset( ptCursor.x, rPlot ) ); }
		return LSW_H_HANDLED;
	}

	/**
	 * WM_CONTEXTMENU.
	 **/
	CWidget::LSW_HANDLED CPeEntropyGraph::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		if ( _iX != -1 || _iY != -1 ) {
			POINT ptCursor = { _iX, _iY };
			::ScreenToClient( Wnd(), &ptCursor );
			const LSW_RECT rPlot = PlotRect( ClientRect() );
			if ( m_spResult && m_spResult->vWindows.size() && ptCursor.x >= rPlot.left && ptCursor.x < rPlot.right ) {
				const size_t sWin = CPeEntropy::NearestWindow( m_spResult->vWindows, XToOffset( ptCursor.x, rPlot ) );
				if ( sWin != SIZE_MAX && sWin != m_sSelected ) {
					m_sSelected = sWin;
					::InvalidateRect( Wnd(), NULL, FALSE );
					if ( m_fOnSelect ) { m_fOnSelect( sWin ); }
				}
			}
		}
		if ( m_fOnContextMenu ) { m_fOnContextMenu( _iX, _iY ); }
		return LSW_H_HANDLED;
	}

	// == CPeByteHistogram.
	/**
	 * Sets the histogram.
	 *
	 * \param _hHistogram The histogram.
	 * \param _bLog True for a logarithmic scale.
	 **/
	void CPeByteHistogram::SetHistogram( const CPeEntropy::MX_HISTOGRAM &_hHistogram, bool _bLog ) {
		m_hHistogram = _hHistogram;
		m_bLog = _bLog;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the plot rectangle.
	 *
	 * \param _rClient The client rectangle.
	 * \return Returns the area of the bars.
	 **/
	LSW_RECT CPeByteHistogram::PlotRect( const LSW_RECT &_rClient ) const {
		const int iSmall = FontHeight( MX_F_SMALL );
		return LSW_RECT( _rClient.left + Scale( 4 ), _rClient.top + iSmall + Scale( 10 ), _rClient.right - Scale( 4 ), _rClient.bottom - iSmall - Scale( 8 ) );
	}

	/**
	 * Draws the control.
	 **/
	void CPeByteHistogram::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iSmall = FontHeight( MX_F_SMALL );
		const LSW_RECT rPlot = PlotRect( _rClient );
		if ( !m_hHistogram.ui64Total ) {
			Text( _hDc, _DEC_WS_CEFA349D_No_bytes_to_show_.c_str(), rPlot, MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			return;
		}
		uint64_t ui64Peak = 1;
		for ( auto aC : m_hHistogram.ui64Counts ) { ui64Peak = std::max( ui64Peak, aC ); }
		auto fH = [&]( uint64_t _ui64C ) {
			if ( !_ui64C ) { return 0.0; }
			if ( m_bLog ) { return std::log10( double( _ui64C ) + 1.0 ) / std::log10( double( ui64Peak ) + 1.0 ); }
			return double( _ui64C ) / double( ui64Peak );
		};
		LSW_RECT rBase( rPlot.left, rPlot.bottom, rPlot.right, rPlot.bottom + 1 );
		::FillRect( _hDc, &rBase, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		const double dBar = double( rPlot.Width() ) / 256.0;
		const COLORREF crBar = RGB( 0x5B, 0x9B, 0xD5 );
		for ( int B = 0; B < 256; ++B ) {
			const uint64_t ui64C = m_hHistogram.ui64Counts[B];
			if ( !ui64C ) { continue; }
			const int iX0 = rPlot.left + int( dBar * B );
			const int iX1 = std::max<int>( int( rPlot.left ) + int( dBar * (B + 1) ) - (dBar >= 3.0 ? 1 : 0), iX0 + 1 );
			const int iTop = rPlot.bottom - std::max( int( fH( ui64C ) * double( rPlot.Height() ) ), 1 );
			LSW_RECT rBar( iX0, iTop, iX1, rPlot.bottom );
			::FillRect( _hDc, &rBar, lsw::CBase::BrushCache().Brush( B == m_iHover ? cColors.crAccent : crBar ) );
		}
		const int iLabY = rPlot.bottom + Scale( 4 );
		for ( int B : { 0x00, 0x40, 0x80, 0xC0, 0xFF } ) {
			const CSecureWString swsLab = CPeFormat::Hex( uint64_t( B ), 2 );
			const int iTw = TextWidth( _hDc, swsLab.c_str(), MX_F_SMALL );
			const int iX = std::clamp<int>( rPlot.left + int( dBar * (B + 0.5) ) - iTw / 2, rPlot.left, rPlot.right - iTw );
			Text( _hDc, swsLab.c_str(), LSW_RECT( iX, iLabY, iX + iTw + Scale( 2 ), iLabY + iSmall + Scale( 2 ) ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		}
		CSecureWString swsTop;
		if ( m_iHover >= 0 && m_iHover < 256 ) {
			const uint64_t ui64C = m_hHistogram.ui64Counts[m_iHover];
			swsTop = CPeFormat::Hex( uint64_t( m_iHover ), 2 );
			if ( m_iHover >= 0x20 && m_iHover < 0x7F ) { swsTop += CSecureWString( std::wstring( { L' ', wchar_t( 0x201C ), wchar_t( m_iHover ), wchar_t( 0x201D ) } ) ); }
			swsTop += CPeFormat::Dot() + CPeFormat::Dec( ui64C ) + _DEC_WS_37673D57__occurrences + CPeFormat::Dot() + Percent( ui64C, m_hHistogram.ui64Total );
		}
		else { swsTop = (m_bLog ? _DEC_WS_68719414_Logarithmic_scale : _DEC_WS_F681D203_Linear_scale) + CPeFormat::Dot() + _DEC_WS_C77A2350_peak_ + CPeFormat::Dec( ui64Peak ); }
		Text( _hDc, swsTop.c_str(), LSW_RECT( _rClient.left + Scale( 4 ), _rClient.top, _rClient.right - Scale( 4 ), _rClient.top + iSmall + Scale( 6 ) ), MX_F_SMALL, cColors.crSubtle,
			DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
	}

	/**
	 * WM_MOUSEMOVE.
	 **/
	CWidget::LSW_HANDLED CPeByteHistogram::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const LSW_RECT rPlot = PlotRect( ClientRect() );
		int iHover = -1;
		if ( _pCursorPos.x >= rPlot.left && _pCursorPos.x < rPlot.right && rPlot.Width() > 0 ) {
			iHover = std::clamp( int( double( _pCursorPos.x - rPlot.left ) * 256.0 / double( rPlot.Width() ) ), 0, 255 );
		}
		if ( iHover != m_iHover ) {
			m_iHover = iHover;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_MOUSELEAVE.
	 **/
	CWidget::LSW_HANDLED CPeByteHistogram::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_iHover != -1 ) {
			m_iHover = -1;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	// == CPeEntropyPage.
	CPeEntropyPage::~CPeEntropyPage() {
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
	bool CPeEntropyPage::SetPeObject( const CPeObject * _poPeObject ) {
		StopJob();
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_vRegions = CPeEntropy::BuildRegions( (*m_ppoPeObject) );
			m_ui32StatsWindow = 0;
			m_ui32StatsDiv = 0;
			m_bFileKnown = false;
			m_spResult.reset();
			m_vRuns.clear();
			m_vShownRuns.clear();
			m_sSelWindow = SIZE_MAX;
			m_sSelRegion = SIZE_MAX;
			m_sSelRun = SIZE_MAX;
			m_sBytesWindow = SIZE_MAX;
			m_vWindowBytes.clear();
			m_sScope = 0;
			m_ui64CustomStart = 0;
			m_ui64CustomSize = std::min<uint64_t>( m_ppoPeObject->FileSize(), 0x10000 );
			m_bStarted = false;
			if ( !m_pegGraph && !CreateChildren() ) { return false; }
			FillScopes();
			m_pegGraph->SetMessage( _DEC_WS_AE6747F4_Open_this_page_to_analyze_the_file_ );
			UpdateAll();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Starts the first analysis if it has not run yet.
	 **/
	void CPeEntropyPage::EnsureAnalyzed() {
		if ( m_bStarted || !m_ppoPeObject ) { return; }
		m_bStarted = true;
		StartAnalysis();
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selection or the running analysis.
	 **/
	CSecureWString CPeEntropyPage::StatusText() const {
		if ( m_spJob ) {
			const uint64_t ui64Done = std::min( m_spJob->aui64Progress.load(), m_spJob->ui64Total );
			return _DEC_WS_EBDB1540_Calculating_entropy + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Fixed( m_spJob->ui64Total ? double( ui64Done ) * 100.0 / double( m_spJob->ui64Total ) : 0.0, 0 ) + _DEC_WS_99063BCA__;
		}
		if ( !m_spResult || !m_spResult->bOk ) { return _DEC_WS_ED58723B_Entropy_not_calculated; }
		CSecureWString swsRet = CPeFormat::Dec( m_spResult->vWindows.size() ) + _DEC_WS_E2DFE7DA__windows + CPeFormat::Dot() + _DEC_WS_CAA8E636_scope_H_ + Ent( m_spResult->dScope );
		if ( m_sSelWindow < m_spResult->vWindows.size() ) {
			const E::MX_WINDOW & wWin = m_spResult->vWindows[m_sSelWindow];
			swsRet += CPeFormat::Dot() + CPeFormat::Hex( wWin.ui64Offset, 8 ) + CPeFormat::Dot() + Ent( wWin.fEntropy ) + _DEC_WS_7B620FE4__bits_byte + CPeFormat::Dot() + RegionName( wWin.ui64Offset, wWin.ui32Size );
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary and the region statistics.
	 **/
	CSecureWString CPeEntropyPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_31A8F9E1_Entropy;
		AppendCrLf( swsRet );
		if ( !m_spResult || !m_spResult->bOk ) {
			swsRet += _DEC_WS_497C2F79_Not_calculated_;
			AppendCrLf( swsRet );
			return swsRet;
		}
		E::MX_EXPORT eExport;
		eExport.ui32Format = E::MX_EF_TEXT;
		eExport.ui32Include = E::MX_EI_SUMMARY | E::MX_EI_PARAMETERS | E::MX_EI_REGIONS | E::MX_EI_HIGH | E::MX_EI_LOW;
		E::MX_EXPORT_SOURCE esSource;
		esSource.wsFile = m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring();
		esSource.ui64FileSize = m_ppoPeObject ? m_ppoPeObject->FileSize() : 0;
		esSource.prResult = m_spResult.get();
		esSource.pvRegions = &m_vRegions;
		esSource.dLow = m_dLow;
		esSource.dHigh = m_dHigh;
		esSource.ui64RangeStart = m_spResult->pParams.ui64Start;
		esSource.ui64RangeEnd = m_spResult->pParams.ui64Start + m_spResult->pParams.ui64Size;
		esSource.wsRangeName = m_sScope < m_vScopes.size() ? std::wstring( m_vScopes[m_sScope].swsName ) : std::wstring();
		swsRet += CSecureWString( E::ExportText( eExport, esSource ) );
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeEntropyPage::CreateChildren() {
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
		auto fCombo = [&]( WORD _wId ) { return fNative( LSW_LT_COMBOBOX, _wId, CBS_DROPDOWNLIST | WS_VSCROLL, 0 ); };
		auto fEdit = [&]( WORD _wId, const CSecureWString &_swsText ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_EDIT, _wId, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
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

		m_pwExport = fButton( MX_CI_EXPORT, _DEC_WS_50D1D2E3_Export_Analysis + Ellipsis() );
		m_pwScope = fCombo( MX_CI_SCOPE );
		m_pwWindow = fCombo( MX_CI_WINDOW );
		m_pwStride = fCombo( MX_CI_STRIDE );
		m_pwStart = fEdit( MX_CI_START, _DEC_WS_1A15FFD0_0x0 );
		m_pwLength = fEdit( MX_CI_LENGTH, _DEC_WS_63E07FD8_0x10000 );
		m_pwApply = fButton( MX_CI_APPLY, _DEC_WS_17D796E4_Apply_Range );
		m_pwLow = fEdit( MX_CI_LOW, _DEC_WS_F570D16C_2_0 );
		m_pwHigh = fEdit( MX_CI_HIGH, _DEC_WS_83D1E708_7_5 );
		m_pwDisplay = fCombo( MX_CI_DISPLAY );
		m_pwBoundaries = fCheck( MX_CI_BOUNDARIES, _DEC_WS_8864CE41_Region_boundaries, m_bBoundaries );
		if ( !m_pwExport || !m_pwScope || !m_pwWindow || !m_pwStride || !m_pwStart || !m_pwLength || !m_pwApply || !m_pwLow || !m_pwHigh || !m_pwDisplay || !m_pwBoundaries ) { return false; }
		{
			std::vector<CSecureWString> vSizes;
			for ( uint32_t ui32S = 256; ui32S <= CPeEntropy::MAX_WINDOW; ui32S <<= 1 ) { vSizes.push_back( WindowSizeName( ui32S ) ); }
			fItems( m_pwWindow, vSizes, 2 );
		}
		fItems( m_pwStride, { _DEC_WS_18339898_100___non_overlapping_, _DEC_WS_3D155C87_50___half_window_, _DEC_WS_A6029C07_25___quarter_window_ }, 1 );
		fItems( m_pwDisplay, { _DEC_WS_28C9E366_Curve___heatmap, _DEC_WS_129F4A79_Entropy_curve, _DEC_WS_9E526016_Heatmap }, 0 );

		m_pegGraph = new( std::nothrow ) CPeEntropyGraph( ChildLayout( MX_CI_GRAPH, WS_TABSTOP ), this );
		if ( !m_pegGraph ) { return false; }
		m_pegGraph->SetOnSelect( [this]( size_t _sWin ) { SelectWindow( _sWin, false ); } );
		m_pegGraph->SetOnView( [this]() {
			UpdateButtons();
			::InvalidateRect( Wnd(), NULL, FALSE );
		} );
		m_pegGraph->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				GraphMenu( _iX, _iY );
			}
			catch ( ... ) {}
		} );
		{
			const CSecureWString swsTexts[6] = { CSecureWString( 1, wchar_t( 0x2039 ) ), CSecureWString( 1, wchar_t( 0x203A ) ), _DEC_WS_82B9E5B9_Zoom_In, _DEC_WS_9AEE5F4D_Zoom_Out, _DEC_WS_D4E1665C_Reset_Zoom, _DEC_WS_6F3C5572_Window_in_Hex };
			for ( size_t I = 0; I < 6; ++I ) {
				m_pwGraphButtons[I] = fButton( WORD( MX_CI_PREV + I ), swsTexts[I] );
				if ( !m_pwGraphButtons[I] ) { return false; }
			}
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_6DDA406F_Regions, _DEC_WS_B17C840A_High___Low_Regions, _DEC_WS_B2048621_Byte_Distribution, _DEC_WS_E207CFF0_Selected_Window } );
		m_ptsTabs->SetSelected( MX_T_REGIONS, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateAll();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_pwGaps = fCheck( MX_CI_GAPS, _DEC_WS_9242629A_Show_unassigned_gaps, m_bGaps );
		m_ptRegions = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_REGIONS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_pwGaps || !m_ptRegions ) { return false; }
		fColumns( m_ptRegions, { _DEC_WS_08CEF440_Region, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_57F28B54_Size, _DEC_WS_31A8F9E1_Entropy, _DEC_WS_99365B30_Min, _DEC_WS_D0CA408E_Mean, _DEC_WS_A53B6469_Max, _DEC_WS_2CECF817_Type }, { 180, 110, 100, 80, 70, 70, 70, 110 }, 0, { 1 } );
		m_ptRegions->SetSortable( true );
		m_ptRegions->SetMultiSelect( true );
		m_ptRegions->SetEmptyText( _DEC_WS_BA0CE41D_There_are_no_regions_to_show_ );
		m_ptRegions->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelRegion = size_t( _ui32Id );
			try {
				UpdateAll();
			}
			catch ( ... ) {}
			Layout();
		} );
		m_ptRegions->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelRegion = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_REGION_IN_HEX, nullptr );
		} );
		m_ptRegions->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return TableMenu( m_ptRegions, _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		{
			const CSecureWString swsTexts[3] = { _DEC_WS_914AB88F_Analyze_Region, _DEC_WS_9A5E34D5_Region_in_Hex, _DEC_WS_E97C3813_Go_to_Section };
			for ( size_t I = 0; I < 3; ++I ) {
				m_pwRegionButtons[I] = fButton( WORD( MX_CI_ANALYZE_REGION + I ), swsTexts[I] );
				if ( !m_pwRegionButtons[I] ) { return false; }
			}
		}

		m_pwClass = fCombo( MX_CI_CLASS );
		m_ptRuns = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_RUNS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwRunButtons[0] = fButton( MX_CI_ZOOM_RUN, _DEC_WS_6A6A9275_Zoom_to_Run );
		m_pwRunButtons[1] = fButton( MX_CI_RUN_IN_HEX, _DEC_WS_7F95B198_Run_in_Hex );
		m_ptInterpretation = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_INTERPRETATION, WS_TABSTOP ), this );
		if ( !m_pwClass || !m_ptRuns || !m_pwRunButtons[0] || !m_pwRunButtons[1] || !m_ptInterpretation ) { return false; }
		fItems( m_pwClass, { _DEC_WS_F5A30744_High_and_low, _DEC_WS_28ACEE3C_High_entropy, _DEC_WS_99F4B670_Low_entropy }, m_ui32RunFilter );
		fColumns( m_ptRuns, { _DEC_WS_2C8A369B_Class, _DEC_WS_5EB87A8B_Start, _DEC_WS_44FD9BA2_End__exclusive_, _DEC_WS_06D19B84_Length, _DEC_WS_2C5ABC07_Windows, _DEC_WS_D0CA408E_Mean, _DEC_WS_8397F52E_PE_Region }, { 80, 110, 120, 100, 80, 70, 160 }, 6, { 1, 2 } );
		m_ptRuns->SetSortable( true );
		m_ptRuns->SetMultiSelect( true );
		m_ptRuns->SetEmptyText( _DEC_WS_9AFACF05_No_windows_reach_either_threshold_ );
		m_ptRuns->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelRun = size_t( _ui32Id );
			try {
				UpdateAll();
			}
			catch ( ... ) {}
			Layout();
		} );
		m_ptRuns->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelRun = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_ZOOM_RUN, nullptr );
		} );
		m_ptRuns->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return TableMenu( m_ptRuns, _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		fColumns( m_ptInterpretation, { _DEC_WS_8DEDEE96_High_entropy_may_indicate, _DEC_WS_33E43652_Low_entropy_may_indicate }, { 300, 300 }, 1, {} );
		m_ptInterpretation->SetSortable( false );
		{
			const CSecureWString swsHigh[6] = { _DEC_WS_63C25ADF_Compressed_resources, _DEC_WS_CC4EBCE7_Encrypted_data, _DEC_WS_31926DC3_Random_data, _DEC_WS_306D791C_Packed_executable_content, _DEC_WS_10E9EDCF_Embedded_compressed_files, _DEC_WS_C32FD2A5_Cryptographic_signatures };
			const CSecureWString swsLow[6] = { _DEC_WS_AAE9F910_Zero_filled_data, _DEC_WS_30D4CC6E_Alignment_padding, _DEC_WS_27E8E7E4_Repeated_byte_patterns, _DEC_WS_371658AD_Sparse_lookup_tables, _DEC_WS_EA34602A_Highly_repetitive_structures, _DEC_WS_0BEF12B9_Unused_space };
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < 6; ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				rRow.vCells = { swsHigh[I], swsLow[I] };
				rRow.vColors = { RGB( 0xE0, 0x8A, 0x3C ), RGB( 0x3F, 0xA6, 0x6B ) };
				vRows.push_back( rRow );
			}
			m_ptInterpretation->SetRows( vRows );
		}

		m_pwDistOf = fCombo( MX_CI_DIST_OF );
		m_pbhHistogram = new( std::nothrow ) CPeByteHistogram( ChildLayout( MX_CI_HISTOGRAM ), this );
		m_pwLog = fCheck( MX_CI_LOG, _DEC_WS_68719414_Logarithmic_scale, m_bLog );
		m_ppgStats = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_STATS ), this );
		m_ptTop = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TOP, WS_TABSTOP ), this );
		if ( !m_pwDistOf || !m_pbhHistogram || !m_pwLog || !m_ppgStats || !m_ptTop ) { return false; }
		fItems( m_pwDistOf, { _DEC_WS_E5ABCAC6_Selected_window, _DEC_WS_612DC26D_Selected_region, _DEC_WS_00561AAA_Analysis_scope }, m_ui32DistSource );
		fColumns( m_ptTop, { _DEC_WS_3DF23550_Byte, _DEC_WS_44186B66_Count, _DEC_WS_A48E3AB0_Frequency }, { 90, 120, 100 }, 2, { 0 } );
		m_ptTop->SetSortable( false );

		m_ppgWindow = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_WINDOW_GRID ), this );
		m_ptHex = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_HEX_PREVIEW, WS_TABSTOP ), this );
		m_pwWindowButtons[0] = fButton( MX_CI_WINDOW_IN_HEX_2, _DEC_WS_6F3C5572_Window_in_Hex );
		m_pwWindowButtons[1] = fButton( MX_CI_VIEW_DIST, _DEC_WS_4A3FBA6B_View_Distribution );
		if ( !m_ppgWindow || !m_ptHex || !m_pwWindowButtons[0] || !m_pwWindowButtons[1] ) { return false; }
		fColumns( m_ptHex, { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_70586CCA_Bytes, _DEC_WS_266E1849_ASCII }, { 100, 380, 150 }, 1, { 0, 1, 2 } );
		m_ptHex->SetSortable( false );
		m_ptHex->SetEmptyText( _DEC_WS_9AAC0CC8_Select_a_window_on_the_graph_ );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeEntropyPage::Layout() {
		if ( !m_pegGraph || !m_ptsTabs || !m_pwWindowButtons[1] ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		m_vLabels.clear();
		HDC hDc = ::GetDC( Wnd() );
		auto fTextW = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 300 );
		HDWP hDwp = ::BeginDeferWindowPos( 48 );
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
			int iH = iSmallH;
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( MX_F_SMALL ) );
				RECT rCalc = { 0, 0, _iW, 10 };
				::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
				iH = std::max( int( rCalc.bottom - rCalc.top ), iSmallH );
			}
			fLabel( _iX, _iY, _iW, iH, _swsText, MX_F_SMALL, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			_iY += iH + Scale( 6 );
		};
		struct MX_FLOW {
			CSecureWString												swsLabel;
			CWidget *													pwControl;
			int															iW;
			bool														bButton;
		};
		auto fFlow = [&]( int _iLeft, int _iRight, int _iTop, const std::vector<MX_FLOW> &_vItems ) {
			int iX = _iLeft, iY = _iTop;
			for ( const auto & aItem : _vItems ) {
				const int iLabW = aItem.swsLabel.size() ? fTextW( aItem.swsLabel, MX_F_NORMAL ) + Scale( 8 ) : 0;
				const int iNeed = iLabW + aItem.iW;
				if ( iX > _iLeft && iX + iNeed > _iRight ) {
					iX = _iLeft;
					iY += std::max( m_iCtrlH, iButtonH ) + Scale( 8 );
				}
				if ( iLabW ) {
					fLabel( iX, iY, iLabW, m_iCtrlH, aItem.swsLabel, MX_F_NORMAL, cColors.crText, 0 );
					iX += iLabW;
				}
				const bool bCombo = !aItem.bButton && aItem.pwControl && aItem.pwControl->Wnd() && (aItem.pwControl == m_pwScope || aItem.pwControl == m_pwWindow || aItem.pwControl == m_pwStride ||
					aItem.pwControl == m_pwDisplay || aItem.pwControl == m_pwClass || aItem.pwControl == m_pwDistOf);
				fPlace( aItem.pwControl, iX, aItem.bButton ? iY - (iButtonH - m_iCtrlH) / 2 : iY, aItem.iW, bCombo ? iDrop : (aItem.bButton ? iButtonH : m_iCtrlH) );
				iX += aItem.iW + Scale( 16 );
			}
			return iY + std::max( m_iCtrlH, iButtonH );
		};
		auto fCheckW = [&]( CWidget * _pwCheck ) { return _pwCheck ? fTextW( CSecureWString( ControlText( _pwCheck ) ), MX_F_NORMAL ) + Scale( 26 ) : 0; };

		{
			const int iW = ButtonWidth( m_pwExport );
			const int iTitleH = FontHeight( MX_F_TITLE );
			fPlace( m_pwExport, iMargin + iWidth - iW, Scale( 20 ) + (iTitleH - iButtonH) / 2, iW, iButtonH );
		}
		int iY = iSummaryBottom + Scale( 14 );
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const bool bCustom = m_sScope < m_vScopes.size() && m_vScopes[m_sScope].ui32Kind == MX_SK_CUSTOM;
			std::vector<MX_FLOW> vRow1 = {
				{ _DEC_WS_0C781F32_Scope_, m_pwScope, Scale( 220 ), false },
				{ _DEC_WS_235A4533_Window_, m_pwWindow, Scale( 100 ), false },
				{ _DEC_WS_4B864D09_Stride_, m_pwStride, Scale( 200 ), false },
			};
			if ( bCustom ) {
				vRow1.push_back( { _DEC_WS_6E3AD4ED_Start_, m_pwStart, Scale( 130 ), false } );
				vRow1.push_back( { _DEC_WS_FEDDA09D_Length_, m_pwLength, Scale( 130 ), false } );
				vRow1.push_back( { CSecureWString(), m_pwApply, ButtonWidth( m_pwApply ), true } );
			}
			fShow( m_pwStart, bCustom );
			fShow( m_pwLength, bCustom );
			fShow( m_pwApply, bCustom );
			int iRow = fFlow( iLeft, iRight, iY + iPad, vRow1 ) + Scale( 10 );
			const std::vector<MX_FLOW> vRow2 = {
				{ CSecureWString( _DEC_WS_E81D7B7D_Low_ ) + CSecureWString( 1, wchar_t( 0x2264 ) ), m_pwLow, Scale( 64 ), false },
				{ CSecureWString( _DEC_WS_335D40DE_High_ ) + CSecureWString( 1, wchar_t( 0x2265 ) ), m_pwHigh, Scale( 64 ), false },
				{ _DEC_WS_A2AB7749_Display_, m_pwDisplay, Scale( 170 ), false },
				{ CSecureWString(), m_pwBoundaries, fCheckW( m_pwBoundaries ), false },
			};
			iRow = fFlow( iLeft, iRight, iRow, vRow2 );
			m_rToolCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + iPad );
			iY = m_rToolCard.bottom + iGap;
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iGraphH = CPeEntropyGraph::PreferredHeight( m_ui32Display );
			fPlace( m_pegGraph, iLeft, iY + iPad, iRight - iLeft, iGraphH );
			int iRow = iY + iPad + iGraphH + Scale( 10 );
			int iBX = iRight;
			for ( size_t I = 5; I-- > 0; ) {
				const int iW = I < 2 ? Scale( 30 ) : ButtonWidth( m_pwGraphButtons[I] );
				iBX -= iW;
				fPlace( m_pwGraphButtons[I], iBX, iRow, iW, iButtonH );
				iBX -= Scale( 6 );
			}
			CSecureWString swsSel;
			if ( m_spResult && m_sSelWindow < m_spResult->vWindows.size() ) {
				const E::MX_WINDOW & wWin = m_spResult->vWindows[m_sSelWindow];
				swsSel = CPeFormat::Hex( wWin.ui64Offset, 8 ) + EnDash() + CPeFormat::Hex( wWin.ui64Offset + wWin.ui32Size, 8 ) + CPeFormat::Dot() + Ent( wWin.fEntropy ) + _DEC_WS_7B620FE4__bits_byte +
					CPeFormat::Dot() + RegionName( wWin.ui64Offset, wWin.ui32Size ) + CPeFormat::Dot() + Bytes( wWin.ui32Size );
			}
			fLabel( iLeft, iRow, std::max( iBX - iLeft - Scale( 8 ), 0 ), iButtonH, swsSel, MX_F_MONO, cColors.crText, 0 );
			iRow += iButtonH + Scale( 8 );
			const int iHexW = ButtonWidth( m_pwGraphButtons[5] );
			fPlace( m_pwGraphButtons[5], iRight - iHexW, iRow, iHexW, iButtonH );
			CSecureWString swsHint = m_swsMessage.size() ? m_swsMessage : _DEC_WS_C359BBDA_Click_the_graph_to_select_a_window___Use_the_mouse_wheel_to_zoom__Shift_wheel_or_drag_to_pan_;
			COLORREF crHint = m_swsMessage.size() ? (m_bMessageError ? cColors.crWarning : cColors.crGood) : cColors.crSubtle;
			if ( m_swsMessage.empty() && m_spResult && m_spResult->bStrideRaised ) {
				swsHint = _DEC_WS_3145D6AF_The_stride_was_enlarged_to_ + Bytes( m_spResult->ui32Stride ) + _DEC_WS_ECDFC2BD__to_keep_the_number_of_windows_manageable__choose_a_larger_window_or_a_smaller_scope_for_overlapping_windows_;
				crHint = cColors.crWarning;
			}
			fLabel( iLeft, iRow, std::max( iRight - iHexW - iLeft - Scale( 12 ), 0 ), iButtonH, swsHint, MX_F_SMALL, crHint, 0 );
			iRow += iButtonH;
			m_rGraphCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + iPad );
			iY = m_rGraphCard.bottom + iGap;
		}

		const size_t sTab = m_ptsTabs->Selected();
		struct MX_TAB_CONTROLS {
			size_t														sTab;
			std::vector<CWidget *>										vControls;
		};
		const MX_TAB_CONTROLS tcTabs[] = {
			{ MX_T_REGIONS, { m_pwGaps, m_ptRegions, m_pwRegionButtons[0], m_pwRegionButtons[1], m_pwRegionButtons[2] } },
			{ MX_T_RUNS, { m_pwClass, m_ptRuns, m_pwRunButtons[0], m_pwRunButtons[1], m_ptInterpretation } },
			{ MX_T_DISTRIBUTION, { m_pwDistOf, m_pbhHistogram, m_pwLog, m_ppgStats, m_ptTop } },
			{ MX_T_WINDOW, { m_ppgWindow, m_ptHex, m_pwWindowButtons[0], m_pwWindowButtons[1] } },
		};
		for ( auto & aTab : tcTabs ) {
			for ( auto aControl : aTab.vControls ) { fShow( aControl, aTab.sTab == sTab ); }
		}
		{
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iInner = iRight - iLeft;
			fPlace( m_ptsTabs, iLeft, iY + iPad, iInner, CPeTabStrip::PreferredHeight() );
			int iTop = iY + iPad + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iBottom = iTop;
			const bool bTwo = iInner >= Scale( 700 );
			const int iColGap = Scale( 24 );
			const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
			switch ( sTab ) {
				case MX_T_REGIONS : {
					fPlace( m_pwGaps, iLeft, iTop, fCheckW( m_pwGaps ), m_iCtrlH );
					const CSecureWString swsNote = _DEC_WS_FF964E7F_Section_local_windows + CPeFormat::Dot() + CPeFormat::Dec( m_ui32StatsWindow ? m_ui32StatsWindow : m_ui32Window ) + _DEC_WS_DAC9328C__B_nominal;
					const int iNoteW = fTextW( swsNote, MX_F_SMALL ) + Scale( 4 );
					fLabel( iRight - iNoteW, iTop, iNoteW, m_iCtrlH, swsNote, MX_F_SMALL, cColors.crSubtle, 0 );
					int iNext = iTop + m_iCtrlH + Scale( 10 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRegions->RowCount(), 4, 14 ) );
					fPlace( m_ptRegions, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 10 );
					int iBX = iRight;
					for ( size_t I = 3; I-- > 0; ) {
						const int iW = ButtonWidth( m_pwRegionButtons[I] );
						iBX -= iW;
						fPlace( m_pwRegionButtons[I], iBX, iNext, iW, iButtonH );
						iBX -= Scale( 8 );
					}
					const CSecureWString swsSel = m_sSelRegion < m_vRegions.size() ? (_DEC_WS_2644E6E7_Selected__ + CSecureWString( m_vRegions[m_sSelRegion].wsName )) : _DEC_WS_75440695_No_region_selected;
					fLabel( iLeft, iNext, std::max( iBX - iLeft, 0 ), iButtonH, swsSel, MX_F_SMALL, cColors.crSubtle, 0 );
					iNext += iButtonH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_A6CF0EC1_Entropy_is_calculated_from_each_region___s_whole_histogram___Min__mean__and_max_describe_windows_calculated_independently_within_each_region__so_a_region_made_of_several_uniform_but_different_blocks_can_have_a_high_entropy_and_a_low_mean_, cColors.crSubtle );
					iBottom = iNext;
					break;
				}
				case MX_T_RUNS : {
					const int iRowEnd = fFlow( iLeft, iRight, iTop, { { _DEC_WS_73FFF6C5_Class_, m_pwClass, Scale( 170 ), false } } );
					int iNext = iRowEnd + Scale( 10 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRuns->RowCount(), 3, 12 ) );
					fPlace( m_ptRuns, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 10 );
					int iBX = iRight;
					for ( size_t I = 2; I-- > 0; ) {
						const int iW = ButtonWidth( m_pwRunButtons[I] );
						iBX -= iW;
						fPlace( m_pwRunButtons[I], iBX, iNext, iW, iButtonH );
						iBX -= Scale( 8 );
					}
					const CSecureWString swsCount = CPeFormat::Dec( m_vShownRuns.size() ) + (m_vShownRuns.size() == 1 ? _DEC_WS_2E410DF0__run : _DEC_WS_A69D7C1A__runs) + CPeFormat::Dot() + _DEC_WS_482FD443_low_ +
						CSecureWString( 1, wchar_t( 0x2264 ) ) + _DEC_WS_E96CCF45__ + Ent( m_dLow ) + _DEC_WS_A6631167___high_ + CSecureWString( 1, wchar_t( 0x2265 ) ) + _DEC_WS_E96CCF45__ + Ent( m_dHigh );
					fLabel( iLeft, iNext, std::max( iBX - iLeft, 0 ), iButtonH, swsCount, MX_F_SMALL, cColors.crSubtle, 0 );
					iNext += iButtonH + Scale( 14 );
					fLabel( iLeft, iNext, iInner, FontHeight( MX_F_BOLD ), _DEC_WS_26BFA9CF_Interpretation, MX_F_BOLD, cColors.crText, 0 );
					iNext += FontHeight( MX_F_BOLD ) + Scale( 6 );
					const int iInterpH = CPeTable::HeightForRows( 6 );
					fPlace( m_ptInterpretation, iLeft, iNext, iInner, iInterpH );
					iNext += iInterpH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_F1A72C34_Adjacent_qualifying_windows_are_combined__with_overlapping_windows_the_boundaries_are_approximate___Neither_classification_alone_shows_that_a_file_contains_malware__is_encrypted__or_is_packed_, cColors.crSubtle );
					iBottom = iNext;
					break;
				}
				case MX_T_DISTRIBUTION : {
					const int iRowEnd = fFlow( iLeft, iRight, iTop, { { _DEC_WS_BDB31266_Distribution_of_, m_pwDistOf, Scale( 180 ), false } } );
					const int iLogW = fCheckW( m_pwLog );
					fPlace( m_pwLog, iRight - iLogW, iTop, iLogW, m_iCtrlH );
					int iNext = iRowEnd + Scale( 10 );
					const int iHistH = Scale( 190 );
					fPlace( m_pbhHistogram, iLeft, iNext, iInner, iHistH );
					iNext += iHistH + Scale( 14 );
					const int iGridH = std::max( m_ppgStats->PreferredHeight( iColW ), Scale( 24 ) );
					fPlace( m_ppgStats, iLeft, iNext, iColW, iGridH );
					const int iTopX = bTwo ? iLeft + iColW + iColGap : iLeft;
					int iTopY = bTwo ? iNext : iNext + iGridH + Scale( 14 );
					fLabel( iTopX, iTopY, iColW, FontHeight( MX_F_BOLD ), _DEC_WS_8F0C6BAF_Most_frequent_bytes, MX_F_BOLD, cColors.crText, 0 );
					iTopY += FontHeight( MX_F_BOLD ) + Scale( 6 );
					const int iTopH = CPeTable::HeightForRows( 6 );
					fPlace( m_ptTop, iTopX, iTopY, iColW, iTopH );
					iBottom = std::max( iNext + iGridH, iTopY + iTopH );
					break;
				}
				default : {
					const int iGridH = std::max( m_ppgWindow->PreferredHeight( iColW ), Scale( 24 ) );
					fPlace( m_ppgWindow, iLeft, iTop, iColW, iGridH );
					const int iHexX = bTwo ? iLeft + iColW + iColGap : iLeft;
					int iHexY = bTwo ? iTop : iTop + iGridH + Scale( 14 );
					fLabel( iHexX, iHexY, iColW, FontHeight( MX_F_BOLD ), _DEC_WS_8A93DE24_Hex_preview__first_64_bytes_, MX_F_BOLD, cColors.crText, 0 );
					iHexY += FontHeight( MX_F_BOLD ) + Scale( 6 );
					const int iHexH = CPeTable::HeightForRows( 4 );
					fPlace( m_ptHex, iHexX, iHexY, iColW, iHexH );
					iHexY += iHexH + Scale( 10 );
					int iBX = iHexX;
					for ( auto aButton : m_pwWindowButtons ) {
						const int iW = ButtonWidth( aButton );
						fPlace( aButton, iBX, iHexY, iW, iButtonH );
						iBX += iW + Scale( 8 );
					}
					iBottom = std::max( iTop + iGridH, iHexY + iButtonH );
				}
			}
			m_rTabCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iBottom + iPad );
			iY = m_rTabCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the Scope drop-down.
	 **/
	void CPeEntropyPage::FillScopes() {
		const MX_SCOPE sOld = m_sScope < m_vScopes.size() ? m_vScopes[m_sScope] : MX_SCOPE();
		m_vScopes.clear();
		MX_SCOPE sFile;
		sFile.ui32Kind = MX_SK_FILE;
		sFile.swsName = _DEC_WS_2E898028_Entire_file;
		m_vScopes.push_back( sFile );
		static const uint8_t s_ui8Order[] = { E::MX_RK_HEADERS, E::MX_RK_SECTION, E::MX_RK_TRAILING, E::MX_RK_CERTIFICATES };
		for ( uint8_t ui8Kind : s_ui8Order ) {
			for ( size_t I = 0; I < m_vRegions.size(); ++I ) {
				if ( m_vRegions[I].ui8Kind != ui8Kind ) { continue; }
				MX_SCOPE sReg;
				sReg.ui32Kind = MX_SK_REGION;
				sReg.sRegion = I;
				sReg.swsName = CSecureWString( m_vRegions[I].wsName );
				m_vScopes.push_back( sReg );
			}
		}
		MX_SCOPE sCustom;
		sCustom.ui32Kind = MX_SK_CUSTOM;
		sCustom.swsName = _DEC_WS_BFF6FD0F_Custom_file_range;
		m_vScopes.push_back( sCustom );
		m_sScope = 0;
		for ( size_t I = 0; I < m_vScopes.size(); ++I ) {
			if ( m_vScopes[I].ui32Kind == sOld.ui32Kind && m_vScopes[I].sRegion == sOld.sRegion ) { m_sScope = I; }
		}
		if ( m_pwScope ) {
			m_bUpdating = true;
			::SendMessageW( m_pwScope->Wnd(), CB_RESETCONTENT, 0, 0 );
			for ( const auto & aScope : m_vScopes ) { ::SendMessageW( m_pwScope->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aScope.swsName.c_str()) ); }
			::SendMessageW( m_pwScope->Wnd(), CB_SETCURSEL, m_sScope, 0 );
			m_bUpdating = false;
		}
	}

	/**
	 * Gets the range of the selected scope.
	 *
	 * \param _ui64Start Receives the first offset.
	 * \param _ui64Size Receives the size.
	 * \return Returns true if the range is valid.
	 **/
	bool CPeEntropyPage::ScopeRange( uint64_t &_ui64Start, uint64_t &_ui64Size ) const {
		if ( !m_ppoPeObject || !m_ppoPeObject->FileSize() || m_sScope >= m_vScopes.size() ) { return false; }
		const uint64_t ui64File = m_ppoPeObject->FileSize();
		const MX_SCOPE & sScope = m_vScopes[m_sScope];
		switch ( sScope.ui32Kind ) {
			case MX_SK_REGION : {
				if ( sScope.sRegion >= m_vRegions.size() ) { return false; }
				_ui64Start = m_vRegions[sScope.sRegion].ui64Offset;
				_ui64Size = m_vRegions[sScope.sRegion].ui64Size;
				break;
			}
			case MX_SK_CUSTOM : {
				_ui64Start = m_ui64CustomStart;
				_ui64Size = m_ui64CustomSize;
				break;
			}
			default : {
				_ui64Start = 0;
				_ui64Size = ui64File;
			}
		}
		return _ui64Size && _ui64Start < ui64File && _ui64Size <= ui64File - _ui64Start;
	}

	/**
	 * Starts an analysis with the current settings.
	 **/
	void CPeEntropyPage::StartAnalysis() {
		if ( !m_ppoPeObject || m_ppoPeObject->GetPath().empty() ) { return; }
		if ( m_spJob ) {
			m_spJob->abCancel = true;
			m_bRestart = true;
			return;
		}
		uint64_t ui64Start = 0, ui64Size = 0;
		if ( !ScopeRange( ui64Start, ui64Size ) ) {
			SetMessage( _DEC_WS_866571FD_The_analysis_range_is_empty_or_outside_the_file_, true );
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
			spJob->wsPath = m_ppoPeObject->GetPath();
			spJob->ui64FileSize = m_ppoPeObject->FileSize();
			spJob->vRegions = m_vRegions;
			for ( auto & aReg : spJob->vRegions ) {
				aReg.bStats = false;
				aReg.hHistogram = E::MX_HISTOGRAM();
			}
			spJob->pParams.ui64Start = ui64Start;
			spJob->pParams.ui64Size = ui64Size;
			spJob->pParams.ui32Window = m_ui32Window;
			spJob->pParams.ui32StrideDiv = m_ui32StrideDiv;
			spJob->pParams.bRegions = m_ui32StatsWindow != m_ui32Window || m_ui32StatsDiv != m_ui32StrideDiv;
			spJob->ui64Total = std::max<uint64_t>( E::WorkSize( spJob->ui64FileSize, spJob->pParams ), 1 );
			m_tThread = std::thread( [spJob]() {
				try {
					E::Analyze( spJob->wsPath, spJob->ui64FileSize, spJob->vRegions, spJob->pParams, spJob->rResult, spJob->abCancel, spJob->aui64Progress );
				}
				catch ( ... ) { spJob->rResult.bOk = false; }
				spJob->abDone = true;
			} );
			m_spJob = spJob;
			m_swsMessage.clear();
			::SetTimer( Wnd(), MX_JOB_TIMER, 60, NULL );
			if ( m_pegGraph && !m_spResult ) { m_pegGraph->SetMessage( _DEC_WS_EBDB1540_Calculating_entropy + Ellipsis() ); }
		}
		catch ( ... ) {
			SetMessage( _DEC_WS_C09E3020_The_analysis_could_not_be_started_, true );
			return;
		}
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Collects the result of a finished analysis.
	 **/
	void CPeEntropyPage::FinishJob() {
		if ( !m_spJob ) {
			::KillTimer( Wnd(), MX_JOB_TIMER );
			return;
		}
		if ( !m_spJob->abDone ) {
			::InvalidateRect( Wnd(), NULL, FALSE );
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
		if ( m_bRestart ) {
			m_bRestart = false;
			StartAnalysis();
			return;
		}
		E::MX_RESULT & rRes = spJob->rResult;
		if ( !rRes.bOk ) {
			SetMessage( rRes.wsError.size() ? CSecureWString( rRes.wsError ) : _DEC_WS_F8884402_The_analysis_failed_, true );
			if ( m_pegGraph && !m_spResult ) { m_pegGraph->SetMessage( _DEC_WS_F8884402_The_analysis_failed_ ); }
			UpdateButtons();
			Layout();
			return;
		}
		uint64_t ui64OldSel = UINT64_MAX;
		if ( m_spResult && m_sSelWindow < m_spResult->vWindows.size() ) { ui64OldSel = m_spResult->vWindows[m_sSelWindow].ui64Offset + m_spResult->vWindows[m_sSelWindow].ui32Size / 2; }
		if ( rRes.bRegions ) {
			m_vRegions = rRes.vRegions;
			m_ui32StatsWindow = rRes.pParams.ui32Window;
			m_ui32StatsDiv = rRes.pParams.ui32StrideDiv;
			m_hFile = rRes.hFile;
			m_bFileKnown = true;
			rRes.vRegions.clear();
			rRes.vRegions.shrink_to_fit();
		}
		try {
			m_spResult = std::make_shared<const E::MX_RESULT>( std::move( rRes ) );
		}
		catch ( ... ) {
			SetMessage( _DEC_WS_2560F676_There_is_not_enough_memory_to_keep_the_analysis_, true );
			return;
		}
		m_sBytesWindow = SIZE_MAX;
		m_vRuns = E::Runs( m_spResult->vWindows, m_dLow, m_dHigh, m_vRegions );
		m_sSelRun = SIZE_MAX;
		const uint64_t ui64Scope0 = m_spResult->pParams.ui64Start, ui64Scope1 = ui64Scope0 + m_spResult->pParams.ui64Size;
		if ( ui64OldSel != UINT64_MAX && ui64OldSel >= ui64Scope0 && ui64OldSel < ui64Scope1 ) { m_sSelWindow = E::NearestWindow( m_spResult->vWindows, ui64OldSel ); }
		else { m_sSelWindow = m_spResult->vWindows.size() ? 0 : SIZE_MAX; }
		if ( m_pegGraph ) {
			m_pegGraph->SetData( m_spResult, m_vRegions );
			m_pegGraph->SetOptions( m_dLow, m_dHigh, m_ui32Display, m_bBoundaries );
			m_pegGraph->SetSelection( m_sSelWindow );
		}
		try {
			UpdateAll();
		}
		catch ( ... ) {}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Stops the running analysis and waits for the worker.
	 **/
	void CPeEntropyPage::StopJob() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		m_spJob.reset();
		m_bRestart = false;
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_JOB_TIMER ); }
	}

	/**
	 * Rebuilds the runs and refreshes everything that depends on the thresholds.
	 **/
	void CPeEntropyPage::ThresholdsChanged() {
		if ( m_spResult ) { m_vRuns = E::Runs( m_spResult->vWindows, m_dLow, m_dHigh, m_vRegions ); }
		m_sSelRun = SIZE_MAX;
		if ( m_pegGraph ) { m_pegGraph->SetOptions( m_dLow, m_dHigh, m_ui32Display, m_bBoundaries ); }
		UpdateAll();
		Layout();
	}

	/**
	 * Selects the region that contains a file offset on the Regions tab, and the nearest analysis window.
	 *
	 * \param _ui64Offset The file offset.
	 **/
	void CPeEntropyPage::SelectOffset( uint64_t _ui64Offset ) {
		size_t sRegion = SIZE_MAX;
		for ( size_t I = 0; I < m_vRegions.size(); ++I ) {
			const E::MX_REGION & rReg = m_vRegions[I];
			if ( _ui64Offset < rReg.ui64Offset || _ui64Offset - rReg.ui64Offset >= rReg.ui64Size ) { continue; }
			sRegion = I;
			if ( rReg.ui8Kind != E::MX_RK_GAP ) { break; }
		}
		if ( sRegion < m_vRegions.size() && m_vRegions[sRegion].ui8Kind == E::MX_RK_GAP && !m_bGaps ) {
			m_bGaps = true;
			if ( m_pwGaps && m_pwGaps->Wnd() ) { ::SendMessageW( m_pwGaps->Wnd(), BM_SETCHECK, BST_CHECKED, 0 ); }
		}
		m_sSelRegion = sRegion;
		if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_T_REGIONS, false ); }
		if ( m_spResult && m_spResult->vWindows.size() ) {
			const uint64_t ui64Start = m_spResult->pParams.ui64Start, ui64End = ui64Start + m_spResult->pParams.ui64Size;
			if ( _ui64Offset >= ui64Start && _ui64Offset < ui64End ) {
				SelectWindow( E::NearestWindow( m_spResult->vWindows, _ui64Offset ), true );
				return;
			}
		}
		try {
			UpdateAll();
		}
		catch ( ... ) {}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Selects a window.
	 *
	 * \param _sWindow The window.
	 * \param _bScroll True to scroll the graph so the window is visible.
	 **/
	void CPeEntropyPage::SelectWindow( size_t _sWindow, bool _bScroll ) {
		if ( !m_spResult || _sWindow >= m_spResult->vWindows.size() ) { return; }
		m_sSelWindow = _sWindow;
		if ( m_pegGraph ) {
			m_pegGraph->SetSelection( _sWindow );
			if ( _bScroll ) {
				const E::MX_WINDOW & wWin = m_spResult->vWindows[_sWindow];
				const uint64_t ui64Mid = wWin.ui64Offset + wWin.ui32Size / 2;
				const uint64_t ui64V0 = m_pegGraph->ViewStart(), ui64V1 = m_pegGraph->ViewEnd();
				if ( ui64Mid < ui64V0 || ui64Mid >= ui64V1 ) {
					const uint64_t ui64Span = ui64V1 - ui64V0;
					m_pegGraph->SetView( ui64Mid > ui64Span / 2 ? ui64Mid - ui64Span / 2 : 0, (ui64Mid > ui64Span / 2 ? ui64Mid - ui64Span / 2 : 0) + ui64Span, false );
				}
			}
		}
		try {
			UpdateAll();
		}
		catch ( ... ) {}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Analyzes a file range as a custom scope, or the matching scope entry.
	 *
	 * \param _ui64Start The first offset.
	 * \param _ui64Size The size.
	 **/
	void CPeEntropyPage::AnalyzeRange( uint64_t _ui64Start, uint64_t _ui64Size ) {
		if ( !m_ppoPeObject || !_ui64Size || _ui64Start >= m_ppoPeObject->FileSize() ) { return; }
		_ui64Size = std::min( _ui64Size, m_ppoPeObject->FileSize() - _ui64Start );
		size_t sMatch = SIZE_MAX;
		for ( size_t I = 0; I < m_vScopes.size(); ++I ) {
			if ( m_vScopes[I].ui32Kind == MX_SK_REGION && m_vScopes[I].sRegion < m_vRegions.size() && m_vRegions[m_vScopes[I].sRegion].ui64Offset == _ui64Start &&
				m_vRegions[m_vScopes[I].sRegion].ui64Size == _ui64Size ) { sMatch = I; }
			if ( m_vScopes[I].ui32Kind == MX_SK_FILE && _ui64Start == 0 && _ui64Size == m_ppoPeObject->FileSize() ) { sMatch = I; }
		}
		if ( sMatch == SIZE_MAX ) {
			m_ui64CustomStart = _ui64Start;
			m_ui64CustomSize = _ui64Size;
			for ( size_t I = 0; I < m_vScopes.size(); ++I ) {
				if ( m_vScopes[I].ui32Kind == MX_SK_CUSTOM ) { sMatch = I; }
			}
			m_bUpdating = true;
			if ( m_pwStart ) { ::SetWindowTextW( m_pwStart->Wnd(), CPeFormat::Hex( _ui64Start, 8 ).c_str() ); }
			if ( m_pwLength ) { ::SetWindowTextW( m_pwLength->Wnd(), CPeFormat::Hex( _ui64Size, 1 ).c_str() ); }
			m_bUpdating = false;
		}
		m_sScope = sMatch < m_vScopes.size() ? sMatch : 0;
		if ( m_pwScope ) {
			m_bUpdating = true;
			::SendMessageW( m_pwScope->Wnd(), CB_SETCURSEL, m_sScope, 0 );
			m_bUpdating = false;
		}
		StartAnalysis();
		Layout();
	}

	/**
	 * Gets the name of the region containing a range.
	 *
	 * \param _ui64Offset The first offset.
	 * \param _ui64Size The size.
	 * \return Returns the name, or "Multiple regions".
	 **/
	CSecureWString CPeEntropyPage::RegionName( uint64_t _ui64Offset, uint64_t _ui64Size ) const {
		const size_t sReg = E::RegionAt( m_vRegions, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) );
		return sReg < m_vRegions.size() ? CSecureWString( m_vRegions[sReg].wsName ) : _DEC_WS_72BA7363_Multiple_regions;
	}

	/**
	 * Gets the type text of a region.
	 *
	 * \param _rReg The region.
	 * \return Returns the text.
	 **/
	CSecureWString CPeEntropyPage::RegionType( const CPeEntropy::MX_REGION &_rReg ) {
		switch ( _rReg.ui8Kind ) {
			case E::MX_RK_HEADERS : { return _DEC_WS_69DEADF7_Header; }
			case E::MX_RK_SECTION : {
				CSecureWString swsRet( E::AccessText( _rReg.ui32Characteristics ) );
				if ( _rReg.ui32Characteristics & 0x00000020 ) { swsRet += _DEC_WS_51B2379D__code; }
				else if ( _rReg.ui32Characteristics & 0x00000080 ) { swsRet += _DEC_WS_073B65DF__bss; }
				else if ( _rReg.ui32Characteristics & 0x00000040 ) { swsRet += _DEC_WS_8B54F466__data; }
				return swsRet;
			}
			case E::MX_RK_TRAILING : { return _DEC_WS_76420522_Overlay; }
			case E::MX_RK_CERTIFICATES : { return _DEC_WS_951720A7_Certificates; }
			default : { return _DEC_WS_A677698D_Gap; }
		}
	}

	/**
	 * Gets the color of an entropy class.
	 *
	 * \param _dEntropy The entropy.
	 * \return Returns the color (CLR_INVALID for the middle class).
	 **/
	COLORREF CPeEntropyPage::EntropyColor( double _dEntropy ) const {
		const uint8_t ui8Class = E::Classify( _dEntropy, m_dLow, m_dHigh );
		if ( ui8Class == E::MX_C_LOW ) { return RGB( 0x3F, 0xA6, 0x6B ); }
		if ( ui8Class == E::MX_C_HIGH ) { return RGB( 0xE0, 0x8A, 0x3C ); }
		return CLR_INVALID;
	}

	/**
	 * Reads the bytes of the selected window.
	 **/
	void CPeEntropyPage::LoadWindowBytes() {
		if ( m_sBytesWindow == m_sSelWindow ) { return; }
		m_vWindowBytes.clear();
		m_sBytesWindow = m_sSelWindow;
		if ( !m_ppoPeObject || !m_spResult || m_sSelWindow >= m_spResult->vWindows.size() ) { return; }
		const E::MX_WINDOW & wWin = m_spResult->vWindows[m_sSelWindow];
		E::ReadBytes( m_ppoPeObject->GetPath(), wWin.ui64Offset, wWin.ui32Size, m_vWindowBytes );
	}

	/**
	 * Gets the histogram for the Byte Distribution tab.
	 *
	 * \param _swsName Receives the name of the source.
	 * \param _hHistogram Receives the histogram.
	 * \return Returns true if the source is available.
	 **/
	bool CPeEntropyPage::DistributionSource( CSecureWString &_swsName, CPeEntropy::MX_HISTOGRAM &_hHistogram ) {
		_hHistogram = E::MX_HISTOGRAM();
		switch ( m_ui32DistSource ) {
			case MX_DS_REGION : {
				if ( m_sSelRegion >= m_vRegions.size() ) {
					_swsName = _DEC_WS_7F2BC115_Select_a_region_on_the_Regions_tab_;
					return false;
				}
				_swsName = CSecureWString( m_vRegions[m_sSelRegion].wsName );
				if ( !m_vRegions[m_sSelRegion].bStats ) { return false; }
				_hHistogram = m_vRegions[m_sSelRegion].hHistogram;
				return true;
			}
			case MX_DS_SCOPE : {
				if ( !m_spResult ) {
					_swsName = _DEC_WS_923A4929_No_analysis_yet_;
					return false;
				}
				_swsName = m_sScope < m_vScopes.size() ? m_vScopes[m_sScope].swsName : _DEC_WS_00561AAA_Analysis_scope;
				_hHistogram = m_spResult->hScope;
				return true;
			}
			default : {
				LoadWindowBytes();
				if ( m_vWindowBytes.empty() ) {
					_swsName = _DEC_WS_9AAC0CC8_Select_a_window_on_the_graph_;
					return false;
				}
				const E::MX_WINDOW & wWin = m_spResult->vWindows[m_sSelWindow];
				_swsName = _DEC_WS_DE38BC49_Window_ + CPeFormat::Hex( wWin.ui64Offset, 8 );
				_hHistogram.Add( m_vWindowBytes.data(), m_vWindowBytes.size() );
				return true;
			}
		}
	}

	/**
	 * Fills the Regions tab.
	 **/
	void CPeEntropyPage::UpdateRegions() {
		if ( !m_ptRegions ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		auto fKey = []( double _dV ) { return uint64_t( std::llround( std::clamp( _dV, 0.0, 8.0 ) * 1000000.0 ) ); };
		for ( size_t I = 0; I < m_vRegions.size(); ++I ) {
			const E::MX_REGION & rReg = m_vRegions[I];
			if ( rReg.ui8Kind == E::MX_RK_GAP && !m_bGaps ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			const bool bStats = rReg.bStats;
			const CSecureWString swsNone = bStats ? CSecureWString() : (m_spJob ? Ellipsis() : CPeFormat::Dash());
			rRow.vCells = { CSecureWString( rReg.wsName ), CPeFormat::Hex( rReg.ui64Offset, 8 ), CPeFormat::Dec( rReg.ui64Size ), bStats ? Ent( rReg.dEntropy ) : swsNone,
				bStats ? Ent( rReg.dMin ) : swsNone, bStats ? Ent( rReg.dMean ) : swsNone, bStats ? Ent( rReg.dMax ) : swsNone, RegionType( rReg ) };
			rRow.vSortKeys = { I, rReg.ui64Offset, rReg.ui64Size, fKey( rReg.dEntropy ), fKey( rReg.dMin ), fKey( rReg.dMean ), fKey( rReg.dMax ), rReg.ui8Kind };
			rRow.vColors = { CLR_INVALID, Colors().crSubtle, CLR_INVALID, bStats ? EntropyColor( rReg.dEntropy ) : CLR_INVALID, bStats ? EntropyColor( rReg.dMin ) : CLR_INVALID,
				bStats ? EntropyColor( rReg.dMean ) : CLR_INVALID, bStats ? EntropyColor( rReg.dMax ) : CLR_INVALID, Colors().crSubtle };
			rRow.bSwatch = true;
			rRow.crSwatch = RegionColor( rReg.ui8Kind );
			vRows.push_back( std::move( rRow ) );
		}
		m_ptRegions->SetRows( vRows );
		if ( m_sSelRegion < m_vRegions.size() && (m_vRegions[m_sSelRegion].ui8Kind != E::MX_RK_GAP || m_bGaps) ) { m_ptRegions->SetSelectedId( uint32_t( m_sSelRegion ), false ); }
	}

	/**
	 * Fills the High / Low Regions tab.
	 **/
	void CPeEntropyPage::UpdateRuns() {
		if ( !m_ptRuns ) { return; }
		m_vShownRuns.clear();
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vRuns.size(); ++I ) {
			const E::MX_RUN & rRun = m_vRuns[I];
			if ( (m_ui32RunFilter == MX_RF_HIGH && rRun.ui8Class != E::MX_C_HIGH) || (m_ui32RunFilter == MX_RF_LOW && rRun.ui8Class != E::MX_C_LOW) ) { continue; }
			m_vShownRuns.push_back( I );
			if ( vRows.size() >= 100000 ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { CSecureWString( E::ClassName( rRun.ui8Class ) ), CPeFormat::Hex( rRun.ui64Start, 8 ), CPeFormat::Hex( rRun.ui64End, 8 ), CPeFormat::Dec( rRun.ui64End - rRun.ui64Start ),
				CPeFormat::Dec( rRun.sCount ), Ent( rRun.dMean ), rRun.sRegion < m_vRegions.size() ? CSecureWString( m_vRegions[rRun.sRegion].wsName ) : _DEC_WS_72BA7363_Multiple_regions };
			rRow.vSortKeys = { rRun.ui8Class, rRun.ui64Start, rRun.ui64End, rRun.ui64End - rRun.ui64Start, rRun.sCount, uint64_t( std::llround( rRun.dMean * 1000000.0 ) ), rRun.sRegion };
			rRow.vColors = { EntropyColor( rRun.dMean ), Colors().crSubtle, Colors().crSubtle, CLR_INVALID, CLR_INVALID, EntropyColor( rRun.dMean ), rRun.sRegion < m_vRegions.size() ? CLR_INVALID : Colors().crWarning };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptRuns->SetEmptyText( m_spResult ? _DEC_WS_345FB98D_No_windows_reach_the_selected_threshold_ : _DEC_WS_923A4929_No_analysis_yet_ );
		m_ptRuns->SetRows( vRows );
		if ( m_sSelRun < m_vRuns.size() ) { m_ptRuns->SetSelectedId( uint32_t( m_sSelRun ), false ); }
	}

	/**
	 * Fills the Byte Distribution tab.
	 **/
	void CPeEntropyPage::UpdateDistribution() {
		if ( !m_pbhHistogram || !m_ppgStats || !m_ptTop ) { return; }
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		CSecureWString swsName;
		E::MX_HISTOGRAM hHist;
		const bool bOk = DistributionSource( swsName, hHist );
		m_pbhHistogram->SetHistogram( hHist, m_bLog );
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		CPePropertyGrid::MX_GROUP gStats;
		gStats.swsTitle = _DEC_WS_AD8E88F2_Statistics;
		fProp( gStats, _DEC_WS_58267A45_Source, swsName, false );
		if ( bOk ) {
			uint32_t ui32Peak = 0;
			uint64_t ui64Printable = 0;
			for ( uint32_t B = 0; B < 256; ++B ) {
				if ( hHist.ui64Counts[B] > hHist.ui64Counts[ui32Peak] ) { ui32Peak = B; }
				if ( B >= 0x20 && B <= 0x7E ) { ui64Printable += hHist.ui64Counts[B]; }
			}
			fProp( gStats, _DEC_WS_16DA51D0_Sample_Size, Bytes( hHist.ui64Total ), false );
			fProp( gStats, _DEC_WS_31A8F9E1_Entropy, Ent( hHist.Entropy() ) + _DEC_WS_7B620FE4__bits_byte, false );
			fProp( gStats, _DEC_WS_28B4C7C2_Peak_Frequency, CPeFormat::Dec( hHist.ui64Counts[ui32Peak] ) + _DEC_WS_3CF7D524___byte_ + CPeFormat::Hex( ui32Peak, 2 ) + _DEC_WS_90B077E1__, false );
			fProp( gStats, _DEC_WS_7F9AA8CB_Distinct_Values, CPeFormat::Dec( hHist.Distinct() ) + _DEC_WS_5757106F__of_256, false );
			fProp( gStats, _DEC_WS_79158E1C_Zero_Bytes, Percent( hHist.ui64Counts[0], hHist.ui64Total ), false );
			fProp( gStats, _DEC_WS_A12F2454_Printable_ASCII, Percent( ui64Printable, hHist.ui64Total ), false );
			if ( hHist.ui64Total < 256 ) {
				gStats.swsNote = _DEC_WS_6FF82BAE_Fewer_than_256_bytes_were_measured__so_the_largest_possible_entropy_is_ + Ent( std::log2( double( std::max<uint64_t>( hHist.ui64Total, 1 ) ) ) ) + _DEC_WS_A9C8A62C__bits_byte_;
				gStats.crNote = Colors().crSubtle;
			}
		}
		else if ( m_ui32DistSource == MX_DS_REGION && m_sSelRegion < m_vRegions.size() ) {
			gStats.swsNote = _DEC_WS_04B5C075_The_region_statistics_are_being_calculated_;
			gStats.crNote = Colors().crSubtle;
		}
		vGroups.push_back( gStats );
		m_ppgStats->SetGroups( vGroups );
		std::vector<CPeTable::MX_ROW> vRows;
		if ( bOk ) {
			std::vector<uint32_t> vOrder( 256 );
			for ( uint32_t B = 0; B < 256; ++B ) { vOrder[B] = B; }
			std::stable_sort( vOrder.begin(), vOrder.end(), [&]( uint32_t _ui32A, uint32_t _ui32B ) { return hHist.ui64Counts[_ui32A] > hHist.ui64Counts[_ui32B]; } );
			for ( uint32_t I = 0; I < 6; ++I ) {
				const uint32_t B = vOrder[I];
				if ( !hHist.ui64Counts[B] ) { break; }
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				CSecureWString swsByte = CPeFormat::Hex( B, 2 );
				if ( B >= 0x20 && B < 0x7F ) { swsByte += CSecureWString( std::wstring( { L' ', wchar_t( 0x201C ), wchar_t( B ), wchar_t( 0x201D ) } ) ); }
				rRow.vCells = { swsByte, CPeFormat::Dec( hHist.ui64Counts[B] ), Percent( hHist.ui64Counts[B], hHist.ui64Total ) };
				vRows.push_back( std::move( rRow ) );
			}
		}
		m_ptTop->SetEmptyText( swsName );
		m_ptTop->SetRows( vRows );
	}

	/**
	 * Fills the Selected Window tab.
	 **/
	void CPeEntropyPage::UpdateWindow() {
		if ( !m_ppgWindow || !m_ptHex ) { return; }
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		std::vector<CPeTable::MX_ROW> vRows;
		CPePropertyGrid::MX_GROUP gWin;
		gWin.swsTitle = _DEC_WS_CCA5A7C1_Window_Statistics;
		if ( m_spResult && m_sSelWindow < m_spResult->vWindows.size() ) {
			LoadWindowBytes();
			const E::MX_WINDOW & wWin = m_spResult->vWindows[m_sSelWindow];
			fProp( gWin, _DEC_WS_8C48FCEB_Window, CPeFormat::Dec( m_sSelWindow + 1 ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_spResult->vWindows.size() ), false );
			fProp( gWin, _DEC_WS_41127678_File_Start, CPeFormat::Hex( wWin.ui64Offset, 8 ), true );
			fProp( gWin, _DEC_WS_F3A9484F_File_End__exclusive_, CPeFormat::Hex( wWin.ui64Offset + wWin.ui32Size, 8 ), true );
			CSecureWString swsSize = Bytes( wWin.ui32Size );
			if ( wWin.ui32Size < m_spResult->pParams.ui32Window ) { swsSize += _DEC_WS_6DE3E964___nominal_ + Bytes( m_spResult->pParams.ui32Window ) + _DEC_WS_5C59B12B___the_scope_is_smaller_; }
			fProp( gWin, _DEC_WS_CCC0A8C1_Actual_Sample_Size, swsSize, false );
			fProp( gWin, _DEC_WS_31A8F9E1_Entropy, Ent( wWin.fEntropy ) + _DEC_WS_7B620FE4__bits_byte, false );
			fProp( gWin, _DEC_WS_2C8A369B_Class, CSecureWString( E::ClassName( E::Classify( wWin.fEntropy, m_dLow, m_dHigh ) ) ), false );
			fProp( gWin, _DEC_WS_08CEF440_Region, RegionName( wWin.ui64Offset, wWin.ui32Size ), false );
			uint32_t ui32Rva = 0;
			fProp( gWin, _DEC_WS_C08585D7_Start_RVA, E::OffsetToRva( m_vRegions, wWin.ui64Offset, wWin.ui32Size, ui32Rva ) ? CPeFormat::Hex( ui32Rva, 8 ) : _DEC_WS_86124A46_Not_within_a_single_mapped_region, true );
			if ( m_vWindowBytes.size() ) {
				E::MX_HISTOGRAM hHist;
				hHist.Add( m_vWindowBytes.data(), m_vWindowBytes.size() );
				fProp( gWin, _DEC_WS_53211BE3_Distinct_Bytes, CPeFormat::Dec( hHist.Distinct() ) + _DEC_WS_5757106F__of_256, false );
				fProp( gWin, _DEC_WS_79158E1C_Zero_Bytes, Percent( hHist.ui64Counts[0], hHist.ui64Total ), false );
				const size_t sShow = std::min<size_t>( m_vWindowBytes.size(), 64 );
				for ( size_t R = 0; R * 16 < sShow; ++R ) {
					CSecureWString swsHex, swsAscii;
					for ( size_t C = 0; C < 16 && R * 16 + C < sShow; ++C ) {
						const uint8_t ui8B = m_vWindowBytes[R*16+C];
						if ( C ) { swsHex.push_back( L' ' ); }
						swsHex += CPeFormat::Hex( ui8B, 2 ).substr( 2 );
						swsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
					}
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( R );
					rRow.vCells = { CPeFormat::Hex( wWin.ui64Offset + R * 16, 8 ), swsHex, swsAscii };
					rRow.vColors = { Colors().crSubtle, CLR_INVALID, Colors().crSubtle };
					vRows.push_back( std::move( rRow ) );
				}
			}
			else {
				gWin.swsNote = _DEC_WS_D66E8D9C_The_bytes_of_the_window_could_not_be_read_;
				gWin.crNote = Colors().crWarning;
			}
		}
		else {
			gWin.swsNote = _DEC_WS_0C598DBF_Click_the_graph_to_select_a_window_;
			gWin.crNote = Colors().crSubtle;
		}
		vGroups.push_back( gWin );
		m_ppgWindow->SetGroups( vGroups );
		m_ptHex->SetRows( vRows );
	}

	/**
	 * Fills the tab that is shown and the graph.
	 **/
	void CPeEntropyPage::UpdateAll() {
		if ( !m_ptsTabs ) { return; }
		const size_t sTab = m_ptsTabs->Selected();
		switch ( sTab ) {
			case MX_T_REGIONS : { UpdateRegions(); break; }
			case MX_T_RUNS : { UpdateRuns(); break; }
			case MX_T_DISTRIBUTION : { UpdateDistribution(); break; }
			default : { UpdateWindow(); }
		}
		if ( m_pegGraph ) {
			if ( sTab == MX_T_REGIONS && m_sSelRegion < m_vRegions.size() ) { m_pegGraph->SetHighlight( m_vRegions[m_sSelRegion].ui64Offset, m_vRegions[m_sSelRegion].ui64Offset + m_vRegions[m_sSelRegion].ui64Size ); }
			else if ( sTab == MX_T_RUNS && m_sSelRun < m_vRuns.size() ) { m_pegGraph->SetHighlight( m_vRuns[m_sSelRun].ui64Start, m_vRuns[m_sSelRun].ui64End ); }
			else { m_pegGraph->SetHighlight( 0, 0 ); }
		}
		UpdateButtons();
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeEntropyPage::UpdateButtons() {
		auto fEnable = []( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const bool bWindows = m_spResult && m_spResult->vWindows.size();
		const bool bSel = bWindows && m_sSelWindow < m_spResult->vWindows.size();
		const bool bFull = !m_pegGraph || m_pegGraph->IsFullView();
		fEnable( m_pwExport, bWindows );
		fEnable( m_pwGraphButtons[0], bSel && m_sSelWindow > 0 );
		fEnable( m_pwGraphButtons[1], bSel && m_sSelWindow + 1 < m_spResult->vWindows.size() );
		fEnable( m_pwGraphButtons[2], bWindows );
		fEnable( m_pwGraphButtons[3], bWindows && !bFull );
		fEnable( m_pwGraphButtons[4], bWindows && !bFull );
		fEnable( m_pwGraphButtons[5], bSel );
		const bool bRegion = m_sSelRegion < m_vRegions.size();
		fEnable( m_pwRegionButtons[0], bRegion );
		fEnable( m_pwRegionButtons[1], bRegion );
		fEnable( m_pwRegionButtons[2], bRegion && m_vRegions[m_sSelRegion].ui8Kind == E::MX_RK_SECTION );
		fEnable( m_pwRunButtons[0], m_sSelRun < m_vRuns.size() );
		fEnable( m_pwRunButtons[1], m_sSelRun < m_vRuns.size() );
		fEnable( m_pwWindowButtons[0], bSel );
		fEnable( m_pwWindowButtons[1], bSel );
	}

	/**
	 * Selects the next or previous run of a class after or before the selected window.
	 *
	 * \param _ui8Class The class (CPeEntropy::MX_CLASS).
	 * \param _bNext True for the next run.
	 **/
	void CPeEntropyPage::GoToRun( uint8_t _ui8Class, bool _bNext ) {
		if ( !m_spResult || m_vRuns.empty() ) { return; }
		const uint64_t ui64Here = m_sSelWindow < m_spResult->vWindows.size() ? m_spResult->vWindows[m_sSelWindow].ui64Offset : 0;
		size_t sFound = SIZE_MAX;
		if ( _bNext ) {
			for ( size_t I = 0; I < m_vRuns.size() && sFound == SIZE_MAX; ++I ) {
				if ( m_vRuns[I].ui8Class == _ui8Class && m_vRuns[I].ui64Start > ui64Here ) { sFound = I; }
			}
		}
		else {
			for ( size_t I = m_vRuns.size(); I-- > 0 && sFound == SIZE_MAX; ) {
				if ( m_vRuns[I].ui8Class == _ui8Class && m_vRuns[I].ui64Start < ui64Here && m_vRuns[I].ui64End <= ui64Here + 1 ) { sFound = I; }
			}
			if ( sFound == SIZE_MAX ) {
				for ( size_t I = m_vRuns.size(); I-- > 0 && sFound == SIZE_MAX; ) {
					if ( m_vRuns[I].ui8Class == _ui8Class && m_vRuns[I].ui64Start < ui64Here ) { sFound = I; }
				}
			}
		}
		if ( sFound == SIZE_MAX ) {
			SetMessage( _bNext ? _DEC_WS_1A88B2FD_There_is_no_later_run_of_that_class_ : _DEC_WS_64FD63B3_There_is_no_earlier_run_of_that_class_, true );
			return;
		}
		m_sSelRun = sFound;
		SetMessage( CSecureWString(), false );
		SelectWindow( m_vRuns[sFound].sFirst, true );
	}

	/**
	 * Shows the context menu of the graph.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position.
	 **/
	void CPeEntropyPage::GraphMenu( INT _iX, INT _iY ) {
		const bool bSel = m_spResult && m_sSelWindow < m_spResult->vWindows.size();
		const E::MX_WINDOW wWin = bSel ? m_spResult->vWindows[m_sSelWindow] : E::MX_WINDOW();
		const size_t sReg = bSel ? E::RegionAt( m_vRegions, wWin.ui64Offset, wWin.ui32Size ) : SIZE_MAX;
		uint32_t ui32Rva = 0;
		const bool bRva = bSel && E::OffsetToRva( m_vRegions, wWin.ui64Offset, wWin.ui32Size, ui32Rva );
		bool bHigh = false, bLow = false;
		for ( auto & aRun : m_vRuns ) {
			bHigh = bHigh || aRun.ui8Class == E::MX_C_HIGH;
			bLow = bLow || aRun.ui8Class == E::MX_C_LOW;
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		fItem( 1, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bSel );
		fItem( 2, _DEC_WS_22F11FEF__Analyze_Selected_Window, bSel );
		fItem( 3, _DEC_WS_4886CD68_View_Byte__Distribution, bSel );
		fSep();
		fItem( 4, _DEC_WS_12146221_Copy_File__Offset, bSel );
		fItem( 5, _DEC_WS_0E02BBB5_Copy__RVA, bRva );
		fItem( 6, _DEC_WS_B0A77BD2_Copy__Entropy, bSel );
		fSep();
		fItem( 7, _DEC_WS_6820FB96_Go_to__Section, sReg < m_vRegions.size() && m_vRegions[sReg].ui8Kind == E::MX_RK_SECTION );
		fSep();
		fItem( 8, _DEC_WS_C95C1CEA_Go_to__Next_High_Entropy_Region, bHigh );
		fItem( 9, _DEC_WS_5C76973A_Go_to__Previous_High_Entropy_Region, bHigh );
		fItem( 10, _DEC_WS_C1B59477_Go_to_Next__Low_Entropy_Region, bLow );
		fItem( 11, _DEC_WS_B8C5F11D_Go_to_Previous_Lo_w_Entropy_Region, bLow );
		fSep();
		fItem( 12, _DEC_WS_4AE9690E_Reset__Zoom, m_pegGraph && !m_pegGraph->IsFullView() );
		fItem( 13, _DEC_WS_77F78E6E__Copy_Graph_as_Image, m_spResult != nullptr );
		if ( _iX == -1 && _iY == -1 && m_pegGraph ) {
			RECT rGraph = {};
			::GetWindowRect( m_pegGraph->Wnd(), &rGraph );
			_iX = rGraph.left + Scale( 40 );
			_iY = rGraph.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fCopy = [&]( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
			if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
		};
		switch ( iCmd ) {
			case 1 : { if ( bSel && m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, wWin.ui64Offset, wWin.ui32Size ); } break; }
			case 2 : { if ( bSel ) { AnalyzeRange( wWin.ui64Offset, wWin.ui32Size ); } break; }
			case 3 : { Command( BN_CLICKED, MX_CI_VIEW_DIST, nullptr ); break; }
			case 4 : { fCopy( CPeFormat::Hex( wWin.ui64Offset, 8 ), _DEC_WS_FB3D4CAD_file_offset ); break; }
			case 5 : { if ( bRva ) { fCopy( CPeFormat::Hex( ui32Rva, 8 ), _DEC_WS_7D43A818_RVA ); } break; }
			case 6 : { fCopy( Ent( wWin.fEntropy ), _DEC_WS_FE15C07D_entropy ); break; }
			case 7 : { if ( sReg < m_vRegions.size() && m_fOnAction ) { m_fOnAction( MX_A_GO_TO_SECTION, m_vRegions[sReg].sSection, 0 ); } break; }
			case 8 : { GoToRun( E::MX_C_HIGH, true ); break; }
			case 9 : { GoToRun( E::MX_C_HIGH, false ); break; }
			case 10 : { GoToRun( E::MX_C_LOW, true ); break; }
			case 11 : { GoToRun( E::MX_C_LOW, false ); break; }
			case 12 : { if ( m_pegGraph ) { m_pegGraph->ResetZoom(); } break; }
			case 13 : { CopyGraphImage(); break; }
			default : {}
		}
	}

	/**
	 * Gets the range and name of a table row.
	 *
	 * \param _ptTable The table.
	 * \param _ui32Id The row.
	 * \param _ui64Start Receives the first offset.
	 * \param _ui64Size Receives the size.
	 * \param _vCells Receives the cells.
	 * \return Returns true if the row exists.
	 **/
	bool CPeEntropyPage::RowInfo( const CPeTable * _ptTable, uint32_t _ui32Id, uint64_t &_ui64Start, uint64_t &_ui64Size, std::vector<CSecureWString> &_vCells ) const {
		_vCells.clear();
		if ( _ptTable == m_ptRegions ) {
			if ( _ui32Id >= m_vRegions.size() ) { return false; }
			const E::MX_REGION & rReg = m_vRegions[_ui32Id];
			_ui64Start = rReg.ui64Offset;
			_ui64Size = rReg.ui64Size;
			_vCells = { CSecureWString( rReg.wsName ), CPeFormat::Hex( rReg.ui64Offset, 8 ), CPeFormat::Dec( rReg.ui64Size ), Ent( rReg.dEntropy ), Ent( rReg.dMin ), Ent( rReg.dMean ), Ent( rReg.dMax ), RegionType( rReg ) };
			return true;
		}
		if ( _ui32Id >= m_vRuns.size() ) { return false; }
		const E::MX_RUN & rRun = m_vRuns[_ui32Id];
		_ui64Start = rRun.ui64Start;
		_ui64Size = rRun.ui64End - rRun.ui64Start;
		_vCells = { CSecureWString( E::ClassName( rRun.ui8Class ) ), CPeFormat::Hex( rRun.ui64Start, 8 ), CPeFormat::Hex( rRun.ui64End, 8 ), CPeFormat::Dec( _ui64Size ), CPeFormat::Dec( rRun.sCount ),
			Ent( rRun.dMean ), rRun.sRegion < m_vRegions.size() ? CSecureWString( m_vRegions[rRun.sRegion].wsName ) : _DEC_WS_72BA7363_Multiple_regions };
		return true;
	}

	/**
	 * Shows the context menu of a region table.
	 *
	 * \param _ptTable The table (regions or runs).
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position.
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeEntropyPage::TableMenu( CPeTable * _ptTable, INT _iX, INT _iY ) {
		if ( !_ptTable ) { return false; }
		const uint32_t ui32Id = _ptTable->SelectedId();
		uint64_t ui64Start = 0, ui64Size = 0;
		std::vector<CSecureWString> vCells;
		const bool bRow = RowInfo( _ptTable, ui32Id, ui64Start, ui64Size, vCells );
		const size_t sReg = bRow ? (_ptTable == m_ptRegions ? size_t( ui32Id ) : m_vRuns[ui32Id].sRegion) : SIZE_MAX;
		const bool bSection = sReg < m_vRegions.size() && m_vRegions[sReg].ui8Kind == E::MX_RK_SECTION;
		const std::vector<uint32_t> vSel = _ptTable->SelectedIds();
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		fItem( 1, _ptTable == m_ptRegions ? _DEC_WS_3D1D28C3__Analyze_Region : _DEC_WS_2DBEBDE6__Analyze_Run, bRow );
		fItem( 2, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bRow );
		fItem( 3, _DEC_WS_6820FB96_Go_to__Section, bSection );
		fSep();
		fItem( 4, _DEC_WS_12146221_Copy_File__Offset, bRow );
		fItem( 5, _DEC_WS_2A84A895_Copy_Si_ze, bRow );
		fItem( 6, _DEC_WS_B0A77BD2_Copy__Entropy, bRow );
		fItem( 7, _DEC_WS_D1E05FED__Copy_Row, bRow );
		fItem( 8, _DEC_WS_3D5EAE96_Copy_Selected__Rows, vSel.size() != 0 );
		fSep();
		fItem( 9, _DEC_WS_9669F322_E_xport_Selected_Rows + Ellipsis(), vSel.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( _ptTable->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fCopy = [&]( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
			if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
		};
		auto fJoin = [&]( const std::vector<CSecureWString> &_vRow, wchar_t _wcSep ) {
			CSecureWString swsRet;
			for ( size_t I = 0; I < _vRow.size(); ++I ) {
				if ( I ) { swsRet.push_back( _wcSep ); }
				bool bQuote = false;
				for ( wchar_t wcC : _vRow[I] ) { bQuote = bQuote || (_wcSep == L',' && (wcC == L',' || wcC == L'"')); }
				if ( !bQuote ) {
					swsRet += _vRow[I];
					continue;
				}
				swsRet.push_back( L'"' );
				for ( wchar_t wcC : _vRow[I] ) {
					if ( wcC == L'"' ) { swsRet.push_back( L'"' ); }
					swsRet.push_back( wcC );
				}
				swsRet.push_back( L'"' );
			}
			return swsRet;
		};
		const size_t sEntropyCol = _ptTable == m_ptRegions ? 3 : 5;
		switch ( iCmd ) {
			case 1 : { if ( bRow ) { AnalyzeRange( ui64Start, ui64Size ); } break; }
			case 2 : { if ( bRow && m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, ui64Start, ui64Size ); } break; }
			case 3 : { if ( bSection && m_fOnAction ) { m_fOnAction( MX_A_GO_TO_SECTION, m_vRegions[sReg].sSection, 0 ); } break; }
			case 4 : { fCopy( CPeFormat::Hex( ui64Start, 8 ), _DEC_WS_FB3D4CAD_file_offset ); break; }
			case 5 : { fCopy( CPeFormat::Dec( ui64Size ), _DEC_WS_F7C0246A_size ); break; }
			case 6 : { if ( vCells.size() > sEntropyCol ) { fCopy( vCells[sEntropyCol], _DEC_WS_FE15C07D_entropy ); } break; }
			case 7 : { fCopy( fJoin( vCells, L'\t' ), _DEC_WS_8430F6DB_row ); break; }
			case 8 : { fCopy( _ptTable->SelectedText(), _DEC_WS_38AA8EA7_selected_rows ); break; }
			case 9 : {
				std::vector<std::vector<CSecureWString>> vRows;
				for ( uint32_t ui32Row : vSel ) {
					uint64_t ui64A = 0, ui64B = 0;
					std::vector<CSecureWString> vRow;
					if ( RowInfo( _ptTable, ui32Row, ui64A, ui64B, vRow ) ) { vRows.push_back( vRow ); }
				}
				const std::vector<CSecureWString> vHeader = _ptTable == m_ptRegions ?
					std::vector<CSecureWString>( { _DEC_WS_08CEF440_Region, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_57F28B54_Size, _DEC_WS_31A8F9E1_Entropy, _DEC_WS_99365B30_Min, _DEC_WS_D0CA408E_Mean, _DEC_WS_A53B6469_Max, _DEC_WS_2CECF817_Type } ) :
					std::vector<CSecureWString>( { _DEC_WS_2C8A369B_Class, _DEC_WS_5EB87A8B_Start, _DEC_WS_38B17551_End, _DEC_WS_06D19B84_Length, _DEC_WS_2C5ABC07_Windows, _DEC_WS_D0CA408E_Mean, _DEC_WS_8397F52E_PE_Region } );
				const std::wstring wsPath = SaveFile( { { _DEC_WS_EE57A1D5_CSV____csv_, _DEC_WS_FA5B93F0___csv }, { _DEC_WS_EC1D9B45_Tab_separated_text____tsv_, _DEC_WS_E3322605___tsv } }, { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv },
					_ptTable == m_ptRegions ? std::wstring( _DEC_WS_BB707A6E_Entropy_Regions ) : std::wstring( _DEC_WS_F9436F0C_Entropy_Runs ), [&]( uint32_t _ui32Format ) {
						const wchar_t wcSep = _ui32Format == 1 ? L'\t' : L',';
						CSecureWString swsOut = fJoin( vHeader, wcSep );
						AppendCrLf( swsOut );
						for ( auto & aRow : vRows ) {
							swsOut += fJoin( aRow, wcSep );
							AppendCrLf( swsOut );
						}
						return Utf8( swsOut, true );
					} );
				if ( wsPath.size() ) { SetMessage( _DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( vRows.size() ) + _DEC_WS_75E7A398__rows_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Copies the graph to the clipboard as a bitmap.
	 **/
	void CPeEntropyPage::CopyGraphImage() {
		if ( !m_pegGraph ) { return; }
		const LSW_RECT rGraph = m_pegGraph->ClientRect();
		const int iW = std::max<int>( int( rGraph.Width() ) + Scale( 24 ), Scale( 400 ) );
		const int iH = CPeEntropyGraph::PreferredHeight( m_ui32Display ) + Scale( 16 );
		std::vector<uint8_t> vRgb;
		if ( !m_pegGraph->Render( iW, iH, m_pegGraph->ViewStart(), m_pegGraph->ViewEnd(), vRgb ) ) {
			SetMessage( _DEC_WS_49B6B89E_The_graph_could_not_be_drawn_, true );
			return;
		}
		const size_t sRow = (size_t( iW ) * 3 + 3) & ~size_t( 3 );
		const size_t sBytes = sizeof( BITMAPINFOHEADER ) + sRow * size_t( iH );
		HGLOBAL hMem = ::GlobalAlloc( GMEM_MOVEABLE, sBytes );
		if ( !hMem ) { return; }
		uint8_t * pui8Dst = static_cast<uint8_t *>(::GlobalLock( hMem ));
		if ( !pui8Dst ) {
			::GlobalFree( hMem );
			return;
		}
		BITMAPINFOHEADER bihHeader = {};
		bihHeader.biSize = sizeof( bihHeader );
		bihHeader.biWidth = iW;
		bihHeader.biHeight = iH;
		bihHeader.biPlanes = 1;
		bihHeader.biBitCount = 24;
		bihHeader.biCompression = BI_RGB;
		bihHeader.biSizeImage = DWORD( sRow * size_t( iH ) );
		std::memcpy( pui8Dst, &bihHeader, sizeof( bihHeader ) );
		uint8_t * pui8Pixels = pui8Dst + sizeof( bihHeader );
		for ( int Y = 0; Y < iH; ++Y ) {
			const uint8_t * pui8Src = vRgb.data() + size_t( iH - 1 - Y ) * size_t( iW ) * 3;
			uint8_t * pui8Row = pui8Pixels + size_t( Y ) * sRow;
			for ( int X = 0; X < iW; ++X ) {
				pui8Row[X*3+0] = pui8Src[X*3+2];
				pui8Row[X*3+1] = pui8Src[X*3+1];
				pui8Row[X*3+2] = pui8Src[X*3+0];
			}
			for ( size_t P = size_t( iW ) * 3; P < sRow; ++P ) { pui8Row[P] = 0; }
		}
		::GlobalUnlock( hMem );
		bool bOk = false;
		if ( ::OpenClipboard( Wnd() ) ) {
			::EmptyClipboard();
			bOk = ::SetClipboardData( CF_DIB, hMem ) != NULL;
			::CloseClipboard();
		}
		if ( !bOk ) { ::GlobalFree( hMem ); }
		SetMessage( bOk ? _DEC_WS_58B7F42C_Copied_the_graph_to_the_clipboard_ : _DEC_WS_9E62CC05_The_clipboard_could_not_be_opened_, !bOk );
	}

	/**
	 * Shows the export dialog and writes the export.
	 **/
	void CPeEntropyPage::ExportAnalysis() {
		if ( !m_spResult || !m_ppoPeObject ) { return; }
		static E::MX_EXPORT s_eLast;
		E::MX_EXPORT eExport = s_eLast;
		if ( !CPeEntropyExportDialog::Show( this, eExport ) ) { return; }
		s_eLast = eExport;
		E::MX_EXPORT_SOURCE esSource;
		esSource.wsFile = m_ppoPeObject->GetPath();
		esSource.ui64FileSize = m_ppoPeObject->FileSize();
		esSource.prResult = m_spResult.get();
		esSource.pvRegions = &m_vRegions;
		esSource.dLow = m_dLow;
		esSource.dHigh = m_dHigh;
		esSource.ui64RangeStart = m_spResult->pParams.ui64Start;
		esSource.ui64RangeEnd = m_spResult->pParams.ui64Start + m_spResult->pParams.ui64Size;
		esSource.wsRangeName = m_sScope < m_vScopes.size() ? std::wstring( m_vScopes[m_sScope].swsName ) : std::wstring();
		switch ( eExport.ui32Range ) {
			case E::MX_ER_VISIBLE : {
				if ( m_pegGraph ) {
					esSource.ui64RangeStart = m_pegGraph->ViewStart();
					esSource.ui64RangeEnd = m_pegGraph->ViewEnd();
					esSource.wsRangeName = _DEC_WS_1474F307_Visible_graph_range;
				}
				break;
			}
			case E::MX_ER_REGION : {
				if ( m_sSelRegion < m_vRegions.size() ) {
					esSource.ui64RangeStart = m_vRegions[m_sSelRegion].ui64Offset;
					esSource.ui64RangeEnd = m_vRegions[m_sSelRegion].ui64Offset + m_vRegions[m_sSelRegion].ui64Size;
					esSource.wsRangeName = m_vRegions[m_sSelRegion].wsName;
				}
				break;
			}
			case E::MX_ER_WINDOW : {
				if ( m_sSelWindow < m_spResult->vWindows.size() ) {
					esSource.ui64RangeStart = m_spResult->vWindows[m_sSelWindow].ui64Offset;
					esSource.ui64RangeEnd = esSource.ui64RangeStart + m_spResult->vWindows[m_sSelWindow].ui32Size;
					esSource.wsRangeName = _DEC_WS_E5ABCAC6_Selected_window;
				}
				break;
			}
			default : {}
		}
		if ( eExport.ui32Include & E::MX_EI_HISTOGRAMS ) {
			esSource.vHistograms.push_back( { std::wstring( _DEC_WS_00AF55D3_scope ), m_spResult->hScope } );
			if ( m_bFileKnown ) { esSource.vHistograms.push_back( { std::wstring( _DEC_WS_8C9F3610_file ), m_hFile } ); }
			if ( eExport.ui32Range == E::MX_ER_REGION && m_sSelRegion < m_vRegions.size() && m_vRegions[m_sSelRegion].bStats ) { esSource.vHistograms.push_back( { std::wstring( _DEC_WS_0F62F176_region ), m_vRegions[m_sSelRegion].hHistogram } ); }
			if ( m_sSelWindow < m_spResult->vWindows.size() ) {
				LoadWindowBytes();
				if ( m_vWindowBytes.size() ) {
					E::MX_HISTOGRAM hWin;
					hWin.Add( m_vWindowBytes.data(), m_vWindowBytes.size() );
					esSource.vHistograms.push_back( { std::wstring( _DEC_WS_8BE4F9DD_window ), hWin } );
				}
			}
		}
		const CSecureWString swsNames[6] = { _DEC_WS_EE57A1D5_CSV____csv_, _DEC_WS_EC1D9B45_Tab_separated_text____tsv_, _DEC_WS_A8C628DB_JSON____json_, _DEC_WS_66375CCD_Plain_text____txt_, _DEC_WS_060EAFB2_PNG_image____png_, _DEC_WS_C02008C1_SVG_image____svg_ };
		const CSecureWString swsPatterns[6] = { _DEC_WS_FA5B93F0___csv, _DEC_WS_E3322605___tsv, _DEC_WS_2347ECCF___json, _DEC_WS_EEC89EE2___txt, _DEC_WS_71E7C237___png, _DEC_WS_F1BAE437___svg };
		const CSecureWString swsExts[6] = { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv, _DEC_WS_F2909C21__json, _DEC_WS_82DF8146__txt, _DEC_WS_1DF0DD93__png, _DEC_WS_9DADFB93__svg };
		const uint32_t ui32F = std::min<uint32_t>( eExport.ui32Format, 5 );
		std::wstring wsDefault = _DEC_WS_31A8F9E1_Entropy;
		if ( m_ppoPeObject->GetPath().size() ) {
			const std::wstring & wsPath = m_ppoPeObject->GetPath();
			size_t sSlash = 0;
			for ( size_t I = 0; I < wsPath.size(); ++I ) {
				if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sSlash = I + 1; }
			}
			wsDefault = wsPath.substr( sSlash ) + _DEC_WS_FF2DA23C__entropy;
		}
		const std::wstring wsOut = SaveFile( { { swsNames[ui32F], swsPatterns[ui32F] } }, { swsExts[ui32F] }, wsDefault, [&]( uint32_t ) {
			if ( ui32F == E::MX_EF_PNG ) {
				std::vector<uint8_t> vRgb;
				const int iW = Scale( 1600 ) > 1600 ? Scale( 1600 ) : 1600;
				const int iH = CPeEntropyGraph::PreferredHeight( m_ui32Display ) * iW / std::max( int( m_pegGraph ? m_pegGraph->ClientRect().Width() : iW ), 1 );
				if ( !m_pegGraph || !m_pegGraph->Render( iW, std::clamp( iH, Scale( 260 ), Scale( 900 ) ), esSource.ui64RangeStart, esSource.ui64RangeEnd, vRgb ) ) { return std::vector<uint8_t>(); }
				return E::EncodePng( vRgb.data(), uint32_t( iW ), uint32_t( vRgb.size() / (size_t( iW ) * 3) ) );
			}
			if ( ui32F == E::MX_EF_SVG ) { return Utf8( E::ExportSvg( esSource, 1600, 480 ), false ); }
			return Utf8( E::ExportText( eExport, esSource ), ui32F != E::MX_EF_JSON );
		} );
		if ( wsOut.size() ) { SetMessage( _DEC_WS_E65E23E2_Exported_the_analysis_to_ + CSecureWString( wsOut ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Asks for a file name and writes bytes.
	 *
	 * \param _vFilters Pairs of filter names and patterns.
	 * \param _vExtensions The default extension of each filter.
	 * \param _wsDefault The default file name.
	 * \param _fData Returns the bytes for the chosen filter (0-based).
	 * \return Returns the path written, or an empty string.
	 **/
	std::wstring CPeEntropyPage::SaveFile( const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters, const std::vector<CSecureWString> &_vExtensions,
		const std::wstring &_wsDefault, const std::function<std::vector<uint8_t> ( uint32_t )> &_fData ) {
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
		ofnFile.hwndOwner = Wnd();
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
			const bool bHas = wsPath.size() >= wsExt.size() && Folded( wsPath.substr( wsPath.size() - wsExt.size() ) ) == Folded( wsExt );
			if ( !bHas && wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += wsExt; }
		}
		HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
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
		::SetCursor( hOld );
		if ( !bOk ) {
			SetMessage( _DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ), true );
			return std::wstring();
		}
		return wsPath;
	}

	/**
	 * Sets the message shown under the graph.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeEntropyPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		Layout();
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeEntropyPage::ContentWidth() const {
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
	int CPeEntropyPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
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
		const bool bRes = m_spResult && m_spResult->bOk;
		std::vector<MX_PART> vParts = {
			{ _DEC_WS_C8F49669_File_, m_ppoPeObject ? Bytes( m_ppoPeObject->FileSize() ) : swsDash, cColors.crText },
			{ _DEC_WS_0397068D_File_H_, m_bFileKnown ? Ent( m_hFile.Entropy() ) : swsDash, cColors.crText },
			{ _DEC_WS_CEBC7D1A_Scope_H_, bRes ? Ent( m_spResult->dScope ) : swsDash, cColors.crText },
			{ _DEC_WS_8A46F920_Windows_, bRes ? CPeFormat::Dec( m_spResult->vWindows.size() ) : swsDash, cColors.crText },
			{ _DEC_WS_CA2C480D_Window_min___max_, bRes ? CSecureWString( Ent( m_spResult->dMin ) + _DEC_WS_EE7E8757____ + Ent( m_spResult->dMax ) ) : swsDash, cColors.crText },
		};
		if ( m_spJob ) {
			const uint64_t ui64Done = std::min( m_spJob->aui64Progress.load(), m_spJob->ui64Total );
			vParts.push_back( { _DEC_WS_8CCCEAEC_Calculating_, CPeFormat::Fixed( double( ui64Done ) * 100.0 / double( std::max<uint64_t>( m_spJob->ui64Total, 1 ) ), 0 ) + _DEC_WS_99063BCA__, cColors.crWarning } );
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
	int CPeEntropyPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeEntropyPage::ControlText( const CWidget * _pwControl ) {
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
	 * Parses a number in decimal or hexadecimal (0x prefix, h suffix, or hexadecimal digits).
	 *
	 * \param _wsText The text.
	 * \param _ui64Value Receives the number.
	 * \return Returns true if the text is a number.
	 **/
	bool CPeEntropyPage::ParseNumber( const std::wstring &_wsText, uint64_t &_ui64Value ) {
		std::wstring wsT;
		for ( wchar_t wcC : _wsText ) {
			if ( wcC != L' ' && wcC != L',' && wcC != L'_' && wcC != L'\t' ) { wsT.push_back( wcC ); }
		}
		if ( wsT.empty() ) { return false; }
		bool bHex = false;
		if ( wsT.size() > 2 && wsT[0] == L'0' && (wsT[1] == L'x' || wsT[1] == L'X') ) {
			wsT = wsT.substr( 2 );
			bHex = true;
		}
		else if ( wsT.size() > 1 && (wsT.back() == L'h' || wsT.back() == L'H') ) {
			wsT.pop_back();
			bHex = true;
		}
		for ( wchar_t wcC : wsT ) { bHex = bHex || (wcC >= L'a' && wcC <= L'f') || (wcC >= L'A' && wcC <= L'F'); }
		uint64_t ui64V = 0;
		for ( wchar_t wcC : wsT ) {
			uint32_t ui32D = 0;
			if ( wcC >= L'0' && wcC <= L'9' ) { ui32D = uint32_t( wcC - L'0' ); }
			else if ( bHex && wcC >= L'a' && wcC <= L'f' ) { ui32D = uint32_t( wcC - L'a' + 10 ); }
			else if ( bHex && wcC >= L'A' && wcC <= L'F' ) { ui32D = uint32_t( wcC - L'A' + 10 ); }
			else { return false; }
			const uint64_t ui64Base = bHex ? 16 : 10;
			if ( ui64V > (UINT64_MAX - ui32D) / ui64Base ) { return false; }
			ui64V = ui64V * ui64Base + ui32D;
		}
		_ui64Value = ui64V;
		return true;
	}

	/**
	 * Parses a threshold.
	 *
	 * \param _wsText The text.
	 * \param _dValue Receives the value.
	 * \return Returns true if the text is a number from 0 to 8.
	 **/
	bool CPeEntropyPage::ParseThreshold( const std::wstring &_wsText, double &_dValue ) {
		double dV = 0.0, dScale = 0.0;
		bool bAny = false;
		for ( wchar_t wcC : _wsText ) {
			if ( wcC == L' ' ) { continue; }
			if ( wcC == L'.' || wcC == L',' ) {
				if ( dScale != 0.0 ) { return false; }
				dScale = 0.1;
				continue;
			}
			if ( wcC < L'0' || wcC > L'9' ) { return false; }
			bAny = true;
			if ( dScale == 0.0 ) { dV = dV * 10.0 + double( wcC - L'0' ); }
			else {
				dV += dScale * double( wcC - L'0' );
				dScale *= 0.1;
			}
			if ( dV > 8.0 ) { return false; }
		}
		if ( !bAny ) { return false; }
		_dValue = dV;
		return true;
	}

	/**
	 * Draws the control.
	 **/
	void CPeEntropyPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_31A8F9E1_Entropy;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			const CSecureWString swsChip = _DEC_WS_1E7BA2B3_Shannon + CPeFormat::Dot() + _DEC_WS_84966F23_byte_distribution;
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
		fCard( m_rToolCard );
		fCard( m_rGraphCard );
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
	CWidget::LSW_HANDLED CPeEntropyPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeEntropyPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			auto fChecked = [&]( CWidget * _pwCheck ) { return _pwCheck && ::SendMessageW( _pwCheck->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED; };
			auto fRefresh = [&]() {
				UpdateAll();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			auto fHex = [&]( uint64_t _ui64Offset, uint64_t _ui64Size ) {
				if ( m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) ); }
			};
			const bool bSel = m_spResult && m_sSelWindow < m_spResult->vWindows.size();
			switch ( _wId ) {
				case MX_CI_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_sScope = fSel( m_pwScope, uint32_t( m_vScopes.size() ? m_vScopes.size() - 1 : 0 ), 0 );
						if ( m_sScope < m_vScopes.size() && m_vScopes[m_sScope].ui32Kind == MX_SK_CUSTOM ) {
							SetMessage( _DEC_WS_F8B790CC_Enter_a_start_offset_and_a_length__then_click_Apply_Range_, false );
							Layout();
						}
						else {
							SetMessage( CSecureWString(), false );
							StartAnalysis();
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_WINDOW : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Window = 256U << fSel( m_pwWindow, 8, 2 );
						StartAnalysis();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STRIDE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						static const uint32_t s_ui32Divs[3] = { 1, 2, 4 };
						m_ui32StrideDiv = s_ui32Divs[fSel( m_pwStride, 2, 1 )];
						StartAnalysis();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_LOW : {}
				case MX_CI_HIGH : {
					if ( _wCtrlCode == EN_CHANGE ) {
						double dLow = m_dLow, dHigh = m_dHigh;
						const bool bLow = ParseThreshold( ControlText( m_pwLow ), dLow );
						const bool bHigh = ParseThreshold( ControlText( m_pwHigh ), dHigh );
						if ( !bLow || !bHigh ) { SetMessage( _DEC_WS_F94C34C8_Thresholds_must_be_numbers_from_0_0_to_8_0_, true ); }
						else if ( dLow >= dHigh ) { SetMessage( _DEC_WS_4015E716_The_low_threshold_must_be_below_the_high_threshold_, true ); }
						else if ( dLow != m_dLow || dHigh != m_dHigh ) {
							m_dLow = dLow;
							m_dHigh = dHigh;
							SetMessage( CSecureWString(), false );
							ThresholdsChanged();
						}
						else if ( m_bMessageError ) { SetMessage( CSecureWString(), false ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DISPLAY : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Display = fSel( m_pwDisplay, 2, 0 );
						if ( m_pegGraph ) { m_pegGraph->SetOptions( m_dLow, m_dHigh, m_ui32Display, m_bBoundaries ); }
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CLASS : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32RunFilter = fSel( m_pwClass, 2, 0 );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DIST_OF : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32DistSource = fSel( m_pwDistOf, 2, 0 );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
			if ( _wCtrlCode != BN_CLICKED ) { return LSW_H_CONTINUE; }
			switch ( _wId ) {
				case MX_CI_EXPORT : {
					ExportAnalysis();
					return LSW_H_HANDLED;
				}
				case MX_CI_APPLY : {
					uint64_t ui64Start = 0, ui64Len = 0;
					const uint64_t ui64File = m_ppoPeObject ? m_ppoPeObject->FileSize() : 0;
					if ( !ParseNumber( ControlText( m_pwStart ), ui64Start ) || !ParseNumber( ControlText( m_pwLength ), ui64Len ) ) { SetMessage( _DEC_WS_C3BC63D9_Enter_the_start_and_length_in_decimal_or_hexadecimal__0x_prefix__, true ); }
					else if ( !ui64Len ) { SetMessage( _DEC_WS_0BFBC483_The_length_must_not_be_0_, true ); }
					else if ( ui64Start >= ui64File ) { SetMessage( _DEC_WS_94CD7907_The_start_is_beyond_the_end_of_the_file__ + CPeFormat::Hex( ui64File, 8 ) + _DEC_WS_D94980DB___, true ); }
					else {
						if ( ui64Len > ui64File - ui64Start ) {
							ui64Len = ui64File - ui64Start;
							SetMessage( _DEC_WS_0DA127CB_The_length_was_shortened_to_the_end_of_the_file_, false );
						}
						else { SetMessage( CSecureWString(), false ); }
						m_ui64CustomStart = ui64Start;
						m_ui64CustomSize = ui64Len;
						StartAnalysis();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_BOUNDARIES : {
					m_bBoundaries = fChecked( m_pwBoundaries );
					if ( m_pegGraph ) { m_pegGraph->SetOptions( m_dLow, m_dHigh, m_ui32Display, m_bBoundaries ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_GAPS : {
					m_bGaps = fChecked( m_pwGaps );
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_LOG : {
					m_bLog = fChecked( m_pwLog );
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_PREV : {
					if ( bSel && m_sSelWindow > 0 ) { SelectWindow( m_sSelWindow - 1, true ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_NEXT : {
					if ( bSel && m_sSelWindow + 1 < m_spResult->vWindows.size() ) { SelectWindow( m_sSelWindow + 1, true ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_ZOOM_IN : {
					if ( m_pegGraph && m_spResult ) {
						const uint64_t ui64C = bSel ? m_spResult->vWindows[m_sSelWindow].ui64Offset + m_spResult->vWindows[m_sSelWindow].ui32Size / 2 : (m_pegGraph->ViewStart() + m_pegGraph->ViewEnd()) / 2;
						m_pegGraph->Zoom( 0.5, ui64C );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ZOOM_OUT : {
					if ( m_pegGraph ) { m_pegGraph->Zoom( 2.0, (m_pegGraph->ViewStart() + m_pegGraph->ViewEnd()) / 2 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_RESET_ZOOM : {
					if ( m_pegGraph ) { m_pegGraph->ResetZoom(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_WINDOW_IN_HEX : {}
				case MX_CI_WINDOW_IN_HEX_2 : {
					if ( bSel ) { fHex( m_spResult->vWindows[m_sSelWindow].ui64Offset, m_spResult->vWindows[m_sSelWindow].ui32Size ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_VIEW_DIST : {
					m_ui32DistSource = MX_DS_WINDOW;
					if ( m_pwDistOf ) { ::SendMessageW( m_pwDistOf->Wnd(), CB_SETCURSEL, MX_DS_WINDOW, 0 ); }
					if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_T_DISTRIBUTION, false ); }
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_ANALYZE_REGION : {
					if ( m_sSelRegion < m_vRegions.size() ) { AnalyzeRange( m_vRegions[m_sSelRegion].ui64Offset, m_vRegions[m_sSelRegion].ui64Size ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_REGION_IN_HEX : {
					if ( m_sSelRegion < m_vRegions.size() ) { fHex( m_vRegions[m_sSelRegion].ui64Offset, m_vRegions[m_sSelRegion].ui64Size ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_SECTION : {
					if ( m_sSelRegion < m_vRegions.size() && m_vRegions[m_sSelRegion].ui8Kind == E::MX_RK_SECTION && m_fOnAction ) { m_fOnAction( MX_A_GO_TO_SECTION, m_vRegions[m_sSelRegion].sSection, 0 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_ZOOM_RUN : {
					if ( m_sSelRun < m_vRuns.size() && m_pegGraph ) {
						const E::MX_RUN & rRun = m_vRuns[m_sSelRun];
						const uint64_t ui64Pad = std::max<uint64_t>( (rRun.ui64End - rRun.ui64Start) / 8, m_ui32Window );
						m_pegGraph->SetView( rRun.ui64Start > ui64Pad ? rRun.ui64Start - ui64Pad : 0, rRun.ui64End + ui64Pad, true );
						SelectWindow( rRun.sFirst, false );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_RUN_IN_HEX : {
					if ( m_sSelRun < m_vRuns.size() ) { fHex( m_vRuns[m_sSelRun].ui64Start, m_vRuns[m_sSelRun].ui64End - m_vRuns[m_sSelRun].ui64Start ); }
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
	CWidget::LSW_HANDLED CPeEntropyPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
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
	CWidget::LSW_HANDLED CPeEntropyPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeEntropyPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const int iPage = std::max( int( ClientRect().Height() ) - Scale( 40 ), Scale( 40 ) );
		switch ( _uiKeyCode ) {
			case VK_UP : { SetScrollY( m_iScrollY - Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_DOWN : { SetScrollY( m_iScrollY + Scale( 40 ) ); return LSW_H_HANDLED; }
			case VK_PRIOR : { SetScrollY( m_iScrollY - iPage ); return LSW_H_HANDLED; }
			case VK_NEXT : { SetScrollY( m_iScrollY + iPage ); return LSW_H_HANDLED; }
			case VK_HOME : { SetScrollY( 0 ); return LSW_H_HANDLED; }
			case VK_END : { SetScrollY( m_iContentH ); return LSW_H_HANDLED; }
			case VK_LEFT : {
				if ( m_spResult && m_sSelWindow > 0 && m_sSelWindow < m_spResult->vWindows.size() ) { SelectWindow( m_sSelWindow - 1, true ); }
				return LSW_H_HANDLED;
			}
			case VK_RIGHT : {
				if ( m_spResult && m_sSelWindow + 1 < m_spResult->vWindows.size() ) { SelectWindow( m_sSelWindow + 1, true ); }
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
