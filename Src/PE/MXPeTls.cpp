#include "MXPeTls.h"

#include "../Symbols/MXSymbolManager.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>
#include <unordered_map>

namespace mx {

	// == Functions.
	/**
	 * Reads the TLS directory.
	 *
	 * \param _poPe The PE file, which must remain valid while the object is used.
	 * \return Returns true if the directory exists.
	 **/
	bool CPeTls::Load( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vFields.clear();
		m_vCallbacks.clear();
		m_vRelocs.clear();
		m_vBytes.clear();
		m_vTemplate.clear();
		m_mExports.clear();
		m_sIndexSymbol.clear();
		for ( auto & aCheck : m_cChecks ) { aCheck = MX_CHECK(); }
		m_bTerminated = m_bCallbackLimit = m_bIndexRead = false;
		m_ui32IndexValue = 0;
		m_ui64TemplateSize = m_ui64TemplateFile = 0;
		m_bIs64 = _poPe.Is64() != FALSE;
		m_ui16Machine = _poPe.CoffHeader().Machine;
		m_ui64ImageBase = _poPe.ImageBase();
		m_ui32SizeOfImage = _poPe.SizeOfImage();
		m_vSections = _poPe.Sections();
		for ( auto & aEntry : _poPe.ExportEntries() ) {
			if ( !aEntry.bRead || aEntry.bForwarder || !aEntry.ui32Rva || aEntry.vNames.empty() ) { continue; }
			const uint32_t ui32Name = aEntry.vNames[0];
			const uint32_t ui32Rva = m_ui16Machine == 0x01C4 ? (aEntry.ui32Rva & ~1U) : aEntry.ui32Rva;
			if ( ui32Name < _poPe.ExportNames().size() && _poPe.ExportNames()[ui32Name].bNameRead && !m_mExports.count( ui32Rva ) ) { m_mExports[ui32Rva] = _poPe.ExportNames()[ui32Name].sName; }
		}
		m_ui32DirRva = m_ui32DirSize = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_TLS ) {
			m_ui32DirRva = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress;
			m_ui32DirSize = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_TLS].Size;
		}
		m_bPresent = m_ui32DirRva != 0;
		m_bDirFile = m_bPresent && _poPe.RvaToFileOffset( m_ui32DirRva, m_ui64DirOffset );
		m_sDirSection = m_bPresent ? ResolveRva( m_ui32DirRva ).sSection : SIZE_MAX;
		m_rRelocs.Load( _poPe );
		if ( m_bPresent ) {
			m_vBytes.resize( StructureSize() );
			const uint64_t ui64Got = _poPe.ReadRelocBytes( m_ui32DirRva, m_vBytes.data(), m_vBytes.size() );
			m_vBytes.resize( size_t( std::min<uint64_t>( ui64Got, StructureSize() ) ) );
		}
		ReadFields();
		if ( m_bPresent ) {
			ReadTemplate();
			ReadCallbacks();
			const MX_TARGET & tIndex = m_vFields[MX_F_INDEX].tTarget;
			if ( tIndex.bValid ) {
				uint8_t ui8Index[4] = {};
				if ( _poPe.ReadRelocBytes( tIndex.ui32Rva, ui8Index, 4 ) == 4 ) {
					m_bIndexRead = true;
					m_ui32IndexValue = uint32_t( ui8Index[0] ) | (uint32_t( ui8Index[1] ) << 8) | (uint32_t( ui8Index[2] ) << 16) | (uint32_t( ui8Index[3] ) << 24);
				}
				else if ( !tIndex.bFile && tIndex.sSection != SIZE_MAX && uint64_t( tIndex.ui32Rva ) + 4 <= m_ui32SizeOfImage ) {
					m_bIndexRead = true;
					m_ui32IndexValue = 0;
				}
			}
			CrossReference();
			ResolveSymbols();
		}
		Validate();
		return m_bPresent;
	}

	/**
	 * Resolves symbols again (after debugging symbols are loaded or released).
	 **/
	void CPeTls::ResolveSymbols() {
		for ( auto & aCallback : m_vCallbacks ) { aCallback.sSymbol = aCallback.tTarget.bValid ? SymbolAt( aCallback.tTarget.ui32Rva ) : std::string(); }
		m_sIndexSymbol = (m_vFields.size() > MX_F_INDEX && m_vFields[MX_F_INDEX].tTarget.bValid) ? SymbolAt( m_vFields[MX_F_INDEX].tTarget.ui32Rva ) : std::string();
	}

	/**
	 * Gets the number of callbacks, excluding the terminator.
	 *
	 * \return Returns the number of callback functions.
	 **/
	size_t CPeTls::CallbackCount() const {
		size_t sRet = 0;
		for ( auto & aCallback : m_vCallbacks ) { sRet += aCallback.ui32Status != MX_CS_TERMINATOR ? 1 : 0; }
		return sRet;
	}

	/**
	 * Gets the size of the zero fill.
	 *
	 * \return Returns SizeOfZeroFill.
	 **/
	uint32_t CPeTls::ZeroFill() const {
		return uint32_t( FieldValue( MX_F_ZERO_FILL ) );
	}

	/**
	 * Gets the requested alignment.
	 *
	 * \param _ui64Alignment Receives the alignment in bytes (0 if unspecified).
	 * \return Returns true if the encoding is valid.
	 **/
	bool CPeTls::Alignment( uint64_t &_ui64Alignment ) const {
		const uint32_t ui32Code = (uint32_t( FieldValue( MX_F_CHARACTERISTICS ) ) >> 20) & 0xF;
		_ui64Alignment = ui32Code ? (1ULL << (ui32Code - 1)) : 0;
		return ui32Code <= 14;
	}

	/**
	 * Gets the characteristics bits that are not the alignment field.
	 *
	 * \return Returns the reserved bits.
	 **/
	uint32_t CPeTls::ReservedBits() const {
		return uint32_t( FieldValue( MX_F_CHARACTERISTICS ) ) & ~0x00F00000U;
	}

	/**
	 * Gets the relocation row of a field.
	 *
	 * \param _ui32Field The field (MX_FIELD_ID).
	 * \return Returns the row, or nullptr.
	 **/
	const CPeTls::MX_RELOC_ROW * CPeTls::FieldRelocation( uint32_t _ui32Field ) const {
		for ( auto & aRow : m_vRelocs ) {
			if ( aRow.ui32Field == _ui32Field ) { return &aRow; }
		}
		return nullptr;
	}

	/**
	 * Gets the relocation row of a callback slot.
	 *
	 * \param _sCallback The callback.
	 * \return Returns the row, or nullptr.
	 **/
	const CPeTls::MX_RELOC_ROW * CPeTls::CallbackRelocation( size_t _sCallback ) const {
		for ( auto & aRow : m_vRelocs ) {
			if ( aRow.sCallback == _sCallback ) { return &aRow; }
		}
		return nullptr;
	}

	/**
	 * Determines whether the image expects base relocations (ASLR-capable and not stripped).
	 *
	 * \return Returns true if missing relocations are errors.
	 **/
	bool CPeTls::ExpectsRelocations() const {
		return m_rRelocs.Present() && !m_rRelocs.Stripped();
	}

	/**
	 * Finds references to an RVA in the file-backed bytes of the image.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns up to MX_MAX_REFERENCES references.
	 **/
	std::vector<CPeTls::MX_REFERENCE> CPeTls::FindReferences( uint32_t _ui32Rva ) const {
		std::vector<MX_REFERENCE> vRet;
		if ( !m_ppoPe ) { return vRet; }
		const uint64_t ui64Va = m_ui64ImageBase + _ui32Rva;
		const uint32_t ui32Ptr = PointerSize();
		for ( auto & aEntry : m_rRelocs.Entries() ) {
			if ( vRet.size() >= MX_MAX_REFERENCES ) { return vRet; }
			if ( !CPeRelocations::KindIsAddress( aEntry.ui32Kind ) || aEntry.ui32Width < 4 || aEntry.ui32Width > 8 ) { continue; }
			uint8_t ui8Bytes[8] = {};
			if ( m_ppoPe->ReadRelocBytes( aEntry.ui64TargetRva, ui8Bytes, aEntry.ui32Width ) != aEntry.ui32Width ) { continue; }
			uint64_t ui64V = 0;
			for ( uint32_t I = aEntry.ui32Width; I-- > 0; ) { ui64V = (ui64V << 8) | ui8Bytes[I]; }
			if ( ui64V == ui64Va || (aEntry.ui32Width == 4 && ui32Ptr == 8 && ui64V == (ui64Va & 0xFFFFFFFFULL)) ) {
				MX_REFERENCE rRef;
				rRef.ui32Rva = uint32_t( aEntry.ui64TargetRva );
				rRef.ui32Kind = MX_RK_RELOCATION;
				rRef.sSection = aEntry.sTargetSection;
				vRet.push_back( rRef );
			}
		}
		uint64_t ui64Scanned = 0;
		for ( size_t S = 0; S < m_vSections.size() && vRet.size() < MX_MAX_REFERENCES; ++S ) {
			const auto & aSect = m_vSections[S];
			const uint32_t ui32Raw = std::min<uint32_t>( aSect.SizeOfRawData, aSect.Misc.VirtualSize ? std::max<uint32_t>( aSect.Misc.VirtualSize, 0 ) : aSect.SizeOfRawData );
			if ( !ui32Raw || ui64Scanned + ui32Raw > 512ULL * 1024 * 1024 ) { continue; }
			std::vector<uint8_t> vData( ui32Raw );
			if ( !m_ppoPe->ReadFileBytes( aSect.PointerToRawData, vData.data(), ui32Raw ) ) { continue; }
			ui64Scanned += ui32Raw;
			const bool bCode = SectionIsCode( S );
			for ( uint32_t I = 0; I + 4 <= ui32Raw && vRet.size() < MX_MAX_REFERENCES; ++I ) {
				const uint32_t ui32Here = aSect.VirtualAddress + I;
				if ( (I % ui32Ptr) == 0 && I + ui32Ptr <= ui32Raw ) {
					uint64_t ui64V = 0;
					for ( uint32_t J = ui32Ptr; J-- > 0; ) { ui64V = (ui64V << 8) | vData[I+J]; }
					if ( ui64V == ui64Va ) {
						bool bDup = false;
						for ( auto & aRef : vRet ) { bDup = bDup || (aRef.ui32Rva == ui32Here && aRef.ui32Kind == MX_RK_RELOCATION); }
						if ( !bDup ) {
							MX_REFERENCE rRef;
							rRef.ui32Rva = ui32Here;
							rRef.ui32Kind = MX_RK_ABSOLUTE;
							rRef.sSection = S;
							vRet.push_back( rRef );
						}
					}
				}
				if ( bCode && m_bIs64 && (m_ui16Machine == 0x8664) ) {
					const int32_t i32Disp = int32_t( uint32_t( vData[I] ) | (uint32_t( vData[I+1] ) << 8) | (uint32_t( vData[I+2] ) << 16) | (uint32_t( vData[I+3] ) << 24) );
					const int64_t i64Target = int64_t( ui32Here ) + 4 + i32Disp;
					if ( i64Target == int64_t( _ui32Rva ) && I >= 2 ) {
						MX_REFERENCE rRef;
						rRef.ui32Rva = ui32Here;
						rRef.ui32Kind = MX_RK_RIP_RELATIVE;
						rRef.sSection = S;
						vRet.push_back( rRef );
					}
				}
			}
		}
		return vRet;
	}

	/**
	 * Resolves a VA.
	 *
	 * \param _ui64Va The VA.
	 * \return Returns the target.
	 **/
	CPeTls::MX_TARGET CPeTls::ResolveVa( uint64_t _ui64Va ) const {
		if ( _ui64Va < m_ui64ImageBase || _ui64Va - m_ui64ImageBase >= m_ui32SizeOfImage ) { return MX_TARGET(); }
		return ResolveRva( _ui64Va - m_ui64ImageBase );
	}

	/**
	 * Resolves an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the target.
	 **/
	CPeTls::MX_TARGET CPeTls::ResolveRva( uint64_t _ui64Rva ) const {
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
		return tRet;
	}

	/**
	 * Gets the symbol at an RVA from exports or loaded debugging symbols.
	 *
	 * \param _ui32Rva The RVA.
	 * \return Returns the symbol, or empty.
	 **/
	std::string CPeTls::SymbolAt( uint32_t _ui32Rva ) const {
		auto aIt = m_mExports.find( _ui32Rva );
		if ( aIt != m_mExports.end() ) { return aIt->second; }
		if ( !m_ppoPe ) { return std::string(); }
		std::string sName;
		uint32_t ui32Disp = 0;
		if ( CSymbolManager::Instance().Resolve( m_ppoPe->GetPath(), _ui32Rva, sName, ui32Disp ) ) {
			if ( ui32Disp ) {
				const std::wstring wsDisp = Hex( ui32Disp, 1 );
				sName.push_back( '+' );
				for ( wchar_t wcC : wsDisp ) { sName.push_back( char( wcC ) ); }
			}
			return sName;
		}
		return std::string();
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section.
	 * \return Returns the name, or an empty string.
	 **/
	std::wstring CPeTls::SectionName( size_t _sSection ) const {
		std::wstring wsRet;
		if ( _sSection >= m_vSections.size() ) { return wsRet; }
		for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && m_vSections[_sSection].Name[I]; ++I ) {
			const uint8_t ui8C = m_vSections[_sSection].Name[I];
			wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

	/**
	 * Determines whether a section is executable.
	 *
	 * \param _sSection The section.
	 * \return Returns true if the section holds code.
	 **/
	bool CPeTls::SectionIsCode( size_t _sSection ) const {
		return _sSection < m_vSections.size() && (m_vSections[_sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0;
	}

	/**
	 * Determines whether a section is writable.
	 *
	 * \param _sSection The section.
	 * \return Returns true if the section is writable.
	 **/
	bool CPeTls::SectionIsWritable( size_t _sSection ) const {
		return _sSection < m_vSections.size() && (m_vSections[_sSection].Characteristics & MX_IMAGE_SCN_MEM_WRITE) != 0;
	}

	/**
	 * Gets the name of a type.
	 *
	 * \param _ui32Type The type (MX_TYPE).
	 * \return Returns the name.
	 **/
	std::wstring CPeTls::TypeName( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_T_VA : { return _DEC_WS_ACE3992B_VA; }
			case MX_T_SIZE : { return _DEC_WS_57F28B54_Size; }
			default : { return _DEC_WS_1DD0EE5D_Bitfield; }
		}
	}

	/**
	 * Gets the name of a callback status.
	 *
	 * \param _ui32Status The status (MX_CALLBACK_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeTls::CallbackStatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_CS_EXECUTABLE : { return _DEC_WS_99D3D9D1_Executable; }
			case MX_CS_NOT_EXECUTABLE : { return _DEC_WS_E6CE53F6_Not_executable; }
			case MX_CS_OUTSIDE : { return _DEC_WS_03B9E79A_Outside_image; }
			default : { return _DEC_WS_C460914B_Terminator; }
		}
	}

	/**
	 * Gets the name of a relocation status.
	 *
	 * \param _ui32Status The status (MX_RELOC_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeTls::RelocStatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_RS_FOUND : { return _DEC_WS_914FF472_Found; }
			case MX_RS_MISSING : { return _DEC_WS_3F1D4245_Missing; }
			case MX_RS_WIDTH : { return _DEC_WS_0D308EEF_Width_differs; }
			case MX_RS_NOT_NEEDED : { return _DEC_WS_48CAD19F_Not_needed__null_; }
			default : { return _DEC_WS_B4D4C275_Found_in_template; }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \return Returns the name.
	 **/
	std::wstring CPeTls::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_C_TRUNCATED : { return _DEC_WS_AF434F66_Truncated_directory; }
			case MX_C_DIRECTORY : { return _DEC_WS_358E26C1_Directory_address; }
			case MX_C_TEMPLATE_ORDER : { return _DEC_WS_836FFB81_Template_boundaries; }
			case MX_C_TEMPLATE_RANGE : { return _DEC_WS_97414E4A_Template_range; }
			case MX_C_SIZE_OVERFLOW : { return _DEC_WS_8C2BD5D9_TLS_data_size; }
			case MX_C_ALIGNMENT : { return _DEC_WS_25CFB8FB_Alignment_encoding; }
			case MX_C_RESERVED : { return _DEC_WS_D000F36A_Reserved_characteristics; }
			case MX_C_INDEX_POINTER : { return _DEC_WS_A98F0839_TLS_index_pointer; }
			case MX_C_INDEX_WRITABLE : { return _DEC_WS_CFF17BA5_TLS_index_storage; }
			case MX_C_CALLBACK_POINTER : { return _DEC_WS_B97B46CA_Callback_array_pointer; }
			case MX_C_TERMINATOR : { return _DEC_WS_0BD3E8DF_Callback_array_terminator; }
			case MX_C_CALLBACK_RANGE : { return _DEC_WS_0E8AC9F9_Callback_addresses; }
			case MX_C_CALLBACK_EXECUTABLE : { return _DEC_WS_00D57F46_Callback_sections; }
			case MX_C_MISALIGNED : { return _DEC_WS_AE3180B6_Pointer_alignment; }
			default : { return _DEC_WS_432C58FE_Base_relocations; }
		}
	}

	/**
	 * Describes an alignment encoding.
	 *
	 * \param _ui32Code The value of bits 23-20.
	 * \return Returns the alignment text.
	 **/
	std::wstring CPeTls::AlignmentText( uint32_t _ui32Code ) {
		if ( !_ui32Code ) { return _DEC_WS_CC4C3548_Unspecified__default_; }
		if ( _ui32Code > 14 ) { return _DEC_WS_5302DD57_Invalid_encoding__ + Dec( _ui32Code ) + _DEC_WS_90B077E1__; }
		const uint64_t ui64Bytes = 1ULL << (_ui32Code - 1);
		std::wstring wsNum = Dec( ui64Bytes );
		if ( wsNum.size() > 3 ) { wsNum.insert( wsNum.size() - 3, 1, L',' ); }
		return wsNum + (ui64Bytes == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes);
	}

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeTls::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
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
	std::wstring CPeTls::Dec( uint64_t _ui64Value ) {
		std::wstring wsRet;
		do {
			wsRet.push_back( wchar_t( L'0' + (_ui64Value % 10) ) );
			_ui64Value /= 10;
		} while ( _ui64Value );
		std::reverse( wsRet.begin(), wsRet.end() );
		return wsRet;
	}

	/**
	 * Reads the fields.
	 **/
	void CPeTls::ReadFields() {
		const uint32_t P = PointerSize();
		struct MX_DEF {
			std::wstring												wsName;
			uint32_t													ui32Size;
			uint32_t													ui32Type;
			std::wstring												wsDescription;
			std::wstring												wsInterpretation;
		};
		const MX_DEF dDefs[MX_F_TOTAL] = {
			{ _DEC_WS_A9A6C575_StartAddressOfRawData, P, MX_T_VA, _DEC_WS_4BC9751F_Start_of_initialized_template,
				_DEC_WS_14E64E1B_The_VA_of_the_first_byte_of_the_TLS_initialization_template___The_loader_copies_the_bytes_from_here_up_to_EndAddressOfRawData_into_each_thread___s_TLS_block_ },
			{ _DEC_WS_9D796397_EndAddressOfRawData, P, MX_T_VA, _DEC_WS_8C59034F_End_of_template__exclusive_,
				_DEC_WS_AACD14E5_The_VA_just_past_the_last_byte_of_the_template___It_is_an_exclusive_boundary__so_it_does_not_name_a_byte_of_the_template_ },
			{ _DEC_WS_791C9355_AddressOfIndex, P, MX_T_VA, _DEC_WS_CFF17BA5_TLS_index_storage,
				_DEC_WS_22CF0875_The_VA_of_a_DWORD_that_receives_the_TLS_index_the_loader_assigns_to_the_module___The_value_stored_in_the_file_is_not_the_runtime_index_ },
			{ _DEC_WS_D81DE2AF_AddressOfCallBacks, P, MX_T_VA, _DEC_WS_8CAAD084_Null_terminated_callback_array,
				_DEC_WS_A7A1F8B2_The_VA_of_a_null_terminated_array_of_callback_pointers__PIMAGE_TLS_CALLBACK____The_loader_calls_each_one_for_process_and_thread_attach_and_detach_events_ },
			{ _DEC_WS_98548E57_SizeOfZeroFill, 4, MX_T_SIZE, _DEC_WS_0F381B81_Additional_zero_filled_bytes,
				_DEC_WS_A361151D_The_number_of_bytes_appended_to_the_template_in_each_thread___s_TLS_block_and_initialized_to_zero___They_have_no_storage_in_the_file_ },
			{ _DEC_WS_F8F28FC8_Characteristics, 4, MX_T_BITFIELD, _DEC_WS_7EE0D8A4_Alignment_and_reserved_bits,
				_DEC_WS_8F19BE4B_Bits_23___20_encode_the_requested_alignment_of_the_TLS_block__IMAGE_SCN_ALIGN___values___the_other_bits_are_reserved_ },
		};
		uint32_t ui32Off = 0;
		for ( uint32_t I = 0; I < MX_F_TOTAL; ++I ) {
			MX_FIELD fField;
			fField.wsName = dDefs[I].wsName;
			fField.ui32Offset = ui32Off;
			fField.ui32Size = dDefs[I].ui32Size;
			fField.ui32Type = dDefs[I].ui32Type;
			fField.bExclusive = I == MX_F_END;
			fField.wsDescription = dDefs[I].wsDescription;
			fField.wsInterpretation = dDefs[I].wsInterpretation;
			ui32Off += fField.ui32Size;
			fField.bAvailable = fField.ui32Offset + fField.ui32Size <= m_vBytes.size();
			if ( fField.bAvailable ) {
				std::copy( m_vBytes.begin() + fField.ui32Offset, m_vBytes.begin() + fField.ui32Offset + fField.ui32Size, fField.ui8Bytes );
				for ( uint32_t J = fField.ui32Size; J-- > 0; ) { fField.ui64Value = (fField.ui64Value << 8) | fField.ui8Bytes[J]; }
				if ( fField.ui32Type == MX_T_VA && fField.ui64Value ) {
					fField.tTarget = I == MX_F_END ? ResolveVa( fField.ui64Value ? fField.ui64Value - 1 : 0 ) : ResolveVa( fField.ui64Value );
					if ( I == MX_F_END && fField.tTarget.bValid ) {
						fField.tTarget.ui32Rva += 1;
						fField.tTarget.bFile = m_ppoPe && m_ppoPe->RvaToFileOffset( fField.tTarget.ui32Rva, fField.tTarget.ui64Offset );
					}
					if ( !fField.tTarget.bValid ) { fField.vProblems.push_back( _DEC_WS_97D86D06_The_address_is_outside_the_image_at_its_preferred_base_ ); }
				}
			}
			else if ( m_bPresent ) { fField.vProblems.push_back( _DEC_WS_4BE40EFD_The_directory_ends_before_this_field_ ); }
			m_vFields.push_back( std::move( fField ) );
		}
	}

	/**
	 * Reads the template.
	 **/
	void CPeTls::ReadTemplate() {
		const MX_FIELD & fStart = m_vFields[MX_F_START];
		const MX_FIELD & fEnd = m_vFields[MX_F_END];
		if ( !fStart.bAvailable || !fEnd.bAvailable || fEnd.ui64Value < fStart.ui64Value ) { return; }
		m_ui64TemplateSize = fEnd.ui64Value - fStart.ui64Value;
		if ( !m_ui64TemplateSize || !fStart.tTarget.bValid ) { return; }
		const uint64_t ui64Want = std::min<uint64_t>( m_ui64TemplateSize, MX_MAX_TEMPLATE );
		m_vTemplate.assign( size_t( ui64Want ), 0 );
		const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( fStart.tTarget.ui32Rva, m_vTemplate.data(), m_vTemplate.size() );
		m_ui64TemplateFile = std::min<uint64_t>( ui64Got, ui64Want );
	}

	/**
	 * Reads the callback array.
	 **/
	void CPeTls::ReadCallbacks() {
		const MX_FIELD & fCallbacks = m_vFields[MX_F_CALLBACKS];
		if ( !fCallbacks.bAvailable || !fCallbacks.ui64Value || !fCallbacks.tTarget.bValid ) { return; }
		const uint32_t P = PointerSize();
		for ( uint32_t I = 0; I < MX_MAX_CALLBACKS; ++I ) {
			const uint64_t ui64Slot = uint64_t( fCallbacks.tTarget.ui32Rva ) + uint64_t( I ) * P;
			if ( ui64Slot + P > m_ui32SizeOfImage ) { return; }
			MX_CALLBACK cCallback;
			cCallback.ui32Index = I;
			cCallback.ui32SlotRva = uint32_t( ui64Slot );
			cCallback.bSlotFile = m_ppoPe->RvaToFileOffset( ui64Slot, cCallback.ui64SlotOffset );
			const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( ui64Slot, cCallback.ui8Bytes, P );
			if ( ui64Got < P ) {
				if ( ResolveRva( ui64Slot ).sSection == SIZE_MAX || ResolveRva( ui64Slot + P - 1 ).sSection == SIZE_MAX ) { return; }
				for ( uint64_t J = ui64Got; J < P; ++J ) { cCallback.ui8Bytes[J] = 0; }
			}
			for ( uint32_t J = P; J-- > 0; ) { cCallback.ui64Value = (cCallback.ui64Value << 8) | cCallback.ui8Bytes[J]; }
			if ( !cCallback.ui64Value ) {
				cCallback.ui32Status = MX_CS_TERMINATOR;
				m_vCallbacks.push_back( cCallback );
				m_bTerminated = true;
				return;
			}
			cCallback.tTarget = ResolveVa( cCallback.ui64Value );
			if ( m_ui16Machine == 0x01C4 && !cCallback.tTarget.bValid ) { cCallback.tTarget = ResolveVa( cCallback.ui64Value & ~1ULL ); }
			else if ( m_ui16Machine == 0x01C4 && (cCallback.ui64Value & 1) ) { cCallback.tTarget = ResolveVa( cCallback.ui64Value & ~1ULL ); }
			cCallback.ui32Status = !cCallback.tTarget.bValid ? MX_CS_OUTSIDE : (SectionIsCode( cCallback.tTarget.sSection ) ? MX_CS_EXECUTABLE : MX_CS_NOT_EXECUTABLE);
			m_vCallbacks.push_back( cCallback );
		}
		m_bCallbackLimit = true;
	}

	/**
	 * Builds the relocation cross-references.
	 **/
	void CPeTls::CrossReference() {
		std::unordered_map<uint64_t, size_t> mByTarget;
		const auto & vEntries = m_rRelocs.Entries();
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( !vEntries[I].ui32Width || vEntries[I].ui32Kind == CPeRelocations::MX_K_SKIP ) { continue; }
			mByTarget.emplace( vEntries[I].ui64TargetRva, I );
		}
		const uint32_t P = PointerSize();
		auto fRow = [&]( const std::wstring &_wsName, uint32_t _ui32Rva, uint64_t _ui64Value, const MX_TARGET &_tTarget, uint32_t _ui32Field, size_t _sCallback ) {
			MX_RELOC_ROW rRow;
			rRow.wsName = _wsName;
			rRow.ui32StorageRva = _ui32Rva;
			rRow.ui32Width = P;
			rRow.ui64Value = _ui64Value;
			rRow.tTarget = _tTarget;
			rRow.ui32Field = _ui32Field;
			rRow.sCallback = _sCallback;
			auto aIt = mByTarget.find( _ui32Rva );
			if ( aIt != mByTarget.end() ) {
				rRow.sEntry = aIt->second;
				rRow.wsType = m_rRelocs.TypeConstant( vEntries[aIt->second].ui8Type );
				rRow.ui32Status = vEntries[aIt->second].ui32Width == P ? MX_RS_FOUND : MX_RS_WIDTH;
			}
			else { rRow.ui32Status = _ui64Value ? MX_RS_MISSING : MX_RS_NOT_NEEDED; }
			m_vRelocs.push_back( std::move( rRow ) );
		};
		for ( uint32_t I = 0; I < MX_F_ZERO_FILL; ++I ) {
			const MX_FIELD & fField = m_vFields[I];
			if ( !fField.bAvailable ) { continue; }
			fRow( fField.wsName, m_ui32DirRva + fField.ui32Offset, fField.ui64Value, fField.tTarget, I, SIZE_MAX );
		}
		for ( size_t I = 0; I < m_vCallbacks.size(); ++I ) {
			const MX_CALLBACK & cCallback = m_vCallbacks[I];
			if ( cCallback.ui32Status == MX_CS_TERMINATOR ) { continue; }
			fRow( _DEC_WS_FAD7B418_Callback_slot_ + Dec( I ), cCallback.ui32SlotRva, cCallback.ui64Value, cCallback.tTarget, MX_F_TOTAL, I );
		}
		const MX_FIELD & fStart = m_vFields[MX_F_START];
		if ( fStart.tTarget.bValid && m_ui64TemplateSize ) {
			const uint64_t ui64Begin = fStart.tTarget.ui32Rva, ui64End = ui64Begin + m_ui64TemplateSize;
			size_t sAdded = 0;
			for ( size_t I = 0; I < vEntries.size() && sAdded < 4096; ++I ) {
				const auto & aEntry = vEntries[I];
				if ( !aEntry.ui32Width || aEntry.ui32Kind == CPeRelocations::MX_K_SKIP || aEntry.ui64TargetRva < ui64Begin || aEntry.ui64TargetRva >= ui64End ) { continue; }
				MX_RELOC_ROW rRow;
				rRow.wsName = _DEC_WS_AA1A9DD0_Template__ + Hex( aEntry.ui64TargetRva - ui64Begin, 2 );
				rRow.ui32StorageRva = uint32_t( aEntry.ui64TargetRva );
				rRow.ui32Width = aEntry.ui32Width;
				uint8_t ui8Bytes[8] = {};
				const uint32_t ui32W = std::min<uint32_t>( aEntry.ui32Width, 8 );
				if ( m_ppoPe->ReadRelocBytes( aEntry.ui64TargetRva, ui8Bytes, ui32W ) == ui32W ) {
					for ( uint32_t J = ui32W; J-- > 0; ) { rRow.ui64Value = (rRow.ui64Value << 8) | ui8Bytes[J]; }
				}
				rRow.tTarget = CPeRelocations::KindIsAddress( aEntry.ui32Kind ) ? ResolveVa( rRow.ui64Value ) : MX_TARGET();
				rRow.sEntry = I;
				rRow.wsType = m_rRelocs.TypeConstant( aEntry.ui8Type );
				rRow.ui32Status = MX_RS_TEMPLATE;
				m_vRelocs.push_back( std::move( rRow ) );
				++sAdded;
			}
		}
	}

	/**
	 * Fills the checks.
	 **/
	void CPeTls::Validate() {
		if ( !m_bPresent ) {
			for ( uint32_t I = 0; I < MX_C_TOTAL; ++I ) { SetCheck( I, MX_R_NOT_APPLICABLE, 0, _DEC_WS_8AB4D539_There_is_no_TLS_directory_ ); }
			return;
		}
		const uint32_t P = PointerSize();
		if ( m_vBytes.size() < StructureSize() ) { SetCheck( MX_C_TRUNCATED, MX_R_FAIL, 1, _DEC_WS_43266886_Only_ + Dec( m_vBytes.size() ) + _DEC_WS_CA3410D6__of_ + Dec( StructureSize() ) + _DEC_WS_0B3E609D__directory_bytes_are_readable_ ); }
		else if ( m_ui32DirSize && m_ui32DirSize < StructureSize() ) { SetCheck( MX_C_TRUNCATED, MX_R_WARNING, 1, _DEC_WS_CB2BD6FC_The_data_directory_declares_ + Dec( m_ui32DirSize ) + _DEC_WS_323BD4BA__bytes__less_than_the_ + Dec( StructureSize() ) + _DEC_WS_DADB1626__byte_structure__the_loader_reads_the_whole_structure_anyway_ ); }
		else { SetCheck( MX_C_TRUNCATED, MX_R_PASS, 0, _DEC_WS_000B625B_The_ + Dec( StructureSize() ) + _DEC_WS_60F44910__byte_structure_is_complete_ ); }
		if ( uint64_t( m_ui32DirRva ) + StructureSize() > m_ui32SizeOfImage ) { SetCheck( MX_C_DIRECTORY, MX_R_FAIL, 1, _DEC_WS_F5DDAC64_The_directory_extends_beyond_SizeOfImage_ ); }
		else if ( m_sDirSection == SIZE_MAX ) { SetCheck( MX_C_DIRECTORY, MX_R_WARNING, 1, _DEC_WS_F86E2D08_The_directory_is_not_inside_a_section_ ); }
		else { SetCheck( MX_C_DIRECTORY, MX_R_PASS, 0, _DEC_WS_3FD98FC7_The_directory_is_in_ + SectionName( m_sDirSection ) + _DEC_WS_0ED4E242__ ); }
		const MX_FIELD & fStart = m_vFields[MX_F_START];
		const MX_FIELD & fEnd = m_vFields[MX_F_END];
		if ( !fStart.bAvailable || !fEnd.bAvailable ) { SetCheck( MX_C_TEMPLATE_ORDER, MX_R_NOT_APPLICABLE, 0, _DEC_WS_F1F82286_The_template_fields_were_not_read_ ); }
		else if ( fEnd.ui64Value < fStart.ui64Value ) { SetCheck( MX_C_TEMPLATE_ORDER, MX_R_FAIL, 1, _DEC_WS_8F8F95D2_EndAddressOfRawData_precedes_StartAddressOfRawData_ ); }
		else if ( !fStart.ui64Value && !fEnd.ui64Value ) { SetCheck( MX_C_TEMPLATE_ORDER, MX_R_PASS, 0, _DEC_WS_0CC89D3B_There_is_no_initialized_template__both_addresses_are_null__ ); }
		else { SetCheck( MX_C_TEMPLATE_ORDER, MX_R_PASS, 0, _DEC_WS_A7BD30A4_The_template_is_ + Dec( m_ui64TemplateSize ) + _DEC_WS_91AAD3F7__bytes_ ); }
		if ( !m_ui64TemplateSize ) { SetCheck( MX_C_TEMPLATE_RANGE, MX_R_NOT_APPLICABLE, 0, _DEC_WS_8236150A_The_template_is_empty_ ); }
		else if ( !fStart.tTarget.bValid || !fEnd.tTarget.bValid ) { SetCheck( MX_C_TEMPLATE_RANGE, MX_R_FAIL, 1, _DEC_WS_135C3073_The_template_is_outside_the_image_ ); }
		else if ( fStart.tTarget.sSection == SIZE_MAX || ResolveRva( fEnd.tTarget.ui32Rva - 1 ).sSection != fStart.tTarget.sSection ) { SetCheck( MX_C_TEMPLATE_RANGE, MX_R_FAIL, 1, _DEC_WS_737D708C_The_template_is_not_contained_in_one_section_ ); }
		else if ( m_ui64TemplateSize > MX_MAX_TEMPLATE ) { SetCheck( MX_C_TEMPLATE_RANGE, MX_R_WARNING, 1, _DEC_WS_A8E1CC45_The_template_exceeds_64_MiB__only_the_first_64_MiB_were_read_ ); }
		else if ( m_ui64TemplateFile < m_ui64TemplateSize ) {
			SetCheck( MX_C_TEMPLATE_RANGE, MX_R_WARNING, 1, Dec( m_ui64TemplateSize - m_ui64TemplateFile ) + _DEC_WS_06580301__template_bytes_lie_beyond_the_section___s_raw_data__the_loader_maps_them_as_zeros_ );
		}
		else { SetCheck( MX_C_TEMPLATE_RANGE, MX_R_PASS, 0, _DEC_WS_ADE5CA28_The_template_is_file_backed_in_ + SectionName( fStart.tTarget.sSection ) + _DEC_WS_0ED4E242__ ); }
		const uint64_t ui64Block = BlockSize();
		if ( fEnd.ui64Value < fStart.ui64Value || m_ui64TemplateSize > 0xFFFFFFFFULL || ui64Block > 0xFFFFFFFFULL ) { SetCheck( MX_C_SIZE_OVERFLOW, MX_R_FAIL, 1, _DEC_WS_257B2D8B_The_template_size_plus_SizeOfZeroFill_does_not_fit_in_32_bits_ ); }
		else { SetCheck( MX_C_SIZE_OVERFLOW, MX_R_PASS, 0, _DEC_WS_E9F34632_Each_thread_receives_ + Dec( ui64Block ) + _DEC_WS_91AAD3F7__bytes_ ); }
		uint64_t ui64Align = 0;
		const uint32_t ui32Code = (uint32_t( FieldValue( MX_F_CHARACTERISTICS ) ) >> 20) & 0xF;
		if ( !Alignment( ui64Align ) ) { SetCheck( MX_C_ALIGNMENT, MX_R_FAIL, 1, _DEC_WS_8FBDA83F_Bits_23___20_hold_15__which_is_not_a_valid_alignment_ ); }
		else { SetCheck( MX_C_ALIGNMENT, MX_R_PASS, 0, _DEC_WS_3583606C_Alignment__ + AlignmentText( ui32Code ) + _DEC_WS_0ED4E242__ ); }
		if ( ReservedBits() ) { SetCheck( MX_C_RESERVED, MX_R_WARNING, 1, _DEC_WS_BDC0E1EE_Reserved_Characteristics_bits_are_set__ + Hex( ReservedBits(), 8 ) + _DEC_WS_0ED4E242__ ); }
		else { SetCheck( MX_C_RESERVED, MX_R_PASS, 0, _DEC_WS_2FA6F8B6_No_reserved_bits_are_set_ ); }
		const MX_FIELD & fIndex = m_vFields[MX_F_INDEX];
		if ( !fIndex.bAvailable ) { SetCheck( MX_C_INDEX_POINTER, MX_R_NOT_APPLICABLE, 0, _DEC_WS_5F1945B4_AddressOfIndex_was_not_read_ ); }
		else if ( !fIndex.ui64Value ) { SetCheck( MX_C_INDEX_POINTER, MX_R_WARNING, 1, _DEC_WS_BF0E70BA_AddressOfIndex_is_null__the_loader_has_nowhere_to_store_the_index_ ); }
		else if ( !fIndex.tTarget.bValid || uint64_t( fIndex.tTarget.ui32Rva ) + 4 > m_ui32SizeOfImage ) { SetCheck( MX_C_INDEX_POINTER, MX_R_FAIL, 1, _DEC_WS_4F1D0AD0_AddressOfIndex_does_not_point_into_the_image_ ); }
		else { SetCheck( MX_C_INDEX_POINTER, MX_R_PASS, 0, _DEC_WS_3C428152_The_index_storage_is_at_RVA_ + Hex( fIndex.tTarget.ui32Rva, 8 ) + _DEC_WS_0ED4E242__ ); }
		if ( !fIndex.tTarget.bValid ) { SetCheck( MX_C_INDEX_WRITABLE, MX_R_NOT_APPLICABLE, 0, _DEC_WS_43908F9B_There_is_no_valid_index_storage_ ); }
		else if ( !SectionIsWritable( fIndex.tTarget.sSection ) ) { SetCheck( MX_C_INDEX_WRITABLE, MX_R_WARNING, 1, _DEC_WS_9182B32A_The_index_storage_is_in_a_section_that_is_not_writable__ + (fIndex.tTarget.sSection != SIZE_MAX ? SectionName( fIndex.tTarget.sSection ) : _DEC_WS_F7034F85_headers) + _DEC_WS_0DF078E7____the_loader_writes_the_index_there_ ); }
		else { SetCheck( MX_C_INDEX_WRITABLE, MX_R_PASS, 0, _DEC_WS_49D7F7D4_The_index_storage_is_writable__ + SectionName( fIndex.tTarget.sSection ) + _DEC_WS_D94980DB___ ); }
		const MX_FIELD & fCb = m_vFields[MX_F_CALLBACKS];
		if ( !fCb.bAvailable ) { SetCheck( MX_C_CALLBACK_POINTER, MX_R_NOT_APPLICABLE, 0, _DEC_WS_28064F6E_AddressOfCallBacks_was_not_read_ ); }
		else if ( !fCb.ui64Value ) { SetCheck( MX_C_CALLBACK_POINTER, MX_R_PASS, 0, _DEC_WS_AD39251A_There_are_no_callbacks__AddressOfCallBacks_is_null__ ); }
		else if ( !fCb.tTarget.bValid ) { SetCheck( MX_C_CALLBACK_POINTER, MX_R_FAIL, 1, _DEC_WS_E6511D93_AddressOfCallBacks_does_not_point_into_the_image_ ); }
		else { SetCheck( MX_C_CALLBACK_POINTER, MX_R_PASS, 0, _DEC_WS_F6658A8D_The_callback_array_is_at_RVA_ + Hex( fCb.tTarget.ui32Rva, 8 ) + _DEC_WS_0ED4E242__ ); }
		if ( !fCb.ui64Value || !fCb.tTarget.bValid ) { SetCheck( MX_C_TERMINATOR, MX_R_NOT_APPLICABLE, 0, _DEC_WS_6517E2AF_There_is_no_callback_array_ ); }
		else if ( m_bCallbackLimit ) { SetCheck( MX_C_TERMINATOR, MX_R_FAIL, 1, _DEC_WS_2EEA0C81_No_null_terminator_within_ + Dec( MX_MAX_CALLBACKS ) + _DEC_WS_73E4DB1D__entries__the_traversal_stopped_there_ ); }
		else if ( !m_bTerminated ) { SetCheck( MX_C_TERMINATOR, MX_R_FAIL, 1, _DEC_WS_EBDB73C9_The_array_runs_off_readable_data_after_ + Dec( m_vCallbacks.size() ) + _DEC_WS_1DFB4A66__entries_without_a_null_terminator_ ); }
		else { SetCheck( MX_C_TERMINATOR, MX_R_PASS, 0, _DEC_WS_0A1A9638_The_array_ends_with_a_null_pointer_after_ + Dec( CallbackCount() ) + _DEC_WS_033A2CB0__callbacks_ ); }
		size_t sOutside = 0, sNonExec = 0;
		std::wstring wsFirstOut, wsFirstExec;
		for ( auto & aCb : m_vCallbacks ) {
			if ( aCb.ui32Status == MX_CS_OUTSIDE ) {
				if ( !sOutside++ ) { wsFirstOut = _DEC_WS_B9E9316F_Callback_ + Dec( aCb.ui32Index ) + _DEC_WS_E1E89EA7___ + Hex( aCb.ui64Value, P * 2 ) + _DEC_WS_B02267B5___is_outside_the_image_; }
			}
			else if ( aCb.ui32Status == MX_CS_NOT_EXECUTABLE ) {
				if ( !sNonExec++ ) { wsFirstExec = _DEC_WS_B9E9316F_Callback_ + Dec( aCb.ui32Index ) + _DEC_WS_D521C93B__points_into_ + (aCb.tTarget.sSection != SIZE_MAX ? SectionName( aCb.tTarget.sSection ) : _DEC_WS_62A1E25F_the_headers) + _DEC_WS_24B0D0F5___which_is_not_executable_; }
			}
		}
		if ( !CallbackCount() ) {
			SetCheck( MX_C_CALLBACK_RANGE, MX_R_NOT_APPLICABLE, 0, _DEC_WS_B8A6D1ED_There_are_no_callbacks_ );
			SetCheck( MX_C_CALLBACK_EXECUTABLE, MX_R_NOT_APPLICABLE, 0, _DEC_WS_B8A6D1ED_There_are_no_callbacks_ );
		}
		else {
			SetCheck( MX_C_CALLBACK_RANGE, sOutside ? MX_R_FAIL : MX_R_PASS, sOutside, sOutside ? wsFirstOut : _DEC_WS_10B54923_Every_callback_points_into_the_image_ );
			if ( sNonExec ) { SetCheck( MX_C_CALLBACK_EXECUTABLE, MX_R_WARNING, sNonExec, wsFirstExec ); }
			else if ( sOutside ) { SetCheck( MX_C_CALLBACK_EXECUTABLE, MX_R_NOT_APPLICABLE, 0, _DEC_WS_2FF3DA57_Callbacks_outside_the_image_are_reported_by_the_address_check_ ); }
			else { SetCheck( MX_C_CALLBACK_EXECUTABLE, MX_R_PASS, 0, _DEC_WS_5A6C0231_Every_callback_is_in_an_executable_section_ ); }
		}
		size_t sMis = 0;
		std::wstring wsMis;
		if ( m_ui32DirRva % P ) {
			++sMis;
			wsMis = _DEC_WS_8BDC86CF_The_directory_is_not_aligned_to_ + Dec( P ) + _DEC_WS_91AAD3F7__bytes_;
		}
		if ( fCb.tTarget.bValid && (fCb.tTarget.ui32Rva % P) ) {
			if ( !sMis++ ) { wsMis = _DEC_WS_B459CD95_The_callback_array_is_not_aligned_to_ + Dec( P ) + _DEC_WS_91AAD3F7__bytes_; }
		}
		if ( fIndex.tTarget.bValid && (fIndex.tTarget.ui32Rva % 4) ) {
			if ( !sMis++ ) { wsMis = _DEC_WS_27A4D984_The_index_storage_is_not_aligned_to_4_bytes_; }
		}
		SetCheck( MX_C_MISALIGNED, sMis ? MX_R_WARNING : MX_R_PASS, sMis, sMis ? wsMis : _DEC_WS_57EFA1A5_The_directory__callback_array__and_index_storage_are_naturally_aligned_ );
		size_t sMissing = 0, sWidth = 0;
		std::wstring wsMissing;
		for ( auto & aRow : m_vRelocs ) {
			if ( aRow.ui32Status == MX_RS_MISSING ) {
				if ( !sMissing++ ) { wsMissing = aRow.wsName + _DEC_WS_2BC388CA__has_no_base_relocation_; }
			}
			else if ( aRow.ui32Status == MX_RS_WIDTH ) {
				if ( !sWidth++ && wsMissing.empty() ) { wsMissing = aRow.wsName + _DEC_WS_E400ACFC__is_relocated_with_the_wrong_width_; }
			}
		}
		if ( !sMissing && !sWidth ) { SetCheck( MX_C_RELOCATIONS, MX_R_PASS, 0, _DEC_WS_8D0EED85_Every_stored_VA_has_a_matching_base_relocation_ ); }
		else if ( !ExpectsRelocations() ) { SetCheck( MX_C_RELOCATIONS, MX_R_INFO, sMissing + sWidth, wsMissing + _DEC_WS_1B1C7853___The_image_has_no_base_relocations__fixed_base___so_this_is_expected_ ); }
		else { SetCheck( MX_C_RELOCATIONS, sWidth ? MX_R_FAIL : MX_R_WARNING, sMissing + sWidth, wsMissing + _DEC_WS_150E1BDC___If_the_image_is_rebased__the_loader_leaves_this_address_unpatched_ ); }
	}

	/**
	 * Sets a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _ui32Result The result (MX_RESULT).
	 * \param _sCount The number of problems.
	 * \param _wsDetails The description.
	 **/
	void CPeTls::SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails ) {
		if ( _ui32Check >= MX_C_TOTAL ) { return; }
		m_cChecks[_ui32Check].ui32Result = _ui32Result;
		m_cChecks[_ui32Check].sCount = _sCount;
		m_cChecks[_ui32Check].wsDetails = _wsDetails;
	}

	/**
	 * Gets the value of a field.
	 *
	 * \param _ui32Field The field (MX_FIELD_ID).
	 * \return Returns the value, or 0 if the field was not read.
	 **/
	uint64_t CPeTls::FieldValue( uint32_t _ui32Field ) const {
		return (_ui32Field < m_vFields.size() && m_vFields[_ui32Field].bAvailable) ? m_vFields[_ui32Field].ui64Value : 0;
	}

}	// namespace mx
