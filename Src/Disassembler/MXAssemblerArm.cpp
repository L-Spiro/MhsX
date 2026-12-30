#include "MXAssemblerArm.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmArmFormatter.h"

#include <cstring>
#include <map>


namespace mx {

	namespace {

		/** The names of the operations, for SplitMnemonic(). */
		struct MX_NAME_TABLE {
			std::map<std::wstring, std::vector<uint16_t>>			mNames;				/**< Operations by lowercase name. */
			std::vector<std::wstring>								vConditions;		/**< Condition suffixes by code (with hs and lo as 16 and 17). */
			std::vector<std::wstring>								vShifts;			/**< lsl, lsr, asr, ror, rrx. */
			std::wstring											wsS;				/**< s. */
			std::wstring											wsIflags;			/**< aif. */
			std::vector<std::wstring>								vEndian;			/**< le, be. */
			std::vector<std::wstring>								vVfpSystem;			/**< The VFP system registers by number. */
			std::vector<std::wstring>								vStatus;			/**< cpsr, spsr, apsr_nzcv. */
			std::vector<std::wstring>								vAliases;			/**< sp, lr, pc, fp, ip, sb, sl, apsr. */
			std::vector<std::wstring>								vTypes;				/**< f32, f64, s32, u32, 32. */
		};

		/**
		 * Builds the name table once.
		 *
		 * \return Returns the table.
		 **/
		const MX_NAME_TABLE &										Names() {
			static const MX_NAME_TABLE ntTable = []() {
				MX_NAME_TABLE ntRet;
				try {
					for ( uint32_t I = 1; I < CDisasmArm::MX_M_TOTAL; ++I ) {
						const std::wstring wsName = CDisasmArmFormatter::MnemonicName( I, MX_DCA_LOWER );
						if ( !wsName.empty() ) { ntRet.mNames[wsName].push_back( uint16_t( I ) ); }
					}
					std::vector<CSecureWString> vAlias;
					CDisasmArmFormatter::AddNames( _DEC_WS_215C21E5_ldmia_ldmfd_stmia_stmea_stmfd_ldmea_swi_vldm_vstm_ldmed_stmfa_ldmfa_stmed, vAlias );
					static const uint16_t ui16Alias[] = { CDisasmArm::MX_M_LDM, CDisasmArm::MX_M_LDM, CDisasmArm::MX_M_STM, CDisasmArm::MX_M_STM, CDisasmArm::MX_M_STMDB,
						CDisasmArm::MX_M_LDMDB, CDisasmArm::MX_M_SVC, CDisasmArm::MX_M_VLDMIA, CDisasmArm::MX_M_VSTMIA, CDisasmArm::MX_M_LDMIB, CDisasmArm::MX_M_STMIB,
						CDisasmArm::MX_M_LDMDA, CDisasmArm::MX_M_STMDA };
					for ( size_t I = 0; I < vAlias.size() && I < std::size( ui16Alias ); ++I ) { ntRet.mNames[std::wstring( vAlias[I] )].push_back( ui16Alias[I] ); }
					const CDisasmArmFormatter::MX_NAMES & nNames = CDisasmArmFormatter::Names();
					for ( const auto & swsC : nNames.vConditions ) { ntRet.vConditions.push_back( std::wstring( swsC ) ); }
					std::vector<CSecureWString> vMore;
					CDisasmArmFormatter::AddNames( _DEC_WS_5F440DB5_hs_lo, vMore );
					for ( const auto & swsC : vMore ) { ntRet.vConditions.push_back( std::wstring( swsC ) ); }
					for ( const auto & swsC : nNames.vShifts ) { ntRet.vShifts.push_back( std::wstring( swsC ) ); }
					ntRet.wsS = nNames.swsS;
					ntRet.wsIflags = nNames.swsIflags;
					std::vector<CSecureWString> vE;
					CDisasmArmFormatter::AddNames( nNames.swsEndian, vE );
					for ( const auto & swsC : vE ) { ntRet.vEndian.push_back( std::wstring( swsC ) ); }
					for ( const auto & swsC : nNames.vVfpSystem ) { ntRet.vVfpSystem.push_back( std::wstring( swsC ) ); }
					for ( auto & wsV : ntRet.vVfpSystem ) {
						for ( auto & wcC : wsV ) { if ( wcC >= L'A' && wcC <= L'Z' ) { wcC = wchar_t( wcC - L'A' + L'a' ); } }
					}
					for ( const auto & swsC : nNames.vStatus ) {
						std::wstring wsS( swsC );
						for ( auto & wcC : wsS ) { if ( wcC >= L'A' && wcC <= L'Z' ) { wcC = wchar_t( wcC - L'A' + L'a' ); } }
						ntRet.vStatus.push_back( wsS );
					}
					std::vector<CSecureWString> vA;
					CDisasmArmFormatter::AddNames( _DEC_WS_4FFE1F80_sp_lr_pc_fp_ip_sb_sl_apsr, vA );
					for ( const auto & swsC : vA ) { ntRet.vAliases.push_back( std::wstring( swsC ) ); }
					std::vector<CSecureWString> vT;
					CDisasmArmFormatter::AddNames( _DEC_WS_81B88428_f32_f64_s32_u32_32, vT );
					for ( const auto & swsC : vT ) { ntRet.vTypes.push_back( std::wstring( swsC ) ); }
				}
				catch ( ... ) {}
				return ntRet;
			}();
			return ntTable;
		}

		/**
		 * Determines whether a character separates words.
		 *
		 * \param _wcChar The character.
		 * \return Returns true for spaces and tabs.
		 **/
		inline bool													IsSpace( wchar_t _wcChar ) { return _wcChar == L' ' || _wcChar == L'\t' || _wcChar == wchar_t( 0x00A0 ); }

		/**
		 * Reads a number at the end of a name (r12, s31, c15).
		 *
		 * \param _wsText The name.
		 * \param _sStart The first digit.
		 * \param _ui32Max The largest number allowed.
		 * \param _ui32Value Receives the number.
		 * \return Returns true if the rest of the name is a number no larger than _ui32Max.
		 **/
		inline bool													Number( const std::wstring &_wsText, size_t _sStart, uint32_t _ui32Max, uint32_t &_ui32Value ) {
			if ( _sStart >= _wsText.size() || _wsText.size() - _sStart > 2 ) { return false; }
			uint32_t ui32V = 0;
			for ( size_t I = _sStart; I < _wsText.size(); ++I ) {
				if ( _wsText[I] < L'0' || _wsText[I] > L'9' ) { return false; }
				ui32V = ui32V * 10 + uint32_t( _wsText[I] - L'0' );
			}
			if ( _wsText.size() - _sStart == 2 && _wsText[_sStart] == L'0' ) { return false; }
			if ( ui32V > _ui32Max ) { return false; }
			_ui32Value = ui32V;
			return true;
		}

		/**
		 * Determines whether a register is a core register.
		 *
		 * \param _ui32Reg The register.
		 * \return Returns true for R0 through R15.
		 **/
		inline bool													IsCore( uint32_t _ui32Reg ) { return _ui32Reg < 16; }

		/**
		 * Determines whether a register is a low core register (R0 through R7).
		 *
		 * \param _ui32Reg The register.
		 * \return Returns true for R0 through R7.
		 **/
		inline bool													IsLow( uint32_t _ui32Reg ) { return _ui32Reg < 8; }

		/**
		 * Determines whether a register is a single-precision VFP register.
		 *
		 * \param _ui32Reg The register.
		 * \return Returns true for S0 through S31.
		 **/
		inline bool													IsS( uint32_t _ui32Reg ) { return _ui32Reg >= CDisasmArm::MX_R_S0 && _ui32Reg < CDisasmArm::MX_R_S0 + 32; }

		/**
		 * Determines whether a register is a double-precision VFP register.
		 *
		 * \param _ui32Reg The register.
		 * \return Returns true for D0 through D31.
		 **/
		inline bool													IsD( uint32_t _ui32Reg ) { return _ui32Reg >= CDisasmArm::MX_R_D0 && _ui32Reg < CDisasmArm::MX_R_D0 + 32; }

		/**
		 * Determines whether a register is a coprocessor register.
		 *
		 * \param _ui32Reg The register.
		 * \return Returns true for C0 through C15.
		 **/
		inline bool													IsCr( uint32_t _ui32Reg ) { return _ui32Reg >= CDisasmArm::MX_R_CR0 && _ui32Reg < CDisasmArm::MX_R_CR0 + 16; }

	}	// namespace

	CAssemblerArm::CAssemblerArm( uint32_t _ui32Model ) :
		m_ui32Model( _ui32Model ),
		m_daDecoder( _ui32Model ) {
	}
	CAssemblerArm::~CAssemblerArm() {
	}

	// == Functions.
	/**
	 * Assembles one instruction.
	 *
	 * \param _wsText The instruction.
	 * \param _dcContext The context (the address, and MX_DM_THUMB for Thumb).
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Symbols, or nullptr.
	 * \param _vModels Receives the encodings, the preferred first.
	 * \param _daeError Receives the error.
	 * \return Returns true if the instruction was assembled.
	 **/
	bool CAssemblerArm::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const {
		_vModels.clear();
		_daeError = MX_DIS_ASM_ERROR();
		try {
			if ( !SupportsSyntax( _daoOptions.ui32Syntax ) ) {
				_daeError.ui32Code = MX_DAE_UNSUPPORTED;
				return false;
			}
			std::wstring wsLine = _wsText;
			for ( size_t I = 0; I < wsLine.size(); ++I ) {
				if ( wsLine[I] == L';' || wsLine[I] == L'@' ) {
					wsLine.resize( I );
					break;
				}
			}
			size_t sPos = 0;
			while ( sPos < wsLine.size() && IsSpace( wsLine[sPos] ) ) { ++sPos; }
			const size_t sMnStart = sPos;
			while ( sPos < wsLine.size() && !IsSpace( wsLine[sPos] ) ) { ++sPos; }
			if ( sPos == sMnStart ) {
				_daeError.ui32Code = MX_DAE_SYNTAX;
				return false;
			}
			const std::wstring wsMn = Lower( wsLine.substr( sMnStart, sPos - sMnStart ) );
			std::vector<std::pair<uint16_t, uint32_t>> vSplits;
			std::vector<std::wstring> vTypes;
			SplitMnemonic( wsMn, vSplits, vTypes );
			if ( vSplits.empty() ) {
				_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
				_daeError.ui32Column = uint32_t( sMnStart );
				_daeError.ui32Length = uint32_t( sPos - sMnStart );
				return false;
			}
			const bool bThumb = (_dcContext.ui32Mode & MX_DM_THUMB) != 0;
			CParser pParser( wsLine, MX_NS_MOS, _pdsSymbols, _dcContext.ui64Address, this );
			pParser.SetPos( sPos );
			std::vector<MX_ARG> vArgs;
			if ( !ParseArgs( pParser, vArgs ) ) {
				_daeError = pParser.Error();
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_SYNTAX; }
				return false;
			}
			MX_DIS_ASM_ERROR daeFirst;
			std::vector<MX_CANDIDATE> vAll;
			for ( const auto & pSplit : vSplits ) {
				const bool bS = (pSplit.second & 0x100) != 0;
				const uint32_t ui32Cond = pSplit.second & 0xFF;
				std::vector<MX_CANDIDATE> vOut;
				MX_DIS_ASM_ERROR daeOne;
				const bool bOk = bThumb ? EncodeThumb( pSplit.first, bS, ui32Cond, vArgs, _dcContext.ui64Address, vOut, daeOne ) :
					EncodeArm( pSplit.first, bS, ui32Cond, vTypes, vArgs, _dcContext.ui64Address, vOut, daeOne );
				if ( !bOk ) {
					if ( daeFirst.ui32Code == MX_DAE_NONE || (daeFirst.ui32Code == MX_DAE_OPERAND_COUNT && daeOne.ui32Code != MX_DAE_NONE) ) { daeFirst = daeOne; }
					continue;
				}
				vAll.insert( vAll.end(), vOut.begin(), vOut.end() );
			}
			for ( const auto & cCand : vAll ) {
				MX_DIS_INSTRUCTION diCheck;
				m_daDecoder.Decode( cCand.ui8Bytes, cCand.ui8Size, _dcContext, MX_DDL_INFO, diCheck );
				if ( diCheck.ui8Size != cCand.ui8Size ) { continue; }
				if ( diCheck.ui32Errors & ~uint32_t( MX_DER_NOT_ACCEPTED | MX_DER_MISALIGNED ) ) {
					if ( (diCheck.ui32Errors & MX_DER_MODEL) && daeFirst.ui32Code == MX_DAE_NONE ) { daeFirst.ui32Code = MX_DAE_UNSUPPORTED; }
					continue;
				}
				bool bDup = false;
				for ( const auto & damOld : _vModels ) {
					if ( damOld.ui8Size == cCand.ui8Size && std::memcmp( damOld.ui8Code, cCand.ui8Bytes, cCand.ui8Size ) == 0 ) { bDup = true; }
				}
				if ( bDup ) { continue; }
				MX_DIS_ASM_MODEL damModel;
				std::memcpy( damModel.ui8Code, cCand.ui8Bytes, cCand.ui8Size );
				damModel.ui8Size = cCand.ui8Size;
				std::memset( damModel.ui8Mask, 0xFF, damModel.ui8Size );
				damModel.ui32Form = diCheck.ui32Form;
				if ( diCheck.ui8TargetCount && (diCheck.ui32FlowFlags & MX_DFF_RELATIVE) ) {
					damModel.ui32Flags |= MX_DAF_RELATIVE;
					damModel.i64JumpOffset = int64_t( diCheck.ui64Targets[0] - _dcContext.ui64Address );
				}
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
	 * Gets the bytes of instructions that do nothing (MOV R0, R0 in ARM, MOV R8, R8 in Thumb).
	 *
	 * \param _sSize The number of bytes.
	 * \param _dcContext The context.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true if the space can be filled exactly.
	 **/
	bool CAssemblerArm::Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.clear();
		const bool bThumb = (_dcContext.ui32Mode & MX_DM_THUMB) != 0;
		const size_t sUnit = bThumb ? 2 : 4;
		if ( _sSize % sUnit ) { return false; }
		try {
			for ( size_t I = 0; I < _sSize; I += sUnit ) {
				if ( bThumb ) {
					_vBytes.push_back( 0xC0 );
					_vBytes.push_back( 0x46 );
				}
				else {
					_vBytes.push_back( 0x00 );
					_vBytes.push_back( 0x00 );
					_vBytes.push_back( 0xA0 );
					_vBytes.push_back( 0xE1 );
				}
			}
			return true;
		}
		catch ( ... ) {
			_vBytes.clear();
			return false;
		}
	}

	/**
	 * Reads a register name.
	 *
	 * \param _wsLower The name, lowercase.
	 * \param _ui32Reg Receives the CDisasmArm::MX_REGISTERS ID.
	 * \param _ui32Mask Receives the PSR field mask of CPSR_fc and the like.
	 * \return Returns true if the name is a register.
	 **/
	bool CAssemblerArm::ParseRegister( const std::wstring &_wsLower, uint32_t &_ui32Reg, uint32_t &_ui32Mask ) {
		_ui32Mask = 0;
		if ( _wsLower.empty() ) { return false; }
		const MX_NAME_TABLE & ntNames = Names();
		uint32_t ui32N = 0;
		switch ( _wsLower[0] ) {
			case L'r' : {
				if ( Number( _wsLower, 1, 15, ui32N ) ) {
					_ui32Reg = ui32N;
					return true;
				}
				break;
			}
			case L's' : {
				if ( Number( _wsLower, 1, 31, ui32N ) ) {
					_ui32Reg = CDisasmArm::MX_R_S0 + ui32N;
					return true;
				}
				break;
			}
			case L'd' : {
				if ( Number( _wsLower, 1, 31, ui32N ) ) {
					_ui32Reg = CDisasmArm::MX_R_D0 + ui32N;
					return true;
				}
				break;
			}
			case L'c' : {
				if ( Number( _wsLower, 1, 15, ui32N ) || (_wsLower.size() > 2 && _wsLower[1] == L'r' && Number( _wsLower, 2, 15, ui32N )) ) {
					_ui32Reg = CDisasmArm::MX_R_CR0 + ui32N;
					return true;
				}
				break;
			}
			default : {}
		}
		static const uint32_t ui32Alias[] = { 13, 14, 15, 11, 12, 9, 10, CDisasmArm::MX_R_CPSR };
		for ( size_t I = 0; I < ntNames.vAliases.size() && I < std::size( ui32Alias ); ++I ) {
			if ( _wsLower == ntNames.vAliases[I] ) {
				_ui32Reg = ui32Alias[I];
				return true;
			}
		}
		for ( size_t I = 0; I < ntNames.vVfpSystem.size(); ++I ) {
			if ( !ntNames.vVfpSystem[I].empty() && _wsLower == ntNames.vVfpSystem[I] ) {
				_ui32Reg = CDisasmArm::MX_R_FPSID + uint32_t( I );
				return true;
			}
		}
		if ( ntNames.vStatus.size() >= 3 ) {
			if ( _wsLower == ntNames.vStatus[2] ) {
				_ui32Reg = CDisasmArm::MX_R_APSR_NZCV;
				return true;
			}
			for ( uint32_t I = 0; I < 2; ++I ) {
				const std::wstring & wsBase = ntNames.vStatus[I];
				if ( _wsLower == wsBase ) {
					_ui32Reg = CDisasmArm::MX_R_CPSR + I;
					return true;
				}
				if ( _wsLower.size() > wsBase.size() + 1 && _wsLower.compare( 0, wsBase.size(), wsBase ) == 0 && _wsLower[wsBase.size()] == L'_' ) {
					const CDisasmArmFormatter::MX_NAMES & nNames = CDisasmArmFormatter::Names();
					uint32_t ui32Mask = 0;
					for ( size_t J = wsBase.size() + 1; J < _wsLower.size(); ++J ) {
						bool bFound = false;
						for ( uint32_t K = 0; K < 4 && K < nNames.swsFields.size(); ++K ) {
							if ( _wsLower[J] == nNames.swsFields[K] && !(ui32Mask & (8U >> K)) ) {
								ui32Mask |= 8U >> K;
								bFound = true;
							}
						}
						if ( !bFound ) { return false; }
					}
					_ui32Reg = CDisasmArm::MX_R_CPSR + I;
					_ui32Mask = ui32Mask;
					return true;
				}
			}
		}
		return false;
	}

	/**
	 * Reads the operands.
	 *
	 * \param _pParser The parser, at the first operand.
	 * \param _vArgs Receives the operands.
	 * \return Returns true if the operands were read.
	 **/
	bool CAssemblerArm::ParseArgs( CParser &_pParser, std::vector<MX_ARG> &_vArgs ) const {
		_vArgs.clear();
		if ( _pParser.End() ) { return true; }
		while ( true ) {
			MX_ARG aArg;
			if ( !ParseArg( _pParser, aArg ) ) { return false; }
			_vArgs.push_back( aArg );
			if ( _pParser.End() ) { return true; }
			if ( !_pParser.Take( L',' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			if ( _vArgs.size() > 8 ) { return _pParser.Fail( MX_DAE_OPERAND_COUNT, _pParser.Pos(), _pParser.Pos() + 1 ); }
		}
	}

	/**
	 * Reads one operand.
	 *
	 * \param _pParser The parser.
	 * \param _aArg Receives the operand.
	 * \return Returns true if the operand was read.
	 **/
	bool CAssemblerArm::ParseArg( CParser &_pParser, MX_ARG &_aArg ) const {
		_aArg = MX_ARG();
		const MX_NAME_TABLE & ntNames = Names();
		_pParser.SkipSpaces();
		_aArg.sStart = _pParser.Pos();
		auto fDone = [&]() {
			_aArg.sEnd = _pParser.Pos();
			return true;
		};
		auto fValue = [&]( int64_t &_i64Value, bool &_bSymbol ) {
			MX_VALUE vValue;
			if ( !_pParser.Expression( vValue, false ) ) { return false; }
			if ( vValue.ui8Terms ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() ); }
			_i64Value = vValue.i64Constant;
			_bSymbol = vValue.bSymbol;
			return true;
		};
		auto fReg = [&]( uint32_t &_ui32Reg ) {
			std::wstring wsWord;
			if ( !_pParser.PeekWord( wsWord ) ) { return false; }
			uint32_t ui32Mask = 0;
			if ( !ParseRegister( wsWord, _ui32Reg, ui32Mask ) || ui32Mask ) { return false; }
			size_t sStart = 0;
			_pParser.Word( wsWord, sStart );
			return true;
		};
		auto fShift = [&]( MX_ARG &_aShift ) {
			std::wstring wsWord;
			if ( !_pParser.PeekWord( wsWord ) ) { return false; }
			for ( uint8_t I = 0; I < ntNames.vShifts.size(); ++I ) {
				if ( wsWord != ntNames.vShifts[I] ) { continue; }
				size_t sStart = 0;
				_pParser.Word( wsWord, sStart );
				_aShift.ui8Shift = I;
				if ( I == 4 ) { return true; }
				if ( _pParser.Take( L'#' ) ) {
					bool bSym = false;
					return fValue( _aShift.i64Value, bSym );
				}
				uint32_t ui32R = 0;
				if ( fReg( ui32R ) && IsCore( ui32R ) ) {
					_aShift.ui32Index = ui32R;
					return true;
				}
				bool bSym = false;
				return fValue( _aShift.i64Value, bSym );
			}
			return false;
		};

		const wchar_t wcC = _pParser.Peek();
		if ( wcC == L'[' ) {
			_pParser.Take( L'[' );
			_aArg.ui8Kind = MX_AK_MEM;
			if ( !fReg( _aArg.ui32Reg ) || !IsCore( _aArg.ui32Reg ) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() + 1 ); }
			auto fOffset = [&]() {
				if ( _pParser.Take( L'#' ) ) {
					_pParser.SkipSpaces();
					if ( _pParser.PeekAt( 0 ) == L'-' && _pParser.PeekAt( 1 ) == L'0' && (_pParser.PeekAt( 2 ) == L']' || _pParser.PeekAt( 2 ) == 0 || IsSpace( _pParser.PeekAt( 2 ) )) ) {
						_pParser.Take( L'-' );
						_pParser.Take( L'0' );
						_aArg.bSubtract = true;
						return true;
					}
					bool bSym = false;
					if ( !fValue( _aArg.i64Value, bSym ) ) { return false; }
					if ( _aArg.i64Value < 0 ) {
						_aArg.bSubtract = true;
						_aArg.i64Value = -_aArg.i64Value;
					}
					return true;
				}
				if ( _pParser.Take( L'{' ) ) {
					bool bSym = false;
					if ( !fValue( _aArg.i64Value, bSym ) || !_pParser.Take( L'}' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _aArg.sStart, _pParser.Pos() ); }
					_aArg.wsWord.push_back( L'{' );
					return true;
				}
				if ( _pParser.Take( L'-' ) ) { _aArg.bSubtract = true; }
				else { _pParser.Take( L'+' ); }
				uint32_t ui32R = 0;
				if ( !fReg( ui32R ) || !IsCore( ui32R ) ) {
					if ( _aArg.bSubtract ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() + 1 ); }
					bool bSym = false;
					if ( !fValue( _aArg.i64Value, bSym ) ) { return false; }
					if ( _aArg.i64Value < 0 ) {
						_aArg.bSubtract = true;
						_aArg.i64Value = -_aArg.i64Value;
					}
					return true;
				}
				_aArg.ui32Index = ui32R;
				if ( _pParser.Peek() == L',' ) {
					const size_t sSave = _pParser.Pos();
					_pParser.Take( L',' );
					MX_ARG aShift;
					if ( !fShift( aShift ) ) {
						_pParser.SetPos( sSave );
						return true;
					}
					_aArg.ui8Shift = aShift.ui8Shift;
					_aArg.wsWord.clear();
					if ( aShift.ui32Index != MX_DV_NO_REGISTER ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() ); }
					_aArg.ui32Mask = uint32_t( aShift.i64Value );
				}
				return true;
			};
			if ( _pParser.Take( L']' ) ) {
				if ( _pParser.Take( L'!' ) ) {
					_aArg.bWriteback = true;
					return fDone();
				}
				if ( _pParser.Peek() == L',' ) {
					const size_t sSave = _pParser.Pos();
					_pParser.Take( L',' );
					_pParser.SkipSpaces();
					const wchar_t wcN = _pParser.Peek();
					std::wstring wsWord;
					uint32_t ui32R = 0, ui32M = 0;
					const bool bReg = _pParser.PeekWord( wsWord ) && ParseRegister( wsWord, ui32R, ui32M ) && IsCore( ui32R );
					if ( wcN == L'#' || wcN == L'-' || wcN == L'+' || wcN == L'{' || bReg ) {
						_aArg.bPost = true;
						if ( !fOffset() ) { return false; }
						return fDone();
					}
					_pParser.SetPos( sSave );
				}
				return fDone();
			}
			if ( !_pParser.Take( L',' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			if ( !fOffset() ) { return false; }
			if ( !_pParser.Take( L']' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			if ( _pParser.Take( L'!' ) ) { _aArg.bWriteback = true; }
			return fDone();
		}
		if ( wcC == L'{' ) {
			_pParser.Take( L'{' );
			_pParser.SkipSpaces();
			const wchar_t wcF = _pParser.PeekAt( 0 );
			if ( wcF >= L'0' && wcF <= L'9' ) {
				_aArg.ui8Kind = MX_AK_OPTION;
				bool bSym = false;
				if ( !fValue( _aArg.i64Value, bSym ) || !_pParser.Take( L'}' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _aArg.sStart, _pParser.Pos() ); }
				return fDone();
			}
			_aArg.ui8Kind = MX_AK_LIST;
			uint32_t ui32Class = MX_DV_NO_REGISTER;
			while ( true ) {
				uint32_t ui32A = 0;
				if ( !fReg( ui32A ) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() + 1 ); }
				const uint32_t ui32Base = IsCore( ui32A ) ? 0U : (IsS( ui32A ) ? uint32_t( CDisasmArm::MX_R_S0 ) : (IsD( ui32A ) ? uint32_t( CDisasmArm::MX_R_D0 ) : uint32_t( MX_DV_NO_REGISTER )));
				if ( ui32Base == MX_DV_NO_REGISTER || (ui32Class != MX_DV_NO_REGISTER && ui32Class != ui32Base) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() ); }
				ui32Class = ui32Base;
				uint32_t ui32B = ui32A;
				if ( _pParser.Take( L'-' ) ) {
					if ( !fReg( ui32B ) || ui32B < ui32A || (IsCore( ui32B ) ? 0U : (IsS( ui32B ) ? uint32_t( CDisasmArm::MX_R_S0 ) : uint32_t( CDisasmArm::MX_R_D0 ))) != ui32Class ) {
						return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() );
					}
				}
				for ( uint32_t I = ui32A; I <= ui32B; ++I ) { _aArg.ui64List |= 1ULL << (I - ui32Class); }
				if ( _pParser.Take( L'}' ) ) { break; }
				if ( !_pParser.Take( L',' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			}
			_aArg.ui32Reg = ui32Class;
			if ( _pParser.Take( L'^' ) ) { _aArg.bUser = true; }
			return fDone();
		}
		if ( wcC == L'#' ) {
			_pParser.Take( L'#' );
			_aArg.ui8Kind = MX_AK_IMM;
			_aArg.bHash = true;
			_pParser.SkipSpaces();
			if ( _pParser.PeekAt( 0 ) == L'0' && _pParser.PeekAt( 1 ) == L'.' && _pParser.PeekAt( 2 ) == L'0' ) {
				_pParser.Take( L'0' );
				_pParser.Take( L'.' );
				while ( _pParser.PeekAt( 0 ) == L'0' ) { _pParser.SetPos( _pParser.Pos() + 1 ); }
				_aArg.bFloat = true;
				return fDone();
			}
			if ( !fValue( _aArg.i64Value, _aArg.bSymbol ) ) { return false; }
			return fDone();
		}
		std::wstring wsWord;
		if ( _pParser.PeekWord( wsWord ) ) {
			uint32_t ui32R = 0, ui32M = 0;
			if ( ParseRegister( wsWord, ui32R, ui32M ) ) {
				size_t sStart = 0;
				_pParser.Word( wsWord, sStart );
				_aArg.ui8Kind = MX_AK_REG;
				_aArg.ui32Reg = ui32R;
				_aArg.ui32Mask = ui32M;
				if ( ui32M == 0 && (ui32R == CDisasmArm::MX_R_CPSR || ui32R == CDisasmArm::MX_R_SPSR) ) { _aArg.ui32Mask = 0x10; }
				if ( IsD( ui32R ) && _pParser.Take( L'[' ) ) {
					bool bSym = false;
					int64_t i64Lane = 0;
					if ( !fValue( i64Lane, bSym ) || i64Lane < 0 || i64Lane > 1 || !_pParser.Take( L']' ) ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, _aArg.sStart, _pParser.Pos() ); }
					_aArg.i16Lane = int16_t( i64Lane );
				}
				if ( _pParser.Take( L'!' ) ) { _aArg.bWriteback = true; }
				return fDone();
			}
			MX_ARG aShift;
			const size_t sSave = _pParser.Pos();
			if ( fShift( aShift ) ) {
				aShift.ui8Kind = MX_AK_SHIFT;
				aShift.sStart = _aArg.sStart;
				aShift.sEnd = _pParser.Pos();
				_aArg = aShift;
				return true;
			}
			_pParser.SetPos( sSave );
			bool bKeyword = false;
			if ( wsWord.size() >= 2 && wsWord[0] == L'p' ) {
				uint32_t ui32N = 0;
				if ( Number( wsWord, 1, 15, ui32N ) ) { bKeyword = true; }
			}
			for ( const auto & wsE : ntNames.vEndian ) {
				if ( wsWord == wsE ) { bKeyword = true; }
			}
			if ( !bKeyword && !wsWord.empty() && wsWord.size() <= 3 ) {
				bool bFlags = true;
				for ( wchar_t wcF : wsWord ) {
					if ( ntNames.wsIflags.find( wcF ) == std::wstring::npos ) { bFlags = false; }
				}
				if ( bFlags ) { bKeyword = true; }
			}
			if ( bKeyword ) {
				size_t sStart = 0;
				_pParser.Word( wsWord, sStart );
				_aArg.ui8Kind = MX_AK_WORD;
				_aArg.wsWord = wsWord;
				return fDone();
			}
		}
		_aArg.ui8Kind = MX_AK_VALUE;
		if ( !fValue( _aArg.i64Value, _aArg.bSymbol ) ) { return false; }
		return fDone();
	}

	/**
	 * Finds the rotation encoding of an ARM modified immediate.
	 *
	 * \param _ui32Value The value.
	 * \param _ui32Imm12 Receives the 12 bits.
	 * \return Returns true if the value can be encoded.
	 **/
	bool CAssemblerArm::EncodeImmediate( uint32_t _ui32Value, uint32_t &_ui32Imm12 ) {
		for ( uint32_t R = 0; R < 16; ++R ) {
			const uint32_t ui32Rot = R * 2;
			const uint32_t ui32V = ui32Rot ? ((_ui32Value << ui32Rot) | (_ui32Value >> (32 - ui32Rot))) : _ui32Value;
			if ( ui32V <= 0xFF ) {
				_ui32Imm12 = (R << 8) | ui32V;
				return true;
			}
		}
		return false;
	}

	/**
	 * Splits a mnemonic into the operation, the S suffix, the condition, and data types.
	 *
	 * \param _wsLower The mnemonic, lowercase.
	 * \param _vSplits Receives the readings (operation, S, condition) that fit.
	 * \param _vTypes Receives the data types.
	 **/
	void CAssemblerArm::SplitMnemonic( const std::wstring &_wsLower, std::vector<std::pair<uint16_t, uint32_t>> &_vSplits, std::vector<std::wstring> &_vTypes ) {
		_vSplits.clear();
		_vTypes.clear();
		const MX_NAME_TABLE & ntNames = Names();
		std::wstring wsHead = _wsLower;
		const size_t sDot = wsHead.find( L'.' );
		if ( sDot != std::wstring::npos ) {
			std::wstring wsRest = wsHead.substr( sDot + 1 );
			wsHead.resize( sDot );
			size_t sStart = 0;
			while ( sStart <= wsRest.size() ) {
				size_t sNext = wsRest.find( L'.', sStart );
				if ( sNext == std::wstring::npos ) { sNext = wsRest.size(); }
				const std::wstring wsType = wsRest.substr( sStart, sNext - sStart );
				if ( !wsType.empty() && !(wsType.size() == 1 && (wsType[0] == L'n' || wsType[0] == L'w')) ) { _vTypes.push_back( wsType ); }
				sStart = sNext + 1;
			}
		}
		auto fCond = [&]( const std::wstring &_wsText, size_t _sPos, uint32_t &_ui32Cond ) -> size_t {
			for ( uint32_t I = 0; I < ntNames.vConditions.size(); ++I ) {
				const std::wstring & wsC = ntNames.vConditions[I];
				if ( !wsC.empty() && _wsText.compare( _sPos, wsC.size(), wsC ) == 0 ) {
					_ui32Cond = I < 15 ? I : (I == 15 ? 2U : 3U);
					return wsC.size();
				}
			}
			return 0;
		};
		for ( size_t sLen = wsHead.size(); sLen >= 1; --sLen ) {
			auto aIt = ntNames.mNames.find( wsHead.substr( 0, sLen ) );
			if ( aIt == ntNames.mNames.end() ) { continue; }
			const size_t sRest = wsHead.size() - sLen;
			std::vector<uint32_t> vFlags;
			if ( sRest == 0 ) { vFlags.push_back( 14 ); }
			else {
				uint32_t ui32Cond = 14;
				const size_t sS = ntNames.wsS.size();
				if ( wsHead.compare( sLen, sS, ntNames.wsS ) == 0 ) {
					if ( sRest == sS ) { vFlags.push_back( 14 | 0x100 ); }
					else {
						const size_t sC = fCond( wsHead, sLen + sS, ui32Cond );
						if ( sC && sLen + sS + sC == wsHead.size() ) { vFlags.push_back( ui32Cond | 0x100 ); }
					}
				}
				const size_t sC = fCond( wsHead, sLen, ui32Cond );
				if ( sC ) {
					if ( sLen + sC == wsHead.size() ) { vFlags.push_back( ui32Cond ); }
					else if ( wsHead.compare( sLen + sC, sS, ntNames.wsS ) == 0 && sLen + sC + sS == wsHead.size() ) { vFlags.push_back( ui32Cond | 0x100 ); }
				}
			}
			for ( uint16_t ui16Mn : aIt->second ) {
				for ( uint32_t ui32F : vFlags ) { _vSplits.emplace_back( ui16Mn, ui32F ); }
			}
		}
	}

	/**
	 * Encodes an ARM instruction.
	 *
	 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
	 * \param _bS True if the S suffix was written.
	 * \param _ui32Cond The condition (14 for always).
	 * \param _vTypes The data types written (.f32 and the like), lowercase without the dot.
	 * \param _vArgs The operands.
	 * \param _ui64Address The address.
	 * \param _vOut Receives the candidate encodings.
	 * \param _daeError Receives the error.
	 * \return Returns true if at least one encoding was made.
	 **/
	bool CAssemblerArm::EncodeArm( uint16_t _ui16Mnemonic, bool _bS, uint32_t _ui32Cond, const std::vector<std::wstring> &_vTypes, const std::vector<MX_ARG> &_vArgs,
		uint64_t _ui64Address, std::vector<MX_CANDIDATE> &_vOut, MX_DIS_ASM_ERROR &_daeError ) const {
		_vOut.clear();
		const size_t sArgs = _vArgs.size();
		const uint32_t ui32C = _ui32Cond << 28;
		auto fFail = [&]( uint32_t _ui32Code, size_t _sArg ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sArg < sArgs ) {
				_daeError.ui32Column = uint32_t( _vArgs[_sArg].sStart );
				_daeError.ui32Length = uint32_t( std::max<size_t>( _vArgs[_sArg].sEnd - _vArgs[_sArg].sStart, 1 ) );
			}
			return false;
		};
		auto fEmit = [&]( uint32_t _ui32Word ) {
			MX_CANDIDATE cCand;
			for ( uint32_t I = 0; I < 4; ++I ) { cCand.ui8Bytes[I] = uint8_t( _ui32Word >> (I * 8) ); }
			cCand.ui8Size = 4;
			_vOut.push_back( cCand );
			return true;
		};
		auto fCount = [&]( size_t _sMin, size_t _sMax ) { return sArgs >= _sMin && sArgs <= _sMax; };
		auto fCore = [&]( size_t _sArg, uint32_t &_ui32Reg ) {
			if ( _sArg >= sArgs || _vArgs[_sArg].ui8Kind != MX_AK_REG || !IsCore( _vArgs[_sArg].ui32Reg ) || _vArgs[_sArg].bWriteback ) { return false; }
			_ui32Reg = _vArgs[_sArg].ui32Reg;
			return true;
		};
		auto fImm = [&]( size_t _sArg, int64_t &_i64V ) {
			if ( _sArg >= sArgs || (_vArgs[_sArg].ui8Kind != MX_AK_IMM && _vArgs[_sArg].ui8Kind != MX_AK_VALUE) || _vArgs[_sArg].bFloat ) { return false; }
			_i64V = _vArgs[_sArg].i64Value;
			return true;
		};
		auto fCoreRegs = [&]( std::initializer_list<size_t> _ilArgs, uint32_t * _pui32Regs ) {
			size_t sI = 0;
			for ( size_t sArg : _ilArgs ) {
				if ( !fCore( sArg, _pui32Regs[sI] ) ) { return fFail( MX_DAE_BAD_OPERAND, sArg ); }
				++sI;
			}
			return true;
		};
		auto fShiftBits = [&]( const MX_ARG &_aShift, uint32_t &_ui32Bits, bool _bAllowReg ) {
			const uint32_t ui32Type = _aShift.ui8Shift;
			if ( ui32Type == 4 ) {
				_ui32Bits = 3U << 5;
				return true;
			}
			if ( _aShift.ui32Index != MX_DV_NO_REGISTER ) {
				if ( !_bAllowReg ) { return false; }
				_ui32Bits = (_aShift.ui32Index << 8) | (ui32Type << 5) | 0x10;
				return true;
			}
			const int64_t i64A = _aShift.i64Value;
			if ( ui32Type == 0 ) {
				if ( i64A < 0 || i64A > 31 ) { return false; }
				_ui32Bits = uint32_t( i64A ) << 7;
				return true;
			}
			if ( ui32Type == 3 ) {
				if ( i64A < 1 || i64A > 31 ) { return false; }
				_ui32Bits = (uint32_t( i64A ) << 7) | (3U << 5);
				return true;
			}
			if ( i64A < 1 || i64A > 32 ) { return false; }
			_ui32Bits = (uint32_t( i64A & 31 ) << 7) | (ui32Type << 5);
			return true;
		};
		auto fOperand2 = [&]( size_t _sArg, uint32_t &_ui32Bits, bool &_bImmFit, uint32_t &_ui32Value ) {
			_bImmFit = true;
			if ( _sArg >= sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, _sArg ); }
			const MX_ARG & aArg = _vArgs[_sArg];
			if ( aArg.ui8Kind == MX_AK_IMM || aArg.ui8Kind == MX_AK_VALUE ) {
				if ( aArg.bFloat || _sArg + 1 < sArgs ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
				if ( aArg.i64Value < INT32_MIN || aArg.i64Value > int64_t( UINT32_MAX ) ) { return fFail( MX_DAE_RANGE, _sArg ); }
				_ui32Value = uint32_t( aArg.i64Value );
				uint32_t ui32Imm12 = 0;
				if ( !EncodeImmediate( _ui32Value, ui32Imm12 ) ) {
					_bImmFit = false;
					return true;
				}
				_ui32Bits = (1U << 25) | ui32Imm12;
				return true;
			}
			uint32_t ui32Rm = 0;
			if ( !fCore( _sArg, ui32Rm ) ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			_ui32Bits = ui32Rm;
			if ( _sArg + 1 < sArgs ) {
				if ( _sArg + 2 < sArgs || _vArgs[_sArg+1].ui8Kind != MX_AK_SHIFT ) { return fFail( MX_DAE_BAD_OPERAND, _sArg + 1 ); }
				uint32_t ui32Sh = 0;
				if ( !fShiftBits( _vArgs[_sArg+1], ui32Sh, true ) ) { return fFail( MX_DAE_RANGE, _sArg + 1 ); }
				_ui32Bits |= ui32Sh;
			}
			return true;
		};
		auto fMem2 = [&]( size_t _sArg, uint32_t &_ui32Bits, bool _bT ) {
			if ( _sArg >= sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, _sArg ); }
			const MX_ARG & aMem = _vArgs[_sArg];
			if ( aMem.ui8Kind == MX_AK_VALUE && !_bT ) {
				const int64_t i64Off = int64_t( int32_t( uint32_t( aMem.i64Value ) - uint32_t( _ui64Address + 8 ) ) );
				if ( i64Off <= -4096 || i64Off >= 4096 ) { return fFail( MX_DAE_TARGET_RANGE, _sArg ); }
				_ui32Bits = (1U << 24) | (i64Off >= 0 ? (1U << 23) : 0) | (15U << 16) | uint32_t( i64Off >= 0 ? i64Off : -i64Off );
				return true;
			}
			if ( aMem.ui8Kind != MX_AK_MEM || !aMem.wsWord.empty() ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			const bool bP = !aMem.bPost;
			const bool bW = aMem.bWriteback;
			if ( _bT && (bP || bW) ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			_ui32Bits = (bP ? (1U << 24) : 0) | (aMem.bSubtract ? 0 : (1U << 23)) | ((bW || _bT) ? (1U << 21) : 0) | (aMem.ui32Reg << 16);
			if ( aMem.ui32Index != MX_DV_NO_REGISTER ) {
				_ui32Bits |= (1U << 25) | aMem.ui32Index;
				if ( aMem.ui8Shift != 0xFF ) {
					MX_ARG aSh;
					aSh.ui8Shift = aMem.ui8Shift;
					aSh.i64Value = int64_t( aMem.ui32Mask );
					uint32_t ui32Sh = 0;
					if ( !fShiftBits( aSh, ui32Sh, false ) ) { return fFail( MX_DAE_RANGE, _sArg ); }
					_ui32Bits |= ui32Sh;
				}
			}
			else {
				if ( aMem.i64Value < 0 || aMem.i64Value > 4095 ) { return fFail( MX_DAE_RANGE, _sArg ); }
				_ui32Bits |= uint32_t( aMem.i64Value );
				if ( !bP && !aMem.i64Value && !aMem.bSubtract && aMem.ui32Index == MX_DV_NO_REGISTER ) {}
			}
			return true;
		};
		auto fMem3 = [&]( size_t _sArg, uint32_t &_ui32Bits ) {
			if ( _sArg >= sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, _sArg ); }
			const MX_ARG & aMem = _vArgs[_sArg];
			if ( aMem.ui8Kind == MX_AK_VALUE ) {
				const int64_t i64Off = int64_t( int32_t( uint32_t( aMem.i64Value ) - uint32_t( _ui64Address + 8 ) ) );
				if ( i64Off <= -256 || i64Off >= 256 ) { return fFail( MX_DAE_TARGET_RANGE, _sArg ); }
				const uint32_t ui32A = uint32_t( i64Off >= 0 ? i64Off : -i64Off );
				_ui32Bits = (1U << 24) | (i64Off >= 0 ? (1U << 23) : 0) | (1U << 22) | (15U << 16) | ((ui32A >> 4) << 8) | (ui32A & 0xF);
				return true;
			}
			if ( aMem.ui8Kind != MX_AK_MEM || !aMem.wsWord.empty() || aMem.ui8Shift != 0xFF ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			const bool bP = !aMem.bPost;
			_ui32Bits = (bP ? (1U << 24) : 0) | (aMem.bSubtract ? 0 : (1U << 23)) | (aMem.bWriteback ? (1U << 21) : 0) | (aMem.ui32Reg << 16);
			if ( aMem.ui32Index != MX_DV_NO_REGISTER ) { _ui32Bits |= aMem.ui32Index; }
			else {
				if ( aMem.i64Value < 0 || aMem.i64Value > 255 ) { return fFail( MX_DAE_RANGE, _sArg ); }
				_ui32Bits |= (1U << 22) | ((uint32_t( aMem.i64Value ) >> 4) << 8) | (uint32_t( aMem.i64Value ) & 0xF);
			}
			return true;
		};
		auto fBranch = [&]( size_t _sArg, uint32_t &_ui32Off, bool _bHalf ) {
			if ( _sArg >= sArgs || (_vArgs[_sArg].ui8Kind != MX_AK_VALUE && _vArgs[_sArg].ui8Kind != MX_AK_IMM) ) { return fFail( MX_DAE_BAD_OPERAND, _sArg ); }
			const int64_t i64Off = int64_t( int32_t( uint32_t( _vArgs[_sArg].i64Value ) - uint32_t( _ui64Address + 8 ) ) );
			if ( (i64Off & (_bHalf ? 1 : 3)) ) { return fFail( MX_DAE_TARGET_RANGE, _sArg ); }
			if ( i64Off < -(int64_t( 1 ) << 25) || i64Off >= (int64_t( 1 ) << 25) ) { return fFail( MX_DAE_TARGET_RANGE, _sArg ); }
			_ui32Off = uint32_t( i64Off );
			return true;
		};
		auto fNoS = [&]() { return !_bS; };
		uint32_t ui32R[4] = {};
		const uint16_t ui16Mn = _ui16Mnemonic;

		if ( ui16Mn >= CDisasmArm::MX_M_VMLA && ui16Mn <= CDisasmArm::MX_M_FSTMDBX ) {
			if ( _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
			uint32_t ui32W = 0;
			if ( !EncodeVfp( ui16Mn, _ui32Cond, _vTypes, _vArgs, _ui64Address, ui32W, _daeError ) ) { return false; }
			return fEmit( ui32W );
		}
		if ( !_vTypes.empty() ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }

		if ( ui16Mn >= CDisasmArm::MX_M_AND && ui16Mn <= CDisasmArm::MX_M_MVN ) {
			const uint32_t ui32Op = ui16Mn - CDisasmArm::MX_M_AND;
			const bool bCmp = ui32Op >= 8 && ui32Op <= 11;
			const bool bMov = ui32Op == 13 || ui32Op == 15;
			if ( bCmp && _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
			uint32_t ui32Rd = 0, ui32Rn = 0;
			size_t sOp2 = 0;
			if ( bCmp ) {
				if ( !fCore( 0, ui32Rn ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				sOp2 = 1;
			}
			else if ( bMov ) {
				if ( !fCore( 0, ui32Rd ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				sOp2 = 1;
			}
			else {
				if ( !fCore( 0, ui32Rd ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( sArgs >= 3 && _vArgs[1].ui8Kind == MX_AK_REG && _vArgs[2].ui8Kind != MX_AK_SHIFT ) {
					if ( !fCore( 1, ui32Rn ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					sOp2 = 2;
				}
				else {
					ui32Rn = ui32Rd;
					sOp2 = 1;
				}
			}
			uint32_t ui32Bits = 0, ui32Value = 0;
			bool bFit = true;
			if ( !fOperand2( sOp2, ui32Bits, bFit, ui32Value ) ) { return false; }
			auto fWord = [&]( uint32_t _ui32Op, uint32_t _ui32Bits ) {
				const bool bC = _ui32Op >= 8 && _ui32Op <= 11;
				const bool bM = _ui32Op == 13 || _ui32Op == 15;
				return ui32C | (_ui32Op << 21) | ((_bS || bC) ? (1U << 20) : 0) | (bM ? 0 : (ui32Rn << 16)) | (bC ? 0 : (ui32Rd << 12)) | _ui32Bits;
			};
			if ( bFit ) { return fEmit( fWord( ui32Op, ui32Bits ) ); }
			uint32_t ui32Alt = 0xFF, ui32AltValue = 0;
			switch ( ui32Op ) {
				case 13 : { ui32Alt = 15; ui32AltValue = ~ui32Value; break; }
				case 15 : { ui32Alt = 13; ui32AltValue = ~ui32Value; break; }
				case 4 : { ui32Alt = 2; ui32AltValue = uint32_t( -int32_t( ui32Value ) ); break; }
				case 2 : { ui32Alt = 4; ui32AltValue = uint32_t( -int32_t( ui32Value ) ); break; }
				case 10 : { ui32Alt = 11; ui32AltValue = uint32_t( -int32_t( ui32Value ) ); break; }
				case 11 : { ui32Alt = 10; ui32AltValue = uint32_t( -int32_t( ui32Value ) ); break; }
				case 0 : { ui32Alt = 14; ui32AltValue = ~ui32Value; break; }
				case 14 : { ui32Alt = 0; ui32AltValue = ~ui32Value; break; }
				case 5 : { ui32Alt = 6; ui32AltValue = ~ui32Value; break; }
				case 6 : { ui32Alt = 5; ui32AltValue = ~ui32Value; break; }
				default : {}
			}
			uint32_t ui32Imm12 = 0;
			if ( ui32Alt != 0xFF && EncodeImmediate( ui32AltValue, ui32Imm12 ) ) { return fEmit( fWord( ui32Alt, (1U << 25) | ui32Imm12 ) ); }
			return fFail( MX_DAE_RANGE, sOp2 );
		}
		switch ( ui16Mn ) {
			case CDisasmArm::MX_M_LSL : {}
			case CDisasmArm::MX_M_LSR : {}
			case CDisasmArm::MX_M_ASR : {}
			case CDisasmArm::MX_M_ROR : {
				const uint32_t ui32Type = ui16Mn - CDisasmArm::MX_M_LSL;
				if ( !fCount( 2, 3 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Rd = 0, ui32Rm = 0;
				if ( !fCore( 0, ui32Rd ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const size_t sAmt = sArgs == 3 ? 2 : 1;
				if ( sArgs == 3 ) {
					if ( !fCore( 1, ui32Rm ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				}
				else { ui32Rm = ui32Rd; }
				MX_ARG aSh;
				aSh.ui8Shift = uint8_t( ui32Type );
				uint32_t ui32Rs = 0;
				if ( fCore( sAmt, ui32Rs ) ) { aSh.ui32Index = ui32Rs; }
				else if ( !fImm( sAmt, aSh.i64Value ) ) { return fFail( MX_DAE_BAD_OPERAND, sAmt ); }
				uint32_t ui32Sh = 0;
				if ( aSh.ui32Index == MX_DV_NO_REGISTER && aSh.i64Value == 0 && ui32Type != 3 ) {
					ui32Sh = 0;
				}
				else if ( !fShiftBits( aSh, ui32Sh, true ) ) { return fFail( MX_DAE_RANGE, sAmt ); }
				return fEmit( ui32C | (13U << 21) | (_bS ? (1U << 20) : 0) | (ui32Rd << 12) | ui32Sh | ui32Rm );
			}
			case CDisasmArm::MX_M_RRX : {
				if ( !fCount( 2, 2 ) || !fCoreRegs( { 0, 1 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | (13U << 21) | (_bS ? (1U << 20) : 0) | (ui32R[0] << 12) | (3U << 5) | ui32R[1] );
			}
			case CDisasmArm::MX_M_NOP : {
				if ( _bS || sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, 0 ); }
				if ( CDisasmArm::ModelHas( m_ui32Model, CDisasmArm::MX_I_6K ) ) { fEmit( ui32C | 0x0320F000 ); }
				return fEmit( ui32C | 0x01A00000 );
			}
			case CDisasmArm::MX_M_YIELD : {}
			case CDisasmArm::MX_M_WFE : {}
			case CDisasmArm::MX_M_WFI : {}
			case CDisasmArm::MX_M_SEV : {
				if ( _bS || sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, 0 ); }
				return fEmit( ui32C | 0x0320F000 | uint32_t( ui16Mn - CDisasmArm::MX_M_YIELD + 1 ) );
			}
			case CDisasmArm::MX_M_MUL : {
				if ( !fCount( 2, 3 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				if ( sArgs == 2 ) {
					if ( !fCoreRegs( { 0, 1 }, ui32R ) ) { return false; }
					ui32R[2] = ui32R[0];
				}
				else if ( !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return false; }
				return fEmit( ui32C | 0x00000090 | (_bS ? (1U << 20) : 0) | (ui32R[0] << 16) | (ui32R[2] << 8) | ui32R[1] );
			}
			case CDisasmArm::MX_M_MLA : {
				if ( !fCount( 4, 4 ) || !fCoreRegs( { 0, 1, 2, 3 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | 0x00200090 | (_bS ? (1U << 20) : 0) | (ui32R[0] << 16) | (ui32R[3] << 12) | (ui32R[2] << 8) | ui32R[1] );
			}
			case CDisasmArm::MX_M_UMAAL : {}
			case CDisasmArm::MX_M_UMULL : {}
			case CDisasmArm::MX_M_UMLAL : {}
			case CDisasmArm::MX_M_SMULL : {}
			case CDisasmArm::MX_M_SMLAL : {
				static const uint32_t ui32Base[5] = { 0x00400090, 0x00800090, 0x00A00090, 0x00C00090, 0x00E00090 };
				if ( ui16Mn == CDisasmArm::MX_M_UMAAL && _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( !fCount( 4, 4 ) || !fCoreRegs( { 0, 1, 2, 3 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | ui32Base[ui16Mn - CDisasmArm::MX_M_UMAAL] | (_bS ? (1U << 20) : 0) | (ui32R[1] << 16) | (ui32R[0] << 12) | (ui32R[3] << 8) | ui32R[2] );
			}
			default : {}
		}
		if ( _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
		(void)fNoS;
		if ( ui16Mn >= CDisasmArm::MX_M_SMLABB && ui16Mn <= CDisasmArm::MX_M_SMULTT ) {
			const uint32_t ui32Idx = ui16Mn - CDisasmArm::MX_M_SMLABB;
			uint32_t ui32Base = 0;
			uint32_t ui32Kind = 0;
			if ( ui32Idx < 4 ) { ui32Base = 0x01000080 | (ui32Idx << 5); ui32Kind = 1; }
			else if ( ui32Idx < 6 ) { ui32Base = 0x01200080 | ((ui32Idx - 4) << 6); ui32Kind = 1; }
			else if ( ui32Idx < 8 ) { ui32Base = 0x012000A0 | ((ui32Idx - 6) << 6); ui32Kind = 0; }
			else if ( ui32Idx < 12 ) { ui32Base = 0x01400080 | ((ui32Idx - 8) << 5); ui32Kind = 2; }
			else { ui32Base = 0x01600080 | ((ui32Idx - 12) << 5); ui32Kind = 0; }
			if ( ui32Kind == 0 ) {
				if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | ui32Base | (ui32R[0] << 16) | (ui32R[2] << 8) | ui32R[1] );
			}
			if ( !fCount( 4, 4 ) || !fCoreRegs( { 0, 1, 2, 3 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
			if ( ui32Kind == 1 ) { return fEmit( ui32C | ui32Base | (ui32R[0] << 16) | (ui32R[3] << 12) | (ui32R[2] << 8) | ui32R[1] ); }
			return fEmit( ui32C | ui32Base | (ui32R[1] << 16) | (ui32R[0] << 12) | (ui32R[3] << 8) | ui32R[2] );
		}
		if ( ui16Mn >= CDisasmArm::MX_M_SADD16 && ui16Mn <= CDisasmArm::MX_M_UHSUB8 ) {
			static const uint32_t ui32Pre[6] = { 1, 2, 3, 5, 6, 7 };
			static const uint32_t ui32Ops[6] = { 0, 1, 2, 3, 4, 7 };
			const uint32_t ui32Idx = ui16Mn - CDisasmArm::MX_M_SADD16;
			if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
			return fEmit( ui32C | 0x06000F10 | (ui32Pre[ui32Idx / 6] << 20) | (ui32Ops[ui32Idx % 6] << 5) | (ui32R[1] << 16) | (ui32R[0] << 12) | ui32R[2] );
		}
		if ( ui16Mn >= CDisasmArm::MX_M_SXTAB16 && ui16Mn <= CDisasmArm::MX_M_UXTH ) {
			static const uint32_t ui32Op[12] = { 0x00, 0x00, 0x20, 0x20, 0x30, 0x30, 0x40, 0x40, 0x60, 0x60, 0x70, 0x70 };
			const uint32_t ui32Idx = ui16Mn - CDisasmArm::MX_M_SXTAB16;
			const bool bAcc = !(ui32Idx & 1);
			const size_t sRegs = bAcc ? 3 : 2;
			if ( !fCount( sRegs, sRegs + 1 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
			if ( bAcc ? !fCoreRegs( { 0, 1, 2 }, ui32R ) : !fCoreRegs( { 0, 1 }, ui32R ) ) { return false; }
			uint32_t ui32Rot = 0;
			if ( sArgs > sRegs ) {
				const MX_ARG & aSh = _vArgs[sRegs];
				if ( aSh.ui8Kind != MX_AK_SHIFT || aSh.ui8Shift != 3 || aSh.ui32Index != MX_DV_NO_REGISTER || (aSh.i64Value != 0 && aSh.i64Value != 8 && aSh.i64Value != 16 && aSh.i64Value != 24) ) {
					return fFail( MX_DAE_BAD_OPERAND, sRegs );
				}
				ui32Rot = uint32_t( aSh.i64Value / 8 );
			}
			const uint32_t ui32Rn = bAcc ? ui32R[1] : 15;
			const uint32_t ui32Rm = bAcc ? ui32R[2] : ui32R[1];
			return fEmit( ui32C | 0x06800070 | (ui32Op[ui32Idx] << 16) | (ui32Rn << 16) | (ui32R[0] << 12) | (ui32Rot << 10) | ui32Rm );
		}
		if ( ui16Mn >= CDisasmArm::MX_M_SMLAD && ui16Mn <= CDisasmArm::MX_M_USADA8 ) {
			struct MX_MED { uint32_t ui32Base; uint8_t ui8Kind; };
			static const MX_MED mMed[] = {
				{ 0x07000010, 1 }, { 0x07000030, 1 }, { 0x0700F010, 0 }, { 0x0700F030, 0 }, { 0x07000050, 1 }, { 0x07000070, 1 }, { 0x0700F050, 0 }, { 0x0700F070, 0 },
				{ 0x07400010, 2 }, { 0x07400030, 2 }, { 0x07400050, 2 }, { 0x07400070, 2 },
				{ 0x07500010, 1 }, { 0x07500030, 1 }, { 0x0750F010, 0 }, { 0x0750F030, 0 }, { 0x075000D0, 1 }, { 0x075000F0, 1 },
				{ 0x0780F010, 0 }, { 0x07800010, 1 },
			};
			const MX_MED & mOne = mMed[ui16Mn - CDisasmArm::MX_M_SMLAD];
			if ( mOne.ui8Kind == 0 ) {
				if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | mOne.ui32Base | (ui32R[0] << 16) | (ui32R[2] << 8) | ui32R[1] );
			}
			if ( !fCount( 4, 4 ) || !fCoreRegs( { 0, 1, 2, 3 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
			if ( mOne.ui8Kind == 1 ) {
				if ( ui32R[3] == 15 ) { return fFail( MX_DAE_BAD_OPERAND, 3 ); }
				return fEmit( ui32C | mOne.ui32Base | (ui32R[0] << 16) | (ui32R[3] << 12) | (ui32R[2] << 8) | ui32R[1] );
			}
			return fEmit( ui32C | mOne.ui32Base | (ui32R[1] << 16) | (ui32R[0] << 12) | (ui32R[3] << 8) | ui32R[2] );
		}
		switch ( ui16Mn ) {
			case CDisasmArm::MX_M_QADD : {}
			case CDisasmArm::MX_M_QSUB : {}
			case CDisasmArm::MX_M_QDADD : {}
			case CDisasmArm::MX_M_QDSUB : {
				if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | 0x01000050 | (uint32_t( ui16Mn - CDisasmArm::MX_M_QADD ) << 21) | (ui32R[2] << 16) | (ui32R[0] << 12) | ui32R[1] );
			}
			case CDisasmArm::MX_M_CLZ : {
				if ( !fCount( 2, 2 ) || !fCoreRegs( { 0, 1 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | 0x016F0F10 | (ui32R[0] << 12) | ui32R[1] );
			}
			case CDisasmArm::MX_M_MRS : {
				if ( !fCount( 2, 2 ) || !fCore( 0, ui32R[0] ) || _vArgs[1].ui8Kind != MX_AK_REG || (_vArgs[1].ui32Reg != CDisasmArm::MX_R_CPSR && _vArgs[1].ui32Reg != CDisasmArm::MX_R_SPSR) ||
					_vArgs[1].ui32Mask != 0x10 ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				return fEmit( ui32C | 0x010F0000 | (_vArgs[1].ui32Reg == CDisasmArm::MX_R_SPSR ? (1U << 22) : 0) | (ui32R[0] << 12) );
			}
			case CDisasmArm::MX_M_MSR : {
				if ( !fCount( 2, 2 ) || _vArgs[0].ui8Kind != MX_AK_REG || (_vArgs[0].ui32Reg != CDisasmArm::MX_R_CPSR && _vArgs[0].ui32Reg != CDisasmArm::MX_R_SPSR) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Mask = _vArgs[0].ui32Mask;
				if ( ui32Mask == 0x10 ) { ui32Mask = 9; }
				const uint32_t ui32Rb = (_vArgs[0].ui32Reg == CDisasmArm::MX_R_SPSR ? (1U << 22) : 0) | (ui32Mask << 16);
				if ( fCore( 1, ui32R[1] ) ) { return fEmit( ui32C | 0x0120F000 | ui32Rb | ui32R[1] ); }
				int64_t i64V = 0;
				uint32_t ui32Imm12 = 0;
				if ( !fImm( 1, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( !EncodeImmediate( uint32_t( i64V ), ui32Imm12 ) ) { return fFail( MX_DAE_RANGE, 1 ); }
				return fEmit( ui32C | 0x0320F000 | ui32Rb | ui32Imm12 );
			}
			case CDisasmArm::MX_M_BX : {}
			case CDisasmArm::MX_M_BXJ : {
				if ( !fCount( 1, 1 ) || !fCore( 0, ui32R[0] ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | (ui16Mn == CDisasmArm::MX_M_BX ? 0x012FFF10 : 0x012FFF20) | ui32R[0] );
			}
			case CDisasmArm::MX_M_BLX : {
				if ( !fCount( 1, 1 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				if ( fCore( 0, ui32R[0] ) ) { return fEmit( ui32C | 0x012FFF30 | ui32R[0] ); }
				if ( _ui32Cond != 14 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Off = 0;
				if ( !fBranch( 0, ui32Off, true ) ) { return false; }
				return fEmit( 0xFA000000 | ((ui32Off & 2) << 23) | ((ui32Off >> 2) & 0x00FFFFFF) );
			}
			case CDisasmArm::MX_M_B : {}
			case CDisasmArm::MX_M_BL : {
				if ( !fCount( 1, 1 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Off = 0;
				if ( !fBranch( 0, ui32Off, false ) ) { return false; }
				return fEmit( ui32C | (ui16Mn == CDisasmArm::MX_M_B ? 0x0A000000 : 0x0B000000) | ((ui32Off >> 2) & 0x00FFFFFF) );
			}
			case CDisasmArm::MX_M_SVC : {
				int64_t i64V = 0;
				if ( !fCount( 1, 1 ) || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( i64V < 0 || i64V > 0xFFFFFF ) { return fFail( MX_DAE_RANGE, 0 ); }
				return fEmit( ui32C | 0x0F000000 | uint32_t( i64V ) );
			}
			case CDisasmArm::MX_M_BKPT : {}
			case CDisasmArm::MX_M_UDF : {
				int64_t i64V = 0;
				if ( _ui32Cond != 14 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( sArgs == 0 ) { i64V = 0; }
				else if ( !fCount( 1, 1 ) || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( i64V < 0 || i64V > 0xFFFF ) { return fFail( MX_DAE_RANGE, 0 ); }
				const uint32_t ui32V = uint32_t( i64V );
				return fEmit( (ui16Mn == CDisasmArm::MX_M_BKPT ? 0xE1200070 : 0xE7F000F0) | ((ui32V >> 4) << 8) | (ui32V & 0xF) );
			}
			case CDisasmArm::MX_M_SWP : {}
			case CDisasmArm::MX_M_SWPB : {
				if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const MX_ARG & aMem = _vArgs[2];
				if ( aMem.ui8Kind != MX_AK_MEM || aMem.bPost || aMem.bWriteback || aMem.ui32Index != MX_DV_NO_REGISTER || aMem.i64Value || aMem.bSubtract || !aMem.wsWord.empty() ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
				return fEmit( ui32C | 0x01000090 | (ui16Mn == CDisasmArm::MX_M_SWPB ? (1U << 22) : 0) | (aMem.ui32Reg << 16) | (ui32R[0] << 12) | ui32R[1] );
			}
			case CDisasmArm::MX_M_LDREX : {}
			case CDisasmArm::MX_M_LDREXB : {}
			case CDisasmArm::MX_M_LDREXH : {}
			case CDisasmArm::MX_M_LDREXD : {}
			case CDisasmArm::MX_M_STREX : {}
			case CDisasmArm::MX_M_STREXB : {}
			case CDisasmArm::MX_M_STREXH : {}
			case CDisasmArm::MX_M_STREXD : {
				uint32_t ui32Base = 0;
				size_t sRegs = 1;
				bool bLoad = true;
				switch ( ui16Mn ) {
					case CDisasmArm::MX_M_LDREX : { ui32Base = 0x01900F9F; break; }
					case CDisasmArm::MX_M_LDREXB : { ui32Base = 0x01D00F9F; break; }
					case CDisasmArm::MX_M_LDREXH : { ui32Base = 0x01F00F9F; break; }
					case CDisasmArm::MX_M_LDREXD : { ui32Base = 0x01B00F9F; sRegs = 2; break; }
					case CDisasmArm::MX_M_STREX : { ui32Base = 0x01800F90; sRegs = 2; bLoad = false; break; }
					case CDisasmArm::MX_M_STREXB : { ui32Base = 0x01C00F90; sRegs = 2; bLoad = false; break; }
					case CDisasmArm::MX_M_STREXH : { ui32Base = 0x01E00F90; sRegs = 2; bLoad = false; break; }
					default : { ui32Base = 0x01A00F90; sRegs = 3; bLoad = false; break; }
				}
				size_t sGiven = sArgs ? sArgs - 1 : 0;
				const bool bPair = ui16Mn == CDisasmArm::MX_M_LDREXD || ui16Mn == CDisasmArm::MX_M_STREXD;
				if ( bPair && sGiven + 1 == sRegs ) { sGiven = sRegs; }
				else if ( !fCount( sRegs + 1, sRegs + 1 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				const size_t sMem = sArgs - 1;
				for ( size_t I = 0; I < sMem; ++I ) {
					if ( !fCore( I, ui32R[I] ) ) { return fFail( MX_DAE_BAD_OPERAND, I ); }
				}
				if ( bPair && sMem == sRegs ) {
					const uint32_t ui32First = bLoad ? ui32R[0] : ui32R[1];
					const uint32_t ui32Second = bLoad ? ui32R[1] : ui32R[2];
					if ( ui32Second != ((ui32First + 1) & 15) ) { return fFail( MX_DAE_BAD_OPERAND, bLoad ? 1 : 2 ); }
				}
				const MX_ARG & aMem = _vArgs[sMem];
				if ( aMem.ui8Kind != MX_AK_MEM || aMem.bPost || aMem.bWriteback || aMem.ui32Index != MX_DV_NO_REGISTER || aMem.i64Value || aMem.bSubtract || !aMem.wsWord.empty() ) { return fFail( MX_DAE_BAD_OPERAND, sMem ); }
				uint32_t ui32W = ui32C | ui32Base | (aMem.ui32Reg << 16) | (ui32R[0] << 12);
				if ( !bLoad ) { ui32W = (ui32W & ~0xFU) | ui32R[1]; }
				return fEmit( ui32W );
			}
			case CDisasmArm::MX_M_LDR : {}
			case CDisasmArm::MX_M_STR : {}
			case CDisasmArm::MX_M_LDRB : {}
			case CDisasmArm::MX_M_STRB : {}
			case CDisasmArm::MX_M_LDRT : {}
			case CDisasmArm::MX_M_STRT : {}
			case CDisasmArm::MX_M_LDRBT : {}
			case CDisasmArm::MX_M_STRBT : {
				const bool bL = ui16Mn == CDisasmArm::MX_M_LDR || ui16Mn == CDisasmArm::MX_M_LDRB || ui16Mn == CDisasmArm::MX_M_LDRT || ui16Mn == CDisasmArm::MX_M_LDRBT;
				const bool bB = ui16Mn == CDisasmArm::MX_M_LDRB || ui16Mn == CDisasmArm::MX_M_STRB || ui16Mn == CDisasmArm::MX_M_LDRBT || ui16Mn == CDisasmArm::MX_M_STRBT;
				const bool bT = ui16Mn >= CDisasmArm::MX_M_LDRT && ui16Mn <= CDisasmArm::MX_M_STRBT;
				if ( !fCount( 2, 2 ) || !fCore( 0, ui32R[0] ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Bits = 0;
				if ( !fMem2( 1, ui32Bits, bT ) ) { return false; }
				return fEmit( ui32C | 0x04000000 | ui32Bits | (bB ? (1U << 22) : 0) | (bL ? (1U << 20) : 0) | (ui32R[0] << 12) );
			}
			case CDisasmArm::MX_M_LDRH : {}
			case CDisasmArm::MX_M_STRH : {}
			case CDisasmArm::MX_M_LDRSB : {}
			case CDisasmArm::MX_M_LDRSH : {}
			case CDisasmArm::MX_M_LDRD : {}
			case CDisasmArm::MX_M_STRD : {
				uint32_t ui32Op = 0;
				switch ( ui16Mn ) {
					case CDisasmArm::MX_M_LDRH : { ui32Op = (1U << 20) | (1U << 5); break; }
					case CDisasmArm::MX_M_STRH : { ui32Op = 1U << 5; break; }
					case CDisasmArm::MX_M_LDRSB : { ui32Op = (1U << 20) | (2U << 5); break; }
					case CDisasmArm::MX_M_LDRSH : { ui32Op = (1U << 20) | (3U << 5); break; }
					case CDisasmArm::MX_M_LDRD : { ui32Op = 2U << 5; break; }
					default : { ui32Op = 3U << 5; break; }
				}
				const bool bD = ui16Mn == CDisasmArm::MX_M_LDRD || ui16Mn == CDisasmArm::MX_M_STRD;
				size_t sMem = 1;
				if ( !fCore( 0, ui32R[0] ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( bD && sArgs == 3 ) {
					if ( !fCore( 1, ui32R[1] ) || ui32R[1] != ((ui32R[0] + 1) & 15) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					sMem = 2;
				}
				if ( sArgs != sMem + 1 ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Bits = 0;
				if ( !fMem3( sMem, ui32Bits ) ) { return false; }
				return fEmit( ui32C | 0x00000090 | ui32Op | ui32Bits | (ui32R[0] << 12) );
			}
			case CDisasmArm::MX_M_LDM : {}
			case CDisasmArm::MX_M_LDMIB : {}
			case CDisasmArm::MX_M_LDMDA : {}
			case CDisasmArm::MX_M_LDMDB : {}
			case CDisasmArm::MX_M_STM : {}
			case CDisasmArm::MX_M_STMIB : {}
			case CDisasmArm::MX_M_STMDA : {}
			case CDisasmArm::MX_M_STMDB : {
				static const uint32_t ui32Pu[8] = { 1, 3, 0, 2, 1, 3, 0, 2 };
				const uint32_t ui32Idx = ui16Mn - CDisasmArm::MX_M_LDM;
				const bool bL = ui32Idx < 4;
				if ( !fCount( 2, 2 ) || _vArgs[0].ui8Kind != MX_AK_REG || !IsCore( _vArgs[0].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const MX_ARG & aList = _vArgs[1];
				if ( aList.ui8Kind != MX_AK_LIST || aList.ui32Reg != 0 || !aList.ui64List ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				return fEmit( ui32C | 0x08000000 | (ui32Pu[ui32Idx] << 23) | (aList.bUser ? (1U << 22) : 0) | (_vArgs[0].bWriteback ? (1U << 21) : 0) | (bL ? (1U << 20) : 0) |
					(_vArgs[0].ui32Reg << 16) | uint32_t( aList.ui64List & 0xFFFF ) );
			}
			case CDisasmArm::MX_M_PUSH : {}
			case CDisasmArm::MX_M_POP : {
				const bool bPop = ui16Mn == CDisasmArm::MX_M_POP;
				if ( !fCount( 1, 1 ) || _vArgs[0].ui8Kind != MX_AK_LIST || _vArgs[0].ui32Reg != 0 || !_vArgs[0].ui64List || _vArgs[0].bUser ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const uint64_t ui64List = _vArgs[0].ui64List;
				if ( (ui64List & (ui64List - 1)) == 0 ) {
					uint32_t ui32Reg = 0;
					while ( !(ui64List & (1ULL << ui32Reg)) ) { ++ui32Reg; }
					fEmit( ui32C | (bPop ? 0x049D0004 : 0x052D0004) | (ui32Reg << 12) );
				}
				return fEmit( ui32C | (bPop ? 0x08BD0000 : 0x092D0000) | uint32_t( ui64List & 0xFFFF ) );
			}
			case CDisasmArm::MX_M_ADR : {
				if ( !fCount( 2, 2 ) || !fCore( 0, ui32R[0] ) || (_vArgs[1].ui8Kind != MX_AK_VALUE && _vArgs[1].ui8Kind != MX_AK_IMM) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const int64_t i64Off = int64_t( int32_t( uint32_t( _vArgs[1].i64Value ) - uint32_t( _ui64Address + 8 ) ) );
				uint32_t ui32Imm12 = 0;
				if ( EncodeImmediate( uint32_t( i64Off ), ui32Imm12 ) ) { fEmit( ui32C | 0x028F0000 | (ui32R[0] << 12) | ui32Imm12 ); }
				if ( EncodeImmediate( uint32_t( -i64Off ), ui32Imm12 ) ) { fEmit( ui32C | 0x024F0000 | (ui32R[0] << 12) | ui32Imm12 ); }
				if ( _vOut.empty() ) { return fFail( MX_DAE_TARGET_RANGE, 1 ); }
				if ( _vOut.size() > 1 && i64Off < 0 ) { std::swap( _vOut[0], _vOut[1] ); }
				return true;
			}
			case CDisasmArm::MX_M_NEG : {
				if ( !fCount( 2, 2 ) || !fCoreRegs( { 0, 1 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | 0x02600000 | (ui32R[1] << 16) | (ui32R[0] << 12) );
			}
			case CDisasmArm::MX_M_CDP : {}
			case CDisasmArm::MX_M_CDP2 : {}
			case CDisasmArm::MX_M_MCR : {}
			case CDisasmArm::MX_M_MCR2 : {}
			case CDisasmArm::MX_M_MRC : {}
			case CDisasmArm::MX_M_MRC2 : {
				const bool b2 = ui16Mn == CDisasmArm::MX_M_CDP2 || ui16Mn == CDisasmArm::MX_M_MCR2 || ui16Mn == CDisasmArm::MX_M_MRC2;
				const bool bCdp = ui16Mn == CDisasmArm::MX_M_CDP || ui16Mn == CDisasmArm::MX_M_CDP2;
				if ( b2 && _ui32Cond != 14 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( !fCount( 5, 6 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Cp = 0;
				if ( _vArgs[0].ui8Kind != MX_AK_WORD || !Number( _vArgs[0].wsWord, 1, 15, ui32Cp ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				int64_t i64Opc1 = 0, i64Opc2 = 0;
				if ( !fImm( 1, i64Opc1 ) || i64Opc1 < 0 || i64Opc1 > (bCdp ? 15 : 7) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( sArgs == 6 && (!fImm( 5, i64Opc2 ) || i64Opc2 < 0 || i64Opc2 > 7) ) { return fFail( MX_DAE_BAD_OPERAND, 5 ); }
				uint32_t ui32Rd = 0;
				if ( bCdp ) {
					if ( _vArgs[2].ui8Kind != MX_AK_REG || !IsCr( _vArgs[2].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
					ui32Rd = _vArgs[2].ui32Reg - CDisasmArm::MX_R_CR0;
				}
				else if ( _vArgs[2].ui8Kind == MX_AK_REG && _vArgs[2].ui32Reg == CDisasmArm::MX_R_APSR_NZCV && (ui16Mn == CDisasmArm::MX_M_MRC || ui16Mn == CDisasmArm::MX_M_MRC2) ) { ui32Rd = 15; }
				else if ( !fCore( 2, ui32Rd ) ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
				if ( _vArgs[3].ui8Kind != MX_AK_REG || !IsCr( _vArgs[3].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 3 ); }
				if ( _vArgs[4].ui8Kind != MX_AK_REG || !IsCr( _vArgs[4].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 4 ); }
				const uint32_t ui32CRn = _vArgs[3].ui32Reg - CDisasmArm::MX_R_CR0, ui32CRm = _vArgs[4].ui32Reg - CDisasmArm::MX_R_CR0;
				const uint32_t ui32Top = b2 ? 0xF0000000 : ui32C;
				if ( bCdp ) { return fEmit( ui32Top | 0x0E000000 | (uint32_t( i64Opc1 ) << 20) | (ui32CRn << 16) | (ui32Rd << 12) | (ui32Cp << 8) | (uint32_t( i64Opc2 ) << 5) | ui32CRm ); }
				const bool bL = ui16Mn == CDisasmArm::MX_M_MRC || ui16Mn == CDisasmArm::MX_M_MRC2;
				return fEmit( ui32Top | 0x0E000010 | (bL ? (1U << 20) : 0) | (uint32_t( i64Opc1 ) << 21) | (ui32CRn << 16) | (ui32Rd << 12) | (ui32Cp << 8) | (uint32_t( i64Opc2 ) << 5) | ui32CRm );
			}
			case CDisasmArm::MX_M_MCRR : {}
			case CDisasmArm::MX_M_MCRR2 : {}
			case CDisasmArm::MX_M_MRRC : {}
			case CDisasmArm::MX_M_MRRC2 : {
				const bool b2 = ui16Mn == CDisasmArm::MX_M_MCRR2 || ui16Mn == CDisasmArm::MX_M_MRRC2;
				if ( b2 && _ui32Cond != 14 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( !fCount( 5, 5 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Cp = 0;
				if ( _vArgs[0].ui8Kind != MX_AK_WORD || !Number( _vArgs[0].wsWord, 1, 15, ui32Cp ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				int64_t i64Opc = 0;
				if ( !fImm( 1, i64Opc ) || i64Opc < 0 || i64Opc > 15 ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( !fCoreRegs( { 2, 3 }, ui32R ) ) { return false; }
				if ( _vArgs[4].ui8Kind != MX_AK_REG || !IsCr( _vArgs[4].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 4 ); }
				const bool bL = ui16Mn == CDisasmArm::MX_M_MRRC || ui16Mn == CDisasmArm::MX_M_MRRC2;
				return fEmit( (b2 ? 0xF0000000 : ui32C) | 0x0C400000 | (bL ? (1U << 20) : 0) | (ui32R[1] << 16) | (ui32R[0] << 12) | (ui32Cp << 8) | (uint32_t( i64Opc ) << 4) | (_vArgs[4].ui32Reg - CDisasmArm::MX_R_CR0) );
			}
			case CDisasmArm::MX_M_LDC : {}
			case CDisasmArm::MX_M_LDC2 : {}
			case CDisasmArm::MX_M_STC : {}
			case CDisasmArm::MX_M_STC2 : {}
			case CDisasmArm::MX_M_LDCL : {}
			case CDisasmArm::MX_M_LDC2L : {}
			case CDisasmArm::MX_M_STCL : {}
			case CDisasmArm::MX_M_STC2L : {
				const bool b2 = ui16Mn == CDisasmArm::MX_M_LDC2 || ui16Mn == CDisasmArm::MX_M_STC2 || ui16Mn == CDisasmArm::MX_M_LDC2L || ui16Mn == CDisasmArm::MX_M_STC2L;
				const bool bL = ui16Mn == CDisasmArm::MX_M_LDC || ui16Mn == CDisasmArm::MX_M_LDC2 || ui16Mn == CDisasmArm::MX_M_LDCL || ui16Mn == CDisasmArm::MX_M_LDC2L;
				const bool bN = ui16Mn >= CDisasmArm::MX_M_LDCL && ui16Mn <= CDisasmArm::MX_M_STC2L;
				if ( b2 && _ui32Cond != 14 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( !fCount( 3, 3 ) ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				uint32_t ui32Cp = 0;
				if ( _vArgs[0].ui8Kind != MX_AK_WORD || !Number( _vArgs[0].wsWord, 1, 15, ui32Cp ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( _vArgs[1].ui8Kind != MX_AK_REG || !IsCr( _vArgs[1].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				const MX_ARG & aMem = _vArgs[2];
				if ( aMem.ui8Kind != MX_AK_MEM || aMem.ui32Index != MX_DV_NO_REGISTER ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
				uint32_t ui32Bits = 0;
				if ( !aMem.wsWord.empty() ) {
					if ( aMem.i64Value < 0 || aMem.i64Value > 255 ) { return fFail( MX_DAE_RANGE, 2 ); }
					ui32Bits = (1U << 23) | uint32_t( aMem.i64Value );
				}
				else {
					if ( (aMem.i64Value & 3) || aMem.i64Value > 1020 ) { return fFail( MX_DAE_RANGE, 2 ); }
					const bool bP = !aMem.bPost;
					if ( aMem.bPost && !aMem.i64Value && !aMem.bSubtract && false ) {}
					ui32Bits = (bP ? (1U << 24) : 0) | (aMem.bSubtract ? 0 : (1U << 23)) | ((aMem.bWriteback || aMem.bPost) ? (1U << 21) : 0) | uint32_t( aMem.i64Value / 4 );
				}
				return fEmit( (b2 ? 0xF0000000 : ui32C) | 0x0C000000 | ui32Bits | (bN ? (1U << 22) : 0) | (bL ? (1U << 20) : 0) | (aMem.ui32Reg << 16) |
					((_vArgs[1].ui32Reg - CDisasmArm::MX_R_CR0) << 12) | (ui32Cp << 8) );
			}
			case CDisasmArm::MX_M_PLD : {
				if ( _ui32Cond != 14 || !fCount( 1, 1 ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const MX_ARG & aMem = _vArgs[0];
				if ( aMem.ui8Kind != MX_AK_MEM || aMem.bPost || aMem.bWriteback || !aMem.wsWord.empty() ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Bits = 0;
				if ( !fMem2( 0, ui32Bits, false ) ) { return false; }
				return fEmit( 0xF450F000 | ui32Bits );
			}
			case CDisasmArm::MX_M_CPSIE : {}
			case CDisasmArm::MX_M_CPSID : {}
			case CDisasmArm::MX_M_CPS : {
				if ( _ui32Cond != 14 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				const MX_NAME_TABLE & ntNames = Names();
				uint32_t ui32Flags = 0, ui32Mode = 0;
				bool bMode = false;
				size_t sNext = 0;
				if ( ui16Mn != CDisasmArm::MX_M_CPS ) {
					if ( !sArgs || _vArgs[0].ui8Kind != MX_AK_WORD ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					for ( wchar_t wcF : _vArgs[0].wsWord ) {
						const size_t sIdx = ntNames.wsIflags.find( wcF );
						if ( sIdx == std::wstring::npos || sIdx > 2 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
						ui32Flags |= 4U >> sIdx;
					}
					sNext = 1;
				}
				if ( sArgs > sNext ) {
					int64_t i64M = 0;
					if ( sArgs != sNext + 1 || !fImm( sNext, i64M ) || i64M < 0 || i64M > 31 ) { return fFail( MX_DAE_BAD_OPERAND, sNext ); }
					ui32Mode = uint32_t( i64M );
					bMode = true;
				}
				if ( ui16Mn == CDisasmArm::MX_M_CPS && !bMode ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				const uint32_t ui32Imod = ui16Mn == CDisasmArm::MX_M_CPSIE ? 2 : (ui16Mn == CDisasmArm::MX_M_CPSID ? 3 : 0);
				return fEmit( 0xF1000000 | (ui32Imod << 18) | (bMode ? (1U << 17) : 0) | (ui32Flags << 6) | ui32Mode );
			}
			case CDisasmArm::MX_M_SETEND : {
				const MX_NAME_TABLE & ntNames = Names();
				if ( _ui32Cond != 14 || !fCount( 1, 1 ) || _vArgs[0].ui8Kind != MX_AK_WORD || ntNames.vEndian.size() < 2 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( _vArgs[0].wsWord == ntNames.vEndian[0] ) { return fEmit( 0xF1010000 ); }
				if ( _vArgs[0].wsWord == ntNames.vEndian[1] ) { return fEmit( 0xF1010200 ); }
				return fFail( MX_DAE_BAD_OPERAND, 0 );
			}
			case CDisasmArm::MX_M_RFEIA : {}
			case CDisasmArm::MX_M_RFEIB : {}
			case CDisasmArm::MX_M_RFEDA : {}
			case CDisasmArm::MX_M_RFEDB : {
				static const uint32_t ui32Pu[4] = { 1, 3, 0, 2 };
				if ( _ui32Cond != 14 || !fCount( 1, 1 ) || _vArgs[0].ui8Kind != MX_AK_REG || !IsCore( _vArgs[0].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( 0xF8100A00 | (ui32Pu[ui16Mn - CDisasmArm::MX_M_RFEIA] << 23) | (_vArgs[0].bWriteback ? (1U << 21) : 0) | (_vArgs[0].ui32Reg << 16) );
			}
			case CDisasmArm::MX_M_SRSIA : {}
			case CDisasmArm::MX_M_SRSIB : {}
			case CDisasmArm::MX_M_SRSDA : {}
			case CDisasmArm::MX_M_SRSDB : {
				static const uint32_t ui32Pu[4] = { 1, 3, 0, 2 };
				if ( _ui32Cond != 14 || !fCount( 2, 2 ) || _vArgs[0].ui8Kind != MX_AK_REG || _vArgs[0].ui32Reg != CDisasmArm::MX_R_SP ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				int64_t i64M = 0;
				if ( !fImm( 1, i64M ) || i64M < 0 || i64M > 31 ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				return fEmit( 0xF84D0500 | (ui32Pu[ui16Mn - CDisasmArm::MX_M_SRSIA] << 23) | (_vArgs[0].bWriteback ? (1U << 21) : 0) | uint32_t( i64M ) );
			}
			case CDisasmArm::MX_M_CLREX : {
				if ( _ui32Cond != 14 || sArgs ) { return fFail( MX_DAE_OPERAND_COUNT, 0 ); }
				return fEmit( 0xF57FF01F );
			}
			case CDisasmArm::MX_M_PKHBT : {}
			case CDisasmArm::MX_M_PKHTB : {
				const bool bTb = ui16Mn == CDisasmArm::MX_M_PKHTB;
				if ( !fCount( 3, 4 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Imm = 0;
				if ( sArgs == 4 ) {
					const MX_ARG & aSh = _vArgs[3];
					if ( aSh.ui8Kind != MX_AK_SHIFT || aSh.ui8Shift != (bTb ? 2 : 0) || aSh.ui32Index != MX_DV_NO_REGISTER ) { return fFail( MX_DAE_BAD_OPERAND, 3 ); }
					if ( aSh.i64Value < (bTb ? 1 : 0) || aSh.i64Value > (bTb ? 32 : 31) ) { return fFail( MX_DAE_RANGE, 3 ); }
					ui32Imm = uint32_t( aSh.i64Value & 31 );
				}
				else if ( bTb ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				return fEmit( ui32C | (bTb ? 0x06800050 : 0x06800010) | (ui32R[1] << 16) | (ui32R[0] << 12) | (ui32Imm << 7) | ui32R[2] );
			}
			case CDisasmArm::MX_M_SSAT : {}
			case CDisasmArm::MX_M_USAT : {
				const bool bU = ui16Mn == CDisasmArm::MX_M_USAT;
				int64_t i64Sat = 0;
				if ( !fCount( 3, 4 ) || !fCore( 0, ui32R[0] ) || !fImm( 1, i64Sat ) || !fCore( 2, ui32R[2] ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( i64Sat < (bU ? 0 : 1) || i64Sat > (bU ? 31 : 32) ) { return fFail( MX_DAE_RANGE, 1 ); }
				uint32_t ui32Sh = 0;
				if ( sArgs == 4 ) {
					const MX_ARG & aSh = _vArgs[3];
					if ( aSh.ui8Kind != MX_AK_SHIFT || (aSh.ui8Shift != 0 && aSh.ui8Shift != 2) || aSh.ui32Index != MX_DV_NO_REGISTER ) { return fFail( MX_DAE_BAD_OPERAND, 3 ); }
					if ( aSh.ui8Shift == 0 ) {
						if ( aSh.i64Value < 0 || aSh.i64Value > 31 ) { return fFail( MX_DAE_RANGE, 3 ); }
						ui32Sh = uint32_t( aSh.i64Value ) << 7;
					}
					else {
						if ( aSh.i64Value < 1 || aSh.i64Value > 32 ) { return fFail( MX_DAE_RANGE, 3 ); }
						ui32Sh = (uint32_t( aSh.i64Value & 31 ) << 7) | (1U << 6);
					}
				}
				const uint32_t ui32SatBits = bU ? uint32_t( i64Sat ) : uint32_t( i64Sat - 1 );
				return fEmit( ui32C | (bU ? 0x06E00010 : 0x06A00010) | (ui32SatBits << 16) | (ui32R[0] << 12) | ui32Sh | ui32R[2] );
			}
			case CDisasmArm::MX_M_SSAT16 : {}
			case CDisasmArm::MX_M_USAT16 : {
				const bool bU = ui16Mn == CDisasmArm::MX_M_USAT16;
				int64_t i64Sat = 0;
				if ( !fCount( 3, 3 ) || !fCore( 0, ui32R[0] ) || !fImm( 1, i64Sat ) || !fCore( 2, ui32R[2] ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( i64Sat < (bU ? 0 : 1) || i64Sat > (bU ? 15 : 16) ) { return fFail( MX_DAE_RANGE, 1 ); }
				const uint32_t ui32SatBits = bU ? uint32_t( i64Sat ) : uint32_t( i64Sat - 1 );
				return fEmit( ui32C | (bU ? 0x06E00F30 : 0x06A00F30) | (ui32SatBits << 16) | (ui32R[0] << 12) | ui32R[2] );
			}
			case CDisasmArm::MX_M_REV : {}
			case CDisasmArm::MX_M_REV16 : {}
			case CDisasmArm::MX_M_REVSH : {
				static const uint32_t ui32Base[3] = { 0x06BF0F30, 0x06BF0FB0, 0x06FF0FB0 };
				if ( !fCount( 2, 2 ) || !fCoreRegs( { 0, 1 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | ui32Base[ui16Mn - CDisasmArm::MX_M_REV] | (ui32R[0] << 12) | ui32R[1] );
			}
			case CDisasmArm::MX_M_SEL : {
				if ( !fCount( 3, 3 ) || !fCoreRegs( { 0, 1, 2 }, ui32R ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32C | 0x06800FB0 | (ui32R[1] << 16) | (ui32R[0] << 12) | ui32R[2] );
			}
			default : {}
		}
		return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX );
	}

	/**
	 * Encodes a VFP instruction.
	 *
	 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
	 * \param _ui32Cond The condition.
	 * \param _vTypes The data types written.
	 * \param _vArgs The operands.
	 * \param _ui64Address The address.
	 * \param _ui32Word Receives the word.
	 * \param _daeError Receives the error.
	 * \return Returns true if the instruction was encoded.
	 **/
	bool CAssemblerArm::EncodeVfp( uint16_t _ui16Mnemonic, uint32_t _ui32Cond, const std::vector<std::wstring> &_vTypes, const std::vector<MX_ARG> &_vArgs,
		uint64_t _ui64Address, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const {
		const size_t sArgs = _vArgs.size();
		const uint32_t ui32C = _ui32Cond << 28;
		const MX_NAME_TABLE & ntNames = Names();
		auto fFail = [&]( uint32_t _ui32Code, size_t _sArg ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sArg < sArgs ) {
				_daeError.ui32Column = uint32_t( _vArgs[_sArg].sStart );
				_daeError.ui32Length = uint32_t( std::max<size_t>( _vArgs[_sArg].sEnd - _vArgs[_sArg].sStart, 1 ) );
			}
			return false;
		};
		auto fType = [&]( size_t _sIdx ) -> int32_t {
			if ( _sIdx >= _vTypes.size() ) { return -1; }
			for ( size_t I = 0; I < ntNames.vTypes.size(); ++I ) {
				if ( _vTypes[_sIdx] == ntNames.vTypes[I] ) { return int32_t( I ); }
			}
			return -2;
		};
		auto fRegOf = [&]( size_t _sArg, uint32_t &_ui32Reg ) {
			if ( _sArg >= sArgs || _vArgs[_sArg].ui8Kind != MX_AK_REG || _vArgs[_sArg].bWriteback ) { return false; }
			_ui32Reg = _vArgs[_sArg].ui32Reg;
			return true;
		};
		auto fVd = []( uint32_t _ui32R ) {
			if ( IsS( _ui32R ) ) {
				const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_S0;
				return ((ui32N >> 1) << 12) | ((ui32N & 1) << 22);
			}
			const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_D0;
			return ((ui32N & 15) << 12) | ((ui32N >> 4) << 22);
		};
		auto fVn = []( uint32_t _ui32R ) {
			if ( IsS( _ui32R ) ) {
				const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_S0;
				return ((ui32N >> 1) << 16) | ((ui32N & 1) << 7);
			}
			const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_D0;
			return ((ui32N & 15) << 16) | ((ui32N >> 4) << 7);
		};
		auto fVm = []( uint32_t _ui32R ) {
			if ( IsS( _ui32R ) ) {
				const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_S0;
				return (ui32N >> 1) | ((ui32N & 1) << 5);
			}
			const uint32_t ui32N = _ui32R - CDisasmArm::MX_R_D0;
			return (ui32N & 15) | ((ui32N >> 4) << 5);
		};
		const int32_t i32T0 = fType( 0 ), i32T1 = fType( 1 );
		if ( i32T0 == -2 || i32T1 == -2 || _vTypes.size() > 2 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
		const uint16_t ui16Mn = _ui16Mnemonic;
		if ( ui16Mn >= CDisasmArm::MX_M_VMLA && ui16Mn <= CDisasmArm::MX_M_VDIV ) {
			static const uint32_t ui32Opc[9] = { 0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8 };
			if ( (i32T0 != 0 && i32T0 != 1) || i32T1 != -1 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
			const bool bD = i32T0 == 1;
			uint32_t ui32A = 0, ui32B = 0, ui32Cr = 0;
			if ( sArgs == 2 ) {
				if ( !fRegOf( 0, ui32A ) || !fRegOf( 1, ui32Cr ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				ui32B = ui32A;
			}
			else if ( sArgs != 3 || !fRegOf( 0, ui32A ) || !fRegOf( 1, ui32B ) || !fRegOf( 2, ui32Cr ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
			if ( bD ? !(IsD( ui32A ) && IsD( ui32B ) && IsD( ui32Cr )) : !(IsS( ui32A ) && IsS( ui32B ) && IsS( ui32Cr )) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
			const uint32_t ui32O = ui32Opc[ui16Mn - CDisasmArm::MX_M_VMLA];
			_ui32Word = ui32C | 0x0E000A00 | (bD ? 0x100U : 0U) | ((ui32O & 8) << 20) | ((ui32O & 4) << 19) | ((ui32O & 2) << 19) | ((ui32O & 1) << 6) | fVd( ui32A ) | fVn( ui32B ) | fVm( ui32Cr );
			return true;
		}
		auto fExt = [&]( uint32_t _ui32Ext, bool _bDouble, uint32_t _ui32Dst, uint32_t _ui32Src ) {
			_ui32Word = ui32C | 0x0EB00A40 | (_bDouble ? 0x100U : 0U) | ((_ui32Ext >> 1) << 16) | ((_ui32Ext & 1) << 7) | fVd( _ui32Dst ) | fVm( _ui32Src );
			return true;
		};
		switch ( ui16Mn ) {
			case CDisasmArm::MX_M_VABS : {}
			case CDisasmArm::MX_M_VNEG : {}
			case CDisasmArm::MX_M_VSQRT : {
				if ( (i32T0 != 0 && i32T0 != 1) || i32T1 != -1 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				const bool bD = i32T0 == 1;
				uint32_t ui32A = 0, ui32B = 0;
				if ( sArgs != 2 || !fRegOf( 0, ui32A ) || !fRegOf( 1, ui32B ) || (bD ? !(IsD( ui32A ) && IsD( ui32B )) : !(IsS( ui32A ) && IsS( ui32B ))) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fExt( ui16Mn == CDisasmArm::MX_M_VABS ? 1 : (ui16Mn == CDisasmArm::MX_M_VNEG ? 2 : 3), bD, ui32A, ui32B );
			}
			case CDisasmArm::MX_M_VCMP : {}
			case CDisasmArm::MX_M_VCMPE : {
				if ( (i32T0 != 0 && i32T0 != 1) || i32T1 != -1 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				const bool bD = i32T0 == 1;
				const bool bE = ui16Mn == CDisasmArm::MX_M_VCMPE;
				uint32_t ui32A = 0, ui32B = 0;
				if ( sArgs != 2 || !fRegOf( 0, ui32A ) || (bD ? !IsD( ui32A ) : !IsS( ui32A )) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( _vArgs[1].ui8Kind == MX_AK_IMM && (_vArgs[1].bFloat || _vArgs[1].i64Value == 0) ) {
					_ui32Word = ui32C | 0x0EB50A40 | (bD ? 0x100U : 0U) | (bE ? 0x80U : 0U) | fVd( ui32A );
					return true;
				}
				if ( !fRegOf( 1, ui32B ) || (bD ? !IsD( ui32B ) : !IsS( ui32B )) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				return fExt( bE ? 9 : 8, bD, ui32A, ui32B );
			}
			case CDisasmArm::MX_M_VCVT : {}
			case CDisasmArm::MX_M_VCVTR : {
				if ( i32T0 < 0 || i32T1 < 0 || i32T0 > 3 || i32T1 > 3 ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				uint32_t ui32A = 0, ui32B = 0;
				if ( sArgs != 2 || !fRegOf( 0, ui32A ) || !fRegOf( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const bool bR = ui16Mn == CDisasmArm::MX_M_VCVTR;
				if ( !bR && i32T0 == 1 && i32T1 == 0 ) {
					if ( !IsD( ui32A ) || !IsS( ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fExt( 15, false, ui32A, ui32B );
				}
				if ( !bR && i32T0 == 0 && i32T1 == 1 ) {
					if ( !IsS( ui32A ) || !IsD( ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fExt( 15, true, ui32A, ui32B );
				}
				if ( !bR && i32T0 <= 1 && i32T1 >= 2 ) {
					const bool bD = i32T0 == 1;
					if ( (bD ? !IsD( ui32A ) : !IsS( ui32A )) || !IsS( ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fExt( i32T1 == 3 ? 16 : 17, bD, ui32A, ui32B );
				}
				if ( i32T0 >= 2 && i32T1 <= 1 ) {
					const bool bD = i32T1 == 1;
					if ( !IsS( ui32A ) || (bD ? !IsD( ui32B ) : !IsS( ui32B )) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fExt( (i32T0 == 3 ? 24 : 26) + (bR ? 0 : 1), bD, ui32A, ui32B );
				}
				return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX );
			}
			case CDisasmArm::MX_M_VMOV : {
				uint32_t ui32Regs[4] = {};
				for ( size_t I = 0; I < sArgs && I < 4; ++I ) {
					if ( !fRegOf( I, ui32Regs[I] ) ) { return fFail( MX_DAE_BAD_OPERAND, I ); }
				}
				if ( sArgs == 2 ) {
					const uint32_t ui32A = ui32Regs[0], ui32B = ui32Regs[1];
					if ( (IsS( ui32A ) && IsS( ui32B )) || (IsD( ui32A ) && IsD( ui32B ) && _vArgs[0].i16Lane < 0 && _vArgs[1].i16Lane < 0) ) {
						const bool bD = IsD( ui32A );
						if ( i32T1 != -1 || (i32T0 != -1 && i32T0 != (bD ? 1 : 0)) ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
						return fExt( 0, bD, ui32A, ui32B );
					}
					if ( IsS( ui32A ) && IsCore( ui32B ) && i32T0 == -1 ) {
						_ui32Word = ui32C | 0x0E000A10 | fVn( ui32A ) | (ui32B << 12);
						return true;
					}
					if ( IsCore( ui32A ) && IsS( ui32B ) && i32T0 == -1 ) {
						_ui32Word = ui32C | 0x0E100A10 | fVn( ui32B ) | (ui32A << 12);
						return true;
					}
					if ( (i32T0 == -1 || i32T0 == 4) && i32T1 == -1 ) {
						if ( IsD( ui32A ) && _vArgs[0].i16Lane >= 0 && IsCore( ui32B ) ) {
							_ui32Word = ui32C | 0x0E000B10 | (uint32_t( _vArgs[0].i16Lane ) << 21) | fVn( ui32A ) | (ui32B << 12);
							return true;
						}
						if ( IsCore( ui32A ) && IsD( ui32B ) && _vArgs[1].i16Lane >= 0 ) {
							_ui32Word = ui32C | 0x0E100B10 | (uint32_t( _vArgs[1].i16Lane ) << 21) | fVn( ui32B ) | (ui32A << 12);
							return true;
						}
					}
					return fFail( MX_DAE_BAD_OPERAND, 0 );
				}
				if ( !_vTypes.empty() ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( sArgs == 3 ) {
					if ( IsD( ui32Regs[0] ) && IsCore( ui32Regs[1] ) && IsCore( ui32Regs[2] ) ) {
						_ui32Word = ui32C | 0x0C400B10 | (ui32Regs[2] << 16) | (ui32Regs[1] << 12) | fVm( ui32Regs[0] );
						return true;
					}
					if ( IsCore( ui32Regs[0] ) && IsCore( ui32Regs[1] ) && IsD( ui32Regs[2] ) ) {
						_ui32Word = ui32C | 0x0C500B10 | (ui32Regs[1] << 16) | (ui32Regs[0] << 12) | fVm( ui32Regs[2] );
						return true;
					}
					return fFail( MX_DAE_BAD_OPERAND, 0 );
				}
				if ( sArgs == 4 ) {
					if ( IsS( ui32Regs[0] ) && ui32Regs[1] == ui32Regs[0] + 1 && IsS( ui32Regs[1] ) && IsCore( ui32Regs[2] ) && IsCore( ui32Regs[3] ) ) {
						_ui32Word = ui32C | 0x0C400A10 | (ui32Regs[3] << 16) | (ui32Regs[2] << 12) | fVm( ui32Regs[0] );
						return true;
					}
					if ( IsCore( ui32Regs[0] ) && IsCore( ui32Regs[1] ) && IsS( ui32Regs[2] ) && ui32Regs[3] == ui32Regs[2] + 1 && IsS( ui32Regs[3] ) ) {
						_ui32Word = ui32C | 0x0C500A10 | (ui32Regs[1] << 16) | (ui32Regs[0] << 12) | fVm( ui32Regs[2] );
						return true;
					}
				}
				return fFail( MX_DAE_BAD_OPERAND, 0 );
			}
			case CDisasmArm::MX_M_VMRS : {}
			case CDisasmArm::MX_M_VMSR : {
				const bool bR = ui16Mn == CDisasmArm::MX_M_VMRS;
				uint32_t ui32A = 0, ui32B = 0;
				if ( !_vTypes.empty() || sArgs != 2 || !fRegOf( 0, ui32A ) || !fRegOf( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const uint32_t ui32Sys = bR ? ui32B : ui32A;
				uint32_t ui32Rt = bR ? ui32A : ui32B;
				if ( ui32Sys < CDisasmArm::MX_R_FPSID || ui32Sys >= CDisasmArm::MX_R_FPSID + 16 ) { return fFail( MX_DAE_BAD_OPERAND, bR ? 1 : 0 ); }
				if ( bR && ui32Rt == CDisasmArm::MX_R_APSR_NZCV ) {
					if ( ui32Sys != CDisasmArm::MX_R_FPSCR ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					ui32Rt = 15;
				}
				else if ( !IsCore( ui32Rt ) ) { return fFail( MX_DAE_BAD_OPERAND, bR ? 0 : 1 ); }
				_ui32Word = ui32C | (bR ? 0x0EF00A10 : 0x0EE00A10) | ((ui32Sys - CDisasmArm::MX_R_FPSID) << 16) | (ui32Rt << 12);
				return true;
			}
			case CDisasmArm::MX_M_VLDR : {}
			case CDisasmArm::MX_M_VSTR : {
				const bool bL = ui16Mn == CDisasmArm::MX_M_VLDR;
				uint32_t ui32A = 0;
				if ( sArgs != 2 || !fRegOf( 0, ui32A ) || (!IsS( ui32A ) && !IsD( ui32A )) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const bool bD = IsD( ui32A );
				if ( i32T1 != -1 || (i32T0 != -1 && i32T0 != (bD ? 1 : 0) && i32T0 != 4) ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				const MX_ARG & aMem = _vArgs[1];
				uint32_t ui32Rn = 0;
				int64_t i64Off = 0;
				bool bSub = false;
				if ( aMem.ui8Kind == MX_AK_VALUE ) {
					ui32Rn = 15;
					i64Off = int64_t( int32_t( uint32_t( aMem.i64Value ) - uint32_t( (_ui64Address + 8) & ~uint64_t( 3 ) ) ) );
					if ( i64Off < 0 ) {
						bSub = true;
						i64Off = -i64Off;
					}
				}
				else if ( aMem.ui8Kind == MX_AK_MEM && !aMem.bPost && !aMem.bWriteback && aMem.ui32Index == MX_DV_NO_REGISTER && aMem.wsWord.empty() ) {
					ui32Rn = aMem.ui32Reg;
					i64Off = aMem.i64Value;
					bSub = aMem.bSubtract;
				}
				else { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( (i64Off & 3) || i64Off > 1020 ) { return fFail( MX_DAE_RANGE, 1 ); }
				_ui32Word = ui32C | 0x0D000A00 | (bD ? 0x100U : 0U) | (bSub ? 0 : (1U << 23)) | (bL ? (1U << 20) : 0) | (ui32Rn << 16) | fVd( ui32A ) | uint32_t( i64Off / 4 );
				return true;
			}
			case CDisasmArm::MX_M_VLDMIA : {}
			case CDisasmArm::MX_M_VLDMDB : {}
			case CDisasmArm::MX_M_VSTMIA : {}
			case CDisasmArm::MX_M_VSTMDB : {}
			case CDisasmArm::MX_M_FLDMIAX : {}
			case CDisasmArm::MX_M_FLDMDBX : {}
			case CDisasmArm::MX_M_FSTMIAX : {}
			case CDisasmArm::MX_M_FSTMDBX : {}
			case CDisasmArm::MX_M_VPUSH : {}
			case CDisasmArm::MX_M_VPOP : {
				const bool bStack = ui16Mn == CDisasmArm::MX_M_VPUSH || ui16Mn == CDisasmArm::MX_M_VPOP;
				const bool bL = ui16Mn == CDisasmArm::MX_M_VLDMIA || ui16Mn == CDisasmArm::MX_M_VLDMDB || ui16Mn == CDisasmArm::MX_M_FLDMIAX || ui16Mn == CDisasmArm::MX_M_FLDMDBX || ui16Mn == CDisasmArm::MX_M_VPOP;
				const bool bDb = ui16Mn == CDisasmArm::MX_M_VLDMDB || ui16Mn == CDisasmArm::MX_M_VSTMDB || ui16Mn == CDisasmArm::MX_M_FLDMDBX || ui16Mn == CDisasmArm::MX_M_FSTMDBX || ui16Mn == CDisasmArm::MX_M_VPUSH;
				const bool bX = ui16Mn >= CDisasmArm::MX_M_FLDMIAX && ui16Mn <= CDisasmArm::MX_M_FSTMDBX;
				uint32_t ui32Rn = CDisasmArm::MX_R_SP;
				bool bW = true;
				size_t sList = 0;
				if ( !bStack ) {
					if ( sArgs != 2 || _vArgs[0].ui8Kind != MX_AK_REG || !IsCore( _vArgs[0].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					ui32Rn = _vArgs[0].ui32Reg;
					bW = _vArgs[0].bWriteback;
					sList = 1;
					if ( bDb && !bW ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				}
				else if ( sArgs != 1 ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				const MX_ARG & aList = _vArgs[sList];
				if ( aList.ui8Kind != MX_AK_LIST || aList.bUser || (aList.ui32Reg != CDisasmArm::MX_R_S0 && aList.ui32Reg != CDisasmArm::MX_R_D0) ) { return fFail( MX_DAE_BAD_OPERAND, sList ); }
				const bool bD = aList.ui32Reg == CDisasmArm::MX_R_D0;
				if ( bX && !bD ) { return fFail( MX_DAE_BAD_OPERAND, sList ); }
				if ( i32T1 != -1 || (i32T0 != -1 && i32T0 != (bD ? 1 : 0)) ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				uint32_t ui32First = 0;
				while ( !(aList.ui64List & (1ULL << ui32First)) ) { ++ui32First; }
				uint32_t ui32Count = 0;
				while ( ui32First + ui32Count < 32 && (aList.ui64List & (1ULL << (ui32First + ui32Count))) ) { ++ui32Count; }
				if ( (aList.ui64List >> (ui32First + ui32Count)) != 0 && ui32First + ui32Count < 64 ) { return fFail( MX_DAE_BAD_OPERAND, sList ); }
				const uint32_t ui32Off = bD ? (ui32Count * 2 + (bX ? 1 : 0)) : ui32Count;
				if ( ui32Off > 255 ) { return fFail( MX_DAE_RANGE, sList ); }
				const uint32_t ui32FirstReg = (bD ? uint32_t( CDisasmArm::MX_R_D0 ) : uint32_t( CDisasmArm::MX_R_S0 )) + ui32First;
				_ui32Word = ui32C | (bDb ? 0x0D000A00 : 0x0C800A00) | (bD ? 0x100U : 0U) | (bW ? (1U << 21) : 0) | (bL ? (1U << 20) : 0) | (ui32Rn << 16) | fVd( ui32FirstReg ) | ui32Off;
				return true;
			}
			default : {}
		}
		return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX );
	}

	/**
	 * Encodes a Thumb instruction.
	 *
	 * \param _ui16Mnemonic The CDisasmArm::MX_MNEMONICS.
	 * \param _bS True if the S suffix was written.
	 * \param _ui32Cond The condition (14 for always; only B takes one).
	 * \param _vArgs The operands.
	 * \param _ui64Address The address.
	 * \param _vOut Receives the candidate encodings.
	 * \param _daeError Receives the error.
	 * \return Returns true if at least one encoding was made.
	 **/
	bool CAssemblerArm::EncodeThumb( uint16_t _ui16Mnemonic, bool _bS, uint32_t _ui32Cond, const std::vector<MX_ARG> &_vArgs,
		uint64_t _ui64Address, std::vector<MX_CANDIDATE> &_vOut, MX_DIS_ASM_ERROR &_daeError ) const {
		_vOut.clear();
		const size_t sArgs = _vArgs.size();
		auto fFail = [&]( uint32_t _ui32Code, size_t _sArg ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sArg < sArgs ) {
				_daeError.ui32Column = uint32_t( _vArgs[_sArg].sStart );
				_daeError.ui32Length = uint32_t( std::max<size_t>( _vArgs[_sArg].sEnd - _vArgs[_sArg].sStart, 1 ) );
			}
			return false;
		};
		auto fEmit = [&]( uint32_t _ui32Half ) {
			MX_CANDIDATE cCand;
			cCand.ui8Bytes[0] = uint8_t( _ui32Half );
			cCand.ui8Bytes[1] = uint8_t( _ui32Half >> 8 );
			cCand.ui8Size = 2;
			_vOut.push_back( cCand );
			return true;
		};
		auto fEmit2 = [&]( uint32_t _ui32H1, uint32_t _ui32H2 ) {
			MX_CANDIDATE cCand;
			cCand.ui8Bytes[0] = uint8_t( _ui32H1 );
			cCand.ui8Bytes[1] = uint8_t( _ui32H1 >> 8 );
			cCand.ui8Bytes[2] = uint8_t( _ui32H2 );
			cCand.ui8Bytes[3] = uint8_t( _ui32H2 >> 8 );
			cCand.ui8Size = 4;
			_vOut.push_back( cCand );
			return true;
		};
		auto fCore = [&]( size_t _sArg, uint32_t &_ui32Reg ) {
			if ( _sArg >= sArgs || _vArgs[_sArg].ui8Kind != MX_AK_REG || !IsCore( _vArgs[_sArg].ui32Reg ) || _vArgs[_sArg].bWriteback ) { return false; }
			_ui32Reg = _vArgs[_sArg].ui32Reg;
			return true;
		};
		auto fLow = [&]( size_t _sArg, uint32_t &_ui32Reg ) { return fCore( _sArg, _ui32Reg ) && IsLow( _ui32Reg ); };
		auto fImm = [&]( size_t _sArg, int64_t &_i64V ) {
			if ( _sArg >= sArgs || (_vArgs[_sArg].ui8Kind != MX_AK_IMM && _vArgs[_sArg].ui8Kind != MX_AK_VALUE) || _vArgs[_sArg].bFloat ) { return false; }
			_i64V = _vArgs[_sArg].i64Value;
			return true;
		};
		auto fIsImm = [&]( size_t _sArg ) { return _sArg < sArgs && _vArgs[_sArg].ui8Kind == MX_AK_IMM; };
		const uint16_t ui16Mn = _ui16Mnemonic;
		const uint32_t ui32Pc = uint32_t( _ui64Address + 4 );
		if ( _ui32Cond != 14 && ui16Mn != CDisasmArm::MX_M_B ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
		uint32_t ui32A = 0, ui32B = 0, ui32Cr = 0;
		int64_t i64V = 0;
		switch ( ui16Mn ) {
			case CDisasmArm::MX_M_LSL : {}
			case CDisasmArm::MX_M_LSR : {}
			case CDisasmArm::MX_M_ASR : {}
			case CDisasmArm::MX_M_ROR : {
				if ( !_bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				static const uint32_t ui32Alu[4] = { 2, 3, 4, 7 };
				const uint32_t ui32T = ui16Mn - CDisasmArm::MX_M_LSL;
				if ( sArgs == 3 && fIsImm( 2 ) && ui16Mn != CDisasmArm::MX_M_ROR ) {
					if ( !fLow( 0, ui32A ) || !fLow( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					fImm( 2, i64V );
					if ( ui32T == 0 ? (i64V < 0 || i64V > 31) : (i64V < 1 || i64V > 32) ) { return fFail( MX_DAE_RANGE, 2 ); }
					if ( ui32T == 0 && i64V == 0 ) { return fFail( MX_DAE_RANGE, 2 ); }
					return fEmit( (ui32T << 11) | (uint32_t( i64V & 31 ) << 6) | (ui32B << 3) | ui32A );
				}
				if ( sArgs == 2 && fIsImm( 1 ) && ui16Mn != CDisasmArm::MX_M_ROR ) {
					if ( !fLow( 0, ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					fImm( 1, i64V );
					if ( ui32T == 0 ? (i64V < 1 || i64V > 31) : (i64V < 1 || i64V > 32) ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( (ui32T << 11) | (uint32_t( i64V & 31 ) << 6) | (ui32A << 3) | ui32A );
				}
				if ( sArgs == 3 ) {
					if ( !fLow( 0, ui32A ) || !fLow( 1, ui32B ) || ui32A != ui32B || !fLow( 2, ui32Cr ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fEmit( 0x4000 | (ui32Alu[ui32T] << 6) | (ui32Cr << 3) | ui32A );
				}
				if ( sArgs != 2 || !fLow( 0, ui32A ) || !fLow( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( 0x4000 | (ui32Alu[ui32T] << 6) | (ui32B << 3) | ui32A );
			}
			case CDisasmArm::MX_M_MOV : {
				if ( sArgs != 2 || !fCore( 0, ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( fIsImm( 1 ) ) {
					if ( !_bS || !IsLow( ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					fImm( 1, i64V );
					if ( i64V < 0 || i64V > 255 ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( 0x2000 | (ui32A << 8) | uint32_t( i64V ) );
				}
				if ( !fCore( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( _bS ) {
					if ( !IsLow( ui32A ) || !IsLow( ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					return fEmit( (ui32B << 3) | ui32A );
				}
				return fEmit( 0x4600 | ((ui32A & 8) << 4) | (ui32B << 3) | (ui32A & 7) );
			}
			case CDisasmArm::MX_M_NOP : {
				if ( sArgs || _bS ) { return fFail( MX_DAE_OPERAND_COUNT, 0 ); }
				if ( CDisasmArm::ModelHas( m_ui32Model, CDisasmArm::MX_I_6K ) ) { fEmit( 0xBF00 ); }
				return fEmit( 0x46C0 );
			}
			case CDisasmArm::MX_M_YIELD : {}
			case CDisasmArm::MX_M_WFE : {}
			case CDisasmArm::MX_M_WFI : {}
			case CDisasmArm::MX_M_SEV : {
				if ( sArgs || _bS ) { return fFail( MX_DAE_OPERAND_COUNT, 0 ); }
				return fEmit( 0xBF00 | (uint32_t( ui16Mn - CDisasmArm::MX_M_YIELD + 1 ) << 4) );
			}
			case CDisasmArm::MX_M_ADD : {}
			case CDisasmArm::MX_M_SUB : {
				const bool bSub = ui16Mn == CDisasmArm::MX_M_SUB;
				if ( !_bS ) {
					if ( sArgs >= 2 && _vArgs[0].ui8Kind == MX_AK_REG && _vArgs[0].ui32Reg == CDisasmArm::MX_R_SP ) {
						size_t sImm = 1;
						if ( sArgs == 3 ) {
							if ( !fCore( 1, ui32B ) || ui32B != CDisasmArm::MX_R_SP ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
							sImm = 2;
						}
						if ( fImm( sImm, i64V ) && fIsImm( sImm ) ) {
							if ( (i64V & 3) || i64V < 0 || i64V > 508 ) { return fFail( MX_DAE_RANGE, sImm ); }
							return fEmit( 0xB000 | (bSub ? 0x80U : 0U) | uint32_t( i64V / 4 ) );
						}
					}
					if ( bSub ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					if ( sArgs == 3 && fLow( 0, ui32A ) && fCore( 1, ui32B ) && (ui32B == CDisasmArm::MX_R_SP || ui32B == CDisasmArm::MX_R_PC) && fIsImm( 2 ) ) {
						fImm( 2, i64V );
						if ( (i64V & 3) || i64V < 0 || i64V > 1020 ) { return fFail( MX_DAE_RANGE, 2 ); }
						return fEmit( (ui32B == CDisasmArm::MX_R_SP ? 0xA800 : 0xA000) | (ui32A << 8) | uint32_t( i64V / 4 ) );
					}
					if ( sArgs == 2 && fCore( 0, ui32A ) && fCore( 1, ui32B ) ) { return fEmit( 0x4400 | ((ui32A & 8) << 4) | (ui32B << 3) | (ui32A & 7) ); }
					if ( sArgs == 3 && fCore( 0, ui32A ) && fCore( 1, ui32B ) && fCore( 2, ui32Cr ) && ui32A == ui32B ) { return fEmit( 0x4400 | ((ui32A & 8) << 4) | (ui32Cr << 3) | (ui32A & 7) ); }
					return fFail( MX_DAE_BAD_OPERAND, 0 );
				}
				if ( !fLow( 0, ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( sArgs == 2 ) {
					if ( !fImm( 1, i64V ) || !fIsImm( 1 ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					if ( i64V < 0 || i64V > 255 ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( (bSub ? 0x3800 : 0x3000) | (ui32A << 8) | uint32_t( i64V ) );
				}
				if ( sArgs != 3 || !fLow( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( fIsImm( 2 ) ) {
					fImm( 2, i64V );
					if ( i64V >= 0 && i64V <= 7 ) { fEmit( 0x1C00 | (bSub ? 0x200U : 0U) | (uint32_t( i64V ) << 6) | (ui32B << 3) | ui32A ); }
					if ( ui32A == ui32B && i64V >= 0 && i64V <= 255 ) { fEmit( (bSub ? 0x3800 : 0x3000) | (ui32A << 8) | uint32_t( i64V ) ); }
					if ( _vOut.empty() ) { return fFail( MX_DAE_RANGE, 2 ); }
					return true;
				}
				if ( !fLow( 2, ui32Cr ) ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
				return fEmit( 0x1800 | (bSub ? 0x200U : 0U) | (ui32Cr << 6) | (ui32B << 3) | ui32A );
			}
			case CDisasmArm::MX_M_CMP : {
				if ( _bS || sArgs != 2 || !fCore( 0, ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( fIsImm( 1 ) ) {
					fImm( 1, i64V );
					if ( !IsLow( ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					if ( i64V < 0 || i64V > 255 ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( 0x2800 | (ui32A << 8) | uint32_t( i64V ) );
				}
				if ( !fCore( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				if ( IsLow( ui32A ) && IsLow( ui32B ) ) { return fEmit( 0x4280 | (ui32B << 3) | ui32A ); }
				return fEmit( 0x4500 | ((ui32A & 8) << 4) | (ui32B << 3) | (ui32A & 7) );
			}
			case CDisasmArm::MX_M_AND : {}
			case CDisasmArm::MX_M_EOR : {}
			case CDisasmArm::MX_M_ADC : {}
			case CDisasmArm::MX_M_SBC : {}
			case CDisasmArm::MX_M_TST : {}
			case CDisasmArm::MX_M_NEG : {}
			case CDisasmArm::MX_M_CMN : {}
			case CDisasmArm::MX_M_ORR : {}
			case CDisasmArm::MX_M_MUL : {}
			case CDisasmArm::MX_M_BIC : {}
			case CDisasmArm::MX_M_MVN : {
				uint32_t ui32Op = 0;
				bool bNoS = false;
				switch ( ui16Mn ) {
					case CDisasmArm::MX_M_AND : { ui32Op = 0; break; }
					case CDisasmArm::MX_M_EOR : { ui32Op = 1; break; }
					case CDisasmArm::MX_M_ADC : { ui32Op = 5; break; }
					case CDisasmArm::MX_M_SBC : { ui32Op = 6; break; }
					case CDisasmArm::MX_M_TST : { ui32Op = 8; bNoS = true; break; }
					case CDisasmArm::MX_M_NEG : { ui32Op = 9; break; }
					case CDisasmArm::MX_M_CMN : { ui32Op = 11; bNoS = true; break; }
					case CDisasmArm::MX_M_ORR : { ui32Op = 12; break; }
					case CDisasmArm::MX_M_MUL : { ui32Op = 13; break; }
					case CDisasmArm::MX_M_BIC : { ui32Op = 14; break; }
					default : { ui32Op = 15; break; }
				}
				if ( bNoS == _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( sArgs == 3 ) {
					if ( !fLow( 0, ui32A ) || !fLow( 1, ui32B ) || !fLow( 2, ui32Cr ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					if ( ui16Mn == CDisasmArm::MX_M_MUL && ui32Cr == ui32A ) { return fEmit( 0x4000 | (ui32Op << 6) | (ui32B << 3) | ui32A ); }
					if ( ui16Mn == CDisasmArm::MX_M_NEG || ui32A != ui32B ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					return fEmit( 0x4000 | (ui32Op << 6) | (ui32Cr << 3) | ui32A );
				}
				if ( ui16Mn == CDisasmArm::MX_M_NEG && sArgs == 3 ) {}
				if ( sArgs != 2 || !fLow( 0, ui32A ) || !fLow( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( 0x4000 | (ui32Op << 6) | (ui32B << 3) | ui32A );
			}
			case CDisasmArm::MX_M_RSB : {
				if ( !_bS || sArgs != 3 || !fLow( 0, ui32A ) || !fLow( 1, ui32B ) || !fImm( 2, i64V ) || i64V != 0 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( 0x4240 | (ui32B << 3) | ui32A );
			}
			case CDisasmArm::MX_M_BX : {}
			case CDisasmArm::MX_M_BLX : {
				if ( _bS || sArgs != 1 ) { return fFail( MX_DAE_OPERAND_COUNT, SIZE_MAX ); }
				if ( fCore( 0, ui32A ) ) { return fEmit( (ui16Mn == CDisasmArm::MX_M_BX ? 0x4700 : 0x4780) | (ui32A << 3) ); }
				if ( ui16Mn == CDisasmArm::MX_M_BX || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const int64_t i64Off = int64_t( int32_t( uint32_t( i64V & ~int64_t( 3 ) ) - (ui32Pc & ~3U) ) );
				if ( (i64V & 3) || i64Off < -(int64_t( 1 ) << 22) || i64Off >= (int64_t( 1 ) << 22) ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
				const uint32_t ui32Off = uint32_t( i64Off );
				return fEmit2( 0xF000 | ((ui32Off >> 12) & 0x7FF), 0xE800 | ((ui32Off >> 1) & 0x7FE) );
			}
			case CDisasmArm::MX_M_BL : {
				if ( _bS || sArgs != 1 || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const int64_t i64Off = int64_t( int32_t( uint32_t( i64V ) - ui32Pc ) );
				if ( (i64Off & 1) || i64Off < -(int64_t( 1 ) << 22) || i64Off >= (int64_t( 1 ) << 22) ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
				const uint32_t ui32Off = uint32_t( i64Off );
				return fEmit2( 0xF000 | ((ui32Off >> 12) & 0x7FF), 0xF800 | ((ui32Off >> 1) & 0x7FF) );
			}
			case CDisasmArm::MX_M_B : {
				if ( _bS || sArgs != 1 || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const int64_t i64Off = int64_t( int32_t( uint32_t( i64V ) - ui32Pc ) );
				if ( i64Off & 1 ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
				if ( _ui32Cond != 14 ) {
					if ( i64Off < -256 || i64Off > 254 ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
					return fEmit( 0xD000 | (_ui32Cond << 8) | ((uint32_t( i64Off ) >> 1) & 0xFF) );
				}
				if ( i64Off < -2048 || i64Off > 2046 ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
				return fEmit( 0xE000 | ((uint32_t( i64Off ) >> 1) & 0x7FF) );
			}
			case CDisasmArm::MX_M_SVC : {}
			case CDisasmArm::MX_M_BKPT : {
				if ( _bS ) { return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX ); }
				if ( sArgs == 0 ) { i64V = 0; }
				else if ( sArgs != 1 || !fImm( 0, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( i64V < 0 || i64V > 255 ) { return fFail( MX_DAE_RANGE, 0 ); }
				return fEmit( (ui16Mn == CDisasmArm::MX_M_SVC ? 0xDF00 : 0xBE00) | uint32_t( i64V ) );
			}
			case CDisasmArm::MX_M_ADR : {
				if ( sArgs != 2 || !fLow( 0, ui32A ) || !fImm( 1, i64V ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const int64_t i64Off = int64_t( int32_t( uint32_t( i64V ) - (ui32Pc & ~3U) ) );
				if ( (i64Off & 3) || i64Off < 0 || i64Off > 1020 ) { return fFail( MX_DAE_TARGET_RANGE, 1 ); }
				return fEmit( 0xA000 | (ui32A << 8) | uint32_t( i64Off / 4 ) );
			}
			case CDisasmArm::MX_M_LDR : {}
			case CDisasmArm::MX_M_STR : {}
			case CDisasmArm::MX_M_LDRB : {}
			case CDisasmArm::MX_M_STRB : {}
			case CDisasmArm::MX_M_LDRH : {}
			case CDisasmArm::MX_M_STRH : {}
			case CDisasmArm::MX_M_LDRSB : {}
			case CDisasmArm::MX_M_LDRSH : {
				if ( _bS || sArgs != 2 || !fLow( 0, ui32A ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const MX_ARG & aMem = _vArgs[1];
				if ( aMem.ui8Kind == MX_AK_VALUE && ui16Mn == CDisasmArm::MX_M_LDR ) {
					const int64_t i64Off = int64_t( int32_t( uint32_t( aMem.i64Value ) - (ui32Pc & ~3U) ) );
					if ( (i64Off & 3) || i64Off < 0 || i64Off > 1020 ) { return fFail( MX_DAE_TARGET_RANGE, 1 ); }
					return fEmit( 0x4800 | (ui32A << 8) | uint32_t( i64Off / 4 ) );
				}
				if ( aMem.ui8Kind != MX_AK_MEM || aMem.bPost || aMem.bWriteback || !aMem.wsWord.empty() || aMem.ui8Shift != 0xFF || aMem.bSubtract ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				static const uint16_t ui16RegOps[8] = { CDisasmArm::MX_M_STR, CDisasmArm::MX_M_STRH, CDisasmArm::MX_M_STRB, CDisasmArm::MX_M_LDRSB, CDisasmArm::MX_M_LDR,
					CDisasmArm::MX_M_LDRH, CDisasmArm::MX_M_LDRB, CDisasmArm::MX_M_LDRSH };
				if ( aMem.ui32Index != MX_DV_NO_REGISTER ) {
					if ( !IsLow( aMem.ui32Reg ) || !IsLow( aMem.ui32Index ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					for ( uint32_t I = 0; I < 8; ++I ) {
						if ( ui16RegOps[I] == ui16Mn ) { return fEmit( 0x5000 | (I << 9) | (aMem.ui32Index << 6) | (aMem.ui32Reg << 3) | ui32A ); }
					}
					return fFail( MX_DAE_BAD_OPERAND, 1 );
				}
				const int64_t i64Off = aMem.i64Value;
				if ( aMem.ui32Reg == CDisasmArm::MX_R_PC && ui16Mn == CDisasmArm::MX_M_LDR ) {
					if ( (i64Off & 3) || i64Off < 0 || i64Off > 1020 ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( 0x4800 | (ui32A << 8) | uint32_t( i64Off / 4 ) );
				}
				if ( aMem.ui32Reg == CDisasmArm::MX_R_SP && (ui16Mn == CDisasmArm::MX_M_LDR || ui16Mn == CDisasmArm::MX_M_STR) ) {
					if ( (i64Off & 3) || i64Off < 0 || i64Off > 1020 ) { return fFail( MX_DAE_RANGE, 1 ); }
					return fEmit( (ui16Mn == CDisasmArm::MX_M_LDR ? 0x9800 : 0x9000) | (ui32A << 8) | uint32_t( i64Off / 4 ) );
				}
				if ( !IsLow( aMem.ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				uint32_t ui32Base = 0, ui32Scale = 1;
				switch ( ui16Mn ) {
					case CDisasmArm::MX_M_STR : { ui32Base = 0x6000; ui32Scale = 4; break; }
					case CDisasmArm::MX_M_LDR : { ui32Base = 0x6800; ui32Scale = 4; break; }
					case CDisasmArm::MX_M_STRB : { ui32Base = 0x7000; break; }
					case CDisasmArm::MX_M_LDRB : { ui32Base = 0x7800; break; }
					case CDisasmArm::MX_M_STRH : { ui32Base = 0x8000; ui32Scale = 2; break; }
					case CDisasmArm::MX_M_LDRH : { ui32Base = 0x8800; ui32Scale = 2; break; }
					default : { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				}
				if ( i64Off < 0 || (i64Off % ui32Scale) || i64Off / ui32Scale > 31 ) { return fFail( MX_DAE_RANGE, 1 ); }
				return fEmit( ui32Base | (uint32_t( i64Off / ui32Scale ) << 6) | (aMem.ui32Reg << 3) | ui32A );
			}
			case CDisasmArm::MX_M_PUSH : {}
			case CDisasmArm::MX_M_POP : {
				const bool bPop = ui16Mn == CDisasmArm::MX_M_POP;
				if ( _bS || sArgs != 1 || _vArgs[0].ui8Kind != MX_AK_LIST || _vArgs[0].ui32Reg != 0 || _vArgs[0].bUser ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint64_t ui64List = _vArgs[0].ui64List;
				const uint64_t ui64Extra = bPop ? (1ULL << CDisasmArm::MX_R_PC) : (1ULL << CDisasmArm::MX_R_LR);
				const bool bR = (ui64List & ui64Extra) != 0;
				ui64List &= ~ui64Extra;
				if ( ui64List & ~uint64_t( 0xFF ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( !ui64List && !bR ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( (bPop ? 0xBC00 : 0xB400) | (bR ? 0x100U : 0U) | uint32_t( ui64List ) );
			}
			case CDisasmArm::MX_M_LDM : {}
			case CDisasmArm::MX_M_STM : {
				const bool bL = ui16Mn == CDisasmArm::MX_M_LDM;
				if ( _bS || sArgs != 2 || _vArgs[0].ui8Kind != MX_AK_REG || !IsLow( _vArgs[0].ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				const MX_ARG & aList = _vArgs[1];
				if ( aList.ui8Kind != MX_AK_LIST || aList.ui32Reg != 0 || !aList.ui64List || (aList.ui64List & ~uint64_t( 0xFF )) || aList.bUser ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				const uint32_t ui32Rn = _vArgs[0].ui32Reg;
				const bool bInList = (aList.ui64List & (1ULL << ui32Rn)) != 0;
				if ( bL ? (_vArgs[0].bWriteback == bInList) : !_vArgs[0].bWriteback ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( (bL ? 0xC800 : 0xC000) | (ui32Rn << 8) | uint32_t( aList.ui64List ) );
			}
			case CDisasmArm::MX_M_SXTH : {}
			case CDisasmArm::MX_M_SXTB : {}
			case CDisasmArm::MX_M_UXTH : {}
			case CDisasmArm::MX_M_UXTB : {}
			case CDisasmArm::MX_M_REV : {}
			case CDisasmArm::MX_M_REV16 : {}
			case CDisasmArm::MX_M_REVSH : {
				uint32_t ui32Base = 0;
				switch ( ui16Mn ) {
					case CDisasmArm::MX_M_SXTH : { ui32Base = 0xB200; break; }
					case CDisasmArm::MX_M_SXTB : { ui32Base = 0xB240; break; }
					case CDisasmArm::MX_M_UXTH : { ui32Base = 0xB280; break; }
					case CDisasmArm::MX_M_UXTB : { ui32Base = 0xB2C0; break; }
					case CDisasmArm::MX_M_REV : { ui32Base = 0xBA00; break; }
					case CDisasmArm::MX_M_REV16 : { ui32Base = 0xBA40; break; }
					default : { ui32Base = 0xBAC0; break; }
				}
				if ( _bS || sArgs != 2 || !fLow( 0, ui32A ) || !fLow( 1, ui32B ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				return fEmit( ui32Base | (ui32B << 3) | ui32A );
			}
			case CDisasmArm::MX_M_CPSIE : {}
			case CDisasmArm::MX_M_CPSID : {
				const MX_NAME_TABLE & ntNames = Names();
				if ( _bS || sArgs != 1 || _vArgs[0].ui8Kind != MX_AK_WORD ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				uint32_t ui32Flags = 0;
				for ( wchar_t wcF : _vArgs[0].wsWord ) {
					const size_t sIdx = ntNames.wsIflags.find( wcF );
					if ( sIdx == std::wstring::npos || sIdx > 2 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					ui32Flags |= 4U >> sIdx;
				}
				return fEmit( (ui16Mn == CDisasmArm::MX_M_CPSIE ? 0xB660 : 0xB670) | ui32Flags );
			}
			case CDisasmArm::MX_M_SETEND : {
				const MX_NAME_TABLE & ntNames = Names();
				if ( _bS || sArgs != 1 || _vArgs[0].ui8Kind != MX_AK_WORD || ntNames.vEndian.size() < 2 ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
				if ( _vArgs[0].wsWord == ntNames.vEndian[0] ) { return fEmit( 0xB650 ); }
				if ( _vArgs[0].wsWord == ntNames.vEndian[1] ) { return fEmit( 0xB658 ); }
				return fFail( MX_DAE_BAD_OPERAND, 0 );
			}
			default : {}
		}
		return fFail( MX_DAE_UNKNOWN_MNEMONIC, SIZE_MAX );
	}

}	// namespace mx
