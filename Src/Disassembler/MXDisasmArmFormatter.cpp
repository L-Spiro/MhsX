#include "MXDisasmArmFormatter.h"
#include "../Strings/MXStringDecoder.h"


namespace mx {

	CDisasmArmFormatter::CDisasmArmFormatter() {
	}
	CDisasmArmFormatter::~CDisasmArmFormatter() {
	}

	// == Functions.
	/**
	 * Formats an instruction.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text.
	 * \return Returns true if the instruction was formatted.
	 **/
	bool CDisasmArmFormatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( _diInstruction.ui8Size < 2 ) { return false; }
			const MX_NAMES & nNames = Names();
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
			if ( (_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) || ui32Mn == CDisasmArm::MX_M_INVALID || ui32Mn >= CDisasmArm::MX_M_TOTAL ) {
				AppendToken( _dtText, MnemonicName( CDisasmArm::MX_M_INVALID, MX_DCA_AS_DEFINED ), MX_DTK_MNEMONIC, MX_DHL_BAD );
				return true;
			}
			const uint32_t ui32W = _diInstruction.ui32Opcode;
			const bool bThumb = (_diInstruction.ui32Mode & MX_DM_THUMB) != 0;
			const uint8_t ui8Form = uint8_t( _diInstruction.ui32Form & 0xFF );
			const bool bNumeric = _dfoOptions.ui8RegisterNames == MX_DRN_NUMERIC;
			const uint8_t ui8RegCase = _dfoOptions.ui8RegisterCase;
			const bool bPseudo = (_dfoOptions.ui64Flags & MX_DFO_PSEUDO_INSTRUCTIONS) != 0;

			uint8_t ui8Ops[MX_DL_MAX_OPERANDS];
			uint8_t ui8Count = 0;
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) { ui8Ops[ui8Count++] = I; }
			auto fKeep = [&]( std::initializer_list<uint8_t> _ilKeep ) {
				ui8Count = 0;
				for ( uint8_t ui8K : _ilKeep ) {
					if ( ui8K < _diInstruction.ui8OperandCount ) { ui8Ops[ui8Count++] = ui8K; }
				}
			};

			bool bS = false;
			if ( bThumb ) {
				switch ( ui8Form ) {
					case CDisasmArm::MX_F_T_SHIFT : {}
					case CDisasmArm::MX_F_T_ADD3 : {}
					case CDisasmArm::MX_F_T_ADDI3 : { bS = true; break; }
					case CDisasmArm::MX_F_T_IMM8 : {}
					case CDisasmArm::MX_F_T_ALU : { bS = ui32Mn != CDisasmArm::MX_M_CMP && ui32Mn != CDisasmArm::MX_M_CMN && ui32Mn != CDisasmArm::MX_M_TST; break; }
					default : {}
				}
			}
			else {
				switch ( ui8Form ) {
					case CDisasmArm::MX_F_DP : {}
					case CDisasmArm::MX_F_DP_MOV : {}
					case CDisasmArm::MX_F_SHIFT : {}
					case CDisasmArm::MX_F_MUL : {}
					case CDisasmArm::MX_F_MLA : {}
					case CDisasmArm::MX_F_MULL : {
						bS = (ui32W & (1U << 20)) != 0 && ui32Mn != CDisasmArm::MX_M_UMAAL && (ui32Mn <= CDisasmArm::MX_M_SMLAL);
						break;
					}
					default : {}
				}
			}

			bool bAdr = false;
			bool bUser = false;
			if ( bPseudo ) {
				if ( !bThumb && ui32W == 0xE1A00000 ) {
					ui32Mn = CDisasmArm::MX_M_NOP;
					ui8Count = 0;
				}
				else if ( bThumb && ui32W == 0x46C0 ) {
					ui32Mn = CDisasmArm::MX_M_NOP;
					ui8Count = 0;
				}
				else if ( !bThumb && ui8Form == CDisasmArm::MX_F_LSM && ((ui32W >> 16) & 0xF) == CDisasmArm::MX_R_SP && (ui32W & (1U << 21)) && !(ui32W & (1U << 22)) &&
					(ui32Mn == CDisasmArm::MX_M_STMDB || ui32Mn == CDisasmArm::MX_M_LDM) ) {
					ui32Mn = ui32Mn == CDisasmArm::MX_M_STMDB ? CDisasmArm::MX_M_PUSH : CDisasmArm::MX_M_POP;
					fKeep( { 1 } );
				}
				else if ( !bThumb && ui8Form == CDisasmArm::MX_F_LS && ((ui32W >> 16) & 0xF) == CDisasmArm::MX_R_SP && !(ui32W & (1U << 25)) && (ui32W & 0xFFF) == 4 &&
					((ui32Mn == CDisasmArm::MX_M_STR && (ui32W & 0x01A00000) == 0x01200000) || (ui32Mn == CDisasmArm::MX_M_LDR && (ui32W & 0x01A00000) == 0x00800000)) ) {
					bAdr = false;
					ui32Mn = ui32Mn == CDisasmArm::MX_M_STR ? CDisasmArm::MX_M_PUSH : CDisasmArm::MX_M_POP;
					ui8Count = 0;
				}
				else if ( ui8Form == CDisasmArm::MX_F_VLDM && ((ui32W >> 16) & 0xF) == CDisasmArm::MX_R_SP && (ui32W & (1U << 21)) &&
					(ui32Mn == CDisasmArm::MX_M_VSTMDB || ui32Mn == CDisasmArm::MX_M_VLDMIA) ) {
					ui32Mn = ui32Mn == CDisasmArm::MX_M_VSTMDB ? CDisasmArm::MX_M_VPUSH : CDisasmArm::MX_M_VPOP;
					fKeep( { 1 } );
				}
				else if ( (ui8Form == CDisasmArm::MX_F_T_ADR && _diInstruction.oOperands[1].rRegister.ui32Id == CDisasmArm::MX_R_PC) ||
					(ui8Form == CDisasmArm::MX_F_DP && !bS && _diInstruction.ui8OperandCount >= 4 && _diInstruction.oOperands[3].ui8Kind == MX_DOK_IMMEDIATE &&
					(_diInstruction.oOperands[3].ui32Flags & MX_DOF_ADDRESS_ONLY) && ((ui32W >> 12) & 0xF) != CDisasmArm::MX_R_PC) ) {
					bAdr = true;
				}
			}
			if ( !bThumb && ui8Form == CDisasmArm::MX_F_LSM && (ui32W & (1U << 22)) ) { bUser = true; }

			std::wstring wsMn;
			if ( bAdr ) {
				wsMn = nNames.swsAdr;
				ApplyCase( wsMn, 0, _dfoOptions.ui8MnemonicCase );
			}
			else { wsMn = MnemonicName( ui32Mn, _dfoOptions.ui8MnemonicCase ); }
			if ( bS ) {
				std::wstring wsSuffix = nNames.swsS;
				ApplyCase( wsSuffix, 0, _dfoOptions.ui8MnemonicCase );
				wsMn += wsSuffix;
			}
			if ( _diInstruction.ui8Condition != MX_DC_ALWAYS && _diInstruction.ui8RawCondition < 14 && _diInstruction.ui8RawCondition < nNames.vConditions.size() ) {
				std::wstring wsCond = nNames.vConditions[_diInstruction.ui8RawCondition];
				ApplyCase( wsCond, 0, _dfoOptions.ui8MnemonicCase );
				wsMn += wsCond;
			}
			if ( ui8Form >= CDisasmArm::MX_F_V3 && ui8Form <= CDisasmArm::MX_F_VCVT ) {
				const uint32_t ui32Dst = (_diInstruction.ui32Form >> 8) & 0xF, ui32Src = (_diInstruction.ui32Form >> 12) & 0xF;
				if ( ui32Dst < nNames.vTypes.size() ) {
					std::wstring wsT = nNames.vTypes[ui32Dst];
					if ( ui8Form == CDisasmArm::MX_F_VCVT && ui32Src < nNames.vTypes.size() ) { wsT += nNames.vTypes[ui32Src]; }
					ApplyCase( wsT, 0, _dfoOptions.ui8MnemonicCase );
					wsMn += wsT;
				}
			}
			else if ( ui8Form == CDisasmArm::MX_F_VMOV_DR ) {
				std::wstring wsT = nNames.swsVmov32;
				ApplyCase( wsT, 0, _dfoOptions.ui8MnemonicCase );
				wsMn += wsT;
			}
			AppendToken( _dtText, wsMn, MX_DTK_MNEMONIC, ui8Highlight );
			if ( !ui8Count && !bAdr && ui32Mn != CDisasmArm::MX_M_PUSH && ui32Mn != CDisasmArm::MX_M_POP ) { return true; }

			std::wstring wsPart;
			if ( (_dfoOptions.ui64Flags & MX_DFO_TAB_ARGUMENTS) && _dtText.wsText.size() < _dfoOptions.ui8OperandColumn ) {
				wsPart.assign( _dfoOptions.ui8OperandColumn - _dtText.wsText.size(), L' ' );
			}
			else { wsPart.push_back( L' ' ); }
			AppendToken( _dtText, wsPart, MX_DTK_TEXT );
			auto fText = [&]( wchar_t _wcChar, uint8_t _ui8Kind, uint8_t _ui8Op, uint8_t _ui8Hl = MX_DHL_PLAIN ) {
				AppendToken( _dtText, std::wstring( 1, _wcChar ), _ui8Kind, _ui8Hl, _ui8Op );
			};
			auto fSep = [&]( uint8_t _ui8Op ) {
				AppendToken( _dtText, std::wstring( 1, L',' ), MX_DTK_SEPARATOR, MX_DHL_PLAIN, _ui8Op );
				if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT ); }
			};
			auto fReg = [&]( uint32_t _ui32Id, uint8_t _ui8Op, uint8_t _ui8Hl = MX_DHL_PLAIN ) {
				AppendToken( _dtText, RegisterName( _ui32Id, ui8RegCase, bNumeric ), MX_DTK_REGISTER, _ui8Hl, _ui8Op );
			};
			auto fImm = [&]( uint64_t _ui64Value, uint32_t _ui32Bits, bool _bSigned, uint8_t _ui8Op, uint8_t _ui8Hl = MX_DHL_PLAIN, bool _bMark = true ) {
				std::wstring wsNum;
				if ( _bMark && (_dfoOptions.ui64Flags & MX_DFO_IMMEDIATE_MARK) ) { wsNum.push_back( L'#' ); }
				FormatNumber( _ui64Value, _ui32Bits, _bSigned, true, _dfoOptions, wsNum );
				AppendToken( _dtText, wsNum, MX_DTK_IMMEDIATE, _ui8Hl, _ui8Op );
			};
			auto fKeyword = [&]( std::wstring _wsKey, uint8_t _ui8Op ) {
				ApplyCase( _wsKey, 0, _dfoOptions.ui8KeywordCase );
				AppendToken( _dtText, _wsKey, MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Op );
			};
			auto fShift = [&]( const MX_DIS_SHIFT &_dsShift, uint8_t _ui8Op, uint8_t _ui8Hl ) {
				if ( _dsShift.ui8Kind == MX_DSH_NONE ) { return; }
				fSep( _ui8Op );
				uint32_t ui32K = 0;
				switch ( _dsShift.ui8Kind ) {
					case MX_DSH_LSR : { ui32K = 1; break; }
					case MX_DSH_ASR : { ui32K = 2; break; }
					case MX_DSH_ROR : { ui32K = 3; break; }
					case MX_DSH_RRX : { ui32K = 4; break; }
					default : {}
				}
				if ( ui32K < nNames.vShifts.size() ) { fKeyword( nNames.vShifts[ui32K], _ui8Op ); }
				if ( ui32K == 4 ) { return; }
				AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
				if ( _dsShift.rAmount.Valid() ) { fReg( _dsShift.rAmount.ui32Id, _ui8Op, _ui8Hl ); }
				else { fImm( _dsShift.ui8Amount, 8, false, _ui8Op, _ui8Hl ); }
			};
			auto fList = [&]( const MX_DIS_OPERAND &_doOp, uint8_t _ui8Op ) {
				fText( L'{', MX_DTK_TEXT, _ui8Op );
				const uint32_t ui32First = _doOp.rRegister.ui32Id;
				const bool bVfp = ui32First != CDisasmArm::MX_R_R0;
				bool bFirst = true;
				for ( uint32_t J = 0; J < 32; ++J ) {
					if ( !(_doOp.ui64RegisterList & (1ULL << J)) ) { continue; }
					uint32_t ui32End = J;
					if ( bVfp ) {
						while ( ui32End + 1 < 32 && (_doOp.ui64RegisterList & (1ULL << (ui32End + 1))) ) { ++ui32End; }
					}
					if ( !bFirst ) { fSep( _ui8Op ); }
					bFirst = false;
					fReg( ui32First + J, _ui8Op );
					if ( ui32End != J ) {
						fText( L'-', MX_DTK_TEXT, _ui8Op );
						fReg( ui32First + ui32End, _ui8Op );
						J = ui32End;
					}
				}
				fText( L'}', MX_DTK_TEXT, _ui8Op );
				if ( bUser ) { fText( L'^', MX_DTK_TEXT, _ui8Op ); }
			};
			auto fMem = [&]( const MX_DIS_OPERAND &_doOp, uint8_t _ui8Op ) {
				const MX_DIS_MEMORY & dmMem = _doOp.mMemory;
				const bool bPost = (dmMem.ui32Flags & MX_DMF_POST_INDEXED) != 0;
				const bool bWb = (_doOp.ui32Flags & MX_DOF_WRITEBACK) != 0;
				fText( L'[', MX_DTK_MEMORY_OPEN, _ui8Op, MX_DHL_MEMORY );
				fReg( dmMem.rBase.ui32Id, _ui8Op, MX_DHL_MEMORY );
				if ( bPost ) { fText( L']', MX_DTK_MEMORY_CLOSE, _ui8Op, MX_DHL_MEMORY ); }
				if ( dmMem.rIndex.Valid() ) {
					fSep( _ui8Op );
					if ( _doOp.ui32Flags & MX_DOF_NEGATED ) { fText( L'-', MX_DTK_TEXT, _ui8Op, MX_DHL_MEMORY ); }
					fReg( dmMem.rIndex.ui32Id, _ui8Op, MX_DHL_MEMORY );
					fShift( _doOp.sShift, _ui8Op, MX_DHL_MEMORY );
				}
				else if ( dmMem.i64Displacement || bPost || bWb ) {
					fSep( _ui8Op );
					fImm( uint64_t( dmMem.i64Displacement ), 32, true, _ui8Op, MX_DHL_MEMORY );
				}
				if ( !bPost ) {
					fText( L']', MX_DTK_MEMORY_CLOSE, _ui8Op, MX_DHL_MEMORY );
					if ( bWb ) { fText( L'!', MX_DTK_TEXT, _ui8Op, MX_DHL_MEMORY ); }
				}
			};

			if ( bAdr ) {
				const uint8_t ui8Last = uint8_t( _diInstruction.ui8OperandCount - 1 );
				fReg( _diInstruction.oOperands[0].rRegister.ui32Id, 0 );
				fSep( ui8Last );
				AppendAddress( _diInstruction.oOperands[ui8Last].ui64Value, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, ui8Last );
				return true;
			}
			if ( (ui32Mn == CDisasmArm::MX_M_PUSH || ui32Mn == CDisasmArm::MX_M_POP) && !ui8Count ) {
				fText( L'{', MX_DTK_TEXT, 0 );
				fReg( _diInstruction.oOperands[0].rRegister.ui32Id, 0 );
				fText( L'}', MX_DTK_TEXT, 0 );
				return true;
			}

			for ( uint8_t I = 0; I < ui8Count; ++I ) {
				const uint8_t ui8Op = ui8Ops[I];
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[ui8Op];
				if ( I ) { fSep( ui8Op ); }
				switch ( doOp.ui8Kind ) {
					case MX_DOK_REGISTER : {
						fReg( doOp.rRegister.ui32Id, ui8Op );
						if ( doOp.i16Lane >= 0 ) {
							std::wstring wsLane( 1, L'[' );
							wsLane += std::to_wstring( doOp.i16Lane );
							wsLane.push_back( L']' );
							AppendToken( _dtText, wsLane, MX_DTK_TEXT, MX_DHL_PLAIN, ui8Op );
						}
						if ( ui8Form == CDisasmArm::MX_F_MSR && I == 0 ) {
							std::wstring wsF( 1, L'_' );
							const uint64_t ui64Mask = (ui8Count > 1) ? _diInstruction.oOperands[ui8Ops[1]].ui64Value : 0;
							for ( uint32_t J = 0; J < 4 && J < nNames.swsFields.size(); ++J ) {
								if ( ui64Mask & (8U >> J) ) { wsF.push_back( nNames.swsFields[J] ); }
							}
							ApplyCase( wsF, 0, ui8RegCase );
							AppendToken( _dtText, wsF, MX_DTK_REGISTER, MX_DHL_PLAIN, ui8Op );
							++I;
						}
						if ( doOp.ui32Flags & MX_DOF_WRITEBACK ) { fText( L'!', MX_DTK_TEXT, ui8Op ); }
						fShift( doOp.sShift, ui8Op, MX_DHL_PLAIN );
						break;
					}
					case MX_DOK_IMMEDIATE : {
						if ( ui8Form == CDisasmArm::MX_F_VCMPZ ) {
							std::wstring wsZ( (_dfoOptions.ui64Flags & MX_DFO_IMMEDIATE_MARK) ? 1 : 0, L'#' );
							wsZ += nNames.swsZero;
							AppendToken( _dtText, wsZ, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
							break;
						}
						std::wstring wsNum;
						uint8_t ui8Token = MX_DTK_IMMEDIATE;
						bool bAddress = false;
						if ( OperandOverride( _diInstruction, ui8Op, doOp.ui64Value, doOp.ui32SizeBits, _dfoOptions, _pdsSymbols, wsNum, ui8Token, bAddress ) ) {
							AppendToken( _dtText, wsNum, ui8Token, MX_DHL_PLAIN, ui8Op );
							break;
						}
						fImm( doOp.ui64Value, doOp.ui32SizeBits ? doOp.ui32SizeBits : 32, false, ui8Op );
						break;
					}
					case MX_DOK_MEMORY : {
						fMem( doOp, ui8Op );
						break;
					}
					case MX_DOK_ADDRESS : {
						AppendAddress( doOp.ui64Value, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, ui8Op );
						break;
					}
					case MX_DOK_REGISTER_LIST : {
						fList( doOp, ui8Op );
						break;
					}
					case MX_DOK_OPTION : {
						switch ( doOp.ui64Selector ) {
							case CDisasmArm::MX_OK_COPROCESSOR : {
								std::wstring wsP = nNames.swsCoproc;
								wsP += std::to_wstring( doOp.ui64Value );
								ApplyCase( wsP, 0, ui8RegCase );
								AppendToken( _dtText, wsP, MX_DTK_KEYWORD, MX_DHL_PLAIN, ui8Op );
								break;
							}
							case CDisasmArm::MX_OK_OPCODE : {
								AppendToken( _dtText, std::to_wstring( doOp.ui64Value ), MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
								break;
							}
							case CDisasmArm::MX_OK_IFLAGS : {
								std::wstring wsF;
								for ( uint32_t J = 0; J < 3 && J < nNames.swsIflags.size(); ++J ) {
									if ( doOp.ui64Value & (4U >> J) ) { wsF.push_back( nNames.swsIflags[J] ); }
								}
								fKeyword( wsF, ui8Op );
								break;
							}
							case CDisasmArm::MX_OK_ENDIAN : {
								std::vector<CSecureWString> vE;
								AddNames( nNames.swsEndian, vE );
								if ( doOp.ui64Value < vE.size() ) { fKeyword( std::wstring( vE[size_t( doOp.ui64Value )] ), ui8Op ); }
								break;
							}
							case CDisasmArm::MX_OK_LDC_OPTION : {
								fText( L'{', MX_DTK_TEXT, ui8Op );
								AppendToken( _dtText, std::to_wstring( doOp.ui64Value ), MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
								fText( L'}', MX_DTK_TEXT, ui8Op );
								break;
							}
							case CDisasmArm::MX_OK_ROTATE : {
								if ( nNames.vShifts.size() > 3 ) { fKeyword( std::wstring( nNames.vShifts[3] ), ui8Op ); }
								AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
								fImm( doOp.ui64Value, 8, false, ui8Op );
								break;
							}
							default : {
								fImm( doOp.ui64Value, 8, false, ui8Op );
								break;
							}
						}
						break;
					}
					default : {}
				}
			}
			return true;
		}
		catch ( ... ) {
			_dtText.Clear();
			return false;
		}
	}

	/**
	 * Gets the default options.
	 *
	 * \return Returns the options.
	 **/
	MX_DIS_FORMAT_OPTIONS CDisasmArmFormatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoRet;
		dfoRet.ui32Syntax = MX_DSY_NATIVE;
		dfoRet.ui8HexStyle = MX_DHS_C;
		dfoRet.ui8MnemonicCase = MX_DCA_LOWER;
		dfoRet.ui8RegisterCase = MX_DCA_LOWER;
		dfoRet.ui8KeywordCase = MX_DCA_LOWER;
		dfoRet.ui8HexCase = MX_DCA_UPPER;
		dfoRet.i32NegativeLimit = INT32_MIN;
		dfoRet.ui8RegisterNames = MX_DRN_ABI;
		dfoRet.ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_HIGHLIGHT_OPERANDS |
			MX_DFO_DUMP | MX_DFO_PSEUDO_INSTRUCTIONS | MX_DFO_SIGNED_IMMEDIATES | MX_DFO_STRING_COMMENTS | MX_DFO_IMMEDIATE_MARK;
		return dfoRet;
	}

	/**
	 * Gets the decoded names (decoded once, on first use).
	 *
	 * \return Returns the names.
	 **/
	const CDisasmArmFormatter::MX_NAMES & CDisasmArmFormatter::Names() {
		static const MX_NAMES nNamesStatic = []() {
			MX_NAMES nNames;
			try {
				AddNames( _DEC_WS_F1983E2A_____AND_EOR_SUB_RSB_ADD_ADC_SBC_RSC_TST_TEQ_CMP_CMN_ORR_MOV_BIC_MVN_LSL_LSR_ASR_ROR_RRX_NOP_MUL_MLA_UMAAL_UMULL_UMLAL_SMULL_SMLAL_SMLABB_SMLATB_SMLABT_SMLATT_SMLAWB_SMLAWT_SMULWB_SMULWT_SMLALBB_SMLALTB_SMLALBT_SMLALTT_SMULBB_SMULTB_SMULBT_SMULTT_MRS_MSR_BX_BXJ_BLX_CLZ_QADD_QSUB_QDADD_QDSUB_BKPT_SWP_SWPB_LDREX_STREX_LDREXB_STREXB_LDREXH_STREXH_LDREXD_STREXD_LDR_STR_LDRB_STRB_LDRT_STRT_LDRBT_STRBT_LDRH_STRH_LDRSB_LDRSH_LDRD_STRD_LDM_LDMIB_LDMDA_LDMDB_STM_STMIB_STMDA_STMDB_PUSH_POP_B_BL_SVC_CDP_CDP2_LDC_LDC2_STC_STC2, nNames.vMnemonics );
				AddNames( _DEC_WS_7B64A911_LDCL_LDC2L_STCL_STC2L_MCR_MCR2_MRC_MRC2_MCRR_MCRR2_MRRC_MRRC2_PLD_CPSIE_CPSID_CPS_SETEND_RFEIA_RFEIB_RFEDA_RFEDB_SRSIA_SRSIB_SRSDA_SRSDB_CLREX_YIELD_WFE_WFI_SEV_PKHBT_PKHTB_SSAT_USAT_SSAT16_USAT16_REV_REV16_REVSH_SEL_SXTAB16_SXTB16_SXTAB_SXTB_SXTAH_SXTH_UXTAB16_UXTB16_UXTAB_UXTB_UXTAH_UXTH_SADD16_SASX_SSAX_SSUB16_SADD8_SSUB8_QADD16_QASX_QSAX_QSUB16_QADD8_QSUB8_SHADD16_SHASX_SHSAX_SHSUB16_SHADD8_SHSUB8_UADD16_UASX_USAX_USUB16_UADD8_USUB8_UQADD16_UQASX_UQSAX_UQSUB16_UQADD8_UQSUB8_UHADD16_UHASX_UHSAX_UHSUB16_UHADD8_UHSUB8_SMLAD_SMLADX_SMUAD_SMUADX_SMLSD_SMLSDX_SMUSD_SMUSDX_SMLALD_SMLALDX_SMLSLD_SMLSLDX, nNames.vMnemonics );
				AddNames( _DEC_WS_DF97AB94_SMMLA_SMMLAR_SMMUL_SMMULR_SMMLS_SMMLSR_USAD8_USADA8_UDF_VMLA_VMLS_VNMLS_VNMLA_VMUL_VNMUL_VADD_VSUB_VDIV_VMOV_VABS_VNEG_VSQRT_VCMP_VCMPE_VCVT_VCVTR_VMRS_VMSR_VLDR_VSTR_VLDMIA_VLDMDB_VSTMIA_VSTMDB_VPUSH_VPOP_FLDMIAX_FLDMDBX_FSTMIAX_FSTMDBX_NEG_ADR, nNames.vMnemonics );
				AddNames( _DEC_WS_FC9445C3_r0_r1_r2_r3_r4_r5_r6_r7_r8_r9_r10_r11_r12_sp_lr_pc, nNames.vRegisters );
				AddNames( _DEC_WS_B311D2B1_eq_ne_cs_cc_mi_pl_vs_vc_hi_ls_ge_lt_gt_le_al, nNames.vConditions );
				AddNames( _DEC_WS_1BB5BC1E_lsl_lsr_asr_ror_rrx, nNames.vShifts );
				AddNames( _DEC_WS_C23061D8_cpsr_spsr_APSR_nzcv, nNames.vStatus );
				AddNames( _DEC_WS_8DF1540E_fpsid_fpscr_vfp2_vfp3_vfp4_vfp5_mvfr1_mvfr0_fpexc_fpinst_fpinst2_vfp11_vfp12_vfp13_vfp14_vfp15, nNames.vVfpSystem );
				AddNames( _DEC_WS_539845A7__f32__f64__s32__u32, nNames.vTypes );
				nNames.swsS = _DEC_WS_1B0ECF0B_s;
				nNames.swsFields = _DEC_WS_5AE362D6_fsxc;
				nNames.swsIflags = _DEC_WS_A6BA6C86_aif;
				nNames.swsEndian = _DEC_WS_A1E067A6_le_be;
				nNames.swsCoproc = _DEC_WS_82079EB1_p;
				nNames.swsCoprocReg = _DEC_WS_06B9DF6F_c;
				nNames.swsVfpS = _DEC_WS_1B0ECF0B_s;
				nNames.swsVfpD = _DEC_WS_98DD4ACC_d;
				nNames.swsVmov32 = _DEC_WS_F12E8648__32;
				nNames.swsZero = _DEC_WS_F6F40502_0_0;
				nNames.swsAdr = _DEC_WS_9F69843C_ADR;
			}
			catch ( ... ) {}
			return nNames;
		}();
		return nNamesStatic;
	}

	/**
	 * Gets the name of a register.
	 *
	 * \param _ui32Id The CDisasmArm::MX_REGISTERS ID.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \param _bNumeric True to write R13, R14, and R15 instead of SP, LR, and PC.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmArmFormatter::RegisterName( uint32_t _ui32Id, uint8_t _ui8Case, bool _bNumeric ) {
		const MX_NAMES & nNames = Names();
		std::wstring wsRet;
		if ( _ui32Id < 16 ) {
			if ( _bNumeric || _ui32Id >= nNames.vRegisters.size() ) {
				wsRet.push_back( L'r' );
				wsRet += std::to_wstring( _ui32Id );
			}
			else { wsRet = nNames.vRegisters[_ui32Id]; }
		}
		else if ( _ui32Id >= CDisasmArm::MX_R_CPSR && _ui32Id <= CDisasmArm::MX_R_APSR_NZCV ) {
			const size_t sIdx = _ui32Id - CDisasmArm::MX_R_CPSR;
			if ( sIdx < nNames.vStatus.size() ) { wsRet = nNames.vStatus[sIdx]; }
			if ( _ui32Id == CDisasmArm::MX_R_APSR_NZCV ) { return wsRet; }
		}
		else if ( _ui32Id >= CDisasmArm::MX_R_S0 && _ui32Id < CDisasmArm::MX_R_S0 + 32 ) {
			wsRet = nNames.swsVfpS;
			wsRet += std::to_wstring( _ui32Id - CDisasmArm::MX_R_S0 );
		}
		else if ( _ui32Id >= CDisasmArm::MX_R_D0 && _ui32Id < CDisasmArm::MX_R_D0 + 32 ) {
			wsRet = nNames.swsVfpD;
			wsRet += std::to_wstring( _ui32Id - CDisasmArm::MX_R_D0 );
		}
		else if ( _ui32Id >= CDisasmArm::MX_R_FPSID && _ui32Id < CDisasmArm::MX_R_FPSID + 16 ) {
			const size_t sIdx = _ui32Id - CDisasmArm::MX_R_FPSID;
			if ( sIdx < nNames.vVfpSystem.size() ) { wsRet = nNames.vVfpSystem[sIdx]; }
		}
		else if ( _ui32Id >= CDisasmArm::MX_R_CR0 && _ui32Id < CDisasmArm::MX_R_CR0 + 16 ) {
			wsRet = nNames.swsCoprocReg;
			wsRet += std::to_wstring( _ui32Id - CDisasmArm::MX_R_CR0 );
		}
		if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		return wsRet;
	}

	/**
	 * Gets the name of a mnemonic.
	 *
	 * \param _ui32Mnemonic The CDisasmArm::MX_MNEMONICS.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmArmFormatter::MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		std::wstring wsRet;
		if ( _ui32Mnemonic < nNames.vMnemonics.size() ) { wsRet = nNames.vMnemonics[_ui32Mnemonic]; }
		if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		return wsRet;
	}

	/**
	 * Appends an address, or the symbol at it.
	 *
	 * \param _ui64Address The address.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText The text.
	 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasmArmFormatter::AppendAddress( uint64_t _ui64Address, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand ) {
		if ( _pdsSymbols && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) ) {
			CSecureWString swsName;
			int64_t i64Offset = 0;
			if ( _pdsSymbols->AddressToSymbol( _ui64Address, swsName, i64Offset ) && swsName.size() && i64Offset == 0 ) {
				AppendToken( _dtText, swsName, MX_DTK_SYMBOL, _ui8Highlight, _ui8Operand );
				return;
			}
		}
		std::wstring wsNum;
		MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
		dfoCopy.ui64Flags |= MX_DFO_LEADING_ZEROS;
		FormatNumber( _ui64Address, 32, false, false, dfoCopy, wsNum );
		AppendToken( _dtText, wsNum, MX_DTK_ADDRESS, _ui8Highlight, _ui8Operand );
	}

	/**
	 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
	 *
	 * \param _swsNames The names.
	 * \param _vList The list.
	 **/
	void CDisasmArmFormatter::AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList ) {
		CSecureWString swsCur;
		for ( size_t I = 0; I <= _swsNames.size(); ++I ) {
			if ( I == _swsNames.size() || _swsNames[I] == L'|' ) {
				_vList.push_back( swsCur );
				swsCur.clear();
			}
			else { swsCur.push_back( _swsNames[I] ); }
		}
	}

}	// namespace mx
