#include "MXDisasmPsxSource.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>


namespace mx {

	CDisasmPsxSource::CDisasmPsxSource() {
	}
	CDisasmPsxSource::~CDisasmPsxSource() {
	}

	// == Functions.
	/**
	 * Loads a PS-X EXE.
	 *
	 * \param _vFile The file (taken).
	 * \param _swsName The file name.
	 * \return Returns an MX_LOAD_RESULTS value.
	 **/
	uint32_t CDisasmPsxSource::Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName ) {
		m_vFile.clear();
		try {
			if ( !IsPsx( _vFile.data(), _vFile.size() ) ) { return MX_LR_NOT_PSX; }
			m_vFile = std::move( _vFile );
			m_ui32Entry = FileWord( 0x10 );
			m_ui32Gp = FileWord( 0x14 );
			m_ui32Text = FileWord( 0x18 );
			m_ui32TextSize = FileWord( 0x1C );
			m_ui32Bss = FileWord( 0x28 );
			m_ui32BssSize = FileWord( 0x2C );
			if ( !m_ui32TextSize || m_ui32TextSize > MX_PL_MAX_TEXT || (m_ui32Text & 3) || uint64_t( m_ui32Text ) + m_ui32TextSize > 0x100000000ULL ) {
				m_vFile.clear();
				return MX_LR_BAD_HEADER;
			}
			if ( m_ui32BssSize > MX_PL_MAX_TEXT || uint64_t( m_ui32Bss ) + m_ui32BssSize > 0x100000000ULL ) { m_ui32BssSize = 0; }
			m_ui32TextInFile = uint32_t( std::min<uint64_t>( m_ui32TextSize, m_vFile.size() - MX_PL_HEADER ) );
			m_swsName = _swsName;
			return (m_ui32TextInFile < m_ui32TextSize) ? MX_LR_TRUNCATED : MX_LR_OK;
		}
		catch ( ... ) {
			m_vFile.clear();
			return MX_LR_OUT_OF_MEMORY;
		}
	}

	/**
	 * Determines whether bytes start a PS-X EXE.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if the bytes start with the PS-X EXE signature.
	 **/
	bool CDisasmPsxSource::IsPsx( const uint8_t * _pui8Bytes, size_t _sSize ) {
		if ( !_pui8Bytes || _sSize <= MX_PL_HEADER ) { return false; }
		const char cSig[] = { 'P', 'S', '-', 'X', ' ', 'E', 'X', 'E' };
		return std::memcmp( _pui8Bytes, cSig, sizeof( cSig ) ) == 0;
	}

	/**
	 * Describes a space.
	 *
	 * \param _sSpace The space.
	 * \param _sSpaceInfo Receives the description.
	 * \return Returns true if the space exists.
	 **/
	bool CDisasmPsxSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace != 0 || m_vFile.empty() ) { return false; }
		try {
			_sSpaceInfo.swsName = _DEC_WS_9BB908F9_Text;
		}
		catch ( ... ) {}
		_sSpaceInfo.ui64First = m_ui32Text;
		_sSpaceInfo.ui64Size = m_ui32TextInFile;
		_sSpaceInfo.ui32Architecture = MX_DA_MIPS_I;
		_sSpaceInfo.ui32Flags = MX_SF_CODE;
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
	size_t CDisasmPsxSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( _sSpace != 0 || !_pui8Dst || _ui64Address < m_ui32Text || _ui64Address - m_ui32Text >= m_ui32TextInFile ) { return 0; }
		const uint64_t ui64Off = _ui64Address - m_ui32Text;
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_ui32TextInFile - ui64Off ) );
		std::memcpy( _pui8Dst, m_vFile.data() + MX_PL_HEADER + size_t( ui64Off ), sCount );
		return sCount;
	}

	/**
	 * Gets the offset in the file of an address.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the byte comes from the file.
	 **/
	bool CDisasmPsxSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		if ( _sSpace != 0 || _ui64Address < m_ui32Text || _ui64Address - m_ui32Text >= m_ui32TextInFile ) { return false; }
		_ui64Offset = MX_PL_HEADER + (_ui64Address - m_ui32Text);
		return true;
	}

	/**
	 * Changes bytes of the file.
	 *
	 * \param _ui64Offset The offset.
	 * \param _pui8Src The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes changed.
	 **/
	size_t CDisasmPsxSource::PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || _ui64Offset >= m_vFile.size() ) { return 0; }
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vFile.size() - _ui64Offset ) );
		std::memcpy( m_vFile.data() + size_t( _ui64Offset ), _pui8Src, sCount );
		return sCount;
	}

	/**
	 * Gets the address of a byte of the file.
	 *
	 * \param _sSpace The space.
	 * \param _ui64Offset The offset in the file.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the byte is loaded.
	 **/
	bool CDisasmPsxSource::AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const {
		if ( _sSpace != 0 || _ui64Offset < MX_PL_HEADER || _ui64Offset - MX_PL_HEADER >= m_ui32TextInFile ) { return false; }
		_ui64Address = m_ui32Text + (_ui64Offset - MX_PL_HEADER);
		return true;
	}

	/**
	 * Gets the symbols.
	 *
	 * \param _sSpace The space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasmPsxSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		if ( _sSpace != 0 || m_vFile.empty() ) { return; }
		try {
			const uint64_t ui64End = uint64_t( m_ui32Text ) + m_ui32TextInFile;
			if ( m_ui32Entry >= m_ui32Text && m_ui32Entry < ui64End ) {
				MX_SYMBOL sSym;
				sSym.swsName = _DEC_WS_9F79558F_start;
				sSym.ui64Address = m_ui32Entry;
				sSym.ui8Kind = MX_SK_ENTRY;
				_vSymbols.push_back( sSym );
			}
			if ( m_ui32Gp >= m_ui32Text && m_ui32Gp < ui64End ) {
				MX_SYMBOL sSym;
				sSym.swsName = _DEC_WS_E2183CC3__gp;
				sSym.ui64Address = m_ui32Gp;
				sSym.ui8Kind = MX_SK_DATA;
				_vSymbols.push_back( sSym );
			}
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the segments.
	 *
	 * \param _sSpace The space.
	 * \param _vSegments Receives the segments.
	 **/
	void CDisasmPsxSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		if ( _sSpace != 0 || m_vFile.empty() ) { return; }
		try {
			MX_SEGMENT sSeg;
			sSeg.swsName = _DEC_WS_0D1E4A73_TEXT;
			sSeg.ui64First = m_ui32Text;
			sSeg.ui64Size = m_ui32TextInFile;
			sSeg.ui64FileOffset = MX_PL_HEADER;
			sSeg.ui64FileSize = m_ui32TextInFile;
			sSeg.ui32Flags = MX_GF_READ | MX_GF_WRITE | MX_GF_EXECUTE | MX_GF_CODE;
			sSeg.bFile = true;
			_vSegments.push_back( sSeg );
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Reads a little-endian 32-bit value from the file.
	 *
	 * \param _sOffset The offset.
	 * \return Returns the value.
	 **/
	uint32_t CDisasmPsxSource::FileWord( size_t _sOffset ) const {
		if ( _sOffset + 4 > m_vFile.size() ) { return 0; }
		return uint32_t( m_vFile[_sOffset] ) | (uint32_t( m_vFile[_sOffset+1] ) << 8) | (uint32_t( m_vFile[_sOffset+2] ) << 16) | (uint32_t( m_vFile[_sOffset+3] ) << 24);
	}

}	// namespace mx
