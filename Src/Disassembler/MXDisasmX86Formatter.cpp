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
			std::wstring wsMnemonic = MnemonicName( ui32Name, _dfoOptions.ui8MnemonicCase );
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
				if ( !bFirst ) {
					wsPart.assign( 1, L',' );
					if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { wsPart.push_back( L' ' ); }
					AppendToken( _dtText, wsPart, MX_DTK_SEPARATOR, MX_DHL_PLAIN, I );
				}
				bFirst = false;
				FormatOperand( _diInstruction, I, _dfoOptions, _pdsSymbols, ui8Highlight, _dtText );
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
			MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_PC_RELATIVE_AS_ABSOLUTE | MX_DFO_HIGHLIGHT_OPERANDS | MX_DFO_DUMP;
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
				AddNames( _DEC_WS_17B3CBED_FNSTSW_FSUB_FSUBP_FSUBR_FSUBRP_FTST_FUCOM_FUCOMP_FUCOMPP_FXAM_FXCH_FXTRACT_FYL2X_FYL2XP1_FNENI_FNDISI_FNSETPM_FSTP_FXCH_FXCH_FSTP_FSTP_FCOM_FCOMP_FCOMP_FRSTPM_FCOMI_FCOMIP_FUCOMI_FUCOMIP_FCMOVB_FCMOVE_FCMOVBE_FCMOVU_FCMOVNB_FCMOVNE_FCMOVNBE_FCMOVNU, nNames.vMnemonics );
				AddNames( _DEC_WS_DE5D60AA_RAX_RCX_RDX_RBX_RSP_RBP_RSI_RDI_R8_R9_R10_R11_R12_R13_R14_R15_RIP_RFLAGS_ES_CS_SS_DS_FS_GS_ST_0__ST_1__ST_2__ST_3__ST_4__ST_5__ST_6__ST_7__________________________________EAX_ECX_EDX_EBX_ESP_EBP_ESI_EDI_R8D_R9D_R10D_R11D_R12D_R13D_R14D_R15D_AX_CX_DX_BX_SP_BP_SI_DI_R8W_R9W_R10W_R11W_R12W_R13W_R14W_R15W_AL_CL_DL_BL, nNames.vRegisters );
				AddNames( _DEC_WS_892D3C5A_SPL_BPL_SIL_DIL_R8B_R9B_R10B_R11B_R12B_R13B_R14B_R15B_AH_CH_DH_BH_EIP_IP_EFLAGS_FLAGS_________CR0_CR1_CR2_CR3_CR4_CR5_CR6_CR7_CR8_CR9_CR10_CR11_CR12_CR13_CR14_CR15_DR0_DR1_DR2_DR3_DR4_DR5_DR6_DR7_DR8_DR9_DR10_DR11_DR12_DR13_DR14_DR15_TR0_TR1_TR2_TR3_TR4_TR5_TR6_TR7_FPCW_FPSW_FPTW__GDTR_IDTR_LDTR_TR_MM0_MM1_MM2_MM3_MM4_MM5_MM6_MM7_________XMM0_XMM1_XMM2_XMM3_XMM4_XMM5_XMM6_XMM7, nNames.vRegisters );
				AddNames( _DEC_WS_5E91402C_XMM8_XMM9_XMM10_XMM11_XMM12_XMM13_XMM14_XMM15_XMM16_XMM17_XMM18_XMM19_XMM20_XMM21_XMM22_XMM23_XMM24_XMM25_XMM26_XMM27_XMM28_XMM29_XMM30_XMM31_YMM0_YMM1_YMM2_YMM3_YMM4_YMM5_YMM6_YMM7_YMM8_YMM9_YMM10_YMM11_YMM12_YMM13_YMM14_YMM15_YMM16_YMM17_YMM18_YMM19_YMM20_YMM21_YMM22_YMM23_YMM24_YMM25_YMM26_YMM27_YMM28_YMM29_YMM30_YMM31_ZMM0_ZMM1_ZMM2_ZMM3_ZMM4_ZMM5_ZMM6_ZMM7_ZMM8_ZMM9_ZMM10_ZMM11_ZMM12_ZMM13_ZMM14_ZMM15_ZMM16_ZMM17_ZMM18_ZMM19_ZMM20_ZMM21_ZMM22_ZMM23_ZMM24_ZMM25_ZMM26_ZMM27_ZMM28_ZMM29_ZMM30_ZMM31_K0_K1_K2_K3_K4_K5_K6_K7_MXCSR, nNames.vRegisters );
				AddNames( _DEC_WS_5E0FFC31_BYTE_WORD_DWORD_FWORD_QWORD_TBYTE_XMMWORD_PTR, nNames.vKeywords );
				AddNames( _DEC_WS_F1DC543D_LOCK_REP_REPE_REPNE_SHORT_NEAR_FAR_ST_NOTRACK_XACQUIRE_XRELEASE_BND_OFFSET, nNames.vKeywords );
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
				case 64 : { ui32Keyword = MX_K_QWORD; break; }
				case 80 : { ui32Keyword = MX_K_TBYTE; break; }
				case 128 : { ui32Keyword = MX_K_XMMWORD; break; }
				default : { break; }
			}
			if ( ui32Keyword != MX_K_TOTAL ) {
				wsPart = Keyword( ui32Keyword, _dfoOptions.ui8KeywordCase );
				if ( _dfoOptions.ui64Flags & MX_DFO_PTR ) {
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
			if ( dmMem.ui32Flags & MX_DMF_DISPLACEMENT ) {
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
					FormatNumber( ui64Mag, bNeg ? 64 : ui32Bits, false, false, _dfoOptions, wsPart );
					AppendToken( _dtText, wsPart, MX_DTK_IMMEDIATE, MX_DHL_MEMORY, _ui8Index );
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
