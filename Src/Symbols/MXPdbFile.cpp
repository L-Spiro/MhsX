#include "MXPdbFile.h"
#include "../Files/MXFile.h"
#include "../Utilities/MXHashes.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstring>

namespace mx {

	// == Functions.
	/**
	 * Reads only the identity of a symbol file.
	 *
	 * \param _wsPath The file.
	 * \param _iIdentity Receives the identity.
	 * \return Returns true if the identity was read.
	 **/
	bool CPdbFile::ReadIdentity( const std::wstring &_wsPath, MX_IDENTITY &_iIdentity ) {
		_iIdentity = MX_IDENTITY();
		try {
			CFile fFile;
			if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) {
				_iIdentity.wsError = _DEC_WS_8A93A0B1_The_file_could_not_be_opened_;
				return false;
			}
			return ReadIdentity( fFile, _iIdentity, nullptr );
		}
		catch ( ... ) {
			_iIdentity.wsError = _DEC_WS_3381F8D5_Not_enough_memory_;
			return false;
		}
	}

	/**
	 * Reads the identity and the symbols of a symbol file.
	 *
	 * \param _wsPath The file.
	 * \param _vImageSections The sections of the image, used when the PDB has no section headers.
	 * \return Returns true if the file was read.  Portable PDBs succeed with no symbols.
	 **/
	bool CPdbFile::Load( const std::wstring &_wsPath, const std::vector<MX_IMAGE_SECTION_HEADER> &_vImageSections ) {
		m_iIdentity = MX_IDENTITY();
		m_vSymbols.clear();
		m_sModules = 0;
		m_wsWarning.clear();
		try {
			CFile fFile;
			if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) {
				m_iIdentity.wsError = _DEC_WS_8A93A0B1_The_file_could_not_be_opened_;
				return false;
			}
			MX_MSF mMsf;
			if ( !ReadIdentity( fFile, m_iIdentity, &mMsf ) ) { return false; }
			if ( m_iIdentity.ui32Format == MX_F_PORTABLE ) {
				m_wsWarning = _DEC_WS_BE94F9F1_Portable_PDBs_describe_managed_code_by_metadata_token__they_contain_no_native_symbol_addresses_;
				return true;
			}
			if ( m_iIdentity.ui32Format == MX_F_MSF2 ) {
				m_wsWarning = _DEC_WS_C662339E_PDB_2_0_files_are_matched_by_signature_and_age__but_their_symbols_are_not_indexed_;
				return true;
			}
			std::vector<uint8_t> vDbi;
			if ( !ReadStream( mMsf, 3, vDbi ) || vDbi.size() < 64 ) {
				m_wsWarning = _DEC_WS_536A82DB_The_PDB_has_no_DBI_stream__so_it_has_no_symbols_;
				return true;
			}
			const uint16_t ui16SymRecords = U16( &vDbi[20] );
			const int32_t i32ModInfo = int32_t( U32( &vDbi[24] ) );
			const int32_t i32SecContrib = int32_t( U32( &vDbi[28] ) );
			const int32_t i32SecMap = int32_t( U32( &vDbi[32] ) );
			const int32_t i32SourceInfo = int32_t( U32( &vDbi[36] ) );
			const int32_t i32TypeServer = int32_t( U32( &vDbi[40] ) );
			const int32_t i32OptDbg = int32_t( U32( &vDbi[48] ) );
			const int32_t i32Ec = int32_t( U32( &vDbi[52] ) );
			const int64_t i64Sizes[] = { i32ModInfo, i32SecContrib, i32SecMap, i32SourceInfo, i32TypeServer, i32Ec, i32OptDbg };
			uint64_t ui64Total = 64;
			for ( int64_t i64S : i64Sizes ) {
				if ( i64S < 0 ) {
					m_wsWarning = _DEC_WS_DA313F39_The_DBI_stream_has_a_negative_substream_size_;
					return true;
				}
				ui64Total += uint64_t( i64S );
			}
			if ( ui64Total > vDbi.size() ) {
				m_wsWarning = _DEC_WS_E8BC44CC_The_DBI_substreams_extend_beyond_the_stream_;
				return true;
			}
			const size_t sOptStart = size_t( 64 + uint64_t( i32ModInfo ) + uint64_t( i32SecContrib ) + uint64_t( i32SecMap ) + uint64_t( i32SourceInfo ) + uint64_t( i32TypeServer ) + uint64_t( i32Ec ) );
			auto fOptStream = [&]( uint32_t _ui32Index ) -> uint32_t {
				if ( uint64_t( _ui32Index ) * 2 + 2 > uint64_t( i32OptDbg ) ) { return 0xFFFF; }
				return U16( &vDbi[sOptStart+_ui32Index*2] );
			};
			std::vector<std::pair<uint32_t, uint32_t>> vOmap;
			std::vector<MX_IMAGE_SECTION_HEADER> vSections;
			const uint32_t ui32OmapStream = fOptStream( 4 );
			std::vector<uint8_t> vTmp;
			if ( ui32OmapStream != 0xFFFF && ReadStream( mMsf, ui32OmapStream, vTmp ) ) {
				for ( size_t I = 0; I + 8 <= vTmp.size(); I += 8 ) { vOmap.push_back( { U32( &vTmp[I] ), U32( &vTmp[I+4] ) } ); }
				std::sort( vOmap.begin(), vOmap.end() );
			}
			const uint32_t ui32SectStream = fOptStream( vOmap.size() ? 10 : 5 );
			if ( ui32SectStream != 0xFFFF && ReadStream( mMsf, ui32SectStream, vTmp ) ) {
				for ( size_t I = 0; I + sizeof( MX_IMAGE_SECTION_HEADER ) <= vTmp.size() && vSections.size() < 0x10000; I += sizeof( MX_IMAGE_SECTION_HEADER ) ) {
					MX_IMAGE_SECTION_HEADER ishSect;
					std::memcpy( &ishSect, &vTmp[I], sizeof( ishSect ) );
					vSections.push_back( ishSect );
				}
			}
			if ( vSections.empty() ) {
				vSections = _vImageSections;
				vOmap.clear();
			}
			if ( ui16SymRecords != 0xFFFF && ReadStream( mMsf, ui16SymRecords, vTmp ) ) { ReadRecords( vTmp, 0, vTmp.size(), false, vSections, vOmap ); }
			size_t sPos = 64;
			const size_t sModEnd = 64 + size_t( i32ModInfo );
			while ( sPos + 64 <= sModEnd && m_vSymbols.size() < MX_MAX_SYMBOLS ) {
				const uint16_t ui16Stream = U16( &vDbi[sPos+34] );
				const uint32_t ui32SymBytes = U32( &vDbi[sPos+36] );
				size_t sName = sPos + 64;
				for ( int I = 0; I < 2; ++I ) {
					while ( sName < sModEnd && vDbi[sName] ) { ++sName; }
					++sName;
				}
				sName = (sName + 3) & ~size_t( 3 );
				++m_sModules;
				if ( ui16Stream != 0xFFFF && ui32SymBytes >= 4 && ReadStream( mMsf, ui16Stream, vTmp ) ) {
					ReadRecords( vTmp, 4, std::min<size_t>( ui32SymBytes, vTmp.size() ), true, vSections, vOmap );
				}
				if ( sName <= sPos ) { break; }
				sPos = sName;
			}
			std::sort( m_vSymbols.begin(), m_vSymbols.end(), []( const MX_SYMBOL &_sA, const MX_SYMBOL &_sB ) {
				if ( _sA.ui32Rva != _sB.ui32Rva ) { return _sA.ui32Rva < _sB.ui32Rva; }
				return _sA.ui32Kind < _sB.ui32Kind;
			} );
			if ( m_vSymbols.size() >= MX_MAX_SYMBOLS ) { m_wsWarning = _DEC_WS_18680FD5_Only_the_first_20_000_000_symbols_were_read_; }
			return true;
		}
		catch ( ... ) {
			m_vSymbols.clear();
			m_iIdentity.wsError = _DEC_WS_DDCF5E5F_Not_enough_memory_to_read_the_symbols_;
			return false;
		}
	}

	/**
	 * Hashes a symbol file for comparison with a PDB_CHECKSUM record.
	 *
	 * \param _wsPath The file.
	 * \param _iIdentity The identity of the file (the PDB ID of a Portable PDB is hashed as zeros).
	 * \param _vDigest Receives the 32-byte SHA-256 digest.
	 * \return Returns true if the file was hashed.
	 **/
	bool CPdbFile::Sha256( const std::wstring &_wsPath, const MX_IDENTITY &_iIdentity, std::vector<uint8_t> &_vDigest ) {
		_vDigest.clear();
		try {
			CFile fFile;
			if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) { return false; }
			const uint64_t ui64Size = fFile.Size();
			if ( fFile.MovePointerTo( 0 ) != 0 ) { return false; }
			CHashes::MX_SHA256 sSha;
			std::vector<uint8_t> vBuffer( 1024 * 1024 );
			uint64_t ui64Pos = 0;
			while ( ui64Pos < ui64Size ) {
				const DWORD dwWant = DWORD( std::min<uint64_t>( vBuffer.size(), ui64Size - ui64Pos ) );
				if ( fFile.Read( vBuffer.data(), dwWant ) != dwWant ) { return false; }
				if ( _iIdentity.ui32Format == MX_F_PORTABLE ) {
					for ( uint64_t I = 0; I < 20; ++I ) {
						const uint64_t ui64Byte = _iIdentity.ui64IdOffset + I;
						if ( ui64Byte >= ui64Pos && ui64Byte < ui64Pos + dwWant ) { vBuffer[size_t( ui64Byte - ui64Pos )] = 0; }
					}
				}
				sSha.Update( vBuffer.data(), dwWant );
				ui64Pos += dwWant;
			}
			_vDigest.resize( 32 );
			sSha.Final( _vDigest.data() );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the name of a symbol kind.
	 *
	 * \param _ui32Kind The kind (MX_SYMBOL_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPdbFile::KindName( uint32_t _ui32Kind ) {
		switch ( _ui32Kind ) {
			case MX_SK_FUNCTION : { return _DEC_WS_33D8746B_Function; }
			case MX_SK_DATA : { return _DEC_WS_0DC15C5D_Data; }
			case MX_SK_PUBLIC : { return _DEC_WS_3C182B2B_Public; }
			case MX_SK_THUNK : { return _DEC_WS_860715B8_Thunk; }
			default : { return _DEC_WS_CF667FEC_Label; }
		}
	}

	/**
	 * Gets the name of a format.
	 *
	 * \param _ui32Format The format (MX_FORMAT).
	 * \return Returns the name.
	 **/
	std::wstring CPdbFile::FormatName( uint32_t _ui32Format ) {
		switch ( _ui32Format ) {
			case MX_F_MSF7 : { return _DEC_WS_A91B5676_Native_PDB_7_0; }
			case MX_F_MSF2 : { return _DEC_WS_AFD0949D_Native_PDB_2_0; }
			case MX_F_PORTABLE : { return _DEC_WS_35B4D827_Portable_PDB; }
			default : { return _DEC_WS_D49AF7E6_Not_a_symbol_file; }
		}
	}

	/**
	 * Opens an MSF 7.0 file and reads its stream directory.
	 *
	 * \param _fFile The open file.
	 * \param _mMsf Receives the directory.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the directory was read.
	 **/
	bool CPdbFile::OpenMsf( CFile &_fFile, MX_MSF &_mMsf, std::wstring &_wsError ) {
		uint8_t ui8Super[56];
		if ( !ReadAt( _fFile, 0, ui8Super, sizeof( ui8Super ) ) ) {
			_wsError = _DEC_WS_D526FA46_The_file_is_too_small_to_be_a_PDB_;
			return false;
		}
		_mMsf.pfFile = &_fFile;
		_mMsf.ui32BlockSize = U32( &ui8Super[32] );
		_mMsf.ui32NumBlocks = U32( &ui8Super[40] );
		const uint32_t ui32DirBytes = U32( &ui8Super[44] );
		const uint32_t ui32MapAddr = U32( &ui8Super[52] );
		const uint32_t ui32Bs = _mMsf.ui32BlockSize;
		if ( ui32Bs < 512 || ui32Bs > 65536 || (ui32Bs & (ui32Bs - 1)) ) {
			_wsError = _DEC_WS_3D6C4559_The_MSF_block_size_is_invalid_;
			return false;
		}
		if ( uint64_t( _mMsf.ui32NumBlocks ) * ui32Bs > _mMsf.ui64FileSize + ui32Bs ) {
			_wsError = _DEC_WS_F1548A00_The_MSF_block_count_exceeds_the_file_size_;
			return false;
		}
		if ( ui32DirBytes < 4 || ui32DirBytes > 256 * 1024 * 1024 ) {
			_wsError = _DEC_WS_87C642B3_The_MSF_stream_directory_size_is_invalid_;
			return false;
		}
		const uint32_t ui32DirBlocks = (ui32DirBytes + ui32Bs - 1) / ui32Bs;
		if ( uint64_t( ui32DirBlocks ) * 4 > ui32Bs * 16ULL || ui32MapAddr >= _mMsf.ui32NumBlocks ) {
			_wsError = _DEC_WS_7C0D6A86_The_MSF_block_map_is_invalid_;
			return false;
		}
		std::vector<uint8_t> vMap( size_t( ui32DirBlocks ) * 4 );
		if ( !ReadAt( _fFile, uint64_t( ui32MapAddr ) * ui32Bs, vMap.data(), uint32_t( vMap.size() ) ) ) {
			_wsError = _DEC_WS_BC33C511_The_MSF_block_map_cannot_be_read_;
			return false;
		}
		std::vector<uint8_t> vDir( size_t( ui32DirBlocks ) * ui32Bs );
		for ( uint32_t I = 0; I < ui32DirBlocks; ++I ) {
			const uint32_t ui32Block = U32( &vMap[I*4] );
			if ( ui32Block >= _mMsf.ui32NumBlocks || !ReadAt( _fFile, uint64_t( ui32Block ) * ui32Bs, &vDir[size_t( I ) * ui32Bs], ui32Bs ) ) {
				_wsError = _DEC_WS_A774D29F_The_MSF_stream_directory_cannot_be_read_;
				return false;
			}
		}
		vDir.resize( ui32DirBytes );
		const uint32_t ui32Streams = U32( &vDir[0] );
		if ( ui32Streams > MX_MAX_STREAMS || 4 + uint64_t( ui32Streams ) * 4 > vDir.size() ) {
			_wsError = _DEC_WS_D2C09868_The_MSF_stream_count_is_invalid_;
			return false;
		}
		_mMsf.vStreamSizes.resize( ui32Streams );
		_mMsf.vStreamBlocks.resize( ui32Streams );
		size_t sPos = 4 + size_t( ui32Streams ) * 4;
		for ( uint32_t I = 0; I < ui32Streams; ++I ) {
			uint32_t ui32Size = U32( &vDir[4+I*4] );
			if ( ui32Size == 0xFFFFFFFF ) { ui32Size = 0; }
			_mMsf.vStreamSizes[I] = ui32Size;
			const uint32_t ui32Blocks = (ui32Size + ui32Bs - 1) / ui32Bs;
			if ( sPos + uint64_t( ui32Blocks ) * 4 > vDir.size() ) {
				_wsError = _DEC_WS_8AF85627_The_MSF_stream_directory_is_truncated_;
				return false;
			}
			_mMsf.vStreamBlocks[I].resize( ui32Blocks );
			for ( uint32_t J = 0; J < ui32Blocks; ++J ) {
				_mMsf.vStreamBlocks[I][J] = U32( &vDir[sPos] );
				sPos += 4;
			}
		}
		return true;
	}

	/**
	 * Reads a stream of an MSF 7.0 file.
	 *
	 * \param _mMsf The directory.
	 * \param _ui32Stream The stream.
	 * \param _vData Receives the bytes.
	 * \return Returns true if the stream exists and was read completely.
	 **/
	bool CPdbFile::ReadStream( const MX_MSF &_mMsf, uint32_t _ui32Stream, std::vector<uint8_t> &_vData ) {
		_vData.clear();
		if ( !_mMsf.pfFile || _ui32Stream >= _mMsf.vStreamSizes.size() ) { return false; }
		const uint32_t ui32Size = _mMsf.vStreamSizes[_ui32Stream];
		if ( ui32Size > MX_MAX_STREAM ) { return false; }
		_vData.resize( ui32Size );
		const uint32_t ui32Bs = _mMsf.ui32BlockSize;
		uint32_t ui32Done = 0;
		for ( uint32_t ui32Block : _mMsf.vStreamBlocks[_ui32Stream] ) {
			if ( ui32Done >= ui32Size ) { break; }
			const uint32_t ui32Len = std::min( ui32Bs, ui32Size - ui32Done );
			if ( ui32Block >= _mMsf.ui32NumBlocks || !ReadAt( (*_mMsf.pfFile), uint64_t( ui32Block ) * ui32Bs, &_vData[ui32Done], ui32Len ) ) {
				_vData.clear();
				return false;
			}
			ui32Done += ui32Len;
		}
		return ui32Done == ui32Size;
	}

	/**
	 * Reads the identity from an open file.
	 *
	 * \param _fFile The open file.
	 * \param _iIdentity Receives the identity.
	 * \param _pmMsf If not nullptr and the file is MSF 7.0, receives the directory.
	 * \return Returns true if the identity was read.
	 **/
	bool CPdbFile::ReadIdentity( CFile &_fFile, MX_IDENTITY &_iIdentity, MX_MSF * _pmMsf ) {
		_iIdentity.ui64FileSize = _fFile.Size();
		uint8_t ui8Head[48] = {};
		if ( _iIdentity.ui64FileSize < 32 || !ReadAt( _fFile, 0, ui8Head, uint32_t( std::min<uint64_t>( sizeof( ui8Head ), _iIdentity.ui64FileSize ) ) ) ) {
			_iIdentity.wsError = _DEC_WS_4723CB76_The_file_is_too_small_to_be_a_symbol_file_;
			return false;
		}
		std::string sMsf7 = _DEC_S_3A8DD25B_Microsoft_C_C___MSF_7_00;
		for ( char cC : { '\r', '\n', char( 0x1A ), 'D', 'S', char( 0 ), char( 0 ), char( 0 ) } ) { sMsf7.push_back( cC ); }
		std::string sMsf2 = _DEC_S_91EE0F14_Microsoft_C_C___program_database_2_00;
		for ( char cC : { '\r', '\n', char( 0x1A ), 'J', 'G', char( 0 ), char( 0 ) } ) { sMsf2.push_back( cC ); }
		if ( std::equal( sMsf7.begin(), sMsf7.end(), ui8Head ) ) {
			_iIdentity.ui32Format = MX_F_MSF7;
			MX_MSF mLocal;
			MX_MSF & mMsf = _pmMsf ? (*_pmMsf) : mLocal;
			mMsf.ui64FileSize = _iIdentity.ui64FileSize;
			if ( !OpenMsf( _fFile, mMsf, _iIdentity.wsError ) ) { return false; }
			std::vector<uint8_t> vInfo;
			if ( !ReadStream( mMsf, 1, vInfo ) || vInfo.size() < 28 ) {
				_iIdentity.wsError = _DEC_WS_E5B3DAC5_The_PDB_information_stream_is_missing_or_truncated_;
				return false;
			}
			_iIdentity.ui32Version = U32( &vInfo[0] );
			_iIdentity.ui32Signature = U32( &vInfo[4] );
			_iIdentity.ui32Age = U32( &vInfo[8] );
			std::copy( vInfo.begin() + 12, vInfo.begin() + 28, _iIdentity.ui8Guid );
			std::vector<uint8_t> vDbiHead;
			if ( mMsf.vStreamSizes.size() > 3 && mMsf.vStreamSizes[3] >= 64 && mMsf.vStreamBlocks[3].size() && mMsf.vStreamBlocks[3][0] < mMsf.ui32NumBlocks ) {
				uint8_t ui8Dbi[64];
				if ( ReadAt( _fFile, uint64_t( mMsf.vStreamBlocks[3][0] ) * mMsf.ui32BlockSize, ui8Dbi, std::min<uint32_t>( 64, mMsf.ui32BlockSize ) ) ) {
					_iIdentity.ui32DbiAge = U32( &ui8Dbi[8] );
					_iIdentity.bDbiAge = true;
					_iIdentity.ui16Machine = U16( &ui8Dbi[60] );
				}
			}
			_iIdentity.bValid = true;
			return true;
		}
		if ( std::equal( sMsf2.begin(), sMsf2.end(), ui8Head ) ) {
			_iIdentity.ui32Format = MX_F_MSF2;
			return ReadMsf2Identity( _fFile, _iIdentity );
		}
		if ( U32( ui8Head ) == 0x424A5342 ) {
			_iIdentity.ui32Format = MX_F_PORTABLE;
			return ReadPortableIdentity( _fFile, _iIdentity );
		}
		_iIdentity.wsError = _DEC_WS_4E7190D5_The_file_is_not_a_PDB__no_MSF_or_metadata_signature__;
		return false;
	}

	/**
	 * Reads a Portable PDB identity.
	 *
	 * \param _fFile The open file.
	 * \param _iIdentity Receives the identity.
	 * \return Returns true if the #Pdb stream was found.
	 **/
	bool CPdbFile::ReadPortableIdentity( CFile &_fFile, MX_IDENTITY &_iIdentity ) {
		const uint32_t ui32Want = uint32_t( std::min<uint64_t>( _iIdentity.ui64FileSize, 4096 ) );
		std::vector<uint8_t> vHead( ui32Want );
		if ( !ReadAt( _fFile, 0, vHead.data(), ui32Want ) || ui32Want < 20 ) {
			_iIdentity.wsError = _DEC_WS_F4F09C7D_The_metadata_header_cannot_be_read_;
			return false;
		}
		const uint32_t ui32VerLen = U32( &vHead[12] );
		if ( uint64_t( 16 ) + ui32VerLen + 4 > vHead.size() ) {
			_iIdentity.wsError = _DEC_WS_63CBC9C2_The_metadata_version_string_is_truncated_;
			return false;
		}
		size_t sPos = 16 + ui32VerLen;
		const uint16_t ui16Streams = U16( &vHead[sPos+2] );
		sPos += 4;
		for ( uint16_t I = 0; I < ui16Streams && sPos + 8 <= vHead.size(); ++I ) {
			const uint32_t ui32Off = U32( &vHead[sPos] ), ui32Size = U32( &vHead[sPos+4] );
			sPos += 8;
			std::string sName;
			while ( sPos < vHead.size() && vHead[sPos] && sName.size() < 32 ) { sName.push_back( char( vHead[sPos++] ) ); }
			sPos = (sPos + 1 + 3) & ~size_t( 3 );
			if ( sName == _DEC_S_5D525FAB__Pdb && ui32Size >= 20 ) {
				uint8_t ui8Id[20];
				if ( !ReadAt( _fFile, ui32Off, ui8Id, 20 ) ) { break; }
				std::copy( ui8Id, ui8Id + 16, _iIdentity.ui8Guid );
				_iIdentity.ui32Stamp = U32( &ui8Id[16] );
				_iIdentity.ui64IdOffset = ui32Off;
				_iIdentity.ui32Age = 1;
				_iIdentity.bValid = true;
				return true;
			}
		}
		_iIdentity.wsError = _DEC_WS_E8F3AE1C_The_metadata_has_no__Pdb_stream__it_is_not_a_Portable_PDB_;
		return false;
	}

	/**
	 * Reads an MSF 2.0 identity.
	 *
	 * \param _fFile The open file.
	 * \param _iIdentity Receives the identity.
	 * \return Returns true if the identity was read.
	 **/
	bool CPdbFile::ReadMsf2Identity( CFile &_fFile, MX_IDENTITY &_iIdentity ) {
		uint8_t ui8Head[60];
		if ( !ReadAt( _fFile, 0, ui8Head, sizeof( ui8Head ) ) ) {
			_iIdentity.wsError = _DEC_WS_981E1499_The_PDB_2_0_header_is_truncated_;
			return false;
		}
		const uint32_t ui32Bs = U32( &ui8Head[44] );
		const uint16_t ui16Pages = U16( &ui8Head[50] );
		const uint32_t ui32RootSize = U32( &ui8Head[52] );
		if ( ui32Bs < 512 || ui32Bs > 65536 || (ui32Bs & (ui32Bs - 1)) || ui32RootSize < 4 || ui32RootSize > 16 * 1024 * 1024 ) {
			_iIdentity.wsError = _DEC_WS_E3096727_The_PDB_2_0_header_is_invalid_;
			return false;
		}
		const uint32_t ui32RootPages = (ui32RootSize + ui32Bs - 1) / ui32Bs;
		if ( 60 + uint64_t( ui32RootPages ) * 2 > ui32Bs ) {
			_iIdentity.wsError = _DEC_WS_D768C687_The_PDB_2_0_root_directory_is_too_large_;
			return false;
		}
		std::vector<uint8_t> vPages( size_t( ui32RootPages ) * 2 );
		if ( !ReadAt( _fFile, 60, vPages.data(), uint32_t( vPages.size() ) ) ) { return false; }
		std::vector<uint8_t> vRoot( size_t( ui32RootPages ) * ui32Bs );
		for ( uint32_t I = 0; I < ui32RootPages; ++I ) {
			const uint16_t ui16Page = U16( &vPages[I*2] );
			if ( ui16Page >= ui16Pages || !ReadAt( _fFile, uint64_t( ui16Page ) * ui32Bs, &vRoot[size_t( I ) * ui32Bs], ui32Bs ) ) {
				_iIdentity.wsError = _DEC_WS_77C7256E_The_PDB_2_0_root_directory_cannot_be_read_;
				return false;
			}
		}
		vRoot.resize( ui32RootSize );
		const uint16_t ui16Streams = U16( &vRoot[0] );
		if ( ui16Streams < 2 || 4 + uint64_t( ui16Streams ) * 8 > vRoot.size() ) {
			_iIdentity.wsError = _DEC_WS_CD313AE3_The_PDB_2_0_stream_table_is_invalid_;
			return false;
		}
		size_t sPagePos = 4 + size_t( ui16Streams ) * 8;
		const uint32_t ui32Size0 = U32( &vRoot[4] );
		const uint32_t ui32Size1 = U32( &vRoot[12] );
		sPagePos += size_t( ((ui32Size0 == 0xFFFFFFFF ? 0 : ui32Size0) + ui32Bs - 1) / ui32Bs ) * 2;
		if ( ui32Size1 < 12 || ui32Size1 == 0xFFFFFFFF || sPagePos + 2 > vRoot.size() ) {
			_iIdentity.wsError = _DEC_WS_A0E838AA_The_PDB_2_0_information_stream_is_missing_;
			return false;
		}
		const uint16_t ui16Page = U16( &vRoot[sPagePos] );
		uint8_t ui8Info[12];
		if ( ui16Page >= ui16Pages || !ReadAt( _fFile, uint64_t( ui16Page ) * ui32Bs, ui8Info, 12 ) ) {
			_iIdentity.wsError = _DEC_WS_D0727B14_The_PDB_2_0_information_stream_cannot_be_read_;
			return false;
		}
		_iIdentity.ui32Version = U32( &ui8Info[0] );
		_iIdentity.ui32Signature = U32( &ui8Info[4] );
		_iIdentity.ui32Age = U32( &ui8Info[8] );
		_iIdentity.bValid = true;
		return true;
	}

	/**
	 * Reads symbol records.
	 *
	 * \param _vData The stream.
	 * \param _sStart The first record.
	 * \param _sEnd The end of the records.
	 * \param _bModule True for a module stream (procedures and locals), false for the symbol-record stream.
	 * \param _vSections The sections used to convert segment:offset pairs.
	 * \param _vOmap The OMAP_FROM_SRC table, or empty.
	 **/
	void CPdbFile::ReadRecords( const std::vector<uint8_t> &_vData, size_t _sStart, size_t _sEnd, bool _bModule,
		const std::vector<MX_IMAGE_SECTION_HEADER> &_vSections, const std::vector<std::pair<uint32_t, uint32_t>> &_vOmap ) {
		auto fRva = [&]( uint16_t _ui16Seg, uint32_t _ui32Off, uint32_t &_ui32Rva ) {
			if ( _ui16Seg == 0 || _ui16Seg > _vSections.size() ) { return false; }
			uint64_t ui64Rva = uint64_t( _vSections[_ui16Seg-1].VirtualAddress ) + _ui32Off;
			if ( ui64Rva > 0xFFFFFFFFULL ) { return false; }
			if ( _vOmap.size() ) {
				auto aIt = std::upper_bound( _vOmap.begin(), _vOmap.end(), std::make_pair( uint32_t( ui64Rva ), 0xFFFFFFFFU ) );
				if ( aIt == _vOmap.begin() ) { return false; }
				--aIt;
				if ( aIt->second == 0 ) { return false; }
				ui64Rva = uint64_t( aIt->second ) + (ui64Rva - aIt->first);
				if ( ui64Rva > 0xFFFFFFFFULL ) { return false; }
			}
			_ui32Rva = uint32_t( ui64Rva );
			return true;
		};
		auto fName = [&]( size_t _sFrom, size_t _sRecEnd ) {
			std::string sName;
			for ( size_t I = _sFrom; I < _sRecEnd && _vData[I]; ++I ) { sName.push_back( char( _vData[I] ) ); }
			return sName;
		};
		size_t sPos = _sStart;
		const size_t sEnd = std::min( _sEnd, _vData.size() );
		while ( sPos + 4 <= sEnd && m_vSymbols.size() < MX_MAX_SYMBOLS ) {
			const uint16_t ui16Len = U16( &_vData[sPos] );
			const uint16_t ui16Kind = U16( &_vData[sPos+2] );
			const size_t sRecEnd = sPos + 2 + ui16Len;
			if ( ui16Len < 2 || sRecEnd > sEnd ) { break; }
			const size_t sBody = sPos + 4;
			const size_t sBodyLen = sRecEnd - sBody;
			MX_SYMBOL sSym;
			bool bAdd = false;
			switch ( ui16Kind ) {
				case 0x110E : {
					if ( _bModule || sBodyLen < 10 ) { break; }
					const uint32_t ui32Flags = U32( &_vData[sBody] );
					if ( !fRva( U16( &_vData[sBody+8] ), U32( &_vData[sBody+4] ), sSym.ui32Rva ) ) { break; }
					sSym.ui32Kind = MX_SK_PUBLIC;
					sSym.bCode = (ui32Flags & 0x3) != 0;
					sSym.sName = fName( sBody + 10, sRecEnd );
					bAdd = true;
					break;
				}
				case 0x110C : {}		MX_FALLTHROUGH
				case 0x110D : {}		MX_FALLTHROUGH
				case 0x1112 : {}		MX_FALLTHROUGH
				case 0x1113 : {
					if ( _bModule || sBodyLen < 10 ) { break; }
					if ( !fRva( U16( &_vData[sBody+8] ), U32( &_vData[sBody+4] ), sSym.ui32Rva ) ) { break; }
					sSym.ui32Kind = MX_SK_DATA;
					sSym.bLocal = ui16Kind == 0x110C || ui16Kind == 0x1112;
					sSym.sName = fName( sBody + 10, sRecEnd );
					bAdd = true;
					break;
				}
				case 0x110F : {}		MX_FALLTHROUGH
				case 0x1110 : {}		MX_FALLTHROUGH
				case 0x1146 : {}		MX_FALLTHROUGH
				case 0x1147 : {
					if ( !_bModule || sBodyLen < 35 ) { break; }
					if ( !fRva( U16( &_vData[sBody+32] ), U32( &_vData[sBody+28] ), sSym.ui32Rva ) ) { break; }
					sSym.ui32Kind = MX_SK_FUNCTION;
					sSym.ui32Size = U32( &_vData[sBody+12] );
					sSym.bSizeKnown = true;
					sSym.bCode = true;
					sSym.bLocal = ui16Kind == 0x110F || ui16Kind == 0x1146;
					sSym.sName = fName( sBody + 35, sRecEnd );
					bAdd = true;
					break;
				}
				case 0x1102 : {
					if ( !_bModule || sBodyLen < 21 ) { break; }
					if ( !fRva( U16( &_vData[sBody+16] ), U32( &_vData[sBody+12] ), sSym.ui32Rva ) ) { break; }
					sSym.ui32Kind = MX_SK_THUNK;
					sSym.ui32Size = U16( &_vData[sBody+18] );
					sSym.bSizeKnown = true;
					sSym.bCode = true;
					sSym.sName = fName( sBody + 21, sRecEnd );
					bAdd = true;
					break;
				}
				case 0x1105 : {
					if ( !_bModule || sBodyLen < 7 ) { break; }
					if ( !fRva( U16( &_vData[sBody+4] ), U32( &_vData[sBody] ), sSym.ui32Rva ) ) { break; }
					sSym.ui32Kind = MX_SK_LABEL;
					sSym.bCode = true;
					sSym.sName = fName( sBody + 7, sRecEnd );
					bAdd = true;
					break;
				}
				default : {}
			}
			if ( bAdd && sSym.sName.size() ) { m_vSymbols.push_back( std::move( sSym ) ); }
			sPos = sRecEnd;
		}
	}

	/**
	 * Reads bytes at a file offset.
	 *
	 * \param _fFile The file.
	 * \param _ui64Offset The offset.
	 * \param _pvDst Receives the bytes.
	 * \param _ui32Size The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPdbFile::ReadAt( CFile &_fFile, uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size ) {
		if ( !_ui32Size ) { return true; }
		if ( _fFile.MovePointerTo( _ui64Offset ) != _ui64Offset ) { return false; }
		return _fFile.Read( _pvDst, _ui32Size ) == _ui32Size;
	}

}	// namespace mx
