#include "MXPeDataDirectoriesPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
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
		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		/**
		 * Formats a range as "start-end" (the end is exclusive).
		 *
		 * \param _ui64Start The start.
		 * \param _ui64Size The size.
		 * \return Returns the text.
		 **/
		CSecureWString													RangeText( uint64_t _ui64Start, uint64_t _ui64Size ) {
			CSecureWString swsText = CPeFormat::Hex( _ui64Start, 8 );
			swsText.push_back( wchar_t( 0x2013 ) );
			swsText += CPeFormat::Hex( _ui64Start + _ui64Size, 8 );
			return swsText;
		}

		/**
		 * Formats bytes as space-separated hexadecimal pairs.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sLen The number of bytes.
		 * \return Returns the text.
		 **/
		CSecureWString													BytesText( const uint8_t * _pui8Bytes, size_t _sLen ) {
			CSecureWString swsText;
			const wchar_t wcDigits[17] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F', 0 };
			for ( size_t I = 0; I < _sLen; ++I ) {
				if ( I ) { swsText.push_back( L' ' ); }
				swsText.push_back( wcDigits[_pui8Bytes[I]>>4] );
				swsText.push_back( wcDigits[_pui8Bytes[I]&0xF] );
			}
			return swsText;
		}

	}	// namespace

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeDataDirectoriesPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		m_vInfo.clear();
		m_sSelEntry = SIZE_MAX;
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptTable && !CreateChildren() ) { return false; }
			Analyze();
			size_t sPresent = 0, sEmpty = 0, sUndeclared = 0, sIssues = 0;
			for ( auto & aInfo : m_vInfo ) {
				if ( aInfo.bPresent ) { ++sPresent; }
				if ( aInfo.ui32Status == MX_ES_NOT_DECLARED ) { ++sUndeclared; }
				else if ( !aInfo.bPresent && aInfo.ui32Status == MX_ES_EMPTY ) { ++sEmpty; }
				if ( aInfo.ui32Status == MX_ES_WARNING || aInfo.ui32Status == MX_ES_INVALID ) { ++sIssues; }
			}
			m_swsSubtitle = CPeFormat::Dec( m_ppoPeObject->NumberOfRvaAndSizes() ) + _DEC_WS_C7060F60__of_16_entries_declared;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sPresent ) + _DEC_WS_FC84CC56__present;
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sEmpty ) + _DEC_WS_188B6E4C__empty;
			if ( sUndeclared ) {
				m_swsSubtitle += CPeFormat::Dot();
				m_swsSubtitle += CPeFormat::Dec( sUndeclared ) + _DEC_WS_1A214B9E__not_declared;
			}
			m_swsSubtitle += CPeFormat::Dot();
			m_swsSubtitle += CPeFormat::Dec( sIssues ) + _DEC_WS_934CBB36__with_issues;
			for ( size_t I = 0; I < m_vInfo.size() && m_sSelEntry == SIZE_MAX; ++I ) {
				if ( m_vInfo[I].bPresent ) { m_sSelEntry = I; }
			}
			if ( m_sSelEntry == SIZE_MAX ) { m_sSelEntry = 0; }
			BuildMap();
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
	 * \param _sEntry The index of the entry.
	 **/
	void CPeDataDirectoriesPage::SelectEntry( size_t _sEntry ) {
		if ( _sEntry >= m_vInfo.size() ) { return; }
		try {
			m_sSelEntry = _sEntry;
			if ( !Shown( _sEntry ) ) {
				m_ui32ShowFilter = MX_SF_ALL;
				m_swsFilter.clear();
				if ( m_pwShow ) { ::SendMessageW( m_pwShow->Wnd(), CB_SETCURSEL, 0, 0 ); }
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
	 * Gets the bytes Open in Hex selects for an entry (the directory's file-backed data, or the 8-byte entry if it points to nothing in the file).
	 *
	 * \param _sEntry The index of the entry.
	 * \param _ui64Offset Receives the file offset.
	 * \param _ui64Size Receives the number of bytes.
	 * \return Returns true if there is something to select.
	 **/
	bool CPeDataDirectoriesPage::HexTarget( size_t _sEntry, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const {
		if ( !m_ppoPeObject || _sEntry >= m_vInfo.size() ) { return false; }
		const MX_ENTRY_INFO & eiInfo = m_vInfo[_sEntry];
		const uint64_t ui64FileSize = m_ppoPeObject->FileSize();
		if ( eiInfo.bPresent && eiInfo.ui32Size ) {
			if ( _sEntry == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
				if ( eiInfo.ui32VirtualAddress < ui64FileSize ) {
					_ui64Offset = eiInfo.ui32VirtualAddress;
					_ui64Size = std::min<uint64_t>( eiInfo.ui32Size, ui64FileSize - _ui64Offset );
					return true;
				}
			}
			else if ( _sEntry != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) {
				const uint64_t ui64Backed = BackedBytes( eiInfo.ui32VirtualAddress, eiInfo.ui32Size );
				if ( ui64Backed && m_ppoPeObject->RvaToFileOffset( eiInfo.ui32VirtualAddress, _ui64Offset ) ) {
					_ui64Size = ui64Backed;
					return true;
				}
			}
		}
		if ( !eiInfo.bDeclared ) { return false; }
		_ui64Offset = uint64_t( m_ppoPeObject->DataDirsOffset() ) + uint64_t( _sEntry ) * sizeof( MX_DATA_DIRECTORY );
		_ui64Size = sizeof( MX_DATA_DIRECTORY );
		return _ui64Offset + _ui64Size <= ui64FileSize;
	}

	/**
	 * Gets the number of entries that point to data.
	 *
	 * \return Returns the number of present entries.
	 **/
	size_t CPeDataDirectoriesPage::PresentCount() const {
		size_t sCount = 0;
		for ( auto & aInfo : m_vInfo ) {
			if ( aInfo.bPresent ) { ++sCount; }
		}
		return sCount;
	}

	/**
	 * Gets the text for the status bar (the selected entry, its address, and its status).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDataDirectoriesPage::StatusText() const {
		if ( m_sSelEntry >= m_vInfo.size() ) { return CSecureWString(); }
		CSecureWString swsText = _DEC_WS_70659EFF__ + CPeFormat::Dec( m_sSelEntry );
		swsText.push_back( L' ' );
		swsText += CPeFormat::DirectoryName( uint32_t( m_sSelEntry ) );
		if ( m_vInfo[m_sSelEntry].bPresent ) {
			swsText += CPeFormat::Dot();
			swsText += AddressText( m_sSelEntry );
		}
		swsText += CPeFormat::Dot();
		swsText += StatusName( m_vInfo[m_sSelEntry].ui32Status );
		return swsText;
	}

	/**
	 * Builds the page as text (the summary, the entries shown, and the inspector).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeDataDirectoriesPage::ToText() const {
		CSecureWString swsText = _DEC_WS_BEA255EA_Data_Directories;
		AppendCrLf( swsText );
		swsText += m_swsSubtitle;
		AppendCrLf( swsText );
		AppendCrLf( swsText );
		if ( m_ptTable ) { swsText += m_ptTable->ToText(); }
		if ( m_sSelEntry < m_vInfo.size() ) {
			AppendCrLf( swsText );
			swsText += _DEC_WS_A525B164_Selected_directory___ + CPeFormat::Dec( m_sSelEntry ) + CPeFormat::Dot() + CPeFormat::DirectoryName( uint32_t( m_sSelEntry ) );
			AppendCrLf( swsText );
			if ( m_ptsTabs && m_ptsTabs->Selected() == MX_IT_VALIDATION ) {
				if ( m_ptChecks ) { swsText += m_ptChecks->ToText(); }
			}
			else if ( m_ppgProperties ) { swsText += m_ppgProperties->ToText(); }
		}
		return swsText;
	}

	/**
	 * Determines whether another page decodes a directory.
	 *
	 * \param _ui32Dir The index of the directory.
	 * \return Returns true for the export, import, bound import, IAT, and delay-import directories.
	 **/
	bool CPeDataDirectoriesPage::HasPage( uint32_t _ui32Dir ) {
		switch ( _ui32Dir ) {
			case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : {}			MX_FALLTHROUGH
			case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : {}			MX_FALLTHROUGH
			case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : {}		MX_FALLTHROUGH
			case MX_IMAGE_DIRECTORY_ENTRY_IAT : {}				MX_FALLTHROUGH
			case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui32Status The status (MX_ENTRY_STATUS).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDataDirectoriesPage::StatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_ES_PRESENT : { return _DEC_WS_3201978B_Present; }
			case MX_ES_EMPTY : { return _DEC_WS_A90612C0_Empty; }
			case MX_ES_NOT_DECLARED : { return _DEC_WS_C5CF5B7E_Not_declared; }
			case MX_ES_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			default : { return _DEC_WS_3424431C_Invalid; }
		}
	}

	/**
	 * Gets the IMAGE_DIRECTORY_ENTRY_ constant of a directory.
	 *
	 * \param _ui32Dir The index of the directory.
	 * \param _bShort If true, the prefix is omitted.
	 * \return Returns the name.
	 **/
	CSecureWString CPeDataDirectoriesPage::ConstantName( uint32_t _ui32Dir, bool _bShort ) {
		CSecureWString swsName;
		switch ( _ui32Dir ) {
			case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : { swsName = _DEC_WS_B274D112_EXPORT; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : { swsName = _DEC_WS_6DB6099B_IMPORT; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_RESOURCE : { swsName = _DEC_WS_7AA2685A_RESOURCE; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION : { swsName = _DEC_WS_3B0B9082_EXCEPTION; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_SECURITY : { swsName = _DEC_WS_03A8498D_SECURITY; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_BASERELOC : { swsName = _DEC_WS_B15F9649_BASERELOC; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_DEBUG : { swsName = _DEC_WS_9BF18517_DEBUG; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_ARCHITECTURE : { swsName = _DEC_WS_E1AB17EA_ARCHITECTURE; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR : { swsName = _DEC_WS_51441371_GLOBALPTR; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_TLS : { swsName = _DEC_WS_3A5A5F39_TLS; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG : { swsName = _DEC_WS_FC776DBD_LOAD_CONFIG; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : { swsName = _DEC_WS_0F6E6AC1_BOUND_IMPORT; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_IAT : { swsName = _DEC_WS_056E84F4_IAT; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { swsName = _DEC_WS_E140D6AC_DELAY_IMPORT; break; }
			case MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR : { swsName = _DEC_WS_D89373C4_COM_DESCRIPTOR; break; }
			default : { return _bShort ? _DEC_WS_B4D48994_Reserved : _DEC_WS_0A70C732__reserved__index_15_; }
		}
		return _bShort ? swsName : _DEC_WS_15A1F026_IMAGE_DIRECTORY_ENTRY_ + swsName;
	}

	/**
	 * Describes what a directory holds.
	 *
	 * \param _ui32Dir The index of the directory.
	 * \return Returns the description.
	 **/
	CSecureWString CPeDataDirectoriesPage::Purpose( uint32_t _ui32Dir ) {
		switch ( _ui32Dir ) {
			case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : { return _DEC_WS_BF18E946_The_functions_and_data_this_module_exports_to_other_modules_; }
			case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : { return _DEC_WS_1F44ADB3_The_modules_and_functions_the_image_imports_when_it_is_loaded_; }
			case MX_IMAGE_DIRECTORY_ENTRY_RESOURCE : { return _DEC_WS_2C345683_The_resource_tree__icons__dialogs__strings__version_information__and_manifests_; }
			case MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION : { return _DEC_WS_9B575562_Function_tables_used_for_exception_handling_and_stack_unwinding_; }
			case MX_IMAGE_DIRECTORY_ENTRY_SECURITY : { return _DEC_WS_1247CBB7_Authenticode_signatures_and_other_certificates___The_address_is_a_file_offset__the_data_is_not_loaded_into_memory_; }
			case MX_IMAGE_DIRECTORY_ENTRY_BASERELOC : { return _DEC_WS_916CE680_Fixups_applied_when_the_image_cannot_be_loaded_at_its_preferred_base_address_; }
			case MX_IMAGE_DIRECTORY_ENTRY_DEBUG : { return _DEC_WS_4040FE3D_Debug_records_such_as_CodeView__PDB__references__POGO_data__and_reproducible_build_hashes_; }
			case MX_IMAGE_DIRECTORY_ENTRY_ARCHITECTURE : { return _DEC_WS_245CB454_Reserved__both_fields_must_be_zero_; }
			case MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR : { return _DEC_WS_4EB83721_The_value_stored_in_the_global_pointer_register_on_architectures_that_use_one___The_size_must_be_zero_; }
			case MX_IMAGE_DIRECTORY_ENTRY_TLS : { return _DEC_WS_EE9669D9_Thread_local_storage__the_template_data__the_index_location__and_the_TLS_callbacks_; }
			case MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG : { return _DEC_WS_36D1064F_Loader_settings_such_as_the_security_cookie__the_SafeSEH_and_CFG_tables__and_other_hardening_data_; }
			case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : { return _DEC_WS_65239B40_Pre_bound_import_addresses_and_the_time_stamps_of_the_DLLs_they_were_bound_to_; }
			case MX_IMAGE_DIRECTORY_ENTRY_IAT : { return _DEC_WS_3EE32614_The_import_address_table__which_the_loader_fills_with_the_addresses_of_imported_functions_; }
			case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { return _DEC_WS_C37BB8AB_Descriptors_of_DLLs_that_are_loaded_on_first_use_instead_of_at_startup_; }
			case MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR : { return _DEC_WS_E8038DBB_The_CLR_header_of_a__NET__managed__image_; }
			default : { return _DEC_WS_245CB454_Reserved__both_fields_must_be_zero_; }
		}
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeDataDirectoriesPage::CreateChildren() {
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

		m_pwShow = fNative( LSW_LT_COMBOBOX, MX_CI_SHOW, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwShow ) { return false; }
		fAddItem( m_pwShow, _DEC_WS_8B92D6FC_All_Entries );
		fAddItem( m_pwShow, _DEC_WS_3201978B_Present );
		fAddItem( m_pwShow, _DEC_WS_A90612C0_Empty );
		fAddItem( m_pwShow, _DEC_WS_1A1F9DAC_With_Issues );
		::SendMessageW( m_pwShow->Wnd(), CB_SETCURSEL, m_ui32ShowFilter, 0 );

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_E8BE7B91_Filter_directories__sections__addresses + CSecureWString( 1, wchar_t( 0x2026 ) );
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}

		m_pwAddresses = fNative( LSW_LT_COMBOBOX, MX_CI_ADDRESSES, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		if ( !m_pwAddresses ) { return false; }
		fAddItem( m_pwAddresses, _DEC_WS_7D43A818_RVA );
		fAddItem( m_pwAddresses, _DEC_WS_6CA0D601_Preferred_VA );
		fAddItem( m_pwAddresses, _DEC_WS_7A0DC64C_File_Offset );
		::SendMessageW( m_pwAddresses->Wnd(), CB_SETCURSEL, m_ui32AddressMode, 0 );

		m_pimMap = new( std::nothrow ) CPeImageMap( ChildLayout( MX_CI_MAP ), this );
		if ( !m_pimMap ) { return false; }
		m_pimMap->SetOnSelect( [this]( uint32_t _ui32Id ) { SelectEntry( size_t( _ui32Id ) ); } );

		m_ptTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptTable ) { return false; }
		m_ptTable->SetEmptyText( _DEC_WS_AB61DFCB_No_directories_match_ );
		m_ptTable->SetOnSelect( [this]( uint32_t _ui32Id ) {
			m_sSelEntry = size_t( _ui32Id );
			try {
				if ( m_pimMap ) { m_pimMap->SetSelectedId( _ui32Id ); }
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );
		m_ptTable->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( !m_fOnAction ) { return; }
			const bool bPage = HasPage( _ui32Id ) && size_t( _ui32Id ) < m_vInfo.size() && m_vInfo[_ui32Id].bPresent;
			m_fOnAction( bPage ? MX_A_GO_TO_PAGE : MX_A_STRUCTURE, size_t( _ui32Id ) );
		} );
		m_ptTable->SetOnSort( [this]() {
			const size_t sCol = m_ptTable->SortColumn();
			m_sSortColumn = sCol < m_vColumnMap.size() ? m_vColumnMap[sCol] : SIZE_MAX;
			m_bSortDesc = m_ptTable->SortDescending();
		} );

		const CSecureWString swsButtons[3] = { _DEC_WS_EDF0B549_Structure, _DEC_WS_554014B7_Open_in_Hex, _DEC_WS_5078F83D_Go_to_Page };
		for ( size_t I = 0; I < std::size( m_pwButtons ); ++I ) {
			m_pwButtons[I] = fNative( LSW_LT_BUTTON, WORD( MX_CI_STRUCTURE + I ), BS_PUSHBUTTON, 0 );
			if ( !m_pwButtons[I] ) { return false; }
			::SetWindowTextW( m_pwButtons[I]->Wnd(), swsButtons[I].c_str() );
		}

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_57735548_Entry_Details, _DEC_WS_59F158BE_Validation, _DEC_WS_A44D7381_Raw_Entry } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );

		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		m_ptChecks = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_CHECKS, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptChecks ) { return false; }
		::ShowWindow( m_ptChecks->Wnd(), SW_HIDE );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 3 );
			vColumns[0].swsTitle = _DEC_WS_FD4F8317_Check;
			vColumns[0].iWidth = 190;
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
	void CPeDataDirectoriesPage::Layout() {
		if ( !m_ptTable || !m_pwFilter || !m_ppgProperties || !m_ptsTabs || !m_pwShow || !m_pwAddresses || !m_pimMap || !m_ptChecks ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 12 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		int iShowLabelW = 0, iAddrLabelW = 0;
		{
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iShowLabelW = TextWidth( hDc, _DEC_WS_923C763F_Show.c_str(), MX_F_NORMAL );
				iAddrLabelW = TextWidth( hDc, _DEC_WS_ED3BF7B5_Addresses.c_str(), MX_F_NORMAL );
				::ReleaseDC( Wnd(), hDc );
			}
		}

		m_iToolbarH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iDrop = Scale( 200 );
		const int iShowW = Scale( 136 ), iAddrW = Scale( 124 );
		const int iRow1 = iY + iPad;
		{
			int iX = iMargin + iPad;
			m_ptLabels[0] = { iX, iRow1 };
			iX += iShowLabelW + Scale( 8 );
			fPlace( m_pwShow, iX, iRow1, iShowW, iDrop );
			iX += iShowW + Scale( 14 );
			const int iRight = iMargin + iWidth - iPad;
			fPlace( m_pwAddresses, iRight - iAddrW, iRow1, iAddrW, iDrop );
			m_ptLabels[1] = { iRight - iAddrW - Scale( 8 ) - iAddrLabelW, iRow1 };
			const int iFilterRight = m_ptLabels[1].x - Scale( 18 );
			fPlace( m_pwFilter, iX, iRow1, std::max( iFilterRight - iX, Scale( 80 ) ), m_iToolbarH );
		}
		m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow1 + m_iToolbarH + iPad );
		iY = m_rToolbarCard.bottom + iGap;

		const int iMapH = m_pimMap->PreferredHeight( iWidth - 2 );
		fPlace( m_pimMap, iMargin + 1, iY + 1, iWidth - 2, iMapH );
		m_rMapCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iY + iMapH + 2 );
		iY = m_rMapCard.bottom + iGap;

		const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
		const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
		const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_sShown, 4, 16 ) );
		m_iTableHeadY = iY;
		fPlace( m_ptTable, iMargin + 1, iY + iHeadH, iWidth - 2, iTableH );
		m_iTableFootY = iY + iHeadH + iTableH;
		m_rTableCard = LSW_RECT( iMargin, iY, iMargin + iWidth, m_iTableFootY + iFootH );
		iY = m_rTableCard.bottom + iGap;

		const int iInner = iWidth - iPad * 2;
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
		const int iContentTop = iTabsTop + CPeTabStrip::PreferredHeight() + Scale( 12 );
		int iContentH = 0;
		if ( m_ptsTabs->Selected() == MX_IT_VALIDATION ) {
			iContentH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptChecks->RowCount(), 3, 14 ) );
			fPlace( m_ptChecks, iMargin + iPad, iContentTop, iInner, iContentH );
		}
		else {
			iContentH = std::max( m_ppgProperties->PreferredHeight( iInner ), Scale( 24 ) );
			fPlace( m_ppgProperties, iMargin + iPad, iContentTop, iInner, iContentH );
		}
		m_rInspectorCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iContentTop + iContentH + iPad );
		iY = m_rInspectorCard.bottom + iMargin;

		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Validates every entry and fills m_vInfo.
	 **/
	void CPeDataDirectoriesPage::Analyze() {
		m_vInfo.assign( MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES, MX_ENTRY_INFO() );
		if ( !m_ppoPeObject ) { return; }
		for ( uint32_t I = 0; I < MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES; ++I ) { AnalyzeEntry( I, m_vInfo[I] ); }

		auto fRanged = [&]( uint32_t _ui32Dir ) {
			const MX_ENTRY_INFO & eiInfo = m_vInfo[_ui32Dir];
			return eiInfo.bPresent && eiInfo.ui32Size && _ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_SECURITY && _ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR;
		};
		for ( uint32_t I = 0; I < MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES; ++I ) {
			if ( !fRanged( I ) ) { continue; }
			const uint64_t ui64AStart = m_vInfo[I].ui32VirtualAddress, ui64AEnd = ui64AStart + m_vInfo[I].ui32Size;
			CSecureWString swsOverlaps;
			for ( uint32_t J = 0; J < MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES; ++J ) {
				if ( J == I || !fRanged( J ) ) { continue; }
				const uint64_t ui64BStart = m_vInfo[J].ui32VirtualAddress, ui64BEnd = ui64BStart + m_vInfo[J].ui32Size;
				if ( ui64AStart < ui64BEnd && ui64BStart < ui64AEnd ) {
					if ( swsOverlaps.size() ) { swsOverlaps += _DEC_WS_43865999___; }
					swsOverlaps += CPeFormat::DirectoryName( J ) + _DEC_WS_3836402A____ + CPeFormat::Dec( J ) + _DEC_WS_90B077E1__;
				}
			}
			MX_CHECK cCheck;
			cCheck.swsCheck = _DEC_WS_A26F0ADB_No_overlap_with_other_directories;
			if ( swsOverlaps.size() ) {
				cCheck.ui32Result = MX_R_INFO;
				cCheck.swsDetail = _DEC_WS_87268C8A_Shares_bytes_with_ + swsOverlaps + _DEC_WS_27D55528____This_is_legal_but_unusual_unless_one_structure_is_nested_in_the_other_;
			}
			else { cCheck.swsDetail = _DEC_WS_0586F9DA_No_other_directory_uses_these_bytes_; }
			m_vInfo[I].vChecks.push_back( cCheck );
		}
	}

	/**
	 * Validates one entry.
	 *
	 * \param _ui32Dir The index of the entry.
	 * \param _eiInfo Receives the result.
	 **/
	void CPeDataDirectoriesPage::AnalyzeEntry( uint32_t _ui32Dir, MX_ENTRY_INFO &_eiInfo ) const {
		const CPeObject & poPe = (*m_ppoPeObject);
		_eiInfo.bDeclared = _ui32Dir < poPe.NumberOfRvaAndSizes();
		if ( _eiInfo.bDeclared ) {
			_eiInfo.ui32VirtualAddress = poPe.DataDirectory()[_ui32Dir].VirtualAddress;
			_eiInfo.ui32Size = poPe.DataDirectory()[_ui32Dir].Size;
		}
		auto fCheck = [&]( const CSecureWString &_swsCheck, uint32_t _ui32Result, const CSecureWString &_swsDetail ) {
			MX_CHECK cCheck;
			cCheck.swsCheck = _swsCheck;
			cCheck.ui32Result = _ui32Result;
			cCheck.swsDetail = _swsDetail;
			_eiInfo.vChecks.push_back( cCheck );
		};

		if ( !_eiInfo.bDeclared ) {
			fCheck( _DEC_WS_A8743EC9_Declared_by_the_optional_header, MX_R_INFO, _DEC_WS_2C62897B_The_index_is_not_below_NumberOfRvaAndSizes__ + CPeFormat::Dec( poPe.NumberOfRvaAndSizes() ) +
				_DEC_WS_8F983F78____so_the_entry_is_not_stored_in_the_file_and_the_loader_treats_it_as_empty_ );
			_eiInfo.ui32Status = MX_ES_NOT_DECLARED;
			return;
		}
		fCheck( _DEC_WS_A8743EC9_Declared_by_the_optional_header, MX_R_PASS, _DEC_WS_B2563D56_The_index_is_below_NumberOfRvaAndSizes__ + CPeFormat::Dec( poPe.NumberOfRvaAndSizes() ) + _DEC_WS_D94980DB___ );

		const uint32_t ui32Va = _eiInfo.ui32VirtualAddress, ui32Size = _eiInfo.ui32Size;
		const bool bReserved = _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_ARCHITECTURE || _ui32Dir == 15;
		if ( bReserved ) {
			if ( ui32Va || ui32Size ) {
				fCheck( _DEC_WS_00794FA1_Reserved_fields_are_zero, MX_R_WARNING, _DEC_WS_F8622748_This_entry_is_reserved__but_its_fields_are_not_zero___The_loader_ignores_it_ );
			}
			else { fCheck( _DEC_WS_00794FA1_Reserved_fields_are_zero, MX_R_PASS, _DEC_WS_CF78117B_Both_fields_are_zero__as_required_ ); }
		}

		if ( _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) {
			_eiInfo.bPresent = ui32Va != 0;
			if ( ui32Size ) { fCheck( _DEC_WS_CD832211_Size_is_zero, MX_R_WARNING, _DEC_WS_D577A3B9_The_global_pointer_entry_has_no_data__its_size_must_be_zero__but_it_is_ + CPeFormat::Dec( ui32Size ) + _DEC_WS_0ED4E242__ ); }
			else { fCheck( _DEC_WS_CD832211_Size_is_zero, MX_R_PASS, _DEC_WS_8D71CCEC_The_size_is_zero__as_required_ ); }
			if ( ui32Va ) {
				uint32_t ui32Sect = CPeObject::MX_ERROR;
				_eiInfo.swsLocation = LocationName( ui32Va, ui32Sect );
				if ( ui32Va >= poPe.SizeOfImage() ) { fCheck( _DEC_WS_996D7AF3_Inside_the_image, MX_R_WARNING, _DEC_WS_66E63CB3_The_global_pointer_value_is_beyond_SizeOfImage_ ); }
				else { fCheck( _DEC_WS_996D7AF3_Inside_the_image, MX_R_PASS, _DEC_WS_CA1F37F0_The_global_pointer_value_is_inside_the_image_ ); }
			}
		}
		else if ( !ui32Va && !ui32Size ) {
			if ( !bReserved ) { fCheck( _DEC_WS_E0605832_Address_and_size, MX_R_PASS, _DEC_WS_A8B98576_Both_fields_are_zero__the_image_has_no_such_directory_ ); }
		}
		else if ( !ui32Va || !ui32Size ) {
			fCheck( _DEC_WS_E0605832_Address_and_size, MX_R_WARNING, ui32Va ? _DEC_WS_D2757A74_The_address_is_set_but_the_size_is_zero__the_loader_treats_the_directory_as_absent_ :
				_DEC_WS_9DC0EBB9_The_size_is_set_but_the_address_is_zero__the_loader_treats_the_directory_as_absent_ );
			if ( ui32Va ) {
				uint32_t ui32Sect = CPeObject::MX_ERROR;
				_eiInfo.swsLocation = LocationName( ui32Va, ui32Sect );
			}
		}
		else if ( _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			_eiInfo.bPresent = true;
			_eiInfo.swsLocation = _DEC_WS_9056AE83_File_only;
			fCheck( _DEC_WS_E0605832_Address_and_size, MX_R_PASS, _DEC_WS_C5EEF636_Both_fields_are_set_ );
			fCheck( _DEC_WS_66F8AA4E_Address_is_a_file_offset, MX_R_INFO, _DEC_WS_BDBB3660_For_the_certificate_table_the_address_is_a_file_offset__not_an_RVA__the_certificates_are_never_mapped_into_memory_ );
			const uint64_t ui64End = uint64_t( ui32Va ) + ui32Size;
			if ( ui64End > poPe.FileSize() ) {
				fCheck( _DEC_WS_6F8B9EAB_Inside_the_file, MX_R_ERROR, _DEC_WS_5A041AF1_The_table_ends_at_ + CPeFormat::Hex( ui64End, 8 ) + _DEC_WS_D18A2913___beyond_the_end_of_the_file__ + CPeFormat::Hex( poPe.FileSize(), 8 ) + _DEC_WS_D94980DB___ );
			}
			else { fCheck( _DEC_WS_6F8B9EAB_Inside_the_file, MX_R_PASS, _DEC_WS_46040D23_The_table_lies_at_offsets_ + RangeText( ui32Va, ui32Size ) + _DEC_WS_0ED4E242__ ); }
			if ( ui32Va & 7 ) { fCheck( _DEC_WS_7EFBC766_Aligned_to_8_bytes, MX_R_WARNING, _DEC_WS_9B49A1AF_Certificate_entries_must_start_on_an_8_byte_boundary_ ); }
			else { fCheck( _DEC_WS_7EFBC766_Aligned_to_8_bytes, MX_R_PASS, _DEC_WS_1E821052_The_table_starts_on_an_8_byte_boundary_ ); }
			if ( ui32Size & 7 ) { fCheck( _DEC_WS_65731DCC_Size_is_a_multiple_of_8, MX_R_WARNING, _DEC_WS_0EF697EF_Each_certificate_entry_is_padded_to_8_bytes__so_the_total_should_be_a_multiple_of_8_ ); }
			else { fCheck( _DEC_WS_65731DCC_Size_is_a_multiple_of_8, MX_R_PASS, _DEC_WS_DB93BCA1_The_size_is_a_multiple_of_8_ ); }
			CSecureWString swsSects;
			for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
				const auto & ishSect = poPe.Sections()[I];
				if ( !ishSect.SizeOfRawData ) { continue; }
				const uint64_t ui64SStart = ishSect.PointerToRawData, ui64SEnd = ui64SStart + ishSect.SizeOfRawData;
				if ( ui32Va < ui64SEnd && ui64SStart < ui64End ) {
					if ( swsSects.size() ) { swsSects += _DEC_WS_43865999___; }
					swsSects += CPeFormat::Wide( poPe.SectionName( I ) );
				}
			}
			if ( ui32Va < poPe.SizeOfHeaders() ) { swsSects = swsSects.size() ? _DEC_WS_30A1F9F7_the_headers__ + swsSects : _DEC_WS_62A1E25F_the_headers; }
			if ( swsSects.size() ) { fCheck( _DEC_WS_F4000D99_Outside_the_mapped_data, MX_R_WARNING, _DEC_WS_4E22989B_The_table_overlaps_the_raw_data_of_ + swsSects + _DEC_WS_0ED4E242__ ); }
			else { fCheck( _DEC_WS_F4000D99_Outside_the_mapped_data, MX_R_PASS, _DEC_WS_8448FD66_The_table_lies_outside_the_headers_and_the_sections__normally_at_the_end_of_the_file_ ); }
		}
		else {
			_eiInfo.bPresent = true;
			fCheck( _DEC_WS_E0605832_Address_and_size, MX_R_PASS, _DEC_WS_C5EEF636_Both_fields_are_set_ );
			const uint64_t ui64End = uint64_t( ui32Va ) + ui32Size;
			if ( ui64End > poPe.SizeOfImage() ) {
				fCheck( _DEC_WS_D432A922_Inside_SizeOfImage, MX_R_ERROR, _DEC_WS_6005524C_The_directory_ends_at_RVA_ + CPeFormat::Hex( ui64End, 8 ) + _DEC_WS_CE997C93___beyond_SizeOfImage__ + CPeFormat::Hex( poPe.SizeOfImage(), 8 ) + _DEC_WS_D94980DB___ );
			}
			else { fCheck( _DEC_WS_D432A922_Inside_SizeOfImage, MX_R_PASS, _DEC_WS_7271A4F8_The_directory_spans_RVAs_ + RangeText( ui32Va, ui32Size ) + _DEC_WS_0ED4E242__ ); }

			uint32_t ui32Sect = CPeObject::MX_ERROR;
			_eiInfo.swsLocation = LocationName( ui32Va, ui32Sect );
			if ( _eiInfo.swsLocation.empty() ) {
				fCheck( _DEC_WS_1A74096E_Starts_in_a_section, MX_R_ERROR, _DEC_WS_2692C7EA_The_address_is_not_inside_any_section_or_the_headers_ );
			}
			else if ( ui32Sect == CPeObject::MX_ERROR ) {
				fCheck( _DEC_WS_1A74096E_Starts_in_a_section, _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT ? MX_R_PASS : MX_R_INFO,
					_ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT ? _DEC_WS_5294DFFD_The_table_is_in_the_headers__which_is_where_linkers_place_it_ : _DEC_WS_551EC63F_The_directory_is_in_the_headers_rather_than_in_a_section_ );
			}
			else {
				fCheck( _DEC_WS_1A74096E_Starts_in_a_section, MX_R_PASS, _DEC_WS_E8F2DD4C_The_directory_starts_in_ + _eiInfo.swsLocation + _DEC_WS_0ED4E242__ );
				uint32_t ui32EndSect = CPeObject::MX_ERROR;
				const CSecureWString swsEnd = LocationName( ui64End - 1, ui32EndSect );
				if ( ui32EndSect != ui32Sect ) {
					fCheck( _DEC_WS_61FF9E76_Contained_in_one_section, MX_R_WARNING, swsEnd.size() ? (_DEC_WS_1124789C_The_directory_continues_into_ + swsEnd + _DEC_WS_0ED4E242__) : _DEC_WS_16896A8A_The_directory_runs_past_the_end_of_its_section_ );
				}
				else { fCheck( _DEC_WS_61FF9E76_Contained_in_one_section, MX_R_PASS, _DEC_WS_52453DCE_The_whole_directory_is_inside_ + _eiInfo.swsLocation + _DEC_WS_0ED4E242__ ); }
			}

			const uint64_t ui64Backed = BackedBytes( ui32Va, ui32Size );
			if ( !ui64Backed ) {
				fCheck( _DEC_WS_48A12294_Backed_by_file_data, MX_R_WARNING, _DEC_WS_EC556BCD_None_of_the_directory_is_stored_in_the_file__it_lies_in_zero_filled_memory_ );
			}
			else if ( ui64Backed < ui32Size ) {
				fCheck( _DEC_WS_48A12294_Backed_by_file_data, MX_R_WARNING, _DEC_WS_474C7CFB_Only_the_first_ + CPeFormat::Dec( ui64Backed ) + _DEC_WS_7CA28942__bytes_are_stored_in_the_file__the_rest_is_zero_filled_memory_ );
			}
			else { fCheck( _DEC_WS_48A12294_Backed_by_file_data, MX_R_PASS, _DEC_WS_1D403802_Every_byte_is_stored_in_the_file_ ); }

			const uint32_t ui32Ptr = poPe.Is64() ? 8 : 4;
			uint32_t ui32Unit = 0, ui32Min = 0, ui32Exact = 0;
			CSecureWString swsUnit;
			switch ( _ui32Dir ) {
				case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : { ui32Min = 40; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : { ui32Unit = 20; swsUnit = _DEC_WS_ACC2EE24_import_descriptor; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_RESOURCE : { ui32Min = 16; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION : {
					const uint16_t ui16Machine = poPe.CoffHeader().Machine;
					if ( ui16Machine == MX_IMAGE_FILE_MACHINE_AMD64 ) { ui32Unit = 12; }
					else if ( ui16Machine == MX_IMAGE_FILE_MACHINE_ARM64 || ui16Machine == MX_IMAGE_FILE_MACHINE_ARMNT ) { ui32Unit = 8; }
					swsUnit = _DEC_WS_8377C9B1_function_table_entry;
					break;
				}
				case MX_IMAGE_DIRECTORY_ENTRY_BASERELOC : { ui32Min = 8; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_DEBUG : { ui32Unit = 28; swsUnit = _DEC_WS_0A4CC59F_debug_directory_entry; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_TLS : { ui32Exact = poPe.Is64() ? 40 : 24; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : { ui32Unit = 8; swsUnit = _DEC_WS_5BCB3BDE_bound_import_entry; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_IAT : { ui32Unit = ui32Ptr; swsUnit = _DEC_WS_AAC08792_address_slot; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { ui32Unit = 32; swsUnit = _DEC_WS_EFC61CAC_delay_load_descriptor; break; }
				case MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR : { ui32Min = 72; break; }
				default : {}
			}
			if ( ui32Unit ) {
				if ( ui32Size % ui32Unit ) {
					fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_WARNING, _DEC_WS_12387AB0_The_size_is_not_a_multiple_of_ + CPeFormat::Dec( ui32Unit ) + _DEC_WS_7D31B52A__bytes__one_ + swsUnit + _DEC_WS_D94980DB___ );
				}
				else {
					fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_PASS, CPeFormat::Dec( ui32Size / ui32Unit ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( ui32Unit ) + _DEC_WS_5A7CA795__bytes__ + swsUnit + _DEC_WS_31669D3F_s__ );
				}
			}
			else if ( ui32Min ) {
				if ( ui32Size < ui32Min ) { fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_WARNING, _DEC_WS_CB80A9B0_The_size_is_smaller_than_the_ + CPeFormat::Dec( ui32Min ) + _DEC_WS_55AEAE88__byte_header_the_directory_starts_with_ ); }
				else { fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_PASS, _DEC_WS_EDBB8105_The_size_holds_at_least_the_ + CPeFormat::Dec( ui32Min ) + _DEC_WS_D5B5CD05__byte_header_ ); }
			}
			else if ( ui32Exact ) {
				if ( ui32Size < ui32Exact ) { fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_WARNING, _DEC_WS_04FFB89B_The_TLS_directory_is_ + CPeFormat::Dec( ui32Exact ) + _DEC_WS_867FACA9__bytes__but_the_size_is_only_ + CPeFormat::Dec( ui32Size ) + _DEC_WS_0ED4E242__ ); }
				else if ( ui32Size > ui32Exact ) { fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_INFO, _DEC_WS_FC3B8BCD_The_size_is_larger_than_the_ + CPeFormat::Dec( ui32Exact ) + _DEC_WS_0EBDF8B7__byte_TLS_directory_ ); }
				else { fCheck( _DEC_WS_BE85D386_Size_fits_the_structure, MX_R_PASS, _DEC_WS_F5412A52_The_size_matches_the_ + CPeFormat::Dec( ui32Exact ) + _DEC_WS_0EBDF8B7__byte_TLS_directory_ ); }
			}
			if ( _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG && poPe.LoadConfigSize() ) {
				if ( poPe.LoadConfigSize() != ui32Size ) {
					fCheck( _DEC_WS_7530E58C_Matches_the_structure___s_Size_field, MX_R_INFO, _DEC_WS_11BD88D3_The_structure_says_it_is_ + CPeFormat::Dec( poPe.LoadConfigSize() ) + _DEC_WS_5097DF25__bytes__the_entry_says_ +
						CPeFormat::Dec( ui32Size ) + _DEC_WS_B148BF3F____Windows_uses_the_structure___s_own_Size_field_ );
				}
				else { fCheck( _DEC_WS_7530E58C_Matches_the_structure___s_Size_field, MX_R_PASS, _DEC_WS_D7EB9721_Both_say_ + CPeFormat::Dec( ui32Size ) + _DEC_WS_91AAD3F7__bytes_ ); }
			}
			if ( ui32Sect != CPeObject::MX_ERROR && ui32Sect < poPe.Sections().size() && (poPe.Sections()[ui32Sect].Characteristics & MX_IMAGE_SCN_MEM_DISCARDABLE) &&
				_ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_BASERELOC && _ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_DEBUG ) {
				fCheck( _DEC_WS_B9384976_Kept_after_loading, MX_R_INFO, _DEC_WS_B0A5F7AC_The_section_is_marked_discardable__so_the_data_may_not_be_available_after_the_image_is_loaded_ );
			}
		}

		bool bWarning = false, bError = false;
		for ( auto & aCheck : _eiInfo.vChecks ) {
			if ( aCheck.ui32Result == MX_R_ERROR ) {
				if ( !bError ) { _eiInfo.swsSummary = aCheck.swsDetail; }
				bError = true;
			}
			else if ( aCheck.ui32Result == MX_R_WARNING ) {
				if ( !bWarning && !bError ) { _eiInfo.swsSummary = aCheck.swsDetail; }
				bWarning = true;
			}
		}
		if ( bError ) { _eiInfo.ui32Status = MX_ES_INVALID; }
		else if ( bWarning ) { _eiInfo.ui32Status = MX_ES_WARNING; }
		else { _eiInfo.ui32Status = _eiInfo.bPresent ? MX_ES_PRESENT : MX_ES_EMPTY; }
	}

	/**
	 * Fills the directory map.
	 **/
	void CPeDataDirectoriesPage::BuildMap() {
		if ( !m_pimMap || !m_ppoPeObject ) { return; }
		const CPeObject & poPe = (*m_ppoPeObject);
		const MX_COLORS & cColors = Colors();
		const COLORREF crSection = RGB( 0xB9, 0xC2, 0xCE );
		const COLORREF crHeaders = RGB( 0x8A, 0x96, 0xA8 );
		const COLORREF crGap = Blend( cColors.crBack, cColors.crBorder, 0.45 );
		const CSecureWString swsEmpty;

		auto fSegment = [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vSegs, uint64_t _ui64Start, uint64_t _ui64Size, COLORREF _crColor,
			const CSecureWString &_swsLabel, const CSecureWString &_swsDetails, uint32_t _ui32Id, bool _bHatched ) {
			if ( !_ui64Size ) { return; }
			CPeImageMap::MX_SEGMENT sSeg;
			sSeg.ui64Start = _ui64Start;
			sSeg.ui64Size = _ui64Size;
			sSeg.crColor = _crColor;
			sSeg.swsLabel = _swsLabel;
			sSeg.swsDetails = _swsDetails;
			sSeg.ui32Id = _ui32Id;
			sSeg.bHatched = _bHatched;
			_vSegs.push_back( sSeg );
		};
		auto fFinish = [&]( std::vector<CPeImageMap::MX_SEGMENT> &_vSegs, uint64_t _ui64Total, const CSecureWString &_swsGap, const CSecureWString &_swsPrefix ) {
			std::stable_sort( _vSegs.begin(), _vSegs.end(), []( const CPeImageMap::MX_SEGMENT &_sA, const CPeImageMap::MX_SEGMENT &_sB ) { return _sA.ui64Start < _sB.ui64Start; } );
			std::vector<CPeImageMap::MX_SEGMENT> vOut;
			uint64_t ui64Prev = 0;
			auto fGap = [&]( uint64_t _ui64Start, uint64_t _ui64Size ) {
				fSegment( vOut, _ui64Start, _ui64Size, crGap, swsEmpty, _swsGap + CPeFormat::Dot() + _swsPrefix + RangeText( _ui64Start, _ui64Size ), 0xFFFFFFFF, false );
			};
			for ( auto & aSeg : _vSegs ) {
				const uint64_t ui64End = std::min( aSeg.ui64Start + aSeg.ui64Size, _ui64Total );
				const uint64_t ui64Start = std::max( aSeg.ui64Start, ui64Prev );
				if ( ui64Start >= ui64End ) { continue; }
				if ( ui64Start > ui64Prev ) { fGap( ui64Prev, ui64Start - ui64Prev ); }
				CPeImageMap::MX_SEGMENT sSeg = aSeg;
				sSeg.ui64Start = ui64Start;
				sSeg.ui64Size = ui64End - ui64Start;
				vOut.push_back( sSeg );
				ui64Prev = ui64End;
			}
			if ( ui64Prev < _ui64Total ) { fGap( ui64Prev, _ui64Total - ui64Prev ); }
			_vSegs.swap( vOut );
		};
		auto fDetails = [&]( const CSecureWString &_swsName, const CSecureWString &_swsPrefix, uint64_t _ui64Start, uint64_t _ui64Size ) {
			return _swsName + CPeFormat::Dot() + _swsPrefix + RangeText( _ui64Start, _ui64Size ) + CPeFormat::Dot() + CPeFormat::SizeShort( _ui64Size );
		};

		const CSecureWString swsHeaders = _DEC_WS_38BE7619_Headers;
		const CSecureWString swsRva = _DEC_WS_FA7D14BB_RVA_;
		const CSecureWString swsOffset = _DEC_WS_6FE6175B_offset_;
		std::vector<CPeImageMap::MX_ROW> vRows;
		std::vector<CPeImageMap::MX_LEGEND> vLegend;

		uint64_t ui64ImageTotal = std::max<uint64_t>( poPe.SizeOfImage(), poPe.SizeOfHeaders() );
		for ( size_t I = 0; I < m_vInfo.size(); ++I ) {
			const MX_ENTRY_INFO & eiInfo = m_vInfo[I];
			if ( eiInfo.bPresent && eiInfo.ui32Size && I != MX_IMAGE_DIRECTORY_ENTRY_SECURITY && I != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) {
				ui64ImageTotal = std::max<uint64_t>( ui64ImageTotal, std::min<uint64_t>( uint64_t( eiInfo.ui32VirtualAddress ) + eiInfo.ui32Size, uint64_t( poPe.SizeOfImage() ) * 2 + 0x1000 ) );
			}
		}
		{
			CPeImageMap::MX_ROW rMem;
			rMem.swsLabel = _DEC_WS_D2E021CE_Sections;
			rMem.ui64Total = ui64ImageTotal;
			fSegment( rMem.vSegments, 0, poPe.SizeOfHeaders(), crHeaders, swsHeaders, fDetails( swsHeaders, swsRva, 0, poPe.SizeOfHeaders() ), 0xFFFFFFFF, false );
			for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
				const auto & ishSect = poPe.Sections()[I];
				const uint64_t ui64Virt = ishSect.Misc.VirtualSize ? ishSect.Misc.VirtualSize : ishSect.SizeOfRawData;
				const CSecureWString swsName = CPeFormat::Wide( poPe.SectionName( I ) );
				fSegment( rMem.vSegments, ishSect.VirtualAddress, ui64Virt, crSection, swsName, fDetails( swsName, swsRva, ishSect.VirtualAddress, ui64Virt ), 0xFFFFFFFF, false );
			}
			fFinish( rMem.vSegments, rMem.ui64Total, _DEC_WS_A3B165EB_Alignment_gap, swsRva );
			vRows.push_back( rMem );
		}
		{
			CPeImageMap::MX_ROW rDirs;
			rDirs.swsLabel = _DEC_WS_00836F58_Directories;
			rDirs.ui64Total = ui64ImageTotal;
			for ( uint32_t I = 0; I < m_vInfo.size(); ++I ) {
				const MX_ENTRY_INFO & eiInfo = m_vInfo[I];
				if ( !eiInfo.bPresent || !eiInfo.ui32Size || I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY || I == MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) { continue; }
				const CSecureWString swsName = CPeFormat::DirectoryName( I );
				fSegment( rDirs.vSegments, eiInfo.ui32VirtualAddress, eiInfo.ui32Size, DirectoryColor( I ), ConstantName( I, true ),
					_DEC_WS_70659EFF__ + CPeFormat::Dec( I ) + _DEC_WS_E96CCF45__ + fDetails( swsName, swsRva, eiInfo.ui32VirtualAddress, eiInfo.ui32Size ), I, eiInfo.ui32Status == MX_ES_INVALID );
				CPeImageMap::MX_LEGEND lLegend;
				lLegend.crColor = DirectoryColor( I );
				lLegend.swsText = swsName;
				vLegend.push_back( lLegend );
			}
			fFinish( rDirs.vSegments, rDirs.ui64Total, _DEC_WS_8E8793DB_No_directory, swsRva );
			vRows.push_back( rDirs );
		}
		if ( poPe.FileSize() ) {
			CPeImageMap::MX_ROW rFile;
			rFile.swsLabel = _DEC_WS_2CAD992E_File;
			rFile.ui64Total = poPe.FileSize();
			fSegment( rFile.vSegments, 0, std::min<uint64_t>( poPe.SizeOfHeaders(), rFile.ui64Total ), crHeaders, swsHeaders, fDetails( swsHeaders, swsOffset, 0, std::min<uint64_t>( poPe.SizeOfHeaders(), rFile.ui64Total ) ), 0xFFFFFFFF, false );
			for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
				const auto & ishSect = poPe.Sections()[I];
				if ( !ishSect.SizeOfRawData || ishSect.PointerToRawData >= rFile.ui64Total ) { continue; }
				const uint64_t ui64Raw = std::min<uint64_t>( ishSect.SizeOfRawData, rFile.ui64Total - ishSect.PointerToRawData );
				const CSecureWString swsName = CPeFormat::Wide( poPe.SectionName( I ) );
				fSegment( rFile.vSegments, ishSect.PointerToRawData, ui64Raw, crSection, swsName, fDetails( swsName, swsOffset, ishSect.PointerToRawData, ui64Raw ), 0xFFFFFFFF, false );
			}
			const MX_ENTRY_INFO & eiCert = m_vInfo[MX_IMAGE_DIRECTORY_ENTRY_SECURITY];
			if ( eiCert.bPresent && eiCert.ui32VirtualAddress < rFile.ui64Total ) {
				const uint64_t ui64Size = std::min<uint64_t>( eiCert.ui32Size, rFile.ui64Total - eiCert.ui32VirtualAddress );
				const CSecureWString swsName = CPeFormat::DirectoryName( MX_IMAGE_DIRECTORY_ENTRY_SECURITY );
				std::vector<CPeImageMap::MX_SEGMENT> vCert;
				fSegment( vCert, eiCert.ui32VirtualAddress, ui64Size, DirectoryColor( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ), ConstantName( MX_IMAGE_DIRECTORY_ENTRY_SECURITY, true ),
					_DEC_WS_450EF294__4_ + fDetails( swsName, swsOffset, eiCert.ui32VirtualAddress, ui64Size ), MX_IMAGE_DIRECTORY_ENTRY_SECURITY, false );
				std::vector<CPeImageMap::MX_SEGMENT> vKeep;
				for ( auto & aSeg : rFile.vSegments ) {
					const uint64_t ui64SEnd = aSeg.ui64Start + aSeg.ui64Size, ui64CEnd = uint64_t( eiCert.ui32VirtualAddress ) + ui64Size;
					if ( aSeg.ui64Start < ui64CEnd && eiCert.ui32VirtualAddress < ui64SEnd ) {
						if ( aSeg.ui64Start < eiCert.ui32VirtualAddress ) {
							CPeImageMap::MX_SEGMENT sLeft = aSeg;
							sLeft.ui64Size = eiCert.ui32VirtualAddress - aSeg.ui64Start;
							vKeep.push_back( sLeft );
						}
						if ( ui64SEnd > ui64CEnd ) {
							CPeImageMap::MX_SEGMENT sRight = aSeg;
							sRight.ui64Start = ui64CEnd;
							sRight.ui64Size = ui64SEnd - ui64CEnd;
							vKeep.push_back( sRight );
						}
					}
					else { vKeep.push_back( aSeg ); }
				}
				vKeep.insert( vKeep.end(), vCert.begin(), vCert.end() );
				rFile.vSegments.swap( vKeep );
				CPeImageMap::MX_LEGEND lLegend;
				lLegend.crColor = DirectoryColor( MX_IMAGE_DIRECTORY_ENTRY_SECURITY );
				lLegend.swsText = swsName;
				vLegend.push_back( lLegend );
			}
			fFinish( rFile.vSegments, rFile.ui64Total, _DEC_WS_4E390086_Not_in_a_section, swsOffset );
			vRows.push_back( rFile );
		}
		m_pimMap->SetContent( _DEC_WS_208A6524_Directory_Map, vRows, vLegend, _DEC_WS_9448D67E_Click_a_directory_to_select_it );
		if ( m_sSelEntry != SIZE_MAX ) { m_pimMap->SetSelectedId( uint32_t( m_sSelEntry ) ); }
	}

	/**
	 * Rebuilds the table from the current filters.
	 **/
	void CPeDataDirectoriesPage::Rebuild() {
		if ( !m_ppoPeObject || !m_ptTable ) { return; }
		std::vector<size_t> vMap = { MX_DC_INDEX, MX_DC_NAME, MX_DC_ADDRESS, MX_DC_SIZE, MX_DC_SECTION };
		if ( m_ui32AddressMode != MX_AM_FILE_OFFSET ) { vMap.push_back( MX_DC_OFFSET ); }
		vMap.push_back( MX_DC_STATUS );
		if ( vMap != m_vColumnMap ) {
			std::vector<CPeTable::MX_COLUMN> vColumns;
			for ( auto aCol : vMap ) {
				CPeTable::MX_COLUMN cColumn;
				switch ( aCol ) {
					case MX_DC_INDEX : {
						cColumn.swsTitle = _DEC_WS_70659EFF__;
						cColumn.iWidth = 36;
						cColumn.bRight = true;
						break;
					}
					case MX_DC_NAME : {
						cColumn.swsTitle = _DEC_WS_C489C679_Directory;
						cColumn.iWidth = 230;
						cColumn.bStretch = true;
						cColumn.bTextSort = true;
						break;
					}
					case MX_DC_ADDRESS : {
						cColumn.swsTitle = m_ui32AddressMode == MX_AM_PREFERRED_VA ? _DEC_WS_6CA0D601_Preferred_VA : (m_ui32AddressMode == MX_AM_FILE_OFFSET ? _DEC_WS_7A0DC64C_File_Offset : _DEC_WS_7D43A818_RVA);
						cColumn.iWidth = (m_ui32AddressMode == MX_AM_PREFERRED_VA && m_ppoPeObject->Is64()) ? 150 : 104;
						cColumn.bMono = true;
						break;
					}
					case MX_DC_SIZE : {
						cColumn.swsTitle = _DEC_WS_57F28B54_Size;
						cColumn.iWidth = 96;
						cColumn.bRight = true;
						break;
					}
					case MX_DC_SECTION : {
						cColumn.swsTitle = _DEC_WS_E2CE4373_Section;
						cColumn.iWidth = 80;
						cColumn.bTextSort = true;
						break;
					}
					case MX_DC_OFFSET : {
						cColumn.swsTitle = _DEC_WS_7A0DC64C_File_Offset;
						cColumn.iWidth = 104;
						cColumn.bMono = true;
						break;
					}
					default : {
						cColumn.swsTitle = _DEC_WS_7CAC602A_Status;
						cColumn.iWidth = 180;
					}
				}
				vColumns.push_back( cColumn );
			}
			m_ptTable->SetColumns( vColumns );
			m_vColumnMap = vMap;
		}

		const COLORREF crSubtle = Colors().crSubtle;
		std::vector<CPeTable::MX_ROW> vRows;
		m_sShown = 0;
		bool bSelShown = false;
		for ( size_t I = 0; I < m_vInfo.size(); ++I ) {
			if ( !Shown( I ) ) { continue; }
			const MX_ENTRY_INFO & eiInfo = m_vInfo[I];
			const bool bDim = !eiInfo.bPresent && eiInfo.ui32Status != MX_ES_WARNING && eiInfo.ui32Status != MX_ES_INVALID;
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.bSwatch = true;
			rRow.crSwatch = eiInfo.bPresent ? DirectoryColor( uint32_t( I ) ) : Blend( Colors().crBack, Colors().crBorder, 0.8 );
			for ( auto aCol : m_vColumnMap ) {
				COLORREF crCell = bDim ? crSubtle : CLR_INVALID;
				uint64_t ui64Key = 0;
				CSecureWString swsNote;
				wchar_t wcIcon = 0;
				switch ( aCol ) {
					case MX_DC_INDEX : {
						rRow.vCells.push_back( CPeFormat::Dec( I ) );
						ui64Key = I;
						break;
					}
					case MX_DC_NAME : {
						rRow.vCells.push_back( CPeFormat::DirectoryName( uint32_t( I ) ) );
						swsNote = ConstantName( uint32_t( I ), true );
						break;
					}
					case MX_DC_ADDRESS : {
						rRow.vCells.push_back( (eiInfo.ui32VirtualAddress || eiInfo.ui32Size) ? AddressText( I ) : CPeFormat::Dash() );
						ui64Key = eiInfo.ui32VirtualAddress ? eiInfo.ui32VirtualAddress : UINT64_MAX;
						if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY && eiInfo.ui32VirtualAddress && m_ui32AddressMode != MX_AM_FILE_OFFSET ) { swsNote = _DEC_WS_FB3D4CAD_file_offset; }
						break;
					}
					case MX_DC_SIZE : {
						rRow.vCells.push_back( eiInfo.ui32Size ? CPeFormat::SizeShort( eiInfo.ui32Size ) : CPeFormat::Dash() );
						ui64Key = eiInfo.ui32Size;
						break;
					}
					case MX_DC_SECTION : {
						rRow.vCells.push_back( eiInfo.swsLocation.size() ? eiInfo.swsLocation : CPeFormat::Dash() );
						break;
					}
					case MX_DC_OFFSET : {
						rRow.vCells.push_back( FileOffsetText( I ) );
						ui64Key = I;
						break;
					}
					default : {
						rRow.vCells.push_back( StatusName( eiInfo.ui32Status ) );
						crCell = StatusColor( eiInfo.ui32Status );
						wcIcon = StatusIcon( eiInfo.ui32Status );
						ui64Key = eiInfo.ui32Status;
						if ( eiInfo.swsSummary.size() ) { swsNote = eiInfo.swsSummary; }
					}
				}
				rRow.vColors.push_back( crCell );
				rRow.vSortKeys.push_back( ui64Key );
				rRow.vNotes.push_back( swsNote );
				rRow.vIcons.push_back( wcIcon );
			}
			vRows.push_back( std::move( rRow ) );
			++m_sShown;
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
		if ( m_pimMap ) { m_pimMap->SetSelectedId( m_sSelEntry == SIZE_MAX ? 0xFFFFFFFF : uint32_t( m_sSelEntry ) ); }
		UpdateInspector();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Fills the inspector for the selected entry and updates the buttons.
	 **/
	void CPeDataDirectoriesPage::UpdateInspector() {
		if ( !m_ppgProperties || !m_ptsTabs || !m_ptChecks ) { return; }
		const size_t sTab = m_ptsTabs->Selected();
		::ShowWindow( m_ppgProperties->Wnd(), sTab == MX_IT_VALIDATION ? SW_HIDE : SW_SHOW );
		::ShowWindow( m_ptChecks->Wnd(), sTab == MX_IT_VALIDATION ? SW_SHOW : SW_HIDE );
		const bool bSel = m_ppoPeObject && m_sSelEntry < m_vInfo.size();
		uint64_t ui64HexOff = 0, ui64HexSize = 0;
		if ( m_pwButtons[0] ) { ::EnableWindow( m_pwButtons[0]->Wnd(), (bSel && m_vInfo[m_sSelEntry].bDeclared) ? TRUE : FALSE ); }
		if ( m_pwButtons[1] ) { ::EnableWindow( m_pwButtons[1]->Wnd(), (bSel && HexTarget( m_sSelEntry, ui64HexOff, ui64HexSize )) ? TRUE : FALSE ); }
		if ( m_pwButtons[2] ) {
			const CSecureWString swsText = bSel ? PageButtonText( uint32_t( m_sSelEntry ) ) : _DEC_WS_5078F83D_Go_to_Page;
			if ( m_pwButtons[2]->GetTextW() != std::wstring( swsText.c_str() ) ) { ::SetWindowTextW( m_pwButtons[2]->Wnd(), swsText.c_str() ); }
			::EnableWindow( m_pwButtons[2]->Wnd(), (bSel && HasPage( uint32_t( m_sSelEntry ) ) && m_vInfo[m_sSelEntry].bPresent) ? TRUE : FALSE );
		}
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		if ( !bSel ) {
			m_ppgProperties->SetGroups( vGroups );
			m_ptChecks->SetRows( std::vector<CPeTable::MX_ROW>() );
			return;
		}
		const CPeObject & poPe = (*m_ppoPeObject);
		const uint32_t ui32Dir = uint32_t( m_sSelEntry );
		const MX_ENTRY_INFO & eiInfo = m_vInfo[m_sSelEntry];
		const bool bCert = ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_SECURITY;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};

		{
			std::vector<CPeTable::MX_ROW> vRows;
			for ( size_t I = 0; I < eiInfo.vChecks.size(); ++I ) {
				const MX_CHECK & cCheck = eiInfo.vChecks[I];
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { cCheck.swsCheck, ResultName( cCheck.ui32Result ), cCheck.swsDetail };
				COLORREF crResult = Colors().crSubtle;
				wchar_t wcIcon = wchar_t( 0xE946 );
				switch ( cCheck.ui32Result ) {
					case MX_R_PASS : { crResult = StatusColor( MX_ES_PRESENT ); wcIcon = wchar_t( 0xE73E ); break; }
					case MX_R_WARNING : { crResult = StatusColor( MX_ES_WARNING ); wcIcon = wchar_t( 0xE7BA ); break; }
					case MX_R_ERROR : { crResult = StatusColor( MX_ES_INVALID ); wcIcon = wchar_t( 0xE783 ); break; }
					default : {}
				}
				rRow.vColors = { CLR_INVALID, crResult, CLR_INVALID };
				rRow.vIcons = { 0, wcIcon, 0 };
				vRows.push_back( std::move( rRow ) );
			}
			m_ptChecks->SetRows( vRows );
		}

		if ( sTab == MX_IT_RAW ) {
			CPePropertyGrid::MX_GROUP gEntry;
			gEntry.swsTitle = _DEC_WS_9AF44FCF_Table_Entry;
			fProp( gEntry, _DEC_WS_41B24805_Index, CPeFormat::Dec( ui32Dir ), false );
			if ( eiInfo.bDeclared ) {
				const uint64_t ui64EntryOff = uint64_t( poPe.DataDirsOffset() ) + uint64_t( ui32Dir ) * sizeof( MX_DATA_DIRECTORY );
				uint8_t ui8Bytes[8];
				for ( size_t I = 0; I < 4; ++I ) {
					ui8Bytes[I] = uint8_t( eiInfo.ui32VirtualAddress >> (I * 8) );
					ui8Bytes[4+I] = uint8_t( eiInfo.ui32Size >> (I * 8) );
				}
				fProp( gEntry, _DEC_WS_CA3F11FA_Entry_File_Offset, RangeText( ui64EntryOff, sizeof( MX_DATA_DIRECTORY ) ), true );
				fProp( gEntry, _DEC_WS_3EF5AD3F_Raw_Bytes, BytesText( ui8Bytes, 8 ), true );
				fProp( gEntry, _DEC_WS_823DF0EC_VirtualAddress, CPeFormat::Hex( eiInfo.ui32VirtualAddress, 8 ) + (bCert ? _DEC_WS_5D9DB40C___a_file_offset_ : _DEC_WS_32709A92___an_RVA_), true );
				fProp( gEntry, _DEC_WS_57F28B54_Size, CPeFormat::Hex( eiInfo.ui32Size, 8 ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( eiInfo.ui32Size ) + _DEC_WS_90B077E1__, true );
			}
			else {
				fProp( gEntry, _DEC_WS_CA3F11FA_Entry_File_Offset, _DEC_WS_E20D4647_Not_stored__beyond_NumberOfRvaAndSizes_, false );
			}
			vGroups.push_back( gEntry );

			CPePropertyGrid::MX_GROUP gTable;
			gTable.swsTitle = _DEC_WS_35EA18AA_Data_Directory_Table;
			fProp( gTable, _DEC_WS_312E198E_Table_File_Offset, CPeFormat::Hex( poPe.DataDirsOffset(), 8 ), true );
			fProp( gTable, _DEC_WS_5A44785A_NumberOfRvaAndSizes, CPeFormat::Dec( poPe.NumberOfRvaAndSizes() ), false );
			fProp( gTable, _DEC_WS_29FBBF51_Table_Size, CPeFormat::Dec( poPe.NumberOfRvaAndSizes() ) + _DEC_WS_FC57CF0E_____8___ + CPeFormat::Dec( uint64_t( poPe.NumberOfRvaAndSizes() ) * 8 ) + _DEC_WS_C1D51046__bytes, false );
			fProp( gTable, _DEC_WS_00B60950_Entry_Layout, _DEC_WS_3557CCDE_VirtualAddress__4_bytes___Size__4_bytes_, false );
			vGroups.push_back( gTable );

			if ( eiInfo.bPresent && eiInfo.ui32Size && !bCert && ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) {
				uint8_t ui8Data[32] = {};
				const uint64_t ui64Want = std::min<uint64_t>( eiInfo.ui32Size, sizeof( ui8Data ) );
				const uint64_t ui64Got = poPe.ReadRelocBytes( eiInfo.ui32VirtualAddress, ui8Data, ui64Want );
				CPePropertyGrid::MX_GROUP gData;
				gData.swsTitle = _DEC_WS_F197B609_Start_of_the_Data;
				if ( ui64Got ) {
					fProp( gData, _DEC_WS_F25A2D81_Bytes_0___15, BytesText( ui8Data, size_t( std::min<uint64_t>( ui64Got, 16 ) ) ), true );
					if ( ui64Got > 16 ) { fProp( gData, _DEC_WS_1BB1A175_Bytes_16___31, BytesText( ui8Data + 16, size_t( ui64Got - 16 ) ), true ); }
				}
				else { fProp( gData, _DEC_WS_70586CCA_Bytes, _DEC_WS_0ADC0C40_Not_in_section_data__open_the_file_in_the_hex_editor_to_see_it_, false ); }
				vGroups.push_back( gData );
			}
		}
		else {
			CPePropertyGrid::MX_GROUP gDir;
			gDir.swsTitle = _DEC_WS_C489C679_Directory;
			fProp( gDir, _DEC_WS_41B24805_Index, CPeFormat::Dec( ui32Dir ), false );
			fProp( gDir, _DEC_WS_FE11D138_Name, CPeFormat::DirectoryName( ui32Dir ), false );
			fProp( gDir, _DEC_WS_321CB78E_Constant, ConstantName( ui32Dir, false ), true );
			fProp( gDir, _DEC_WS_7CAC602A_Status, StatusName( eiInfo.ui32Status ), false );
			fProp( gDir, _DEC_WS_4D8C7321_Contents, ContentsText( m_sSelEntry ), false );
			fProp( gDir, _DEC_WS_D2E01C43_Decoded_On, HasPage( ui32Dir ) ? PageButtonText( ui32Dir ).substr( 6 ) + _DEC_WS_32ADB125__page : _DEC_WS_9D57AA45_PE_Structure_page, false );
			gDir.swsNote = Purpose( ui32Dir );
			gDir.crNote = DirectoryColor( ui32Dir );
			vGroups.push_back( gDir );

			CPePropertyGrid::MX_GROUP gLoc;
			gLoc.swsTitle = _DEC_WS_A7E8EB9D_Location;
			if ( !eiInfo.ui32VirtualAddress && !eiInfo.ui32Size ) {
				fProp( gLoc, _DEC_WS_C2F3561D_Address, eiInfo.bDeclared ? _DEC_WS_AF853AB3_None__zero_ : _DEC_WS_8E2A1166_None__not_declared_, false );
			}
			else if ( bCert ) {
				fProp( gLoc, _DEC_WS_7A0DC64C_File_Offset, CPeFormat::Hex( eiInfo.ui32VirtualAddress, 8 ), true );
				fProp( gLoc, _DEC_WS_57F28B54_Size, CPeFormat::SizeText( eiInfo.ui32Size ), false );
				fProp( gLoc, _DEC_WS_4DEC79BE_File_Range, RangeText( eiInfo.ui32VirtualAddress, eiInfo.ui32Size ), true );
				fProp( gLoc, _DEC_WS_CBCD1483_Mapped, _DEC_WS_054043CA_No__read_from_the_file_only, false );
				const bool bOverlay = poPe.OverlaySize() && eiInfo.ui32VirtualAddress >= poPe.OverlayOffset();
				fProp( gLoc, _DEC_WS_5A176574_In_the_Overlay, bOverlay ? _DEC_WS_4DAA7349_Yes : _DEC_WS_F22E0CBD_No, false );
			}
			else {
				fProp( gLoc, _DEC_WS_7D43A818_RVA, CPeFormat::Hex( eiInfo.ui32VirtualAddress, 8 ), true );
				fProp( gLoc, _DEC_WS_6CA0D601_Preferred_VA, CPeFormat::Hex( poPe.ImageBase() + eiInfo.ui32VirtualAddress, poPe.Is64() ? 16 : 8 ), true );
				fProp( gLoc, _DEC_WS_57F28B54_Size, CPeFormat::SizeText( eiInfo.ui32Size ), false );
				if ( eiInfo.ui32Size ) { fProp( gLoc, _DEC_WS_58507EB4_RVA_Range, RangeText( eiInfo.ui32VirtualAddress, eiInfo.ui32Size ), true ); }
				fProp( gLoc, _DEC_WS_E2CE4373_Section, eiInfo.swsLocation.size() ? eiInfo.swsLocation : _DEC_WS_F2F36821_Outside_every_section, false );
				uint32_t ui32Sect = CPeObject::MX_ERROR;
				LocationName( eiInfo.ui32VirtualAddress, ui32Sect );
				if ( ui32Sect != CPeObject::MX_ERROR && ui32Sect < poPe.Sections().size() ) {
					const uint64_t ui64Into = uint64_t( eiInfo.ui32VirtualAddress ) - poPe.Sections()[ui32Sect].VirtualAddress;
					fProp( gLoc, _DEC_WS_43BA93B6_Offset_in_Section, CPeFormat::Hex( ui64Into, 8 ), true );
				}
				fProp( gLoc, _DEC_WS_7A0DC64C_File_Offset, FileOffsetText( m_sSelEntry ), true );
				if ( ui32Dir != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR && eiInfo.ui32Size ) {
					const uint64_t ui64Backed = BackedBytes( eiInfo.ui32VirtualAddress, eiInfo.ui32Size );
					fProp( gLoc, _DEC_WS_AB6FA8F5_Stored_in_the_File, ui64Backed >= eiInfo.ui32Size ? _DEC_WS_94A5216A_All_bytes : (CPeFormat::Dec( ui64Backed ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( eiInfo.ui32Size ) + _DEC_WS_C1D51046__bytes), false );
				}
			}
			if ( eiInfo.ui32Status == MX_ES_WARNING || eiInfo.ui32Status == MX_ES_INVALID ) {
				gLoc.swsNote = eiInfo.swsSummary + _DEC_WS_24CCCF53___See_the_Validation_tab_for_every_check_;
				gLoc.crNote = StatusColor( eiInfo.ui32Status );
			}
			else if ( eiInfo.bPresent ) {
				gLoc.swsNote = _DEC_WS_D64E7F8D_Every_check_passed_;
				gLoc.crNote = StatusColor( MX_ES_PRESENT );
			}
			vGroups.push_back( gLoc );
		}
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Determines whether an entry passes the Show filter and the filter text.
	 *
	 * \param _sEntry The index of the entry.
	 * \return Returns true if the entry is shown.
	 **/
	bool CPeDataDirectoriesPage::Shown( size_t _sEntry ) const {
		if ( _sEntry >= m_vInfo.size() ) { return false; }
		const MX_ENTRY_INFO & eiInfo = m_vInfo[_sEntry];
		switch ( m_ui32ShowFilter ) {
			case MX_SF_PRESENT : { if ( !eiInfo.bPresent ) { return false; } break; }
			case MX_SF_EMPTY : { if ( eiInfo.bPresent ) { return false; } break; }
			case MX_SF_ISSUES : { if ( eiInfo.ui32Status != MX_ES_WARNING && eiInfo.ui32Status != MX_ES_INVALID ) { return false; } break; }
			default : {}
		}
		if ( m_swsFilter.empty() ) { return true; }
		CSecureWString swsHay;
		auto fAdd = [&]( const CSecureWString &_swsText ) {
			swsHay += _swsText;
			swsHay.push_back( L'\n' );
		};
		fAdd( _DEC_WS_70659EFF__ + CPeFormat::Dec( _sEntry ) );
		fAdd( CPeFormat::DirectoryName( uint32_t( _sEntry ) ) );
		fAdd( ConstantName( uint32_t( _sEntry ), false ) );
		fAdd( Purpose( uint32_t( _sEntry ) ) );
		fAdd( StatusName( eiInfo.ui32Status ) );
		fAdd( eiInfo.swsLocation );
		fAdd( eiInfo.swsSummary );
		if ( eiInfo.ui32VirtualAddress ) {
			fAdd( CPeFormat::Hex( eiInfo.ui32VirtualAddress, 8 ) );
			fAdd( AddressText( _sEntry ) );
			fAdd( FileOffsetText( _sEntry ) );
		}
		if ( swsHay.size() ) { ::CharLowerBuffW( swsHay.data(), DWORD( swsHay.size() ) ); }
		return swsHay.find( m_swsFilter ) != CSecureWString::npos;
	}

	/**
	 * Gets the end of the part of a range that is backed by file data, starting at an RVA.
	 *
	 * \param _ui64Rva The start of the range.
	 * \param _ui64Size The size of the range.
	 * \return Returns the number of bytes from the start that are backed by file data (0 if the start is not).
	 **/
	uint64_t CPeDataDirectoriesPage::BackedBytes( uint64_t _ui64Rva, uint64_t _ui64Size ) const {
		if ( !m_ppoPeObject || !_ui64Size ) { return 0; }
		const CPeObject & poPe = (*m_ppoPeObject);
		const uint64_t ui64FileSize = poPe.FileSize();
		for ( auto & aSect : poPe.Sections() ) {
			if ( _ui64Rva >= aSect.VirtualAddress && _ui64Rva - aSect.VirtualAddress < aSect.SizeOfRawData ) {
				const uint64_t ui64Into = _ui64Rva - aSect.VirtualAddress;
				const uint64_t ui64Off = uint64_t( aSect.PointerToRawData ) + ui64Into;
				if ( ui64Off >= ui64FileSize ) { return 0; }
				uint64_t ui64Avail = uint64_t( aSect.SizeOfRawData ) - ui64Into;
				ui64Avail = std::min( ui64Avail, ui64FileSize - ui64Off );
				return std::min( ui64Avail, _ui64Size );
			}
		}
		if ( _ui64Rva < poPe.SizeOfHeaders() && _ui64Rva < ui64FileSize ) {
			return std::min( std::min<uint64_t>( poPe.SizeOfHeaders(), ui64FileSize ) - _ui64Rva, _ui64Size );
		}
		return 0;
	}

	/**
	 * Gets the name of the section (or "Headers") that holds an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \param _ui32Section Receives the index of the section, or CPeObject::MX_ERROR.
	 * \return Returns the name, or an empty string if the RVA is outside every section and the headers.
	 **/
	CSecureWString CPeDataDirectoriesPage::LocationName( uint64_t _ui64Rva, uint32_t &_ui32Section ) const {
		_ui32Section = CPeObject::MX_ERROR;
		if ( !m_ppoPeObject ) { return CSecureWString(); }
		const CPeObject & poPe = (*m_ppoPeObject);
		for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
			const auto & aSect = poPe.Sections()[I];
			const uint64_t ui64Span = std::max<uint64_t>( aSect.Misc.VirtualSize, aSect.SizeOfRawData );
			if ( _ui64Rva >= aSect.VirtualAddress && _ui64Rva - aSect.VirtualAddress < ui64Span ) {
				_ui32Section = uint32_t( I );
				return CPeFormat::Wide( poPe.SectionName( I ) );
			}
		}
		if ( _ui64Rva < poPe.SizeOfHeaders() ) { return _DEC_WS_38BE7619_Headers; }
		return CSecureWString();
	}

	/**
	 * Formats the address of an entry in the selected address format.
	 *
	 * \param _sEntry The index of the entry.
	 * \return Returns the text, or a dash.
	 **/
	CSecureWString CPeDataDirectoriesPage::AddressText( size_t _sEntry ) const {
		if ( !m_ppoPeObject || _sEntry >= m_vInfo.size() ) { return CPeFormat::Dash(); }
		const uint32_t ui32Va = m_vInfo[_sEntry].ui32VirtualAddress;
		if ( _sEntry == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			return m_ui32AddressMode == MX_AM_PREFERRED_VA ? CPeFormat::Dash() : CPeFormat::Hex( ui32Va, 8 );
		}
		switch ( m_ui32AddressMode ) {
			case MX_AM_PREFERRED_VA : { return CPeFormat::Hex( m_ppoPeObject->ImageBase() + ui32Va, m_ppoPeObject->Is64() ? 16 : 8 ); }
			case MX_AM_FILE_OFFSET : { return FileOffsetText( _sEntry ); }
			default : { return CPeFormat::Hex( ui32Va, 8 ); }
		}
	}

	/**
	 * Formats the file offset of an entry's data.
	 *
	 * \param _sEntry The index of the entry.
	 * \return Returns the text, or a dash.
	 **/
	CSecureWString CPeDataDirectoriesPage::FileOffsetText( size_t _sEntry ) const {
		if ( !m_ppoPeObject || _sEntry >= m_vInfo.size() || !m_vInfo[_sEntry].ui32VirtualAddress ) { return CPeFormat::Dash(); }
		if ( _sEntry == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) { return CPeFormat::Hex( m_vInfo[_sEntry].ui32VirtualAddress, 8 ); }
		uint64_t ui64Off = 0;
		if ( !m_ppoPeObject->RvaToFileOffset( m_vInfo[_sEntry].ui32VirtualAddress, ui64Off ) ) { return CPeFormat::Dash(); }
		return CPeFormat::Hex( ui64Off, 8 );
	}

	/**
	 * Describes what an entry's data contains (counts read from the decoded directories).
	 *
	 * \param _sEntry The index of the entry.
	 * \return Returns the text, or an empty string.
	 **/
	CSecureWString CPeDataDirectoriesPage::ContentsText( size_t _sEntry ) const {
		if ( !m_ppoPeObject || _sEntry >= m_vInfo.size() || !m_vInfo[_sEntry].bPresent ) { return CSecureWString(); }
		const CPeObject & poPe = (*m_ppoPeObject);
		const uint32_t ui32Size = m_vInfo[_sEntry].ui32Size;
		switch ( _sEntry ) {
			case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : {
				CSecureWString swsText = CPeFormat::Dec( poPe.ExportCount() ) + _DEC_WS_6A2AF927__EAT_slots__ + CPeFormat::Dec( poPe.ExportNameCount() ) + _DEC_WS_827F1AC8__names;
				if ( poPe.ExportModuleName().size() ) { swsText += _DEC_WS_E1E89EA7___ + CPeFormat::Wide( poPe.ExportModuleName() ) + _DEC_WS_90B077E1__; }
				return swsText;
			}
			case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : {
				size_t sFuncs = 0;
				for ( auto & aFunc : poPe.ImportFunctions() ) {
					if ( aFunc.sModule < poPe.ImportModules().size() && !poPe.ImportModules()[aFunc.sModule].bDelay ) { ++sFuncs; }
				}
				return CPeFormat::Dec( poPe.ImportDllCount() ) + _DEC_WS_28F44BD4__modules__ + CPeFormat::Dec( sFuncs ) + _DEC_WS_09725204__functions;
			}
			case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { return CPeFormat::Dec( poPe.DelayImportDllCount() ) + _DEC_WS_3B390502__delay_loaded_modules; }
			case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : { return CPeFormat::Dec( poPe.BoundImports().size() ) + _DEC_WS_0B0EF3FD__bound_entries__including_forwarder_references_; }
			case MX_IMAGE_DIRECTORY_ENTRY_IAT : { return CPeFormat::Dec( ui32Size / (poPe.Is64() ? 8 : 4) ) + _DEC_WS_A38FC37F__address_slots__including_terminators_; }
			case MX_IMAGE_DIRECTORY_ENTRY_DEBUG : { return CPeFormat::Dec( ui32Size / 28 ) + _DEC_WS_BE19B453__debug_directory_entries; }
			case MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION : {
				const uint16_t ui16Machine = poPe.CoffHeader().Machine;
				if ( ui16Machine == MX_IMAGE_FILE_MACHINE_AMD64 ) { return CPeFormat::Dec( ui32Size / 12 ) + _DEC_WS_4B73F14D__function_table_entries; }
				if ( ui16Machine == MX_IMAGE_FILE_MACHINE_ARM64 || ui16Machine == MX_IMAGE_FILE_MACHINE_ARMNT ) { return CPeFormat::Dec( ui32Size / 8 ) + _DEC_WS_4B73F14D__function_table_entries; }
				return CSecureWString();
			}
			case MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG : { return poPe.LoadConfigSize() ? (_DEC_WS_25BA44E2_Structure_of_ + CPeFormat::Dec( poPe.LoadConfigSize() ) + _DEC_WS_C1D51046__bytes) : CSecureWString(); }
			case MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR : { return _DEC_WS_F8E2AB10_Managed___NET__image; }
			case MX_IMAGE_DIRECTORY_ENTRY_SECURITY : { return CPeFormat::SizeText( ui32Size ) + _DEC_WS_BEFD730A__of_certificate_data; }
			default : { return CSecureWString(); }
		}
	}

	/**
	 * Gets the color of a directory (its swatch and its parts of the map).
	 *
	 * \param _ui32Dir The index of the directory.
	 * \return Returns the color.
	 **/
	COLORREF CPeDataDirectoriesPage::DirectoryColor( uint32_t _ui32Dir ) {
		static const COLORREF s_crColors[16] = {
			RGB( 0x2E, 0x8B, 0x4F ), RGB( 0x3B, 0x7D, 0xDD ), RGB( 0xB0, 0x6A, 0xD9 ), RGB( 0xC0, 0x5A, 0x0C ),
			RGB( 0xC4, 0x2B, 0x1C ), RGB( 0x6E, 0x78, 0x86 ), RGB( 0x8C, 0x6D, 0x1F ), RGB( 0x9A, 0xA0, 0xA8 ),
			RGB( 0x9A, 0xA0, 0xA8 ), RGB( 0x0F, 0x8C, 0x8C ), RGB( 0x5B, 0x4B, 0xC4 ), RGB( 0x7A, 0x9A, 0x2E ),
			RGB( 0x1F, 0x5F, 0xA8 ), RGB( 0xD6, 0x83, 0x2A ), RGB( 0xB8, 0x3B, 0x7A ), RGB( 0x9A, 0xA0, 0xA8 ),
		};
		return s_crColors[_ui32Dir & 15];
	}

	/**
	 * Gets the color of a status.
	 *
	 * \param _ui32Status The status (MX_ENTRY_STATUS).
	 * \return Returns the color.
	 **/
	COLORREF CPeDataDirectoriesPage::StatusColor( uint32_t _ui32Status ) const {
		switch ( _ui32Status ) {
			case MX_ES_PRESENT : { return RGB( 0x2E, 0x8B, 0x4F ); }
			case MX_ES_WARNING : { return RGB( 0xC0, 0x5A, 0x0C ); }
			case MX_ES_INVALID : { return RGB( 0xC4, 0x2B, 0x1C ); }
			default : { return Colors().crSubtle; }
		}
	}

	/**
	 * Gets the icon of a status.
	 *
	 * \param _ui32Status The status (MX_ENTRY_STATUS).
	 * \return Returns the Segoe MDL2 Assets glyph.
	 **/
	wchar_t CPeDataDirectoriesPage::StatusIcon( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_ES_PRESENT : { return wchar_t( 0xE73E ); }
			case MX_ES_WARNING : { return wchar_t( 0xE7BA ); }
			case MX_ES_INVALID : { return wchar_t( 0xE783 ); }
			case MX_ES_NOT_DECLARED : { return wchar_t( 0xE711 ); }
			default : { return wchar_t( 0xE738 ); }
		}
	}

	/**
	 * Gets the name of a check result.
	 *
	 * \param _ui32Result The result (MX_RESULT).
	 * \return Returns the name.
	 **/
	CSecureWString CPeDataDirectoriesPage::ResultName( uint32_t _ui32Result ) {
		switch ( _ui32Result ) {
			case MX_R_PASS : { return _DEC_WS_6E427B1A_Pass; }
			case MX_R_INFO : { return _DEC_WS_6BBB9E69_Info; }
			case MX_R_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			default : { return _DEC_WS_9C1C9375_Error; }
		}
	}

	/**
	 * Gets the name of the page that decodes a directory.
	 *
	 * \param _ui32Dir The index of the directory.
	 * \return Returns the text of the Go to button.
	 **/
	CSecureWString CPeDataDirectoriesPage::PageButtonText( uint32_t _ui32Dir ) {
		if ( _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_EXPORT ) { return _DEC_WS_282156BC_Go_to_Exports; }
		if ( HasPage( _ui32Dir ) ) { return _DEC_WS_BC9AAFE0_Go_to_Imports; }
		return _DEC_WS_5078F83D_Go_to_Page;
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeDataDirectoriesPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1600 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeDataDirectoriesPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeDataDirectoriesPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	void CPeDataDirectoriesPage::ReadFilter() {
		CSecureWString swsFilter;
		if ( m_pwFilter ) {
			const int iLen = ::GetWindowTextLengthW( m_pwFilter->Wnd() );
			if ( iLen > 0 && iLen < 32768 ) {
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
	void CPeDataDirectoriesPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_BEA255EA_Data_Directories;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		if ( m_ppoPeObject ) {
			const CSecureWString swsNote = _DEC_WS_5C17BAB7_Table_at_offset_ + CPeFormat::Hex( m_ppoPeObject->DataDirsOffset(), 8 );
			LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsNote.c_str(), rNote, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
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
		fCard( m_rMapCard );
		fCard( m_rTableCard );
		fCard( m_rInspectorCard );

		{
			const CSecureWString swsLabels[2] = { _DEC_WS_923C763F_Show, _DEC_WS_ED3BF7B5_Addresses };
			for ( size_t I = 0; I < 2; ++I ) {
				const int iTop = m_ptLabels[I].y - m_iScrollY;
				LSW_RECT rLabel( m_ptLabels[I].x, iTop, m_ptLabels[I].x + Scale( 120 ), iTop + m_iToolbarH );
				Text( _hDc, swsLabels[I].c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			}
		}

		if ( m_ppoPeObject ) {
			const int iHeadTop = m_iTableHeadY - m_iScrollY;
			const int iHeadH = FontHeight( MX_F_BOLD ) + Scale( 14 );
			LSW_RECT rHead( m_rTableCard.left + iPad, iHeadTop, m_rTableCard.right - iPad, iHeadTop + iHeadH );
			Text( _hDc, _DEC_WS_0B2B7595_Directory_Table.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			const CSecureWString swsCount = CPeFormat::Dec( m_sShown ) + _DEC_WS_E75716F8__of_16_entries;
			Text( _hDc, swsCount.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );

			const int iFootTop = m_iTableFootY - m_iScrollY;
			const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
			LSW_RECT rFootLine( m_rTableCard.left + 1, iFootTop, m_rTableCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rFootLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rTableCard.left + iPad, iFootTop, m_rTableCard.right - iPad, iFootTop + iFootH );
			const CSecureWString swsRight = _DEC_WS_952849A3_Entry_size__8_bytes + CPeFormat::Dot() + _DEC_WS_A0CC028B_Table_size__ + CPeFormat::Dec( uint64_t( m_ppoPeObject->NumberOfRvaAndSizes() ) * 8 ) + _DEC_WS_C1D51046__bytes;
			const int iRightW = TextWidth( _hDc, swsRight.c_str(), MX_F_SMALL );
			Text( _hDc, swsRight.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
			uint64_t ui64Mapped = 0;
			for ( size_t I = 0; I < m_vInfo.size(); ++I ) {
				if ( m_vInfo[I].bPresent && I != MX_IMAGE_DIRECTORY_ENTRY_SECURITY && I != MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR ) { ui64Mapped += m_vInfo[I].ui32Size; }
			}
			const CSecureWString swsLeft = CPeFormat::Dec( PresentCount() ) + _DEC_WS_FC84CC56__present + CPeFormat::Dot() + CPeFormat::SizeShort( ui64Mapped ) + _DEC_WS_5EBB7CE6__of_directory_data_in_memory;
			LSW_RECT rLeft = rFoot;
			rLeft.right = std::max<LONG>( rLeft.left, rLeft.right - iRightW - Scale( 12 ) );
			Text( _hDc, swsLeft.c_str(), rLeft, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );

			const int iInspTop = m_iInspectorHeadY - m_iScrollY;
			const int iLineH = FontHeight( MX_F_NORMAL ) + Scale( 4 );
			const CSecureWString swsSel = _DEC_WS_0E90E173_Selected_directory_;
			const int iSelW = TextWidth( _hDc, swsSel.c_str(), MX_F_NORMAL );
			LSW_RECT rSel( m_rInspectorCard.left + iPad, iInspTop, m_rInspectorCard.left + iPad + iSelW, iInspTop + iLineH );
			Text( _hDc, swsSel.c_str(), rSel, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			const bool bSel = m_sSelEntry < m_vInfo.size();
			const CSecureWString swsName = bSel ? (_DEC_WS_70659EFF__ + CPeFormat::Dec( m_sSelEntry ) + _DEC_WS_E96CCF45__ + CPeFormat::DirectoryName( uint32_t( m_sSelEntry ) ) + CPeFormat::Dot() +
				StatusName( m_vInfo[m_sSelEntry].ui32Status )) : _DEC_WS_DFA2AFF1_None;
			LSW_RECT rName( rSel.right + Scale( 8 ), iInspTop, m_rInspectorCard.right - iPad, iInspTop + iLineH );
			Text( _hDc, swsName.c_str(), rName, bSel ? MX_F_BOLD : MX_F_NORMAL, bSel ? cColors.crText : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeDataDirectoriesPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeDataDirectoriesPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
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
				case MX_CI_SHOW : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_pwShow ) {
						const LRESULT lrSel = ::SendMessageW( m_pwShow->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32ShowFilter = (lrSel >= 0 && lrSel <= LRESULT( MX_SF_ISSUES )) ? uint32_t( lrSel ) : MX_SF_ALL;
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
				case MX_CI_STRUCTURE : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) { m_fOnAction( MX_A_STRUCTURE, m_sSelEntry ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_IN_HEX : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) { m_fOnAction( MX_A_OPEN_IN_HEX, m_sSelEntry ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_GO_TO_PAGE : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry != SIZE_MAX ) { m_fOnAction( MX_A_GO_TO_PAGE, m_sSelEntry ); }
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
	CWidget::LSW_HANDLED CPeDataDirectoriesPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDataDirectoriesPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
