#include "MXAssemblerPica200.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmPica200Formatter.h"

#include <cstring>


namespace mx {

	namespace {

		/**
		 * Determines whether a character is a space.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for spaces and tabs.
		 **/
		inline bool													IsSpace( wchar_t _wcChar ) { return _wcChar == L' ' || _wcChar == L'\t' || _wcChar == wchar_t( 0x00A0 ); }

		/**
		 * Determines whether a character can start a name.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for letters and _.
		 **/
		inline bool													IsNameStart( wchar_t _wcChar ) { return (_wcChar >= L'a' && _wcChar <= L'z') || (_wcChar >= L'A' && _wcChar <= L'Z') || _wcChar == L'_'; }

		/**
		 * Determines whether a character can continue a name.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for letters, digits, and _.
		 **/
		inline bool													IsNameChar( wchar_t _wcChar ) { return IsNameStart( _wcChar ) || (_wcChar >= L'0' && _wcChar <= L'9'); }

		/**
		 * Reads a decimal number that fills a string.
		 *
		 * \param _wsText The text.
		 * \param _ui32Value Receives the value.
		 * \return Returns true if the text is a number below 1000.
		 **/
		bool														Decimal( const std::wstring &_wsText, uint32_t &_ui32Value ) {
			if ( _wsText.empty() || _wsText.size() > 3 ) { return false; }
			_ui32Value = 0;
			for ( wchar_t wcThis : _wsText ) {
				if ( wcThis < L'0' || wcThis > L'9' ) { return false; }
				_ui32Value = _ui32Value * 10 + uint32_t( wcThis - L'0' );
			}
			return true;
		}

		/**
		 * Removes spaces from a string.
		 *
		 * \param _wsText The text.
		 * \return Returns the text without spaces.
		 **/
		std::wstring												NoSpaces( const std::wstring &_wsText ) {
			std::wstring wsRet;
			for ( wchar_t wcThis : _wsText ) {
				if ( !IsSpace( wcThis ) ) { wsRet.push_back( wcThis ); }
			}
			return wsRet;
		}

		/**
		 * Gets the component number of a letter.
		 *
		 * \param _wcChar The letter.
		 * \return Returns 0-3 for x, y, z, and w, or 4.
		 **/
		inline uint32_t												Component( wchar_t _wcChar ) {
			const CDisasmPica200Formatter::MX_NAMES & nNames = CDisasmPica200Formatter::Names();
			for ( uint32_t I = 0; I < 4 && I < nNames.swsComponents.size(); ++I ) {
				if ( nNames.swsComponents[I] == _wcChar ) { return I; }
			}
			return 4;
		}

	}	// namespace

	CAssemblerPica200::CAssemblerPica200() {
	}
	CAssemblerPica200::~CAssemblerPica200() {
	}

	// == Functions.
	/**
	 * Assembles one instruction.
	 *
	 * \param _wsText The instruction.
	 * \param _dcContext The context (the address).
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _vModels Receives the encodings (the preferred one first).
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if the instruction was assembled.
	 **/
	bool CAssemblerPica200::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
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
			size_t sPos = 0;
			while ( sPos < wsLine.size() && IsSpace( wsLine[sPos] ) ) { ++sPos; }
			const size_t sMnStart = sPos;
			while ( sPos < wsLine.size() && !IsSpace( wsLine[sPos] ) ) { ++sPos; }
			if ( sPos == sMnStart ) {
				_daeError.ui32Code = MX_DAE_SYNTAX;
				return false;
			}
			const std::wstring wsMn = Lower( wsLine.substr( sMnStart, sPos - sMnStart ) );
			const CDisasmPica200Formatter::MX_NAMES & nNames = CDisasmPica200Formatter::Names();
			uint8_t ui8Mn = CDisasmPica200::MX_M_INVALID;
			for ( size_t I = 1; I < nNames.vMnemonics.size() && I < CDisasmPica200::MX_M_TOTAL; ++I ) {
				if ( wsMn == std::wstring( nNames.vMnemonics[I] ) ) {
					ui8Mn = uint8_t( I );
					break;
				}
			}
			if ( ui8Mn == CDisasmPica200::MX_M_INVALID && wsMn == std::wstring( CSecureWString( _DEC_WS_EF7509F8_for ) ) ) { ui8Mn = CDisasmPica200::MX_M_LOOP; }
			if ( ui8Mn == CDisasmPica200::MX_M_INVALID ) {
				_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
				_daeError.ui32Column = uint32_t( sMnStart );
				_daeError.ui32Length = uint32_t( sPos - sMnStart );
				return false;
			}

			std::vector<MX_ARG> vArgs;
			while ( sPos < wsLine.size() && IsSpace( wsLine[sPos] ) ) { ++sPos; }
			if ( sPos < wsLine.size() ) {
				size_t sStart = sPos;
				int32_t i32Depth = 0;
				for ( size_t I = sPos; I <= wsLine.size(); ++I ) {
					const wchar_t wcThis = I < wsLine.size() ? wsLine[I] : L',';
					if ( wcThis == L'[' ) { ++i32Depth; }
					else if ( wcThis == L']' ) { --i32Depth; }
					else if ( wcThis == L',' && i32Depth <= 0 ) {
						MX_ARG aArg;
						if ( !ParseArg( wsLine, sStart, I, _dcContext, _pdsSymbols, aArg, _daeError ) ) { return false; }
						vArgs.push_back( aArg );
						sStart = I + 1;
						i32Depth = 0;
					}
				}
			}

			std::vector<uint8_t> vTry;
			auto fInverse = [&]( uint8_t _ui8Normal, uint8_t _ui8Inverted ) {
				if ( ui8Mn == _ui8Normal ) {
					vTry.push_back( _ui8Normal );
					vTry.push_back( _ui8Inverted );
					return true;
				}
				return false;
			};
			if ( !fInverse( CDisasmPica200::MX_M_DPH, CDisasmPica200::MX_M_DPHI ) && !fInverse( CDisasmPica200::MX_M_DST, CDisasmPica200::MX_M_DSTI ) &&
				!fInverse( CDisasmPica200::MX_M_SGE, CDisasmPica200::MX_M_SGEI ) && !fInverse( CDisasmPica200::MX_M_SLT, CDisasmPica200::MX_M_SLTI ) &&
				!fInverse( CDisasmPica200::MX_M_MAD, CDisasmPica200::MX_M_MADI ) ) {
				vTry.push_back( ui8Mn );
			}

			MX_DIS_ASM_ERROR daeFirst;
			for ( uint8_t ui8Try : vTry ) {
				uint32_t ui32Word = 0;
				MX_DIS_ASM_ERROR daeOne;
				if ( !Encode( ui8Try, vArgs, ui32Word, daeOne ) ) {
					if ( daeFirst.ui32Code == MX_DAE_NONE || (daeFirst.ui32Code == MX_DAE_BAD_OPERAND && daeOne.ui32Code == MX_DAE_NO_DESCRIPTOR) ) { daeFirst = daeOne; }
					continue;
				}
				uint8_t ui8Bytes[4] = { uint8_t( ui32Word ), uint8_t( ui32Word >> 8 ), uint8_t( ui32Word >> 16 ), uint8_t( ui32Word >> 24 ) };
				MX_DIS_INSTRUCTION diCheck;
				m_dpDecoder.Decode( ui8Bytes, 4, _dcContext, MX_DDL_INFO, diCheck );
				if ( diCheck.ui32Errors & ~uint32_t( MX_DER_NOT_ACCEPTED | MX_DER_MISALIGNED ) ) { continue; }
				bool bDup = false;
				for ( const auto & damOld : _vModels ) {
					if ( std::memcmp( damOld.ui8Code, ui8Bytes, 4 ) == 0 ) { bDup = true; }
				}
				if ( bDup ) { continue; }
				MX_DIS_ASM_MODEL damModel;
				std::memcpy( damModel.ui8Code, ui8Bytes, 4 );
				damModel.ui8Size = 4;
				std::memset( damModel.ui8Mask, 0xFF, 4 );
				damModel.ui32Form = diCheck.ui32Form;
				if ( _vModels.empty() ) { damModel.ui32Flags |= MX_DAF_PREFERRED; }
				_vModels.push_back( damModel );
			}
			if ( _vModels.empty() ) {
				_daeError = daeFirst;
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_BAD_OPERAND; }
				if ( !_daeError.ui32Length ) {
					_daeError.ui32Column = uint32_t( sMnStart );
					_daeError.ui32Length = uint32_t( std::max<size_t>( wsLine.size() - sMnStart, 1 ) );
				}
				return false;
			}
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
	 * Makes padding (NOP words).
	 *
	 * \param _sSize The number of bytes (a multiple of 4).
	 * \param _dcContext The context.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true if the padding was made.
	 **/
	bool CAssemblerPica200::Filler( size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.clear();
		if ( _sSize % 4 ) { return false; }
		try {
			for ( size_t I = 0; I < _sSize; I += 4 ) {
				_vBytes.push_back( uint8_t( CDisasmPica200::MX_E_NOP ) );
				_vBytes.push_back( uint8_t( CDisasmPica200::MX_E_NOP >> 8 ) );
				_vBytes.push_back( uint8_t( CDisasmPica200::MX_E_NOP >> 16 ) );
				_vBytes.push_back( uint8_t( CDisasmPica200::MX_E_NOP >> 24 ) );
			}
			return true;
		}
		catch ( ... ) {
			_vBytes.clear();
			return false;
		}
	}

	/**
	 * Reads one operand.
	 *
	 * \param _wsLine The line.
	 * \param _sStart The first character of the operand.
	 * \param _sEnd One past the last character of the operand.
	 * \param _dcContext The context.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _aArg Receives the operand.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if the operand was read.
	 **/
	bool CAssemblerPica200::ParseArg( const std::wstring &_wsLine, size_t _sStart, size_t _sEnd, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols,
		MX_ARG &_aArg, MX_DIS_ASM_ERROR &_daeError ) const {
		while ( _sStart < _sEnd && IsSpace( _wsLine[_sStart] ) ) { ++_sStart; }
		while ( _sEnd > _sStart && IsSpace( _wsLine[_sEnd-1] ) ) { --_sEnd; }
		_aArg = MX_ARG();
		_aArg.ui32Start = uint32_t( _sStart );
		_aArg.ui32Length = uint32_t( _sEnd - _sStart );
		auto fFail = [&]( uint32_t _ui32Code ) {
			_daeError.ui32Code = _ui32Code;
			_daeError.ui32Column = uint32_t( _sStart );
			_daeError.ui32Length = uint32_t( std::max<size_t>( _sEnd - _sStart, 1 ) );
			return false;
		};
		if ( _sStart >= _sEnd ) { return fFail( MX_DAE_SYNTAX ); }
		const std::wstring wsOriginal = _wsLine.substr( _sStart, _sEnd - _sStart );
		const std::wstring wsLower = Lower( wsOriginal );
		const std::wstring wsTight = NoSpaces( wsLower );
		_aArg.wsText = wsLower;
		const CDisasmPica200Formatter::MX_NAMES & nNames = CDisasmPica200Formatter::Names();

		const std::wstring wsDesc = nNames.swsDesc;
		if ( wsLower.size() > wsDesc.size() && wsLower.compare( 0, wsDesc.size(), wsDesc ) == 0 && !IsNameChar( wsLower[wsDesc.size()] ) ) {
			uint32_t ui32Value = 0;
			if ( !Decimal( NoSpaces( wsLower.substr( wsDesc.size() ) ), ui32Value ) || ui32Value > 127 ) { return fFail( MX_DAE_RANGE ); }
			_aArg.ui8Kind = MX_AK_DESC;
			_aArg.i64Value = ui32Value;
			return true;
		}
		if ( ParseCondition( wsTight, _aArg.ui32Condition ) ) {
			_aArg.ui8Kind = MX_AK_CONDITION;
			return true;
		}
		for ( size_t I = 0; I < nNames.vCompares.size(); ++I ) {
			if ( wsTight == std::wstring( nNames.vCompares[I] ) ) {
				_aArg.ui8Kind = MX_AK_WORD;
				_aArg.bComparison = true;
				_aArg.i64Value = int64_t( I );
				return true;
			}
		}
		{
			std::vector<CSecureWString> vFlags;
			CSecureWString swsFlagNames = _DEC_WS_56F8D487_prim_inv_primitive_invert;
			CSecureWString swsCur;
			for ( size_t I = 0; I <= swsFlagNames.size(); ++I ) {
				if ( I == swsFlagNames.size() || swsFlagNames[I] == L'|' ) {
					vFlags.push_back( swsCur );
					swsCur.clear();
				}
				else { swsCur.push_back( swsFlagNames[I] ); }
			}
			int64_t i64Flags = 0;
			bool bAll = true, bAny = false;
			size_t sPos = 0;
			while ( sPos < wsLower.size() ) {
				while ( sPos < wsLower.size() && IsSpace( wsLower[sPos] ) ) { ++sPos; }
				if ( sPos >= wsLower.size() ) { break; }
				size_t sWordEnd = sPos;
				while ( sWordEnd < wsLower.size() && !IsSpace( wsLower[sWordEnd] ) ) { ++sWordEnd; }
				const std::wstring wsWord = wsLower.substr( sPos, sWordEnd - sPos );
				bool bFound = false;
				for ( size_t J = 0; J < vFlags.size(); ++J ) {
					if ( wsWord == std::wstring( vFlags[J] ) ) {
						i64Flags |= int64_t( 1 ) << (J & 1);
						bFound = true;
					}
				}
				if ( !bFound ) { bAll = false; }
				bAny = true;
				sPos = sWordEnd;
			}
			if ( bAny && bAll ) {
				_aArg.ui8Kind = MX_AK_WORD;
				_aArg.i64Value = i64Flags;
				return true;
			}
		}
		{
			const CSecureWString swsA0Names = _DEC_WS_D887904C_a0_x_a0_a0_y_a1_a0_xy_a01;
			std::vector<CSecureWString> vA0;
			CSecureWString swsCur;
			for ( size_t I = 0; I <= swsA0Names.size(); ++I ) {
				if ( I == swsA0Names.size() || swsA0Names[I] == L'|' ) {
					vA0.push_back( swsCur );
					swsCur.clear();
				}
				else { swsCur.push_back( swsA0Names[I] ); }
			}
			static const uint8_t ui8Masks[6] = { 0x8, 0x8, 0x4, 0x4, 0xC, 0xC };
			for ( size_t I = 0; I < vA0.size() && I < 6; ++I ) {
				if ( wsTight == std::wstring( vA0[I] ) ) {
					_aArg.ui8Kind = MX_AK_ADDRESS_REG;
					_aArg.ui32Reg = CDisasmPica200::MX_R_A0;
					_aArg.ui8Mask = ui8Masks[I];
					return true;
				}
			}
		}
		{
			std::wstring wsName = wsTight;
			std::wstring wsOrigName = NoSpaces( wsOriginal );
			bool bNot = false;
			if ( !wsName.empty() && wsName[0] == L'!' ) {
				bNot = true;
				wsName.erase( 0, 1 );
				wsOrigName.erase( 0, 1 );
			}
			uint32_t ui32Num = 0;
			uint32_t ui32Id = MX_DV_NO_REGISTER;
			if ( nNames.vPrefixes.size() > 5 && wsName.size() >= 2 && wsName.compare( 0, 1, nNames.vPrefixes[4] ) == 0 && Decimal( wsName.substr( 1 ), ui32Num ) && ui32Num < 16 ) {
				ui32Id = CDisasmPica200::MX_R_B0 + ui32Num;
			}
			else if ( nNames.vPrefixes.size() > 5 && wsName.size() >= 2 && wsName.compare( 0, 1, nNames.vPrefixes[5] ) == 0 && Decimal( wsName.substr( 1 ), ui32Num ) && ui32Num < 4 ) {
				ui32Id = CDisasmPica200::MX_R_I0 + ui32Num;
			}
			else if ( m_pdddData ) {
				for ( const auto & draThis : m_pdddData->vAliases ) {
					if ( draThis.ui32First == draThis.ui32Last && draThis.wsName == wsOrigName && CDisasmPica200Formatter::AliasApplies( (*m_pdddData), draThis, _dcContext.ui64Address ) &&
						((draThis.ui32First >= CDisasmPica200::MX_R_B0 && draThis.ui32First < CDisasmPica200::MX_R_B0 + 16) ||
						(draThis.ui32First >= CDisasmPica200::MX_R_I0 && draThis.ui32First < CDisasmPica200::MX_R_I0 + 4)) ) {
						ui32Id = draThis.ui32First;
						break;
					}
				}
			}
			if ( ui32Id != MX_DV_NO_REGISTER ) {
				const bool bBool = ui32Id >= CDisasmPica200::MX_R_B0 && ui32Id < CDisasmPica200::MX_R_B0 + 16;
				if ( bNot && !bBool ) { return fFail( MX_DAE_BAD_OPERAND ); }
				_aArg.ui8Kind = bBool ? MX_AK_BOOL : MX_AK_INT;
				_aArg.ui32Reg = ui32Id;
				_aArg.bNegate = bNot;
				return true;
			}
		}
		{
			std::wstring wsVec = wsTight;
			std::wstring wsVecOrig = NoSpaces( wsOriginal );
			bool bNeg = false;
			if ( !wsVec.empty() && wsVec[0] == L'-' ) {
				bNeg = true;
				wsVec.erase( 0, 1 );
				wsVecOrig.erase( 0, 1 );
			}
			if ( ParseVector( wsVec, wsVecOrig, _dcContext.ui64Address, _aArg ) ) {
				_aArg.bNegate = bNeg;
				return true;
			}
		}
		CParser pParser( _wsLine, MX_NS_MOS, _pdsSymbols, _dcContext.ui64Address, this );
		pParser.SetPos( _sStart );
		MX_VALUE vValue;
		if ( !pParser.Expression( vValue, false ) ) {
			_daeError = pParser.Error();
			if ( _daeError.ui32Code == MX_DAE_NONE ) { return fFail( MX_DAE_SYNTAX ); }
			return false;
		}
		pParser.SkipSpaces();
		if ( pParser.Pos() != _sEnd ) { return fFail( MX_DAE_SYNTAX ); }
		_aArg.ui8Kind = MX_AK_VALUE;
		_aArg.i64Value = vValue.i64Constant;
		return true;
	}

	/**
	 * Reads a vector register, its index, and its swizzle or mask.
	 *
	 * \param _wsText The operand, lowercase, without a leading minus sign.
	 * \param _wsOriginal The operand as written (for names), without a leading minus sign.
	 * \param _ui64Address The address of the instruction (names apply to ranges of code).
	 * \param _aArg Receives the register.
	 * \return Returns true if the text is a vector register.
	 **/
	bool CAssemblerPica200::ParseVector( const std::wstring &_wsText, const std::wstring &_wsOriginal, uint64_t _ui64Address, MX_ARG &_aArg ) const {
		if ( _wsText.empty() || !IsNameStart( _wsText[0] ) || _wsOriginal.size() != _wsText.size() ) { return false; }
		size_t sPos = 0;
		while ( sPos < _wsText.size() && IsNameChar( _wsText[sPos] ) ) { ++sPos; }
		const std::wstring wsName = _wsText.substr( 0, sPos );
		const std::wstring wsOrigName = _wsOriginal.substr( 0, sPos );
		const CDisasmPica200Formatter::MX_NAMES & nNames = CDisasmPica200Formatter::Names();
		uint32_t ui32First = MX_DV_NO_REGISTER, ui32Last = MX_DV_NO_REGISTER, ui32Base = MX_DV_NO_REGISTER;
		static const uint32_t ui32Bases[4] = { CDisasmPica200::MX_R_V0, CDisasmPica200::MX_R_R0, CDisasmPica200::MX_R_C0, CDisasmPica200::MX_R_O0 };
		static const uint32_t ui32Counts[4] = { 16, 16, 96, 16 };
		uint32_t ui32Num = 0;
		for ( size_t I = 0; I < 4 && I < nNames.vPrefixes.size(); ++I ) {
			if ( wsName.size() >= 2 && wsName.compare( 0, 1, nNames.vPrefixes[I] ) == 0 && Decimal( wsName.substr( 1 ), ui32Num ) ) {
				if ( ui32Num >= ui32Counts[I] ) { return false; }
				ui32Base = ui32Bases[I];
				ui32First = ui32Base + ui32Num;
				ui32Last = ui32Base + ui32Counts[I] - 1;
				break;
			}
		}
		if ( ui32First == MX_DV_NO_REGISTER && m_pdddData ) {
			for ( int32_t iPass = 0; iPass < 2 && ui32First == MX_DV_NO_REGISTER; ++iPass ) {
				for ( const auto & draThis : m_pdddData->vAliases ) {
					if ( draThis.ui32First >= CDisasmPica200::MX_R_O0 + 16 || !CDisasmPica200Formatter::AliasApplies( (*m_pdddData), draThis, _ui64Address ) ) { continue; }
					const bool bMatch = iPass == 0 ? (draThis.wsName == wsOrigName) : (Lower( draThis.wsName ) == wsName);
					if ( bMatch ) {
						ui32First = draThis.ui32First;
						for ( size_t I = 0; I < 4; ++I ) {
							if ( draThis.ui32First >= ui32Bases[I] && draThis.ui32First < ui32Bases[I] + ui32Counts[I] ) {
								ui32Base = ui32Bases[I];
								ui32Last = ui32Bases[I] + ui32Counts[I] - 1;
							}
						}
						break;
					}
				}
			}
		}
		if ( ui32First == MX_DV_NO_REGISTER || ui32Base == MX_DV_NO_REGISTER ) { return false; }
		int64_t i64Offset = 0;
		uint32_t ui32Index = 0;
		if ( sPos < _wsText.size() && _wsText[sPos] == L'[' ) {
			const size_t sClose = _wsText.find( L']', sPos );
			if ( sClose == std::wstring::npos ) { return false; }
			const std::wstring wsInner = _wsText.substr( sPos + 1, sClose - sPos - 1 );
			sPos = sClose + 1;
			const CSecureWString swsIdxNames = _DEC_WS_5B4CC86F_a0_x_a0_y_al_a0_a1_a2_lcnt;
			std::vector<CSecureWString> vIdx;
			CSecureWString swsCur;
			for ( size_t I = 0; I <= swsIdxNames.size(); ++I ) {
				if ( I == swsIdxNames.size() || swsIdxNames[I] == L'|' ) {
					vIdx.push_back( swsCur );
					swsCur.clear();
				}
				else { swsCur.push_back( swsIdxNames[I] ); }
			}
			static const uint32_t ui32IdxValues[7] = { 1, 2, 3, 1, 2, 3, 3 };
			size_t sTok = 0;
			bool bSub = false;
			while ( sTok < wsInner.size() ) {
				if ( wsInner[sTok] == L'+' || wsInner[sTok] == L'-' ) {
					bSub = wsInner[sTok] == L'-';
					++sTok;
					continue;
				}
				size_t sTokEnd = sTok;
				while ( sTokEnd < wsInner.size() && wsInner[sTokEnd] != L'+' && wsInner[sTokEnd] != L'-' ) { ++sTokEnd; }
				const std::wstring wsTok = wsInner.substr( sTok, sTokEnd - sTok );
				uint32_t ui32Value = 0;
				if ( Decimal( wsTok, ui32Value ) ) { i64Offset += bSub ? -int64_t( ui32Value ) : int64_t( ui32Value ); }
				else {
					bool bFound = false;
					for ( size_t I = 0; I < vIdx.size() && I < 7; ++I ) {
						if ( wsTok == std::wstring( vIdx[I] ) ) {
							if ( ui32Index || bSub ) { return false; }
							ui32Index = ui32IdxValues[I];
							bFound = true;
							break;
						}
					}
					if ( !bFound ) { return false; }
				}
				bSub = false;
				sTok = sTokEnd;
			}
		}
		const int64_t i64Id = int64_t( ui32First ) + i64Offset;
		if ( i64Id < int64_t( ui32Base ) || i64Id > int64_t( ui32Last ) ) { return false; }
		_aArg.ui32Reg = uint32_t( i64Id );
		_aArg.ui32Index = ui32Index;
		if ( sPos < _wsText.size() ) {
			if ( _wsText[sPos] != L'.' || sPos + 1 >= _wsText.size() || _wsText.size() - sPos - 1 > 4 ) { return false; }
			uint32_t ui32Comps[4] = {};
			const size_t sCount = _wsText.size() - sPos - 1;
			uint8_t ui8Mask = 0;
			for ( size_t I = 0; I < sCount; ++I ) {
				ui32Comps[I] = Component( _wsText[sPos+1+I] );
				if ( ui32Comps[I] > 3 ) { return false; }
				ui8Mask |= uint8_t( 8U >> ui32Comps[I] );
			}
			for ( size_t I = sCount; I < 4; ++I ) { ui32Comps[I] = ui32Comps[sCount-1]; }
			_aArg.ui8Swizzle = uint8_t( (ui32Comps[0] << 6) | (ui32Comps[1] << 4) | (ui32Comps[2] << 2) | ui32Comps[3] );
			_aArg.ui8Mask = ui8Mask;
			_aArg.bSuffix = true;
		}
		_aArg.ui8Kind = MX_AK_VECTOR;
		return true;
	}

	/**
	 * Reads a condition on cmp.x and cmp.y.
	 *
	 * \param _wsText The operand, lowercase, without spaces.
	 * \param _ui32Condition Receives the condition.
	 * \return Returns true if the text is a condition.
	 **/
	bool CAssemblerPica200::ParseCondition( const std::wstring &_wsText, uint32_t &_ui32Condition ) {
		const CDisasmPica200Formatter::MX_NAMES & nNames = CDisasmPica200Formatter::Names();
		if ( nNames.vSpecial.size() < 7 ) { return false; }
		const std::wstring wsX = nNames.vSpecial[5], wsY = nNames.vSpecial[6];
		size_t sPos = 0;
		auto fFlag = [&]( uint32_t &_ui32Which, bool &_bNot ) {
			_bNot = false;
			if ( sPos < _wsText.size() && _wsText[sPos] == L'!' ) {
				_bNot = true;
				++sPos;
			}
			if ( _wsText.compare( sPos, wsX.size(), wsX ) == 0 ) {
				_ui32Which = 0;
				sPos += wsX.size();
				return true;
			}
			if ( _wsText.compare( sPos, wsY.size(), wsY ) == 0 ) {
				_ui32Which = 1;
				sPos += wsY.size();
				return true;
			}
			return false;
		};
		uint32_t ui32First = 0;
		bool bNotFirst = false;
		if ( !fFlag( ui32First, bNotFirst ) ) { return false; }
		if ( sPos == _wsText.size() ) {
			_ui32Condition = ui32First == 0 ? ((bNotFirst ? 0 : 8) | CDisasmPica200::MX_CO_X) : ((bNotFirst ? 0 : 4) | CDisasmPica200::MX_CO_Y);
			return true;
		}
		uint32_t ui32Op = 0;
		if ( _wsText[sPos] == L'&' ) {
			ui32Op = CDisasmPica200::MX_CO_AND;
			++sPos;
			if ( sPos < _wsText.size() && _wsText[sPos] == L'&' ) { ++sPos; }
		}
		else if ( _wsText[sPos] == L'|' ) {
			ui32Op = CDisasmPica200::MX_CO_OR;
			++sPos;
			if ( sPos < _wsText.size() && _wsText[sPos] == L'|' ) { ++sPos; }
		}
		else { return false; }
		uint32_t ui32Second = 0;
		bool bNotSecond = false;
		if ( !fFlag( ui32Second, bNotSecond ) || sPos != _wsText.size() || ui32Second == ui32First ) { return false; }
		const bool bNotX = ui32First == 0 ? bNotFirst : bNotSecond;
		const bool bNotY = ui32First == 0 ? bNotSecond : bNotFirst;
		_ui32Condition = (bNotX ? 0U : 8U) | (bNotY ? 0U : 4U) | ui32Op;
		return true;
	}

	/**
	 * Finds an operand descriptor that does what an instruction needs (bits the operation ignores may differ).
	 *
	 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS value.
	 * \param _dDescriptor The fields.
	 * \param _ui32Limit The number of descriptors the instruction can name.
	 * \param _ui32Index Receives the index.
	 * \return Returns true if a descriptor was found.
	 **/
	bool CAssemblerPica200::FindDescriptor( uint8_t _ui8Mnemonic, const CDisasmPica200::MX_DESCRIPTOR &_dDescriptor, uint32_t _ui32Limit, uint32_t &_ui32Index ) const {
		if ( !m_pdddData ) { return false; }
		const uint32_t ui32Bits = CDisasmPica200::UsedBits( _ui8Mnemonic, _dDescriptor.ui8Mask );
		const uint32_t ui32Want = CDisasmPica200::JoinDescriptor( _dDescriptor ) & ui32Bits;
		const size_t sCount = std::min<size_t>( m_pdddData->vWords.size(), _ui32Limit );
		for ( size_t I = 0; I < sCount; ++I ) {
			if ( (m_pdddData->vWords[I] & ui32Bits) == ui32Want ) {
				_ui32Index = uint32_t( I );
				return true;
			}
		}
		return false;
	}

	/**
	 * Encodes one instruction.
	 *
	 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS.
	 * \param _vArgs The operands.
	 * \param _ui32Word Receives the word.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if the instruction was encoded.
	 **/
	bool CAssemblerPica200::Encode( uint8_t _ui8Mnemonic, const std::vector<MX_ARG> &_vArgs, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const {
		const uint32_t ui32Opcode = Opcode( _ui8Mnemonic );
		if ( ui32Opcode > 0x3F ) {
			_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
			return false;
		}
		const uint8_t ui8Form = CDisasmPica200::Op( ui32Opcode << 26 ).ui8Form;
		auto fFail = [&]( uint32_t _ui32Code, size_t _sArg ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sArg < _vArgs.size() ) {
				_daeError.ui32Column = _vArgs[_sArg].ui32Start;
				_daeError.ui32Length = std::max<uint32_t>( _vArgs[_sArg].ui32Length, 1 );
			}
			return false;
		};
		size_t sArgs = _vArgs.size();
		const MX_ARG * paDesc = nullptr;
		if ( sArgs && _vArgs[sArgs-1].ui8Kind == MX_AK_DESC ) {
			paDesc = &_vArgs[sArgs-1];
			--sArgs;
		}
		const uint32_t ui32IdxBits = CDisasmPica200::DescriptorIndexBits( ui8Form );
		if ( paDesc && !ui32IdxBits ) { return fFail( MX_DAE_OPERAND_COUNT, sArgs ); }
		auto fCount = [&]( size_t _sMin, size_t _sMax ) {
			if ( sArgs < _sMin || sArgs > _sMax ) {
				_daeError.ui32Code = MX_DAE_OPERAND_COUNT;
				return false;
			}
			return true;
		};
		CDisasmPica200::MX_DESCRIPTOR dDesc;
		auto fDest = [&]( size_t _sArg, uint32_t &_ui32Field ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != MX_AK_VECTOR || aArg.bNegate || aArg.ui32Index ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			if ( aArg.ui32Reg >= CDisasmPica200::MX_R_O0 && aArg.ui32Reg < CDisasmPica200::MX_R_O0 + 16 ) { _ui32Field = aArg.ui32Reg - CDisasmPica200::MX_R_O0; }
			else if ( aArg.ui32Reg >= CDisasmPica200::MX_R_R0 && aArg.ui32Reg < CDisasmPica200::MX_R_C0 ) { _ui32Field = aArg.ui32Reg; }
			else { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			dDesc.ui8Mask = aArg.bSuffix ? aArg.ui8Mask : 0xF;
			return true;
		};
		auto fSrc = [&]( size_t _sArg, size_t _sSlot, bool _bWide, uint32_t &_ui32Field, uint32_t &_ui32Index ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != MX_AK_VECTOR || aArg.ui32Reg >= CDisasmPica200::MX_R_O0 ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			if ( !_bWide && (aArg.ui32Reg >= CDisasmPica200::MX_R_C0 || aArg.ui32Index) ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			_ui32Field = aArg.ui32Reg;
			_ui32Index = aArg.ui32Index;
			dDesc.ui8Swizzle[_sSlot] = aArg.ui8Swizzle;
			dDesc.bNegate[_sSlot] = aArg.bNegate;
			return true;
		};
		auto fTarget = [&]( size_t _sArg, uint32_t &_ui32Dst ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != MX_AK_VALUE ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			if ( aArg.i64Value < 0 || (aArg.i64Value & 3) || (aArg.i64Value >> 2) > 0xFFF ) { return fFail( MX_DAE_TARGET_RANGE, _sArg ); }
			_ui32Dst = uint32_t( aArg.i64Value >> 2 );
			return true;
		};
		auto fNumber = [&]( size_t _sArg, int64_t _i64Max, uint32_t &_ui32Value ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != MX_AK_VALUE ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			if ( aArg.i64Value < 0 || aArg.i64Value > _i64Max ) { return fFail( MX_DAE_RANGE, _sArg ); }
			_ui32Value = uint32_t( aArg.i64Value );
			return true;
		};
		auto fCondition = [&]( size_t _sArg, uint32_t &_ui32Bits ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != MX_AK_CONDITION ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			_ui32Bits = (((aArg.ui32Condition >> 3) & 1) << 25) | (((aArg.ui32Condition >> 2) & 1) << 24) | ((aArg.ui32Condition & 3) << 22);
			return true;
		};
		auto fUniform = [&]( size_t _sArg, uint8_t _ui8Kind, bool _bNegOk, uint32_t &_ui32Number, bool &_bNeg ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind != _ui8Kind || (aArg.bNegate && !_bNegOk) ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			_ui32Number = aArg.ui32Reg - (_ui8Kind == MX_AK_BOOL ? CDisasmPica200::MX_R_B0 : CDisasmPica200::MX_R_I0);
			_bNeg = aArg.bNegate;
			return true;
		};
		auto fCompare = [&]( size_t _sArg, uint32_t &_ui32Value ) {
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind == MX_AK_WORD && aArg.bComparison ) {
				_ui32Value = uint32_t( aArg.i64Value );
				return true;
			}
			return fNumber( _sArg, 7, _ui32Value );
		};

		uint32_t ui32W = ui32Opcode << 26;
		uint32_t ui32F1 = 0, ui32F2 = 0, ui32F3 = 0, ui32I1 = 0, ui32I2 = 0, ui32I3 = 0, ui32Dst = 0, ui32Num = 0, ui32Cond = 0, ui32U = 0;
		bool bNeg = false;
		switch ( ui8Form ) {
			case CDisasmPica200::MX_F_NONE : {
				if ( !fCount( 0, 0 ) ) { return false; }
				break;
			}
			case CDisasmPica200::MX_F_1 : {
				if ( !fCount( 3, 3 ) || !fDest( 0, ui32Dst ) || !fSrc( 1, 0, true, ui32F1, ui32I1 ) || !fSrc( 2, 1, false, ui32F2, ui32I2 ) ) { return false; }
				ui32W |= (ui32Dst << 21) | (ui32I1 << 19) | (ui32F1 << 12) | (ui32F2 << 7);
				break;
			}
			case CDisasmPica200::MX_F_1I : {
				if ( !fCount( 3, 3 ) || !fDest( 0, ui32Dst ) || !fSrc( 1, 0, false, ui32F1, ui32I1 ) || !fSrc( 2, 1, true, ui32F2, ui32I2 ) ) { return false; }
				ui32W |= (ui32Dst << 21) | (ui32I2 << 19) | (ui32F1 << 14) | (ui32F2 << 7);
				break;
			}
			case CDisasmPica200::MX_F_1U : {
				if ( !fCount( 2, 2 ) || !fDest( 0, ui32Dst ) || !fSrc( 1, 0, true, ui32F1, ui32I1 ) ) { return false; }
				ui32W |= (ui32Dst << 21) | (ui32I1 << 19) | (ui32F1 << 12);
				break;
			}
			case CDisasmPica200::MX_F_MOVA : {
				if ( !fCount( 2, 2 ) ) { return false; }
				if ( _vArgs[0].ui8Kind != MX_AK_ADDRESS_REG ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				dDesc.ui8Mask = _vArgs[0].ui8Mask;
				if ( !fSrc( 1, 0, true, ui32F1, ui32I1 ) ) { return false; }
				ui32W |= (ui32I1 << 19) | (ui32F1 << 12);
				break;
			}
			case CDisasmPica200::MX_F_CMP : {
				uint32_t ui32X = 0, ui32Y = 0;
				if ( !fCount( 4, 4 ) || !fSrc( 0, 0, true, ui32F1, ui32I1 ) || !fCompare( 1, ui32X ) || !fCompare( 2, ui32Y ) || !fSrc( 3, 1, false, ui32F2, ui32I2 ) ) { return false; }
				ui32W = (ui32W & 0xF8000000) | (ui32X << 24) | (ui32Y << 21) | (ui32I1 << 19) | (ui32F1 << 12) | (ui32F2 << 7);
				break;
			}
			case CDisasmPica200::MX_F_MAD : {}
			case CDisasmPica200::MX_F_MADI : {
				const bool bInv = ui8Form == CDisasmPica200::MX_F_MADI;
				if ( !fCount( 4, 4 ) || !fDest( 0, ui32Dst ) || !fSrc( 1, 0, false, ui32F1, ui32I1 ) || !fSrc( 2, 1, !bInv, ui32F2, ui32I2 ) || !fSrc( 3, 2, bInv, ui32F3, ui32I3 ) ) { return false; }
				ui32W = (ui32W & 0xE0000000) | (ui32Dst << 24) | ((bInv ? ui32I3 : ui32I2) << 22) | (ui32F1 << 17) | (ui32F2 << (bInv ? 12 : 10)) | (ui32F3 << 5);
				break;
			}
			case CDisasmPica200::MX_F_BREAKC : {
				if ( !fCount( 1, 1 ) || !fCondition( 0, ui32Cond ) ) { return false; }
				ui32W |= ui32Cond;
				break;
			}
			case CDisasmPica200::MX_F_CALL : {
				if ( !fCount( 2, 2 ) || !fTarget( 0, ui32Dst ) || !fNumber( 1, 255, ui32Num ) ) { return false; }
				ui32W |= (ui32Dst << 10) | ui32Num;
				break;
			}
			case CDisasmPica200::MX_F_CALLC : {
				if ( !fCount( 3, 3 ) || !fCondition( 0, ui32Cond ) || !fTarget( 1, ui32Dst ) || !fNumber( 2, 255, ui32Num ) ) { return false; }
				ui32W |= ui32Cond | (ui32Dst << 10) | ui32Num;
				break;
			}
			case CDisasmPica200::MX_F_CALLU : {
				if ( !fCount( 3, 3 ) || !fUniform( 0, MX_AK_BOOL, false, ui32U, bNeg ) || !fTarget( 1, ui32Dst ) || !fNumber( 2, 255, ui32Num ) ) { return false; }
				ui32W |= (ui32U << 22) | (ui32Dst << 10) | ui32Num;
				break;
			}
			case CDisasmPica200::MX_F_IFC : {}
			case CDisasmPica200::MX_F_IFU : {
				if ( !fCount( 2, 3 ) ) { return false; }
				if ( ui8Form == CDisasmPica200::MX_F_IFC ) {
					if ( !fCondition( 0, ui32Cond ) ) { return false; }
					ui32W |= ui32Cond;
				}
				else {
					if ( !fUniform( 0, MX_AK_BOOL, false, ui32U, bNeg ) ) { return false; }
					ui32W |= ui32U << 22;
				}
				if ( !fTarget( 1, ui32Dst ) ) { return false; }
				uint32_t ui32End = ui32Dst;
				if ( sArgs > 2 && !fTarget( 2, ui32End ) ) { return false; }
				const uint32_t ui32Else = (ui32End - ui32Dst) & 0xFFF;
				if ( ui32Else > 255 ) { return fFail( MX_DAE_TARGET_RANGE, 2 ); }
				ui32W |= (ui32Dst << 10) | ui32Else;
				break;
			}
			case CDisasmPica200::MX_F_LOOP : {
				if ( !fCount( 2, 2 ) || !fUniform( 0, MX_AK_INT, false, ui32U, bNeg ) || !fTarget( 1, ui32Dst ) ) { return false; }
				ui32W |= (ui32U << 22) | (ui32Dst << 10);
				break;
			}
			case CDisasmPica200::MX_F_JMPC : {
				if ( !fCount( 2, 2 ) || !fCondition( 0, ui32Cond ) || !fTarget( 1, ui32Dst ) ) { return false; }
				ui32W |= ui32Cond | (ui32Dst << 10);
				break;
			}
			case CDisasmPica200::MX_F_JMPU : {
				if ( !fCount( 2, 2 ) || !fUniform( 0, MX_AK_BOOL, true, ui32U, bNeg ) || !fTarget( 1, ui32Dst ) ) { return false; }
				ui32W |= (ui32U << 22) | (ui32Dst << 10) | (bNeg ? 1U : 0U);
				break;
			}
			case CDisasmPica200::MX_F_SETEMIT : {
				if ( !fCount( 1, 2 ) || !fNumber( 0, 2, ui32Num ) ) { return false; }
				uint32_t ui32Flags = 0;
				if ( sArgs > 1 ) {
					if ( _vArgs[1].ui8Kind != MX_AK_WORD || _vArgs[1].bComparison ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					ui32Flags = uint32_t( _vArgs[1].i64Value );
				}
				ui32W |= (ui32Num << 24) | ((ui32Flags & 1) << 23) | (((ui32Flags >> 1) & 1) << 22);
				break;
			}
			default : {
				_daeError.ui32Code = MX_DAE_INTERNAL;
				return false;
			}
		}
		if ( ui32IdxBits ) {
			uint32_t ui32Index = 0;
			if ( paDesc ) {
				ui32Index = uint32_t( paDesc->i64Value );
				if ( ui32Index >= (1U << ui32IdxBits) ) { return fFail( MX_DAE_RANGE, sArgs ); }
			}
			else if ( !FindDescriptor( _ui8Mnemonic, dDesc, 1U << ui32IdxBits, ui32Index ) ) {
				_daeError.ui32Code = MX_DAE_NO_DESCRIPTOR;
				return false;
			}
			ui32W |= ui32Index;
		}
		_ui32Word = ui32W;
		return true;
	}

	/**
	 * Gets the opcode (bits 31-26) of a mnemonic.
	 *
	 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS.
	 * \return Returns the opcode, or 0xFF.
	 **/
	uint32_t CAssemblerPica200::Opcode( uint8_t _ui8Mnemonic ) {
		for ( uint32_t I = 0; I < 64; ++I ) {
			if ( CDisasmPica200::Op( I << 26 ).ui8Mnemonic == _ui8Mnemonic ) { return I; }
		}
		return 0xFF;
	}

}	// namespace mx
