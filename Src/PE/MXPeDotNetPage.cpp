#include "MXPeDotNetPage.h"

#include "../Layouts/MXLayoutManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <cstring>
#include <map>

namespace mx {

	namespace {

		typedef CPeDotNet												D;

		constexpr uint32_t												NODE_SHIFT = 28;

		constexpr uint32_t												NODE_MASK = 0x0FFFFFFF;

		constexpr size_t												MAX_HEAP_ENTRIES = 500000;

		constexpr uint32_t												MAX_TABLE_ROWS = 100000;

		uint32_t														Node( uint32_t _ui32Kind, uint32_t _ui32Row ) { return (_ui32Kind << NODE_SHIFT) | (_ui32Row & NODE_MASK); }

		uint32_t														NodeKind( uint32_t _ui32Node ) { return _ui32Node >> NODE_SHIFT; }

		uint32_t														NodeRow( uint32_t _ui32Node ) { return _ui32Node & NODE_MASK; }

		void															AppendCrLf( CSecureWString &_swsText ) {
			_swsText.push_back( L'\r' );
			_swsText.push_back( L'\n' );
		}

		void															AppendLine( std::wstring &_wsText, const std::wstring &_wsLine ) {
			_wsText += _wsLine;
			_wsText.push_back( L'\r' );
			_wsText.push_back( L'\n' );
		}

		CSecureWString													Ellipsis() { return CSecureWString( 1, wchar_t( 0x2026 ) ); }

		CSecureWString													EnDash() { return CSecureWString( 1, wchar_t( 0x2013 ) ); }

		CSecureWString													Bytes( uint64_t _ui64Value ) { return CPeFormat::Dec( _ui64Value ) + _DEC_WS_4C8F16E1__B; }

		CSecureWString													Hex8( uint64_t _ui64Value ) { return CPeFormat::Hex( _ui64Value, 8 ); }

		CSecureWString													Token( uint32_t _ui32Token ) { return CSecureWString( D::Hex( _ui32Token, 8 ) ); }

		std::wstring													Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		std::wstring													Trimmed( const std::wstring &_wsText ) {
			size_t sA = 0, sB = _wsText.size();
			while ( sA < sB && _wsText[sA] == L' ' ) { ++sA; }
			while ( sB > sA && _wsText[sB-1] == L' ' ) { --sB; }
			return _wsText.substr( sA, sB - sA );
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

		std::wstring													SaveFile( HWND _hWnd, const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters, const std::vector<CSecureWString> &_vExtensions,
			const std::wstring &_wsDefault, const std::function<std::vector<uint8_t> ( uint32_t )> &_fData, bool &_bFailed ) {
			_bFailed = false;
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
			ofnFile.hwndOwner = _hWnd;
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
			if ( ui32Format < _vExtensions.size() && _vExtensions[ui32Format].size() ) {
				const std::wstring wsExt = _vExtensions[ui32Format];
				const bool bHas = wsPath.size() >= wsExt.size() && Lower( wsPath.substr( wsPath.size() - wsExt.size() ) ) == Lower( wsExt );
				if ( !bHas && wsPath.find( L'.', sNameStart ) == std::wstring::npos ) { wsPath += wsExt; }
			}
			HCURSOR hOld = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			std::vector<uint8_t> vData;
			bool bGot = false;
			try {
				vData = _fData( ui32Format );
				bGot = true;
			}
			catch ( ... ) { vData.clear(); }
			bool bOk = false;
			if ( bGot ) {
				HANDLE hFile = ::CreateFileW( wsPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				if ( hFile != INVALID_HANDLE_VALUE ) {
					DWORD dwWritten = 0;
					bOk = vData.size() <= 0xFFFFFFFFULL && (vData.empty() || (::WriteFile( hFile, vData.data(), DWORD( vData.size() ), &dwWritten, NULL ) && dwWritten == vData.size()));
					::CloseHandle( hFile );
					if ( !bOk ) { ::DeleteFileW( wsPath.c_str() ); }
				}
			}
			::SetCursor( hOld );
			_bFailed = !bOk;
			return wsPath;
		}

		std::wstring													ClauseKind( uint32_t _ui32Flags ) {
			switch ( _ui32Flags & 7 ) {
				case 1 : { return _DEC_WS_7FC45F1D_filter; }
				case 2 : { return _DEC_WS_5E357E0E_finally; }
				case 4 : { return _DEC_WS_9FD0DEA3_fault; }
				default : { return _DEC_WS_C56B7B64_catch; }
			}
		}

		std::wstring													Label( uint32_t _ui32Offset ) { return _DEC_WS_27122331_IL_ + D::Hex( _ui32Offset, 4 ).substr( 2 ); }

	}	// namespace

	// == Functions.
	/**
	 * Sets the PE file.
	 *
	 * \param _poPeObject The PE file, which must remain valid while the page exists.
	 * \return Returns true if the page was prepared.
	 **/
	bool CPeDotNetPage::SetPeObject( const CPeObject * _poPeObject ) {
		m_ppoPeObject = _poPeObject;
		if ( !m_ppoPeObject ) { return false; }
		try {
			m_dnNet.Load( (*m_ppoPeObject) );
			BuildModel();
			m_vAttributes = m_dnNet.Attributes( 0 );
			m_wsFramework.clear();
			for ( const auto & aAttr : m_vAttributes ) {
				if ( aAttr.ui32Parent == 0x20000001 && aAttr.wsType == _DEC_WS_2E64FE2B_System_Runtime_Versioning_TargetFrameworkAttribute && aAttr.bDecoded ) {
					m_wsFramework = aAttr.wsArguments;
					const size_t sComma = m_wsFramework.find( std::wstring( { L'"', L',', L' ' } ) );
					if ( sComma != std::wstring::npos ) { m_wsFramework.erase( sComma + 1 ); }
					if ( m_wsFramework.size() >= 2 && m_wsFramework.front() == L'"' && m_wsFramework.back() == L'"' ) { m_wsFramework = m_wsFramework.substr( 1, m_wsFramework.size() - 2 ); }
				}
			}
			m_sExpanded.clear();
			m_wsTypeFilter.clear();
			m_ui32Node = 0;
			m_mbBody = CPeDotNet::MX_METHOD_BODY();
			m_vIl.clear();
			m_ui8Table = CPeDotNet::MX_T_TYPEDEF;
			m_ui32Heap = MX_H_STRINGS;
			m_sResource = SIZE_MAX;
			m_swsMessage.clear();
			if ( !m_ptTree && !CreateChildren() ) { return false; }
			if ( m_vNamespaces.size() == 1 ) { m_sExpanded.insert( Node( MX_N_NAMESPACE, 0 ) ); }
			FillOverview();
			FillTree();
			FillTableList();
			FillRows();
			FillHeap( true );
			FillReferences();
			FillResources();
			FillAttributes();
			UpdateMember();
			UpdateButtons();
		}
		catch ( ... ) { return false; }
		m_iScrollY = 0;
		Layout();
		return true;
	}

	/**
	 * Gets the text for the status bar.
	 *
	 * \return Returns a description of the selection.
	 **/
	CSecureWString CPeDotNetPage::StatusText() const {
		if ( !m_dnNet.Present() ) { return _DEC_WS_5E1B290E_Not_a__NET_assembly; }
		CSecureWString swsRet = CPeFormat::Dec( m_dnNet.Rows( D::MX_T_TYPEDEF ) ) + _DEC_WS_297CDAB8__types + CPeFormat::Dot() + CPeFormat::Dec( m_dnNet.Rows( D::MX_T_METHODDEF ) ) + _DEC_WS_57DA9528__methods;
		if ( m_ptsTabs && m_ptsTabs->Selected() == MX_T_TYPES && m_ui32Node ) {
			swsRet += CPeFormat::Dot() + CSecureWString( NodeText( m_ui32Node ) );
			if ( NodeKind( m_ui32Node ) == MX_N_METHOD && m_mbBody.bValid ) { swsRet += CPeFormat::Dot() + CPeFormat::Dec( m_vIl.size() ) + _DEC_WS_5EA24A33__instructions; }
		}
		return swsRet;
	}

	/**
	 * Gets the page as text.
	 *
	 * \return Returns the summary report.
	 **/
	CSecureWString CPeDotNetPage::ToText() const { return ExportText( MX_E_REPORT ); }

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CPeDotNetPage::CreateChildren() {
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
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0 );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};
		auto fEdit = [&]( WORD _wId, const CSecureWString &_swsCue ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_EDIT, _wId, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
			if ( pwRet ) { ::SendMessageW( pwRet->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(_swsCue.c_str()) ); }
			return pwRet;
		};
		auto fCol = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bMono, bool _bStretch, bool _bRight ) {
			CPeTable::MX_COLUMN cCol;
			cCol.swsTitle = _swsTitle;
			cCol.iWidth = _iWidth;
			cCol.bMono = _bMono;
			cCol.bStretch = _bStretch;
			cCol.bRight = _bRight;
			cCol.bTextSort = !_bRight;
			return cCol;
		};
		auto fTable = [&]( WORD _wId, const std::vector<CPeTable::MX_COLUMN> &_vCols, const CSecureWString &_swsEmpty, bool _bSortable ) -> CPeTable * {
			CPeTable * ptRet = new( std::nothrow ) CPeTable( ChildLayout( _wId, WS_TABSTOP | WS_VSCROLL ), this );
			if ( !ptRet ) { return nullptr; }
			ptRet->SetColumns( _vCols );
			ptRet->SetEmptyText( _swsEmpty );
			ptRet->SetSortable( _bSortable );
			ptRet->SetOnContextMenu( [this, ptRet]( INT _iX, INT _iY ) {
				try {
					return TableMenu( ptRet, _iX, _iY );
				}
				catch ( ... ) { return true; }
			} );
			return ptRet;
		};

		m_pwHeaderInHex = fButton( MX_CI_HEADER_IN_HEX, _DEC_WS_8781A397_CLI_Header_in_Hex );
		m_pwExport = fButton( MX_CI_EXPORT, _DEC_WS_452013A2_Export + Ellipsis() );
		m_ptsTabs = new( std::nothrow ) CPeTabStrip( ChildLayout( MX_CI_TABS, WS_TABSTOP ), this );
		if ( !m_pwHeaderInHex || !m_pwExport || !m_ptsTabs ) { return false; }
		m_ptsTabs->SetTabs( { _DEC_WS_1EB5B3ED_Overview, _DEC_WS_523C9CBE_Types_and_Members, _DEC_WS_B250FA87_Metadata_Tables, _DEC_WS_0D7F1BC3_Heaps, _DEC_WS_D0432E4C_References, _DEC_WS_6D97690D_Resources, _DEC_WS_7EC69DA0_Attributes } );
		m_ptsTabs->SetSelected( MX_T_OVERVIEW, false );
		m_ptsTabs->SetOnSelect( [this]( size_t ) {
			m_swsMessage.clear();
			Layout();
			if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		} );

		m_ppgOverview = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_OVERVIEW_GRID ), this );
		m_ptStreams = fTable( MX_CI_STREAMS, { fCol( _DEC_WS_F745BB2A_Stream, 120, true, false, false ), fCol( _DEC_WS_5EA6CFE6_Offset, 100, true, false, false ), fCol( _DEC_WS_57F28B54_Size, 110, false, false, true ),
			fCol( _DEC_WS_7A0DC64C_File_Offset, 110, true, false, false ), fCol( _DEC_WS_4D8C7321_Contents, 200, false, true, false ) }, _DEC_WS_3AEE7255_There_are_no_streams_, false );
		m_ptFindings = fTable( MX_CI_FINDINGS, { fCol( _DEC_WS_0F16B33D_Severity, 100, false, false, false ), fCol( _DEC_WS_68A42AAA_Finding, 400, false, true, false ) }, _DEC_WS_42A9AB3A_No_problems_were_found_, true );
		if ( !m_ppgOverview || !m_ptStreams || !m_ptFindings ) { return false; }
		m_ptStreams->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id < m_dnNet.Streams().size() ) { RangeInHex( m_dnNet.Streams()[_ui32Id].ui64FileOffset, m_dnNet.Streams()[_ui32Id].ui32Size ); }
		} );

		m_pwTypeFilter = fEdit( MX_CI_TYPE_FILTER, _DEC_WS_1BBDFD75_Filter_types_and_members + Ellipsis() );
		m_ptTree = fTable( MX_CI_TREE, { fCol( _DEC_WS_FE11D138_Name, 300, false, true, false ), fCol( _DEC_WS_9BF613E7_Kind, 110, false, false, false ), fCol( _DEC_WS_9EF68E3F_Token, 100, true, false, false ) },
			_DEC_WS_AA395AC8_No_types_match_the_filter_, false );
		m_ppgMember = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_MEMBER_GRID ), this );
		m_ppgBody = new( std::nothrow ) CPePropertyGrid( ChildLayout( MX_CI_BODY_GRID ), this );
		m_ptIl = fTable( MX_CI_IL, { fCol( _DEC_WS_5EA6CFE6_Offset, 80, true, false, false ), fCol( _DEC_WS_70586CCA_Bytes, 150, true, false, false ), fCol( _DEC_WS_E04F1651_Opcode, 120, true, false, false ),
			fCol( _DEC_WS_4C5D057A_Operand, 300, true, true, false ) }, _DEC_WS_6E82C61D_Select_a_method_to_see_its_IL_, false );
		m_ptEh = fTable( MX_CI_EH, { fCol( _DEC_WS_8CA6C612_Clause, 80, false, false, false ), fCol( _DEC_WS_EE8FEA11_Protected, 150, true, false, false ), fCol( _DEC_WS_5C2A2C51_Handler, 150, true, false, false ),
			fCol( _DEC_WS_E62133C2_Catches___Filter, 250, false, true, false ) }, _DEC_WS_5700AC3F_No_exception_clauses_, false );
		m_pwBodyButtons[0] = fButton( MX_CI_BODY_IN_HEX, _DEC_WS_2974AFA4_Body_in_Hex );
		m_pwBodyButtons[1] = fButton( MX_CI_COPY_IL, _DEC_WS_9854BDDB_Copy_IL );
		if ( !m_pwTypeFilter || !m_ptTree || !m_ppgMember || !m_ppgBody || !m_ptIl || !m_ptEh || !m_pwBodyButtons[0] || !m_pwBodyButtons[1] ) { return false; }
		m_ptTree->SetTree( true );
		m_ptTree->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				m_ui32Node = _ui32Id;
				m_swsMessage.clear();
				UpdateMember();
				UpdateButtons();
				Layout();
				if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
			}
			catch ( ... ) {}
		} );
		m_ptTree->SetOnToggle( [this]( uint32_t _ui32Id, bool _bExpanded ) {
			try {
				if ( _bExpanded ) { m_sExpanded.insert( _ui32Id ); }
				else { m_sExpanded.erase( _ui32Id ); }
				FillTree();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptTree->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				if ( NodeKind( _ui32Id ) == MX_N_NAMESPACE || NodeKind( _ui32Id ) == MX_N_TYPE ) {
					if ( m_sExpanded.count( _ui32Id ) ) { m_sExpanded.erase( _ui32Id ); }
					else { m_sExpanded.insert( _ui32Id ); }
					FillTree();
					Layout();
				}
				else if ( NodeKind( _ui32Id ) == MX_N_METHOD && m_mbBody.bValid ) { RangeInHex( m_mbBody.ui64FileOffset, m_mbBody.ui32TotalSize ); }
			}
			catch ( ... ) {}
		} );
		m_ptIl->SetOnActivate( [this]( uint32_t _ui32Id ) { FollowInstruction( _ui32Id ); } );
		m_ptTableList = fTable( MX_CI_TABLE_LIST, { fCol( _DEC_WS_37E8A042_Table, 170, false, true, false ), fCol( _DEC_WS_AAB95B9F_Rows, 70, false, false, true ), fCol( _DEC_WS_AE8F51EB_Row_Size, 70, false, false, true ) },
			_DEC_WS_198F248D_There_are_no_tables_, false );
		m_ptRows = fTable( MX_CI_ROWS, { fCol( _DEC_WS_70659EFF__, 50, false, false, true ) }, _DEC_WS_83CA09CF_The_table_is_empty_, true );
		m_pwRowInHex = fButton( MX_CI_ROW_IN_HEX, _DEC_WS_258F5377_Row_in_Hex );
		if ( !m_ptTableList || !m_ptRows || !m_pwRowInHex ) { return false; }
		m_ptTableList->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				m_ui8Table = uint8_t( _ui32Id );
				FillRows();
				UpdateButtons();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptRows->SetOnSelect( [this]( uint32_t ) { UpdateButtons(); } );
		m_ptRows->SetOnActivate( [this]( uint32_t _ui32Id ) {
			try {
				const uint32_t ui32Token = (uint32_t( m_ui8Table ) << 24) | _ui32Id;
				if ( !SelectToken( ui32Token ) ) { Command( BN_CLICKED, MX_CI_ROW_IN_HEX, nullptr ); }
			}
			catch ( ... ) {}
		} );

		m_pwHeap = fNative( LSW_LT_COMBOBOX, MX_CI_HEAP, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwHeapFilter = fEdit( MX_CI_HEAP_FILTER, _DEC_WS_227C3F44_Filter_entries + Ellipsis() );
		m_ptHeap = fTable( MX_CI_HEAP_TABLE, { fCol( _DEC_WS_5EA6CFE6_Offset, 100, true, false, false ), fCol( _DEC_WS_57F28B54_Size, 80, false, false, true ), fCol( _DEC_WS_DCB67730_Value, 400, false, true, false ) },
			_DEC_WS_826C4247_The_heap_is_empty_or_missing_, true );
		if ( !m_pwHeap || !m_pwHeapFilter || !m_ptHeap ) { return false; }
		for ( const CSecureWString & swsH : { CSecureWString( _DEC_WS_1D065E29__Strings__identifiers_ ), CSecureWString( _DEC_WS_06BF0D61__US__string_literals_ ), CSecureWString( _DEC_WS_D176DDCD__Blob__signatures_and_values_ ),
			CSecureWString( _DEC_WS_7CFD5FD3__GUID ) } ) {
			::SendMessageW( m_pwHeap->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsH.c_str()) );
		}
		::SendMessageW( m_pwHeap->Wnd(), CB_SETCURSEL, 0, 0 );
		m_ptHeap->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id >= m_vHeap.size() ) { return; }
			const std::wstring wsStream = m_ui32Heap == MX_H_STRINGS ? std::wstring( _DEC_WS_F49036CB__Strings ) : (m_ui32Heap == MX_H_US ? std::wstring( _DEC_WS_F0E488F4__US ) : (m_ui32Heap == MX_H_BLOB ? std::wstring( _DEC_WS_714A7727__Blob ) : std::wstring( _DEC_WS_7CFD5FD3__GUID )));
			for ( const auto & aS : m_dnNet.Streams() ) {
				if ( aS.wsName == wsStream ) {
					RangeInHex( aS.ui64FileOffset + m_vHeap[_ui32Id].ui32Offset, std::max<uint32_t>( m_vHeap[_ui32Id].ui32Size, 1 ) );
					break;
				}
			}
		} );

		m_ptAssemblyRefs = fTable( MX_CI_ASSEMBLY_REFS, { fCol( _DEC_WS_E37F8D5D_Assembly, 220, false, true, false ), fCol( _DEC_WS_70A1EA5F_Version, 110, true, false, false ), fCol( _DEC_WS_7914A577_Culture, 80, false, false, false ),
			fCol( _DEC_WS_3917B0AE_Public_Key_Token, 150, true, false, false ), fCol( _DEC_WS_CAC46EBE_Flags, 120, false, false, false ) }, _DEC_WS_4DF5E8A2_The_assembly_references_no_other_assemblies_, true );
		m_ptImports = fTable( MX_CI_IMPORTS, { fCol( _DEC_WS_6E3DA120_Library, 160, false, false, false ), fCol( _DEC_WS_8E968F45_Entry_Point, 180, true, false, false ), fCol( _DEC_WS_F240D992_Managed_Method, 300, false, true, false ),
			fCol( _DEC_WS_1F88C31B_Options, 200, false, false, false ) }, _DEC_WS_C5BF3E85_The_assembly_declares_no_P_Invoke_imports_, true );
		if ( !m_ptAssemblyRefs || !m_ptImports ) { return false; }
		m_ptImports->SetOnActivate( [this]( uint32_t _ui32Id ) {
			const uint32_t ui32Member = D::CodedToken( D::MX_CI_MEMBERFORWARDED, m_dnNet.Value( D::MX_T_IMPLMAP, _ui32Id, 1 ) );
			SelectToken( ui32Member );
		} );

		m_ptResources = fTable( MX_CI_RESOURCES, { fCol( _DEC_WS_FE11D138_Name, 260, false, true, false ), fCol( _DEC_WS_1ED340D0_Visibility, 80, false, false, false ), fCol( _DEC_WS_A7E8EB9D_Location, 160, false, false, false ),
			fCol( _DEC_WS_57F28B54_Size, 100, false, false, true ), fCol( _DEC_WS_D91677E9_Format, 160, false, false, false ) }, _DEC_WS_961745F5_The_assembly_has_no_manifest_resources_, true );
		m_ptResourceEntries = fTable( MX_CI_RESOURCE_ENTRIES, { fCol( _DEC_WS_FE11D138_Name, 300, false, true, false ), fCol( _DEC_WS_2CECF817_Type, 200, false, false, false ), fCol( _DEC_WS_57F28B54_Size, 90, false, false, true ) },
			_DEC_WS_953F424B_Select_a__resources_file_to_see_its_entries_, true );
		m_pwResourceButtons[0] = fButton( MX_CI_SAVE_RESOURCE, _DEC_WS_8BAEA154_Save_Resource + Ellipsis() );
		m_pwResourceButtons[1] = fButton( MX_CI_RESOURCE_IN_HEX, _DEC_WS_7ACD5711_Resource_in_Hex );
		if ( !m_ptResources || !m_ptResourceEntries || !m_pwResourceButtons[0] || !m_pwResourceButtons[1] ) { return false; }
		m_ptResources->SetOnSelect( [this]( uint32_t _ui32Id ) {
			if ( m_bUpdating ) { return; }
			try {
				m_sResource = _ui32Id;
				FillResourceEntries();
				UpdateButtons();
				Layout();
			}
			catch ( ... ) {}
		} );
		m_ptResources->SetOnActivate( [this]( uint32_t _ui32Id ) {
			m_sResource = _ui32Id;
			Command( BN_CLICKED, MX_CI_RESOURCE_IN_HEX, nullptr );
		} );

		m_pwAttributeFilter = fEdit( MX_CI_ATTRIBUTE_FILTER, _DEC_WS_AC8F7FB6_Filter_attributes + Ellipsis() );
		m_ptAttributes = fTable( MX_CI_ATTRIBUTES, { fCol( _DEC_WS_41C32ACA_Target, 260, false, false, false ), fCol( _DEC_WS_788B6D58_Attribute, 260, false, false, false ), fCol( _DEC_WS_7927B58D_Arguments, 300, false, true, false ) },
			_DEC_WS_66C20726_No_custom_attributes_match_, true );
		if ( !m_pwAttributeFilter || !m_ptAttributes ) { return false; }
		m_ptAttributes->SetOnActivate( [this]( uint32_t _ui32Id ) {
			if ( _ui32Id < m_vAttributes.size() ) { SelectToken( m_vAttributes[_ui32Id].ui32Parent ); }
		} );
		return true;
	}

	/**
	 * Builds the namespace list, the nesting lists, and the member texts.
	 **/
	void CPeDotNetPage::BuildModel() {
		m_vNamespaces.clear();
		m_vNested.clear();
		m_vMethodText.clear();
		m_vFieldText.clear();
		if ( !m_dnNet.MetadataValid() ) { return; }
		const uint32_t ui32Types = m_dnNet.Rows( D::MX_T_TYPEDEF );
		m_vNested.resize( size_t( ui32Types ) + 1 );
		std::map<std::wstring, size_t> mSpaces;
		for ( uint32_t T = 1; T <= ui32Types; ++T ) {
			const uint32_t ui32Outer = m_dnNet.EnclosingType( T );
			if ( ui32Outer ) {
				m_vNested[ui32Outer].push_back( T );
				continue;
			}
			const std::wstring wsNs = m_dnNet.String( m_dnNet.Value( D::MX_T_TYPEDEF, T, 2 ) );
			auto aIt = mSpaces.find( wsNs );
			if ( aIt == mSpaces.end() ) { aIt = mSpaces.insert( std::make_pair( wsNs, size_t( 0 ) ) ).first; }
		}
		for ( auto & aSpace : mSpaces ) {
			aSpace.second = m_vNamespaces.size();
			MX_NAMESPACE nSpace;
			nSpace.wsName = aSpace.first;
			m_vNamespaces.push_back( nSpace );
		}
		for ( uint32_t T = 1; T <= ui32Types; ++T ) {
			if ( m_dnNet.EnclosingType( T ) ) { continue; }
			const std::wstring wsNs = m_dnNet.String( m_dnNet.Value( D::MX_T_TYPEDEF, T, 2 ) );
			m_vNamespaces[mSpaces[wsNs]].vTypes.push_back( T );
		}
		auto fByName = [&]( uint32_t _ui32A, uint32_t _ui32B ) { return Lower( m_dnNet.TypeDefName( _ui32A, false ) ) < Lower( m_dnNet.TypeDefName( _ui32B, false ) ); };
		for ( auto & aSpace : m_vNamespaces ) { std::stable_sort( aSpace.vTypes.begin(), aSpace.vTypes.end(), fByName ); }
		for ( auto & aNested : m_vNested ) { std::stable_sort( aNested.begin(), aNested.end(), fByName ); }
		m_vMethodText.resize( size_t( m_dnNet.Rows( D::MX_T_METHODDEF ) ) + 1 );
		for ( uint32_t M = 1; M <= m_dnNet.Rows( D::MX_T_METHODDEF ); ++M ) { m_vMethodText[M] = m_dnNet.MethodSignature( M, true ); }
		m_vFieldText.resize( size_t( m_dnNet.Rows( D::MX_T_FIELD ) ) + 1 );
		for ( uint32_t F = 1; F <= m_dnNet.Rows( D::MX_T_FIELD ); ++F ) {
			m_vFieldText[F] = m_dnNet.FieldType( F ) + std::wstring( 1, L' ' ) + m_dnNet.String( m_dnNet.Value( D::MX_T_FIELD, F, 1 ) );
		}
	}

	/**
	 * Gets the text of a tree node.
	 *
	 * \param _ui32Node The node.
	 * \return Returns the text.
	 **/
	std::wstring CPeDotNetPage::NodeText( uint32_t _ui32Node ) const {
		const uint32_t ui32Row = NodeRow( _ui32Node );
		switch ( NodeKind( _ui32Node ) ) {
			case MX_N_NAMESPACE : {
				if ( ui32Row >= m_vNamespaces.size() ) { return std::wstring(); }
				return m_vNamespaces[ui32Row].wsName.size() ? m_vNamespaces[ui32Row].wsName : std::wstring( _DEC_WS_12BDC639__global_namespace_ );
			}
			case MX_N_TYPE : {
				const uint32_t ui32Outer = m_dnNet.EnclosingType( ui32Row );
				std::wstring wsName = m_dnNet.TypeDefName( ui32Row, false );
				if ( ui32Outer ) {
					const std::wstring wsOuter = m_dnNet.TypeDefName( ui32Outer, false );
					if ( wsName.size() > wsOuter.size() + 1 && wsName.compare( 0, wsOuter.size(), wsOuter ) == 0 ) { wsName = wsName.substr( wsOuter.size() + 1 ); }
				}
				return wsName;
			}
			case MX_N_FIELD : { return ui32Row < m_vFieldText.size() ? m_vFieldText[ui32Row] : std::wstring(); }
			case MX_N_METHOD : { return ui32Row < m_vMethodText.size() ? m_vMethodText[ui32Row] : std::wstring(); }
			case MX_N_PROPERTY : { return m_dnNet.PropertyType( ui32Row ) + std::wstring( 1, L' ' ) + m_dnNet.String( m_dnNet.Value( D::MX_T_PROPERTY, ui32Row, 1 ) ); }
			case MX_N_EVENT : {
				return m_dnNet.TypeName( D::CodedToken( D::MX_CI_TYPEDEFORREF, m_dnNet.Value( D::MX_T_EVENT, ui32Row, 2 ) ) ) + std::wstring( 1, L' ' ) +
					m_dnNet.String( m_dnNet.Value( D::MX_T_EVENT, ui32Row, 1 ) );
			}
			default : { return std::wstring(); }
		}
	}

	/**
	 * Determines whether a member matches the type filter.
	 *
	 * \param _ui32Node The node.
	 * \return Returns true if the filter is empty or the node's text contains it.
	 **/
	bool CPeDotNetPage::NodeMatches( uint32_t _ui32Node ) const {
		if ( m_wsTypeFilter.empty() ) { return true; }
		std::wstring wsText = NodeText( _ui32Node );
		if ( NodeKind( _ui32Node ) == MX_N_TYPE ) { wsText = m_dnNet.TypeDefName( NodeRow( _ui32Node ), true ); }
		return Lower( wsText ).find( m_wsTypeFilter ) != std::wstring::npos;
	}

	/**
	 * Determines whether a type or anything inside it matches the type filter.
	 *
	 * \param _ui32Type The TypeDef row.
	 * \param _ui32Depth The recursion depth.
	 * \return Returns true if the type is shown.
	 **/
	bool CPeDotNetPage::TypeVisible( uint32_t _ui32Type, uint32_t _ui32Depth ) const {
		if ( m_wsTypeFilter.empty() ) { return true; }
		if ( _ui32Depth > 16 ) { return false; }
		if ( NodeMatches( Node( MX_N_TYPE, _ui32Type ) ) ) { return true; }
		for ( uint32_t ui32F : m_dnNet.Members( D::MX_T_FIELD, _ui32Type ) ) {
			if ( NodeMatches( Node( MX_N_FIELD, ui32F ) ) ) { return true; }
		}
		for ( uint32_t ui32M : m_dnNet.Members( D::MX_T_METHODDEF, _ui32Type ) ) {
			if ( NodeMatches( Node( MX_N_METHOD, ui32M ) ) ) { return true; }
		}
		for ( uint32_t ui32P : m_dnNet.Members( D::MX_T_PROPERTY, _ui32Type ) ) {
			if ( NodeMatches( Node( MX_N_PROPERTY, ui32P ) ) ) { return true; }
		}
		for ( uint32_t ui32E : m_dnNet.Members( D::MX_T_EVENT, _ui32Type ) ) {
			if ( NodeMatches( Node( MX_N_EVENT, ui32E ) ) ) { return true; }
		}
		if ( _ui32Type < m_vNested.size() ) {
			for ( uint32_t ui32N : m_vNested[_ui32Type] ) {
				if ( TypeVisible( ui32N, _ui32Depth + 1 ) ) { return true; }
			}
		}
		return false;
	}

	/**
	 * Fills the type tree.
	 **/
	void CPeDotNetPage::FillTree() {
		if ( !m_ptTree ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		const bool bFilter = m_wsTypeFilter.size() != 0;
		const MX_COLORS & cColors = Colors();
		auto fRow = [&]( uint32_t _ui32Node, uint32_t _ui32Indent, uint8_t _ui8Expander, const std::wstring &_wsKind, wchar_t _wcIcon, uint32_t _ui32Token ) {
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = _ui32Node;
			rRow.vCells = { CSecureWString( NodeText( _ui32Node ) ), CSecureWString( _wsKind ), _ui32Token ? Token( _ui32Token ) : CSecureWString() };
			rRow.vIcons = { _wcIcon };
			rRow.ui32Indent = _ui32Indent;
			rRow.ui8Expander = _ui8Expander;
			if ( bFilter && !NodeMatches( _ui32Node ) ) { rRow.vColors = { cColors.crSubtle }; }
			vRows.push_back( rRow );
		};
		std::function<void ( uint32_t, uint32_t )> fType;
		fType = [&]( uint32_t _ui32Type, uint32_t _ui32Indent ) {
			if ( _ui32Indent > 16 || vRows.size() > 200000 || !TypeVisible( _ui32Type, 0 ) ) { return; }
			const uint32_t ui32Node = Node( MX_N_TYPE, _ui32Type );
			const bool bOpen = bFilter || m_sExpanded.count( ui32Node ) != 0;
			fRow( ui32Node, _ui32Indent, bOpen ? CPeTable::MX_E_EXPANDED : CPeTable::MX_E_COLLAPSED, m_dnNet.TypeKind( _ui32Type ), wchar_t( 0xE7C3 ), (uint32_t( D::MX_T_TYPEDEF ) << 24) | _ui32Type );
			if ( !bOpen ) { return; }
			const bool bAll = !bFilter || NodeMatches( ui32Node );
			if ( _ui32Type < m_vNested.size() ) {
				for ( uint32_t ui32N : m_vNested[_ui32Type] ) { fType( ui32N, _ui32Indent + 1 ); }
			}
			for ( uint32_t ui32F : m_dnNet.Members( D::MX_T_FIELD, _ui32Type ) ) {
				if ( !bAll && !NodeMatches( Node( MX_N_FIELD, ui32F ) ) ) { continue; }
				const uint16_t ui16Flags = uint16_t( m_dnNet.Value( D::MX_T_FIELD, ui32F, 0 ) );
				fRow( Node( MX_N_FIELD, ui32F ), _ui32Indent + 1, CPeTable::MX_E_NONE, (ui16Flags & 0x40) ? std::wstring( _DEC_WS_CB6AD5D8_constant ) : ((ui16Flags & 0x10) ? std::wstring( _DEC_WS_1A111316_static_field ) : std::wstring( _DEC_WS_5BF54558_field )),
					wchar_t( 0xE8EC ), (uint32_t( D::MX_T_FIELD ) << 24) | ui32F );
			}
			for ( uint32_t ui32P : m_dnNet.Members( D::MX_T_PROPERTY, _ui32Type ) ) {
				if ( !bAll && !NodeMatches( Node( MX_N_PROPERTY, ui32P ) ) ) { continue; }
				fRow( Node( MX_N_PROPERTY, ui32P ), _ui32Indent + 1, CPeTable::MX_E_NONE, _DEC_WS_8BF21CDE_property, wchar_t( 0xE713 ), (uint32_t( D::MX_T_PROPERTY ) << 24) | ui32P );
			}
			for ( uint32_t ui32E : m_dnNet.Members( D::MX_T_EVENT, _ui32Type ) ) {
				if ( !bAll && !NodeMatches( Node( MX_N_EVENT, ui32E ) ) ) { continue; }
				fRow( Node( MX_N_EVENT, ui32E ), _ui32Indent + 1, CPeTable::MX_E_NONE, _DEC_WS_3BAE0AA7_event, wchar_t( 0xE945 ), (uint32_t( D::MX_T_EVENT ) << 24) | ui32E );
			}
			for ( uint32_t ui32M : m_dnNet.Members( D::MX_T_METHODDEF, _ui32Type ) ) {
				if ( !bAll && !NodeMatches( Node( MX_N_METHOD, ui32M ) ) ) { continue; }
				const uint16_t ui16Flags = uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, ui32M, 2 ) );
				const std::wstring wsName = m_dnNet.String( m_dnNet.Value( D::MX_T_METHODDEF, ui32M, 3 ) );
				std::wstring wsKind = (ui16Flags & 0x10) ? std::wstring( _DEC_WS_CF7CB2A1_static_method ) : std::wstring( _DEC_WS_5E593A60_method );
				if ( wsName == _DEC_WS_9ED69961__ctor || wsName == _DEC_WS_74F33761__cctor ) { wsKind = (ui16Flags & 0x10) ? std::wstring( _DEC_WS_72A0D96B_type_initializer ) : std::wstring( _DEC_WS_7DD91A39_constructor ); }
				else if ( ui16Flags & 0x2000 ) { wsKind = _DEC_WS_B1AAA3B4_P_Invoke; }
				fRow( Node( MX_N_METHOD, ui32M ), _ui32Indent + 1, CPeTable::MX_E_NONE, wsKind, wchar_t( 0xE943 ), (uint32_t( D::MX_T_METHODDEF ) << 24) | ui32M );
			}
		};
		for ( size_t N = 0; N < m_vNamespaces.size(); ++N ) {
			const MX_NAMESPACE & nSpace = m_vNamespaces[N];
			bool bAny = !bFilter;
			for ( size_t I = 0; I < nSpace.vTypes.size() && !bAny; ++I ) { bAny = TypeVisible( nSpace.vTypes[I], 0 ); }
			if ( !bAny ) { continue; }
			const uint32_t ui32Node = Node( MX_N_NAMESPACE, uint32_t( N ) );
			const bool bOpen = bFilter || m_sExpanded.count( ui32Node ) != 0;
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = ui32Node;
			rRow.vCells = { CSecureWString( NodeText( ui32Node ) ), _DEC_WS_33E16B56_namespace, CPeFormat::Dec( nSpace.vTypes.size() ) + (nSpace.vTypes.size() == 1 ? _DEC_WS_AA79502C__type : _DEC_WS_297CDAB8__types) };
			rRow.vIcons = { wchar_t( 0xE8B7 ) };
			rRow.ui8Expander = bOpen ? CPeTable::MX_E_EXPANDED : CPeTable::MX_E_COLLAPSED;
			vRows.push_back( rRow );
			if ( !bOpen ) { continue; }
			for ( uint32_t ui32T : nSpace.vTypes ) { fType( ui32T, 1 ); }
		}
		m_bUpdating = true;
		m_ptTree->SetRows( vRows );
		if ( m_ui32Node ) { m_ptTree->SetSelectedId( m_ui32Node, false ); }
		m_bUpdating = false;
	}

	/**
	 * Follows an IL instruction: selects a branch target, or shows the method, field, or type that the operand names.
	 *
	 * \param _sIndex The instruction.
	 **/
	void CPeDotNetPage::FollowInstruction( size_t _sIndex ) {
		try {
			if ( _sIndex >= m_vIl.size() ) { return; }
			const D::MX_INSTRUCTION & iIns = m_vIl[_sIndex];
			if ( iIns.vTargets.size() ) {
				for ( size_t I = 0; I < m_vIl.size(); ++I ) {
					if ( m_vIl[I].ui32Offset == iIns.vTargets[0] ) {
						m_ptIl->SetSelectedId( uint32_t( I ), false );
						SetMessage( _DEC_WS_69EA6BB2_Jumped_to_ + CSecureWString( Label( iIns.vTargets[0] ) ) + _DEC_WS_0ED4E242__, false );
						return;
					}
				}
				SetMessage( _DEC_WS_E8CF304F_The_branch_target_is_not_the_start_of_an_instruction_, true );
				return;
			}
			const uint8_t ui8Op = iIns.ui8Operand;
			if ( ui8Op == D::MX_O_METHOD || ui8Op == D::MX_O_FIELD || ui8Op == D::MX_O_TYPE || ui8Op == D::MX_O_TOKEN ) {
				uint32_t ui32Tok = uint32_t( iIns.ui64Operand );
				if ( (ui32Tok >> 24) == D::MX_T_METHODSPEC ) { ui32Tok = D::CodedToken( D::MX_CI_METHODDEFORREF, m_dnNet.Value( D::MX_T_METHODSPEC, ui32Tok & 0xFFFFFF, 0 ) ); }
				if ( !SelectToken( ui32Tok ) ) { SetMessage( _DEC_WS_E0CB4583_The_operand_is_defined_in_another_assembly_, false ); }
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the tree node of a token.
	 *
	 * \param _ui32Token The token.
	 * \return Returns the node ID, or 0.
	 **/
	uint32_t CPeDotNetPage::NodeOfToken( uint32_t _ui32Token ) {
		const uint32_t ui32Row = _ui32Token & 0xFFFFFF;
		if ( !ui32Row ) { return 0; }
		switch ( _ui32Token >> 24 ) {
			case D::MX_T_TYPEDEF : { return Node( MX_N_TYPE, ui32Row ); }
			case D::MX_T_FIELD : { return Node( MX_N_FIELD, ui32Row ); }
			case D::MX_T_METHODDEF : { return Node( MX_N_METHOD, ui32Row ); }
			case D::MX_T_PROPERTY : { return Node( MX_N_PROPERTY, ui32Row ); }
			case D::MX_T_EVENT : { return Node( MX_N_EVENT, ui32Row ); }
			default : { return 0; }
		}
	}

	/**
	 * Selects a token in the type tree (expanding its parents).
	 *
	 * \param _ui32Token A TypeDef, MethodDef, Field, Property, or Event token.
	 * \return Returns true if the token was found.
	 **/
	bool CPeDotNetPage::SelectToken( uint32_t _ui32Token ) {
		const uint32_t ui32Node = NodeOfToken( _ui32Token );
		if ( !ui32Node || !m_ptTree || !m_ptsTabs ) { return false; }
		const uint32_t ui32Row = NodeRow( ui32Node );
		uint32_t ui32Type = 0;
		switch ( NodeKind( ui32Node ) ) {
			case MX_N_TYPE : { ui32Type = m_dnNet.EnclosingType( ui32Row ); break; }
			case MX_N_FIELD : { ui32Type = m_dnNet.FieldOwner( ui32Row ); break; }
			case MX_N_METHOD : { ui32Type = m_dnNet.MethodOwner( ui32Row ); break; }
			case MX_N_PROPERTY : {}
			case MX_N_EVENT : {
				const uint8_t ui8Map = NodeKind( ui32Node ) == MX_N_PROPERTY ? D::MX_T_PROPERTYMAP : D::MX_T_EVENTMAP;
				const uint8_t ui8Table = NodeKind( ui32Node ) == MX_N_PROPERTY ? D::MX_T_PROPERTY : D::MX_T_EVENT;
				for ( uint32_t I = 1; I <= m_dnNet.Rows( ui8Map ) && !ui32Type; ++I ) {
					const uint32_t ui32Parent = m_dnNet.Value( ui8Map, I, 0 );
					const std::vector<uint32_t> vMembers = m_dnNet.Members( ui8Table, ui32Parent );
					if ( std::find( vMembers.begin(), vMembers.end(), ui32Row ) != vMembers.end() ) { ui32Type = ui32Parent; }
				}
				break;
			}
			default : {}
		}
		if ( NodeKind( ui32Node ) != MX_N_TYPE && !ui32Type ) { return false; }
		uint32_t ui32Top = NodeKind( ui32Node ) == MX_N_TYPE ? ui32Row : ui32Type;
		for ( uint32_t ui32Cur = ui32Type, D2 = 0; ui32Cur && D2 < 32; ui32Cur = m_dnNet.EnclosingType( ui32Cur ), ++D2 ) {
			m_sExpanded.insert( Node( MX_N_TYPE, ui32Cur ) );
			ui32Top = ui32Cur;
		}
		for ( uint32_t D2 = 0; D2 < 32 && m_dnNet.EnclosingType( ui32Top ); ++D2 ) { ui32Top = m_dnNet.EnclosingType( ui32Top ); }
		for ( size_t N = 0; N < m_vNamespaces.size(); ++N ) {
			if ( std::find( m_vNamespaces[N].vTypes.begin(), m_vNamespaces[N].vTypes.end(), ui32Top ) != m_vNamespaces[N].vTypes.end() ) { m_sExpanded.insert( Node( MX_N_NAMESPACE, uint32_t( N ) ) ); }
		}
		if ( m_wsTypeFilter.size() && m_pwTypeFilter ) {
			m_bUpdating = true;
			::SetWindowTextW( m_pwTypeFilter->Wnd(), std::wstring().c_str() );
			m_bUpdating = false;
			m_wsTypeFilter.clear();
		}
		m_ui32Node = ui32Node;
		m_ptsTabs->SetSelected( MX_T_TYPES, false );
		FillTree();
		UpdateMember();
		UpdateButtons();
		Layout();
		if ( m_fOnSelChanged ) { m_fOnSelChanged(); }
		return true;
	}

	/**
	 * Gets the default value of a field, parameter, or property.
	 *
	 * \param _ui32Token The token.
	 * \return Returns the value, or an empty string.
	 **/
	std::wstring CPeDotNetPage::ConstantText( uint32_t _ui32Token ) const {
		for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_CONSTANT ); ++I ) {
			if ( D::CodedToken( D::MX_CI_HASCONSTANT, m_dnNet.Value( D::MX_T_CONSTANT, I, 1 ) ) != _ui32Token ) { continue; }
			const uint8_t ui8Type = uint8_t( m_dnNet.Value( D::MX_T_CONSTANT, I, 0 ) );
			std::vector<uint8_t> vV;
			if ( !m_dnNet.Blob( m_dnNet.Value( D::MX_T_CONSTANT, I, 2 ), vV ) ) { return std::wstring(); }
			auto fU = [&]( size_t _sN ) -> uint64_t {
				uint64_t ui64R = 0;
				for ( size_t J = 0; J < _sN && J < vV.size(); ++J ) { ui64R |= uint64_t( vV[J] ) << (J * 8); }
				return ui64R;
			};
			switch ( ui8Type ) {
				case 0x02 : { return vV.size() >= 1 ? (vV[0] ? std::wstring( _DEC_WS_FDFC4C8D_true ) : std::wstring( _DEC_WS_2BCD6830_false )) : std::wstring(); }
				case 0x03 : { return vV.size() >= 2 ? D::Literal( std::wstring( 1, wchar_t( fU( 2 ) ) ) ) : std::wstring(); }
				case 0x04 : { return std::to_wstring( int8_t( fU( 1 ) ) ); }
				case 0x05 : { return std::to_wstring( uint8_t( fU( 1 ) ) ); }
				case 0x06 : { return std::to_wstring( int16_t( fU( 2 ) ) ); }
				case 0x07 : { return std::to_wstring( uint16_t( fU( 2 ) ) ); }
				case 0x08 : { return std::to_wstring( int32_t( fU( 4 ) ) ); }
				case 0x09 : { return std::to_wstring( uint32_t( fU( 4 ) ) ); }
				case 0x0A : { return std::to_wstring( int64_t( fU( 8 ) ) ); }
				case 0x0B : { return std::to_wstring( fU( 8 ) ); }
				case 0x0C : {
					float fV = 0.0f;
					if ( vV.size() >= 4 ) { std::memcpy( &fV, vV.data(), 4 ); }
					return CPeFormat::Fixed( double( fV ), 6 );
				}
				case 0x0D : {
					double dV = 0.0;
					if ( vV.size() >= 8 ) { std::memcpy( &dV, vV.data(), 8 ); }
					return CPeFormat::Fixed( dV, 10 );
				}
				case 0x0E : {
					std::wstring wsS;
					for ( size_t J = 0; J + 1 < vV.size(); J += 2 ) { wsS.push_back( wchar_t( vV[J] | (vV[J+1] << 8) ) ); }
					return D::Literal( wsS );
				}
				case 0x12 : { return _DEC_WS_25CBFC4F_null; }
				default : { return D::Hex( fU( std::min<size_t>( vV.size(), 8 ) ), 2 ); }
			}
		}
		return std::wstring();
	}

	/**
	 * Fills the details of the selected tree node.
	 **/
	void CPeDotNetPage::UpdateMember() {
		if ( !m_ppgMember || !m_ppgBody || !m_ptIl || !m_ptEh ) { return; }
		const MX_COLORS & cColors = Colors();
		const uint32_t ui32Row = NodeRow( m_ui32Node );
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		m_mbBody = D::MX_METHOD_BODY();
		m_vIl.clear();
		std::vector<CPeTable::MX_ROW> vIlRows, vEhRows;
		auto fAttrs = [&]( uint32_t _ui32Token, CPePropertyGrid::MX_GROUP &_gGroup ) {
			std::vector<std::wstring> vText;
			for ( const auto & aAttr : m_vAttributes ) {
				if ( aAttr.ui32Parent != _ui32Token ) { continue; }
				std::wstring wsT = aAttr.wsType;
				const size_t sDot = wsT.rfind( L'.' );
				if ( sDot != std::wstring::npos ) { wsT = wsT.substr( sDot + 1 ); }
				vText.push_back( std::wstring( 1, L'[' ) + wsT + (aAttr.wsArguments.size() && aAttr.bDecoded ? std::wstring( 1, L'(' ) + aAttr.wsArguments + std::wstring( 1, L')' ) : std::wstring()) + std::wstring( 1, L']' ) );
			}
			if ( vText.empty() ) { return; }
			std::wstring wsNote;
			for ( size_t I = 0; I < vText.size() && I < 24; ++I ) {
				if ( I ) { wsNote.push_back( L'\n' ); }
				wsNote += vText[I];
			}
			_gGroup.swsNote = CSecureWString( wsNote );
		};
		switch ( NodeKind( m_ui32Node ) ) {
			case MX_N_NAMESPACE : {
				if ( ui32Row >= m_vNamespaces.size() ) { break; }
				CPePropertyGrid::MX_GROUP gNs;
				gNs.swsTitle = _DEC_WS_B110E9F5_Namespace;
				gNs.vProperties.push_back( { _DEC_WS_FE11D138_Name, CSecureWString( NodeText( m_ui32Node ) ), true } );
				gNs.vProperties.push_back( { _DEC_WS_970F9D3A_Top_level_types, CPeFormat::Dec( m_vNamespaces[ui32Row].vTypes.size() ), false } );
				uint64_t ui64Public = 0;
				for ( uint32_t ui32T : m_vNamespaces[ui32Row].vTypes ) { ui64Public += (m_dnNet.Value( D::MX_T_TYPEDEF, ui32T, 0 ) & 7) == 1 ? 1 : 0; }
				gNs.vProperties.push_back( { _DEC_WS_4ADA52DC_Public_types, CPeFormat::Dec( ui64Public ), false } );
				vGroups.push_back( gNs );
				break;
			}
			case MX_N_TYPE : {
				const uint32_t ui32Token = (uint32_t( D::MX_T_TYPEDEF ) << 24) | ui32Row;
				const uint32_t ui32Flags = m_dnNet.Value( D::MX_T_TYPEDEF, ui32Row, 0 );
				CPePropertyGrid::MX_GROUP gType;
				gType.swsTitle = _DEC_WS_2CECF817_Type;
				gType.vProperties.push_back( { _DEC_WS_22B79679_Full_name, CSecureWString( m_dnNet.TypeDefName( ui32Row, true ) ), true } );
				gType.vProperties.push_back( { _DEC_WS_9BF613E7_Kind, CSecureWString( m_dnNet.TypeKind( ui32Row ) ), false } );
				gType.vProperties.push_back( { _DEC_WS_7EC69DA0_Attributes, CSecureWString( D::TypeAttributes( ui32Flags ) ), false } );
				const uint32_t ui32Base = D::CodedToken( D::MX_CI_TYPEDEFORREF, m_dnNet.Value( D::MX_T_TYPEDEF, ui32Row, 3 ) );
				gType.vProperties.push_back( { _DEC_WS_E3CE6C64_Base_type, (ui32Base & 0xFFFFFF) ? CSecureWString( m_dnNet.TypeName( ui32Base ) ) : CPeFormat::Dash(), true } );
				std::vector<std::wstring> vIfaces;
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_INTERFACEIMPL ); ++I ) {
					if ( m_dnNet.Value( D::MX_T_INTERFACEIMPL, I, 0 ) == ui32Row ) { vIfaces.push_back( m_dnNet.TypeName( D::CodedToken( D::MX_CI_TYPEDEFORREF, m_dnNet.Value( D::MX_T_INTERFACEIMPL, I, 1 ) ) ) ); }
				}
				std::wstring wsIfaces;
				for ( size_t I = 0; I < vIfaces.size() && I < 16; ++I ) {
					if ( I ) { wsIfaces += _DEC_WS_43865999___; }
					wsIfaces += vIfaces[I];
				}
				if ( vIfaces.size() > 16 ) { wsIfaces += _DEC_WS_CC71007E______; }
				gType.vProperties.push_back( { _DEC_WS_AC05965E_Interfaces, wsIfaces.size() ? CSecureWString( wsIfaces ) : CPeFormat::Dash(), true } );
				gType.vProperties.push_back( { _DEC_WS_9EF68E3F_Token, Token( ui32Token ), true } );
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_CLASSLAYOUT ); ++I ) {
					if ( m_dnNet.Value( D::MX_T_CLASSLAYOUT, I, 2 ) == ui32Row ) {
						gType.vProperties.push_back( { _DEC_WS_3D966ED4_Layout, _DEC_WS_8A5D4F6D_Pack_ + CPeFormat::Dec( m_dnNet.Value( D::MX_T_CLASSLAYOUT, I, 0 ) ) + _DEC_WS_1003F99A___size_ + CPeFormat::Dec( m_dnNet.Value( D::MX_T_CLASSLAYOUT, I, 1 ) ), false } );
					}
				}
				CPePropertyGrid::MX_GROUP gMembers;
				gMembers.swsTitle = _DEC_WS_8A1DEB63_Members;
				gMembers.vProperties.push_back( { _DEC_WS_7949E6BE_Fields, CPeFormat::Dec( m_dnNet.Members( D::MX_T_FIELD, ui32Row ).size() ), false } );
				gMembers.vProperties.push_back( { _DEC_WS_995FCEF5_Methods, CPeFormat::Dec( m_dnNet.Members( D::MX_T_METHODDEF, ui32Row ).size() ), false } );
				gMembers.vProperties.push_back( { _DEC_WS_C89E3217_Properties, CPeFormat::Dec( m_dnNet.Members( D::MX_T_PROPERTY, ui32Row ).size() ), false } );
				gMembers.vProperties.push_back( { _DEC_WS_542B527C_Events, CPeFormat::Dec( m_dnNet.Members( D::MX_T_EVENT, ui32Row ).size() ), false } );
				gMembers.vProperties.push_back( { _DEC_WS_4C79898B_Nested_types, CPeFormat::Dec( ui32Row < m_vNested.size() ? m_vNested[ui32Row].size() : 0 ), false } );
				fAttrs( ui32Token, gType );
				vGroups.push_back( gType );
				vGroups.push_back( gMembers );
				break;
			}
			case MX_N_FIELD : {
				const uint32_t ui32Token = (uint32_t( D::MX_T_FIELD ) << 24) | ui32Row;
				const uint16_t ui16Flags = uint16_t( m_dnNet.Value( D::MX_T_FIELD, ui32Row, 0 ) );
				CPePropertyGrid::MX_GROUP gField;
				gField.swsTitle = _DEC_WS_9A346A5C_Field;
				gField.vProperties.push_back( { _DEC_WS_FE11D138_Name, CSecureWString( m_dnNet.RowName( D::MX_T_FIELD, ui32Row ) ), true } );
				gField.vProperties.push_back( { _DEC_WS_2CECF817_Type, CSecureWString( m_dnNet.FieldType( ui32Row ) ), true } );
				gField.vProperties.push_back( { _DEC_WS_7EC69DA0_Attributes, CSecureWString( D::FieldAttributes( ui16Flags ) ), false } );
				gField.vProperties.push_back( { _DEC_WS_9EF68E3F_Token, Token( ui32Token ), true } );
				const std::wstring wsConst = ConstantText( ui32Token );
				if ( wsConst.size() ) { gField.vProperties.push_back( { _DEC_WS_DCB67730_Value, CSecureWString( wsConst ), true } ); }
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_FIELDRVA ); ++I ) {
					if ( m_dnNet.Value( D::MX_T_FIELDRVA, I, 1 ) == ui32Row ) { gField.vProperties.push_back( { _DEC_WS_EA0FD7AE_Initial_data_RVA, Hex8( m_dnNet.Value( D::MX_T_FIELDRVA, I, 0 ) ), true } ); }
				}
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_FIELDLAYOUT ); ++I ) {
					if ( m_dnNet.Value( D::MX_T_FIELDLAYOUT, I, 1 ) == ui32Row ) { gField.vProperties.push_back( { _DEC_WS_8ED3DBDB_Explicit_offset, CPeFormat::Dec( m_dnNet.Value( D::MX_T_FIELDLAYOUT, I, 0 ) ), false } ); }
				}
				fAttrs( ui32Token, gField );
				vGroups.push_back( gField );
				break;
			}
			case MX_N_PROPERTY : {}
			case MX_N_EVENT : {
				const bool bProp = NodeKind( m_ui32Node ) == MX_N_PROPERTY;
				const uint8_t ui8Table = bProp ? D::MX_T_PROPERTY : D::MX_T_EVENT;
				const uint32_t ui32Token = (uint32_t( ui8Table ) << 24) | ui32Row;
				CPePropertyGrid::MX_GROUP gProp;
				gProp.swsTitle = bProp ? _DEC_WS_72847E88_Property : _DEC_WS_FA6F25A3_Event;
				gProp.vProperties.push_back( { _DEC_WS_FE11D138_Name, CSecureWString( m_dnNet.String( m_dnNet.Value( ui8Table, ui32Row, 1 ) ) ), true } );
				gProp.vProperties.push_back( { _DEC_WS_2CECF817_Type, CSecureWString( bProp ? m_dnNet.PropertyType( ui32Row ) : m_dnNet.TypeName( D::CodedToken( D::MX_CI_TYPEDEFORREF, m_dnNet.Value( D::MX_T_EVENT, ui32Row, 2 ) ) ) ), true } );
				gProp.vProperties.push_back( { _DEC_WS_9EF68E3F_Token, Token( ui32Token ), true } );
				const uint32_t ui32Assoc = bProp ? ((ui32Row << 1) | 1) : (ui32Row << 1);
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_METHODSEMANTICS ); ++I ) {
					if ( m_dnNet.Value( D::MX_T_METHODSEMANTICS, I, 2 ) != ui32Assoc ) { continue; }
					const uint32_t ui32Sem = m_dnNet.Value( D::MX_T_METHODSEMANTICS, I, 0 );
					CSecureWString swsRole = _DEC_WS_18991A24_Other;
					if ( ui32Sem & 0x01 ) { swsRole = _DEC_WS_7B2E5B72_Setter; }
					else if ( ui32Sem & 0x02 ) { swsRole = _DEC_WS_E3691BFF_Getter; }
					else if ( ui32Sem & 0x08 ) { swsRole = _DEC_WS_C5573507_Add; }
					else if ( ui32Sem & 0x10 ) { swsRole = _DEC_WS_6F2C1806_Remove; }
					else if ( ui32Sem & 0x20 ) { swsRole = _DEC_WS_79A7B49D_Raise; }
					const uint32_t ui32M = m_dnNet.Value( D::MX_T_METHODSEMANTICS, I, 1 );
					gProp.vProperties.push_back( { swsRole, CSecureWString( ui32M < m_vMethodText.size() ? m_vMethodText[ui32M] : std::wstring() ), true } );
				}
				if ( bProp ) {
					const std::wstring wsConst = ConstantText( ui32Token );
					if ( wsConst.size() ) { gProp.vProperties.push_back( { _DEC_WS_2CE33943_Default, CSecureWString( wsConst ), true } ); }
				}
				fAttrs( ui32Token, gProp );
				vGroups.push_back( gProp );
				break;
			}
			case MX_N_METHOD : {
				const uint32_t ui32Token = (uint32_t( D::MX_T_METHODDEF ) << 24) | ui32Row;
				const uint16_t ui16Impl = uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, ui32Row, 1 ) );
				const uint16_t ui16Flags = uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, ui32Row, 2 ) );
				CPePropertyGrid::MX_GROUP gMethod;
				gMethod.swsTitle = _DEC_WS_59F53F56_Method;
				gMethod.vProperties.push_back( { _DEC_WS_2C7983E2_Signature, CSecureWString( ui32Row < m_vMethodText.size() ? m_vMethodText[ui32Row] : std::wstring() ), true } );
				gMethod.vProperties.push_back( { _DEC_WS_12874281_Declaring_type, CSecureWString( m_dnNet.TypeDefName( m_dnNet.MethodOwner( ui32Row ), true ) ), true } );
				gMethod.vProperties.push_back( { _DEC_WS_7EC69DA0_Attributes, CSecureWString( D::MethodAttributes( ui16Flags, ui16Impl ) ), false } );
				gMethod.vProperties.push_back( { _DEC_WS_9EF68E3F_Token, Token( ui32Token ), true } );
				gMethod.vProperties.push_back( { _DEC_WS_7D43A818_RVA, Hex8( m_dnNet.Value( D::MX_T_METHODDEF, ui32Row, 0 ) ), true } );
				if ( m_dnNet.Header().ui32EntryPoint == ui32Token && !(m_dnNet.Header().ui32Flags & D::MX_CF_NATIVE_ENTRYPOINT) ) { gMethod.vProperties.push_back( { _DEC_WS_4F57A041_Entry_point, _DEC_WS_4DAA7349_Yes, false } ); }
				for ( uint32_t I = 1; I <= m_dnNet.Rows( D::MX_T_IMPLMAP ); ++I ) {
					if ( D::CodedToken( D::MX_CI_MEMBERFORWARDED, m_dnNet.Value( D::MX_T_IMPLMAP, I, 1 ) ) != ui32Token ) { continue; }
					gMethod.vProperties.push_back( { _DEC_WS_B1AAA3B4_P_Invoke, CSecureWString( m_dnNet.RowName( D::MX_T_MODULEREF, m_dnNet.Value( D::MX_T_IMPLMAP, I, 3 ) ) ) + _DEC_WS_9E6BFFD3__ +
						CSecureWString( m_dnNet.String( m_dnNet.Value( D::MX_T_IMPLMAP, I, 2 ) ) ), true } );
				}
				fAttrs( ui32Token, gMethod );
				vGroups.push_back( gMethod );

				D::MX_CONTEXT cCtx;
				cCtx.ui32Method = ui32Row;
				cCtx.ui32Type = m_dnNet.MethodOwner( ui32Row );
				CPePropertyGrid::MX_GROUP gBody;
				gBody.swsTitle = _DEC_WS_3A62890D_Method_body;
				if ( m_dnNet.ReadMethodBody( ui32Row, m_mbBody ) ) {
					gBody.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, Hex8( m_mbBody.ui64FileOffset ), true } );
					gBody.vProperties.push_back( { _DEC_WS_69DEADF7_Header, m_mbBody.bTiny ? CSecureWString( _DEC_WS_269D0239_Tiny__1_byte_ ) : CSecureWString( _DEC_WS_61C28646_Fat__ + CPeFormat::Dec( m_mbBody.ui32HeaderSize ) + _DEC_WS_0FCE4654__bytes_ ), false } );
					gBody.vProperties.push_back( { _DEC_WS_3858BB16_Code_size, Bytes( m_mbBody.ui32CodeSize ), false } );
					gBody.vProperties.push_back( { _DEC_WS_8A3447D6_Max_stack, CPeFormat::Dec( m_mbBody.ui16MaxStack ), false } );
					const std::vector<std::wstring> vLocals = m_dnNet.Locals( m_mbBody, cCtx );
					std::wstring wsLocals;
					for ( size_t I = 0; I < vLocals.size() && I < 32; ++I ) {
						if ( I ) { wsLocals += _DEC_WS_43865999___; }
						wsLocals += std::wstring( 1, L'[' ) + std::to_wstring( I ) + _DEC_WS_75A2112E___ + vLocals[I];
					}
					if ( vLocals.size() > 32 ) { wsLocals += _DEC_WS_CC71007E______; }
					gBody.vProperties.push_back( { _DEC_WS_B2F876FF_Locals, wsLocals.size() ? CSecureWString( CSecureWString( wsLocals ) + (m_mbBody.bInitLocals ? CSecureWString( _DEC_WS_B8122084___init_ ) : CSecureWString()) ) : CPeFormat::Dash(), true } );
					gBody.vProperties.push_back( { _DEC_WS_D6BF6D05_Exception_clauses, CPeFormat::Dec( m_mbBody.vClauses.size() ), false } );
					m_vIl = m_dnNet.Disassemble( m_mbBody, cCtx );
					for ( size_t I = 0; I < m_vIl.size(); ++I ) {
						const D::MX_INSTRUCTION & iIns = m_vIl[I];
						CSecureWString swsBytes;
						for ( uint32_t B = 0; B < iIns.ui32Size && B < 8 && iIns.ui32Offset + B < m_mbBody.vCode.size(); ++B ) {
							if ( B ) { swsBytes.push_back( L' ' ); }
							swsBytes += D::Hex( m_mbBody.vCode[iIns.ui32Offset+B], 2 ).substr( 2 );
						}
						if ( iIns.ui32Size > 8 ) { swsBytes += _DEC_WS_2F26EA7A_____; }
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( I );
						const std::wstring wsName = D::OpcodeName( iIns.ui16Opcode );
						rRow.vCells = { CSecureWString( Label( iIns.ui32Offset ) ), swsBytes, wsName.size() ? CSecureWString( wsName ) : CSecureWString( _DEC_WS_C7F186C7__invalid_ ), CSecureWString( iIns.wsOperand ) };
						COLORREF crOp = CLR_INVALID;
						if ( iIns.vTargets.size() || iIns.ui16Opcode == 0x2A || iIns.ui16Opcode == 0x7A || iIns.ui16Opcode == 0xFE1A ) { crOp = cColors.crAccent; }
						else if ( iIns.ui8Operand == D::MX_O_INVALID ) { crOp = cColors.crBad; }
						COLORREF crOperand = iIns.ui8Operand == D::MX_O_STRING ? cColors.crGood : CLR_INVALID;
						rRow.vColors = { cColors.crSubtle, cColors.crSubtle, crOp, crOperand };
						vIlRows.push_back( rRow );
					}
					for ( size_t I = 0; I < m_mbBody.vClauses.size(); ++I ) {
						const D::MX_EH_CLAUSE & ecC = m_mbBody.vClauses[I];
						CPeTable::MX_ROW rRow;
						rRow.ui32Id = uint32_t( I );
						std::wstring wsExtra;
						if ( (ecC.ui32Flags & 7) == 0 ) { wsExtra = m_dnNet.TokenText( ecC.ui32Extra ); }
						else if ( (ecC.ui32Flags & 7) == 1 ) { wsExtra = _DEC_WS_12E1D527_filter_at_ + Label( ecC.ui32Extra ); }
						rRow.vCells = { CSecureWString( ClauseKind( ecC.ui32Flags ) ), CSecureWString( Label( ecC.ui32TryOffset ) ) + EnDash() + CSecureWString( Label( ecC.ui32TryOffset + ecC.ui32TryLength ) ),
							CSecureWString( Label( ecC.ui32HandlerOffset ) ) + EnDash() + CSecureWString( Label( ecC.ui32HandlerOffset + ecC.ui32HandlerLength ) ), wsExtra.size() ? CSecureWString( wsExtra ) : CPeFormat::Dash() };
						vEhRows.push_back( rRow );
					}
				}
				else {
					gBody.swsNote = CSecureWString( m_mbBody.wsError );
					gBody.crNote = cColors.crSubtle;
				}
				m_ppgBody->SetGroups( { gBody } );
				break;
			}
			default : {
				CPePropertyGrid::MX_GROUP gNone;
				gNone.swsTitle = _DEC_WS_14548E74_Selection;
				gNone.swsNote = _DEC_WS_DAB7BDE5_Select_a_namespace__type__or_member_in_the_tree___Double_click_an_IL_instruction_to_follow_a_branch_or_jump_to_a_method__field__or_type_defined_in_this_assembly_;
				vGroups.push_back( gNone );
			}
		}
		m_ppgMember->SetGroups( vGroups );
		m_bUpdating = true;
		m_ptIl->SetRows( vIlRows );
		m_ptEh->SetRows( vEhRows );
		m_bUpdating = false;
	}

	/**
	 * Fills the Overview tab.
	 **/
	void CPeDotNetPage::FillOverview() {
		if ( !m_ppgOverview ) { return; }
		const D::MX_CLI_HEADER & chH = m_dnNet.Header();
		const CSecureWString swsDash = CPeFormat::Dash();
		auto fDir = [&]( const D::MX_DIR &_dDir ) -> CSecureWString {
			if ( !_dDir.ui32Rva && !_dDir.ui32Size ) { return swsDash; }
			return _DEC_WS_FA7D14BB_RVA_ + Hex8( _dDir.ui32Rva ) + CPeFormat::Dot() + Bytes( _dDir.ui32Size );
		};
		std::vector<CPePropertyGrid::MX_GROUP> vGroups;
		CPePropertyGrid::MX_GROUP gCli;
		gCli.swsTitle = _DEC_WS_887ECDFE_CLI_header;
		gCli.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, Hex8( chH.ui64Offset ), true } );
		gCli.vProperties.push_back( { _DEC_WS_8E2B6A74_Runtime_version, CPeFormat::Dec( chH.ui16Major ) + _DEC_WS_0ED4E242__ + CPeFormat::Dec( chH.ui16Minor ), false } );
		gCli.vProperties.push_back( { _DEC_WS_CAC46EBE_Flags, Hex8( chH.ui32Flags ) + _DEC_WS_E1E89EA7___ + CSecureWString( D::HeaderFlags( chH.ui32Flags ) ) + _DEC_WS_90B077E1__, false } );
		CSecureWString swsEntry = swsDash;
		if ( chH.ui32Flags & D::MX_CF_NATIVE_ENTRYPOINT ) { swsEntry = _DEC_WS_6B20B1FE_Native_code_at_RVA_ + Hex8( chH.ui32EntryPoint ); }
		else if ( chH.ui32EntryPoint ) { swsEntry = Token( chH.ui32EntryPoint ) + _DEC_WS_E96CCF45__ + CSecureWString( m_dnNet.TokenText( chH.ui32EntryPoint ) ); }
		gCli.vProperties.push_back( { _DEC_WS_4F57A041_Entry_point, swsEntry, true } );
		gCli.vProperties.push_back( { _DEC_WS_B6625642_Metadata, fDir( chH.dMetaData ), true } );
		gCli.vProperties.push_back( { _DEC_WS_6D97690D_Resources, fDir( chH.dResources ), true } );
		CSecureWString swsSn = fDir( chH.dStrongName );
		if ( chH.dStrongName.ui32Size ) { swsSn += m_dnNet.StrongNameEmpty() ? _DEC_WS_5B2C0385___empty__delay_signed_ : _DEC_WS_41C46FA3___signed_; }
		gCli.vProperties.push_back( { _DEC_WS_9FCD6DC2_Strong_name_signature, swsSn, true } );
		gCli.vProperties.push_back( { _DEC_WS_0C1B6800_V_table_fix_ups, chH.dVTableFixups.ui32Size ? CSecureWString( fDir( chH.dVTableFixups ) + CPeFormat::Dot() + CPeFormat::Dec( m_dnNet.VTableFixups().size() ) + _DEC_WS_2CC0D184__entries ) : swsDash, true } );
		CSecureWString swsNative = fDir( chH.dManagedNative );
		if ( m_dnNet.ReadyToRun() ) {
			uint16_t ui16Maj = 0, ui16Min = 0;
			uint32_t ui32Flags = 0, ui32Sections = 0;
			m_dnNet.ReadyToRunInfo( ui16Maj, ui16Min, ui32Flags, ui32Sections );
			swsNative += _DEC_WS_AC3104F0___ReadyToRun_ + CPeFormat::Dec( ui16Maj ) + _DEC_WS_0ED4E242__ + CPeFormat::Dec( ui16Min ) + _DEC_WS_43865999___ + CPeFormat::Dec( ui32Sections ) + _DEC_WS_249185DC__sections_;
		}
		gCli.vProperties.push_back( { _DEC_WS_9A22C0D9_Managed_native_header, swsNative, true } );
		vGroups.push_back( gCli );

		if ( m_dnNet.MetadataSize() ) {
			CPePropertyGrid::MX_GROUP gMeta;
			gMeta.swsTitle = _DEC_WS_B6625642_Metadata;
			uint16_t ui16Maj = 0, ui16Min = 0;
			m_dnNet.MetadataVersion( ui16Maj, ui16Min );
			gMeta.vProperties.push_back( { _DEC_WS_7DA1C37A_File_offset, Hex8( m_dnNet.MetadataOffset() ), true } );
			gMeta.vProperties.push_back( { _DEC_WS_3E1CC3CD_Root_version, CPeFormat::Dec( ui16Maj ) + _DEC_WS_0ED4E242__ + CPeFormat::Dec( ui16Min ), false } );
			gMeta.vProperties.push_back( { _DEC_WS_1A1B35E7_Runtime, CSecureWString( m_dnNet.RuntimeVersion() ), true } );
			uint8_t ui8TMaj = 0, ui8TMin = 0;
			m_dnNet.TablesVersion( ui8TMaj, ui8TMin );
			gMeta.vProperties.push_back( { _DEC_WS_0C6E84BE_Tables_stream, (m_dnNet.Uncompressed() ? _DEC_WS_5607E277_____uncompressed__ : _DEC_WS_6D11FD61_____compressed__) + CPeFormat::Dec( ui8TMaj ) + _DEC_WS_0ED4E242__ + CPeFormat::Dec( ui8TMin ), false } );
			std::vector<std::wstring> vLarge;
			if ( m_dnNet.HeapSizes() & 1 ) { vLarge.push_back( _DEC_WS_F49036CB__Strings ); }
			if ( m_dnNet.HeapSizes() & 2 ) { vLarge.push_back( _DEC_WS_7CFD5FD3__GUID ); }
			if ( m_dnNet.HeapSizes() & 4 ) { vLarge.push_back( _DEC_WS_714A7727__Blob ); }
			std::wstring wsLarge;
			for ( size_t I = 0; I < vLarge.size(); ++I ) { wsLarge += (I ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + vLarge[I]; }
			gMeta.vProperties.push_back( { _DEC_WS_C57C4855_4_byte_heap_indexes, wsLarge.size() ? CSecureWString( wsLarge ) : CSecureWString( _DEC_WS_DFA2AFF1_None ), false } );
			if ( m_dnNet.Rows( D::MX_T_MODULE ) ) {
				gMeta.vProperties.push_back( { _DEC_WS_0B88231E_Module, CSecureWString( m_dnNet.String( m_dnNet.Value( D::MX_T_MODULE, 1, 1 ) ) ), true } );
				gMeta.vProperties.push_back( { _DEC_WS_70017C3B_MVID, CSecureWString( m_dnNet.GuidText( m_dnNet.Value( D::MX_T_MODULE, 1, 2 ) ) ), true } );
			}
			vGroups.push_back( gMeta );
		}

		if ( m_dnNet.Rows( D::MX_T_ASSEMBLY ) ) {
			CPePropertyGrid::MX_GROUP gAsm;
			gAsm.swsTitle = _DEC_WS_E37F8D5D_Assembly;
			const std::wstring wsDot( 1, L'.' );
			gAsm.vProperties.push_back( { _DEC_WS_FE11D138_Name, CSecureWString( m_dnNet.String( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 7 ) ) ), true } );
			gAsm.vProperties.push_back( { _DEC_WS_70A1EA5F_Version, CSecureWString( std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 1 ) ) + wsDot + std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 2 ) ) + wsDot +
				std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 3 ) ) + wsDot + std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 4 ) ) ), true } );
			const std::wstring wsCulture = m_dnNet.String( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 8 ) );
			gAsm.vProperties.push_back( { _DEC_WS_7914A577_Culture, wsCulture.size() ? CSecureWString( wsCulture ) : CSecureWString( _DEC_WS_6B99DC6C_Neutral ), false } );
			const uint32_t ui32Hash = m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 0 );
			CSecureWString swsHash = Hex8( ui32Hash );
			if ( ui32Hash == 0x8004 ) { swsHash += _DEC_WS_154DD620___SHA_1_; }
			else if ( ui32Hash == 0x800C ) { swsHash += _DEC_WS_77CAA812___SHA_256_; }
			else if ( ui32Hash == 0x800D ) { swsHash += _DEC_WS_F5983EA6___SHA_384_; }
			else if ( ui32Hash == 0x800E ) { swsHash += _DEC_WS_8978FD73___SHA_512_; }
			else if ( ui32Hash == 0x8003 ) { swsHash += _DEC_WS_B9B13F76___MD5_; }
			gAsm.vProperties.push_back( { _DEC_WS_F5AC6C65_Hash_algorithm, swsHash, true } );
			const uint32_t ui32Flags = m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 5 );
			std::vector<std::wstring> vF;
			if ( ui32Flags & 0x0001 ) { vF.push_back( _DEC_WS_55A564A9_public_key ); }
			if ( ui32Flags & 0x0100 ) { vF.push_back( _DEC_WS_EECB514F_retargetable ); }
			if ( (ui32Flags & 0x0E00) == 0x0200 ) { vF.push_back( _DEC_WS_5F1792FF_Windows_Runtime ); }
			if ( ui32Flags & 0x4000 ) { vF.push_back( _DEC_WS_80DF393E_JIT_optimizer_disabled ); }
			if ( ui32Flags & 0x8000 ) { vF.push_back( _DEC_WS_F3D4A770_JIT_tracking ); }
			std::wstring wsF;
			for ( size_t I = 0; I < vF.size(); ++I ) { wsF += (I ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + vF[I]; }
			gAsm.vProperties.push_back( { _DEC_WS_CAC46EBE_Flags, Hex8( ui32Flags ) + (wsF.size() ? CSecureWString( _DEC_WS_E1E89EA7___ + CSecureWString( wsF ) + _DEC_WS_90B077E1__ ) : CSecureWString()), false } );
			std::vector<uint8_t> vKey;
			m_dnNet.Blob( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 6 ), vKey );
			gAsm.vProperties.push_back( { _DEC_WS_1AF86779_Public_key, vKey.size() ? Bytes( vKey.size() ) : swsDash, false } );
			gAsm.vProperties.push_back( { _DEC_WS_7A271D09_Public_key_token, m_dnNet.PublicKeyToken().size() ? CSecureWString( m_dnNet.PublicKeyToken() ) : swsDash, true } );
			gAsm.vProperties.push_back( { _DEC_WS_B9BFB95D_Target_framework, m_wsFramework.size() ? CSecureWString( m_wsFramework ) : swsDash, false } );
			vGroups.push_back( gAsm );
		}

		if ( m_dnNet.MetadataValid() ) {
			CPePropertyGrid::MX_GROUP gCounts;
			gCounts.swsTitle = _DEC_WS_4D8C7321_Contents;
			const uint8_t ui8Tables[9] = { D::MX_T_TYPEDEF, D::MX_T_METHODDEF, D::MX_T_FIELD, D::MX_T_PROPERTY, D::MX_T_EVENT, D::MX_T_TYPEREF, D::MX_T_MEMBERREF, D::MX_T_ASSEMBLYREF,
				D::MX_T_CUSTOMATTRIBUTE };
			const CSecureWString swsNames[9] = { _DEC_WS_98F1A634_Types, _DEC_WS_995FCEF5_Methods, _DEC_WS_7949E6BE_Fields, _DEC_WS_C89E3217_Properties, _DEC_WS_542B527C_Events, _DEC_WS_67026312_Type_references, _DEC_WS_3729A7BA_Member_references,
				_DEC_WS_131B47C5_Assembly_references, _DEC_WS_4D1D3615_Custom_attributes };
			for ( size_t I = 0; I < 9; ++I ) { gCounts.vProperties.push_back( { swsNames[I], CPeFormat::Dec( m_dnNet.Rows( ui8Tables[I] ) ), false } ); }
			gCounts.vProperties.push_back( { _DEC_WS_CB2FE65C_Manifest_resources, CPeFormat::Dec( m_dnNet.Resources().size() ), false } );
			vGroups.push_back( gCounts );
		}
		m_ppgOverview->SetGroups( vGroups );

		std::vector<CPeTable::MX_ROW> vStreams;
		for ( size_t I = 0; I < m_dnNet.Streams().size(); ++I ) {
			const D::MX_STREAM & sS = m_dnNet.Streams()[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsWhat = _DEC_WS_629B9E5B_Unknown;
			if ( sS.wsName == _DEC_WS_48CD39A5___ ) { swsWhat = _DEC_WS_B5FCFFB1_Metadata_tables; }
			else if ( sS.wsName == _DEC_WS_BAAF39EB___ ) { swsWhat = _DEC_WS_AE062A7C_Metadata_tables__uncompressed_; }
			else if ( sS.wsName == _DEC_WS_F49036CB__Strings ) { swsWhat = _DEC_WS_DBCC7836_Identifiers__UTF_8_; }
			else if ( sS.wsName == _DEC_WS_F0E488F4__US ) { swsWhat = _DEC_WS_7F1C0C8A_String_literals__UTF_16_; }
			else if ( sS.wsName == _DEC_WS_7CFD5FD3__GUID ) { swsWhat = _DEC_WS_F270901C_GUIDs; }
			else if ( sS.wsName == _DEC_WS_714A7727__Blob ) { swsWhat = _DEC_WS_0EEA2A51_Signatures_and_binary_values; }
			else if ( sS.wsName == _DEC_WS_5D525FAB__Pdb ) { swsWhat = _DEC_WS_5BA4D097_Portable_PDB_header; }
			else if ( sS.wsName == _DEC_WS_41A8CA03__JTD ) { swsWhat = _DEC_WS_2C155948_Edit_and_continue_marker; }
			if ( !sS.bValid ) { swsWhat = _DEC_WS_3032D3FB_Outside_the_metadata; }
			rRow.vCells = { CSecureWString( sS.wsName ), Hex8( sS.ui32Offset ), CPeFormat::Dec( sS.ui32Size ), Hex8( sS.ui64FileOffset ), swsWhat };
			rRow.vSortKeys = { 0, sS.ui32Offset, sS.ui32Size, sS.ui64FileOffset, 0 };
			vStreams.push_back( rRow );
		}
		m_ptStreams->SetRows( vStreams );
		std::vector<CPeTable::MX_ROW> vFind;
		const MX_COLORS & cColors = Colors();
		for ( size_t I = 0; I < m_dnNet.Findings().size(); ++I ) {
			const D::MX_FINDING & fF = m_dnNet.Findings()[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { fF.ui8Severity == D::MX_S_ERROR ? _DEC_WS_9C1C9375_Error : (fF.ui8Severity == D::MX_S_WARNING ? _DEC_WS_8FF3A55A_Warning : _DEC_WS_AFE59754_Information), CSecureWString( fF.wsText ) };
			rRow.vColors = { fF.ui8Severity == D::MX_S_ERROR ? cColors.crBad : (fF.ui8Severity == D::MX_S_WARNING ? cColors.crWarning : cColors.crSubtle) };
			vFind.push_back( rRow );
		}
		m_ptFindings->SetRows( vFind );
	}

	/**
	 * Fills the table list.
	 **/
	void CPeDotNetPage::FillTableList() {
		if ( !m_ptTableList ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( uint8_t T = 0; T < D::MX_T_MAX; ++T ) {
			const D::MX_TABLE & tT = m_dnNet.Table( T );
			if ( !tT.bPresent ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = T;
			rRow.vCells = { CSecureWString( D::Hex( T, 2 ).substr( 2 ) ) + _DEC_WS_E96CCF45__ + CSecureWString( D::TableName( T ) ), CPeFormat::Dec( tT.ui32Rows ), T < D::MX_T_KNOWN ? CPeFormat::Dec( tT.ui32RowSize ) : CPeFormat::Dash() };
			if ( !tT.ui32Rows ) { rRow.vColors = { Colors().crSubtle, Colors().crSubtle, Colors().crSubtle }; }
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptTableList->SetRows( vRows );
		m_ptTableList->SetSelectedId( m_ui8Table, false );
		m_bUpdating = false;
	}

	/**
	 * Fills the rows of the selected table.
	 **/
	void CPeDotNetPage::FillRows() {
		if ( !m_ptRows ) { return; }
		const uint8_t ui8T = m_ui8Table;
		std::vector<CPeTable::MX_COLUMN> vCols;
		auto fCol = [&]( const CSecureWString &_swsTitle, int _iWidth, bool _bMono, bool _bRight ) {
			CPeTable::MX_COLUMN cCol;
			cCol.swsTitle = _swsTitle;
			cCol.iWidth = _iWidth;
			cCol.bMono = _bMono;
			cCol.bRight = _bRight;
			cCol.bTextSort = !_bRight && !_bMono;
			vCols.push_back( cCol );
		};
		fCol( _DEC_WS_70659EFF__, 50, false, true );
		fCol( _DEC_WS_9EF68E3F_Token, 100, true, false );
		const size_t sCols = D::ColumnCount( ui8T );
		for ( size_t C = 0; C < sCols; ++C ) {
			uint8_t ui8Arg = 0;
			const uint8_t ui8Type = D::ColumnType( ui8T, C, ui8Arg );
			const int iW = (ui8Type == D::MX_CT_U16 || ui8Type == D::MX_CT_U32) ? 100 : (ui8Type == D::MX_CT_BLOB ? 220 : (ui8Type == D::MX_CT_GUID ? 290 : 240));
			fCol( CSecureWString( D::ColumnName( ui8T, C ) ), iW, ui8Type == D::MX_CT_U16 || ui8Type == D::MX_CT_U32 || ui8Type == D::MX_CT_BLOB || ui8Type == D::MX_CT_GUID, false );
		}
		if ( vCols.size() > 2 ) { vCols.back().bStretch = true; }
		m_ptRows->SetColumns( vCols );
		std::vector<CPeTable::MX_ROW> vRows;
		const uint32_t ui32Rows = std::min<uint32_t>( m_dnNet.Rows( ui8T ), MAX_TABLE_ROWS );
		vRows.reserve( ui32Rows );
		for ( uint32_t R = 1; R <= ui32Rows; ++R ) {
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = R;
			rRow.vCells.push_back( CPeFormat::Dec( R ) );
			rRow.vCells.push_back( Token( (uint32_t( ui8T ) << 24) | R ) );
			rRow.vSortKeys.push_back( R );
			rRow.vSortKeys.push_back( R );
			for ( size_t C = 0; C < sCols; ++C ) {
				rRow.vCells.push_back( CSecureWString( m_dnNet.CellText( ui8T, R, C ) ) );
				rRow.vSortKeys.push_back( m_dnNet.Value( ui8T, R, C ) );
			}
			vRows.push_back( rRow );
		}
		m_ptRows->SetRows( vRows );
		if ( m_dnNet.Rows( ui8T ) > MAX_TABLE_ROWS ) { SetMessage( _DEC_WS_474C7CFB_Only_the_first_ + CPeFormat::Dec( MAX_TABLE_ROWS ) + _DEC_WS_1BB9441E__rows_are_shown_, true ); }
	}

	/**
	 * Reads the entries of the shown heap and fills the heap table.
	 *
	 * \param _bReload True to read the heap again.
	 **/
	void CPeDotNetPage::FillHeap( bool _bReload ) {
		if ( !m_ptHeap ) { return; }
		if ( _bReload ) {
			m_vHeap.clear();
			uint32_t ui32Size = 0;
			const std::wstring wsStream = m_ui32Heap == MX_H_STRINGS ? std::wstring( _DEC_WS_F49036CB__Strings ) : (m_ui32Heap == MX_H_US ? std::wstring( _DEC_WS_F0E488F4__US ) : (m_ui32Heap == MX_H_BLOB ? std::wstring( _DEC_WS_714A7727__Blob ) : std::wstring( _DEC_WS_7CFD5FD3__GUID )));
			const uint8_t * pui8H = m_dnNet.StreamData( wsStream, ui32Size );
			auto fLen = [&]( size_t _sPos, uint32_t &_ui32Len, uint32_t &_ui32Hdr ) -> bool {
				if ( _sPos >= ui32Size ) { return false; }
				const uint8_t ui8B = pui8H[_sPos];
				if ( (ui8B & 0x80) == 0 ) {
					_ui32Len = ui8B;
					_ui32Hdr = 1;
				}
				else if ( (ui8B & 0xC0) == 0x80 && _sPos + 2 <= ui32Size ) {
					_ui32Len = (uint32_t( ui8B & 0x3F ) << 8) | pui8H[_sPos+1];
					_ui32Hdr = 2;
				}
				else if ( (ui8B & 0xE0) == 0xC0 && _sPos + 4 <= ui32Size ) {
					_ui32Len = (uint32_t( ui8B & 0x1F ) << 24) | (uint32_t( pui8H[_sPos+1] ) << 16) | (uint32_t( pui8H[_sPos+2] ) << 8) | pui8H[_sPos+3];
					_ui32Hdr = 4;
				}
				else { return false; }
				return _sPos + _ui32Hdr + _ui32Len <= ui32Size;
			};
			if ( pui8H ) {
				switch ( m_ui32Heap ) {
					case MX_H_STRINGS : {
						size_t sPos = 1;
						while ( sPos < ui32Size && m_vHeap.size() < MAX_HEAP_ENTRIES ) {
							size_t sEnd = sPos;
							while ( sEnd < ui32Size && pui8H[sEnd] ) { ++sEnd; }
							MX_HEAP_ENTRY heE;
							heE.ui32Offset = uint32_t( sPos );
							heE.ui32Size = uint32_t( sEnd - sPos + 1 );
							heE.wsValue = m_dnNet.String( uint32_t( sPos ) );
							if ( sEnd > sPos ) { m_vHeap.push_back( heE ); }
							sPos = sEnd + 1;
						}
						break;
					}
					case MX_H_US : {}
					case MX_H_BLOB : {
						size_t sPos = 1;
						while ( sPos < ui32Size && m_vHeap.size() < MAX_HEAP_ENTRIES ) {
							uint32_t ui32Len = 0, ui32Hdr = 0;
							if ( !fLen( sPos, ui32Len, ui32Hdr ) ) { break; }
							MX_HEAP_ENTRY heE;
							heE.ui32Offset = uint32_t( sPos );
							heE.ui32Size = ui32Hdr + ui32Len;
							if ( m_ui32Heap == MX_H_US ) {
								bool bValid = false;
								heE.wsValue = D::Literal( m_dnNet.UserString( uint32_t( sPos ), bValid ) );
							}
							else {
								for ( uint32_t B = 0; B < ui32Len && B < 32; ++B ) {
									if ( B ) { heE.wsValue.push_back( L' ' ); }
									heE.wsValue += D::Hex( pui8H[sPos+ui32Hdr+B], 2 ).substr( 2 );
								}
								if ( ui32Len > 32 ) { heE.wsValue += _DEC_WS_2F26EA7A_____; }
							}
							if ( ui32Len || m_ui32Heap == MX_H_BLOB ) { m_vHeap.push_back( heE ); }
							sPos += ui32Hdr + ui32Len;
						}
						break;
					}
					default : {
						for ( uint32_t I = 1; size_t( I ) * 16 <= ui32Size && m_vHeap.size() < MAX_HEAP_ENTRIES; ++I ) {
							MX_HEAP_ENTRY heE;
							heE.ui32Offset = (I - 1) * 16;
							heE.ui32Size = 16;
							heE.wsValue = std::wstring( 1, L'[' ) + std::to_wstring( I ) + _DEC_WS_75A2112E___ + m_dnNet.GuidText( I );
							m_vHeap.push_back( heE );
						}
					}
				}
			}
		}
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vHeap.size(); ++I ) {
			const MX_HEAP_ENTRY & heE = m_vHeap[I];
			if ( m_wsHeapFilter.size() && Lower( heE.wsValue ).find( m_wsHeapFilter ) == std::wstring::npos ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { CSecureWString( D::Hex( heE.ui32Offset, 6 ) ), CPeFormat::Dec( heE.ui32Size ), CSecureWString( heE.wsValue ) };
			rRow.vSortKeys = { heE.ui32Offset, heE.ui32Size, 0 };
			vRows.push_back( rRow );
		}
		m_ptHeap->SetRows( vRows );
	}

	/**
	 * Fills the References tab.
	 **/
	void CPeDotNetPage::FillReferences() {
		if ( !m_ptAssemblyRefs || !m_ptImports ) { return; }
		std::vector<CPeTable::MX_ROW> vRefs;
		const std::wstring wsDot( 1, L'.' );
		for ( uint32_t R = 1; R <= m_dnNet.Rows( D::MX_T_ASSEMBLYREF ); ++R ) {
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = R;
			std::vector<uint8_t> vKey;
			m_dnNet.Blob( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 5 ), vKey );
			const std::wstring wsTok = D::TokenOfKey( vKey );
			const std::wstring wsCulture = m_dnNet.String( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 7 ) );
			const uint32_t ui32Flags = m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 4 );
			std::wstring wsFlags;
			if ( ui32Flags & 0x0001 ) { wsFlags = _DEC_WS_50798EFA_full_public_key; }
			if ( ui32Flags & 0x0100 ) { wsFlags += (wsFlags.size() ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + std::wstring( _DEC_WS_EECB514F_retargetable ); }
			if ( (ui32Flags & 0x0E00) == 0x0200 ) { wsFlags += (wsFlags.size() ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + std::wstring( _DEC_WS_5F1792FF_Windows_Runtime ); }
			rRow.vCells = { CSecureWString( m_dnNet.String( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 6 ) ) ),
				CSecureWString( std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 0 ) ) + wsDot + std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 1 ) ) + wsDot +
					std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 2 ) ) + wsDot + std::to_wstring( m_dnNet.Value( D::MX_T_ASSEMBLYREF, R, 3 ) ) ),
				wsCulture.size() ? CSecureWString( wsCulture ) : CSecureWString( _DEC_WS_A424E5F0_neutral ), wsTok.size() ? CSecureWString( wsTok ) : CSecureWString( _DEC_WS_25CBFC4F_null ),
				wsFlags.size() ? CSecureWString( wsFlags ) : CPeFormat::Dash() };
			vRefs.push_back( rRow );
		}
		m_ptAssemblyRefs->SetRows( vRefs );
		std::vector<CPeTable::MX_ROW> vImports;
		for ( uint32_t R = 1; R <= m_dnNet.Rows( D::MX_T_IMPLMAP ); ++R ) {
			const uint32_t ui32Flags = m_dnNet.Value( D::MX_T_IMPLMAP, R, 0 );
			const uint32_t ui32Member = D::CodedToken( D::MX_CI_MEMBERFORWARDED, m_dnNet.Value( D::MX_T_IMPLMAP, R, 1 ) );
			std::vector<std::wstring> vOpt;
			switch ( ui32Flags & 0x0700 ) {
				case 0x0100 : { vOpt.push_back( _DEC_WS_BA7A08CB_winapi ); break; }
				case 0x0200 : { vOpt.push_back( _DEC_WS_E83C8608_cdecl ); break; }
				case 0x0300 : { vOpt.push_back( _DEC_WS_51277BB0_stdcall ); break; }
				case 0x0400 : { vOpt.push_back( _DEC_WS_8922762E_thiscall ); break; }
				case 0x0500 : { vOpt.push_back( _DEC_WS_3249F846_fastcall ); break; }
				default : {}
			}
			switch ( ui32Flags & 0x0006 ) {
				case 0x0002 : { vOpt.push_back( _DEC_WS_D0EB5A99_ansi ); break; }
				case 0x0004 : { vOpt.push_back( _DEC_WS_D3B1B460_unicode ); break; }
				case 0x0006 : { vOpt.push_back( _DEC_WS_66BA25FA_auto ); break; }
				default : {}
			}
			if ( ui32Flags & 0x0040 ) { vOpt.push_back( _DEC_WS_DDFBE034_SetLastError ); }
			if ( ui32Flags & 0x0001 ) { vOpt.push_back( _DEC_WS_A631DD0F_ExactSpelling ); }
			std::wstring wsOpt;
			for ( size_t I = 0; I < vOpt.size(); ++I ) { wsOpt += (I ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + vOpt[I]; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = R;
			const std::wstring wsMethod = (ui32Member >> 24) == D::MX_T_METHODDEF && NodeRow( ui32Member ) < m_vMethodText.size() ? m_vMethodText[ui32Member & 0xFFFFFF] : m_dnNet.TokenText( ui32Member );
			rRow.vCells = { CSecureWString( m_dnNet.RowName( D::MX_T_MODULEREF, m_dnNet.Value( D::MX_T_IMPLMAP, R, 3 ) ) ), CSecureWString( m_dnNet.String( m_dnNet.Value( D::MX_T_IMPLMAP, R, 2 ) ) ),
				CSecureWString( wsMethod ), wsOpt.size() ? CSecureWString( wsOpt ) : CPeFormat::Dash() };
			vImports.push_back( rRow );
		}
		m_ptImports->SetRows( vImports );
	}

	/**
	 * Fills the Resources tab.
	 **/
	void CPeDotNetPage::FillResources() {
		if ( !m_ptResources ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_dnNet.Resources().size(); ++I ) {
			const D::MX_RESOURCE & rRes = m_dnNet.Resources()[I];
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			CSecureWString swsFormat = _DEC_WS_04B15281_Raw_data;
			if ( rRes.bResourcesFile ) { swsFormat = _DEC_WS_07E6A433__resources__ + CPeFormat::Dec( rRes.vEntries.size() ) + _DEC_WS_7A49F009__entries_; }
			else if ( !rRes.bEmbedded ) { swsFormat = CPeFormat::Dash(); }
			rRow.vCells = { CSecureWString( rRes.wsName ), (rRes.ui32Flags & 7) == 1 ? _DEC_WS_3C182B2B_Public : _DEC_WS_1DBBF84D_Private, rRes.bEmbedded ? _DEC_WS_531F51A2_Embedded : CSecureWString( rRes.wsLocation ),
				rRes.bEmbedded ? CPeFormat::Dec( rRes.ui32Size ) : CPeFormat::Dash(), swsFormat };
			rRow.vSortKeys = { 0, 0, 0, rRes.ui32Size, 0 };
			if ( rRes.bEmbedded && !rRes.bValid ) { rRow.vColors = { Colors().crBad }; }
			vRows.push_back( rRow );
		}
		m_bUpdating = true;
		m_ptResources->SetRows( vRows );
		m_bUpdating = false;
		FillResourceEntries();
	}

	/**
	 * Fills the entries of the selected resource.
	 **/
	void CPeDotNetPage::FillResourceEntries() {
		if ( !m_ptResourceEntries ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		if ( m_sResource < m_dnNet.Resources().size() ) {
			const D::MX_RESOURCE & rRes = m_dnNet.Resources()[m_sResource];
			for ( size_t I = 0; I < rRes.vEntries.size(); ++I ) {
				CPeTable::MX_ROW rRow;
				rRow.ui32Id = uint32_t( I );
				rRow.vCells = { CSecureWString( rRes.vEntries[I].wsName ), CSecureWString( rRes.vEntries[I].wsType ), CPeFormat::Dec( rRes.vEntries[I].ui32Size ) };
				rRow.vSortKeys = { 0, 0, rRes.vEntries[I].ui32Size };
				vRows.push_back( rRow );
			}
		}
		m_ptResourceEntries->SetRows( vRows );
	}

	/**
	 * Fills the Attributes tab.
	 **/
	void CPeDotNetPage::FillAttributes() {
		if ( !m_ptAttributes ) { return; }
		std::vector<CPeTable::MX_ROW> vRows;
		for ( size_t I = 0; I < m_vAttributes.size(); ++I ) {
			const D::MX_ATTRIBUTE & aAttr = m_vAttributes[I];
			const uint8_t ui8T = uint8_t( aAttr.ui32Parent >> 24 );
			std::wstring wsTarget = D::TableName( ui8T );
			const std::wstring wsName = m_dnNet.RowName( ui8T, aAttr.ui32Parent & 0xFFFFFF );
			if ( wsName.size() ) { wsTarget += _DEC_WS_5F1EEC4E___ + wsName; }
			if ( m_wsAttributeFilter.size() && Lower( wsTarget + std::wstring( 1, L' ' ) + aAttr.wsType + std::wstring( 1, L' ' ) + aAttr.wsArguments ).find( m_wsAttributeFilter ) == std::wstring::npos ) { continue; }
			CPeTable::MX_ROW rRow;
			rRow.ui32Id = uint32_t( I );
			rRow.vCells = { CSecureWString( wsTarget ), CSecureWString( aAttr.wsType ), CSecureWString( aAttr.wsArguments ) };
			if ( !aAttr.bDecoded ) { rRow.vColors = { CLR_INVALID, CLR_INVALID, Colors().crSubtle }; }
			vRows.push_back( rRow );
		}
		m_ptAttributes->SetRows( vRows );
	}

	/**
	 * Enables the buttons.
	 **/
	void CPeDotNetPage::UpdateButtons() {
		auto fEnable = [&]( CWidget * _pwControl, bool _bEnable ) {
			if ( _pwControl && _pwControl->Wnd() ) { ::EnableWindow( _pwControl->Wnd(), _bEnable ? TRUE : FALSE ); }
		};
		fEnable( m_pwHeaderInHex, m_dnNet.Present() );
		fEnable( m_pwExport, m_dnNet.Present() );
		fEnable( m_pwBodyButtons[0], m_mbBody.bValid );
		fEnable( m_pwBodyButtons[1], m_mbBody.bValid );
		fEnable( m_pwRowInHex, m_ptRows && m_ptRows->SelectedId() && m_ptRows->SelectedId() <= m_dnNet.Rows( m_ui8Table ) && m_ui8Table < D::MX_T_KNOWN );
		const bool bRes = m_sResource < m_dnNet.Resources().size() && m_dnNet.Resources()[m_sResource].bEmbedded && m_dnNet.Resources()[m_sResource].bValid;
		fEnable( m_pwResourceButtons[0], bRes );
		fEnable( m_pwResourceButtons[1], bRes );
	}

	/**
	 * Gets the IL of the selected method as text.
	 *
	 * \return Returns the listing.
	 **/
	CSecureWString CPeDotNetPage::IlText() const {
		if ( NodeKind( m_ui32Node ) != MX_N_METHOD ) { return CSecureWString(); }
		return CSecureWString( MethodIlText( NodeRow( m_ui32Node ) ) );
	}

	/**
	 * Gets the IL of a method as text.
	 *
	 * \param _ui32Method The MethodDef row.
	 * \return Returns the listing, or an explanation.
	 **/
	std::wstring CPeDotNetPage::MethodIlText( uint32_t _ui32Method ) const {
		std::wstring wsRet;
		const std::wstring wsIndent( 4, L' ' );
		AppendLine( wsRet, _DEC_WS_B0328754__method_ + D::MethodAttributes( uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, _ui32Method, 2 ) ), uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, _ui32Method, 1 ) ) ) +
			std::wstring( 1, L' ' ) + (_ui32Method < m_vMethodText.size() ? m_vMethodText[_ui32Method] : std::wstring()) );
		AppendLine( wsRet, std::wstring( 1, L'{' ) );
		D::MX_METHOD_BODY mbBody;
		if ( !m_dnNet.ReadMethodBody( _ui32Method, mbBody ) ) {
			AppendLine( wsRet, wsIndent + _DEC_WS_E522C06A____ + mbBody.wsError );
			AppendLine( wsRet, std::wstring( 1, L'}' ) );
			return wsRet;
		}
		D::MX_CONTEXT cCtx;
		cCtx.ui32Method = _ui32Method;
		cCtx.ui32Type = m_dnNet.MethodOwner( _ui32Method );
		AppendLine( wsRet, wsIndent + _DEC_WS_BAFCA5EF____Token_ + D::Hex( (uint32_t( D::MX_T_METHODDEF ) << 24) | _ui32Method, 8 ) + _DEC_WS_DB54804D___RVA_ + D::Hex( m_dnNet.Value( D::MX_T_METHODDEF, _ui32Method, 0 ), 8 ) +
			_DEC_WS_BF7130F4___file_offset_ + D::Hex( mbBody.ui64FileOffset, 8 ) + _DEC_WS_512596C8___code_size_ + std::to_wstring( mbBody.ui32CodeSize ) );
		AppendLine( wsRet, wsIndent + _DEC_WS_297C4D54__maxstack_ + std::to_wstring( mbBody.ui16MaxStack ) );
		const std::vector<std::wstring> vLocals = m_dnNet.Locals( mbBody, cCtx );
		if ( vLocals.size() ) {
			std::wstring wsL = wsIndent + _DEC_WS_1FD39151__locals_ + (mbBody.bInitLocals ? std::wstring( _DEC_WS_BEC20E84_init_ ) : std::wstring()) + std::wstring( 1, L'(' );
			for ( size_t I = 0; I < vLocals.size(); ++I ) {
				if ( I ) { wsL += _DEC_WS_43865999___; }
				wsL += std::wstring( 1, L'[' ) + std::to_wstring( I ) + _DEC_WS_75A2112E___ + vLocals[I];
			}
			AppendLine( wsRet, wsL + std::wstring( 1, L')' ) );
		}
		for ( const auto & aC : mbBody.vClauses ) {
			std::wstring wsC = wsIndent + _DEC_WS_73671B37_____try_ + Label( aC.ui32TryOffset ) + _DEC_WS_0B85E70E__to_ + Label( aC.ui32TryOffset + aC.ui32TryLength ) + std::wstring( 1, L' ' ) + ClauseKind( aC.ui32Flags );
			if ( (aC.ui32Flags & 7) == 0 ) { wsC += std::wstring( 1, L' ' ) + m_dnNet.TokenText( aC.ui32Extra ); }
			else if ( (aC.ui32Flags & 7) == 1 ) { wsC += std::wstring( 1, L' ' ) + Label( aC.ui32Extra ); }
			wsC += _DEC_WS_0DF0AF39__handler_ + Label( aC.ui32HandlerOffset ) + _DEC_WS_0B85E70E__to_ + Label( aC.ui32HandlerOffset + aC.ui32HandlerLength );
			AppendLine( wsRet, wsC );
		}
		for ( const auto & aI : m_dnNet.Disassemble( mbBody, cCtx ) ) {
			const std::wstring wsName = D::OpcodeName( aI.ui16Opcode );
			std::wstring wsLine = wsIndent + Label( aI.ui32Offset ) + _DEC_WS_5F1EEC4E___ + (wsName.size() ? wsName : std::wstring( _DEC_WS_C7F186C7__invalid_ ));
			if ( aI.wsOperand.size() ) {
				while ( wsLine.size() < 32 ) { wsLine.push_back( L' ' ); }
				wsLine += std::wstring( 1, L' ' ) + aI.wsOperand;
			}
			AppendLine( wsRet, wsLine );
		}
		AppendLine( wsRet, std::wstring( 1, L'}' ) );
		return wsRet;
	}

	/**
	 * Builds an export.
	 *
	 * \param _ui32Format The format (MX_EXPORT).
	 * \return Returns the text.
	 **/
	CSecureWString CPeDotNetPage::ExportText( uint32_t _ui32Format ) const {
		std::wstring wsRet;
		if ( !m_dnNet.Present() ) {
			AppendLine( wsRet, _DEC_WS_A9F06394__NET_Inspector );
			AppendLine( wsRet, _DEC_WS_FAA34062_This_file_has_no_CLI_header__it_is_not_a__NET_assembly_ );
			return CSecureWString( wsRet );
		}
		switch ( _ui32Format ) {
			case MX_E_TYPES : {
				for ( const auto & aSpace : m_vNamespaces ) {
					AppendLine( wsRet, _DEC_WS_6B57DAEF_namespace_ + (aSpace.wsName.size() ? aSpace.wsName : std::wstring( _DEC_WS_3634D904__global_ )) );
					std::function<void ( uint32_t, size_t )> fType;
					fType = [&]( uint32_t _ui32Type, size_t _sDepth ) {
						if ( _sDepth > 16 ) { return; }
						const std::wstring wsInd( _sDepth * 4, L' ' );
						const uint32_t ui32Base = D::CodedToken( D::MX_CI_TYPEDEFORREF, m_dnNet.Value( D::MX_T_TYPEDEF, _ui32Type, 3 ) );
						AppendLine( wsRet, wsInd + D::TypeAttributes( m_dnNet.Value( D::MX_T_TYPEDEF, _ui32Type, 0 ) ) + std::wstring( 1, L' ' ) + m_dnNet.TypeKind( _ui32Type ) + std::wstring( 1, L' ' ) +
							m_dnNet.TypeDefName( _ui32Type, false ) + ((ui32Base & 0xFFFFFF) ? _DEC_WS_D9CB6143____ + m_dnNet.TypeName( ui32Base ) : std::wstring()) );
						const std::wstring wsMem( (_sDepth + 1) * 4, L' ' );
						for ( uint32_t ui32F : m_dnNet.Members( D::MX_T_FIELD, _ui32Type ) ) {
							AppendLine( wsRet, wsMem + D::FieldAttributes( uint16_t( m_dnNet.Value( D::MX_T_FIELD, ui32F, 0 ) ) ) + std::wstring( 1, L' ' ) + m_vFieldText[ui32F] );
						}
						for ( uint32_t ui32P : m_dnNet.Members( D::MX_T_PROPERTY, _ui32Type ) ) { AppendLine( wsRet, wsMem + _DEC_WS_888CC28A_property_ + NodeText( Node( MX_N_PROPERTY, ui32P ) ) ); }
						for ( uint32_t ui32E : m_dnNet.Members( D::MX_T_EVENT, _ui32Type ) ) { AppendLine( wsRet, wsMem + _DEC_WS_A1E55704_event_ + NodeText( Node( MX_N_EVENT, ui32E ) ) ); }
						for ( uint32_t ui32M : m_dnNet.Members( D::MX_T_METHODDEF, _ui32Type ) ) {
							AppendLine( wsRet, wsMem + D::MethodAttributes( uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, ui32M, 2 ) ), uint16_t( m_dnNet.Value( D::MX_T_METHODDEF, ui32M, 1 ) ) ) +
								std::wstring( 1, L' ' ) + m_vMethodText[ui32M] );
						}
						if ( _ui32Type < m_vNested.size() ) {
							for ( uint32_t ui32N : m_vNested[_ui32Type] ) { fType( ui32N, _sDepth + 1 ); }
						}
					};
					for ( uint32_t ui32T : aSpace.vTypes ) { fType( ui32T, 1 ); }
					AppendLine( wsRet, std::wstring() );
				}
				break;
			}
			case MX_E_IL : {
				AppendLine( wsRet, _DEC_WS_E522C06A____ + m_dnNet.AssemblyName() );
				AppendLine( wsRet, std::wstring() );
				for ( uint32_t T = 1; T <= m_dnNet.Rows( D::MX_T_TYPEDEF ); ++T ) {
					const std::vector<uint32_t> vMethods = m_dnNet.Members( D::MX_T_METHODDEF, T );
					if ( vMethods.empty() ) { continue; }
					AppendLine( wsRet, _DEC_WS_3A1D3695__class_ + D::TypeAttributes( m_dnNet.Value( D::MX_T_TYPEDEF, T, 0 ) ) + std::wstring( 1, L' ' ) + m_dnNet.TypeDefName( T, true ) );
					AppendLine( wsRet, std::wstring( 1, L'{' ) );
					for ( uint32_t ui32M : vMethods ) {
						wsRet += MethodIlText( ui32M );
						AppendLine( wsRet, std::wstring() );
					}
					AppendLine( wsRet, std::wstring( 1, L'}' ) );
					AppendLine( wsRet, std::wstring() );
				}
				break;
			}
			default : {
				AppendLine( wsRet, _DEC_WS_A9F06394__NET_Inspector );
				AppendLine( wsRet, m_dnNet.AssemblyName() );
				AppendLine( wsRet, std::wstring() );
				if ( m_ppgOverview ) { wsRet += m_ppgOverview->ToText(); }
				auto fTable = [&]( const CSecureWString &_swsTitle, const CPeTable * _ptTable ) {
					if ( !_ptTable || !_ptTable->RowCount() ) { return; }
					AppendLine( wsRet, std::wstring() );
					AppendLine( wsRet, _swsTitle );
					wsRet += _ptTable->ToText();
				};
				fTable( _DEC_WS_C0424366_Streams, m_ptStreams );
				fTable( _DEC_WS_131B47C5_Assembly_references, m_ptAssemblyRefs );
				fTable( _DEC_WS_C8728DDF_P_Invoke_imports, m_ptImports );
				fTable( _DEC_WS_CB2FE65C_Manifest_resources, m_ptResources );
				fTable( _DEC_WS_2D6521D7_Findings, m_ptFindings );
			}
		}
		return CSecureWString( wsRet );
	}

	/**
	 * Asks for a file and exports.
	 **/
	void CPeDotNetPage::Export() {
		if ( !m_dnNet.Present() ) { return; }
		std::wstring wsName = m_ppoPeObject ? m_ppoPeObject->GetPath() : std::wstring();
		const size_t sSlash = wsName.find_last_of( std::wstring( { L'\\', L'/' } ) );
		if ( sSlash != std::wstring::npos ) { wsName = wsName.substr( sSlash + 1 ); }
		bool bFailed = false;
		const std::wstring wsPath = SaveFile( Wnd(), { { _DEC_WS_6AC965DF_Summary_report____txt_, _DEC_WS_EEC89EE2___txt }, { _DEC_WS_5D24EA72_Types_and_members____txt_, _DEC_WS_EEC89EE2___txt }, { _DEC_WS_7925CBAC_IL_disassembly____il_, _DEC_WS_2C230631___il } },
			{ _DEC_WS_82DF8146__txt, _DEC_WS_82DF8146__txt, _DEC_WS_3DA94F65__il }, wsName + _DEC_WS_DC028E73___NET, [&]( uint32_t _ui32Format ) { return Utf8( ExportText( _ui32Format ), true ); }, bFailed );
		if ( wsPath.empty() ) { return; }
		if ( bFailed ) { SetMessage( _DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ), true ); }
		else { SetMessage( _DEC_WS_0A7F6B77_Exported_to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Asks for a file and saves the selected resource.
	 **/
	void CPeDotNetPage::SaveResource() {
		if ( m_sResource >= m_dnNet.Resources().size() ) { return; }
		std::vector<uint8_t> vData;
		if ( !m_dnNet.ResourceData( m_sResource, vData ) ) {
			SetMessage( _DEC_WS_E0FE3F6C_The_resource_could_not_be_read_, true );
			return;
		}
		bool bFailed = false;
		const std::wstring wsPath = SaveFile( Wnd(), { { _DEC_WS_C2547134_All_files______, _DEC_WS_1A27DADE____ } }, { CSecureWString() }, m_dnNet.Resources()[m_sResource].wsName,
			[&]( uint32_t ) { return vData; }, bFailed );
		if ( wsPath.empty() ) { return; }
		if ( bFailed ) { SetMessage( _DEC_WS_D160A2C6_The_file_could_not_be_written__ + CSecureWString( wsPath ), true ); }
		else { SetMessage( _DEC_WS_A53DFDE7_Saved_ + Bytes( vData.size() ) + _DEC_WS_0B85E70E__to_ + CSecureWString( wsPath ) + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Shows a table's context menu.
	 *
	 * \param _ptTable The table.
	 * \param _iX The screen X (-1 for the keyboard).
	 * \param _iY The screen Y (-1 for the keyboard).
	 * \return Returns true if the menu was handled.
	 **/
	bool CPeDotNetPage::TableMenu( CPeTable * _ptTable, INT _iX, INT _iY ) {
		if ( !_ptTable ) { return false; }
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return true; }
		const bool bRow = _ptTable->SelectedIds().size() != 0;
		auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, bool _bEnabled ) { ::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? 0 : MF_GRAYED), _uiId, _swsText.c_str() ); };
		auto fSep = [&]() { ::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL ); };
		const uint32_t ui32Sel = _ptTable->SelectedId();
		if ( _ptTable == m_ptTree ) {
			const bool bMethod = NodeKind( m_ui32Node ) == MX_N_METHOD;
			fItem( 10, _DEC_WS_56054F7E_Copy__Name, bRow );
			fItem( 11, _DEC_WS_01E17E04_Copy__Token, bRow && NodeKind( m_ui32Node ) >= MX_N_TYPE );
			fItem( 12, _DEC_WS_820DC58F_Copy__IL, bMethod && m_mbBody.bValid );
			fItem( 13, _DEC_WS_494E3C42_Body_in__Hex, bMethod && m_mbBody.bValid );
			fSep();
			fItem( 14, _DEC_WS_B5BD7126__Expand_All, true );
			fItem( 15, _DEC_WS_3AF48702_C_ollapse_All, true );
			fSep();
		}
		else if ( _ptTable == m_ptIl ) {
			fItem( 20, _DEC_WS_077CDDDF__Go_to_Target_or_Definition, bRow );
			fItem( 12, _DEC_WS_820DC58F_Copy__IL, m_mbBody.bValid );
			fSep();
		}
		else if ( _ptTable == m_ptRows ) {
			fItem( 30, _DEC_WS_569844D0_Row_in__Hex, bRow && m_ui8Table < D::MX_T_KNOWN );
			fItem( 31, _DEC_WS_AB6A0433_Show_in__Tree, bRow && NodeOfToken( (uint32_t( m_ui8Table ) << 24) | ui32Sel ) != 0 );
			fSep();
		}
		else if ( _ptTable == m_ptHeap || _ptTable == m_ptStreams ) {
			fItem( 40, _DEC_WS_C37C02DF_Open_in_Deus__Hex_Machina, bRow );
			fSep();
		}
		else if ( _ptTable == m_ptResources ) {
			fItem( 50, _DEC_WS_60C7AD7F__Save_Resource + Ellipsis(), bRow );
			fItem( 51, _DEC_WS_F216C2B9_Resource_in__Hex, bRow );
			fSep();
		}
		else if ( _ptTable == m_ptAttributes || _ptTable == m_ptImports ) {
			fItem( 60, _DEC_WS_1B0F970C_Show__Target_in_Tree, bRow );
			fSep();
		}
		fItem( 1, _DEC_WS_C282575D__Copy_Selected_Rows, bRow );
		fItem( 2, _DEC_WS_CE4CC0BD_Copy__Whole_Table, _ptTable->RowCount() != 0 );
		if ( _iX == -1 && _iY == -1 ) {
			RECT rTable = {};
			::GetWindowRect( _ptTable->Wnd(), &rTable );
			_iX = rTable.left + Scale( 24 );
			_iY = rTable.top + Scale( 40 );
		}
		const int iCmd = int( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, _iX, _iY, 0, Wnd(), NULL ) );
		::DestroyMenu( hMenu );
		switch ( iCmd ) {
			case 1 : { Copy( _ptTable->SelectedText(), _DEC_WS_38AA8EA7_selected_rows ); break; }
			case 2 : { Copy( _ptTable->ToText(), _DEC_WS_F6298F46_table ); break; }
			case 10 : { Copy( CSecureWString( NodeKind( m_ui32Node ) == MX_N_TYPE ? m_dnNet.TypeDefName( NodeRow( m_ui32Node ), true ) : NodeText( m_ui32Node ) ), _DEC_WS_5E237E06_name ); break; }
			case 11 : {
				static const uint8_t s_ui8Tables[7] = { 0, 0, D::MX_T_TYPEDEF, D::MX_T_FIELD, D::MX_T_METHODDEF, D::MX_T_PROPERTY, D::MX_T_EVENT };
				const uint32_t ui32Kind = NodeKind( m_ui32Node );
				if ( ui32Kind >= MX_N_TYPE && ui32Kind <= MX_N_EVENT ) { Copy( Token( (uint32_t( s_ui8Tables[ui32Kind] ) << 24) | NodeRow( m_ui32Node ) ), _DEC_WS_5F37A13B_token ); }
				break;
			}
			case 12 : { Copy( IlText(), _DEC_WS_1F08EB08_IL ); break; }
			case 13 : { if ( m_mbBody.bValid ) { RangeInHex( m_mbBody.ui64FileOffset, m_mbBody.ui32TotalSize ); } break; }
			case 14 : {
				for ( size_t N = 0; N < m_vNamespaces.size(); ++N ) { m_sExpanded.insert( Node( MX_N_NAMESPACE, uint32_t( N ) ) ); }
				for ( uint32_t T = 1; T <= m_dnNet.Rows( D::MX_T_TYPEDEF ); ++T ) { m_sExpanded.insert( Node( MX_N_TYPE, T ) ); }
				FillTree();
				Layout();
				break;
			}
			case 15 : {
				m_sExpanded.clear();
				FillTree();
				Layout();
				break;
			}
			case 20 : { FollowInstruction( ui32Sel ); break; }
			case 30 : { Command( BN_CLICKED, MX_CI_ROW_IN_HEX, nullptr ); break; }
			case 31 : { SelectToken( (uint32_t( m_ui8Table ) << 24) | ui32Sel ); break; }
			case 40 : {
				if ( _ptTable == m_ptStreams ) {
					if ( ui32Sel < m_dnNet.Streams().size() ) { RangeInHex( m_dnNet.Streams()[ui32Sel].ui64FileOffset, m_dnNet.Streams()[ui32Sel].ui32Size ); }
				}
				else if ( ui32Sel < m_vHeap.size() ) {
					const std::wstring wsStream = m_ui32Heap == MX_H_STRINGS ? std::wstring( _DEC_WS_F49036CB__Strings ) : (m_ui32Heap == MX_H_US ? std::wstring( _DEC_WS_F0E488F4__US ) : (m_ui32Heap == MX_H_BLOB ? std::wstring( _DEC_WS_714A7727__Blob ) : std::wstring( _DEC_WS_7CFD5FD3__GUID )));
					for ( const auto & aS : m_dnNet.Streams() ) {
						if ( aS.wsName == wsStream ) {
							RangeInHex( aS.ui64FileOffset + m_vHeap[ui32Sel].ui32Offset, std::max<uint32_t>( m_vHeap[ui32Sel].ui32Size, 1 ) );
							break;
						}
					}
				}
				break;
			}
			case 50 : { m_sResource = ui32Sel; SaveResource(); break; }
			case 51 : { m_sResource = ui32Sel; Command( BN_CLICKED, MX_CI_RESOURCE_IN_HEX, nullptr ); break; }
			case 60 : {
				if ( _ptTable == m_ptAttributes && ui32Sel < m_vAttributes.size() ) { SelectToken( m_vAttributes[ui32Sel].ui32Parent ); }
				else if ( _ptTable == m_ptImports ) { SelectToken( D::CodedToken( D::MX_CI_MEMBERFORWARDED, m_dnNet.Value( D::MX_T_IMPLMAP, ui32Sel, 1 ) ) ); }
				break;
			}
			default : {}
		}
		return true;
	}

	/**
	 * Selects a range in Deus Hex Machina.
	 *
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The size.
	 **/
	void CPeDotNetPage::RangeInHex( uint64_t _ui64Offset, uint64_t _ui64Size ) {
		if ( m_fOnAction ) { m_fOnAction( MX_A_RANGE_IN_HEX, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) ); }
	}

	/**
	 * Copies text to the clipboard and reports it.
	 *
	 * \param _swsText The text.
	 * \param _swsWhat What was copied.
	 **/
	void CPeDotNetPage::Copy( const CSecureWString &_swsText, const CSecureWString &_swsWhat ) {
		if ( _swsText.size() && CopyText( Wnd(), _swsText ) ) { SetMessage( _DEC_WS_3191FAC9_Copied_the_ + _swsWhat + _DEC_WS_0ED4E242__, false ); }
	}

	/**
	 * Sets the message shown on the current tab.
	 *
	 * \param _swsText The message.
	 * \param _bError True for an error.
	 **/
	void CPeDotNetPage::SetMessage( const CSecureWString &_swsText, bool _bError ) {
		m_swsMessage = _swsText;
		m_bMessageError = _bError;
		Layout();
	}

	/**
	 * Gets the width of the content.
	 *
	 * \return Returns the width in pixels.
	 **/
	int CPeDotNetPage::ContentWidth() const {
		const LSW_RECT rClient = ClientRect();
		return std::clamp( int( rClient.Width() ) - Scale( 24 ) * 2, Scale( 200 ), Scale( 2400 ) );
	}

	/**
	 * Measures and optionally draws the summary under the title.
	 *
	 * \param _hDc The device context.
	 * \param _bDraw True to draw.
	 * \return Returns the bottom of the summary in content coordinates.
	 **/
	int CPeDotNetPage::SummaryBottom( HDC _hDc, bool _bDraw ) const {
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
		if ( m_dnNet.Present() ) {
			const uint32_t ui32Flags = m_dnNet.Header().ui32Flags;
			CSecureWString swsKind = (ui32Flags & D::MX_CF_ILONLY) ? _DEC_WS_3439E68B_IL_only : _DEC_WS_3A1FC001_Mixed_mode;
			if ( m_dnNet.ReadyToRun() ) { swsKind = _DEC_WS_3EA6DB5E_ReadyToRun; }
			CSecureWString swsSn = _DEC_WS_A8FDCE86_Not_signed;
			COLORREF crSn = cColors.crSubtle;
			if ( m_dnNet.Header().dStrongName.ui32Size ) {
				swsSn = m_dnNet.StrongNameEmpty() ? _DEC_WS_5BFCAA04_Delay_signed : _DEC_WS_1917DDF5_Signed;
				crSn = m_dnNet.StrongNameEmpty() ? cColors.crWarning : cColors.crGood;
			}
			const std::wstring wsAsm = m_dnNet.Rows( D::MX_T_ASSEMBLY ) ? m_dnNet.String( m_dnNet.Value( D::MX_T_ASSEMBLY, 1, 7 ) ) : (m_dnNet.Rows( D::MX_T_MODULE ) ? m_dnNet.String( m_dnNet.Value( D::MX_T_MODULE, 1, 1 ) ) : std::wstring());
			vParts = {
				{ m_dnNet.Rows( D::MX_T_ASSEMBLY ) ? _DEC_WS_013764FB_Assembly_ : _DEC_WS_EE0A837F_Module_, wsAsm.size() ? CSecureWString( wsAsm ) : CPeFormat::Dash(), cColors.crText },
				{ _DEC_WS_2A7A5AD1_Runtime_, m_dnNet.RuntimeVersion().size() ? CSecureWString( m_dnNet.RuntimeVersion() ) : CPeFormat::Dash(), cColors.crText },
				{ _DEC_WS_3FA5EB41_Framework_, m_wsFramework.size() ? CSecureWString( m_wsFramework ) : CPeFormat::Dash(), cColors.crText },
				{ _DEC_WS_2B6C177D_Code_, swsKind, cColors.crText },
				{ _DEC_WS_3522332C_Types_, CPeFormat::Dec( m_dnNet.Rows( D::MX_T_TYPEDEF ) ), cColors.crText },
				{ _DEC_WS_D9406F62_Methods_, CPeFormat::Dec( m_dnNet.Rows( D::MX_T_METHODDEF ) ), cColors.crText },
				{ _DEC_WS_B860F68F_Strong_name_, swsSn, crSn },
			};
		}
		else { vParts = { { _DEC_WS_4E8397E9_CLI_header_, _DEC_WS_FBBC5D1E_Not_present, cColors.crSubtle } }; }
		int iX = iMargin;
		for ( auto & aPart : vParts ) {
			const int iLabW = TextWidth( _hDc, aPart.swsLabel.c_str(), MX_F_SMALL );
			const int iValW = std::min( TextWidth( _hDc, aPart.swsValue.c_str(), MX_F_BOLD ), iWidth / 2 );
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
	int CPeDotNetPage::ButtonWidth( const CWidget * _pwButton ) const {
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
	std::wstring CPeDotNetPage::ControlText( const CWidget * _pwControl ) {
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
	 * Positions the children and updates the scrollable height.
	 **/
	void CPeDotNetPage::Layout() {
		if ( !m_ptsTabs || !m_ptAttributes ) { return; }
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iPad = Scale( 12 );
		const int iBoldH = FontHeight( MX_F_BOLD );
		m_vLabels.clear();
		HDC hDc = ::GetDC( Wnd() );
		const int iSummaryBottom = hDc ? SummaryBottom( hDc, false ) : Scale( 80 );
		m_iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 10 ) );
		HDWP hDwp = ::BeginDeferWindowPos( 40 );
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
		auto fNote = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText, COLORREF _crColor, MX_FONTS _fFont ) {
			if ( _swsText.empty() ) { return; }
			int iH = FontHeight( _fFont );
			if ( hDc ) {
				LSW_SELECTOBJECT soFont( hDc, Font( _fFont ) );
				RECT rCalc = { 0, 0, std::max( _iW, 1 ), 10 };
				::DrawTextW( hDc, _swsText.c_str(), int( _swsText.size() ), &rCalc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT );
				iH = std::max( int( rCalc.bottom - rCalc.top ), FontHeight( _fFont ) );
			}
			fLabel( _iX, _iY, _iW, iH, _swsText, _fFont, _crColor, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX );
			_iY += iH + Scale( 6 );
		};
		auto fHeading = [&]( int _iX, int &_iY, int _iW, const CSecureWString &_swsText ) {
			fLabel( _iX, _iY, _iW, iBoldH + Scale( 2 ), _swsText, MX_F_BOLD, cColors.crText, 0 );
			_iY += iBoldH + Scale( 8 );
		};
		auto fRowH = [&]( const CPeTable * _ptTable, size_t _sMin, size_t _sMax ) { return CPeTable::HeightForRows( std::clamp<size_t>( _ptTable ? _ptTable->RowCount() : 0, _sMin, _sMax ) ); };

		const bool bPresent = m_dnNet.Present();
		{
			const int iTitleH = FontHeight( MX_F_TITLE );
			const int iTop = Scale( 20 ) + (iTitleH - iButtonH) / 2;
			const int iExportW = ButtonWidth( m_pwExport );
			const int iHexW = ButtonWidth( m_pwHeaderInHex );
			fPlace( m_pwExport, iMargin + iWidth - iExportW, iTop, iExportW, iButtonH );
			fPlace( m_pwHeaderInHex, iMargin + iWidth - iExportW - Scale( 8 ) - iHexW, iTop, iHexW, iButtonH );
		}
		int iY = iSummaryBottom + Scale( 14 );
		const size_t sTab = bPresent ? m_ptsTabs->Selected() : SIZE_MAX;
		const bool bMethodBody = NodeKind( m_ui32Node ) == MX_N_METHOD;
		struct MX_TAB_CONTROLS {
			size_t														sTab;
			std::vector<CWidget *>										vControls;
		};
		const MX_TAB_CONTROLS tcTabs[] = {
			{ MX_T_OVERVIEW, { m_ppgOverview, m_ptStreams, m_ptFindings } },
			{ MX_T_TYPES, { m_pwTypeFilter, m_ptTree, m_ppgMember } },
			{ MX_T_TABLES, { m_ptTableList, m_ptRows, m_pwRowInHex } },
			{ MX_T_HEAPS, { m_pwHeap, m_pwHeapFilter, m_ptHeap } },
			{ MX_T_REFERENCES, { m_ptAssemblyRefs, m_ptImports } },
			{ MX_T_RESOURCES, { m_ptResources, m_ptResourceEntries, m_pwResourceButtons[0], m_pwResourceButtons[1] } },
			{ MX_T_ATTRIBUTES, { m_pwAttributeFilter, m_ptAttributes } },
		};
		fShow( m_ptsTabs, bPresent );
		for ( auto & aTab : tcTabs ) {
			for ( auto aControl : aTab.vControls ) { fShow( aControl, aTab.sTab == sTab ); }
		}
		const bool bShowBody = sTab == MX_T_TYPES && bMethodBody;
		fShow( m_ppgBody, bShowBody );
		fShow( m_ptIl, bShowBody && m_mbBody.bValid );
		fShow( m_ptEh, bShowBody && m_mbBody.bValid && m_mbBody.vClauses.size() );
		fShow( m_pwBodyButtons[0], bShowBody && m_mbBody.bValid );
		fShow( m_pwBodyButtons[1], bShowBody && m_mbBody.bValid );

		if ( !bPresent ) {
			m_rTabCard = LSW_RECT();
			const int iLeft = iMargin + iPad, iInner = iWidth - iPad * 2;
			int iNext = iY + iPad;
			fLabel( iLeft, iNext, iInner, iBoldH + Scale( 4 ), _DEC_WS_856522EB_This_file_is_not_a__NET_assembly, MX_F_BOLD, cColors.crText, 0 );
			iNext += iBoldH + Scale( 10 );
			fNote( iLeft, iNext, iInner, _DEC_WS_774C4DE9_The_CLI_header_data_directory__entry_14__COM_descriptor__is_empty__so_the_file_contains_no_managed_code_or_metadata___Managed_assemblies_built_by_C___Visual_Basic__F___or_C___CLI_always_have_one_, cColors.crText, MX_F_NORMAL );
			m_rMessageCard = LSW_RECT( iMargin, iY, iMargin + iWidth, iNext + iPad );
			iY = m_rMessageCard.bottom + iMargin;
		}
		else {
			m_rMessageCard = LSW_RECT();
			const int iLeft = iMargin + iPad, iRight = iMargin + iWidth - iPad;
			const int iInner = iRight - iLeft;
			fPlace( m_ptsTabs, iLeft, iY + iPad, iInner, CPeTabStrip::PreferredHeight() );
			int iTop = iY + iPad + CPeTabStrip::PreferredHeight() + Scale( 12 );
			int iBottom = iTop;
			const bool bTwo = iInner >= Scale( 900 );
			const int iColGap = Scale( 20 );
			switch ( sTab ) {
				case MX_T_OVERVIEW : {
					int iNext = iTop;
					const int iGridH = std::max( m_ppgOverview->PreferredHeight( iInner ), Scale( 24 ) );
					fPlace( m_ppgOverview, iLeft, iNext, iInner, iGridH );
					iNext += iGridH + Scale( 14 );
					fHeading( iLeft, iNext, iInner, _DEC_WS_FFC15243_Metadata_streams );
					const int iStreamH = fRowH( m_ptStreams, 2, 10 );
					fPlace( m_ptStreams, iLeft, iNext, iInner, iStreamH );
					iNext += iStreamH + Scale( 14 );
					fHeading( iLeft, iNext, iInner, _DEC_WS_2D6521D7_Findings );
					const int iFindH = fRowH( m_ptFindings, 2, 12 );
					fPlace( m_ptFindings, iLeft, iNext, iInner, iFindH );
					iBottom = iNext + iFindH;
					break;
				}
				case MX_T_TYPES : {
					const int iLeftW = bTwo ? (iInner - iColGap) * 9 / 20 : iInner;
					fPlace( m_pwTypeFilter, iLeft, iTop, std::min( iLeftW, Scale( 420 ) ), m_iCtrlH );
					int iNext = iTop + m_iCtrlH + Scale( 10 );
					const int iTreeH = CPeTable::HeightForRows( 26 );
					fPlace( m_ptTree, iLeft, iNext, iLeftW, iTreeH );
					const int iRX = bTwo ? iLeft + iLeftW + iColGap : iLeft;
					const int iRW = bTwo ? iInner - iLeftW - iColGap : iInner;
					int iR = bTwo ? iTop : iNext + iTreeH + Scale( 14 );
					const int iGridH = std::max( m_ppgMember->PreferredHeight( iRW ), Scale( 24 ) );
					fPlace( m_ppgMember, iRX, iR, iRW, iGridH );
					iR += iGridH + Scale( 12 );
					if ( bShowBody ) {
						const int iBodyH = std::max( m_ppgBody->PreferredHeight( iRW ), Scale( 24 ) );
						fPlace( m_ppgBody, iRX, iR, iRW, iBodyH );
						iR += iBodyH + Scale( 12 );
						if ( m_mbBody.bValid ) {
							int iBX = iRX;
							for ( auto aButton : m_pwBodyButtons ) {
								const int iW = ButtonWidth( aButton );
								fPlace( aButton, iBX, iR, iW, iButtonH );
								iBX += iW + Scale( 8 );
							}
							iR += iButtonH + Scale( 10 );
							const int iIlH = fRowH( m_ptIl, 6, 30 );
							fPlace( m_ptIl, iRX, iR, iRW, iIlH );
							iR += iIlH + Scale( 10 );
							if ( m_mbBody.vClauses.size() ) {
								fHeading( iRX, iR, iRW, _DEC_WS_1F0FF354_Exception_handling );
								const int iEhH = fRowH( m_ptEh, 1, 8 );
								fPlace( m_ptEh, iRX, iR, iRW, iEhH );
								iR += iEhH + Scale( 10 );
							}
						}
					}
					iBottom = std::max( iNext + iTreeH, iR );
					break;
				}
				case MX_T_TABLES : {
					const int iListW = bTwo ? Scale( 300 ) : iInner;
					const int iListH = fRowH( m_ptTableList, 6, 28 );
					fPlace( m_ptTableList, iLeft, iTop, iListW, iListH );
					const int iRX = bTwo ? iLeft + iListW + iColGap : iLeft;
					const int iRW = bTwo ? iInner - iListW - iColGap : iInner;
					int iR = bTwo ? iTop : iTop + iListH + Scale( 14 );
					const D::MX_TABLE & tT = m_dnNet.Table( m_ui8Table );
					const CSecureWString swsHead = CSecureWString( D::TableName( m_ui8Table ) ) + CPeFormat::Dot() + CPeFormat::Dec( tT.ui32Rows ) + _DEC_WS_2C2CF3A4__rows + CPeFormat::Dot() +
						CPeFormat::Dec( tT.ui32RowSize ) + _DEC_WS_6EFEDBF6__bytes_per_row + (tT.ui32Rows ? CPeFormat::Dot() + _DEC_WS_41F02D5C_file_offset_ + Hex8( tT.ui64FileOffset ) : CSecureWString()) +
						(tT.bSorted ? CPeFormat::Dot() + _DEC_WS_E78DAC68_sorted : CSecureWString());
					const int iHexW = ButtonWidth( m_pwRowInHex );
					fLabel( iRX, iR, iRW - iHexW - Scale( 10 ), iButtonH, swsHead, MX_F_BOLD, cColors.crText, 0 );
					fPlace( m_pwRowInHex, iRX + iRW - iHexW, iR, iHexW, iButtonH );
					iR += iButtonH + Scale( 8 );
					const int iRowsH = fRowH( m_ptRows, 6, 28 );
					fPlace( m_ptRows, iRX, iR, iRW, iRowsH );
					iR += iRowsH + Scale( 8 );
					fNote( iRX, iR, iRW, _DEC_WS_A66EDA7F_Double_click_a_row_to_show_it_in_the_type_tree__types_and_members__or_to_select_its_bytes_in_Deus_Hex_Machina_, cColors.crSubtle, MX_F_SMALL );
					iBottom = std::max( iTop + iListH, iR );
					break;
				}
				case MX_T_HEAPS : {
					const int iComboW = Scale( 280 );
					fPlace( m_pwHeap, iLeft, iTop, iComboW, Scale( 300 ) );
					fPlace( m_pwHeapFilter, iLeft + iComboW + Scale( 16 ), iTop, std::min( Scale( 360 ), std::max( iInner - iComboW - Scale( 16 ), Scale( 120 ) ) ), m_iCtrlH );
					int iNext = iTop + m_iCtrlH + Scale( 10 );
					const CSecureWString swsCount = CPeFormat::Dec( m_ptHeap->RowCount() ) + _DEC_WS_CA3410D6__of_ + CPeFormat::Dec( m_vHeap.size() ) + _DEC_WS_09DF9FB0__entries_shown +
						(m_vHeap.size() >= MAX_HEAP_ENTRIES ? CPeFormat::Dot() + _DEC_WS_9F63128F_the_heap_was_truncated : CSecureWString());
					fLabel( iLeft, iNext, iInner, FontHeight( MX_F_SMALL ) + Scale( 4 ), swsCount, MX_F_SMALL, cColors.crSubtle, 0 );
					iNext += FontHeight( MX_F_SMALL ) + Scale( 8 );
					const int iHeapH = fRowH( m_ptHeap, 6, 28 );
					fPlace( m_ptHeap, iLeft, iNext, iInner, iHeapH );
					iBottom = iNext + iHeapH;
					break;
				}
				case MX_T_REFERENCES : {
					int iNext = iTop;
					fHeading( iLeft, iNext, iInner, _DEC_WS_131B47C5_Assembly_references );
					const int iRefH = fRowH( m_ptAssemblyRefs, 2, 14 );
					fPlace( m_ptAssemblyRefs, iLeft, iNext, iInner, iRefH );
					iNext += iRefH + Scale( 14 );
					fHeading( iLeft, iNext, iInner, _DEC_WS_AF95B29B_Native_imports__P_Invoke_ );
					const int iImpH = fRowH( m_ptImports, 2, 18 );
					fPlace( m_ptImports, iLeft, iNext, iInner, iImpH );
					iNext += iImpH + Scale( 8 );
					fNote( iLeft, iNext, iInner, _DEC_WS_CA5667E7_Double_click_an_import_to_show_its_managed_declaration_in_the_type_tree_, cColors.crSubtle, MX_F_SMALL );
					iBottom = iNext;
					break;
				}
				case MX_T_RESOURCES : {
					int iNext = iTop;
					const int iResH = fRowH( m_ptResources, 2, 12 );
					fPlace( m_ptResources, iLeft, iNext, iInner, iResH );
					iNext += iResH + Scale( 10 );
					int iBX = iLeft;
					for ( auto aButton : m_pwResourceButtons ) {
						const int iW = ButtonWidth( aButton );
						fPlace( aButton, iBX, iNext, iW, iButtonH );
						iBX += iW + Scale( 8 );
					}
					iNext += iButtonH + Scale( 14 );
					fHeading( iLeft, iNext, iInner, _DEC_WS_44559856_Entries_of_the_selected__resources_file );
					const int iEntH = fRowH( m_ptResourceEntries, 3, 20 );
					fPlace( m_ptResourceEntries, iLeft, iNext, iInner, iEntH );
					iBottom = iNext + iEntH;
					break;
				}
				case MX_T_ATTRIBUTES : {
					fPlace( m_pwAttributeFilter, iLeft, iTop, std::min( iInner, Scale( 420 ) ), m_iCtrlH );
					int iNext = iTop + m_iCtrlH + Scale( 10 );
					const int iAttH = fRowH( m_ptAttributes, 6, 28 );
					fPlace( m_ptAttributes, iLeft, iNext, iInner, iAttH );
					iNext += iAttH + Scale( 8 );
					fNote( iLeft, iNext, iInner, _DEC_WS_6A584D9D_Arguments_shown_as_hexadecimal_bytes_could_not_be_decoded__for_example_enums_defined_in_assemblies_that_are_not_loaded____Double_click_an_attribute_to_show_its_target_in_the_type_tree_, cColors.crSubtle, MX_F_SMALL );
					iBottom = iNext;
					break;
				}
				default : {}
			}
			if ( m_swsMessage.size() ) {
				iBottom += Scale( 10 );
				fNote( iLeft, iBottom, iInner, m_swsMessage, m_bMessageError ? cColors.crWarning : cColors.crGood, MX_F_SMALL );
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
	 * Draws the control.
	 **/
	void CPeDotNetPage::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iMargin = Scale( 24 );
		const int iWidth = ContentWidth();
		const int iSmallH = FontHeight( MX_F_SMALL );
		auto fY = [&]( int _iY ) { return _iY - m_iScrollY; };
		const int iTitleTop = fY( Scale( 20 ) );
		LSW_RECT rTitle( iMargin, iTitleTop, iMargin + iWidth, iTitleTop + FontHeight( MX_F_TITLE ) );
		const CSecureWString swsTitle = _DEC_WS_A9F06394__NET_Inspector;
		Text( _hDc, swsTitle.c_str(), rTitle, MX_F_TITLE, cColors.crText, DT_LEFT | DT_TOP | DT_SINGLELINE );
		{
			CSecureWString swsChip = _DEC_WS_2A126DF3_CLI_metadata;
			if ( m_dnNet.Present() ) { swsChip += CPeFormat::Dot() + CSecureWString( D::HeaderFlags( m_dnNet.Header().ui32Flags ) ); }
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
		fCard( m_rMessageCard );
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
	CWidget::LSW_HANDLED CPeDotNetPage::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		SetContentHeight( m_iContentH );
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CPeDotNetPage::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		try {
			switch ( _wId ) {
				case MX_CI_HEADER_IN_HEX : {
					if ( m_dnNet.Present() ) { RangeInHex( m_dnNet.Header().ui64Offset, std::max<uint32_t>( m_dnNet.Header().ui32Cb, 72 ) ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_EXPORT : {
					Export();
					return LSW_H_HANDLED;
				}
				case MX_CI_TYPE_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsTypeFilter = Lower( Trimmed( ControlText( m_pwTypeFilter ) ) );
						FillTree();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_BODY_IN_HEX : {
					if ( m_mbBody.bValid ) { RangeInHex( m_mbBody.ui64FileOffset, m_mbBody.ui32TotalSize ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_COPY_IL : {
					Copy( IlText(), _DEC_WS_1F08EB08_IL );
					return LSW_H_HANDLED;
				}
				case MX_CI_ROW_IN_HEX : {
					const uint32_t ui32Row = m_ptRows ? m_ptRows->SelectedId() : 0;
					const D::MX_TABLE & tT = m_dnNet.Table( m_ui8Table );
					if ( ui32Row && ui32Row <= tT.ui32Rows && m_ui8Table < D::MX_T_KNOWN ) { RangeInHex( tT.ui64FileOffset + uint64_t( ui32Row - 1 ) * tT.ui32RowSize, tT.ui32RowSize ); }
					return LSW_H_HANDLED;
				}
				case MX_CI_HEAP : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwHeap->Wnd(), CB_GETCURSEL, 0, 0 );
						m_ui32Heap = (lrSel >= 0 && lrSel <= MX_H_GUID) ? uint32_t( lrSel ) : MX_H_STRINGS;
						FillHeap( true );
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_HEAP_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsHeapFilter = Lower( Trimmed( ControlText( m_pwHeapFilter ) ) );
						FillHeap( false );
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SAVE_RESOURCE : {
					SaveResource();
					return LSW_H_HANDLED;
				}
				case MX_CI_RESOURCE_IN_HEX : {
					if ( m_sResource < m_dnNet.Resources().size() ) {
						const D::MX_RESOURCE & rRes = m_dnNet.Resources()[m_sResource];
						if ( rRes.bEmbedded && rRes.bValid ) { RangeInHex( rRes.ui64FileOffset, rRes.ui32Size ); }
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_ATTRIBUTE_FILTER : {
					if ( _wCtrlCode == EN_CHANGE ) {
						m_wsAttributeFilter = Lower( Trimmed( ControlText( m_pwAttributeFilter ) ) );
						FillAttributes();
						Layout();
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
	CWidget::LSW_HANDLED CPeDotNetPage::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &/*_pCursorPos*/ ) {
		::SetFocus( Wnd() );
		return LSW_H_HANDLED;
	}

	/**
	 * WM_KEYDOWN.
	 **/
	CWidget::LSW_HANDLED CPeDotNetPage::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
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
