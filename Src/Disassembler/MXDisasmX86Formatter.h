#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmX86.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmX86Formatter
	 * \brief Makes text of x86 instructions in Intel (MASM) syntax.
	 **/
	class CDisasmX86Formatter : public CDisasmFormatterBase {
	public :
		CDisasmX86Formatter( uint32_t _ui32Architecture = MX_DA_X86_64 );
		virtual ~CDisasmX86Formatter();


		// == Enumerations.
		/** Keywords. */
		enum MX_KEYWORDS : uint32_t {
			MX_K_BYTE,																				/**< BYTE. */
			MX_K_WORD,																				/**< WORD. */
			MX_K_DWORD,																				/**< DWORD. */
			MX_K_FWORD,																				/**< FWORD. */
			MX_K_QWORD,																				/**< QWORD. */
			MX_K_TBYTE,																				/**< TBYTE. */
			MX_K_XMMWORD,																			/**< XMMWORD. */
			MX_K_PTR,																				/**< PTR. */
			MX_K_LOCK,																				/**< LOCK. */
			MX_K_REP,																				/**< REP. */
			MX_K_REPE,																				/**< REPE. */
			MX_K_REPNE,																				/**< REPNE. */
			MX_K_SHORT,																				/**< SHORT. */
			MX_K_NEAR,																				/**< NEAR. */
			MX_K_FAR,																				/**< FAR. */
			MX_K_ST,																				/**< ST. */
			MX_K_NOTRACK,																			/**< NOTRACK. */
			MX_K_XACQUIRE,																			/**< XACQUIRE. */
			MX_K_XRELEASE,																			/**< XRELEASE. */
			MX_K_BND,																				/**< BND. */
			MX_K_OFFSET,																			/**< OFFSET. */
			MX_K_YMMWORD,																			/**< YMMWORD. */
			MX_K_ZMMWORD,																			/**< ZMMWORD. */
			MX_K_MMWORD,																			/**< MMWORD. */
			MX_K_BCST,																				/**< BCST (an EVEX broadcast). */
			MX_K_Z,																					/**< Z (EVEX zeroing). */
			MX_K_SAE,																				/**< SAE (EVEX exception suppression). */
			MX_K_RN_SAE,																			/**< RN-SAE (round to nearest). */
			MX_K_RD_SAE,																			/**< RD-SAE (round down). */
			MX_K_RU_SAE,																			/**< RU-SAE (round up). */
			MX_K_RZ_SAE,																			/**< RZ-SAE (round toward zero). */
			MX_K_TOTAL,																				/**< The number of keywords. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64.
		 **/
		virtual uint32_t													Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for MX_DSY_NATIVE and MX_DSY_INTEL_MASM.
		 **/
		virtual bool														SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_INTEL_MASM; }

		/**
		 * Formats an instruction.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text, dump, and tokens.
		 * \return Returns true if the instruction was formatted.
		 **/
		virtual bool														Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const override;

		/**
		 * Gets the name of a mnemonic.
		 *
		 * \param _ui32Mnemonic The CDisasmX86::MX_MNEMONICS value.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		static std::wstring													MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case );

		/**
		 * Gets the name of a register.
		 *
		 * \param _ui32Register The CDisasmX86::MX_REGISTERS ID.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		static std::wstring													RegisterName( uint32_t _ui32Register, uint8_t _ui8Case );

		/**
		 * Gets a keyword.
		 *
		 * \param _ui32Keyword The MX_KEYWORDS value.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the keyword.
		 **/
		static std::wstring													Keyword( uint32_t _ui32Keyword, uint8_t _ui8Case );

		/**
		 * Gets the default options for x86 code (MASM syntax).
		 *
		 * \return Returns the options.
		 **/
		static MX_DIS_FORMAT_OPTIONS										DefaultOptions();


	protected :
		// == Members.
		/** The instruction set. */
		uint32_t															m_ui32Architecture;


		// == Types.
		/** The decoded names. */
		struct MX_NAMES {
			std::vector<CSecureWString>										vMnemonics;										/**< The names of the mnemonics, by CDisasmX86::MX_MNEMONICS. */
			std::vector<CSecureWString>										vRegisters;										/**< The names of the registers, by CDisasmX86::MX_REGISTERS. */
			std::vector<CSecureWString>										vKeywords;										/**< Keywords (MX_KEYWORDS). */
			std::vector<CSecureWString>										vFloatPredicates;								/**< The predicates of CMPPS and its kin (EQ, LT, ... TRUE_US). */
			std::vector<CSecureWString>										vIntPredicates;									/**< The predicates of VPCMP (EQ, LT, LE, FALSE, NEQ, NLT, NLE, TRUE). */
			std::vector<CSecureWString>										vXopPredicates;									/**< The predicates of VPCOM (LT, LE, GT, GE, EQ, NEQ, FALSE, TRUE). */
			std::vector<CSecureWString>										vClmulForms;									/**< The forms of PCLMULQDQ (LQLQ, HQLQ, LQHQ, HQHQ). */
		};


		// == Functions.
		/**
		 * Gets the decoded names (decoded once, on first use).
		 *
		 * \return Returns the names.
		 **/
		static const MX_NAMES &												Names();

		/**
		 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
		 *
		 * \param _swsNames The names.
		 * \param _vList The list.
		 **/
		static void															AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList );

		/**
		 * Formats one explicit operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Index The index of the operand.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _ui8Highlight The highlight of the instruction.
		 * \param _dtText Receives the text and tokens.
		 **/
		void																FormatOperand( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			uint8_t _ui8Highlight, MX_DIS_TEXT &_dtText ) const;

		/**
		 * Formats a memory operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Index The index of the operand.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text and tokens.
		 **/
		void																FormatMemory( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_TEXT &_dtText ) const;

		/**
		 * Determines whether a memory operand needs a size keyword.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Index The index of the operand.
		 * \param _dfoOptions The options.
		 * \return Returns true if the size keyword is shown.
		 **/
		static bool															ShowSize( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions );

		/**
		 * Appends a code address, as a symbol if there is one.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Bits The size of addresses.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text and tokens.
		 * \param _ui8Highlight The highlight.
		 * \param _ui8Operand The operand.
		 **/
		static void															AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand );

		/**
		 * Appends a symbol and an offset from it.
		 *
		 * \param _swsSymbol The symbol.
		 * \param _i64Offset The offset.
		 * \param _dfoOptions The options.
		 * \param _dtText Receives the text and tokens.
		 * \param _ui8Operand The operand.
		 **/
		static void															AppendSymbol( const CSecureWString &_swsSymbol, int64_t _i64Offset, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, MX_DIS_TEXT &_dtText, uint8_t _ui8Operand );

		/**
		 * Gets the letter added to a mnemonic whose operand or address size is not otherwise visible and is not the default (PUSHW, RETFQ, LOOPD).
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns W, D, Q, or 0.
		 **/
		static wchar_t														SizeSuffix( const MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets the pseudo-instruction name of a comparison whose predicate is an immediate (CMPEQPS for CMPPS with 0, VPCMPLTD for VPCMPD with
		 *	1, PCLMULHQLQDQ for PCLMULQDQ with 1).
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \param _wsName Receives the name.
		 * \return Returns true if the instruction has a pseudo-instruction name (its last explicit operand is then not written).
		 **/
		static bool															PseudoName( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Case, std::wstring &_wsName );

		/**
		 * Appends the EVEX decorators of an operand ({k1}, {z}).
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Index The index of the operand.
		 * \param _dfoOptions The options.
		 * \param _dtText Receives the text and tokens.
		 **/
		static void															AppendDecorators( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, MX_DIS_TEXT &_dtText );

		/**
		 * Determines whether an instruction is a near branch that a BND prefix applies to.
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns true for near CALL, RET, JMP (but not JMP SHORT), and Jcc.
		 **/
		static bool															BndCapable( const MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets the size of the code addresses an instruction can reach (its operand size outside 64-bit mode).
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns 16, 32, or 64.
		 **/
		static uint32_t														AddressBits( const MX_DIS_INSTRUCTION &_diInstruction );
	};

}	// namespace mx
