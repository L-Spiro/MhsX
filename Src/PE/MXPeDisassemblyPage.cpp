#include "MXPeDisassemblyPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <set>

namespace mx {

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \param _ptTls The TLS directory of the file (for its callbacks), or nullptr.
	 * \param _peExceptions The exception table of the file (for its functions), or nullptr.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeDisassemblyPage::SetPeObject( const CPeObject * _poPeObject, const CPeTls * _ptTls, const CPeExceptions * _peExceptions ) {
		m_ppoPeObject = _poPeObject;
		m_sSel = SIZE_MAX;
		m_vPlaces.clear();
		m_vPreview.clear();
		m_nNames.mNames.clear();
		m_upArch.reset();
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptPlaces && !CreateChildren() ) { return false; }
			const uint32_t ui32Arch = ArchitectureOf( m_ppoPeObject->CoffHeader().Machine );
			if ( ui32Arch != MX_DA_UNKNOWN ) { m_upArch = CDisasmArch::Create( ui32Arch ); }
			GatherPlaces( _ptTls, _peExceptions );

			size_t sCode = 0;
			for ( size_t I = 0; I < m_ppoPeObject->Sections().size(); ++I ) {
				if ( SectionIsCode( I ) ) { ++sCode; }
			}
			m_swsSubtitle = CPeFormat::Dec( m_vPlaces.size() );
			m_swsSubtitle += m_vPlaces.size() == 1 ? _DEC_WS_9FF1A5CA__place_where_code_starts : _DEC_WS_2142B3B9__places_where_code_starts;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sCode );
			m_swsSubtitle += sCode == 1 ? _DEC_WS_56CACB5C__executable_section : _DEC_WS_7985181F__executable_sections;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += Supported() ? CPeFormat::MachineName( m_ppoPeObject->CoffHeader().Machine ) + _DEC_WS_51B2379D__code : _DEC_WS_4FDA286D_Not_decoded_by_The_Codefather;

			BuildSummary();
			ApplyFilter();
			size_t sFirst = SIZE_MAX;
			for ( size_t I = 0; I < m_vPlaces.size() && sFirst == SIZE_MAX; ++I ) {
				if ( m_vPlaces[I].bFile ) { sFirst = I; }
			}
			SetSelectedPlace( sFirst == SIZE_MAX && m_vPlaces.size() ? 0 : sFirst, false );
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Selects a place.
	 *
	 * \param _sIdx The index of the place, or SIZE_MAX.
	 * \param _bNotify If true, the selection callback is called when the selection changes.
	 **/
	void CPeDisassemblyPage::SetSelectedPlace( size_t _sIdx, bool _bNotify ) {
		if ( _sIdx >= m_vPlaces.size() ) { _sIdx = SIZE_MAX; }
		const bool bChanged = _sIdx != m_sSel;
		m_sSel = _sIdx;
		if ( m_ptPlaces ) { m_ptPlaces->SetSelectedId( _sIdx == SIZE_MAX ? 0xFFFFFFFF : uint32_t( _sIdx ), false ); }
		try {
			UpdatePreview();
		}
		catch ( ... ) {
			m_vPreview.clear();
		}
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		if ( bChanged && _bNotify && m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Determines whether the disassembler decodes the code of a machine.
	 *
	 * \param _ui16Machine The machine (IMAGE_FILE_MACHINE_*).
	 * \return Returns the instruction set (MX_DIS_ARCHITECTURE), or MX_DA_UNKNOWN.
	 **/
	uint32_t CPeDisassemblyPage::ArchitectureOf( uint16_t _ui16Machine ) {
		switch ( _ui16Machine ) {
			case MX_IMAGE_FILE_MACHINE_I386 : { return MX_DA_X86_32; }
			case MX_IMAGE_FILE_MACHINE_AMD64 : { return MX_DA_X86_64; }
			default : { return MX_DA_UNKNOWN; }
		}
	}

	/**
	 * Builds the page as text (the summary, the places, and the preview).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDisassemblyPage::ToText() const {
		CSecureWString swsRet = _DEC_WS_96E13B49_Disassembly;
		swsRet.push_back( L'\r' );
		swsRet.push_back( L'\n' );
		swsRet += m_swsSubtitle;
		swsRet.push_back( L'\r' );
		swsRet.push_back( L'\n' );
		if ( m_ppgSummary ) { swsRet += m_ppgSummary->ToText(); }
		swsRet.push_back( L'\r' );
		swsRet.push_back( L'\n' );
		for ( const auto & pPlace : m_vPlaces ) {
			swsRet += KindName( pPlace.ui32Kind );
			swsRet.push_back( L'\t' );
			swsRet += pPlace.swsName;
			swsRet.push_back( L'\t' );
			swsRet += CPeFormat::Hex( pPlace.ui32Rva, 8 );
			swsRet.push_back( L'\t' );
			swsRet += VaText( m_ppoPeObject ? m_ppoPeObject->ImageBase() + pPlace.ui32Rva : pPlace.ui32Rva );
			swsRet.push_back( L'\t' );
			swsRet += pPlace.bFile ? CPeFormat::Hex( pPlace.ui64Offset, 8 ) : CPeFormat::Dash();
			swsRet.push_back( L'\r' );
			swsRet.push_back( L'\n' );
		}
		if ( m_vPreview.size() ) {
			swsRet.push_back( L'\r' );
			swsRet.push_back( L'\n' );
			swsRet += m_swsPreviewTitle;
			swsRet.push_back( L'\r' );
			swsRet.push_back( L'\n' );
			swsRet += PreviewText();
		}
		return swsRet;
	}

	/**
	 * Builds the preview as text.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDisassemblyPage::PreviewText() const {
		CSecureWString swsRet;
		size_t sBytesW = 0;
		for ( const auto & lLine : m_vPreview ) { sBytesW = std::max( sBytesW, lLine.swsBytes.size() ); }
		for ( const auto & lLine : m_vPreview ) {
			swsRet += VaText( lLine.ui64Address );
			swsRet.append( 2, L' ' );
			swsRet += lLine.swsBytes;
			swsRet.append( sBytesW - lLine.swsBytes.size() + 2, L' ' );
			swsRet += lLine.swsText;
			swsRet.push_back( L'\r' );
			swsRet.push_back( L'\n' );
		}
		return swsRet;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDisassemblyPage::StatusText() const {
		if ( !m_ppoPeObject || m_sSel >= m_vPlaces.size() ) { return CSecureWString(); }
		const MX_PLACE & pPlace = m_vPlaces[m_sSel];
		CSecureWString swsRet = KindName( pPlace.ui32Kind );
		swsRet += _DEC_WS_5F1EEC4E___;
		swsRet += pPlace.swsName;
		swsRet += CPeFormat::Dot();
		swsRet += _DEC_WS_457CD59C_VA_;
		swsRet += VaText( m_ppoPeObject->ImageBase() + pPlace.ui32Rva );
		if ( pPlace.bFile ) {
			swsRet += CPeFormat::Dot();
			swsRet += _DEC_WS_59C1F6A4_File_offset_;
			swsRet += CPeFormat::Hex( pPlace.ui64Offset, 8 );
		}
		return swsRet;
	}

	/**
	 * Gets the name of a kind of place.
	 *
	 * \param _ui32Kind The kind (MX_KINDS).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDisassemblyPage::KindName( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_K_ENTRY : { return _DEC_WS_8E968F45_Entry_Point; }
			case MX_K_TLS : { return _DEC_WS_AD855AC5_TLS_Callback; }
			case MX_K_EXPORT : { return _DEC_WS_452013A2_Export; }
			case MX_K_FUNCTION : { return _DEC_WS_33D8746B_Function; }
			case MX_K_SECTION : { return _DEC_WS_E2CE4373_Section; }
			default : { return CPeFormat::Dash(); }
		}
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeDisassemblyPage::CreateChildren() {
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

		m_ppgSummary = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_SUMMARY ), this );
		if ( !m_ppgSummary ) { return false; }

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_72D15CB8_Filter_places___;
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		auto fColumn = []( std::vector<CPeTable::MX_COLUMN> &_vColumns, const CSecureWString &_swsTitle, int _iWidth, bool _bRight, bool _bMono, bool _bStretch, bool _bTextSort ) {
			CPeTable::MX_COLUMN cColumn;
			cColumn.bBold = _vColumns.empty();
			cColumn.swsTitle = _swsTitle;
			cColumn.iWidth = _iWidth;
			cColumn.bRight = _bRight;
			cColumn.bMono = _bMono;
			cColumn.bStretch = _bStretch;
			cColumn.bTextSort = _bTextSort;
			_vColumns.push_back( cColumn );
		};

		m_ptPlaces = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_PLACES, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptPlaces ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns;
			fColumn( vColumns, _DEC_WS_9BF613E7_Kind, 100, false, false, false, true );
			fColumn( vColumns, _DEC_WS_FE11D138_Name, 160, false, false, true, true );
			fColumn( vColumns, _DEC_WS_7D43A818_RVA, 90, true, true, false, false );
			fColumn( vColumns, _DEC_WS_ACE3992B_VA, 140, true, true, false, false );
			fColumn( vColumns, _DEC_WS_7A0DC64C_File_Offset, 90, true, true, false, false );
			fColumn( vColumns, _DEC_WS_E2CE4373_Section, 80, false, false, false, true );
			m_ptPlaces->SetColumns( vColumns );
		}
		m_ptPlaces->SetEmptyText( _DEC_WS_8A5BC87D_No_places_match_the_filter_ );
		m_ptPlaces->SetOnSelect( [this]( uint32_t _ui32Id ) { SetSelectedPlace( size_t( _ui32Id ), true ); } );
		m_ptPlaces->SetOnActivate( [this]( uint32_t _ui32Id ) {
			SetSelectedPlace( size_t( _ui32Id ), true );
			uint64_t ui64Off, ui64Size;
			if ( m_fOnAction && Supported() && FileRange( m_sSel, ui64Off, ui64Size ) ) { m_fOnAction( m_vPlaces[m_sSel].ui32Kind == MX_K_SECTION ? MX_A_DISASSEMBLE_SECTION : MX_A_DISASSEMBLE, ui64Off, ui64Size ); }
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_26FA28AE_Open_in_Disassembler, _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_35EAFDE7_Copy_Listing };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_DISASSEMBLE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptPreview = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_PREVIEW, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptPreview ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns;
			fColumn( vColumns, _DEC_WS_C2F3561D_Address, 140, false, true, false, false );
			fColumn( vColumns, _DEC_WS_70586CCA_Bytes, 170, false, true, false, false );
			fColumn( vColumns, _DEC_WS_FD266E81_Instruction, 240, false, true, true, true );
			vColumns[0].bBold = false;
			m_ptPreview->SetColumns( vColumns );
		}
		m_ptPreview->SetEmptyText( _DEC_WS_0A17DD18_Select_a_place_to_see_its_code_ );
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeDisassemblyPage::Layout() {
		if ( !m_ppgSummary || !m_ptPlaces || !m_pwFilter || !m_ptPreview ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 14 );
		const int iGap = Scale( 14 );
		const int iInnerW = iWidth - iPad * 2;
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

		const int iSummaryH = m_ppgSummary->PreferredHeight( iInnerW );
		fPlace( m_ppgSummary, iMargin + iPad, iY + iPad, iInnerW, iSummaryH );
		m_rSummaryCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iPad + iSummaryH + iPad );
		iY = m_rSummaryCard.bottom + iGap;

		m_iFilterH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		m_iFilterY = iY + Scale( 12 );
		const int iFilterW = std::clamp( iWidth / 2, Scale( 120 ), Scale( 320 ) );
		fPlace( m_pwFilter, iMargin + iPad, m_iFilterY, std::min( iFilterW, iInnerW ), m_iFilterH );
		const int iTableTop = m_iFilterY + m_iFilterH + Scale( 12 );
		const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_vPlaces.size(), 3, 12 ) );
		fPlace( m_ptPlaces, iMargin + 1, iTableTop, iWidth - 2, iTableH );
		m_rPlacesCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iTableTop + iTableH + 1 );
		iY = m_rPlacesCard.bottom + iGap;

		const int iTitleH = FontHeight( MX_F_HEADING );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		int iButtonsW = 0;
		for ( auto aButton : m_pwButtons ) { iButtonsW += ButtonWidth( aButton ) + Scale( 8 ); }
		int iTitleW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iTitleW = TextWidth( hDc, m_swsPreviewTitle.c_str(), MX_F_HEADING );
				::ReleaseDC( Wnd(), hDc );
			}
		}
		m_bButtonsBelow = iTitleW + Scale( 16 ) + iButtonsW > iInnerW;
		const int iHeadH = std::max( iTitleH, iButtonH );
		m_iPreviewTitleY = iY + iPad + (iHeadH - iTitleH) / 2;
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
		const int iPreviewTop = iBelow + Scale( 12 );
		const int iPreviewH = CPeTable::HeightForRows( std::clamp<size_t>( m_vPreview.size(), 4, 24 ) );
		fPlace( m_ptPreview, iMargin + 1, iPreviewTop, iWidth - 2, iPreviewH );
		m_iNoteY = iPreviewTop + iPreviewH + Scale( 8 );
		const int iNoteH = m_swsPreviewNote.size() ? FontHeight( MX_F_SMALL ) + Scale( 8 ) : 0;
		m_rPreviewCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iPreviewTop + iPreviewH + 1 + iNoteH );
		iY = m_rPreviewCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gathers the places where code starts and the names of addresses.
	 *
	 * \param _ptTls The TLS directory, or nullptr.
	 * \param _peExceptions The exception table, or nullptr.
	 **/
	void CPeDisassemblyPage::GatherPlaces( const CPeTls * _ptTls, const CPeExceptions * _peExceptions ) {
		const CPeObject & poPe = (*m_ppoPeObject);
		const uint64_t ui64Base = poPe.ImageBase();
		auto fAdd = [&]( uint32_t _ui32Kind, const CSecureWString &_swsName, uint32_t _ui32Rva, uint32_t _ui32Size ) {
			MX_PLACE pPlace;
			pPlace.ui32Kind = _ui32Kind;
			pPlace.swsName = _swsName;
			pPlace.ui32Rva = _ui32Rva;
			pPlace.ui32Size = _ui32Size;
			pPlace.bFile = poPe.RvaToFileOffset( _ui32Rva, pPlace.ui64Offset ) && pPlace.ui64Offset < poPe.FileSize();
			const uint32_t ui32Sect = poPe.SectionByRva( _ui32Rva );
			pPlace.sSection = ui32Sect < poPe.Sections().size() ? size_t( ui32Sect ) : SIZE_MAX;
			pPlace.bCode = pPlace.sSection != SIZE_MAX && SectionIsCode( pPlace.sSection );
			m_vPlaces.push_back( std::move( pPlace ) );
		};
		auto fName = [&]( uint64_t _ui64Va, const CSecureWString &_swsName ) {
			if ( _swsName.size() && m_nNames.mNames.find( _ui64Va ) == m_nNames.mNames.end() ) { m_nNames.mNames[_ui64Va] = _swsName; }
		};

		const uint32_t ui32Entry = poPe.WinHeader().AddressOfEntryPoint;
		if ( ui32Entry ) {
			const CSecureWString swsEntry = poPe.IsDotNet() ? _DEC_WS_AF8BF529__CorExeMain_stub : _DEC_WS_4F57A041_Entry_point;
			fAdd( MX_K_ENTRY, swsEntry, ui32Entry, 0 );
			fName( ui64Base + ui32Entry, _DEC_WS_C03ED7F8_EntryPoint );
		}

		if ( _ptTls ) {
			for ( const auto & cCallback : _ptTls->Callbacks() ) {
				if ( cCallback.ui32Status == CPeTls::MX_CS_TERMINATOR || !cCallback.tTarget.bValid ) { continue; }
				CSecureWString swsName = cCallback.sSymbol.size() ? CPeFormat::Wide( cCallback.sSymbol ) : _DEC_WS_9C42D414_TlsCallback_ + CPeFormat::Dec( cCallback.ui32Index );
				fAdd( MX_K_TLS, swsName, cCallback.tTarget.ui32Rva, 0 );
				fName( ui64Base + cCallback.tTarget.ui32Rva, swsName );
			}
		}

		const auto & vEntries = poPe.ExportEntries();
		const auto & vNames = poPe.ExportNames();
		const uint32_t ui32OrdBase = poPe.ExportDescriptor() ? poPe.ExportDescriptor()->Base : 1;
		for ( const auto & eEntry : vEntries ) {
			if ( !eEntry.bRead || !eEntry.ui32Rva || eEntry.bForwarder ) { continue; }
			const uint32_t ui32Sect = poPe.SectionByRva( eEntry.ui32Rva );
			if ( ui32Sect >= poPe.Sections().size() || !SectionIsCode( ui32Sect ) ) { continue; }
			CSecureWString swsName;
			if ( eEntry.vNames.size() && eEntry.vNames[0] < vNames.size() && vNames[eEntry.vNames[0]].sName.size() ) { swsName = CPeFormat::Wide( vNames[eEntry.vNames[0]].sName ); }
			else { swsName = _DEC_WS_495FDFB3_Ordinal_ + CPeFormat::Dec( uint64_t( ui32OrdBase ) + eEntry.ui32Index ); }
			fAdd( MX_K_EXPORT, swsName, eEntry.ui32Rva, 0 );
			fName( ui64Base + eEntry.ui32Rva, swsName );
		}

		if ( _peExceptions ) {
			std::set<uint32_t> sSeen;
			for ( const auto & pPlace : m_vPlaces ) { sSeen.insert( pPlace.ui32Rva ); }
			for ( const auto & eEntry : _peExceptions->Entries() ) {
				if ( eEntry.ui32End <= eEntry.ui32Begin || !sSeen.insert( eEntry.ui32Begin ).second ) { continue; }
				CSecureWString swsName = _DEC_WS_A6EB3F95_sub_ + CPeFormat::Hex( ui64Base + eEntry.ui32Begin, poPe.Is64() ? 16 : 8 );
				fAdd( MX_K_FUNCTION, swsName, eEntry.ui32Begin, eEntry.ui32End - eEntry.ui32Begin );
				if ( m_vPlaces.size() >= 0x40000 ) { break; }
			}
		}

		for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
			if ( !SectionIsCode( I ) ) { continue; }
			const MX_IMAGE_SECTION_HEADER & ishSect = poPe.Sections()[I];
			fAdd( MX_K_SECTION, CPeFormat::Wide( poPe.SectionName( I ) ), ishSect.VirtualAddress, std::max<uint32_t>( ishSect.Misc.VirtualSize, ishSect.SizeOfRawData ) );
		}

		const auto & vModules = poPe.ImportModules();
		for ( const auto & ifFunc : poPe.ImportFunctions() ) {
			CSecureWString swsName;
			if ( !ifFunc.bByOrdinal && ifFunc.sName.size() ) { swsName = CPeFormat::Wide( ifFunc.sName ); }
			else if ( ifFunc.sModule < vModules.size() ) {
				swsName = CPeFormat::Wide( vModules[ifFunc.sModule].sName );
				swsName.push_back( L'#' );
				swsName += CPeFormat::Dec( ifFunc.ui16Ordinal );
			}
			fName( ui64Base + ifFunc.ui64AddressRva, swsName );
		}
	}

	/**
	 * Fills the summary.
	 **/
	void CPeDisassemblyPage::BuildSummary() {
		if ( !m_ppgSummary || !m_ppoPeObject ) { return; }
		const CPeObject & poPe = (*m_ppoPeObject);
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue;
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;

		CPePropertyGrid::MX_GROUP gCode;
		gCode.swsTitle = _DEC_WS_D7279FA6_Code;
		fProp( gCode, _DEC_WS_DAB8E618_Machine, CPeFormat::MachineName( poPe.CoffHeader().Machine ), false );
		CSecureWString swsSet;
		switch ( ArchitectureOf( poPe.CoffHeader().Machine ) ) {
			case MX_DA_X86_32 : { swsSet = _DEC_WS_C6784B4A_IA_32__x86__32_bit_; break; }
			case MX_DA_X86_64 : { swsSet = _DEC_WS_FAC08319_x86_64__64_bit_long_mode_; break; }
			default : { swsSet = _DEC_WS_4FDA286D_Not_decoded_by_The_Codefather; }
		}
		fProp( gCode, _DEC_WS_B710F0FD_Instruction_Set, swsSet, false );
		fProp( gCode, _DEC_WS_A663CF0F_Image_Base, VaText( poPe.ImageBase() ), true );
		const uint32_t ui32Entry = poPe.WinHeader().AddressOfEntryPoint;
		if ( ui32Entry ) {
			CSecureWString swsEntry = VaText( poPe.ImageBase() + ui32Entry );
			swsEntry += _DEC_WS_9CE60BF7___RVA_;
			swsEntry += CPeFormat::Hex( ui32Entry, 8 );
			const uint32_t ui32Sect = poPe.SectionByRva( ui32Entry );
			if ( ui32Sect < poPe.Sections().size() ) {
				swsEntry += _DEC_WS_43865999___;
				swsEntry += CPeFormat::Wide( poPe.SectionName( ui32Sect ) );
			}
			swsEntry.push_back( L')' );
			fProp( gCode, _DEC_WS_8E968F45_Entry_Point, swsEntry, true );
		}
		else { fProp( gCode, _DEC_WS_8E968F45_Entry_Point, _DEC_WS_DFA2AFF1_None, false ); }
		vGroups.push_back( gCode );

		CPePropertyGrid::MX_GROUP gPlaces;
		gPlaces.swsTitle = _DEC_WS_71EAB600_Where_Code_Starts;
		size_t sCounts[MX_K_SECTION + 1] = {};
		for ( const auto & pPlace : m_vPlaces ) {
			if ( pPlace.ui32Kind <= MX_K_SECTION ) { ++sCounts[pPlace.ui32Kind]; }
		}
		uint64_t ui64CodeBytes = 0;
		for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
			if ( SectionIsCode( I ) ) { ui64CodeBytes += poPe.Sections()[I].SizeOfRawData; }
		}
		fProp( gPlaces, _DEC_WS_69560EB4_Executable_Sections, CPeFormat::Dec( sCounts[MX_K_SECTION] ) + CPeFormat::Dot() + CPeFormat::SizeShort( ui64CodeBytes ), false );
		fProp( gPlaces, _DEC_WS_F0AD7C6E_TLS_Callbacks, CPeFormat::Dec( sCounts[MX_K_TLS] ), false );
		fProp( gPlaces, _DEC_WS_3BA14DC9_Exported_Functions, CPeFormat::Dec( sCounts[MX_K_EXPORT] ), false );
		fProp( gPlaces, _DEC_WS_3F4D7666_Exception_Table_Functions, CPeFormat::Dec( sCounts[MX_K_FUNCTION] ), false );
		if ( !Supported() ) {
			gPlaces.swsNote = _DEC_WS_72C864CF_The_Codefather_disassembles_x86_and_x86_64_executables___The_places_are_still_listed__and_their_bytes_can_be_opened_in_Deus_Hex_Machina_;
			gPlaces.crNote = Colors().crWarning;
		}
		else if ( poPe.IsDotNet() ) {
			gPlaces.swsNote = _DEC_WS_EE0A51EA_This_is_a__NET_assembly__most_of_its_code_is_CIL__which_runs_through_the__NET_runtime_and_is_not_machine_code___Only_native_code__such_as_the_entry_stub__can_be_disassembled_;
		}
		else {
			gPlaces.swsNote = _DEC_WS_F0CB9A7E_Open_in_Disassembler_analyzes_the_whole_file_in_The_Codefather_and_moves_to_the_selected_place___Places_the_analysis_did_not_reach_are_marked_as_functions_;
		}
		vGroups.push_back( gPlaces );
		m_ppgSummary->SetGroups( vGroups );
	}

	/**
	 * Fills the table with the places that match the filter.
	 **/
	void CPeDisassemblyPage::ApplyFilter() {
		if ( !m_ptPlaces || !m_ppoPeObject ) { return; }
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

		const CPeObject & poPe = (*m_ppoPeObject);
		const COLORREF crSubtle = Colors().crSubtle;
		std::vector<CPeTable::MX_ROW> vRows;
		vRows.reserve( m_vPlaces.size() );
		for ( size_t I = 0; I < m_vPlaces.size(); ++I ) {
			const MX_PLACE & pPlace = m_vPlaces[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells.push_back( KindName( pPlace.ui32Kind ) );
			rRow.vCells.push_back( pPlace.swsName );
			rRow.vCells.push_back( CPeFormat::Hex( pPlace.ui32Rva, 8 ) );
			rRow.vCells.push_back( VaText( poPe.ImageBase() + pPlace.ui32Rva ) );
			rRow.vCells.push_back( pPlace.bFile ? CPeFormat::Hex( pPlace.ui64Offset, 8 ) : CPeFormat::Dash() );
			rRow.vCells.push_back( pPlace.sSection != SIZE_MAX ? CPeFormat::Wide( poPe.SectionName( pPlace.sSection ) ) : CPeFormat::Dash() );
			rRow.vSortKeys = {
				uint64_t( pPlace.ui32Kind ),
				0,
				pPlace.ui32Rva,
				pPlace.ui32Rva,
				pPlace.bFile ? pPlace.ui64Offset : UINT64_MAX,
				0,
			};
			if ( !pPlace.bCode ) { rRow.vColors = { CLR_INVALID, crSubtle, CLR_INVALID, CLR_INVALID, CLR_INVALID, crSubtle }; }
			if ( swsNeedle.size() ) {
				const CSecureWString swsHay = fLower( rRow.vCells[0] + L' ' + rRow.vCells[1] + L' ' + rRow.vCells[2] + L' ' + rRow.vCells[3] + L' ' + rRow.vCells[4] + L' ' + rRow.vCells[5] );
				if ( swsHay.find( swsNeedle ) == CSecureWString::npos ) { continue; }
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_sShown = vRows.size();
		m_ptPlaces->SetRows( vRows );
		if ( m_sSel != SIZE_MAX ) { m_ptPlaces->SetSelectedId( uint32_t( m_sSel ), false ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Decodes the code at the selected place and updates the buttons.
	 **/
	void CPeDisassemblyPage::UpdatePreview() {
		m_vPreview.clear();
		m_swsPreviewNote.clear();
		const bool bSel = m_ppoPeObject && m_sSel < m_vPlaces.size();
		uint64_t ui64Off = 0, ui64Size = 0;
		const bool bFile = bSel && FileRange( m_sSel, ui64Off, ui64Size );
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), (bFile && Supported()) ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), bFile ? TRUE : FALSE ); }
		if ( !bSel ) {
			m_swsPreviewTitle = _DEC_WS_A6B0953A_No_place_selected;
			if ( m_pwButtons[2] ) { ::EnableWindow( m_pwButtons[2]->Wnd(), FALSE ); }
			if ( m_ptPreview ) { m_ptPreview->SetRows( std::vector<CPeTable::MX_ROW>() ); }
			return;
		}
		const CPeObject & poPe = (*m_ppoPeObject);
		const MX_PLACE & pPlace = m_vPlaces[m_sSel];
		m_swsPreviewTitle = KindName( pPlace.ui32Kind ) + _DEC_WS_5F1EEC4E___ + pPlace.swsName;

		if ( !Supported() ) { m_swsPreviewNote = _DEC_WS_47889D1E_The_Codefather_does_not_decode_the_code_of_this_machine_yet_; }
		else if ( !bFile ) { m_swsPreviewNote = _DEC_WS_12F3C8F5_This_place_has_no_bytes_in_the_file__it_is_in_uninitialized_memory_or_outside_every_section__; }
		else if ( !pPlace.bCode ) { m_swsPreviewNote = _DEC_WS_9D8D9232_This_place_is_not_in_an_executable_section__the_bytes_are_decoded_anyway_; }

		if ( Supported() && bFile ) {
			uint64_t ui64Avail = poPe.FileSize() - ui64Off;
			if ( pPlace.sSection != SIZE_MAX ) {
				const MX_IMAGE_SECTION_HEADER & ishSect = poPe.Sections()[pPlace.sSection];
				const uint64_t ui64SectEnd = uint64_t( ishSect.PointerToRawData ) + ishSect.SizeOfRawData;
				if ( ui64SectEnd > ui64Off ) { ui64Avail = std::min( ui64Avail, ui64SectEnd - ui64Off ); }
			}
			if ( pPlace.ui32Size && pPlace.ui32Kind == MX_K_FUNCTION ) { ui64Avail = std::min<uint64_t>( ui64Avail, pPlace.ui32Size ); }
			const uint32_t ui32Read = uint32_t( std::min<uint64_t>( ui64Avail, MX_L_PREVIEW_BYTES ) );
			std::vector<uint8_t> vBytes( ui32Read );
			if ( ui32Read && poPe.ReadFileBytes( ui64Off, vBytes.data(), ui32Read ) ) {
				const CDisassemblerBase & dbDecoder = m_upArch->Decoder();
				const CDisasmFormatterBase & dfbFormatter = m_upArch->Formatter();
				const MX_DIS_FORMAT_OPTIONS dfoOptions = m_upArch->DefaultOptions();
				const bool bStopAtFlow = pPlace.ui32Kind != MX_K_SECTION;
				size_t sPos = 0;
				bool bEnded = false;
				while ( sPos < vBytes.size() && m_vPreview.size() < MX_L_PREVIEW_LINES ) {
					MX_DIS_CONTEXT dcContext;
					dcContext.ui64Address = poPe.ImageBase() + pPlace.ui32Rva + sPos;
					dcContext.ui32Architecture = m_upArch->Architecture();
					MX_DIS_INSTRUCTION diInstr;
					MX_LINE lLine;
					lLine.ui64Address = dcContext.ui64Address;
					if ( !dbDecoder.Decode( vBytes.data() + sPos, vBytes.size() - sPos, dcContext, MX_DDL_INFO, diInstr ) || !diInstr.ui8Size || diInstr.ui8Size > vBytes.size() - sPos ) {
						lLine.swsBytes = CPeFormat::HexBytes( vBytes.data() + sPos, 1 );
						lLine.swsText = _DEC_WS_24368B1D__not_a_valid_instruction_;
						m_vPreview.push_back( std::move( lLine ) );
						bEnded = true;
						break;
					}
					lLine.swsBytes = CPeFormat::HexBytes( diInstr.ui8Bytes, std::min<size_t>( diInstr.ui8Size, std::size( diInstr.ui8Bytes ) ) );
					MX_DIS_TEXT dtText;
					if ( dfbFormatter.Format( diInstr, dfoOptions, &m_nNames, dtText ) ) { lLine.swsText = CSecureWString( dtText.wsText.c_str() ); }
					else { lLine.swsText = _DEC_WS_6464C2B0__; }
					m_vPreview.push_back( std::move( lLine ) );
					sPos += diInstr.ui8Size;
					if ( bStopAtFlow && diInstr.ui8Condition == MX_DC_ALWAYS &&
						(diInstr.ui8Flow == MX_DFL_JUMP || diInstr.ui8Flow == MX_DFL_RETURN || diInstr.ui8Flow == MX_DFL_RETURN_INTERRUPT || diInstr.ui8Flow == MX_DFL_HALT || diInstr.ui8Flow == MX_DFL_EXCEPTION) ) {
						bEnded = true;
						break;
					}
				}
				if ( m_swsPreviewNote.empty() ) {
					if ( bEnded ) { m_swsPreviewNote = _DEC_WS_F804C537_Decoded_straight_from_the_file_up_to_the_first_unconditional_jump__return__or_stop___Open_in_Disassembler_for_the_full_analysis_; }
					else {
						m_swsPreviewNote = _DEC_WS_4E4B21E4_The_first_ + CPeFormat::Dec( m_vPreview.size() ) + _DEC_WS_5C743C72__instructions__decoded_straight_from_the_file___Open_in_Disassembler_for_the_full_analysis_;
					}
				}
			}
			else if ( m_swsPreviewNote.empty() ) { m_swsPreviewNote = _DEC_WS_CFF636BE_The_bytes_could_not_be_read_from_the_file_; }
		}

		if ( m_pwButtons[2] ) { ::EnableWindow( m_pwButtons[2]->Wnd(), m_vPreview.size() ? TRUE : FALSE ); }
		if ( m_ptPreview ) {
			std::vector<CPeTable::MX_ROW> vRows;
			vRows.reserve( m_vPreview.size() );
			for ( size_t I = 0; I < m_vPreview.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells.push_back( VaText( m_vPreview[I].ui64Address ) );
				rRow.vCells.push_back( m_vPreview[I].swsBytes );
				rRow.vCells.push_back( m_vPreview[I].swsText );
				rRow.vSortKeys = { m_vPreview[I].ui64Address, m_vPreview[I].ui64Address, 0 };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptPreview->SetRows( vRows );
		}
	}

	/**
	 * Gets the file range of a place: from the place to the end of its code (functions), its section's raw data, or one byte.
	 *
	 * \param _sIdx The index of the place.
	 * \param _ui64Offset Receives the file offset.
	 * \param _ui64Size Receives the number of bytes.
	 * \return Returns true if the place is in the file.
	 **/
	bool CPeDisassemblyPage::FileRange( size_t _sIdx, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const {
		if ( !m_ppoPeObject || _sIdx >= m_vPlaces.size() || !m_vPlaces[_sIdx].bFile ) { return false; }
		const MX_PLACE & pPlace = m_vPlaces[_sIdx];
		_ui64Offset = pPlace.ui64Offset;
		uint64_t ui64Avail = m_ppoPeObject->FileSize() - pPlace.ui64Offset;
		if ( pPlace.sSection != SIZE_MAX ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = m_ppoPeObject->Sections()[pPlace.sSection];
			const uint64_t ui64SectEnd = uint64_t( ishSect.PointerToRawData ) + ishSect.SizeOfRawData;
			if ( ui64SectEnd > pPlace.ui64Offset ) { ui64Avail = std::min( ui64Avail, ui64SectEnd - pPlace.ui64Offset ); }
		}
		_ui64Size = pPlace.ui32Size ? std::min<uint64_t>( pPlace.ui32Size, ui64Avail ) : 1;
		_ui64Size = std::max<uint64_t>( _ui64Size, 1 );
		return true;
	}

	/**
	 * Determines whether a section is executable.
	 *
	 * \param _sSection The index of the section.
	 * \return Returns true if the section can be executed or holds code.
	 **/
	bool CPeDisassemblyPage::SectionIsCode( size_t _sSection ) const {
		if ( !m_ppoPeObject || _sSection >= m_ppoPeObject->Sections().size() ) { return false; }
		return (m_ppoPeObject->Sections()[_sSection].Characteristics & (MX_IMAGE_SCN_CNT_CODE | MX_IMAGE_SCN_MEM_EXECUTE)) != 0;
	}

	/**
	 * Formats a virtual address with the digits of the file (8 or 16).
	 *
	 * \param _ui64Va The address.
	 * \return Returns the text.
	 **/
	CSecureWString CPeDisassemblyPage::VaText( uint64_t _ui64Va ) const {
		return CPeFormat::Hex( _ui64Va, (m_ppoPeObject && m_ppoPeObject->Is64()) ? 16 : 8 );
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeDisassemblyPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 160 ), Scale( 1400 ) );
	}

	/**
	 * Gets the height of the title and subtitle.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeDisassemblyPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows a given text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeDisassemblyPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	void CPeDisassemblyPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_96E13B49_Disassembly;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
		const CSecureWString swsNote = _DEC_WS_FF6E63B9_Addresses_at_the_preferred_image_base__hex_;
		Text( _hDc, swsNote.c_str(), rNote, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard ) {
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rSummaryCard );
		fCard( m_rPlacesCard );
		fCard( m_rPreviewCard );

		if ( m_ppoPeObject ) {
			CSecureWString swsCount = CPeFormat::Dec( m_sShown );
			swsCount += _DEC_WS_CA3410D6__of_;
			swsCount += CPeFormat::Dec( m_vPlaces.size() );
			swsCount += m_vPlaces.size() == 1 ? _DEC_WS_04510045__place : _DEC_WS_1DBC2B14__places;
			const int iTop = m_iFilterY - m_iScrollY;
			LSW_RECT rCount( m_rPlacesCard.left + Scale( 14 ), iTop, m_rPlacesCard.right - Scale( 14 ), iTop + m_iFilterH );
			Text( _hDc, swsCount.c_str(), rCount, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
		}

		{
			const int iTop = m_iPreviewTitleY - m_iScrollY;
			int iRight = m_rPreviewCard.right - Scale( 14 );
			if ( !m_bButtonsBelow ) {
				for ( auto aButton : m_pwButtons ) { iRight -= ButtonWidth( aButton ) + Scale( 8 ); }
			}
			LSW_RECT rHead( m_rPreviewCard.left + Scale( 14 ), iTop, std::max<LONG>( iRight, m_rPreviewCard.left + Scale( 14 ) ), iTop + FontHeight( MX_F_HEADING ) );
			Text( _hDc, m_swsPreviewTitle.c_str(), rHead, MX_F_HEADING, m_sSel == SIZE_MAX ? cColors.crSubtle : cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		if ( m_swsPreviewNote.size() ) {
			const int iTop = m_iNoteY - m_iScrollY;
			LSW_RECT rPreviewNote( m_rPreviewCard.left + Scale( 14 ), iTop, m_rPreviewCard.right - Scale( 14 ), iTop + FontHeight( MX_F_SMALL ) );
			Text( _hDc, m_swsPreviewNote.c_str(), rPreviewNote, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeDisassemblyPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeDisassemblyPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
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
			case MX_CI_DISASSEMBLE : {}		MX_FALLTHROUGH
			case MX_CI_OPEN_IN_HEX : {
				uint64_t ui64Off, ui64Size;
				if ( _wCtrlCode == BN_CLICKED && m_fOnAction && FileRange( m_sSel, ui64Off, ui64Size ) ) {
					if ( _wId == MX_CI_DISASSEMBLE && !Supported() ) { return LSW_H_HANDLED; }
					if ( _wId == MX_CI_OPEN_IN_HEX ) { m_fOnAction( MX_A_OPEN_IN_HEX, ui64Off, ui64Size ); }
					else { m_fOnAction( m_vPlaces[m_sSel].ui32Kind == MX_K_SECTION ? MX_A_DISASSEMBLE_SECTION : MX_A_DISASSEMBLE, ui64Off, ui64Size ); }
				}
				return LSW_H_HANDLED;
			}
			case MX_CI_COPY : {
				if ( _wCtrlCode == BN_CLICKED && m_vPreview.size() ) {
					try {
						CSecureWString swsText = m_swsPreviewTitle;
						swsText.push_back( L'\r' );
						swsText.push_back( L'\n' );
						swsText += PreviewText();
						CopyText( Wnd(), swsText );
					}
					catch ( ... ) {}
				}
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDisassemblyPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDisassemblyPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
