#pragma once

#include "../MXMhsX.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasm6502
	 * \brief Decodes the NMOS 6502 family: the MOS 6502 (with decimal mode) and the Ricoh 2A03/2A07 (without it), including every
	 *	undocumented opcode.
	 *
	 * MX_DIS_INSTRUCTION::ui32Mnemonic holds an MX_MNEMONICS value and MX_DIS_INSTRUCTION::ui32Form an MX_ADDRESSING_MODES value.
	 *	Register IDs (MX_DIS_REGISTER::ui32Id) are MX_REGISTERS values.
	 **/
	class CDisasm6502 : public CDisassemblerBase {
	public :
		CDisasm6502( uint32_t _ui32Architecture = MX_DA_2A03 );
		virtual ~CDisasm6502();


		// == Enumerations.
		/** Mnemonics (in the order of the formatter's name table). */
		enum MX_MNEMONICS : uint8_t {
			MX_M_ADC, MX_M_AND, MX_M_ASL, MX_M_BCC, MX_M_BCS, MX_M_BEQ, MX_M_BIT, MX_M_BMI,
			MX_M_BNE, MX_M_BPL, MX_M_BRK, MX_M_BVC, MX_M_BVS, MX_M_CLC, MX_M_CLD, MX_M_CLI,
			MX_M_CLV, MX_M_CMP, MX_M_CPX, MX_M_CPY, MX_M_DEC, MX_M_DEX, MX_M_DEY, MX_M_EOR,
			MX_M_INC, MX_M_INX, MX_M_INY, MX_M_JMP, MX_M_JSR, MX_M_LDA, MX_M_LDX, MX_M_LDY,
			MX_M_LSR, MX_M_NOP, MX_M_ORA, MX_M_PHA, MX_M_PHP, MX_M_PLA, MX_M_PLP, MX_M_ROL,
			MX_M_ROR, MX_M_RTI, MX_M_RTS, MX_M_SBC, MX_M_SEC, MX_M_SED, MX_M_SEI, MX_M_STA,
			MX_M_STX, MX_M_STY, MX_M_TAX, MX_M_TAY, MX_M_TSX, MX_M_TXA, MX_M_TXS, MX_M_TYA,
			MX_M_ALR, MX_M_ANC, MX_M_ARR, MX_M_AXS, MX_M_DCP, MX_M_ISC, MX_M_JAM, MX_M_LAS,
			MX_M_LAX, MX_M_RLA, MX_M_RRA, MX_M_SAX, MX_M_SHA, MX_M_SHX, MX_M_SHY, MX_M_SLO,
			MX_M_SRE, MX_M_TAS, MX_M_XAA,
			MX_M_TOTAL,																				/**< The number of mnemonics. */
		};

		/** Addressing modes. */
		enum MX_ADDRESSING_MODES : uint8_t {
			MX_A_IMP,																		/**< Implied. */
			MX_A_ACC,																		/**< Accumulator. */
			MX_A_IMM,																		/**< Immediate (#$nn). */
			MX_A_ZP,																		/**< Zero page ($nn). */
			MX_A_ZPX,																		/**< Zero page indexed by X ($nn,X). */
			MX_A_ZPY,																		/**< Zero page indexed by Y ($nn,Y). */
			MX_A_ABS,																		/**< Absolute ($nnnn). */
			MX_A_ABX,																		/**< Absolute indexed by X ($nnnn,X). */
			MX_A_ABY,																		/**< Absolute indexed by Y ($nnnn,Y). */
			MX_A_IND,																		/**< Indirect (($nnnn)), JMP only. */
			MX_A_IZX,																		/**< Indexed indirect (($nn,X)). */
			MX_A_IZY,																		/**< Indirect indexed (($nn),Y). */
			MX_A_REL,																		/**< Relative (branches). */
			MX_A_TOTAL,																				/**< The number of addressing modes. */
		};

		/** Registers (MX_DIS_REGISTER::ui32Id). */
		enum MX_REGISTERS : uint8_t {
			MX_R_A,																			/**< The accumulator. */
			MX_R_X,																			/**< Index register X. */
			MX_R_Y,																			/**< Index register Y. */
			MX_R_S,																			/**< The stack pointer. */
			MX_R_P,																			/**< The status register. */
			MX_R_PC,																		/**< The program counter. */
			MX_R_TOTAL,																				/**< The number of registers. */
		};

		/** Bits of the status register. */
		enum MX_STATUS_BITS : uint8_t {
			MX_P_C														= 0x01,				/**< Carry. */
			MX_P_Z														= 0x02,				/**< Zero. */
			MX_P_I														= 0x04,				/**< Interrupt disable. */
			MX_P_D														= 0x08,				/**< Decimal. */
			MX_P_B														= 0x10,				/**< Break (only in pushed copies). */
			MX_P_V														= 0x40,				/**< Overflow. */
			MX_P_N														= 0x80,				/**< Negative. */
			MX_P_ALL													= MX_P_C | MX_P_Z | MX_P_I | MX_P_D | MX_P_V | MX_P_N,	/**< Every real flag. */
		};

		/** The interrupt vectors. */
		enum MX_VECTORS : uint16_t {
			MX_V_NMI													= 0xFFFA,			/**< The non-maskable interrupt vector. */
			MX_V_RESET													= 0xFFFC,			/**< The reset vector. */
			MX_V_IRQ													= 0xFFFE,			/**< The interrupt (and BRK) vector. */
		};


		// == Types.
		/** One opcode. */
		struct MX_OPCODE {
			uint8_t														ui8Mnemonic;		/**< MX_MNEMONICS. */
			uint8_t														ui8Mode;			/**< MX_ADDRESSING_MODES. */
			uint8_t														ui8Cycles;			/**< Cycles, without penalties. */
			uint8_t														ui8Flags;			/**< MX_OPCODE_FLAGS. */
		};

		/** Features of opcodes (MX_OPCODE::ui8Flags). */
		enum MX_OPCODE_FLAGS : uint8_t {
			MX_OF_PAGE													= 0x01,				/**< One more cycle when indexing crosses a page. */
			MX_OF_UNDOCUMENTED											= 0x02,				/**< Undocumented. */
			MX_OF_UNSTABLE												= 0x04,				/**< Undocumented, with results that differ between chips. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_6502 or MX_DA_2A03.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Decodes one instruction.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where and how to decode.
		 * \param _ui8Level How much to work out (MX_DIS_DECODE_LEVEL).
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		virtual bool												Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Determines whether bytes are padding (a run of NOP ($EA) leading up to an alignment).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where the bytes are.
		 * \param _ui32Align The alignment the padding leads up to (a power of 2), or 0.
		 * \return Returns 1 if the first byte is padding, otherwise 0.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Gets the size of an addressing mode.
		 *
		 * \param _ui8Mode The MX_ADDRESSING_MODES value.
		 * \return Returns the size of instructions using the mode, in bytes.
		 **/
		static uint8_t												ModeSize( uint8_t _ui8Mode );

		/**
		 * Gets an opcode.
		 *
		 * \param _ui8Opcode The opcode byte.
		 * \return Returns the description of the opcode.
		 **/
		static const MX_OPCODE &									Opcode( uint8_t _ui8Opcode ) { return m_oOpcodes[_ui8Opcode]; }

		/**
		 * Makes the description of a register.
		 *
		 * \param _ui8Register The MX_REGISTERS value.
		 * \return Returns the register.
		 **/
		static MX_DIS_REGISTER										Register( uint8_t _ui8Register );

		/**
		 * Converts status bits to MX_DIS_STATUS_FLAGS.
		 *
		 * \param _ui8Bits The MX_STATUS_BITS.
		 * \return Returns the MX_DIS_STATUS_FLAGS.
		 **/
		static uint64_t												StatusToFlags( uint8_t _ui8Bits );


	protected :
		// == Types.
		/** What a mnemonic does. */
		struct MX_SEMANTICS {
			uint64_t													ui64Groups;			/**< MX_DIS_GROUPS. */
			uint8_t														ui8FlagsRead;		/**< MX_STATUS_BITS read. */
			uint8_t														ui8FlagsWritten;	/**< MX_STATUS_BITS written. */
			uint8_t														ui8FlagsSet;		/**< MX_STATUS_BITS set. */
			uint8_t														ui8FlagsCleared;	/**< MX_STATUS_BITS cleared. */
			uint8_t														ui8RegsRead;		/**< One bit per MX_REGISTERS value read. */
			uint8_t														ui8RegsWritten;		/**< One bit per MX_REGISTERS value written. */
			uint8_t														ui8Memory;			/**< MX_MEMORY_ACCESS. */
			uint8_t														ui8Flow;			/**< MX_DIS_FLOW. */
			uint8_t														ui8Condition;		/**< MX_DIS_CONDITION. */
			int8_t														i8Stack;			/**< The change of the stack pointer. */
		};

		/** How a mnemonic accesses its memory operand. */
		enum MX_MEMORY_ACCESS : uint8_t {
			MX_MA_NONE,																		/**< No access. */
			MX_MA_READ,																		/**< Read. */
			MX_MA_WRITE,																	/**< Written. */
			MX_MA_RMW,																		/**< Read, modified, and written. */
		};


		// == Members.
		/** The instruction set. */
		uint32_t													m_ui32Architecture;
		/** The opcodes. */
		static const MX_OPCODE										m_oOpcodes[256];
		/** What each mnemonic does. */
		static const MX_SEMANTICS									m_sSemantics[MX_M_TOTAL];
	};

}	// namespace mx
