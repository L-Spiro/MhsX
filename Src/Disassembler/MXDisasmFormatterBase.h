#pragma once

#include "../MXMhsX.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmTypes.h"

#include <string>


namespace mx {

	/**
	 * Class CDisasmFormatterBase
	 * \brief The base of classes that turn decoded instructions into text in one or more assembly syntaxes and styles.  Each instance is
	 *	independent and Format() keeps no state, so one instance can format on many threads.
	 **/
	class CDisasmFormatterBase {
	public :
		CDisasmFormatterBase();
		virtual ~CDisasmFormatterBase();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns an MX_DIS_ARCHITECTURE value.
		 **/
		virtual uint32_t											Architecture() const = 0;

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The syntax (MX_DIS_SYNTAX).
		 * \return Returns true if Format() can write the syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const = 0;

		/**
		 * Formats an instruction (the text parts of OllyDbg Disasm()).
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text, dump, comment, and tokens.
		 * \return Returns true if the instruction was formatted.
		 **/
		virtual bool												Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const = 0;

		/**
		 * Formats the hexadecimal dump of an instruction (OllyDbg dump).
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options (MX_DFO_DUMP_SPACES, MX_DFO_DUMP_FIELDS, ui8HexCase, ui8MaxDumpBytes).
		 * \param _wsDump Receives the dump.
		 **/
		virtual void												FormatDump( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsDump ) const;

		/**
		 * Appends a number in the radix and style of the options.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Bits The size of the value, in bits (for padding and for signed values).
		 * \param _bSigned True if the value is signed (values from MX_DIS_FORMAT_OPTIONS::i32NegativeLimit to -1 are shown as negative).
		 * \param _bImmediate True if the value is an immediate (for MX_DHS_HASH_DOLLAR).
		 * \param _dfoOptions The options.
		 * \param _wsText The string to which to append.
		 **/
		static void													FormatNumber( uint64_t _ui64Value, uint32_t _ui32Bits, bool _bSigned, bool _bImmediate, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsText );

		/**
		 * Appends the digits of a number in a radix, without marks.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Radix The radix (2 to 16).
		 * \param _ui32MinDigits The fewest digits.
		 * \param _bUpper True for upper-case letters.
		 * \param _wcSeparator The separator between groups of digits, or 0 for none.
		 * \param _ui32Group The digits per group.
		 * \param _wsText The string to which to append.
		 **/
		static void													AppendDigits( uint64_t _ui64Value, uint32_t _ui32Radix, uint32_t _ui32MinDigits, bool _bUpper, wchar_t _wcSeparator, uint32_t _ui32Group, std::wstring &_wsText );

		/**
		 * Appends a single-precision float (OllyDbg Printfloat4()).
		 *
		 * \param _fValue The value.
		 * \param _wsText The string to which to append.
		 **/
		static void													FormatFloat( float _fValue, std::wstring &_wsText );

		/**
		 * Appends a double-precision float (OllyDbg Printfloat8()).
		 *
		 * \param _dValue The value.
		 * \param _wsText The string to which to append.
		 **/
		static void													FormatFloat( double _dValue, std::wstring &_wsText );

		/**
		 * Appends an x87 80-bit extended float (OllyDbg Printfloat10()).  The value is shown with double precision.
		 *
		 * \param _pui8Bytes The 10 bytes of the value, little-endian.
		 * \param _wsText The string to which to append.
		 **/
		static void													FormatFloat80( const uint8_t * _pui8Bytes, std::wstring &_wsText );

		/**
		 * Appends a 3DNow! pair of singles (OllyDbg Print3dnow()).
		 *
		 * \param _pui8Bytes The 8 bytes of the value, little-endian.
		 * \param _dfoOptions The options (for the separator).
		 * \param _wsText The string to which to append.
		 **/
		static void													Format3dNow( const uint8_t * _pui8Bytes, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsText );

		/**
		 * Changes the case of part of a string.
		 *
		 * \param _wsText The string.
		 * \param _sStart The first character to change.
		 * \param _ui8Case The case (MX_DIS_CASE).
		 **/
		static void													ApplyCase( std::wstring &_wsText, size_t _sStart, uint8_t _ui8Case );

		/**
		 * Appends text to formatted text and records it as a token.
		 *
		 * \param _dtText The formatted text.
		 * \param _wsPart The text to append.
		 * \param _ui8Kind The kind of token (MX_DIS_TOKEN_KIND).
		 * \param _ui8Highlight The highlight (MX_DIS_HIGHLIGHT).
		 * \param _ui8Operand The operand, or MX_DV_NO_OPERAND.
		 **/
		static void													AppendToken( MX_DIS_TEXT &_dtText, const std::wstring &_wsPart, uint8_t _ui8Kind, uint8_t _ui8Highlight = MX_DHL_PLAIN, uint8_t _ui8Operand = uint8_t( MX_DV_NO_OPERAND ) );

		/**
		 * Gets the highlight of an instruction (after OllyDbg 2's hilite modes).
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns an MX_DIS_HIGHLIGHT value.
		 **/
		static uint8_t												HighlightOf( const MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets the text of an operand the user chose to show another way.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Operand The index of the operand.
		 * \param _ui64Value The value shown (an immediate or a displacement).
		 * \param _ui32Bits The size of the value, in bits.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _wsText Receives the text (numbers without an immediate mark).
		 * \param _ui8Token Receives the kind of token (MX_DIS_TOKEN_KIND).
		 * \param _bAddress Receives true if the text names an address.
		 * \return Returns false if the operand is shown the default way.
		 **/
		static bool													OperandOverride( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Operand, uint64_t _ui64Value, uint32_t _ui32Bits,
			const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, std::wstring &_wsText, uint8_t &_ui8Token, bool &_bAddress );

		/**
		 * Appends a character constant ('A', 'ABCD' with the first character in the highest byte).
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Bits The size of the value, in bits.
		 * \param _wsText The string to which to append.
		 **/
		static void													FormatChars( uint64_t _ui64Value, uint32_t _ui32Bits, std::wstring &_wsText );
	};

}	// namespace mx
