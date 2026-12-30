#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXAssemblerBase.h"
#include "MXDisasmAnalysis.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmTypes.h"
#include "MXDisassemblerBase.h"
#include "MXLsCode.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmArch
	 * \brief Everything the listing, the analysis, and the panes need to know about an instruction set: its decoder and formatter,
	 *	its registers and status flags, its pointer size, its vectors, and how it writes numbers and data.
	 *
	 * Make one with Create().  An architecture holds no state that changes, so one instance can serve many threads.
	 **/
	class CDisasmArch {
	public :
		virtual ~CDisasmArch() {}


		// == Enumerations.
		/** What a register is for (MX_REGISTER::ui8Role). */
		enum MX_REGISTER_ROLES : uint8_t {
			MX_RR_GENERAL,																			/**< A general register. */
			MX_RR_PROGRAM_COUNTER,																	/**< The program counter. */
			MX_RR_STACK_POINTER,																	/**< The stack pointer. */
			MX_RR_FRAME_POINTER,																	/**< The frame pointer. */
			MX_RR_STATUS,																			/**< The status (flags) register. */
			MX_RR_SEGMENT,																			/**< A segment register. */
		};

		/** Kinds of vectors (MX_VECTOR::ui8Kind); the same values as CDisasmAnalysis::MX_ENTRY_KINDS. */
		enum MX_VECTOR_KINDS : uint8_t {
			MX_VK_RESET,																			/**< The reset vector. */
			MX_VK_NMI,																				/**< The non-maskable interrupt vector. */
			MX_VK_IRQ,																				/**< The interrupt vector. */
		};


		// == Types.
		/** A register shown in the Registers pane and usable in expressions. */
		struct MX_REGISTER {
			CSecureWString													swsName;												/**< The name (also the name the emulator API reads it by). */
			CSecureWString													swsAlias;												/**< Another name accepted in expressions, or empty. */
			uint16_t														ui16Bits = 0;											/**< The size, in bits. */
			uint8_t															ui8Role = MX_RR_GENERAL;								/**< MX_REGISTER_ROLES. */
		};

		/** A status flag. */
		struct MX_FLAG {
			wchar_t															wcLetter = 0;											/**< The letter shown in the Registers pane. */
			uint8_t															ui8Bit = 0;												/**< The bit in the status register. */
			uint64_t														ui64Status = 0;											/**< The MX_DIS_STATUS_FLAG it is (0 if none). */
		};

		/** The widths of the columns of the listing, in characters. */
		struct MX_COLUMNS {
			uint32_t														ui32Bytes = 11;											/**< The bytes. */
			uint32_t														ui32Mnemonic = 7;										/**< The mnemonic (with its prefixes). */
			uint32_t														ui32Operands = 26;										/**< The operands. */
		};

		/** A vector of the instruction set (an address that holds the address of code). */
		struct MX_VECTOR {
			uint64_t														ui64Address = 0;										/**< The address of the vector. */
			uint8_t															ui8Kind = MX_VK_RESET;									/**< MX_VECTOR_KINDS. */
		};


		// == Functions.
		/**
		 * Makes the architecture of an instruction set.
		 *
		 * \param _ui32Architecture The MX_DIS_ARCHITECTURE.
		 * \param _ui32Model The CPU model, numbered by the instruction set (0: the most capable).
		 * \return Returns the architecture, or nullptr if the instruction set is not supported.
		 **/
		static std::unique_ptr<CDisasmArch>									Create( uint32_t _ui32Architecture, uint32_t _ui32Model = 0 );

		/**
		 * Gets the instruction set.
		 *
		 * \return Returns the MX_DIS_ARCHITECTURE.
		 **/
		virtual uint32_t													Architecture() const = 0;

		/**
		 * Gets the decoder.
		 *
		 * \return Returns the decoder.
		 **/
		virtual const CDisassemblerBase &									Decoder() const = 0;

		/**
		 * Gets the formatter.
		 *
		 * \return Returns the formatter.
		 **/
		virtual const CDisasmFormatterBase &								Formatter() const = 0;

		/**
		 * Gets the formatting options the listing starts with.
		 *
		 * \return Returns the options.
		 **/
		virtual MX_DIS_FORMAT_OPTIONS										DefaultOptions() const = 0;

		/**
		 * Gets the name of the processor.
		 *
		 * \return Returns the name.
		 **/
		virtual CSecureWString												Name() const = 0;

		/**
		 * Gets the size of a code pointer.
		 *
		 * \return Returns the size, in bytes.
		 **/
		virtual uint32_t													PointerBytes() const = 0;

		/**
		 * Gets the registers shown in the Registers pane.
		 *
		 * \return Returns the registers.
		 **/
		virtual const std::vector<MX_REGISTER> &							Registers() const = 0;

		/**
		 * Gets the status flags, from the most significant.
		 *
		 * \return Returns the flags.
		 **/
		virtual const std::vector<MX_FLAG> &								StatusFlags() const = 0;

		/**
		 * Gets the name of a register of the decoder.
		 *
		 * \param _ui32Register The register ID of the decoder (MX_DIS_REGISTER::ui32Id).
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		virtual std::wstring												RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const = 0;

		/**
		 * Describes the form of an instruction (the addressing mode, or the operand and address sizes).
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns the description.
		 **/
		virtual CSecureWString												FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const = 0;

		/**
		 * Gets the vectors of the instruction set.
		 *
		 * \param _vVectors Receives the vectors.
		 **/
		virtual void														Vectors( std::vector<MX_VECTOR> &_vVectors ) const { _vVectors.clear(); }

		/**
		 * Gets what the analysis needs to know about the instruction set (how jump tables look).
		 *
		 * \return Returns the helper, or nullptr if the instruction set has none.
		 **/
		virtual const CDisasmAnalysis::CHelper *							AnalysisHelper() const { return nullptr; }

		/**
		 * Gets the translator of the instruction set into LS-code.
		 *
		 * \return Returns the lifter, or nullptr if the instruction set has none.
		 **/
		virtual const CLsLifter *											Lifter() const { return nullptr; }

		/**
		 * Gets the assembler of the instruction set.
		 *
		 * \return Returns the assembler, or nullptr if the instruction set has none.
		 **/
		virtual const CAssemblerBase *										Assembler() const { return nullptr; }

		/**
		 * Gets the widths of the columns of the listing.
		 *
		 * \return Returns the widths, in characters.
		 **/
		virtual MX_COLUMNS													ListingColumns() const { return MX_COLUMNS(); }

		/**
		 * Gets the directive that defines data of a size.
		 *
		 * \param _ui32Bytes The size (1, 2, 4, or 8).
		 * \return Returns the directive.
		 **/
		virtual CSecureWString												DataDirective( uint32_t _ui32Bytes ) const = 0;

		/**
		 * Gets the register that a register is part of, in lowercase, so that every use of a register can be found (for example rax for
		 *	eax, ax, al, and ah).  By default every register stands alone.
		 *
		 * \param _wsRegister The name of a register, in any case.
		 * \return Returns the name of the whole register, in lowercase.
		 **/
		virtual std::wstring												RegisterFamily( const std::wstring &_wsRegister ) const;

		/**
		 * Gives the decoder, formatter, and assembler the data a source has for a space (PICA200 operand descriptors).
		 *
		 * \param _dddData The data (copied).
		 **/
		virtual void														SetDecoderData( const MX_DIS_DECODER_DATA &/*_dddData*/ ) {}

		/**
		 * Makes the text of a run of one repeated byte.
		 *
		 * \param _ui64Count The number of bytes.
		 * \param _ui8Value The byte.
		 * \param _wsMnemonic Receives the directive.
		 * \param _wsOperands Receives the operands.
		 * \param _vTokens Receives the tokens of the operands.
		 **/
		virtual void														FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const = 0;

		/**
		 * Appends a hexadecimal number written the way the instruction set writes numbers ($1F, 1Fh, 0x1F).
		 *
		 * \param _wsDst The text to which to append.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 **/
		void																AppendNumber( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) const;

		/**
		 * Gets the index in Registers() of the register with a role.
		 *
		 * \param _ui8Role The MX_REGISTER_ROLES value.
		 * \return Returns the index, or UINT32_MAX.
		 **/
		uint32_t															RegisterWithRole( uint8_t _ui8Role ) const;

		/**
		 * Appends hexadecimal digits.
		 *
		 * \param _wsDst The text to which to append.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 **/
		static void															AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits );
	};

}	// namespace mx
