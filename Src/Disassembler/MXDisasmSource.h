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

		/** What a processor is doing with the instruction it is executing (MX_INSTRUCTION::ui32Flags). */
		enum MX_INSTRUCTION_FLAGS : uint32_t {
			MX_IF_MID_INSTRUCTION											= (1U << 0),			/**< The instruction has begun but not finished, so PC can point into or past it. */
			MX_IF_INTERRUPT													= (1U << 1),			/**< The processor is performing an interrupt sequence; the address is the instruction that runs when it returns. */
			MX_IF_RESET														= (1U << 2),			/**< The sequence is a reset; the address has no meaning. */
			MX_IF_HALTED													= (1U << 3),			/**< The processor is stopped by the instruction (JAM, KIL, STP, and so on). */
			MX_IF_STALLED													= (1U << 4),			/**< The processor is held off the bus (DMA and so on). */
		};

		/** Kinds of symbols (MX_SYMBOL::ui8Kind). */
		enum MX_SYMBOL_KINDS : uint8_t {
			MX_SK_FUNCTION,																			/**< The start of a function (followed as code). */
			MX_SK_ENTRY,																			/**< The entry point of the program (followed as code). */
			MX_SK_DATA,																				/**< Data. */
			MX_SK_IMPORT,																			/**< A slot that holds the address of an imported function (a code pointer that is data). */
			MX_SK_EXTERNAL,																			/**< A name for an address outside the space (an export of another module that an import slot points to). */
		};

		/** Special values. */
		enum MX_SOURCE_VALUES : uint32_t {
			MX_SV_NO_BANK													= 0xFFFFFFFFU,			/**< An address that is not banked. */
		};


		// == Types.
		/** The instruction a processor is executing (see QueryInstruction()). */
		struct MX_INSTRUCTION {
			uint64_t														ui64Address = 0;										/**< The address of the instruction: PC as it was when the processor began it. */
			uint64_t														ui64Cycles = 0;											/**< The number of the instruction's cycles that have been performed (0 if unknown). */
			uint32_t														ui32Flags = 0;											/**< MX_INSTRUCTION_FLAGS values. */
		};

		/** A name the source knows (an export, an import, an entry point). */
		struct MX_SYMBOL {
			CSecureWString													swsName;												/**< The name (empty for a function the source knows only the address of). */
			uint64_t														ui64Address = 0;										/**< The address. */
			uint8_t															ui8Kind = MX_SK_FUNCTION;								/**< MX_SYMBOL_KINDS. */
		};

		/** An address space. */
		struct MX_SPACE {
			CSecureWString													swsName;												/**< The display name. */
			uint64_t														ui64First = 0;											/**< The first address. */
			uint64_t														ui64Size = 0;											/**< The number of addresses. */
			uint32_t														ui32Architecture = MX_DA_UNKNOWN;						/**< The instruction set of the code in the space (MX_DIS_ARCHITECTURE). */
			uint32_t														ui32Flags = 0;											/**< MX_SPACE_FLAGS. */
			uint32_t														ui32Region = 0;											/**< The source's own number for the space. */
			uint64_t														ui64TrustFirst = 0;										/**< The first address of read-only memory (whose pointers can be followed). */
			uint64_t														ui64TrustEnd = 0;										/**< One past the last address of read-only memory (ui64TrustFirst if there is none). */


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
		 * Determines whether the program can switch the bank seen at an address (a mapper).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \return Returns true if the bytes at the address depend on the state of the mapper.
		 **/
		virtual bool														Switchable( size_t /*_sSpace*/, uint64_t /*_ui64Address*/ ) const { return false; }

		/**
		 * Gets the state of the mapper in which a bank is selected (and nothing is half-written).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui32Bank The bank.
		 * \param _ui64State Receives the state.
		 * \return Returns false if the space has no mapper that is modeled.
		 **/
		virtual bool														MapperState( size_t /*_sSpace*/, uint32_t /*_ui32Bank*/, uint64_t &/*_ui64State*/ ) const { return false; }

		/**
		 * Gets the bank a state of the mapper selects.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64State The state.
		 * \return Returns the bank, or MX_SV_NO_BANK.
		 **/
		virtual uint32_t													MapperBank( size_t /*_sSpace*/, uint64_t /*_ui64State*/ ) const { return MX_SV_NO_BANK; }

		/**
		 * Applies a write by the program to the state of the mapper.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address written.
		 * \param _ui8Value The value written (if _bValueKnown).
		 * \param _bValueKnown True if the value is known.
		 * \param _ui64State The state, updated.
		 * \param _bKnown True if the state is known, updated.
		 * \return Returns true if the address is a register of the mapper.
		 **/
		virtual bool														MapperWrite( size_t /*_sSpace*/, uint64_t /*_ui64Address*/, uint8_t /*_ui8Value*/, bool /*_bValueKnown*/, uint64_t &/*_ui64State*/, bool &/*_bKnown*/ ) const { return false; }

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
		virtual size_t														ReadBank( size_t /*_sSpace*/, uint32_t /*_ui32Bank*/, uint64_t /*_ui64Address*/, uint8_t * /*_pui8Dst*/, size_t /*_sSize*/ ) const { return 0; }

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
		 * Gets the instruction a processor is executing.  PC (see ReadRegister()) is what the processor holds on the current cycle, which
		 *	can be in the middle of an instruction; this gives the address of the instruction.
		 *
		 * \param _ui32Processor The processor.
		 * \param _iInstruction Receives the description.
		 * \return Returns true if the source knows the instruction.
		 **/
		virtual bool														QueryInstruction( uint32_t /*_ui32Processor*/, MX_INSTRUCTION &/*_iInstruction*/ ) const { return false; }

		/**
		 * Gets the names the source knows in a space (exports, imports, entry points).  Functions and entry points are followed as code.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void														Symbols( size_t /*_sSpace*/, std::vector<MX_SYMBOL> &_vSymbols ) const { _vSymbols.clear(); }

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
