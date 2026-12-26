#include "MXPeValidation.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeResources.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <set>

namespace mx {

	namespace {

		typedef CPeValidation											V;

		void															Fill( V::MX_RESULT &_rRes, const std::wstring &_wsField, bool _bOffset, uint64_t _ui64Offset, uint64_t _ui64Length, const std::wstring &_wsObserved,
			const std::wstring &_wsExpected, const std::wstring &_wsExplanation, const std::wstring &_wsAction ) {
			_rRes.wsField = _wsField;
			_rRes.bOffset = _bOffset;
			_rRes.ui64Offset = _ui64Offset;
			_rRes.ui64Length = _ui64Length;
			_rRes.wsObserved = _wsObserved;
			_rRes.wsExpected = _wsExpected;
			_rRes.wsExplanation = _wsExplanation;
			_rRes.wsAction = _wsAction;
		}

		std::wstring													H8( uint64_t _ui64Value ) { return V::Hex( _ui64Value, 8 ); }

		std::wstring													Arrow() { return std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' ); }

		std::wstring													Narrow( const std::string &_sText ) {
			std::wstring wsRet;
			for ( char cC : _sText ) {
				const uint8_t ui8C = uint8_t( cC );
				wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
			}
			return wsRet;
		}

		bool															Printable( const std::string &_sText ) {
			for ( char cC : _sText ) {
				if ( uint8_t( cC ) < 0x20 || uint8_t( cC ) >= 0x7F ) { return false; }
			}
			return true;
		}

		std::wstring													Lower( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

	}	// namespace

	// == Functions.
	/**
	 * Checks the import, delay-load import, and bound import directories.
	 **/
	void CPeValidation::CheckImports() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vDirs = poPe.DataDirectory();
		const auto & vModules = poPe.ImportModules();
		const auto & vFuncs = poPe.ImportFunctions();
		const bool bIs64 = poPe.Is64() != FALSE;
		const uint32_t ui32Thunk = bIs64 ? 8 : 4;
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_1D52BB8D_Import_directory_bounds }, { 2, _DEC_WS_AA147DBD_Import_descriptor_validity }, { 3, _DEC_WS_AE6182F2_Descriptor_table_termination }, { 4, _DEC_WS_B4B004FE_DLL_name_strings },
			{ 5, _DEC_WS_546E9B28_Import_Lookup_Table_validity }, { 6, _DEC_WS_1831869C_Import_Address_Table_validity }, { 7, _DEC_WS_CA29AAB2_Thunk_table_termination }, { 8, _DEC_WS_753514AE_Hint_name_entries },
			{ 9, _DEC_WS_EA9BD7B9_Ordinal_encoding }, { 10, _DEC_WS_E66D694C_Thunk_size_consistency }, { 11, _DEC_WS_2D90ED58_Delay_load_import_structures }, { 12, _DEC_WS_7506826C_Bound_import_structures },
			{ 13, _DEC_WS_B8248751_Referenced_string_validity }, { 14, _DEC_WS_1E22C5CB_Table_locations }, { 15, _DEC_WS_8D71D9B3_Duplicate_imported_modules },
		};
		const bool bNormal = vDirs.size() > 1 && vDirs[1].VirtualAddress && vDirs[1].Size;
		const bool bDelay = vDirs.size() > 13 && vDirs[13].VirtualAddress && vDirs[13].Size;
		uint32_t ui32Prereq = 0;
		std::wstring wsWhy;
		if ( !bNormal && !bDelay ) {
			for ( const auto & aRule : vRules ) {
				if ( !Begin( MX_C_IMPORTS, aRule.first, aRule.first >= 14 ? MX_P_STRICT : MX_P_STRUCTURAL, aRule.second ) ) { continue; }
				NotApplicable( _DEC_WS_BCD3205C_The_image_imports_nothing, MX_PG_IMPORTS );
			}
			return;
		}
		if ( bNormal && DirBlocked( 1, ui32Prereq, wsWhy ) ) {
			BlockAll( MX_C_IMPORTS, vRules, ui32Prereq, wsWhy, MX_PG_IMPORTS );
			return;
		}
		if ( bNormal ) {
			for ( size_t I = 0; I < poPe.Sections().size(); ++I ) {
				const auto & aS = poPe.Sections()[I];
				if ( m_vSectionTruncated.size() > I && m_vSectionTruncated[I] && vDirs[1].VirtualAddress >= aS.VirtualAddress && vDirs[1].VirtualAddress < uint64_t( aS.VirtualAddress ) + aS.SizeOfRawData + 0x100000 ) {
					uint64_t ui64Off = 0;
					if ( !RangeInFile( vDirs[1].VirtualAddress, vDirs[1].Size ) || !poPe.RvaToFileOffset( vDirs[1].VirtualAddress, ui64Off ) ) {
						BlockAll( MX_C_IMPORTS, vRules, Key( MX_C_SECTIONS, 4 ), SectionName( I ) + _DEC_WS_34D44C47___the_import_directory_lies_in_missing_bytes, MX_PG_IMPORTS );
						return;
					}
				}
			}
		}
		auto fDescOffset = [&]( const CPeObject::MX_IMPORT_MODULE &_imMod, uint64_t &_ui64Off ) { return poPe.RvaToFileOffset( _imMod.ui64DescRva, _ui64Off ); };
		auto fModField = [&]( const CPeObject::MX_IMPORT_MODULE &_imMod ) {
			return (_imMod.bDelay ? _DEC_WS_BE7C7459_Delay_load_descriptor_ : _DEC_WS_8885514A_Import_descriptor_) + std::to_wstring( _imMod.ui32Index ) + _DEC_WS_E1E89EA7___ + Narrow( _imMod.sName ) + _DEC_WS_90B077E1__;
		};
		auto fModResult = [&]( uint8_t _ui8Status, const std::wstring &_wsFinding, const CPeObject::MX_IMPORT_MODULE &_imMod, uint32_t _ui32FieldOff, uint32_t _ui32Len ) -> MX_RESULT & {
			MX_RESULT & rRes = Add( _ui8Status, _wsFinding, MX_PG_IMPORTS );
			uint64_t ui64Off = 0;
			rRes.wsField = fModField( _imMod );
			if ( fDescOffset( _imMod, ui64Off ) ) {
				rRes.bOffset = true;
				rRes.ui64Offset = ui64Off + _ui32FieldOff;
				rRes.ui64Length = _ui32Len;
			}
			return rRes;
		};

		if ( Begin( MX_C_IMPORTS, 1, MX_P_STRUCTURAL, vRules[0].second ) ) {
			if ( bNormal ) {
				if ( !RangeInFile( vDirs[1].VirtualAddress, std::min<uint32_t>( vDirs[1].Size, 20 ) ) ) {
					Fill( Add( MX_S_ERROR, _DEC_WS_DC14B1D1_The_import_directory_is_not_backed_by_file_data, MX_PG_IMPORTS ), _DEC_WS_8EC1AECD_IMAGE_DATA_DIRECTORY_1___Import_, true, DirField( 1 ), 8,
						_DEC_WS_FA7D14BB_RVA_ + H8( vDirs[1].VirtualAddress ), _DEC_WS_775A1D00_Inside_a_section_s_raw_data, _DEC_WS_4FED973F_The_import_descriptors_cannot_be_read__so_no_imported_DLL_is_loaded_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
				}
				else if ( vDirs[1].Size % 20 && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					Fill( Add( MX_S_INFO, _DEC_WS_A35BE51C_The_import_directory_size_is_not_a_multiple_of_20, MX_PG_IMPORTS ), _DEC_WS_8EC1AECD_IMAGE_DATA_DIRECTORY_1___Import_, true, DirField( 1 ), 8, H8( vDirs[1].Size ),
						_DEC_WS_3B24F57F_A_multiple_of_sizeof__IMAGE_IMPORT_DESCRIPTOR__, _DEC_WS_8D03FB6D_The_loader_ignores_the_size_and_stops_at_the_null_descriptor_, _DEC_WS_30B99F6C_No_action_is_required_ );
				}
			}
			if ( bDelay && !RangeInFile( vDirs[13].VirtualAddress, std::min<uint32_t>( vDirs[13].Size, 32 ) ) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_E3C70EEE_The_delay_load_import_directory_is_not_backed_by_file_data, MX_PG_IMPORTS ), _DEC_WS_0C345F33_IMAGE_DATA_DIRECTORY_13___Delay_load_import_, true, DirField( 13 ), 8,
					_DEC_WS_FA7D14BB_RVA_ + H8( vDirs[13].VirtualAddress ), _DEC_WS_775A1D00_Inside_a_section_s_raw_data, _DEC_WS_6E5DFF66_The_delay_load_helper_cannot_read_the_descriptors_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
			}
			End( _DEC_WS_E30F65AF_The_import_directories_are_inside_the_image, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 2, MX_P_STRUCTURAL, vRules[1].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.bDelay ) { continue; }
				if ( !aM.ui32NameRva || !RangeInFile( aM.ui32NameRva, 1 ) ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_7160B658_The_DLL_name_of_an_import_descriptor_cannot_be_read, aM, 12, 4 );
					rRes.wsObserved = H8( aM.ui32NameRva );
					rRes.wsExpected = _DEC_WS_B7FA2401_The_RVA_of_a_string_in_the_image;
					rRes.wsExplanation = _DEC_WS_0427E9B4_The_loader_fails_with_STATUS_INVALID_IMAGE_FORMAT_;
					rRes.wsAction = _DEC_WS_AC3C3464_Correct_the_Name_field_;
				}
				if ( !aM.ui32FirstThunk ) {
					fModResult( MX_S_ERROR, _DEC_WS_83F13D0E_An_import_descriptor_has_no_Import_Address_Table, aM, 16, 4 ).wsExplanation = _DEC_WS_7F8E38DB_FirstThunk_is_0__so_the_loader_has_nowhere_to_write_the_imported_addresses_;
				}
				else if ( !RangeInFile( aM.ui32AddressRva, ui32Thunk ) ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_4F9BD579_The_Import_Address_Table_of_a_descriptor_is_not_backed_by_file_data, aM, 16, 4 );
					rRes.wsObserved = H8( aM.ui32AddressRva );
					rRes.wsExplanation = _DEC_WS_BA832183_The_loader_cannot_read_the_thunks_of_this_DLL_;
				}
			}
			End( _DEC_WS_C4B6874E_Every_import_descriptor_refers_to_readable_data, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 3, MX_P_STRUCTURAL, vRules[2].second ) ) {
			const CPeObject::MX_IMPORT_MODULE * pimLast = nullptr;
			for ( const auto & aM : vModules ) {
				if ( !aM.bDelay ) { pimLast = &aM; }
			}
			if ( !pimLast ) { NotApplicable( _DEC_WS_40F36418_The_image_has_no_standard_import_descriptors, MX_PG_IMPORTS ); }
			else {
				uint8_t ui8Null[20] = {};
				const uint64_t ui64Next = pimLast->ui64DescRva + 20;
				if ( !ReadRva( ui64Next, ui8Null, 20 ) ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_44A4D9F8_The_import_descriptor_table_is_not_terminated_inside_the_file, MX_PG_IMPORTS );
					rRes.wsField = _DEC_WS_837F6C41_Import_descriptor_table;
					rRes.wsObserved = _DEC_WS_67228C4F_No_readable_descriptor_at_RVA_ + H8( ui64Next );
					rRes.wsExpected = _DEC_WS_3D1BBC5D_A_descriptor_filled_with_zeros;
					rRes.wsExplanation = _DEC_WS_5D10E17B_The_loader_reads_descriptors_until_it_finds_one_filled_with_zeros_;
				}
				else if ( std::any_of( ui8Null + 12, ui8Null + 20, []( uint8_t _ui8B ) { return _ui8B != 0; } ) ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_5AA686A2_The_import_descriptor_table_ends_with_a_descriptor_that_is_not_null, MX_PG_IMPORTS );
					uint64_t ui64Off = 0;
					if ( poPe.RvaToFileOffset( ui64Next, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 20;
					}
					rRes.wsExplanation = _DEC_WS_D9F63545_The_terminating_descriptor_has_a_nonzero_Name_or_FirstThunk__so_loaders_may_disagree_on_where_the_table_ends_;
				}
				End( _DEC_WS_47962E0E_The_import_descriptor_table_is_terminated_by_a_null_descriptor, MX_PG_IMPORTS );
			}
		}

		if ( Begin( MX_C_IMPORTS, 4, MX_P_STRUCTURAL, vRules[3].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.sName.empty() ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_B47553C2_An_imported_DLL_name_is_empty, aM, aM.bDelay ? 4 : 12, 4 );
					rRes.wsExplanation = _DEC_WS_46017B42_The_loader_cannot_load_a_DLL_without_a_name_;
				}
				else if ( aM.sName.size() > 255 ) {
					MX_RESULT & rRes = fModResult( MX_S_WARNING, _DEC_WS_9333B4EE_An_imported_DLL_name_is_unusually_long, aM, aM.bDelay ? 4 : 12, 4 );
					rRes.wsObserved = Dec( aM.sName.size() ) + _DEC_WS_34B81743__characters;
					rRes.wsExplanation = _DEC_WS_B6622DCF_Names_longer_than_255_characters_usually_mean_that_the_string_is_not_terminated_;
				}
			}
			End( _DEC_WS_D645FB04_Every_imported_DLL_name_is_a_terminated_string, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 5, MX_P_STRUCTURAL, vRules[4].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.bDelay ) { continue; }
				if ( !aM.ui32OriginalFirstThunk && m_poOptions->ui8Profile >= MX_P_RECOMMENDED ) {
					MX_RESULT & rRes = fModResult( MX_S_INFO, _DEC_WS_81280423_An_import_descriptor_has_no_Import_Lookup_Table, aM, 0, 4 );
					rRes.wsExplanation = _DEC_WS_A01CED26_OriginalFirstThunk_is_0__so_the_IAT_doubles_as_the_lookup_table___Old_Borland_linkers_do_this__binding_such_an_image_destroys_the_import_names_;
				}
				else if ( aM.ui32OriginalFirstThunk && !RangeInFile( aM.ui32OriginalFirstThunk, ui32Thunk ) ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_4B55B93B_The_Import_Lookup_Table_is_not_backed_by_file_data, aM, 0, 4 );
					rRes.wsObserved = H8( aM.ui32OriginalFirstThunk );
					rRes.wsExplanation = _DEC_WS_5BA288E6_The_names_or_ordinals_of_the_imported_functions_cannot_be_read_;
				}
				else if ( aM.ui32OriginalFirstThunk && !aM.bLookupTerminated && !aM.bTruncated ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_476B11FE_The_Import_Lookup_Table_is_not_terminated, aM, 0, 4 );
					rRes.wsExplanation = _DEC_WS_7C228D2D_No_zero_thunk_ends_the_table_;
				}
			}
			End( _DEC_WS_6EDF95AC_Every_Import_Lookup_Table_is_valid, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 6, MX_P_STRUCTURAL, vRules[5].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.bDelay || !aM.ui32FirstThunk ) { continue; }
				if ( !aM.bAddressTerminated && !aM.bTruncated ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_9879DB3D_The_Import_Address_Table_is_not_terminated, aM, 16, 4 );
					rRes.wsExplanation = _DEC_WS_F8A023C7_No_zero_thunk_ends_the_IAT_;
				}
				if ( aM.ui32OriginalFirstThunk && aM.ui32OriginalFirstThunk == aM.ui32FirstThunk && m_poOptions->ui8Profile >= MX_P_RECOMMENDED ) {
					MX_RESULT & rRes = fModResult( MX_S_WARNING, _DEC_WS_03E4C36E_The_Import_Lookup_Table_and_the_IAT_are_the_same_table, aM, 0, 20 );
					rRes.wsExplanation = _DEC_WS_F49466FF_The_loader_overwrites_the_IAT_with_addresses__so_the_lookup_data_is_lost_after_loading_;
				}
			}
			End( _DEC_WS_B831115B_Every_Import_Address_Table_is_valid, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 7, MX_P_STRUCTURAL, vRules[6].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.bTruncated ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_412FAA33_A_thunk_table_runs_past_the_readable_data, aM, aM.bDelay ? 16 : 0, 4 );
					rRes.wsObserved = Dec( aM.ui32FunctionCount ) + _DEC_WS_ECAF9A7E__thunks_read;
					rRes.wsExplanation = _DEC_WS_62E05313_The_table_could_not_be_read_to_its_terminator__it_runs_off_the_end_of_its_section_or_the_file_;
					rRes.ui32Prereq = 0;
				}
			}
			End( _DEC_WS_508B1F3A_Every_thunk_table_is_terminated, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 8, MX_P_STRUCTURAL, vRules[7].second ) ) {
			for ( const auto & aF : vFuncs ) {
				if ( aF.bByOrdinal || aF.bBoundOnly || aF.sModule >= vModules.size() ) { continue; }
				if ( aF.sName.empty() || !RangeInFile( aF.ui64HintNameRva, 3 ) || aF.vHintName.empty() || aF.vHintName.back() != 0 ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_DA236DE8_An_imported_function_name_cannot_be_read, MX_PG_IMPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = Narrow( vModules[aF.sModule].sName ) + _DEC_WS_FB10524A__function_ + std::to_wstring( aF.ui32Index );
					if ( poPe.RvaToFileOffset( aF.ui64LookupRva, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = ui32Thunk;
					}
					rRes.wsObserved = _DEC_WS_3BB32BF0_Hint_name_RVA_ + H8( aF.ui64HintNameRva );
					rRes.wsExplanation = _DEC_WS_B4DEFA77_The_IMAGE_IMPORT_BY_NAME_entry_is_missing__unterminated__or_outside_the_file___The_loader_fails_to_resolve_the_import_;
					rRes.bRva = true;
					rRes.ui32Rva = uint32_t( aF.ui64HintNameRva );
				}
			}
			End( _DEC_WS_33C523B7_Every_hint_name_entry_is_readable_and_terminated, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 9, MX_P_RECOMMENDED, vRules[8].second ) ) {
			for ( const auto & aF : vFuncs ) {
				if ( !aF.bByOrdinal || aF.sModule >= vModules.size() || vModules[aF.sModule].bDelay ) { continue; }
				const uint64_t ui64Reserved = bIs64 ? (aF.ui64LookupValue & 0x7FFFFFFFFFFF0000ULL) : (aF.ui64LookupValue & 0x7FFF0000ULL);
				if ( ui64Reserved ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_57DBB24F_An_ordinal_import_has_reserved_bits_set, MX_PG_IMPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = Narrow( vModules[aF.sModule].sName ) + _DEC_WS_7149982C__ordinal_ + std::to_wstring( aF.ui16Ordinal );
					if ( poPe.RvaToFileOffset( aF.ui64LookupRva, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = ui32Thunk;
					}
					rRes.wsObserved = Hex( aF.ui64LookupValue, bIs64 ? 16 : 8 );
					rRes.wsExpected = _DEC_WS_D9E5447E_Bits_16_through_ + (bIs64 ? std::wstring( _DEC_WS_0012D20A_62 ) : std::wstring( _DEC_WS_936B4763_30 )) + _DEC_WS_95FDA28E__clear;
					rRes.wsExplanation = _DEC_WS_61A27728_Only_the_low_16_bits_hold_the_ordinal__Windows_ignores_the_rest__but_other_tools_may_not_;
				}
			}
			End( _DEC_WS_BFBFAD40_Ordinal_imports_are_encoded_canonically, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 10, MX_P_STRUCTURAL, vRules[9].second ) ) {
			for ( const auto & aF : vFuncs ) {
				if ( aF.bByOrdinal || aF.bBoundOnly || aF.sModule >= vModules.size() || vModules[aF.sModule].bDelay ) { continue; }
				if ( bIs64 && (aF.ui64LookupValue >> 31) ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_741BA268_A_64_bit_name_thunk_holds_an_address_larger_than_31_bits, MX_PG_IMPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = Narrow( vModules[aF.sModule].sName ) + _DEC_WS_FB10524A__function_ + std::to_wstring( aF.ui32Index );
					if ( poPe.RvaToFileOffset( aF.ui64LookupRva, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 8;
					}
					rRes.wsObserved = Hex( aF.ui64LookupValue, 16 );
					rRes.wsExplanation = _DEC_WS_E6F7106C_PE32__thunks_are_8_bytes__but_a_name_RVA_occupies_only_bits_0_to_30___A_larger_value_suggests_4_byte_thunks_were_written_into_a_PE32__image_;
				}
			}
			End( _DEC_WS_62D3A7BE_Thunk_sizes_match_the_image_format, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 11, MX_P_STRUCTURAL, vRules[10].second ) ) {
			bool bAny = false;
			for ( const auto & aM : vModules ) {
				if ( !aM.bDelay ) { continue; }
				bAny = true;
				if ( !(aM.ui32Attributes & 1) ) {
					MX_RESULT & rRes = fModResult( MX_S_INFO, _DEC_WS_46EE28EB_A_delay_load_descriptor_uses_virtual_addresses_instead_of_RVAs, aM, 0, 4 );
					rRes.wsExplanation = _DEC_WS_4AC13412_Attributes_bit_0_is_clear__the_format_of_Visual_C___6_0___Current_delay_load_helpers_reject_it_in_64_bit_images_;
				}
				if ( !aM.ui32ModuleHandleRva || !aM.ui32AddressRva || !aM.ui32LookupRva ) {
					MX_RESULT & rRes = fModResult( MX_S_ERROR, _DEC_WS_00B8103C_A_delay_load_descriptor_is_missing_a_required_table, aM, 8, 12 );
					rRes.wsObserved = _DEC_WS_D94F1C89_Handle_ + H8( aM.ui32ModuleHandleRva ) + _DEC_WS_72900332___IAT_ + H8( aM.ui32AddressRva ) + _DEC_WS_79CC440F___INT_ + H8( aM.ui32LookupRva );
					rRes.wsExplanation = _DEC_WS_6D1524D0_The_module_handle__the_IAT__and_the_name_table_are_all_required_by_the_delay_load_helper_;
				}
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_293406FF_The_image_has_no_delay_load_imports, MX_PG_IMPORTS ); }
			else { End( _DEC_WS_77CE16C9_Every_delay_load_descriptor_is_valid, MX_PG_IMPORTS ); }
		}

		if ( Begin( MX_C_IMPORTS, 12, MX_P_RECOMMENDED, vRules[11].second ) ) {
			const bool bBound = vDirs.size() > 11 && vDirs[11].VirtualAddress && vDirs[11].Size;
			size_t sBoundDesc = 0;
			for ( const auto & aM : vModules ) { sBoundDesc += (!aM.bDelay && aM.ui32TimeDateStamp == 0xFFFFFFFF) ? 1 : 0; }
			if ( !bBound && !sBoundDesc ) { NotApplicable( _DEC_WS_04CE56EF_The_image_is_not_bound, MX_PG_IMPORTS ); }
			else {
				if ( sBoundDesc && !bBound ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_45674630_Descriptors_are_marked_as_bound__but_there_is_no_bound_import_directory, MX_PG_IMPORTS );
					rRes.wsObserved = Dec( sBoundDesc ) + _DEC_WS_9EF4C2DA__descriptors_with_TimeDateStamp_0xFFFFFFFF;
					rRes.wsExplanation = _DEC_WS_5F0CE5D7_New_style_binding_records_the_bound_DLLs_in_the_bound_import_directory__without_it_the_loader_cannot_check_whether_the_binding_is_current_;
				}
				else if ( bBound && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_E59A5D26_The_image_is_bound_to_specific_DLL_versions, MX_PG_IMPORTS );
					rRes.wsObserved = Dec( poPe.BoundImports().size() ) + _DEC_WS_20808944__bound_entries;
					rRes.wsExplanation = _DEC_WS_6E2111C1_Binding_is_a_load_time_optimization_from_older_Windows_versions__ASLR_makes_the_bound_addresses_stale__and_the_loader_then_resolves_imports_normally_;
				}
				End( _DEC_WS_F88702CA_The_bound_import_information_is_consistent, MX_PG_IMPORTS );
			}
		}

		if ( Begin( MX_C_IMPORTS, 13, MX_P_RECOMMENDED, vRules[12].second ) ) {
			for ( const auto & aM : vModules ) {
				if ( aM.sName.empty() ) { continue; }
				if ( !Printable( aM.sName ) || aM.sName.find( '\\' ) != std::string::npos || aM.sName.find( '/' ) != std::string::npos ) {
					MX_RESULT & rRes = fModResult( MX_S_WARNING, _DEC_WS_B4A8CEBF_An_imported_DLL_name_contains_a_path_or_unprintable_characters, aM, aM.bDelay ? 4 : 12, 4 );
					rRes.wsObserved = Narrow( aM.sName );
					rRes.wsExpected = _DEC_WS_C5717EAB_A_plain_file_name;
					rRes.wsExplanation = _DEC_WS_99F548C1_Paths_in_import_names_bypass_the_normal_search_order__unprintable_characters_suggest_a_damaged_string_;
				}
			}
			for ( const auto & aF : vFuncs ) {
				if ( aF.bByOrdinal || aF.sName.empty() || aF.sModule >= vModules.size() ) { continue; }
				if ( !Printable( aF.sName ) ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_45F1E2E0_An_imported_function_name_contains_unprintable_characters, MX_PG_IMPORTS );
					rRes.wsField = Narrow( vModules[aF.sModule].sName ) + _DEC_WS_FB10524A__function_ + std::to_wstring( aF.ui32Index );
					rRes.wsObserved = Narrow( aF.sName );
					rRes.wsExplanation = _DEC_WS_3D462971_Exported_names_are_almost_always_printable_ASCII__such_a_name_will_not_match_any_export_;
				}
			}
			End( _DEC_WS_28378114_Every_referenced_string_is_printable, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 14, MX_P_STRICT, vRules[13].second ) ) {
			for ( const auto & aM : vModules ) {
				const uint32_t ui32Tables[2] = { aM.ui32LookupRva, aM.ui32AddressRva };
				for ( uint32_t ui32T : ui32Tables ) {
					if ( ui32T && (ui32T % ui32Thunk) ) {
						MX_RESULT & rRes = fModResult( MX_S_WARNING, _DEC_WS_0E4E1002_A_thunk_table_is_misaligned, aM, aM.bDelay ? 12 : 0, 4 );
						rRes.wsObserved = H8( ui32T );
						rRes.wsExpected = _DEC_WS_073752A8_A_multiple_of_ + std::to_wstring( ui32Thunk );
						rRes.wsExplanation = _DEC_WS_BF0567AF_Misaligned_tables_work_on_x86_and_x64_but_fault_on_some_processors_;
					}
				}
				if ( aM.ui32AddressRva ) {
					const size_t sSect = SectionOfRva( aM.ui32AddressRva );
					if ( sSect != SIZE_MAX && (poPe.Sections()[sSect].Characteristics & 0x20000000) && !(poPe.Sections()[sSect].Characteristics & 0x80000000) && !aM.bDelay ) {
						MX_RESULT & rRes = fModResult( MX_S_INFO, _DEC_WS_D7FF3182_An_IAT_is_in_an_executable_section, aM, 16, 4 );
						rRes.wsObserved = SectionName( sSect );
						rRes.wsExplanation = _DEC_WS_4F29DE01_Linkers_place_the_IAT_in_a_read_only_data_section__it_is_made_writable_while_imports_are_resolved_;
					}
				}
			}
			End( _DEC_WS_AECF83C3_Import_tables_are_aligned_and_in_data_sections, MX_PG_IMPORTS );
		}

		if ( Begin( MX_C_IMPORTS, 15, MX_P_STRICT, vRules[14].second ) ) {
			std::set<std::wstring> sSeen;
			for ( const auto & aM : vModules ) {
				const std::wstring wsKey = Lower( Narrow( aM.sName ) ) + (aM.bDelay ? std::wstring( 1, L'*' ) : std::wstring());
				if ( !sSeen.insert( wsKey ).second ) {
					MX_RESULT & rRes = fModResult( MX_S_INFO, _DEC_WS_B1BE6328_A_DLL_is_imported_by_more_than_one_descriptor, aM, aM.bDelay ? 4 : 12, 4 );
					rRes.wsObserved = Narrow( aM.sName );
					rRes.wsExplanation = _DEC_WS_9E60D3B9_This_is_legal__static_libraries_can_add_descriptors__but_unusual_;
				}
			}
			End( _DEC_WS_E6231E47_Each_DLL_is_imported_once, MX_PG_IMPORTS );
		}
	}

	/**
	 * Checks the export directory.
	 **/
	void CPeValidation::CheckExports() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vDirs = poPe.DataDirectory();
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_FFC9E4B9_Export_directory_bounds }, { 2, _DEC_WS_FDBEF956_Export_Address_Table_validity }, { 3, _DEC_WS_EF6F19EF_Export_Name_Pointer_Table_validity }, { 4, _DEC_WS_641711AA_Export_Ordinal_Table_validity },
			{ 5, _DEC_WS_9CBC29BF_Function_and_name_counts }, { 6, _DEC_WS_DBED2C2D_Ordinal_indices }, { 7, _DEC_WS_BFB3A087_Export_name_strings }, { 8, _DEC_WS_674CB1F4_Forwarder_strings },
			{ 9, _DEC_WS_95369770_Exported_addresses }, { 10, _DEC_WS_2592B81B_Export_table_ordering }, { 11, _DEC_WS_047D4206_Duplicate_export_names }, { 12, _DEC_WS_F16D0E5B_Forwarder_resolution }, { 13, _DEC_WS_EF7F2DBA_Export_module_name },
		};
		const MX_IMAGE_EXPORT_DIRECTORY * piedDir = poPe.ExportDescriptor();
		if ( !(vDirs.size() > 0 && vDirs[0].VirtualAddress && vDirs[0].Size) ) {
			for ( const auto & aRule : vRules ) {
				if ( !Begin( MX_C_EXPORTS, aRule.first, aRule.first == 13 ? MX_P_STRICT : MX_P_STRUCTURAL, aRule.second ) ) { continue; }
				NotApplicable( _DEC_WS_1B37DBB9_The_image_exports_nothing, MX_PG_EXPORTS );
			}
			return;
		}
		uint32_t ui32Prereq = 0;
		std::wstring wsWhy;
		if ( DirBlocked( 0, ui32Prereq, wsWhy ) ) {
			BlockAll( MX_C_EXPORTS, vRules, ui32Prereq, wsWhy, MX_PG_EXPORTS );
			return;
		}
		if ( !piedDir || !RangeInFile( vDirs[0].VirtualAddress, 40 ) ) {
			if ( Begin( MX_C_EXPORTS, 1, MX_P_STRUCTURAL, vRules[0].second ) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_155C259C_The_export_directory_is_not_backed_by_file_data, MX_PG_EXPORTS ), _DEC_WS_DBF48851_IMAGE_DATA_DIRECTORY_0___Export_, true, DirField( 0 ), 8,
					_DEC_WS_FA7D14BB_RVA_ + H8( vDirs[0].VirtualAddress ), _DEC_WS_D3827CCF_40_readable_bytes, _DEC_WS_FCCD3D56_The_export_directory_cannot_be_read__so_no_export_can_be_resolved_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
				End( std::wstring(), MX_PG_EXPORTS );
			}
			std::vector<std::pair<uint16_t, std::wstring>> vRest( vRules.begin() + 1, vRules.end() );
			BlockAll( MX_C_EXPORTS, vRest, Key( MX_C_EXPORTS, 1 ), _DEC_WS_73A4825A_the_export_directory_cannot_be_read, MX_PG_EXPORTS );
			return;
		}
		const uint64_t ui64Dir = poPe.ExportDescriptorOffset();
		const auto & vEntries = poPe.ExportEntries();
		const auto & vNames = poPe.ExportNames();
		const std::wstring wsDir = _DEC_WS_093D449C_IMAGE_EXPORT_DIRECTORY;

		if ( Begin( MX_C_EXPORTS, 1, MX_P_STRUCTURAL, vRules[0].second ) ) {
			if ( vDirs[0].Size < 40 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_210D8B97_The_export_directory_size_is_smaller_than_the_directory_structure, MX_PG_EXPORTS ), _DEC_WS_DBF48851_IMAGE_DATA_DIRECTORY_0___Export_, true, DirField( 0 ), 8,
					H8( vDirs[0].Size ), _DEC_WS_89B3A545_____40, _DEC_WS_2C597C07_Forwarders_are_recognized_by_pointing_inside_the_directory_range__so_an_undersized_range_changes_how_exports_are_interpreted_, _DEC_WS_863812A1_Correct_the_directory_size_ );
			}
			End( _DEC_WS_11904BAE_The_export_directory_is_readable, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 2, MX_P_STRUCTURAL, vRules[1].second ) ) {
			if ( piedDir->NumberOfFunctions && !RangeInFile( piedDir->AddressOfFunctions, uint64_t( std::min<uint32_t>( piedDir->NumberOfFunctions, 0x100000 ) ) * 4 ) ) {
				MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_7B2CD181_The_Export_Address_Table_is_not_backed_by_file_data, MX_PG_EXPORTS );
				Fill( rRes, wsDir + Arrow() + _DEC_WS_930A5325_AddressOfFunctions, true, ui64Dir + 28, 4, H8( piedDir->AddressOfFunctions ) + _DEC_WS_43865999___ + Dec( piedDir->NumberOfFunctions ) + _DEC_WS_2CC0D184__entries,
					_DEC_WS_51ECA459_NumberOfFunctions____4_readable_bytes, _DEC_WS_CB867205_Exports_past_the_readable_part_of_the_table_cannot_be_resolved_, _DEC_WS_964B6338_Correct_AddressOfFunctions_or_NumberOfFunctions_ );
				rRes.bRva = true;
				rRes.ui32Rva = piedDir->AddressOfFunctions;
			}
			End( _DEC_WS_52E41B83_The_Export_Address_Table_is_readable, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 3, MX_P_STRUCTURAL, vRules[2].second ) ) {
			if ( piedDir->NumberOfNames && !RangeInFile( piedDir->AddressOfNames, uint64_t( std::min<uint32_t>( piedDir->NumberOfNames, 0x100000 ) ) * 4 ) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_F09A048B_The_Export_Name_Pointer_Table_is_not_backed_by_file_data, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_0B5CBD14_AddressOfNames, true, ui64Dir + 32, 4,
					H8( piedDir->AddressOfNames ), _DEC_WS_BFF441DA_NumberOfNames____4_readable_bytes, _DEC_WS_1D598AE9_Names_past_the_readable_part_of_the_table_cannot_be_found_by_GetProcAddress___, _DEC_WS_EF3F7104_Correct_AddressOfNames_or_NumberOfNames_ );
			}
			End( _DEC_WS_31132574_The_Export_Name_Pointer_Table_is_readable, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 4, MX_P_STRUCTURAL, vRules[3].second ) ) {
			if ( piedDir->NumberOfNames && !RangeInFile( piedDir->AddressOfNameOrdinals, uint64_t( std::min<uint32_t>( piedDir->NumberOfNames, 0x100000 ) ) * 2 ) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_C581E9F6_The_Export_Ordinal_Table_is_not_backed_by_file_data, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_BE313889_AddressOfNameOrdinals, true, ui64Dir + 36, 4,
					H8( piedDir->AddressOfNameOrdinals ), _DEC_WS_EC65283E_NumberOfNames____2_readable_bytes, _DEC_WS_3C5C030F_Named_exports_cannot_be_mapped_to_their_addresses_, _DEC_WS_38909883_Correct_AddressOfNameOrdinals_ );
			}
			End( _DEC_WS_D797F306_The_Export_Ordinal_Table_is_readable, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 5, MX_P_RECOMMENDED, vRules[4].second ) ) {
			if ( piedDir->NumberOfNames > piedDir->NumberOfFunctions ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_35AA51E9_There_are_more_export_names_than_functions, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_DB1B0887_NumberOfNames, true, ui64Dir + 24, 4,
					Dec( piedDir->NumberOfNames ) + _DEC_WS_BDC77FDA__names__ + Dec( piedDir->NumberOfFunctions ) + _DEC_WS_09725204__functions, _DEC_WS_5AD2288A_NumberOfNames_____NumberOfFunctions__unless_aliases_are_intended,
					_DEC_WS_11F1293E_Several_names_can_refer_to_the_same_function__but_more_names_than_functions_usually_indicates_damage_, _DEC_WS_BC2D12DC_Check_the_counts_ );
			}
			if ( piedDir->NumberOfFunctions > 0xFFFF ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_4ECA20B4_NumberOfFunctions_exceeds_the_ordinal_range, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_C6812A82_NumberOfFunctions, true, ui64Dir + 20, 4,
					Dec( piedDir->NumberOfFunctions ), _DEC_WS_2AAF966C_____65_535, _DEC_WS_CFE7A2C9_Ordinals_are_16_bit__so_entries_past_65_535_cannot_be_addressed_, _DEC_WS_51219BF0_Check_the_count_ );
			}
			if ( uint64_t( piedDir->Base ) + piedDir->NumberOfFunctions > 0x10000 && piedDir->NumberOfFunctions ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_50D7D96E_The_ordinal_base_pushes_ordinals_past_65_535, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_6086515F_Base, true, ui64Dir + 16, 4, Dec( piedDir->Base ),
					_DEC_WS_6F5845F7_Base___NumberOfFunctions_____65_536, _DEC_WS_99B4FD3E_Exports_with_ordinals_above_65_535_cannot_be_imported_by_ordinal_, _DEC_WS_13D22B77_Check_Base_ );
			}
			End( _DEC_WS_EA29B632_The_export_counts_are_consistent, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 6, MX_P_STRUCTURAL, vRules[5].second ) ) {
			for ( const auto & aN : vNames ) {
				if ( aN.ui16EatIndex >= piedDir->NumberOfFunctions ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_DC8ADF85_An_export_name_refers_to_an_index_outside_the_Export_Address_Table, MX_PG_EXPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = _DEC_WS_36A4866F_Export_Ordinal_Table_ + Dec( aN.ui32NameIndex ) + _DEC_WS_3B14E8A9____ + Narrow( aN.sName ) + _DEC_WS_90B077E1__;
					if ( poPe.RvaToFileOffset( uint64_t( piedDir->AddressOfNameOrdinals ) + uint64_t( aN.ui32NameIndex ) * 2, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 2;
					}
					rRes.wsObserved = Dec( aN.ui16EatIndex );
					rRes.wsExpected = _DEC_WS_09444BC8___ + Dec( piedDir->NumberOfFunctions );
					rRes.wsExplanation = _DEC_WS_AC2812E5_GetProcAddress___reads_past_the_end_of_the_Export_Address_Table_for_this_name_;
				}
			}
			End( _DEC_WS_8B658EEB_Every_ordinal_index_is_inside_the_Export_Address_Table, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 7, MX_P_STRUCTURAL, vRules[6].second ) ) {
			for ( const auto & aN : vNames ) {
				if ( !aN.bNameRead || aN.sName.empty() || !Printable( aN.sName ) ) {
					MX_RESULT & rRes = Add( aN.bNameRead && !aN.sName.empty() ? MX_S_WARNING : MX_S_ERROR, aN.bNameRead && !aN.sName.empty() ? _DEC_WS_B992ACF0_An_export_name_contains_unprintable_characters :
						_DEC_WS_CE50475D_An_export_name_cannot_be_read, MX_PG_EXPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = _DEC_WS_E7E950BD_Export_Name_Pointer_Table_ + Dec( aN.ui32NameIndex ) + _DEC_WS_C7D8C2C4__;
					if ( poPe.RvaToFileOffset( uint64_t( piedDir->AddressOfNames ) + uint64_t( aN.ui32NameIndex ) * 4, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 4;
					}
					rRes.wsObserved = _DEC_WS_44B83B71_Name_RVA_ + H8( aN.ui32NameRva );
					rRes.bRva = true;
					rRes.ui32Rva = aN.ui32NameRva;
					rRes.wsExplanation = _DEC_WS_93C15910_The_name_pointer_must_refer_to_a_terminated_string_inside_the_image_;
				}
			}
			End( _DEC_WS_B3E974CF_Every_export_name_is_a_readable_string, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 8, MX_P_STRUCTURAL, vRules[7].second ) ) {
			for ( const auto & aE : vEntries ) {
				if ( !aE.bForwarder ) { continue; }
				if ( aE.sForwarder.empty() || aE.sForwarder.find( '.' ) == std::string::npos || !Printable( aE.sForwarder ) ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_81DC1CC9_A_forwarder_string_is_invalid, MX_PG_EXPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = _DEC_WS_BB475BE0_Export_Address_Table_ + Dec( aE.ui32Index ) + _DEC_WS_C7D8C2C4__;
					if ( poPe.RvaToFileOffset( uint64_t( piedDir->AddressOfFunctions ) + uint64_t( aE.ui32Index ) * 4, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 4;
					}
					rRes.wsObserved = Narrow( aE.sForwarder );
					rRes.wsExpected = _DEC_WS_6060D051_DLL_Function_or_DLL__Ordinal;
					rRes.wsExplanation = _DEC_WS_1A02B37A_The_entry_points_inside_the_export_directory__so_it_is_treated_as_a_forwarder__but_the_string_is_not_in_forwarder_form_;
				}
			}
			End( _DEC_WS_497956A6_Every_forwarder_string_is_well_formed, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 9, MX_P_RECOMMENDED, vRules[8].second ) ) {
			for ( const auto & aE : vEntries ) {
				if ( !aE.bRead || aE.bForwarder || !aE.ui32Rva ) { continue; }
				const bool bOutside = aE.ui32Rva >= poPe.SizeOfImage();
				if ( bOutside || (SectionOfRva( aE.ui32Rva ) == SIZE_MAX && aE.ui32Rva >= poPe.SizeOfHeaders()) ) {
					MX_RESULT & rRes = Add( bOutside ? MX_S_ERROR : MX_S_WARNING, bOutside ? _DEC_WS_23CFD2B6_An_exported_address_lies_outside_the_image : _DEC_WS_826BF99B_An_exported_address_is_not_inside_any_section, MX_PG_EXPORTS );
					uint64_t ui64Off = 0;
					rRes.wsField = _DEC_WS_BB475BE0_Export_Address_Table_ + Dec( aE.ui32Index ) + _DEC_WS_C7D8C2C4__;
					if ( poPe.RvaToFileOffset( uint64_t( piedDir->AddressOfFunctions ) + uint64_t( aE.ui32Index ) * 4, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 4;
					}
					rRes.wsObserved = H8( aE.ui32Rva );
					rRes.wsExpected = _DEC_WS_464CCE13_An_RVA_inside_a_section;
					rRes.wsExplanation = _DEC_WS_668C11F5_Code_and_data_can_both_be_exported__but_the_address_must_be_mapped___Callers_that_use_this_export_crash_;
				}
			}
			End( _DEC_WS_D1D8FFED_Every_exported_address_is_mapped, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 10, MX_P_RECOMMENDED, vRules[9].second ) ) {
			for ( size_t I = 1; I < vNames.size(); ++I ) {
				if ( !vNames[I-1].bNameRead || !vNames[I].bNameRead ) { continue; }
				if ( vNames[I].sName < vNames[I-1].sName ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_C7361EAF_Export_names_are_not_sorted, MX_PG_EXPORTS );
					rRes.wsField = _DEC_WS_E7E950BD_Export_Name_Pointer_Table_ + Dec( vNames[I].ui32NameIndex ) + _DEC_WS_C7D8C2C4__;
					uint64_t ui64Off = 0;
					if ( poPe.RvaToFileOffset( uint64_t( piedDir->AddressOfNames ) + uint64_t( vNames[I].ui32NameIndex ) * 4, ui64Off ) ) {
						rRes.bOffset = true;
						rRes.ui64Offset = ui64Off;
						rRes.ui64Length = 4;
					}
					rRes.wsObserved = Narrow( vNames[I-1].sName ) + _DEC_WS_D9E218B6__before_ + Narrow( vNames[I].sName );
					rRes.wsExpected = _DEC_WS_9FBC42D1_Ascending_byte_order;
					rRes.wsExplanation = _DEC_WS_76521ECA_The_loader_finds_names_with_a_binary_search__so_unsorted_names_may_not_be_found_by_GetProcAddress___;
					break;
				}
			}
			End( _DEC_WS_DB5336A2_Export_names_are_sorted, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 11, MX_P_RECOMMENDED, vRules[10].second ) ) {
			std::vector<const CPeObject::MX_EXPORT_NAME *> vSorted;
			for ( const auto & aN : vNames ) {
				if ( aN.bNameRead ) { vSorted.push_back( &aN ); }
			}
			std::sort( vSorted.begin(), vSorted.end(), []( const CPeObject::MX_EXPORT_NAME * _pA, const CPeObject::MX_EXPORT_NAME * _pB ) { return _pA->sName < _pB->sName; } );
			for ( size_t I = 1; I < vSorted.size(); ++I ) {
				if ( vSorted[I]->sName == vSorted[I-1]->sName ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_1FBC7959_An_export_name_appears_more_than_once, MX_PG_EXPORTS );
					rRes.wsField = _DEC_WS_E7E950BD_Export_Name_Pointer_Table_ + Dec( vSorted[I]->ui32NameIndex ) + _DEC_WS_C7D8C2C4__;
					rRes.wsObserved = Narrow( vSorted[I]->sName );
					rRes.wsExplanation = _DEC_WS_E9DE838F_Only_one_of_the_duplicates_can_be_found_by_name__which_one_depends_on_the_search_;
				}
			}
			End( _DEC_WS_E1411AC7_Every_export_name_is_unique, MX_PG_EXPORTS );
		}

		if ( Begin( MX_C_EXPORTS, 12, MX_P_RECOMMENDED, vRules[11].second ) ) {
			size_t sForwarders = 0;
			for ( const auto & aE : vEntries ) { sForwarders += aE.bForwarder ? 1 : 0; }
			if ( !sForwarders ) { NotApplicable( _DEC_WS_8D721825_The_image_has_no_forwarded_exports, MX_PG_EXPORTS ); }
			else {
				MX_RESULT & rRes = Add( MX_S_NOT_EVALUATED, Dec( sForwarders ) + _DEC_WS_9E0783EE__forwarded_exports_were_not_resolved, MX_PG_DEPENDENCIES );
				rRes.wsExplanation = _DEC_WS_C5CC9231_Validation_does_not_open_other_DLLs_to_resolve_this_image_s_own_forwarders___Forwarders_that_this_image_depends_on_are_checked_under_Dependencies_;
				rRes.wsAction = _DEC_WS_E62759BF_Open_the_forwarding_targets_in_PE_Works_to_confirm_the_exports_exist_;
				m_sRule = SIZE_MAX;
			}
		}

		if ( Begin( MX_C_EXPORTS, 13, MX_P_STRICT, vRules[12].second ) ) {
			const std::string & sMod = poPe.ExportModuleName();
			std::wstring wsFile = poPe.GetPath();
			const size_t sSlash = wsFile.find_last_of( std::wstring( { L'\\', L'/' } ) );
			if ( sSlash != std::wstring::npos ) { wsFile = wsFile.substr( sSlash + 1 ); }
			if ( !sMod.empty() && Lower( Narrow( sMod ) ) != Lower( wsFile ) ) {
				Fill( Add( MX_S_INFO, _DEC_WS_93C10600_The_export_module_name_differs_from_the_file_name, MX_PG_EXPORTS ), wsDir + Arrow() + _DEC_WS_FE11D138_Name, true, ui64Dir + 12, 4, Narrow( sMod ), wsFile,
					_DEC_WS_0882C1C4_The_name_recorded_at_link_time_no_longer_matches_the_file__the_file_was_renamed___Forwarders_and_some_tools_use_the_recorded_name_, _DEC_WS_172D9BAD_No_action_is_usually_required_ );
			}
			End( _DEC_WS_BBE26A1A_The_export_module_name_matches_the_file_name, MX_PG_EXPORTS );
		}
	}

	/**
	 * Checks the resolution of dependencies.
	 **/
	void CPeValidation::CheckDependencies() {
		const CPeObject & poPe = (*m_ppoPe);
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_ADB0E03B_Missing_dependencies }, { 2, _DEC_WS_002F3437_Architecture_mismatches }, { 3, _DEC_WS_B7A41A40_Invalid_dependency_images }, { 4, _DEC_WS_086FF2C7_Missing_requested_exports },
			{ 5, _DEC_WS_1B50095B_Unresolved_forwarded_exports }, { 6, _DEC_WS_91A0A8CA_Unresolved_API_set_contracts }, { 7, _DEC_WS_C46DCDC1_Circular_dependencies }, { 8, _DEC_WS_74D51AB7_Resolution_ambiguity },
			{ 9, _DEC_WS_A546AFA4_Search_path_locations }, { 10, _DEC_WS_75098960_Delay_load_dependencies },
		};
		const uint8_t ui8Profiles[10] = { MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_RECOMMENDED, MX_P_STRICT, MX_P_STRICT, MX_P_STRICT, MX_P_RECOMMENDED };
		if ( poPe.ImportModules().empty() ) {
			for ( size_t I = 0; I < vRules.size(); ++I ) {
				if ( !Begin( MX_C_DEPENDENCIES, vRules[I].first, ui8Profiles[I], vRules[I].second ) ) { continue; }
				NotApplicable( _DEC_WS_BCD3205C_The_image_imports_nothing, MX_PG_DEPENDENCIES );
			}
			return;
		}
		CPeDependencies::MX_RESULT rDeps;
		bool bOk = false;
		bool bWanted = false;
		for ( uint8_t ui8P : ui8Profiles ) { bWanted = bWanted || ui8P <= m_poOptions->ui8Profile; }
		if ( bWanted && m_poOptions->fDependencies ) {
			try {
				bOk = m_poOptions->fDependencies( (*m_pabCancel), rDeps ) && !rDeps.bCancelled;
			}
			catch ( ... ) { bOk = false; }
		}
		if ( !bOk ) {
			for ( size_t I = 0; I < vRules.size(); ++I ) {
				if ( !Begin( MX_C_DEPENDENCIES, vRules[I].first, ui8Profiles[I], vRules[I].second ) ) { continue; }
				NotEvaluated( 0, vRules[I].second + _DEC_WS_6FC7FA54___the_dependency_analysis_could_not_be_run, MX_PG_DEPENDENCIES );
			}
			return;
		}
		auto fWho = [&]( size_t _sNode ) -> std::wstring {
			if ( _sNode >= rDeps.vNodes.size() ) { return std::wstring(); }
			std::vector<std::wstring> vBy;
			for ( size_t sEdge : rDeps.vNodes[_sNode].vIn ) {
				if ( sEdge < rDeps.vEdges.size() && rDeps.vEdges[sEdge].sFrom < rDeps.vNodes.size() && vBy.size() < 4 ) { vBy.push_back( Narrow( rDeps.vNodes[rDeps.vEdges[sEdge].sFrom].sName ) ); }
			}
			std::wstring wsRet;
			for ( size_t I = 0; I < vBy.size(); ++I ) { wsRet += (I ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + vBy[I]; }
			return wsRet.size() ? _DEC_WS_8783374B_Required_by_ + wsRet : wsRet;
		};
		auto fDirect = [&]( size_t _sNode, bool &_bDelayOnly ) -> const CPeObject::MX_IMPORT_MODULE * {
			_bDelayOnly = true;
			const CPeObject::MX_IMPORT_MODULE * pimRet = nullptr;
			if ( _sNode >= rDeps.vNodes.size() ) { return nullptr; }
			bool bAnyEdge = false;
			for ( size_t sEdge : rDeps.vNodes[_sNode].vIn ) {
				if ( sEdge >= rDeps.vEdges.size() ) { continue; }
				const auto & aE = rDeps.vEdges[sEdge];
				bAnyEdge = true;
				if ( aE.ui32Relation != CPeDependencies::MX_R_DELAY ) { _bDelayOnly = false; }
				if ( aE.sFrom == 0 && aE.ui32Descriptor < poPe.ImportModules().size() ) { pimRet = &poPe.ImportModules()[aE.ui32Descriptor]; }
			}
			if ( !bAnyEdge ) { _bDelayOnly = false; }
			return pimRet;
		};
		auto fNodeResult = [&]( uint8_t _ui8Status, const std::wstring &_wsFinding, size_t _sNode ) -> MX_RESULT & {
			MX_RESULT & rRes = Add( _ui8Status, _wsFinding, MX_PG_DEPENDENCIES );
			const auto & nNode = rDeps.vNodes[_sNode];
			rRes.wsField = Narrow( nNode.sName );
			rRes.wsObserved = (nNode.wsPath.size() ? nNode.wsPath : std::wstring( _DEC_WS_727DD0BD_Not_located ));
			rRes.wsExpected = fWho( _sNode );
			rRes.ui64Target = _sNode;
			bool bDelay = false;
			const CPeObject::MX_IMPORT_MODULE * pimMod = fDirect( _sNode, bDelay );
			uint64_t ui64Off = 0;
			if ( pimMod && poPe.RvaToFileOffset( pimMod->ui64DescRva, ui64Off ) ) {
				rRes.bOffset = true;
				rRes.ui64Offset = ui64Off;
				rRes.ui64Length = pimMod->bDelay ? 32 : 20;
			}
			return rRes;
		};

		if ( Begin( MX_C_DEPENDENCIES, 1, ui8Profiles[0], vRules[0].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				if ( rDeps.vNodes[I].ui32Status != CPeDependencies::MX_S_MISSING_MODULE ) { continue; }
				bool bDelay = false;
				fDirect( I, bDelay );
				if ( bDelay ) { continue; }
				MX_RESULT & rRes = fNodeResult( MX_S_ERROR, _DEC_WS_D467DE59_Imported_DLL_could_not_be_resolved, I );
				rRes.wsExplanation = _DEC_WS_324F1B0C_No_file_with_this_name_was_found_in_the_modeled_search_order___Windows_will_refuse_to_start_the_program__or_fail_LoadLibrary__on_a_system_laid_out_the_same_way_;
				rRes.wsAction = _DEC_WS_D651651E_Install_the_DLL__place_it_next_to_the_executable__or_add_a_search_directory_on_the_Dependencies_page_;
			}
			End( _DEC_WS_103E4DA2_Every_required_DLL_was_located, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 2, ui8Profiles[1], vRules[1].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				if ( rDeps.vNodes[I].ui32Status != CPeDependencies::MX_S_WRONG_MACHINE ) { continue; }
				MX_RESULT & rRes = fNodeResult( MX_S_ERROR, _DEC_WS_A49B69FF_Only_a_DLL_for_another_processor_was_found, I );
				rRes.wsExplanation = _DEC_WS_FD7DD908_The_candidate_s_machine_type_differs_from_the_image_s__so_the_loader_skips_it_and_the_dependency_is_effectively_missing_;
				rRes.wsAction = _DEC_WS_3CE44FD1_Provide_a_build_of_the_DLL_for_the_right_processor_;
			}
			End( _DEC_WS_786944E7_Every_located_DLL_matches_the_image_s_processor, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 3, ui8Profiles[2], vRules[2].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				const uint32_t ui32S = rDeps.vNodes[I].ui32Status;
				if ( ui32S != CPeDependencies::MX_S_INVALID_IMAGE && ui32S != CPeDependencies::MX_S_ACCESS_DENIED ) { continue; }
				MX_RESULT & rRes = fNodeResult( MX_S_WARNING, ui32S == CPeDependencies::MX_S_INVALID_IMAGE ? _DEC_WS_F43CE1D8_A_located_dependency_is_not_a_valid_PE_image : _DEC_WS_504DC0E0_A_located_dependency_could_not_be_opened, I );
				rRes.wsExplanation = _DEC_WS_8DD317E7_The_file_was_found_but_could_not_be_examined__so_its_exports_were_not_checked_;
			}
			End( _DEC_WS_3CD7BF55_Every_located_dependency_is_a_valid_image, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 4, ui8Profiles[3], vRules[3].second ) ) {
			for ( const auto & aE : rDeps.vEdges ) {
				if ( !aE.ui32Missing || aE.sTo >= rDeps.vNodes.size() ) { continue; }
				std::wstring wsMissing;
				size_t sListed = 0;
				for ( const auto & aS : aE.vSymbols ) {
					if ( aS.bSatisfied || aS.ui32Result != CPeDependencies::MX_SR_MISSING ) { continue; }
					if ( sListed++ < 6 ) { wsMissing += (wsMissing.size() ? std::wstring( _DEC_WS_43865999___ ) : std::wstring()) + (aS.bByOrdinal ? _DEC_WS_70659EFF__ + std::to_wstring( aS.ui16Ordinal ) : Narrow( aS.sName )); }
				}
				if ( sListed > 6 ) { wsMissing += _DEC_WS_CC71007E______; }
				MX_RESULT & rRes = fNodeResult( aE.ui32Relation == CPeDependencies::MX_R_DELAY ? MX_S_WARNING : MX_S_ERROR, Dec( aE.ui32Missing ) + _DEC_WS_949EF819__imported_functions_are_missing_from_ + Narrow( rDeps.vNodes[aE.sTo].sName ) +
					(aE.sFrom < rDeps.vNodes.size() && aE.sFrom ? _DEC_WS_42A1A07A___imported_by_ + Narrow( rDeps.vNodes[aE.sFrom].sName ) + _DEC_WS_90B077E1__ : std::wstring()), aE.sTo );
				rRes.wsObserved = wsMissing;
				rRes.wsExpected = _DEC_WS_F6F46F28_Every_imported_function_exported_by_the_DLL;
				rRes.wsExplanation = _DEC_WS_1DC4395D_The_located_DLL_does_not_export_these_names_or_ordinals__the_loader_fails_with_an_entry_point_not_found_error_;
				rRes.wsAction = _DEC_WS_AE5A7234_Use_the_DLL_version_the_image_was_built_against_;
			}
			End( _DEC_WS_0CC789E1_Every_imported_function_was_found_in_its_DLL, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 5, ui8Profiles[4], vRules[4].second ) ) {
			for ( const auto & aE : rDeps.vEdges ) {
				if ( aE.sTo >= rDeps.vNodes.size() ) { continue; }
				for ( const auto & aS : aE.vSymbols ) {
					if ( aS.ui32Result != CPeDependencies::MX_SR_FORWARDED || aS.bSatisfied ) { continue; }
					MX_RESULT & rRes = fNodeResult( MX_S_WARNING, _DEC_WS_3075BDD7_A_forwarded_export_could_not_be_resolved, aE.sTo );
					rRes.wsObserved = (aS.bByOrdinal ? _DEC_WS_70659EFF__ + std::to_wstring( aS.ui16Ordinal ) : Narrow( aS.sName )) + Arrow() + Narrow( aS.sDetail );
					rRes.wsExplanation = _DEC_WS_6DF1EB05_The_DLL_forwards_this_export_to_another_module__and_the_target_could_not_be_found_;
				}
			}
			End( _DEC_WS_81562614_Every_forwarded_export_was_resolved, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 6, ui8Profiles[5], vRules[5].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				if ( rDeps.vNodes[I].ui32Status != CPeDependencies::MX_S_APISET_UNRESOLVED ) { continue; }
				MX_RESULT & rRes = fNodeResult( MX_S_WARNING, _DEC_WS_082F2B39_An_API_set_contract_has_no_host, I );
				rRes.wsExplanation = _DEC_WS_5A5018A9_The_API_set_schema_has_no_mapping_for_this_contract__or_its_host_is_missing___so_it_cannot_be_resolved_on_this_system_;
			}
			End( _DEC_WS_C137E899_Every_API_set_contract_maps_to_a_host, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 7, ui8Profiles[6], vRules[6].second ) ) {
			std::vector<uint8_t> vState( rDeps.vNodes.size(), 0 );
			size_t sCycles = 0;
			std::function<void ( size_t, uint32_t )> fVisit = [&]( size_t _sNode, uint32_t _ui32Depth ) {
				if ( _ui32Depth > 256 || sCycles > 20 ) { return; }
				vState[_sNode] = 1;
				for ( size_t sEdge : rDeps.vNodes[_sNode].vOut ) {
					if ( sEdge >= rDeps.vEdges.size() ) { continue; }
					const size_t sTo = rDeps.vEdges[sEdge].sTo;
					if ( sTo >= vState.size() ) { continue; }
					if ( vState[sTo] == 1 ) {
						if ( sTo != _sNode ) {
							++sCycles;
							MX_RESULT & rRes = fNodeResult( MX_S_INFO, _DEC_WS_4936C0A5_Circular_dependency, sTo );
							rRes.wsObserved = Narrow( rDeps.vNodes[_sNode].sName ) + Arrow() + Narrow( rDeps.vNodes[sTo].sName );
							rRes.wsExplanation = _DEC_WS_E47A2764_Modules_that_depend_on_each_other_are_legal__the_loader_initializes_them_in_an_order_that_may_surprise_DllMain_code_;
						}
					}
					else if ( !vState[sTo] ) { fVisit( sTo, _ui32Depth + 1 ); }
				}
				vState[_sNode] = 2;
			};
			if ( vState.size() ) { fVisit( 0, 0 ); }
			End( _DEC_WS_9027990B_The_dependency_graph_has_no_cycles, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 8, ui8Profiles[7], vRules[7].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				size_t sSkipped = 0;
				for ( const auto & aT : rDeps.vNodes[I].vTrace ) { sSkipped += (aT.ui32Outcome == CPeDependencies::MX_O_MACHINE_MISMATCH || aT.ui32Outcome == CPeDependencies::MX_O_INVALID_IMAGE) ? 1 : 0; }
				if ( sSkipped && rDeps.vNodes[I].ui32Status == CPeDependencies::MX_S_RESOLVED ) {
					MX_RESULT & rRes = fNodeResult( MX_S_INFO, _DEC_WS_44A0A9F9_Incompatible_candidates_were_skipped_before_a_DLL_was_found, I );
					rRes.wsExplanation = Dec( sSkipped ) + _DEC_WS_0F708BEC__earlier_candidates_in_the_search_order_were_unusable___The_result_depends_on_the_order_of_the_search_path_;
				}
			}
			End( _DEC_WS_610AEB17_Each_DLL_resolved_to_its_first_candidate, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 9, ui8Profiles[8], vRules[8].second ) ) {
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				const uint32_t ui32Src = rDeps.vNodes[I].ui32Source;
				if ( ui32Src != CPeDependencies::MX_SRC_PATH && ui32Src != CPeDependencies::MX_SRC_EXTRA_DIR ) { continue; }
				MX_RESULT & rRes = fNodeResult( MX_S_INFO, _DEC_WS_2D363240_A_DLL_was_found_through_PATH_or_an_additional_directory, I );
				rRes.wsExplanation = _DEC_WS_2519E9C1_Directories_late_in_the_search_order_can_be_shadowed_by_files_placed_earlier_in_it__so_the_resolved_file_may_differ_on_other_systems_;
			}
			End( _DEC_WS_6B3FDF83_Every_DLL_was_found_in_the_application_or_system_directories, MX_PG_DEPENDENCIES );
		}

		if ( Begin( MX_C_DEPENDENCIES, 10, ui8Profiles[9], vRules[9].second ) ) {
			bool bAny = false;
			for ( size_t I = 1; I < rDeps.vNodes.size(); ++I ) {
				bool bDelay = false;
				fDirect( I, bDelay );
				if ( !bDelay ) { continue; }
				bAny = true;
				const uint32_t ui32S = rDeps.vNodes[I].ui32Status;
				if ( ui32S == CPeDependencies::MX_S_MISSING_MODULE || ui32S == CPeDependencies::MX_S_WRONG_MACHINE ) {
					MX_RESULT & rRes = fNodeResult( MX_S_WARNING, _DEC_WS_AC4ACCBD_A_delay_loaded_DLL_could_not_be_resolved, I );
					rRes.wsExplanation = _DEC_WS_56161BED_The_program_starts__but_the_first_call_into_this_DLL_raises_an_exception_unless_the_code_handles_the_failure_;
				}
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_EF2FC83E_The_image_has_no_delay_loaded_dependencies, MX_PG_DEPENDENCIES ); }
			else { End( _DEC_WS_130D6266_Every_delay_loaded_DLL_was_located, MX_PG_DEPENDENCIES ); }
		}
	}

	/**
	 * Checks the resource directory.
	 **/
	void CPeValidation::CheckResources() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vDirs = poPe.DataDirectory();
		const std::vector<std::pair<uint16_t, std::wstring>> vRules = {
			{ 1, _DEC_WS_DB455CA6_Resource_directory_bounds }, { 2, _DEC_WS_59CC2874_Resource_directory_structure }, { 3, _DEC_WS_0180CB86_Resource_name_strings }, { 4, _DEC_WS_7566219F_Directory_entry_offsets },
			{ 5, _DEC_WS_A58AF810_Payload_location }, { 6, _DEC_WS_2E3F8E8C_Truncated_payloads }, { 7, _DEC_WS_1C0035EE_Duplicate_identifiers }, { 8, _DEC_WS_4A232AAA_Data_RVAs }, { 9, _DEC_WS_3004B7F7_Overlapping_payloads },
			{ 10, _DEC_WS_1C56289C_Version_information }, { 11, _DEC_WS_A3730AB4_String_tables }, { 12, _DEC_WS_9AECDDB8_Icon_and_cursor_groups }, { 13, _DEC_WS_5E28EB57_Data_entry_reserved_fields }, { 14, _DEC_WS_EF85F650_Manifests },
		};
		if ( !(vDirs.size() > 2 && vDirs[2].VirtualAddress && vDirs[2].Size) ) {
			for ( const auto & aRule : vRules ) {
				if ( !Begin( MX_C_RESOURCES, aRule.first, aRule.first == 13 ? MX_P_STRICT : MX_P_STRUCTURAL, aRule.second ) ) { continue; }
				NotApplicable( _DEC_WS_4FAF8545_The_image_has_no_resources, MX_PG_RESOURCES );
			}
			return;
		}
		uint32_t ui32Prereq = 0;
		std::wstring wsWhy;
		if ( DirBlocked( 2, ui32Prereq, wsWhy ) ) {
			BlockAll( MX_C_RESOURCES, vRules, ui32Prereq, wsWhy, MX_PG_RESOURCES );
			return;
		}
		if ( !RangeInFile( vDirs[2].VirtualAddress, 16 ) ) {
			if ( Begin( MX_C_RESOURCES, 1, MX_P_STRUCTURAL, vRules[0].second ) ) {
				const size_t sSect = SectionOfRva( vDirs[2].VirtualAddress );
				const bool bTrunc = sSect < m_vSectionTruncated.size() && m_vSectionTruncated[sSect];
				Fill( Add( MX_S_ERROR, _DEC_WS_088AD22F_The_resource_directory_is_not_backed_by_file_data, MX_PG_RESOURCES ), _DEC_WS_CFCF86CC_IMAGE_DATA_DIRECTORY_2___Resource_, true, DirField( 2 ), 8,
					_DEC_WS_FA7D14BB_RVA_ + H8( vDirs[2].VirtualAddress ), _DEC_WS_775A1D00_Inside_a_section_s_raw_data, _DEC_WS_E48B9EB0_The_root_directory_cannot_be_read_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
				if ( bTrunc ) { m_prReport->vResults.back().ui32Prereq = Key( MX_C_SECTIONS, 4 ); }
				End( std::wstring(), MX_PG_RESOURCES );
			}
			std::vector<std::pair<uint16_t, std::wstring>> vRest( vRules.begin() + 1, vRules.end() );
			BlockAll( MX_C_RESOURCES, vRest, Key( MX_C_RESOURCES, 1 ), _DEC_WS_8FFED8C3_the_resource_directory_cannot_be_read, MX_PG_RESOURCES );
			return;
		}
		CPeResources prRes;
		prRes.Load( poPe );
		const auto & vEntries = prRes.Entries();
		auto fEntryName = [&]( const CPeResources::MX_ENTRY &_eE ) {
			return CPeResources::TypeDisplayName( _eE.idType ) + _DEC_WS_EE7E8757____ + (_eE.idName.bName ? _eE.idName.wsName : std::to_wstring( _eE.idName.ui16Id )) + _DEC_WS_EE7E8757____ + std::to_wstring( _eE.ui16Lang );
		};
		auto fEntryResult = [&]( uint8_t _ui8Status, const std::wstring &_wsFinding, size_t _sEntry, bool _bPayload ) -> MX_RESULT & {
			MX_RESULT & rRes = Add( _ui8Status, _wsFinding, MX_PG_RESOURCES );
			const auto & eE = vEntries[_sEntry];
			rRes.wsField = fEntryName( eE );
			if ( _bPayload && eE.bFileOffset ) {
				rRes.bOffset = true;
				rRes.ui64Offset = eE.ui64FileOffset;
				rRes.ui64Length = eE.ui32OriginalSize;
			}
			else if ( eE.ui32DataEntryRva ) {
				uint64_t ui64Off = 0;
				if ( poPe.RvaToFileOffset( eE.ui32DataEntryRva, ui64Off ) ) {
					rRes.bOffset = true;
					rRes.ui64Offset = ui64Off;
					rRes.ui64Length = 16;
				}
			}
			rRes.ui64Target = _sEntry;
			return rRes;
		};
		auto fIsType = [&]( const CPeResources::MX_ENTRY &_eE, uint16_t _ui16Type ) { return !_eE.idType.bName && _eE.idType.ui16Id == _ui16Type; };

		if ( Begin( MX_C_RESOURCES, 1, MX_P_STRUCTURAL, vRules[0].second ) ) { End( _DEC_WS_85EE0901_The_resource_directory_is_readable, MX_PG_RESOURCES ); }

		if ( Begin( MX_C_RESOURCES, 2, MX_P_STRUCTURAL, vRules[1].second ) ) {
			for ( const auto & aIssue : prRes.Issues() ) {
				MX_RESULT & rRes = Add( MX_S_WARNING, aIssue, MX_PG_RESOURCES );
				rRes.wsField = _DEC_WS_9814BE2A_Resource_directory_tree;
				rRes.wsExplanation = _DEC_WS_05F5DB72_The_resource_tree_is_malformed_at_this_point__an_invalid_offset__a_recursive_or_excessively_nested_directory__or_an_unexpected_entry_kind___The_affected_part_was_skipped_;
				rRes.wsAction = _DEC_WS_D2C29D16_Inspect_the_resource_directory_in_Deus_Hex_Machina_;
				uint64_t ui64Off = 0;
				if ( DirOffset( 2, ui64Off ) ) {
					rRes.bOffset = true;
					rRes.ui64Offset = ui64Off;
					rRes.ui64Length = 16;
				}
			}
			End( _DEC_WS_698F72C2_The_resource_directory_tree_is_well_formed, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 3, MX_P_STRUCTURAL, vRules[2].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( (eE.idType.bName && eE.idType.wsName.empty()) || (eE.idName.bName && eE.idName.wsName.empty()) ) {
					fEntryResult( MX_S_WARNING, _DEC_WS_4534840C_A_resource_has_an_empty_string_name, I, false ).wsExplanation = _DEC_WS_B08E58E6_String_identifiers_must_contain_at_least_one_character__FindResource___cannot_look_this_entry_up_;
				}
			}
			End( _DEC_WS_40E73880_Every_resource_name_is_a_valid_string, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 4, MX_P_STRUCTURAL, vRules[3].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				if ( vEntries[I].bInFile && !vEntries[I].bEntryOffset ) {
					MX_RESULT & rRes = fEntryResult( MX_S_ERROR, _DEC_WS_BF53ED99_A_resource_directory_entry_points_outside_the_file, I, false );
					rRes.wsObserved = _DEC_WS_0FF7B9C4_Data_entry_RVA_ + H8( vEntries[I].ui32DataEntryRva );
					rRes.wsExplanation = _DEC_WS_E1ACFF0D_The_IMAGE_RESOURCE_DATA_ENTRY_of_this_resource_is_not_backed_by_file_data_;
				}
			}
			End( _DEC_WS_F26887EF_Every_directory_entry_is_inside_the_file, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 5, MX_P_STRUCTURAL, vRules[4].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( eE.bInFile && eE.ui32OriginalSize && !eE.bFileOffset ) {
					MX_RESULT & rRes = fEntryResult( MX_S_ERROR, _DEC_WS_A2065F26_Resource_data_lies_outside_available_data, I, false );
					rRes.wsObserved = _DEC_WS_DDB656F3_OffsetToData_ + H8( eE.ui32DataRva ) + _DEC_WS_1003F99A___size_ + H8( eE.ui32OriginalSize );
					rRes.wsExpected = _DEC_WS_775A1D00_Inside_a_section_s_raw_data;
					rRes.wsExplanation = _DEC_WS_73BFC420_The_payload_does_not_map_to_bytes_of_the_file__so_LoadResource___returns_zero_filled_or_invalid_memory_;
				}
			}
			End( _DEC_WS_AA7238BD_Every_payload_maps_to_file_data, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 6, MX_P_STRUCTURAL, vRules[5].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( eE.bInFile && eE.bFileOffset && !eE.bReadable ) {
					MX_RESULT & rRes = fEntryResult( MX_S_ERROR, _DEC_WS_5C7B803E_A_resource_payload_is_truncated, I, true );
					rRes.wsExplanation = _DEC_WS_28ECEB7B_The_payload_starts_inside_the_file_but_ends_beyond_the_available_data_;
				}
			}
			End( _DEC_WS_639DF995_Every_payload_is_complete, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 7, MX_P_RECOMMENDED, vRules[6].second ) ) {
			std::vector<size_t> vOrder( vEntries.size() );
			for ( size_t I = 0; I < vOrder.size(); ++I ) { vOrder[I] = I; }
			auto fCmp = [&]( size_t _sA, size_t _sB ) {
				int iC = CPeResources::MX_ID::Compare( vEntries[_sA].idType, vEntries[_sB].idType );
				if ( !iC ) { iC = CPeResources::MX_ID::Compare( vEntries[_sA].idName, vEntries[_sB].idName ); }
				if ( !iC ) { iC = int( vEntries[_sA].ui16Lang ) - int( vEntries[_sB].ui16Lang ); }
				return iC;
			};
			std::sort( vOrder.begin(), vOrder.end(), [&]( size_t _sA, size_t _sB ) { return fCmp( _sA, _sB ) < 0; } );
			for ( size_t I = 1; I < vOrder.size(); ++I ) {
				if ( !fCmp( vOrder[I-1], vOrder[I] ) ) { fEntryResult( MX_S_WARNING, _DEC_WS_89DE4322_A_resource_identifier_appears_more_than_once, vOrder[I], false ).wsExplanation = _DEC_WS_D2B923FB_Only_the_first_entry_is_found_by_FindResource___; }
			}
			End( _DEC_WS_3F6C7777_Every_resource_identifier_is_unique, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 8, MX_P_STRUCTURAL, vRules[7].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const auto & eE = vEntries[I];
				if ( !eE.bInFile ) { continue; }
				if ( uint64_t( eE.ui32DataRva ) + eE.ui32OriginalSize > poPe.SizeOfImage() ) {
					MX_RESULT & rRes = fEntryResult( MX_S_ERROR, _DEC_WS_C101D7B9_Resource_data_RVA_lies_outside_the_image, I, false );
					rRes.wsObserved = _DEC_WS_FA7D14BB_RVA_ + H8( eE.ui32DataRva ) + _DEC_WS_8A124253____ + H8( eE.ui32OriginalSize );
					rRes.wsExpected = _DEC_WS_F9BCF891_____SizeOfImage_ + H8( poPe.SizeOfImage() );
					rRes.wsExplanation = _DEC_WS_8C766013_OffsetToData_is_an_RVA__this_one_refers_to_memory_beyond_the_end_of_the_image_;
					rRes.bRva = true;
					rRes.ui32Rva = eE.ui32DataRva;
				}
			}
			End( _DEC_WS_6A9B4292_Every_data_RVA_lies_inside_the_image, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 9, MX_P_RECOMMENDED, vRules[8].second ) ) {
			std::vector<size_t> vOrder;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				if ( vEntries[I].bInFile && vEntries[I].bFileOffset && vEntries[I].ui32OriginalSize ) { vOrder.push_back( I ); }
			}
			std::sort( vOrder.begin(), vOrder.end(), [&]( size_t _sA, size_t _sB ) { return vEntries[_sA].ui64FileOffset < vEntries[_sB].ui64FileOffset; } );
			for ( size_t I = 1; I < vOrder.size(); ++I ) {
				const auto & eA = vEntries[vOrder[I-1]];
				const auto & eB = vEntries[vOrder[I]];
				if ( eB.ui64FileOffset < eA.ui64FileOffset + eA.ui32OriginalSize ) {
					const bool bSame = eA.ui64FileOffset == eB.ui64FileOffset && eA.ui32OriginalSize == eB.ui32OriginalSize;
					MX_RESULT & rRes = fEntryResult( bSame ? MX_S_INFO : MX_S_WARNING, bSame ? _DEC_WS_BBAFE9F0_Two_resources_share_the_same_payload : _DEC_WS_8BB7E5F8_Resource_payloads_overlap, vOrder[I], true );
					rRes.wsObserved = fEntryName( eA ) + _DEC_WS_FCCF203E__and_ + fEntryName( eB );
					rRes.wsExplanation = bSame ? _DEC_WS_A5F3B5B0_Identical_payloads_may_be_shared_deliberately__for_example_the_same_icon_for_two_languages__ : _DEC_WS_A87FA779_Partially_overlapping_payloads_are_never_produced_by_resource_compilers_;
				}
			}
			End( _DEC_WS_B682AEA6_No_resource_payloads_overlap, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 10, MX_P_RECOMMENDED, vRules[9].second ) ) {
			size_t sVersion = SIZE_MAX;
			for ( size_t I = 0; I < vEntries.size() && sVersion == SIZE_MAX; ++I ) {
				if ( fIsType( vEntries[I], 16 ) ) { sVersion = I; }
			}
			if ( sVersion == SIZE_MAX ) { NotApplicable( _DEC_WS_43337D4A_The_image_has_no_version_information, MX_PG_RESOURCES ); }
			else {
				CPeObject::MX_VERSION_INFO viInfo;
				if ( !poPe.GetVersionInfo( viInfo ) || !viInfo.bHasFixed ) {
					fEntryResult( MX_S_WARNING, _DEC_WS_E6CE91CA_The_version_information_is_malformed, sVersion, true ).wsExplanation = _DEC_WS_8F563450_The_VS_VERSIONINFO_block_or_its_VS_FIXEDFILEINFO_could_not_be_decoded__Explorer_shows_no_version_details_;
				}
				End( _DEC_WS_E33830AD_The_version_information_is_well_formed, MX_PG_RESOURCES );
			}
		}

		if ( Begin( MX_C_RESOURCES, 11, MX_P_RECOMMENDED, vRules[10].second ) ) {
			bool bAny = false;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				if ( !fIsType( vEntries[I], 6 ) || !vEntries[I].bReadable ) { continue; }
				bAny = true;
				const std::vector<uint8_t> & vData = vEntries[I].Data();
				size_t sPos = 0;
				bool bBad = false;
				for ( uint32_t S = 0; S < 16; ++S ) {
					if ( sPos + 2 > vData.size() ) {
						bBad = true;
						break;
					}
					const size_t sLen = size_t( vData[sPos] | (vData[sPos+1] << 8) );
					sPos += 2 + sLen * 2;
					if ( sPos > vData.size() ) {
						bBad = true;
						break;
					}
				}
				if ( bBad ) { fEntryResult( MX_S_WARNING, _DEC_WS_94B3A685_A_string_table_is_truncated, I, true ).wsExplanation = _DEC_WS_A7AA5E30_Each_RT_STRING_block_holds_16_length_prefixed_strings__this_block_ends_before_all_16_fit_; }
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_9FD4AEBD_The_image_has_no_string_tables, MX_PG_RESOURCES ); }
			else { End( _DEC_WS_6C6EE544_Every_string_table_holds_16_complete_strings, MX_PG_RESOURCES ); }
		}

		if ( Begin( MX_C_RESOURCES, 12, MX_P_RECOMMENDED, vRules[11].second ) ) {
			bool bAny = false;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				const bool bIcon = fIsType( vEntries[I], 14 ), bCursor = fIsType( vEntries[I], 12 );
				if ( (!bIcon && !bCursor) || !vEntries[I].bReadable ) { continue; }
				bAny = true;
				const std::vector<uint8_t> & vData = vEntries[I].Data();
				if ( vData.size() < 6 || (vData[0] | (vData[1] << 8)) != 0 || (vData[2] | (vData[3] << 8)) != (bIcon ? 1 : 2) ) {
					fEntryResult( MX_S_WARNING, bIcon ? _DEC_WS_A5DBB729_An_icon_group_header_is_malformed : _DEC_WS_63490CBF_A_cursor_group_header_is_malformed, I, true ).wsExplanation = _DEC_WS_73025521_The_group_must_start_with_Reserved___0_and_Type___1__icons__or_2__cursors__;
					continue;
				}
				const size_t sCount = size_t( vData[4] | (vData[5] << 8) );
				if ( 6 + sCount * 14 > vData.size() ) {
					fEntryResult( MX_S_WARNING, _DEC_WS_890A6434_A_group_resource_is_shorter_than_its_entry_count, I, true ).wsObserved = Dec( sCount ) + _DEC_WS_F0B2D74A__entries_declared;
					continue;
				}
				for ( size_t E = 0; E < sCount; ++E ) {
					const uint16_t ui16Id = uint16_t( vData[6+E*14+12] | (vData[6+E*14+13] << 8) );
					bool bFound = false;
					for ( const auto & aO : vEntries ) {
						if ( fIsType( aO, bIcon ? 3 : 1 ) && !aO.idName.bName && aO.idName.ui16Id == ui16Id ) {
							bFound = true;
							break;
						}
					}
					if ( !bFound ) {
						MX_RESULT & rRes = fEntryResult( MX_S_WARNING, bIcon ? _DEC_WS_29BCD351_An_icon_group_refers_to_a_missing_icon : _DEC_WS_5D8E287F_A_cursor_group_refers_to_a_missing_cursor, I, true );
						rRes.wsObserved = _DEC_WS_C63627AE_Image_ID_ + std::to_wstring( ui16Id );
						rRes.wsExplanation = _DEC_WS_26B4737C_LoadIcon___and_LoadCursor___fail_for_sizes_whose_image_is_missing_;
					}
				}
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_381DD641_The_image_has_no_icon_or_cursor_groups, MX_PG_RESOURCES ); }
			else { End( _DEC_WS_712ABF9D_Every_icon_and_cursor_group_is_complete, MX_PG_RESOURCES ); }
		}

		if ( Begin( MX_C_RESOURCES, 13, MX_P_STRICT, vRules[12].second ) ) {
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				if ( vEntries[I].bInFile && vEntries[I].ui32Reserved ) {
					fEntryResult( MX_S_INFO, _DEC_WS_C8C1F156_A_resource_data_entry_has_a_nonzero_Reserved_field, I, false ).wsObserved = H8( vEntries[I].ui32Reserved );
				}
			}
			End( _DEC_WS_2472E689_Reserved_fields_of_data_entries_are_zero, MX_PG_RESOURCES );
		}

		if ( Begin( MX_C_RESOURCES, 14, MX_P_RECOMMENDED, vRules[13].second ) ) {
			bool bAny = false;
			for ( size_t I = 0; I < vEntries.size(); ++I ) {
				if ( !fIsType( vEntries[I], 24 ) || !vEntries[I].bReadable ) { continue; }
				bAny = true;
				const std::vector<uint8_t> & vData = vEntries[I].Data();
				size_t sPos = 0;
				if ( vData.size() >= 3 && vData[0] == 0xEF && vData[1] == 0xBB && vData[2] == 0xBF ) { sPos = 3; }
				while ( sPos < vData.size() && (vData[sPos] == ' ' || vData[sPos] == '\r' || vData[sPos] == '\n' || vData[sPos] == '\t') ) { ++sPos; }
				if ( sPos >= vData.size() || vData[sPos] != '<' ) {
					fEntryResult( MX_S_WARNING, _DEC_WS_DBF6BDF7_The_application_manifest_is_not_XML, I, true ).wsExplanation = _DEC_WS_245A4383_Windows_refuses_to_start_programs_whose_manifest_cannot_be_parsed__side_by_side_configuration_error__;
				}
			}
			if ( !bAny ) { NotApplicable( _DEC_WS_6576FBA0_The_image_has_no_manifest, MX_PG_RESOURCES ); }
			else { End( _DEC_WS_2B478E2A_The_manifest_is_XML, MX_PG_RESOURCES ); }
		}
	}

}	// namespace mx
