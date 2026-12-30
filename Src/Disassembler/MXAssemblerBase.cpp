#include "MXAssemblerBase.h"

#include <algorithm>


namespace mx {

	// == Members.
	CAssemblerBase::CParser::CParser( const std::wstring &_wsText, uint8_t _ui8Syntax, const CDisasmSymbols * _pdsSymbols, uint64_t _ui64Address, const CAssemblerBase * _pabOwner ) :
		m_wsText( _wsText ),
		m_pdsSymbols( _pdsSymbols ),
		m_pabOwner( _pabOwner ),
		m_ui64Address( _ui64Address ),
		m_ui8Syntax( _ui8Syntax ) {
	}

	// == Functions.
	/**
	 * Skips spaces and tabs.
	 **/
	void CAssemblerBase::CParser::SkipSpaces() {
		while ( m_sPos < m_wsText.size() && (m_wsText[m_sPos] == L' ' || m_wsText[m_sPos] == L'\t') ) { ++m_sPos; }
	}

	/**
	 * Determines whether only spaces (or a ; comment) remain.
	 *
	 * \return Returns true at the end of the text.
	 **/
	bool CAssemblerBase::CParser::End() {
		SkipSpaces();
		return m_sPos >= m_wsText.size() || m_wsText[m_sPos] == L';';
	}

	/**
	 * Gets the next character without consuming it, after spaces.
	 *
	 * \return Returns the character, or 0 at the end.
	 **/
	wchar_t CAssemblerBase::CParser::Peek() {
		if ( End() ) { return 0; }
		return m_wsText[m_sPos];
	}

	/**
	 * Gets a character at a distance from the current position, without skipping spaces.
	 *
	 * \param _sDistance The distance.
	 * \return Returns the character, or 0 past the end.
	 **/
	wchar_t CAssemblerBase::CParser::PeekAt( size_t _sDistance ) const {
		const size_t sIdx = m_sPos + _sDistance;
		return sIdx < m_wsText.size() ? m_wsText[sIdx] : 0;
	}

	/**
	 * Consumes a character if it is next (after spaces).
	 *
	 * \param _wcChar The character.
	 * \return Returns true if the character was consumed.
	 **/
	bool CAssemblerBase::CParser::Take( wchar_t _wcChar ) {
		if ( Peek() != _wcChar ) { return false; }
		++m_sPos;
		return true;
	}

	/**
	 * Reads a word (letters, digits, _, ., @, and ?, starting with anything but a digit).
	 *
	 * \param _wsLower Receives the word in lower case.
	 * \param _sStart Receives the position of the word.
	 * \return Returns true if a word was read.
	 **/
	bool CAssemblerBase::CParser::Word( std::wstring &_wsLower, size_t &_sStart ) {
		_wsLower.clear();
		SkipSpaces();
		_sStart = m_sPos;
		auto fWordChar = []( wchar_t _wcC, bool _bFirst ) {
			if ( (_wcC >= L'a' && _wcC <= L'z') || (_wcC >= L'A' && _wcC <= L'Z') || _wcC == L'_' || _wcC == L'.' || _wcC == L'@' || _wcC == L'?' ) { return true; }
			return !_bFirst && _wcC >= L'0' && _wcC <= L'9';
		};
		if ( m_sPos >= m_wsText.size() || !fWordChar( m_wsText[m_sPos], true ) ) { return false; }
		while ( m_sPos < m_wsText.size() && fWordChar( m_wsText[m_sPos], m_sPos == _sStart ) ) {
			wchar_t wcC = m_wsText[m_sPos++];
			if ( wcC >= L'A' && wcC <= L'Z' ) { wcC = wchar_t( wcC - L'A' + L'a' ); }
			_wsLower.push_back( wcC );
		}
		return true;
	}

	/**
	 * Gets the next word without consuming it.
	 *
	 * \param _wsLower Receives the word in lower case.
	 * \return Returns true if a word is next.
	 **/
	bool CAssemblerBase::CParser::PeekWord( std::wstring &_wsLower ) {
		const size_t sSave = m_sPos;
		size_t sStart = 0;
		const bool bRet = Word( _wsLower, sStart );
		m_sPos = sSave;
		return bRet;
	}

	/**
	 * Reads an expression.
	 *
	 * \param _vValue Receives the value.
	 * \param _bRegisters If true, registers may be used (added and multiplied by constants).
	 * \return Returns true if an expression was read.  On failure, Error() tells why.
	 **/
	bool CAssemblerBase::CParser::Expression( MX_VALUE &_vValue, bool _bRegisters ) {
		_vValue = MX_VALUE();
		m_bRegisters = _bRegisters;
		return Sum( _vValue );
	}

	/**
	 * Records an error (unless one was recorded already).
	 *
	 * \param _ui32Code The MX_DIS_ASM_ERRORS code.
	 * \param _sStart The first character of the error.
	 * \param _sEnd One past the last character of the error.
	 * \return Returns false.
	 **/
	bool CAssemblerBase::CParser::Fail( uint32_t _ui32Code, size_t _sStart, size_t _sEnd ) {
		if ( m_daeError.ui32Code == MX_DAE_NONE ) {
			m_daeError.ui32Code = _ui32Code;
			m_daeError.ui32Column = uint32_t( std::min( _sStart, m_wsText.size() ) );
			m_daeError.ui32Length = uint32_t( (_sEnd > _sStart) ? std::min( _sEnd, m_wsText.size() ) - std::min( _sStart, m_wsText.size() ) : 1 );
		}
		return false;
	}

	/**
	 * Reads a sum (+, -, |, ^).
	 *
	 * \param _vValue Receives the value.
	 * \return Returns true if the sum was read.
	 **/
	bool CAssemblerBase::CParser::Sum( MX_VALUE &_vValue ) {
		if ( !Shift( _vValue ) ) { return false; }
		while ( true ) {
			const wchar_t wcOp = Peek();
			if ( wcOp != L'+' && wcOp != L'-' && wcOp != L'|' && wcOp != L'^' ) { return true; }
			const size_t sStart = m_sPos++;
			MX_VALUE vRight;
			if ( !Shift( vRight ) ) { return false; }
			if ( wcOp == L'+' || wcOp == L'-' ) {
				if ( !Add( _vValue, vRight, wcOp == L'-', sStart ) ) { return false; }
			}
			else {
				if ( _vValue.ui8Terms || vRight.ui8Terms ) { return Fail( MX_DAE_BAD_OPERAND, sStart, m_sPos ); }
				_vValue.i64Constant = (wcOp == L'|') ? (_vValue.i64Constant | vRight.i64Constant) : (_vValue.i64Constant ^ vRight.i64Constant);
				_vValue.bSymbol = _vValue.bSymbol || vRight.bSymbol;
			}
			_vValue.ui8Digits = 0;
		}
	}

	/**
	 * Reads a shift (<<, >>).
	 *
	 * \param _vValue Receives the value.
	 * \return Returns true if the shift was read.
	 **/
	bool CAssemblerBase::CParser::Shift( MX_VALUE &_vValue ) {
		if ( !Product( _vValue ) ) { return false; }
		while ( true ) {
			SkipSpaces();
			const wchar_t wcA = PeekAt( 0 ), wcB = PeekAt( 1 );
			if ( !((wcA == L'<' && wcB == L'<') || (wcA == L'>' && wcB == L'>')) ) { return true; }
			const size_t sStart = m_sPos;
			m_sPos += 2;
			MX_VALUE vRight;
			if ( !Product( vRight ) ) { return false; }
			if ( _vValue.ui8Terms || vRight.ui8Terms ) { return Fail( MX_DAE_BAD_OPERAND, sStart, m_sPos ); }
			const uint64_t ui64Count = uint64_t( vRight.i64Constant );
			const uint64_t ui64Left = uint64_t( _vValue.i64Constant );
			if ( ui64Count >= 64 ) { _vValue.i64Constant = 0; }
			else { _vValue.i64Constant = int64_t( (wcA == L'<') ? (ui64Left << ui64Count) : (ui64Left >> ui64Count) ); }
			_vValue.bSymbol = _vValue.bSymbol || vRight.bSymbol;
			_vValue.ui8Digits = 0;
		}
	}

	/**
	 * Reads a product (*, /, %, &).
	 *
	 * \param _vValue Receives the value.
	 * \return Returns true if the product was read.
	 **/
	bool CAssemblerBase::CParser::Product( MX_VALUE &_vValue ) {
		if ( !Unary( _vValue ) ) { return false; }
		while ( true ) {
			const wchar_t wcOp = Peek();
			if ( wcOp != L'*' && wcOp != L'/' && wcOp != L'%' && wcOp != L'&' ) { return true; }
			const size_t sStart = m_sPos++;
			MX_VALUE vRight;
			if ( !Unary( vRight ) ) { return false; }
			if ( wcOp == L'*' ) {
				if ( _vValue.ui8Terms && vRight.ui8Terms ) { return Fail( MX_DAE_BAD_OPERAND, sStart, m_sPos ); }
				MX_VALUE & vTerms = _vValue.ui8Terms ? _vValue : vRight;
				const int64_t i64Factor = _vValue.ui8Terms ? vRight.i64Constant : _vValue.i64Constant;
				MX_VALUE vResult = vTerms;
				vResult.i64Constant = int64_t( uint64_t( _vValue.i64Constant ) * uint64_t( vRight.i64Constant ) );
				if ( vTerms.ui8Terms ) { vResult.i64Constant = int64_t( uint64_t( vTerms.i64Constant ) * uint64_t( i64Factor ) ); }
				for ( uint8_t I = 0; I < vResult.ui8Terms; ++I ) { vResult.tTerms[I].i64Scale *= i64Factor; }
				vResult.bSymbol = _vValue.bSymbol || vRight.bSymbol;
				_vValue = vResult;
			}
			else {
				if ( _vValue.ui8Terms || vRight.ui8Terms ) { return Fail( MX_DAE_BAD_OPERAND, sStart, m_sPos ); }
				if ( wcOp == L'&' ) { _vValue.i64Constant &= vRight.i64Constant; }
				else {
					if ( vRight.i64Constant == 0 ) { return Fail( MX_DAE_RANGE, sStart, m_sPos ); }
					const uint64_t ui64L = uint64_t( _vValue.i64Constant ), ui64R = uint64_t( vRight.i64Constant );
					_vValue.i64Constant = int64_t( (wcOp == L'/') ? (ui64L / ui64R) : (ui64L % ui64R) );
				}
				_vValue.bSymbol = _vValue.bSymbol || vRight.bSymbol;
			}
			_vValue.ui8Digits = 0;
		}
	}

	/**
	 * Reads a unary expression (-, +, ~, and for MOS < and >).
	 *
	 * \param _vValue Receives the value.
	 * \return Returns true if the expression was read.
	 **/
	bool CAssemblerBase::CParser::Unary( MX_VALUE &_vValue ) {
		const wchar_t wcOp = Peek();
		const bool bMosByte = m_ui8Syntax == MX_NS_MOS && (wcOp == L'<' || wcOp == L'>');
		if ( wcOp == L'-' || wcOp == L'+' || wcOp == L'~' || bMosByte ) {
			const size_t sStart = m_sPos++;
			if ( !Unary( _vValue ) ) { return false; }
			if ( wcOp == L'-' ) {
				_vValue.i64Constant = int64_t( 0ULL - uint64_t( _vValue.i64Constant ) );
				for ( uint8_t I = 0; I < _vValue.ui8Terms; ++I ) { _vValue.tTerms[I].i64Scale = -_vValue.tTerms[I].i64Scale; }
			}
			else if ( wcOp != L'+' ) {
				if ( _vValue.ui8Terms ) { return Fail( MX_DAE_BAD_OPERAND, sStart, m_sPos ); }
				if ( wcOp == L'~' ) { _vValue.i64Constant = ~_vValue.i64Constant; }
				else if ( wcOp == L'<' ) { _vValue.i64Constant &= 0xFF; }
				else { _vValue.i64Constant = (_vValue.i64Constant >> 8) & 0xFF; }
			}
			_vValue.ui8Digits = 0;
			return true;
		}
		return Primary( _vValue );
	}

	/**
	 * Reads a number, name, character, or parenthesized expression.
	 *
	 * \param _vValue Receives the value.
	 * \return Returns true if the expression was read.
	 **/
	bool CAssemblerBase::CParser::Primary( MX_VALUE &_vValue ) {
		_vValue = MX_VALUE();
		const wchar_t wcC = Peek();
		const size_t sStart = m_sPos;
		if ( !wcC ) { return Fail( MX_DAE_SYNTAX, sStart, sStart + 1 ); }
		auto fHex = []( wchar_t _wcC ) { return (_wcC >= L'0' && _wcC <= L'9') || (_wcC >= L'a' && _wcC <= L'f') || (_wcC >= L'A' && _wcC <= L'F'); };
		if ( wcC == L'(' ) {
			++m_sPos;
			if ( !Sum( _vValue ) ) { return false; }
			if ( !Take( L')' ) ) { return Fail( MX_DAE_SYNTAX, m_sPos, m_sPos + 1 ); }
			_vValue.ui8Digits = 0;
			return true;
		}
		if ( wcC == L'\'' ) {
			++m_sPos;
			uint64_t ui64Value = 0;
			uint32_t ui32Chars = 0;
			while ( m_sPos < m_wsText.size() && m_wsText[m_sPos] != L'\'' ) {
				if ( ui32Chars >= 8 ) { return Fail( MX_DAE_RANGE, sStart, m_sPos ); }
				ui64Value |= uint64_t( uint8_t( m_wsText[m_sPos++] ) ) << (ui32Chars++ * 8);
			}
			if ( m_sPos >= m_wsText.size() || !ui32Chars ) { return Fail( MX_DAE_SYNTAX, sStart, m_sPos ); }
			++m_sPos;
			_vValue.i64Constant = int64_t( ui64Value );
			return true;
		}
		if ( wcC == L'$' ) {
			++m_sPos;
			if ( fHex( PeekAt( 0 ) ) ) {
				uint64_t ui64Value = 0;
				if ( !Digits( 16, ui64Value, _vValue.ui8Digits ) ) { return Fail( MX_DAE_RANGE, sStart, m_sPos ); }
				_vValue.i64Constant = int64_t( ui64Value );
				return true;
			}
			_vValue.i64Constant = int64_t( m_ui64Address );
			_vValue.bSymbol = true;
			return true;
		}
		if ( m_ui8Syntax == MX_NS_MOS && wcC == L'*' ) {
			++m_sPos;
			_vValue.i64Constant = int64_t( m_ui64Address );
			_vValue.bSymbol = true;
			return true;
		}
		if ( m_ui8Syntax == MX_NS_MOS && wcC == L'%' ) {
			++m_sPos;
			uint64_t ui64Value = 0;
			uint8_t ui8Digits = 0;
			if ( !Digits( 2, ui64Value, ui8Digits ) ) { return Fail( MX_DAE_SYNTAX, sStart, m_sPos + 1 ); }
			_vValue.i64Constant = int64_t( ui64Value );
			return true;
		}
		if ( m_ui8Syntax == MX_NS_INTEL && wcC == L'#' ) {
			++m_sPos;
			uint64_t ui64Value = 0;
			uint8_t ui8Digits = 0;
			if ( !Digits( 10, ui64Value, ui8Digits ) ) { return Fail( MX_DAE_SYNTAX, sStart, m_sPos + 1 ); }
			_vValue.i64Constant = int64_t( ui64Value );
			return true;
		}
		if ( wcC >= L'0' && wcC <= L'9' ) {
			size_t sEnd = m_sPos;
			while ( sEnd < m_wsText.size() && (fHex( m_wsText[sEnd] ) || m_wsText[sEnd] == L'x' || m_wsText[sEnd] == L'X' || m_wsText[sEnd] == L'h' || m_wsText[sEnd] == L'H' || m_wsText[sEnd] == L'\'' || m_wsText[sEnd] == L'`') ) { ++sEnd; }
			std::wstring wsDigits;
			for ( size_t I = m_sPos; I < sEnd; ++I ) {
				if ( m_wsText[I] != L'\'' && m_wsText[I] != L'`' ) { wsDigits.push_back( m_wsText[I] ); }
			}
			uint32_t ui32Base = (m_ui8Syntax == MX_NS_MOS) ? 10 : 16;
			if ( wsDigits.size() > 2 && wsDigits[0] == L'0' && (wsDigits[1] == L'x' || wsDigits[1] == L'X') ) {
				ui32Base = 16;
				wsDigits.erase( 0, 2 );
			}
			else if ( wsDigits.size() > 1 && (wsDigits.back() == L'h' || wsDigits.back() == L'H') ) {
				ui32Base = 16;
				wsDigits.pop_back();
			}
			else if ( m_ui8Syntax == MX_NS_INTEL && sEnd < m_wsText.size() && m_wsText[sEnd] == L'.' && (sEnd + 1 >= m_wsText.size() || !fHex( m_wsText[sEnd+1] )) ) {
				ui32Base = 10;
				++sEnd;
			}
			uint64_t ui64Value = 0;
			uint8_t ui8Digits = 0;
			for ( wchar_t wcD : wsDigits ) {
				uint32_t ui32D = 0;
				if ( wcD >= L'0' && wcD <= L'9' ) { ui32D = uint32_t( wcD - L'0' ); }
				else if ( wcD >= L'a' && wcD <= L'f' ) { ui32D = uint32_t( wcD - L'a' + 10 ); }
				else if ( wcD >= L'A' && wcD <= L'F' ) { ui32D = uint32_t( wcD - L'A' + 10 ); }
				else { return Fail( MX_DAE_SYNTAX, sStart, sEnd ); }
				if ( ui32D >= ui32Base ) { return Fail( MX_DAE_SYNTAX, sStart, sEnd ); }
				const uint64_t ui64Next = ui64Value * ui32Base + ui32D;
				if ( (ui64Next - ui32D) / ui32Base != ui64Value ) { return Fail( MX_DAE_RANGE, sStart, sEnd ); }
				ui64Value = ui64Next;
				++ui8Digits;
			}
			if ( !ui8Digits ) { return Fail( MX_DAE_SYNTAX, sStart, sEnd ); }
			m_sPos = sEnd;
			_vValue.i64Constant = int64_t( ui64Value );
			_vValue.ui8Digits = (ui32Base == 16) ? ui8Digits : 0;
			return true;
		}
		std::wstring wsName;
		size_t sNameStart = 0;
		if ( !Word( wsName, sNameStart ) ) { return Fail( MX_DAE_SYNTAX, sStart, sStart + 1 ); }
		uint32_t ui32Reg = MX_DV_NO_REGISTER;
		if ( m_pabOwner && m_pabOwner->ReadRegister( (*this), wsName, ui32Reg ) ) {
			if ( !m_bRegisters ) { return Fail( MX_DAE_BAD_OPERAND, sNameStart, m_sPos ); }
			_vValue.tTerms[0].ui32Register = ui32Reg;
			_vValue.tTerms[0].i64Scale = 1;
			_vValue.ui8Terms = 1;
			return true;
		}
		if ( m_pdsSymbols ) {
			uint64_t ui64Addr = 0;
			const CSecureWString swsOriginal( m_wsText.substr( sNameStart, m_sPos - sNameStart ) );
			if ( m_pdsSymbols->SymbolToAddress( swsOriginal, ui64Addr ) ) {
				_vValue.i64Constant = int64_t( ui64Addr );
				_vValue.bSymbol = true;
				return true;
			}
		}
		if ( m_ui8Syntax == MX_NS_INTEL ) {
			std::wstring wsHex = wsName;
			if ( wsHex.size() > 1 && wsHex.back() == L'h' ) { wsHex.pop_back(); }
			bool bAllHex = !wsHex.empty() && wsHex.size() <= 16;
			for ( wchar_t wcD : wsHex ) { bAllHex = bAllHex && fHex( wcD ); }
			if ( bAllHex ) {
				uint64_t ui64Value = 0;
				for ( wchar_t wcD : wsHex ) { ui64Value = (ui64Value << 4) | uint64_t( (wcD <= L'9') ? (wcD - L'0') : (wcD - L'a' + 10) ); }
				_vValue.i64Constant = int64_t( ui64Value );
				_vValue.ui8Digits = uint8_t( wsHex.size() );
				return true;
			}
		}
		return Fail( MX_DAE_UNKNOWN_SYMBOL, sNameStart, m_sPos );
	}

	/**
	 * Reads a run of digits in a base.
	 *
	 * \param _ui32Base The base.
	 * \param _ui64Value Receives the value.
	 * \param _ui8Digits Receives the number of digits.
	 * \return Returns true if at least one digit was read and the value did not overflow.
	 **/
	bool CAssemblerBase::CParser::Digits( uint32_t _ui32Base, uint64_t &_ui64Value, uint8_t &_ui8Digits ) {
		_ui64Value = 0;
		_ui8Digits = 0;
		while ( m_sPos < m_wsText.size() ) {
			const wchar_t wcD = m_wsText[m_sPos];
			if ( wcD == L'\'' || wcD == L'`' || wcD == L'_' ) {
				++m_sPos;
				continue;
			}
			uint32_t ui32D = 0;
			if ( wcD >= L'0' && wcD <= L'9' ) { ui32D = uint32_t( wcD - L'0' ); }
			else if ( wcD >= L'a' && wcD <= L'f' ) { ui32D = uint32_t( wcD - L'a' + 10 ); }
			else if ( wcD >= L'A' && wcD <= L'F' ) { ui32D = uint32_t( wcD - L'A' + 10 ); }
			else { break; }
			if ( ui32D >= _ui32Base ) { break; }
			const uint64_t ui64Next = _ui64Value * _ui32Base + ui32D;
			if ( (ui64Next - ui32D) / _ui32Base != _ui64Value ) { return false; }
			_ui64Value = ui64Next;
			++_ui8Digits;
			++m_sPos;
		}
		return _ui8Digits != 0;
	}

	/**
	 * Adds or subtracts one value to or from another.
	 *
	 * \param _vDst The value to change.
	 * \param _vSrc The value to add.
	 * \param _bSubtract If true, _vSrc is subtracted.
	 * \param _sStart The position of the expression, for errors.
	 * \return Returns false if more than two registers would result.
	 **/
	bool CAssemblerBase::CParser::Add( MX_VALUE &_vDst, const MX_VALUE &_vSrc, bool _bSubtract, size_t _sStart ) {
		_vDst.i64Constant = int64_t( _bSubtract ? (uint64_t( _vDst.i64Constant ) - uint64_t( _vSrc.i64Constant )) : (uint64_t( _vDst.i64Constant ) + uint64_t( _vSrc.i64Constant )) );
		_vDst.bSymbol = _vDst.bSymbol || _vSrc.bSymbol;
		for ( uint8_t I = 0; I < _vSrc.ui8Terms; ++I ) {
			const int64_t i64Scale = _bSubtract ? -_vSrc.tTerms[I].i64Scale : _vSrc.tTerms[I].i64Scale;
			bool bMerged = false;
			for ( uint8_t J = 0; J < _vDst.ui8Terms; ++J ) {
				if ( _vDst.tTerms[J].ui32Register == _vSrc.tTerms[I].ui32Register ) {
					_vDst.tTerms[J].i64Scale += i64Scale;
					bMerged = true;
					break;
				}
			}
			if ( bMerged ) { continue; }
			if ( _vDst.ui8Terms >= 2 ) { return Fail( MX_DAE_BAD_OPERAND, _sStart, m_sPos ); }
			_vDst.tTerms[_vDst.ui8Terms].ui32Register = _vSrc.tTerms[I].ui32Register;
			_vDst.tTerms[_vDst.ui8Terms].i64Scale = i64Scale;
			++_vDst.ui8Terms;
		}
		uint8_t ui8Kept = 0;
		for ( uint8_t J = 0; J < _vDst.ui8Terms; ++J ) {
			if ( _vDst.tTerms[J].i64Scale != 0 ) { _vDst.tTerms[ui8Kept++] = _vDst.tTerms[J]; }
		}
		_vDst.ui8Terms = ui8Kept;
		return true;
	}

	// == Functions.
	CAssemblerBase::CAssemblerBase() {
	}
	CAssemblerBase::~CAssemblerBase() {
	}

	/**
	 * Assembles one instruction and picks one encoding: the one whose constant size matches MX_DIS_ASM_OPTIONS::ui8ConstantSize
	 *	(when it is not 0), or else the preferred one, or else the shortest.
	 *
	 * \param _wsText The instruction.
	 * \param _dcContext Where and in which mode to assemble.
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Addresses of names, or nullptr.
	 * \param _damModel Receives the encoding.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if an encoding was made.
	 **/
	bool CAssemblerBase::AssembleBest( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_ASM_MODEL &_damModel, MX_DIS_ASM_ERROR &_daeError ) const {
		_daeError = MX_DIS_ASM_ERROR();
		try {
			std::vector<MX_DIS_ASM_MODEL> vModels;
			if ( !Assemble( _wsText, _dcContext, _daoOptions, _pdsSymbols, vModels, _daeError ) ) { return false; }
			const size_t sIdx = PickBest( vModels, _daoOptions.ui8ConstantSize );
			if ( sIdx >= vModels.size() ) {
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_INTERNAL; }
				return false;
			}
			_damModel = vModels[sIdx];
			return true;
		}
		catch ( ... ) {
			_daeError.ui32Code = MX_DAE_INTERNAL;
			return false;
		}
	}

	/**
	 * Picks one encoding: the one whose constant size matches a requested size, or else the preferred one, or else the shortest.
	 *
	 * \param _vModels The encodings.
	 * \param _ui8ConstantSize The preferred size of constants, in bytes, or 0.
	 * \return Returns the index of the encoding, or SIZE_MAX if there are none.
	 **/
	size_t CAssemblerBase::PickBest( const std::vector<MX_DIS_ASM_MODEL> &_vModels, uint8_t _ui8ConstantSize ) {
		if ( _vModels.empty() ) { return SIZE_MAX; }
		if ( _ui8ConstantSize ) {
			for ( size_t I = 0; I < _vModels.size(); ++I ) {
				if ( _vModels[I].ui8ConstantSize == _ui8ConstantSize ) { return I; }
			}
		}
		for ( size_t I = 0; I < _vModels.size(); ++I ) {
			if ( _vModels[I].ui32Flags & MX_DAF_PREFERRED ) { return I; }
		}
		size_t sBest = 0;
		for ( size_t I = 1; I < _vModels.size(); ++I ) {
			if ( _vModels[I].ui8Size < _vModels[sBest].ui8Size ) { sBest = I; }
		}
		return sBest;
	}

	/**
	 * Determines whether bytes match an encoding, comparing only the bits set in its mask.
	 *
	 * \param _damModel The encoding.
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \return Returns true if the bytes match.
	 **/
	bool CAssemblerBase::Matches( const MX_DIS_ASM_MODEL &_damModel, const uint8_t * _pui8Bytes, size_t _sSize ) {
		const size_t sLen = std::min<size_t>( _damModel.ui8Size, MX_DL_MAX_BYTES );
		if ( !_pui8Bytes || !sLen || _sSize < sLen ) { return false; }
		for ( size_t I = 0; I < sLen; ++I ) {
			if ( (_pui8Bytes[I] ^ _damModel.ui8Code[I]) & _damModel.ui8Mask[I] ) { return false; }
		}
		return true;
	}

	/**
	 * Finds the first place in a block where any of a set of encodings matches.
	 *
	 * \param _vModels The encodings.
	 * \param _pui8Bytes The block.
	 * \param _sSize The size of the block.
	 * \param _sStart The offset at which to start.
	 * \param _sModel Receives the index of the encoding that matched.
	 * \return Returns the offset of the match, or SIZE_MAX if there is none.
	 **/
	size_t CAssemblerBase::Search( const std::vector<MX_DIS_ASM_MODEL> &_vModels, const uint8_t * _pui8Bytes, size_t _sSize, size_t _sStart, size_t &_sModel ) {
		_sModel = SIZE_MAX;
		if ( !_pui8Bytes || _vModels.empty() ) { return SIZE_MAX; }
		for ( size_t I = _sStart; I < _sSize; ++I ) {
			for ( size_t J = 0; J < _vModels.size(); ++J ) {
				if ( Matches( _vModels[J], _pui8Bytes + I, _sSize - I ) ) {
					_sModel = J;
					return I;
				}
			}
		}
		return SIZE_MAX;
	}

	/**
	 * Sorts encodings so that the preferred one is first, then the rest from shortest to longest, and removes encodings with the
	 *	same bytes.
	 *
	 * \param _vModels The encodings.
	 **/
	void CAssemblerBase::SortModels( std::vector<MX_DIS_ASM_MODEL> &_vModels ) {
		std::vector<MX_DIS_ASM_MODEL> vUnique;
		vUnique.reserve( _vModels.size() );
		for ( const auto & damModel : _vModels ) {
			bool bSame = false;
			for ( const auto & damKept : vUnique ) {
				if ( damKept.ui8Size == damModel.ui8Size && std::equal( damKept.ui8Code, damKept.ui8Code + damKept.ui8Size, damModel.ui8Code ) ) {
					bSame = true;
					break;
				}
			}
			if ( !bSame ) { vUnique.push_back( damModel ); }
		}
		std::stable_sort( vUnique.begin(), vUnique.end(), []( const MX_DIS_ASM_MODEL &_damL, const MX_DIS_ASM_MODEL &_damR ) {
			const bool bL = (_damL.ui32Flags & MX_DAF_PREFERRED) != 0, bR = (_damR.ui32Flags & MX_DAF_PREFERRED) != 0;
			if ( bL != bR ) { return bL; }
			return _damL.ui8Size < _damR.ui8Size;
		} );
		_vModels.swap( vUnique );
	}

	/**
	 * Determines whether a value fits in a number of bits, as a signed or an unsigned number.
	 *
	 * \param _ui64Value The value (a 64-bit two's-complement number).
	 * \param _ui32Bits The bits.
	 * \return Returns true if the value fits.
	 **/
	bool CAssemblerBase::Fits( uint64_t _ui64Value, uint32_t _ui32Bits ) {
		if ( _ui32Bits >= 64 ) { return true; }
		if ( _ui64Value <= Mask( _ui32Bits ) ) { return true; }
		const int64_t i64Value = int64_t( _ui64Value );
		return i64Value < 0 && i64Value >= -(int64_t( 1 ) << (_ui32Bits - 1));
	}

	/**
	 * Converts text to lower case (ASCII letters only).
	 *
	 * \param _wsText The text.
	 * \return Returns the text in lower case.
	 **/
	std::wstring CAssemblerBase::Lower( const std::wstring &_wsText ) {
		std::wstring wsRet = _wsText;
		for ( auto & wcC : wsRet ) {
			if ( wcC >= L'A' && wcC <= L'Z' ) { wcC = wchar_t( wcC - L'A' + L'a' ); }
		}
		return wsRet;
	}

}	// namespace mx
