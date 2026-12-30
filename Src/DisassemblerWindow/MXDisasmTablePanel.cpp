#include "MXDisasmTablePanel.h"
#include "../Layouts/MXDisassemblerLayout.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>
#include <Helpers/LSWHelpers.h>

#include <algorithm>
#include <commctrl.h>


namespace mx {

	namespace {

		/** The ID of the subclass of edit boxes whose keys are passed to a table. */
		constexpr UINT_PTR													MX_FORWARD_SUBCLASS = 0x4D59;

		/**
		 * Compares text without regard to the case of ASCII letters.
		 *
		 * \param _wsL The left text.
		 * \param _wsR The right text.
		 * \return Returns a negative number, 0, or a positive number.
		 **/
		int																	CompareText( const std::wstring &_wsL, const std::wstring &_wsR ) {
			const size_t sLen = std::min( _wsL.size(), _wsR.size() );
			for ( size_t I = 0; I < sLen; ++I ) {
				wchar_t wcL = _wsL[I], wcR = _wsR[I];
				if ( wcL >= L'A' && wcL <= L'Z' ) { wcL = wchar_t( wcL - L'A' + L'a' ); }
				if ( wcR >= L'A' && wcR <= L'Z' ) { wcR = wchar_t( wcR - L'A' + L'a' ); }
				if ( wcL != wcR ) { return wcL < wcR ? -1 : 1; }
			}
			if ( _wsL.size() == _wsR.size() ) { return 0; }
			return _wsL.size() < _wsR.size() ? -1 : 1;
		}

	}

	CDisasmTablePanel::CDisasmTablePanel( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
		CDisasmPanel( _wlLayout, _pwParent ) {
	}
	CDisasmTablePanel::~CDisasmTablePanel() {
		for ( HWND hWnd : m_vForwarded ) {
			DWORD_PTR dwpRef = 0;
			if ( ::IsWindow( hWnd ) && ::GetWindowSubclass( hWnd, ForwardProc, MX_FORWARD_SUBCLASS, &dwpRef ) && dwpRef == reinterpret_cast<DWORD_PTR>(this) ) {
				::RemoveWindowSubclass( hWnd, ForwardProc, MX_FORWARD_SUBCLASS );
			}
		}
	}

	// == Functions.
	/**
	 * Sets what the table lists and fills it.
	 *
	 * \param _ui8Kind The MX_TABLE_KINDS value.
	 **/
	void CDisasmTablePanel::SetKind( uint8_t _ui8Kind ) {
		m_ui8Kind = std::min<uint8_t>( _ui8Kind, MX_TK_TOTAL - 1 );
		m_sSortColumn = SIZE_MAX;
		m_bSortDown = false;
		try {
			if ( !m_pwFilter && m_ui8Kind != MX_TK_JUMP ) {
				m_pwFilter = Native( LSW_LT_EDIT, MX_CI_FILTER, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
				if ( m_pwFilter && m_pwFilter->Wnd() ) {
					::SendMessageW( m_pwFilter->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_78685A2B_Filter ).c_str()) );
					::SendMessageW( m_pwFilter->Wnd(), EM_SETLIMITTEXT, 256, 0 );
					ForwardKeys( m_pwFilter->Wnd() );
				}
			}
			switch ( m_ui8Kind ) {
				case MX_TK_NAMES : { m_swsHeading = _DEC_WS_33F26644_Names; m_swsEmpty = _DEC_WS_9951F931_Nothing_in_this_space_has_a_name_; break; }
				case MX_TK_IMPORTS : { m_swsHeading = _DEC_WS_B728D480_Imports; m_swsEmpty = _DEC_WS_40EB726D_This_space_imports_nothing_; break; }
				case MX_TK_EXPORTS : { m_swsHeading = _DEC_WS_23932DDC_Exports; m_swsEmpty = _DEC_WS_902C8061_This_space_exports_nothing_; break; }
				case MX_TK_SEGMENTS : { m_swsHeading = _DEC_WS_DFB8B97F_Segments; m_swsEmpty = _DEC_WS_5930F827_Nothing_is_open_; break; }
				case MX_TK_STRINGS : { m_swsHeading = _DEC_WS_7B275369_Strings; m_swsEmpty = _DEC_WS_BCAD2C8C_No_strings_were_found_in_this_space_; break; }
				case MX_TK_RESULTS : { m_swsHeading = _DEC_WS_65DBC9F6_Search_Results; m_swsEmpty = _DEC_WS_CCEB05E3_Search_with_Find_All_to_list_every_match_here_; break; }
				case MX_TK_PATCHES : { m_swsHeading = _DEC_WS_CF92D128_Patches; m_swsEmpty = _DEC_WS_3D39B0CB_Nothing_has_been_changed___Press_Space_in_the_listing_to_assemble_an_instruction__or_Ctrl_E_to_edit_bytes_; break; }
				default : { m_swsHeading.clear(); m_swsEmpty = _DEC_WS_1515CFB6_Nothing_matches_; }
			}
		}
		catch ( ... ) {}
		MakeColumns();
		m_bBuilt = false;
		LayOut();
		if ( m_ui8Kind != MX_TK_RESULTS ) { Rebuild( true ); }
		else {
			m_vRows.clear();
			Arrange( false );
		}
	}

	/**
	 * Fills the table again if the document changed.
	 *
	 * \param _bForce If true, the table is filled again even if the document did not change.
	 **/
	void CDisasmTablePanel::Rebuild( bool _bForce ) {
		if ( m_ui8Kind == MX_TK_RESULTS || !m_pdvhHost ) { return; }
		const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
		if ( !_bForce && m_bBuilt && m_ui64Revision == ddDoc.Revision() && m_sSpace == ddDoc.SpaceIndex() ) { return; }
		m_ui64Revision = ddDoc.Revision();
		m_sSpace = ddDoc.SpaceIndex();
		m_bBuilt = true;
		MakeRows();
		Arrange( true );
	}

	/**
	 * Shows the matches of a search (MX_TK_RESULTS).
	 *
	 * \param _swsHeading What was searched for.
	 * \param _vHits The matches.
	 * \param _bTruncated True if there were more matches than are listed.
	 **/
	void CDisasmTablePanel::SetResults( const CSecureWString &_swsHeading, const std::vector<CDisasmSearch::MX_HIT> &_vHits, bool _bTruncated ) {
		if ( m_ui8Kind != MX_TK_RESULTS ) { SetKind( MX_TK_RESULTS ); }
		m_vRows.clear();
		m_sTop = 0;
		m_sSel = SIZE_MAX;
		try {
			m_swsHeading = _swsHeading;
			if ( !m_pdvhHost || !m_pdvhHost->DisasmDocument().Source() ) {
				Arrange( false );
				return;
			}
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const CDisasmSource & dsSource = (*ddDoc.Source());
			bool bOtherSpaces = false;
			for ( const auto & hHit : _vHits ) { bOtherSpaces = bOtherSpaces || hHit.sSpace != ddDoc.SpaceIndex(); }
			m_vColumns.clear();
			MX_COLUMN cCol;
			cCol.swsTitle = _DEC_WS_C2F3561D_Address;
			cCol.iWeight = 2;
			cCol.bNumeric = true;
			cCol.bMono = true;
			m_vColumns.push_back( cCol );
			if ( bOtherSpaces ) {
				cCol = MX_COLUMN();
				cCol.swsTitle = _DEC_WS_E8B3EE3E_Space;
				cCol.iWeight = 2;
				m_vColumns.push_back( cCol );
			}
			cCol = MX_COLUMN();
			cCol.swsTitle = _DEC_WS_33D8746B_Function;
			cCol.iWeight = 3;
			m_vColumns.push_back( cCol );
			cCol = MX_COLUMN();
			cCol.swsTitle = _DEC_WS_BB9AEA01_Match;
			cCol.iWeight = 7;
			cCol.bMono = true;
			m_vColumns.push_back( cCol );
			m_vRows.reserve( _vHits.size() );
			for ( const auto & hHit : _vHits ) {
				MX_ROW rRow;
				rRow.ui64Address = hHit.ui64Address;
				rRow.sSpace = hHit.sSpace;
				rRow.ui32Bank = CDisasmSource::MX_SV_NO_BANK;
				const bool bHere = hHit.sSpace == ddDoc.SpaceIndex();
				CDisasmSource::MX_SPACE sSpace;
				const bool bSpace = dsSource.Space( hHit.sSpace, sSpace );
				rRow.vCells.push_back( bHere ? ddDoc.AddressText( hHit.ui64Address, false ) : HexText( hHit.ui64Address, bSpace ? sSpace.Last() : hHit.ui64Address ) );
				rRow.vKeys.push_back( hHit.ui64Address );
				if ( bOtherSpaces ) {
					rRow.vCells.push_back( bSpace ? std::wstring( sSpace.swsName ) : std::wstring() );
					rRow.vKeys.push_back( 0 );
				}
				std::wstring wsFunc;
				if ( bHere ) {
					const uint32_t ui32Func = ddDoc.Analysis().FunctionAt( hHit.ui64Address );
					if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION ) {
						wsFunc = ddDoc.FunctionName( ui32Func );
						const uint64_t ui64Start = ddDoc.Analysis().Functions()[ui32Func].ui64Start;
						if ( hHit.ui64Address > ui64Start ) {
							wsFunc.push_back( L'+' );
							CDisasmDocument::AppendHex( wsFunc, hHit.ui64Address - ui64Start, 1 );
						}
					}
				}
				rRow.vCells.push_back( wsFunc );
				rRow.vKeys.push_back( 0 );
				std::wstring wsMatch;
				CDisasmDocument::MX_LINE_TEXT ltText;
				size_t sLine = hHit.sLine;
				if ( sLine == SIZE_MAX && hHit.ui32Size ) {
					uint8_t ui8Bytes[16] = {};
					const size_t sWant = std::min<size_t>( hHit.ui32Size, std::size( ui8Bytes ) );
					const size_t sGot = bHere ? (ddDoc.ReadMemory( hHit.ui64Address, ui8Bytes, sWant ) ? sWant : 0) : dsSource.Read( hHit.sSpace, hHit.ui64Address, ui8Bytes, sWant );
					for ( size_t I = 0; I < sGot; ++I ) {
						if ( I ) { wsMatch.push_back( L' ' ); }
						CDisasmDocument::AppendHex( wsMatch, ui8Bytes[I], 2 );
					}
					if ( sGot < hHit.ui32Size ) { wsMatch.push_back( wchar_t( 0x2026 ) ); }
					if ( bHere ) {
						sLine = ddDoc.LineOf( hHit.ui64Address );
						if ( sLine != SIZE_MAX && ddDoc.Lines()[sLine].ui8Kind != CDisasmDocument::MX_LK_CODE ) { sLine = SIZE_MAX; }
						if ( sLine != SIZE_MAX ) { wsMatch.append( 3, L' ' ); }
					}
				}
				if ( bHere && sLine != SIZE_MAX && ddDoc.LineText( sLine, ltText, false ) ) {
					wsMatch += ltText.wsMnemonic;
					if ( !ltText.wsOperands.empty() ) {
						wsMatch.push_back( L' ' );
						wsMatch += ltText.wsOperands;
					}
					if ( !ltText.wsComment.empty() && hHit.sLine != SIZE_MAX ) {
						wsMatch.append( 2, L' ' );
						wsMatch.push_back( L';' );
						wsMatch.push_back( L' ' );
						wsMatch += ltText.wsComment;
					}
				}
				rRow.vCells.push_back( wsMatch );
				rRow.vKeys.push_back( 0 );
				m_vRows.push_back( std::move( rRow ) );
			}
			m_swsSummary = std::to_wstring( m_vRows.size() );
			m_swsSummary += m_vRows.size() == 1 ? CSecureWString( _DEC_WS_0A17968D__match ) : CSecureWString( _DEC_WS_071E77FB__matches );
			if ( _bTruncated ) { m_swsSummary += CSecureWString( _DEC_WS_58021BD1___more_were_found_than_can_be_listed_ ); }
		}
		catch ( ... ) { m_vRows.clear(); }
		m_sSortColumn = SIZE_MAX;
		Arrange( false );
	}

	/**
	 * Sets what was typed into Jump Anywhere (MX_TK_JUMP) and ranks the choices.
	 *
	 * \param _wsQuery What was typed.
	 **/
	void CDisasmTablePanel::SetQuery( const std::wstring &_wsQuery ) {
		try {
			m_wsQuery = _wsQuery;
		}
		catch ( ... ) {}
		m_sTop = 0;
		Arrange( false );
		if ( !m_vShown.empty() ) { Select( 0 ); }
	}

	/**
	 * Gets the selected row.
	 *
	 * \return Returns the row, or nullptr.
	 **/
	const CDisasmTablePanel::MX_ROW * CDisasmTablePanel::SelectedRow() const {
		if ( m_sSel >= m_vShown.size() ) { return nullptr; }
		return &m_vRows[m_vShown[m_sSel]];
	}

	/**
	 * Makes an edit box pass the keys that move through a list (Up, Down, Page Up, Page Down) to the table.
	 *
	 * \param _hEdit The edit box.
	 **/
	void CDisasmTablePanel::ForwardKeys( HWND _hEdit ) {
		if ( !_hEdit ) { return; }
		try {
			if ( ::SetWindowSubclass( _hEdit, ForwardProc, MX_FORWARD_SUBCLASS, reinterpret_cast<DWORD_PTR>(this) ) ) { m_vForwarded.push_back( _hEdit ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Gives the keyboard focus to the filter box.
	 **/
	void CDisasmTablePanel::FocusFilter() {
		if ( m_pwFilter && m_pwFilter->Wnd() ) {
			::SetFocus( m_pwFilter->Wnd() );
			::SendMessageW( m_pwFilter->Wnd(), EM_SETSEL, 0, -1 );
		}
		else if ( Wnd() ) { ::SetFocus( Wnd() ); }
	}

	/**
	 * Formats an address as hexadecimal digits, as many as the last address of its space needs.
	 *
	 * \param _ui64Address The address.
	 * \param _ui64Last The last address of the space.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmTablePanel::HexText( uint64_t _ui64Address, uint64_t _ui64Last ) {
		const uint32_t ui32Digits = _ui64Last <= 0xFFFFULL ? 4 : (_ui64Last <= 0xFFFFFFULL ? 6 : (_ui64Last <= 0xFFFFFFFFULL ? 8 : 16));
		std::wstring wsRet;
		CDisasmDocument::AppendHex( wsRet, _ui64Address, ui32Digits );
		return wsRet;
	}

	/**
	 * Sets the columns for the kind of table.
	 **/
	void CDisasmTablePanel::MakeColumns() {
		m_vColumns.clear();
		try {
			auto fCol = [&]( const CSecureWString &_swsTitle, int _iWeight, bool _bNumeric, bool _bMono ) {
				MX_COLUMN cCol;
				cCol.swsTitle = _swsTitle;
				cCol.iWeight = _iWeight;
				cCol.bNumeric = _bNumeric;
				cCol.bMono = _bMono;
				m_vColumns.push_back( cCol );
			};
			switch ( m_ui8Kind ) {
				case MX_TK_NAMES : {
					fCol( _DEC_WS_FE11D138_Name, 5, false, true );
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
					fCol( _DEC_WS_2CECF817_Type, 2, false, false );
					break;
				}
				case MX_TK_IMPORTS : {
					fCol( _DEC_WS_FE11D138_Name, 4, false, true );
					fCol( _DEC_WS_0B88231E_Module, 3, false, false );
					fCol( _DEC_WS_39F28E9F_Ordinal, 1, true, false );
					fCol( _DEC_WS_0C3C8F59_Slot, 2, true, true );
					break;
				}
				case MX_TK_EXPORTS : {
					fCol( _DEC_WS_FE11D138_Name, 5, false, true );
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
					fCol( _DEC_WS_39F28E9F_Ordinal, 1, true, false );
					fCol( _DEC_WS_2CECF817_Type, 1, false, false );
					break;
				}
				case MX_TK_SEGMENTS : {
					fCol( _DEC_WS_E8B3EE3E_Space, 2, false, false );
					fCol( _DEC_WS_FE11D138_Name, 3, false, false );
					fCol( _DEC_WS_5EB87A8B_Start, 2, true, true );
					fCol( _DEC_WS_38B17551_End, 2, true, true );
					fCol( _DEC_WS_57F28B54_Size, 2, true, true );
					fCol( _DEC_WS_01C52E62_Access, 1, false, true );
					fCol( _DEC_WS_4D8C7321_Contents, 3, false, false );
					fCol( _DEC_WS_7A0DC64C_File_Offset, 2, true, true );
					break;
				}
				case MX_TK_STRINGS : {
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
					fCol( _DEC_WS_06D19B84_Length, 1, true, false );
					fCol( _DEC_WS_2CECF817_Type, 1, false, false );
					fCol( _DEC_WS_9912B79F_String, 8, false, true );
					break;
				}
				case MX_TK_RESULTS : {
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
					fCol( _DEC_WS_33D8746B_Function, 3, false, false );
					fCol( _DEC_WS_BB9AEA01_Match, 7, false, true );
					break;
				}
				case MX_TK_PATCHES : {
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
					fCol( _DEC_WS_7A0DC64C_File_Offset, 2, true, true );
					fCol( _DEC_WS_57F28B54_Size, 1, true, false );
					fCol( _DEC_WS_D60412D3_Original, 3, false, true );
					fCol( _DEC_WS_4C4154EF_Patched, 3, false, true );
					fCol( _DEC_WS_47FBFB16_Change, 4, false, true );
					break;
				}
				default : {
					fCol( _DEC_WS_FE11D138_Name, 5, false, true );
					fCol( _DEC_WS_9BF613E7_Kind, 2, false, false );
					fCol( _DEC_WS_C2F3561D_Address, 2, true, true );
				}
			}
		}
		catch ( ... ) { m_vColumns.clear(); }
	}

	/**
	 * Makes the rows of Names, Imports, Exports, Segments, Strings, or Jump Anywhere.
	 **/
	void CDisasmTablePanel::MakeRows() {
		m_vRows.clear();
		m_swsSummary.clear();
		if ( !m_pdvhHost || !m_pdvhHost->DisasmDocument().Source() ) { return; }
		try {
			const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
			const CDisasmSource & dsSource = (*ddDoc.Source());
			const size_t sSpace = ddDoc.SpaceIndex();
			auto fRow = [&]( uint64_t _ui64Address ) -> MX_ROW & {
				m_vRows.emplace_back();
				MX_ROW & rRow = m_vRows.back();
				rRow.ui64Address = _ui64Address;
				rRow.sSpace = sSpace;
				rRow.ui32Bank = CDisasmSource::MX_SV_NO_BANK;
				return rRow;
			};
			auto fCell = [&]( MX_ROW &_rRow, const std::wstring &_wsText, uint64_t _ui64Key ) {
				_rRow.vCells.push_back( _wsText );
				_rRow.vKeys.push_back( _ui64Key );
			};
			auto fCount = [&]( size_t _sCount, const CSecureWString &_swsOne, const CSecureWString &_swsMany ) {
				m_swsSummary = std::to_wstring( _sCount );
				m_swsSummary += _sCount == 1 ? _swsOne : _swsMany;
			};
			const CSecureWString swsKinds[CDisasmDocument::MX_NK_TOTAL] = {
				CSecureWString( _DEC_WS_CF667FEC_Label ),
				CSecureWString( _DEC_WS_33D8746B_Function ),
				CSecureWString( _DEC_WS_860715B8_Thunk ),
				CSecureWString( _DEC_WS_4F57A041_Entry_point ),
				CSecureWString( _DEC_WS_9AE2CB2B_Import ),
				CSecureWString( _DEC_WS_0DC15C5D_Data ),
				CSecureWString( _DEC_WS_9912B79F_String ),
				CSecureWString( _DEC_WS_83E1CFAD_Hardware_register ),
			};
			switch ( m_ui8Kind ) {
				case MX_TK_NAMES : {}
				case MX_TK_JUMP : {
					std::vector<CDisasmDocument::MX_NAME> vNames;
					ddDoc.Names( vNames, m_ui8Kind == MX_TK_JUMP );
					m_vRows.reserve( vNames.size() );
					for ( const auto & nName : vNames ) {
						MX_ROW & rRow = fRow( nName.ui64Address );
						rRow.ui8Tint = 1;
						fCell( rRow, nName.swsName, 0 );
						if ( m_ui8Kind == MX_TK_JUMP ) {
							fCell( rRow, swsKinds[std::min<uint8_t>( nName.ui8Kind, CDisasmDocument::MX_NK_TOTAL - 1 )], 0 );
							fCell( rRow, ddDoc.AddressText( nName.ui64Address, false ), nName.ui64Address );
						}
						else {
							fCell( rRow, ddDoc.AddressText( nName.ui64Address, false ), nName.ui64Address );
							fCell( rRow, swsKinds[std::min<uint8_t>( nName.ui8Kind, CDisasmDocument::MX_NK_TOTAL - 1 )], 0 );
						}
					}
					if ( m_ui8Kind == MX_TK_JUMP ) {
						std::vector<CDisasmSource::MX_SEGMENT> vSegments;
						dsSource.Segments( sSpace, vSegments );
						const CSecureWString swsSegment = _DEC_WS_D73CCCF9_Segment;
						for ( const auto & sSeg : vSegments ) {
							if ( sSeg.swsName.empty() ) { continue; }
							MX_ROW & rRow = fRow( sSeg.ui64First );
							if ( sSeg.ui32Flags & CDisasmSource::MX_GF_SWITCHABLE ) { rRow.ui32Bank = sSeg.ui32Bank; }
							fCell( rRow, sSeg.swsName, 0 );
							fCell( rRow, swsSegment, 0 );
							fCell( rRow, ddDoc.AddressText( sSeg.ui64First, false ), sSeg.ui64First );
						}
					}
					else { fCount( m_vRows.size(), _DEC_WS_78847903__name, _DEC_WS_827F1AC8__names ); }
					break;
				}
				case MX_TK_IMPORTS : {
					std::vector<CDisasmSource::MX_IMPORT_INFO> vImports;
					dsSource.Imports( sSpace, vImports );
					const CSecureWString swsOrdinal = _DEC_WS_89E5B31E_Ordinal_;
					for ( const auto & iImport : vImports ) {
						MX_ROW & rRow = fRow( iImport.ui64Slot );
						rRow.ui8Tint = 1;
						std::wstring wsName = iImport.swsName;
						if ( wsName.empty() && iImport.bByOrdinal ) {
							wsName = swsOrdinal;
							wsName += std::to_wstring( iImport.ui32Ordinal );
						}
						fCell( rRow, wsName, 0 );
						fCell( rRow, iImport.swsModule, 0 );
						fCell( rRow, iImport.bByOrdinal ? std::to_wstring( iImport.ui32Ordinal ) : std::wstring(), iImport.bByOrdinal ? iImport.ui32Ordinal : 0 );
						fCell( rRow, ddDoc.AddressText( iImport.ui64Slot, false ), iImport.ui64Slot );
					}
					fCount( m_vRows.size(), _DEC_WS_7E5D895C__import, _DEC_WS_79AD8F5D__imports );
					break;
				}
				case MX_TK_EXPORTS : {
					std::vector<CDisasmSource::MX_EXPORT_INFO> vExports;
					dsSource.Exports( sSpace, vExports );
					const CSecureWString swsFunction = _DEC_WS_33D8746B_Function, swsData = _DEC_WS_0DC15C5D_Data, swsOrdinal = _DEC_WS_495FDFB3_Ordinal_;
					for ( const auto & eExport : vExports ) {
						MX_ROW & rRow = fRow( eExport.ui64Address );
						rRow.ui8Tint = 1;
						std::wstring wsName = eExport.swsName;
						if ( wsName.empty() ) {
							wsName = swsOrdinal;
							wsName += std::to_wstring( eExport.ui32Ordinal );
						}
						fCell( rRow, wsName, 0 );
						fCell( rRow, ddDoc.AddressText( eExport.ui64Address, false ), eExport.ui64Address );
						fCell( rRow, std::to_wstring( eExport.ui32Ordinal ), eExport.ui32Ordinal );
						fCell( rRow, eExport.bData ? swsData : swsFunction, 0 );
					}
					fCount( m_vRows.size(), _DEC_WS_A19F51D5__export, _DEC_WS_ED167601__exports );
					break;
				}
				case MX_TK_SEGMENTS : {
					const std::wstring wsJoin( { L',', L' ' } );
					const CSecureWString swsCode = _DEC_WS_D7279FA6_Code, swsData = _DEC_WS_0DC15C5D_Data, swsZero = _DEC_WS_2A866934_Uninitialized, swsHw = _DEC_WS_B3EAF191_Hardware_registers,
						swsMirror = _DEC_WS_5C0B1E7C_Mirror, swsSwitch = _DEC_WS_97A58F92_Switchable_bank;
					for ( size_t S = 0; S < dsSource.Spaces(); ++S ) {
						CDisasmSource::MX_SPACE sInfo;
						if ( !dsSource.Space( S, sInfo ) ) { continue; }
						std::vector<CDisasmSource::MX_SEGMENT> vSegments;
						dsSource.Segments( S, vSegments );
						const uint64_t ui64Last = sInfo.Last();
						for ( const auto & sSeg : vSegments ) {
							MX_ROW & rRow = fRow( sSeg.ui64First );
							rRow.sSpace = S;
							if ( sSeg.ui32Flags & CDisasmSource::MX_GF_SWITCHABLE ) { rRow.ui32Bank = sSeg.ui32Bank; }
							fCell( rRow, sInfo.swsName, S );
							fCell( rRow, sSeg.swsName, 0 );
							fCell( rRow, HexText( sSeg.ui64First, ui64Last ), sSeg.ui64First );
							const uint64_t ui64End = sSeg.ui64Size ? sSeg.ui64First + (sSeg.ui64Size - 1) : sSeg.ui64First;
							fCell( rRow, HexText( ui64End, ui64Last ), ui64End );
							std::wstring wsSize;
							CDisasmDocument::AppendHex( wsSize, sSeg.ui64Size, 1 );
							fCell( rRow, wsSize, sSeg.ui64Size );
							std::wstring wsAccess( 3, L'-' );
							if ( sSeg.ui32Flags & CDisasmSource::MX_GF_READ ) { wsAccess[0] = L'R'; }
							if ( sSeg.ui32Flags & CDisasmSource::MX_GF_WRITE ) { wsAccess[1] = L'W'; }
							if ( sSeg.ui32Flags & CDisasmSource::MX_GF_EXECUTE ) { wsAccess[2] = L'X'; }
							fCell( rRow, wsAccess, 0 );
							std::wstring wsContents;
							auto fPart = [&]( uint32_t _ui32Flag, const CSecureWString &_swsText ) {
								if ( !(sSeg.ui32Flags & _ui32Flag) ) { return; }
								if ( !wsContents.empty() ) { wsContents += wsJoin; }
								wsContents += _swsText;
							};
							fPart( CDisasmSource::MX_GF_CODE, swsCode );
							fPart( CDisasmSource::MX_GF_DATA, swsData );
							fPart( CDisasmSource::MX_GF_UNINITIALIZED, swsZero );
							fPart( CDisasmSource::MX_GF_HARDWARE, swsHw );
							fPart( CDisasmSource::MX_GF_MIRROR, swsMirror );
							fPart( CDisasmSource::MX_GF_SWITCHABLE, swsSwitch );
							fCell( rRow, wsContents, 0 );
							std::wstring wsFile;
							if ( sSeg.bFile ) { CDisasmDocument::AppendHex( wsFile, sSeg.ui64FileOffset, 6 ); }
							fCell( rRow, wsFile, sSeg.bFile ? sSeg.ui64FileOffset : UINT64_MAX );
						}
					}
					fCount( m_vRows.size(), _DEC_WS_19B99724__segment, _DEC_WS_2714924D__segments );
					break;
				}
				case MX_TK_PATCHES : {
					const auto & vPatches = ddDoc.Patches().Patches();
					auto fHex = []( const std::vector<uint8_t> &_vBytes ) {
						std::wstring wsRet;
						for ( size_t I = 0; I < _vBytes.size() && I < 16; ++I ) {
							if ( I ) { wsRet.push_back( L' ' ); }
							CDisasmDocument::AppendHex( wsRet, _vBytes[I], 2 );
						}
						if ( _vBytes.size() > 16 ) { wsRet.push_back( wchar_t( 0x2026 ) ); }
						return wsRet;
					};
					const std::wstring wsNone( 1, wchar_t( 0x2014 ) );
					uint64_t ui64Bytes = 0;
					m_vRows.reserve( vPatches.size() );
					for ( const auto & pPatch : vPatches ) {
						uint64_t ui64Addr = 0;
						const bool bHere = ddDoc.PatchAddress( pPatch, ui64Addr );
						MX_ROW & rRow = fRow( bHere ? ui64Addr : pPatch.ui64Address );
						rRow.ui32Id = pPatch.ui32Id;
						rRow.ui32Bank = pPatch.ui32Bank;
						rRow.bNowhere = !bHere && (pPatch.ui64Address == UINT64_MAX || pPatch.ui8Target == CDisasmSource::MX_PT_FILE);
						if ( !bHere && pPatch.ui8Target == CDisasmSource::MX_PT_MEMORY ) {
							CDisasmSource::MX_SPACE sOther;
							rRow.bNowhere = true;
							for ( size_t S = 0; S < dsSource.Spaces(); ++S ) {
								if ( dsSource.Space( S, sOther ) && sOther.ui32Region == pPatch.ui32Region && sOther.ui64First == pPatch.ui64SpaceFirst ) {
									rRow.sSpace = S;
									rRow.bNowhere = false;
									break;
								}
							}
						}
						if ( pPatch.ui64Address == UINT64_MAX && !bHere ) { fCell( rRow, wsNone, UINT64_MAX ); }
						else { fCell( rRow, ddDoc.AddressText( rRow.ui64Address, false ), rRow.ui64Address ); }
						if ( pPatch.ui8Target == CDisasmSource::MX_PT_FILE ) {
							std::wstring wsOff;
							CDisasmDocument::AppendHex( wsOff, pPatch.ui64Offset, 6 );
							fCell( rRow, wsOff, pPatch.ui64Offset );
						}
						else { fCell( rRow, wsNone, UINT64_MAX ); }
						fCell( rRow, std::to_wstring( pPatch.vPatched.size() ), pPatch.vPatched.size() );
						fCell( rRow, fHex( pPatch.vOriginal ), 0 );
						fCell( rRow, fHex( pPatch.vPatched ), 0 );
						fCell( rRow, pPatch.swsText, 0 );
						ui64Bytes += pPatch.vPatched.size();
					}
					if ( !vPatches.empty() ) {
						fCount( vPatches.size(), _DEC_WS_A344B961__change, _DEC_WS_2118DA7C__changes );
						m_swsSummary += _DEC_WS_83B72ABB_____;
						m_swsSummary += std::to_wstring( ui64Bytes );
						m_swsSummary += ui64Bytes == 1 ? CSecureWString( _DEC_WS_BB679D6B__byte ) : CSecureWString( _DEC_WS_C1D51046__bytes );
						if ( ddDoc.UnsavedPatches() ) { m_swsSummary += _DEC_WS_894351B0_____the_file_has_not_been_saved__Ctrl_S_; }
						else if ( ddDoc.Patches().Count( CDisasmSource::MX_PT_MEMORY ) ) { m_swsSummary += _DEC_WS_961EA560_____written_to_memory; }
						if ( ddDoc.AnalysisStale() ) { m_swsSummary += _DEC_WS_8F388987_____references_can_be_out_of_date_until_the_code_is_analyzed_again__F5_; }
					}
					break;
				}
				case MX_TK_STRINGS : {
					const auto & vStrings = ddDoc.Analysis().Strings();
					const CSecureWString swsTypes[3] = { CSecureWString( _DEC_WS_266E1849_ASCII ), CSecureWString( _DEC_WS_0E813C50_UTF_8 ), CSecureWString( _DEC_WS_A71F1195_UTF_16 ) };
					m_vRows.reserve( vStrings.size() );
					for ( const auto & sString : vStrings ) {
						MX_ROW & rRow = fRow( sString.ui64Address );
						const bool bUtf16 = sString.ui8Encoding == CDisasmAnalysis::MX_SE_UTF16;
						fCell( rRow, ddDoc.AddressText( sString.ui64Address, false ), sString.ui64Address );
						fCell( rRow, std::to_wstring( sString.ui32Chars ), sString.ui32Chars );
						fCell( rRow, swsTypes[std::min<uint8_t>( sString.ui8Encoding, 2 )], 0 );
						fCell( rRow, ddDoc.StringText( sString.ui64Address, sString.ui32Bytes, bUtf16, MX_TL_STRING_CHARS ), 0 );
					}
					fCount( m_vRows.size(), _DEC_WS_7DADF5E8__string, _DEC_WS_B5A208B4__strings );
					break;
				}
				default : {}
			}
		}
		catch ( ... ) { m_vRows.clear(); }
	}

	/**
	 * Filters and sorts the rows into m_vShown.
	 *
	 * \param _bKeepSelection If true, the selected row stays selected if it is still shown.
	 **/
	void CDisasmTablePanel::Arrange( bool _bKeepSelection ) {
		size_t sOldRow = SIZE_MAX;
		if ( _bKeepSelection && m_sSel < m_vShown.size() ) { sOldRow = m_vShown[m_sSel]; }
		m_vShown.clear();
		m_sHot = SIZE_MAX;
		try {
			if ( m_ui8Kind == MX_TK_JUMP ) {
				std::vector<std::pair<int32_t, size_t>> vRanked;
				bool bQuery = false;
				for ( wchar_t wcC : m_wsQuery ) { bQuery = bQuery || (wcC != L' ' && wcC != L'\t'); }
				std::vector<MX_ROW> vExtra;
				for ( size_t I = 0; I < m_vRows.size(); ++I ) {
					if ( m_vRows[I].bText ) { continue; }
					const int32_t i32Score = bQuery ? CDisasmSearch::FuzzyScore( m_wsQuery, m_vRows[I].vCells[0] ) : 0;
					m_vRows[I].i32Score = i32Score;
					if ( i32Score >= 0 ) { vRanked.emplace_back( i32Score, I ); }
				}
				while ( !m_vRows.empty() && m_vRows.back().bText ) { m_vRows.pop_back(); }
				if ( bQuery ) {
					std::stable_sort( vRanked.begin(), vRanked.end(), [&]( const std::pair<int32_t, size_t> &_pL, const std::pair<int32_t, size_t> &_pR ) {
						if ( _pL.first != _pR.first ) { return _pL.first > _pR.first; }
						return CompareText( m_vRows[_pL.second].vCells[0], m_vRows[_pR.second].vCells[0] ) < 0;
					} );
				}
				uint64_t ui64Typed = 0;
				if ( bQuery && m_pdvhHost && m_pdvhHost->DisasmDocument().Source() && m_pdvhHost->DisasmDocument().ParseAddress( m_wsQuery, ui64Typed, nullptr, true ) ) {
					const CDisasmDocument & ddDoc = m_pdvhHost->DisasmDocument();
					MX_ROW rRow;
					rRow.bText = true;
					rRow.ui64Address = ui64Typed;
					rRow.sSpace = ddDoc.SpaceIndex();
					rRow.vCells.push_back( m_wsQuery );
					rRow.vCells.push_back( CSecureWString( _DEC_WS_F2FAAD71_Address_or_expression ) );
					rRow.vCells.push_back( ddDoc.AddressText( ui64Typed, false ) );
					rRow.vKeys.assign( 3, 0 );
					rRow.vKeys[2] = ui64Typed;
					m_vRows.push_back( std::move( rRow ) );
				}
				const bool bTyped = !m_vRows.empty() && m_vRows.back().bText;
				for ( size_t I = 0; I < vRanked.size() && m_vShown.size() + 1 < MX_TL_JUMP_ROWS; ++I ) {
					if ( bTyped && m_vShown.size() == I && vRanked[I].first < 600000 ) { m_vShown.push_back( m_vRows.size() - 1 ); }
					m_vShown.push_back( vRanked[I].second );
				}
				if ( bTyped && std::find( m_vShown.begin(), m_vShown.end(), m_vRows.size() - 1 ) == m_vShown.end() ) {
					size_t sAt = 0;
					while ( sAt < m_vShown.size() && m_vRows[m_vShown[sAt]].i32Score >= 600000 ) { ++sAt; }
					m_vShown.insert( m_vShown.begin() + sAt, m_vRows.size() - 1 );
				}
			}
			else {
				const CSecureWString swsFilter = ControlText( m_pwFilter );
				m_vShown.reserve( m_vRows.size() );
				for ( size_t I = 0; I < m_vRows.size(); ++I ) {
					bool bShow = swsFilter.empty();
					for ( size_t C = 0; C < m_vRows[I].vCells.size() && !bShow; ++C ) { bShow = CDisasmSearch::Contains( m_vRows[I].vCells[C], swsFilter, false ); }
					if ( bShow ) { m_vShown.push_back( I ); }
				}
				if ( m_sSortColumn < m_vColumns.size() ) {
					std::stable_sort( m_vShown.begin(), m_vShown.end(), [&]( size_t _sL, size_t _sR ) {
						const int iCmp = CompareCells( m_vRows[_sL], m_vRows[_sR], m_sSortColumn );
						return m_bSortDown ? iCmp > 0 : iCmp < 0;
					} );
				}
			}
		}
		catch ( ... ) { m_vShown.clear(); }
		m_sSel = SIZE_MAX;
		if ( sOldRow != SIZE_MAX ) {
			for ( size_t I = 0; I < m_vShown.size(); ++I ) {
				if ( m_vShown[I] == sOldRow ) {
					m_sSel = I;
					break;
				}
			}
		}
		UpdateScroll();
		if ( Wnd() ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
	}

	/**
	 * Gets the top of the column headers.
	 *
	 * \return Returns the top.
	 **/
	int CDisasmTablePanel::HeaderTop() const {
		if ( m_ui8Kind == MX_TK_JUMP ) { return 0; }
		int iY = Scale( 8 ) + FontHeight( MX_F_BOLD ) + Scale( 3 ) + FontHeight( MX_F_SMALL ) + Scale( 6 );
		if ( m_pwFilter ) { iY += FontHeight( MX_F_NORMAL ) + Scale( 10 ) + Scale( 6 ); }
		return iY;
	}

	/**
	 * Gets the top of the rows.
	 *
	 * \return Returns the top.
	 **/
	int CDisasmTablePanel::ListTop() const {
		return HeaderTop() + FontHeight( MX_F_SMALL ) + Scale( 10 );
	}

	/**
	 * Gets the height of a row.
	 *
	 * \return Returns the height.
	 **/
	int CDisasmTablePanel::RowHeight() {
		return std::max( FontHeight( MX_F_MONO ), FontHeight( MX_F_NORMAL ) ) + Scale( 6 );
	}

	/**
	 * Gets the number of rows that fit.
	 *
	 * \return Returns the number of rows.
	 **/
	size_t CDisasmTablePanel::PageRows() const {
		return size_t( std::max( (int( ClientRect().Height() ) - ListTop()) / std::max( RowHeight(), 1 ), 1 ) );
	}

	/**
	 * Gets the left edges of the columns.
	 *
	 * \param _vX Receives the left edge of each column, then the right edge of the last.
	 **/
	void CDisasmTablePanel::ColumnEdges( std::vector<int> &_vX ) const {
		_vX.clear();
		const int iLeft = Scale( 10 ), iRight = std::max( int( ClientRect().Width() ) - Scale( 8 ), iLeft + Scale( 40 ) );
		int iTotal = 0;
		for ( const auto & cCol : m_vColumns ) { iTotal += std::max( cCol.iWeight, 1 ); }
		if ( !iTotal ) { return; }
		int iX = iLeft, iSum = 0;
		for ( const auto & cCol : m_vColumns ) {
			_vX.push_back( iX );
			iSum += std::max( cCol.iWeight, 1 );
			iX = iLeft + ::MulDiv( iRight - iLeft, iSum, iTotal );
		}
		_vX.push_back( iRight );
	}

	/**
	 * Gets the row at a point.
	 *
	 * \param _iY The vertical position.
	 * \return Returns the index in m_vShown, or SIZE_MAX.
	 **/
	size_t CDisasmTablePanel::RowAt( int _iY ) const {
		if ( _iY < ListTop() ) { return SIZE_MAX; }
		const size_t sIdx = m_sTop + size_t( (_iY - ListTop()) / std::max( RowHeight(), 1 ) );
		return sIdx < m_vShown.size() ? sIdx : SIZE_MAX;
	}

	/**
	 * Selects a row and scrolls to it.
	 *
	 * \param _sRow The index in m_vShown.
	 **/
	void CDisasmTablePanel::Select( size_t _sRow ) {
		if ( m_vShown.empty() ) { return; }
		m_sSel = std::min( _sRow, m_vShown.size() - 1 );
		const size_t sPage = PageRows();
		if ( m_sSel < m_sTop ) { m_sTop = m_sSel; }
		else if ( m_sSel >= m_sTop + sPage ) { m_sTop = m_sSel - sPage + 1; }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Goes to a row (or tells the owner it was chosen).
	 *
	 * \param _sRow The index in m_vShown.
	 **/
	void CDisasmTablePanel::ActivateRow( size_t _sRow ) {
		if ( _sRow >= m_vShown.size() ) { return; }
		const MX_ROW rRow = m_vRows[m_vShown[_sRow]];
		if ( m_fActivated ) {
			m_fActivated( rRow );
			return;
		}
		if ( !m_pdvhHost ) { return; }
		if ( rRow.bNowhere ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		const size_t sSpace = rRow.sSpace == SIZE_MAX ? m_pdvhHost->DisasmDocument().SpaceIndex() : rRow.sSpace;
		m_pdvhHost->NavigateTo( sSpace, rRow.ui32Bank, rRow.ui64Address );
	}

	/**
	 * Copies the selected row (or every row shown) to the clipboard, with tabs between columns.
	 *
	 * \param _bAll True to copy every row shown.
	 **/
	void CDisasmTablePanel::CopyRows( bool _bAll ) {
		try {
			CSecureWString swsText;
			auto fRow = [&]( const MX_ROW &_rRow ) {
				for ( size_t C = 0; C < _rRow.vCells.size(); ++C ) {
					if ( C ) { swsText.push_back( L'\t' ); }
					swsText += _rRow.vCells[C];
				}
				swsText.push_back( L'\r' );
				swsText.push_back( L'\n' );
			};
			if ( _bAll ) {
				for ( size_t I : m_vShown ) { fRow( m_vRows[I] ); }
			}
			else if ( m_sSel < m_vShown.size() ) { fRow( m_vRows[m_vShown[m_sSel]] ); }
			if ( !swsText.empty() ) { CopyText( Wnd(), swsText ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Updates the scroll bar.
	 **/
	void CDisasmTablePanel::UpdateScroll() {
		if ( !Wnd() ) { return; }
		const size_t sPage = PageRows();
		const size_t sMax = m_vShown.size() > sPage ? m_vShown.size() - sPage : 0;
		m_sTop = std::min( m_sTop, sMax );
		SCROLLINFO siInfo = { sizeof( siInfo ) };
		siInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		siInfo.nMin = 0;
		siInfo.nMax = int( std::min<size_t>( m_vShown.size() ? m_vShown.size() - 1 : 0, 0x7FFFFFF0 ) );
		siInfo.nPage = UINT( sPage );
		siInfo.nPos = int( std::min<size_t>( m_sTop, 0x7FFFFFF0 ) );
		::SetScrollInfo( Wnd(), SB_VERT, &siInfo, TRUE );
	}

	/**
	 * Places the filter box.
	 **/
	void CDisasmTablePanel::LayOut() {
		if ( !m_pwFilter || !m_pwFilter->Wnd() || !Wnd() ) { return; }
		const int iY = Scale( 8 ) + FontHeight( MX_F_BOLD ) + Scale( 3 ) + FontHeight( MX_F_SMALL ) + Scale( 6 );
		::SetWindowPos( m_pwFilter->Wnd(), NULL, Scale( 8 ), iY, std::max<int>( int( ClientRect().Width() ) - Scale( 16 ), Scale( 40 ) ), FontHeight( MX_F_NORMAL ) + Scale( 10 ), SWP_NOZORDER | SWP_NOACTIVATE );
	}

	/**
	 * Compares two cells of a column for sorting.
	 *
	 * \param _rL The left row.
	 * \param _rR The right row.
	 * \param _sColumn The column.
	 * \return Returns a negative number, 0, or a positive number.
	 **/
	int CDisasmTablePanel::CompareCells( const MX_ROW &_rL, const MX_ROW &_rR, size_t _sColumn ) const {
		if ( _sColumn < m_vColumns.size() && m_vColumns[_sColumn].bNumeric && _sColumn < _rL.vKeys.size() && _sColumn < _rR.vKeys.size() ) {
			if ( _rL.vKeys[_sColumn] != _rR.vKeys[_sColumn] ) { return _rL.vKeys[_sColumn] < _rR.vKeys[_sColumn] ? -1 : 1; }
			return 0;
		}
		static const std::wstring wsEmpty;
		const std::wstring & wsL = _sColumn < _rL.vCells.size() ? _rL.vCells[_sColumn] : wsEmpty;
		const std::wstring & wsR = _sColumn < _rR.vCells.size() ? _rR.vCells[_sColumn] : wsEmpty;
		return CompareText( wsL, wsR );
	}

	/**
	 * Draws the table.
	 *
	 * \param _hDc The device context.
	 * \param _rClient The client rectangle.
	 **/
	void CDisasmTablePanel::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iW = int( _rClient.Width() );
		::SetBkMode( _hDc, TRANSPARENT );
		if ( m_ui8Kind != MX_TK_JUMP ) {
			LSW_RECT rHead = _rClient;
			rHead.left = Scale( 10 );
			rHead.right = iW - Scale( 10 );
			rHead.top = Scale( 8 );
			rHead.bottom = rHead.top + FontHeight( MX_F_BOLD );
			Text( _hDc, m_swsHeading.c_str(), rHead, MX_F_BOLD, cColors.crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			rHead.top = rHead.bottom + Scale( 3 );
			rHead.bottom = rHead.top + FontHeight( MX_F_SMALL );
			std::wstring wsSummary = m_swsSummary;
			if ( m_vShown.size() != m_vRows.size() && !m_vRows.empty() ) {
				wsSummary.append( 2, L' ' );
				wsSummary.push_back( wchar_t( 0x00B7 ) );
				wsSummary.append( 2, L' ' );
				wsSummary += std::to_wstring( m_vShown.size() );
				wsSummary += CSecureWString( _DEC_WS_7F71CE15__shown );
			}
			Text( _hDc, wsSummary.c_str(), rHead, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}
		std::vector<int> vX;
		ColumnEdges( vX );
		LSW_RECT rCols = _rClient;
		rCols.top = HeaderTop();
		rCols.bottom = ListTop() - Scale( 2 );
		::FillRect( _hDc, &rCols, lsw::CBase::BrushCache().Brush( cColors.crPanel ) );
		for ( size_t C = 0; C < m_vColumns.size() && C + 1 < vX.size(); ++C ) {
			LSW_RECT rCol = rCols;
			rCol.left = vX[C];
			rCol.right = vX[C+1] - Scale( 6 );
			std::wstring wsTitle = m_vColumns[C].swsTitle;
			if ( C == m_sSortColumn ) {
				wsTitle.push_back( L' ' );
				wsTitle.push_back( m_bSortDown ? wchar_t( 0x25BC ) : wchar_t( 0x25B2 ) );
			}
			Text( _hDc, wsTitle.c_str(), rCol, MX_F_SMALL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
		}
		if ( m_vShown.empty() ) {
			LSW_RECT rText = _rClient;
			rText.left = Scale( 12 );
			rText.top = ListTop() + Scale( 4 );
			rText.bottom = rText.top + RowHeight();
			Text( _hDc, (m_vRows.empty() ? m_swsEmpty : CSecureWString( _DEC_WS_FDB8ED9D_Nothing_matches_the_filter_ )).c_str(), rText, MX_F_NORMAL, cColors.crSubtle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
			return;
		}
		const int iRh = RowHeight();
		for ( size_t I = m_sTop; I < m_vShown.size(); ++I ) {
			const int iY = ListTop() + int( I - m_sTop ) * iRh;
			if ( iY >= int( _rClient.bottom ) ) { break; }
			const MX_ROW & rItem = m_vRows[m_vShown[I]];
			LSW_RECT rRow;
			rRow.left = Scale( 4 );
			rRow.right = iW - Scale( 4 );
			rRow.top = iY;
			rRow.bottom = iY + iRh;
			if ( I == m_sSel ) { FillRoundRect( _hDc, rRow, Scale( 4 ), m_bFocused || m_ui8Kind == MX_TK_JUMP ? cColors.crSelected : Blend( cColors.crBack, cColors.crSelected, 0.55 ), cColors.crSelected, false ); }
			else if ( I == m_sHot ) { FillRoundRect( _hDc, rRow, Scale( 4 ), cColors.crHover, cColors.crHover, false ); }
			for ( size_t C = 0; C < rItem.vCells.size() && C < m_vColumns.size() && C + 1 < vX.size(); ++C ) {
				LSW_RECT rCell = rRow;
				rCell.left = vX[C];
				rCell.right = vX[C+1] - Scale( 6 );
				COLORREF crText = cColors.crText;
				if ( C == 0 && rItem.ui8Tint ) { crText = LabelColor(); }
				else if ( rItem.bText ) { crText = cColors.crAccent; }
				else if ( m_vColumns[C].bNumeric && m_vColumns[C].bMono ) { crText = cColors.crSubtle; }
				Text( _hDc, rItem.vCells[C].c_str(), rCell, m_vColumns[C].bMono ? MX_F_MONO : MX_F_NORMAL, crText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
			}
		}
	}

	/**
	 * Handles WM_SIZE.
	 *
	 * \param _wParam The type of resizing.
	 * \param _lWidth The new width.
	 * \param _lHeight The new height.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		LayOut();
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND from the filter box.
	 *
	 * \param _wCtrlCode The notification code.
	 * \param _wId The ID of the control.
	 * \param _pwSrc The control.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( _wId == MX_CI_FILTER && _wCtrlCode == EN_CHANGE ) {
			m_sTop = 0;
			Arrange( true );
			return LSW_H_HANDLED;
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_VSCROLL.
	 *
	 * \param _uScrollPos The position.
	 * \param _uScrollType The request.
	 * \param _pwWidget The scroll bar control, or nullptr.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::VScroll( USHORT /*_uScrollPos*/, USHORT _uScrollType, CWidget * _pwWidget ) {
		if ( _pwWidget ) { return LSW_H_CONTINUE; }
		const size_t sPage = PageRows();
		switch ( _uScrollType ) {
			case SB_LINEUP : { m_sTop = m_sTop ? m_sTop - 1 : 0; break; }
			case SB_LINEDOWN : { ++m_sTop; break; }
			case SB_PAGEUP : { m_sTop = m_sTop > sPage ? m_sTop - sPage : 0; break; }
			case SB_PAGEDOWN : { m_sTop += sPage; break; }
			case SB_TOP : { m_sTop = 0; break; }
			case SB_BOTTOM : { m_sTop = m_vShown.size(); break; }
			case SB_THUMBTRACK : {}
			case SB_THUMBPOSITION : {
				SCROLLINFO siInfo = { sizeof( siInfo ) };
				siInfo.fMask = SIF_TRACKPOS;
				if ( ::GetScrollInfo( Wnd(), SB_VERT, &siInfo ) ) { m_sTop = size_t( std::max( siInfo.nTrackPos, 0 ) ); }
				break;
			}
			default : { return LSW_H_HANDLED; }
		}
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEWHEEL.
	 *
	 * \param _dwVirtKeys The keys and the wheel delta.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::MouseWheel( DWORD _dwVirtKeys, const POINTS &/*_pCursorPos*/ ) {
		const int iMove = ::MulDiv( -GET_WHEEL_DELTA_WPARAM( _dwVirtKeys ), 3, WHEEL_DELTA );
		if ( iMove < 0 ) { m_sTop = m_sTop > size_t( -iMove ) ? m_sTop - size_t( -iMove ) : 0; }
		else { m_sTop += size_t( iMove ); }
		UpdateScroll();
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDOWN.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::LButtonDown( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		if ( m_ui8Kind != MX_TK_JUMP ) { ::SetFocus( Wnd() ); }
		if ( _pCursorPos.y >= HeaderTop() && _pCursorPos.y < ListTop() && m_ui8Kind != MX_TK_JUMP ) {
			std::vector<int> vX;
			ColumnEdges( vX );
			for ( size_t C = 0; C + 1 < vX.size(); ++C ) {
				if ( _pCursorPos.x >= vX[C] && _pCursorPos.x < vX[C+1] ) {
					if ( m_sSortColumn == C ) { m_bSortDown = !m_bSortDown; }
					else {
						m_sSortColumn = C;
						m_bSortDown = false;
					}
					Arrange( true );
					if ( m_sSel != SIZE_MAX ) { Select( m_sSel ); }
					break;
				}
			}
			return LSW_H_HANDLED;
		}
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != SIZE_MAX ) { m_sSel = sIdx; }
		::InvalidateRect( Wnd(), NULL, FALSE );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_LBUTTONDBLCLK.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::LButtonDblClk( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != SIZE_MAX ) {
			m_sSel = sIdx;
			ActivateRow( sIdx );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSEMOVE.
	 *
	 * \param _dwVirtKeys The keys.
	 * \param _pCursorPos The cursor.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::MouseMove( DWORD /*_dwVirtKeys*/, const POINTS &_pCursorPos ) {
		TrackMouse();
		const size_t sIdx = RowAt( _pCursorPos.y );
		if ( sIdx != m_sHot ) {
			m_sHot = sIdx;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOUSELEAVE.
	 *
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::MouseLeave() {
		CPeControl::MouseLeave();
		if ( m_sHot != SIZE_MAX ) {
			m_sHot = SIZE_MAX;
			::InvalidateRect( Wnd(), NULL, FALSE );
		}
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_KEYDOWN.
	 *
	 * \param _uiKeyCode The key.
	 * \param _uiFlags The flags.
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::KeyDown( UINT _uiKeyCode, UINT /*_uiFlags*/ ) {
		const bool bCtrl = ::GetKeyState( VK_CONTROL ) < 0;
		if ( bCtrl && _uiKeyCode == 'C' ) {
			CopyRows( ::GetKeyState( VK_SHIFT ) < 0 );
			return LSW_H_HANDLED;
		}
		if ( bCtrl && _uiKeyCode == 'F' && m_pwFilter ) {
			FocusFilter();
			return LSW_H_HANDLED;
		}
		if ( m_vShown.empty() ) { return LSW_H_CONTINUE; }
		if ( m_ui8Kind == MX_TK_PATCHES && _uiKeyCode == VK_DELETE && m_sSel < m_vShown.size() && m_pdvhHost ) {
			const uint32_t ui32Id = m_vRows[m_vShown[m_sSel]].ui32Id;
			m_pdvhHost->RevertPatches( std::vector<uint32_t>( 1, ui32Id ) );
			return LSW_H_HANDLED;
		}
		const size_t sSel = m_sSel == SIZE_MAX ? 0 : m_sSel;
		const size_t sPage = PageRows();
		switch ( _uiKeyCode ) {
			case VK_UP : { Select( m_sSel == SIZE_MAX ? 0 : (sSel ? sSel - 1 : 0) ); return LSW_H_HANDLED; }
			case VK_DOWN : { Select( m_sSel == SIZE_MAX ? 0 : sSel + 1 ); return LSW_H_HANDLED; }
			case VK_PRIOR : { Select( sSel > sPage ? sSel - sPage : 0 ); return LSW_H_HANDLED; }
			case VK_NEXT : { Select( sSel + sPage ); return LSW_H_HANDLED; }
			case VK_HOME : {
				if ( m_ui8Kind == MX_TK_JUMP ) { return LSW_H_CONTINUE; }
				Select( 0 );
				return LSW_H_HANDLED;
			}
			case VK_END : {
				if ( m_ui8Kind == MX_TK_JUMP ) { return LSW_H_CONTINUE; }
				Select( m_vShown.size() - 1 );
				return LSW_H_HANDLED;
			}
			case VK_RETURN : {
				ActivateRow( sSel );
				return LSW_H_HANDLED;
			}
			default : { return LSW_H_CONTINUE; }
		}
	}

	/**
	 * Passes the keys that move through a list from an edit box to the table.
	 *
	 * \param _hWnd The window.
	 * \param _uMsg The message.
	 * \param _wParam The first parameter.
	 * \param _lParam The second parameter.
	 * \param _uIdSubclass The subclass ID.
	 * \param _dwRefData The CDisasmTablePanel.
	 * \return Returns the result of the message.
	 **/
	LRESULT CALLBACK CDisasmTablePanel::ForwardProc( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam, UINT_PTR _uIdSubclass, DWORD_PTR _dwRefData ) {
		CDisasmTablePanel * pdtpThis = reinterpret_cast<CDisasmTablePanel *>(_dwRefData);
		const bool bOwnFilter = pdtpThis && pdtpThis->m_pwFilter && pdtpThis->m_pwFilter->Wnd() == _hWnd;
		switch ( _uMsg ) {
			case WM_GETDLGCODE : {
				if ( bOwnFilter && (_wParam == VK_RETURN || _wParam == VK_ESCAPE) ) { return DLGC_WANTALLKEYS | ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam ); }
				break;
			}
			case WM_KEYDOWN : {
				if ( !pdtpThis || !pdtpThis->Wnd() ) { break; }
				if ( _wParam == VK_UP || _wParam == VK_DOWN || _wParam == VK_PRIOR || _wParam == VK_NEXT ) {
					pdtpThis->KeyDown( UINT( _wParam ), 0 );
					return 0;
				}
				if ( bOwnFilter && _wParam == VK_RETURN ) {
					pdtpThis->ActivateRow( pdtpThis->m_sSel == SIZE_MAX ? 0 : pdtpThis->m_sSel );
					return 0;
				}
				if ( bOwnFilter && _wParam == VK_ESCAPE ) {
					if ( ::GetWindowTextLengthW( _hWnd ) ) { ::SetWindowTextW( _hWnd, CSecureWString().c_str() ); }
					else if ( pdtpThis->m_pdvhHost ) { pdtpThis->m_pdvhHost->FocusListing(); }
					return 0;
				}
				break;
			}
			case WM_CHAR : {
				if ( bOwnFilter && (_wParam == L'\r' || _wParam == 0x1B) ) { return 0; }
				break;
			}
			case WM_NCDESTROY : {
				::RemoveWindowSubclass( _hWnd, ForwardProc, _uIdSubclass );
				break;
			}
			default : {}
		}
		return ::DefSubclassProc( _hWnd, _uMsg, _wParam, _lParam );
	}

	/**
	 * Handles WM_CONTEXTMENU (the Patches pane).
	 *
	 * \param _pwControl The control.
	 * \param _iX The horizontal position in screen coordinates (-1 for the keyboard).
	 * \param _iY The vertical position in screen coordinates (-1 for the keyboard).
	 * \return Returns a LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CDisasmTablePanel::ContextMenu( CWidget * /*_pwControl*/, INT _iX, INT _iY ) {
		if ( m_ui8Kind != MX_TK_PATCHES || !m_pdvhHost ) { return LSW_H_CONTINUE; }
		if ( _iX == -1 && _iY == -1 ) {
			const size_t sRow = (m_sSel != SIZE_MAX && m_sSel >= m_sTop) ? m_sSel - m_sTop : 0;
			POINT pPt = { Scale( 40 ), ListTop() + int( sRow + 1 ) * RowHeight() };
			::ClientToScreen( Wnd(), &pPt );
			_iX = pPt.x;
			_iY = pPt.y;
		}
		else {
			POINT pPt = { _iX, _iY };
			::ScreenToClient( Wnd(), &pPt );
			const size_t sHit = RowAt( pPt.y );
			if ( sHit != SIZE_MAX ) { Select( sHit ); }
		}
		HMENU hMenu = ::CreatePopupMenu();
		if ( !hMenu ) { return LSW_H_HANDLED; }
		try {
			const bool bRow = m_sSel < m_vShown.size();
			const bool bGo = bRow && !m_vRows[m_vShown[m_sSel]].bNowhere;
			auto fItem = [&]( UINT _uiId, const CSecureWString &_swsText, const std::wstring &_wsKey, bool _bEnabled ) {
				std::wstring wsText = _swsText;
				if ( !_wsKey.empty() ) {
					wsText.push_back( L'\t' );
					wsText += _wsKey;
				}
				::AppendMenuW( hMenu, MF_STRING | (_bEnabled ? MF_ENABLED : MF_GRAYED), _uiId, wsText.c_str() );
			};
			ACCEL aEnter = { FVIRTKEY, VK_RETURN, 0 };
			ACCEL aDelete = { FVIRTKEY, VK_DELETE, 0 };
			ACCEL aCopy = { BYTE( FVIRTKEY | FCONTROL ), 'C', 0 };
			fItem( MX_PC_GO, _DEC_WS_D23686FD__Go_To, CHelpers::AccelToPrintable( aEnter, true ), bGo );
			fItem( MX_PC_REVERT, _DEC_WS_6BBCDAC3__Revert, CHelpers::AccelToPrintable( aDelete, true ), bRow );
			fItem( MX_PC_REVERT_ALL, _DEC_WS_A378393E_Revert__All___, std::wstring(), !m_vRows.empty() );
			::AppendMenuW( hMenu, MF_SEPARATOR, 0, NULL );
			fItem( MX_PC_COPY, _DEC_WS_446FE619__Copy, CHelpers::AccelToPrintable( aCopy, true ), bRow );
			fItem( MX_PC_COPY_ALL, _DEC_WS_9B7D368F_Copy_A_ll, std::wstring(), !m_vShown.empty() );
			const UINT uiCmd = UINT( ::TrackPopupMenu( hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, _iX, _iY, 0, Wnd(), NULL ) );
			::DestroyMenu( hMenu );
			hMenu = NULL;
			switch ( uiCmd ) {
				case MX_PC_GO : { ActivateRow( m_sSel ); break; }
				case MX_PC_REVERT : {
					if ( m_sSel < m_vShown.size() ) { m_pdvhHost->RevertPatches( std::vector<uint32_t>( 1, m_vRows[m_vShown[m_sSel]].ui32Id ) ); }
					break;
				}
				case MX_PC_REVERT_ALL : { m_pdvhHost->RunCommand( CDisassemblerLayout::MX_M_EDIT_REVERT_ALL ); break; }
				case MX_PC_COPY : { CopyRows( false ); break; }
				case MX_PC_COPY_ALL : { CopyRows( true ); break; }
				default : {}
			}
		}
		catch ( ... ) {}
		if ( hMenu ) { ::DestroyMenu( hMenu ); }
		return LSW_H_HANDLED;
	}

}	// namespace mx
