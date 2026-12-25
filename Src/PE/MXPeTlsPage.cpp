#include "MXPeTlsPage.h"
#include "MXPeFormat.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Symbols/MXSymbolManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		typedef CPeTls													T;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													CheckMark() { return CSecureWString( 1, wchar_t( 0x2713 ) ); }

		CSecureWString													CrossMark() { return CSecureWString( 1, wchar_t( 0x2715 ) ); }

		CSecureWString													CautionMark() { return CSecureWString( 1, wchar_t( 0x26A0 ) ); }

		CSecureWString													EnDash() { return CSecureWString( 1, wchar_t( 0x2013 ) ); }

		CSecureWString													BytesShort( uint64_t _ui64Bytes ) {
			CSecureWString swsNum = CPeFormat::Dec( _ui64Bytes );
			for ( size_t I = swsNum.size(); I > 3; I -= 3 ) { swsNum.insert( swsNum.begin() + (I - 3), L',' ); }
			return swsNum + _DEC_WS_4C8F16E1__B;
		}

	}

	// == CPeTlsDiagram.
	/**
	 * Sets what is drawn.
	 *
	 * \param _ui32Mode The mode (MX_MODE).
	 * \param _dData The data.
	 **/
	void CPeTlsDiagram::SetData( uint32_t _ui32Mode, const MX_DATA &_dData ) {
		m_ui32Mode = _ui32Mode;
		m_dData = _dData;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the color of a kind of byte.
	 *
	 * \param _ui8Kind The kind (MX_BYTE_KIND).
	 * \return Returns the color.
	 **/
	COLORREF CPeTlsDiagram::KindColor( uint8_t _ui8Kind ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui8Kind ) {
			case MX_BK_FIELD : { return cColors.crAccent; }
			case MX_BK_POINTER : { return RGB( 0x8E, 0x6C, 0xD9 ); }
			case MX_BK_TERMINATOR : { return cColors.crDisabled; }
			case MX_BK_SYNTHESIZED : { return RGB( 0x5F, 0xB0, 0x6A ); }
			default : { return RGB( 0x3F, 0x7C, 0xA8 ); }
		}
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context, or NULL to measure only.
	 * \param _iWidth The width.
	 * \return Returns the height of the content.
	 **/
	int CPeTlsDiagram::Render( HDC _hDc, int _iWidth ) const {
		const MX_COLORS & cColors = Colors();
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const int iTitleH = FontHeight( MX_F_HEADING );
		const int iMonoH = FontHeight( MX_F_MONO );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( _hDc ) { Text( _hDc, _swsText.c_str(), _rRect, _fFont, _crColor, _uiFormat ); }
		};
		auto fLegend = [&]( int _iY, const std::vector<std::pair<COLORREF, CSecureWString>> &_vItems ) {
			int iX = 0, iY = _iY;
			const int iDot = Scale( 8 );
			for ( auto & aItem : _vItems ) {
				const int iTextW = _hDc ? TextWidth( _hDc, aItem.second.c_str(), MX_F_SMALL ) : Scale( 140 );
				const int iItemW = iDot + Scale( 6 ) + iTextW;
				if ( iX && iX + iItemW > _iWidth ) {
					iX = 0;
					iY += iSmallH + Scale( 6 );
				}
				if ( _hDc ) {
					const int iDotY = iY + (iSmallH - iDot) / 2;
					FillRoundRect( _hDc, LSW_RECT( iX, iDotY, iX + iDot, iDotY + iDot ), iDot / 2, aItem.first, aItem.first, false );
					fText( aItem.second, LSW_RECT( iX + iDot + Scale( 6 ), iY, iX + iItemW, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				}
				iX += iItemW + Scale( 16 );
			}
			return iY + iSmallH;
		};
		if ( !m_dData.bValid ) {
			const int iH = iSmallH * 2 + Scale( 8 );
			fText( m_dData.swsMessage, LSW_RECT( 0, 0, _iWidth, iH ), MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return iH;
		}
		if ( m_ui32Mode == MX_M_BLOCK ) {
			int iY = 0;
			fText( _DEC_WS_1E48E965_Initial_per_thread_TLS_block, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
			iY += iBoldH + Scale( 12 );
			const uint64_t ui64Init = m_dData.ui64Initialized;
			const uint64_t ui64Zero = m_dData.ui64ZeroFill;
			const uint64_t ui64Total = ui64Init > ~0ULL - ui64Zero ? ~0ULL : ui64Init + ui64Zero;
			const int iBoxH = iBoldH + iTitleH + iSmallH + Scale( 34 );
			const int iGap = Scale( 2 );
			int iSplit = _iWidth;
			if ( !ui64Init ) { iSplit = 0; }
			else if ( ui64Zero ) {
				const double dFrac = double( ui64Init ) / double( ui64Total );
				iSplit = std::clamp( int( double( _iWidth ) * dFrac ), int( double( _iWidth ) * 0.28 ), int( double( _iWidth ) * 0.72 ) );
			}
			auto fBox = [&]( int _iLeft, int _iRight, COLORREF _crKind, const CSecureWString &_swsTitle, uint64_t _ui64Size, uint64_t _ui64Start, const CSecureWString &_swsExtra ) {
				if ( !_hDc || _iRight - _iLeft < Scale( 8 ) ) { return; }
				LSW_RECT rBox( _iLeft, iY, _iRight, iY + iBoxH );
				FillRoundRect( _hDc, rBox, Scale( 6 ), Blend( cColors.crBack, _crKind, 0.20 ), Blend( cColors.crBack, _crKind, 0.32 ), true );
				const int iX = _iLeft + Scale( 12 );
				int iTy = iY + Scale( 10 );
				fText( _swsTitle, LSW_RECT( iX, iTy, _iRight - Scale( 8 ), iTy + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
				iTy += iBoldH + Scale( 8 );
				fText( BytesShort( _ui64Size ), LSW_RECT( iX, iTy, _iRight - Scale( 8 ), iTy + iTitleH ), MX_F_HEADING, cColors.crText, uiLine );
				iTy += iTitleH + Scale( 8 );
				CSecureWString swsRange = _ui64Size ? (_DEC_WS_A05B2EC7_Offset_ + CPeFormat::Hex( _ui64Start, 2 ) + EnDash() + CPeFormat::Hex( _ui64Start + _ui64Size - 1, 2 )) : _DEC_WS_DFA2AFF1_None;
				if ( _swsExtra.size() ) { swsRange += CPeFormat::Dot() + _swsExtra; }
				fText( swsRange, LSW_RECT( iX, iTy, _iRight - Scale( 8 ), iTy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			};
			const COLORREF crInit = KindColor( MX_BK_DATA );
			const COLORREF crZero = KindColor( MX_BK_SYNTHESIZED );
			if ( !ui64Total ) {
				if ( _hDc ) { FillRoundRect( _hDc, LSW_RECT( 0, iY, _iWidth, iY + iBoxH ), Scale( 6 ), cColors.crPanel, cColors.crBorder, true ); }
				fText( _DEC_WS_AB4E589F_Empty__no_initialized_data_and_no_zero_fill___Each_thread___s_block_has_no_bytes_, LSW_RECT( Scale( 12 ), iY, _iWidth - Scale( 12 ), iY + iBoxH ), MX_F_NORMAL, cColors.crSubtle, uiLine );
			}
			else {
				CSecureWString swsFile;
				if ( ui64Init && m_dData.ui64FileBacked < ui64Init ) { swsFile = CPeFormat::Dec( m_dData.ui64FileBacked ) + _DEC_WS_1EB0BFD6__B_file_backed; }
				if ( ui64Init ) { fBox( 0, ui64Zero ? iSplit - iGap / 2 : _iWidth, crInit, _DEC_WS_CD82E4D1_Initialized_data, ui64Init, 0, swsFile ); }
				if ( ui64Zero ) { fBox( ui64Init ? iSplit + iGap / 2 : 0, _iWidth, crZero, _DEC_WS_0EED73B8_Zero_fill, ui64Zero, ui64Init, _DEC_WS_1010C907_no_file_storage ); }
			}
			iY += iBoxH + Scale( 8 );
			fText( _DEC_WS_7212180A_0x00, LSW_RECT( 0, iY, _iWidth / 2, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			fText( CPeFormat::Hex( ui64Total, 2 ) + _DEC_WS_E96CCF45__ + CPeFormat::Dash() + _DEC_WS_7A4BC13C__exclusive_end, LSW_RECT( _iWidth / 2, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			iY += iSmallH + Scale( 14 );
			if ( _hDc ) {
				LSW_RECT rLine( 0, iY, _iWidth, iY + 1 );
				::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			}
			iY += Scale( 14 );
			const std::pair<CSecureWString, CSecureWString> pRows[2] = {
				{ _DEC_WS_C7C8EEE8_Logical_size_per_thread, CPeFormat::Dec( ui64Total ) + (ui64Total == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes) },
				{ _DEC_WS_FD765650_Requested_alignment, m_dData.swsAlignment },
			};
			for ( auto & aRow : pRows ) {
				fText( aRow.first, LSW_RECT( 0, iY, _iWidth / 2, iY + iBoldH ), MX_F_NORMAL, cColors.crSubtle, uiLine );
				fText( aRow.second, LSW_RECT( _iWidth / 2, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
				iY += iBoldH + Scale( 10 );
			}
			return iY - Scale( 10 );
		}

		const uint32_t ui32Format = m_dData.ui32Format;
		const int iLabelW = _hDc ? TextWidth( _hDc, _DEC_WS_6528D9E9_0x00000000.c_str(), MX_F_MONO ) + Scale( 12 ) : Scale( 90 );
		int iY = 0;
		bool bSeen[MX_BK_SYNTHESIZED+1] = {};
		for ( size_t R = 0; R < m_dData.vRegions.size(); ++R ) {
			const MX_REGION & rReg = m_dData.vRegions[R];
			if ( R ) { iY += Scale( 16 ); }
			fText( rReg.swsTitle, LSW_RECT( 0, iY, _iWidth, iY + iBoldH ), MX_F_BOLD, cColors.crText, uiLine );
			if ( _hDc && rReg.swsNote.size() ) {
				const int iTitleW = TextWidth( _hDc, rReg.swsTitle.c_str(), MX_F_BOLD );
				fText( rReg.swsNote, LSW_RECT( iTitleW + Scale( 10 ), iY, _iWidth, iY + iBoldH ), MX_F_SMALL, cColors.crSubtle, uiLine );
			}
			iY += iBoldH + Scale( 8 );
			auto fKind = [&]( size_t _sIdx ) { return _sIdx < rReg.vKinds.size() ? std::min<uint8_t>( rReg.vKinds[_sIdx], MX_BK_SYNTHESIZED ) : uint8_t( MX_BK_DATA ); };
			auto fRowLabel = [&]( size_t _sRow ) -> CSecureWString {
				if ( rReg.bRelative ) { return _DEC_WS_7EBE16CD__ + CPeFormat::Hex( rReg.ui64Base + _sRow, 4 ); }
				return CPeFormat::Hex( rReg.ui64Base + _sRow, 8 );
			};
			if ( ui32Format == MX_FM_HEX_ASCII ) {
				const int iChip = std::max( Scale( 20 ), iMonoH + Scale( 4 ) );
				const int iStep = iChip + Scale( 2 );
				const int iAsciiW = _hDc ? TextWidth( _hDc, _DEC_WS_A2006B64_0000000000000000.c_str(), MX_F_MONO ) + Scale( 16 ) : Scale( 140 );
				uint32_t ui32PerRow = 16;
				bool bAscii = true;
				if ( iLabelW + iStep * 16 + Scale( 6 ) + iAsciiW > _iWidth ) {
					if ( iLabelW + iStep * 16 + Scale( 6 ) <= _iWidth ) { bAscii = false; }
					else {
						ui32PerRow = 8;
						bAscii = iLabelW + iStep * 8 + Scale( 6 ) + iAsciiW / 2 <= _iWidth;
					}
				}
				for ( size_t sRow = 0; sRow < rReg.vBytes.size(); sRow += ui32PerRow ) {
					CSecureWString swsAscii;
					fText( fRowLabel( sRow ), LSW_RECT( 0, iY, iLabelW, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
					for ( uint32_t I = 0; I < ui32PerRow; ++I ) {
						const size_t sIdx = sRow + I;
						if ( sIdx >= rReg.vBytes.size() ) { break; }
						const uint8_t ui8Kind = fKind( sIdx );
						bSeen[ui8Kind] = true;
						const uint8_t ui8B = rReg.vBytes[sIdx];
						swsAscii.push_back( (ui8B >= 0x20 && ui8B < 0x7F) ? wchar_t( ui8B ) : L'.' );
						if ( !_hDc ) { continue; }
						const COLORREF crKind = KindColor( ui8Kind );
						const int iX = iLabelW + int( I ) * iStep + (I >= ui32PerRow / 2 ? Scale( 6 ) : 0);
						LSW_RECT rChip( iX, iY, iX + iChip, iY + iChip );
						const bool bStrong = ui8Kind != MX_BK_DATA;
						FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crKind, bStrong ? 0.24 : 0.10 ), Blend( cColors.crBack, crKind, bStrong ? 0.5 : 0.25 ), true );
						fText( CSecureWString( CPeFormat::Hex( ui8B, 2 ).substr( 2 ) ), rChip, MX_F_MONO, ui8Kind == MX_BK_SYNTHESIZED ? cColors.crSubtle : cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					}
					if ( bAscii ) {
						const int iAx = iLabelW + int( ui32PerRow ) * iStep + Scale( 14 );
						fText( swsAscii, LSW_RECT( iAx, iY, _iWidth, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					}
					iY += iStep;
				}
			}
			else {
				const uint32_t ui32Unit = ui32Format == MX_FM_QWORDS ? 8 : 4;
				const int iCellW = (_hDc ? TextWidth( _hDc, (ui32Unit == 8 ? _DEC_WS_A2006B64_0000000000000000 : _DEC_WS_C0088D03_00000000).c_str(), MX_F_MONO ) : Scale( ui32Unit == 8 ? 130 : 66 )) + Scale( 14 );
				const int iCellH = std::max( Scale( 20 ), iMonoH + Scale( 4 ) );
				const int iStep = iCellW + Scale( 4 );
				uint32_t ui32PerRow = 16 / ui32Unit;
				while ( ui32PerRow > 1 && iLabelW + iStep * int( ui32PerRow ) > _iWidth ) { ui32PerRow /= 2; }
				const size_t sRowBytes = size_t( ui32PerRow ) * ui32Unit;
				for ( size_t sRow = 0; sRow < rReg.vBytes.size(); sRow += sRowBytes ) {
					fText( fRowLabel( sRow ), LSW_RECT( 0, iY, iLabelW, iY + iCellH ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
					for ( uint32_t I = 0; I < ui32PerRow; ++I ) {
						const size_t sStart = sRow + size_t( I ) * ui32Unit;
						if ( sStart >= rReg.vBytes.size() ) { break; }
						const size_t sHave = std::min<size_t>( ui32Unit, rReg.vBytes.size() - sStart );
						uint64_t ui64V = 0;
						for ( size_t J = sHave; J-- > 0; ) { ui64V = (ui64V << 8) | rReg.vBytes[sStart+J]; }
						const uint8_t ui8Kind = fKind( sStart );
						bSeen[ui8Kind] = true;
						if ( !_hDc ) { continue; }
						const COLORREF crKind = KindColor( ui8Kind );
						const int iX = iLabelW + int( I ) * iStep;
						LSW_RECT rCell( iX, iY, iX + iCellW, iY + iCellH );
						const bool bStrong = ui8Kind != MX_BK_DATA;
						FillRoundRect( _hDc, rCell, Scale( 3 ), Blend( cColors.crBack, crKind, bStrong ? 0.24 : 0.10 ), Blend( cColors.crBack, crKind, bStrong ? 0.5 : 0.25 ), true );
						CSecureWString swsCell = CPeFormat::Hex( ui64V, uint32_t( sHave * 2 ) ).substr( 2 );
						fText( swsCell, rCell, MX_F_MONO, ui8Kind == MX_BK_SYNTHESIZED ? cColors.crSubtle : cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
					}
					iY += iCellH + Scale( 2 );
				}
			}
			if ( rReg.vBytes.empty() ) {
				fText( _DEC_WS_F55472A5_No_bytes_, LSW_RECT( 0, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iY += iSmallH + Scale( 4 );
			}
			if ( rReg.ui64Hidden ) {
				fText( Ellipsis() + _DEC_WS_E96CCF45__ + CPeFormat::Dec( rReg.ui64Hidden ) + _DEC_WS_3F7B890B__more_bytes_are_not_shown__open_them_in_Deus_Hex_Machina_, LSW_RECT( 0, iY, _iWidth, iY + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iY += iSmallH + Scale( 4 );
			}
		}
		iY += Scale( 8 );
		const CSecureWString swsKinds[MX_BK_SYNTHESIZED+1] = { _DEC_WS_AE334F3D_File_bytes, _DEC_WS_7FC0B9CF_Selected_field, _DEC_WS_FDB95134_Pointer, _DEC_WS_C9AD8AD1_Null_terminator, _DEC_WS_F29640CA_Zero_fill__synthesized__no_file_offset_ };
		std::vector<std::pair<COLORREF, CSecureWString>> vLegend;
		for ( uint8_t I = 0; I <= MX_BK_SYNTHESIZED; ++I ) {
			if ( bSeen[I] ) { vLegend.push_back( { KindColor( I ), swsKinds[I] } ); }
		}
		return vLegend.size() > 1 || (vLegend.size() == 1 && !bSeen[MX_BK_DATA]) ? fLegend( iY, vLegend ) : iY - Scale( 8 );
	}

	// == CPeTlsPage.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeTlsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSelField = T::MX_F_CALLBACKS;
		m_sSelCallback = m_sSelReloc = m_sSelReference = SIZE_MAX;
		m_vReferences.clear();
		m_bReferencesValid = false;
		m_vSummary.clear();
		m_vAllocation.clear();
		m_swsMessage.clear();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptList && !CreateChildren() ) { return false; }
			m_tTls.Load( (*m_ppoPeObject) );
			BuildSummary();
			if ( m_tTls.Callbacks().size() ) { m_sSelCallback = 0; }
			FillList();
			FillCallbacks();
			FillRelocations();
			FillReferences();
			UpdateInspector();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Called when symbols are loaded or released for any image.
	 *
	 * \param _wsImagePath The image.
	 **/
	void CPeTlsPage::SymbolsChanged( const std::wstring &_wsImagePath ) {
		if ( !m_ppoPeObject || !m_tTls.Present() || CSymbolManager::Key( _wsImagePath ) != CSymbolManager::Key( m_ppoPeObject->GetPath() ) ) { return; }
		try {
			m_tTls.ResolveSymbols();
			FillCallbacks();
			UpdateInspector();
		}
		catch ( ... ) {}
		Layout();
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selected field.
	 **/
	CSecureWString CPeTlsPage::StatusText() const {
		if ( !m_tTls.Present() || m_sSelField >= m_tTls.Fields().size() ) { return CSecureWString(); }
		const T::MX_FIELD & fField = m_tTls.Fields()[m_sSelField];
		CSecureWString swsRet = CSecureWString( fField.wsName ) + CPeFormat::Dot() + _DEC_WS_7EBE16CD__ + CPeFormat::Hex( fField.ui32Offset, 2 );
		const std::vector<CSecureWString> vCells = FieldCells( m_sSelField );
		if ( vCells.size() > 2 ) { swsRet += CPeFormat::Dot() + vCells[2]; }
		swsRet += CPeFormat::Dot() + CPeFormat::Dec( m_tTls.CallbackCount() ) + (m_tTls.CallbackCount() == 1 ? _DEC_WS_78233D42__callback : _DEC_WS_83A4CC8A__callbacks);
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary, the fields, and the callbacks.
	 **/
	CSecureWString CPeTlsPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_2309D46F_Thread_Local_Storage__TLS_ + CPeFormat::Dot() + (m_tTls.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32);
		AppendCrLf( swsRet );
		if ( !m_tTls.Present() ) {
			swsRet += _DEC_WS_B5141ABB_No_TLS_directory_;
			AppendCrLf( swsRet );
			return swsRet;
		}
		for ( auto & aPart : m_vSummary ) {
			swsRet += aPart.first + _DEC_WS_E96CCF45__ + aPart.second;
			AppendCrLf( swsRet );
		}
		for ( auto & aPart : m_vAllocation ) {
			swsRet += aPart.first + _DEC_WS_E96CCF45__ + aPart.second;
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		const CSecureWString swsTitles[6] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_D902CC4C_Field_Name, _DEC_WS_DCB67730_Value, _DEC_WS_57F28B54_Size, _DEC_WS_2CECF817_Type, _DEC_WS_EB78CFF1_Description };
		for ( size_t I = 0; I < 6; ++I ) {
			if ( I ) { swsRet.push_back( L'\t' ); }
			swsRet += swsTitles[I];
		}
		AppendCrLf( swsRet );
		for ( size_t I = 0; I < m_tTls.Fields().size(); ++I ) {
			const std::vector<CSecureWString> vCells = FieldCells( I );
			for ( size_t J = 0; J < vCells.size(); ++J ) {
				if ( J ) { swsRet.push_back( L'\t' ); }
				swsRet += vCells[J];
			}
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		const CSecureWString swsCb[6] = { _DEC_WS_70659EFF__, _DEC_WS_C6240B8C_Pointer_slot, _DEC_WS_FA28233B_Callback_address, _DEC_WS_E2CE4373_Section, _DEC_WS_EB6433CF_Symbol, _DEC_WS_7CAC602A_Status };
		for ( size_t I = 0; I < 6; ++I ) {
			if ( I ) { swsRet.push_back( L'\t' ); }
			swsRet += swsCb[I];
		}
		AppendCrLf( swsRet );
		for ( size_t I = 0; I < m_tTls.Callbacks().size(); ++I ) {
			const std::vector<CSecureWString> vCells = CallbackCells( I );
			for ( size_t J = 0; J < vCells.size(); ++J ) {
				if ( J ) { swsRet.push_back( L'\t' ); }
				swsRet += vCells[J];
			}
			AppendCrLf( swsRet );
		}
		return swsRet;
	}

	/**
	 * Builds the summary and allocation lines.
	 **/
	void CPeTlsPage::BuildSummary() {
		m_vSummary.clear();
		m_vAllocation.clear();
		if ( !m_tTls.Present() ) { return; }
		uint64_t ui64Off = 0;
		const bool bFile = m_tTls.DirectoryOffset( ui64Off );
		m_vSummary.push_back( { _DEC_WS_C72EEBE5_Directory_RVA_, CPeFormat::Hex( m_tTls.DirectoryRva(), 8 ) } );
		m_vSummary.push_back( { _DEC_WS_6B1E3642_File_Offset_, bFile ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash() } );
		m_vSummary.push_back( { _DEC_WS_4C3D8F0D_Dir__Size_, CPeFormat::Dec( m_tTls.DirectorySize() ) + _DEC_WS_5259A5D4__B__ + CPeFormat::Hex( m_tTls.DirectorySize(), 1 ) + _DEC_WS_90B077E1__ } );
		m_vSummary.push_back( { _DEC_WS_DDE0D8FA_Section_, SectionText( m_tTls.DirectorySection() ) } );
		uint64_t ui64Align = 0;
		const bool bAlign = m_tTls.Alignment( ui64Align );
		m_vAllocation.push_back( { _DEC_WS_D07253AD_Initialized_, BytesShort( m_tTls.TemplateSize() ) } );
		m_vAllocation.push_back( { _DEC_WS_D1BAE0F2_Zero_fill_, BytesShort( m_tTls.ZeroFill() ) } );
		m_vAllocation.push_back( { _DEC_WS_C9063F55_Initial_TLS_block_, BytesShort( m_tTls.BlockSize() ) + _DEC_WS_247B7B2B__thread } );
		m_vAllocation.push_back( { _DEC_WS_39A2E62E_Alignment_, !bAlign ? _DEC_WS_3424431C_Invalid : (ui64Align ? BytesShort( ui64Align ) : _DEC_WS_2CE33943_Default) } );
		m_vAllocation.push_back( { _DEC_WS_582CAD50_Callbacks_, CPeFormat::Dec( m_tTls.CallbackCount() ) } );
		const T::MX_TARGET & tIndex = m_tTls.IndexTarget();
		CSecureWString swsIndex;
		if ( !tIndex.bValid ) { swsIndex = _DEC_WS_3424431C_Invalid; }
		else if ( tIndex.bFile ) { swsIndex = _DEC_WS_F12099DE_On_disk; }
		else { swsIndex = _DEC_WS_1308F9B3_Uninitialized_data; }
		m_vAllocation.push_back( { _DEC_WS_642570F8_Index_, swsIndex } );
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeTlsPage::CreateChildren() {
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

		m_pwDirectoryInHex = fButton( MX_CI_DIRECTORY_IN_HEX, _DEC_WS_385FA715_Directory_in_Hex );
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwToolButtons[0] = fButton( MX_CI_TEMPLATE_IN_HEX, _DEC_WS_B9D9B419_Template_in_Hex );
		m_pwToolButtons[1] = fButton( MX_CI_INDEX_IN_HEX, _DEC_WS_3B5BA77C_Index_in_Hex );
		if ( !m_pwDirectoryInHex || !m_pwAddresses || !m_pwToolButtons[0] || !m_pwToolButtons[1] ) { return false; }
		fItems( m_pwAddresses, { _DEC_WS_6CA0D601_Preferred_VA, _DEC_WS_7D43A818_RVA, _DEC_WS_7A0DC64C_File_Offset }, m_ui32AddressMode );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		m_ptList->SetSortable( false );
		m_ptList->SetMultiSelect( true );
		m_ptList->SetEmptyText( _DEC_WS_69F0A08B_No_fields_ );
		m_ptList->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelField = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptList->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelField = size_t( _ui32Id );
			if ( CanFollow( m_sSelField ) ) {
				FollowAddress();
				return;
			}
			uint64_t ui64Off = 0;
			if ( m_fOnAction && FieldFileOffset( m_sSelField, ui64Off ) ) { m_fOnAction( MX_A_RANGE_IN_HEX, ui64Off, m_tTls.Fields()[m_sSelField].ui32Size ); }
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ListMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 6 );
			const CSecureWString swsTitles[6] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_D902CC4C_Field_Name, _DEC_WS_DCB67730_Value, _DEC_WS_57F28B54_Size, _DEC_WS_2CECF817_Type, _DEC_WS_EB78CFF1_Description };
			const int iWidths[6] = { 64, 200, 180, 50, 70, 240 };
			for ( size_t I = 0; I < 6; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[0].bMono = vColumns[2].bMono = true;
			vColumns[5].bStretch = true;
			m_ptList->SetColumns( vColumns );
		}

		m_pwButtons[0] = fButton( MX_CI_FIELD_IN_HEX, _DEC_WS_0881D48F_Field_in_Hex );
		m_pwButtons[1] = fButton( MX_CI_FOLLOW_ADDRESS, _DEC_WS_2412F549_Follow_Address );
		if ( !m_pwButtons[0] || !m_pwButtons[1] ) { return false; }

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_4B8B3121_Callbacks, _DEC_WS_473D4CDE_Template___Layout, _DEC_WS_25849A72_TLS_Index, _DEC_WS_8D744429_Relocations, _DEC_WS_95B1DF7F_Field_Details, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetSelected( MX_IT_CALLBACKS, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_pwShowTerminator = fNative( LSW_LT_CHECK, MX_CI_SHOW_TERMINATOR, BS_AUTOCHECKBOX, 0 );
		m_pwArrayInHex = fButton( MX_CI_ARRAY_IN_HEX, _DEC_WS_BE5F106B_Callback_Array_in_Hex );
		m_ptCallbacks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CALLBACKS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwCallbackButtons[0] = fButton( MX_CI_SLOT_IN_HEX, _DEC_WS_B46B84A0_Slot_in_Hex );
		m_pwCallbackButtons[1] = fButton( MX_CI_CALLBACK_IN_HEX, _DEC_WS_24CFC423_Callback_in_Hex );
		m_pwCallbackButtons[2] = fButton( MX_CI_DISASSEMBLE, _DEC_WS_78B99CF8_Disassemble_Callback );
		m_ptdBlock = new( std::nothrow ) CPeTlsDiagram( ChildLayout( MX_CI_BLOCK ), this );
		m_pwTemplateScope = fNative( LSW_LT_COMBOBOX, MX_CI_TEMPLATE_SCOPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwFormat = fNative( LSW_LT_COMBOBOX, MX_CI_FORMAT, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwTemplateButtons[0] = fButton( MX_CI_OPEN_TEMPLATE, _DEC_WS_76B92020_Open_Template_in_Hex );
		m_pwTemplateButtons[1] = fButton( MX_CI_EXTRACT_TEMPLATE, _DEC_WS_548456A0_Extract_Template + Ellipsis() );
		m_pwTemplateButtons[2] = fButton( MX_CI_EXPORT_BLOCK, _DEC_WS_09C6A485_Export_Initial_Block + Ellipsis() );
		m_ptdBytes = new( std::nothrow ) CPeTlsDiagram( ChildLayout( MX_CI_BYTES ), this );
		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_ptRelocations = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_RELOCATIONS, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwRelocButtons[0] = fButton( MX_CI_STORAGE_IN_HEX, _DEC_WS_CC930FAC_Storage_in_Hex );
		m_pwRelocButtons[1] = fButton( MX_CI_GO_TO_RELOCATION, _DEC_WS_D25015FC_Go_to_Relocation );
		m_ptReferences = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_REFERENCES, WS_TABSTOP | WS_VSCROLL ), this );
		m_pwRawScope = fNative( LSW_LT_COMBOBOX, MX_CI_RAW_SCOPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_pwShowTerminator || !m_pwArrayInHex || !m_ptCallbacks || !m_pwCallbackButtons[0] || !m_pwCallbackButtons[1] || !m_pwCallbackButtons[2] || !m_ptdBlock ||
			!m_pwTemplateScope || !m_pwFormat || !m_pwTemplateButtons[0] || !m_pwTemplateButtons[1] || !m_pwTemplateButtons[2] || !m_ptdBytes || !m_ppgLeft || !m_ppgRight ||
			!m_ptRelocations || !m_pwRelocButtons[0] || !m_pwRelocButtons[1] || !m_ptReferences || !m_pwRawScope || !m_ptChecks ) { return false; }
		::SetWindowTextW( m_pwShowTerminator->Wnd(), _DEC_WS_C3794818_Show_null_terminator.c_str() );
		::SendMessageW( m_pwShowTerminator->Wnd(), BM_SETCHECK, m_bShowTerminator ? BST_CHECKED : BST_UNCHECKED, 0 );
		fItems( m_pwTemplateScope, { _DEC_WS_7D70AAF2_Full_initial_TLS_block, _DEC_WS_08707C8F_Initialized_bytes_only }, m_ui32TemplateScope );
		fItems( m_pwFormat, { _DEC_WS_A89502ED_Hex___ASCII, _DEC_WS_6F7FAF85_DWORDs__LE_, _DEC_WS_B0DEC70C_QWORDs__LE_ }, m_ui32Format );
		fItems( m_pwRawScope, { _DEC_WS_FD5E0995_TLS_directory, _DEC_WS_7FC0B9CF_Selected_field, _DEC_WS_61CD6F31_Callback_array, _DEC_WS_42E40588_Initialized_template, _DEC_WS_CFF17BA5_TLS_index_storage }, m_ui32RawScope );

		fColumns( m_ptCallbacks, { _DEC_WS_70659EFF__, _DEC_WS_C6240B8C_Pointer_slot, _DEC_WS_FA28233B_Callback_address, _DEC_WS_E2CE4373_Section, _DEC_WS_EB6433CF_Symbol, _DEC_WS_7CAC602A_Status }, { 44, 170, 170, 80, 220, 120 }, 4, { 1, 2 } );
		m_ptCallbacks->SetSortable( false );
		m_ptCallbacks->SetMultiSelect( true );
		m_ptCallbacks->SetEmptyText( _DEC_WS_F4C07A58_There_are_no_TLS_callbacks__AddressOfCallBacks_is_null__ );
		m_ptCallbacks->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelCallback = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptCallbacks->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelCallback = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_CALLBACK_IN_HEX, nullptr );
		} );
		m_ptCallbacks->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return CallbackMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );

		fColumns( m_ptRelocations, { _DEC_WS_440A5A4A_Field___Callback_Slot, _DEC_WS_5304A909_Storage_RVA, _DEC_WS_B18F1492_Target_Address, _DEC_WS_7323AC4A_Relocation, _DEC_WS_7CAC602A_Status }, { 200, 110, 170, 210, 140 }, 0, { 1, 2 } );
		m_ptRelocations->SetSortable( false );
		m_ptRelocations->SetEmptyText( _DEC_WS_D0BF1B3C_No_stored_addresses_ );
		m_ptRelocations->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelReloc = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptRelocations->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sSelReloc = size_t( _ui32Id );
			Command( BN_CLICKED, MX_CI_GO_TO_RELOCATION, nullptr );
		} );

		fColumns( m_ptReferences, { _DEC_WS_A7E8EB9D_Location, _DEC_WS_E2CE4373_Section, _DEC_WS_9BF613E7_Kind }, { 170, 90, 320 }, 2, { 0 } );
		m_ptReferences->SetSortable( true );
		m_ptReferences->SetEmptyText( _DEC_WS_80871910_No_references_were_found_ );
		m_ptReferences->SetOnSelect( [this]( uint32_t _ui32Id ) { m_sSelReference = size_t( _ui32Id ); } );
		m_ptReferences->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) < m_vReferences.size() ) { ShowRva( m_vReferences[_ui32Id].ui32Rva, m_vReferences[_ui32Id].ui32Kind == T::MX_RK_RIP_RELATIVE ? 4 : m_tTls.PointerSize(), false ); }
		} );

		fColumns( m_ptChecks, { _DEC_WS_FD4F8317_Check, _DEC_WS_14C6C425_Result, _DEC_WS_BD9B3216_Details }, { 210, 110, 380 }, 2, {} );
		m_ptChecks->SetSortable( false );
		m_ptChecks->SetEmptyText( _DEC_WS_7F98D2B8_Nothing_to_check_ );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeTlsPage::Layout() {
		if ( !m_ptList || !m_pwAddresses || !m_pwDirectoryInHex || !m_ptsTabs || !m_ptCallbacks || !m_ptdBlock || !m_ptdBytes || !m_ppgLeft || !m_ppgRight ||
			!m_ptRelocations || !m_ptReferences || !m_ptChecks || !m_pwShowTerminator || !m_pwArrayInHex || !m_pwTemplateScope || !m_pwFormat || !m_pwRawScope ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const bool bPresent = m_tTls.Present();
		int iAddrLabelW = Scale( 70 );
		int iScopeW = Scale( 50 ), iFormatW = Scale( 50 );
		int iBottom = Scale( 80 );
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iAddrLabelW = TextWidth( hDc, _DEC_WS_AFE84ACB_Addresses_.c_str(), MX_F_NORMAL );
				iScopeW = TextWidth( hDc, _DEC_WS_0C781F32_Scope_.c_str(), MX_F_NORMAL );
				iFormatW = TextWidth( hDc, _DEC_WS_CD017A94_Format_.c_str(), MX_F_NORMAL );
				iBottom = SummaryBottom( hDc, false );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		int iY = iBottom + Scale( 14 );
		HDWP hDwp = ::BeginDeferWindowPos( 40 );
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
		const int iDrop = Scale( 240 );
		{
			const int iW = ButtonWidth( m_pwDirectoryInHex );
			const int iTitleH = FontHeight( MX_F_TITLE );
			fPlace( m_pwDirectoryInHex, iMargin + iWidth - iW, Scale( 20 ) + (iTitleH - iButtonH) / 2, iW, iButtonH );
			fShow( m_pwDirectoryInHex, bPresent );
		}
		const size_t sTab = bPresent ? m_ptsTabs->Selected() : SIZE_MAX;
		CWidget * pwMain[] = { m_pwAddresses, m_pwToolButtons[0], m_pwToolButtons[1], m_ptList, m_pwButtons[0], m_pwButtons[1], m_ptsTabs };
		for ( auto aControl : pwMain ) { fShow( aControl, bPresent ); }
		fShow( m_pwShowTerminator, sTab == MX_IT_CALLBACKS );
		fShow( m_pwArrayInHex, sTab == MX_IT_CALLBACKS );
		fShow( m_ptCallbacks, sTab == MX_IT_CALLBACKS );
		for ( auto aButton : m_pwCallbackButtons ) { fShow( aButton, sTab == MX_IT_CALLBACKS ); }
		fShow( m_ptdBlock, sTab == MX_IT_TEMPLATE );
		fShow( m_pwTemplateScope, sTab == MX_IT_TEMPLATE );
		fShow( m_pwFormat, sTab == MX_IT_TEMPLATE );
		for ( auto aButton : m_pwTemplateButtons ) { fShow( aButton, sTab == MX_IT_TEMPLATE ); }
		fShow( m_ptdBytes, sTab == MX_IT_TEMPLATE || sTab == MX_IT_RAW );
		fShow( m_ppgLeft, sTab == MX_IT_INDEX || sTab == MX_IT_DETAILS );
		fShow( m_ppgRight, sTab == MX_IT_INDEX || sTab == MX_IT_DETAILS );
		fShow( m_ptRelocations, sTab == MX_IT_RELOCATIONS );
		for ( auto aButton : m_pwRelocButtons ) { fShow( aButton, sTab == MX_IT_RELOCATIONS ); }
		fShow( m_ptReferences, sTab == MX_IT_DETAILS && m_bReferencesValid );
		fShow( m_pwRawScope, sTab == MX_IT_RAW );
		fShow( m_ptChecks, sTab == MX_IT_VALIDATION );
		m_rBlockCard = LSW_RECT();
		m_iNoteLines = 0;
		if ( !bPresent ) {
			m_rToolbarCard = m_rListCard = m_rInspectorCard = LSW_RECT();
			m_rMessageCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iPad * 2 + FontHeight( MX_F_BOLD ) + Scale( 6 ) + FontHeight( MX_F_NORMAL ) * 4 );
			iY = m_rMessageCard.bottom + iMargin;
			if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
			if ( iY != m_iContentH ) { SetContentHeight( iY ); }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return;
		}
		m_rMessageCard = LSW_RECT();

		{
			const int iRow = iY + iPad;
			m_ptAddressLabel = { iMargin + iPad, iRow };
			fPlace( m_pwAddresses, iMargin + iPad + iAddrLabelW + Scale( 8 ), iRow, Scale( 150 ), iDrop );
			int iX = iMargin + iWidth - iPad;
			for ( size_t I = std::size( m_pwToolButtons ); I-- > 0; ) {
				const int iW = ButtonWidth( m_pwToolButtons[I] );
				iX -= iW;
				fPlace( m_pwToolButtons[I], iX, iRow + (m_iCtrlH - iButtonH) / 2, iW, iButtonH );
				iX -= Scale( 8 );
			}
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + std::max( m_iCtrlH, iButtonH ) + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}
		{
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::max<size_t>( m_tTls.Fields().size(), 1 ) );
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
			const int iColGap = Scale( 24 );
			const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 8 );
			const int iSmallLine = FontHeight( MX_F_SMALL ) + Scale( 3 );
			auto fButtonRow = [&]( CWidget * const * _ppwButtons, size_t _sCount, int _iX, int _iTop, int _iRight ) {
				int iX = _iX, iRowY = _iTop;
				for ( size_t I = 0; I < _sCount; ++I ) {
					const int iW = ButtonWidth( _ppwButtons[I] );
					if ( iX > _iX && iX + iW > _iRight ) {
						iX = _iX;
						iRowY += iButtonH + Scale( 6 );
					}
					fPlace( _ppwButtons[I], iX, iRowY, iW, iButtonH );
					iX += iW + Scale( 8 );
				}
				return iRowY + iButtonH;
			};
			if ( sTab == MX_IT_CALLBACKS ) {
				m_iTabHeadY = m_iContentTop;
				const int iRow = m_iTabHeadY + FontHeight( MX_F_NORMAL ) + Scale( 12 );
				int iCheckW = Scale( 200 );
				{
					HDC hDc = ::GetDC( Wnd() );
					if ( hDc ) {
						iCheckW = TextWidth( hDc, _DEC_WS_C3794818_Show_null_terminator.c_str(), MX_F_NORMAL ) + Scale( 28 );
						::ReleaseDC( Wnd(), hDc );
					}
				}
				fPlace( m_pwShowTerminator, iLeft, iRow + (iButtonH - m_iCtrlH) / 2, iCheckW, m_iCtrlH );
				const int iArrW = ButtonWidth( m_pwArrayInHex );
				fPlace( m_pwArrayInHex, iLeft + iInner - iArrW, iRow, iArrW, iButtonH );
				const int iTableTop = iRow + iButtonH + Scale( 10 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptCallbacks->RowCount(), 3, 12 ) );
				fPlace( m_ptCallbacks, iLeft, iTableTop, iInner, iTableH );
				const int iButtonsBottom = fButtonRow( m_pwCallbackButtons, std::size( m_pwCallbackButtons ), iLeft, iTableTop + iTableH + Scale( 10 ), iLeft + iInner );
				m_iNoteY = iButtonsBottom + Scale( 10 );
				m_iNoteLines = 3;
				iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
			}
			else if ( sTab == MX_IT_TEMPLATE ) {
				const int iCardPad = Scale( 16 );
				const int iCardW = std::min( iInner, Scale( 820 ) );
				const int iDiagW = iCardW - iCardPad * 2;
				const int iDiagH = m_ptdBlock->PreferredHeight( iDiagW );
				fPlace( m_ptdBlock, iLeft + iCardPad, m_iContentTop + iCardPad, iDiagW, iDiagH );
				m_rBlockCard = LSW_RECT( iLeft, m_iContentTop, iLeft + iCardW, m_iContentTop + iCardPad * 2 + iDiagH );
				const int iRow = m_rBlockCard.bottom + Scale( 14 );
				m_ptTabLabels[0] = { iLeft, iRow };
				const int iComboW = Scale( 180 );
				int iX = iLeft + iScopeW + Scale( 8 );
				fPlace( m_pwTemplateScope, iX, iRow, iComboW, iDrop );
				iX += iComboW + Scale( 16 );
				m_ptTabLabels[1] = { iX, iRow };
				iX += iFormatW + Scale( 8 );
				fPlace( m_pwFormat, iX, iRow, Scale( 130 ), iDrop );
				const int iButtonsBottom = fButtonRow( m_pwTemplateButtons, std::size( m_pwTemplateButtons ), iLeft, iRow + m_iCtrlH + Scale( 10 ), iLeft + iInner );
				const int iBytesTop = iButtonsBottom + Scale( 14 );
				const int iW = std::min( iInner, Scale( 900 ) );
				const int iH = m_ptdBytes->PreferredHeight( iW );
				fPlace( m_ptdBytes, iLeft, iBytesTop, iW, iH );
				m_iNoteY = iBytesTop + iH + Scale( 10 );
				m_iNoteLines = 2;
				iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
			}
			else if ( sTab == MX_IT_INDEX || sTab == MX_IT_DETAILS ) {
				const bool bTwo = iInner >= Scale( 640 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				const int iTop = m_iContentTop + iTitleH;
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iLeft, iTop, iColW, iLeftH );
				const int iRightX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 ) + iTitleH;
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, iRightX, iRightY, iColW, iRightH );
				iContentBottom = std::max( iTop + iLeftH, iRightY + iRightH );
				if ( sTab == MX_IT_INDEX ) {
					m_iNoteY = iContentBottom + Scale( 12 );
					m_iNoteLines = 3;
					iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
				}
				else if ( m_bReferencesValid ) {
					m_iReferenceTitleY = iContentBottom + Scale( 16 );
					const int iTableTop = m_iReferenceTitleY + iTitleH;
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptReferences->RowCount(), 3, 10 ) );
					fPlace( m_ptReferences, iLeft, iTableTop, iInner, iTableH );
					m_iNoteY = iTableTop + iTableH + Scale( 6 );
					m_iNoteLines = 2;
					iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
				}
			}
			else if ( sTab == MX_IT_RELOCATIONS ) {
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptRelocations->RowCount(), 3, 14 ) );
				fPlace( m_ptRelocations, iLeft, m_iContentTop, iInner, iTableH );
				const int iButtonsBottom = fButtonRow( m_pwRelocButtons, std::size( m_pwRelocButtons ), iLeft, m_iContentTop + iTableH + Scale( 10 ), iLeft + iInner );
				m_iNoteY = iButtonsBottom + Scale( 10 );
				m_iNoteLines = 3;
				iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
			}
			else if ( sTab == MX_IT_RAW ) {
				m_ptTabLabels[0] = { iLeft, m_iContentTop };
				fPlace( m_pwRawScope, iLeft + iScopeW + Scale( 8 ), m_iContentTop, Scale( 190 ), iDrop );
				const int iBytesTop = m_iContentTop + m_iCtrlH + Scale( 12 );
				const int iW = std::min( iInner, Scale( 900 ) );
				const int iH = m_ptdBytes->PreferredHeight( iW );
				fPlace( m_ptdBytes, iLeft, iBytesTop, iW, iH );
				m_iNoteY = iBytesTop + iH + Scale( 10 );
				m_iNoteLines = 1;
				iContentBottom = m_iNoteY + iSmallLine * m_iNoteLines;
			}
			else {
				const int iH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptChecks->RowCount(), 3, 18 ) );
				fPlace( m_ptChecks, iLeft, m_iContentTop, iInner, iH );
				iContentBottom = m_iContentTop + iH;
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the field list.
	 **/
	void CPeTlsPage::FillList() {
		if ( !m_ptList ) { return; }
		const MX_COLORS & cColors = Colors();
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_tTls.Fields().size(); ++I ) {
			const T::MX_FIELD & fField = m_tTls.Fields()[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = FieldCells( I );
			COLORREF crValue = CLR_INVALID;
			if ( !fField.bAvailable ) { crValue = cColors.crBad; }
			else if ( fField.vProblems.size() ) { crValue = cColors.crWarning; }
			else if ( fField.ui32Type == T::MX_T_VA && !fField.ui64Value ) { crValue = cColors.crSubtle; }
			rRow.vColors = { cColors.crSubtle, CLR_INVALID, crValue, CLR_INVALID, CLR_INVALID, cColors.crSubtle };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelField < vRows.size() ) { m_ptList->SetSelectedId( uint32_t( m_sSelField ), false ); }
	}

	/**
	 * Fills the callback list.
	 **/
	void CPeTlsPage::FillCallbacks() {
		if ( !m_ptCallbacks ) { return; }
		const MX_COLORS & cColors = Colors();
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_tTls.Callbacks().size(); ++I ) {
			const T::MX_CALLBACK & cCb = m_tTls.Callbacks()[I];
			const bool bTerm = cCb.ui32Status == T::MX_CS_TERMINATOR;
			if ( bTerm && !m_bShowTerminator ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = CallbackCells( I );
			COLORREF crStatus = cColors.crSubtle;
			if ( cCb.ui32Status == T::MX_CS_EXECUTABLE ) { crStatus = cColors.crGood; }
			else if ( cCb.ui32Status == T::MX_CS_NOT_EXECUTABLE ) { crStatus = cColors.crWarning; }
			else if ( cCb.ui32Status == T::MX_CS_OUTSIDE ) { crStatus = cColors.crBad; }
			rRow.vColors = { cColors.crSubtle, CLR_INVALID, bTerm ? cColors.crSubtle : CLR_INVALID, CLR_INVALID, (bTerm || cCb.sSymbol.empty()) ? cColors.crSubtle : CLR_INVALID, crStatus };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptCallbacks->SetRows( vRows );
		if ( m_sSelCallback < m_tTls.Callbacks().size() && (m_bShowTerminator || m_tTls.Callbacks()[m_sSelCallback].ui32Status != T::MX_CS_TERMINATOR) ) { m_ptCallbacks->SetSelectedId( uint32_t( m_sSelCallback ), false ); }
		else {
			m_sSelCallback = vRows.size() ? size_t( vRows[0].ui32Id ) : SIZE_MAX;
			if ( vRows.size() ) { m_ptCallbacks->SetSelectedId( vRows[0].ui32Id, false ); }
		}
	}

	/**
	 * Fills the relocation list.
	 **/
	void CPeTlsPage::FillRelocations() {
		if ( !m_ptRelocations ) { return; }
		const MX_COLORS & cColors = Colors();
		std::vector<CPeTable::MX_ROW> vRows;
		const bool bExpect = m_tTls.ExpectsRelocations();
		for ( size_t I = 0; I < m_tTls.Relocations().size(); ++I ) {
			const T::MX_RELOC_ROW & rSrc = m_tTls.Relocations()[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsStatus;
			COLORREF crStatus = cColors.crSubtle;
			switch ( rSrc.ui32Status ) {
				case T::MX_RS_FOUND : {}		MX_FALLTHROUGH
				case T::MX_RS_TEMPLATE : { swsStatus = CheckMark() + _DEC_WS_E96CCF45__ + CSecureWString( T::RelocStatusName( rSrc.ui32Status ) ); crStatus = cColors.crGood; break; }
				case T::MX_RS_WIDTH : { swsStatus = CrossMark() + _DEC_WS_1E9BC972__Width_differs; crStatus = cColors.crBad; break; }
				case T::MX_RS_MISSING : {
					swsStatus = bExpect ? (CautionMark() + _DEC_WS_3E252004__Missing) : _DEC_WS_B169CB77_Missing__no_relocations_;
					crStatus = bExpect ? cColors.crWarning : cColors.crSubtle;
					break;
				}
				default : { swsStatus = CSecureWString( T::RelocStatusName( rSrc.ui32Status ) ); }
			}
			rRow.vCells = { CSecureWString( rSrc.wsName ), CPeFormat::Hex( rSrc.ui32StorageRva, 8 ), rSrc.ui64Value ? StoredAddressText( rSrc.ui64Value, rSrc.tTarget ) : _DEC_WS_135E11FB_NULL,
				rSrc.wsType.size() ? CSecureWString( rSrc.wsType ) : CPeFormat::Dash(), swsStatus };
			rRow.vColors = { CLR_INVALID, CLR_INVALID, rSrc.ui64Value ? CLR_INVALID : cColors.crSubtle, rSrc.wsType.size() ? CLR_INVALID : cColors.crSubtle, crStatus };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptRelocations->SetRows( vRows );
		if ( m_sSelReloc >= vRows.size() ) { m_sSelReloc = vRows.size() ? 0 : SIZE_MAX; }
		if ( m_sSelReloc != SIZE_MAX ) { m_ptRelocations->SetSelectedId( uint32_t( m_sSelReloc ), false ); }
	}

	/**
	 * Fills the reference list.
	 **/
	void CPeTlsPage::FillReferences() {
		if ( !m_ptReferences ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vReferences.size(); ++I ) {
			const T::MX_REFERENCE & rRef = m_vReferences[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsKind;
			switch ( rRef.ui32Kind ) {
				case T::MX_RK_RELOCATION : { swsKind = _DEC_WS_9AE31DF5_Relocated_pointer__base_relocation_patches_it_; break; }
				case T::MX_RK_RIP_RELATIVE : { swsKind = _DEC_WS_58A1AB45_RIP_relative_displacement__heuristic__may_be_data_; break; }
				default : { swsKind = _DEC_WS_D6989008_Absolute_pointer__preferred_VA__no_relocation_; }
			}
			rRow.vCells = { AddressText( rRef.ui32Rva ), SectionText( rRef.sSection ), swsKind };
			rRow.vSortKeys = { rRef.ui32Rva, rRef.sSection, rRef.ui32Kind };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptReferences->SetRows( vRows );
	}

	/**
	 * Fills the inspector for the selected tab.
	 **/
	void CPeTlsPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_ptdBlock || !m_ptdBytes || !m_ptChecks ) { return; }
		const MX_COLORS & cColors = Colors();
		const size_t sTab = m_ptsTabs->Selected();
		UpdateButtons();
		if ( !m_tTls.Present() ) { return; }
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		const uint32_t P = m_tTls.PointerSize();
		const size_t sDisplayLimit = 4096;

		if ( sTab == MX_IT_VALIDATION ) {
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < T::MX_C_TOTAL; ++I ) {
				const T::MX_CHECK & cCheck = m_tTls.Check( I );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				CSecureWString swsResult;
				COLORREF crResult = cColors.crSubtle;
				switch ( cCheck.ui32Result ) {
					case T::MX_R_PASS : { swsResult = CheckMark() + _DEC_WS_48E57C1F__Pass; crResult = cColors.crGood; break; }
					case T::MX_R_INFO : { swsResult = _DEC_WS_6F8F552A_Note; break; }
					case T::MX_R_WARNING : { swsResult = CautionMark() + _DEC_WS_8ECBC71B__Warning; crResult = cColors.crWarning; break; }
					case T::MX_R_FAIL : { swsResult = CrossMark() + _DEC_WS_00B28372__Fail; crResult = cColors.crBad; break; }
					default : { swsResult = _DEC_WS_303A9740_Not_applicable; }
				}
				rRow.vCells = { CSecureWString( T::CheckName( I ) ), swsResult, CSecureWString( cCheck.wsDetails ) };
				rRow.vColors = { CLR_INVALID, crResult, CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
			return;
		}

		if ( sTab == MX_IT_TEMPLATE ) {
			CPeTlsDiagram::MX_DATA dBlock;
			dBlock.bValid = true;
			dBlock.ui64Initialized = m_tTls.TemplateSize();
			dBlock.ui64ZeroFill = m_tTls.ZeroFill();
			dBlock.ui64FileBacked = m_tTls.TemplateFileBytes();
			uint64_t ui64Align = 0;
			const bool bAlign = m_tTls.Alignment( ui64Align );
			dBlock.swsAlignment = !bAlign ? _DEC_WS_206D9C74_Invalid_encoding : (ui64Align ? (CPeFormat::Dec( ui64Align ) + (ui64Align == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes)) : _DEC_WS_F84075A3_Default__unspecified_);
			m_ptdBlock->SetData( CPeTlsDiagram::MX_M_BLOCK, dBlock );

			CPeTlsDiagram::MX_DATA dBytes;
			dBytes.bValid = true;
			dBytes.ui32Format = m_ui32Format;
			const T::MX_FIELD & fStart = m_tTls.Fields()[T::MX_F_START];
			if ( m_tTls.TemplateSize() ) {
				CPeTlsDiagram::MX_REGION rInit;
				rInit.swsTitle = _DEC_WS_CD82E4D1_Initialized_data;
				rInit.bRelative = true;
				const size_t sShow = std::min<size_t>( m_tTls.Template().size(), sDisplayLimit );
				rInit.vBytes.assign( m_tTls.Template().begin(), m_tTls.Template().begin() + sShow );
				rInit.vKinds.assign( sShow, CPeTlsDiagram::MX_BK_DATA );
				for ( size_t I = size_t( std::min<uint64_t>( m_tTls.TemplateFileBytes(), sShow ) ); I < sShow; ++I ) { rInit.vKinds[I] = CPeTlsDiagram::MX_BK_SYNTHESIZED; }
				rInit.ui64Hidden = m_tTls.TemplateSize() - sShow;
				rInit.swsNote = _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( fStart.tTarget.ui32Rva, 8 ) + CPeFormat::Dot() +
					(fStart.tTarget.bFile ? (_DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( fStart.tTarget.ui64Offset, 8 )) : _DEC_WS_37F58ABC_no_file_offset) + CPeFormat::Dot() + BytesShort( m_tTls.TemplateSize() );
				if ( !fStart.tTarget.bValid ) { rInit.swsNote = _DEC_WS_135C3073_The_template_is_outside_the_image_; }
				dBytes.vRegions.push_back( std::move( rInit ) );
			}
			if ( m_ui32TemplateScope == MX_TS_BLOCK && m_tTls.ZeroFill() ) {
				CPeTlsDiagram::MX_REGION rZero;
				rZero.swsTitle = _DEC_WS_0EED73B8_Zero_fill;
				rZero.bRelative = true;
				rZero.ui64Base = m_tTls.TemplateSize();
				const size_t sShow = std::min<size_t>( m_tTls.ZeroFill(), sDisplayLimit );
				rZero.vBytes.assign( sShow, 0 );
				rZero.vKinds.assign( sShow, CPeTlsDiagram::MX_BK_SYNTHESIZED );
				rZero.ui64Hidden = m_tTls.ZeroFill() - sShow;
				rZero.swsNote = _DEC_WS_10C75C62_Synthesized_by_the_loader + CPeFormat::Dot() + _DEC_WS_37F58ABC_no_file_offset + CPeFormat::Dot() + BytesShort( m_tTls.ZeroFill() );
				dBytes.vRegions.push_back( std::move( rZero ) );
			}
			if ( dBytes.vRegions.empty() ) {
				dBytes.bValid = false;
				dBytes.swsMessage = m_ui32TemplateScope == MX_TS_BLOCK ? _DEC_WS_AFC434FE_The_initial_TLS_block_is_empty_ : _DEC_WS_2771270F_There_are_no_initialized_bytes_;
			}
			m_ptdBytes->SetData( CPeTlsDiagram::MX_M_BYTES, dBytes );
			return;
		}

		if ( sTab == MX_IT_RAW ) {
			CPeTlsDiagram::MX_DATA dRaw;
			dRaw.bValid = true;
			dRaw.ui32Format = CPeTlsDiagram::MX_FM_HEX_ASCII;
			CPeTlsDiagram::MX_REGION rReg;
			auto fRegionAt = [&]( uint32_t _ui32Rva, const std::vector<uint8_t> &_vBytes ) {
				uint64_t ui64Off = 0;
				if ( m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) {
					rReg.ui64Base = ui64Off;
					rReg.swsNote = _DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( ui64Off, 8 ) + CPeFormat::Dot() + _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( _ui32Rva, 8 );
				}
				else {
					rReg.ui64Base = _ui32Rva;
					rReg.swsNote = _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( _ui32Rva, 8 ) + CPeFormat::Dot() + _DEC_WS_0A1A5680_not_in_the_file__offsets_shown_as_RVAs_;
				}
				rReg.swsNote += CPeFormat::Dot() + BytesShort( _vBytes.size() );
				const size_t sShow = std::min<size_t>( _vBytes.size(), sDisplayLimit );
				rReg.vBytes.assign( _vBytes.begin(), _vBytes.begin() + sShow );
				rReg.vKinds.assign( sShow, CPeTlsDiagram::MX_BK_DATA );
				rReg.ui64Hidden = _vBytes.size() - sShow;
			};
			switch ( m_ui32RawScope ) {
				case MX_RS_FIELD : {}		MX_FALLTHROUGH
				case MX_RS_DIRECTORY : {
					rReg.swsTitle = m_tTls.Is64() ? _DEC_WS_9C095301_IMAGE_TLS_DIRECTORY64 : _DEC_WS_081D0271_IMAGE_TLS_DIRECTORY32;
					fRegionAt( m_tTls.DirectoryRva(), m_tTls.Bytes() );
					if ( m_sSelField < m_tTls.Fields().size() ) {
						const T::MX_FIELD & fField = m_tTls.Fields()[m_sSelField];
						for ( uint32_t I = 0; I < fField.ui32Size && fField.ui32Offset + I < rReg.vKinds.size(); ++I ) { rReg.vKinds[fField.ui32Offset+I] = CPeTlsDiagram::MX_BK_FIELD; }
						if ( m_ui32RawScope == MX_RS_FIELD ) {
							rReg.swsTitle = CSecureWString( fField.wsName );
							const size_t sEnd = std::min<size_t>( size_t( fField.ui32Offset ) + fField.ui32Size, rReg.vBytes.size() );
							const size_t sStart = std::min<size_t>( fField.ui32Offset, sEnd );
							rReg.vBytes = std::vector<uint8_t>( rReg.vBytes.begin() + sStart, rReg.vBytes.begin() + sEnd );
							rReg.vKinds.assign( rReg.vBytes.size(), CPeTlsDiagram::MX_BK_FIELD );
							rReg.ui64Base += sStart;
							rReg.swsNote = _DEC_WS_7EBE16CD__ + CPeFormat::Hex( fField.ui32Offset, 2 ) + CPeFormat::Dot() + BytesShort( fField.ui32Size ) + CPeFormat::Dot() + CSecureWString( T::TypeName( fField.ui32Type ) );
						}
					}
					if ( rReg.vBytes.empty() ) {
						dRaw.bValid = false;
						dRaw.swsMessage = _DEC_WS_8DBA379E_The_bytes_could_not_be_read_;
					}
					break;
				}
				case MX_RS_CALLBACKS : {
					rReg.swsTitle = _DEC_WS_61CD6F31_Callback_array;
					std::vector<uint8_t> vBytes;
					for ( auto & aCb : m_tTls.Callbacks() ) {
						vBytes.insert( vBytes.end(), aCb.ui8Bytes, aCb.ui8Bytes + P );
						if ( vBytes.size() >= sDisplayLimit * 4 ) { break; }
					}
					if ( vBytes.empty() ) {
						dRaw.bValid = false;
						dRaw.swsMessage = _DEC_WS_6517E2AF_There_is_no_callback_array_;
						break;
					}
					fRegionAt( m_tTls.Callbacks()[0].ui32SlotRva, vBytes );
					for ( size_t I = 0; I < rReg.vKinds.size(); ++I ) {
						const size_t sCb = I / P;
						if ( sCb >= m_tTls.Callbacks().size() ) { break; }
						const bool bTerm = m_tTls.Callbacks()[sCb].ui32Status == T::MX_CS_TERMINATOR;
						rReg.vKinds[I] = bTerm ? CPeTlsDiagram::MX_BK_TERMINATOR : (sCb == m_sSelCallback ? CPeTlsDiagram::MX_BK_FIELD : CPeTlsDiagram::MX_BK_POINTER);
					}
					break;
				}
				case MX_RS_TEMPLATE : {
					rReg.swsTitle = _DEC_WS_42E40588_Initialized_template;
					const T::MX_FIELD & fStart = m_tTls.Fields()[T::MX_F_START];
					if ( !m_tTls.TemplateSize() || !fStart.tTarget.bValid || !m_tTls.TemplateFileBytes() ) {
						dRaw.bValid = false;
						dRaw.swsMessage = m_tTls.TemplateSize() ? _DEC_WS_E72ED64E_The_template_has_no_bytes_in_the_file_ : _DEC_WS_8236150A_The_template_is_empty_;
						break;
					}
					std::vector<uint8_t> vBytes( m_tTls.Template().begin(), m_tTls.Template().begin() + size_t( std::min<uint64_t>( m_tTls.TemplateFileBytes(), m_tTls.Template().size() ) ) );
					fRegionAt( fStart.tTarget.ui32Rva, vBytes );
					if ( m_tTls.TemplateFileBytes() < m_tTls.TemplateSize() ) { rReg.swsNote += CPeFormat::Dot() + CPeFormat::Dec( m_tTls.TemplateSize() - m_tTls.TemplateFileBytes() ) + _DEC_WS_E2B25809__B_beyond_the_raw_data_are_not_shown; }
					break;
				}
				default : {
					rReg.swsTitle = _DEC_WS_CFF17BA5_TLS_index_storage;
					uint32_t ui32Value = 0;
					const T::MX_TARGET & tIndex = m_tTls.IndexTarget();
					if ( !tIndex.bValid || !tIndex.bFile || !m_tTls.IndexValue( ui32Value ) ) {
						dRaw.bValid = false;
						dRaw.swsMessage = tIndex.bValid ? _DEC_WS_F21CF5A1_The_index_storage_has_no_bytes_in_the_file__it_is_in_uninitialized_data_and_reads_as_zero__ : _DEC_WS_4F1D0AD0_AddressOfIndex_does_not_point_into_the_image_;
						break;
					}
					const std::vector<uint8_t> vBytes = { uint8_t( ui32Value ), uint8_t( ui32Value >> 8 ), uint8_t( ui32Value >> 16 ), uint8_t( ui32Value >> 24 ) };
					fRegionAt( tIndex.ui32Rva, vBytes );
					rReg.vKinds.assign( rReg.vBytes.size(), CPeTlsDiagram::MX_BK_FIELD );
				}
			}
			if ( dRaw.bValid ) { dRaw.vRegions.push_back( std::move( rReg ) ); }
			m_ptdBytes->SetData( CPeTlsDiagram::MX_M_BYTES, dRaw );
			return;
		}

		if ( sTab != MX_IT_INDEX && sTab != MX_IT_DETAILS ) { return; }
		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;
		auto fRelocText = [&]( const T::MX_RELOC_ROW * _prRow ) -> CSecureWString {
			if ( !_prRow ) { return CPeFormat::Dash(); }
			switch ( _prRow->ui32Status ) {
				case T::MX_RS_FOUND : { return CSecureWString( _prRow->wsType ); }
				case T::MX_RS_WIDTH : { return CSecureWString( _prRow->wsType ) + _DEC_WS_001F7BA8___width_differs_; }
				case T::MX_RS_NOT_NEEDED : { return _DEC_WS_48CAD19F_Not_needed__null_; }
				default : { return m_tTls.ExpectsRelocations() ? _DEC_WS_3F1D4245_Missing : _DEC_WS_6FEC9195_None__image_has_no_base_relocations_; }
			}
		};
		if ( sTab == MX_IT_INDEX ) {
			const T::MX_FIELD & fIndex = m_tTls.Fields()[T::MX_F_INDEX];
			const T::MX_TARGET & tIndex = fIndex.tTarget;
			CPePropertyGrid::MX_GROUP gStore;
			fProp( gStore, _DEC_WS_791C9355_AddressOfIndex, fIndex.bAvailable ? VaText( fIndex.ui64Value ) : _DEC_WS_CCAACD12_Not_read, fIndex.bAvailable );
			fProp( gStore, _DEC_WS_ECA5C688_Index_Storage_RVA, tIndex.bValid ? CPeFormat::Hex( tIndex.ui32Rva, 8 ) : CSecureWString(), true );
			fProp( gStore, _DEC_WS_C5ACA9CD_Index_File_Offset, tIndex.bValid ? (tIndex.bFile ? CPeFormat::Hex( tIndex.ui64Offset, 8 ) : _DEC_WS_E3818665_None__uninitialized_data_) : CSecureWString(), tIndex.bFile );
			fProp( gStore, _DEC_WS_3D6CECA7_Storage_Size, _DEC_WS_AE23FD80_4_bytes__DWORD__also_on_PE32__, false );
			CSecureWString swsSect = SectionText( tIndex.sSection );
			if ( tIndex.bValid && tIndex.sSection != SIZE_MAX ) { swsSect += m_tTls.SectionIsWritable( tIndex.sSection ) ? _DEC_WS_6B3357B0___writable_ : _DEC_WS_D4FC760E___not_writable_; }
			fProp( gStore, _DEC_WS_E2CE4373_Section, tIndex.bValid ? swsSect : CSecureWString(), false );
			fProp( gStore, _DEC_WS_D29D6449_Resolved_Symbol, m_tTls.IndexSymbol().size() ? DisplayName( m_tTls.IndexSymbol() ) : _DEC_WS_6460B6D4_None__often__tls_index_, false );
			fProp( gStore, _DEC_WS_0586E7ED_Base_Relocation, fRelocText( m_tTls.FieldRelocation( T::MX_F_INDEX ) ), false );
			if ( fIndex.vProblems.size() || m_tTls.Check( T::MX_C_INDEX_WRITABLE ).ui32Result == T::MX_R_WARNING ) {
				gStore.swsNote = fIndex.vProblems.size() ? CSecureWString( fIndex.vProblems[0] ) : CSecureWString( m_tTls.Check( T::MX_C_INDEX_WRITABLE ).wsDetails );
				gStore.crNote = cColors.crWarning;
			}
			vLeft.push_back( gStore );
			CPePropertyGrid::MX_GROUP gValues;
			uint32_t ui32Value = 0;
			const bool bRead = m_tTls.IndexValue( ui32Value );
			fProp( gValues, _DEC_WS_C825E488_On_Disk_Value, bRead ? (CPeFormat::Hex( ui32Value, 8 ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( ui32Value ) + _DEC_WS_90B077E1__ + (tIndex.bFile ? CSecureWString() : _DEC_WS_AB61CAF5__implied)) : _DEC_WS_8CAEB9C5_Unreadable, bRead );
			fProp( gValues, _DEC_WS_D4AB9AAA_Loader_Assigned_Value, _DEC_WS_F5DBD876_Available_only_for_a_loaded_module, false );
			fProp( gValues, _DEC_WS_AEE8F844_TLS_Data_Size, BytesShort( m_tTls.BlockSize() ) + _DEC_WS_E1E89EA7___ + BytesShort( m_tTls.TemplateSize() ) + _DEC_WS_B774C706__initialized___ + BytesShort( m_tTls.ZeroFill() ) + _DEC_WS_14C8F4B1__zero_fill_, false );
			fProp( gValues, _DEC_WS_1C30E4E3_Access_Pattern, m_tTls.Is64() ? _DEC_WS_95F5B42C_gs__0x58___ThreadLocalStoragePointer___tls_index____offset : _DEC_WS_1299DD15_fs__0x2C___ThreadLocalStoragePointer___tls_index____offset, true );
			vRight.push_back( gValues );
		}
		else if ( m_sSelField < m_tTls.Fields().size() ) {
			const T::MX_FIELD & fField = m_tTls.Fields()[m_sSelField];
			CPePropertyGrid::MX_GROUP gField;
			uint64_t ui64Off = 0;
			const bool bFile = FieldFileOffset( m_sSelField, ui64Off );
			fProp( gField, _DEC_WS_9A346A5C_Field, CSecureWString( fField.wsName ), false );
			fProp( gField, _DEC_WS_4A00F373_Structure_Offset, _DEC_WS_7EBE16CD__ + CPeFormat::Hex( fField.ui32Offset, 2 ), true );
			fProp( gField, _DEC_WS_6C1F7669_Field_RVA, CPeFormat::Hex( uint64_t( m_tTls.DirectoryRva() ) + fField.ui32Offset, 8 ), true );
			fProp( gField, _DEC_WS_C7C759E4_Field_File_Offset, bFile ? CPeFormat::Hex( ui64Off, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, bFile );
			fProp( gField, _DEC_WS_4DDB6A2B_Width, BytesShort( fField.ui32Size ) + (fField.ui32Type == T::MX_T_VA ? (m_tTls.Is64() ? _DEC_WS_170E36EC___ULONGLONG_ : _DEC_WS_041431BD___DWORD_) : _DEC_WS_041431BD___DWORD_), false );
			fProp( gField, _DEC_WS_7AB8987E_Stored_Value, fField.bAvailable ? CPeFormat::Hex( fField.ui64Value, fField.ui32Size * 2 ) : _DEC_WS_4B877D0E_Not_read__truncated_directory_, fField.bAvailable );
			fProp( gField, _DEC_WS_3EF5AD3F_Raw_Bytes, fField.bAvailable ? CPeFormat::HexBytes( fField.ui8Bytes, fField.ui32Size ) : CSecureWString(), true );
			fProp( gField, _DEC_WS_26BFA9CF_Interpretation, CSecureWString( fField.wsInterpretation ), false );
			if ( fField.vProblems.size() ) {
				CSecureWString swsNote;
				for ( auto & aProblem : fField.vProblems ) {
					if ( swsNote.size() ) { AppendCrLf( swsNote ); }
					swsNote += CSecureWString( aProblem );
				}
				gField.swsNote = swsNote;
				gField.crNote = fField.bAvailable ? cColors.crWarning : cColors.crBad;
			}
			vLeft.push_back( gField );
			CPePropertyGrid::MX_GROUP gRight;
			if ( fField.ui32Type == T::MX_T_VA ) {
				const T::MX_TARGET & tTarget = fField.tTarget;
				if ( !fField.ui64Value ) { fProp( gRight, _DEC_WS_41C32ACA_Target, _DEC_WS_576981D7_None__null_, false ); }
				else if ( !tTarget.bValid ) { fProp( gRight, _DEC_WS_41C32ACA_Target, _DEC_WS_9227317B_Outside_the_image_at_its_preferred_base, false ); }
				else {
					fProp( gRight, _DEC_WS_CE5239F7_Target_RVA, CPeFormat::Hex( tTarget.ui32Rva, 8 ) + (fField.bExclusive ? _DEC_WS_5C7BBFEF___exclusive_end_ : CSecureWString()), true );
					fProp( gRight, _DEC_WS_F6AF2FF3_Target_File_Offset, tTarget.bFile ? CPeFormat::Hex( tTarget.ui64Offset, 8 ) : _DEC_WS_DFA2AFF1_None, tTarget.bFile );
					fProp( gRight, _DEC_WS_91B201FC_Target_Section, SectionText( tTarget.sSection ), false );
					fProp( gRight, _DEC_WS_2D387ADC_File_Backed, tTarget.bFile ? _DEC_WS_4DAA7349_Yes : _DEC_WS_1E36765C_No__zero_filled_when_mapped_, false );
					if ( m_sSelField == T::MX_F_CALLBACKS ) { fProp( gRight, _DEC_WS_4B8B3121_Callbacks, CPeFormat::Dec( m_tTls.CallbackCount() ) + (m_tTls.Terminated() ? _DEC_WS_20F09D48____null_terminator : _DEC_WS_565D7D58___no_terminator_), false ); }
					if ( m_sSelField == T::MX_F_INDEX && m_tTls.IndexSymbol().size() ) { fProp( gRight, _DEC_WS_EB6433CF_Symbol, DisplayName( m_tTls.IndexSymbol() ), false ); }
				}
				fProp( gRight, _DEC_WS_0586E7ED_Base_Relocation, fRelocText( m_tTls.FieldRelocation( uint32_t( m_sSelField ) ) ), false );
				if ( fField.bExclusive ) {
					gRight.swsNote = _DEC_WS_F6559977_EndAddressOfRawData_is_one_past_the_last_template_byte__so_Follow_Address_is_not_offered_;
					gRight.crNote = cColors.crSubtle;
				}
			}
			else if ( fField.ui32Type == T::MX_T_BITFIELD ) {
				const uint32_t ui32Value = uint32_t( fField.ui64Value );
				const uint32_t ui32Code = (ui32Value >> 20) & 0xF;
				fProp( gRight, _DEC_WS_7E36DF46_Bits_23 + EnDash() + _DEC_WS_A9DF6DCD_20__alignment_, CPeFormat::Hex( ui32Code, 1 ) + _DEC_WS_968AF784____ + CSecureWString( T::AlignmentText( ui32Code ) ), false );
				fProp( gRight, _DEC_WS_7F9BF63A_Alignment_Constant, ui32Code && ui32Code <= 14 ? (_DEC_WS_75D357E3_IMAGE_SCN_ALIGN_ + CPeFormat::Dec( 1ULL << (ui32Code - 1) ) + _DEC_WS_46CD817E_BYTES) : CSecureWString(), true );
				const uint32_t ui32Reserved = m_tTls.ReservedBits();
				fProp( gRight, _DEC_WS_4D59AA45_Reserved_Bits, ui32Reserved ? CPeFormat::Hex( ui32Reserved, 8 ) : _DEC_WS_FE80F65D_None_set, ui32Reserved != 0 );
				CSecureWString swsBits;
				for ( uint32_t I = 0; I < 32 && ui32Reserved; ++I ) {
					if ( !(ui32Reserved & (1U << I)) ) { continue; }
					if ( swsBits.size() ) { swsBits += _DEC_WS_43865999___; }
					swsBits += CPeFormat::Dec( I );
				}
				if ( swsBits.size() ) { fProp( gRight, _DEC_WS_80B12C33_Set_Reserved_Bit_Numbers, swsBits, false ); }
				gRight.swsNote = _DEC_WS_93DB3037_0___default__1___1_byte__2___2_bytes_ + Ellipsis() + _DEC_WS_44E16376__0xE___8192_bytes__0xF_is_invalid_;
				gRight.crNote = ui32Reserved || ui32Code == 15 ? cColors.crWarning : cColors.crSubtle;
			}
			else {
				fProp( gRight, _DEC_WS_AEDFDC86_Zero_Fill, BytesShort( m_tTls.ZeroFill() ), false );
				fProp( gRight, _DEC_WS_1D2F2AF9_Initialized, BytesShort( m_tTls.TemplateSize() ), false );
				fProp( gRight, _DEC_WS_B2B9B841_Block_per_Thread, BytesShort( m_tTls.BlockSize() ), false );
				fProp( gRight, _DEC_WS_ADE0C357_File_Storage, _DEC_WS_6962F44D_None__the_loader_appends_zeros, false );
			}
			vRight.push_back( gRight );
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeTlsPage::UpdateButtons() {
		auto fEnable = []( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		const bool bPresent = m_tTls.Present();
		uint64_t ui64Off = 0;
		fEnable( m_pwDirectoryInHex, bPresent && m_tTls.DirectoryOffset( ui64Off ) );
		const T::MX_FIELD * pfStart = bPresent ? &m_tTls.Fields()[T::MX_F_START] : nullptr;
		const bool bTemplate = pfStart && m_tTls.TemplateSize() && pfStart->tTarget.bFile && m_tTls.TemplateFileBytes();
		fEnable( m_pwToolButtons[0], bTemplate );
		fEnable( m_pwToolButtons[1], bPresent && m_tTls.IndexTarget().bValid && m_tTls.IndexTarget().bFile );
		fEnable( m_pwButtons[0], bPresent && FieldFileOffset( m_sSelField, ui64Off ) );
		fEnable( m_pwButtons[1], bPresent && CanFollow( m_sSelField ) );
		const T::MX_CALLBACK * pcCb = (bPresent && m_sSelCallback < m_tTls.Callbacks().size()) ? &m_tTls.Callbacks()[m_sSelCallback] : nullptr;
		const bool bLive = pcCb && pcCb->ui32Status != T::MX_CS_TERMINATOR;
		fEnable( m_pwArrayInHex, bPresent && m_tTls.Callbacks().size() && m_tTls.Callbacks()[0].bSlotFile );
		fEnable( m_pwCallbackButtons[0], pcCb && pcCb->bSlotFile );
		fEnable( m_pwCallbackButtons[1], bLive && pcCb->tTarget.bFile );
		fEnable( m_pwCallbackButtons[2], bLive && pcCb->tTarget.bFile && m_tTls.SectionIsCode( pcCb->tTarget.sSection ) );
		fEnable( m_pwTemplateButtons[0], bTemplate );
		fEnable( m_pwTemplateButtons[1], bPresent && m_tTls.TemplateSize() && m_tTls.Template().size() );
		fEnable( m_pwTemplateButtons[2], bPresent && m_tTls.BlockSize() && m_tTls.BlockSize() <= T::MX_MAX_TEMPLATE );
		const T::MX_RELOC_ROW * prRow = (bPresent && m_sSelReloc < m_tTls.Relocations().size()) ? &m_tTls.Relocations()[m_sSelReloc] : nullptr;
		fEnable( m_pwRelocButtons[0], prRow && m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( prRow->ui32StorageRva, ui64Off ) );
		fEnable( m_pwRelocButtons[1], prRow && prRow->sEntry != SIZE_MAX );
	}

	/**
	 * Performs Follow Address for the selected field.
	 **/
	void CPeTlsPage::FollowAddress() {
		if ( !CanFollow( m_sSelField ) ) { return; }
		const T::MX_FIELD & fField = m_tTls.Fields()[m_sSelField];
		const uint32_t P = m_tTls.PointerSize();
		switch ( m_sSelField ) {
			case T::MX_F_START : {
				if ( !ShowRva( fField.tTarget.ui32Rva, std::max<uint64_t>( m_tTls.TemplateFileBytes(), 1 ), false ) && m_ptsTabs ) {
					m_ptsTabs->SetSelected( MX_IT_TEMPLATE, false );
					UpdateInspector();
					Layout();
				}
				break;
			}
			case T::MX_F_INDEX : {
				if ( !ShowRva( fField.tTarget.ui32Rva, 4, false ) && m_ptsTabs ) {
					m_ptsTabs->SetSelected( MX_IT_INDEX, false );
					UpdateInspector();
					Layout();
				}
				break;
			}
			case T::MX_F_CALLBACKS : {
				if ( m_ptsTabs && m_ptsTabs->Selected() != MX_IT_CALLBACKS ) {
					m_ptsTabs->SetSelected( MX_IT_CALLBACKS, false );
					UpdateInspector();
					Layout();
				}
				ShowRva( fField.tTarget.ui32Rva, std::max<uint64_t>( uint64_t( m_tTls.Callbacks().size() ) * P, P ), false );
				break;
			}
			default : {}
		}
	}

	/**
	 * Finds references to an RVA and shows them on the Field Details tab.
	 *
	 * \param _ui32Rva The RVA.
	 **/
	void CPeTlsPage::FindReferences( uint32_t _ui32Rva ) {
		HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		m_vReferences = m_tTls.FindReferences( _ui32Rva );
		::SetCursor( hOld );
		m_ui32ReferenceRva = _ui32Rva;
		m_bReferencesValid = true;
		m_sSelReference = SIZE_MAX;
		FillReferences();
		if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_DETAILS, false ); }
		UpdateInspector();
		Layout();
	}

	/**
	 * Selects bytes of the image in Deus Hex Machina.
	 *
	 * \param _ui32Rva The RVA.
	 * \param _ui64Size The number of bytes.
	 * \param _bDisassemble True to disassemble instead.
	 * \return Returns true if the bytes have a file offset.
	 **/
	bool CPeTlsPage::ShowRva( uint32_t _ui32Rva, uint64_t _ui64Size, bool _bDisassemble ) {
		uint64_t ui64Off = 0;
		if ( !m_ppoPeObject || !m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return false; }
		uint64_t ui64Size = std::max<uint64_t>( _ui64Size, 1 );
		const size_t sSect = m_tTls.ResolveRva( _ui32Rva ).sSection;
		if ( sSect < m_ppoPeObject->Sections().size() ) {
			const auto & aSect = m_ppoPeObject->Sections()[sSect];
			const uint64_t ui64RawEnd = uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData;
			if ( ui64Off < ui64RawEnd ) { ui64Size = std::max<uint64_t>( std::min( ui64Size, ui64RawEnd - ui64Off ), 1 ); }
		}
		if ( m_fOnAction ) { m_fOnAction( _bDisassemble ? MX_A_DISASSEMBLE : MX_A_RANGE_IN_HEX, ui64Off, ui64Size ); }
		return true;
	}

	/**
	 * Shows the context menu of the field list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeTlsPage::ListMenu( INT _iX, INT _iY ) {
		if ( !m_ptList || !m_ppoPeObject || !m_tTls.Present() ) { return false; }
		std::vector<uint32_t> vIds = m_ptList->SelectedIds();
		std::sort( vIds.begin(), vIds.end() );
		const auto & vFields = m_tTls.Fields();
		const T::MX_FIELD * pfField = m_sSelField < vFields.size() ? &vFields[m_sSelField] : nullptr;
		const T::MX_CALLBACK * pcCb = m_sSelCallback < m_tTls.Callbacks().size() ? &m_tTls.Callbacks()[m_sSelCallback] : nullptr;
		const bool bCbCode = pcCb && pcCb->ui32Status != T::MX_CS_TERMINATOR && pcCb->tTarget.bFile && m_tTls.SectionIsCode( pcCb->tTarget.sSection );
		size_t sSection = m_tTls.DirectorySection();
		if ( pfField && pfField->ui32Type == T::MX_T_VA && pfField->tTarget.bValid ) { sSection = pfField->tTarget.sSection; }
		const T::MX_RELOC_ROW * prRow = pfField ? m_tTls.FieldRelocation( uint32_t( m_sSelField ) ) : nullptr;
		bool bAny = false, bRaw = false, bTargetFile = false;
		for ( uint32_t ui32Id : vIds ) {
			if ( ui32Id >= vFields.size() ) { continue; }
			bAny = true;
			bRaw = bRaw || vFields[ui32Id].bAvailable;
			bTargetFile = bTargetFile || (vFields[ui32Id].ui32Type != T::MX_T_VA) || vFields[ui32Id].tTarget.bFile;
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		fItem( 1, _DEC_WS_59BAA5BB_Copy_Field__Name, bAny );
		fItem( 2, _DEC_WS_044EE3C9_Copy_Stored__Value, bRaw );
		fItem( 3, _DEC_WS_0E02BBB5_Copy__RVA, bAny );
		fItem( 4, _DEC_WS_E4B584D0_Copy__Preferred_VA, bAny );
		fItem( 5, _DEC_WS_6705F194_Copy__File_Offset, bTargetFile );
		fItem( 6, _DEC_WS_026EB90D_Copy_Ra_w_Bytes, bRaw );
		fItem( 7, _DEC_WS_789954D1_Copy_R_ow, bAny );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 8, _DEC_WS_69444995_Follow__Address, CanFollow( m_sSelField ) );
		fItem( 9, _DEC_WS_F6949386_Go_to_PE_S_tructure, true );
		fItem( 10, _DEC_WS_CEEF8CC8_Go_to_Se_ction, sSection != SIZE_MAX );
		fItem( 11, _DEC_WS_946FD2B6_Go_to_Re_location, prRow && prRow->sEntry != SIZE_MAX );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 12, _DEC_WS_579DE2E0__Disassemble_Callback, bCbCode );
		fItem( 13, _DEC_WS_4A0EB302_Find_Re_ferences, pfField != nullptr );
		fItem( 14, _DEC_WS_C8B15C45_E_xtract_Template + Ellipsis(), m_tTls.TemplateSize() && m_tTls.Template().size() );
		fItem( 15, _DEC_WS_BA02B20A__Export_Callback_List + Ellipsis(), m_tTls.Callbacks().size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptList->Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fJoin = [&]( const std::function<CSecureWString ( size_t, const T::MX_FIELD & )> &_fFunc ) {
			CSecureWString swsRet;
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id >= vFields.size() ) { continue; }
				const CSecureWString swsOne = _fFunc( ui32Id, vFields[ui32Id] );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
			}
			return swsRet;
		};
		const uint32_t ui32Dir = m_tTls.DirectoryRva();
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( []( size_t, const T::MX_FIELD &_fF ) { return CSecureWString( _fF.wsName ); } ) ); break; }
			case 2 : { CopyText( Wnd(), fJoin( []( size_t, const T::MX_FIELD &_fF ) { return _fF.bAvailable ? CPeFormat::Hex( _fF.ui64Value, _fF.ui32Size * 2 ) : CSecureWString(); } ) ); break; }
			case 3 : {
				CopyText( Wnd(), fJoin( [&]( size_t, const T::MX_FIELD &_fF ) {
					if ( _fF.ui32Type == T::MX_T_VA ) { return _fF.tTarget.bValid ? CPeFormat::Hex( _fF.tTarget.ui32Rva, 8 ) : CSecureWString(); }
					return CPeFormat::Hex( uint64_t( ui32Dir ) + _fF.ui32Offset, 8 );
				} ) );
				break;
			}
			case 4 : {
				CopyText( Wnd(), fJoin( [&]( size_t, const T::MX_FIELD &_fF ) {
					if ( _fF.ui32Type == T::MX_T_VA ) { return _fF.bAvailable ? VaText( _fF.ui64Value ) : CSecureWString(); }
					return VaText( m_tTls.ImageBase() + ui32Dir + _fF.ui32Offset );
				} ) );
				break;
			}
			case 5 : {
				CopyText( Wnd(), fJoin( [&]( size_t _sIdx, const T::MX_FIELD &_fF ) {
					if ( _fF.ui32Type == T::MX_T_VA ) { return _fF.tTarget.bFile ? CPeFormat::Hex( _fF.tTarget.ui64Offset, 8 ) : CSecureWString(); }
					uint64_t ui64Off = 0;
					return FieldFileOffset( _sIdx, ui64Off ) ? CPeFormat::Hex( ui64Off, 8 ) : CSecureWString();
				} ) );
				break;
			}
			case 6 : { CopyText( Wnd(), fJoin( []( size_t, const T::MX_FIELD &_fF ) { return _fF.bAvailable ? CPeFormat::HexBytes( _fF.ui8Bytes, _fF.ui32Size ) : CSecureWString(); } ) ); break; }
			case 7 : { CopyText( Wnd(), m_ptList->SelectedText() ); break; }
			case 8 : { FollowAddress(); break; }
			case 9 : {
				if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, uint64_t( m_ppoPeObject->DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_TLS ) * 8, 0 ); }
				break;
			}
			case 10 : { if ( m_fOnAction && sSection != SIZE_MAX ) { m_fOnAction( MX_A_GO_TO_SECTION, sSection, 0 ); } break; }
			case 11 : { if ( m_fOnAction && prRow ) { m_fOnAction( MX_A_GO_TO_RELOCATION, prRow->ui32StorageRva, 0 ); } break; }
			case 12 : { if ( pcCb ) { ShowRva( pcCb->tTarget.ui32Rva, 64, true ); } break; }
			case 13 : {
				if ( !pfField ) { break; }
				const bool bTarget = pfField->ui32Type == T::MX_T_VA && pfField->tTarget.bValid && !pfField->bExclusive;
				FindReferences( bTarget ? pfField->tTarget.ui32Rva : ui32Dir );
				break;
			}
			case 14 : { SaveTemplate( false ); break; }
			case 15 : { ExportCallbacks(); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Shows the context menu of the callback list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeTlsPage::CallbackMenu( INT _iX, INT _iY ) {
		if ( !m_ptCallbacks || !m_ppoPeObject ) { return false; }
		std::vector<uint32_t> vIds = m_ptCallbacks->SelectedIds();
		std::sort( vIds.begin(), vIds.end() );
		const auto & vCbs = m_tTls.Callbacks();
		const T::MX_CALLBACK * pcCb = m_sSelCallback < vCbs.size() ? &vCbs[m_sSelCallback] : nullptr;
		const bool bLive = pcCb && pcCb->ui32Status != T::MX_CS_TERMINATOR;
		const T::MX_RELOC_ROW * prRow = pcCb ? m_tTls.CallbackRelocation( m_sSelCallback ) : nullptr;
		bool bAnyLive = false, bSym = false;
		for ( uint32_t ui32Id : vIds ) {
			if ( ui32Id >= vCbs.size() ) { continue; }
			bAnyLive = bAnyLive || vCbs[ui32Id].ui32Status != T::MX_CS_TERMINATOR;
			bSym = bSym || vCbs[ui32Id].sSymbol.size();
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		fItem( 1, _DEC_WS_1093D383_Copy__Callback_Address, bAnyLive );
		fItem( 2, _DEC_WS_C9A13EAC_Copy__Slot_Address, vIds.size() != 0 );
		fItem( 3, _DEC_WS_BF4FAEE5_Copy_S_ymbol, bSym );
		fItem( 4, _DEC_WS_789954D1_Copy_R_ow, vIds.size() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 5, _DEC_WS_60A9856E_S_lot_in_Hex, pcCb && pcCb->bSlotFile );
		fItem( 6, _DEC_WS_3A9F91AA_Callback_in__Hex, bLive && pcCb->tTarget.bFile );
		fItem( 7, _DEC_WS_579DE2E0__Disassemble_Callback, bLive && pcCb->tTarget.bFile && m_tTls.SectionIsCode( pcCb->tTarget.sSection ) );
		fItem( 8, _DEC_WS_CEEF8CC8_Go_to_Se_ction, bLive && pcCb->tTarget.sSection != SIZE_MAX );
		fItem( 9, _DEC_WS_946FD2B6_Go_to_Re_location, prRow && prRow->sEntry != SIZE_MAX );
		fItem( 10, _DEC_WS_4A0EB302_Find_Re_ferences, bLive && pcCb->tTarget.bValid );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 11, _DEC_WS_BA02B20A__Export_Callback_List + Ellipsis(), vCbs.size() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rList = {};
			::GetWindowRect( m_ptCallbacks->Wnd(), &rList );
			_iX = rList.left + Scale( 24 );
			_iY = rList.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		auto fJoin = [&]( const std::function<CSecureWString ( const T::MX_CALLBACK & )> &_fFunc ) {
			CSecureWString swsRet;
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id >= vCbs.size() ) { continue; }
				const CSecureWString swsOne = _fFunc( vCbs[ui32Id] );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
			}
			return swsRet;
		};
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( [&]( const T::MX_CALLBACK &_cC ) { return _cC.ui32Status == T::MX_CS_TERMINATOR ? CSecureWString() : StoredAddressText( _cC.ui64Value, _cC.tTarget ); } ) ); break; }
			case 2 : { CopyText( Wnd(), fJoin( [&]( const T::MX_CALLBACK &_cC ) { return AddressText( _cC.ui32SlotRva ); } ) ); break; }
			case 3 : { CopyText( Wnd(), fJoin( []( const T::MX_CALLBACK &_cC ) { return DisplayName( _cC.sSymbol ); } ) ); break; }
			case 4 : { CopyText( Wnd(), m_ptCallbacks->SelectedText() ); break; }
			case 5 : { Command( BN_CLICKED, MX_CI_SLOT_IN_HEX, nullptr ); break; }
			case 6 : { Command( BN_CLICKED, MX_CI_CALLBACK_IN_HEX, nullptr ); break; }
			case 7 : { Command( BN_CLICKED, MX_CI_DISASSEMBLE, nullptr ); break; }
			case 8 : { if ( m_fOnAction && pcCb ) { m_fOnAction( MX_A_GO_TO_SECTION, pcCb->tTarget.sSection, 0 ); } break; }
			case 9 : { if ( m_fOnAction && prRow ) { m_fOnAction( MX_A_GO_TO_RELOCATION, prRow->ui32StorageRva, 0 ); } break; }
			case 10 : { if ( pcCb ) { FindReferences( pcCb->tTarget.ui32Rva ); } break; }
			case 11 : { ExportCallbacks(); break; }
			default : {}
		}
		return true;
	}

	/**
	 * Saves the template or the initial TLS block.
	 *
	 * \param _bBlock True to append the zero fill.
	 **/
	void CPeTlsPage::SaveTemplate( bool _bBlock ) {
		if ( !m_ppoPeObject || !m_tTls.Present() ) { return; }
		std::vector<uint8_t> vData( m_tTls.Template() );
		if ( _bBlock ) {
			if ( m_tTls.BlockSize() > T::MX_MAX_TEMPLATE ) { return; }
			vData.resize( size_t( m_tTls.BlockSize() ), 0 );
		}
		if ( vData.empty() ) { return; }
		std::wstring wsBase = m_ppoPeObject->GetPath();
		const size_t sSlash = wsBase.find_last_of( std::wstring( { L'\\', L'/' } ) );
		if ( sSlash != std::wstring::npos ) { wsBase = wsBase.substr( sSlash + 1 ); }
		const size_t sDot = wsBase.find_last_of( L'.' );
		if ( sDot != std::wstring::npos ) { wsBase = wsBase.substr( 0, sDot ); }
		if ( SaveBytes( wsBase + (_bBlock ? _DEC_WS_E4FF8235__tls_block : _DEC_WS_1EDB6A64__tls_template), vData.data(), vData.size() ) && !_bBlock && m_tTls.TemplateFileBytes() < m_tTls.TemplateSize() ) {
			m_swsMessage += _DEC_WS_EF331695___ + CPeFormat::Dec( m_tTls.TemplateSize() - m_tTls.TemplateFileBytes() ) + _DEC_WS_479E9B2D__bytes_beyond_the_raw_data_were_written_as_zeros_;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
	}

	/**
	 * Writes bytes to a file chosen by the user.
	 *
	 * \param _wsDefault The suggested file name.
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if the file was written.
	 **/
	bool CPeTlsPage::SaveBytes( const std::wstring &_wsDefault, const uint8_t * _pui8Data, size_t _sSize ) {
		std::wstring wsFilter;
		auto fAdd = [&]( const std::wstring &_wsText ) {
			wsFilter += _wsText;
			wsFilter.push_back( L'\0' );
		};
		fAdd( _DEC_WS_BCBA3138_Binary_data____bin_ );
		fAdd( _DEC_WS_58D89B4A___bin );
		fAdd( _DEC_WS_C2547134_All_files______ );
		fAdd( _DEC_WS_1A27DADE____ );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsDefault = _wsDefault + _DEC_WS_34CF84EE__bin;
		std::copy( wsDefault.begin(), wsDefault.begin() + std::min<size_t>( wsDefault.size(), 0x7FFF ), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return false; }
		const std::wstring wsPath = ofnFile.lpstrFile;
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = _sSize == 0 || (::WriteFile( hFile, _pui8Data, DWORD( _sSize ), &dwWritten, NULL ) && dwWritten == _sSize);
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		m_bMessageError = !bOk;
		m_swsMessage = bOk ? (_DEC_WS_A53DFDE7_Saved_ + CPeFormat::Dec( _sSize ) + _DEC_WS_B9F080E3__bytes_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) : (_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
		return bOk;
	}

	/**
	 * Exports the callback list to a file.
	 **/
	void CPeTlsPage::ExportCallbacks() {
		const auto & vCbs = m_tTls.Callbacks();
		if ( vCbs.empty() ) { return; }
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
		fAdd( _DEC_WS_66375CCD_Plain_text____txt_ );
		fAdd( _DEC_WS_EEC89EE2___txt );
		wsFilter.push_back( L'\0' );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsDefault = _DEC_WS_AE9AB8F7_TlsCallbacks;
		std::copy( wsDefault.begin(), wsDefault.end(), wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.nFilterIndex = 1;
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return; }
		const uint32_t ui32Format = std::min<uint32_t>( ofnFile.nFilterIndex ? ofnFile.nFilterIndex - 1 : 0, MX_EF_TEXT );
		std::wstring wsPath = ofnFile.lpstrFile;
		const CSecureWString swsExt[4] = { _DEC_WS_964C8C54__csv, _DEC_WS_8F2539A1__tsv, _DEC_WS_F2909C21__json, _DEC_WS_82DF8146__txt };
		size_t sNameStart = 0;
		for ( size_t I = 0; I < wsPath.size(); ++I ) {
			if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sNameStart = I + 1; }
		}
		if ( wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += swsExt[ui32Format]; }

		constexpr size_t sCols = 10;
		const CSecureWString swsTitles[sCols] = { _DEC_WS_41B24805_Index, _DEC_WS_255D2869_Slot_RVA, _DEC_WS_A35E5A51_Slot_File_Offset, _DEC_WS_1F585790_Callback_VA, _DEC_WS_214379D2_Callback_RVA, _DEC_WS_613CB788_Callback_File_Offset,
			_DEC_WS_E2CE4373_Section, _DEC_WS_EB6433CF_Symbol, _DEC_WS_7CAC602A_Status, _DEC_WS_7323AC4A_Relocation };
		const CSecureWString swsKeys[sCols] = { _DEC_WS_80736701_index, _DEC_WS_EC0D78DE_slotRva, _DEC_WS_150BA61F_slotFileOffset, _DEC_WS_033BF61B_callbackVa, _DEC_WS_605B6013_callbackRva, _DEC_WS_4798EB4A_callbackFileOffset,
			_DEC_WS_2D737AEF_section, _DEC_WS_ECC836F9_symbol, _DEC_WS_7B00651C_status, _DEC_WS_3C7EAF9A_relocation };
		auto fCells = [&]( size_t _sIdx ) {
			const T::MX_CALLBACK & cCb = vCbs[_sIdx];
			const bool bTerm = cCb.ui32Status == T::MX_CS_TERMINATOR;
			const T::MX_RELOC_ROW * prRow = m_tTls.CallbackRelocation( _sIdx );
			std::vector<CSecureWString> vCells = {
				CPeFormat::Dec( _sIdx ), CPeFormat::Hex( cCb.ui32SlotRva, 8 ), cCb.bSlotFile ? CPeFormat::Hex( cCb.ui64SlotOffset, 8 ) : CSecureWString(),
				VaText( cCb.ui64Value ), (!bTerm && cCb.tTarget.bValid) ? CPeFormat::Hex( cCb.tTarget.ui32Rva, 8 ) : CSecureWString(),
				(!bTerm && cCb.tTarget.bFile) ? CPeFormat::Hex( cCb.tTarget.ui64Offset, 8 ) : CSecureWString(),
				bTerm ? CSecureWString() : CSecureWString( m_tTls.SectionName( cCb.tTarget.sSection ) ), DisplayName( cCb.sSymbol ),
				CSecureWString( T::CallbackStatusName( cCb.ui32Status ) ), prRow ? (prRow->wsType.size() ? CSecureWString( prRow->wsType ) : CSecureWString( T::RelocStatusName( prRow->ui32Status ) )) : CSecureWString() };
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
		if ( ui32Format == MX_EF_JSON ) {
			wsOut.push_back( L'[' );
			fNewLine();
			for ( size_t I = 0; I < vCbs.size(); ++I ) {
				const std::vector<CSecureWString> vCells = fCells( I );
				wsOut += _DEC_WS_955F13E4____;
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut += _DEC_WS_43865999___; }
					fJson( swsKeys[J] );
					wsOut += _DEC_WS_5F1EEC4E___;
					if ( J == 0 ) { wsOut += vCells[J]; }
					else if ( vCells[J].empty() ) { wsOut += _DEC_WS_25CBFC4F_null; }
					else { fJson( vCells[J] ); }
				}
				wsOut.push_back( L'}' );
				if ( I + 1 < vCbs.size() ) { wsOut.push_back( L',' ); }
				fNewLine();
			}
			wsOut.push_back( L']' );
			fNewLine();
		}
		else if ( ui32Format == MX_EF_TEXT ) {
			for ( size_t I = 0; I < vCbs.size(); ++I ) {
				const std::vector<CSecureWString> vCells = fCells( I );
				wsOut += _DEC_WS_B9E9316F_Callback_ + vCells[0] + _DEC_WS_EF331695___ + vCells[3];
				fNewLine();
				for ( size_t J = 1; J < sCols; ++J ) {
					if ( J == 3 || vCells[J].empty() ) { continue; }
					wsOut += _DEC_WS_17D132A8_____ + swsTitles[J] + _DEC_WS_5F1EEC4E___ + vCells[J];
					fNewLine();
				}
			}
		}
		else {
			const wchar_t wcSep = ui32Format == MX_EF_CSV ? L',' : L'\t';
			for ( size_t J = 0; J < sCols; ++J ) {
				if ( J ) { wsOut.push_back( wcSep ); }
				if ( ui32Format == MX_EF_CSV ) { fCsv( swsTitles[J] ); }
				else { wsOut += swsTitles[J]; }
			}
			fNewLine();
			for ( size_t I = 0; I < vCbs.size(); ++I ) {
				const std::vector<CSecureWString> vCells = fCells( I );
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut.push_back( wcSep ); }
					if ( ui32Format == MX_EF_CSV ) { fCsv( vCells[J] ); }
					else {
						CSecureWString swsCell = vCells[J];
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
		if ( ui32Format != MX_EF_JSON ) {
			sUtf8.push_back( char( 0xEF ) );
			sUtf8.push_back( char( 0xBB ) );
			sUtf8.push_back( char( 0xBF ) );
		}
		if ( wsOut.size() ) {
			const int iLen = ::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( wsOut.size() ), NULL, 0, NULL, NULL );
			if ( iLen > 0 ) {
				const size_t sStart = sUtf8.size();
				sUtf8.resize( sStart + size_t( iLen ) );
				::WideCharToMultiByte( CP_UTF8, 0, wsOut.data(), int( wsOut.size() ), sUtf8.data() + sStart, iLen, NULL, NULL );
			}
		}
		bool bOk = false;
		HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE ) {
			DWORD dwWritten = 0;
			bOk = ::WriteFile( hFile, sUtf8.data(), DWORD( sUtf8.size() ), &dwWritten, NULL ) && dwWritten == sUtf8.size();
			::CloseHandle( hFile );
			if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
		}
		m_bMessageError = !bOk;
		m_swsMessage = bOk ? (_DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( vCbs.size() ) + (vCbs.size() == 1 ? _DEC_WS_762109CC__array_element_to_ : _DEC_WS_27865262__array_elements_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) :
			(_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the cells of a field row.
	 *
	 * \param _sField The field (CPeTls::MX_FIELD_ID).
	 * \return Returns the cells in column order.
	 **/
	std::vector<CSecureWString> CPeTlsPage::FieldCells( size_t _sField ) const {
		const T::MX_FIELD & fField = m_tTls.Fields()[_sField];
		CSecureWString swsValue;
		if ( !fField.bAvailable ) { swsValue = _DEC_WS_F7C9644B_Truncated; }
		else if ( fField.ui32Type == T::MX_T_VA ) { swsValue = fField.ui64Value ? StoredAddressText( fField.ui64Value, fField.tTarget ) : _DEC_WS_135E11FB_NULL; }
		else if ( fField.ui32Type == T::MX_T_SIZE ) { swsValue = CPeFormat::Dec( fField.ui64Value ) + (fField.ui64Value == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes); }
		else { swsValue = CPeFormat::Hex( fField.ui64Value, 8 ); }
		CSecureWString swsDesc = CSecureWString( fField.wsDescription );
		if ( _sField == T::MX_F_CHARACTERISTICS && fField.bAvailable ) {
			const uint32_t ui32Code = (uint32_t( fField.ui64Value ) >> 20) & 0xF;
			swsDesc = ui32Code ? (ui32Code <= 14 ? (CPeFormat::Dec( 1ULL << (ui32Code - 1) ) + _DEC_WS_709FFB4E__byte_alignment) : _DEC_WS_9D8DD21D_Invalid_alignment) : _DEC_WS_944DDA14_Default_alignment;
			if ( m_tTls.ReservedBits() ) { swsDesc += _DEC_WS_85572119___reserved_bits_set; }
		}
		return { _DEC_WS_7EBE16CD__ + CPeFormat::Hex( fField.ui32Offset, 2 ), CSecureWString( fField.wsName ), swsValue, CPeFormat::Dec( fField.ui32Size ) + _DEC_WS_4C8F16E1__B, CSecureWString( T::TypeName( fField.ui32Type ) ), swsDesc };
	}

	/**
	 * Gets the cells of a callback row.
	 *
	 * \param _sCallback The callback-array element.
	 * \return Returns the cells in column order.
	 **/
	std::vector<CSecureWString> CPeTlsPage::CallbackCells( size_t _sCallback ) const {
		const T::MX_CALLBACK & cCb = m_tTls.Callbacks()[_sCallback];
		CSecureWString swsIndex = CPeFormat::Dec( _sCallback );
		if ( swsIndex.size() < 2 ) { swsIndex.insert( swsIndex.begin(), L'0' ); }
		if ( cCb.ui32Status == T::MX_CS_TERMINATOR ) { return { swsIndex, AddressText( cCb.ui32SlotRva ), _DEC_WS_135E11FB_NULL, CPeFormat::Dash(), _DEC_WS_AF866204_NULL_terminator, _DEC_WS_C460914B_Terminator }; }
		CSecureWString swsStatus;
		switch ( cCb.ui32Status ) {
			case T::MX_CS_EXECUTABLE : { swsStatus = CheckMark() + _DEC_WS_97428F9C__Executable; break; }
			case T::MX_CS_NOT_EXECUTABLE : { swsStatus = CautionMark() + _DEC_WS_68631748__Not_executable; break; }
			default : { swsStatus = CrossMark() + _DEC_WS_1012A007__Outside_image; }
		}
		return { swsIndex, AddressText( cCb.ui32SlotRva ), StoredAddressText( cCb.ui64Value, cCb.tTarget ), SectionText( cCb.tTarget.sSection ),
			cCb.sSymbol.size() ? DisplayName( cCb.sSymbol ) : CPeFormat::Dash(), swsStatus };
	}

	/**
	 * Formats a stored VA for the current address mode.
	 *
	 * \param _ui64Va The VA.
	 * \param _tTarget Its target.
	 * \return Returns the address.
	 **/
	CSecureWString CPeTlsPage::StoredAddressText( uint64_t _ui64Va, const CPeTls::MX_TARGET &_tTarget ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_RVA : { return _tTarget.bValid ? CPeFormat::Hex( _tTarget.ui32Rva, 8 ) : (VaText( _ui64Va ) + _DEC_WS_5F6C0FB5___outside_); }
			case MX_AM_FILE_OFFSET : {
				if ( _tTarget.bFile ) { return CPeFormat::Hex( _tTarget.ui64Offset, 8 ); }
				return _tTarget.bValid ? (CPeFormat::Dash() + _DEC_WS_D296659E___not_in_file_) : (VaText( _ui64Va ) + _DEC_WS_5F6C0FB5___outside_);
			}
			default : { return VaText( _ui64Va ); }
		}
	}

	/**
	 * Formats an RVA for the current address mode.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
	 **/
	CSecureWString CPeTlsPage::AddressText( uint32_t _ui32Rva ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_RVA : { return CPeFormat::Hex( _ui32Rva, 8 ); }
			case MX_AM_FILE_OFFSET : {
				uint64_t ui64Off = 0;
				return (m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off )) ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash();
			}
			default : { return VaText( m_tTls.ImageBase() + _ui32Rva ); }
		}
	}

	/**
	 * Formats a VA with the pointer width.
	 *
	 * \param _ui64Va The VA.
	 * \return Returns the text.
	 **/
	CSecureWString CPeTlsPage::VaText( uint64_t _ui64Va ) const {
		return CPeFormat::Hex( _ui64Va, m_tTls.Is64() ? 16 : 8 );
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section.
	 * \return Returns the name, or a dash.
	 **/
	CSecureWString CPeTlsPage::SectionText( size_t _sSection ) const {
		const std::wstring wsName = m_tTls.SectionName( _sSection );
		return wsName.size() ? CSecureWString( wsName ) : CPeFormat::Dash();
	}

	/**
	 * Gets the file offset of a field.
	 *
	 * \param _sField The field (CPeTls::MX_FIELD_ID).
	 * \param _ui64Offset Receives the file offset.
	 * \return Returns true if the field has a file offset.
	 **/
	bool CPeTlsPage::FieldFileOffset( size_t _sField, uint64_t &_ui64Offset ) const {
		if ( _sField >= m_tTls.Fields().size() || !m_tTls.Fields()[_sField].bAvailable || !m_ppoPeObject ) { return false; }
		return m_ppoPeObject->RvaToFileOffset( uint64_t( m_tTls.DirectoryRva() ) + m_tTls.Fields()[_sField].ui32Offset, _ui64Offset );
	}

	/**
	 * Determines whether a field can be followed.
	 *
	 * \param _sField The field (CPeTls::MX_FIELD_ID).
	 * \return Returns true for a nonzero VA inside the image, except EndAddressOfRawData.
	 **/
	bool CPeTlsPage::CanFollow( size_t _sField ) const {
		if ( _sField >= m_tTls.Fields().size() ) { return false; }
		const T::MX_FIELD & fField = m_tTls.Fields()[_sField];
		return fField.bAvailable && fField.ui32Type == T::MX_T_VA && !fField.bExclusive && fField.ui64Value && fField.tTarget.bValid;
	}

	/**
	 * Gets the display name of a symbol.
	 *
	 * \param _sName The raw name.
	 * \return Returns the demangled name, or the raw name.
	 **/
	CSecureWString CPeTlsPage::DisplayName( const std::string &_sName ) {
		if ( _sName.empty() ) { return CSecureWString(); }
		std::string sDemangled;
		if ( CDemangler::IsMangled( _sName ) && CDemangler::Demangle( _sName, sDemangled ) && sDemangled.size() ) { return CPeFormat::Wide( sDemangled ); }
		return CPeFormat::Wide( _sName );
	}

	/**
	 * Gets the text of a size in bytes.
	 *
	 * \param _ui64Bytes The size.
	 * \return Returns the size with its unit.
	 **/
	CSecureWString CPeTlsPage::BytesText( uint64_t _ui64Bytes ) {
		return CPeFormat::Dec( _ui64Bytes ) + (_ui64Bytes == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes);
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeTlsPage::ContentWidth() const {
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
	int CPeTlsPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( m_vSummary.empty() ) { return iY; }
		auto fLine = [&]( const std::vector<std::pair<CSecureWString, CSecureWString>> &_vParts, MX_FONTS _fValue, COLORREF _crLabel ) {
			int iX = iMargin;
			const int iH = std::max( iSmallH, FontHeight( _fValue ) + Scale( 2 ) );
			for ( auto & aPart : _vParts ) {
				const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
				const int iValW = TextWidth( _hDc, aPart.second.c_str(), _fValue );
				if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
					iX = iMargin;
					iY += iH + Scale( 6 );
				}
				if ( _bDraw ) {
					const int iDy = iY - m_iScrollY;
					Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iH ), MX_F_SMALL, _crLabel, uiLine );
					Text( _hDc, aPart.second.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iH ), _fValue, cColors.crText, uiLine );
				}
				iX += iLabW + Scale( 5 ) + iValW + Scale( 20 );
			}
			iY += iH;
		};
		fLine( m_vSummary, MX_F_MONO, cColors.crSubtle );
		iY += Scale( 10 );
		if ( _bDraw ) {
			LSW_RECT rLine( iMargin, iY - m_iScrollY, iMargin + iWidth, iY - m_iScrollY + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		}
		iY += Scale( 10 );
		fLine( m_vAllocation, MX_F_BOLD, cColors.crText );
		return iY;
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeTlsPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	 * Draws the control.
	 **/
	void CPeTlsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_2309D46F_Thread_Local_Storage__TLS_;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		if ( m_ppoPeObject ) {
			CSecureWString swsArch;
			switch ( m_ppoPeObject->CoffHeader().Machine ) {
				case 0x8664 : { swsArch = _DEC_WS_15F446D8_AMD64; break; }
				case 0x014C : { swsArch = _DEC_WS_BC40137E_IA_32; break; }
				case 0xAA64 : { swsArch = _DEC_WS_125F3A9E_ARM64; break; }
				case 0xA641 : { swsArch = _DEC_WS_0ACCD5EC_ARM64EC; break; }
				case 0xA64E : { swsArch = _DEC_WS_A017D732_ARM64X; break; }
				case 0x01C4 : { swsArch = _DEC_WS_7945F261_ARMv7__Thumb_2_; break; }
				case 0x0200 : { swsArch = _DEC_WS_2854420E_IA_64; break; }
				default : { swsArch = CPeFormat::Hex( m_ppoPeObject->CoffHeader().Machine, 4 ); }
			}
			const CSecureWString swsChip = (m_tTls.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + CPeFormat::Dot() + swsArch;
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
			const CSecureWString swsHead = _DEC_WS_CBBFFAB5_No_TLS_directory;
			const CSecureWString swsBody = _DEC_WS_A2F14237_This_image_has_no_IMAGE_DIRECTORY_ENTRY_TLS__so_the_loader_allocates_no_per_thread_TLS_block_and_calls_no_TLS_callbacks_for_it___Thread_local_variables____declspec_thread__or_thread_local__would_require_one_;
			LSW_RECT rHead( m_rMessageCard.left + iPad, fY( m_rMessageCard.top + iPad ), m_rMessageCard.right - iPad, fY( m_rMessageCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 6 ), rHead.right, fY( m_rMessageCard.bottom - iPad ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		if ( !m_tTls.Present() ) { return; }
		fCard( m_rToolbarCard, cColors.crBack );
		fCard( m_rListCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );
		{
			LSW_RECT rLabel( m_ptAddressLabel.x, fY( m_ptAddressLabel.y ), m_ptAddressLabel.x + Scale( 140 ), fY( m_ptAddressLabel.y ) + m_iCtrlH );
			Text( _hDc, _DEC_WS_AFE84ACB_Addresses_.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			const CSecureWString swsLeft = CPeFormat::Dec( m_tTls.Fields().size() ) + _DEC_WS_9DF6A4C9__fields + CPeFormat::Dot() + (m_tTls.Is64() ? _DEC_WS_9C095301_IMAGE_TLS_DIRECTORY64 : _DEC_WS_081D0271_IMAGE_TLS_DIRECTORY32) +
				CPeFormat::Dot() + CPeFormat::Dec( m_tTls.StructureSize() ) + _DEC_WS_4C8F16E1__B;
			const CSecureWString swsRight = m_swsMessage.size() ? m_swsMessage : _DEC_WS_05BDEF53_Stored_addresses_are_VAs;
			const int iLeftW = TextWidth( _hDc, swsLeft.c_str(), MX_F_SMALL );
			Text( _hDc, swsLeft.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, uiLine );
			LSW_RECT rRight = rFoot;
			rRight.left = std::min<LONG>( rFoot.right, rFoot.left + iLeftW + Scale( 16 ) );
			Text( _hDc, swsRight.c_str(), rRight, MX_F_SMALL, m_swsMessage.empty() ? cColors.crSubtle : (m_bMessageError ? cColors.crWarning : cColors.crGood), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
		}
		const T::MX_FIELD * pfField = m_sSelField < m_tTls.Fields().size() ? &m_tTls.Fields()[m_sSelField] : nullptr;
		{
			const int iTop = fY( m_iInspectorHeadY );
			const CSecureWString swsHead = pfField ? (CSecureWString( pfField->wsName ) + CPeFormat::Dot() + CPeFormat::Hex( pfField->ui32Offset, 2 )) : _DEC_WS_5AD3F574_No_field_selected;
			const POINT ptButton = fTop( m_pwButtons[0] );
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, std::max<LONG>( m_rInspectorCard.left + iPad, ptButton.x - Scale( 12 ) ), iTop + iButtonH );
			Text( _hDc, swsHead.c_str(), rHead, pfField ? MX_F_BOLD : MX_F_NORMAL, pfField ? cColors.crText : cColors.crSubtle, uiLine );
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
		auto fNotes = [&]( const std::vector<std::pair<CSecureWString, COLORREF>> &_vLines ) {
			int iY = m_iNoteY;
			for ( size_t I = 0; I < _vLines.size() && int( I ) < std::max( m_iNoteLines, 1 ); ++I ) {
				if ( _vLines[I].first.size() ) { Text( _hDc, _vLines[I].first.c_str(), LSW_RECT( iLeft, fY( iY ), iRight, fY( iY ) + iSmallH + Scale( 2 ) ), MX_F_SMALL, _vLines[I].second, uiLine ); }
				iY += iSmallH + Scale( 3 );
			}
		};
		auto fTabLabel = [&]( const POINT &_ptPos, const CSecureWString &_swsText ) {
			LSW_RECT rLabel( _ptPos.x, fY( _ptPos.y ), _ptPos.x + Scale( 140 ), fY( _ptPos.y ) + m_iCtrlH );
			Text( _hDc, _swsText.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		};
		const uint32_t P = m_tTls.PointerSize();
		if ( sTab == MX_IT_CALLBACKS ) {
			const T::MX_FIELD & fCb = m_tTls.Fields()[T::MX_F_CALLBACKS];
			struct MX_PART {
				CSecureWString											swsLabel;
				CSecureWString											swsValue;
				COLORREF												crValue;
				MX_FONTS												fFont;
			};
			std::vector<MX_PART> vParts;
			if ( !fCb.bAvailable || !fCb.ui64Value ) { vParts.push_back( { _DEC_WS_45B1FB6A_Callback_array_, _DEC_WS_3C8D96EA_None__AddressOfCallBacks_is_null_, cColors.crSubtle, MX_F_SMALL } ); }
			else {
				vParts.push_back( { _DEC_WS_61CD6F31_Callback_array, StoredAddressText( fCb.ui64Value, fCb.tTarget ), cColors.crText, MX_F_MONO } );
				vParts.push_back( { _DEC_WS_B47BB67C_Array_size, BytesShort( uint64_t( m_tTls.Callbacks().size() ) * P ), cColors.crText, MX_F_BOLD } );
				vParts.push_back( { _DEC_WS_BBA854F4_Pointer_width, BytesShort( P ), cColors.crText, MX_F_BOLD } );
				if ( m_tTls.Terminated() ) { vParts.push_back( { CSecureWString(), CheckMark() + _DEC_WS_2055A9C2__Null_terminated, cColors.crGood, MX_F_SMALL } ); }
				else { vParts.push_back( { CSecureWString(), CrossMark() + _DEC_WS_0C74EABC__No_terminator_found, cColors.crBad, MX_F_SMALL } ); }
			}
			int iX = iLeft;
			const int iY = fY( m_iTabHeadY );
			const int iH = FontHeight( MX_F_NORMAL );
			for ( auto & aPart : vParts ) {
				if ( aPart.swsLabel.size() ) {
					const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
					Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iY, std::min( iX + iLabW, iRight ), iY + iH ), MX_F_SMALL, cColors.crSubtle, uiLine );
					iX += iLabW + Scale( 5 );
				}
				const int iValW = TextWidth( _hDc, aPart.swsValue.c_str(), aPart.fFont );
				if ( iX < iRight ) { Text( _hDc, aPart.swsValue.c_str(), LSW_RECT( iX, iY, std::min( iX + iValW, iRight ), iY + iH ), aPart.fFont, aPart.crValue, uiLine ); }
				iX += iValW + Scale( 18 );
			}
			std::vector<std::pair<CSecureWString, COLORREF>> vNotes;
			vNotes.push_back( { _DEC_WS_24970D22_Array_order_is_preserved___Callback_event_handling_is_determined_by_the_code__not_by_the_directory_, cColors.crSubtle } );
			vNotes.push_back( { _DEC_WS_99B264ED_Reason_codes__0_DLL_PROCESS_DETACH + CPeFormat::Dot() + _DEC_WS_7D315DEF_1_DLL_PROCESS_ATTACH + CPeFormat::Dot() + _DEC_WS_16F29C0A_2_DLL_THREAD_ATTACH + CPeFormat::Dot() + _DEC_WS_CC5D33D3_3_DLL_THREAD_DETACH, cColors.crSubtle } );
			const T::MX_CHECK & cTerm = m_tTls.Check( T::MX_C_TERMINATOR );
			if ( cTerm.ui32Result == T::MX_R_FAIL ) { vNotes.push_back( { CSecureWString( cTerm.wsDetails ), cColors.crBad } ); }
			else if ( m_tTls.Check( T::MX_C_CALLBACK_RANGE ).ui32Result == T::MX_R_FAIL ) { vNotes.push_back( { CSecureWString( m_tTls.Check( T::MX_C_CALLBACK_RANGE ).wsDetails ), cColors.crBad } ); }
			else if ( m_tTls.Check( T::MX_C_CALLBACK_EXECUTABLE ).ui32Result == T::MX_R_WARNING ) { vNotes.push_back( { CSecureWString( m_tTls.Check( T::MX_C_CALLBACK_EXECUTABLE ).wsDetails ), cColors.crWarning } ); }
			else if ( m_tTls.CallbackCount() ) { vNotes.push_back( { _DEC_WS_4663AAB3_Symbols_come_from_exports_and_from_loaded_debugging_symbols__Debug_Information_page__, cColors.crSubtle } ); }
			fNotes( vNotes );
		}
		else if ( sTab == MX_IT_TEMPLATE ) {
			fCard( m_rBlockCard, cColors.crPanel );
			fTabLabel( m_ptTabLabels[0], _DEC_WS_0C781F32_Scope_ );
			fTabLabel( m_ptTabLabels[1], _DEC_WS_CD017A94_Format_ );
			fNotes( {
				{ _DEC_WS_8F304787_Zero_fill_bytes_are_synthesized_by_the_loader_and_have_no_file_offset__bytes_past_a_section___s_raw_data_are_also_supplied_as_zeros_, cColors.crSubtle },
				{ _DEC_WS_B74F45CB_Extract_Template_saves_the_initialized_bytes_only__Export_Initial_Block_appends_the_zero_fill_to_produce_each_thread___s_starting_image_, cColors.crSubtle } } );
		}
		else if ( sTab == MX_IT_INDEX ) {
			fGridTitle( m_ppgLeft, _DEC_WS_58D78F88_Index_storage );
			fGridTitle( m_ppgRight, _DEC_WS_3D0B49D0_Values );
			fNotes( {
				{ _DEC_WS_0402A76C_The_on_disk_value_is_whatever_the_linker_stored__usually_0____The_loader_overwrites_it_with_the_module___s_TLS_slot_when_the_module_is_loaded_, cColors.crWarning },
				{ _DEC_WS_62D077A9_Do_not_mistake_the_on_disk_value_for_the_runtime_index__read_the_live_value_from_a_loaded_process_instead_, cColors.crSubtle },
				{ _DEC_WS_9F7CB508_The_storage_is_always_a_DWORD__even_in_PE32__images__and_it_must_be_writable_, cColors.crSubtle } } );
		}
		else if ( sTab == MX_IT_RELOCATIONS ) {
			CSecureWString swsExpected = _DEC_WS_1975109C_Expected_type__ + (m_tTls.Is64() ? _DEC_WS_3C36558B_IMAGE_REL_BASED_DIR64 : _DEC_WS_BEE3C16E_IMAGE_REL_BASED_HIGHLOW) + _DEC_WS_7C42C767__for_ + CPeFormat::Dec( P ) + _DEC_WS_FA0ED368__byte_stored_VAs_;
			const CPeRelocations & rRel = m_tTls.BaseRelocations();
			CSecureWString swsImage;
			COLORREF crImage = cColors.crSubtle;
			if ( rRel.Stripped() ) { swsImage = _DEC_WS_849D0E4C_Relocations_are_stripped__IMAGE_FILE_RELOCS_STRIPPED___the_image_loads_only_at_its_preferred_base__so_missing_entries_are_expected_; }
			else if ( !rRel.Present() ) { swsImage = _DEC_WS_16D4157E_The_image_has_no_base_relocation_directory__so_it_cannot_be_rebased__missing_entries_are_expected_; }
			else if ( rRel.DynamicBase() ) { swsImage = _DEC_WS_E25DD2F9_DYNAMIC_BASE_is_set__the_image_is_normally_rebased__so_every_nonzero_stored_VA_needs_a_relocation_; }
			else { swsImage = _DEC_WS_8189D5A2_DYNAMIC_BASE_is_not_set__but_relocations_are_present__the_loader_applies_them_if_the_preferred_base_is_unavailable_; }
			const T::MX_CHECK & cRel = m_tTls.Check( T::MX_C_RELOCATIONS );
			if ( cRel.ui32Result == T::MX_R_WARNING || cRel.ui32Result == T::MX_R_FAIL ) { crImage = cRel.ui32Result == T::MX_R_FAIL ? cColors.crBad : cColors.crWarning; }
			fNotes( { { swsExpected, cColors.crSubtle }, { swsImage, crImage }, { _DEC_WS_8539C8F1_Rows_named_Template_list_relocations_that_patch_pointers_inside_the_initialization_template_, cColors.crSubtle } } );
		}
		else if ( sTab == MX_IT_DETAILS && pfField ) {
			fGridTitle( m_ppgLeft, CSecureWString( pfField->wsName ) );
			fGridTitle( m_ppgRight, pfField->ui32Type == T::MX_T_VA ? _DEC_WS_AA727259_Address_target : (pfField->ui32Type == T::MX_T_BITFIELD ? _DEC_WS_181F28F1_Characteristics_decoder : _DEC_WS_131920FA_Allocation) );
			if ( m_bReferencesValid ) {
				const CSecureWString swsRefs = _DEC_WS_86A082D3_References_to_RVA_ + CPeFormat::Hex( m_ui32ReferenceRva, 8 ) + CPeFormat::Dot() + CPeFormat::Dec( m_vReferences.size() ) + _DEC_WS_20C288FE__found +
					(m_vReferences.size() >= T::MX_MAX_REFERENCES ? _DEC_WS_AADDAABC___limit_reached_ : CSecureWString());
				Text( _hDc, swsRefs.c_str(), LSW_RECT( iLeft, fY( m_iReferenceTitleY ), iRight, fY( m_iReferenceTitleY ) + iTitleH ), MX_F_BOLD, cColors.crText, uiLine );
				fNotes( { { _DEC_WS_43B53F99_The_scan_covers_file_backed_section_bytes__pointer_aligned_absolute_VAs__relocated_pointers__and__on_AMD64__RIP_relative_displacements_in_code_, cColors.crSubtle },
					{ _DEC_WS_2186ED97_RIP_relative_matches_are_heuristic__any_four_bytes_can_look_like_a_displacement_, cColors.crSubtle } } );
			}
		}
		else if ( sTab == MX_IT_RAW ) {
			fTabLabel( m_ptTabLabels[0], _DEC_WS_0C781F32_Scope_ );
			fNotes( { { _DEC_WS_6C1F7904_Original_file_bytes_only__labeled_with_real_file_offsets__nothing_is_relocated_or_synthesized_, cColors.crSubtle } } );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeTlsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeTlsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			switch ( _wId ) {
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32AddressMode = fSel( m_pwAddresses, MX_AM_FILE_OFFSET, MX_AM_PREFERRED_VA );
						FillList();
						FillCallbacks();
						FillRelocations();
						FillReferences();
						UpdateInspector();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TEMPLATE_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32TemplateScope = fSel( m_pwTemplateScope, MX_TS_INITIALIZED, MX_TS_BLOCK );
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FORMAT : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Format = fSel( m_pwFormat, CPeTlsDiagram::MX_FM_QWORDS, CPeTlsDiagram::MX_FM_HEX_ASCII );
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_RAW_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32RawScope = fSel( m_pwRawScope, MX_RS_INDEX, MX_RS_DIRECTORY );
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				default : {}
			}
			if ( _wCtrlCode != BN_CLICKED ) { return LSW_H_CONTINUE; }
			const uint32_t P = m_tTls.PointerSize();
			const T::MX_CALLBACK * pcCb = m_sSelCallback < m_tTls.Callbacks().size() ? &m_tTls.Callbacks()[m_sSelCallback] : nullptr;
			switch ( _wId ) {
				case MX_CI_DIRECTORY_IN_HEX : {
					uint64_t ui64Off = 0;
					if ( m_fOnAction && m_tTls.DirectoryOffset( ui64Off ) ) { m_fOnAction( MX_A_RANGE_IN_HEX, ui64Off, std::max<uint32_t>( std::max( m_tTls.DirectorySize(), m_tTls.StructureSize() ), 1 ) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_TEMPLATE_IN_HEX : {}		MX_FALLTHROUGH
				case MX_CI_OPEN_TEMPLATE : {
					const T::MX_FIELD & fStart = m_tTls.Fields()[T::MX_F_START];
					if ( m_tTls.TemplateSize() && fStart.tTarget.bValid ) { ShowRva( fStart.tTarget.ui32Rva, std::max<uint64_t>( m_tTls.TemplateFileBytes(), 1 ), false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_INDEX_IN_HEX : {
					if ( m_tTls.IndexTarget().bValid ) { ShowRva( m_tTls.IndexTarget().ui32Rva, 4, false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_FIELD_IN_HEX : {
					uint64_t ui64Off = 0;
					if ( m_fOnAction && FieldFileOffset( m_sSelField, ui64Off ) ) { m_fOnAction( MX_A_RANGE_IN_HEX, ui64Off, m_tTls.Fields()[m_sSelField].ui32Size ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_FOLLOW_ADDRESS : {
					FollowAddress();
					return LSW_H_HANDLED;
				}
				case MX_CI_SHOW_TERMINATOR : {
					m_bShowTerminator = m_pwShowTerminator && ::SendMessageW( m_pwShowTerminator->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
					FillCallbacks();
					UpdateButtons();
					Layout();
					return LSW_H_HANDLED;
				}
				case MX_CI_ARRAY_IN_HEX : {
					if ( m_tTls.Callbacks().size() ) { ShowRva( m_tTls.Callbacks()[0].ui32SlotRva, uint64_t( m_tTls.Callbacks().size() ) * P, false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SLOT_IN_HEX : {
					if ( pcCb ) { ShowRva( pcCb->ui32SlotRva, P, false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_CALLBACK_IN_HEX : {}		MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE : {
					if ( !pcCb || pcCb->ui32Status == T::MX_CS_TERMINATOR || !pcCb->tTarget.bValid ) { return LSW_H_HANDLED; }
					if ( _wId == MX_CI_DISASSEMBLE && !m_tTls.SectionIsCode( pcCb->tTarget.sSection ) ) { return LSW_H_HANDLED; }
					ShowRva( pcCb->tTarget.ui32Rva, 64, _wId == MX_CI_DISASSEMBLE );
					return LSW_H_HANDLED;
				}
				case MX_CI_EXTRACT_TEMPLATE : {
					SaveTemplate( false );
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT_BLOCK : {
					SaveTemplate( true );
					return LSW_H_HANDLED;
				}
				case MX_CI_STORAGE_IN_HEX : {
					if ( m_sSelReloc < m_tTls.Relocations().size() ) { ShowRva( m_tTls.Relocations()[m_sSelReloc].ui32StorageRva, m_tTls.Relocations()[m_sSelReloc].ui32Width, false ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_RELOCATION : {
					if ( m_fOnAction && m_sSelReloc < m_tTls.Relocations().size() && m_tTls.Relocations()[m_sSelReloc].sEntry != SIZE_MAX ) {
						m_fOnAction( MX_A_GO_TO_RELOCATION, m_tTls.Relocations()[m_sSelReloc].ui32StorageRva, 0 );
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
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeTlsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeTlsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
