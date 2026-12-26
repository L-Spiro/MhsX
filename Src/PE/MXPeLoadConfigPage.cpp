#include "MXPeLoadConfigPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		typedef CPeLoadConfig											L;

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		void															AppendLower( std::wstring &_wsOut, const std::wstring &_wsText ) {
			for ( wchar_t wcChar : _wsText ) { _wsOut.push_back( (wcChar >= L'A' && wcChar <= L'Z') ? wchar_t( wcChar + 32 ) : wcChar ); }
			_wsOut.push_back( L' ' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													CheckMark() { return CSecureWString( 1, wchar_t( 0x2713 ) ); }

		CSecureWString													CrossMark() { return CSecureWString( 1, wchar_t( 0x2715 ) ); }

		CSecureWString													CautionMark() { return CSecureWString( 1, wchar_t( 0x26A0 ) ); }

	}

	// == CPeLoadConfigDiagram.
	/**
	 * Sets what is drawn.
	 *
	 * \param _ui32Mode The mode (MX_MODE).
	 * \param _dData The data.
	 **/
	void CPeLoadConfigDiagram::SetData( uint32_t _ui32Mode, const MX_DATA &_dData ) {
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
	COLORREF CPeLoadConfigDiagram::KindColor( uint8_t _ui8Kind ) {
		const MX_COLORS & cColors = Colors();
		switch ( _ui8Kind ) {
			case MX_BK_KNOWN : { return cColors.crAccent; }
			case MX_BK_NESTED : { return RGB( 0x8E, 0x6C, 0xD9 ); }
			case MX_BK_RESERVED : { return cColors.crDisabled; }
			case MX_BK_UNKNOWN : { return cColors.crWarning; }
			case MX_BK_TRUNCATED : { return cColors.crBad; }
			default : { return cColors.crSubtle; }
		}
	}

	/**
	 * Lays out and optionally draws the content.
	 *
	 * \param _hDc The device context, or NULL to measure only.
	 * \param _iWidth The width.
	 * \return Returns the height of the content.
	 **/
	int CPeLoadConfigDiagram::Render( HDC _hDc, int _iWidth ) const {
		const MX_COLORS & cColors = Colors();
		const int iSmallH = FontHeight( MX_F_SMALL );
		const int iMonoH = FontHeight( MX_F_MONO );
		const int iBoldH = FontHeight( MX_F_BOLD );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fText = [&]( const CSecureWString &_swsText, const LSW_RECT &_rRect, MX_FONTS _fFont, COLORREF _crColor, UINT _uiFormat ) {
			if ( _hDc ) { Text( _hDc, _swsText.c_str(), _rRect, _fFont, _crColor, _uiFormat ); }
		};
		auto fLegend = [&]( int _iY, const std::vector<std::pair<COLORREF, CSecureWString>> &_vItems ) {
			int iX = 0;
			int iY = _iY;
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
		if ( m_ui32Mode == MX_M_ENTRY ) {
			const COLORREF crTarget = RGB( 0x3F, 0x7C, 0xA8 );
			const COLORREF crMeta = RGB( 0x8E, 0x6C, 0xD9 );
			const uint32_t ui32Total = 4 + std::min<uint32_t>( m_dData.ui32Extra, 15 );
			const int iGap = Scale( 4 );
			const int iBoxH = std::max( Scale( 30 ), iMonoH + Scale( 12 ) );
			const int iMinW = Scale( 34 );
			const int iPerRow = std::clamp( (_iWidth + iGap) / (iMinW + iGap), 1, int( ui32Total ) );
			const int iBoxW = std::max( (_iWidth - iGap * (iPerRow - 1)) / iPerRow, Scale( 20 ) );
			const int iRows = int( (ui32Total + uint32_t( iPerRow ) - 1) / uint32_t( iPerRow ) );
			for ( uint32_t I = 0; I < ui32Total && _hDc; ++I ) {
				const int iX = int( I % uint32_t( iPerRow ) ) * (iBoxW + iGap);
				const int iY = int( I / uint32_t( iPerRow ) ) * (iBoxH + iGap);
				const COLORREF crBox = I < 4 ? crTarget : crMeta;
				FillRoundRect( _hDc, LSW_RECT( iX, iY, iX + iBoxW, iY + iBoxH ), Scale( 4 ), Blend( cColors.crBack, crBox, 0.30 ), Blend( cColors.crBack, crBox, 0.45 ), true );
				fText( CPeFormat::Hex( I, 2 ).substr( 2 ), LSW_RECT( iX, iY, iX + iBoxW, iY + iBoxH ), MX_F_MONO, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			int iY = iRows * (iBoxH + iGap) - iGap + Scale( 10 );
			std::vector<std::pair<COLORREF, CSecureWString>> vLegend = { { crTarget, _DEC_WS_CE5239F7_Target_RVA + CPeFormat::Dot() + _DEC_WS_B157EFDA_4_bytes } };
			if ( ui32Total > 4 ) { vLegend.push_back( { crMeta, _DEC_WS_FC5BF2D2_Additional_metadata + CPeFormat::Dot() + CPeFormat::Dec( ui32Total - 4 ) + (ui32Total == 5 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes) } ); }
			iY = fLegend( iY, vLegend ) + Scale( 14 );
			if ( _hDc ) {
				LSW_RECT rLine( 0, iY, _iWidth, iY + 1 );
				::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			}
			iY += Scale( 14 );
			const LSW_RECT rStride( 0, iY, _iWidth, iY + iBoldH );
			fText( _DEC_WS_DCA2BADF_Stride_mask, rStride, MX_F_NORMAL, cColors.crText, uiLine );
			fText( CPeFormat::Hex( uint64_t( ui32Total - 4 ) << 28, 8 ), rStride, MX_F_BOLD, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			return iY + iBoldH;
		}

		const int iChip = std::max( Scale( 22 ), iMonoH + Scale( 6 ) );
		const int iStep = iChip + Scale( 3 );
		const int iLabelW = std::max( Scale( 64 ), _hDc ? TextWidth( _hDc, _DEC_WS_B0D105D5__0x0000.c_str(), MX_F_MONO ) + Scale( 10 ) : Scale( 64 ) );
		const int iAvail = std::max( _iWidth - iLabelW, iStep * 4 );
		const uint32_t ui32PerRow = (iAvail / iStep) >= 16 ? 16 : ((iAvail / iStep) >= 8 ? 8 : 4);
		const uint32_t ui32Count = uint32_t( m_dData.vKinds.size() );
		const uint32_t ui32First = m_dData.ui32Base - (m_dData.ui32Base % ui32PerRow);
		const uint32_t ui32End = m_dData.ui32Base + ui32Count;
		int iY = 0;
		bool bSeen[MX_BK_MISSING+1] = {};
		for ( uint32_t ui32Row = ui32First; ui32Row < ui32End; ui32Row += ui32PerRow ) {
			fText( _DEC_WS_7EBE16CD__ + CPeFormat::Hex( ui32Row, 4 ), LSW_RECT( 0, iY, iLabelW, iY + iChip ), MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			for ( uint32_t I = 0; I < ui32PerRow; ++I ) {
				const uint32_t ui32Off = ui32Row + I;
				if ( ui32Off < m_dData.ui32Base || ui32Off >= ui32End ) { continue; }
				const size_t sIdx = size_t( ui32Off - m_dData.ui32Base );
				const uint8_t ui8Kind = std::min<uint8_t>( m_dData.vKinds[sIdx], MX_BK_MISSING );
				bSeen[ui8Kind] = true;
				if ( !_hDc ) { continue; }
				const bool bSel = m_dData.ui32SelSize && ui32Off >= m_dData.ui32SelStart && ui32Off - m_dData.ui32SelStart < m_dData.ui32SelSize;
				const COLORREF crKind = KindColor( ui8Kind );
				const int iX = iLabelW + int( I ) * iStep + (I >= ui32PerRow / 2 && ui32PerRow >= 8 ? Scale( 6 ) : 0);
				LSW_RECT rChip( iX, iY, iX + iChip, iY + iChip );
				FillRoundRect( _hDc, rChip, Scale( 3 ), Blend( cColors.crBack, crKind, bSel ? 0.42 : 0.14 ), bSel ? cColors.crText : Blend( cColors.crBack, crKind, 0.5 ), true );
				const bool bHave = sIdx < m_dData.vBytes.size() && ui8Kind != MX_BK_MISSING;
				const CSecureWString swsByte = bHave ? CSecureWString( CPeFormat::Hex( m_dData.vBytes[sIdx], 2 ).substr( 2 ) ) : _DEC_WS_AF6115FE___;
				fText( swsByte, rChip, MX_F_MONO, bHave ? cColors.crText : cColors.crSubtle, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			}
			iY += iStep;
		}
		iY += Scale( 8 );
		const CSecureWString swsKinds[MX_BK_MISSING+1] = { _DEC_WS_357D4DB3_Known_field, _DEC_WS_E914EED6_Nested_structure, _DEC_WS_B4D48994_Reserved, _DEC_WS_1C3FFE9F_Unknown_trailing, _DEC_WS_995AF92B_Truncated_field, _DEC_WS_67249793_Declared__not_readable };
		std::vector<std::pair<COLORREF, CSecureWString>> vLegend;
		for ( uint8_t I = 0; I <= MX_BK_MISSING; ++I ) {
			if ( bSeen[I] ) { vLegend.push_back( { KindColor( I ), swsKinds[I] } ); }
		}
		if ( m_dData.ui32SelSize ) { vLegend.push_back( { cColors.crText, _DEC_WS_7E0BC5BE_Selected_field__outlined_ } ); }
		return fLegend( iY, vLegend );
	}

	// == CPeLoadConfigPage.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeLoadConfigPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSelField = SIZE_MAX;
		m_sSelEntry = SIZE_MAX;
		m_vShown.clear();
		m_vSummary.clear();
		m_swsMessage.clear();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptList && !CreateChildren() ) { return false; }
			m_lcConfig.Load( (*m_ppoPeObject) );
			if ( m_lcConfig.Present() ) {
				uint64_t ui64Off = 0;
				const bool bFile = m_lcConfig.DirectoryOffset( ui64Off );
				m_vSummary.push_back( { _DEC_WS_C72EEBE5_Directory_RVA_, CPeFormat::Hex( m_lcConfig.DirectoryRva(), 8 ) } );
				m_vSummary.push_back( { _DEC_WS_A4A30FDE_File_offset_, bFile ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash() } );
				m_vSummary.push_back( { _DEC_WS_855DAB8A_Directory_size_, CPeFormat::Dec( m_lcConfig.DirectorySize() ) + _DEC_WS_5259A5D4__B__ + CPeFormat::Hex( m_lcConfig.DirectorySize(), 1 ) + _DEC_WS_90B077E1__ } );
				m_vSummary.push_back( { _DEC_WS_E0E21C25_Declared_size_, CPeFormat::Dec( m_lcConfig.DeclaredSize() ) + _DEC_WS_4C8F16E1__B } );
				const CSecureWString swsSect = SectionName( m_lcConfig.DirectorySection() );
				m_vSummary.push_back( { _DEC_WS_DDE0D8FA_Section_, swsSect.size() ? swsSect : CPeFormat::Dash() } );
			}
			m_ui32Extra = m_lcConfig.GuardStride() - 4;
			if ( m_pwExtra ) { ::SendMessageW( m_pwExtra->Wnd(), CB_SETCURSEL, m_ui32Extra, 0 ); }
			m_ui32Table = L::MX_TB_GFIDS;
			for ( uint32_t I = 0; I < L::MX_TB_TOTAL; ++I ) {
				if ( m_lcConfig.Table( I ).bPresent ) {
					m_ui32Table = I;
					break;
				}
			}
			if ( m_pwTableChoice ) { ::SendMessageW( m_pwTableChoice->Wnd(), CB_SETCURSEL, m_ui32Table, 0 ); }
			const size_t sFlags = m_lcConfig.FindField( _DEC_WS_DDED47FD_GuardFlags );
			m_sSelField = (sFlags != SIZE_MAX && m_lcConfig.Fields()[sFlags].ui32Available) ? sFlags : (m_lcConfig.Fields().size() ? 0 : SIZE_MAX);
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
	 * Gets the number of fields stored in the structure.
	 *
	 * \return Returns the number of known fields that are completely present.
	 **/
	size_t CPeLoadConfigPage::StoredCount() const {
		size_t sRet = 0;
		for ( auto & aField : m_lcConfig.Fields() ) {
			if ( aField.ui32Size && aField.ui32Available == aField.ui32Size ) { ++sRet; }
		}
		return sRet;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selected field.
	 **/
	CSecureWString CPeLoadConfigPage::StatusText() const {
		const L::MX_FIELD * pfField = SelectedField();
		if ( pfField ) { return CSecureWString( pfField->wsName ) + CPeFormat::Dot() + _DEC_WS_7EBE16CD__ + CPeFormat::Hex( pfField->ui32Offset, 3 ) + CPeFormat::Dot() + ValueText( (*pfField) ); }
		if ( m_sSelField == m_lcConfig.Fields().size() && TrailingSize() ) {
			return _DEC_WS_77FBDAC3_Unknown_trailing_data + CPeFormat::Dot() + _DEC_WS_7EBE16CD__ + CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ) + CPeFormat::Dot() + CPeFormat::Dec( TrailingSize() ) + _DEC_WS_4C8F16E1__B;
		}
		return CSecureWString();
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary and the shown fields.
	 **/
	CSecureWString CPeLoadConfigPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_FFEF4E12_Load_Configuration + CPeFormat::Dot() + (m_lcConfig.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + CPeFormat::Dot() + CSecureWString( m_lcConfig.Exceptions().ArchName() );
		AppendCrLf( swsRet );
		for ( auto & aPart : m_vSummary ) {
			swsRet += aPart.first + _DEC_WS_E96CCF45__ + aPart.second;
			AppendCrLf( swsRet );
		}
		for ( auto & aMit : m_lcConfig.Mitigations() ) {
			swsRet += CSecureWString( aMit.wsName ) + _DEC_WS_5F1EEC4E___ + CSecureWString( aMit.wsResult );
			AppendCrLf( swsRet );
		}
		AppendCrLf( swsRet );
		const CSecureWString swsTitles[6] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_D902CC4C_Field_Name, _DEC_WS_DCB67730_Value, _DEC_WS_57F28B54_Size, _DEC_WS_2CECF817_Type, _DEC_WS_6252FDFF_State };
		for ( size_t I = 0; I < 6; ++I ) {
			if ( I ) { swsRet.push_back( L'\t' ); }
			swsRet += swsTitles[I];
		}
		AppendCrLf( swsRet );
		for ( size_t sIdx : m_vShown ) {
			const std::vector<CSecureWString> vCells = FieldCells( sIdx );
			for ( size_t I = 0; I < vCells.size(); ++I ) {
				if ( I ) { swsRet.push_back( L'\t' ); }
				swsRet += vCells[I];
			}
			AppendCrLf( swsRet );
		}
		return swsRet;
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeLoadConfigPage::CreateChildren() {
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
		auto fColumns = [&]( CPeTable * _ptTable, const std::vector<CSecureWString> &_vTitles, const std::vector<int> &_vWidths, size_t _sStretch, size_t _sMonoEnd ) {
			std::vector<CPeTable::MX_COLUMN> vColumns( _vTitles.size() );
			for ( size_t I = 0; I < vColumns.size(); ++I ) {
				vColumns[I].swsTitle = _vTitles[I];
				vColumns[I].iWidth = I < _vWidths.size() ? _vWidths[I] : 100;
				vColumns[I].bMono = I < _sMonoEnd;
			}
			if ( _sStretch < vColumns.size() ) { vColumns[_sStretch].bStretch = true; }
			_ptTable->SetColumns( vColumns );
		};

		m_pwDirectoryInHex = fNative( LSW_LT_BUTTON, MX_CI_DIRECTORY_IN_HEX, BS_PUSHBUTTON, 0 );
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwGroup = fNative( LSW_LT_COMBOBOX, MX_CI_GROUP, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwShow = fNative( LSW_LT_COMBOBOX, MX_CI_SHOW, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwDirectoryInHex || !m_pwFilter || !m_pwGroup || !m_pwShow || !m_pwAddresses ) { return false; }
		::SetWindowTextW( m_pwDirectoryInHex->Wnd(), _DEC_WS_385FA715_Directory_in_Hex.c_str() );
		{
			const CSecureWString swsCue = _DEC_WS_FA9056C1_Filter_fields + Ellipsis();
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		{
			std::vector<CSecureWString> vGroups = { _DEC_WS_21F362E3_All_groups };
			for ( uint32_t I = 0; I < L::MX_G_TOTAL; ++I ) { vGroups.push_back( CSecureWString( L::GroupName( I ) ) ); }
			fItems( m_pwGroup, vGroups, m_ui32Group );
		}
		fItems( m_pwShow, { _DEC_WS_AF7BB81B_All_fields, _DEC_WS_831D42F4_Fields_present, _DEC_WS_D10AACED_Nonzero_only, _DEC_WS_820FF6F5_Zero___null_only, _DEC_WS_FBBC5D1E_Not_present }, m_ui32Show );
		fItems( m_pwAddresses, { _DEC_WS_6CA0D601_Preferred_VA, _DEC_WS_7D43A818_RVA, _DEC_WS_7A0DC64C_File_Offset }, m_ui32AddressMode );

		m_ptList = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_LIST, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptList ) { return false; }
		m_ptList->SetSortable( true );
		m_ptList->SetMultiSelect( true );
		m_ptList->SetEmptyText( _DEC_WS_EBCBABD0_No_fields_match_ );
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
			const L::MX_FIELD * pfField = SelectedField();
			if ( pfField && pfField->ui32Table != L::MX_TB_NONE && m_lcConfig.Table( pfField->ui32Table ).bPresent ) {
				InspectTable( pfField->ui32Table );
				return;
			}
			uint64_t ui64Off = 0;
			if ( pfField && m_fOnAction && FieldFileOffset( (*pfField), ui64Off ) ) { m_fOnAction( MX_A_FIELD_IN_HEX, ui64Off, std::max<uint32_t>( pfField->ui32Available, 1 ) ); }
		} );
		m_ptList->SetOnContextMenu( [this]( INT _iX, INT _iY ) {
			try {
				return ListMenu( _iX, _iY );
			}
			catch ( ... ) { return true; }
		} );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 6 );
			const CSecureWString swsTitles[6] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_D902CC4C_Field_Name, _DEC_WS_DCB67730_Value, _DEC_WS_57F28B54_Size, _DEC_WS_2CECF817_Type, _DEC_WS_6252FDFF_State };
			const int iWidths[6] = { 70, 250, 170, 50, 110, 90 };
			for ( size_t I = 0; I < 6; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
			}
			vColumns[0].bMono = vColumns[2].bMono = true;
			vColumns[1].bStretch = true;
			vColumns[1].bTextSort = vColumns[4].bTextSort = vColumns[5].bTextSort = true;
			m_ptList->SetColumns( vColumns );
			m_ptList->SetSort( 0, false );
		}

		const CSecureWString swsButtons[2] = { _DEC_WS_0881D48F_Field_in_Hex, _DEC_WS_1B58F260_Follow_Pointer };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_FIELD_IN_HEX + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_95B1DF7F_Field_Details, _DEC_WS_554A0435_Guard_Flags, _DEC_WS_918C982F_Referenced_Tables, _DEC_WS_8F7E5957_Mitigations, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_59F158BE_Validation } );
		m_ptsTabs->SetSelected( MX_IT_FLAGS, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgLeft = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_LEFT_GRID ), this );
		m_ppgRight = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_RIGHT_GRID ), this );
		m_ptFlags = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_FLAGS, WS_TABSTOP | WS_VSCROLL ), this );
		m_plcdDiagram = new( std::nothrow ) CPeLoadConfigDiagram( ChildLayout( MX_CI_DIAGRAM ), this );
		m_ptTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptMitigations = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_MITIGATIONS, WS_TABSTOP | WS_VSCROLL ), this );
		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ppgLeft || !m_ppgRight || !m_ptFlags || !m_plcdDiagram || !m_ptTable || !m_ptMitigations || !m_ptChecks ) { return false; }

		const CSecureWString swsDetail[2] = { _DEC_WS_EDE8AF55_Inspect_Referenced_Table, _DEC_WS_86554510_Slot_Target_in_Hex };
		for ( size_t I = 0; I < std::size( m_pwDetailButtons ); ++I ) {
			m_pwDetailButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_INSPECT_TABLE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwDetailButtons[I] ) { return false; }
			::SetWindowTextW( m_pwDetailButtons[I]->Wnd(), swsDetail[I].c_str() );
		}
		m_pwShowClear = fNative( LSW_LT_CHECK, MX_CI_SHOW_CLEAR, BS_AUTOCHECKBOX, 0 );
		m_pwExtra = fNative( LSW_LT_COMBOBOX, MX_CI_EXTRA, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwTableChoice = fNative( LSW_LT_COMBOBOX, MX_CI_TABLE_CHOICE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwScope = fNative( LSW_LT_COMBOBOX, MX_CI_SCOPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwShowClear || !m_pwExtra || !m_pwTableChoice || !m_pwScope ) { return false; }
		::SetWindowTextW( m_pwShowClear->Wnd(), _DEC_WS_3C4626C6_Show_clear_flags.c_str() );
		{
			std::vector<CSecureWString> vExtra;
			for ( uint32_t I = 0; I < 16; ++I ) { vExtra.push_back( CPeFormat::Dec( I ) ); }
			fItems( m_pwExtra, vExtra, m_ui32Extra );
			std::vector<CSecureWString> vTables;
			const CSecureWString swsShort[L::MX_TB_TOTAL] = { _DEC_WS_9E51797E_GFIDS__CFG_functions_, _DEC_WS_BCCEC047_Address_taken_IAT, _DEC_WS_56E6D0A7_Long_jump_targets, _DEC_WS_CC7B6096_EH_continuation_targets, _DEC_WS_E920C5C6_SafeSEH_handlers };
			for ( uint32_t I = 0; I < L::MX_TB_TOTAL; ++I ) { vTables.push_back( swsShort[I] ); }
			fItems( m_pwTableChoice, vTables, m_ui32Table );
			fItems( m_pwScope, { _DEC_WS_7FC0B9CF_Selected_field, _DEC_WS_6BAAA772_Entire_directory }, m_bRawAll ? 1 : 0 );
		}
		const CSecureWString swsTable[5] = { _DEC_WS_7C175D4E_Table_in_Hex, _DEC_WS_1DF44433_Entry_in_Hex, _DEC_WS_80802F30_Target_in_Hex, _DEC_WS_BB75DE3C_Disassemble_Target, _DEC_WS_F3468AE4_Go_to_Import };
		for ( size_t I = 0; I < std::size( m_pwTableButtons ); ++I ) {
			m_pwTableButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_TABLE_IN_HEX + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwTableButtons[I] ) { return false; }
			::SetWindowTextW( m_pwTableButtons[I]->Wnd(), swsTable[I].c_str() );
		}

		fColumns( m_ptFlags, { _DEC_WS_1FED6F30_Bit_mask, _DEC_WS_519A7DDB_Flag__IMAGE_GUARD_ + Ellipsis() + _DEC_WS_90B077E1__, _DEC_WS_6252FDFF_State, _DEC_WS_F08CC99E_Meaning }, { 96, 290, 70, 300 }, 3, 1 );
		m_ptFlags->SetSortable( false );
		m_ptFlags->SetEmptyText( _DEC_WS_2DA6FABD_No_guard_flags_are_set_ );
		fColumns( m_ptTable, { _DEC_WS_70659EFF__, _DEC_WS_6386A862_Entry_Offset, _DEC_WS_B18F1492_Target_Address, _DEC_WS_B6625642_Metadata, _DEC_WS_14544FB2_Symbol___Target }, { 54, 100, 150, 170, 240 }, 4, 3 );
		m_ptTable->SetSortable( true );
		m_ptTable->SetEmptyText( _DEC_WS_801FE955_The_table_is_empty_or_not_present_ );
		m_ptTable->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			UpdateButtons();
		} );
		m_ptTable->SetOnActivate( [this]( uint32_t _ui32Id ) {
			const auto & tTable = m_lcConfig.Table( m_ui32Table );
			if ( size_t( _ui32Id ) >= tTable.vEntries.size() || !m_fOnAction ) { return; }
			const auto & eEntry = tTable.vEntries[_ui32Id];
			if ( eEntry.tTarget.bFile ) { m_fOnAction( MX_A_TARGET_IN_HEX, eEntry.tTarget.ui64Offset, 1 ); }
		} );
		fColumns( m_ptMitigations, { _DEC_WS_14ADD889_Mitigation, _DEC_WS_14C6C425_Result, _DEC_WS_F5173546_Evidence }, { 170, 230, 360 }, 2, 0 );
		m_ptMitigations->SetSortable( false );
		m_ptMitigations->SetEmptyText( _DEC_WS_506FE24C_No_load_configuration_ );
		fColumns( m_ptChecks, { _DEC_WS_FD4F8317_Check, _DEC_WS_14C6C425_Result, _DEC_WS_BD9B3216_Details }, { 220, 110, 360 }, 2, 0 );
		m_ptChecks->SetSortable( false );
		m_ptChecks->SetEmptyText( _DEC_WS_7F98D2B8_Nothing_to_check_ );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeLoadConfigPage::Layout() {
		if ( !m_ptList || !m_pwFilter || !m_pwGroup || !m_pwShow || !m_pwAddresses || !m_pwDirectoryInHex || !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_ptFlags ||
			!m_plcdDiagram || !m_ptTable || !m_ptMitigations || !m_ptChecks || !m_pwShowClear || !m_pwExtra || !m_pwTableChoice || !m_pwScope ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const bool bPresent = m_lcConfig.Present();
		HDC hDc = ::GetDC( Wnd() );
		int iLabelW[4] = {};
		int iBottom = Scale( 80 );
		if ( hDc ) {
			iLabelW[0] = TextWidth( hDc, _DEC_WS_F8C1C572_Group_.c_str(), MX_F_NORMAL );
			iLabelW[1] = TextWidth( hDc, _DEC_WS_A2FA2774_Show_.c_str(), MX_F_NORMAL );
			iLabelW[2] = TextWidth( hDc, _DEC_WS_AFE84ACB_Addresses_.c_str(), MX_F_NORMAL );
			iLabelW[3] = TextWidth( hDc, _DEC_WS_0C05AC48_Additional_metadata_bytes.c_str(), MX_F_NORMAL );
			iBottom = SummaryBottom( hDc, false );
			::ReleaseDC( Wnd(), hDc );
		}
		m_iCardsTop = iBottom + Scale( 14 );
		int iY = m_iCardsTop;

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
			::EnableWindow( m_pwDirectoryInHex->Wnd(), (bPresent && m_lcConfig.Bytes().size()) ? TRUE : FALSE );
		}

		CWidget * pwMain[] = { m_pwFilter, m_pwGroup, m_pwShow, m_pwAddresses, m_ptList, m_pwButtons[0], m_pwButtons[1], m_ptsTabs };
		for ( auto aControl : pwMain ) { fShow( aControl, bPresent ); }
		const size_t sTab = bPresent ? m_ptsTabs->Selected() : SIZE_MAX;
		fShow( m_ppgLeft, sTab == MX_IT_DETAILS );
		fShow( m_ppgRight, sTab == MX_IT_DETAILS );
		fShow( m_pwDetailButtons[0], sTab == MX_IT_DETAILS );
		fShow( m_pwDetailButtons[1], sTab == MX_IT_DETAILS );
		fShow( m_pwShowClear, sTab == MX_IT_FLAGS );
		fShow( m_ptFlags, sTab == MX_IT_FLAGS );
		fShow( m_pwExtra, sTab == MX_IT_FLAGS );
		fShow( m_plcdDiagram, sTab == MX_IT_FLAGS || sTab == MX_IT_RAW );
		fShow( m_pwTableChoice, sTab == MX_IT_TABLES );
		fShow( m_ptTable, sTab == MX_IT_TABLES );
		for ( auto aButton : m_pwTableButtons ) { fShow( aButton, sTab == MX_IT_TABLES ); }
		fShow( m_ptMitigations, sTab == MX_IT_MITIGATIONS );
		fShow( m_pwScope, sTab == MX_IT_RAW );
		fShow( m_ptChecks, sTab == MX_IT_VALIDATION );
		m_rEntryCard = LSW_RECT();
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
			const int iRow1 = iY + iPad;
			const int iRight = iMargin + iWidth - iPad;
			const int iGroupW = Scale( 190 ), iShowW = Scale( 130 ), iAddrW = Scale( 140 );
			int iX = iRight - iShowW;
			fPlace( m_pwShow, iX, iRow1, iShowW, iDrop );
			iX -= Scale( 8 ) + iLabelW[1];
			m_ptLabels[1] = { iX, iRow1 };
			iX -= Scale( 16 ) + iGroupW;
			fPlace( m_pwGroup, iX, iRow1, iGroupW, iDrop );
			iX -= Scale( 8 ) + iLabelW[0];
			m_ptLabels[0] = { iX, iRow1 };
			fPlace( m_pwFilter, iMargin + iPad, iRow1, std::max( iX - Scale( 16 ) - (iMargin + iPad), Scale( 100 ) ), m_iCtrlH );
			const int iRow2 = iRow1 + m_iCtrlH + Scale( 10 );
			m_ptLabels[2] = { iMargin + iPad, iRow2 };
			fPlace( m_pwAddresses, iMargin + iPad + iLabelW[2] + Scale( 8 ), iRow2, iAddrW, iDrop );
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow2 + m_iCtrlH + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}

		{
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			const int iListH = CPeTable::HeightForRows( std::clamp<size_t>( m_vShown.size(), 6, 14 ) );
			fPlace( m_ptList, iMargin + 1, iY + 1, iWidth - 2, iListH );
			m_iListFootY = iY + 1 + iListH;
			m_rListCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iListFootY + iFootH );
			iY = m_rListCard.bottom + iGap;
		}

		{
			const int iInner = iWidth - iPad * 2;
			const int iLeft = iMargin + iPad;
			m_iInspectorHeadY = iY + iPad;
			const int iHeadH = std::max( FontHeight( MX_F_BOLD ) + Scale( 2 ), iButtonH );
			{
				int iX = iMargin + iWidth - iPad;
				for ( size_t I = std::size( m_pwButtons ); I-- > 0; ) {
					const int iW = ButtonWidth( m_pwButtons[I] );
					iX -= iW;
					fPlace( m_pwButtons[I], iX, m_iInspectorHeadY, iW, iButtonH );
					iX -= Scale( 8 );
				}
			}
			const int iTabsTop = m_iInspectorHeadY + iHeadH + Scale( 10 );
			fPlace( m_ptsTabs, iLeft, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
			m_iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iContentBottom = m_iContentTop;
			const int iColGap = Scale( 24 );
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 8 );
			if ( sTab == MX_IT_DETAILS ) {
				int iX = iLeft;
				for ( auto aButton : m_pwDetailButtons ) {
					const int iW = ButtonWidth( aButton );
					fPlace( aButton, iX, m_iContentTop, iW, iButtonH );
					iX += iW + Scale( 8 );
				}
				const int iTop = m_iContentTop + iButtonH + Scale( 12 );
				const bool bTwo = iInner >= Scale( 640 );
				const int iColW = bTwo ? (iInner - iColGap) / 2 : iInner;
				const int iLeftH = std::max( m_ppgLeft->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgLeft, iLeft, iTop, iColW, iLeftH );
				const int iRightX = bTwo ? iLeft + iColW + iColGap : iLeft;
				const int iRightY = bTwo ? iTop : iTop + iLeftH + Scale( 14 );
				const int iRightH = std::max( m_ppgRight->PreferredHeight( iColW ), Scale( 24 ) );
				fPlace( m_ppgRight, iRightX, iRightY, iColW, iRightH );
				iContentBottom = std::max( iTop + iLeftH, iRightY + iRightH );
			}
			else if ( sTab == MX_IT_FLAGS ) {
				m_iTabHeadY = m_iContentTop;
				const int iCheckW = ButtonWidth( m_pwShowClear ) + Scale( 8 );
				fPlace( m_pwShowClear, iLeft + iInner - iCheckW, m_iTabHeadY, iCheckW, iLineH );
				const int iTableTop = m_iTabHeadY + iLineH + Scale( 6 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptFlags->RowCount(), 2, 20 ) );
				fPlace( m_ptFlags, iLeft, iTableTop, iInner, iTableH );
				m_iNoteY = iTableTop + iTableH + Scale( 6 );
				const int iCardTop = m_iNoteY + FontHeight( MX_F_SMALL ) * 2 + Scale( 14 );
				const int iCardW = std::min( iInner, Scale( 760 ) );
				const int iCardPad = Scale( 16 );
				const int iComboTop = iCardTop + iCardPad + FontHeight( MX_F_BOLD ) + Scale( 14 );
				m_ptTabLabel = { iLeft + iCardPad, iComboTop };
				const int iComboX = iLeft + iCardPad + std::min( iLabelW[3], Scale( 200 ) ) + Scale( 16 );
				fPlace( m_pwExtra, iComboX, iComboTop, std::max( iLeft + iCardW - iCardPad - iComboX, Scale( 80 ) ), iDrop );
				const int iDiagTop = iComboTop + m_iCtrlH + Scale( 14 );
				const int iDiagW = iCardW - iCardPad * 2;
				const int iDiagH = m_plcdDiagram->PreferredHeight( iDiagW );
				fPlace( m_plcdDiagram, iLeft + iCardPad, iDiagTop, iDiagW, iDiagH );
				m_rEntryCard = LSW_RECT( iLeft, iCardTop, iLeft + iCardW, iDiagTop + iDiagH + iCardPad );
				iContentBottom = m_rEntryCard.bottom;
			}
			else if ( sTab == MX_IT_TABLES ) {
				int iLabW = Scale( 50 );
				HDC hDcT = ::GetDC( Wnd() );
				if ( hDcT ) {
					iLabW = TextWidth( hDcT, _DEC_WS_8CEBFE23_Table_.c_str(), MX_F_NORMAL );
					::ReleaseDC( Wnd(), hDcT );
				}
				m_ptTabLabel = { iLeft, m_iContentTop };
				fPlace( m_pwTableChoice, iLeft + iLabW + Scale( 8 ), m_iContentTop, Scale( 220 ), iDrop );
				m_iTabHeadY = m_iContentTop + m_iCtrlH + Scale( 8 );
				int iX = iLeft;
				int iRowY = m_iTabHeadY + iLineH + Scale( 4 );
				for ( auto aButton : m_pwTableButtons ) {
					const int iW = ButtonWidth( aButton );
					if ( iX + iW > iLeft + iInner && iX > iLeft ) {
						iX = iLeft;
						iRowY += iButtonH + Scale( 6 );
					}
					fPlace( aButton, iX, iRowY, iW, iButtonH );
					iX += iW + Scale( 8 );
				}
				const int iTableTop = iRowY + iButtonH + Scale( 10 );
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptTable->RowCount(), 3, 14 ) );
				fPlace( m_ptTable, iLeft, iTableTop, iInner, iTableH );
				m_iNoteY = iTableTop + iTableH + Scale( 6 );
				iContentBottom = m_iNoteY + FontHeight( MX_F_SMALL ) * 2 + Scale( 4 );
			}
			else if ( sTab == MX_IT_MITIGATIONS ) {
				const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptMitigations->RowCount(), 3, 18 ) );
				fPlace( m_ptMitigations, iLeft, m_iContentTop, iInner, iTableH );
				m_iNoteY = m_iContentTop + iTableH + Scale( 6 );
				iContentBottom = m_iNoteY + FontHeight( MX_F_SMALL ) * 2 + Scale( 4 );
			}
			else if ( sTab == MX_IT_RAW ) {
				int iLabW = Scale( 50 );
				HDC hDcT = ::GetDC( Wnd() );
				if ( hDcT ) {
					iLabW = TextWidth( hDcT, _DEC_WS_0C781F32_Scope_.c_str(), MX_F_NORMAL );
					::ReleaseDC( Wnd(), hDcT );
				}
				m_ptTabLabel = { iLeft, m_iContentTop };
				fPlace( m_pwScope, iLeft + iLabW + Scale( 8 ), m_iContentTop, Scale( 170 ), iDrop );
				m_iTabHeadY = m_iContentTop + m_iCtrlH + Scale( 8 );
				const int iDiagTop = m_iTabHeadY + iLineH + Scale( 4 );
				const int iW = std::min( iInner, Scale( 820 ) );
				const int iH = m_plcdDiagram->PreferredHeight( iW );
				fPlace( m_plcdDiagram, iLeft, iDiagTop, iW, iH );
				iContentBottom = iDiagTop + iH;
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
	 * Applies the filters and fills the list.
	 **/
	void CPeLoadConfigPage::ApplyFilter() {
		const size_t sTotal = m_lcConfig.Fields().size() + (TrailingSize() ? 1 : 0);
		m_vShown.clear();
		bool bSelShown = false;
		for ( size_t I = 0; I < sTotal; ++I ) {
			if ( !Matches( I ) ) { continue; }
			m_vShown.push_back( I );
			if ( I == m_sSelField ) { bSelShown = true; }
		}
		if ( !bSelShown ) { m_sSelField = m_vShown.size() ? m_vShown[0] : SIZE_MAX; }
		FillList();
	}

	/**
	 * Fills the list from m_vShown.
	 **/
	void CPeLoadConfigPage::FillList() {
		if ( !m_ptList ) { return; }
		const MX_COLORS & cColors = Colors();
		const auto & vFields = m_lcConfig.Fields();
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vShown.size() );
		for ( size_t sIdx : m_vShown ) {
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( sIdx );
			rRow.vCells = FieldCells( sIdx );
			if ( sIdx < vFields.size() ) {
				const L::MX_FIELD & fField = vFields[sIdx];
				const bool bEmpty = fField.ui32State == L::MX_FS_ZERO || fField.ui32State == L::MX_FS_NOT_PRESENT || fField.ui32State == L::MX_FS_NA;
				rRow.vSortKeys = { fField.ui32Offset, 0, fField.ui64Value, fField.ui32Size, 0, 0 };
				rRow.vColors = { cColors.crSubtle, fField.ui32Available ? CLR_INVALID : cColors.crSubtle, bEmpty ? cColors.crSubtle : CLR_INVALID, cColors.crSubtle, CLR_INVALID, StateColor( fField.ui32State ) };
				rRow.ui32Indent = fField.bNested ? 1 : 0;
			}
			else {
				rRow.vSortKeys = { m_lcConfig.KnownSize(), 0, TrailingSize(), TrailingSize(), 0, 0 };
				rRow.vColors = { cColors.crSubtle, cColors.crWarning, CLR_INVALID, cColors.crSubtle, CLR_INVALID, cColors.crWarning };
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_ptList->SetRows( vRows );
		if ( m_sSelField != SIZE_MAX ) { m_ptList->SetSelectedId( uint32_t( m_sSelField ), false ); }
	}

	/**
	 * Fills the inspector for the selected field.
	 **/
	void CPeLoadConfigPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_ppgLeft || !m_ppgRight || !m_ptFlags || !m_plcdDiagram || !m_ptTable || !m_ptMitigations || !m_ptChecks ) { return; }
		const MX_COLORS & cColors = Colors();
		const size_t sTab = m_ptsTabs->Selected();
		UpdateButtons();
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fTarget = [&]( CPePropertyGrid::MX_GROUP &_gGroup, const L::MX_TARGET &_tTarget ) {
			fProp( _gGroup, _DEC_WS_CE5239F7_Target_RVA, CPeFormat::Hex( _tTarget.ui32Rva, 8 ), true );
			fProp( _gGroup, _DEC_WS_DB0858D3_Target_VA, VaText( m_lcConfig.ImageBase() + _tTarget.ui32Rva ), true );
			fProp( _gGroup, _DEC_WS_7A0DC64C_File_Offset, _tTarget.bFile ? CPeFormat::Hex( _tTarget.ui64Offset, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, _tTarget.bFile );
			const CSecureWString swsSect = SectionName( _tTarget.sSection );
			fProp( _gGroup, _DEC_WS_E2CE4373_Section, swsSect.size() ? swsSect : _DEC_WS_9E056FF6_Headers_or_outside_every_section, false );
			fProp( _gGroup, _DEC_WS_EB6433CF_Symbol, _tTarget.sSymbol.size() ? DisplayName( _tTarget.sSymbol ) : _DEC_WS_DFA2AFF1_None, false );
			fProp( _gGroup, _DEC_WS_2A947FEA_File_backed, _tTarget.bFile ? _DEC_WS_4DAA7349_Yes : _DEC_WS_A8103C95_No__zero_filled_at_load_time_, false );
		};
		auto fNote = []( const std::vector<std::wstring> &_vLines ) {
			CSecureWString swsRet;
			for ( auto & aLine : _vLines ) {
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += CSecureWString( aLine );
			}
			return swsRet;
		};

		if ( sTab == MX_IT_VALIDATION ) {
			std::vector<CPeTable::MX_ROW> vRows;
			for ( uint32_t I = 0; I < L::MX_C_TOTAL; ++I ) {
				const L::MX_CHECK & cCheck = m_lcConfig.Check( I );
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = I;
				CSecureWString swsResult;
				COLORREF crResult = cColors.crSubtle;
				switch ( cCheck.ui32Result ) {
					case L::MX_R_PASS : { swsResult = CheckMark() + _DEC_WS_48E57C1F__Pass; crResult = cColors.crGood; break; }
					case L::MX_R_INFO : { swsResult = _DEC_WS_6F8F552A_Note; break; }
					case L::MX_R_WARNING : { swsResult = CautionMark() + _DEC_WS_8ECBC71B__Warning; crResult = cColors.crWarning; break; }
					case L::MX_R_FAIL : { swsResult = CrossMark() + _DEC_WS_00B28372__Fail; crResult = cColors.crBad; break; }
					default : { swsResult = _DEC_WS_303A9740_Not_applicable; }
				}
				rRow.vCells = { CSecureWString( L::CheckName( I ) ), swsResult, CSecureWString( cCheck.wsDetails ) };
				rRow.vColors = { CLR_INVALID, crResult, CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
			return;
		}

		if ( sTab == MX_IT_MITIGATIONS ) {
			std::vector<CPeTable::MX_ROW> vRows;
			const auto & vMits = m_lcConfig.Mitigations();
			for ( size_t I = 0; I < vMits.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { CSecureWString( vMits[I].wsName ), MitigationLabel( vMits[I] ), CSecureWString( vMits[I].wsEvidence ) };
				rRow.vColors = { CLR_INVALID, MitigationColor( vMits[I].ui32Status ), cColors.crSubtle };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptMitigations->SetRows( vRows );
			return;
		}

		if ( sTab == MX_IT_FLAGS ) {
			std::vector<CPeTable::MX_ROW> vRows;
			const uint32_t ui32Flags = m_lcConfig.GuardFlags();
			uint32_t ui32Known = L::MX_GF_CF_FUNCTION_TABLE_SIZE_MASK;
			for ( size_t I = 0; I < L::GuardFlagCount(); ++I ) {
				std::wstring wsName, wsMeaning;
				const uint32_t ui32Mask = L::GuardFlag( I, wsName, wsMeaning );
				ui32Known |= ui32Mask;
				const bool bSet = (ui32Flags & ui32Mask) != 0;
				if ( !bSet && !m_bShowClear ) { continue; }
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { CPeFormat::Hex( ui32Mask, 8 ), CSecureWString( wsName ), bSet ? (CheckMark() + _DEC_WS_A06ECA0C__Set) : _DEC_WS_2470DE02_Clear, CSecureWString( wsMeaning ) };
				rRow.vColors = { cColors.crSubtle, bSet ? CLR_INVALID : cColors.crSubtle, bSet ? cColors.crGood : cColors.crSubtle, bSet ? CLR_INVALID : cColors.crSubtle };
				vRows.push_back( std::move( rRow ) );
			}
			for ( uint32_t I = 0; I < 32; ++I ) {
				const uint32_t ui32Mask = 1U << I;
				if ( !(ui32Flags & ui32Mask) || (ui32Known & ui32Mask) ) { continue; }
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = 0x100 + I;
				rRow.vCells = { CPeFormat::Hex( ui32Mask, 8 ), _DEC_WS_C8A68BE3_Unknown__bit_ + CPeFormat::Dec( I ) + _DEC_WS_90B077E1__, CautionMark() + _DEC_WS_A06ECA0C__Set, _DEC_WS_6C89AD64_Not_defined_by_any_known_Windows_SDK_ };
				rRow.vColors = { cColors.crSubtle, cColors.crWarning, cColors.crWarning, cColors.crSubtle };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptFlags->SetRows( vRows );
			CPeLoadConfigDiagram::MX_DATA dEntry;
			dEntry.bValid = true;
			dEntry.ui32Extra = m_ui32Extra;
			m_plcdDiagram->SetData( CPeLoadConfigDiagram::MX_M_ENTRY, dEntry );
			return;
		}

		if ( sTab == MX_IT_TABLES ) {
			const L::MX_TABLE & tTable = m_lcConfig.Table( m_ui32Table );
			std::vector<CPeTable::MX_ROW> vRows;
			const size_t sLimit = std::min<size_t>( tTable.vEntries.size(), 50000 );
			vRows.reserve( sLimit );
			if ( !m_ppoPeObject ) { return; }
			const auto & vFuncs = m_ppoPeObject->ImportFunctions();
			const auto & vMods = m_ppoPeObject->ImportModules();
			for ( size_t I = 0; I < sLimit; ++I ) {
				const L::MX_TABLE_ENTRY & eEntry = tTable.vEntries[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				CSecureWString swsTarget;
				if ( eEntry.sImport < vFuncs.size() ) {
					const auto & aFunc = vFuncs[eEntry.sImport];
					swsTarget = (aFunc.sModule < vMods.size() ? CPeFormat::Wide( vMods[aFunc.sModule].sName ) : CSecureWString()) + _DEC_WS_9E6BFFD3__ +
						(aFunc.bByOrdinal ? (_DEC_WS_70659EFF__ + CPeFormat::Dec( aFunc.ui16Ordinal )) : DisplayName( aFunc.sName ));
				}
				else if ( eEntry.tTarget.sSymbol.size() ) { swsTarget = DisplayName( eEntry.tTarget.sSymbol ); }
				else if ( eEntry.tTarget.sSection != SIZE_MAX && eEntry.tTarget.sSection < m_ppoPeObject->Sections().size() ) {
					swsTarget = SectionName( eEntry.tTarget.sSection ) + _DEC_WS_7EBE16CD__ + CPeFormat::Hex( eEntry.ui32TargetRva - m_ppoPeObject->Sections()[eEntry.tTarget.sSection].VirtualAddress, 1 );
				}
				else { swsTarget = eEntry.tTarget.bValid ? _DEC_WS_38BE7619_Headers : _DEC_WS_52AAE248_Outside_the_image; }
				if ( eEntry.bProblem ) {
					if ( m_ui32Table == L::MX_TB_IAT && eEntry.sImport == SIZE_MAX ) { swsTarget += _DEC_WS_4E68FF09___not_an_import_; }
					else if ( I && eEntry.ui32TargetRva == tTable.vEntries[I-1].ui32TargetRva ) { swsTarget += _DEC_WS_A6F6E2FF___duplicate_; }
					else if ( I && eEntry.ui32TargetRva < tTable.vEntries[I-1].ui32TargetRva ) { swsTarget += _DEC_WS_B057BACB___out_of_order_; }
					else { swsTarget += _DEC_WS_3A10933D___not_in_executable_code_; }
				}
				rRow.vCells = { CPeFormat::Dec( I ), eEntry.bEntryFile ? CPeFormat::Hex( eEntry.ui64EntryOffset, 8 ) : CPeFormat::Dash(), AddressText( eEntry.ui32TargetRva ),
					eEntry.wsMetadata.size() ? CSecureWString( eEntry.wsMetadata ) : CPeFormat::Dash(), swsTarget };
				rRow.vSortKeys = { I, eEntry.ui64EntryOffset, eEntry.ui32TargetRva, size_t( eEntry.vMetadata.size() ? eEntry.vMetadata[0] : 0 ), 0 };
				rRow.vColors = { cColors.crSubtle, CLR_INVALID, CLR_INVALID, eEntry.wsMetadata.size() ? CLR_INVALID : cColors.crSubtle, eEntry.bProblem ? cColors.crWarning : CLR_INVALID };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptTable->SetRows( vRows );
			if ( m_sSelEntry >= sLimit ) { m_sSelEntry = sLimit ? 0 : SIZE_MAX; }
			if ( m_sSelEntry != SIZE_MAX ) { m_ptTable->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
			UpdateButtons();
			return;
		}

		const L::MX_FIELD * pfField = SelectedField();
		const bool bTrailing = !pfField && m_sSelField == m_lcConfig.Fields().size() && TrailingSize();

		if ( sTab == MX_IT_RAW ) {
			CPeLoadConfigDiagram::MX_DATA dRaw;
			const auto & vBytes = m_lcConfig.Bytes();
			const uint32_t ui32Declared = std::max<uint32_t>( std::min<uint32_t>( m_lcConfig.DeclaredSize(), 0x10000 ), uint32_t( vBytes.size() ) );
			auto fKind = [&]( uint32_t _ui32Off ) -> uint8_t {
				if ( _ui32Off >= vBytes.size() ) { return CPeLoadConfigDiagram::MX_BK_MISSING; }
				if ( _ui32Off >= m_lcConfig.KnownSize() ) { return CPeLoadConfigDiagram::MX_BK_UNKNOWN; }
				for ( auto & aField : m_lcConfig.Fields() ) {
					if ( _ui32Off < aField.ui32Offset || _ui32Off - aField.ui32Offset >= aField.ui32Size ) { continue; }
					if ( aField.ui32Available < aField.ui32Size ) { return CPeLoadConfigDiagram::MX_BK_TRUNCATED; }
					if ( aField.ui32Type == L::MX_T_RESERVED ) { return CPeLoadConfigDiagram::MX_BK_RESERVED; }
					return aField.bNested ? CPeLoadConfigDiagram::MX_BK_NESTED : CPeLoadConfigDiagram::MX_BK_KNOWN;
				}
				return CPeLoadConfigDiagram::MX_BK_RESERVED;
			};
			uint32_t ui32Start = 0, ui32End = 0;
			if ( m_bRawAll ) {
				ui32End = ui32Declared;
			}
			else if ( pfField ) {
				ui32Start = pfField->ui32Offset;
				ui32End = pfField->ui32Offset + pfField->ui32Size;
			}
			else if ( bTrailing ) {
				ui32Start = m_lcConfig.KnownSize();
				ui32End = std::min<uint32_t>( uint32_t( vBytes.size() ), ui32Start + 0x1000 );
			}
			if ( pfField ) {
				dRaw.ui32SelStart = pfField->ui32Offset;
				dRaw.ui32SelSize = pfField->ui32Size;
			}
			if ( ui32End > ui32Start ) {
				dRaw.bValid = true;
				dRaw.ui32Base = ui32Start;
				for ( uint32_t I = ui32Start; I < ui32End; ++I ) {
					const uint8_t ui8Kind = (pfField && !m_bRawAll && I >= ui32Declared) ? uint8_t( CPeLoadConfigDiagram::MX_BK_MISSING ) : fKind( I );
					dRaw.vKinds.push_back( ui8Kind );
					dRaw.vBytes.push_back( I < vBytes.size() ? vBytes[I] : 0 );
				}
				if ( !m_bRawAll && pfField && pfField->ui32Available == 0 ) {
					dRaw.bValid = false;
					dRaw.swsMessage = _DEC_WS_A378766F_This_field_is_beyond_the_end_of_the_structure__ + CPeFormat::Dec( m_lcConfig.StructureSize() ) + _DEC_WS_5752D7C2__bytes___so_it_has_no_stored_bytes_;
				}
			}
			else { dRaw.swsMessage = _DEC_WS_03546208_Select_a_field__or_choose_Entire_directory_; }
			m_plcdDiagram->SetData( CPeLoadConfigDiagram::MX_M_BYTES, dRaw );
			return;
		}

		std::vector<CPePropertyGrid::MX_GROUP> vLeft, vRight;
		if ( bTrailing ) {
			CPePropertyGrid::MX_GROUP gTrail;
			gTrail.swsTitle = _DEC_WS_77FBDAC3_Unknown_trailing_data;
			fProp( gTrail, _DEC_WS_4A00F373_Structure_Offset, _DEC_WS_7EBE16CD__ + CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ), true );
			uint64_t ui64Off = 0;
			fProp( gTrail, _DEC_WS_7A0DC64C_File_Offset, m_lcConfig.DirectoryOffset( ui64Off ) ? CPeFormat::Hex( ui64Off + m_lcConfig.KnownSize(), 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, true );
			fProp( gTrail, _DEC_WS_57F28B54_Size, CPeFormat::Dec( TrailingSize() ) + _DEC_WS_C1D51046__bytes, false );
			std::vector<uint8_t> vPreview( m_lcConfig.Bytes().begin() + m_lcConfig.KnownSize(), m_lcConfig.Bytes().begin() + m_lcConfig.KnownSize() + std::min<uint32_t>( TrailingSize(), 16 ) );
			fProp( gTrail, _DEC_WS_2DF35A03_First_Bytes, CPeFormat::HexBytes( vPreview.data(), vPreview.size() ) + (TrailingSize() > 16 ? Ellipsis() : CSecureWString()), true );
			gTrail.swsNote = _DEC_WS_67B7570A_These_bytes_follow_every_field_PE_Works_knows___They_are_kept_exactly_as_stored_and_are_shown_on_the_Raw_Bytes_tab__a_newer_SDK_may_define_them_;
			gTrail.crNote = cColors.crSubtle;
			vLeft.push_back( gTrail );
		}
		else if ( pfField ) {
			CPePropertyGrid::MX_GROUP gField;
			gField.swsTitle = CSecureWString( pfField->wsName );
			fProp( gField, _DEC_WS_AC016BC1_Group, CSecureWString( L::GroupName( pfField->ui32Group ) ), false );
			fProp( gField, _DEC_WS_2CECF817_Type, CSecureWString( L::TypeName( pfField->ui32Type ) ) + (pfField->bSlot ? _DEC_WS_A4478BBA___to_a_pointer_slot_ : CSecureWString()), false );
			fProp( gField, _DEC_WS_4A00F373_Structure_Offset, _DEC_WS_7EBE16CD__ + CPeFormat::Hex( pfField->ui32Offset, 3 ), true );
			uint64_t ui64Off = 0;
			fProp( gField, _DEC_WS_7A0DC64C_File_Offset, FieldFileOffset( (*pfField), ui64Off ) ? CPeFormat::Hex( ui64Off, 8 ) : _DEC_WS_8A484D0E_Not_in_the_file, true );
			fProp( gField, _DEC_WS_57F28B54_Size, CPeFormat::Dec( pfField->ui32Size ) + (pfField->ui32Size == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes) +
				((pfField->ui32Available && pfField->ui32Available < pfField->ui32Size) ? (_DEC_WS_E1E89EA7___ + CPeFormat::Dec( pfField->ui32Available ) + _DEC_WS_060C8FD1__stored_) : CSecureWString()), false );
			fProp( gField, _DEC_WS_D6568384_Stored_Bytes, pfField->ui32Available ? CPeFormat::HexBytes( pfField->ui8Bytes, pfField->ui32Available ) : _DEC_WS_DFA2AFF1_None, pfField->ui32Available != 0 );
			fProp( gField, _DEC_WS_7AB8987E_Stored_Value, StoredText( (*pfField) ), true );
			fProp( gField, _DEC_WS_26BFA9CF_Interpretation, CSecureWString( pfField->wsInterpretation ), false );
			fProp( gField, _DEC_WS_6252FDFF_State, CSecureWString( L::StateName( pfField->ui32State ) ), false );
			fProp( gField, _DEC_WS_F08CC99E_Meaning, CSecureWString( pfField->wsDescription ), false );
			if ( pfField->vProblems.size() ) {
				gField.swsNote = fNote( pfField->vProblems );
				gField.crNote = pfField->ui32State == L::MX_FS_INVALID ? cColors.crBad : cColors.crWarning;
			}
			vLeft.push_back( gField );

			const bool bPointer = (pfField->ui32Type == L::MX_T_VA || pfField->ui32Type == L::MX_T_RVA) && pfField->ui32Available == pfField->ui32Size && pfField->ui64Value;
			if ( bPointer && pfField->tTarget.bValid ) {
				CPePropertyGrid::MX_GROUP gTarget;
				gTarget.swsTitle = pfField->bSlot ? _DEC_WS_4D072640_Pointer_slot__the_field___s_value_ : _DEC_WS_575996B1_Pointer_target;
				fTarget( gTarget, pfField->tTarget );
				if ( m_fHasRelocation && pfField->ui32Type == L::MX_T_VA ) {
					fProp( gTarget, _DEC_WS_0586E7ED_Base_Relocation, m_fHasRelocation( uint64_t( m_lcConfig.DirectoryRva() ) + pfField->ui32Offset ) ? _DEC_WS_9D3A80BF_Yes__the_loader_rebases_this_field_ : _DEC_WS_E083E6A7_None__not_rebased_, false );
				}
				vRight.push_back( gTarget );
				if ( pfField->bSlot ) {
					CPePropertyGrid::MX_GROUP gSlot;
					gSlot.swsTitle = _DEC_WS_E7512BB7_Value_stored_in_the_slot;
					if ( !pfField->bSlotRead ) { fProp( gSlot, _DEC_WS_4D8C7321_Contents, _DEC_WS_EDDD2FA4_Not_readable_from_the_file, false ); }
					else {
						fProp( gSlot, _DEC_WS_8E3933EC_Stored_VA, VaText( pfField->ui64SlotValue ), true );
						if ( pfField->tSlotTarget.bValid ) { fTarget( gSlot, pfField->tSlotTarget ); }
						else { fProp( gSlot, _DEC_WS_41C32ACA_Target, pfField->ui64SlotValue ? _DEC_WS_9227317B_Outside_the_image_at_its_preferred_base : _DEC_WS_85F95371_Null, false ); }
					}
					gSlot.swsNote = _DEC_WS_88050832_The_field_holds_the_address_of_a_function_pointer_variable___The_value_shown_is_the_one_stored_in_the_file__the_loader_replaces_it_when_the_protection_is_active_;
					gSlot.crNote = cColors.crSubtle;
					vRight.push_back( gSlot );
				}
			}
			else if ( bPointer ) {
				CPePropertyGrid::MX_GROUP gTarget;
				gTarget.swsTitle = _DEC_WS_575996B1_Pointer_target;
				fProp( gTarget, _DEC_WS_41C32ACA_Target, _DEC_WS_52AAE248_Outside_the_image, false );
				gTarget.swsNote = _DEC_WS_A91E0890_The_pointer_cannot_be_resolved_against_the_image_at_its_preferred_base_;
				gTarget.crNote = cColors.crBad;
				vRight.push_back( gTarget );
			}
			if ( pfField->ui32Table != L::MX_TB_NONE ) {
				const L::MX_TABLE & tTable = m_lcConfig.Table( pfField->ui32Table );
				CPePropertyGrid::MX_GROUP gTable;
				gTable.swsTitle = _DEC_WS_265FE71F_Referenced_table;
				fProp( gTable, _DEC_WS_37E8A042_Table, CSecureWString( L::TableName( pfField->ui32Table ) ), false );
				fProp( gTable, _DEC_WS_E2458A59_Entries, CPeFormat::Dec( tTable.ui64Count ), false );
				fProp( gTable, _DEC_WS_C70F8789_Entry_Size, CPeFormat::Dec( tTable.ui32Stride ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gTable, _DEC_WS_1D356C67_Total_Size, tTable.bOverflow ? _DEC_WS_9F02061B_Overflows : (CPeFormat::Dec( tTable.ui64TotalSize ) + _DEC_WS_C1D51046__bytes), false );
				fProp( gTable, _DEC_WS_3865EE59_Read, CPeFormat::Dec( tTable.vEntries.size() ) + _DEC_WS_2CC0D184__entries + (tTable.bTruncated ? _DEC_WS_921C49E2___incomplete_ : CSecureWString()), false );
				if ( !tTable.bApplicable ) {
					gTable.swsNote = _DEC_WS_777C4128_This_table_applies_only_to_IA_32_images_;
					gTable.crNote = cColors.crSubtle;
				}
				vRight.push_back( gTable );
			}
			if ( vRight.empty() ) {
				CPePropertyGrid::MX_GROUP gStruct;
				gStruct.swsTitle = _DEC_WS_EDF0B549_Structure;
				fProp( gStruct, _DEC_WS_98ADE428_Declared_Size, CPeFormat::Dec( m_lcConfig.DeclaredSize() ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gStruct, _DEC_WS_97C38D70_Directory_Size, CPeFormat::Dec( m_lcConfig.DirectorySize() ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gStruct, _DEC_WS_38EC7BB6_Readable, CPeFormat::Dec( m_lcConfig.StructureSize() ) + _DEC_WS_C1D51046__bytes, false );
				fProp( gStruct, _DEC_WS_0A20DD2C_Known_Layout, CPeFormat::Dec( m_lcConfig.KnownSize() ) + _DEC_WS_C1D51046__bytes + CPeFormat::Dot() + CPeFormat::Dec( m_lcConfig.Fields().size() ) + _DEC_WS_9DF6A4C9__fields, false );
				fProp( gStruct, _DEC_WS_E5499CC9_Unknown_Trailing, CPeFormat::Dec( TrailingSize() ) + _DEC_WS_C1D51046__bytes, false );
				vRight.push_back( gStruct );
			}
		}
		m_ppgLeft->SetGroups( vLeft );
		m_ppgRight->SetGroups( vRight );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeLoadConfigPage::UpdateButtons() {
		const L::MX_FIELD * pfField = SelectedField();
		uint64_t ui64Off = 0;
		const bool bFieldFile = pfField && FieldFileOffset( (*pfField), ui64Off );
		const bool bTrailFile = !pfField && m_sSelField == m_lcConfig.Fields().size() && TrailingSize() && m_lcConfig.DirectoryOffset( ui64Off );
		const bool bFollow = pfField && (pfField->ui32Type == L::MX_T_VA || pfField->ui32Type == L::MX_T_RVA) && pfField->tTarget.bValid && pfField->tTarget.bFile;
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), (bFieldFile || bTrailFile) ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), bFollow ? TRUE : FALSE ); }
		if ( m_pwDetailButtons[0] ) { ::EnableWindow( m_pwDetailButtons[0]->Wnd(), (pfField && pfField->ui32Table != L::MX_TB_NONE) ? TRUE : FALSE ); }
		if ( m_pwDetailButtons[1] ) { ::EnableWindow( m_pwDetailButtons[1]->Wnd(), (pfField && pfField->bSlot && pfField->bSlotRead && pfField->tSlotTarget.bFile) ? TRUE : FALSE ); }
		const L::MX_TABLE & tTable = m_lcConfig.Table( m_ui32Table );
		const L::MX_TABLE_ENTRY * peEntry = m_sSelEntry < tTable.vEntries.size() ? &tTable.vEntries[m_sSelEntry] : nullptr;
		bool bEnable[5] = {};
		bEnable[0] = tTable.bPresent && tTable.tTable.bFile;
		bEnable[1] = peEntry && peEntry->bEntryFile;
		bEnable[2] = peEntry && peEntry->tTarget.bFile;
		bEnable[3] = bEnable[2] && m_ui32Table != L::MX_TB_IAT;
		bEnable[4] = peEntry && peEntry->sImport != SIZE_MAX;
		for ( size_t I = 0; I < std::size( m_pwTableButtons ); ++I ) {
			if ( m_pwTableButtons[I] ) { ::EnableWindow( m_pwTableButtons[I]->Wnd(), bEnable[I] ? TRUE : FALSE ); }
		}
		if ( m_pwShowClear ) { ::SendMessageW( m_pwShowClear->Wnd(), BM_SETCHECK, m_bShowClear ? BST_CHECKED : BST_UNCHECKED, 0 ); }
	}

	/**
	 * Selects a referenced table on the Referenced Tables tab.
	 *
	 * \param _ui32Table The table (CPeLoadConfig::MX_TABLE_ID).
	 **/
	void CPeLoadConfigPage::InspectTable( uint32_t _ui32Table ) {
		if ( _ui32Table >= L::MX_TB_TOTAL || !m_ptsTabs ) { return; }
		if ( m_ui32Table != _ui32Table ) { m_sSelEntry = SIZE_MAX; }
		m_ui32Table = _ui32Table;
		if ( m_pwTableChoice ) { ::SendMessageW( m_pwTableChoice->Wnd(), CB_SETCURSEL, m_ui32Table, 0 ); }
		m_ptsTabs->SetSelected( MX_IT_TABLES, false );
		UpdateInspector();
		Layout();
		if ( m_rInspectorCard.top < m_iScrollY || m_rInspectorCard.top > m_iScrollY + int( ClientRect().Height() ) - Scale( 80 ) ) { SetScrollY( m_rInspectorCard.top - Scale( 12 ) ); }
	}

	/**
	 * Performs Follow Pointer for the selected field.
	 **/
	void CPeLoadConfigPage::FollowPointer() {
		const L::MX_FIELD * pfField = SelectedField();
		if ( !pfField || !m_fOnAction || !pfField->tTarget.bValid || !pfField->tTarget.bFile ) { return; }
		if ( pfField->ui32Table != L::MX_TB_NONE && m_lcConfig.Table( pfField->ui32Table ).bPresent ) {
			const L::MX_TABLE & tTable = m_lcConfig.Table( pfField->ui32Table );
			m_fOnAction( MX_A_TARGET_IN_HEX, pfField->tTarget.ui64Offset, std::clamp<uint64_t>( tTable.ui64TotalSize, 1, 0x1000000 ) );
			return;
		}
		uint64_t ui64Size = 1;
		if ( pfField->bSlot || pfField->wsName == _DEC_WS_26ACC8BE_SecurityCookie ) { ui64Size = m_lcConfig.Is64() ? 8 : 4; }
		if ( pfField->tTarget.sSection != SIZE_MAX && pfField->tTarget.sSection < m_ppoPeObject->Sections().size() ) {
			const auto & aSect = m_ppoPeObject->Sections()[pfField->tTarget.sSection];
			const uint64_t ui64RawEnd = uint64_t( aSect.PointerToRawData ) + aSect.SizeOfRawData;
			if ( pfField->tTarget.ui64Offset < ui64RawEnd ) { ui64Size = std::min( ui64Size, ui64RawEnd - pfField->tTarget.ui64Offset ); }
		}
		const bool bCode = pfField->tTarget.sSection < m_ppoPeObject->Sections().size() && (m_ppoPeObject->Sections()[pfField->tTarget.sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) && !pfField->bSlot;
		m_fOnAction( bCode ? MX_A_DISASSEMBLE : MX_A_TARGET_IN_HEX, pfField->tTarget.ui64Offset, std::max<uint64_t>( ui64Size, 1 ) );
	}

	/**
	 * Shows the context menu of the list.
	 *
	 * \param _iX The screen position (-1 for the keyboard).
	 * \param _iY The screen position (-1 for the keyboard).
	 * \return Returns true if the menu was shown.
	 **/
	bool CPeLoadConfigPage::ListMenu( INT _iX, INT _iY ) {
		if ( !m_ptList || !m_ppoPeObject ) { return false; }
		const std::vector<uint32_t> vIds = m_ptList->SelectedIds();
		const auto & vFields = m_lcConfig.Fields();
		const L::MX_FIELD * pfField = SelectedField();
		const bool bTrailing = !pfField && m_sSelField == vFields.size() && TrailingSize();
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) {
			::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() );
		};
		uint64_t ui64Off = 0;
		const bool bFile = (pfField && FieldFileOffset( (*pfField), ui64Off )) || (bTrailing && m_lcConfig.DirectoryOffset( ui64Off ));
		const bool bPointer = pfField && (pfField->ui32Type == L::MX_T_VA || pfField->ui32Type == L::MX_T_RVA) && pfField->tTarget.bValid;
		const size_t sSection = bPointer ? pfField->tTarget.sSection : m_lcConfig.DirectorySection();
		const uint64_t ui64FieldRva = pfField ? uint64_t( m_lcConfig.DirectoryRva() ) + pfField->ui32Offset : 0;
		const bool bReloc = pfField && pfField->ui32Type == L::MX_T_VA && pfField->ui32Available == pfField->ui32Size && pfField->ui64Value && m_fHasRelocation && m_fHasRelocation( ui64FieldRva );
		fItem( 1, _DEC_WS_59BAA5BB_Copy_Field__Name, pfField || bTrailing );
		fItem( 2, _DEC_WS_43A1870B_Copy__Value, pfField != nullptr );
		fItem( 3, _DEC_WS_F2ADCAAF_Copy__Stored_Value, pfField && pfField->ui32Available );
		fItem( 4, _DEC_WS_ABC97E71_Copy_Raw__Bytes, (pfField && pfField->ui32Available) || bTrailing );
		fItem( 5, _DEC_WS_D7D18A54_Copy_Structure__Offset, pfField || bTrailing );
		fItem( 6, _DEC_WS_6705F194_Copy__File_Offset, bFile );
		fItem( 7, _DEC_WS_CF3CA396_Copy__Row, vIds.size() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 8, _DEC_WS_0D2831F4_Select__All, m_vShown.size() != 0 );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 9, _DEC_WS_F6949386_Go_to_PE_S_tructure, true );
		fItem( 10, _DEC_WS_CEEF8CC8_Go_to_Se_ction, sSection < m_ppoPeObject->Sections().size() );
		fItem( 11, _DEC_WS_946FD2B6_Go_to_Re_location, bReloc );
		fItem( 12, _DEC_WS_560E4EBC_Follow__Pointer, bPointer && pfField->tTarget.bFile );
		fItem( 13, _DEC_WS_7C134980__Inspect_Referenced_Table, pfField && pfField->ui32Table != L::MX_TB_NONE );
		::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
		fItem( 14, _DEC_WS_F02F2141_E_xport_Selected_Fields + Ellipsis(), vIds.size() != 0 );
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
			for ( uint32_t ui32Id : vIds ) {
				if ( ui32Id > vFields.size() ) { continue; }
				const CSecureWString swsOne = _fFunc( ui32Id );
				if ( swsOne.empty() ) { continue; }
				if ( swsRet.size() ) { AppendCrLf( swsRet ); }
				swsRet += swsOne;
			}
			return swsRet;
		};
		const auto & vBytes = m_lcConfig.Bytes();
		auto fRaw = [&]( size_t _sIdx ) -> CSecureWString {
			if ( _sIdx < vFields.size() ) { return vFields[_sIdx].ui32Available ? CPeFormat::HexBytes( vFields[_sIdx].ui8Bytes, vFields[_sIdx].ui32Available ) : CSecureWString(); }
			if ( !TrailingSize() ) { return CSecureWString(); }
			return CPeFormat::HexBytes( vBytes.data() + m_lcConfig.KnownSize(), TrailingSize() );
		};
		switch ( iCmd ) {
			case 1 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return _sIdx < vFields.size() ? CSecureWString( vFields[_sIdx].wsName ) : _DEC_WS_77FBDAC3_Unknown_trailing_data; } ) ); break; }
			case 2 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return _sIdx < vFields.size() ? ValueText( vFields[_sIdx] ) : CSecureWString(); } ) ); break; }
			case 3 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return (_sIdx < vFields.size() && vFields[_sIdx].ui32Available) ? StoredText( vFields[_sIdx] ) : CSecureWString(); } ) ); break; }
			case 4 : { CopyText( Wnd(), fJoin( fRaw ) ); break; }
			case 5 : { CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) { return _DEC_WS_7EBE16CD__ + CPeFormat::Hex( _sIdx < vFields.size() ? vFields[_sIdx].ui32Offset : m_lcConfig.KnownSize(), 3 ); } ) ); break; }
			case 6 : {
				CopyText( Wnd(), fJoin( [&]( size_t _sIdx ) {
					uint64_t ui64O = 0;
					if ( _sIdx < vFields.size() ) { return FieldFileOffset( vFields[_sIdx], ui64O ) ? CPeFormat::Hex( ui64O, 8 ) : CSecureWString(); }
					return m_lcConfig.DirectoryOffset( ui64O ) ? CPeFormat::Hex( ui64O + m_lcConfig.KnownSize(), 8 ) : CSecureWString();
				} ) );
				break;
			}
			case 7 : { CopyText( Wnd(), m_ptList->SelectedText() ); break; }
			case 8 : { m_ptList->SelectAll(); break; }
			case 9 : {
				if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, uint64_t( m_ppoPeObject->DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG ) * 8, 0 ); }
				break;
			}
			case 10 : { if ( m_fOnAction ) { m_fOnAction( MX_A_GO_TO_SECTION, sSection, 0 ); } break; }
			case 11 : { if ( m_fOnAction ) { m_fOnAction( MX_A_GO_TO_RELOCATION, ui64FieldRva, 0 ); } break; }
			case 12 : { FollowPointer(); break; }
			case 13 : { if ( pfField ) { InspectTable( pfField->ui32Table ); } break; }
			case 14 : {
				std::vector<size_t> vExport;
				for ( uint32_t ui32Id : vIds ) {
					if ( ui32Id <= vFields.size() ) { vExport.push_back( ui32Id ); }
				}
				std::sort( vExport.begin(), vExport.end() );
				ExportFields( vExport );
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Exports fields to a file.
	 *
	 * \param _vFields The fields (the field count selects the unknown trailing data).
	 **/
	void CPeLoadConfigPage::ExportFields( const std::vector<size_t> &_vFields ) {
		if ( _vFields.empty() ) { return; }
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
		const std::wstring wsDefault = _DEC_WS_E58A8217_LoadConfig.c_str();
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
		const CSecureWString swsTitles[sCols] = { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_9A346A5C_Field, _DEC_WS_AC016BC1_Group, _DEC_WS_2CECF817_Type, _DEC_WS_57F28B54_Size, _DEC_WS_7AB8987E_Stored_Value, _DEC_WS_DCB67730_Value, _DEC_WS_3EF5AD3F_Raw_Bytes, _DEC_WS_6252FDFF_State, _DEC_WS_26BFA9CF_Interpretation };
		const CSecureWString swsKeys[sCols] = { _DEC_WS_590ACAD0_offset, _DEC_WS_5BF54558_field, _DEC_WS_6DC044C5_group, _DEC_WS_8CDE5729_type, _DEC_WS_F7C0246A_size, _DEC_WS_5643F90B_stored, _DEC_WS_1D775834_value, _DEC_WS_B19943CE_bytes, _DEC_WS_A393D2FB_state, _DEC_WS_EBDBD117_interpretation };
		const auto & vFields = m_lcConfig.Fields();
		auto fCells = [&]( size_t _sIdx ) {
			if ( _sIdx < vFields.size() ) {
				const L::MX_FIELD & fField = vFields[_sIdx];
				std::vector<CSecureWString> vCells = {
					CPeFormat::Hex( fField.ui32Offset, 3 ), CSecureWString( fField.wsName ), CSecureWString( L::GroupName( fField.ui32Group ) ), CSecureWString( L::TypeName( fField.ui32Type ) ),
					CPeFormat::Dec( fField.ui32Size ), fField.ui32Available ? StoredText( fField ) : CSecureWString(), fField.ui32Available ? ValueText( fField ) : CSecureWString(),
					fField.ui32Available ? CPeFormat::HexBytes( fField.ui8Bytes, fField.ui32Available ) : CSecureWString(), CSecureWString( L::StateName( fField.ui32State ) ), CSecureWString( fField.wsInterpretation ) };
				return vCells;
			}
			const auto & vBytes = m_lcConfig.Bytes();
			std::vector<CSecureWString> vCells = {
				CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ), _DEC_WS_77FBDAC3_Unknown_trailing_data, CSecureWString( L::GroupName( L::MX_G_OTHER ) ), _DEC_WS_629B9E5B_Unknown, CPeFormat::Dec( TrailingSize() ),
				CSecureWString(), CSecureWString(), TrailingSize() ? CPeFormat::HexBytes( vBytes.data() + m_lcConfig.KnownSize(), TrailingSize() ) : CSecureWString(), CSecureWString( L::StateName( L::MX_FS_PRESENT ) ),
				_DEC_WS_80BED945_Bytes_after_the_known_fields };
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
			for ( size_t I = 0; I < _vFields.size(); ++I ) {
				const std::vector<CSecureWString> vCells = fCells( _vFields[I] );
				wsOut += _DEC_WS_955F13E4____;
				for ( size_t J = 0; J < sCols; ++J ) {
					if ( J ) { wsOut += _DEC_WS_43865999___; }
					fJson( swsKeys[J] );
					wsOut += _DEC_WS_5F1EEC4E___;
					if ( J == 4 ) { wsOut += vCells[J]; }
					else { fJson( vCells[J] ); }
				}
				wsOut.push_back( L'}' );
				if ( I + 1 < _vFields.size() ) { wsOut.push_back( L',' ); }
				fNewLine();
			}
			wsOut.push_back( L']' );
			fNewLine();
		}
		else if ( ui32Format == MX_EF_TEXT ) {
			for ( size_t sIdx : _vFields ) {
				const std::vector<CSecureWString> vCells = fCells( sIdx );
				wsOut += vCells[0] + _DEC_WS_EF331695___ + vCells[1];
				fNewLine();
				for ( size_t J = 2; J < sCols; ++J ) {
					if ( vCells[J].empty() ) { continue; }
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
			for ( size_t sIdx : _vFields ) {
				const std::vector<CSecureWString> vCells = fCells( sIdx );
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
		m_swsMessage = bOk ? (_DEC_WS_0BDFB6A3_Exported_ + CPeFormat::Dec( _vFields.size() ) + (_vFields.size() == 1 ? _DEC_WS_ACC16DE4__field_to_ : _DEC_WS_12E91AFC__fields_to_) + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__) :
			(_DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ));
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Determines whether a field passes the filters.
	 *
	 * \param _sField The field (the field count selects the unknown trailing data).
	 * \return Returns true if the field matches.
	 **/
	bool CPeLoadConfigPage::Matches( size_t _sField ) const {
		const auto & vFields = m_lcConfig.Fields();
		if ( _sField >= vFields.size() ) {
			if ( !TrailingSize() ) { return false; }
			if ( m_ui32Group && m_ui32Group != L::MX_G_OTHER + 1 ) { return false; }
			if ( m_ui32Show == MX_SF_ZERO || m_ui32Show == MX_SF_NOT_PRESENT ) { return false; }
			if ( m_swsFilter.empty() ) { return true; }
			std::wstring wsHay;
			AppendLower( wsHay, _DEC_WS_77FBDAC3_Unknown_trailing_data );
			AppendLower( wsHay, CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ) );
			return wsHay.find( m_swsFilter ) != std::wstring::npos;
		}
		const L::MX_FIELD & fField = vFields[_sField];
		if ( m_ui32Group && fField.ui32Group + 1 != m_ui32Group ) { return false; }
		const bool bPresent = fField.ui32Available == fField.ui32Size;
		switch ( m_ui32Show ) {
			case MX_SF_PRESENT : { if ( !bPresent ) { return false; } break; }
			case MX_SF_NONZERO : { if ( !fField.ui32Available || !fField.ui64Value ) { return false; } break; }
			case MX_SF_ZERO : { if ( !bPresent || fField.ui64Value ) { return false; } break; }
			case MX_SF_NOT_PRESENT : { if ( bPresent ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		std::wstring wsHay;
		wsHay.reserve( 256 );
		AppendLower( wsHay, fField.wsName );
		AppendLower( wsHay, CPeFormat::Hex( fField.ui32Offset, 3 ) );
		AppendLower( wsHay, ValueText( fField ) );
		AppendLower( wsHay, StoredText( fField ) );
		AppendLower( wsHay, L::TypeName( fField.ui32Type ) );
		AppendLower( wsHay, L::StateName( fField.ui32State ) );
		AppendLower( wsHay, fField.wsInterpretation );
		AppendLower( wsHay, CPeFormat::Wide( fField.tTarget.sSymbol ) );
		return wsHay.find( m_swsFilter ) != std::wstring::npos;
	}

	/**
	 * Gets the selected field.
	 *
	 * \return Returns the selected field, or nullptr.
	 **/
	const CPeLoadConfig::MX_FIELD * CPeLoadConfigPage::SelectedField() const {
		return m_sSelField < m_lcConfig.Fields().size() ? &m_lcConfig.Fields()[m_sSelField] : nullptr;
	}

	/**
	 * Gets the number of unknown trailing bytes.
	 *
	 * \return Returns the bytes after the known fields.
	 **/
	uint32_t CPeLoadConfigPage::TrailingSize() const {
		const uint32_t ui32Have = uint32_t( m_lcConfig.Bytes().size() );
		return ui32Have > m_lcConfig.KnownSize() ? ui32Have - m_lcConfig.KnownSize() : 0;
	}

	/**
	 * Gets the cells of a row.
	 *
	 * \param _sField The field (the field count selects the unknown trailing data).
	 * \return Returns the cells in column order.
	 **/
	std::vector<CSecureWString> CPeLoadConfigPage::FieldCells( size_t _sField ) const {
		const auto & vFields = m_lcConfig.Fields();
		if ( _sField >= vFields.size() ) {
			return { _DEC_WS_7EBE16CD__ + CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ), _DEC_WS_77FBDAC3_Unknown_trailing_data, CPeFormat::Dec( TrailingSize() ) + _DEC_WS_C1D51046__bytes, CPeFormat::Dec( TrailingSize() ) + _DEC_WS_4C8F16E1__B,
				_DEC_WS_629B9E5B_Unknown, _DEC_WS_C97C3DBA_Retained };
		}
		const L::MX_FIELD & fField = vFields[_sField];
		return { _DEC_WS_7EBE16CD__ + CPeFormat::Hex( fField.ui32Offset, 3 ), CSecureWString( fField.wsName ), ValueText( fField ), CPeFormat::Dec( fField.ui32Size ) + _DEC_WS_4C8F16E1__B,
			CSecureWString( L::TypeName( fField.ui32Type ) ), CSecureWString( L::StateName( fField.ui32State ) ) };
	}

	/**
	 * Formats the value of a field for the current address mode.
	 *
	 * \param _fField The field.
	 * \return Returns the value.
	 **/
	CSecureWString CPeLoadConfigPage::ValueText( const CPeLoadConfig::MX_FIELD &_fField ) const {
		if ( !_fField.ui32Available ) { return CPeFormat::Dash(); }
		if ( _fField.ui32Available < _fField.ui32Size ) { return StoredText( _fField ); }
		const uint64_t ui64V = _fField.ui64Value;
		switch ( _fField.ui32Type ) {
			case L::MX_T_VA : {
				if ( m_ui32AddressMode == MX_AM_PREFERRED_VA ) { return VaText( ui64V ); }
				if ( !ui64V ) { return _DEC_WS_85F95371_Null; }
				if ( !_fField.tTarget.bValid ) { return _DEC_WS_52AAE248_Outside_the_image; }
				return AddressText( _fField.tTarget.ui32Rva );
			}
			case L::MX_T_RVA : {
				if ( !ui64V ) { return CPeFormat::Hex( 0, 8 ); }
				if ( !_fField.tTarget.bValid ) { return m_ui32AddressMode == MX_AM_RVA ? CPeFormat::Hex( ui64V, 8 ) : _DEC_WS_52AAE248_Outside_the_image; }
				return AddressText( _fField.tTarget.ui32Rva );
			}
			case L::MX_T_COUNT : {}			MX_FALLTHROUGH
			case L::MX_T_INTEGER : {}		MX_FALLTHROUGH
			case L::MX_T_SIZE : {}			MX_FALLTHROUGH
			case L::MX_T_SECTION_INDEX : { return CPeFormat::Dec( ui64V ); }
			default : { return CPeFormat::Hex( ui64V, _fField.ui32Size * 2 ); }
		}
	}

	/**
	 * Formats the stored value of a field.
	 *
	 * \param _fField The field.
	 * \return Returns the value in hexadecimal, or a description.
	 **/
	CSecureWString CPeLoadConfigPage::StoredText( const CPeLoadConfig::MX_FIELD &_fField ) const {
		if ( !_fField.ui32Available ) { return _DEC_WS_E005EF4E_Not_stored; }
		if ( _fField.ui32Available < _fField.ui32Size ) {
			uint64_t ui64V = 0;
			for ( uint32_t I = _fField.ui32Available; I-- > 0; ) { ui64V = (ui64V << 8) | _fField.ui8Bytes[I]; }
			return CPeFormat::Hex( ui64V, _fField.ui32Available * 2 ) + _DEC_WS_82253E3E___truncated_;
		}
		return CPeFormat::Hex( _fField.ui64Value, _fField.ui32Size * 2 );
	}

	/**
	 * Formats an RVA for the current address mode.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the address, or a dash if it has no file offset in File Offset mode.
	 **/
	CSecureWString CPeLoadConfigPage::AddressText( uint32_t _ui32Rva ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return VaText( m_lcConfig.ImageBase() + _ui32Rva ); }
			case MX_AM_FILE_OFFSET : {
				uint64_t ui64Off = 0;
				if ( m_ppoPeObject && m_ppoPeObject->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return CPeFormat::Hex( ui64Off, 8 ); }
				return CPeFormat::Dash();
			}
			default : { return CPeFormat::Hex( _ui32Rva, 8 ); }
		}
	}

	/**
	 * Formats a VA.
	 *
	 * \param _ui64Va The VA.
	 * \return Returns the VA with the pointer width.
	 **/
	CSecureWString CPeLoadConfigPage::VaText( uint64_t _ui64Va ) const {
		return CPeFormat::Hex( _ui64Va, m_lcConfig.Is64() ? 16 : 8 );
	}

	/**
	 * Gets the file offset of a field.
	 *
	 * \param _fField The field.
	 * \param _ui64Offset Receives the file offset.
	 * \return Returns true if the field has a file offset.
	 **/
	bool CPeLoadConfigPage::FieldFileOffset( const CPeLoadConfig::MX_FIELD &_fField, uint64_t &_ui64Offset ) const {
		if ( !m_ppoPeObject || !_fField.ui32Available ) { return false; }
		return m_ppoPeObject->RvaToFileOffset( uint64_t( m_lcConfig.DirectoryRva() ) + _fField.ui32Offset, _ui64Offset ) != false;
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section.
	 * \return Returns the name, or an empty string.
	 **/
	CSecureWString CPeLoadConfigPage::SectionName( size_t _sSection ) const {
		return CSecureWString( m_lcConfig.Exceptions().SectionName( _sSection ) );
	}

	/**
	 * Gets the display name of a symbol.
	 *
	 * \param _sName The raw name.
	 * \return Returns the demangled name, or the raw name.
	 **/
	CSecureWString CPeLoadConfigPage::DisplayName( const std::string &_sName ) {
		if ( _sName.empty() ) { return CSecureWString(); }
		std::string sDemangled;
		if ( CDemangler::IsMangled( _sName ) && CDemangler::Demangle( _sName, sDemangled ) && sDemangled.size() ) { return CPeFormat::Wide( sDemangled ); }
		return CPeFormat::Wide( _sName );
	}

	/**
	 * Gets the color of a state.
	 *
	 * \param _ui32State The state (CPeLoadConfig::MX_STATE).
	 * \return Returns the color.
	 **/
	COLORREF CPeLoadConfigPage::StateColor( uint32_t _ui32State ) const {
		switch ( _ui32State ) {
			case L::MX_FS_PRESENT : { return Colors().crGood; }
			case L::MX_FS_WARNING : { return Colors().crWarning; }
			case L::MX_FS_INVALID : { return Colors().crBad; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the color of a mitigation result.
	 *
	 * \param _ui32Status The result (CPeLoadConfig::MX_MITIGATION_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeLoadConfigPage::MitigationColor( uint32_t _ui32Status ) const {
		switch ( _ui32Status ) {
			case L::MX_MS_YES : { return Colors().crGood; }
			case L::MX_MS_PARTIAL : { return Colors().crWarning; }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the text of a mitigation result with its symbol.
	 *
	 * \param _mMitigation The mitigation.
	 * \return Returns the text.
	 **/
	CSecureWString CPeLoadConfigPage::MitigationLabel( const CPeLoadConfig::MX_MITIGATION &_mMitigation ) {
		switch ( _mMitigation.ui32Status ) {
			case L::MX_MS_YES : { return CheckMark() + _DEC_WS_E96CCF45__ + CSecureWString( _mMitigation.wsResult ); }
			case L::MX_MS_PARTIAL : { return CautionMark() + _DEC_WS_E96CCF45__ + CSecureWString( _mMitigation.wsResult ); }
			default : { return CSecureWString( _mMitigation.wsResult ); }
		}
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeLoadConfigPage::ControlText( const CWidget * _pwControl ) {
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
	int CPeLoadConfigPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Measures and optionally draws the summary lines under the title (the directory facts, then the security line).
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeLoadConfigPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL ) + Scale( 2 );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		int iY = Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 8 );
		if ( m_vSummary.empty() ) { return iY; }
		int iX = iMargin;
		for ( auto & aPart : m_vSummary ) {
			const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, aPart.second.c_str(), MX_F_MONO );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				Text( _hDc, aPart.second.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, std::min( iX + iLabW + Scale( 5 ) + iValW, iMargin + iWidth ), iDy + iSmallH ), MX_F_MONO, cColors.crText, uiLine );
			}
			iX += iLabW + Scale( 5 ) + iValW + Scale( 20 );
		}
		iY += iSmallH + Scale( 10 );
		if ( _bDraw ) {
			LSW_RECT rLine( iMargin, iY - m_iScrollY, iMargin + iWidth, iY - m_iScrollY + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		}
		iY += Scale( 10 );
		const auto & vMits = m_lcConfig.Mitigations();
		struct MX_PART {
			size_t														sIndex;
			CSecureWString												swsLabel;
			CSecureWString												swsYes;
		};
		const MX_PART pParts[] = {
			{ 0, _DEC_WS_A5C6D9CD_CFG_, _DEC_WS_0B45ADB5_Instrumented },
			{ 3, _DEC_WS_BFF1E1B4_Security_cookie_, _DEC_WS_3201978B_Present },
			{ 4, _DEC_WS_D6AF867B_EHCONT_, _DEC_WS_B6625642_Metadata },
			{ 5, _DEC_WS_22DE0953_XFG_, _DEC_WS_4563817F_Declared },
			{ 6, _DEC_WS_4D708BBF_SafeSEH_, CSecureWString() },
		};
		iX = iMargin;
		for ( auto & aPart : pParts ) {
			if ( aPart.sIndex >= vMits.size() ) { continue; }
			const L::MX_MITIGATION & mMit = vMits[aPart.sIndex];
			CSecureWString swsValue;
			switch ( mMit.ui32Status ) {
				case L::MX_MS_YES : { swsValue = CheckMark() + _DEC_WS_E96CCF45__ + (aPart.swsYes.size() ? aPart.swsYes : CSecureWString( mMit.wsResult )); break; }
				case L::MX_MS_PARTIAL : { swsValue = CautionMark() + _DEC_WS_E96CCF45__ + CSecureWString( mMit.wsResult ); break; }
				case L::MX_MS_NA : { swsValue = _DEC_WS_08D9C5F2_N_A__ + CSecureWString( m_lcConfig.Exceptions().ArchName() ) + _DEC_WS_90B077E1__; break; }
				default : { swsValue = CSecureWString( mMit.wsResult ); }
			}
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = TextWidth( _hDc, swsValue.c_str(), MX_F_SMALL );
			if ( iX > iMargin && iX + iLabW + Scale( 5 ) + iValW > iMargin + iWidth ) {
				iX = iMargin;
				iY += iSmallH + Scale( 6 );
			}
			if ( _bDraw ) {
				const int iDy = iY - m_iScrollY;
				Text( _hDc, aPart.swsLabel.c_str(), LSW_RECT( iX, iDy, iX + iLabW, iDy + iSmallH ), MX_F_SMALL, cColors.crText, uiLine );
				Text( _hDc, swsValue.c_str(), LSW_RECT( iX + iLabW + Scale( 5 ), iDy, iX + iLabW + Scale( 5 ) + iValW, iDy + iSmallH ), MX_F_SMALL, mMit.ui32Status == L::MX_MS_NA ? cColors.crSubtle : MitigationColor( mMit.ui32Status ), uiLine );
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
	int CPeLoadConfigPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	void CPeLoadConfigPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iSmallH = FontHeight( MX_F_SMALL );
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_FFEF4E12_Load_Configuration;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		if ( m_ppoPeObject ) {
			const CSecureWString swsChip = (m_lcConfig.Is64() ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + CPeFormat::Dot() + CSecureWString( m_lcConfig.Exceptions().ArchName() );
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
		auto fFacts = [&]( int _iX, int _iTop, int _iRight, const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFacts ) {
			const int iH = FontHeight( MX_F_NORMAL ) + Scale( 8 );
			int iX = _iX;
			for ( auto & aPart : _vFacts ) {
				const int iLabW = TextWidth( _hDc, aPart.first.c_str(), MX_F_SMALL );
				const int iValW = TextWidth( _hDc, aPart.second.c_str(), MX_F_MONO );
				if ( iX + iLabW + iValW > _iRight ) { break; }
				Text( _hDc, aPart.first.c_str(), LSW_RECT( iX, _iTop, iX + iLabW, _iTop + iH ), MX_F_SMALL, cColors.crSubtle, uiLine );
				iX += iLabW + Scale( 5 );
				Text( _hDc, aPart.second.c_str(), LSW_RECT( iX, _iTop, iX + iValW, _iTop + iH ), MX_F_MONO, cColors.crText, uiLine );
				iX += iValW + Scale( 18 );
			}
		};

		if ( m_rMessageCard.right > m_rMessageCard.left ) {
			fCard( m_rMessageCard, cColors.crBack );
			const CSecureWString swsHead = _DEC_WS_D092929D_No_load_configuration_directory;
			const CSecureWString swsBody = _DEC_WS_D1EC37F6_This_image_has_no_IMAGE_LOAD_CONFIG_DIRECTORY__so_it_cannot_declare_Control_Flow_Guard__a__GS_security_cookie_address__EH_continuation_targets__or__on_IA_32__SafeSEH_handlers___Header_level_mitigations_such_as_ASLR_and_NX_still_apply__see_the_Overview_and_PE_Structure_pages_;
			LSW_RECT rHead( m_rMessageCard.left + iPad, fY( m_rMessageCard.top + iPad ), m_rMessageCard.right - iPad, fY( m_rMessageCard.top + iPad ) + FontHeight( MX_F_BOLD ) );
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, uiLine );
			LSW_RECT rBody( rHead.left, rHead.bottom + Scale( 6 ), rHead.right, fY( m_rMessageCard.bottom - iPad ) );
			Text( _hDc, swsBody.c_str(), rBody, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			return;
		}
		if ( !m_lcConfig.Present() ) { return; }

		fCard( m_rToolbarCard, cColors.crBack );
		fCard( m_rListCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );
		{
			const CSecureWString swsLabels[3] = { _DEC_WS_F8C1C572_Group_, _DEC_WS_A2FA2774_Show_, _DEC_WS_AFE84ACB_Addresses_ };
			for ( size_t I = 0; I < 3; ++I ) {
				LSW_RECT rLabel( m_ptLabels[I].x, fY( m_ptLabels[I].y ), m_ptLabels[I].x + Scale( 140 ), fY( m_ptLabels[I].y ) + m_iCtrlH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
			RECT rAddr = {};
			if ( m_pwAddresses ) { ::GetWindowRect( m_pwAddresses->Wnd(), &rAddr ); }
			POINT ptAddr = { rAddr.right, rAddr.top };
			::ScreenToClient( Wnd(), &ptAddr );
			const CSecureWString swsNote = m_swsMessage.size() ? m_swsMessage : _DEC_WS_42E4B91F_Addresses_apply_to_pointer_fields_only_;
			LSW_RECT rNote( ptAddr.x + Scale( 14 ), fY( m_ptLabels[2].y ), m_rToolbarCard.right - iPad, fY( m_ptLabels[2].y ) + m_iCtrlH );
			Text( _hDc, swsNote.c_str(), rNote, MX_F_SMALL, m_swsMessage.empty() ? cColors.crSubtle : (m_bMessageError ? cColors.crWarning : cColors.crGood), uiLine );
		}
		{
			const int iFootTop = fY( m_iListFootY );
			LSW_RECT rLine( m_rListCard.left + 1, iFootTop, m_rListCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rListCard.left + iPad, iFootTop, m_rListCard.right - iPad, fY( m_rListCard.bottom ) );
			const CSecureWString swsRight = _DEC_WS_A80157F6_Offsets_relative_to_structure;
			const int iRightW = TextWidth( _hDc, swsRight.c_str(), MX_F_SMALL );
			Text( _hDc, swsRight.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			size_t sShownFields = 0;
			for ( size_t sIdx : m_vShown ) {
				if ( sIdx < m_lcConfig.Fields().size() ) { ++sShownFields; }
			}
			CSecureWString swsLeft = CPeFormat::Dec( sShownFields ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_lcConfig.Fields().size() ) + _DEC_WS_96BD4090__known_fields + CPeFormat::Dot() + CPeFormat::Dec( StoredCount() ) + _DEC_WS_B550BE4A__stored;
			if ( TrailingSize() ) { swsLeft += CPeFormat::Dot() + CPeFormat::Dec( TrailingSize() ) + _DEC_WS_3766E3F0__unknown_trailing_bytes; }
			if ( m_lcConfig.DeclaredSize() > m_lcConfig.StructureSize() ) { swsLeft += CPeFormat::Dot() + CPeFormat::Dec( m_lcConfig.DeclaredSize() - m_lcConfig.StructureSize() ) + _DEC_WS_838F84D6__declared_bytes_unreadable; }
			LSW_RECT rLeft = rFoot;
			rLeft.right = std::max<LONG>( rFoot.left, rFoot.right - iRightW - Scale( 12 ) );
			Text( _hDc, swsLeft.c_str(), rLeft, MX_F_SMALL, cColors.crSubtle, uiLine );
		}
		{
			const int iTop = fY( m_iInspectorHeadY );
			const L::MX_FIELD * pfField = SelectedField();
			CSecureWString swsHead = _DEC_WS_5AD3F574_No_field_selected;
			if ( pfField ) { swsHead = CSecureWString( pfField->wsName ) + CPeFormat::Dot() + CPeFormat::Hex( pfField->ui32Offset, 3 ); }
			else if ( m_sSelField == m_lcConfig.Fields().size() && TrailingSize() ) { swsHead = _DEC_WS_77FBDAC3_Unknown_trailing_data + CPeFormat::Dot() + CPeFormat::Hex( m_lcConfig.KnownSize(), 3 ); }
			RECT rButton = {};
			if ( m_pwButtons[0] ) { ::GetWindowRect( m_pwButtons[0]->Wnd(), &rButton ); }
			POINT ptButton = { rButton.left, rButton.top };
			::ScreenToClient( Wnd(), &ptButton );
			const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
			LSW_RECT rHead( m_rInspectorCard.left + iPad, iTop, std::max<LONG>( m_rInspectorCard.left + iPad, ptButton.x - Scale( 12 ) ), iTop + iButtonH );
			Text( _hDc, swsHead.c_str(), rHead, pfField ? MX_F_BOLD : MX_F_NORMAL, pfField ? cColors.crText : cColors.crSubtle, uiLine );
		}
		const size_t sTab = m_ptsTabs ? m_ptsTabs->Selected() : SIZE_MAX;
		const int iLeft = m_rInspectorCard.left + iPad;
		const int iRight = m_rInspectorCard.right - iPad;
		auto fNote = [&]( int _iTop, const CSecureWString &_swsText, COLORREF _crColor ) {
			if ( _swsText.empty() ) { return; }
			LSW_RECT rNote( iLeft, fY( _iTop ), iRight, fY( _iTop ) + iSmallH * 2 + Scale( 4 ) );
			Text( _hDc, _swsText.c_str(), rNote, MX_F_SMALL, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
		};
		auto fTabLabel = [&]( const CSecureWString &_swsText ) {
			LSW_RECT rLabel( m_ptTabLabel.x, fY( m_ptTabLabel.y ), m_ptTabLabel.x + Scale( 200 ), fY( m_ptTabLabel.y ) + m_iCtrlH );
			Text( _hDc, _swsText.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
		};
		if ( sTab == MX_IT_FLAGS ) {
			const uint32_t ui32Flags = m_lcConfig.GuardFlags();
			const uint32_t ui32Extra = m_lcConfig.GuardStride() - 4;
			fFacts( iLeft, fY( m_iTabHeadY ), iRight - Scale( 170 ), { { _DEC_WS_DDED47FD_GuardFlags, CPeFormat::Hex( ui32Flags, 8 ) }, { _DEC_WS_E3B6189B_Extra_metadata, CPeFormat::Dec( ui32Extra ) + _DEC_WS_4C8F16E1__B },
				{ _DEC_WS_673D28B7_Entry_size, CPeFormat::Dec( ui32Extra + 4 ) + _DEC_WS_4C8F16E1__B } } );
			uint32_t ui32Known = L::MX_GF_CF_FUNCTION_TABLE_SIZE_MASK;
			for ( size_t I = 0; I < L::GuardFlagCount(); ++I ) {
				std::wstring wsName, wsMeaning;
				ui32Known |= L::GuardFlag( I, wsName, wsMeaning );
			}
			const uint32_t ui32Unknown = ui32Flags & ~ui32Known;
			fNote( m_iNoteY, _DEC_WS_1EA5A10B_Unknown_bits__ + CPeFormat::Hex( ui32Unknown, 8 ) + CPeFormat::Dot() + _DEC_WS_77312906_The_upper_nibble_encodes_additional_entry_bytes__not_independent_on_off_flags_, ui32Unknown ? cColors.crWarning : cColors.crSubtle );
			if ( m_rEntryCard.right > m_rEntryCard.left ) {
				fCard( m_rEntryCard, cColors.crPanel );
				const int iCardPad = Scale( 16 );
				const int iTop = fY( m_rEntryCard.top + iCardPad );
				const CSecureWString swsCardTitle = _DEC_WS_81955A2E_Guard_table_entry;
				Text( _hDc, swsCardTitle.c_str(), LSW_RECT( m_rEntryCard.left + iCardPad, iTop, m_rEntryCard.right - iCardPad, iTop + FontHeight( MX_F_BOLD ) ), MX_F_BOLD, cColors.crText, uiLine );
				const CSecureWString swsChip = CPeFormat::Dec( m_ui32Extra + 4 ) + _DEC_WS_C1D51046__bytes;
				const int iChipW = TextWidth( _hDc, swsChip.c_str(), MX_F_SMALL ) + Scale( 16 );
				const int iChipH = iSmallH + Scale( 6 );
				LSW_RECT rChip( m_rEntryCard.right - iCardPad - iChipW, iTop, m_rEntryCard.right - iCardPad, iTop + iChipH );
				FillRoundRect( _hDc, rChip, iChipH / 2, cColors.crBorder, cColors.crBorder, true );
				Text( _hDc, swsChip.c_str(), rChip, MX_F_SMALL, cColors.crText, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
				if ( m_ui32Extra != ui32Extra ) {
					const CSecureWString swsHint = _DEC_WS_39ACE3BE_This_image_uses_ + CPeFormat::Dec( ui32Extra ) + _DEC_WS_0ED4E242__;
					const int iTitleW = TextWidth( _hDc, swsCardTitle.c_str(), MX_F_BOLD );
					Text( _hDc, swsHint.c_str(), LSW_RECT( m_rEntryCard.left + iCardPad + iTitleW + Scale( 12 ), iTop, rChip.left - Scale( 8 ), iTop + FontHeight( MX_F_BOLD ) ), MX_F_SMALL, cColors.crSubtle, uiLine );
				}
				RECT rCombo = {};
				if ( m_pwExtra ) { ::GetWindowRect( m_pwExtra->Wnd(), &rCombo ); }
				POINT ptCombo = { rCombo.left, rCombo.top };
				::ScreenToClient( Wnd(), &ptCombo );
				LSW_RECT rLabel( m_ptTabLabel.x, fY( m_ptTabLabel.y ) - Scale( 6 ), ptCombo.x - Scale( 8 ), fY( m_ptTabLabel.y ) + m_iCtrlH + Scale( 6 ) );
				Text( _hDc, _DEC_WS_0C05AC48_Additional_metadata_bytes.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX );
			}
		}
		else if ( sTab == MX_IT_TABLES ) {
			fTabLabel( _DEC_WS_8CEBFE23_Table_ );
			const L::MX_TABLE & tTable = m_lcConfig.Table( m_ui32Table );
			std::vector<std::pair<CSecureWString, CSecureWString>> vFacts;
			vFacts.push_back( { _DEC_WS_C2F3561D_Address, tTable.ui64Va ? AddressText( tTable.tTable.ui32Rva ) : CPeFormat::Dash() } );
			if ( m_ui32AddressMode != MX_AM_FILE_OFFSET ) { vFacts.push_back( { _DEC_WS_7DA1C37A_File_offset, tTable.tTable.bFile ? CPeFormat::Hex( tTable.tTable.ui64Offset, 8 ) : CPeFormat::Dash() } ); }
			vFacts.push_back( { _DEC_WS_44186B66_Count, CPeFormat::Dec( tTable.ui64Count ) } );
			vFacts.push_back( { _DEC_WS_8DF33E39_Stride, CPeFormat::Dec( tTable.ui32Stride ) + _DEC_WS_4C8F16E1__B } );
			vFacts.push_back( { _DEC_WS_BD07C359_Total_size, tTable.bOverflow ? _DEC_WS_9F02061B_Overflows : (CPeFormat::Dec( tTable.ui64TotalSize ) + _DEC_WS_4C8F16E1__B) } );
			fFacts( iLeft, fY( m_iTabHeadY ), iRight, vFacts );
			CSecureWString swsNote;
			COLORREF crNote = cColors.crSubtle;
			if ( !tTable.bApplicable ) { swsNote = _DEC_WS_F9C203BA_SafeSEH_applies_only_to_IA_32_images__64_bit_and_ARM_images_use_table_based_exception_handling__see_the_Exception_Table_page__; }
			else if ( !tTable.bPresent ) { swsNote = _DEC_WS_B0024CA1_The_image_does_not_declare_this_table_; }
			else {
				std::vector<CSecureWString> vParts;
				if ( tTable.sUnsorted ) { vParts.push_back( CPeFormat::Dec( tTable.sUnsorted ) + _DEC_WS_C1E00D85__out_of_order ); }
				if ( tTable.sDuplicates ) { vParts.push_back( CPeFormat::Dec( tTable.sDuplicates ) + _DEC_WS_9FE8172B__duplicates ); }
				if ( tTable.sOutside && m_ui32Table != L::MX_TB_IAT ) { vParts.push_back( CPeFormat::Dec( tTable.sOutside ) + _DEC_WS_85A6D056__not_in_executable_code ); }
				if ( tTable.sUnrecognized ) { vParts.push_back( CPeFormat::Dec( tTable.sUnrecognized ) + _DEC_WS_65FD8040__not_matching_an_import ); }
				if ( tTable.bTruncated ) { vParts.push_back( _DEC_WS_82E74782_only_ + CPeFormat::Dec( tTable.vEntries.size() ) + _DEC_WS_473EF007__entries_could_be_read ); }
				if ( tTable.vEntries.size() > 50000 ) { vParts.push_back( _DEC_WS_66E95A81_the_first_50_000_entries_are_listed ); }
				for ( size_t I = 0; I < vParts.size(); ++I ) { swsNote += (I ? _DEC_WS_4605DD0F___ : CSecureWString()) + vParts[I]; }
				if ( swsNote.size() ) {
					swsNote = _DEC_WS_3EF1DACC_Problems__ + swsNote + _DEC_WS_0ED4E242__;
					crNote = cColors.crWarning;
				}
				else { swsNote = _DEC_WS_6C778032_Sorted__unique__and_every_target_resolves_; }
			}
			fNote( m_iNoteY, swsNote, crNote );
		}
		else if ( sTab == MX_IT_MITIGATIONS ) {
			fNote( m_iNoteY, _DEC_WS_953E4366_Each_result_is_taken_from_the_image___s_headers_and_load_configuration___It_shows_what_the_image_declares__not_what_the_system_enforces__so_no_overall_score_is_given_, cColors.crSubtle );
		}
		else if ( sTab == MX_IT_RAW ) {
			fTabLabel( _DEC_WS_0C781F32_Scope_ );
			const L::MX_FIELD * pfField = SelectedField();
			std::vector<std::pair<CSecureWString, CSecureWString>> vFacts;
			if ( m_bRawAll ) {
				vFacts.push_back( { _DEC_WS_38EC7BB6_Readable, CPeFormat::Dec( m_lcConfig.StructureSize() ) + _DEC_WS_4C8F16E1__B } );
				vFacts.push_back( { _DEC_WS_4563817F_Declared, CPeFormat::Dec( m_lcConfig.DeclaredSize() ) + _DEC_WS_4C8F16E1__B } );
				vFacts.push_back( { _DEC_WS_BB073106_Known, CPeFormat::Dec( m_lcConfig.KnownSize() ) + _DEC_WS_4C8F16E1__B } );
				vFacts.push_back( { _DEC_WS_1C3FFE9F_Unknown_trailing, CPeFormat::Dec( TrailingSize() ) + _DEC_WS_4C8F16E1__B } );
			}
			else if ( pfField ) {
				vFacts.push_back( { _DEC_WS_5EA6CFE6_Offset, _DEC_WS_7EBE16CD__ + CPeFormat::Hex( pfField->ui32Offset, 3 ) } );
				vFacts.push_back( { _DEC_WS_57F28B54_Size, CPeFormat::Dec( pfField->ui32Size ) + _DEC_WS_4C8F16E1__B } );
				vFacts.push_back( { _DEC_WS_0EA3DD26_Little_endian_value, StoredText( (*pfField) ) } );
			}
			fFacts( iLeft, fY( m_iTabHeadY ), iRight, vFacts );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeLoadConfigPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeLoadConfigPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			auto fRefresh = [&]( bool _bFilter ) {
				if ( _bFilter ) { ApplyFilter(); }
				else { FillList(); }
				UpdateInspector();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			};
			auto fSel = [&]( CWidget * _pwCombo, uint32_t _ui32Max, uint32_t _ui32Default ) {
				const LRESULT lrSel = _pwCombo ? ::SendMessageW( _pwCombo->Wnd(), CB_GETCURSEL, 0, 0 ) : -1;
				return (lrSel >= 0 && lrSel <= LRESULT( _ui32Max )) ? uint32_t( lrSel ) : _ui32Default;
			};
			const L::MX_TABLE & tTable = m_lcConfig.Table( m_ui32Table );
			const L::MX_TABLE_ENTRY * peEntry = m_sSelEntry < tTable.vEntries.size() ? &tTable.vEntries[m_sSelEntry] : nullptr;
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						CSecureWString swsFilter = ControlText( m_pwFilter );
						while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
						while ( swsFilter.size() && swsFilter.front() == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
						for ( auto & aChar : swsFilter ) {
							if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar + 32 ); }
						}
						m_swsFilter = swsFilter;
						fRefresh( true );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_GROUP : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Group = fSel( m_pwGroup, L::MX_G_TOTAL, 0 );
						fRefresh( true );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SHOW : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Show = fSel( m_pwShow, MX_SF_NOT_PRESENT, MX_SF_ALL );
						fRefresh( true );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32AddressMode = fSel( m_pwAddresses, MX_AM_FILE_OFFSET, MX_AM_PREFERRED_VA );
						fRefresh( m_swsFilter.size() != 0 );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SHOW_CLEAR : {
					if ( _wCtrlCode == BN_CLICKED && m_pwShowClear ) {
						m_bShowClear = ::SendMessageW( m_pwShowClear->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EXTRA : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_ui32Extra = fSel( m_pwExtra, 15, 0 );
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TABLE_CHOICE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const uint32_t ui32Table = fSel( m_pwTableChoice, L::MX_TB_TOTAL - 1, L::MX_TB_GFIDS );
						if ( ui32Table != m_ui32Table ) { m_sSelEntry = SIZE_MAX; }
						m_ui32Table = ui32Table;
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SCOPE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						m_bRawAll = fSel( m_pwScope, 1, 0 ) == 1;
						UpdateInspector();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DIRECTORY_IN_HEX : {
					uint64_t ui64Off = 0;
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_lcConfig.DirectoryOffset( ui64Off ) && m_lcConfig.Bytes().size() ) {
						m_fOnAction( MX_A_FIELD_IN_HEX, ui64Off, m_lcConfig.Bytes().size() );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_FIELD_IN_HEX : {
					if ( _wCtrlCode != BN_CLICKED || !m_fOnAction ) { return LSW_H_HANDLED; }
					uint64_t ui64Off = 0;
					const L::MX_FIELD * pfField = SelectedField();
					if ( pfField && FieldFileOffset( (*pfField), ui64Off ) ) { m_fOnAction( MX_A_FIELD_IN_HEX, ui64Off, std::max<uint32_t>( pfField->ui32Available, 1 ) ); }
					else if ( !pfField && TrailingSize() && m_lcConfig.DirectoryOffset( ui64Off ) ) { m_fOnAction( MX_A_FIELD_IN_HEX, ui64Off + m_lcConfig.KnownSize(), TrailingSize() ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_FOLLOW_POINTER : {
					if ( _wCtrlCode == BN_CLICKED ) { FollowPointer(); }
					return LSW_H_HANDLED;
				}
				case MX_CI_INSPECT_TABLE : {
					const L::MX_FIELD * pfField = SelectedField();
					if ( _wCtrlCode == BN_CLICKED && pfField && pfField->ui32Table != L::MX_TB_NONE ) { InspectTable( pfField->ui32Table ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_SLOT_TARGET_IN_HEX : {
					const L::MX_FIELD * pfField = SelectedField();
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && pfField && pfField->bSlot && pfField->bSlotRead && pfField->tSlotTarget.bFile ) {
						const bool bCode = pfField->tSlotTarget.sSection < m_ppoPeObject->Sections().size() &&
							(m_ppoPeObject->Sections()[pfField->tSlotTarget.sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE));
						m_fOnAction( bCode ? MX_A_DISASSEMBLE : MX_A_TARGET_IN_HEX, pfField->tSlotTarget.ui64Offset, 1 );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TABLE_IN_HEX : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && tTable.bPresent && tTable.tTable.bFile ) {
						m_fOnAction( MX_A_TARGET_IN_HEX, tTable.tTable.ui64Offset, std::clamp<uint64_t>( tTable.vEntries.size() * uint64_t( tTable.ui32Stride ), 1, 0x1000000 ) );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ENTRY_IN_HEX : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && peEntry && peEntry->bEntryFile ) { m_fOnAction( MX_A_TARGET_IN_HEX, peEntry->ui64EntryOffset, tTable.ui32Stride ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_TARGET_IN_HEX : {}			MX_FALLTHROUGH
				case MX_CI_DISASSEMBLE_TARGET : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && peEntry && peEntry->tTarget.bFile ) {
						const uint64_t ui64Size = m_ui32Table == L::MX_TB_IAT ? (m_lcConfig.Is64() ? 8 : 4) : 1;
						m_fOnAction( _wId == MX_CI_DISASSEMBLE_TARGET ? MX_A_DISASSEMBLE : MX_A_TARGET_IN_HEX, peEntry->tTarget.ui64Offset, ui64Size );
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_IMPORT : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && peEntry && peEntry->sImport != SIZE_MAX ) { m_fOnAction( MX_A_GO_TO_IMPORT, peEntry->sImport, 0 ); }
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
	CWidget::LSW_HANDLED CPeLoadConfigPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeLoadConfigPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
