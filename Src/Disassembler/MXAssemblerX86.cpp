#include "MXAssemblerX86.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <set>


namespace mx {

	namespace {

		/** The first test tail. */
		const uint8_t g_ui8TailA[12] = { 0x09, 0x1A, 0x2B, 0x3C, 0x0D, 0x1E, 0x2F, 0x18, 0x29, 0x3A, 0x0B, 0x1C };
		/** The second test tail. */
		const uint8_t g_ui8TailB[12] = { 0x47, 0x58, 0x69, 0x7A, 0x4B, 0x5C, 0x6D, 0x7E, 0x4F, 0x50, 0x61, 0x72 };
		/** The address test decodings are made at. */
		const uint64_t g_ui64ProbeAddress = 0x1000;

		/**
		 * Gets the formatter used to read decoded instructions back.
		 *
		 * \return Returns the formatter.
		 **/
		const CDisasmX86Formatter & Formatter() {
			static const CDisasmX86Formatter s_dxfFormatter;
			return s_dxfFormatter;
		}

		/**
		 * Gets the options used to format decoded instructions for comparison.
		 *
		 * \param _bShortStrings If true, string instructions are written in their short forms (MOVSB).
		 * \return Returns the options.
		 **/
		MX_DIS_FORMAT_OPTIONS CompareOptions( bool _bShortStrings ) {
			MX_DIS_FORMAT_OPTIONS dfoOpts = CDisasmX86Formatter::DefaultOptions();
			dfoOpts.ui64Flags &= ~uint64_t( MX_DFO_DUMP | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_ADDRESS | MX_DFO_SHORT_STRING_FORMS | MX_DFO_IMPLICIT_OPERANDS );
			dfoOpts.ui64Flags |= MX_DFO_SIZE_SENSITIVE | MX_DFO_HIGHLIGHT_OPERANDS | MX_DFO_DECORATORS;
			if ( _bShortStrings ) { dfoOpts.ui64Flags |= MX_DFO_SHORT_STRING_FORMS; }
			dfoOpts.ui8MnemonicCase = MX_DCA_LOWER;
			dfoOpts.ui8RegisterCase = MX_DCA_LOWER;
			dfoOpts.ui8KeywordCase = MX_DCA_LOWER;
			dfoOpts.ui8ConditionNames = MX_DCN_COMPARE;
			return dfoOpts;
		}

	}	// namespace

	CAssemblerX86::CAssemblerX86( uint32_t _ui32Architecture ) :
		m_ui32Architecture( (_ui32Architecture == MX_DA_X86_16 || _ui32Architecture == MX_DA_X86_32) ? _ui32Architecture : uint32_t( MX_DA_X86_64 ) ) {
	}
	CAssemblerX86::~CAssemblerX86() {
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
	bool CAssemblerX86::Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const {
		_vModels.clear();
		_daeError = MX_DIS_ASM_ERROR();
		try {
			if ( !SupportsSyntax( _daoOptions.ui32Syntax ) ) {
				_daeError.ui32Code = MX_DAE_UNSUPPORTED;
				return false;
			}
			const uint64_t ui64Address = _dcContext.ui64Address & Mask( AddressBits() );
			CParser pParser( _wsText, MX_NS_INTEL, _pdsSymbols, ui64Address, this );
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
				_daeError.ui32Length = lLine.ui32MnemonicEnd - lLine.ui32MnemonicStart;
				return false;
			}
			CDisasmX86 dxVerifier( m_ui32Architecture );
			MX_DIS_DECODE_OPTIONS ddoDecode;
			ddoDecode.ui32Accept = _daoOptions.ui32Accept;
			ddoDecode.ui8Level = MX_DDL_INFO;
			dxVerifier.SetOptions( ddoDecode );
			CDisasmX86 dxDocumented( m_ui32Architecture );
			ddoDecode.ui32Accept = _daoOptions.ui32Accept & ~uint32_t( MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE | MX_DAC_RESERVED );
			dxDocumented.SetOptions( ddoDecode );
			MX_DIS_CONTEXT dcContext = _dcContext;
			dcContext.ui64Address = ui64Address;
			dcContext.ui32Architecture = m_ui32Architecture;
			uint32_t ui32Reason = MX_DAE_OPERAND_COUNT;
			for ( const auto & eEntry : aIt->second ) {
				if ( eEntry.ui32Template >= tTables.vTemplates.size() ) { continue; }
				Try( lLine, tTables.vTemplates[eEntry.ui32Template], eEntry.i16Immediate, dcContext, dxVerifier, _vModels, ui32Reason );
			}
			if ( _vModels.empty() ) {
				_daeError.ui32Code = ui32Reason;
				if ( ui32Reason == MX_DAE_OPERAND_COUNT || lLine.vOperands.empty() ) {
					_daeError.ui32Column = lLine.ui32MnemonicStart;
					_daeError.ui32Length = std::max<uint32_t>( lLine.ui32MnemonicEnd - lLine.ui32MnemonicStart, 1 );
				}
				else {
					_daeError.ui32Column = lLine.vOperands.front().ui32Start;
					_daeError.ui32Length = std::max<uint32_t>( lLine.vOperands.back().ui32End - lLine.vOperands.front().ui32Start, 1 );
				}
				return false;
			}
			bool bSized = false;
			for ( const auto & oOp : lLine.vOperands ) { bSized = bSized || (oOp.ui8Kind == MX_OK_MEMORY && oOp.ui32SizeBits); }
			if ( !bSized ) {
				std::vector<MX_DIS_ASM_MODEL> vPlain;
				for ( const auto & damModel : _vModels ) {
					if ( !(damModel.ui32Form & 0x80000000U) ) { vPlain.push_back( damModel ); }
				}
				if ( !vPlain.empty() ) { _vModels.swap( vPlain ); }
				std::set<uint32_t> sSizes;
				for ( const auto & damModel : _vModels ) {
					if ( damModel.ui32Form & 0x0FFF0000U ) { sSizes.insert( (damModel.ui32Form >> 16) & 0x0FFF ); }
				}
				if ( sSizes.size() > 1 ) {
					_vModels.clear();
					_daeError.ui32Code = MX_DAE_SIZE_AMBIGUOUS;
					for ( const auto & oOp : lLine.vOperands ) {
						if ( oOp.ui8Kind == MX_OK_MEMORY ) {
							_daeError.ui32Column = oOp.ui32Start;
							_daeError.ui32Length = std::max<uint32_t>( oOp.ui32End - oOp.ui32Start, 1 );
							break;
						}
					}
					return false;
				}
			}
			for ( auto & damModel : _vModels ) {
				damModel.ui32Form &= 0xFFFFU;
				MX_DIS_INSTRUCTION diDoc;
				if ( !dxDocumented.Decode( damModel.ui8Code, damModel.ui8Size, dcContext, MX_DDL_INFO, diDoc ) || diDoc.ui32Errors != MX_DER_NONE ) { damModel.ui32Flags |= MX_DAF_NONSTANDARD; }
			}
			size_t sBest = 0;
			for ( size_t I = 1; I < _vModels.size(); ++I ) {
				const bool bDocI = !(_vModels[I].ui32Flags & MX_DAF_NONSTANDARD), bDocBest = !(_vModels[sBest].ui32Flags & MX_DAF_NONSTANDARD);
				if ( bDocI != bDocBest ) {
					if ( bDocI ) { sBest = I; }
					continue;
				}
				if ( _vModels[I].ui8Size < _vModels[sBest].ui8Size ) { sBest = I; }
			}
			_vModels[sBest].ui32Flags |= MX_DAF_PREFERRED;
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
	 * \param _vBytes Receives the bytes (one 90h NOP per byte).
	 * \return Returns true.
	 **/
	bool CAssemblerX86::Filler( size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.assign( _sSize, 0x90 );
		return true;
	}

	/**
	 * Builds the encodings of a mode now rather than on first use (they take a fraction of a second to learn).
	 **/
	void CAssemblerX86::Prepare() const {
		try {
			Tables();
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the number of encodings learned for the mode.
	 *
	 * \return Returns the number of encodings.
	 **/
	size_t CAssemblerX86::Encodings() const {
		try {
			return Tables().vTemplates.size();
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Reads a register name.
	 *
	 * \param _pParser The parser.
	 * \param _wsLower The name, in lower case.
	 * \param _ui32Register Receives the register.
	 * \return Returns true if the name is a register.
	 **/
	bool CAssemblerX86::ReadRegister( CParser &_pParser, const std::wstring &_wsLower, uint32_t &_ui32Register ) const {
		static const std::map<std::wstring, uint32_t> s_mNames = []() {
			std::map<std::wstring, uint32_t> mRet;
			for ( uint32_t I = 0; I < CDisasmX86::MX_R_TOTAL; ++I ) {
				const std::wstring wsName = Lower( CDisasmX86Formatter::RegisterName( I, MX_DCA_LOWER ) );
				if ( wsName.empty() || wsName.find( L'(' ) != std::wstring::npos ) { continue; }
				mRet.emplace( wsName, I );
			}
			for ( uint32_t I = 0; I < 8; ++I ) {
				std::wstring wsSt = { L's', L't', wchar_t( L'0' + I ) };
				mRet.emplace( wsSt, uint32_t( CDisasmX86::MX_R_ST0 ) + I );
			}
			return mRet;
		}();
		const std::wstring wsSt = { L's', L't' };
		if ( _wsLower == wsSt ) {
			const size_t sSave = _pParser.Pos();
			if ( _pParser.Take( L'(' ) ) {
				const wchar_t wcD = _pParser.Peek();
				if ( wcD >= L'0' && wcD <= L'7' ) {
					_pParser.SetPos( _pParser.Pos() + 1 );
					if ( _pParser.Take( L')' ) ) {
						_ui32Register = uint32_t( CDisasmX86::MX_R_ST0 ) + uint32_t( wcD - L'0' );
						return true;
					}
				}
				_pParser.SetPos( sSave );
			}
			_ui32Register = CDisasmX86::MX_R_ST0;
			return true;
		}
		auto aIt = s_mNames.find( _wsLower );
		if ( aIt == s_mNames.end() ) { return false; }
		_ui32Register = aIt->second;
		return true;
	}

	/**
	 * Gets the encodings of the mode, learning them on first use.
	 *
	 * \return Returns the tables.
	 **/
	const CAssemblerX86::MX_TABLES & CAssemblerX86::Tables() const {
		static MX_TABLES s_tTables[3];
		static std::once_flag s_ofFlags[3];
		const uint32_t ui32Index = m_ui32Architecture == MX_DA_X86_16 ? 0 : (m_ui32Architecture == MX_DA_X86_32 ? 1 : 2);
		std::call_once( s_ofFlags[ui32Index], [&]() { Learn( m_ui32Architecture, s_tTables[ui32Index] ); } );
		return s_tTables[ui32Index];
	}

	/**
	 * Learns the encodings of a mode from the decoder.
	 *
	 * \param _ui32Architecture The mode.
	 * \param _tTables Receives the encodings.
	 **/
	void CAssemblerX86::Learn( uint32_t _ui32Architecture, MX_TABLES &_tTables ) {
		MX_TABLES tNew;
		tNew.vTemplates.reserve( 60000 );
		CDisasmX86 dxDecoder( _ui32Architecture );
		MX_DIS_DECODE_OPTIONS ddoDecode;
		ddoDecode.ui32Accept = MX_DAC_ALL;
		ddoDecode.ui8Level = MX_DDL_INFO;
		dxDecoder.SetOptions( ddoDecode );
		const bool b64 = _ui32Architecture == MX_DA_X86_64;
		for ( uint8_t ui8Map = 0; ui8Map < 4; ++ui8Map ) {
			for ( uint8_t ui8Pfx = 0; ui8Pfx < MX_PS_TOTAL; ++ui8Pfx ) {
				if ( ui8Map != 0 && (ui8Pfx == MX_PS_67 || ui8Pfx == MX_PS_66_67) ) { continue; }
				for ( uint8_t ui8W = 0; ui8W < (b64 ? 2 : 1); ++ui8W ) {
					uint32_t ui32Skip = 0;
					for ( uint32_t ui32Op = 0; ui32Op < 256; ++ui32Op ) {
						if ( ui32Skip ) {
							--ui32Skip;
							continue;
						}
						const uint8_t ui8Op = uint8_t( ui32Op );
						if ( ui8Map == 0 ) {
							if ( ui8Op == 0x0F || ui8Op == 0x26 || ui8Op == 0x2E || ui8Op == 0x36 || ui8Op == 0x3E || ui8Op == 0x64 || ui8Op == 0x65 ||
								ui8Op == 0x66 || ui8Op == 0x67 || ui8Op == 0xF0 || ui8Op == 0xF2 || ui8Op == 0xF3 ) { continue; }
							if ( b64 && ((ui8Op >= 0x40 && ui8Op <= 0x4F) || ui8Op == 0xC4 || ui8Op == 0xC5 || ui8Op == 0x62 || ui8Op == 0xD5) ) { continue; }
						}
						if ( ui8Map == 1 && (ui8Op == 0x38 || ui8Op == 0x3A) ) { continue; }
						MX_TEMPLATE tBase;
						tBase.ui8Kind = MX_TK_LEGACY;
						tBase.ui8Prefixes = ui8Pfx;
						tBase.ui8Map = ui8Map;
						tBase.ui8Opcode = ui8Op;
						tBase.ui8W = ui8W;
						bool bOpReg = false;
						LearnOpcode( dxDecoder, tBase, tNew, bOpReg );
						if ( bOpReg ) { ui32Skip = 7; }
					}
				}
			}
		}
		{
			for ( uint8_t ui8Kind = MX_TK_VEX; ui8Kind <= MX_TK_EVEX; ++ui8Kind ) {
				static const uint8_t ui8VexMaps[] = { 1, 2, 3 };
				static const uint8_t ui8XopMaps[] = { 8, 9, 10 };
				static const uint8_t ui8EvexMaps[] = { 1, 2, 3, 5, 6 };
				const uint8_t * pui8Maps = ui8Kind == MX_TK_VEX ? ui8VexMaps : (ui8Kind == MX_TK_XOP ? ui8XopMaps : ui8EvexMaps);
				const size_t sMaps = ui8Kind == MX_TK_EVEX ? 5 : 3;
				const uint8_t ui8Ls = ui8Kind == MX_TK_EVEX ? 3 : 2;
				const uint8_t ui8Pps = ui8Kind == MX_TK_XOP ? 1 : 4;
				for ( size_t M = 0; M < sMaps; ++M ) {
					for ( uint8_t ui8Pp = 0; ui8Pp < ui8Pps; ++ui8Pp ) {
						for ( uint8_t ui8L = 0; ui8L < ui8Ls; ++ui8L ) {
							for ( uint8_t ui8W = 0; ui8W < 2; ++ui8W ) {
								for ( uint32_t ui32Op = 0; ui32Op < 256; ++ui32Op ) {
									MX_TEMPLATE tBase;
									tBase.ui8Kind = ui8Kind;
									tBase.ui8Map = pui8Maps[M];
									tBase.ui8Opcode = uint8_t( ui32Op );
									tBase.ui8W = ui8W;
									tBase.ui8L = ui8L;
									tBase.ui8Pp = ui8Pp;
									bool bOpReg = false;
									LearnOpcode( dxDecoder, tBase, tNew, bOpReg );
								}
							}
						}
					}
				}
			}
		}
		_tTables = std::move( tNew );
	}

	/**
	 * Learns the encodings of one opcode.
	 *
	 * \param _dxDecoder The decoder.
	 * \param _tBase The opening (kind, prefixes, map, opcode, W, L, pp).
	 * \param _tTables Receives the encodings.
	 * \param _bOpReg Set to true if the opcode and the next 7 hold one instruction with a register in the low 3 bits.
	 **/
	void CAssemblerX86::LearnOpcode( const CDisasmX86 &_dxDecoder, const MX_TEMPLATE &_tBase, MX_TABLES &_tTables, bool &_bOpReg ) {
		_bOpReg = false;
		const uint32_t ui32Arch = _dxDecoder.Architecture();
		const bool b16 = ui32Arch == MX_DA_X86_16;
		if ( _tBase.ui8Kind == MX_TK_LEGACY && _tBase.ui8Map == 1 && _tBase.ui8Opcode == 0x0F ) {
			for ( uint32_t S = 0; S < 256; ++S ) {
				for ( uint8_t ui8Form = MX_F_REG; ui8Form <= MX_F_MEM; ++ui8Form ) {
					MX_TEMPLATE tNow = _tBase;
					tNow.ui8Form = ui8Form;
					tNow.bSuffix = true;
					tNow.ui8Suffix = uint8_t( S );
					MX_DIS_INSTRUCTION diProbe;
					if ( FindSlots( _dxDecoder, tNow, 6, 7, diProbe ) ) { AddTemplate( _dxDecoder, tNow, diProbe, _tTables ); }
				}
			}
			return;
		}
		MX_TEMPLATE tOpen = _tBase;
		tOpen.ui8Form = MX_F_NONE;
		tOpen.ui8Tail = 0;
		MX_FIELDS fNone;
		uint8_t ui8Open[32];
		uint8_t ui8TailPos = 0;
		const uint8_t ui8OpenLen = Encode( ui32Arch, tOpen, fNone, ui8Open, ui8TailPos );
		if ( !ui8OpenLen ) { return; }
		auto fRaw = [&]( uint8_t _ui8ModRm, MX_DIS_INSTRUCTION &_diOut ) {
			uint8_t ui8Bytes[32];
			std::memcpy( ui8Bytes, ui8Open, ui8OpenLen );
			ui8Bytes[ui8OpenLen] = _ui8ModRm;
			std::memcpy( ui8Bytes + ui8OpenLen + 1, g_ui8TailA, sizeof( g_ui8TailA ) );
			return ProbeDecode( _dxDecoder, ui8Bytes, uint8_t( ui8OpenLen + 1 + sizeof( g_ui8TailA ) ), _diOut );
		};
		bool bModRm = false, bAny = false;
		for ( uint8_t R = 0; R < 8; ++R ) {
			MX_DIS_INSTRUCTION diA, diB, diC;
			const bool bA = fRaw( uint8_t( 0xC0 | (R << 3) | 1 ), diA );
			const bool bB = fRaw( uint8_t( (R << 3) | (b16 ? 6 : 5) ), diB );
			const bool bC = fRaw( uint8_t( (R << 3) | (b16 ? 4 : 0) ), diC );
			MX_DIS_INSTRUCTION diD;
			const bool bD = !b16 && fRaw( uint8_t( (R << 3) | 4 ), diD );
			bAny = bAny || bA || bB || bC || bD;
			if ( !bA && !bB && !bC && bD ) {
				bModRm = true;
				break;
			}
			if ( bA && bB && bC && diA.ui8Size == diB.ui8Size && diA.ui8Size == diC.ui8Size && diA.ui32Mnemonic == diB.ui32Mnemonic && diA.ui32Mnemonic == diC.ui32Mnemonic ) {
				bool bSameRegs = diA.ui8OperandCount == diB.ui8OperandCount && diA.ui8OperandCount == diC.ui8OperandCount;
				for ( uint8_t I = 0; I < diA.ui8OperandCount && bSameRegs; ++I ) {
					bSameRegs = diA.oOperands[I].rRegister.ui32Id == diB.oOperands[I].rRegister.ui32Id && diA.oOperands[I].rRegister.ui32Id == diC.oOperands[I].rRegister.ui32Id &&
						diA.oOperands[I].mMemory.rBase.ui32Id == diB.oOperands[I].mMemory.rBase.ui32Id && diA.oOperands[I].mMemory.rBase.ui32Id == diC.oOperands[I].mMemory.rBase.ui32Id;
				}
				if ( !bSameRegs ) {
					bModRm = true;
					break;
				}
				if ( R == 0 ) { break; }
				continue;
			}
			if ( bA || bB || bC ) {
				bModRm = true;
				break;
			}
		}
		if ( !bAny ) { return; }
		if ( !bModRm ) {
			MX_TEMPLATE tNone = _tBase;
			tNone.ui8Form = MX_F_NONE;
			bool bFirstCovered = false;
			if ( _tBase.ui8Kind == MX_TK_LEGACY && (_tBase.ui8Opcode & 7) == 0 && _tBase.ui8Opcode <= 0xF8 ) {
				MX_DIS_INSTRUCTION diK[8];
				bool bValid[8];
				for ( uint8_t K = 0; K < 8; ++K ) {
					MX_TEMPLATE tK = tNone;
					tK.ui8Opcode = uint8_t( _tBase.ui8Opcode + K );
					uint8_t ui8Bytes[32], ui8Pos = 0;
					MX_FIELDS fK;
					std::memcpy( fK.ui8Tail, g_ui8TailA, sizeof( g_ui8TailA ) );
					tK.ui8Tail = MX_L_TAIL;
					const uint8_t ui8Len = Encode( ui32Arch, tK, fK, ui8Bytes, ui8Pos );
					bValid[K] = ui8Len && ProbeDecode( _dxDecoder, ui8Bytes, ui8Len, diK[K] );
				}
				bool bGroup = bValid[1];
				int32_t i32Slot = -1;
				if ( bGroup ) {
					for ( uint8_t J = 0; J < diK[1].ui8ExplicitOperands && J < MX_L_OPERANDS; ++J ) {
						bool bTracks = true;
						for ( uint8_t K = 1; K < 8 && bTracks; ++K ) {
							uint8_t ui8Num = 0;
							bool bNeed = false, bNo = false;
							bTracks = bValid[K] && diK[K].ui32Mnemonic == diK[1].ui32Mnemonic && diK[K].ui8ExplicitOperands == diK[1].ui8ExplicitOperands &&
								diK[K].oOperands[J].ui8Kind == MX_DOK_REGISTER && RegisterNumber( diK[K].oOperands[J].rRegister.ui32Id, ui8Num, bNeed, bNo ) && (ui8Num & 7) == K;
						}
						if ( bTracks ) {
							i32Slot = J;
							break;
						}
					}
				}
				if ( i32Slot >= 0 ) {
					MX_TEMPLATE tGroup = tNone;
					tGroup.ui8Opcode = uint8_t( _tBase.ui8Opcode + 1 );
					MX_DIS_INSTRUCTION diProbe;
					if ( FindSlots( _dxDecoder, tGroup, 0, 0, diProbe ) && !Redundant( _dxDecoder, tGroup, diProbe ) ) {
						tGroup.ui8Opcode = _tBase.ui8Opcode;
						tGroup.sSlots[i32Slot].ui8Kind = MX_SK_OPREG;
						AddTemplate( _dxDecoder, tGroup, diProbe, _tTables );
						_bOpReg = true;
						bFirstCovered = bValid[0] && diK[0].ui32Mnemonic == diK[1].ui32Mnemonic;
					}
				}
			}
			if ( !bFirstCovered ) {
				MX_DIS_INSTRUCTION diProbe;
				if ( FindSlots( _dxDecoder, tNone, 0, 0, diProbe ) ) { AddTemplate( _dxDecoder, tNone, diProbe, _tTables ); }
			}
			return;
		}
		const uint8_t ui8RegCount = (_tBase.ui8Kind == MX_TK_LEGACY && _tBase.ui8Map == 0 && _tBase.ui8Opcode == 0x8F) ? 1 : 8;
		for ( uint8_t ui8Form = MX_F_REG; ui8Form <= MX_F_MEM; ++ui8Form ) {
			MX_TEMPLATE tFree = _tBase;
			tFree.ui8Form = ui8Form;
			MX_DIS_INSTRUCTION diFree;
			bool bFree = false;
			{
				MX_DIS_INSTRUCTION diR[8];
				bool bAll = true;
				for ( uint8_t R = 0; R < 8 && bAll; ++R ) {
					if ( ui8RegCount != 8 ) {
						bAll = false;
						break;
					}
					MX_TEMPLATE tR = tFree;
					tR.ui8Reg = R;
					bAll = FindSlots( _dxDecoder, tR, R, R, diR[R] ) && diR[R].ui32Mnemonic == diR[0].ui32Mnemonic && diR[R].ui8ExplicitOperands == diR[0].ui8ExplicitOperands;
				}
				if ( bAll ) {
					bFree = FindSlots( _dxDecoder, tFree, 6, 7, diFree );
					if ( bFree ) {
						bool bHasReg = false;
						for ( uint8_t J = 0; J < tFree.ui8Operands; ++J ) { bHasReg = bHasReg || tFree.sSlots[J].ui8Kind == MX_SK_REG; }
						bFree = bHasReg;
					}
				}
			}
			if ( bFree ) {
				AddTemplate( _dxDecoder, tFree, diFree, _tTables );
				continue;
			}
			for ( uint8_t R = 0; R < ui8RegCount; ++R ) {
				MX_TEMPLATE tR = tFree;
				tR.ui8Reg = R;
				MX_DIS_INSTRUCTION diProbe;
				if ( FindSlots( _dxDecoder, tR, R, R, diProbe ) ) {
					AddTemplate( _dxDecoder, tR, diProbe, _tTables );
					continue;
				}
				if ( ui8Form != MX_F_REG ) { continue; }
				for ( uint8_t M = 0; M < 8; ++M ) {
					MX_TEMPLATE tRm = tR;
					tRm.ui8Rm = M;
					if ( FindSlots( _dxDecoder, tRm, R, R, diProbe ) ) { AddTemplate( _dxDecoder, tRm, diProbe, _tTables ); }
				}
			}
		}
	}

	/**
	 * Finds the slots of a template from two decodings with different test values.
	 *
	 * \param _dxDecoder The decoder.
	 * \param _tTemplate The template (receives the slots).
	 * \param _ui8RegA The ModRM.reg of the first decoding.
	 * \param _ui8RegB The ModRM.reg of the second decoding.
	 * \param _diA Receives the first decoding.
	 * \return Returns true if every explicit operand was placed.
	 **/
	bool CAssemblerX86::FindSlots( const CDisasmX86 &_dxDecoder, MX_TEMPLATE &_tTemplate, uint8_t _ui8RegA, uint8_t _ui8RegB, MX_DIS_INSTRUCTION &_diA ) {
		const uint32_t ui32Arch = _dxDecoder.Architecture();
		const bool b16 = ui32Arch == MX_DA_X86_16;
		const bool bVex = _tTemplate.ui8Kind != MX_TK_LEGACY;
		MX_TEMPLATE tProbe = _tTemplate;
		tProbe.ui8Tail = MX_L_TAIL;
		MX_DIS_INSTRUCTION diB;
		uint8_t ui8LenA = 0, ui8LenB = 0, ui8PosA = 0, ui8PosB = 0;
		bool bVvvv = false;
		bool bVsib = false;
		bool bOk = false;
		for ( uint32_t ui32Try = 0; ui32Try < 4; ++ui32Try ) {
			const bool bUseVvvv = bVex && (ui32Try & 1) == 0;
			const bool bSibProbe = (ui32Try & 2) != 0;
			if ( bSibProbe && (_tTemplate.ui8Form != MX_F_MEM || b16) ) { break; }
			if ( !bVex && (ui32Try & 1) ) { continue; }
			MX_FIELDS fA, fB;
			fA.ui8Reg = _ui8RegA;
			fB.ui8Reg = _ui8RegB;
			fA.ui8Rm = 1;
			fB.ui8Rm = 3;
			fA.ui8Vvvv = bUseVvvv ? 2 : 0;
			fB.ui8Vvvv = bUseVvvv ? 5 : 0;
			std::memcpy( fA.ui8Tail, g_ui8TailA, sizeof( g_ui8TailA ) );
			std::memcpy( fB.ui8Tail, g_ui8TailB, sizeof( g_ui8TailB ) );
			if ( _tTemplate.ui8Form == MX_F_MEM ) {
				MX_MEM_ENCODING meMem;
				meMem.ui8Mod = 0;
				if ( bSibProbe ) {
					meMem.ui8Rm = 4;
					meMem.bSib = true;
					meMem.ui8Sib = uint8_t( (1 << 3) | 0 );
					meMem.ui8Index = 1;
				}
				else { meMem.ui8Rm = b16 ? 4 : 0; }
				fA.meMem = meMem;
				fB.meMem = meMem;
			}
			uint8_t ui8BytesA[32], ui8BytesB[32];
			ui8LenA = Encode( ui32Arch, tProbe, fA, ui8BytesA, ui8PosA );
			ui8LenB = Encode( ui32Arch, tProbe, fB, ui8BytesB, ui8PosB );
			if ( !ui8LenA || !ui8LenB ) { continue; }
			if ( !ProbeDecode( _dxDecoder, ui8BytesA, ui8LenA, _diA ) || !ProbeDecode( _dxDecoder, ui8BytesB, ui8LenB, diB ) ) { continue; }
			if ( _diA.ui32Mnemonic != diB.ui32Mnemonic || _diA.ui8ExplicitOperands != diB.ui8ExplicitOperands || _diA.ui8Size != diB.ui8Size ) { continue; }
			if ( _diA.ui8Size < ui8PosA || uint32_t( _diA.ui8Size - ui8PosA ) > uint32_t( MX_L_TAIL ) ) { continue; }
			if ( _tTemplate.ui8Form == MX_F_MEM ) {
				bool bFound = false;
				for ( uint8_t I = 0; I < _diA.ui8ExplicitOperands; ++I ) {
					const MX_DIS_OPERAND & doOp = _diA.oOperands[I];
					if ( doOp.ui8Kind == MX_DOK_MEMORY && (doOp.mMemory.rBase.ui32Id != MX_DV_NO_REGISTER || doOp.mMemory.rIndex.ui32Id != MX_DV_NO_REGISTER) &&
						!(doOp.ui32Flags & (MX_DOF_STRING_SOURCE | MX_DOF_STRING_DESTINATION)) ) {
						bFound = true;
						if ( bSibProbe ) {
							bVsib = doOp.mMemory.rIndex.ui32Id >= CDisasmX86::MX_R_XMM0 && doOp.mMemory.rIndex.ui32Id < CDisasmX86::MX_R_K0;
							if ( !bVsib ) { bFound = false; }
						}
					}
				}
				if ( !bFound ) { continue; }
			}
			bVvvv = bUseVvvv;
			bOk = true;
			break;
		}
		if ( !bOk || _diA.ui8ExplicitOperands > MX_L_OPERANDS ) { return false; }
		_tTemplate.ui8Tail = uint8_t( _diA.ui8Size - ui8PosA );
		_tTemplate.bVsib = bVsib;
		_tTemplate.ui8Operands = _diA.ui8ExplicitOperands;
		const uint8_t ui8TailSize = _tTemplate.ui8Tail;
		auto fTailValue = []( const uint8_t * _pui8Tail, uint8_t _ui8Off, uint8_t _ui8Size ) {
			uint64_t ui64V = 0;
			for ( uint8_t I = 0; I < _ui8Size; ++I ) { ui64V |= uint64_t( _pui8Tail[_ui8Off+I] ) << (I * 8); }
			return ui64V;
		};
		auto fFindValue = [&]( uint64_t _ui64A, uint64_t _ui64B, uint8_t _ui8Size, uint8_t &_ui8Off ) {
			for ( uint8_t K = 0; K + _ui8Size <= ui8TailSize; ++K ) {
				if ( _tTemplate.bSuffix && K == 0 ) { continue; }
				if ( fTailValue( g_ui8TailA, K, _ui8Size ) == (_ui64A & Mask( _ui8Size * 8U )) && fTailValue( g_ui8TailB, K, _ui8Size ) == (_ui64B & Mask( _ui8Size * 8U )) ) {
					_ui8Off = K;
					return true;
				}
			}
			return false;
		};
		for ( uint8_t I = 0; I < _tTemplate.ui8Operands; ++I ) {
			const MX_DIS_OPERAND & doA = _diA.oOperands[I];
			const MX_DIS_OPERAND & doB = diB.oOperands[I];
			MX_SLOT & sSlot = _tTemplate.sSlots[I];
			sSlot = MX_SLOT();
			if ( doA.ui8Kind != doB.ui8Kind ) { return false; }
			switch ( doA.ui8Kind ) {
				case MX_DOK_REGISTER : {
					sSlot.ui8Class = RegisterGroup( doA.rRegister.ui32Id );
					sSlot.ui16Bits = doA.rRegister.ui16SizeBits;
					if ( doA.rRegister.ui32Id == doB.rRegister.ui32Id ) {
						sSlot.ui8Kind = MX_SK_FIXED;
						break;
					}
					uint8_t ui8NumA = 0, ui8NumB = 0;
					bool bNeed = false, bNo = false;
					if ( !RegisterNumber( doA.rRegister.ui32Id, ui8NumA, bNeed, bNo ) || !RegisterNumber( doB.rRegister.ui32Id, ui8NumB, bNeed, bNo ) ) { return false; }
					if ( _tTemplate.ui8Reg == 0xFF && _tTemplate.ui8Form != MX_F_NONE && ui8NumA == _ui8RegA && ui8NumB == _ui8RegB && _ui8RegA != _ui8RegB ) {
						sSlot.ui8Kind = MX_SK_REG;
						break;
					}
					if ( _tTemplate.ui8Form == MX_F_REG && _tTemplate.ui8Rm == 0xFF && ui8NumA == 1 && ui8NumB == 3 ) {
						sSlot.ui8Kind = MX_SK_RM;
						break;
					}
					if ( bVvvv && ui8NumA == 2 && ui8NumB == 5 ) {
						sSlot.ui8Kind = MX_SK_VVVV;
						break;
					}
					bool bIs4 = false;
					for ( uint8_t K = 0; K < ui8TailSize && !bIs4; ++K ) {
						if ( ui8NumA == (g_ui8TailA[K] >> 4) && ui8NumB == (g_ui8TailB[K] >> 4) ) {
							sSlot.ui8Kind = MX_SK_IS4;
							sSlot.ui8Offset = K;
							sSlot.ui8Size = 1;
							bIs4 = true;
						}
					}
					if ( !bIs4 ) {
						if ( doA.rRegister.ui32Id == doB.rRegister.ui32Id ) {
							sSlot.ui8Kind = MX_SK_FIXED;
							break;
						}
						return false;
					}
					break;
				}
				case MX_DOK_MEMORY : {
					const bool bRegs = doA.mMemory.rBase.ui32Id != MX_DV_NO_REGISTER || doA.mMemory.rIndex.ui32Id != MX_DV_NO_REGISTER;
					if ( _tTemplate.ui8Form == MX_F_MEM && bRegs && !(doA.ui32Flags & (MX_DOF_STRING_SOURCE | MX_DOF_STRING_DESTINATION)) &&
						doA.mMemory.i64Displacement == 0 ) {
						sSlot.ui8Kind = MX_SK_MEM;
						break;
					}
					if ( _tTemplate.ui8Form == MX_F_NONE && !bRegs && doA.mMemory.ui8DisplacementBytes ) {
						uint8_t ui8Off = 0;
						if ( fFindValue( uint64_t( doA.mMemory.i64Displacement ), uint64_t( doB.mMemory.i64Displacement ), doA.mMemory.ui8DisplacementBytes, ui8Off ) ) {
							sSlot.ui8Kind = MX_SK_MOFFS;
							sSlot.ui8Offset = ui8Off;
							sSlot.ui8Size = doA.mMemory.ui8DisplacementBytes;
							break;
						}
					}
					if ( doA.mMemory.rBase.ui32Id == doB.mMemory.rBase.ui32Id && doA.mMemory.rIndex.ui32Id == doB.mMemory.rIndex.ui32Id &&
						doA.mMemory.i64Displacement == doB.mMemory.i64Displacement ) {
						sSlot.ui8Kind = MX_SK_FIXED;
						break;
					}
					return false;
				}
				case MX_DOK_ADDRESS : {
					uint8_t ui8Size = doA.ui8ValueBytes;
					if ( !ui8Size || ui8Size > 4 ) { return false; }
					const uint64_t ui64Next = g_ui64ProbeAddress + _diA.ui8Size;
					uint8_t ui8Off = 0;
					if ( !fFindValue( doA.ui64Value - ui64Next, doB.ui64Value - ui64Next, ui8Size, ui8Off ) ) { return false; }
					sSlot.ui8Kind = MX_SK_REL;
					sSlot.ui8Offset = ui8Off;
					sSlot.ui8Size = ui8Size;
					break;
				}
				case MX_DOK_FAR_ADDRESS : {
					const uint8_t ui8Size = uint8_t( (doA.ui32SizeBits > 16) ? (doA.ui32SizeBits - 16) / 8 : 2 );
					uint8_t ui8Off = 0;
					if ( !fFindValue( doA.ui64Value, doB.ui64Value, ui8Size, ui8Off ) ) { return false; }
					if ( ui8Off + ui8Size + 2 > ui8TailSize ) { return false; }
					if ( fTailValue( g_ui8TailA, uint8_t( ui8Off + ui8Size ), 2 ) != (doA.ui64Selector & 0xFFFF) ) { return false; }
					sSlot.ui8Kind = MX_SK_FAR;
					sSlot.ui8Offset = ui8Off;
					sSlot.ui8Size = ui8Size;
					break;
				}
				case MX_DOK_ROUNDING : { return false; }
				default : {
					if ( doA.ui8ValueBytes ) {
						uint8_t ui8Off = 0;
						if ( fFindValue( doA.ui64Value, doB.ui64Value, doA.ui8ValueBytes, ui8Off ) ) {
							sSlot.ui8Kind = MX_SK_IMM;
							sSlot.ui8Offset = ui8Off;
							sSlot.ui8Size = doA.ui8ValueBytes;
							break;
						}
						bool bMasked = false;
						for ( uint64_t ui64Mask : { 0x1FULL, 0x3FULL, 0x0FULL, 0x07ULL, 0x03ULL } ) {
							for ( uint8_t K = 0; K < ui8TailSize && !bMasked; ++K ) {
								if ( doA.ui8ValueBytes == 1 && (g_ui8TailA[K] & ui64Mask) == doA.ui64Value && (g_ui8TailB[K] & ui64Mask) == doB.ui64Value ) {
									sSlot.ui8Kind = MX_SK_IMM;
									sSlot.ui8Offset = K;
									sSlot.ui8Size = 1;
									bMasked = true;
								}
							}
							if ( bMasked ) { break; }
						}
						if ( bMasked ) { break; }
						return false;
					}
					if ( doA.ui64Value == doB.ui64Value && doA.ui64Selector == doB.ui64Selector ) {
						sSlot.ui8Kind = MX_SK_FIXED;
						break;
					}
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * Adds a template to the tables under its names.
	 *
	 * \param _dxDecoder The decoder.
	 * \param _tTemplate The template.
	 * \param _diProbe A decoding of the template.
	 * \param _tTables The tables.
	 **/
	void CAssemblerX86::AddTemplate( const CDisasmX86 &_dxDecoder, MX_TEMPLATE &_tTemplate, const MX_DIS_INSTRUCTION &_diProbe, MX_TABLES &_tTables ) {
		if ( Redundant( _dxDecoder, _tTemplate, _diProbe ) ) { return; }
		std::vector<std::wstring> vNames;
		std::vector<uint8_t> vShown, vShownLong;
		Names( _diProbe, vNames, &vShown, nullptr, nullptr, &vShownLong );
		if ( vNames.empty() ) { return; }
		_tTemplate.ui8ShownCount = 0;
		for ( uint8_t ui8Idx : vShown ) {
			if ( _tTemplate.ui8ShownCount < MX_L_OPERANDS ) { _tTemplate.ui8Shown[_tTemplate.ui8ShownCount++] = ui8Idx; }
		}
		_tTemplate.ui8ShownLongCount = 0;
		for ( uint8_t ui8Idx : vShownLong ) {
			if ( _tTemplate.ui8ShownLongCount < MX_L_OPERANDS ) { _tTemplate.ui8ShownLong[_tTemplate.ui8ShownLongCount++] = ui8Idx; }
		}
		_tTemplate.ui16Mnemonic = uint16_t( _diProbe.ui32Mnemonic );
		const uint32_t ui32Index = uint32_t( _tTables.vTemplates.size() );
		_tTables.vTemplates.push_back( _tTemplate );
		for ( const auto & wsName : vNames ) {
			auto & vList = _tTables.mByName[wsName];
			MX_ENTRY eEntry;
			eEntry.ui32Template = ui32Index;
			vList.push_back( eEntry );
		}
		if ( !_tTemplate.ui8Operands ) { return; }
		const uint8_t ui8Last = uint8_t( _tTemplate.ui8Operands - 1 );
		const MX_SLOT & sLast = _tTemplate.sSlots[ui8Last];
		if ( sLast.ui8Kind != MX_SK_IMM || sLast.ui8Size != 1 ) { return; }
		const uint32_t ui32Arch = _dxDecoder.Architecture();
		auto fHidden = [&]( uint32_t _ui32Value, std::wstring &_wsName ) {
			MX_FIELDS fV;
			ProbeFields( ui32Arch, _tTemplate, fV );
			fV.ui8Tail[sLast.ui8Offset] = uint8_t( _ui32Value );
			uint8_t ui8Bytes[32], ui8Pos = 0;
			const uint8_t ui8Len = Encode( ui32Arch, _tTemplate, fV, ui8Bytes, ui8Pos );
			MX_DIS_INSTRUCTION diV;
			if ( !ui8Len || !ProbeDecode( _dxDecoder, ui8Bytes, ui8Len, diV ) || diV.ui8Size != ui8Len ) { return false; }
			std::vector<std::wstring> vVNames;
			std::vector<uint8_t> vVShown;
			Names( diV, vVNames, &vVShown, nullptr, nullptr );
			if ( vVNames.empty() ) { return false; }
			for ( uint8_t ui8Idx : vVShown ) {
				if ( ui8Idx == ui8Last ) { return false; }
			}
			_wsName = vVNames[0];
			return true;
		};
		std::wstring wsName;
		if ( !fHidden( 0, wsName ) && !fHidden( 10, wsName ) ) { return; }
		for ( uint32_t V = 0; V < 256; ++V ) {
			if ( !fHidden( V, wsName ) ) { continue; }
			MX_ENTRY eEntry;
			eEntry.ui32Template = ui32Index;
			eEntry.i16Immediate = int16_t( V );
			_tTables.mByName[wsName].push_back( eEntry );
		}
	}

	/**
	 * Fills fields with the test values learning uses.
	 *
	 * \param _ui32Architecture The mode.
	 * \param _tTemplate The template.
	 * \param _fFields Receives the fields.
	 **/
	void CAssemblerX86::ProbeFields( uint32_t _ui32Architecture, const MX_TEMPLATE &_tTemplate, MX_FIELDS &_fFields ) {
		_fFields = MX_FIELDS();
		_fFields.ui8Reg = 6;
		_fFields.ui8Rm = 1;
		std::memcpy( _fFields.ui8Tail, g_ui8TailA, sizeof( g_ui8TailA ) );
		if ( _tTemplate.ui8Form == MX_F_MEM ) {
			_fFields.meMem.ui8Mod = 0;
			_fFields.meMem.ui8Rm = (_ui32Architecture == MX_DA_X86_16) ? 4 : 0;
			if ( _tTemplate.bVsib ) {
				_fFields.meMem.ui8Rm = 4;
				_fFields.meMem.bSib = true;
				_fFields.meMem.ui8Sib = uint8_t( 1 << 3 );
				_fFields.meMem.ui8Index = 1;
			}
		}
		for ( uint8_t J = 0; J < _tTemplate.ui8Operands; ++J ) {
			if ( _tTemplate.sSlots[J].ui8Kind == MX_SK_VVVV ) { _fFields.ui8Vvvv = 2; }
		}
	}

	/**
	 * Determines whether a legacy template's 66, F2, F3, or REX.W prefix changes nothing, or is a REP-style prefix the line writes
	 *	itself.
	 *
	 * \param _dxDecoder The decoder.
	 * \param _tTemplate The template.
	 * \param _diProbe A decoding of the template.
	 * \return Returns true if the template should not be kept.
	 **/
	bool CAssemblerX86::Redundant( const CDisasmX86 &_dxDecoder, const MX_TEMPLATE &_tTemplate, const MX_DIS_INSTRUCTION &_diProbe ) {
		if ( _tTemplate.ui8Kind != MX_TK_LEGACY ) { return false; }
		bool bHas66 = false;
		for ( uint8_t I = 0; I < _diProbe.ui8PrefixCount && I < MX_DL_MAX_PREFIXES; ++I ) {
			const MX_DIS_PREFIX & dpPfx = _diProbe.pPrefixes[I];
			if ( (dpPfx.ui32Value == 0xF2 || dpPfx.ui32Value == 0xF3) && dpPfx.ui8Kind != MX_DPK_MANDATORY ) { return true; }
			if ( dpPfx.ui32Value == 0x66 && dpPfx.ui8Kind != MX_DPK_MANDATORY ) { bHas66 = true; }
		}
		const uint32_t ui32Arch = _dxDecoder.Architecture();
		std::vector<std::wstring> vNames;
		Names( _diProbe, vNames, nullptr, nullptr, nullptr );
		auto fSame = [&]( const MX_TEMPLATE &_tOther ) {
			MX_FIELDS fFields;
			ProbeFields( ui32Arch, _tOther, fFields );
			MX_TEMPLATE tCopy = _tOther;
			tCopy.ui8Tail = MX_L_TAIL;
			uint8_t ui8Bytes[32], ui8Pos = 0;
			const uint8_t ui8Len = Encode( ui32Arch, tCopy, fFields, ui8Bytes, ui8Pos );
			MX_DIS_INSTRUCTION diOther;
			if ( !ui8Len || !ProbeDecode( _dxDecoder, ui8Bytes, ui8Len, diOther ) ) { return false; }
			if ( diOther.ui32Mnemonic != _diProbe.ui32Mnemonic || diOther.ui8ExplicitOperands != _diProbe.ui8ExplicitOperands ) { return false; }
			std::vector<std::wstring> vOther;
			Names( diOther, vOther, nullptr, nullptr, nullptr );
			if ( vOther != vNames ) { return false; }
			for ( uint8_t I = 0; I < _diProbe.ui8ExplicitOperands; ++I ) {
				const MX_DIS_OPERAND & doA = _diProbe.oOperands[I];
				const MX_DIS_OPERAND & doB = diOther.oOperands[I];
				if ( doA.ui8Kind != doB.ui8Kind || doA.ui32SizeBits != doB.ui32SizeBits || doA.rRegister.ui32Id != doB.rRegister.ui32Id || doA.ui8ValueBytes != doB.ui8ValueBytes ||
					doA.mMemory.rBase.ui32Id != doB.mMemory.rBase.ui32Id || doA.mMemory.rIndex.ui32Id != doB.mMemory.rIndex.ui32Id ) { return false; }
			}
			return true;
		};
		if ( _tTemplate.ui8Prefixes == MX_PS_67 || _tTemplate.ui8Prefixes == MX_PS_66_67 ) {
			MX_TEMPLATE tNo67 = _tTemplate;
			tNo67.ui8Prefixes = (_tTemplate.ui8Prefixes == MX_PS_67) ? uint8_t( MX_PS_NONE ) : uint8_t( MX_PS_66 );
			if ( fSame( tNo67 ) ) { return true; }
		}
		if ( bHas66 ) {
			MX_TEMPLATE tNo66 = _tTemplate;
			switch ( _tTemplate.ui8Prefixes ) {
				case MX_PS_66 : { tNo66.ui8Prefixes = MX_PS_NONE; break; }
				case MX_PS_66_F2 : { tNo66.ui8Prefixes = MX_PS_F2; break; }
				case MX_PS_66_F3 : { tNo66.ui8Prefixes = MX_PS_F3; break; }
				case MX_PS_66_67 : { tNo66.ui8Prefixes = MX_PS_67; break; }
				default : {}
			}
			if ( fSame( tNo66 ) ) { return true; }
		}
		if ( _tTemplate.ui8W ) {
			MX_TEMPLATE tNoW = _tTemplate;
			tNoW.ui8W = 0;
			if ( fSame( tNoW ) ) { return true; }
		}
		return false;
	}

	/**
	 * Encodes a template with field values.
	 *
	 * \param _ui32Architecture The mode.
	 * \param _tTemplate The template.
	 * \param _fFields The fields.
	 * \param _pui8Dst Receives the bytes (at least 32).
	 * \param _ui8TailPos Receives the offset of the tail.
	 * \return Returns the length, or 0 if the fields cannot be encoded.
	 **/
	uint8_t CAssemblerX86::Encode( uint32_t _ui32Architecture, const MX_TEMPLATE &_tTemplate, const MX_FIELDS &_fFields, uint8_t * _pui8Dst, uint8_t &_ui8TailPos ) {
		const bool b64 = _ui32Architecture == MX_DA_X86_64;
		uint8_t ui8N = 0;
		for ( uint8_t I = 0; I < _fFields.ui8PreCount && I < 8; ++I ) { _pui8Dst[ui8N++] = _fFields.ui8Pre[I]; }
		if ( _tTemplate.ui8Kind == MX_TK_LEGACY ) {
			switch ( _tTemplate.ui8Prefixes ) {
				case MX_PS_66 : { _pui8Dst[ui8N++] = 0x66; break; }
				case MX_PS_F3 : { _pui8Dst[ui8N++] = 0xF3; break; }
				case MX_PS_F2 : { _pui8Dst[ui8N++] = 0xF2; break; }
				case MX_PS_66_F3 : {
					_pui8Dst[ui8N++] = 0x66;
					_pui8Dst[ui8N++] = 0xF3;
					break;
				}
				case MX_PS_66_F2 : {
					_pui8Dst[ui8N++] = 0x66;
					_pui8Dst[ui8N++] = 0xF2;
					break;
				}
				case MX_PS_67 : {
					if ( _tTemplate.ui8Form == MX_F_MEM ) { return 0; }
					_pui8Dst[ui8N++] = 0x67;
					break;
				}
				case MX_PS_66_67 : {
					if ( _tTemplate.ui8Form == MX_F_MEM ) { return 0; }
					_pui8Dst[ui8N++] = 0x66;
					_pui8Dst[ui8N++] = 0x67;
					break;
				}
				default : {}
			}
		}
		const bool bMem = _tTemplate.ui8Form == MX_F_MEM;
		if ( bMem && _fFields.meMem.bAddress67 ) { _pui8Dst[ui8N++] = 0x67; }
		const uint8_t ui8RegVal = (_tTemplate.ui8Reg != 0xFF) ? _tTemplate.ui8Reg : _fFields.ui8Reg;
		const uint8_t ui8RmVal = (_tTemplate.ui8Rm != 0xFF) ? _tTemplate.ui8Rm : _fFields.ui8Rm;
		const uint8_t ui8R = (ui8RegVal >> 3) & 1, ui8R2 = (ui8RegVal >> 4) & 1;
		uint8_t ui8X = 0, ui8B = 0, ui8X2 = 0;
		if ( bMem ) {
			ui8B = (_fFields.meMem.ui8Base >> 3) & 1;
			ui8X = (_fFields.meMem.ui8Index >> 3) & 1;
			ui8X2 = (_fFields.meMem.ui8Index >> 4) & 1;
		}
		else if ( _tTemplate.ui8Form == MX_F_REG ) {
			ui8B = (ui8RmVal >> 3) & 1;
			ui8X = (ui8RmVal >> 4) & 1;
		}
		else { ui8B = (_fFields.ui8OpReg >> 3) & 1; }
		const uint8_t ui8Vvvv = _fFields.ui8Vvvv & 0xF, ui8V2 = (_fFields.ui8Vvvv >> 4) & 1;
		if ( _tTemplate.ui8Kind == MX_TK_LEGACY ) {
			if ( ui8R2 || ui8X2 || _fFields.ui8Vvvv || (_tTemplate.ui8Form == MX_F_REG && ui8X) ) { return 0; }
			const uint8_t ui8Rex = uint8_t( 0x40 | (_tTemplate.ui8W << 3) | (ui8R << 2) | (ui8X << 1) | ui8B );
			const bool bNeedRex = ui8Rex != 0x40 || _fFields.bForceRex;
			if ( !b64 ) {
				if ( bNeedRex ) { return 0; }
			}
			else if ( bNeedRex ) {
				if ( _fFields.bNoRex ) { return 0; }
				_pui8Dst[ui8N++] = ui8Rex;
			}
			if ( _tTemplate.ui8Map == 1 ) { _pui8Dst[ui8N++] = 0x0F; }
			else if ( _tTemplate.ui8Map == 2 ) {
				_pui8Dst[ui8N++] = 0x0F;
				_pui8Dst[ui8N++] = 0x38;
			}
			else if ( _tTemplate.ui8Map == 3 ) {
				_pui8Dst[ui8N++] = 0x0F;
				_pui8Dst[ui8N++] = 0x3A;
			}
		}
		else if ( _tTemplate.ui8Kind == MX_TK_VEX || _tTemplate.ui8Kind == MX_TK_XOP ) {
			if ( ui8R2 || ui8X2 || ui8V2 || (_tTemplate.ui8Form == MX_F_REG && ui8X) || _fFields.bForceRex ) { return 0; }
			if ( !b64 && (ui8R || ui8X || ui8B || (ui8Vvvv & 8)) ) { return 0; }
			const uint8_t ui8Vex2 = uint8_t( (((~ui8R) & 1) << 7) | (((~ui8Vvvv) & 0xF) << 3) | ((_tTemplate.ui8L & 1) << 2) | (_tTemplate.ui8Pp & 3) );
			if ( _tTemplate.ui8Kind == MX_TK_VEX && _tTemplate.ui8Map == 1 && _tTemplate.ui8W == 0 && !ui8X && !ui8B && !_fFields.bVex3 ) {
				_pui8Dst[ui8N++] = 0xC5;
				_pui8Dst[ui8N++] = ui8Vex2;
			}
			else {
				_pui8Dst[ui8N++] = (_tTemplate.ui8Kind == MX_TK_VEX) ? 0xC4 : 0x8F;
				_pui8Dst[ui8N++] = uint8_t( (((~ui8R) & 1) << 7) | (((~ui8X) & 1) << 6) | (((~ui8B) & 1) << 5) | (_tTemplate.ui8Map & 0x1F) );
				_pui8Dst[ui8N++] = uint8_t( ((_tTemplate.ui8W & 1) << 7) | (((~ui8Vvvv) & 0xF) << 3) | ((_tTemplate.ui8L & 1) << 2) | (_tTemplate.ui8Pp & 3) );
			}
		}
		else {
			const uint8_t ui8XBit = ui8X;
			const uint8_t ui8VPrime = (bMem && _tTemplate.bVsib) ? ui8X2 : ui8V2;
			if ( bMem && !_tTemplate.bVsib && ui8X2 ) { return 0; }
			if ( bMem && _tTemplate.bVsib && ui8V2 ) { return 0; }
			if ( _fFields.bForceRex ) { return 0; }
			if ( !b64 && (ui8R || ui8XBit || ui8B || ui8R2 || ui8VPrime || (ui8Vvvv & 8)) ) { return 0; }
			const uint8_t ui8Ll = (_fFields.ui8Ll != 0xFF) ? _fFields.ui8Ll : _tTemplate.ui8L;
			_pui8Dst[ui8N++] = 0x62;
			_pui8Dst[ui8N++] = uint8_t( (((~ui8R) & 1) << 7) | (((~ui8XBit) & 1) << 6) | (((~ui8B) & 1) << 5) | (((~ui8R2) & 1) << 4) | (_tTemplate.ui8Map & 7) );
			_pui8Dst[ui8N++] = uint8_t( ((_tTemplate.ui8W & 1) << 7) | (((~ui8Vvvv) & 0xF) << 3) | 0x04 | (_tTemplate.ui8Pp & 3) );
			_pui8Dst[ui8N++] = uint8_t( ((_fFields.bZ ? 1 : 0) << 7) | ((ui8Ll & 3) << 5) | ((_fFields.bB ? 1 : 0) << 4) | (((~ui8VPrime) & 1) << 3) | (_fFields.ui8Aaa & 7) );
		}
		_pui8Dst[ui8N++] = uint8_t( _tTemplate.ui8Opcode | ((_tTemplate.ui8Form == MX_F_NONE) ? (_fFields.ui8OpReg & 7) : 0) );
		if ( _tTemplate.ui8Form == MX_F_REG ) {
			_pui8Dst[ui8N++] = uint8_t( 0xC0 | ((ui8RegVal & 7) << 3) | (ui8RmVal & 7) );
		}
		else if ( bMem ) {
			const MX_MEM_ENCODING & meMem = _fFields.meMem;
			_pui8Dst[ui8N++] = uint8_t( ((meMem.ui8Mod & 3) << 6) | ((ui8RegVal & 7) << 3) | (meMem.ui8Rm & 7) );
			if ( meMem.bSib ) { _pui8Dst[ui8N++] = meMem.ui8Sib; }
			for ( uint8_t I = 0; I < meMem.ui8DispSize && I < 8; ++I ) { _pui8Dst[ui8N++] = meMem.ui8Disp[I]; }
		}
		_ui8TailPos = ui8N;
		for ( uint8_t I = 0; I < _tTemplate.ui8Tail && I < MX_L_TAIL; ++I ) { _pui8Dst[ui8N++] = _fFields.ui8Tail[I]; }
		if ( _tTemplate.bSuffix && _tTemplate.ui8Tail ) { _pui8Dst[_ui8TailPos] = _tTemplate.ui8Suffix; }
		return ui8N;
	}

	/**
	 * Decodes bytes for learning.
	 *
	 * \param _dxDecoder The decoder.
	 * \param _pui8Bytes The bytes.
	 * \param _ui8Size The number of bytes.
	 * \param _diInstruction Receives the instruction.
	 * \return Returns true if the instruction is valid, has no ignored prefixes, and is not only decoded for its length.
	 **/
	bool CAssemblerX86::ProbeDecode( const CDisasmX86 &_dxDecoder, const uint8_t * _pui8Bytes, uint8_t _ui8Size, MX_DIS_INSTRUCTION &_diInstruction ) {
		MX_DIS_CONTEXT dcContext;
		dcContext.ui64Address = g_ui64ProbeAddress;
		dcContext.ui32Architecture = _dxDecoder.Architecture();
		uint8_t ui8Copy[32] = {};
		std::memcpy( ui8Copy, _pui8Bytes, std::min<size_t>( _ui8Size, sizeof( ui8Copy ) ) );
		if ( !_dxDecoder.Decode( ui8Copy, _ui8Size, dcContext, MX_DDL_INFO, _diInstruction ) ) { return false; }
		if ( _diInstruction.ui32Errors != MX_DER_NONE ) { return false; }
		if ( _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_INVALID || _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_SIMD ) { return false; }
		for ( uint8_t I = 0; I < _diInstruction.ui8PrefixCount && I < MX_DL_MAX_PREFIXES; ++I ) {
			if ( _diInstruction.pPrefixes[I].bIgnored ) { return false; }
		}
		return true;
	}

	/**
	 * Gets the canonical names of a decoded instruction (its formatted mnemonic and the decoder's name).
	 *
	 * \param _diInstruction The instruction.
	 * \param _vNames Receives the names.
	 * \param _vShown Receives the explicit operands the formatter shows (may be nullptr).
	 * \param _vPrefixes Receives the canonical prefixes shown (may be nullptr).
	 * \param _bFar Receives true if the formatter shows FAR (may be nullptr).
	 * \param _vShownLong Receives the explicit operands the formatter shows with long string forms (may be nullptr).
	 **/
	void CAssemblerX86::Names( const MX_DIS_INSTRUCTION &_diInstruction, std::vector<std::wstring> &_vNames, std::vector<uint8_t> * _vShown, std::vector<uint8_t> * _vPrefixes, bool * _bFar,
		std::vector<uint8_t> * _vShownLong ) {
		_vNames.clear();
		if ( _vShown ) { _vShown->clear(); }
		if ( _vShownLong ) { _vShownLong->clear(); }
		if ( _vPrefixes ) { _vPrefixes->clear(); }
		if ( _bFar ) { (*_bFar) = false; }
		static const MX_DIS_FORMAT_OPTIONS s_dfoShort = CompareOptions( true );
		static const MX_DIS_FORMAT_OPTIONS s_dfoLong = CompareOptions( false );
		static const std::wstring s_wsFar = _DEC_WS_71F62476_far;
		auto fAdd = [&]( const std::wstring &_wsName ) {
			if ( _wsName.empty() ) { return; }
			const std::wstring wsCanon = Canonical( Lower( _wsName ) );
			if ( std::find( _vNames.begin(), _vNames.end(), wsCanon ) == _vNames.end() ) { _vNames.push_back( wsCanon ); }
		};
		for ( uint32_t ui32Pass = 0; ui32Pass < 2; ++ui32Pass ) {
			MX_DIS_TEXT dtText;
			if ( !Formatter().Format( _diInstruction, ui32Pass == 0 ? s_dfoShort : s_dfoLong, nullptr, dtText ) ) { continue; }
			std::wstring wsMnemonic;
			for ( const auto & dtToken : dtText.vTokens ) {
				if ( size_t( dtToken.ui32Start ) + dtToken.ui32Length > dtText.wsText.size() ) { continue; }
				std::wstring wsTok = dtText.wsText.substr( dtToken.ui32Start, dtToken.ui32Length );
				while ( !wsTok.empty() && (wsTok.back() == L' ' || wsTok.back() == L'\t') ) { wsTok.pop_back(); }
				if ( dtToken.ui8Kind == MX_DTK_MNEMONIC || dtToken.ui8Kind == MX_DTK_SUFFIX ) { wsMnemonic += wsTok; }
				if ( ui32Pass != 0 ) {
					if ( _vShownLong && dtToken.ui8Operand < _diInstruction.ui8ExplicitOperands &&
						std::find( _vShownLong->begin(), _vShownLong->end(), dtToken.ui8Operand ) == _vShownLong->end() ) { _vShownLong->push_back( dtToken.ui8Operand ); }
					continue;
				}
				if ( dtToken.ui8Kind == MX_DTK_PREFIX && _vPrefixes ) {
					const uint8_t ui8P = PrefixOf( Canonical( Lower( wsTok ) ) );
					if ( ui8P != MX_LP_TOTAL ) { _vPrefixes->push_back( ui8P ); }
				}
				if ( dtToken.ui8Kind == MX_DTK_KEYWORD && _bFar && Lower( wsTok ) == s_wsFar ) { (*_bFar) = true; }
				if ( _vShown && dtToken.ui8Operand < _diInstruction.ui8ExplicitOperands &&
					std::find( _vShown->begin(), _vShown->end(), dtToken.ui8Operand ) == _vShown->end() ) { _vShown->push_back( dtToken.ui8Operand ); }
			}
			fAdd( wsMnemonic );
		}
		if ( _bFar && (_diInstruction.ui32Mnemonic == CDisasmX86::MX_M_JMPF || _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_CALLF) ) { (*_bFar) = true; }
		fAdd( CDisasmX86Formatter::MnemonicName( _diInstruction.ui32Mnemonic, MX_DCA_LOWER ) );
		if ( _vShown ) { std::sort( _vShown->begin(), _vShown->end() ); }
		if ( _vShownLong ) { std::sort( _vShownLong->begin(), _vShownLong->end() ); }
	}

	/**
	 * Maps a mnemonic or prefix to its canonical name (JZ to JE, REPE to REP).
	 *
	 * \param _wsLower The name in lower case.
	 * \return Returns the canonical name.
	 **/
	std::wstring CAssemblerX86::Canonical( const std::wstring &_wsLower ) {
		static const std::map<std::wstring, std::wstring> s_mAliases = []() {
			std::map<std::wstring, std::wstring> mRet;
			const std::wstring wsList = _DEC_WS_ABA9CC88_jz_je_jnz_jne_jc_jb_jnae_jb_jnc_jae_jnb_jae_jna_jbe_jnbe_ja_jpe_jp_jpo_jnp_jnge_jl_jnl_jge_jng_jle_jnle_jg_setz_sete_setnz_setne_setc_setb_setnae_setb_setnc_setae_setnb_setae_setna_setbe_setnbe_seta_setpe_setp_setpo_setnp_setnge_setl_setnl_setge_setng_setle_setnle_setg_cmovz_cmove_cmovnz_cmovne_cmovc_cmovb_cmovnae_cmovb_cmovnc_cmovae_cmovnb_cmovae_cmovna_cmovbe_cmovnbe_cmova_cmovpe_cmovp_cmovpo_cmovnp_cmovnge_cmovl_cmovnl_cmovge_cmovng_cmovle_cmovnle_cmovg_loopz_loope_loopnz_loopne_retn_ret_xlatb_xlat_fwait_wait_sal_shl_repe_rep_repz_rep_repnz_repne_int1_icebp;
			size_t sPos = 0;
			while ( sPos < wsList.size() ) {
				size_t sEnd = wsList.find( L' ', sPos );
				if ( sEnd == std::wstring::npos ) { sEnd = wsList.size(); }
				const std::wstring wsPair = wsList.substr( sPos, sEnd - sPos );
				const size_t sEq = wsPair.find( L'=' );
				if ( sEq != std::wstring::npos ) { mRet[wsPair.substr( 0, sEq )] = wsPair.substr( sEq + 1 ); }
				sPos = sEnd + 1;
			}
			return mRet;
		}();
		auto aIt = s_mAliases.find( _wsLower );
		return aIt == s_mAliases.end() ? _wsLower : aIt->second;
	}

	/**
	 * Gets the MX_LINE_PREFIXES value of a canonical prefix name.
	 *
	 * \param _wsCanonical The name.
	 * \return Returns the prefix, or MX_LP_TOTAL.
	 **/
	uint8_t CAssemblerX86::PrefixOf( const std::wstring &_wsCanonical ) {
		static const std::map<std::wstring, uint8_t> s_mPrefixes = []() {
			std::map<std::wstring, uint8_t> mRet;
			mRet[_DEC_WS_878F9B0E_lock] = MX_LP_LOCK;
			mRet[_DEC_WS_E0BB8BF2_rep] = MX_LP_REP;
			mRet[_DEC_WS_DB9FF82D_repne] = MX_LP_REPNE;
			mRet[_DEC_WS_46B28834_xacquire] = MX_LP_XACQUIRE;
			mRet[_DEC_WS_19BC892F_xrelease] = MX_LP_XRELEASE;
			mRet[_DEC_WS_05B32534_bnd] = MX_LP_BND;
			mRet[_DEC_WS_AF865AF2_notrack] = MX_LP_NOTRACK;
			return mRet;
		}();
		auto aIt = s_mPrefixes.find( _wsCanonical );
		return aIt == s_mPrefixes.end() ? uint8_t( MX_LP_TOTAL ) : aIt->second;
	}

	/**
	 * Gets the size, in bits, of a size keyword (DWORD).
	 *
	 * \param _wsLower The keyword.
	 * \return Returns the size, or 0 if the word is not a size keyword.
	 **/
	uint32_t CAssemblerX86::SizeKeyword( const std::wstring &_wsLower ) {
		static const std::map<std::wstring, uint32_t> s_mSizes = []() {
			std::map<std::wstring, uint32_t> mRet;
			mRet[_DEC_WS_9DC09A6E_byte] = 8;
			mRet[_DEC_WS_C3F17511_word] = 16;
			mRet[_DEC_WS_48258C9D_dword] = 32;
			mRet[_DEC_WS_32E5DFFD_fword] = 48;
			mRet[_DEC_WS_DD45BDDF_pword] = 48;
			mRet[_DEC_WS_E025946F_qword] = 64;
			mRet[_DEC_WS_86BFA4D6_mmword] = 64;
			mRet[_DEC_WS_76F4F460_tbyte] = 80;
			mRet[_DEC_WS_28C51B1F_tword] = 80;
			mRet[_DEC_WS_3FF5BD8C_oword] = 128;
			mRet[_DEC_WS_75964447_xmmword] = 128;
			mRet[_DEC_WS_04A08F9D_dqword] = 128;
			mRet[_DEC_WS_D3E14FF3_ymmword] = 256;
			mRet[_DEC_WS_57BB1CB5_qqword] = 256;
			mRet[_DEC_WS_E209556E_zmmword] = 512;
			return mRet;
		}();
		auto aIt = s_mSizes.find( _wsLower );
		return aIt == s_mSizes.end() ? 0 : aIt->second;
	}

	/**
	 * Parses a line.
	 *
	 * \param _pParser The parser.
	 * \param _lLine Receives the line.
	 * \return Returns true if the line was parsed.
	 **/
	bool CAssemblerX86::ParseLine( CParser &_pParser, MX_LINE &_lLine ) const {
		_lLine = MX_LINE();
		uint8_t ui8Order = 0;
		while ( true ) {
			std::wstring wsWord;
			size_t sStart = 0;
			if ( !_pParser.Word( wsWord, sStart ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			const std::wstring wsCanon = Canonical( wsWord );
			const uint8_t ui8Prefix = PrefixOf( wsCanon );
			if ( ui8Prefix != MX_LP_TOTAL ) {
				std::wstring wsNext;
				if ( _pParser.PeekWord( wsNext ) ) {
					if ( !_lLine.ui8Prefixes[ui8Prefix] ) { _lLine.ui8Prefixes[ui8Prefix] = ++ui8Order; }
					continue;
				}
			}
			_lLine.wsMnemonic = wsCanon;
			_lLine.ui32MnemonicStart = uint32_t( sStart );
			_lLine.ui32MnemonicEnd = uint32_t( _pParser.Pos() );
			break;
		}
		if ( _pParser.End() ) { return true; }
		while ( true ) {
			MX_OPERAND oOp;
			std::vector<MX_OPERAND> vExtra;
			if ( _pParser.Peek() == L'{' ) {
				oOp.ui32Start = uint32_t( _pParser.Pos() );
				if ( !ParseDecorators( _pParser, oOp, vExtra ) ) { return false; }
				if ( vExtra.empty() ) { return _pParser.Fail( MX_DAE_SYNTAX, oOp.ui32Start, _pParser.Pos() ); }
				for ( auto & oExtra : vExtra ) { _lLine.vOperands.push_back( oExtra ); }
			}
			else {
				if ( !ParseOperand( _pParser, _lLine, oOp ) ) { return false; }
				if ( oOp.ui8Kind != MX_OK_NONE ) { _lLine.vOperands.push_back( oOp ); }
				if ( !ParseDecorators( _pParser, _lLine.vOperands.empty() ? oOp : _lLine.vOperands.back(), vExtra ) ) { return false; }
				for ( auto & oExtra : vExtra ) { _lLine.vOperands.push_back( oExtra ); }
			}
			if ( _lLine.vOperands.size() > MX_L_OPERANDS + 1 ) { return _pParser.Fail( MX_DAE_OPERAND_COUNT, oOp.ui32Start, _pParser.Pos() ); }
			if ( _pParser.Take( L',' ) ) { continue; }
			if ( _pParser.End() ) { return true; }
			return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 );
		}
	}

	/**
	 * Parses an operand.
	 *
	 * \param _pParser The parser.
	 * \param _lLine The line (receives SHORT, NEAR, and FAR).
	 * \param _oOperand Receives the operand.
	 * \return Returns true if the operand was parsed.
	 **/
	bool CAssemblerX86::ParseOperand( CParser &_pParser, MX_LINE &_lLine, MX_OPERAND &_oOperand ) const {
		static const std::wstring s_wsShort = _DEC_WS_8F2890A2_short;
		static const std::wstring s_wsNear = _DEC_WS_764C1C11_near;
		static const std::wstring s_wsFar = _DEC_WS_71F62476_far;
		static const std::wstring s_wsPtr = _DEC_WS_5EE81DA0_ptr;
		static const std::wstring s_wsBcst = _DEC_WS_A9800AFD_bcst;
		static const std::wstring s_wsOffset = _DEC_WS_590ACAD0_offset;
		_oOperand = MX_OPERAND();
		_pParser.SkipSpaces();
		_oOperand.ui32Start = uint32_t( _pParser.Pos() );
		while ( true ) {
			std::wstring wsWord;
			if ( !_pParser.PeekWord( wsWord ) ) { break; }
			size_t sStart = 0;
			if ( wsWord == s_wsShort ) { _lLine.bShort = true; }
			else if ( wsWord == s_wsNear ) { _lLine.bNear = true; }
			else if ( wsWord == s_wsFar ) { _lLine.bFar = true; }
			else if ( wsWord == s_wsPtr || wsWord == s_wsOffset ) {}
			else if ( wsWord == s_wsBcst ) { _oOperand.ui16Broadcast = 0xFFFF; }
			else if ( SizeKeyword( wsWord ) ) { _oOperand.ui32SizeBits = SizeKeyword( wsWord ); }
			else { break; }
			_pParser.Word( wsWord, sStart );
		}
		auto fSegment = [&]() {
			std::wstring wsWord;
			const size_t sSave = _pParser.Pos();
			size_t sStart = 0;
			if ( !_pParser.Word( wsWord, sStart ) ) { return true; }
			uint32_t ui32Reg = MX_DV_NO_REGISTER;
			if ( ReadRegister( _pParser, wsWord, ui32Reg ) && ui32Reg >= CDisasmX86::MX_R_ES && ui32Reg <= CDisasmX86::MX_R_GS && _pParser.Take( L':' ) ) {
				_oOperand.ui32Segment = ui32Reg;
				return true;
			}
			_pParser.SetPos( sSave );
			return true;
		};
		fSegment();
		if ( _pParser.Peek() == 0 || _pParser.Peek() == L',' ) {
			if ( _oOperand.ui32SizeBits || _oOperand.ui32Segment != MX_DV_NO_REGISTER || _oOperand.ui16Broadcast ) { return _pParser.Fail( MX_DAE_SYNTAX, _oOperand.ui32Start, _pParser.Pos() + 1 ); }
			if ( _lLine.bShort || _lLine.bNear || _lLine.bFar ) { return _pParser.Fail( MX_DAE_SYNTAX, _oOperand.ui32Start, _pParser.Pos() + 1 ); }
			return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 );
		}
		if ( _pParser.Peek() == L'[' ) {
			_pParser.Take( L'[' );
			if ( _oOperand.ui32Segment == MX_DV_NO_REGISTER ) { fSegment(); }
			if ( !_pParser.Expression( _oOperand.vValue, true ) ) { return false; }
			if ( !_pParser.Take( L']' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
			while ( _pParser.Peek() == L'[' ) {
				_pParser.Take( L'[' );
				MX_VALUE vMore;
				const size_t sMore = _pParser.Pos();
				if ( !_pParser.Expression( vMore, true ) ) { return false; }
				if ( !_pParser.Take( L']' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, _pParser.Pos(), _pParser.Pos() + 1 ); }
				_oOperand.vValue.i64Constant += vMore.i64Constant;
				for ( uint8_t I = 0; I < vMore.ui8Terms; ++I ) {
					if ( _oOperand.vValue.ui8Terms >= 2 ) { return _pParser.Fail( MX_DAE_BAD_OPERAND, sMore, _pParser.Pos() ); }
					_oOperand.vValue.tTerms[_oOperand.vValue.ui8Terms++] = vMore.tTerms[I];
				}
			}
			if ( _pParser.Peek() == L'+' || _pParser.Peek() == L'-' ) {
				MX_VALUE vMore;
				if ( !_pParser.Expression( vMore, false ) ) { return false; }
				_oOperand.vValue.i64Constant += vMore.i64Constant;
			}
			_oOperand.ui8Kind = MX_OK_MEMORY;
			_oOperand.bBrackets = true;
			_oOperand.ui32End = uint32_t( _pParser.Pos() );
			return true;
		}
		MX_VALUE vValue;
		if ( !_pParser.Expression( vValue, true ) ) { return false; }
		if ( vValue.ui8Terms ) {
			if ( vValue.ui8Terms != 1 || vValue.tTerms[0].i64Scale != 1 || vValue.i64Constant != 0 || _oOperand.ui32Segment != MX_DV_NO_REGISTER ) {
				return _pParser.Fail( MX_DAE_BAD_OPERAND, _oOperand.ui32Start, _pParser.Pos() );
			}
			_oOperand.ui8Kind = MX_OK_REGISTER;
			_oOperand.ui32Register = vValue.tTerms[0].ui32Register;
			_oOperand.ui32End = uint32_t( _pParser.Pos() );
			return true;
		}
		if ( _pParser.Take( L':' ) ) {
			MX_VALUE vOffset;
			if ( !_pParser.Expression( vOffset, false ) ) { return false; }
			_oOperand.ui8Kind = MX_OK_FAR;
			_oOperand.ui64Selector = uint64_t( vValue.i64Constant );
			_oOperand.vValue = vOffset;
			_oOperand.ui32End = uint32_t( _pParser.Pos() );
			return true;
		}
		_oOperand.vValue = vValue;
		_oOperand.ui8Kind = (_oOperand.ui32Segment != MX_DV_NO_REGISTER || _oOperand.ui32SizeBits) ? MX_OK_MEMORY : MX_OK_CONSTANT;
		_oOperand.ui32End = uint32_t( _pParser.Pos() );
		return true;
	}

	/**
	 * Parses {k1}, {z}, {1to16}, {rn-sae}, and the like after an operand.
	 *
	 * \param _pParser The parser.
	 * \param _oOperand The operand.
	 * \param _vExtra Receives rounding operands written as decorators.
	 * \return Returns true if the decorators were parsed.
	 **/
	bool CAssemblerX86::ParseDecorators( CParser &_pParser, MX_OPERAND &_oOperand, std::vector<MX_OPERAND> &_vExtra ) const {
		static const std::wstring s_wsSae = _DEC_WS_E8C8C02A_sae;
		static const std::wstring s_wsRnSae = _DEC_WS_94FBAA9E_rn_sae;
		static const std::wstring s_wsRdSae = _DEC_WS_DE4BB23F_rd_sae;
		static const std::wstring s_wsRuSae = _DEC_WS_83CB0C0D_ru_sae;
		static const std::wstring s_wsRzSae = _DEC_WS_019B9BDC_rz_sae;
		while ( _pParser.Peek() == L'{' ) {
			const size_t sStart = _pParser.Pos();
			_pParser.Take( L'{' );
			std::wstring wsText;
			while ( _pParser.PeekAt( 0 ) && _pParser.PeekAt( 0 ) != L'}' ) {
				const wchar_t wcC = _pParser.PeekAt( 0 );
				if ( wcC != L' ' && wcC != L'\t' ) { wsText.push_back( (wcC >= L'A' && wcC <= L'Z') ? wchar_t( wcC - L'A' + L'a' ) : wcC ); }
				_pParser.SetPos( _pParser.Pos() + 1 );
			}
			if ( !_pParser.Take( L'}' ) ) { return _pParser.Fail( MX_DAE_SYNTAX, sStart, _pParser.Pos() ); }
			if ( wsText.size() == 2 && wsText[0] == L'k' && wsText[1] >= L'0' && wsText[1] <= L'7' ) {
				_oOperand.ui32Mask = uint32_t( CDisasmX86::MX_R_K0 ) + uint32_t( wsText[1] - L'0' );
			}
			else if ( wsText.size() == 1 && wsText[0] == L'z' ) { _oOperand.bZeroing = true; }
			else if ( wsText.size() > 3 && wsText[0] == L'1' && wsText[1] == L't' && wsText[2] == L'o' ) {
				uint32_t ui32N = 0;
				for ( size_t I = 3; I < wsText.size(); ++I ) {
					if ( wsText[I] < L'0' || wsText[I] > L'9' || ui32N > 1000 ) { return _pParser.Fail( MX_DAE_SYNTAX, sStart, _pParser.Pos() ); }
					ui32N = ui32N * 10 + uint32_t( wsText[I] - L'0' );
				}
				_oOperand.ui16Broadcast = uint16_t( ui32N );
			}
			else if ( wsText == s_wsSae || wsText == s_wsRnSae || wsText == s_wsRdSae || wsText == s_wsRuSae || wsText == s_wsRzSae ) {
				MX_OPERAND oRound;
				oRound.ui8Kind = MX_OK_ROUNDING;
				oRound.wsText = wsText;
				oRound.ui32Start = uint32_t( sStart );
				oRound.ui32End = uint32_t( _pParser.Pos() );
				_vExtra.push_back( oRound );
			}
			else { return _pParser.Fail( MX_DAE_SYNTAX, sStart, _pParser.Pos() ); }
		}
		return true;
	}

	/**
	 * Gets the encodings of a memory operand.
	 *
	 * \param _oOperand The operand.
	 * \param _tTemplate The template.
	 * \param _ui64Address The address of the instruction.
	 * \param _vEncodings Receives the encodings.
	 **/
	void CAssemblerX86::EncodeMemory( const MX_OPERAND &_oOperand, const MX_TEMPLATE &_tTemplate, uint64_t /*_ui64Address*/, std::vector<MX_MEM_ENCODING> &_vEncodings ) const {
		_vEncodings.clear();
		const MX_VALUE & vValue = _oOperand.vValue;
		const int64_t i64Disp = vValue.i64Constant;
		const uint32_t ui32Default = AddressBits();
		uint32_t ui32AddrBits = 0;
		bool bRip = false, bVectorIndex = false;
		for ( uint8_t I = 0; I < vValue.ui8Terms; ++I ) {
			const uint32_t ui32Reg = vValue.tTerms[I].ui32Register;
			uint32_t ui32Bits = 0;
			if ( ui32Reg == CDisasmX86::MX_R_RIP || ui32Reg == CDisasmX86::MX_R_EIP ) {
				if ( vValue.ui8Terms != 1 || vValue.tTerms[I].i64Scale != 1 || ui32Default != 64 ) { return; }
				bRip = true;
				ui32Bits = (ui32Reg == CDisasmX86::MX_R_RIP) ? 64 : 32;
			}
			else if ( ui32Reg < 16 ) { ui32Bits = 64; }
			else if ( ui32Reg >= CDisasmX86::MX_R_EAX && ui32Reg < CDisasmX86::MX_R_EAX + 16 ) { ui32Bits = 32; }
			else if ( ui32Reg >= CDisasmX86::MX_R_AX && ui32Reg < CDisasmX86::MX_R_AX + 16 ) { ui32Bits = 16; }
			else if ( ui32Reg >= CDisasmX86::MX_R_XMM0 && ui32Reg < CDisasmX86::MX_R_K0 ) {
				bVectorIndex = true;
				continue;
			}
			else { return; }
			if ( ui32AddrBits && ui32AddrBits != ui32Bits ) { return; }
			ui32AddrBits = ui32Bits;
		}
		if ( bVectorIndex != _tTemplate.bVsib ) { return; }
		if ( !ui32AddrBits ) { ui32AddrBits = ui32Default; }
		if ( ui32Default == 64 && ui32AddrBits == 16 ) { return; }
		if ( ui32Default != 64 && ui32AddrBits == 64 ) { return; }
		const bool b67 = ui32AddrBits != ui32Default;
		auto fPutDisp = []( MX_MEM_ENCODING &_meEnc, int64_t _i64Value, uint8_t _ui8Size ) {
			_meEnc.ui8DispSize = _ui8Size;
			for ( uint8_t I = 0; I < _ui8Size; ++I ) { _meEnc.ui8Disp[I] = uint8_t( uint64_t( _i64Value ) >> (I * 8) ); }
		};
		const bool bEvex = _tTemplate.ui8Kind == MX_TK_EVEX;
		auto fDisp8Forms = [&]( MX_MEM_ENCODING _meBase ) {
			for ( uint8_t ui8Scale : { 1, 2, 4, 8, 16, 32, 64 } ) {
				if ( !bEvex && ui8Scale != 1 ) { break; }
				if ( i64Disp % ui8Scale ) { continue; }
				const int64_t i64Q = i64Disp / ui8Scale;
				if ( i64Q < -128 || i64Q > 127 ) { continue; }
				MX_MEM_ENCODING meEnc = _meBase;
				meEnc.ui8Mod = 1;
				meEnc.ui8Disp8Scale = ui8Scale;
				fPutDisp( meEnc, i64Q, 1 );
				_vEncodings.push_back( meEnc );
			}
		};
		if ( ui32AddrBits == 16 ) {
			if ( !Fits( uint64_t( i64Disp ), 16 ) ) { return; }
			bool bBx = false, bBp = false, bSi = false, bDi = false;
			for ( uint8_t I = 0; I < vValue.ui8Terms; ++I ) {
				if ( vValue.tTerms[I].i64Scale != 1 ) { return; }
				switch ( vValue.tTerms[I].ui32Register ) {
					case CDisasmX86::MX_R_AX + 3 : { bBx = true; break; }
					case CDisasmX86::MX_R_AX + 5 : { bBp = true; break; }
					case CDisasmX86::MX_R_AX + 6 : { bSi = true; break; }
					case CDisasmX86::MX_R_AX + 7 : { bDi = true; break; }
					default : { return; }
				}
			}
			int32_t i32Rm = -1;
			if ( bBx && bSi && !bBp && !bDi ) { i32Rm = 0; }
			else if ( bBx && bDi && !bBp && !bSi ) { i32Rm = 1; }
			else if ( bBp && bSi && !bBx && !bDi ) { i32Rm = 2; }
			else if ( bBp && bDi && !bBx && !bSi ) { i32Rm = 3; }
			else if ( bSi && !bBx && !bBp && !bDi ) { i32Rm = 4; }
			else if ( bDi && !bBx && !bBp && !bSi ) { i32Rm = 5; }
			else if ( bBp && !bBx && !bSi && !bDi ) { i32Rm = 6; }
			else if ( bBx && !bBp && !bSi && !bDi ) { i32Rm = 7; }
			MX_MEM_ENCODING meBase;
			meBase.bAddress67 = b67;
			if ( i32Rm < 0 ) {
				if ( vValue.ui8Terms ) { return; }
				meBase.ui8Mod = 0;
				meBase.ui8Rm = 6;
				fPutDisp( meBase, i64Disp, 2 );
				_vEncodings.push_back( meBase );
				return;
			}
			meBase.ui8Rm = uint8_t( i32Rm );
			if ( i64Disp == 0 && i32Rm != 6 ) {
				MX_MEM_ENCODING meEnc = meBase;
				meEnc.ui8Mod = 0;
				_vEncodings.push_back( meEnc );
			}
			fDisp8Forms( meBase );
			MX_MEM_ENCODING meEnc = meBase;
			meEnc.ui8Mod = 2;
			fPutDisp( meEnc, i64Disp, 2 );
			_vEncodings.push_back( meEnc );
			return;
		}
		const bool bDispFits32 = (ui32AddrBits == 32) ? Fits( uint64_t( i64Disp ), 32 ) : (i64Disp >= INT32_MIN && i64Disp <= INT32_MAX);
		if ( bRip ) {
			if ( !bDispFits32 || (ui32AddrBits == 64 && !(i64Disp >= INT32_MIN && i64Disp <= INT32_MAX)) ) { return; }
			MX_MEM_ENCODING meEnc;
			meEnc.bAddress67 = b67;
			meEnc.ui8Mod = 0;
			meEnc.ui8Rm = 5;
			fPutDisp( meEnc, i64Disp, 4 );
			_vEncodings.push_back( meEnc );
			return;
		}
		if ( vValue.ui8Terms == 0 ) {
			if ( ui32Default == 64 && ui32AddrBits == 64 ) {
				MX_MEM_ENCODING meRip;
				meRip.ui8Mod = 0;
				meRip.ui8Rm = 5;
				meRip.bRipRelative = true;
				meRip.i64Target = i64Disp;
				fPutDisp( meRip, 0, 4 );
				_vEncodings.push_back( meRip );
			}
			if ( bDispFits32 ) {
				MX_MEM_ENCODING meAbs;
				meAbs.bAddress67 = b67;
				meAbs.ui8Mod = 0;
				if ( ui32Default == 64 ) {
					meAbs.ui8Rm = 4;
					meAbs.bSib = true;
					meAbs.ui8Sib = uint8_t( (4 << 3) | 5 );
					meAbs.ui8Index = 4;
					meAbs.ui8Base = 5;
				}
				else { meAbs.ui8Rm = 5; }
				fPutDisp( meAbs, i64Disp, 4 );
				_vEncodings.push_back( meAbs );
			}
			return;
		}
		if ( !bDispFits32 ) { return; }
		struct MX_PAIR {
			uint32_t ui32Base;
			uint32_t ui32Index;
			uint8_t ui8Scale;
		};
		std::vector<MX_PAIR> vPairs;
		auto fScaleOk = []( int64_t _i64Scale ) { return _i64Scale == 1 || _i64Scale == 2 || _i64Scale == 4 || _i64Scale == 8; };
		if ( vValue.ui8Terms == 1 ) {
			const uint32_t ui32Reg = vValue.tTerms[0].ui32Register;
			const int64_t i64Scale = vValue.tTerms[0].i64Scale;
			if ( bVectorIndex ) {
				if ( fScaleOk( i64Scale ) ) { vPairs.push_back( { MX_DV_NO_REGISTER, ui32Reg, uint8_t( i64Scale ) } ); }
			}
			else {
				if ( i64Scale == 1 ) { vPairs.push_back( { ui32Reg, MX_DV_NO_REGISTER, 1 } ); }
				if ( fScaleOk( i64Scale ) ) { vPairs.push_back( { MX_DV_NO_REGISTER, ui32Reg, uint8_t( i64Scale ) } ); }
				if ( i64Scale == 2 || i64Scale == 3 || i64Scale == 5 || i64Scale == 9 ) { vPairs.push_back( { ui32Reg, ui32Reg, uint8_t( i64Scale - 1 ) } ); }
			}
		}
		else {
			const MX_TERM & tA = vValue.tTerms[0];
			const MX_TERM & tB = vValue.tTerms[1];
			const bool bAVec = tA.ui32Register >= CDisasmX86::MX_R_XMM0, bBVec = tB.ui32Register >= CDisasmX86::MX_R_XMM0;
			if ( tA.i64Scale == 1 && fScaleOk( tB.i64Scale ) && !bAVec ) { vPairs.push_back( { tA.ui32Register, tB.ui32Register, uint8_t( tB.i64Scale ) } ); }
			if ( tB.i64Scale == 1 && fScaleOk( tA.i64Scale ) && !bBVec ) { vPairs.push_back( { tB.ui32Register, tA.ui32Register, uint8_t( tA.i64Scale ) } ); }
		}
		for ( const auto & pPair : vPairs ) {
			uint8_t ui8BaseNum = 0, ui8IndexNum = 0;
			bool bNeed = false, bNo = false;
			const bool bHasBase = pPair.ui32Base != MX_DV_NO_REGISTER, bHasIndex = pPair.ui32Index != MX_DV_NO_REGISTER;
			if ( bHasBase && !RegisterNumber( pPair.ui32Base, ui8BaseNum, bNeed, bNo ) ) { continue; }
			if ( bHasIndex && !RegisterNumber( pPair.ui32Index, ui8IndexNum, bNeed, bNo ) ) { continue; }
			if ( bHasIndex && !bVectorIndex && ui8IndexNum == 4 ) { continue; }
			if ( bVectorIndex && !bHasIndex ) { continue; }
			uint8_t ui8Ss = 0;
			switch ( pPair.ui8Scale ) {
				case 2 : { ui8Ss = 1; break; }
				case 4 : { ui8Ss = 2; break; }
				case 8 : { ui8Ss = 3; break; }
				default : {}
			}
			MX_MEM_ENCODING meBase;
			meBase.bAddress67 = b67;
			meBase.ui8Base = bHasBase ? ui8BaseNum : 5;
			meBase.ui8Index = bHasIndex ? ui8IndexNum : 4;
			const bool bSib = bHasIndex || (ui8BaseNum & 7) == 4;
			if ( bSib ) {
				meBase.bSib = true;
				meBase.ui8Rm = 4;
				meBase.ui8Sib = uint8_t( (ui8Ss << 6) | ((meBase.ui8Index & 7) << 3) | (meBase.ui8Base & 7) );
			}
			else { meBase.ui8Rm = uint8_t( ui8BaseNum & 7 ); }
			if ( !bHasBase ) {
				MX_MEM_ENCODING meEnc = meBase;
				meEnc.ui8Mod = 0;
				fPutDisp( meEnc, i64Disp, 4 );
				_vEncodings.push_back( meEnc );
				continue;
			}
			if ( i64Disp == 0 && (ui8BaseNum & 7) != 5 ) {
				MX_MEM_ENCODING meEnc = meBase;
				meEnc.ui8Mod = 0;
				_vEncodings.push_back( meEnc );
			}
			fDisp8Forms( meBase );
			MX_MEM_ENCODING meEnc = meBase;
			meEnc.ui8Mod = 2;
			fPutDisp( meEnc, i64Disp, 4 );
			_vEncodings.push_back( meEnc );
		}
	}

	/**
	 * Gets a register's number within its class and whether it needs or forbids REX.
	 *
	 * \param _ui32Register The register.
	 * \param _ui8Number Receives the number.
	 * \param _bNeedsRex Receives true for SPL to DIL.
	 * \param _bNoRex Receives true for AH to BH.
	 * \return Returns true if the register is valid.
	 **/
	bool CAssemblerX86::RegisterNumber( uint32_t _ui32Register, uint8_t &_ui8Number, bool &_bNeedsRex, bool &_bNoRex ) {
		_bNeedsRex = false;
		_bNoRex = false;
		struct MX_RANGE {
			uint32_t ui32First;
			uint32_t ui32Count;
		};
		static const MX_RANGE s_rRanges[] = {
			{ 0, 16 }, { CDisasmX86::MX_R_ES, 6 }, { CDisasmX86::MX_R_ST0, 8 }, { CDisasmX86::MX_R_EAX, 16 }, { CDisasmX86::MX_R_AX, 16 },
			{ CDisasmX86::MX_R_CR0, 16 }, { CDisasmX86::MX_R_DR0, 16 }, { CDisasmX86::MX_R_TR0, 8 }, { CDisasmX86::MX_R_MM0, 8 },
			{ CDisasmX86::MX_R_XMM0, 32 }, { CDisasmX86::MX_R_YMM0, 32 }, { CDisasmX86::MX_R_ZMM0, 32 }, { CDisasmX86::MX_R_K0, 8 }, { CDisasmX86::MX_R_TMM0, 8 },
		};
		if ( _ui32Register >= CDisasmX86::MX_R_AL && _ui32Register < CDisasmX86::MX_R_AL + 16 ) {
			_ui8Number = uint8_t( _ui32Register - CDisasmX86::MX_R_AL );
			_bNeedsRex = _ui8Number >= 4 && _ui8Number < 8;
			return true;
		}
		if ( _ui32Register >= CDisasmX86::MX_R_AH && _ui32Register < CDisasmX86::MX_R_AH + 4 ) {
			_ui8Number = uint8_t( 4 + _ui32Register - CDisasmX86::MX_R_AH );
			_bNoRex = true;
			return true;
		}
		for ( const auto & rRange : s_rRanges ) {
			if ( _ui32Register >= rRange.ui32First && _ui32Register < rRange.ui32First + rRange.ui32Count ) {
				_ui8Number = uint8_t( _ui32Register - rRange.ui32First );
				return true;
			}
		}
		return false;
	}

	/**
	 * Gets the group of a register: the registers that can take its place in an encoding.
	 *
	 * \param _ui32Register The register.
	 * \return Returns an MX_REGISTER_GROUPS value.
	 **/
	uint8_t CAssemblerX86::RegisterGroup( uint32_t _ui32Register ) {
		struct MX_RANGE {
			uint32_t ui32First;
			uint32_t ui32Count;
			uint8_t ui8Group;
		};
		static const MX_RANGE s_rRanges[] = {
			{ 0, 16, MX_RG_GPR64 }, { CDisasmX86::MX_R_ES, 6, MX_RG_SEGMENT }, { CDisasmX86::MX_R_ST0, 8, MX_RG_ST }, { CDisasmX86::MX_R_EAX, 16, MX_RG_GPR32 },
			{ CDisasmX86::MX_R_AX, 16, MX_RG_GPR16 }, { CDisasmX86::MX_R_AL, 16, MX_RG_GPR8 }, { CDisasmX86::MX_R_AH, 4, MX_RG_GPR8 },
			{ CDisasmX86::MX_R_CR0, 16, MX_RG_CONTROL }, { CDisasmX86::MX_R_DR0, 16, MX_RG_DEBUG }, { CDisasmX86::MX_R_TR0, 8, MX_RG_TEST },
			{ CDisasmX86::MX_R_MM0, 8, MX_RG_MMX }, { CDisasmX86::MX_R_XMM0, 32, MX_RG_XMM }, { CDisasmX86::MX_R_YMM0, 32, MX_RG_YMM },
			{ CDisasmX86::MX_R_ZMM0, 32, MX_RG_ZMM }, { CDisasmX86::MX_R_K0, 8, MX_RG_MASK }, { CDisasmX86::MX_R_TMM0, 8, MX_RG_TILE },
		};
		for ( const auto & rRange : s_rRanges ) {
			if ( _ui32Register >= rRange.ui32First && _ui32Register < rRange.ui32First + rRange.ui32Count ) { return rRange.ui8Group; }
		}
		return MX_RG_OTHER;
	}

	/**
	 * Compares a parsed operand with a decoded one.
	 *
	 * \param _oOperand The parsed operand.
	 * \param _doDecoded The decoded operand.
	 * \param _diInstruction The decoded instruction.
	 * \return Returns true if they are the same.
	 **/
	bool CAssemblerX86::SameOperand( const MX_OPERAND &_oOperand, const MX_DIS_OPERAND &_doDecoded, const MX_DIS_INSTRUCTION &_diInstruction ) const {
		auto fMaskOk = [&]() {
			const bool bMasked = (_doDecoded.ui32Flags & MX_DOF_MASKED) != 0;
			if ( _oOperand.ui32Mask == MX_DV_NO_REGISTER ) {
				if ( bMasked && _doDecoded.rMask.ui32Id != CDisasmX86::MX_R_K0 ) { return false; }
			}
			else if ( !bMasked || _doDecoded.rMask.ui32Id != _oOperand.ui32Mask ) { return false; }
			return _oOperand.bZeroing == ((_doDecoded.ui32Flags & MX_DOF_ZEROING) != 0);
		};
		switch ( _oOperand.ui8Kind ) {
			case MX_OK_REGISTER : {
				return _doDecoded.ui8Kind == MX_DOK_REGISTER && _doDecoded.rRegister.ui32Id == _oOperand.ui32Register && fMaskOk();
			}
			case MX_OK_CONSTANT : {
				if ( _oOperand.vValue.ui8Terms ) { return false; }
				const uint64_t ui64Value = uint64_t( _oOperand.vValue.i64Constant );
				switch ( _doDecoded.ui8Kind ) {
					case MX_DOK_ADDRESS : {
						const uint32_t ui32Bits = AddressBits();
						return Fits( ui64Value, ui32Bits ) && ((ui64Value ^ _doDecoded.ui64Value) & Mask( ui32Bits )) == 0;
					}
					case MX_DOK_REGISTER : {}
					case MX_DOK_MEMORY : {}
					case MX_DOK_FAR_ADDRESS : {}
					case MX_DOK_ROUNDING : {}
					case MX_DOK_REGISTER_LIST : { return false; }
					default : {
						const uint32_t ui32Bits = _doDecoded.ui32SizeBits ? _doDecoded.ui32SizeBits : 64;
						return Fits( ui64Value, ui32Bits ) && ((ui64Value ^ _doDecoded.ui64Value) & Mask( ui32Bits )) == 0;
					}
				}
			}
			case MX_OK_FAR : {
				if ( _doDecoded.ui8Kind != MX_DOK_FAR_ADDRESS ) { return false; }
				const uint32_t ui32Bits = (_doDecoded.ui32SizeBits > 16) ? _doDecoded.ui32SizeBits - 16 : 32;
				const uint64_t ui64Off = uint64_t( _oOperand.vValue.i64Constant );
				return Fits( _oOperand.ui64Selector, 16 ) && ((_oOperand.ui64Selector ^ _doDecoded.ui64Selector) & 0xFFFF) == 0 &&
					Fits( ui64Off, ui32Bits ) && ((ui64Off ^ _doDecoded.ui64Value) & Mask( ui32Bits )) == 0;
			}
			case MX_OK_ROUNDING : {
				static const std::wstring s_wsNames[5] = { _DEC_WS_E8C8C02A_sae, _DEC_WS_94FBAA9E_rn_sae, _DEC_WS_DE4BB23F_rd_sae, _DEC_WS_83CB0C0D_ru_sae, _DEC_WS_019B9BDC_rz_sae };
				if ( _doDecoded.ui8Kind != MX_DOK_ROUNDING || _doDecoded.ui8Rounding >= 5 ) { return false; }
				return s_wsNames[_doDecoded.ui8Rounding] == _oOperand.wsText;
			}
			case MX_OK_MEMORY : {
				if ( _doDecoded.ui8Kind != MX_DOK_MEMORY ) { return false; }
				if ( _oOperand.ui32SizeBits && _oOperand.ui32SizeBits != _doDecoded.ui32SizeBits ) { return false; }
				const bool bBcst = (_doDecoded.ui32Flags & MX_DOF_BROADCAST) != 0;
				if ( _oOperand.ui16Broadcast ) {
					if ( !bBcst || (_oOperand.ui16Broadcast != 0xFFFF && _oOperand.ui16Broadcast != _doDecoded.ui8Broadcast) ) { return false; }
				}
				else if ( bBcst ) { return false; }
				if ( !fMaskOk() ) { return false; }
				const MX_DIS_MEMORY & dmMem = _doDecoded.mMemory;
				if ( _oOperand.ui32Segment != MX_DV_NO_REGISTER ) {
					if ( dmMem.rSegment.ui32Id != _oOperand.ui32Segment ) { return false; }
				}
				else {
					for ( uint8_t I = 0; I < _diInstruction.ui8PrefixCount && I < MX_DL_MAX_PREFIXES; ++I ) {
						if ( _diInstruction.pPrefixes[I].ui8Kind == MX_DPK_SEGMENT && !_diInstruction.pPrefixes[I].bIgnored ) { return false; }
					}
				}
				const uint32_t ui32Bits = dmMem.ui16AddressBits ? dmMem.ui16AddressBits : AddressBits();
				const MX_VALUE & vValue = _oOperand.vValue;
				const uint64_t ui64Disp = uint64_t( vValue.i64Constant );
				if ( dmMem.rBase.ui32Id == CDisasmX86::MX_R_RIP || dmMem.rBase.ui32Id == CDisasmX86::MX_R_EIP ) {
					if ( vValue.ui8Terms == 1 && vValue.tTerms[0].ui32Register == dmMem.rBase.ui32Id && vValue.tTerms[0].i64Scale == 1 ) {
						return ((ui64Disp - uint64_t( dmMem.i64Displacement )) & Mask( ui32Bits )) == 0 && Fits( ui64Disp, 32 );
					}
					if ( vValue.ui8Terms ) { return false; }
					return ((ui64Disp ^ dmMem.ui64Address) & Mask( ui32Bits )) == 0;
				}
				MX_TERM tDec[2];
				uint8_t ui8Dec = 0;
				auto fAddDec = [&]( uint32_t _ui32Reg, int64_t _i64Scale ) {
					for ( uint8_t I = 0; I < ui8Dec; ++I ) {
						if ( tDec[I].ui32Register == _ui32Reg ) {
							tDec[I].i64Scale += _i64Scale;
							return;
						}
					}
					tDec[ui8Dec].ui32Register = _ui32Reg;
					tDec[ui8Dec].i64Scale = _i64Scale;
					++ui8Dec;
				};
				if ( dmMem.rBase.ui32Id != MX_DV_NO_REGISTER ) { fAddDec( dmMem.rBase.ui32Id, 1 ); }
				if ( dmMem.rIndex.ui32Id != MX_DV_NO_REGISTER ) { fAddDec( dmMem.rIndex.ui32Id, dmMem.ui8Scale ? dmMem.ui8Scale : 1 ); }
				if ( ui8Dec != vValue.ui8Terms ) { return false; }
				for ( uint8_t I = 0; I < ui8Dec; ++I ) {
					bool bFound = false;
					for ( uint8_t J = 0; J < vValue.ui8Terms; ++J ) {
						bFound = bFound || (vValue.tTerms[J].ui32Register == tDec[I].ui32Register && vValue.tTerms[J].i64Scale == tDec[I].i64Scale);
					}
					if ( !bFound ) { return false; }
				}
				return Fits( ui64Disp, ui32Bits ) && ((ui64Disp - uint64_t( dmMem.i64Displacement )) & Mask( ui32Bits )) == 0;
			}
			default : { return false; }
		}
	}

	/**
	 * Determines whether decoded bytes say exactly what the line says.
	 *
	 * \param _lLine The line.
	 * \param _diInstruction The decoded instruction.
	 * \return Returns true if they match.
	 **/
	bool CAssemblerX86::Verify( const MX_LINE &_lLine, const MX_DIS_INSTRUCTION &_diInstruction ) const {
		std::vector<std::wstring> vNames;
		std::vector<uint8_t> vShown, vPrefixes, vShownLong;
		bool bFar = false;
		Names( _diInstruction, vNames, &vShown, &vPrefixes, &bFar, &vShownLong );
		if ( std::find( vNames.begin(), vNames.end(), _lLine.wsMnemonic ) == vNames.end() ) { return false; }
		for ( uint8_t I = 0; I < MX_LP_TOTAL; ++I ) {
			const bool bWritten = _lLine.ui8Prefixes[I] != 0;
			const bool bShown = std::find( vPrefixes.begin(), vPrefixes.end(), I ) != vPrefixes.end();
			if ( bWritten != bShown ) { return false; }
		}
		if ( bFar != _lLine.bFar ) {
			if ( _lLine.bFar ) { return false; }
			bool bSized = false;
			for ( const auto & oOp : _lLine.vOperands ) { bSized = bSized || (oOp.ui8Kind == MX_OK_MEMORY && oOp.ui32SizeBits) || oOp.ui8Kind == MX_OK_FAR; }
			if ( !bSized ) { return false; }
		}
		const size_t sCount = _lLine.vOperands.size();
		if ( sCount == _diInstruction.ui8ExplicitOperands ) {
			bool bSame = true;
			for ( size_t I = 0; I < sCount && bSame; ++I ) { bSame = SameOperand( _lLine.vOperands[I], _diInstruction.oOperands[I], _diInstruction ); }
			if ( bSame ) { return true; }
		}
		for ( const auto * pvList : { &vShown, &vShownLong } ) {
			if ( sCount != pvList->size() ) { continue; }
			bool bSame = true;
			for ( size_t I = 0; I < sCount && bSame; ++I ) { bSame = SameOperand( _lLine.vOperands[I], _diInstruction.oOperands[(*pvList)[I]], _diInstruction ); }
			if ( bSame ) { return true; }
		}
		return false;
	}

	/**
	 * Tries one template.
	 *
	 * \param _lLine The line.
	 * \param _tTemplate The template.
	 * \param _i16Immediate The immediate fixed by a pseudo-mnemonic, or -1.
	 * \param _dcContext The context.
	 * \param _dxVerifier The decoder that checks the results.
	 * \param _vModels Receives the encodings that check out.
	 * \param _ui32Reason Receives why nothing was made (an MX_DIS_ASM_ERRORS value), if it is more telling than before.
	 **/
	void CAssemblerX86::Try( const MX_LINE &_lLine, const MX_TEMPLATE &_tTemplate, int16_t _i16Immediate, const MX_DIS_CONTEXT &_dcContext,
		const CDisasmX86 &_dxVerifier, std::vector<MX_DIS_ASM_MODEL> &_vModels, uint32_t &_ui32Reason ) const {
		auto fReason = [&]( uint32_t _ui32Code ) {
			auto fRank = []( uint32_t _ui32C ) {
				switch ( _ui32C ) {
					case MX_DAE_OPERAND_COUNT : { return 1; }
					case MX_DAE_BAD_OPERAND : { return 2; }
					case MX_DAE_SIZE_MISMATCH : { return 3; }
					case MX_DAE_NOT_ACCEPTED : { return 4; }
					case MX_DAE_RANGE : {}
					case MX_DAE_TARGET_RANGE : { return 5; }
					default : { return 0; }
				}
			};
			if ( fRank( _ui32Code ) > fRank( _ui32Reason ) ) { _ui32Reason = _ui32Code; }
		};
		std::vector<const MX_OPERAND *> vUser;
		bool bRounding = false;
		for ( const auto & oOp : _lLine.vOperands ) {
			if ( oOp.ui8Kind == MX_OK_ROUNDING ) { bRounding = true; }
			else { vUser.push_back( &oOp ); }
		}
		if ( bRounding && _tTemplate.ui8Kind != MX_TK_EVEX ) { return fReason( MX_DAE_BAD_OPERAND ); }
		uint8_t ui8Map[MX_L_OPERANDS];
		size_t sMapped = 0;
		const uint8_t ui8PseudoSlot = (_i16Immediate >= 0 && _tTemplate.ui8Operands) ? uint8_t( _tTemplate.ui8Operands - 1 ) : 0xFF;
		{
			std::vector<uint8_t> vExplicit;
			for ( uint8_t I = 0; I < _tTemplate.ui8Operands; ++I ) {
				if ( I != ui8PseudoSlot ) { vExplicit.push_back( I ); }
			}
			if ( vUser.size() == vExplicit.size() ) {
				for ( size_t I = 0; I < vExplicit.size(); ++I ) { ui8Map[I] = vExplicit[I]; }
				sMapped = vExplicit.size();
			}
			else if ( vUser.size() == _tTemplate.ui8ShownCount ) {
				for ( size_t I = 0; I < _tTemplate.ui8ShownCount; ++I ) { ui8Map[I] = _tTemplate.ui8Shown[I]; }
				sMapped = _tTemplate.ui8ShownCount;
			}
			else if ( vUser.size() == _tTemplate.ui8ShownLongCount ) {
				for ( size_t I = 0; I < _tTemplate.ui8ShownLongCount; ++I ) { ui8Map[I] = _tTemplate.ui8ShownLong[I]; }
				sMapped = _tTemplate.ui8ShownLongCount;
			}
			else { return fReason( MX_DAE_OPERAND_COUNT ); }
			if ( sMapped > MX_L_OPERANDS ) { return fReason( MX_DAE_OPERAND_COUNT ); }
		}
		MX_FIELDS fFields;
		const MX_OPERAND * poMem = nullptr;
		const MX_OPERAND * poRel = nullptr;
		uint8_t ui8RelOff = 0, ui8RelSize = 0;
		uint8_t ui8ImmSize = 0;
		std::vector<uint32_t> vSegments;
		bool bEvexOnly = false;
		for ( size_t I = 0; I < sMapped; ++I ) {
			const MX_OPERAND & oOp = (*vUser[I]);
			const MX_SLOT & sSlot = _tTemplate.sSlots[ui8Map[I]];
			if ( oOp.ui32Mask != MX_DV_NO_REGISTER || oOp.bZeroing ) {
				if ( _tTemplate.ui8Kind != MX_TK_EVEX ) { return fReason( MX_DAE_BAD_OPERAND ); }
				if ( oOp.ui32Mask != MX_DV_NO_REGISTER ) { fFields.ui8Aaa = uint8_t( oOp.ui32Mask - CDisasmX86::MX_R_K0 ); }
				fFields.bZ = oOp.bZeroing;
			}
			if ( oOp.ui32Segment != MX_DV_NO_REGISTER && std::find( vSegments.begin(), vSegments.end(), oOp.ui32Segment ) == vSegments.end() ) { vSegments.push_back( oOp.ui32Segment ); }
			switch ( sSlot.ui8Kind ) {
				case MX_SK_REG : {}
				case MX_SK_RM : {}
				case MX_SK_VVVV : {}
				case MX_SK_OPREG : {}
				case MX_SK_IS4 : {
					if ( oOp.ui8Kind != MX_OK_REGISTER ) { return fReason( MX_DAE_BAD_OPERAND ); }
					if ( RegisterGroup( oOp.ui32Register ) != sSlot.ui8Class ) { return fReason( MX_DAE_BAD_OPERAND ); }
					uint8_t ui8Num = 0;
					bool bNeed = false, bNo = false;
					if ( !RegisterNumber( oOp.ui32Register, ui8Num, bNeed, bNo ) ) { return fReason( MX_DAE_BAD_OPERAND ); }
					fFields.bForceRex = fFields.bForceRex || bNeed;
					fFields.bNoRex = fFields.bNoRex || bNo;
					if ( ui8Num >= 16 ) { bEvexOnly = true; }
					switch ( sSlot.ui8Kind ) {
						case MX_SK_REG : { fFields.ui8Reg = ui8Num; break; }
						case MX_SK_RM : { fFields.ui8Rm = ui8Num; break; }
						case MX_SK_VVVV : { fFields.ui8Vvvv = ui8Num; break; }
						case MX_SK_OPREG : { fFields.ui8OpReg = ui8Num; break; }
						default : {
							if ( sSlot.ui8Offset >= MX_L_TAIL || ui8Num >= 16 ) { return fReason( MX_DAE_BAD_OPERAND ); }
							fFields.ui8Tail[sSlot.ui8Offset] = uint8_t( (fFields.ui8Tail[sSlot.ui8Offset] & 0x0F) | (ui8Num << 4) );
						}
					}
					break;
				}
				case MX_SK_MEM : {
					if ( oOp.ui8Kind != MX_OK_MEMORY ) { return fReason( MX_DAE_BAD_OPERAND ); }
					poMem = &oOp;
					if ( oOp.ui16Broadcast ) {
						if ( _tTemplate.ui8Kind != MX_TK_EVEX ) { return fReason( MX_DAE_BAD_OPERAND ); }
						fFields.bB = true;
					}
					break;
				}
				case MX_SK_IMM : {
					if ( oOp.ui8Kind != MX_OK_CONSTANT ) { return fReason( MX_DAE_BAD_OPERAND ); }
					if ( !Fits( uint64_t( oOp.vValue.i64Constant ), uint32_t( sSlot.ui8Size ) * 8 ) ) {
						fReason( MX_DAE_RANGE );
						if ( sSlot.ui8Size < 8 ) { return; }
					}
					for ( uint8_t B = 0; B < sSlot.ui8Size && sSlot.ui8Offset + B < MX_L_TAIL; ++B ) {
						fFields.ui8Tail[sSlot.ui8Offset+B] = uint8_t( uint64_t( oOp.vValue.i64Constant ) >> (B * 8) );
					}
					if ( !ui8ImmSize ) { ui8ImmSize = sSlot.ui8Size; }
					break;
				}
				case MX_SK_REL : {
					if ( oOp.ui8Kind != MX_OK_CONSTANT ) { return fReason( MX_DAE_BAD_OPERAND ); }
					if ( _lLine.bShort && sSlot.ui8Size != 1 ) { return fReason( MX_DAE_TARGET_RANGE ); }
					if ( _lLine.bNear && sSlot.ui8Size == 1 ) { return fReason( MX_DAE_BAD_OPERAND ); }
					poRel = &oOp;
					ui8RelOff = sSlot.ui8Offset;
					ui8RelSize = sSlot.ui8Size;
					break;
				}
				case MX_SK_MOFFS : {
					if ( oOp.ui8Kind != MX_OK_MEMORY || oOp.vValue.ui8Terms ) { return fReason( MX_DAE_BAD_OPERAND ); }
					if ( !Fits( uint64_t( oOp.vValue.i64Constant ), uint32_t( sSlot.ui8Size ) * 8 ) ) { return fReason( MX_DAE_RANGE ); }
					for ( uint8_t B = 0; B < sSlot.ui8Size && sSlot.ui8Offset + B < MX_L_TAIL; ++B ) {
						fFields.ui8Tail[sSlot.ui8Offset+B] = uint8_t( uint64_t( oOp.vValue.i64Constant ) >> (B * 8) );
					}
					break;
				}
				case MX_SK_FAR : {
					if ( oOp.ui8Kind != MX_OK_FAR ) { return fReason( MX_DAE_BAD_OPERAND ); }
					if ( !Fits( uint64_t( oOp.vValue.i64Constant ), uint32_t( sSlot.ui8Size ) * 8 ) || !Fits( oOp.ui64Selector, 16 ) ) { return fReason( MX_DAE_RANGE ); }
					for ( uint8_t B = 0; B < sSlot.ui8Size && sSlot.ui8Offset + B < MX_L_TAIL; ++B ) {
						fFields.ui8Tail[sSlot.ui8Offset+B] = uint8_t( uint64_t( oOp.vValue.i64Constant ) >> (B * 8) );
					}
					for ( uint8_t B = 0; B < 2 && uint32_t( sSlot.ui8Offset + sSlot.ui8Size + B ) < uint32_t( MX_L_TAIL ); ++B ) {
						fFields.ui8Tail[sSlot.ui8Offset+sSlot.ui8Size+B] = uint8_t( oOp.ui64Selector >> (B * 8) );
					}
					break;
				}
				default : {}
			}
		}
		if ( bEvexOnly && _tTemplate.ui8Kind != MX_TK_EVEX ) { return fReason( MX_DAE_BAD_OPERAND ); }
		if ( _i16Immediate >= 0 && ui8PseudoSlot < MX_L_OPERANDS ) {
			const MX_SLOT & sSlot = _tTemplate.sSlots[ui8PseudoSlot];
			if ( sSlot.ui8Offset < MX_L_TAIL ) { fFields.ui8Tail[sSlot.ui8Offset] = uint8_t( _i16Immediate ); }
		}
		static const uint8_t s_ui8PrefixBytes[MX_LP_TOTAL] = { 0xF0, 0xF3, 0xF2, 0xF2, 0xF3, 0xF2, 0x3E };
		uint8_t ui8Pre[8];
		uint8_t ui8PreCount = 0;
		for ( uint8_t ui8Order = 1; ui8Order <= MX_LP_TOTAL; ++ui8Order ) {
			for ( uint8_t I = 0; I < MX_LP_TOTAL; ++I ) {
				if ( _lLine.ui8Prefixes[I] == ui8Order && ui8PreCount < 6 ) { ui8Pre[ui8PreCount++] = s_ui8PrefixBytes[I]; }
			}
		}
		std::vector<MX_MEM_ENCODING> vMems;
		if ( poMem ) {
			EncodeMemory( (*poMem), _tTemplate, _dcContext.ui64Address, vMems );
			if ( vMems.empty() ) { return fReason( MX_DAE_BAD_OPERAND ); }
		}
		else { vMems.push_back( MX_MEM_ENCODING() ); }
		static const uint8_t s_ui8SegBytes[6] = { 0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65 };
		const uint32_t ui32SegVariants = uint32_t( vSegments.size() + 1 );
		const uint32_t ui32LlVariants = bRounding ? 4 : 1;
		const uint32_t ui32VexVariants = (_tTemplate.ui8Kind == MX_TK_VEX && _tTemplate.ui8Map == 1 && _tTemplate.ui8W == 0) ? 2 : 1;
		const uint64_t ui64AddrMask = Mask( AddressBits() );
		for ( const auto & meMem : vMems ) {
			for ( uint32_t ui32Seg = 0; ui32Seg < ui32SegVariants; ++ui32Seg ) {
				for ( uint32_t ui32Ll = 0; ui32Ll < ui32LlVariants; ++ui32Ll ) {
					for ( uint32_t ui32Vex = 0; ui32Vex < ui32VexVariants; ++ui32Vex ) {
						MX_FIELDS fNow = fFields;
						fNow.meMem = meMem;
						fNow.ui8PreCount = 0;
						for ( uint8_t I = 0; I < ui8PreCount; ++I ) { fNow.ui8Pre[fNow.ui8PreCount++] = ui8Pre[I]; }
						if ( ui32Seg != 0 ) {
							const uint32_t ui32SegIdx = vSegments[ui32Seg-1] - CDisasmX86::MX_R_ES;
							if ( ui32SegIdx >= 6 ) { continue; }
							fNow.ui8Pre[fNow.ui8PreCount++] = s_ui8SegBytes[ui32SegIdx];
						}
						if ( bRounding ) {
							fNow.bB = true;
							fNow.ui8Ll = uint8_t( ui32Ll );
						}
						fNow.bVex3 = ui32Vex == 1;
						uint8_t ui8Bytes[32] = {}, ui8TailPos = 0;
						const uint8_t ui8Len = Encode( m_ui32Architecture, _tTemplate, fNow, ui8Bytes, ui8TailPos );
						if ( !ui8Len || ui8Len > 15 ) { fReason( MX_DAE_BAD_OPERAND ); continue; }
						const uint64_t ui64Next = _dcContext.ui64Address + ui8Len;
						if ( meMem.bRipRelative ) {
							const int64_t i64Rel = int64_t( uint64_t( meMem.i64Target ) - ui64Next );
							if ( i64Rel < INT32_MIN || i64Rel > INT32_MAX ) {
								fReason( MX_DAE_RANGE );
								continue;
							}
							const uint8_t ui8DispPos = uint8_t( ui8TailPos - 4 );
							for ( uint8_t B = 0; B < 4; ++B ) { ui8Bytes[ui8DispPos+B] = uint8_t( uint64_t( i64Rel ) >> (B * 8) ); }
						}
						int64_t i64Jump = 0;
						if ( poRel ) {
							const uint64_t ui64Target = uint64_t( poRel->vValue.i64Constant );
							const int64_t i64Rel = int64_t( ((ui64Target - ui64Next) & ui64AddrMask) << (64 - AddressBits()) ) >> (64 - AddressBits());
							const int64_t i64Lim = int64_t( 1 ) << (ui8RelSize * 8 - 1);
							if ( i64Rel < -i64Lim || i64Rel >= i64Lim ) {
								fReason( MX_DAE_TARGET_RANGE );
								continue;
							}
							for ( uint8_t B = 0; B < ui8RelSize; ++B ) { ui8Bytes[ui8TailPos+ui8RelOff+B] = uint8_t( uint64_t( i64Rel ) >> (B * 8) ); }
							i64Jump = int64_t( ui64Target - _dcContext.ui64Address );
						}
						MX_DIS_INSTRUCTION diCheck;
						if ( !_dxVerifier.Decode( ui8Bytes, ui8Len, _dcContext, MX_DDL_INFO, diCheck ) || diCheck.ui8Size != ui8Len ) {
							fReason( (diCheck.ui32Errors & MX_DER_NOT_ACCEPTED) ? MX_DAE_NOT_ACCEPTED : MX_DAE_BAD_OPERAND );
							continue;
						}
						if ( diCheck.ui32Errors != MX_DER_NONE ) {
							fReason( (diCheck.ui32Errors & MX_DER_NOT_ACCEPTED) ? MX_DAE_NOT_ACCEPTED : MX_DAE_BAD_OPERAND );
							continue;
						}
						if ( !Verify( _lLine, diCheck ) ) {
							fReason( MX_DAE_BAD_OPERAND );
							continue;
						}
						MX_DIS_ASM_MODEL damModel;
						std::memcpy( damModel.ui8Code, ui8Bytes, ui8Len );
						std::memset( damModel.ui8Mask, 0xFF, ui8Len );
						damModel.ui8Size = ui8Len;
						damModel.ui32Form = uint32_t( _tTemplate.ui16Mnemonic );
						if ( (_tTemplate.ui8Kind == MX_TK_LEGACY && (_tTemplate.ui8W || _tTemplate.ui8Prefixes == MX_PS_66 || _tTemplate.ui8Prefixes == MX_PS_66_F2 || _tTemplate.ui8Prefixes == MX_PS_66_F3 || _tTemplate.ui8Prefixes == MX_PS_66_67)) ) {
							damModel.ui32Form |= 0x80000000U;
						}
						for ( uint8_t I = 0; I < diCheck.ui8ExplicitOperands; ++I ) {
							if ( diCheck.oOperands[I].ui8Kind == MX_DOK_MEMORY ) {
								damModel.ui32Form |= (diCheck.oOperands[I].ui32SizeBits & 0x0FFF) << 16;
								break;
							}
						}
						if ( poRel ) {
							damModel.ui32Flags |= MX_DAF_RELATIVE;
							damModel.i64JumpOffset = i64Jump;
							damModel.ui8JumpSize = ui8RelSize;
							damModel.ui8JumpPosition = uint8_t( ui8TailPos + ui8RelOff );
							damModel.ui32Flags |= (ui8RelSize == 1) ? MX_DAF_SHORT : MX_DAF_LONG;
						}
						if ( ui8ImmSize ) {
							damModel.ui8ConstantSize = ui8ImmSize;
							if ( !poRel ) { damModel.ui32Flags |= (ui8ImmSize == 1) ? MX_DAF_SHORT : MX_DAF_LONG; }
						}
						if ( diCheck.ui8FixupCount ) { damModel.ui32Flags |= MX_DAF_RELOCATABLE; }
						_vModels.push_back( damModel );
					}
				}
			}
		}
	}

}	// namespace mx
