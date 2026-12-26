#include "MXPeValidation.h"

#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeValidation											V;

		void															Fill( V::MX_RESULT &_rRes, const std::wstring &_wsField, uint64_t _ui64Offset, uint64_t _ui64Length, const std::wstring &_wsObserved,
			const std::wstring &_wsExpected, const std::wstring &_wsExplanation, const std::wstring &_wsAction ) {
			_rRes.wsField = _wsField;
			_rRes.bOffset = true;
			_rRes.ui64Offset = _ui64Offset;
			_rRes.ui64Length = _ui64Length;
			_rRes.wsObserved = _wsObserved;
			_rRes.wsExpected = _wsExpected;
			_rRes.wsExplanation = _wsExplanation;
			_rRes.wsAction = _wsAction;
		}

		bool															IsPow2( uint64_t _ui64Value ) { return _ui64Value && !(_ui64Value & (_ui64Value - 1)); }

		uint64_t														AlignUp( uint64_t _ui64Value, uint64_t _ui64Align ) { return _ui64Align ? (_ui64Value + _ui64Align - 1) / _ui64Align * _ui64Align : _ui64Value; }

		std::wstring													H8( uint64_t _ui64Value ) { return V::Hex( _ui64Value, 8 ); }

		std::wstring													Arrow() { return std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' ); }

		std::wstring													DirName( uint32_t _ui32Dir ) {
			switch ( _ui32Dir ) {
				case 0 : { return _DEC_WS_452013A2_Export; }
				case 1 : { return _DEC_WS_9AE2CB2B_Import; }
				case 2 : { return _DEC_WS_45E79640_Resource; }
				case 3 : { return _DEC_WS_FD380CCE_Exception; }
				case 4 : { return _DEC_WS_A700559D_Certificate; }
				case 5 : { return _DEC_WS_4ADBE43D_Base_relocation; }
				case 6 : { return _DEC_WS_AD6468A3_Debug; }
				case 7 : { return _DEC_WS_6CA88502_Architecture; }
				case 8 : { return _DEC_WS_E19453AD_Global_pointer; }
				case 9 : { return _DEC_WS_3A5A5F39_TLS; }
				case 10 : { return _DEC_WS_4C9105E7_Load_configuration; }
				case 11 : { return _DEC_WS_57F06177_Bound_import; }
				case 12 : { return _DEC_WS_CF377C62_Import_address_table; }
				case 13 : { return _DEC_WS_8FF5FBB3_Delay_load_import; }
				case 14 : { return _DEC_WS_887ECDFE_CLI_header; }
				default : { return _DEC_WS_B4D48994_Reserved; }
			}
		}

	}	// namespace

	// == Functions.
	/**
	 * Checks the DOS, COFF, and optional headers and the data directories.
	 **/
	void CPeValidation::CheckHeaders() {
		const CPeObject & poPe = (*m_ppoPe);
		const uint64_t ui64File = poPe.FileSize();
		const uint64_t ui64Coff = poPe.CoffHeaderOffset();
		const bool bIs64 = poPe.Is64() != FALSE;
		const auto & chCoff = poPe.CoffHeader();

		if ( Begin( MX_C_HEADERS, 1, MX_P_STRUCTURAL, _DEC_WS_D6373824_DOS_signature ) ) {
			if ( poPe.DosHeader().Signature != 0x5A4D ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_F5E27ED2_The_DOS_header_does_not_start_with_the____MZ____signature, MX_PG_STRUCTURE ), _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + Arrow() + _DEC_WS_761E182D_e_magic, 0, 2,
					Hex( poPe.DosHeader().Signature, 4 ), _DEC_WS_E4A5B85B_0x5A4D_____MZ____, _DEC_WS_8E4C41B9_The_Windows_loader_rejects_files_that_do_not_start_with____MZ____, _DEC_WS_D37B2EF8_Confirm_that_the_file_is_a_PE_image_ );
			}
			End( _DEC_WS_28CB18B4_The_DOS_header_starts_with_the____MZ____signature, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 2, MX_P_STRUCTURAL, _DEC_WS_6259C12F_PE_header_offset ) ) {
			const uint64_t ui64Lfanew = ui64Coff;
			if ( ui64Lfanew + 24 > ui64File ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_D818C803_e_lfanew_points_beyond_the_end_of_the_file, MX_PG_STRUCTURE ), _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + Arrow() + _DEC_WS_56C8A815_e_lfanew, 0x3C, 4, H8( ui64Lfanew ),
					_DEC_WS_D70042F8_e_lfanew___24_____file_size_ + H8( ui64File ), _DEC_WS_627DADDD_The_PE_signature_and_COFF_header_must_lie_inside_the_file_, _DEC_WS_F2B75820_Check_whether_the_file_was_truncated_ );
			}
			else if ( ui64Lfanew & 3 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_DB1C694A_e_lfanew_is_not_aligned_to_4_bytes, MX_PG_STRUCTURE ), _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + Arrow() + _DEC_WS_56C8A815_e_lfanew, 0x3C, 4, H8( ui64Lfanew ),
					_DEC_WS_2BBC07B0_A_multiple_of_4, _DEC_WS_EE7E3F7C_Windows_requires_the_PE_header_to_be_4_byte_aligned__some_versions_refuse_to_load_misaligned_headers_, _DEC_WS_2A5EFC8E_Rebuild_the_file_with_a_standard_linker_ );
			}
			else if ( ui64Lfanew < 0x40 && m_poOptions->ui8Profile >= MX_P_STRICT ) {
				Fill( Add( MX_S_INFO, _DEC_WS_31444DCD_The_PE_header_overlaps_the_DOS_header, MX_PG_STRUCTURE ), _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + Arrow() + _DEC_WS_56C8A815_e_lfanew, 0x3C, 4, H8( ui64Lfanew ),
					_DEC_WS_0673FF1F_____0x40, _DEC_WS_2869571B_Overlapping_the_DOS_header_is_legal_and_used_by_size_optimized_files__but_it_is_unusual_for_linker_output_, _DEC_WS_DECF65CB_No_action_is_required_unless_the_file_is_expected_to_come_from_a_standard_toolchain_ );
			}
			End( _DEC_WS_54C82B66_e_lfanew_points_to_a_valid_location_inside_the_file, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 3, MX_P_STRUCTURAL, _DEC_WS_E76D3FF1_PE_signature ) ) {
			uint8_t ui8Sig[4] = {};
			std::memcpy( ui8Sig, chCoff.PeSignature, 4 );
			if ( ui8Sig[0] != 'P' || ui8Sig[1] != 'E' || ui8Sig[2] || ui8Sig[3] ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_234114DD_The_PE_signature_is_invalid, MX_PG_STRUCTURE ), _DEC_WS_2C7983E2_Signature, ui64Coff, 4,
					Hex( uint64_t( ui8Sig[0] ) | (uint64_t( ui8Sig[1] ) << 8) | (uint64_t( ui8Sig[2] ) << 16) | (uint64_t( ui8Sig[3] ) << 24), 8 ), _DEC_WS_91F67810_0x00004550,
					_DEC_WS_4D88C8E9_The_loader_requires_the_four_bytes____P________E_____0__0_at_e_lfanew_, _DEC_WS_6DCEB137_Check_e_lfanew_and_the_integrity_of_the_file_ );
			}
			End( _DEC_WS_A9C179DD_The_PE_signature_is_valid, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 4, MX_P_STRUCTURAL, _DEC_WS_B96710B6_Machine_type ) ) {
			const uint16_t ui16M = chCoff.Machine;
			const bool bModern = ui16M == 0x14C || ui16M == 0x8664 || ui16M == 0xAA64 || ui16M == 0x1C4 || ui16M == 0xA641 || ui16M == 0xA64E;
			const bool bLegacy = ui16M == 0x200 || ui16M == 0x1C0 || ui16M == 0x1C2 || ui16M == 0x1F0 || ui16M == 0x1F1 || ui16M == 0x166 || ui16M == 0x162 || ui16M == 0x168 ||
				ui16M == 0x169 || ui16M == 0x184 || ui16M == 0x284 || ui16M == 0x1A2 || ui16M == 0x1A3 || ui16M == 0x1A4 || ui16M == 0x1A6 || ui16M == 0x1A8 || ui16M == 0x266 ||
				ui16M == 0x366 || ui16M == 0x466 || ui16M == 0xEBC || ui16M == 0x9041 || ui16M == 0x13 || ui16M == 0x5032 || ui16M == 0x5064 || ui16M == 0x5128 || ui16M == 0x6232 || ui16M == 0x6264;
			if ( ui16M == 0 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_55F92DBD_The_machine_type_is_unknown__0_, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_DAB8E618_Machine, ui64Coff + 4, 2, Hex( ui16M, 4 ),
					_DEC_WS_CC2FFACA_A_processor_type, _DEC_WS_6E16418E_Machine_0_is_used_by_resource_only_images_and_some_object_files__Windows_does_not_run_such_files_, _DEC_WS_C1635D5B_Verify_that_the_file_is_meant_to_contain_code_ );
			}
			else if ( !bModern && !bLegacy ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_48080CD6_The_machine_type_is_not_recognized, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_DAB8E618_Machine, ui64Coff + 4, 2, Hex( ui16M, 4 ),
					_DEC_WS_7E22D363_A_documented_IMAGE_FILE_MACHINE___value, _DEC_WS_21CF91AD_The_value_is_not_a_documented_processor_type__so_no_version_of_Windows_will_load_the_file_, _DEC_WS_55239193_Check_whether_the_header_was_modified_ );
			}
			else if ( bLegacy ) {
				Fill( Add( MX_S_INFO, _DEC_WS_36852968_The_machine_type_is_not_supported_by_current_versions_of_Windows, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_DAB8E618_Machine, ui64Coff + 4, 2,
					Hex( ui16M, 4 ), _DEC_WS_F61AB2ED_x86__x64__ARM64__ARM64EC__or_ARM_Thumb_2, _DEC_WS_4B0A9CA8_The_file_targets_a_processor_that_Windows_no_longer_supports__for_example_Itanium__MIPS__Alpha__or_PowerPC__,
					_DEC_WS_7EAAF1B4_No_action_is_required_for_archival_files_ );
			}
			End( _DEC_WS_3F6B10F0_The_machine_type_is_a_supported_processor, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 5, MX_P_STRUCTURAL, _DEC_WS_C76362BB_File_characteristics ) ) {
			const uint16_t ui16C = chCoff.Characteristics;
			const uint64_t ui64Off = ui64Coff + 22;
			if ( !(ui16C & 0x0002) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_60826108_IMAGE_FILE_EXECUTABLE_IMAGE_is_not_set, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_F8F28FC8_Characteristics, ui64Off, 2, Hex( ui16C, 4 ),
					_DEC_WS_31000510_Bit_0x0002_set, _DEC_WS_9E65B82A_The_linker_sets_this_flag_on_every_image_it_produces__the_loader_refuses_images_without_it_, _DEC_WS_6FD00147_Check_whether_the_image_was_produced_by_a_failed_link_ );
			}
			if ( bIs64 && (ui16C & 0x0100) ) {
				Fill( Add( MX_S_INFO, _DEC_WS_7D7F6B00_IMAGE_FILE_32BIT_MACHINE_is_set_on_a_PE32__image, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_F8F28FC8_Characteristics, ui64Off, 2, Hex( ui16C, 4 ),
					_DEC_WS_4C9E8B3B_Bit_0x0100_clear_for_PE32_, _DEC_WS_6A05DA20_The_flag_contradicts_the_64_bit_optional_header__the_loader_ignores_it_, _DEC_WS_30B99F6C_No_action_is_required_ );
			}
			if ( (ui16C & 0x2000) && !poPe.HasExportDesc() && m_poOptions->ui8Profile >= MX_P_STRICT ) {
				Fill( Add( MX_S_INFO, _DEC_WS_FB9E210A_The_image_is_a_DLL_with_no_exports, MX_PG_EXPORTS ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_F8F28FC8_Characteristics, ui64Off, 2, Hex( ui16C, 4 ),
					_DEC_WS_710C55BD_Exports__or_an_entry_point_that_does_the_work, _DEC_WS_3667C8D5_Resource_only_and_plug_in_DLLs_often_have_no_exports__otherwise_a_DLL_without_exports_is_unusual_, _DEC_WS_30B99F6C_No_action_is_required_ );
			}
			End( _DEC_WS_E4143647_The_file_characteristics_are_consistent, MX_PG_STRUCTURE );
		}

		const uint16_t ui16Magic = poPe.WinHeader().Magic;
		if ( Begin( MX_C_HEADERS, 6, MX_P_STRUCTURAL, _DEC_WS_E1681FBA_Optional_header_magic ) ) {
			const uint64_t ui64Off = poPe.WinHeaderOffset();
			const bool b64Machine = chCoff.Machine == 0x8664 || chCoff.Machine == 0xAA64 || chCoff.Machine == 0x200 || chCoff.Machine == 0xA641 || chCoff.Machine == 0x284;
			if ( ui16Magic != 0x10B && ui16Magic != 0x20B ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_5AD34AA8_The_optional_header_magic_is_not_PE32_or_PE32_, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_C8C7C62A_Magic, ui64Off, 2, Hex( ui16Magic, 4 ),
					_DEC_WS_EF327125_0x010B__PE32__or_0x020B__PE32__, _DEC_WS_9098414A_Windows_decides_the_layout_of_the_optional_header_from_this_value_and_rejects_anything_else__0x0107_is_a_ROM_image__,
					_DEC_WS_4F66B10E_Check_whether_the_header_was_damaged_ );
			}
			else if ( (ui16Magic == 0x20B) != b64Machine && chCoff.Machine != 0 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_B468B16B_The_optional_header_format_does_not_match_the_machine_type, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_C8C7C62A_Magic, ui64Off, 2,
					Hex( ui16Magic, 4 ), b64Machine ? _DEC_WS_19FA43B3_0x020B_for_a_64_bit_machine : _DEC_WS_65A25B2B_0x010B_for_a_32_bit_machine,
					_DEC_WS_47C24E57_A_64_bit_processor_normally_uses_PE32___and_a_32_bit_processor_PE32___The_loader_rejects_mismatched_combinations_, _DEC_WS_564F7CDF_Check_the_Machine_field_and_the_optional_header_ );
			}
			End( _DEC_WS_89643E8B_The_optional_header_magic_matches_the_machine_type, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 7, MX_P_STRUCTURAL, _DEC_WS_21E2832D_Optional_header_size ) ) {
			const uint32_t ui32Fixed = bIs64 ? 112 : 96;
			const uint32_t ui32Need = ui32Fixed + poPe.NumberOfRvaAndSizes() * 8;
			const uint64_t ui64Off = ui64Coff + 20;
			if ( chCoff.SizeOfOptionalHeader < ui32Need ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_5F87FCB2_SizeOfOptionalHeader_is_too_small_for_the_declared_data_directories, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_C171929F_SizeOfOptionalHeader,
					ui64Off, 2, Dec( chCoff.SizeOfOptionalHeader ), _DEC_WS_5BC81EC4_____ + Dec( ui32Need ) + _DEC_WS_DE3A6213___fixed_part_plus_NumberOfRvaAndSizes____8_,
					_DEC_WS_0AE805C3_The_section_table_starts_right_after_the_optional_header__so_the_data_directories_would_overlap_the_section_table_, _DEC_WS_0C9D1AB3_Correct_SizeOfOptionalHeader_or_NumberOfRvaAndSizes_ );
			}
			else if ( poPe.WinHeaderOffset() + uint64_t( chCoff.SizeOfOptionalHeader ) > ui64File ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_8565F325_The_optional_header_extends_beyond_the_end_of_the_file, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_C171929F_SizeOfOptionalHeader, ui64Off, 2,
					Dec( chCoff.SizeOfOptionalHeader ), _DEC_WS_76F54F96_Within_the_file, _DEC_WS_3E0FA6B7_Part_of_the_optional_header_is_missing_, _DEC_WS_F2B75820_Check_whether_the_file_was_truncated_ );
			}
			else if ( chCoff.SizeOfOptionalHeader > ui32Need && m_poOptions->ui8Profile >= MX_P_STRICT ) {
				Fill( Add( MX_S_INFO, _DEC_WS_5023070B_The_optional_header_is_larger_than_its_contents, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_C171929F_SizeOfOptionalHeader, ui64Off, 2,
					Dec( chCoff.SizeOfOptionalHeader ), Dec( ui32Need ), _DEC_WS_386855C5_The_extra_bytes_between_the_data_directories_and_the_section_table_are_ignored__they_can_hide_data_, _DEC_WS_B1B31D01_Inspect_the_bytes_in_Deus_Hex_Machina_ );
			}
			End( _DEC_WS_D461F334_SizeOfOptionalHeader_matches_the_optional_header, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 8, MX_P_STRUCTURAL, _DEC_WS_5B84D7E7_Section_count ) ) {
			const uint16_t ui16Declared = chCoff.NumberOfSections;
			const uint64_t ui64Off = ui64Coff + 6;
			m_bSectionTable = true;
			if ( !ui16Declared ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_5E96EC0C_The_image_declares_no_sections, MX_PG_SECTIONS ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_63A115CA_NumberOfSections, ui64Off, 2, _DEC_WS_F4DBDF21_0, _DEC_WS_989EF984_At_least_1,
					_DEC_WS_DCA97155_Without_sections__all_code_and_data_must_be_in_the_headers___Windows_loads_such_images_only_in_unusual_configurations_, _DEC_WS_7CAE4FD6_Check_the_section_table_ );
			}
			if ( uint64_t( poPe.SectionsOffset() ) + uint64_t( ui16Declared ) * 40 > ui64File || poPe.Sections().size() < ui16Declared ) {
				m_bSectionTable = false;
				Fill( Add( MX_S_ERROR, _DEC_WS_CB9FF2B3_The_section_table_extends_beyond_the_end_of_the_file, MX_PG_SECTIONS ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_63A115CA_NumberOfSections, ui64Off, 2,
					Dec( ui16Declared ) + _DEC_WS_35D11B7E__declared__ + Dec( poPe.Sections().size() ) + _DEC_WS_BEF04662__read, _DEC_WS_ED7105B4_Every_section_header_inside_the_file,
					_DEC_WS_7307CA1E_Some_section_headers_are_missing__so_the_image_cannot_be_mapped_, _DEC_WS_F2B75820_Check_whether_the_file_was_truncated_ );
			}
			else if ( ui16Declared > 96 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_A76BED3E_The_image_has_more_than_96_sections, MX_PG_SECTIONS ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_63A115CA_NumberOfSections, ui64Off, 2, Dec( ui16Declared ),
					_DEC_WS_F8AA9693_____96_for_compatibility, _DEC_WS_E7803DF6_Older_versions_of_Windows_refuse_images_with_more_than_96_sections__current_versions_accept_up_to_65_535_, _DEC_WS_9FA58883_Merge_sections_if_compatibility_with_older_systems_matters_ );
			}
			End( _DEC_WS_AD7DD622_All_declared_section_headers_are_present, MX_PG_SECTIONS );
		}

		const uint32_t ui32FileAlign = poPe.FileAlignment();
		const uint32_t ui32SectAlign = poPe.SectionAlignment();
		if ( Begin( MX_C_HEADERS, 9, MX_P_STRUCTURAL, _DEC_WS_68E707E7_File_alignment ) ) {
			const uint64_t ui64Off = OptOffset( 36, 36 );
			if ( !IsPow2( ui32FileAlign ) ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_A76B9878_FileAlignment_is_not_a_power_of_two, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_82D11DF7_FileAlignment, ui64Off, 4, H8( ui32FileAlign ),
					_DEC_WS_BBCCAB69_A_power_of_two_from_512_to_65_536, _DEC_WS_74FB4C4C_Raw_section_offsets_and_sizes_are_rounded_to_this_value__an_invalid_value_makes_the_layout_undefined_, _DEC_WS_21BD1B09_Correct_FileAlignment_ );
			}
			else if ( (ui32FileAlign < 512 && ui32FileAlign != ui32SectAlign) || ui32FileAlign > 0x10000 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_2BBB724A_FileAlignment_is_outside_the_documented_range, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_82D11DF7_FileAlignment, ui64Off, 4, H8( ui32FileAlign ),
					_DEC_WS_553B763C_512_to_65_536__or_equal_to_SectionAlignment_when_it_is_below_the_page_size, _DEC_WS_BC31674D_Values_outside_the_range_are_accepted_by_some_loaders_but_violate_the_specification_,
					_DEC_WS_A56DC60D_Rebuild_the_image_with_a_standard_alignment_ );
			}
			End( _DEC_WS_70B01774_FileAlignment_is_valid, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 10, MX_P_STRUCTURAL, _DEC_WS_67628236_Section_alignment ) ) {
			const uint64_t ui64Off = OptOffset( 32, 32 );
			if ( !IsPow2( ui32SectAlign ) || ui32SectAlign < ui32FileAlign ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_870CDC73_SectionAlignment_is_invalid, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_07ADF8BE_SectionAlignment, ui64Off, 4, H8( ui32SectAlign ),
					_DEC_WS_8646E727_A_power_of_two_____FileAlignment__ + H8( ui32FileAlign ) + _DEC_WS_90B077E1__, _DEC_WS_E572547E_Sections_are_placed_in_memory_on_multiples_of_this_value__the_loader_rejects_invalid_values_, _DEC_WS_3B0F3858_Correct_SectionAlignment_ );
			}
			else if ( ui32SectAlign < 0x1000 && ui32SectAlign != ui32FileAlign ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_3FE40945_SectionAlignment_is_below_the_page_size_but_differs_from_FileAlignment, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_07ADF8BE_SectionAlignment,
					ui64Off, 4, H8( ui32SectAlign ), _DEC_WS_18A2B6D7_Equal_to_FileAlignment__ + H8( ui32FileAlign ) + _DEC_WS_90B077E1__, _DEC_WS_7E0FD76B_Images_with_sub_page_alignment_must_map_file_bytes_one_to_one_, _DEC_WS_28DB700D_Correct_the_alignments_ );
			}
			End( _DEC_WS_AC04B619_SectionAlignment_is_valid, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 11, MX_P_RECOMMENDED, _DEC_WS_2719BDCC_Checksum ) ) {
			const uint64_t ui64Off = OptOffset( 64, 64 );
			const bool bDriver = poPe.Subsystem() == 1;
			if ( !poPe.FileStatsComputed() ) { NotEvaluated( 0, _DEC_WS_15BD81AB_The_checksum_was_not_calculated_when_the_file_was_opened, MX_PG_OVERVIEW ); }
			else {
				if ( !poPe.StoredChecksum() ) {
					Fill( Add( bDriver ? MX_S_WARNING : MX_S_INFO, _DEC_WS_D33EE06C_The_PE_checksum_is_zero, MX_PG_OVERVIEW ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_1F54FB2C_CheckSum, ui64Off, 4, _DEC_WS_6528D9E9_0x00000000,
						H8( poPe.FileChecksum() ), bDriver ? _DEC_WS_0C53DCF3_Kernel_mode_drivers_and_boot_critical_DLLs_must_have_a_valid_checksum_ : _DEC_WS_606311C7_User_mode_images_do_not_need_a_checksum__many_linkers_leave_it_zero_,
						bDriver ? _DEC_WS_3D5AEE34_Link_with__RELEASE_or_recalculate_the_checksum_ : _DEC_WS_30B99F6C_No_action_is_required_ );
				}
				else if ( poPe.StoredChecksum() != poPe.FileChecksum() ) {
					Fill( Add( bDriver ? MX_S_ERROR : MX_S_WARNING, _DEC_WS_EF613244_PE_checksum_does_not_match_calculated_checksum, MX_PG_OVERVIEW ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_1F54FB2C_CheckSum,
						ui64Off, 4, H8( poPe.StoredChecksum() ), H8( poPe.FileChecksum() ),
						_DEC_WS_0E332F2E_The_file_was_changed_after_the_checksum_was_written___Drivers_with_a_wrong_checksum_do_not_load__user_mode_images_still_run_, _DEC_WS_9F806377_Recalculate_the_checksum_if_the_change_was_intended_ );
				}
				End( _DEC_WS_22F01A79_The_stored_checksum_matches_the_calculated_checksum, MX_PG_OVERVIEW );
			}
		}

		if ( Begin( MX_C_HEADERS, 12, MX_P_STRUCTURAL, _DEC_WS_06516031_Image_base ) ) {
			const uint64_t ui64Base = poPe.ImageBase();
			const uint64_t ui64Off = OptOffset( 28, 24 );
			if ( !ui64Base ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_A3208287_ImageBase_is_zero, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_F7F61A55_ImageBase, ui64Off, bIs64 ? 8 : 4, Hex( 0, bIs64 ? 16 : 8 ),
					_DEC_WS_50FC7FF3_A_nonzero_multiple_of_64_KB, _DEC_WS_0AB98AFF_Address_0_cannot_be_reserved__so_the_image_always_has_to_be_relocated__images_without_relocations_fail_to_load_, _DEC_WS_62C8479D_Choose_a_standard_base_address_ );
			}
			else if ( ui64Base & 0xFFFF ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_53F4F6D1_ImageBase_is_not_a_multiple_of_64_KB, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_F7F61A55_ImageBase, ui64Off, bIs64 ? 8 : 4,
					Hex( ui64Base, bIs64 ? 16 : 8 ), _DEC_WS_D8341702_A_multiple_of_0x10000, _DEC_WS_805A1675_Windows_reserves_address_space_in_64_KB_units__an_unaligned_base_forces_relocation_, _DEC_WS_DDC29B44_Choose_an_aligned_base_address_ );
			}
			else if ( !bIs64 && ui64Base + poPe.SizeOfImage() > 0x100000000ULL ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_0B716AE3_The_image_does_not_fit_in_the_32_bit_address_space_at_its_base, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_F7F61A55_ImageBase, ui64Off, 4,
					H8( ui64Base ), _DEC_WS_1631F79B_ImageBase___SizeOfImage_____0x100000000, _DEC_WS_5D94E21B_The_preferred_range_wraps_around_the_end_of_the_address_space_, _DEC_WS_11D96309_Choose_a_lower_base_address_ );
			}
			End( _DEC_WS_E1D22F67_ImageBase_is_valid, MX_PG_STRUCTURE );
		}

		const auto & vSections = poPe.Sections();
		if ( Begin( MX_C_HEADERS, 13, MX_P_STRUCTURAL, _DEC_WS_3125BA3A_Image_size ) ) {
			uint64_t ui64End = AlignUp( poPe.SizeOfHeaders(), ui32SectAlign );
			for ( const auto & aS : vSections ) { ui64End = std::max( ui64End, uint64_t( aS.VirtualAddress ) + AlignUp( aS.Misc.VirtualSize ? aS.Misc.VirtualSize : aS.SizeOfRawData, ui32SectAlign ) ); }
			const uint64_t ui64Off = OptOffset( 56, 56 );
			if ( poPe.SizeOfImage() < ui64End ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_4CD64130_SizeOfImage_is_smaller_than_the_mapped_sections, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_F49FF776_SizeOfImage, ui64Off, 4,
					H8( poPe.SizeOfImage() ), _DEC_WS_5BC81EC4_____ + H8( ui64End ), _DEC_WS_54E3FF65_The_last_section_ends_beyond_the_declared_image_size__the_loader_rejects_the_image_, _DEC_WS_5DD6BCAF_Correct_SizeOfImage_ );
			}
			else if ( IsPow2( ui32SectAlign ) && (poPe.SizeOfImage() % ui32SectAlign) ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_579D0C35_SizeOfImage_is_not_a_multiple_of_SectionAlignment, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_F49FF776_SizeOfImage, ui64Off, 4,
					H8( poPe.SizeOfImage() ), H8( AlignUp( poPe.SizeOfImage(), ui32SectAlign ) ), _DEC_WS_2AE014B6_The_specification_requires_a_multiple_of_SectionAlignment__Windows_rounds_it_up_, _DEC_WS_A38E71BC_Round_SizeOfImage_up_ );
			}
			End( _DEC_WS_9FB31E5E_SizeOfImage_covers_every_section, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 14, MX_P_STRUCTURAL, _DEC_WS_A75AA62E_Header_size ) ) {
			const uint64_t ui64TableEnd = uint64_t( poPe.SectionsOffset() ) + uint64_t( chCoff.NumberOfSections ) * 40;
			uint64_t ui64FirstRaw = UINT64_MAX;
			for ( const auto & aS : vSections ) {
				if ( aS.SizeOfRawData && aS.PointerToRawData ) { ui64FirstRaw = std::min<uint64_t>( ui64FirstRaw, aS.PointerToRawData ); }
			}
			const uint64_t ui64Off = OptOffset( 60, 60 );
			if ( poPe.SizeOfHeaders() < ui64TableEnd ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_EC727810_SizeOfHeaders_does_not_cover_the_section_table, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_97F1426A_SizeOfHeaders, ui64Off, 4,
					H8( poPe.SizeOfHeaders() ), _DEC_WS_5BC81EC4_____ + H8( ui64TableEnd ), _DEC_WS_583BBD1E_Only_SizeOfHeaders_bytes_of_the_file_are_mapped_as_headers__section_headers_outside_it_are_not_mapped_, _DEC_WS_AF16D4AF_Correct_SizeOfHeaders_ );
			}
			else if ( ui64FirstRaw != UINT64_MAX && poPe.SizeOfHeaders() > ui64FirstRaw ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_34354AF9_SizeOfHeaders_overlaps_the_first_section_s_raw_data, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_97F1426A_SizeOfHeaders, ui64Off, 4,
					H8( poPe.SizeOfHeaders() ), _DEC_WS_42D32F85_____ + H8( ui64FirstRaw ), _DEC_WS_E24D45A8_The_header_region_and_the_first_section_map_the_same_file_bytes_, _DEC_WS_EBF12C59_Check_the_layout_of_the_headers_ );
			}
			else if ( IsPow2( ui32FileAlign ) && (poPe.SizeOfHeaders() % ui32FileAlign) ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_EE3A10F3_SizeOfHeaders_is_not_a_multiple_of_FileAlignment, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_97F1426A_SizeOfHeaders, ui64Off, 4,
					H8( poPe.SizeOfHeaders() ), H8( AlignUp( poPe.SizeOfHeaders(), ui32FileAlign ) ), _DEC_WS_79E87761_The_specification_requires_a_multiple_of_FileAlignment_, _DEC_WS_E4766F2E_Round_SizeOfHeaders_up_ );
			}
			End( _DEC_WS_4B767447_SizeOfHeaders_matches_the_header_region, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 15, MX_P_STRUCTURAL, _DEC_WS_4F57A041_Entry_point ) ) {
			const uint32_t ui32Entry = poPe.WinHeader().AddressOfEntryPoint;
			const uint64_t ui64Off = OptOffset( 16, 16 );
			const bool bDll = (chCoff.Characteristics & 0x2000) != 0;
			if ( !ui32Entry ) {
				if ( !bDll && !poPe.IsDotNet() ) {
					Fill( Add( MX_S_WARNING, _DEC_WS_4329E4F4_The_executable_has_no_entry_point, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_CD01EA3A_AddressOfEntryPoint, ui64Off, 4, _DEC_WS_6528D9E9_0x00000000,
						_DEC_WS_8E43E189_The_RVA_of_the_start_up_code, _DEC_WS_22B5B7F4_An_EXE_without_an_entry_point_starts_executing_at_the_image_base__which_is_the_DOS_header_, _DEC_WS_EF00F863_Check_whether_the_entry_point_was_removed_ );
				}
			}
			else if ( ui32Entry >= poPe.SizeOfImage() || (SectionOfRva( ui32Entry ) == SIZE_MAX && ui32Entry >= poPe.SizeOfHeaders()) ) {
				MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_6BAF5781_The_entry_point_lies_outside_the_image, MX_PG_STRUCTURE );
				Fill( rRes, _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_CD01EA3A_AddressOfEntryPoint, ui64Off, 4, H8( ui32Entry ), _DEC_WS_C6FCEB0C_Inside_a_section_and_below_SizeOfImage_ + H8( poPe.SizeOfImage() ),
					_DEC_WS_D9BB9B8D_Execution_would_start_at_an_address_that_is_not_mapped_, _DEC_WS_0842A5C8_Correct_the_entry_point_or_the_section_table_ );
				rRes.bRva = true;
				rRes.ui32Rva = ui32Entry;
			}
			else if ( SectionOfRva( ui32Entry ) == SIZE_MAX ) {
				MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_B53248A9_The_entry_point_lies_in_the_headers, MX_PG_STRUCTURE );
				Fill( rRes, _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_CD01EA3A_AddressOfEntryPoint, ui64Off, 4, H8( ui32Entry ), _DEC_WS_F353E062_Inside_an_executable_section,
					_DEC_WS_2D5AF240_Code_in_the_header_region_is_a_hallmark_of_packers_and_size_optimized_files_, _DEC_WS_F8683CA7_Inspect_the_code_at_the_entry_point_ );
				rRes.bRva = true;
				rRes.ui32Rva = ui32Entry;
			}
			End( _DEC_WS_C57D889E_The_entry_point_is_inside_the_image, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 16, MX_P_STRUCTURAL, _DEC_WS_383EDA3D_Data_directories ) ) {
			const auto & vDirs = poPe.DataDirectory();
			if ( poPe.NumberOfRvaAndSizes() > 16 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_270C62AF_NumberOfRvaAndSizes_is_larger_than_16, MX_PG_DATA_DIRECTORIES ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_5A44785A_NumberOfRvaAndSizes, OptOffset( 92, 108 ), 4,
					Dec( poPe.NumberOfRvaAndSizes() ), _DEC_WS_A51B9350_____16, _DEC_WS_8F66E1CC_Only_16_directories_are_defined__Windows_ignores_the_rest_, _DEC_WS_A85B78A6_No_action_is_required_unless_the_extra_entries_carry_data_ );
			}
			for ( uint32_t I = 0; I < vDirs.size() && I < 16; ++I ) {
				const uint32_t ui32Rva = vDirs[I].VirtualAddress, ui32Size = vDirs[I].Size;
				if ( !ui32Rva && !ui32Size ) { continue; }
				const std::wstring wsField = _DEC_WS_2C746286_IMAGE_DATA_DIRECTORY_ + std::to_wstring( I ) + _DEC_WS_3B14E8A9____ + DirName( I ) + _DEC_WS_90B077E1__;
				const std::wstring wsObs = _DEC_WS_FA7D14BB_RVA_ + H8( ui32Rva ) + _DEC_WS_1003F99A___size_ + H8( ui32Size );
				if ( I == 15 || I == 7 ) {
					Fill( Add( MX_S_WARNING, DirName( I ) + _DEC_WS_D0BAE9FE__directory_is_reserved_but_not_zero, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_DBA670B1_Both_fields_0,
						_DEC_WS_5C67E934_The_directory_is_reserved_by_the_specification_and_must_be_zero_, _DEC_WS_5483EACB_Check_whether_data_is_hidden_in_the_entry_ );
					continue;
				}
				if ( I == 8 && ui32Size ) {
					Fill( Add( MX_S_WARNING, _DEC_WS_E08EC4DF_The_global_pointer_directory_has_a_nonzero_size, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_563993FB_Size_0,
						_DEC_WS_FB7E577D_The_size_of_the_global_pointer_entry_must_be_zero__only_its_RVA_is_used_, _DEC_WS_30B99F6C_No_action_is_required_ );
					continue;
				}
				if ( !ui32Rva || !ui32Size ) {
					Fill( Add( MX_S_WARNING, DirName( I ) + _DEC_WS_B9B0D6E8__directory_has_an_address_or_a_size_but_not_both, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_F3AF41C1_Both_nonzero__or_both_zero,
						_DEC_WS_00E303EE_The_loader_treats_the_directory_as_absent__but_tools_may_disagree_, _DEC_WS_1BCA60F8_Clear_the_entry_or_fill_in_both_fields_ );
					m_vDirBlocked[I] = Key( MX_C_HEADERS, 16 );
					m_vDirWhy[I] = DirName( I ) + _DEC_WS_0DB8DB63__directory_entry_is_incomplete;
					continue;
				}
				if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
					if ( uint64_t( ui32Rva ) + ui32Size > ui64File ) {
						MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_1848386B_The_certificate_table_extends_beyond_the_end_of_the_file, MX_PG_SIGNATURES );
						Fill( rRes, wsField, DirField( I ), 8, _DEC_WS_59C1F6A4_File_offset_ + H8( ui32Rva ) + _DEC_WS_1003F99A___size_ + H8( ui32Size ), _DEC_WS_ADCAE597_End_____file_size_ + H8( ui64File ),
							_DEC_WS_3BB36CEE_The_certificate_directory_holds_a_file_offset__not_an_RVA___The_table_is_truncated__so_signatures_cannot_be_read_, _DEC_WS_F2B75820_Check_whether_the_file_was_truncated_ );
						m_vDirBlocked[I] = Key( MX_C_HEADERS, 16 );
						m_vDirWhy[I] = _DEC_WS_1C084E09_the_certificate_table_extends_beyond_the_end_of_the_file;
					}
					continue;
				}
				if ( uint64_t( ui32Rva ) + ui32Size > poPe.SizeOfImage() ) {
					Fill( Add( MX_S_ERROR, DirName( I ) + _DEC_WS_FA58FDDA__directory_lies_outside_the_image, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_3991F946_End_____SizeOfImage_ + H8( poPe.SizeOfImage() ),
						_DEC_WS_FD10DC9B_The_directory_refers_to_addresses_that_are_not_mapped__the_loader_fails_or_ignores_it__depending_on_the_directory_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
					m_vDirBlocked[I] = Key( MX_C_HEADERS, 16 );
					m_vDirWhy[I] = DirName( I ) + _DEC_WS_FA58FDDA__directory_lies_outside_the_image;
					continue;
				}
				if ( !RangeMapped( ui32Rva, 1 ) ) {
					Fill( Add( MX_S_ERROR, DirName( I ) + _DEC_WS_BFD1F58C__directory_is_not_inside_any_section, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_96C6A4BF_Inside_a_section_or_the_headers,
						_DEC_WS_E0D07133_The_directory_starts_in_a_gap_between_sections_, _DEC_WS_FEBEC9A1_Correct_the_directory_entry_or_the_section_table_ );
					m_vDirBlocked[I] = Key( MX_C_HEADERS, 16 );
					m_vDirWhy[I] = DirName( I ) + _DEC_WS_BFD1F58C__directory_is_not_inside_any_section;
					continue;
				}
				if ( !RangeMapped( ui32Rva, ui32Size ) && I != MX_IMAGE_DIRECTORY_ENTRY_IAT && m_poOptions->ui8Profile >= MX_P_RECOMMENDED ) {
					Fill( Add( MX_S_WARNING, DirName( I ) + _DEC_WS_D0E9B623__directory_spans_more_than_one_section, MX_PG_DATA_DIRECTORIES ), wsField, DirField( I ), 8, wsObs, _DEC_WS_18B5BAA9_Inside_one_section,
						_DEC_WS_8F804DF3_Directories_normally_lie_inside_one_section___Spanning_sections_works_only_if_the_sections_are_contiguous_in_memory_, _DEC_WS_9C41A2B1_Check_the_directory_size_ );
				}
			}
			End( _DEC_WS_ED40A9A4_Every_data_directory_refers_to_mapped_data, MX_PG_DATA_DIRECTORIES );
		}

		if ( Begin( MX_C_HEADERS, 17, MX_P_RECOMMENDED, _DEC_WS_51ABB3A2_Reserved_fields ) ) {
			const uint32_t ui32Win32Ver = bIs64 ? poPe.Win64Header().Win32VersionValue : poPe.Win32Header().Win32VersionValue;
			const uint32_t ui32Loader = bIs64 ? poPe.Win64Header().LoaderFlags : poPe.Win32Header().LoaderFlags;
			if ( ui32Win32Ver ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_BC6C3936_Win32VersionValue_is_not_zero, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_0BE89003_Win32VersionValue, OptOffset( 52, 52 ), 4, H8( ui32Win32Ver ),
					_DEC_WS_F4DBDF21_0, _DEC_WS_2482E149_The_field_is_reserved___Windows_uses_a_nonzero_value_to_override_the_reported_operating_system_version__which_changes_the_behavior_of_the_process_, _DEC_WS_5A37BF8A_Clear_the_field_unless_the_override_is_intended_ );
			}
			if ( ui32Loader ) {
				Fill( Add( MX_S_INFO, _DEC_WS_53CE4685_LoaderFlags_is_not_zero, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_1B0208B4_LoaderFlags, OptOffset( 88, 104 ), 4, H8( ui32Loader ), _DEC_WS_F4DBDF21_0,
					_DEC_WS_3E2967B0_The_field_is_reserved_and_ignored_by_Windows_, _DEC_WS_30B99F6C_No_action_is_required_ );
			}
			if ( (chCoff.PointerToSymbolTable || chCoff.NumberOfSymbols) && m_poOptions->ui8Profile >= MX_P_STRICT ) {
				Fill( Add( MX_S_INFO, _DEC_WS_E94333F7_The_image_has_a_COFF_symbol_table, MX_PG_STRUCTURE ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_1A0B4ED9_PointerToSymbolTable, ui64Coff + 12, 8,
					H8( chCoff.PointerToSymbolTable ) + _DEC_WS_43865999___ + Dec( chCoff.NumberOfSymbols ) + _DEC_WS_DEBB2FC4__symbols, _DEC_WS_84C833B8_0__COFF_debugging_information_is_deprecated_,
					_DEC_WS_6C95286C_MinGW_and_older_tools_keep_COFF_symbols_in_images__Microsoft_tools_no_longer_do_, _DEC_WS_30B99F6C_No_action_is_required_ );
			}
			End( _DEC_WS_00794FA1_Reserved_fields_are_zero, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 18, MX_P_RECOMMENDED, _DEC_WS_2DC01B0D_Subsystem ) ) {
			const uint16_t ui16Sub = poPe.Subsystem();
			const bool bKnown = ui16Sub == 1 || ui16Sub == 2 || ui16Sub == 3 || ui16Sub == 5 || ui16Sub == 7 || ui16Sub == 8 || ui16Sub == 9 || (ui16Sub >= 10 && ui16Sub <= 14) || ui16Sub == 16 || ui16Sub == 17;
			if ( !bKnown ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_11CA984A_The_subsystem_is_unknown, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_2DC01B0D_Subsystem, OptOffset( 68, 68 ), 2, std::to_wstring( ui16Sub ),
					_DEC_WS_857EB285_A_documented_IMAGE_SUBSYSTEM___value, _DEC_WS_B5327CD2_Windows_does_not_start_images_with_an_unknown_subsystem_, _DEC_WS_97F36E43_Check_the_field_ );
			}
			uint16_t ui16Maj = 0, ui16Min = 0;
			poPe.SubsystemVersion( ui16Maj, ui16Min );
			if ( (ui16Sub == 2 || ui16Sub == 3) && ui16Maj < 3 ) {
				Fill( Add( MX_S_WARNING, _DEC_WS_6E09BC1A_The_subsystem_version_is_older_than_Windows_NT_3_10, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_CF63D31C_MajorSubsystemVersion,
					OptOffset( 48, 48 ), 4, std::to_wstring( ui16Maj ) + std::wstring( 1, L'.' ) + std::to_wstring( ui16Min ), _DEC_WS_0180F6B6_____3_10,
					_DEC_WS_4CCF262B_Windows_refuses_to_load_GUI_and_console_images_that_declare_subsystem_versions_below_3_10_, _DEC_WS_8005E1EF_Correct_the_version_ );
			}
			End( _DEC_WS_8FEBB315_The_subsystem_and_its_version_are_valid, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_HEADERS, 19, MX_P_RECOMMENDED, _DEC_WS_B21E32B5_Security_hardening_flags ) ) {
			const uint16_t ui16D = poPe.DllCharacteristics();
			const uint64_t ui64Off = OptOffset( 70, 70 );
			const bool bNative = poPe.Subsystem() == 1;
			if ( chCoff.Machine != 0 && !bNative ) {
				if ( !(ui16D & 0x0040) ) {
					Fill( Add( MX_S_WARNING, _DEC_WS_5A6ED61F_Address_space_layout_randomization_is_not_enabled, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_81818514_DllCharacteristics, ui64Off, 2,
						Hex( ui16D, 4 ), _DEC_WS_4F866D4F_IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE__0x0040__set, _DEC_WS_4871DC22_Without_ASLR_the_image_always_loads_at_the_same_address__which_makes_memory_corruption_exploits_easier_,
						_DEC_WS_CCEDBB92_Link_with__DYNAMICBASE_and_keep_relocations_ );
				}
				else if ( chCoff.Characteristics & 0x0001 ) {
					Fill( Add( MX_S_WARNING, _DEC_WS_933DD8A4_ASLR_is_requested_but_relocations_were_stripped, MX_PG_RELOCATIONS ), _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + Arrow() + _DEC_WS_F8F28FC8_Characteristics, ui64Coff + 22, 2,
						Hex( chCoff.Characteristics, 4 ), _DEC_WS_202D259E_IMAGE_FILE_RELOCS_STRIPPED_clear, _DEC_WS_67FC418C_The_image_cannot_actually_be_moved__so_ASLR_has_no_effect_for_it_, _DEC_WS_9AEEE323_Link_without__FIXED_ );
				}
				if ( !(ui16D & 0x0100) ) {
					Fill( Add( MX_S_WARNING, _DEC_WS_1E02A676_Data_execution_prevention_is_not_enabled, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_81818514_DllCharacteristics, ui64Off, 2,
						Hex( ui16D, 4 ), _DEC_WS_2DC1D17C_IMAGE_DLLCHARACTERISTICS_NX_COMPAT__0x0100__set, _DEC_WS_27D59A97_Without_NX_compatibility__data_pages_may_be_executable_in_32_bit_processes_, _DEC_WS_A3249B19_Link_with__NXCOMPAT_ );
				}
				if ( bIs64 && (ui16D & 0x0040) && !(ui16D & 0x0020) && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					Fill( Add( MX_S_INFO, _DEC_WS_19296CDC_High_entropy_ASLR_is_not_enabled, MX_PG_STRUCTURE ), _DEC_WS_F73A7AE6_IMAGE_OPTIONAL_HEADER + Arrow() + _DEC_WS_81818514_DllCharacteristics, ui64Off, 2, Hex( ui16D, 4 ),
						_DEC_WS_E2C85784_IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA__0x0020__set, _DEC_WS_A9D1B0C5_64_bit_images_can_use_the_full_64_bit_address_range_for_randomization_, _DEC_WS_F0F6DEBF_Link_with__HIGHENTROPYVA_ );
				}
			}
			if ( chCoff.Machine == 0 || bNative ) { NotApplicable( _DEC_WS_8D2E8CE2_Hardening_flags_do_not_apply_to_native_or_machine_less_images, MX_PG_STRUCTURE ); }
			else { End( _DEC_WS_9879154F_ASLR_and_DEP_are_enabled, MX_PG_STRUCTURE ); }
		}
	}

	/**
	 * Checks the section table.
	 **/
	void CPeValidation::CheckSections() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vSections = poPe.Sections();
		const uint64_t ui64File = poPe.FileSize();
		const uint32_t ui32FileAlign = poPe.FileAlignment(), ui32SectAlign = poPe.SectionAlignment();
		m_vSectionTruncated.assign( vSections.size(), false );
		const std::wstring wsHdr = _DEC_WS_CF9B1984_IMAGE_SECTION_HEADER;
		if ( vSections.empty() ) {
			for ( uint16_t N = 1; N <= 15; ++N ) {
				if ( !Begin( MX_C_SECTIONS, N, MX_P_STRUCTURAL, _DEC_WS_28741CC3_Section_table ) ) { continue; }
				NotApplicable( _DEC_WS_E81AD078_The_image_has_no_sections, MX_PG_SECTIONS );
			}
			return;
		}
		auto fTarget = [&]( MX_RESULT &_rRes, size_t _sSect ) { _rRes.ui64Target = _sSect; };
		auto fVirtEnd = [&]( size_t _sSect ) {
			const auto & aS = vSections[_sSect];
			return uint64_t( aS.VirtualAddress ) + AlignUp( aS.Misc.VirtualSize ? aS.Misc.VirtualSize : aS.SizeOfRawData, ui32SectAlign );
		};

		if ( Begin( MX_C_SECTIONS, 1, MX_P_STRUCTURAL, _DEC_WS_0A71D61A_Virtual_range_bounds ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				if ( fVirtEnd( I ) > poPe.SizeOfImage() ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_1493B564_Section_extends_beyond_SizeOfImage, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_1614F675_VirtualAddress___VirtualSize, SectionField( I, 8 ), 8, _DEC_WS_DF3101B2_Virtual_end_ + H8( fVirtEnd( I ) ), _DEC_WS_F9BCF891_____SizeOfImage_ + H8( poPe.SizeOfImage() ),
						_DEC_WS_7BC008FE_Part_of_the_section_would_be_mapped_outside_the_reserved_image_range__the_loader_rejects_the_image_, _DEC_WS_DED6399E_Correct_SizeOfImage_or_the_section_s_virtual_size_ );
					fTarget( rRes, I );
				}
				if ( uint64_t( vSections[I].VirtualAddress ) + vSections[I].Misc.VirtualSize > 0xFFFFFFFFULL ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_4767E1A1_Section_virtual_range_overflows_32_bits, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_1614F675_VirtualAddress___VirtualSize, SectionField( I, 8 ), 8, H8( vSections[I].VirtualAddress ) + _DEC_WS_8A124253____ + H8( vSections[I].Misc.VirtualSize ),
						_DEC_WS_63782D77_No_overflow, _DEC_WS_A8D0FDD5_The_end_of_the_section_cannot_be_represented_as_an_RVA_, _DEC_WS_D4947F37_Correct_the_section_header_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_1298D6C0_Every_section_lies_inside_the_image, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 2, MX_P_STRUCTURAL, _DEC_WS_0BE1EA77_Virtual_overlap ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				for ( size_t J = I + 1; J < vSections.size(); ++J ) {
					const uint64_t ui64A0 = vSections[I].VirtualAddress, ui64A1 = fVirtEnd( I ), ui64B0 = vSections[J].VirtualAddress, ui64B1 = fVirtEnd( J );
					if ( ui64A0 < ui64B1 && ui64B0 < ui64A1 && ui64A1 > ui64A0 && ui64B1 > ui64B0 ) {
						MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_E7EDC6FC_Sections_overlap_in_memory, MX_PG_SECTIONS );
						Fill( rRes, SectionName( I ) + _DEC_WS_FCCF203E__and_ + SectionName( J ), SectionField( J, 12 ), 4, H8( ui64A0 ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( ui64A1 ) + _DEC_WS_FCCF203E__and_ +
							H8( ui64B0 ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( ui64B1 ), _DEC_WS_9D59243B_Disjoint_virtual_ranges, _DEC_WS_606EA644_The_loader_requires_sections_to_be_in_ascending__non_overlapping_virtual_order_,
							_DEC_WS_D7C8C987_Correct_the_virtual_addresses_ );
						fTarget( rRes, J );
					}
				}
			}
			End( _DEC_WS_6B038F44_No_sections_overlap_in_memory, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 3, MX_P_STRUCTURAL, _DEC_WS_3B6C2F94_Virtual_alignment_and_order ) ) {
			uint64_t ui64Expect = AlignUp( poPe.SizeOfHeaders(), ui32SectAlign );
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				if ( IsPow2( ui32SectAlign ) && (vSections[I].VirtualAddress % ui32SectAlign) ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_850B07FE_Section_RVA_is_not_aligned_to_SectionAlignment, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_823DF0EC_VirtualAddress, SectionField( I, 12 ), 4, H8( vSections[I].VirtualAddress ), _DEC_WS_073752A8_A_multiple_of_ + H8( ui32SectAlign ),
						_DEC_WS_852CF954_The_loader_rejects_misaligned_sections_, _DEC_WS_25BF8BBC_Correct_the_virtual_address_ );
					fTarget( rRes, I );
				}
				else if ( vSections[I].VirtualAddress != ui64Expect && m_poOptions->ui8Profile >= MX_P_RECOMMENDED ) {
					MX_RESULT & rRes = Add( vSections[I].VirtualAddress < ui64Expect ? MX_S_ERROR : MX_S_WARNING, vSections[I].VirtualAddress < ui64Expect ? _DEC_WS_380E6788_Section_is_out_of_virtual_order :
						_DEC_WS_49A0986D_There_is_a_gap_before_the_section_in_memory, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_823DF0EC_VirtualAddress, SectionField( I, 12 ), 4, H8( vSections[I].VirtualAddress ), H8( ui64Expect ),
						_DEC_WS_3F6C47C4_Windows_requires_each_section_to_start_where_the_previous_one_ends__rounded_to_SectionAlignment__, _DEC_WS_D7C8C987_Correct_the_virtual_addresses_ );
					fTarget( rRes, I );
				}
				ui64Expect = std::max( ui64Expect, fVirtEnd( I ) );
			}
			End( _DEC_WS_AB6D56F5_Sections_are_aligned_and_contiguous_in_memory, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 4, MX_P_STRUCTURAL, _DEC_WS_17586EC7_Raw_data_bounds ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				if ( !aS.SizeOfRawData ) { continue; }
				const uint64_t ui64End = uint64_t( aS.PointerToRawData ) + aS.SizeOfRawData;
				if ( ui64End > ui64File ) {
					m_vSectionTruncated[I] = true;
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_45E9962B_Section_raw_data_extends_beyond_end_of_file, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_5822F724_SizeOfRawData___PointerToRawData, SectionField( I, 16 ), 8,
						_DEC_WS_596D83F3_Raw_start_ + H8( aS.PointerToRawData ) + _DEC_WS_B27A5BDA___size_ + Hex( aS.SizeOfRawData, 1 ) + _DEC_WS_6AF016B9___end_ + H8( ui64End ), _DEC_WS_86A6E304_Raw_end_____file_size_ + H8( ui64File ),
						_DEC_WS_062BD7B5_The_declared_section_range_includes_bytes_that_do_not_exist_in_the_physical_file___A_parser_cannot_safely_read_the_entire_section_,
						_DEC_WS_605F282B_Confirm_the_section_layout_against_the_original_image___A_truncated_image_may_require_recovery_of_missing_bytes__do_not_simply_shrink_the_section_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_47630B6B_All_section_raw_data_lies_inside_the_file, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 5, MX_P_RECOMMENDED, _DEC_WS_458B2D69_Raw_overlap ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				for ( size_t J = I + 1; J < vSections.size(); ++J ) {
					const auto & aA = vSections[I];
					const auto & aB = vSections[J];
					if ( !aA.SizeOfRawData || !aB.SizeOfRawData ) { continue; }
					const uint64_t ui64A0 = aA.PointerToRawData, ui64A1 = ui64A0 + aA.SizeOfRawData, ui64B0 = aB.PointerToRawData, ui64B1 = ui64B0 + aB.SizeOfRawData;
					if ( ui64A0 < ui64B1 && ui64B0 < ui64A1 ) {
						MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_BD7C8211_Sections_share_raw_file_data, MX_PG_SECTIONS );
						Fill( rRes, SectionName( I ) + _DEC_WS_FCCF203E__and_ + SectionName( J ), SectionField( J, 20 ), 4, H8( ui64A0 ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( ui64A1 ) + _DEC_WS_FCCF203E__and_ +
							H8( ui64B0 ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( ui64B1 ), _DEC_WS_8F573E70_Disjoint_raw_ranges,
							_DEC_WS_8C3A75AE_Windows_maps_overlapping_raw_data__so_the_same_bytes_appear_at_two_addresses___Packers_and_file_infectors_use_this__linkers_never_produce_it_, _DEC_WS_14879697_Inspect_both_sections_ );
						fTarget( rRes, J );
					}
				}
			}
			End( _DEC_WS_E4FBD00F_No_sections_share_raw_data, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 6, MX_P_STRUCTURAL, _DEC_WS_AEDF21C5_Header_overlap ) ) {
			const uint64_t ui64TableEnd = uint64_t( poPe.SectionsOffset() ) + vSections.size() * 40;
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				if ( aS.SizeOfRawData && aS.PointerToRawData && aS.PointerToRawData < ui64TableEnd ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_4B6B9EDB_Section_raw_data_overlaps_the_headers, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_26594F0E_PointerToRawData, SectionField( I, 20 ), 4, H8( aS.PointerToRawData ), _DEC_WS_5D29D612_____end_of_the_section_table_ + H8( ui64TableEnd ),
						_DEC_WS_A0FAD2C9_The_section_s_data_begins_inside_the_PE_headers__so_header_bytes_are_interpreted_as_section_contents_, _DEC_WS_F04F7F63_Correct_PointerToRawData_ );
					fTarget( rRes, I );
				}
				if ( aS.VirtualAddress < poPe.SizeOfHeaders() ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_F6BAEC38_Section_is_mapped_over_the_headers, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_823DF0EC_VirtualAddress, SectionField( I, 12 ), 4, H8( aS.VirtualAddress ), _DEC_WS_DC2C7FAD_____SizeOfHeaders_ + H8( poPe.SizeOfHeaders() ),
						_DEC_WS_5E8E5E25_The_section_s_memory_range_overlaps_the_header_region_, _DEC_WS_A1BEE46A_Correct_VirtualAddress_or_SizeOfHeaders_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_AF92F565_No_section_overlaps_the_headers, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 7, MX_P_RECOMMENDED, _DEC_WS_87D6AA8D_Raw_alignment ) ) {
			for ( size_t I = 0; I < vSections.size() && IsPow2( ui32FileAlign ); ++I ) {
				const auto & aS = vSections[I];
				if ( !aS.SizeOfRawData ) { continue; }
				if ( aS.PointerToRawData % ui32FileAlign ) {
					const uint32_t ui32Rounded = aS.PointerToRawData & ~0x1FFU;
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_68FBC87A_Section_raw_offset_is_not_file_aligned, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_26594F0E_PointerToRawData, SectionField( I, 20 ), 4, H8( aS.PointerToRawData ), _DEC_WS_9725B8D9_A_multiple_of_FileAlignment_ + H8( ui32FileAlign ),
						_DEC_WS_E02E0C99_Windows_rounds_PointerToRawData_down_to_a_multiple_of_512__ + H8( ui32Rounded ) + _DEC_WS_558AADDB__here___so_the_loader_may_map_different_bytes_than_other_tools_display_,
						_DEC_WS_7FAF73CC_Rebuild_or_realign_the_section_ );
					fTarget( rRes, I );
				}
				else if ( aS.SizeOfRawData % ui32FileAlign && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_FA4962E0_Section_raw_size_is_not_file_aligned, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_22B670F2_SizeOfRawData, SectionField( I, 16 ), 4, H8( aS.SizeOfRawData ), _DEC_WS_9725B8D9_A_multiple_of_FileAlignment_ + H8( ui32FileAlign ),
						_DEC_WS_3EE4A9D7_The_specification_requires_a_multiple_of_FileAlignment___Windows_tolerates_other_sizes__the_last_section_is_often_unaligned_in_truncated_or_hand_made_files_, _DEC_WS_172D9BAD_No_action_is_usually_required_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_8740ADFF_Raw_offsets_are_file_aligned, MX_PG_SECTIONS );
		}

		const uint32_t ui32Entry = poPe.WinHeader().AddressOfEntryPoint;
		if ( Begin( MX_C_SECTIONS, 8, MX_P_RECOMMENDED, _DEC_WS_BCE0E7F4_Access_permissions ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const uint32_t ui32C = vSections[I].Characteristics;
				const bool bExec = (ui32C & 0x20000000) != 0, bRead = (ui32C & 0x40000000) != 0, bWrite = (ui32C & 0x80000000) != 0;
				if ( (ui32C & 0x00000020) && !bExec ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_602AA957_Section_contains_code_but_is_not_executable, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_F8F28FC8_Characteristics, SectionField( I, 36 ), 4, H8( ui32C ), _DEC_WS_52FB9363_IMAGE_SCN_MEM_EXECUTE_with_IMAGE_SCN_CNT_CODE,
						_DEC_WS_A39D1870_The_section_is_marked_as_containing_code__but_its_pages_will_not_be_executable_, _DEC_WS_C858DD2F_Check_the_section_flags_ );
					fTarget( rRes, I );
				}
				if ( (bExec || bWrite) && !bRead && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_1C0613BD_Section_is_executable_or_writable_but_not_readable, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_F8F28FC8_Characteristics, SectionField( I, 36 ), 4, H8( ui32C ), _DEC_WS_95E4C7DB_IMAGE_SCN_MEM_READ_set,
						_DEC_WS_0CD1C7DE_x86_and_x64_page_protections_cannot_express_execute_only_or_write_only_memory__so_Windows_makes_the_pages_readable_anyway_, _DEC_WS_30B99F6C_No_action_is_required_ );
					fTarget( rRes, I );
				}
				if ( (ui32C & 0x02000000) && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_6AB1572C_Section_is_discardable, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_F8F28FC8_Characteristics, SectionField( I, 36 ), 4, H8( ui32C ), _DEC_WS_A30A8184_Normally_only__reloc_and_driver_INIT_sections,
						_DEC_WS_1333D80A_Discardable_sections_can_be_released_after_loading_in_kernel_mode__user_mode_loaders_ignore_the_flag_, _DEC_WS_30B99F6C_No_action_is_required_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_78D55301_Section_permissions_are_consistent_with_their_contents, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 9, MX_P_RECOMMENDED, _DEC_WS_93A37972_Writable_and_executable ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const uint32_t ui32C = vSections[I].Characteristics;
				if ( (ui32C & 0x20000000) && (ui32C & 0x80000000) ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_7AECAB83_Section_is_both_writable_and_executable, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_F8F28FC8_Characteristics, SectionField( I, 36 ), 4, H8( ui32C ), _DEC_WS_D2011358_Not_both_IMAGE_SCN_MEM_WRITE_and_IMAGE_SCN_MEM_EXECUTE,
						_DEC_WS_48C38CE0_Writable_code_pages_defeat_data_execution_prevention_and_are_typical_of_packers_and_self_modifying_code_, _DEC_WS_D8CEA9D1_Separate_code_and_data__or_confirm_that_the_layout_is_intended_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_A34C5C99_No_section_is_both_writable_and_executable, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 10, MX_P_RECOMMENDED, _DEC_WS_D67DBFCF_Entry_point_permissions ) ) {
			const size_t sEntry = ui32Entry ? SectionOfRva( ui32Entry ) : SIZE_MAX;
			if ( !ui32Entry || sEntry == SIZE_MAX ) { NotApplicable( _DEC_WS_A3522E4E_The_entry_point_is_not_inside_a_section, MX_PG_SECTIONS ); }
			else {
				if ( !(vSections[sEntry].Characteristics & 0x20000000) ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_D43110C8_The_entry_point_is_in_a_non_executable_section, MX_PG_SECTIONS );
					Fill( rRes, SectionName( sEntry ) + Arrow() + _DEC_WS_F8F28FC8_Characteristics, SectionField( sEntry, 36 ), 4, H8( vSections[sEntry].Characteristics ), _DEC_WS_67F76686_IMAGE_SCN_MEM_EXECUTE_set,
						_DEC_WS_B96F4277_With_DEP_the_process_crashes_at_start_up__without_DEP_this_is_a_sign_of_a_packer_that_changes_protections_, _DEC_WS_EDBA24C9_Check_the_section_flags_and_the_entry_point_ );
					fTarget( rRes, sEntry );
					rRes.bRva = true;
					rRes.ui32Rva = ui32Entry;
				}
				else if ( sEntry + 1 == vSections.size() && vSections.size() > 1 && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_9A8E4472_The_entry_point_is_in_the_last_section, MX_PG_SECTIONS );
					Fill( rRes, SectionName( sEntry ), SectionField( sEntry, 0 ), 40, H8( ui32Entry ), _DEC_WS_335219C0_Usually_the_first_code_section,
						_DEC_WS_5B9CBFA9_Packers_and_file_infectors_commonly_append_a_section_and_point_the_entry_point_at_it_, _DEC_WS_F8683CA7_Inspect_the_code_at_the_entry_point_ );
					fTarget( rRes, sEntry );
				}
				End( _DEC_WS_B401330E_The_entry_point_is_in_an_executable_section, MX_PG_SECTIONS );
			}
		}

		if ( Begin( MX_C_SECTIONS, 11, MX_P_STRICT, _DEC_WS_1C80D6EB_Section_naming ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const uint8_t * pui8N = vSections[I].Name;
				bool bBad = false, bPad = false, bEnded = false;
				for ( size_t J = 0; J < 8; ++J ) {
					if ( !pui8N[J] ) {
						bEnded = true;
						continue;
					}
					if ( bEnded ) { bPad = true; }
					if ( pui8N[J] < 0x20 || pui8N[J] >= 0x7F ) { bBad = true; }
				}
				if ( !pui8N[0] ) { bBad = true; }
				if ( bBad || bPad ) {
					MX_RESULT & rRes = Add( MX_S_INFO, bPad ? _DEC_WS_8CE97792_Section_name_has_bytes_after_its_terminator : _DEC_WS_20407935_Section_name_is_empty_or_not_printable, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_FE11D138_Name, SectionField( I, 0 ), 8, SectionName( I ), _DEC_WS_EB736686_Printable_ASCII__zero_padded,
						_DEC_WS_B59B4DBD_Names_are_not_used_by_the_loader__but_unusual_names_are_common_in_packed_or_hand_crafted_files_, _DEC_WS_30B99F6C_No_action_is_required_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_20AD8794_Section_names_are_printable_and_zero_padded, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_SECTIONS, 12, MX_P_RECOMMENDED, _DEC_WS_1308F9B3_Uninitialized_data ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				if ( (aS.Characteristics & 0x00000080) && aS.SizeOfRawData && !(aS.Characteristics & 0x00000060) ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_DBA0D6C4_Uninitialized_data_section_has_raw_data, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_22B670F2_SizeOfRawData, SectionField( I, 16 ), 4, H8( aS.SizeOfRawData ), _DEC_WS_3F195F40_0_for_IMAGE_SCN_CNT_UNINITIALIZED_DATA,
						_DEC_WS_B87106D8_The_section_is_declared_to_hold_only_zero_filled_data__yet_bytes_are_stored_for_it_in_the_file___Windows_maps_them_anyway_, _DEC_WS_E6C36830_Inspect_the_stored_bytes_ );
					fTarget( rRes, I );
				}
				if ( !aS.SizeOfRawData && aS.PointerToRawData && m_poOptions->ui8Profile >= MX_P_STRICT ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_E89FC7EC_Section_without_raw_data_has_a_raw_offset, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_26594F0E_PointerToRawData, SectionField( I, 20 ), 4, H8( aS.PointerToRawData ), _DEC_WS_F4DBDF21_0,
						_DEC_WS_89095BBE_The_offset_is_ignored_when_SizeOfRawData_is_0_, _DEC_WS_30B99F6C_No_action_is_required_ );
					fTarget( rRes, I );
				}
				if ( !aS.Misc.VirtualSize && !aS.SizeOfRawData ) {
					MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_76074C85_Section_is_empty, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_8A59693E_VirtualSize___SizeOfRawData, SectionField( I, 8 ), 12, _DEC_WS_F9F45305_Both_0, _DEC_WS_1B8482F5_A_nonzero_size,
						_DEC_WS_CBF31EE9_An_empty_section_occupies_no_memory__some_versions_of_Windows_reject_it_, _DEC_WS_1C44F052_Remove_the_section_header_ );
					fTarget( rRes, I );
				}
			}
			End( _DEC_WS_8875B8B4_Section_sizes_are_consistent_with_their_contents, MX_PG_SECTIONS );
		}
	}

	/**
	 * Checks the physical layout.
	 **/
	void CPeValidation::CheckLayout() {
		const CPeObject & poPe = (*m_ppoPe);
		const auto & vSections = poPe.Sections();
		const uint64_t ui64File = poPe.FileSize();
		std::vector<MX_SPAN> vSpans;
		{
			MX_SPAN sHdr;
			sHdr.ui64Start = 0;
			sHdr.ui64End = std::min<uint64_t>( std::max<uint64_t>( poPe.SizeOfHeaders(), uint64_t( poPe.SectionsOffset() ) + vSections.size() * 40 ), ui64File );
			sHdr.wsName = _DEC_WS_38BE7619_Headers;
			vSpans.push_back( sHdr );
		}
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			if ( !vSections[I].SizeOfRawData ) { continue; }
			MX_SPAN sSpan;
			sSpan.ui64Start = vSections[I].PointerToRawData;
			sSpan.ui64End = std::min<uint64_t>( uint64_t( vSections[I].PointerToRawData ) + vSections[I].SizeOfRawData, ui64File );
			sSpan.wsName = SectionName( I );
			sSpan.sSection = I;
			if ( sSpan.ui64End > sSpan.ui64Start ) { vSpans.push_back( sSpan ); }
		}
		const auto & vDirs = poPe.DataDirectory();
		uint64_t ui64CertStart = 0, ui64CertEnd = 0;
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_SECURITY && vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress && vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size ) {
			ui64CertStart = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			ui64CertEnd = std::min<uint64_t>( ui64CertStart + vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size, ui64File );
		}
		std::vector<MX_SPAN> vSorted = vSpans;
		std::sort( vSorted.begin(), vSorted.end(), []( const MX_SPAN &_sA, const MX_SPAN &_sB ) { return _sA.ui64Start < _sB.ui64Start; } );
		uint64_t ui64ImageEnd = 0;
		for ( const auto & aS : vSorted ) { ui64ImageEnd = std::max( ui64ImageEnd, aS.ui64End ); }
		struct MX_GAP {
			uint64_t													ui64Start;
			uint64_t													ui64End;
		};
		std::vector<MX_GAP> vGaps;
		{
			uint64_t ui64Cur = 0;
			for ( const auto & aS : vSorted ) {
				if ( aS.ui64Start > ui64Cur ) { vGaps.push_back( { ui64Cur, aS.ui64Start } ); }
				ui64Cur = std::max( ui64Cur, aS.ui64End );
			}
		}
		auto fNonZero = [&]( uint64_t _ui64Start, uint64_t _ui64End, uint64_t &_ui64First ) -> uint64_t {
			uint64_t ui64Count = 0;
			uint8_t ui8Buf[4096];
			for ( uint64_t ui64P = _ui64Start; ui64P < _ui64End && ui64P - _ui64Start < 16 * 1024 * 1024; ) {
				const uint32_t ui32N = uint32_t( std::min<uint64_t>( sizeof( ui8Buf ), _ui64End - ui64P ) );
				if ( !poPe.ReadFileBytes( ui64P, ui8Buf, ui32N ) ) { break; }
				for ( uint32_t I = 0; I < ui32N; ++I ) {
					if ( ui8Buf[I] ) {
						if ( !ui64Count ) { _ui64First = ui64P + I; }
						++ui64Count;
					}
				}
				ui64P += ui32N;
				if ( Cancelled() ) { break; }
			}
			return ui64Count;
		};

		if ( Begin( MX_C_LAYOUT, 1, MX_P_RECOMMENDED, _DEC_WS_2FED205A_Unassigned_ranges ) ) {
			for ( const auto & aG : vGaps ) {
				if ( aG.ui64End <= aG.ui64Start ) { continue; }
				uint64_t ui64First = 0;
				const uint64_t ui64Nz = fNonZero( aG.ui64Start, aG.ui64End, ui64First );
				const uint64_t ui64Size = aG.ui64End - aG.ui64Start;
				if ( !ui64Nz && ui64Size < 0x10000 ) { continue; }
				MX_RESULT & rRes = Add( MX_S_INFO, ui64Nz ? _DEC_WS_95E7D205_Unassigned_bytes_between_structures_contain_data : _DEC_WS_EED757D3_A_large_unassigned_range_lies_between_structures, MX_PG_ENTROPY );
				Fill( rRes, _DEC_WS_7AC347B1_Gap_ + H8( aG.ui64Start ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( aG.ui64End ), aG.ui64Start, ui64Size,
					Dec( ui64Size ) + _DEC_WS_F81260AB__bytes__ + Dec( ui64Nz ) + _DEC_WS_12E7D0AA__nonzero, _DEC_WS_A32164C9_Alignment_padding_of_zeros,
					_DEC_WS_95DF8C92_These_bytes_are_not_part_of_the_headers_or_of_any_section__so_they_are_never_mapped___Nonzero_contents_are_sometimes_used_to_hide_data_, _DEC_WS_2D30BE04_Inspect_the_range_in_Deus_Hex_Machina_ );
				rRes.ui64Target = aG.ui64Start;
			}
			End( _DEC_WS_3D43F788_Every_byte_before_the_end_of_the_image_belongs_to_a_structure_or_is_zero_padding, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_LAYOUT, 2, MX_P_RECOMMENDED, _DEC_WS_8A6B2D6F_Trailing_file_data ) ) {
			const uint64_t ui64Trail = ui64ImageEnd < ui64File ? ui64File - ui64ImageEnd : 0;
			uint64_t ui64Other = ui64Trail;
			if ( ui64CertEnd > ui64CertStart && ui64CertStart >= ui64ImageEnd ) { ui64Other = ui64Trail > (ui64CertEnd - ui64CertStart) ? ui64Trail - (ui64CertEnd - ui64CertStart) : 0; }
			if ( ui64Other ) {
				MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_61848022_The_file_has_data_after_the_last_section__an_overlay_, MX_PG_ENTROPY );
				Fill( rRes, _DEC_WS_76420522_Overlay, ui64ImageEnd, ui64Trail, Dec( ui64Other ) + _DEC_WS_FF61AB42__bytes_outside_the_image + (ui64CertEnd > ui64CertStart ? std::wstring( _DEC_WS_FE753E4D___not_counting_the_certificate_table_ ) : std::wstring()),
					_DEC_WS_940D40D7_No_data_after_the_image__or_only_the_certificate_table, _DEC_WS_C3AAE046_Installers_and_self_extracting_archives_keep_their_payload_here___The_bytes_are_never_mapped_and_are_not_covered_by_the_Authenticode_digest_s_section_hashing_,
					_DEC_WS_5BEA486B_Identify_the_overlay_format_if_it_is_unexpected_ );
				rRes.ui64Target = ui64ImageEnd;
			}
			End( _DEC_WS_1ED64937_The_file_has_no_trailing_data_apart_from_the_certificate_table, MX_PG_ENTROPY );
		}

		if ( Begin( MX_C_LAYOUT, 3, MX_P_STRICT, _DEC_WS_F18F2C03_Nonzero_alignment_padding ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				if ( !aS.Misc.VirtualSize || aS.SizeOfRawData <= aS.Misc.VirtualSize || (m_vSectionTruncated.size() > I && m_vSectionTruncated[I]) ) { continue; }
				uint64_t ui64First = 0;
				const uint64_t ui64Start = uint64_t( aS.PointerToRawData ) + aS.Misc.VirtualSize, ui64End = uint64_t( aS.PointerToRawData ) + aS.SizeOfRawData;
				const uint64_t ui64Nz = fNonZero( ui64Start, std::min( ui64End, ui64File ), ui64First );
				if ( ui64Nz ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_454D13D5_Section_padding_contains_nonzero_bytes, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + _DEC_WS_04CC424F__padding, ui64Start, ui64End - ui64Start, Dec( ui64Nz ) + _DEC_WS_7F490768__nonzero_bytes__first_at_ + H8( ui64First ), _DEC_WS_C465CC96_Zeros,
						_DEC_WS_2AAFF185_The_bytes_between_VirtualSize_and_SizeOfRawData_are_mapped_but_not_part_of_the_section_s_declared_contents___Linkers_fill_them_with_zeros_, _DEC_WS_71E5139F_Inspect_the_bytes_ );
					rRes.ui64Target = I;
				}
			}
			End( _DEC_WS_BA15785B_Section_padding_is_zero_filled, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_LAYOUT, 4, MX_P_RECOMMENDED, _DEC_WS_A23940B8_Overlapping_data_directories ) ) {
			struct MX_DIR_SPAN {
				uint32_t												ui32Dir;
				uint64_t												ui64Start;
				uint64_t												ui64End;
			};
			std::vector<MX_DIR_SPAN> vDs;
			for ( uint32_t I = 0; I < vDirs.size() && I < 15; ++I ) {
				if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY || !vDirs[I].VirtualAddress || !vDirs[I].Size || I == 8 ) { continue; }
				vDs.push_back( { I, vDirs[I].VirtualAddress, uint64_t( vDirs[I].VirtualAddress ) + vDirs[I].Size } );
			}
			for ( size_t I = 0; I < vDs.size(); ++I ) {
				for ( size_t J = I + 1; J < vDs.size(); ++J ) {
					const uint32_t ui32A = vDs[I].ui32Dir, ui32B = vDs[J].ui32Dir;
					const bool bTolerated = (ui32A == 1 && ui32B == 12) || (ui32A == 12 && ui32B == 13) || (ui32A == 1 && ui32B == 13) || (ui32A == 1 && ui32B == 11) || (ui32A == 11 && ui32B == 12);
					if ( bTolerated || !(vDs[I].ui64Start < vDs[J].ui64End && vDs[J].ui64Start < vDs[I].ui64End) ) { continue; }
					Fill( Add( MX_S_WARNING, DirName( ui32A ) + _DEC_WS_FCCF203E__and_ + DirName( ui32B ) + _DEC_WS_4BA720AF__directories_overlap, MX_PG_DATA_DIRECTORIES ), DirName( ui32A ) + _DEC_WS_EE7E8757____ + DirName( ui32B ),
						DirField( ui32B ), 8, H8( vDs[I].ui64Start ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( vDs[I].ui64End ) + _DEC_WS_FCCF203E__and_ + H8( vDs[J].ui64Start ) + std::wstring( 1, wchar_t( 0x2013 ) ) +
						H8( vDs[J].ui64End ), _DEC_WS_8E87A12B_Separate_ranges, _DEC_WS_D4DE24C0_Two_unrelated_directories_describe_the_same_bytes__so_at_least_one_of_them_is_misinterpreted_, _DEC_WS_B9BDBE55_Check_both_directory_entries_ );
				}
			}
			End( _DEC_WS_AB9EAF95_No_unrelated_data_directories_overlap, MX_PG_DATA_DIRECTORIES );
		}

		if ( Begin( MX_C_LAYOUT, 5, MX_P_STRUCTURAL, _DEC_WS_E2A360FE_Section_data_overlapping_certificate_information ) ) {
			if ( ui64CertEnd <= ui64CertStart ) { NotApplicable( _DEC_WS_48FE7DEC_The_file_has_no_certificate_table, MX_PG_SIGNATURES ); }
			else {
				for ( const auto & aS : vSpans ) {
					if ( aS.ui64Start < ui64CertEnd && ui64CertStart < aS.ui64End ) {
						Fill( Add( MX_S_ERROR, _DEC_WS_9F695069_The_certificate_table_overlaps_ + aS.wsName, MX_PG_SIGNATURES ), _DEC_WS_471F5AC2_Certificate_table___ + aS.wsName, DirField( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ), 8,
							H8( ui64CertStart ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( ui64CertEnd ) + _DEC_WS_FCCF203E__and_ + H8( aS.ui64Start ) + std::wstring( 1, wchar_t( 0x2013 ) ) + H8( aS.ui64End ),
							_DEC_WS_6CBB5768_The_certificate_table_after_all_mapped_data, _DEC_WS_DFDDE059_The_certificate_table_must_not_overlap_the_image__because_the_Authenticode_digest_excludes_it_, _DEC_WS_76A8156C_Check_the_certificate_directory_ );
					}
				}
				End( _DEC_WS_90BD7C82_The_certificate_table_lies_after_all_mapped_data, MX_PG_SIGNATURES );
			}
		}

		if ( Begin( MX_C_LAYOUT, 6, MX_P_STRUCTURAL, _DEC_WS_998001F6_Truncated_structures ) ) {
			if ( poPe.SizeOfHeaders() > ui64File ) {
				Fill( Add( MX_S_ERROR, _DEC_WS_AFE91990_The_file_is_shorter_than_its_headers, MX_PG_STRUCTURE ), _DEC_WS_97F1426A_SizeOfHeaders, OptOffset( 60, 60 ), 4, H8( poPe.SizeOfHeaders() ), _DEC_WS_1269129C_____file_size_ + H8( ui64File ),
					_DEC_WS_94633B2C_The_header_region_is_incomplete_, _DEC_WS_F2B75820_Check_whether_the_file_was_truncated_ );
			}
			size_t sTrunc = 0;
			for ( bool bT : m_vSectionTruncated ) { sTrunc += bT ? 1 : 0; }
			if ( sTrunc ) {
				MX_RESULT & rRes = Add( MX_S_ERROR, Dec( sTrunc ) + (sTrunc == 1 ? _DEC_WS_F1B31A2F__section_is_truncated : _DEC_WS_D2C850CD__sections_are_truncated), MX_PG_SECTIONS );
				rRes.wsExplanation = _DEC_WS_26BC5D17_See_SEC_004_for_each_section_whose_raw_data_extends_beyond_the_end_of_the_file_;
				rRes.ui32Prereq = Key( MX_C_SECTIONS, 4 );
				rRes.wsAction = _DEC_WS_7F533D4D_Recover_the_missing_bytes_from_the_original_file_;
			}
			End( _DEC_WS_B15B06F9_No_structure_is_truncated_by_the_end_of_the_file, MX_PG_STRUCTURE );
		}

		if ( Begin( MX_C_LAYOUT, 7, MX_P_STRICT, _DEC_WS_BC52CD39_Unmapped_raw_data ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				const uint64_t ui64Mapped = AlignUp( aS.Misc.VirtualSize ? aS.Misc.VirtualSize : aS.SizeOfRawData, poPe.SectionAlignment() );
				if ( aS.SizeOfRawData > ui64Mapped && aS.Misc.VirtualSize ) {
					MX_RESULT & rRes = Add( MX_S_INFO, _DEC_WS_187341C4_Raw_data_larger_than_the_section_s_memory_size_is_not_mapped, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_22B670F2_SizeOfRawData, SectionField( I, 16 ), 4, H8( aS.SizeOfRawData ), _DEC_WS_42D32F85_____ + H8( ui64Mapped ),
						_DEC_WS_F7C1D540_Only_VirtualSize_bytes__rounded_to_SectionAlignment__are_mapped__the_remaining_raw_bytes_are_present_in_the_file_but_invisible_to_the_program_, _DEC_WS_0CD3DF30_Inspect_the_unmapped_bytes_ );
					rRes.ui64Target = I;
				}
			}
			End( _DEC_WS_96BC40EC_All_raw_section_data_is_mapped, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_LAYOUT, 8, MX_P_STRUCTURAL, _DEC_WS_F779CF8C_Arithmetic_overflow_in_ranges ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const auto & aS = vSections[I];
				if ( uint64_t( aS.PointerToRawData ) + aS.SizeOfRawData > 0xFFFFFFFFULL ) {
					MX_RESULT & rRes = Add( MX_S_ERROR, _DEC_WS_D765063D_Section_raw_range_overflows_32_bits, MX_PG_SECTIONS );
					Fill( rRes, SectionName( I ) + Arrow() + _DEC_WS_6924085E_PointerToRawData___SizeOfRawData, SectionField( I, 16 ), 8, H8( aS.PointerToRawData ) + _DEC_WS_8A124253____ + H8( aS.SizeOfRawData ), _DEC_WS_63782D77_No_overflow,
						_DEC_WS_ADE3DBDE_Parsers_that_add_the_fields_in_32_bits_wrap_around_and_read_the_wrong_bytes_, _DEC_WS_D4947F37_Correct_the_section_header_ );
					rRes.ui64Target = I;
				}
			}
			for ( uint32_t I = 0; I < vDirs.size() && I < 16; ++I ) {
				if ( uint64_t( vDirs[I].VirtualAddress ) + vDirs[I].Size > 0xFFFFFFFFULL ) {
					Fill( Add( MX_S_ERROR, DirName( I ) + _DEC_WS_CDBCE69A__directory_range_overflows_32_bits, MX_PG_DATA_DIRECTORIES ), _DEC_WS_2C746286_IMAGE_DATA_DIRECTORY_ + std::to_wstring( I ) + _DEC_WS_C7D8C2C4__, DirField( I ), 8,
						H8( vDirs[I].VirtualAddress ) + _DEC_WS_8A124253____ + H8( vDirs[I].Size ), _DEC_WS_63782D77_No_overflow, _DEC_WS_7B385732_The_end_of_the_directory_cannot_be_represented_, _DEC_WS_C4607DED_Correct_the_directory_entry_ );
				}
			}
			End( _DEC_WS_54497809_No_range_calculation_overflows, MX_PG_SECTIONS );
		}

		if ( Begin( MX_C_LAYOUT, 9, MX_P_RECOMMENDED, _DEC_WS_D9B1C876_Ambiguous_address_mappings ) ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				for ( size_t J = I + 1; J < vSections.size(); ++J ) {
					const auto & aA = vSections[I];
					const auto & aB = vSections[J];
					if ( aA.SizeOfRawData && aB.SizeOfRawData && aA.PointerToRawData == aB.PointerToRawData && aA.VirtualAddress != aB.VirtualAddress ) {
						MX_RESULT & rRes = Add( MX_S_WARNING, _DEC_WS_A4253A20_The_same_file_bytes_are_mapped_at_two_addresses, MX_PG_SECTIONS );
						Fill( rRes, SectionName( I ) + _DEC_WS_FCCF203E__and_ + SectionName( J ), SectionField( J, 20 ), 4, _DEC_WS_F5BA341E_Both_start_at_file_offset_ + H8( aA.PointerToRawData ), _DEC_WS_0C5FAE28_One_address_per_file_byte,
							_DEC_WS_65751CA7_A_file_offset_maps_to_more_than_one_RVA__so_converting_an_offset_to_an_address_is_ambiguous_, _DEC_WS_14879697_Inspect_both_sections_ );
						rRes.ui64Target = J;
					}
				}
			}
			End( _DEC_WS_360027D6_Every_file_offset_maps_to_at_most_one_address, MX_PG_SECTIONS );
		}
	}

}	// namespace mx
