#include "MXDisasmNesSource.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>


namespace mx {

	// == Functions.
	/**
	 * Loads a ROM from memory.
	 *
	 * \param _vFile The bytes of the file.
	 * \param _swsName The display name (the file name).
	 * \return Returns an MX_LOAD_RESULTS value.  MX_LR_OK and MX_LR_TRUNCATED leave a usable source.
	 **/
	uint32_t CDisasmNesSource::Load( const std::vector<uint8_t> &_vFile, const CSecureWString &_swsName ) {
		if ( _vFile.size() < 16 ) { return MX_LR_TOO_SMALL; }
		MX_HEADER hHeader;
		const uint32_t ui32Parse = ParseHeader( _vFile.data(), hHeader );
		if ( ui32Parse != MX_LR_OK ) { return ui32Parse; }
		try {
			m_vFile = _vFile;
			m_swsName = _swsName;
			m_swsCpu = _DEC_WS_5C9AA373_CPU_Bus;
			m_swsPrg = _DEC_WS_57C0F8B6_PRG_ROM;
			m_swsChr = _DEC_WS_0BBB47EA_CHR_ROM;
		}
		catch ( ... ) { return MX_LR_TOO_SMALL; }
		m_hHeader = hHeader;
		m_ui64PrgOffset = 16 + (hHeader.bTrainer ? 512 : 0);
		switch ( hHeader.ui32Mapper ) {
			case 7 : {}
			case 11 : {}
			case 34 : {}
			case 38 : {}
			case 66 : {}
			case 140 : {}
			case 241 : { m_ui32BankSize = 0x8000; break; }
			default : { m_ui32BankSize = 0x4000; }
		}
		if ( m_hHeader.ui64PrgSize < m_ui32BankSize ) { m_ui32BankSize = 0x4000; }
		m_ui32Bank = 0;
		const uint64_t ui64Needed = m_ui64PrgOffset + hHeader.ui64PrgSize + hHeader.ui64ChrSize;
		return m_vFile.size() < ui64Needed ? MX_LR_TRUNCATED : MX_LR_OK;
	}

	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmNesSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		switch ( _sSpace ) {
			case MX_S_CPU : {
				_sSpaceInfo.swsName = m_swsCpu;
				_sSpaceInfo.ui64First = 0;
				_sSpaceInfo.ui64Size = 0x10000;
				_sSpaceInfo.ui32Architecture = MX_DA_2A03;
				_sSpaceInfo.ui32Flags = MX_SF_CODE | MX_SF_CPU_BUS | (PrgBanks() > 1 ? uint32_t( MX_SF_BANKED ) : uint32_t( 0 ));
				_sSpaceInfo.ui32Region = MX_S_CPU;
				_sSpaceInfo.ui64TrustFirst = 0x8000;
				_sSpaceInfo.ui64TrustEnd = 0x10000;
				return true;
			}
			case MX_S_PRG : {
				_sSpaceInfo.swsName = m_swsPrg;
				_sSpaceInfo.ui64Size = m_hHeader.ui64PrgSize;
				_sSpaceInfo.ui32Region = MX_S_PRG;
				return true;
			}
			case MX_S_CHR : {
				if ( !m_hHeader.ui64ChrSize ) { return false; }
				_sSpaceInfo.swsName = m_swsChr;
				_sSpaceInfo.ui64Size = m_hHeader.ui64ChrSize;
				_sSpaceInfo.ui32Flags = MX_SF_GRAPHICS;
				_sSpaceInfo.ui32Region = MX_S_CHR;
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Reads bytes from an address space (as seen with the selected bank).
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmNesSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst ) { return 0; }
		size_t sDone = 0;
		for ( ; sDone < _sSize; ++sDone ) {
			uint64_t ui64Offset = 0;
			if ( !FileOffset( _sSpace, _ui64Address + sDone, ui64Offset ) || !FileByte( ui64Offset, _pui8Dst[sDone] ) ) { break; }
		}
		return sDone;
	}

	/**
	 * Gets the number of banks that can be selected in a space.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns the number of PRG banks for the CPU bus, otherwise 1.
	 **/
	uint32_t CDisasmNesSource::Banks( size_t _sSpace ) const {
		return _sSpace == MX_S_CPU ? PrgBanks() : 1;
	}

	/**
	 * Selects a bank of a space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui32Bank The bank.
	 * \return Returns true if the bank was selected.
	 **/
	bool CDisasmNesSource::SetBank( size_t _sSpace, uint32_t _ui32Bank ) {
		if ( _sSpace != MX_S_CPU ) { return _ui32Bank == 0; }
		if ( _ui32Bank >= PrgBanks() ) { return false; }
		m_ui32Bank = _ui32Bank;
		return true;
	}

	/**
	 * Gets the bank whose bytes are seen at an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \return Returns the bank, or MX_SV_NO_BANK if the address is not banked.
	 **/
	uint32_t CDisasmNesSource::BankAt( size_t _sSpace, uint64_t _ui64Address ) const {
		if ( _sSpace != MX_S_CPU ) { return MX_SV_NO_BANK; }
		return CpuBankAt( _ui64Address, m_ui32Bank );
	}

	/**
	 * Gets the bank whose bytes are seen at an address of the CPU bus when a bank is selected.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Bank The selected bank.
	 * \return Returns the bank, or MX_SV_NO_BANK if the address is not in PRG-ROM.
	 **/
	uint32_t CDisasmNesSource::CpuBankAt( uint64_t _ui64Address, uint32_t _ui32Bank ) const {
		if ( _ui64Address < 0x8000 || _ui64Address > 0xFFFF || !m_hHeader.ui64PrgSize ) { return MX_SV_NO_BANK; }
		const uint32_t ui32Banks = uint32_t( std::max<uint64_t>( m_hHeader.ui64PrgSize / m_ui32BankSize, 1 ) );
		if ( m_ui32BankSize == 0x8000 ) { return std::min( _ui32Bank, ui32Banks - 1 ); }
		if ( _ui64Address >= 0xC000 ) { return ui32Banks - 1; }
		return PrgBanks() > 1 ? std::min( _ui32Bank, ui32Banks - 1 ) : 0;
	}

	/**
	 * Determines whether the program can switch the bank seen at an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \return Returns true for the switchable PRG window of the CPU bus.
	 **/
	bool CDisasmNesSource::Switchable( size_t _sSpace, uint64_t _ui64Address ) const {
		if ( _sSpace != MX_S_CPU || PrgBanks() < 2 || _ui64Address < 0x8000 || _ui64Address > 0xFFFF ) { return false; }
		return m_ui32BankSize == 0x8000 || _ui64Address < 0xC000;
	}

	/**
	 * Gets the segments of a space: the memory map of the CPU bus, or the banks of the PRG-ROM and the CHR-ROM.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSegments Receives the segments, sorted by address.
	 **/
	void CDisasmNesSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		try {
			auto fHex = []( CSecureWString &_swsDst, uint32_t _ui32Value ) {
				uint32_t ui32Digits = 2;
				while ( ui32Digits < 8 && (_ui32Value >> (ui32Digits * 4)) ) { ui32Digits += 2; }
				for ( uint32_t I = ui32Digits; I--; ) {
					const uint32_t ui32Digit = (_ui32Value >> (I * 4)) & 0xF;
					_swsDst.push_back( ui32Digit < 10 ? wchar_t( L'0' + ui32Digit ) : wchar_t( L'A' + (ui32Digit - 10) ) );
				}
			};
			auto fAdd = [&]( const CSecureWString &_swsName, uint64_t _ui64First, uint64_t _ui64Size, uint32_t _ui32Flags, uint32_t _ui32Bank ) {
				MX_SEGMENT sSeg;
				sSeg.swsName = _swsName;
				sSeg.ui64First = _ui64First;
				sSeg.ui64Size = _ui64Size;
				sSeg.ui32Flags = _ui32Flags;
				sSeg.ui32Bank = _ui32Bank;
				uint64_t ui64Offset = 0;
				if ( FileOffset( _sSpace, _ui64First, ui64Offset ) ) {
					sSeg.ui64FileOffset = ui64Offset;
					sSeg.ui64FileSize = std::min<uint64_t>( _ui64Size, m_vFile.size() - std::min<uint64_t>( ui64Offset, m_vFile.size() ) );
					sSeg.bFile = true;
				}
				_vSegments.push_back( sSeg );
			};
			switch ( _sSpace ) {
				case MX_S_CPU : {
					fAdd( _DEC_WS_717660A5_RAM, 0x0000, 0x0800, MX_GF_READ | MX_GF_WRITE | MX_GF_DATA, MX_SV_NO_BANK );
					fAdd( _DEC_WS_FCB62071_RAM_mirrors, 0x0800, 0x1800, MX_GF_READ | MX_GF_WRITE | MX_GF_MIRROR, MX_SV_NO_BANK );
					fAdd( _DEC_WS_9BB3AFD1_PPU_registers, 0x2000, 0x0008, MX_GF_READ | MX_GF_WRITE | MX_GF_HARDWARE, MX_SV_NO_BANK );
					fAdd( _DEC_WS_8E2D8B10_PPU_register_mirrors, 0x2008, 0x1FF8, MX_GF_READ | MX_GF_WRITE | MX_GF_HARDWARE | MX_GF_MIRROR, MX_SV_NO_BANK );
					fAdd( _DEC_WS_97F39AED_APU_and_I_O_registers, 0x4000, 0x0018, MX_GF_READ | MX_GF_WRITE | MX_GF_HARDWARE, MX_SV_NO_BANK );
					fAdd( _DEC_WS_17F90C87_APU_test_registers, 0x4018, 0x0008, MX_GF_READ | MX_GF_WRITE | MX_GF_HARDWARE, MX_SV_NO_BANK );
					fAdd( _DEC_WS_7298D9D1_Expansion, 0x4020, 0x1FE0, MX_GF_READ | MX_GF_WRITE, MX_SV_NO_BANK );
					fAdd( (m_hHeader.ui64PrgRamSize || m_hHeader.bBattery) ? CSecureWString( _DEC_WS_C943D538_PRG_RAM ) : CSecureWString( _DEC_WS_810CE229_Cartridge_space ), 0x6000, 0x2000, MX_GF_READ | MX_GF_WRITE | MX_GF_DATA, MX_SV_NO_BANK );
					const uint64_t ui64Window = (m_ui32BankSize == 0x8000) ? 0x8000 : 0x4000;
					const CSecureWString swsBank = _DEC_WS_82415997_PRG_ROM_bank_;
					for ( uint64_t ui64Addr = 0x8000; ui64Addr < 0x10000; ui64Addr += ui64Window ) {
						const uint32_t ui32Bank = CpuBankAt( ui64Addr, m_ui32Bank );
						CSecureWString swsName = swsBank;
						if ( ui32Bank != MX_SV_NO_BANK ) { fHex( swsName, ui32Bank ); }
						const bool bSwitch = Switchable( _sSpace, ui64Addr );
						fAdd( swsName, ui64Addr, ui64Window, MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE | (bSwitch ? uint32_t( MX_GF_SWITCHABLE ) : uint32_t( 0 )), ui32Bank );
					}
					break;
				}
				case MX_S_PRG : {
					const uint64_t ui64Bank = m_ui32BankSize ? m_ui32BankSize : 0x4000;
					const CSecureWString swsBank = _DEC_WS_98A518DC_Bank_;
					uint32_t ui32Index = 0;
					for ( uint64_t ui64Addr = 0; ui64Addr < m_hHeader.ui64PrgSize && ui32Index < 0x10000; ui64Addr += ui64Bank, ++ui32Index ) {
						CSecureWString swsName = swsBank;
						fHex( swsName, ui32Index );
						fAdd( swsName, ui64Addr, std::min( ui64Bank, m_hHeader.ui64PrgSize - ui64Addr ), MX_GF_READ | MX_GF_CODE, MX_SV_NO_BANK );
					}
					break;
				}
				case MX_S_CHR : {
					const CSecureWString swsBank = _DEC_WS_D7CECF59_CHR_bank_;
					uint32_t ui32Index = 0;
					for ( uint64_t ui64Addr = 0; ui64Addr < m_hHeader.ui64ChrSize && ui32Index < 0x10000; ui64Addr += 0x2000, ++ui32Index ) {
						CSecureWString swsName = swsBank;
						fHex( swsName, ui32Index );
						fAdd( swsName, ui64Addr, std::min<uint64_t>( 0x2000, m_hHeader.ui64ChrSize - ui64Addr ), MX_GF_READ | MX_GF_DATA, MX_SV_NO_BANK );
					}
					break;
				}
				default : {}
			}
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Gets the state of the mapper in which a bank is selected.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui32Bank The bank.
	 * \param _ui64State Receives the state.
	 * \return Returns false if the mapper is not modeled.
	 **/
	bool CDisasmNesSource::MapperState( size_t _sSpace, uint32_t _ui32Bank, uint64_t &_ui64State ) const {
		if ( _sSpace != MX_S_CPU || PrgBanks() < 2 ) { return false; }
		switch ( m_hHeader.ui32Mapper ) {
			case 1 : {}
			case 2 : {}
			case 4 : {}
			case 7 : {}
			case 11 : {}
			case 34 : {}
			case 38 : {}
			case 66 : {}
			case 71 : {}
			case 140 : {}
			case 241 : {
				_ui64State = _ui32Bank & 0xFFFF;
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Gets the bank a state of the mapper selects.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64State The state.
	 * \return Returns the bank, or MX_SV_NO_BANK.
	 **/
	uint32_t CDisasmNesSource::MapperBank( size_t _sSpace, uint64_t _ui64State ) const {
		if ( _sSpace != MX_S_CPU || PrgBanks() < 2 || (_ui64State & MX_MS_BANK_UNKNOWN) ) { return MX_SV_NO_BANK; }
		return uint32_t( _ui64State & 0xFFFF ) % PrgBanks();
	}

	/**
	 * Applies a write by the program to the state of the mapper (UxROM, MMC1, MMC3, AxROM, BNROM, Color Dreams, GxROM, Camerica, and
	 *	similar boards; MMC3 is approximated by its 8 KiB bank at $8000).
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address written.
	 * \param _ui8Value The value written (if _bValueKnown).
	 * \param _bValueKnown True if the value is known.
	 * \param _ui64State The state, updated.
	 * \param _bKnown True if the state is known, updated.
	 * \return Returns true if the address is a register of the mapper.
	 **/
	bool CDisasmNesSource::MapperWrite( size_t _sSpace, uint64_t _ui64Address, uint8_t _ui8Value, bool _bValueKnown, uint64_t &_ui64State, bool &_bKnown ) const {
		if ( _sSpace != MX_S_CPU || PrgBanks() < 2 || _ui64Address > 0xFFFF ) { return false; }
		const bool bRom = _ui64Address >= 0x8000;
		auto fSet = [&]( uint32_t _ui32Bank ) {
			if ( !_bValueKnown ) {
				_bKnown = false;
				return true;
			}
			if ( !_bKnown ) {
				_ui64State = 0;
				_bKnown = true;
			}
			_ui64State = (_ui64State & ~(0xFFFFULL | MX_MS_BANK_UNKNOWN)) | (_ui32Bank & 0xFFFF);
			return true;
		};
		switch ( m_hHeader.ui32Mapper ) {
			case 2 : { return bRom ? fSet( _ui8Value ) : false; }
			case 71 : {
				if ( !bRom ) { return false; }
				return _ui64Address >= 0xC000 ? fSet( _ui8Value & 0x0F ) : true;
			}
			case 7 : { return bRom ? fSet( _ui8Value & 0x07 ) : false; }
			case 11 : { return bRom ? fSet( _ui8Value & 0x03 ) : false; }
			case 34 : {}
			case 241 : { return bRom ? fSet( _ui8Value ) : false; }
			case 66 : { return bRom ? fSet( (_ui8Value >> 4) & 0x03 ) : false; }
			case 140 : { return (_ui64Address >= 0x6000 && _ui64Address < 0x8000) ? fSet( (_ui8Value >> 4) & 0x03 ) : false; }
			case 38 : { return (_ui64Address >= 0x7000 && _ui64Address < 0x8000) ? fSet( _ui8Value & 0x03 ) : false; }
			case 1 : {
				if ( !bRom ) { return false; }
				if ( !_bValueKnown ) {
					_bKnown = false;
					return true;
				}
				if ( _ui8Value & 0x80 ) {
					if ( !_bKnown ) {
						_ui64State = MX_MS_BANK_UNKNOWN;
						_bKnown = true;
					}
					_ui64State &= 0xFFFF | MX_MS_BANK_UNKNOWN;
					return true;
				}
				if ( !_bKnown ) { return true; }
				uint32_t ui32Shift = uint32_t( (_ui64State >> 16) & 0x1F );
				uint32_t ui32Count = uint32_t( (_ui64State >> 24) & 0x07 );
				ui32Shift = (ui32Shift >> 1) | (uint32_t( _ui8Value & 1 ) << 4);
				if ( ++ui32Count == 5 ) {
					if ( _ui64Address >= 0xE000 ) { _ui64State = (_ui64State & ~(0xFFFFULL | MX_MS_BANK_UNKNOWN)) | (ui32Shift & 0x0F); }
					_ui64State &= 0xFFFF | MX_MS_BANK_UNKNOWN;
					return true;
				}
				_ui64State = (_ui64State & (0xFFFF | MX_MS_BANK_UNKNOWN)) | (uint64_t( ui32Shift ) << 16) | (uint64_t( ui32Count ) << 24);
				return true;
			}
			case 4 : {
				if ( !bRom ) { return false; }
				if ( _ui64Address >= 0xA000 ) { return true; }
				if ( !(_ui64Address & 1) ) {
					if ( !_bValueKnown ) {
						_bKnown = false;
						return true;
					}
					if ( !_bKnown ) {
						_ui64State = MX_MS_BANK_UNKNOWN;
						_bKnown = true;
					}
					_ui64State = (_ui64State & ~0xFF0000ULL) | (uint64_t( _ui8Value ) << 16);
					return true;
				}
				if ( !_bKnown ) { return true; }
				if ( ((_ui64State >> 16) & 0x47) == 0x06 ) { return fSet( uint32_t( _ui8Value >> 1 ) ); }
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Reads the bytes seen at addresses when a bank is selected.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui32Bank The bank.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes read.
	 **/
	size_t CDisasmNesSource::ReadBank( size_t _sSpace, uint32_t _ui32Bank, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( _sSpace != MX_S_CPU || !_pui8Dst ) { return 0; }
		size_t sDone = 0;
		for ( ; sDone < _sSize; ++sDone ) {
			const uint64_t ui64Addr = _ui64Address + sDone;
			const uint32_t ui32Bank = CpuBankAt( ui64Addr, _ui32Bank );
			if ( ui32Bank == MX_SV_NO_BANK ) { break; }
			uint64_t ui64InPrg = uint64_t( ui32Bank ) * m_ui32BankSize + (ui64Addr & (m_ui32BankSize - 1));
			if ( m_hHeader.ui64PrgSize ) { ui64InPrg %= m_hHeader.ui64PrgSize; }
			if ( !FileByte( m_ui64PrgOffset + ui64InPrg, _pui8Dst[sDone] ) ) { break; }
		}
		return sDone;
	}

	/**
	 * Gets the offset in the file of the byte seen at an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the byte comes from the file.
	 **/
	bool CDisasmNesSource::FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		switch ( _sSpace ) {
			case MX_S_CPU : {
				const uint32_t ui32Bank = BankAt( _sSpace, _ui64Address );
				if ( ui32Bank == MX_SV_NO_BANK ) { return false; }
				uint64_t ui64InPrg = uint64_t( ui32Bank ) * m_ui32BankSize + (_ui64Address & (m_ui32BankSize - 1));
				if ( m_hHeader.ui64PrgSize ) { ui64InPrg %= m_hHeader.ui64PrgSize; }
				_ui64Offset = m_ui64PrgOffset + ui64InPrg;
				return _ui64Offset < m_vFile.size();
			}
			case MX_S_PRG : {
				if ( _ui64Address >= m_hHeader.ui64PrgSize ) { return false; }
				_ui64Offset = m_ui64PrgOffset + _ui64Address;
				return _ui64Offset < m_vFile.size();
			}
			case MX_S_CHR : {
				if ( _ui64Address >= m_hHeader.ui64ChrSize ) { return false; }
				_ui64Offset = m_ui64PrgOffset + m_hHeader.ui64PrgSize + _ui64Address;
				return _ui64Offset < m_vFile.size();
			}
			default : { return false; }
		}
	}

	/**
	 * Parses an iNES or NES 2.0 header.
	 *
	 * \param _pui8Header The 16 bytes of the header.
	 * \param _hHeader Receives the header.
	 * \return Returns an MX_LOAD_RESULTS value (MX_LR_OK, MX_LR_NOT_NES, or MX_LR_NO_PRG).
	 **/
	uint32_t CDisasmNesSource::ParseHeader( const uint8_t * _pui8Header, MX_HEADER &_hHeader ) {
		_hHeader = MX_HEADER();
		if ( !_pui8Header ) { return MX_LR_TOO_SMALL; }
		if ( _pui8Header[0] != 0x4E || _pui8Header[1] != 0x45 || _pui8Header[2] != 0x53 || _pui8Header[3] != 0x1A ) { return MX_LR_NOT_NES; }
		const uint8_t ui8Flags6 = _pui8Header[6], ui8Flags7 = _pui8Header[7];
		_hHeader.bNes20 = (ui8Flags7 & 0x0C) == 0x08;
		_hHeader.bTrainer = (ui8Flags6 & 0x04) != 0;
		_hHeader.bBattery = (ui8Flags6 & 0x02) != 0;
		if ( ui8Flags6 & 0x08 ) { _hHeader.ui8Mirroring = MX_M_FOUR_SCREEN; }
		else { _hHeader.ui8Mirroring = (ui8Flags6 & 0x01) ? uint8_t( MX_M_VERTICAL ) : uint8_t( MX_M_HORIZONTAL ); }
		_hHeader.ui32Mapper = uint32_t( (ui8Flags6 >> 4) | (ui8Flags7 & 0xF0) );
		auto fSize = []( uint8_t _ui8Lsb, uint8_t _ui8Msb, uint64_t _ui64Unit ) -> uint64_t {
			if ( _ui8Msb == 0x0F ) {
				const uint32_t ui32Exp = _ui8Lsb >> 2;
				if ( ui32Exp > 40 ) { return 0; }
				return (1ULL << ui32Exp) * uint64_t( (_ui8Lsb & 3) * 2 + 1 );
			}
			return (uint64_t( _ui8Msb ) << 8 | _ui8Lsb) * _ui64Unit;
		};
		if ( _hHeader.bNes20 ) {
			_hHeader.ui32Mapper |= uint32_t( _pui8Header[8] & 0x0F ) << 8;
			_hHeader.ui8Submapper = uint8_t( _pui8Header[8] >> 4 );
			_hHeader.ui64PrgSize = fSize( _pui8Header[4], uint8_t( _pui8Header[9] & 0x0F ), 0x4000 );
			_hHeader.ui64ChrSize = fSize( _pui8Header[5], uint8_t( _pui8Header[9] >> 4 ), 0x2000 );
			const uint32_t ui32Shift = _pui8Header[10] & 0x0F, ui32NvShift = _pui8Header[10] >> 4;
			_hHeader.ui64PrgRamSize = (ui32Shift ? (64ULL << ui32Shift) : 0) + (ui32NvShift ? (64ULL << ui32NvShift) : 0);
			_hHeader.bPal = (_pui8Header[12] & 0x03) == 0x01;
		}
		else {
			_hHeader.ui64PrgSize = uint64_t( _pui8Header[4] ) * 0x4000;
			_hHeader.ui64ChrSize = uint64_t( _pui8Header[5] ) * 0x2000;
			_hHeader.ui64PrgRamSize = _hHeader.bBattery ? 0x2000 : 0;
			_hHeader.bPal = (_pui8Header[9] & 0x01) != 0;
		}
		if ( !_hHeader.ui64PrgSize ) { return MX_LR_NO_PRG; }
		return MX_LR_OK;
	}

	/**
	 * Gets the number of PRG banks of the CPU bus.
	 *
	 * \return Returns the number of banks (at least 1).
	 **/
	uint32_t CDisasmNesSource::PrgBanks() const {
		if ( m_hHeader.ui32Mapper == 0 || !m_ui32BankSize ) { return 1; }
		return uint32_t( std::clamp<uint64_t>( m_hHeader.ui64PrgSize / m_ui32BankSize, 1, 0xFFFF ) );
	}

}	// namespace mx
