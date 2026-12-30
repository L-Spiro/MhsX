#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXDisasmPica200.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerPica200
	 * \brief Assembles PICA200 shader instructions written in the syntax of the picasso assembler.
	 *
	 * Description: Operands are written as picasso writes them (-r0.wzyx, c10[a0.x], name[aL+2], o1.xy, !cmp.x && cmp.y, !b0), and
	 *	the names a shader binary gives registers can be used once the program's data is set.  The operand descriptor of an
	 *	arithmetic instruction is looked up in the program's table by the mask, swizzles, and negations it needs (a binary cannot
	 *	grow its table here); a trailing "desc N" names one directly.  DPH, DST, SGE, SLT, and MAD choose their inverted forms when
	 *	a uniform is the second (MAD: third) source, and FOR is accepted for LOOP.  CALL, CALLC, and CALLU take the number of
	 *	instructions to run after the destination; IFC and IFU take the ELSE and end addresses; LOOP takes the last instruction of
	 *	its body.  Every word is checked by decoding it.
	 */
	class CAssemblerPica200 : public CAssemblerBase {
	public :
		CAssemblerPica200();
		virtual ~CAssemblerPica200();


		// == Enumerations.
		/** Kinds of operands. */
		enum MX_ARG_KINDS : uint8_t {
			MX_AK_VECTOR,																			/**< A vector register (v, r, c, or o) with its swizzle or mask. */
			MX_AK_ADDRESS_REG,																		/**< a0.x, a0.y, or a0.xy (MOVA). */
			MX_AK_BOOL,																				/**< A Boolean uniform, possibly inverted. */
			MX_AK_INT,																				/**< An integer uniform. */
			MX_AK_CONDITION,																		/**< A condition on cmp.x and cmp.y. */
			MX_AK_WORD,																				/**< A keyword (a comparison or SETEMIT flags). */
			MX_AK_DESC,																				/**< desc N. */
			MX_AK_VALUE,																			/**< A number or an address. */
		};


		// == Types.
		/** An operand. */
		struct MX_ARG {
			std::wstring											wsText;				/**< The text, lowercase. */
			int64_t													i64Value = 0;		/**< The value (MX_AK_VALUE, MX_AK_DESC), the comparison (MX_AK_WORD), or the SETEMIT flags. */
			uint32_t												ui32Reg = MX_DV_NO_REGISTER;	/**< The register ID (MX_AK_VECTOR, MX_AK_BOOL, MX_AK_INT). */
			uint32_t												ui32Index = 0;		/**< The relative-addressing field (0 none, 1 a0.x, 2 a0.y, 3 aL). */
			uint32_t												ui32Condition = 0;	/**< The condition (MX_AK_CONDITION): bit 3 REFX, bit 2 REFY, bits 1-0 the operator. */
			uint32_t												ui32Start = 0;		/**< The first character. */
			uint32_t												ui32Length = 0;		/**< The number of characters. */
			uint8_t													ui8Swizzle = CDisasmPica200::MX_SB_IDENTITY;	/**< The swizzle (sources). */
			uint8_t													ui8Mask = 0xF;		/**< The mask (destinations and MOVA). */
			uint8_t													ui8Kind = MX_AK_VALUE;	/**< MX_ARG_KINDS. */
			bool													bNegate = false;	/**< - or ! precedes it. */
			bool													bSuffix = false;	/**< A swizzle or mask was written. */
			bool													bComparison = false;	/**< MX_AK_WORD names a comparison (else SETEMIT flags). */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_PICA200.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_PICA200; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE; }

		/**
		 * Assembles one instruction.
		 *
		 * \param _wsText The instruction.
		 * \param _dcContext The context (the address).
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _vModels Receives the encodings (the preferred one first).
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if the instruction was assembled.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Makes padding (NOP words).
		 *
		 * \param _sSize The number of bytes (a multiple of 4).
		 * \param _dcContext The context.
		 * \param _vBytes Receives the bytes.
		 * \return Returns true if the padding was made.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const override;

		/**
		 * Sets the data of the program (operand descriptors and register names), or nullptr.  The data must outlive the assembler or be replaced.
		 *
		 * \param _pdddData The data.
		 **/
		void														SetData( const MX_DIS_DECODER_DATA * _pdddData ) {
			m_pdddData = _pdddData;
			m_dpDecoder.SetData( _pdddData );
		}


	protected :
		// == Members.
		/** The program's data, or nullptr. */
		const MX_DIS_DECODER_DATA *									m_pdddData = nullptr;
		/** The decoder that checks the words. */
		CDisasmPica200												m_dpDecoder;


		// == Functions.
		/**
		 * Reads one operand.
		 *
		 * \param _wsLine The line.
		 * \param _sStart The first character of the operand.
		 * \param _sEnd One past the last character of the operand.
		 * \param _dcContext The context.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _aArg Receives the operand.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if the operand was read.
		 **/
		bool														ParseArg( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols,
			MX_ARG &_aArg, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Reads a vector register, its index, and its swizzle or mask.
		 *
		 * \param _wsText The operand, lowercase, without a leading minus sign.
		 * \param _wsOriginal The operand as written (for names), without a leading minus sign.
		 * \param _ui64Address The address of the instruction (names apply to ranges of code).
		 * \param _aArg Receives the register.
		 * \return Returns true if the text is a vector register.
		 **/
		bool														ParseVector( const std::wstring &_wsText, const std::wstring &_wsOriginal, uint64_t _ui64Address, MX_ARG &_aArg ) const;

		/**
		 * Reads a condition on cmp.x and cmp.y.
		 *
		 * \param _wsText The operand, lowercase, without spaces.
		 * \param _ui32Condition Receives the condition.
		 * \return Returns true if the text is a condition.
		 **/
		static bool													ParseCondition( const std::wstring &_wsText, uint32_t &_ui32Condition );

		/**
		 * Finds an operand descriptor that does what an instruction needs (bits the operation ignores may differ).
		 *
		 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS value.
		 * \param _dDescriptor The fields.
		 * \param _ui32Limit The number of descriptors the instruction can name.
		 * \param _ui32Index Receives the index.
		 * \return Returns true if a descriptor was found.
		 **/
		bool														FindDescriptor( uint8_t _ui8Mnemonic, const CDisasmPica200::MX_DESCRIPTOR &_dDescriptor, uint32_t _ui32Limit, uint32_t &_ui32Index ) const;

		/**
		 * Encodes one instruction.
		 *
		 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS.
		 * \param _vArgs The operands.
		 * \param _ui32Word Receives the word.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if the instruction was encoded.
		 **/
		bool														Encode( uint8_t _ui8Mnemonic, const std::vector<MX_ARG> &_vArgs, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Gets the opcode (bits 31-26) of a mnemonic.
		 *
		 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS.
		 * \return Returns the opcode, or 0xFF.
		 **/
		static uint32_t												Opcode( uint8_t _ui8Mnemonic );
	};

}	// namespace mx
