#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmTypes.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmSource
	 * \brief Something to disassemble: a ROM file, the emulated memory of a process, and so on.
	 *
	 * A source has one or more address spaces (a CPU bus, a PRG-ROM, a CHR-ROM).  Spaces can be banked, in which case the bytes seen
	 *	at some addresses depend on the selected bank.
	 **/
	class CDisasmSource {
	public :
		virtual ~CDisasmSource() {}


		// == Enumerations.
		/** Space flags. */
		enum MX_SPACE_FLAGS : uint32_t {
			MX_SF_CODE														= (1U << 0),			/**< The space holds code for its instruction set. */
			MX_SF_BANKED													= (1U << 1),			/**< The bytes at some addresses depend on the selected bank. */
			MX_SF_CPU_BUS													= (1U << 2),			/**< The space is what a CPU sees (hardware registers are named). */
			MX_SF_LIVE														= (1U << 3),			/**< The bytes can change while viewed. */
			MX_SF_WRITABLE													= (1U << 4),			/**< The bytes can be patched. */
			MX_SF_GRAPHICS													= (1U << 5),			/**< The space holds graphics (tiles). */
		};

		/** Special values. */
		enum MX_SOURCE_VALUES : uint32_t {
			MX_SV_NO_BANK													= 0xFFFFFFFFU,			/**< An address that is not banked. */
		};


		// == Types.
		/** An address space. */
		struct MX_SPACE {
			CSecureWString													swsName;												/**< The display name. */
			uint64_t														ui64First = 0;											/**< The first address. */
			uint64_t														ui64Size = 0;											/**< The number of addresses. */
			uint32_t														ui32Architecture = MX_DA_UNKNOWN;						/**< The instruction set of the code in the space (MX_DIS_ARCHITECTURE). */
			uint32_t														ui32Flags = 0;											/**< MX_SPACE_FLAGS. */
			uint32_t														ui32Region = 0;											/**< The source's own number for the space. */


			// == Functions.
			/**
			 * Gets the last address.
			 *
			 * \return Returns the last address (inclusive).
			 **/
			uint64_t														Last() const { return ui64Size ? ui64First + (ui64Size - 1) : ui64First; }

			/**
			 * Determines whether an address is in the space.
			 *
			 * \param _ui64Address The address.
			 * \return Returns true if the address is in the space.
			 **/
			bool															Contains( uint64_t _ui64Address ) const { return ui64Size && _ui64Address >= ui64First && _ui64Address - ui64First < ui64Size; }
		};


		// == Functions.
		/**
		 * Gets the number of address spaces.
		 *
		 * \return Returns the number of address spaces.
		 **/
		virtual size_t														Spaces() const = 0;

		/**
		 * Gets an address space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _sSpaceInfo Receives the space.
		 * \return Returns false if _sSpace is invalid.
		 **/
		virtual bool														Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const = 0;

		/**
		 * Reads bytes from an address space (as seen with the selected banks).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes to read.
		 * \return Returns the number of bytes read from the start of the request (fewer at the end of readable memory).
		 **/
		virtual size_t														Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const = 0;

		/**
		 * Gets the display name of the source (the file name or the process name).
		 *
		 * \return Returns the name.
		 **/
		virtual CSecureWString												Name() const = 0;

		/**
		 * Gets the number of banks that can be selected in a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the number of banks (1 for unbanked spaces).
		 **/
		virtual uint32_t													Banks( size_t /*_sSpace*/ ) const { return 1; }

		/**
		 * Gets the selected bank of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns the selected bank.
		 **/
		virtual uint32_t													Bank( size_t /*_sSpace*/ ) const { return 0; }

		/**
		 * Selects a bank of a space.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank.
		 * \return Returns true if the bank was selected.
		 **/
		virtual bool														SetBank( size_t /*_sSpace*/, uint32_t _ui32Bank ) { return _ui32Bank == 0; }

		/**
		 * Gets the bank whose bytes are seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \return Returns the bank, or MX_SV_NO_BANK if the address is not banked.
		 **/
		virtual uint32_t													BankAt( size_t /*_sSpace*/, uint64_t /*_ui64Address*/ ) const { return MX_SV_NO_BANK; }

		/**
		 * Gets the offset in the file of the byte seen at an address.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the byte comes from the file.
		 **/
		virtual bool														FileOffset( size_t /*_sSpace*/, uint64_t /*_ui64Address*/, uint64_t &/*_ui64Offset*/ ) const { return false; }

		/**
		 * Determines whether the bytes can change while viewed (as with a running emulator).
		 *
		 * \return Returns true if the source is live.
		 **/
		virtual bool														Live() const { return false; }

		/**
		 * Updates the spaces of a live source.
		 *
		 * \return Returns true if the spaces changed.
		 **/
		virtual bool														Refresh() { return false; }

		/**
		 * Gets the number of processors whose registers can be read.
		 *
		 * \return Returns the number of processors.
		 **/
		virtual uint32_t													Processors() const { return 0; }

		/**
		 * Gets the space a processor sees.
		 *
		 * \param _ui32Processor The processor.
		 * \return Returns the index of the space, or SIZE_MAX if it is not known.
		 **/
		virtual size_t														ProcessorSpace( uint32_t /*_ui32Processor*/ ) const { return SIZE_MAX; }

		/**
		 * Reads a register of a processor.
		 *
		 * \param _ui32Processor The processor.
		 * \param _pcName The name of the register (as named by the emulator API: A, X, Y, SP, P, PC).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the register was read.
		 **/
		virtual bool														ReadRegister( uint32_t /*_ui32Processor*/, const char * /*_pcName*/, uint64_t &/*_ui64Value*/ ) const { return false; }

		/**
		 * Finds the first space that holds code.
		 *
		 * \return Returns the index of the space, or 0 if no space holds code.
		 **/
		size_t																FirstCodeSpace() const {
			MX_SPACE sSpace;
			for ( size_t I = 0; I < Spaces(); ++I ) {
				if ( Space( I, sSpace ) && (sSpace.ui32Flags & MX_SF_CODE) ) { return I; }
			}
			return 0;
		}
	};

}	// namespace mx
