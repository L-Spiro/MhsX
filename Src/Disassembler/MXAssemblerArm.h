#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXDisasmArm.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerArm
	 * \brief Assembles ARM and Thumb instructions (ARMv4T, ARMv5TE, ARMv6K, and VFPv2) written in unified assembler language.
	 *
	 * Description: MX_DM_THUMB in MX_DIS_CONTEXT::ui32Mode selects Thumb.  Conditions and the S suffix may follow any mnemonic that
	 *	takes them (in either order), immediates take an optional #, and branch targets, ADR, and PC-relative loads take addresses or
	 *	names.  The usual aliases are accepted: PUSH and POP, NOP, ADR, NEG, LDMIA/LDMFD/STMFD, SWI, VPUSH/VPOP, and shifts written as
	 *	MOV with a shift.  When an immediate cannot be encoded the complementary operation is tried (MOV and MVN, ADD and SUB, CMP and
	 *	CMN, AND and BIC).  Every word is checked by decoding it.
	 */
	class CAssemblerArm : public CAssemblerBase {
	public :
		CAssemblerArm( uint32_t _ui32Model = CDisasmArm::MX_AM_ARMV6K );
		virtual ~CAssemblerArm();


		// == Enumerations.
		/** Kinds of operands. */
		enum MX_ARG_KINDS : uint8_t {
			MX_AK_REG,																				/**< A register (core, VFP, coprocessor, or status). */
			MX_AK_IMM,																				/**< An immediate (written with #). */
			MX_AK_VALUE,																			/**< A value written without # (an address, or a coprocessor opcode). */
			MX_AK_MEM,																				/**< A memory reference in brackets. */
			MX_AK_LIST,																				/**< A register list in braces. */
			MX_AK_SHIFT,																			/**< A shift (LSL #2, ASR R3, RRX). */
			MX_AK_WORD,																				/**< A keyword (an endianness, interrupt flags, or a coprocessor number). */
			MX_AK_OPTION,																			/**< A coprocessor option in braces ({5}). */
		};


		// == Types.
		/** An operand. */
		struct MX_ARG {
			std::wstring											wsWord;				/**< The keyword (MX_AK_WORD), lowercase. */
			int64_t													i64Value = 0;		/**< The value (MX_AK_IMM, MX_AK_VALUE, MX_AK_OPTION), the displacement (MX_AK_MEM), or the shift amount. */
			uint64_t												ui64List = 0;		/**< The registers (MX_AK_LIST), one bit each. */
			uint32_t												ui32Reg = MX_DV_NO_REGISTER;	/**< The register (MX_AK_REG), the base (MX_AK_MEM), the first register of the list's class (MX_AK_LIST), or the shift register. */
			uint32_t												ui32Index = MX_DV_NO_REGISTER;	/**< The index register (MX_AK_MEM). */
			uint32_t												ui32Mask = 0;		/**< The PSR field mask of CPSR_fc and the like (MX_AK_REG). */
			int16_t													i16Lane = -1;		/**< The lane of D0[1] (MX_AK_REG). */
			uint8_t													ui8Kind = MX_AK_REG;	/**< MX_ARG_KINDS. */
			uint8_t													ui8Shift = 0xFF;	/**< The shift type (0 LSL, 1 LSR, 2 ASR, 3 ROR, 4 RRX), or 0xFF for none. */
			bool													bWriteback = false;	/**< ! follows. */
			bool													bPost = false;		/**< The memory reference is post-indexed ([Rn], offset). */
			bool													bSubtract = false;	/**< The index register or displacement is subtracted. */
			bool													bUser = false;		/**< ^ follows the register list. */
			bool													bHash = false;		/**< The value was written with #. */
			bool													bFloat = false;		/**< The immediate is the floating-point zero (#0.0). */
			bool													bSymbol = false;	/**< The value used a symbol or the current address. */
			size_t													sStart = 0;			/**< The first character. */
			size_t													sEnd = 0;			/**< One past the last character. */
		};

		/** A candidate encoding. */
		struct MX_CANDIDATE {
			uint8_t													ui8Bytes[4] = {};	/**< The bytes. */
			uint8_t													ui8Size = 0;		/**< The number of bytes. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_ARM_A32.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_ARM_A32; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native (UAL) and GNU syntaxes.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_GNU; }

		/**
		 * Assembles one instruction.
		 *
		 * \param _wsText The instruction.
		 * \param _dcContext The context (the address, and MX_DM_THUMB for Thumb).
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _vModels Receives the encodings, the preferred first.
		 * \param _daeError Receives the error.
		 * \return Returns true if the instruction was assembled.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Gets the bytes of instructions that do nothing (MOV R0, R0 in ARM, MOV R8, R8 in Thumb).
		 *
		 * \param _sSize The number of bytes.
		 * \param _dcContext The context.
		 * \param _vBytes Receives the bytes.
		 * \return Returns true if the space can be filled exactly.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const override;

		/**
		 * Reads a register name.
		 *
		 * \param _wsLower The name, lowercase.
		 * \param _ui32Reg Receives the CDisasmArm::MX_REGISTERS ID.
		 * \param _ui32Mask Receives the PSR field mask of CPSR_fc and the like.
		 * \return Returns true if the name is a register.
		 **/
		static bool													ParseRegister( const std::wstring &_wsLower, uint32_t &_ui32Reg, uint32_t &_ui32Mask );


	protected :
		// == Members.
		/** The model. */
		uint32_t													m_ui32Model;
		/** The decoder that checks the words. */
		CDisasmArm													m_daDecoder;


		// == Functions.
		/**
		 * Reads the operands.
		 *
		 * \param _pParser The parser, at the first operand.
		 * \param _vArgs Receives the operands.
		 * \return Returns true if the operands were read.
		 **/
		bool														ParseArgs( CParser &_pParser, std::vector<MX_ARG> &_vArgs ) const;

		/**
		 * Reads one operand.
		 *
		 * \param _pParser The parser.
		 * \param _aArg Receives the operand.
		 * \return Returns true if the operand was read.
		 **/
		bool														ParseArg( CParser &_pParser, MX_ARG &_aArg ) const;

		/**
		 * Encodes an ARM instruction.
		 *
		 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
		 * \param _bS True if the S suffix was written.
		 * \param _ui32Cond The condition (14 for always).
		 * \param _vTypes The data types written (.f32 and the like), lowercase without the dot.
		 * \param _vArgs The operands.
		 * \param _ui64Address The address.
		 * \param _vOut Receives the candidate encodings.
		 * \param _daeError Receives the error.
		 * \return Returns true if at least one encoding was made.
		 **/
		bool														EncodeArm( uint16_t _ui16Mnemonic, bool _bS, uint32_t _ui32Cond, const std::vector<std::wstring> &_vTypes, const std::vector<MX_ARG> &_vArgs,
			uint64_t _ui64Address, std::vector<MX_CANDIDATE> &_vOut, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Encodes a VFP instruction.
		 *
		 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
		 * \param _ui32Cond The condition.
		 * \param _vTypes The data types written.
		 * \param _vArgs The operands.
		 * \param _ui64Address The address.
		 * \param _ui32Word Receives the word.
		 * \param _daeError Receives the error.
		 * \return Returns true if the instruction was encoded.
		 **/
		bool														EncodeVfp( uint16_t _ui16Mnemonic, uint32_t _ui32Cond, const std::vector<std::wstring> &_vTypes, const std::vector<MX_ARG> &_vArgs,
			uint64_t _ui64Address, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Encodes a Thumb instruction.
		 *
		 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
		 * \param _bS True if the S suffix was written.
		 * \param _ui32Cond The condition (14 for always; only B takes one).
		 * \param _vArgs The operands.
		 * \param _ui64Address The address.
		 * \param _vOut Receives the candidate encodings.
		 * \param _daeError Receives the error.
		 * \return Returns true if at least one encoding was made.
		 **/
		bool														EncodeThumb( uint16_t _ui16Mnemonic, bool _bS, uint32_t _ui32Cond, const std::vector<MX_ARG> &_vArgs,
			uint64_t _ui64Address, std::vector<MX_CANDIDATE> &_vOut, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Finds the rotation encoding of an ARM modified immediate.
		 *
		 * \param _ui32Value The value.
		 * \param _ui32Imm12 Receives the 12 bits.
		 * \return Returns true if the value can be encoded.
		 **/
		static bool													EncodeImmediate( uint32_t _ui32Value, uint32_t &_ui32Imm12 );

		/**
		 * Splits a mnemonic into the operation, the S suffix, the condition, and data types.
		 *
		 * \param _wsLower The mnemonic, lowercase.
		 * \param _vSplits Receives the readings (operation, S, condition) that fit.
		 * \param _vTypes Receives the data types.
		 **/
		static void													SplitMnemonic( const std::wstring &_wsLower, std::vector<std::pair<uint16_t, uint32_t>> &_vSplits, std::vector<std::wstring> &_vTypes );
	};

}	// namespace mx
