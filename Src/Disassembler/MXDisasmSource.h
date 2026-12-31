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
			MX_SF_BANK_VIEW													= (1U << 6),			/**< The space shows a bank of another space's backing storage at the addresses of that space (it shares that space's ui32Region, so data the user attaches is shared). */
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

		/** How the bytes of a space can be patched (PatchTarget()). */
		enum MX_PATCH_TARGETS : uint8_t {
			MX_PT_NONE,																				/**< They cannot be changed. */
			MX_PT_FILE,																				/**< The source's copy of the file is changed (FileOffset() tells where each byte is), and can be saved. */
			MX_PT_MEMORY,																			/**< Live memory is written. */
		};

		/** Special values. */
		enum MX_SOURCE_VALUES : uint32_t {
			MX_SV_NO_BANK													= 0xFFFFFFFFU,			/**< An address that is not banked. */
		};

		/** Segment flags (MX_SEGMENT::ui32Flags). */
		enum MX_SEGMENT_FLAGS : uint32_t {
			MX_GF_READ														= (1U << 0),			/**< The bytes can be read. */
			MX_GF_WRITE														= (1U << 1),			/**< The bytes can be written. */
			MX_GF_EXECUTE													= (1U << 2),			/**< The bytes can be executed. */
			MX_GF_CODE														= (1U << 3),			/**< The segment holds code. */
			MX_GF_DATA														= (1U << 4),			/**< The segment holds initialized data. */
			MX_GF_UNINITIALIZED												= (1U << 5),			/**< The segment holds data that starts as 0 (none of it is in the file). */
			MX_GF_HARDWARE													= (1U << 6),			/**< The addresses are hardware registers. */
			MX_GF_MIRROR													= (1U << 7),			/**< The addresses repeat other addresses. */
			MX_GF_SWITCHABLE												= (1U << 8),			/**< The bank seen in the segment can be switched. */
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
			uint32_t														ui32Mode = 0;											/**< The MX_DIS_MODE code at the address runs in (MX_DM_THUMB for ARM Thumb code). */
		};

		/** A part of an address space (a section of an executable, a memory region of a console). */
		struct MX_SEGMENT {
			CSecureWString													swsName;												/**< The name. */
			uint64_t														ui64First = 0;											/**< The first address. */
			uint64_t														ui64Size = 0;											/**< The number of addresses. */
			uint64_t														ui64FileOffset = 0;										/**< The offset in the file of the first byte (if bFile). */
			uint64_t														ui64FileSize = 0;										/**< The number of bytes that come from the file (if bFile). */
			uint32_t														ui32Flags = 0;											/**< MX_SEGMENT_FLAGS. */
			uint32_t														ui32Bank = MX_SV_NO_BANK;								/**< The bank seen in the segment, or MX_SV_NO_BANK. */
			bool															bFile = false;											/**< True if the bytes come from a file. */
		};

		/** A function or variable a module imports. */
		struct MX_IMPORT_INFO {
			CSecureWString													swsModule;												/**< The module it comes from. */
			CSecureWString													swsName;												/**< The name (empty if imported by ordinal). */
			uint64_t														ui64Slot = 0;											/**< The address of the slot that holds its address. */
			uint32_t														ui32Ordinal = 0;										/**< The ordinal (if bByOrdinal). */
			bool															bByOrdinal = false;										/**< True if imported by ordinal. */
		};

		/** A function or variable a module exports. */
		struct MX_EXPORT_INFO {
			CSecureWString													swsName;												/**< The name (empty if exported only by ordinal). */
			uint64_t														ui64Address = 0;										/**< The address. */
			uint32_t														ui32Ordinal = 0;										/**< The ordinal. */
			bool															bData = false;											/**< True for data rather than a function. */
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
			uint32_t														ui32Model = 0;											/**< The CPU model, numbered by the instruction set (0: the most capable; CDisasmArm::MX_MODELS for ARM). */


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
		 * Describes the bank seen at an address for the user (such as "PRG-ROM bank 05").
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address.
		 * \param _swsText Receives the text.
		 * \return Returns false if the source has no description (the bank number is shown instead).
		 **/
		virtual bool														BankText( size_t /*_sSpace*/, uint64_t /*_ui64Address*/, CSecureWString &/*_swsText*/ ) const { return false; }

		/**
		 * Gets a counter that changes whenever what is mapped into the spaces changes (bank switches seen in live memory).
		 *
		 * \return Returns an opaque value compared only for equality.
		 **/
		virtual uint64_t													MappingRevision() const { return 0; }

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
		 * Determines how the bytes of a space can be patched.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns an MX_PATCH_TARGETS value.
		 **/
		virtual uint8_t														PatchTarget( size_t /*_sSpace*/ ) const { return MX_PT_NONE; }

		/**
		 * Changes bytes of the source's copy of the file (MX_PT_FILE).  Every space that shows the bytes sees the change.
		 *
		 * \param _ui64Offset The offset of the first byte in the file.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed from the start.
		 **/
		virtual size_t														PatchFile( uint64_t /*_ui64Offset*/, const uint8_t * /*_pui8Src*/, size_t /*_sSize*/ ) { return 0; }

		/**
		 * Writes live memory (MX_PT_MEMORY).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The address of the first byte.
		 * \param _pui8Src The new bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes written from the start.
		 **/
		virtual size_t														WriteMemory( size_t /*_sSpace*/, uint64_t /*_ui64Address*/, const uint8_t * /*_pui8Src*/, size_t /*_sSize*/ ) { return 0; }

		/**
		 * Gets the source's copy of the file, with the changes PatchFile() made.
		 *
		 * \return Returns the file, or nullptr if the source has no file.
		 **/
		virtual const std::vector<uint8_t> *								FileImage() const { return nullptr; }

		/**
		 * Gets the address at which a byte of the file is seen (the reverse of FileOffset()), when there is one simple answer.
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Offset The offset in the file.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the address was found.
		 **/
		virtual bool														AddressOfOffset( size_t /*_sSpace*/, uint64_t /*_ui64Offset*/, uint64_t &/*_ui64Address*/ ) const { return false; }

		/**
		 * Determines whether the loader changes any byte of a range when it loads the file somewhere else (base relocations).
		 *
		 * \param _sSpace The index of the space.
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a relocation touches the range.
		 **/
		virtual bool														Relocated( size_t /*_sSpace*/, uint64_t /*_ui64Address*/, size_t /*_sSize*/ ) const { return false; }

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
		 * Gets the segments of a space (its sections, or the regions of a memory map), sorted by address.  By default the whole space is
		 *	one segment.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vSegments Receives the segments.
		 **/
		virtual void														Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
			_vSegments.clear();
			MX_SPACE sSpace;
			if ( !Space( _sSpace, sSpace ) || !sSpace.ui64Size ) { return; }
			try {
				MX_SEGMENT sSeg;
				sSeg.swsName = sSpace.swsName;
				sSeg.ui64First = sSpace.ui64First;
				sSeg.ui64Size = sSpace.ui64Size;
				sSeg.ui32Flags = MX_GF_READ | ((sSpace.ui32Flags & MX_SF_WRITABLE) ? uint32_t( MX_GF_WRITE ) : uint32_t( 0 )) |
					((sSpace.ui32Flags & MX_SF_CODE) ? uint32_t( MX_GF_EXECUTE | MX_GF_CODE ) : uint32_t( MX_GF_DATA ));
				uint64_t ui64Offset = 0;
				if ( FileOffset( _sSpace, sSpace.ui64First, ui64Offset ) ) {
					sSeg.ui64FileOffset = ui64Offset;
					sSeg.ui64FileSize = sSpace.ui64Size;
					sSeg.bFile = true;
				}
				_vSegments.push_back( sSeg );
			}
			catch ( ... ) { _vSegments.clear(); }
		}

		/**
		 * Gets what a space imports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vImports Receives the imports, sorted by the address of their slots.
		 **/
		virtual void														Imports( size_t /*_sSpace*/, std::vector<MX_IMPORT_INFO> &_vImports ) const { _vImports.clear(); }

		/**
		 * Gets what a space exports.
		 *
		 * \param _sSpace The index of the space.
		 * \param _vExports Receives the exports, sorted by address.
		 **/
		virtual void														Exports( size_t /*_sSpace*/, std::vector<MX_EXPORT_INFO> &_vExports ) const { _vExports.clear(); }

		/**
		 * Gets data the decoder of a space needs beyond its bytes (the operand descriptors and register names of a PICA200 shader).
		 *
		 * \param _sSpace The index of the space.
		 * \param _dddData Receives the data.
		 * \return Returns true if the source has data for the space.
		 **/
		virtual bool														DecoderData( size_t /*_sSpace*/, MX_DIS_DECODER_DATA &_dddData ) const { _dddData = MX_DIS_DECODER_DATA(); return false; }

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
