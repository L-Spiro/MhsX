#include "MXDisasmPeImage.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>


namespace mx {

	// == Functions.
	/**
	 * Reads a little-endian value at an address relative to the image base.
	 *
	 * \param _ui64Rva The relative address.
	 * \param _ui32Bytes The size (1 to 8).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if every byte was read.
	 **/
	bool CDisasmPeImage::ReadValue( uint64_t _ui64Rva, uint32_t _ui32Bytes, uint64_t &_ui64Value ) const {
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
	bool CDisasmPeImage::ReadName( uint64_t _ui64Rva, CSecureWString &_swsName ) const {
		_swsName.clear();
		uint8_t ui8Buf[64];
		for ( uint32_t I = 0; I < MX_PL_MAX_NAME; I += sizeof( ui8Buf ) ) {
			const size_t sGot = ReadRva( _ui64Rva + I, ui8Buf, sizeof( ui8Buf ) );
			for ( size_t J = 0; J < sGot; ++J ) {
				const uint8_t ui8C = ui8Buf[J];
				if ( !ui8C ) { return !_swsName.empty(); }
				if ( ui8C < 0x20 || ui8C >= 0x7F ) { return false; }
				_swsName.push_back( wchar_t( ui8C ) );
			}
			if ( sGot < sizeof( ui8Buf ) ) { return false; }
		}
		return false;
	}

	/**
	 * Reads the headers of the mapped image (at relative address 0).
	 *
	 * \param _hHeaders Receives the headers.
	 * \return Returns true if the headers are those of a supported x86 or x86-64 image.
	 **/
	bool CDisasmPeImage::ReadHeaders( MX_HEADERS &_hHeaders ) const {
		_hHeaders = MX_HEADERS();
		try {
			uint64_t ui64V;
			if ( !ReadValue( 0, 2, ui64V ) || ui64V != 0x5A4D ) { return false; }
			uint64_t ui64Pe;
			if ( !ReadValue( 0x3C, 4, ui64Pe ) || ui64Pe > 0x10000 ) { return false; }
			if ( !ReadValue( ui64Pe, 4, ui64V ) || ui64V != 0x4550 ) { return false; }
			const uint64_t ui64File = ui64Pe + 4;
			uint64_t ui64Machine, ui64Sections, ui64Stamp, ui64OptSize, ui64Chars;
			if ( !ReadValue( ui64File, 2, ui64Machine ) || !ReadValue( ui64File + 2, 2, ui64Sections ) || !ReadValue( ui64File + 4, 4, ui64Stamp ) ||
				!ReadValue( ui64File + 16, 2, ui64OptSize ) || !ReadValue( ui64File + 18, 2, ui64Chars ) ) { return false; }
			_hHeaders.ui16Machine = uint16_t( ui64Machine );
			_hHeaders.ui32TimeDateStamp = uint32_t( ui64Stamp );
			_hHeaders.ui16Characteristics = uint16_t( ui64Chars );
			if ( _hHeaders.ui16Machine != MX_M_I386 && _hHeaders.ui16Machine != MX_M_AMD64 ) { return false; }
			const uint64_t ui64Opt = ui64File + 20;
			if ( ui64OptSize < 0x60 ) { return false; }
			uint64_t ui64Magic;
			if ( !ReadValue( ui64Opt, 2, ui64Magic ) ) { return false; }
			if ( ui64Magic == 0x20B ) { _hHeaders.b64 = true; }
			else if ( ui64Magic != 0x10B ) { return false; }
			if ( _hHeaders.b64 != (_hHeaders.ui16Machine == MX_M_AMD64) ) { return false; }
			uint64_t ui64Entry, ui64Base, ui64SAlign, ui64FAlign, ui64Image, ui64Headers, ui64Subsystem, ui64DllChars, ui64DirCount;
			if ( !ReadValue( ui64Opt + 16, 4, ui64Entry ) || !ReadValue( ui64Opt + (_hHeaders.b64 ? 24 : 28), _hHeaders.b64 ? 8 : 4, ui64Base ) ||
				!ReadValue( ui64Opt + 32, 4, ui64SAlign ) || !ReadValue( ui64Opt + 36, 4, ui64FAlign ) || !ReadValue( ui64Opt + 56, 4, ui64Image ) ||
				!ReadValue( ui64Opt + 60, 4, ui64Headers ) || !ReadValue( ui64Opt + 68, 2, ui64Subsystem ) || !ReadValue( ui64Opt + 70, 2, ui64DllChars ) ) { return false; }
			const uint64_t ui64DirCountOff = ui64Opt + (_hHeaders.b64 ? 108 : 92);
			if ( !ReadValue( ui64DirCountOff, 4, ui64DirCount ) ) { ui64DirCount = 0; }
			_hHeaders.ui32EntryRva = uint32_t( ui64Entry );
			_hHeaders.ui64ImageBase = ui64Base;
			_hHeaders.ui32SectionAlignment = uint32_t( ui64SAlign );
			_hHeaders.ui32FileAlignment = uint32_t( ui64FAlign );
			_hHeaders.ui32SizeOfImage = uint32_t( ui64Image );
			_hHeaders.ui32SizeOfHeaders = uint32_t( ui64Headers );
			_hHeaders.ui16Subsystem = uint16_t( ui64Subsystem );
			_hHeaders.ui16DllCharacteristics = uint16_t( ui64DllChars );
			if ( !_hHeaders.ui32SectionAlignment || (_hHeaders.ui32SectionAlignment & (_hHeaders.ui32SectionAlignment - 1)) ) { _hHeaders.ui32SectionAlignment = 0x1000; }
			if ( !_hHeaders.ui32SizeOfImage || _hHeaders.ui32SizeOfImage > MX_PL_MAX_IMAGE ) { return false; }
			for ( uint32_t I = 0; I < std::min<uint64_t>( ui64DirCount, 16 ); ++I ) {
				const uint64_t ui64Off = ui64DirCountOff + 4 + I * 8;
				if ( ui64Off + 8 > ui64Opt + ui64OptSize ) { break; }
				uint64_t ui64Rva, ui64Size;
				if ( !ReadValue( ui64Off, 4, ui64Rva ) || !ReadValue( ui64Off + 4, 4, ui64Size ) ) { break; }
				_hHeaders.ui32Directories[I][0] = uint32_t( ui64Rva );
				_hHeaders.ui32Directories[I][1] = uint32_t( ui64Size );
			}
			const uint32_t ui32Align = _hHeaders.ui32SectionAlignment;
			auto fAlignUp = [&]( uint64_t _ui64V ) { return (_ui64V + (ui32Align - 1)) & ~uint64_t( ui32Align - 1 ); };
			const uint64_t ui64Table = ui64Opt + ui64OptSize;
			for ( uint32_t I = 0; I < ui64Sections && I < MX_PL_MAX_SECTIONS; ++I ) {
				const uint64_t ui64Off = ui64Table + I * 40;
				uint8_t ui8Sec[40];
				if ( ReadRva( ui64Off, ui8Sec, sizeof( ui8Sec ) ) != sizeof( ui8Sec ) ) { break; }
				auto fU32 = [&]( size_t _sAt ) { return uint32_t( ui8Sec[_sAt] ) | (uint32_t( ui8Sec[_sAt+1] ) << 8) | (uint32_t( ui8Sec[_sAt+2] ) << 16) | (uint32_t( ui8Sec[_sAt+3] ) << 24); };
				MX_IMAGE_SECTION sSec;
				for ( size_t J = 0; J < 8 && ui8Sec[J]; ++J ) { sSec.swsName.push_back( (ui8Sec[J] >= 0x20 && ui8Sec[J] < 0x7F) ? wchar_t( ui8Sec[J] ) : wchar_t( 0x00B7 ) ); }
				const uint32_t ui32VSize = fU32( 8 );
				sSec.ui32Rva = fU32( 12 );
				const uint32_t ui32RawSize = fU32( 16 );
				sSec.ui32Characteristics = fU32( 36 );
				const uint64_t ui64Virtual = ui32VSize ? ui32VSize : ui32RawSize;
				if ( !ui64Virtual || sSec.ui32Rva >= _hHeaders.ui32SizeOfImage ) { continue; }
				sSec.ui32Size = uint32_t( std::min<uint64_t>( fAlignUp( ui64Virtual ), uint64_t( _hHeaders.ui32SizeOfImage ) - sSec.ui32Rva ) );
				_hHeaders.vSections.push_back( sSec );
			}
			std::stable_sort( _hHeaders.vSections.begin(), _hHeaders.vSections.end(), []( const MX_IMAGE_SECTION &_sL, const MX_IMAGE_SECTION &_sR ) { return _sL.ui32Rva < _sR.ui32Rva; } );
			for ( size_t I = 0; I + 1 < _hHeaders.vSections.size(); ++I ) {
				const uint64_t ui64End = uint64_t( _hHeaders.vSections[I].ui32Rva ) + _hHeaders.vSections[I].ui32Size;
				if ( ui64End > _hHeaders.vSections[I+1].ui32Rva ) { _hHeaders.vSections[I].ui32Size = _hHeaders.vSections[I+1].ui32Rva - _hHeaders.vSections[I].ui32Rva; }
			}
			return true;
		}
		catch ( ... ) {
			_hHeaders = MX_HEADERS();
			return false;
		}
	}

	/**
	 * Reads the exports (forwarders are left out).
	 *
	 * \param _hHeaders The headers.
	 * \param _vExports Receives the exports.
	 **/
	void CDisasmPeImage::Exports( const MX_HEADERS &_hHeaders, std::vector<MX_EXPORT> &_vExports ) const {
		_vExports.clear();
		const uint32_t ui32Dir = _hHeaders.ui32Directories[0][0], ui32DirSize = _hHeaders.ui32Directories[0][1];
		if ( !ui32Dir || ui32DirSize < 40 ) { return; }
		try {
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
			for ( uint64_t I = 0; I < ui64Funcs; ++I ) {
				uint64_t ui64Rva;
				if ( !ReadValue( ui64FuncTable + I * 4, 4, ui64Rva ) ) { break; }
				if ( !ui64Rva || ui64Rva >= _hHeaders.ui32SizeOfImage ) { continue; }
				if ( ui64Rva >= ui32Dir && ui64Rva < uint64_t( ui32Dir ) + ui32DirSize ) { continue; }
				MX_EXPORT eExport;
				eExport.swsName = vNames[size_t( I )];
				eExport.ui64Rva = ui64Rva;
				eExport.ui32Ordinal = uint32_t( ui64Base + I );
				_vExports.push_back( eExport );
			}
		}
		catch ( ... ) { _vExports.clear(); }
	}

	/**
	 * Reads the import slots and the delay-load import slots.
	 *
	 * \param _hHeaders The headers.
	 * \param _vImports Receives the import slots.
	 **/
	void CDisasmPeImage::Imports( const MX_HEADERS &_hHeaders, std::vector<MX_IMPORT> &_vImports ) const {
		_vImports.clear();
		try {
			const uint32_t ui32Ptr = _hHeaders.PointerBytes();
			const uint64_t ui64OrdFlag = _hHeaders.b64 ? 0x8000000000000000ULL : 0x80000000ULL;
			auto fThunks = [&]( const CSecureWString &_swsDll, uint64_t _ui64NameTable, uint64_t _ui64Iat, bool _bNames ) {
				for ( uint64_t J = 0; J < MX_PL_MAX_SYMBOLS && _vImports.size() < MX_PL_MAX_SYMBOLS; ++J ) {
					uint64_t ui64Thunk;
					if ( !ReadValue( _ui64NameTable + J * ui32Ptr, ui32Ptr, ui64Thunk ) || !ui64Thunk ) { break; }
					MX_IMPORT iImport;
					iImport.swsModule = _swsDll;
					iImport.ui64SlotRva = _ui64Iat + J * ui32Ptr;
					if ( _bNames ) {
						if ( ui64Thunk & ui64OrdFlag ) {
							iImport.bByOrdinal = true;
							iImport.ui32Ordinal = uint32_t( ui64Thunk & 0xFFFF );
						}
						else { ReadName( (ui64Thunk & 0x7FFFFFFF) + 2, iImport.swsName ); }
					}
					_vImports.push_back( iImport );
				}
			};
			const uint32_t ui32Dir = _hHeaders.ui32Directories[1][0];
			if ( ui32Dir ) {
				for ( uint32_t I = 0; I < MX_PL_MAX_MODULES; ++I ) {
					const uint64_t ui64Desc = uint64_t( ui32Dir ) + I * 20;
					uint64_t ui64Oft, ui64NameRva, ui64Ft;
					if ( !ReadValue( ui64Desc, 4, ui64Oft ) || !ReadValue( ui64Desc + 12, 4, ui64NameRva ) || !ReadValue( ui64Desc + 16, 4, ui64Ft ) ) { break; }
					if ( !ui64Oft && !ui64NameRva && !ui64Ft ) { break; }
					CSecureWString swsDll;
					if ( !ReadName( ui64NameRva, swsDll ) || !ui64Ft ) { continue; }
					const bool bNames = ui64Oft || !Loaded();
					fThunks( swsDll, ui64Oft ? ui64Oft : ui64Ft, ui64Ft, bNames );
				}
			}
			const uint32_t ui32Delay = _hHeaders.ui32Directories[13][0];
			if ( ui32Delay ) {
				for ( uint32_t I = 0; I < MX_PL_MAX_MODULES; ++I ) {
					const uint64_t ui64Desc = uint64_t( ui32Delay ) + I * 32;
					uint64_t ui64Attr, ui64NameRva, ui64Iat, ui64Int;
					if ( !ReadValue( ui64Desc, 4, ui64Attr ) || !ReadValue( ui64Desc + 4, 4, ui64NameRva ) || !ReadValue( ui64Desc + 12, 4, ui64Iat ) || !ReadValue( ui64Desc + 16, 4, ui64Int ) ) { break; }
					if ( !ui64NameRva && !ui64Iat && !ui64Int ) { break; }
					if ( !(ui64Attr & 1) ) {
						const uint64_t ui64Base = _hHeaders.ui64ImageBase & 0xFFFFFFFFULL;
						if ( ui64NameRva < ui64Base || ui64Iat < ui64Base || ui64Int < ui64Base ) { continue; }
						ui64NameRva -= ui64Base;
						ui64Iat -= ui64Base;
						ui64Int -= ui64Base;
					}
					CSecureWString swsDll;
					if ( !ReadName( ui64NameRva, swsDll ) || !ui64Iat || !ui64Int ) { continue; }
					fThunks( swsDll, ui64Int, ui64Iat, true );
				}
			}
		}
		catch ( ... ) { _vImports.clear(); }
	}

	/**
	 * Reads the TLS callbacks.
	 *
	 * \param _hHeaders The headers.
	 * \param _vRvas Receives the addresses of the callbacks, relative to the image base.
	 **/
	void CDisasmPeImage::TlsCallbacks( const MX_HEADERS &_hHeaders, std::vector<uint64_t> &_vRvas ) const {
		_vRvas.clear();
		const uint32_t ui32Dir = _hHeaders.ui32Directories[9][0];
		if ( !ui32Dir ) { return; }
		try {
			const uint32_t ui32Ptr = _hHeaders.PointerBytes();
			uint64_t ui64Callbacks;
			if ( !ReadValue( uint64_t( ui32Dir ) + 3 * ui32Ptr, ui32Ptr, ui64Callbacks ) || ui64Callbacks < _hHeaders.ui64ImageBase ) { return; }
			const uint64_t ui64Array = ui64Callbacks - _hHeaders.ui64ImageBase;
			for ( uint32_t I = 0; I < 256; ++I ) {
				uint64_t ui64Va;
				if ( !ReadValue( ui64Array + uint64_t( I ) * ui32Ptr, ui32Ptr, ui64Va ) || !ui64Va ) { break; }
				if ( ui64Va < _hHeaders.ui64ImageBase || ui64Va - _hHeaders.ui64ImageBase >= _hHeaders.ui32SizeOfImage ) { continue; }
				_vRvas.push_back( ui64Va - _hHeaders.ui64ImageBase );
			}
		}
		catch ( ... ) { _vRvas.clear(); }
	}

	/**
	 * Reads the starts of the functions of the exception directory (64-bit), leaving out entries that continue another function (chained
	 *	unwind information).
	 *
	 * \param _hHeaders The headers.
	 * \param _vRvas Receives the addresses of the functions, relative to the image base.
	 **/
	void CDisasmPeImage::ExceptionFunctions( const MX_HEADERS &_hHeaders, std::vector<uint64_t> &_vRvas ) const {
		_vRvas.clear();
		if ( !_hHeaders.b64 ) { return; }
		const uint32_t ui32Dir = _hHeaders.ui32Directories[3][0], ui32Size = _hHeaders.ui32Directories[3][1];
		if ( !ui32Dir || ui32Size < 12 ) { return; }
		try {
			const uint32_t ui32Count = std::min<uint32_t>( ui32Size / 12, MX_PL_MAX_SYMBOLS );
			std::vector<uint8_t> vTable( size_t( ui32Count ) * 12 );
			const size_t sGot = ReadRva( ui32Dir, vTable.data(), vTable.size() );
			for ( size_t I = 0; I + 12 <= sGot; I += 12 ) {
				const uint64_t ui64Begin = uint64_t( vTable[I] ) | (uint64_t( vTable[I+1] ) << 8) | (uint64_t( vTable[I+2] ) << 16) | (uint64_t( vTable[I+3] ) << 24);
				if ( !ui64Begin || !IsExecutable( _hHeaders, ui64Begin ) ) { continue; }
				const uint64_t ui64Unwind = uint64_t( vTable[I+8] ) | (uint64_t( vTable[I+9] ) << 8) | (uint64_t( vTable[I+10] ) << 16) | (uint64_t( vTable[I+11] ) << 24);
				if ( ui64Unwind & 1 ) { continue; }
				uint8_t ui8Header = 0;
				if ( ReadRva( ui64Unwind, &ui8Header, 1 ) == 1 && ((ui8Header >> 3) & 0x04) ) { continue; }
				_vRvas.push_back( ui64Begin );
			}
		}
		catch ( ... ) { _vRvas.clear(); }
	}

	/**
	 * Makes the symbols of the image: the entry point (start or DllEntryPoint), exports, import slots (__imp_Name), TLS callbacks,
	 *	and the functions of the exception directory.
	 *
	 * \param _hHeaders The headers.
	 * \param _ui64Base The address at which the image is (or would be) loaded.
	 * \param _vSymbols Receives the symbols.
	 * \param _pvImports If not nullptr, receives the import slots.
	 * \param _pvExports If not nullptr, receives the exports.
	 **/
	void CDisasmPeImage::Symbols( const MX_HEADERS &_hHeaders, uint64_t _ui64Base, std::vector<CDisasmSource::MX_SYMBOL> &_vSymbols,
		std::vector<MX_IMPORT> * _pvImports, std::vector<MX_EXPORT> * _pvExports ) const {
		_vSymbols.clear();
		try {
			auto fAdd = [&]( uint64_t _ui64Rva, const CSecureWString &_swsName, uint8_t _ui8Kind ) {
				if ( _ui64Rva >= _hHeaders.ui32SizeOfImage ) { return; }
				CDisasmSource::MX_SYMBOL sSym;
				sSym.swsName = _swsName;
				sSym.ui64Address = _ui64Base + _ui64Rva;
				sSym.ui8Kind = _ui8Kind;
				_vSymbols.push_back( sSym );
			};
			fAdd( 0, CSecureWString( _DEC_WS_D9214B30___ImageBase ), CDisasmSource::MX_SK_DATA );
			if ( _hHeaders.ui32EntryRva ) {
				fAdd( _hHeaders.ui32EntryRva, _hHeaders.Dll() ? CSecureWString( _DEC_WS_26622747_DllEntryPoint ) : CSecureWString( _DEC_WS_9F79558F_start ), CDisasmSource::MX_SK_ENTRY );
			}
			std::vector<MX_EXPORT> vExports;
			Exports( _hHeaders, vExports );
			const CSecureWString swsOrdinal = _DEC_WS_495FDFB3_Ordinal_;
			for ( const auto & eExport : vExports ) {
				CSecureWString swsName = eExport.swsName;
				if ( swsName.empty() ) {
					swsName = swsOrdinal;
					swsName += std::to_wstring( eExport.ui32Ordinal );
				}
				fAdd( eExport.ui64Rva, swsName, (IsExecutable( _hHeaders, eExport.ui64Rva ) && !MangledData( swsName )) ? uint8_t( CDisasmSource::MX_SK_FUNCTION ) : uint8_t( CDisasmSource::MX_SK_DATA ) );
			}
			std::vector<MX_IMPORT> vImports;
			Imports( _hHeaders, vImports );
			for ( const auto & iImport : vImports ) {
				const CSecureWString swsName = ImportName( iImport );
				fAdd( iImport.ui64SlotRva, swsName, CDisasmSource::MX_SK_IMPORT );
			}
			std::vector<uint64_t> vRvas;
			TlsCallbacks( _hHeaders, vRvas );
			const CSecureWString swsTls = _DEC_WS_9C42D414_TlsCallback_;
			for ( size_t I = 0; I < vRvas.size(); ++I ) {
				CSecureWString swsName = swsTls;
				swsName += std::to_wstring( I );
				fAdd( vRvas[I], swsName, CDisasmSource::MX_SK_FUNCTION );
			}
			ExceptionFunctions( _hHeaders, vRvas );
			const CSecureWString swsEmpty;
			for ( uint64_t ui64Rva : vRvas ) { fAdd( ui64Rva, swsEmpty, CDisasmSource::MX_SK_FUNCTION ); }
			if ( _pvImports ) { (*_pvImports) = std::move( vImports ); }
			if ( _pvExports ) { (*_pvExports) = std::move( vExports ); }
		}
		catch ( ... ) {
			_vSymbols.clear();
			if ( _pvImports ) { _pvImports->clear(); }
			if ( _pvExports ) { _pvExports->clear(); }
		}
	}

	/**
	 * Determines whether an address relative to the image base is in an executable section.
	 *
	 * \param _hHeaders The headers.
	 * \param _ui64Rva The relative address.
	 * \return Returns true if the section is executable (or holds code).
	 **/
	bool CDisasmPeImage::IsExecutable( const MX_HEADERS &_hHeaders, uint64_t _ui64Rva ) {
		auto aIt = std::upper_bound( _hHeaders.vSections.begin(), _hHeaders.vSections.end(), _ui64Rva, []( uint64_t _ui64A, const MX_IMAGE_SECTION &_sR ) { return _ui64A < _sR.ui32Rva; } );
		if ( aIt == _hHeaders.vSections.begin() ) { return false; }
		--aIt;
		if ( _ui64Rva - aIt->ui32Rva >= aIt->ui32Size ) { return false; }
		return (aIt->ui32Characteristics & (0x20000000 | 0x00000020)) != 0;
	}

	/**
	 * Makes the name of an import slot (__imp_Name, or __imp_Module_Ordinal).
	 *
	 * \param _iImport The import slot.
	 * \return Returns the name, or an empty string if the slot has no name and no ordinal.
	 **/
	CSecureWString CDisasmPeImage::ImportName( const MX_IMPORT &_iImport ) {
		CSecureWString swsRet;
		try {
			if ( _iImport.swsName.empty() && !_iImport.bByOrdinal ) { return swsRet; }
			swsRet = _DEC_WS_249396F2___imp_;
			if ( !_iImport.swsName.empty() ) { swsRet += _iImport.swsName; }
			else {
				swsRet += ModuleBaseName( _iImport.swsModule );
				swsRet.push_back( L'_' );
				swsRet += std::to_wstring( _iImport.ui32Ordinal );
			}
		}
		catch ( ... ) { swsRet.clear(); }
		return swsRet;
	}

	/**
	 * Gets the name of a module without its extension (KERNEL32 for KERNEL32.dll).
	 *
	 * \param _swsModule The name of the module.
	 * \return Returns the name without the extension.
	 **/
	CSecureWString CDisasmPeImage::ModuleBaseName( const CSecureWString &_swsModule ) {
		CSecureWString swsRet;
		for ( wchar_t wcC : _swsModule ) {
			if ( wcC == L'\\' || wcC == L'/' ) { swsRet.clear(); }
			else { swsRet.push_back( wcC ); }
		}
		const size_t sDot = swsRet.rfind( L'.' );
		if ( sDot != CSecureWString::npos && sDot ) { swsRet.resize( sDot ); }
		return swsRet;
	}

	/**
	 * Determines whether an MSVC decorated name names data (a vftable, vbtable, RTTI descriptor, string literal, or variable).
	 *
	 * \param _swsName The name.
	 * \return Returns true if the name is decorated and names data.
	 **/
	bool CDisasmPeImage::MangledData( const CSecureWString &_swsName ) {
		if ( _swsName.size() < 4 || _swsName[0] != L'?' ) { return false; }
		if ( _swsName[1] == L'?' && _swsName[2] == L'_' && (_swsName[3] == L'7' || _swsName[3] == L'8' || _swsName[3] == L'R' || _swsName[3] == L'C') ) { return true; }
		for ( size_t I = 1; I + 2 < _swsName.size(); ++I ) {
			if ( _swsName[I] == L'@' && _swsName[I+1] == L'@' ) {
				const wchar_t wcCode = _swsName[I+2];
				return wcCode >= L'0' && wcCode <= L'4';
			}
		}
		return false;
	}

	/**
	 * Converts the IMAGE_SCN_* characteristics of a section to CDisasmSource::MX_SEGMENT_FLAGS.
	 *
	 * \param _ui32Characteristics The characteristics.
	 * \return Returns the flags.
	 **/
	uint32_t CDisasmPeImage::SegmentFlags( uint32_t _ui32Characteristics ) {
		uint32_t ui32Ret = 0;
		if ( _ui32Characteristics & 0x40000000 ) { ui32Ret |= CDisasmSource::MX_GF_READ; }
		if ( _ui32Characteristics & 0x80000000 ) { ui32Ret |= CDisasmSource::MX_GF_WRITE; }
		if ( _ui32Characteristics & 0x20000000 ) { ui32Ret |= CDisasmSource::MX_GF_EXECUTE; }
		if ( _ui32Characteristics & 0x00000020 ) { ui32Ret |= CDisasmSource::MX_GF_CODE; }
		if ( _ui32Characteristics & 0x00000040 ) { ui32Ret |= CDisasmSource::MX_GF_DATA; }
		if ( _ui32Characteristics & 0x00000080 ) { ui32Ret |= CDisasmSource::MX_GF_UNINITIALIZED; }
		return ui32Ret;
	}

	/**
	 * Makes the segments of an image from its headers (the headers, then each section).
	 *
	 * \param _hHeaders The headers.
	 * \param _ui64Base The address at which the image is seen.
	 * \param _vSegments Receives the segments, sorted by address.
	 **/
	void CDisasmPeImage::SectionSegments( const MX_HEADERS &_hHeaders, uint64_t _ui64Base, std::vector<CDisasmSource::MX_SEGMENT> &_vSegments ) {
		_vSegments.clear();
		try {
			uint64_t ui64HeaderEnd = _hHeaders.vSections.empty() ? _hHeaders.ui32SizeOfImage : _hHeaders.vSections[0].ui32Rva;
			if ( !ui64HeaderEnd ) { ui64HeaderEnd = std::min<uint64_t>( _hHeaders.ui32SizeOfHeaders, _hHeaders.ui32SizeOfImage ); }
			if ( ui64HeaderEnd ) {
				CDisasmSource::MX_SEGMENT sSeg;
				sSeg.swsName = _DEC_WS_9E8A6F47_HEADER;
				sSeg.ui64First = _ui64Base;
				sSeg.ui64Size = ui64HeaderEnd;
				sSeg.ui32Flags = CDisasmSource::MX_GF_READ | CDisasmSource::MX_GF_DATA;
				_vSegments.push_back( sSeg );
			}
			for ( const auto & sSec : _hHeaders.vSections ) {
				if ( !sSec.ui32Size || sSec.ui32Rva >= _hHeaders.ui32SizeOfImage ) { continue; }
				CDisasmSource::MX_SEGMENT sSeg;
				sSeg.swsName = sSec.swsName;
				sSeg.ui64First = _ui64Base + sSec.ui32Rva;
				sSeg.ui64Size = std::min<uint64_t>( sSec.ui32Size, uint64_t( _hHeaders.ui32SizeOfImage ) - sSec.ui32Rva );
				sSeg.ui32Flags = SegmentFlags( sSec.ui32Characteristics );
				_vSegments.push_back( sSeg );
			}
			std::stable_sort( _vSegments.begin(), _vSegments.end(), []( const CDisasmSource::MX_SEGMENT &_sL, const CDisasmSource::MX_SEGMENT &_sR ) { return _sL.ui64First < _sR.ui64First; } );
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Converts import slots to CDisasmSource::MX_IMPORT_INFO.
	 *
	 * \param _vImports The import slots.
	 * \param _ui64Base The address at which the image is seen.
	 * \param _vInfo Receives the imports, sorted by the address of their slots.
	 **/
	void CDisasmPeImage::ImportInfo( const std::vector<MX_IMPORT> &_vImports, uint64_t _ui64Base, std::vector<CDisasmSource::MX_IMPORT_INFO> &_vInfo ) {
		_vInfo.clear();
		try {
			_vInfo.reserve( _vImports.size() );
			for ( const auto & iImport : _vImports ) {
				CDisasmSource::MX_IMPORT_INFO iiInfo;
				iiInfo.swsModule = iImport.swsModule;
				iiInfo.swsName = iImport.swsName;
				iiInfo.ui64Slot = _ui64Base + iImport.ui64SlotRva;
				iiInfo.ui32Ordinal = iImport.ui32Ordinal;
				iiInfo.bByOrdinal = iImport.bByOrdinal;
				_vInfo.push_back( iiInfo );
			}
			std::stable_sort( _vInfo.begin(), _vInfo.end(), []( const CDisasmSource::MX_IMPORT_INFO &_iL, const CDisasmSource::MX_IMPORT_INFO &_iR ) { return _iL.ui64Slot < _iR.ui64Slot; } );
		}
		catch ( ... ) { _vInfo.clear(); }
	}

	/**
	 * Converts exports to CDisasmSource::MX_EXPORT_INFO.
	 *
	 * \param _hHeaders The headers.
	 * \param _vExports The exports.
	 * \param _ui64Base The address at which the image is seen.
	 * \param _vInfo Receives the exports, sorted by address.
	 **/
	void CDisasmPeImage::ExportInfo( const MX_HEADERS &_hHeaders, const std::vector<MX_EXPORT> &_vExports, uint64_t _ui64Base, std::vector<CDisasmSource::MX_EXPORT_INFO> &_vInfo ) {
		_vInfo.clear();
		try {
			_vInfo.reserve( _vExports.size() );
			for ( const auto & eExport : _vExports ) {
				if ( eExport.ui64Rva >= _hHeaders.ui32SizeOfImage ) { continue; }
				CDisasmSource::MX_EXPORT_INFO eiInfo;
				eiInfo.swsName = eExport.swsName;
				eiInfo.ui64Address = _ui64Base + eExport.ui64Rva;
				eiInfo.ui32Ordinal = eExport.ui32Ordinal;
				eiInfo.bData = !IsExecutable( _hHeaders, eExport.ui64Rva ) || MangledData( eExport.swsName );
				_vInfo.push_back( eiInfo );
			}
			std::stable_sort( _vInfo.begin(), _vInfo.end(), []( const CDisasmSource::MX_EXPORT_INFO &_eL, const CDisasmSource::MX_EXPORT_INFO &_eR ) {
				if ( _eL.ui64Address != _eR.ui64Address ) { return _eL.ui64Address < _eR.ui64Address; }
				return _eL.ui32Ordinal < _eR.ui32Ordinal;
			} );
		}
		catch ( ... ) { _vInfo.clear(); }
	}

}	// namespace mx
