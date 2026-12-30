#include "MXAssemblerPs2Vu.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmPs2VuFormatter.h"

#include <cstring>
#include <cwchar>


namespace mx {

	namespace {

		/**
		 * Determines whether a character separates words.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for spaces, tabs, and no-break spaces.
		 **/
		inline bool													IsSpace( wchar_t _wcChar ) { return _wcChar == L' ' || _wcChar == L'\t' || _wcChar == wchar_t( 0x00A0 ); }

		/**
		 * Determines whether a character can be part of a mnemonic.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for letters, digits, dots, and brackets.
		 **/
		inline bool													IsMnemonicChar( wchar_t _wcChar ) {
			return (_wcChar >= L'a' && _wcChar <= L'z') || (_wcChar >= L'A' && _wcChar <= L'Z') || (_wcChar >= L'0' && _wcChar <= L'9') || _wcChar == L'.' || _wcChar == L'[' || _wcChar == L']' || _wcChar == L'_';
		}

		/**
		 * Gets the position of a field letter (x, y, z, w).
		 *
		 * \param _wcChar The letter.
		 * \return Returns 0-3, or -1.
		 **/
		inline int32_t												Lane( wchar_t _wcChar ) {
			switch ( _wcChar ) {
				case L'x' : { return 0; }
				case L'y' : { return 1; }
				case L'z' : { return 2; }
				case L'w' : { return 3; }
				default : { return -1; }
			}
		}

		/**
		 * Makes the word of a special operation (functions 60-63) from its index.
		 *
		 * \param _ui32Index (fd << 2) | (function & 3).
		 * \return Returns the word.
		 **/
		inline uint32_t												SpecialWord( uint32_t _ui32Index ) { return 0x3C | (_ui32Index & 3) | ((_ui32Index >> 2) << 6); }

	}	// namespace

	CAssemblerPs2Vu::CAssemblerPs2Vu() {
	}
	CAssemblerPs2Vu::~CAssemblerPs2Vu() {
	}

	// == Functions.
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
	bool CAssemblerPs2Vu::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const {
		_vModels.clear();
		_daeError = MX_DIS_ASM_ERROR();
		try {
			if ( !SupportsSyntax( _daoOptions.ui32Syntax ) ) {
				_daeError.ui32Code = MX_DAE_UNSUPPORTED;
				return false;
			}
			std::wstring wsLine = _wsText;
			const size_t sComment = wsLine.find( L';' );
			if ( sComment != std::wstring::npos ) { wsLine.resize( sComment ); }
			size_t sStart = 0;
			while ( sStart < wsLine.size() && IsSpace( wsLine[sStart] ) ) { ++sStart; }
			size_t sEnd = wsLine.size();
			while ( sEnd > sStart && IsSpace( wsLine[sEnd-1] ) ) { --sEnd; }
			if ( sStart >= sEnd ) {
				_daeError.ui32Code = MX_DAE_SYNTAX;
				return false;
			}
			size_t sSplit = wsLine.find( L'|', sStart );
			size_t sLowerStart = std::wstring::npos;
			size_t sUpperEnd = sEnd;
			if ( sSplit != std::wstring::npos && sSplit < sEnd ) {
				sUpperEnd = sSplit;
				sLowerStart = sSplit + 1;
				while ( sLowerStart < sEnd && IsSpace( wsLine[sLowerStart] ) ) { ++sLowerStart; }
			}
			else {
				size_t sAfter = sStart;
				while ( sAfter < sEnd && IsMnemonicChar( wsLine[sAfter] ) ) { ++sAfter; }
				sLowerStart = FindLower( wsLine, sAfter );
				if ( sLowerStart != std::wstring::npos && sLowerStart < sEnd ) { sUpperEnd = sLowerStart; }
				else { sLowerStart = std::wstring::npos; }
			}
			while ( sUpperEnd > sStart && IsSpace( wsLine[sUpperEnd-1] ) ) { --sUpperEnd; }

			uint32_t ui32Upper = CDisasmPs2Vu::MX_E_UPPER_NOP;
			uint32_t ui32Lower = CDisasmPs2Vu::MX_E_LOWER_NOP;
			uint32_t ui32Flags = 0;
			if ( sLowerStart == std::wstring::npos ) {
				uint32_t ui32Word = 0, ui32F = 0;
				MX_DIS_ASM_ERROR daeUpper;
				if ( AssembleHalf( wsLine, sStart, sEnd, true, _dcContext, _pdsSymbols, ui32Word, ui32F, daeUpper ) ) {
					ui32Upper = ui32Word;
					ui32Flags = ui32F;
				}
				else if ( AssembleHalf( wsLine, sStart, sEnd, false, _dcContext, _pdsSymbols, ui32Word, ui32F, _daeError ) ) {
					ui32Lower = ui32Word;
					ui32Flags = ui32F;
					_daeError = MX_DIS_ASM_ERROR();
				}
				else {
					if ( daeUpper.ui32Code != MX_DAE_UNKNOWN_MNEMONIC || _daeError.ui32Code == MX_DAE_UNKNOWN_MNEMONIC ) { _daeError = daeUpper; }
					return false;
				}
			}
			else {
				uint32_t ui32F = 0;
				if ( !AssembleHalf( wsLine, sStart, sUpperEnd, true, _dcContext, _pdsSymbols, ui32Upper, ui32Flags, _daeError ) ) { return false; }
				if ( !AssembleHalf( wsLine, sLowerStart, sEnd, false, _dcContext, _pdsSymbols, ui32Lower, ui32F, _daeError ) ) { return false; }
				ui32Flags |= ui32F;
			}
			ui32Upper |= ui32Flags;
			MX_DIS_ASM_MODEL damModel;
			for ( uint32_t I = 0; I < 4; ++I ) {
				damModel.ui8Code[I] = uint8_t( ui32Lower >> (I * 8) );
				damModel.ui8Code[4+I] = uint8_t( ui32Upper >> (I * 8) );
			}
			std::memset( damModel.ui8Mask, 0xFF, 8 );
			damModel.ui8Size = 8;
			damModel.ui32Flags = MX_DAF_PREFERRED;
			CDisasmPs2Vu dvCheck;
			MX_DIS_INSTRUCTION diCheck;
			dvCheck.Decode( damModel.ui8Code, 8, _dcContext, MX_DDL_INFO, diCheck );
			if ( diCheck.ui32Errors & (MX_DER_BAD_OPCODE | MX_DER_RESERVED) ) {
				_daeError.ui32Code = MX_DAE_BAD_OPERAND;
				_daeError.ui32Column = uint32_t( sStart );
				_daeError.ui32Length = uint32_t( sEnd - sStart );
				return false;
			}
			damModel.ui32Form = diCheck.ui32Form;
			if ( diCheck.ui8TargetCount ) {
				damModel.ui32Flags |= MX_DAF_RELATIVE;
				damModel.i64JumpOffset = int64_t( diCheck.ui64Targets[0] - _dcContext.ui64Address );
			}
			_vModels.push_back( damModel );
			return true;
		}
		catch ( ... ) {
			_vModels.clear();
			_daeError.ui32Code = MX_DAE_INTERNAL;
			return false;
		}
	}

	/**
	 * Makes NOP pairs.
	 *
	 * \param _sSize The number of bytes.
	 * \param _dcContext The context.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true.
	 **/
	bool CAssemblerPs2Vu::Filler( size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.assign( _sSize, 0 );
		for ( size_t I = 0; I + 8 <= _sSize; I += 8 ) {
			for ( uint32_t J = 0; J < 4; ++J ) {
				_vBytes[I+J] = uint8_t( uint32_t( CDisasmPs2Vu::MX_E_LOWER_NOP ) >> (J * 8) );
				_vBytes[I+4+J] = uint8_t( uint32_t( CDisasmPs2Vu::MX_E_UPPER_NOP ) >> (J * 8) );
			}
		}
		return true;
	}

	/**
	 * Gets the operations by name (learned once, on first use).
	 *
	 * \return Returns the tables.
	 **/
	const CAssemblerPs2Vu::MX_TABLES & CAssemblerPs2Vu::Tables() {
		static const MX_TABLES tTablesStatic = []() {
			MX_TABLES tTables;
			try {
				auto fName = []( uint32_t _ui32Word, const CDisasmPs2Vu::MX_OP &_oOp ) {
					std::wstring wsName = CDisasmPs2VuFormatter::OperationName( _ui32Word & ~(0xFU << 21), _oOp.ui8Mnemonic, _oOp.ui8Form, false, MX_DCA_LOWER );
					const size_t sDot = wsName.find( L'.' );
					if ( sDot != std::wstring::npos ) { wsName.resize( sDot ); }
					return wsName;
				};
				auto fAdd = [&]( std::map<std::wstring, std::vector<MX_TEMPLATE>> &_mMap, uint32_t _ui32Word, const CDisasmPs2Vu::MX_OP &_oOp ) {
					if ( _oOp.ui8Mnemonic == CDisasmPs2Vu::MX_M_INVALID ) { return; }
					MX_TEMPLATE tTemplate;
					tTemplate.ui32Word = _ui32Word;
					tTemplate.ui8Mnemonic = _oOp.ui8Mnemonic;
					tTemplate.ui8Form = _oOp.ui8Form;
					tTemplate.bUpper = CDisasmPs2Vu::IsUpper( _oOp.ui8Mnemonic );
					_mMap[fName( _ui32Word, _oOp )].push_back( tTemplate );
				};
				for ( uint32_t I = 0; I < 48; ++I ) {
					fAdd( tTables.mMicro, I, CDisasmPs2Vu::UpperOp( I ) );
					fAdd( tTables.mMacro, I, CDisasmPs2Vu::MacroOp( I ) );
					fAdd( tTables.mMicro, SpecialWord( I ), CDisasmPs2Vu::UpperOp( SpecialWord( I ) ) );
					fAdd( tTables.mMacro, SpecialWord( I ), CDisasmPs2Vu::MacroOp( SpecialWord( I ) ) );
				}
				for ( uint32_t I = 0; I < 128; ++I ) {
					if ( I != 0x40 ) { fAdd( tTables.mMicro, I << 25, CDisasmPs2Vu::LowerOp( I << 25 ) ); }
				}
				for ( uint32_t I = 0x30; I < 0x3C; ++I ) { fAdd( tTables.mMicro, 0x80000000U | I, CDisasmPs2Vu::LowerOp( 0x80000000U | I ) ); }
				for ( uint32_t I = 48; I < 128; ++I ) { fAdd( tTables.mMicro, 0x80000000U | SpecialWord( I ), CDisasmPs2Vu::LowerOp( 0x80000000U | SpecialWord( I ) ) ); }
				for ( uint32_t I = 48; I < 60; ++I ) { fAdd( tTables.mMacro, I, CDisasmPs2Vu::MacroOp( I ) ); }
				for ( uint32_t I = 48; I < 68; ++I ) { fAdd( tTables.mMacro, SpecialWord( I ), CDisasmPs2Vu::MacroOp( SpecialWord( I ) ) ); }
			}
			catch ( ... ) {}
			return tTables;
		}();
		return tTablesStatic;
	}

	/**
	 * Splits operands at commas outside parentheses.
	 *
	 * \param _wsLine The line.
	 * \param _sStart The first character of the operands.
	 * \param _sEnd One past the last character of the operands.
	 * \param _vOperands Receives the operands.
	 **/
	void CAssemblerPs2Vu::SplitOperands( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, std::vector<MX_OPERAND> &_vOperands ) {
		_vOperands.clear();
		_sEnd = std::min( _sEnd, _wsLine.size() );
		size_t sPos = _sStart;
		while ( sPos < _sEnd && IsSpace( _wsLine[sPos] ) ) { ++sPos; }
		if ( sPos >= _sEnd ) { return; }
		int32_t i32Depth = 0;
		size_t sBegin = sPos;
		for ( size_t I = sPos; I <= _sEnd; ++I ) {
			const wchar_t wcC = I < _sEnd ? _wsLine[I] : L',';
			if ( wcC == L'(' ) { ++i32Depth; }
			else if ( wcC == L')' ) { --i32Depth; }
			if ( (wcC == L',' && i32Depth <= 0) || I == _sEnd ) {
				size_t sA = sBegin, sB = I;
				while ( sA < sB && IsSpace( _wsLine[sA] ) ) { ++sA; }
				while ( sB > sA && IsSpace( _wsLine[sB-1] ) ) { --sB; }
				MX_OPERAND oOp;
				oOp.wsText = Lower( _wsLine.substr( sA, sB - sA ) );
				oOp.ui32Start = uint32_t( sA );
				oOp.ui32End = uint32_t( sB );
				_vOperands.push_back( oOp );
				sBegin = I + 1;
			}
		}
	}

	/**
	 * Splits a mnemonic into its name and destination mask (add.xyz).
	 *
	 * \param _wsMnemonic The mnemonic, lowercase.
	 * \param _wsName Receives the name.
	 * \param _ui8Dest Receives the mask (bit 3: x through bit 0: w), or 0xFF if there is none.
	 * \return Returns false if the mask is not made of x, y, z, and w in order.
	 **/
	bool CAssemblerPs2Vu::SplitDest( const std::wstring &_wsMnemonic, std::wstring &_wsName, uint8_t &_ui8Dest ) {
		_ui8Dest = 0xFF;
		const size_t sDot = _wsMnemonic.rfind( L'.' );
		if ( sDot == std::wstring::npos ) {
			_wsName = _wsMnemonic;
			return true;
		}
		_wsName = _wsMnemonic.substr( 0, sDot );
		uint8_t ui8Mask = 0;
		int32_t i32Last = -1;
		for ( size_t I = sDot + 1; I < _wsMnemonic.size(); ++I ) {
			const int32_t i32Lane = Lane( _wsMnemonic[I] );
			if ( i32Lane <= i32Last ) { return false; }
			ui8Mask |= uint8_t( 8U >> i32Lane );
			i32Last = i32Lane;
		}
		_ui8Dest = ui8Mask;
		return true;
	}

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
	bool CAssemblerPs2Vu::EncodeOp( const MX_TEMPLATE &_tTemplate, uint8_t _ui8Dest, const std::vector<MX_OPERAND> &_vOperands, const std::wstring &/*_wsLine*/,
		const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols, const CAssemblerBase * _pabOwner, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) {
		uint32_t ui32Word = _tTemplate.ui32Word;
		const uint8_t ui8M = _tTemplate.ui8Mnemonic;
		const uint8_t ui8Form = _tTemplate.ui8Form;
		auto fFail = [&]( uint32_t _ui32Code, size_t _sOp ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sOp < _vOperands.size() ) {
				_daeError.ui32Column = _vOperands[_sOp].ui32Start;
				_daeError.ui32Length = std::max<uint32_t>( _vOperands[_sOp].ui32End - _vOperands[_sOp].ui32Start, 1 );
			}
			return false;
		};
		std::wstring wsDestLetters;
		uint8_t ui8Dest = _ui8Dest;
		if ( CDisasmPs2Vu::HasDest( ui8M ) ) {
			if ( ui8Dest == 0xFF ) {
				if ( ui8M == CDisasmPs2Vu::MX_M_CLIP || ui8M == CDisasmPs2Vu::MX_M_OPMULA || ui8M == CDisasmPs2Vu::MX_M_OPMSUB ) { ui8Dest = 0xE; }
				else if ( ui8M == CDisasmPs2Vu::MX_M_ILW || ui8M == CDisasmPs2Vu::MX_M_ISW || ui8M == CDisasmPs2Vu::MX_M_ILWR || ui8M == CDisasmPs2Vu::MX_M_ISWR ) { ui8Dest = 8; }
				else { ui8Dest = 0xF; }
			}
			ui32Word |= uint32_t( ui8Dest & 0xF ) << 21;
			const wchar_t wcLetters[4] = { L'x', L'y', L'z', L'w' };
			for ( uint32_t I = 0; I < 4; ++I ) {
				if ( ui8Dest & (8U >> I) ) { wsDestLetters.push_back( wcLetters[I] ); }
			}
		}
		else if ( ui8Dest != 0xFF ) { return fFail( MX_DAE_SYNTAX, SIZE_MAX ); }

		auto fCount = [&]( size_t _sCount ) {
			if ( _vOperands.size() != _sCount ) {
				_daeError.ui32Code = MX_DAE_OPERAND_COUNT;
				return false;
			}
			return true;
		};
		auto fVf = [&]( size_t _sOp, uint32_t _ui32Shift, int32_t _i32Lane, uint32_t _ui32LaneShift ) {
			uint32_t ui32Index = 0;
			std::wstring wsSuffix;
			if ( _sOp >= _vOperands.size() || !ParseVf( _vOperands[_sOp].wsText, ui32Index, wsSuffix ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			if ( _ui32LaneShift ) {
				if ( wsSuffix.size() != 1 || Lane( wsSuffix[0] ) < 0 ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
				ui32Word |= uint32_t( Lane( wsSuffix[0] ) ) << _ui32LaneShift;
			}
			else if ( _i32Lane >= 0 ) {
				if ( !wsSuffix.empty() && !(wsSuffix.size() == 1 && Lane( wsSuffix[0] ) == _i32Lane) && wsSuffix != wsDestLetters ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			}
			else if ( !wsSuffix.empty() && wsSuffix != wsDestLetters ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Index << _ui32Shift;
			return true;
		};
		auto fVi = [&]( size_t _sOp, uint32_t _ui32Shift ) {
			uint32_t ui32Index = 0;
			if ( _sOp >= _vOperands.size() || !ParseVi( _vOperands[_sOp].wsText, ui32Index ) || ui32Index > 15 ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Index << _ui32Shift;
			return true;
		};
		const CDisasmPs2VuFormatter::MX_NAMES & nNames = CDisasmPs2VuFormatter::Names();
		auto fWord = [&]( size_t _sOp, const CSecureWString &_swsName ) {
			if ( _sOp >= _vOperands.size() ) { return fFail( MX_DAE_OPERAND_COUNT, _sOp ); }
			std::wstring wsBare = Bare( _vOperands[_sOp].wsText );
			const std::wstring wsName = Lower( _swsName );
			const size_t sLen = wsName.size();
			if ( !sLen ) { return fFail( MX_DAE_INTERNAL, _sOp ); }
			if ( wsBare.size() > sLen && wsBare.compare( 0, sLen, wsName ) == 0 && wsBare.substr( sLen ) == wsDestLetters ) { wsBare.resize( sLen ); }
			if ( wsBare != wsName ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			return true;
		};
		auto fNum = [&]( size_t _sOp, int64_t &_i64Value ) {
			if ( _sOp >= _vOperands.size() || !ParseNumber( _vOperands[_sOp].wsText, _dcContext, _pdsSymbols, _pabOwner, _i64Value ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			return true;
		};
		auto fRange = [&]( size_t _sOp, int64_t _i64Value, int64_t _i64Min, int64_t _i64Max ) {
			if ( _i64Value < _i64Min || _i64Value > _i64Max ) { return fFail( MX_DAE_RANGE, _sOp ); }
			return true;
		};
		auto fMem = [&]( size_t _sOp, uint32_t _ui32BaseShift, int32_t _i32Inc, bool _bDisp ) {
			if ( _sOp >= _vOperands.size() ) { return fFail( MX_DAE_OPERAND_COUNT, _sOp ); }
			const std::wstring & wsT = _vOperands[_sOp].wsText;
			const size_t sOpen = wsT.find( L'(' );
			if ( sOpen == std::wstring::npos || wsT.empty() || wsT.back() != L')' ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			std::wstring wsInside = wsT.substr( sOpen + 1, wsT.size() - sOpen - 2 );
			while ( !wsInside.empty() && IsSpace( wsInside.back() ) ) { wsInside.pop_back(); }
			while ( !wsInside.empty() && IsSpace( wsInside.front() ) ) { wsInside.erase( 0, 1 ); }
			if ( _i32Inc > 0 ) {
				if ( wsInside.size() < 2 || wsInside.compare( wsInside.size() - 2, 2, std::wstring( 2, L'+' ) ) != 0 ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
				wsInside.resize( wsInside.size() - 2 );
			}
			else if ( _i32Inc < 0 ) {
				if ( wsInside.size() < 2 || wsInside.compare( 0, 2, std::wstring( 2, L'-' ) ) != 0 ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
				wsInside.erase( 0, 2 );
			}
			uint32_t ui32Base = 0;
			if ( !ParseVi( wsInside, ui32Base ) || ui32Base > 15 ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Base << _ui32BaseShift;
			std::wstring wsDisp = wsT.substr( 0, sOpen );
			while ( !wsDisp.empty() && IsSpace( wsDisp.back() ) ) { wsDisp.pop_back(); }
			if ( !_bDisp ) {
				if ( !wsDisp.empty() ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
				return true;
			}
			int64_t i64Disp = 0;
			if ( !wsDisp.empty() && !ParseNumber( wsDisp, _dcContext, _pdsSymbols, _pabOwner, i64Disp ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			if ( !fRange( _sOp, i64Disp, -1024, 1023 ) ) { return false; }
			ui32Word |= uint32_t( i64Disp ) & 0x7FF;
			return true;
		};
		auto fTarget = [&]( size_t _sOp ) {
			int64_t i64Target = 0;
			if ( !fNum( _sOp, i64Target ) ) { return false; }
			int64_t i64Rel = i64Target - int64_t( _dcContext.ui64Address + 8 );
			if ( _dcContext.ui64Address < 0x4000 ) {
				i64Rel &= 0x3FFF;
				if ( i64Rel >= 0x2000 ) { i64Rel -= 0x4000; }
			}
			if ( i64Rel & 7 ) { return fFail( MX_DAE_TARGET_RANGE, _sOp ); }
			i64Rel /= 8;
			if ( i64Rel < -1024 || i64Rel > 1023 ) { return fFail( MX_DAE_TARGET_RANGE, _sOp ); }
			ui32Word |= uint32_t( i64Rel ) & 0x7FF;
			return true;
		};
		const int32_t i32Bc = int32_t( _tTemplate.ui32Word & 3 );
		int64_t i64Value = 0;
		switch ( ui8Form ) {
			case CDisasmPs2Vu::MX_F_NONE : {
				if ( !fCount( 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_U_BC : {
				if ( !fCount( 3 ) || !fVf( 0, 6, -1, 0 ) || !fVf( 1, 11, -1, 0 ) || !fVf( 2, 16, i32Bc, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_U_Q : {}
			case CDisasmPs2Vu::MX_F_U_I : {
				if ( !fCount( 3 ) || !fVf( 0, 6, -1, 0 ) || !fVf( 1, 11, -1, 0 ) || !fWord( 2, ui8Form == CDisasmPs2Vu::MX_F_U_Q ? nNames.swsQ : nNames.swsI ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_U_REG : {
				if ( !fCount( 3 ) || !fVf( 0, 6, -1, 0 ) || !fVf( 1, 11, -1, 0 ) || !fVf( 2, 16, -1, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_UA_BC : {
				if ( !fCount( 3 ) || !fWord( 0, nNames.swsAcc ) || !fVf( 1, 11, -1, 0 ) || !fVf( 2, 16, i32Bc, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_UA_Q : {}
			case CDisasmPs2Vu::MX_F_UA_I : {
				if ( !fCount( 3 ) || !fWord( 0, nNames.swsAcc ) || !fVf( 1, 11, -1, 0 ) || !fWord( 2, ui8Form == CDisasmPs2Vu::MX_F_UA_Q ? nNames.swsQ : nNames.swsI ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_UA_REG : {
				if ( !fCount( 3 ) || !fWord( 0, nNames.swsAcc ) || !fVf( 1, 11, -1, 0 ) || !fVf( 2, 16, -1, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_U_FT_FS : {}
			case CDisasmPs2Vu::MX_F_L_MOVE : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fVf( 1, 11, -1, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_U_CLIP : {
				if ( !fCount( 2 ) || !fVf( 0, 11, -1, 0 ) || !fVf( 1, 16, 3, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_LQ : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fMem( 1, 11, 0, true ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_SQ : {
				if ( !fCount( 2 ) || !fVf( 0, 11, -1, 0 ) || !fMem( 1, 16, 0, true ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_ILW : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fMem( 1, 11, 0, true ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IMM15 : {
				if ( !fCount( 3 ) || !fVi( 0, 16 ) || !fVi( 1, 11 ) || !fNum( 2, i64Value ) || !fRange( 2, i64Value, 0, 0x7FFF ) ) { return false; }
				ui32Word |= (uint32_t( i64Value ) & 0x7FF) | ((uint32_t( i64Value ) >> 11) << 21);
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IMM5 : {
				if ( !fCount( 3 ) || !fVi( 0, 16 ) || !fVi( 1, 11 ) || !fNum( 2, i64Value ) || !fRange( 2, i64Value, -16, 15 ) ) { return false; }
				ui32Word |= (uint32_t( i64Value ) & 0x1F) << 6;
				break;
			}
			case CDisasmPs2Vu::MX_F_L_REG3 : {
				if ( !fCount( 3 ) || !fVi( 0, 6 ) || !fVi( 1, 11 ) || !fVi( 2, 16 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_FC24 : {
				uint32_t ui32Vi = 0;
				if ( !fCount( 2 ) ) { return false; }
				if ( !ParseVi( _vOperands[0].wsText, ui32Vi ) || ui32Vi != 1 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( !fNum( 1, i64Value ) || !fRange( 1, i64Value, 0, 0xFFFFFF ) ) { return false; }
				ui32Word |= uint32_t( i64Value ) & 0xFFFFFF;
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IMM24 : {
				if ( !fCount( 1 ) || !fNum( 0, i64Value ) || !fRange( 0, i64Value, 0, 0xFFFFFF ) ) { return false; }
				ui32Word |= uint32_t( i64Value ) & 0xFFFFFF;
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IT : {
				if ( !fCount( 1 ) || !fVi( 0, 16 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_FS12 : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fNum( 1, i64Value ) || !fRange( 1, i64Value, 0, 0xFFF ) ) { return false; }
				ui32Word |= (uint32_t( i64Value ) & 0x7FF) | (((uint32_t( i64Value ) >> 11) & 1) << 21);
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IMM12 : {
				if ( !fCount( 1 ) || !fNum( 0, i64Value ) || !fRange( 0, i64Value, 0, 0xFFF ) ) { return false; }
				ui32Word |= (uint32_t( i64Value ) & 0x7FF) | (((uint32_t( i64Value ) >> 11) & 1) << 21);
				break;
			}
			case CDisasmPs2Vu::MX_F_L_FM : {}
			case CDisasmPs2Vu::MX_F_L_JALR : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fVi( 1, 11 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_B : {
				if ( !fCount( 1 ) || !fTarget( 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_BAL : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fTarget( 1 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_JR : {}
			case CDisasmPs2Vu::MX_F_L_IS : {
				if ( !fCount( 1 ) || !fVi( 0, 11 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IB2 : {
				if ( !fCount( 3 ) || !fVi( 0, 16 ) || !fVi( 1, 11 ) || !fTarget( 2 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_IB1 : {
				if ( !fCount( 2 ) || !fVi( 0, 11 ) || !fTarget( 1 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_LQI : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fMem( 1, 11, 1, false ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_SQI : {
				if ( !fCount( 2 ) || !fVf( 0, 11, -1, 0 ) || !fMem( 1, 16, 1, false ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_LQD : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fMem( 1, 11, -1, false ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_SQD : {
				if ( !fCount( 2 ) || !fVf( 0, 11, -1, 0 ) || !fMem( 1, 16, -1, false ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_DIV : {
				if ( !fCount( 3 ) || !fWord( 0, nNames.swsQ ) || !fVf( 1, 11, -1, 21 ) || !fVf( 2, 16, -1, 23 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_SQRT : {
				if ( !fCount( 2 ) || !fWord( 0, nNames.swsQ ) || !fVf( 1, 16, -1, 23 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_MTIR : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fVf( 1, 11, -1, 21 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_MFIR : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fVi( 1, 11 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_ILWR : {
				if ( !fCount( 2 ) || !fVi( 0, 16 ) || !fMem( 1, 11, 0, false ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_RGET : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fWord( 1, nNames.swsR ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_RINIT : {
				if ( !fCount( 2 ) || !fWord( 0, nNames.swsR ) || !fVf( 1, 11, -1, 21 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_MFP : {
				if ( !fCount( 2 ) || !fVf( 0, 16, -1, 0 ) || !fWord( 1, nNames.swsP ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_EFU_V : {
				if ( !fCount( 2 ) || !fWord( 0, nNames.swsP ) || !fVf( 1, 11, -1, 0 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_EFU_S : {
				if ( !fCount( 2 ) || !fWord( 0, nNames.swsP ) || !fVf( 1, 11, -1, 21 ) ) { return false; }
				break;
			}
			case CDisasmPs2Vu::MX_F_L_CALLMS : {
				if ( !fCount( 1 ) || !fNum( 0, i64Value ) || !fRange( 0, i64Value, 0, 0x7FFF * 8 ) ) { return false; }
				if ( i64Value & 7 ) { return fFail( MX_DAE_RANGE, 0 ); }
				ui32Word |= (uint32_t( i64Value / 8 ) & 0x7FFF) << 6;
				break;
			}
			case CDisasmPs2Vu::MX_F_L_CALLMSR : {
				if ( _vOperands.size() > 1 ) { return fFail( MX_DAE_OPERAND_COUNT, 1 ); }
				if ( _vOperands.size() == 1 ) {
					uint32_t ui32Vi = 0;
					if ( !ParseVi( _vOperands[0].wsText, ui32Vi ) || (ui32Vi != 27 && ui32Vi != 0) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				}
				break;
			}
			default : {
				_daeError.ui32Code = MX_DAE_UNSUPPORTED;
				return false;
			}
		}
		_ui32Word = ui32Word;
		return true;
	}

	/**
	 * Reads a VF register (vf1, $vf01, vf3x).
	 *
	 * \param _wsText The text, lowercase.
	 * \param _ui32Index Receives the number.
	 * \param _wsSuffix Receives the letters after the number.
	 * \return Returns true if the text is a VF register.
	 **/
	bool CAssemblerPs2Vu::ParseVf( const std::wstring &_wsText, uint32_t &_ui32Index, std::wstring &_wsSuffix ) {
		const std::wstring wsT = Bare( _wsText );
		if ( wsT.size() < 3 || wsT[0] != L'v' || wsT[1] != L'f' ) { return false; }
		size_t sPos = 2;
		uint32_t ui32Value = 0;
		size_t sDigits = 0;
		while ( sPos < wsT.size() && wsT[sPos] >= L'0' && wsT[sPos] <= L'9' && sDigits < 3 ) {
			ui32Value = ui32Value * 10 + uint32_t( wsT[sPos] - L'0' );
			++sPos;
			++sDigits;
		}
		if ( !sDigits || ui32Value > 31 ) { return false; }
		_wsSuffix = wsT.substr( sPos );
		for ( wchar_t wcC : _wsSuffix ) {
			if ( Lane( wcC ) < 0 ) { return false; }
		}
		_ui32Index = ui32Value;
		return true;
	}

	/**
	 * Reads a VI or VU control register (vi1, $vi01, status, cmsar0, vi27).
	 *
	 * \param _wsText The text, lowercase.
	 * \param _ui32Index Receives the number (0-31; 16-31 are the control registers).
	 * \return Returns true if the text is a VI or control register.
	 **/
	bool CAssemblerPs2Vu::ParseVi( const std::wstring &_wsText, uint32_t &_ui32Index ) {
		const std::wstring wsT = Bare( _wsText );
		if ( wsT.size() >= 3 && wsT[0] == L'v' && wsT[1] == L'i' ) {
			uint32_t ui32Value = 0;
			size_t sDigits = 0;
			for ( size_t I = 2; I < wsT.size(); ++I ) {
				if ( wsT[I] < L'0' || wsT[I] > L'9' || sDigits >= 3 ) { return false; }
				ui32Value = ui32Value * 10 + uint32_t( wsT[I] - L'0' );
				++sDigits;
			}
			if ( !sDigits || ui32Value > 31 ) { return false; }
			_ui32Index = ui32Value;
			return true;
		}
		const CDisasmPs2VuFormatter::MX_NAMES & nNames = CDisasmPs2VuFormatter::Names();
		for ( size_t I = 0; I < nNames.vControl.size(); ++I ) {
			if ( !nNames.vControl[I].empty() && Lower( nNames.vControl[I] ) == wsT ) {
				_ui32Index = uint32_t( 16 + I );
				return true;
			}
		}
		return false;
	}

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
	bool CAssemblerPs2Vu::ParseNumber( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols, const CAssemblerBase * _pabOwner,
		int64_t &_i64Value ) {
		if ( _wsText.empty() ) { return false; }
		CParser pParser( _wsText, MX_NS_MOS, _pdsSymbols, _dcContext.ui64Address, _pabOwner );
		MX_VALUE vValue;
		if ( !pParser.Expression( vValue, false ) || vValue.ui8Terms ) { return false; }
		pParser.SkipSpaces();
		if ( !pParser.End() ) { return false; }
		_i64Value = vValue.i64Constant;
		return true;
	}

	/**
	 * Removes a leading $ and spaces.
	 *
	 * \param _wsText The text.
	 * \return Returns the text without them.
	 **/
	std::wstring CAssemblerPs2Vu::Bare( const std::wstring &_wsText ) {
		size_t sA = 0, sB = _wsText.size();
		while ( sA < sB && IsSpace( _wsText[sA] ) ) { ++sA; }
		while ( sB > sA && IsSpace( _wsText[sB-1] ) ) { --sB; }
		if ( sA < sB && _wsText[sA] == L'$' ) { ++sA; }
		return _wsText.substr( sA, sB - sA );
	}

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
	bool CAssemblerPs2Vu::AssembleHalf( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, bool _bUpper, const MX_DIS_CONTEXT &_dcContext,
		const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, uint32_t &_ui32Flags, MX_DIS_ASM_ERROR &_daeError ) const {
		_ui32Flags = 0;
		_daeError = MX_DIS_ASM_ERROR();
		size_t sPos = _sStart;
		while ( sPos < _sEnd && IsSpace( _wsLine[sPos] ) ) { ++sPos; }
		const size_t sMnStart = sPos;
		while ( sPos < _sEnd && IsMnemonicChar( _wsLine[sPos] ) ) { ++sPos; }
		std::wstring wsMn = Lower( _wsLine.substr( sMnStart, sPos - sMnStart ) );
		auto fBadMnemonic = [&]() {
			_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
			_daeError.ui32Column = uint32_t( sMnStart );
			_daeError.ui32Length = uint32_t( std::max<size_t>( sPos - sMnStart, 1 ) );
			return false;
		};
		while ( !wsMn.empty() && wsMn.back() == L']' ) {
			const size_t sOpen = wsMn.rfind( L'[' );
			if ( sOpen == std::wstring::npos || sOpen + 3 != wsMn.size() || !_bUpper ) { return fBadMnemonic(); }
			switch ( wsMn[sOpen+1] ) {
				case L'e' : { _ui32Flags |= CDisasmPs2Vu::MX_U_E; break; }
				case L'm' : { _ui32Flags |= CDisasmPs2Vu::MX_U_M; break; }
				case L'd' : { _ui32Flags |= CDisasmPs2Vu::MX_U_D; break; }
				case L't' : { _ui32Flags |= CDisasmPs2Vu::MX_U_T; break; }
				default : { return fBadMnemonic(); }
			}
			wsMn.resize( sOpen );
		}
		std::vector<MX_OPERAND> vOps;
		SplitOperands( _wsLine, sPos, _sEnd, vOps );
		const std::wstring wsNop = CDisasmPs2VuFormatter::Names().swsLowerNop;
		if ( !_bUpper && wsMn == wsNop && vOps.empty() ) {
			_ui32Word = CDisasmPs2Vu::MX_E_LOWER_NOP;
			return true;
		}
		const std::wstring wsLoi = Lower( CDisasmPs2VuFormatter::Names().vMnemonics.size() > CDisasmPs2Vu::MX_M_LOI ?
			std::wstring( CDisasmPs2VuFormatter::Names().vMnemonics[CDisasmPs2Vu::MX_M_LOI] ) : std::wstring() );
		if ( !_bUpper && wsMn == wsLoi ) {
			if ( vOps.size() != 1 ) {
				_daeError.ui32Code = MX_DAE_OPERAND_COUNT;
				return false;
			}
			const std::wstring & wsV = vOps[0].wsText;
			uint32_t ui32Bits = 0;
			if ( wsV.size() > 2 && wsV[0] == L'0' && wsV[1] == L'x' ) {
				int64_t i64Raw = 0;
				if ( !ParseNumber( wsV, _dcContext, _pdsSymbols, this, i64Raw ) || i64Raw < 0 || i64Raw > 0xFFFFFFFFLL ) {
					_daeError.ui32Code = MX_DAE_BAD_OPERAND;
					return false;
				}
				ui32Bits = uint32_t( i64Raw );
			}
			else {
				wchar_t * pwcEnd = nullptr;
				const float fValue = std::wcstof( wsV.c_str(), &pwcEnd );
				if ( !pwcEnd || pwcEnd == wsV.c_str() || *pwcEnd != L'\0' ) {
					_daeError.ui32Code = MX_DAE_BAD_OPERAND;
					_daeError.ui32Column = vOps[0].ui32Start;
					_daeError.ui32Length = std::max<uint32_t>( vOps[0].ui32End - vOps[0].ui32Start, 1 );
					return false;
				}
				std::memcpy( &ui32Bits, &fValue, sizeof( ui32Bits ) );
			}
			_ui32Word = ui32Bits;
			_ui32Flags |= CDisasmPs2Vu::MX_U_I;
			return true;
		}
		std::wstring wsName;
		uint8_t ui8Dest = 0xFF;
		const MX_TABLES & tTables = Tables();
		auto aIt = tTables.mMicro.find( wsMn );
		if ( aIt != tTables.mMicro.end() ) { wsName = wsMn; }
		else {
			if ( !SplitDest( wsMn, wsName, ui8Dest ) ) { return fBadMnemonic(); }
			aIt = tTables.mMicro.find( wsName );
			if ( aIt == tTables.mMicro.end() ) { return fBadMnemonic(); }
		}
		MX_DIS_ASM_ERROR daeBest;
		daeBest.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
		for ( const auto & tTemplate : aIt->second ) {
			if ( tTemplate.bUpper != _bUpper ) { continue; }
			uint32_t ui32Word = 0;
			MX_DIS_ASM_ERROR daeTry;
			if ( !EncodeOp( tTemplate, ui8Dest, vOps, _wsLine, _dcContext, _pdsSymbols, this, ui32Word, daeTry ) ) {
				if ( daeBest.ui32Code == MX_DAE_UNKNOWN_MNEMONIC || daeTry.ui32Code != MX_DAE_OPERAND_COUNT ) { daeBest = daeTry; }
				continue;
			}
			const CDisasmPs2Vu::MX_OP oCheck = _bUpper ? CDisasmPs2Vu::UpperOp( ui32Word ) : CDisasmPs2Vu::LowerOp( ui32Word );
			if ( oCheck.ui8Mnemonic != tTemplate.ui8Mnemonic || oCheck.ui8Form != tTemplate.ui8Form || !CDisasmPs2Vu::DestValid( oCheck.ui8Mnemonic, ui32Word ) ) {
				daeBest.ui32Code = MX_DAE_BAD_OPERAND;
				continue;
			}
			_ui32Word = ui32Word;
			return true;
		}
		_daeError = daeBest;
		if ( _daeError.ui32Code == MX_DAE_UNKNOWN_MNEMONIC ) { return fBadMnemonic(); }
		if ( !_daeError.ui32Length ) {
			_daeError.ui32Column = uint32_t( sMnStart );
			_daeError.ui32Length = uint32_t( std::max<size_t>( _sEnd - sMnStart, 1 ) );
		}
		return false;
	}

	/**
	 * Finds where the lower instruction of a line starts.
	 *
	 * \param _wsLine The line.
	 * \param _sAfterUpper The first character after the upper mnemonic.
	 * \return Returns the position of the lower mnemonic, or std::wstring::npos.
	 **/
	size_t CAssemblerPs2Vu::FindLower( const std::wstring &_wsLine, size_t _sAfterUpper ) {
		const MX_TABLES & tTables = Tables();
		wchar_t wcPrev = L' ';
		for ( size_t I = _sAfterUpper; I < _wsLine.size(); ++I ) {
			const wchar_t wcC = _wsLine[I];
			if ( IsSpace( wcC ) ) { continue; }
			const bool bWordStart = I > 0 && IsSpace( _wsLine[I-1] ) && wcPrev != L',' && wcPrev != L'(';
			if ( bWordStart && ((wcC >= L'a' && wcC <= L'z') || (wcC >= L'A' && wcC <= L'Z')) ) {
				size_t sEnd = I;
				while ( sEnd < _wsLine.size() && IsMnemonicChar( _wsLine[sEnd] ) ) { ++sEnd; }
				const std::wstring wsWord = Lower( _wsLine.substr( I, sEnd - I ) );
				std::wstring wsName;
				uint8_t ui8Dest = 0;
				const bool bSplit = SplitDest( wsWord, wsName, ui8Dest );
				auto fLower = [&]( const std::wstring &_wsN ) {
					auto aIt = tTables.mMicro.find( _wsN );
					if ( aIt == tTables.mMicro.end() ) { return false; }
					for ( const auto & tT : aIt->second ) {
						if ( !tT.bUpper ) { return true; }
					}
					return false;
				};
				const CDisasmPs2VuFormatter::MX_NAMES & nNames = CDisasmPs2VuFormatter::Names();
				const bool bSpecial = wsWord == nNames.swsLowerNop ||
					(nNames.vMnemonics.size() > CDisasmPs2Vu::MX_M_LOI && wsWord == Lower( nNames.vMnemonics[CDisasmPs2Vu::MX_M_LOI] ));
				if ( bSpecial || fLower( wsWord ) || (bSplit && fLower( wsName )) ) { return I; }
			}
			wcPrev = wcC;
		}
		return std::wstring::npos;
	}

}	// namespace mx
