#include "MXPeRelocationsPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		typedef CPeRelocations											R;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		void															AppendHex( std::wstring &_wsOut, uint64_t _ui64Value, uint32_t _ui32Digits ) {
			wchar_t wcBuf[20];
			uint32_t ui32Len = 0;
			do {
				const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
				wcBuf[ui32Len++] = wchar_t( ui32D < 10 ? L'0' + ui32D : L'a' + (ui32D - 10) );
				_ui64Value >>= 4;
			} while ( _ui64Value && ui32Len < 16 );
			while ( ui32Len < _ui32Digits && ui32Len < 16 ) { wcBuf[ui32Len++] = L'0'; }
			_wsOut.push_back( L'0' );
			_wsOut.push_back( L'x' );
			while ( ui32Len ) { _wsOut.push_back( wcBuf[--ui32Len] ); }
			_wsOut.push_back( L' ' );
		}

	}

	// == CPeRelocationDiagram.
	/**
	 * Sets what is drawn.
	 *
	 * \param _ui32Mode The mode (MX_MODE).
	 * \param _dData The data.
	 **/
	void CPeRelocationDiagram::SetData( uint32_t _ui32Mode, const MX_DATA &_dData ) {
		m_ui32Mode = _ui32Mode;
		m_dData = _dData;
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the height needed to draw everything.
	 *
	 * \param _iWidth The width.
	 * \return Returns the height in pixels.
	 **/
	int CPeRelocationDiagram::PreferredHeight( int _iWidth ) const {
		return Render( NULL, _iWidth );
	}

	/**
	 * Draws the control.
	 **/
	void CPeRelocationDiagram::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		Render( _hDc, int( _rClient.Width() ) );
	}

	/**
	 * Gets the size of a byte chip.
	 *
	 * \return Returns the width and height of a chip in pixels.
	 **/
	int CPeRelocationDiagram::ChipSize() {
		return std::max( Scale( 26 ), FontHeight( MX_F_MONO ) + Scale( 8 ) );
	}

	/**
	 * Draws a row of byte chips.
	 *
	 * \param _hDc The device context.
	 * \param _iX The left edge.
	 * \param _iY The top edge.
	 * \param _pui8Bytes The bytes.
	 * \param _sCount The number of bytes.
	 * \param _pui8Compare Bytes to compare with (changed bytes are highlighted), or nullptr.
	 * \return Returns the right edge.
	 **/
	int CPeRelocationDiagram::DrawChips( HDC _hDc, int _iX, int _iY, const uint8_t * _pui8Bytes, size_t _sCount, const uint8_t * _pui8Compare ) const {
		const MX_COLORS & cColors = Colors();
		const int iChip = ChipSize();
		for ( size_t I = 0; I < _sCount; ++I ) {
			const bool bChanged = _pui8Compare && _pui8Compare[I] != _pui8Bytes[I];
			LSW_RECT rChip( _iX, _iY, _iX + iChip, _iY + iChip );
			if ( _hDc ) {
				FillRoundRect( _hDc, rChip, Scale( 4 ), bChanged ? Blend( cColors.crBack, cColors.crGood, 0.30 ) : cColors.crCard, bChanged ? cColors.crGood : cColors.crBorder, true );
				const CSecureWString swsByte = CPeFormat::Hex( _pui8Bytes[I], 2 ).substr( 2 );
				Text( _hDc, swsByte.c_str(), rChip, MX_F_MONO, bChanged ? cColors.crGood : cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			_iX += iChip + Scale( 4 );
		}
		return _iX;
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context, or NULL to measure only.
	 * \param _iWidth The width.
	 * \return Returns the height of the content.
	 **/
	int CPeRelocationDiagram::Render( HDC _hDc, int _iWidth ) const {
		const MX_COLORS & cColors = Colors();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const int iMonoH = FontHeight( MX_F_MONO );
		const UINT uiLeft = DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, int _iX, int _iY, int _iW, int _iH, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( !_hDc ) { return; }
			LSW_RECT rText( _iX, _iY, _iX + std::max( _iW, 0 ), _iY + _iH );
			Text( _hDc, _swsText.c_str(), rText, _fFont, _crColor, _uiFormat );
		};
		if ( m_ui32Mode == MX_M_CALCULATION ) {
			const int iRowH = iMonoH + Scale( 8 );
			const bool bRows = m_dData.bValid && m_dData.bApplied;
			const int iH = bRows ? (iPad * 2 + iRowH * 3 + Scale( 9 )) : (iPad * 2 + iSmallH * 2 + Scale( 4 ));
			if ( _hDc ) {
				LSW_RECT rCard( 0, 0, _iWidth, iH );
				FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crCard, cColors.crBorder, true );
				if ( !bRows ) {
					LSW_RECT rMsg( iPad, iPad, _iWidth - iPad, iH - iPad );
					Text( _hDc, (m_dData.bValid ? m_dData.swsMessage : _DEC_WS_08A59F04_Select_a_relocation_entry_).c_str(), rMsg, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
				}
				else {
					const int iInner = _iWidth - iPad * 2;
					int iY = iPad;
					fText( m_dData.swsOriginalLabel, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					fText( m_dData.swsOriginal, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					iY += iRowH;
					fText( _DEC_WS_0CB35766_Image_base_delta, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					fText( m_dData.swsDelta, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					iY += iRowH + Scale( 4 );
					LSW_RECT rLine( iPad, iY, _iWidth - iPad, iY + 1 );
					::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
					iY += Scale( 5 );
					fText( m_dData.swsRebasedLabel, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crAccent, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
					fText( m_dData.swsRebased, iPad, iY, iInner, iRowH, MX_F_MONO, cColors.crAccent, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
				}
			}
			return iH;
		}

		if ( !m_dData.bValid ) {
			fText( _DEC_WS_08A59F04_Select_a_relocation_entry_, 0, 0, _iWidth, iSmallH + Scale( 4 ), MX_F_SMALL, cColors.crSubtle, uiLeft );
			return iSmallH + Scale( 8 );
		}
		const int iChip = ChipSize();
		const int iChipStep = iChip + Scale( 4 );
		int iY = 0;

		fText( _DEC_WS_020D4CC9_Relocation_block_header, 0, iY, _iWidth, iBoldH, MX_F_BOLD, cColors.crText, uiLeft );
		iY += iBoldH + Scale( 8 );
		DrawChips( _hDc, 0, iY, m_dData.ui8Header, 4, nullptr );
		DrawChips( _hDc, iChipStep * 4 + Scale( 12 ), iY, m_dData.ui8Header + 4, 4, nullptr );
		iY += iChip + Scale( 4 );
		fText( _DEC_WS_40525CE6_VirtualAddress_ + CPeFormat::Hex( m_dData.ui32PageRva, 8 ), 0, iY, iChipStep * 4, iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
		fText( _DEC_WS_7E0CAFA9_SizeOfBlock_ + CPeFormat::Dec( m_dData.ui32SizeOfBlock ), iChipStep * 4 + Scale( 12 ), iY, iChipStep * 4 + Scale( 60 ), iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
		iY += iSmallH + Scale( 18 );

		fText( _DEC_WS_EB98497B_Type_Offset_record, 0, iY, _iWidth, iBoldH, MX_F_BOLD, cColors.crText, uiLeft );
		fText( _DEC_WS_50B7F084_Encoded_value_ + CPeFormat::Hex( m_dData.ui16Word, 4 ), 0, iY, _iWidth, iBoldH, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX );
		iY += iBoldH + Scale( 8 );
		const int iGap = Scale( 3 );
		const int iBox = std::clamp( (_iWidth - iGap * 15) / 16, Scale( 14 ), Scale( 36 ) );
		for ( int I = 0; I < 16; ++I ) {
			const int iX = I * (iBox + iGap);
			fText( CPeFormat::Dec( uint64_t( 15 - I ) ), iX, iY, iBox, iSmallH, MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_TOP | DT_SINGLELINE );
		}
		iY += iSmallH + Scale( 3 );
		for ( int I = 0; I < 16; ++I ) {
			const int iX = I * (iBox + iGap);
			const bool bType = I < 4;
			const bool bOne = ((m_dData.ui16Word >> (15 - I)) & 1) != 0;
			if ( _hDc ) {
				LSW_RECT rBox( iX, iY, iX + iBox, iY + iBox );
				FillRoundRect( _hDc, rBox, Scale( 3 ), bType ? cColors.crAccent : cColors.crCard, bType ? cColors.crAccent : cColors.crBorder, true );
				std::wstring wsBit( 1, bOne ? L'1' : L'0' );
				Text( _hDc, wsBit.c_str(), rBox, MX_F_MONO, bType ? RGB( 0xFF, 0xFF, 0xFF ) : (bOne ? cColors.crText : cColors.crSubtle), DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
		}
		iY += iBox + Scale( 4 );
		fText( _DEC_WS_F52EAC81_Type__4_bits_, 0, iY, (iBox + iGap) * 4, iSmallH, MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX );
		fText( _DEC_WS_55C16153_Page_offset__12_bits_, (iBox + iGap) * 4, iY, (iBox + iGap) * 12, iSmallH, MX_F_SMALL, cColors.crSubtle, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX );
		iY += iSmallH + Scale( 12 );
		{
			const uint8_t ui8Record[2] = { uint8_t( m_dData.ui16Word ), uint8_t( m_dData.ui16Word >> 8 ) };
			const CSecureWString swsLabels[4] = { _DEC_WS_819E64F5_Relocation_type, _DEC_WS_29FB5B79_Type_number, _DEC_WS_AA6013DB_Page_offset, _DEC_WS_689E3A5C_Little_endian_record };
			const CSecureWString swsValues[4] = { m_dData.swsTypeName, CPeFormat::Dec( m_dData.ui16Word >> 12 ), CPeFormat::Hex( m_dData.ui16Word & 0x0FFF, 3 ), CPeFormat::HexBytes( ui8Record, 2 ) };
			const int iCols = _iWidth >= Scale( 480 ) ? 4 : 2;
			const int iColW = _iWidth / iCols;
			for ( int I = 0; I < 4; ++I ) {
				const int iX = (I % iCols) * iColW;
				const int iRowY = iY + (I / iCols) * (iSmallH + iBoldH + Scale( 10 ));
				fText( swsLabels[I], iX, iRowY, iColW - Scale( 8 ), iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
				fText( swsValues[I], iX, iRowY + iSmallH + Scale( 2 ), iColW - Scale( 8 ), iBoldH, MX_F_BOLD, cColors.crText, uiLeft );
			}
			iY += (4 / iCols) * (iSmallH + iBoldH + Scale( 10 ));
		}
		if ( m_dData.bParameter ) {
			const uint8_t ui8Param[2] = { uint8_t( m_dData.ui16Parameter ), uint8_t( m_dData.ui16Parameter >> 8 ) };
			iY += Scale( 4 );
			fText( _DEC_WS_3A396E0C_Parameter_slot__low_16_bits_added_by_HIGHADJ___ + CPeFormat::Hex( m_dData.ui16Parameter, 4 ), 0, iY, _iWidth, iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
			iY += iSmallH + Scale( 4 );
			DrawChips( _hDc, 0, iY, ui8Param, 2, nullptr );
			iY += iChip + Scale( 6 );
		}
		iY += Scale( 10 );

		fText( _DEC_WS_EF77BC2E_Target_bytes, 0, iY, _iWidth, iBoldH, MX_F_BOLD, cColors.crText, uiLeft );
		iY += iBoldH + Scale( 8 );
		if ( m_dData.ui32Width == 0 || m_dData.bSkipped ) {
			if ( _hDc ) {
				LSW_RECT rMsg( 0, iY, _iWidth, iY + iSmallH * 2 + Scale( 4 ) );
				Text( _hDc, m_dData.swsMessage.c_str(), rMsg, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			}
			iY += iSmallH * 2 + Scale( 6 );
			return iY;
		}
		fText( m_dData.swsOriginalWhere, 0, iY, _iWidth, iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
		iY += iSmallH + Scale( 4 );
		DrawChips( _hDc, 0, iY, m_dData.ui8Original, m_dData.ui32Width, nullptr );
		iY += iChip + Scale( 10 );
		fText( m_dData.swsRebasedWhere, 0, iY, _iWidth, iSmallH, MX_F_SMALL, cColors.crSubtle, uiLeft );
		iY += iSmallH + Scale( 4 );
		if ( m_dData.bApplied ) {
			DrawChips( _hDc, 0, iY, m_dData.ui8Rebased, m_dData.ui32Width, m_dData.ui8Original );
			iY += iChip + Scale( 6 );
		}
		else {
			fText( m_dData.swsMessage, 0, iY, _iWidth, iSmallH, MX_F_SMALL, cColors.crBad, uiLeft );
			iY += iSmallH + Scale( 6 );
		}
		return iY;
	}

	// == CPeRelocationsPage.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeRelocationsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSelBlock = SIZE_MAX;
		m_sSelEntry = SIZE_MAX;
		m_vShown.clear();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptEntries && !CreateChildren() ) { return false; }
			m_rRelocs.Load( (*m_ppoPeObject) );
			m_swsSimText = CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() );
			m_swsSimError.clear();
			if ( m_pwSimBase ) { ::SetWindowTextW( m_pwSimBase->Wnd(), m_swsSimText.c_str() ); }
			if ( m_rRelocs.Present() ) {
				m_swsSubtitle = CPeFormat::Dec( m_rRelocs.Blocks().size() ) + (m_rRelocs.Blocks().size() == 1 ? _DEC_WS_F357C4AA__block : _DEC_WS_2DFED239__blocks);
				m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( m_rRelocs.SlotCount() ) + _DEC_WS_B8386658__slots;
				m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( m_rRelocs.ActionableCount() ) + _DEC_WS_02DC6421__fixups;
				m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( m_rRelocs.AbsoluteCount() ) + _DEC_WS_6136A37E__ABSOLUTE;
				m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( m_rRelocs.DirectorySize() ) + _DEC_WS_1A29A1C8__byte_directory;
			}
			else { m_swsSubtitle = _DEC_WS_7048E99E_No_base_relocation_directory; }
			m_vTypeChoices = m_rRelocs.TypesPresent();
			m_ui32TypeFilter = 0xFFFFFFFF;
			if ( m_pwType ) {
				::SendMessageW( m_pwType->Wnd(), CB_RESETCONTENT, 0, 0 );
				::SendMessageW( m_pwType->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_DEC_WS_8B92D6FC_All_Entries.c_str()) );
				for ( auto aType : m_vTypeChoices ) {
					const CSecureWString swsItem = CSecureWString( m_rRelocs.TypeName( aType ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( aType ) + _DEC_WS_90B077E1__;
					::SendMessageW( m_pwType->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsItem.c_str()) );
				}
				::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, 0, 0 );
			}
			for ( size_t I = 0; I < m_rRelocs.Entries().size() && m_sSelEntry == SIZE_MAX; ++I ) {
				if ( m_rRelocs.Entries()[I].ui32Kind != R::MX_K_SKIP ) { m_sSelEntry = I; }
			}
			if ( m_sSelEntry == SIZE_MAX && m_rRelocs.Entries().size() ) { m_sSelEntry = 0; }
			ApplyFilter();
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
	 * \return Returns a description of the selected entry.
	 **/
	CSecureWString CPeRelocationsPage::StatusText() const {
		if ( m_sSelEntry >= m_rRelocs.Entries().size() ) { return CSecureWString(); }
		const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[m_sSelEntry];
		return _DEC_WS_A1426194_Record_ + CPeFormat::Hex( eEntry.ui32RecordRva, 8 ) + CPeFormat::Dot() + CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) );
	}

	/**
	 * Gets the text for the edit-state part of the status bar.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeRelocationsPage::EditStateText() const {
		return _DEC_WS_81B4E32D_Read_only_simulation;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary, the blocks, and the shown entries.
	 **/
	CSecureWString CPeRelocationsPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_8D744429_Relocations;
		AppendCrLf( swsRet );
		swsRet += m_swsSubtitle;
		AppendCrLf( swsRet );
		if ( !m_rRelocs.Present() ) { return swsRet; }
		swsRet += _DEC_WS_39CBF759_Directory_RVA__ + CPeFormat::Hex( m_rRelocs.DirectoryRva(), 8 );
		AppendCrLf( swsRet );
		swsRet += _DEC_WS_FE9B5247_Preferred_image_base__ + CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() ) + _DEC_WS_FB095EB1_____Simulated_ + CPeFormat::Hex( m_rRelocs.SimulatedBase(), VaDigits() ) +
			_DEC_WS_89F3E414_____Delta_ + DeltaText( 8 );
		AppendCrLf( swsRet );
		AppendCrLf( swsRet );
		const wchar_t wcTab = L'\t';
		swsRet += _DEC_WS_42DAB826_Block + CSecureWString( 1, wcTab ) + _DEC_WS_7BD67215_Page_RVA + CSecureWString( 1, wcTab ) + _DEC_WS_E2CE4373_Section + CSecureWString( 1, wcTab ) +
			_DEC_WS_E6632656_Fixups + CSecureWString( 1, wcTab ) + _DEC_WS_70586CCA_Bytes;
		AppendCrLf( swsRet );
		for ( size_t I = 0; I < m_rRelocs.Blocks().size(); ++I ) {
			const R::MX_BLOCK & bBlock = m_rRelocs.Blocks()[I];
			swsRet += CPeFormat::Dec( I ) + CSecureWString( 1, wcTab ) + CPeFormat::Hex( bBlock.ui32PageRva, 8 ) + CSecureWString( 1, wcTab ) + SectionText( bBlock.sSection, bBlock.ui32PageRva ) +
				CSecureWString( 1, wcTab ) + CPeFormat::Dec( bBlock.sActionable ) + CSecureWString( 1, wcTab ) + CPeFormat::Dec( bBlock.ui32SizeOfBlock );
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		swsRet += _DEC_WS_70659EFF__ + CSecureWString( 1, wcTab ) + _DEC_WS_2CECF817_Type + CSecureWString( 1, wcTab ) + _DEC_WS_5EA6CFE6_Offset + CSecureWString( 1, wcTab ) +
			_DEC_WS_CE5239F7_Target_RVA + CSecureWString( 1, wcTab ) + _DEC_WS_2416500E_Original_Value + CSecureWString( 1, wcTab ) + _DEC_WS_D32A2335_Rebased_Value + CSecureWString( 1, wcTab ) + _DEC_WS_7CAC602A_Status;
		AppendCrLf( swsRet );
		for ( size_t sIdx : m_vShown ) {
			const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[sIdx];
			const bool bSkip = eEntry.ui32Kind == R::MX_K_SKIP;
			swsRet += CPeFormat::Dec( eEntry.ui32GlobalSlot ) + CSecureWString( 1, wcTab ) + CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) ) + CSecureWString( 1, wcTab ) +
				CPeFormat::Hex( eEntry.ui16Offset, 3 ) + CSecureWString( 1, wcTab ) + (bSkip ? CPeFormat::Dash() : CPeFormat::Hex( eEntry.ui64TargetRva, 8 )) + CSecureWString( 1, wcTab ) +
				ValueText( eEntry, false ) + CSecureWString( 1, wcTab ) + ValueText( eEntry, true ) + CSecureWString( 1, wcTab ) + CSecureWString( R::StatusName( eEntry.ui32Status ) );
			AppendCrLf( swsRet );
		}
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeRelocationsPage::CreateChildren() {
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

		m_pwSimBase = fNative( LSW_LT_EDIT, MX_CI_SIM_BASE, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwSimBase ) { return false; }
		::SendMessageW( m_pwSimBase->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_MONO )), FALSE );
		::SendMessageW( m_pwSimBase->Wnd(), EM_SETLIMITTEXT, 40, 0 );
		m_pwSimulate = fNative( LSW_LT_BUTTON, MX_CI_SIMULATE, BS_DEFPUSHBUTTON, 0 );
		m_pwReset = fNative( LSW_LT_BUTTON, MX_CI_RESET, BS_PUSHBUTTON, 0 );
		if ( !m_pwSimulate || !m_pwReset ) { return false; }
		::SetWindowTextW( m_pwSimulate->Wnd(), _DEC_WS_6B9391C8_Simulate.c_str() );
		::SetWindowTextW( m_pwReset->Wnd(), _DEC_WS_915C9049_Reset.c_str() );

		m_pwType = fNative( LSW_LT_COMBOBOX, MX_CI_TYPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwType ) { return false; }
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_DBBB945F_Filter_RVAs__values__types__sections + CSecureWString( 1, wchar_t( 0x2026 ) );
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwAddresses ) { return false; }
		for ( const CSecureWString & swsItem : { _DEC_WS_7D43A818_RVA, _DEC_WS_6CA0D601_Preferred_VA, _DEC_WS_8F53075B_Simulated_VA, _DEC_WS_7A0DC64C_File_Offset } ) {
			::SendMessageW( m_pwAddresses->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsItem.c_str()) );
		}
		::SendMessageW( m_pwAddresses->Wnd(), CB_SETCURSEL, m_ui32AddressMode, 0 );

		m_ptBlocks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_BLOCKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptBlocks ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 3 );
			vColumns[0].swsTitle = _DEC_WS_4684823A_Page_RVA___Section;
			vColumns[0].iWidth = 110;
			vColumns[0].bStretch = true;
			vColumns[0].bMono = true;
			vColumns[1].swsTitle = _DEC_WS_E6632656_Fixups;
			vColumns[1].iWidth = 54;
			vColumns[1].bRight = true;
			vColumns[2].swsTitle = _DEC_WS_70586CCA_Bytes;
			vColumns[2].iWidth = 54;
			vColumns[2].bRight = true;
			m_ptBlocks->SetColumns( vColumns );
			m_ptBlocks->SetSortable( false );
			m_ptBlocks->SetEmptyText( _DEC_WS_7FCC7A8E_No_blocks_match_ );
		}
		m_ptBlocks->SetOnSelect( [this]( uint32_t _ui32Id ) {
			try {
				SelectBlock( _ui32Id == 0 ? SIZE_MAX : size_t( _ui32Id - 1 ) );
			}
			catch ( ... ) {}
		} );

		m_ptEntries = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_ENTRIES, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptEntries ) { return false; }
		m_ptEntries->SetSortable( true );
		m_ptEntries->SetEmptyText( _DEC_WS_925ECC62_No_relocation_entries_match_ );
		m_ptEntries->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptEntries->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( !m_fOnAction || size_t( _ui32Id ) >= m_rRelocs.Entries().size() ) { return; }
			const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[_ui32Id];
			if ( eEntry.bTargetFile && eEntry.ui32Width ) { m_fOnAction( MX_A_TARGET_IN_HEX, eEntry.ui64TargetOffset, eEntry.ui32Width ); }
			else if ( eEntry.bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, eEntry.ui64RecordOffset, eEntry.ui32RecordBytes ); }
		} );

		const CSecureWString swsButtons[4] = { _DEC_WS_EDF0B549_Structure, _DEC_WS_EBD68EFE_Record_in_Hex, _DEC_WS_80802F30_Target_in_Hex, _DEC_WS_1B58F260_Follow_Pointer };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_STRUCTURE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_DA44EFEC_Fixup_Details, _DEC_WS_22618046_Block_Header, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_prdDiagram = new( std::nothrow ) CPeRelocationDiagram( ChildLayout( MX_CI_DIAGRAM ), this );
		if ( !m_ppgLeft || !m_ppgRight || !m_prdDiagram ) { return false; }

		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptChecks ) { return false; }
		::ShowWindow( m_ptChecks->Wnd(), SW_HIDE );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 3 );
			vColumns[0].swsTitle = _DEC_WS_FD4F8317_Check;
			vColumns[0].iWidth = 170;
			vColumns[1].swsTitle = _DEC_WS_14C6C425_Result;
			vColumns[1].iWidth = 100;
			vColumns[2].swsTitle = _DEC_WS_BD9B3216_Details;
			vColumns[2].iWidth = 320;
			vColumns[2].bStretch = true;
			m_ptChecks->SetColumns( vColumns );
			m_ptChecks->SetSortable( false );
			m_ptChecks->SetEmptyText( _DEC_WS_7F98D2B8_Nothing_to_check_ );
		}
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeRelocationsPage::Layout() {
		if ( !m_ptEntries || !m_ptBlocks || !m_pwFilter || !m_pwType || !m_pwAddresses || !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_prdDiagram || !m_ptChecks ||
			!m_pwSimBase || !m_pwSimulate || !m_pwReset ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();
		const bool bPresent = m_rRelocs.Present();

		HDWP hDwp = ::BeginDeferWindowPos( 24 );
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
		int iLabelW[5] = {};
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iLabelW[3] = TextWidth( hDc, _DEC_WS_2CECF817_Type.c_str(), MX_F_NORMAL );
				iLabelW[4] = TextWidth( hDc, _DEC_WS_ED3BF7B5_Addresses.c_str(), MX_F_NORMAL );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iDrop = Scale( 200 );

		CWidget * pwAll[] = { m_pwSimBase, m_pwSimulate, m_pwReset, m_pwType, m_pwFilter, m_pwAddresses, m_ptBlocks, m_ptEntries, m_pwButtons[0], m_pwButtons[1], m_pwButtons[2], m_pwButtons[3], m_ptsTabs };
		for ( auto aControl : pwAll ) { fShow( aControl, bPresent ); }
		if ( !bPresent ) {
			fShow( m_ppgLeft, false );
			fShow( m_ppgRight, false );
			fShow( m_prdDiagram, false );
			fShow( m_ptChecks, false );
			m_rSimCard = m_rToolbarCard = m_rBodyCard = m_rInspectorCard = LSW_RECT();
			m_rEmptyCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iPad * 2 + FontHeight( MX_F_BOLD ) + Scale( 6 ) + FontHeight( MX_F_NORMAL ) * 3 + Scale( 8 ) );
			iY = m_rEmptyCard.bottom + iMargin;
			if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
			if ( iY != m_iContentH ) { SetContentHeight( iY ); }
			::InvalidateRect( Wnd(), NULL, FALSE );
			return;
		}
		m_rEmptyCard = LSW_RECT();

		{
			const int iTop = iY + iPad;
			const int iTitleH = FontHeight( MX_F_BOLD ) + Scale( 10 );
			const int iLabelTop = iTop + iTitleH;
			const int iCtrlTop = iLabelTop + FontHeight( MX_F_SMALL ) + Scale( 4 );
			int iX = iMargin + iPad;
			const int iPrefW = Scale( 150 );
			m_ptLabels[0] = { iX, iLabelTop };
			iX += iPrefW + Scale( 12 );
			const int iEditW = std::clamp( iWidth / 4, Scale( 150 ), Scale( 210 ) );
			m_ptLabels[1] = { iX, iLabelTop };
			fPlace( m_pwSimBase, iX, iCtrlTop, iEditW, m_iCtrlH );
			iX += iEditW + Scale( 12 );
			m_ptLabels[2] = { iX, iLabelTop };
			iX += Scale( 110 );
			const int iSimW = ButtonWidth( m_pwSimulate ), iResetW = ButtonWidth( m_pwReset );
			const int iRight = iMargin + iWidth - iPad;
			if ( iX + iSimW + Scale( 8 ) + iResetW > iRight ) { iX = std::max( int( m_ptLabels[2].x ) + Scale( 100 ), iRight - iSimW - Scale( 8 ) - iResetW ); }
			fPlace( m_pwSimulate, iX, iCtrlTop + (m_iCtrlH - iButtonH) / 2, iSimW, iButtonH );
			fPlace( m_pwReset, iX + iSimW + Scale( 8 ), iCtrlTop + (m_iCtrlH - iButtonH) / 2, iResetW, iButtonH );
			m_iSimResultY = iCtrlTop + std::max( m_iCtrlH, iButtonH ) + Scale( 10 );
			const int iLines = m_swsSimError.size() ? 2 : 1;
			m_rSimCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iSimResultY + (FontHeight( MX_F_SMALL ) + Scale( 4 )) * iLines + iPad );
			iY = m_rSimCard.bottom + iGap;
		}

		{
			const int iRow = iY + iPad;
			int iX = iMargin + iPad;
			m_ptLabels[3] = { iX, iRow };
			iX += iLabelW[3] + Scale( 8 );
			const int iTypeW = Scale( 150 ), iAddrW = Scale( 124 );
			fPlace( m_pwType, iX, iRow, iTypeW, iDrop );
			iX += iTypeW + Scale( 14 );
			const int iRight = iMargin + iWidth - iPad;
			fPlace( m_pwAddresses, iRight - iAddrW, iRow, iAddrW, iDrop );
			m_ptLabels[4] = { iRight - iAddrW - Scale( 8 ) - iLabelW[4], iRow };
			fPlace( m_pwFilter, iX, iRow, std::max( int( m_ptLabels[4].x ) - Scale( 18 ) - iX, Scale( 80 ) ), m_iCtrlH );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow + m_iCtrlH + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}

		{
			m_iPaneHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
			m_iPaneFootH = FontHeight( MX_F_SMALL ) * 2 + Scale( 14 );
			m_bStacked = iWidth < Scale( 640 );
			const int iEntryH = CPeTable::HeightForRows( std::clamp<size_t>( m_vShown.size(), 6, 18 ) );
			if ( m_bStacked ) {
				const int iBlockH = CPeTable::HeightForRows( std::clamp<size_t>( m_sBlocksShown + 1, 3, 8 ) );
				m_rBlockPane = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + m_iPaneHeadH + iBlockH + m_iPaneFootH );
				m_rEntryPane = LSW_RECT( iMargin, m_rBlockPane.bottom, iMargin + iWidth, m_rBlockPane.bottom + m_iPaneHeadH + iEntryH + m_iPaneFootH );
				fPlace( m_ptBlocks, iMargin + 1, iY + m_iPaneHeadH, iWidth - 2, iBlockH );
				fPlace( m_ptEntries, iMargin + 1, m_rEntryPane.top + m_iPaneHeadH, iWidth - 2, iEntryH );
			}
			else {
				const int iBlockW = std::clamp( iWidth * 3 / 10, Scale( 190 ), Scale( 280 ) );
				m_rBlockPane = LSW_RECT( iMargin, iY, iMargin + iBlockW, iY + m_iPaneHeadH + iEntryH + m_iPaneFootH );
				m_rEntryPane = LSW_RECT( iMargin + iBlockW, iY, iMargin + iWidth, m_rBlockPane.bottom );
				fPlace( m_ptBlocks, iMargin + 1, iY + m_iPaneHeadH, iBlockW - 2, iEntryH );
				fPlace( m_ptEntries, iMargin + iBlockW + 1, iY + m_iPaneHeadH, iWidth - iBlockW - 2, iEntryH );
			}
			m_rBodyCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_rEntryPane.bottom );
			iY = m_rBodyCard.bottom + iGap;
		}

		{
			const int iInner = iWidth - iPad * 2;
			m_iInspectorHeadY = iY + iPad;
			const int iButtonsY = m_iInspectorHeadY + FontHeight( MX_F_NORMAL ) + Scale( 10 );
			int iX = iMargin + iPad;
			for ( auto aButton : m_pwButtons ) {
				const int iW = ButtonWidth( aButton );
				fPlace( aButton, iX, iButtonsY, iW, iButtonH );
				iX += iW + Scale( 8 );
			}
			const int iTabsTop = iButtonsY + iButtonH + Scale( 12 );
			fPlace( m_ptsTabs, iMargin + iPad, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
			const int iTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
			const size_t sTab = m_ptsTabs->Selected();
			const bool bTwo = iInner >= Scale( 600 );
			const int iColGap = Scale( 24 );
			const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
			int iBottom = iTop;
			fShow( m_ptChecks, sTab == MX_IT_VALIDATION );
			fShow( m_ppgLeft, sTab == MX_IT_FIXUP || sTab == MX_IT_BLOCK );
			fShow( m_ppgRight, sTab == MX_IT_FIXUP || sTab == MX_IT_BLOCK );
			fShow( m_prdDiagram, sTab == MX_IT_FIXUP || sTab == MX_IT_RAW );
			m_iRightColumnX = 0;
			if ( sTab == MX_IT_VALIDATION ) {
				const int iH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptChecks->RowCount(), 3, 14 ) );
				fPlace( m_ptChecks, iMargin + iPad, iTop, iInner, iH );
				iBottom = iTop + iH;
			}
			else if ( sTab == MX_IT_RAW ) {
				const int iW = std::min( iInner, Scale( 720 ) );
				const int iH = m_prdDiagram->PreferredHeight( iW );
				fPlace( m_prdDiagram, iMargin + iPad, iTop, iW, iH );
				iBottom = iTop + iH;
			}
			else {
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iMargin + iPad, iTop, iColW, iLeftH );
				const int iRightX = bTwo ? iMargin + iPad + iColW + iColGap : iMargin + iPad;
				int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 );
				if ( bTwo ) { m_iRightColumnX = iRightX - iColGap / 2; }
				if ( sTab == MX_IT_FIXUP ) {
					const int iDiagH = m_prdDiagram->PreferredHeight( iColW );
					fPlace( m_prdDiagram, iRightX, iRightY, iColW, iDiagH );
					iRightY += iDiagH + Scale( 12 );
				}
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, iRightX, iRightY, iColW, iRightH );
				iBottom = std::max( iTop + iLeftH, iRightY + iRightH );
			}
			m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iBottom + iPad );
			iY = m_rInspectorCard.bottom + iMargin;
		}

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Applies the filters and fills both tables.
	 **/
	void CPeRelocationsPage::ApplyFilter() {
		const auto & vEntries = m_rRelocs.Entries();
		const auto & vBlocks = m_rRelocs.Blocks();
		const bool bFiltered = m_swsFilter.size() || m_ui32TypeFilter != 0xFFFFFFFF;
		for ( int iPass = 0; iPass < 2; ++iPass ) {
			m_vBlockMatches.assign( vBlocks.size(), 0 );
			m_vBlockFixups.assign( vBlocks.size(), 0 );
			m_vShown.clear();
			m_sMatching = m_sShownFixups = m_sShownAbsolute = 0;
			bool bSelShown = false;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const R::MX_ENTRY & eEntry = vEntries[I];
				if ( eEntry.sBlock >= vBlocks.size() || !Matches( I ) ) { continue; }
				++m_vBlockMatches[eEntry.sBlock];
				if ( eEntry.ui32Kind != R::MX_K_SKIP ) { ++m_vBlockFixups[eEntry.sBlock]; }
				if ( m_sSelBlock != SIZE_MAX && eEntry.sBlock != m_sSelBlock ) { continue; }
				++m_sMatching;
				if ( m_vShown.size() >= MX_MAX_ROWS ) { continue; }
				m_vShown.push_back( I );
				if ( eEntry.ui32Kind == R::MX_K_SKIP ) { ++m_sShownAbsolute; }
				else { ++m_sShownFixups; }
				if ( I == m_sSelEntry ) { bSelShown = true; }
			}
			m_sBlocksShown = 0;
			for ( size_t I = 0; I < vBlocks.size(); ++I ) {
				if ( m_vBlockMatches[I] || !bFiltered ) { ++m_sBlocksShown; }
			}
			if ( iPass == 0 && m_sSelBlock != SIZE_MAX && (m_sSelBlock >= vBlocks.size() || (bFiltered && !m_vBlockMatches[m_sSelBlock])) ) {
				m_sSelBlock = SIZE_MAX;
				continue;
			}
			if ( !bSelShown ) {
				m_sSelEntry = SIZE_MAX;
				for ( size_t sIdx : m_vShown ) {
					if ( vEntries[sIdx].ui32Kind != R::MX_K_SKIP ) {
						m_sSelEntry = sIdx;
						break;
					}
				}
				if ( m_sSelEntry == SIZE_MAX && m_vShown.size() ) { m_sSelEntry = m_vShown[0]; }
			}
			break;
		}
		FillBlocks();
		FillEntries();
	}

	/**
	 * Fills the block browser from m_vBlockMatches.
	 **/
	void CPeRelocationsPage::FillBlocks() {
		if ( !m_ptBlocks ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vBlocks = m_rRelocs.Blocks();
		const bool bFiltered = m_swsFilter.size() || m_ui32TypeFilter != 0xFFFFFFFF;
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( vBlocks.size() + 1 );
		{
			size_t sFixups = 0;
			for ( auto aCount : m_vBlockFixups ) { sFixups += aCount; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = 0;
			rRow.vCells = { _DEC_WS_1F73CEEB_All_blocks, CPeFormat::Dec( sFixups ), CPeFormat::Dec( m_rRelocs.DirectorySize() ) };
			rRow.vNotes = { _DEC_WS_432C58FE_Base_relocations, CSecureWString(), CSecureWString() };
			rRow.vIcons = { wchar_t( 0xE8F1 ), 0, 0 };
			vRows.push_back( std::move( rRow ) );
		}
		for ( size_t I = 0; I < vBlocks.size(); ++I ) {
			if ( bFiltered && !m_vBlockMatches[I] ) { continue; }
			const R::MX_BLOCK & bBlock = vBlocks[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I + 1 );
			rRow.vCells = { CPeFormat::Hex( bBlock.ui32PageRva, 8 ), CPeFormat::Dec( m_vBlockFixups[I] ), CPeFormat::Dec( bBlock.ui32SizeOfBlock ) };
			rRow.vNotes = { SectionText( bBlock.sSection, bBlock.ui32PageRva ), CSecureWString(), CSecureWString() };
			rRow.vIcons = { wchar_t( 0xE7B8 ), 0, 0 };
			const bool bBad = bBlock.bBadSize || bBlock.bTruncated || !bBlock.bPageInImage;
			const bool bWarn = bBlock.bOddSize || !bBlock.bAligned || !bBlock.bPageAligned;
			rRow.vColors = { bBad ? cColors.crBad : (bWarn ? cColors.crWarning : CLR_INVALID), CLR_INVALID, CLR_INVALID };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptBlocks->SetRows( vRows );
		m_ptBlocks->SetSelectedId( m_sSelBlock == SIZE_MAX ? 0 : uint32_t( m_sSelBlock + 1 ), false );
	}

	/**
	 * Fills the entry table from m_vShown.
	 **/
	void CPeRelocationsPage::FillEntries() {
		if ( !m_ptEntries ) { return; }
		const MX_COLORS & cColors = Colors();
		if ( m_ui32ColumnsMode != m_ui32AddressMode ) {
			m_ui32ColumnsMode = m_ui32AddressMode;
			CSecureWString swsTarget;
			switch ( m_ui32AddressMode ) {
				case MX_AM_PREFERRED_VA : { swsTarget = _DEC_WS_DB0858D3_Target_VA; break; }
				case MX_AM_SIMULATED_VA : { swsTarget = _DEC_WS_8F53075B_Simulated_VA; break; }
				case MX_AM_FILE_OFFSET : { swsTarget = _DEC_WS_7A0DC64C_File_Offset; break; }
				default : { swsTarget = _DEC_WS_CE5239F7_Target_RVA; }
			}
			const size_t sSortCol = m_ptEntries->SortColumn();
			const bool bDesc = m_ptEntries->SortDescending();
			std::vector<CPeTable::MX_COLUMN> vColumns( 6 );
			const CSecureWString swsTitles[6] = { _DEC_WS_70659EFF__, _DEC_WS_2CECF817_Type, _DEC_WS_5EA6CFE6_Offset, swsTarget, _DEC_WS_2416500E_Original_Value, _DEC_WS_D32A2335_Rebased_Value };
			const int iWidths[6] = { 56, 100, 62, VaDigits() == 16 && m_ui32AddressMode != MX_AM_RVA && m_ui32AddressMode != MX_AM_FILE_OFFSET ? 160 : 100, 160, 160 };
			for ( size_t I = 0; I < 6; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
				vColumns[I].bMono = I != 1;
				vColumns[I].bRight = I == 0;
			}
			vColumns[5].bStretch = true;
			m_ptEntries->SetColumns( vColumns );
			if ( sSortCol < 6 ) { m_ptEntries->SetSort( sSortCol, bDesc ); }
		}
		const auto & vEntries = m_rRelocs.Entries();
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			const R::MX_ENTRY & eEntry = vEntries[sIdx];
			const bool bSkip = eEntry.ui32Kind == R::MX_K_SKIP;
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			uint64_t ui64TargetKey = eEntry.ui64TargetRva;
			if ( m_ui32AddressMode == MX_AM_FILE_OFFSET ) { ui64TargetKey = eEntry.bTargetFile ? eEntry.ui64TargetOffset : ~0ULL; }
			if ( bSkip ) { ui64TargetKey = ~0ULL; }
			rRow.vCells = { CPeFormat::Dec( m_sSelBlock == SIZE_MAX ? eEntry.ui32GlobalSlot : eEntry.ui32Slot ), CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) ), CPeFormat::Hex( eEntry.ui16Offset, 3 ),
				TargetText( eEntry ), ValueText( eEntry, false ), ValueText( eEntry, true ) };
			rRow.vSortKeys = { eEntry.ui32GlobalSlot, eEntry.ui8Type, eEntry.ui16Offset, ui64TargetKey, bSkip ? ~0ULL : eEntry.ui64Original, bSkip ? ~0ULL : eEntry.ui64Rebased };
			if ( bSkip ) { rRow.vColors.assign( 6, cColors.crSubtle ); }
			else {
				const bool bError = eEntry.ui32Status == R::MX_S_INVALID || eEntry.ui32Status == R::MX_S_UNSUPPORTED || (eEntry.ui32Problems & (R::MX_P_DUPLICATE | R::MX_P_OVERLAP));
				const bool bWarn = (eEntry.ui32Problems & (R::MX_P_VIRTUAL_ONLY | R::MX_P_INAPPROPRIATE | R::MX_P_WRAPPED | R::MX_P_PAGE_OFFSET)) != 0;
				rRow.vColors = { CLR_INVALID, bError ? cColors.crBad : (bWarn ? cColors.crWarning : CLR_INVALID), CLR_INVALID, CLR_INVALID, CLR_INVALID,
					eEntry.ui32Status == R::MX_S_ADJUSTED ? cColors.crAccent : cColors.crSubtle };
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_ptEntries->SetRows( vRows );
		if ( m_sSelEntry != SIZE_MAX ) { m_ptEntries->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
	}

	/**
	 * Fills the inspector for the selected entry.
	 **/
	void CPeRelocationsPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_prdDiagram || !m_ptChecks ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vEntries = m_rRelocs.Entries();
		const bool bSel = m_sSelEntry < vEntries.size();
		const size_t sTab = m_ptsTabs->Selected();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;
		CPeRelocationDiagram::MX_DATA dData;
		UpdateButtons();

		if ( sTab == MX_IT_VALIDATION ) {
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < R::MX_C_TOTAL; ++I ) {
				const R::MX_CHECK & cCheck = m_rRelocs.Check( I );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				rRow.vCells = { CSecureWString( R::CheckName( I ) ), ResultName( cCheck.ui32Result ), CSecureWString( cCheck.wsDetails ) };
				rRow.vColors = { CLR_INVALID, ResultColor( cCheck.ui32Result ), CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
			return;
		}

		const size_t sBlock = (sTab == MX_IT_BLOCK && m_sSelBlock != SIZE_MAX) ? m_sSelBlock : (bSel ? vEntries[m_sSelEntry].sBlock : SIZE_MAX);
		if ( sTab == MX_IT_BLOCK ) {
			if ( sBlock < m_rRelocs.Blocks().size() ) {
				const R::MX_BLOCK & bBlock = m_rRelocs.Blocks()[sBlock];
				CPePropertyGrid::MX_GROUP gHeader;
				gHeader.swsTitle = _DEC_WS_25CD8570_Block_header;
				fProp( gHeader, _DEC_WS_DA8337D3_Block_Number, CPeFormat::Dec( sBlock + 1 ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rRelocs.Blocks().size() ), false );
				fProp( gHeader, _DEC_WS_F5B8064B_Block_Header_RVA, CPeFormat::Hex( bBlock.ui32HeaderRva, 8 ), true );
				fProp( gHeader, _DEC_WS_D87DBFE8_Block_File_Offset, bBlock.bHeaderFile ? CPeFormat::Hex( bBlock.ui64HeaderOffset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, bBlock.bHeaderFile );
				fProp( gHeader, _DEC_WS_823DF0EC_VirtualAddress, CPeFormat::Hex( bBlock.ui32PageRva, 8 ), true );
				fProp( gHeader, _DEC_WS_B2B9640B_SizeOfBlock, CPeFormat::Dec( bBlock.ui32SizeOfBlock ) + _DEC_WS_5A7CA795__bytes__ + CPeFormat::Hex( bBlock.ui32SizeOfBlock, 2 ) + _DEC_WS_90B077E1__, false );
				fProp( gHeader, _DEC_WS_F07B7A01_Target_Page_Range, CPeFormat::Hex( bBlock.ui32PageRva, 8 ) + CSecureWString( 1, wchar_t( 0x2013 ) ) + CPeFormat::Hex( uint64_t( bBlock.ui32PageRva ) + 0xFFF, 8 ), true );
				fProp( gHeader, _DEC_WS_91B201FC_Target_Section, SectionText( bBlock.sSection, bBlock.ui32PageRva ), false );
				fProp( gHeader, _DEC_WS_1157FC61_Block_Alignment, bBlock.bAligned ? _DEC_WS_E6FCE469_32_bit_aligned : _DEC_WS_C50995D1_Not_32_bit_aligned, false );
				CSecureWString swsNote;
				auto fNote = [&]( const CSecureWString &_swsText ) {
					if ( swsNote.size() ) { AppendCrLf( swsNote ); }
					swsNote += _swsText;
				};
				if ( bBlock.bBadSize ) { fNote( _DEC_WS_CBC06A90_SizeOfBlock_is_smaller_than_the_8_byte_header__so_the_rest_of_the_directory_cannot_be_parsed_ ); }
				if ( bBlock.bTruncated ) { fNote( _DEC_WS_EB306348_SizeOfBlock_extends_beyond_the_directory__only_the_slots_inside_the_directory_were_read_ ); }
				if ( bBlock.bOddSize ) { fNote( _DEC_WS_3CCDBE55_The_slot_array_ends_with_a_partial_byte__which_is_ignored_ ); }
				if ( !bBlock.bPageAligned ) { fNote( _DEC_WS_48EB6842_VirtualAddress_is_not_4_KiB_aligned_ ); }
				if ( !bBlock.bPageInImage ) { fNote( _DEC_WS_A01CB13E_The_page_starts_at_or_beyond_SizeOfImage_ ); }
				if ( !bBlock.bAligned ) { fNote( _DEC_WS_EB0F0572_The_block_header_does_not_start_on_a_32_bit_boundary_ ); }
				gHeader.swsNote = swsNote;
				gHeader.crNote = (bBlock.bBadSize || bBlock.bTruncated || !bBlock.bPageInImage) ? cColors.crBad : cColors.crWarning;
				vLeft.push_back( gHeader );

				CPePropertyGrid::MX_GROUP gContents;
				gContents.swsTitle = _DEC_WS_0CFB9944_Block_contents;
				fProp( gContents, _DEC_WS_4823BACD_Total_Type_Offset_Slots, CPeFormat::Dec( bBlock.ui32SlotsRead ) +
					(bBlock.ui32SlotsRead != bBlock.ui32SlotsDeclared ? _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( bBlock.ui32SlotsDeclared ) + _DEC_WS_BDCFAA4D__declared : CSecureWString()), false );
				for ( auto & aCount : bBlock.vTypeCounts ) {
					const CSecureWString swsLabel = aCount.first == R::MX_RT_ABSOLUTE ? _DEC_WS_6DAE827F_ABSOLUTE_Slots : (CSecureWString( m_rRelocs.TypeName( aCount.first ) ) + _DEC_WS_05706117__Fixups);
					fProp( gContents, swsLabel, CPeFormat::Dec( aCount.second ), false );
				}
				fProp( gContents, _DEC_WS_07680910_Header_Size, _DEC_WS_76F785AE_8_bytes, false );
				fProp( gContents, _DEC_WS_918FD8AB_Slot_Array_Size, CPeFormat::Dec( uint64_t( bBlock.ui32SlotsRead ) * 2 ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gContents, _DEC_WS_F6292167_Directory_RVA, CPeFormat::Hex( m_rRelocs.DirectoryRva(), 8 ), true );
				fProp( gContents, _DEC_WS_97C38D70_Directory_Size, CPeFormat::Dec( m_rRelocs.DirectorySize() ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gContents, _DEC_WS_EB978E02_Block_End, CPeFormat::Hex( uint64_t( bBlock.ui32HeaderRva ) + bBlock.ui32SizeOfBlock, 8 ), true );
				vRight.push_back( gContents );
			}
			m_ppgLeft->SetGroups( vLeft );
			m_ppgRight->SetGroups( vRight );
			return;
		}

		if ( bSel ) {
			const R::MX_ENTRY & eEntry = vEntries[m_sSelEntry];
			const R::MX_BLOCK * pbBlock = eEntry.sBlock < m_rRelocs.Blocks().size() ? &m_rRelocs.Blocks()[eEntry.sBlock] : nullptr;
			const bool bSkip = eEntry.ui32Kind == R::MX_K_SKIP;
			const bool bApplied = eEntry.ui32Status == R::MX_S_ADJUSTED || eEntry.ui32Status == R::MX_S_UNCHANGED;
			const uint32_t ui32Digits = R::ValueDigits( eEntry );
			const std::vector<std::wstring> vProblems = R::ProblemTexts( eEntry.ui32Problems );
			CSecureWString swsFirstProblem = vProblems.size() ? CSecureWString( vProblems[0] ) : CSecureWString();
			dData.bValid = true;
			dData.bSkipped = bSkip;
			dData.bApplied = bApplied;
			if ( bSkip ) { dData.swsMessage = _DEC_WS_AD4D1789_ABSOLUTE_slots_are_padding__no_memory_is_modified_; }
			else if ( eEntry.ui32Status == R::MX_S_UNSUPPORTED ) { dData.swsMessage = _DEC_WS_F36630EC_This_relocation_type_is_not_simulated__so_no_target_bytes_are_shown_; }
			else if ( !bApplied ) { dData.swsMessage = swsFirstProblem; }
			switch ( eEntry.ui32Kind ) {
				case R::MX_K_HIGH : {}			MX_FALLTHROUGH
				case R::MX_K_HIGHADJ : {
					dData.swsOriginalLabel = _DEC_WS_7743EFE7_Original_high_word;
					dData.swsRebasedLabel = _DEC_WS_56F4580E_Rebased_high_word;
					break;
				}
				case R::MX_K_LOW : {
					dData.swsOriginalLabel = _DEC_WS_882D370E_Original_low_word;
					dData.swsRebasedLabel = _DEC_WS_8B6E6B3A_Rebased_low_word;
					break;
				}
				case R::MX_K_ARM_MOV32 : {}		MX_FALLTHROUGH
				case R::MX_K_THUMB_MOV32 : {
					dData.swsOriginalLabel = _DEC_WS_CAEADDF1_Original_immediate;
					dData.swsRebasedLabel = _DEC_WS_EB5D6A18_Rebased_immediate;
					break;
				}
				default : {
					dData.swsOriginalLabel = _DEC_WS_E5D77F0A_Original_value;
					dData.swsRebasedLabel = _DEC_WS_12EB0C31_Rebased_value;
				}
			}
			dData.swsOriginal = CPeFormat::Hex( eEntry.ui64Original, ui32Digits );
			dData.swsRebased = CPeFormat::Hex( eEntry.ui64Rebased, ui32Digits );
			dData.swsDelta = DeltaText( 8 );
			if ( pbBlock ) {
				std::copy( pbBlock->ui8Header, pbBlock->ui8Header + 8, dData.ui8Header );
				dData.ui32PageRva = pbBlock->ui32PageRva;
				dData.ui32SizeOfBlock = pbBlock->ui32SizeOfBlock;
			}
			dData.ui16Word = eEntry.ui16Word;
			dData.bParameter = eEntry.bParameter;
			dData.ui16Parameter = eEntry.ui16Parameter;
			dData.swsTypeName = CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) );
			dData.ui32Width = (eEntry.ui32Problems & (R::MX_P_TARGET_RANGE | R::MX_P_INACCESSIBLE)) ? 0 : eEntry.ui32Width;
			std::copy( eEntry.ui8Original, eEntry.ui8Original + 8, dData.ui8Original );
			std::copy( eEntry.ui8Rebased, eEntry.ui8Rebased + 8, dData.ui8Rebased );
			dData.swsOriginalWhere = eEntry.bTargetFile ? (_DEC_WS_87F69270_Original_target + CPeFormat::Dot() + _DEC_WS_41F02D5C_file_offset_ + CPeFormat::Hex( eEntry.ui64TargetOffset, 8 )) :
				(_DEC_WS_87F69270_Original_target + CPeFormat::Dot() + _DEC_WS_5E11EE48_zero_filled_memory__no_file_bytes_);
			dData.swsRebasedWhere = _DEC_WS_9C7FC550_Simulated_target + CPeFormat::Dot() + _DEC_WS_457CD59C_VA_ + CPeFormat::Hex( m_rRelocs.SimulatedBase() + eEntry.ui64TargetRva, VaDigits() );
			if ( dData.ui32Width == 0 && !bSkip && dData.swsMessage.empty() ) { dData.swsMessage = swsFirstProblem; }

			if ( sTab == MX_IT_FIXUP ) {
				CPePropertyGrid::MX_GROUP gDecoded;
				gDecoded.swsTitle = _DEC_WS_A3DB1A91_Decoded_relocation;
				fProp( gDecoded, _DEC_WS_2CECF817_Type, CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( eEntry.ui8Type ) + _DEC_WS_90B077E1__, false );
				fProp( gDecoded, _DEC_WS_AAFD7429_Encoded_Type_Offset, CPeFormat::Hex( eEntry.ui16Word, 4 ), true );
				if ( eEntry.ui32Kind == R::MX_K_HIGHADJ ) { fProp( gDecoded, _DEC_WS_15D4839A_Parameter_Slot, eEntry.bParameter ? CPeFormat::Hex( eEntry.ui16Parameter, 4 ) : _DEC_WS_3F1D4245_Missing, eEntry.bParameter ); }
				fProp( gDecoded, _DEC_WS_7BD67215_Page_RVA, pbBlock ? CPeFormat::Hex( pbBlock->ui32PageRva, 8 ) : CSecureWString(), true );
				fProp( gDecoded, _DEC_WS_ADCC16ED_Page_Offset, CPeFormat::Hex( eEntry.ui16Offset, 3 ), true );
				fProp( gDecoded, _DEC_WS_CE5239F7_Target_RVA, bSkip ? _DEC_WS_F6A10375_None__padding_ : CPeFormat::Hex( eEntry.ui64TargetRva, 8 ), !bSkip );
				fProp( gDecoded, _DEC_WS_91B201FC_Target_Section, bSkip ? CSecureWString() : SectionText( eEntry.sTargetSection, eEntry.ui64TargetRva ), false );
				fProp( gDecoded, _DEC_WS_636DC2CF_Record_RVA, CPeFormat::Hex( eEntry.ui32RecordRva, 8 ), true );
				fProp( gDecoded, _DEC_WS_BB65E747_Record_File_Offset, eEntry.bRecordFile ? CPeFormat::Hex( eEntry.ui64RecordOffset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, eEntry.bRecordFile );
				CSecureWString swsTargetOff;
				if ( !bSkip ) {
					if ( eEntry.bTargetFile ) { swsTargetOff = CPeFormat::Hex( eEntry.ui64TargetOffset, 8 ); }
					else if ( eEntry.ui32Problems & R::MX_P_VIRTUAL_ONLY ) { swsTargetOff = _DEC_WS_B6990243_None__zero_filled_memory_; }
					else { swsTargetOff = _DEC_WS_DFA2AFF1_None; }
				}
				fProp( gDecoded, _DEC_WS_F6AF2FF3_Target_File_Offset, swsTargetOff, eEntry.bTargetFile );
				fProp( gDecoded, _DEC_WS_EA3BAC85_Patch_Width, bSkip ? _DEC_WS_DFA2AFF1_None : (eEntry.ui32Width ? CPeFormat::Dec( eEntry.ui32Width ) + (eEntry.ui32Width == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes) : _DEC_WS_629B9E5B_Unknown), false );
				if ( vProblems.size() ) {
					CSecureWString swsNote;
					for ( auto & aProblem : vProblems ) {
						if ( swsNote.size() ) { AppendCrLf( swsNote ); }
						swsNote += CSecureWString( aProblem );
					}
					gDecoded.swsNote = swsNote;
					gDecoded.crNote = (eEntry.ui32Status == R::MX_S_INVALID || eEntry.ui32Status == R::MX_S_UNSUPPORTED || (eEntry.ui32Problems & (R::MX_P_DUPLICATE | R::MX_P_OVERLAP))) ?
						cColors.crBad : cColors.crWarning;
				}
				vLeft.push_back( gDecoded );

				CPePropertyGrid::MX_GROUP gCalc;
				gCalc.swsTitle = _DEC_WS_344DF96C_Rebase_calculation;
				if ( !bSkip ) {
					fProp( gCalc, _DEC_WS_1C9BB337_Preferred_Patch_VA, CPeFormat::Hex( m_rRelocs.PreferredBase() + eEntry.ui64TargetRva, VaDigits() ), true );
					fProp( gCalc, _DEC_WS_3A6C19FF_Simulated_Patch_VA, CPeFormat::Hex( m_rRelocs.SimulatedBase() + eEntry.ui64TargetRva, VaDigits() ), true );
				}
				CSecureWString swsPointer, swsRefSection;
				if ( bSkip ) {}
				else if ( !R::KindIsAddress( eEntry.ui32Kind ) ) { swsPointer = _DEC_WS_F771E34B_Not_applicable__the_field_holds_part_of_an_address_; }
				else if ( eEntry.bPointer ) {
					swsPointer = CPeFormat::Hex( eEntry.ui32PointerRva, 8 );
					swsRefSection = SectionText( eEntry.sPointerSection, eEntry.ui32PointerRva );
					if ( m_rRelocs.SectionIsCode( eEntry.sPointerSection ) ) { swsRefSection += _DEC_WS_111FEF03___code_; }
				}
				else if ( bApplied ) { swsPointer = _DEC_WS_D9FCC2C4_Not_an_address_inside_the_image; }
				fProp( gCalc, _DEC_WS_5C651FAD_Original_Pointer_RVA, swsPointer, eEntry.bPointer );
				fProp( gCalc, _DEC_WS_CADE9C72_Referenced_Section, swsRefSection, false );
				fProp( gCalc, _DEC_WS_E47B76CE_Simulation_Status, CSecureWString( R::StatusName( eEntry.ui32Status ) ), false );
				vRight.push_back( gCalc );
			}
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
		m_prdDiagram->SetData( sTab == MX_IT_RAW ? CPeRelocationDiagram::MX_M_RAW : CPeRelocationDiagram::MX_M_CALCULATION, dData );
	}

	/**
	 * Enables the inspector buttons.
	 **/
	void CPeRelocationsPage::UpdateButtons() {
		const bool bSel = m_sSelEntry < m_rRelocs.Entries().size();
		bool bEnable[4] = {};
		if ( bSel ) {
			const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[m_sSelEntry];
			bEnable[0] = eEntry.sBlock < m_rRelocs.Blocks().size() && m_rRelocs.Blocks()[eEntry.sBlock].bHeaderFile;
			bEnable[1] = eEntry.bRecordFile;
			bEnable[2] = eEntry.bTargetFile && eEntry.ui32Width != 0;
			uint64_t ui64Off = 0;
			bEnable[3] = eEntry.bPointer && m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( eEntry.ui32PointerRva, ui64Off );
		}
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			if ( m_pwButtons[I] ) { ::EnableWindow( m_pwButtons[I]->Wnd(), bEnable[I] ? TRUE : FALSE ); }
		}
	}

	/**
	 * Selects a block.
	 *
	 * \param _sBlock The block, or SIZE_MAX for all blocks.
	 **/
	void CPeRelocationsPage::SelectBlock( size_t _sBlock ) {
		if ( _sBlock != SIZE_MAX && _sBlock >= m_rRelocs.Blocks().size() ) { return; }
		if ( _sBlock == m_sSelBlock ) { return; }
		m_sSelBlock = _sBlock;
		if ( _sBlock != SIZE_MAX && m_sSelEntry < m_rRelocs.Entries().size() && m_rRelocs.Entries()[m_sSelEntry].sBlock != _sBlock ) { m_sSelEntry = SIZE_MAX; }
		ApplyFilter();
		UpdateInspector();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Finds the entry that patches an RVA.
	 *
	 * \param _ui64Rva The RVA of a byte in the patched field.
	 * \return Returns the index of the entry, or SIZE_MAX.
	 **/
	size_t CPeRelocationsPage::FindTarget( uint64_t _ui64Rva ) const {
		const auto & vEntries = m_rRelocs.Entries();
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			const R::MX_ENTRY & eEntry = vEntries[I];
			if ( eEntry.ui32Kind == R::MX_K_SKIP || !eEntry.ui32Width ) { continue; }
			if ( _ui64Rva >= eEntry.ui64TargetRva && _ui64Rva - eEntry.ui64TargetRva < eEntry.ui32Width ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Selects the entry that patches an RVA, clearing the filters if they hide it.
	 *
	 * \param _ui64Rva The RVA of a byte in the patched field.
	 * \return Returns true if an entry patches the RVA.
	 **/
	bool CPeRelocationsPage::SelectTarget( uint64_t _ui64Rva ) {
		const size_t sEntry = FindTarget( _ui64Rva );
		if ( sEntry == SIZE_MAX ) { return false; }
		try {
			if ( m_swsFilter.size() ) {
				m_swsFilter.clear();
				if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			}
			if ( m_ui32TypeFilter != 0xFFFFFFFF ) {
				m_ui32TypeFilter = 0xFFFFFFFF;
				if ( m_pwType ) { ::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, 0, 0 ); }
			}
			m_sSelBlock = m_rRelocs.Entries()[sEntry].sBlock;
			m_sSelEntry = sEntry;
			ApplyFilter();
			UpdateInspector();
			Layout();
		}
		catch ( ... ) {}
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		return true;
	}

	/**
	 * Runs the simulation with the base in the edit control.
	 **/
	void CPeRelocationsPage::RunSimulation() {
		uint64_t ui64Base = 0;
		const std::wstring wsText = ControlText( m_pwSimBase );
		std::wstring wsError;
		if ( !ParseHex( wsText, ui64Base ) ) {
			m_swsSimError = _DEC_WS_8194C357_Enter_a_hexadecimal_image_base__such_as_ + CPeFormat::Hex( m_rRelocs.Is64() ? 0x0000000180000000ULL : 0x10000000ULL, VaDigits() ) + _DEC_WS_BB8CA8AA_____The_previous_simulation_is_kept_;
		}
		else if ( !m_rRelocs.Simulate( ui64Base, wsError ) ) { m_swsSimError = CSecureWString( wsError ) + _DEC_WS_F50E82F7___The_previous_simulation_is_kept_; }
		else {
			m_swsSimError.clear();
			m_swsSimText = CPeFormat::Hex( ui64Base, VaDigits() );
			if ( m_pwSimBase ) { ::SetWindowTextW( m_pwSimBase->Wnd(), m_swsSimText.c_str() ); }
			ApplyFilter();
			UpdateInspector();
		}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Determines whether an entry passes the type and text filters.
	 *
	 * \param _sEntry The entry.
	 * \return Returns true if the entry matches.
	 **/
	bool CPeRelocationsPage::Matches( size_t _sEntry ) const {
		const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[_sEntry];
		if ( m_ui32TypeFilter != 0xFFFFFFFF && eEntry.ui8Type != m_ui32TypeFilter ) { return false; }
		if ( m_swsFilter.empty() ) { return true; }
		std::wstring wsHay;
		wsHay.reserve( 256 );
		auto fAddText = [&]( const std::wstring &_wsText ) {
			for ( wchar_t wcChar : _wsText ) { wsHay.push_back( (wcChar >= L'A' && wcChar <= L'Z') ? wchar_t( wcChar + 32 ) : wcChar ); }
			wsHay.push_back( L' ' );
		};
		fAddText( m_rRelocs.TypeName( eEntry.ui8Type ) );
		fAddText( CPeFormat::Dec( eEntry.ui8Type ) );
		const R::MX_BLOCK * pbBlock = eEntry.sBlock < m_rRelocs.Blocks().size() ? &m_rRelocs.Blocks()[eEntry.sBlock] : nullptr;
		if ( pbBlock ) {
			AppendHex( wsHay, pbBlock->ui32PageRva, 8 );
			fAddText( m_rRelocs.SectionName( pbBlock->sSection ) );
		}
		AppendHex( wsHay, eEntry.ui16Offset, 3 );
		AppendHex( wsHay, eEntry.ui16Word, 4 );
		AppendHex( wsHay, eEntry.ui32RecordRva, 8 );
		if ( eEntry.bRecordFile ) { AppendHex( wsHay, eEntry.ui64RecordOffset, 8 ); }
		if ( eEntry.ui32Kind != R::MX_K_SKIP ) {
			const uint32_t ui32Digits = R::ValueDigits( eEntry );
			AppendHex( wsHay, eEntry.ui64TargetRva, 8 );
			AppendHex( wsHay, m_rRelocs.PreferredBase() + eEntry.ui64TargetRva, VaDigits() );
			AppendHex( wsHay, m_rRelocs.SimulatedBase() + eEntry.ui64TargetRva, VaDigits() );
			if ( eEntry.bTargetFile ) { AppendHex( wsHay, eEntry.ui64TargetOffset, 8 ); }
			AppendHex( wsHay, eEntry.ui64Original, ui32Digits );
			AppendHex( wsHay, eEntry.ui64Rebased, ui32Digits );
			fAddText( m_rRelocs.SectionName( eEntry.sTargetSection ) );
		}
		fAddText( R::StatusName( eEntry.ui32Status ) );
		return wsHay.find( m_swsFilter ) != std::wstring::npos;
	}

	/**
	 * Formats the target address of an entry for the current address mode.
	 *
	 * \param _eEntry The entry.
	 * \return Returns the address, or a dash.
	 **/
	CSecureWString CPeRelocationsPage::TargetText( const CPeRelocations::MX_ENTRY &_eEntry ) const {
		if ( _eEntry.ui32Kind == R::MX_K_SKIP ) { return CPeFormat::Dash(); }
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return CPeFormat::Hex( m_rRelocs.PreferredBase() + _eEntry.ui64TargetRva, VaDigits() ); }
			case MX_AM_SIMULATED_VA : { return CPeFormat::Hex( m_rRelocs.SimulatedBase() + _eEntry.ui64TargetRva, VaDigits() ); }
			case MX_AM_FILE_OFFSET : { return _eEntry.bTargetFile ? CPeFormat::Hex( _eEntry.ui64TargetOffset, 8 ) : CPeFormat::Dash(); }
			default : { return CPeFormat::Hex( _eEntry.ui64TargetRva, 8 ); }
		}
	}

	/**
	 * Formats a value of an entry.
	 *
	 * \param _eEntry The entry.
	 * \param _bRebased True for the rebased value.
	 * \return Returns the value, or a dash.
	 **/
	CSecureWString CPeRelocationsPage::ValueText( const CPeRelocations::MX_ENTRY &_eEntry, bool _bRebased ) const {
		if ( _eEntry.ui32Kind == R::MX_K_SKIP || _eEntry.ui32Status == R::MX_S_UNSUPPORTED ) { return CPeFormat::Dash(); }
		const bool bRead = !(_eEntry.ui32Problems & (R::MX_P_TARGET_RANGE | R::MX_P_INACCESSIBLE));
		if ( !bRead ) { return CPeFormat::Dash(); }
		if ( _bRebased && _eEntry.ui32Status == R::MX_S_INVALID ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( _bRebased ? _eEntry.ui64Rebased : _eEntry.ui64Original, R::ValueDigits( _eEntry ) );
	}

	/**
	 * Formats the delta with its sign.
	 *
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the delta (such as +0x107D0000).
	 **/
	CSecureWString CPeRelocationsPage::DeltaText( uint32_t _ui32Digits ) const {
		const bool bNeg = m_rRelocs.DeltaNegative();
		const uint64_t ui64Mag = bNeg ? (m_rRelocs.PreferredBase() - m_rRelocs.SimulatedBase()) : (m_rRelocs.SimulatedBase() - m_rRelocs.PreferredBase());
		return CSecureWString( 1, bNeg ? wchar_t( 0x2212 ) : L'+' ) + CPeFormat::Hex( ui64Mag, _ui32Digits );
	}

	/**
	 * Gets the name of a section for an RVA, including "headers".
	 *
	 * \param _sSection The section index.
	 * \param _ui64Rva The RVA.
	 * \return Returns the name, or a dash.
	 **/
	CSecureWString CPeRelocationsPage::SectionText( size_t _sSection, uint64_t _ui64Rva ) const {
		const std::wstring wsName = m_rRelocs.SectionName( _sSection );
		if ( wsName.size() ) { return CSecureWString( wsName ); }
		if ( _sSection == SIZE_MAX && m_ppoPeObject && _ui64Rva < m_ppoPeObject->SizeOfHeaders() ) { return _DEC_WS_F7034F85_headers; }
		return CPeFormat::Dash();
	}

	/**
	 * Parses a hexadecimal address.
	 *
	 * \param _wsText The text (an optional 0x prefix or h suffix; spaces, underscores, and apostrophes are ignored).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the text is a hexadecimal number of at most 16 digits.
	 **/
	bool CPeRelocationsPage::ParseHex( const std::wstring &_wsText, uint64_t &_ui64Value ) {
		std::wstring wsClean;
		for ( wchar_t wcChar : _wsText ) {
			if ( wcChar == L' ' || wcChar == L'_' || wcChar == L'\'' || wcChar == L'`' || wcChar == L'\t' || wcChar == wchar_t( 0x2019 ) ) { continue; }
			wsClean.push_back( wcChar );
		}
		if ( wsClean.size() > 2 && wsClean[0] == L'0' && (wsClean[1] == L'x' || wsClean[1] == L'X') ) { wsClean.erase( 0, 2 ); }
		else if ( wsClean.size() > 1 && (wsClean.back() == L'h' || wsClean.back() == L'H') ) { wsClean.pop_back(); }
		while ( wsClean.size() > 1 && wsClean[0] == L'0' ) { wsClean.erase( wsClean.begin() ); }
		if ( wsClean.empty() || wsClean.size() > 16 ) { return false; }
		uint64_t ui64Value = 0;
		for ( wchar_t wcChar : wsClean ) {
			uint32_t ui32D = 0;
			if ( wcChar >= L'0' && wcChar <= L'9' ) { ui32D = uint32_t( wcChar - L'0' ); }
			else if ( wcChar >= L'a' && wcChar <= L'f' ) { ui32D = uint32_t( wcChar - L'a' ) + 10; }
			else if ( wcChar >= L'A' && wcChar <= L'F' ) { ui32D = uint32_t( wcChar - L'A' ) + 10; }
			else { return false; }
			ui64Value = (ui64Value << 4) | ui32D;
		}
		_ui64Value = ui64Value;
		return true;
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeRelocationsPage::ControlText( const CWidget * _pwControl ) {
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
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeRelocationsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top in content coordinates.
	 **/
	int CPeRelocationsPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeRelocationsPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	 * Gets the color of a check result.
	 *
	 * \param _ui32Result The result (CPeRelocations::MX_RESULT).
	 * \return Returns the color.
	 **/
	COLORREF CPeRelocationsPage::ResultColor( uint32_t _ui32Result ) const {
		switch ( _ui32Result ) {
			case R::MX_R_PASS : { return Colors().crGood; }
			case R::MX_R_WARNING : { return Colors().crWarning; }
			case R::MX_R_FAIL : { return Colors().crBad; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the name of a check result.
	 *
	 * \param _ui32Result The result (CPeRelocations::MX_RESULT).
	 * \return Returns the name.
	 **/
	CSecureWString CPeRelocationsPage::ResultName( uint32_t _ui32Result ) {
		switch ( _ui32Result ) {
			case R::MX_R_PASS : { return _DEC_WS_6E427B1A_Pass; }
			case R::MX_R_INFO : { return _DEC_WS_6F8F552A_Note; }
			case R::MX_R_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			case R::MX_R_FAIL : { return _DEC_WS_26158477_Fail; }
			default : { return _DEC_WS_303A9740_Not_applicable; }
		}
	}

	/**
	 * Draws the control.
	 **/
	void CPeRelocationsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		int iY = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_8D744429_Relocations;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		if ( m_rRelocs.Present() ) {
			const CSecureWString swsDir = _DEC_WS_39CBF759_Directory_RVA__ + CPeFormat::Hex( m_rRelocs.DirectoryRva(), 8 );
			LSW_RECT rDir( rTitle.left + TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE ) + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsDir.c_str(), rDir, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		LSW_RECT rSub( iMargin, rTitle.bottom + Scale( 2 ), iMargin + iWidth, rTitle.bottom + Scale( 2 ) + iSmallH );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard, COLORREF _crFill ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, fY( _rCard.top ), _rCard.right, fY( _rCard.bottom ) );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), _crFill, cColors.crBorder, true );
		};

		if ( !m_rRelocs.Present() ) {
			fCard( m_rEmptyCard, cColors.crBack );
			LSW_RECT rHead( m_rEmptyCard.left + iPad, fY( m_rEmptyCard.top + iPad ), m_rEmptyCard.right - iPad, fY( m_rEmptyCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, _DEC_WS_84C205C5_No_base_relocations.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			CSecureWString swsBody;
			if ( m_rRelocs.Stripped() ) {
				swsBody = _DEC_WS_A3BE89C6_The_COFF_header_marks_the_relocations_as_stripped__IMAGE_FILE_RELOCS_STRIPPED___so_Windows_can_load_this_image_only_at_its_preferred_base__ +
					CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() ) + _DEC_WS_0ED4E242__;
			}
			else {
				swsBody = _DEC_WS_E651A407_This_image_has_no_base_relocation_directory___Windows_can_load_it_only_at_its_preferred_base__ + CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() ) + _DEC_WS_0ED4E242__;
				if ( m_rRelocs.DynamicBase() ) { swsBody += _DEC_WS_68AF8EA3___It_requests_ASLR__DYNAMIC_BASE__but_cannot_be_moved_without_relocations_; }
			}
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 6 ), rHead.right, fY( m_rEmptyCard.bottom - iPad ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}

		fCard( m_rSimCard, cColors.crPanel );
		fCard( m_rToolbarCard, cColors.crBack );
		fCard( m_rBodyCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );

		{
			const int iTop = fY( m_rSimCard.top + iPad );
			const int iBoldH = FontHeight( MX_F_BOLD );
			LSW_RECT rHead( m_rSimCard.left + iPad, iTop, m_rSimCard.right - iPad, iTop + iBoldH );
			Text( _hDc, _DEC_WS_36ED27C2_Rebase_simulator.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			Text( _hDc, (_DEC_WS_55C624D9_Preview_only + CPeFormat::Dot() + _DEC_WS_2E8EA35A_file_unchanged).c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			const CSecureWString swsLabels[3] = { _DEC_WS_F32088F6_Preferred_image_base, _DEC_WS_C600B9B1_Simulated_image_base, _DEC_WS_3E23C471_Applied_delta };
			for ( size_t I = 0; I < 3; ++I ) {
				LSW_RECT rLabel( m_ptLabels[I].x, fY( m_ptLabels[I].y ), m_ptLabels[I].x + Scale( 200 ), fY( m_ptLabels[I].y ) + iSmallH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_SMALL, cColors.crSubtle, uiLine );
			}
			const int iValTop = fY( m_ptLabels[0].y ) + iSmallH + Scale( 4 );
			LSW_RECT rPref( m_ptLabels[0].x, iValTop, m_ptLabels[1].x - Scale( 8 ), iValTop + m_iCtrlH );
			Text( _hDc, CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() ).c_str(), rPref, MX_F_MONO, cColors.crText, uiLine );
			LSW_RECT rDelta( m_ptLabels[2].x, iValTop, m_ptLabels[2].x + Scale( 200 ), iValTop + m_iCtrlH );
			const bool bMoved = m_rRelocs.SimulatedBase() != m_rRelocs.PreferredBase();
			Text( _hDc, DeltaText( 8 ).c_str(), rDelta, MX_F_MONO, bMoved ? cColors.crAccent : cColors.crText, uiLine );

			const R::MX_STATS & sStats = m_rRelocs.Stats();
			CSecureWString swsResult = CPeFormat::Dec( sStats.sChanged ) + (sStats.sChanged == 1 ? _DEC_WS_2E8A8C3B__value_changed : _DEC_WS_05FAA99F__values_changed);
			swsResult += CPeFormat::Dot() + CPeFormat::Dec( sStats.sSkipped ) + _DEC_WS_9901060F__ABSOLUTE_slots_skipped;
			swsResult += CPeFormat::Dot() + CPeFormat::Dec( sStats.Errors() ) + (sStats.Errors() == 1 ? _DEC_WS_2D91EFF9__error : _DEC_WS_DF42145C__errors);
			if ( sStats.Errors() ) {
				CSecureWString swsParts;
				auto fPart = [&]( size_t _sCount, const CSecureWString &_swsName ) {
					if ( !_sCount ) { return; }
					if ( swsParts.size() ) { swsParts += _DEC_WS_43865999___; }
					swsParts += CPeFormat::Dec( _sCount ) + _swsName;
				};
				fPart( sStats.sUnsupported, _DEC_WS_3292184F__unsupported );
				fPart( sStats.sInaccessible, _DEC_WS_1D5B032E__inaccessible );
				fPart( sStats.sConflicts, _DEC_WS_3E974171__conflicting );
				fPart( sStats.sInvalid, _DEC_WS_FAA118C1__invalid );
				swsResult += _DEC_WS_E1E89EA7___ + swsParts + _DEC_WS_90B077E1__;
			}
			if ( sStats.sWrapped ) { swsResult += CPeFormat::Dot() + CPeFormat::Dec( sStats.sWrapped ) + _DEC_WS_3AB853C2__wrapped; }
			const int iResTop = fY( m_iSimResultY );
			LSW_RECT rRes( m_rSimCard.left + iPad, iResTop, m_rSimCard.right - iPad, iResTop + iSmallH + Scale( 4 ) );
			const CSecureWString swsAlign = _DEC_WS_1646ABB8_64_KiB_image_base_alignment;
			const int iAlignW = TextWidth( _hDc, swsAlign.c_str(), MX_F_SMALL );
			Text( _hDc, swsAlign.c_str(), rRes, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			LSW_RECT rResLeft = rRes;
			rResLeft.right = std::max<LONG>( rRes.left, rRes.right - iAlignW - Scale( 12 ) );
			Text( _hDc, swsResult.c_str(), rResLeft, MX_F_SMALL, sStats.Errors() ? cColors.crWarning : cColors.crGood, uiLine );
			if ( m_swsSimError.size() ) {
				LSW_RECT rErr( rRes.left, rRes.bottom, rRes.right, rRes.bottom + iSmallH + Scale( 4 ) );
				Text( _hDc, m_swsSimError.c_str(), rErr, MX_F_SMALL, cColors.crBad, uiLine );
			}
		}

		{
			const CSecureWString swsLabels[2] = { _DEC_WS_2CECF817_Type, _DEC_WS_ED3BF7B5_Addresses };
			for ( size_t I = 0; I < 2; ++I ) {
				LSW_RECT rLabel( m_ptLabels[3+I].x, fY( m_ptLabels[3+I].y ), m_ptLabels[3+I].x + Scale( 120 ), fY( m_ptLabels[3+I].y ) + m_iCtrlH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}

		{
			HBRUSH hBorder = lsw::CBase::BrushCache().Brush( cColors.crBorder );
			if ( m_bStacked ) {
				LSW_RECT rDiv( m_rEntryPane.left + 1, fY( m_rEntryPane.top ), m_rEntryPane.right - 1, fY( m_rEntryPane.top ) + 1 );
				::FillRect( _hDc, &rDiv, hBorder );
			}
			else {
				LSW_RECT rDiv( m_rEntryPane.left, fY( m_rEntryPane.top ) + 1, m_rEntryPane.left + 1, fY( m_rEntryPane.bottom ) - 1 );
				::FillRect( _hDc, &rDiv, hBorder );
			}
			auto fPane = [&]( const LSW_RECT &_rPane, const CSecureWString &_swsHead, const CSecureWString &_swsCount, const CSecureWString &_swsFoot1, const CSecureWString &_swsFoot1Right,
				const CSecureWString &_swsFoot2 ) {
				LSW_RECT rHead( _rPane.left + iPad, fY( _rPane.top ), _rPane.right - iPad, fY( _rPane.top ) + m_iPaneHeadH );
				const int iCountW = TextWidth( _hDc, _swsCount.c_str(), MX_F_SMALL );
				Text( _hDc, _swsCount.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
				LSW_RECT rHeadL = rHead;
				rHeadL.right = std::max<LONG>( rHead.left, rHead.right - iCountW - Scale( 8 ) );
				Text( _hDc, _swsHead.c_str(), rHeadL, MX_F_BOLD, cColors.crText, uiLine );
				const int iFootTop = fY( _rPane.bottom - m_iPaneFootH );
				LSW_RECT rLine( _rPane.left + 1, iFootTop, _rPane.right - 1, iFootTop + 1 );
				::FillRect( _hDc, &rLine, hBorder );
				LSW_RECT rFoot( _rPane.left + iPad, iFootTop + Scale( 6 ), _rPane.right - iPad, iFootTop + Scale( 6 ) + iSmallH );
				int iRightW = 0;
				if ( _swsFoot1Right.size() ) {
					iRightW = TextWidth( _hDc, _swsFoot1Right.c_str(), MX_F_SMALL );
					Text( _hDc, _swsFoot1Right.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
				}
				LSW_RECT rFootL = rFoot;
				rFootL.right = std::max<LONG>( rFoot.left, rFoot.right - iRightW - (iRightW ? Scale( 12 ) : 0) );
				Text( _hDc, _swsFoot1.c_str(), rFootL, MX_F_SMALL, cColors.crSubtle, uiLine );
				if ( _swsFoot2.size() ) {
					LSW_RECT rFoot2( rFoot.left, rFoot.bottom, rFoot.right, rFoot.bottom + iSmallH );
					Text( _hDc, _swsFoot2.c_str(), rFoot2, MX_F_SMALL, cColors.crSubtle, uiLine );
				}
			};
			const size_t sBlocks = m_rRelocs.Blocks().size();
			fPane( m_rBlockPane, _DEC_WS_5CB0733D_Relocation_blocks, CPeFormat::Dec( sBlocks ) + (sBlocks == 1 ? _DEC_WS_F357C4AA__block : _DEC_WS_2DFED239__blocks),
				CPeFormat::Dec( m_sBlocksShown ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( sBlocks ) + _DEC_WS_2DFED239__blocks, CSecureWString(),
				CPeFormat::Hex( m_rRelocs.DirectoryRva(), 8 ) + _DEC_WS_0CA63BD2__directory );
			CSecureWString swsHead;
			if ( m_sSelBlock < sBlocks ) {
				const R::MX_BLOCK & bBlock = m_rRelocs.Blocks()[m_sSelBlock];
				swsHead = _DEC_WS_13D7CA3F_Page_ + CPeFormat::Hex( bBlock.ui32PageRva, 8 ) + CPeFormat::Dot() + SectionText( bBlock.sSection, bBlock.ui32PageRva );
			}
			else { swsHead = _DEC_WS_1F73CEEB_All_blocks; }
			const CSecureWString swsCount = CPeFormat::Dec( m_sMatching ) + (m_sMatching == 1 ? _DEC_WS_5B6DCEF8__entry : _DEC_WS_2CC0D184__entries);
			const CSecureWString swsFoot = CPeFormat::Dec( m_sShownFixups ) + (m_sShownFixups == 1 ? _DEC_WS_BE9D5B96__fixup : _DEC_WS_02DC6421__fixups) + CPeFormat::Dot() +
				CPeFormat::Dec( m_sShownAbsolute ) + _DEC_WS_2BE1B532__skipped_padding;
			const CSecureWString swsMore = m_sMatching > m_vShown.size() ? (_DEC_WS_48E4FF59_Showing_the_first_ + CPeFormat::Dec( m_vShown.size() ) + _DEC_WS_2FF2CEC2__entries__select_a_block_or_filter_to_see_the_rest_) :
				(m_rRelocs.Limited() ? _DEC_WS_4CEB82DD_The_directory_has_more_relocations_than_PE_Works_reads_ : CSecureWString());
			fPane( m_rEntryPane, swsHead, swsCount, swsFoot, _DEC_WS_D286B587_2_byte_Type_Offset_slots, swsMore );
		}

		{
			const int iTop = fY( m_iInspectorHeadY );
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 4 );
			const CSecureWString swsSel = _DEC_WS_2A6F5585_Selected_entry_;
			const int iSelW = TextWidth( _hDc, swsSel.c_str(), MX_F_NORMAL );
			LSW_RECT rSel( m_rInspectorCard.left + iPad, iTop, m_rInspectorCard.left + iPad + iSelW, iTop + iLineH );
			Text( _hDc, swsSel.c_str(), rSel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			CSecureWString swsName = _DEC_WS_DFA2AFF1_None;
			const bool bSel = m_sSelEntry < m_rRelocs.Entries().size();
			if ( bSel ) {
				const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[m_sSelEntry];
				swsName = CSecureWString( m_rRelocs.TypeName( eEntry.ui8Type ) ) + CPeFormat::Dot();
				if ( eEntry.ui32Kind == R::MX_K_SKIP ) { swsName += _DEC_WS_A05B2EC7_Offset_ + CPeFormat::Hex( eEntry.ui16Offset, 3 ) + _DEC_WS_87D13AB2___padding_; }
				else { swsName += _DEC_WS_929C27C1_Target_ + CPeFormat::Hex( eEntry.ui64TargetRva, 8 ); }
			}
			LSW_RECT rName( rSel.right + Scale( 8 ), iTop, m_rInspectorCard.right - iPad, iTop + iLineH );
			Text( _hDc, swsName.c_str(), rName, bSel ? MX_F_BOLD : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle, uiLine );
			if ( m_iRightColumnX && m_ptsTabs && m_ptsTabs->Selected() != MX_IT_RAW && m_ptsTabs->Selected() != MX_IT_VALIDATION ) {
				const int iTabsBottom = iTop + iLineH + Scale( 6 ) + std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) ) + Scale( 12 ) + CPeTabStrip::PreferredHeight() + Scale( 12 );
				LSW_RECT rDiv( m_iRightColumnX, iTabsBottom, m_iRightColumnX + 1, fY( m_rInspectorCard.bottom ) - iPad );
				::FillRect( _hDc, &rDiv, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			}
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeRelocationsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeRelocationsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case MX_CI_SIMULATE : {
					if ( _wCtrlCode == BN_CLICKED ) { RunSimulation(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_RESET : {
					if ( _wCtrlCode == BN_CLICKED && m_pwSimBase ) {
						::SetWindowTextW( m_pwSimBase->Wnd(), CPeFormat::Hex( m_rRelocs.PreferredBase(), VaDigits() ).c_str() );
						RunSimulation();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						CSecureWString swsFilter = ControlText( m_pwFilter );
						while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
						while ( swsFilter.size() && swsFilter.front() == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
						for ( auto & aChar : swsFilter ) {
							if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar + 32 ); }
						}
						m_swsFilter = swsFilter;
						ApplyFilter();
						UpdateInspector();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TYPE : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwType ) {
						const LRESULT lrSel = ::SendMessageW( m_pwType->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32TypeFilter = (lrSel > 0 && size_t( lrSel ) <= m_vTypeChoices.size()) ? m_vTypeChoices[size_t( lrSel - 1 )] : 0xFFFFFFFF;
						ApplyFilter();
						UpdateInspector();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwAddresses ) {
						const LRESULT lrSel = ::SendMessageW( m_pwAddresses->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32AddressMode = (lrSel >= 0 && lrSel <= LRESULT( MX_AM_FILE_OFFSET )) ? uint32_t( lrSel ) : MX_AM_RVA;
						FillEntries();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STRUCTURE : {}		MX_FALLTHROUGH
				case MX_CI_RECORD_IN_HEX : {}	MX_FALLTHROUGH
				case MX_CI_TARGET_IN_HEX : {}	MX_FALLTHROUGH
				case MX_CI_FOLLOW_POINTER : {
					if ( _wCtrlCode != BN_CLICKED || !m_fOnAction || m_sSelEntry >= m_rRelocs.Entries().size() ) { return LSW_H_HANDLED; }
					const R::MX_ENTRY & eEntry = m_rRelocs.Entries()[m_sSelEntry];
					if ( _wId == MX_CI_STRUCTURE ) {
						if ( eEntry.sBlock < m_rRelocs.Blocks().size() && m_rRelocs.Blocks()[eEntry.sBlock].bHeaderFile ) {
							m_fOnAction( MX_A_STRUCTURE, m_rRelocs.Blocks()[eEntry.sBlock].ui64HeaderOffset, 8 );
						}
					}
					else if ( _wId == MX_CI_RECORD_IN_HEX ) {
						if ( eEntry.bRecordFile ) { m_fOnAction( MX_A_RECORD_IN_HEX, eEntry.ui64RecordOffset, eEntry.ui32RecordBytes ); }
					}
					else if ( _wId == MX_CI_TARGET_IN_HEX ) {
						if ( eEntry.bTargetFile && eEntry.ui32Width ) { m_fOnAction( MX_A_TARGET_IN_HEX, eEntry.ui64TargetOffset, eEntry.ui32Width ); }
					}
					else {
						uint64_t ui64Off = 0;
						if ( eEntry.bPointer && m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( eEntry.ui32PointerRva, ui64Off ) ) {
							m_fOnAction( m_rRelocs.SectionIsCode( eEntry.sPointerSection ) ? MX_A_FOLLOW_CODE : MX_A_FOLLOW_DATA, ui64Off, 1 );
						}
					}
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeRelocationsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeRelocationsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
