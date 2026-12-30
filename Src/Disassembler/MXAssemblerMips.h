#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXAssemblerPs2Vu.h"
#include "MXDisasmMips.h"

#include <map>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerMips
	 * \brief Assembles R5900 (Emotion Engine) and MIPS I (R3000A) instructions written in GNU as syntax.
	 *
	 * Description: The operations are learned from the decoder's tables, and every word is checked by decoding it.  The usual
	 *	pseudo-instructions are accepted (nop, move, li, la, b, bal, beqz, bnez, beqzl, bnezl, neg, negu, dneg, dnegu, not); li and la
	 *	with values that need more than 16 bits become LUI and ORI/ADDIU.  COP2 macro instructions (vadd.xyz and friends) are VU0
	 *	operations encoded by CAssemblerPs2Vu.
	 */
	class CAssemblerMips : public CAssemblerBase {
	public :
		CAssemblerMips( uint32_t _ui32Architecture = MX_DA_R5900 );
		virtual ~CAssemblerMips();


		// == Types.
		/** An operation that can be written. */
		struct MX_TEMPLATE {
			uint32_t												ui32Word = 0;		/**< The word with every operand field 0. */
			uint16_t												ui16Mnemonic = 0;	/**< CDisasmMips::MX_MNEMONICS. */
			uint8_t													ui8Form = 0;		/**< CDisasmMips::MX_FORMS. */
		};

		/** The operations by name. */
		struct MX_TABLES {
			std::map<std::wstring, std::vector<MX_TEMPLATE>>		mByName;			/**< Operations by lowercase name. */
		};

		/** One instruction of a sequence a line becomes. */
		struct MX_STEP {
			std::wstring											wsMnemonic;			/**< The mnemonic, lowercase. */
			std::vector<CAssemblerPs2Vu::MX_OPERAND>				vOperands;			/**< The operands. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_R5900 or MX_DA_MIPS_I.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native and GNU syntaxes.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_GNU; }

		/**
		 * Assembles a line.
		 *
		 * \param _wsText The line.
		 * \param _dcContext The context (the address).
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _vModels Receives the encodings, the preferred first.
		 * \param _daeError Receives the error.
		 * \return Returns true if the line was assembled.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Makes NOPs.
		 *
		 * \param _sSize The number of bytes.
		 * \param _dcContext The context.
		 * \param _vBytes Receives the bytes.
		 * \return Returns true.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const override;

		/**
		 * Gets the operations by name (learned once, on first use).
		 *
		 * \return Returns the tables.
		 **/
		const MX_TABLES &											Tables() const;


	protected :
		// == Members.
		/** The instruction set. */
		uint32_t													m_ui32Architecture;
		/** The decoder, which checks every word. */
		CDisasmMips													m_dmDecoder;


		// == Functions.
		/**
		 * Assembles one instruction.
		 *
		 * \param _sStep The instruction.
		 * \param _dcContext The context (the address).
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _ui32Word Receives the word.
		 * \param _daeError Receives the error.
		 * \return Returns true if the instruction was assembled.
		 **/
		bool														AssembleStep( const MX_STEP &_sStep, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions,
			const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Encodes the operands of an operation.
		 *
		 * \param _tTemplate The operation.
		 * \param _vOperands The operands.
		 * \param _dcContext The context (the address, for branches).
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _ui32Word Receives the word.
		 * \param _daeError Receives the error.
		 * \return Returns true if the operands fit the operation.
		 **/
		bool														Encode( const MX_TEMPLATE &_tTemplate, const std::vector<CAssemblerPs2Vu::MX_OPERAND> &_vOperands, const MX_DIS_CONTEXT &_dcContext,
			const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Expands a pseudo-instruction into the sequences it can become (the preferred first).
		 *
		 * \param _sStep The instruction as written.
		 * \param _dcContext The context.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _vSequences Receives the sequences (empty if the instruction is not a pseudo-instruction).
		 * \return Returns false if a pseudo-instruction's operands are wrong.
		 **/
		bool														Expand( const MX_STEP &_sStep, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols,
			std::vector<std::vector<MX_STEP>> &_vSequences ) const;

		/**
		 * Reads a general register (a0, $a0, $4, s8).
		 *
		 * \param _wsText The text, lowercase.
		 * \param _ui32Register Receives the number.
		 * \return Returns true if the text is a general register.
		 **/
		static bool													ParseGpr( const std::wstring &_wsText, uint32_t &_ui32Register );

		/**
		 * Reads a register written by name or as $n from a list of names.
		 *
		 * \param _wsText The text, lowercase.
		 * \param _vNames The names.
		 * \param _wsPrefix A prefix that may come before the number (f for $f12), or empty.
		 * \param _ui32Register Receives the number.
		 * \return Returns true if the text is one of the registers.
		 **/
		static bool													ParseNamed( const std::wstring &_wsText, const std::vector<CSecureWString> &_vNames, const std::wstring &_wsPrefix, uint32_t &_ui32Register );
	};

}	// namespace mx
