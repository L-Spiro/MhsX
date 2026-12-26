#include "MXPeCoff.h"

#include "../Strings/MXStringDecoder.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"

#include <algorithm>
#include <cstring>
#include <ctime>

namespace mx {

	namespace {

		uint16_t														Rd16( const uint8_t * _pui8Data ) { return uint16_t( _pui8Data[0] | (_pui8Data[1] << 8) ); }

		uint32_t														Rd32( const uint8_t * _pui8Data ) { return uint32_t( _pui8Data[0] ) | (uint32_t( _pui8Data[1] ) << 8) | (uint32_t( _pui8Data[2] ) << 16) | (uint32_t( _pui8Data[3] ) << 24); }

		std::string														FixedName( const uint8_t * _pui8Data, size_t _sLen ) {
			std::string sRet;
			for ( size_t I = 0; I < _sLen && _pui8Data[I]; ++I ) { sRet.push_back( char( _pui8Data[I] ) ); }
			return sRet;
		}

	}	// namespace

	// == Functions.
	/**
	 * Decodes the COFF data of a PE file.
	 *
	 * \param _poPe The PE file.
	 * \return Returns true if the header was read (the symbol table may still be absent or damaged).
	 **/
	bool CPeCoff::Load( const CPeObject &_poPe ) {
		m_ui64SymbolTable = _poPe.CoffHeader().PointerToSymbolTable;
		m_ui32DeclaredSymbols = _poPe.CoffHeader().NumberOfSymbols;
		m_ui32RecordsRead = 0;
		m_ui64StringTable = 0;
		m_ui32StringTableSize = 0;
		m_vStringTable.clear();
		m_vSymbols.clear();
		m_vStrings.clear();
		m_vSectionNames.clear();
		m_vRelocations.clear();
		m_vLines.clear();
		m_vFindings.clear();
		std::fill( std::begin( m_sKindCounts ), std::end( m_sKindCounts ), size_t( 0 ) );
		try {
			ReadSymbols( _poPe );
			const auto & vSects = _poPe.Sections();
			for ( size_t I = 0; I < vSects.size(); ++I ) {
				MX_SECTION_NAME snName;
				snName.sRaw = FixedName( vSects[I].Name, 8 );
				snName.sResolved = snName.sRaw;
				if ( snName.sRaw.size() > 1 && snName.sRaw[0] == '/' ) {
					snName.bLong = true;
					uint64_t ui64Off = 0;
					bool bDigits = true;
					for ( size_t C = 1; C < snName.sRaw.size(); ++C ) {
						if ( snName.sRaw[C] < '0' || snName.sRaw[C] > '9' ) {
							bDigits = false;
							break;
						}
						ui64Off = ui64Off * 10 + uint64_t( snName.sRaw[C] - '0' );
					}
					snName.ui32StringOffset = uint32_t( std::min<uint64_t>( ui64Off, 0xFFFFFFFF ) );
					std::string sLong;
					snName.bValid = bDigits && ui64Off <= 0xFFFFFFFF && StringAt( snName.ui32StringOffset, sLong );
					if ( snName.bValid ) { snName.sResolved = sLong; }
				}
				m_vSectionNames.push_back( snName );
			}
			ReadStrings();
			ReadSectionData( _poPe );
			CheckHeader( _poPe );
		}
		catch ( ... ) {
			Add( MX_SV_ERROR, _DEC_WS_F1CDFD0F_The_COFF_data_could_not_be_decoded_completely__out_of_memory__ );
		}
		return true;
	}

	/**
	 * Finds the symbol whose record contains a table index.
	 *
	 * \param _ui32Index The table index (a symbol or one of its auxiliary records).
	 * \return Returns the position in Symbols(), or SIZE_MAX.
	 **/
	size_t CPeCoff::FindByIndex( uint32_t _ui32Index ) const {
		auto aIt = std::upper_bound( m_vSymbols.begin(), m_vSymbols.end(), _ui32Index, []( uint32_t _ui32V, const MX_SYMBOL &_sS ) { return _ui32V < _sS.ui32Index; } );
		if ( aIt == m_vSymbols.begin() ) { return SIZE_MAX; }
		--aIt;
		if ( _ui32Index - aIt->ui32Index > aIt->ui8NumAux ) { return SIZE_MAX; }
		return size_t( aIt - m_vSymbols.begin() );
	}

	/**
	 * Gets the characteristics flags.
	 *
	 * \return Returns the 16 flags.
	 **/
	std::vector<CPeCoff::MX_FLAG> CPeCoff::Flags() {
		return {
			{ 0x0001, _DEC_WS_A8CF4CB1_IMAGE_FILE_RELOCS_STRIPPED, _DEC_WS_1DEA1830_Base_relocations_were_removed__the_image_can_load_only_at_its_preferred_base_, false },
			{ 0x0002, _DEC_WS_8CE929D7_IMAGE_FILE_EXECUTABLE_IMAGE, _DEC_WS_5C6A938D_The_file_is_a_valid__linked_image___The_loader_rejects_images_without_it_, false },
			{ 0x0004, _DEC_WS_4ACFE92C_IMAGE_FILE_LINE_NUMS_STRIPPED, _DEC_WS_4E87F16E_COFF_line_numbers_were_removed__deprecated__should_be_0__, true },
			{ 0x0008, _DEC_WS_36012C69_IMAGE_FILE_LOCAL_SYMS_STRIPPED, _DEC_WS_7426E504_COFF_local_symbols_were_removed__deprecated__should_be_0__, true },
			{ 0x0010, _DEC_WS_26E1BF84_IMAGE_FILE_AGGRESSIVE_WS_TRIM, _DEC_WS_36FEF5A6_Aggressively_trim_the_working_set__obsolete_since_Windows_2000__must_be_0__, true },
			{ 0x0020, _DEC_WS_CA4B53ED_IMAGE_FILE_LARGE_ADDRESS_AWARE, _DEC_WS_667020C6_The_program_can_handle_addresses_above_2_GB_, false },
			{ 0x0040, _DEC_WS_EB3F9D12_Reserved__0x0040_, _DEC_WS_DF9A58F9_Reserved_for_future_use__should_be_0_, true },
			{ 0x0080, _DEC_WS_9D6947D9_IMAGE_FILE_BYTES_REVERSED_LO, _DEC_WS_5E192380_Little_endian_byte_order__deprecated__should_be_0__, true },
			{ 0x0100, _DEC_WS_38AEDDBB_IMAGE_FILE_32BIT_MACHINE, _DEC_WS_3C5FF63E_The_machine_is_based_on_a_32_bit_word_architecture_, false },
			{ 0x0200, _DEC_WS_4DFC5FF2_IMAGE_FILE_DEBUG_STRIPPED, _DEC_WS_EADD1EA7_Debugging_information_was_removed_from_the_image_, false },
			{ 0x0400, _DEC_WS_550884A0_IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP, _DEC_WS_13938CCC_If_the_image_is_on_removable_media__copy_it_to_the_swap_file_and_run_it_from_there_, false },
			{ 0x0800, _DEC_WS_6A707443_IMAGE_FILE_NET_RUN_FROM_SWAP, _DEC_WS_F0B1718D_If_the_image_is_on_a_network_drive__copy_it_to_the_swap_file_and_run_it_from_there_, false },
			{ 0x1000, _DEC_WS_337193FA_IMAGE_FILE_SYSTEM, _DEC_WS_DA1E4158_The_image_is_a_system_file__such_as_a_driver___not_a_user_program_, false },
			{ 0x2000, _DEC_WS_548BE4A7_IMAGE_FILE_DLL, _DEC_WS_1BB5B52D_The_image_is_a_dynamic_link_library_, false },
			{ 0x4000, _DEC_WS_C072A113_IMAGE_FILE_UP_SYSTEM_ONLY, _DEC_WS_C69DEFC0_The_file_should_run_only_on_a_uniprocessor_machine_, false },
			{ 0x8000, _DEC_WS_106627E8_IMAGE_FILE_BYTES_REVERSED_HI, _DEC_WS_CE8C7CAF_Big_endian_byte_order__deprecated__should_be_0__, true },
		};
	}

	/**
	 * Gets the name of a storage class.
	 *
	 * \param _ui8Class The class.
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::StorageClassName( uint8_t _ui8Class ) {
		switch ( _ui8Class ) {
			case 0xFF : { return _DEC_WS_85161B51_END_OF_FUNCTION; }
			case 0 : { return _DEC_WS_135E11FB_NULL; }
			case 1 : { return _DEC_WS_3DA24AFF_AUTOMATIC; }
			case 2 : { return _DEC_WS_9E613DF4_EXTERNAL; }
			case 3 : { return _DEC_WS_7038EFA3_STATIC; }
			case 4 : { return _DEC_WS_99CADC58_REGISTER; }
			case 5 : { return _DEC_WS_99EEA987_EXTERNAL_DEF; }
			case 6 : { return _DEC_WS_F9F39258_LABEL; }
			case 7 : { return _DEC_WS_6C29A525_UNDEFINED_LABEL; }
			case 8 : { return _DEC_WS_1980CF63_MEMBER_OF_STRUCT; }
			case 9 : { return _DEC_WS_CB22A746_ARGUMENT; }
			case 10 : { return _DEC_WS_45A755CA_STRUCT_TAG; }
			case 11 : { return _DEC_WS_8D98EA48_MEMBER_OF_UNION; }
			case 12 : { return _DEC_WS_D3849D9C_UNION_TAG; }
			case 13 : { return _DEC_WS_90423289_TYPE_DEFINITION; }
			case 14 : { return _DEC_WS_5E193815_UNDEFINED_STATIC; }
			case 15 : { return _DEC_WS_154A2B97_ENUM_TAG; }
			case 16 : { return _DEC_WS_C7EDA699_MEMBER_OF_ENUM; }
			case 17 : { return _DEC_WS_9E7CC77A_REGISTER_PARAM; }
			case 18 : { return _DEC_WS_607EE19A_BIT_FIELD; }
			case 100 : { return _DEC_WS_744F5592_BLOCK; }
			case 101 : { return _DEC_WS_0C9D8A71_FUNCTION; }
			case 102 : { return _DEC_WS_98E69895_END_OF_STRUCT; }
			case 103 : { return _DEC_WS_BA0ADBA4_FILE; }
			case 104 : { return _DEC_WS_123684F5_SECTION; }
			case 105 : { return _DEC_WS_F479E109_WEAK_EXTERNAL; }
			case 107 : { return _DEC_WS_58F72AE4_CLR_TOKEN; }
			default : { return _DEC_WS_AF10C6E0_Unknown__ + std::to_wstring( _ui8Class ) + _DEC_WS_90B077E1__; }
		}
	}

	/**
	 * Gets the description of a symbol type.
	 *
	 * \param _ui16Type The type.
	 * \return Returns the base type and its derivation.
	 **/
	std::wstring CPeCoff::TypeName( uint16_t _ui16Type ) {
		const std::wstring wsBase[16] = { _DEC_WS_135E11FB_NULL, _DEC_WS_E4EE345A_VOID, _DEC_WS_BA6BBA2B_CHAR, _DEC_WS_787C5212_SHORT, _DEC_WS_82F6983B_INT, _DEC_WS_0D0244DC_LONG, _DEC_WS_3EF19C25_FLOAT, _DEC_WS_2A1F3569_DOUBLE, _DEC_WS_4A6A10A8_STRUCT, _DEC_WS_D4D411BA_UNION,
			_DEC_WS_382B43E5_ENUM, _DEC_WS_F6542154_MOE, _DEC_WS_AB5577DA_BYTE, _DEC_WS_F56498A5_WORD, _DEC_WS_A02061A5_UINT, _DEC_WS_BF714E2D_DWORD };
		std::wstring wsRet;
		switch ( (_ui16Type >> 4) & 3 ) {
			case 1 : { wsRet = _DEC_WS_EFB9572F_Pointer_to_; break; }
			case 2 : { wsRet = _DEC_WS_C28EAA5F_Function_returning_; break; }
			case 3 : { wsRet = _DEC_WS_6678C58E_Array_of_; break; }
			default : {}
		}
		wsRet += wsBase[_ui16Type & 0xF];
		if ( _ui16Type == 0x20 ) { wsRet = _DEC_WS_33D8746B_Function; }
		if ( _ui16Type > 0x3F ) { wsRet += _DEC_WS_E1E89EA7___ + CPeFormat::Hex( _ui16Type, 4 ) + _DEC_WS_90B077E1__; }
		return wsRet;
	}

	/**
	 * Gets the description of a section number.
	 *
	 * \param _i16Section The section number.
	 * \return Returns UNDEFINED, ABSOLUTE, DEBUG, or the number.
	 **/
	std::wstring CPeCoff::SectionNumberName( int16_t _i16Section ) {
		switch ( _i16Section ) {
			case 0 : { return _DEC_WS_BA1E2EA0_UNDEFINED; }
			case -1 : { return _DEC_WS_60ECEA1A_ABSOLUTE; }
			case -2 : { return _DEC_WS_9BF18517_DEBUG; }
			default : { return std::to_wstring( _i16Section ); }
		}
	}

	/**
	 * Gets the name of a relocation type.
	 *
	 * \param _ui16Machine The machine.
	 * \param _ui16Type The type.
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::RelocationTypeName( uint16_t _ui16Machine, uint16_t _ui16Type ) {
		switch ( _ui16Machine ) {
			case 0x014C : {
				switch ( _ui16Type ) {
					case 0x00 : { return _DEC_WS_482331FC_IMAGE_REL_I386_ABSOLUTE; }
					case 0x01 : { return _DEC_WS_9E87B42A_IMAGE_REL_I386_DIR16; }
					case 0x02 : { return _DEC_WS_2D49E7CA_IMAGE_REL_I386_REL16; }
					case 0x06 : { return _DEC_WS_ABDC12B1_IMAGE_REL_I386_DIR32; }
					case 0x07 : { return _DEC_WS_B99615A5_IMAGE_REL_I386_DIR32NB; }
					case 0x09 : { return _DEC_WS_1B11E582_IMAGE_REL_I386_SEG12; }
					case 0x0A : { return _DEC_WS_DF55FCCD_IMAGE_REL_I386_SECTION; }
					case 0x0B : { return _DEC_WS_0B481CC0_IMAGE_REL_I386_SECREL; }
					case 0x0C : { return _DEC_WS_DD76A177_IMAGE_REL_I386_TOKEN; }
					case 0x0D : { return _DEC_WS_F1D0C02E_IMAGE_REL_I386_SECREL7; }
					case 0x14 : { return _DEC_WS_18124151_IMAGE_REL_I386_REL32; }
					default : {}
				}
				break;
			}
			case 0x8664 : {
				switch ( _ui16Type ) {
					case 0x00 : { return _DEC_WS_7C617A1C_IMAGE_REL_AMD64_ABSOLUTE; }
					case 0x01 : { return _DEC_WS_F4AF9FDC_IMAGE_REL_AMD64_ADDR64; }
					case 0x02 : { return _DEC_WS_60BBCEAC_IMAGE_REL_AMD64_ADDR32; }
					case 0x03 : { return _DEC_WS_C99F2C21_IMAGE_REL_AMD64_ADDR32NB; }
					case 0x04 : { return _DEC_WS_9E24B874_IMAGE_REL_AMD64_REL32; }
					case 0x05 : { return _DEC_WS_A3CD4A36_IMAGE_REL_AMD64_REL32_1; }
					case 0x06 : { return _DEC_WS_3AC41B8C_IMAGE_REL_AMD64_REL32_2; }
					case 0x07 : { return _DEC_WS_4DC32B1A_IMAGE_REL_AMD64_REL32_3; }
					case 0x08 : { return _DEC_WS_D3A7BEB9_IMAGE_REL_AMD64_REL32_4; }
					case 0x09 : { return _DEC_WS_A4A08E2F_IMAGE_REL_AMD64_REL32_5; }
					case 0x0A : { return _DEC_WS_F3C7E0A4_IMAGE_REL_AMD64_SECTION; }
					case 0x0B : { return _DEC_WS_40CAFE7E_IMAGE_REL_AMD64_SECREL; }
					case 0x0C : { return _DEC_WS_DD42DC47_IMAGE_REL_AMD64_SECREL7; }
					case 0x0D : { return _DEC_WS_5B405852_IMAGE_REL_AMD64_TOKEN; }
					case 0x0E : { return _DEC_WS_6F01E601_IMAGE_REL_AMD64_SREL32; }
					case 0x0F : { return _DEC_WS_A58562CF_IMAGE_REL_AMD64_PAIR; }
					case 0x10 : { return _DEC_WS_B9B956B5_IMAGE_REL_AMD64_SSPAN32; }
					default : {}
				}
				break;
			}
			case 0xAA64 : {
				switch ( _ui16Type ) {
					case 0x00 : { return _DEC_WS_72BF3362_IMAGE_REL_ARM64_ABSOLUTE; }
					case 0x01 : { return _DEC_WS_A1A0D56B_IMAGE_REL_ARM64_ADDR32; }
					case 0x02 : { return _DEC_WS_C741655F_IMAGE_REL_ARM64_ADDR32NB; }
					case 0x03 : { return _DEC_WS_5EA6EEBD_IMAGE_REL_ARM64_BRANCH26; }
					case 0x04 : { return _DEC_WS_9812943B_IMAGE_REL_ARM64_PAGEBASE_REL21; }
					case 0x05 : { return _DEC_WS_6430B4B1_IMAGE_REL_ARM64_REL21; }
					case 0x06 : { return _DEC_WS_275D0D60_IMAGE_REL_ARM64_PAGEOFFSET_12A; }
					case 0x07 : { return _DEC_WS_59EC71DD_IMAGE_REL_ARM64_PAGEOFFSET_12L; }
					case 0x08 : { return _DEC_WS_81D1E5B9_IMAGE_REL_ARM64_SECREL; }
					case 0x09 : { return _DEC_WS_6704D991_IMAGE_REL_ARM64_SECREL_LOW12A; }
					case 0x0A : { return _DEC_WS_06231276_IMAGE_REL_ARM64_SECREL_HIGH12A; }
					case 0x0B : { return _DEC_WS_19B5A52C_IMAGE_REL_ARM64_SECREL_LOW12L; }
					case 0x0C : { return _DEC_WS_2146346C_IMAGE_REL_ARM64_TOKEN; }
					case 0x0D : { return _DEC_WS_F606ACAC_IMAGE_REL_ARM64_SECTION; }
					case 0x0E : { return _DEC_WS_35B4841B_IMAGE_REL_ARM64_ADDR64; }
					case 0x0F : { return _DEC_WS_E534A0EF_IMAGE_REL_ARM64_BRANCH19; }
					case 0x10 : { return _DEC_WS_9B85DC52_IMAGE_REL_ARM64_BRANCH14; }
					case 0x11 : { return _DEC_WS_E422D44A_IMAGE_REL_ARM64_REL32; }
					default : {}
				}
				break;
			}
			case 0x01C0 : {}				MX_FALLTHROUGH
			case 0x01C2 : {}				MX_FALLTHROUGH
			case 0x01C4 : {
				switch ( _ui16Type ) {
					case 0x00 : { return _DEC_WS_AE31357A_IMAGE_REL_ARM_ABSOLUTE; }
					case 0x01 : { return _DEC_WS_C23BEA56_IMAGE_REL_ARM_ADDR32; }
					case 0x02 : { return _DEC_WS_1BCF6347_IMAGE_REL_ARM_ADDR32NB; }
					case 0x03 : { return _DEC_WS_6C268989_IMAGE_REL_ARM_BRANCH24; }
					case 0x04 : { return _DEC_WS_37612EC5_IMAGE_REL_ARM_BRANCH11; }
					case 0x0A : { return _DEC_WS_79713057_IMAGE_REL_ARM_REL32; }
					case 0x0E : { return _DEC_WS_AE0D7B82_IMAGE_REL_ARM_SECTION; }
					case 0x0F : { return _DEC_WS_E24ADA84_IMAGE_REL_ARM_SECREL; }
					case 0x10 : { return _DEC_WS_E5CDF6C6_IMAGE_REL_ARM_MOV32; }
					case 0x11 : { return _DEC_WS_FE29E3CD_IMAGE_REL_THUMB_MOV32; }
					case 0x14 : { return _DEC_WS_F7CC621F_IMAGE_REL_THUMB_BRANCH20; }
					case 0x15 : { return _DEC_WS_F0A1A606_IMAGE_REL_THUMB_BRANCH24; }
					case 0x16 : { return _DEC_WS_0A4EF72F_IMAGE_REL_THUMB_BLX23; }
					case 0x17 : { return _DEC_WS_482046C1_IMAGE_REL_ARM_PAIR; }
					default : {}
				}
				break;
			}
			default : {}
		}
		return _DEC_WS_6A93A67A_Type_ + CPeFormat::Hex( _ui16Type, 4 );
	}

	/**
	 * Gets the name of an auxiliary-record format.
	 *
	 * \param _ui8Kind The format (MX_AUX_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::AuxKindName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_AK_FUNCTION : { return _DEC_WS_4E6BFAB4_Function_definition; }
			case MX_AK_BF_EF : { return _DEC_WS_DF4FD069__bf__ef_record; }
			case MX_AK_WEAK : { return _DEC_WS_CCA026BE_Weak_external; }
			case MX_AK_FILE : { return _DEC_WS_2EACE3D5_File_name; }
			case MX_AK_SECTION : { return _DEC_WS_C51C0B02_Section_definition; }
			case MX_AK_CLR : { return _DEC_WS_86812C19_CLR_token_definition; }
			default : { return _DEC_WS_0CEED669_Unknown_format; }
		}
	}

	/**
	 * Gets the name of a symbol kind.
	 *
	 * \param _ui8Kind The kind (MX_SYMBOL_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::SymbolKindName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_SK_FUNCTION : { return _DEC_WS_33D8746B_Function; }
			case MX_SK_DATA : { return _DEC_WS_F010AFA4_External_data; }
			case MX_SK_STATIC : { return _DEC_WS_4A269BBE_Static___label; }
			case MX_SK_SECTION : { return _DEC_WS_E2CE4373_Section; }
			case MX_SK_FILE : { return _DEC_WS_2CAD992E_File; }
			case MX_SK_UNDEFINED : { return _DEC_WS_F0228751_Undefined___weak; }
			case MX_SK_ABSOLUTE : { return _DEC_WS_5FA91400_Absolute; }
			case MX_SK_DEBUG : { return _DEC_WS_AD6468A3_Debug; }
			default : { return _DEC_WS_18991A24_Other; }
		}
	}

	/**
	 * Gets the name of a COMDAT selection.
	 *
	 * \param _ui8Selection The selection.
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::SelectionName( uint8_t _ui8Selection ) {
		switch ( _ui8Selection ) {
			case 0 : { return _DEC_WS_DA366B13_None__not_a_COMDAT_; }
			case 1 : { return _DEC_WS_9E5B7B87_NODUPLICATES; }
			case 2 : { return _DEC_WS_F254B53E_ANY; }
			case 3 : { return _DEC_WS_68FA6AD0_SAME_SIZE; }
			case 4 : { return _DEC_WS_69CF9799_EXACT_MATCH; }
			case 5 : { return _DEC_WS_7C54C3B4_ASSOCIATIVE; }
			case 6 : { return _DEC_WS_151231C4_LARGEST; }
			default : { return _DEC_WS_AF10C6E0_Unknown__ + std::to_wstring( _ui8Selection ) + _DEC_WS_90B077E1__; }
		}
	}

	/**
	 * Gets the name of a weak-external search kind.
	 *
	 * \param _ui32Characteristics The kind.
	 * \return Returns the name.
	 **/
	std::wstring CPeCoff::WeakSearchName( uint32_t _ui32Characteristics ) {
		switch ( _ui32Characteristics ) {
			case 1 : { return _DEC_WS_C71B97EB_SEARCH_NOLIBRARY; }
			case 2 : { return _DEC_WS_3E0F6F4D_SEARCH_LIBRARY; }
			case 3 : { return _DEC_WS_47C7E45B_SEARCH_ALIAS; }
			case 4 : { return _DEC_WS_6603D82B_ANTI_DEPENDENCY; }
			default : { return _DEC_WS_AF10C6E0_Unknown__ + std::to_wstring( _ui32Characteristics ) + _DEC_WS_90B077E1__; }
		}
	}

	/**
	 * Converts ASCII or UTF-8 text to a wide string.
	 *
	 * \param _sText The text.
	 * \return Returns the wide string.
	 **/
	std::wstring CPeCoff::Wide( const std::string &_sText ) {
		std::wstring wsRet;
		wsRet.reserve( _sText.size() );
		for ( size_t I = 0; I < _sText.size(); ) {
			const uint8_t ui8C = uint8_t( _sText[I] );
			uint32_t ui32Cp = 0xFFFD;
			size_t sLen = 1;
			if ( ui8C < 0x80 ) { ui32Cp = ui8C; }
			else if ( (ui8C & 0xE0) == 0xC0 && I + 1 < _sText.size() && (uint8_t( _sText[I+1] ) & 0xC0) == 0x80 ) {
				ui32Cp = ((ui8C & 0x1F) << 6) | (uint8_t( _sText[I+1] ) & 0x3F);
				sLen = 2;
			}
			else if ( (ui8C & 0xF0) == 0xE0 && I + 2 < _sText.size() && (uint8_t( _sText[I+1] ) & 0xC0) == 0x80 && (uint8_t( _sText[I+2] ) & 0xC0) == 0x80 ) {
				ui32Cp = ((ui8C & 0x0F) << 12) | ((uint8_t( _sText[I+1] ) & 0x3F) << 6) | (uint8_t( _sText[I+2] ) & 0x3F);
				sLen = 3;
			}
			if ( ui32Cp < 0x20 || (ui32Cp >= 0xD800 && ui32Cp < 0xE000) ) { ui32Cp = 0xFFFD; }
			wsRet.push_back( wchar_t( ui32Cp ) );
			I += sLen;
		}
		return wsRet;
	}

	/**
	 * Reads the symbol table and the string table.
	 *
	 * \param _poPe The PE file.
	 **/
	void CPeCoff::ReadSymbols( const CPeObject &_poPe ) {
		const uint64_t ui64File = _poPe.FileSize();
		if ( !m_ui64SymbolTable && !m_ui32DeclaredSymbols ) { return; }
		if ( !m_ui64SymbolTable || !m_ui32DeclaredSymbols ) {
			Add( MX_SV_WARNING, m_ui64SymbolTable ? _DEC_WS_D23C6CEA_PointerToSymbolTable_is_set_but_NumberOfSymbols_is_0_ : _DEC_WS_A7E988C6_NumberOfSymbols_is_set_but_PointerToSymbolTable_is_0_,
				true, uint64_t( _poPe.CoffHeaderOffset() ) + 12, 8 );
			return;
		}
		if ( m_ui64SymbolTable >= ui64File ) {
			Add( MX_SV_ERROR, _DEC_WS_39FF141B_The_symbol_table_starts_past_the_end_of_the_file_, true, uint64_t( _poPe.CoffHeaderOffset() ) + 12, 4 );
			return;
		}
		const uint64_t ui64Avail = (ui64File - m_ui64SymbolTable) / 18;
		const uint64_t ui64Want = std::min<uint64_t>( m_ui32DeclaredSymbols, 4000000 );
		m_ui32RecordsRead = uint32_t( std::min( ui64Avail, ui64Want ) );
		if ( m_ui32RecordsRead < m_ui32DeclaredSymbols ) {
			Add( m_ui32RecordsRead < ui64Avail ? MX_SV_WARNING : MX_SV_ERROR, m_ui32RecordsRead < ui64Avail ? _DEC_WS_53C4C3B5_The_symbol_table_is_very_large__only_the_first_4_000_000_records_were_read_ :
				(_DEC_WS_6DAD227E_The_symbol_table_is_truncated__ + std::wstring( CPeFormat::Dec( m_ui32DeclaredSymbols ) ) + _DEC_WS_7B99F1E3__records_are_declared_but_only_ +
				std::wstring( CPeFormat::Dec( m_ui32RecordsRead ) ) + _DEC_WS_A4C73FDA__fit_in_the_file_), true, m_ui64SymbolTable, uint64_t( m_ui32RecordsRead ) * 18 );
		}
		std::vector<uint8_t> vTable( size_t( m_ui32RecordsRead ) * 18 );
		if ( vTable.size() && !_poPe.ReadFileBytes( m_ui64SymbolTable, vTable.data(), uint32_t( vTable.size() ) ) ) {
			Add( MX_SV_ERROR, _DEC_WS_AA90B67D_The_symbol_table_could_not_be_read_, true, m_ui64SymbolTable, vTable.size() );
			return;
		}
		const uint64_t ui64Strings = m_ui64SymbolTable + uint64_t( m_ui32DeclaredSymbols ) * 18;
		if ( m_ui32RecordsRead == m_ui32DeclaredSymbols ) {
			if ( ui64Strings + 4 <= ui64File ) {
				uint8_t ui8Size[4] = {};
				if ( _poPe.ReadFileBytes( ui64Strings, ui8Size, 4 ) ) {
					m_ui64StringTable = ui64Strings;
					m_ui32StringTableSize = Rd32( ui8Size );
					uint64_t ui64Size = m_ui32StringTableSize;
					if ( ui64Size < 4 ) {
						if ( ui64Size ) { Add( MX_SV_WARNING, _DEC_WS_08871779_The_string_table_s_size_is_smaller_than_its_own_size_field_, true, ui64Strings, 4 ); }
						ui64Size = 4;
					}
					if ( ui64Strings + ui64Size > ui64File ) {
						Add( MX_SV_ERROR, _DEC_WS_404351F2_The_string_table_is_truncated__its_size_is_ + std::wstring( CPeFormat::Dec( m_ui32StringTableSize ) ) + _DEC_WS_7A4FC530__bytes_but_only_ +
							std::wstring( CPeFormat::Dec( ui64File - ui64Strings ) ) + _DEC_WS_71CED3F5__remain_in_the_file_, true, ui64Strings, 4 );
						ui64Size = ui64File - ui64Strings;
					}
					ui64Size = std::min<uint64_t>( ui64Size, 256ULL * 1024 * 1024 );
					m_vStringTable.resize( size_t( ui64Size ) );
					if ( !_poPe.ReadFileBytes( ui64Strings, m_vStringTable.data(), uint32_t( m_vStringTable.size() ) ) ) { m_vStringTable.clear(); }
				}
			}
			else {
				Add( MX_SV_WARNING, _DEC_WS_26E44041_The_string_table_that_must_follow_the_symbol_table_is_missing_, true, m_ui64SymbolTable, uint64_t( m_ui32RecordsRead ) * 18 );
			}
		}
		const uint16_t ui16Sections = uint16_t( std::min<size_t>( _poPe.Sections().size(), 0xFFFF ) );
		size_t sBadNames = 0, sBadSections = 0, sAuxPast = 0;
		uint64_t ui64FirstBadName = 0, ui64FirstBadSection = 0;
		for ( uint32_t I = 0; I < m_ui32RecordsRead; ) {
			const uint8_t * pui8R = vTable.data() + size_t( I ) * 18;
			MX_SYMBOL sSym;
			sSym.ui32Index = I;
			sSym.ui64Offset = m_ui64SymbolTable + uint64_t( I ) * 18;
			if ( Rd32( pui8R ) == 0 ) {
				sSym.bLongName = true;
				sSym.ui32StringOffset = Rd32( pui8R + 4 );
				sSym.bNameValid = StringAt( sSym.ui32StringOffset, sSym.sRawName );
				if ( !sSym.bNameValid ) {
					if ( !sBadNames++ ) { ui64FirstBadName = sSym.ui64Offset; }
					sSym.sRawName.clear();
				}
			}
			else { sSym.sRawName = FixedName( pui8R, 8 ); }
			sSym.sName = sSym.sRawName;
			sSym.ui32Value = Rd32( pui8R + 8 );
			sSym.i16Section = int16_t( Rd16( pui8R + 12 ) );
			sSym.ui16Type = Rd16( pui8R + 14 );
			sSym.ui8Class = pui8R[16];
			sSym.ui8NumAux = pui8R[17];
			const uint32_t ui32AuxAvail = m_ui32RecordsRead - I - 1;
			if ( sSym.ui8NumAux > ui32AuxAvail ) { ++sAuxPast; }
			const uint32_t ui32Aux = std::min<uint32_t>( sSym.ui8NumAux, ui32AuxAvail );
			uint8_t ui8Kind = MX_AK_UNKNOWN;
			const bool bFunctionType = ((sSym.ui16Type >> 4) & 3) == 2;
			if ( sSym.ui8Class == MX_SC_FILE ) { ui8Kind = MX_AK_FILE; }
			else if ( sSym.ui8Class == MX_SC_FUNCTION ) { ui8Kind = MX_AK_BF_EF; }
			else if ( sSym.ui8Class == MX_SC_WEAK_EXTERNAL ) { ui8Kind = MX_AK_WEAK; }
			else if ( sSym.ui8Class == MX_SC_CLR_TOKEN ) { ui8Kind = MX_AK_CLR; }
			else if ( (sSym.ui8Class == MX_SC_EXTERNAL || sSym.ui8Class == MX_SC_STATIC) && bFunctionType ) { ui8Kind = MX_AK_FUNCTION; }
			else if ( sSym.ui8Class == MX_SC_STATIC && sSym.i16Section > 0 && sSym.ui16Type == 0 ) { ui8Kind = MX_AK_SECTION; }
			std::string sFile;
			for ( uint32_t A = 0; A < ui32Aux; ++A ) {
				const uint8_t * pui8A = pui8R + size_t( A + 1 ) * 18;
				MX_AUX aAux;
				aAux.ui8Kind = ui8Kind;
				aAux.ui64Offset = sSym.ui64Offset + uint64_t( A + 1 ) * 18;
				std::memcpy( aAux.ui8Raw, pui8A, 18 );
				switch ( ui8Kind ) {
					case MX_AK_FUNCTION : {
						aAux.ui32TagIndex = Rd32( pui8A );
						aAux.ui32TotalSize = Rd32( pui8A + 4 );
						aAux.ui32PointerToLinenumber = Rd32( pui8A + 8 );
						aAux.ui32PointerToNextFunction = Rd32( pui8A + 12 );
						break;
					}
					case MX_AK_BF_EF : {
						aAux.ui16Linenumber = Rd16( pui8A + 4 );
						aAux.ui32PointerToNextFunction = Rd32( pui8A + 12 );
						break;
					}
					case MX_AK_WEAK : {
						aAux.ui32TagIndex = Rd32( pui8A );
						aAux.ui32Characteristics = Rd32( pui8A + 4 );
						break;
					}
					case MX_AK_FILE : {
						for ( size_t C = 0; C < 18; ++C ) { sFile.push_back( char( pui8A[C] ) ); }
						break;
					}
					case MX_AK_SECTION : {
						aAux.ui32Length = Rd32( pui8A );
						aAux.ui16NumberOfRelocations = Rd16( pui8A + 4 );
						aAux.ui16NumberOfLinenumbers = Rd16( pui8A + 6 );
						aAux.ui32CheckSum = Rd32( pui8A + 8 );
						aAux.ui16Number = Rd16( pui8A + 12 );
						aAux.ui8Selection = pui8A[14];
						break;
					}
					case MX_AK_CLR : {
						aAux.ui32ClrIndex = Rd32( pui8A + 4 );
						break;
					}
					default : {}
				}
				sSym.vAux.push_back( aAux );
			}
			if ( ui8Kind == MX_AK_FILE && sFile.size() >= 18 ) {
				const uint8_t * pui8First = pui8R + 18;
				std::string sLong;
				if ( Rd32( pui8First ) == 0 && Rd32( pui8First + 4 ) && StringAt( Rd32( pui8First + 4 ), sLong ) ) {
					sSym.sName = sLong;
					sSym.bLongName = true;
					sSym.ui32StringOffset = Rd32( pui8First + 4 );
				}
				else {
					const size_t sNul = sFile.find( '\0' );
					sSym.sName = sNul == std::string::npos ? sFile : sFile.substr( 0, sNul );
				}
			}
			if ( sSym.i16Section > int16_t( ui16Sections ) || sSym.i16Section < -2 ) {
				if ( !sBadSections++ ) { ui64FirstBadSection = sSym.ui64Offset + 12; }
			}
			if ( sSym.ui8Class == MX_SC_FILE ) { sSym.ui8Kind = MX_SK_FILE; }
			else if ( sSym.i16Section == -2 ) { sSym.ui8Kind = MX_SK_DEBUG; }
			else if ( sSym.i16Section == -1 ) { sSym.ui8Kind = MX_SK_ABSOLUTE; }
			else if ( sSym.i16Section == 0 ) { sSym.ui8Kind = (sSym.ui8Class == MX_SC_EXTERNAL || sSym.ui8Class == MX_SC_WEAK_EXTERNAL) ? uint8_t( MX_SK_UNDEFINED ) : uint8_t( MX_SK_OTHER ); }
			else if ( ui8Kind == MX_AK_SECTION && sSym.vAux.size() ) { sSym.ui8Kind = MX_SK_SECTION; }
			else if ( bFunctionType && (sSym.ui8Class == MX_SC_EXTERNAL || sSym.ui8Class == MX_SC_STATIC) ) { sSym.ui8Kind = MX_SK_FUNCTION; }
			else if ( sSym.ui8Class == MX_SC_EXTERNAL ) { sSym.ui8Kind = MX_SK_DATA; }
			else if ( sSym.ui8Class == MX_SC_STATIC || sSym.ui8Class == MX_SC_LABEL ) { sSym.ui8Kind = MX_SK_STATIC; }
			else { sSym.ui8Kind = MX_SK_OTHER; }
			if ( sSym.i16Section > 0 && sSym.i16Section <= int16_t( ui16Sections ) && sSym.ui8Class != MX_SC_FILE &&
				(sSym.ui8Class == MX_SC_EXTERNAL || sSym.ui8Class == MX_SC_STATIC || sSym.ui8Class == MX_SC_LABEL || sSym.ui8Class == MX_SC_FUNCTION || sSym.ui8Class == MX_SC_WEAK_EXTERNAL) ) {
				const uint64_t ui64Rva = uint64_t( _poPe.Sections()[size_t( sSym.i16Section - 1 )].VirtualAddress ) + sSym.ui32Value;
				if ( ui64Rva <= 0xFFFFFFFFULL ) {
					sSym.bRva = true;
					sSym.ui32Rva = uint32_t( ui64Rva );
					sSym.bFileOffset = _poPe.RvaToFileOffset( ui64Rva, sSym.ui64FileOffset );
				}
			}
			++m_sKindCounts[sSym.ui8Kind];
			I += 1 + ui32Aux;
			m_vSymbols.push_back( std::move( sSym ) );
			if ( ui32Aux < pui8R[17] ) { break; }
		}
		if ( sBadNames ) {
			Add( MX_SV_WARNING, std::wstring( CPeFormat::Dec( sBadNames ) ) + _DEC_WS_29659B11__symbols_have_long_names_whose_string_table_offsets_are_invalid_, true, ui64FirstBadName, 18 );
		}
		if ( sBadSections ) {
			Add( MX_SV_WARNING, std::wstring( CPeFormat::Dec( sBadSections ) ) + _DEC_WS_626401A8__symbols_have_invalid_section_numbers__past_NumberOfSections__or_below__2__, true, ui64FirstBadSection, 2 );
		}
		if ( sAuxPast ) { Add( MX_SV_ERROR, _DEC_WS_463EE70F_A_symbol_declares_auxiliary_records_that_run_past_the_end_of_the_symbol_table_ ); }
	}

	/**
	 * Builds the list of strings and their users.
	 **/
	void CPeCoff::ReadStrings() {
		if ( m_vStringTable.size() <= 4 ) { return; }
		size_t sPos = 4;
		while ( sPos < m_vStringTable.size() && m_vStrings.size() < 2000000 ) {
			MX_STRING sStr;
			sStr.ui32Offset = uint32_t( sPos );
			size_t sEnd = sPos;
			while ( sEnd < m_vStringTable.size() && m_vStringTable[sEnd] ) { ++sEnd; }
			sStr.sText.assign( m_vStringTable.data() + sPos, sEnd - sPos );
			sStr.bTerminated = sEnd < m_vStringTable.size();
			m_vStrings.push_back( std::move( sStr ) );
			sPos = sEnd + 1;
		}
		if ( m_vStrings.size() && !m_vStrings.back().bTerminated ) {
			Add( MX_SV_WARNING, _DEC_WS_C5ECFC1B_The_last_string_in_the_string_table_is_not_terminated_, true, m_ui64StringTable + m_vStrings.back().ui32Offset, m_vStrings.back().sText.size() );
		}
		auto fFind = [&]( uint32_t _ui32Offset ) -> MX_STRING * {
			auto aIt = std::upper_bound( m_vStrings.begin(), m_vStrings.end(), _ui32Offset, []( uint32_t _ui32V, const MX_STRING &_sS ) { return _ui32V < _sS.ui32Offset; } );
			if ( aIt == m_vStrings.begin() ) { return nullptr; }
			--aIt;
			return (_ui32Offset - aIt->ui32Offset <= aIt->sText.size()) ? &(*aIt) : nullptr;
		};
		for ( const auto & aSym : m_vSymbols ) {
			if ( !aSym.bLongName || !aSym.bNameValid ) { continue; }
			MX_STRING * psStr = fFind( aSym.ui32StringOffset );
			if ( psStr && psStr->vSymbols.size() < 64 ) { psStr->vSymbols.push_back( aSym.ui32Index ); }
		}
		for ( size_t I = 0; I < m_vSectionNames.size(); ++I ) {
			if ( !m_vSectionNames[I].bLong || !m_vSectionNames[I].bValid ) { continue; }
			MX_STRING * psStr = fFind( m_vSectionNames[I].ui32StringOffset );
			if ( psStr ) { psStr->vSections.push_back( I ); }
		}
	}

	/**
	 * Reads the COFF relocations and line numbers of the sections.
	 *
	 * \param _poPe The PE file.
	 **/
	void CPeCoff::ReadSectionData( const CPeObject &_poPe ) {
		const auto & vSects = _poPe.Sections();
		const uint64_t ui64File = _poPe.FileSize();
		size_t sRelocSects = 0, sLineSects = 0;
		for ( size_t I = 0; I < vSects.size(); ++I ) {
			const auto & aS = vSects[I];
			if ( aS.NumberOfRelocations || aS.PointerToRelocations ) {
				++sRelocSects;
				uint64_t ui64Count = aS.NumberOfRelocations;
				const uint64_t ui64Ptr = aS.PointerToRelocations;
				if ( (aS.Characteristics & 0x01000000) && ui64Count == 0xFFFF && ui64Ptr + 10 <= ui64File ) {
					uint8_t ui8First[10] = {};
					if ( _poPe.ReadFileBytes( ui64Ptr, ui8First, 10 ) ) { ui64Count = Rd32( ui8First ); }
				}
				if ( ui64Ptr && ui64Count ) {
					const uint64_t ui64Fit = ui64Ptr < ui64File ? (ui64File - ui64Ptr) / 10 : 0;
					if ( ui64Fit < ui64Count ) { Add( MX_SV_WARNING, _DEC_WS_2C9EB966_The_COFF_relocations_of_section_ + Wide( m_vSectionNames.size() > I ? m_vSectionNames[I].sResolved : std::string() ) + _DEC_WS_FFA146B4__run_past_the_end_of_the_file_, true, ui64Ptr, 10 ); }
					const uint64_t ui64Read = std::min<uint64_t>( std::min( ui64Fit, ui64Count ), 200000 );
					std::vector<uint8_t> vData( size_t( ui64Read ) * 10 );
					if ( vData.size() && _poPe.ReadFileBytes( ui64Ptr, vData.data(), uint32_t( vData.size() ) ) ) {
						for ( size_t R = 0; R < size_t( ui64Read ); ++R ) {
							MX_RELOCATION rRel;
							rRel.sSection = I;
							rRel.ui64Offset = ui64Ptr + R * 10;
							rRel.ui32VirtualAddress = Rd32( &vData[R*10] );
							rRel.ui32SymbolIndex = Rd32( &vData[R*10+4] );
							rRel.ui16Type = Rd16( &vData[R*10+8] );
							m_vRelocations.push_back( rRel );
						}
					}
				}
			}
			if ( aS.NumberOfLinenumbers || aS.PointerToLinenumbers ) {
				++sLineSects;
				const uint64_t ui64Ptr = aS.PointerToLinenumbers;
				const uint64_t ui64Count = aS.NumberOfLinenumbers;
				if ( ui64Ptr && ui64Count ) {
					const uint64_t ui64Fit = ui64Ptr < ui64File ? (ui64File - ui64Ptr) / 6 : 0;
					if ( ui64Fit < ui64Count ) { Add( MX_SV_WARNING, _DEC_WS_F0193498_The_COFF_line_numbers_of_section_ + Wide( m_vSectionNames.size() > I ? m_vSectionNames[I].sResolved : std::string() ) + _DEC_WS_FFA146B4__run_past_the_end_of_the_file_, true, ui64Ptr, 6 ); }
					const uint64_t ui64Read = std::min( ui64Fit, ui64Count );
					std::vector<uint8_t> vData( size_t( ui64Read ) * 6 );
					if ( vData.size() && _poPe.ReadFileBytes( ui64Ptr, vData.data(), uint32_t( vData.size() ) ) ) {
						for ( size_t L = 0; L < size_t( ui64Read ); ++L ) {
							MX_LINE lLine;
							lLine.sSection = I;
							lLine.ui64Offset = ui64Ptr + L * 6;
							lLine.ui32Address = Rd32( &vData[L*6] );
							lLine.ui16Line = Rd16( &vData[L*6+4] );
							m_vLines.push_back( lLine );
						}
					}
				}
			}
		}
		if ( sRelocSects ) {
			Add( MX_SV_WARNING, std::wstring( CPeFormat::Dec( sRelocSects ) ) + _DEC_WS_ACABF74F__section_headers_have_COFF_relocation_fields_set___Images_must_use_base_relocations__the_loader_ignores_these__and_they_usually_mean_the_file_was_produced_by_an_unusual_tool_or_modified_ );
		}
		if ( sLineSects ) {
			Add( MX_SV_INFO, std::wstring( CPeFormat::Dec( sLineSects ) ) + _DEC_WS_A6E92126__section_headers_have_COFF_line_numbers__which_are_deprecated_for_images_ );
		}
	}

	/**
	 * Checks the header.
	 *
	 * \param _poPe The PE file.
	 **/
	void CPeCoff::CheckHeader( const CPeObject &_poPe ) {
		const MX_COFF_HEADER & chHdr = _poPe.CoffHeader();
		const uint64_t ui64Coff = _poPe.CoffHeaderOffset();
		const uint16_t ui16Chars = chHdr.Characteristics;
		if ( !(ui16Chars & 0x0002) ) { Add( MX_SV_ERROR, _DEC_WS_2DE78D48_IMAGE_FILE_EXECUTABLE_IMAGE_is_not_set__so_Windows_refuses_to_load_the_file_, true, ui64Coff + 22, 2 ); }
		for ( const auto & aF : Flags() ) {
			if ( (ui16Chars & aF.ui16Bit) && aF.bDeprecated ) {
				Add( aF.ui16Bit == 0x0040 ? MX_SV_WARNING : MX_SV_INFO, aF.wsName + _DEC_WS_15752CAF__is_set___ + aF.wsMeaning, true, ui64Coff + 22, 2 );
			}
		}
		const bool bIs64 = _poPe.Is64() != FALSE;
		if ( bIs64 && (ui16Chars & 0x0100) ) { Add( MX_SV_INFO, _DEC_WS_A99D2A21_IMAGE_FILE_32BIT_MACHINE_is_set_in_a_PE32__image_, true, ui64Coff + 22, 2 ); }
		if ( !bIs64 && !(ui16Chars & 0x0100) && (chHdr.Machine == 0x014C || chHdr.Machine == 0x01C4) ) { Add( MX_SV_INFO, _DEC_WS_F7ECAA4A_IMAGE_FILE_32BIT_MACHINE_is_not_set_in_a_32_bit_image_, true, ui64Coff + 22, 2 ); }
		const auto & vDirs = _poPe.DataDirectory();
		const bool bRelocs = vDirs.size() > 5 && vDirs[5].VirtualAddress && vDirs[5].Size;
		if ( (ui16Chars & 0x0001) && bRelocs ) { Add( MX_SV_INFO, _DEC_WS_9B373E8E_IMAGE_FILE_RELOCS_STRIPPED_is_set__yet_the_image_has_a_base_relocation_directory_, true, ui64Coff + 22, 2 ); }
		if ( (ui16Chars & 0x0001) && (_poPe.DllCharacteristics() & 0x0040) ) {
			Add( MX_SV_WARNING, _DEC_WS_9A5A9BEF_IMAGE_FILE_RELOCS_STRIPPED_and_DYNAMIC_BASE_are_both_set__Windows_will_not_relocate_the_image__so_ASLR_cannot_apply_, true, ui64Coff + 22, 2 );
		}
		const uint32_t ui32Expected = bIs64 ? 240 : 224;
		if ( chHdr.SizeOfOptionalHeader != ui32Expected ) {
			Add( chHdr.SizeOfOptionalHeader < ui32Expected - 128 ? MX_SV_WARNING : MX_SV_INFO, _DEC_WS_38FFAD8D_SizeOfOptionalHeader_is_ + std::to_wstring( chHdr.SizeOfOptionalHeader ) + _DEC_WS_4605DD0F___ +
				std::to_wstring( ui32Expected ) + _DEC_WS_95989B48__is_usual_for_ + (bIs64 ? _DEC_WS_351A6621_PE32_ : _DEC_WS_A0A4AB25_PE32) + _DEC_WS_29FB19D2__with_16_data_directories___The_section_table_starts_right_after_the_optional_header_,
				true, ui64Coff + 20, 2 );
		}
		if ( chHdr.TimeDateStamp == 0 ) { Add( MX_SV_INFO, _DEC_WS_E8F11611_TimeDateStamp_is_0_, true, ui64Coff + 8, 4 ); }
		else {
			const uint64_t ui64Now = uint64_t( std::time( nullptr ) );
			if ( chHdr.TimeDateStamp > ui64Now + 86400 || chHdr.TimeDateStamp < 631152000 ) {
				Add( MX_SV_INFO, _DEC_WS_2C9235A1_TimeDateStamp_is_not_a_plausible_build_time__with_reproducible_builds___Brepro__it_holds_a_hash_of_the_image_instead_, true, ui64Coff + 8, 4 );
			}
		}
		if ( HasSymbolTable() && m_vSymbols.size() ) {
			Add( MX_SV_INFO, _DEC_WS_FA13BDDB_The_image_carries_a_COFF_symbol_table_with_ + std::wstring( CPeFormat::Dec( m_vSymbols.size() ) ) +
				_DEC_WS_66340892__symbols___COFF_debug_information_is_deprecated_for_images__GCC_and_MinGW_leave_it_unless_the_image_is_stripped_, true, m_ui64SymbolTable, uint64_t( m_ui32RecordsRead ) * 18 );
			if ( ui16Chars & 0x0008 ) { Add( MX_SV_INFO, _DEC_WS_8CF82C83_IMAGE_FILE_LOCAL_SYMS_STRIPPED_is_set__but_the_image_still_has_a_symbol_table_, true, ui64Coff + 22, 2 ); }
			const uint64_t ui64TableEnd = m_ui64SymbolTable + uint64_t( m_ui32RecordsRead ) * 18 + (m_vStringTable.size());
			const auto & vSects = _poPe.Sections();
			for ( size_t I = 0; I < vSects.size(); ++I ) {
				const uint64_t ui64RawStart = vSects[I].PointerToRawData, ui64RawEnd = ui64RawStart + vSects[I].SizeOfRawData;
				if ( vSects[I].SizeOfRawData && ui64RawStart < ui64TableEnd && m_ui64SymbolTable < ui64RawEnd ) {
					Add( MX_SV_WARNING, _DEC_WS_C18FBF8A_The_symbol_table_overlaps_the_raw_data_of_section_ + Wide( m_vSectionNames.size() > I ? m_vSectionNames[I].sResolved : std::string() ) + _DEC_WS_0ED4E242__,
						true, m_ui64SymbolTable, 18 );
					break;
				}
			}
			if ( vDirs.size() > 4 && vDirs[4].VirtualAddress && vDirs[4].Size ) {
				const uint64_t ui64CertStart = vDirs[4].VirtualAddress, ui64CertEnd = ui64CertStart + vDirs[4].Size;
				if ( ui64CertStart < ui64TableEnd && m_ui64SymbolTable < ui64CertEnd ) { Add( MX_SV_WARNING, _DEC_WS_3BB468AC_The_symbol_table_overlaps_the_certificate_table_, true, m_ui64SymbolTable, 18 ); }
				else if ( m_ui64SymbolTable >= ui64CertEnd ) { Add( MX_SV_WARNING, _DEC_WS_5357A984_The_symbol_table_is_after_the_certificate_table__outside_the_signed_part_of_the_file_, true, m_ui64SymbolTable, 18 ); }
			}
		}
		size_t sBadSectNames = 0, sDwarf = 0;
		for ( size_t I = 0; I < m_vSectionNames.size(); ++I ) {
			if ( m_vSectionNames[I].bLong && !m_vSectionNames[I].bValid ) { ++sBadSectNames; }
			if ( m_vSectionNames[I].sResolved.compare( 0, 7, _DEC_S_D2240CF8__debug_ ) == 0 ) { ++sDwarf; }
		}
		if ( sBadSectNames ) {
			Add( MX_SV_WARNING, std::wstring( CPeFormat::Dec( sBadSectNames ) ) + _DEC_WS_232D7F75__long_section_names___n__cannot_be_resolved_because_the_string_table_is_missing_or_the_offset_is_invalid_,
				true, _poPe.SectionsOffset(), 40 );
		}
		if ( sDwarf ) {
			Add( MX_SV_INFO, std::wstring( CPeFormat::Dec( sDwarf ) ) + _DEC_WS_E5924ED7__DWARF_debug_sections___debug____are_present__their_long_names_come_from_the_string_table_ );
		}
	}

	/**
	 * Looks up a string-table offset.
	 *
	 * \param _ui32Offset The offset.
	 * \param _sResult Receives the string.
	 * \return Returns true if the offset is inside the table.
	 **/
	bool CPeCoff::StringAt( uint32_t _ui32Offset, std::string &_sResult ) const {
		_sResult.clear();
		if ( _ui32Offset < 4 || _ui32Offset >= m_vStringTable.size() ) { return false; }
		for ( size_t I = _ui32Offset; I < m_vStringTable.size() && m_vStringTable[I] && _sResult.size() < 4096; ++I ) { _sResult.push_back( m_vStringTable[I] ); }
		return true;
	}

	/**
	 * Adds a finding.
	 *
	 * \param _ui8Severity The severity.
	 * \param _wsText The text.
	 * \param _bOffset True if the finding has a location.
	 * \param _ui64Offset The file offset.
	 * \param _ui64Length The number of bytes.
	 **/
	void CPeCoff::Add( uint8_t _ui8Severity, const std::wstring &_wsText, bool _bOffset, uint64_t _ui64Offset, uint64_t _ui64Length ) {
		MX_FINDING fFind;
		fFind.ui8Severity = _ui8Severity;
		fFind.wsText = _wsText;
		fFind.bOffset = _bOffset;
		fFind.ui64Offset = _ui64Offset;
		fFind.ui64Length = _ui64Length;
		m_vFindings.push_back( fFind );
	}

}	// namespace mx
