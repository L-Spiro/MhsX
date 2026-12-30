#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmPs2Vu.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPs2VuFormatter
	 * \brief Formats PlayStation 2 Vector Unit microcode (and the VU0 operations of the Emotion Engine's COP2 macro mode).
	 *
	 * Description: Each line shows the upper instruction, then the lower instruction at a fixed column, in the syntax of Sony's
	 *	VU manual (ADDx.xyzw vf1, vf2, vf3x   IADDIU vi1, vi0, 5).
	 */
	class CDisasmPs2VuFormatter : public CDisasmFormatterBase {
	public :
		CDisasmPs2VuFormatter();
		virtual ~CDisasmPs2VuFormatter();


		// == Types.
		/** The decoded names. */
		struct MX_NAMES {
			std::vector<CSecureWString>								vMnemonics;			/**< Mnemonics by CDisasmPs2Vu::MX_MNEMONICS. */
			std::vector<CSecureWString>								vControl;			/**< Control registers 16-31. */
			CSecureWString											swsFields;			/**< The field letters (xyzw). */
			CSecureWString											swsVf;				/**< The VF prefix. */
			CSecureWString											swsVi;				/**< The VI prefix. */
			CSecureWString											swsAcc;				/**< The accumulator. */
			CSecureWString											swsQ;				/**< Q. */
			CSecureWString											swsI;				/**< I. */
			CSecureWString											swsR;				/**< R. */
			CSecureWString											swsP;				/**< P. */
			CSecureWString											swsPc;				/**< The microprogram counter. */
			CSecureWString											swsFlags;			/**< The upper-instruction flag letters (IEMDT). */
			CSecureWString											swsLowerNop;		/**< The lower NOP. */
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
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE; }

		/**
		 * Formats an instruction pair.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text.
		 * \return Returns true if the instruction was formatted.
		 **/
		virtual bool												Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const override;

		/**
		 * Gets the default options.
		 *
		 * \return Returns the options.
		 **/
		static MX_DIS_FORMAT_OPTIONS								DefaultOptions();

		/**
		 * Gets the decoded names (decoded once, on first use).
		 *
		 * \return Returns the names.
		 **/
		static const MX_NAMES &										Names();

		/**
		 * Gets the name of a VU register.
		 *
		 * \param _ui32Id The CDisasmPs2Vu::MX_REGISTERS ID.
		 * \param _i16Lane The selected field, or -1.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name (empty if the ID is not a VU register).
		 **/
		static std::wstring											RegisterName( uint32_t _ui32Id, int16_t _i16Lane, uint8_t _ui8Case );

		/**
		 * Gets the mnemonic of an operation, with its broadcast, Q, or I suffix and its destination mask.
		 *
		 * \param _ui32Word The word.
		 * \param _ui8Mnemonic The CDisasmPs2Vu::MX_MNEMONICS value.
		 * \param _ui8Form The CDisasmPs2Vu::MX_FORMS value.
		 * \param _bMacro True to add the V of macro mode.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the mnemonic.
		 **/
		static std::wstring											OperationName( uint32_t _ui32Word, uint8_t _ui8Mnemonic, uint8_t _ui8Form, bool _bMacro, uint8_t _ui8Case );

		/**
		 * Appends the operands of an operation.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Word The word.
		 * \param _ui8Mnemonic The CDisasmPs2Vu::MX_MNEMONICS value.
		 * \param _ui8Form The CDisasmPs2Vu::MX_FORMS value.
		 * \param _ui8First The index of the operation's first operand in _diInstruction.
		 * \param _ui8Count The number of the operation's operands.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text.
		 **/
		static void													AppendOperands( const MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Word, uint8_t _ui8Mnemonic, uint8_t _ui8Form,
			uint8_t _ui8First, uint8_t _ui8Count, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText );

		/**
		 * Appends a code address (a symbol if there is one).
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Bits The size of the address, in bits.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text.
		 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
		 * \param _ui8Operand The operand.
		 **/
		static void													AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand );


	protected :
		// == Functions.
		/**
		 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
		 *
		 * \param _swsNames The names.
		 * \param _vList The list.
		 **/
		static void													AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList );
	};

}	// namespace mx
