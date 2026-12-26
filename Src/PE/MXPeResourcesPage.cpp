#include "MXPeResourcesPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <filesystem>
#include <ShlObj_core.h>

namespace mx {

	namespace {

		typedef CPeResourceFormats										F;
		typedef CPeResources::MX_ID										RID;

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
		 * Determines whether a type is a given standard type.
		 *
		 * \param _idType The type.
		 * \param _ui16Type The standard type.
		 * \return Returns true if the type is that standard type.
		 **/
		bool															IsType( const RID &_idType, uint16_t _ui16Type ) {
			return !_idType.bName && _idType.ui16Id == _ui16Type;
		}

		/**
		 * Lower-cases text in place.
		 *
		 * \param _swsText The text.
		 **/
		void															Lower( CSecureWString &_swsText ) {
			if ( _swsText.size() ) { ::CharLowerBuffW( _swsText.data(), DWORD( _swsText.size() ) ); }
		}

		/**
		 * Builds a file-dialog filter from a description and a pattern.
		 *
		 * \param _swsDesc The description.
		 * \param _wsPattern The pattern (such as "*.ico").
		 * \return Returns the filter with its embedded terminators, followed by "All files".
		 **/
		std::wstring													MakeFilter( const CSecureWString &_swsDesc, const std::wstring &_wsPattern ) {
			std::wstring wsFilter = _swsDesc.c_str();
			wsFilter.push_back( L'\0' );
			wsFilter += _wsPattern;
			wsFilter.push_back( L'\0' );
			wsFilter += _DEC_WS_230922FD_All_files.c_str();
			wsFilter.push_back( L'\0' );
			wsFilter.push_back( L'*' );
			wsFilter.push_back( L'.' );
			wsFilter.push_back( L'*' );
			wsFilter.push_back( L'\0' );
			wsFilter.push_back( L'\0' );
			return wsFilter;
		}

	}	// namespace

	// == Functions.
	/**
	 * Fills the page from a PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was filled.
	 **/
	bool CPeResourcesPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			if ( !m_ptTree && !CreateChildren() ) { return false; }
			m_rResources.Load( (*m_ppoPeObject) );
			m_sExpanded.clear();
			m_ui64SelKey = 0;
			m_sSelEntry = SIZE_MAX;
			if ( m_rResources.Entries().size() ) {
				size_t sFirst = 0;
				for ( size_t I = 0; I < m_rResources.Entries().size(); ++I ) {
					if ( IsType( m_rResources.Entries()[I].idType, F::MX_RT_GROUP_ICON ) ) {
						sFirst = I;
						break;
					}
				}
				m_ui64SelKey = m_rResources.Entries()[sFirst].ui64Key;
			}
			Refresh();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return true;
	}

	/**
	 * Gets the text for the status bar (the selected resource).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::StatusText() const {
		if ( m_sSelEntry >= m_rResources.Entries().size() ) { return CSecureWString(); }
		const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
		return CPeResources::TypeConstantName( eEntry.idType ) + _DEC_WS_E96CCF45__ + eEntry.idName.Text() + CPeFormat::Dot() + LanguageName( eEntry.ui16Lang );
	}

	/**
	 * Gets the state of the working document for the status bar.
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::EditStateText() const {
		const size_t sChanges = m_rResources.Changes().size();
		if ( !sChanges ) { return _DEC_WS_64565DDF_Editable + CPeFormat::Dot() + _DEC_WS_8171B740_working_document; }
		return CPeFormat::Dec( sChanges ) + (sChanges == 1 ? _DEC_WS_DA9E07EC__pending_change : _DEC_WS_B268FF5F__pending_changes) + CPeFormat::Dot() + _DEC_WS_5B2929B9_not_saved;
	}

	/**
	 * Builds the page as text (the summary, the tree, and the inspector).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::ToText() const {
		CSecureWString swsText = _DEC_WS_6D97690D_Resources;
		AppendCrLf( swsText );
		swsText += m_swsSubtitle;
		AppendCrLf( swsText );
		AppendCrLf( swsText );
		if ( m_ptTree ) { swsText += m_ptTree->ToText(); }
		if ( m_sSelEntry < m_rResources.Entries().size() ) {
			AppendCrLf( swsText );
			swsText += _DEC_WS_858847CF_Selected_resource__ + StatusText();
			AppendCrLf( swsText );
			if ( m_ptsTabs && m_ptsTabs->Selected() == MX_IT_PREVIEW ) {
				if ( m_swsPreviewTitle.size() ) {
					swsText += m_swsPreviewTitle;
					AppendCrLf( swsText );
				}
				if ( m_bShowDetail && m_ptDetail ) { swsText += m_ptDetail->ToText(); }
				if ( m_bShowGrid && m_ppgProperties ) { swsText += m_ppgProperties->ToText(); }
			}
			else if ( m_ppgProperties ) { swsText += m_ppgProperties->ToText(); }
		}
		return swsText;
	}

	/**
	 * Gets the display name of a language ID.
	 *
	 * \param _ui16Lang The language ID.
	 * \return Returns the name (such as "English (United States)"), "Neutral", or "Unknown".
	 **/
	CSecureWString CPeResourcesPage::LanguageName( uint16_t _ui16Lang ) {
		switch ( _ui16Lang ) {
			case 0x0000 : { return _DEC_WS_6B99DC6C_Neutral; }
			case 0x0400 : { return _DEC_WS_D6124611_User_default; }
			case 0x0800 : { return _DEC_WS_B73987A8_System_default; }
			case 0x007F : { return _DEC_WS_3D7673A8_Invariant; }
			default : {}
		}
		wchar_t wcName[128] = {};
		const int iLen = ::GetLocaleInfoW( MAKELCID( _ui16Lang, SORT_DEFAULT ), 0x00000072, wcName, int( std::size( wcName ) ) );
		if ( iLen > 1 ) { return CSecureWString( wcName ); }
		return _DEC_WS_629B9E5B_Unknown;
	}

	/**
	 * Rebuilds the summary, the language drop-down, and the tree after the working document changes.
	 **/
	void CPeResourcesPage::Refresh() {
		const auto & vEntries = m_rResources.Entries();
		size_t sTypes = 0;
		uint64_t ui64Payload = 0;
		std::vector<uint16_t> vLangs;
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( !I || !(vEntries[I].idType == vEntries[I-1].idType) ) { ++sTypes; }
			ui64Payload += vEntries[I].Data().size();
			if ( std::find( vLangs.begin(), vLangs.end(), vEntries[I].ui16Lang ) == vLangs.end() ) { vLangs.push_back( vEntries[I].ui16Lang ); }
		}
		std::sort( vLangs.begin(), vLangs.end() );
		m_swsSubtitle = CPeFormat::Dec( sTypes ) + (sTypes == 1 ? _DEC_WS_AA79502C__type : _DEC_WS_297CDAB8__types);
		m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( vEntries.size() ) + (vEntries.size() == 1 ? _DEC_WS_74431CE8__resource_entry : _DEC_WS_0EDF5F03__resource_entries);
		m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( vLangs.size() ) + (vLangs.size() == 1 ? _DEC_WS_7BD53D88__language_ID : _DEC_WS_F8161124__language_IDs);
		m_swsSubtitle += CPeFormat::Dot() + CPeFormat::SizeShort( ui64Payload ) + _DEC_WS_43140854__payload;
		if ( m_rResources.Issues().size() ) { m_swsSubtitle += CPeFormat::Dot() + CPeFormat::Dec( m_rResources.Issues().size() ) + _DEC_WS_0ED29DEC__parsing_issues; }

		if ( vLangs != m_vLangChoices && m_pwLanguage ) {
			m_vLangChoices = vLangs;
			::SendMessageW( m_pwLanguage->Wnd(), CB_RESETCONTENT, 0, 0 );
			::SendMessageW( m_pwLanguage->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_DEC_WS_117C6FDD_All_languages.c_str()) );
			LRESULT lrSel = 0;
			for ( size_t I = 0; I < m_vLangChoices.size(); ++I ) {
				const CSecureWString swsItem = LanguageLabel( m_vLangChoices[I] );
				::SendMessageW( m_pwLanguage->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsItem.c_str()) );
				if ( m_ui32LangFilter == m_vLangChoices[I] ) { lrSel = LRESULT( I + 1 ); }
			}
			if ( !lrSel ) { m_ui32LangFilter = 0xFFFFFFFF; }
			::SendMessageW( m_pwLanguage->Wnd(), CB_SETCURSEL, WPARAM( lrSel ), 0 );
		}
		m_sSelEntry = m_rResources.FindKey( m_ui64SelKey );
		if ( m_sSelEntry != SIZE_MAX ) {
			const auto & eSel = vEntries[m_sSelEntry];
			const std::wstring wsTypeKey = (eSel.idType.bName ? _DEC_WS_83C7E178_s_ + eSel.idType.wsName : _DEC_WS_7CAB8D64_n_ + F::Dec( eSel.idType.ui16Id ));
			m_sExpanded.insert( _DEC_WS_BE047A60_T + wsTypeKey );
			m_sExpanded.insert( _DEC_WS_4366831A_N + wsTypeKey + _DEC_WS_8BB1D29A__ + (eSel.idName.bName ? _DEC_WS_83C7E178_s_ + eSel.idName.wsName : _DEC_WS_7CAB8D64_n_ + F::Dec( eSel.idName.ui16Id )) );
		}
		RebuildTree();
		UpdateInspector();
		UpdateButtons();
		if ( m_ui32Panel == MX_P_REVIEW ) { FillReview(); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Rebuilds the tree rows from the filters and the expansion state.
	 **/
	void CPeResourcesPage::RebuildTree() {
		if ( !m_ptTree ) { return; }
		const auto & vEntries = m_rResources.Entries();
		const bool bFiltering = m_swsFilter.size() || m_ui32LangFilter != 0xFFFFFFFF;
		std::vector<size_t> vMatch;
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( Matches( I ) ) { vMatch.push_back( I ); }
		}
		m_sVisibleEntries = vMatch.size();
		m_vRows.clear();
		auto fIdKey = []( const RID &_iId ) { return _iId.bName ? _DEC_WS_83C7E178_s_ + _iId.wsName : _DEC_WS_7CAB8D64_n_ + F::Dec( _iId.ui16Id ); };
		size_t sTypeRow = SIZE_MAX, sNameRow = SIZE_MAX;
		for ( size_t K = 0; K < vMatch.size(); ++K ) {
			const size_t I = vMatch[K];
			const auto & eEntry = vEntries[I];
			const bool bModified = eEntry.ui32State != CPeResources::MX_S_ORIGINAL;
			if ( sTypeRow == SIZE_MAX || !(m_vRows[sTypeRow].idType == eEntry.idType) ) {
				MX_TREE_ROW trRow;
				trRow.ui32Level = 0;
				trRow.idType = eEntry.idType;
				trRow.wsKey = _DEC_WS_BE047A60_T + fIdKey( eEntry.idType );
				trRow.bExpanded = bFiltering || m_sExpanded.count( trRow.wsKey ) != 0;
				m_vRows.push_back( trRow );
				sTypeRow = m_vRows.size() - 1;
				sNameRow = SIZE_MAX;
			}
			++m_vRows[sTypeRow].sCount;
			if ( bModified ) { m_vRows[sTypeRow].bModified = true; }
			if ( !m_vRows[sTypeRow].bExpanded ) { continue; }
			if ( sNameRow == SIZE_MAX || !(m_vRows[sNameRow].idName == eEntry.idName) ) {
				MX_TREE_ROW trRow;
				trRow.ui32Level = 1;
				trRow.idType = eEntry.idType;
				trRow.idName = eEntry.idName;
				trRow.wsKey = _DEC_WS_4366831A_N + fIdKey( eEntry.idType ) + _DEC_WS_8BB1D29A__ + fIdKey( eEntry.idName );
				trRow.bExpanded = bFiltering || m_sExpanded.count( trRow.wsKey ) != 0;
				m_vRows.push_back( trRow );
				sNameRow = m_vRows.size() - 1;
			}
			++m_vRows[sNameRow].sCount;
			if ( bModified ) { m_vRows[sNameRow].bModified = true; }
			if ( !m_vRows[sNameRow].bExpanded ) { continue; }
			MX_TREE_ROW trRow;
			trRow.ui32Level = 2;
			trRow.idType = eEntry.idType;
			trRow.idName = eEntry.idName;
			trRow.sEntry = I;
			trRow.bModified = bModified;
			m_vRows.push_back( trRow );
		}
		std::vector<CPeTable::MX_ROW> vRows;
		const COLORREF crModified = RGB( 0xC0, 0x5A, 0x0C );
		size_t sSelRow = SIZE_MAX;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			const MX_TREE_ROW & trRow = m_vRows[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.ui32Indent = trRow.ui32Level;
			rRow.ui8Expander = trRow.ui32Level == 2 ? CPeTable::MX_E_NONE : (trRow.bExpanded ? CPeTable::MX_E_EXPANDED : CPeTable::MX_E_COLLAPSED);
			CSecureWString swsText;
			wchar_t wcIcon = 0;
			switch ( trRow.ui32Level ) {
				case 0 : {
					swsText = CPeResources::TypeDisplayName( trRow.idType );
					wcIcon = TypeIcon( trRow.idType );
					break;
				}
				case 1 : {
					swsText = trRow.idName.Text();
					wcIcon = wchar_t( 0xE8B7 );
					break;
				}
				default : {
					swsText = LanguageLabel( vEntries[trRow.sEntry].ui16Lang );
					wcIcon = wchar_t( 0xE7C3 );
					if ( trRow.sEntry == m_sSelEntry ) { sSelRow = I; }
				}
			}
			if ( trRow.bModified ) { swsText += _DEC_WS_0FE6FF8B___; }
			rRow.vCells = { swsText, trRow.ui32Level == 2 ? CSecureWString() : CPeFormat::Dec( trRow.sCount ) };
			rRow.vIcons = { wcIcon, 0 };
			rRow.vColors = { trRow.bModified ? crModified : CLR_INVALID, Colors().crSubtle };
			if ( trRow.ui32Level == 2 && trRow.sEntry < vEntries.size() ) {
				const auto & eEntry = vEntries[trRow.sEntry];
				rRow.vNotes = { eEntry.ui32State == CPeResources::MX_S_ADDED ? _DEC_WS_CBBF90EB_added : (eEntry.ui32State == CPeResources::MX_S_MODIFIED ? _DEC_WS_5F6B6CAC_modified : CSecureWString()), CSecureWString() };
			}
			vRows.push_back( std::move( rRow ) );
		}
		m_ptTree->SetRows( vRows );
		m_ptTree->SetEmptyText( vEntries.empty() ? _DEC_WS_CF6ECEF4_The_file_has_no_resources_ : _DEC_WS_BE7FBCFE_No_resources_match_ );
		if ( sSelRow != SIZE_MAX ) { m_ptTree->SetSelectedId( uint32_t( sSelRow ), false ); }
		else { m_ptTree->SetSelectedId( 0xFFFFFFFF, false ); }
	}

	/**
	 * Selects an entry, expanding its type and name.
	 *
	 * \param _sEntry The entry.
	 **/
	void CPeResourcesPage::SelectEntry( size_t _sEntry ) {
		if ( _sEntry >= m_rResources.Entries().size() ) { return; }
		if ( m_ui32Editor != MX_E_NONE ) { CloseEditor(); }
		m_ui64SelKey = m_rResources.Entries()[_sEntry].ui64Key;
		m_sPreviewSel = SIZE_MAX;
		if ( !Matches( _sEntry ) ) {
			m_swsFilter.clear();
			m_ui32LangFilter = 0xFFFFFFFF;
			if ( m_pwFilter ) { ::SetWindowTextW( m_pwFilter->Wnd(), CSecureWString().c_str() ); }
			if ( m_pwLanguage ) { ::SendMessageW( m_pwLanguage->Wnd(), CB_SETCURSEL, 0, 0 ); }
		}
		m_sSelEntry = _sEntry;
		const auto & eSel = m_rResources.Entries()[_sEntry];
		auto fIdKey = []( const RID &_iId ) { return _iId.bName ? _DEC_WS_83C7E178_s_ + _iId.wsName : _DEC_WS_7CAB8D64_n_ + F::Dec( _iId.ui16Id ); };
		m_sExpanded.insert( _DEC_WS_BE047A60_T + fIdKey( eSel.idType ) );
		m_sExpanded.insert( _DEC_WS_4366831A_N + fIdKey( eSel.idType ) + _DEC_WS_8BB1D29A__ + fIdKey( eSel.idName ) );
		RebuildTree();
		UpdateInspector();
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Determines whether an entry passes the language filter and the filter text.
	 *
	 * \param _sEntry The entry.
	 * \return Returns true if the entry is shown.
	 **/
	bool CPeResourcesPage::Matches( size_t _sEntry ) {
		if ( _sEntry >= m_rResources.Entries().size() ) { return false; }
		const auto & eEntry = m_rResources.Entries()[_sEntry];
		if ( m_ui32LangFilter != 0xFFFFFFFF && eEntry.ui16Lang != m_ui32LangFilter ) { return false; }
		if ( m_swsFilter.empty() ) { return true; }
		auto aIt = m_mHay.find( eEntry.ui64Key );
		if ( aIt == m_mHay.end() || aIt->second.first != static_cast<const void *>(eEntry.spData.get()) ) {
			m_mHay[eEntry.ui64Key] = std::make_pair( static_cast<const void *>(eEntry.spData.get()), Haystack( _sEntry ) );
			aIt = m_mHay.find( eEntry.ui64Key );
		}
		return aIt->second.second.find( m_swsFilter ) != CSecureWString::npos;
	}

	/**
	 * Builds the searchable text of an entry (its identifiers, language, and decoded textual content).
	 *
	 * \param _sEntry The entry.
	 * \return Returns the lower-case text.
	 **/
	CSecureWString CPeResourcesPage::Haystack( size_t _sEntry ) const {
		const auto & eEntry = m_rResources.Entries()[_sEntry];
		CSecureWString swsHay;
		auto fAdd = [&]( const std::wstring &_wsText ) {
			if ( swsHay.size() > 0x400000 ) { return; }
			swsHay += _wsText;
			swsHay.push_back( L'\n' );
		};
		fAdd( CPeResources::TypeDisplayName( eEntry.idType ) );
		fAdd( CPeResources::TypeConstantName( eEntry.idType ) );
		fAdd( eEntry.idType.Text() );
		if ( !eEntry.idType.bName ) { fAdd( F::Dec( eEntry.idType.ui16Id ) ); }
		fAdd( eEntry.idName.Text() );
		fAdd( LanguageName( eEntry.ui16Lang ) );
		fAdd( F::Dec( eEntry.ui16Lang ) );
		fAdd( F::Hex( eEntry.ui16Lang, 4 ) );
		const std::vector<uint8_t> & vData = eEntry.Data();
		if ( vData.size() <= 16 * 1024 * 1024 ) {
			const uint16_t ui16Type = eEntry.idType.bName ? 0 : eEntry.idType.ui16Id;
			switch ( ui16Type ) {
				case F::MX_RT_STRING : {
					std::vector<std::wstring> vStrings;
					F::ParseStringBlock( vData, vStrings );
					for ( auto & aStr : vStrings ) { fAdd( aStr ); }
					break;
				}
				case F::MX_RT_VERSION : {
					F::MX_VERSION_NODE vnRoot;
					if ( F::ParseVersion( vData, vnRoot ) ) { fAdd( F::VersionReport( vnRoot ) ); }
					break;
				}
				case F::MX_RT_MESSAGETABLE : {
					std::vector<F::MX_MESSAGE> vMsgs;
					F::ParseMessageTable( vData, vMsgs );
					for ( auto & aMsg : vMsgs ) { fAdd( aMsg.wsText ); }
					break;
				}
				case F::MX_RT_MENU : {
					F::MX_MENU mMenu;
					F::ParseMenu( vData, mMenu );
					for ( auto & aItem : mMenu.vItems ) { fAdd( aItem.wsText ); }
					break;
				}
				case F::MX_RT_DIALOG : {
					F::MX_DIALOG dDialog;
					F::ParseDialog( vData, dDialog );
					fAdd( dDialog.wsTitle );
					for ( auto & aItem : dDialog.vItems ) { fAdd( F::SzOrOrdText( aItem.sooTitle ) ); }
					break;
				}
				case F::MX_RT_ACCELERATOR : {
					std::vector<F::MX_ACCEL> vAccels;
					F::ParseAccelerators( vData, vAccels );
					for ( auto & aAccel : vAccels ) { fAdd( F::AcceleratorText( aAccel ) ); }
					break;
				}
				case F::MX_RT_ICON : {}				MX_FALLTHROUGH
				case F::MX_RT_CURSOR : {}			MX_FALLTHROUGH
				case F::MX_RT_BITMAP : {}			MX_FALLTHROUGH
				case F::MX_RT_GROUP_ICON : {}		MX_FALLTHROUGH
				case F::MX_RT_GROUP_CURSOR : { break; }
				default : {
					const F::MX_DATA_FORMAT dfFormat = F::DetectFormat( vData );
					if ( F::IsTextFormat( dfFormat ) || ui16Type == F::MX_RT_MANIFEST || ui16Type == F::MX_RT_HTML ) {
						F::MX_TEXT_ENCODING teEnc;
						fAdd( F::DecodeText( vData, teEnc ) );
					}
				}
			}
		}
		CSecureWString swsLower = swsHay;
		Lower( swsLower );
		return swsLower;
	}

	/**
	 * Gets the image entry an icon or cursor group refers to.
	 *
	 * \param _sGroup The group entry.
	 * \param _geEntry The group directory entry.
	 * \return Returns the image entry, or SIZE_MAX.
	 **/
	size_t CPeResourcesPage::GroupImage( size_t _sGroup, const CPeResourceFormats::MX_GROUP_ENTRY &_geEntry ) const {
		if ( _sGroup >= m_rResources.Entries().size() ) { return SIZE_MAX; }
		const auto & eGroup = m_rResources.Entries()[_sGroup];
		const uint16_t ui16Image = IsType( eGroup.idType, F::MX_RT_GROUP_CURSOR ) ? F::MX_RT_CURSOR : F::MX_RT_ICON;
		return m_rResources.FindAnyLanguage( RID::Number( ui16Image ), RID::Number( _geEntry.ui16Id ), eGroup.ui16Lang );
	}

	/**
	 * Formats a type for display ("Icon Group (RT_GROUP_ICON)" or the identifier).
	 *
	 * \param _idType The type.
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::TypeLabel( const CPeResources::MX_ID &_idType ) {
		const std::wstring wsName = CPeResources::TypeDisplayName( _idType );
		const std::wstring wsConst = CPeResources::TypeConstantName( _idType );
		if ( wsName == wsConst ) { return wsName; }
		return wsName + _DEC_WS_E1E89EA7___ + wsConst + _DEC_WS_90B077E1__;
	}

	/**
	 * Gets the icon of a resource type.
	 *
	 * \param _idType The type.
	 * \return Returns the Segoe MDL2 Assets glyph.
	 **/
	wchar_t CPeResourcesPage::TypeIcon( const CPeResources::MX_ID &_idType ) {
		if ( _idType.bName ) { return wchar_t( 0xE74C ); }
		switch ( _idType.ui16Id ) {
			case F::MX_RT_CURSOR : {}			MX_FALLTHROUGH
			case F::MX_RT_GROUP_CURSOR : { return wchar_t( 0xE7C9 ); }
			case F::MX_RT_BITMAP : {}			MX_FALLTHROUGH
			case F::MX_RT_ICON : {}				MX_FALLTHROUGH
			case F::MX_RT_GROUP_ICON : { return wchar_t( 0xEB9F ); }
			case F::MX_RT_MENU : { return wchar_t( 0xE700 ); }
			case F::MX_RT_DIALOG : { return wchar_t( 0xE737 ); }
			case F::MX_RT_STRING : { return wchar_t( 0xE8D2 ); }
			case F::MX_RT_ACCELERATOR : { return wchar_t( 0xE765 ); }
			case F::MX_RT_RCDATA : { return wchar_t( 0xE943 ); }
			case F::MX_RT_MESSAGETABLE : { return wchar_t( 0xE8BD ); }
			case F::MX_RT_VERSION : { return wchar_t( 0xE946 ); }
			case F::MX_RT_MANIFEST : { return wchar_t( 0xE8A5 ); }
			default : { return wchar_t( 0xE74C ); }
		}
	}

	/**
	 * Formats a language for display ("English (United States) (1033)").
	 *
	 * \param _ui16Lang The language ID.
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::LanguageLabel( uint16_t _ui16Lang ) {
		return LanguageName( _ui16Lang ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( _ui16Lang ) + _DEC_WS_90B077E1__;
	}

	/**
	 * Formats a byte count with thousands separators ("4,264 B").
	 *
	 * \param _ui64Bytes The count.
	 * \return Returns the text.
	 **/
	CSecureWString CPeResourcesPage::BytesText( uint64_t _ui64Bytes ) {
		std::wstring wsDigits = F::Dec( _ui64Bytes );
		std::wstring wsOut;
		for ( size_t I = 0; I < wsDigits.size(); ++I ) {
			if ( I && (wsDigits.size() - I) % 3 == 0 ) { wsOut.push_back( L',' ); }
			wsOut.push_back( wsDigits[I] );
		}
		return wsOut + _DEC_WS_4C8F16E1__B;
	}

	/**
	 * Parses a language typed by the user (decimal, 0x hexadecimal, or the start of a drop-down entry).
	 *
	 * \param _wsText The text.
	 * \param _ui16Lang Receives the language ID.
	 * \return Returns false if the text is not a language ID.
	 **/
	bool CPeResourcesPage::ParseLanguage( const std::wstring &_wsText, uint16_t &_ui16Lang ) {
		std::wstring wsText = _wsText;
		const size_t sOpen = wsText.rfind( L'(' ), sClose = wsText.rfind( L')' );
		if ( sOpen != std::wstring::npos && sClose != std::wstring::npos && sClose > sOpen ) { wsText = wsText.substr( sOpen + 1, sClose - sOpen - 1 ); }
		while ( wsText.size() && wsText.back() == L' ' ) { wsText.pop_back(); }
		while ( wsText.size() && wsText[0] == L' ' ) { wsText.erase( wsText.begin() ); }
		if ( wsText.empty() ) { return false; }
		const bool bHex = wsText.size() > 2 && wsText[0] == L'0' && (wsText[1] == L'x' || wsText[1] == L'X');
		uint32_t ui32Val = 0;
		for ( size_t I = bHex ? 2 : 0; I < wsText.size(); ++I ) {
			const wchar_t wcChar = wsText[I];
			uint32_t ui32Digit;
			if ( wcChar >= L'0' && wcChar <= L'9' ) { ui32Digit = uint32_t( wcChar - L'0' ); }
			else if ( bHex && wcChar >= L'a' && wcChar <= L'f' ) { ui32Digit = uint32_t( wcChar - L'a' + 10 ); }
			else if ( bHex && wcChar >= L'A' && wcChar <= L'F' ) { ui32Digit = uint32_t( wcChar - L'A' + 10 ); }
			else { return false; }
			ui32Val = ui32Val * (bHex ? 16 : 10) + ui32Digit;
			if ( ui32Val > 0xFFFF ) { return false; }
		}
		_ui16Lang = uint16_t( ui32Val );
		return true;
	}

	/**
	 * Makes a resource identifier usable as a file or folder name.
	 *
	 * \param _wsName The name.
	 * \return Returns the sanitized name.
	 **/
	std::wstring CPeResourcesPage::SanitizeName( const std::wstring &_wsName ) {
		std::wstring wsOut;
		for ( wchar_t wcChar : _wsName ) {
			if ( wcChar < 0x20 || wcChar == L'<' || wcChar == L'>' || wcChar == L':' || wcChar == L'"' || wcChar == L'/' || wcChar == L'\\' || wcChar == L'|' || wcChar == L'?' || wcChar == L'*' ) { wsOut.push_back( L'_' ); }
			else { wsOut.push_back( wcChar ); }
			if ( wsOut.size() >= 96 ) { break; }
		}
		while ( wsOut.size() && (wsOut.back() == L'.' || wsOut.back() == L' ') ) { wsOut.back() = L'_'; }
		if ( wsOut.empty() ) { wsOut = _DEC_WS_29D6A3E8__.c_str(); }
		std::wstring wsUpper = wsOut.substr( 0, wsOut.find( L'.' ) );
		for ( auto & aChar : wsUpper ) {
			if ( aChar >= L'a' && aChar <= L'z' ) { aChar = wchar_t( aChar - L'a' + L'A' ); }
		}
		const bool bDevice = wsUpper == _DEC_WS_6B18D5D6_CON.c_str() || wsUpper == _DEC_WS_8A14A4E3_PRN.c_str() || wsUpper == _DEC_WS_2C654E32_AUX.c_str() || wsUpper == _DEC_WS_3DE3DD72_NUL.c_str() ||
			(wsUpper.size() == 4 && (wsUpper.compare( 0, 3, _DEC_WS_F211846C_COM.c_str() ) == 0 || wsUpper.compare( 0, 3, _DEC_WS_507C650F_LPT.c_str() ) == 0) && wsUpper[3] >= L'0' && wsUpper[3] <= L'9');
		if ( bDevice ) { wsOut.insert( wsOut.begin(), L'_' ); }
		return wsOut;
	}

	/**
	 * Reads a file.
	 *
	 * \param _wsPath The file.
	 * \param _vData Receives the bytes.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the file was read.
	 **/
	bool CPeResourcesPage::ReadFileBytes( const std::wstring &_wsPath, std::vector<uint8_t> &_vData, std::wstring &_wsError ) {
		_vData.clear();
		HANDLE hFile = ::CreateFileW( _wsPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile == INVALID_HANDLE_VALUE ) {
			_wsError = _DEC_WS_7B2E08AA_The_file_could_not_be_opened__ + _wsPath;
			return false;
		}
		LARGE_INTEGER liSize = {};
		bool bOk = ::GetFileSizeEx( hFile, &liSize ) != FALSE && liSize.QuadPart >= 0 && liSize.QuadPart <= 0x40000000LL;
		if ( !bOk ) { _wsError = _DEC_WS_4B24F79E_The_file_is_too_large__the_limit_is_1_GB___ + _wsPath; }
		else {
			try {
				_vData.resize( size_t( liSize.QuadPart ) );
			}
			catch ( ... ) {
				bOk = false;
				_wsError = _DEC_WS_D4A867D0_There_is_not_enough_memory_to_read_the_file_;
			}
			size_t sDone = 0;
			while ( bOk && sDone < _vData.size() ) {
				DWORD dwRead = 0;
				const DWORD dwWant = DWORD( std::min<size_t>( _vData.size() - sDone, 0x1000000 ) );
				if ( !::ReadFile( hFile, _vData.data() + sDone, dwWant, &dwRead, NULL ) || !dwRead ) {
					bOk = false;
					_wsError = _DEC_WS_202CF237_The_file_could_not_be_read__ + _wsPath;
				}
				sDone += dwRead;
			}
		}
		::CloseHandle( hFile );
		if ( !bOk ) { _vData.clear(); }
		return bOk;
	}

	/**
	 * Writes a file (replacing it).
	 *
	 * \param _wsPath The file.
	 * \param _vData The bytes.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the file was written.
	 **/
	bool CPeResourcesPage::WriteFileBytes( const std::wstring &_wsPath, const std::vector<uint8_t> &_vData, std::wstring &_wsError ) {
		HANDLE hFile = ::CreateFileW( _wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile == INVALID_HANDLE_VALUE ) {
			_wsError = _DEC_WS_B960CD31_The_file_could_not_be_created__ + _wsPath;
			return false;
		}
		bool bOk = true;
		size_t sDone = 0;
		while ( sDone < _vData.size() ) {
			DWORD dwWritten = 0;
			const DWORD dwWant = DWORD( std::min<size_t>( _vData.size() - sDone, 0x1000000 ) );
			if ( !::WriteFile( hFile, _vData.data() + sDone, dwWant, &dwWritten, NULL ) || !dwWritten ) {
				bOk = false;
				break;
			}
			sDone += dwWritten;
		}
		::CloseHandle( hFile );
		if ( !bOk ) {
			_wsError = _DEC_WS_6C6D758B_The_file_could_not_be_written_completely__ + _wsPath;
			::DeleteFileW( _wsPath.c_str() );
		}
		return bOk;
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _pwControl The control.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourcesPage::ControlText( const CWidget * _pwControl ) {
		std::wstring wsText;
		if ( !_pwControl || !_pwControl->Wnd() ) { return wsText; }
		const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
		if ( iLen <= 0 || iLen > 0x100000 ) { return wsText; }
		wsText.resize( size_t( iLen ) + 1 );
		const int iGot = ::GetWindowTextW( _pwControl->Wnd(), wsText.data(), iLen + 1 );
		wsText.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
		return wsText;
	}

	/**
	 * Gets the width of the content area.
	 *
	 * \return Returns the width of the content area.
	 **/
	int CPeResourcesPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 1800 ) );
	}

	/**
	 * Gets the top of the first card.
	 *
	 * \return Returns the top of the first card in content coordinates.
	 **/
	int CPeResourcesPage::HeaderBottom() {
		return Scale( 20 ) + FontHeight( MX_F_TITLE ) + Scale( 2 ) + FontHeight( MX_F_SMALL ) + Scale( 16 );
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CPeResourcesPage::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = _pwButton->GetTextW();
		int iW = Scale( 64 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Shows or hides a control.
	 *
	 * \param _pwControl The control.
	 * \param _bShow True to show it.
	 **/
	void CPeResourcesPage::Show( CWidget * _pwControl, bool _bShow ) {
		if ( !_pwControl || !_pwControl->Wnd() ) { return; }
		const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
		if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOW : SW_HIDE ); }
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeResourcesPage::CreateChildren() {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return false; }
		auto fNative = [&]( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx, bool _bVisible ) -> CWidget * {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = _wType;
			wlLayout.wId = _wId;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 10;
			wlLayout.dwHeight = 10;
			wlLayout.dwStyle = WS_CHILD | WS_TABSTOP | (_bVisible ? WS_VISIBLE : 0) | _dwStyle;
			wlLayout.dwStyleEx = _dwStyleEx;
			CWidget * pwRet = plmLayout->CreateWidget( plmLayout->FixLayout( wlLayout ), this, TRUE, NULL, 0 );
			if ( pwRet && pwRet->Wnd() ) { ::SendMessageW( pwRet->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_NORMAL )), FALSE ); }
			return pwRet;
		};
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText, bool _bVisible ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0, _bVisible );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};
		auto fAddItem = []( CWidget * _pwCombo, const CSecureWString &_swsText ) {
			::SendMessageW( _pwCombo->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_swsText.c_str()) );
		};
		const CSecureWString swsDots( 1, wchar_t( 0x2026 ) );

		m_pwFilter = fNative( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, true );
		if ( !m_pwFilter ) { return false; }
		{
			const CSecureWString swsCue = _DEC_WS_A1CB0E60_Filter_types__IDs__names__languages__and_text + swsDots;
			::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(swsCue.c_str()) );
		}
		m_pwLanguage = fNative( LSW_LT_COMBOBOX, MX_CI_LANGUAGE, CBS_DROPDOWNLIST | WS_VSCROLL, 0, true );
		if ( !m_pwLanguage ) { return false; }
		const CSecureWString swsTools[7] = { _DEC_WS_C5573507_Add + swsDots, _DEC_WS_C3201DD9_Replace + swsDots, _DEC_WS_F1E70842_Extract + swsDots, _DEC_WS_3DBE79B1_Delete + swsDots, _DEC_WS_99E9F8A2_Extract_All + swsDots, _DEC_WS_434214CC_Undo, _DEC_WS_CC67CEB2_Review_Changes + swsDots };
		for ( size_t I = 0; I < std::size( m_pwTools ); ++I ) {
			m_pwTools[I] = fButton( WORD( MX_CI_ADD + I ), swsTools[I], true );
			if ( !m_pwTools[I] ) { return false; }
		}

		m_pwPanelType = fNative( LSW_LT_COMBOBOX, MX_CI_PANEL_TYPE, CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 0, false );
		m_pwPanelFormat = fNative( LSW_LT_COMBOBOX, MX_CI_PANEL_FORMAT, CBS_DROPDOWNLIST | WS_VSCROLL, 0, false );
		m_pwPanelName = fNative( LSW_LT_EDIT, MX_CI_PANEL_NAME, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
		m_pwPanelLang = fNative( LSW_LT_COMBOBOX, MX_CI_PANEL_LANG, CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 0, false );
		m_pwPanelPath = fNative( LSW_LT_EDIT, MX_CI_PANEL_PATH, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
		m_pwPanelBrowse = fButton( MX_CI_PANEL_BROWSE, _DEC_WS_7B719F09_Browse + swsDots, false );
		m_pwPanelCancel = fButton( MX_CI_PANEL_CANCEL, _DEC_WS_51BAC044_Cancel, false );
		m_pwPanelOk = fButton( MX_CI_PANEL_OK, _DEC_WS_D736D92D_OK, false );
		m_pwPanelSave = fButton( MX_CI_PANEL_SAVE, _DEC_WS_CE389199_Save_Copy_As + swsDots, false );
		if ( !m_pwPanelType || !m_pwPanelFormat || !m_pwPanelName || !m_pwPanelLang || !m_pwPanelPath || !m_pwPanelBrowse || !m_pwPanelCancel || !m_pwPanelOk || !m_pwPanelSave ) { return false; }
		for ( uint16_t ui16Type : { F::MX_RT_CURSOR, F::MX_RT_BITMAP, F::MX_RT_ICON, F::MX_RT_MENU, F::MX_RT_DIALOG, F::MX_RT_STRING, F::MX_RT_ACCELERATOR, F::MX_RT_RCDATA,
			F::MX_RT_MESSAGETABLE, F::MX_RT_GROUP_CURSOR, F::MX_RT_GROUP_ICON, F::MX_RT_VERSION, F::MX_RT_MANIFEST } ) {
			fAddItem( m_pwPanelType, TypeLabel( RID::Number( ui16Type ) ) );
		}
		m_ptPanelTable = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_PANEL_TABLE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptPanelTable ) { return false; }
		::ShowWindow( m_ptPanelTable->Wnd(), SW_HIDE );
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 6 );
			const CSecureWString swsTitles[6] = { _DEC_WS_2CECF817_Type, _DEC_WS_0F97789B_Name___ID, _DEC_WS_2DAD13E3_Language, _DEC_WS_9B7024CE_Operation, _DEC_WS_66E7CA3F_Payload_Size, _DEC_WS_61C35160_Consequences };
			const int iWidths[6] = { 140, 90, 150, 80, 150, 260 };
			for ( size_t I = 0; I < 6; ++I ) {
				vColumns[I].swsTitle = swsTitles[I];
				vColumns[I].iWidth = iWidths[I];
				vColumns[I].bTextSort = true;
			}
			vColumns[5].bStretch = true;
			m_ptPanelTable->SetColumns( vColumns );
			m_ptPanelTable->SetEmptyText( _DEC_WS_2E94688C_No_pending_changes_ );
		}

		m_pwExpandAll = fButton( MX_CI_EXPAND_ALL, _DEC_WS_5399ED28_Expand_All, true );
		m_pwCollapseAll = fButton( MX_CI_COLLAPSE_ALL, _DEC_WS_FEE3E192_Collapse_All, true );
		if ( !m_pwExpandAll || !m_pwCollapseAll ) { return false; }
		m_ptTree = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_TREE, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptTree ) { return false; }
		{
			std::vector<CPeTable::MX_COLUMN> vColumns( 2 );
			vColumns[0].swsTitle = _DEC_WS_45E79640_Resource;
			vColumns[0].iWidth = 160;
			vColumns[0].bStretch = true;
			vColumns[1].swsTitle = _DEC_WS_E2458A59_Entries;
			vColumns[1].iWidth = 50;
			vColumns[1].bRight = true;
			m_ptTree->SetColumns( vColumns );
			m_ptTree->SetTree( true );
		}
		m_ptTree->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) >= m_vRows.size() ) { return; }
			try {
				const MX_TREE_ROW trRow = m_vRows[_ui32Id];
				if ( trRow.ui32Level == 2 ) {
					if ( m_ui32Editor != MX_E_NONE ) { CloseEditor(); }
					m_sSelEntry = trRow.sEntry;
					m_ui64SelKey = m_rResources.Entries()[trRow.sEntry].ui64Key;
					m_sPreviewSel = SIZE_MAX;
					UpdateInspector();
					UpdateButtons();
					Layout();
					if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
				}
				else {
					for ( size_t I = 0; I < m_rResources.Entries().size(); ++I ) {
						const auto & eEntry = m_rResources.Entries()[I];
						if ( eEntry.idType == trRow.idType && (trRow.ui32Level == 0 || eEntry.idName == trRow.idName) && Matches( I ) ) {
							SelectEntry( I );
							break;
						}
					}
				}
			}
			catch ( ... ) {}
		} );
		m_ptTree->SetOnToggle( [this]( uint32_t _ui32Id, bool _bExpand ) {
			if ( size_t( _ui32Id ) >= m_vRows.size() || m_vRows[_ui32Id].wsKey.empty() ) { return; }
			try {
				if ( _bExpand ) { m_sExpanded.insert( m_vRows[_ui32Id].wsKey ); }
				else { m_sExpanded.erase( m_vRows[_ui32Id].wsKey ); }
				RebuildTree();
				Layout();
			}
			catch ( ... ) {}
		} );

		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_763816AC_Preview, _DEC_WS_C89E3217_Properties, _DEC_WS_A483FDBF_Raw_Data } );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			try {
				UpdateInspector();
			}
			catch ( ... ) {}
			Layout();
		} );
		m_pwBackground = fNative( LSW_LT_COMBOBOX, MX_CI_BACKGROUND, CBS_DROPDOWNLIST | WS_VSCROLL, 0, false );
		m_pwZoom = fNative( LSW_LT_COMBOBOX, MX_CI_ZOOM, CBS_DROPDOWNLIST | WS_VSCROLL, 0, false );
		m_pwEdit = fButton( MX_CI_EDIT, _DEC_WS_21077124_Edit + swsDots, false );
		if ( !m_pwBackground || !m_pwZoom || !m_pwEdit ) { return false; }
		fAddItem( m_pwBackground, _DEC_WS_EFD740B9_Transparency );
		fAddItem( m_pwBackground, _DEC_WS_AADB73F3_Light );
		fAddItem( m_pwBackground, _DEC_WS_BB4E12C5_Dark );
		::SendMessageW( m_pwBackground->Wnd(), CB_SETCURSEL, m_ui32Background, 0 );
		fAddItem( m_pwZoom, _DEC_WS_68014DAB_Fit );
		fAddItem( m_pwZoom, _DEC_WS_D9FA47FC_100_ );
		fAddItem( m_pwZoom, _DEC_WS_CB4FE812_200_ );
		::SendMessageW( m_pwZoom->Wnd(), CB_SETCURSEL, m_ui32Zoom, 0 );

		m_prpPreview = new( std::nothrow ) CPeResourcePreview( ChildLayout( MX_CI_PREVIEW, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_prpPreview ) { return false; }
		m_prpPreview->SetOnSelect( [this]( size_t _sIndex ) {
			m_sPreviewSel = _sIndex;
			try {
				if ( m_ptDetail && m_bShowDetail ) {
					if ( m_prpPreview->Mode() == CPeResourcePreview::MX_M_MENU ) {
						size_t sCount = 0;
						for ( size_t I = 0; I < m_vDetailTargets.size(); ++I ) {
							if ( m_vDetailTargets[I] == SIZE_MAX - 1 && sCount++ == _sIndex ) {
								m_ptDetail->SetSelectedId( uint32_t( I ), false );
								break;
							}
						}
					}
					else { m_ptDetail->SetSelectedId( uint32_t( _sIndex ), false ); }
				}
				FillPreview( true );
			}
			catch ( ... ) {}
			::InvalidateRect( Wnd(), NULL, FALSE );
		} );
		m_prpHex = new( std::nothrow ) CPeResourcePreview( ChildLayout( MX_CI_HEX, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_prpHex ) { return false; }
		m_ptDetail = new( std::nothrow ) CPeTable( ChildLayout( MX_CI_DETAIL, WS_TABSTOP | WS_VSCROLL ), this );
		if ( !m_ptDetail ) { return false; }
		m_ptDetail->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( !m_prpPreview ) { return; }
			try {
				const uint32_t ui32Mode = m_prpPreview->Mode();
				if ( ui32Mode == CPeResourcePreview::MX_M_IMAGES || ui32Mode == CPeResourcePreview::MX_M_DIALOG ) {
					m_sPreviewSel = _ui32Id;
					m_prpPreview->SetSelected( _ui32Id );
				}
				else if ( ui32Mode == CPeResourcePreview::MX_M_MENU ) {
					size_t sTops = 0, sFound = SIZE_MAX;
					for ( size_t I = 0; I < m_vDetailTargets.size() && I <= size_t( _ui32Id ); ++I ) {
						if ( m_vDetailTargets[I] == SIZE_MAX - 1 ) { sFound = sTops++; }
					}
					if ( sFound != SIZE_MAX ) {
						m_sPreviewSel = sFound;
						m_prpPreview->SetSelected( sFound );
					}
				}
				FillPreview( true );
				::InvalidateRect( Wnd(), NULL, FALSE );
			}
			catch ( ... ) {}
		} );
		m_ptDetail->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( size_t( _ui32Id ) < m_vDetailTargets.size() && m_vDetailTargets[_ui32Id] < m_rResources.Entries().size() ) {
				try {
					SelectEntry( m_vDetailTargets[_ui32Id] );
				}
				catch ( ... ) {}
			}
		} );
		m_ppgProperties = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_PROPERTIES ), this );
		if ( !m_ppgProperties ) { return false; }
		m_pwStructure = fButton( MX_CI_STRUCTURE, _DEC_WS_EDF0B549_Structure, true );
		m_pwOpenInHex = fButton( MX_CI_OPEN_IN_HEX, _DEC_WS_554014B7_Open_in_Hex, true );
		if ( !m_pwStructure || !m_pwOpenInHex ) { return false; }

		m_pwEditorText = fNative( LSW_LT_EDIT, MX_CI_EDITOR_TEXT, ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_HSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
		m_pwEditorCheck = fNative( LSW_LT_CHECK, MX_CI_EDITOR_CHECK, BS_AUTOCHECKBOX, 0, false );
		m_pwEditorCancel = fButton( MX_CI_EDITOR_CANCEL, _DEC_WS_51BAC044_Cancel, false );
		m_pwEditorStage = fButton( MX_CI_EDITOR_STAGE, _DEC_WS_D70D0A7F_Stage_Edit, false );
		if ( !m_pwEditorText || !m_pwEditorCheck || !m_pwEditorCancel || !m_pwEditorStage ) { return false; }
		::SendMessageW( m_pwEditorText->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_MONO )), FALSE );
		::SendMessageW( m_pwEditorText->Wnd(), EM_SETLIMITTEXT, 0x400000, 0 );
		for ( size_t I = 0; I < MX_EDIT_POOL; ++I ) {
			m_pwEditorEdits[I] = fNative( LSW_LT_EDIT, WORD( MX_CI_EDITOR_EDIT0 + I ), ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE, false );
			if ( !m_pwEditorEdits[I] ) { return false; }
			::SendMessageW( m_pwEditorEdits[I]->Wnd(), EM_SETLIMITTEXT, 0x10000, 0 );
		}
		return true;
	}

	/**
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeResourcesPage::Layout() {
		if ( !m_ptTree || !m_ptsTabs || !m_prpPreview || !m_prpHex || !m_ptDetail || !m_ppgProperties || !m_pwFilter || !m_pwLanguage || !m_ptPanelTable ) { return; }
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iGap = Scale( 14 );
		const int iDrop = Scale( 220 );
		m_iCtrlH = std::max( Scale( 26 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		const int iRowGap = Scale( 8 );
		m_vLabels.clear();
		int iY = HeaderBottom();

		HDWP hDwp = ::BeginDeferWindowPos( 80 );
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iTop, int _iW, int _iH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const int iScreenY = _iTop - m_iScrollY;
			if ( hDwp ) {
				hDwp = ::DeferWindowPos( hDwp, _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE );
			}
			else { ::SetWindowPos( _pwControl->Wnd(), NULL, _iX, iScreenY, std::max( _iW, 0 ), std::max( _iH, 0 ), SWP_NOZORDER | SWP_NOACTIVATE ); }
		};
		auto fLabelW = [&]( const CSecureWString &_swsText ) {
			int iW = 0;
			HDC hDc = ::GetDC( Wnd() );
			if ( hDc ) {
				iW = TextWidth( hDc, _swsText.c_str(), MX_F_NORMAL );
				::ReleaseDC( Wnd(), hDc );
			}
			return iW;
		};
		auto fLabel = [&]( int _iX, int _iTop, const CSecureWString &_swsText ) {
			POINT pPt = { _iX, _iTop };
			m_vLabels.emplace_back( pPt, _swsText );
		};

		{
			const int iRow1 = iY + iPad;
			const int iRow2 = iRow1 + m_iCtrlH + iRowGap;
			const int iRight = iMargin + iWidth - iPad;
			int iR = iRight;
			for ( int I = 1; I >= 0; --I ) {
				const int iW = ButtonWidth( m_pwTools[I] );
				fPlace( m_pwTools[I], iR - iW, iRow1, iW, m_iCtrlH );
				iR -= iW + Scale( 6 );
			}
			iR -= Scale( 8 );
			const int iLangW = Scale( 200 );
			fPlace( m_pwLanguage, iR - iLangW, iRow1, iLangW, iDrop );
			iR -= iLangW + Scale( 8 );
			const CSecureWString swsLang = _DEC_WS_2DAD13E3_Language;
			const int iLangLabelW = fLabelW( swsLang );
			fLabel( iR - iLangLabelW, iRow1, swsLang );
			iR -= iLangLabelW + Scale( 14 );
			fPlace( m_pwFilter, iMargin + iPad, iRow1, std::max( iR - (iMargin + iPad), Scale( 100 ) ), m_iCtrlH );
			int iX = iMargin + iPad;
			for ( size_t I = 2; I < std::size( m_pwTools ); ++I ) {
				const int iW = ButtonWidth( m_pwTools[I] );
				fPlace( m_pwTools[I], iX, iRow2, iW, m_iCtrlH );
				iX += iW + Scale( 6 );
				if ( I == 3 ) { iX += Scale( 12 ); }
			}
			m_rToolbarCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iRow2 + m_iCtrlH + iPad );
			iY = m_rToolbarCard.bottom + iGap;
		}

		const bool bPanel = m_ui32Panel != MX_P_NONE;
		Show( m_pwPanelType, m_ui32Panel == MX_P_ADD );
		Show( m_pwPanelName, m_ui32Panel == MX_P_ADD );
		Show( m_pwPanelLang, m_ui32Panel == MX_P_ADD );
		Show( m_pwPanelFormat, m_ui32Panel == MX_P_EXTRACT || m_ui32Panel == MX_P_EXTRACT_ALL );
		const bool bPath = m_ui32Panel == MX_P_ADD || m_ui32Panel == MX_P_REPLACE || m_ui32Panel == MX_P_EXTRACT || m_ui32Panel == MX_P_EXTRACT_ALL;
		Show( m_pwPanelPath, bPath );
		Show( m_pwPanelBrowse, bPath );
		Show( m_pwPanelCancel, bPanel );
		Show( m_pwPanelOk, bPanel && m_ui32Panel != MX_P_REVIEW );
		Show( m_pwPanelSave, m_ui32Panel == MX_P_REVIEW );
		Show( m_ptPanelTable, m_ui32Panel == MX_P_REVIEW );
		m_iReviewY = 0;
		if ( bPanel ) {
			const int iTop = iY;
			int iPY = iTop + iPad + FontHeight( MX_F_BOLD ) + Scale( 10 );
			const int iLabelW = Scale( 110 );
			const int iFieldX = iMargin + iPad + iLabelW;
			const int iFieldW = iWidth - iPad * 2 - iLabelW;
			const int iBrowseW = ButtonWidth( m_pwPanelBrowse );
			switch ( m_ui32Panel ) {
				case MX_P_ADD : {
					const int iHalf = (iFieldW - Scale( 16 )) / 2;
					fLabel( iMargin + iPad, iPY, _DEC_WS_2CECF817_Type );
					fPlace( m_pwPanelType, iFieldX, iPY, iHalf, iDrop );
					fLabel( iFieldX + iHalf + Scale( 16 ), iPY, _DEC_WS_0F3EA632_Name_or_ID );
					const int iNameX = iFieldX + iHalf + Scale( 16 ) + Scale( 90 );
					fPlace( m_pwPanelName, iNameX, iPY, iMargin + iWidth - iPad - iNameX, m_iCtrlH );
					iPY += m_iCtrlH + iRowGap;
					fLabel( iMargin + iPad, iPY, _DEC_WS_2DAD13E3_Language );
					fPlace( m_pwPanelLang, iFieldX, iPY, iHalf, iDrop );
					iPY += m_iCtrlH + iRowGap;
					fLabel( iMargin + iPad, iPY, _DEC_WS_58267A45_Source );
					fPlace( m_pwPanelPath, iFieldX, iPY, iFieldW - iBrowseW - Scale( 8 ), m_iCtrlH );
					fPlace( m_pwPanelBrowse, iMargin + iWidth - iPad - iBrowseW, iPY, iBrowseW, m_iCtrlH );
					iPY += m_iCtrlH + iRowGap;
					break;
				}
				case MX_P_REPLACE : {
					fLabel( iMargin + iPad, iPY, _DEC_WS_58267A45_Source );
					fPlace( m_pwPanelPath, iFieldX, iPY, iFieldW - iBrowseW - Scale( 8 ), m_iCtrlH );
					fPlace( m_pwPanelBrowse, iMargin + iWidth - iPad - iBrowseW, iPY, iBrowseW, m_iCtrlH );
					iPY += m_iCtrlH + iRowGap;
					break;
				}
				case MX_P_EXTRACT : {}		MX_FALLTHROUGH
				case MX_P_EXTRACT_ALL : {
					fLabel( iMargin + iPad, iPY, _DEC_WS_A495A637_Output_Format );
					fPlace( m_pwPanelFormat, iFieldX, iPY, std::min( iFieldW, Scale( 320 ) ), iDrop );
					iPY += m_iCtrlH + iRowGap;
					fLabel( iMargin + iPad, iPY, m_ui32Panel == MX_P_EXTRACT ? _DEC_WS_B85AB17D_Destination : _DEC_WS_EB0E0CFB_Folder );
					fPlace( m_pwPanelPath, iFieldX, iPY, iFieldW - iBrowseW - Scale( 8 ), m_iCtrlH );
					fPlace( m_pwPanelBrowse, iMargin + iWidth - iPad - iBrowseW, iPY, iBrowseW, m_iCtrlH );
					iPY += m_iCtrlH + iRowGap;
					break;
				}
				case MX_P_REVIEW : {
					const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptPanelTable->RowCount(), 3, 12 ) );
					fPlace( m_ptPanelTable, iMargin + iPad, iPY, iWidth - iPad * 2, iTableH );
					iPY += iTableH + Scale( 10 );
					m_iReviewY = iPY;
					iPY += int( m_vReviewLines.size() ) * (FontHeight( MX_F_NORMAL ) + Scale( 4 )) + Scale( 4 );
					break;
				}
				default : {}
			}
			m_iPanelMsgY = iPY;
			int iMsgH = 0;
			if ( m_swsPanelMessage.size() ) {
				HDC hDc = ::GetDC( Wnd() );
				if ( hDc ) {
					LSW_SELECTOBJECT soFont( hDc, Font( MX_F_NORMAL ) );
					RECT rCalc = { 0, 0, iWidth - iPad * 2, 0 };
					::DrawTextW( hDc, m_swsPanelMessage.c_str(), -1, &rCalc, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX );
					iMsgH = std::min<int>( rCalc.bottom - rCalc.top, FontHeight( MX_F_NORMAL ) * 12 ) + Scale( 8 );
					::ReleaseDC( Wnd(), hDc );
				}
			}
			iPY += iMsgH;
			const int iOkW = ButtonWidth( m_ui32Panel == MX_P_REVIEW ? m_pwPanelSave : m_pwPanelOk );
			const int iCancelW = ButtonWidth( m_pwPanelCancel );
			const int iRight = iMargin + iWidth - iPad;
			fPlace( m_ui32Panel == MX_P_REVIEW ? m_pwPanelSave : m_pwPanelOk, iRight - iOkW, iPY, iOkW, m_iCtrlH );
			fPlace( m_pwPanelCancel, iRight - iOkW - Scale( 8 ) - iCancelW, iPY, iCancelW, m_iCtrlH );
			m_rPanelCard = LSW_RECT( iMargin, iTop, iMargin + iWidth, iPY + m_iCtrlH + iPad );
			iY = m_rPanelCard.bottom + iGap;
		}
		else { m_rPanelCard = LSW_RECT( 0, 0, 0, 0 ); }

		const bool bStacked = iWidth < Scale( 760 );
		const int iTreeW = bStacked ? iWidth : std::clamp( iWidth * 32 / 100, Scale( 240 ), Scale( 380 ) );
		const int iInspX = bStacked ? iMargin : iMargin + iTreeW + iGap;
		const int iInspW = bStacked ? iWidth : iWidth - iTreeW - iGap;
		const int iInspInner = iInspW - iPad * 2;
		const int iBodyTop = iY;
		const int iTreeHeadH = FontHeight( MX_F_BOLD ) + Scale( 12 );
		const int iTreeButtonsH = m_iCtrlH + Scale( 8 );
		const int iFootH = FontHeight( MX_F_SMALL ) + Scale( 14 );
		int iTreeTable = CPeTable::HeightForRows( std::clamp<size_t>( m_vRows.size(), 8, 18 ) );
		const int iBase = bStacked ? iBodyTop + iTreeHeadH + iTreeButtonsH + iTreeTable + iFootH + iGap : iBodyTop;

		int iInspBottom = 0;
		{
			int iIY = iBase + iPad;
			m_iInspHeadY = iIY;
			iIY += FontHeight( MX_F_BOLD ) + Scale( 6 ) + FontHeight( MX_F_SMALL ) + Scale( 10 );
			fPlace( m_ptsTabs, iInspX + iPad, iIY, iInspInner, CPeTabStrip::PreferredHeight() );
			iIY += CPeTabStrip::PreferredHeight() + Scale( 10 );
			const size_t sTab = m_ptsTabs->Selected();
			const bool bSel = m_sSelEntry < m_rResources.Entries().size();
			const bool bEditing = m_ui32Editor != MX_E_NONE;
			const bool bPreviewTab = sTab == MX_IT_PREVIEW && bSel;
			const bool bShowOptions = bPreviewTab && !bEditing && m_bShowImageOptions;
			const bool bShowEdit = bPreviewTab && !bEditing && m_bEditable;
			Show( m_pwBackground, bShowOptions );
			Show( m_pwZoom, bShowOptions );
			Show( m_pwEdit, bShowEdit );
			Show( m_prpPreview, bPreviewTab && !bEditing && m_bShowPreview );
			Show( m_ptDetail, bPreviewTab && !bEditing && m_bShowDetail );
			Show( m_ppgProperties, bSel && ((bPreviewTab && !bEditing && m_bShowGrid) || sTab == MX_IT_PROPERTIES) );
			Show( m_prpHex, bSel && sTab == MX_IT_RAW );
			Show( m_pwEditorText, bPreviewTab && m_ui32Editor == MX_E_MANIFEST );
			Show( m_pwEditorCheck, bPreviewTab && (m_ui32Editor == MX_E_MANIFEST || m_ui32Editor == MX_E_VERSION) );
			Show( m_pwEditorCancel, bPreviewTab && bEditing );
			Show( m_pwEditorStage, bPreviewTab && bEditing );
			const size_t sEdits = bPreviewTab && (m_ui32Editor == MX_E_STRINGS || m_ui32Editor == MX_E_VERSION) ? std::min<size_t>( m_vEditorLabels.size(), MX_EDIT_POOL ) : 0;
			for ( size_t I = 0; I < MX_EDIT_POOL; ++I ) { Show( m_pwEditorEdits[I], I < sEdits ); }
			m_iPreviewTitleY = m_iDetailHeadY = m_iPreviewNoteY = m_iRawHeadY = m_iEditorMsgY = 0;
			if ( bPreviewTab ) {
				m_iPreviewTitleY = iIY;
				iIY += FontHeight( MX_F_BOLD ) + Scale( 8 );
				if ( bShowOptions || bShowEdit ) {
					int iOX = iInspX + iPad;
					if ( bShowOptions ) {
						const CSecureWString swsBg = _DEC_WS_F335B780_Background, swsZoom = _DEC_WS_1719D64A_Zoom;
						const int iBgW = fLabelW( swsBg );
						fLabel( iOX, iIY, swsBg );
						iOX += iBgW + Scale( 8 );
						fPlace( m_pwBackground, iOX, iIY, Scale( 130 ), iDrop );
						iOX += Scale( 130 ) + Scale( 16 );
						const int iZoomW = fLabelW( swsZoom );
						fLabel( iOX, iIY, swsZoom );
						iOX += iZoomW + Scale( 8 );
						fPlace( m_pwZoom, iOX, iIY, Scale( 90 ), iDrop );
					}
					if ( bShowEdit ) {
						const int iEditW = ButtonWidth( m_pwEdit );
						fPlace( m_pwEdit, iInspX + iInspW - iPad - iEditW, iIY, iEditW, m_iCtrlH );
					}
					iIY += m_iCtrlH + Scale( 10 );
				}
				if ( bEditing ) {
					const int iLabelW = std::min( Scale( 170 ), iInspInner / 3 );
					const int iEditH = m_iCtrlH;
					if ( m_ui32Editor == MX_E_MANIFEST ) {
						const int iTextH = Scale( 320 );
						fPlace( m_pwEditorText, iInspX + iPad, iIY, iInspInner, iTextH );
						iIY += iTextH + Scale( 8 );
						fPlace( m_pwEditorCheck, iInspX + iPad, iIY, iInspInner, iEditH );
						iIY += iEditH + Scale( 8 );
					}
					else {
						for ( size_t I = 0; I < sEdits; ++I ) {
							fLabel( iInspX + iPad, iIY, m_vEditorLabels[I] );
							fPlace( m_pwEditorEdits[I], iInspX + iPad + iLabelW, iIY, iInspInner - iLabelW, iEditH );
							iIY += iEditH + Scale( 4 );
						}
						if ( m_ui32Editor == MX_E_VERSION ) {
							iIY += Scale( 4 );
							fPlace( m_pwEditorCheck, iInspX + iPad, iIY, iInspInner, iEditH );
							iIY += iEditH + Scale( 4 );
						}
					}
					if ( m_swsEditorMessage.size() ) {
						m_iEditorMsgY = iIY;
						iIY += FontHeight( MX_F_NORMAL ) * 2 + Scale( 8 );
					}
					const int iStageW = ButtonWidth( m_pwEditorStage ), iCancelW = ButtonWidth( m_pwEditorCancel );
					fPlace( m_pwEditorStage, iInspX + iInspW - iPad - iStageW, iIY, iStageW, m_iCtrlH );
					fPlace( m_pwEditorCancel, iInspX + iInspW - iPad - iStageW - Scale( 8 ) - iCancelW, iIY, iCancelW, m_iCtrlH );
					iIY += m_iCtrlH + Scale( 10 );
				}
				else {
					if ( m_bShowPreview ) {
						int iPrevH = m_prpPreview->ScrollsInside() ? std::min<int>( int( m_prpPreview->LineCount() ), 22 ) * (FontHeight( MX_F_MONO ) + Scale( 3 )) + Scale( 14 ) :
							m_prpPreview->PreferredHeight( iInspInner );
						iPrevH = std::clamp( iPrevH, Scale( 60 ), Scale( 2400 ) );
						fPlace( m_prpPreview, iInspX + iPad, iIY, iInspInner, iPrevH );
						iIY += iPrevH + Scale( 6 );
						if ( m_swsPreviewNote.size() && !m_bShowDetail ) {
							m_iPreviewNoteY = iIY;
							iIY += FontHeight( MX_F_SMALL ) + Scale( 8 );
						}
					}
					if ( m_bShowDetail ) {
						if ( m_swsDetailTitle.size() ) {
							m_iDetailHeadY = iIY;
							iIY += FontHeight( MX_F_BOLD ) + Scale( 8 );
						}
						const int iTableH = CPeTable::HeightForRows( std::clamp<size_t>( m_ptDetail->RowCount(), 3, 16 ) );
						fPlace( m_ptDetail, iInspX + iPad, iIY, iInspInner, iTableH );
						iIY += iTableH + Scale( 6 );
						if ( m_swsPreviewNote.size() ) {
							m_iPreviewNoteY = iIY;
							iIY += FontHeight( MX_F_SMALL ) + Scale( 8 );
						}
					}
					if ( m_bShowGrid ) {
						const int iGridH = std::max( m_ppgProperties->PreferredHeight( iInspInner ), Scale( 24 ) );
						fPlace( m_ppgProperties, iInspX + iPad, iIY, iInspInner, iGridH );
						iIY += iGridH + Scale( 8 );
					}
				}
			}
			else if ( bSel && sTab == MX_IT_PROPERTIES ) {
				const int iGridH = std::max( m_ppgProperties->PreferredHeight( iInspInner ), Scale( 24 ) );
				fPlace( m_ppgProperties, iInspX + iPad, iIY, iInspInner, iGridH );
				iIY += iGridH + Scale( 8 );
			}
			else if ( bSel && sTab == MX_IT_RAW ) {
				m_iRawHeadY = iIY;
				iIY += FontHeight( MX_F_BOLD ) + Scale( 8 );
				const int iHexH = std::clamp<int>( int( m_prpHex->LineCount() ), 4, 24 ) * (FontHeight( MX_F_MONO ) + Scale( 3 )) + Scale( 14 );
				fPlace( m_prpHex, iInspX + iPad, iIY, iInspInner, iHexH );
				iIY += iHexH + Scale( 8 );
			}
			else if ( !bSel ) { iIY += FontHeight( MX_F_NORMAL ) * 3; }
			iIY += Scale( 4 );
			const int iStructW = ButtonWidth( m_pwStructure ), iHexW = ButtonWidth( m_pwOpenInHex );
			fPlace( m_pwStructure, iInspX + iPad, iIY, iStructW, m_iCtrlH );
			fPlace( m_pwOpenInHex, iInspX + iPad + iStructW + Scale( 8 ), iIY, iHexW, m_iCtrlH );
			iIY += m_iCtrlH + Scale( 6 );
			m_iMappingY = iIY;
			iIY += FontHeight( MX_F_MONO ) + iPad;
			iInspBottom = iIY - iBase;
		}

		if ( !bStacked ) {
			iTreeTable = std::max( CPeTable::HeightForRows( 14 ), iInspBottom - iTreeHeadH - iTreeButtonsH - iFootH );
			iTreeTable = std::min( iTreeTable, CPeTable::HeightForRows( 60 ) );
		}
		const int iTreeCardH = iTreeHeadH + iTreeButtonsH + iTreeTable + iFootH;
		{
			const int iTop = iBodyTop;
			int iTY = iTop + iTreeHeadH;
			const int iExpW = ButtonWidth( m_pwExpandAll ), iColW = ButtonWidth( m_pwCollapseAll );
			fPlace( m_pwExpandAll, iMargin + iPad, iTY, iExpW, m_iCtrlH );
			fPlace( m_pwCollapseAll, iMargin + iPad + iExpW + Scale( 6 ), iTY, iColW, m_iCtrlH );
			iTY += iTreeButtonsH;
			fPlace( m_ptTree, iMargin + 1, iTY, iTreeW - 2, iTreeTable );
			m_iTreeFootY = iTY + iTreeTable;
			m_rTreeCard = LSW_RECT( iMargin, iTop, iMargin + iTreeW, iTop + iTreeCardH );
		}
		if ( bStacked ) {
			m_rInspectorCard = LSW_RECT( iInspX, iBase, iInspX + iInspW, iBase + iInspBottom );
			iY = m_rInspectorCard.bottom + iMargin;
		}
		else {
			m_rInspectorCard = LSW_RECT( iInspX, iBodyTop, iInspX + iInspW, iBodyTop + std::max( iInspBottom, iTreeCardH ) );
			m_rTreeCard.bottom = std::max( m_rTreeCard.bottom, m_rInspectorCard.bottom );
			iY = std::max( m_rTreeCard.bottom, m_rInspectorCard.bottom ) + iMargin;
		}
		if ( hDwp ) { ::EndDeferWindowPos( hDwp ); }
		if ( iY != m_iContentH ) { SetContentHeight( iY ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Enables and disables the toolbar and inspector buttons.
	 **/
	void CPeResourcesPage::UpdateButtons() {
		const bool bSel = m_sSelEntry < m_rResources.Entries().size();
		const CPeResources::MX_ENTRY * peEntry = bSel ? &m_rResources.Entries()[m_sSelEntry] : nullptr;
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		fEnable( m_pwTools[0], m_ppoPeObject != nullptr );
		fEnable( m_pwTools[1], bSel && peEntry->bReadable );
		fEnable( m_pwTools[2], bSel );
		fEnable( m_pwTools[3], bSel );
		fEnable( m_pwTools[4], m_rResources.Entries().size() != 0 );
		fEnable( m_pwTools[5], m_rResources.CanUndo() );
		fEnable( m_pwTools[6], m_ppoPeObject != nullptr );
		fEnable( m_pwStructure, bSel && peEntry->bInFile && peEntry->bEntryOffset );
		fEnable( m_pwOpenInHex, bSel && peEntry->bInFile && peEntry->ui32State == CPeResources::MX_S_ORIGINAL && peEntry->bFileOffset && peEntry->bReadable && peEntry->Data().size() );
		fEnable( m_pwEdit, bSel && peEntry->bReadable );
		const bool bTreeOps = m_swsFilter.empty() && m_ui32LangFilter == 0xFFFFFFFF;
		fEnable( m_pwExpandAll, bTreeOps );
		fEnable( m_pwCollapseAll, bTreeOps );
	}

	/**
	 * Draws the control.
	 **/
	void CPeResourcesPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		int iY = Scale( 20 ) - m_iScrollY;
		LSW_RECT rTitle( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_6D97690D_Resources;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
		const int iTitleW = TextWidth( _hDc, swsTitle.c_str(), MX_F_TITLE );
		{
			const CSecureWString swsDir = m_rResources.DirectoryRva() ? (_DEC_WS_39CBF759_Directory_RVA__ + CPeFormat::Hex( m_rResources.DirectoryRva(), 8 )) : _DEC_WS_9DDD74FF_No_resource_directory;
			LSW_RECT rNote( rTitle.left + iTitleW + Scale( 16 ), rTitle.top, rTitle.right, rTitle.bottom );
			Text( _hDc, swsDir.c_str(), rNote, MX_F_MONO, cColors.crSubtle, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
		}
		iY = rTitle.bottom + Scale( 2 );
		LSW_RECT rSub( iMargin, iY, iMargin + iWidth, iY + FontHeight( MX_F_SMALL ) );
		Text( _hDc, m_swsSubtitle.c_str(), rSub, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );

		auto fCard = [&]( const LSW_RECT &_rCard, COLORREF _crFill ) {
			if ( _rCard.right <= _rCard.left ) { return; }
			LSW_RECT rCard( _rCard.left, _rCard.top - m_iScrollY, _rCard.right, _rCard.bottom - m_iScrollY );
			if ( rCard.bottom < _rClient.top || rCard.top > _rClient.bottom ) { return; }
			FillRoundRect( _hDc, rCard, Scale( 6 ), _crFill, cColors.crBorder, true );
		};
		fCard( m_rToolbarCard, cColors.crBack );
		if ( m_ui32Panel != MX_P_NONE ) { fCard( m_rPanelCard, Blend( cColors.crBack, cColors.crAccent, 0.03 ) ); }
		fCard( m_rTreeCard, cColors.crBack );
		fCard( m_rInspectorCard, cColors.crBack );

		for ( auto & aLabel : m_vLabels ) {
			const int iTop = aLabel.first.y - m_iScrollY;
			LSW_RECT rLabel( aLabel.first.x, iTop, aLabel.first.x + Scale( 240 ), iTop + m_iCtrlH );
			Text( _hDc, aLabel.second.c_str(), rLabel, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}

		{
			const size_t sChanges = m_rResources.Changes().size();
			CSecureWString swsPending = sChanges ? (CPeFormat::Dec( sChanges ) + (sChanges == 1 ? _DEC_WS_DA9E07EC__pending_change : _DEC_WS_B268FF5F__pending_changes)) : _DEC_WS_2F0F7D75_No_pending_changes;
			if ( m_rResources.CanUndo() ) { swsPending += CPeFormat::Dot() + _DEC_WS_228BE333_Undo__ + m_rResources.UndoLabel(); }
			const int iRow2 = m_rToolbarCard.top + iPad + m_iCtrlH + Scale( 8 ) - m_iScrollY;
			int iLeft = iMargin + iPad;
			for ( size_t I = 2; I < std::size( m_pwTools ); ++I ) { iLeft += ButtonWidth( m_pwTools[I] ) + Scale( 6 ); }
			LSW_RECT rPending( iLeft + Scale( 24 ), iRow2, m_rToolbarCard.right - iPad, iRow2 + m_iCtrlH );
			Text( _hDc, swsPending.c_str(), rPending, MX_F_NORMAL, sChanges ? RGB( 0xC0, 0x5A, 0x0C ) : cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}

		if ( m_ui32Panel != MX_P_NONE ) {
			const int iTop = m_rPanelCard.top + iPad - m_iScrollY;
			LSW_RECT rHead( m_rPanelCard.left + iPad, iTop, m_rPanelCard.right - iPad, iTop + FontHeight( MX_F_BOLD ) );
			CSecureWString swsHead;
			const CPeResources::MX_ENTRY * peSel = m_sSelEntry < m_rResources.Entries().size() ? &m_rResources.Entries()[m_sSelEntry] : nullptr;
			const CSecureWString swsSel = peSel ? (CPeResources::TypeConstantName( peSel->idType ) + _DEC_WS_E96CCF45__ + peSel->idName.Text() + _DEC_WS_E1E89EA7___ + LanguageLabel( peSel->ui16Lang ) + _DEC_WS_90B077E1__) : CSecureWString();
			switch ( m_ui32Panel ) {
				case MX_P_ADD : { swsHead = _DEC_WS_4A26B7CA_Add_Resource; break; }
				case MX_P_REPLACE : { swsHead = _DEC_WS_16A08528_Replace_ + swsSel; break; }
				case MX_P_EXTRACT : { swsHead = _DEC_WS_714F08F1_Extract_ + swsSel; break; }
				case MX_P_EXTRACT_ALL : { swsHead = _DEC_WS_6247868A_Extract_All_Resources__ + CPeFormat::Dec( m_rResources.Entries().size() ) + _DEC_WS_7ED18F93__entries__including_those_hidden_by_the_filters_; break; }
				case MX_P_DELETE : { swsHead = _DEC_WS_5537F226_Delete_ + swsSel; break; }
				case MX_P_REVIEW : { swsHead = _DEC_WS_AB589761_Review_Pending_Changes; break; }
				default : {}
			}
			Text( _hDc, swsHead.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS );
			if ( m_iReviewY && m_ui32Panel == MX_P_REVIEW ) {
				int iLY = m_iReviewY - m_iScrollY;
				for ( auto & aLine : m_vReviewLines ) {
					LSW_RECT rLine( m_rPanelCard.left + iPad, iLY, m_rPanelCard.right - iPad, iLY + FontHeight( MX_F_NORMAL ) + Scale( 4 ) );
					Text( _hDc, aLine.c_str(), rLine, MX_F_NORMAL, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
					iLY += FontHeight( MX_F_NORMAL ) + Scale( 4 );
				}
			}
			if ( m_swsPanelMessage.size() ) {
				LSW_RECT rMsg( m_rPanelCard.left + iPad, m_iPanelMsgY - m_iScrollY, m_rPanelCard.right - iPad, m_rPanelCard.bottom - m_iCtrlH - iPad - m_iScrollY );
				Text( _hDc, m_swsPanelMessage.c_str(), rMsg, MX_F_NORMAL, m_bPanelError ? RGB( 0xC4, 0x2B, 0x1C ) : cColors.crText, DT_LEFT | DT_TOP | DT_WORDBREAK );
			}
		}

		{
			const int iTop = m_rTreeCard.top - m_iScrollY;
			LSW_RECT rHead( m_rTreeCard.left + iPad, iTop, m_rTreeCard.right - iPad, iTop + FontHeight( MX_F_BOLD ) + Scale( 12 ) );
			Text( _hDc, _DEC_WS_70E2C28D_Resource_tree.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE );
			const int iFootTop = m_iTreeFootY - m_iScrollY;
			LSW_RECT rLine( m_rTreeCard.left + 1, iFootTop, m_rTreeCard.right - 1, iFootTop + 1 );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
			LSW_RECT rFoot( m_rTreeCard.left + iPad, iFootTop, m_rTreeCard.right - iPad, iFootTop + FontHeight( MX_F_SMALL ) + Scale( 14 ) );
			const CSecureWString swsFoot = CPeFormat::Dec( m_sVisibleEntries ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_rResources.Entries().size() ) + _DEC_WS_F7B26FBF__language_entries;
			Text( _hDc, swsFoot.c_str(), rFoot, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
		}

		const bool bSel = m_sSelEntry < m_rResources.Entries().size();
		{
			const int iTop = m_iInspHeadY - m_iScrollY;
			const LONG lLeft = m_rInspectorCard.left + iPad, lRight = m_rInspectorCard.right - iPad;
			if ( bSel ) {
				const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
				LSW_RECT rHead( lLeft, iTop, lRight, iTop + FontHeight( MX_F_BOLD ) );
				const CSecureWString swsSize = BytesText( eEntry.Data().size() );
				const int iSizeW = TextWidth( _hDc, swsSize.c_str(), MX_F_SMALL );
				Text( _hDc, swsSize.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE );
				LSW_RECT rName = rHead;
				rName.right = std::max<LONG>( rName.left, rName.right - iSizeW - Scale( 12 ) );
				Text( _hDc, (CPeResources::TypeConstantName( eEntry.idType ) + _DEC_WS_EE7E8757____ + eEntry.idName.Text()).c_str(), rName, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
				LSW_RECT rCrumb( lLeft, rHead.bottom + Scale( 6 ), lRight, rHead.bottom + Scale( 6 ) + FontHeight( MX_F_SMALL ) );
				CSecureWString swsCrumb = CPeResources::TypeDisplayName( eEntry.idType );
				swsCrumb += _DEC_WS_EF331695___ + CSecureWString( 1, wchar_t( 0x203A ) ) + _DEC_WS_EF331695___ + eEntry.idName.Text();
				swsCrumb += _DEC_WS_EF331695___ + CSecureWString( 1, wchar_t( 0x203A ) ) + _DEC_WS_EF331695___ + LanguageLabel( eEntry.ui16Lang );
				if ( eEntry.ui32State == CPeResources::MX_S_ADDED ) { swsCrumb += CPeFormat::Dot() + _DEC_WS_165E8605_added__pending_; }
				else if ( eEntry.ui32State == CPeResources::MX_S_MODIFIED ) { swsCrumb += CPeFormat::Dot() + _DEC_WS_832A809B_modified__pending_; }
				if ( !eEntry.bReadable ) { swsCrumb += CPeFormat::Dot() + _DEC_WS_65140CEA_payload_incomplete; }
				Text( _hDc, swsCrumb.c_str(), rCrumb, MX_F_SMALL, eEntry.ui32State != CPeResources::MX_S_ORIGINAL ? RGB( 0xC0, 0x5A, 0x0C ) : cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			}
			else {
				LSW_RECT rHead( lLeft, iTop, lRight, iTop + FontHeight( MX_F_BOLD ) * 4 );
				Text( _hDc, (m_rResources.Entries().empty() ? _DEC_WS_C28A2641_The_file_has_no_resources___Use_Add_to_create_one_ : _DEC_WS_2B953EF1_Select_a_language_entry_in_the_resource_tree_).c_str(), rHead, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_TOP | DT_WORDBREAK );
			}
			auto fLine = [&]( int _iY, const CSecureWString &_swsText, MX_FONTS _fFont, COLORREF _crColor, const CSecureWString &_swsRight ) {
				if ( !_iY ) { return; }
				LSW_RECT rLine( lLeft, _iY - m_iScrollY, lRight, _iY - m_iScrollY + FontHeight( _fFont ) + Scale( 4 ) );
				if ( _swsRight.size() ) { Text( _hDc, _swsRight.c_str(), rLine, MX_F_SMALL, cColors.crSubtle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE ); }
				Text( _hDc, _swsText.c_str(), rLine, _fFont, _crColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			};
			if ( bSel ) {
				fLine( m_iPreviewTitleY, m_swsPreviewTitle, MX_F_BOLD, cColors.crText, CSecureWString() );
				fLine( m_iDetailHeadY, m_swsDetailTitle, MX_F_BOLD, cColors.crText, m_swsDetailNote );
				fLine( m_iPreviewNoteY, m_swsPreviewNote, MX_F_SMALL, cColors.crSubtle, CSecureWString() );
				if ( m_iEditorMsgY ) {
					LSW_RECT rMsg( lLeft, m_iEditorMsgY - m_iScrollY, lRight, m_iEditorMsgY - m_iScrollY + FontHeight( MX_F_NORMAL ) * 2 + Scale( 4 ) );
					Text( _hDc, m_swsEditorMessage.c_str(), rMsg, MX_F_NORMAL, RGB( 0xC4, 0x2B, 0x1C ), DT_LEFT | DT_TOP | DT_WORDBREAK );
				}
				const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
				if ( m_iRawHeadY ) {
					fLine( m_iRawHeadY, CPeResources::TypeConstantName( eEntry.idType ) + _DEC_WS_E96CCF45__ + CSecureWString( 1, wchar_t( 0x2014 ) ) + _DEC_WS_E96CCF45__ + eEntry.idName.Text(), MX_F_BOLD, cColors.crText,
						BytesText( eEntry.Data().size() ) + _DEC_WS_BDCFAA4D__declared );
				}
				CSecureWString swsMap;
				if ( eEntry.bInFile && eEntry.ui32State == CPeResources::MX_S_ORIGINAL ) {
					swsMap = _DEC_WS_FA7D14BB_RVA_ + CPeFormat::Hex( eEntry.ui32DataRva, 8 ) + CPeFormat::Dot() + _DEC_WS_35966F13_File_ + (eEntry.bFileOffset ? CPeFormat::Hex( eEntry.ui64FileOffset, 8 ) : CPeFormat::Dash());
				}
				else { swsMap = _DEC_WS_4E8056C3_Pending_rebuild__the_address_is_assigned_when_a_copy_is_saved; }
				LSW_RECT rMap( lLeft, m_iMappingY - m_iScrollY, lRight, m_iMappingY - m_iScrollY + FontHeight( MX_F_MONO ) + Scale( 2 ) );
				Text( _hDc, swsMap.c_str(), rMap, MX_F_MONO, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
			}
		}
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CPeResourcesPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_LBUTTONDOWN.
	 **/
	CWidget::LSW_HANDLED CPeResourcesPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeResourcesPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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

	/**
	 * Fills the inspector for the selected entry.
	 **/
	void CPeResourcesPage::UpdateInspector() {
		if ( !m_ptsTabs || !m_prpPreview || !m_prpHex || !m_ppgProperties || !m_ptDetail ) { return; }
		const bool bSel = m_sSelEntry < m_rResources.Entries().size();
		if ( !bSel ) {
			m_bShowPreview = m_bShowDetail = m_bShowGrid = m_bShowImageOptions = m_bEditable = false;
			m_prpPreview->SetNone( std::wstring() );
			m_prpHex->SetHex( nullptr );
			m_ppgProperties->SetGroups( std::vector<CPePropertyGrid::MX_GROUP>() );
			return;
		}
		switch ( m_ptsTabs->Selected() ) {
			case MX_IT_PROPERTIES : {
				FillPreview();
				FillProperties();
				break;
			}
			case MX_IT_RAW : {
				FillPreview();
				m_prpHex->SetHex( m_rResources.Entries()[m_sSelEntry].spData );
				break;
			}
			default : { FillPreview(); }
		}
	}

	/**
	 * Fills the preview tab for the selected entry.
	 *
	 * \param _bNoteOnly If true, only the line under the preview is updated (after the user selects a rendition, control, or menu).
	 **/
	void CPeResourcesPage::FillPreview( bool _bNoteOnly ) {
		if ( m_sSelEntry >= m_rResources.Entries().size() || !m_prpPreview || !m_ptDetail || !m_ppgProperties ) { return; }
		const bool bFillGrid = !m_ptsTabs || m_ptsTabs->Selected() == MX_IT_PREVIEW;
		const CPeResources::MX_ENTRY & eEntry = m_rResources.Entries()[m_sSelEntry];
		const std::vector<uint8_t> & vData = eEntry.Data();
		const uint16_t ui16Type = eEntry.idType.bName ? 0 : eEntry.idType.ui16Id;
		const COLORREF crSubtle = Colors().crSubtle, crBad = RGB( 0xC4, 0x2B, 0x1C ), crLink = RGB( 0x1F, 0x6F, 0xC5 );
		if ( !_bNoteOnly ) {
			m_bShowPreview = m_bShowDetail = m_bShowGrid = m_bShowImageOptions = m_bEditable = false;
			m_swsPreviewTitle.clear();
			m_swsDetailTitle.clear();
			m_swsDetailNote.clear();
			m_vDetailTargets.clear();
		}
		m_swsPreviewNote.clear();
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		auto fColumns = [&]( const std::vector<std::pair<CSecureWString, int>> &_vCols, size_t _sStretch ) {
			std::vector<CPeTable::MX_COLUMN> vColumns;
			for ( size_t I = 0; I < _vCols.size(); ++I ) {
				CPeTable::MX_COLUMN cColumn;
				cColumn.swsTitle = _vCols[I].first;
				cColumn.iWidth = _vCols[I].second;
				cColumn.bStretch = I == _sStretch;
				cColumn.bTextSort = true;
				vColumns.push_back( cColumn );
			}
			m_ptDetail->SetColumns( vColumns );
			m_ptDetail->SetSortable( false );
		};
		auto fPreviewImages = [&]( const std::vector<CPeResourcePreview::MX_RENDITION> &_vRends ) {
			m_prpPreview->SetImages( _vRends );
			m_prpPreview->SetBackground( m_ui32Background );
			m_prpPreview->SetZoom( m_ui32Zoom );
			if ( m_sPreviewSel >= _vRends.size() ) { m_sPreviewSel = _vRends.size() ? 0 : SIZE_MAX; }
			m_prpPreview->SetSelected( m_sPreviewSel );
		};
		const CSecureWString swsIncomplete = eEntry.bReadable ? CSecureWString() : _DEC_WS_FF04E01F____the_payload_is_incomplete_in_the_file_;

		switch ( ui16Type ) {
			case F::MX_RT_GROUP_ICON : {}		MX_FALLTHROUGH
			case F::MX_RT_GROUP_CURSOR : {
				const bool bCursor = ui16Type == F::MX_RT_GROUP_CURSOR;
				std::vector<F::MX_GROUP_ENTRY> vGroup;
				const bool bOk = F::ParseGroup( vData, bCursor, vGroup );
				std::vector<CPeResourcePreview::MX_RENDITION> vRends;
				std::vector<CPeTable::MX_ROW> vRows;
				for ( size_t I = 0; I < vGroup.size(); ++I ) {
					const F::MX_GROUP_ENTRY & geEntry = vGroup[I];
					const size_t sImage = GroupImage( m_sSelEntry, geEntry );
					CPeResourcePreview::MX_RENDITION rRend;
					rRend.bCursor = bCursor;
					rRend.ui16Id = geEntry.ui16Id;
					rRend.ui32Width = geEntry.ui32Width;
					rRend.ui32Height = geEntry.ui32Height;
					F::MX_IMAGE_INFO iiInfo;
					if ( sImage == SIZE_MAX ) { rRend.bMissing = true; }
					else {
						rRend.spData = m_rResources.Entries()[sImage].spData;
						iiInfo = F::ParseImage( m_rResources.Entries()[sImage].Data(), bCursor );
						if ( iiInfo.bValid ) {
							rRend.ui32Width = iiInfo.ui32Width;
							rRend.ui32Height = iiInfo.ui32Height;
							rRend.ui16HotX = iiInfo.ui16HotX;
							rRend.ui16HotY = iiInfo.ui16HotY;
						}
					}
					vRends.push_back( rRend );
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					const uint64_t ui64Size = sImage == SIZE_MAX ? 0 : m_rResources.Entries()[sImage].Data().size();
					const CSecureWString swsStatus = sImage == SIZE_MAX ? _DEC_WS_4593EACE_Missing_image : (ui64Size != geEntry.ui32Bytes ? _DEC_WS_6D634CA4_Size_differs_from_the_group_entry : _DEC_WS_D736D92D_OK);
					rRow.vCells = { _DEC_WS_70659EFF__ + CPeFormat::Dec( geEntry.ui16Id ), CPeFormat::Dec( rRend.ui32Width ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( rRend.ui32Height ),
						CPeFormat::Dec( iiInfo.bValid && iiInfo.ui16BitCount ? iiInfo.ui16BitCount : geEntry.ui16BitCount ) + _DEC_WS_B51F67A6__bpp,
						sImage == SIZE_MAX ? CPeFormat::Dash() : BytesText( ui64Size ), sImage == SIZE_MAX ? CPeFormat::Dash() : (iiInfo.bPng ? _DEC_WS_15BF411A_PNG : _DEC_WS_31BB28FE_DIB), swsStatus };
					rRow.vColors = { sImage == SIZE_MAX ? crBad : crLink, CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID, sImage == SIZE_MAX ? crBad : (ui64Size != geEntry.ui32Bytes ? RGB( 0xC0, 0x5A, 0x0C ) : crSubtle) };
					vRows.push_back( std::move( rRow ) );
					if ( !_bNoteOnly ) { m_vDetailTargets.push_back( sImage ); }
				}
				if ( !_bNoteOnly ) {
					fPreviewImages( vRends );
					fColumns( { { _DEC_WS_FEE939F5_Resource_ID, 90 }, { _DEC_WS_AD208875_Dimensions, 96 }, { _DEC_WS_3B02B1C1_Bit_Depth, 76 }, { _DEC_WS_66E7CA3F_Payload_Size, 100 }, { _DEC_WS_913E9B19_Encoding, 70 }, { _DEC_WS_7CAC602A_Status, 120 } }, 5 );
					m_ptDetail->SetRows( vRows );
					m_ptDetail->SetEmptyText( _DEC_WS_FFB8BD4C_The_group_lists_no_images_ );
					if ( m_sPreviewSel < vRows.size() ) { m_ptDetail->SetSelectedId( uint32_t( m_sPreviewSel ), false ); }
					m_swsPreviewTitle = (bCursor ? _DEC_WS_56BD3290_Cursor_group : _DEC_WS_9AC7CA3C_Icon_group) + CPeFormat::Dot() + CPeFormat::Dec( vGroup.size() ) + (vGroup.size() == 1 ? _DEC_WS_B57157D7__image : _DEC_WS_030CF92B__images) +
						(bOk ? CSecureWString() : _DEC_WS_69D217C5____the_group_header_is_malformed_) + swsIncomplete;
					m_swsDetailTitle = _DEC_WS_117D7F05_Image_directory;
					m_swsDetailNote = bCursor ? _DEC_WS_6EE70D5E_RT_GROUP_CURSOR_____RT_CURSOR : _DEC_WS_1F209716_RT_GROUP_ICON_____RT_ICON;
					m_bShowPreview = m_bShowDetail = m_bShowImageOptions = true;
				}
				if ( m_sPreviewSel < vGroup.size() ) {
					const auto & aRend = vRends[m_sPreviewSel];
					m_swsPreviewNote = _DEC_WS_74D4DD5A_Selected_rendition___ + CPeFormat::Dec( aRend.ui16Id ) + CPeFormat::Dot() + CPeFormat::Dec( aRend.ui32Width ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( aRend.ui32Height );
					if ( aRend.spData ) { m_swsPreviewNote += CPeFormat::Dot() + BytesText( aRend.spData->size() ); }
					if ( bCursor && !aRend.bMissing ) { m_swsPreviewNote += CPeFormat::Dot() + _DEC_WS_F4B6451C_hotspot__ + CPeFormat::Dec( aRend.ui16HotX ) + _DEC_WS_43865999___ + CPeFormat::Dec( aRend.ui16HotY ) + _DEC_WS_90B077E1__; }
					m_swsPreviewNote += _DEC_WS_EF331695___ + CSecureWString( 1, wchar_t( 0x2014 ) ) + _DEC_WS_DA4D9E96___double_click_a_row_to_open_its_image_resource;
				}
				break;
			}
			case F::MX_RT_ICON : {}		MX_FALLTHROUGH
			case F::MX_RT_CURSOR : {
				if ( _bNoteOnly ) { break; }
				const bool bCursor = ui16Type == F::MX_RT_CURSOR;
				const F::MX_IMAGE_INFO iiInfo = F::ParseImage( vData, bCursor );
				CPeResourcePreview::MX_RENDITION rRend;
				rRend.bCursor = bCursor;
				rRend.spData = eEntry.spData;
				rRend.ui32Width = iiInfo.ui32Width;
				rRend.ui32Height = iiInfo.ui32Height;
				rRend.ui16HotX = iiInfo.ui16HotX;
				rRend.ui16HotY = iiInfo.ui16HotY;
				rRend.ui16Id = eEntry.idName.ui16Id;
				fPreviewImages( { rRend } );
				CPePropertyGrid::MX_GROUP gImage;
				gImage.swsTitle = bCursor ? _DEC_WS_3F815D0E_Cursor_Image : _DEC_WS_F3FBA5A2_Icon_Image;
				fProp( gImage, _DEC_WS_AD208875_Dimensions, iiInfo.bValid ? (CPeFormat::Dec( iiInfo.ui32Width ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( iiInfo.ui32Height )) : _DEC_WS_6AF672F9_Not_recognized, false );
				fProp( gImage, _DEC_WS_3646511C_Color_Depth, iiInfo.ui16BitCount ? (CPeFormat::Dec( iiInfo.ui16BitCount ) + _DEC_WS_B51F67A6__bpp) : CSecureWString(), false );
				fProp( gImage, _DEC_WS_913E9B19_Encoding, iiInfo.bPng ? _DEC_WS_15BF411A_PNG : (iiInfo.bValid ? (_DEC_WS_31BB28FE_DIB + (iiInfo.ui32Compression ? _DEC_WS_7C724B3E___compression_ + CPeFormat::Dec( iiInfo.ui32Compression ) + _DEC_WS_90B077E1__ : CSecureWString())) : CSecureWString()), false );
				fProp( gImage, _DEC_WS_EFD740B9_Transparency, iiInfo.bAlpha ? (iiInfo.bPng ? _DEC_WS_9AA6A23D_Alpha_channel__PNG_ : _DEC_WS_86249C88_Alpha_channel_and_AND_mask) : (iiInfo.bMask ? _DEC_WS_9F02686C_AND_mask : _DEC_WS_DFA2AFF1_None), false );
				if ( bCursor ) { fProp( gImage, _DEC_WS_870EBA8F_Hotspot, _DEC_WS_E7B74777__ + CPeFormat::Dec( iiInfo.ui16HotX ) + _DEC_WS_43865999___ + CPeFormat::Dec( iiInfo.ui16HotY ) + _DEC_WS_90B077E1__, false ); }
				fProp( gImage, _DEC_WS_66E7CA3F_Payload_Size, BytesText( vData.size() ), false );
				CSecureWString swsRefs;
				for ( auto aGroup : m_rResources.ReferencingGroups( m_sSelEntry ) ) {
					if ( swsRefs.size() ) { swsRefs += _DEC_WS_43865999___; }
					swsRefs += CPeResources::TypeDisplayName( m_rResources.Entries()[aGroup].idType ) + _DEC_WS_E96CCF45__ + m_rResources.Entries()[aGroup].idName.Text() + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( m_rResources.Entries()[aGroup].ui16Lang ) + _DEC_WS_90B077E1__;
				}
				fProp( gImage, _DEC_WS_7C0679B9_Referenced_By, swsRefs.size() ? swsRefs : _DEC_WS_D1136DFF_No_group__orphaned_image_, false );
				vGroups.push_back( gImage );
				m_swsPreviewTitle = (bCursor ? _DEC_WS_09476629_Cursor_image_ : _DEC_WS_D6EBF312_Icon_image_) + eEntry.idName.Text() + swsIncomplete;
				m_bShowPreview = m_bShowGrid = m_bShowImageOptions = true;
				break;
			}
			case F::MX_RT_BITMAP : {
				if ( _bNoteOnly ) { break; }
				const F::MX_DIB_INFO diInfo = F::ParseDib( vData );
				m_prpPreview->SetBitmap( eEntry.spData );
				m_prpPreview->SetBackground( m_ui32Background );
				m_prpPreview->SetZoom( m_ui32Zoom );
				CPePropertyGrid::MX_GROUP gDib;
				gDib.swsTitle = _DEC_WS_BDDDAA97_Device_Independent_Bitmap;
				if ( diInfo.bValid ) {
					CSecureWString swsComp;
					switch ( diInfo.ui32Compression ) {
						case 0 : { swsComp = _DEC_WS_81F74AD0_BI_RGB__none_; break; }
						case 1 : { swsComp = _DEC_WS_616408C3_BI_RLE8; break; }
						case 2 : { swsComp = _DEC_WS_68D244E8_BI_RLE4; break; }
						case 3 : { swsComp = _DEC_WS_6C64AFE1_BI_BITFIELDS; break; }
						case 4 : { swsComp = _DEC_WS_214F410A_BI_JPEG; break; }
						case 5 : { swsComp = _DEC_WS_DF21B700_BI_PNG; break; }
						case 6 : { swsComp = _DEC_WS_9D7B91A4_BI_ALPHABITFIELDS; break; }
						default : { swsComp = CPeFormat::Dec( diInfo.ui32Compression ); }
					}
					CSecureWString swsHeader;
					switch ( diInfo.ui32HeaderSize ) {
						case 12 : { swsHeader = _DEC_WS_5ADB47BA_BITMAPCOREHEADER__12_bytes_; break; }
						case 40 : { swsHeader = _DEC_WS_1E97C5A2_BITMAPINFOHEADER__40_bytes_; break; }
						case 108 : { swsHeader = _DEC_WS_2C61B623_BITMAPV4HEADER__108_bytes_; break; }
						case 124 : { swsHeader = _DEC_WS_82DA0BB2_BITMAPV5HEADER__124_bytes_; break; }
						default : { swsHeader = CPeFormat::Dec( diInfo.ui32HeaderSize ) + _DEC_WS_C1D51046__bytes; }
					}
					fProp( gDib, _DEC_WS_AD208875_Dimensions, CPeFormat::Dec( uint64_t( diInfo.i32Width ) ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( uint64_t( std::abs( diInfo.i32Height ) ) ), false );
					fProp( gDib, _DEC_WS_B01C4A81_Orientation, diInfo.i32Height < 0 ? _DEC_WS_C678B70A_Top_down : _DEC_WS_77C4D0A9_Bottom_up, false );
					fProp( gDib, _DEC_WS_3B02B1C1_Bit_Depth, CPeFormat::Dec( diInfo.ui16BitCount ) + _DEC_WS_B51F67A6__bpp, false );
					fProp( gDib, _DEC_WS_EEE26782_Compression, swsComp, false );
					fProp( gDib, _DEC_WS_08589EE2_Palette, diInfo.ui32PaletteEntries ? (CPeFormat::Dec( diInfo.ui32PaletteEntries ) + _DEC_WS_2CC0D184__entries) : _DEC_WS_DFA2AFF1_None, false );
					fProp( gDib, _DEC_WS_69DEADF7_Header, swsHeader, false );
					fProp( gDib, _DEC_WS_CB24C20D_Image_Data, BytesText( vData.size() - diInfo.ui32BitsOffset ) + (diInfo.ui32ImageSize ? _DEC_WS_78313F5D___header_says_ + BytesText( diInfo.ui32ImageSize ) + _DEC_WS_90B077E1__ : CSecureWString()), false );
					if ( diInfo.ui32Masks[0] || diInfo.ui32Masks[1] || diInfo.ui32Masks[2] ) {
						fProp( gDib, _DEC_WS_FC093DCC_Bit_Masks, CPeFormat::Hex( diInfo.ui32Masks[0], 8 ) + _DEC_WS_E96CCF45__ + CPeFormat::Hex( diInfo.ui32Masks[1], 8 ) + _DEC_WS_E96CCF45__ + CPeFormat::Hex( diInfo.ui32Masks[2], 8 ) +
							(diInfo.ui32Masks[3] ? _DEC_WS_E96CCF45__ + CPeFormat::Hex( diInfo.ui32Masks[3], 8 ) : CSecureWString()), true );
					}
					fProp( gDib, _DEC_WS_EFD740B9_Transparency, diInfo.ui16BitCount == 32 ? _DEC_WS_EBD1C999_32_bpp__the_fourth_byte_may_be_alpha_ : _DEC_WS_DFA2AFF1_None, false );
				}
				else { fProp( gDib, _DEC_WS_69DEADF7_Header, _DEC_WS_680631D4_Not_a_valid_DIB, false ); }
				vGroups.push_back( gDib );
				m_swsPreviewTitle = _DEC_WS_F9597444_Bitmap_ + eEntry.idName.Text() + _DEC_WS_02C9E2AC___DIB__without_a_file_header_ + swsIncomplete;
				m_bShowPreview = m_bShowGrid = m_bShowImageOptions = true;
				break;
			}
			case F::MX_RT_MENU : {
				F::MX_MENU mMenu;
				const bool bOk = F::ParseMenu( vData, mMenu );
				if ( !_bNoteOnly ) {
					m_prpPreview->SetMenu( mMenu );
					std::vector<CPeTable::MX_ROW> vRows;
					std::vector<std::wstring> vPath;
					auto fFlags = [&]( const F::MX_MENU_ITEM &_miItem, bool _bState ) {
						CSecureWString swsText;
						auto fAdd = [&]( const CSecureWString &_swsName ) {
							if ( swsText.size() ) { swsText += _DEC_WS_43865999___; }
							swsText += _swsName;
						};
						if ( _bState ) {
							if ( (_miItem.ui32State & 3) == 3 || (!mMenu.bExtended && (_miItem.ui32State & 1)) ) { fAdd( _DEC_WS_5D361372_GRAYED ); }
							else if ( _miItem.ui32State & 2 ) { fAdd( _DEC_WS_42CDF2AF_DISABLED ); }
							if ( _miItem.ui32State & 8 ) { fAdd( _DEC_WS_92464499_CHECKED ); }
							if ( mMenu.bExtended && (_miItem.ui32State & 0x80) ) { fAdd( _DEC_WS_71C26F1F_HILITE ); }
							if ( mMenu.bExtended && (_miItem.ui32State & 0x1000) ) { fAdd( _DEC_WS_DC1BFEC5_DEFAULT ); }
						}
						else {
							if ( _miItem.bPopup ) { fAdd( _DEC_WS_FD5DA6E8_POPUP ); }
							if ( _miItem.bSeparator ) { fAdd( _DEC_WS_D330D367_SEPARATOR ); }
							if ( _miItem.ui32Type & 4 ) { fAdd( _DEC_WS_1895992A_BITMAP ); }
							if ( _miItem.ui32Type & 0x20 ) { fAdd( _DEC_WS_3F388120_MENUBARBREAK ); }
							if ( _miItem.ui32Type & 0x40 ) { fAdd( _DEC_WS_DDD4CE60_MENUBREAK ); }
							if ( _miItem.ui32Type & 0x100 ) { fAdd( _DEC_WS_D690A450_OWNERDRAW ); }
							if ( _miItem.ui32Type & 0x200 ) { fAdd( _DEC_WS_1830F4FD_RADIOCHECK ); }
							if ( _miItem.ui32Type & 0x4000 ) { fAdd( _DEC_WS_E3ABFDFD_HELP_RIGHTJUSTIFY ); }
							if ( swsText.empty() ) { swsText = _DEC_WS_6E46752F_STRING; }
						}
						return swsText;
					};
					for ( size_t I = 0; I < mMenu.vItems.size(); ++I ) {
						const F::MX_MENU_ITEM & miItem = mMenu.vItems[I];
						vPath.resize( miItem.ui32Level );
						std::wstring wsPath;
						for ( auto & aPart : vPath ) {
							if ( wsPath.size() ) { wsPath += _DEC_WS_BDA7A447____; }
							wsPath += aPart;
						}
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( I );
						rRow.ui32Indent = miItem.ui32Level;
						const std::wstring wsText = miItem.bSeparator ? _DEC_WS_C7163936__separator_ : F::Escape( miItem.wsText );
						rRow.vCells = { wsText, miItem.bPopup && !mMenu.bExtended ? CPeFormat::Dash() : CPeFormat::Dec( miItem.ui32Id ), wsPath.size() ? CSecureWString( wsPath ) : _DEC_WS_4C017A37__menu_bar_, fFlags( miItem, false ), fFlags( miItem, true ) };
						rRow.vColors = { miItem.bSeparator ? crSubtle : CLR_INVALID, CLR_INVALID, crSubtle, CLR_INVALID, CLR_INVALID };
						vRows.push_back( std::move( rRow ) );
						m_vDetailTargets.push_back( miItem.ui32Level == 0 ? SIZE_MAX - 1 : SIZE_MAX );
						if ( miItem.bPopup ) { vPath.push_back( F::Escape( miItem.wsText ) ); }
					}
					fColumns( { { _DEC_WS_8E158FD3_Menu_Item, 180 }, { _DEC_WS_8DFB404D_Command_ID, 86 }, { _DEC_WS_8B8517BF_Popup_Path, 150 }, { _DEC_WS_71E1558D_Type_Flags, 120 }, { _DEC_WS_C4BFDA71_State_Flags, 110 } }, 0 );
					m_ptDetail->SetRows( vRows );
					m_ptDetail->SetEmptyText( _DEC_WS_AB60082B_The_menu_has_no_items_ );
					if ( m_sPreviewSel == SIZE_MAX ) { m_sPreviewSel = 0; }
					m_prpPreview->SetSelected( m_sPreviewSel );
					m_swsPreviewTitle = _DEC_WS_DD3795AD_Menu + CPeFormat::Dot() + CPeFormat::Dec( mMenu.vItems.size() ) + _DEC_WS_9152BAC5__items + CPeFormat::Dot() + (mMenu.bExtended ? _DEC_WS_F647D028_extended_template__MENUEX_ : _DEC_WS_3A5942A8_standard_template) +
						(bOk && !mMenu.bTruncated ? CSecureWString() : _DEC_WS_CA3095CC____the_template_is_truncated_) + swsIncomplete;
					m_swsDetailTitle = _DEC_WS_C59B76EE_Menu_items;
					m_bShowPreview = m_bShowDetail = true;
				}
				m_swsPreviewNote = _DEC_WS_5A632820_Click_a_menu_bar_item_to_show_its_popup__nested_popups_open_one_level_;
				break;
			}
			case F::MX_RT_DIALOG : {
				F::MX_DIALOG dDialog;
				const bool bOk = F::ParseDialog( vData, dDialog );
				if ( !_bNoteOnly ) {
					m_prpPreview->SetDialog( dDialog );
					std::vector<CPeTable::MX_ROW> vRows;
					for ( size_t I = 0; I < dDialog.vItems.size(); ++I ) {
						const F::MX_DIALOG_ITEM & diItem = dDialog.vItems[I];
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( I );
						const std::wstring wsClass = diItem.sooClass.bOrdinal ? F::ClassAtomName( diItem.sooClass.ui16Ordinal ) : diItem.sooClass.wsText;
						rRow.vCells = { (diItem.ui32Id == 0xFFFF || diItem.ui32Id == 0xFFFFFFFF) ? _DEC_WS_D1932E49____1__IDC_STATIC_ : CPeFormat::Dec( diItem.ui32Id ), wsClass, F::Escape( F::SzOrOrdText( diItem.sooTitle ) ),
							CPeFormat::Dec( uint16_t( diItem.i16X ) ) + _DEC_WS_43865999___ + CPeFormat::Dec( uint16_t( diItem.i16Y ) ), CPeFormat::Dec( uint16_t( diItem.i16Cx ) ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( uint16_t( diItem.i16Cy ) ),
							CPeFormat::Hex( diItem.ui32Style, 8 ), CPeFormat::Hex( diItem.ui32ExStyle, 8 ), diItem.ui16ExtraBytes ? BytesText( diItem.ui16ExtraBytes ) : CPeFormat::Dash() };
						if ( diItem.i16X < 0 || diItem.i16Y < 0 ) { rRow.vCells[3] = _DEC_WS_E7B74777__ + CPeFormat::Dec( uint64_t( std::abs( diItem.i16X ) ) ) + _DEC_WS_43865999___ + CPeFormat::Dec( uint64_t( std::abs( diItem.i16Y ) ) ) + _DEC_WS_9899FED8___negative; }
						rRow.vColors = { CLR_INVALID, diItem.sooClass.bOrdinal ? CLR_INVALID : RGB( 0x5B, 0x4B, 0xC4 ), CLR_INVALID, CLR_INVALID, CLR_INVALID, crSubtle, crSubtle, CLR_INVALID };
						vRows.push_back( std::move( rRow ) );
					}
					fColumns( { { _DEC_WS_11D3633A_ID, 90 }, { _DEC_WS_2C8A369B_Class, 100 }, { _DEC_WS_9BB908F9_Text, 140 }, { _DEC_WS_BF5A86A3_Position, 70 }, { _DEC_WS_57F28B54_Size, 70 }, { _DEC_WS_F27C976E_Style, 90 }, { _DEC_WS_58706A7F_ExStyle, 90 }, { _DEC_WS_184B2692_Creation_Data, 90 } }, 2 );
					m_ptDetail->SetRows( vRows );
					m_ptDetail->SetEmptyText( _DEC_WS_5EC0167D_The_dialog_has_no_controls_ );
					m_prpPreview->SetSelected( m_sPreviewSel );
					if ( m_sPreviewSel < vRows.size() ) { m_ptDetail->SetSelectedId( uint32_t( m_sPreviewSel ), false ); }
					CPePropertyGrid::MX_GROUP gDlg;
					gDlg.swsTitle = _DEC_WS_3230122A_Dialog_Template;
					fProp( gDlg, _DEC_WS_6E167DD5_Template, dDialog.bExtended ? _DEC_WS_44419C1A_Extended__DLGTEMPLATEEX_ : _DEC_WS_3F916D9B_Standard__DLGTEMPLATE_, false );
					fProp( gDlg, _DEC_WS_39C170F9_Caption, dDialog.wsTitle, false );
					fProp( gDlg, _DEC_WS_BF5A86A3_Position, CPeFormat::Dec( uint16_t( dDialog.i16X ) ) + _DEC_WS_43865999___ + CPeFormat::Dec( uint16_t( dDialog.i16Y ) ) + _DEC_WS_B128F04C__DLU, false );
					fProp( gDlg, _DEC_WS_57F28B54_Size, CPeFormat::Dec( uint16_t( dDialog.i16Cx ) ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( uint16_t( dDialog.i16Cy ) ) + _DEC_WS_B128F04C__DLU, false );
					fProp( gDlg, _DEC_WS_F27C976E_Style, CPeFormat::Hex( dDialog.ui32Style, 8 ), true );
					fProp( gDlg, _DEC_WS_E8388844_Extended_Style, CPeFormat::Hex( dDialog.ui32ExStyle, 8 ), true );
					fProp( gDlg, _DEC_WS_70A6A7EC_Font, dDialog.bFont ? (dDialog.wsFace + _DEC_WS_43865999___ + CPeFormat::Dec( dDialog.ui16PointSize ) + _DEC_WS_BF5B5321__pt + (dDialog.bExtended ? _DEC_WS_0E66AB27___weight_ + CPeFormat::Dec( dDialog.ui16Weight ) : CSecureWString())) : _DEC_WS_3C4643ED_System_font, false );
					fProp( gDlg, _DEC_WS_DD3795AD_Menu, (dDialog.sooMenu.bOrdinal || dDialog.sooMenu.wsText.size()) ? CSecureWString( F::SzOrOrdText( dDialog.sooMenu ) ) : _DEC_WS_DFA2AFF1_None, false );
					fProp( gDlg, _DEC_WS_1B0EA138_Window_Class, (dDialog.sooClass.bOrdinal || dDialog.sooClass.wsText.size()) ? CSecureWString( F::SzOrOrdText( dDialog.sooClass ) ) : _DEC_WS_31DB1383_Default_dialog_class, false );
					fProp( gDlg, _DEC_WS_039BEE69_Controls, CPeFormat::Dec( dDialog.vItems.size() ) + (dDialog.vItems.size() != dDialog.ui32DeclaredItems ? _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( dDialog.ui32DeclaredItems ) + _DEC_WS_BDCFAA4D__declared : CSecureWString()), false );
					vGroups.push_back( gDlg );
					m_swsPreviewTitle = _DEC_WS_42CDDD54_Dialog + CPeFormat::Dot() + (dDialog.wsTitle.size() ? CSecureWString( dDialog.wsTitle ) : _DEC_WS_0DEB4A1F__no_caption_) + (bOk ? CSecureWString() : _DEC_WS_A94E1001____the_template_is_malformed_) + swsIncomplete;
					m_swsDetailTitle = _DEC_WS_039BEE69_Controls;
					m_swsDetailNote = _DEC_WS_E351A1A6_Drawn_from_the_template__no_dialog_procedure_runs;
					m_bShowPreview = m_bShowDetail = m_bShowGrid = true;
				}
				if ( m_sPreviewSel < dDialog.vItems.size() ) {
					const F::MX_DIALOG_ITEM & diItem = dDialog.vItems[m_sPreviewSel];
					m_swsPreviewNote = _DEC_WS_7C308E76_Selected_control__ + CSecureWString( diItem.sooClass.bOrdinal ? F::ClassAtomName( diItem.sooClass.ui16Ordinal ) : diItem.sooClass.wsText ) +
						_DEC_WS_E96CCF45__ + CPeFormat::Dec( diItem.ui32Id ) + CPeFormat::Dot() + CPeFormat::Dec( uint16_t( diItem.i16X ) ) + _DEC_WS_43865999___ + CPeFormat::Dec( uint16_t( diItem.i16Y ) ) + _DEC_WS_EF331695___ +
						CPeFormat::Dec( uint16_t( diItem.i16Cx ) ) + _DEC_WS_17F1642E_____ + CPeFormat::Dec( uint16_t( diItem.i16Cy ) ) + _DEC_WS_B128F04C__DLU;
				}
				else { m_swsPreviewNote = _DEC_WS_10CF7440_Click_a_control__or_a_row__to_select_it_; }
				break;
			}
			case F::MX_RT_STRING : {
				if ( _bNoteOnly ) { break; }
				std::vector<std::wstring> vStrings;
				const bool bOk = F::ParseStringBlock( vData, vStrings );
				const uint32_t ui32First = eEntry.idName.bName || !eEntry.idName.ui16Id ? 0 : (uint32_t( eEntry.idName.ui16Id ) - 1) << 4;
				std::vector<CPeTable::MX_ROW> vRows;
				for ( size_t I = 0; I < vStrings.size(); ++I ) {
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					rRow.vCells = { CPeFormat::Dec( ui32First + I ), CPeFormat::Dec( vStrings[I].size() ), vStrings[I].empty() ? _DEC_WS_DC2DBF53__empty_ : CSecureWString( F::Escape( vStrings[I] ) ) };
					rRow.vColors = { CLR_INVALID, crSubtle, vStrings[I].empty() ? crSubtle : CLR_INVALID };
					vRows.push_back( std::move( rRow ) );
				}
				fColumns( { { _DEC_WS_39745854_String_ID, 80 }, { _DEC_WS_06D19B84_Length, 60 }, { _DEC_WS_DCB67730_Value, 300 } }, 2 );
				m_ptDetail->SetRows( vRows );
				m_swsPreviewTitle = _DEC_WS_47EDC395_String_table_block_ + eEntry.idName.Text() + CPeFormat::Dot() + _DEC_WS_8FB7E74A_IDs_ + CPeFormat::Dec( ui32First ) + CSecureWString( 1, wchar_t( 0x2013 ) ) + CPeFormat::Dec( ui32First + 15 ) +
					(bOk ? CSecureWString() : _DEC_WS_2453324D____the_block_is_truncated_) + swsIncomplete;
				m_swsPreviewNote = _DEC_WS_B3310B71_StringId_____BlockId_____1_____4____Index___Control_characters_are_shown_as__n___r__and__t_;
				m_bShowDetail = true;
				m_bEditable = !eEntry.idName.bName;
				break;
			}
			case F::MX_RT_ACCELERATOR : {
				if ( _bNoteOnly ) { break; }
				std::vector<F::MX_ACCEL> vAccels;
				const bool bOk = F::ParseAccelerators( vData, vAccels );
				std::vector<CPeTable::MX_ROW> vRows;
				for ( size_t I = 0; I < vAccels.size(); ++I ) {
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					const F::MX_ACCEL & aAccel = vAccels[I];
					CSecureWString swsKey = CPeFormat::Hex( aAccel.ui16Key, 4 );
					if ( aAccel.ui16Key >= 0x20 && aAccel.ui16Key < 0x7F ) { swsKey += _DEC_WS_EE47F7D1_____ + CSecureWString( 1, wchar_t( aAccel.ui16Key ) ) + _DEC_WS_E7776E77____; }
					rRow.vCells = { F::AcceleratorText( aAccel ), CPeFormat::Dec( aAccel.ui16Id ), F::AcceleratorFlags( aAccel.ui16Flags ), swsKey };
					vRows.push_back( std::move( rRow ) );
				}
				fColumns( { { _DEC_WS_DDE0B620_Key_Combination, 150 }, { _DEC_WS_8DFB404D_Command_ID, 90 }, { _DEC_WS_CAC46EBE_Flags, 200 }, { _DEC_WS_460D3748_Key_Value, 100 } }, 2 );
				m_ptDetail->SetRows( vRows );
				m_swsPreviewTitle = _DEC_WS_0CBCC8C1_Accelerator_table + CPeFormat::Dot() + CPeFormat::Dec( vAccels.size() ) + _DEC_WS_2CC0D184__entries + (bOk ? CSecureWString() : _DEC_WS_80C440FA____no_end_marker_) + swsIncomplete;
				m_bShowDetail = true;
				break;
			}
			case F::MX_RT_VERSION : {
				if ( _bNoteOnly ) { break; }
				F::MX_VERSION_NODE vnRoot;
				const bool bOk = F::ParseVersion( vData, vnRoot );
				const F::MX_FIXED_VERSION fvInfo = F::FixedVersion( vnRoot );
				CPePropertyGrid::MX_GROUP gFixed;
				gFixed.swsTitle = _DEC_WS_2C4CDA5D_Fixed_File_Information;
				if ( fvInfo.bValid ) {
					const uint32_t * pui32V = fvInfo.ui32Values;
					fProp( gFixed, _DEC_WS_46860BA0_File_Version, F::VersionText( pui32V[2], pui32V[3] ), false );
					fProp( gFixed, _DEC_WS_5CCD4C4D_Product_Version, F::VersionText( pui32V[4], pui32V[5] ), false );
					CSecureWString swsFlags;
					const uint32_t ui32Flags = pui32V[7] & pui32V[6];
					const std::pair<uint32_t, CSecureWString> pFlags[] = { { 1, _DEC_WS_9BF18517_DEBUG }, { 2, _DEC_WS_5B29693E_PRERELEASE }, { 4, _DEC_WS_BCB99369_PATCHED }, { 8, _DEC_WS_E575BF6E_PRIVATEBUILD }, { 0x10, _DEC_WS_59D92842_INFOINFERRED }, { 0x20, _DEC_WS_F7E0CAFB_SPECIALBUILD } };
					for ( auto & aFlag : pFlags ) {
						if ( ui32Flags & aFlag.first ) {
							if ( swsFlags.size() ) { swsFlags += _DEC_WS_43865999___; }
							swsFlags += aFlag.second;
						}
					}
					fProp( gFixed, _DEC_WS_D56E624D_File_Flags, CPeFormat::Hex( pui32V[7], 8 ) + (swsFlags.size() ? _DEC_WS_E1E89EA7___ + swsFlags + _DEC_WS_90B077E1__ : CSecureWString()), false );
					CSecureWString swsType;
					switch ( pui32V[9] ) {
						case 1 : { swsType = _DEC_WS_22C75216_Application; break; }
						case 2 : { swsType = _DEC_WS_AB74F1BC_DLL; break; }
						case 3 : { swsType = _DEC_WS_16CA79EF_Driver; break; }
						case 4 : { swsType = _DEC_WS_70A6A7EC_Font; break; }
						case 5 : { swsType = _DEC_WS_0127FD67_VxD; break; }
						case 7 : { swsType = _DEC_WS_801637CA_Static_library; break; }
						default : { swsType = _DEC_WS_629B9E5B_Unknown; }
					}
					fProp( gFixed, _DEC_WS_5C6365C4_File_Type, swsType + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( pui32V[9] ) + _DEC_WS_F505D88E____subtype_ + CPeFormat::Dec( pui32V[10] ), false );
					CSecureWString swsOs;
					switch ( pui32V[8] ) {
						case 0x00040004 : { swsOs = _DEC_WS_74B50691_Windows_NT__32_bit; break; }
						case 0x00040000 : { swsOs = _DEC_WS_03712763_Windows_NT; break; }
						case 0x00000004 : { swsOs = _DEC_WS_27F2096F_32_bit_Windows; break; }
						case 0x00010001 : { swsOs = _DEC_WS_AB90930B_16_bit_Windows_on_MS_DOS; break; }
						case 0x00010004 : { swsOs = _DEC_WS_72F7FE97_32_bit_Windows_on_MS_DOS; break; }
						default : { swsOs = CPeFormat::Hex( pui32V[8], 8 ); }
					}
					fProp( gFixed, _DEC_WS_B3B18083_Target_OS, swsOs, false );
					fProp( gFixed, _DEC_WS_7A230597_File_Date, (pui32V[11] || pui32V[12]) ? CPeFormat::Hex( (uint64_t( pui32V[11] ) << 32) | pui32V[12], 16 ) : _DEC_WS_C5CF792A_Not_set, false );
				}
				else { fProp( gFixed, _DEC_WS_1A8A9F7D_VS_FIXEDFILEINFO, _DEC_WS_FBBC5D1E_Not_present, false ); }
				vGroups.push_back( gFixed );
				CPePropertyGrid::MX_GROUP gStrings;
				std::wstring wsTable;
				for ( auto & aStr : F::VersionStrings( vnRoot ) ) {
					if ( aStr.wsTable != wsTable ) {
						if ( gStrings.swsTitle.size() ) { vGroups.push_back( gStrings ); }
						gStrings = CPePropertyGrid::MX_GROUP();
						wsTable = aStr.wsTable;
						uint16_t ui16Lang = 0;
						bool bLang = wsTable.size() == 8;
						CSecureWString swsLang;
						if ( bLang && ParseLanguage( _DEC_WS_C041DD02_0x + wsTable.substr( 0, 4 ), ui16Lang ) ) { swsLang = _DEC_WS_E1E89EA7___ + LanguageName( ui16Lang ) + _DEC_WS_C7CFF4D4___code_page_ + CSecureWString( wsTable.substr( 4 ) ) + _DEC_WS_90B077E1__; }
						gStrings.swsTitle = _DEC_WS_8876AFCC_StringFileInfo_ + CSecureWString( wsTable ) + swsLang;
					}
					fProp( gStrings, aStr.wsKey, aStr.wsValue, false );
				}
				if ( gStrings.swsTitle.size() ) { vGroups.push_back( gStrings ); }
				CPePropertyGrid::MX_GROUP gVar;
				gVar.swsTitle = _DEC_WS_8E3B96A3_VarFileInfo;
				for ( auto aPair : F::VersionTranslations( vnRoot ) ) {
					fProp( gVar, _DEC_WS_32F5CAB8_Translation, CPeFormat::Hex( aPair & 0xFFFF, 4 ) + _DEC_WS_E96CCF45__ + LanguageName( uint16_t( aPair & 0xFFFF ) ) + _DEC_WS_C7CFF4D4___code_page_ + CPeFormat::Dec( aPair >> 16 ), false );
				}
				if ( gVar.vProperties.size() ) { vGroups.push_back( gVar ); }
				m_swsPreviewTitle = _DEC_WS_1C56289C_Version_information + (bOk ? CSecureWString() : _DEC_WS_FBE947E0____the_resource_is_malformed_) + swsIncomplete;
				m_bShowGrid = true;
				m_bEditable = bOk;
				break;
			}
			case F::MX_RT_MESSAGETABLE : {
				if ( _bNoteOnly ) { break; }
				std::vector<F::MX_MESSAGE> vMsgs;
				const bool bOk = F::ParseMessageTable( vData, vMsgs );
				std::vector<CPeTable::MX_ROW> vRows;
				for ( size_t I = 0; I < vMsgs.size(); ++I ) {
					CPeTable::MX_ROW rRow;
					rRow.ui32Id = uint32_t( I );
					rRow.vCells = { CPeFormat::Hex( vMsgs[I].ui32Id, 8 ) + _DEC_WS_E1E89EA7___ + CPeFormat::Dec( vMsgs[I].ui32Id ) + _DEC_WS_90B077E1__, F::Escape( vMsgs[I].wsText ), vMsgs[I].bUnicode ? _DEC_WS_A71F1195_UTF_16 : _DEC_WS_E67EB72D_ANSI,
						CPeFormat::Dec( vMsgs[I].ui32Block ), BytesText( vMsgs[I].ui16Length ) };
					rRow.vColors = { CLR_INVALID, CLR_INVALID, crSubtle, crSubtle, crSubtle };
					vRows.push_back( std::move( rRow ) );
				}
				fColumns( { { _DEC_WS_ED603BFE_Message_ID, 140 }, { _DEC_WS_790009E3_Message, 300 }, { _DEC_WS_913E9B19_Encoding, 70 }, { _DEC_WS_42DAB826_Block, 50 }, { _DEC_WS_C70F8789_Entry_Size, 80 } }, 1 );
				m_ptDetail->SetRows( vRows );
				m_swsPreviewTitle = _DEC_WS_4085844C_Message_table + CPeFormat::Dot() + CPeFormat::Dec( vMsgs.size() ) + _DEC_WS_DAD857F2__messages + (bOk ? CSecureWString() : _DEC_WS_4B3F942F____the_table_is_malformed_) + swsIncomplete;
				m_bShowDetail = true;
				break;
			}
			default : {
				if ( _bNoteOnly ) { break; }
				const F::MX_DATA_FORMAT dfFormat = F::DetectFormat( vData );
				const bool bManifest = ui16Type == F::MX_RT_MANIFEST;
				const bool bText = bManifest || ui16Type == F::MX_RT_HTML || ui16Type == F::MX_RT_DLGINCLUDE || F::IsTextFormat( dfFormat );
				CPePropertyGrid::MX_GROUP gInfo;
				gInfo.swsTitle = bManifest ? _DEC_WS_5F8C0A16_Manifest : _DEC_WS_8D915389_Payload;
				fProp( gInfo, _DEC_WS_57F28B54_Size, BytesText( vData.size() ), false );
				if ( !bManifest ) {
					fProp( gInfo, _DEC_WS_863EA110_Detected_Format, F::FormatName( dfFormat ), false );
					gInfo.swsNote = _DEC_WS_BB4D8885_The_format_is_inferred_from_the_first_bytes_of_the_payload__it_is_a_guess__not_proof_of_what_the_data_means_;
					gInfo.crNote = crSubtle;
				}
				if ( bText && vData.size() <= 8 * 1024 * 1024 ) {
					F::MX_TEXT_ENCODING teEnc;
					const std::wstring wsText = F::DecodeText( vData, teEnc );
					fProp( gInfo, _DEC_WS_913E9B19_Encoding, F::EncodingName( teEnc ), false );
					m_prpPreview->SetText( wsText, bManifest || dfFormat == F::MX_DF_XML || ui16Type == F::MX_RT_HTML );
					m_bShowPreview = true;
					if ( bManifest ) {
						std::wstring wsErr;
						const bool bXml = F::CheckXml( wsText, wsErr );
						fProp( gInfo, _DEC_WS_A7539AE9_XML, bXml ? _DEC_WS_E9C14EBB_Well_formed : (_DEC_WS_56235269_Not_well_formed__ + wsErr), false );
						vGroups.push_back( gInfo );
						const F::MX_MANIFEST_INFO miInfo = F::ParseManifest( wsText );
						CPePropertyGrid::MX_GROUP gSettings;
						gSettings.swsTitle = _DEC_WS_1B8F4BD8_Interpreted_Settings;
						fProp( gSettings, _DEC_WS_7379C4E8_Execution_Level, miInfo.wsExecutionLevel.size() ? CSecureWString( miInfo.wsExecutionLevel ) : _DEC_WS_9372E215_Not_declared__asInvoker_, false );
						fProp( gSettings, _DEC_WS_97A47F0C_UI_Access, miInfo.wsUiAccess, false );
						fProp( gSettings, _DEC_WS_53EA3D32_Assembly_Identity, miInfo.wsIdentityName.size() ? CSecureWString( miInfo.wsIdentityName + _DEC_WS_E96CCF45__ + miInfo.wsIdentityVersion ) : CSecureWString(), false );
						CSecureWString swsDpi = miInfo.wsDpiAwareness;
						if ( miInfo.wsDpiAware.size() ) { swsDpi += (swsDpi.size() ? _DEC_WS_E49D400E___dpiAware_ : _DEC_WS_2D052AC4_dpiAware_) + miInfo.wsDpiAware; }
						fProp( gSettings, _DEC_WS_A11DDC2A_DPI_Awareness, swsDpi.size() ? swsDpi : _DEC_WS_896EA790_Not_declared__unaware_, false );
						CSecureWString swsOs;
						for ( auto & aOs : miInfo.vSupportedOs ) {
							if ( swsOs.size() ) { swsOs += _DEC_WS_43865999___; }
							swsOs += aOs;
						}
						fProp( gSettings, _DEC_WS_C0B26391_Compatibility, swsOs, false );
						CSecureWString swsDeps;
						for ( auto & aDep : miInfo.vDependencies ) {
							if ( swsDeps.size() ) { swsDeps += _DEC_WS_43865999___; }
							swsDeps += aDep;
						}
						fProp( gSettings, _DEC_WS_F23EAB75_Dependencies, swsDeps, false );
						fProp( gSettings, _DEC_WS_63D7A4AF_Long_Path_Awareness, miInfo.wsLongPathAware.size() ? CSecureWString( miInfo.wsLongPathAware ) : _DEC_WS_C5CF5B7E_Not_declared, false );
						vGroups.push_back( gSettings );
						m_bEditable = true;
					}
					else { vGroups.push_back( gInfo ); }
				}
				else {
					if ( dfFormat == F::MX_DF_BMP ) {
						std::vector<uint8_t> vDib;
						if ( F::DibFromBmpFile( vData, vDib ) ) {
							m_prpPreview->SetBitmap( std::make_shared<const std::vector<uint8_t>>( std::move( vDib ) ) );
							m_bShowPreview = m_bShowImageOptions = true;
						}
					}
					else if ( dfFormat == F::MX_DF_ICO ) {
						bool bCursor = false;
						std::vector<F::MX_ICO_IMAGE> vImages;
						if ( F::ParseIcoFile( vData, bCursor, vImages ) ) {
							std::vector<CPeResourcePreview::MX_RENDITION> vRends;
							for ( auto & aImg : vImages ) {
								CPeResourcePreview::MX_RENDITION rRend;
								rRend.bCursor = bCursor;
								rRend.spData = std::make_shared<const std::vector<uint8_t>>( F::PayloadForImage( aImg, bCursor ) );
								rRend.ui32Width = aImg.ui32Width;
								rRend.ui32Height = aImg.ui32Height;
								rRend.ui16HotX = bCursor ? aImg.ui16PlanesOrHotX : 0;
								rRend.ui16HotY = bCursor ? aImg.ui16BitCountOrHotY : 0;
								vRends.push_back( rRend );
							}
							fPreviewImages( vRends );
							m_bShowPreview = m_bShowImageOptions = true;
						}
					}
					if ( !m_bShowPreview ) {
						m_prpPreview->SetNone( _DEC_WS_12FEF32B_There_is_no_preview_for_this_data___Use_the_Raw_Data_tab_or_Open_in_Hex_ );
						m_bShowPreview = true;
					}
					vGroups.push_back( gInfo );
				}
				m_swsPreviewTitle = (bManifest ? _DEC_WS_2C27EB5C_Application_manifest : (CPeResources::TypeDisplayName( eEntry.idType ) + _DEC_WS_E96CCF45__ + eEntry.idName.Text())) + swsIncomplete;
				m_bShowGrid = true;
			}
		}
		if ( !_bNoteOnly && bFillGrid ) {
			m_ppgProperties->SetGroups( vGroups );
			if ( !m_bShowPreview ) { m_prpPreview->SetNone( std::wstring() ); }
		}
		if ( !m_bShowGrid && !_bNoteOnly && bFillGrid ) { m_ppgProperties->SetGroups( std::vector<CPePropertyGrid::MX_GROUP>() ); }
	}

	/**
	 * Fills the Properties tab for the selected entry.
	 **/
	void CPeResourcesPage::FillProperties() {
		if ( m_sSelEntry >= m_rResources.Entries().size() || !m_ppgProperties ) { return; }
		const CPeResources::MX_ENTRY & eEntry = m_rResources.Entries()[m_sSelEntry];
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		auto fProp = []( CPePropertyGrid::MX_GROUP &_gGroup, const CSecureWString &_swsLabel, const CSecureWString &_swsValue, bool _bMono ) {
			CPePropertyGrid::MX_PROPERTY pProp;
			pProp.swsLabel = _swsLabel;
			pProp.swsValue = _swsValue.size() ? _swsValue : CPeFormat::Dash();
			pProp.bMono = _bMono;
			_gGroup.vProperties.push_back( pProp );
		};
		CPePropertyGrid::MX_GROUP gId;
		gId.swsTitle = _DEC_WS_3CD67FC1_Resource_Identity;
		fProp( gId, _DEC_WS_2CECF817_Type, TypeLabel( eEntry.idType ) + (eEntry.idType.bName ? _DEC_WS_EC23E28F___string_ : _DEC_WS_E1E89EA7___ + CPeFormat::Dec( eEntry.idType.ui16Id ) + _DEC_WS_90B077E1__), false );
		fProp( gId, _DEC_WS_0F97789B_Name___ID, eEntry.idName.Text() + (eEntry.idName.bName ? _DEC_WS_EC23E28F___string_ : CSecureWString()), false );
		fProp( gId, _DEC_WS_2DAD13E3_Language, LanguageName( eEntry.ui16Lang ) + _DEC_WS_E1E89EA7___ + CPeFormat::Hex( eEntry.ui16Lang, 4 ) + _DEC_WS_90B077E1__, false );
		fProp( gId, _DEC_WS_F52A1E24_Language_ID, CPeFormat::Dec( eEntry.ui16Lang ), false );
		fProp( gId, _DEC_WS_7BA08662_Code_Page, CPeFormat::Dec( eEntry.ui32CodePage ), false );
		fProp( gId, _DEC_WS_15CEB50B_Data_Size, BytesText( eEntry.Data().size() ), false );
		CSecureWString swsState;
		switch ( eEntry.ui32State ) {
			case CPeResources::MX_S_ADDED : { swsState = _DEC_WS_9E9BB89B_Added__pending_; break; }
			case CPeResources::MX_S_MODIFIED : { swsState = _DEC_WS_DE6C38AB_Modified__pending_; break; }
			default : { swsState = _DEC_WS_125FCC89_Unmodified; }
		}
		fProp( gId, _DEC_WS_766E68AE_Working_State, swsState, false );
		vGroups.push_back( gId );

		CPePropertyGrid::MX_GROUP gMap;
		gMap.swsTitle = _DEC_WS_CA605CD4_Directory_and_Data_Mapping;
		if ( eEntry.bInFile ) {
			const bool bPending = eEntry.ui32State != CPeResources::MX_S_ORIGINAL;
			fProp( gMap, _DEC_WS_7ADB02EC_Data_Entry_RVA, CPeFormat::Hex( eEntry.ui32DataEntryRva, 8 ), true );
			fProp( gMap, _DEC_WS_5B59CD27_Directory_Entry_Offset, eEntry.bEntryOffset ? CPeFormat::Hex( eEntry.ui64EntryFileOffset, 8 ) : CSecureWString(), true );
			fProp( gMap, _DEC_WS_F3E59B31_Data_RVA, bPending ? (CPeFormat::Hex( eEntry.ui32DataRva, 8 ) + _DEC_WS_2C197E98___original__pending_rebuild_) : CPeFormat::Hex( eEntry.ui32DataRva, 8 ), true );
			fProp( gMap, _DEC_WS_7A0DC64C_File_Offset, eEntry.bFileOffset ? (CPeFormat::Hex( eEntry.ui64FileOffset, 8 ) + (bPending ? _DEC_WS_5AD51B8F___original_ : CSecureWString())) : _DEC_WS_90B716F6_Not_backed_by_file_data, true );
			fProp( gMap, _DEC_WS_B7E78060_Original_Payload_Size, BytesText( eEntry.ui32OriginalSize ), false );
			fProp( gMap, _DEC_WS_B4D48994_Reserved, CPeFormat::Hex( eEntry.ui32Reserved, 8 ), true );
		}
		else {
			fProp( gMap, _DEC_WS_7ADB02EC_Data_Entry_RVA, _DEC_WS_F3FACF60_Pending_rebuild, false );
			fProp( gMap, _DEC_WS_F3E59B31_Data_RVA, _DEC_WS_F3FACF60_Pending_rebuild, false );
			fProp( gMap, _DEC_WS_7A0DC64C_File_Offset, _DEC_WS_F3FACF60_Pending_rebuild, false );
			fProp( gMap, _DEC_WS_B7E78060_Original_Payload_Size, _DEC_WS_CCD3AFC6_New_resource, false );
			fProp( gMap, _DEC_WS_B4D48994_Reserved, CPeFormat::Hex( eEntry.ui32Reserved, 8 ), true );
		}
		if ( !eEntry.bReadable ) {
			gMap.swsNote = _DEC_WS_B928CF02_The_declared_payload_extends_beyond_the_data_stored_in_the_file__only_the_bytes_that_exist_were_read_;
			gMap.crNote = RGB( 0xC4, 0x2B, 0x1C );
		}
		vGroups.push_back( gMap );
		if ( m_rResources.Issues().size() ) {
			CPePropertyGrid::MX_GROUP gIssues;
			gIssues.swsTitle = _DEC_WS_28028AA1_Resource_Directory_Issues;
			for ( size_t I = 0; I < m_rResources.Issues().size() && I < 12; ++I ) { fProp( gIssues, _DEC_WS_2FB37AFB_Issue_ + CPeFormat::Dec( I + 1 ), m_rResources.Issues()[I], false ); }
			vGroups.push_back( gIssues );
		}
		m_ppgProperties->SetGroups( vGroups );
	}

	/**
	 * Opens an inline panel.
	 *
	 * \param _ui32Panel The panel (MX_PANEL).
	 **/
	void CPeResourcesPage::OpenPanel( uint32_t _ui32Panel ) {
		if ( !m_pwPanelType || !m_pwPanelFormat || !m_pwPanelName || !m_pwPanelLang || !m_pwPanelPath || !m_pwPanelOk || !m_pwPanelCancel || !m_ptPanelTable ) { return; }
		m_ui32Panel = _ui32Panel;
		m_swsPanelMessage.clear();
		m_bPanelError = false;
		const bool bSel = m_sSelEntry < m_rResources.Entries().size();
		const std::filesystem::path pSource( m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring() );
		const std::wstring wsDir = pSource.has_parent_path() ? pSource.parent_path().wstring() : std::wstring();
		auto fJoin = [&]( const std::wstring &_wsName ) {
			if ( wsDir.empty() ) { return _wsName; }
			return (std::filesystem::path( wsDir ) / _wsName).wstring();
		};
		switch ( _ui32Panel ) {
			case MX_P_ADD : {
				::SetWindowTextW( m_pwPanelType->Wnd(), TypeLabel( RID::Number( F::MX_RT_RCDATA ) ).c_str() );
				::SetWindowTextW( m_pwPanelName->Wnd(), CSecureWString().c_str() );
				::SendMessageW( m_pwPanelLang->Wnd(), CB_RESETCONTENT, 0, 0 );
				std::vector<uint16_t> vLangs = m_vLangChoices;
				for ( uint16_t ui16Lang : { uint16_t( 0 ), uint16_t( 1033 ) } ) {
					if ( std::find( vLangs.begin(), vLangs.end(), ui16Lang ) == vLangs.end() ) { vLangs.push_back( ui16Lang ); }
				}
				for ( auto aLang : vLangs ) { ::SendMessageW( m_pwPanelLang->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(LanguageLabel( aLang ).c_str()) ); }
				const uint16_t ui16Default = bSel ? m_rResources.Entries()[m_sSelEntry].ui16Lang : (m_vLangChoices.size() ? m_vLangChoices[0] : 1033);
				::SetWindowTextW( m_pwPanelLang->Wnd(), LanguageLabel( ui16Default ).c_str() );
				::SetWindowTextW( m_pwPanelPath->Wnd(), CSecureWString().c_str() );
				m_swsPanelMessage = _DEC_WS_86D0AEA6_ICO_and_CUR_files_added_as_an_Icon_Group_or_Cursor_Group_become_a_group_plus_one_image_resource_per_image___BMP_files_lose_their_file_header__UTF_16_manifests_are_stored_as_UTF_8__and_CSV_files__ID_Value__become_string_table_blocks___Other_files_are_stored_as_they_are_;
				break;
			}
			case MX_P_REPLACE : {
				if ( !bSel ) {
					m_ui32Panel = MX_P_NONE;
					break;
				}
				::SetWindowTextW( m_pwPanelPath->Wnd(), CSecureWString().c_str() );
				const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
				if ( IsType( eEntry.idType, F::MX_RT_GROUP_ICON ) || IsType( eEntry.idType, F::MX_RT_GROUP_CURSOR ) ) {
					m_swsPanelMessage = _DEC_WS_51FE5B7D_The_file__ICO_or_CUR__replaces_the_whole_group_in_one_transaction__its_images_overwrite_the_images_only_this_group_uses__extra_images_get_new_IDs__and_images_left_unused_are_removed_;
				}
				else if ( IsType( eEntry.idType, F::MX_RT_ICON ) || IsType( eEntry.idType, F::MX_RT_CURSOR ) ) {
					m_swsPanelMessage = _DEC_WS_D332FFB2_The_first_image_of_an_ICO_or_CUR_file__or_a_raw_image_payload__replaces_this_image__and_the_groups_that_refer_to_it_are_updated_in_the_same_transaction_;
				}
				else if ( IsType( eEntry.idType, F::MX_RT_BITMAP ) ) { m_swsPanelMessage = _DEC_WS_C1C056AC_A_BMP_file_loses_its_14_byte_file_header__a_raw_DIB_is_stored_as_it_is_; }
				else if ( IsType( eEntry.idType, F::MX_RT_STRING ) ) { m_swsPanelMessage = _DEC_WS_2212300B_A_CSV_file__ID_Value__is_serialized_into_this_block__its_IDs_must_belong_to_the_block___A_binary_block_is_stored_as_it_is_; }
				else if ( IsType( eEntry.idType, F::MX_RT_MANIFEST ) ) { m_swsPanelMessage = _DEC_WS_7242BB01_UTF_16_manifests_are_converted_to_UTF_8_; }
				else { m_swsPanelMessage = _DEC_WS_42411AC0_The_file_is_stored_as_the_new_payload_without_conversion___The_type__name__and_language_stay_the_same_; }
				break;
			}
			case MX_P_EXTRACT : {
				if ( !bSel ) {
					m_ui32Panel = MX_P_NONE;
					break;
				}
				m_vFormats = FormatsFor( m_sSelEntry );
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_RESETCONTENT, 0, 0 );
				for ( auto & aFmt : m_vFormats ) { ::SendMessageW( m_pwPanelFormat->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(aFmt.swsName.c_str()) ); }
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_SETCURSEL, 0, 0 );
				::SetWindowTextW( m_pwPanelPath->Wnd(), fJoin( SuggestedName( m_sSelEntry, m_vFormats.size() ? m_vFormats[0].wsExtension : _DEC_WS_34CF84EE__bin.c_str() ) ).c_str() );
				m_swsPanelMessage = _DEC_WS_F7603CC0_Native_formats_rebuild_the_file_headers_and_containers__ICO__CUR__and_BMP_headers__CSV__or_a_text_report____Raw_extraction_writes_the_payload_bytes_unchanged_;
				break;
			}
			case MX_P_EXTRACT_ALL : {
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_RESETCONTENT, 0, 0 );
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_DEC_WS_025FA959_Native_formats__where_supported_.c_str()) );
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(_DEC_WS_47CE39F5_Raw_payloads___bin_.c_str()) );
				::SendMessageW( m_pwPanelFormat->Wnd(), CB_SETCURSEL, 0, 0 );
				const std::wstring wsStem = pSource.has_stem() ? pSource.stem().wstring() : _DEC_WS_FDD4FAB4_PE.c_str();
				::SetWindowTextW( m_pwPanelPath->Wnd(), fJoin( wsStem + _DEC_WS_200BC810__Resources.c_str() ).c_str() );
				m_swsPanelMessage = _DEC_WS_49FA5F4D_Files_are_written_as__folder___type___name___language___extension____Names_are_made_safe_for_the_file_system__and_colliding_names_get_a_numeric_suffix___Existing_files_with_the_same_names_are_replaced_;
				break;
			}
			case MX_P_DELETE : {
				if ( !bSel ) {
					m_ui32Panel = MX_P_NONE;
					break;
				}
				bool bBlocked = false;
				m_swsPanelMessage = m_rResources.DeleteConsequences( m_sSelEntry, bBlocked );
				m_bPanelError = bBlocked;
				if ( !bBlocked ) { m_swsPanelMessage += _DEC_WS_8D775309___The_deletion_is_staged__the_file_on_disk_is_not_changed_; }
				::EnableWindow( m_pwPanelOk->Wnd(), bBlocked ? FALSE : TRUE );
				break;
			}
			case MX_P_REVIEW : {
				FillReview();
				break;
			}
			default : {}
		}
		if ( m_ui32Panel != MX_P_DELETE ) { ::EnableWindow( m_pwPanelOk->Wnd(), TRUE ); }
		CSecureWString swsOk;
		switch ( m_ui32Panel ) {
			case MX_P_ADD : { swsOk = _DEC_WS_760A35D2_Stage_Add; break; }
			case MX_P_REPLACE : { swsOk = _DEC_WS_8FD7955D_Stage_Replace; break; }
			case MX_P_EXTRACT : { swsOk = _DEC_WS_F1E70842_Extract; break; }
			case MX_P_EXTRACT_ALL : { swsOk = _DEC_WS_99E9F8A2_Extract_All; break; }
			case MX_P_DELETE : { swsOk = _DEC_WS_A326A390_Stage_Delete; break; }
			default : { swsOk = _DEC_WS_D736D92D_OK; }
		}
		::SetWindowTextW( m_pwPanelOk->Wnd(), swsOk.c_str() );
		::SetWindowTextW( m_pwPanelCancel->Wnd(), (m_ui32Panel == MX_P_REVIEW ? _DEC_WS_D2C0AEC0_Close : _DEC_WS_51BAC044_Cancel).c_str() );
		Layout();
		if ( m_ui32Panel == MX_P_ADD ) { ::SetFocus( m_pwPanelName->Wnd() ); }
		else if ( m_ui32Panel == MX_P_REPLACE || m_ui32Panel == MX_P_EXTRACT || m_ui32Panel == MX_P_EXTRACT_ALL ) { ::SetFocus( m_pwPanelPath->Wnd() ); }
	}

	/**
	 * Performs the action of the open panel.
	 **/
	void CPeResourcesPage::PanelOk() {
		if ( !m_pwPanelPath || !m_pwPanelFormat || !m_pwPanelType || !m_pwPanelName || !m_pwPanelLang ) { return; }
		m_bPanelError = true;
		const std::wstring wsPath = ControlText( m_pwPanelPath );
		std::wstring wsError;
		switch ( m_ui32Panel ) {
			case MX_P_ADD : {
				RID idType, idName;
				const std::wstring wsType = ControlText( m_pwPanelType );
				bool bType = false;
				for ( uint16_t ui16Type : { F::MX_RT_CURSOR, F::MX_RT_BITMAP, F::MX_RT_ICON, F::MX_RT_MENU, F::MX_RT_DIALOG, F::MX_RT_STRING, F::MX_RT_ACCELERATOR, F::MX_RT_RCDATA,
					F::MX_RT_MESSAGETABLE, F::MX_RT_GROUP_CURSOR, F::MX_RT_GROUP_ICON, F::MX_RT_VERSION, F::MX_RT_MANIFEST } ) {
					if ( wsType == std::wstring( TypeLabel( RID::Number( ui16Type ) ).c_str() ) || wsType == F::TypeConstant( ui16Type ) ) {
						idType = RID::Number( ui16Type );
						bType = true;
						break;
					}
				}
				if ( !bType && !RID::Parse( wsType, idType ) ) {
					m_swsPanelMessage = _DEC_WS_CF99D6CA_Enter_a_resource_type__choose_one_from_the_list__or_type_a_number__1___65535__or_a_name_;
					break;
				}
				if ( !RID::Parse( ControlText( m_pwPanelName ), idName ) ) {
					m_swsPanelMessage = _DEC_WS_C7FCB0F5_Enter_a_name_or_ID__a_number_from_1_to_65535__optionally_with____or_a_string_;
					break;
				}
				uint16_t ui16Lang = 0;
				if ( !ParseLanguage( ControlText( m_pwPanelLang ), ui16Lang ) ) {
					m_swsPanelMessage = _DEC_WS_4F832323_Enter_a_language_ID_as_a_number__1033__or_in_hexadecimal__0x0409___or_choose_one_from_the_list_;
					break;
				}
				std::vector<uint8_t> vFile;
				if ( wsPath.empty() ) {
					m_swsPanelMessage = _DEC_WS_46165BBB_Choose_the_source_file_;
					break;
				}
				if ( !ReadFileBytes( wsPath, vFile, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				if ( !m_rResources.ImportAdd( idType, idName, ui16Lang, vFile, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				m_ui32Panel = MX_P_NONE;
				m_swsPanelMessage.clear();
				m_mHay.clear();
				const size_t sNew = m_rResources.Find( IsType( idType, F::MX_RT_GROUP_ICON ) || IsType( idType, F::MX_RT_GROUP_CURSOR ) ? idType : idType, idName, ui16Lang );
				if ( sNew != SIZE_MAX ) { m_ui64SelKey = m_rResources.Entries()[sNew].ui64Key; }
				Refresh();
				if ( sNew != SIZE_MAX ) { SelectEntry( m_rResources.FindKey( m_ui64SelKey ) ); }
				break;
			}
			case MX_P_REPLACE : {
				std::vector<uint8_t> vFile;
				if ( wsPath.empty() ) {
					m_swsPanelMessage = _DEC_WS_46165BBB_Choose_the_source_file_;
					break;
				}
				if ( !ReadFileBytes( wsPath, vFile, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				if ( !m_rResources.ImportReplace( m_sSelEntry, vFile, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				m_ui32Panel = MX_P_NONE;
				m_swsPanelMessage.clear();
				m_sPreviewSel = SIZE_MAX;
				Refresh();
				break;
			}
			case MX_P_EXTRACT : {
				const LRESULT lrFmt = ::SendMessageW( m_pwPanelFormat->Wnd(), CB_GETCURSEL, 0, 0 );
				if ( lrFmt < 0 || size_t( lrFmt ) >= m_vFormats.size() || wsPath.empty() ) {
					m_swsPanelMessage = _DEC_WS_595B2046_Choose_a_format_and_a_destination_;
					break;
				}
				std::vector<uint8_t> vOut;
				std::wstring wsExt;
				if ( !BuildFile( m_sSelEntry, m_vFormats[size_t( lrFmt )].bNative, vOut, wsExt ) ) {
					m_swsPanelMessage = _DEC_WS_DB75C993_The_resource_could_not_be_converted_to_this_format__an_image_it_refers_to_may_be_missing__or_its_data_may_be_malformed____Choose_the_raw_format_instead_;
					break;
				}
				if ( !WriteFileBytes( wsPath, vOut, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				m_bPanelError = false;
				m_swsPanelMessage = _DEC_WS_A53DFDE7_Saved_ + BytesText( vOut.size() ) + _DEC_WS_0B85E70E__to_ + wsPath;
				break;
			}
			case MX_P_EXTRACT_ALL : {
				if ( wsPath.empty() ) {
					m_swsPanelMessage = _DEC_WS_6C9508AA_Choose_a_folder_;
					break;
				}
				const bool bNative = ::SendMessageW( m_pwPanelFormat->Wnd(), CB_GETCURSEL, 0, 0 ) == 0;
				std::error_code ecErr;
				const std::filesystem::path pRoot( wsPath );
				std::filesystem::create_directories( pRoot, ecErr );
				if ( ecErr || !std::filesystem::is_directory( pRoot, ecErr ) ) {
					m_swsPanelMessage = _DEC_WS_93A35B6B_The_folder_could_not_be_created__ + wsPath;
					break;
				}
				std::map<std::wstring, std::map<std::wstring, std::wstring>> mUsed;
				auto fUnique = [&]( const std::wstring &_wsParent, const std::wstring &_wsOriginal, const std::wstring &_wsSafe ) {
					auto & mDir = mUsed[_wsParent];
					std::wstring wsName = _wsSafe;
					for ( uint32_t I = 2; I < 100000; ++I ) {
						auto aIt = mDir.find( wsName );
						if ( aIt == mDir.end() ) {
							mDir[wsName] = _wsOriginal;
							break;
						}
						if ( aIt->second == _wsOriginal ) { break; }
						wsName = _wsSafe + _DEC_WS_65BFB3B6__.c_str() + F::Dec( I );
					}
					return wsName;
				};
				size_t sWritten = 0, sFailed = 0, sFallback = 0;
				for ( size_t I = 0; I < m_rResources.Entries().size(); ++I ) {
					const auto & eEntry = m_rResources.Entries()[I];
					const std::wstring wsTypeKey = eEntry.idType.bName ? _DEC_WS_83C7E178_s_.c_str() + eEntry.idType.wsName : _DEC_WS_7CAB8D64_n_.c_str() + F::Dec( eEntry.idType.ui16Id );
					const std::wstring wsTypeSafe = eEntry.idType.bName ? SanitizeName( eEntry.idType.wsName ) : (F::TypeConstant( eEntry.idType.ui16Id ).size() ? F::TypeConstant( eEntry.idType.ui16Id ) : F::Dec( eEntry.idType.ui16Id ));
					const std::wstring wsTypeDir = fUnique( pRoot.wstring(), wsTypeKey, wsTypeSafe );
					const std::filesystem::path pType = pRoot / wsTypeDir;
					const std::wstring wsNameKey = eEntry.idName.bName ? _DEC_WS_83C7E178_s_.c_str() + eEntry.idName.wsName : _DEC_WS_7CAB8D64_n_.c_str() + F::Dec( eEntry.idName.ui16Id );
					const std::wstring wsNameDir = fUnique( pType.wstring(), wsNameKey, eEntry.idName.bName ? SanitizeName( eEntry.idName.wsName ) : F::Dec( eEntry.idName.ui16Id ) );
					const std::filesystem::path pName = pType / wsNameDir;
					std::filesystem::create_directories( pName, ecErr );
					std::vector<uint8_t> vOut;
					std::wstring wsExt;
					if ( !BuildFile( I, bNative, vOut, wsExt ) ) {
						++sFallback;
						BuildFile( I, false, vOut, wsExt );
					}
					const std::filesystem::path pFile = pName / (F::Dec( eEntry.ui16Lang ) + wsExt);
					if ( WriteFileBytes( pFile.wstring(), vOut, wsError ) ) { ++sWritten; }
					else { ++sFailed; }
				}
				m_bPanelError = sFailed != 0;
				m_swsPanelMessage = _DEC_WS_0E0BFA3E_Extracted_ + CPeFormat::Dec( sWritten ) + _DEC_WS_CC96326D__files_to_ + wsPath + _DEC_WS_0ED4E242__;
				if ( sFallback ) { m_swsPanelMessage += _DEC_WS_EF331695___ + CPeFormat::Dec( sFallback ) + _DEC_WS_5B9A0FA0__resources_could_not_be_converted_and_were_written_raw___bin__; }
				if ( sFailed ) { m_swsPanelMessage += _DEC_WS_EF331695___ + CPeFormat::Dec( sFailed ) + _DEC_WS_C189E2ED__files_could_not_be_written_; }
				break;
			}
			case MX_P_DELETE : {
				if ( !m_rResources.Delete( m_sSelEntry, wsError ) ) {
					m_swsPanelMessage = wsError;
					break;
				}
				m_ui32Panel = MX_P_NONE;
				m_swsPanelMessage.clear();
				m_sPreviewSel = SIZE_MAX;
				if ( m_sSelEntry < m_rResources.Entries().size() ) { m_ui64SelKey = m_rResources.Entries()[m_sSelEntry].ui64Key; }
				else if ( m_rResources.Entries().size() ) { m_ui64SelKey = m_rResources.Entries().back().ui64Key; }
				else { m_ui64SelKey = 0; }
				Refresh();
				break;
			}
			default : {}
		}
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Lets the user choose the file or folder for the open panel.
	 **/
	void CPeResourcesPage::PanelBrowse() {
		if ( !m_pwPanelPath || !m_pwPanelFormat ) { return; }
		std::wstring wsCurrent = ControlText( m_pwPanelPath );
		if ( m_ui32Panel == MX_P_EXTRACT_ALL ) {
			std::wstring wsName( MAX_PATH + 2, L'\0' );
			const CSecureWString swsTitle = _DEC_WS_7806A3D7_Select_the_folder_for_the_extracted_resources;
			BROWSEINFOW biInfo = {};
			biInfo.hwndOwner = Wnd();
			biInfo.pszDisplayName = wsName.data();
			biInfo.lpszTitle = swsTitle.c_str();
			biInfo.ulFlags = BIF_RETURNONLYFSDIRS;
			LPITEMIDLIST lpilList = ::SHBrowseForFolderW( &biInfo );
			if ( lpilList ) {
				if ( ::SHGetPathFromIDListW( lpilList, wsName.data() ) ) {
					wsName.resize( ::wcslen( wsName.c_str() ) );
					::SetWindowTextW( m_pwPanelPath->Wnd(), wsName.c_str() );
				}
				::CoTaskMemFree( lpilList );
			}
			return;
		}
		std::wstring wsFile( 0x8000, L'\0' );
		const size_t sCopy = std::min<size_t>( wsCurrent.size(), wsFile.size() - 2 );
		std::copy( wsCurrent.begin(), wsCurrent.begin() + sCopy, wsFile.begin() );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		std::wstring wsFilter;
		if ( m_ui32Panel == MX_P_EXTRACT ) {
			const LRESULT lrFmt = ::SendMessageW( m_pwPanelFormat->Wnd(), CB_GETCURSEL, 0, 0 );
			const MX_FORMAT fFmt = (lrFmt >= 0 && size_t( lrFmt ) < m_vFormats.size()) ? m_vFormats[size_t( lrFmt )] : MX_FORMAT();
			std::wstring wsPattern( 1, L'*' );
			wsPattern += fFmt.wsExtension.size() ? fFmt.wsExtension : std::wstring( _DEC_WS_34CF84EE__bin.c_str() );
			wsFilter = MakeFilter( fFmt.swsName.size() ? fFmt.swsName : _DEC_WS_45E79640_Resource, wsPattern );
			ofnFile.lpstrFilter = wsFilter.c_str();
			ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
			if ( ::GetSaveFileNameW( &ofnFile ) ) { ::SetWindowTextW( m_pwPanelPath->Wnd(), ofnFile.lpstrFile ); }
		}
		else {
			std::wstring wsPattern( 1, L'*' );
			wsPattern.push_back( L'.' );
			wsPattern.push_back( L'*' );
			wsFilter = MakeFilter( _DEC_WS_1A9EFDA7_Resource_files, wsPattern );
			ofnFile.lpstrFilter = wsFilter.c_str();
			ofnFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
			if ( ::GetOpenFileNameW( &ofnFile ) ) { ::SetWindowTextW( m_pwPanelPath->Wnd(), ofnFile.lpstrFile ); }
		}
	}

	/**
	 * Fills the review table and summary.
	 **/
	void CPeResourcesPage::FillReview() {
		if ( !m_ptPanelTable ) { return; }
		const std::vector<CPeResources::MX_CHANGE> vChanges = m_rResources.Changes();
		std::vector<CPeTable::MX_ROW> vRows;
		const CSecureWString swsArrow = _DEC_WS_E96CCF45__ + CSecureWString( 1, wchar_t( 0x2192 ) ) + _DEC_WS_E96CCF45__;
		for ( size_t I = 0; I < vChanges.size() && I < 10000; ++I ) {
			const CPeResources::MX_CHANGE & cChange = vChanges[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsOp, swsSize, swsCons;
			COLORREF crOp = CLR_INVALID;
			switch ( cChange.ui32Kind ) {
				case CPeResources::MX_C_ADDED : {
					swsOp = _DEC_WS_0A7EBFEF_Added;
					crOp = RGB( 0x2E, 0x8B, 0x4F );
					swsSize = BytesText( cChange.ui64NewSize );
					break;
				}
				case CPeResources::MX_C_DELETED : {
					swsOp = _DEC_WS_248677AF_Deleted;
					crOp = RGB( 0xC4, 0x2B, 0x1C );
					swsSize = BytesText( cChange.ui64OldSize ) + swsArrow + _DEC_WS_F4DBDF21_0;
					break;
				}
				default : {
					swsOp = _DEC_WS_A61D0EFA_Modified;
					crOp = RGB( 0xC0, 0x5A, 0x0C );
					const int64_t i64Delta = int64_t( cChange.ui64NewSize ) - int64_t( cChange.ui64OldSize );
					swsSize = BytesText( cChange.ui64OldSize ) + swsArrow + BytesText( cChange.ui64NewSize ) + _DEC_WS_E1E89EA7___ + (i64Delta < 0 ? _DEC_WS_B87C3DF7____ : _DEC_WS_7EBE16CD__) + F::Dec( uint64_t( i64Delta < 0 ? -i64Delta : i64Delta ) ) + _DEC_WS_90B077E1__;
				}
			}
			const bool bImage = IsType( cChange.idType, F::MX_RT_ICON ) || IsType( cChange.idType, F::MX_RT_CURSOR );
			const bool bGroup = IsType( cChange.idType, F::MX_RT_GROUP_ICON ) || IsType( cChange.idType, F::MX_RT_GROUP_CURSOR );
			if ( bImage ) {
				const size_t sNow = m_rResources.Find( cChange.idType, cChange.idName, cChange.ui16Lang );
				const std::vector<size_t> vRefs = sNow == SIZE_MAX ? std::vector<size_t>() : m_rResources.ReferencingGroups( sNow );
				if ( vRefs.size() ) {
					swsCons = _DEC_WS_BF1DF51E_Used_by_;
					for ( size_t J = 0; J < vRefs.size() && J < 4; ++J ) {
						if ( J ) { swsCons += _DEC_WS_43865999___; }
						swsCons += _DEC_WS_020F393E_group_ + m_rResources.Entries()[vRefs[J]].idName.Text();
					}
				}
				else { swsCons = cChange.ui32Kind == CPeResources::MX_C_DELETED ? _DEC_WS_B78417F1_No_longer_part_of_the_image : _DEC_WS_0AB84F76_Not_referenced_by_any_group; }
			}
			else if ( bGroup ) {
				const size_t sNow = m_rResources.Find( cChange.idType, cChange.idName, cChange.ui16Lang );
				if ( sNow != SIZE_MAX ) {
					std::vector<F::MX_GROUP_ENTRY> vGroup;
					F::ParseGroup( m_rResources.Entries()[sNow].Data(), IsType( cChange.idType, F::MX_RT_GROUP_CURSOR ), vGroup );
					swsCons = _DEC_WS_6F30DE3A_Refers_to_images;
					for ( size_t J = 0; J < vGroup.size() && J < 8; ++J ) { swsCons += (J ? _DEC_WS_F9F53346____ : _DEC_WS_763A472F___) + CPeFormat::Dec( vGroup[J].ui16Id ); }
				}
				else { swsCons = _DEC_WS_147208AA_Its_exclusive_images_are_removed_with_it; }
			}
			else if ( IsType( cChange.idType, F::MX_RT_VERSION ) ) { swsCons = _DEC_WS_EFFD5B1B_Shown_in_the_file___s_Properties_dialog; }
			else if ( IsType( cChange.idType, F::MX_RT_MANIFEST ) ) { swsCons = _DEC_WS_BD311A46_Changes_how_Windows_loads_the_application; }
			rRow.vCells = { CPeResources::TypeConstantName( cChange.idType ), cChange.idName.Text(), LanguageLabel( cChange.ui16Lang ), swsOp, swsSize, swsCons.size() ? swsCons : CPeFormat::Dash() };
			rRow.vColors = { CLR_INVALID, CLR_INVALID, CLR_INVALID, crOp, CLR_INVALID, Colors().crSubtle };
			vRows.push_back( std::move( rRow ) );
		}
		m_ptPanelTable->SetRows( vRows );
		m_vReviewLines.clear();
		const std::vector<std::wstring> vLabels = m_rResources.TransactionLabels();
		m_vReviewLines.push_back( CPeFormat::Dec( vChanges.size() ) + _DEC_WS_7E72AB9D__changed_entries_from_ + CPeFormat::Dec( vLabels.size() ) + _DEC_WS_62FF007E__transactions_ );
		bool bCanSave = false;
		if ( vChanges.size() && m_ppoPeObject ) {
			std::vector<uint8_t> vFile;
			std::wstring wsError;
			if ( !ReadFileBytes( m_ppoPeObject->GetPath(), vFile, wsError ) ) { m_vReviewLines.push_back( _DEC_WS_10409D9C_Layout__ + wsError ); }
			else {
				CPeResources::MX_PLAN pPlan;
				const bool bPlan = m_rResources.PlanRebuild( vFile, pPlan );
				m_vReviewLines.push_back( _DEC_WS_10409D9C_Layout__ + pPlan.wsReason );
				if ( bPlan && pPlan.ui32Method != CPeResources::MX_RM_IMPOSSIBLE && pPlan.ui32Method != CPeResources::MX_RM_NONE ) {
					bCanSave = true;
					m_vReviewLines.push_back( _DEC_WS_D8A475D8_File_size__ + BytesText( pPlan.ui64OldFileSize ) + swsArrow + BytesText( pPlan.ui64NewFileSize ) +
						(pPlan.bChecksumUpdated ? _DEC_WS_4CC0BF9D___the_PE_checksum_will_be_recomputed : _DEC_WS_50E8FA25___the_PE_checksum_is_0_and_stays_0) );
					if ( pPlan.bSignatureRemoved ) { m_vReviewLines.push_back( _DEC_WS_3B0BA0D0_Signature__the_Authenticode_certificate_table_will_be_removed__the_file_must_be_signed_again__ ); }
					else if ( pPlan.bSignatureInvalidated ) { m_vReviewLines.push_back( _DEC_WS_74EA3A69_Signature__the_Authenticode_signature_will_no_longer_be_valid__the_file_must_be_signed_again__ ); }
					else { m_vReviewLines.push_back( _DEC_WS_87AA193E_Signature__the_file_is_not_signed_ ); }
				}
				if ( vFile.size() != m_ppoPeObject->FileSize() ) {
					bCanSave = false;
					m_vReviewLines.push_back( _DEC_WS_33D826D0_The_file_on_disk_changed_since_it_was_opened__reopen_it_before_saving_a_copy_ );
				}
			}
		}
		m_vReviewLines.push_back( _DEC_WS_D3EC67BF_Saving_writes_a_rebuilt_copy_to_a_new_file__the_opened_file_is_never_modified_ );
		if ( m_pwPanelSave ) { ::EnableWindow( m_pwPanelSave->Wnd(), bCanSave ? TRUE : FALSE ); }
	}

	/**
	 * Rebuilds the file with the pending changes and writes it to a new path chosen by the user.
	 **/
	void CPeResourcesPage::SaveCopy() {
		if ( !m_ppoPeObject || !m_rResources.HasChanges() ) { return; }
		m_bPanelError = true;
		const std::filesystem::path pSource( m_ppoPeObject->GetPath() );
		std::wstring wsSuggested = pSource.has_stem() ? (pSource.stem().wstring() + _DEC_WS_71AB29CC__modified.c_str() + pSource.extension().wstring()) : std::wstring( _DEC_WS_CE260203_modified_exe.c_str() );
		std::wstring wsFile( 0x8000, L'\0' );
		const std::wstring wsInitial = pSource.has_parent_path() ? (pSource.parent_path() / wsSuggested).wstring() : wsSuggested;
		std::copy( wsInitial.begin(), wsInitial.begin() + std::min<size_t>( wsInitial.size(), wsFile.size() - 2 ), wsFile.begin() );
		std::wstring wsPattern( 1, L'*' );
		wsPattern += pSource.has_extension() ? pSource.extension().wstring() : std::wstring( _DEC_WS_F58B68F3__exe.c_str() );
		const std::wstring wsFilter = MakeFilter( _DEC_WS_E18CC403_PE_files, wsPattern );
		OPENFILENAMEW ofnFile = { sizeof( ofnFile ) };
		ofnFile.hwndOwner = Wnd();
		ofnFile.lpstrFile = wsFile.data();
		ofnFile.nMaxFile = DWORD( wsFile.size() );
		ofnFile.lpstrFilter = wsFilter.c_str();
		ofnFile.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
		if ( !::GetSaveFileNameW( &ofnFile ) ) { return; }
		const std::wstring wsTarget = ofnFile.lpstrFile;
		std::error_code ecErr;
		if ( std::filesystem::exists( wsTarget, ecErr ) && std::filesystem::equivalent( wsTarget, pSource, ecErr ) && !ecErr ) {
			m_swsPanelMessage = _DEC_WS_3857DAEA_The_copy_cannot_replace_the_opened_file___Choose_a_different_name_;
			Layout();
			return;
		}
		std::vector<uint8_t> vFile;
		std::wstring wsError;
		if ( !ReadFileBytes( pSource.wstring(), vFile, wsError ) ) {
			m_swsPanelMessage = wsError;
			Layout();
			return;
		}
		if ( vFile.size() != m_ppoPeObject->FileSize() ) {
			m_swsPanelMessage = _DEC_WS_33D826D0_The_file_on_disk_changed_since_it_was_opened__reopen_it_before_saving_a_copy_;
			Layout();
			return;
		}
		CPeResources::MX_PLAN pPlan;
		if ( !m_rResources.Rebuild( vFile, pPlan ) ) {
			m_swsPanelMessage = _DEC_WS_D01B62FB_The_file_could_not_be_rebuilt__ + pPlan.wsReason;
			Layout();
			return;
		}
		if ( !WriteFileBytes( wsTarget, vFile, wsError ) ) {
			m_swsPanelMessage = wsError;
			Layout();
			return;
		}
		m_bPanelError = false;
		m_swsPanelMessage = _DEC_WS_EB3F4BD2_Saved_a_rebuilt_copy__ + BytesText( vFile.size() ) + _DEC_WS_2032827A___to_ + wsTarget + _DEC_WS_FCEAE4C0____The_pending_changes_stay_in_this_document_;
		Layout();
		if ( m_fOnAction ) {
			const CSecureWString swsAsk = _DEC_WS_CB884DEC_The_rebuilt_copy_was_saved___Open_it_in_a_new_PE_Works_tab_;
			const CSecureWString swsTitle = _DEC_WS_6D97690D_Resources;
			if ( ::MessageBoxW( Wnd(), swsAsk.c_str(), swsTitle.c_str(), MB_YESNO | MB_ICONQUESTION ) == IDYES ) { m_fOnAction( MX_A_OPEN_FILE, 0, 0, wsTarget ); }
		}
	}

	/**
	 * Opens a structured editor for the selected entry.
	 **/
	void CPeResourcesPage::OpenEditor() {
		if ( m_sSelEntry >= m_rResources.Entries().size() || !m_pwEditorText || !m_pwEditorCheck ) { return; }
		for ( auto aEdit : m_pwEditorEdits ) {
			if ( !aEdit ) { return; }
		}
		const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
		m_swsEditorMessage.clear();
		m_vEditorLabels.clear();
		m_vEditStrings.clear();
		if ( m_ptsTabs ) { m_ptsTabs->SetSelected( MX_IT_PREVIEW, false ); }
		for ( size_t I = 0; I < MX_EDIT_POOL; ++I ) { ::EnableWindow( m_pwEditorEdits[I]->Wnd(), TRUE ); }
		if ( IsType( eEntry.idType, F::MX_RT_STRING ) && !eEntry.idName.bName ) {
			std::vector<std::wstring> vStrings;
			F::ParseStringBlock( eEntry.Data(), vStrings );
			const uint32_t ui32First = eEntry.idName.ui16Id ? (uint32_t( eEntry.idName.ui16Id ) - 1) << 4 : 0;
			for ( size_t I = 0; I < 16; ++I ) {
				m_vEditorLabels.push_back( _DEC_WS_89455327_String_ + CPeFormat::Dec( ui32First + I ) );
				::SetWindowTextW( m_pwEditorEdits[I]->Wnd(), F::Escape( vStrings[I] ).c_str() );
			}
			m_ui32Editor = MX_E_STRINGS;
		}
		else if ( IsType( eEntry.idType, F::MX_RT_VERSION ) ) {
			F::MX_VERSION_NODE vnRoot;
			if ( !F::ParseVersion( eEntry.Data(), vnRoot ) ) { return; }
			m_vEditStrings = F::VersionStrings( vnRoot );
			if ( m_vEditStrings.size() > MX_EDIT_POOL - 2 ) {
				m_vEditStrings.resize( MX_EDIT_POOL - 2 );
				m_swsEditorMessage = _DEC_WS_F66D0C58_Only_the_first_22_strings_can_be_edited_here__the_others_are_kept_unchanged_;
			}
			std::set<std::wstring> sTables;
			for ( auto & aStr : m_vEditStrings ) { sTables.insert( aStr.wsTable ); }
			for ( size_t I = 0; I < m_vEditStrings.size(); ++I ) {
				m_vEditorLabels.push_back( sTables.size() > 1 ? CSecureWString( m_vEditStrings[I].wsTable + _DEC_WS_E96CCF45__ + m_vEditStrings[I].wsKey ) : CSecureWString( m_vEditStrings[I].wsKey ) );
				::SetWindowTextW( m_pwEditorEdits[I]->Wnd(), m_vEditStrings[I].wsValue.c_str() );
			}
			const F::MX_FIXED_VERSION fvInfo = F::FixedVersion( vnRoot );
			const size_t sFixed = m_vEditStrings.size();
			m_vEditorLabels.push_back( _DEC_WS_D0A56329_Fixed_file_version );
			m_vEditorLabels.push_back( _DEC_WS_3D8AC645_Fixed_product_version );
			::SetWindowTextW( m_pwEditorEdits[sFixed]->Wnd(), fvInfo.bValid ? F::VersionText( fvInfo.ui32Values[2], fvInfo.ui32Values[3] ).c_str() : CSecureWString().c_str() );
			::SetWindowTextW( m_pwEditorEdits[sFixed+1]->Wnd(), fvInfo.bValid ? F::VersionText( fvInfo.ui32Values[4], fvInfo.ui32Values[5] ).c_str() : CSecureWString().c_str() );
			::EnableWindow( m_pwEditorEdits[sFixed]->Wnd(), fvInfo.bValid ? TRUE : FALSE );
			::EnableWindow( m_pwEditorEdits[sFixed+1]->Wnd(), fvInfo.bValid ? TRUE : FALSE );
			::SetWindowTextW( m_pwEditorCheck->Wnd(), _DEC_WS_C4430D25_Copy_the_fixed_versions_to_the_FileVersion_and_ProductVersion_strings.c_str() );
			::SendMessageW( m_pwEditorCheck->Wnd(), BM_SETCHECK, BST_UNCHECKED, 0 );
			m_ui32Editor = MX_E_VERSION;
		}
		else if ( IsType( eEntry.idType, F::MX_RT_MANIFEST ) ) {
			F::MX_TEXT_ENCODING teEnc;
			const std::wstring wsText = F::DecodeText( eEntry.Data(), teEnc );
			std::wstring wsEdit;
			for ( size_t I = 0; I < wsText.size(); ++I ) {
				if ( wsText[I] == L'\n' && (I == 0 || wsText[I-1] != L'\r') ) { wsEdit.push_back( L'\r' ); }
				wsEdit.push_back( wsText[I] );
			}
			::SetWindowTextW( m_pwEditorText->Wnd(), wsEdit.c_str() );
			::SetWindowTextW( m_pwEditorCheck->Wnd(), _DEC_WS_56B11E7C_Stage_even_if_the_XML_is_not_well_formed__raw_edit_.c_str() );
			::SendMessageW( m_pwEditorCheck->Wnd(), BM_SETCHECK, BST_UNCHECKED, 0 );
			m_ui32Editor = MX_E_MANIFEST;
		}
		else { return; }
		Layout();
		if ( m_ui32Editor == MX_E_MANIFEST ) { ::SetFocus( m_pwEditorText->Wnd() ); }
		else if ( m_vEditorLabels.size() ) { ::SetFocus( m_pwEditorEdits[0]->Wnd() ); }
	}

	/**
	 * Closes the editor.
	 **/
	void CPeResourcesPage::CloseEditor() {
		m_ui32Editor = MX_E_NONE;
		m_swsEditorMessage.clear();
		m_vEditorLabels.clear();
		m_vEditStrings.clear();
		for ( auto aEdit : m_pwEditorEdits ) { Show( aEdit, false ); }
		Show( m_pwEditorText, false );
		Show( m_pwEditorCheck, false );
		Show( m_pwEditorCancel, false );
		Show( m_pwEditorStage, false );
	}

	/**
	 * Serializes the editor's fields and stages the result.
	 **/
	void CPeResourcesPage::StageEditor() {
		if ( m_sSelEntry >= m_rResources.Entries().size() || m_ui32Editor == MX_E_NONE ) { return; }
		const auto eEntry = m_rResources.Entries()[m_sSelEntry];
		const std::wstring wsLabel = _DEC_WS_D54E2CE5_Edit_.c_str() + CPeResources::TypeConstantName( eEntry.idType ) + _DEC_WS_E96CCF45__.c_str() + eEntry.idName.Text() + _DEC_WS_E1E89EA7___.c_str() + F::Dec( eEntry.ui16Lang ) + _DEC_WS_90B077E1__.c_str();
		std::vector<uint8_t> vNew;
		switch ( m_ui32Editor ) {
			case MX_E_STRINGS : {
				std::vector<std::wstring> vStrings( 16 );
				for ( size_t I = 0; I < 16; ++I ) {
					vStrings[I] = F::Unescape( ControlText( m_pwEditorEdits[I] ) );
					if ( vStrings[I].size() > 0xFFFF ) {
						m_swsEditorMessage = _DEC_WS_89455327_String_ + CPeFormat::Dec( I ) + _DEC_WS_2EE44E1B__is_longer_than_65535_characters_;
						Layout();
						return;
					}
				}
				vNew = F::BuildStringBlock( vStrings );
				break;
			}
			case MX_E_VERSION : {
				F::MX_VERSION_NODE vnRoot;
				if ( !F::ParseVersion( eEntry.Data(), vnRoot ) ) { return; }
				const size_t sFixed = m_vEditStrings.size();
				const bool bSync = ::SendMessageW( m_pwEditorCheck->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
				auto fParseVersion = []( const std::wstring &_wsText, uint16_t _ui16Parts[4] ) {
					uint32_t ui32Part = 0, ui32Count = 0;
					bool bDigit = false;
					for ( size_t I = 0; I <= _wsText.size(); ++I ) {
						const wchar_t wcChar = I < _wsText.size() ? _wsText[I] : L'.';
						if ( wcChar >= L'0' && wcChar <= L'9' ) {
							ui32Part = ui32Part * 10 + uint32_t( wcChar - L'0' );
							if ( ui32Part > 0xFFFF ) { return false; }
							bDigit = true;
						}
						else if ( wcChar == L'.' || wcChar == L',' ) {
							if ( !bDigit || ui32Count >= 4 ) { return false; }
							_ui16Parts[ui32Count++] = uint16_t( ui32Part );
							ui32Part = 0;
							bDigit = false;
						}
						else if ( wcChar != L' ' ) { return false; }
					}
					for ( uint32_t I = ui32Count; I < 4; ++I ) { _ui16Parts[I] = 0; }
					return ui32Count >= 1;
				};
				const F::MX_FIXED_VERSION fvInfo = F::FixedVersion( vnRoot );
				std::wstring wsFileText, wsProductText;
				if ( fvInfo.bValid ) {
					uint16_t ui16File[4], ui16Product[4];
					if ( !fParseVersion( ControlText( m_pwEditorEdits[sFixed] ), ui16File ) || !fParseVersion( ControlText( m_pwEditorEdits[sFixed+1] ), ui16Product ) ) {
						m_swsEditorMessage = _DEC_WS_0D8D2D69_Fixed_versions_must_be_one_to_four_numbers_from_0_to_65535_separated_by_dots__such_as_1_4_3_0__;
						Layout();
						return;
					}
					F::SetFixedVersion( vnRoot, ui16File, ui16Product );
					const F::MX_FIXED_VERSION fvNew = F::FixedVersion( vnRoot );
					wsFileText = F::VersionText( fvNew.ui32Values[2], fvNew.ui32Values[3] );
					wsProductText = F::VersionText( fvNew.ui32Values[4], fvNew.ui32Values[5] );
				}
				for ( size_t I = 0; I < sFixed; ++I ) {
					F::MX_VERSION_STRING vsString = m_vEditStrings[I];
					vsString.wsValue = ControlText( m_pwEditorEdits[I] );
					if ( bSync && fvInfo.bValid && vsString.wsKey == _DEC_WS_B719A4B4_FileVersion.c_str() ) { vsString.wsValue = wsFileText; }
					if ( bSync && fvInfo.bValid && vsString.wsKey == _DEC_WS_268A34A0_ProductVersion.c_str() ) { vsString.wsValue = wsProductText; }
					F::SetVersionString( vnRoot, vsString );
				}
				vNew = F::BuildVersion( vnRoot );
				break;
			}
			case MX_E_MANIFEST : {
				F::MX_TEXT_ENCODING teEnc;
				const std::wstring wsOld = F::DecodeText( eEntry.Data(), teEnc );
				std::wstring wsText = ControlText( m_pwEditorText );
				if ( wsOld.find( L'\r' ) == std::wstring::npos ) {
					std::wstring wsLf;
					for ( wchar_t wcChar : wsText ) {
						if ( wcChar != L'\r' ) { wsLf.push_back( wcChar ); }
					}
					wsText.swap( wsLf );
				}
				const bool bRaw = ::SendMessageW( m_pwEditorCheck->Wnd(), BM_GETCHECK, 0, 0 ) == BST_CHECKED;
				std::wstring wsError;
				if ( !bRaw && !F::CheckXml( wsText, wsError ) ) {
					m_swsEditorMessage = _DEC_WS_576C9F2F_The_XML_is_not_well_formed__ + wsError + _DEC_WS_A66D3D32____Fix_it__or_check_the_raw_edit_box_to_stage_it_anyway_;
					Layout();
					return;
				}
				if ( wsText == wsOld ) {
					CloseEditor();
					Layout();
					return;
				}
				vNew = F::EncodeText( wsText, teEnc );
				break;
			}
			default : { return; }
		}
		m_rResources.SetData( m_sSelEntry, vNew, wsLabel );
		CloseEditor();
		Refresh();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
	}

	/**
	 * Gets the extraction formats of an entry.
	 *
	 * \param _sEntry The entry.
	 * \return Returns the formats (the first is the default).
	 **/
	std::vector<CPeResourcesPage::MX_FORMAT> CPeResourcesPage::FormatsFor( size_t _sEntry ) const {
		std::vector<MX_FORMAT> vRet;
		if ( _sEntry >= m_rResources.Entries().size() ) { return vRet; }
		const auto & eEntry = m_rResources.Entries()[_sEntry];
		auto fAdd = [&]( const CSecureWString &_swsName, const std::wstring &_wsExt, bool _bNative ) {
			MX_FORMAT fFmt;
			fFmt.swsName = _swsName;
			fFmt.wsExtension = _wsExt;
			fFmt.bNative = _bNative;
			vRet.push_back( fFmt );
		};
		const uint16_t ui16Type = eEntry.idType.bName ? 0 : eEntry.idType.ui16Id;
		switch ( ui16Type ) {
			case F::MX_RT_GROUP_ICON : { fAdd( _DEC_WS_4C32D85F_Icon___ico_, _DEC_WS_B572B313__ico.c_str(), true ); fAdd( _DEC_WS_6235FB90_Raw_group_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_ICON : { fAdd( _DEC_WS_4C32D85F_Icon___ico_, _DEC_WS_B572B313__ico.c_str(), true ); fAdd( _DEC_WS_6D2EE588_Raw_image_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_GROUP_CURSOR : { fAdd( _DEC_WS_1BE41EDE_Cursor___cur_, _DEC_WS_C77BEFCB__cur.c_str(), true ); fAdd( _DEC_WS_6235FB90_Raw_group_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_CURSOR : { fAdd( _DEC_WS_1BE41EDE_Cursor___cur_, _DEC_WS_C77BEFCB__cur.c_str(), true ); fAdd( _DEC_WS_5D6C7A84_Raw_cursor_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_BITMAP : { fAdd( _DEC_WS_0CEA37FE_Bitmap___bmp_, _DEC_WS_AAAC7C89__bmp.c_str(), true ); fAdd( _DEC_WS_A97B7B56_Raw_DIB___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_STRING : { fAdd( _DEC_WS_50D1B47D_CSV___csv_, _DEC_WS_964C8C54__csv.c_str(), true ); fAdd( _DEC_WS_78DC3496_Raw_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_VERSION : { fAdd( _DEC_WS_4BC2E360_Version_report___txt_, _DEC_WS_82DF8146__txt.c_str(), true ); fAdd( _DEC_WS_78DC3496_Raw_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			case F::MX_RT_MANIFEST : { fAdd( _DEC_WS_276BDE5D_XML___xml_, _DEC_WS_AF1C0660__xml.c_str(), true ); fAdd( _DEC_WS_78DC3496_Raw_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false ); break; }
			default : {
				const F::MX_DATA_FORMAT dfFormat = F::DetectFormat( eEntry.Data() );
				const std::wstring wsExt = ui16Type == F::MX_RT_HTML ? std::wstring( _DEC_WS_81EE4181__html.c_str() ) : F::FormatExtension( dfFormat );
				if ( wsExt != std::wstring( _DEC_WS_34CF84EE__bin.c_str() ) ) { fAdd( F::FormatName( dfFormat ) + _DEC_WS_E1E89EA7___ + wsExt + _DEC_WS_62B929D0___inferred_, wsExt, true ); }
				fAdd( _DEC_WS_78DC3496_Raw_payload___bin_, _DEC_WS_34CF84EE__bin.c_str(), false );
			}
		}
		return vRet;
	}

	/**
	 * Converts an entry to a file.
	 *
	 * \param _sEntry The entry.
	 * \param _bNative True for the native format, false for the raw payload.
	 * \param _vOut Receives the file.
	 * \param _wsExtension Receives the extension (with the dot).
	 * \return Returns false if the native conversion failed (the raw payload is not used instead).
	 **/
	bool CPeResourcesPage::BuildFile( size_t _sEntry, bool _bNative, std::vector<uint8_t> &_vOut, std::wstring &_wsExtension ) const {
		_vOut.clear();
		if ( _sEntry >= m_rResources.Entries().size() ) { return false; }
		const auto & eEntry = m_rResources.Entries()[_sEntry];
		const std::vector<uint8_t> & vData = eEntry.Data();
		if ( !_bNative ) {
			_vOut = vData;
			_wsExtension = _DEC_WS_34CF84EE__bin.c_str();
			return true;
		}
		const std::vector<MX_FORMAT> vFormats = FormatsFor( _sEntry );
		if ( vFormats.empty() || !vFormats[0].bNative ) {
			_vOut = vData;
			_wsExtension = _DEC_WS_34CF84EE__bin.c_str();
			return true;
		}
		_wsExtension = vFormats[0].wsExtension;
		const uint16_t ui16Type = eEntry.idType.bName ? 0 : eEntry.idType.ui16Id;
		switch ( ui16Type ) {
			case F::MX_RT_GROUP_ICON : {}		MX_FALLTHROUGH
			case F::MX_RT_GROUP_CURSOR : {
				const bool bCursor = ui16Type == F::MX_RT_GROUP_CURSOR;
				std::vector<F::MX_GROUP_ENTRY> vGroup;
				if ( !F::ParseGroup( vData, bCursor, vGroup ) || vGroup.empty() ) { return false; }
				std::vector<F::MX_ICO_IMAGE> vImages;
				for ( auto & aEnt : vGroup ) {
					const size_t sImage = GroupImage( _sEntry, aEnt );
					if ( sImage == SIZE_MAX ) { return false; }
					vImages.push_back( F::ImageForPayload( m_rResources.Entries()[sImage].Data(), bCursor, &aEnt ) );
				}
				_vOut = F::BuildIcoFile( vImages, bCursor );
				return true;
			}
			case F::MX_RT_ICON : {}		MX_FALLTHROUGH
			case F::MX_RT_CURSOR : {
				const bool bCursor = ui16Type == F::MX_RT_CURSOR;
				if ( !F::ParseImage( vData, bCursor ).bValid ) { return false; }
				F::MX_GROUP_ENTRY geRef;
				const F::MX_GROUP_ENTRY * pgeRef = nullptr;
				const std::vector<size_t> vGroups = m_rResources.ReferencingGroups( _sEntry );
				if ( vGroups.size() && !eEntry.idName.bName ) {
					std::vector<F::MX_GROUP_ENTRY> vGroup;
					F::ParseGroup( m_rResources.Entries()[vGroups[0]].Data(), bCursor, vGroup );
					for ( auto & aEnt : vGroup ) {
						if ( aEnt.ui16Id == eEntry.idName.ui16Id ) {
							geRef = aEnt;
							pgeRef = &geRef;
							break;
						}
					}
				}
				_vOut = F::BuildIcoFile( { F::ImageForPayload( vData, bCursor, pgeRef ) }, bCursor );
				return true;
			}
			case F::MX_RT_BITMAP : {
				_vOut = F::BuildBmpFile( vData );
				return _vOut.size() != 0;
			}
			case F::MX_RT_STRING : {
				std::vector<std::wstring> vStrings;
				F::ParseStringBlock( vData, vStrings );
				_vOut = F::StringBlockToCsv( eEntry.idName.bName ? 0 : eEntry.idName.ui16Id, vStrings );
				return true;
			}
			case F::MX_RT_VERSION : {
				F::MX_VERSION_NODE vnRoot;
				if ( !F::ParseVersion( vData, vnRoot ) ) { return false; }
				_vOut = F::EncodeText( F::VersionReport( vnRoot ), F::MX_TE_UTF8_BOM );
				return true;
			}
			default : {
				_vOut = vData;
				return true;
			}
		}
	}

	/**
	 * Gets a suggested file name for an entry (without a folder).
	 *
	 * \param _sEntry The entry.
	 * \param _wsExtension The extension.
	 * \return Returns the name.
	 **/
	std::wstring CPeResourcesPage::SuggestedName( size_t _sEntry, const std::wstring &_wsExtension ) const {
		if ( _sEntry >= m_rResources.Entries().size() ) { return _DEC_WS_BC91F416_resource.c_str() + _wsExtension; }
		const auto & eEntry = m_rResources.Entries()[_sEntry];
		return SanitizeName( CPeResources::TypeConstantName( eEntry.idType ) + _DEC_WS_29D6A3E8__.c_str() + (eEntry.idName.bName ? eEntry.idName.wsName : F::Dec( eEntry.idName.ui16Id )) +
			_DEC_WS_29D6A3E8__.c_str() + F::Dec( eEntry.ui16Lang ) ) + _wsExtension;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeResourcesPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		try {
			switch ( _wId ) {
				case MX_CI_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						CSecureWString swsFilter = ControlText( m_pwFilter );
						while ( swsFilter.size() && swsFilter.back() == L' ' ) { swsFilter.pop_back(); }
						while ( swsFilter.size() && swsFilter[0] == L' ' ) { swsFilter.erase( swsFilter.begin() ); }
						Lower( swsFilter );
						m_swsFilter = swsFilter;
						RebuildTree();
						UpdateButtons();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_LANGUAGE : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwLanguage->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32LangFilter = (lrSel > 0 && size_t( lrSel ) <= m_vLangChoices.size()) ? m_vLangChoices[size_t( lrSel - 1 )] : 0xFFFFFFFF;
						RebuildTree();
						UpdateButtons();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ADD : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_ADD ); } return LSW_H_HANDLED; }
				case MX_CI_REPLACE : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_REPLACE ); } return LSW_H_HANDLED; }
				case MX_CI_EXTRACT : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_EXTRACT ); } return LSW_H_HANDLED; }
				case MX_CI_DELETE : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_DELETE ); } return LSW_H_HANDLED; }
				case MX_CI_EXTRACT_ALL : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_EXTRACT_ALL ); } return LSW_H_HANDLED; }
				case MX_CI_REVIEW : { if ( _wCtrlCode == BN_CLICKED ) { OpenPanel( MX_P_REVIEW ); } return LSW_H_HANDLED; }
				case MX_CI_UNDO : {
					if ( _wCtrlCode == BN_CLICKED && m_rResources.Undo() ) {
						CloseEditor();
						m_mHay.clear();
						m_sPreviewSel = SIZE_MAX;
						if ( m_rResources.FindKey( m_ui64SelKey ) == SIZE_MAX ) { m_ui64SelKey = m_rResources.Entries().size() ? m_rResources.Entries()[std::min( m_sSelEntry, m_rResources.Entries().size() - 1 )].ui64Key : 0; }
						if ( m_ui32Panel == MX_P_DELETE || m_ui32Panel == MX_P_REPLACE ) { m_ui32Panel = MX_P_NONE; }
						Refresh();
						Layout();
						if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_PANEL_CANCEL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						m_ui32Panel = MX_P_NONE;
						m_swsPanelMessage.clear();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_PANEL_OK : { if ( _wCtrlCode == BN_CLICKED ) { PanelOk(); } return LSW_H_HANDLED; }
				case MX_CI_PANEL_SAVE : { if ( _wCtrlCode == BN_CLICKED ) { SaveCopy(); } return LSW_H_HANDLED; }
				case MX_CI_PANEL_BROWSE : { if ( _wCtrlCode == BN_CLICKED ) { PanelBrowse(); } return LSW_H_HANDLED; }
				case MX_CI_PANEL_FORMAT : {
					if ( _wCtrlCode == CBN_SELCHANGE && m_ui32Panel == MX_P_EXTRACT ) {
						const LRESULT lrFmt = ::SendMessageW( m_pwPanelFormat->Wnd(), CB_GETCURSEL, 0, 0 );
						if ( lrFmt >= 0 && size_t( lrFmt ) < m_vFormats.size() ) {
							std::filesystem::path pPath( ControlText( m_pwPanelPath ) );
							if ( !pPath.empty() ) {
								pPath.replace_extension( m_vFormats[size_t( lrFmt )].wsExtension );
								::SetWindowTextW( m_pwPanelPath->Wnd(), pPath.wstring().c_str() );
							}
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPAND_ALL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						for ( auto & aEntry : m_rResources.Entries() ) {
							auto fIdKey = []( const RID &_iId ) { return _iId.bName ? _DEC_WS_83C7E178_s_ + _iId.wsName : _DEC_WS_7CAB8D64_n_ + F::Dec( _iId.ui16Id ); };
							m_sExpanded.insert( _DEC_WS_BE047A60_T + fIdKey( aEntry.idType ) );
							m_sExpanded.insert( _DEC_WS_4366831A_N + fIdKey( aEntry.idType ) + _DEC_WS_8BB1D29A__ + fIdKey( aEntry.idName ) );
						}
						RebuildTree();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_COLLAPSE_ALL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						m_sExpanded.clear();
						RebuildTree();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_BACKGROUND : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwBackground->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Background = (lrSel >= 0 && lrSel <= 2) ? uint32_t( lrSel ) : 0;
						if ( m_prpPreview ) { m_prpPreview->SetBackground( m_ui32Background ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ZOOM : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwZoom->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Zoom = (lrSel >= 0 && lrSel <= 2) ? uint32_t( lrSel ) : 0;
						if ( m_prpPreview ) { m_prpPreview->SetZoom( m_ui32Zoom ); }
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EDIT : { if ( _wCtrlCode == BN_CLICKED ) { OpenEditor(); } return LSW_H_HANDLED; }
				case MX_CI_EDITOR_CANCEL : {
					if ( _wCtrlCode == BN_CLICKED ) {
						CloseEditor();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_EDITOR_STAGE : { if ( _wCtrlCode == BN_CLICKED ) { StageEditor(); } return LSW_H_HANDLED; }
				case MX_CI_STRUCTURE : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry < m_rResources.Entries().size() ) {
						const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
						if ( eEntry.bEntryOffset ) { m_fOnAction( MX_A_STRUCTURE, eEntry.ui64EntryFileOffset, 0, std::wstring() ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_OPEN_IN_HEX : {
					if ( _wCtrlCode == BN_CLICKED && m_fOnAction && m_sSelEntry < m_rResources.Entries().size() ) {
						const auto & eEntry = m_rResources.Entries()[m_sSelEntry];
						if ( eEntry.bFileOffset && eEntry.ui32State == CPeResources::MX_S_ORIGINAL ) { m_fOnAction( MX_A_OPEN_IN_HEX, eEntry.ui64FileOffset, eEntry.Data().size(), std::wstring() ); }
					}
					return LSW_H_HANDLED;
				}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

}	// namespace mx
