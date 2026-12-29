#include "MXDisasm6502Formatter.h"
#include "../Strings/MXStringDecoder.h"


namespace mx {

	CDisasm6502Formatter::CDisasm6502Formatter( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_6502 ? uint32_t( MX_DA_6502 ) : uint32_t( MX_DA_2A03 ) ),
		m_swsNames( _DEC_WS_C93E23B4_ADCANDASLBCCBCSBEQBITBMIBNEBPLBRKBVCBVSCLCCLDCLICLVCMPCPXCPYDECDEXDEYEORINCINXINYJMPJSRLDALDXLDYLSRNOPORAPHAPHPPLAPLPROLRORRTIRTSSBCSECSEDSEISTASTXSTYTAXTAYTSXTXATXSTYAALRANCARRAXSDCPISCJAMLASLAXRLARRASAXSHASHXSHYSLOSRETASXAA ) {
	}
	CDisasm6502Formatter::~CDisasm6502Formatter() {
	}

	// == Functions.
	/**
	 * Formats an instruction.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text, dump, and tokens.
	 * \return Returns true if the instruction was formatted.
	 **/
	bool CDisasm6502Formatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( !_diInstruction.ui8Size || _diInstruction.ui32Mnemonic >= CDisasm6502::MX_M_TOTAL ) { return false; }
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			AppendToken( _dtText, MnemonicName( _diInstruction.ui32Mnemonic, _dfoOptions.ui8MnemonicCase ), MX_DTK_MNEMONIC, ui8Highlight );
			const uint8_t ui8Mode = uint8_t( _diInstruction.ui32Form );
			if ( ui8Mode == CDisasm6502::MX_A_IMP ) { return true; }
			if ( ui8Mode == CDisasm6502::MX_A_ACC && !(_dfoOptions.ui64Flags & MX_DFO_ACCUMULATOR_OPERAND) ) { return true; }
			if ( (_diInstruction.ui32Errors & MX_DER_TRUNCATED) || !_diInstruction.ui8OperandCount ) { return true; }

			std::wstring wsPart;
			if ( (_dfoOptions.ui64Flags & MX_DFO_TAB_ARGUMENTS) && _dtText.wsText.size() < _dfoOptions.ui8OperandColumn ) {
				wsPart.assign( _dfoOptions.ui8OperandColumn - _dtText.wsText.size(), L' ' );
			}
			else { wsPart.push_back( L' ' ); }
			AppendToken( _dtText, wsPart, MX_DTK_TEXT );

			const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
			const uint8_t ui8RegCase = _dfoOptions.ui8RegisterCase;
			auto Sep = [&]() { AppendToken( _dtText, std::wstring( 1, L',' ), MX_DTK_SEPARATOR, MX_DHL_PLAIN, 0 ); };
			auto Reg = [&]( uint32_t _ui32Reg ) { AppendToken( _dtText, RegisterName( _ui32Reg, ui8RegCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, 0 ); };
			auto Open = [&]() { AppendToken( _dtText, std::wstring( 1, L'(' ), MX_DTK_MEMORY_OPEN, MX_DHL_MEMORY, 0 ); };
			auto Close = [&]() { AppendToken( _dtText, std::wstring( 1, L')' ), MX_DTK_MEMORY_CLOSE, MX_DHL_MEMORY, 0 ); };
			const uint64_t ui64Base = uint64_t( doOp.mMemory.i64Displacement );
			auto Absolute = [&]() {
				if ( (_dfoOptions.ui64Flags & MX_DFO_ADDRESS_SIZE_MARKS) && ui64Base < 0x100 ) {
					wsPart.clear();
					wsPart.push_back( L'a' );
					wsPart.push_back( L':' );
					AppendToken( _dtText, wsPart, MX_DTK_KEYWORD, MX_DHL_PLAIN, 0 );
				}
				AppendAddress( ui64Base, 16, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
			};
			switch ( ui8Mode ) {
				case CDisasm6502::MX_A_ACC : {
					Reg( CDisasm6502::MX_R_A );
					break;
				}
				case CDisasm6502::MX_A_IMM : {
					std::wstring wsOver;
					uint8_t ui8OverToken = MX_DTK_IMMEDIATE;
					bool bOverAddress = false;
					if ( OperandOverride( _diInstruction, 0, doOp.ui64Value, 8, _dfoOptions, _pdsSymbols, wsOver, ui8OverToken, bOverAddress ) ) {
						wsPart.clear();
						if ( (_dfoOptions.ui64Flags & MX_DFO_IMMEDIATE_MARK) || _dfoOptions.ui8HexStyle == MX_DHS_HASH_DOLLAR ) { wsPart.push_back( L'#' ); }
						wsPart += wsOver;
						AppendToken( _dtText, wsPart, ui8OverToken, MX_DHL_PLAIN, 0 );
						break;
					}
					wsPart.clear();
					if ( _dfoOptions.ui8HexStyle != MX_DHS_HASH_DOLLAR && (_dfoOptions.ui64Flags & MX_DFO_IMMEDIATE_MARK) ) { wsPart.push_back( L'#' ); }
					MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
					dfoCopy.ui64Flags |= MX_DFO_LEADING_ZEROS;
					FormatNumber( doOp.ui64Value, 8, false, true, dfoCopy, wsPart );
					AppendToken( _dtText, wsPart, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, 0 );
					break;
				}
				case CDisasm6502::MX_A_REL : {
					AppendAddress( doOp.ui64Value, 16, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, 0 );
					break;
				}
				case CDisasm6502::MX_A_ZP : {
					AppendAddress( ui64Base, 8, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
					break;
				}
				case CDisasm6502::MX_A_ZPX : {}
				case CDisasm6502::MX_A_ZPY : {
					AppendAddress( ui64Base, 8, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
					Sep();
					Reg( (ui8Mode == CDisasm6502::MX_A_ZPX) ? CDisasm6502::MX_R_X : CDisasm6502::MX_R_Y );
					break;
				}
				case CDisasm6502::MX_A_ABS : {
					if ( doOp.ui8Kind == MX_DOK_ADDRESS ) {
						AppendAddress( doOp.ui64Value, 16, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, 0 );
					}
					else { Absolute(); }
					break;
				}
				case CDisasm6502::MX_A_ABX : {}
				case CDisasm6502::MX_A_ABY : {
					Absolute();
					Sep();
					Reg( (ui8Mode == CDisasm6502::MX_A_ABX) ? CDisasm6502::MX_R_X : CDisasm6502::MX_R_Y );
					break;
				}
				case CDisasm6502::MX_A_IND : {
					Open();
					AppendAddress( ui64Base, 16, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
					Close();
					break;
				}
				case CDisasm6502::MX_A_IZX : {
					Open();
					AppendAddress( ui64Base, 8, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
					Sep();
					Reg( CDisasm6502::MX_R_X );
					Close();
					break;
				}
				case CDisasm6502::MX_A_IZY : {
					Open();
					AppendAddress( ui64Base, 8, _dfoOptions, _pdsSymbols, _dtText, MX_DHL_MEMORY, 0 );
					Close();
					Sep();
					Reg( CDisasm6502::MX_R_Y );
					break;
				}
				default : {}
			}
			return true;
		}
		catch ( ... ) {
			_dtText.Clear();
			return false;
		}
	}

	/**
	 * Gets the name of a mnemonic.
	 *
	 * \param _ui32Mnemonic The CDisasm6502::MX_MNEMONICS value.
	 * \param _ui8Case The case (MX_DIS_CASE).
	 * \return Returns the name, or an empty string for an invalid mnemonic.
	 **/
	std::wstring CDisasm6502Formatter::MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) const {
		if ( _ui32Mnemonic >= CDisasm6502::MX_M_TOTAL || size_t( _ui32Mnemonic ) * 3 + 3 > m_swsNames.size() ) { return std::wstring(); }
		std::wstring wsRet( m_swsNames.c_str() + size_t( _ui32Mnemonic ) * 3, 3 );
		if ( _ui8Case == MX_DCA_LOWER ) { ApplyCase( wsRet, 0, MX_DCA_LOWER ); }
		return wsRet;
	}

	/**
	 * Gets the name of a register.
	 *
	 * \param _ui32Register The CDisasm6502::MX_REGISTERS value.
	 * \param _ui8Case The case (MX_DIS_CASE).
	 * \return Returns the name, or an empty string for an invalid register.
	 **/
	std::wstring CDisasm6502Formatter::RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) {
		std::wstring wsRet;
		switch ( _ui32Register ) {
			case CDisasm6502::MX_R_A : { wsRet.push_back( L'A' ); break; }
			case CDisasm6502::MX_R_X : { wsRet.push_back( L'X' ); break; }
			case CDisasm6502::MX_R_Y : { wsRet.push_back( L'Y' ); break; }
			case CDisasm6502::MX_R_S : { wsRet.push_back( L'S' ); break; }
			case CDisasm6502::MX_R_P : { wsRet.push_back( L'P' ); break; }
			case CDisasm6502::MX_R_PC : {
				wsRet.push_back( L'P' );
				wsRet.push_back( L'C' );
				break;
			}
			default : { return wsRet; }
		}
		if ( _ui8Case == MX_DCA_LOWER ) { ApplyCase( wsRet, 0, MX_DCA_LOWER ); }
		return wsRet;
	}

	/**
	 * Gets the options that give the conventional 6502 look ($1F, #$1F, %00011111, uppercase mnemonics).
	 *
	 * \return Returns the options.
	 **/
	MX_DIS_FORMAT_OPTIONS CDisasm6502Formatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoRet;
		dfoRet.ui8HexStyle = MX_DHS_HASH_DOLLAR;
		dfoRet.ui8BinaryStyle = MX_DBS_PERCENT;
		dfoRet.ui32Syntax = MX_DSY_MOS;
		dfoRet.ui64Flags |= MX_DFO_IMMEDIATE_MARK | MX_DFO_SYMBOLS;
		dfoRet.ui64Flags &= ~uint64_t( MX_DFO_TAB_ARGUMENTS );
		return dfoRet;
	}

	/**
	 * Appends an address: a symbol when one is known, otherwise a number.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Bits The size of the number when no symbol is used (8 or 16).
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText The text to which to append.
	 * \param _ui8Highlight The highlight of the token.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasm6502Formatter::AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand ) {
		if ( _pdsSymbols && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) ) {
			CSecureWString swsName;
			int64_t i64Offset = 0;
			if ( _pdsSymbols->AddressToSymbol( _ui64Address, swsName, i64Offset ) && swsName.size() && i64Offset >= 0 && i64Offset <= 3 ) {
				AppendToken( _dtText, swsName, MX_DTK_SYMBOL, _ui8Highlight, _ui8Operand );
				if ( i64Offset ) {
					std::wstring wsOff;
					wsOff.push_back( L'+' );
					wsOff.push_back( wchar_t( L'0' + i64Offset ) );
					AppendToken( _dtText, wsOff, MX_DTK_OPERATOR, _ui8Highlight, _ui8Operand );
				}
				return;
			}
		}
		std::wstring wsNum;
		MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
		dfoCopy.ui64Flags |= MX_DFO_LEADING_ZEROS;
		FormatNumber( _ui64Address, _ui32Bits, false, false, dfoCopy, wsNum );
		AppendToken( _dtText, wsNum, MX_DTK_ADDRESS, _ui8Highlight, _ui8Operand );
	}

}	// namespace mx
