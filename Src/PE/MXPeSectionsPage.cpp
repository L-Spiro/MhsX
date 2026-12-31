#include "MXPeSectionsPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeDisassemblyPage.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeSectionsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_sSel = SIZE_MAX;
		m_vCategories.clear();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_pimMap && !CreateChildren() ) { return false; }
			const CPeObject & poPe = (*m_ppoPeObject);
			const size_t sTotal = poPe.Sections().size();
			for ( size_t I = 0; I < sTotal; ++I ) { m_vCategories.push_back( Category( I ) ); }

			m_swsSubtitle = CPeFormat::Dec( sTotal );
			m_swsSubtitle += sTotal == 1 ? _DEC_WS_2C4B18AE__section : _DEC_WS_2A4C0AFC__sections;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += _DEC_WS_36D6B78E_File_image_;
			m_swsSubtitle += CPeFormat::SizeShort( poPe.FileSize() );
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += _DEC_WS_B1A05F94_Virtual_image_;
			m_swsSubtitle += CPeFormat::SizeShort( poPe.SizeOfImage() );

			BuildMap();
			ApplyFilter();
			SetSelectedSection( sTotal ? 0 : SIZE_MAX, false );
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Selects a section.
	 *
	 * \param _sIdx The index of the section, or SIZE_MAX to select nothing.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeSectionsPage::SetSelectedSection( size_t _sIdx, bool _bNotify ) {
		if ( !m_ppoPeObject || _sIdx >= m_ppoPeObject->Sections().size() ) { _sIdx = SIZE_MAX; }
		const bool bChanged = _sIdx != m_sSel;
		m_sSel = _sIdx;
		const uint32_t ui32Id = _sIdx == SIZE_MAX ? 0xFFFFFFFF : uint32_t( _sIdx );
		if ( m_pimMap ) { m_pimMap->SetSelectedId( ui32Id ); }
		if ( m_ptTable ) { m_ptTable->SetSelectedId( ui32Id, false ); }
		try {
			UpdateDetails();
		}
		catch ( ... ) {}
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( bChanged && _bNotify && m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the name of a section as UTF-16 (long names are resolved through the COFF string table).
	 *
	 * \param _sIdx The index of the section.
	 * \return Returns the name.
	 **/
	CSecureWString CPeSectionsPage::SectionNameW( size_t _sIdx ) const {
		if ( !m_ppoPeObject ) { return CSecureWString(); }
		CSecureWString swsName = CPeFormat::Wide( m_ppoPeObject->SectionName( _sIdx ) );
		if ( swsName.empty() ) { swsName = _DEC_WS_20822180_Section_ + CPeFormat::Dec( _sIdx ); }
		return swsName;
	}

	/**
	 * Builds the page as text (the table of sections and the details of the selected section).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::ToText() const {
		CSecureWString swsText = _DEC_WS_D2E021CE_Sections;
		swsText.push_back( L'\r' );
		swsText.push_back( L'\n' );
		swsText += m_swsSubtitle;
		swsText.push_back( L'\r' );
		swsText.push_back( L'\n' );
		swsText.push_back( L'\r' );
		swsText.push_back( L'\n' );
		if ( m_ptTable ) { swsText += m_ptTable->ToText(); }
		if ( m_sSel != SIZE_MAX && m_ppgProperties ) {
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
			swsText += m_swsDetailTitle;
			swsText.push_back( L'\r' );
			swsText.push_back( L'\n' );
			swsText += m_ppgProperties->ToText();
		}
		return swsText;
	}

	/**
	 * Gets the color of a kind of section.
	 *
	 * \param _ui32Category The kind (MX_CATEGORY).
	 * \return Returns the color.
	 **/
	COLORREF CPeSectionsPage::CategoryColor( uint32_t _ui32Category ) {
		switch ( _ui32Category ) {
			case MX_C_CODE : { return RGB( 0x3B, 0x7D, 0xDD ); }
			case MX_C_WRITABLE : { return RGB( 0x3A, 0xA6, 0x5B ); }
			case MX_C_READ_ONLY : { return RGB( 0x8E, 0x6F, 0xD8 ); }
			case MX_C_METADATA : { return RGB( 0xD4, 0xA0, 0x17 ); }
			default : { return RGB( 0x96, 0xA0, 0xAF ); }
		}
	}

	/**
	 * Gets the name of a kind of section.
	 *
	 * \param _ui32Category The kind (MX_CATEGORY).
	 * \return Returns the name.
	 **/
	CSecureWString CPeSectionsPage::CategoryName( uint32_t _ui32Category ) {
		switch ( _ui32Category ) {
			case MX_C_CODE : { return _DEC_WS_91372D5D_Executable_code; }
			case MX_C_WRITABLE : { return _DEC_WS_E7486CBD_Writable_data; }
			case MX_C_READ_ONLY : { return _DEC_WS_86ADD718_Read_only_data; }
			case MX_C_METADATA : { return _DEC_WS_C36DC9F2_PE_metadata; }
			default : { return _DEC_WS_DF01BBBF_Headers_and_padding; }
		}
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeSectionsPage::CreateChildren() {
		m_pimMap = new( std::nothrow ) CPeImageMap( ChildLayout( MX_CI_MAP ), this );
		if ( !m_pimMap ) { return false; }
		m_pimMap->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_ptTable && m_pwFilter ) {
				bool bListed = false;
				m_ptTable->SetSelectedId( _ui32Id, false );
				bListed = m_ptTable->SelectedId() == _ui32Id;
				if ( !bListed ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			}
			SetSelectedSection( size_t( _ui32Id ), true );
		} );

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
		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_12B3F3FA_Filter_sections___;
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		m_ptTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptTable ) { return false; }
		std::vector<CPeTable::MX_COLUMN> vColumns;
		auto fColumn = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bRight, bool _bMono, bool _bStretch, bool _bTextSort ) {
			CPeTable::MX_COLUMN cColumn;
			cColumn.bBold = vColumns.empty();
			cColumn.swsTitle = _swsTitle;
			cColumn.iWidth = _iWidth;
			cColumn.bRight = _bRight;
			cColumn.bMono = _bMono;
			cColumn.bStretch = _bStretch;
			cColumn.bTextSort = _bTextSort;
			vColumns.push_back( cColumn );
		};
		fColumn( _DEC_WS_FE11D138_Name, 120, false, false, true, true );
		fColumn( _DEC_WS_7D43A818_RVA, 96, true, true, false, false );
		fColumn( _DEC_WS_DDC93A8A_Virtual_Size, 96, true, false, false, false );
		fColumn( _DEC_WS_7A0DC64C_File_Offset, 96, true, true, false, false );
		fColumn( _DEC_WS_FEB02AB6_Raw_Size, 96, true, false, false, false );
		fColumn( _DEC_WS_62FF0D40_R_W_X, 60, false, true, false, true );
		fColumn( _DEC_WS_31A8F9E1_Entropy, 70, true, false, false, false );
		m_ptTable->SetColumns( vColumns );
		m_ptTable->SetEmptyText( _DEC_WS_4AFEFF71_No_sections_match_the_filter_ );
		m_ptTable->SetOnSelect( [this]( uint32_t _ui32Id ) { SetSelectedSection( size_t( _ui32Id ), true ); } );
		m_ptTable->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( m_fOnAction && m_ppoPeObject && _ui32Id < m_ppoPeObject->Sections().size() ) { m_fOnAction( MX_A_SHOW_IN_STRUCTURE, size_t( _ui32Id ) ); }
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_43A7D9E6_Show_in_Structure, _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_26FA28AE_Open_in_Disassembler };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_SHOW_IN_STRUCTURE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeSectionsPage::Layout() {
		if ( !m_pimMap || !m_ptTable || !m_pwFilter || !m_ppgProperties ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 14 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 8 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};

		const int iMapH = m_pimMap->PreferredHeight( iWidth - 2 );
		m_rMapCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iMapH + 2 );
		fPlace( m_pimMap, iMargin + 1, iY + 1, iWidth - 2, iMapH );
		iY = m_rMapCard.bottom + iGap;

		const size_t sTotal = m_ppoPeObject ? m_ppoPeObject->Sections().size() : 0;
		m_iFilterH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		m_iFilterY = iY + Scale( 12 );
		const int iFilterW = std::clamp( iWidth / 2, Scale( 120 ), Scale( 320 ) );
		fPlace( m_pwFilter, iMargin + iPad, m_iFilterY, std::min( iFilterW, iWidth - iPad * 2 ), m_iFilterH );
		const int iTableTop = m_iFilterY + m_iFilterH + Scale( 12 );
		const int iTableH = CPeTable::HeightForRows( std::min<size_t>( sTotal, 14 ) );
		fPlace( m_ptTable, iMargin + 1, iTableTop, iWidth - 2, iTableH );
		m_rTableCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iTableTop + iTableH + 1 );
		iY = m_rTableCard.bottom + iGap;

		const int iTitleH = FontHeight( MX_F_HEADING );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		int iButtonsW = 0;
		for ( auto aButton : m_pwButtons ) { iButtonsW += ButtonWidth( aButton ) + Scale( 8 ); }
		int iTitleW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iTitleW = TextWidth( hDc, m_swsDetailTitle.c_str(), MX_F_HEADING );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		const int iInnerW = iWidth - iPad * 2;
		m_bButtonsBelow = iTitleW + Scale( 16 ) + iButtonsW > iInnerW;
		const int iHeadH = std::max( iTitleH, iButtonH );
		m_iDetailTitleY = iY + iPad + (iHeadH - iTitleH) / 2;
		int iButtonY = iY + iPad + (iHeadH - iButtonH) / 2;
		int iBelow = iY + iPad + iHeadH;
		if ( m_bButtonsBelow ) {
			iButtonY = iBelow + Scale( 8 );
			iBelow = iButtonY + iButtonH;
		}
		{
			int iX = m_bButtonsBelow ? iMargin + iPad : iMargin + iWidth - iPad - iButtonsW + Scale( 8 );
			for ( auto aButton : m_pwButtons ) {
				const int iW = ButtonWidth( aButton );
				fPlace( aButton, iX, iButtonY, iW, iButtonH );
				iX += iW + Scale( 8 );
			}
		}
		const int iPropsTop = iBelow + Scale( 12 );
		const int iPropsH = m_ppgProperties->PreferredHeight( iInnerW );
		fPlace( m_ppgProperties, iMargin + iPad, iPropsTop, iInnerW, iPropsH );
		m_rDetailCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iPropsTop + iPropsH + iPad );
		iY = m_rDetailCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the image map.
	 **/
	void CPeSectionsPage::BuildMap() {
		if ( !m_pimMap || !m_ppoPeObject ) { return; }
		const CPeObject & poPe = (*m_ppoPeObject);
		const auto & vSections = poPe.Sections();
		const uint32_t ui32Digits = 8;
		const COLORREF crHeaders = CategoryColor( MX_C_HEADERS );
		const COLORREF crPadding = Blend( crHeaders, RGB( 0xFF, 0xFF, 0xFF ), 0.45 );
		const COLORREF crUnmapped = RGB( 0x6E, 0x78, 0x86 );
		const COLORREF crOverlay = RGB( 0x55, 0x60, 0x6E );
		const COLORREF crNoSection = RGB( 0xC4, 0xC9, 0xD0 );
		const COLORREF crUninit = RGB( 0x80, 0x88, 0x94 );
		bool bOverlay = false, bUnmapped = false, bUninit = false, bNoSection = false;

		auto fDetails = [&]( const CSecureWString &_swsName, const CSecureWString &_swsPrefix, uint64_t _ui64Start, uint64_t _ui64Size ) {
			CSecureWString swsText = _swsName;
			swsText += CPeFormat::Dot();
			swsText += _swsPrefix;
			swsText += RangeText( _ui64Start, _ui64Size, ui32Digits );
			swsText += CPeFormat::Dot();
			swsText += CPeFormat::SizeShort( _ui64Size );
			return swsText;
		};
		auto fSegment = [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vSegs, uint64_t _ui64Start, uint64_t _ui64Size, COLORREF _crColor,
			const CSecureWString &_swsLabel, const CSecureWString &_swsName, const CSecureWString &_swsPrefix, uint32_t _ui32Id, bool _bHatched ) {
			if ( !_ui64Size ) { return; }
			CPeImageMap::MX_SEGMENT sSeg;
			sSeg.ui64Start = _ui64Start;
			sSeg.ui64Size = _ui64Size;
			sSeg.crColor = _crColor;
			sSeg.swsLabel = _swsLabel;
			sSeg.swsDetails = fDetails( _swsName, _swsPrefix, _ui64Start, _ui64Size );
			sSeg.ui32Id = _ui32Id;
			sSeg.bHatched = _bHatched;
			_vSegs.push_back( sSeg );
		};
		auto fWithNote = []( const CSecureWString &_swsName, const CSecureWString &_swsNote ) {
			CSecureWString swsText = _swsName;
			swsText.push_back( L' ' );
			swsText.push_back( L'(' );
			swsText += _swsNote;
			swsText.push_back( L')' );
			return swsText;
		};
		auto fFinish = [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vSegs, uint64_t _ui64Total, const std::function<void ( std::vector<CPeImageMap::MX_SEGMENT> &, uint64_t, uint64_t )> &_fGap ) {
			std::stable_sort( _vSegs.begin(), _vSegs.end(), []( const CPeImageMap::MX_SEGMENT &_sA, const CPeImageMap::MX_SEGMENT &_sB ) { return _sA.ui64Start < _sB.ui64Start; } );
			std::vector<CPeImageMap::MX_SEGMENT> vOut;
			uint64_t ui64Prev = 0;
			for ( auto & aSeg : _vSegs ) {
				const uint64_t ui64End = std::min( aSeg.ui64Start + aSeg.ui64Size, _ui64Total );
				const uint64_t ui64Start = std::max( aSeg.ui64Start, ui64Prev );
				if ( ui64Start >= ui64End ) { continue; }
				if ( ui64Start > ui64Prev ) { _fGap( vOut, ui64Prev, ui64Start - ui64Prev ); }
				CPeImageMap::MX_SEGMENT sSeg = aSeg;
				sSeg.ui64Start = ui64Start;
				sSeg.ui64Size = ui64End - ui64Start;
				vOut.push_back( sSeg );
				ui64Prev = ui64End;
			}
			if ( ui64Prev < _ui64Total ) { _fGap( vOut, ui64Prev, _ui64Total - ui64Prev ); }
			_vSegs.swap( vOut );
		};

		std::vector<CPeImageMap::MX_ROW> vRows;
		const CSecureWString swsHeaders = _DEC_WS_38BE7619_Headers;
		const CSecureWString swsPadding = _DEC_WS_CA491992_Padding;
		const CSecureWString swsAlignGap = _DEC_WS_10CF2E1E_alignment_gap;
		const CSecureWString swsZeroFilled = _DEC_WS_7E141F5C_uninitialized__zero_filled;
		const CSecureWString swsRawPadding = _DEC_WS_7F40E80C_raw_alignment_padding;
		const CSecureWString swsEmpty;
		{
			CPeImageMap::MX_ROW rFile;
			rFile.swsLabel = _DEC_WS_2CAD992E_File;
			rFile.ui64Total = poPe.FileSize();
			const CSecureWString swsPrefix = _DEC_WS_6FE6175B_offset_;
			const uint64_t ui64FileAlign = std::max<uint64_t>( poPe.FileAlignment(), 0x200 );
			if ( rFile.ui64Total ) {
				fSegment( rFile.vSegments, 0, std::min<uint64_t>( poPe.SizeOfHeaders(), rFile.ui64Total ), crHeaders, swsHeaders, swsHeaders, swsPrefix, 0xFFFFFFFF, false );
				for ( size_t I = 0; I < vSections.size(); ++I ) {
					const MX_IMAGE_SECTION_HEADER & ishSect = vSections[I];
					if ( !ishSect.SizeOfRawData || ishSect.PointerToRawData >= rFile.ui64Total ) { continue; }
					const uint64_t ui64Raw = std::min<uint64_t>( ishSect.SizeOfRawData, rFile.ui64Total - ishSect.PointerToRawData );
					const uint64_t ui64Used = (ishSect.Misc.VirtualSize && ishSect.Misc.VirtualSize < ui64Raw) ? uint64_t( ishSect.Misc.VirtualSize ) : ui64Raw;
					const CSecureWString swsName = SectionNameW( I );
					const COLORREF crSect = CategoryColor( m_vCategories[I] );
					fSegment( rFile.vSegments, ishSect.PointerToRawData, ui64Used, crSect, swsName, swsName, swsPrefix, uint32_t( I ), false );
					fSegment( rFile.vSegments, ishSect.PointerToRawData + ui64Used, ui64Raw - ui64Used, Blend( crSect, RGB( 0xFF, 0xFF, 0xFF ), 0.5 ), swsEmpty,
						fWithNote( swsName, swsRawPadding ), swsPrefix, uint32_t( I ), false );
				}
				uint64_t ui64CertStart = 0, ui64CertEnd = 0;
				if ( poPe.HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) ) {
					ui64CertStart = poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
					ui64CertEnd = std::min<uint64_t>( ui64CertStart + poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size, rFile.ui64Total );
					if ( ui64CertStart < ui64CertEnd ) {
						fSegment( rFile.vSegments, ui64CertStart, ui64CertEnd - ui64CertStart, CategoryColor( MX_C_METADATA ), _DEC_WS_951720A7_Certificates,
							_DEC_WS_951720A7_Certificates, swsPrefix, 0xFFFFFFFF, false );
					}
				}
				if ( poPe.OverlaySize() ) {
					uint64_t ui64Start = poPe.OverlayOffset();
					const uint64_t ui64End = std::min<uint64_t>( ui64Start + poPe.OverlaySize(), rFile.ui64Total );
					if ( ui64CertStart < ui64CertEnd && ui64CertStart <= ui64Start && ui64CertEnd > ui64Start ) { ui64Start = ui64CertEnd; }
					if ( ui64Start < ui64End ) {
						fSegment( rFile.vSegments, ui64Start, ui64End - ui64Start, crOverlay, _DEC_WS_76420522_Overlay, _DEC_WS_76420522_Overlay, swsPrefix, 0xFFFFFFFF, false );
						bOverlay = true;
					}
				}
				fFinish( rFile.vSegments, rFile.ui64Total, [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vOut, uint64_t _ui64Start, uint64_t _ui64Size ) {
					if ( _ui64Size < ui64FileAlign ) {
						fSegment( _vOut, _ui64Start, _ui64Size, crPadding, swsEmpty, swsPadding, swsPrefix, 0xFFFFFFFF, false );
					}
					else {
						fSegment( _vOut, _ui64Start, _ui64Size, crUnmapped, swsEmpty, _DEC_WS_24B9B6B7_Unmapped_data, swsPrefix, 0xFFFFFFFF, true );
						bUnmapped = true;
					}
				} );
				vRows.push_back( rFile );
			}
		}
		{
			CPeImageMap::MX_ROW rMem;
			rMem.swsLabel = _DEC_WS_EDC13103_Memory;
			const uint64_t ui64Align = poPe.SectionAlignment();
			const CSecureWString swsPrefix = _DEC_WS_FA7D14BB_RVA_;
			uint64_t ui64Total = poPe.SizeOfImage();
			const uint64_t ui64Headers = poPe.SizeOfHeaders();
			fSegment( rMem.vSegments, 0, ui64Headers, crHeaders, swsHeaders, swsHeaders, swsPrefix, 0xFFFFFFFF, false );
			fSegment( rMem.vSegments, ui64Headers, AlignUp( ui64Headers, ui64Align ) - ui64Headers, crPadding, swsEmpty, fWithNote( swsHeaders, swsAlignGap ), swsPrefix, 0xFFFFFFFF, false );
			ui64Total = std::max( ui64Total, AlignUp( ui64Headers, ui64Align ) );
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const MX_IMAGE_SECTION_HEADER & ishSect = vSections[I];
				const uint64_t ui64Virt = ishSect.Misc.VirtualSize ? ishSect.Misc.VirtualSize : ishSect.SizeOfRawData;
				if ( !ui64Virt ) { continue; }
				const uint64_t ui64Backed = std::min<uint64_t>( ishSect.SizeOfRawData, ui64Virt );
				const uint64_t ui64Aligned = AlignUp( ui64Virt, ui64Align );
				const uint64_t ui64Start = ishSect.VirtualAddress;
				const CSecureWString swsName = SectionNameW( I );
				const COLORREF crSect = CategoryColor( m_vCategories[I] );
				fSegment( rMem.vSegments, ui64Start, ui64Backed, crSect, swsName, swsName, swsPrefix, uint32_t( I ), false );
				if ( ui64Virt > ui64Backed ) {
					fSegment( rMem.vSegments, ui64Start + ui64Backed, ui64Virt - ui64Backed, crSect, ui64Backed ? swsEmpty : swsName,
						fWithNote( swsName, swsZeroFilled ), swsPrefix, uint32_t( I ), true );
					bUninit = true;
				}
				fSegment( rMem.vSegments, ui64Start + ui64Virt, ui64Aligned - ui64Virt, crPadding, swsEmpty, fWithNote( swsName, swsAlignGap ), swsPrefix, uint32_t( I ), false );
				ui64Total = std::max( ui64Total, ui64Start + ui64Aligned );
			}
			rMem.ui64Total = std::min<uint64_t>( ui64Total, 0x100000000ULL );
			if ( rMem.ui64Total ) {
				fFinish( rMem.vSegments, rMem.ui64Total, [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vOut, uint64_t _ui64Start, uint64_t _ui64Size ) {
					fSegment( _vOut, _ui64Start, _ui64Size, crNoSection, swsEmpty, _DEC_WS_718EB0F4_Not_mapped_by_any_section, swsPrefix, 0xFFFFFFFF, true );
					bNoSection = true;
				} );
				vRows.push_back( rMem );
			}
		}

		std::vector<CPeImageMap::MX_LEGEND> vLegend;
		for ( uint32_t I = 0; I < MX_C_TOTAL; ++I ) { vLegend.push_back( { CategoryColor( I ), CategoryName( I ), false } ); }
		if ( bUninit ) { vLegend.push_back( { crUninit, _DEC_WS_1308F9B3_Uninitialized_data, true } ); }
		if ( bUnmapped ) { vLegend.push_back( { crUnmapped, _DEC_WS_24B9B6B7_Unmapped_data, true } ); }
		if ( bOverlay ) { vLegend.push_back( { crOverlay, _DEC_WS_76420522_Overlay, false } ); }
		if ( bNoSection ) { vLegend.push_back( { crNoSection, _DEC_WS_718EB0F4_Not_mapped_by_any_section, true } ); }
		m_pimMap->SetContent( _DEC_WS_97364E10_Image_layout, vRows, vLegend, _DEC_WS_70655FF3_Hover_over_a_region_for_details__click_a_section_to_select_it );
	}

	/**
	 * Fills the table with the sections that match the filter.
	 **/
	void CPeSectionsPage::ApplyFilter() {
		if ( !m_ptTable || !m_ppoPeObject ) { return; }
		CSecureWString swsFilter;
		if ( m_pwFilter ) {
			const int iLen = ::GetWindowTextLengthW( m_pwFilter->Wnd() );
			if ( iLen > 0 ) {
				swsFilter.resize( size_t( iLen ) + 1 );
				const int iGot = ::GetWindowTextW( m_pwFilter->Wnd(), swsFilter.data(), iLen + 1 );
				swsFilter.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
			}
		}
		while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
		while ( swsFilter.size() && swsFilter.front() == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
		auto fLower = []( CSecureWString _swsText ) {
			if ( _swsText.size() ) { ::CharLowerBuffW( _swsText.data(), DWORD( _swsText.size() ) ); }
			return _swsText;
		};
		const CSecureWString swsNeedle = fLower( swsFilter );

		const auto & vSections = m_ppoPeObject->Sections();
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = vSections[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.bSwatch = true;
			rRow.crSwatch = CategoryColor( m_vCategories[I] );
			const bool bRaw = ishSect.SizeOfRawData != 0;
			rRow.vCells.push_back( SectionNameW( I ) );
			rRow.vCells.push_back( CPeFormat::Hex( ishSect.VirtualAddress, 8 ) );
			rRow.vCells.push_back( CPeFormat::SizeShort( ishSect.Misc.VirtualSize ) );
			rRow.vCells.push_back( bRaw ? CPeFormat::Hex( ishSect.PointerToRawData, 8 ) : CPeFormat::Dash() );
			rRow.vCells.push_back( CPeFormat::SizeShort( ishSect.SizeOfRawData ) );
			rRow.vCells.push_back( PermissionLetters( ishSect.Characteristics ) );
			rRow.vCells.push_back( bRaw ? CPeFormat::Fixed( m_ppoPeObject->SectionEntropy( I ), 2 ) : CPeFormat::Dash() );
			rRow.vSortKeys = {
				uint64_t( I ),
				ishSect.VirtualAddress,
				ishSect.Misc.VirtualSize,
				bRaw ? uint64_t( ishSect.PointerToRawData ) : UINT64_MAX,
				ishSect.SizeOfRawData,
				uint64_t( ishSect.Characteristics >> 29 ),
				bRaw ? uint64_t( m_ppoPeObject->SectionEntropy( I ) * 10000.0 ) : 0,
			};
			if ( swsNeedle.size() ) {
				const CSecureWString swsHay = fLower( rRow.vCells[0] + L' ' + CategoryName( m_vCategories[I] ) + L' ' + rRow.vCells[5] + L' ' + Purpose( I ) );
				if ( swsHay.find( swsNeedle ) == CSecureWString::npos ) { continue; }
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_sShown = vRows.size();
		m_ptTable->SetRows( vRows );
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the details of the selected section.
	 **/
	void CPeSectionsPage::UpdateDetails() {
		if ( !m_ppgProperties ) { return; }
		const bool bSel = m_ppoPeObject && m_sSel < m_ppoPeObject->Sections().size();
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), bSel ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), (bSel && m_ppoPeObject->Sections()[m_sSel].SizeOfRawData && m_ppoPeObject->Sections()[m_sSel].PointerToRawData < m_ppoPeObject->FileSize()) ? TRUE : FALSE ); }
		if ( m_pwButtons[2] ) {
			const bool bDisasm = bSel && m_ppoPeObject->Sections()[m_sSel].SizeOfRawData && m_ppoPeObject->Sections()[m_sSel].PointerToRawData < m_ppoPeObject->FileSize() &&
				CPeDisassemblyPage::ArchitectureOf( m_ppoPeObject->CoffHeader().Machine ) != MX_DA_UNKNOWN;
			::EnableWindow( m_pwButtons[2]->Wnd(), bDisasm ? TRUE : FALSE );
		}
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( !bSel ) {
			m_swsDetailTitle = _DEC_WS_F70FCF98_No_section_selected;
			m_ppgProperties->SetGroups( vGroups );
			return;
		}
		const CPeObject & poPe = (*m_ppoPeObject);
		const MX_IMAGE_SECTION_HEADER & ishSect = poPe.Sections()[m_sSel];
		const CSecureWString swsName = SectionNameW( m_sSel );
		m_swsDetailTitle = _DEC_WS_20822180_Section_ + swsName;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue;
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};

		CPePropertyGrid::MX_GROUP gHeader;
		gHeader.swsTitle = _DEC_WS_F4D287CB_Section_Header;
		{
			CSecureWString swsShown = swsName;
			char cRaw[9] = {};
			std::memcpy( cRaw, ishSect.Name, 8 );
			if ( cRaw[0] == '/' ) {
				swsShown.push_back( L' ' );
				swsShown.push_back( L'(' );
				swsShown += CPeFormat::Wide( std::string( cRaw ) );
				swsShown.push_back( L')' );
			}
			fProp( gHeader, _DEC_WS_FE11D138_Name, swsShown, false );
		}
		fProp( gHeader, _DEC_WS_C98A12E6_Header_File_Offset, CPeFormat::Hex( uint64_t( poPe.SectionsOffset() ) + uint64_t( m_sSel ) * sizeof( MX_IMAGE_SECTION_HEADER ), 8 ), true );
		fProp( gHeader, _DEC_WS_09313870_Virtual_Address, CPeFormat::Hex( ishSect.VirtualAddress, 8 ), true );
		fProp( gHeader, _DEC_WS_6CA0D601_Preferred_VA, CPeFormat::Hex( poPe.ImageBase() + ishSect.VirtualAddress, poPe.Is64() ? 16 : 8 ), true );
		fProp( gHeader, _DEC_WS_F8F28FC8_Characteristics, CharacteristicsText( ishSect.Characteristics ), false );
		fProp( gHeader, _DEC_WS_773A8A77_Purpose, Purpose( m_sSel ), false );
		vGroups.push_back( gHeader );

		CPePropertyGrid::MX_GROUP gSize;
		gSize.swsTitle = _DEC_WS_B769BB89_Size_and_Mapping;
		fProp( gSize, _DEC_WS_DDC93A8A_Virtual_Size, SizeAndHex( ishSect.Misc.VirtualSize ), false );
		fProp( gSize, _DEC_WS_56560898_Size_of_Raw_Data, SizeAndHex( ishSect.SizeOfRawData ), false );
		fProp( gSize, _DEC_WS_1CEBB4B8_Raw_Range, ishSect.SizeOfRawData ? RangeText( ishSect.PointerToRawData, ishSect.SizeOfRawData, 8 ) : CPeFormat::Dash(), true );
		const uint64_t ui64Padding = (ishSect.Misc.VirtualSize && ishSect.SizeOfRawData > ishSect.Misc.VirtualSize) ? uint64_t( ishSect.SizeOfRawData - ishSect.Misc.VirtualSize ) : 0;
		const uint64_t ui64Tail = ishSect.Misc.VirtualSize > ishSect.SizeOfRawData ? uint64_t( ishSect.Misc.VirtualSize - ishSect.SizeOfRawData ) : 0;
		fProp( gSize, _DEC_WS_0996C6B2_Raw_Alignment_Padding, ui64Padding ? SizeAndHex( ui64Padding ) : _DEC_WS_DFA2AFF1_None, false );
		fProp( gSize, _DEC_WS_5D839EC7_Zero_Filled_Tail, ui64Tail ? SizeAndHex( ui64Tail ) : _DEC_WS_DFA2AFF1_None, false );
		fProp( gSize, _DEC_WS_AB7143B8_Permissions, PermissionWords( ishSect.Characteristics ), false );
		fProp( gSize, _DEC_WS_31A8F9E1_Entropy, ishSect.SizeOfRawData ? CPeFormat::Fixed( poPe.SectionEntropy( m_sSel ), 3 ) + _DEC_WS_588E91B4__bits_per_byte : CPeFormat::Dash(), false );
		vGroups.push_back( gSize );
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Gets the kind of a section.
	 *
	 * \param _poPe The PE file.
	 * \param _sIdx The index of the section.
	 * \return Returns the kind (MX_CATEGORY).
	 **/
	uint32_t CPeSectionsPage::Classify( const CPeObject &_poPe, size_t _sIdx ) {
		if ( _sIdx >= _poPe.Sections().size() ) { return MX_C_HEADERS; }
		const uint32_t ui32Chars = _poPe.Sections()[_sIdx].Characteristics;
		if ( ui32Chars & (MX_IMAGE_SCN_CNT_CODE | MX_IMAGE_SCN_MEM_EXECUTE) ) { return MX_C_CODE; }
		if ( ui32Chars & MX_IMAGE_SCN_MEM_WRITE ) { return MX_C_WRITABLE; }
		if ( ui32Chars & MX_IMAGE_SCN_MEM_DISCARDABLE ) { return MX_C_METADATA; }
		const uint32_t ui32Meta[] = { MX_IMAGE_DIRECTORY_ENTRY_RESOURCE, MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION, MX_IMAGE_DIRECTORY_ENTRY_BASERELOC };
		for ( auto aDir : ui32Meta ) {
			if ( _poPe.HasDirectory( aDir ) && SectionContains( _poPe, _sIdx, _poPe.DataDirectory()[aDir].VirtualAddress ) ) { return MX_C_METADATA; }
		}
		const MX_IMAGE_SECTION_HEADER & ishSect = _poPe.Sections()[_sIdx];
		const uint64_t ui64Span = ishSect.Misc.VirtualSize ? uint64_t( ishSect.Misc.VirtualSize ) : uint64_t( ishSect.SizeOfRawData );
		if ( ui64Span ) {
			uint64_t ui64Covered = 0;
			const uint32_t ui32Dirs = std::min<uint32_t>( _poPe.NumberOfRvaAndSizes(), 16 );
			for ( uint32_t I = 0; I < ui32Dirs; ++I ) {
				if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY || !_poPe.HasDirectory( I ) ) { continue; }
				const auto & iddDir = _poPe.DataDirectory()[I];
				if ( SectionContains( _poPe, _sIdx, iddDir.VirtualAddress ) ) {
					const uint64_t ui64End = std::min<uint64_t>( uint64_t( iddDir.VirtualAddress ) + iddDir.Size, uint64_t( ishSect.VirtualAddress ) + ui64Span );
					if ( ui64End > iddDir.VirtualAddress ) { ui64Covered += ui64End - iddDir.VirtualAddress; }
				}
			}
			if ( ui64Covered * 2 >= ui64Span ) { return MX_C_METADATA; }
		}
		return MX_C_READ_ONLY;
	}

	/**
	 * Determines whether a section contains an address.
	 *
	 * \param _poPe The PE file.
	 * \param _sIdx The index of the section.
	 * \param _ui32Rva The address (an RVA).
	 * \return Returns true if the address is inside the section in memory.
	 **/
	bool CPeSectionsPage::SectionContains( const CPeObject &_poPe, size_t _sIdx, uint32_t _ui32Rva ) {
		if ( _sIdx >= _poPe.Sections().size() ) { return false; }
		const MX_IMAGE_SECTION_HEADER & ishSect = _poPe.Sections()[_sIdx];
		const uint64_t ui64Span = std::max<uint64_t>( ishSect.Misc.VirtualSize, ishSect.SizeOfRawData );
		return _ui32Rva >= ishSect.VirtualAddress && uint64_t( _ui32Rva ) < uint64_t( ishSect.VirtualAddress ) + ui64Span;
	}

	/**
	 * Gets the kind of a section of the current file.
	 *
	 * \param _sIdx The index of the section.
	 * \return Returns the kind (MX_CATEGORY).
	 **/
	uint32_t CPeSectionsPage::Category( size_t _sIdx ) const {
		return m_ppoPeObject ? Classify( (*m_ppoPeObject), _sIdx ) : uint32_t( MX_C_HEADERS );
	}

	/**
	 * Determines whether a section of the current file contains an address.
	 *
	 * \param _sIdx The index of the section.
	 * \param _ui32Rva The address (an RVA).
	 * \return Returns true if the address is inside the section in memory.
	 **/
	bool CPeSectionsPage::Contains( size_t _sIdx, uint32_t _ui32Rva ) const {
		return m_ppoPeObject ? SectionContains( (*m_ppoPeObject), _sIdx, _ui32Rva ) : false;
	}

	/**
	 * Describes what a section holds.
	 *
	 * \param _sIdx The index of the section.
	 * \return Returns the description.
	 **/
	CSecureWString CPeSectionsPage::Purpose( size_t _sIdx ) const {
		if ( !m_ppoPeObject || _sIdx >= m_ppoPeObject->Sections().size() ) { return CSecureWString(); }
		const CPeObject & poPe = (*m_ppoPeObject);
		const MX_IMAGE_SECTION_HEADER & ishSect = poPe.Sections()[_sIdx];
		CSecureWString swsText;
		const uint32_t ui32Cat = _sIdx < m_vCategories.size() ? m_vCategories[_sIdx] : Category( _sIdx );
		if ( ui32Cat == MX_C_CODE ) { swsText = _DEC_WS_91372D5D_Executable_code; }
		else if ( (ishSect.Characteristics & MX_IMAGE_SCN_CNT_UNINITIALIZED_DATA) && !ishSect.SizeOfRawData ) { swsText = _DEC_WS_1308F9B3_Uninitialized_data; }
		else { swsText = CategoryName( ui32Cat ); }

		std::vector<CSecureWString> vItems;
		if ( Contains( _sIdx, poPe.WinHeader().AddressOfEntryPoint ) && poPe.WinHeader().AddressOfEntryPoint ) { vItems.push_back( _DEC_WS_4F57A041_Entry_point ); }
		const bool bUninitKind = (ishSect.Characteristics & MX_IMAGE_SCN_CNT_UNINITIALIZED_DATA) && !ishSect.SizeOfRawData && ui32Cat != MX_C_CODE;
		if ( !bUninitKind && ((ishSect.Characteristics & MX_IMAGE_SCN_CNT_UNINITIALIZED_DATA) || ishSect.Misc.VirtualSize > ishSect.SizeOfRawData) ) {
			vItems.push_back( _DEC_WS_4E4E4183_uninitialized_data );
		}
		const uint32_t ui32Dirs = std::min<uint32_t>( poPe.NumberOfRvaAndSizes(), 16 );
		for ( uint32_t I = 0; I < ui32Dirs; ++I ) {
			if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY || !poPe.HasDirectory( I ) ) { continue; }
			if ( Contains( _sIdx, poPe.DataDirectory()[I].VirtualAddress ) ) { vItems.push_back( CPeFormat::DirectoryName( I ) ); }
		}
		if ( vItems.size() ) {
			swsText += _DEC_WS_38BD0D4E___contains__;
			for ( size_t I = 0; I < vItems.size(); ++I ) {
				if ( I ) {
					swsText.push_back( L',' );
					swsText.push_back( L' ' );
				}
				swsText += vItems[I];
			}
		}
		if ( ishSect.Characteristics & MX_IMAGE_SCN_MEM_DISCARDABLE ) { swsText += _DEC_WS_005CEF42___discardable_after_loading; }
		if ( ishSect.Characteristics & MX_IMAGE_SCN_MEM_SHARED ) { swsText += _DEC_WS_6CBE89EC___shared_between_processes; }
		return swsText;
	}

	/**
	 * Gets the permissions of a section as "RWX" (with '-' for each missing permission).
	 *
	 * \param _ui32Characteristics The characteristics of the section.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::PermissionLetters( uint32_t _ui32Characteristics ) {
		CSecureWString swsText;
		swsText.push_back( (_ui32Characteristics & MX_IMAGE_SCN_MEM_READ) ? L'R' : L'-' );
		swsText.push_back( (_ui32Characteristics & MX_IMAGE_SCN_MEM_WRITE) ? L'W' : L'-' );
		swsText.push_back( (_ui32Characteristics & MX_IMAGE_SCN_MEM_EXECUTE) ? L'X' : L'-' );
		return swsText;
	}

	/**
	 * Gets the permissions of a section as words.
	 *
	 * \param _ui32Characteristics The characteristics of the section.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::PermissionWords( uint32_t _ui32Characteristics ) {
		CSecureWString swsText;
		auto fAdd = [&]( const CSecureWString &_swsWord ) {
			if ( swsText.size() ) {
				swsText.push_back( L',' );
				swsText.push_back( L' ' );
			}
			swsText += _swsWord;
		};
		if ( _ui32Characteristics & MX_IMAGE_SCN_MEM_READ ) { fAdd( _DEC_WS_3865EE59_Read ); }
		if ( _ui32Characteristics & MX_IMAGE_SCN_MEM_WRITE ) { fAdd( _DEC_WS_BCAA555B_Write ); }
		if ( _ui32Characteristics & MX_IMAGE_SCN_MEM_EXECUTE ) { fAdd( _DEC_WS_30DE2942_Execute ); }
		if ( swsText.empty() ) { swsText = _DEC_WS_8184CD47_No_access; }
		if ( _ui32Characteristics & MX_IMAGE_SCN_MEM_SHARED ) { fAdd( _DEC_WS_138CF4BB_shared ); }
		if ( (_ui32Characteristics & MX_IMAGE_SCN_MEM_WRITE) && (_ui32Characteristics & MX_IMAGE_SCN_MEM_EXECUTE) ) { fAdd( _DEC_WS_914675EA_writable_and_executable ); }
		return swsText;
	}

	/**
	 * Gets the characteristics of a section as hexadecimal followed by the names of the flags.
	 *
	 * \param _ui32Characteristics The characteristics of the section.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::CharacteristicsText( uint32_t _ui32Characteristics ) {
		CSecureWString swsText = CPeFormat::Hex( _ui32Characteristics, 8 );
		std::vector<CSecureWString> vFlags;
		auto fFlag = [&]( uint32_t _ui32Mask, const CSecureWString &_swsName ) {
			if ( _ui32Characteristics & _ui32Mask ) { vFlags.push_back( _swsName ); }
		};
		fFlag( MX_IMAGE_SCN_CNT_CODE, _DEC_WS_77153098_code );
		fFlag( MX_IMAGE_SCN_CNT_INITIALIZED_DATA, _DEC_WS_DABD9FAC_initialized_data );
		fFlag( MX_IMAGE_SCN_CNT_UNINITIALIZED_DATA, _DEC_WS_4E4E4183_uninitialized_data );
		fFlag( MX_IMAGE_SCN_LNK_INFO, _DEC_WS_014CD4E0_link_info );
		fFlag( MX_IMAGE_SCN_LNK_REMOVE, _DEC_WS_1364F97D_link_remove );
		fFlag( MX_IMAGE_SCN_LNK_COMDAT, _DEC_WS_792458AC_COMDAT );
		fFlag( MX_IMAGE_SCN_GPREL, _DEC_WS_5527B68C_GP_relative );
		fFlag( MX_IMAGE_SCN_LNK_NRELOC_OVFL, _DEC_WS_5054543A_extended_relocations );
		fFlag( MX_IMAGE_SCN_MEM_DISCARDABLE, _DEC_WS_0AF227E6_discardable );
		fFlag( MX_IMAGE_SCN_MEM_NOT_CACHED, _DEC_WS_5FE96FE9_not_cached );
		fFlag( MX_IMAGE_SCN_MEM_NOT_PAGED, _DEC_WS_016D9A2E_not_paged );
		fFlag( MX_IMAGE_SCN_MEM_SHARED, _DEC_WS_138CF4BB_shared );
		fFlag( MX_IMAGE_SCN_MEM_EXECUTE, _DEC_WS_FF6310DE_execute );
		fFlag( MX_IMAGE_SCN_MEM_READ, _DEC_WS_98574167_read );
		fFlag( MX_IMAGE_SCN_MEM_WRITE, _DEC_WS_7D6B7A5F_write );
		const uint32_t ui32Align = (_ui32Characteristics & MX_IMAGE_SCN_ALIGN_MASK) >> 20;
		if ( ui32Align >= 1 && ui32Align <= 14 ) { vFlags.push_back( _DEC_WS_E50EE4DD_align_ + CPeFormat::Dec( 1ULL << (ui32Align - 1) ) ); }
		if ( vFlags.size() ) {
			swsText.push_back( L' ' );
			swsText.push_back( L'(' );
			for ( size_t I = 0; I < vFlags.size(); ++I ) {
				if ( I ) {
					swsText.push_back( L',' );
					swsText.push_back( L' ' );
				}
				swsText += vFlags[I];
			}
			swsText.push_back( L')' );
		}
		return swsText;
	}

	/**
	 * Formats a size as a short size followed by the hexadecimal size ("138.3 KiB (0x00022958)").
	 *
	 * \param _ui64Size The size.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::SizeAndHex( uint64_t _ui64Size ) {
		CSecureWString swsText = CPeFormat::SizeShort( _ui64Size );
		swsText.push_back( L' ' );
		swsText.push_back( L'(' );
		swsText += CPeFormat::Hex( _ui64Size, 8 );
		swsText.push_back( L')' );
		return swsText;
	}

	/**
	 * Formats a range as "first - last" in hexadecimal.
	 *
	 * \param _ui64Start The first address.
	 * \param _ui64Size The size of the range (must not be 0).
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text.
	 **/
	CSecureWString CPeSectionsPage::RangeText( uint64_t _ui64Start, uint64_t _ui64Size, uint32_t _ui32Digits ) {
		CSecureWString swsText = CPeFormat::Hex( _ui64Start, _ui32Digits );
		swsText.push_back( L' ' );
		swsText.push_back( wchar_t( 0x2013 ) );
		swsText.push_back( L' ' );
		swsText += CPeFormat::Hex( _ui64Start + (_ui64Size ? _ui64Size - 1 : 0), _ui32Digits );
		return swsText;
	}

	/**
	 * Rounds a value up to a multiple of an alignment.
	 *
	 * \param _ui64Value The value.
	 * \param _ui64Align The alignment (0 or 1 leaves the value unchanged).
	 * \return Returns the aligned value.
	 **/
	uint64_t CPeSectionsPage::AlignUp( uint64_t _ui64Value, uint64_t _ui64Align ) {
		if ( _ui64Align <= 1 || _ui64Value > UINT64_MAX - _ui64Align ) { return _ui64Value; }
		return ((_ui64Value + _ui64Align - 1) / _ui64Align) * _ui64Align;
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeSectionsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 160 ), Scale( 1400 ) );
	}

	/**
	 * Gets the height of the title and subtitle.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeSectionsPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows a given text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeSectionsPage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = _pwButton->GetTextW();
		int iW = Scale( 80 );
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
	void CPeSectionsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_D2E021CE_Sections;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
		const CSecureWString swsNote = _DEC_WS_DBE71A34_RVA___file_offset__hex_;
		Text( _hDc, swsNote.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard ) {
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rMapCard );
		fCard( m_rTableCard );
		fCard( m_rDetailCard );

		if ( m_ppoPeObject ) {
			CSecureWString swsCount = CPeFormat::Dec( m_sShown );
			swsCount += _DEC_WS_CA3410D6__of_;
			swsCount += CPeFormat::Dec( m_ppoPeObject->Sections().size() );
			swsCount += m_ppoPeObject->Sections().size() == 1 ? _DEC_WS_2C4B18AE__section : _DEC_WS_2A4C0AFC__sections;
			const int iTop = m_iFilterY - m_iScrollY;
			LSW_RECT rCount( m_rTableCard.left + Scale( 14 ), iTop, m_rTableCard.right - Scale( 14 ), iTop + m_iFilterH );
			Text( _hDc, swsCount.c_str(), rCount, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
		}

		{
			const int iTop = m_iDetailTitleY - m_iScrollY;
			int iRight = m_rDetailCard.right - Scale( 14 );
			if ( !m_bButtonsBelow ) {
				for ( auto aButton : m_pwButtons ) { iRight -= ButtonWidth( aButton ) + Scale( 8 ); }
			}
			LSW_RECT rHead( m_rDetailCard.left + Scale( 14 ), iTop, std::max<LONG>( iRight, m_rDetailCard.left + Scale( 14 ) ), iTop + FontHeight( MX_F_HEADING ) );
			Text( _hDc, m_swsDetailTitle.c_str(), rHead, MX_F_HEADING, m_sSel == SIZE_MAX ? cColors.crSubtle : cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeSectionsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeSectionsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case MX_CI_FILTER : {
				if ( _wCtrlCode == EN_CHANGE ) {
					try {
						ApplyFilter();
					}
					catch ( ... ) {}
				}
				return LSW_H_HANDLED;
			}
			case MX_CI_SHOW_IN_STRUCTURE : {}		MX_FALLTHROUGH
			case MX_CI_OPEN_IN_HEX : {}				MX_FALLTHROUGH
			case MX_CI_OPEN_IN_DISASSEMBLER : {
				if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSel != SIZE_MAX ) {
					m_fOnAction( uint32_t( MX_A_SHOW_IN_STRUCTURE + (_wId - MX_CI_SHOW_IN_STRUCTURE) ), m_sSel );
				}
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSectionsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeSectionsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
