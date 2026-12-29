#include "MXDisasmFormatterBase.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <limits>


namespace mx {

	CDisasmFormatterBase::CDisasmFormatterBase() {
	}
	CDisasmFormatterBase::~CDisasmFormatterBase() {
	}

	// == Functions.
	/**
	 * Formats the hexadecimal dump of an instruction (OllyDbg dump).
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfoOptions The options (MX_DFO_DUMP_SPACES, MX_DFO_DUMP_FIELDS, ui8HexCase, ui8MaxDumpBytes).
	 * \param _wsDump Receives the dump.
	 **/
	void CDisasmFormatterBase::FormatDump( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsDump ) const {
		_wsDump.clear();
		try {
			const size_t sBytes = std::min<size_t>( _diInstruction.ui8Size, MX_DL_MAX_BYTES );
			const size_t sShow = _dfoOptions.ui8MaxDumpBytes ? std::min<size_t>( sBytes, _dfoOptions.ui8MaxDumpBytes ) : sBytes;
			const bool bUpper = _dfoOptions.ui8HexCase != MX_DCA_LOWER;
			const bool bSpaces = (_dfoOptions.ui64Flags & MX_DFO_DUMP_SPACES) != 0;
			const bool bFields = (_dfoOptions.ui64Flags & MX_DFO_DUMP_FIELDS) != 0;
			std::array<bool, MX_DL_MAX_BYTES + 1> aBreak = {};
			if ( bFields ) {
				for ( uint8_t I = 0; I < _diInstruction.ui8PrefixCount && I < MX_DL_MAX_PREFIXES; ++I ) {
					const size_t sEnd = size_t( _diInstruction.pPrefixes[I].ui8Offset ) + _diInstruction.pPrefixes[I].ui8Bytes;
					if ( sEnd < aBreak.size() ) { aBreak[sEnd] = true; }
				}
				for ( uint8_t I = 0; I < _diInstruction.ui8FieldCount && I < MX_DL_MAX_FIELDS; ++I ) {
					const MX_DIS_FIELD & dfField = _diInstruction.fFields[I];
					if ( dfField.ui16BitOffset % 8 ) { continue; }
					const size_t sStart = dfField.ui16BitOffset / 8;
					if ( sStart < aBreak.size() ) { aBreak[sStart] = true; }
				}
				if ( _diInstruction.ui8OpcodeOffset < aBreak.size() ) { aBreak[_diInstruction.ui8OpcodeOffset] = true; }
			}
			for ( size_t I = 0; I < sShow; ++I ) {
				if ( I && (bSpaces || aBreak[I]) ) { _wsDump.push_back( L' ' ); }
				AppendDigits( _diInstruction.ui8Bytes[I], 16, 2, bUpper, 0, 0, _wsDump );
			}
			if ( sShow < sBytes ) { _wsDump.push_back( wchar_t( 0x2026 ) ); }
		}
		catch ( ... ) { _wsDump.clear(); }
	}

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
	void CDisasmFormatterBase::FormatNumber( uint64_t _ui64Value, uint32_t _ui32Bits, bool _bSigned, bool _bImmediate, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsText ) {
		const uint64_t ui64Mask = (_ui32Bits == 0 || _ui32Bits >= 64) ? UINT64_MAX : ((1ULL << _ui32Bits) - 1ULL);
		uint64_t ui64Magnitude = _ui64Value & ui64Mask;
		bool bNegative = false;
		if ( _bSigned && _ui32Bits ) {
			const uint64_t ui64Sign = (_ui32Bits >= 64) ? (1ULL << 63) : (1ULL << (_ui32Bits - 1));
			const int64_t i64Value = int64_t( (ui64Magnitude ^ ui64Sign) - ui64Sign );
			if ( i64Value < 0 && i64Value >= int64_t( _dfoOptions.i32NegativeLimit ) ) {
				bNegative = true;
				ui64Magnitude = uint64_t( -i64Value );
			}
		}

		uint8_t ui8Radix = _dfoOptions.ui8Radix;
		if ( ui8Radix == MX_DRX_AUTO ) { ui8Radix = (ui64Magnitude <= _dfoOptions.ui8AutoDecimalMax) ? MX_DRX_DECIMAL : MX_DRX_HEX; }
		const wchar_t wcSeparator = (_dfoOptions.ui64Flags & MX_DFO_DIGIT_SEPARATORS) ? _dfoOptions.wcDigitSeparator : wchar_t( 0 );
		const uint32_t ui32Group = _dfoOptions.ui8DigitGroup;
		const bool bPad = (_dfoOptions.ui64Flags & MX_DFO_LEADING_ZEROS) && !bNegative && _ui32Bits;

		if ( bNegative ) { _wsText.push_back( L'-' ); }
		switch ( ui8Radix ) {
			case MX_DRX_DECIMAL : {
				AppendDigits( ui64Magnitude, 10, 1, true, wcSeparator, ui32Group, _wsText );
				break;
			}
			case MX_DRX_OCTAL : {
				const uint32_t ui32Min = bPad ? std::min<uint32_t>( (_ui32Bits + 2) / 3, 64 ) : 1;
				switch ( _dfoOptions.ui8OctalStyle ) {
					case MX_DOS_C : {
						_wsText.push_back( L'0' );
						_wsText.push_back( L'o' );
						AppendDigits( ui64Magnitude, 8, ui32Min, true, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DOS_LEADING_ZERO : {
						if ( ui64Magnitude ) { _wsText.push_back( L'0' ); }
						AppendDigits( ui64Magnitude, 8, ui32Min, true, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DOS_AT : {
						_wsText.push_back( L'@' );
						AppendDigits( ui64Magnitude, 8, ui32Min, true, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DOS_SUFFIX_Q : {
						AppendDigits( ui64Magnitude, 8, ui32Min, true, wcSeparator, ui32Group, _wsText );
						_wsText.push_back( L'q' );
						break;
					}
					default : {
						AppendDigits( ui64Magnitude, 8, ui32Min, true, wcSeparator, ui32Group, _wsText );
						_wsText.push_back( L'o' );
						break;
					}
				}
				break;
			}
			case MX_DRX_BINARY : {
				const uint32_t ui32Min = bPad ? std::min<uint32_t>( _ui32Bits, 64 ) : 1;
				switch ( _dfoOptions.ui8BinaryStyle ) {
					case MX_DBS_PERCENT : {
						_wsText.push_back( L'%' );
						AppendDigits( ui64Magnitude, 2, ui32Min, true, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DBS_SUFFIX_B : {
						AppendDigits( ui64Magnitude, 2, ui32Min, true, wcSeparator, ui32Group, _wsText );
						_wsText.push_back( L'b' );
						break;
					}
					default : {
						_wsText.push_back( L'0' );
						_wsText.push_back( L'b' );
						AppendDigits( ui64Magnitude, 2, ui32Min, true, wcSeparator, ui32Group, _wsText );
						break;
					}
				}
				break;
			}
			default : {
				uint32_t ui32Min = std::max<uint32_t>( _dfoOptions.ui8MinHexDigits, 1 );
				if ( bPad ) { ui32Min = std::max<uint32_t>( ui32Min, std::min<uint32_t>( (_ui32Bits + 3) / 4, 16 ) ); }
				const bool bUpper = _dfoOptions.ui8HexCase != MX_DCA_LOWER;
				switch ( _dfoOptions.ui8HexStyle ) {
					case MX_DHS_C : {
						_wsText.push_back( L'0' );
						_wsText.push_back( L'x' );
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DHS_DOLLAR : {
						_wsText.push_back( L'$' );
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DHS_AMPERSAND : {
						_wsText.push_back( L'&' );
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DHS_HASH_DOLLAR : {
						if ( _bImmediate ) { _wsText.push_back( L'#' ); }
						_wsText.push_back( L'$' );
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						break;
					}
					case MX_DHS_NONE : {
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						break;
					}
					default : {
						const size_t sStart = _wsText.size();
						AppendDigits( ui64Magnitude, 16, ui32Min, bUpper, wcSeparator, ui32Group, _wsText );
						if ( _wsText.size() > sStart && std::iswalpha( _wsText[sStart] ) ) { _wsText.insert( _wsText.begin() + sStart, L'0' ); }
						_wsText.push_back( L'h' );
						break;
					}
				}
				break;
			}
		}
	}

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
	void CDisasmFormatterBase::AppendDigits( uint64_t _ui64Value, uint32_t _ui32Radix, uint32_t _ui32MinDigits, bool _bUpper, wchar_t _wcSeparator, uint32_t _ui32Group, std::wstring &_wsText ) {
		_ui32Radix = std::clamp<uint32_t>( _ui32Radix, 2, 16 );
		_ui32MinDigits = std::clamp<uint32_t>( _ui32MinDigits, 1, 64 );
		const bool bGroup = _wcSeparator != 0 && _ui32Group != 0;
		wchar_t wcBuffer[64*2+2];
		size_t sLen = 0;
		uint32_t ui32Digits = 0;
		do {
			if ( bGroup && ui32Digits && (ui32Digits % _ui32Group) == 0 ) { wcBuffer[sLen++] = _wcSeparator; }
			const uint32_t ui32Digit = uint32_t( _ui64Value % _ui32Radix );
			wcBuffer[sLen++] = wchar_t( ui32Digit < 10 ? (L'0' + ui32Digit) : ((_bUpper ? L'A' : L'a') + ui32Digit - 10) );
			_ui64Value /= _ui32Radix;
			++ui32Digits;
		} while ( (_ui64Value || ui32Digits < _ui32MinDigits) && sLen + 2 < std::size( wcBuffer ) );
		while ( sLen ) { _wsText.push_back( wcBuffer[--sLen] ); }
	}

	/**
	 * Appends a single-precision float (OllyDbg Printfloat4()).
	 *
	 * \param _fValue The value.
	 * \param _wsText The string to which to append.
	 **/
	void CDisasmFormatterBase::FormatFloat( float _fValue, std::wstring &_wsText ) {
		char cBuffer[64];
		const std::to_chars_result tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), _fValue );
		if ( tcrRes.ec != std::errc() ) { return; }
		for ( const char * pcThis = cBuffer; pcThis < tcrRes.ptr; ++pcThis ) { _wsText.push_back( wchar_t( uint8_t( (*pcThis) ) ) ); }
	}

	/**
	 * Appends a double-precision float (OllyDbg Printfloat8()).
	 *
	 * \param _dValue The value.
	 * \param _wsText The string to which to append.
	 **/
	void CDisasmFormatterBase::FormatFloat( double _dValue, std::wstring &_wsText ) {
		char cBuffer[64];
		const std::to_chars_result tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), _dValue );
		if ( tcrRes.ec != std::errc() ) { return; }
		for ( const char * pcThis = cBuffer; pcThis < tcrRes.ptr; ++pcThis ) { _wsText.push_back( wchar_t( uint8_t( (*pcThis) ) ) ); }
	}

	/**
	 * Appends an x87 80-bit extended float (OllyDbg Printfloat10()).  The value is shown with double precision.
	 *
	 * \param _pui8Bytes The 10 bytes of the value, little-endian.
	 * \param _wsText The string to which to append.
	 **/
	void CDisasmFormatterBase::FormatFloat80( const uint8_t * _pui8Bytes, std::wstring &_wsText ) {
		if ( !_pui8Bytes ) { return; }
		uint64_t ui64Mantissa = 0;
		for ( size_t I = 8; I--; ) { ui64Mantissa = (ui64Mantissa << 8) | _pui8Bytes[I]; }
		const uint32_t ui32SignExp = uint32_t( _pui8Bytes[8] ) | (uint32_t( _pui8Bytes[9] ) << 8);
		const bool bNegative = (ui32SignExp & 0x8000) != 0;
		const int32_t i32Exp = int32_t( ui32SignExp & 0x7FFF );
		double dValue;
		if ( i32Exp == 0x7FFF ) {
			dValue = ((ui64Mantissa << 1) == 0) ? std::numeric_limits<double>::infinity() : std::numeric_limits<double>::quiet_NaN();
		}
		else {
			dValue = std::ldexp( double( ui64Mantissa ), (i32Exp ? i32Exp : 1) - 16383 - 63 );
		}
		FormatFloat( bNegative ? -dValue : dValue, _wsText );
	}

	/**
	 * Appends a 3DNow! pair of singles (OllyDbg Print3dnow()).
	 *
	 * \param _pui8Bytes The 8 bytes of the value, little-endian.
	 * \param _dfoOptions The options (for the separator).
	 * \param _wsText The string to which to append.
	 **/
	void CDisasmFormatterBase::Format3dNow( const uint8_t * _pui8Bytes, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, std::wstring &_wsText ) {
		if ( !_pui8Bytes ) { return; }
		for ( size_t I = 0; I < 2; ++I ) {
			uint32_t ui32Bits = 0;
			for ( size_t J = 4; J--; ) { ui32Bits = (ui32Bits << 8) | _pui8Bytes[I*4+J]; }
			float fValue;
			std::memcpy( &fValue, &ui32Bits, sizeof( fValue ) );
			if ( I ) {
				_wsText.push_back( L',' );
				if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { _wsText.push_back( L' ' ); }
			}
			FormatFloat( fValue, _wsText );
		}
	}

	/**
	 * Changes the case of part of a string.
	 *
	 * \param _wsText The string.
	 * \param _sStart The first character to change.
	 * \param _ui8Case The case (MX_DIS_CASE).
	 **/
	void CDisasmFormatterBase::ApplyCase( std::wstring &_wsText, size_t _sStart, uint8_t _ui8Case ) {
		if ( _ui8Case == MX_DCA_AS_DEFINED ) { return; }
		for ( size_t I = _sStart; I < _wsText.size(); ++I ) {
			_wsText[I] = wchar_t( (_ui8Case == MX_DCA_LOWER) ? std::towlower( _wsText[I] ) : std::towupper( _wsText[I] ) );
		}
	}

	/**
	 * Appends text to formatted text and records it as a token.
	 *
	 * \param _dtText The formatted text.
	 * \param _wsPart The text to append.
	 * \param _ui8Kind The kind of token (MX_DIS_TOKEN_KIND).
	 * \param _ui8Highlight The highlight (MX_DIS_HIGHLIGHT).
	 * \param _ui8Operand The operand, or MX_DV_NO_OPERAND.
	 **/
	void CDisasmFormatterBase::AppendToken( MX_DIS_TEXT &_dtText, const std::wstring &_wsPart, uint8_t _ui8Kind, uint8_t _ui8Highlight, uint8_t _ui8Operand ) {
		if ( _wsPart.empty() ) { return; }
		MX_DIS_TOKEN dtToken;
		dtToken.ui32Start = uint32_t( _dtText.wsText.size() );
		dtToken.ui32Length = uint32_t( _wsPart.size() );
		dtToken.ui8Kind = _ui8Kind;
		dtToken.ui8Highlight = _ui8Highlight;
		dtToken.ui8Operand = _ui8Operand;
		_dtText.wsText += _wsPart;
		_dtText.vTokens.push_back( dtToken );
	}

	/**
	 * Gets the highlight of an instruction (after OllyDbg 2's hilite modes).
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns an MX_DIS_HIGHLIGHT value.
	 **/
	uint8_t CDisasmFormatterBase::HighlightOf( const MX_DIS_INSTRUCTION &_diInstruction ) {
		if ( _diInstruction.ui32Errors != MX_DER_NONE ) { return MX_DHL_BAD; }
		if ( _diInstruction.ui64Warnings & MX_DW_FILLER ) { return MX_DHL_FILLER; }
		if ( _diInstruction.ui64Groups & (MX_DG_UNDOCUMENTED | MX_DG_UNSTABLE | MX_DG_RARE | MX_DG_DANGEROUS) ) { return MX_DHL_SUSPICIOUS; }
		switch ( _diInstruction.ui8Flow ) {
			case MX_DFL_CALL : {}
			case MX_DFL_CALL_COND : { return MX_DHL_CALL; }
			case MX_DFL_JUMP : {}
			case MX_DFL_JUMP_COND : {}
			case MX_DFL_LOOP : {}
			case MX_DFL_SKIP : { return MX_DHL_JUMP; }
			case MX_DFL_RETURN : {}
			case MX_DFL_RETURN_COND : {}
			case MX_DFL_RETURN_INTERRUPT : { return MX_DHL_RETURN; }
			default : {}
		}
		if ( _diInstruction.ui64Groups & (MX_DG_PRIVILEGED | MX_DG_SYSTEM) ) { return MX_DHL_SYSTEM; }
		if ( _diInstruction.ui64Groups & MX_DG_IO ) { return MX_DHL_IO; }
		if ( _diInstruction.ui64Groups & MX_DG_STACK ) { return MX_DHL_STACK; }
		if ( _diInstruction.ui64Groups & MX_DG_FPU ) { return MX_DHL_FPU; }
		if ( _diInstruction.ui64Groups & MX_DG_VECTOR ) { return MX_DHL_VECTOR; }
		if ( _diInstruction.FindOperand( MX_DOK_MEMORY ) != uint8_t( MX_DV_NO_OPERAND ) ) { return MX_DHL_MEMORY; }
		return MX_DHL_PLAIN;
	}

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
	bool CDisasmFormatterBase::OperandOverride( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Operand, uint64_t _ui64Value, uint32_t _ui32Bits,
		const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, std::wstring &_wsText, uint8_t &_ui8Token, bool &_bAddress ) {
		_wsText.clear();
		_ui8Token = MX_DTK_IMMEDIATE;
		_bAddress = false;
		if ( !_pdsSymbols ) { return false; }
		MX_DIS_OPERAND_FORMAT dofFormat;
		if ( !_pdsSymbols->OperandFormat( _diInstruction.ui64Address, _ui8Operand, _ui64Value, _ui32Bits, dofFormat ) ) { return false; }
		MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
		switch ( dofFormat.ui8Kind ) {
			case MX_DOFK_HEX : {
				dfoCopy.ui8Radix = MX_DRX_HEX;
				if ( dfoCopy.ui8HexStyle == MX_DHS_HASH_DOLLAR ) { dfoCopy.ui8HexStyle = MX_DHS_DOLLAR; }
				FormatNumber( _ui64Value, _ui32Bits, false, false, dfoCopy, _wsText );
				return true;
			}
			case MX_DOFK_DECIMAL : {
				dfoCopy.ui8Radix = MX_DRX_DECIMAL;
				dfoCopy.i32NegativeLimit = INT32_MIN;
				FormatNumber( _ui64Value, _ui32Bits, _ui32Bits >= 16, false, dfoCopy, _wsText );
				return true;
			}
			case MX_DOFK_BINARY : {
				dfoCopy.ui8Radix = MX_DRX_BINARY;
				if ( _ui32Bits <= 8 ) { dfoCopy.ui64Flags |= MX_DFO_LEADING_ZEROS; }
				FormatNumber( _ui64Value, _ui32Bits, false, false, dfoCopy, _wsText );
				return true;
			}
			case MX_DOFK_OCTAL : {
				dfoCopy.ui8Radix = MX_DRX_OCTAL;
				FormatNumber( _ui64Value, _ui32Bits, false, false, dfoCopy, _wsText );
				return true;
			}
			case MX_DOFK_CHAR : {
				FormatChars( _ui64Value, _ui32Bits, _wsText );
				_ui8Token = MX_DTK_STRING;
				return true;
			}
			case MX_DOFK_TEXT : {
				if ( dofFormat.wsText.empty() ) { return false; }
				_wsText = dofFormat.wsText;
				_ui8Token = dofFormat.ui8Token;
				_bAddress = dofFormat.bAddress;
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Appends a character constant ('A', 'ABCD' with the first character in the highest byte).
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Bits The size of the value, in bits.
	 * \param _wsText The string to which to append.
	 **/
	void CDisasmFormatterBase::FormatChars( uint64_t _ui64Value, uint32_t _ui32Bits, std::wstring &_wsText ) {
		const uint32_t ui32Bytes = std::clamp<uint32_t>( (_ui32Bits + 7) / 8, 1, 8 );
		uint32_t ui32First = ui32Bytes;
		while ( ui32First > 1 && !((_ui64Value >> ((ui32First - 1) * 8)) & 0xFF) ) { --ui32First; }
		_wsText.push_back( L'\'' );
		for ( uint32_t I = ui32First; I--; ) {
			const uint8_t ui8C = uint8_t( _ui64Value >> (I * 8) );
			switch ( ui8C ) {
				case 0x00 : { _wsText.push_back( L'\\' ); _wsText.push_back( L'0' ); break; }
				case 0x09 : { _wsText.push_back( L'\\' ); _wsText.push_back( L't' ); break; }
				case 0x0A : { _wsText.push_back( L'\\' ); _wsText.push_back( L'n' ); break; }
				case 0x0D : { _wsText.push_back( L'\\' ); _wsText.push_back( L'r' ); break; }
				case 0x27 : {}
				case 0x5C : { _wsText.push_back( L'\\' ); _wsText.push_back( wchar_t( ui8C ) ); break; }
				default : {
					if ( ui8C >= 0x20 && ui8C < 0x7F ) { _wsText.push_back( wchar_t( ui8C ) ); }
					else {
						_wsText.push_back( L'\\' );
						_wsText.push_back( L'x' );
						AppendDigits( ui8C, 16, 2, true, 0, 0, _wsText );
					}
				}
			}
		}
		_wsText.push_back( L'\'' );
	}

}	// namespace mx
