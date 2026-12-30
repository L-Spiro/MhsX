#include "MXDisasmMipsFormatter.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmPs2VuFormatter.h"


namespace mx {

	CDisasmMipsFormatter::CDisasmMipsFormatter( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_MIPS_I ? uint32_t( MX_DA_MIPS_I ) : uint32_t( MX_DA_R5900 ) ) {
	}
	CDisasmMipsFormatter::~CDisasmMipsFormatter() {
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
	bool CDisasmMipsFormatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( _diInstruction.ui8Size < 4 ) { return false; }
			const MX_NAMES & nNames = Names();
			const uint32_t ui32Word = _diInstruction.ui32Opcode;
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
			if ( (_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) || ui32Mn == CDisasmMips::MX_M_INVALID || ui32Mn >= CDisasmMips::MX_M_TOTAL ) {
				AppendToken( _dtText, MnemonicName( CDisasmMips::MX_M_INVALID, MX_DCA_AS_DEFINED ), MX_DTK_MNEMONIC, MX_DHL_BAD );
				return true;
			}
			const bool bNumeric = _dfoOptions.ui8RegisterNames == MX_DRN_NUMERIC;
			const uint8_t ui8RegCase = _dfoOptions.ui8RegisterCase;
			const uint32_t ui32Rs = (ui32Word >> 21) & 0x1F;
			const uint32_t ui32Rt = (ui32Word >> 16) & 0x1F;

			uint8_t ui8Ops[MX_DL_MAX_OPERANDS];
			uint8_t ui8Count = 0;
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) { ui8Ops[ui8Count++] = I; }
			auto fKeep = [&]( std::initializer_list<uint8_t> _ilKeep ) {
				ui8Count = 0;
				for ( uint8_t ui8K : _ilKeep ) {
					if ( ui8K < _diInstruction.ui8OperandCount ) { ui8Ops[ui8Count++] = ui8K; }
				}
			};
			if ( _dfoOptions.ui64Flags & MX_DFO_PSEUDO_INSTRUCTIONS ) {
				switch ( ui32Mn ) {
					case CDisasmMips::MX_M_SLL : {
						if ( ui32Word == 0 ) {
							ui32Mn = CDisasmMips::MX_M_NOP;
							ui8Count = 0;
						}
						break;
					}
					case CDisasmMips::MX_M_ADDU : {}
					case CDisasmMips::MX_M_OR : {}
					case CDisasmMips::MX_M_DADDU : {
						if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_MOVE;
							fKeep( { 0, 1 } );
						}
						else if ( ui32Rs == 0 ) {
							ui32Mn = CDisasmMips::MX_M_MOVE;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_ADDIU : {}
					case CDisasmMips::MX_M_ORI : {
						if ( ui32Rs == 0 ) {
							ui32Mn = CDisasmMips::MX_M_LI;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BEQ : {
						if ( ui32Rs == 0 && ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_B;
							fKeep( { 2 } );
						}
						else if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_BEQZ;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BNE : {
						if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_BNEZ;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BEQL : {
						if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_BEQZL;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BNEL : {
						if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_BNEZL;
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BGEZ : {
						if ( ui32Rs == 0 ) {
							ui32Mn = CDisasmMips::MX_M_B;
							fKeep( { 1 } );
						}
						break;
					}
					case CDisasmMips::MX_M_BGEZAL : {
						if ( ui32Rs == 0 ) {
							ui32Mn = CDisasmMips::MX_M_BAL;
							fKeep( { 1 } );
						}
						break;
					}
					case CDisasmMips::MX_M_SUB : {}
					case CDisasmMips::MX_M_SUBU : {}
					case CDisasmMips::MX_M_DSUB : {}
					case CDisasmMips::MX_M_DSUBU : {
						if ( ui32Rs == 0 ) {
							switch ( ui32Mn ) {
								case CDisasmMips::MX_M_SUB : { ui32Mn = CDisasmMips::MX_M_NEG; break; }
								case CDisasmMips::MX_M_SUBU : { ui32Mn = CDisasmMips::MX_M_NEGU; break; }
								case CDisasmMips::MX_M_DSUB : { ui32Mn = CDisasmMips::MX_M_DNEG; break; }
								default : { ui32Mn = CDisasmMips::MX_M_DNEGU; break; }
							}
							fKeep( { 0, 2 } );
						}
						break;
					}
					case CDisasmMips::MX_M_NOR : {
						if ( ui32Rt == 0 ) {
							ui32Mn = CDisasmMips::MX_M_NOT;
							fKeep( { 0, 1 } );
						}
						break;
					}
					default : {}
				}
			}

			const bool bVu = ui32Mn >= CDisasmMips::MX_M_VU;
			std::wstring wsMn;
			if ( bVu ) {
				wsMn = CDisasmPs2VuFormatter::OperationName( ui32Word, uint8_t( ui32Mn - CDisasmMips::MX_M_VU ), uint8_t( (_diInstruction.ui32Form >> 8) & 0xFF ), true, _dfoOptions.ui8MnemonicCase );
			}
			else {
				wsMn = MnemonicName( ui32Mn, _dfoOptions.ui8MnemonicCase );
				const bool bInterlock = (ui32Mn == CDisasmMips::MX_M_QMFC2 || ui32Mn == CDisasmMips::MX_M_QMTC2 || ui32Mn == CDisasmMips::MX_M_CFC2 || ui32Mn == CDisasmMips::MX_M_CTC2) &&
					m_ui32Architecture == MX_DA_R5900 && (ui32Word & 1);
				if ( bInterlock ) {
					std::wstring wsSuffix = nNames.swsInterlock;
					ApplyCase( wsSuffix, 0, _dfoOptions.ui8MnemonicCase );
					wsMn += wsSuffix;
				}
			}
			AppendToken( _dtText, wsMn, MX_DTK_MNEMONIC, ui8Highlight );

			std::vector<std::wstring> vGte;
			if ( _diInstruction.ui32Form == CDisasmMips::MX_F_GTE ) {
				const uint32_t ui32Cmd = ui32Word & 0x1FFFFFF;
				if ( ui32Mn == CDisasmMips::MX_M_MVMVA ) {
					if ( nNames.vGteMx.size() >= 4 ) { vGte.push_back( nNames.vGteMx[(ui32Cmd >> 17) & 3] ); }
					if ( nNames.vGteV.size() >= 4 ) { vGte.push_back( nNames.vGteV[(ui32Cmd >> 15) & 3] ); }
					if ( nNames.vGteCv.size() >= 4 ) { vGte.push_back( nNames.vGteCv[(ui32Cmd >> 13) & 3] ); }
				}
				if ( ui32Cmd & (1U << 19) ) { vGte.push_back( nNames.swsSf ); }
				if ( ui32Cmd & (1U << 10) ) { vGte.push_back( nNames.swsLm ); }
				if ( vGte.empty() ) { return true; }
			}
			else if ( !ui8Count ) { return true; }

			std::wstring wsPart;
			if ( (_dfoOptions.ui64Flags & MX_DFO_TAB_ARGUMENTS) && _dtText.wsText.size() < _dfoOptions.ui8OperandColumn ) {
				wsPart.assign( _dfoOptions.ui8OperandColumn - _dtText.wsText.size(), L' ' );
			}
			else { wsPart.push_back( L' ' ); }
			AppendToken( _dtText, wsPart, MX_DTK_TEXT );
			auto fSep = [&]( uint8_t _ui8Op ) {
				AppendToken( _dtText, std::wstring( 1, L',' ), MX_DTK_SEPARATOR, MX_DHL_PLAIN, _ui8Op );
				if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT ); }
			};

			if ( !vGte.empty() ) {
				for ( size_t I = 0; I < vGte.size(); ++I ) {
					if ( I ) { fSep( 0 ); }
					std::wstring wsKey = vGte[I];
					ApplyCase( wsKey, 0, _dfoOptions.ui8KeywordCase );
					AppendToken( _dtText, wsKey, MX_DTK_KEYWORD, MX_DHL_PLAIN, 0 );
				}
				return true;
			}
			if ( bVu ) {
				CDisasmPs2VuFormatter::AppendOperands( _diInstruction, ui32Word, uint8_t( ui32Mn - CDisasmMips::MX_M_VU ), uint8_t( (_diInstruction.ui32Form >> 8) & 0xFF ),
					0, _diInstruction.ui8ExplicitOperands, _dfoOptions, _pdsSymbols, _dtText );
				return true;
			}

			for ( uint8_t I = 0; I < ui8Count; ++I ) {
				const uint8_t ui8Op = ui8Ops[I];
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[ui8Op];
				if ( I ) { fSep( ui8Op ); }
				switch ( doOp.ui8Kind ) {
					case MX_DOK_REGISTER : {
						AppendToken( _dtText, RegisterName( doOp.rRegister.ui32Id, ui8RegCase, bNumeric, m_ui32Architecture, doOp.i16Lane ), MX_DTK_REGISTER, MX_DHL_PLAIN, ui8Op );
						break;
					}
					case MX_DOK_IMMEDIATE : {
						std::wstring wsNum;
						uint8_t ui8Token = MX_DTK_IMMEDIATE;
						bool bAddress = false;
						if ( OperandOverride( _diInstruction, ui8Op, doOp.ui64Value, doOp.ui32SizeBits, _dfoOptions, _pdsSymbols, wsNum, ui8Token, bAddress ) ) {
							AppendToken( _dtText, wsNum, ui8Token, MX_DHL_PLAIN, ui8Op );
							break;
						}
						FormatNumber( doOp.ui64Value, doOp.ui32SizeBits ? doOp.ui32SizeBits : 32, (doOp.ui32Flags & MX_DOF_SIGNED) != 0, true, _dfoOptions, wsNum );
						AppendToken( _dtText, wsNum, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
						break;
					}
					case MX_DOK_MEMORY : {
						const MX_DIS_MEMORY & dmMem = doOp.mMemory;
						std::wstring wsNum;
						uint8_t ui8Token = MX_DTK_IMMEDIATE;
						bool bAddress = false;
						bool bDone = false;
						if ( OperandOverride( _diInstruction, ui8Op, uint64_t( dmMem.i64Displacement ), 16, _dfoOptions, _pdsSymbols, wsNum, ui8Token, bAddress ) ) {
							AppendToken( _dtText, wsNum, ui8Token, MX_DHL_MEMORY, ui8Op );
							bDone = true;
						}
						if ( !bDone && (dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN) && _pdsSymbols && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) ) {
							CSecureWString swsName;
							int64_t i64Off = 0;
							if ( _pdsSymbols->AddressToSymbol( dmMem.ui64Address, swsName, i64Off ) && swsName.size() && i64Off == 0 ) {
								AppendToken( _dtText, swsName, MX_DTK_SYMBOL, MX_DHL_MEMORY, ui8Op );
								bDone = true;
							}
						}
						if ( !bDone ) {
							if ( dmMem.i64Displacement == 0 ) { wsNum.push_back( L'0' ); }
							else { FormatNumber( uint64_t( dmMem.i64Displacement ), 16, true, false, _dfoOptions, wsNum ); }
							AppendToken( _dtText, wsNum, MX_DTK_IMMEDIATE, MX_DHL_MEMORY, ui8Op );
						}
						AppendToken( _dtText, std::wstring( 1, L'(' ), MX_DTK_MEMORY_OPEN, MX_DHL_MEMORY, ui8Op );
						AppendToken( _dtText, RegisterName( dmMem.rBase.ui32Id, ui8RegCase, bNumeric, m_ui32Architecture ), MX_DTK_REGISTER, MX_DHL_MEMORY, ui8Op );
						AppendToken( _dtText, std::wstring( 1, L')' ), MX_DTK_MEMORY_CLOSE, MX_DHL_MEMORY, ui8Op );
						break;
					}
					case MX_DOK_ADDRESS : {
						CDisasmPs2VuFormatter::AppendAddress( doOp.ui64Value, 32, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, ui8Op );
						break;
					}
					case MX_DOK_OPTION : {
						std::wstring wsOpt;
						if ( ui32Mn == CDisasmMips::MX_M_CACHE && doOp.ui64Value < nNames.vCacheOps.size() && nNames.vCacheOps[size_t( doOp.ui64Value )].size() ) {
							wsOpt = nNames.vCacheOps[size_t( doOp.ui64Value )];
							ApplyCase( wsOpt, 0, _dfoOptions.ui8KeywordCase );
							AppendToken( _dtText, wsOpt, MX_DTK_KEYWORD, MX_DHL_PLAIN, ui8Op );
						}
						else {
							FormatNumber( doOp.ui64Value, 8, false, true, _dfoOptions, wsOpt );
							AppendToken( _dtText, wsOpt, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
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
	MX_DIS_FORMAT_OPTIONS CDisasmMipsFormatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoRet;
		dfoRet.ui32Syntax = MX_DSY_GNU;
		dfoRet.ui8HexStyle = MX_DHS_C;
		dfoRet.ui8MnemonicCase = MX_DCA_LOWER;
		dfoRet.ui8RegisterCase = MX_DCA_LOWER;
		dfoRet.ui8KeywordCase = MX_DCA_LOWER;
		dfoRet.ui8HexCase = MX_DCA_UPPER;
		dfoRet.i32NegativeLimit = INT32_MIN;
		dfoRet.ui8RegisterNames = MX_DRN_ABI;
		dfoRet.ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_HIGHLIGHT_OPERANDS |
			MX_DFO_DUMP | MX_DFO_PSEUDO_INSTRUCTIONS | MX_DFO_SIGNED_IMMEDIATES | MX_DFO_STRING_COMMENTS;
		return dfoRet;
	}

	/**
	 * Gets the decoded names (decoded once, on first use).
	 *
	 * \return Returns the names.
	 **/
	const CDisasmMipsFormatter::MX_NAMES & CDisasmMipsFormatter::Names() {
		static const MX_NAMES nNamesStatic = []() {
			MX_NAMES nNames;
			try {
				AddNames( _DEC_WS_9B23A00A_____SLL_SRL_SRA_SLLV_SRLV_SRAV_JR_JALR_MOVZ_MOVN_SYSCALL_BREAK_SYNC_SYNC_P_MFHI_MTHI_MFLO_MTLO_DSLLV_DSRLV_DSRAV_MULT_MULTU_DIV_DIVU_ADD_ADDU_SUB_SUBU_AND_OR_XOR_NOR_MFSA_MTSA_SLT_SLTU_DADD_DADDU_DSUB_DSUBU_TGE_TGEU_TLT_TLTU_TEQ_TNE_DSLL_DSRL_DSRA_DSLL32_DSRL32_DSRA32_BLTZ_BGEZ_BLTZL_BGEZL_TGEI_TGEIU_TLTI_TLTIU_TEQI_TNEI_BLTZAL_BGEZAL_BLTZALL_BGEZALL_MTSAB_MTSAH_J_JAL_BEQ_BNE_BLEZ_BGTZ_ADDI_ADDIU_SLTI_SLTIU_ANDI_ORI_XORI_LUI_BEQL_BNEL_BLEZL_BGTZL_DADDI_DADDIU_LDL_LDR_LQ_SQ_LB_LH_LWL_LW_LBU_LHU_LWR_LWU_SB_SH_SWL_SW_SDL_SDR_SWR_CACHE_LWC1_PREF_LQC2_LD_SWC1_SQC2_SD_LWC2_SWC2_MADD_MADDU_PLZCW_MFHI1_MTHI1_MFLO1_MTLO1_MULT1_MULTU1_DIV1_DIVU1_MADD1_MADDU1_PMFHL_LW_PMFHL_UW_PMFHL_SLW_PMFHL_LH, nNames.vMnemonics );
				AddNames( _DEC_WS_627F3517_PMFHL_SH_PMTHL_LW_PSLLH_PSRLH_PSRAH_PSLLW_PSRLW_PSRAW_PADDW_PSUBW_PCGTW_PMAXW_PADDH_PSUBH_PCGTH_PMAXH_PADDB_PSUBB_PCGTB_PADDSW_PSUBSW_PEXTLW_PPACW_PADDSH_PSUBSH_PEXTLH_PPACH_PADDSB_PSUBSB_PEXTLB_PPACB_PEXT5_PPAC5_PABSW_PCEQW_PMINW_PADSBH_PABSH_PCEQH_PMINH_PCEQB_PADDUW_PSUBUW_PEXTUW_PADDUH_PSUBUH_PEXTUH_PADDUB_PSUBUB_PEXTUB_QFSRV_PMADDW_PSLLVW_PSRLVW_PMSUBW_PMFHI_PMFLO_PINTH_PMULTW_PDIVW_PCPYLD_PMADDH_PHMADH_PAND_PXOR_PMSUBH_PHMSBH_PEXEH_PREVH_PMULTH_PDIVBW_PEXEW_PROT3W_PMADDUW_PSRAVW_PMTHI_PMTLO_PINTEH_PMULTUW_PDIVUW_PCPYUD_POR_PNOR_PEXCH_PCPYH_PEXCW_MFC0_MTC0_BC0F_BC0T_BC0FL_BC0TL_TLBR_TLBWI_TLBWR_TLBP_ERET_EI_DI_RFE_MFBPC_MFIAB_MFIABM_MFDAB_MFDABM_MFDVB_MFDVBM_MTBPC_MTIAB_MTIABM_MTDAB, nNames.vMnemonics );
				AddNames( _DEC_WS_75747A50_MTDABM_MTDVB_MTDVBM_MFPS_MFPC_MTPS_MTPC_MFC1_CFC1_MTC1_CTC1_BC1F_BC1T_BC1FL_BC1TL_ADD_S_SUB_S_MUL_S_DIV_S_SQRT_S_ABS_S_MOV_S_NEG_S_RSQRT_S_ADDA_S_SUBA_S_MULA_S_MADD_S_MSUB_S_MADDA_S_MSUBA_S_CVT_W_S_MAX_S_MIN_S_CVT_S_W_ADD_D_SUB_D_MUL_D_DIV_D_ABS_D_MOV_D_NEG_D_CVT_S_D_CVT_D_S_CVT_D_W_CVT_W_D_C_F_S_C_UN_S_C_EQ_S_C_UEQ_S_C_OLT_S_C_ULT_S_C_OLE_S_C_ULE_S_C_SF_S_C_NGLE_S_C_SEQ_S_C_NGL_S_C_LT_S_C_NGE_S_C_LE_S_C_NGT_S_C_F_D_C_UN_D_C_EQ_D_C_UEQ_D_C_OLT_D_C_ULT_D_C_OLE_D_C_ULE_D_C_SF_D_C_NGLE_D_C_SEQ_D_C_NGL_D_C_LT_D_C_NGE_D_C_LE_D_C_NGT_D_QMFC2_CFC2_QMTC2_CTC2_BC2F_BC2T_BC2FL_BC2TL_MFC2_MTC2_RTPS_NCLIP_OP_DPCS_INTPL_MVMVA_NCDS_CDP_NCDT_NCCS_CC_NCS_NCT_SQR_DCPL_DPCT_AVSZ3_AVSZ4_RTPT_GPF_GPL_NCCT_NOP, nNames.vMnemonics );
				AddNames( _DEC_WS_6C495909_MOVE_LI_B_BAL_BEQZ_BNEZ_BEQZL_BNEZL_NEGU_NEG_NOT_DNEGU_DNEG_LA, nNames.vMnemonics );
				AddNames( _DEC_WS_EEEF1828_zero_at_v0_v1_a0_a1_a2_a3_t0_t1_t2_t3_t4_t5_t6_t7_s0_s1_s2_s3_s4_s5_s6_s7_t8_t9_k0_k1_gp_sp_fp_ra, nNames.vGpr );
				AddNames( _DEC_WS_10E1C654_Index_Random_EntryLo0_EntryLo1_Context_PageMask_Wired__7_BadVAddr_Count_EntryHi_Compare_Status_Cause_EPC_PRId_Config__17__18__19__20__21__22_BadPAddr_Debug_Perf__26__27_TagLo_TagHi_ErrorEPC__31, nNames.vCop0Ee );
				AddNames( _DEC_WS_AE0C57E5_Index_Random_EntryLo_BPC_Context_BDA_TAR_DCIC_BadVAddr_BDAM_EntryHi_BPCM_Status_Cause_EPC_PRId__16__17__18__19__20__21__22__23__24__25__26__27__28__29__30__31, nNames.vCop0R3000 );
				AddNames( _DEC_WS_E9B33A10_bpc_iab_iabm_dab_dabm_dvb_dvbm, nNames.vDebug );
				AddNames( _DEC_WS_1D0B2D89_pccr_pcr0_pcr1, nNames.vPerf );
				AddNames( _DEC_WS_79A90298_VXY0_VZ0_VXY1_VZ1_VXY2_VZ2_RGBC_OTZ_IR0_IR1_IR2_IR3_SXY0_SXY1_SXY2_SXYP_SZ0_SZ1_SZ2_SZ3_RGB0_RGB1_RGB2_RES1_MAC0_MAC1_MAC2_MAC3_IRGB_ORGB_LZCS_LZCR, nNames.vGteData );
				AddNames( _DEC_WS_09C921B5_RT11RT12_RT13RT21_RT22RT23_RT31RT32_RT33_TRX_TRY_TRZ_L11L12_L13L21_L22L23_L31L32_L33_RBK_GBK_BBK_LR1LR2_LR3LG1_LG2LG3_LB1LB2_LB3_RFC_GFC_BFC_OFX_OFY_H_DQA_DQB_ZSF3_ZSF4_FLAG, nNames.vGteControl );
				AddNames( _DEC_WS_B739ED45_ixltg_ixldt_bxlbt__ixstg_ixsdt_bxsbt_ixin___bhinbt_ihin_bfh__ifl__dxltg_dxldt_dxstg_dxsdt_dxwbin__dxin__dhwbin__dhin__dhwoin___, nNames.vCacheOps );
				AddNames( _DEC_WS_DC75EB43_rt_llm_lcm_mx3, nNames.vGteMx );
				AddNames( _DEC_WS_60D01461_v0_v1_v2_ir, nNames.vGteV );
				AddNames( _DEC_WS_BD5B1612_tr_bk_fc_none, nNames.vGteCv );
				AddNames( _DEC_WS_10DE0029_hi_lo_pc_hi1_lo1_sa, nNames.vSpecial );
				nNames.swsFpr = _DEC_WS_76D32BE0_f;
				nNames.swsFcr = _DEC_WS_43C046F4_fcr;
				nNames.swsInterlock = _DEC_WS_7EB0C22F__i;
				nNames.swsSf = _DEC_WS_E11AFCA7_sf;
				nNames.swsLm = _DEC_WS_BB922BB1_lm;
			}
			catch ( ... ) {}
			return nNames;
		}();
		return nNamesStatic;
	}

	/**
	 * Gets the name of a register.
	 *
	 * \param _ui32Id The CDisasmMips::MX_REGISTERS (or CDisasmPs2Vu::MX_REGISTERS) ID.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \param _bNumeric True for numbers ($4) rather than ABI names (a0).
	 * \param _ui32Architecture The instruction set (COP0 names differ).
	 * \param _i16Lane The selected field of a VU register, or -1.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmMipsFormatter::RegisterName( uint32_t _ui32Id, uint8_t _ui8Case, bool _bNumeric, uint32_t _ui32Architecture, int16_t _i16Lane ) {
		std::wstring wsRet;
		try {
			if ( _ui32Id >= CDisasmPs2Vu::MX_R_VF0 && _ui32Id <= CDisasmPs2Vu::MX_R_PC ) { return CDisasmPs2VuFormatter::RegisterName( _ui32Id, _i16Lane, _ui8Case ); }
			const MX_NAMES & nNames = Names();
			auto fNumber = [&]( const CSecureWString &_swsPrefix, uint32_t _ui32Value ) {
				wsRet.push_back( L'$' );
				wsRet += _swsPrefix;
				wsRet += std::to_wstring( _ui32Value );
			};
			auto fList = [&]( const std::vector<CSecureWString> &_vList, uint32_t _ui32Index ) {
				if ( _ui32Index < _vList.size() ) { wsRet = _vList[_ui32Index]; }
			};
			if ( _ui32Id < 32 ) {
				if ( _bNumeric ) { fNumber( CSecureWString(), _ui32Id ); }
				else { fList( nNames.vGpr, _ui32Id ); }
			}
			else if ( _ui32Id >= CDisasmMips::MX_R_HI && _ui32Id <= CDisasmMips::MX_R_SA ) { fList( nNames.vSpecial, _ui32Id - CDisasmMips::MX_R_HI ); }
			else if ( _ui32Id >= CDisasmMips::MX_R_FPR0 && _ui32Id < CDisasmMips::MX_R_FPR0 + 32 ) {
				if ( _bNumeric ) { fNumber( nNames.swsFpr, _ui32Id - CDisasmMips::MX_R_FPR0 ); }
				else {
					wsRet = nNames.swsFpr;
					wsRet += std::to_wstring( _ui32Id - CDisasmMips::MX_R_FPR0 );
				}
			}
			else if ( _ui32Id >= CDisasmMips::MX_R_FCR0 && _ui32Id < CDisasmMips::MX_R_FCR0 + 32 ) {
				if ( _bNumeric ) { fNumber( CSecureWString(), _ui32Id - CDisasmMips::MX_R_FCR0 ); }
				else {
					wsRet = nNames.swsFcr;
					wsRet += std::to_wstring( _ui32Id - CDisasmMips::MX_R_FCR0 );
				}
			}
			else if ( _ui32Id == CDisasmMips::MX_R_FACC ) {
				wsRet = CDisasmPs2VuFormatter::Names().swsAcc;
			}
			else if ( _ui32Id >= CDisasmMips::MX_R_COP0 && _ui32Id < CDisasmMips::MX_R_COP0 + 32 ) {
				if ( _bNumeric ) { fNumber( CSecureWString(), _ui32Id - CDisasmMips::MX_R_COP0 ); }
				else { fList( _ui32Architecture == MX_DA_MIPS_I ? nNames.vCop0R3000 : nNames.vCop0Ee, _ui32Id - CDisasmMips::MX_R_COP0 ); }
			}
			else if ( _ui32Id >= CDisasmMips::MX_R_BPC && _ui32Id <= CDisasmMips::MX_R_DVBM ) { fList( nNames.vDebug, _ui32Id - CDisasmMips::MX_R_BPC ); }
			else if ( _ui32Id >= CDisasmMips::MX_R_PCCR && _ui32Id <= CDisasmMips::MX_R_PCR1 ) { fList( nNames.vPerf, _ui32Id - CDisasmMips::MX_R_PCCR ); }
			else if ( _ui32Id >= CDisasmMips::MX_R_GTE_DATA && _ui32Id < CDisasmMips::MX_R_GTE_DATA + 32 ) {
				if ( _bNumeric ) { fNumber( CSecureWString(), _ui32Id - CDisasmMips::MX_R_GTE_DATA ); }
				else { fList( nNames.vGteData, _ui32Id - CDisasmMips::MX_R_GTE_DATA ); }
			}
			else if ( _ui32Id >= CDisasmMips::MX_R_GTE_CONTROL && _ui32Id < CDisasmMips::MX_R_GTE_CONTROL + 32 ) {
				if ( _bNumeric ) { fNumber( CSecureWString(), _ui32Id - CDisasmMips::MX_R_GTE_CONTROL ); }
				else { fList( nNames.vGteControl, _ui32Id - CDisasmMips::MX_R_GTE_CONTROL ); }
			}
			if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		}
		catch ( ... ) { wsRet.clear(); }
		return wsRet;
	}

	/**
	 * Gets the name of a mnemonic.
	 *
	 * \param _ui32Mnemonic The CDisasmMips::MX_MNEMONICS value (below MX_M_VU).
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmMipsFormatter::MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) {
		std::wstring wsRet;
		try {
			const MX_NAMES & nNames = Names();
			if ( _ui32Mnemonic >= nNames.vMnemonics.size() ) { return wsRet; }
			wsRet = nNames.vMnemonics[_ui32Mnemonic];
			if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		}
		catch ( ... ) { wsRet.clear(); }
		return wsRet;
	}

	/**
	 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
	 *
	 * \param _swsNames The names.
	 * \param _vList The list.
	 **/
	void CDisasmMipsFormatter::AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList ) {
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
