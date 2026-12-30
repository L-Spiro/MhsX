#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <algorithm>
#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmNesSource
	 * \brief An iNES or NES 2.0 ROM file.
	 *
	 * The spaces are the CPU bus ($0000-$FFFF, with PRG-ROM mapped at $8000-$FFFF), the PRG-ROM, and the CHR-ROM (if any).  On the CPU
	 *	bus the selected bank is seen at $8000 and the last bank is fixed at $C000 (the arrangement of UxROM, MMC1, and MMC3), except for
	 *	mappers that switch 32 KiB at a time (AxROM, Color Dreams, BNROM, GxROM), where the selected bank fills $8000-$FFFF.
	 **/
	class CDisasmNesSource : public CDisasmSource {
	public :
		// == Enumerations.
		/** Load results. */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< The file was loaded. */
			MX_LR_TOO_SMALL,																		/**< The file is smaller than the header. */
			MX_LR_NOT_NES,																			/**< The file does not start with NES and $1A. */
			MX_LR_NO_PRG,																			/**< The header gives no PRG-ROM. */
			MX_LR_TRUNCATED,																		/**< The file is shorter than the header says (the missing bytes read as unreadable). */
		};

		/** The spaces. */
		enum MX_SPACES : uint32_t {
			MX_S_CPU,																				/**< The CPU bus. */
			MX_S_PRG,																				/**< The PRG-ROM. */
			MX_S_CHR,																				/**< The CHR-ROM. */
		};

		/** Parts of the state of a mapper. */
		enum MX_MAPPER_STATE : uint64_t {
			MX_MS_BANK_UNKNOWN												= (1ULL << 32),			/**< The registers being written are known but the bank is not. */
		};

		/** Nametable arrangements. */
		enum MX_MIRRORING : uint8_t {
			MX_M_HORIZONTAL,																		/**< Vertical arrangement (horizontal mirroring). */
			MX_M_VERTICAL,																			/**< Horizontal arrangement (vertical mirroring). */
			MX_M_FOUR_SCREEN,																		/**< Four screens. */
		};


		// == Types.
		/** The header. */
		struct MX_HEADER {
			uint64_t														ui64PrgSize = 0;										/**< The size of the PRG-ROM. */
			uint64_t														ui64ChrSize = 0;										/**< The size of the CHR-ROM. */
			uint64_t														ui64PrgRamSize = 0;										/**< The size of the PRG-RAM (NES 2.0) or 8 KiB if the battery bit is set. */
			uint32_t														ui32Mapper = 0;											/**< The mapper. */
			uint8_t															ui8Submapper = 0;										/**< The submapper (NES 2.0). */
			uint8_t															ui8Mirroring = MX_M_HORIZONTAL;							/**< MX_MIRRORING. */
			bool															bBattery = false;										/**< True if the cartridge has battery-backed memory. */
			bool															bTrainer = false;										/**< True if a 512-byte trainer follows the header. */
			bool															bNes20 = false;											/**< True for NES 2.0 headers. */
			bool															bPal = false;											/**< True if the header marks the game as PAL. */
		};


		// == Functions.
		/**
		 * Loads a ROM from memory.
		 *
		 * \param _vFile The bytes of the file.
		 * \param _swsName The display name (the file name).
		 * \return Returns an MX_LOAD_RESULTS value.  MX_LR_OK and MX_LR_TRUNCATED leave a usable source.
		 **/
		uint32_t															Load( const std::vector<uint8_t> &_vFile, const CSecureWString &_swsName );

		/**
		 * Gets the header.
		 *
		 * \return Returns the header.
		 **/
		const MX_HEADER &													Header() const { return m_hHeader; }

		/**
		 * Gets the size of a switchable PRG bank.
		 *
		 * \return Returns 0x4000 or 0x8000.
		 **/
		uint32_t															BankSize() const { return m_ui32BankSize; }

		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns 2 or 3.
		 **/
		virtual size_t														Spaces() const override { return m_hHeader.ui64ChrSize ? 3 : 2; }

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes from an address space (as seen with the selected bank).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes to read.
		 * \return Returns the number of bytes read from the start of the request.
		 **/
		virtual size_t														Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Gets the display name of the source.
		 *
		 * \return Returns the file name.
		 **/
		virtual CSecureWString												Name() const override { return m_swsName; }

		/**
		 * Gets the number of banks that can be selected in a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the number of PRG banks for the CPU bus, otherwise 1.
		 **/
		virtual uint32_t													Banks( size_t _sSpace ) const override;

		/**
		 * Gets the selected bank of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the selected bank.
		 **/
		virtual uint32_t													Bank( size_t _sSpace ) const override { return _sSpace == MX_S_CPU ? m_ui32Bank : 0; }

		/**
		 * Selects a bank of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank.
		 * \return Returns true if the bank was selected.
		 **/
		virtual bool														SetBank( size_t _sSpace, uint32_t _ui32Bank ) override;

		/**
		 * Gets the bank whose bytes are seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \return Returns the bank, or MX_SV_NO_BANK if the address is not banked.
		 **/
		virtual uint32_t													BankAt( size_t _sSpace, uint64_t _ui64Address ) const override;

		/**
		 * Gets the offset in the file of the byte seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the byte comes from the file.
		 **/
		virtual bool														FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Determines how the bytes of a space can be patched.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns MX_PT_FILE for the spaces of the file.
		 **/
		virtual uint8_t														PatchTarget( size_t _sSpace ) const override { return (_sSpace < Spaces() && !m_vFile.empty()) ? uint8_t( MX_PT_FILE ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Changes bytes of the copy of the file.
		 *
		 * \param _ui64Offset The offset of the first byte in the file.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed from the start.
		 **/
		virtual size_t														PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) override {
			if ( !_pui8Src || _ui64Offset >= m_vFile.size() ) { return 0; }
			const size_t sCount = size_t( std::min<uint64_t>( _sSize, m_vFile.size() - _ui64Offset ) );
			for ( size_t I = 0; I < sCount; ++I ) { m_vFile[size_t( _ui64Offset )+I] = _pui8Src[I]; }
			return sCount;
		}

		/**
		 * Gets the copy of the file, with the changes PatchFile() made.
		 *
		 * \return Returns the file.
		 **/
		virtual const std::vector<uint8_t> *								FileImage() const override { return m_vFile.empty() ? nullptr : &m_vFile; }

		/**
		 * Determines whether the program can switch the bank seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \return Returns true for the switchable PRG window of the CPU bus.
		 **/
		virtual bool														Switchable( size_t _sSpace, uint64_t _ui64Address ) const override;

		/**
		 * Gets the segments of a space: the memory map of the CPU bus, or the banks of the PRG-ROM and the CHR-ROM.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSegments Receives the segments, sorted by address.
		 **/
		virtual void														Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;

		/**
		 * Gets the state of the mapper in which a bank is selected.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank.
		 * \param _ui64State Receives the state.
		 * \return Returns false if the mapper is not modeled.
		 **/
		virtual bool														MapperState( size_t _sSpace, uint32_t _ui32Bank, uint64_t &_ui64State ) const override;

		/**
		 * Gets the bank a state of the mapper selects.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64State The state.
		 * \return Returns the bank, or MX_SV_NO_BANK.
		 **/
		virtual uint32_t													MapperBank( size_t _sSpace, uint64_t _ui64State ) const override;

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
		virtual bool														MapperWrite( size_t _sSpace, uint64_t _ui64Address, uint8_t _ui8Value, bool _bValueKnown, uint64_t &_ui64State, bool &_bKnown ) const override;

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
		virtual size_t														ReadBank( size_t _sSpace, uint32_t _ui32Bank, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Parses an iNES or NES 2.0 header.
		 *
		 * \param _pui8Header The 16 bytes of the header.
		 * \param _hHeader Receives the header.
		 * \return Returns an MX_LOAD_RESULTS value (MX_LR_OK, MX_LR_NOT_NES, or MX_LR_NO_PRG).
		 **/
		static uint32_t														ParseHeader( const uint8_t * _pui8Header, MX_HEADER &_hHeader );


	protected :
		// == Members.
		/** The file. */
		std::vector<uint8_t>												m_vFile;
		/** The header. */
		MX_HEADER															m_hHeader;
		/** The display name. */
		CSecureWString														m_swsName;
		/** The offset of the PRG-ROM in the file. */
		uint64_t															m_ui64PrgOffset = 0;
		/** The size of a switchable bank on the CPU bus. */
		uint32_t															m_ui32BankSize = 0x4000;
		/** The selected bank. */
		uint32_t															m_ui32Bank = 0;
		/** The name of the CPU bus. */
		CSecureWString														m_swsCpu;
		/** The name of the PRG-ROM. */
		CSecureWString														m_swsPrg;
		/** The name of the CHR-ROM. */
		CSecureWString														m_swsChr;


		// == Functions.
		/**
		 * Reads a byte of the file.
		 *
		 * \param _ui64Offset The offset in the file.
		 * \param _ui8Value Receives the byte.
		 * \return Returns true if the offset is in the file.
		 **/
		inline bool															FileByte( uint64_t _ui64Offset, uint8_t &_ui8Value ) const {
			if ( _ui64Offset >= m_vFile.size() ) { return false; }
			_ui8Value = m_vFile[size_t( _ui64Offset )];
			return true;
		}

		/**
		 * Gets the number of PRG banks of the CPU bus.
		 *
		 * \return Returns the number of banks (at least 1).
		 **/
		uint32_t															PrgBanks() const;

		/**
		 * Gets the bank whose bytes are seen at an address of the CPU bus when a bank is selected.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Bank The selected bank.
		 * \return Returns the bank, or MX_SV_NO_BANK if the address is not in PRG-ROM.
		 **/
		uint32_t															CpuBankAt( uint64_t _ui64Address, uint32_t _ui32Bank ) const;
	};

}	// namespace mx
