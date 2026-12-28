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
		m_iInfo = MX_INFO();
		std::memset( m_ui32Directories, 0, sizeof( m_ui32Directories ) );
		try {
			std::vector<uint8_t> vFile = std::move( _vFile );
			if ( vFile.size() < 0x40 ) { return MX_LR_TOO_SMALL; }
			if ( !IsPe( vFile.data(), vFile.size() ) ) { return MX_LR_NOT_PE; }
			m_vFile = std::move( vFile );
			const size_t sPe = size_t( FileValue( 0x3C, 4 ) );
			const size_t sFileHeader = sPe + 4;
			if ( sFileHeader + 20 > m_vFile.size() ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			m_iInfo.ui16Machine = uint16_t( FileValue( sFileHeader, 2 ) );
			const uint32_t ui32Sections = uint32_t( FileValue( sFileHeader + 2, 2 ) );
			m_iInfo.ui32TimeDateStamp = uint32_t( FileValue( sFileHeader + 4, 4 ) );
			const size_t sOptSize = size_t( FileValue( sFileHeader + 16, 2 ) );
			m_iInfo.ui16Characteristics = uint16_t( FileValue( sFileHeader + 18, 2 ) );
			if ( m_iInfo.ui16Machine != MX_M_I386 && m_iInfo.ui16Machine != MX_M_AMD64 ) { m_vFile.clear(); return MX_LR_UNSUPPORTED_MACHINE; }
			const size_t sOpt = sFileHeader + 20;
			if ( sOptSize < 0x60 || sOpt + sOptSize > m_vFile.size() ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			const uint16_t ui16Magic = uint16_t( FileValue( sOpt, 2 ) );
			if ( ui16Magic == 0x20B ) { m_iInfo.b64 = true; }
			else if ( ui16Magic != 0x10B ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( m_iInfo.b64 != (m_iInfo.ui16Machine == MX_M_AMD64) ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			m_iInfo.ui32EntryRva = uint32_t( FileValue( sOpt + 16, 4 ) );
			m_iInfo.ui64ImageBase = m_iInfo.b64 ? FileValue( sOpt + 24, 8 ) : FileValue( sOpt + 28, 4 );
			m_iInfo.ui32SectionAlignment = uint32_t( FileValue( sOpt + 32, 4 ) );
			const uint32_t ui32FileAlignment = uint32_t( FileValue( sOpt + 36, 4 ) );
			m_iInfo.ui32SizeOfImage = uint32_t( FileValue( sOpt + 56, 4 ) );
			m_iInfo.ui32SizeOfHeaders = uint32_t( FileValue( sOpt + 60, 4 ) );
			m_iInfo.ui16Subsystem = uint16_t( FileValue( sOpt + 68, 2 ) );
			m_iInfo.ui16DllCharacteristics = uint16_t( FileValue( sOpt + 70, 2 ) );
			const size_t sDirCountOff = sOpt + (m_iInfo.b64 ? 108 : 92);
			const size_t sDirs = sDirCountOff + 4;
			const uint32_t ui32DirCount = std::min<uint32_t>( uint32_t( FileValue( sDirCountOff, 4 ) ), 16 );
			for ( uint32_t I = 0; I < ui32DirCount; ++I ) {
				const size_t sOff = sDirs + I * 8;
				if ( sOff + 8 > sOpt + sOptSize ) { break; }
				m_ui32Directories[I][0] = uint32_t( FileValue( sOff, 4 ) );
				m_ui32Directories[I][1] = uint32_t( FileValue( sOff + 4, 4 ) );
			}
			if ( !m_iInfo.ui32SectionAlignment || (m_iInfo.ui32SectionAlignment & (m_iInfo.ui32SectionAlignment - 1)) ) { m_iInfo.ui32SectionAlignment = 0x1000; }
			if ( !m_iInfo.ui32SizeOfImage || m_iInfo.ui32SizeOfImage > MX_PL_MAX_IMAGE ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( m_iInfo.ui64ImageBase + m_iInfo.ui32SizeOfImage < m_iInfo.ui64ImageBase ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }
			if ( !m_iInfo.b64 && m_iInfo.ui64ImageBase + m_iInfo.ui32SizeOfImage > 0x100000000ULL ) { m_vFile.clear(); return MX_LR_BAD_HEADERS; }

			const uint32_t ui32Align = m_iInfo.ui32SectionAlignment;
			auto fAlignUp = [&]( uint64_t _ui64V ) { return (_ui64V + (ui32Align - 1)) & ~uint64_t( ui32Align - 1 ); };
			MX_SECTION sHeaders;
			sHeaders.ui32Rva = 0;
			sHeaders.ui32MappedSize = uint32_t( std::min<uint64_t>( fAlignUp( std::max<uint32_t>( m_iInfo.ui32SizeOfHeaders, 1 ) ), m_iInfo.ui32SizeOfImage ) );
			sHeaders.ui32FileOffset = 0;
			sHeaders.ui32FileSize = uint32_t( std::min<uint64_t>( std::min<uint64_t>( m_iInfo.ui32SizeOfHeaders, m_vFile.size() ), sHeaders.ui32MappedSize ) );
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
				if ( !ui64Virtual || sSec.ui32Rva >= m_iInfo.ui32SizeOfImage ) { continue; }
				sSec.ui32MappedSize = uint32_t( std::min<uint64_t>( fAlignUp( ui64Virtual ), uint64_t( m_iInfo.ui32SizeOfImage ) - sSec.ui32Rva ) );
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
			m_swsName = _swsName;

			if ( m_iInfo.ui32EntryRva && m_iInfo.ui32EntryRva < m_iInfo.ui32SizeOfImage ) {
				const bool bDll = (m_iInfo.ui16Characteristics & 0x2000) != 0;
				AddSymbol( m_iInfo.ui32EntryRva, bDll ? CSecureWString( _DEC_WS_26622747_DllEntryPoint ) : CSecureWString( _DEC_WS_9F79558F_start ), MX_SK_ENTRY );
			}
			ReadExports();
			ReadImports();
			ReadTls();
			ReadExceptions();
			return MX_LR_OK;
		}
		catch ( ... ) {
			m_vFile.clear();
			m_vSections.clear();
			m_vSymbols.clear();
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
		_sSpaceInfo.ui64First = m_iInfo.ui64ImageBase;
		_sSpaceInfo.ui64Size = m_iInfo.ui32SizeOfImage;
		_sSpaceInfo.ui32Architecture = m_iInfo.b64 ? MX_DA_X86_64 : MX_DA_X86_32;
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
		if ( _sSpace != 0 || _ui64Address < m_iInfo.ui64ImageBase ) { return 0; }
		return ReadRva( _ui64Address - m_iInfo.ui64ImageBase, _pui8Dst, _sSize );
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
		if ( _sSpace != 0 || _ui64Address < m_iInfo.ui64ImageBase ) { return false; }
		const uint64_t ui64Rva = _ui64Address - m_iInfo.ui64ImageBase;
		auto aIt = std::upper_bound( m_vSections.begin(), m_vSections.end(), ui64Rva, []( uint64_t _ui64A, const MX_SECTION &_sR ) { return _ui64A < _sR.ui32Rva; } );
		if ( aIt == m_vSections.begin() ) { return false; }
		--aIt;
		const uint64_t ui64Off = ui64Rva - aIt->ui32Rva;
		if ( ui64Off >= aIt->ui32FileSize ) { return false; }
		_ui64Offset = aIt->ui32FileOffset + ui64Off;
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
			if ( ui64Rva < _ui64Rva || ui64Rva >= m_iInfo.ui32SizeOfImage ) { break; }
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
	 * Reads a little-endian value at an address relative to the image base.
	 *
	 * \param _ui64Rva The relative address.
	 * \param _ui32Bytes The size (1 to 8).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if every byte was read.
	 **/
	bool CDisasmPeSource::ReadValue( uint64_t _ui64Rva, uint32_t _ui32Bytes, uint64_t &_ui64Value ) const {
		uint8_t ui8Bytes[8] = {};
		_ui64Value = 0;
		if ( !_ui32Bytes || _ui32Bytes > 8 ) { return false; }
		if ( ReadRva( _ui64Rva, ui8Bytes, _ui32Bytes ) != _ui32Bytes ) { return false; }
		for ( uint32_t I = _ui32Bytes; I--; ) { _ui64Value = (_ui64Value << 8) | ui8Bytes[I]; }
		return true;
	}

	/**
	 * Reads a 0-terminated ASCII name at an address relative to the image base.
	 *
	 * \param _ui64Rva The relative address.
	 * \param _swsName Receives the name.
	 * \return Returns true if a name of printable characters was read.
	 **/
	bool CDisasmPeSource::ReadName( uint64_t _ui64Rva, CSecureWString &_swsName ) const {
		_swsName.clear();
		for ( uint32_t I = 0; I < MX_PL_MAX_NAME; ++I ) {
			uint8_t ui8C = 0;
			if ( ReadRva( _ui64Rva + I, &ui8C, 1 ) != 1 ) { return false; }
			if ( !ui8C ) { return !_swsName.empty(); }
			if ( ui8C < 0x20 || ui8C >= 0x7F ) { return false; }
			_swsName.push_back( wchar_t( ui8C ) );
		}
		return false;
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

	/**
	 * Determines whether an address relative to the image base is in an executable section.
	 *
	 * \param _ui64Rva The relative address.
	 * \return Returns true if the section is executable (or holds code).
	 **/
	bool CDisasmPeSource::IsExecutable( uint64_t _ui64Rva ) const {
		auto aIt = std::upper_bound( m_vSections.begin(), m_vSections.end(), _ui64Rva, []( uint64_t _ui64A, const MX_SECTION &_sR ) { return _ui64A < _sR.ui32Rva; } );
		if ( aIt == m_vSections.begin() ) { return false; }
		--aIt;
		if ( _ui64Rva - aIt->ui32Rva >= aIt->ui32MappedSize ) { return false; }
		return (aIt->ui32Characteristics & (0x20000000 | 0x00000020)) != 0;
	}

	/**
	 * Adds a symbol.
	 *
	 * \param _ui64Rva The address relative to the image base.
	 * \param _swsName The name.
	 * \param _ui8Kind The MX_SYMBOL_KINDS value.
	 **/
	void CDisasmPeSource::AddSymbol( uint64_t _ui64Rva, const CSecureWString &_swsName, uint8_t _ui8Kind ) {
		if ( _ui64Rva >= m_iInfo.ui32SizeOfImage || m_vSymbols.size() >= MX_PL_MAX_SYMBOLS * 4 ) { return; }
		MX_SYMBOL sSym;
		sSym.swsName = _swsName;
		sSym.ui64Address = m_iInfo.ui64ImageBase + _ui64Rva;
		sSym.ui8Kind = _ui8Kind;
		m_vSymbols.push_back( sSym );
	}

	/**
	 * Reads the exports.
	 **/
	void CDisasmPeSource::ReadExports() {
		const uint32_t ui32Dir = m_ui32Directories[0][0], ui32DirSize = m_ui32Directories[0][1];
		if ( !ui32Dir || ui32DirSize < 40 ) { return; }
		uint64_t ui64Base, ui64Funcs, ui64Names, ui64FuncTable, ui64NameTable, ui64OrdTable;
		if ( !ReadValue( ui32Dir + 16, 4, ui64Base ) || !ReadValue( ui32Dir + 20, 4, ui64Funcs ) || !ReadValue( ui32Dir + 24, 4, ui64Names ) ||
			!ReadValue( ui32Dir + 28, 4, ui64FuncTable ) || !ReadValue( ui32Dir + 32, 4, ui64NameTable ) || !ReadValue( ui32Dir + 36, 4, ui64OrdTable ) ) { return; }
		ui64Funcs = std::min<uint64_t>( ui64Funcs, MX_PL_MAX_SYMBOLS );
		ui64Names = std::min<uint64_t>( ui64Names, MX_PL_MAX_SYMBOLS );
		std::vector<CSecureWString> vNames;
		vNames.resize( size_t( ui64Funcs ) );
		for ( uint64_t I = 0; I < ui64Names; ++I ) {
			uint64_t ui64NameRva, ui64Ord;
			if ( !ReadValue( ui64NameTable + I * 4, 4, ui64NameRva ) || !ReadValue( ui64OrdTable + I * 2, 2, ui64Ord ) ) { break; }
			if ( ui64Ord >= ui64Funcs || !vNames[size_t( ui64Ord )].empty() ) { continue; }
			CSecureWString swsName;
			if ( ReadName( ui64NameRva, swsName ) ) { vNames[size_t( ui64Ord )] = swsName; }
		}
		const CSecureWString swsOrdinal = _DEC_WS_495FDFB3_Ordinal_;
		for ( uint64_t I = 0; I < ui64Funcs; ++I ) {
			uint64_t ui64Rva;
			if ( !ReadValue( ui64FuncTable + I * 4, 4, ui64Rva ) ) { break; }
			if ( !ui64Rva || ui64Rva >= m_iInfo.ui32SizeOfImage ) { continue; }
			if ( ui64Rva >= ui32Dir && ui64Rva < uint64_t( ui32Dir ) + ui32DirSize ) { continue; }
			CSecureWString swsName = vNames[size_t( I )];
			if ( swsName.empty() ) {
				swsName = swsOrdinal;
				swsName += std::to_wstring( ui64Base + I );
			}
			AddSymbol( ui64Rva, swsName, IsExecutable( ui64Rva ) ? uint8_t( MX_SK_FUNCTION ) : uint8_t( MX_SK_DATA ) );
		}
	}

	/**
	 * Reads the imports and the delay-load imports.
	 **/
	void CDisasmPeSource::ReadImports() {
		const uint32_t ui32Ptr = m_iInfo.b64 ? 8 : 4;
		const uint64_t ui64OrdFlag = m_iInfo.b64 ? 0x8000000000000000ULL : 0x80000000ULL;
		const CSecureWString swsImp = _DEC_WS_249396F2___imp_;
		uint64_t ui64Total = 0;
		auto fThunks = [&]( const CSecureWString &_swsDll, uint64_t _ui64NameTable, uint64_t _ui64Iat ) {
			CSecureWString swsDllBase = _swsDll;
			const size_t sDot = swsDllBase.rfind( L'.' );
			if ( sDot != CSecureWString::npos ) { swsDllBase.resize( sDot ); }
			for ( uint64_t J = 0; J < MX_PL_MAX_SYMBOLS && ui64Total < MX_PL_MAX_SYMBOLS; ++J, ++ui64Total ) {
				uint64_t ui64Thunk;
				if ( !ReadValue( _ui64NameTable + J * ui32Ptr, ui32Ptr, ui64Thunk ) || !ui64Thunk ) { break; }
				CSecureWString swsName = swsImp;
				if ( ui64Thunk & ui64OrdFlag ) {
					swsName += swsDllBase;
					swsName.push_back( L'_' );
					swsName += std::to_wstring( ui64Thunk & 0xFFFF );
				}
				else {
					CSecureWString swsFunc;
					if ( !ReadName( (ui64Thunk & 0x7FFFFFFF) + 2, swsFunc ) ) { continue; }
					swsName += swsFunc;
				}
				AddSymbol( _ui64Iat + J * ui32Ptr, swsName, MX_SK_IMPORT );
			}
		};
		const uint32_t ui32Dir = m_ui32Directories[1][0];
		if ( ui32Dir ) {
			for ( uint32_t I = 0; I < 4096; ++I ) {
				const uint64_t ui64Desc = uint64_t( ui32Dir ) + I * 20;
				uint64_t ui64Oft, ui64NameRva, ui64Ft;
				if ( !ReadValue( ui64Desc, 4, ui64Oft ) || !ReadValue( ui64Desc + 12, 4, ui64NameRva ) || !ReadValue( ui64Desc + 16, 4, ui64Ft ) ) { break; }
				if ( !ui64Oft && !ui64NameRva && !ui64Ft ) { break; }
				CSecureWString swsDll;
				if ( !ReadName( ui64NameRva, swsDll ) || !ui64Ft ) { continue; }
				fThunks( swsDll, ui64Oft ? ui64Oft : ui64Ft, ui64Ft );
			}
		}
		const uint32_t ui32Delay = m_ui32Directories[13][0];
		if ( ui32Delay ) {
			for ( uint32_t I = 0; I < 4096; ++I ) {
				const uint64_t ui64Desc = uint64_t( ui32Delay ) + I * 32;
				uint64_t ui64Attr, ui64NameRva, ui64Iat, ui64Int;
				if ( !ReadValue( ui64Desc, 4, ui64Attr ) || !ReadValue( ui64Desc + 4, 4, ui64NameRva ) || !ReadValue( ui64Desc + 12, 4, ui64Iat ) || !ReadValue( ui64Desc + 16, 4, ui64Int ) ) { break; }
				if ( !ui64NameRva && !ui64Iat && !ui64Int ) { break; }
				if ( !(ui64Attr & 1) ) {
					const uint64_t ui64Base = m_iInfo.ui64ImageBase & 0xFFFFFFFFULL;
					if ( ui64NameRva < ui64Base || ui64Iat < ui64Base || ui64Int < ui64Base ) { continue; }
					ui64NameRva -= ui64Base;
					ui64Iat -= ui64Base;
					ui64Int -= ui64Base;
				}
				CSecureWString swsDll;
				if ( !ReadName( ui64NameRva, swsDll ) || !ui64Iat || !ui64Int ) { continue; }
				fThunks( swsDll, ui64Int, ui64Iat );
			}
		}
	}

	/**
	 * Reads the TLS callbacks.
	 **/
	void CDisasmPeSource::ReadTls() {
		const uint32_t ui32Dir = m_ui32Directories[9][0];
		if ( !ui32Dir ) { return; }
		const uint32_t ui32Ptr = m_iInfo.b64 ? 8 : 4;
		uint64_t ui64Callbacks;
		if ( !ReadValue( uint64_t( ui32Dir ) + 3 * ui32Ptr, ui32Ptr, ui64Callbacks ) || ui64Callbacks < m_iInfo.ui64ImageBase ) { return; }
		const uint64_t ui64Array = ui64Callbacks - m_iInfo.ui64ImageBase;
		const CSecureWString swsTls = _DEC_WS_9C42D414_TlsCallback_;
		for ( uint32_t I = 0; I < 256; ++I ) {
			uint64_t ui64Va;
			if ( !ReadValue( ui64Array + uint64_t( I ) * ui32Ptr, ui32Ptr, ui64Va ) || !ui64Va ) { break; }
			if ( ui64Va < m_iInfo.ui64ImageBase ) { continue; }
			CSecureWString swsName = swsTls;
			swsName += std::to_wstring( I );
			AddSymbol( ui64Va - m_iInfo.ui64ImageBase, swsName, MX_SK_FUNCTION );
		}
	}

	/**
	 * Reads the functions of the exception directory (64-bit).
	 **/
	void CDisasmPeSource::ReadExceptions() {
		if ( !m_iInfo.b64 ) { return; }
		const uint32_t ui32Dir = m_ui32Directories[3][0], ui32Size = m_ui32Directories[3][1];
		if ( !ui32Dir || ui32Size < 12 ) { return; }
		const uint32_t ui32Count = std::min<uint32_t>( ui32Size / 12, MX_PL_MAX_SYMBOLS );
		const CSecureWString swsEmpty;
		for ( uint32_t I = 0; I < ui32Count; ++I ) {
			uint64_t ui64Begin;
			if ( !ReadValue( uint64_t( ui32Dir ) + uint64_t( I ) * 12, 4, ui64Begin ) ) { break; }
			if ( !ui64Begin || !IsExecutable( ui64Begin ) ) { continue; }
			AddSymbol( ui64Begin, swsEmpty, MX_SK_FUNCTION );
		}
	}

}	// namespace mx
