#include "MXAssemblerMips.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmMipsFormatter.h"
#include "MXDisasmPs2VuFormatter.h"

#include <cstring>
#include <mutex>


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
		 * Makes an operand from text.
		 *
		 * \param _wsText The text, lowercase.
		 * \param _oColumns The operand whose columns are used for errors.
		 * \return Returns the operand.
		 **/
		inline CAssemblerPs2Vu::MX_OPERAND							MakeOperand( const std::wstring &_wsText, const CAssemblerPs2Vu::MX_OPERAND &_oColumns ) {
			CAssemblerPs2Vu::MX_OPERAND oRet = _oColumns;
			oRet.wsText = _wsText;
			return oRet;
		}

	}	// namespace

	CAssemblerMips::CAssemblerMips( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_MIPS_I ? uint32_t( MX_DA_MIPS_I ) : uint32_t( MX_DA_R5900 ) ),
		m_dmDecoder( m_ui32Architecture ) {
	}
	CAssemblerMips::~CAssemblerMips() {
	}

	// == Functions.
	/**
	 * Assembles a line.
	 *
	 * \param _wsText The line.
	 * \param _dcContext The context (the address).
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Symbols, or nullptr.
	 * \param _vModels Receives the encodings, the preferred first.
	 * \param _daeError Receives the error.
	 * \return Returns true if the line was assembled.
	 **/
	bool CAssemblerMips::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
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
				if ( wsLine[I] == L';' || wsLine[I] == L'#' ) {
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
			MX_STEP sStep;
			sStep.wsMnemonic = Lower( wsLine.substr( sMnStart, sPos - sMnStart ) );
			CAssemblerPs2Vu::SplitOperands( wsLine, sPos, wsLine.size(), sStep.vOperands );
			if ( sStep.vOperands.size() == 1 && sStep.vOperands[0].wsText.empty() ) { sStep.vOperands.clear(); }

			std::vector<std::vector<MX_STEP>> vSequences;
			if ( !Expand( sStep, _dcContext, _pdsSymbols, vSequences ) ) {
				_daeError.ui32Code = MX_DAE_BAD_OPERAND;
				_daeError.ui32Column = uint32_t( sPos );
				_daeError.ui32Length = uint32_t( std::max<size_t>( wsLine.size() - sPos, 1 ) );
				return false;
			}
			if ( vSequences.empty() ) { vSequences.push_back( { sStep } ); }
			MX_DIS_ASM_ERROR daeFirst;
			for ( const auto & vSeq : vSequences ) {
				MX_DIS_ASM_MODEL damModel;
				bool bOk = !vSeq.empty() && vSeq.size() * 4 <= MX_DL_MAX_BYTES;
				for ( size_t I = 0; I < vSeq.size() && bOk; ++I ) {
					MX_DIS_CONTEXT dcStep = _dcContext;
					dcStep.ui64Address = _dcContext.ui64Address + I * 4;
					uint32_t ui32Word = 0;
					MX_DIS_ASM_ERROR daeStep;
					if ( !AssembleStep( vSeq[I], dcStep, _daoOptions, _pdsSymbols, ui32Word, daeStep ) ) {
						if ( daeFirst.ui32Code == MX_DAE_NONE ) { daeFirst = daeStep; }
						bOk = false;
						break;
					}
					for ( uint32_t J = 0; J < 4; ++J ) { damModel.ui8Code[I*4+J] = uint8_t( ui32Word >> (J * 8) ); }
				}
				if ( !bOk ) { continue; }
				damModel.ui8Size = uint8_t( vSeq.size() * 4 );
				std::memset( damModel.ui8Mask, 0xFF, damModel.ui8Size );
				MX_DIS_INSTRUCTION diCheck;
				m_dmDecoder.Decode( damModel.ui8Code, 4, _dcContext, MX_DDL_INFO, diCheck );
				damModel.ui32Form = diCheck.ui32Form;
				if ( diCheck.ui8TargetCount && (diCheck.ui32FlowFlags & MX_DFF_RELATIVE) ) {
					damModel.ui32Flags |= MX_DAF_RELATIVE;
					damModel.i64JumpOffset = int64_t( diCheck.ui64Targets[0] - _dcContext.ui64Address );
				}
				if ( vSeq.size() > 1 ) { damModel.ui32Flags |= MX_DAF_LONG; }
				if ( _vModels.empty() ) { damModel.ui32Flags |= MX_DAF_PREFERRED; }
				_vModels.push_back( damModel );
			}
			if ( _vModels.empty() ) {
				_daeError = daeFirst;
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_BAD_OPERAND; }
				if ( _daeError.ui32Code == MX_DAE_UNKNOWN_MNEMONIC || !_daeError.ui32Length ) {
					_daeError.ui32Column = uint32_t( sMnStart );
					_daeError.ui32Length = uint32_t( std::max<size_t>( sPos - sMnStart, 1 ) );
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
	 * Makes NOPs.
	 *
	 * \param _sSize The number of bytes.
	 * \param _dcContext The context.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true.
	 **/
	bool CAssemblerMips::Filler( size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.assign( _sSize, 0 );
		return true;
	}

	/**
	 * Gets the operations by name (learned once, on first use).
	 *
	 * \return Returns the tables.
	 **/
	const CAssemblerMips::MX_TABLES & CAssemblerMips::Tables() const {
		static MX_TABLES s_tTables[2];
		static std::once_flag s_ofFlags[2];
		const size_t sIdx = m_ui32Architecture == MX_DA_MIPS_I ? 1 : 0;
		std::call_once( s_ofFlags[sIdx], [&]() {
			try {
				MX_TABLES & tTables = s_tTables[sIdx];
				auto fTry = [&]( uint32_t _ui32Word ) {
					const CDisasmMips::MX_OP oOp = m_dmDecoder.Find( _ui32Word );
					if ( oOp.ui16Mnemonic == CDisasmMips::MX_M_INVALID || oOp.ui8Form == CDisasmMips::MX_F_VU ) { return; }
					const std::wstring wsName = CDisasmMipsFormatter::MnemonicName( oOp.ui16Mnemonic, MX_DCA_LOWER );
					if ( wsName.empty() ) { return; }
					std::vector<MX_TEMPLATE> & vList = tTables.mByName[wsName];
					for ( const auto & tT : vList ) {
						if ( tT.ui16Mnemonic == oOp.ui16Mnemonic ) { return; }
					}
					MX_TEMPLATE tTemplate;
					tTemplate.ui32Word = _ui32Word;
					tTemplate.ui16Mnemonic = oOp.ui16Mnemonic;
					tTemplate.ui8Form = oOp.ui8Form;
					vList.push_back( tTemplate );
				};
				for ( uint32_t I = 0; I < 64; ++I ) {
					fTry( I << 26 );
					fTry( I );
					fTry( I | (0x10U << 6) );
					fTry( (28U << 26) | I );
				}
				for ( uint32_t I = 0; I < 32; ++I ) {
					fTry( (1U << 26) | (I << 16) );
					for ( uint32_t F : { 8U, 9U, 40U, 41U, 48U, 49U } ) { fTry( (28U << 26) | F | (I << 6) ); }
				}
				for ( uint32_t ui32Rs : { 0U, 4U } ) {
					fTry( 0x40000000U | (ui32Rs << 21) );
					for ( uint32_t I = 0; I < 8; ++I ) { fTry( 0x40000000U | (ui32Rs << 21) | (24U << 11) | I ); }
					fTry( 0x40000000U | (ui32Rs << 21) | (25U << 11) );
					fTry( 0x40000000U | (ui32Rs << 21) | (25U << 11) | 1U );
				}
				for ( uint32_t I = 0; I < 4; ++I ) {
					fTry( 0x40000000U | (8U << 21) | (I << 16) );
					fTry( 0x44000000U | (8U << 21) | (I << 16) );
					fTry( 0x48000000U | (8U << 21) | (I << 16) );
				}
				for ( uint32_t I = 0; I < 64; ++I ) {
					fTry( 0x40000000U | (16U << 21) | I );
					fTry( 0x44000000U | (16U << 21) | I );
					fTry( 0x44000000U | (17U << 21) | I );
					fTry( 0x44000000U | (20U << 21) | I );
					fTry( 0x48000000U | (16U << 21) | I );
				}
				for ( uint32_t I = 0; I < 16; ++I ) {
					fTry( 0x44000000U | (I << 21) );
					fTry( 0x48000000U | (I << 21) );
				}
			}
			catch ( ... ) {}
		} );
		return s_tTables[sIdx];
	}

	/**
	 * Assembles one instruction.
	 *
	 * \param _sStep The instruction.
	 * \param _dcContext The context (the address).
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Symbols, or nullptr.
	 * \param _ui32Word Receives the word.
	 * \param _daeError Receives the error.
	 * \return Returns true if the instruction was assembled.
	 **/
	bool CAssemblerMips::AssembleStep( const MX_STEP &_sStep, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions,
		const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const {
		_daeError = MX_DIS_ASM_ERROR();
		MX_DIS_DECODE_OPTIONS ddoDecode;
		ddoDecode.ui32Accept = _daoOptions.ui32Accept;
		CDisasmMips dmCheck( m_ui32Architecture );
		dmCheck.SetOptions( ddoDecode );
		auto fCheck = [&]( uint32_t _ui32Word, uint16_t _ui16Mnemonic ) {
			uint8_t ui8Bytes[4];
			for ( uint32_t I = 0; I < 4; ++I ) { ui8Bytes[I] = uint8_t( _ui32Word >> (I * 8) ); }
			MX_DIS_INSTRUCTION diCheck;
			dmCheck.Decode( ui8Bytes, 4, _dcContext, MX_DDL_INFO, diCheck );
			if ( diCheck.ui32Errors & MX_DER_NOT_ACCEPTED ) {
				_daeError.ui32Code = MX_DAE_NOT_ACCEPTED;
				return false;
			}
			return diCheck.ui32Errors == MX_DER_NONE && diCheck.ui32Mnemonic == _ui16Mnemonic;
		};

		const MX_TABLES & tTables = Tables();
		std::wstring wsName = _sStep.wsMnemonic;
		uint32_t ui32Interlock = 0;
		auto aIt = tTables.mByName.find( wsName );
		if ( aIt == tTables.mByName.end() && m_ui32Architecture == MX_DA_R5900 ) {
			const CSecureWString swsI = CDisasmMipsFormatter::Names().swsInterlock;
			const std::wstring wsI = Lower( swsI );
			if ( wsName.size() > wsI.size() && wsName.compare( wsName.size() - wsI.size(), wsI.size(), wsI ) == 0 ) {
				const std::wstring wsBase = wsName.substr( 0, wsName.size() - wsI.size() );
				auto aBase = tTables.mByName.find( wsBase );
				if ( aBase != tTables.mByName.end() && !aBase->second.empty() &&
					(aBase->second[0].ui8Form == CDisasmMips::MX_F_RT_VF || aBase->second[0].ui8Form == CDisasmMips::MX_F_RT_VCR) ) {
					aIt = aBase;
					ui32Interlock = 1;
				}
			}
		}
		if ( aIt != tTables.mByName.end() ) {
			MX_DIS_ASM_ERROR daeBest;
			daeBest.ui32Code = MX_DAE_BAD_OPERAND;
			for ( const auto & tTemplate : aIt->second ) {
				uint32_t ui32Word = 0;
				MX_DIS_ASM_ERROR daeTry;
				if ( !Encode( tTemplate, _sStep.vOperands, _dcContext, _pdsSymbols, ui32Word, daeTry ) ) {
					if ( daeTry.ui32Code != MX_DAE_OPERAND_COUNT || daeBest.ui32Code == MX_DAE_BAD_OPERAND ) { daeBest = daeTry; }
					continue;
				}
				ui32Word |= ui32Interlock;
				if ( !fCheck( ui32Word, tTemplate.ui16Mnemonic ) ) {
					if ( _daeError.ui32Code == MX_DAE_NOT_ACCEPTED ) { daeBest = _daeError; }
					continue;
				}
				_ui32Word = ui32Word;
				_daeError = MX_DIS_ASM_ERROR();
				return true;
			}
			_daeError = daeBest;
			return false;
		}
		if ( m_ui32Architecture == MX_DA_R5900 && wsName.size() > 1 && wsName[0] == L'v' ) {
			std::wstring wsVu;
			uint8_t ui8Dest = 0xFF;
			const CAssemblerPs2Vu::MX_TABLES & tVu = CAssemblerPs2Vu::Tables();
			auto aVu = tVu.mMacro.find( wsName.substr( 1 ) );
			if ( aVu == tVu.mMacro.end() ) {
				if ( CAssemblerPs2Vu::SplitDest( wsName.substr( 1 ), wsVu, ui8Dest ) ) { aVu = tVu.mMacro.find( wsVu ); }
			}
			else { ui8Dest = 0xFF; }
			if ( aVu != tVu.mMacro.end() ) {
				MX_DIS_ASM_ERROR daeBest;
				daeBest.ui32Code = MX_DAE_BAD_OPERAND;
				for ( const auto & tTemplate : aVu->second ) {
					uint32_t ui32Low = 0;
					MX_DIS_ASM_ERROR daeTry;
					if ( !CAssemblerPs2Vu::EncodeOp( tTemplate, ui8Dest, _sStep.vOperands, std::wstring(), _dcContext, _pdsSymbols, this, ui32Low, daeTry ) ) {
						daeBest = daeTry;
						continue;
					}
					const uint32_t ui32Word = 0x4A000000U | (ui32Low & 0x01FFFFFFU);
					if ( !fCheck( ui32Word, uint16_t( CDisasmMips::MX_M_VU + tTemplate.ui8Mnemonic ) ) ) { continue; }
					_ui32Word = ui32Word;
					_daeError = MX_DIS_ASM_ERROR();
					return true;
				}
				_daeError = daeBest;
				return false;
			}
		}
		_daeError.ui32Code = MX_DAE_UNKNOWN_MNEMONIC;
		return false;
	}

	/**
	 * Encodes the operands of an operation.
	 *
	 * \param _tTemplate The operation.
	 * \param _vOperands The operands.
	 * \param _dcContext The context (the address, for branches).
	 * \param _pdsSymbols Symbols, or nullptr.
	 * \param _ui32Word Receives the word.
	 * \param _daeError Receives the error.
	 * \return Returns true if the operands fit the operation.
	 **/
	bool CAssemblerMips::Encode( const MX_TEMPLATE &_tTemplate, const std::vector<CAssemblerPs2Vu::MX_OPERAND> &_vOperands, const MX_DIS_CONTEXT &_dcContext,
		const CDisasmSymbols * _pdsSymbols, uint32_t &_ui32Word, MX_DIS_ASM_ERROR &_daeError ) const {
		uint32_t ui32Word = _tTemplate.ui32Word;
		const uint16_t ui16M = _tTemplate.ui16Mnemonic;
		const size_t sOps = _vOperands.size();
		const CDisasmMipsFormatter::MX_NAMES & nNames = CDisasmMipsFormatter::Names();
		auto fFail = [&]( uint32_t _ui32Code, size_t _sOp ) {
			_daeError.ui32Code = _ui32Code;
			if ( _sOp < sOps ) {
				_daeError.ui32Column = _vOperands[_sOp].ui32Start;
				_daeError.ui32Length = std::max<uint32_t>( _vOperands[_sOp].ui32End - _vOperands[_sOp].ui32Start, 1 );
			}
			return false;
		};
		auto fCount = [&]( size_t _sMin, size_t _sMax ) {
			if ( sOps < _sMin || sOps > _sMax ) {
				_daeError.ui32Code = MX_DAE_OPERAND_COUNT;
				return false;
			}
			return true;
		};
		auto fGpr = [&]( size_t _sOp, uint32_t _ui32Shift ) {
			uint32_t ui32Reg = 0;
			if ( _sOp >= sOps || !ParseGpr( _vOperands[_sOp].wsText, ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Reg << _ui32Shift;
			return true;
		};
		auto fNamed = [&]( size_t _sOp, uint32_t _ui32Shift, const std::vector<CSecureWString> &_vNames, const std::wstring &_wsPrefix ) {
			uint32_t ui32Reg = 0;
			if ( _sOp >= sOps || !ParseNamed( _vOperands[_sOp].wsText, _vNames, _wsPrefix, ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Reg << _ui32Shift;
			return true;
		};
		const std::wstring wsFpr = Lower( nNames.swsFpr );
		const std::wstring wsFcr = Lower( nNames.swsFcr );
		auto fFpr = [&]( size_t _sOp, uint32_t _ui32Shift ) {
			uint32_t ui32Reg = 0;
			if ( _sOp >= sOps || !ParseNamed( _vOperands[_sOp].wsText, std::vector<CSecureWString>(), wsFpr, ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Reg << _ui32Shift;
			return true;
		};
		auto fNum = [&]( size_t _sOp, int64_t &_i64Value ) {
			if ( _sOp >= sOps || !CAssemblerPs2Vu::ParseNumber( _vOperands[_sOp].wsText, _dcContext, _pdsSymbols, this, _i64Value ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			return true;
		};
		auto fImm = [&]( size_t _sOp, int64_t _i64Min, int64_t _i64Max, uint32_t _ui32Shift, uint32_t _ui32Mask ) {
			int64_t i64Value = 0;
			if ( !fNum( _sOp, i64Value ) ) { return false; }
			if ( i64Value < _i64Min || i64Value > _i64Max ) { return fFail( MX_DAE_RANGE, _sOp ); }
			ui32Word |= (uint32_t( i64Value ) & _ui32Mask) << _ui32Shift;
			return true;
		};
		auto fBranch = [&]( size_t _sOp ) {
			int64_t i64Target = 0;
			if ( !fNum( _sOp, i64Target ) ) { return false; }
			const int64_t i64Rel = int64_t( (uint64_t( i64Target ) - (_dcContext.ui64Address + 4)) & 0xFFFFFFFFULL );
			const int64_t i64Signed = (i64Rel & 0x80000000LL) ? i64Rel - 0x100000000LL : i64Rel;
			if ( i64Signed & 3 ) { return fFail( MX_DAE_TARGET_RANGE, _sOp ); }
			if ( i64Signed / 4 < -32768 || i64Signed / 4 > 32767 ) { return fFail( MX_DAE_TARGET_RANGE, _sOp ); }
			ui32Word |= uint32_t( i64Signed / 4 ) & 0xFFFF;
			return true;
		};
		auto fMem = [&]( size_t _sOp ) {
			if ( _sOp >= sOps ) { return fFail( MX_DAE_OPERAND_COUNT, _sOp ); }
			const std::wstring & wsT = _vOperands[_sOp].wsText;
			const size_t sOpen = wsT.find( L'(' );
			if ( sOpen == std::wstring::npos || wsT.empty() || wsT.back() != L')' ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			uint32_t ui32Base = 0;
			if ( !ParseGpr( wsT.substr( sOpen + 1, wsT.size() - sOpen - 2 ), ui32Base ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			std::wstring wsDisp = wsT.substr( 0, sOpen );
			while ( !wsDisp.empty() && IsSpace( wsDisp.back() ) ) { wsDisp.pop_back(); }
			int64_t i64Disp = 0;
			if ( !wsDisp.empty() && !CAssemblerPs2Vu::ParseNumber( wsDisp, _dcContext, _pdsSymbols, this, i64Disp ) ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			if ( i64Disp < -32768 || i64Disp > 32767 ) { return fFail( MX_DAE_RANGE, _sOp ); }
			ui32Word |= (ui32Base << 21) | (uint32_t( i64Disp ) & 0xFFFF);
			return true;
		};
		auto fRegOrVi = [&]( size_t _sOp, uint32_t _ui32Shift, bool _bVf ) {
			uint32_t ui32Reg = 0;
			std::wstring wsSuffix;
			if ( _sOp >= sOps ) { return fFail( MX_DAE_OPERAND_COUNT, _sOp ); }
			const bool bOk = _bVf ? (CAssemblerPs2Vu::ParseVf( _vOperands[_sOp].wsText, ui32Reg, wsSuffix ) && wsSuffix.empty()) : CAssemblerPs2Vu::ParseVi( _vOperands[_sOp].wsText, ui32Reg );
			if ( !bOk ) { return fFail( MX_DAE_BAD_OPERAND, _sOp ); }
			ui32Word |= ui32Reg << _ui32Shift;
			return true;
		};

		switch ( _tTemplate.ui8Form ) {
			case CDisasmMips::MX_F_NONE : {
				if ( !fCount( 0, 0 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD_RS_RT : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 11 ) || !fGpr( 1, 21 ) || !fGpr( 2, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD_RT_RS : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 11 ) || !fGpr( 1, 16 ) || !fGpr( 2, 21 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD_RT_SA : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 11 ) || !fGpr( 1, 16 ) || !fImm( 2, 0, 31, 6, 0x1F ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS_RT : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 21 ) || !fGpr( 1, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_MULT : {
				const bool bThree = m_ui32Architecture == MX_DA_R5900 && sOps == 3;
				if ( !fCount( 2, m_ui32Architecture == MX_DA_R5900 ? 3 : 2 ) ) { return false; }
				if ( bThree ) {
					if ( !fGpr( 0, 11 ) || !fGpr( 1, 21 ) || !fGpr( 2, 16 ) ) { return false; }
				}
				else if ( !fGpr( 0, 21 ) || !fGpr( 1, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS : {
				if ( !fCount( 1, 1 ) || !fGpr( 0, 21 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD : {
				if ( !fCount( 1, 1 ) || !fGpr( 0, 11 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD_RS : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 11 ) || !fGpr( 1, 21 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RD_RT : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 11 ) || !fGpr( 1, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_JALR : {
				if ( !fCount( 1, 2 ) ) { return false; }
				if ( sOps == 1 ) {
					if ( !fGpr( 0, 21 ) ) { return false; }
					ui32Word |= uint32_t( CDisasmMips::MX_R_RA ) << 11;
				}
				else if ( !fGpr( 0, 11 ) || !fGpr( 1, 21 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_RS_SIMM : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 16 ) || !fGpr( 1, 21 ) || !fImm( 2, -32768, 32767, 0, 0xFFFF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_RS_UIMM : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 16 ) || !fGpr( 1, 21 ) || !fImm( 2, 0, 0xFFFF, 0, 0xFFFF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_UIMM : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fImm( 1, 0, 0xFFFF, 0, 0xFFFF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS_RT_OFF : {
				if ( !fCount( 3, 3 ) || !fGpr( 0, 21 ) || !fGpr( 1, 16 ) || !fBranch( 2 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS_OFF : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 21 ) || !fBranch( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS_SIMM : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 21 ) || !fImm( 1, -32768, 32767, 0, 0xFFFF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RS_UIMM : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 21 ) || !fImm( 1, 0, 0xFFFF, 0, 0xFFFF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_TARGET : {
				int64_t i64Target = 0;
				if ( !fCount( 1, 1 ) || !fNum( 0, i64Target ) ) { return false; }
				const uint64_t ui64T = uint64_t( i64Target ) & 0xFFFFFFFFULL;
				if ( (ui64T & 3) || ((ui64T ^ (_dcContext.ui64Address + 4)) & 0xF0000000ULL) ) { return fFail( MX_DAE_TARGET_RANGE, 0 ); }
				ui32Word |= uint32_t( (ui64T >> 2) & 0x3FFFFFF );
				break;
			}
			case CDisasmMips::MX_F_LOAD : {}
			case CDisasmMips::MX_F_STORE : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_FLOAD : {}
			case CDisasmMips::MX_F_FSTORE : {
				if ( !fCount( 2, 2 ) || !fFpr( 0, 16 ) || !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_VLOAD : {}
			case CDisasmMips::MX_F_VSTORE : {
				if ( !fCount( 2, 2 ) || !fRegOrVi( 0, 16, true ) || !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_GLOAD : {}
			case CDisasmMips::MX_F_GSTORE : {
				if ( !fCount( 2, 2 ) || !fNamed( 0, 16, nNames.vGteData, std::wstring() ) || !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_CACHE : {
				if ( !fCount( 2, 2 ) ) { return false; }
				uint32_t ui32Op = 0;
				if ( !ParseNamed( _vOperands[0].wsText, nNames.vCacheOps, std::wstring(), ui32Op ) ) {
					int64_t i64Op = 0;
					if ( !fNum( 0, i64Op ) ) { return false; }
					if ( i64Op < 0 || i64Op > 31 ) { return fFail( MX_DAE_RANGE, 0 ); }
					ui32Op = uint32_t( i64Op );
				}
				ui32Word |= ui32Op << 16;
				if ( !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_PREF : {
				if ( !fCount( 2, 2 ) || !fImm( 0, 0, 31, 16, 0x1F ) || !fMem( 1 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_CODE : {
				if ( ui16M == CDisasmMips::MX_M_SYSCALL ) {
					if ( !fCount( 0, 1 ) ) { return false; }
					if ( sOps && !fImm( 0, 0, 0xFFFFF, 6, 0xFFFFF ) ) { return false; }
				}
				else {
					if ( !fCount( 0, 2 ) ) { return false; }
					if ( sOps >= 1 && !fImm( 0, 0, 0x3FF, 16, 0x3FF ) ) { return false; }
					if ( sOps >= 2 && !fImm( 1, 0, 0x3FF, 6, 0x3FF ) ) { return false; }
				}
				break;
			}
			case CDisasmMips::MX_F_TRAP : {
				if ( !fCount( 2, 3 ) || !fGpr( 0, 21 ) || !fGpr( 1, 16 ) ) { return false; }
				if ( sOps == 3 && !fImm( 2, 0, 0x3FF, 6, 0x3FF ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_CP0 : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fNamed( 1, 11, m_ui32Architecture == MX_DA_MIPS_I ? nNames.vCop0R3000 : nNames.vCop0Ee, std::wstring() ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_DEBUG : {
				if ( !fCount( 1, 1 ) || !fGpr( 0, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_PERF : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fImm( 1, 0, 31, 1, 0x1F ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_COP_OFF : {
				if ( !fCount( 1, 1 ) || !fBranch( 0 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_FPR : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fFpr( 1, 11 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_FCR : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) ) { return false; }
				uint32_t ui32Reg = 0;
				if ( !ParseNamed( _vOperands[1].wsText, std::vector<CSecureWString>(), wsFcr, ui32Reg ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
				ui32Word |= ui32Reg << 11;
				break;
			}
			case CDisasmMips::MX_F_FD_FS_FT : {
				if ( !fCount( 3, 3 ) || !fFpr( 0, 6 ) || !fFpr( 1, 11 ) || !fFpr( 2, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_FD_FS : {
				if ( !fCount( 2, 2 ) || !fFpr( 0, 6 ) || !fFpr( 1, 11 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_FD_FT : {
				if ( !fCount( 2, 2 ) || !fFpr( 0, 6 ) || !fFpr( 1, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_FS_FT : {
				if ( !fCount( 2, 2 ) || !fFpr( 0, 11 ) || !fFpr( 1, 16 ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_VF : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fRegOrVi( 1, 11, true ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_VCR : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fRegOrVi( 1, 11, false ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_GTED : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fNamed( 1, 11, nNames.vGteData, std::wstring() ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_RT_GTEC : {
				if ( !fCount( 2, 2 ) || !fGpr( 0, 16 ) || !fNamed( 1, 11, nNames.vGteControl, std::wstring() ) ) { return false; }
				break;
			}
			case CDisasmMips::MX_F_GTE : {
				const bool bMvmva = ui16M == CDisasmMips::MX_M_MVMVA;
				size_t sNext = 0;
				if ( bMvmva ) {
					uint32_t ui32Mx = 0, ui32V = 0, ui32Cv = 0;
					if ( sOps < 3 ) {
						_daeError.ui32Code = MX_DAE_OPERAND_COUNT;
						return false;
					}
					if ( !ParseNamed( _vOperands[0].wsText, nNames.vGteMx, std::wstring(), ui32Mx ) ) { return fFail( MX_DAE_BAD_OPERAND, 0 ); }
					if ( !ParseNamed( _vOperands[1].wsText, nNames.vGteV, std::wstring(), ui32V ) ) { return fFail( MX_DAE_BAD_OPERAND, 1 ); }
					if ( !ParseNamed( _vOperands[2].wsText, nNames.vGteCv, std::wstring(), ui32Cv ) ) { return fFail( MX_DAE_BAD_OPERAND, 2 ); }
					ui32Word |= (ui32Mx << 17) | (ui32V << 15) | (ui32Cv << 13);
					sNext = 3;
				}
				const std::wstring wsSf = Lower( nNames.swsSf );
				const std::wstring wsLm = Lower( nNames.swsLm );
				for ( size_t I = sNext; I < sOps; ++I ) {
					if ( _vOperands[I].wsText == wsSf ) { ui32Word |= 1U << 19; }
					else if ( _vOperands[I].wsText == wsLm ) { ui32Word |= 1U << 10; }
					else { return fFail( MX_DAE_BAD_OPERAND, I ); }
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
	 * Expands a pseudo-instruction into the sequences it can become (the preferred first).
	 *
	 * \param _sStep The instruction as written.
	 * \param _dcContext The context.
	 * \param _pdsSymbols Symbols, or nullptr.
	 * \param _vSequences Receives the sequences (empty if the instruction is not a pseudo-instruction).
	 * \return Returns false if a pseudo-instruction's operands are wrong.
	 **/
	bool CAssemblerMips::Expand( const MX_STEP &_sStep, const MX_DIS_CONTEXT &_dcContext, const CDisasmSymbols * _pdsSymbols,
		std::vector<std::vector<MX_STEP>> &_vSequences ) const {
		_vSequences.clear();
		const std::vector<CAssemblerPs2Vu::MX_OPERAND> & vOps = _sStep.vOperands;
		const std::wstring & wsMn = _sStep.wsMnemonic;
		const CDisasmMipsFormatter::MX_NAMES & nNames = CDisasmMipsFormatter::Names();
		auto fName = [&]( uint32_t _ui32Mnemonic ) { return CDisasmMipsFormatter::MnemonicName( _ui32Mnemonic, MX_DCA_LOWER ); };
		const std::wstring wsZero = nNames.vGpr.size() ? Lower( nNames.vGpr[0] ) : std::wstring();
		const CAssemblerPs2Vu::MX_OPERAND oNone;
		auto fOp = [&]( const std::wstring &_wsText, size_t _sColumns ) { return MakeOperand( _wsText, _sColumns < vOps.size() ? vOps[_sColumns] : oNone ); };
		auto fStep = [&]( uint32_t _ui32Mnemonic, std::initializer_list<CAssemblerPs2Vu::MX_OPERAND> _ilOps ) {
			MX_STEP sStep;
			sStep.wsMnemonic = fName( _ui32Mnemonic );
			sStep.vOperands.assign( _ilOps.begin(), _ilOps.end() );
			return sStep;
		};
		auto fHex = []( uint64_t _ui64Value ) {
			std::wstring wsRet( 1, L'0' );
			wsRet.push_back( L'x' );
			wchar_t wcBuf[16];
			uint32_t ui32Len = 0;
			do {
				const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
				wcBuf[ui32Len++] = wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) );
				_ui64Value >>= 4;
			} while ( _ui64Value && ui32Len < 16 );
			while ( ui32Len ) { wsRet.push_back( wcBuf[--ui32Len] ); }
			return wsRet;
		};
		const bool bEe = m_ui32Architecture == MX_DA_R5900;
		if ( wsMn == fName( CDisasmMips::MX_M_NOP ) ) {
			if ( !vOps.empty() ) { return false; }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_SLL, { fOp( wsZero, 0 ), fOp( wsZero, 0 ), fOp( std::wstring( 1, L'0' ), 0 ) } ) } );
			return true;
		}
		if ( wsMn == fName( CDisasmMips::MX_M_MOVE ) ) {
			if ( vOps.size() != 2 ) { return false; }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_ADDU, { vOps[0], vOps[1], fOp( wsZero, 1 ) } ) } );
			if ( bEe ) { _vSequences.push_back( { fStep( CDisasmMips::MX_M_DADDU, { vOps[0], vOps[1], fOp( wsZero, 1 ) } ) } ); }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_OR, { vOps[0], vOps[1], fOp( wsZero, 1 ) } ) } );
			return true;
		}
		if ( wsMn == fName( CDisasmMips::MX_M_NOT ) ) {
			if ( vOps.size() != 2 ) { return false; }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_NOR, { vOps[0], vOps[1], fOp( wsZero, 1 ) } ) } );
			return true;
		}
		const uint32_t ui32Neg[4][2] = { { CDisasmMips::MX_M_NEG, CDisasmMips::MX_M_SUB }, { CDisasmMips::MX_M_NEGU, CDisasmMips::MX_M_SUBU },
			{ CDisasmMips::MX_M_DNEG, CDisasmMips::MX_M_DSUB }, { CDisasmMips::MX_M_DNEGU, CDisasmMips::MX_M_DSUBU } };
		for ( const auto & aPair : ui32Neg ) {
			if ( wsMn == fName( aPair[0] ) ) {
				if ( vOps.size() != 2 ) { return false; }
				_vSequences.push_back( { fStep( aPair[1], { vOps[0], fOp( wsZero, 0 ), vOps[1] } ) } );
				return true;
			}
		}
		if ( wsMn == fName( CDisasmMips::MX_M_B ) ) {
			if ( vOps.size() != 1 ) { return false; }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_BEQ, { fOp( wsZero, 0 ), fOp( wsZero, 0 ), vOps[0] } ) } );
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_BGEZ, { fOp( wsZero, 0 ), vOps[0] } ) } );
			return true;
		}
		if ( wsMn == fName( CDisasmMips::MX_M_BAL ) ) {
			if ( vOps.size() != 1 ) { return false; }
			_vSequences.push_back( { fStep( CDisasmMips::MX_M_BGEZAL, { fOp( wsZero, 0 ), vOps[0] } ) } );
			return true;
		}
		const uint32_t ui32Z[4][2] = { { CDisasmMips::MX_M_BEQZ, CDisasmMips::MX_M_BEQ }, { CDisasmMips::MX_M_BNEZ, CDisasmMips::MX_M_BNE },
			{ CDisasmMips::MX_M_BEQZL, CDisasmMips::MX_M_BEQL }, { CDisasmMips::MX_M_BNEZL, CDisasmMips::MX_M_BNEL } };
		for ( const auto & aPair : ui32Z ) {
			if ( wsMn == fName( aPair[0] ) ) {
				if ( vOps.size() != 2 ) { return false; }
				_vSequences.push_back( { fStep( aPair[1], { vOps[0], fOp( wsZero, 0 ), vOps[1] } ) } );
				return true;
			}
		}
		const bool bLi = wsMn == fName( CDisasmMips::MX_M_LI );
		if ( bLi || wsMn == fName( CDisasmMips::MX_M_LA ) ) {
			if ( vOps.size() != 2 ) { return false; }
			int64_t i64Value = 0;
			if ( !CAssemblerPs2Vu::ParseNumber( vOps[1].wsText, _dcContext, _pdsSymbols, this, i64Value ) ) { return false; }
			if ( i64Value < -0x80000000LL || i64Value > 0xFFFFFFFFLL ) { return false; }
			const uint32_t ui32Value = uint32_t( i64Value );
			if ( i64Value >= -32768 && i64Value <= 32767 ) {
				_vSequences.push_back( { fStep( CDisasmMips::MX_M_ADDIU, { vOps[0], fOp( wsZero, 0 ), vOps[1] } ) } );
			}
			if ( bLi && i64Value >= 0 && i64Value <= 0xFFFF ) {
				_vSequences.push_back( { fStep( CDisasmMips::MX_M_ORI, { vOps[0], fOp( wsZero, 0 ), vOps[1] } ) } );
			}
			if ( bLi && !(ui32Value & 0xFFFF) ) {
				_vSequences.push_back( { fStep( CDisasmMips::MX_M_LUI, { vOps[0], fOp( fHex( ui32Value >> 16 ), 1 ) } ) } );
			}
			if ( bLi ) {
				_vSequences.push_back( { fStep( CDisasmMips::MX_M_LUI, { vOps[0], fOp( fHex( ui32Value >> 16 ), 1 ) } ),
					fStep( CDisasmMips::MX_M_ORI, { vOps[0], vOps[0], fOp( fHex( ui32Value & 0xFFFF ), 1 ) } ) } );
			}
			else {
				const uint32_t ui32Hi = ((ui32Value + 0x8000U) >> 16) & 0xFFFF;
				const int64_t i64Lo = int64_t( int16_t( uint16_t( ui32Value & 0xFFFF ) ) );
				std::wstring wsLo;
				if ( i64Lo < 0 ) {
					wsLo.push_back( L'-' );
					wsLo += fHex( uint64_t( -i64Lo ) );
				}
				else { wsLo = fHex( uint64_t( i64Lo ) ); }
				_vSequences.push_back( { fStep( CDisasmMips::MX_M_LUI, { vOps[0], fOp( fHex( ui32Hi ), 1 ) } ),
					fStep( CDisasmMips::MX_M_ADDIU, { vOps[0], vOps[0], fOp( wsLo, 1 ) } ) } );
			}
			return true;
		}
		return true;
	}

	/**
	 * Reads a general register (a0, $a0, $4, s8).
	 *
	 * \param _wsText The text, lowercase.
	 * \param _ui32Register Receives the number.
	 * \return Returns true if the text is a general register.
	 **/
	bool CAssemblerMips::ParseGpr( const std::wstring &_wsText, uint32_t &_ui32Register ) {
		const CDisasmMipsFormatter::MX_NAMES & nNames = CDisasmMipsFormatter::Names();
		if ( ParseNamed( _wsText, nNames.vGpr, std::wstring(), _ui32Register ) ) { return _ui32Register < 32; }
		const std::wstring wsBare = CAssemblerPs2Vu::Bare( _wsText );
		if ( wsBare.size() == 2 && wsBare[0] == L's' && wsBare[1] == L'8' ) {
			_ui32Register = CDisasmMips::MX_R_FP;
			return true;
		}
		return false;
	}

	/**
	 * Reads a register written by name or as $n from a list of names.
	 *
	 * \param _wsText The text, lowercase.
	 * \param _vNames The names.
	 * \param _wsPrefix A prefix that may come before the number (f for $f12), or empty.
	 * \param _ui32Register Receives the number.
	 * \return Returns true if the text is one of the registers.
	 **/
	bool CAssemblerMips::ParseNamed( const std::wstring &_wsText, const std::vector<CSecureWString> &_vNames, const std::wstring &_wsPrefix, uint32_t &_ui32Register ) {
		std::wstring wsT = _wsText;
		while ( !wsT.empty() && IsSpace( wsT.back() ) ) { wsT.pop_back(); }
		while ( !wsT.empty() && IsSpace( wsT.front() ) ) { wsT.erase( 0, 1 ); }
		for ( size_t I = 0; I < _vNames.size(); ++I ) {
			if ( _vNames[I].empty() ) { continue; }
			const std::wstring wsName = Lower( _vNames[I] );
			if ( wsT == wsName || (wsT.size() == wsName.size() + 1 && wsT[0] == L'$' && wsT.compare( 1, std::wstring::npos, wsName ) == 0) ) {
				_ui32Register = uint32_t( I );
				return true;
			}
		}
		const bool bDollar = !wsT.empty() && wsT[0] == L'$';
		size_t sPos = bDollar ? 1 : 0;
		const bool bPrefix = !_wsPrefix.empty() && wsT.compare( sPos, _wsPrefix.size(), _wsPrefix ) == 0;
		if ( bPrefix ) { sPos += _wsPrefix.size(); }
		else if ( !bDollar ) { return false; }
		uint32_t ui32Value = 0;
		size_t sDigits = 0;
		for ( size_t I = sPos; I < wsT.size(); ++I ) {
			if ( wsT[I] < L'0' || wsT[I] > L'9' || sDigits >= 2 ) { return false; }
			ui32Value = ui32Value * 10 + uint32_t( wsT[I] - L'0' );
			++sDigits;
		}
		if ( !sDigits || ui32Value > 31 ) { return false; }
		_ui32Register = ui32Value;
		return true;
	}

}	// namespace mx
