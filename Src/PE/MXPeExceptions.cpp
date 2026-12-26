#include "MXPeExceptions.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>
#include <set>

namespace mx {

	namespace {

		uint32_t														Le32( const uint8_t * _pui8Data ) {
			return uint32_t( _pui8Data[0] ) | (uint32_t( _pui8Data[1] ) << 8) | (uint32_t( _pui8Data[2] ) << 16) | (uint32_t( _pui8Data[3] ) << 24);
		}

		uint16_t														Le16( const uint8_t * _pui8Data ) {
			return uint16_t( _pui8Data[0] | (_pui8Data[1] << 8) );
		}

	}

	/**
	 * Reads and validates the exception directory.
	 *
	 * \param _poPe The PE file, which must remain valid while the object is used.
	 * \return Returns true if the directory exists.
	 **/
	bool CPeExceptions::Load( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vEntries.clear();
		m_vUnwinds.clear();
		m_mUnwindByRva.clear();
		m_vByBegin.clear();
		m_mSymbols.clear();
		for ( auto & aCheck : m_cChecks ) { aCheck = MX_CHECK(); }
		m_bLimited = false;
		m_vSections = _poPe.Sections();
		m_ui16Machine = _poPe.CoffHeader().Machine;
		m_bIs64 = _poPe.Is64() != FALSE;
		m_ui32SizeOfImage = _poPe.SizeOfImage();
		m_ui64ImageBase = _poPe.ImageBase();
		switch ( m_ui16Machine ) {
			case 0x8664 : { m_ui32Arch = MX_A_AMD64; break; }
			case 0xAA64 : {}		MX_FALLTHROUGH
			case 0xA641 : {}		MX_FALLTHROUGH
			case 0xA64E : { m_ui32Arch = MX_A_ARM64; break; }
			case 0x01C4 : { m_ui32Arch = MX_A_ARM; break; }
			case 0x014C : { m_ui32Arch = MX_A_IA32; break; }
			default : { m_ui32Arch = MX_A_OTHER; }
		}
		for ( auto & aEntry : _poPe.ExportEntries() ) {
			if ( !aEntry.bRead || aEntry.bForwarder || !aEntry.ui32Rva || aEntry.vNames.empty() ) { continue; }
			const uint32_t ui32Name = aEntry.vNames[0];
			const uint32_t ui32Rva = m_ui32Arch == MX_A_ARM ? (aEntry.ui32Rva & ~1U) : aEntry.ui32Rva;
			if ( ui32Name < _poPe.ExportNames().size() && _poPe.ExportNames()[ui32Name].bNameRead && !m_mSymbols.count( ui32Rva ) ) {
				m_mSymbols[ui32Rva] = _poPe.ExportNames()[ui32Name].sName;
			}
		}
		m_ui32DirRva = m_ui32DirSize = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION ) {
			m_ui32DirRva = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION].VirtualAddress;
			m_ui32DirSize = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION].Size;
		}
		m_bPresent = m_ui32DirRva != 0 && m_ui32DirSize != 0;
		m_bDirFile = m_bPresent && _poPe.RvaToFileOffset( m_ui32DirRva, m_ui64DirOffset );
		m_sDirSection = m_bPresent ? SectionForRva( m_ui32DirRva ) : SIZE_MAX;
		if ( !m_bPresent ) { return false; }
		const uint32_t ui32RecSize = RecordSize();
		if ( !ui32RecSize ) {
			SetCheck( MX_C_DIRECTORY_BOUNDS, MX_R_INFO, 0, _DEC_WS_92F7B683_The_exception_directory_is_present__but_there_is_no_decoder_for_this_machine_ );
			return true;
		}
		if ( m_ui32SizeOfImage && uint64_t( m_ui32DirRva ) + m_ui32DirSize > m_ui32SizeOfImage ) {
			SetCheck( MX_C_DIRECTORY_BOUNDS, MX_R_FAIL, 1, _DEC_WS_F5DDAC64_The_directory_extends_beyond_SizeOfImage_ );
		}
		else { SetCheck( MX_C_DIRECTORY_BOUNDS, MX_R_PASS, 0, _DEC_WS_A2217AB7_The_directory_lies_inside_the_image_ ); }
		if ( m_ui32DirSize % ui32RecSize ) {
			SetCheck( MX_C_RECORD_SIZE, MX_R_WARNING, 1, _DEC_WS_7A4FDD02_The_directory_size__ + Dec( m_ui32DirSize ) + _DEC_WS_8845D9F0___is_not_a_multiple_of_the_ + Dec( ui32RecSize ) + _DEC_WS_F8ACA5E1__byte_record_size_ );
		}
		else { SetCheck( MX_C_RECORD_SIZE, MX_R_PASS, 0, _DEC_WS_7FEE9563_The_directory_size_is_a_multiple_of_ + Dec( ui32RecSize ) + _DEC_WS_91AAD3F7__bytes_ ); }

		const size_t sCount = m_ui32DirSize / ui32RecSize;
		size_t sTruncated = 0;
		m_vEntries.reserve( std::min( sCount, MX_MAX_ENTRIES ) );
		for ( size_t I = 0; I < sCount; ++I ) {
			if ( m_vEntries.size() >= MX_MAX_ENTRIES ) {
				m_bLimited = true;
				break;
			}
			MX_ENTRY eEntry;
			eEntry.ui32Index = uint32_t( I );
			eEntry.ui32RecordRva = uint32_t( m_ui32DirRva + I * ui32RecSize );
			eEntry.bRecordFile = _poPe.RvaToFileOffset( eEntry.ui32RecordRva, eEntry.ui64RecordOffset );
			if ( !Read( eEntry.ui32RecordRva, eEntry.ui8Record, ui32RecSize ) ) {
				sTruncated = sCount - I;
				break;
			}
			eEntry.ui32Begin = Le32( eEntry.ui8Record );
			if ( m_ui32Arch == MX_A_AMD64 ) {
				eEntry.ui32End = Le32( eEntry.ui8Record + 4 );
				eEntry.ui32UnwindField = Le32( eEntry.ui8Record + 8 );
				eEntry.ui32UnwindRva = eEntry.ui32UnwindField;
				if ( eEntry.ui32UnwindRva & 1 ) {
					eEntry.bIndirect = true;
					uint32_t ui32Target = 0;
					if ( Read32( (eEntry.ui32UnwindRva & ~1U) + 8, ui32Target ) && !(ui32Target & 1) ) { eEntry.ui32UnwindRva = ui32Target; }
					else { eEntry.ui32UnwindRva = 0; }
				}
				if ( eEntry.ui32UnwindRva ) {
					eEntry.sUnwind = UnwindAt( eEntry.ui32UnwindRva );
					eEntry.ui8Flags = m_vUnwinds[eEntry.sUnwind].ui8Flags;
				}
				else { eEntry.ui32Problems |= MX_P_BAD_UNWIND_ADDRESS; }
			}
			else {
				const uint32_t ui32Scale = m_ui32Arch == MX_A_ARM64 ? 4 : 2;
				if ( m_ui32Arch == MX_A_ARM ) {
					if ( !(eEntry.ui32Begin & 1) ) { eEntry.ui32Problems |= MX_P_BAD_RANGE; }
					eEntry.ui32Begin &= ~1U;
				}
				eEntry.ui32UnwindField = Le32( eEntry.ui8Record + 4 );
				eEntry.ui32PackedFlag = eEntry.ui32UnwindField & 3;
				if ( eEntry.ui32PackedFlag == 0 ) {
					eEntry.ui32UnwindRva = eEntry.ui32UnwindField;
					if ( eEntry.ui32UnwindRva ) {
						eEntry.sUnwind = UnwindAt( eEntry.ui32UnwindRva );
						eEntry.ui8Flags = m_vUnwinds[eEntry.sUnwind].ui8Flags;
						eEntry.ui32End = eEntry.ui32Begin + m_vUnwinds[eEntry.sUnwind].ui32FunctionLength;
					}
					else {
						eEntry.ui32Problems |= MX_P_BAD_UNWIND_ADDRESS;
						eEntry.ui32End = eEntry.ui32Begin;
					}
				}
				else {
					eEntry.bPacked = true;
					eEntry.ui32End = eEntry.ui32Begin + ((eEntry.ui32UnwindField >> 2) & 0x7FF) * ui32Scale;
					if ( eEntry.ui32PackedFlag == 3 ) { eEntry.ui32Problems |= MX_P_FLAGS; }
					DecodePacked( eEntry );
				}
			}
			eEntry.sSection = SectionForRva( eEntry.ui32Begin );
			eEntry.sSymbol = SymbolForRva( eEntry.ui32Begin );
			m_vEntries.push_back( std::move( eEntry ) );
		}
		if ( sTruncated ) { SetCheck( MX_C_TRUNCATED_RECORDS, MX_R_FAIL, sTruncated, Dec( sTruncated ) + _DEC_WS_5CB76179__records_could_not_be_read_from_the_file_ ); }
		else { SetCheck( MX_C_TRUNCATED_RECORDS, MX_R_PASS, 0, _DEC_WS_3E5465A8_Every_record_was_read_ ); }
		if ( m_bLimited ) { SetCheck( MX_C_TRUNCATED_RECORDS, MX_R_WARNING, sCount - m_vEntries.size(), _DEC_WS_474C7CFB_Only_the_first_ + Dec( MX_MAX_ENTRIES ) + _DEC_WS_88C943BC__records_were_read_ ); }
		Validate();
		return true;
	}

	/**
	 * Gets the size of a runtime-function record.
	 *
	 * \return Returns 12 for AMD64, 8 for ARM64 and ARM, or 0.
	 **/
	uint32_t CPeExceptions::RecordSize() const {
		switch ( m_ui32Arch ) {
			case MX_A_AMD64 : { return 12; }
			case MX_A_ARM64 : {}	MX_FALLTHROUGH
			case MX_A_ARM : { return 8; }
			default : { return 0; }
		}
	}

	/**
	 * Gets the name of the architecture.
	 *
	 * \return Returns the name (such as AMD64).
	 **/
	std::wstring CPeExceptions::ArchName() const {
		switch ( m_ui32Arch ) {
			case MX_A_AMD64 : { return _DEC_WS_15F446D8_AMD64; }
			case MX_A_ARM64 : { return m_ui16Machine == 0xA641 ? _DEC_WS_0ACCD5EC_ARM64EC : (m_ui16Machine == 0xA64E ? _DEC_WS_A017D732_ARM64X : _DEC_WS_125F3A9E_ARM64); }
			case MX_A_ARM : { return _DEC_WS_89874BAA_ARM__Thumb_2_; }
			case MX_A_IA32 : { return _DEC_WS_BC40137E_IA_32; }
			default : { return _DEC_WS_FADAEFF5_Machine_ + Hex( m_ui16Machine, 4 ); }
		}
	}

	/**
	 * Gets the name of the record format.
	 *
	 * \return Returns the name (such as RUNTIME_FUNCTION).
	 **/
	std::wstring CPeExceptions::FormatName() const {
		switch ( m_ui32Arch ) {
			case MX_A_AMD64 : { return _DEC_WS_519CCDAF_RUNTIME_FUNCTION; }
			case MX_A_ARM64 : { return _DEC_WS_4CC232B9_ARM64_RUNTIME_FUNCTION; }
			case MX_A_ARM : { return _DEC_WS_0D202723_ARM_RUNTIME_FUNCTION; }
			default : { return _DEC_WS_6A1D839F_No_decoder; }
		}
	}

	/**
	 * Finds the entry whose range contains an RVA.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the index of the entry, or SIZE_MAX.
	 **/
	size_t CPeExceptions::FindByRva( uint32_t _ui32Rva ) const {
		auto aIt = std::upper_bound( m_vByBegin.begin(), m_vByBegin.end(), _ui32Rva, [this]( uint32_t _ui32V, size_t _sIdx ) { return _ui32V < m_vEntries[_sIdx].ui32Begin; } );
		while ( aIt != m_vByBegin.begin() ) {
			--aIt;
			const MX_ENTRY & eEntry = m_vEntries[*aIt];
			if ( _ui32Rva >= eEntry.ui32Begin && _ui32Rva < eEntry.ui32End ) { return *aIt; }
			if ( m_vEntries[*aIt].ui32Begin + 0x100000 < _ui32Rva ) { break; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds the entry that begins at an RVA.
	 *
	 * \param _ui32Begin The RVA.
	 * \return Returns the index of the entry, or SIZE_MAX.
	 **/
	size_t CPeExceptions::FindByBegin( uint32_t _ui32Begin ) const {
		auto aIt = std::lower_bound( m_vByBegin.begin(), m_vByBegin.end(), _ui32Begin, [this]( size_t _sIdx, uint32_t _ui32V ) { return m_vEntries[_sIdx].ui32Begin < _ui32V; } );
		if ( aIt != m_vByBegin.end() && m_vEntries[*aIt].ui32Begin == _ui32Begin ) { return *aIt; }
		return SIZE_MAX;
	}

	/**
	 * Gets the entries that use an unwind record.
	 *
	 * \param _sUnwind The unwind record.
	 * \return Returns the entries.
	 **/
	std::vector<size_t> CPeExceptions::EntriesForUnwind( size_t _sUnwind ) const {
		std::vector<size_t> vRet;
		if ( _sUnwind == SIZE_MAX ) { return vRet; }
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].sUnwind == _sUnwind ) { vRet.push_back( I ); }
		}
		return vRet;
	}

	/**
	 * Finds the name of an RVA (exports).
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the name, or an empty string.
	 **/
	std::string CPeExceptions::SymbolForRva( uint32_t _ui32Rva ) const {
		auto aIt = m_mSymbols.find( _ui32Rva );
		return aIt == m_mSymbols.end() ? std::string() : aIt->second;
	}

	/**
	 * Finds the section that holds an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the section index, or SIZE_MAX.
	 **/
	size_t CPeExceptions::SectionForRva( uint64_t _ui64Rva ) const {
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const uint64_t ui64Size = std::max<uint64_t>( m_vSections[I].Misc.VirtualSize, m_vSections[I].SizeOfRawData );
			if ( _ui64Rva >= m_vSections[I].VirtualAddress && _ui64Rva - m_vSections[I].VirtualAddress < ui64Size ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section index.
	 * \return Returns the name, or an empty string.
	 **/
	std::wstring CPeExceptions::SectionName( size_t _sSection ) const {
		std::wstring wsRet;
		if ( _sSection >= m_vSections.size() ) { return wsRet; }
		for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && m_vSections[_sSection].Name[I]; ++I ) {
			const uint8_t ui8Char = m_vSections[_sSection].Name[I];
			wsRet.push_back( (ui8Char >= 0x20 && ui8Char < 0x7F) ? wchar_t( ui8Char ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

	/**
	 * Determines whether a section is executable.
	 *
	 * \param _sSection The section index.
	 * \return Returns true for code sections.
	 **/
	bool CPeExceptions::SectionIsCode( size_t _sSection ) const {
		return _sSection < m_vSections.size() && (m_vSections[_sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0;
	}

	/**
	 * Gets the name of an AMD64 general-purpose register.
	 *
	 * \param _ui32Reg The register number (0-15).
	 * \return Returns the name.
	 **/
	std::wstring CPeExceptions::Amd64Register( uint32_t _ui32Reg ) {
		switch ( _ui32Reg & 0xF ) {
			case 0 : { return _DEC_WS_1CAB844E_RAX; }
			case 1 : { return _DEC_WS_2E9DE6CC_RCX; }
			case 2 : { return _DEC_WS_61DC700B_RDX; }
			case 3 : { return _DEC_WS_3786D78D_RBX; }
			case 4 : { return _DEC_WS_6A847CAF_RSP; }
			case 5 : { return _DEC_WS_395D5FBF_RBP; }
			case 6 : { return _DEC_WS_0EEFD46F_RSI; }
			case 7 : { return _DEC_WS_0B6C50F9_RDI; }
			default : { return _DEC_WS_5767DF55_R + Dec( _ui32Reg & 0xF ); }
		}
	}

	/**
	 * Gets the name of an AMD64 unwind opcode.
	 *
	 * \param _ui8Opcode The opcode.
	 * \param _ui8Version The unwind version.
	 * \return Returns the name.
	 **/
	std::wstring CPeExceptions::Amd64OpcodeName( uint8_t _ui8Opcode, uint8_t _ui8Version ) {
		switch ( _ui8Opcode ) {
			case 0 : { return _DEC_WS_AC522E60_UWOP_PUSH_NONVOL; }
			case 1 : { return _DEC_WS_A016CC82_UWOP_ALLOC_LARGE; }
			case 2 : { return _DEC_WS_8C380F2F_UWOP_ALLOC_SMALL; }
			case 3 : { return _DEC_WS_626C3424_UWOP_SET_FPREG; }
			case 4 : { return _DEC_WS_CA67396D_UWOP_SAVE_NONVOL; }
			case 5 : { return _DEC_WS_19C15809_UWOP_SAVE_NONVOL_FAR; }
			case 6 : { return _ui8Version >= 2 ? _DEC_WS_DF754B0B_UWOP_EPILOG : _DEC_WS_CD174E07_UWOP_SAVE_XMM; }
			case 7 : { return _ui8Version >= 2 ? _DEC_WS_91D58856_UWOP_SPARE_CODE : _DEC_WS_ADBFDDEE_UWOP_SAVE_XMM_FAR; }
			case 8 : { return _DEC_WS_F7FC4B5E_UWOP_SAVE_XMM128; }
			case 9 : { return _DEC_WS_66F7ACB8_UWOP_SAVE_XMM128_FAR; }
			case 10 : { return _DEC_WS_C21726CB_UWOP_PUSH_MACHFRAME; }
			default : { return _DEC_WS_5AA25B71_UWOP_ + Dec( _ui8Opcode ); }
		}
	}

	/**
	 * Describes flags.
	 *
	 * \param _ui8Flags The flags (MX_UNWIND_FLAGS).
	 * \return Returns names separated by spaces, or an empty string.
	 **/
	std::wstring CPeExceptions::FlagsText( uint8_t _ui8Flags ) const {
		std::wstring wsRet;
		auto fAdd = [&]( const std::wstring &_wsName ) {
			if ( wsRet.size() ) { wsRet.push_back( L' ' ); }
			wsRet += _wsName;
		};
		if ( m_ui32Arch != MX_A_AMD64 ) {
			if ( _ui8Flags & MX_UF_EHANDLER ) { fAdd( _DEC_WS_CF5A2F76_X__handler_ ); }
			return wsRet;
		}
		if ( _ui8Flags & MX_UF_EHANDLER ) { fAdd( _DEC_WS_35E12749_EHANDLER ); }
		if ( _ui8Flags & MX_UF_UHANDLER ) { fAdd( _DEC_WS_495A1662_UHANDLER ); }
		if ( _ui8Flags & MX_UF_CHAININFO ) { fAdd( _DEC_WS_0ADE328A_CHAININFO ); }
		if ( _ui8Flags & ~uint8_t( 7 ) ) { fAdd( Hex( _ui8Flags, 2 ) ); }
		return wsRet;
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui32Status The status (MX_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeExceptions::StatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_S_OK : { return _DEC_WS_D736D92D_OK; }
			case MX_S_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			case MX_S_INVALID : { return _DEC_WS_3424431C_Invalid; }
			default : { return _DEC_WS_BC6D3BE3_Unsupported; }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \return Returns the name.
	 **/
	std::wstring CPeExceptions::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_C_DIRECTORY_BOUNDS : { return _DEC_WS_2122536D_Directory_bounds; }
			case MX_C_TRUNCATED_RECORDS : { return _DEC_WS_5A584F7B_Truncated_records; }
			case MX_C_RECORD_SIZE : { return _DEC_WS_EF694D77_Record_size; }
			case MX_C_SORTED : { return _DEC_WS_F086182E_Sort_order; }
			case MX_C_ADDRESSES : { return _DEC_WS_F0EF81EB_Begin_and_end_addresses; }
			case MX_C_OVERLAP : { return _DEC_WS_A311623E_Overlapping_ranges; }
			case MX_C_UNWIND_ADDRESS : { return _DEC_WS_10C2F246_Unwind_addresses; }
			case MX_C_VERSION : { return _DEC_WS_7B56AB9E_Unwind_versions; }
			case MX_C_FLAGS : { return _DEC_WS_49E996BD_Unwind_flags; }
			case MX_C_ALIGNMENT : { return _DEC_WS_AE3F9CFF_Alignment; }
			case MX_C_CODES_TRUNCATED : { return _DEC_WS_7CC4289B_Unwind_code_arrays; }
			case MX_C_OPCODES : { return _DEC_WS_9FC94BBF_Unwind_opcodes; }
			case MX_C_REGISTERS : { return _DEC_WS_2FF3A861_Register_encodings; }
			case MX_C_HANDLERS : { return _DEC_WS_9BC46B82_Handler_addresses; }
			case MX_C_CHAIN_REFERENCES : { return _DEC_WS_84461AEB_Chained_references; }
			case MX_C_CHAIN_CYCLES : { return _DEC_WS_5408727A_Circular_chains; }
			default : { return _DEC_WS_73C27046_Chained_frame_information; }
		}
	}

	/**
	 * Gets the name of a handler-data format.
	 *
	 * \param _ui32Kind The format (MX_LSDA_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeExceptions::LsdaName( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_LK_NONE : { return _DEC_WS_DFA2AFF1_None; }
			case MX_LK_C_SCOPE_TABLE : { return _DEC_WS_2FBB128D_C_scope_table____C_specific_handler_; }
			case MX_LK_CXX_FH3 : { return _DEC_WS_1F4E59A8_C___FuncInfo____CxxFrameHandler3_; }
			case MX_LK_CXX_FH4 : { return _DEC_WS_66104401_C___FuncInfo4____CxxFrameHandler4_; }
			case MX_LK_GS : { return _DEC_WS_58A92ECA_GS_cookie_data____GSHandlerCheck_; }
			case MX_LK_GS_SEH : { return _DEC_WS_61D71240_Scope_table_and_GS_data____GSHandlerCheck_SEH_; }
			case MX_LK_GS_EH : { return _DEC_WS_88FE6A47_C___FuncInfo_and_GS_data____GSHandlerCheck_EH_; }
			default : { return _DEC_WS_6AF672F9_Not_recognized; }
		}
	}

	/**
	 * Describes problems.
	 *
	 * \param _ui32Problems The problems (MX_PROBLEMS).
	 * \return Returns one description per problem.
	 **/
	std::vector<std::wstring> CPeExceptions::ProblemTexts( uint32_t _ui32Problems ) {
		std::vector<std::wstring> vRet;
		if ( _ui32Problems & MX_P_TRUNCATED_RECORD ) { vRet.push_back( _DEC_WS_A062B561_The_record_is_truncated_ ); }
		if ( _ui32Problems & MX_P_BAD_RANGE ) { vRet.push_back( _DEC_WS_B7D07AE9_The_begin_or_end_address_is_invalid__empty__reversed__outside_the_image__or_missing_the_Thumb_bit__ ); }
		if ( _ui32Problems & MX_P_UNSORTED ) { vRet.push_back( _DEC_WS_6F85DDCC_The_entry_is_out_of_order__the_table_must_be_sorted_by_begin_address_ ); }
		if ( _ui32Problems & MX_P_OVERLAP ) { vRet.push_back( _DEC_WS_0A191BCB_The_code_range_overlaps_another_entry_ ); }
		if ( _ui32Problems & MX_P_BAD_UNWIND_ADDRESS ) { vRet.push_back( _DEC_WS_237739D8_The_unwind_information_address_is_invalid_or_unreadable_ ); }
		if ( _ui32Problems & MX_P_VERSION ) { vRet.push_back( _DEC_WS_7700F06C_The_unwind_information_version_is_not_supported_ ); }
		if ( _ui32Problems & MX_P_FLAGS ) { vRet.push_back( _DEC_WS_DAE030F1_The_unwind_flags_are_invalid_or_incompatible_ ); }
		if ( _ui32Problems & MX_P_ALIGNMENT ) { vRet.push_back( _DEC_WS_6938E364_A_record_is_not_4_byte_aligned_ ); }
		if ( _ui32Problems & MX_P_CODES_TRUNCATED ) { vRet.push_back( _DEC_WS_53A7E76E_The_unwind_code_array_is_truncated_ ); }
		if ( _ui32Problems & MX_P_OPCODE ) { vRet.push_back( _DEC_WS_138F43CC_An_unwind_opcode_is_invalid_or_reserved_ ); }
		if ( _ui32Problems & MX_P_REGISTER ) { vRet.push_back( _DEC_WS_E2A35B56_A_register_encoding_is_invalid_ ); }
		if ( _ui32Problems & MX_P_HANDLER ) { vRet.push_back( _DEC_WS_1F138376_The_handler_address_is_invalid_or_not_in_a_code_section_ ); }
		if ( _ui32Problems & MX_P_CHAIN_BROKEN ) { vRet.push_back( _DEC_WS_DD38B6AA_The_chained_runtime_function_record_does_not_match_an_entry_in_the_table_ ); }
		if ( _ui32Problems & MX_P_CHAIN_CYCLE ) { vRet.push_back( _DEC_WS_6003851E_The_unwind_chain_is_circular_or_too_deep_ ); }
		if ( _ui32Problems & MX_P_CHAIN_FRAME ) { vRet.push_back( _DEC_WS_604083BE_The_frame_register_differs_between_chained_records_ ); }
		if ( _ui32Problems & MX_P_NOT_CODE ) { vRet.push_back( _DEC_WS_4C4E5D98_The_code_range_is_not_in_an_executable_section_ ); }
		if ( _ui32Problems & MX_P_PROLOG ) { vRet.push_back( _DEC_WS_E6491C00_An_unwind_code_lies_outside_the_prolog__or_the_codes_are_not_in_descending_order_ ); }
		return vRet;
	}

	/**
	 * Reads bytes at an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \param _pvDst The destination.
	 * \param _ui32Size The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeExceptions::Read( uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const {
		if ( !_ui32Size ) { return true; }
		if ( _ui64Rva > 0xFFFFFFFFULL ) { return false; }
		return m_ppoPe->ReadRelocBytes( _ui64Rva, _pvDst, _ui32Size ) == _ui32Size;
	}

	/**
	 * Reads a 32-bit value at an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \param _ui32Value Receives the value.
	 * \return Returns true if the value was read.
	 **/
	bool CPeExceptions::Read32( uint64_t _ui64Rva, uint32_t &_ui32Value ) const {
		uint8_t ui8Buf[4];
		if ( !Read( _ui64Rva, ui8Buf, 4 ) ) { return false; }
		_ui32Value = Le32( ui8Buf );
		return true;
	}

	/**
	 * Gets (or decodes) the unwind record at an RVA.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the index in m_vUnwinds.
	 **/
	size_t CPeExceptions::UnwindAt( uint32_t _ui32Rva ) {
		auto aIt = m_mUnwindByRva.find( _ui32Rva );
		if ( aIt != m_mUnwindByRva.end() ) { return aIt->second; }
		MX_UNWIND uUnwind;
		uUnwind.ui32Rva = _ui32Rva;
		uUnwind.bFile = m_ppoPe->RvaToFileOffset( _ui32Rva, uUnwind.ui64Offset );
		if ( m_ui32Arch == MX_A_AMD64 ) { DecodeAmd64( uUnwind ); }
		else { DecodeXdata( uUnwind ); }
		m_vUnwinds.push_back( std::move( uUnwind ) );
		m_mUnwindByRva[_ui32Rva] = m_vUnwinds.size() - 1;
		return m_vUnwinds.size() - 1;
	}

	/**
	 * Decodes an AMD64 UNWIND_INFO record.
	 *
	 * \param _uUnwind The record (ui32Rva is set).
	 **/
	void CPeExceptions::DecodeAmd64( MX_UNWIND &_uUnwind ) const {
		uint8_t ui8Header[4];
		if ( _uUnwind.ui32Rva & 3 ) { _uUnwind.ui32Problems |= MX_P_ALIGNMENT; }
		if ( (m_ui32SizeOfImage && _uUnwind.ui32Rva >= m_ui32SizeOfImage) || !Read( _uUnwind.ui32Rva, ui8Header, 4 ) ) {
			_uUnwind.ui32Problems |= MX_P_BAD_UNWIND_ADDRESS;
			return;
		}
		_uUnwind.bReadable = true;
		_uUnwind.ui8Version = ui8Header[0] & 7;
		_uUnwind.ui8Flags = ui8Header[0] >> 3;
		_uUnwind.ui8SizeOfProlog = ui8Header[1];
		_uUnwind.ui8CountOfCodes = ui8Header[2];
		_uUnwind.ui8FrameRegister = ui8Header[3] & 0xF;
		_uUnwind.ui8FrameOffset = ui8Header[3] >> 4;
		_uUnwind.vSegments.push_back( { _DEC_WS_69DEADF7_Header, 0, 4, MX_SG_HEADER } );
		if ( _uUnwind.ui8Version != 1 && _uUnwind.ui8Version != 2 ) {
			_uUnwind.ui32Problems |= MX_P_VERSION;
			_uUnwind.vBytes.assign( ui8Header, ui8Header + 4 );
			return;
		}
		if ( (_uUnwind.ui8Flags & ~7) || ((_uUnwind.ui8Flags & MX_UF_CHAININFO) && (_uUnwind.ui8Flags & (MX_UF_EHANDLER | MX_UF_UHANDLER))) ) { _uUnwind.ui32Problems |= MX_P_FLAGS; }
		if ( _uUnwind.ui8FrameRegister == 4 ) { _uUnwind.ui32Problems |= MX_P_REGISTER; }

		const uint32_t ui32Count = _uUnwind.ui8CountOfCodes;
		std::vector<uint8_t> vCodes( size_t( ui32Count ) * 2 );
		const uint64_t ui64Got = ui32Count ? m_ppoPe->ReadRelocBytes( uint64_t( _uUnwind.ui32Rva ) + 4, vCodes.data(), vCodes.size() ) : 0;
		uint32_t ui32Avail = uint32_t( ui64Got / 2 );
		if ( ui32Avail < ui32Count ) { _uUnwind.ui32Problems |= MX_P_CODES_TRUNCATED; }
		uint32_t ui32LastOffset = 0xFFFFFFFF;
		for ( uint32_t I = 0; I < ui32Avail && _uUnwind.vOperations.size() < 256; ) {
			MX_OPERATION oOp;
			oOp.ui32Index = I;
			oOp.ui32CodeOffset = vCodes[I*2];
			oOp.ui8Opcode = vCodes[I*2+1] & 0xF;
			oOp.ui8Info = vCodes[I*2+1] >> 4;
			oOp.wsName = Amd64OpcodeName( oOp.ui8Opcode, _uUnwind.ui8Version );
			auto fSlot = [&]( uint32_t _ui32N ) -> uint32_t { return (I + _ui32N < ui32Avail) ? Le16( &vCodes[(I+_ui32N)*2] ) : 0; };
			switch ( oOp.ui8Opcode ) {
				case 0 : {
					oOp.wsText = _DEC_WS_622D7F16_Push_ + Amd64Register( oOp.ui8Info );
					if ( oOp.ui8Info == 4 ) {
						oOp.bValid = false;
						_uUnwind.ui32Problems |= MX_P_REGISTER;
					}
					break;
				}
				case 1 : {
					if ( oOp.ui8Info == 0 ) {
						oOp.ui32Slots = 2;
						oOp.wsText = _DEC_WS_3004CF5D_Allocate_ + Dec( uint64_t( fSlot( 1 ) ) * 8 ) + _DEC_WS_C1D51046__bytes;
					}
					else if ( oOp.ui8Info == 1 ) {
						oOp.ui32Slots = 3;
						oOp.wsText = _DEC_WS_3004CF5D_Allocate_ + Dec( uint64_t( fSlot( 1 ) ) | (uint64_t( fSlot( 2 ) ) << 16) ) + _DEC_WS_C1D51046__bytes;
					}
					else {
						oOp.bValid = false;
						oOp.wsText = _DEC_WS_CC27599D_Invalid_allocation_encoding;
					}
					break;
				}
				case 2 : {
					oOp.wsText = _DEC_WS_3004CF5D_Allocate_ + Dec( uint64_t( oOp.ui8Info ) * 8 + 8 ) + _DEC_WS_C1D51046__bytes;
					break;
				}
				case 3 : {
					oOp.wsText = _DEC_WS_7A24C0D4_Set_frame_pointer_ + Amd64Register( _uUnwind.ui8FrameRegister ) + _DEC_WS_35266139____RSP___ + Hex( uint64_t( _uUnwind.ui8FrameOffset ) * 16, 2 );
					if ( !_uUnwind.ui8FrameRegister ) {
						oOp.bValid = false;
						_uUnwind.ui32Problems |= MX_P_REGISTER;
					}
					break;
				}
				case 4 : {
					oOp.ui32Slots = 2;
					oOp.wsText = _DEC_WS_499379A8_Save_ + Amd64Register( oOp.ui8Info ) + _DEC_WS_267E94B3__at__RSP___ + Hex( uint64_t( fSlot( 1 ) ) * 8, 2 ) + _DEC_WS_C7D8C2C4__;
					break;
				}
				case 5 : {
					oOp.ui32Slots = 3;
					oOp.wsText = _DEC_WS_499379A8_Save_ + Amd64Register( oOp.ui8Info ) + _DEC_WS_267E94B3__at__RSP___ + Hex( uint64_t( fSlot( 1 ) ) | (uint64_t( fSlot( 2 ) ) << 16), 2 ) + _DEC_WS_C7D8C2C4__;
					break;
				}
				case 6 : {
					oOp.ui32Slots = 2;
					if ( _uUnwind.ui8Version >= 2 ) {
						oOp.ui32Slots = 1;
						oOp.wsText = (I == 0 || _uUnwind.vOperations.empty() || _uUnwind.vOperations.back().ui8Opcode != 6) ?
							(_DEC_WS_D2E162EA_Epilog_descriptor__size_ + Hex( oOp.ui32CodeOffset, 2 ) + ((oOp.ui8Info & 1) ? _DEC_WS_485B3506___at_the_end_of_the_function : std::wstring())) :
							(_DEC_WS_37F68453_Epilog_ + Hex( oOp.ui32CodeOffset | (uint32_t( oOp.ui8Info ) << 8), 2 ) + _DEC_WS_997602B8__bytes_before_the_function_end);
					}
					else {
						oOp.bValid = false;
						oOp.wsText = _DEC_WS_C9A87366_Reserved_in_version_1;
					}
					break;
				}
				case 7 : {
					oOp.ui32Slots = 3;
					oOp.bValid = false;
					oOp.wsText = _DEC_WS_B4D48994_Reserved;
					break;
				}
				case 8 : {
					oOp.ui32Slots = 2;
					oOp.wsText = _DEC_WS_90C4A6AF_Save_XMM + Dec( oOp.ui8Info ) + _DEC_WS_267E94B3__at__RSP___ + Hex( uint64_t( fSlot( 1 ) ) * 16, 2 ) + _DEC_WS_C7D8C2C4__;
					break;
				}
				case 9 : {
					oOp.ui32Slots = 3;
					oOp.wsText = _DEC_WS_90C4A6AF_Save_XMM + Dec( oOp.ui8Info ) + _DEC_WS_267E94B3__at__RSP___ + Hex( uint64_t( fSlot( 1 ) ) | (uint64_t( fSlot( 2 ) ) << 16), 2 ) + _DEC_WS_C7D8C2C4__;
					break;
				}
				case 10 : {
					if ( oOp.ui8Info > 1 ) {
						oOp.bValid = false;
						oOp.wsText = _DEC_WS_39E5BC34_Invalid_machine_frame_encoding;
					}
					else { oOp.wsText = oOp.ui8Info ? _DEC_WS_EB399C46_Push_machine_frame_with_error_code : _DEC_WS_BC2531B5_Push_machine_frame; }
					break;
				}
				default : {
					oOp.bValid = false;
					oOp.wsText = _DEC_WS_664A3C6C_Invalid_opcode;
				}
			}
			if ( !oOp.bValid ) { _uUnwind.ui32Problems |= MX_P_OPCODE; }
			if ( I + oOp.ui32Slots > ui32Count ) { _uUnwind.ui32Problems |= MX_P_CODES_TRUNCATED; }
			if ( oOp.ui8Opcode != 6 || _uUnwind.ui8Version < 2 ) {
				if ( oOp.ui32CodeOffset > _uUnwind.ui8SizeOfProlog || oOp.ui32CodeOffset > ui32LastOffset ) { _uUnwind.ui32Problems |= MX_P_PROLOG; }
				ui32LastOffset = oOp.ui32CodeOffset;
			}
			std::wstring wsSeg = oOp.wsName;
			if ( oOp.ui8Opcode == 0 || oOp.ui8Opcode == 4 || oOp.ui8Opcode == 5 ) { wsSeg += _DEC_WS_E1E89EA7___ + Amd64Register( oOp.ui8Info ) + _DEC_WS_90B077E1__; }
			_uUnwind.vSegments.push_back( { wsSeg, 4 + I * 2, 2, MX_SG_OPERATION } );
			if ( oOp.ui32Slots > 1 ) { _uUnwind.vSegments.push_back( { _DEC_WS_4C5D057A_Operand, 4 + (I + 1) * 2, (std::min( oOp.ui32Slots, ui32Count - I ) - 1) * 2, MX_SG_OPERAND } ); }
			I += oOp.ui32Slots;
			_uUnwind.vOperations.push_back( std::move( oOp ) );
		}
		_uUnwind.sPrologOperations = _uUnwind.vOperations.size();
		uint32_t ui32Size = 4 + ui32Count * 2;
		if ( ui32Count & 1 ) {
			_uUnwind.vSegments.push_back( { _DEC_WS_30D4CC6E_Alignment_padding, ui32Size, 2, MX_SG_PADDING } );
			ui32Size += 2;
		}
		const uint32_t ui32Tail = _uUnwind.ui32Rva + ui32Size;
		if ( _uUnwind.ui8Flags & MX_UF_CHAININFO ) {
			uint8_t ui8Chain[12];
			if ( Read( ui32Tail, ui8Chain, 12 ) ) {
				_uUnwind.bChain = true;
				_uUnwind.ui32ChainRecordRva = ui32Tail;
				_uUnwind.ui32ChainBegin = Le32( ui8Chain );
				_uUnwind.ui32ChainEnd = Le32( ui8Chain + 4 );
				_uUnwind.ui32ChainUnwind = Le32( ui8Chain + 8 );
				_uUnwind.vSegments.push_back( { _DEC_WS_4A70FF9C_Chained_RUNTIME_FUNCTION, ui32Size, 12, MX_SG_CHAIN } );
				ui32Size += 12;
			}
			else { _uUnwind.ui32Problems |= MX_P_CHAIN_BROKEN | MX_P_CODES_TRUNCATED; }
		}
		else if ( _uUnwind.ui8Flags & (MX_UF_EHANDLER | MX_UF_UHANDLER) ) {
			DecodeHandler( _uUnwind, ui32Tail );
			if ( _uUnwind.bHandler ) { ui32Size += 4; }
		}
		uint32_t ui32Extent = ui32Size;
		for ( auto & aSeg : _uUnwind.vSegments ) { ui32Extent = std::max( ui32Extent, aSeg.ui32Start + aSeg.ui32Size ); }
		ui32Extent = std::min<uint32_t>( ui32Extent, 4096 );
		_uUnwind.vBytes.resize( ui32Extent );
		const uint64_t ui64Read = m_ppoPe->ReadRelocBytes( _uUnwind.ui32Rva, _uUnwind.vBytes.data(), ui32Extent );
		_uUnwind.vBytes.resize( size_t( std::min<uint64_t>( ui64Read, ui32Extent ) ) );
		BuildStack( _uUnwind );
	}

	/**
	 * Builds the AMD64 stack layout of a record.
	 *
	 * \param _uUnwind The record.
	 **/
	void CPeExceptions::BuildStack( MX_UNWIND &_uUnwind ) {
		struct MX_PUSHED {
			uint32_t													ui32Depth;
			uint32_t													ui32Size;
			uint32_t													ui32Kind;
			std::wstring												wsLabel;
		};
		std::vector<MX_PUSHED> vPushed;
		std::vector<MX_STACK_ITEM> vSaves;
		uint32_t ui32Depth = 0;
		bool bMachine = false;
		uint32_t ui32FpDepth = 0;
		bool bFp = false;
		for ( size_t I = _uUnwind.sPrologOperations; I-- > 0; ) {
			const MX_OPERATION & oOp = _uUnwind.vOperations[I];
			if ( !oOp.bValid ) { continue; }
			switch ( oOp.ui8Opcode ) {
				case 0 : {
					ui32Depth += 8;
					vPushed.push_back( { ui32Depth, 8, MX_SK_GPR, _DEC_WS_A53DFDE7_Saved_ + Amd64Register( oOp.ui8Info ) } );
					break;
				}
				case 1 : {}		MX_FALLTHROUGH
				case 2 : {
					uint32_t ui32Size = 0;
					if ( oOp.ui8Opcode == 2 ) { ui32Size = uint32_t( oOp.ui8Info ) * 8 + 8; }
					else {
						const size_t sOff = 4 + (oOp.ui32Index + 1) * 2;
						if ( oOp.ui8Info == 0 && sOff + 2 <= _uUnwind.vBytes.size() ) { ui32Size = uint32_t( Le16( &_uUnwind.vBytes[sOff] ) ) * 8; }
						else if ( oOp.ui8Info == 1 && sOff + 4 <= _uUnwind.vBytes.size() ) { ui32Size = Le32( &_uUnwind.vBytes[sOff] ); }
					}
					if ( ui32Size > 0x10000000 ) { ui32Size = 0x10000000; }
					ui32Depth += ui32Size;
					vPushed.push_back( { ui32Depth, ui32Size, MX_SK_ALLOCATION, _DEC_WS_F91C8855_Local_stack_allocation } );
					break;
				}
				case 3 : {
					bFp = true;
					ui32FpDepth = ui32Depth;
					break;
				}
				case 4 : {}		MX_FALLTHROUGH
				case 5 : {}		MX_FALLTHROUGH
				case 8 : {}		MX_FALLTHROUGH
				case 9 : {
					const size_t sOff = 4 + (oOp.ui32Index + 1) * 2;
					uint32_t ui32Off = 0;
					const bool bXmm = oOp.ui8Opcode >= 8;
					if ( oOp.ui8Opcode == 4 || oOp.ui8Opcode == 8 ) {
						if ( sOff + 2 <= _uUnwind.vBytes.size() ) { ui32Off = uint32_t( Le16( &_uUnwind.vBytes[sOff] ) ) * (bXmm ? 16 : 8); }
					}
					else if ( sOff + 4 <= _uUnwind.vBytes.size() ) { ui32Off = Le32( &_uUnwind.vBytes[sOff] ); }
					MX_STACK_ITEM siItem;
					siItem.ui32Offset = ui32Off;
					siItem.ui32Size = bXmm ? 16 : 8;
					siItem.ui32Kind = bXmm ? MX_SK_SIMD : MX_SK_GPR;
					siItem.wsLabel = _DEC_WS_A53DFDE7_Saved_ + (bXmm ? (_DEC_WS_D054AA7F_XMM + Dec( oOp.ui8Info )) : Amd64Register( oOp.ui8Info ));
					vSaves.push_back( siItem );
					break;
				}
				case 10 : {
					bMachine = true;
					const uint32_t ui32Size = oOp.ui8Info ? 48 : 40;
					ui32Depth += ui32Size;
					vPushed.push_back( { ui32Depth, ui32Size, MX_SK_MACHINE_FRAME, oOp.ui8Info ? _DEC_WS_4CAA9FC3_Machine_frame_with_error_code : _DEC_WS_D57D0B5F_Machine_frame } );
					break;
				}
				default : {}
			}
		}
		const uint32_t ui32Total = ui32Depth;
		_uUnwind.ui32StackSize = ui32Total;
		std::vector<MX_STACK_ITEM> vItems;
		for ( auto & aPush : vPushed ) {
			MX_STACK_ITEM siItem;
			siItem.ui32Offset = ui32Total - aPush.ui32Depth;
			siItem.ui32Size = aPush.ui32Size;
			siItem.ui32Kind = aPush.ui32Kind;
			siItem.wsLabel = aPush.wsLabel;
			vItems.push_back( siItem );
		}
		if ( !bMachine ) { vItems.push_back( { ui32Total, 8, MX_SK_RETURN, _DEC_WS_A37286BA_Return_address } ); }
		if ( bFp ) {
			_uUnwind.bFramePointer = true;
			_uUnwind.ui32FramePointerOffset = (ui32Total - ui32FpDepth) + uint32_t( _uUnwind.ui8FrameOffset ) * 16;
		}
		const uint32_t ui32SaveBase = bFp ? (ui32Total - ui32FpDepth) : 0;
		for ( auto & aSave : vSaves ) {
			MX_STACK_ITEM siSave = aSave;
			siSave.ui32Offset += ui32SaveBase;
			bool bPlaced = false;
			for ( size_t J = 0; J < vItems.size() && !bPlaced; ++J ) {
				MX_STACK_ITEM siAlloc = vItems[J];
				if ( siAlloc.ui32Kind != MX_SK_ALLOCATION || siSave.ui32Offset < siAlloc.ui32Offset || uint64_t( siSave.ui32Offset ) + siSave.ui32Size > uint64_t( siAlloc.ui32Offset ) + siAlloc.ui32Size ) { continue; }
				vItems.erase( vItems.begin() + J );
				if ( siSave.ui32Offset > siAlloc.ui32Offset ) { vItems.push_back( { siAlloc.ui32Offset, siSave.ui32Offset - siAlloc.ui32Offset, MX_SK_ALLOCATION, siAlloc.wsLabel } ); }
				const uint32_t ui32End = siSave.ui32Offset + siSave.ui32Size;
				if ( ui32End < siAlloc.ui32Offset + siAlloc.ui32Size ) { vItems.push_back( { ui32End, siAlloc.ui32Offset + siAlloc.ui32Size - ui32End, MX_SK_ALLOCATION, siAlloc.wsLabel } ); }
				vItems.push_back( siSave );
				bPlaced = true;
			}
			if ( !bPlaced ) {
				if ( siSave.ui32Offset > ui32Total ) { siSave.wsLabel += _DEC_WS_1CC131EE___caller___s_home_area_; }
				vItems.push_back( siSave );
			}
		}
		std::sort( vItems.begin(), vItems.end(), []( const MX_STACK_ITEM &_siA, const MX_STACK_ITEM &_siB ) { return _siA.ui32Offset < _siB.ui32Offset; } );
		std::vector<MX_STACK_ITEM> vFinal;
		uint32_t ui32Next = 0;
		for ( auto & aItem : vItems ) {
			if ( aItem.ui32Offset > ui32Next && aItem.ui32Offset <= ui32Total ) { vFinal.push_back( { ui32Next, aItem.ui32Offset - ui32Next, MX_SK_UNKNOWN, _DEC_WS_BDDF0800_Unidentified } ); }
			vFinal.push_back( aItem );
			ui32Next = std::max( ui32Next, aItem.ui32Offset + aItem.ui32Size );
		}
		if ( vFinal.size() > 64 ) { vFinal.resize( 64 ); }
		_uUnwind.vStack.swap( vFinal );
	}

	/**
	 * Reads the handler of a record and decodes its data.
	 *
	 * \param _uUnwind The record.
	 * \param _ui32HandlerFieldRva The RVA of the handler field.
	 **/
	void CPeExceptions::DecodeHandler( MX_UNWIND &_uUnwind, uint32_t _ui32HandlerFieldRva ) const {
		uint32_t ui32Handler = 0;
		if ( !Read32( _ui32HandlerFieldRva, ui32Handler ) ) {
			_uUnwind.ui32Problems |= MX_P_HANDLER | MX_P_CODES_TRUNCATED;
			return;
		}
		const uint32_t ui32Base = _ui32HandlerFieldRva - _uUnwind.ui32Rva;
		_uUnwind.bHandler = true;
		_uUnwind.ui32HandlerRva = ui32Handler;
		_uUnwind.ui32HandlerDataRva = _ui32HandlerFieldRva + 4;
		_uUnwind.vSegments.push_back( { _DEC_WS_4C24079C_Handler_RVA, ui32Base, 4, MX_SG_HANDLER } );
		const size_t sSect = SectionForRva( ui32Handler );
		if ( !ui32Handler || (m_ui32SizeOfImage && ui32Handler >= m_ui32SizeOfImage) || !SectionIsCode( sSect ) ) { _uUnwind.ui32Problems |= MX_P_HANDLER; }
		_uUnwind.sHandlerName = SymbolForRva( ui32Handler );
		if ( _uUnwind.sHandlerName.empty() ) { _uUnwind.sHandlerName = ThunkName( ui32Handler ); }
		const std::string & sName = _uUnwind.sHandlerName;
		auto fHas = [&]( const std::string &_sText ) { return sName.find( _sText ) != std::string::npos; };
		const uint32_t ui32Data = _uUnwind.ui32HandlerDataRva;
		const uint32_t ui32DataOff = ui32Base + 4;
		auto fRow = [&]( const std::wstring &_wsLabel, const std::wstring &_wsValue ) { _uUnwind.vLsda.push_back( { _wsLabel, _wsValue } ); };
		auto fScopes = [&]( uint32_t _ui32At, uint32_t _ui32SegOff, bool _bInferred ) -> uint32_t {
			uint32_t ui32Count = 0;
			if ( !Read32( _ui32At, ui32Count ) || ui32Count > 4096 ) { return 0; }
			fRow( _DEC_WS_C3999050_Scope_Count, Dec( ui32Count ) + (_bInferred ? _DEC_WS_B4E221F6___format_inferred_ : std::wstring()) );
			uint32_t ui32Shown = 0;
			for ( uint32_t I = 0; I < ui32Count; ++I ) {
				uint8_t ui8Scope[16];
				if ( !Read( uint64_t( _ui32At ) + 4 + uint64_t( I ) * 16, ui8Scope, 16 ) ) { break; }
				if ( ui32Shown++ >= 64 ) { continue; }
				const uint32_t ui32Begin = Le32( ui8Scope ), ui32End = Le32( ui8Scope + 4 ), ui32Handler = Le32( ui8Scope + 8 ), ui32Target = Le32( ui8Scope + 12 );
				std::wstring wsValue = Hex( ui32Begin, 8 ) + std::wstring( 1, wchar_t( 0x2013 ) ) + Hex( ui32End, 8 ) + _DEC_WS_5F1EEC4E___;
				if ( ui32Target == 0 ) { wsValue += _DEC_WS_D553D72F___finally_handler_ + Hex( ui32Handler, 8 ); }
				else {
					wsValue += (ui32Handler == 1 ? _DEC_WS_55831948_always_handled : (_DEC_WS_8A1567C3_filter_ + Hex( ui32Handler, 8 ))) + _DEC_WS_BBF7C66C___target_ + Hex( ui32Target, 8 );
				}
				fRow( _DEC_WS_F11AE648_Scope_ + Dec( I ), wsValue );
			}
			const uint32_t ui32Size = 4 + ui32Count * 16;
			_uUnwind.vSegments.push_back( { _DEC_WS_71A87470_Scope_table, _ui32SegOff, ui32Size, MX_SG_LSDA } );
			return ui32Size;
		};
		auto fFuncInfo = [&]( uint32_t _ui32At, uint32_t _ui32SegOff ) {
			uint32_t ui32Rva = 0;
			if ( !Read32( _ui32At, ui32Rva ) ) { return; }
			_uUnwind.vSegments.push_back( { _DEC_WS_8B9A9FFD_FuncInfo_RVA, _ui32SegOff, 4, MX_SG_LSDA } );
			fRow( _DEC_WS_8B9A9FFD_FuncInfo_RVA, Hex( ui32Rva, 8 ) );
			uint8_t ui8Info[40] = {};
			if ( !Read( ui32Rva, ui8Info, 28 ) ) { return; }
			const uint32_t ui32Magic = Le32( ui8Info ) & 0x1FFFFFFF;
			fRow( _DEC_WS_C8C7C62A_Magic, Hex( ui32Magic, 8 ) + ((ui32Magic >= 0x19930520 && ui32Magic <= 0x19930522) ? std::wstring() : _DEC_WS_088C6F5D___unexpected_) );
			fRow( _DEC_WS_A9CEC143_Max_State, Dec( int32_t( Le32( ui8Info + 4 ) ) ) );
			fRow( _DEC_WS_3A72CB23_Unwind_Map, Hex( Le32( ui8Info + 8 ), 8 ) );
			fRow( _DEC_WS_890127DD_Try_Blocks, Dec( Le32( ui8Info + 12 ) ) + _DEC_WS_B85E4D0F__at_ + Hex( Le32( ui8Info + 16 ), 8 ) );
			fRow( _DEC_WS_EB500ADD_IP_to_State_Entries, Dec( Le32( ui8Info + 20 ) ) + _DEC_WS_B85E4D0F__at_ + Hex( Le32( ui8Info + 24 ), 8 ) );
			if ( Read( uint64_t( ui32Rva ) + 28, ui8Info + 28, 12 ) ) {
				fRow( _DEC_WS_CF7B0654_Unwind_Help_Offset, Hex( Le32( ui8Info + 28 ), 8 ) );
				if ( ui32Magic >= 0x19930521 ) { fRow( _DEC_WS_519BCD47_ES_Type_List, Hex( Le32( ui8Info + 32 ), 8 ) ); }
				if ( ui32Magic >= 0x19930522 ) { fRow( _DEC_WS_78F1B46B_EH_Flags, Hex( Le32( ui8Info + 36 ), 8 ) ); }
			}
		};
		auto fGs = [&]( uint32_t _ui32At, uint32_t _ui32SegOff ) {
			uint32_t ui32Gs = 0;
			if ( !Read32( _ui32At, ui32Gs ) ) { return; }
			const bool bAligned = (ui32Gs & 4) != 0;
			fRow( _DEC_WS_9504EED5_GS_Cookie_Offset, Hex( ui32Gs & ~7U, 2 ) + ((ui32Gs & 3) ? (_DEC_WS_1317FBF1___flags_ + Dec( ui32Gs & 3 ) + _DEC_WS_90B077E1__) : std::wstring()) );
			uint32_t ui32Size = 4;
			if ( bAligned ) {
				uint32_t ui32A = 0, ui32B = 0;
				if ( Read32( uint64_t( _ui32At ) + 4, ui32A ) && Read32( uint64_t( _ui32At ) + 8, ui32B ) ) {
					fRow( _DEC_WS_DD8EACF0_Aligned_Base_Offset, Hex( ui32A, 2 ) );
					fRow( _DEC_WS_AE3F9CFF_Alignment, Dec( ui32B ) );
					ui32Size = 12;
				}
			}
			_uUnwind.vSegments.push_back( { _DEC_WS_DBACEDAB_GS_data, _ui32SegOff, ui32Size, MX_SG_LSDA } );
		};
		if ( fHas( _DEC_S_01B0A7DA__GSHandlerCheck_SEH ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_GS_SEH;
			const uint32_t ui32Size = fScopes( ui32Data, ui32DataOff, false );
			fGs( ui32Data + ui32Size, ui32DataOff + ui32Size );
		}
		else if ( fHas( _DEC_S_06956545__GSHandlerCheck_EH ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_GS_EH;
			fFuncInfo( ui32Data, ui32DataOff );
			fGs( ui32Data + 4, ui32DataOff + 4 );
		}
		else if ( fHas( _DEC_S_D72F402D__GSHandlerCheck ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_GS;
			fGs( ui32Data, ui32DataOff );
		}
		else if ( fHas( _DEC_S_978DD3AE__C_specific_handler ) || fHas( _DEC_S_42FFD2FF__except_handler ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_C_SCOPE_TABLE;
			fScopes( ui32Data, ui32DataOff, false );
		}
		else if ( fHas( _DEC_S_AE251B60__CxxFrameHandler4 ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_CXX_FH4;
			uint32_t ui32Rva = 0;
			uint8_t ui8Header = 0;
			if ( Read32( ui32Data, ui32Rva ) ) {
				_uUnwind.vSegments.push_back( { _DEC_WS_4682FFAA_FuncInfo4_RVA, ui32DataOff, 4, MX_SG_LSDA } );
				fRow( _DEC_WS_4682FFAA_FuncInfo4_RVA, Hex( ui32Rva, 8 ) );
				if ( Read( ui32Rva, &ui8Header, 1 ) ) {
					std::wstring wsFlags;
					const std::wstring wsNames[7] = { _DEC_WS_03C133C6_IsCatch, _DEC_WS_26CDAE43_IsSeparated, _DEC_WS_221638D6_BBT, _DEC_WS_DB7E8E18_UnwindMap, _DEC_WS_B5442939_TryBlockMap, _DEC_WS_78BC73B2_EHs, _DEC_WS_AD249E9E_NoExcept };
					for ( int I = 0; I < 7; ++I ) {
						if ( ui8Header & (1 << I) ) {
							if ( wsFlags.size() ) { wsFlags += _DEC_WS_43865999___; }
							wsFlags += wsNames[I];
						}
					}
					fRow( _DEC_WS_69DEADF7_Header, Hex( ui8Header, 2 ) + (wsFlags.size() ? _DEC_WS_E1E89EA7___ + wsFlags + _DEC_WS_90B077E1__ : std::wstring()) );
				}
			}
		}
		else if ( fHas( _DEC_S_FB1B5AFA__CxxFrameHandler ) ) {
			_uUnwind.ui32LsdaKind = MX_LK_CXX_FH3;
			fFuncInfo( ui32Data, ui32DataOff );
		}
		else {
			uint32_t ui32First = 0;
			bool bDone = false;
			if ( Read32( ui32Data, ui32First ) ) {
				if ( ui32First >= 1 && ui32First <= 64 ) {
					bool bPlausible = true;
					for ( uint32_t I = 0; I < ui32First && bPlausible; ++I ) {
						uint8_t ui8Scope[16];
						bPlausible = Read( uint64_t( ui32Data ) + 4 + uint64_t( I ) * 16, ui8Scope, 16 ) && Le32( ui8Scope ) < Le32( ui8Scope + 4 ) &&
							SectionIsCode( SectionForRva( Le32( ui8Scope ) ) ) && Le32( ui8Scope + 4 ) <= m_ui32SizeOfImage;
					}
					if ( bPlausible ) {
						_uUnwind.ui32LsdaKind = MX_LK_C_SCOPE_TABLE;
						fScopes( ui32Data, ui32DataOff, true );
						bDone = true;
					}
				}
				uint32_t ui32Magic = 0;
				if ( !bDone && ui32First && ui32First < m_ui32SizeOfImage && Read32( ui32First, ui32Magic ) && (ui32Magic & 0x1FFFFFFF) >= 0x19930520 && (ui32Magic & 0x1FFFFFFF) <= 0x19930522 ) {
					_uUnwind.ui32LsdaKind = MX_LK_CXX_FH3;
					fFuncInfo( ui32Data, ui32DataOff );
					bDone = true;
				}
			}
			if ( !bDone ) {
				_uUnwind.ui32LsdaKind = MX_LK_UNKNOWN;
				uint8_t ui8Peek[16];
				const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( ui32Data, ui8Peek, 16 );
				std::wstring wsBytes;
				for ( uint64_t I = 0; I < ui64Got; ++I ) {
					if ( I ) { wsBytes.push_back( L' ' ); }
					wsBytes += Hex( ui8Peek[I], 2 ).substr( 2 );
				}
				fRow( _DEC_WS_2DF35A03_First_Bytes, wsBytes.size() ? wsBytes : _DEC_WS_B840A1B7_Not_readable );
			}
		}
	}

	/**
	 * Finds the imported name a handler stub jumps to.
	 *
	 * \param _ui32Rva The handler RVA.
	 * \return Returns the name, or an empty string.
	 **/
	std::string CPeExceptions::ThunkName( uint32_t _ui32Rva ) const {
		uint8_t ui8Code[12] = {};
		if ( !Read( _ui32Rva, ui8Code, 12 ) ) { return std::string(); }
		uint64_t ui64Iat = 0;
		if ( m_ui32Arch == MX_A_AMD64 ) {
			if ( ui8Code[0] == 0xFF && ui8Code[1] == 0x25 ) { ui64Iat = uint64_t( _ui32Rva ) + 6 + int64_t( int32_t( Le32( ui8Code + 2 ) ) ); }
			else if ( ui8Code[0] == 0x48 && ui8Code[1] == 0xFF && ui8Code[2] == 0x25 ) { ui64Iat = uint64_t( _ui32Rva ) + 7 + int64_t( int32_t( Le32( ui8Code + 3 ) ) ); }
		}
		else if ( m_ui32Arch == MX_A_ARM64 ) {
			const uint32_t ui32Adrp = Le32( ui8Code ), ui32Ldr = Le32( ui8Code + 4 );
			if ( (ui32Adrp & 0x9F000000) == 0x90000000 && (ui32Ldr & 0xFFC00000) == 0xF9400000 ) {
				int64_t i64Imm = int64_t( ((ui32Adrp >> 5) & 0x7FFFF) << 2 | ((ui32Adrp >> 29) & 3) );
				if ( i64Imm & (1 << 20) ) { i64Imm -= (1 << 21); }
				ui64Iat = uint64_t( int64_t( _ui32Rva & ~0xFFFU ) + i64Imm * 4096 ) + uint64_t( (ui32Ldr >> 10) & 0xFFF ) * 8;
			}
		}
		if ( !ui64Iat ) { return std::string(); }
		for ( auto & aFunc : m_ppoPe->ImportFunctions() ) {
			if ( aFunc.ui64AddressRva == ui64Iat ) {
				if ( aFunc.bByOrdinal ) { return std::string( 1, '#' ) + std::to_string( aFunc.ui16Ordinal ); }
				return aFunc.sName;
			}
		}
		return std::string();
	}

	/**
	 * Decodes ARM64 or ARM .xdata.
	 *
	 * \param _uUnwind The record (ui32Rva is set).
	 **/
	void CPeExceptions::DecodeXdata( MX_UNWIND &_uUnwind ) const {
		const bool bArm64 = m_ui32Arch == MX_A_ARM64;
		if ( _uUnwind.ui32Rva & 3 ) { _uUnwind.ui32Problems |= MX_P_ALIGNMENT; }
		uint32_t ui32Header = 0;
		if ( (m_ui32SizeOfImage && _uUnwind.ui32Rva >= m_ui32SizeOfImage) || !Read32( _uUnwind.ui32Rva, ui32Header ) ) {
			_uUnwind.ui32Problems |= MX_P_BAD_UNWIND_ADDRESS;
			return;
		}
		_uUnwind.bReadable = true;
		uint32_t ui32HeaderSize = 4;
		uint32_t ui32CodeWords = 0;
		_uUnwind.ui32FunctionLength = (ui32Header & 0x3FFFF) * (bArm64 ? 4 : 2);
		_uUnwind.ui8Version = uint8_t( (ui32Header >> 18) & 3 );
		const bool bX = ((ui32Header >> 20) & 1) != 0;
		_uUnwind.bE = ((ui32Header >> 21) & 1) != 0;
		if ( bArm64 ) {
			_uUnwind.ui32EpilogCount = (ui32Header >> 22) & 0x1F;
			ui32CodeWords = (ui32Header >> 27) & 0x1F;
		}
		else {
			_uUnwind.bF = ((ui32Header >> 22) & 1) != 0;
			_uUnwind.ui32EpilogCount = (ui32Header >> 23) & 0x1F;
			ui32CodeWords = (ui32Header >> 28) & 0xF;
		}
		if ( _uUnwind.ui32EpilogCount == 0 && ui32CodeWords == 0 ) {
			uint32_t ui32Ext = 0;
			if ( !Read32( uint64_t( _uUnwind.ui32Rva ) + 4, ui32Ext ) ) {
				_uUnwind.ui32Problems |= MX_P_CODES_TRUNCATED;
				return;
			}
			_uUnwind.ui32EpilogCount = ui32Ext & 0xFFFF;
			ui32CodeWords = (ui32Ext >> 16) & 0xFF;
			ui32HeaderSize = 8;
		}
		_uUnwind.vSegments.push_back( { ui32HeaderSize == 8 ? _DEC_WS_E8881DC9_Header__extended_ : _DEC_WS_69DEADF7_Header, 0, ui32HeaderSize, MX_SG_HEADER } );
		if ( _uUnwind.ui8Version != 0 ) {
			_uUnwind.ui32Problems |= MX_P_VERSION;
			return;
		}
		_uUnwind.ui8Flags = bX ? MX_UF_EHANDLER : 0;
		_uUnwind.ui32CodeBytes = ui32CodeWords * 4;
		uint32_t ui32Off = ui32HeaderSize;
		if ( !_uUnwind.bE ) {
			const uint32_t ui32Scopes = std::min<uint32_t>( _uUnwind.ui32EpilogCount, 1024 );
			for ( uint32_t I = 0; I < ui32Scopes; ++I ) {
				uint32_t ui32Scope = 0;
				if ( !Read32( uint64_t( _uUnwind.ui32Rva ) + ui32Off, ui32Scope ) ) {
					_uUnwind.ui32Problems |= MX_P_CODES_TRUNCATED;
					break;
				}
				MX_EPILOG eEpilog;
				if ( bArm64 ) {
					eEpilog.ui32StartOffset = (ui32Scope & 0x3FFFF) * 4;
					eEpilog.ui32StartIndex = (ui32Scope >> 22) & 0x3FF;
				}
				else {
					eEpilog.ui32StartOffset = (ui32Scope & 0x3FFFF) * 2;
					eEpilog.ui32Condition = (ui32Scope >> 20) & 0xF;
					eEpilog.ui32StartIndex = (ui32Scope >> 24) & 0xFF;
				}
				_uUnwind.vEpilogs.push_back( eEpilog );
				_uUnwind.vSegments.push_back( { _DEC_WS_BAE3351B_Epilog_scope_ + Dec( I + 1 ), ui32Off, 4, MX_SG_EPILOG } );
				ui32Off += 4;
			}
			ui32Off = ui32HeaderSize + _uUnwind.ui32EpilogCount * 4;
		}
		const uint32_t ui32CodeStart = ui32Off;
		std::vector<uint8_t> vCodes( _uUnwind.ui32CodeBytes );
		if ( _uUnwind.ui32CodeBytes && !Read( uint64_t( _uUnwind.ui32Rva ) + ui32CodeStart, vCodes.data(), _uUnwind.ui32CodeBytes ) ) {
			_uUnwind.ui32Problems |= MX_P_CODES_TRUNCATED;
			const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( uint64_t( _uUnwind.ui32Rva ) + ui32CodeStart, vCodes.data(), vCodes.size() );
			vCodes.resize( size_t( std::min<uint64_t>( ui64Got, vCodes.size() ) ) );
		}
		const uint32_t ui32Avail = uint32_t( vCodes.size() );
		auto fDecode = [&]( uint32_t _ui32Start, uint32_t _ui32Phase ) {
			if ( _ui32Start >= ui32Avail ) {
				_uUnwind.ui32Problems |= MX_P_OPCODE;
				return;
			}
			const bool bOk = bArm64 ? DecodeArm64Codes( vCodes.data(), ui32Avail, _ui32Start, _ui32Phase, _uUnwind.vOperations ) :
				DecodeArmCodes( vCodes.data(), ui32Avail, _ui32Start, _ui32Phase, _uUnwind.vOperations );
			if ( !bOk ) { _uUnwind.ui32Problems |= MX_P_OPCODE; }
		};
		if ( ui32Avail ) {
			fDecode( 0, 0 );
			_uUnwind.sPrologOperations = _uUnwind.vOperations.size();
			if ( _uUnwind.bE ) { fDecode( _uUnwind.ui32EpilogCount, 1 ); }
			else {
				for ( size_t I = 0; I < _uUnwind.vEpilogs.size() && I < 64; ++I ) { fDecode( _uUnwind.vEpilogs[I].ui32StartIndex, uint32_t( I + 1 ) ); }
			}
		}
		std::vector<bool> vCovered( ui32Avail, false );
		for ( auto & aOp : _uUnwind.vOperations ) {
			if ( aOp.ui32Phase == 0 || !vCovered[aOp.ui32Index] ) {
				bool bNew = true;
				for ( uint32_t J = 0; J < aOp.ui32Slots && aOp.ui32Index + J < ui32Avail; ++J ) {
					if ( vCovered[aOp.ui32Index+J] ) { bNew = false; }
				}
				if ( bNew ) {
					_uUnwind.vSegments.push_back( { aOp.wsName, ui32CodeStart + aOp.ui32Index, aOp.ui32Slots, MX_SG_OPERATION } );
					for ( uint32_t J = 0; J < aOp.ui32Slots && aOp.ui32Index + J < ui32Avail; ++J ) { vCovered[aOp.ui32Index+J] = true; }
				}
			}
		}
		for ( uint32_t I = 0; I < ui32Avail; ) {
			if ( vCovered[I] ) {
				++I;
				continue;
			}
			uint32_t ui32End = I;
			while ( ui32End < ui32Avail && !vCovered[ui32End] ) { ++ui32End; }
			_uUnwind.vSegments.push_back( { _DEC_WS_37665420_Unused_code_bytes, ui32CodeStart + I, ui32End - I, MX_SG_PADDING } );
			I = ui32End;
		}
		uint32_t ui32Size = ui32CodeStart + _uUnwind.ui32CodeBytes;
		if ( bX ) {
			DecodeHandler( _uUnwind, _uUnwind.ui32Rva + ui32Size );
			if ( _uUnwind.bHandler ) { ui32Size += 4; }
		}
		uint32_t ui32Extent = ui32Size;
		for ( auto & aSeg : _uUnwind.vSegments ) { ui32Extent = std::max( ui32Extent, aSeg.ui32Start + aSeg.ui32Size ); }
		ui32Extent = std::min<uint32_t>( ui32Extent, 4096 );
		_uUnwind.vBytes.resize( ui32Extent );
		const uint64_t ui64Read = m_ppoPe->ReadRelocBytes( _uUnwind.ui32Rva, _uUnwind.vBytes.data(), ui32Extent );
		_uUnwind.vBytes.resize( size_t( std::min<uint64_t>( ui64Read, ui32Extent ) ) );
		std::sort( _uUnwind.vSegments.begin(), _uUnwind.vSegments.end(), []( const MX_SEGMENT &_sA, const MX_SEGMENT &_sB ) { return _sA.ui32Start < _sB.ui32Start; } );
	}

	/**
	 * Decodes ARM64 unwind codes.
	 *
	 * \param _pui8Codes The code bytes.
	 * \param _ui32Size The number of bytes.
	 * \param _ui32Start The first byte to decode.
	 * \param _ui32Phase The phase (0 for the prolog).
	 * \param _vOut Receives the operations (decoding stops at an end code).
	 * \return Returns true if every code was valid.
	 **/
	bool CPeExceptions::DecodeArm64Codes( const uint8_t * _pui8Codes, uint32_t _ui32Size, uint32_t _ui32Start, uint32_t _ui32Phase, std::vector<MX_OPERATION> &_vOut ) {
		bool bAllValid = true;
		const bool bEpilog = _ui32Phase != 0;
		const std::wstring wsStr = bEpilog ? _DEC_WS_390DCFE7_ldr_ : _DEC_WS_2D512B5E_str_;
		const std::wstring wsStp = bEpilog ? _DEC_WS_0B3BAD65_ldp_ : _DEC_WS_1F6749DC_stp_;
		auto fX = []( uint32_t _ui32R ) { return _ui32R == 29 ? _DEC_WS_227BAFE2_fp : (_ui32R == 30 ? _DEC_WS_369A2644_lr : (_DEC_WS_8CDC1683_x + Dec( _ui32R ))); };
		auto fPre = [&]( uint32_t _ui32Off ) { return bEpilog ? (_DEC_WS_F709C0B8__sp____ + Dec( _ui32Off )) : (_DEC_WS_E10580E1__sp____ + Dec( _ui32Off ) + _DEC_WS_02A521B8___); };
		auto fAt = []( uint32_t _ui32Off ) { return _DEC_WS_04728940__sp___ + Dec( _ui32Off ) + _DEC_WS_C7D8C2C4__; };
		const std::wstring wsSub = bEpilog ? _DEC_WS_E1231CCD_add_sp__sp___ : _DEC_WS_4A70648C_sub_sp__sp___;
		for ( uint32_t I = _ui32Start; I < _ui32Size && _vOut.size() < 1024; ) {
			MX_OPERATION oOp;
			oOp.ui32Phase = _ui32Phase;
			oOp.ui32Index = I;
			const uint8_t ui8B0 = _pui8Codes[I];
			oOp.ui8Opcode = ui8B0;
			uint32_t ui32Len = 1;
			if ( ui8B0 >= 0xC0 && ui8B0 <= 0xDF ) { ui32Len = 2; }
			else if ( ui8B0 == 0xE0 ) { ui32Len = 4; }
			else if ( ui8B0 == 0xE2 ) { ui32Len = 2; }
			else if ( ui8B0 == 0xE7 ) { ui32Len = 3; }
			else if ( ui8B0 >= 0xF8 && ui8B0 <= 0xFB ) { ui32Len = 2 + (ui8B0 - 0xF8); }
			oOp.ui32Slots = ui32Len;
			if ( I + ui32Len > _ui32Size ) {
				oOp.bValid = false;
				oOp.wsName = _DEC_WS_7538E6E8_truncated;
				oOp.wsText = _DEC_WS_44A9129E_The_code_extends_beyond_the_code_array;
				_vOut.push_back( oOp );
				return false;
			}
			const uint8_t ui8B1 = ui32Len > 1 ? _pui8Codes[I+1] : 0;
			for ( uint32_t J = 0; J < ui32Len; ++J ) {
				if ( J ) { oOp.wsBytes.push_back( L' ' ); }
				oOp.wsBytes += Hex( _pui8Codes[I+J], 2 ).substr( 2 );
			}
			bool bStop = false;
			if ( ui8B0 < 0x20 ) {
				oOp.wsName = _DEC_WS_4EA23E73_alloc_s;
				oOp.wsText = wsSub + Dec( uint32_t( ui8B0 ) * 16 );
			}
			else if ( ui8B0 < 0x40 ) {
				oOp.wsName = _DEC_WS_6ABD1F62_save_r19r20_x;
				oOp.wsText = wsStp + _DEC_WS_1FD952D1_x19__x20__ + fPre( uint32_t( ui8B0 & 0x1F ) * 8 );
			}
			else if ( ui8B0 < 0x80 ) {
				oOp.wsName = _DEC_WS_635B9C4D_save_fplr;
				oOp.wsText = wsStp + _DEC_WS_0ABBF3D4_fp__lr__ + fAt( uint32_t( ui8B0 & 0x3F ) * 8 );
			}
			else if ( ui8B0 < 0xC0 ) {
				oOp.wsName = _DEC_WS_9E4A2716_save_fplr_x;
				oOp.wsText = wsStp + _DEC_WS_0ABBF3D4_fp__lr__ + fPre( (uint32_t( ui8B0 & 0x3F ) + 1) * 8 );
			}
			else if ( ui8B0 < 0xC8 ) {
				oOp.wsName = _DEC_WS_B4AD0310_alloc_m;
				oOp.wsText = wsSub + Dec( ((uint32_t( ui8B0 & 7 ) << 8) | ui8B1) * 16 );
			}
			else if ( ui8B0 < 0xD0 ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 3 ) << 2) | (ui8B1 >> 6), ui32Z = ui8B1 & 0x3F;
				const bool bWb = ui8B0 >= 0xCC;
				oOp.wsName = bWb ? _DEC_WS_7A882C06_save_regp_x : _DEC_WS_AB3785F9_save_regp;
				oOp.wsText = wsStp + fX( 19 + ui32X ) + _DEC_WS_43865999___ + fX( 20 + ui32X ) + _DEC_WS_43865999___ + (bWb ? fPre( (ui32Z + 1) * 8 ) : fAt( ui32Z * 8 ));
				if ( 20 + ui32X > 30 ) { oOp.bValid = false; }
			}
			else if ( ui8B0 < 0xD4 ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 3 ) << 2) | (ui8B1 >> 6);
				oOp.wsName = _DEC_WS_E9D2D079_save_reg;
				oOp.wsText = wsStr + fX( 19 + ui32X ) + _DEC_WS_43865999___ + fAt( uint32_t( ui8B1 & 0x3F ) * 8 );
			}
			else if ( ui8B0 < 0xD6 ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 1 ) << 3) | (ui8B1 >> 5);
				oOp.wsName = _DEC_WS_5A0A53D3_save_reg_x;
				oOp.wsText = wsStr + fX( 19 + ui32X ) + _DEC_WS_43865999___ + fPre( (uint32_t( ui8B1 & 0x1F ) + 1) * 8 );
			}
			else if ( ui8B0 < 0xD8 ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 1 ) << 2) | (ui8B1 >> 6);
				oOp.wsName = _DEC_WS_2877DA75_save_lrpair;
				oOp.wsText = wsStp + fX( 19 + 2 * ui32X ) + _DEC_WS_24B7F409___lr__ + fAt( uint32_t( ui8B1 & 0x3F ) * 8 );
			}
			else if ( ui8B0 < 0xDC ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 1 ) << 2) | (ui8B1 >> 6), ui32Z = ui8B1 & 0x3F;
				const bool bWb = ui8B0 >= 0xDA;
				oOp.wsName = bWb ? _DEC_WS_B65D3E9A_save_fregp_x : _DEC_WS_1864ED10_save_fregp;
				oOp.wsText = wsStp + _DEC_WS_98DD4ACC_d + Dec( 8 + ui32X ) + _DEC_WS_114DE775___d + Dec( 9 + ui32X ) + _DEC_WS_43865999___ + (bWb ? fPre( (ui32Z + 1) * 8 ) : fAt( ui32Z * 8 ));
			}
			else if ( ui8B0 < 0xDE ) {
				const uint32_t ui32X = (uint32_t( ui8B0 & 1 ) << 2) | (ui8B1 >> 6);
				oOp.wsName = _DEC_WS_DCC01781_save_freg;
				oOp.wsText = wsStr + _DEC_WS_98DD4ACC_d + Dec( 8 + ui32X ) + _DEC_WS_43865999___ + fAt( uint32_t( ui8B1 & 0x3F ) * 8 );
			}
			else if ( ui8B0 == 0xDE ) {
				oOp.wsName = _DEC_WS_836F5A67_save_freg_x;
				oOp.wsText = wsStr + _DEC_WS_98DD4ACC_d + Dec( 8 + (ui8B1 >> 5) ) + _DEC_WS_43865999___ + fPre( (uint32_t( ui8B1 & 0x1F ) + 1) * 8 );
			}
			else if ( ui8B0 == 0xDF ) {
				oOp.wsName = _DEC_WS_377E86D7_alloc_z;
				oOp.wsText = _DEC_WS_10FFE6A4_addvl_sp__sp___ + (bEpilog ? Dec( ui8B1 ) : Dec( -int64_t( ui8B1 ) ));
			}
			else if ( ui8B0 == 0xE0 ) {
				oOp.wsName = _DEC_WS_C3AA3386_alloc_l;
				oOp.wsText = wsSub + Dec( ((uint32_t( _pui8Codes[I+1] ) << 16) | (uint32_t( _pui8Codes[I+2] ) << 8) | _pui8Codes[I+3]) * 16ULL );
			}
			else if ( ui8B0 == 0xE1 ) {
				oOp.wsName = _DEC_WS_8DB9C5AA_set_fp;
				oOp.wsText = bEpilog ? _DEC_WS_24A47C93_mov_sp__fp : _DEC_WS_400A09AF_mov_fp__sp;
			}
			else if ( ui8B0 == 0xE2 ) {
				oOp.wsName = _DEC_WS_AEDE1815_add_fp;
				oOp.wsText = bEpilog ? (_DEC_WS_E2707C7E_sub_sp__fp___ + Dec( uint32_t( ui8B1 ) * 8 )) : (_DEC_WS_07741BF3_add_fp__sp___ + Dec( uint32_t( ui8B1 ) * 8 ));
			}
			else if ( ui8B0 == 0xE3 ) {
				oOp.wsName = _DEC_WS_0F68396C_nop;
				oOp.wsText = _DEC_WS_0F68396C_nop;
			}
			else if ( ui8B0 == 0xE4 ) {
				oOp.wsName = _DEC_WS_00FC33B1_end;
				oOp.wsText = _DEC_WS_00FC33B1_end;
				bStop = true;
			}
			else if ( ui8B0 == 0xE5 ) {
				oOp.wsName = _DEC_WS_EA4F9D95_end_c;
				oOp.wsText = _DEC_WS_BFDCE83E_end_of_chained_scope;
				bStop = true;
			}
			else if ( ui8B0 == 0xE6 ) {
				oOp.wsName = _DEC_WS_7BCFA759_save_next;
				oOp.wsText = _DEC_WS_A1C0DF1E_save_the_next_register_pair;
			}
			else if ( ui8B0 == 0xE7 ) {
				const uint8_t ui8B2 = _pui8Codes[I+2];
				const bool bPair = (ui8B1 & 0x40) != 0, bWb = (ui8B1 & 0x20) != 0;
				const uint32_t ui32Reg = ui8B1 & 0x1F, ui32Type = ui8B2 >> 6;
				const uint32_t ui32Scale = (bPair || bWb || ui32Type == 2) ? 16 : 8;
				const std::wstring wsPrefix = ui32Type == 0 ? _DEC_WS_8CDC1683_x : (ui32Type == 1 ? _DEC_WS_98DD4ACC_d : _DEC_WS_F500AE27_q);
				oOp.wsName = _DEC_WS_3C446FDB_save_any_reg;
				oOp.wsText = (bPair ? wsStp : wsStr) + wsPrefix + Dec( ui32Reg ) + (bPair ? (_DEC_WS_43865999___ + wsPrefix + Dec( ui32Reg + 1 )) : std::wstring()) + _DEC_WS_43865999___ +
					(bWb ? fPre( (uint32_t( ui8B2 & 0x3F ) + 1) * ui32Scale ) : fAt( uint32_t( ui8B2 & 0x3F ) * ui32Scale ));
				if ( (ui8B1 & 0x80) || ui32Type == 3 ) { oOp.bValid = false; }
			}
			else if ( ui8B0 >= 0xE8 && ui8B0 <= 0xEC ) {
				const std::wstring wsNames[5] = { _DEC_WS_210A56DB_MSFT_OP_TRAP_FRAME, _DEC_WS_491527BF_MSFT_OP_MACHINE_FRAME, _DEC_WS_A28EBA1C_MSFT_OP_CONTEXT, _DEC_WS_211B37C9_MSFT_OP_EC_CONTEXT, _DEC_WS_EED79601_MSFT_OP_CLEAR_UNWOUND_TO_CALL };
				const std::wstring wsTexts[5] = { _DEC_WS_4622182F_trap_frame, _DEC_WS_660340AA_machine_frame, _DEC_WS_E25D857E_context, _DEC_WS_E27B3D9D_ARM64EC_context, _DEC_WS_A64CA61F_clear_unwound_to_call };
				oOp.wsName = wsNames[ui8B0 - 0xE8];
				oOp.wsText = wsTexts[ui8B0 - 0xE8];
			}
			else if ( ui8B0 == 0xFC ) {
				oOp.wsName = _DEC_WS_505B3225_pac_sign_lr;
				oOp.wsText = bEpilog ? _DEC_WS_BE7ABE9C_autibsp : _DEC_WS_355422F9_pacibsp;
			}
			else {
				oOp.wsName = _DEC_WS_4DA2EBC2_reserved;
				oOp.wsText = _DEC_WS_EF4CB9AC_Reserved_code;
				oOp.bValid = false;
			}
			if ( !oOp.bValid ) { bAllValid = false; }
			I += ui32Len;
			_vOut.push_back( std::move( oOp ) );
			if ( bStop ) { break; }
		}
		return bAllValid;
	}

	/**
	 * Decodes ARM unwind codes.
	 *
	 * \param _pui8Codes The code bytes.
	 * \param _ui32Size The number of bytes.
	 * \param _ui32Start The first byte to decode.
	 * \param _ui32Phase The phase (0 for the prolog).
	 * \param _vOut Receives the operations (decoding stops at an end code).
	 * \return Returns true if every code was valid.
	 **/
	bool CPeExceptions::DecodeArmCodes( const uint8_t * _pui8Codes, uint32_t _ui32Size, uint32_t _ui32Start, uint32_t _ui32Phase, std::vector<MX_OPERATION> &_vOut ) {
		bool bAllValid = true;
		const bool bEpilog = _ui32Phase != 0;
		auto fList = []( uint32_t _ui32Mask, bool _bLr, bool _bPc, wchar_t _wcPrefix ) {
			std::wstring wsRet( 1, L'{' );
			bool bFirst = true;
			for ( uint32_t I = 0; I < 32; ) {
				if ( !(_ui32Mask & (1U << I)) ) {
					++I;
					continue;
				}
				uint32_t ui32End = I;
				while ( ui32End + 1 < 32 && (_ui32Mask & (1U << (ui32End + 1))) ) { ++ui32End; }
				if ( !bFirst ) { wsRet += _DEC_WS_43865999___; }
				bFirst = false;
				wsRet += std::wstring( 1, _wcPrefix ) + Dec( I );
				if ( ui32End > I ) { wsRet += _DEC_WS_97DDB3F8__ + std::wstring( 1, _wcPrefix ) + Dec( ui32End ); }
				I = ui32End + 1;
			}
			if ( _bLr ) {
				if ( !bFirst ) { wsRet += _DEC_WS_43865999___; }
				wsRet += _bPc ? _DEC_WS_BA5D5BEB_pc : _DEC_WS_369A2644_lr;
			}
			wsRet.push_back( L'}' );
			return wsRet;
		};
		const std::wstring wsPush = bEpilog ? _DEC_WS_19D0B716_pop : _DEC_WS_5F3A1664_push;
		const std::wstring wsVPush = bEpilog ? _DEC_WS_89814E58_vpop : _DEC_WS_CECE2B0A_vpush;
		const std::wstring wsSub = bEpilog ? _DEC_WS_FD1A73E7_add : _DEC_WS_580282DC_sub;
		for ( uint32_t I = _ui32Start; I < _ui32Size && _vOut.size() < 1024; ) {
			MX_OPERATION oOp;
			oOp.ui32Phase = _ui32Phase;
			oOp.ui32Index = I;
			const uint8_t ui8B0 = _pui8Codes[I];
			oOp.ui8Opcode = ui8B0;
			uint32_t ui32Len = 1;
			if ( (ui8B0 >= 0x80 && ui8B0 <= 0xBF) || (ui8B0 >= 0xE8 && ui8B0 <= 0xEF) || ui8B0 == 0xF5 || ui8B0 == 0xF6 ) { ui32Len = 2; }
			else if ( ui8B0 == 0xF7 || ui8B0 == 0xF9 ) { ui32Len = 3; }
			else if ( ui8B0 == 0xF8 || ui8B0 == 0xFA ) { ui32Len = 4; }
			oOp.ui32Slots = ui32Len;
			if ( I + ui32Len > _ui32Size ) {
				oOp.bValid = false;
				oOp.wsName = _DEC_WS_7538E6E8_truncated;
				oOp.wsText = _DEC_WS_44A9129E_The_code_extends_beyond_the_code_array;
				_vOut.push_back( oOp );
				return false;
			}
			for ( uint32_t J = 0; J < ui32Len; ++J ) {
				if ( J ) { oOp.wsBytes.push_back( L' ' ); }
				oOp.wsBytes += Hex( _pui8Codes[I+J], 2 ).substr( 2 );
			}
			const uint8_t ui8B1 = ui32Len > 1 ? _pui8Codes[I+1] : 0;
			bool bStop = false;
			if ( ui8B0 < 0x80 ) {
				oOp.wsName = _DEC_WS_4EA23E73_alloc_s;
				oOp.wsText = wsSub + _DEC_WS_7F00F0BF__sp____ + Dec( ui8B0 ) + _DEC_WS_09B9BA38____4_;
			}
			else if ( ui8B0 < 0xC0 ) {
				const uint32_t ui32Mask = (uint32_t( ui8B0 & 0x1F ) << 8) | ui8B1;
				oOp.wsName = _DEC_WS_E8718FCE_save_regs_w;
				oOp.wsText = wsPush + _DEC_WS_96827D01__w_ + fList( ui32Mask, (ui8B0 & 0x20) != 0, bEpilog, L'r' );
				if ( !ui32Mask && !(ui8B0 & 0x20) ) { oOp.bValid = false; }
			}
			else if ( ui8B0 < 0xD0 ) {
				oOp.wsName = _DEC_WS_BA0C23BE_set_sp;
				oOp.wsText = bEpilog ? (_DEC_WS_056F91D8_mov_sp__r + Dec( ui8B0 & 0xF )) : (_DEC_WS_BF3683E4_mov_r + Dec( ui8B0 & 0xF ) + _DEC_WS_A7FAD273___sp);
				if ( (ui8B0 & 0xF) == 13 || (ui8B0 & 0xF) == 15 ) { oOp.bValid = false; }
			}
			else if ( ui8B0 < 0xD8 ) {
				oOp.wsName = _DEC_WS_EC53404A_save_r4_rN;
				oOp.wsText = wsPush + _DEC_WS_E96CCF45__ + fList( ((1U << (5 + (ui8B0 & 3))) - 1) & ~0xFU, (ui8B0 & 4) != 0, bEpilog, L'r' );
			}
			else if ( ui8B0 < 0xE0 ) {
				oOp.wsName = _DEC_WS_CED1BDB7_save_r4_rN_w;
				oOp.wsText = wsPush + _DEC_WS_96827D01__w_ + fList( ((1U << (9 + (ui8B0 & 3))) - 1) & ~0xFU, (ui8B0 & 4) != 0, bEpilog, L'r' );
			}
			else if ( ui8B0 < 0xE8 ) {
				oOp.wsName = _DEC_WS_55BD2807_save_d8_dN;
				oOp.wsText = wsVPush + _DEC_WS_E96CCF45__ + fList( ((1U << (9 + (ui8B0 & 7))) - 1) & ~0xFFU, false, false, L'd' );
			}
			else if ( ui8B0 < 0xEC ) {
				oOp.wsName = _DEC_WS_615040BD_alloc_m_w;
				oOp.wsText = wsSub + _DEC_WS_0CF38455_w_sp__sp____ + Dec( (uint32_t( ui8B0 & 3 ) << 8) | ui8B1 ) + _DEC_WS_09B9BA38____4_;
			}
			else if ( ui8B0 < 0xEE ) {
				oOp.wsName = _DEC_WS_323ED443_save_regs;
				oOp.wsText = wsPush + _DEC_WS_E96CCF45__ + fList( ui8B1, (ui8B0 & 1) != 0, bEpilog, L'r' );
			}
			else if ( ui8B0 == 0xEE ) {
				oOp.wsName = _DEC_WS_900E5C84_microsoft_specific;
				oOp.wsText = (ui8B1 & 0xF0) ? _DEC_WS_B4D48994_Reserved : (_DEC_WS_D711A591_Microsoft_specific_ + Dec( ui8B1 & 0xF ));
				if ( ui8B1 & 0xF0 ) { oOp.bValid = false; }
			}
			else if ( ui8B0 == 0xEF ) {
				oOp.wsName = _DEC_WS_E98D865F_save_lr;
				oOp.wsText = (ui8B1 & 0xF0) ? _DEC_WS_B4D48994_Reserved : (bEpilog ? (_DEC_WS_8636ED11_ldr_w_lr___sp_____ + Dec( ui8B1 & 0xF ) + _DEC_WS_09B9BA38____4_) : (_DEC_WS_5B1A690C_str_w_lr___sp_____ + Dec( ui8B1 & 0xF ) + _DEC_WS_3E8ECE68____4___));
				if ( ui8B1 & 0xF0 ) { oOp.bValid = false; }
			}
			else if ( ui8B0 < 0xF5 ) {
				oOp.wsName = _DEC_WS_4DA2EBC2_reserved;
				oOp.wsText = _DEC_WS_EF4CB9AC_Reserved_code;
				oOp.bValid = false;
			}
			else if ( ui8B0 == 0xF5 || ui8B0 == 0xF6 ) {
				const uint32_t ui32Base = ui8B0 == 0xF6 ? 16 : 0;
				const uint32_t ui32S = ui32Base + (ui8B1 >> 4), ui32E = ui32Base + (ui8B1 & 0xF);
				oOp.wsName = ui8B0 == 0xF6 ? _DEC_WS_D13CB730_save_d16_dN : _DEC_WS_2E48818D_save_dS_dE;
				oOp.wsText = wsVPush + _DEC_WS_41189A8E___d + Dec( ui32S ) + (ui32E > ui32S ? _DEC_WS_2B2CED51__d + Dec( ui32E ) : std::wstring()) + std::wstring( 1, L'}' );
				if ( ui32E < ui32S ) { oOp.bValid = false; }
			}
			else if ( ui8B0 >= 0xF7 && ui8B0 <= 0xFA ) {
				uint32_t ui32X = 0;
				for ( uint32_t J = 1; J < ui32Len; ++J ) { ui32X = (ui32X << 8) | _pui8Codes[I+J]; }
				oOp.wsName = (ui8B0 <= 0xF8) ? _DEC_WS_C3AA3386_alloc_l : _DEC_WS_60922A8A_alloc_l_w;
				oOp.wsText = wsSub + ((ui8B0 <= 0xF8) ? _DEC_WS_4C739BAD__sp__sp____ : _DEC_WS_31CA43FD__w_sp__sp____) + Dec( ui32X ) + _DEC_WS_09B9BA38____4_;
			}
			else if ( ui8B0 == 0xFB ) {
				oOp.wsName = _DEC_WS_0F68396C_nop;
				oOp.wsText = _DEC_WS_0F68396C_nop;
			}
			else if ( ui8B0 == 0xFC ) {
				oOp.wsName = _DEC_WS_24D61430_nop_w;
				oOp.wsText = _DEC_WS_12F25C87_nop_w;
			}
			else {
				oOp.wsName = _DEC_WS_00FC33B1_end;
				oOp.wsText = ui8B0 == 0xFD ? _DEC_WS_C7B1630E_end__16_bit_branch_ : (ui8B0 == 0xFE ? _DEC_WS_E666CD35_end__32_bit_branch_ : _DEC_WS_00FC33B1_end);
				bStop = true;
			}
			if ( !oOp.bValid ) { bAllValid = false; }
			I += ui32Len;
			_vOut.push_back( std::move( oOp ) );
			if ( bStop ) { break; }
		}
		return bAllValid;
	}

	/**
	 * Decodes packed ARM64 or ARM unwind data into an entry.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeExceptions::DecodePacked( MX_ENTRY &_eEntry ) const {
		const uint32_t ui32W = _eEntry.ui32UnwindField;
		auto fRow = [&]( const std::wstring &_wsLabel, const std::wstring &_wsValue ) { _eEntry.vPacked.push_back( { _wsLabel, _wsValue } ); };
		fRow( _DEC_WS_71C644A4_Flag, Dec( ui32W & 3 ) + ((ui32W & 3) == 1 ? _DEC_WS_5E21A1A1___packed_ : ((ui32W & 3) == 2 ? _DEC_WS_367D45B9___packed_fragment__no_prolog_ : _DEC_WS_B20F1F27___reserved_)) );
		if ( m_ui32Arch == MX_A_ARM64 ) {
			const uint32_t ui32RegF = (ui32W >> 13) & 7, ui32RegI = (ui32W >> 16) & 0xF, ui32H = (ui32W >> 20) & 1, ui32Cr = (ui32W >> 21) & 3, ui32Frame = (ui32W >> 23) & 0x1FF;
			fRow( _DEC_WS_AD7DE8AD_FunctionLength, Dec( ((ui32W >> 2) & 0x7FF) * 4 ) + _DEC_WS_C1D51046__bytes );
			fRow( _DEC_WS_BB5F083B_RegF, Dec( ui32RegF ) + (ui32RegF ? (_DEC_WS_9EBB7147___d8 + std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_98DD4ACC_d + Dec( 8 + ui32RegF ) + _DEC_WS_385E0734__saved_) : _DEC_WS_2BF115D2___no_FP_registers_) );
			fRow( _DEC_WS_2BE015AA_RegI, Dec( ui32RegI ) + (ui32RegI ? (_DEC_WS_A1DFE99A___x19 + (ui32RegI > 1 ? std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_8CDC1683_x + Dec( 18 + ui32RegI ) : std::wstring()) + _DEC_WS_385E0734__saved_) : _DEC_WS_DB27A889___no_integer_registers_) );
			fRow( _DEC_WS_AA05262F_H, Dec( ui32H ) + (ui32H ? _DEC_WS_7617A428___x0 + std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_D6716BEA_x7_homed_ : std::wstring()) );
			const std::wstring wsCr[4] = { _DEC_WS_BC0BB4C2___unchained_, _DEC_WS_FFED8D7C___unchained__lr_saved_, _DEC_WS_1E4FA58C___chained__signed_return_address_, _DEC_WS_F28F9830___chained_ };
			fRow( _DEC_WS_1FE83EE1_CR, Dec( ui32Cr ) + wsCr[ui32Cr] );
			fRow( _DEC_WS_1B3B0F6E_FrameSize, Dec( ui32Frame * 16 ) + _DEC_WS_C1D51046__bytes );
			const uint32_t ui32IntSz = 8 * ui32RegI + (ui32Cr == 1 ? 8 : 0);
			const uint32_t ui32FpSz = ui32RegF ? 8 * (ui32RegF + 1) : 0;
			const uint32_t ui32SavSz = (ui32IntSz + ui32FpSz + 64 * ui32H + 0xF) & ~0xFU;
			fRow( _DEC_WS_23C3A31C_Register_Save_Area, Dec( ui32SavSz ) + _DEC_WS_C1D51046__bytes );
			fRow( _DEC_WS_7F668C4B_Local_Area, Dec( int64_t( ui32Frame * 16 ) - int64_t( ui32SavSz ) ) + _DEC_WS_C1D51046__bytes );
			if ( ui32Frame * 16 < ui32SavSz ) { _eEntry.ui32Problems |= MX_P_FLAGS; }
			else {
				std::vector<std::wstring> vExec;
				const uint32_t ui32LocSz = ui32Frame * 16 - ui32SavSz;
				auto fReg = []( uint32_t _ui32R ) { return _DEC_WS_8CDC1683_x + Dec( _ui32R ); };
				bool bFirst = true;
				auto fAddr = [&]( uint32_t _ui32Off ) {
					if ( bFirst ) {
						bFirst = false;
						return _DEC_WS_E10580E1__sp____ + Dec( ui32SavSz ) + _DEC_WS_02A521B8___;
					}
					return _DEC_WS_04728940__sp___ + Dec( _ui32Off ) + _DEC_WS_C7D8C2C4__;
				};
				if ( ui32Cr == 2 ) { vExec.push_back( _DEC_WS_355422F9_pacibsp ); }
				uint32_t ui32Off = 0;
				const uint32_t ui32IntRegs = ui32RegI + (ui32Cr == 1 ? 1 : 0);
				for ( uint32_t I = 0; I < ui32IntRegs; I += 2 ) {
					const std::wstring wsA = (I < ui32RegI) ? fReg( 19 + I ) : _DEC_WS_369A2644_lr;
					if ( I + 1 < ui32IntRegs ) {
						const std::wstring wsB = (I + 1 < ui32RegI) ? fReg( 20 + I ) : _DEC_WS_369A2644_lr;
						vExec.push_back( _DEC_WS_1F6749DC_stp_ + wsA + _DEC_WS_43865999___ + wsB + _DEC_WS_43865999___ + fAddr( ui32Off ) );
					}
					else { vExec.push_back( _DEC_WS_2D512B5E_str_ + wsA + _DEC_WS_43865999___ + fAddr( ui32Off ) ); }
					ui32Off += 16;
				}
				ui32Off = ui32IntSz;
				const uint32_t ui32FpRegs = ui32RegF ? ui32RegF + 1 : 0;
				for ( uint32_t I = 0; I < ui32FpRegs; I += 2 ) {
					if ( I + 1 < ui32FpRegs ) { vExec.push_back( _DEC_WS_17A7B37A_stp_d + Dec( 8 + I ) + _DEC_WS_114DE775___d + Dec( 9 + I ) + _DEC_WS_43865999___ + fAddr( ui32Off ) ); }
					else { vExec.push_back( _DEC_WS_14236714_str_d + Dec( 8 + I ) + _DEC_WS_43865999___ + fAddr( ui32Off ) ); }
					ui32Off += 16;
				}
				ui32Off = ui32IntSz + ui32FpSz;
				for ( uint32_t I = 0; I < 8 && ui32H; I += 2 ) {
					vExec.push_back( _DEC_WS_1F6749DC_stp_ + fReg( I ) + _DEC_WS_43865999___ + fReg( I + 1 ) + _DEC_WS_43865999___ + fAddr( ui32Off ) );
					ui32Off += 16;
				}
				if ( ui32Cr == 2 || ui32Cr == 3 ) {
					if ( ui32LocSz <= 512 ) { vExec.push_back( _DEC_WS_AC5A3429_stp_x29__lr___sp____ + Dec( ui32LocSz ) + _DEC_WS_02A521B8___ ); }
					else {
						if ( ui32LocSz > 4080 ) {
							vExec.push_back( _DEC_WS_1A47622A_sub_sp__sp___4080 );
							vExec.push_back( _DEC_WS_4A70648C_sub_sp__sp___ + Dec( ui32LocSz - 4080 ) );
						}
						else { vExec.push_back( _DEC_WS_4A70648C_sub_sp__sp___ + Dec( ui32LocSz ) ); }
						vExec.push_back( _DEC_WS_7AAA6C80_stp_x29__lr___sp___0_ );
					}
					vExec.push_back( _DEC_WS_165E0255_mov_x29__sp );
				}
				else if ( ui32LocSz > 4080 ) {
					vExec.push_back( _DEC_WS_1A47622A_sub_sp__sp___4080 );
					vExec.push_back( _DEC_WS_4A70648C_sub_sp__sp___ + Dec( ui32LocSz - 4080 ) );
				}
				else if ( ui32LocSz ) { vExec.push_back( _DEC_WS_4A70648C_sub_sp__sp___ + Dec( ui32LocSz ) ); }
				for ( size_t I = vExec.size(); I-- > 0; ) {
					MX_OPERATION oOp;
					oOp.ui32Index = uint32_t( vExec.size() - 1 - I );
					oOp.ui32Slots = 0;
					oOp.wsName = _DEC_WS_7DB90C06_derived;
					oOp.wsText = vExec[I];
					_eEntry.vDerived.push_back( oOp );
				}
			}
		}
		else {
			const uint32_t ui32Ret = (ui32W >> 13) & 3, ui32H = (ui32W >> 15) & 1, ui32Reg = (ui32W >> 16) & 7, ui32R = (ui32W >> 19) & 1;
			const uint32_t ui32L = (ui32W >> 20) & 1, ui32C = (ui32W >> 21) & 1, ui32Adjust = (ui32W >> 22) & 0x3FF;
			fRow( _DEC_WS_AD7DE8AD_FunctionLength, Dec( ((ui32W >> 2) & 0x7FF) * 2 ) + _DEC_WS_C1D51046__bytes );
			const std::wstring wsRet[4] = { _DEC_WS_D4B2422C___pop__pc__, _DEC_WS_5A0F5CAA___16_bit_branch_, _DEC_WS_7BD8F291___32_bit_branch_, _DEC_WS_F6C2B1F0___no_epilog_ };
			fRow( _DEC_WS_DF9B090B_Ret, Dec( ui32Ret ) + wsRet[ui32Ret] );
			fRow( _DEC_WS_AA05262F_H, Dec( ui32H ) + (ui32H ? _DEC_WS_8CF84CA2___r0 + std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_C715EF8E_r3_homed_ : std::wstring()) );
			std::wstring wsRegs;
			if ( ui32R == 0 ) { wsRegs = _DEC_WS_8B9588BB___r4 + (ui32Reg ? std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_6C09FF9D_r + Dec( 4 + ui32Reg ) : std::wstring()) + _DEC_WS_385E0734__saved_; }
			else if ( ui32Reg == 7 ) { wsRegs = _DEC_WS_AB5D34E4___no_registers_saved_; }
			else { wsRegs = _DEC_WS_9EBB7147___d8 + (ui32Reg ? std::wstring( 1, wchar_t( 0x2013 ) ) + _DEC_WS_98DD4ACC_d + Dec( 8 + ui32Reg ) : std::wstring()) + _DEC_WS_385E0734__saved_; }
			fRow( _DEC_WS_5B2548D5_Reg, Dec( ui32Reg ) + wsRegs );
			fRow( _DEC_WS_5767DF55_R, Dec( ui32R ) );
			fRow( _DEC_WS_AD68E236_L, Dec( ui32L ) + (ui32L ? _DEC_WS_40814108___lr_saved_ : std::wstring()) );
			fRow( _DEC_WS_3DD7FFA7_C, Dec( ui32C ) + (ui32C ? _DEC_WS_1F849352___frame_chain_through_r11_ : std::wstring()) );
			fRow( _DEC_WS_14D92F03_StackAdjust, ui32Adjust >= 0x3F4 ? (Hex( ui32Adjust, 3 ) + _DEC_WS_54F1B391___folded_into_push_pop_) : (Dec( ui32Adjust * 4 ) + _DEC_WS_C1D51046__bytes) );
			if ( ui32Ret == 0 && ui32L == 0 ) { _eEntry.ui32Problems |= MX_P_FLAGS; }
			uint32_t ui32Mask = 0;
			if ( ui32R == 0 ) { ui32Mask = ((1U << (5 + ui32Reg)) - 1) & ~0xFU; }
			if ( ui32C ) { ui32Mask |= 1U << 11; }
			auto fList = [&]( bool _bPc ) {
				std::wstring wsRet( 1, L'{' );
				bool bFirstReg = true;
				for ( uint32_t I = 0; I < 16; ) {
					if ( !(ui32Mask & (1U << I)) ) {
						++I;
						continue;
					}
					uint32_t ui32End = I;
					while ( ui32End + 1 < 16 && (ui32Mask & (1U << (ui32End + 1))) ) { ++ui32End; }
					if ( !bFirstReg ) { wsRet += _DEC_WS_43865999___; }
					bFirstReg = false;
					wsRet += _DEC_WS_6C09FF9D_r + Dec( I ) + (ui32End > I ? _DEC_WS_DFF85800__r + Dec( ui32End ) : std::wstring());
					I = ui32End + 1;
				}
				if ( ui32L ) {
					if ( !bFirstReg ) { wsRet += _DEC_WS_43865999___; }
					wsRet += _bPc ? _DEC_WS_BA5D5BEB_pc : _DEC_WS_369A2644_lr;
				}
				return wsRet + std::wstring( 1, L'}' );
			};
			std::vector<std::wstring> vPro, vEpi;
			if ( ui32H ) { vPro.push_back( _DEC_WS_00C8C99C_push__r0_r3 + std::wstring( 1, L'}' ) ); }
			if ( ui32Mask || ui32L ) { vPro.push_back( _DEC_WS_A3EC5012_push_ + fList( false ) ); }
			if ( ui32C ) {
				uint32_t ui32Below = 0;
				for ( uint32_t I = 0; I < 11; ++I ) { if ( ui32Mask & (1U << I) ) { ++ui32Below; } }
				vPro.push_back( _DEC_WS_E7AE83C6_add_w_r11__sp___ + Dec( ui32Below * 4 ) );
			}
			if ( ui32R == 1 && ui32Reg != 7 ) { vPro.push_back( _DEC_WS_8241BDBC_vpush__d8 + (ui32Reg ? _DEC_WS_2B2CED51__d + Dec( 8 + ui32Reg ) : std::wstring()) + std::wstring( 1, L'}' ) ); }
			if ( ui32Adjust && ui32Adjust < 0x3F4 ) { vPro.push_back( _DEC_WS_4A70648C_sub_sp__sp___ + Dec( ui32Adjust * 4 ) ); }
			if ( ui32Adjust && ui32Adjust < 0x3F4 ) { vEpi.push_back( _DEC_WS_E1231CCD_add_sp__sp___ + Dec( ui32Adjust * 4 ) ); }
			if ( ui32R == 1 && ui32Reg != 7 ) { vEpi.push_back( _DEC_WS_3200F4A7_vpop__d8 + (ui32Reg ? _DEC_WS_2B2CED51__d + Dec( 8 + ui32Reg ) : std::wstring()) + std::wstring( 1, L'}' ) ); }
			if ( ui32Mask || ui32L ) { vEpi.push_back( _DEC_WS_1DA1AAA3_pop_ + fList( ui32Ret == 0 ) ); }
			if ( ui32H ) { vEpi.push_back( _DEC_WS_226B94BB_add_sp__sp___16 ); }
			for ( size_t I = vPro.size(); I-- > 0; ) {
				MX_OPERATION oOp;
				oOp.ui32Index = uint32_t( vPro.size() - 1 - I );
				oOp.ui32Slots = 0;
				oOp.wsName = _DEC_WS_7DB90C06_derived;
				oOp.wsText = vPro[I];
				_eEntry.vDerived.push_back( oOp );
			}
			if ( ui32Ret != 3 ) {
				for ( size_t I = 0; I < vEpi.size(); ++I ) {
					MX_OPERATION oOp;
					oOp.ui32Phase = 1;
					oOp.ui32Index = uint32_t( I );
					oOp.ui32Slots = 0;
					oOp.wsName = _DEC_WS_7DB90C06_derived;
					oOp.wsText = vEpi[I];
					_eEntry.vDerived.push_back( oOp );
				}
			}
		}
	}

	/**
	 * Resolves chains and fills the checks.
	 **/
	void CPeExceptions::Validate() {
		m_vByBegin.resize( m_vEntries.size() );
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) { m_vByBegin[I] = I; }
		std::stable_sort( m_vByBegin.begin(), m_vByBegin.end(), [this]( size_t _sA, size_t _sB ) { return m_vEntries[_sA].ui32Begin < m_vEntries[_sB].ui32Begin; } );
		size_t sUnsorted = 0, sBadRange = 0, sOverlap = 0, sNotCode = 0;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			MX_ENTRY & eEntry = m_vEntries[I];
			if ( I && eEntry.ui32Begin <= m_vEntries[I-1].ui32Begin ) {
				eEntry.ui32Problems |= MX_P_UNSORTED;
				++sUnsorted;
			}
			if ( eEntry.ui32Begin >= eEntry.ui32End || (m_ui32SizeOfImage && eEntry.ui32End > m_ui32SizeOfImage) || !eEntry.ui32Begin ) { eEntry.ui32Problems |= MX_P_BAD_RANGE; }
			if ( eEntry.ui32Problems & MX_P_BAD_RANGE ) { ++sBadRange; }
			else if ( !SectionIsCode( eEntry.sSection ) ) {
				eEntry.ui32Problems |= MX_P_NOT_CODE;
				++sNotCode;
			}
		}
		for ( size_t I = 1; I < m_vByBegin.size(); ++I ) {
			MX_ENTRY & ePrev = m_vEntries[m_vByBegin[I-1]];
			MX_ENTRY & eEntry = m_vEntries[m_vByBegin[I]];
			if ( eEntry.ui32Begin < ePrev.ui32End && ePrev.ui32Begin < ePrev.ui32End ) {
				if ( !(ePrev.ui32Problems & MX_P_OVERLAP) ) { ++sOverlap; }
				ePrev.ui32Problems |= MX_P_OVERLAP;
				eEntry.ui32Problems |= MX_P_OVERLAP;
				++sOverlap;
			}
		}
		for ( auto & aUnwind : m_vUnwinds ) { aUnwind.sReferences = 0; }
		for ( auto & aEntry : m_vEntries ) {
			if ( aEntry.sUnwind < m_vUnwinds.size() ) {
				++m_vUnwinds[aEntry.sUnwind].sReferences;
				aEntry.ui32Problems |= m_vUnwinds[aEntry.sUnwind].ui32Problems;
			}
		}
		size_t sBroken = 0, sCycles = 0, sFrames = 0;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			MX_ENTRY & eEntry = m_vEntries[I];
			eEntry.sPrimary = I;
			if ( eEntry.sUnwind >= m_vUnwinds.size() || !m_vUnwinds[eEntry.sUnwind].bChain ) { continue; }
			const MX_UNWIND & uFirst = m_vUnwinds[eEntry.sUnwind];
			eEntry.sChainNext = FindByBegin( uFirst.ui32ChainBegin );
			std::set<size_t> sSeen;
			sSeen.insert( I );
			size_t sCur = I;
			uint32_t ui32Depth = 0;
			bool bCycle = false, bBroken = false;
			uint8_t ui8Frame = uFirst.ui8FrameRegister;
			while ( sCur < m_vEntries.size() && m_vEntries[sCur].sUnwind < m_vUnwinds.size() && m_vUnwinds[m_vEntries[sCur].sUnwind].bChain ) {
				const MX_UNWIND & uCur = m_vUnwinds[m_vEntries[sCur].sUnwind];
				const size_t sNext = FindByBegin( uCur.ui32ChainBegin );
				if ( sNext == SIZE_MAX || m_vEntries[sNext].ui32End != uCur.ui32ChainEnd || m_vEntries[sNext].ui32UnwindRva != uCur.ui32ChainUnwind ) {
					bBroken = true;
					break;
				}
				if ( sSeen.count( sNext ) || ++ui32Depth > MX_MAX_CHAIN ) {
					bCycle = true;
					break;
				}
				sSeen.insert( sNext );
				sCur = sNext;
				if ( m_vEntries[sCur].sUnwind < m_vUnwinds.size() ) {
					const uint8_t ui8Next = m_vUnwinds[m_vEntries[sCur].sUnwind].ui8FrameRegister;
					if ( ui8Frame && ui8Next && ui8Frame != ui8Next ) {
						eEntry.ui32Problems |= MX_P_CHAIN_FRAME;
					}
					if ( ui8Next ) { ui8Frame = ui8Next; }
				}
			}
			eEntry.ui32ChainDepth = ui32Depth;
			if ( bBroken ) {
				eEntry.ui32Problems |= MX_P_CHAIN_BROKEN;
				++sBroken;
			}
			else if ( bCycle ) {
				eEntry.ui32Problems |= MX_P_CHAIN_CYCLE;
				++sCycles;
			}
			else { eEntry.sPrimary = sCur; }
			if ( eEntry.ui32Problems & MX_P_CHAIN_FRAME ) { ++sFrames; }
		}
		size_t sCounts[17] = {};
		for ( auto & aEntry : m_vEntries ) {
			const uint32_t ui32P = aEntry.ui32Problems;
			if ( ui32P & MX_P_BAD_UNWIND_ADDRESS ) { ++sCounts[0]; }
			if ( ui32P & MX_P_VERSION ) { ++sCounts[1]; }
			if ( ui32P & MX_P_FLAGS ) { ++sCounts[2]; }
			if ( ui32P & MX_P_ALIGNMENT ) { ++sCounts[3]; }
			if ( ui32P & MX_P_CODES_TRUNCATED ) { ++sCounts[4]; }
			if ( ui32P & MX_P_OPCODE ) { ++sCounts[5]; }
			if ( ui32P & MX_P_REGISTER ) { ++sCounts[6]; }
			if ( ui32P & MX_P_HANDLER ) { ++sCounts[7]; }
			if ( ui32P & MX_P_PROLOG ) { ++sCounts[8]; }
			if ( ui32P & (MX_P_TRUNCATED_RECORD | MX_P_BAD_RANGE | MX_P_OVERLAP | MX_P_BAD_UNWIND_ADDRESS | MX_P_CODES_TRUNCATED | MX_P_OPCODE | MX_P_REGISTER | MX_P_HANDLER | MX_P_CHAIN_BROKEN | MX_P_CHAIN_CYCLE | MX_P_FLAGS) ) {
				aEntry.ui32Status = MX_S_INVALID;
			}
			else if ( ui32P & MX_P_VERSION ) { aEntry.ui32Status = MX_S_UNSUPPORTED; }
			else if ( ui32P ) { aEntry.ui32Status = MX_S_WARNING; }
			else { aEntry.ui32Status = MX_S_OK; }
		}
		const bool bAny = !m_vEntries.empty();
		const uint32_t ui32Na = bAny ? MX_R_PASS : MX_R_NOT_APPLICABLE;
		SetCheck( MX_C_SORTED, sUnsorted ? MX_R_WARNING : ui32Na, sUnsorted, sUnsorted ? (Dec( sUnsorted ) + _DEC_WS_A907CBE5__entries_are_not_in_ascending_begin_address_order__lookups_may_fail_) : _DEC_WS_2470F248_The_entries_are_sorted_by_begin_address_ );
		SetCheck( MX_C_ADDRESSES, sBadRange ? MX_R_FAIL : (sNotCode ? MX_R_WARNING : ui32Na), sBadRange + sNotCode, sBadRange ? (Dec( sBadRange ) + _DEC_WS_55E28570__entries_have_invalid_begin_or_end_addresses_) :
			(sNotCode ? (Dec( sNotCode ) + _DEC_WS_31443742__code_ranges_are_not_in_executable_sections_) : _DEC_WS_1E62ED1D_Every_code_range_is_valid_and_executable_) );
		SetCheck( MX_C_OVERLAP, sOverlap ? MX_R_FAIL : ui32Na, sOverlap, sOverlap ? (Dec( sOverlap ) + _DEC_WS_85064A62__entries_have_overlapping_code_ranges_) : _DEC_WS_78BCD9A4_No_code_ranges_overlap_ );
		SetCheck( MX_C_UNWIND_ADDRESS, sCounts[0] ? MX_R_FAIL : ui32Na, sCounts[0], sCounts[0] ? (Dec( sCounts[0] ) + _DEC_WS_811072EF__entries_have_invalid_or_unreadable_unwind_addresses_) : _DEC_WS_67B2411C_Every_unwind_address_is_readable_ );
		SetCheck( MX_C_VERSION, sCounts[1] ? MX_R_WARNING : ui32Na, sCounts[1], sCounts[1] ? (Dec( sCounts[1] ) + _DEC_WS_898C14F1__entries_use_an_unsupported_unwind_version_) : _DEC_WS_F538C328_Every_unwind_version_is_supported_ );
		SetCheck( MX_C_FLAGS, sCounts[2] ? MX_R_FAIL : ui32Na, sCounts[2], sCounts[2] ? (Dec( sCounts[2] ) + _DEC_WS_5247A899__entries_have_invalid_or_incompatible_flags_) : _DEC_WS_E720BF84_Every_flag_combination_is_valid_ );
		SetCheck( MX_C_ALIGNMENT, (sCounts[3] || (m_ui32DirRva & 3)) ? MX_R_WARNING : ui32Na, sCounts[3] + ((m_ui32DirRva & 3) ? 1 : 0),
			(sCounts[3] || (m_ui32DirRva & 3)) ? _DEC_WS_EEFD6190_The_directory_or_some_unwind_records_are_not_4_byte_aligned_ : _DEC_WS_3D38252C_The_directory_and_every_unwind_record_are_4_byte_aligned_ );
		SetCheck( MX_C_CODES_TRUNCATED, sCounts[4] ? MX_R_FAIL : ui32Na, sCounts[4], sCounts[4] ? (Dec( sCounts[4] ) + _DEC_WS_D3C7D36C__entries_have_truncated_unwind_data_) : _DEC_WS_92C2D2F7_Every_unwind_code_array_is_complete_ );
		SetCheck( MX_C_OPCODES, sCounts[5] ? MX_R_FAIL : (sCounts[8] ? MX_R_WARNING : ui32Na), sCounts[5] + sCounts[8], sCounts[5] ? (Dec( sCounts[5] ) + _DEC_WS_0F3B8A5E__entries_use_invalid_or_reserved_unwind_opcodes_) :
			(sCounts[8] ? (Dec( sCounts[8] ) + _DEC_WS_50A76B79__entries_have_unwind_codes_outside_the_prolog_or_out_of_order_) : _DEC_WS_D0B7A385_Every_unwind_opcode_is_valid_) );
		SetCheck( MX_C_REGISTERS, sCounts[6] ? MX_R_FAIL : ui32Na, sCounts[6], sCounts[6] ? (Dec( sCounts[6] ) + _DEC_WS_49DB0830__entries_use_invalid_register_encodings_) : _DEC_WS_40311F42_Every_register_encoding_is_valid_ );
		SetCheck( MX_C_HANDLERS, sCounts[7] ? MX_R_FAIL : ui32Na, sCounts[7], sCounts[7] ? (Dec( sCounts[7] ) + _DEC_WS_CE947CBE__entries_have_handlers_outside_executable_code_) : _DEC_WS_C8FD34D7_Every_handler_address_is_in_executable_code_ );
		SetCheck( MX_C_CHAIN_REFERENCES, sBroken ? MX_R_FAIL : ui32Na, sBroken, sBroken ? (Dec( sBroken ) + _DEC_WS_378F444A__chained_records_do_not_match_a_table_entry_) : _DEC_WS_27BC450F_Every_chained_record_matches_a_table_entry_ );
		SetCheck( MX_C_CHAIN_CYCLES, sCycles ? MX_R_FAIL : ui32Na, sCycles, sCycles ? (Dec( sCycles ) + _DEC_WS_3D2EF865__chains_are_circular_or_deeper_than_ + Dec( MX_MAX_CHAIN ) + _DEC_WS_FE7ABFF4__links_) : _DEC_WS_D663EB92_No_chain_is_circular_ );
		SetCheck( MX_C_CHAIN_FRAMES, sFrames ? MX_R_WARNING : ui32Na, sFrames, sFrames ? (Dec( sFrames ) + _DEC_WS_EE5D3FAC__chains_use_different_frame_registers_) : _DEC_WS_7A697FE1_Chained_records_agree_on_the_frame_register_ );
	}

	/**
	 * Sets the result of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _ui32Result The result (MX_RESULT).
	 * \param _sCount The number of problems.
	 * \param _wsDetails The description.
	 **/
	void CPeExceptions::SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails ) {
		if ( _ui32Check >= MX_C_TOTAL ) { return; }
		m_cChecks[_ui32Check].ui32Result = _ui32Result;
		m_cChecks[_ui32Check].sCount = _sCount;
		m_cChecks[_ui32Check].wsDetails = _wsDetails;
	}

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeExceptions::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsDigits;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wsDigits.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + (ui32D - 10) ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsDigits.size() < _ui32Digits ) { wsDigits.push_back( L'0' ); }
		std::reverse( wsDigits.begin(), wsDigits.end() );
		std::wstring wsRet( 1, L'0' );
		wsRet.push_back( L'x' );
		return wsRet + wsDigits;
	}

	/**
	 * Formats a number in decimal.
	 *
	 * \param _i64Value The value.
	 * \return Returns the text.
	 **/
	std::wstring CPeExceptions::Dec( int64_t _i64Value ) {
		std::wstring wsRet;
		const bool bNeg = _i64Value < 0;
		uint64_t ui64V = bNeg ? uint64_t( 0 ) - uint64_t( _i64Value ) : uint64_t( _i64Value );
		do {
			wsRet.push_back( wchar_t( L'0' + (ui64V % 10) ) );
			ui64V /= 10;
		} while ( ui64V );
		if ( bNeg ) { wsRet.push_back( L'-' ); }
		std::reverse( wsRet.begin(), wsRet.end() );
		return wsRet;
	}

	/**
	 * Converts ASCII text to a wide string.
	 *
	 * \param _sText The text.
	 * \return Returns the wide text.
	 **/
	std::wstring CPeExceptions::Widen( const std::string &_sText ) {
		std::wstring wsRet;
		for ( char cChar : _sText ) { wsRet.push_back( (uint8_t( cChar ) < 0x80) ? wchar_t( cChar ) : wchar_t( 0xFFFD ) ); }
		return wsRet;
	}

}	// namespace mx
