#include "MXDisasm3dsSource.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmArm.h"
#include "MXDisasmPica200.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/**
		 * Rounds up to a multiple of a power of 2.
		 *
		 * \param _ui64Value The value.
		 * \param _ui64Align The power of 2.
		 * \return Returns the rounded value.
		 **/
		inline uint64_t												AlignUp( uint64_t _ui64Value, uint64_t _ui64Align ) { return (_ui64Value + (_ui64Align - 1)) & ~(_ui64Align - 1); }

		/**
		 * Reads a little-endian 32-bit value.
		 *
		 * \param _pui8Bytes The bytes.
		 * \return Returns the value.
		 **/
		inline uint32_t												Le32( const uint8_t * _pui8Bytes ) {
			return uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24);
		}

		/**
		 * Writes a little-endian 32-bit value.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _ui32Value The value.
		 **/
		inline void													Put32( uint8_t * _pui8Bytes, uint32_t _ui32Value ) {
			_pui8Bytes[0] = uint8_t( _ui32Value );
			_pui8Bytes[1] = uint8_t( _ui32Value >> 8 );
			_pui8Bytes[2] = uint8_t( _ui32Value >> 16 );
			_pui8Bytes[3] = uint8_t( _ui32Value >> 24 );
		}

		/**
		 * Makes a segment.
		 *
		 * \param _swsName The name.
		 * \param _ui64First The first address.
		 * \param _ui64Size The number of addresses.
		 * \param _ui32Flags The CDisasmSource::MX_SEGMENT_FLAGS.
		 * \param _bFile True if the bytes come unchanged from the file.
		 * \param _ui64FileOffset The offset of the first byte in the file.
		 * \param _ui64FileSize The number of bytes from the file.
		 * \return Returns the segment.
		 **/
		CDisasmSource::MX_SEGMENT									Segment( const CSecureWString &_swsName, uint64_t _ui64First, uint64_t _ui64Size, uint32_t _ui32Flags,
			bool _bFile, uint64_t _ui64FileOffset, uint64_t _ui64FileSize ) {
			CDisasmSource::MX_SEGMENT sSeg;
			sSeg.swsName = _swsName;
			sSeg.ui64First = _ui64First;
			sSeg.ui64Size = _ui64Size;
			sSeg.ui32Flags = _ui32Flags;
			sSeg.bFile = _bFile;
			sSeg.ui64FileOffset = _bFile ? _ui64FileOffset : 0;
			sSeg.ui64FileSize = _bFile ? _ui64FileSize : 0;
			return sSeg;
		}

		/**
		 * Makes a symbol.
		 *
		 * \param _swsName The name.
		 * \param _ui64Address The address (bit 0 selects Thumb for ARM code if _bArm).
		 * \param _ui8Kind The CDisasmSource::MX_SYMBOL_KINDS.
		 * \param _bArm True for ARM code (an odd address is Thumb code).
		 * \return Returns the symbol.
		 **/
		CDisasmSource::MX_SYMBOL									Symbol( const CSecureWString &_swsName, uint64_t _ui64Address, uint8_t _ui8Kind, bool _bArm ) {
			CDisasmSource::MX_SYMBOL sSym;
			sSym.swsName = _swsName;
			sSym.ui64Address = _bArm ? (_ui64Address & ~1ULL) : _ui64Address;
			sSym.ui8Kind = _ui8Kind;
			if ( _bArm && (_ui64Address & 1) ) { sSym.ui32Mode = MX_DM_THUMB; }
			return sSym;
		}

		/**
		 * Maps a register number of a shader binary's uniform table to a CDisasmPica200 register ID.
		 *
		 * \param _ui32Number The number (0x00-0x0F v, 0x10-0x6F c, 0x70-0x73 i, 0x78-0x87 b).
		 * \return Returns the ID, or MX_DV_NO_REGISTER.
		 **/
		uint32_t													UniformRegister( uint32_t _ui32Number ) {
			if ( _ui32Number < 0x10 ) { return CDisasmPica200::MX_R_V0 + _ui32Number; }
			if ( _ui32Number < 0x70 ) { return CDisasmPica200::MX_R_C0 + (_ui32Number - 0x10); }
			if ( _ui32Number < 0x74 ) { return CDisasmPica200::MX_R_I0 + (_ui32Number - 0x70); }
			if ( _ui32Number >= 0x78 && _ui32Number < 0x88 ) { return CDisasmPica200::MX_R_B0 + (_ui32Number - 0x78); }
			return MX_DV_NO_REGISTER;
		}

	}	// namespace

	CDisasm3dsSource::CDisasm3dsSource() {
	}
	CDisasm3dsSource::~CDisasm3dsSource() {
	}

	// == Functions.
	/**
	 * Loads a file.
	 *
	 * \param _vFile The file (taken).
	 * \param _swsName The file name.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasm3dsSource::Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName ) {
		m_vFile.clear();
		m_vImages.clear();
		m_swsTitle.clear();
		m_ui32Format = MX_F_NONE;
		try {
			const uint32_t ui32Format = Detect( _vFile.data(), _vFile.size() );
			if ( ui32Format == MX_F_NONE ) { return MX_LR_NOT_3DS; }
			m_vFile = std::move( _vFile );
			m_swsName = _swsName;
			m_ui32Format = ui32Format;
			uint32_t ui32Ret = MX_LR_NOT_3DS;
			switch ( ui32Format ) {
				case MX_F_SHBIN : {
					size_t sDvlb = 0;
					while ( sDvlb + 8 <= m_vFile.size() && !Magic( sDvlb, MX_M_DVLB ) ) { sDvlb += 4; }
					ui32Ret = LoadShbin( sDvlb );
					break;
				}
				case MX_F_3DSX : {
					ui32Ret = Load3dsx();
					break;
				}
				case MX_F_NCCH : {
					ui32Ret = LoadNcch( 0 );
					break;
				}
				case MX_F_NCSD : {
					const uint32_t ui32Unit = 0x200U << std::min<uint32_t>( m_vFile[0x18E], 8 );
					ui32Ret = LoadNcch( size_t( uint64_t( FileWord( 0x120 ) ) * ui32Unit ) );
					break;
				}
				case MX_F_CIA : {
					uint64_t ui64Off = AlignUp( FileWord( 0x00 ), 64 );
					ui64Off += AlignUp( FileWord( 0x08 ), 64 );
					ui64Off += AlignUp( FileWord( 0x0C ), 64 );
					ui64Off += AlignUp( FileWord( 0x10 ), 64 );
					if ( !InFile( ui64Off, 0x200 ) ) {
						ui32Ret = MX_LR_BAD_HEADER;
						break;
					}
					ui32Ret = Magic( size_t( ui64Off ) + 0x100, MX_M_NCCH ) ? LoadNcch( size_t( ui64Off ) ) : uint32_t( MX_LR_ENCRYPTED );
					break;
				}
				case MX_F_FIRM : {
					ui32Ret = LoadFirm();
					break;
				}
				default : {}
			}
			if ( ui32Ret != MX_LR_OK || m_vImages.empty() ) {
				m_vFile.clear();
				m_vImages.clear();
				m_ui32Format = MX_F_NONE;
				return ui32Ret == MX_LR_OK ? uint32_t( MX_LR_NO_CODE ) : ui32Ret;
			}
			return MX_LR_OK;
		}
		catch ( ... ) {
			m_vFile.clear();
			m_vImages.clear();
			m_ui32Format = MX_F_NONE;
			return MX_LR_OUT_OF_MEMORY;
		}
	}

	/**
	 * Determines the format of a file from its first bytes.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns an MX_FORMATS value (MX_F_NONE if the bytes are not a known 3DS format).
	 **/
	uint32_t CDisasm3dsSource::Detect( const uint8_t * _pui8Bytes, size_t _sSize ) {
		if ( !_pui8Bytes || _sSize < 0x20 ) { return MX_F_NONE; }
		const uint32_t ui32First = Le32( _pui8Bytes );
		if ( ui32First == MX_M_DVLB ) { return MX_F_SHBIN; }
		if ( ui32First == MX_M_3DSX ) { return MX_F_3DSX; }
		if ( ui32First == MX_M_FIRM && _sSize >= 0x200 ) { return MX_F_FIRM; }
		if ( ui32First == MX_M_BCSH || ui32First == MX_M_CGFX ) {
			for ( size_t I = 4; I + 8 <= _sSize; I += 4 ) {
				if ( Le32( _pui8Bytes + I ) == MX_M_DVLB ) { return MX_F_SHBIN; }
			}
			return MX_F_NONE;
		}
		if ( _sSize >= 0x200 ) {
			const uint32_t ui32Magic = Le32( _pui8Bytes + 0x100 );
			if ( ui32Magic == MX_M_NCCH ) { return MX_F_NCCH; }
			if ( ui32Magic == MX_M_NCSD ) { return MX_F_NCSD; }
		}
		if ( ui32First == MX_M_CIA_HEADER && _sSize > 0x2040 && Le32( _pui8Bytes + 0x08 ) < 0x100000 && Le32( _pui8Bytes + 0x0C ) < 0x100000 && Le32( _pui8Bytes + 0x10 ) < 0x1000000 ) {
			return MX_F_CIA;
		}
		return MX_F_NONE;
	}

	/**
	 * Describes a space.
	 *
	 * \param _sSpace The space.
	 * \param _sSpaceInfo Receives the description.
	 * \return Returns true if the space exists.
	 **/
	bool CDisasm3dsSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace >= m_vImages.size() ) { return false; }
		const MX_IMAGE & iImage = m_vImages[_sSpace];
		try {
			_sSpaceInfo.swsName = iImage.swsName;
		}
		catch ( ... ) {}
		_sSpaceInfo.ui64First = iImage.ui64Base;
		_sSpaceInfo.ui64Size = iImage.vBytes.size();
		_sSpaceInfo.ui32Architecture = iImage.ui32Architecture;
		_sSpaceInfo.ui32Model = iImage.ui32Model;
		_sSpaceInfo.ui32Flags = MX_SF_CODE;
		_sSpaceInfo.ui32Region = uint32_t( _sSpace );
		_sSpaceInfo.ui64TrustFirst = iImage.ui64TrustFirst;
		_sSpaceInfo.ui64TrustEnd = iImage.ui64TrustEnd;
		return true;
	}

	/**
	 * Reads bytes.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes wanted.
	 * \return Returns the number of bytes read.
	 **/
	size_t CDisasm3dsSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( _sSpace >= m_vImages.size() || !_pui8Dst ) { return 0; }
		const MX_IMAGE & iImage = m_vImages[_sSpace];
		if ( _ui64Address < iImage.ui64Base || _ui64Address - iImage.ui64Base >= iImage.vBytes.size() ) { return 0; }
		const size_t sOff = size_t( _ui64Address - iImage.ui64Base );
		const size_t sCount = std::min( _sSize, iImage.vBytes.size() - sOff );
		std::memcpy( _pui8Dst, iImage.vBytes.data() + sOff, sCount );
		return sCount;
	}

	/**
	 * Gets the offset in the file of an address.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the byte comes unchanged from the file.
	 **/
	bool CDisasm3dsSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		if ( _sSpace >= m_vImages.size() ) { return false; }
		for ( const auto & sSeg : m_vImages[_sSpace].vSegments ) {
			if ( sSeg.bFile && _ui64Address >= sSeg.ui64First && _ui64Address - sSeg.ui64First < sSeg.ui64FileSize ) {
				_ui64Offset = sSeg.ui64FileOffset + (_ui64Address - sSeg.ui64First);
				return true;
			}
		}
		return false;
	}

	/**
	 * Gets how the bytes of a space can be changed.
	 *
	 * \param _sSpace The space.
	 * \return Returns MX_PT_FILE if bytes of the space come unchanged from the file.
	 **/
	uint8_t CDisasm3dsSource::PatchTarget( size_t _sSpace ) const {
		if ( _sSpace >= m_vImages.size() ) { return MX_PT_NONE; }
		for ( const auto & sSeg : m_vImages[_sSpace].vSegments ) {
			if ( sSeg.bFile && sSeg.ui64FileSize ) { return MX_PT_FILE; }
		}
		return MX_PT_NONE;
	}

	/**
	 * Changes bytes of the file (and of every space that shows them).
	 *
	 * \param _ui64Offset The offset.
	 * \param _pui8Src The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes changed.
	 **/
	size_t CDisasm3dsSource::PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || _ui64Offset >= m_vFile.size() ) { return 0; }
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vFile.size() - _ui64Offset ) );
		std::memcpy( m_vFile.data() + size_t( _ui64Offset ), _pui8Src, sCount );
		const uint64_t ui64End = _ui64Offset + sCount;
		for ( auto & iImage : m_vImages ) {
			for ( const auto & sSeg : iImage.vSegments ) {
				if ( !sSeg.bFile || !sSeg.ui64FileSize ) { continue; }
				const uint64_t ui64SegEnd = sSeg.ui64FileOffset + sSeg.ui64FileSize;
				const uint64_t ui64First = std::max( _ui64Offset, sSeg.ui64FileOffset );
				const uint64_t ui64Last = std::min( ui64End, ui64SegEnd );
				if ( ui64First >= ui64Last ) { continue; }
				const uint64_t ui64Addr = sSeg.ui64First + (ui64First - sSeg.ui64FileOffset);
				if ( ui64Addr < iImage.ui64Base ) { continue; }
				const uint64_t ui64Img = ui64Addr - iImage.ui64Base;
				if ( ui64Img >= iImage.vBytes.size() ) { continue; }
				const size_t sCopy = size_t( std::min<uint64_t>( ui64Last - ui64First, iImage.vBytes.size() - ui64Img ) );
				std::memcpy( iImage.vBytes.data() + size_t( ui64Img ), m_vFile.data() + size_t( ui64First ), sCopy );
			}
		}
		return sCount;
	}

	/**
	 * Gets the address of a byte of the file.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Offset The offset in the file.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the byte is loaded unchanged.
	 **/
	bool CDisasm3dsSource::AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const {
		if ( _sSpace >= m_vImages.size() ) { return false; }
		for ( const auto & sSeg : m_vImages[_sSpace].vSegments ) {
			if ( sSeg.bFile && _ui64Offset >= sSeg.ui64FileOffset && _ui64Offset - sSeg.ui64FileOffset < sSeg.ui64FileSize ) {
				_ui64Address = sSeg.ui64First + (_ui64Offset - sSeg.ui64FileOffset);
				return true;
			}
		}
		return false;
	}

	/**
	 * Determines whether the loader changed any byte of a range (3DSX relocations).
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns true if a relocation touches the range.
	 **/
	bool CDisasm3dsSource::Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const {
		if ( _sSpace >= m_vImages.size() || !_sSize ) { return false; }
		const std::vector<uint32_t> & vRel = m_vImages[_sSpace].vRelocated;
		const uint64_t ui64First = _ui64Address >= 3 ? _ui64Address - 3 : 0;
		auto aIt = std::lower_bound( vRel.begin(), vRel.end(), ui64First, []( uint32_t _ui32A, uint64_t _ui64B ) { return _ui32A < _ui64B; } );
		return aIt != vRel.end() && (*aIt) < _ui64Address + _sSize;
	}

	/**
	 * Gets the symbols.
	 *
	 * \param _sSpace The space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasm3dsSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		if ( _sSpace >= m_vImages.size() ) { return; }
		try {
			_vSymbols = m_vImages[_sSpace].vSymbols;
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the segments.
	 *
	 * \param _sSpace The space.
	 * \param _vSegments Receives the segments.
	 **/
	void CDisasm3dsSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		if ( _sSpace >= m_vImages.size() ) { return; }
		try {
			_vSegments = m_vImages[_sSpace].vSegments;
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Gets the operand descriptors and register names of a shader space.
	 *
	 * \param _sSpace The space.
	 * \param _dddData Receives the data.
	 * \return Returns true if the space is a shader program with data.
	 **/
	bool CDisasm3dsSource::DecoderData( size_t _sSpace, MX_DIS_DECODER_DATA &_dddData ) const {
		_dddData = MX_DIS_DECODER_DATA();
		if ( _sSpace >= m_vImages.size() || !m_vImages[_sSpace].dddData.bPresent ) { return false; }
		try {
			_dddData = m_vImages[_sSpace].dddData;
			return true;
		}
		catch ( ... ) {
			_dddData = MX_DIS_DECODER_DATA();
			return false;
		}
	}

	/**
	 * Gets the name of the format of the file.
	 *
	 * \return Returns the name.
	 **/
	CSecureWString CDisasm3dsSource::FormatName() const {
		try {
			switch ( m_ui32Format ) {
				case MX_F_SHBIN : { return _DEC_WS_F8B9A44E_3DS_shader_binary__SHBIN_; }
				case MX_F_3DSX : { return _DEC_WS_BA94369B_3DS_homebrew_executable__3DSX_; }
				case MX_F_NCCH : { return _DEC_WS_739D04D5_3DS_executable_content__NCCH_CXI_; }
				case MX_F_NCSD : { return _DEC_WS_B14A0506_3DS_card_image__CCI_; }
				case MX_F_CIA : { return _DEC_WS_54F2055E_3DS_installable_archive__CIA_; }
				case MX_F_FIRM : { return _DEC_WS_0FC7064E_3DS_firmware__FIRM_; }
				default : {}
			}
		}
		catch ( ... ) {}
		return CSecureWString();
	}

	/**
	 * Decompresses code compressed with Nintendo's backward LZ77 (the .code of an NCCH with CompressExefsCode set).
	 *
	 * \param _pui8Src The compressed bytes.
	 * \param _sSize The number of compressed bytes.
	 * \param _vDst Receives the decompressed bytes.
	 * \return Returns true if the bytes were decompressed.
	 **/
	bool CDisasm3dsSource::DecompressBlz( const uint8_t * _pui8Src, size_t _sSize, std::vector<uint8_t> &_vDst ) {
		_vDst.clear();
		if ( !_pui8Src || _sSize < 8 || _sSize > MX_L_MAX_IMAGE ) { return false; }
		const uint32_t ui32TopBottom = Le32( _pui8Src + _sSize - 8 );
		const uint32_t ui32Extra = Le32( _pui8Src + _sSize - 4 );
		const uint32_t ui32Footer = ui32TopBottom >> 24;
		const uint32_t ui32Top = ui32TopBottom & 0xFFFFFF;
		if ( ui32Footer < 8 || ui32Footer > _sSize || ui32Top > _sSize || ui32Top < ui32Footer || uint64_t( _sSize ) + ui32Extra > MX_L_MAX_IMAGE ) { return false; }
		try {
			_vDst.assign( _sSize + ui32Extra, 0 );
		}
		catch ( ... ) {
			_vDst.clear();
			return false;
		}
		std::memcpy( _vDst.data(), _pui8Src, _sSize );
		size_t sIn = _sSize - ui32Footer;
		size_t sOut = _vDst.size();
		const size_t sStop = _sSize - ui32Top;
		while ( sIn > sStop ) {
			uint8_t ui8Control = _pui8Src[--sIn];
			for ( uint32_t I = 0; I < 8; ++I ) {
				if ( sIn <= sStop || !sOut ) { break; }
				if ( ui8Control & 0x80 ) {
					if ( sIn < 2 ) {
						_vDst.clear();
						return false;
					}
					sIn -= 2;
					const uint32_t ui32Seg = uint32_t( _pui8Src[sIn] ) | (uint32_t( _pui8Src[sIn+1] ) << 8);
					const size_t sLen = ((ui32Seg >> 12) & 0xF) + 3;
					const size_t sDisp = (ui32Seg & 0xFFF) + 2;
					if ( sOut < sLen ) {
						_vDst.clear();
						return false;
					}
					for ( size_t J = 0; J < sLen; ++J ) {
						if ( sOut + sDisp >= _vDst.size() ) {
							_vDst.clear();
							return false;
						}
						const uint8_t ui8Data = _vDst[sOut+sDisp];
						_vDst[--sOut] = ui8Data;
					}
				}
				else {
					if ( !sIn ) {
						_vDst.clear();
						return false;
					}
					_vDst[--sOut] = _pui8Src[--sIn];
				}
				ui8Control <<= 1;
			}
		}
		return true;
	}

	/**
	 * Loads a shader binary.
	 *
	 * \param _sDvlb The offset of the DVLB header.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasm3dsSource::LoadShbin( size_t _sDvlb ) {
		if ( !Magic( _sDvlb, MX_M_DVLB ) ) { return MX_LR_BAD_HEADER; }
		const uint32_t ui32Dvles = FileWord( _sDvlb + 4 );
		if ( !ui32Dvles || ui32Dvles > 64 ) { return MX_LR_BAD_HEADER; }
		const size_t sDvlp = _sDvlb + 8 + size_t( ui32Dvles ) * 4;
		if ( !InFile( sDvlp, 0x28 ) || !Magic( sDvlp, MX_M_DVLP ) ) { return MX_LR_BAD_HEADER; }
		const uint64_t ui64Code = uint64_t( sDvlp ) + FileWord( sDvlp + 0x08 );
		const uint32_t ui32Words = FileWord( sDvlp + 0x0C );
		if ( !ui32Words || ui32Words > MX_L_MAX_SHADER_WORDS || !InFile( ui64Code, uint64_t( ui32Words ) * 4 ) ) { return MX_LR_BAD_HEADER; }
		MX_IMAGE iImage;
		iImage.swsName = _DEC_WS_92B7B5A4_Shader_program;
		iImage.ui32Architecture = MX_DA_PICA200;
		iImage.vBytes.assign( m_vFile.begin() + size_t( ui64Code ), m_vFile.begin() + size_t( ui64Code + uint64_t( ui32Words ) * 4 ) );
		iImage.vSegments.push_back( Segment( _DEC_WS_ADA8899E_PROGRAM, 0, iImage.vBytes.size(), MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE, true, ui64Code, iImage.vBytes.size() ) );
		iImage.ui64TrustFirst = iImage.ui64TrustEnd = 0;

		const uint64_t ui64Desc = uint64_t( sDvlp ) + FileWord( sDvlp + 0x10 );
		const uint32_t ui32Descs = std::min<uint32_t>( FileWord( sDvlp + 0x14 ), 128 );
		for ( uint32_t I = 0; I < ui32Descs; ++I ) {
			if ( !InFile( ui64Desc + uint64_t( I ) * 8, 4 ) ) { break; }
			iImage.dddData.vWords.push_back( FileWord( size_t( ui64Desc ) + size_t( I ) * 8 ) );
		}
		iImage.dddData.bPresent = true;

		std::vector<CSecureWString> vOutputs;
		{
			const CSecureWString swsOutputs = _DEC_WS_3E518D7F_position_normalquat_color_texcoord0_texcoord0w_texcoord1_texcoord2__view;
			CSecureWString swsCur;
			for ( size_t I = 0; I <= swsOutputs.size(); ++I ) {
				if ( I == swsOutputs.size() || swsOutputs[I] == L'|' ) {
					vOutputs.push_back( swsCur );
					swsCur.clear();
				}
				else { swsCur.push_back( swsOutputs[I] ); }
			}
		}
		uint64_t ui64CodeStart = 0, ui64CodeEnd = 0;
		size_t sFirstAlias = 0;
		auto fAddAlias = [&]( const std::wstring &_wsName, uint32_t _ui32First, uint32_t _ui32Last ) {
			if ( _wsName.empty() || _ui32First == MX_DV_NO_REGISTER || _ui32Last < _ui32First ) { return; }
			for ( size_t J = sFirstAlias; J < iImage.dddData.vAliases.size(); ++J ) {
				const MX_DIS_REGISTER_ALIAS & draThis = iImage.dddData.vAliases[J];
				if ( _ui32First <= draThis.ui32Last && draThis.ui32First <= _ui32Last ) { return; }
				if ( draThis.wsName == _wsName ) { return; }
			}
			MX_DIS_REGISTER_ALIAS draAlias;
			draAlias.wsName = _wsName;
			draAlias.ui32First = _ui32First;
			draAlias.ui32Last = _ui32Last;
			draAlias.ui64CodeStart = ui64CodeStart;
			draAlias.ui64CodeEnd = ui64CodeEnd;
			iImage.dddData.vAliases.push_back( draAlias );
		};
		bool bFirstEntry = true;
		auto fHasSymbol = [&]( uint64_t _ui64Address ) {
			for ( const auto & sSym : iImage.vSymbols ) {
				if ( sSym.ui64Address == _ui64Address ) { return true; }
			}
			return false;
		};
		uint32_t ui32Vertex = 0, ui32Geometry = 0;
		for ( uint32_t I = 0; I < ui32Dvles; ++I ) {
			const uint64_t ui64Dvle = uint64_t( _sDvlb ) + FileWord( _sDvlb + 8 + size_t( I ) * 4 );
			if ( !InFile( ui64Dvle, 0x40 ) || !Magic( size_t( ui64Dvle ), MX_M_DVLE ) ) { continue; }
			const size_t sDvle = size_t( ui64Dvle );
			const bool bGeometry = (m_vFile[sDvle+6] & 1) != 0;
			const uint32_t ui32Main = FileWord( sDvle + 0x08 );
			const uint32_t ui32EndMain = FileWord( sDvle + 0x0C );
			sFirstAlias = iImage.dddData.vAliases.size();
			if ( bFirstEntry || ui32EndMain <= ui32Main || ui32Main >= ui32Words ) { ui64CodeStart = ui64CodeEnd = 0; }
			else {
				ui64CodeStart = uint64_t( ui32Main ) * 4;
				ui64CodeEnd = uint64_t( std::min( ui32EndMain, ui32Words ) ) * 4;
			}
			bFirstEntry = false;
			const uint64_t ui64Sym = ui64Dvle + FileWord( sDvle + 0x38 );
			const uint64_t ui64SymEnd = std::min<uint64_t>( ui64Sym + FileWord( sDvle + 0x3C ), m_vFile.size() );
			auto fName = [&]( uint32_t _ui32Offset ) {
				if ( ui64Sym + _ui32Offset >= ui64SymEnd ) { return CSecureWString(); }
				return FileName( size_t( ui64Sym + _ui32Offset ), size_t( ui64SymEnd ) );
			};

			const uint64_t ui64Labels = ui64Dvle + FileWord( sDvle + 0x20 );
			const uint32_t ui32Labels = std::min<uint32_t>( FileWord( sDvle + 0x24 ), 4096 );
			std::vector<MX_SYMBOL> vLabels;
			for ( uint32_t J = 0; J < ui32Labels; ++J ) {
				const uint64_t ui64Entry = ui64Labels + uint64_t( J ) * 0x10;
				if ( !InFile( ui64Entry, 0x10 ) ) { break; }
				const uint32_t ui32Loc = FileWord( size_t( ui64Entry ) + 4 );
				if ( ui32Loc >= ui32Words ) { continue; }
				CSecureWString swsName = fName( FileWord( size_t( ui64Entry ) + 0x0C ) );
				if ( swsName.empty() ) { continue; }
				vLabels.push_back( Symbol( swsName, uint64_t( ui32Loc ) * 4, MX_SK_FUNCTION, false ) );
			}
			if ( ui32Main < ui32Words && !fHasSymbol( uint64_t( ui32Main ) * 4 ) ) {
				CSecureWString swsEntry;
				for ( const auto & sLabel : vLabels ) {
					if ( sLabel.ui64Address == uint64_t( ui32Main ) * 4 ) {
						swsEntry = sLabel.swsName;
						break;
					}
				}
				if ( swsEntry.empty() ) {
					swsEntry = bGeometry ? _DEC_WS_735C4E38_gmain : _DEC_WS_BF28CD64_main;
					const uint32_t ui32Number = bGeometry ? ui32Geometry : ui32Vertex;
					if ( ui32Number ) {
						swsEntry.push_back( L'_' );
						const std::wstring wsNum = std::to_wstring( ui32Number );
						swsEntry.append( wsNum.begin(), wsNum.end() );
					}
				}
				iImage.vSymbols.push_back( Symbol( swsEntry, uint64_t( ui32Main ) * 4, MX_SK_ENTRY, false ) );
			}
			(bGeometry ? ui32Geometry : ui32Vertex)++;
			for ( const auto & sLabel : vLabels ) {
				if ( !fHasSymbol( sLabel.ui64Address ) ) { iImage.vSymbols.push_back( sLabel ); }
			}

			const uint64_t ui64Uniforms = ui64Dvle + FileWord( sDvle + 0x30 );
			const uint32_t ui32Uniforms = std::min<uint32_t>( FileWord( sDvle + 0x34 ), 1024 );
			for ( uint32_t J = 0; J < ui32Uniforms; ++J ) {
				const uint64_t ui64Entry = ui64Uniforms + uint64_t( J ) * 8;
				if ( !InFile( ui64Entry, 8 ) ) { break; }
				const uint32_t ui32First = UniformRegister( FileHalf( size_t( ui64Entry ) + 4 ) );
				const uint32_t ui32Last = UniformRegister( FileHalf( size_t( ui64Entry ) + 6 ) );
				if ( ui32First == MX_DV_NO_REGISTER || ui32Last == MX_DV_NO_REGISTER || ui32Last < ui32First || ui32Last - ui32First > 96 ) { continue; }
				const CSecureWString swsName = fName( FileWord( size_t( ui64Entry ) ) );
				fAddAlias( std::wstring( swsName.begin(), swsName.end() ), ui32First, ui32Last );
			}
			const uint64_t ui64Outputs = ui64Dvle + FileWord( sDvle + 0x28 );
			const uint32_t ui32Outputs = std::min<uint32_t>( FileWord( sDvle + 0x2C ), 64 );
			for ( uint32_t J = 0; J < ui32Outputs; ++J ) {
				const uint64_t ui64Entry = ui64Outputs + uint64_t( J ) * 8;
				if ( !InFile( ui64Entry, 8 ) ) { break; }
				const uint32_t ui32Type = FileHalf( size_t( ui64Entry ) );
				const uint32_t ui32Reg = FileHalf( size_t( ui64Entry ) + 2 );
				if ( ui32Reg >= 16 || ui32Type >= vOutputs.size() || vOutputs[ui32Type].empty() ) { continue; }
				std::wstring wsName;
				wsName.push_back( L'o' );
				wsName += std::wstring( vOutputs[ui32Type].begin(), vOutputs[ui32Type].end() );
				fAddAlias( wsName, CDisasmPica200::MX_R_O0 + ui32Reg, CDisasmPica200::MX_R_O0 + ui32Reg );
			}
		}
		std::sort( iImage.vSymbols.begin(), iImage.vSymbols.end(), []( const MX_SYMBOL &_sA, const MX_SYMBOL &_sB ) { return _sA.ui64Address < _sB.ui64Address; } );
		m_vImages.push_back( std::move( iImage ) );
		return MX_LR_OK;
	}

	/**
	 * Loads a homebrew executable.
	 *
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasm3dsSource::Load3dsx() {
		const uint32_t ui32Header = FileHalf( 4 );
		const uint32_t ui32RelocHeader = FileHalf( 6 );
		const uint32_t ui32Code = FileWord( 0x10 ), ui32Ro = FileWord( 0x14 ), ui32Data = FileWord( 0x18 ), ui32Bss = FileWord( 0x1C );
		if ( ui32Header < 0x20 || ui32RelocHeader < 8 || ui32Bss > ui32Data ) { return MX_LR_BAD_HEADER; }
		const uint64_t ui64CodeAl = AlignUp( ui32Code, MX_L_PAGE ), ui64RoAl = AlignUp( ui32Ro, MX_L_PAGE );
		const uint64_t ui64Total = ui64CodeAl + ui64RoAl + ui32Data;
		if ( ui64Total > MX_L_MAX_IMAGE ) { return MX_LR_BAD_HEADER; }
		const uint64_t ui64Relocs = ui32Header;
		const uint64_t ui64CodeOff = ui64Relocs + uint64_t( ui32RelocHeader ) * 3;
		const uint64_t ui64RoOff = ui64CodeOff + ui32Code;
		const uint64_t ui64DataOff = ui64RoOff + ui32Ro;
		const uint32_t ui32DataFile = ui32Data - ui32Bss;
		uint64_t ui64Table = ui64DataOff + ui32DataFile;
		if ( !InFile( ui64Relocs, uint64_t( ui32RelocHeader ) * 3 ) || !InFile( ui64CodeOff, uint64_t( ui32Code ) + ui32Ro + ui32DataFile ) ) { return MX_LR_BAD_HEADER; }

		MX_IMAGE iImage;
		iImage.swsName = _DEC_WS_2A6C004A_ARM11_code;
		iImage.ui32Architecture = MX_DA_ARM_A32;
		iImage.ui32Model = CDisasmArm::MX_AM_ARMV6K;
		iImage.ui64Base = MX_L_HOMEBREW_BASE;
		iImage.vBytes.assign( size_t( ui64Total ), 0 );
		if ( ui32Code ) { std::memcpy( iImage.vBytes.data(), m_vFile.data() + size_t( ui64CodeOff ), ui32Code ); }
		if ( ui32Ro ) { std::memcpy( iImage.vBytes.data() + size_t( ui64CodeAl ), m_vFile.data() + size_t( ui64RoOff ), ui32Ro ); }
		if ( ui32DataFile ) { std::memcpy( iImage.vBytes.data() + size_t( ui64CodeAl + ui64RoAl ), m_vFile.data() + size_t( ui64DataOff ), ui32DataFile ); }

		const uint64_t ui64SegStart[3] = { 0, ui64CodeAl, ui64CodeAl + ui64RoAl };
		const uint64_t ui64SegWords[3] = { ui32Code / 4, ui32Ro / 4, ui32DataFile / 4 };
		const uint32_t ui32Base = MX_L_HOMEBREW_BASE;
		for ( uint32_t I = 0; I < 3; ++I ) {
			const size_t sHdr = size_t( ui64Relocs ) + size_t( I ) * ui32RelocHeader;
			for ( uint32_t T = 0; T < 2; ++T ) {
				const uint32_t ui32Count = FileWord( sHdr + T * 4 );
				if ( !InFile( ui64Table, uint64_t( ui32Count ) * 4 ) ) { return MX_LR_BAD_HEADER; }
				uint64_t ui64Pos = 0;
				for ( uint32_t J = 0; J < ui32Count; ++J ) {
					const size_t sEntry = size_t( ui64Table ) + size_t( J ) * 4;
					ui64Pos += FileHalf( sEntry );
					const uint32_t ui32Patch = FileHalf( sEntry + 2 );
					for ( uint32_t K = 0; K < ui32Patch && ui64Pos < ui64SegWords[I]; ++K, ++ui64Pos ) {
						const size_t sOff = size_t( ui64SegStart[I] + ui64Pos * 4 );
						const uint32_t ui32Orig = Le32( iImage.vBytes.data() + sOff );
						const uint32_t ui32Sub = ui32Orig >> 28;
						const uint32_t ui32Addr = ui32Base + (ui32Orig & 0x0FFFFFFF);
						const uint32_t ui32At = ui32Base + uint32_t( sOff );
						if ( T == 0 ) {
							if ( ui32Sub != 0 ) { continue; }
							Put32( iImage.vBytes.data() + sOff, ui32Addr );
						}
						else {
							uint32_t ui32Value = ui32Addr - ui32At;
							if ( ui32Sub == 1 ) { ui32Value &= 0x7FFFFFFF; }
							else if ( ui32Sub != 0 ) { continue; }
							Put32( iImage.vBytes.data() + sOff, ui32Value );
						}
						iImage.vRelocated.push_back( ui32At );
					}
				}
				ui64Table += uint64_t( ui32Count ) * 4;
			}
		}
		std::sort( iImage.vRelocated.begin(), iImage.vRelocated.end() );

		iImage.vSegments.push_back( Segment( _DEC_WS_0D1E4A73_TEXT, ui32Base, ui32Code, MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE, true, ui64CodeOff, ui32Code ) );
		if ( ui32Ro ) { iImage.vSegments.push_back( Segment( _DEC_WS_9005060C_RODATA, ui32Base + ui64CodeAl, ui32Ro, MX_GF_READ | MX_GF_DATA, true, ui64RoOff, ui32Ro ) ); }
		if ( ui32DataFile ) { iImage.vSegments.push_back( Segment( _DEC_WS_9B661ED7_DATA, ui32Base + ui64CodeAl + ui64RoAl, ui32DataFile, MX_GF_READ | MX_GF_WRITE | MX_GF_DATA, true, ui64DataOff, ui32DataFile ) ); }
		if ( ui32Bss ) { iImage.vSegments.push_back( Segment( _DEC_WS_EFAB8E65_BSS, ui32Base + ui64CodeAl + ui64RoAl + ui32DataFile, ui32Bss, MX_GF_READ | MX_GF_WRITE | MX_GF_UNINITIALIZED, false, 0, 0 ) ); }
		iImage.ui64TrustFirst = ui32Base;
		iImage.ui64TrustEnd = ui32Base + ui64CodeAl + ui32Ro;
		iImage.vSymbols.push_back( Symbol( _DEC_WS_9F79558F_start, ui32Base, MX_SK_ENTRY, true ) );
		if ( ui32Header >= 0x2C ) {
			const uint32_t ui32Smdh = FileWord( 0x20 ), ui32SmdhSize = FileWord( 0x24 );
			if ( InFile( ui32Smdh, ui32SmdhSize ) ) { ReadSmdhTitle( ui32Smdh, ui32SmdhSize ); }
		}
		m_vImages.push_back( std::move( iImage ) );
		return MX_LR_OK;
	}

	/**
	 * Loads an NCCH.
	 *
	 * \param _sOffset The offset of the NCCH in the file.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasm3dsSource::LoadNcch( size_t _sOffset ) {
		if ( !InFile( _sOffset, 0x200 ) || !Magic( _sOffset + 0x100, MX_M_NCCH ) ) { return MX_LR_BAD_HEADER; }
		const uint8_t * pui8Flags = m_vFile.data() + _sOffset + 0x188;
		const uint64_t ui64Unit = uint64_t( 0x200 ) << std::min<uint32_t>( pui8Flags[6], 8 );
		const bool bNoCrypto = (pui8Flags[7] & 0x04) != 0;
		const uint32_t ui32ExHeader = FileWord( _sOffset + 0x180 );
		if ( !(pui8Flags[5] & 0x02) || ui32ExHeader < 0x400 ) { return MX_LR_NO_CODE; }
		const size_t sEx = _sOffset + 0x200;
		const uint64_t ui64ExeFs = uint64_t( _sOffset ) + uint64_t( FileWord( _sOffset + 0x1A0 ) ) * ui64Unit;
		if ( !InFile( sEx, 0x400 ) || !InFile( ui64ExeFs, 0x200 ) ) { return MX_LR_BAD_HEADER; }

		const size_t sExeFs = size_t( ui64ExeFs );
		auto fFile = [&]( uint64_t _ui64Name, uint64_t &_ui64Off, uint64_t &_ui64Size ) {
			for ( uint32_t I = 0; I < 10; ++I ) {
				const size_t sEntry = sExeFs + size_t( I ) * 16;
				const uint64_t ui64Name = uint64_t( FileWord( sEntry ) ) | (uint64_t( FileWord( sEntry + 4 ) ) << 32);
				if ( ui64Name == _ui64Name ) {
					_ui64Off = ui64ExeFs + 0x200 + FileWord( sEntry + 8 );
					_ui64Size = FileWord( sEntry + 12 );
					return InFile( _ui64Off, _ui64Size );
				}
			}
			return false;
		};
		uint64_t ui64CodeOff = 0, ui64CodeSize = 0;
		const bool bCode = fFile( MX_EN_CODE, ui64CodeOff, ui64CodeSize );
		if ( !bCode ) { return bNoCrypto ? uint32_t( MX_LR_NO_CODE ) : uint32_t( MX_LR_ENCRYPTED ); }

		const uint32_t ui32TextAddr = FileWord( sEx + 0x10 ), ui32TextPages = FileWord( sEx + 0x14 ), ui32TextSize = FileWord( sEx + 0x18 );
		const uint32_t ui32RoAddr = FileWord( sEx + 0x20 ), ui32RoPages = FileWord( sEx + 0x24 ), ui32RoSize = FileWord( sEx + 0x28 );
		const uint32_t ui32DataAddr = FileWord( sEx + 0x30 ), ui32DataSize = FileWord( sEx + 0x38 );
		const uint32_t ui32Bss = FileWord( sEx + 0x3C );
		const bool bCompressed = (m_vFile[sEx+0x0D] & 0x01) != 0;
		if ( ui32TextSize > MX_L_MAX_IMAGE || ui32RoSize > MX_L_MAX_IMAGE || ui32DataSize > MX_L_MAX_IMAGE || ui32Bss > MX_L_MAX_IMAGE ||
			uint64_t( ui32TextPages ) * MX_L_PAGE > MX_L_MAX_IMAGE || uint64_t( ui32RoPages ) * MX_L_PAGE > MX_L_MAX_IMAGE ) { return MX_LR_BAD_HEADER; }
		if ( ui32RoAddr < ui32TextAddr || ui32DataAddr < ui32RoAddr ) { return bNoCrypto ? uint32_t( MX_LR_BAD_HEADER ) : uint32_t( MX_LR_ENCRYPTED ); }
		const uint64_t ui64End = uint64_t( ui32DataAddr ) + ui32DataSize + ui32Bss;
		if ( ui64End - ui32TextAddr > MX_L_MAX_IMAGE ) { return bNoCrypto ? uint32_t( MX_LR_BAD_HEADER ) : uint32_t( MX_LR_ENCRYPTED ); }

		std::vector<uint8_t> vDecompressed;
		const uint8_t * pui8Code = m_vFile.data() + size_t( ui64CodeOff );
		size_t sCode = size_t( ui64CodeSize );
		if ( bCompressed ) {
			if ( !DecompressBlz( pui8Code, sCode, vDecompressed ) ) { return bNoCrypto ? uint32_t( MX_LR_BAD_COMPRESSION ) : uint32_t( MX_LR_ENCRYPTED ); }
			pui8Code = vDecompressed.data();
			sCode = vDecompressed.size();
		}
		const uint64_t ui64RoIn = uint64_t( ui32TextPages ) * MX_L_PAGE;
		const uint64_t ui64DataIn = ui64RoIn + uint64_t( ui32RoPages ) * MX_L_PAGE;

		MX_IMAGE iImage;
		iImage.swsName = _DEC_WS_2A6C004A_ARM11_code;
		iImage.ui32Architecture = MX_DA_ARM_A32;
		iImage.ui32Model = CDisasmArm::MX_AM_ARMV6K;
		iImage.ui64Base = ui32TextAddr;
		iImage.vBytes.assign( size_t( ui64End - ui32TextAddr ), 0 );
		auto fPlace = [&]( uint64_t _ui64In, uint32_t _ui32Addr, uint32_t _ui32Size ) {
			if ( _ui64In >= sCode ) { return uint64_t( 0 ); }
			const uint64_t ui64Copy = std::min<uint64_t>( _ui32Size, sCode - _ui64In );
			const uint64_t ui64At = uint64_t( _ui32Addr ) - ui32TextAddr;
			if ( ui64At >= iImage.vBytes.size() ) { return uint64_t( 0 ); }
			const uint64_t ui64Fit = std::min<uint64_t>( ui64Copy, iImage.vBytes.size() - ui64At );
			std::memcpy( iImage.vBytes.data() + size_t( ui64At ), pui8Code + size_t( _ui64In ), size_t( ui64Fit ) );
			return ui64Fit;
		};
		const uint64_t ui64Text = fPlace( 0, ui32TextAddr, ui32TextSize );
		const uint64_t ui64Ro = fPlace( ui64RoIn, ui32RoAddr, ui32RoSize );
		const uint64_t ui64Data = fPlace( ui64DataIn, ui32DataAddr, ui32DataSize );
		const bool bFile = !bCompressed;
		iImage.vSegments.push_back( Segment( _DEC_WS_0D1E4A73_TEXT, ui32TextAddr, ui32TextSize, MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE, bFile, ui64CodeOff, ui64Text ) );
		if ( ui32RoSize ) { iImage.vSegments.push_back( Segment( _DEC_WS_9005060C_RODATA, ui32RoAddr, ui32RoSize, MX_GF_READ | MX_GF_DATA, bFile, ui64CodeOff + ui64RoIn, ui64Ro ) ); }
		if ( ui32DataSize ) { iImage.vSegments.push_back( Segment( _DEC_WS_9B661ED7_DATA, ui32DataAddr, ui32DataSize, MX_GF_READ | MX_GF_WRITE | MX_GF_DATA, bFile, ui64CodeOff + ui64DataIn, ui64Data ) ); }
		if ( ui32Bss ) { iImage.vSegments.push_back( Segment( _DEC_WS_EFAB8E65_BSS, uint64_t( ui32DataAddr ) + ui32DataSize, ui32Bss, MX_GF_READ | MX_GF_WRITE | MX_GF_UNINITIALIZED, false, 0, 0 ) ); }
		iImage.ui64TrustFirst = ui32TextAddr;
		iImage.ui64TrustEnd = uint64_t( ui32RoAddr ) + ui32RoSize;
		iImage.vSymbols.push_back( Symbol( _DEC_WS_9F79558F_start, ui32TextAddr, MX_SK_ENTRY, true ) );

		uint64_t ui64IconOff = 0, ui64IconSize = 0;
		if ( fFile( MX_EN_ICON, ui64IconOff, ui64IconSize ) ) { ReadSmdhTitle( size_t( ui64IconOff ), size_t( ui64IconSize ) ); }
		if ( m_swsTitle.empty() ) { m_swsTitle = FileName( sEx, sEx + 8 ); }
		m_vImages.push_back( std::move( iImage ) );
		return MX_LR_OK;
	}

	/**
	 * Loads a firmware image.
	 *
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasm3dsSource::LoadFirm() {
		const uint32_t ui32Arm11Entry = FileWord( 0x08 ), ui32Arm9Entry = FileWord( 0x0C );
		for ( uint32_t I = 0; I < 4; ++I ) {
			const size_t sHdr = 0x40 + size_t( I ) * 0x30;
			const uint32_t ui32Off = FileWord( sHdr ), ui32Addr = FileWord( sHdr + 4 ), ui32Size = FileWord( sHdr + 8 );
			if ( !ui32Size ) { continue; }
			if ( ui32Size > MX_L_MAX_IMAGE || !InFile( ui32Off, ui32Size ) || uint64_t( ui32Addr ) + ui32Size > 0x100000000ULL ) { return MX_LR_BAD_HEADER; }
			const bool bHas9 = ui32Arm9Entry >= ui32Addr && ui32Arm9Entry - ui32Addr < ui32Size;
			const bool bHas11 = ui32Arm11Entry >= ui32Addr && ui32Arm11Entry - ui32Addr < ui32Size;
			bool bArm9 = bHas9;
			if ( !bHas9 && !bHas11 ) {
				bArm9 = (ui32Addr >= 0x08000000 && ui32Addr < 0x08100000) || ui32Addr < 0x00100000 || (ui32Addr >= 0x01FF8000 && ui32Addr < 0x02000000) ||
					(ui32Addr >= 0xFFF00000);
			}
			MX_IMAGE iImage;
			iImage.swsName = bArm9 ? _DEC_WS_928510E4_FIRM_section__ARM9_ : _DEC_WS_BB4D1D71_FIRM_section__ARM11_;
			const std::wstring wsNum = std::to_wstring( I );
			iImage.swsName.push_back( L' ' );
			iImage.swsName.append( wsNum.begin(), wsNum.end() );
			iImage.ui32Architecture = MX_DA_ARM_A32;
			iImage.ui32Model = bArm9 ? CDisasmArm::MX_AM_ARMV5TE : CDisasmArm::MX_AM_ARMV6K;
			iImage.ui64Base = ui32Addr;
			iImage.vBytes.assign( m_vFile.begin() + ui32Off, m_vFile.begin() + ui32Off + ui32Size );
			iImage.vSegments.push_back( Segment( _DEC_WS_123684F5_SECTION, ui32Addr, ui32Size, MX_GF_READ | MX_GF_WRITE | MX_GF_EXECUTE | MX_GF_CODE, true, ui32Off, ui32Size ) );
			iImage.ui64TrustFirst = iImage.ui64TrustEnd = ui32Addr;
			if ( bHas9 ) { iImage.vSymbols.push_back( Symbol( _DEC_WS_653469CF_arm9_entry, ui32Arm9Entry, MX_SK_ENTRY, true ) ); }
			if ( bHas11 ) { iImage.vSymbols.push_back( Symbol( _DEC_WS_F2E5E608_arm11_entry, ui32Arm11Entry, MX_SK_ENTRY, true ) ); }
			m_vImages.push_back( std::move( iImage ) );
		}
		return m_vImages.empty() ? uint32_t( MX_LR_NO_CODE ) : uint32_t( MX_LR_OK );
	}

	/**
	 * Reads the title of a program from SMDH icon data.
	 *
	 * \param _sOffset The offset of the SMDH data.
	 * \param _sSize The size of the SMDH data.
	 **/
	void CDisasm3dsSource::ReadSmdhTitle( size_t _sOffset, size_t _sSize ) {
		if ( _sSize < 0x2008 || !InFile( _sOffset, 0x2008 ) || FileWord( _sOffset ) != MX_M_SMDH ) { return; }
		for ( size_t sLang : { size_t( 1 ), size_t( 0 ) } ) {
			const size_t sTitle = _sOffset + 0x08 + sLang * 0x200;
			CSecureWString swsTitle;
			for ( size_t I = 0; I < 0x40; ++I ) {
				const uint16_t ui16Char = FileHalf( sTitle + I * 2 );
				if ( !ui16Char ) { break; }
				swsTitle.push_back( (ui16Char < 0x20) ? L' ' : wchar_t( ui16Char ) );
			}
			if ( !swsTitle.empty() ) {
				m_swsTitle = swsTitle;
				return;
			}
		}
	}

	/**
	 * Reads a little-endian 32-bit value from the file.
	 *
	 * \param _sOffset The offset.
	 * \return Returns the value (0 past the end).
	 **/
	uint32_t CDisasm3dsSource::FileWord( size_t _sOffset ) const {
		if ( _sOffset > m_vFile.size() || m_vFile.size() - _sOffset < 4 ) { return 0; }
		return Le32( m_vFile.data() + _sOffset );
	}

	/**
	 * Reads a little-endian 16-bit value from the file.
	 *
	 * \param _sOffset The offset.
	 * \return Returns the value (0 past the end).
	 **/
	uint16_t CDisasm3dsSource::FileHalf( size_t _sOffset ) const {
		if ( _sOffset > m_vFile.size() || m_vFile.size() - _sOffset < 2 ) { return 0; }
		return uint16_t( m_vFile[_sOffset] | (m_vFile[_sOffset+1] << 8) );
	}

	/**
	 * Reads a zero-terminated ASCII name from the file.
	 *
	 * \param _sOffset The offset of the name.
	 * \param _sEnd One past the last byte the name may use.
	 * \return Returns the name.
	 **/
	CSecureWString CDisasm3dsSource::FileName( size_t _sOffset, size_t _sEnd ) const {
		CSecureWString swsRet;
		_sEnd = std::min( _sEnd, m_vFile.size() );
		for ( size_t I = _sOffset; I < _sEnd && swsRet.size() < 256; ++I ) {
			const uint8_t ui8Char = m_vFile[I];
			if ( !ui8Char ) { break; }
			swsRet.push_back( (ui8Char < 0x20 || ui8Char >= 0x7F) ? L'_' : wchar_t( ui8Char ) );
		}
		return swsRet;
	}

}	// namespace mx
