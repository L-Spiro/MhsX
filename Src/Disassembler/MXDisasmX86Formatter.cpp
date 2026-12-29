#include "MXDisasmX86Formatter.h"
#include "../Strings/MXStringDecoder.h"


namespace mx {

	CDisasmX86Formatter::CDisasmX86Formatter( uint32_t _ui32Architecture ) :
		m_ui32Architecture( (_ui32Architecture == MX_DA_X86_16 || _ui32Architecture == MX_DA_X86_32) ? _ui32Architecture : uint32_t( MX_DA_X86_64 ) ) {
	}
	CDisasmX86Formatter::~CDisasmX86Formatter() {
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
	bool CDisasmX86Formatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( !_diInstruction.ui8Size || _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_INVALID || _diInstruction.ui32Mnemonic >= CDisasmX86::MX_M_TOTAL ) { return false; }
			const uint32_t ui32Mnemonic = _diInstruction.ui32Mnemonic;
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			const bool bString = (_diInstruction.ui64Groups & MX_DG_STRING) != 0;
			uint8_t ui8LastRep = 0;
			for ( uint8_t I = 0; I < _diInstruction.ui8PrefixCount; ++I ) {
				if ( _diInstruction.pPrefixes[I].ui8Kind == MX_DPK_REP || _diInstruction.pPrefixes[I].ui8Kind == MX_DPK_REPNE ) { ui8LastRep = _diInstruction.pPrefixes[I].ui8Kind; }
			}
			const bool bLock = _diInstruction.HasPrefix( MX_DPK_LOCK );
			if ( ui8LastRep && !bString ) {
				bool bMemDest = _diInstruction.ui8ExplicitOperands && _diInstruction.oOperands[0].ui8Kind == MX_DOK_MEMORY;
				bool bMemAny = bMemDest || (_diInstruction.ui8ExplicitOperands > 1 && _diInstruction.oOperands[1].ui8Kind == MX_DOK_MEMORY);
				uint32_t ui32Hle = MX_K_TOTAL;
				if ( (bLock && bMemDest) || (ui32Mnemonic == CDisasmX86::MX_M_XCHG && bMemAny) ) { ui32Hle = ui8LastRep == MX_DPK_REPNE ? MX_K_XACQUIRE : MX_K_XRELEASE; }
				else if ( ui32Mnemonic == CDisasmX86::MX_M_MOV && bMemDest && ui8LastRep == MX_DPK_REP ) {
					const uint32_t ui32Op = _diInstruction.ui32Opcode;
					if ( ui32Op == 0x88 || ui32Op == 0x89 || ui32Op == 0xC6 || ui32Op == 0xC7 ) { ui32Hle = MX_K_XRELEASE; }
				}
				if ( ui32Hle != MX_K_TOTAL ) { AppendToken( _dtText, Keyword( ui32Hle, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX ); }
			}
			if ( bLock ) {
				AppendToken( _dtText, Keyword( MX_K_LOCK, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX );
			}
			if ( ui8LastRep == MX_DPK_REPNE && !bString && BndCapable( _diInstruction ) ) {
				AppendToken( _dtText, Keyword( MX_K_BND, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX );
			}
			if ( (ui32Mnemonic == CDisasmX86::MX_M_JMP || ui32Mnemonic == CDisasmX86::MX_M_CALL) && (_diInstruction.ui32FlowFlags & MX_DFF_INDIRECT) ) {
				uint32_t ui32Seg = MX_DV_NO_REGISTER;
				for ( uint8_t I = 0; I < _diInstruction.ui8PrefixCount; ++I ) {
					if ( _diInstruction.pPrefixes[I].ui8Kind == MX_DPK_SEGMENT ) { ui32Seg = _diInstruction.pPrefixes[I].ui32Value; }
				}
				if ( ui32Seg == CDisasmX86::MX_R_DS ) { AppendToken( _dtText, Keyword( MX_K_NOTRACK, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX ); }
			}
			if ( ui8LastRep == MX_DPK_REP && ui32Mnemonic == CDisasmX86::MX_M_RET && _diInstruction.ui32Opcode == 0xC3 ) {
				AppendToken( _dtText, Keyword( MX_K_REP, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX );
			}
			if ( bString && ui8LastRep ) {
				const bool bCompare = (_diInstruction.ui64Groups & MX_DG_COMPARE) != 0;
				uint32_t ui32Rep = ui8LastRep == MX_DPK_REPNE ? MX_K_REPNE : MX_K_REP;
				if ( bCompare && ui8LastRep == MX_DPK_REP ) { ui32Rep = MX_K_REPE; }
				AppendToken( _dtText, Keyword( ui32Rep, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_PREFIX );
			}
			const bool bStringForm = bString && _diInstruction.ui8ExplicitOperands;
			bool bShort = false;
			if ( (bStringForm || ui32Mnemonic == CDisasmX86::MX_M_XLAT) && (_dfoOptions.ui64Flags & MX_DFO_SHORT_STRING_FORMS) ) {
				bShort = true;
				for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
					const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
					if ( doOp.ui8Kind != MX_DOK_MEMORY ) { continue; }
					if ( (doOp.mMemory.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(doOp.mMemory.ui32Flags & MX_DMF_DEFAULT_SEGMENT) ) { bShort = false; }
					if ( doOp.mMemory.ui16AddressBits != ((_diInstruction.ui32Form >> 16) & 0xFF) ) { bShort = false; }
				}
			}
			uint32_t ui32Name = ui32Mnemonic;
			if ( ui32Mnemonic == CDisasmX86::MX_M_JMPF ) { ui32Name = CDisasmX86::MX_M_JMP; }
			else if ( ui32Mnemonic == CDisasmX86::MX_M_CALLF ) { ui32Name = CDisasmX86::MX_M_CALL; }
			std::wstring wsMnemonic;
			uint8_t ui8Shown = _diInstruction.ui8ExplicitOperands;
			if ( (_dfoOptions.ui64Flags & MX_DFO_PSEUDO_INSTRUCTIONS) && PseudoName( _diInstruction, _dfoOptions.ui8MnemonicCase, wsMnemonic ) ) {
				for ( uint8_t I = ui8Shown; I--; ) {
					if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_IMMEDIATE ) {
						ui8Shown = I;
						break;
					}
				}
			}
			else { wsMnemonic = MnemonicName( ui32Name, _dfoOptions.ui8MnemonicCase ); }
			if ( bStringForm && !bShort && wsMnemonic.size() > 1 ) { wsMnemonic.pop_back(); }
			const wchar_t wcSuffix = ui32Mnemonic == CDisasmX86::MX_M_XLAT ? (bShort ? L'B' : wchar_t( 0 )) : SizeSuffix( _diInstruction );
			if ( wcSuffix ) {
				wsMnemonic.push_back( wcSuffix );
				ApplyCase( wsMnemonic, wsMnemonic.size() - 1, _dfoOptions.ui8MnemonicCase );
			}
			AppendToken( _dtText, wsMnemonic, MX_DTK_MNEMONIC, ui8Highlight );
			if ( (_diInstruction.ui32Errors & MX_DER_TRUNCATED) || !_diInstruction.ui8ExplicitOperands || bShort ) { return true; }
			if ( (ui32Mnemonic == CDisasmX86::MX_M_AAM || ui32Mnemonic == CDisasmX86::MX_M_AAD) && _diInstruction.oOperands[0].ui64Value == 10 ) { return true; }

			std::wstring wsPart;
			if ( (_dfoOptions.ui64Flags & MX_DFO_TAB_ARGUMENTS) && _dtText.wsText.size() < _dfoOptions.ui8OperandColumn ) {
				wsPart.assign( _dfoOptions.ui8OperandColumn - _dtText.wsText.size(), L' ' );
			}
			else { wsPart.push_back( L' ' ); }
			AppendToken( _dtText, wsPart, MX_DTK_TEXT );

			bool bFirst = true;
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
				if ( bStringForm && _diInstruction.oOperands[I].ui8Kind == MX_DOK_REGISTER && _diInstruction.oOperands[I].rRegister.ui16Index == 0 ) { continue; }
				if ( I == ui8Shown ) { continue; }
				if ( (_diInstruction.oOperands[I].ui32Flags & MX_DOF_IMPLICIT) && !(_dfoOptions.ui64Flags & MX_DFO_IMPLICIT_OPERANDS) ) {
					const MX_DIS_MEMORY & dmMem = _diInstruction.oOperands[I].mMemory;
					const bool bOverride = (dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT);
					if ( _diInstruction.oOperands[I].ui8Kind != MX_DOK_MEMORY || (!bOverride && dmMem.ui16AddressBits == ((_diInstruction.ui32Form >> 16) & 0xFF)) ) { continue; }
				}
				if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_ROUNDING ) {
					if ( _dfoOptions.ui64Flags & MX_DFO_DECORATORS ) {
						static const uint32_t ui32Rnd[5] = { MX_K_SAE, MX_K_RN_SAE, MX_K_RD_SAE, MX_K_RU_SAE, MX_K_RZ_SAE };
						wsPart.assign( 1, L'{' );
						wsPart += Keyword( ui32Rnd[_diInstruction.oOperands[I].ui8Rounding < 5 ? _diInstruction.oOperands[I].ui8Rounding : 0], _dfoOptions.ui8KeywordCase );
						wsPart.push_back( L'}' );
						AppendToken( _dtText, wsPart, MX_DTK_DECORATOR, MX_DHL_PLAIN, I );
					}
					continue;
				}
				if ( !bFirst ) {
					wsPart.assign( 1, L',' );
					if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { wsPart.push_back( L' ' ); }
					AppendToken( _dtText, wsPart, MX_DTK_SEPARATOR, MX_DHL_PLAIN, I );
				}
				bFirst = false;
				FormatOperand( _diInstruction, I, _dfoOptions, _pdsSymbols, ui8Highlight, _dtText );
				AppendDecorators( _diInstruction, I, _dfoOptions, _dtText );
			}
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the name of a mnemonic.
	 *
	 * \param _ui32Mnemonic The CDisasmX86::MX_MNEMONICS value.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmX86Formatter::MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		if ( _ui32Mnemonic >= nNames.vMnemonics.size() ) { return std::wstring(); }
		std::wstring wsRet( nNames.vMnemonics[_ui32Mnemonic].c_str() );
		ApplyCase( wsRet, 0, _ui8Case );
		return wsRet;
	}

	/**
	 * Gets the name of a register.
	 *
	 * \param _ui32Register The CDisasmX86::MX_REGISTERS ID.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmX86Formatter::RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		if ( _ui32Register >= nNames.vRegisters.size() ) { return std::wstring(); }
		std::wstring wsRet( nNames.vRegisters[_ui32Register].c_str() );
		ApplyCase( wsRet, 0, _ui8Case );
		return wsRet;
	}

	/**
	 * Gets a keyword.
	 *
	 * \param _ui32Keyword The MX_KEYWORDS value.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the keyword.
	 **/
	std::wstring CDisasmX86Formatter::Keyword( uint32_t _ui32Keyword, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		if ( _ui32Keyword >= nNames.vKeywords.size() ) { return std::wstring(); }
		std::wstring wsRet( nNames.vKeywords[_ui32Keyword].c_str() );
		ApplyCase( wsRet, 0, _ui8Case );
		return wsRet;
	}

	/**
	 * Gets the default options for x86 code (MASM syntax).
	 *
	 * \return Returns the options.
	 **/
	MX_DIS_FORMAT_OPTIONS CDisasmX86Formatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoOptions;
		dfoOptions.ui32Syntax = MX_DSY_INTEL_MASM;
		dfoOptions.ui8HexStyle = MX_DHS_SUFFIX_H;
		dfoOptions.ui8Radix = MX_DRX_AUTO;
		dfoOptions.ui8SizeKeywords = MX_DSK_AMBIGUOUS;
		dfoOptions.ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_PTR | MX_DFO_SHORT_STRING_FORMS | MX_DFO_SIZE_SENSITIVE | MX_DFO_SYMBOLS | MX_DFO_COMMENTS |
			MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_PC_RELATIVE_AS_ABSOLUTE | MX_DFO_HIGHLIGHT_OPERANDS | MX_DFO_DUMP | MX_DFO_PSEUDO_INSTRUCTIONS | MX_DFO_DECORATORS;
		return dfoOptions;
	}

	/**
	 * Gets the decoded names (decoded once, on first use).
	 *
	 * \return Returns the names.
	 **/
	const CDisasmX86Formatter::MX_NAMES & CDisasmX86Formatter::Names() {
		static const MX_NAMES nNamesStatic = []() {
			MX_NAMES nNames;
			try {
				AddNames( _DEC_WS_3BF41C47______SIMD__ADD_SUB_CMP_NEG_ADC_SBB_INC_DEC_AND_OR_XOR_TEST_NOT_ROL_ROR_RCL_RCR_SHL_SHR_SAL_SAR_SHLD_SHRD_MUL_IMUL_DIV_IDIV_DAA_DAS_AAA_AAS_AAM_AAD_SALC_BT_BTS_BTR_BTC_BSF_BSR_POPCNT_LZCNT_TZCNT_BSWAP_MOV_MOVZX_MOVSX_MOVSXD_MOVBE_MOVNTI_LEA_XCHG_XADD_CMPXCHG_CMPXCHG8B_CMPXCHG16B_NOP_PAUSE_PUSH_POP_PUSHA_PUSHAD, nNames.vMnemonics );
				AddNames( _DEC_WS_DA0C885F_POPA_POPAD_PUSHF_PUSHFD_PUSHFQ_POPF_POPFD_POPFQ_ENTER_LEAVE_CBW_CWDE_CDQE_CWD_CDQ_CQO_LAHF_SAHF_CLC_STC_CMC_CLD_STD_CLI_STI_JO_JNO_JB_JAE_JE_JNE_JBE_JA_JS_JNS_JP_JNP_JL_JGE_JLE_JG_JCXZ_JECXZ_JRCXZ_LOOP_LOOPE_LOOPNE_JMP_JMPF_CALL_CALLF_RET_RETF_IRET_IRETD_IRETQ_INT_INT3_INT1_INTO_BOUND_ARPL_SETO_SETNO, nNames.vMnemonics );
				AddNames( _DEC_WS_DEFDCC68_SETB_SETAE_SETE_SETNE_SETBE_SETA_SETS_SETNS_SETP_SETNP_SETL_SETGE_SETLE_SETG_CMOVO_CMOVNO_CMOVB_CMOVAE_CMOVE_CMOVNE_CMOVBE_CMOVA_CMOVS_CMOVNS_CMOVP_CMOVNP_CMOVL_CMOVGE_CMOVLE_CMOVG_MOVSB_MOVSW_MOVSD_MOVSQ_CMPSB_CMPSW_CMPSD_CMPSQ_SCASB_SCASW_SCASD_SCASQ_STOSB_STOSW_STOSD_STOSQ_LODSB_LODSW_LODSD_LODSQ_INSB_INSW_INSD_OUTSB_OUTSW_OUTSD_IN_OUT_XLAT_WAIT_HLT_LDS_LES_LFS, nNames.vMnemonics );
				AddNames( _DEC_WS_2E2624B0_LGS_LSS_CPUID_RDTSC_RDTSCP_RDPMC_RDMSR_WRMSR_RDRAND_RDSEED_RDPID_SYSCALL_SYSRET_SYSENTER_SYSEXIT_UD0_UD1_UD2_SLDT_STR_LLDT_LTR_VERR_VERW_SGDT_SIDT_LGDT_LIDT_SMSW_LMSW_INVLPG_LAR_LSL_CLTS_INVD_WBINVD_RSM_SWAPGS_GETSEC_MONITOR_MWAIT_MONITORX_MWAITX_CLZERO_CLAC_STAC_XGETBV_XSETBV_SERIALIZE_RDPKRU_WRPKRU_XEND_XTEST_XBEGIN_XABORT_VMCALL_VMLAUNCH_VMRESUME_VMXOFF_VMFUNC_VMREAD_VMWRITE_VMPTRLD_VMPTRST, nNames.vMnemonics );
				AddNames( _DEC_WS_64AC2BBA_VMCLEAR_VMXON_VMRUN_VMMCALL_VMLOAD_VMSAVE_STGI_CLGI_SKINIT_INVLPGA_ENCLS_ENCLU_PREFETCH_PREFETCHW_PREFETCHNTA_PREFETCHT0_PREFETCHT1_PREFETCHT2_ENDBR32_ENDBR64_FXSAVE_FXRSTOR_FXSAVE64_FXRSTOR64_LDMXCSR_STMXCSR_XSAVE_XRSTOR_XSAVEOPT_XSAVE64_XRSTOR64_XSAVEOPT64_XSAVEC_XSAVES_XRSTORS_XSAVEC64_XSAVES64_XRSTORS64_CLFLUSH_CLFLUSHOPT_CLWB_LFENCE_MFENCE_SFENCE_RDFSBASE_RDGSBASE_WRFSBASE_WRGSBASE_CRC32_ADCX_ADOX_ANDN_BEXTR_BLSI_BLSMSK_BLSR_BZHI_MULX_PDEP_PEXT_RORX_SARX_SHLX_SHRX, nNames.vMnemonics );
				AddNames( _DEC_WS_263B3417_INCSSPD_INCSSPQ_RDSSPD_RDSSPQ_SAVEPREVSSP_RSTORSSP_SETSSBSY_CLRSSBSY_WRSSD_WRSSQ_WRUSSD_WRUSSQ_PCONFIG_ENCLV_INVPCID_INVEPT_INVVPID_WBNOINVD_UMONITOR_UMWAIT_TPAUSE_CLDEMOTE_PTWRITE_MOVDIRI_MOVDIR64B_ENQCMD_ENQCMDS_RDPRU_MCOMMIT_HRESET_UIRET_TESTUI_CLUI_STUI_SENDUIPI_PREFETCHWT1_PREFETCHIT0_PREFETCHIT1_INVLPGB_TLBSYNC_WRMSRNS_XSUSLDTRK_XRESLDTRK_PSMASH_PVALIDATE_RMPADJUST_RMPUPDATE_ERETS_ERETU_RDMSRLIST_WRMSRLIST_PBNDKB_SEAMCALL_SEAMRET_SEAMOPS_TDCALL_VMGEXIT_RMPQUERY_XSTORE_XCRYPTECB_XCRYPTCBC_XCRYPTCTR_XCRYPTCFB_XCRYPTOFB, nNames.vMnemonics );
				AddNames( _DEC_WS_169C6963_MONTMUL_XSHA1_XSHA256_F2XM1_FABS_FADD_FADDP_FBLD_FBSTP_FCHS_FNCLEX_FCOM_FCOMP_FCOMPP_FCOS_FDECSTP_FDIV_FDIVP_FDIVR_FDIVRP_FFREE_FFREEP_FIADD_FICOM_FICOMP_FIDIV_FIDIVR_FILD_FIMUL_FINCSTP_FNINIT_FIST_FISTP_FISTTP_FISUB_FISUBR_FLD_FLD1_FLDCW_FLDENV_FLDL2E_FLDL2T_FLDLG2_FLDLN2_FLDPI_FLDZ_FMUL_FMULP_FNOP_FPATAN_FPREM_FPREM1_FPTAN_FRNDINT_FRSTOR_FNSAVE_FSCALE_FSIN_FSINCOS_FSQRT_FST_FNSTCW_FNSTENV_FSTP, nNames.vMnemonics );
				AddNames( _DEC_WS_8918E0AD_FNSTSW_FSUB_FSUBP_FSUBR_FSUBRP_FTST_FUCOM_FUCOMP_FUCOMPP_FXAM_FXCH_FXTRACT_FYL2X_FYL2XP1_FNENI_FNDISI_FNSETPM_FSTP_FXCH_FXCH_FSTP_FSTP_FCOM_FCOMP_FCOMP_FRSTPM_FCOMI_FCOMIP_FUCOMI_FUCOMIP_FCMOVB_FCMOVE_FCMOVBE_FCMOVU_FCMOVNB_FCMOVNE_FCMOVNBE_FCMOVNU_FEMMS_MOVUPS_VMOVUPS_MOVUPD_VMOVUPD_MOVSS_VMOVSS_MOVSD_VMOVSD_MOVHLPS_MOVLPS_VMOVHLPS_VMOVLPS_MOVLPD_VMOVLPD_MOVSLDUP_VMOVSLDUP_MOVDDUP_VMOVDDUP_UNPCKLPS_VUNPCKLPS_UNPCKLPD_VUNPCKLPD_UNPCKHPS_VUNPCKHPS_UNPCKHPD, nNames.vMnemonics );
				AddNames( _DEC_WS_FC391F7E_VUNPCKHPD_MOVLHPS_VMOVLHPS_MOVHPS_VMOVHPS_MOVHPD_VMOVHPD_MOVSHDUP_VMOVSHDUP_MOVAPS_VMOVAPS_MOVAPD_VMOVAPD_CVTPI2PS_CVTPI2PD_CVTSI2SS_VCVTSI2SS_CVTSI2SD_VCVTSI2SD_MOVNTPS_VMOVNTPS_MOVNTPD_VMOVNTPD_MOVNTSS_MOVNTSD_CVTTPS2PI_CVTTPD2PI_CVTTSS2SI_VCVTTSS2SI_CVTTSD2SI_VCVTTSD2SI_CVTPS2PI_CVTPD2PI_CVTSS2SI_VCVTSS2SI_CVTSD2SI_VCVTSD2SI_UCOMISS_VUCOMISS_UCOMISD_VUCOMISD_COMISS_COMISD_VCOMISS_VCOMISD_KANDW_KANDQ_KANDB_KANDD_KANDNW_KANDNQ_KANDNB_KANDND_KNOTW_KNOTQ_KNOTB_KNOTD_KORW_KORQ_KORB_KORD_KXNORW_KXNORQ_KXNORB, nNames.vMnemonics );
				AddNames( _DEC_WS_4E150A27_KXNORD_KXORW_KXORQ_KXORB_KXORD_KADDW_KADDQ_KADDB_KADDD_KUNPCKWD_KUNPCKDQ_KUNPCKBW_MOVMSKPS_VMOVMSKPS_MOVMSKPD_VMOVMSKPD_SQRTPS_VSQRTPS_SQRTPD_VSQRTPD_SQRTSS_VSQRTSS_SQRTSD_VSQRTSD_RSQRTPS_VRSQRTPS_RSQRTSS_VRSQRTSS_RCPPS_VRCPPS_RCPSS_VRCPSS_ANDPS_VANDPS_ANDPD_VANDPD_ANDNPS_VANDNPS_ANDNPD_VANDNPD_ORPS_VORPS_ORPD_VORPD_XORPS_VXORPS_XORPD_VXORPD_ADDPS_VADDPS_ADDPD_VADDPD_ADDSS_VADDSS_ADDSD_VADDSD_MULPS_VMULPS_MULPD_VMULPD_MULSS_VMULSS_MULSD_VMULSD, nNames.vMnemonics );
				AddNames( _DEC_WS_05AC7630_CVTPS2PD_VCVTPS2PD_CVTPD2PS_VCVTPD2PS_CVTSS2SD_VCVTSS2SD_CVTSD2SS_VCVTSD2SS_CVTDQ2PS_VCVTDQ2PS_VCVTQQ2PS_CVTPS2DQ_VCVTPS2DQ_CVTTPS2DQ_VCVTTPS2DQ_SUBPS_VSUBPS_SUBPD_VSUBPD_SUBSS_VSUBSS_SUBSD_VSUBSD_MINPS_VMINPS_MINPD_VMINPD_MINSS_VMINSS_MINSD_VMINSD_DIVPS_VDIVPS_DIVPD_VDIVPD_DIVSS_VDIVSS_DIVSD_VDIVSD_MAXPS_VMAXPS_MAXPD_VMAXPD_MAXSS_VMAXSS_MAXSD_VMAXSD_PUNPCKLBW_VPUNPCKLBW_PUNPCKLWD_VPUNPCKLWD_PUNPCKLDQ_VPUNPCKLDQ_PACKSSWB_VPACKSSWB_PCMPGTB_VPCMPGTB_PCMPGTW_VPCMPGTW_PCMPGTD_VPCMPGTD_PACKUSWB_VPACKUSWB_PUNPCKHBW, nNames.vMnemonics );
				AddNames( _DEC_WS_531A1D4A_VPUNPCKHBW_PUNPCKHWD_VPUNPCKHWD_PUNPCKHDQ_VPUNPCKHDQ_PACKSSDW_VPACKSSDW_PUNPCKLQDQ_VPUNPCKLQDQ_PUNPCKHQDQ_VPUNPCKHQDQ_MOVD_MOVQ_VMOVD_VMOVQ_MOVDQA_VMOVDQA_VMOVDQA32_VMOVDQA64_MOVDQU_VMOVDQU_VMOVDQU32_VMOVDQU64_VMOVDQU8_VMOVDQU16_PSHUFW_PSHUFD_VPSHUFD_PSHUFHW_VPSHUFHW_PSHUFLW_VPSHUFLW_PSRLW_VPSRLW_PSRAW_VPSRAW_PSLLW_VPSLLW_VPRORD_VPRORQ_VPROLD_VPROLQ_PSRLD_VPSRLD_PSRAD_VPSRAD_VPSRAQ_PSLLD_VPSLLD_PSRLQ_VPSRLQ_PSRLDQ_VPSRLDQ_PSLLQ_VPSLLQ_PSLLDQ_VPSLLDQ_PCMPEQB_VPCMPEQB_PCMPEQW_VPCMPEQW_PCMPEQD_VPCMPEQD_EMMS, nNames.vMnemonics );
				AddNames( _DEC_WS_4FFFBB70_VZEROUPPER_VZEROALL_VCVTTPS2UDQ_VCVTTPD2UDQ_EXTRQ_VCVTTPS2UQQ_VCVTTPD2UQQ_VCVTTSS2USI_INSERTQ_VCVTTSD2USI_VCVTPS2UDQ_VCVTPD2UDQ_VCVTPS2UQQ_VCVTPD2UQQ_VCVTSS2USI_VCVTSD2USI_VCVTTPS2QQ_VCVTTPD2QQ_VCVTUDQ2PD_VCVTUQQ2PD_VCVTUDQ2PS_VCVTUQQ2PS_VCVTPS2QQ_VCVTPD2QQ_VCVTUSI2SS_VCVTUSI2SD_HADDPD_VHADDPD_HADDPS_VHADDPS_HSUBPD_VHSUBPD_HSUBPS_VHSUBPS_KMOVW_KMOVQ_KMOVB_KMOVD_KORTESTW_KORTESTQ_KORTESTB_KORTESTD_KTESTW_KTESTQ_KTESTB_KTESTD_VLDMXCSR_VSTMXCSR_CMPPS_VCMPPS_CMPPD_VCMPPD_CMPSS_VCMPSS_CMPSD_VCMPSD_PINSRW_VPINSRW_PEXTRW_VPEXTRW_SHUFPS_VSHUFPS_SHUFPD_VSHUFPD, nNames.vMnemonics );
				AddNames( _DEC_WS_13D3FC0D_ADDSUBPD_VADDSUBPD_ADDSUBPS_VADDSUBPS_PADDQ_VPADDQ_PMULLW_VPMULLW_MOVQ2DQ_MOVDQ2Q_PMOVMSKB_VPMOVMSKB_PSUBUSB_VPSUBUSB_PSUBUSW_VPSUBUSW_PMINUB_VPMINUB_PAND_VPAND_VPANDD_VPANDQ_PADDUSB_VPADDUSB_PADDUSW_VPADDUSW_PMAXUB_VPMAXUB_PANDN_VPANDN_VPANDND_VPANDNQ_PAVGB_VPAVGB_PAVGW_VPAVGW_PMULHUW_VPMULHUW_PMULHW_VPMULHW_CVTTPD2DQ_VCVTTPD2DQ_CVTDQ2PD_VCVTDQ2PD_VCVTQQ2PD_CVTPD2DQ_VCVTPD2DQ_MOVNTQ_MOVNTDQ_VMOVNTDQ_PSUBSB_VPSUBSB_PSUBSW_VPSUBSW_PMINSW_VPMINSW_POR_VPOR_VPORD_VPORQ_PADDSB_VPADDSB_PADDSW_VPADDSW, nNames.vMnemonics );
				AddNames( _DEC_WS_3D1A4DBF_PMAXSW_VPMAXSW_PXOR_VPXOR_VPXORD_VPXORQ_LDDQU_VLDDQU_PMULUDQ_VPMULUDQ_PMADDWD_VPMADDWD_PSADBW_VPSADBW_MASKMOVQ_MASKMOVDQU_VMASKMOVDQU_PSUBB_VPSUBB_PSUBW_VPSUBW_PSUBD_VPSUBD_PSUBQ_VPSUBQ_PADDB_VPADDB_PADDW_VPADDW_PADDD_VPADDD_PSHUFB_VPSHUFB_PHADDW_VPHADDW_PHADDD_VPHADDD_PHADDSW_VPHADDSW_PMADDUBSW_VPMADDUBSW_PHSUBW_VPHSUBW_PHSUBD_VPHSUBD_PHSUBSW_VPHSUBSW_PSIGNB_VPSIGNB_PSIGNW_VPSIGNW_PSIGND_VPSIGND_PMULHRSW_VPMULHRSW_VPERMILPS_VPERMILPD_VTESTPS_VTESTPD_PBLENDVB_VPSRLVW_VPMOVUSWB_VPSRAVW_VPMOVUSDB, nNames.vMnemonics );
				AddNames( _DEC_WS_CB81956E_VPSLLVW_VPMOVUSQB_VCVTPH2PS_VPMOVUSDW_BLENDVPS_VPRORVD_VPRORVQ_VPMOVUSQW_BLENDVPD_VPROLVD_VPROLVQ_VPMOVUSQD_VPERMPS_VPERMPD_PTEST_VPTEST_VBROADCASTSS_VBROADCASTSD_VBROADCASTF32X2_VBROADCASTF128_VBROADCASTF32X4_VBROADCASTF64X2_VBROADCASTF32X8_VBROADCASTF64X4_PABSB_VPABSB_PABSW_VPABSW_PABSD_VPABSD_VPABSQ_PMOVSXBW_VPMOVSXBW_VPMOVSWB_PMOVSXBD_VPMOVSXBD_VPMOVSDB_PMOVSXBQ_VPMOVSXBQ_VPMOVSQB_PMOVSXWD_VPMOVSXWD_VPMOVSDW_PMOVSXWQ_VPMOVSXWQ_VPMOVSQW_PMOVSXDQ_VPMOVSXDQ_VPMOVSQD_VPTESTMB_VPTESTMW_VPTESTNMB_VPTESTNMW_VPTESTMD_VPTESTMQ_VPTESTNMD_VPTESTNMQ_PMULDQ_VPMULDQ_VPMOVM2B_VPMOVM2W_PCMPEQQ_VPCMPEQQ_VPMOVB2M, nNames.vMnemonics );
				AddNames( _DEC_WS_A5262AC5_VPMOVW2M_MOVNTDQA_VMOVNTDQA_VPBROADCASTMB2Q_PACKUSDW_VPACKUSDW_VMASKMOVPS_VSCALEFPS_VSCALEFPD_VMASKMOVPD_VSCALEFSS_VSCALEFSD_PMOVZXBW_VPMOVZXBW_VPMOVWB_PMOVZXBD_VPMOVZXBD_VPMOVDB_PMOVZXBQ_VPMOVZXBQ_VPMOVQB_PMOVZXWD_VPMOVZXWD_VPMOVDW_PMOVZXWQ_VPMOVZXWQ_VPMOVQW_PMOVZXDQ_VPMOVZXDQ_VPMOVQD_VPERMD_VPERMQ_PCMPGTQ_VPCMPGTQ_PMINSB_VPMINSB_VPMOVM2D_VPMOVM2Q_PMINSD_VPMINSD_VPMINSQ_VPMOVD2M_VPMOVQ2M_PMINUW_VPMINUW_VPBROADCASTMW2D_PMINUD_VPMINUD_VPMINUQ_PMAXSB_VPMAXSB_PMAXSD_VPMAXSD_VPMAXSQ_PMAXUW_VPMAXUW_PMAXUD_VPMAXUD_VPMAXUQ_PMULLD_VPMULLD_VPMULLQ_PHMINPOSUW_VPHMINPOSUW, nNames.vMnemonics );
				AddNames( _DEC_WS_CAF95CFF_VGETEXPPS_VGETEXPPD_VGETEXPSS_VGETEXPSD_VPLZCNTD_VPLZCNTQ_VPSRLVD_VPSRLVQ_VPSRAVD_VPSRAVQ_VPSLLVD_VPSLLVQ_VRCP14PS_VRCP14PD_VRCP14SS_VRCP14SD_VRSQRT14PS_VRSQRT14PD_VRSQRT14SS_VRSQRT14SD_VPDPBUSD_VPDPBUSDS_VPDPWSSD_VDPBF16PS_VP4DPWSSD_VPDPWSSDS_VP4DPWSSDS_VPOPCNTB_VPOPCNTW_VPOPCNTD_VPOPCNTQ_VPBROADCASTD_VPBROADCASTQ_VBROADCASTI32X2_VBROADCASTI128_VBROADCASTI32X4_VBROADCASTI64X2_VBROADCASTI32X8_VBROADCASTI64X4_VPEXPANDB_VPEXPANDW_VPCOMPRESSB_VPCOMPRESSW_VPBLENDMD_VPBLENDMQ_VBLENDMPS_VBLENDMPD_VPBLENDMB_VPBLENDMW_VP2INTERSECTD_VP2INTERSECTQ_VPSHLDVW_VPSHLDVD_VPSHLDVQ_VPSHRDVW_VCVTNEPS2BF16_VCVTNE2PS2BF16_VPSHRDVD_VPSHRDVQ_VPERMI2B_VPERMI2W_VPERMI2D_VPERMI2Q_VPERMI2PS, nNames.vMnemonics );
				AddNames( _DEC_WS_6413B7AE_VPERMI2PD_VPBROADCASTB_VPBROADCASTW_VPERMT2B_VPERMT2W_VPERMT2D_VPERMT2Q_VPERMT2PS_VPERMT2PD_VPMULTISHIFTQB_VEXPANDPS_VEXPANDPD_VPEXPANDD_VPEXPANDQ_VCOMPRESSPS_VCOMPRESSPD_VPCOMPRESSD_VPCOMPRESSQ_VPMASKMOVD_VPMASKMOVQ_VPERMB_VPERMW_VPSHUFBITQMB_VPGATHERDD_VPGATHERDQ_VPGATHERQD_VPGATHERQQ_VGATHERDPS_VGATHERDPD_VGATHERQPS_VGATHERQPD_VFMADDSUB132PS_VFMADDSUB132PD_VFMSUBADD132PS_VFMSUBADD132PD_VFMADD132PS_VFMADD132PD_VFMADD132SS_VFMADD132SD_VFMSUB132PS_VFMSUB132PD_V4FMADDPS_VFMSUB132SS_VFMSUB132SD_V4FMADDSS_VFNMADD132PS_VFNMADD132PD_VFNMADD132SS_VFNMADD132SD_VFNMSUB132PS_VFNMSUB132PD_VFNMSUB132SS_VFNMSUB132SD_VPSCATTERDD_VPSCATTERDQ_VPSCATTERQD_VPSCATTERQQ_VSCATTERDPS_VSCATTERDPD_VSCATTERQPS_VSCATTERQPD_VFMADDSUB213PS_VFMADDSUB213PD_VFMSUBADD213PS, nNames.vMnemonics );
				AddNames( _DEC_WS_F089C92A_VFMSUBADD213PD_VFMADD213PS_VFMADD213PD_VFMADD213SS_VFMADD213SD_VFMSUB213PS_VFMSUB213PD_V4FNMADDPS_VFMSUB213SS_VFMSUB213SD_V4FNMADDSS_VFNMADD213PS_VFNMADD213PD_VFNMADD213SS_VFNMADD213SD_VFNMSUB213PS_VFNMSUB213PD_VFNMSUB213SS_VFNMSUB213SD_VPMADD52LUQ_VPMADD52HUQ_VFMADDSUB231PS_VFMADDSUB231PD_VFMSUBADD231PS_VFMSUBADD231PD_VFMADD231PS_VFMADD231PD_VFMADD231SS_VFMADD231SD_VFMSUB231PS_VFMSUB231PD_VFMSUB231SS_VFMSUB231SD_VFNMADD231PS_VFNMADD231PD_VFNMADD231SS_VFNMADD231SD_VFNMSUB231PS_VFNMSUB231PD_VFNMSUB231SS_VFNMSUB231SD_VPCONFLICTD_VPCONFLICTQ_VGATHERPF0DPS_VGATHERPF0DPD_VGATHERPF1DPS_VGATHERPF1DPD_VSCATTERPF0DPS_VSCATTERPF0DPD_VSCATTERPF1DPS_VSCATTERPF1DPD_VGATHERPF0QPS_VGATHERPF0QPD_VGATHERPF1QPS_VGATHERPF1QPD_VSCATTERPF0QPS_VSCATTERPF0QPD_VSCATTERPF1QPS_VSCATTERPF1QPD_SHA1NEXTE_VEXP2PS_VEXP2PD_SHA1MSG1_SHA1MSG2, nNames.vMnemonics );
				AddNames( _DEC_WS_6F937E38_VRCP28PS_VRCP28PD_SHA256RNDS2_VRCP28SS_VRCP28SD_SHA256MSG1_VRSQRT28PS_VRSQRT28PD_SHA256MSG2_VRSQRT28SS_VRSQRT28SD_GF2P8MULB_VGF2P8MULB_AESIMC_VAESIMC_AESENC_VAESENC_AESENCLAST_VAESENCLAST_AESDEC_VAESDEC_AESDECLAST_VAESDECLAST_VPBLENDD_VALIGND_VALIGNQ_VPERM2F128_ROUNDPS_VROUNDPS_VRNDSCALEPS_ROUNDPD_VROUNDPD_VRNDSCALEPD_ROUNDSS_VROUNDSS_VRNDSCALESS_ROUNDSD_VROUNDSD_VRNDSCALESD_BLENDPS_VBLENDPS_BLENDPD_VBLENDPD_PBLENDW_VPBLENDW_PALIGNR_VPALIGNR_PEXTRB_VPEXTRB_PEXTRD_PEXTRQ_VPEXTRD_VPEXTRQ_EXTRACTPS_VEXTRACTPS_VINSERTF128_VINSERTF32X4_VINSERTF64X2_VEXTRACTF128_VEXTRACTF32X4_VEXTRACTF64X2_VINSERTF32X8_VINSERTF64X4_VEXTRACTF32X8, nNames.vMnemonics );
				AddNames( _DEC_WS_D0DCA514_VEXTRACTF64X4_VCVTPS2PH_VPCMPUD_VPCMPUQ_VPCMPD_VPCMPQ_PINSRB_VPINSRB_INSERTPS_VINSERTPS_PINSRD_PINSRQ_VPINSRD_VPINSRQ_VSHUFF32X4_VSHUFF64X2_VPTERNLOGD_VPTERNLOGQ_VGETMANTPS_VGETMANTPD_VGETMANTSS_VGETMANTSD_KSHIFTRB_KSHIFTRW_KSHIFTRD_KSHIFTRQ_KSHIFTLB_KSHIFTLW_KSHIFTLD_KSHIFTLQ_VINSERTI128_VINSERTI32X4_VINSERTI64X2_VEXTRACTI128_VEXTRACTI32X4_VEXTRACTI64X2_VINSERTI32X8_VINSERTI64X4_VEXTRACTI32X8_VEXTRACTI64X4_VPCMPUB_VPCMPUW_VPCMPB_VPCMPW_DPPS_VDPPS_DPPD_VDPPD_MPSADBW_VMPSADBW_VDBPSADBW_VSHUFI32X4_VSHUFI64X2_PCLMULQDQ_VPCLMULQDQ_VPERM2I128_VPERMIL2PS_VPERMIL2PD_VBLENDVPS_VBLENDVPD_VPBLENDVB_VRANGEPS_VRANGEPD_VRANGESS, nNames.vMnemonics );
				AddNames( _DEC_WS_F041CF0D_VRANGESD_VFIXUPIMMPS_VFIXUPIMMPD_VFIXUPIMMSS_VFIXUPIMMSD_VREDUCEPS_VREDUCEPD_VREDUCESS_VREDUCESD_VFMADDSUBPS_VFMADDSUBPD_VFMSUBADDPS_VFMSUBADDPD_PCMPESTRM_PCMPESTRM64_VPCMPESTRM_VPCMPESTRM64_PCMPESTRI_PCMPESTRI64_VPCMPESTRI_VPCMPESTRI64_PCMPISTRM_VPCMPISTRM_PCMPISTRI_VPCMPISTRI_VFPCLASSPS_VFPCLASSPD_VFPCLASSSS_VFPCLASSSD_VFMADDPS_VFMADDPD_VFMADDSS_VFMADDSD_VFMSUBPS_VFMSUBPD_VFMSUBSS_VFMSUBSD_VPSHLDW_VPSHLDD_VPSHLDQ_VPSHRDW_VPSHRDD_VPSHRDQ_VFNMADDPS_VFNMADDPD_VFNMADDSS_VFNMADDSD_VFNMSUBPS_VFNMSUBPD_VFNMSUBSS_VFNMSUBSD_SHA1RNDS4_GF2P8AFFINEQB_VGF2P8AFFINEQB_GF2P8AFFINEINVQB_VGF2P8AFFINEINVQB_AESKEYGENASSIST_VAESKEYGENASSIST_VPMACSSWW_VPMACSSWD_VPMACSSDQL_VPMACSSDD_VPMACSSDQH_VPMACSWW, nNames.vMnemonics );
				AddNames( _DEC_WS_44BB7EF6_VPMACSWD_VPMACSDQL_VPMACSDD_VPMACSDQH_VPCMOV_VPPERM_VPMADCSSWD_VPMADCSWD_VPROTB_VPROTW_VPROTD_VPROTQ_VPCOMB_VPCOMW_VPCOMD_VPCOMQ_VPCOMUB_VPCOMUW_VPCOMUD_VPCOMUQ_BLCFILL_BLSFILL_BLCS_TZMSK_BLCIC_BLSIC_T1MSKC_BLCMSK_BLCI_LLWPCB_SLWPCB_VFRCZPS_VFRCZPD_VFRCZSS_VFRCZSD_VPSHLB_VPSHLW_VPSHLD_VPSHLQ_VPSHAB_VPSHAW_VPSHAD_VPSHAQ_VPHADDBW_VPHADDBD_VPHADDBQ_VPHADDWD_VPHADDWQ_VPHADDDQ_VPHADDUBW_VPHADDUBD_VPHADDUBQ_VPHADDUWD_VPHADDUWQ_VPHADDUDQ_VPHSUBBW_VPHSUBWD_VPHSUBDQ_LWPINS_LWPVAL_PI2FW_PI2FD_PF2IW_PF2ID, nNames.vMnemonics );
				AddNames( _DEC_WS_21A0B606_PFNACC_PFPNACC_PFCMPGE_PFMIN_PFRCP_PFRSQRT_PFSUB_PFADD_PFCMPGT_PFMAX_PFRCPIT1_PFRSQIT1_PFSUBR_PFACC_PFCMPEQ_PFMUL_PFRCPIT2_PMULHRW_PSWAPD_PAVGUSB_LDTILECFG_TILERELEASE_STTILECFG_TILEZERO_TILELOADDT1_TILESTORED_TILELOADD_TDPBF16PS_TDPBUUD_TDPBUSD_TDPBSUD_TDPBSSD_AESENCWIDE128KL_AESDECWIDE128KL_AESENCWIDE256KL_AESDECWIDE256KL_LOADIWKEY_AESENC128KL_AESDEC128KL_AESENC256KL_AESDEC256KL_ENCODEKEY128_ENCODEKEY256_VADDPH_VADDSH_VCMPPH_VCMPSH_VCOMISH_VCVTDQ2PH_VCVTPD2PH_VCVTPH2DQ_VCVTPH2PD_VCVTPH2PSX_VCVTPH2QQ_VCVTPH2UDQ_VCVTPH2UQQ_VCVTPH2UW_VCVTPH2W_VCVTPS2PHX_VCVTQQ2PH_VCVTSD2SH_VCVTSH2SD_VCVTSH2SI_VCVTSH2SS, nNames.vMnemonics );
				AddNames( _DEC_WS_57FA4F35_VCVTSH2USI_VCVTSI2SH_VCVTSS2SH_VCVTTPH2DQ_VCVTTPH2QQ_VCVTTPH2UDQ_VCVTTPH2UQQ_VCVTTPH2UW_VCVTTPH2W_VCVTTSH2SI_VCVTTSH2USI_VCVTUDQ2PH_VCVTUQQ2PH_VCVTUSI2SH_VCVTUW2PH_VCVTW2PH_VDIVPH_VDIVSH_VFCMADDCPH_VFMADDCPH_VFCMADDCSH_VFMADDCSH_VFCMULCPH_VFMULCPH_VFCMULCSH_VFMULCSH_VFMADDSUB132PH_VFMADDSUB213PH_VFMADDSUB231PH_VFMSUBADD132PH_VFMSUBADD213PH_VFMSUBADD231PH_VFMADD132PH_VFMADD213PH_VFMADD231PH_VFNMADD132PH_VFNMADD213PH_VFNMADD231PH_VFMADD132SH_VFMADD213SH_VFMADD231SH_VFNMADD132SH_VFNMADD213SH_VFNMADD231SH_VFMSUB132PH_VFMSUB213PH_VFMSUB231PH_VFNMSUB132PH_VFNMSUB213PH_VFNMSUB231PH_VFMSUB132SH_VFMSUB213SH_VFMSUB231SH_VFNMSUB132SH_VFNMSUB213SH_VFNMSUB231SH_VFPCLASSPH_VFPCLASSSH_VGETEXPPH_VGETEXPSH_VGETMANTPH_VGETMANTSH_VMAXPH_VMAXSH, nNames.vMnemonics );
				AddNames( _DEC_WS_656689C3_VMINPH_VMINSH_VMOVSH_VMOVW_VMULPH_VMULSH_VRCPPH_VRCPSH_VREDUCEPH_VREDUCESH_VRNDSCALEPH_VRNDSCALESH_VRSQRTPH_VRSQRTSH_VSCALEFPH_VSCALEFSH_VSQRTPH_VSQRTSH_VSUBPH_VSUBSH_VUCOMISH_AADD_AAND_AXOR_AOR_VPDPBUUD_VPDPBSUD_VPDPBSSD_VPDPBUUDS_VPDPBSUDS_VPDPBSSDS_TDPFP16PS_VCVTNEOPH2PS_VCVTNEEPH2PS_VCVTNEEBF162PS_VCVTNEOBF162PS_VBCSTNESH2PS_VBCSTNEBF162PS_CMPOXADD_CMPNOXADD_CMPBXADD_CMPAEXADD_CMPEXADD_CMPNEXADD_CMPBEXADD_CMPAXADD_CMPSXADD_CMPNSXADD_CMPPXADD_CMPNPXADD_CMPLXADD_CMPGEXADD_CMPLEXADD_CMPGXADD_TCMMRLFP16PS_TCMMIMFP16PS_VSHA512RNDS2_VSHA512MSG1_VSHA512MSG2_VPDPWUUD_VPDPWUSD_VPDPWSUD_VPDPWUUDS_VPDPWUSDS, nNames.vMnemonics );
				AddNames( _DEC_WS_ACB5ACED_VPDPWSUDS_VSM3MSG1_VSM3MSG2_VSM4KEY4_VSM4RNDS4_VSM3RNDS2, nNames.vMnemonics );
				AddNames( _DEC_WS_DE5D60AA_RAX_RCX_RDX_RBX_RSP_RBP_RSI_RDI_R8_R9_R10_R11_R12_R13_R14_R15_RIP_RFLAGS_ES_CS_SS_DS_FS_GS_ST_0__ST_1__ST_2__ST_3__ST_4__ST_5__ST_6__ST_7__________________________________EAX_ECX_EDX_EBX_ESP_EBP_ESI_EDI_R8D_R9D_R10D_R11D_R12D_R13D_R14D_R15D_AX_CX_DX_BX_SP_BP_SI_DI_R8W_R9W_R10W_R11W_R12W_R13W_R14W_R15W_AL_CL_DL_BL, nNames.vRegisters );
				AddNames( _DEC_WS_892D3C5A_SPL_BPL_SIL_DIL_R8B_R9B_R10B_R11B_R12B_R13B_R14B_R15B_AH_CH_DH_BH_EIP_IP_EFLAGS_FLAGS_________CR0_CR1_CR2_CR3_CR4_CR5_CR6_CR7_CR8_CR9_CR10_CR11_CR12_CR13_CR14_CR15_DR0_DR1_DR2_DR3_DR4_DR5_DR6_DR7_DR8_DR9_DR10_DR11_DR12_DR13_DR14_DR15_TR0_TR1_TR2_TR3_TR4_TR5_TR6_TR7_FPCW_FPSW_FPTW__GDTR_IDTR_LDTR_TR_MM0_MM1_MM2_MM3_MM4_MM5_MM6_MM7_________XMM0_XMM1_XMM2_XMM3_XMM4_XMM5_XMM6_XMM7, nNames.vRegisters );
				AddNames( _DEC_WS_5E91402C_XMM8_XMM9_XMM10_XMM11_XMM12_XMM13_XMM14_XMM15_XMM16_XMM17_XMM18_XMM19_XMM20_XMM21_XMM22_XMM23_XMM24_XMM25_XMM26_XMM27_XMM28_XMM29_XMM30_XMM31_YMM0_YMM1_YMM2_YMM3_YMM4_YMM5_YMM6_YMM7_YMM8_YMM9_YMM10_YMM11_YMM12_YMM13_YMM14_YMM15_YMM16_YMM17_YMM18_YMM19_YMM20_YMM21_YMM22_YMM23_YMM24_YMM25_YMM26_YMM27_YMM28_YMM29_YMM30_YMM31_ZMM0_ZMM1_ZMM2_ZMM3_ZMM4_ZMM5_ZMM6_ZMM7_ZMM8_ZMM9_ZMM10_ZMM11_ZMM12_ZMM13_ZMM14_ZMM15_ZMM16_ZMM17_ZMM18_ZMM19_ZMM20_ZMM21_ZMM22_ZMM23_ZMM24_ZMM25_ZMM26_ZMM27_ZMM28_ZMM29_ZMM30_ZMM31_K0_K1_K2_K3_K4_K5_K6_K7_MXCSR, nNames.vRegisters );
				AddNames( _DEC_WS_C03FEBA6_TMM0_TMM1_TMM2_TMM3_TMM4_TMM5_TMM6_TMM7, nNames.vRegisters );
				AddNames( _DEC_WS_5E0FFC31_BYTE_WORD_DWORD_FWORD_QWORD_TBYTE_XMMWORD_PTR, nNames.vKeywords );
				AddNames( _DEC_WS_F1DC543D_LOCK_REP_REPE_REPNE_SHORT_NEAR_FAR_ST_NOTRACK_XACQUIRE_XRELEASE_BND_OFFSET, nNames.vKeywords );
				AddNames( _DEC_WS_8F85BDDE_YMMWORD_ZMMWORD_MMWORD_BCST_Z_SAE_RN_SAE_RD_SAE_RU_SAE_RZ_SAE, nNames.vKeywords );
				AddNames( _DEC_WS_8B1A1F4E_EQ_LT_LE_UNORD_NEQ_NLT_NLE_ORD_EQ_UQ_NGE_NGT_FALSE_NEQ_OQ_GE_GT_TRUE_EQ_OS_LT_OQ_LE_OQ_UNORD_S_NEQ_US_NLT_UQ_NLE_UQ_ORD_S_EQ_US_NGE_UQ_NGT_UQ_FALSE_OS_NEQ_OS_GE_OQ_GT_OQ_TRUE_US, nNames.vFloatPredicates );
				AddNames( _DEC_WS_86ABF32D_EQ_LT_LE_FALSE_NEQ_NLT_NLE_TRUE, nNames.vIntPredicates );
				AddNames( _DEC_WS_3E874E1C_LT_LE_GT_GE_EQ_NEQ_FALSE_TRUE, nNames.vXopPredicates );
				AddNames( _DEC_WS_1D8F6CE2_LQLQ_HQLQ_LQHQ_HQHQ, nNames.vClmulForms );
			}
			catch ( ... ) {}
			return nNames;
		}();
		return nNamesStatic;
	}

	/**
	 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
	 *
	 * \param _swsNames The names.
	 * \param _vList The list.
	 **/
	void CDisasmX86Formatter::AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList ) {
		CSecureWString swsCur;
		for ( size_t I = 0; I < _swsNames.size(); ++I ) {
			if ( _swsNames[I] == L'|' ) {
				_vList.push_back( swsCur );
				swsCur.clear();
			}
			else { swsCur.push_back( _swsNames[I] ); }
		}
		_vList.push_back( swsCur );
	}

	/**
	 * Formats one explicit operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Index The index of the operand.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _ui8Highlight The highlight of the instruction.
	 * \param _dtText Receives the text and tokens.
	 **/
	void CDisasmX86Formatter::FormatOperand( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		uint8_t _ui8Highlight, MX_DIS_TEXT &_dtText ) const {
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[_ui8Index];
		std::wstring wsPart;
		switch ( doOp.ui8Kind ) {
			case MX_DOK_REGISTER : {
				if ( doOp.rRegister.ui32Id == CDisasmX86::MX_R_ST0 && !(_dfoOptions.ui64Flags & MX_DFO_FPU_ST0) ) {
					AppendToken( _dtText, Keyword( MX_K_ST, _dfoOptions.ui8RegisterCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, _ui8Index );
				}
				else { AppendToken( _dtText, RegisterName( doOp.rRegister.ui32Id, _dfoOptions.ui8RegisterCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, _ui8Index ); }
				break;
			}
			case MX_DOK_IMMEDIATE : {
				uint8_t ui8OverToken = MX_DTK_IMMEDIATE;
				bool bOverAddress = false;
				if ( OperandOverride( _diInstruction, _ui8Index, doOp.ui64Value, doOp.ui32SizeBits, _dfoOptions, _pdsSymbols, wsPart, ui8OverToken, bOverAddress ) ) {
					if ( bOverAddress ) { AppendToken( _dtText, Keyword( MX_K_OFFSET, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Index ); }
					AppendToken( _dtText, wsPart, ui8OverToken, MX_DHL_PLAIN, _ui8Index );
					break;
				}
				wsPart.clear();
				const bool bSigned = (_dfoOptions.ui64Flags & MX_DFO_SIGNED_IMMEDIATES) && (doOp.ui32Flags & MX_DOF_SIGN_EXTENDED);
				CSecureWString swsSym;
				int64_t i64Off = 0;
				if ( (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) && _pdsSymbols && doOp.ui32SizeBits >= 32 && doOp.ui8ValueBytes >= 4 &&
					_pdsSymbols->AddressToSymbol( doOp.ui64Value, swsSym, i64Off ) && i64Off == 0 && !swsSym.empty() ) {
					AppendToken( _dtText, Keyword( MX_K_OFFSET, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Index );
					wsPart.assign( swsSym.c_str() );
					AppendToken( _dtText, wsPart, MX_DTK_SYMBOL, MX_DHL_PLAIN, _ui8Index );
					break;
				}
				FormatNumber( doOp.ui64Value, doOp.ui32SizeBits, bSigned, true, _dfoOptions, wsPart );
				AppendToken( _dtText, wsPart, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, _ui8Index );
				break;
			}
			case MX_DOK_ADDRESS : {
				if ( (_dfoOptions.ui64Flags & MX_DFO_SHORT) && (_diInstruction.ui32FlowFlags & MX_DFF_SHORT) ) {
					AppendToken( _dtText, Keyword( MX_K_SHORT, _dfoOptions.ui8KeywordCase ) + L' ', MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Index );
				}
				AppendAddress( doOp.ui64Value, AddressBits( _diInstruction ), _dfoOptions, _pdsSymbols, _dtText, _ui8Highlight, _ui8Index );
				break;
			}
			case MX_DOK_FAR_ADDRESS : {
				if ( _dfoOptions.ui64Flags & MX_DFO_PTR ) {
					wsPart = Keyword( MX_K_FAR, _dfoOptions.ui8KeywordCase );
					wsPart.push_back( L' ' );
					wsPart += Keyword( MX_K_PTR, _dfoOptions.ui8KeywordCase );
					wsPart.push_back( L' ' );
					AppendToken( _dtText, wsPart, MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Index );
					wsPart.clear();
				}
				FormatNumber( doOp.ui64Selector, 16, false, true, _dfoOptions, wsPart );
				wsPart.push_back( L':' );
				FormatNumber( doOp.ui64Value, doOp.ui32SizeBits - 16, false, true, _dfoOptions, wsPart );
				AppendToken( _dtText, wsPart, MX_DTK_ADDRESS, _ui8Highlight, _ui8Index );
				break;
			}
			case MX_DOK_MEMORY : {
				FormatMemory( _diInstruction, _ui8Index, _dfoOptions, _pdsSymbols, _dtText );
				break;
			}
			default : { break; }
		}
	}

	/**
	 * Formats a memory operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Index The index of the operand.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text and tokens.
	 **/
	void CDisasmX86Formatter::FormatMemory( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_TEXT &_dtText ) const {
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[_ui8Index];
		const MX_DIS_MEMORY & dmMem = doOp.mMemory;
		std::wstring wsPart;
		if ( ShowSize( _diInstruction, _ui8Index, _dfoOptions ) ) {
			uint32_t ui32Keyword = MX_K_TOTAL;
			switch ( doOp.ui32SizeBits ) {
				case 8 : { ui32Keyword = MX_K_BYTE; break; }
				case 16 : { ui32Keyword = MX_K_WORD; break; }
				case 32 : { ui32Keyword = MX_K_DWORD; break; }
				case 48 : { ui32Keyword = MX_K_FWORD; break; }
				case 64 : {
					ui32Keyword = MX_K_QWORD;
					for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
						if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_REGISTER && _diInstruction.oOperands[I].rRegister.ui8Class == MX_DRC_MMX ) { ui32Keyword = MX_K_MMWORD; }
					}
					break;
				}
				case 80 : { ui32Keyword = MX_K_TBYTE; break; }
				case 128 : { ui32Keyword = MX_K_XMMWORD; break; }
				case 256 : { ui32Keyword = MX_K_YMMWORD; break; }
				case 512 : { ui32Keyword = MX_K_ZMMWORD; break; }
				default : { break; }
			}
			if ( ui32Keyword != MX_K_TOTAL ) {
				wsPart = Keyword( ui32Keyword, _dfoOptions.ui8KeywordCase );
				if ( (doOp.ui32Flags & MX_DOF_BROADCAST) && (_dfoOptions.ui64Flags & MX_DFO_DECORATORS) ) {
					wsPart.push_back( L' ' );
					wsPart += Keyword( MX_K_BCST, _dfoOptions.ui8KeywordCase );
				}
				else if ( _dfoOptions.ui64Flags & MX_DFO_PTR ) {
					wsPart.push_back( L' ' );
					wsPart += Keyword( MX_K_PTR, _dfoOptions.ui8KeywordCase );
				}
				wsPart.push_back( L' ' );
				AppendToken( _dtText, wsPart, MX_DTK_SIZE_KEYWORD, MX_DHL_MEMORY, _ui8Index );
				wsPart.clear();
			}
		}
		const bool bKnown = (dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN) != 0;
		const bool bPcRel = (dmMem.ui32Flags & MX_DMF_PC_RELATIVE) != 0;
		const bool bAbsolute = !dmMem.rBase.Valid() && !dmMem.rIndex.Valid();
		CSecureWString swsSym;
		int64_t i64SymOff = 0;
		const bool bSymbol = bKnown && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) && _pdsSymbols && (bPcRel ? (_dfoOptions.ui64Flags & MX_DFO_PC_RELATIVE_AS_ABSOLUTE) != 0 : bAbsolute) &&
			_pdsSymbols->AddressToSymbol( dmMem.ui64Address, swsSym, i64SymOff ) && !swsSym.empty();
		const bool bOverride = (dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT);
		const bool bStringDest = (doOp.ui32Flags & MX_DOF_STRING_DESTINATION) != 0;
		const bool bAddressOnly = (doOp.ui32Flags & MX_DOF_ADDRESS_ONLY) != 0;
		const bool bShowSeg = dmMem.rSegment.Valid() && ((bAbsolute && !bPcRel && !bSymbol) || (!bAddressOnly && (bOverride || bStringDest || (_dfoOptions.ui64Flags & MX_DFO_DEFAULT_SEGMENTS))));
		if ( bShowSeg ) {
			wsPart = RegisterName( dmMem.rSegment.ui32Id, _dfoOptions.ui8RegisterCase );
			wsPart.push_back( L':' );
			AppendToken( _dtText, wsPart, MX_DTK_SEGMENT, MX_DHL_MEMORY, _ui8Index );
			wsPart.clear();
		}
		AppendToken( _dtText, std::wstring( 1, L'[' ), MX_DTK_MEMORY_OPEN, MX_DHL_MEMORY, _ui8Index );
		const std::wstring wsPlus = (_dfoOptions.ui64Flags & MX_DFO_SPACES_IN_ADDRESSES) ? std::wstring( { L' ', L'+', L' ' } ) : std::wstring( 1, L'+' );
		const std::wstring wsMinus = (_dfoOptions.ui64Flags & MX_DFO_SPACES_IN_ADDRESSES) ? std::wstring( { L' ', L'-', L' ' } ) : std::wstring( 1, L'-' );
		if ( bPcRel && (_dfoOptions.ui64Flags & MX_DFO_PC_RELATIVE_AS_ABSOLUTE) ) {
			if ( bSymbol ) { AppendSymbol( swsSym, i64SymOff, _dfoOptions, _dtText, _ui8Index ); }
			else {
				FormatNumber( dmMem.ui64Address, dmMem.ui16AddressBits, false, false, _dfoOptions, wsPart );
				AppendToken( _dtText, wsPart, MX_DTK_ADDRESS, MX_DHL_MEMORY, _ui8Index );
			}
		}
		else if ( bAbsolute && bSymbol ) {
			AppendSymbol( swsSym, i64SymOff, _dfoOptions, _dtText, _ui8Index );
		}
		else {
			bool bAny = false;
			if ( dmMem.rBase.Valid() ) {
				AppendToken( _dtText, RegisterName( dmMem.rBase.ui32Id, _dfoOptions.ui8RegisterCase ), MX_DTK_REGISTER, MX_DHL_MEMORY, _ui8Index );
				bAny = true;
			}
			if ( dmMem.rIndex.Valid() && !(doOp.ui32Flags & MX_DOF_TABLE_LOOKUP) ) {
				if ( bAny ) { AppendToken( _dtText, wsPlus, MX_DTK_OPERATOR, MX_DHL_MEMORY, _ui8Index ); }
				AppendToken( _dtText, RegisterName( dmMem.rIndex.ui32Id, _dfoOptions.ui8RegisterCase ), MX_DTK_REGISTER, MX_DHL_MEMORY, _ui8Index );
				if ( dmMem.ui8Scale > 1 || (dmMem.ui8Scale == 1 && ((_dfoOptions.ui64Flags & MX_DFO_SCALE_ONE) || !dmMem.rBase.Valid())) ) {
					wsPart.assign( 1, L'*' );
					wsPart.push_back( wchar_t( L'0' + dmMem.ui8Scale ) );
					AppendToken( _dtText, wsPart, MX_DTK_OPERATOR, MX_DHL_MEMORY, _ui8Index );
					wsPart.clear();
				}
				bAny = true;
			}
			CSecureWString swsTable;
			int64_t i64TableOff = 0;
			if ( (dmMem.ui32Flags & MX_DMF_DISPLACEMENT) && bAny && !dmMem.rBase.Valid() && dmMem.rIndex.Valid() && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) && _pdsSymbols &&
				dmMem.i64Displacement > 0 && _pdsSymbols->AddressToSymbol( uint64_t( dmMem.i64Displacement ), swsTable, i64TableOff ) && !swsTable.empty() && !i64TableOff ) {
				AppendToken( _dtText, wsPlus, MX_DTK_OPERATOR, MX_DHL_MEMORY, _ui8Index );
				AppendSymbol( swsTable, 0, _dfoOptions, _dtText, _ui8Index );
			}
			else if ( dmMem.ui32Flags & MX_DMF_DISPLACEMENT ) {
				int64_t i64Disp = dmMem.i64Displacement;
				const uint32_t ui32Bits = dmMem.ui16AddressBits ? dmMem.ui16AddressBits : 64;
				if ( !bAny ) {
					FormatNumber( uint64_t( i64Disp ), ui32Bits, false, false, _dfoOptions, wsPart );
					AppendToken( _dtText, wsPart, MX_DTK_ADDRESS, MX_DHL_MEMORY, _ui8Index );
				}
				else if ( i64Disp || bPcRel ) {
					const bool bNeg = i64Disp < 0 && (_dfoOptions.ui64Flags & MX_DFO_NEGATIVE_DISPLACEMENTS);
					AppendToken( _dtText, bNeg ? wsMinus : wsPlus, MX_DTK_OPERATOR, MX_DHL_MEMORY, _ui8Index );
					uint64_t ui64Mag = bNeg ? uint64_t( -i64Disp ) : uint64_t( i64Disp );
					if ( !bNeg && ui32Bits < 64 ) { ui64Mag &= (uint64_t( 1 ) << ui32Bits) - 1; }
					uint8_t ui8OverToken = MX_DTK_IMMEDIATE;
					bool bOverAddress = false;
					if ( OperandOverride( _diInstruction, _ui8Index, ui64Mag, bNeg ? 64 : ui32Bits, _dfoOptions, _pdsSymbols, wsPart, ui8OverToken, bOverAddress ) ) {
						AppendToken( _dtText, wsPart, ui8OverToken, MX_DHL_MEMORY, _ui8Index );
					}
					else {
						wsPart.clear();
						FormatNumber( ui64Mag, bNeg ? 64 : ui32Bits, false, false, _dfoOptions, wsPart );
						AppendToken( _dtText, wsPart, MX_DTK_IMMEDIATE, MX_DHL_MEMORY, _ui8Index );
					}
				}
			}
		}
		AppendToken( _dtText, std::wstring( 1, L']' ), MX_DTK_MEMORY_CLOSE, MX_DHL_MEMORY, _ui8Index );
	}

	/**
	 * Determines whether a memory operand needs a size keyword.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Index The index of the operand.
	 * \param _dfoOptions The options.
	 * \return Returns true if the size keyword is shown.
	 **/
	bool CDisasmX86Formatter::ShowSize( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions ) {
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[_ui8Index];
		if ( (_diInstruction.ui32Mnemonic == CDisasmX86::MX_M_JMPF || _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_CALLF) && doOp.ui32SizeBits ) { return true; }
		if ( (doOp.ui32Flags & (MX_DOF_ADDRESS_ONLY | MX_DOF_FAR_POINTER | MX_DOF_DESCRIPTOR)) || !doOp.ui32SizeBits ) { return false; }
		if ( (doOp.ui32Flags & MX_DOF_BROADCAST) && (_dfoOptions.ui64Flags & MX_DFO_DECORATORS) ) { return true; }
		if ( _dfoOptions.ui8SizeKeywords == MX_DSK_NEVER ) { return false; }
		if ( _dfoOptions.ui8SizeKeywords == MX_DSK_ALWAYS ) { return true; }
		if ( doOp.ui32Flags & (MX_DOF_STRING_SOURCE | MX_DOF_STRING_DESTINATION | MX_DOF_TABLE_LOOKUP) ) { return true; }
		if ( _diInstruction.ui64Groups & MX_DG_PREFETCH ) { return false; }
		switch ( _diInstruction.ui32Mnemonic ) {
			case CDisasmX86::MX_M_CLFLUSH : {}
			case CDisasmX86::MX_M_CLFLUSHOPT : {}
			case CDisasmX86::MX_M_CLWB : {}
			case CDisasmX86::MX_M_INVLPG : {}
			case CDisasmX86::MX_M_FLDCW : {}
			case CDisasmX86::MX_M_FNSTCW : {}
			case CDisasmX86::MX_M_FNSTSW : {}
			case CDisasmX86::MX_M_FLDENV : {}
			case CDisasmX86::MX_M_FNSTENV : {}
			case CDisasmX86::MX_M_FRSTOR : {}
			case CDisasmX86::MX_M_FNSAVE : {}
			case CDisasmX86::MX_M_LDMXCSR : {}
			case CDisasmX86::MX_M_STMXCSR : {}
			case CDisasmX86::MX_M_CMPXCHG16B : { return false; }
			case CDisasmX86::MX_M_MOVZX : {}
			case CDisasmX86::MX_M_MOVSX : {}
			case CDisasmX86::MX_M_MOVSXD : {}
			case CDisasmX86::MX_M_CRC32 : { return true; }
			default : { break; }
		}
		if ( _diInstruction.ui64Groups & (MX_DG_VECTOR | MX_DG_MATRIX) ) {
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
				if ( I == _ui8Index ) { continue; }
				const MX_DIS_OPERAND & doOther = _diInstruction.oOperands[I];
				if ( doOther.ui8Kind != MX_DOK_REGISTER ) { continue; }
				if ( doOther.rRegister.ui8Class != MX_DRC_VECTOR && doOther.rRegister.ui8Class != MX_DRC_MMX ) { continue; }
				if ( doOther.ui32SizeBits == doOp.ui32SizeBits ) { return false; }
			}
			return true;
		}
		for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
			if ( I == _ui8Index ) { continue; }
			const MX_DIS_OPERAND & doOther = _diInstruction.oOperands[I];
			if ( doOther.ui8Kind != MX_DOK_REGISTER ) { continue; }
			if ( doOther.rRegister.ui8Class != MX_DRC_GENERAL && doOther.rRegister.ui8Class != MX_DRC_STACK_POINTER && doOther.rRegister.ui8Class != MX_DRC_SEGMENT ) { continue; }
			if ( doOther.ui32SizeBits == doOp.ui32SizeBits && !(doOther.ui32Flags & MX_DOF_SHIFT_COUNT) ) { return false; }
		}
		return true;
	}

	/**
	 * Appends a code address, as a symbol if there is one.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Bits The size of addresses.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text and tokens.
	 * \param _ui8Highlight The highlight.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasmX86Formatter::AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand ) {
		CSecureWString swsSym;
		int64_t i64Off = 0;
		if ( (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) && _pdsSymbols && _pdsSymbols->AddressToSymbol( _ui64Address, swsSym, i64Off ) && !swsSym.empty() ) {
			AppendSymbol( swsSym, i64Off, _dfoOptions, _dtText, _ui8Operand );
			return;
		}
		std::wstring wsPart;
		MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
		dfoCopy.ui8Radix = MX_DRX_HEX;
		FormatNumber( _ui64Address, _ui32Bits, false, false, dfoCopy, wsPart );
		AppendToken( _dtText, wsPart, MX_DTK_ADDRESS, _ui8Highlight, _ui8Operand );
	}

	/**
	 * Appends a symbol and an offset from it.
	 *
	 * \param _swsSymbol The symbol.
	 * \param _i64Offset The offset.
	 * \param _dfoOptions The options.
	 * \param _dtText Receives the text and tokens.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasmX86Formatter::AppendSymbol( const CSecureWString &_swsSymbol, int64_t _i64Offset, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, MX_DIS_TEXT &_dtText, uint8_t _ui8Operand ) {
		std::wstring wsPart( _swsSymbol.c_str() );
		AppendToken( _dtText, wsPart, MX_DTK_SYMBOL, MX_DHL_PLAIN, _ui8Operand );
		if ( _i64Offset ) {
			wsPart.assign( 1, _i64Offset < 0 ? L'-' : L'+' );
			const uint64_t ui64Mag = _i64Offset < 0 ? uint64_t( -_i64Offset ) : uint64_t( _i64Offset );
			FormatNumber( ui64Mag, 64, false, false, _dfoOptions, wsPart );
			AppendToken( _dtText, wsPart, MX_DTK_OPERATOR, MX_DHL_PLAIN, _ui8Operand );
		}
	}

	/**
	 * Gets the pseudo-instruction name of a comparison whose predicate is an immediate (CMPEQPS for CMPPS with 0, VPCMPLTD for VPCMPD with
	 *	1, PCLMULHQLQDQ for PCLMULQDQ with 1).
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \param _wsName Receives the name.
	 * \return Returns true if the instruction has a pseudo-instruction name (its last explicit operand is then not written).
	 **/
	bool CDisasmX86Formatter::PseudoName( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Case, std::wstring &_wsName ) {
		const MX_DIS_OPERAND * pdoImm = nullptr;
		for ( uint8_t I = _diInstruction.ui8ExplicitOperands; I--; ) {
			if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_IMMEDIATE ) {
				pdoImm = &_diInstruction.oOperands[I];
				break;
			}
			if ( _diInstruction.oOperands[I].ui8Kind != MX_DOK_ROUNDING ) { return false; }
		}
		if ( !pdoImm ) { return false; }
		const uint64_t ui64Imm = pdoImm->ui64Value;
		const bool bVex = _diInstruction.HasPrefix( MX_DPK_VEX2 ) || _diInstruction.HasPrefix( MX_DPK_VEX3 ) || _diInstruction.HasPrefix( MX_DPK_EVEX ) ||
			_diInstruction.HasPrefix( MX_DPK_XOP );
		const MX_NAMES & nNames = Names();
		const std::vector<CSecureWString> * pvList = nullptr;
		size_t sInsert = 0;
		size_t sDrop = 0;
		size_t sIndex = 0;
		switch ( _diInstruction.ui32Mnemonic ) {
			case CDisasmX86::MX_M_CMPPS : {}
			case CDisasmX86::MX_M_CMPPD : {}
			case CDisasmX86::MX_M_CMPSS : {}
			case CDisasmX86::MX_M_CMPSD2 : {
				if ( ui64Imm >= 8 ) { return false; }
				pvList = &nNames.vFloatPredicates;
				sInsert = 3;
				sIndex = size_t( ui64Imm );
				break;
			}
			case CDisasmX86::MX_M_VCMPPS : {}
			case CDisasmX86::MX_M_VCMPPD : {}
			case CDisasmX86::MX_M_VCMPSS : {}
			case CDisasmX86::MX_M_VCMPSD : {}
			case CDisasmX86::MX_M_VCMPPH : {}
			case CDisasmX86::MX_M_VCMPSH : {
				if ( ui64Imm >= (bVex ? 32U : 8U) ) { return false; }
				pvList = &nNames.vFloatPredicates;
				sInsert = 4;
				sIndex = size_t( ui64Imm );
				break;
			}
			case CDisasmX86::MX_M_VPCMPB : {}
			case CDisasmX86::MX_M_VPCMPW : {}
			case CDisasmX86::MX_M_VPCMPD : {}
			case CDisasmX86::MX_M_VPCMPQ : {}
			case CDisasmX86::MX_M_VPCMPUB : {}
			case CDisasmX86::MX_M_VPCMPUW : {}
			case CDisasmX86::MX_M_VPCMPUD : {}
			case CDisasmX86::MX_M_VPCMPUQ : {
				if ( ui64Imm >= 8 ) { return false; }
				pvList = &nNames.vIntPredicates;
				sInsert = 5;
				sIndex = size_t( ui64Imm );
				break;
			}
			case CDisasmX86::MX_M_VPCOMB : {}
			case CDisasmX86::MX_M_VPCOMW : {}
			case CDisasmX86::MX_M_VPCOMD : {}
			case CDisasmX86::MX_M_VPCOMQ : {}
			case CDisasmX86::MX_M_VPCOMUB : {}
			case CDisasmX86::MX_M_VPCOMUW : {}
			case CDisasmX86::MX_M_VPCOMUD : {}
			case CDisasmX86::MX_M_VPCOMUQ : {
				if ( ui64Imm >= 8 ) { return false; }
				pvList = &nNames.vXopPredicates;
				sInsert = 5;
				sIndex = size_t( ui64Imm );
				break;
			}
			case CDisasmX86::MX_M_PCLMULQDQ : {}
			case CDisasmX86::MX_M_VPCLMULQDQ : {
				if ( ui64Imm & ~uint64_t( 0x11 ) ) { return false; }
				pvList = &nNames.vClmulForms;
				sInsert = _diInstruction.ui32Mnemonic == CDisasmX86::MX_M_PCLMULQDQ ? 6 : 7;
				sDrop = 1;
				sIndex = size_t( (ui64Imm & 1) | ((ui64Imm >> 3) & 2) );
				break;
			}
			default : { return false; }
		}
		if ( !pvList || sIndex >= pvList->size() ) { return false; }
		const std::wstring wsBase = MnemonicName( _diInstruction.ui32Mnemonic, MX_DCA_UPPER );
		if ( wsBase.size() < sInsert + sDrop ) { return false; }
		_wsName = wsBase.substr( 0, sInsert );
		_wsName += (*pvList)[sIndex].c_str();
		_wsName += wsBase.substr( sInsert + sDrop );
		ApplyCase( _wsName, 0, _ui8Case );
		return true;
	}

	/**
	 * Appends the EVEX decorators of an operand ({k1}, {z}).
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Index The index of the operand.
	 * \param _dfoOptions The options.
	 * \param _dtText Receives the text and tokens.
	 **/
	void CDisasmX86Formatter::AppendDecorators( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Index, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, MX_DIS_TEXT &_dtText ) {
		if ( !(_dfoOptions.ui64Flags & MX_DFO_DECORATORS) ) { return; }
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[_ui8Index];
		if ( !(doOp.ui32Flags & MX_DOF_MASKED) || !doOp.rMask.Valid() ) { return; }
		std::wstring wsPart( 1, L'{' );
		wsPart += RegisterName( doOp.rMask.ui32Id, _dfoOptions.ui8RegisterCase );
		wsPart.push_back( L'}' );
		AppendToken( _dtText, wsPart, MX_DTK_DECORATOR, MX_DHL_PLAIN, _ui8Index );
		if ( doOp.ui32Flags & MX_DOF_ZEROING ) {
			wsPart.assign( 1, L'{' );
			wsPart += Keyword( MX_K_Z, _dfoOptions.ui8KeywordCase );
			wsPart.push_back( L'}' );
			AppendToken( _dtText, wsPart, MX_DTK_DECORATOR, MX_DHL_PLAIN, _ui8Index );
		}
	}

	/**
	 * Gets the letter added to a mnemonic whose operand or address size is not otherwise visible and is not the default (PUSHW, RETFQ, LOOPD).
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns W, D, Q, or 0.
	 **/
	wchar_t CDisasmX86Formatter::SizeSuffix( const MX_DIS_INSTRUCTION &_diInstruction ) {
		const uint32_t ui32Mode = (_diInstruction.ui32Form >> 16) & 0xFF;
		const uint32_t ui32Os = _diInstruction.ui32Form & 0xFF;
		const uint32_t ui32As = (_diInstruction.ui32Form >> 8) & 0xFF;
		uint32_t ui32Size = 0, ui32Default = 0;
		switch ( _diInstruction.ui32Mnemonic ) {
			case CDisasmX86::MX_M_PUSH : {}
			case CDisasmX86::MX_M_POP : {
				if ( !_diInstruction.ui8ExplicitOperands ) { return 0; }
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
				if ( doOp.ui8Kind != MX_DOK_IMMEDIATE && !(doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui8Class == MX_DRC_SEGMENT) ) { return 0; }
				ui32Size = ui32Os;
				ui32Default = ui32Mode;
				break;
			}
			case CDisasmX86::MX_M_ENTER : {}
			case CDisasmX86::MX_M_LEAVE : {
				ui32Size = ui32Os;
				ui32Default = ui32Mode;
				break;
			}
			case CDisasmX86::MX_M_RET : {
				ui32Size = ui32Os;
				ui32Default = ui32Mode;
				break;
			}
			case CDisasmX86::MX_M_RETF : {
				ui32Size = ui32Os;
				ui32Default = ui32Mode == 16 ? 16 : 32;
				break;
			}
			case CDisasmX86::MX_M_SYSRET : {}
			case CDisasmX86::MX_M_SYSEXIT : {
				if ( ui32Os != 64 ) { return 0; }
				ui32Size = ui32Os;
				ui32Default = 32;
				break;
			}
			case CDisasmX86::MX_M_LOOP : {}
			case CDisasmX86::MX_M_LOOPE : {}
			case CDisasmX86::MX_M_LOOPNE : {
				ui32Size = ui32As;
				ui32Default = ui32Mode;
				break;
			}
			default : { return 0; }
		}
		if ( ui32Size == ui32Default ) { return 0; }
		switch ( ui32Size ) {
			case 16 : { return L'W'; }
			case 32 : { return L'D'; }
			case 64 : { return L'Q'; }
			default : { return 0; }
		}
	}

	/**
	 * Determines whether an instruction is a near branch that a BND prefix applies to.
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns true for near CALL, RET, JMP (but not JMP SHORT), and Jcc.
	 **/
	bool CDisasmX86Formatter::BndCapable( const MX_DIS_INSTRUCTION &_diInstruction ) {
		const uint32_t ui32M = _diInstruction.ui32Mnemonic;
		if ( ui32M >= CDisasmX86::MX_M_JO && ui32M <= CDisasmX86::MX_M_JG ) { return true; }
		switch ( ui32M ) {
			case CDisasmX86::MX_M_CALL : {}
			case CDisasmX86::MX_M_RET : { return true; }
			case CDisasmX86::MX_M_JMP : { return _diInstruction.ui32Opcode != 0xEB; }
			default : { return false; }
		}
	}

	/**
	 * Gets the size of the code addresses an instruction can reach (its operand size outside 64-bit mode).
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns 16, 32, or 64.
	 **/
	uint32_t CDisasmX86Formatter::AddressBits( const MX_DIS_INSTRUCTION &_diInstruction ) {
		const uint32_t ui32Mode = (_diInstruction.ui32Form >> 16) & 0xFF;
		if ( ui32Mode == 64 ) { return 64; }
		return (_diInstruction.ui32Form & 0xFF) == 16 ? 16 : 32;
	}

}	// namespace mx
