#include "MXPeRelocations.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>

namespace mx {

	/**
	 * Reads and validates the base relocations of a PE file and simulates them at the preferred base.
	 *
	 * \param _poPe The PE file, which must remain valid while the object is used.
	 * \return Returns true if the directory exists (it may still have problems).
	 **/
	bool CPeRelocations::Load( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vBlocks.clear();
		m_vEntries.clear();
		for ( auto & aCheck : m_cChecks ) { aCheck = MX_CHECK(); }
		m_sStats = MX_STATS();
		m_sSlots = m_sActionable = m_sAbsolute = 0;
		m_bLimited = false;
		m_bIs64 = _poPe.Is64() != FALSE;
		m_ui16Machine = _poPe.CoffHeader().Machine;
		m_ui64Preferred = m_ui64Simulated = _poPe.ImageBase();
		m_ui32SizeOfImage = _poPe.SizeOfImage();
		m_ui32SizeOfHeaders = _poPe.SizeOfHeaders();
		m_vSections = _poPe.Sections();
		m_bStripped = (_poPe.CoffHeader().Characteristics & MX_IMAGE_FILE_RELOCS_STRIPPED) != 0;
		m_bDynamicBase = (_poPe.DllCharacteristics() & 0x0040) != 0;
		m_ui32DirRva = m_ui32DirSize = m_ui32DirRead = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_BASERELOC ) {
			m_ui32DirRva = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress;
			m_ui32DirSize = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].Size;
		}
		m_bPresent = m_ui32DirRva != 0 && m_ui32DirSize != 0;
		if ( !m_bPresent ) { return false; }
		Parse();
		ResolveTargets();
		FindConflicts();
		Apply();
		FinishChecks();
		return true;
	}

	/**
	 * Gets the relocation delta of the last successful simulation.
	 *
	 * \return Returns SimulatedBase() - PreferredBase() (truncated to 32 bits for PE32).
	 **/
	uint64_t CPeRelocations::Delta() const {
		const uint64_t ui64Delta = m_ui64Simulated - m_ui64Preferred;
		return m_bIs64 ? ui64Delta : (ui64Delta & 0xFFFFFFFFULL);
	}

	/**
	 * Checks a simulated image base.
	 *
	 * \param _ui64Base The base.
	 * \param _wsError Receives the reason the base is invalid.
	 * \return Returns true if the base is valid.
	 **/
	bool CPeRelocations::ValidateBase( uint64_t _ui64Base, std::wstring &_wsError ) const {
		_wsError.clear();
		if ( !m_bIs64 && _ui64Base > 0xFFFFFFFFULL ) {
			_wsError = _DEC_WS_2ED4890C_PE32_image_bases_are_32_bit__the_largest_is_0xFFFF0000_;
			return false;
		}
		if ( _ui64Base == 0 ) {
			_wsError = _DEC_WS_EF7BB9B4_The_image_base_cannot_be_0_;
			return false;
		}
		if ( _ui64Base & 0xFFFFULL ) {
			_wsError = _DEC_WS_F9F223DE_The_image_base_must_be_a_multiple_of_64_KiB__0x10000__;
			return false;
		}
		const uint64_t ui64Limit = m_bIs64 ? ~0ULL : 0xFFFFFFFFULL;
		if ( m_ui32SizeOfImage && _ui64Base > ui64Limit - (uint64_t( m_ui32SizeOfImage ) - 1) ) {
			_wsError = _DEC_WS_96FF82B1_The_image__SizeOfImage_ + Hex( m_ui32SizeOfImage, 8 ) + _DEC_WS_496DC7A9___does_not_fit_below_the_end_of_the_ +
				(m_bIs64 ? _DEC_WS_CD1C5633_64_bit : _DEC_WS_12913220_32_bit) + _DEC_WS_E947DAE6__address_space_at_this_base_;
			return false;
		}
		return true;
	}

	/**
	 * Simulates the relocations at a new image base.  An invalid base keeps the previous simulation.
	 *
	 * \param _ui64Base The base.
	 * \param _wsError Receives the reason the base is invalid.
	 * \return Returns true if the simulation was performed.
	 **/
	bool CPeRelocations::Simulate( uint64_t _ui64Base, std::wstring &_wsError ) {
		if ( !ValidateBase( _ui64Base, _wsError ) ) { return false; }
		m_ui64Simulated = _ui64Base;
		Apply();
		FinishChecks();
		return true;
	}

	/**
	 * Gets the types present, in ascending order.
	 *
	 * \return Returns the types.
	 **/
	std::vector<uint8_t> CPeRelocations::TypesPresent() const {
		bool bSeen[16] = {};
		for ( auto & aEntry : m_vEntries ) { bSeen[aEntry.ui8Type & 0xF] = true; }
		std::vector<uint8_t> vRet;
		for ( uint8_t I = 0; I < 16; ++I ) {
			if ( bSeen[I] ) { vRet.push_back( I ); }
		}
		return vRet;
	}

	/**
	 * Gets the name of a type for the image's machine.
	 *
	 * \param _ui8Type The type.
	 * \return Returns the short name (such as DIR64).
	 **/
	std::wstring CPeRelocations::TypeName( uint8_t _ui8Type ) const {
		const bool bArm = m_ui16Machine == 0x01C0 || m_ui16Machine == 0x01C2 || m_ui16Machine == 0x01C4;
		const bool bMips = m_ui16Machine == 0x0162 || m_ui16Machine == 0x0166 || m_ui16Machine == 0x0168 || m_ui16Machine == 0x0169 || m_ui16Machine == 0x0266 ||
			m_ui16Machine == 0x0366 || m_ui16Machine == 0x0466;
		const bool bRiscV = m_ui16Machine == 0x5032 || m_ui16Machine == 0x5064 || m_ui16Machine == 0x5128;
		switch ( _ui8Type ) {
			case MX_RT_ABSOLUTE : { return _DEC_WS_60ECEA1A_ABSOLUTE; }
			case MX_RT_HIGH : { return _DEC_WS_C79009E1_HIGH; }
			case MX_RT_LOW : { return _DEC_WS_042F3A2B_LOW; }
			case MX_RT_HIGHLOW : { return _DEC_WS_8DC2A876_HIGHLOW; }
			case MX_RT_HIGHADJ : { return _DEC_WS_05E88E37_HIGHADJ; }
			case MX_RT_MACHINE_5 : {
				if ( bArm ) { return _DEC_WS_D77EEBEB_ARM_MOV32; }
				if ( bMips ) { return _DEC_WS_28341159_MIPS_JMPADDR; }
				if ( bRiscV ) { return _DEC_WS_F0732E18_RISCV_HIGH20; }
				break;
			}
			case MX_RT_MACHINE_7 : {
				if ( bArm ) { return _DEC_WS_BD05E748_THUMB_MOV32; }
				if ( bRiscV ) { return _DEC_WS_C6425476_RISCV_LOW12I; }
				break;
			}
			case MX_RT_MACHINE_8 : {
				if ( bRiscV ) { return _DEC_WS_3B20AD0C_RISCV_LOW12S; }
				if ( m_ui16Machine == 0x6232 ) { return _DEC_WS_BB036C48_LOONGARCH32_MARK_LA; }
				if ( m_ui16Machine == 0x6264 ) { return _DEC_WS_2E30DE86_LOONGARCH64_MARK_LA; }
				break;
			}
			case MX_RT_MACHINE_9 : {
				if ( m_ui16Machine == 0x0200 ) { return _DEC_WS_46EDF34A_IA64_IMM64; }
				if ( bMips ) { return _DEC_WS_49F76E0F_MIPS_JMPADDR16; }
				break;
			}
			case MX_RT_DIR64 : { return _DEC_WS_4ADD813D_DIR64; }
			default : {}
		}
		return _DEC_WS_A7D207AB_TYPE_ + Dec( _ui8Type );
	}

	/**
	 * Gets the constant of a type for the image's machine.
	 *
	 * \param _ui8Type The type.
	 * \return Returns the constant (such as IMAGE_REL_BASED_DIR64).
	 **/
	std::wstring CPeRelocations::TypeConstant( uint8_t _ui8Type ) const {
		const std::wstring wsName = TypeName( _ui8Type );
		if ( wsName.compare( 0, 5, _DEC_WS_A7D207AB_TYPE_ ) == 0 ) { return _ui8Type == MX_RT_RESERVED ? _DEC_WS_89184F11_Reserved__6_ : (_DEC_WS_DC94B10A_Machine_specific_type_ + Dec( _ui8Type )); }
		return _DEC_WS_13E57F2A_IMAGE_REL_BASED_ + wsName;
	}

	/**
	 * Gets how a type is applied for the image's machine.
	 *
	 * \param _ui8Type The type.
	 * \return Returns the kind (MX_KIND).
	 **/
	uint32_t CPeRelocations::TypeKind( uint8_t _ui8Type ) const {
		const bool bArm = m_ui16Machine == 0x01C0 || m_ui16Machine == 0x01C2 || m_ui16Machine == 0x01C4;
		switch ( _ui8Type ) {
			case MX_RT_ABSOLUTE : { return MX_K_SKIP; }
			case MX_RT_HIGH : { return MX_K_HIGH; }
			case MX_RT_LOW : { return MX_K_LOW; }
			case MX_RT_HIGHLOW : { return MX_K_HIGHLOW; }
			case MX_RT_HIGHADJ : { return MX_K_HIGHADJ; }
			case MX_RT_DIR64 : { return MX_K_DIR64; }
			case MX_RT_MACHINE_5 : { return bArm ? MX_K_ARM_MOV32 : MX_K_UNSUPPORTED; }
			case MX_RT_MACHINE_7 : { return bArm ? MX_K_THUMB_MOV32 : MX_K_UNSUPPORTED; }
			default : { return MX_K_UNSUPPORTED; }
		}
	}

	/**
	 * Gets the bytes a kind patches.
	 *
	 * \param _ui32Kind The kind (MX_KIND).
	 * \return Returns the width, or 0 if unknown.
	 **/
	uint32_t CPeRelocations::KindWidth( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_K_HIGH : {}			MX_FALLTHROUGH
			case MX_K_LOW : {}			MX_FALLTHROUGH
			case MX_K_HIGHADJ : { return 2; }
			case MX_K_HIGHLOW : { return 4; }
			case MX_K_DIR64 : {}		MX_FALLTHROUGH
			case MX_K_ARM_MOV32 : {}	MX_FALLTHROUGH
			case MX_K_THUMB_MOV32 : { return 8; }
			default : { return 0; }
		}
	}

	/**
	 * Determines whether the value of a kind can be a pointer.
	 *
	 * \param _ui32Kind The kind (MX_KIND).
	 * \return Returns true for kinds that hold a complete address.
	 **/
	bool CPeRelocations::KindIsAddress( uint32_t _ui32Kind ) {
		return _ui32Kind == MX_K_HIGHLOW || _ui32Kind == MX_K_DIR64 || _ui32Kind == MX_K_ARM_MOV32 || _ui32Kind == MX_K_THUMB_MOV32;
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui32Status The status (MX_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeRelocations::StatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_S_ADJUSTED : { return _DEC_WS_1F96C332_Adjusted; }
			case MX_S_UNCHANGED : { return _DEC_WS_2532409A_Unchanged; }
			case MX_S_SKIPPED : { return _DEC_WS_14DB349E_Skipped; }
			case MX_S_UNSUPPORTED : { return _DEC_WS_BC6D3BE3_Unsupported; }
			default : { return _DEC_WS_3424431C_Invalid; }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \return Returns the name.
	 **/
	std::wstring CPeRelocations::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_C_DIRECTORY_BOUNDS : { return _DEC_WS_2122536D_Directory_bounds; }
			case MX_C_HEADER_BOUNDS : { return _DEC_WS_FEC6B6A8_Block_header_bounds; }
			case MX_C_BLOCK_SIZE : { return _DEC_WS_057102DF_Block_size; }
			case MX_C_BLOCK_ALIGNMENT : { return _DEC_WS_93A67EC2_Block_alignment; }
			case MX_C_PAGE_RVA : { return _DEC_WS_7BD67215_Page_RVA; }
			case MX_C_SLOT_BOUNDS : { return _DEC_WS_40DE3776_Slot_array_bounds; }
			case MX_C_TYPE : { return _DEC_WS_819E64F5_Relocation_type; }
			case MX_C_COMPOUND : { return _DEC_WS_9FFD0018_Compound_records; }
			case MX_C_TARGET_RANGE : { return _DEC_WS_CD69A5A9_Target_range; }
			case MX_C_FILE_BACKING : { return _DEC_WS_29D18050_File_backing; }
			case MX_C_DUPLICATES : { return _DEC_WS_B5150B58_Duplicate_fixups; }
			default : { return _DEC_WS_B9C0A6EE_Arithmetic_validity; }
		}
	}

	/**
	 * Describes the problems of an entry.
	 *
	 * \param _ui32Problems The problems (MX_PROBLEMS).
	 * \return Returns one description per problem.
	 **/
	std::vector<std::wstring> CPeRelocations::ProblemTexts( uint32_t _ui32Problems ) {
		std::vector<std::wstring> vRet;
		if ( _ui32Problems & MX_P_UNSUPPORTED ) { vRet.push_back( _DEC_WS_D847E0A0_The_relocation_type_is_machine_specific_or_undefined_and_is_not_simulated_ ); }
		if ( _ui32Problems & MX_P_INAPPROPRIATE ) { vRet.push_back( _DEC_WS_D0288D51_The_relocation_type_is_unusual_for_this_image_format_ ); }
		if ( _ui32Problems & MX_P_MISSING_PARAMETER ) { vRet.push_back( _DEC_WS_72E07379_HIGHADJ_needs_a_second_slot_with_the_low_16_bits__but_the_block_ends_first_ ); }
		if ( _ui32Problems & MX_P_TARGET_RANGE ) { vRet.push_back( _DEC_WS_493CB9C1_The_patched_field_extends_beyond_SizeOfImage_ ); }
		if ( _ui32Problems & MX_P_VIRTUAL_ONLY ) { vRet.push_back( _DEC_WS_0FD4B75B_The_field_has_no_bytes_in_the_file__the_loader_would_patch_zero_filled_memory_ ); }
		if ( _ui32Problems & MX_P_INACCESSIBLE ) { vRet.push_back( _DEC_WS_3CF23001_The_field_is_inside_the_image_but_outside_every_section__so_its_contents_cannot_be_read_ ); }
		if ( _ui32Problems & MX_P_DUPLICATE ) { vRet.push_back( _DEC_WS_4B96A54D_Another_relocation_patches_the_same_field__so_the_delta_would_be_applied_more_than_once_ ); }
		if ( _ui32Problems & MX_P_OVERLAP ) { vRet.push_back( _DEC_WS_B43CB9D9_Another_relocation_patches_some_of_the_same_bytes_ ); }
		if ( _ui32Problems & MX_P_BAD_INSTRUCTION ) { vRet.push_back( _DEC_WS_2319A871_The_target_does_not_contain_a_MOVW_MOVT_instruction_pair_ ); }
		if ( _ui32Problems & MX_P_WRAPPED ) { vRet.push_back( _DEC_WS_5B551AD9_The_simulated_value_wrapped_around_the_width_of_the_field_ ); }
		if ( _ui32Problems & MX_P_PAGE_OFFSET ) { vRet.push_back( _DEC_WS_BF583DD4_The_block___s_page_RVA_is_not_4_KiB_aligned_ ); }
		return vRet;
	}

	/**
	 * Finds the section that holds an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the index of the section, or SIZE_MAX.
	 **/
	size_t CPeRelocations::SectionForRva( uint64_t _ui64Rva ) const {
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = m_vSections[I];
			const uint64_t ui64Size = std::max<uint64_t>( ishSect.Misc.VirtualSize, ishSect.SizeOfRawData );
			if ( _ui64Rva >= ishSect.VirtualAddress && _ui64Rva - ishSect.VirtualAddress < ui64Size ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The index of the section (SIZE_MAX for none).
	 * \return Returns the name, or an empty string.
	 **/
	std::wstring CPeRelocations::SectionName( size_t _sSection ) const {
		if ( _sSection >= m_vSections.size() ) { return std::wstring(); }
		std::wstring wsRet;
		for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && m_vSections[_sSection].Name[I]; ++I ) {
			const uint8_t ui8Char = m_vSections[_sSection].Name[I];
			wsRet.push_back( (ui8Char >= 0x20 && ui8Char < 0x7F) ? wchar_t( ui8Char ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

	/**
	 * Determines whether a section is executable.
	 *
	 * \param _sSection The index of the section.
	 * \return Returns true if the section has IMAGE_SCN_MEM_EXECUTE or IMAGE_SCN_CNT_CODE.
	 **/
	bool CPeRelocations::SectionIsCode( size_t _sSection ) const {
		if ( _sSection >= m_vSections.size() ) { return false; }
		return (m_vSections[_sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0;
	}

	/**
	 * Gets the number of hex digits used for values of an entry.
	 *
	 * \param _eEntry The entry.
	 * \return Returns 4, 8, or 16.
	 **/
	uint32_t CPeRelocations::ValueDigits( const MX_ENTRY &_eEntry ) {
		switch ( _eEntry.ui32Kind ) {
			case MX_K_HIGH : {}			MX_FALLTHROUGH
			case MX_K_LOW : {}			MX_FALLTHROUGH
			case MX_K_HIGHADJ : { return 4; }
			case MX_K_DIR64 : { return 16; }
			default : { return 8; }
		}
	}

	/**
	 * Parses the directory into blocks and entries.
	 **/
	void CPeRelocations::Parse() {
		const uint32_t ui32Want = std::min( m_ui32DirSize, MX_MAX_DIRECTORY );
		std::vector<uint8_t> vDir( ui32Want );
		uint64_t ui64Read = 0;
		if ( ui32Want ) { ui64Read = m_ppoPe->ReadRelocBytes( m_ui32DirRva, vDir.data(), ui32Want ); }
		m_ui32DirRead = uint32_t( std::min<uint64_t>( ui64Read, ui32Want ) );
		const uint64_t ui64DirEnd = uint64_t( m_ui32DirRva ) + m_ui32DirSize;
		if ( m_ui32DirRead < m_ui32DirSize ) {
			if ( m_ui32DirSize > MX_MAX_DIRECTORY && m_ui32DirRead == ui32Want ) {
				Report( MX_C_DIRECTORY_BOUNDS, MX_R_WARNING, _DEC_WS_6AEE1387_The_directory_is_larger_than_ + Dec( MX_MAX_DIRECTORY / (1024 * 1024) ) + _DEC_WS_AF084F83__MiB__only_the_start_was_read_ );
			}
			else {
				Report( MX_C_DIRECTORY_BOUNDS, MX_R_FAIL, _DEC_WS_43266886_Only_ + Dec( m_ui32DirRead ) + _DEC_WS_CA3410D6__of_ + Dec( m_ui32DirSize ) + _DEC_WS_24186EE4__directory_bytes_are_backed_by_section_data_ );
			}
		}
		else if ( m_ui32SizeOfImage && ui64DirEnd > m_ui32SizeOfImage ) {
			Report( MX_C_DIRECTORY_BOUNDS, MX_R_WARNING, _DEC_WS_F5DDAC64_The_directory_extends_beyond_SizeOfImage_ );
		}
		else { Report( MX_C_DIRECTORY_BOUNDS, MX_R_PASS, _DEC_WS_E7566033_The_directory__ + Dec( m_ui32DirSize ) + _DEC_WS_59448D0D__bytes__is_inside_readable_section_data_ ); }
		if ( m_ui32DirRva & 3 ) { Report( MX_C_BLOCK_ALIGNMENT, MX_R_WARNING, _DEC_WS_EB89DBB5_The_directory_does_not_start_on_a_32_bit_boundary_ ); }

		const uint8_t * pui8Dir = vDir.data();
		const size_t sAvail = m_ui32DirRead;
		size_t sOff = 0;
		size_t sMisaligned = 0, sBadSize = 0, sTruncated = 0, sOdd = 0, sPageUnaligned = 0, sPageOutside = 0, sMissingParam = 0;
		while ( sOff + 8 <= sAvail ) {
			MX_BLOCK bBlock;
			bBlock.ui32HeaderRva = uint32_t( m_ui32DirRva + sOff );
			bBlock.bHeaderFile = m_ppoPe->RvaToFileOffset( bBlock.ui32HeaderRva, bBlock.ui64HeaderOffset );
			std::copy( pui8Dir + sOff, pui8Dir + sOff + 8, bBlock.ui8Header );
			bBlock.ui32PageRva = uint32_t( ReadLe( pui8Dir + sOff, 4 ) );
			bBlock.ui32SizeOfBlock = uint32_t( ReadLe( pui8Dir + sOff + 4, 4 ) );
			bBlock.bAligned = (bBlock.ui32HeaderRva & 3) == 0;
			if ( !bBlock.bAligned ) { ++sMisaligned; }
			if ( bBlock.ui32SizeOfBlock < 8 ) {
				bool bZero = true;
				for ( size_t I = sOff; I < sAvail && bZero; ++I ) { bZero = pui8Dir[I] == 0; }
				if ( bZero ) {
					Report( MX_C_HEADER_BOUNDS, MX_R_INFO, Dec( sAvail - sOff ) + _DEC_WS_028FE005__bytes_of_zero_padding_follow_the_last_block_ );
					break;
				}
				bBlock.bBadSize = true;
				++sBadSize;
				bBlock.sFirstEntry = m_vEntries.size();
				m_vBlocks.push_back( bBlock );
				break;
			}
			bBlock.bPageAligned = (bBlock.ui32PageRva & 0xFFF) == 0;
			if ( !bBlock.bPageAligned ) { ++sPageUnaligned; }
			bBlock.bPageInImage = m_ui32SizeOfImage == 0 || bBlock.ui32PageRva < m_ui32SizeOfImage;
			if ( !bBlock.bPageInImage ) { ++sPageOutside; }
			bBlock.sSection = SectionForRva( bBlock.ui32PageRva );
			const size_t sBlockBytes = std::min<size_t>( bBlock.ui32SizeOfBlock, sAvail - sOff );
			bBlock.bTruncated = sBlockBytes < bBlock.ui32SizeOfBlock;
			if ( bBlock.bTruncated ) { ++sTruncated; }
			bBlock.bOddSize = ((bBlock.ui32SizeOfBlock - 8) & 1) != 0;
			if ( bBlock.bOddSize ) { ++sOdd; }
			bBlock.ui32SlotsDeclared = (bBlock.ui32SizeOfBlock - 8) / 2;
			bBlock.ui32SlotsRead = uint32_t( (sBlockBytes - 8) / 2 );
			bBlock.sFirstEntry = m_vEntries.size();
			size_t sCounts[16] = {};
			const size_t sBlockIndex = m_vBlocks.size();
			for ( uint32_t I = 0; I < bBlock.ui32SlotsRead; ++I ) {
				if ( m_vEntries.size() >= MX_MAX_ENTRIES ) {
					m_bLimited = true;
					break;
				}
				MX_ENTRY eEntry;
				eEntry.sBlock = sBlockIndex;
				eEntry.ui32Slot = I;
				eEntry.ui32GlobalSlot = uint32_t( m_sSlots + I );
				eEntry.ui16Word = uint16_t( ReadLe( pui8Dir + sOff + 8 + I * 2, 2 ) );
				eEntry.ui8Type = uint8_t( eEntry.ui16Word >> 12 );
				eEntry.ui16Offset = uint16_t( eEntry.ui16Word & 0x0FFF );
				eEntry.ui32Kind = TypeKind( eEntry.ui8Type );
				eEntry.ui32RecordRva = uint32_t( bBlock.ui32HeaderRva + 8 + I * 2 );
				eEntry.bRecordFile = m_ppoPe->RvaToFileOffset( eEntry.ui32RecordRva, eEntry.ui64RecordOffset );
				if ( !bBlock.bPageAligned ) { eEntry.ui32Problems |= MX_P_PAGE_OFFSET; }
				++sCounts[eEntry.ui8Type & 0xF];
				if ( eEntry.ui32Kind == MX_K_HIGHADJ ) {
					if ( I + 1 < bBlock.ui32SlotsRead ) {
						eEntry.ui16Parameter = uint16_t( ReadLe( pui8Dir + sOff + 8 + (I + 1) * 2, 2 ) );
						eEntry.bParameter = true;
						eEntry.ui32RecordBytes = 4;
						++I;
					}
					else {
						eEntry.ui32Problems |= MX_P_MISSING_PARAMETER;
						++sMissingParam;
					}
				}
				m_vEntries.push_back( eEntry );
			}
			bBlock.sEntryCount = m_vEntries.size() - bBlock.sFirstEntry;
			for ( size_t I = bBlock.sFirstEntry; I < m_vEntries.size(); ++I ) {
				if ( m_vEntries[I].ui32Kind == MX_K_SKIP ) { ++bBlock.sAbsolute; }
				else { ++bBlock.sActionable; }
			}
			for ( uint8_t I = 0; I < 16; ++I ) {
				if ( sCounts[I] ) { bBlock.vTypeCounts.push_back( { I, sCounts[I] } ); }
			}
			m_sSlots += bBlock.ui32SlotsRead;
			m_sActionable += bBlock.sActionable;
			m_sAbsolute += bBlock.sAbsolute;
			m_vBlocks.push_back( bBlock );
			if ( bBlock.bTruncated || m_bLimited ) {
				sOff = sAvail;
				break;
			}
			sOff += bBlock.ui32SizeOfBlock;
		}
		if ( sOff < sAvail && sOff + 8 > sAvail ) {
			bool bZero = true;
			for ( size_t I = sOff; I < sAvail && bZero; ++I ) { bZero = pui8Dir[I] == 0; }
			Report( MX_C_HEADER_BOUNDS, bZero ? MX_R_INFO : MX_R_FAIL, bZero ? (Dec( sAvail - sOff ) + _DEC_WS_028FE005__bytes_of_zero_padding_follow_the_last_block_) :
				(_DEC_WS_D31C8DEF_The_directory_ends_with_ + Dec( sAvail - sOff ) + _DEC_WS_2E6BD35A__bytes__too_few_for_a_block_header_) );
		}
		if ( m_cChecks[MX_C_HEADER_BOUNDS].ui32Result == MX_R_NOT_APPLICABLE ) { Report( MX_C_HEADER_BOUNDS, MX_R_PASS, _DEC_WS_545B5B2D_Every_block_header_is_complete_ ); }

		if ( sBadSize || sTruncated ) {
			m_cChecks[MX_C_BLOCK_SIZE].sCount = sBadSize + sTruncated;
			Report( MX_C_BLOCK_SIZE, MX_R_FAIL, sBadSize ? _DEC_WS_5A0AE947_A_block_has_a_SizeOfBlock_smaller_than_its_8_byte_header__parsing_stopped_there_ :
				_DEC_WS_6C790367_A_block___s_SizeOfBlock_extends_beyond_the_directory__its_slots_were_read_up_to_the_end_of_the_directory_ );
		}
		else { Report( MX_C_BLOCK_SIZE, m_vBlocks.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_772EE25E_Every_SizeOfBlock_fits_in_the_directory_ ); }
		if ( sMisaligned ) {
			m_cChecks[MX_C_BLOCK_ALIGNMENT].sCount = sMisaligned;
			Report( MX_C_BLOCK_ALIGNMENT, MX_R_WARNING, Dec( sMisaligned ) + _DEC_WS_9474E21D__blocks_do_not_start_on_a_32_bit_boundary__a_previous_SizeOfBlock_is_not_a_multiple_of_4__ );
		}
		else { Report( MX_C_BLOCK_ALIGNMENT, m_vBlocks.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_C24852E7_Every_block_starts_on_a_32_bit_boundary_ ); }
		if ( sPageOutside || sPageUnaligned ) {
			m_cChecks[MX_C_PAGE_RVA].sCount = sPageOutside + sPageUnaligned;
			Report( MX_C_PAGE_RVA, sPageOutside ? MX_R_FAIL : MX_R_WARNING, sPageOutside ? (Dec( sPageOutside ) + _DEC_WS_4EEDCADA__blocks_target_a_page_at_or_beyond_SizeOfImage_) :
				(Dec( sPageUnaligned ) + _DEC_WS_A380515B__blocks_have_a_page_RVA_that_is_not_4_KiB_aligned_) );
		}
		else { Report( MX_C_PAGE_RVA, m_vBlocks.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_F0FFE69F_Every_page_RVA_is_4_KiB_aligned_and_inside_the_image_ ); }
		if ( sOdd ) {
			m_cChecks[MX_C_SLOT_BOUNDS].sCount = sOdd;
			Report( MX_C_SLOT_BOUNDS, MX_R_WARNING, Dec( sOdd ) + _DEC_WS_F54C764F__blocks_end_with_a_partial__1_byte__slot__which_is_ignored_ );
		}
		else { Report( MX_C_SLOT_BOUNDS, m_vBlocks.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_EFF5AE4E_Every_slot_array_holds_whole_16_bit_records_ ); }
		if ( sMissingParam ) {
			m_cChecks[MX_C_COMPOUND].sCount = sMissingParam;
			Report( MX_C_COMPOUND, MX_R_FAIL, Dec( sMissingParam ) + _DEC_WS_E228E663__HIGHADJ_records_have_no_parameter_slot_ );
		}
		else {
			bool bAny = false;
			for ( auto & aEntry : m_vEntries ) { bAny = bAny || aEntry.ui32Kind == MX_K_HIGHADJ; }
			Report( MX_C_COMPOUND, bAny ? MX_R_PASS : MX_R_NOT_APPLICABLE, bAny ? _DEC_WS_1225E44C_Every_HIGHADJ_record_has_its_parameter_slot_ : _DEC_WS_5CFE8E37_There_are_no_compound__HIGHADJ__records_ );
		}
		if ( m_bLimited ) { Report( MX_C_DIRECTORY_BOUNDS, MX_R_WARNING, _DEC_WS_474C7CFB_Only_the_first_ + Dec( MX_MAX_ENTRIES ) + _DEC_WS_9B973DE8__relocations_were_read_ ); }
	}

	/**
	 * Resolves the target of every entry and reads the original bytes.
	 **/
	void CPeRelocations::ResolveTargets() {
		size_t sUnsupported = 0, sInappropriate = 0, sRange = 0, sVirtual = 0, sInaccessible = 0;
		for ( auto & aEntry : m_vEntries ) {
			if ( aEntry.sBlock >= m_vBlocks.size() ) { continue; }
			const MX_BLOCK & bBlock = m_vBlocks[aEntry.sBlock];
			aEntry.ui64TargetRva = uint64_t( bBlock.ui32PageRva ) + aEntry.ui16Offset;
			if ( aEntry.ui32Kind == MX_K_SKIP ) { continue; }
			aEntry.ui32Width = KindWidth( aEntry.ui32Kind );
			aEntry.sTargetSection = SectionForRva( aEntry.ui64TargetRva );
			if ( aEntry.ui32Kind == MX_K_UNSUPPORTED ) {
				aEntry.ui32Problems |= MX_P_UNSUPPORTED;
				++sUnsupported;
				continue;
			}
			if ( (aEntry.ui32Kind == MX_K_DIR64 && !m_bIs64) ) {
				aEntry.ui32Problems |= MX_P_INAPPROPRIATE;
				++sInappropriate;
			}
			if ( m_ui32SizeOfImage && aEntry.ui64TargetRva + aEntry.ui32Width > m_ui32SizeOfImage ) {
				aEntry.ui32Problems |= MX_P_TARGET_RANGE;
				++sRange;
				continue;
			}
			uint8_t ui8Buf[8] = {};
			const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( aEntry.ui64TargetRva, ui8Buf, aEntry.ui32Width );
			uint64_t ui64Off = 0, ui64Last = 0;
			aEntry.bTargetFile = ui64Got == aEntry.ui32Width && m_ppoPe->RvaToFileOffset( aEntry.ui64TargetRva, ui64Off ) &&
				m_ppoPe->RvaToFileOffset( aEntry.ui64TargetRva + aEntry.ui32Width - 1, ui64Last ) && ui64Last == ui64Off + aEntry.ui32Width - 1;
			if ( aEntry.bTargetFile ) { aEntry.ui64TargetOffset = ui64Off; }
			else if ( aEntry.sTargetSection != SIZE_MAX && aEntry.sTargetSection == SectionForRva( aEntry.ui64TargetRva + aEntry.ui32Width - 1 ) ) {
				aEntry.ui32Problems |= MX_P_VIRTUAL_ONLY;
				++sVirtual;
			}
			else {
				aEntry.ui32Problems |= MX_P_INACCESSIBLE;
				++sInaccessible;
				continue;
			}
			std::copy( ui8Buf, ui8Buf + 8, aEntry.ui8Original );
			if ( aEntry.ui32Kind == MX_K_ARM_MOV32 ) {
				const uint32_t ui32W = uint32_t( ReadLe( ui8Buf, 4 ) ), ui32T = uint32_t( ReadLe( ui8Buf + 4, 4 ) );
				if ( (ui32W & 0x0FF00000) != 0x03000000 || (ui32T & 0x0FF00000) != 0x03400000 ) { aEntry.ui32Problems |= MX_P_BAD_INSTRUCTION; }
				aEntry.ui64Original = ((((ui32T >> 4) & 0xF000) | (ui32T & 0xFFF)) << 16) | (((ui32W >> 4) & 0xF000) | (ui32W & 0xFFF));
			}
			else if ( aEntry.ui32Kind == MX_K_THUMB_MOV32 ) {
				const uint16_t ui16H0 = uint16_t( ReadLe( ui8Buf, 2 ) ), ui16H1 = uint16_t( ReadLe( ui8Buf + 2, 2 ) );
				const uint16_t ui16H2 = uint16_t( ReadLe( ui8Buf + 4, 2 ) ), ui16H3 = uint16_t( ReadLe( ui8Buf + 6, 2 ) );
				if ( (ui16H0 & 0xFBF0) != 0xF240 || (ui16H1 & 0x8000) || (ui16H2 & 0xFBF0) != 0xF2C0 || (ui16H3 & 0x8000) ) { aEntry.ui32Problems |= MX_P_BAD_INSTRUCTION; }
				auto fImm = []( uint16_t _ui16A, uint16_t _ui16B ) {
					return uint32_t( ((_ui16A & 0xF) << 12) | (((_ui16A >> 10) & 1) << 11) | (((_ui16B >> 12) & 7) << 8) | (_ui16B & 0xFF) );
				};
				aEntry.ui64Original = (uint64_t( fImm( ui16H2, ui16H3 ) ) << 16) | fImm( ui16H0, ui16H1 );
			}
			else { aEntry.ui64Original = ReadLe( ui8Buf, aEntry.ui32Width ); }
			if ( KindIsAddress( aEntry.ui32Kind ) && !(aEntry.ui32Problems & MX_P_BAD_INSTRUCTION) ) {
				const uint64_t ui64Value = (aEntry.ui32Kind == MX_K_DIR64) ? aEntry.ui64Original : (aEntry.ui64Original & 0xFFFFFFFFULL);
				const uint64_t ui64Base = (aEntry.ui32Kind == MX_K_DIR64) ? m_ui64Preferred : (m_ui64Preferred & 0xFFFFFFFFULL);
				if ( ui64Value >= ui64Base && ui64Value - ui64Base < m_ui32SizeOfImage ) {
					aEntry.bPointer = true;
					aEntry.ui32PointerRva = uint32_t( ui64Value - ui64Base );
					aEntry.sPointerSection = SectionForRva( aEntry.ui32PointerRva );
				}
			}
		}
		size_t sBad = 0;
		for ( auto & aEntry : m_vEntries ) { if ( aEntry.ui32Problems & MX_P_BAD_INSTRUCTION ) { ++sBad; } }
		if ( sUnsupported || sBad ) {
			m_cChecks[MX_C_TYPE].sCount = sUnsupported + sBad;
			Report( MX_C_TYPE, MX_R_WARNING, sUnsupported ? (Dec( sUnsupported ) + _DEC_WS_3F172115__relocations_use_machine_specific_or_undefined_types_that_are_not_simulated_) :
				(Dec( sBad ) + _DEC_WS_E7B8849E__MOV32_relocations_do_not_point_at_a_MOVW_MOVT_pair_) );
		}
		else if ( sInappropriate ) {
			m_cChecks[MX_C_TYPE].sCount = sInappropriate;
			Report( MX_C_TYPE, MX_R_WARNING, Dec( sInappropriate ) + _DEC_WS_A6F5EE3D__DIR64_relocations_appear_in_a_PE32_image_ );
		}
		else { Report( MX_C_TYPE, m_vEntries.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_E5AD128B_Every_type_is_defined_for_this_machine_ ); }
		if ( sRange || sInaccessible ) {
			m_cChecks[MX_C_TARGET_RANGE].sCount = sRange + sInaccessible;
			Report( MX_C_TARGET_RANGE, MX_R_FAIL, sRange ? (Dec( sRange ) + _DEC_WS_FE551E98__fields_extend_beyond_SizeOfImage_) : (Dec( sInaccessible ) + _DEC_WS_63C04A60__fields_are_outside_every_section_) );
		}
		else { Report( MX_C_TARGET_RANGE, m_sActionable ? MX_R_PASS : MX_R_NOT_APPLICABLE, _DEC_WS_D9A6033E_Every_patched_field_lies_inside_a_mapped_section_ ); }
		if ( sVirtual ) {
			m_cChecks[MX_C_FILE_BACKING].sCount = sVirtual;
			Report( MX_C_FILE_BACKING, MX_R_INFO, Dec( sVirtual ) + _DEC_WS_C6A9C864__fields_are_in_virtual_only__zero_filled__memory_ );
		}
		else { Report( MX_C_FILE_BACKING, m_sActionable ? MX_R_PASS : MX_R_NOT_APPLICABLE, _DEC_WS_D444B6AB_Every_patched_field_has_bytes_in_the_file_ ); }
	}

	/**
	 * Flags duplicate and overlapping targets.
	 **/
	void CPeRelocations::FindConflicts() {
		std::vector<size_t> vOrder;
		vOrder.reserve( m_vEntries.size() );
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].ui32Width && !(m_vEntries[I].ui32Problems & (MX_P_TARGET_RANGE | MX_P_UNSUPPORTED)) ) { vOrder.push_back( I ); }
		}
		std::sort( vOrder.begin(), vOrder.end(), [this]( size_t _sA, size_t _sB ) {
			if ( m_vEntries[_sA].ui64TargetRva != m_vEntries[_sB].ui64TargetRva ) { return m_vEntries[_sA].ui64TargetRva < m_vEntries[_sB].ui64TargetRva; }
			return _sA < _sB;
		} );
		size_t sDup = 0, sOverlap = 0;
		size_t sOwner = SIZE_MAX;
		uint64_t ui64End = 0;
		for ( size_t sIdx : vOrder ) {
			MX_ENTRY & eEntry = m_vEntries[sIdx];
			if ( sOwner != SIZE_MAX && eEntry.ui64TargetRva < ui64End ) {
				MX_ENTRY & eOwner = m_vEntries[sOwner];
				const bool bSame = eOwner.ui64TargetRva == eEntry.ui64TargetRva && eOwner.ui32Width == eEntry.ui32Width;
				const uint32_t ui32Flag = bSame ? MX_P_DUPLICATE : MX_P_OVERLAP;
				if ( !(eOwner.ui32Problems & (MX_P_DUPLICATE | MX_P_OVERLAP)) ) { ++(bSame ? sDup : sOverlap); }
				eOwner.ui32Problems |= ui32Flag;
				eEntry.ui32Problems |= ui32Flag;
				++(bSame ? sDup : sOverlap);
			}
			if ( sOwner == SIZE_MAX || eEntry.ui64TargetRva + eEntry.ui32Width > ui64End ) {
				sOwner = sIdx;
				ui64End = eEntry.ui64TargetRva + eEntry.ui32Width;
			}
		}
		if ( sDup || sOverlap ) {
			m_cChecks[MX_C_DUPLICATES].sCount = sDup + sOverlap;
			Report( MX_C_DUPLICATES, MX_R_WARNING, sDup ? (Dec( sDup ) + _DEC_WS_2C9B16D6__relocations_patch_a_field_that_another_relocation_also_patches_) :
				(Dec( sOverlap ) + _DEC_WS_E716F91A__relocations_patch_bytes_that_overlap_another_relocation_) );
		}
		else { Report( MX_C_DUPLICATES, vOrder.empty() ? MX_R_NOT_APPLICABLE : MX_R_PASS, _DEC_WS_9E460F8B_No_two_relocations_patch_the_same_bytes_ ); }
	}

	/**
	 * Applies the current delta to every entry and fills m_sStats.
	 **/
	void CPeRelocations::Apply() {
		m_sStats = MX_STATS();
		for ( auto & aEntry : m_vEntries ) {
			ApplyEntry( aEntry );
			switch ( aEntry.ui32Status ) {
				case MX_S_ADJUSTED : { ++m_sStats.sChanged; break; }
				case MX_S_UNCHANGED : { ++m_sStats.sUnchanged; break; }
				case MX_S_SKIPPED : { ++m_sStats.sSkipped; break; }
				case MX_S_UNSUPPORTED : { ++m_sStats.sUnsupported; break; }
				default : {
					if ( aEntry.ui32Problems & (MX_P_TARGET_RANGE | MX_P_INACCESSIBLE) ) { ++m_sStats.sInaccessible; }
					else { ++m_sStats.sInvalid; }
				}
			}
			if ( (aEntry.ui32Problems & (MX_P_DUPLICATE | MX_P_OVERLAP)) && aEntry.ui32Status != MX_S_INVALID ) { ++m_sStats.sConflicts; }
			if ( aEntry.ui32Problems & MX_P_WRAPPED ) { ++m_sStats.sWrapped; }
		}
	}

	/**
	 * Applies the current delta to one entry.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeRelocations::ApplyEntry( MX_ENTRY &_eEntry ) const {
		_eEntry.ui32Problems &= ~uint32_t( MX_P_WRAPPED );
		std::copy( _eEntry.ui8Original, _eEntry.ui8Original + 8, _eEntry.ui8Rebased );
		_eEntry.ui64Rebased = _eEntry.ui64Original;
		if ( _eEntry.ui32Kind == MX_K_SKIP ) {
			_eEntry.ui32Status = MX_S_SKIPPED;
			return;
		}
		if ( _eEntry.ui32Kind == MX_K_UNSUPPORTED ) {
			_eEntry.ui32Status = MX_S_UNSUPPORTED;
			return;
		}
		if ( _eEntry.ui32Problems & (MX_P_MISSING_PARAMETER | MX_P_TARGET_RANGE | MX_P_INACCESSIBLE | MX_P_BAD_INSTRUCTION) ) {
			_eEntry.ui32Status = MX_S_INVALID;
			return;
		}
		const uint64_t ui64Delta = Delta();
		const bool bNeg = DeltaNegative();
		switch ( _eEntry.ui32Kind ) {
			case MX_K_HIGH : {
				const uint32_t ui32Temp = (uint32_t( _eEntry.ui64Original & 0xFFFF ) << 16) + uint32_t( ui64Delta );
				_eEntry.ui64Rebased = ui32Temp >> 16;
				break;
			}
			case MX_K_LOW : {
				_eEntry.ui64Rebased = uint16_t( uint16_t( _eEntry.ui64Original ) + uint16_t( ui64Delta ) );
				break;
			}
			case MX_K_HIGHADJ : {
				uint32_t ui32Temp = uint32_t( _eEntry.ui64Original & 0xFFFF ) << 16;
				ui32Temp += uint32_t( int32_t( int16_t( _eEntry.ui16Parameter ) ) );
				ui32Temp += uint32_t( ui64Delta );
				ui32Temp += 0x8000;
				_eEntry.ui64Rebased = ui32Temp >> 16;
				break;
			}
			case MX_K_HIGHLOW : {
				const uint32_t ui32Old = uint32_t( _eEntry.ui64Original );
				const uint32_t ui32New = ui32Old + uint32_t( ui64Delta );
				if ( ui64Delta && (bNeg ? ui32New > ui32Old : ui32New < ui32Old) ) { _eEntry.ui32Problems |= MX_P_WRAPPED; }
				_eEntry.ui64Rebased = ui32New;
				break;
			}
			case MX_K_DIR64 : {
				const uint64_t ui64Full = m_bIs64 ? ui64Delta : (m_ui64Simulated - m_ui64Preferred);
				const uint64_t ui64New = _eEntry.ui64Original + ui64Full;
				if ( ui64Full && (bNeg ? ui64New > _eEntry.ui64Original : ui64New < _eEntry.ui64Original) ) { _eEntry.ui32Problems |= MX_P_WRAPPED; }
				_eEntry.ui64Rebased = ui64New;
				break;
			}
			case MX_K_ARM_MOV32 : {}		MX_FALLTHROUGH
			case MX_K_THUMB_MOV32 : {
				const uint32_t ui32Old = uint32_t( _eEntry.ui64Original );
				const uint32_t ui32New = ui32Old + uint32_t( ui64Delta );
				if ( ui64Delta && (bNeg ? ui32New > ui32Old : ui32New < ui32Old) ) { _eEntry.ui32Problems |= MX_P_WRAPPED; }
				_eEntry.ui64Rebased = ui32New;
				break;
			}
			default : {}
		}
		if ( _eEntry.ui32Kind == MX_K_ARM_MOV32 ) {
			const uint32_t ui32Lo = uint32_t( _eEntry.ui64Rebased & 0xFFFF ), ui32Hi = uint32_t( (_eEntry.ui64Rebased >> 16) & 0xFFFF );
			uint32_t ui32W = uint32_t( ReadLe( _eEntry.ui8Original, 4 ) ), ui32T = uint32_t( ReadLe( _eEntry.ui8Original + 4, 4 ) );
			ui32W = (ui32W & 0xFFF0F000) | ((ui32Lo & 0xF000) << 4) | (ui32Lo & 0xFFF);
			ui32T = (ui32T & 0xFFF0F000) | ((ui32Hi & 0xF000) << 4) | (ui32Hi & 0xFFF);
			WriteLe( _eEntry.ui8Rebased, 4, ui32W );
			WriteLe( _eEntry.ui8Rebased + 4, 4, ui32T );
		}
		else if ( _eEntry.ui32Kind == MX_K_THUMB_MOV32 ) {
			auto fEncode = []( uint8_t * _pui8Dst, uint32_t _ui32Imm ) {
				uint16_t ui16A = uint16_t( ReadLe( _pui8Dst, 2 ) ), ui16B = uint16_t( ReadLe( _pui8Dst + 2, 2 ) );
				ui16A = uint16_t( (ui16A & 0xFBF0) | ((_ui32Imm >> 12) & 0xF) | (((_ui32Imm >> 11) & 1) << 10) );
				ui16B = uint16_t( (ui16B & 0x8F00) | (((_ui32Imm >> 8) & 7) << 12) | (_ui32Imm & 0xFF) );
				WriteLe( _pui8Dst, 2, ui16A );
				WriteLe( _pui8Dst + 2, 2, ui16B );
			};
			fEncode( _eEntry.ui8Rebased, uint32_t( _eEntry.ui64Rebased & 0xFFFF ) );
			fEncode( _eEntry.ui8Rebased + 4, uint32_t( (_eEntry.ui64Rebased >> 16) & 0xFFFF ) );
		}
		else { WriteLe( _eEntry.ui8Rebased, _eEntry.ui32Width, _eEntry.ui64Rebased ); }
		bool bSame = true;
		for ( uint32_t I = 0; I < _eEntry.ui32Width && bSame; ++I ) { bSame = _eEntry.ui8Original[I] == _eEntry.ui8Rebased[I]; }
		_eEntry.ui32Status = bSame ? MX_S_UNCHANGED : MX_S_ADJUSTED;
	}

	/**
	 * Fills the checks that depend on the simulation.
	 **/
	void CPeRelocations::FinishChecks() {
		if ( !m_vEntries.size() ) {
			m_cChecks[MX_C_ARITHMETIC] = MX_CHECK();
			m_cChecks[MX_C_ARITHMETIC].ui32Result = MX_R_NOT_APPLICABLE;
			m_cChecks[MX_C_ARITHMETIC].wsDetails = _DEC_WS_612A4642_There_is_nothing_to_simulate_;
			return;
		}
		MX_CHECK cCheck;
		if ( m_sStats.sWrapped ) {
			cCheck.ui32Result = MX_R_WARNING;
			cCheck.sCount = m_sStats.sWrapped;
			cCheck.wsDetails = Dec( m_sStats.sWrapped ) + _DEC_WS_E9D4333F__simulated_values_wrap_around_the_width_of_their_field_at_this_base_;
		}
		else {
			cCheck.ui32Result = MX_R_PASS;
			cCheck.wsDetails = (m_bIs64 ? _DEC_WS_CD1C5633_64_bit : _DEC_WS_12913220_32_bit) + _DEC_WS_299E32C2__arithmetic__every_simulated_value_fits_its_field_width_;
		}
		m_cChecks[MX_C_ARITHMETIC] = cCheck;
	}

	/**
	 * Sets the result of a check, keeping the most severe result.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _ui32Result The result (MX_RESULT).
	 * \param _wsDetails The description (replaces the current one if the result is at least as severe).
	 **/
	void CPeRelocations::Report( uint32_t _ui32Check, uint32_t _ui32Result, const std::wstring &_wsDetails ) {
		if ( _ui32Check >= MX_C_TOTAL ) { return; }
		MX_CHECK & cCheck = m_cChecks[_ui32Check];
		auto fRank = []( uint32_t _ui32R ) {
			switch ( _ui32R ) {
				case MX_R_NOT_APPLICABLE : { return 0; }
				case MX_R_PASS : { return 1; }
				case MX_R_INFO : { return 2; }
				case MX_R_WARNING : { return 3; }
				default : { return 4; }
			}
		};
		if ( fRank( _ui32Result ) >= fRank( cCheck.ui32Result ) ) {
			cCheck.ui32Result = _ui32Result;
			cCheck.wsDetails = _wsDetails;
		}
	}

	/**
	 * Reads a little-endian value.
	 *
	 * \param _pui8Data The bytes.
	 * \param _ui32Size The size (up to 8).
	 * \return Returns the value.
	 **/
	uint64_t CPeRelocations::ReadLe( const uint8_t * _pui8Data, uint32_t _ui32Size ) {
		uint64_t ui64Ret = 0;
		for ( uint32_t I = std::min<uint32_t>( _ui32Size, 8 ); I--; ) { ui64Ret = (ui64Ret << 8) | _pui8Data[I]; }
		return ui64Ret;
	}

	/**
	 * Writes a little-endian value.
	 *
	 * \param _pui8Data The bytes.
	 * \param _ui32Size The size (up to 8).
	 * \param _ui64Value The value.
	 **/
	void CPeRelocations::WriteLe( uint8_t * _pui8Data, uint32_t _ui32Size, uint64_t _ui64Value ) {
		for ( uint32_t I = 0; I < _ui32Size && I < 8; ++I ) {
			_pui8Data[I] = uint8_t( _ui64Value );
			_ui64Value >>= 8;
		}
	}

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeRelocations::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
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
	std::wstring CPeRelocations::Dec( uint64_t _ui64Value ) {
		std::wstring wsRet;
		do {
			wsRet.push_back( wchar_t( L'0' + (_ui64Value % 10) ) );
			_ui64Value /= 10;
		} while ( _ui64Value );
		std::reverse( wsRet.begin(), wsRet.end() );
		return wsRet;
	}

}	// namespace mx
