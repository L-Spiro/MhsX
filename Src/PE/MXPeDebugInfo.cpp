#include "MXPeDebugInfo.h"

#include "../Utilities/MXInflate.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>

namespace mx {

	// == Functions.
	/**
	 * Reads and decodes the debug directory.
	 *
	 * \param _poPe The PE file, which must remain valid while the object is used.
	 * \return Returns true if the directory exists.
	 **/
	bool CPeDebugInfo::Load( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vEntries.clear();
		for ( uint32_t I = 0; I < MX_C_TOTAL; ++I ) {
			m_cChecks[I] = MX_CHECK();
			m_sCheckCounts[I] = 0;
			m_wsCheckFirst[I].clear();
			m_bCheckFail[I] = false;
			m_bCheckUsed[I] = false;
		}
		m_bRepro = m_bExDll = false;
		m_ui32ExDll = 0;
		m_bIs64 = _poPe.Is64() != FALSE;
		m_ui64ImageBase = _poPe.ImageBase();
		m_ui32SizeOfImage = _poPe.SizeOfImage();
		m_vSections = _poPe.Sections();
		m_ui32DirRva = m_ui32DirSize = m_ui32DirRead = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_DEBUG ) {
			m_ui32DirRva = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].VirtualAddress;
			m_ui32DirSize = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].Size;
		}
		m_bPresent = m_ui32DirRva != 0 && m_ui32DirSize != 0;
		m_bDirFile = m_bPresent && _poPe.RvaToFileOffset( m_ui32DirRva, m_ui64DirOffset );
		m_sDirSection = m_bPresent ? SectionForRva( m_ui32DirRva ) : SIZE_MAX;
		if ( m_bPresent ) {
			const uint32_t ui32Count = std::min<uint32_t>( m_ui32DirSize / MX_ENTRY_SIZE, MX_MAX_ENTRIES );
			std::vector<uint8_t> vDir( size_t( ui32Count ) * MX_ENTRY_SIZE );
			const uint64_t ui64Got = vDir.size() ? _poPe.ReadRelocBytes( m_ui32DirRva, vDir.data(), vDir.size() ) : 0;
			m_ui32DirRead = uint32_t( std::min<uint64_t>( ui64Got, vDir.size() ) );
			const uint32_t ui32Read = m_ui32DirRead / MX_ENTRY_SIZE;
			m_vEntries.reserve( ui32Read );
			for ( uint32_t I = 0; I < ui32Read; ++I ) {
				MX_ENTRY eEntry;
				eEntry.ui32Index = I;
				eEntry.ui32RecordRva = m_ui32DirRva + I * MX_ENTRY_SIZE;
				eEntry.bRecordFile = _poPe.RvaToFileOffset( eEntry.ui32RecordRva, eEntry.ui64RecordOffset );
				std::copy( vDir.begin() + size_t( I ) * MX_ENTRY_SIZE, vDir.begin() + size_t( I + 1 ) * MX_ENTRY_SIZE, eEntry.ui8Header );
				const std::vector<uint8_t> vHead( eEntry.ui8Header, eEntry.ui8Header + MX_ENTRY_SIZE );
				eEntry.iddDir.Characteristics = U32( vHead, 0 );
				eEntry.iddDir.TimeDateStamp = U32( vHead, 4 );
				eEntry.iddDir.MajorVersion = U16( vHead, 8 );
				eEntry.iddDir.MinorVersion = U16( vHead, 10 );
				eEntry.iddDir.Type = U32( vHead, 12 );
				eEntry.iddDir.SizeOfData = U32( vHead, 16 );
				eEntry.iddDir.AddressOfRawData = U32( vHead, 20 );
				eEntry.iddDir.PointerToRawData = U32( vHead, 24 );
				ReadPayload( eEntry );
				Decode( eEntry );
				if ( eEntry.iddDir.Type == MX_DT_REPRO ) { m_bRepro = true; }
				m_vEntries.push_back( std::move( eEntry ) );
			}
			for ( auto & aEntry : m_vEntries ) {
				if ( aEntry.iddDir.Type == MX_DT_EMBEDDED_PORTABLE_PDB && aEntry.bPdbId ) {
					const MX_ENTRY * pePortable = nullptr;
					for ( auto & aOther : m_vEntries ) {
						if ( aOther.iddDir.Type == MX_DT_CODEVIEW && aOther.cvCodeView.ui32Format == MX_CV_PORTABLE ) {
							pePortable = &aOther;
							break;
						}
					}
					if ( !pePortable ) { Problem( aEntry, MX_C_PORTABLE_PDB, false, _DEC_WS_4105C1F0_The_image_embeds_a_Portable_PDB__but_no_CodeView_record_describes_a_Portable_PDB_ ); }
					else {
						const bool bGuid = std::equal( pePortable->cvCodeView.ui8Guid, pePortable->cvCodeView.ui8Guid + 16, aEntry.ui8PdbId );
						const bool bStamp = pePortable->iddDir.TimeDateStamp == (uint32_t( aEntry.ui8PdbId[16] ) | (uint32_t( aEntry.ui8PdbId[17] ) << 8) | (uint32_t( aEntry.ui8PdbId[18] ) << 16) | (uint32_t( aEntry.ui8PdbId[19] ) << 24));
						Prop( aEntry, _DEC_WS_8732E058_Matches_CodeView, (bGuid && bStamp) ? (_DEC_WS_9B304983_Yes__entry_ + Dec( pePortable->ui32Index + 1 ) + _DEC_WS_06BC2BAD___GUID_and_stamp_) : (_DEC_WS_ED873AFA_No__entry_ + Dec( pePortable->ui32Index + 1 ) + _DEC_WS_90B077E1__), false );
						if ( !bGuid || !bStamp ) { Problem( aEntry, MX_C_PORTABLE_PDB, false, _DEC_WS_F5E84539_The_embedded_PDB_ID_does_not_match_the_Portable_PDB_CodeView_record_ ); }
					}
				}
				if ( aEntry.bInvalid ) { aEntry.ui32Status = MX_S_INVALID; }
				else if ( aEntry.vProblems.size() ) { aEntry.ui32Status = MX_S_WARNING; }
				else if ( !aEntry.bDecoded && aEntry.iddDir.SizeOfData ) { aEntry.ui32Status = MX_S_UNSUPPORTED; }
				else if ( aEntry.ui32Storage == MX_ST_NONE ) { aEntry.ui32Status = MX_S_MARKER; }
				else if ( aEntry.ui32Storage == MX_ST_FILE_ONLY ) { aEntry.ui32Status = MX_S_FILE_ONLY; }
				else { aEntry.ui32Status = MX_S_OK; }
			}
		}
		Validate();
		return m_bPresent;
	}

	/**
	 * Sets a check (used for the symbol-file checks, which depend on the files found).
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _ui32Result The result (MX_RESULT).
	 * \param _sCount The number of problems.
	 * \param _wsDetails The description.
	 **/
	void CPeDebugInfo::SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails ) {
		if ( _ui32Check >= MX_C_TOTAL ) { return; }
		m_cChecks[_ui32Check].ui32Result = _ui32Result;
		m_cChecks[_ui32Check].sCount = _sCount;
		m_cChecks[_ui32Check].wsDetails = _wsDetails;
	}

	/**
	 * Gets the first decoded CodeView record.
	 *
	 * \return Returns the entry, or nullptr.
	 **/
	const CPeDebugInfo::MX_ENTRY * CPeDebugInfo::CodeViewEntry() const {
		for ( auto & aEntry : m_vEntries ) {
			if ( aEntry.iddDir.Type == MX_DT_CODEVIEW && aEntry.cvCodeView.ui32Format != MX_CV_NONE && aEntry.cvCodeView.ui32Format != MX_CV_OTHER ) { return &aEntry; }
		}
		return nullptr;
	}

	/**
	 * Gets the first decoded PDB checksum.
	 *
	 * \return Returns the entry, or nullptr.
	 **/
	const CPeDebugInfo::MX_ENTRY * CPeDebugInfo::ChecksumEntry() const {
		for ( auto & aEntry : m_vEntries ) {
			if ( aEntry.iddDir.Type == MX_DT_PDB_CHECKSUM && aEntry.cChecksum.bValid ) { return &aEntry; }
		}
		return nullptr;
	}

	/**
	 * Gets the total payload size.
	 *
	 * \return Returns the sum of SizeOfData.
	 **/
	uint64_t CPeDebugInfo::PayloadBytes() const {
		uint64_t ui64Ret = 0;
		for ( auto & aEntry : m_vEntries ) { ui64Ret += aEntry.iddDir.SizeOfData; }
		return ui64Ret;
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section.
	 * \return Returns the name, or an empty string.
	 **/
	std::wstring CPeDebugInfo::SectionName( size_t _sSection ) const {
		std::wstring wsRet;
		if ( _sSection >= m_vSections.size() ) { return wsRet; }
		for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && m_vSections[_sSection].Name[I]; ++I ) {
			const uint8_t ui8C = m_vSections[_sSection].Name[I];
			wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

	/**
	 * Finds the section that contains an RVA.
	 *
	 * \param _ui64Rva The RVA.
	 * \return Returns the section, or SIZE_MAX.
	 **/
	size_t CPeDebugInfo::SectionForRva( uint64_t _ui64Rva ) const {
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const uint64_t ui64Size = std::max<uint64_t>( m_vSections[I].Misc.VirtualSize, m_vSections[I].SizeOfRawData );
			if ( _ui64Rva >= m_vSections[I].VirtualAddress && _ui64Rva - m_vSections[I].VirtualAddress < ui64Size ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Determines whether a section is executable.
	 *
	 * \param _sSection The section.
	 * \return Returns true if the section holds code.
	 **/
	bool CPeDebugInfo::SectionIsCode( size_t _sSection ) const {
		return _sSection < m_vSections.size() && (m_vSections[_sSection].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) != 0;
	}

	/**
	 * Gets the name of a debug type.
	 *
	 * \param _ui32Type The type.
	 * \return Returns the symbolic name (such as CODEVIEW).
	 **/
	std::wstring CPeDebugInfo::TypeName( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_DT_UNKNOWN : { return _DEC_WS_926359DD_UNKNOWN; }
			case MX_DT_COFF : { return _DEC_WS_EABFEE14_COFF; }
			case MX_DT_CODEVIEW : { return _DEC_WS_9D851992_CODEVIEW; }
			case MX_DT_FPO : { return _DEC_WS_D78E2935_FPO; }
			case MX_DT_MISC : { return _DEC_WS_4932F70E_MISC; }
			case MX_DT_EXCEPTION : { return _DEC_WS_3B0B9082_EXCEPTION; }
			case MX_DT_FIXUP : { return _DEC_WS_3985CAAE_FIXUP; }
			case MX_DT_OMAP_TO_SRC : { return _DEC_WS_DB518891_OMAP_TO_SRC; }
			case MX_DT_OMAP_FROM_SRC : { return _DEC_WS_A765CD96_OMAP_FROM_SRC; }
			case MX_DT_BORLAND : { return _DEC_WS_4DF4784C_BORLAND; }
			case MX_DT_RESERVED10 : { return _DEC_WS_CA3CFF2A_RESERVED10; }
			case MX_DT_CLSID : { return _DEC_WS_3643D32D_CLSID; }
			case MX_DT_VC_FEATURE : { return _DEC_WS_816714D3_VC_FEATURE; }
			case MX_DT_POGO : { return _DEC_WS_C8D49F80_POGO; }
			case MX_DT_ILTCG : { return _DEC_WS_1A5A6439_ILTCG; }
			case MX_DT_MPX : { return _DEC_WS_58084313_MPX; }
			case MX_DT_REPRO : { return _DEC_WS_2A698EDE_REPRO; }
			case MX_DT_EMBEDDED_PORTABLE_PDB : { return _DEC_WS_419D247A_EMBEDDED_PORTABLE_PDB; }
			case MX_DT_SPGO : { return _DEC_WS_CD1BD423_SPGO; }
			case MX_DT_PDB_CHECKSUM : { return _DEC_WS_6BE5338B_PDB_CHECKSUM; }
			case MX_DT_EX_DLLCHARACTERISTICS : { return _DEC_WS_59D8EAD1_EX_DLLCHARACTERISTICS; }
			default : { return _DEC_WS_A7D207AB_TYPE_ + Dec( _ui32Type ); }
		}
	}

	/**
	 * Gets a description of a debug type.
	 *
	 * \param _ui32Type The type.
	 * \return Returns what the type contains.
	 **/
	std::wstring CPeDebugInfo::TypeMeaning( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_DT_UNKNOWN : { return _DEC_WS_F518F6DB_Unrecognized_or_unspecified_data_; }
			case MX_DT_COFF : { return _DEC_WS_6618DB47_COFF_debugging_information__symbols_and_line_numbers__; }
			case MX_DT_CODEVIEW : { return _DEC_WS_A7AE1B3C_CodeView_debugging_information_and_the_PDB_reference_; }
			case MX_DT_FPO : { return _DEC_WS_E44EBE76_Frame_pointer_omission_information_; }
			case MX_DT_MISC : { return _DEC_WS_106A7E48_Miscellaneous_data__including_the_name_of_a_legacy__dbg_file_; }
			case MX_DT_EXCEPTION : { return _DEC_WS_9FCAE95A_A_copy_of_the_exception_directory___pdata__; }
			case MX_DT_FIXUP : { return _DEC_WS_0A5AC3F9_Reserved_fixup_information_; }
			case MX_DT_OMAP_TO_SRC : { return _DEC_WS_94DF0596_Address_mapping_from_the_image_to_the_original_layout_; }
			case MX_DT_OMAP_FROM_SRC : { return _DEC_WS_F91F2A11_Address_mapping_from_the_original_layout_to_the_image_; }
			case MX_DT_BORLAND : { return _DEC_WS_275C1334_Borland_debugging_information_; }
			case MX_DT_CLSID : { return _DEC_WS_1F275702_Reserved_CLSID_information_; }
			case MX_DT_VC_FEATURE : { return _DEC_WS_EB19B8F6_Visual_C___feature_counts_; }
			case MX_DT_POGO : { return _DEC_WS_665256C6_Linker_contribution_ranges__profile_guided_and_link_time_code_generation__; }
			case MX_DT_ILTCG : { return _DEC_WS_D0C6F02E_Incremental_link_time_code_generation_marker_; }
			case MX_DT_MPX : { return _DEC_WS_901CED7C_Intel_MPX_metadata_; }
			case MX_DT_REPRO : { return _DEC_WS_5CF7442A_Reproducible_build_marker__timestamps_are_derived_from_a_hash_; }
			case MX_DT_EMBEDDED_PORTABLE_PDB : { return _DEC_WS_8DB0C5A3_A_compressed_Portable_PDB_embedded_in_the_image_; }
			case MX_DT_SPGO : { return _DEC_WS_985CE3DB_Sample_based_profile_guided_optimization_data_; }
			case MX_DT_PDB_CHECKSUM : { return _DEC_WS_32156C70_A_cryptographic_hash_of_the_matching_symbol_file_; }
			case MX_DT_EX_DLLCHARACTERISTICS : { return _DEC_WS_5707F8CD_Extended_DLL_characteristics__compatibility_flags__; }
			default : { return _DEC_WS_84C4317A_Reserved_or_undocumented_type_; }
		}
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui32Status The status (MX_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeDebugInfo::StatusName( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_S_OK : { return _DEC_WS_D736D92D_OK; }
			case MX_S_FILE_ONLY : { return _DEC_WS_9056AE83_File_only; }
			case MX_S_MARKER : { return _DEC_WS_856325C8_Marker; }
			case MX_S_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			case MX_S_INVALID : { return _DEC_WS_3424431C_Invalid; }
			default : { return _DEC_WS_BC6D3BE3_Unsupported; }
		}
	}

	/**
	 * Gets the name of a storage class.
	 *
	 * \param _ui32Storage The storage (MX_STORAGE).
	 * \return Returns the name.
	 **/
	std::wstring CPeDebugInfo::StorageName( uint32_t _ui32Storage ) {
		switch ( _ui32Storage ) {
			case MX_ST_MAPPED : { return _DEC_WS_5009CD75_Mapped_data__loaded_with_the_image_; }
			case MX_ST_FILE_ONLY : { return _DEC_WS_C6194C7A_File_only_data__not_mapped_; }
			default : { return _DEC_WS_C615C62D_No_payload; }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECKS).
	 * \return Returns the name.
	 **/
	std::wstring CPeDebugInfo::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_C_DIRECTORY : { return _DEC_WS_B3FD7491_Debug_directory_address; }
			case MX_C_SIZE_MULTIPLE : { return _DEC_WS_37F1224E_Directory_size; }
			case MX_C_TRUNCATED : { return _DEC_WS_EB3DA4F8_Truncated_entries; }
			case MX_C_PAYLOAD_BOUNDS : { return _DEC_WS_BE7B25B0_Payload_bounds; }
			case MX_C_RVA_OFFSET : { return _DEC_WS_2225D80E_RVA_and_file_offset_pairs; }
			case MX_C_CODEVIEW_SIGNATURE : { return _DEC_WS_28252636_CodeView_signature; }
			case MX_C_CODEVIEW_FIELDS : { return _DEC_WS_80B2784A_CodeView_GUID_and_age; }
			case MX_C_PDB_PATH : { return _DEC_WS_2901ADB5_PDB_path; }
			case MX_C_SYMBOL_IDENTITY : { return _DEC_WS_5123030B_Symbol_file_identity; }
			case MX_C_SYMBOL_CHECKSUM : { return _DEC_WS_E5D93555_Symbol_file_checksum; }
			case MX_C_POGO : { return _DEC_WS_759C7B20_POGO_contribution_ranges; }
			case MX_C_OMAP : { return _DEC_WS_2384AE49_OMAP_tables; }
			case MX_C_PORTABLE_PDB : { return _DEC_WS_49D0D3B3_Embedded_Portable_PDB; }
			case MX_C_UNKNOWN_TYPES : { return _DEC_WS_EBEF0135_Unknown_or_unsupported_types; }
			default : { return _DEC_WS_8577C215_Reproducible_build_hash; }
		}
	}

	/**
	 * Formats a GUID stored in little-endian Windows layout.
	 *
	 * \param _pui8Guid The 16 bytes.
	 * \return Returns the GUID (such as 6F22B8D1-A7C2-4D3E-9A5B-64C203E64CF9).
	 **/
	std::wstring CPeDebugInfo::GuidText( const uint8_t * _pui8Guid ) {
		const uint8_t ui8Order[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 };
		std::wstring wsRet;
		for ( size_t I = 0; I < 16; ++I ) {
			if ( I == 4 || I == 6 || I == 8 || I == 10 ) { wsRet.push_back( L'-' ); }
			wsRet += HexString( &_pui8Guid[ui8Order[I]], 1 );
		}
		return wsRet;
	}

	/**
	 * Gets the symbol-store key of a CodeView record.
	 *
	 * \param _cvCodeView The record.
	 * \return Returns the key, or an empty string.
	 **/
	std::wstring CPeDebugInfo::SymbolStoreKey( const MX_CODEVIEW &_cvCodeView ) {
		std::wstring wsRet;
		if ( _cvCodeView.ui32Format == MX_CV_RSDS || _cvCodeView.ui32Format == MX_CV_PORTABLE ) {
			for ( wchar_t wcChar : GuidText( _cvCodeView.ui8Guid ) ) {
				if ( wcChar != L'-' ) { wsRet.push_back( wcChar ); }
			}
			if ( _cvCodeView.ui32Format == MX_CV_PORTABLE ) {
				wsRet += Hex( _cvCodeView.ui32TimeDateStamp, 8 ).substr( 2 );
				return wsRet;
			}
			wsRet += Hex( _cvCodeView.ui32Age, 1 ).substr( 2 );
		}
		else if ( _cvCodeView.ui32Format == MX_CV_NB10 ) {
			wsRet = Hex( _cvCodeView.ui32PdbSignature, 8 ).substr( 2 ) + Hex( _cvCodeView.ui32Age, 1 ).substr( 2 );
		}
		return wsRet;
	}

	/**
	 * Gets the file name of a recorded PDB path.
	 *
	 * \param _sPath The path (UTF-8).
	 * \return Returns the part after the last slash or backslash.
	 **/
	std::wstring CPeDebugInfo::PdbFileName( const std::string &_sPath ) {
		const std::wstring wsPath = Utf8( _sPath );
		size_t sStart = 0;
		for ( size_t I = 0; I < wsPath.size(); ++I ) {
			if ( wsPath[I] == L'\\' || wsPath[I] == L'/' ) { sStart = I + 1; }
		}
		return wsPath.substr( sStart );
	}

	/**
	 * Converts UTF-8 to UTF-16.
	 *
	 * \param _sText The text.
	 * \return Returns the text, with invalid sequences replaced by U+FFFD.
	 **/
	std::wstring CPeDebugInfo::Utf8( const std::string &_sText ) {
		std::wstring wsRet;
		wsRet.reserve( _sText.size() );
		size_t I = 0;
		while ( I < _sText.size() ) {
			const uint8_t ui8C = uint8_t( _sText[I] );
			uint32_t ui32Cp = 0xFFFD;
			size_t sLen = 1;
			if ( ui8C < 0x80 ) { ui32Cp = ui8C; }
			else if ( (ui8C & 0xE0) == 0xC0 ) { sLen = 2; ui32Cp = ui8C & 0x1F; }
			else if ( (ui8C & 0xF0) == 0xE0 ) { sLen = 3; ui32Cp = ui8C & 0x0F; }
			else if ( (ui8C & 0xF8) == 0xF0 ) { sLen = 4; ui32Cp = ui8C & 0x07; }
			else { sLen = 0; }
			bool bOk = sLen != 0 && I + sLen <= _sText.size();
			for ( size_t J = 1; bOk && J < sLen; ++J ) {
				const uint8_t ui8N = uint8_t( _sText[I+J] );
				if ( (ui8N & 0xC0) != 0x80 ) { bOk = false; break; }
				ui32Cp = (ui32Cp << 6) | (ui8N & 0x3F);
			}
			if ( bOk && ((sLen == 2 && ui32Cp < 0x80) || (sLen == 3 && ui32Cp < 0x800) || (sLen == 4 && (ui32Cp < 0x10000 || ui32Cp > 0x10FFFF)) || (ui32Cp >= 0xD800 && ui32Cp <= 0xDFFF)) ) { bOk = false; }
			if ( !bOk ) {
				wsRet.push_back( wchar_t( 0xFFFD ) );
				++I;
				continue;
			}
			if ( ui32Cp >= 0x10000 ) {
				ui32Cp -= 0x10000;
				wsRet.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
				wsRet.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
			}
			else { wsRet.push_back( wchar_t( ui32Cp ) ); }
			I += sLen;
		}
		return wsRet;
	}

	/**
	 * Formats a timestamp.
	 *
	 * \param _ui32Stamp Seconds since 1970-01-01 UTC.
	 * \return Returns the date and time.
	 **/
	std::wstring CPeDebugInfo::DateText( uint32_t _ui32Stamp ) {
		int64_t i64Days = int64_t( _ui32Stamp / 86400 ) + 719468;
		const uint32_t ui32Secs = _ui32Stamp % 86400;
		const int64_t i64Era = i64Days / 146097;
		const uint32_t ui32Doe = uint32_t( i64Days - i64Era * 146097 );
		const uint32_t ui32Yoe = (ui32Doe - ui32Doe / 1460 + ui32Doe / 36524 - ui32Doe / 146096) / 365;
		int64_t i64Year = int64_t( ui32Yoe ) + i64Era * 400;
		const uint32_t ui32Doy = ui32Doe - (365 * ui32Yoe + ui32Yoe / 4 - ui32Yoe / 100);
		const uint32_t ui32Mp = (5 * ui32Doy + 2) / 153;
		const uint32_t ui32Day = ui32Doy - (153 * ui32Mp + 2) / 5 + 1;
		const uint32_t ui32Month = ui32Mp < 10 ? ui32Mp + 3 : ui32Mp - 9;
		if ( ui32Month <= 2 ) { ++i64Year; }
		auto fPad = []( uint64_t _ui64V, size_t _sW ) {
			std::wstring wsRet = Dec( _ui64V );
			while ( wsRet.size() < _sW ) { wsRet.insert( wsRet.begin(), L'0' ); }
			return wsRet;
		};
		return fPad( uint64_t( i64Year ), 4 ) + _DEC_WS_97DDB3F8__ + fPad( ui32Month, 2 ) + _DEC_WS_97DDB3F8__ + fPad( ui32Day, 2 ) + _DEC_WS_E96CCF45__ + fPad( ui32Secs / 3600, 2 ) + _DEC_WS_140E363F__ + fPad( (ui32Secs / 60) % 60, 2 ) + _DEC_WS_140E363F__ +
			fPad( ui32Secs % 60, 2 ) + _DEC_WS_DA031403__UTC;
	}

	/**
	 * Suggests a file extension for extracted data.
	 *
	 * \param _eEntry The entry.
	 * \return Returns the extension with its dot.
	 **/
	std::wstring CPeDebugInfo::ExtensionFor( const MX_ENTRY &_eEntry ) {
		switch ( _eEntry.iddDir.Type ) {
			case MX_DT_CODEVIEW : { return _DEC_WS_3A245E95__cv; }
			case MX_DT_COFF : { return _DEC_WS_45BDBAC4__coff; }
			case MX_DT_FPO : { return _DEC_WS_DFC1B5BC__fpo; }
			case MX_DT_MISC : { return _DEC_WS_E630A3DE__misc; }
			case MX_DT_OMAP_TO_SRC : {}				MX_FALLTHROUGH
			case MX_DT_OMAP_FROM_SRC : { return _DEC_WS_B77AF284__omap; }
			case MX_DT_POGO : { return _DEC_WS_67D6CB50__pogo; }
			case MX_DT_REPRO : { return _DEC_WS_977B7E96__repro; }
			case MX_DT_EMBEDDED_PORTABLE_PDB : { return _DEC_WS_87438F21__mpdb; }
			case MX_DT_PDB_CHECKSUM : { return _DEC_WS_E5DDABE3__pdbhash; }
			default : { return _DEC_WS_34CF84EE__bin; }
		}
	}

	/**
	 * Formats bytes as hexadecimal pairs without separators.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sLen The number of bytes.
	 * \return Returns the text.
	 **/
	std::wstring CPeDebugInfo::HexString( const uint8_t * _pui8Bytes, size_t _sLen ) {
		const wchar_t wcDigits[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F' };
		std::wstring wsRet;
		wsRet.reserve( _sLen * 2 );
		for ( size_t I = 0; I < _sLen; ++I ) {
			wsRet.push_back( wcDigits[_pui8Bytes[I] >> 4] );
			wsRet.push_back( wcDigits[_pui8Bytes[I] & 0xF] );
		}
		return wsRet;
	}

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeDebugInfo::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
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
	std::wstring CPeDebugInfo::Dec( uint64_t _ui64Value ) {
		std::wstring wsRet;
		do {
			wsRet.push_back( wchar_t( L'0' + (_ui64Value % 10) ) );
			_ui64Value /= 10;
		} while ( _ui64Value );
		std::reverse( wsRet.begin(), wsRet.end() );
		return wsRet;
	}

	/**
	 * Reads the payload of an entry and classifies its storage.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::ReadPayload( MX_ENTRY &_eEntry ) {
		const MX_IMAGE_DEBUG_DIRECTORY & iddDir = _eEntry.iddDir;
		const uint64_t ui64FileSize = m_ppoPe->FileSize();
		m_bCheckUsed[MX_C_PAYLOAD_BOUNDS] = true;
		if ( iddDir.SizeOfData == 0 ) {
			_eEntry.ui32Storage = MX_ST_NONE;
			_eEntry.bPayloadComplete = true;
			if ( iddDir.AddressOfRawData || iddDir.PointerToRawData ) {
				Problem( _eEntry, MX_C_RVA_OFFSET, false, _DEC_WS_B6F99630_SizeOfData_is_zero__but_the_record_still_has_a_payload_address_ );
			}
			return;
		}
		if ( iddDir.AddressOfRawData ) {
			_eEntry.ui32Storage = MX_ST_MAPPED;
			_eEntry.sSection = SectionForRva( iddDir.AddressOfRawData );
			if ( uint64_t( iddDir.AddressOfRawData ) + iddDir.SizeOfData > m_ui32SizeOfImage ) {
				Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, !iddDir.PointerToRawData, _DEC_WS_15F31FE3_AddressOfRawData_and_SizeOfData_extend_beyond_SizeOfImage_ );
			}
		}
		else if ( iddDir.PointerToRawData ) {
			_eEntry.ui32Storage = MX_ST_FILE_ONLY;
			for ( size_t I = 0; I < m_vSections.size(); ++I ) {
				if ( iddDir.PointerToRawData >= m_vSections[I].PointerToRawData && iddDir.PointerToRawData - m_vSections[I].PointerToRawData < m_vSections[I].SizeOfRawData ) {
					_eEntry.sSection = I;
					break;
				}
			}
		}
		else {
			_eEntry.ui32Storage = MX_ST_NONE;
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, true, _DEC_WS_C03E7FDB_SizeOfData_is_ + Dec( iddDir.SizeOfData ) + _DEC_WS_F312F692___but_both_AddressOfRawData_and_PointerToRawData_are_zero_ );
			return;
		}
		if ( iddDir.AddressOfRawData && iddDir.PointerToRawData ) {
			m_bCheckUsed[MX_C_RVA_OFFSET] = true;
			uint64_t ui64Mapped = 0;
			if ( !m_ppoPe->RvaToFileOffset( iddDir.AddressOfRawData, ui64Mapped ) ) {
				Problem( _eEntry, MX_C_RVA_OFFSET, false, _DEC_WS_B5E13595_AddressOfRawData_does_not_map_to_file_bytes__but_PointerToRawData_is_ + Hex( iddDir.PointerToRawData, 8 ) + _DEC_WS_0ED4E242__ );
			}
			else if ( ui64Mapped != iddDir.PointerToRawData ) {
				Problem( _eEntry, MX_C_RVA_OFFSET, false, _DEC_WS_CB1E6F12_AddressOfRawData_maps_to_file_offset_ + Hex( ui64Mapped, 8 ) + _DEC_WS_87126910___but_PointerToRawData_is_ + Hex( iddDir.PointerToRawData, 8 ) + _DEC_WS_0ED4E242__ );
			}
		}
		const uint32_t ui32Want = std::min<uint32_t>( iddDir.SizeOfData, MX_MAX_PAYLOAD );
		std::vector<uint8_t> vBytes;
		bool bRead = false;
		if ( iddDir.PointerToRawData && iddDir.PointerToRawData < ui64FileSize ) {
			const uint64_t ui64Avail = ui64FileSize - iddDir.PointerToRawData;
			const uint32_t ui32Len = uint32_t( std::min<uint64_t>( ui32Want, ui64Avail ) );
			vBytes.resize( ui32Len );
			if ( m_ppoPe->ReadFileBytes( iddDir.PointerToRawData, vBytes.data(), ui32Len ) ) {
				bRead = true;
				_eEntry.bPayloadFile = true;
				_eEntry.ui64PayloadOffset = iddDir.PointerToRawData;
			}
			if ( uint64_t( iddDir.PointerToRawData ) + iddDir.SizeOfData > ui64FileSize ) {
				Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, !iddDir.AddressOfRawData, _DEC_WS_93BD97C1_The_payload_extends_ + Dec( uint64_t( iddDir.PointerToRawData ) + iddDir.SizeOfData - ui64FileSize ) + _DEC_WS_0915AA50__bytes_beyond_the_end_of_the_file_ );
			}
		}
		else if ( iddDir.PointerToRawData ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, !iddDir.AddressOfRawData, _DEC_WS_27DAB177_PointerToRawData_is_beyond_the_end_of_the_file_ );
		}
		if ( (!bRead || vBytes.size() < ui32Want) && iddDir.AddressOfRawData ) {
			std::vector<uint8_t> vMapped( ui32Want );
			const uint64_t ui64Got = m_ppoPe->ReadRelocBytes( iddDir.AddressOfRawData, vMapped.data(), ui32Want );
			if ( ui64Got > vBytes.size() ) {
				vMapped.resize( size_t( std::min<uint64_t>( ui64Got, ui32Want ) ) );
				vBytes = std::move( vMapped );
				bRead = true;
				uint64_t ui64Off = 0;
				_eEntry.bPayloadFile = m_ppoPe->RvaToFileOffset( iddDir.AddressOfRawData, ui64Off );
				_eEntry.ui64PayloadOffset = ui64Off;
			}
		}
		if ( !bRead ) { vBytes.clear(); }
		_eEntry.bPayloadComplete = vBytes.size() == iddDir.SizeOfData;
		_eEntry.vPayload = std::move( vBytes );
		if ( !_eEntry.bPayloadComplete && iddDir.SizeOfData <= MX_MAX_PAYLOAD && _eEntry.vProblems.empty() ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, _eEntry.vPayload.empty(), _DEC_WS_43266886_Only_ + Dec( _eEntry.vPayload.size() ) + _DEC_WS_CA3410D6__of_ + Dec( iddDir.SizeOfData ) + _DEC_WS_06DC8B12__payload_bytes_could_be_read_ );
		}
	}

	/**
	 * Decodes the payload of an entry.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::Decode( MX_ENTRY &_eEntry ) {
		const uint32_t ui32Type = _eEntry.iddDir.Type;
		_eEntry.bDecoded = true;
		if ( _eEntry.bInvalid && _eEntry.vPayload.empty() && _eEntry.iddDir.SizeOfData ) {
			_eEntry.wsDecodedTitle = TypeName( ui32Type );
			_eEntry.wsDescription = _DEC_WS_00D6BA71_Payload_not_readable;
			Prop( _eEntry, _DEC_WS_4D8C7321_Contents, TypeMeaning( ui32Type ), false );
			return;
		}
		switch ( ui32Type ) {
			case MX_DT_CODEVIEW : { DecodeCodeView( _eEntry ); break; }
			case MX_DT_POGO : { DecodePogo( _eEntry ); break; }
			case MX_DT_REPRO : { DecodeRepro( _eEntry ); break; }
			case MX_DT_PDB_CHECKSUM : { DecodeChecksum( _eEntry ); break; }
			case MX_DT_EX_DLLCHARACTERISTICS : { DecodeExDll( _eEntry ); break; }
			case MX_DT_VC_FEATURE : { DecodeVcFeature( _eEntry ); break; }
			case MX_DT_FPO : { DecodeFpo( _eEntry ); break; }
			case MX_DT_OMAP_TO_SRC : {}			MX_FALLTHROUGH
			case MX_DT_OMAP_FROM_SRC : { DecodeOmap( _eEntry ); break; }
			case MX_DT_MISC : { DecodeMisc( _eEntry ); break; }
			case MX_DT_COFF : { DecodeCoff( _eEntry ); break; }
			case MX_DT_EMBEDDED_PORTABLE_PDB : { DecodePortablePdb( _eEntry ); break; }
			case MX_DT_ILTCG : {
				_eEntry.wsDecodedTitle = _DEC_WS_208E49FD_Incremental_LTCG;
				_eEntry.wsDescription = _eEntry.iddDir.SizeOfData ? (Dec( _eEntry.iddDir.SizeOfData ) + _DEC_WS_DC9E57F3__bytes_of_incremental_LTCG_data) : _DEC_WS_E2C6C6CF_Incremental_LTCG_marker;
				Prop( _eEntry, _DEC_WS_F08CC99E_Meaning, _DEC_WS_5A1E2582_The_image_was_linked_with_incremental_link_time_code_generation_, false );
				if ( _eEntry.iddDir.SizeOfData ) {
					_eEntry.bDecoded = false;
					Segment( _eEntry, 0, uint32_t( _eEntry.vPayload.size() ), MX_SK_UNKNOWN, _DEC_WS_0DC15C5D_Data );
				}
				break;
			}
			default : {
				_eEntry.bDecoded = false;
				_eEntry.wsDecodedTitle = TypeName( ui32Type );
				_eEntry.wsDescription = _eEntry.iddDir.SizeOfData ? (Dec( _eEntry.iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes + _DEC_WS_BF467AFD___no_decoder_) : _DEC_WS_450747E4_Empty_record;
				Prop( _eEntry, _DEC_WS_4D8C7321_Contents, TypeMeaning( ui32Type ), false );
				Prop( _eEntry, _DEC_WS_2199163B_Decoder, _DEC_WS_F00B3AFE_None__inspect_the_raw_bytes_, false );
				if ( _eEntry.vPayload.size() ) { Segment( _eEntry, 0, uint32_t( _eEntry.vPayload.size() ), MX_SK_UNKNOWN, _DEC_WS_8D915389_Payload ); }
				m_bCheckUsed[MX_C_UNKNOWN_TYPES] = true;
				++m_sCheckCounts[MX_C_UNKNOWN_TYPES];
				if ( m_wsCheckFirst[MX_C_UNKNOWN_TYPES].empty() ) { m_wsCheckFirst[MX_C_UNKNOWN_TYPES] = _DEC_WS_BEEE9AD2_Entry_ + Dec( _eEntry.ui32Index + 1 ) + _DEC_WS_E07159DC__has_type_ + TypeName( ui32Type ) + _DEC_WS_E1E89EA7___ + Dec( ui32Type ) + _DEC_WS_4D62D987____which_has_no_decoder_; }
			}
		}
	}

	/**
	 * Decodes a CodeView record.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeCodeView( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		MX_CODEVIEW & cvCv = _eEntry.cvCodeView;
		cvCv.ui32TimeDateStamp = _eEntry.iddDir.TimeDateStamp;
		m_bCheckUsed[MX_C_CODEVIEW_SIGNATURE] = true;
		if ( vP.size() < 4 ) {
			_eEntry.wsDecodedTitle = _DEC_WS_02F248B6_CodeView;
			_eEntry.wsDescription = _DEC_WS_DBB5976D_Truncated_CodeView_record;
			Problem( _eEntry, MX_C_CODEVIEW_SIGNATURE, true, _DEC_WS_5FB3E6A5_The_CodeView_record_is_too_small_to_hold_a_signature_ );
			return;
		}
		cvCv.ui32Signature = U32( vP, 0 );
		auto fPath = [&]( uint32_t _ui32Start ) {
			m_bCheckUsed[MX_C_PDB_PATH] = true;
			size_t sEnd = _ui32Start;
			while ( sEnd < vP.size() && vP[sEnd] ) { ++sEnd; }
			cvCv.bTerminated = sEnd < vP.size();
			if ( _ui32Start < vP.size() ) { cvCv.sPath.assign( reinterpret_cast<const char *>(vP.data()) + _ui32Start, sEnd - _ui32Start ); }
			if ( _ui32Start <= vP.size() ) { Segment( _eEntry, _ui32Start, uint32_t( std::min<size_t>( sEnd + (cvCv.bTerminated ? 1 : 0), vP.size() ) - _ui32Start ), MX_SK_TEXT, _DEC_WS_2901ADB5_PDB_path ); }
			if ( !cvCv.bTerminated ) { Problem( _eEntry, MX_C_PDB_PATH, false, _DEC_WS_E395322E_The_PDB_path_is_not_null_terminated_inside_the_payload_ ); }
			else if ( sEnd + 1 < vP.size() ) { Segment( _eEntry, uint32_t( sEnd + 1 ), uint32_t( vP.size() - sEnd - 1 ), MX_SK_PADDING, _DEC_WS_CA491992_Padding ); }
			if ( cvCv.sPath.empty() ) { Problem( _eEntry, MX_C_PDB_PATH, false, _DEC_WS_ED429BB6_The_PDB_path_is_empty_ ); }
		};
		if ( cvCv.ui32Signature == 0x53445352 ) {
			m_bCheckUsed[MX_C_CODEVIEW_FIELDS] = true;
			const bool bPortable = _eEntry.iddDir.MajorVersion == 0x0100 && _eEntry.iddDir.MinorVersion == 0x504D;
			cvCv.ui32Format = bPortable ? MX_CV_PORTABLE : MX_CV_RSDS;
			_eEntry.wsDecodedTitle = bPortable ? _DEC_WS_6EBDB8CF_CodeView____Portable_PDB__RSDS_ : _DEC_WS_4BDF4DD1_CodeView____PDB_7_0__RSDS_;
			Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
			if ( vP.size() < 24 ) {
				Problem( _eEntry, MX_C_CODEVIEW_FIELDS, true, _DEC_WS_90FA65D3_The_RSDS_record_is_truncated_before_the_end_of_its_GUID_and_age__ + Dec( vP.size() ) + _DEC_WS_6C8BED10__of_24_bytes__ );
				if ( vP.size() > 4 ) { Segment( _eEntry, 4, uint32_t( vP.size() - 4 ), MX_SK_UNKNOWN, _DEC_WS_F7C9644B_Truncated ); }
			}
			else {
				std::copy( vP.begin() + 4, vP.begin() + 20, cvCv.ui8Guid );
				cvCv.ui32Age = U32( vP, 20 );
				Segment( _eEntry, 4, 16, MX_SK_GUID, _DEC_WS_1DFA2206_GUID );
				Segment( _eEntry, 20, 4, MX_SK_AGE, _DEC_WS_997D5652_Age );
				fPath( 24 );
			}
			Prop( _eEntry, _DEC_WS_2C7983E2_Signature, _DEC_WS_2995D03E_RSDS____ + Hex( cvCv.ui32Signature, 8 ), true );
			Prop( _eEntry, _DEC_WS_1DFA2206_GUID, vP.size() >= 20 ? GuidText( cvCv.ui8Guid ) : _DEC_WS_F7C9644B_Truncated, true );
			Prop( _eEntry, _DEC_WS_997D5652_Age, vP.size() >= 24 ? Dec( cvCv.ui32Age ) : _DEC_WS_F7C9644B_Truncated, false );
			if ( bPortable && vP.size() >= 24 && cvCv.ui32Age != 1 ) { Problem( _eEntry, MX_C_CODEVIEW_FIELDS, false, _DEC_WS_7ABEC996_Portable_PDB_CodeView_records_should_have_age_1_ ); }
		}
		else if ( cvCv.ui32Signature == 0x3031424E ) {
			m_bCheckUsed[MX_C_CODEVIEW_FIELDS] = true;
			cvCv.ui32Format = MX_CV_NB10;
			_eEntry.wsDecodedTitle = _DEC_WS_FCA95E33_CodeView____PDB_2_0__NB10_;
			Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
			if ( vP.size() < 16 ) {
				Problem( _eEntry, MX_C_CODEVIEW_FIELDS, true, _DEC_WS_9A98A889_The_NB10_record_is_truncated_before_the_end_of_its_signature_and_age__ + Dec( vP.size() ) + _DEC_WS_A94A7E95__of_16_bytes__ );
			}
			else {
				cvCv.ui32Offset = U32( vP, 4 );
				cvCv.ui32PdbSignature = U32( vP, 8 );
				cvCv.ui32Age = U32( vP, 12 );
				Segment( _eEntry, 4, 4, MX_SK_ADDRESS, _DEC_WS_5EA6CFE6_Offset );
				Segment( _eEntry, 8, 4, MX_SK_GUID, _DEC_WS_BC634B6D_PDB_signature );
				Segment( _eEntry, 12, 4, MX_SK_AGE, _DEC_WS_997D5652_Age );
				fPath( 16 );
			}
			Prop( _eEntry, _DEC_WS_2C7983E2_Signature, _DEC_WS_4655F2CF_NB10____ + Hex( cvCv.ui32Signature, 8 ), true );
			Prop( _eEntry, _DEC_WS_5EA6CFE6_Offset, Hex( cvCv.ui32Offset, 8 ) + (cvCv.ui32Offset ? _DEC_WS_64405BD4___expected_0_ : std::wstring()), true );
			Prop( _eEntry, _DEC_WS_3E92C9CE_PDB_Signature, Hex( cvCv.ui32PdbSignature, 8 ) + _DEC_WS_E1E89EA7___ + DateText( cvCv.ui32PdbSignature ) + _DEC_WS_90B077E1__, true );
			Prop( _eEntry, _DEC_WS_997D5652_Age, Dec( cvCv.ui32Age ), false );
		}
		else if ( cvCv.ui32Signature == 0x3930424E || cvCv.ui32Signature == 0x3131424E || cvCv.ui32Signature == 0x3830424E ) {
			cvCv.ui32Format = MX_CV_OTHER;
			const std::wstring wsSig( { wchar_t( vP[0] ), wchar_t( vP[1] ), wchar_t( vP[2] ), wchar_t( vP[3] ) } );
			_eEntry.wsDecodedTitle = _DEC_WS_23D532AC_CodeView____embedded_symbols__ + wsSig + _DEC_WS_90B077E1__;
			_eEntry.wsDescription = wsSig + _DEC_WS_84D164FE__embedded_CodeView_symbols;
			Prop( _eEntry, _DEC_WS_2C7983E2_Signature, wsSig + _DEC_WS_83B72ABB_____ + Hex( cvCv.ui32Signature, 8 ), true );
			Prop( _eEntry, _DEC_WS_4D8C7321_Contents, _DEC_WS_61F105F1_Symbols_are_stored_in_the_image_rather_than_in_a_PDB__PE_Works_does_not_decode_them_, false );
			Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
			if ( vP.size() > 4 ) { Segment( _eEntry, 4, uint32_t( vP.size() - 4 ), MX_SK_UNKNOWN, _DEC_WS_103E7419_Symbols ); }
			_eEntry.bDecoded = false;
			return;
		}
		else {
			cvCv.ui32Format = MX_CV_OTHER;
			_eEntry.wsDecodedTitle = _DEC_WS_02F248B6_CodeView;
			_eEntry.wsDescription = _DEC_WS_C97B16AA_Unknown_CodeView_signature_ + Hex( cvCv.ui32Signature, 8 );
			Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
			if ( vP.size() > 4 ) { Segment( _eEntry, 4, uint32_t( vP.size() - 4 ), MX_SK_UNKNOWN, _DEC_WS_629B9E5B_Unknown ); }
			Problem( _eEntry, MX_C_CODEVIEW_SIGNATURE, true, _DEC_WS_85D6843D_The_CodeView_signature_ + Hex( cvCv.ui32Signature, 8 ) + _DEC_WS_825E0062__is_not_RSDS__NB10__NB09__or_NB11_ );
			return;
		}
		if ( _eEntry.bInvalid ) {
			_eEntry.wsDescription = _DEC_WS_08959E39_Truncated_ + (cvCv.ui32Format == MX_CV_NB10 ? _DEC_WS_C9159EA2_NB10 : _DEC_WS_48CD0293_RSDS) + _DEC_WS_7827D8D0__record;
			cvCv.ui32Format = MX_CV_OTHER;
			return;
		}
		const std::wstring wsFile = PdbFileName( cvCv.sPath );
		Prop( _eEntry, _DEC_WS_0EF8BF94_PDB_File, wsFile, false );
		Prop( _eEntry, _DEC_WS_B475CF51_Recorded_Path, Utf8( cvCv.sPath ), true );
		Prop( _eEntry, _DEC_WS_66E7CA3F_Payload_Size, Dec( _eEntry.iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes, false );
		Prop( _eEntry, _DEC_WS_768A04C6_Symbol_Store_Key, SymbolStoreKey( cvCv ), true );
		const std::wstring wsKind = cvCv.ui32Format == MX_CV_NB10 ? _DEC_WS_C9159EA2_NB10 : (cvCv.ui32Format == MX_CV_PORTABLE ? _DEC_WS_35B4D827_Portable_PDB : _DEC_WS_48CD0293_RSDS);
		_eEntry.wsDescription = wsKind + _DEC_WS_83B72ABB_____ + (wsFile.size() ? wsFile : _DEC_WS_A6357640__no_path_);
	}

	/**
	 * Decodes a POGO record.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodePogo( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		m_bCheckUsed[MX_C_POGO] = true;
		_eEntry.wsDecodedTitle = _DEC_WS_A8DEFE47_POGO____linker_contributions;
		if ( vP.size() < 4 ) {
			_eEntry.wsDescription = _DEC_WS_0C2F58C3_Truncated_POGO_record;
			Problem( _eEntry, MX_C_POGO, true, _DEC_WS_7AF643B0_The_POGO_record_is_too_small_to_hold_a_signature_ );
			return;
		}
		const uint32_t ui32Sig = U32( vP, 0 );
		std::wstring wsSig;
		switch ( ui32Sig ) {
			case 0x4C544347 : { wsSig = _DEC_WS_A8DF7600_LTCG; break; }
			case 0x50475500 : { wsSig = _DEC_WS_37C48B1B_PGU; break; }
			case 0x50474900 : { wsSig = _DEC_WS_23C5D754_PGI; break; }
			case 0x50474F00 : { wsSig = _DEC_WS_CAA67261_PGO; break; }
			default : {
				wsSig = Hex( ui32Sig, 8 );
				Problem( _eEntry, MX_C_POGO, false, _DEC_WS_9B767CA8_The_POGO_signature_ + Hex( ui32Sig, 8 ) + _DEC_WS_8F9F1553__is_not_LTCG__PGU__PGI__or_PGO_ );
			}
		}
		Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
		_eEntry.tTable.wsTitle = _DEC_WS_C547550B_Contributions;
		_eEntry.tTable.vColumns = { _DEC_WS_FE11D138_Name, _DEC_WS_F438C207_Start_Address, _DEC_WS_57F28B54_Size, _DEC_WS_E2CE4373_Section };
		size_t sPos = 4;
		size_t sBad = 0;
		while ( sPos + 8 <= vP.size() ) {
			const uint32_t ui32Rva = U32( vP, sPos );
			const uint32_t ui32Size = U32( vP, sPos + 4 );
			const size_t sName = sPos + 8;
			size_t sEnd = sName;
			while ( sEnd < vP.size() && vP[sEnd] ) { ++sEnd; }
			const bool bTerminated = sEnd < vP.size();
			const std::string sNameText( reinterpret_cast<const char *>(vP.data()) + sName, sEnd - sName );
			size_t sNext = bTerminated ? ((sEnd + 1 + 3) & ~size_t( 3 )) : vP.size();
			if ( ui32Rva == 0 && ui32Size == 0 && sNameText.empty() ) {
				Segment( _eEntry, uint32_t( sPos ), uint32_t( vP.size() - sPos ), MX_SK_PADDING, _DEC_WS_CA491992_Padding );
				sPos = vP.size();
				break;
			}
			++_eEntry.tTable.sTotal;
			Segment( _eEntry, uint32_t( sPos ), 4, MX_SK_ADDRESS, _DEC_WS_5EB87A8B_Start );
			Segment( _eEntry, uint32_t( sPos + 4 ), 4, MX_SK_SIZE, _DEC_WS_57F28B54_Size );
			Segment( _eEntry, uint32_t( sName ), uint32_t( std::min( sEnd + 1, vP.size() ) - sName ), MX_SK_TEXT, _DEC_WS_FE11D138_Name );
			if ( std::min( sNext, vP.size() ) > sEnd + 1 ) { Segment( _eEntry, uint32_t( sEnd + 1 ), uint32_t( std::min( sNext, vP.size() ) - sEnd - 1 ), MX_SK_PADDING, _DEC_WS_CA491992_Padding ); }
			MX_ROW rRow;
			rRow.bRange = true;
			rRow.ui32Rva = ui32Rva;
			rRow.ui32Size = ui32Size;
			const size_t sSect = SectionForRva( ui32Rva );
			bool bProblem = !bTerminated;
			if ( uint64_t( ui32Rva ) + ui32Size > m_ui32SizeOfImage ) { bProblem = true; }
			else if ( sSect == SIZE_MAX ) { bProblem = true; }
			else {
				const auto & aSect = m_vSections[sSect];
				const uint64_t ui64SectEnd = uint64_t( aSect.VirtualAddress ) + std::max<uint64_t>( aSect.Misc.VirtualSize, aSect.SizeOfRawData );
				if ( uint64_t( ui32Rva ) + ui32Size > ui64SectEnd ) { bProblem = true; }
			}
			rRow.bProblem = bProblem;
			if ( bProblem ) { ++sBad; }
			rRow.vCells = { Utf8( sNameText ), Hex( ui32Rva, 8 ), Hex( ui32Size, 1 ), sSect != SIZE_MAX ? SectionName( sSect ) : _DEC_WS_DFA2AFF1_None };
			rRow.vKeys = { 0, ui32Rva, ui32Size, sSect };
			if ( _eEntry.tTable.vRows.size() < MX_MAX_ROWS ) { _eEntry.tTable.vRows.push_back( std::move( rRow ) ); }
			sPos = sNext;
		}
		if ( sPos < vP.size() ) { Segment( _eEntry, uint32_t( sPos ), uint32_t( vP.size() - sPos ), MX_SK_UNKNOWN, _DEC_WS_866D2052_Trailing ); }
		if ( sBad ) {
			Problem( _eEntry, MX_C_POGO, false, Dec( sBad ) + (sBad == 1 ? _DEC_WS_547643E1__contribution_range_is : _DEC_WS_4FB5CF1F__contribution_ranges_are) + _DEC_WS_BC46F93A__outside_the_image__outside_its_section__or_unterminated_ );
		}
		Prop( _eEntry, _DEC_WS_2C7983E2_Signature, wsSig + _DEC_WS_83B72ABB_____ + Hex( ui32Sig, 8 ), true );
		Prop( _eEntry, _DEC_WS_C547550B_Contributions, Dec( _eEntry.tTable.sTotal ), false );
		Prop( _eEntry, _DEC_WS_6F8F552A_Note, _DEC_WS_6E94BEEC_Ranges_are_linker_contributions__often_subsections_of_merged_sections___not_individual_functions_, false );
		_eEntry.wsDescription = wsSig + _DEC_WS_83B72ABB_____ + Dec( _eEntry.tTable.sTotal ) + (_eEntry.tTable.sTotal == 1 ? _DEC_WS_97179ED9__contribution_range : _DEC_WS_E496B2E5__contribution_ranges);
	}

	/**
	 * Decodes a REPRO record.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeRepro( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_1C493604_Reproducible_build;
		Prop( _eEntry, _DEC_WS_856325C8_Marker, _DEC_WS_3201978B_Present, false );
		Prop( _eEntry, _DEC_WS_66E7CA3F_Payload_Size, Dec( _eEntry.iddDir.SizeOfData ) + _DEC_WS_C1D51046__bytes, false );
		if ( _eEntry.iddDir.SizeOfData == 0 ) {
			Prop( _eEntry, _DEC_WS_718ACD86_Hash, _DEC_WS_642DEEDA_None__an_empty_payload_is_valid_, false );
			_eEntry.wsDescription = _DEC_WS_40A0F052_Deterministic_build_marker;
		}
		else {
			m_bCheckUsed[MX_C_REPRO_HASH] = true;
			if ( vP.size() < 4 ) {
				Problem( _eEntry, MX_C_REPRO_HASH, true, _DEC_WS_77A27A68_The_REPRO_payload_is_too_small_to_hold_a_hash_length_ );
				_eEntry.wsDescription = _DEC_WS_5BC8447D_Truncated_reproducible_build_hash;
				return;
			}
			const uint32_t ui32Len = U32( vP, 0 );
			Segment( _eEntry, 0, 4, MX_SK_SIZE, _DEC_WS_8C0B649B_Hash_length );
			const size_t sHave = std::min<size_t>( ui32Len, vP.size() - 4 );
			if ( sHave ) { Segment( _eEntry, 4, uint32_t( sHave ), MX_SK_DATA, _DEC_WS_718ACD86_Hash ); }
			if ( 4 + sHave < vP.size() ) { Segment( _eEntry, uint32_t( 4 + sHave ), uint32_t( vP.size() - 4 - sHave ), MX_SK_UNKNOWN, _DEC_WS_866D2052_Trailing ); }
			if ( uint64_t( ui32Len ) + 4 > _eEntry.iddDir.SizeOfData ) { Problem( _eEntry, MX_C_REPRO_HASH, true, _DEC_WS_83F752C8_The_hash_length__ + Dec( ui32Len ) + _DEC_WS_36D5AE8B___exceeds_the_payload_ ); }
			else if ( uint64_t( ui32Len ) + 4 != _eEntry.iddDir.SizeOfData ) { Problem( _eEntry, MX_C_REPRO_HASH, false, _DEC_WS_83F752C8_The_hash_length__ + Dec( ui32Len ) + _DEC_WS_3517F4EE___does_not_fill_the_payload_ ); }
			else if ( ui32Len != 16 && ui32Len != 20 && ui32Len != 32 && ui32Len != 48 && ui32Len != 64 ) { Problem( _eEntry, MX_C_REPRO_HASH, false, _DEC_WS_83F752C8_The_hash_length__ + Dec( ui32Len ) + _DEC_WS_1052E161___is_not_a_common_digest_size_ ); }
			Prop( _eEntry, _DEC_WS_8BA761AD_Hash_Length, Dec( ui32Len ) + _DEC_WS_C1D51046__bytes, false );
			Prop( _eEntry, _DEC_WS_718ACD86_Hash, sHave ? HexString( vP.data() + 4, sHave ) : _DEC_WS_DFA2AFF1_None, true );
			_eEntry.wsDescription = _DEC_WS_19898CCD_Reproducible_build____ + Dec( ui32Len ) + _DEC_WS_E9803BFE__byte_hash;
		}
		Prop( _eEntry, _DEC_WS_FD238EE4_Record_TimeDateStamp, Hex( _eEntry.iddDir.TimeDateStamp, 8 ) + _DEC_WS_F7CD3895___derived_from_the_build_hash__not_a_date_, true );
		Prop( _eEntry, _DEC_WS_F08CC99E_Meaning, _DEC_WS_45B1EE17_Timestamps_in_this_image__COFF_header_and_debug_records__are_hash_values__so_they_identify_the_build_rather_than_when_it_happened_, false );
	}

	/**
	 * Decodes a PDB checksum.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeChecksum( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_82CCA3C3_PDB_checksum;
		size_t sEnd = 0;
		while ( sEnd < vP.size() && vP[sEnd] ) { ++sEnd; }
		if ( sEnd >= vP.size() ) {
			Problem( _eEntry, MX_C_SYMBOL_CHECKSUM, true, _DEC_WS_7D0EB46D_The_algorithm_name_is_not_null_terminated_ );
			_eEntry.wsDescription = _DEC_WS_59A4DCD8_Malformed_PDB_checksum;
			if ( vP.size() ) { Segment( _eEntry, 0, uint32_t( vP.size() ), MX_SK_UNKNOWN, _DEC_WS_BB23F17B_Unterminated ); }
			return;
		}
		MX_CHECKSUM & cSum = _eEntry.cChecksum;
		cSum.sAlgorithm.assign( reinterpret_cast<const char *>(vP.data()), sEnd );
		cSum.vDigest.assign( vP.begin() + sEnd + 1, vP.end() );
		cSum.bValid = cSum.sAlgorithm.size() && cSum.vDigest.size();
		Segment( _eEntry, 0, uint32_t( sEnd + 1 ), MX_SK_TEXT, _DEC_WS_17F44E1A_Algorithm );
		if ( cSum.vDigest.size() ) { Segment( _eEntry, uint32_t( sEnd + 1 ), uint32_t( cSum.vDigest.size() ), MX_SK_DATA, _DEC_WS_0ABEA584_Digest ); }
		size_t sExpect = 0;
		std::string sUpper;
		for ( char cC : cSum.sAlgorithm ) { sUpper.push_back( (cC >= 'a' && cC <= 'z') ? char( cC - 32 ) : cC ); }
		if ( sUpper == _DEC_S_3A9791FB_SHA256 ) { sExpect = 32; }
		else if ( sUpper == _DEC_S_60F5E4AD_SHA384 ) { sExpect = 48; }
		else if ( sUpper == _DEC_S_5CD98663_SHA512 ) { sExpect = 64; }
		else if ( sUpper == _DEC_S_3EC9DD56_SHA1 ) { sExpect = 20; }
		if ( !cSum.bValid ) { Problem( _eEntry, MX_C_SYMBOL_CHECKSUM, true, _DEC_WS_56759FAA_The_checksum_has_no_algorithm_name_or_no_digest_ ); }
		else if ( sExpect && cSum.vDigest.size() != sExpect ) { Problem( _eEntry, MX_C_SYMBOL_CHECKSUM, false, _DEC_WS_93D54C73_A_ + Utf8( cSum.sAlgorithm ) + _DEC_WS_3F7A4B04__digest_should_be_ + Dec( sExpect ) + _DEC_WS_D02410D2__bytes__not_ + Dec( cSum.vDigest.size() ) + _DEC_WS_0ED4E242__ ); }
		Prop( _eEntry, _DEC_WS_17F44E1A_Algorithm, Utf8( cSum.sAlgorithm ) + (sExpect ? std::wstring() : _DEC_WS_88CDD127___not_recognized_), false );
		Prop( _eEntry, _DEC_WS_1000C468_Digest_Length, Dec( cSum.vDigest.size() ) + _DEC_WS_C1D51046__bytes, false );
		Prop( _eEntry, _DEC_WS_0ABEA584_Digest, HexString( cSum.vDigest.data(), cSum.vDigest.size() ), true );
		_eEntry.wsDescription = Utf8( cSum.sAlgorithm ) + _DEC_WS_83B72ABB_____ + Dec( cSum.vDigest.size() ) + _DEC_WS_B9869959__byte_digest;
	}

	/**
	 * Decodes extended DLL characteristics.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeExDll( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_538124CA_Extended_DLL_characteristics;
		if ( vP.size() < 4 ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, true, _DEC_WS_07AD4201_The_payload_is_too_small_to_hold_the_flags_ );
			_eEntry.wsDescription = _DEC_WS_C9AAFDC9_Truncated_flags;
			return;
		}
		const uint32_t ui32Flags = U32( vP, 0 );
		m_bExDll = true;
		m_ui32ExDll = ui32Flags;
		Segment( _eEntry, 0, 4, MX_SK_DATA, _DEC_WS_CAC46EBE_Flags );
		if ( vP.size() > 4 ) { Segment( _eEntry, 4, uint32_t( vP.size() - 4 ), MX_SK_UNKNOWN, _DEC_WS_866D2052_Trailing ); }
		struct MX_FLAG {
			uint32_t													ui32Mask;
			std::wstring												wsName;
			std::wstring												wsShort;
			std::wstring												wsMeaning;
		};
		const MX_FLAG fFlags[] = {
			{ 0x01, _DEC_WS_EC44DE1D_IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT, _DEC_WS_262D734E_CET_compatibility, _DEC_WS_07A6008F_The_image_is_compatible_with_CET_shadow_stacks_ },
			{ 0x02, _DEC_WS_5286DCA5_IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT_STRICT_MODE, _DEC_WS_CC7CE2AF_CET_strict_mode, _DEC_WS_6A50A181_Shadow_stack_violations_are_always_fatal_ },
			{ 0x04, _DEC_WS_4F6C0E20_IMAGE_DLLCHARACTERISTICS_EX_CET_SET_CONTEXT_IP_VALIDATION_RELAXED_MODE, _DEC_WS_6E0558F9_Relaxed_context_IP_validation, _DEC_WS_2E049070_SetThreadContext_IP_validation_uses_relaxed_mode_ },
			{ 0x08, _DEC_WS_50E22252_IMAGE_DLLCHARACTERISTICS_EX_CET_DYNAMIC_APIS_ALLOW_IN_PROC, _DEC_WS_93C3ADA5_Dynamic_CET_APIs_in_process, _DEC_WS_D9FBD62D_Dynamic_shadow_stack_APIs_may_be_used_from_inside_the_process_ },
			{ 0x10, _DEC_WS_703A73E9_IMAGE_DLLCHARACTERISTICS_EX_CET_RESERVED_1, _DEC_WS_5D3DFA7E_CET_reserved_1, _DEC_WS_F9026196_Reserved_ },
			{ 0x20, _DEC_WS_E9332253_IMAGE_DLLCHARACTERISTICS_EX_CET_RESERVED_2, _DEC_WS_C434ABC4_CET_reserved_2, _DEC_WS_F9026196_Reserved_ },
			{ 0x40, _DEC_WS_E0123E5D_IMAGE_DLLCHARACTERISTICS_EX_FORWARD_CFI_COMPAT, _DEC_WS_3F294171_Forward_CFI_compatibility, _DEC_WS_D7B5F518_The_image_is_compatible_with_forward_edge_control_flow_integrity__indirect_branch_tracking__ },
			{ 0x80, _DEC_WS_51CE8BC2_IMAGE_DLLCHARACTERISTICS_EX_HOTPATCH_COMPATIBLE, _DEC_WS_7CA997B7_Hotpatch_compatible, _DEC_WS_BBDAD466_The_image_can_be_hotpatched_ },
		};
		_eEntry.tTable.wsTitle = _DEC_WS_CAC46EBE_Flags;
		_eEntry.tTable.vColumns = { _DEC_WS_DF5D6C0E_Mask, _DEC_WS_71C644A4_Flag, _DEC_WS_6252FDFF_State, _DEC_WS_F08CC99E_Meaning };
		std::wstring wsSet;
		uint32_t ui32Known = 0;
		size_t sSet = 0;
		for ( auto & aFlag : fFlags ) {
			ui32Known |= aFlag.ui32Mask;
			const bool bSet = (ui32Flags & aFlag.ui32Mask) != 0;
			MX_ROW rRow;
			rRow.vCells = { Hex( aFlag.ui32Mask, 8 ), aFlag.wsName, bSet ? _DEC_WS_DE59633C_Set : _DEC_WS_2470DE02_Clear, aFlag.wsMeaning };
			rRow.vKeys = { aFlag.ui32Mask, 0, bSet ? 1ULL : 0ULL, 0 };
			_eEntry.tTable.vRows.push_back( std::move( rRow ) );
			if ( bSet ) {
				if ( wsSet.size() ) { wsSet += _DEC_WS_43865999___; }
				wsSet += aFlag.wsShort;
				++sSet;
			}
		}
		for ( uint32_t I = 0; I < 32; ++I ) {
			const uint32_t ui32Mask = 1U << I;
			if ( (ui32Known & ui32Mask) || !(ui32Flags & ui32Mask) ) { continue; }
			MX_ROW rRow;
			rRow.vCells = { Hex( ui32Mask, 8 ), _DEC_WS_C8A68BE3_Unknown__bit_ + Dec( I ) + _DEC_WS_90B077E1__, _DEC_WS_DE59633C_Set, _DEC_WS_6C89AD64_Not_defined_by_any_known_Windows_SDK_ };
			rRow.vKeys = { ui32Mask, 0, 1, 0 };
			rRow.bProblem = true;
			_eEntry.tTable.vRows.push_back( std::move( rRow ) );
			++sSet;
		}
		_eEntry.tTable.sTotal = _eEntry.tTable.vRows.size();
		Prop( _eEntry, _DEC_WS_921BB6C5_Raw_Value, Hex( ui32Flags, 8 ), true );
		Prop( _eEntry, _DEC_WS_26B0AF6F_Set_Flags, wsSet.size() ? wsSet : _DEC_WS_DFA2AFF1_None, false );
		Prop( _eEntry, _DEC_WS_577A5C97_Used_By, _DEC_WS_7C61F7D5_The_Mitigations_tab_of_the_Load_Configuration_page_, false );
		if ( sSet == 1 && (ui32Flags & 0x01) ) { _eEntry.wsDescription = _DEC_WS_9A515352_CET_compatibility_flag; }
		else { _eEntry.wsDescription = wsSet.size() ? wsSet : _DEC_WS_B9EE3F29_No_flags_set; }
	}

	/**
	 * Decodes Visual C++ feature counts.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeVcFeature( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_773AE18C_Visual_C___features;
		if ( vP.size() < 20 ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, true, _DEC_WS_7F0F27FD_The_VC_FEATURE_payload_is_smaller_than_20_bytes_ );
			_eEntry.wsDescription = _DEC_WS_7EB67097_Truncated_feature_counts;
			return;
		}
		const std::wstring wsNames[5] = { _DEC_WS_F3641E87_Pre_VC___11_00, _DEC_WS_89305D5C_C_C__, _DEC_WS_810A0143__GS, _DEC_WS_CA3735AD__sdl, _DEC_WS_D11B1F92_guardN };
		const std::wstring wsMeanings[5] = { _DEC_WS_2E708E20_Objects_built_by_compilers_older_than_Visual_C___2012_, _DEC_WS_BCCA4974_Objects_built_by_Visual_C___2012_or_later_, _DEC_WS_751DDFFC_Objects_built_with_buffer_security_checks_,
			_DEC_WS_3D90F582_Objects_built_with_additional_security_checks_, _DEC_WS_D5129AFF_Objects_built_with__guard__Control_Flow_Guard_and_related_options__ };
		std::wstring wsSummary;
		for ( uint32_t I = 0; I < 5; ++I ) {
			const uint32_t ui32V = U32( vP, I * 4 );
			Segment( _eEntry, I * 4, 4, MX_SK_AGE, wsNames[I] );
			Prop( _eEntry, wsNames[I], Dec( ui32V ) + _DEC_WS_83B72ABB_____ + wsMeanings[I], false );
			if ( wsSummary.size() ) { wsSummary += _DEC_WS_83B72ABB_____; }
			wsSummary += wsNames[I] + _DEC_WS_E96CCF45__ + Dec( ui32V );
		}
		if ( vP.size() > 20 ) { Segment( _eEntry, 20, uint32_t( vP.size() - 20 ), MX_SK_UNKNOWN, _DEC_WS_866D2052_Trailing ); }
		_eEntry.wsDescription = wsSummary;
	}

	/**
	 * Decodes FPO records.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeFpo( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_987B115A_Frame_pointer_omission;
		_eEntry.tTable.wsTitle = _DEC_WS_15C2CDB0_FPO_records;
		_eEntry.tTable.vColumns = { _DEC_WS_5EB87A8B_Start, _DEC_WS_57F28B54_Size, _DEC_WS_B2F876FF_Locals, _DEC_WS_88620BC5_Params, _DEC_WS_2D654C79_Prolog, _DEC_WS_D70C4AC3_Saved_Regs, _DEC_WS_64B23B19_SEH, _DEC_WS_E8FD6E8C_BP, _DEC_WS_743913C9_Frame };
		const std::wstring wsFrames[4] = { _DEC_WS_D78E2935_FPO, _DEC_WS_1EBDD00D_Trap, _DEC_WS_F70051A7_TSS, _DEC_WS_2C6F223D_Non_FPO };
		const size_t sCount = vP.size() / 16;
		_eEntry.tTable.sTotal = sCount;
		for ( size_t I = 0; I < sCount; ++I ) {
			const size_t sOff = I * 16;
			const uint32_t ui32Start = U32( vP, sOff ), ui32Size = U32( vP, sOff + 4 ), ui32Locals = U32( vP, sOff + 8 );
			const uint16_t ui16Params = U16( vP, sOff + 12 ), ui16Bits = U16( vP, sOff + 14 );
			if ( I < 512 ) {
				Segment( _eEntry, uint32_t( sOff ), 4, MX_SK_ADDRESS, _DEC_WS_5EB87A8B_Start );
				Segment( _eEntry, uint32_t( sOff + 4 ), 4, MX_SK_SIZE, _DEC_WS_57F28B54_Size );
				Segment( _eEntry, uint32_t( sOff + 8 ), 8, MX_SK_AGE, _DEC_WS_743913C9_Frame );
			}
			if ( _eEntry.tTable.vRows.size() >= MX_MAX_ROWS ) { continue; }
			MX_ROW rRow;
			rRow.bRange = true;
			rRow.ui32Rva = ui32Start;
			rRow.ui32Size = ui32Size;
			rRow.bProblem = uint64_t( ui32Start ) + ui32Size > m_ui32SizeOfImage;
			rRow.vCells = { Hex( ui32Start, 8 ), Hex( ui32Size, 1 ), Dec( ui32Locals ), Dec( ui16Params ), Dec( ui16Bits & 0xFF ), Dec( (ui16Bits >> 8) & 7 ), (ui16Bits & 0x0800) ? _DEC_WS_4DAA7349_Yes : _DEC_WS_F22E0CBD_No,
				(ui16Bits & 0x1000) ? _DEC_WS_4DAA7349_Yes : _DEC_WS_F22E0CBD_No, wsFrames[(ui16Bits >> 14) & 3] };
			rRow.vKeys = { ui32Start, ui32Size, ui32Locals, ui16Params, uint64_t( ui16Bits & 0xFF ), uint64_t( (ui16Bits >> 8) & 7 ), 0, 0, 0 };
			_eEntry.tTable.vRows.push_back( std::move( rRow ) );
		}
		if ( vP.size() % 16 ) {
			Segment( _eEntry, uint32_t( sCount * 16 ), uint32_t( vP.size() % 16 ), MX_SK_UNKNOWN, _DEC_WS_A7BA879C_Partial_record );
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, false, _DEC_WS_35354076_The_FPO_payload_is_not_a_multiple_of_16_bytes_ );
		}
		Prop( _eEntry, _DEC_WS_532061DA_Records, Dec( sCount ), false );
		Prop( _eEntry, _DEC_WS_4F5BE249_Record_Size, _DEC_WS_358F56D1_16_bytes__FPO_DATA_, false );
		_eEntry.wsDescription = Dec( sCount ) + (sCount == 1 ? _DEC_WS_191BDF45__FPO_record : _DEC_WS_1DA161CB__FPO_records);
	}

	/**
	 * Decodes an OMAP table.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeOmap( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		const bool bTo = _eEntry.iddDir.Type == MX_DT_OMAP_TO_SRC;
		m_bCheckUsed[MX_C_OMAP] = true;
		_eEntry.wsDecodedTitle = bTo ? _DEC_WS_36595964_OMAP__image_to_source_ : _DEC_WS_ADD96CB2_OMAP__source_to_image_;
		_eEntry.tTable.wsTitle = _DEC_WS_EF5C214F_Mappings;
		_eEntry.tTable.vColumns = { _DEC_WS_70659EFF__, bTo ? _DEC_WS_94044A22_Image_RVA : _DEC_WS_50B61E43_Source_RVA, bTo ? _DEC_WS_50B61E43_Source_RVA : _DEC_WS_94044A22_Image_RVA };
		const size_t sCount = vP.size() / 8;
		_eEntry.tTable.sTotal = sCount;
		size_t sUnsorted = 0;
		uint32_t ui32Last = 0;
		for ( size_t I = 0; I < sCount; ++I ) {
			const uint32_t ui32From = U32( vP, I * 8 ), ui32To = U32( vP, I * 8 + 4 );
			const bool bBad = I && ui32From < ui32Last;
			if ( bBad ) { ++sUnsorted; }
			ui32Last = ui32From;
			if ( I < 512 ) {
				Segment( _eEntry, uint32_t( I * 8 ), 4, MX_SK_ADDRESS, _DEC_WS_19280E4E_From );
				Segment( _eEntry, uint32_t( I * 8 + 4 ), 4, MX_SK_ADDRESS, _DEC_WS_4203F666_To );
			}
			if ( _eEntry.tTable.vRows.size() >= MX_MAX_ROWS ) { continue; }
			MX_ROW rRow;
			rRow.vCells = { Dec( I ), Hex( ui32From, 8 ), ui32To ? Hex( ui32To, 8 ) : _DEC_WS_EE011068_0__removed_ };
			rRow.vKeys = { I, ui32From, ui32To };
			rRow.bProblem = bBad;
			_eEntry.tTable.vRows.push_back( std::move( rRow ) );
		}
		if ( vP.size() % 8 ) {
			Segment( _eEntry, uint32_t( sCount * 8 ), uint32_t( vP.size() % 8 ), MX_SK_UNKNOWN, _DEC_WS_A6DD4154_Partial_entry );
			Problem( _eEntry, MX_C_OMAP, false, _DEC_WS_1BA8E27F_The_OMAP_table_is_not_a_multiple_of_8_bytes_ );
		}
		if ( sUnsorted ) { Problem( _eEntry, MX_C_OMAP, false, Dec( sUnsorted ) + (sUnsorted == 1 ? _DEC_WS_07A70DDA__OMAP_entry_is : _DEC_WS_2024263F__OMAP_entries_are) + _DEC_WS_4A7123B0__out_of_order__lookups_require_ascending_addresses_ ); }
		Prop( _eEntry, _DEC_WS_E2458A59_Entries, Dec( sCount ), false );
		Prop( _eEntry, _DEC_WS_BCBB5310_Direction, bTo ? _DEC_WS_F21D374A_Maps_image_addresses_to_the_layout_before_optimization_ : _DEC_WS_AA5F8F05_Maps_addresses_before_optimization_to_the_image_, false );
		_eEntry.wsDescription = Dec( sCount ) + (sCount == 1 ? _DEC_WS_4B246BE1__address_mapping : _DEC_WS_CC48398E__address_mappings);
	}

	/**
	 * Decodes a MISC record.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeMisc( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_4056528A_Miscellaneous__IMAGE_DEBUG_MISC_;
		if ( vP.size() < 12 ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, true, _DEC_WS_D561C6D2_The_MISC_record_is_smaller_than_its_12_byte_header_ );
			_eEntry.wsDescription = _DEC_WS_C2D0A77A_Truncated_MISC_record;
			return;
		}
		const uint32_t ui32DataType = U32( vP, 0 );
		uint32_t ui32Length = U32( vP, 4 );
		const bool bUnicode = vP[8] != 0;
		Segment( _eEntry, 0, 4, MX_SK_AGE, _DEC_WS_DC7D620E_DataType );
		Segment( _eEntry, 4, 4, MX_SK_SIZE, _DEC_WS_06D19B84_Length );
		Segment( _eEntry, 8, 1, MX_SK_AGE, _DEC_WS_1C0C8DFC_Unicode );
		Segment( _eEntry, 9, 3, MX_SK_PADDING, _DEC_WS_B4D48994_Reserved );
		if ( ui32Length > vP.size() || ui32Length < 12 ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, false, _DEC_WS_8F966DF7_The_Length_field__ + Dec( ui32Length ) + _DEC_WS_05DFB63A___does_not_fit_the_payload_ );
			ui32Length = uint32_t( vP.size() );
		}
		std::wstring wsName;
		if ( bUnicode ) {
			for ( size_t I = 12; I + 1 < ui32Length; I += 2 ) {
				const wchar_t wcC = wchar_t( vP[I] | (vP[I+1] << 8) );
				if ( !wcC ) { break; }
				wsName.push_back( wcC );
			}
		}
		else {
			std::string sName;
			for ( size_t I = 12; I < ui32Length && vP[I]; ++I ) { sName.push_back( char( vP[I] ) ); }
			for ( unsigned char ucC : sName ) { wsName.push_back( ucC < 0x80 ? wchar_t( ucC ) : wchar_t( 0xFFFD ) ); }
		}
		if ( ui32Length > 12 ) { Segment( _eEntry, 12, ui32Length - 12, MX_SK_TEXT, _DEC_WS_0DC15C5D_Data ); }
		if ( ui32Length < vP.size() ) { Segment( _eEntry, ui32Length, uint32_t( vP.size() - ui32Length ), MX_SK_UNKNOWN, _DEC_WS_78B6C992_Following_records ); }
		Prop( _eEntry, _DEC_WS_6ED0C648_Data_Type, Dec( ui32DataType ) + (ui32DataType == 1 ? _DEC_WS_6163995E___IMAGE_DEBUG_MISC_EXENAME_ : _DEC_WS_65C19221___unknown_), false );
		Prop( _eEntry, _DEC_WS_913E9B19_Encoding, bUnicode ? _DEC_WS_1C0C8DFC_Unicode : _DEC_WS_E67EB72D_ANSI, false );
		Prop( _eEntry, _DEC_WS_06D19B84_Length, Dec( ui32Length ) + _DEC_WS_C1D51046__bytes, false );
		Prop( _eEntry, _DEC_WS_3AD337CB_Referenced_File, wsName.size() ? wsName : _DEC_WS_DFA2AFF1_None, true );
		_eEntry.wsDescription = (ui32DataType == 1 ? _DEC_WS_B26394AD_EXENAME : (_DEC_WS_6A93A67A_Type_ + Dec( ui32DataType ))) + _DEC_WS_83B72ABB_____ + (wsName.size() ? wsName : _DEC_WS_DC2DBF53__empty_);
	}

	/**
	 * Decodes COFF symbols.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodeCoff( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		_eEntry.wsDecodedTitle = _DEC_WS_FC2DB381_COFF_symbols;
		if ( vP.size() < 32 ) {
			Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, true, _DEC_WS_A7350A37_The_COFF_payload_is_smaller_than_IMAGE_COFF_SYMBOLS_HEADER_ );
			_eEntry.wsDescription = _DEC_WS_629684F3_Truncated_COFF_symbols;
			return;
		}
		const uint32_t ui32Symbols = U32( vP, 0 ), ui32SymOff = U32( vP, 4 ), ui32Lines = U32( vP, 8 ), ui32LineOff = U32( vP, 12 );
		const std::wstring wsHeader[8] = { _DEC_WS_5AE35422_NumberOfSymbols, _DEC_WS_6E62479A_LvaToFirstSymbol, _DEC_WS_C187DE8C_NumberOfLinenumbers, _DEC_WS_C8D238AE_LvaToFirstLinenumber, _DEC_WS_57D343D4_RvaToFirstByteOfCode, _DEC_WS_45BD9D06_RvaToLastByteOfCode,
			_DEC_WS_8D35802F_RvaToFirstByteOfData, _DEC_WS_9F5B5EFD_RvaToLastByteOfData };
		for ( uint32_t I = 0; I < 8; ++I ) {
			Segment( _eEntry, I * 4, 4, (I == 0 || I == 2) ? MX_SK_AGE : MX_SK_ADDRESS, wsHeader[I] );
			Prop( _eEntry, wsHeader[I], (I == 0 || I == 2) ? Dec( U32( vP, I * 4 ) ) : Hex( U32( vP, I * 4 ), 8 ), I != 0 && I != 2 );
		}
		_eEntry.tTable.wsTitle = _DEC_WS_103E7419_Symbols;
		_eEntry.tTable.vColumns = { _DEC_WS_70659EFF__, _DEC_WS_FE11D138_Name, _DEC_WS_DCB67730_Value, _DEC_WS_E2CE4373_Section, _DEC_WS_2CECF817_Type, _DEC_WS_2C8A369B_Class, _DEC_WS_828F4A58_Aux };
		const uint64_t ui64SymEnd = uint64_t( ui32SymOff ) + uint64_t( ui32Symbols ) * 18;
		if ( ui32Symbols && ui64SymEnd > vP.size() ) { Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, false, _DEC_WS_AA72D0FC_The_symbol_table_extends_beyond_the_payload_ ); }
		if ( ui32Lines && uint64_t( ui32LineOff ) + uint64_t( ui32Lines ) * 6 > vP.size() ) { Problem( _eEntry, MX_C_PAYLOAD_BOUNDS, false, _DEC_WS_A7AEB70B_The_line_number_table_extends_beyond_the_payload_ ); }
		const size_t sStrings = size_t( std::min<uint64_t>( ui64SymEnd, vP.size() ) );
		const uint32_t ui32StrSize = sStrings + 4 <= vP.size() ? U32( vP, sStrings ) : 0;
		size_t sRead = 0;
		for ( uint32_t I = 0; I < ui32Symbols; ++I ) {
			const uint64_t ui64Off = uint64_t( ui32SymOff ) + uint64_t( I ) * 18;
			if ( ui64Off + 18 > vP.size() ) { break; }
			const size_t sOff = size_t( ui64Off );
			std::wstring wsName;
			if ( U32( vP, sOff ) == 0 ) {
				const uint32_t ui32Str = U32( vP, sOff + 4 );
				if ( ui32Str >= 4 && ui32Str < ui32StrSize && sStrings + ui32Str < vP.size() ) {
					for ( size_t J = sStrings + ui32Str; J < vP.size() && vP[J] && wsName.size() < 512; ++J ) { wsName.push_back( vP[J] < 0x80 ? wchar_t( vP[J] ) : wchar_t( 0xFFFD ) ); }
				}
			}
			else {
				for ( size_t J = 0; J < 8 && vP[sOff+J]; ++J ) { wsName.push_back( vP[sOff+J] < 0x80 ? wchar_t( vP[sOff+J] ) : wchar_t( 0xFFFD ) ); }
			}
			const uint32_t ui32Value = U32( vP, sOff + 8 );
			const int16_t i16Section = int16_t( U16( vP, sOff + 12 ) );
			const uint16_t ui16Type = U16( vP, sOff + 14 );
			const uint8_t ui8Class = vP[sOff+16], ui8Aux = vP[sOff+17];
			if ( _eEntry.tTable.vRows.size() < MX_MAX_ROWS ) {
				MX_ROW rRow;
				std::wstring wsSect = i16Section > 0 ? (Dec( uint64_t( i16Section ) ) + (size_t( i16Section ) <= m_vSections.size() ? _DEC_WS_E1E89EA7___ + SectionName( size_t( i16Section - 1 ) ) + _DEC_WS_90B077E1__ : std::wstring())) :
					(i16Section == 0 ? _DEC_WS_7C2DB2EC_Undefined : (i16Section == -1 ? _DEC_WS_5FA91400_Absolute : _DEC_WS_AD6468A3_Debug));
				rRow.vCells = { Dec( I ), wsName, Hex( ui32Value, 8 ), wsSect, Hex( ui16Type, 4 ), Dec( ui8Class ), Dec( ui8Aux ) };
				rRow.vKeys = { I, 0, ui32Value, uint64_t( uint16_t( i16Section ) ), ui16Type, ui8Class, ui8Aux };
				_eEntry.tTable.vRows.push_back( std::move( rRow ) );
			}
			++sRead;
			if ( I < 256 ) { Segment( _eEntry, uint32_t( sOff ), 18, MX_SK_TEXT, _DEC_WS_EB6433CF_Symbol ); }
			I += ui8Aux;
		}
		_eEntry.tTable.sTotal = sRead;
		_eEntry.wsDescription = Dec( ui32Symbols ) + _DEC_WS_2FD3DA97__symbols____ + Dec( ui32Lines ) + _DEC_WS_709503BA__line_numbers;
	}

	/**
	 * Decodes an embedded Portable PDB.
	 *
	 * \param _eEntry The entry.
	 **/
	void CPeDebugInfo::DecodePortablePdb( MX_ENTRY &_eEntry ) {
		const std::vector<uint8_t> & vP = _eEntry.vPayload;
		m_bCheckUsed[MX_C_PORTABLE_PDB] = true;
		_eEntry.wsDecodedTitle = _DEC_WS_49D0D3B3_Embedded_Portable_PDB;
		if ( vP.size() < 8 || U32( vP, 0 ) != 0x4244504D ) {
			Problem( _eEntry, MX_C_PORTABLE_PDB, true, _DEC_WS_AFD0AE03_The_payload_does_not_start_with_the_MPDB_signature_ );
			_eEntry.wsDescription = _DEC_WS_F4FFDB3E_Invalid_embedded_Portable_PDB;
			if ( vP.size() ) { Segment( _eEntry, 0, uint32_t( vP.size() ), MX_SK_UNKNOWN, _DEC_WS_8D915389_Payload ); }
			return;
		}
		const uint32_t ui32Uncompressed = U32( vP, 4 );
		Segment( _eEntry, 0, 4, MX_SK_SIGNATURE, _DEC_WS_2C7983E2_Signature );
		Segment( _eEntry, 4, 4, MX_SK_SIZE, _DEC_WS_ADD5021C_Uncompressed_size );
		if ( vP.size() > 8 ) { Segment( _eEntry, 8, uint32_t( vP.size() - 8 ), MX_SK_DATA, _DEC_WS_8224D01C_Deflate_stream ); }
		Prop( _eEntry, _DEC_WS_2C7983E2_Signature, _DEC_WS_E0665716_MPDB____ + Hex( 0x4244504D, 8 ), true );
		Prop( _eEntry, _DEC_WS_3C640ACF_Compressed_Size, Dec( vP.size() - 8 ) + _DEC_WS_C1D51046__bytes, false );
		Prop( _eEntry, _DEC_WS_0DE7AD22_Uncompressed_Size, Dec( ui32Uncompressed ) + _DEC_WS_C1D51046__bytes, false );
		if ( ui32Uncompressed > MX_MAX_DECOMPRESSED ) {
			Problem( _eEntry, MX_C_PORTABLE_PDB, true, _DEC_WS_21365536_The_uncompressed_size_exceeds_the_limit_of_ + Dec( MX_MAX_DECOMPRESSED / (1024 * 1024) ) + _DEC_WS_3702881E__MiB_ );
			_eEntry.wsDescription = _DEC_WS_D2C925AE_Portable_PDB__too_large_;
			return;
		}
		std::vector<uint8_t> vOut;
		size_t sUsed = 0;
		const uint32_t ui32Res = CInflate::Inflate( vP.data() + 8, vP.size() - 8, vOut, ui32Uncompressed, &sUsed );
		if ( ui32Res != CInflate::MX_R_OK ) {
			const std::wstring wsWhy = ui32Res == CInflate::MX_R_TRUNCATED ? _DEC_WS_7859F83D_the_compressed_data_ends_early : (ui32Res == CInflate::MX_R_TOO_LARGE ? _DEC_WS_B198C5FF_it_decompresses_to_more_than_the_declared_size : _DEC_WS_070A57CA_the_compressed_data_is_malformed);
			Problem( _eEntry, MX_C_PORTABLE_PDB, true, _DEC_WS_EFD0F023_The_Portable_PDB_cannot_be_decompressed__ + wsWhy + _DEC_WS_0ED4E242__ );
			_eEntry.wsDescription = _DEC_WS_CC14F1DF_Invalid_compressed_Portable_PDB;
			return;
		}
		if ( vOut.size() != ui32Uncompressed ) {
			Problem( _eEntry, MX_C_PORTABLE_PDB, false, _DEC_WS_B94B1A63_The_data_decompresses_to_ + Dec( vOut.size() ) + _DEC_WS_D4221C65__bytes__not_the_declared_ + Dec( ui32Uncompressed ) + _DEC_WS_0ED4E242__ );
		}
		_eEntry.vDecompressed = std::move( vOut );
		const std::vector<uint8_t> & vD = _eEntry.vDecompressed;
		Prop( _eEntry, _DEC_WS_1DEF53F2_Decompressed, Dec( vD.size() ) + _DEC_WS_C1D51046__bytes, false );
		if ( vD.size() < 20 || U32( vD, 0 ) != 0x424A5342 ) {
			Problem( _eEntry, MX_C_PORTABLE_PDB, true, _DEC_WS_6E0D7CF4_The_decompressed_data_is_not_ECMA_335_metadata__no_BSJB_signature__ );
			_eEntry.wsDescription = _DEC_WS_D7CC2F4B_Invalid_Portable_PDB_metadata;
			return;
		}
		const uint32_t ui32VerLen = U32( vD, 12 );
		if ( uint64_t( 16 ) + ui32VerLen + 4 > vD.size() ) {
			Problem( _eEntry, MX_C_PORTABLE_PDB, true, _DEC_WS_63CBC9C2_The_metadata_version_string_is_truncated_ );
			_eEntry.wsDescription = _DEC_WS_D7CC2F4B_Invalid_Portable_PDB_metadata;
			return;
		}
		std::string sVersion;
		for ( size_t I = 16; I < 16 + ui32VerLen && vD[I]; ++I ) { sVersion.push_back( char( vD[I] ) ); }
		size_t sPos = 16 + ui32VerLen;
		const uint16_t ui16Streams = U16( vD, sPos + 2 );
		sPos += 4;
		std::wstring wsStreams;
		bool bHavePdb = false;
		for ( uint16_t I = 0; I < ui16Streams && sPos + 8 <= vD.size(); ++I ) {
			const uint32_t ui32Off = U32( vD, sPos ), ui32Size = U32( vD, sPos + 4 );
			sPos += 8;
			std::string sName;
			while ( sPos < vD.size() && vD[sPos] && sName.size() < 32 ) { sName.push_back( char( vD[sPos++] ) ); }
			sPos = (sPos + 1 + 3) & ~size_t( 3 );
			if ( wsStreams.size() ) { wsStreams += _DEC_WS_43865999___; }
			wsStreams += Utf8( sName ) + _DEC_WS_E96CCF45__ + Dec( ui32Size ) + _DEC_WS_4C8F16E1__B;
			if ( sName == _DEC_S_5D525FAB__Pdb && uint64_t( ui32Off ) + 24 <= vD.size() && ui32Size >= 24 ) {
				bHavePdb = true;
				const uint32_t ui32Stamp = U32( vD, ui32Off + 16 );
				const uint32_t ui32Entry = U32( vD, ui32Off + 20 );
				Prop( _eEntry, _DEC_WS_355F280B_PDB_ID_GUID, GuidText( vD.data() + ui32Off ), true );
				Prop( _eEntry, _DEC_WS_EA1669BB_PDB_ID_Stamp, Hex( ui32Stamp, 8 ), true );
				Prop( _eEntry, _DEC_WS_8E968F45_Entry_Point, ui32Entry ? Hex( ui32Entry, 8 ) : _DEC_WS_DFA2AFF1_None, true );
				std::copy( vD.begin() + ui32Off, vD.begin() + ui32Off + 20, _eEntry.ui8PdbId );
				_eEntry.bPdbId = true;
			}
		}
		Prop( _eEntry, _DEC_WS_809FC2E6_Metadata_Version, Utf8( sVersion ), true );
		Prop( _eEntry, _DEC_WS_C0424366_Streams, wsStreams.size() ? wsStreams : _DEC_WS_DFA2AFF1_None, false );
		if ( !bHavePdb ) { Problem( _eEntry, MX_C_PORTABLE_PDB, false, _DEC_WS_8B766DBE_The_metadata_has_no__Pdb_stream_ ); }
		_eEntry.wsDescription = _DEC_WS_EBD2762B_Portable_PDB____ + Dec( vP.size() - 8 ) + _DEC_WS_E96CCF45__ + std::wstring( 1, wchar_t( 0x2192 ) ) + _DEC_WS_E96CCF45__ + Dec( vD.size() ) + _DEC_WS_C1D51046__bytes;
	}

	/**
	 * Records a problem.
	 *
	 * \param _eEntry The entry.
	 * \param _ui32Check The check (MX_CHECKS).
	 * \param _bInvalid True if the record cannot be interpreted safely.
	 * \param _wsText The description.
	 **/
	void CPeDebugInfo::Problem( MX_ENTRY &_eEntry, uint32_t _ui32Check, bool _bInvalid, const std::wstring &_wsText ) {
		_eEntry.vProblems.push_back( _wsText );
		if ( _bInvalid ) { _eEntry.bInvalid = true; }
		if ( _ui32Check < MX_C_TOTAL ) {
			m_bCheckUsed[_ui32Check] = true;
			++m_sCheckCounts[_ui32Check];
			if ( _bInvalid ) { m_bCheckFail[_ui32Check] = true; }
			if ( m_wsCheckFirst[_ui32Check].empty() ) { m_wsCheckFirst[_ui32Check] = _DEC_WS_BEEE9AD2_Entry_ + Dec( _eEntry.ui32Index + 1 ) + _DEC_WS_5F1EEC4E___ + _wsText; }
		}
	}

	/**
	 * Fills the checks.
	 **/
	void CPeDebugInfo::Validate() {
		if ( !m_bPresent ) {
			for ( uint32_t I = 0; I < MX_C_TOTAL; ++I ) { SetCheck( I, MX_R_NOT_APPLICABLE, 0, _DEC_WS_39ED0ACA_There_is_no_debug_directory_ ); }
			return;
		}
		if ( uint64_t( m_ui32DirRva ) + m_ui32DirSize > m_ui32SizeOfImage ) { SetCheck( MX_C_DIRECTORY, MX_R_FAIL, 1, _DEC_WS_9C48A81F_The_debug_directory_extends_beyond_SizeOfImage_ ); }
		else if ( m_sDirSection == SIZE_MAX ) { SetCheck( MX_C_DIRECTORY, MX_R_WARNING, 1, _DEC_WS_38F5393E_The_debug_directory_is_not_inside_a_section_ ); }
		else { SetCheck( MX_C_DIRECTORY, MX_R_PASS, 0, _DEC_WS_3FD98FC7_The_directory_is_in_ + SectionName( m_sDirSection ) + _DEC_WS_0ED4E242__ ); }
		if ( m_ui32DirSize % MX_ENTRY_SIZE ) { SetCheck( MX_C_SIZE_MULTIPLE, MX_R_WARNING, 1, _DEC_WS_10435583_The_size__ + Dec( m_ui32DirSize ) + _DEC_WS_7EBE807B___is_not_a_multiple_of_28__ + Dec( m_ui32DirSize % MX_ENTRY_SIZE ) + _DEC_WS_171E451B__trailing_bytes_are_ignored_ ); }
		else { SetCheck( MX_C_SIZE_MULTIPLE, MX_R_PASS, 0, Dec( m_ui32DirSize / MX_ENTRY_SIZE ) + _DEC_WS_18DBF49C__entries_of_28_bytes_ ); }
		const uint32_t ui32Expected = std::min<uint32_t>( m_ui32DirSize / MX_ENTRY_SIZE, MX_MAX_ENTRIES );
		if ( m_vEntries.size() < ui32Expected ) { SetCheck( MX_C_TRUNCATED, MX_R_FAIL, ui32Expected - m_vEntries.size(), Dec( ui32Expected - m_vEntries.size() ) + _DEC_WS_E97859AC__directory_entries_could_not_be_read_ ); }
		else if ( m_ui32DirSize / MX_ENTRY_SIZE > MX_MAX_ENTRIES ) { SetCheck( MX_C_TRUNCATED, MX_R_WARNING, 1, _DEC_WS_474C7CFB_Only_the_first_ + Dec( MX_MAX_ENTRIES ) + _DEC_WS_520950E3__entries_are_read_ ); }
		else { SetCheck( MX_C_TRUNCATED, MX_R_PASS, 0, _DEC_WS_E5D8301E_Every_directory_entry_is_readable_ ); }
		struct MX_DEF {
			uint32_t													ui32Check;
			std::wstring												wsPass;
		};
		const MX_DEF dDefs[] = {
			{ MX_C_PAYLOAD_BOUNDS, _DEC_WS_DE8E7910_Every_payload_lies_inside_the_file_or_image_ },
			{ MX_C_RVA_OFFSET, _DEC_WS_D3F7CB8B_Every_AddressOfRawData_maps_to_its_PointerToRawData_ },
			{ MX_C_CODEVIEW_SIGNATURE, _DEC_WS_33860C5F_Every_CodeView_record_has_a_known_signature_ },
			{ MX_C_CODEVIEW_FIELDS, _DEC_WS_6CD1B2DB_The_GUID__or_signature__and_age_are_complete_ },
			{ MX_C_PDB_PATH, _DEC_WS_AA833C7C_The_PDB_path_is_null_terminated_ },
			{ MX_C_POGO, _DEC_WS_7B04FCEB_Every_contribution_range_lies_inside_its_section_ },
			{ MX_C_OMAP, _DEC_WS_956D967A_OMAP_tables_are_complete_and_sorted_ },
			{ MX_C_PORTABLE_PDB, _DEC_WS_EDDF8640_The_embedded_Portable_PDB_decompresses_and_matches_its_CodeView_record_ },
			{ MX_C_REPRO_HASH, _DEC_WS_91CBA187_The_reproducible_build_hash_fills_its_payload_ },
		};
		for ( auto & aDef : dDefs ) {
			const uint32_t ui32C = aDef.ui32Check;
			if ( !m_bCheckUsed[ui32C] ) { SetCheck( ui32C, MX_R_NOT_APPLICABLE, 0, _DEC_WS_7F98D2B8_Nothing_to_check_ ); }
			else if ( m_sCheckCounts[ui32C] ) { SetCheck( ui32C, m_bCheckFail[ui32C] ? MX_R_FAIL : MX_R_WARNING, m_sCheckCounts[ui32C], m_wsCheckFirst[ui32C] ); }
			else { SetCheck( ui32C, MX_R_PASS, 0, aDef.wsPass ); }
		}
		if ( m_sCheckCounts[MX_C_UNKNOWN_TYPES] ) { SetCheck( MX_C_UNKNOWN_TYPES, MX_R_INFO, m_sCheckCounts[MX_C_UNKNOWN_TYPES], m_wsCheckFirst[MX_C_UNKNOWN_TYPES] + _DEC_WS_8378B82A___Its_bytes_are_shown_on_the_Raw_Bytes_tab_ ); }
		else { SetCheck( MX_C_UNKNOWN_TYPES, MX_R_PASS, 0, _DEC_WS_DFB50971_Every_record_type_has_a_decoder_ ); }
		if ( !CodeViewEntry() ) {
			SetCheck( MX_C_SYMBOL_IDENTITY, MX_R_NOT_APPLICABLE, 0, _DEC_WS_3F6DF900_There_is_no_CodeView_record_to_match_ );
			SetCheck( MX_C_SYMBOL_CHECKSUM, ChecksumEntry() ? MX_R_INFO : MX_R_NOT_APPLICABLE, 0, ChecksumEntry() ? _DEC_WS_C480025E_A_checksum_is_present_but_there_is_no_CodeView_record_ : _DEC_WS_2F13116D_There_is_no_PDB_checksum_ );
		}
		else {
			SetCheck( MX_C_SYMBOL_IDENTITY, MX_R_INFO, 0, _DEC_WS_82B643D7_No_symbol_file_has_been_examined__use_Find_Symbols_on_the_Symbol_Files_tab_ );
			if ( m_bCheckFail[MX_C_SYMBOL_CHECKSUM] || m_sCheckCounts[MX_C_SYMBOL_CHECKSUM] ) { SetCheck( MX_C_SYMBOL_CHECKSUM, m_bCheckFail[MX_C_SYMBOL_CHECKSUM] ? MX_R_FAIL : MX_R_WARNING, m_sCheckCounts[MX_C_SYMBOL_CHECKSUM], m_wsCheckFirst[MX_C_SYMBOL_CHECKSUM] ); }
			else { SetCheck( MX_C_SYMBOL_CHECKSUM, ChecksumEntry() ? MX_R_INFO : MX_R_NOT_APPLICABLE, 0, ChecksumEntry() ? _DEC_WS_E7340074_Not_verified_yet__a_candidate_symbol_file_is_hashed_when_it_is_examined_ : _DEC_WS_2F13116D_There_is_no_PDB_checksum_ ); }
		}
	}

	/**
	 * Adds a property.
	 *
	 * \param _eEntry The entry.
	 * \param _wsLabel The label.
	 * \param _wsValue The value.
	 * \param _bMono True for a fixed-width value.
	 **/
	void CPeDebugInfo::Prop( MX_ENTRY &_eEntry, const std::wstring &_wsLabel, const std::wstring &_wsValue, bool _bMono ) {
		MX_PROPERTY pProp;
		pProp.wsLabel = _wsLabel;
		pProp.wsValue = _wsValue;
		pProp.bMono = _bMono;
		_eEntry.vDecoded.push_back( std::move( pProp ) );
	}

	/**
	 * Adds a segment.
	 *
	 * \param _eEntry The entry.
	 * \param _ui32Start The offset.
	 * \param _ui32Size The size.
	 * \param _ui32Kind The kind (MX_SEGMENT_KIND).
	 * \param _wsLabel The label.
	 **/
	void CPeDebugInfo::Segment( MX_ENTRY &_eEntry, uint32_t _ui32Start, uint32_t _ui32Size, uint32_t _ui32Kind, const std::wstring &_wsLabel ) {
		if ( !_ui32Size || _eEntry.vSegments.size() >= 4096 ) { return; }
		MX_SEGMENT sSeg;
		sSeg.ui32Start = _ui32Start;
		sSeg.ui32Size = _ui32Size;
		sSeg.ui32Kind = _ui32Kind;
		sSeg.wsLabel = _wsLabel;
		_eEntry.vSegments.push_back( std::move( sSeg ) );
	}

	/**
	 * Reads a little-endian 32-bit value from the payload.
	 *
	 * \param _vBytes The bytes.
	 * \param _sOffset The offset.
	 * \return Returns the value, or 0 if it is out of range.
	 **/
	uint32_t CPeDebugInfo::U32( const std::vector<uint8_t> &_vBytes, size_t _sOffset ) {
		if ( _sOffset > _vBytes.size() || _vBytes.size() - _sOffset < 4 ) { return 0; }
		return uint32_t( _vBytes[_sOffset] ) | (uint32_t( _vBytes[_sOffset+1] ) << 8) | (uint32_t( _vBytes[_sOffset+2] ) << 16) | (uint32_t( _vBytes[_sOffset+3] ) << 24);
	}

	/**
	 * Reads a little-endian 16-bit value from the payload.
	 *
	 * \param _vBytes The bytes.
	 * \param _sOffset The offset.
	 * \return Returns the value, or 0 if it is out of range.
	 **/
	uint16_t CPeDebugInfo::U16( const std::vector<uint8_t> &_vBytes, size_t _sOffset ) {
		if ( _sOffset > _vBytes.size() || _vBytes.size() - _sOffset < 2 ) { return 0; }
		return uint16_t( _vBytes[_sOffset] | (_vBytes[_sOffset+1] << 8) );
	}

}	// namespace mx
