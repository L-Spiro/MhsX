#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXDisasmPs2Vu.h"

#include <map>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerPs2Vu
	 * \brief Assembles PlayStation 2 Vector Unit microcode (pairs of an upper and a lower instruction).
	 *
	 * Description: A line holds the upper instruction, then the lower one ("add.xyz vf1, vf2, vf3   iaddiu vi1, vi0, 5"; a | between
	 *	them also works).  A line with one operation fills the other half with its NOP.  [e], [m], [d], and [t] after the upper
	 *	mnemonic set the E, M, D, and T bits, and "loi 1.5" as the lower instruction loads I.  The operand parsing and encoding are
	 *	shared with the Emotion Engine assembler, whose COP2 macro instructions are VU0 operations.
	 */
	class CAssemblerPs2Vu : public CAssemblerBase {
	public :
		CAssemblerPs2Vu();
		virtual ~CAssemblerPs2Vu();


		// == Types.
		/** An operand as written. */
		struct MX_OPERAND {
			std::wstring											wsText;				/**< The text, lowercase, without surrounding spaces. */
			uint32_t												ui32Start = 0;		/**< The first character in the line. */
			uint32_t												ui32End = 0;		/**< One past the last character in the line. */
		};

		/** An operation that can be written. */
		struct MX_TEMPLATE {
			uint32_t												ui32Word = 0;		/**< The word with every operand field 0. */
			uint8_t													ui8Mnemonic = 0;	/**< CDisasmPs2Vu::MX_MNEMONICS. */
			uint8_t													ui8Form = 0;		/**< CDisasmPs2Vu::MX_FORMS. */
			bool													bUpper = false;		/**< True for an upper operation. */
		};

		/** The operations by name. */
		struct MX_TABLES {
			std::map<std::wstring, std::vector<MX_TEMPLATE>>		mMicro;				/**< Micro-mode operations (upper and lower) by name. */
			std::map<std::wstring, std::vector<MX_TEMPLATE>>		mMacro;				/**< COP2 macro operations by name (without the V). */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_PS2_VU.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_PS2_VU; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_GNU; }

		/**
		 * Assembles a line.
		 *
		 * \param _wsText The line.
		 * \param _dcContext The context (the address).
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _vModels Receives the encodings.
		 * \param _daeError Receives the error.
		 * \return Returns true if the line was assembled.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Makes NOP pairs.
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
		static const MX_TABLES &									Tables();

		/**
		 * Splits operands at commas outside parentheses.
		 *
		 * \param _wsLine The line.
		 * \param _sStart The first character of the operands.
		 * \param _sEnd One past the last character of the operands.
		 * \param _vOperands Receives the operands.
		 **/
		static void													SplitOperands( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, std::vector<MX_OPERAND> &_vOperands );

		/**
		 * Splits a mnemonic into its name and destination mask (add.xyz).
		 *
		 * \param _wsMnemonic The mnemonic, lowercase.
		 * \param _wsName Receives the name.
		 * \param _ui8Dest Receives the mask (bit 3: x through bit 0: w), or 0xFF if there is none.
		 * \return Returns false if the mask is not made of x, y, z, and w in order.
		 **/
		static bool													SplitDest( const std::wstring &_wsMnemonic, std::wstring &_wsName, uint8_t &_ui8Dest );

		/**
		 * Encodes the operands of a VU operation.
		 *
		 * \param _tTemplate The operation.
		 * \param _ui8Dest The destination mask (0xFF if none was written).
		 * \param _vOperands The operands.
		 * \param _wsLine The line (for expressions).
		 * \param _dcContext The context (the address, for branches).
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _pabOwner The assembler (for its parser).
		 * \param _ui32Word Receives the word.
		 * \param _daeError Receives the error.
		 * \return Returns true if the operands fit the operation.
		 **/
		static bool													EncodeOp( const MX_TEMPLATE &_tTemplate, uint8_t _ui8Dest, const std::vector<MX_OPERAND> &_vOperands, const std::wstring &_wsLine,
			const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols, const CAssemblerBase * _pabOwner, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError );

		/**
		 * Reads a VF register (vf1, $vf01, vf3x).
		 *
		 * \param _wsText The text, lowercase.
		 * \param _ui32Index Receives the number.
		 * \param _wsSuffix Receives the letters after the number.
		 * \return Returns true if the text is a VF register.
		 **/
		static bool													ParseVf( const std::wstring &_wsText, uint32_t &_ui32Index, std::wstring &_wsSuffix );

		/**
		 * Reads a VI or VU control register (vi1, $vi01, status, cmsar0, vi27).
		 *
		 * \param _wsText The text, lowercase.
		 * \param _ui32Index Receives the number (0-31; 16-31 are the control registers).
		 * \return Returns true if the text is a VI or control register.
		 **/
		static bool													ParseVi( const std::wstring &_wsText, uint32_t &_ui32Index );

		/**
		 * Reads a number or symbol.
		 *
		 * \param _wsText The text.
		 * \param _dcContext The context (the current address).
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _pabOwner The assembler.
		 * \param _i64Value Receives the value.
		 * \return Returns true if the text is an expression.
		 **/
		static bool													ParseNumber( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols, const CAssemblerBase * _pabOwner,
			int64_t &_i64Value );

		/**
		 * Removes a leading $ and spaces.
		 *
		 * \param _wsText The text.
		 * \return Returns the text without them.
		 **/
		static std::wstring											Bare( const std::wstring &_wsText );


	protected :
		// == Functions.
		/**
		 * Assembles one half of a pair.
		 *
		 * \param _wsLine The line.
		 * \param _sStart The first character of the half.
		 * \param _sEnd One past the last character of the half.
		 * \param _bUpper True for the upper half.
		 * \param _dcContext The context.
		 * \param _pdsSymbols Symbols, or nullptr.
		 * \param _ui32Word Receives the word.
		 * \param _ui32Flags Receives the E, M, D, and T bits written after an upper mnemonic, and CDisasmPs2Vu::MX_U_I for LOI.
		 * \param _daeError Receives the error.
		 * \return Returns true if the half was assembled.
		 **/
		bool														AssembleHalf( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, bool _bUpper, const MX_DIS_CONTEXT &_dcContext,
			const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, uint32_t &_ui32Flags, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Finds where the lower instruction of a line starts.
		 *
		 * \param _wsLine The line.
		 * \param _sAfterUpper The first character after the upper mnemonic.
		 * \return Returns the position of the lower mnemonic, or std::wstring::npos.
		 **/
		static size_t												FindLower( const std::wstring &_wsLine, size_t _sAfterUpper );
	};

}	// namespace mx
