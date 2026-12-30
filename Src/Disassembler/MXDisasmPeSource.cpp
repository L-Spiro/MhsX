#include "MXDisasmPeSource.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>


namespace mx {

	CDisasmPeSource::CDisasmPeSource() {
	}
	CDisasmPeSource::~CDisasmPeSource() {
	}

	// == Functions.
	/**
	 * Loads a PE file.
	 *
	 * \param _vFile The bytes of the file (moved into the source).
	 * \param _swsName The display name.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasmPeSource::Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName ) {
		m_vFile.clear();
		m_vSections.clear();
		m_vSymbols.clear();
		m_vImports.clear();
		m_vExports.clear();
		m_hHeaders = MX_HEADERS();
		try {
			std::vector<uint8_t> vFile = std::move( _vFile );
			if ( vFile.size() < 0x40 ) { return MX_LR_TOO_SMALL; }
			if ( !IsPe( vFile.data(), vFile.size() ) ) { return MX_LR_NOT_PE; }
			m_vFile = std::move( vFile );
			MX_HEADERS hFile;
			const size_t sPe = size_t( FileValue( 0x3C, 4 ) );
			const size_t sFileHeader = sPe + 4;
			if ( sFileHeader + 20 > m_vFile.size() ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			hFile.ui16Machine = uint16_t( FileValue( sFileHeader, 2 ) );
			const uint32_t ui32Sections = uint32_t( FileValue( sFileHeader + 2, 2 ) );
			hFile.ui32TimeDateStamp = uint32_t( FileValue( sFileHeader + 4, 4 ) );
			const size_t sOptSize = size_t( FileValue( sFileHeader + 16, 2 ) );
			hFile.ui16Characteristics = uint16_t( FileValue( sFileHeader + 18, 2 ) );
			if ( hFile.ui16Machine != MX_M_I386 && hFile.ui16Machine != MX_M_AMD64 ) { m_vFile.clear(); return MX_LR_UNSUPPORTED_MACHINE; }
			const size_t sOpt = sFileHeader + 20;
			if ( sOptSize < 0x60 || sOpt + sOptSize > m_vFile.size() ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			const uint16_t ui16Magic = uint16_t( FileValue( sOpt, 2 ) );
			if ( ui16Magic == 0x20B ) { hFile.b64 = true; }
			else if ( ui16Magic != 0x10B ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( hFile.b64 != (hFile.ui16Machine == MX_M_AMD64) ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			hFile.ui32EntryRva = uint32_t( FileValue( sOpt + 16, 4 ) );
			hFile.ui64ImageBase = hFile.b64 ? FileValue( sOpt + 24, 8 ) : FileValue( sOpt + 28, 4 );
			hFile.ui32SectionAlignment = uint32_t( FileValue( sOpt + 32, 4 ) );
			const uint32_t ui32FileAlignment = uint32_t( FileValue( sOpt + 36, 4 ) );
			hFile.ui32SizeOfImage = uint32_t( FileValue( sOpt + 56, 4 ) );
			hFile.ui32SizeOfHeaders = uint32_t( FileValue( sOpt + 60, 4 ) );
			hFile.ui16Subsystem = uint16_t( FileValue( sOpt + 68, 2 ) );
			hFile.ui16DllCharacteristics = uint16_t( FileValue( sOpt + 70, 2 ) );
			if ( !hFile.ui32SectionAlignment || (hFile.ui32SectionAlignment & (hFile.ui32SectionAlignment - 1)) ) { hFile.ui32SectionAlignment = 0x1000; }
			if ( !hFile.ui32SizeOfImage || hFile.ui32SizeOfImage > MX_PL_MAX_IMAGE ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( hFile.ui64ImageBase + hFile.ui32SizeOfImage < hFile.ui64ImageBase ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( !hFile.b64 && hFile.ui64ImageBase + hFile.ui32SizeOfImage > 0x100000000ULL ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }

			const uint32_t ui32Align = hFile.ui32SectionAlignment;
			auto fAlignUp = [&]( uint64_t _ui64V ) { return (_ui64V + (ui32Align - 1)) & ~uint64_t( ui32Align - 1 ); };
			MX_SECTION sHeaders;
			sHeaders.ui32Rva = 0;
			sHeaders.ui32MappedSize = uint32_t( std::min<uint64_t>( fAlignUp( std::max<uint32_t>( hFile.ui32SizeOfHeaders, 1 ) ), hFile.ui32SizeOfImage ) );
			sHeaders.ui32FileOffset = 0;
			sHeaders.ui32FileSize = uint32_t( std::min<uint64_t>( std::min<uint64_t>( hFile.ui32SizeOfHeaders, m_vFile.size() ), sHeaders.ui32MappedSize ) );
			std::vector<MX_SECTION> vSections;
			vSections.push_back( sHeaders );
			const size_t sTable = sOpt + sOptSize;
			for ( uint32_t I = 0; I < ui32Sections && I < MX_PL_MAX_SECTIONS; ++I ) {
				const size_t sOff = sTable + I * 40;
				if ( sOff + 40 > m_vFile.size() ) { break; }
				MX_SECTION sSec;
				for ( size_t J = 0; J < 8; ++J ) {
					const uint8_t ui8C = m_vFile[sOff+J];
					if ( !ui8C ) { break; }
					sSec.swsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0x00B7 ) );
				}
				const uint32_t ui32VSize = uint32_t( FileValue( sOff + 8, 4 ) );
				sSec.ui32Rva = uint32_t( FileValue( sOff + 12, 4 ) );
				const uint32_t ui32RawSize = uint32_t( FileValue( sOff + 16, 4 ) );
				uint32_t ui32RawOff = uint32_t( FileValue( sOff + 20, 4 ) );
				sSec.ui32Characteristics = uint32_t( FileValue( sOff + 36, 4 ) );
				if ( ui32FileAlignment >= 0x200 ) { ui32RawOff &= ~uint32_t( 0x1FF ); }
				const uint64_t ui64Virtual = ui32VSize ? ui32VSize : ui32RawSize;
				if ( !ui64Virtual || sSec.ui32Rva >= hFile.ui32SizeOfImage ) { continue; }
				sSec.ui32MappedSize = uint32_t( std::min<uint64_t>( fAlignUp( ui64Virtual ), uint64_t( hFile.ui32SizeOfImage ) - sSec.ui32Rva ) );
				sSec.ui32FileOffset = ui32RawOff;
				uint64_t ui64FileSize = ui32RawSize;
				if ( ui32FileAlignment && !(ui32FileAlignment & (ui32FileAlignment - 1)) ) { ui64FileSize = (ui64FileSize + (ui32FileAlignment - 1)) & ~uint64_t( ui32FileAlignment - 1 ); }
				ui64FileSize = std::min<uint64_t>( ui64FileSize, ui64Virtual );
				ui64FileSize = std::min<uint64_t>( ui64FileSize, sSec.ui32MappedSize );
				ui64FileSize = (ui32RawOff < m_vFile.size()) ? std::min<uint64_t>( ui64FileSize, m_vFile.size() - ui32RawOff ) : 0;
				sSec.ui32FileSize = uint32_t( ui64FileSize );
				vSections.push_back( sSec );
			}
			std::stable_sort( vSections.begin(), vSections.end(), []( const MX_SECTION &_sL, const MX_SECTION &_sR ) { return _sL.ui32Rva < _sR.ui32Rva; } );
			for ( size_t I = 0; I + 1 < vSections.size(); ++I ) {
				const uint64_t ui64End = uint64_t( vSections[I].ui32Rva ) + vSections[I].ui32MappedSize;
				if ( ui64End > vSections[I+1].ui32Rva ) {
					vSections[I].ui32MappedSize = vSections[I+1].ui32Rva - vSections[I].ui32Rva;
					vSections[I].ui32FileSize = std::min( vSections[I].ui32FileSize, vSections[I].ui32MappedSize );
				}
			}
			m_vSections = std::move( vSections );
			m_hHeaders = hFile;
			MX_HEADERS hMapped;
			if ( !ReadHeaders( hMapped ) || hMapped.ui64ImageBase != hFile.ui64ImageBase || hMapped.ui32SizeOfImage != hFile.ui32SizeOfImage ) {
				m_vFile.clear();
				m_vSections.clear();
				m_hHeaders = MX_HEADERS();
				return MX_LR_BAD_HEADERS;
			}
			m_hHeaders = hMapped;
			m_swsName = _swsName;
			CDisasmPeImage::Symbols( m_hHeaders, m_hHeaders.ui64ImageBase, m_vSymbols, &m_vImports, &m_vExports );
			m_vRelocations.clear();
			const uint32_t ui32RelocRva = m_hHeaders.ui32Directories[5][0];
			const uint32_t ui32RelocSize = std::min<uint32_t>( m_hHeaders.ui32Directories[5][1], 0x4000000 );
			uint32_t ui32Pos = 0;
			while ( ui32RelocRva && ui32Pos + 8 <= ui32RelocSize ) {
				uint8_t ui8Head[8];
				if ( ReadRva( uint64_t( ui32RelocRva ) + ui32Pos, ui8Head, 8 ) != 8 ) { break; }
				const uint32_t ui32Page = uint32_t( ui8Head[0] ) | (uint32_t( ui8Head[1] ) << 8) | (uint32_t( ui8Head[2] ) << 16) | (uint32_t( ui8Head[3] ) << 24);
				const uint32_t ui32Block = uint32_t( ui8Head[4] ) | (uint32_t( ui8Head[5] ) << 8) | (uint32_t( ui8Head[6] ) << 16) | (uint32_t( ui8Head[7] ) << 24);
				if ( ui32Block < 8 || ui32Block > ui32RelocSize - ui32Pos ) { break; }
				std::vector<uint8_t> vEntries( ui32Block - 8 );
				if ( ReadRva( uint64_t( ui32RelocRva ) + ui32Pos + 8, vEntries.data(), vEntries.size() ) != vEntries.size() ) { break; }
				for ( size_t I = 0; I + 1 < vEntries.size(); I += 2 ) {
					const uint16_t ui16E = uint16_t( vEntries[I] | (vEntries[I+1] << 8) );
					uint8_t ui8Size = 0;
					switch ( ui16E >> 12 ) {
						case 1 : {}
						case 2 : { ui8Size = 2; break; }
						case 3 : { ui8Size = 4; break; }
						case 4 : {
							ui8Size = 2;
							I += 2;
							break;
						}
						case 10 : { ui8Size = 8; break; }
						default : {}
					}
					if ( ui8Size && m_vRelocations.size() < 0x1000000 ) { m_vRelocations.push_back( ((uint64_t( ui32Page ) + (ui16E & 0xFFF)) << 8) | ui8Size ); }
				}
				ui32Pos += ui32Block;
			}
			std::sort( m_vRelocations.begin(), m_vRelocations.end() );
			return MX_LR_OK;
		}
		catch ( ... ) {
			m_vFile.clear();
			m_vSections.clear();
			m_vSymbols.clear();
			m_vImports.clear();
			m_vExports.clear();
			m_vRelocations.clear();
			return MX_LR_OUT_OF_MEMORY;
		}
	}

	/**
	 * Determines whether bytes look like a PE file.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if the bytes start with MZ and point to a PE signature.
	 **/
	bool CDisasmPeSource::IsPe( const uint8_t * _pui8Bytes, size_t _sSize ) {
		if ( !_pui8Bytes || _sSize < 0x40 || _pui8Bytes[0] != 'M' || _pui8Bytes[1] != 'Z' ) { return false; }
		const size_t sPe = size_t( _pui8Bytes[0x3C] ) | (size_t( _pui8Bytes[0x3D] ) << 8) | (size_t( _pui8Bytes[0x3E] ) << 16) | (size_t( _pui8Bytes[0x3F] ) << 24);
		if ( sPe > _sSize || _sSize - sPe < 24 ) { return false; }
		return _pui8Bytes[sPe] == 'P' && _pui8Bytes[sPe+1] == 'E' && _pui8Bytes[sPe+2] == 0 && _pui8Bytes[sPe+3] == 0;
	}

	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmPeSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace != 0 || m_vFile.empty() ) { return false; }
		try {
			_sSpaceInfo.swsName = _DEC_WS_04FC2B5B_Image;
		}
		catch ( ... ) {}
		_sSpaceInfo.ui64First = m_hHeaders.ui64ImageBase;
		_sSpaceInfo.ui64Size = m_hHeaders.ui32SizeOfImage;
		_sSpaceInfo.ui32Architecture = m_hHeaders.b64 ? MX_DA_X86_64 : MX_DA_X86_32;
		_sSpaceInfo.ui32Flags = MX_SF_CODE;
		_sSpaceInfo.ui32Region = 0;
		return true;
	}

	/**
	 * Reads bytes from the image.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmPeSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( _sSpace != 0 || _ui64Address < m_hHeaders.ui64ImageBase ) { return 0; }
		return ReadRva( _ui64Address - m_hHeaders.ui64ImageBase, _pui8Dst, _sSize );
	}

	/**
	 * Gets the offset in the file of the byte seen at an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the byte comes from the file.
	 **/
	bool CDisasmPeSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		if ( _sSpace != 0 || _ui64Address < m_hHeaders.ui64ImageBase ) { return false; }
		const uint64_t ui64Rva = _ui64Address - m_hHeaders.ui64ImageBase;
		auto aIt = std::upper_bound( m_vSections.begin(), m_vSections.end(), ui64Rva, []( uint64_t _ui64A, const MX_SECTION &_sR ) { return _ui64A < _sR.ui32Rva; } );
		if ( aIt == m_vSections.begin() ) { return false; }
		--aIt;
		const uint64_t ui64Off = ui64Rva - aIt->ui32Rva;
		if ( ui64Off >= aIt->ui32FileSize ) { return false; }
		_ui64Offset = aIt->ui32FileOffset + ui64Off;
		return true;
	}

	/**
	 * Changes bytes of the copy of the file.
	 *
	 * \param _ui64Offset The offset of the first byte in the file.
	 * \param _pui8Src The new bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes changed from the start.
	 **/
	size_t CDisasmPeSource::PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || _ui64Offset >= m_vFile.size() ) { return 0; }
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vFile.size() - _ui64Offset ) );
		std::memcpy( m_vFile.data() + size_t( _ui64Offset ), _pui8Src, sCount );
		return sCount;
	}

	/**
	 * Determines whether the loader changes any byte of a range when it loads the image somewhere else (base relocations).
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns true if a relocation touches the range.
	 **/
	bool CDisasmPeSource::Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const {
		if ( _sSpace != 0 || !_sSize || _ui64Address < m_hHeaders.ui64ImageBase || m_vRelocations.empty() ) { return false; }
		const uint64_t ui64Rva = _ui64Address - m_hHeaders.ui64ImageBase;
		auto aIt = std::lower_bound( m_vRelocations.begin(), m_vRelocations.end(), (ui64Rva + _sSize) << 8 );
		while ( aIt != m_vRelocations.begin() ) {
			--aIt;
			const uint64_t ui64Start = (*aIt) >> 8;
			const uint64_t ui64End = ui64Start + ((*aIt) & 0xFF);
			if ( ui64End > ui64Rva ) { return true; }
			if ( ui64Start + 8 <= ui64Rva ) { break; }
		}
		return false;
	}

	/**
	 * Recomputes the checksum in the optional header of a PE file, if the file has one (a checksum of 0 is left alone).
	 *
	 * \param _vFile The file.
	 * \return Returns true if the checksum was updated.
	 **/
	bool CDisasmPeSource::UpdateChecksum( std::vector<uint8_t> &_vFile ) {
		if ( !IsPe( _vFile.data(), _vFile.size() ) ) { return false; }
		const size_t sPe = size_t( _vFile[0x3C] ) | (size_t( _vFile[0x3D] ) << 8) | (size_t( _vFile[0x3E] ) << 16) | (size_t( _vFile[0x3F] ) << 24);
		const size_t sSum = sPe + 24 + 64;
		if ( sSum + 4 > _vFile.size() ) { return false; }
		const uint32_t ui32Old = uint32_t( _vFile[sSum] ) | (uint32_t( _vFile[sSum+1] ) << 8) | (uint32_t( _vFile[sSum+2] ) << 16) | (uint32_t( _vFile[sSum+3] ) << 24);
		if ( !ui32Old ) { return false; }
		uint64_t ui64Sum = 0;
		for ( size_t I = 0; I < _vFile.size(); I += 2 ) {
			if ( I == sSum || I == sSum + 2 ) { continue; }
			uint32_t ui32Word = _vFile[I];
			if ( I + 1 < _vFile.size() ) { ui32Word |= uint32_t( _vFile[I+1] ) << 8; }
			ui64Sum += ui32Word;
			ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
		}
		ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
		const uint32_t ui32New = uint32_t( (ui64Sum & 0xFFFF) + _vFile.size() );
		for ( size_t I = 0; I < 4; ++I ) { _vFile[sSum+I] = uint8_t( ui32New >> (I * 8) ); }
		return true;
	}

	/**
	 * Gets the names the file gives (the entry point, exports, imports, TLS callbacks, and the functions of the exception directory).
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasmPeSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		if ( _sSpace != 0 ) { return; }
		try {
			_vSymbols = m_vSymbols;
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the segments of the image: its headers and its sections.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSegments Receives the segments, sorted by address.
	 **/
	void CDisasmPeSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		if ( _sSpace != 0 || m_vFile.empty() ) { return; }
		try {
			const CSecureWString swsHeader = _DEC_WS_9E8A6F47_HEADER;
			for ( const auto & sSec : m_vSections ) {
				if ( !sSec.ui32MappedSize ) { continue; }
				MX_SEGMENT sSeg;
				sSeg.swsName = sSec.swsName.empty() ? swsHeader : sSec.swsName;
				sSeg.ui64First = m_hHeaders.ui64ImageBase + sSec.ui32Rva;
				sSeg.ui64Size = sSec.ui32MappedSize;
				sSeg.ui32Flags = sSec.ui32Rva ? CDisasmPeImage::SegmentFlags( sSec.ui32Characteristics ) : uint32_t( MX_GF_READ | MX_GF_DATA );
				if ( sSec.ui32FileSize ) {
					sSeg.ui64FileOffset = sSec.ui32FileOffset;
					sSeg.ui64FileSize = sSec.ui32FileSize;
					sSeg.bFile = true;
				}
				_vSegments.push_back( sSeg );
			}
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Gets what the image imports.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vImports Receives the imports, sorted by the address of their slots.
	 **/
	void CDisasmPeSource::Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const {
		_vImports.clear();
		if ( _sSpace != 0 ) { return; }
		CDisasmPeImage::ImportInfo( m_vImports, m_hHeaders.ui64ImageBase, _vImports );
	}

	/**
	 * Gets what the image exports.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vExports Receives the exports, sorted by address.
	 **/
	void CDisasmPeSource::Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const {
		_vExports.clear();
		if ( _sSpace != 0 ) { return; }
		CDisasmPeImage::ExportInfo( m_hHeaders, m_vExports, m_hHeaders.ui64ImageBase, _vExports );
	}

	/**
	 * Reads bytes at an address relative to the image base.
	 *
	 * \param _ui64Rva The relative address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes read from the start.
	 **/
	size_t CDisasmPeSource::ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst ) { return 0; }
		size_t sDone = 0;
		while ( sDone < _sSize ) {
			const uint64_t ui64Rva = _ui64Rva + sDone;
			if ( ui64Rva < _ui64Rva || ui64Rva >= m_hHeaders.ui32SizeOfImage ) { break; }
			auto aIt = std::upper_bound( m_vSections.begin(), m_vSections.end(), ui64Rva, []( uint64_t _ui64A, const MX_SECTION &_sR ) { return _ui64A < _sR.ui32Rva; } );
			if ( aIt == m_vSections.begin() ) { break; }
			--aIt;
			const uint64_t ui64Off = ui64Rva - aIt->ui32Rva;
			if ( ui64Off >= aIt->ui32MappedSize ) { break; }
			const size_t sRun = size_t( std::min<uint64_t>( aIt->ui32MappedSize - ui64Off, _sSize - sDone ) );
			for ( size_t I = 0; I < sRun; ++I ) {
				const uint64_t ui64O = ui64Off + I;
				_pui8Dst[sDone+I] = (ui64O < aIt->ui32FileSize) ? m_vFile[size_t( aIt->ui32FileOffset + ui64O )] : uint8_t( 0 );
			}
			sDone += sRun;
		}
		return sDone;
	}

	/**
	 * Reads a little-endian value from the file.
	 *
	 * \param _sOffset The offset in the file.
	 * \param _ui32Bytes The size (1 to 8).
	 * \return Returns the value (0 past the end of the file).
	 **/
	uint64_t CDisasmPeSource::FileValue( size_t _sOffset, uint32_t _ui32Bytes ) const {
		if ( _ui32Bytes > 8 || _sOffset > m_vFile.size() || m_vFile.size() - _sOffset < _ui32Bytes ) { return 0; }
		uint64_t ui64Ret = 0;
		for ( uint32_t I = _ui32Bytes; I--; ) { ui64Ret = (ui64Ret << 8) | m_vFile[_sOffset+I]; }
		return ui64Ret;
	}

}	// namespace mx
