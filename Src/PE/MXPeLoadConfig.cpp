#include "MXPeLoadConfig.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>

namespace mx {

	/**
	 * Reads and validates the load configuration directory.
	 *
	 * \param _poPe The PE file, which must remain valid while the object is used.
	 * \return Returns true if the directory exists.
	 **/
	bool CPeLoadConfig::Load( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vFields.clear();
		m_vMitigations.clear();
		m_vBytes.clear();
		m_mSymbols.clear();
		m_mImports.clear();
		for ( auto & aTable : m_tTables ) { aTable = MX_TABLE(); }
		for ( auto & aCheck : m_cChecks ) { aCheck = MX_CHECK(); }
		m_bIs64 = _poPe.Is64() != FALSE;
		m_ui16Machine = _poPe.CoffHeader().Machine;
		m_ui64ImageBase = _poPe.ImageBase();
		m_ui32SizeOfImage = _poPe.SizeOfImage();
		m_vSections = _poPe.Sections();
		m_ui32GuardFlags = 0;
		m_ui32Declared = m_ui32StructSize = 0;
		for ( auto & aEntry : _poPe.ExportEntries() ) {
			if ( !aEntry.bRead || aEntry.bForwarder || !aEntry.ui32Rva || aEntry.vNames.empty() ) { continue; }
			const uint32_t ui32Name = aEntry.vNames[0];
			const uint32_t ui32Rva = m_ui16Machine == 0x01C4 ? (aEntry.ui32Rva & ~1U) : aEntry.ui32Rva;
			if ( ui32Name < _poPe.ExportNames().size() && _poPe.ExportNames()[ui32Name].bNameRead && !m_mSymbols.count( ui32Rva ) ) { m_mSymbols[ui32Rva] = _poPe.ExportNames()[ui32Name].sName; }
		}
		for ( size_t I = 0; I < _poPe.ImportFunctions().size(); ++I ) {
			const auto & aFunc = _poPe.ImportFunctions()[I];
			std::string sName = aFunc.sModule < _poPe.ImportModules().size() ? _poPe.ImportModules()[aFunc.sModule].sName : std::string();
			sName.push_back( '!' );
			sName += aFunc.bByOrdinal ? (std::string( 1, '#' ) + std::to_string( aFunc.ui16Ordinal )) : aFunc.sName;
			m_mImports[aFunc.ui64AddressRva] = { sName, I };
		}
		m_eExceptions.Load( _poPe );
		m_ui32DirRva = m_ui32DirSize = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG ) {
			m_ui32DirRva = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG].VirtualAddress;
			m_ui32DirSize = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG].Size;
		}
		m_bPresent = m_ui32DirRva != 0 && m_ui32DirSize != 0;
		m_bDirFile = m_bPresent && _poPe.RvaToFileOffset( m_ui32DirRva, m_ui64DirOffset );
		m_sDirSection = m_bPresent ? ResolveRva( m_ui32DirRva ).sSection : SIZE_MAX;
		BuildLayout();
		if ( m_bPresent ) {
			uint8_t ui8Size[4] = {};
			if ( _poPe.ReadRelocBytes( m_ui32DirRva, ui8Size, 4 ) == 4 ) {
				m_ui32Declared = uint32_t( ui8Size[0] ) | (uint32_t( ui8Size[1] ) << 8) | (uint32_t( ui8Size[2] ) << 16) | (uint32_t( ui8Size[3] ) << 24);
			}
			const uint32_t ui32Want = std::min<uint32_t>( m_ui32Declared ? m_ui32Declared : m_ui32DirSize, 0x10000 );
			m_vBytes.resize( ui32Want );
			const uint64_t ui64Got = ui32Want ? _poPe.ReadRelocBytes( m_ui32DirRva, m_vBytes.data(), ui32Want ) : 0;
			m_vBytes.resize( size_t( std::min<uint64_t>( ui64Got, ui32Want ) ) );
			m_ui32StructSize = uint32_t( m_vBytes.size() );
		}
		ReadFields();
		uint64_t ui64Flags = 0;
		if ( Value( _DEC_WS_DDED47FD_GuardFlags, ui64Flags ) ) { m_ui32GuardFlags = uint32_t( ui64Flags ); }
		ReadTable( MX_TB_GFIDS, _DEC_WS_EF636B2D_GuardCFFunctionTable, _DEC_WS_9C93A009_GuardCFFunctionCount );
		ReadTable( MX_TB_IAT, _DEC_WS_BA053DF8_GuardAddressTakenIatEntryTable, _DEC_WS_C9F5F6DC_GuardAddressTakenIatEntryCount );
		ReadTable( MX_TB_LONGJUMP, _DEC_WS_7F013820_GuardLongJumpTargetTable, _DEC_WS_0CF1F304_GuardLongJumpTargetCount );
		ReadTable( MX_TB_EHCONT, _DEC_WS_CFBDB2ED_GuardEHContinuationTable, _DEC_WS_BC4D79C9_GuardEHContinuationCount );
		ReadTable( MX_TB_SAFESEH, _DEC_WS_AA0DF487_SEHandlerTable, _DEC_WS_D9FD3FA3_SEHandlerCount );
		BuildMitigations();
		Validate();
		return m_bPresent;
	}

	/**
	 * Finds a field by name.
	 *
	 * \param _wsName The name.
	 * \return Returns the index, or SIZE_MAX.
	 **/
	size_t CPeLoadConfig::FindField( const std::wstring &_wsName ) const {
		for ( size_t I = 0; I < m_vFields.size(); ++I ) {
			if ( m_vFields[I].wsName == _wsName ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Resolves a VA.
	 *
	 * \param _ui64Va The VA.
	 * \return Returns the target.
	 **/
	CPeLoadConfig::MX_TARGET CPeLoadConfig::ResolveVa( uint64_t _ui64Va ) const {
		if ( _ui64Va < m_ui64ImageBase || _ui64Va - m_ui64ImageBase >= m_ui32SizeOfImage ) { return MX_TARGET(); }
		return ResolveRva( _ui64Va - m_ui64ImageBase );
	}

	/**
	 * Resolves an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the target.
	 **/
	CPeLoadConfig::MX_TARGET CPeLoadConfig::ResolveRva( uint64_t _ui64Rva ) const {
		MX_TARGET tRet;
		if ( _ui64Rva >= m_ui32SizeOfImage ) { return tRet; }
		tRet.bValid = true;
		tRet.ui32Rva = uint32_t( _ui64Rva );
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const uint64_t ui64Size = std::max<uint64_t>( m_vSections[I].Misc.VirtualSize, m_vSections[I].SizeOfRawData );
			if ( _ui64Rva >= m_vSections[I].VirtualAddress && _ui64Rva - m_vSections[I].VirtualAddress < ui64Size ) {
				tRet.sSection = I;
				break;
			}
		}
		tRet.bFile = m_ppoPe && m_ppoPe->RvaToFileOffset( _ui64Rva, tRet.ui64Offset );
		auto aSym = m_mSymbols.find( tRet.ui32Rva );
		if ( aSym != m_mSymbols.end() ) { tRet.sSymbol = aSym->second; }
		else {
			auto aImp = m_mImports.find( _ui64Rva );
			if ( aImp != m_mImports.end() ) { tRet.sSymbol = aImp->second.first; }
			else {
				const size_t sFunc = m_eExceptions.FindByRva( tRet.ui32Rva );
				if ( sFunc != SIZE_MAX ) {
					const auto & eEntry = m_eExceptions.Entries()[sFunc];
					const auto aOwner = m_mSymbols.find( eEntry.ui32Begin );
					std::string sOwner = aOwner != m_mSymbols.end() ? aOwner->second : std::string();
					if ( sOwner.empty() ) {
						sOwner = std::string( 1, '#' ) + std::to_string( sFunc + 1 );
					}
					if ( eEntry.ui32Begin != tRet.ui32Rva ) {
						char cBuf[24];
						const uint32_t ui32Delta = tRet.ui32Rva - eEntry.ui32Begin;
						const char cDigits[] = { '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F' };
						size_t sLen = 0;
						uint32_t ui32V = ui32Delta;
						do {
							cBuf[sLen++] = cDigits[ui32V & 0xF];
							ui32V >>= 4;
						} while ( ui32V && sLen < 8 );
						std::string sHex( 1, '+' );
						sHex.push_back( '0' );
						sHex.push_back( 'x' );
						while ( sLen ) { sHex.push_back( cBuf[--sLen] ); }
						sOwner += sHex;
					}
					tRet.sSymbol = sOwner;
				}
			}
		}
		return tRet;
	}

	/**
	 * Gets the name of a group.
	 *
	 * \param _ui32Group The group (MX_GROUP).
	 * \return Returns the name.
	 **/
	std::wstring CPeLoadConfig::GroupName( uint32_t _ui32Group ) {
		switch ( _ui32Group ) {
			case MX_G_GENERAL : { return _DEC_WS_4450D985_General___Legacy; }
			case MX_G_COOKIE : { return _DEC_WS_E13FD914_Cookie___SafeSEH; }
			case MX_G_CFG : { return _DEC_WS_387883AC_Control_Flow_Guard; }
			case MX_G_CODE_INTEGRITY : { return _DEC_WS_B88CE1D0_Code_Integrity; }
			case MX_G_DYNAMIC_RF : { return _DEC_WS_326C7154_Dynamic_Relocations___RF; }
			case MX_G_METADATA : { return _DEC_WS_98E6810F_CHPE___Other_Metadata; }
			case MX_G_EH_XFG : { return _DEC_WS_28D8DD99_EH_Continuation___XFG; }
			default : { return _DEC_WS_4BBBF97D_Other___Newer_Fields; }
		}
	}

	/**
	 * Gets the name of a type.
	 *
	 * \param _ui32Type The type (MX_TYPE).
	 * \return Returns the name.
	 **/
	std::wstring CPeLoadConfig::TypeName( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_T_INTEGER : { return _DEC_WS_95B29297_Integer; }
			case MX_T_COUNT : { return _DEC_WS_44186B66_Count; }
			case MX_T_SIZE : { return _DEC_WS_57F28B54_Size; }
			case MX_T_BITFIELD : { return _DEC_WS_1DD0EE5D_Bitfield; }
			case MX_T_VA : { return _DEC_WS_C8775CBD_VA_pointer; }
			case MX_T_RVA : { return _DEC_WS_7D43A818_RVA; }
			case MX_T_SECTION_OFFSET : { return _DEC_WS_C406E0EC_Section_offset; }
			case MX_T_SECTION_INDEX : { return _DEC_WS_5E2EF484_Section_index; }
			case MX_T_TIMESTAMP : { return _DEC_WS_2727649D_Timestamp; }
			default : { return _DEC_WS_B4D48994_Reserved; }
		}
	}

	/**
	 * Gets the name of a state.
	 *
	 * \param _ui32State The state (MX_STATE).
	 * \return Returns the name.
	 **/
	std::wstring CPeLoadConfig::StateName( uint32_t _ui32State ) {
		switch ( _ui32State ) {
			case MX_FS_PRESENT : { return _DEC_WS_3201978B_Present; }
			case MX_FS_ZERO : { return _DEC_WS_EDCF2014_Zero___null; }
			case MX_FS_NOT_PRESENT : { return _DEC_WS_FBBC5D1E_Not_present; }
			case MX_FS_NA : { return _DEC_WS_968230B3_N_A; }
			case MX_FS_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			default : { return _DEC_WS_3424431C_Invalid; }
		}
	}

	/**
	 * Gets the name of a table.
	 *
	 * \param _ui32Table The table (MX_TABLE_ID).
	 * \return Returns the name.
	 **/
	std::wstring CPeLoadConfig::TableName( uint32_t _ui32Table ) {
		switch ( _ui32Table ) {
			case MX_TB_GFIDS : { return _DEC_WS_5C37CF0F_CFG_Function_IDs__GFIDS_; }
			case MX_TB_IAT : { return _DEC_WS_F2ED26B6_Address_taken_IAT_Entries; }
			case MX_TB_LONGJUMP : { return _DEC_WS_995BE93B_Long_jump_Targets; }
			case MX_TB_EHCONT : { return _DEC_WS_193A0901_EH_Continuation_Targets; }
			default : { return _DEC_WS_1056A790_SafeSEH_Handlers; }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \return Returns the name.
	 **/
	std::wstring CPeLoadConfig::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_C_DIRECTORY : { return _DEC_WS_358E26C1_Directory_address; }
			case MX_C_SIZES : { return _DEC_WS_91C37BF1_Directory_and_declared_sizes; }
			case MX_C_TRUNCATED : { return _DEC_WS_B72B6CB2_Truncated_fields; }
			case MX_C_POINTERS : { return _DEC_WS_3A4782EF_Pointers; }
			case MX_C_TABLE_SIZES : { return _DEC_WS_DCFB2400_Table_size_arithmetic; }
			case MX_C_TABLE_CONSISTENCY : { return _DEC_WS_22DC9B42_Table_pointers__counts__and_flags; }
			case MX_C_RESERVED : { return _DEC_WS_51ABB3A2_Reserved_fields; }
			case MX_C_GUARD_FLAGS : { return _DEC_WS_52588CEE_Guard_flags_and_metadata; }
			case MX_C_SORTED : { return _DEC_WS_FEFC6D21_Sorted__unique_tables; }
			case MX_C_CFG_TARGETS : { return _DEC_WS_C6237410_CFG_targets; }
			case MX_C_IAT_ENTRIES : { return _DEC_WS_3D501F2A_Address_taken_IAT_entries; }
			case MX_C_SAFESEH : { return _DEC_WS_587C17C1_SafeSEH_metadata; }
			case MX_C_SLOT_SECTIONS : { return _DEC_WS_1AC320B0_Guard_pointer_slots; }
			default : { return _DEC_WS_88F19263_Optional_header_consistency; }
		}
	}

	/**
	 * Gets a guard flag.
	 *
	 * \param _sIndex The index (less than GuardFlagCount()).
	 * \param _wsName Receives the name without the IMAGE_GUARD_ prefix.
	 * \param _wsMeaning Receives the meaning.
	 * \return Returns the mask.
	 **/
	uint32_t CPeLoadConfig::GuardFlag( size_t _sIndex, std::wstring &_wsName, std::wstring &_wsMeaning ) {
		switch ( _sIndex ) {
			case 0 : { _wsName = _DEC_WS_6647B5D2_CF_INSTRUMENTED; _wsMeaning = _DEC_WS_11BB7634_Control_flow_checks_are_declared_; return MX_GF_CF_INSTRUMENTED; }
			case 1 : { _wsName = _DEC_WS_92A3DCF9_CFW_INSTRUMENTED; _wsMeaning = _DEC_WS_09D6BD72_Control_flow_and_write_integrity_checks_are_declared_; return MX_GF_CFW_INSTRUMENTED; }
			case 2 : { _wsName = _DEC_WS_B1A5B166_CF_FUNCTION_TABLE_PRESENT; _wsMeaning = _DEC_WS_09353ED5_Function_ID_table_metadata_is_present_; return MX_GF_CF_FUNCTION_TABLE_PRESENT; }
			case 3 : { _wsName = _DEC_WS_3B30AC7C_SECURITY_COOKIE_UNUSED; _wsMeaning = _DEC_WS_2B1E9ED0_The_image_does_not_use_the__GS_security_cookie_; return MX_GF_SECURITY_COOKIE_UNUSED; }
			case 4 : { _wsName = _DEC_WS_C1ACCFDD_PROTECT_DELAYLOAD_IAT; _wsMeaning = _DEC_WS_22378EF0_The_delay_load_IAT_is_protected__read_only_after_binding__; return MX_GF_PROTECT_DELAYLOAD_IAT; }
			case 5 : { _wsName = _DEC_WS_101B7B65_DELAYLOAD_IAT_IN_ITS_OWN_SECTION; _wsMeaning = _DEC_WS_DF607500_The_delay_load_IAT_has_its_own_section_; return MX_GF_DELAYLOAD_IAT_IN_ITS_OWN_SECTION; }
			case 6 : { _wsName = _DEC_WS_9CC98380_CF_EXPORT_SUPPRESSION_INFO_PRESENT; _wsMeaning = _DEC_WS_4BA460F4_Export_suppression_metadata_is_provided_; return MX_GF_CF_EXPORT_SUPPRESSION_INFO_PRESENT; }
			case 7 : { _wsName = _DEC_WS_A1B8E893_CF_ENABLE_EXPORT_SUPPRESSION; _wsMeaning = _DEC_WS_21CBEF45_Export_suppression_is_requested_; return MX_GF_CF_ENABLE_EXPORT_SUPPRESSION; }
			case 8 : { _wsName = _DEC_WS_DE7A5407_CF_LONGJUMP_TABLE_PRESENT; _wsMeaning = _DEC_WS_BD1FB3E4_Long_jump_target_metadata_is_present_; return MX_GF_CF_LONGJUMP_TABLE_PRESENT; }
			case 9 : { _wsName = _DEC_WS_9BDEF175_RF_INSTRUMENTED; _wsMeaning = _DEC_WS_7D9AEEB5_Return_Flow_Guard_instrumentation_is_present_; return MX_GF_RF_INSTRUMENTED; }
			case 10 : { _wsName = _DEC_WS_3258817D_RF_ENABLE; _wsMeaning = _DEC_WS_BB902125_Return_Flow_Guard_is_requested_; return MX_GF_RF_ENABLE; }
			case 11 : { _wsName = _DEC_WS_6E56C475_RF_STRICT; _wsMeaning = _DEC_WS_E72F7ECF_Strict_Return_Flow_Guard_is_requested_; return MX_GF_RF_STRICT; }
			case 12 : { _wsName = _DEC_WS_E5797A14_RETPOLINE_PRESENT; _wsMeaning = _DEC_WS_EF243E72_Retpoline_metadata_is_present_; return MX_GF_RETPOLINE_PRESENT; }
			case 13 : { _wsName = _DEC_WS_B74E62AE_EH_CONTINUATION_TABLE_PRESENT; _wsMeaning = _DEC_WS_5FAEDFCD_EH_continuation_metadata_is_present_; return MX_GF_EH_CONTINUATION_TABLE_PRESENT; }
			case 14 : { _wsName = _DEC_WS_FE7BEF2E_XFG_ENABLED; _wsMeaning = _DEC_WS_BE6FD64E_Extended_Flow_Guard_is_declared_; return MX_GF_XFG_ENABLED; }
			case 15 : { _wsName = _DEC_WS_788A74CC_CASTGUARD_PRESENT; _wsMeaning = _DEC_WS_5E579EE2_CastGuard_metadata_is_present_; return MX_GF_CASTGUARD_PRESENT; }
			default : { _wsName = _DEC_WS_D24A0A59_MEMCPY_PRESENT; _wsMeaning = _DEC_WS_03E46D8B_Guarded_memcpy_instrumentation_is_present_; return MX_GF_MEMCPY_PRESENT; }
		}
	}

	/**
	 * Describes the metadata byte of a guard-table entry.
	 *
	 * \param _ui8Flags The first metadata byte.
	 * \return Returns the flag names, or an empty string.
	 **/
	std::wstring CPeLoadConfig::GfidsFlagsText( uint8_t _ui8Flags ) {
		std::wstring wsRet;
		auto fAdd = [&]( const std::wstring &_wsName ) {
			if ( wsRet.size() ) { wsRet += _DEC_WS_43865999___; }
			wsRet += _wsName;
		};
		if ( _ui8Flags & 0x01 ) { fAdd( _DEC_WS_0C46A804_FID_SUPPRESSED ); }
		if ( _ui8Flags & 0x02 ) { fAdd( _DEC_WS_79A911DA_EXPORT_SUPPRESSED ); }
		if ( _ui8Flags & 0x04 ) { fAdd( _DEC_WS_2DC5C765_FID_LANGEXCPTHANDLER ); }
		if ( _ui8Flags & 0x08 ) { fAdd( _DEC_WS_80C9665C_FID_XFG ); }
		if ( _ui8Flags & 0xF0 ) { fAdd( Hex( _ui8Flags & 0xF0, 2 ) ); }
		return wsRet;
	}

	/**
	 * Builds the field layout for the image's format.
	 **/
	void CPeLoadConfig::BuildLayout() {
		const uint32_t P = m_bIs64 ? 8 : 4;
		struct MX_DEF {
			std::wstring												wsName;
			uint32_t													ui32Group;
			uint32_t													ui32Type;
			uint32_t													ui32Size;
			uint32_t													ui32Table;
			bool														bSlot;
			std::wstring												wsDescription;
		};
		std::vector<MX_DEF> vDefs = {
			{ _DEC_WS_57F28B54_Size, MX_G_GENERAL, MX_T_SIZE, 4, MX_TB_NONE, false, _DEC_WS_3B4B3A6A_The_size_of_the_structure_in_bytes__it_grows_with_each_Windows_release_ },
			{ _DEC_WS_52BE8619_TimeDateStamp, MX_G_GENERAL, MX_T_TIMESTAMP, 4, MX_TB_NONE, false, _DEC_WS_D82D11DA_A_date_and_time_stamp__seconds_since_1970__UTC___usually_zero_ },
			{ _DEC_WS_02E44089_MajorVersion, MX_G_GENERAL, MX_T_INTEGER, 2, MX_TB_NONE, false, _DEC_WS_F2FF6B19_The_major_version_number_ },
			{ _DEC_WS_B1CC01B6_MinorVersion, MX_G_GENERAL, MX_T_INTEGER, 2, MX_TB_NONE, false, _DEC_WS_864CB049_The_minor_version_number_ },
			{ _DEC_WS_716F58E6_GlobalFlagsClear, MX_G_GENERAL, MX_T_BITFIELD, 4, MX_TB_NONE, false, _DEC_WS_97164086_Global_flags_the_loader_clears_for_the_process__NtGlobalFlag__ },
			{ _DEC_WS_A446A928_GlobalFlagsSet, MX_G_GENERAL, MX_T_BITFIELD, 4, MX_TB_NONE, false, _DEC_WS_D4B03785_Global_flags_the_loader_sets_for_the_process__NtGlobalFlag__ },
			{ _DEC_WS_571792CA_CriticalSectionDefaultTimeout, MX_G_GENERAL, MX_T_INTEGER, 4, MX_TB_NONE, false, _DEC_WS_F616557C_The_default_critical_section_timeout_ },
			{ _DEC_WS_11B4C32C_DeCommitFreeBlockThreshold, MX_G_GENERAL, MX_T_SIZE, P, MX_TB_NONE, false, _DEC_WS_AE00D18B_The_minimum_free_block_that_is_decommitted_from_the_heap_ },
			{ _DEC_WS_160A12DD_DeCommitTotalFreeThreshold, MX_G_GENERAL, MX_T_SIZE, P, MX_TB_NONE, false, _DEC_WS_97BC6ECB_The_total_free_heap_memory_above_which_memory_is_decommitted_ },
			{ _DEC_WS_EA8AA0A4_LockPrefixTable, MX_G_GENERAL, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_490F81A1_A_list_of_LOCK_prefixes_to_replace_with_NOPs_on_single_processor_systems__x86_only__ },
			{ _DEC_WS_0BC5A6F6_MaximumAllocationSize, MX_G_GENERAL, MX_T_SIZE, P, MX_TB_NONE, false, _DEC_WS_97CD13ED_The_maximum_heap_allocation_size_ },
			{ _DEC_WS_BD7A8E7D_VirtualMemoryThreshold, MX_G_GENERAL, MX_T_SIZE, P, MX_TB_NONE, false, _DEC_WS_001314F0_The_maximum_block_the_heap_allocates_before_using_VirtualAlloc_ },
			{ _DEC_WS_7320E07C_ProcessAffinityMask, MX_G_GENERAL, MX_T_BITFIELD, P, MX_TB_NONE, false, _DEC_WS_0956ECDA_The_processor_affinity_of_the_process_ },
			{ _DEC_WS_FE43A8C1_ProcessHeapFlags, MX_G_GENERAL, MX_T_BITFIELD, 4, MX_TB_NONE, false, _DEC_WS_F0243819_Flags_for_the_default_process_heap__HeapCreate__ },
			{ _DEC_WS_9DC25050_CSDVersion, MX_G_GENERAL, MX_T_INTEGER, 2, MX_TB_NONE, false, _DEC_WS_78F921D1_The_service_pack_version_ },
			{ _DEC_WS_B878A3C7_DependentLoadFlags, MX_G_GENERAL, MX_T_BITFIELD, 2, MX_TB_NONE, false, _DEC_WS_8C57A255_The_default_LOAD_LIBRARY_SEARCH___flags_for_the_image___s_static_dependencies_ },
			{ _DEC_WS_9DB1EBB1_EditList, MX_G_GENERAL, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_F454FE9B_Reserved_for_use_by_the_system_ },
			{ _DEC_WS_26ACC8BE_SecurityCookie, MX_G_COOKIE, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_044D6760_The_address_of_the__GS_security_cookie_ },
			{ _DEC_WS_AA0DF487_SEHandlerTable, MX_G_COOKIE, MX_T_VA, P, MX_TB_SAFESEH, false, _DEC_WS_F1066EC3_The_address_of_the_sorted_table_of_valid_SEH_handler_RVAs__x86_only__ },
			{ _DEC_WS_D9FD3FA3_SEHandlerCount, MX_G_COOKIE, MX_T_COUNT, P, MX_TB_SAFESEH, false, _DEC_WS_6CDE8232_The_number_of_entries_in_SEHandlerTable__x86_only__ },
			{ _DEC_WS_B0488C70_GuardCFCheckFunctionPointer, MX_G_CFG, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_24009046_The_address_of_the_pointer_slot_that_holds_the_CFG_check_function_ },
			{ _DEC_WS_083301E3_GuardCFDispatchFunctionPointer, MX_G_CFG, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_66681CFE_The_address_of_the_pointer_slot_that_holds_the_CFG_dispatch_function_ },
			{ _DEC_WS_EF636B2D_GuardCFFunctionTable, MX_G_CFG, MX_T_VA, P, MX_TB_GFIDS, false, _DEC_WS_A55EF631_The_address_of_the_sorted_table_of_CFG_function_RVAs__GFIDS__ },
			{ _DEC_WS_9C93A009_GuardCFFunctionCount, MX_G_CFG, MX_T_COUNT, P, MX_TB_GFIDS, false, _DEC_WS_3F680E6D_The_number_of_entries_in_GuardCFFunctionTable_ },
			{ _DEC_WS_DDED47FD_GuardFlags, MX_G_CFG, MX_T_BITFIELD, 4, MX_TB_NONE, false, _DEC_WS_E16B1FE7_Control_Flow_Guard_flags__the_upper_nibble_is_the_extra_size_of_guard_table_entries_ },
			{ _DEC_WS_4C5D42A1_CodeIntegrity_Flags, MX_G_CODE_INTEGRITY, MX_T_BITFIELD, 2, MX_TB_NONE, false, _DEC_WS_197A20E3_Code_integrity_flags__IMAGE_LOAD_CONFIG_CODE_INTEGRITY__ },
			{ _DEC_WS_2B13EF3F_CodeIntegrity_Catalog, MX_G_CODE_INTEGRITY, MX_T_INTEGER, 2, MX_TB_NONE, false, _DEC_WS_44422CA3_The_catalog_index__0xFFFF_means_no_catalog_ },
			{ _DEC_WS_77BA7BE0_CodeIntegrity_CatalogOffset, MX_G_CODE_INTEGRITY, MX_T_INTEGER, 4, MX_TB_NONE, false, _DEC_WS_BD23921B_The_offset_in_the_catalog_ },
			{ _DEC_WS_134C2D11_CodeIntegrity_Reserved, MX_G_CODE_INTEGRITY, MX_T_RESERVED, 4, MX_TB_NONE, false, _DEC_WS_D1DCF4ED_Reserved__should_be_zero_ },
			{ _DEC_WS_BA053DF8_GuardAddressTakenIatEntryTable, MX_G_CFG, MX_T_VA, P, MX_TB_IAT, false, _DEC_WS_58791E79_The_address_of_the_table_of_address_taken_IAT_entry_RVAs_ },
			{ _DEC_WS_C9F5F6DC_GuardAddressTakenIatEntryCount, MX_G_CFG, MX_T_COUNT, P, MX_TB_IAT, false, _DEC_WS_0B006D06_The_number_of_entries_in_GuardAddressTakenIatEntryTable_ },
			{ _DEC_WS_7F013820_GuardLongJumpTargetTable, MX_G_CFG, MX_T_VA, P, MX_TB_LONGJUMP, false, _DEC_WS_B1BDF161_The_address_of_the_table_of_long_jump_target_RVAs_ },
			{ _DEC_WS_0CF1F304_GuardLongJumpTargetCount, MX_G_CFG, MX_T_COUNT, P, MX_TB_LONGJUMP, false, _DEC_WS_32C3B57D_The_number_of_entries_in_GuardLongJumpTargetTable_ },
			{ _DEC_WS_AA9C7D60_DynamicValueRelocTable, MX_G_DYNAMIC_RF, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_F4D20244_The_address_of_the_dynamic_value_relocation_table__superseded_by_the_offset_and_section_fields__ },
			{ _DEC_WS_7F7842E5_CHPEMetadataPointer, MX_G_METADATA, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_65D57949_The_address_of_hybrid__CHPE__ARM64EC__ARM64X__metadata_ },
			{ _DEC_WS_25BF8A7D_GuardRFFailureRoutine, MX_G_DYNAMIC_RF, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_2202CCD8_The_Return_Flow_Guard_failure_routine__legacy__ },
			{ _DEC_WS_14474917_GuardRFFailureRoutineFunctionPointer, MX_G_DYNAMIC_RF, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_8294E247_The_pointer_slot_for_the_Return_Flow_Guard_failure_routine__legacy__ },
			{ _DEC_WS_74696268_DynamicValueRelocTableOffset, MX_G_DYNAMIC_RF, MX_T_SECTION_OFFSET, 4, MX_TB_NONE, false, _DEC_WS_3F1E425B_The_offset_of_the_dynamic_value_relocation_table_in_its_section_ },
			{ _DEC_WS_E8E422F9_DynamicValueRelocTableSection, MX_G_DYNAMIC_RF, MX_T_SECTION_INDEX, 2, MX_TB_NONE, false, _DEC_WS_DDE5172A_The_1_based_index_of_the_section_that_holds_the_dynamic_value_relocation_table_ },
			{ _DEC_WS_ED033DD9_Reserved2, MX_G_OTHER, MX_T_RESERVED, 2, MX_TB_NONE, false, _DEC_WS_D1DCF4ED_Reserved__should_be_zero_ },
			{ _DEC_WS_9AF84123_GuardRFVerifyStackPointerFunctionPointer, MX_G_DYNAMIC_RF, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_61BB9591_The_pointer_slot_for_the_Return_Flow_Guard_stack_pointer_check__legacy__ },
			{ _DEC_WS_F0E8AB28_HotPatchTableOffset, MX_G_METADATA, MX_T_RVA, 4, MX_TB_NONE, false, _DEC_WS_C5113847_The_offset_of_the_hot_patch_table_ },
			{ _DEC_WS_9A040D4F_Reserved3, MX_G_OTHER, MX_T_RESERVED, 4, MX_TB_NONE, false, _DEC_WS_D1DCF4ED_Reserved__should_be_zero_ },
			{ _DEC_WS_C706807C_EnclaveConfigurationPointer, MX_G_METADATA, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_52B08E18_The_address_of_the_enclave_configuration__IMAGE_ENCLAVE_CONFIG__ },
			{ _DEC_WS_C891351C_VolatileMetadataPointer, MX_G_METADATA, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_B0A5A5E7_The_address_of_volatile_memory_access_metadata__ARM64_emulation_hints__ },
			{ _DEC_WS_CFBDB2ED_GuardEHContinuationTable, MX_G_EH_XFG, MX_T_VA, P, MX_TB_EHCONT, false, _DEC_WS_5D1CAA64_The_address_of_the_table_of_valid_EH_continuation_RVAs_ },
			{ _DEC_WS_BC4D79C9_GuardEHContinuationCount, MX_G_EH_XFG, MX_T_COUNT, P, MX_TB_EHCONT, false, _DEC_WS_D7A6B7FA_The_number_of_entries_in_GuardEHContinuationTable_ },
			{ _DEC_WS_89FABB8D_GuardXFGCheckFunctionPointer, MX_G_EH_XFG, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_06C17899_The_pointer_slot_for_the_XFG_check_function_ },
			{ _DEC_WS_004793CD_GuardXFGDispatchFunctionPointer, MX_G_EH_XFG, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_9A79E513_The_pointer_slot_for_the_XFG_dispatch_function_ },
			{ _DEC_WS_843788A2_GuardXFGTableDispatchFunctionPointer, MX_G_EH_XFG, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_FEC3B223_The_pointer_slot_for_the_XFG_table_dispatch_function_ },
			{ _DEC_WS_3555A05D_CastGuardOsDeterminedFailureMode, MX_G_OTHER, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_0CA438AD_The_address_of_the_CastGuard_failure_mode_value_ },
			{ _DEC_WS_15CD6081_GuardMemcpyFunctionPointer, MX_G_OTHER, MX_T_VA, P, MX_TB_NONE, true, _DEC_WS_B4FFD81D_The_pointer_slot_for_the_guarded_memcpy_function_ },
			{ _DEC_WS_015DD57A_UmaFunctionPointers, MX_G_OTHER, MX_T_VA, P, MX_TB_NONE, false, _DEC_WS_A8D25609_The_address_of_the_UMA_function_pointer_table__newer_structures__ },
		};
		if ( !m_bIs64 ) { std::swap( vDefs[12], vDefs[13] ); }
		uint32_t ui32Off = 0;
		for ( auto & aDef : vDefs ) {
			const uint32_t ui32Align = std::min<uint32_t>( aDef.ui32Size, 8 );
			ui32Off = (ui32Off + ui32Align - 1) & ~(ui32Align - 1);
			if ( aDef.wsName == _DEC_WS_4C5D42A1_CodeIntegrity_Flags ) { ui32Off = (ui32Off + 3) & ~3U; }
			MX_FIELD fField;
			fField.wsName = aDef.wsName;
			fField.ui32Group = aDef.ui32Group;
			fField.ui32Type = aDef.ui32Type;
			fField.ui32Offset = ui32Off;
			fField.ui32Size = aDef.ui32Size;
			fField.ui32Table = aDef.ui32Table;
			fField.bSlot = aDef.bSlot;
			fField.bNested = aDef.wsName.compare( 0, 14, _DEC_WS_69B378C7_CodeIntegrity_ ) == 0;
			fField.wsDescription = aDef.wsDescription;
			m_vFields.push_back( fField );
			ui32Off += aDef.ui32Size;
		}
		m_ui32KnownSize = ui32Off;
	}

	/**
	 * Reads the field values and resolves pointers.
	 **/
	void CPeLoadConfig::ReadFields() {
		const uint32_t ui32Struct = m_ui32StructSize;
		for ( auto & aField : m_vFields ) {
			aField.ui32Available = aField.ui32Offset >= ui32Struct ? 0 : std::min( aField.ui32Size, ui32Struct - aField.ui32Offset );
			if ( !aField.ui32Available ) {
				aField.ui32State = MX_FS_NOT_PRESENT;
				aField.wsInterpretation = _DEC_WS_D24C33D6_The_structure_ends_before_this_field_;
				continue;
			}
			std::copy( m_vBytes.begin() + aField.ui32Offset, m_vBytes.begin() + aField.ui32Offset + aField.ui32Available, aField.ui8Bytes );
			for ( uint32_t I = aField.ui32Size; I-- > 0; ) { aField.ui64Value = (aField.ui64Value << 8) | aField.ui8Bytes[I]; }
			if ( aField.ui32Available < aField.ui32Size ) {
				aField.ui32State = MX_FS_INVALID;
				aField.vProblems.push_back( _DEC_WS_9780EEC1_The_structure_ends_inside_this_field__ + Dec( aField.ui32Available ) + _DEC_WS_CA3410D6__of_ + Dec( aField.ui32Size ) + _DEC_WS_62DDB9E9__bytes__ );
				aField.wsInterpretation = _DEC_WS_5C82DC6C_Truncated__the_value_cannot_be_interpreted_;
				continue;
			}
			const uint64_t ui64V = aField.ui64Value;
			aField.ui32State = ui64V ? MX_FS_PRESENT : MX_FS_ZERO;
			switch ( aField.ui32Type ) {
				case MX_T_SIZE : {
					aField.wsInterpretation = Dec( ui64V ) + (ui64V == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes);
					break;
				}
				case MX_T_COUNT : {}		MX_FALLTHROUGH
				case MX_T_INTEGER : {
					aField.wsInterpretation = Dec( ui64V );
					if ( aField.wsName == _DEC_WS_2B13EF3F_CodeIntegrity_Catalog && ui64V == 0xFFFF ) { aField.wsInterpretation = _DEC_WS_34F553BD_No_catalog__0xFFFF_; }
					break;
				}
				case MX_T_TIMESTAMP : {
					if ( !ui64V ) {
						aField.wsInterpretation = _DEC_WS_C5CF792A_Not_set;
						break;
					}
					int64_t i64Days = int64_t( ui64V / 86400 );
					const uint32_t ui32Secs = uint32_t( ui64V % 86400 );
					i64Days += 719468;
					const int64_t i64Era = i64Days / 146097;
					const uint32_t ui32Doe = uint32_t( i64Days - i64Era * 146097 );
					const uint32_t ui32Yoe = (ui32Doe - ui32Doe / 1460 + ui32Doe / 36524 - ui32Doe / 146096) / 365;
					int64_t i64Year = int64_t( ui32Yoe ) + i64Era * 400;
					const uint32_t ui32Doy = ui32Doe - (365 * ui32Yoe + ui32Yoe / 4 - ui32Yoe / 100);
					const uint32_t ui32Mp = (5 * ui32Doy + 2) / 153;
					const uint32_t ui32Day = ui32Doy - (153 * ui32Mp + 2) / 5 + 1;
					const uint32_t ui32Month = ui32Mp < 10 ? ui32Mp + 3 : ui32Mp - 9;
					if ( ui32Month <= 2 ) { ++i64Year; }
					auto fPad = []( uint64_t _ui64V, uint32_t _ui32W ) {
						std::wstring wsRet = Dec( _ui64V );
						while ( wsRet.size() < _ui32W ) { wsRet.insert( wsRet.begin(), L'0' ); }
						return wsRet;
					};
					aField.wsInterpretation = fPad( uint64_t( i64Year ), 4 ) + _DEC_WS_97DDB3F8__ + fPad( ui32Month, 2 ) + _DEC_WS_97DDB3F8__ + fPad( ui32Day, 2 ) + _DEC_WS_E96CCF45__ + fPad( ui32Secs / 3600, 2 ) + _DEC_WS_140E363F__ +
						fPad( (ui32Secs / 60) % 60, 2 ) + _DEC_WS_140E363F__ + fPad( ui32Secs % 60, 2 ) + _DEC_WS_DA031403__UTC;
					break;
				}
				case MX_T_RESERVED : {
					aField.wsInterpretation = ui64V ? _DEC_WS_199DDFAF_Nonzero_reserved_value : _DEC_WS_86A3889C_Zero__expected_;
					if ( ui64V ) {
						aField.ui32State = MX_FS_WARNING;
						aField.vProblems.push_back( _DEC_WS_686974D6_Reserved_fields_are_expected_to_be_zero_ );
					}
					break;
				}
				case MX_T_SECTION_INDEX : {
					if ( !ui64V ) { aField.wsInterpretation = _DEC_WS_A94AD6D7_No_section; }
					else if ( ui64V > m_vSections.size() ) {
						aField.wsInterpretation = _DEC_WS_20822180_Section_ + Dec( ui64V ) + _DEC_WS_124C18C4__does_not_exist;
						aField.ui32State = MX_FS_INVALID;
						aField.vProblems.push_back( _DEC_WS_D3BE248F_The_section_index_is_beyond_the_section_table_ );
					}
					else {
						std::wstring wsName;
						for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && m_vSections[size_t( ui64V - 1 )].Name[I]; ++I ) {
							const uint8_t ui8C = m_vSections[size_t( ui64V - 1 )].Name[I];
							wsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
						}
						aField.wsInterpretation = _DEC_WS_20822180_Section_ + Dec( ui64V ) + _DEC_WS_E1E89EA7___ + wsName + _DEC_WS_90B077E1__;
					}
					break;
				}
				case MX_T_SECTION_OFFSET : {
					aField.wsInterpretation = _DEC_WS_A05B2EC7_Offset_ + Hex( ui64V, 8 ) + _DEC_WS_70E6CB59__in_the_section_named_by_DynamicValueRelocTableSection;
					break;
				}
				case MX_T_RVA : {
					if ( !ui64V ) {
						aField.wsInterpretation = _DEC_WS_85F95371_Null;
						break;
					}
					aField.tTarget = ResolveRva( ui64V );
					aField.wsInterpretation = aField.tTarget.bValid ? (_DEC_WS_FA7D14BB_RVA_ + Hex( ui64V, 8 )) : _DEC_WS_52AAE248_Outside_the_image;
					if ( !aField.tTarget.bValid ) {
						aField.ui32State = MX_FS_INVALID;
						aField.vProblems.push_back( _DEC_WS_3BBC7D4A_The_RVA_is_outside_the_image_ );
					}
					break;
				}
				case MX_T_VA : {
					if ( !ui64V ) {
						aField.wsInterpretation = _DEC_WS_85F95371_Null;
						break;
					}
					aField.tTarget = ResolveVa( ui64V );
					if ( !aField.tTarget.bValid ) {
						aField.ui32State = MX_FS_INVALID;
						aField.wsInterpretation = _DEC_WS_9227317B_Outside_the_image_at_its_preferred_base;
						aField.vProblems.push_back( _DEC_WS_D671BB9D_The_pointer_does_not_point_into_the_image_ );
						break;
					}
					aField.wsInterpretation = _DEC_WS_FA7D14BB_RVA_ + Hex( aField.tTarget.ui32Rva, 8 );
					if ( aField.bSlot ) {
						uint8_t ui8Slot[8] = {};
						const uint32_t ui32P = m_bIs64 ? 8 : 4;
						if ( m_ppoPe->ReadRelocBytes( aField.tTarget.ui32Rva, ui8Slot, ui32P ) == ui32P ) {
							aField.bSlotRead = true;
							for ( uint32_t I = ui32P; I-- > 0; ) { aField.ui64SlotValue = (aField.ui64SlotValue << 8) | ui8Slot[I]; }
							aField.tSlotTarget = ResolveVa( aField.ui64SlotValue );
							aField.wsInterpretation += _DEC_WS_5C10DDA6___the_slot_holds_ + Hex( aField.ui64SlotValue, m_bIs64 ? 16 : 8 );
						}
					}
					break;
				}
				default : {
					aField.wsInterpretation = Hex( ui64V, aField.ui32Size * 2 );
					if ( aField.wsName == _DEC_WS_DDED47FD_GuardFlags ) {
						size_t sSet = 0;
						for ( size_t I = 0; I < GuardFlagCount(); ++I ) {
							std::wstring wsN, wsM;
							if ( ui64V & GuardFlag( I, wsN, wsM ) ) { ++sSet; }
						}
						aField.wsInterpretation = Dec( sSet ) + _DEC_WS_43B58F7B__flags_set__guard_table_entries_are_ + Dec( 4 + (ui64V >> 28) ) + _DEC_WS_C1D51046__bytes;
					}
					else if ( aField.wsName == _DEC_WS_B878A3C7_DependentLoadFlags && ui64V ) {
						std::wstring wsFlags;
						const std::pair<uint32_t, std::wstring> pFlags[] = { { 0x100, _DEC_WS_58AAA34F_DLL_LOAD_DIR }, { 0x200, _DEC_WS_F74B4419_APPLICATION_DIR }, { 0x400, _DEC_WS_F9810937_USER_DIRS },
							{ 0x800, _DEC_WS_A77B1656_SYSTEM32 }, { 0x1000, _DEC_WS_17012907_DEFAULT_DIRS } };
						for ( auto & aFlag : pFlags ) {
							if ( ui64V & aFlag.first ) {
								if ( wsFlags.size() ) { wsFlags += _DEC_WS_7FE889C0____; }
								wsFlags += _DEC_WS_B7998FE0_LOAD_LIBRARY_SEARCH_ + aFlag.second;
							}
						}
						aField.wsInterpretation = wsFlags.size() ? wsFlags : aField.wsInterpretation;
					}
				}
			}
			if ( (aField.wsName == _DEC_WS_AA0DF487_SEHandlerTable || aField.wsName == _DEC_WS_D9FD3FA3_SEHandlerCount) && !IsX86() ) {
				if ( ui64V ) {
					aField.ui32State = MX_FS_WARNING;
					aField.vProblems.push_back( _DEC_WS_611CEDAD_SafeSEH_applies_only_to_IA_32_images__this_field_should_be_zero_ );
				}
				else { aField.ui32State = MX_FS_NA; }
			}
			if ( aField.wsName == _DEC_WS_EA8AA0A4_LockPrefixTable && !IsX86() && !ui64V ) { aField.ui32State = MX_FS_NA; }
		}
		for ( size_t I = 0; I < m_vFields.size(); ++I ) {
			MX_FIELD & fPtr = m_vFields[I];
			if ( fPtr.ui32Table == MX_TB_NONE || fPtr.ui32Type != MX_T_VA || I + 1 >= m_vFields.size() ) { continue; }
			MX_FIELD & fCount = m_vFields[I+1];
			if ( fCount.ui32Table != fPtr.ui32Table || fPtr.ui32Available != fPtr.ui32Size || fCount.ui32Available != fCount.ui32Size ) { continue; }
			if ( (fPtr.ui64Value != 0) != (fCount.ui64Value != 0) ) {
				for ( MX_FIELD * pfF : { &fPtr, &fCount } ) {
					if ( pfF->ui32State == MX_FS_PRESENT || pfF->ui32State == MX_FS_ZERO ) { pfF->ui32State = MX_FS_WARNING; }
					pfF->vProblems.push_back( _DEC_WS_08677CC3_The_table_pointer_and_count_disagree__one_is_zero_and_the_other_is_not__ );
				}
			}
		}
	}

	/**
	 * Reads a referenced table.
	 *
	 * \param _ui32Table The table (MX_TABLE_ID).
	 * \param _wsPointer The name of the pointer field.
	 * \param _wsCount The name of the count field.
	 **/
	void CPeLoadConfig::ReadTable( uint32_t _ui32Table, const std::wstring &_wsPointer, const std::wstring &_wsCount ) {
		MX_TABLE & tTable = m_tTables[_ui32Table];
		tTable.ui32Id = _ui32Table;
		tTable.bApplicable = _ui32Table != MX_TB_SAFESEH || IsX86();
		tTable.ui32Stride = _ui32Table == MX_TB_SAFESEH ? 4 : GuardStride();
		uint64_t ui64Va = 0, ui64Count = 0;
		Value( _wsPointer, ui64Va );
		Value( _wsCount, ui64Count );
		tTable.ui64Va = ui64Va;
		tTable.ui64Count = ui64Count;
		tTable.bPresent = ui64Va && ui64Count;
		if ( ui64Count > (~0ULL) / tTable.ui32Stride ) { tTable.bOverflow = true; }
		else { tTable.ui64TotalSize = ui64Count * tTable.ui32Stride; }
		if ( !tTable.bPresent ) { return; }
		tTable.tTable = ResolveVa( ui64Va );
		if ( !tTable.tTable.bValid || tTable.bOverflow ) {
			tTable.bTruncated = true;
			return;
		}
		const uint64_t ui64Entries = std::min<uint64_t>( ui64Count, MX_MAX_TABLE_ENTRIES );
		std::vector<uint8_t> vData( size_t( ui64Entries * tTable.ui32Stride ) );
		const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( tTable.tTable.ui32Rva, vData.data(), vData.size() );
		const uint64_t ui64Read = std::min<uint64_t>( ui64Got / tTable.ui32Stride, ui64Entries );
		if ( ui64Read < ui64Count ) { tTable.bTruncated = true; }
		tTable.vEntries.reserve( size_t( ui64Read ) );
		uint32_t ui32Last = 0;
		for ( uint64_t I = 0; I < ui64Read; ++I ) {
			const uint8_t * pui8E = vData.data() + I * tTable.ui32Stride;
			MX_TABLE_ENTRY teEntry;
			teEntry.ui32Index = uint32_t( I );
			teEntry.ui32EntryRva = uint32_t( tTable.tTable.ui32Rva + I * tTable.ui32Stride );
			teEntry.bEntryFile = m_ppoPe->RvaToFileOffset( teEntry.ui32EntryRva, teEntry.ui64EntryOffset );
			teEntry.ui32TargetRva = uint32_t( pui8E[0] ) | (uint32_t( pui8E[1] ) << 8) | (uint32_t( pui8E[2] ) << 16) | (uint32_t( pui8E[3] ) << 24);
			teEntry.vMetadata.assign( pui8E + 4, pui8E + tTable.ui32Stride );
			if ( teEntry.vMetadata.size() ) {
				std::wstring wsBytes;
				for ( auto aByte : teEntry.vMetadata ) {
					if ( wsBytes.size() ) { wsBytes.push_back( L' ' ); }
					wsBytes += Hex( aByte, 2 ).substr( 2 );
				}
				const std::wstring wsFlags = (_ui32Table == MX_TB_GFIDS) ? GfidsFlagsText( teEntry.vMetadata[0] ) : std::wstring();
				teEntry.wsMetadata = wsFlags.size() ? (wsBytes + _DEC_WS_E1E89EA7___ + wsFlags + _DEC_WS_90B077E1__) : wsBytes;
			}
			teEntry.tTarget = ResolveRva( teEntry.ui32TargetRva );
			if ( _ui32Table == MX_TB_IAT ) {
				auto aImp = m_mImports.find( teEntry.ui32TargetRva );
				if ( aImp != m_mImports.end() ) { teEntry.sImport = aImp->second.second; }
				else {
					++tTable.sUnrecognized;
					teEntry.bProblem = true;
				}
			}
			else {
				const bool bCode = teEntry.tTarget.bValid && teEntry.tTarget.sSection < m_vSections.size() &&
					(m_vSections[teEntry.tTarget.sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE));
				if ( !bCode ) {
					++tTable.sOutside;
					teEntry.bProblem = true;
				}
			}
			if ( I ) {
				if ( teEntry.ui32TargetRva == ui32Last ) {
					++tTable.sDuplicates;
					teEntry.bProblem = true;
				}
				else if ( teEntry.ui32TargetRva < ui32Last ) {
					++tTable.sUnsorted;
					teEntry.bProblem = true;
				}
			}
			ui32Last = teEntry.ui32TargetRva;
			tTable.vEntries.push_back( std::move( teEntry ) );
		}
	}

	/**
	 * Builds the mitigation list.
	 **/
	void CPeLoadConfig::BuildMitigations() {
		const uint16_t ui16Dll = m_ppoPe->DllCharacteristics();
		const uint32_t ui32Gf = m_ui32GuardFlags;
		auto fAdd = [&]( const std::wstring &_wsName, uint32_t _ui32Status, const std::wstring &_wsResult, const std::wstring &_wsEvidence ) {
			m_vMitigations.push_back( { _wsName, _ui32Status, _wsResult, _wsEvidence } );
		};
		auto fYes = []( bool _bV ) { return _bV ? _DEC_WS_E61425DC_set : _DEC_WS_E5B1F106_clear; };
		uint64_t ui64V = 0;
		const bool bGuardCf = (ui16Dll & 0x4000) != 0, bInstr = (ui32Gf & MX_GF_CF_INSTRUMENTED) != 0;
		fAdd( _DEC_WS_387883AC_Control_Flow_Guard, bInstr && bGuardCf ? MX_MS_YES : ((bInstr || bGuardCf) ? MX_MS_PARTIAL : MX_MS_NO), bInstr && bGuardCf ? _DEC_WS_0B45ADB5_Instrumented : ((bInstr || bGuardCf) ? _DEC_WS_E2887688_Inconsistent : _DEC_WS_C5CF5B7E_Not_declared),
			_DEC_WS_7614886C_GuardFlags_CF_INSTRUMENTED_ + fYes( bInstr ) + _DEC_WS_71541FCC___DllCharacteristics_GUARD_CF_ + fYes( bGuardCf ) + _DEC_WS_0ED4E242__ );
		const MX_TABLE & tGfids = m_tTables[MX_TB_GFIDS];
		const bool bTableFlag = (ui32Gf & MX_GF_CF_FUNCTION_TABLE_PRESENT) != 0;
		fAdd( _DEC_WS_AB937986_CFG_Function_Table, tGfids.bPresent && bTableFlag ? MX_MS_YES : ((tGfids.bPresent || bTableFlag) ? MX_MS_PARTIAL : MX_MS_NO),
			tGfids.bPresent ? (Dec( tGfids.ui64Count ) + _DEC_WS_EDBDCA54__entries__ + Dec( tGfids.ui32Stride ) + _DEC_WS_91BE4493__bytes_each) : _DEC_WS_FBBC5D1E_Not_present,
			_DEC_WS_4D0CAE99_CF_FUNCTION_TABLE_PRESENT_ + fYes( bTableFlag ) + _DEC_WS_62AC7398___GuardCFFunctionTable_ + Hex( tGfids.ui64Va, m_bIs64 ? 16 : 8 ) + _DEC_WS_FFD1263A___count_ + Dec( tGfids.ui64Count ) + _DEC_WS_0ED4E242__ );
		const bool bEsInfo = (ui32Gf & MX_GF_CF_EXPORT_SUPPRESSION_INFO_PRESENT) != 0, bEsOn = (ui32Gf & MX_GF_CF_ENABLE_EXPORT_SUPPRESSION) != 0;
		fAdd( _DEC_WS_9115BE6C_CFG_Export_Suppression, bEsInfo && bEsOn ? MX_MS_YES : (bEsInfo || bEsOn ? MX_MS_PARTIAL : MX_MS_NO), bEsOn ? _DEC_WS_1AA3990C_Requested : (bEsInfo ? _DEC_WS_F3E77972_Metadata_only : _DEC_WS_C5CF5B7E_Not_declared),
			_DEC_WS_044885E6_CF_EXPORT_SUPPRESSION_INFO_PRESENT_ + fYes( bEsInfo ) + _DEC_WS_8EAB4A4B___CF_ENABLE_EXPORT_SUPPRESSION_ + fYes( bEsOn ) + _DEC_WS_0ED4E242__ );
		const bool bCookie = Value( _DEC_WS_26ACC8BE_SecurityCookie, ui64V ) && ui64V;
		const bool bUnused = (ui32Gf & MX_GF_SECURITY_COOKIE_UNUSED) != 0;
		fAdd( _DEC_WS_2946D719_Security_Cookie, bCookie && !bUnused ? MX_MS_YES : (bCookie ? MX_MS_PARTIAL : MX_MS_NO), bCookie ? (bUnused ? _DEC_WS_5E6796F6_Pointer_present__marked_unused : _DEC_WS_3201978B_Present) : _DEC_WS_FBBC5D1E_Not_present,
			_DEC_WS_C593FD06_SecurityCookie_ + Hex( bCookie ? ui64V : 0, m_bIs64 ? 16 : 8 ) + _DEC_WS_24825A19___SECURITY_COOKIE_UNUSED_ + fYes( bUnused ) + _DEC_WS_0ED4E242__ );
		const MX_TABLE & tEh = m_tTables[MX_TB_EHCONT];
		const bool bEhFlag = (ui32Gf & MX_GF_EH_CONTINUATION_TABLE_PRESENT) != 0;
		fAdd( _DEC_WS_09257733_EH_Continuation, tEh.bPresent && bEhFlag ? MX_MS_YES : (tEh.bPresent || bEhFlag ? MX_MS_PARTIAL : MX_MS_NO), tEh.bPresent ? (Dec( tEh.ui64Count ) + _DEC_WS_AE7B7C52__targets) : _DEC_WS_C5CF5B7E_Not_declared,
			_DEC_WS_D8B50FC8_EH_CONTINUATION_TABLE_PRESENT_ + fYes( bEhFlag ) + _DEC_WS_E4831213___GuardEHContinuationCount_ + Dec( tEh.ui64Count ) + _DEC_WS_0ED4E242__ );
		uint64_t ui64XCheck = 0, ui64XDisp = 0;
		Value( _DEC_WS_89FABB8D_GuardXFGCheckFunctionPointer, ui64XCheck );
		Value( _DEC_WS_004793CD_GuardXFGDispatchFunctionPointer, ui64XDisp );
		const bool bXfg = (ui32Gf & MX_GF_XFG_ENABLED) != 0;
		fAdd( _DEC_WS_D3759AAA_XFG, bXfg && ui64XCheck ? MX_MS_YES : (bXfg || ui64XCheck ? MX_MS_PARTIAL : MX_MS_NO), bXfg ? _DEC_WS_4563817F_Declared : _DEC_WS_C5CF5B7E_Not_declared,
			_DEC_WS_3544B965_XFG_ENABLED_ + fYes( bXfg ) + _DEC_WS_748C357B___GuardXFGCheckFunctionPointer_ + Hex( ui64XCheck, m_bIs64 ? 16 : 8 ) + _DEC_WS_C01A5837___GuardXFGDispatchFunctionPointer_ + Hex( ui64XDisp, m_bIs64 ? 16 : 8 ) + _DEC_WS_0ED4E242__ );
		const MX_TABLE & tSeh = m_tTables[MX_TB_SAFESEH];
		const bool bNoSeh = (ui16Dll & 0x0400) != 0;
		if ( !IsX86() ) { fAdd( _DEC_WS_CD80977C_SafeSEH, MX_MS_NA, _DEC_WS_4D69D5B1_N_A__table_based_exception_handling_, _DEC_WS_6BA87BAA_SafeSEH_applies_only_to_IA_32_images_ ); }
		else {
			fAdd( _DEC_WS_CD80977C_SafeSEH, tSeh.bPresent || bNoSeh ? MX_MS_YES : MX_MS_NO, bNoSeh ? _DEC_WS_D51BCD01_No_SEH__NO_SEH_ : (tSeh.bPresent ? (Dec( tSeh.ui64Count ) + _DEC_WS_FF92AF77__handlers) : _DEC_WS_FBBC5D1E_Not_present),
				_DEC_WS_A66AC028_SEHandlerCount_ + Dec( tSeh.ui64Count ) + _DEC_WS_AA5BFF0F___DllCharacteristics_NO_SEH_ + fYes( bNoSeh ) + _DEC_WS_0ED4E242__ );
		}
		const bool bRfI = (ui32Gf & MX_GF_RF_INSTRUMENTED) != 0, bRfE = (ui32Gf & MX_GF_RF_ENABLE) != 0, bRfS = (ui32Gf & MX_GF_RF_STRICT) != 0;
		fAdd( _DEC_WS_CDCDC18D_Return_Flow_Guard, bRfI || bRfE ? MX_MS_YES : MX_MS_NO, bRfI || bRfE ? _DEC_WS_2F152C1E_Declared__legacy__not_enforced_by_current_Windows_ : _DEC_WS_C5CF5B7E_Not_declared,
			_DEC_WS_C9989407_RF_INSTRUMENTED_ + fYes( bRfI ) + _DEC_WS_BC922981___RF_ENABLE_ + fYes( bRfE ) + _DEC_WS_B215AFF6___RF_STRICT_ + fYes( bRfS ) + _DEC_WS_0ED4E242__ );
		const bool bDyn = (ui16Dll & 0x0040) != 0;
		const bool bRelocs = m_ppoPe->DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_BASERELOC && m_ppoPe->DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].Size != 0;
		const bool bStripped = (m_ppoPe->CoffHeader().Characteristics & MX_IMAGE_FILE_RELOCS_STRIPPED) != 0;
		fAdd( _DEC_WS_B5BF407C_ASLR, bDyn && bRelocs && !bStripped ? MX_MS_YES : (bDyn ? MX_MS_PARTIAL : MX_MS_NO), bDyn ? (bRelocs && !bStripped ? _DEC_WS_9F448218_Enabled : _DEC_WS_A766A007_Requested_without_relocations) : _DEC_WS_6D240540_Not_requested,
			_DEC_WS_6EE15415_DYNAMIC_BASE_ + fYes( bDyn ) + _DEC_WS_4C19582C___base_relocations_ + (bRelocs ? _DEC_WS_FDBCAE17_present : _DEC_WS_0A18ACC4_absent) + _DEC_WS_429A659C___RELOCS_STRIPPED_ + fYes( bStripped ) + _DEC_WS_0ED4E242__ );
		const bool bHe = (ui16Dll & 0x0020) != 0;
		if ( !m_bIs64 ) { fAdd( _DEC_WS_134B95DD_High_Entropy_ASLR, MX_MS_NA, _DEC_WS_E2F29EB3_N_A__PE32_, _DEC_WS_EB585425_HIGH_ENTROPY_VA_applies_to_64_bit_images_ ); }
		else { fAdd( _DEC_WS_134B95DD_High_Entropy_ASLR, bHe && bDyn ? MX_MS_YES : (bHe ? MX_MS_PARTIAL : MX_MS_NO), bHe ? (bDyn ? _DEC_WS_9F448218_Enabled : _DEC_WS_41F54642_Requested_without_DYNAMIC_BASE) : _DEC_WS_6D240540_Not_requested, _DEC_WS_3D0641A0_HIGH_ENTROPY_VA_ + fYes( bHe ) + _DEC_WS_0ED4E242__ ); }
		const bool bNx = (ui16Dll & 0x0100) != 0;
		fAdd( _DEC_WS_A1F53E7A_NX_Compatibility, bNx ? MX_MS_YES : MX_MS_NO, bNx ? _DEC_WS_844C73AA_Compatible : _DEC_WS_C5CF5B7E_Not_declared, _DEC_WS_52174609_NX_COMPAT_ + fYes( bNx ) + _DEC_WS_0ED4E242__ );
		bool bExFound = false;
		uint32_t ui32Ex = 0;
		for ( auto & aDbg : m_ppoPe->DebugInfo() ) {
			if ( aDbg.iddDir.Type == 20 ) {
				bExFound = true;
				ui32Ex = aDbg.ui32ExDllCharacteristics;
			}
		}
		const bool bCet = (ui32Ex & 0x01) != 0;
		fAdd( _DEC_WS_955338BB_CET_Compatibility, bCet ? MX_MS_YES : MX_MS_NO, bCet ? ((ui32Ex & 0x02) ? _DEC_WS_D0CBE78C_Compatible__strict_ : _DEC_WS_844C73AA_Compatible) : _DEC_WS_C5CF5B7E_Not_declared,
			bExFound ? (_DEC_WS_72A48A4E_IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS_ + Hex( ui32Ex, 8 ) + _DEC_WS_17169684___CET_COMPAT_ + fYes( bCet ) + _DEC_WS_0ED4E242__) : _DEC_WS_0420C260_No_extended_DLL_characteristics_in_the_debug_directory_ );
		const bool bCfi = (ui32Ex & 0x40) != 0;
		fAdd( _DEC_WS_8C570A84_Forward_CFI_Compatibility, bCfi ? MX_MS_YES : MX_MS_NO, bCfi ? _DEC_WS_844C73AA_Compatible : _DEC_WS_C5CF5B7E_Not_declared,
			bExFound ? (_DEC_WS_3D4070B1_FORWARD_CFI_COMPAT_ + fYes( bCfi ) + _DEC_WS_FED2961A___decoded_on_the_Debug_Information_page_) : _DEC_WS_0420C260_No_extended_DLL_characteristics_in_the_debug_directory_ );
		uint64_t ui64Cast = 0, ui64Memcpy = 0;
		Value( _DEC_WS_3555A05D_CastGuardOsDeterminedFailureMode, ui64Cast );
		Value( _DEC_WS_15CD6081_GuardMemcpyFunctionPointer, ui64Memcpy );
		const bool bCast = (ui32Gf & MX_GF_CASTGUARD_PRESENT) != 0;
		fAdd( _DEC_WS_F895C5FD_CastGuard, bCast ? MX_MS_YES : (ui64Cast ? MX_MS_PARTIAL : MX_MS_NO), bCast ? _DEC_WS_3201978B_Present : _DEC_WS_C5CF5B7E_Not_declared, _DEC_WS_7BC6CBAA_CASTGUARD_PRESENT_ + fYes( bCast ) + _DEC_WS_55F3BA91___CastGuardOsDeterminedFailureMode_ + Hex( ui64Cast, m_bIs64 ? 16 : 8 ) + _DEC_WS_0ED4E242__ );
		const bool bMem = (ui32Gf & MX_GF_MEMCPY_PRESENT) != 0;
		fAdd( _DEC_WS_7566DC4E_Guarded_Memcpy, bMem && ui64Memcpy ? MX_MS_YES : (bMem || ui64Memcpy ? MX_MS_PARTIAL : MX_MS_NO), bMem ? _DEC_WS_0B45ADB5_Instrumented : _DEC_WS_C5CF5B7E_Not_declared,
			_DEC_WS_FB096C1F_MEMCPY_PRESENT_ + fYes( bMem ) + _DEC_WS_0FABBA26___GuardMemcpyFunctionPointer_ + Hex( ui64Memcpy, m_bIs64 ? 16 : 8 ) + _DEC_WS_0ED4E242__ );
	}

	/**
	 * Fills the checks.
	 **/
	void CPeLoadConfig::Validate() {
		if ( !m_bPresent ) {
			for ( uint32_t I = 0; I < MX_C_TOTAL; ++I ) { SetCheck( I, MX_R_NOT_APPLICABLE, 0, _DEC_WS_874CB571_There_is_no_load_configuration_directory_ ); }
			return;
		}
		const uint32_t ui32Need = m_ui32Declared ? m_ui32Declared : m_ui32DirSize;
		if ( m_ui32SizeOfImage && uint64_t( m_ui32DirRva ) + 4 > m_ui32SizeOfImage ) { SetCheck( MX_C_DIRECTORY, MX_R_FAIL, 1, _DEC_WS_979F3235_The_directory_RVA_is_outside_the_image_ ); }
		else if ( m_vBytes.size() < 4 ) { SetCheck( MX_C_DIRECTORY, MX_R_FAIL, 1, _DEC_WS_D2F1C234_The_directory_is_not_backed_by_readable_section_data_ ); }
		else if ( m_vBytes.size() < ui32Need ) { SetCheck( MX_C_DIRECTORY, MX_R_WARNING, 1, _DEC_WS_43266886_Only_ + Dec( m_vBytes.size() ) + _DEC_WS_CA3410D6__of_ + Dec( ui32Need ) + _DEC_WS_88470159__bytes_are_readable_ ); }
		else { SetCheck( MX_C_DIRECTORY, MX_R_PASS, 0, _DEC_WS_6CEA6AFD_The_directory_lies_in_readable_section_data_ ); }
		if ( !m_ui32Declared ) { SetCheck( MX_C_SIZES, MX_R_FAIL, 1, _DEC_WS_0808A4B7_The_Size_member_is_zero_or_unreadable_ ); }
		else if ( m_ui32Declared != m_ui32DirSize ) {
			SetCheck( MX_C_SIZES, MX_R_WARNING, 1, _DEC_WS_0A0E0DD3_The_data_directory_says_ + Dec( m_ui32DirSize ) + _DEC_WS_DD36981C__bytes_but_Size_says_ + Dec( m_ui32Declared ) +
				_DEC_WS_91DB7AD2____Windows_uses_Size__some_older_linkers_wrote_a_fixed_directory_size_ );
		}
		else if ( m_ui32Declared > m_ui32KnownSize ) { SetCheck( MX_C_SIZES, MX_R_INFO, 0, Dec( m_ui32Declared - m_ui32KnownSize ) + (m_ui32Declared - m_ui32KnownSize == 1 ? _DEC_WS_025CCA18__byte_follows_the_fields_PE_Works_knows__it_is_kept_as_unknown_trailing_data_ : _DEC_WS_FF2F2CB4__bytes_follow_the_fields_PE_Works_knows__they_are_kept_as_unknown_trailing_data_) ); }
		else { SetCheck( MX_C_SIZES, MX_R_PASS, 0, _DEC_WS_3CD46AC8_The_directory_size_matches_Size__ + Dec( m_ui32Declared ) + _DEC_WS_62DDB9E9__bytes__ ); }
		size_t sTrunc = 0, sBadPtr = 0, sReserved = 0;
		for ( auto & aField : m_vFields ) {
			if ( aField.ui32Available && aField.ui32Available < aField.ui32Size ) { ++sTrunc; }
			if ( (aField.ui32Type == MX_T_VA || aField.ui32Type == MX_T_RVA) && aField.ui32Available == aField.ui32Size && aField.ui64Value && !aField.tTarget.bValid ) { ++sBadPtr; }
			if ( aField.ui32Type == MX_T_RESERVED && aField.ui32Available == aField.ui32Size && aField.ui64Value ) { ++sReserved; }
		}
		SetCheck( MX_C_TRUNCATED, sTrunc ? MX_R_FAIL : MX_R_PASS, sTrunc, sTrunc ? (Dec( sTrunc ) + (sTrunc == 1 ? _DEC_WS_943637FF__field_is_cut_off_by_the_end_of_the_structure_ : _DEC_WS_4114B474__fields_are_cut_off_by_the_end_of_the_structure_)) : _DEC_WS_E7E244E9_The_structure_ends_on_a_field_boundary_ );
		SetCheck( MX_C_POINTERS, sBadPtr ? MX_R_FAIL : MX_R_PASS, sBadPtr, sBadPtr ? (Dec( sBadPtr ) + (sBadPtr == 1 ? _DEC_WS_045D6BA9__pointer_does_not_point_into_the_image_ : _DEC_WS_03BA5F51__pointers_do_not_point_into_the_image_)) : _DEC_WS_317C5A30_Every_nonzero_pointer_points_into_the_image_ );
		SetCheck( MX_C_RESERVED, sReserved ? MX_R_WARNING : MX_R_PASS, sReserved, sReserved ? (Dec( sReserved ) + (sReserved == 1 ? _DEC_WS_7D4E22BC__reserved_field_is_nonzero_ : _DEC_WS_DF78DF3F__reserved_fields_are_nonzero_)) : _DEC_WS_A3D88E5D_Every_present_reserved_field_is_zero_ );
		size_t sOverflow = 0, sInconsistent = 0, sUnsorted = 0, sOutside = 0;
		std::wstring wsIncon;
		const uint32_t ui32Flags[MX_TB_TOTAL] = { MX_GF_CF_FUNCTION_TABLE_PRESENT, 0, MX_GF_CF_LONGJUMP_TABLE_PRESENT, MX_GF_EH_CONTINUATION_TABLE_PRESENT, 0 };
		for ( uint32_t I = 0; I < MX_TB_TOTAL; ++I ) {
			const MX_TABLE & tTable = m_tTables[I];
			if ( tTable.bOverflow ) { ++sOverflow; }
			const bool bHalf = (tTable.ui64Va != 0) != (tTable.ui64Count != 0);
			const bool bFlagMismatch = ui32Flags[I] && ((m_ui32GuardFlags & ui32Flags[I]) != 0) != tTable.bPresent;
			if ( bHalf || bFlagMismatch || (tTable.bPresent && tTable.bTruncated) ) {
				++sInconsistent;
				if ( wsIncon.empty() ) { wsIncon = TableName( I ) + (bHalf ? _DEC_WS_22987963___the_pointer_and_count_disagree_ : (bFlagMismatch ? _DEC_WS_245B30FC___GuardFlags_disagrees_with_the_table_ : _DEC_WS_972D78FA___the_table_could_not_be_read_completely_)); }
			}
			sUnsorted += tTable.sUnsorted + tTable.sDuplicates;
			if ( I != MX_TB_IAT ) { sOutside += tTable.sOutside; }
		}
		SetCheck( MX_C_TABLE_SIZES, sOverflow ? MX_R_FAIL : MX_R_PASS, sOverflow, sOverflow ? _DEC_WS_550C80CF_A_table_count_times_its_entry_size_overflows_64_bits_ : _DEC_WS_A7DAEC9F_Every_table_size_can_be_computed_without_overflow_ );
		SetCheck( MX_C_TABLE_CONSISTENCY, sInconsistent ? MX_R_WARNING : MX_R_PASS, sInconsistent, sInconsistent ? wsIncon : _DEC_WS_D092DE44_Table_pointers__counts__and_presence_flags_agree_ );
		const uint32_t ui32Known = 0xF0000000 | 0x0001FF00 | 0x000E0000 | 0x00100000 | 0x00400000 | 0x00800000 | 0x01000000 | 0x02000000;
		const uint32_t ui32Unknown = m_ui32GuardFlags & ~ui32Known;
		size_t sBadMeta = 0;
		for ( auto & aEntry : m_tTables[MX_TB_GFIDS].vEntries ) {
			if ( aEntry.vMetadata.size() && (aEntry.vMetadata[0] & 0xF0) ) { ++sBadMeta; }
		}
		SetCheck( MX_C_GUARD_FLAGS, (ui32Unknown || sBadMeta) ? MX_R_WARNING : MX_R_PASS, (ui32Unknown ? 1 : 0) + sBadMeta, ui32Unknown ? (_DEC_WS_6B7A8FCF_Unknown_GuardFlags_bits_are_set__ + Hex( ui32Unknown, 8 ) + _DEC_WS_0ED4E242__) :
			(sBadMeta ? (Dec( sBadMeta ) + (sBadMeta == 1 ? _DEC_WS_332480ED__GFIDS_entry_uses_unknown_metadata_flags_ : _DEC_WS_DE1CE5A4__GFIDS_entries_use_unknown_metadata_flags_)) : _DEC_WS_C5C0CBBA_Every_GuardFlags_bit_and_metadata_flag_is_recognized_) );
		SetCheck( MX_C_SORTED, sUnsorted ? MX_R_FAIL : MX_R_PASS, sUnsorted, sUnsorted ? (Dec( sUnsorted ) + (sUnsorted == 1 ? _DEC_WS_98A0137E__table_entry_is_out_of_order_or_duplicated_ : _DEC_WS_8D7B5253__table_entries_are_out_of_order_or_duplicated_)) : _DEC_WS_98872DF1_Every_table_is_sorted_with_unique_entries_ );
		SetCheck( MX_C_CFG_TARGETS, sOutside ? MX_R_FAIL : MX_R_PASS, sOutside, sOutside ? (Dec( sOutside ) + (sOutside == 1 ? _DEC_WS_8FAB1FCC__target_is_outside_the_image_or_not_in_an_executable_section_ : _DEC_WS_40E2DD3E__targets_are_outside_the_image_or_not_in_executable_sections_)) : _DEC_WS_29338757_Every_CFG__long_jump__EH_continuation__and_SafeSEH_target_is_in_executable_code_ );
		const size_t sUnrec = m_tTables[MX_TB_IAT].sUnrecognized;
		SetCheck( MX_C_IAT_ENTRIES, sUnrec ? MX_R_WARNING : (m_tTables[MX_TB_IAT].bPresent ? MX_R_PASS : MX_R_NOT_APPLICABLE), sUnrec, sUnrec ? (Dec( sUnrec ) + (sUnrec == 1 ? _DEC_WS_AEFDDD79__address_taken_IAT_entry_matches_no_import_ : _DEC_WS_D2254D57__address_taken_IAT_entries_match_no_import_)) : _DEC_WS_B594E44C_Every_address_taken_IAT_entry_matches_an_import_ );
		const MX_TABLE & tSeh = m_tTables[MX_TB_SAFESEH];
		if ( !IsX86() ) { SetCheck( MX_C_SAFESEH, (tSeh.ui64Va || tSeh.ui64Count) ? MX_R_FAIL : MX_R_NOT_APPLICABLE, (tSeh.ui64Va || tSeh.ui64Count) ? 1 : 0, (tSeh.ui64Va || tSeh.ui64Count) ? _DEC_WS_CC20583D_SafeSEH_fields_are_nonzero_on_a_non_x86_image_ : _DEC_WS_28EFF67F_SafeSEH_does_not_apply_to_this_architecture_ ); }
		else if ( tSeh.bPresent && (m_ppoPe->DllCharacteristics() & 0x0400) ) { SetCheck( MX_C_SAFESEH, MX_R_WARNING, 1, _DEC_WS_839458A1_NO_SEH_is_set__but_a_SafeSEH_table_is_present_ ); }
		else { SetCheck( MX_C_SAFESEH, MX_R_PASS, 0, tSeh.bPresent ? (Dec( tSeh.ui64Count ) + _DEC_WS_D3CEC3D2__SafeSEH_handlers_are_declared_) : _DEC_WS_C40FFEE8_No_SafeSEH_table_is_declared_ ); }
		size_t sBadSlots = 0;
		std::wstring wsSlot;
		for ( auto & aField : m_vFields ) {
			if ( !aField.bSlot || !aField.tTarget.bValid || aField.tTarget.sSection >= m_vSections.size() ) { continue; }
			const uint32_t ui32C = m_vSections[aField.tTarget.sSection].Characteristics;
			if ( ui32C & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE) ) {
				++sBadSlots;
				if ( wsSlot.empty() ) { wsSlot = aField.wsName + _DEC_WS_76DF4E9B__points_into_an_executable_section_; }
			}
		}
		SetCheck( MX_C_SLOT_SECTIONS, sBadSlots ? MX_R_WARNING : MX_R_PASS, sBadSlots, sBadSlots ? wsSlot : _DEC_WS_643A399A_Every_guard_function_pointer_slot_is_in_a_data_section_ );
		const bool bGuardCf = (m_ppoPe->DllCharacteristics() & 0x4000) != 0, bInstr = (m_ui32GuardFlags & MX_GF_CF_INSTRUMENTED) != 0;
		if ( bGuardCf && !bInstr ) { SetCheck( MX_C_HEADER, MX_R_FAIL, 1, _DEC_WS_0C66802A_GUARD_CF_is_set_in_DllCharacteristics__but_GuardFlags_does_not_declare_CF_INSTRUMENTED_ ); }
		else if ( bInstr && !bGuardCf ) { SetCheck( MX_C_HEADER, MX_R_WARNING, 1, _DEC_WS_45949214_CF_INSTRUMENTED_is_declared__but_GUARD_CF_is_clear_in_DllCharacteristics__so_Windows_does_not_enable_CFG_for_the_image_ ); }
		else { SetCheck( MX_C_HEADER, MX_R_PASS, 0, _DEC_WS_70B3E52A_GuardFlags_and_DllCharacteristics_agree_ ); }
	}

	/**
	 * Gets the value of a present field.
	 *
	 * \param _wsName The name.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the field is present.
	 **/
	bool CPeLoadConfig::Value( const std::wstring &_wsName, uint64_t &_ui64Value ) const {
		const size_t sIdx = FindField( _wsName );
		if ( sIdx == SIZE_MAX || m_vFields[sIdx].ui32Available != m_vFields[sIdx].ui32Size ) {
			_ui64Value = 0;
			return false;
		}
		_ui64Value = m_vFields[sIdx].ui64Value;
		return true;
	}

	/**
	 * Sets the result of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _ui32Result The result (MX_RESULT).
	 * \param _sCount The number of problems.
	 * \param _wsDetails The description.
	 **/
	void CPeLoadConfig::SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails ) {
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
	std::wstring CPeLoadConfig::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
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
	 * \param _ui64Value The value.
	 * \return Returns the text.
	 **/
	std::wstring CPeLoadConfig::Dec( uint64_t _ui64Value ) {
		std::wstring wsRet;
		do {
			wsRet.push_back( wchar_t( L'0' + (_ui64Value % 10) ) );
			_ui64Value /= 10;
		} while ( _ui64Value );
		std::reverse( wsRet.begin(), wsRet.end() );
		return wsRet;
	}

}	// namespace mx
