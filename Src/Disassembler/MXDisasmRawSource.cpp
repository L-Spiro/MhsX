#include "MXDisasmRawSource.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>


namespace mx {

	// == Functions.
	/**
	 * Loads the bytes.
	 *
	 * \param _vFile The whole file (moved into the source).
	 * \param _swsName The display name.
	 * \param _oOptions Where and how to load the bytes.
	 * \return Returns an MX_LOAD_RESULTS code.
	 **/
	uint32_t CDisasmRawSource::Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName, const MX_OPTIONS &_oOptions ) {
		m_vBytes.clear();
		m_oOptions = _oOptions;
		m_ui64FileSize = _vFile.size();
		try {
			switch ( _oOptions.ui32Architecture ) {
				case MX_DA_6502 : {}
				case MX_DA_2A03 : {}
				case MX_DA_X86_16 : {}
				case MX_DA_X86_32 : {}
				case MX_DA_X86_64 : {}
				case MX_DA_MIPS_I : {}
				case MX_DA_R5900 : {}
				case MX_DA_PS2_VU : {}
				case MX_DA_ARM_A32 : {}
				case MX_DA_PICA200 : { break; }
				default : { return MX_LR_BAD_ARCHITECTURE; }
			}
			if ( _oOptions.ui64Offset >= _vFile.size() ) { return MX_LR_EMPTY; }
			const uint64_t ui64Left = _vFile.size() - _oOptions.ui64Offset;
			const uint64_t ui64Length = _oOptions.ui64Length ? std::min( _oOptions.ui64Length, ui64Left ) : ui64Left;
			if ( !ui64Length ) { return MX_LR_EMPTY; }
			const uint64_t ui64Space = AddressSpace( _oOptions.ui32Architecture );
			if ( ui64Space ) {
				if ( _oOptions.ui64Base >= ui64Space || ui64Length > ui64Space - _oOptions.ui64Base ) { return MX_LR_DOES_NOT_FIT; }
			}
			else if ( _oOptions.ui64Base + (ui64Length - 1) < _oOptions.ui64Base ) { return MX_LR_DOES_NOT_FIT; }
			const uint64_t ui64Entry = _oOptions.bEntry ? _oOptions.ui64Entry : _oOptions.ui64Base;
			if ( ui64Entry < _oOptions.ui64Base || ui64Entry - _oOptions.ui64Base >= ui64Length ) { return MX_LR_BAD_ENTRY; }
			m_vBytes = std::move( _vFile );
			m_oOptions.ui64Length = ui64Length;
			m_oOptions.ui64Entry = ui64Entry;
			m_bStart = true;
			if ( !_oOptions.bEntry && (_oOptions.ui32Architecture == MX_DA_6502 || _oOptions.ui32Architecture == MX_DA_2A03) &&
				_oOptions.ui64Base <= 0xFFFA && _oOptions.ui64Base + ui64Length > 0xFFFF ) { m_bStart = false; }
			m_oOptions.bEntry = m_bStart;
			m_swsName = _swsName;
			return MX_LR_OK;
		}
		catch ( ... ) {
			m_vBytes.clear();
			return MX_LR_OUT_OF_MEMORY;
		}
	}

	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmRawSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace != 0 || m_vBytes.empty() ) { return false; }
		_sSpaceInfo.swsName = m_swsName;
		_sSpaceInfo.ui64First = m_oOptions.ui64Base;
		_sSpaceInfo.ui64Size = m_oOptions.ui64Length;
		_sSpaceInfo.ui32Architecture = m_oOptions.ui32Architecture;
		_sSpaceInfo.ui32Model = m_oOptions.ui32Model;
		_sSpaceInfo.ui32Flags = MX_SF_CODE;
		_sSpaceInfo.ui32Region = 1;
		_sSpaceInfo.ui64TrustFirst = _sSpaceInfo.ui64First;
		_sSpaceInfo.ui64TrustEnd = _sSpaceInfo.ui64First + _sSpaceInfo.ui64Size;
		if ( m_oOptions.ui32Architecture == MX_DA_6502 || m_oOptions.ui32Architecture == MX_DA_2A03 ) {
			if ( _sSpaceInfo.Contains( 0xFFFA ) && _sSpaceInfo.Contains( 0xFFFF ) ) { _sSpaceInfo.ui32Flags |= MX_SF_CPU_BUS; }
		}
		return true;
	}

	/**
	 * Reads bytes from the address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmRawSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( _sSpace != 0 || !_pui8Dst || _ui64Address < m_oOptions.ui64Base ) { return 0; }
		const uint64_t ui64Off = _ui64Address - m_oOptions.ui64Base;
		if ( ui64Off >= m_oOptions.ui64Length || m_oOptions.ui64Offset + m_oOptions.ui64Length > m_vBytes.size() ) { return 0; }
		const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_oOptions.ui64Length - ui64Off ) );
		std::memcpy( _pui8Dst, m_vBytes.data() + size_t( m_oOptions.ui64Offset + ui64Off ), sCount );
		return sCount;
	}

	/**
	 * Gets the offset in the file of an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the address came from the file.
	 **/
	bool CDisasmRawSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		if ( _sSpace != 0 || _ui64Address < m_oOptions.ui64Base || _ui64Address - m_oOptions.ui64Base >= m_oOptions.ui64Length ) { return false; }
		_ui64Offset = m_oOptions.ui64Offset + (_ui64Address - m_oOptions.ui64Base);
		return true;
	}

	/**
	 * Gets the symbols of an address space (the entry point).
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasmRawSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		if ( _sSpace != 0 || m_vBytes.empty() || !m_bStart ) { return; }
		try {
			MX_SYMBOL sSym;
			sSym.swsName = _DEC_WS_9F79558F_start;
			sSym.ui64Address = m_oOptions.ui64Entry;
			sSym.ui8Kind = MX_SK_ENTRY;
			sSym.ui32Mode = m_oOptions.ui32Mode;
			_vSymbols.push_back( sSym );
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the largest address of an instruction set plus one.
	 *
	 * \param _ui32Architecture The instruction set.
	 * \return Returns the size of the address space (0 for 2^64).
	 **/
	uint64_t CDisasmRawSource::AddressSpace( uint32_t _ui32Architecture ) {
		switch ( _ui32Architecture ) {
			case MX_DA_6502 : {}
			case MX_DA_2A03 : { return 0x10000ULL; }
			case MX_DA_X86_16 : { return 0x100000ULL; }
			case MX_DA_X86_32 : {}
			case MX_DA_MIPS_I : {}
			case MX_DA_R5900 : {}
			case MX_DA_ARM_A32 : { return 0x100000000ULL; }
			case MX_DA_PS2_VU : {}
			case MX_DA_PICA200 : { return 0x4000ULL; }
			default : { return 0; }
		}
	}

}	// namespace mx
