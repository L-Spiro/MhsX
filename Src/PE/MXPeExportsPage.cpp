#include "MXPeExportsPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXDemangler.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeDisassemblyPage.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>

namespace mx {

	namespace {

		/**
		 * Appends a carriage return and a line feed.
		 *
		 * \param _swsText The text to which to append.
		 **/
		void														AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		/**
		 * Determines whether a decorated name denotes data (a vtable, type information, or a variable).
		 *
		 * \param _sName The name as stored.
		 * \return Returns true if the decoration identifies data.
		 **/
		bool														NameIsData( const std::string &_sName ) {
			const size_t sLen = _sName.size();
			if ( sLen > 4 && _sName[0] == '_' && _sName[1] == 'Z' && _sName[2] == 'T' ) {
				const char cKind = _sName[3];
				return cKind == 'V' || cKind == 'I' || cKind == 'S' || cKind == 'T';
			}
			if ( sLen > 4 && _sName[0] == '?' && _sName[1] == '?' && _sName[2] == '_' && (_sName[3] == '7' || _sName[3] == 'R') ) { return true; }
			if ( sLen > 4 && _sName[0] == '?' ) {
				for ( size_t I = 1; I + 2 < sLen; ++I ) {
					if ( _sName[I] == '@' && _sName[I+1] == '@' && (_sName[I+2] == '3' || _sName[I+2] == '2') ) { return true; }
				}
			}
			return false;
		}

	}	// namespace

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeExportsPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_vInfo.clear();
		m_sSelEntry = SIZE_MAX;
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptTable && !CreateChildren() ) { return false; }
			const CPeObject & poPe = (*m_ppoPeObject);
			const auto & vEntries = poPe.ExportEntries();
			const auto & vNames = poPe.ExportNames();
			size_t sPopulated = 0, sOrdinalOnly = 0, sForwarded = 0;
			m_vInfo.resize( vEntries.size() );
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & aEntry = vEntries[I];
				MX_ENTRY_INFO & eiInfo = m_vInfo[I];
				bool bDataHint = false;
				for ( auto aName : aEntry.vNames ) {
					if ( aName >= vNames.size() ) { continue; }
					const std::string & sName = vNames[aName].sName;
					eiInfo.vRawNames.push_back( CPeFormat::Wide( sName ) );
					std::string sDemangled;
					if ( CDemangler::IsMangled( sName ) && CDemangler::Demangle( sName, sDemangled ) ) { eiInfo.vDemangled.push_back( CPeFormat::Wide( sDemangled ) ); }
					else { eiInfo.vDemangled.push_back( CSecureWString() ); }
					if ( NameIsData( sName ) ) { bDataHint = true; }
				}
				const uint32_t ui32Sect = aEntry.ui32Rva ? poPe.SectionByRva( aEntry.ui32Rva ) : CPeObject::MX_ERROR;
				if ( ui32Sect != CPeObject::MX_ERROR ) { eiInfo.swsSection = CPeFormat::Wide( poPe.SectionName( ui32Sect ) ); }
				if ( !aEntry.ui32Rva ) { eiInfo.ui32Kind = MX_K_UNUSED; }
				else if ( aEntry.bForwarder ) { eiInfo.ui32Kind = MX_K_FORWARDED; }
				else if ( ui32Sect == CPeObject::MX_ERROR || ui32Sect >= poPe.Sections().size() ) { eiInfo.ui32Kind = MX_K_UNCLASSIFIED; }
				else {
					const uint32_t ui32Chars = poPe.Sections()[ui32Sect].Characteristics;
					const bool bExec = (ui32Chars & (MX_IMAGE_SCN_CNT_CODE | MX_IMAGE_SCN_MEM_EXECUTE)) != 0;
					const bool bWrite = (ui32Chars & MX_IMAGE_SCN_MEM_WRITE) != 0;
					if ( bDataHint ) { eiInfo.ui32Kind = MX_K_DATA; }
					else if ( bExec && bWrite ) { eiInfo.ui32Kind = MX_K_UNCLASSIFIED; }
					else if ( bExec ) { eiInfo.ui32Kind = MX_K_CODE; }
					else if ( ui32Chars & (MX_IMAGE_SCN_CNT_INITIALIZED_DATA | MX_IMAGE_SCN_CNT_UNINITIALIZED_DATA | MX_IMAGE_SCN_MEM_READ) ) { eiInfo.ui32Kind = MX_K_DATA; }
					else { eiInfo.ui32Kind = MX_K_UNCLASSIFIED; }
				}
				eiInfo.swsResolution = _DEC_WS_AB03498A_Not_checked;
				if ( aEntry.ui32Rva ) {
					++sPopulated;
					if ( aEntry.vNames.empty() ) { ++sOrdinalOnly; }
					if ( aEntry.bForwarder ) { ++sForwarded; }
				}
			}
			m_swsSubtitle = CPeFormat::Dec( vEntries.size() ) + (vEntries.size() == 1 ? _DEC_WS_3C6DBED7__EAT_slot : _DEC_WS_0385E5C2__EAT_slots);
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sPopulated ) + (sPopulated == 1 ? _DEC_WS_A19F51D5__export : _DEC_WS_ED167601__exports);
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( vNames.size() ) + (vNames.size() == 1 ? _DEC_WS_78847903__name : _DEC_WS_827F1AC8__names);
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sOrdinalOnly ) + _DEC_WS_0714BBC9__ordinal_only;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sForwarded ) + _DEC_WS_9F5AB251__forwarded;

			if ( vEntries.size() ) { m_sSelEntry = 0; }
			Rebuild();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Selects an entry, clearing the filters if they hide it.
	 *
	 * \param _sEntry The EAT index of the entry.
	 **/
	void CPeExportsPage::SelectEntry( size_t _sEntry ) {
		if ( _sEntry >= m_vInfo.size() ) { return; }
		try {
			m_sSelEntry = _sEntry;
			if ( !Shown( _sEntry ) ) {
				m_ui32TypeFilter = MX_TF_ALL;
				m_ui32NameFilter = MX_NF_ALL;
				m_swsFilter.clear();
				if ( m_pwType ) { ::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, 0, 0 ); }
				if ( m_pwNames ) { ::SendMessageW( m_pwNames->Wnd(), CB_SETCURSEL, 0, 0 ); }
				if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
				m_sSelEntry = _sEntry;
			}
			Rebuild();
			Layout();
		}
		catch ( ... ) {}
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Records the result of resolving the forwarder of an entry (shown in the inspector).
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \param _swsText The result.
	 **/
	void CPeExportsPage::SetResolution( size_t _sEntry, const CSecureWString &_swsText ) {
		if ( _sEntry >= m_vInfo.size() ) { return; }
		m_vInfo[_sEntry].swsResolution = _swsText;
		if ( _sEntry == m_sSelEntry ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		}
	}

	/**
	 * Gets the kind of an entry.
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \return Returns the kind (MX_KIND).
	 **/
	uint32_t CPeExportsPage::Kind( size_t _sEntry ) const {
		return _sEntry < m_vInfo.size() ? m_vInfo[_sEntry].ui32Kind : uint32_t( MX_K_UNUSED );
	}

	/**
	 * Gets the bytes Open in Hex selects for an entry (the first byte of the target, or the forwarder string).
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \param _ui64Offset Receives the file offset.
	 * \param _ui64Size Receives the number of bytes.
	 * \return Returns true if the target is backed by file data.
	 **/
	bool CPeExportsPage::HexTarget( size_t _sEntry, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const {
		if ( !m_ppoPeObject || _sEntry >= m_ppoPeObject->ExportEntries().size() ) { return false; }
		const auto & aEntry = m_ppoPeObject->ExportEntries()[_sEntry];
		if ( !aEntry.ui32Rva ) { return false; }
		if ( !m_ppoPeObject->RvaToFileOffset( aEntry.ui32Rva, _ui64Offset ) ) { return false; }
		_ui64Size = aEntry.bForwarder ? uint64_t( aEntry.sForwarder.size() ) + 1 : 1;
		return true;
	}

	/**
	 * Gets the text for the status bar (the ordinal, kind, and target address of the selected entry).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeExportsPage::StatusText() const {
		if ( !m_ppoPeObject || m_sSelEntry >= m_ppoPeObject->ExportEntries().size() ) { return CSecureWString(); }
		const auto & aEntry = m_ppoPeObject->ExportEntries()[m_sSelEntry];
		CSecureWString swsText = _DEC_WS_89E5B31E_Ordinal_ + CPeFormat::Dec( Ordinal( m_sSelEntry ) );
		swsText += CPeFormat::Dot();
		swsText += KindName( Kind( m_sSelEntry ) );
		swsText += CPeFormat::Dot();
		swsText += aEntry.ui32Rva ? AddressText( aEntry.ui32Rva ) : CPeFormat::Dash();
		return swsText;
	}

	/**
	 * Builds the page as text (the summary, the entries shown, and the inspector).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeExportsPage::ToText() const {
		CSecureWString swsText = _DEC_WS_23932DDC_Exports;
		AppendCrLf( swsText );
		swsText += m_swsSubtitle;
		AppendCrLf( swsText );
		AppendCrLf( swsText );
		if ( m_ptTable ) { swsText += m_ptTable->ToText(); }
		if ( m_sSelEntry < m_vInfo.size() && m_ppgProperties ) {
			AppendCrLf( swsText );
			swsText += _DEC_WS_E1A9F3F8_Selected_export___ + CPeFormat::Dec( Ordinal( m_sSelEntry ) ) + CPeFormat::Dot() + ShownName( m_sSelEntry );
			AppendCrLf( swsText );
			swsText += m_ppgProperties->ToText();
		}
		return swsText;
	}

	/**
	 * Gets the name of a kind.
	 *
	 * \param _ui32Kind The kind (MX_KIND).
	 * \return Returns the name.
	 **/
	CSecureWString CPeExportsPage::KindName( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_K_CODE : { return _DEC_WS_D7279FA6_Code; }
			case MX_K_DATA : { return _DEC_WS_0DC15C5D_Data; }
			case MX_K_FORWARDED : { return _DEC_WS_57754FFA_Forwarded; }
			case MX_K_UNCLASSIFIED : { return _DEC_WS_8E63F99D_Unclassified; }
			default : { return _DEC_WS_93804DCF_Unused; }
		}
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeExportsPage::CreateChildren() {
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
		auto fAddItem = []( CWidget * _pwCombo, const CSecureWString &_swsText ) {
			::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_swsText.c_str()) );
		};

		m_pwType = fNative( LSW_LT_COMBOBOX, MX_CI_TYPE, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwType ) { return false; }
		fAddItem( m_pwType, _DEC_WS_0355373D_All );
		fAddItem( m_pwType, _DEC_WS_D7279FA6_Code );
		fAddItem( m_pwType, _DEC_WS_0DC15C5D_Data );
		fAddItem( m_pwType, _DEC_WS_57754FFA_Forwarded );
		fAddItem( m_pwType, _DEC_WS_8E63F99D_Unclassified );
		fAddItem( m_pwType, _DEC_WS_E93692C1_Unused_EAT_Slots );
		::SendMessageW( m_pwType->Wnd(), CB_SETCURSEL, m_ui32TypeFilter, 0 );

		m_pwNames = fNative( LSW_LT_COMBOBOX, MX_CI_NAMES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwNames ) { return false; }
		fAddItem( m_pwNames, _DEC_WS_0355373D_All );
		fAddItem( m_pwNames, _DEC_WS_B021E383_Named );
		fAddItem( m_pwNames, _DEC_WS_D8FAAB29_Ordinal_only );
		::SendMessageW( m_pwNames->Wnd(), CB_SETCURSEL, m_ui32NameFilter, 0 );

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_4EE7F53A_Filter_exports___;
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		m_pwDemangle = fNative( LSW_LT_CHECK, MX_CI_DEMANGLE, BS_AUTOCHECKBOX, 0 );
		if ( !m_pwDemangle ) { return false; }
		::SetWindowTextW( m_pwDemangle->Wnd(), _DEC_WS_AB8405CD_Demangle_C__.c_str() );
		::SendMessageW( m_pwDemangle->Wnd(), BM_SETCHECK, m_bDemangle ? BST_CHECKED : BST_UNCHECKED, 0 );

		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwAddresses ) { return false; }
		fAddItem( m_pwAddresses, _DEC_WS_7D43A818_RVA );
		fAddItem( m_pwAddresses, _DEC_WS_6CA0D601_Preferred_VA );
		fAddItem( m_pwAddresses, _DEC_WS_7A0DC64C_File_Offset );
		::SendMessageW( m_pwAddresses->Wnd(), CB_SETCURSEL, m_ui32AddressMode, 0 );

		m_ptTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptTable ) { return false; }
		m_ptTable->SetEmptyText( _DEC_WS_989B9163_No_exports_match_ );
		m_ptTable->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptTable->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( m_fOnAction ) { m_fOnAction( MX_A_STRUCTURE, size_t( _ui32Id ) ); }
		} );
		m_ptTable->SetOnSort( [this]() {
			const size_t sCol = m_ptTable->SortColumn();
			m_sSortColumn = sCol < m_vColumnMap.size() ? m_vColumnMap[sCol] : SIZE_MAX;
			m_bSortDesc = m_ptTable->SortDescending();
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_EDF0B549_Structure, _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_26FA28AE_Open_in_Disassembler };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_STRUCTURE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_9542E4FA_Export_Details, _DEC_WS_59F225A1_Export_Directory, _DEC_WS_82B792AE_Raw_Table_Data } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeExportsPage::Layout() {
		if ( !m_ptTable || !m_pwFilter || !m_ppgProperties || !m_ptsTabs || !m_pwType || !m_pwNames || !m_pwAddresses || !m_pwDemangle ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 14 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		int iTypeLabelW = 0, iNamesLabelW = 0, iAddrLabelW = 0, iCheckW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iTypeLabelW = TextWidth( hDc, _DEC_WS_2CECF817_Type.c_str(), MX_F_NORMAL );
				iNamesLabelW = TextWidth( hDc, _DEC_WS_33F26644_Names.c_str(), MX_F_NORMAL );
				iAddrLabelW = TextWidth( hDc, _DEC_WS_ED3BF7B5_Addresses.c_str(), MX_F_NORMAL );
				iCheckW = TextWidth( hDc, _DEC_WS_AB8405CD_Demangle_C__.c_str(), MX_F_NORMAL ) + Scale( 26 );
				::ReleaseDC( Wnd(), hDc );
			}
		}

		m_iToolbarH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iDrop = Scale( 200 );
		const int iTypeW = Scale( 136 ), iNamesW = Scale( 116 ), iAddrW = Scale( 124 );
		const int iRowGap = Scale( 8 );
		const int iInner = iWidth - iPad * 2;
		const int iFixed = iTypeLabelW + Scale( 8 ) + iTypeW + Scale( 14 ) + iNamesLabelW + Scale( 8 ) + iNamesW + Scale( 14 ) +
			Scale( 14 ) + iCheckW + Scale( 18 ) + iAddrLabelW + Scale( 8 ) + iAddrW;
		const bool bTwoRows = iFixed + Scale( 180 ) > iInner;
		const int iRow1 = iY + iPad;
		{
			int iX = iMargin + iPad;
			m_ptLabels[0] = { iX, iRow1 };
			iX += iTypeLabelW + Scale( 8 );
			fPlace( m_pwType, iX, iRow1, iTypeW, iDrop );
			iX += iTypeW + Scale( 14 );
			m_ptLabels[1] = { iX, iRow1 };
			iX += iNamesLabelW + Scale( 8 );
			fPlace( m_pwNames, iX, iRow1, iNamesW, iDrop );
			iX += iNamesW + Scale( 14 );
			int iRight = iMargin + iWidth - iPad;
			if ( !bTwoRows ) {
				fPlace( m_pwAddresses, iRight - iAddrW, iRow1, iAddrW, iDrop );
				iRight -= iAddrW + Scale( 8 );
				m_ptLabels[2] = { iRight - iAddrLabelW, iRow1 };
				iRight = m_ptLabels[2].x - Scale( 18 );
			}
			fPlace( m_pwDemangle, iRight - iCheckW, iRow1, iCheckW, m_iToolbarH );
			iRight -= iCheckW + Scale( 14 );
			fPlace( m_pwFilter, iX, iRow1, std::max( iRight - iX, Scale( 80 ) ), m_iToolbarH );
			if ( bTwoRows ) {
				const int iRow2 = iRow1 + m_iToolbarH + iRowGap;
				m_ptLabels[2] = { iMargin + iPad, iRow2 };
				fPlace( m_pwAddresses, iMargin + iPad + iAddrLabelW + Scale( 8 ), iRow2, iAddrW, iDrop );
			}
		}
		const int iToolbarBottom = iRow1 + m_iToolbarH + (bTwoRows ? m_iToolbarH + iRowGap : 0) + iPad;
		m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iToolbarBottom );
		iY = m_rToolbarCard.bottom + iGap;

		const size_t sRows = std::clamp<size_t>( m_vInfo.size(), 4, 16 );
		const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
		const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
		const int iTableH = CPeTable::HeightForRows( sRows );
		m_iTableHeadY = iY;
		fPlace( m_ptTable, iMargin + 1, iY + iHeadH, iWidth - 2, iTableH );
		m_iTableFootY = iY + iHeadH + iTableH;
		m_rTableCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iTableFootY + iFootH );
		iY = m_rTableCard.bottom + iGap;

		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		m_iInspectorHeadY = iY + iPad;
		const int iButtonsY = m_iInspectorHeadY + FontHeight( MX_F_NORMAL ) + Scale( 10 );
		{
			int iX = iMargin + iPad;
			for ( auto aButton : m_pwButtons ) {
				const int iW = ButtonWidth( aButton );
				fPlace( aButton, iX, iButtonsY, iW, iButtonH );
				iX += iW + Scale( 8 );
			}
		}
		const int iTabsTop = iButtonsY + iButtonH + Scale( 12 );
		fPlace( m_ptsTabs, iMargin + iPad, iTabsTop, iInner, CPeTabStrip::PreferredHeight() );
		const int iPropsTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
		const int iPropsH = std::max( m_ppgProperties->PreferredHeight( iInner ), Scale( 24 ) );
		fPlace( m_ppgProperties, iMargin + iPad, iPropsTop, iInner, iPropsH );
		m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iPropsTop + iPropsH + iPad );
		iY = m_rInspectorCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the table from the current filters.
	 **/
	void CPeExportsPage::Rebuild() {
		if ( !m_ppoPeObject || !m_ptTable ) { return; }
		const auto & vEntries = m_ppoPeObject->ExportEntries();
		std::vector<size_t> vMap = { MX_EC_ORDINAL, MX_EC_NAME, MX_EC_TARGET };
		if ( m_ui32AddressMode != MX_AM_FILE_OFFSET ) { vMap.push_back( MX_EC_OFFSET ); }
		vMap.push_back( MX_EC_SECTION );
		vMap.push_back( MX_EC_KIND );
		if ( vMap != m_vColumnMap ) {
			const int iAddrW = (m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject->Is64()) ? 150 : 104;
			std::vector<CPeTable::MX_COLUMN> vColumns;
			for ( auto aCol : vMap ) {
				CPeTable::MX_COLUMN cColumn;
				switch ( aCol ) {
					case MX_EC_ORDINAL : {
						cColumn.swsTitle = _DEC_WS_39F28E9F_Ordinal;
						cColumn.iWidth = 64;
						break;
					}
					case MX_EC_NAME : {
						cColumn.swsTitle = _DEC_WS_F16EE529_Exported_Name;
						cColumn.iWidth = 200;
						cColumn.bStretch = true;
						cColumn.bTextSort = true;
						break;
					}
					case MX_EC_TARGET : {
						cColumn.swsTitle = m_ui32AddressMode == MX_AM_PREFERRED_VA ? _DEC_WS_DB0858D3_Target_VA : (m_ui32AddressMode == MX_AM_FILE_OFFSET ? _DEC_WS_FEF2C361_Target_Offset : _DEC_WS_CE5239F7_Target_RVA);
						cColumn.iWidth = iAddrW;
						cColumn.bMono = true;
						break;
					}
					case MX_EC_OFFSET : {
						cColumn.swsTitle = _DEC_WS_7A0DC64C_File_Offset;
						cColumn.iWidth = 104;
						cColumn.bMono = true;
						break;
					}
					case MX_EC_SECTION : {
						cColumn.swsTitle = _DEC_WS_E2CE4373_Section;
						cColumn.iWidth = 72;
						cColumn.bTextSort = true;
						break;
					}
					default : {
						cColumn.swsTitle = _DEC_WS_9BF613E7_Kind;
						cColumn.iWidth = 116;
					}
				}
				vColumns.push_back( cColumn );
			}
			m_ptTable->SetColumns( vColumns );
			m_vColumnMap = vMap;
		}

		const COLORREF crOrdinal = RGB( 0xC0, 0x5A, 0x0C );
		const COLORREF crSubtle = Colors().crSubtle;
		std::vector<CPeTable::MX_ROW> vRows;
		m_sShown = m_sShownPopulated = m_sShownNamed = m_sShownOrdinal = m_sShownForwarded = 0;
		bool bSelShown = false;
		for ( size_t I = 0; I < vEntries.size() && I < m_vInfo.size(); ++I ) {
			if ( !Shown( I ) ) { continue; }
			const auto & aEntry = vEntries[I];
			const MX_ENTRY_INFO & eiInfo = m_vInfo[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			for ( auto aCol : m_vColumnMap ) {
				COLORREF crCell = CLR_INVALID;
				uint64_t ui64Key = 0;
				CSecureWString swsNote;
				wchar_t wcIcon = 0;
				switch ( aCol ) {
					case MX_EC_ORDINAL : {
						rRow.vCells.push_back( CPeFormat::Dec( Ordinal( I ) ) );
						ui64Key = I;
						break;
					}
					case MX_EC_NAME : {
						rRow.vCells.push_back( ShownName( I ) );
						if ( !aEntry.ui32Rva ) { crCell = crSubtle; }
						else if ( aEntry.vNames.empty() ) { crCell = crOrdinal; }
						if ( eiInfo.vRawNames.size() > 1 ) {
							swsNote = _DEC_WS_7EBE16CD__ + CPeFormat::Dec( eiInfo.vRawNames.size() - 1 ) + (eiInfo.vRawNames.size() == 2 ? _DEC_WS_9120381C__alias : _DEC_WS_5E2AD978__aliases);
						}
						if ( aEntry.bForwarder ) {
							if ( swsNote.size() ) { swsNote += CPeFormat::Dot(); }
							swsNote.push_back( wchar_t( 0x2192 ) );
							swsNote.push_back( L' ' );
							swsNote += CPeFormat::Wide( aEntry.sForwarder );
						}
						break;
					}
					case MX_EC_TARGET : {
						rRow.vCells.push_back( aEntry.ui32Rva ? AddressText( aEntry.ui32Rva ) : CPeFormat::Dash() );
						ui64Key = aEntry.ui32Rva ? aEntry.ui32Rva : UINT64_MAX;
						break;
					}
					case MX_EC_OFFSET : {
						uint64_t ui64Off = 0;
						const bool bOff = aEntry.ui32Rva && m_ppoPeObject->RvaToFileOffset( aEntry.ui32Rva, ui64Off );
						rRow.vCells.push_back( bOff ? CPeFormat::Hex( ui64Off, 8 ) : CPeFormat::Dash() );
						ui64Key = bOff ? ui64Off : UINT64_MAX;
						break;
					}
					case MX_EC_SECTION : {
						rRow.vCells.push_back( eiInfo.swsSection.size() ? eiInfo.swsSection : CPeFormat::Dash() );
						break;
					}
					default : {
						rRow.vCells.push_back( KindName( eiInfo.ui32Kind ) );
						crCell = KindColor( eiInfo.ui32Kind );
						wcIcon = KindIcon( eiInfo.ui32Kind );
						ui64Key = eiInfo.ui32Kind;
					}
				}
				rRow.vColors.push_back( crCell );
				rRow.vSortKeys.push_back( ui64Key );
				rRow.vNotes.push_back( swsNote );
				rRow.vIcons.push_back( wcIcon );
			}
			vRows.push_back( std::move( rRow ) );
			++m_sShown;
			if ( aEntry.ui32Rva ) {
				++m_sShownPopulated;
				if ( aEntry.vNames.size() ) { ++m_sShownNamed; }
				else { ++m_sShownOrdinal; }
				if ( aEntry.bForwarder ) { ++m_sShownForwarded; }
			}
			if ( I == m_sSelEntry ) { bSelShown = true; }
		}
		size_t sSortPhys = SIZE_MAX;
		for ( size_t I = 0; I < m_vColumnMap.size(); ++I ) {
			if ( m_vColumnMap[I] == m_sSortColumn ) { sSortPhys = I; }
		}
		m_ptTable->SetSort( sSortPhys, m_bSortDesc );
		m_ptTable->SetRows( vRows );
		if ( !bSelShown ) { m_sSelEntry = vRows.size() ? size_t( vRows[0].ui32Id ) : SIZE_MAX; }
		if ( m_sSelEntry != SIZE_MAX ) { m_ptTable->SetSelectedId( uint32_t( m_sSelEntry ), false ); }
		UpdateInspector();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the inspector for the selected entry and updates the buttons.
	 **/
	void CPeExportsPage::UpdateInspector() {
		if ( !m_ppgProperties || !m_ptsTabs ) { return; }
		const bool bSel = m_ppoPeObject && m_sSelEntry < m_ppoPeObject->ExportEntries().size() && m_sSelEntry < m_vInfo.size();
		const bool bForwarded = bSel && m_ppoPeObject->ExportEntries()[m_sSelEntry].bForwarder;
		uint64_t ui64HexOff = 0, ui64HexSize = 0;
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), bSel ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), (bSel && HexTarget( m_sSelEntry, ui64HexOff, ui64HexSize )) ? TRUE : FALSE ); }
		if ( m_pwButtons[2] ) {
			const CSecureWString swsThird = bForwarded ? _DEC_WS_ADFCD676_Resolve_Forwarder : _DEC_WS_26FA28AE_Open_in_Disassembler;
			if ( m_pwButtons[2]->GetTextW() != std::wstring( swsThird.c_str() ) ) { ::SetWindowTextW( m_pwButtons[2]->Wnd(), swsThird.c_str() ); }
			const bool bCode = bSel && !bForwarded && Kind( m_sSelEntry ) == MX_K_CODE && ui64HexSize &&
				CPeDisassemblyPage::ArchitectureOf( m_ppoPeObject->CoffHeader().Machine ) != MX_DA_UNKNOWN;
			::EnableWindow( m_pwButtons[2]->Wnd(), (bForwarded || bCode) ? TRUE : FALSE );
		}
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( !bSel ) {
			m_ppgProperties->SetGroups( vGroups );
			return;
		}
		const CPeObject & poPe = (*m_ppoPeObject);
		const auto & aEntry = poPe.ExportEntries()[m_sSelEntry];
		const MX_ENTRY_INFO & eiInfo = m_vInfo[m_sSelEntry];
		const MX_IMAGE_EXPORT_DIRECTORY * piedDir = poPe.ExportDescriptor();
		const uint64_t ui64EatRva = EatEntryRva( m_sSelEntry );
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue;
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fLe = []( uint64_t _ui64Value, size_t _sBytes, uint8_t * _pui8Out ) {
			for ( size_t I = 0; I < _sBytes; ++I ) { _pui8Out[I] = uint8_t( _ui64Value >> (I * 8) ); }
		};
		auto fTableSize = []( uint64_t _ui64Count, uint32_t _ui32Entry ) {
			return CPeFormat::Dec( _ui64Count ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( _ui32Entry ) + _DEC_WS_968AF784____ + CPeFormat::Dec( _ui64Count * _ui32Entry ) + _DEC_WS_C1D51046__bytes;
		};

		switch ( m_ptsTabs->Selected() ) {
			case MX_IT_DIRECTORY : {
				CPePropertyGrid::MX_GROUP gDir;
				gDir.swsTitle = _DEC_WS_59F225A1_Export_Directory;
				const uint64_t ui64DirRva = poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
				fProp( gDir, _DEC_WS_FA331F5D_Directory_Address, AddressText( ui64DirRva ), true );
				fProp( gDir, _DEC_WS_97C38D70_Directory_Size, CPeFormat::SizeText( poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].Size ), false );
				if ( piedDir ) {
					fProp( gDir, _DEC_WS_F8F28FC8_Characteristics, CPeFormat::Hex( piedDir->Characteristics, 8 ), true );
					fProp( gDir, _DEC_WS_52BE8619_TimeDateStamp, CPeFormat::Hex( piedDir->TimeDateStamp, 8 ) + (piedDir->TimeDateStamp ? (_DEC_WS_E1E89EA7___ + CPeFormat::DateText( piedDir->TimeDateStamp ) + _DEC_WS_90B077E1__) : CSecureWString()), false );
					fProp( gDir, _DEC_WS_70A1EA5F_Version, CPeFormat::Version2( piedDir->MajorVersion, piedDir->MinorVersion ), false );
					fProp( gDir, _DEC_WS_FE11D138_Name, AddressText( piedDir->Name ) + _DEC_WS_E1E89EA7___ + CPeFormat::Wide( poPe.ExportModuleName() ) + _DEC_WS_90B077E1__, false );
					fProp( gDir, _DEC_WS_6086515F_Base, CPeFormat::Dec( piedDir->Base ), false );
					fProp( gDir, _DEC_WS_C6812A82_NumberOfFunctions, CPeFormat::Dec( piedDir->NumberOfFunctions ), false );
					fProp( gDir, _DEC_WS_DB1B0887_NumberOfNames, CPeFormat::Dec( piedDir->NumberOfNames ), false );
					fProp( gDir, _DEC_WS_930A5325_AddressOfFunctions, CPeFormat::Hex( piedDir->AddressOfFunctions, 8 ), true );
					fProp( gDir, _DEC_WS_0B5CBD14_AddressOfNames, CPeFormat::Hex( piedDir->AddressOfNames, 8 ), true );
					fProp( gDir, _DEC_WS_BE313889_AddressOfNameOrdinals, CPeFormat::Hex( piedDir->AddressOfNameOrdinals, 8 ), true );
				}
				vGroups.push_back( gDir );

				CPePropertyGrid::MX_GROUP gMap;
				gMap.swsTitle = _DEC_WS_42669CD0_Table_Mapping;
				if ( piedDir ) {
					size_t sUnused = 0;
					for ( auto & aE : poPe.ExportEntries() ) {
						if ( !aE.ui32Rva ) { ++sUnused; }
					}
					fProp( gMap, _DEC_WS_22A593A9_Exporting_Module, CPeFormat::Wide( poPe.ExportModuleName() ), false );
					fProp( gMap, _DEC_WS_437693C8_Export_Address_Table, AddressText( piedDir->AddressOfFunctions ), true );
					fProp( gMap, _DEC_WS_0119DFD9___Size, fTableSize( piedDir->NumberOfFunctions, 4 ), false );
					fProp( gMap, _DEC_WS_B3008A9C_Name_Pointer_Table, AddressText( piedDir->AddressOfNames ), true );
					fProp( gMap, _DEC_WS_0119DFD9___Size, fTableSize( piedDir->NumberOfNames, 4 ), false );
					fProp( gMap, _DEC_WS_A297599C_Ordinal_Table, AddressText( piedDir->AddressOfNameOrdinals ), true );
					fProp( gMap, _DEC_WS_0119DFD9___Size, fTableSize( piedDir->NumberOfNames, 2 ), false );
					fProp( gMap, _DEC_WS_E93692C1_Unused_EAT_Slots, CPeFormat::Dec( sUnused ), false );
					fProp( gMap, _DEC_WS_8BEB4E68_Indexing, _DEC_WS_D1619B91_Name_pointer__i__and_ordinal__i__share_an_index__ordinal__i__holds_an_EAT_index, false );
					fProp( gMap, _DEC_WS_DA382AC9_Public_Ordinal, _DEC_WS_C0A7DED8_Base__ + CPeFormat::Dec( piedDir->Base ) + _DEC_WS_1E60D26F_____EAT_index__ + CPeFormat::Dec( m_sSelEntry ) + _DEC_WS_95B5113E_____ +
						CPeFormat::Dec( Ordinal( m_sSelEntry ) ), false );
				}
				vGroups.push_back( gMap );
				break;
			}
			case MX_IT_RAW : {
				CPePropertyGrid::MX_GROUP gEat;
				gEat.swsTitle = _DEC_WS_CD39EC3C_Export_Address_Table_Entry;
				uint8_t ui8Bytes[8];
				fLe( aEntry.ui32Rva, 4, ui8Bytes );
				fProp( gEat, _DEC_WS_7A0DC64C_File_Offset, FileOffsetText( ui64EatRva ), true );
				fProp( gEat, _DEC_WS_3EF5AD3F_Raw_Bytes, BytesText( ui8Bytes, 4, 4 ), true );
				fProp( gEat, _DEC_WS_3FBFE265_Decoded_RVA, CPeFormat::Hex( aEntry.ui32Rva, 8 ), true );
				fProp( gEat, _DEC_WS_C09DE71F_EAT_Index, CPeFormat::Dec( m_sSelEntry ), false );
				fProp( gEat, _DEC_WS_DA382AC9_Public_Ordinal, CPeFormat::Dec( Ordinal( m_sSelEntry ) ), false );
				fProp( gEat, _DEC_WS_C70F8789_Entry_Size, _DEC_WS_D9BBCCD0_4_bytes__PE32_and_PE32__, false );
				vGroups.push_back( gEat );

				if ( aEntry.bForwarder ) {
					CPePropertyGrid::MX_GROUP gFwd;
					gFwd.swsTitle = _DEC_WS_993D4DF8_Forwarder_String;
					std::vector<uint8_t> vStr( aEntry.sForwarder.begin(), aEntry.sForwarder.end() );
					vStr.push_back( 0 );
					fProp( gFwd, _DEC_WS_7A0DC64C_File_Offset, FileOffsetText( aEntry.ui32Rva ), true );
					fProp( gFwd, _DEC_WS_3EF5AD3F_Raw_Bytes, BytesText( vStr.data(), vStr.size(), 48 ), true );
					fProp( gFwd, _DEC_WS_9912B79F_String, CPeFormat::Wide( aEntry.sForwarder ), false );
					fProp( gFwd, _DEC_WS_C460914B_Terminator, _DEC_WS_76F9A4E4_1_byte__0x00__at_ + FileOffsetText( uint64_t( aEntry.ui32Rva ) + aEntry.sForwarder.size() ), false );
					vGroups.push_back( gFwd );
				}

				if ( aEntry.vNames.empty() ) {
					CPePropertyGrid::MX_GROUP gNone;
					gNone.swsTitle = _DEC_WS_192FBB4F_Name_Tables;
					fProp( gNone, _DEC_WS_7CAC602A_Status, aEntry.ui32Rva ? _DEC_WS_A3802756_Ordinal_only__no_name_pointer_or_ordinal_table_entry_refers_to_this_EAT_entry :
						_DEC_WS_FEFC5CC9_Unused_slot__no_name_pointer_or_ordinal_table_entry_refers_to_this_EAT_entry, false );
					vGroups.push_back( gNone );
				}
				for ( size_t I = 0; I < aEntry.vNames.size() && I < 8 && piedDir; ++I ) {
					if ( aEntry.vNames[I] >= poPe.ExportNames().size() ) { continue; }
					const auto & aName = poPe.ExportNames()[aEntry.vNames[I]];
					CPePropertyGrid::MX_GROUP gName;
					gName.swsTitle = _DEC_WS_8022BE9A_Name_Pointer_and_Ordinal_Entries__ + CPeFormat::Dec( aName.ui32NameIndex ) + _DEC_WS_C7D8C2C4__;
					const uint64_t ui64PtrRva = uint64_t( piedDir->AddressOfNames ) + uint64_t( aName.ui32NameIndex ) * 4;
					const uint64_t ui64OrdRva = uint64_t( piedDir->AddressOfNameOrdinals ) + uint64_t( aName.ui32NameIndex ) * 2;
					fLe( aName.ui32NameRva, 4, ui8Bytes );
					fProp( gName, _DEC_WS_73699C9A_Name_Table_Index, CPeFormat::Dec( aName.ui32NameIndex ), false );
					fProp( gName, _DEC_WS_C92BE196_Pointer_File_Offset, FileOffsetText( ui64PtrRva ), true );
					fProp( gName, _DEC_WS_47EA7D11_Pointer_Bytes, BytesText( ui8Bytes, 4, 4 ) + _DEC_WS_E634FEC8______ + CPeFormat::Hex( aName.ui32NameRva, 8 ), true );
					fProp( gName, _DEC_WS_FE11D138_Name, CPeFormat::Wide( aName.sName ), false );
					fLe( aName.ui16EatIndex, 2, ui8Bytes );
					fProp( gName, _DEC_WS_DF9943EE_Ordinal_File_Offset, FileOffsetText( ui64OrdRva ), true );
					fProp( gName, _DEC_WS_E5279514_Ordinal_Bytes, BytesText( ui8Bytes, 2, 2 ) + _DEC_WS_37A3C296______EAT_index_ + CPeFormat::Dec( aName.ui16EatIndex ), true );
					vGroups.push_back( gName );
				}
				break;
			}
			default : {
				CPePropertyGrid::MX_GROUP gSym;
				gSym.swsTitle = _DEC_WS_9909EB15_Exported_Symbol;
				fProp( gSym, _DEC_WS_DA382AC9_Public_Ordinal, CPeFormat::Dec( Ordinal( m_sSelEntry ) ), false );
				fProp( gSym, _DEC_WS_C09DE71F_EAT_Index, CPeFormat::Dec( m_sSelEntry ), false );
				fProp( gSym, _DEC_WS_4059DDC5_Export_Kind, KindName( eiInfo.ui32Kind ), false );
				CSecureWString swsStatus;
				if ( !aEntry.ui32Rva ) { swsStatus = _DEC_WS_93804DCF_Unused; }
				else if ( eiInfo.vRawNames.empty() ) { swsStatus = _DEC_WS_D8FAAB29_Ordinal_only; }
				else if ( eiInfo.vRawNames.size() == 1 ) { swsStatus = _DEC_WS_B021E383_Named; }
				else { swsStatus = _DEC_WS_CE4CD035_Multiple_names__ + CPeFormat::Dec( eiInfo.vRawNames.size() ) + _DEC_WS_90B077E1__; }
				fProp( gSym, _DEC_WS_E668DC72_Name_Status, swsStatus, false );
				fProp( gSym, _DEC_WS_3C9886E5_Original_Name, eiInfo.vRawNames.size() ? eiInfo.vRawNames[0] : CPeFormat::Dash(), false );
				fProp( gSym, _DEC_WS_99C22E0A_Demangled_Name, (eiInfo.vDemangled.size() && eiInfo.vDemangled[0].size()) ? eiInfo.vDemangled[0] : CPeFormat::Dash(), false );
				CSecureWString swsOthers;
				for ( size_t I = 1; I < eiInfo.vRawNames.size(); ++I ) {
					if ( I > 1 ) { swsOthers += _DEC_WS_43865999___; }
					swsOthers += eiInfo.vRawNames[I];
				}
				fProp( gSym, _DEC_WS_27AEA129_Other_Names, swsOthers.size() ? swsOthers : CPeFormat::Dash(), false );
				if ( aEntry.bForwarder ) {
					const size_t sDot = aEntry.sForwarder.rfind( '.' );
					fProp( gSym, _DEC_WS_B173E1D5_Forwarded_Module, sDot != std::string::npos ? CPeFormat::Wide( aEntry.sForwarder.substr( 0, sDot ) ) : CPeFormat::Dash(), false );
					fProp( gSym, _DEC_WS_519FF104_Forwarded_Symbol, sDot != std::string::npos ? CPeFormat::Wide( aEntry.sForwarder.substr( sDot + 1 ) ) : CPeFormat::Wide( aEntry.sForwarder ), false );
					fProp( gSym, _DEC_WS_B28E0C5A_Resolution, eiInfo.swsResolution, false );
				}
				vGroups.push_back( gSym );

				CPePropertyGrid::MX_GROUP gAddr;
				gAddr.swsTitle = _DEC_WS_B1A8FF1B_Address_and_Mapping;
				fProp( gAddr, _DEC_WS_CE5239F7_Target_RVA, aEntry.ui32Rva ? CPeFormat::Hex( aEntry.ui32Rva, 8 ) : CPeFormat::Dash(), true );
				fProp( gAddr, _DEC_WS_6CA0D601_Preferred_VA, aEntry.ui32Rva ? PreferredVaText( aEntry.ui32Rva ) : CPeFormat::Dash(), true );
				fProp( gAddr, _DEC_WS_7A0DC64C_File_Offset, aEntry.ui32Rva ? FileOffsetText( aEntry.ui32Rva ) : CPeFormat::Dash(), true );
				fProp( gAddr, _DEC_WS_91B201FC_Target_Section, eiInfo.swsSection.size() ? eiInfo.swsSection : CPeFormat::Dash(), false );
				fProp( gAddr, _DEC_WS_0EFF91E6_EAT_Entry_Address, AddressText( ui64EatRva ), true );
				fProp( gAddr, _DEC_WS_32912129_EAT_File_Offset, FileOffsetText( ui64EatRva ), true );
				fProp( gAddr, _DEC_WS_993D4DF8_Forwarder_String, aEntry.bForwarder ? CPeFormat::Wide( aEntry.sForwarder ) : CPeFormat::Dash(), false );
				vGroups.push_back( gAddr );
			}
		}
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Determines whether an entry passes the Type and Names filters and the filter text.
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \return Returns true if the entry is shown.
	 **/
	bool CPeExportsPage::Shown( size_t _sEntry ) const {
		if ( !m_ppoPeObject || _sEntry >= m_ppoPeObject->ExportEntries().size() || _sEntry >= m_vInfo.size() ) { return false; }
		const auto & aEntry = m_ppoPeObject->ExportEntries()[_sEntry];
		const MX_ENTRY_INFO & eiInfo = m_vInfo[_sEntry];
		switch ( m_ui32TypeFilter ) {
			case MX_TF_CODE : { if ( eiInfo.ui32Kind != MX_K_CODE ) { return false; } break; }
			case MX_TF_DATA : { if ( eiInfo.ui32Kind != MX_K_DATA ) { return false; } break; }
			case MX_TF_FORWARDED : { if ( eiInfo.ui32Kind != MX_K_FORWARDED ) { return false; } break; }
			case MX_TF_UNCLASSIFIED : { if ( eiInfo.ui32Kind != MX_K_UNCLASSIFIED ) { return false; } break; }
			case MX_TF_UNUSED : { if ( eiInfo.ui32Kind != MX_K_UNUSED ) { return false; } break; }
			default : {}
		}
		switch ( m_ui32NameFilter ) {
			case MX_NF_NAMED : { if ( aEntry.vNames.empty() ) { return false; } break; }
			case MX_NF_ORDINAL_ONLY : { if ( !aEntry.ui32Rva || aEntry.vNames.size() ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		CSecureWString swsHay;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			swsHay += _swsText;
			swsHay.push_back( L'\n' );
		};
		for ( auto & aName : eiInfo.vRawNames ) { fAdd( aName ); }
		for ( auto & aName : eiInfo.vDemangled ) { fAdd( aName ); }
		fAdd( _DEC_WS_70659EFF__ + CPeFormat::Dec( Ordinal( _sEntry ) ) );
		fAdd( ShownName( _sEntry ) );
		if ( aEntry.ui32Rva ) {
			fAdd( AddressText( aEntry.ui32Rva ) );
			fAdd( CPeFormat::Hex( aEntry.ui32Rva, 8 ) );
			fAdd( FileOffsetText( aEntry.ui32Rva ) );
		}
		fAdd( AddressText( EatEntryRva( _sEntry ) ) );
		fAdd( CPeFormat::Hex( EatEntryRva( _sEntry ), 8 ) );
		if ( aEntry.bForwarder ) { fAdd( CPeFormat::Wide( aEntry.sForwarder ) ); }
		fAdd( eiInfo.swsSection );
		fAdd( KindName( eiInfo.ui32Kind ) );
		if ( swsHay.size() ) { ::CharLowerBuffW( swsHay.data(), DWORD( swsHay.size() ) ); }
		return swsHay.find( m_swsFilter ) != CSecureWString::npos;
	}

	/**
	 * Gets the primary name shown for an entry.
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \return Returns the first name (raw or demangled), "#n (ordinal-only)", or "(unused slot)".
	 **/
	CSecureWString CPeExportsPage::ShownName( size_t _sEntry ) const {
		if ( !m_ppoPeObject || _sEntry >= m_vInfo.size() || _sEntry >= m_ppoPeObject->ExportEntries().size() ) { return CSecureWString(); }
		const MX_ENTRY_INFO & eiInfo = m_vInfo[_sEntry];
		if ( eiInfo.vRawNames.size() ) {
			if ( m_bDemangle && eiInfo.vDemangled.size() && eiInfo.vDemangled[0].size() ) { return eiInfo.vDemangled[0]; }
			return eiInfo.vRawNames[0];
		}
		if ( !m_ppoPeObject->ExportEntries()[_sEntry].ui32Rva ) { return _DEC_WS_E4BA9D34__unused_slot_; }
		return _DEC_WS_70659EFF__ + CPeFormat::Dec( Ordinal( _sEntry ) ) + _DEC_WS_CFFB43C6___ordinal_only_;
	}

	/**
	 * Gets the public ordinal of an entry.
	 *
	 * \param _sEntry The EAT index of the entry.
	 * \return Returns the ordinal base plus the index.
	 **/
	uint64_t CPeExportsPage::Ordinal( size_t _sEntry ) const {
		const uint64_t ui64Base = (m_ppoPeObject && m_ppoPeObject->ExportDescriptor()) ? m_ppoPeObject->ExportDescriptor()->Base : 0;
		return ui64Base + _sEntry;
	}

	/**
	 * Formats an RVA in the selected address format.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text, or a dash if the address cannot be shown in the selected format.
	 **/
	CSecureWString CPeExportsPage::AddressText( uint64_t _ui64Rva ) const {
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return PreferredVaText( _ui64Rva ); }
			case MX_AM_FILE_OFFSET : { return FileOffsetText( _ui64Rva ); }
			default : { return CPeFormat::Hex( _ui64Rva, 8 ); }
		}
	}

	/**
	 * Formats an RVA as a file offset.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text, or a dash if the RVA is not backed by file data.
	 **/
	CSecureWString CPeExportsPage::FileOffsetText( uint64_t _ui64Rva ) const {
		uint64_t ui64Off;
		if ( !m_ppoPeObject || !m_ppoPeObject->RvaToFileOffset( _ui64Rva, ui64Off ) ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( ui64Off, 8 );
	}

	/**
	 * Formats an RVA as a preferred virtual address.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the text.
	 **/
	CSecureWString CPeExportsPage::PreferredVaText( uint64_t _ui64Rva ) const {
		if ( !m_ppoPeObject ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( m_ppoPeObject->ImageBase() + _ui64Rva, m_ppoPeObject->Is64() ? 16 : 8 );
	}

	/**
	 * Gets the RVA of an entry of the Export Address Table.
	 *
	 * \param _sEntry The EAT index.
	 * \return Returns the RVA of the entry itself.
	 **/
	uint64_t CPeExportsPage::EatEntryRva( size_t _sEntry ) const {
		if ( !m_ppoPeObject || !m_ppoPeObject->ExportDescriptor() ) { return 0; }
		return uint64_t( m_ppoPeObject->ExportDescriptor()->AddressOfFunctions ) + uint64_t( _sEntry ) * 4;
	}

	/**
	 * Formats bytes as space-separated hexadecimal pairs.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sLen The number of bytes.
	 * \param _sMax The most bytes to show (an ellipsis follows if there are more).
	 * \return Returns the text.
	 **/
	CSecureWString CPeExportsPage::BytesText( const uint8_t * _pui8Bytes, size_t _sLen, size_t _sMax ) {
		CSecureWString swsText;
		const wchar_t wcDigits[17] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F', 0 };
		for ( size_t I = 0; I < _sLen && I < _sMax; ++I ) {
			if ( I ) { swsText.push_back( L' ' ); }
			swsText.push_back( wcDigits[_pui8Bytes[I]>>4] );
			swsText.push_back( wcDigits[_pui8Bytes[I]&0xF] );
		}
		if ( _sLen > _sMax ) {
			swsText.push_back( L' ' );
			swsText.push_back( wchar_t( 0x2026 ) );
		}
		return swsText;
	}

	/**
	 * Gets the color of a kind.
	 *
	 * \param _ui32Kind The kind (MX_KIND).
	 * \return Returns the color.
	 **/
	COLORREF CPeExportsPage::KindColor( uint32_t _ui32Kind ) const {
		switch ( _ui32Kind ) {
			case MX_K_CODE : { return RGB( 0x3B, 0x7D, 0xDD ); }
			case MX_K_DATA : { return RGB( 0x2E, 0x8B, 0x4F ); }
			case MX_K_FORWARDED : { return RGB( 0xC0, 0x5A, 0x0C ); }
			case MX_K_UNCLASSIFIED : { return RGB( 0x8E, 0x6F, 0xD8 ); }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the icon of a kind.
	 *
	 * \param _ui32Kind The kind (MX_KIND).
	 * \return Returns the Segoe MDL2 Assets glyph.
	 **/
	wchar_t CPeExportsPage::KindIcon( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_K_CODE : { return wchar_t( 0xE943 ); }
			case MX_K_DATA : { return wchar_t( 0xE7C3 ); }
			case MX_K_FORWARDED : { return wchar_t( 0xE72A ); }
			case MX_K_UNCLASSIFIED : { return wchar_t( 0xE897 ); }
			default : { return wchar_t( 0xE738 ); }
		}
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeExportsPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeExportsPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows a given text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeExportsPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	 * Reads the filter text from the edit control.
	 **/
	void CPeExportsPage::ReadFilter() {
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
		if ( swsFilter.size() ) { ::CharLowerBuffW( swsFilter.data(), DWORD( swsFilter.size() ) ); }
		m_swsFilter = swsFilter;
	}

	/**
	 * Draws the control.
	 **/
	void CPeExportsPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_23932DDC_Exports;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		if ( m_ppoPeObject ) {
			const CSecureWString swsDir = m_ppoPeObject->HasExportDesc() ?
				(_DEC_WS_39CBF759_Directory_RVA__ + CPeFormat::Hex( m_ppoPeObject->DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress, 8 )) : _DEC_WS_1CEDFA39_No_export_directory;
			LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsDir.c_str(), rNote, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard ) {
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), cColors.crBack, cColors.crBorder, true );
		};
		fCard( m_rToolbarCard );
		fCard( m_rTableCard );
		fCard( m_rInspectorCard );

		{
			const CSecureWString swsLabels[3] = { _DEC_WS_2CECF817_Type, _DEC_WS_33F26644_Names, _DEC_WS_ED3BF7B5_Addresses };
			for ( size_t I = 0; I < 3; ++I ) {
				const int iTop = m_ptLabels[I].y - m_iScrollY;
				LSW_RECT rLabel( m_ptLabels[I].x, iTop, m_ptLabels[I].x + Scale( 120 ), iTop + m_iToolbarH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}

		if ( m_ppoPeObject ) {
			const int iHeadTop = m_iTableHeadY - m_iScrollY;
			const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
			LSW_RECT rHead( m_rTableCard.left + iPad, iHeadTop, m_rTableCard.right - iPad, iHeadTop + iHeadH );
			Text( _hDc, _DEC_WS_437693C8_Export_Address_Table.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			const CSecureWString swsSlots = CPeFormat::Dec( m_sShown ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_vInfo.size() ) + _DEC_WS_B8386658__slots;
			Text( _hDc, swsSlots.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );

			const int iFootTop = m_iTableFootY - m_iScrollY;
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			LSW_RECT rFootLine( m_rTableCard.left + 1, iFootTop, m_rTableCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rFootLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rTableCard.left + iPad, iFootTop, m_rTableCard.right - iPad, iFootTop + iFootH );
			const CSecureWString swsRight = _DEC_WS_1803292D_Ordinal_base__ + CPeFormat::Dec( Ordinal( 0 ) ) + CPeFormat::Dot() + _DEC_WS_2827A635_EAT_entry_size__4_bytes;
			const int iRightW = TextWidth( _hDc, swsRight.c_str(), MX_F_SMALL );
			Text( _hDc, swsRight.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			const CSecureWString swsLeft = CPeFormat::Dec( m_sShownPopulated ) + _DEC_WS_3CCDA638__populated + CPeFormat::Dot() + CPeFormat::Dec( m_sShownNamed ) + _DEC_WS_01AC9F0F__named +
				CPeFormat::Dot() + CPeFormat::Dec( m_sShownOrdinal ) + _DEC_WS_0714BBC9__ordinal_only + CPeFormat::Dot() + CPeFormat::Dec( m_sShownForwarded ) + _DEC_WS_9F5AB251__forwarded;
			LSW_RECT rLeft = rFoot;
			rLeft.right = std::max<LONG>( rLeft.left, rLeft.right - iRightW - Scale( 12 ) );
			Text( _hDc, swsLeft.c_str(), rLeft, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );

			const int iInspTop = m_iInspectorHeadY - m_iScrollY;
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 4 );
			const CSecureWString swsSel = _DEC_WS_69256BAB_Selected_export_;
			const int iSelW = TextWidth( _hDc, swsSel.c_str(), MX_F_NORMAL );
			LSW_RECT rSel( m_rInspectorCard.left + iPad, iInspTop, m_rInspectorCard.left + iPad + iSelW, iInspTop + iLineH );
			Text( _hDc, swsSel.c_str(), rSel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			const bool bSel = m_sSelEntry < m_vInfo.size();
			const CSecureWString swsName = bSel ? (_DEC_WS_70659EFF__ + CPeFormat::Dec( Ordinal( m_sSelEntry ) ) + CPeFormat::Dot() + ShownName( m_sSelEntry )) : _DEC_WS_DFA2AFF1_None;
			LSW_RECT rName( rSel.right + Scale( 8 ), iInspTop, m_rInspectorCard.right - iPad, iInspTop + iLineH );
			Text( _hDc, swsName.c_str(), rName, bSel ? MX_F_MONO : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeExportsPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeExportsPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						ReadFilter();
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_TYPE : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwType ) {
						const LRESULT lrSel = ::SendMessageW( m_pwType->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32TypeFilter = (lrSel >= 0 && lrSel <= LRESULT( MX_TF_UNUSED )) ? uint32_t( lrSel ) : MX_TF_ALL;
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_NAMES : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwNames ) {
						const LRESULT lrSel = ::SendMessageW( m_pwNames->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32NameFilter = (lrSel >= 0 && lrSel <= LRESULT( MX_NF_ORDINAL_ONLY )) ? uint32_t( lrSel ) : MX_NF_ALL;
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADDRESSES : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwAddresses ) {
						const LRESULT lrSel = ::SendMessageW( m_pwAddresses->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32AddressMode = (lrSel >= 0 && lrSel <= LRESULT( MX_AM_FILE_OFFSET )) ? uint32_t( lrSel ) : MX_AM_RVA;
						m_vColumnMap.clear();
						Rebuild();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_DEMANGLE : {
					if ( _wCtrlCode == BN_CLICKED && m_pwDemangle ) {
						m_bDemangle = ::SendMessageW( m_pwDemangle->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
						Rebuild();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_STRUCTURE : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) { m_fOnAction( MX_A_STRUCTURE, m_sSelEntry ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_IN_HEX : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) { m_fOnAction( MX_A_OPEN_IN_HEX, m_sSelEntry ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_THIRD : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) {
						m_fOnAction( Kind( m_sSelEntry ) == MX_K_FORWARDED ? MX_A_RESOLVE_FORWARDER : MX_A_OPEN_IN_DISASSEMBLER, m_sSelEntry );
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
	CWidget::LSW_HANDLED CPeExportsPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeExportsPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
