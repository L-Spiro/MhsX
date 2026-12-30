#include "MXAssembler6502.h"
#include "MXDisasm6502Formatter.h"

#include <algorithm>
#include <cstring>
#include <mutex>


namespace mx {

	CAssembler6502::CAssembler6502( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_6502 ? uint32_t( MX_DA_6502 ) : uint32_t( MX_DA_2A03 ) ) {
	}
	CAssembler6502::~CAssembler6502() {
	}

	// == Functions.
	/**
	 * Assembles one instruction.
	 *
	 * \param _wsText The instruction.
	 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) to assemble.
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Addresses of names, or nullptr.
	 * \param _vModels Receives the encodings, the preferred one first.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if at least one encoding was made.
	 **/
	bool CAssembler6502::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const {
		_vModels.clear();
		_daeError = MX_DIS_ASM_ERROR();
		try {
			if ( !SupportsSyntax( _daoOptions.ui32Syntax ) ) {
				_daeError.ui32Code = MX_DAE_UNSUPPORTED;
				return false;
			}
			const uint64_t ui64Address = _dcContext.ui64Address & 0xFFFF;
			CParser pParser( _wsText, MX_NS_MOS, _pdsSymbols, ui64Address, this );
			MX_LINE lLine;
			if ( !ParseLine( pParser, lLine ) ) {
				_daeError = pParser.Error();
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_SYNTAX; }
				return false;
			}
			const MX_TABLES & tTables = Tables();
			auto aIt = tTables.mByName.find( lLine.wsMnemonic );
			if ( aIt == tTables.mByName.end() ) {
				_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
				_daeError.ui32Column = lLine.ui32MnemonicStart;
				_daeError.ui32Length = std::max<uint32_t>( lLine.ui32MnemonicEnd - lLine.ui32MnemonicStart, 1 );
				return false;
			}
			CDisasm6502 d6Verifier( m_ui32Architecture );
			MX_DIS_DECODE_OPTIONS ddoDecode;
			ddoDecode.ui32Accept = _daoOptions.ui32Accept;
			ddoDecode.ui8Level = MX_DDL_INFO;
			d6Verifier.SetOptions( ddoDecode );
			CDisasm6502 d6Documented( m_ui32Architecture );
			ddoDecode.ui32Accept = _daoOptions.ui32Accept & ~uint32_t( MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE | MX_DAC_RESERVED );
			d6Documented.SetOptions( ddoDecode );
			MX_DIS_CONTEXT dcContext = _dcContext;
			dcContext.ui64Address = ui64Address;
			dcContext.ui32Architecture = m_ui32Architecture;
			uint32_t ui32Reason = MX_DAE_BAD_OPERAND;
			const uint64_t ui64Value = uint64_t( lLine.vValue.i64Constant );
			for ( uint32_t ui32Idx : aIt->second ) {
				if ( ui32Idx >= tTables.vTemplates.size() ) { continue; }
				const MX_TEMPLATE & tTemplate = tTables.vTemplates[ui32Idx];
				uint8_t ui8Mode = lLine.ui8Mode;
				if ( tTemplate.bAccumulator && ui8Mode == MX_WM_ACCUMULATOR ) { ui8Mode = MX_WM_NONE; }
				if ( ui8Mode != tTemplate.ui8Mode ) {
					if ( (ui8Mode == MX_WM_NONE) != (tTemplate.ui8Mode == MX_WM_NONE) && ui32Reason == MX_DAE_BAD_OPERAND ) { ui32Reason = MX_DAE_OPERAND_COUNT; }
					continue;
				}
				uint8_t ui8Bytes[4] = { tTemplate.ui8Opcode, 0, 0, 0 };
				int64_t i64Jump = 0;
				if ( tTemplate.bRelative ) {
					if ( !Fits( ui64Value, 16 ) ) {
						ui32Reason = MX_DAE_TARGET_RANGE;
						continue;
					}
					const int64_t i64Rel = int64_t( int16_t( uint16_t( (ui64Value - (ui64Address + tTemplate.ui8Size)) & 0xFFFF ) ) );
					if ( i64Rel < -128 || i64Rel > 127 ) {
						ui32Reason = MX_DAE_TARGET_RANGE;
						continue;
					}
					ui8Bytes[1] = uint8_t( i64Rel );
					i64Jump = int64_t( (ui64Value & 0xFFFF) - ui64Address );
				}
				else if ( tTemplate.ui8Size == 2 ) {
					const bool bOk = (tTemplate.ui8Mode == MX_WM_IMMEDIATE) ? Fits( ui64Value, 8 ) : ui64Value <= 0xFF;
					if ( !bOk ) {
						if ( tTemplate.ui8Mode == MX_WM_IMMEDIATE ) { ui32Reason = MX_DAE_RANGE; }
						continue;
					}
					ui8Bytes[1] = uint8_t( ui64Value );
				}
				else if ( tTemplate.ui8Size == 3 ) {
					if ( ui64Value > 0xFFFF ) {
						ui32Reason = MX_DAE_RANGE;
						continue;
					}
					ui8Bytes[1] = uint8_t( ui64Value );
					ui8Bytes[2] = uint8_t( ui64Value >> 8 );
				}
				MX_DIS_INSTRUCTION diCheck;
				if ( !d6Verifier.Decode( ui8Bytes, tTemplate.ui8Size, dcContext, MX_DDL_INFO, diCheck ) || diCheck.ui8Size != tTemplate.ui8Size || diCheck.ui32Errors != MX_DER_NONE ) {
					if ( diCheck.ui32Errors & MX_DER_NOT_ACCEPTED ) { ui32Reason = MX_DAE_NOT_ACCEPTED; }
					continue;
				}
				MX_LINE lBack;
				if ( !ReadBack( diCheck, lBack ) || lBack.wsMnemonic != lLine.wsMnemonic || lBack.ui8Mode != tTemplate.ui8Mode ) { continue; }
				if ( tTemplate.ui8Mode != MX_WM_NONE && tTemplate.ui8Mode != MX_WM_ACCUMULATOR ) {
					const uint64_t ui64Mask = (tTemplate.ui8Mode == MX_WM_IMMEDIATE) ? 0xFF : 0xFFFF;
					if ( ((uint64_t( lBack.vValue.i64Constant ) ^ ui64Value) & ui64Mask) != 0 ) { continue; }
				}
				MX_DIS_ASM_MODEL damModel;
				std::memcpy( damModel.ui8Code, ui8Bytes, tTemplate.ui8Size );
				std::memset( damModel.ui8Mask, 0xFF, tTemplate.ui8Size );
				damModel.ui8Size = tTemplate.ui8Size;
				damModel.ui32Form = tTemplate.ui8Opcode;
				MX_DIS_INSTRUCTION diDoc;
				if ( !d6Documented.Decode( ui8Bytes, tTemplate.ui8Size, dcContext, MX_DDL_INFO, diDoc ) || diDoc.ui32Errors != MX_DER_NONE ) { damModel.ui32Form |= 0x80000000U; }
				if ( tTemplate.bRelative ) {
					damModel.ui32Flags |= MX_DAF_RELATIVE | MX_DAF_SHORT;
					damModel.i64JumpOffset = i64Jump;
					damModel.ui8JumpSize = 1;
					damModel.ui8JumpPosition = 1;
				}
				else if ( tTemplate.ui8Size > 1 ) {
					damModel.ui8ConstantSize = uint8_t( tTemplate.ui8Size - 1 );
					damModel.ui32Flags |= (tTemplate.ui8Size == 2) ? MX_DAF_SHORT : MX_DAF_LONG;
				}
				_vModels.push_back( damModel );
			}
			if ( _vModels.empty() ) {
				_daeError.ui32Code = ui32Reason;
				if ( ui32Reason == MX_DAE_OPERAND_COUNT || lLine.ui8Mode == MX_WM_NONE ) {
					_daeError.ui32Column = lLine.ui32MnemonicStart;
					_daeError.ui32Length = std::max<uint32_t>( lLine.ui32MnemonicEnd - lLine.ui32MnemonicStart, 1 );
				}
				else {
					_daeError.ui32Column = lLine.ui32OperandStart;
					_daeError.ui32Length = std::max<uint32_t>( lLine.ui32OperandEnd - lLine.ui32OperandStart, 1 );
				}
				return false;
			}
			size_t sBest = 0;
			const bool bLong = lLine.vValue.ui8Digits > 2 && lLine.ui8Mode != MX_WM_IMMEDIATE;
			for ( size_t I = 1; I < _vModels.size(); ++I ) {
				const bool bDocI = !(_vModels[I].ui32Form & 0x80000000U), bDocBest = !(_vModels[sBest].ui32Form & 0x80000000U);
				if ( bDocI != bDocBest ) {
					if ( bDocI ) { sBest = I; }
					continue;
				}
				const bool bBetter = bLong ? (_vModels[I].ui8Size > _vModels[sBest].ui8Size) : (_vModels[I].ui8Size < _vModels[sBest].ui8Size);
				if ( bBetter ) { sBest = I; }
			}
			_vModels[sBest].ui32Flags |= MX_DAF_PREFERRED;
			for ( auto & damModel : _vModels ) {
				if ( damModel.ui32Form & 0x80000000U ) { damModel.ui32Flags |= MX_DAF_NONSTANDARD; }
				damModel.ui32Form &= 0xFF;
			}
			SortModels( _vModels );
			if ( !_daoOptions.bAllForms && _vModels.size() > 1 ) { _vModels.resize( 1 ); }
			return true;
		}
		catch ( ... ) {
			_vModels.clear();
			_daeError.ui32Code = MX_DAE_INTERNAL;
			return false;
		}
	}

	/**
	 * Gets NOP instructions that fill a space.
	 *
	 * \param _sSize The number of bytes to fill.
	 * \param _dcContext Where and in which mode.
	 * \param _vBytes Receives the bytes (one EAh NOP per byte).
	 * \return Returns true.
	 **/
	bool CAssembler6502::Filler( size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.assign( _sSize, 0xEA );
		return true;
	}

	/**
	 * Gets the encodings, learning them on first use.
	 *
	 * \return Returns the tables.
	 **/
	const CAssembler6502::MX_TABLES & CAssembler6502::Tables() const {
		static MX_TABLES s_tTables[2];
		static std::once_flag s_ofFlags[2];
		const uint32_t ui32Index = m_ui32Architecture == MX_DA_6502 ? 0 : 1;
		std::call_once( s_ofFlags[ui32Index], [&]() { Learn( m_ui32Architecture, s_tTables[ui32Index] ); } );
		return s_tTables[ui32Index];
	}

	/**
	 * Learns the encodings from the decoder.
	 *
	 * \param _ui32Architecture The instruction set.
	 * \param _tTables Receives the encodings.
	 **/
	void CAssembler6502::Learn( uint32_t _ui32Architecture, MX_TABLES &_tTables ) {
		MX_TABLES tNew;
		CDisasm6502 d6Decoder( _ui32Architecture );
		MX_DIS_DECODE_OPTIONS ddoDecode;
		ddoDecode.ui32Accept = MX_DAC_ALL;
		ddoDecode.ui8Level = MX_DDL_INFO;
		d6Decoder.SetOptions( ddoDecode );
		for ( uint32_t ui32Op = 0; ui32Op < 256; ++ui32Op ) {
			const uint8_t ui8Bytes[4] = { uint8_t( ui32Op ), 0x31, 0x42, 0x00 };
			MX_DIS_CONTEXT dcContext;
			dcContext.ui64Address = 0x8000;
			dcContext.ui32Architecture = _ui32Architecture;
			MX_DIS_INSTRUCTION diProbe;
			if ( !d6Decoder.Decode( ui8Bytes, 3, dcContext, MX_DDL_INFO, diProbe ) || diProbe.ui32Errors != MX_DER_NONE || !diProbe.ui8Size || diProbe.ui8Size > 3 ) { continue; }
			MX_LINE lLine;
			if ( !ReadBack( diProbe, lLine ) ) { continue; }
			MX_TEMPLATE tTemplate;
			tTemplate.ui8Opcode = uint8_t( ui32Op );
			tTemplate.ui8Size = diProbe.ui8Size;
			tTemplate.ui8Mode = lLine.ui8Mode;
			tTemplate.bRelative = diProbe.ui8Size == 2 && diProbe.ui8ExplicitOperands && diProbe.oOperands[0].ui8Kind == MX_DOK_ADDRESS;
			tTemplate.bAccumulator = lLine.ui8Mode == MX_WM_NONE && diProbe.ui8ExplicitOperands == 1 && diProbe.oOperands[0].ui8Kind == MX_DOK_REGISTER;
			tNew.mByName[lLine.wsMnemonic].push_back( uint32_t( tNew.vTemplates.size() ) );
			tNew.vTemplates.push_back( tTemplate );
		}
		_tTables = std::move( tNew );
	}

	/**
	 * Parses a line.
	 *
	 * \param _pParser The parser.
	 * \param _lLine Receives the line.
	 * \return Returns true if the line was parsed.
	 **/
	bool CAssembler6502::ParseLine( CParser &_pParser, MX_LINE &_lLine ) {
		_lLine = MX_LINE();
		std::wstring wsWord;
		size_t sStart = 0;
		if ( !_pParser.Word( wsWord, sStart ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
		_lLine.wsMnemonic = wsWord;
		_lLine.ui32MnemonicStart = uint32_t( sStart );
		_lLine.ui32MnemonicEnd = uint32_t( _pParser.Pos() );
		if ( _pParser.End() ) { return true; }
		_pParser.SkipSpaces();
		_lLine.ui32OperandStart = uint32_t( _pParser.Pos() );
		auto fIndex = [&]( wchar_t _wcWhich ) {
			std::wstring wsReg;
			size_t sRegStart = 0;
			const size_t sSave = _pParser.Pos();
			if ( _pParser.Word( wsReg, sRegStart ) && wsReg.size() == 1 && wsReg[0] == _wcWhich ) { return true; }
			_pParser.SetPos( sSave );
			return false;
		};
		std::wstring wsPeek;
		if ( _pParser.PeekWord( wsPeek ) && wsPeek.size() == 1 && wsPeek[0] == L'a' ) {
			const size_t sSave = _pParser.Pos();
			size_t sWord = 0;
			_pParser.Word( wsPeek, sWord );
			if ( _pParser.End() ) {
				_lLine.ui8Mode = MX_WM_ACCUMULATOR;
				_lLine.ui32OperandEnd = uint32_t( _pParser.Pos() );
				return true;
			}
			_pParser.SetPos( sSave );
		}
		if ( _pParser.Take( L'#' ) ) {
			if ( !_pParser.Expression( _lLine.vValue, false ) ) { return false; }
			_lLine.ui8Mode = MX_WM_IMMEDIATE;
		}
		else if ( _pParser.Peek() == L'(' ) {
			const size_t sOpen = _pParser.Pos();
			int32_t i32Depth = 0;
			size_t sClose = SIZE_MAX;
			bool bComma = false;
			for ( size_t I = sOpen; I < _pParser.Text().size(); ++I ) {
				const wchar_t wcC = _pParser.Text()[I];
				if ( wcC == L'(' ) { ++i32Depth; }
				else if ( wcC == L')' ) {
					if ( --i32Depth == 0 ) {
						sClose = I;
						break;
					}
				}
				else if ( wcC == L',' && i32Depth == 1 ) { bComma = true; }
			}
			bool bIndirect = bComma;
			if ( !bIndirect && sClose != SIZE_MAX ) {
				size_t sAfter = sClose + 1;
				while ( sAfter < _pParser.Text().size() && (_pParser.Text()[sAfter] == L' ' || _pParser.Text()[sAfter] == L'\t') ) { ++sAfter; }
				bIndirect = sAfter >= _pParser.Text().size() || _pParser.Text()[sAfter] == L',' || _pParser.Text()[sAfter] == L';';
			}
			if ( bIndirect ) {
				_pParser.Take( L'(' );
				if ( !_pParser.Expression( _lLine.vValue, false ) ) { return false; }
				if ( _pParser.Take( L',' ) ) {
					if ( !fIndex( L'x' ) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _pParser.Pos(), _pParser.Pos() + 1 ); }
					if ( !_pParser.Take( L')' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
					_lLine.ui8Mode = MX_WM_INDIRECT_X;
				}
				else {
					if ( !_pParser.Take( L')' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
					if ( _pParser.Take( L',' ) ) {
						if ( !fIndex( L'y' ) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _pParser.Pos(), _pParser.Pos() + 1 ); }
						_lLine.ui8Mode = MX_WM_INDIRECT_Y;
					}
					else { _lLine.ui8Mode = MX_WM_INDIRECT; }
				}
			}
		}
		if ( _lLine.ui8Mode == MX_WM_NONE ) {
			if ( !_pParser.Expression( _lLine.vValue, false ) ) { return false; }
			_lLine.ui8Mode = MX_WM_ADDRESS;
			if ( _pParser.Take( L',' ) ) {
				if ( fIndex( L'x' ) ) { _lLine.ui8Mode = MX_WM_ADDRESS_X; }
				else if ( fIndex( L'y' ) ) { _lLine.ui8Mode = MX_WM_ADDRESS_Y; }
				else { return _pParser.Fail( MX_DAE_BAD_OPERAND, _pParser.Pos(), _pParser.Pos() + 1 ); }
			}
		}
		_lLine.ui32OperandEnd = uint32_t( _pParser.Pos() );
		if ( !_pParser.End() ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
		return true;
	}

	/**
	 * Formats a decoded instruction and parses the text back.
	 *
	 * \param _diInstruction The instruction.
	 * \param _lLine Receives the line.
	 * \return Returns true if the text was parsed.
	 **/
	bool CAssembler6502::ReadBack( const MX_DIS_INSTRUCTION &_diInstruction, MX_LINE &_lLine ) {
		static const CDisasm6502Formatter s_d6fFormatter;
		static const MX_DIS_FORMAT_OPTIONS s_dfoOptions = []() {
			MX_DIS_FORMAT_OPTIONS dfoOpts = CDisasm6502Formatter::DefaultOptions();
			dfoOpts.ui64Flags &= ~uint64_t( MX_DFO_DUMP | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_ADDRESS | MX_DFO_DIGIT_SEPARATORS );
			dfoOpts.ui8Radix = MX_DRX_HEX;
			dfoOpts.ui8HexStyle = MX_DHS_HASH_DOLLAR;
			dfoOpts.ui8BranchStyle = MX_DBR_ABSOLUTE;
			return dfoOpts;
		}();
		MX_DIS_TEXT dtText;
		if ( !s_d6fFormatter.Format( _diInstruction, s_dfoOptions, nullptr, dtText ) ) { return false; }
		CParser pParser( dtText.wsText, MX_NS_MOS, nullptr, _diInstruction.ui64Address, nullptr );
		return ParseLine( pParser, _lLine );
	}

}	// namespace mx
