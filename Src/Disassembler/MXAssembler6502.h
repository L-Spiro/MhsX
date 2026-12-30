#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXDisasm6502.h"

#include <map>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssembler6502
	 * \brief The 6502 and 2A03 assembler, in MOS syntax: LDA #$10, STA $0200,X, LDA ($10),Y, JMP ($FFFC), ASL A.  Numbers are
	 *	decimal unless marked with $ (hexadecimal) or % (binary); * is the address of the instruction, and < and > take the low and high
	 *	bytes of a value.
	 *
	 * Like the x86 assembler, it learns the encodings from the decoder and keeps only results that the decoder reads back exactly as
	 *	written.  Zero-page forms are preferred unless the address is written with more than two hexadecimal digits ($0010).
	 **/
	class CAssembler6502 : public CAssemblerBase {
	public :
		CAssembler6502( uint32_t _ui32Architecture = MX_DA_2A03 );
		virtual ~CAssembler6502();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_6502 or MX_DA_2A03.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The syntax (MX_DIS_SYNTAX).
		 * \return Returns true for MX_DSY_NATIVE.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE; }

		/**
		 * Assembles one instruction.
		 *
		 * \param _wsText The instruction.
		 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) to assemble.
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Addresses of names, or nullptr.
		 * \param _vModels Receives the encodings, the preferred one first.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if at least one encoding was made.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Gets NOP instructions that fill a space.
		 *
		 * \param _sSize The number of bytes to fill.
		 * \param _dcContext Where and in which mode.
		 * \param _vBytes Receives the bytes (one EAh NOP per byte).
		 * \return Returns true.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const override;


	protected :
		// == Enumerations.
		/** Addressing modes as written. */
		enum MX_WRITTEN_MODES : uint8_t {
			MX_WM_NONE,																				/**< No operand. */
			MX_WM_ACCUMULATOR,																		/**< A. */
			MX_WM_IMMEDIATE,																		/**< #value. */
			MX_WM_ADDRESS,																			/**< address (zero page, absolute, or a branch destination). */
			MX_WM_ADDRESS_X,																		/**< address,X. */
			MX_WM_ADDRESS_Y,																		/**< address,Y. */
			MX_WM_INDIRECT,																			/**< (address). */
			MX_WM_INDIRECT_X,																		/**< (address,X). */
			MX_WM_INDIRECT_Y,																		/**< (address),Y. */
		};


		// == Types.
		/** A parsed line. */
		struct MX_LINE {
			MX_VALUE												vValue;				/**< The value of the operand. */
			std::wstring											wsMnemonic;			/**< The mnemonic in lower case. */
			uint32_t												ui32MnemonicStart = 0;	/**< The first character of the mnemonic. */
			uint32_t												ui32MnemonicEnd = 0;	/**< One past the mnemonic. */
			uint32_t												ui32OperandStart = 0;	/**< The first character of the operand. */
			uint32_t												ui32OperandEnd = 0;	/**< One past the operand. */
			uint8_t													ui8Mode = MX_WM_NONE;	/**< MX_WRITTEN_MODES. */
		};

		/** An encoding learned from the decoder. */
		struct MX_TEMPLATE {
			uint8_t													ui8Opcode = 0;		/**< The opcode. */
			uint8_t													ui8Size = 1;		/**< The length. */
			uint8_t													ui8Mode = MX_WM_NONE;	/**< MX_WRITTEN_MODES as the formatter writes it. */
			bool													bRelative = false;	/**< True for a branch with an 8-bit displacement. */
			bool													bAccumulator = false;	/**< True if the accumulator is the operand but is not written. */
		};

		/** The encodings of one instruction set. */
		struct MX_TABLES {
			std::vector<MX_TEMPLATE>								vTemplates;			/**< The encodings. */
			std::map<std::wstring, std::vector<uint32_t>>			mByName;			/**< Encodings by mnemonic. */
		};


		// == Members.
		/** The instruction set (MX_DA_6502 or MX_DA_2A03). */
		uint32_t													m_ui32Architecture;


		// == Functions.
		/**
		 * Gets the encodings, learning them on first use.
		 *
		 * \return Returns the tables.
		 **/
		const MX_TABLES &											Tables() const;

		/**
		 * Learns the encodings from the decoder.
		 *
		 * \param _ui32Architecture The instruction set.
		 * \param _tTables Receives the encodings.
		 **/
		static void													Learn( uint32_t _ui32Architecture, MX_TABLES &_tTables );

		/**
		 * Parses a line.
		 *
		 * \param _pParser The parser.
		 * \param _lLine Receives the line.
		 * \return Returns true if the line was parsed.
		 **/
		static bool													ParseLine( CParser &_pParser, MX_LINE &_lLine );

		/**
		 * Formats a decoded instruction and parses the text back.
		 *
		 * \param _diInstruction The instruction.
		 * \param _lLine Receives the line.
		 * \return Returns true if the text was parsed.
		 **/
		static bool													ReadBack( const MX_DIS_INSTRUCTION &_diInstruction, MX_LINE &_lLine );
	};

}	// namespace mx
