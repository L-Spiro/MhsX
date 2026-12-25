#include "MXPeSignaturesPage.h"
#include "MXPeFormat.h"
#include "../Files/MXFile.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <chrono>

namespace mx {

	namespace {

		typedef CPeSignatures											G;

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
			return _wcC;
		}

		std::wstring													Folded( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aChar : wsRet ) { aChar = Fold( aChar ); }
			return wsRet;
		}

		CSecureWString													HexText( const std::vector<uint8_t> &_vBytes ) {
			return _vBytes.empty() ? CPeFormat::Dash() : CSecureWString( CAsn1::Hex( _vBytes.data(), _vBytes.size() ) );
		}

		CSecureWString													Plural( uint64_t _ui64Count, const CSecureWString &_swsOne, const CSecureWString &_swsMany ) {
			return Grouped( _ui64Count ) + CSecureWString( 1, L' ' ) + (_ui64Count == 1 ? _swsOne : _swsMany);
		}

		int64_t															NowUnix() {
			return int64_t( std::chrono::duration_cast<std::chrono::seconds>( std::chrono::system_clock::now().time_since_epoch() ).count() );
		}

		CSecureWString													DateOnly( int64_t _i64Time ) {
			const std::wstring wsFull = CAsn1::TimeText( _i64Time );
			return CSecureWString( wsFull.substr( 0, std::min<size_t>( wsFull.size(), 10 ) ) );
		}

		CSecureWString													Base64( const std::vector<uint8_t> &_vData ) {
			const CSecureWString swsTable = _DEC_WS_661F2DDD_ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789__;
			CSecureWString swsRet;
			size_t sLine = 0;
			for ( size_t I = 0; I < _vData.size(); I += 3 ) {
				const uint32_t ui32B = (uint32_t( _vData[I] ) << 16) | (I + 1 < _vData.size() ? uint32_t( _vData[I+1] ) << 8 : 0) | (I + 2 < _vData.size() ? uint32_t( _vData[I+2] ) : 0);
				swsRet.push_back( swsTable[(ui32B >> 18) & 0x3F] );
				swsRet.push_back( swsTable[(ui32B >> 12) & 0x3F] );
				swsRet.push_back( I + 1 < _vData.size() ? swsTable[(ui32B >> 6) & 0x3F] : L'=' );
				swsRet.push_back( I + 2 < _vData.size() ? swsTable[ui32B & 0x3F] : L'=' );
				sLine += 4;
				if ( sLine == 64 ) {
					AppendCrLf( swsRet );
					sLine = 0;
				}
			}
			if ( sLine ) { AppendCrLf( swsRet ); }
			return swsRet;
		}

		std::vector<uint8_t>											Utf8( const std::wstring &_wsText, bool _bBom ) {
			std::vector<uint8_t> vRet;
			if ( _bBom ) { vRet = { 0xEF, 0xBB, 0xBF }; }
			if ( _wsText.empty() ) { return vRet; }
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), int( std::min<size_t>( _wsText.size(), 0x7FFFFFFF ) ), NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = vRet.size();
				vRet.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, _wsText.data(), int( std::min<size_t>( _wsText.size(), 0x7FFFFFFF ) ), reinterpret_cast<char *>(vRet.data() + sStart), iLen, NULL, NULL );
			}
			return vRet;
		}

		bool															ReadWholeFile( const std::wstring &_wsPath, uint64_t _ui64Max, std::vector<uint8_t> &_vData ) {
			_vData.clear();
			CFile fFile;
			if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) { return false; }
			const uint64_t ui64Size = fFile.Size();
			if ( !ui64Size || ui64Size > _ui64Max ) { return false; }
			_vData.resize( size_t( ui64Size ) );
			if ( fFile.MovePointerTo( 0 ) != 0 ) { return false; }
			return fFile.Read( _vData.data(), DWORD( ui64Size ) ) == DWORD( ui64Size );
		}

	}	// namespace

	// == CPeSignatureChart.
	/**
	 * Shows chain cards.
	 *
	 * \param _vCards The cards, root first.
	 * \param _sSelected The selected card.
	 **/
	void CPeSignatureChart::SetChain( const std::vector<MX_CARD> &_vCards, size_t _sSelected ) {
		m_bTimeline = false;
		m_vCards = _vCards;
		m_sSelected = _sSelected;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows a timeline.
	 *
	 * \param _vSpans The periods.
	 * \param _vMarks The moments.
	 * \param _swsMessage Shown when there is nothing to draw.
	 **/
	void CPeSignatureChart::SetTimeline( const std::vector<MX_SPAN> &_vSpans, const std::vector<MX_MARK> &_vMarks, const CSecureWString &_swsMessage ) {
		m_bTimeline = true;
		m_vSpans = _vSpans;
		m_vMarks = _vMarks;
		m_swsMessage = _swsMessage;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed to draw everything.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeSignatureChart::PreferredHeight() const {
		const int iSmallH = FontHeight( MX_F_SMALL );
		if ( m_bTimeline ) {
			if ( m_vSpans.empty() ) { return iSmallH * 2 + Scale( 8 ); }
			return Scale( 8 ) + iSmallH + Scale( 6 ) + int( m_vSpans.size() ) * (Scale( 22 ) + Scale( 10 )) + Scale( 6 ) + iSmallH * 2 + Scale( 10 ) + iSmallH + Scale( 4 );
		}
		if ( m_vCards.empty() ) { return iSmallH * 2 + Scale( 8 ); }
		const int iCardH = FontHeight( MX_F_SMALL ) * 2 + FontHeight( MX_F_BOLD ) + Scale( 22 );
		return int( m_vCards.size() ) * iCardH + int( m_vCards.size() - 1 ) * Scale( 22 ) + Scale( 2 );
	}

	/**
	 * Gets the rectangle of a card.
	 *
	 * \param _sIdx The card.
	 * \param _iWidth The width of the control.
	 * \return Returns the rectangle.
	 **/
	LSW_RECT CPeSignatureChart::CardRect( size_t _sIdx, int _iWidth ) const {
		const int iCardH = FontHeight( MX_F_SMALL ) * 2 + FontHeight( MX_F_BOLD ) + Scale( 22 );
		const int iTop = int( _sIdx ) * (iCardH + Scale( 22 ));
		const int iIndent = std::min( int( _sIdx ) * Scale( 18 ), Scale( 72 ) );
		return LSW_RECT( iIndent, iTop, std::max( _iWidth - 1, iIndent + Scale( 40 ) ), iTop + iCardH );
	}

	/**
	 * Draws the control.
	 **/
	void CPeSignatureChart::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		if ( m_bTimeline ) {
			DrawTimeline( _hDc, _rClient );
			return;
		}
		if ( m_vCards.empty() ) {
			Text( _hDc, m_swsMessage.size() ? m_swsMessage.c_str() : _DEC_WS_18CD9C2F_There_are_no_certificates_to_show_.c_str(), _rClient, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		const int iW = int( _rClient.Width() );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		for ( size_t I = 0; I < m_vCards.size(); ++I ) {
			const MX_CARD & cCard = m_vCards[I];
			const LSW_RECT rCard = CardRect( I, iW );
			if ( I + 1 < m_vCards.size() ) {
				const LSW_RECT rNext = CardRect( I + 1, iW );
				const int iX = rCard.left + Scale( 18 );
				LSW_RECT rLine( iX, rCard.bottom, iX + Scale( 2 ), rNext.top + rNext.Height() / 2 );
				::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
				LSW_RECT rElbow( iX, rLine.bottom - Scale( 1 ), rNext.left, rLine.bottom + Scale( 1 ) );
				if ( rElbow.right > rElbow.left ) { ::FillRect( _hDc, &rElbow, lsw::CBase::BrushCache().Brush( cColors.crBorder ) ); }
				const CSecureWString swsIssued = _DEC_WS_59AEFA44_issued;
				Text( _hDc, swsIssued.c_str(), LSW_RECT( iX + Scale( 8 ), rCard.bottom, iX + Scale( 160 ), rNext.top ), MX_F_SMALL, cColors.crSubtle, uiLine );
			}
			const bool bSel = I == m_sSelected;
			FillRoundRect( _hDc, rCard, Scale( 6 ), bSel ? Blend( cColors.crBack, cColors.crAccent, 0.10 ) : cColors.crCard, bSel ? cColors.crAccent : cColors.crBorder, true );
			const COLORREF crStripe = cCard.crStripe == CLR_INVALID ? cColors.crSubtle : cCard.crStripe;
			LSW_RECT rStripe( rCard.left + Scale( 1 ), rCard.top + Scale( 6 ), rCard.left + Scale( 5 ), rCard.bottom - Scale( 6 ) );
			FillRoundRect( _hDc, rStripe, Scale( 2 ), crStripe, crStripe, false );
			const int iL = rCard.left + Scale( 14 );
			int iBadgeW = 0;
			if ( cCard.swsBadge.size() ) {
				const COLORREF crBadge = cCard.crBadge == CLR_INVALID ? cColors.crSubtle : cCard.crBadge;
				iBadgeW = TextWidth( _hDc, cCard.swsBadge.c_str(), MX_F_SMALL ) + Scale( 16 );
				LSW_RECT rBadge( rCard.right - Scale( 10 ) - iBadgeW, rCard.top + Scale( 8 ), rCard.right - Scale( 10 ), rCard.top + Scale( 8 ) + iSmallH + Scale( 6 ) );
				FillRoundRect( _hDc, rBadge, rBadge.Height() / 2, Blend( cColors.crBack, crBadge, 0.15 ), Blend( cColors.crBack, crBadge, 0.5 ), true );
				Text( _hDc, cCard.swsBadge.c_str(), rBadge, MX_F_SMALL, crBadge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
			int iY = rCard.top + Scale( 8 );
			Text( _hDc, cCard.swsRole.c_str(), LSW_RECT( iL, iY, rCard.right - Scale( 20 ) - iBadgeW, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			iY += iSmallH + Scale( 2 );
			Text( _hDc, cCard.swsName.c_str(), LSW_RECT( iL, iY, rCard.right - Scale( 12 ), iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
			iY += iBoldH + Scale( 2 );
			Text( _hDc, cCard.swsDetails.c_str(), LSW_RECT( iL, iY, rCard.right - Scale( 12 ), iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
		}
	}

	/**
	 * Draws the timeline.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CPeSignatureChart::DrawTimeline( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		const int iSmallH = FontHeight( MX_F_SMALL );
		if ( m_vSpans.empty() ) {
			Text( _hDc, m_swsMessage.c_str(), _rClient, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		int64_t i64Min = INT64_MAX, i64Max = INT64_MIN;
		for ( auto & aSpan : m_vSpans ) {
			i64Min = std::min( i64Min, aSpan.i64Start );
			i64Max = std::max( i64Max, aSpan.i64End );
		}
		for ( auto & aMark : m_vMarks ) {
			i64Min = std::min( i64Min, aMark.i64Time );
			i64Max = std::max( i64Max, aMark.i64Time );
		}
		if ( i64Max <= i64Min ) { i64Max = i64Min + 86400; }
		const int64_t i64Pad = std::max<int64_t>( (i64Max - i64Min) / 20, 86400 );
		i64Min -= i64Pad;
		i64Max += i64Pad;
		int iLabelW = Scale( 60 );
		for ( auto & aSpan : m_vSpans ) { iLabelW = std::max( iLabelW, TextWidth( _hDc, aSpan.swsLabel.c_str(), MX_F_SMALL ) + Scale( 12 ) ); }
		iLabelW = std::min( iLabelW, int( _rClient.Width() ) / 3 );
		const int iLeft = iLabelW;
		const int iRight = int( _rClient.Width() ) - Scale( 4 );
		auto fX = [&]( int64_t _i64T ) {
			const double dF = double( _i64T - i64Min ) / double( i64Max - i64Min );
			return iLeft + int( dF * double( std::max( iRight - iLeft, 1 ) ) );
		};
		int iY = Scale( 8 );
		{
			const int iYears = int( (i64Max - i64Min) / (365 * 86400) );
			const int iStep = iYears > 40 ? 10 : (iYears > 16 ? 5 : (iYears > 6 ? 2 : 1));
			for ( int iYear = 1970; iYear < 2200; iYear += 1 ) {
				const int64_t i64Days = int64_t( iYear - 1970 ) * 365 + int64_t( (iYear - 1) / 4 - (iYear - 1) / 100 + (iYear - 1) / 400 - 477 );
				const int64_t i64T = i64Days * 86400;
				if ( i64T < i64Min ) { continue; }
				if ( i64T > i64Max ) { break; }
				if ( (iYear % iStep) != 0 ) { continue; }
				const int iX = fX( i64T );
				LSW_RECT rTick( iX, iY + iSmallH + Scale( 2 ), iX + 1, iY + iSmallH + Scale( 6 ) + int( m_vSpans.size() ) * Scale( 32 ) );
				::FillRect( _hDc, &rTick, lsw::CBase::BrushCache().Brush( Blend( cColors.crBack, cColors.crBorder, 0.6 ) ) );
				const CSecureWString swsYear = CPeFormat::Dec( uint64_t( iYear ) );
				const int iTw = TextWidth( _hDc, swsYear.c_str(), MX_F_SMALL );
				Text( _hDc, swsYear.c_str(), LSW_RECT( iX - iTw / 2, iY, iX + iTw / 2 + Scale( 2 ), iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
		}
		iY += iSmallH + Scale( 6 );
		const int iBarsTop = iY;
		for ( auto & aSpan : m_vSpans ) {
			const int iBarH = Scale( 22 );
			Text( _hDc, aSpan.swsLabel.c_str(), LSW_RECT( 0, iY, iLabelW - Scale( 8 ), iY + iBarH ), MX_F_SMALL, cColors.crText, uiLine );
			LSW_RECT rTrack( iLeft, iY + Scale( 4 ), iRight, iY + iBarH - Scale( 4 ) );
			FillRoundRect( _hDc, rTrack, Scale( 3 ), cColors.crPanel, cColors.crPanel, false );
			LSW_RECT rBar( fX( aSpan.i64Start ), iY + Scale( 4 ), std::max( fX( aSpan.i64End ), fX( aSpan.i64Start ) + Scale( 3 ) ), iY + iBarH - Scale( 4 ) );
			FillRoundRect( _hDc, rBar, Scale( 3 ), Blend( cColors.crBack, aSpan.crColor, 0.55 ), aSpan.crColor, true );
			iY += iBarH + Scale( 10 );
		}
		const int iBarsBottom = iY - Scale( 6 );
		int iLabelY = iY;
		int iLastRight = INT_MIN;
		for ( auto & aMark : m_vMarks ) {
			const int iX = fX( aMark.i64Time );
			LSW_RECT rLine( iX - Scale( 1 ), iBarsTop - Scale( 4 ), iX + Scale( 1 ), iBarsBottom + Scale( 4 ) );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( aMark.crColor ) );
			LSW_RECT rDot( iX - Scale( 4 ), iBarsTop - Scale( 8 ), iX + Scale( 4 ), iBarsTop );
			FillRoundRect( _hDc, rDot, Scale( 4 ), aMark.crColor, aMark.crColor, false );
			const int iTw = TextWidth( _hDc, aMark.swsLabel.c_str(), MX_F_SMALL );
			int iTx = std::clamp( iX - iTw / 2, 0, std::max( iRight - iTw, 0 ) );
			int iTy = iLabelY;
			if ( iTx < iLastRight + Scale( 8 ) ) { iTy += iSmallH + Scale( 2 ); }
			else { iLastRight = iTx + iTw; }
			Text( _hDc, aMark.swsLabel.c_str(), LSW_RECT( iTx, iTy, iTx + iTw + Scale( 2 ), iTy + iSmallH ), MX_F_SMALL, aMark.crColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		}
		iY = iLabelY + iSmallH * 2 + Scale( 10 );
		int iX = 0;
		for ( auto & aSpan : m_vSpans ) {
			const CSecureWString swsText = aSpan.swsLabel + _DEC_WS_5F1EEC4E___ + DateOnly( aSpan.i64Start ) + _DEC_WS_0B85E70E__to_ + DateOnly( aSpan.i64End );
			const int iTw = TextWidth( _hDc, swsText.c_str(), MX_F_SMALL );
			FillRoundRect( _hDc, LSW_RECT( iX, iY + Scale( 2 ), iX + Scale( 10 ), iY + iSmallH - Scale( 2 ) ), Scale( 2 ), aSpan.crColor, aSpan.crColor, false );
			Text( _hDc, swsText.c_str(), LSW_RECT( iX + Scale( 14 ), iY, iX + Scale( 14 ) + iTw + Scale( 2 ), iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			iX += Scale( 14 ) + iTw + Scale( 18 );
		}
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSignatureChart::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		if ( m_bTimeline ) { return LSW_H_HANDLED; }
		const int iW = int( ClientRect().Width() );
		for ( size_t I = 0; I < m_vCards.size(); ++I ) {
			const LSW_RECT rCard = CardRect( I, iW );
			if ( _pCursorPos.x >= rCard.left && _pCursorPos.x < rCard.right && _pCursorPos.y >= rCard.top && _pCursorPos.y < rCard.bottom ) {
				m_sSelected = I;
				::InvalidateRect( Wnd(), NULL, FALSE );
				if ( m_fOnSelect ) { m_fOnSelect( I ); }
				break;
			}
		}
		return LSW_H_HANDLED;
	}

	// == CPeSignatureBytes.
	/**
	 * Sets the bytes.
	 *
	 * \param _ui64Base The file offset of the first byte.
	 * \param _vBytes The bytes.
	 * \param _vKinds One CPeSignatures::MX_BYTE_KIND per byte.
	 * \param _swsMessage Shown when there are no bytes.
	 **/
	void CPeSignatureBytes::SetData( uint64_t _ui64Base, const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vKinds, const CSecureWString &_swsMessage ) {
		const bool bSame = m_ui64Base == _ui64Base && m_vBytes.size() == _vBytes.size();
		m_ui64Base = _ui64Base;
		m_vBytes = _vBytes;
		m_vKinds = _vKinds;
		m_vKinds.resize( m_vBytes.size(), G::MX_BK_SIGNED_DATA );
		m_swsMessage = _swsMessage;
		if ( !bSame ) { m_iScrollY = 0; }
		UpdateHeight();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Highlights a range.
	 *
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The size.
	 * \param _bScroll If true, the range is scrolled into view.
	 **/
	void CPeSignatureBytes::SetHighlight( uint64_t _ui64Offset, uint64_t _ui64Size, bool _bScroll ) {
		m_ui64HighStart = _ui64Offset;
		m_ui64HighSize = _ui64Size;
		if ( _bScroll && _ui64Offset >= m_ui64Base && _ui64Offset < m_ui64Base + m_vBytes.size() ) {
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				int iLabelW = 0, iCell = 0;
				const uint32_t ui32Per = PerRow( hDc, int( ClientRect().Width() ), iLabelW, iCell );
				::ReleaseDC( Wnd(), hDc );
				const int iRow = int( (_ui64Offset - m_ui64Base) / ui32Per );
				const int iTop = iRow * RowHeight();
				const int iH = int( ClientRect().Height() );
				if ( iTop < m_iScrollY || iTop + RowHeight() > m_iScrollY + iH ) { SetScrollY( std::max( iTop - iH / 3, 0 ) ); }
			}
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the color of a byte category.
	 *
	 * \param _ui8Kind The category (CPeSignatures::MX_BYTE_KIND).
	 * \return Returns the color.
	 **/
	COLORREF CPeSignatureBytes::KindColor( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case G::MX_BK_HEADER : { return RGB( 0x3B, 0x82, 0xF6 ); }
			case G::MX_BK_TAG : { return RGB( 0x94, 0xA3, 0xB8 ); }
			case G::MX_BK_OID : { return RGB( 0x8B, 0x5C, 0xF6 ); }
			case G::MX_BK_SIGNED_DATA : { return RGB( 0x14, 0xB8, 0xA6 ); }
			case G::MX_BK_CERTIFICATE : { return RGB( 0x22, 0xC5, 0x5E ); }
			case G::MX_BK_SIGNER : { return RGB( 0xF9, 0x73, 0x16 ); }
			case G::MX_BK_SIGNED_ATTR : { return RGB( 0xEA, 0xB3, 0x08 ); }
			case G::MX_BK_UNSIGNED_ATTR : { return RGB( 0xA1, 0x62, 0x07 ); }
			case G::MX_BK_NESTED : { return RGB( 0xEC, 0x48, 0x99 ); }
			case G::MX_BK_TIMESTAMP : { return RGB( 0x06, 0xB6, 0xD4 ); }
			case G::MX_BK_PADDING : { return RGB( 0xA8, 0xA2, 0x9E ); }
			default : { return RGB( 0xEF, 0x44, 0x44 ); }
		}
	}

	/**
	 * Gets the height of a row.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CPeSignatureBytes::RowHeight() { return std::max( Scale( 20 ), FontHeight( MX_F_MONO ) + Scale( 4 ) ); }

	/**
	 * Gets the number of bytes per row for a width.
	 *
	 * \param _hDc The device context.
	 * \param _iWidth The width.
	 * \param _iLabelW Receives the width of the offset column.
	 * \param _iCell Receives the width of a byte.
	 * \return Returns 16 or 8.
	 **/
	uint32_t CPeSignatureBytes::PerRow( HDC _hDc, int _iWidth, int &_iLabelW, int &_iCell ) const {
		_iLabelW = (_hDc ? TextWidth( _hDc, _DEC_WS_C0088D03_00000000.c_str(), MX_F_MONO ) : Scale( 70 )) + Scale( 14 );
		_iCell = (_hDc ? TextWidth( _hDc, _DEC_WS_B84614A0_00.c_str(), MX_F_MONO ) : Scale( 16 )) + Scale( 8 );
		const int iAscii = (_hDc ? TextWidth( _hDc, _DEC_WS_A2006B64_0000000000000000.c_str(), MX_F_MONO ) : Scale( 120 )) + Scale( 18 );
		if ( _iLabelW + _iCell * 16 + Scale( 8 ) + iAscii <= _iWidth ) { return 16; }
		return 8;
	}

	/**
	 * Updates the scrollable height.
	 **/
	void CPeSignatureBytes::UpdateHeight() {
		if ( m_vBytes.empty() ) {
			SetContentHeight( 0 );
			return;
		}
		HDC hDc = ::GetDC( Wnd() );
		int iLabelW = 0, iCell = 0;
		const uint32_t ui32Per = PerRow( hDc, int( ClientRect().Width() ), iLabelW, iCell );
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		const uint64_t ui64First = m_ui64Base - (m_ui64Base % ui32Per);
		const uint64_t ui64Rows = (m_ui64Base + m_vBytes.size() - ui64First + ui32Per - 1) / ui32Per;
		SetContentHeight( int( std::min<uint64_t>( ui64Rows * uint64_t( RowHeight() ) + uint64_t( Scale( 8 ) ), 0x7FFFFFF0ULL ) ) );
	}

	/**
	 * Draws the control.
	 **/
	void CPeSignatureBytes::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		if ( m_vBytes.empty() ) {
			Text( _hDc, m_swsMessage.c_str(), LSW_RECT( Scale( 8 ), Scale( 8 ), _rClient.right - Scale( 8 ), _rClient.bottom ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		int iLabelW = 0, iCell = 0;
		const uint32_t ui32Per = PerRow( _hDc, int( _rClient.Width() ), iLabelW, iCell );
		const int iRowH = RowHeight();
		const uint64_t ui64First = m_ui64Base - (m_ui64Base % ui32Per);
		const uint64_t ui64End = m_ui64Base + m_vBytes.size();
		const int iFirstRow = std::max( m_iScrollY / iRowH, 0 );
		const int iRows = int( _rClient.Height() ) / iRowH + 2;
		for ( int R = iFirstRow; R < iFirstRow + iRows; ++R ) {
			const uint64_t ui64Row = ui64First + uint64_t( R ) * ui32Per;
			if ( ui64Row >= ui64End ) { break; }
			const int iY = R * iRowH - m_iScrollY + Scale( 4 );
			Text( _hDc, CPeFormat::Hex( ui64Row, 8 ).substr( 2 ).c_str(), LSW_RECT( Scale( 6 ), iY, iLabelW, iY + iRowH ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			CSecureWString swsAscii;
			for ( uint32_t I = 0; I < ui32Per; ++I ) {
				const uint64_t ui64Off = ui64Row + I;
				if ( ui64Off < m_ui64Base || ui64Off >= ui64End ) {
					swsAscii.push_back( L' ' );
					continue;
				}
				const size_t sIdx = size_t( ui64Off - m_ui64Base );
				const COLORREF crKind = KindColor( m_vKinds[sIdx] );
				const bool bHigh = m_ui64HighSize && ui64Off >= m_ui64HighStart && ui64Off < m_ui64HighStart + m_ui64HighSize;
				const int iX = iLabelW + int( I ) * iCell + (I >= ui32Per / 2 ? Scale( 6 ) : 0);
				LSW_RECT rCell( iX, iY + Scale( 1 ), iX + iCell - Scale( 2 ), iY + iRowH - Scale( 1 ) );
				FillRoundRect( _hDc, rCell, Scale( 3 ), Blend( cColors.crBack, crKind, bHigh ? 0.55 : 0.22 ), bHigh ? cColors.crText : Blend( cColors.crBack, crKind, 0.45 ), bHigh );
				const uint8_t ui8B = m_vBytes[sIdx];
				Text( _hDc, CPeFormat::Hex( ui8B, 2 ).substr( 2 ).c_str(), rCell, MX_F_MONO, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
				swsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
			}
			const int iAx = iLabelW + int( ui32Per ) * iCell + Scale( 16 );
			if ( iAx < _rClient.right ) {
				Text( _hDc, swsAscii.c_str(), LSW_RECT( iAx, iY, _rClient.right, iY + iRowH ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			}
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeSignatureBytes::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		UpdateHeight();
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSignatureBytes::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		::SetFocus( Wnd() );
		if ( m_vBytes.empty() ) { return LSW_H_HANDLED; }
		HDC hDc = ::GetDC( Wnd() );
		int iLabelW = 0, iCell = 0;
		const uint32_t ui32Per = PerRow( hDc, int( ClientRect().Width() ), iLabelW, iCell );
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		const int iRow = (int( _pCursorPos.y ) + m_iScrollY - Scale( 4 )) / RowHeight();
		int iCol = -1;
		for ( uint32_t I = 0; I < ui32Per; ++I ) {
			const int iX = iLabelW + int( I ) * iCell + (I >= ui32Per / 2 ? Scale( 6 ) : 0);
			if ( _pCursorPos.x >= iX && _pCursorPos.x < iX + iCell ) {
				iCol = int( I );
				break;
			}
		}
		if ( iRow < 0 || iCol < 0 ) { return LSW_H_HANDLED; }
		const uint64_t ui64First = m_ui64Base - (m_ui64Base % ui32Per);
		const uint64_t ui64Off = ui64First + uint64_t( iRow ) * ui32Per + uint64_t( iCol );
		if ( ui64Off < m_ui64Base || ui64Off >= m_ui64Base + m_vBytes.size() ) { return LSW_H_HANDLED; }
		if ( m_fOnSelect ) { m_fOnSelect( ui64Off ); }
		return LSW_H_HANDLED;
	}

	// == CPeSignaturesPage.
	CPeSignaturesPage::~CPeSignaturesPage() {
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
	bool CPeSignaturesPage::SetPeObject( const CPeObject * _poPeObject ) {
		StopJob();
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_psSigs.SetTrustHook( &CPeSignatureTrust::Evaluate );
			m_psSigs.Load( (*m_ppoPeObject) );
			m_vCatalogs.clear();
			m_bCatalogsSearched = false;
			m_sSelCatalog = SIZE_MAX;
			m_sSelEntry = m_psSigs.Entries().size() ? 0 : SIZE_MAX;
			m_sSelSignature = SIZE_MAX;
			m_sTreeEntry = SIZE_MAX;
			m_sExpanded.clear();
			m_ui32SelNode = CAsn1::MX_NONE;
			if ( !m_ptList && !CreateChildren() ) { return false; }
			ApplyFilter();
			FillSignatureCombo();
			if ( m_ptsTabs && !m_psSigs.Present() ) { m_ptsTabs->SetSelected( MX_IT_CATALOGS, false ); }
			UpdateInspector();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selection or the running job.
	 **/
	CSecureWString CPeSignaturesPage::StatusText() const {
		if ( m_spJob ) {
			if ( m_spJob->ui32Kind == MX_JK_VERIFY ) {
				return _DEC_WS_3AE6EDF8_Verifying_signatures + Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( std::min( m_spJob->asProgress.load(), m_spJob->sTotal ) ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_spJob->sTotal );
			}
			return _DEC_WS_7542770C_Checking_catalogs + Ellipsis();
		}
		if ( !m_psSigs.Present() ) { return _DEC_WS_B21C24A2_No_embedded_signature; }
		CSecureWString swsRet = Plural( m_psSigs.Entries().size(), _DEC_WS_2B219D70_entry, _DEC_WS_2DF8B3C5_entries ) + CPeFormat::Dot() + Plural( m_psSigs.Signatures().size(), _DEC_WS_AE880141_signature, _DEC_WS_1A7B360C_signatures );
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		if ( psSig ) {
			swsRet += CPeFormat::Dot() + CSecureWString( psSig->wsPath ) + CPeFormat::Dot() + Publisher( (*psSig) ) + CPeFormat::Dot() + CSecureWString( G::StatusName( psSig->rResults.ui8Status ) );
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary, the entries, and the signatures.
	 **/
	CSecureWString CPeSignaturesPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_095750F7_Digital_Signatures;
		AppendCrLf( swsRet );
		if ( !m_psSigs.Present() ) {
			swsRet += _DEC_WS_C6B5ECC5_No_embedded_signature__the_security_data_directory_is_empty_;
			AppendCrLf( swsRet );
			return swsRet;
		}
		swsRet += _DEC_WS_4B8755C9_Table__ + CPeFormat::Hex( m_psSigs.TableOffset(), 8 ) + _DEC_WS_43865999___ + Grouped( m_psSigs.TableSize() ) + _DEC_WS_F81260AB__bytes__ +
			Plural( m_psSigs.Entries().size(), _DEC_WS_2B219D70_entry, _DEC_WS_2DF8B3C5_entries ) + _DEC_WS_43865999___ + Plural( m_psSigs.Signatures().size(), _DEC_WS_AE880141_signature, _DEC_WS_1A7B360C_signatures ) + _DEC_WS_43865999___ +
			Grouped( m_psSigs.TimestampedCount() ) + _DEC_WS_13437DC1__timestamped;
		AppendCrLf( swsRet );
		AppendCrLf( swsRet );
		const CSecureWString swsTab = CSecureWString( 1, L'\t' );
		swsRet += _DEC_WS_70659EFF__ + swsTab + _DEC_WS_7A0DC64C_File_Offset + swsTab + _DEC_WS_06D19B84_Length + swsTab + _DEC_WS_9415779A_Revision + swsTab + _DEC_WS_3E48C90D_Certificate_Type + swsTab + _DEC_WS_552635DC_Signatures + swsTab + _DEC_WS_7CAC602A_Status;
		AppendCrLf( swsRet );
		for ( size_t I = 0; I < m_psSigs.Entries().size(); ++I ) {
			const G::MX_ENTRY & eEntry = m_psSigs.Entries()[I];
			swsRet += CPeFormat::Dec( I + 1 ) + swsTab + CPeFormat::Hex( eEntry.ui64Offset, 8 ) + swsTab + Grouped( eEntry.ui32Length ) + swsTab + CPeFormat::Hex( eEntry.ui16Revision, 4 ) + swsTab +
				CSecureWString( G::TypeName( eEntry.ui16Type ) ) + swsTab + CPeFormat::Dec( eEntry.vSignatures.size() ) + swsTab + CSecureWString( G::StatusName( m_psSigs.EntryStatus( I ) ) );
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		swsRet += ReportText();
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeSignaturesPage::CreateChildren() {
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
		auto fRefresh = [this]() {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		};

		m_pwTableInHex = fButton( MX_CI_TABLE_IN_HEX, _DEC_WS_7C175D4E_Table_in_Hex );
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwStatus = fCombo( MX_CI_STATUS );
		m_pwVerifyAll = fButton( MX_CI_VERIFY_ALL, _DEC_WS_C766EAA1_Verify_All );
		if ( !m_pwTableInHex || !m_pwFilter || !m_pwStatus || !m_pwVerifyAll ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_4056577D_Filter_by_type__offset__publisher__issuer__algorithm__timestamp__or_fingerprint + Ellipsis();
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		fItems( m_pwStatus, { _DEC_WS_442FEF60_All_entries, _DEC_WS_AB03498A_Not_checked, _DEC_WS_64761471_Passed, _DEC_WS_1A8A7D51_Warning___incomplete, _DEC_WS_9927A641_Failed, _DEC_WS_DA1203DA_Integrity_only }, m_ui32Status );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 7 );
			const CSecureWString swsTitles[7] = { _DEC_WS_70659EFF__, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_06D19B84_Length, _DEC_WS_9415779A_Revision, _DEC_WS_3E48C90D_Certificate_Type, _DEC_WS_552635DC_Signatures, _DEC_WS_7CAC602A_Status };
			const int iWidths[7] = { 44, 100, 90, 80, 250, 90, 180 };
			for ( size_t I = 0; I < 7; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[1].bMono = vColumns[2].bMono = vColumns[3].bMono = true;
			vColumns[4].bStretch = true;
			vColumns[4].bTextSort = true;
			m_ptList->SetColumns( vColumns );
		}
		m_ptList->SetSortable( true );
		m_ptList->SetEmptyText( _DEC_WS_C6B5ECC5_No_embedded_signature__the_security_data_directory_is_empty_ );
		m_ptList->SetOnSelect( [this, fRefresh]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) == m_sSelEntry ) { return; }
			m_sSelEntry = size_t( _ui32Id );
			m_sSelSignature = SIZE_MAX;
			try {
				FillSignatureCombo();
			}
			catch ( ... ) {}
			fRefresh();
		} );
		m_ptList->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_ENTRY_IN_HEX, nullptr );
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ShowMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );

		m_pwHeadButtons[0] = fButton( MX_CI_ENTRY_IN_HEX, _DEC_WS_1DF44433_Entry_in_Hex );
		m_pwHeadButtons[1] = fButton( MX_CI_EXTRACT, _DEC_WS_04EE615C_Extract_PKCS__7 + Ellipsis() );
		m_pwHeadButtons[2] = fButton( MX_CI_VERIFY_SELECTED, _DEC_WS_28AC3F06_Verify_Selected );
		m_pwSignature = fCombo( MX_CI_SIGNATURE );
		if ( !m_pwHeadButtons[0] || !m_pwHeadButtons[1] || !m_pwHeadButtons[2] || !m_pwSignature ) { return false; }

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_ECB41C28_Signature_Details, _DEC_WS_8DB36A85_Certificate_Chain, _DEC_WS_2727649D_Timestamp, _DEC_WS_42C01EF3_Verification, _DEC_WS_B50E98A2_Hash_Coverage, _DEC_WS_0ADB555C_Catalogs, _DEC_WS_3EF5AD3F_Raw_Bytes,
			_DEC_WS_5AD48F74_ASN_1, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetSelected( MX_IT_DETAILS, false );
		m_ptsTabs->SetOnSelect( [fRefresh]( size_t ) { fRefresh(); } );

		m_pimLayout = new( std::nothrow ) CPeImageMap( ChildLayout( MX_CI_LAYOUT ), this );
		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_ppgExtra = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_EXTRA_GRID ), this );
		if ( !m_pimLayout || !m_ppgLeft || !m_ppgRight || !m_ppgExtra ) { return false; }
		m_pimLayout->SetOnSelect( [this]( uint32_t _ui32Id ) {
			const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
			if ( !peEntry || !m_fOnAction || m_psSigs.IsCatalog() ) { return; }
			static const uint64_t s_ui64Fields[3][2] = { { 0, 4 }, { 4, 2 }, { 6, 2 } };
			if ( _ui32Id < 3 ) { m_fOnAction( MX_A_RANGE_IN_HEX, peEntry->ui64Offset + s_ui64Fields[_ui32Id][0], s_ui64Fields[_ui32Id][1] ); }
			else if ( _ui32Id == 3 && peEntry->ui64Encoded ) { m_fOnAction( MX_A_RANGE_IN_HEX, peEntry->ui64Offset + 8, peEntry->ui64Encoded ); }
			else if ( _ui32Id == 4 ) { m_fOnAction( MX_A_RANGE_IN_HEX, peEntry->ui64Offset + 8 + peEntry->ui64Encoded, std::max<uint64_t>( ((uint64_t( peEntry->ui32Length ) + 7) & ~7ULL) - 8 - peEntry->ui64Encoded, 1 ) ); }
			else if ( _ui32Id >= 100 && peEntry->bParsed ) {
				const uint32_t ui32Node = _ui32Id - 100;
				if ( peEntry->aTree.Valid( ui32Node ) ) { m_fOnAction( MX_A_RANGE_IN_HEX, peEntry->aTree.FileOffset( ui32Node ), peEntry->aTree.EncodedSize( ui32Node ) ); }
			}
		} );

		m_pwChainKind = fCombo( MX_CI_CHAIN_KIND );
		m_pwExportCert = fButton( MX_CI_EXPORT_CERT, _DEC_WS_D7E23433_Export_Certificate + Ellipsis() );
		m_pscChain = new( std::nothrow ) CPeSignatureChart( ChildLayout( MX_CI_CHAIN ), this );
		m_ppgCert = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_CERT_GRID ), this );
		if ( !m_pwChainKind || !m_pwExportCert || !m_pscChain || !m_ppgCert ) { return false; }
		fItems( m_pwChainKind, { _DEC_WS_365D44C7_Publisher_chain, _DEC_WS_0CE358B0_Timestamp_chain }, 0 );
		m_pscChain->SetOnSelect( [this, fRefresh]( size_t _sIdx ) {
			const std::vector<size_t> vChain = ShownChain();
			if ( _sIdx >= vChain.size() ) { return; }
			m_sSelCert = vChain.size() - 1 - _sIdx;
			fRefresh();
		} );

		m_ppgTimestamp = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_TS_GRID ), this );
		m_pscTimeline = new( std::nothrow ) CPeSignatureChart( ChildLayout( MX_CI_TIMELINE ), this );
		m_pwViewTsChain = fButton( MX_CI_VIEW_TS_CHAIN, _DEC_WS_A1DE1E2B_View_Timestamp_Chain );
		if ( !m_ppgTimestamp || !m_pscTimeline || !m_pwViewTsChain ) { return false; }

		m_pwPolicy = fCombo( MX_CI_POLICY );
		m_pwRevocation = fCombo( MX_CI_REVOCATION );
		m_pwVerifyButtons[0] = fButton( MX_CI_VERIFY_SELECTED_2, _DEC_WS_28AC3F06_Verify_Selected );
		m_pwVerifyButtons[1] = fButton( MX_CI_VERIFY_ALL_2, _DEC_WS_C766EAA1_Verify_All );
		m_pwVerifyButtons[2] = fButton( MX_CI_CLEAR_RESULTS, _DEC_WS_D79C44A9_Clear_Results );
		m_ptResults = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_RESULTS, WS_TABSTOP | WS_VSCROLL ), this );
		m_ppgResult = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RESULT_GRID ), this );
		if ( !m_pwPolicy || !m_pwRevocation || !m_pwVerifyButtons[0] || !m_pwVerifyButtons[1] || !m_pwVerifyButtons[2] || !m_ptResults || !m_ppgResult ) { return false; }
		fItems( m_pwPolicy, { _DEC_WS_CD1930DC_Authenticode__user_mode_, _DEC_WS_0719FA89_Kernel_mode_driver, _DEC_WS_A826A7D1_Cryptographic_integrity_only }, m_sSettings.ui32Policy );
		fItems( m_pwRevocation, { _DEC_WS_6347B949_Cache_only, _DEC_WS_999EBBDC_Online, _DEC_WS_BC8C69EF_Do_not_check }, m_sSettings.ui32Revocation );
		fColumns( m_ptResults, { _DEC_WS_FD4F8317_Check, _DEC_WS_14C6C425_Result, _DEC_WS_BD9B3216_Details }, { 170, 110, 400 }, 2, {} );
		m_ptResults->SetSortable( false );
		m_ptResults->SetEmptyText( _DEC_WS_4B7EDA2F_Select_a_signature_ );
		m_ptResults->SetOnSelect( [this, fRefresh]( uint32_t _ui32Id ) {
			m_sSelCheck = size_t( _ui32Id );
			fRefresh();
		} );

		m_pimCoverage = new( std::nothrow ) CPeImageMap( ChildLayout( MX_CI_COVERAGE ), this );
		m_ptRegions = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_REGIONS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwRegionInHex = fButton( MX_CI_REGION_IN_HEX, _DEC_WS_9A5E34D5_Region_in_Hex );
		m_ppgDigest = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_DIGEST_GRID ), this );
		if ( !m_pimCoverage || !m_ptRegions || !m_pwRegionInHex || !m_ppgDigest ) { return false; }
		fColumns( m_ptRegions, { _DEC_WS_08CEF440_Region, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_57F28B54_Size, _DEC_WS_9B80D816_Hashed }, { 260, 100, 100, 260 }, 3, { 1, 2 } );
		m_ptRegions->SetSortable( true );
		m_ptRegions->SetEmptyText( _DEC_WS_BA0CE41D_There_are_no_regions_to_show_ );
		m_ptRegions->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelRegion = size_t( _ui32Id );
			if ( m_pimCoverage ) { m_pimCoverage->SetSelectedId( _ui32Id ); }
			UpdateButtons();
		} );
		m_ptRegions->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelRegion = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_REGION_IN_HEX, nullptr );
		} );
		m_pimCoverage->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_psSigs.Regions().size() ) { return; }
			m_sSelRegion = size_t( _ui32Id );
			if ( m_ptRegions ) { m_ptRegions->SetSelectedId( _ui32Id, false ); }
			UpdateButtons();
		} );

		m_ppgCatalog = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_CATALOG_GRID ), this );
		m_pwSearchCatalogs = fButton( MX_CI_SEARCH_CATALOGS, _DEC_WS_6CF24990_Search_Installed_Catalogs );
		m_pwOpenCatalog = fButton( MX_CI_OPEN_CATALOG, _DEC_WS_D4E49FEC_Open_Catalog + Ellipsis() );
		m_ptCatalogs = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CATALOGS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ppgCatalog || !m_pwSearchCatalogs || !m_pwOpenCatalog || !m_ptCatalogs ) { return false; }
		fColumns( m_ptCatalogs, { _DEC_WS_D4910BDB_Catalog, _DEC_WS_58267A45_Source, _DEC_WS_7748FF4E_Member, _DEC_WS_46F8A128_Windows_Verification }, { 320, 90, 110, 200 }, 0, {} );
		m_ptCatalogs->SetSortable( false );
		m_ptCatalogs->SetEmptyText( _DEC_WS_78069BB0_Search_the_installed_catalogs_or_open_a_catalog_file_to_check_whether_a_catalog_lists_this_file_ );
		m_ptCatalogs->SetOnSelect( [this, fRefresh]( uint32_t _ui32Id ) {
			m_sSelCatalog = size_t( _ui32Id );
			fRefresh();
		} );

		m_pwScope = fCombo( MX_CI_SCOPE );
		m_psbBytes = new( std::nothrow ) CPeSignatureBytes( ChildLayout( MX_CI_BYTES, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwBytesInHex = fButton( MX_CI_BYTES_IN_HEX, _DEC_WS_EDB24CA5_Selection_in_Hex );
		if ( !m_pwScope || !m_psbBytes || !m_pwBytesInHex ) { return false; }
		fItems( m_pwScope, { _DEC_WS_60873FA6_Header___payload, _DEC_WS_5CFBF755_WIN_CERTIFICATE_header, _DEC_WS_52F91372_PKCS__7_payload }, m_ui32RawScope );
		m_psbBytes->SetOnSelect( [this]( uint64_t _ui64Offset ) {
			m_ui64SelByte = _ui64Offset;
			const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
			if ( peEntry && peEntry->bParsed ) {
				const auto & vNodes = peEntry->aTree.Nodes();
				uint32_t ui32Best = CAsn1::MX_NONE;
				for ( uint32_t I = 0; I < vNodes.size(); ++I ) {
					const uint64_t ui64Start = peEntry->aTree.FileOffset( I );
					if ( _ui64Offset >= ui64Start && _ui64Offset < ui64Start + peEntry->aTree.EncodedSize( I ) ) { ui32Best = I; }
				}
				m_ui32SelNode = ui32Best;
				if ( ui32Best != CAsn1::MX_NONE ) {
					for ( uint32_t ui32P = vNodes[ui32Best].ui32Parent; ui32P != CAsn1::MX_NONE && ui32P < vNodes.size(); ui32P = vNodes[ui32P].ui32Parent ) { m_sExpanded.insert( ui32P ); }
					m_sTreeEntry = SIZE_MAX;
					m_psbBytes->SetHighlight( peEntry->aTree.FileOffset( ui32Best ), peEntry->aTree.EncodedSize( ui32Best ), false );
				}
			}
			try {
				UpdateRaw();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ptTree = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TREE, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwNodeInHex = fButton( MX_CI_NODE_IN_HEX, _DEC_WS_087A1907_Node_in_Hex );
		m_ppgNode = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_NODE_GRID ), this );
		if ( !m_ptTree || !m_pwNodeInHex || !m_ppgNode ) { return false; }
		fColumns( m_ptTree, { _DEC_WS_8EFD67A5_Element, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_69DEADF7_Header, _DEC_WS_06D19B84_Length, _DEC_WS_DCB67730_Value }, { 300, 100, 64, 90, 300 }, 4, { 1, 2, 3 } );
		m_ptTree->SetTree( true );
		m_ptTree->SetSortable( false );
		m_ptTree->SetEmptyText( _DEC_WS_C2B24007_The_entry_has_no_ASN_1_payload_ );
		m_ptTree->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vTreeRows.size() ) { return; }
			m_ui32SelNode = m_vTreeRows[_ui32Id];
			try {
				UpdateTree( false );
			}
			catch ( ... ) {}
			Layout();
		} );
		m_ptTree->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vTreeRows.size() ) { return; }
			m_ui32SelNode = m_vTreeRows[_ui32Id];
			Command( BN_CLICKED, MX_CI_NODE_IN_HEX, nullptr );
		} );
		m_ptTree->SetOnToggle( [this]( uint32_t _ui32Id, bool _bExpand ) {
			if ( size_t( _ui32Id ) >= m_vTreeRows.size() ) { return; }
			try {
				if ( _bExpand ) { m_sExpanded.insert( m_vTreeRows[_ui32Id] ); }
				else { m_sExpanded.erase( m_vTreeRows[_ui32Id] ); }
				UpdateTree( true );
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ptIssues = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_ISSUES, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwIssueInHex = fButton( MX_CI_ISSUE_IN_HEX, _DEC_WS_D035D2AA_Issue_in_Hex );
		m_ppgIssue = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_ISSUE_GRID ), this );
		if ( !m_ptIssues || !m_pwIssueInHex || !m_ppgIssue ) { return false; }
		fColumns( m_ptIssues, { _DEC_WS_0F16B33D_Severity, _DEC_WS_9BF613E7_Kind, _DEC_WS_EAE0B274_Entry, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_EB78CFF1_Description }, { 90, 100, 60, 100, 420 }, 4, { 3 } );
		m_ptIssues->SetSortable( true );
		m_ptIssues->SetEmptyText( _DEC_WS_42A9AB3A_No_problems_were_found_ );
		m_ptIssues->SetOnSelect( [this, fRefresh]( uint32_t _ui32Id ) {
			m_sSelIssue = size_t( _ui32Id );
			fRefresh();
		} );
		m_ptIssues->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelIssue = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_ISSUE_IN_HEX, nullptr );
		} );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeSignaturesPage::Layout() {
		if ( !m_ptList || !m_ptsTabs || !m_ppgIssue || !m_pwTableInHex ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		m_vLabels.clear();
		HDC hDc = ::GetDC( Wnd() );
		auto fTextW = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		int iBottom = Scale( 80 );
		if ( hDc ) { iBottom = SummaryBottom( hDc, false ); }
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 260 );
		HDWP hDwp = ::BeginDeferWindowPos( 64 );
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
		auto fLabel = [&]( int _iX, int _iY, int _iW, int _iH, const CSecureWString &_swsText, MX_FONTS _fFont, COLORREF _crColor, bool _bWrap ) {
			MX_LABEL lLabel;
			lLabel.iX = _iX;
			lLabel.iY = _iY;
			lLabel.iW = _iW;
			lLabel.iH = _iH;
			lLabel.swsText = _swsText;
			lLabel.fFont = _fFont;
			lLabel.crColor = _crColor;
			lLabel.bWrap = _bWrap;
			m_vLabels.push_back( lLabel );
		};
		auto fNoteH = [&]( const CSecureWString &_swsText, int _iW ) {
			if ( !hDc || _swsText.empty() ) { return iSmallH; }
			LSW_SELECTOBJECT soFont( hDc, Font( MX_F_SMALL ) );
			RECT rCalc = { 0, 0, _iW, 10 };
			::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
			return std::max( int( rCalc.bottom - rCalc.top ), iSmallH );
		};
		auto fNote = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText, COLORREF _crColor ) {
			if ( _swsText.empty() ) { return; }
			const int iH = fNoteH( _swsText, _iW );
			fLabel( _iX, _iY, _iW, iH, _swsText, MX_F_SMALL, _crColor, true );
			_iY += iH + Scale( 6 );
		};
		auto fControlLabel = [&]( int &_iX, int _iY, const CSecureWString &_swsText ) {
			const int iW = fTextW( _swsText, MX_F_NORMAL );
			fLabel( _iX, _iY, iW + Scale( 4 ), m_iCtrlH, _swsText, MX_F_NORMAL, cColors.crText, false );
			_iX += iW + Scale( 8 );
		};

		int iY = iBottom + Scale( 14 );
		{
			const int iW = ButtonWidth( m_pwTableInHex );
			const int iTitleH = FontHeight( MX_F_TITLE );
			fPlace( m_pwTableInHex, iMargin + iWidth - iW, Scale( 20 ) + (iTitleH - iButtonH) / 2, iW, iButtonH );
		}
		{
			const int iLeft = iMargin + iPad;
			const int iRight = iMargin + iWidth - iPad;
			const int iRow = iY + iPad;
			const int iVerifyW = ButtonWidth( m_pwVerifyAll );
			int iX = iRight - iVerifyW;
			fPlace( m_pwVerifyAll, iX, iRow - (iButtonH - m_iCtrlH) / 2, iVerifyW, iButtonH );
			const int iStatusW = Scale( 180 );
			iX -= Scale( 16 ) + iStatusW;
			fPlace( m_pwStatus, iX, iRow, iStatusW, iDrop );
			const CSecureWString swsStatus = _DEC_WS_CFC95389_Status_;
			const int iLabW = fTextW( swsStatus, MX_F_NORMAL );
			iX -= Scale( 8 ) + iLabW;
			fLabel( iX, iRow, iLabW + Scale( 4 ), m_iCtrlH, swsStatus, MX_F_NORMAL, cColors.crText, false );
			fPlace( m_pwFilter, iLeft, iRow, std::max( iX - Scale( 14 ) - iLeft, Scale( 120 ) ), m_iCtrlH );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + m_iCtrlH + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}
		{
			const int iFootH = iSmallH + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptList->RowCount(), 3, 10 ) );
			fPlace( m_ptList, iMargin + 1, iY + 1, iWidth - 2, iListH );
			m_iListFootY = iY + 1 + iListH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iListFootY + iFootH );
			iY = m_rListCard.bottom + iGap;
		}

		const size_t sTab = m_ptsTabs->Selected();
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		struct MX_TAB_CONTROLS {
			size_t														sTab;
			std::vector<CWidget *>										vControls;
		};
		const MX_TAB_CONTROLS tcTabs[] = {
			{ MX_IT_DETAILS, { m_pimLayout, m_ppgLeft, m_ppgRight, m_ppgExtra } },
			{ MX_IT_CHAIN, { m_pwChainKind, m_pwExportCert, m_pscChain, m_ppgCert } },
			{ MX_IT_TIMESTAMP, { m_ppgTimestamp, m_pscTimeline, m_pwViewTsChain } },
			{ MX_IT_VERIFICATION, { m_pwPolicy, m_pwRevocation, m_pwVerifyButtons[0], m_pwVerifyButtons[1], m_pwVerifyButtons[2], m_ptResults, m_ppgResult } },
			{ MX_IT_COVERAGE, { m_pimCoverage, m_ptRegions, m_pwRegionInHex, m_ppgDigest } },
			{ MX_IT_CATALOGS, { m_ppgCatalog, m_pwSearchCatalogs, m_pwOpenCatalog, m_ptCatalogs } },
			{ MX_IT_RAW, { m_pwScope, m_psbBytes, m_pwBytesInHex } },
			{ MX_IT_ASN1, { m_ptTree, m_pwNodeInHex, m_ppgNode } },
			{ MX_IT_VALIDATION, { m_ptIssues, m_pwIssueInHex, m_ppgIssue } },
		};
		for ( auto & aTab : tcTabs ) {
			for ( auto aControl : aTab.vControls ) { fShow( aControl, aTab.sTab == sTab ); }
		}
		m_iLegendY = -1;
		{
			const int iInner = iWidth - iPad * 2;
			const int iLeft = iMargin + iPad;
			const int iRight = iMargin + iWidth - iPad;
			m_iInspectorHeadY = iY + iPad;
			{
				int iX = iRight;
				for ( size_t I = std::size( m_pwHeadButtons ); I-- > 0; ) {
					const int iW = ButtonWidth( m_pwHeadButtons[I] );
					iX -= iW;
					fPlace( m_pwHeadButtons[I], iX, m_iInspectorHeadY, iW, iButtonH );
					iX -= Scale( 8 );
				}
			}
			int iRow = m_iInspectorHeadY + iButtonH + Scale( 10 );
			{
				int iX = iLeft;
				fControlLabel( iX, iRow, _DEC_WS_5A26CCE8_Signature_ );
				fPlace( m_pwSignature, iX, iRow, std::min( Scale( 460 ), iRight - iX ), iDrop );
				iRow += m_iCtrlH + Scale( 12 );
			}
			fPlace( m_ptsTabs, iLeft, iRow, iInner, CPeTabStrip::PreferredHeight() );
			int iTop = iRow + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iContentBottom = iTop;
			const int iColGap = Scale( 24 );
			const bool bTwo = iInner >= Scale( 680 );
			const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
			auto fTwoGrids = [&]( CPePropertyGrid * _ppgA, CPePropertyGrid * _ppgB, int _iTop ) {
				const int iAH = std::max( _ppgA->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( _ppgA, iLeft, _iTop, iColW, iAH );
				const int iBX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iBY = bTwo ? _iTop : _iTop + iAH + Scale( 14 );
				const int iBH = std::max( _ppgB->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( _ppgB, iBX, iBY, iColW, iBH );
				return std::max( _iTop + iAH, iBY + iBH );
			};
			switch ( sTab ) {
				case MX_IT_DETAILS : {
					const int iMapH = m_pimLayout->PreferredHeight( iInner );
					fPlace( m_pimLayout, iLeft, iTop, iInner, iMapH );
					int iNext = fTwoGrids( m_ppgLeft, m_ppgRight, iTop + iMapH + Scale( 16 ) ) + Scale( 16 );
					const int iExH = std::max( m_ppgExtra->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgExtra, iLeft, iNext, iInner, iExH );
					iContentBottom = iNext + iExH;
					break;
				}
				case MX_IT_CHAIN : {
					int iX = iLeft;
					fControlLabel( iX, iTop, _DEC_WS_68A21ABF_Chain_ );
					fPlace( m_pwChainKind, iX, iTop, Scale( 190 ), iDrop );
					const int iExpW = ButtonWidth( m_pwExportCert );
					fPlace( m_pwExportCert, iRight - iExpW, iTop - (iButtonH - m_iCtrlH) / 2, iExpW, iButtonH );
					int iBody = iTop + iButtonH + Scale( 14 );
					const int iChartW = bTwo ? iColW : iInner;
					const int iChartH = m_pscChain->PreferredHeight();
					fPlace( m_pscChain, iLeft, iBody, iChartW, iChartH );
					const int iGridX = bTwo ? iLeft + iColW + iColGap : iLeft;
					const int iGridY = bTwo ? iBody : iBody + iChartH + Scale( 16 );
					const int iGridH = std::max( m_ppgCert->PreferredHeight( iColW ), Scale( 24 ) );
					fPlace( m_ppgCert, iGridX, iGridY, iColW, iGridH );
					int iNoteY = std::max( iBody + iChartH, iGridY + iGridH ) + Scale( 12 );
					fNote( iLeft, iNoteY, iInner, _DEC_WS_F5E00334_A_root_certificate_included_in_the_signature_is_not_trusted_automatically__trust_comes_from_the_computer___s_root_store__which_Verification_checks_, cColors.crSubtle );
					iContentBottom = iNoteY;
					break;
				}
				case MX_IT_TIMESTAMP : {
					const int iGridH = std::max( m_ppgTimestamp->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgTimestamp, iLeft, iTop, iInner, iGridH );
					int iNext = iTop + iGridH + Scale( 16 );
					fLabel( iLeft, iNext, iInner, FontHeight( MX_F_BOLD ), _DEC_WS_089EC89A_Validity_timeline, MX_F_BOLD, cColors.crText, false );
					iNext += FontHeight( MX_F_BOLD ) + Scale( 8 );
					const int iLineH = m_pscTimeline->PreferredHeight();
					fPlace( m_pscTimeline, iLeft, iNext, iInner, iLineH );
					iNext += iLineH + Scale( 12 );
					const int iBtnW = ButtonWidth( m_pwViewTsChain );
					fPlace( m_pwViewTsChain, iLeft, iNext, iBtnW, iButtonH );
					iNext += iButtonH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_6EABD066_The_signer___s_signingTime_attribute_is_not_a_trusted_timestamp__it_is_chosen_by_the_signer_and_is_not_countersigned_by_a_timestamp_authority_, cColors.crSubtle );
					iContentBottom = iNext;
					break;
				}
				case MX_IT_VERIFICATION : {
					int iX = iLeft;
					fControlLabel( iX, iTop, _DEC_WS_2F97C7F7_Policy_ );
					fPlace( m_pwPolicy, iX, iTop, Scale( 230 ), iDrop );
					iX += Scale( 230 ) + Scale( 16 );
					fControlLabel( iX, iTop, _DEC_WS_BB9A75F2_Revocation_ );
					fPlace( m_pwRevocation, iX, iTop, Scale( 150 ), iDrop );
					iX += Scale( 150 ) + Scale( 16 );
					int iBX = iRight;
					int iButtonsW = 0;
					for ( auto aButton : m_pwVerifyButtons ) { iButtonsW += ButtonWidth( aButton ) + Scale( 8 ); }
					int iRowTop = iTop;
					if ( iRight - iButtonsW < iX ) { iRowTop = iTop + m_iCtrlH + Scale( 10 ); }
					for ( size_t I = std::size( m_pwVerifyButtons ); I-- > 0; ) {
						const int iW = ButtonWidth( m_pwVerifyButtons[I] );
						iBX -= iW;
						fPlace( m_pwVerifyButtons[I], iBX, iRowTop - (iButtonH - m_iCtrlH) / 2, iW, iButtonH );
						iBX -= Scale( 8 );
					}
					int iNext = iRowTop + std::max( m_iCtrlH, iButtonH ) + Scale( 14 );
					const int iTableH = CPeTable::HeightForRows( G::MX_CK_TOTAL );
					fPlace( m_ptResults, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 16 );
					const int iGridH = std::max( m_ppgResult->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgResult, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_D77DE25C_Changing_the_policy_or_revocation_setting_clears_earlier_results___Pass_means_the_check_succeeded__Unknown_means_not_enough_information_was_available__Skipped_means_the_policy_does_not_include_the_check__Absent_means_the_optional_data_is_not_present_, cColors.crSubtle );
					iContentBottom = iNext;
					break;
				}
				case MX_IT_COVERAGE : {
					const int iMapH = m_pimCoverage->PreferredHeight( iInner );
					fPlace( m_pimCoverage, iLeft, iTop, iInner, iMapH );
					int iNext = iTop + iMapH + Scale( 14 );
					const int iBtnW = ButtonWidth( m_pwRegionInHex );
					fPlace( m_pwRegionInHex, iLeft, iNext, iBtnW, iButtonH );
					iNext += iButtonH + Scale( 10 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRegions->RowCount(), 4, 14 ) );
					fPlace( m_ptRegions, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 16 );
					const int iGridH = std::max( m_ppgDigest->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgDigest, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_9CFAB57F_The_specification_hashes_the_headers__without_CheckSum_and_the_security_directory_entry___then_each_section___s_raw_data_in_file_order__then_any_data_after_the_last_section__excluding_the_certificate_table___Most_signing_tools_instead_hash_every_byte_except_those_three_areas__the_digest_reports_which_procedure_matches_, cColors.crSubtle );
					iContentBottom = iNext;
					break;
				}
				case MX_IT_CATALOGS : {
					int iBX = iLeft;
					for ( CWidget * pwButton : { m_pwSearchCatalogs, m_pwOpenCatalog } ) {
						const int iW = ButtonWidth( pwButton );
						fPlace( pwButton, iBX, iTop, iW, iButtonH );
						iBX += iW + Scale( 8 );
					}
					int iNext = iTop + iButtonH + Scale( 14 );
					const int iGridH = std::max( m_ppgCatalog->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgCatalog, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 16 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptCatalogs->RowCount(), 2, 8 ) );
					fPlace( m_ptCatalogs, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_7728A75F_Windows_can_also_trust_a_file_through_a_signed_catalog___cat__that_lists_the_file___s_hash__files_signed_only_this_way_have_no_embedded_signature_but_are_not_necessarily_unsigned_, cColors.crSubtle );
					iContentBottom = iNext;
					break;
				}
				case MX_IT_RAW : {
					int iX = iLeft;
					fControlLabel( iX, iTop, _DEC_WS_0C781F32_Scope_ );
					fPlace( m_pwScope, iX, iTop, Scale( 220 ), iDrop );
					iX += Scale( 220 ) + Scale( 16 );
					const int iBtnW = ButtonWidth( m_pwBytesInHex );
					fPlace( m_pwBytesInHex, iRight - iBtnW, iTop - (iButtonH - m_iCtrlH) / 2, iBtnW, iButtonH );
					int iNext = iTop + std::max( m_iCtrlH, iButtonH ) + Scale( 12 );
					m_iLegendY = iNext;
					{
						int iLx = iLeft;
						const int iDot = Scale( 10 );
						for ( uint8_t K = 0; K < G::MX_BK_TOTAL; ++K ) {
							const CSecureWString swsName( G::ByteKindName( K ) );
							const int iTw = fTextW( swsName, MX_F_SMALL );
							if ( iLx > iLeft && iLx + iDot + Scale( 6 ) + iTw > iRight ) {
								iLx = iLeft;
								iNext += iSmallH + Scale( 6 );
							}
							MX_LABEL lSwatch;
							lSwatch.iX = iLx;
							lSwatch.iY = iNext + (iSmallH - iDot) / 2;
							lSwatch.iW = iDot;
							lSwatch.iH = iDot;
							lSwatch.bSwatch = true;
							lSwatch.crColor = CPeSignatureBytes::KindColor( K );
							m_vLabels.push_back( lSwatch );
							fLabel( iLx + iDot + Scale( 6 ), iNext, iTw + Scale( 4 ), iSmallH, swsName, MX_F_SMALL, cColors.crSubtle, false );
							iLx += iDot + Scale( 6 ) + iTw + Scale( 16 );
						}
						iNext += iSmallH + Scale( 12 );
					}
					const int iBytesH = std::max( Scale( 200 ), std::min( Scale( 420 ), int( ClientRect().Height() ) - Scale( 160 ) ) );
					fPlace( m_psbBytes, iLeft, iNext, iInner, iBytesH );
					iNext += iBytesH + Scale( 10 );
					CSecureWString swsSel;
					if ( m_ui64SelByte != UINT64_MAX && peEntry ) {
						swsSel = _DEC_WS_823A6C84_Byte_ + CPeFormat::Hex( m_ui64SelByte, 8 );
						if ( !m_psSigs.IsCatalog() && m_ui64SelByte >= peEntry->ui64Offset ) {
							const std::vector<uint8_t> vKind = m_psSigs.ByteKinds( m_sSelEntry, m_ui64SelByte - peEntry->ui64Offset, 1 );
							if ( vKind.size() ) { swsSel += CPeFormat::Dot() + CSecureWString( G::ByteKindName( vKind[0] ) ); }
						}
						if ( peEntry->bParsed && peEntry->aTree.Valid( m_ui32SelNode ) ) {
							swsSel += CPeFormat::Dot() + CSecureWString( peEntry->aTree.TagText( m_ui32SelNode ) ) + _DEC_WS_B85E4D0F__at_ + CPeFormat::Hex( peEntry->aTree.FileOffset( m_ui32SelNode ), 8 ) +
								_DEC_WS_43865999___ + Grouped( peEntry->aTree.EncodedSize( m_ui32SelNode ) ) + _DEC_WS_C1D51046__bytes;
						}
					}
					else { swsSel = _DEC_WS_E97FF63A_Click_a_byte_to_select_the_innermost_ASN_1_element_that_contains_it_; }
					fNote( iLeft, iNext, iInner, swsSel, cColors.crSubtle );
					iContentBottom = iNext;
					break;
				}
				case MX_IT_ASN1 : {
					const int iBtnW = ButtonWidth( m_pwNodeInHex );
					fPlace( m_pwNodeInHex, iLeft, iTop, iBtnW, iButtonH );
					int iNext = iTop + iButtonH + Scale( 10 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptTree->RowCount(), 8, 18 ) );
					fPlace( m_ptTree, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 16 );
					const int iGridH = std::max( m_ppgNode->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgNode, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 10 );
					if ( m_vTreeRows.size() >= MX_MAX_TREE_ROWS ) { fNote( iLeft, iNext, iInner, _DEC_WS_474C7CFB_Only_the_first_ + Grouped( MX_MAX_TREE_ROWS ) + _DEC_WS_19E0E6CB__rows_are_shown__collapse_elements_to_see_the_rest_, cColors.crWarning ); }
					iContentBottom = iNext;
					break;
				}
				default : {
					const int iBtnW = ButtonWidth( m_pwIssueInHex );
					fPlace( m_pwIssueInHex, iLeft, iTop, iBtnW, iButtonH );
					int iNext = iTop + iButtonH + Scale( 10 );
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptIssues->RowCount(), 3, 14 ) );
					fPlace( m_ptIssues, iLeft, iNext, iInner, iTableH );
					iNext += iTableH + Scale( 16 );
					const int iGridH = std::max( m_ppgIssue->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgIssue, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 10 );
					fNote( iLeft, iNext, iInner, _DEC_WS_04BD6E71_Structure_problems_come_from_the_certificate_table_and_its_ASN_1__trust_problems_come_from_verification_and_are_listed_after_Verify_Selected_or_Verify_All_, cColors.crSubtle );
					iContentBottom = iNext;
				}
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Applies the filters and fills the list.
	 **/
	void CPeSignaturesPage::ApplyFilter() {
		m_vFiltered.clear();
		bool bSelShown = false;
		for ( size_t I = 0; I < m_psSigs.Entries().size(); ++I ) {
			const uint8_t ui8St = m_psSigs.EntryStatus( I );
			bool bPass = true;
			switch ( m_ui32Status ) {
				case MX_SF_NOT_CHECKED : { bPass = ui8St == G::MX_ST_NOT_CHECKED || ui8St == G::MX_ST_UNSUPPORTED; break; }
				case MX_SF_PASSED : { bPass = ui8St == G::MX_ST_PASSED; break; }
				case MX_SF_WARNING : { bPass = ui8St == G::MX_ST_WARNING; break; }
				case MX_SF_FAILED : { bPass = ui8St == G::MX_ST_FAILED; break; }
				case MX_SF_INTEGRITY : { bPass = ui8St == G::MX_ST_INTEGRITY; break; }
				default : {}
			}
			if ( bPass && m_wsFilter.size() ) { bPass = SearchText( I ).find( m_wsFilter ) != std::wstring::npos; }
			if ( !bPass ) { continue; }
			m_vFiltered.push_back( I );
			bSelShown = bSelShown || I == m_sSelEntry;
		}
		if ( !bSelShown ) {
			m_sSelEntry = m_vFiltered.size() ? m_vFiltered[0] : SIZE_MAX;
			m_sSelSignature = SIZE_MAX;
			FillSignatureCombo();
		}
		FillList();
	}

	/**
	 * Gets the text that the filter searches for an entry.
	 *
	 * \param _sEntry The entry.
	 * \return Returns the text (lowercase).
	 **/
	std::wstring CPeSignaturesPage::SearchText( size_t _sEntry ) const {
		if ( _sEntry >= m_psSigs.Entries().size() ) { return std::wstring(); }
		const G::MX_ENTRY & eEntry = m_psSigs.Entries()[_sEntry];
		std::wstring wsRet = G::TypeName( eEntry.ui16Type ) + std::wstring( 1, L'\n' ) + CPeFormat::Hex( eEntry.ui64Offset, 8 ) + std::wstring( 1, L'\n' ) + CPeFormat::Dec( eEntry.ui32Length ) +
			std::wstring( 1, L'\n' ) + CPeFormat::Hex( eEntry.ui32Length, 1 ) + std::wstring( 1, L'\n' ) + G::StatusName( m_psSigs.EntryStatus( _sEntry ) );
		auto fAdd = [&]( const std::wstring &_wsText ) {
			wsRet.push_back( L'\n' );
			wsRet += _wsText;
		};
		auto fCert = [&]( const G::MX_CERT * _pcCert ) {
			if ( !_pcCert ) { return; }
			fAdd( _pcCert->wsSubject );
			fAdd( _pcCert->wsIssuer );
			fAdd( _pcCert->wsSigAlg );
			fAdd( CAsn1::Hex( _pcCert->ui8Sha1, 20 ) );
			fAdd( CAsn1::Hex( _pcCert->ui8Sha256, 32 ) );
			fAdd( CAsn1::Hex( _pcCert->vSerial.data(), _pcCert->vSerial.size() ) );
		};
		for ( size_t S : eEntry.vSignatures ) {
			const G::MX_SIGNATURE & sSig = m_psSigs.Signatures()[S];
			fAdd( sSig.wsPath );
			fAdd( CAsn1::OidName( sSig.sSigner.ui32DigestAlg ) );
			fAdd( CAsn1::OidName( sSig.sSigner.ui32SigAlg ) );
			fAdd( CAsn1::OidName( sSig.ui32ImageDigestAlg ) );
			fAdd( G::TimestampTypeName( sSig.tTimestamp.ui8Type ) );
			fAdd( sSig.sSigner.wsProgramName );
			fAdd( G::StatusName( sSig.rResults.ui8Status ) );
			for ( size_t C : sSig.vChain ) { fCert( m_psSigs.ChainCert( sSig.rResults, C ) ); }
			for ( size_t C : sSig.vTimestampChain ) { fCert( m_psSigs.ChainCert( sSig.rResults, C ) ); }
		}
		for ( size_t C : eEntry.vCerts ) { fCert( C < m_psSigs.Certificates().size() ? &m_psSigs.Certificates()[C] : nullptr ); }
		return Folded( wsRet );
	}

	/**
	 * Fills the list from m_vFiltered.
	 **/
	void CPeSignaturesPage::FillList() {
		if ( !m_ptList ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I : m_vFiltered ) {
			const G::MX_ENTRY & eEntry = m_psSigs.Entries()[I];
			const uint8_t ui8St = m_psSigs.EntryStatus( I );
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { CPeFormat::Dec( I + 1 ), CPeFormat::Hex( eEntry.ui64Offset, 8 ), Grouped( eEntry.ui32Length ), CPeFormat::Hex( eEntry.ui16Revision, 4 ),
				CSecureWString( G::TypeName( eEntry.ui16Type ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( eEntry.ui16Type, 4 ) + _DEC_WS_90B077E1__, CPeFormat::Dec( eEntry.vSignatures.size() ),
				CSecureWString( G::StatusName( ui8St ) ) };
			rRow.vSortKeys = { I, eEntry.ui64Offset, eEntry.ui32Length, eEntry.ui16Revision, eEntry.ui16Type, eEntry.vSignatures.size(), ui8St };
			rRow.vColors = { Colors().crSubtle, CLR_INVALID, CLR_INVALID, eEntry.ui16Revision == 0x0200 ? CLR_INVALID : Colors().crWarning,
				eEntry.ui16Type == 2 ? CLR_INVALID : Colors().crWarning, CLR_INVALID, StatusColor( ui8St ) };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelEntry != SIZE_MAX ) { m_ptList->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
	}

	/**
	 * Fills the Signature drop-down for the selected entry.
	 **/
	void CPeSignaturesPage::FillSignatureCombo() {
		m_vComboSigs.clear();
		if ( m_sSelEntry < m_psSigs.Entries().size() ) { m_vComboSigs = m_psSigs.Entries()[m_sSelEntry].vSignatures; }
		if ( std::find( m_vComboSigs.begin(), m_vComboSigs.end(), m_sSelSignature ) == m_vComboSigs.end() ) {
			m_sSelSignature = m_vComboSigs.size() ? m_vComboSigs[0] : SIZE_MAX;
			m_sSelCert = 0;
		}
		if ( !m_pwSignature ) { return; }
		::SendMessageW( m_pwSignature->Wnd(), CB_RESETCONTENT, 0, 0 );
		size_t sSel = 0;
		for ( size_t I = 0; I < m_vComboSigs.size(); ++I ) {
			const G::MX_SIGNATURE & sSig = m_psSigs.Signatures()[m_vComboSigs[I]];
			const CSecureWString swsItem = CSecureWString( sSig.wsPath ) + CPeFormat::Dot() + CSecureWString( CAsn1::OidName( sSig.sSigner.ui32DigestAlg ) ) + CPeFormat::Dot() + Publisher( sSig );
			::SendMessageW( m_pwSignature->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsItem.c_str()) );
			if ( m_vComboSigs[I] == m_sSelSignature ) { sSel = I; }
		}
		if ( m_vComboSigs.empty() ) {
			const CSecureWString swsNone = m_psSigs.Present() ? _DEC_WS_AE75998D_No_decodable_signature_in_this_entry : _DEC_WS_B21C24A2_No_embedded_signature;
			::SendMessageW( m_pwSignature->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsNone.c_str()) );
		}
		::SendMessageW( m_pwSignature->Wnd(), CB_SETCURSEL, sSel, 0 );
		::EnableWindow( m_pwSignature->Wnd(), m_vComboSigs.size() > 1 ? TRUE : FALSE );
	}

	/**
	 * Gets the selected signature.
	 *
	 * \return Returns the signature, or nullptr.
	 **/
	const CPeSignatures::MX_SIGNATURE * CPeSignaturesPage::SelectedSignature() const {
		return m_sSelSignature < m_psSigs.Signatures().size() ? &m_psSigs.Signatures()[m_sSelSignature] : nullptr;
	}

	/**
	 * Gets the chain shown on the Certificate Chain tab (signer or authority first).
	 *
	 * \return Returns the certificate indices (see CPeSignatures::ChainCert()).
	 **/
	std::vector<size_t> CPeSignaturesPage::ShownChain() const {
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		if ( !psSig ) { return std::vector<size_t>(); }
		const bool bVerified = psSig->rResults.ui8Status != G::MX_ST_NOT_CHECKED;
		if ( m_bTimestampChain ) { return (bVerified && psSig->rResults.vTimestampChain.size()) ? psSig->rResults.vTimestampChain : psSig->vTimestampChain; }
		return (bVerified && psSig->rResults.vChain.size()) ? psSig->rResults.vChain : psSig->vChain;
	}

	/**
	 * Gets the selected certificate.
	 *
	 * \return Returns the certificate, or nullptr.
	 **/
	const CPeSignatures::MX_CERT * CPeSignaturesPage::SelectedCertificate() const {
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		const std::vector<size_t> vChain = ShownChain();
		if ( !psSig || m_sSelCert >= vChain.size() ) { return nullptr; }
		return m_psSigs.ChainCert( psSig->rResults, vChain[m_sSelCert] );
	}

	/**
	 * Gets the publisher's name of a signature.
	 *
	 * \param _sSig The signature.
	 * \return Returns the name, or an empty string.
	 **/
	CSecureWString CPeSignaturesPage::Publisher( const CPeSignatures::MX_SIGNATURE &_sSig ) const {
		if ( _sSig.sSigner.sCert >= m_psSigs.Certificates().size() ) { return _DEC_WS_3EDF979E__signing_certificate_not_embedded_; }
		const G::MX_CERT & cCert = m_psSigs.Certificates()[_sSig.sSigner.sCert];
		return CSecureWString( cCert.wsSubjectName.size() ? cCert.wsSubjectName : cCert.wsSubject );
	}

	/**
	 * Gets the color of a check state.
	 *
	 * \param _ui8State The state (CPeSignatures::MX_STATE).
	 * \return Returns the color.
	 **/
	COLORREF CPeSignaturesPage::StateColor( uint8_t _ui8State ) const {
		switch ( _ui8State ) {
			case G::MX_S_PASS : { return Colors().crGood; }
			case G::MX_S_FAIL : { return Colors().crBad; }
			case G::MX_S_UNKNOWN : { return Colors().crWarning; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui8Status The status (CPeSignatures::MX_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeSignaturesPage::StatusColor( uint8_t _ui8Status ) const {
		switch ( _ui8Status ) {
			case G::MX_ST_PASSED : { return Colors().crGood; }
			case G::MX_ST_INTEGRITY : { return Colors().crAccent; }
			case G::MX_ST_WARNING : { return Colors().crWarning; }
			case G::MX_ST_FAILED : { return Colors().crBad; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the overall verification text of all signatures.
	 *
	 * \param _crColor Receives the color.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSignaturesPage::OverallText( COLORREF &_crColor ) const {
		_crColor = Colors().crSubtle;
		if ( !m_psSigs.Present() ) { return _DEC_WS_B21C24A2_No_embedded_signature; }
		size_t sChecked = 0, sFailed = 0, sWarn = 0, sIntegrity = 0;
		for ( auto & aSig : m_psSigs.Signatures() ) {
			switch ( aSig.rResults.ui8Status ) {
				case G::MX_ST_NOT_CHECKED : { continue; }
				case G::MX_ST_FAILED : { ++sFailed; break; }
				case G::MX_ST_WARNING : { ++sWarn; break; }
				case G::MX_ST_INTEGRITY : { ++sIntegrity; break; }
				default : {}
			}
			++sChecked;
		}
		if ( !sChecked ) { return _DEC_WS_AB03498A_Not_checked; }
		CSecureWString swsRet;
		if ( sFailed ) {
			_crColor = Colors().crBad;
			swsRet = Grouped( sFailed ) + _DEC_WS_7D98E436__failed;
		}
		else if ( sWarn ) {
			_crColor = Colors().crWarning;
			swsRet = Grouped( sWarn ) + _DEC_WS_730D44FD__incomplete;
		}
		else if ( sIntegrity ) {
			_crColor = Colors().crAccent;
			swsRet = _DEC_WS_FC7B0665_Intact__integrity_only_;
		}
		else {
			_crColor = Colors().crGood;
			swsRet = _DEC_WS_64761471_Passed;
		}
		if ( sChecked < m_psSigs.Signatures().size() ) { swsRet += _DEC_WS_43865999___ + Grouped( m_psSigs.Signatures().size() - sChecked ) + _DEC_WS_25FC6A26__not_checked; }
		return swsRet;
	}

	/**
	 * Fills the inspector for the selected tab.
	 **/
	void CPeSignaturesPage::UpdateInspector() {
		if ( !m_ptsTabs ) { return; }
		UpdateButtons();
		switch ( m_ptsTabs->Selected() ) {
			case MX_IT_DETAILS : { UpdateDetails(); break; }
			case MX_IT_CHAIN : { UpdateChain(); break; }
			case MX_IT_TIMESTAMP : { UpdateTimestamp(); break; }
			case MX_IT_VERIFICATION : { UpdateVerification(); break; }
			case MX_IT_COVERAGE : { UpdateCoverage(); break; }
			case MX_IT_CATALOGS : { UpdateCatalogs(); break; }
			case MX_IT_RAW : { UpdateRaw(); break; }
			case MX_IT_ASN1 : { UpdateTree( true ); break; }
			default : { UpdateIssues(); }
		}
	}

	/**
	 * Fills the Signature Details tab.
	 **/
	void CPeSignaturesPage::UpdateDetails() {
		if ( !m_pimLayout || !m_ppgLeft || !m_ppgRight || !m_ppgExtra ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		{
			std::vector<CPeImageMap::MX_ROW> vRows;
			std::vector<CPeImageMap::MX_LEGEND> vLegend;
			if ( peEntry ) {
				const COLORREF crHeader = CPeSignatureBytes::KindColor( G::MX_BK_HEADER );
				const COLORREF crPayload = CPeSignatureBytes::KindColor( G::MX_BK_SIGNED_DATA );
				const COLORREF crPad = CPeSignatureBytes::KindColor( G::MX_BK_PADDING );
				const uint64_t ui64Aligned = std::max<uint64_t>( (uint64_t( peEntry->ui32Length ) + 7) & ~7ULL, 8 );
				CPeImageMap::MX_ROW rEntry;
				rEntry.swsLabel = _DEC_WS_E3384156_WIN_CERTIFICATE;
				rEntry.ui64Total = ui64Aligned;
				auto fSeg = [&]( CPeImageMap::MX_ROW &_rRow, uint64_t _ui64Start, uint64_t _ui64Size, COLORREF _crColor, const CSecureWString &_swsLabel, const CSecureWString &_swsDetails, uint32_t _ui32Id, bool _bHatched ) {
					if ( !_ui64Size ) { return; }
					CPeImageMap::MX_SEGMENT sSeg;
					sSeg.ui64Start = _ui64Start;
					sSeg.ui64Size = _ui64Size;
					sSeg.crColor = _crColor;
					sSeg.swsLabel = _swsLabel;
					sSeg.swsDetails = _swsDetails;
					sSeg.ui32Id = _ui32Id;
					sSeg.bHatched = _bHatched;
					_rRow.vSegments.push_back( sSeg );
				};
				const uint64_t ui64Max = std::max<uint64_t>( ui64Aligned, 8 );
				fSeg( rEntry, 0, 4, crHeader, _DEC_WS_AF5FA5AA_dwLength, _DEC_WS_6AC12B54_dwLength___ + Grouped( peEntry->ui32Length ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( peEntry->ui32Length, 8 ) + _DEC_WS_90B077E1__, 0, false );
				fSeg( rEntry, 4, 2, Blend( crHeader, cColors.crBack, 0.25 ), _DEC_WS_83FC1241_wRevision, _DEC_WS_2B2DDE14_wRevision___ + CPeFormat::Hex( peEntry->ui16Revision, 4 ), 1, false );
				fSeg( rEntry, 6, 2, Blend( crHeader, cColors.crBack, 0.45 ), _DEC_WS_58F418A0_wCertificateType, _DEC_WS_773904E0_wCertificateType___ + CPeFormat::Hex( peEntry->ui16Type, 4 ) + CPeFormat::Dot() + CSecureWString( G::TypeName( peEntry->ui16Type ) ), 2, false );
				const uint64_t ui64Payload = std::min<uint64_t>( peEntry->ui64Encoded, ui64Max - 8 );
				fSeg( rEntry, 8, ui64Payload, crPayload, _DEC_WS_1073D073_bCertificate__PKCS__7_SignedData, Grouped( peEntry->ui64Encoded ) + _DEC_WS_C922E3A8__bytes_of_DER, 3, false );
				if ( 8 + ui64Payload < ui64Max ) {
					fSeg( rEntry, 8 + ui64Payload, ui64Max - 8 - ui64Payload, peEntry->ui64Trailing ? CPeSignatureBytes::KindColor( G::MX_BK_TRAILING ) : crPad,
						peEntry->ui64Trailing ? _DEC_WS_4463A04D_Trailing_data : _DEC_WS_CA491992_Padding, Grouped( ui64Max - 8 - ui64Payload ) + _DEC_WS_8784C68B__bytes_after_the_PKCS__7_object__ + Grouped( peEntry->ui64Trailing ) + _DEC_WS_193E0EB2__non_zero_, 4, true );
				}
				vRows.push_back( rEntry );
				if ( peEntry->bParsed && peEntry->ui64Encoded ) {
					const CAsn1 & aTree = peEntry->aTree;
					CPeImageMap::MX_ROW rPkcs;
					rPkcs.swsLabel = _DEC_WS_2394DA3D_PKCS__7;
					rPkcs.ui64Total = peEntry->ui64Encoded;
					const uint32_t ui32Sd = aTree.Child( aTree.Child( 0, 1 ), 0 );
					if ( aTree.Valid( ui32Sd ) ) {
						const uint64_t ui64Base = aTree.Node( 0 ).ui64Offset;
						uint64_t ui64First = aTree.Valid( aTree.Child( ui32Sd, 0 ) ) ? aTree.Node( aTree.Child( ui32Sd, 0 ) ).ui64Offset - ui64Base : peEntry->ui64Encoded;
						fSeg( rPkcs, 0, ui64First, CPeSignatureBytes::KindColor( G::MX_BK_TAG ), _DEC_WS_15A75EB1_ContentInfo, _DEC_WS_91ED1678_ContentInfo__contentType_signedData__and_the_SignedData_header, 100, false );
						size_t sField = 0;
						const uint32_t ui32Last = [&]() {
							uint32_t ui32L = CAsn1::MX_NONE;
							for ( uint32_t ui32C = aTree.Child( ui32Sd, 0 ); ui32C != CAsn1::MX_NONE; ui32C = aTree.Next( ui32C ) ) { ui32L = ui32C; }
							return ui32L;
						}();
						for ( uint32_t ui32C = aTree.Child( ui32Sd, 0 ); ui32C != CAsn1::MX_NONE; ui32C = aTree.Next( ui32C ), ++sField ) {
							const CAsn1::MX_NODE & nNode = aTree.Node( ui32C );
							CSecureWString swsName;
							COLORREF crColor = crPayload;
							if ( nNode.ui8Class == CAsn1::MX_CL_CONTEXT && nNode.ui32Tag == 0 ) {
								swsName = _DEC_WS_F6A4798E_certificates__ + Grouped( nNode.ui32Children ) + _DEC_WS_90B077E1__;
								crColor = CPeSignatureBytes::KindColor( G::MX_BK_CERTIFICATE );
							}
							else if ( nNode.ui8Class == CAsn1::MX_CL_CONTEXT && nNode.ui32Tag == 1 ) { swsName = _DEC_WS_5FE63FE2_crls; }
							else if ( ui32C == ui32Last && aTree.Is( ui32C, CAsn1::MX_CL_UNIVERSAL, CAsn1::MX_T_SET ) && sField > 1 ) {
								swsName = _DEC_WS_932D8446_signerInfos__ + Grouped( nNode.ui32Children ) + _DEC_WS_90B077E1__;
								crColor = CPeSignatureBytes::KindColor( G::MX_BK_SIGNER );
							}
							else if ( sField == 0 ) {
								swsName = _DEC_WS_BF1CD3C3_version;
								crColor = CPeSignatureBytes::KindColor( G::MX_BK_TAG );
							}
							else if ( sField == 1 ) {
								swsName = _DEC_WS_D7954C41_digestAlgorithms;
								crColor = CPeSignatureBytes::KindColor( G::MX_BK_OID );
							}
							else if ( sField == 2 ) {
								swsName = _DEC_WS_795D81D2_encapContentInfo;
								if ( psSig ) { swsName += _DEC_WS_E1E89EA7___ + CSecureWString( psSig->wsContentType ) + _DEC_WS_90B077E1__; }
							}
							else { swsName = CSecureWString( aTree.TagText( ui32C ) ); }
							fSeg( rPkcs, nNode.ui64Offset - ui64Base, aTree.EncodedSize( ui32C ), crColor, swsName, swsName + CPeFormat::Dot() + Grouped( aTree.EncodedSize( ui32C ) ) + _DEC_WS_0A2B2AE2__bytes_at_ +
								CPeFormat::Hex( aTree.FileOffset( ui32C ), 8 ), 100 + ui32C, false );
						}
					}
					vRows.push_back( rPkcs );
				}
				vLegend.push_back( { crHeader, _DEC_WS_5CFBF755_WIN_CERTIFICATE_header, false } );
				vLegend.push_back( { crPayload, _DEC_WS_1D1C09AC_PKCS__7_SignedData, false } );
				vLegend.push_back( { CPeSignatureBytes::KindColor( G::MX_BK_CERTIFICATE ), _DEC_WS_951720A7_Certificates, false } );
				vLegend.push_back( { CPeSignatureBytes::KindColor( G::MX_BK_SIGNER ), _DEC_WS_E80C9FFC_Signer_information, false } );
				vLegend.push_back( { crPad, _DEC_WS_4019613E_Padding_to_8_bytes, true } );
			}
			m_pimLayout->SetContent( peEntry ? (_DEC_WS_BEEE9AD2_Entry_ + CPeFormat::Dec( m_sSelEntry + 1 ) + _DEC_WS_D9292CA3__layout) : _DEC_WS_E2AC92F1_No_entry_selected, vRows, vLegend, _DEC_WS_BE128FD1_Click_a_part_to_select_it_in_Deus_Hex_Machina_ );
		}

		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight, vExtra;
		if ( peEntry ) {
			CPePropertyGrid::MX_GROUP gWin;
			gWin.swsTitle = _DEC_WS_E3384156_WIN_CERTIFICATE;
			fProp( gWin, _DEC_WS_7A0DC64C_File_Offset, CPeFormat::Hex( peEntry->ui64Offset, 8 ), true );
			fProp( gWin, _DEC_WS_AF5FA5AA_dwLength, CPeFormat::Hex( peEntry->ui32Length, 8 ) + _DEC_WS_E1E89EA7___ + Grouped( peEntry->ui32Length ) + _DEC_WS_0FCE4654__bytes_, true );
			CSecureWString swsRev = CPeFormat::Hex( peEntry->ui16Revision, 4 );
			if ( peEntry->ui16Revision == 0x0200 ) { swsRev += _DEC_WS_E165D499__WIN_CERT_REVISION_2_0; }
			else if ( peEntry->ui16Revision == 0x0100 ) { swsRev += _DEC_WS_937BB611__WIN_CERT_REVISION_1_0__legacy_; }
			else { swsRev += _DEC_WS_3F492D08___unsupported_; }
			fProp( gWin, _DEC_WS_83FC1241_wRevision, swsRev, true );
			fProp( gWin, _DEC_WS_58F418A0_wCertificateType, CPeFormat::Hex( peEntry->ui16Type, 4 ) + _DEC_WS_E96CCF45__ + CSecureWString( G::TypeName( peEntry->ui16Type ) ), true );
			CSecureWString swsStorage = Grouped( peEntry->ui64Encoded ) + _DEC_WS_54CFEF66__bytes_of_PKCS__7;
			if ( peEntry->ui64ZeroPadding ) { swsStorage += _DEC_WS_8A124253____ + Grouped( peEntry->ui64ZeroPadding ) + _DEC_WS_F918F485__zero_bytes; }
			if ( peEntry->ui64Trailing ) { swsStorage += _DEC_WS_8A124253____ + Grouped( peEntry->ui64Trailing ) + _DEC_WS_B527D20C__bytes_of_trailing_data; }
			fProp( gWin, _DEC_WS_733BD089_bCertificate, swsStorage, false );
			const uint64_t ui64Pad = ((uint64_t( peEntry->ui32Length ) + 7) & ~7ULL) - peEntry->ui32Length;
			fProp( gWin, _DEC_WS_AE3F9CFF_Alignment, (peEntry->bAligned ? _DEC_WS_9C789B0F_8_byte_aligned : _DEC_WS_BF8DEAB7_Not_8_byte_aligned) + (ui64Pad ? (_DEC_WS_43865999___ + Grouped( ui64Pad ) + _DEC_WS_DCAC5CF7__padding_bytes_follow_dwLength) : CSecureWString()), false );
			size_t sNested = 0;
			for ( size_t S : peEntry->vSignatures ) { sNested += m_psSigs.Signatures()[S].sParent != SIZE_MAX ? 1 : 0; }
			fProp( gWin, _DEC_WS_552635DC_Signatures, Grouped( peEntry->vSignatures.size() ) + (sNested ? (_DEC_WS_E1E89EA7___ + Grouped( sNested ) + _DEC_WS_48F486BE__nested_) : CSecureWString()), false );
			if ( peEntry->vProblems.size() ) {
				for ( auto & aP : peEntry->vProblems ) { gWin.swsNote += (gWin.swsNote.size() ? _DEC_WS_EF331695___ : CSecureWString()) + CSecureWString( aP ); }
				gWin.crNote = cColors.crBad;
			}
			vLeft.push_back( gWin );
		}
		if ( psSig ) {
			const G::MX_RESULTS & rRes = psSig->rResults;
			CPePropertyGrid::MX_GROUP gSigner;
			gSigner.swsTitle = _DEC_WS_2A35EBA6_Authenticode_Signer;
			fProp( gSigner, _DEC_WS_1E1957E5_Publisher, Publisher( (*psSig) ), false );
			CSecureWString swsPath = CSecureWString( psSig->wsPath );
			if ( psSig->sParent < m_psSigs.Signatures().size() ) { swsPath += _DEC_WS_10FF3BB6___nested_in_ + CSecureWString( m_psSigs.Signatures()[psSig->sParent].wsPath ); }
			if ( psSig->sSignerCount > 1 ) { swsPath += _DEC_WS_248062D0___signer_ + CPeFormat::Dec( psSig->sSignerIndex + 1 ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( psSig->sSignerCount ) + _DEC_WS_90B077E1__; }
			fProp( gSigner, _DEC_WS_4228962F_Signature_Path, swsPath, false );
			fProp( gSigner, _DEC_WS_7BFBC411_Digest_Algorithm, CSecureWString( CAsn1::OidName( psSig->sSigner.ui32DigestAlg ) ), false );
			fProp( gSigner, _DEC_WS_8AE70987_Signature_Algorithm, CSecureWString( CAsn1::OidName( psSig->sSigner.ui32SigAlg ) ) +
				(psSig->sSigner.sCert < m_psSigs.Certificates().size() ? (_DEC_WS_E1E89EA7___ + CSecureWString( G::KeyText( m_psSigs.Certificates()[psSig->sSigner.sCert] ) ) + _DEC_WS_90B077E1__) : CSecureWString()), false );
			fProp( gSigner, _DEC_WS_4B25A266_Certificate_Issuer, psSig->sSigner.sCert < m_psSigs.Certificates().size() ? CSecureWString( m_psSigs.Certificates()[psSig->sSigner.sCert].wsIssuerName ) : CSecureWString(), false );
			CSecureWString swsTs = CSecureWString( G::TimestampTypeName( psSig->tTimestamp.ui8Type ) );
			if ( psSig->tTimestamp.ui8Type != G::MX_TS_NONE && psSig->tTimestamp.bTime ) { swsTs += CPeFormat::Dot() + CSecureWString( CAsn1::TimeText( psSig->tTimestamp.i64Time ) ); }
			else if ( psSig->tTimestamp.ui8Type == G::MX_TS_NONE ) { swsTs = _DEC_WS_DFA2AFF1_None; }
			fProp( gSigner, _DEC_WS_2727649D_Timestamp, swsTs, false );
			fProp( gSigner, _DEC_WS_42C01EF3_Verification, CSecureWString( G::StatusName( rRes.ui8Status ) ) + (rRes.wsSummary.size() ? (CPeFormat::Dot() + CSecureWString( rRes.wsSummary )) : CSecureWString()), false );
			if ( rRes.ui8Status != G::MX_ST_NOT_CHECKED ) { gSigner.crNote = StatusColor( rRes.ui8Status ); }
			vRight.push_back( gSigner );

			CPePropertyGrid::MX_GROUP gProgram;
			gProgram.swsTitle = _DEC_WS_5D504E18_Program;
			fProp( gProgram, _DEC_WS_EB78CFF1_Description, CSecureWString( psSig->sSigner.wsProgramName ), false );
			fProp( gProgram, _DEC_WS_C5B52144_Information_URL, CSecureWString( psSig->sSigner.wsProgramUrl ), false );
			if ( psSig->sSigner.bSigningTime ) { fProp( gProgram, _DEC_WS_35AC6F35_signingTime__untrusted_, CSecureWString( CAsn1::TimeText( psSig->sSigner.i64SigningTime ) ), false ); }
			vExtra.push_back( gProgram );

			CPePropertyGrid::MX_GROUP gData;
			gData.swsTitle = _DEC_WS_FDE5F9DC_Signed_Data;
			fProp( gData, _DEC_WS_823DB934_Content_Type, CSecureWString( psSig->wsContentType ), false );
			fProp( gData, _DEC_WS_A41FB669_SignedData_Version, CPeFormat::Dec( uint64_t( psSig->i64Version ) ), false );
			CSecureWString swsAlgs;
			for ( uint32_t ui32A : psSig->vDigestAlgs ) { swsAlgs += (swsAlgs.size() ? _DEC_WS_43865999___ : CSecureWString()) + CSecureWString( CAsn1::OidName( ui32A ) ); }
			fProp( gData, _DEC_WS_71C5143D_Digest_Algorithms, swsAlgs, false );
			fProp( gData, _DEC_WS_E9732B33_Embedded_Certificates, Grouped( psSig->vCerts.size() ), false );
			if ( psSig->sSigner.vSki.size() ) { fProp( gData, _DEC_WS_2360A47B_Signer_Key_Identifier, HexText( psSig->sSigner.vSki ), true ); }
			else { fProp( gData, _DEC_WS_781DD22C_Signer_Serial_Number, HexText( psSig->sSigner.vSerial ), true ); }
			CSecureWString swsSigned, swsUnsigned;
			for ( auto & aName : psSig->sSigner.vSignedAttrNames ) { swsSigned += (swsSigned.size() ? _DEC_WS_43865999___ : CSecureWString()) + CSecureWString( aName ); }
			for ( auto & aName : psSig->sSigner.vUnsignedAttrNames ) { swsUnsigned += (swsUnsigned.size() ? _DEC_WS_43865999___ : CSecureWString()) + CSecureWString( aName ); }
			fProp( gData, _DEC_WS_89790182_Signed_Attributes, psSig->sSigner.bSignedAttrs ? swsSigned : _DEC_WS_77301DA7_None__the_signature_covers_the_content_directly_, false );
			fProp( gData, _DEC_WS_2A1B8BEB_Unsigned_Attributes, swsUnsigned.size() ? swsUnsigned : _DEC_WS_DFA2AFF1_None, false );
			fProp( gData, _DEC_WS_7A0DC64C_File_Offset, CPeFormat::Hex( psSig->ui64Offset, 8 ) + _DEC_WS_43865999___ + Grouped( psSig->ui64Size ) + _DEC_WS_C1D51046__bytes, true );
			if ( psSig->vProblems.size() ) {
				for ( auto & aP : psSig->vProblems ) { gData.swsNote += (gData.swsNote.size() ? _DEC_WS_EF331695___ : CSecureWString()) + CSecureWString( aP ); }
				gData.crNote = cColors.crWarning;
			}
			vExtra.push_back( gData );

			CPePropertyGrid::MX_GROUP gDigest;
			gDigest.swsTitle = _DEC_WS_A7B28076_Image_Digest;
			fProp( gDigest, _DEC_WS_17F44E1A_Algorithm, CSecureWString( CAsn1::OidName( psSig->ui32ImageDigestAlg ) ), false );
			fProp( gDigest, _DEC_WS_589BEAC0_Recorded_Digest, HexText( psSig->vImageDigest ), true );
			fProp( gDigest, _DEC_WS_7582403B_Calculated_Digest, rRes.bCalculated ? HexText( rRes.vCalculated ) : _DEC_WS_A3C13CC1_Not_calculated_yet__Verify_Selected_, rRes.bCalculated );
			if ( rRes.bCalculated ) { fProp( gDigest, _DEC_WS_AA17C506_Comparison, rRes.vCalculated == psSig->vImageDigest ? (rRes.bContiguousMatch ? _DEC_WS_98C4AFEF_Match__contiguous_procedure_ : _DEC_WS_BB9AEA01_Match) : _DEC_WS_F85B4C14_Mismatch, false ); }
			vExtra.push_back( gDigest );
		}
		else if ( peEntry && peEntry->ui16Type == 1 ) {
			CPePropertyGrid::MX_GROUP gCert;
			gCert.swsTitle = _DEC_WS_52F94CDC_X_509_Certificate;
			for ( size_t C : peEntry->vCerts ) {
				const G::MX_CERT & cCert = m_psSigs.Certificates()[C];
				fProp( gCert, _DEC_WS_347307E6_Subject, CSecureWString( cCert.wsSubject ), false );
				fProp( gCert, _DEC_WS_AAD64A23_Issuer, CSecureWString( cCert.wsIssuer ), false );
			}
			gCert.swsNote = _DEC_WS_0F46AE34_WIN_CERT_TYPE_X509_entries_hold_a_bare_certificate__Windows_does_not_use_them_for_Authenticode_;
			gCert.crNote = cColors.crWarning;
			vRight.push_back( gCert );
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
		m_ppgExtra->SetGroups( vExtra );
	}

	/**
	 * Fills the Certificate Chain tab.
	 **/
	void CPeSignaturesPage::UpdateChain() {
		if ( !m_pscChain || !m_ppgCert ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		if ( m_pwChainKind ) { ::SendMessageW( m_pwChainKind->Wnd(), CB_SETCURSEL, m_bTimestampChain ? 1 : 0, 0 ); }
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		const std::vector<size_t> vChain = ShownChain();
		if ( m_sSelCert >= vChain.size() ) { m_sSelCert = 0; }
		const int64_t i64Now = NowUnix();
		std::vector<CPeSignatureChart::MX_CARD> vCards;
		for ( size_t I = vChain.size(); I-- > 0; ) {
			const G::MX_CERT * pcCert = psSig ? m_psSigs.ChainCert( psSig->rResults, vChain[I] ) : nullptr;
			if ( !pcCert ) { continue; }
			CPeSignatureChart::MX_CARD cCard;
			if ( I == 0 ) { cCard.swsRole = m_bTimestampChain ? _DEC_WS_CC54AA58_Timestamp_authority : _DEC_WS_104AF338_Publisher__signing_certificate_; }
			else if ( I + 1 == vChain.size() ) { cCard.swsRole = pcCert->bSelfIssued ? _DEC_WS_CD796618_Root_CA : _DEC_WS_A3365F8E_Top_of_the_chain__issuer_not_available_; }
			else { cCard.swsRole = _DEC_WS_194C09D9_Intermediate_CA; }
			cCard.swsName = CSecureWString( pcCert->wsSubjectName.size() ? pcCert->wsSubjectName : pcCert->wsSubject );
			cCard.swsDetails = _DEC_WS_CEFDCF90_Issued_by_ + CSecureWString( pcCert->wsIssuerName.size() ? pcCert->wsIssuerName : pcCert->wsIssuer ) + CPeFormat::Dot() + DateOnly( pcCert->i64NotBefore ) +
				_DEC_WS_0B85E70E__to_ + DateOnly( pcCert->i64NotAfter ) + CPeFormat::Dot() + CSecureWString( G::KeyText( (*pcCert) ) );
			const bool bTrusted = I + 1 == vChain.size() && psSig->rResults.bTrustedRoot && !m_bTimestampChain;
			if ( bTrusted ) {
				cCard.swsBadge = _DEC_WS_AF2845C5_Trusted_root;
				cCard.crBadge = cColors.crGood;
			}
			else if ( pcCert->ui8Source == G::MX_CS_STORE ) { cCard.swsBadge = _DEC_WS_0227053C_Certificate_store; }
			else if ( pcCert->ui8Source == G::MX_CS_RETRIEVED ) { cCard.swsBadge = _DEC_WS_E698B73F_Retrieved; }
			else if ( I + 1 == vChain.size() && pcCert->bSelfIssued ) {
				cCard.swsBadge = _DEC_WS_C460117F_Embedded__not_trusted_by_itself;
				cCard.crBadge = cColors.crWarning;
			}
			else { cCard.swsBadge = _DEC_WS_531F51A2_Embedded; }
			cCard.crStripe = (i64Now > pcCert->i64NotAfter || i64Now < pcCert->i64NotBefore) ? cColors.crWarning : cColors.crGood;
			vCards.push_back( cCard );
		}
		m_pscChain->SetChain( vCards, vCards.size() ? vCards.size() - 1 - m_sSelCert : SIZE_MAX );

		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		const G::MX_CERT * pcCert = SelectedCertificate();
		if ( pcCert ) {
			CPePropertyGrid::MX_GROUP gCert;
			gCert.swsTitle = _DEC_WS_A700559D_Certificate;
			fProp( gCert, _DEC_WS_347307E6_Subject, CSecureWString( pcCert->wsSubject ), false );
			fProp( gCert, _DEC_WS_AAD64A23_Issuer, CSecureWString( pcCert->wsIssuer ), false );
			fProp( gCert, _DEC_WS_A36660E3_Serial_Number, HexText( pcCert->vSerial ), true );
			fProp( gCert, _DEC_WS_EF3A0446_Valid_From, CSecureWString( CAsn1::TimeText( pcCert->i64NotBefore ) ), false );
			CSecureWString swsUntil = CSecureWString( CAsn1::TimeText( pcCert->i64NotAfter ) );
			if ( i64Now > pcCert->i64NotAfter ) { swsUntil += _DEC_WS_817B3460___expired_; }
			else if ( i64Now < pcCert->i64NotBefore ) { swsUntil += _DEC_WS_842ED01A___not_yet_valid_; }
			fProp( gCert, _DEC_WS_40C690BF_Valid_Until, swsUntil, false );
			fProp( gCert, _DEC_WS_22B52199_Public_Key, CSecureWString( G::KeyText( (*pcCert) ) ), false );
			fProp( gCert, _DEC_WS_8AE70987_Signature_Algorithm, CSecureWString( pcCert->wsSigAlg ), false );
			fProp( gCert, _DEC_WS_8B91310C_Key_Usage, pcCert->bKeyUsage ? CSecureWString( G::KeyUsageText( pcCert->ui16KeyUsage ) ) : _DEC_WS_F78C09B0_Not_restricted, false );
			CSecureWString swsEku;
			for ( auto & aE : pcCert->vEkuText ) { swsEku += (swsEku.size() ? _DEC_WS_43865999___ : CSecureWString()) + CSecureWString( aE ); }
			fProp( gCert, _DEC_WS_3C7C4978_Enhanced_Key_Usage, pcCert->bEku ? swsEku : _DEC_WS_F78C09B0_Not_restricted, false );
			CSecureWString swsBasic = !pcCert->bBasicConstraints ? _DEC_WS_FBBC5D1E_Not_present : (pcCert->bCa ? _DEC_WS_8EBBFF74_Certificate_authority : _DEC_WS_2B4E8CB2_End_entity);
			if ( pcCert->bCa && pcCert->i32PathLen >= 0 ) { swsBasic += _DEC_WS_8045C8C6___path_length_ + CPeFormat::Dec( uint64_t( pcCert->i32PathLen ) ); }
			fProp( gCert, _DEC_WS_EC819DC2_Basic_Constraints, swsBasic, false );
			const CSecureWString swsSource = pcCert->ui8Source == G::MX_CS_STORE ? _DEC_WS_88F8A304_Local_certificate_store : (pcCert->ui8Source == G::MX_CS_RETRIEVED ? _DEC_WS_AB2CCDAA_Retrieved_from_the_network :
				(_DEC_WS_7EB1C745_Embedded_in_the_signature + (pcCert->bFile ? (_DEC_WS_B85E4D0F__at_ + CPeFormat::Hex( pcCert->ui64Offset, 8 )) : CSecureWString())));
			fProp( gCert, _DEC_WS_58267A45_Source, swsSource, false );
			fProp( gCert, _DEC_WS_575F3330_SHA_1_Fingerprint, CSecureWString( CAsn1::Hex( pcCert->ui8Sha1, 20 ) ), true );
			fProp( gCert, _DEC_WS_ABB449F9_SHA_256_Fingerprint, CSecureWString( CAsn1::Hex( pcCert->ui8Sha256, 32 ) ), true );
			if ( pcCert->vSki.size() ) { fProp( gCert, _DEC_WS_A4A26A3F_Subject_Key_ID, HexText( pcCert->vSki ), true ); }
			if ( pcCert->bSelfIssued ) {
				gCert.swsNote = _DEC_WS_F165E9BD_This_certificate_is_self_issued___It_is_trusted_only_if_the_same_root_is_in_the_computer___s_trusted_root_store_;
				gCert.crNote = cColors.crWarning;
			}
			vGroups.push_back( gCert );
		}
		else {
			CPePropertyGrid::MX_GROUP gNone;
			gNone.swsTitle = _DEC_WS_A700559D_Certificate;
			gNone.swsNote = !psSig ? _DEC_WS_4B7EDA2F_Select_a_signature_ : (m_bTimestampChain ? _DEC_WS_C3701528_This_signature_has_no_timestamp_chain_ : _DEC_WS_A0EC6BDD_The_signing_certificate_is_not_embedded_in_the_signature_);
			gNone.crNote = cColors.crSubtle;
			vGroups.push_back( gNone );
		}
		m_ppgCert->SetGroups( vGroups );
	}

	/**
	 * Fills the Timestamp tab.
	 **/
	void CPeSignaturesPage::UpdateTimestamp() {
		if ( !m_ppgTimestamp || !m_pscTimeline ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		std::vector<CPeSignatureChart::MX_SPAN> vSpans;
		std::vector<CPeSignatureChart::MX_MARK> vMarks;
		CSecureWString swsMessage = _DEC_WS_4B7EDA2F_Select_a_signature_;
		if ( psSig ) {
			const G::MX_TIMESTAMP & tTs = psSig->tTimestamp;
			const G::MX_RESULTS & rRes = psSig->rResults;
			CPePropertyGrid::MX_GROUP gTs;
			gTs.swsTitle = _DEC_WS_2727649D_Timestamp;
			if ( tTs.ui8Type == G::MX_TS_NONE ) {
				fProp( gTs, _DEC_WS_2CECF817_Type, _DEC_WS_F78EB165_None__this_signature_is_not_timestamped, false );
				if ( psSig->sSigner.bSigningTime ) { fProp( gTs, _DEC_WS_35F6D066_signingTime, CSecureWString( CAsn1::TimeText( psSig->sSigner.i64SigningTime ) ) + _DEC_WS_A8586E29___claimed_by_the_signer__not_trusted_, false ); }
				gTs.swsNote = _DEC_WS_8988AE89_Without_a_timestamp__Windows_treats_the_signature_as_invalid_once_the_signing_certificate_expires_or_is_revoked_;
				gTs.crNote = cColors.crWarning;
			}
			else {
				const G::MX_CERT * pcTsa = tTs.sSigner.sCert < m_psSigs.Certificates().size() ? &m_psSigs.Certificates()[tTs.sSigner.sCert] : nullptr;
				fProp( gTs, _DEC_WS_2CECF817_Type, CSecureWString( G::TimestampTypeName( tTs.ui8Type ) ) + (tTs.ui8Type == G::MX_TS_LEGACY ? _DEC_WS_75DEA690___PKCS__9_countersignature_ : _DEC_WS_B910AC7A___Microsoft_RFC_3161_attribute_), false );
				fProp( gTs, _DEC_WS_C9483336_Time__UTC_, tTs.bTime ? CSecureWString( CAsn1::TimeText( tTs.i64Time ) ) : _DEC_WS_6154982B_Could_not_be_decoded, false );
				fProp( gTs, _DEC_WS_C808E85F_Authority, pcTsa ? CSecureWString( pcTsa->wsSubjectName.size() ? pcTsa->wsSubjectName : pcTsa->wsSubject ) : _DEC_WS_CD40D140__certificate_not_embedded_, false );
				fProp( gTs, _DEC_WS_7BFBC411_Digest_Algorithm, CSecureWString( CAsn1::OidName( tTs.ui32DigestAlg ) ), false );
				fProp( gTs, _DEC_WS_9CEB0EB9_Binding, tTs.ui8Type == G::MX_TS_LEGACY ? _DEC_WS_AFC76F66_The_countersignature___s_messageDigest_covers_the_signer___s_signature_value :
					_DEC_WS_B5D0BF37_The_TSTInfo_message_imprint_covers_the_signer___s_signature_value, false );
				fProp( gTs, _DEC_WS_C0000AEE_Bound_Digest, HexText( tTs.vImprint ), true );
				if ( tTs.ui8Type == G::MX_TS_RFC3161 ) {
					fProp( gTs, _DEC_WS_F7D10020_Policy, CSecureWString( tTs.wsPolicy ), true );
					fProp( gTs, _DEC_WS_A36660E3_Serial_Number, HexText( tTs.vSerial ), true );
				}
				fProp( gTs, _DEC_WS_A7E8EB9D_Location, CPeFormat::Hex( tTs.ui64Offset, 8 ) + _DEC_WS_43865999___ + Grouped( tTs.ui64Size ) + _DEC_WS_C1D51046__bytes, true );
				const uint8_t ui8State = rRes.ui8States[G::MX_CK_TIMESTAMP];
				fProp( gTs, _DEC_WS_42C01EF3_Verification, CSecureWString( G::StateName( ui8State ) ), false );
				if ( ui8State != G::MX_S_NOT_CHECKED ) {
					gTs.swsNote = CSecureWString( rRes.wsDetails[G::MX_CK_TIMESTAMP] );
					gTs.crNote = StateColor( ui8State );
				}
			}
			vGroups.push_back( gTs );

			const G::MX_CERT * pcSigner = psSig->sSigner.sCert < m_psSigs.Certificates().size() ? &m_psSigs.Certificates()[psSig->sSigner.sCert] : nullptr;
			if ( pcSigner ) {
				vSpans.push_back( { _DEC_WS_20C8FC4D_Signing_certificate, pcSigner->i64NotBefore, pcSigner->i64NotAfter, cColors.crAccent } );
				if ( tTs.ui8Type != G::MX_TS_NONE && tTs.sSigner.sCert < m_psSigs.Certificates().size() ) {
					const G::MX_CERT & cTsa = m_psSigs.Certificates()[tTs.sSigner.sCert];
					vSpans.push_back( { _DEC_WS_CC54AA58_Timestamp_authority, cTsa.i64NotBefore, cTsa.i64NotAfter, RGB( 0x06, 0xB6, 0xD4 ) } );
				}
				if ( tTs.ui8Type != G::MX_TS_NONE && tTs.bTime ) {
					const bool bInside = tTs.i64Time >= pcSigner->i64NotBefore && tTs.i64Time <= pcSigner->i64NotAfter;
					vMarks.push_back( { _DEC_WS_67F507D8_Timestamp_ + DateOnly( tTs.i64Time ), tTs.i64Time, bInside ? cColors.crGood : cColors.crBad } );
				}
				else if ( psSig->sSigner.bSigningTime ) { vMarks.push_back( { _DEC_WS_BFEAA709_signingTime__untrusted__ + DateOnly( psSig->sSigner.i64SigningTime ), psSig->sSigner.i64SigningTime, cColors.crWarning } ); }
				vMarks.push_back( { _DEC_WS_4214B3F6_Now_ + DateOnly( NowUnix() ), NowUnix(), cColors.crSubtle } );
			}
			else { swsMessage = _DEC_WS_35981CDE_The_signing_certificate_is_not_embedded__so_its_validity_period_is_unknown_; }
		}
		m_ppgTimestamp->SetGroups( vGroups );
		m_pscTimeline->SetTimeline( vSpans, vMarks, swsMessage );
	}

	/**
	 * Fills the Verification tab.
	 **/
	void CPeSignaturesPage::UpdateVerification() {
		if ( !m_ptResults || !m_ppgResult ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		if ( m_pwPolicy ) { ::SendMessageW( m_pwPolicy->Wnd(), CB_SETCURSEL, m_sSettings.ui32Policy, 0 ); }
		if ( m_pwRevocation ) { ::SendMessageW( m_pwRevocation->Wnd(), CB_SETCURSEL, m_sSettings.ui32Revocation, 0 ); }
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		std::vector<CPeTable::MX_ROW> vRows;
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( psSig ) {
			const G::MX_RESULTS & rRes = psSig->rResults;
			for ( uint32_t I = 0; I < G::MX_CK_TOTAL; ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				std::wstring wsFirst = rRes.wsDetails[I];
				const size_t sStop = wsFirst.find( L'\n' );
				if ( sStop != std::wstring::npos ) { wsFirst.resize( sStop ); }
				rRow.vCells = { CSecureWString( G::CheckName( I ) ), CSecureWString( G::StateName( rRes.ui8States[I] ) ),
					rRes.ui8States[I] == G::MX_S_NOT_CHECKED ? _DEC_WS_49958CBF_Click_Verify_Selected_or_Verify_All_ : CSecureWString( wsFirst ) };
				rRow.vColors = { CLR_INVALID, StateColor( rRes.ui8States[I] ), cColors.crSubtle };
				vRows.push_back( std::move( rRow ) );
			}
			if ( m_sSelCheck >= G::MX_CK_TOTAL ) { m_sSelCheck = 0; }
			CPePropertyGrid::MX_GROUP gCheck;
			gCheck.swsTitle = CSecureWString( G::CheckName( uint32_t( m_sSelCheck ) ) );
			fProp( gCheck, _DEC_WS_14C6C425_Result, CSecureWString( G::StateName( rRes.ui8States[m_sSelCheck] ) ), false );
			if ( rRes.ui8States[m_sSelCheck] != G::MX_S_NOT_CHECKED ) {
				gCheck.swsNote = CSecureWString( rRes.wsDetails[m_sSelCheck] );
				gCheck.crNote = StateColor( rRes.ui8States[m_sSelCheck] );
			}
			vGroups.push_back( gCheck );

			CPePropertyGrid::MX_GROUP gSum;
			gSum.swsTitle = _DEC_WS_A6E90CD7_Overall;
			fProp( gSum, _DEC_WS_7CAC602A_Status, CSecureWString( G::StatusName( rRes.ui8Status ) ), false );
			if ( rRes.ui8Status != G::MX_ST_NOT_CHECKED ) {
				const CSecureWString swsPolicies[3] = { _DEC_WS_CD1930DC_Authenticode__user_mode_, _DEC_WS_0719FA89_Kernel_mode_driver, _DEC_WS_A826A7D1_Cryptographic_integrity_only };
				const CSecureWString swsRevs[3] = { _DEC_WS_6347B949_Cache_only, _DEC_WS_999EBBDC_Online, _DEC_WS_BC8C69EF_Do_not_check };
				fProp( gSum, _DEC_WS_F7D10020_Policy, swsPolicies[std::min<uint32_t>( rRes.ui32Policy, 2 )], false );
				fProp( gSum, _DEC_WS_9E5881A9_Revocation, swsRevs[std::min<uint32_t>( rRes.ui32Revocation, 2 )], false );
				fProp( gSum, _DEC_WS_79FF0BD9_Verified_At, CSecureWString( CAsn1::TimeText( rRes.i64VerifiedAt ) ), false );
				fProp( gSum, _DEC_WS_EC43DDE0_Windows__WinVerifyTrust_, rRes.bWindows ? CSecureWString( rRes.wsWindows ) :
					(rRes.wsWindows.size() ? CSecureWString( rRes.wsWindows ) : (rRes.ui32Policy == G::MX_P_INTEGRITY ? _DEC_WS_5D31D799_Not_asked__the_policy_checks_cryptographic_integrity_only : _DEC_WS_50F9BA6A_Not_available)), false );
				gSum.swsNote = CSecureWString( rRes.wsSummary );
				gSum.crNote = StatusColor( rRes.ui8Status );
				if ( rRes.ui8States[G::MX_CK_CMS_SIGNATURE] == G::MX_S_PASS && rRes.ui8States[G::MX_CK_CERT_CHAIN] == G::MX_S_FAIL ) {
					gSum.swsNote += _DEC_WS_F3EA0204___The_signature_is_cryptographically_correct__but_the_publisher_is_not_trusted_on_this_computer_;
				}
				if ( rRes.ui8Status == G::MX_ST_FAILED && rRes.ui32Policy != G::MX_P_INTEGRITY && rRes.ui8States[G::MX_CK_CMS_SIGNATURE] == G::MX_S_PASS && rRes.ui8States[G::MX_CK_IMAGE_DIGEST] == G::MX_S_PASS ) {
					gSum.swsNote += _DEC_WS_59803105___The_file_is_intact__Cryptographic_integrity_only_would_pass_even_though_this_policy_fails_;
				}
			}
			else {
				gSum.swsNote = _DEC_WS_BF8E99A3_This_signature_has_not_been_verified_with_the_current_settings_;
				gSum.crNote = cColors.crSubtle;
			}
			vGroups.push_back( gSum );
		}
		m_ptResults->SetEmptyText( m_psSigs.Present() ? _DEC_WS_4B7EDA2F_Select_a_signature_ : _DEC_WS_2559FF5A_No_embedded_signature_to_verify_ );
		m_ptResults->SetRows( vRows );
		if ( vRows.size() ) { m_ptResults->SetSelectedId( uint32_t( m_sSelCheck ), false ); }
		m_ppgResult->SetGroups( vGroups );
	}

	/**
	 * Fills the Hash Coverage tab.
	 **/
	void CPeSignaturesPage::UpdateCoverage() {
		if ( !m_pimCoverage || !m_ptRegions || !m_ppgDigest ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fSectionName = [&]( size_t _sSection ) {
			CSecureWString swsName;
			if ( !m_ppoPeObject || _sSection >= m_ppoPeObject->Sections().size() ) { return swsName; }
			const auto & aSect = m_ppoPeObject->Sections()[_sSection];
			for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && aSect.Name[I]; ++I ) {
				const uint8_t ui8C = aSect.Name[I];
				swsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
			}
			if ( swsName.empty() ) { swsName = _DEC_WS_70659EFF__ + CPeFormat::Dec( _sSection + 1 ); }
			return swsName;
		};
		auto fKindColor = [&]( uint8_t _ui8Kind ) -> COLORREF {
			switch ( _ui8Kind ) {
				case G::MX_RK_HEADERS : { return RGB( 0x3B, 0x82, 0xF6 ); }
				case G::MX_RK_CHECKSUM : {}
				case G::MX_RK_SECURITY_ENTRY : { return cColors.crWarning; }
				case G::MX_RK_SECTION : { return RGB( 0x22, 0xC5, 0x5E ); }
				case G::MX_RK_EXTRA : { return RGB( 0x14, 0xB8, 0xA6 ); }
				case G::MX_RK_CERT_TABLE : { return cColors.crBad; }
				case G::MX_RK_GAP : { return cColors.crSubtle; }
				default : { return RGB( 0xA8, 0x55, 0xF7 ); }
			}
		};
		const auto & vRegions = m_psSigs.Regions();
		const uint64_t ui64File = m_ppoPeObject ? m_ppoPeObject->FileSize() : 0;
		std::vector<CPeImageMap::MX_ROW> vMap(3);
		vMap[0].swsLabel = _DEC_WS_2CAD992E_File;
		vMap[1].swsLabel = _DEC_WS_BD41516F_Specification;
		vMap[2].swsLabel = _DEC_WS_485C5858_Contiguous;
		for ( auto & aRow : vMap ) { aRow.ui64Total = std::max<uint64_t>( ui64File, 1 ); }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < vRegions.size(); ++I ) {
			const G::MX_REGION & rReg = vRegions[I];
			CSecureWString swsName = CSecureWString( G::RegionName( rReg.ui8Kind ) );
			if ( rReg.ui8Kind == G::MX_RK_SECTION ) { swsName += _DEC_WS_E1E89EA7___ + fSectionName( rReg.sSection ) + _DEC_WS_90B077E1__; }
			const CSecureWString swsHashed = (rReg.bHashed && rReg.bHashedContiguous) ? _DEC_WS_62C79002_Hashed_by_both_procedures : (rReg.bHashed ? _DEC_WS_8E9E8B0C_Specification_only :
				(rReg.bHashedContiguous ? _DEC_WS_FD5FEAE2_Contiguous_procedure_only : _DEC_WS_B74647D2_Excluded_from_the_digest));
			const CSecureWString swsDetails = swsName + CPeFormat::Dot() + CPeFormat::Hex( rReg.ui64Offset, 8 ) + CPeFormat::Dot() + Grouped( rReg.ui64Size ) + _DEC_WS_C1D51046__bytes + CPeFormat::Dot() + swsHashed;
			CPeImageMap::MX_SEGMENT sSeg;
			sSeg.ui64Start = rReg.ui64Offset;
			sSeg.ui64Size = rReg.ui64Size;
			sSeg.crColor = fKindColor( rReg.ui8Kind );
			sSeg.swsLabel = rReg.ui8Kind == G::MX_RK_SECTION ? fSectionName( rReg.sSection ) : CSecureWString( G::RegionName( rReg.ui8Kind ) );
			sSeg.swsDetails = swsDetails;
			sSeg.ui32Id = uint32_t( I );
			sSeg.bHatched = rReg.ui8Kind == G::MX_RK_GAP || rReg.ui8Kind == G::MX_RK_AFTER_TABLE;
			vMap[0].vSegments.push_back( sSeg );
			for ( size_t R = 1; R < 3; ++R ) {
				const bool bIn = R == 1 ? rReg.bHashed : rReg.bHashedContiguous;
				CPeImageMap::MX_SEGMENT sHash = sSeg;
				sHash.crColor = bIn ? cColors.crGood : cColors.crBad;
				sHash.bHatched = !bIn;
				sHash.swsLabel = bIn ? _DEC_WS_9C2CDD20_hashed : _DEC_WS_B16601B3_excluded;
				vMap[R].vSegments.push_back( sHash );
			}
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { swsName, CPeFormat::Hex( rReg.ui64Offset, 8 ), Grouped( rReg.ui64Size ), swsHashed };
			rRow.vSortKeys = { rReg.ui8Kind, rReg.ui64Offset, rReg.ui64Size, uint64_t( rReg.bHashed ) * 2 + uint64_t( rReg.bHashedContiguous ) };
			rRow.bSwatch = true;
			rRow.crSwatch = fKindColor( rReg.ui8Kind );
			rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, (!rReg.bHashed && !rReg.bHashedContiguous) ? cColors.crBad : ((rReg.bHashed != rReg.bHashedContiguous) ? cColors.crWarning : cColors.crSubtle) };
			vRows.push_back( std::move( rRow ) );
		}
		const std::vector<CPeImageMap::MX_LEGEND> vLegend = {
			{ fKindColor( G::MX_RK_HEADERS ), _DEC_WS_38BE7619_Headers, false },
			{ fKindColor( G::MX_RK_CHECKSUM ), _DEC_WS_C790D178_CheckSum_and_security_entry__excluded_, false },
			{ fKindColor( G::MX_RK_SECTION ), _DEC_WS_4BFEB38E_Section_data, false },
			{ fKindColor( G::MX_RK_EXTRA ), _DEC_WS_5C1530DE_Data_after_the_sections, false },
			{ fKindColor( G::MX_RK_CERT_TABLE ), _DEC_WS_861A636F_Certificate_table__excluded_, false },
			{ fKindColor( G::MX_RK_GAP ), _DEC_WS_8AE70162_Gaps_between_sections, true },
		};
		m_pimCoverage->SetContent( _DEC_WS_DC53B51C_Authenticode_hash_coverage, vRegions.empty() ? std::vector<CPeImageMap::MX_ROW>() : vMap, vLegend, _DEC_WS_97AA52E7_Click_a_region_to_select_it_ );
		m_ptRegions->SetRows( vRows );
		if ( m_sSelRegion < vRows.size() ) {
			m_ptRegions->SetSelectedId( uint32_t( m_sSelRegion ), false );
			m_pimCoverage->SetSelectedId( uint32_t( m_sSelRegion ) );
		}

		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		CPePropertyGrid::MX_GROUP gDigest;
		gDigest.swsTitle = _DEC_WS_A7B28076_Image_Digest;
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		if ( psSig && psSig->bPeImage ) {
			const G::MX_RESULTS & rRes = psSig->rResults;
			fProp( gDigest, _DEC_WS_17F44E1A_Algorithm, CSecureWString( CAsn1::OidName( psSig->ui32ImageDigestAlg ) ), false );
			fProp( gDigest, _DEC_WS_589BEAC0_Recorded_Digest, HexText( psSig->vImageDigest ), true );
			fProp( gDigest, _DEC_WS_7582403B_Calculated_Digest, rRes.bCalculated ? HexText( rRes.vCalculated ) : _DEC_WS_8EF52EAF_Not_calculated_yet__click_Verify_Selected, rRes.bCalculated );
			if ( rRes.bCalculated ) {
				const bool bMatch = rRes.vCalculated == psSig->vImageDigest;
				fProp( gDigest, _DEC_WS_AA17C506_Comparison, bMatch ? _DEC_WS_B48E8CBF_The_digests_match : _DEC_WS_93CD74AC_The_digests_differ__the_file_was_changed_after_it_was_signed, false );
				fProp( gDigest, _DEC_WS_1ECD3EBC_Procedure, rRes.bContiguousMatch ? _DEC_WS_F298AFCC_Contiguous__every_byte_except_the_excluded_areas_ : _DEC_WS_BDCEC616_Specification__headers__sections_in_file_order__data_after_the_sections_, false );
				gDigest.crNote = bMatch ? cColors.crGood : cColors.crBad;
				gDigest.swsNote = CSecureWString( rRes.wsDetails[G::MX_CK_IMAGE_DIGEST] );
			}
		}
		else {
			gDigest.swsNote = !m_psSigs.Present() ? _DEC_WS_0E519C9F_There_is_no_embedded_signature__so_no_digest_is_recorded___The_regions_show_what_an_Authenticode_signature_would_cover_ :
				_DEC_WS_B5752932_The_selected_signature_does_not_record_a_PE_image_digest_;
			gDigest.crNote = cColors.crSubtle;
		}
		vGroups.push_back( gDigest );
		m_ppgDigest->SetGroups( vGroups );
	}

	/**
	 * Fills the Catalogs tab.
	 **/
	void CPeSignaturesPage::UpdateCatalogs() {
		if ( !m_ppgCatalog || !m_ptCatalogs ) { return; }
		const MX_COLORS & cColors = Colors();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fSplit = []( const std::wstring &_wsPath, bool _bName ) {
			size_t sSlash = std::wstring::npos;
			for ( size_t I = 0; I < _wsPath.size(); ++I ) {
				if ( _wsPath[I] == L'\\' || _wsPath[I] == L'/' ) { sSlash = I; }
			}
			if ( sSlash == std::wstring::npos ) { return _bName ? _wsPath : std::wstring(); }
			return _bName ? _wsPath.substr( sSlash + 1 ) : _wsPath.substr( 0, sSlash );
		};
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		{
			CPePropertyGrid::MX_GROUP gEmbedded;
			gEmbedded.swsTitle = _DEC_WS_1985A39E_Embedded_Signature;
			fProp( gEmbedded, _DEC_WS_27867947_Availability, m_psSigs.Present() ? (_DEC_WS_E9029928_Present__ + Plural( m_psSigs.Signatures().size(), _DEC_WS_AE880141_signature, _DEC_WS_1A7B360C_signatures )) : _DEC_WS_B21C24A2_No_embedded_signature, false );
			if ( !m_psSigs.Present() ) {
				gEmbedded.swsNote = _DEC_WS_67099AFC_The_file_has_no_attribute_certificate_table___This_is_not_the_same_as_unsigned__Windows_components_are_usually_signed_through_catalogs_;
				gEmbedded.crNote = cColors.crSubtle;
			}
			vGroups.push_back( gEmbedded );
		}
		if ( m_sSelCatalog >= m_vCatalogs.size() ) { m_sSelCatalog = m_vCatalogs.size() ? 0 : SIZE_MAX; }
		{
			CPePropertyGrid::MX_GROUP gCat;
			gCat.swsTitle = _DEC_WS_4C143D8B_Catalog_Membership;
			if ( m_sSelCatalog < m_vCatalogs.size() ) {
				const MX_CATALOG_ROW & cRow = m_vCatalogs[m_sSelCatalog];
				fProp( gCat, _DEC_WS_C9A2D155_Membership, cRow.bMember ? _DEC_WS_2D6F8C28_Listed_in_this_catalog : _DEC_WS_29C2D518_Not_listed_in_this_catalog, false );
				fProp( gCat, _DEC_WS_3AAB85BE_Catalog_File, CSecureWString( fSplit( cRow.wsCatalog, true ) ), false );
				fProp( gCat, _DEC_WS_A7E8EB9D_Location, CSecureWString( fSplit( cRow.wsCatalog, false ) ), false );
				fProp( gCat, _DEC_WS_90440A9C_Member_Identifier, CSecureWString( cRow.wsTag ), true );
				fProp( gCat, _DEC_WS_8736CC80_Member_Digest, cRow.vDigest.size() ? (CSecureWString( CAsn1::OidName( cRow.ui32Alg ) ) + _DEC_WS_E96CCF45__ + HexText( cRow.vDigest )) : CSecureWString(), true );
				if ( cRow.wsMemberFile.size() ) { fProp( gCat, _DEC_WS_DECB3F46_Member_File_Name, CSecureWString( cRow.wsMemberFile ), false ); }
				if ( cRow.wsOsAttr.size() ) { fProp( gCat, _DEC_WS_C5BCF0E1_OS_Attributes, CSecureWString( cRow.wsOsAttr ), false ); }
				fProp( gCat, _DEC_WS_8883A8F7_Catalog_Signer, CSecureWString( cRow.wsSigner ), false );
				fProp( gCat, _DEC_WS_FFA585B0_Catalog_Signature, CSecureWString( G::StatusName( cRow.ui8Signature ) ) + (cRow.wsSignature.size() ? (CPeFormat::Dot() + CSecureWString( cRow.wsSignature )) : CSecureWString()), false );
				fProp( gCat, _DEC_WS_3BDE56F2_Catalog_Trust, CSecureWString( G::StateName( cRow.ui8Windows ) ) + (cRow.wsWindows.size() ? (CPeFormat::Dot() + CSecureWString( cRow.wsWindows )) : CSecureWString()), false );
				fProp( gCat, _DEC_WS_8A1DEB63_Members, cRow.bParsed ? Grouped( cRow.sMembers ) : CSecureWString(), false );
				if ( cRow.wsError.size() ) {
					gCat.swsNote = CSecureWString( cRow.wsError );
					gCat.crNote = cColors.crWarning;
				}
				else if ( cRow.bMember && cRow.ui8Windows == G::MX_S_PASS ) {
					gCat.swsNote = _DEC_WS_5D24446D_Windows_trusts_this_file_through_the_catalog_;
					gCat.crNote = cColors.crGood;
				}
			}
			else {
				fProp( gCat, _DEC_WS_C9A2D155_Membership, m_spJob && m_spJob->ui32Kind != MX_JK_VERIFY ? (_DEC_WS_1158BC55_Searching + Ellipsis()) :
					(m_bCatalogsSearched ? _DEC_WS_C2034FEE_No_installed_catalog_lists_this_file : _DEC_WS_9A110589_Not_searched), false );
				if ( m_wsCatalogError.size() ) {
					gCat.swsNote = CSecureWString( m_wsCatalogError );
					gCat.crNote = cColors.crWarning;
				}
			}
			vGroups.push_back( gCat );
		}
		m_ppgCatalog->SetGroups( vGroups );
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vCatalogs.size(); ++I ) {
			const MX_CATALOG_ROW & cRow = m_vCatalogs[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { CSecureWString( fSplit( cRow.wsCatalog, true ) ), cRow.bInstalled ? _DEC_WS_DA5088BB_Installed : _DEC_WS_AAFA226D_Opened, cRow.bMember ? _DEC_WS_255D8BD5_Listed : _DEC_WS_94B798A6_Not_listed,
				CSecureWString( G::StateName( cRow.ui8Windows ) ) };
			rRow.vColors = { CLR_INVALID, cColors.crSubtle, cRow.bMember ? cColors.crGood : cColors.crWarning, StateColor( cRow.ui8Windows ) };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptCatalogs->SetRows( vRows );
		if ( m_sSelCatalog < vRows.size() ) { m_ptCatalogs->SetSelectedId( uint32_t( m_sSelCatalog ), false ); }
	}

	/**
	 * Fills the Raw Bytes tab.
	 **/
	void CPeSignaturesPage::UpdateRaw() {
		if ( !m_psbBytes ) { return; }
		if ( m_pwScope ) { ::SendMessageW( m_pwScope->Wnd(), CB_SETCURSEL, m_ui32RawScope, 0 ); }
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		if ( !peEntry ) {
			m_psbBytes->SetData( 0, std::vector<uint8_t>(), std::vector<uint8_t>(), m_psSigs.Present() ? _DEC_WS_39F12A09_Select_an_entry_ : _DEC_WS_36BE3CA2_No_embedded_signature_ );
			return;
		}
		const uint64_t ui64Aligned = (uint64_t( peEntry->ui32Length ) + 7) & ~7ULL;
		uint64_t ui64Start = 0, ui64Size = ui64Aligned;
		if ( m_ui32RawScope == MX_RS_HEADER ) { ui64Size = 8; }
		else if ( m_ui32RawScope == MX_RS_PAYLOAD ) {
			ui64Start = 8;
			ui64Size = peEntry->ui64Encoded ? peEntry->ui64Encoded : (ui64Aligned > 8 ? ui64Aligned - 8 : 0);
		}
		ui64Size = std::min<uint64_t>( ui64Size, MX_MAX_RAW );
		const std::vector<uint8_t> vBytes = m_psSigs.EntryBytes( m_sSelEntry, ui64Start, size_t( ui64Size ) );
		const std::vector<uint8_t> vKinds = m_psSigs.ByteKinds( m_sSelEntry, ui64Start, vBytes.size() );
		if ( m_psbBytes->Base() != peEntry->ui64Offset + ui64Start || m_psbBytes->Size() != vBytes.size() ) {
			m_psbBytes->SetData( peEntry->ui64Offset + ui64Start, vBytes, vKinds, _DEC_WS_CFF636BE_The_bytes_could_not_be_read_from_the_file_ );
		}
		if ( peEntry->bParsed && peEntry->aTree.Valid( m_ui32SelNode ) ) { m_psbBytes->SetHighlight( peEntry->aTree.FileOffset( m_ui32SelNode ), peEntry->aTree.EncodedSize( m_ui32SelNode ), false ); }
		else { m_psbBytes->SetHighlight( 0, 0, false ); }
	}

	/**
	 * Fills the ASN.1 tab.
	 *
	 * \param _bRebuild True to rebuild the rows.
	 **/
	void CPeSignaturesPage::UpdateTree( bool _bRebuild ) {
		if ( !m_ptTree || !m_ppgNode ) { return; }
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		const CAsn1 * paTree = (peEntry && peEntry->bParsed) ? &peEntry->aTree : nullptr;
		if ( m_sTreeEntry != m_sSelEntry ) {
			m_sTreeEntry = m_sSelEntry;
			m_sExpanded.clear();
			m_ui32SelNode = CAsn1::MX_NONE;
			if ( paTree ) {
				for ( uint32_t I = 0; I < paTree->Nodes().size() && m_sExpanded.size() < 400; ++I ) {
					if ( paTree->Nodes()[I].ui16Depth < 4 && paTree->Nodes()[I].ui32Children ) { m_sExpanded.insert( I ); }
				}
			}
			_bRebuild = true;
		}
		if ( _bRebuild ) {
			m_vTreeRows.clear();
			std::vector<CPeTable::MX_ROW> vRows;
			if ( paTree ) {
				const auto & vNodes = paTree->Nodes();
				std::vector<uint32_t> vStack;
				for ( uint32_t I = 0; I < vNodes.size(); ++I ) {
					if ( vNodes[I].ui32Parent == CAsn1::MX_NONE ) { vStack.push_back( I ); }
				}
				std::reverse( vStack.begin(), vStack.end() );
				while ( vStack.size() && m_vTreeRows.size() < MX_MAX_TREE_ROWS ) {
					const uint32_t ui32N = vStack.back();
					vStack.pop_back();
					if ( ui32N >= vNodes.size() ) { continue; }
					const CAsn1::MX_NODE & nNode = vNodes[ui32N];
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( m_vTreeRows.size() );
					CSecureWString swsElem = CSecureWString( paTree->TagText( ui32N ) );
					if ( nNode.ui32Children ) { swsElem += _DEC_WS_E1E89EA7___ + Grouped( nNode.ui32Children ) + _DEC_WS_90B077E1__; }
					std::wstring wsValue = paTree->ValueText( ui32N );
					if ( wsValue.size() > 200 ) {
						wsValue.resize( 200 );
						wsValue.push_back( wchar_t( 0x2026 ) );
					}
					rRow.vCells = { swsElem, CPeFormat::Hex( paTree->FileOffset( ui32N ), 8 ), CPeFormat::Dec( nNode.ui32Header ), nNode.bIndefinite ? _DEC_WS_770D7038_indefinite : Grouped( nNode.ui64Length ),
						CSecureWString( wsValue ) };
					rRow.vColors = { nNode.ui8Class == CAsn1::MX_CL_CONTEXT ? Colors().crAccent : CLR_INVALID, Colors().crSubtle, Colors().crSubtle, CLR_INVALID, Colors().crSubtle };
					rRow.ui32Indent = nNode.ui16Depth;
					const bool bOpen = m_sExpanded.count( ui32N ) != 0;
					rRow.ui8Expander = nNode.ui32Children ? (bOpen ? CPeTable::MX_E_EXPANDED : CPeTable::MX_E_COLLAPSED) : CPeTable::MX_E_NONE;
					vRows.push_back( std::move( rRow ) );
					m_vTreeRows.push_back( ui32N );
					if ( bOpen ) {
						std::vector<uint32_t> vKids;
						for ( uint32_t ui32C = nNode.ui32FirstChild; ui32C != CAsn1::MX_NONE && ui32C < vNodes.size() && vKids.size() <= nNode.ui32Children; ui32C = vNodes[ui32C].ui32Next ) { vKids.push_back( ui32C ); }
						for ( size_t K = vKids.size(); K-- > 0; ) { vStack.push_back( vKids[K] ); }
					}
				}
			}
			m_ptTree->SetEmptyText( peEntry ? (peEntry->bParsed ? _DEC_WS_780DC595_The_payload_is_empty_ : _DEC_WS_D92950F9_The_payload_could_not_be_decoded_as_ASN_1_) : _DEC_WS_39F12A09_Select_an_entry_ );
			m_ptTree->SetRows( vRows );
		}
		for ( size_t I = 0; I < m_vTreeRows.size(); ++I ) {
			if ( m_vTreeRows[I] == m_ui32SelNode ) {
				m_ptTree->SetSelectedId( uint32_t( I ), false );
				break;
			}
		}
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( paTree && paTree->Valid( m_ui32SelNode ) ) {
			const CAsn1::MX_NODE & nNode = paTree->Node( m_ui32SelNode );
			CPePropertyGrid::MX_GROUP gNode;
			gNode.swsTitle = CSecureWString( paTree->TagText( m_ui32SelNode ) );
			const CSecureWString swsClasses[4] = { _DEC_WS_26497442_Universal, _DEC_WS_22C75216_Application, _DEC_WS_9A50911B_Context_specific, _DEC_WS_1DBBF84D_Private };
			fProp( gNode, _DEC_WS_76E3122A_Tag_Class, swsClasses[nNode.ui8Class & 3], false );
			fProp( gNode, _DEC_WS_2D00F05C_Tag_Number, CPeFormat::Dec( nNode.ui32Tag ), false );
			fProp( gNode, _DEC_WS_F2BA5271_Form, nNode.bConstructed ? _DEC_WS_F57EC835_Constructed : (nNode.bEncapsulated ? _DEC_WS_4928A021_Primitive__contains_encapsulated_DER_ : _DEC_WS_A3AE4F78_Primitive), false );
			fProp( gNode, _DEC_WS_7A0DC64C_File_Offset, CPeFormat::Hex( paTree->FileOffset( m_ui32SelNode ), 8 ), true );
			fProp( gNode, _DEC_WS_9172A313_Header_Length, Plural( nNode.ui32Header, _DEC_WS_9DC09A6E_byte, _DEC_WS_B19943CE_bytes ), false );
			fProp( gNode, _DEC_WS_810369FB_Payload_Length, nNode.bIndefinite ? (Plural( nNode.ui64Length, _DEC_WS_9DC09A6E_byte, _DEC_WS_B19943CE_bytes ) + _DEC_WS_A4DD6226___indefinite_length_) : Plural( nNode.ui64Length, _DEC_WS_9DC09A6E_byte, _DEC_WS_B19943CE_bytes ), false );
			fProp( gNode, _DEC_WS_9EA327A8_Encoded_Length, Plural( paTree->EncodedSize( m_ui32SelNode ), _DEC_WS_9DC09A6E_byte, _DEC_WS_B19943CE_bytes ), false );
			fProp( gNode, _DEC_WS_3B62336D_Depth, CPeFormat::Dec( nNode.ui16Depth ), false );
			if ( nNode.ui32Children ) { fProp( gNode, _DEC_WS_58E1D3EC_Children, Grouped( nNode.ui32Children ), false ); }
			if ( nNode.ui8Class == CAsn1::MX_CL_UNIVERSAL && nNode.ui32Tag == CAsn1::MX_T_OID ) {
				fProp( gNode, _DEC_WS_D48D622A_OID, CSecureWString( paTree->OidText( m_ui32SelNode ) ), true );
				fProp( gNode, _DEC_WS_CE5156D8_OID_Name, CSecureWString( CAsn1::OidName( paTree->Oid( m_ui32SelNode ) ) ), false );
			}
			std::wstring wsValue = paTree->ValueText( m_ui32SelNode );
			if ( wsValue.size() > 600 ) {
				wsValue.resize( 600 );
				wsValue.push_back( wchar_t( 0x2026 ) );
			}
			fProp( gNode, _DEC_WS_D02E9AF9_Decoded_Value, CSecureWString( wsValue ), false );
			const std::vector<uint8_t> vEnc = paTree->Encoding( m_ui32SelNode );
			const size_t sShow = std::min<size_t>( vEnc.size(), 48 );
			fProp( gNode, _DEC_WS_3EF5AD3F_Raw_Bytes, CSecureWString( CAsn1::Hex( vEnc.data(), sShow, L' ' ) ) + (vEnc.size() > sShow ? Ellipsis() : CSecureWString()), true );
			vGroups.push_back( gNode );
		}
		else {
			CPePropertyGrid::MX_GROUP gNone;
			gNone.swsTitle = _DEC_WS_8EFD67A5_Element;
			gNone.swsNote = _DEC_WS_0883E247_Select_an_element_to_see_its_tag__lengths__and_decoded_value___Double_click_to_select_it_in_Deus_Hex_Machina_;
			gNone.crNote = Colors().crSubtle;
			vGroups.push_back( gNone );
		}
		m_ppgNode->SetGroups( vGroups );
		UpdateButtons();
	}

	/**
	 * Fills the Validation tab.
	 **/
	void CPeSignaturesPage::UpdateIssues() {
		if ( !m_ptIssues || !m_ppgIssue ) { return; }
		const MX_COLORS & cColors = Colors();
		m_vIssues = m_psSigs.Issues();
		std::vector<CPeTable::MX_ROW> vRows;
		const CSecureWString swsSev[3] = { _DEC_WS_9C1C9375_Error, _DEC_WS_8FF3A55A_Warning, _DEC_WS_AFE59754_Information };
		const COLORREF crSev[3] = { cColors.crBad, cColors.crWarning, cColors.crSubtle };
		for ( size_t I = 0; I < m_vIssues.size(); ++I ) {
			const G::MX_ISSUE & iIssue = m_vIssues[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			const uint8_t ui8Sev = std::min<uint8_t>( iIssue.ui8Severity, 2 );
			rRow.vCells = { swsSev[ui8Sev], iIssue.ui8Kind == G::MX_IK_TRUST ? _DEC_WS_CBC7C3AA_Trust : _DEC_WS_EDF0B549_Structure, iIssue.sEntry != SIZE_MAX ? CPeFormat::Dec( iIssue.sEntry + 1 ) : CPeFormat::Dash(),
				iIssue.bOffset ? CPeFormat::Hex( iIssue.ui64Offset, 8 ) : CPeFormat::Dash(), CSecureWString( iIssue.wsText ) };
			rRow.vSortKeys = { ui8Sev, iIssue.ui8Kind, iIssue.sEntry, iIssue.ui64Offset, 0 };
			rRow.vColors = { crSev[ui8Sev], CLR_INVALID, cColors.crSubtle, cColors.crSubtle, CLR_INVALID };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptIssues->SetEmptyText( m_psSigs.Present() ? _DEC_WS_42A9AB3A_No_problems_were_found_ : _DEC_WS_530BF570_No_embedded_signature__there_is_nothing_to_validate_ );
		m_ptIssues->SetRows( vRows );
		if ( m_sSelIssue >= m_vIssues.size() ) { m_sSelIssue = m_vIssues.size() ? 0 : SIZE_MAX; }
		if ( m_sSelIssue != SIZE_MAX ) { m_ptIssues->SetSelectedId( uint32_t( m_sSelIssue ), false ); }
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		CPePropertyGrid::MX_GROUP gIssue;
		gIssue.swsTitle = _DEC_WS_D36C0C3A_Issue;
		size_t sStructure = 0, sTrust = 0;
		for ( auto & aIssue : m_vIssues ) { (aIssue.ui8Kind == G::MX_IK_TRUST ? sTrust : sStructure) += 1; }
		CPePropertyGrid::MX_PROPERTY pCounts;
		pCounts.swsLabel = _DEC_WS_90B3992F_Totals;
		pCounts.swsValue = Plural( sStructure, _DEC_WS_79353FC5_structure_problem, _DEC_WS_F079CC0B_structure_problems ) + _DEC_WS_43865999___ + Plural( sTrust, _DEC_WS_410FB316_trust_finding, _DEC_WS_EF9B75E9_trust_findings );
		gIssue.vProperties.push_back( pCounts );
		if ( m_sSelIssue < m_vIssues.size() ) {
			gIssue.swsNote = CSecureWString( m_vIssues[m_sSelIssue].wsText );
			gIssue.crNote = crSev[std::min<uint8_t>( m_vIssues[m_sSelIssue].ui8Severity, 2 )];
		}
		vGroups.push_back( gIssue );
		m_ppgIssue->SetGroups( vGroups );
		UpdateButtons();
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeSignaturesPage::UpdateButtons() {
		auto fEnable = []( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const bool bJob = m_spJob != nullptr;
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		bool bAnyResult = false;
		for ( auto & aSig : m_psSigs.Signatures() ) { bAnyResult = bAnyResult || aSig.rResults.ui8Status != G::MX_ST_NOT_CHECKED; }
		fEnable( m_pwTableInHex, m_psSigs.Present() && m_ppoPeObject && m_psSigs.TableOffset() < m_ppoPeObject->FileSize() );
		fEnable( m_pwVerifyAll, !bJob && m_psSigs.Signatures().size() );
		fEnable( m_pwHeadButtons[0], peEntry != nullptr );
		fEnable( m_pwHeadButtons[1], peEntry && peEntry->bParsed && peEntry->ui64Encoded );
		fEnable( m_pwHeadButtons[2], !bJob && psSig );
		fEnable( m_pwVerifyButtons[0], !bJob && psSig );
		fEnable( m_pwVerifyButtons[1], !bJob && m_psSigs.Signatures().size() );
		fEnable( m_pwVerifyButtons[2], !bJob && bAnyResult );
		fEnable( m_pwExportCert, SelectedCertificate() != nullptr );
		fEnable( m_pwChainKind, psSig != nullptr );
		fEnable( m_pwViewTsChain, psSig && psSig->tTimestamp.ui8Type != G::MX_TS_NONE );
		fEnable( m_pwRegionInHex, m_sSelRegion < m_psSigs.Regions().size() );
		fEnable( m_pwSearchCatalogs, !bJob && m_ppoPeObject && !m_ppoPeObject->GetPath().empty() );
		fEnable( m_pwOpenCatalog, !bJob && m_ppoPeObject );
		fEnable( m_pwBytesInHex, m_ui64SelByte != UINT64_MAX );
		fEnable( m_pwNodeInHex, peEntry && peEntry->bParsed && peEntry->aTree.Valid( m_ui32SelNode ) );
		fEnable( m_pwIssueInHex, m_sSelIssue < m_vIssues.size() && m_vIssues[m_sSelIssue].bOffset );
	}

	/**
	 * Starts verifying signatures.
	 *
	 * \param _vSignatures The signatures.
	 **/
	void CPeSignaturesPage::StartVerify( const std::vector<size_t> &_vSignatures ) {
		if ( _vSignatures.empty() || m_spJob ) { return; }
		try {
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			spJob->ui32Kind = MX_JK_VERIFY;
			spJob->sSettings = m_sSettings;
			spJob->vSignatures = _vSignatures;
			spJob->sTotal = _vSignatures.size();
			if ( !StartJob( spJob ) ) { SetMessage( _DEC_WS_04288570_Verification_could_not_be_started_, true ); }
		}
		catch ( ... ) { SetMessage( _DEC_WS_04288570_Verification_could_not_be_started_, true ); }
	}

	/**
	 * Starts searching the installed catalogs.
	 **/
	void CPeSignaturesPage::StartCatalogSearch() {
		if ( m_spJob || !m_ppoPeObject ) { return; }
		try {
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			spJob->ui32Kind = MX_JK_SEARCH_CATALOGS;
			spJob->sSettings = m_sSettings;
			spJob->sTotal = 1;
			if ( !StartJob( spJob ) ) { SetMessage( _DEC_WS_7BC427D8_The_catalog_search_could_not_be_started_, true ); }
		}
		catch ( ... ) { SetMessage( _DEC_WS_7BC427D8_The_catalog_search_could_not_be_started_, true ); }
	}

	/**
	 * Asks for a catalog file and starts checking it.
	 **/
	void CPeSignaturesPage::OpenCatalog() {
		if ( m_spJob || !m_ppoPeObject ) { return; }
		std::wstring wsFilter;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			wsFilter += _swsText;
			wsFilter.push_back( L'\0' );
		};
		fAdd( _DEC_WS_2085EB5F_Security_catalogs____cat_ );
		fAdd( _DEC_WS_6CA1820F___cat );
		fAdd( _DEC_WS_C2547134_All_files______ );
		fAdd( _DEC_WS_1A27DADE____ );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
		if ( !::GetOpenFileNameW( &ofnFile ) ) { return; }
		try {
			std::shared_ptr<MX_JOB> spJob = std::make_shared<MX_JOB>();
			spJob->ui32Kind = MX_JK_OPEN_CATALOG;
			spJob->sSettings = m_sSettings;
			spJob->wsCatalog = ofnFile.lpstrFile;
			spJob->sTotal = 1;
			if ( !StartJob( spJob ) ) { SetMessage( _DEC_WS_41BBE4FE_The_catalog_could_not_be_checked_, true ); }
		}
		catch ( ... ) { SetMessage( _DEC_WS_41BBE4FE_The_catalog_could_not_be_checked_, true ); }
	}

	/**
	 * Starts a job on the worker thread.
	 *
	 * \param _spJob The job.
	 * \return Returns true if the job started.
	 **/
	bool CPeSignaturesPage::StartJob( const std::shared_ptr<MX_JOB> &_spJob ) {
		if ( m_spJob || !_spJob || !m_ppoPeObject ) { return false; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		const CPeSignatures * ppsSigs = &m_psSigs;
		const std::wstring wsPath = m_ppoPeObject->GetPath();
		std::shared_ptr<MX_JOB> spJob = _spJob;
		try {
			m_tThread = std::thread( [spJob, ppsSigs, wsPath]() {
				try {
					RunJob( (*spJob), (*ppsSigs), wsPath );
				}
				catch ( ... ) { spJob->wsError = _DEC_WS_8D6FFED5_The_job_failed_unexpectedly_; }
				spJob->abDone = true;
			} );
		}
		catch ( ... ) { return false; }
		m_spJob = spJob;
		::SetTimer( Wnd(), MX_JOB_TIMER, 80, NULL );
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		return true;
	}

	/**
	 * Runs a job (on the worker thread).
	 *
	 * \param _jJob The job.
	 * \param _psSigs The signatures.
	 * \param _wsPath The PE file.
	 **/
	void CPeSignaturesPage::RunJob( MX_JOB &_jJob, const CPeSignatures &_psSigs, const std::wstring &_wsPath ) {
		switch ( _jJob.ui32Kind ) {
			case MX_JK_VERIFY : {
				for ( size_t sSig : _jJob.vSignatures ) {
					if ( _jJob.abCancel ) { break; }
					_jJob.vResults.push_back( { sSig, _psSigs.Verify( sSig, _jJob.sSettings, _jJob.abCancel ) } );
					++_jJob.asProgress;
				}
				break;
			}
			case MX_JK_SEARCH_CATALOGS : {
				const CPeSignatureTrust::MX_CATALOG_SEARCH csSearch = CPeSignatureTrust::SearchCatalogs( _wsPath, _jJob.sSettings, _jJob.abCancel );
				if ( csSearch.bError || (csSearch.vHits.empty() && csSearch.wsError.size()) ) { _jJob.wsError = csSearch.wsError; }
				_jJob.sTotal = std::max<size_t>( csSearch.vHits.size(), 1 );
				for ( const auto & aHit : csSearch.vHits ) {
					if ( _jJob.abCancel ) { break; }
					CheckCatalog( aHit.wsCatalog, _psSigs, _jJob.sSettings, _jJob.abCancel, _jJob.vCatalogs, &aHit, _wsPath );
					++_jJob.asProgress;
				}
				break;
			}
			default : {
				CheckCatalog( _jJob.wsCatalog, _psSigs, _jJob.sSettings, _jJob.abCancel, _jJob.vCatalogs, nullptr, _wsPath );
				++_jJob.asProgress;
			}
		}
	}

	/**
	 * Checks a catalog file (on the worker thread).
	 *
	 * \param _wsCatalog The catalog file.
	 * \param _psSigs The signatures of the PE file.
	 * \param _sSettings The settings.
	 * \param _abCancel Set to stop.
	 * \param _vRows Receives the rows.
	 * \param _pchHit The installed-catalog hit, or nullptr for a catalog the user opened.
	 * \param _wsPath The PE file.
	 **/
	void CPeSignaturesPage::CheckCatalog( const std::wstring &_wsCatalog, const CPeSignatures &_psSigs, const CPeSignatures::MX_SETTINGS &_sSettings,
		const std::atomic<bool> &_abCancel, std::vector<MX_CATALOG_ROW> &_vRows, const CPeSignatureTrust::MX_CATALOG_HIT * _pchHit, const std::wstring &_wsPath ) {
		MX_CATALOG_ROW crBase;
		crBase.bInstalled = _pchHit != nullptr;
		crBase.wsCatalog = _wsCatalog;
		if ( _pchHit ) {
			crBase.bMember = true;
			crBase.wsTag = _pchHit->wsMemberTag;
			crBase.ui32Alg = _pchHit->ui32HashAlg;
			crBase.vFileDigest = _pchHit->vHash;
			crBase.vDigest = _pchHit->vHash;
			crBase.ui8Windows = _pchHit->ui8State;
			crBase.wsWindows = _pchHit->wsDetails;
		}
		std::vector<uint8_t> vData;
		if ( !ReadWholeFile( _wsCatalog, CPeSignatures::MX_MAX_TABLE, vData ) ) {
			crBase.wsError = _DEC_WS_231F8E70_The_catalog_file_could_not_be_read__it_may_be_missing__locked__or_larger_than_64_MiB__;
			_vRows.push_back( crBase );
			return;
		}
		CPeSignatures psCat;
		psCat.SetTrustHook( &CPeSignatureTrust::Evaluate );
		crBase.bParsed = psCat.LoadCatalog( _wsCatalog, vData.data(), vData.size() );
		vData.clear();
		if ( !crBase.bParsed ) {
			crBase.wsError = _DEC_WS_F409DFA6_The_file_is_not_a_signed_catalog_;
			_vRows.push_back( crBase );
			return;
		}
		crBase.sMembers = psCat.CatalogMembers().size();
		const CPeSignatures::MX_SIGNATURE & sCatSig = psCat.Signatures()[0];
		if ( sCatSig.sSigner.sCert < psCat.Certificates().size() ) {
			const CPeSignatures::MX_CERT & cSigner = psCat.Certificates()[sCatSig.sSigner.sCert];
			crBase.wsSigner = cSigner.wsSubjectName.size() ? cSigner.wsSubjectName : cSigner.wsSubject;
		}
		if ( !_abCancel ) {
			const CPeSignatures::MX_RESULTS rCat = psCat.Verify( 0, _sSettings, _abCancel );
			crBase.ui8Signature = rCat.ui8Status;
			crBase.wsSignature = rCat.wsSummary;
		}
		const auto & vMembers = psCat.CatalogMembers();
		if ( _pchHit ) {
			const std::wstring wsTag = Folded( _pchHit->wsMemberTag );
			for ( const auto & aMember : vMembers ) {
				if ( Folded( aMember.wsTag ) != wsTag ) { continue; }
				crBase.wsMemberFile = aMember.wsFile;
				crBase.wsOsAttr = aMember.wsOsAttr;
				if ( aMember.vDigest.size() ) {
					crBase.ui32Alg = aMember.ui32DigestAlg;
					crBase.vDigest = aMember.vDigest;
				}
				break;
			}
			_vRows.push_back( crBase );
			return;
		}
		std::vector<std::pair<uint32_t, std::vector<uint8_t>>> vDigests;
		const std::vector<size_t> vMatches = _psSigs.MatchCatalog( psCat, _abCancel, vDigests );
		if ( vMatches.empty() ) {
			crBase.bMember = false;
			crBase.wsError = _DEC_WS_D7D6317F_The_catalog_does_not_list_this_file__no_member_matches_its_SHA_1_or_SHA_256_Authenticode_digest_;
			_vRows.push_back( crBase );
			return;
		}
		for ( size_t sIdx : vMatches ) {
			if ( sIdx >= vMembers.size() || _abCancel ) { continue; }
			const auto & aMember = vMembers[sIdx];
			MX_CATALOG_ROW crRow = crBase;
			crRow.bMember = true;
			crRow.wsTag = aMember.wsTag;
			crRow.ui32Alg = aMember.ui32DigestAlg;
			crRow.vDigest = aMember.vDigest;
			crRow.wsMemberFile = aMember.wsFile;
			crRow.wsOsAttr = aMember.wsOsAttr;
			for ( const auto & aDigest : vDigests ) {
				if ( aDigest.second == aMember.vDigest || aDigest.second == aMember.vIdentifier || Folded( CAsn1::Hex( aDigest.second.data(), aDigest.second.size() ) ) == Folded( aMember.wsTag ) ) {
					crRow.vFileDigest = aDigest.second;
					break;
				}
			}
			uint32_t ui32Res = 0;
			crRow.ui8Windows = CPeSignatureTrust::VerifyCatalogMember( _wsCatalog, _wsPath, aMember.wsTag, crRow.vFileDigest, _sSettings, ui32Res, crRow.wsWindows );
			_vRows.push_back( crRow );
		}
	}

	/**
	 * Collects the result of a finished job.
	 **/
	void CPeSignaturesPage::FinishJob() {
		if ( !m_spJob ) {
			::KillTimer( Wnd(), MX_JOB_TIMER );
			return;
		}
		if ( !m_spJob->abDone ) {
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
		try {
			if ( spJob->ui32Kind == MX_JK_VERIFY ) {
				const bool bCurrent = spJob->sSettings.ui32Policy == m_sSettings.ui32Policy && spJob->sSettings.ui32Revocation == m_sSettings.ui32Revocation;
				if ( bCurrent && !spJob->abCancel ) {
					size_t sFailed = 0;
					for ( auto & aRes : spJob->vResults ) {
						m_psSigs.SetResults( aRes.first, aRes.second );
						sFailed += aRes.second.ui8Status == G::MX_ST_FAILED ? 1 : 0;
					}
					SetMessage( _DEC_WS_0FF9A0D9_Verified_ + Plural( spJob->vResults.size(), _DEC_WS_AE880141_signature, _DEC_WS_1A7B360C_signatures ) + (sFailed ? (_DEC_WS_4605DD0F___ + Grouped( sFailed ) + _DEC_WS_C113EF3F__failed_) : _DEC_WS_0ED4E242__), sFailed != 0 );
				}
				ApplyFilter();
			}
			else {
				const bool bInstalled = spJob->ui32Kind == MX_JK_SEARCH_CATALOGS;
				if ( bInstalled ) {
					m_bCatalogsSearched = true;
					m_wsCatalogError = spJob->wsError;
				}
				std::vector<MX_CATALOG_ROW> vKeep;
				for ( auto & aRow : m_vCatalogs ) {
					if ( bInstalled ? aRow.bInstalled : (aRow.bInstalled || Folded( aRow.wsCatalog ) != Folded( spJob->wsCatalog )) ) {
						if ( !(bInstalled && aRow.bInstalled) ) { vKeep.push_back( aRow ); }
					}
				}
				const size_t sFirstNew = vKeep.size();
				for ( auto & aRow : spJob->vCatalogs ) { vKeep.push_back( aRow ); }
				m_vCatalogs = std::move( vKeep );
				m_sSelCatalog = sFirstNew < m_vCatalogs.size() ? sFirstNew : (m_vCatalogs.size() ? 0 : SIZE_MAX);
				if ( bInstalled ) {
					size_t sListed = 0;
					for ( auto & aRow : spJob->vCatalogs ) { sListed += aRow.bMember ? 1 : 0; }
					SetMessage( sListed ? (_DEC_WS_64D8CDED_The_file_is_listed_in_ + Plural( sListed, _DEC_WS_6074FDC6_installed_catalog_, _DEC_WS_73A6D223_installed_catalogs_ )) : _DEC_WS_49A42E72_No_installed_catalog_lists_this_file_, false );
				}
				else { SetMessage( spJob->vCatalogs.size() && spJob->vCatalogs[0].bMember ? _DEC_WS_FAC4CF43_The_catalog_lists_this_file_ : _DEC_WS_410DFBE9_The_catalog_does_not_list_this_file_, false ); }
			}
			UpdateInspector();
		}
		catch ( ... ) {}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Stops the running job and waits for the worker.
	 **/
	void CPeSignaturesPage::StopJob() {
		if ( m_spJob ) { m_spJob->abCancel = true; }
		if ( m_tThread.joinable() ) {
			try {
				m_tThread.join();
			}
			catch ( ... ) {}
		}
		m_spJob.reset();
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_JOB_TIMER ); }
	}

	/**
	 * Called after the verification settings change.
	 **/
	void CPeSignaturesPage::SettingsChanged() {
		const LRESULT lrPolicy = m_pwPolicy ? ::SendMessageW( m_pwPolicy->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
		const LRESULT lrRev = m_pwRevocation ? ::SendMessageW( m_pwRevocation->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
		CPeSignatures::MX_SETTINGS sNew = m_sSettings;
		if ( lrPolicy >= 0 && lrPolicy <= LRESULT( G::MX_P_INTEGRITY ) ) { sNew.ui32Policy = uint32_t( lrPolicy ); }
		if ( lrRev >= 0 && lrRev <= LRESULT( G::MX_RV_NONE ) ) { sNew.ui32Revocation = uint32_t( lrRev ); }
		if ( sNew.ui32Policy == m_sSettings.ui32Policy && sNew.ui32Revocation == m_sSettings.ui32Revocation ) { return; }
		const bool bVerifying = m_spJob && m_spJob->ui32Kind == MX_JK_VERIFY;
		if ( bVerifying ) { StopJob(); }
		m_sSettings = sNew;
		bool bHad = bVerifying;
		for ( auto & aSig : m_psSigs.Signatures() ) { bHad = bHad || aSig.rResults.ui8Status != G::MX_ST_NOT_CHECKED; }
		m_psSigs.ClearResults();
		if ( bHad ) { SetMessage( _DEC_WS_9A588211_The_verification_settings_changed__so_earlier_results_were_cleared_, false ); }
		ApplyFilter();
		UpdateInspector();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Sets the message shown in the list footer.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeSignaturesPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Shows the context menu.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeSignaturesPage::ShowMenu( INT _iX, INT _iY ) {
		const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
		const G::MX_SIGNATURE * psSig = SelectedSignature();
		const G::MX_CERT * pcCert = (m_ptsTabs && m_ptsTabs->Selected() == MX_IT_CHAIN) ? SelectedCertificate() : nullptr;
		if ( !pcCert && psSig && psSig->sSigner.sCert < m_psSigs.Certificates().size() ) { pcCert = &m_psSigs.Certificates()[psSig->sSigner.sCert]; }
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		const bool bTs = psSig && psSig->tTimestamp.ui8Type != G::MX_TS_NONE && psSig->tTimestamp.bTime;
		fItem( 1, _DEC_WS_B4A8423A_Copy__Publisher_Name, psSig && psSig->sSigner.sCert < m_psSigs.Certificates().size() );
		fItem( 2, _DEC_WS_57E6E4CE_Copy_Certificate__Subject, pcCert != nullptr );
		fItem( 3, _DEC_WS_1B42B4F7_Copy__Issuer, pcCert != nullptr );
		fItem( 4, _DEC_WS_166C0B9B_Copy_Se_rial, pcCert != nullptr );
		fItem( 5, _DEC_WS_FE6054DF_Copy__Fingerprint__SHA_256_, pcCert != nullptr );
		fItem( 6, _DEC_WS_D0FA62AE_Copy__Timestamp, bTs );
		fItem( 7, _DEC_WS_ED43A9A0_Copy_Recorded__Digest, psSig && psSig->vImageDigest.size() );
		fItem( 8, _DEC_WS_49A4A223_Copy__Calculated_Digest, psSig && psSig->rResults.bCalculated );
		fItem( 9, _DEC_WS_12146221_Copy_File__Offset, peEntry != nullptr );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 10, _DEC_WS_A27C53B9__Go_to_PE_Structure, m_psSigs.Present() );
		fItem( 11, _DEC_WS_CD8C4927_Open_in__Hex, peEntry != nullptr );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 12, _DEC_WS_EF43B8FB__Verify_Signature, psSig && !m_spJob );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 13, _DEC_WS_D1A94F16__Export_Certificate + Ellipsis(), pcCert != nullptr );
		fItem( 14, _DEC_WS_38E22D98_E_xtract_PKCS__7 + Ellipsis(), peEntry && peEntry->bParsed && peEntry->ui64Encoded );
		fItem( 15, _DEC_WS_989CC08B_Export_Verification__Report + Ellipsis(), m_psSigs.Signatures().size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptList ? m_ptList->Wnd() : Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fCopy = [&]( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
			if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
		};
		switch ( iCmd ) {
			case 1 : { if ( psSig ) { fCopy( Publisher( (*psSig) ), _DEC_WS_C4B8D94F_publisher_name ); } break; }
			case 2 : { if ( pcCert ) { fCopy( CSecureWString( pcCert->wsSubject ), _DEC_WS_DB1D0E99_certificate_subject ); } break; }
			case 3 : { if ( pcCert ) { fCopy( CSecureWString( pcCert->wsIssuer ), _DEC_WS_AD7A4F15_issuer ); } break; }
			case 4 : { if ( pcCert ) { fCopy( HexText( pcCert->vSerial ), _DEC_WS_17B42E20_serial_number ); } break; }
			case 5 : { if ( pcCert ) { fCopy( CSecureWString( CAsn1::Hex( pcCert->ui8Sha256, 32 ) ), _DEC_WS_2D28C62E_SHA_256_fingerprint ); } break; }
			case 6 : { if ( bTs ) { fCopy( CSecureWString( CAsn1::TimeText( psSig->tTimestamp.i64Time ) ), _DEC_WS_A5D6E63E_timestamp ); } break; }
			case 7 : { if ( psSig ) { fCopy( HexText( psSig->vImageDigest ), _DEC_WS_D7F2D168_recorded_digest ); } break; }
			case 8 : { if ( psSig && psSig->rResults.bCalculated ) { fCopy( HexText( psSig->rResults.vCalculated ), _DEC_WS_5C8D77F7_calculated_digest ); } break; }
			case 9 : { if ( peEntry ) { fCopy( CPeFormat::Hex( peEntry->ui64Offset, 8 ), _DEC_WS_FB3D4CAD_file_offset ); } break; }
			case 10 : { if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, m_psSigs.DirectoryEntryOffset(), 8 ); } break; }
			case 11 : { Command( BN_CLICKED, MX_CI_ENTRY_IN_HEX, nullptr ); break; }
			case 12 : { if ( psSig ) { StartVerify( { m_sSelSignature } ); } break; }
			case 13 : {
				if ( m_ptsTabs && m_ptsTabs->Selected() != MX_IT_CHAIN && psSig ) {
					m_bTimestampChain = false;
					m_sSelCert = 0;
				}
				ExportCertificate();
				break;
			}
			case 14 : { ExtractPkcs7(); break; }
			case 15 : { ExportReport(); break; }
			default : {}
		}
		return true;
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
	std::wstring CPeSignaturesPage::SaveFile( const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters, const std::vector<CSecureWString> &_vExtensions,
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
		if ( wsPath.find( L'.', sNameStart ) == std::wstring::npos && ui32Format < _vExtensions.size() ) { wsPath += _vExtensions[ui32Format]; }
		HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		std::vector<uint8_t> vData;
		try {
			vData = _fData( ui32Format );
		}
		catch ( ... ) { vData.clear(); }
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = vData.size() <= 0xFFFFFFFFULL && (vData.empty() || (::WriteFile( hFile, vData.data(), DWORD( vData.size() ), &dwWritten, NULL ) && dwWritten == vData.size()));
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		::SetCursor( hOld );
		if ( !bOk ) {
			SetMessage( _DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ), true );
			return std::wstring();
		}
		return wsPath;
	}

	/**
	 * Exports the selected certificate.
	 **/
	void CPeSignaturesPage::ExportCertificate() {
		const G::MX_CERT * pcCert = SelectedCertificate();
		if ( !pcCert ) {
			const G::MX_SIGNATURE * psSig = SelectedSignature();
			if ( psSig && psSig->sSigner.sCert < m_psSigs.Certificates().size() ) { pcCert = &m_psSigs.Certificates()[psSig->sSigner.sCert]; }
		}
		if ( !pcCert || pcCert->vDer.empty() ) { return; }
		const std::vector<uint8_t> vDer = pcCert->vDer;
		const std::wstring wsPath = SaveFile( { { _DEC_WS_CCDB7289_DER_certificate____cer_, _DEC_WS_E1AEE23E___cer }, { _DEC_WS_45F23E7B_PEM_certificate____pem_, _DEC_WS_72C6F2E2___pem } }, { _DEC_WS_8DB9FD9A__cer, _DEC_WS_1ED1ED46__pem },
			pcCert->wsSubjectName.size() ? pcCert->wsSubjectName : std::wstring( _DEC_WS_A700559D_Certificate ), [vDer]( uint32_t _ui32Format ) {
				if ( _ui32Format == 0 ) { return vDer; }
				CSecureWString swsPem = _DEC_WS_005371C3______BEGIN_CERTIFICATE_____;
				AppendCrLf( swsPem );
				swsPem += Base64( vDer );
				swsPem += _DEC_WS_DFD080CC______END_CERTIFICATE_____;
				AppendCrLf( swsPem );
				return Utf8( swsPem, false );
			} );
		if ( wsPath.size() ) { SetMessage( _DEC_WS_B2CF43CE_Exported_the_certificate_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Extracts the PKCS #7 object of the selected entry.
	 **/
	void CPeSignaturesPage::ExtractPkcs7() {
		if ( m_sSelEntry >= m_psSigs.Entries().size() ) { return; }
		const std::vector<uint8_t> vData = m_psSigs.Pkcs7( m_sSelEntry );
		if ( vData.empty() ) { return; }
		const std::wstring wsPath = SaveFile( { { _DEC_WS_8CD76C95_PKCS__7_signature____p7s_, _DEC_WS_0044F057___p7s }, { _DEC_WS_069B0002_PKCS__7_certificates____p7b_, _DEC_WS_6AF4D0A5___p7b }, { _DEC_WS_C2547134_All_files______, _DEC_WS_1A27DADE____ } },
			{ _DEC_WS_6C53EFF3__p7s, _DEC_WS_06E3CF01__p7b, _DEC_WS_34CF84EE__bin }, std::wstring( _DEC_WS_A7443592_Signature_ ) + CPeFormat::Dec( m_sSelEntry + 1 ), [vData]( uint32_t ) { return vData; } );
		if ( wsPath.size() ) { SetMessage( _DEC_WS_0E0BFA3E_Extracted_ + Grouped( vData.size() ) + _DEC_WS_AF79F6D0__bytes_of_PKCS__7__without_padding__to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Writes a verification report.
	 **/
	void CPeSignaturesPage::ExportReport() {
		const CSecureWString swsReport = ToText();
		const std::wstring wsPath = SaveFile( { { _DEC_WS_A5D94803_Text_report____txt_, _DEC_WS_EEC89EE2___txt } }, { _DEC_WS_82DF8146__txt }, std::wstring( _DEC_WS_32AD7683_Signature_Report ), [&swsReport]( uint32_t ) {
			return Utf8( swsReport, true );
		} );
		if ( wsPath.size() ) { SetMessage( _DEC_WS_B34088BB_Wrote_the_verification_report_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Builds the verification report.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeSignaturesPage::ReportText() const {
		CSecureWString swsRet;
		auto fLine = [&]( const CSecureWString &_swsLabel, const CSecureWString &_swsValue ) {
			swsRet += _DEC_WS_EF331695___ + _swsLabel + _DEC_WS_5F1EEC4E___ + (_swsValue.size() ? _swsValue : CPeFormat::Dash());
			AppendCrLf( swsRet );
		};
		if ( m_ppoPeObject ) {
			swsRet += _DEC_WS_DDCAE22F_File__ + CSecureWString( m_ppoPeObject->GetPath() );
			AppendCrLf( swsRet );
		}
		{
			const CSecureWString swsPolicies[3] = { _DEC_WS_CD1930DC_Authenticode__user_mode_, _DEC_WS_0719FA89_Kernel_mode_driver, _DEC_WS_A826A7D1_Cryptographic_integrity_only };
			const CSecureWString swsRevs[3] = { _DEC_WS_6347B949_Cache_only, _DEC_WS_999EBBDC_Online, _DEC_WS_BC8C69EF_Do_not_check };
			swsRet += _DEC_WS_CA9A3F3D_Policy__ + swsPolicies[std::min<uint32_t>( m_sSettings.ui32Policy, 2 )] + _DEC_WS_5FAB96FC___revocation__ + swsRevs[std::min<uint32_t>( m_sSettings.ui32Revocation, 2 )];
			AppendCrLf( swsRet );
		}
		for ( size_t S = 0; S < m_psSigs.Signatures().size(); ++S ) {
			const G::MX_SIGNATURE & sSig = m_psSigs.Signatures()[S];
			const G::MX_RESULTS & rRes = sSig.rResults;
			AppendCrLf( swsRet );
			swsRet += CSecureWString( sSig.wsPath ) + _DEC_WS_6886F483___entry_ + CPeFormat::Dec( sSig.sEntry + 1 ) + _DEC_WS_90B077E1__;
			AppendCrLf( swsRet );
			fLine( _DEC_WS_1E1957E5_Publisher, Publisher( sSig ) );
			if ( sSig.sSigner.sCert < m_psSigs.Certificates().size() ) { fLine( _DEC_WS_AAD64A23_Issuer, CSecureWString( m_psSigs.Certificates()[sSig.sSigner.sCert].wsIssuer ) ); }
			fLine( _DEC_WS_F90A46B2_Digest_algorithm, CSecureWString( CAsn1::OidName( sSig.sSigner.ui32DigestAlg ) ) );
			fLine( _DEC_WS_08168B24_Signature_algorithm, CSecureWString( CAsn1::OidName( sSig.sSigner.ui32SigAlg ) ) );
			fLine( _DEC_WS_5D504E18_Program, CSecureWString( sSig.sSigner.wsProgramName ) );
			fLine( _DEC_WS_5F37EFF6_Recorded_digest, CSecureWString( CAsn1::OidName( sSig.ui32ImageDigestAlg ) ) + _DEC_WS_E96CCF45__ + HexText( sSig.vImageDigest ) );
			if ( rRes.bCalculated ) { fLine( _DEC_WS_722E450D_Calculated_digest, HexText( rRes.vCalculated ) ); }
			fLine( _DEC_WS_2727649D_Timestamp, sSig.tTimestamp.ui8Type == G::MX_TS_NONE ? _DEC_WS_DFA2AFF1_None : (CSecureWString( G::TimestampTypeName( sSig.tTimestamp.ui8Type ) ) +
				(sSig.tTimestamp.bTime ? (_DEC_WS_43865999___ + CSecureWString( CAsn1::TimeText( sSig.tTimestamp.i64Time ) )) : CSecureWString())) );
			const std::vector<size_t> & vChain = (rRes.ui8Status != G::MX_ST_NOT_CHECKED && rRes.vChain.size()) ? rRes.vChain : sSig.vChain;
			for ( size_t I = 0; I < vChain.size(); ++I ) {
				const G::MX_CERT * pcCert = m_psSigs.ChainCert( rRes, vChain[I] );
				if ( !pcCert ) { continue; }
				fLine( _DEC_WS_95C0E3C5_Chain_ + CPeFormat::Dec( I + 1 ), CSecureWString( pcCert->wsSubject ) + _DEC_WS_0E1610B6___SHA_256_ + CSecureWString( CAsn1::Hex( pcCert->ui8Sha256, 32 ) ) + _DEC_WS_90B077E1__ );
			}
			fLine( _DEC_WS_7CAC602A_Status, CSecureWString( G::StatusName( rRes.ui8Status ) ) + (rRes.wsSummary.size() ? (_DEC_WS_5F1EEC4E___ + CSecureWString( rRes.wsSummary )) : CSecureWString()) );
			if ( rRes.ui8Status != G::MX_ST_NOT_CHECKED ) {
				for ( uint32_t C = 0; C < G::MX_CK_TOTAL; ++C ) { fLine( CSecureWString( G::CheckName( C ) ), CSecureWString( G::StateName( rRes.ui8States[C] ) ) + _DEC_WS_71B03B1B___ + CSecureWString( rRes.wsDetails[C] ) ); }
				fLine( _DEC_WS_2C5ABC07_Windows, CSecureWString( rRes.wsWindows ) );
			}
			for ( auto & aP : sSig.vProblems ) { fLine( _DEC_WS_185AF554_Problem, CSecureWString( aP ) ); }
		}
		const std::vector<G::MX_ISSUE> vIssues = m_psSigs.Issues();
		if ( vIssues.size() ) {
			AppendCrLf( swsRet );
			swsRet += _DEC_WS_DDD17AB5_Issues;
			AppendCrLf( swsRet );
			for ( auto & aIssue : vIssues ) {
				fLine( aIssue.ui8Kind == G::MX_IK_TRUST ? _DEC_WS_CBC7C3AA_Trust : _DEC_WS_EDF0B549_Structure, CSecureWString( aIssue.wsText ) );
			}
		}
		return swsRet;
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeSignaturesPage::ContentWidth() const {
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
	int CPeSignaturesPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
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
		std::vector<MX_PART> vParts;
		if ( !m_psSigs.Present() ) { vParts.push_back( { _DEC_WS_F9C277E5_Security_directory_, _DEC_WS_A90612C0_Empty + CPeFormat::Dot() + _DEC_WS_B21C24A2_No_embedded_signature, cColors.crText } ); }
		else {
			size_t sNested = 0;
			for ( auto & aSig : m_psSigs.Signatures() ) { sNested += aSig.sParent != SIZE_MAX ? 1 : 0; }
			bool bOverlap = false;
			if ( m_ppoPeObject ) {
				for ( auto & aSect : m_ppoPeObject->Sections() ) {
					if ( aSect.SizeOfRawData && m_psSigs.TableOffset() < uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData && m_psSigs.TableOffset() + m_psSigs.TableSize() > aSect.PointerToRawData ) { bOverlap = true; }
				}
			}
			COLORREF crOverall = cColors.crText;
			const CSecureWString swsOverall = OverallText( crOverall );
			vParts = {
				{ _DEC_WS_1E3FB601_Table_File_Offset_, CPeFormat::Hex( m_psSigs.TableOffset(), 8 ), cColors.crText },
				{ _DEC_WS_084BACE2_Table_Size_, Grouped( m_psSigs.TableSize() ) + _DEC_WS_C1D51046__bytes, cColors.crText },
				{ _DEC_WS_065B9AE5_Entries_, Grouped( m_psSigs.Entries().size() ), cColors.crText },
				{ _DEC_WS_BCA3C39D_Placement_, bOverlap ? _DEC_WS_37DA7DCF_File_only__overlapping_section_data : _DEC_WS_BF9C8DE1_File_only__not_mapped_, bOverlap ? cColors.crWarning : cColors.crText },
				{ _DEC_WS_23DAAD3B_Embedded_Signatures_, Grouped( m_psSigs.Signatures().size() ) + (sNested ? (_DEC_WS_E1E89EA7___ + Grouped( sNested ) + _DEC_WS_48F486BE__nested_) : CSecureWString()), cColors.crText },
				{ _DEC_WS_27909784_Timestamped_, Grouped( m_psSigs.TimestampedCount() ) + _DEC_WS_CA3410D6__of_ + Grouped( m_psSigs.Signatures().size() ), cColors.crText },
				{ _DEC_WS_30F85587_Verification_, swsOverall, crOverall },
			};
		}
		if ( m_spJob ) {
			vParts.insert( vParts.begin(), { m_spJob->ui32Kind == MX_JK_VERIFY ? _DEC_WS_7397D1C1_Verifying_ : _DEC_WS_76D9F0B5_Catalogs_, m_spJob->ui32Kind == MX_JK_VERIFY ?
				(CPeFormat::Dec( std::min( m_spJob->asProgress.load(), m_spJob->sTotal ) ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_spJob->sTotal )) : (_DEC_WS_1158BC55_Searching + Ellipsis()), cColors.crWarning } );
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
	int CPeSignaturesPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeSignaturesPage::ControlText( const CWidget * _pwControl ) {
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
	void CPeSignaturesPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_095750F7_Digital_Signatures;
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
		auto fCard = [&]( const LSW_RECT &_rCard ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rToolbarCard );
		fCard( m_rListCard );
		fCard( m_rInspectorCard );
		for ( auto & aLabel : m_vLabels ) {
			const LSW_RECT rLabel( aLabel.iX, fY( aLabel.iY ), aLabel.iX + aLabel.iW, fY( aLabel.iY ) + aLabel.iH );
			if ( rLabel.bottom < _rClient.top || rLabel.top > _rClient.bottom ) { continue; }
			if ( aLabel.bSwatch ) {
				FillRoundRect( _hDc, rLabel, Scale( 2 ), aLabel.crColor, aLabel.crColor, false );
				continue;
			}
			const COLORREF crText = aLabel.crColor == CLR_INVALID ? cColors.crSubtle : aLabel.crColor;
			Text( _hDc, aLabel.swsText.c_str(), rLabel, aLabel.fFont, crText, aLabel.bWrap ? (DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX) : uiLine );
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			const CSecureWString swsLeft = m_psSigs.Present() ? (Grouped( m_vFiltered.size() ) + _DEC_WS_CA3410D6__of_ + Plural( m_psSigs.Entries().size(), _DEC_WS_2B219D70_entry, _DEC_WS_2DF8B3C5_entries ) + _DEC_WS_7F71CE15__shown) :
				_DEC_WS_467DF6C4_No_embedded_signature__this_is_not_the_same_as_unsigned__see_Catalogs_;
			const CSecureWString swsRight = m_swsMessage.size() ? m_swsMessage : _DEC_WS_4B7CF396_Double_click_an_entry_to_select_it_in_Deus_Hex_Machina;
			const int iLeftW = TextWidth( _hDc, swsLeft.c_str(), MX_F_SMALL );
			Text( _hDc, swsLeft.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, uiLine );
			LSW_RECT rRight = rFoot;
			rRight.left = std::min<LONG>( rFoot.right, rFoot.left + iLeftW + Scale( 16 ) );
			Text( _hDc, swsRight.c_str(), rRight, MX_F_SMALL, m_swsMessage.empty() ? cColors.crSubtle : (m_bMessageError ? cColors.crWarning : cColors.crGood), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		{
			const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
			const int iTop = fY( m_iInspectorHeadY );
			const CSecureWString swsHead = peEntry ? (_DEC_WS_BEEE9AD2_Entry_ + CPeFormat::Dec( m_sSelEntry + 1 ) + CPeFormat::Dot() + CSecureWString( G::TypeName( peEntry->ui16Type ) ) + CPeFormat::Dot() +
				Plural( peEntry->vSignatures.size(), _DEC_WS_AE880141_signature, _DEC_WS_1A7B360C_signatures )) : (m_psSigs.Present() ? _DEC_WS_E2AC92F1_No_entry_selected : _DEC_WS_B21C24A2_No_embedded_signature);
			RECT rButton = {};
			if ( m_pwHeadButtons[0] && m_pwHeadButtons[0]->Wnd() ) { ::GetWindowRect( m_pwHeadButtons[0]->Wnd(), &rButton ); }
			POINT ptButton = { rButton.left, rButton.top };
			::ScreenToClient( Wnd(), &ptButton );
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, std::max<LONG>( m_rInspectorCard.left + iPad, ptButton.x - Scale( 12 ) ), iTop + iButtonH );
			Text( _hDc, swsHead.c_str(), rHead, peEntry ? MX_F_BOLD : MX_F_NORMAL, peEntry ? cColors.crText : cColors.crSubtle, uiLine );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeSignaturesPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeSignaturesPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			auto fRefresh = [&]() {
				UpdateInspector();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			auto fHex = [&]( uint64_t _ui64Offset, uint64_t _ui64Size ) {
				if ( m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) ); }
			};
			const G::MX_ENTRY * peEntry = m_sSelEntry < m_psSigs.Entries().size() ? &m_psSigs.Entries()[m_sSelEntry] : nullptr;
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsFilter = Folded( ControlText( m_pwFilter ) );
						ApplyFilter();
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STATUS : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Status = fSel( m_pwStatus, MX_SF_INTEGRITY, MX_SF_ALL );
						ApplyFilter();
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SIGNATURE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Sel = fSel( m_pwSignature, 0xFFFF, 0 );
						if ( ui32Sel < m_vComboSigs.size() ) {
							m_sSelSignature = m_vComboSigs[ui32Sel];
							m_sSelCert = 0;
						}
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_CHAIN_KIND : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_bTimestampChain = fSel( m_pwChainKind, 1, 0 ) == 1;
						m_sSelCert = 0;
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_POLICY : {}
				case MX_CI_REVOCATION : {
					if ( _wCtrlCode == CBN_SELCHANGE ) { SettingsChanged(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32RawScope = fSel( m_pwScope, MX_RS_PAYLOAD, MX_RS_ALL );
						fRefresh();
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
			if ( _wCtrlCode != BN_CLICKED ) { return LSW_H_CONTINUE; }
			switch ( _wId ) {
				case MX_CI_TABLE_IN_HEX : {
					if ( m_psSigs.Present() && m_ppoPeObject && m_psSigs.TableOffset() < m_ppoPeObject->FileSize() ) {
						fHex( m_psSigs.TableOffset(), std::min<uint64_t>( m_psSigs.TableSize(), m_ppoPeObject->FileSize() - m_psSigs.TableOffset() ) );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_VERIFY_ALL : {}
				case MX_CI_VERIFY_ALL_2 : {
					std::vector<size_t> vAll;
					for ( size_t I = 0; I < m_psSigs.Signatures().size(); ++I ) { vAll.push_back( I ); }
					StartVerify( vAll );
					return LSW_H_HANDLED;
				}
				case MX_CI_VERIFY_SELECTED : {}
				case MX_CI_VERIFY_SELECTED_2 : {
					if ( m_sSelSignature < m_psSigs.Signatures().size() ) { StartVerify( { m_sSelSignature } ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_CLEAR_RESULTS : {
					m_psSigs.ClearResults();
					SetMessage( _DEC_WS_938AE51C_Verification_results_were_cleared_, false );
					ApplyFilter();
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_ENTRY_IN_HEX : {
					if ( peEntry && m_ppoPeObject && peEntry->ui64Offset < m_ppoPeObject->FileSize() ) {
						const uint64_t ui64Aligned = (uint64_t( peEntry->ui32Length ) + 7) & ~7ULL;
						fHex( peEntry->ui64Offset, std::min<uint64_t>( std::max<uint64_t>( ui64Aligned, 8 ), m_ppoPeObject->FileSize() - peEntry->ui64Offset ) );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EXTRACT : {
					ExtractPkcs7();
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT_CERT : {
					ExportCertificate();
					return LSW_H_HANDLED;
				}
				case MX_CI_VIEW_TS_CHAIN : {
					m_bTimestampChain = true;
					m_sSelCert = 0;
					if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_CHAIN, false ); }
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_REGION_IN_HEX : {
					if ( m_sSelRegion < m_psSigs.Regions().size() ) { fHex( m_psSigs.Regions()[m_sSelRegion].ui64Offset, m_psSigs.Regions()[m_sSelRegion].ui64Size ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SEARCH_CATALOGS : {
					StartCatalogSearch();
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_CATALOG : {
					OpenCatalog();
					fRefresh();
					return LSW_H_HANDLED;
				}
				case MX_CI_BYTES_IN_HEX : {
					if ( peEntry && peEntry->bParsed && peEntry->aTree.Valid( m_ui32SelNode ) ) { fHex( peEntry->aTree.FileOffset( m_ui32SelNode ), peEntry->aTree.EncodedSize( m_ui32SelNode ) ); }
					else if ( m_ui64SelByte != UINT64_MAX ) { fHex( m_ui64SelByte, 1 ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_NODE_IN_HEX : {
					if ( peEntry && peEntry->bParsed && peEntry->aTree.Valid( m_ui32SelNode ) ) { fHex( peEntry->aTree.FileOffset( m_ui32SelNode ), peEntry->aTree.EncodedSize( m_ui32SelNode ) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_ISSUE_IN_HEX : {
					if ( m_sSelIssue < m_vIssues.size() && m_vIssues[m_sSelIssue].bOffset ) { fHex( m_vIssues[m_sSelIssue].ui64Offset, 8 ); }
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
	CWidget::LSW_HANDLED CPeSignaturesPage::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_JOB_TIMER ) { return LSW_H_CONTINUE; }
		try {
			FinishJob();
			if ( m_spJob ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSignaturesPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSignaturesPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
