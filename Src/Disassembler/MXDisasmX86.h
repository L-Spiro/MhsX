#pragma once

#include "../MXMhsX.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasmX86
	 * \brief The x86 decoder: 16-bit (8086 through 80286 and the 16-bit modes of later CPUs), 32-bit (IA-32), and 64-bit (x86-64) code.
	 *
	 * Decodes the general-purpose, x87, and system instructions, the BMI1/BMI2 instructions, and the LOCK, REP, segment, operand-size,
	 *	address-size, and REX prefixes.  SIMD instructions (MMX, 3DNow!, SSE, AVX, AVX-512, XOP) are decoded only far enough to know their
	 *	lengths: they get the mnemonic MX_M_SIMD and no operands, so that code can be followed through them.
	 **/
	class CDisasmX86 : public CDisassemblerBase {
	public :
		CDisasmX86( uint32_t _ui32Architecture = MX_DA_X86_64 );
		virtual ~CDisasmX86();


		// == Enumerations.
		/** Mnemonics.  MX_M_INVALID marks an invalid encoding and MX_M_SIMD a SIMD instruction that is decoded only for its length. */
		enum MX_MNEMONICS : uint16_t {
			MX_M_INVALID, MX_M_SIMD, MX_M_ADD, MX_M_SUB, MX_M_CMP, MX_M_NEG, MX_M_ADC, MX_M_SBB, MX_M_INC, MX_M_DEC, MX_M_AND, MX_M_OR, MX_M_XOR, MX_M_TEST,
			MX_M_NOT, MX_M_ROL, MX_M_ROR, MX_M_RCL, MX_M_RCR, MX_M_SHL, MX_M_SHR, MX_M_SAL, MX_M_SAR, MX_M_SHLD, MX_M_SHRD, MX_M_MUL, MX_M_IMUL, MX_M_DIV,
			MX_M_IDIV, MX_M_DAA, MX_M_DAS, MX_M_AAA, MX_M_AAS, MX_M_AAM, MX_M_AAD, MX_M_SALC, MX_M_BT, MX_M_BTS, MX_M_BTR, MX_M_BTC, MX_M_BSF, MX_M_BSR,
			MX_M_POPCNT, MX_M_LZCNT, MX_M_TZCNT, MX_M_BSWAP, MX_M_MOV, MX_M_MOVZX, MX_M_MOVSX, MX_M_MOVSXD, MX_M_MOVBE, MX_M_MOVNTI, MX_M_LEA, MX_M_XCHG,
			MX_M_XADD, MX_M_CMPXCHG, MX_M_CMPXCHG8B, MX_M_CMPXCHG16B, MX_M_NOP, MX_M_PAUSE, MX_M_PUSH, MX_M_POP, MX_M_PUSHA, MX_M_PUSHAD, MX_M_POPA,
			MX_M_POPAD, MX_M_PUSHF, MX_M_PUSHFD, MX_M_PUSHFQ, MX_M_POPF, MX_M_POPFD, MX_M_POPFQ, MX_M_ENTER, MX_M_LEAVE, MX_M_CBW, MX_M_CWDE, MX_M_CDQE,
			MX_M_CWD, MX_M_CDQ, MX_M_CQO, MX_M_LAHF, MX_M_SAHF, MX_M_CLC, MX_M_STC, MX_M_CMC, MX_M_CLD, MX_M_STD, MX_M_CLI, MX_M_STI, MX_M_JO, MX_M_JNO,
			MX_M_JB, MX_M_JAE, MX_M_JE, MX_M_JNE, MX_M_JBE, MX_M_JA, MX_M_JS, MX_M_JNS, MX_M_JP, MX_M_JNP, MX_M_JL, MX_M_JGE, MX_M_JLE, MX_M_JG, MX_M_JCXZ,
			MX_M_JECXZ, MX_M_JRCXZ, MX_M_LOOP, MX_M_LOOPE, MX_M_LOOPNE, MX_M_JMP, MX_M_JMPF, MX_M_CALL, MX_M_CALLF, MX_M_RET, MX_M_RETF, MX_M_IRET, MX_M_IRETD,
			MX_M_IRETQ, MX_M_INT, MX_M_INT3, MX_M_INT1, MX_M_INTO, MX_M_BOUND, MX_M_ARPL, MX_M_SETO, MX_M_SETNO, MX_M_SETB, MX_M_SETAE, MX_M_SETE, MX_M_SETNE,
			MX_M_SETBE, MX_M_SETA, MX_M_SETS, MX_M_SETNS, MX_M_SETP, MX_M_SETNP, MX_M_SETL, MX_M_SETGE, MX_M_SETLE, MX_M_SETG, MX_M_CMOVO, MX_M_CMOVNO,
			MX_M_CMOVB, MX_M_CMOVAE, MX_M_CMOVE, MX_M_CMOVNE, MX_M_CMOVBE, MX_M_CMOVA, MX_M_CMOVS, MX_M_CMOVNS, MX_M_CMOVP, MX_M_CMOVNP, MX_M_CMOVL,
			MX_M_CMOVGE, MX_M_CMOVLE, MX_M_CMOVG, MX_M_MOVSB, MX_M_MOVSW, MX_M_MOVSD, MX_M_MOVSQ, MX_M_CMPSB, MX_M_CMPSW, MX_M_CMPSD, MX_M_CMPSQ, MX_M_SCASB,
			MX_M_SCASW, MX_M_SCASD, MX_M_SCASQ, MX_M_STOSB, MX_M_STOSW, MX_M_STOSD, MX_M_STOSQ, MX_M_LODSB, MX_M_LODSW, MX_M_LODSD, MX_M_LODSQ, MX_M_INSB,
			MX_M_INSW, MX_M_INSD, MX_M_OUTSB, MX_M_OUTSW, MX_M_OUTSD, MX_M_IN, MX_M_OUT, MX_M_XLAT, MX_M_WAIT, MX_M_HLT, MX_M_LDS, MX_M_LES, MX_M_LFS,
			MX_M_LGS, MX_M_LSS, MX_M_CPUID, MX_M_RDTSC, MX_M_RDTSCP, MX_M_RDPMC, MX_M_RDMSR, MX_M_WRMSR, MX_M_RDRAND, MX_M_RDSEED, MX_M_RDPID, MX_M_SYSCALL,
			MX_M_SYSRET, MX_M_SYSENTER, MX_M_SYSEXIT, MX_M_UD0, MX_M_UD1, MX_M_UD2, MX_M_SLDT, MX_M_STR, MX_M_LLDT, MX_M_LTR, MX_M_VERR, MX_M_VERW, MX_M_SGDT,
			MX_M_SIDT, MX_M_LGDT, MX_M_LIDT, MX_M_SMSW, MX_M_LMSW, MX_M_INVLPG, MX_M_LAR, MX_M_LSL, MX_M_CLTS, MX_M_INVD, MX_M_WBINVD, MX_M_RSM, MX_M_SWAPGS,
			MX_M_GETSEC, MX_M_MONITOR, MX_M_MWAIT, MX_M_MONITORX, MX_M_MWAITX, MX_M_CLZERO, MX_M_CLAC, MX_M_STAC, MX_M_XGETBV, MX_M_XSETBV, MX_M_SERIALIZE,
			MX_M_RDPKRU, MX_M_WRPKRU, MX_M_XEND, MX_M_XTEST, MX_M_XBEGIN, MX_M_XABORT, MX_M_VMCALL, MX_M_VMLAUNCH, MX_M_VMRESUME, MX_M_VMXOFF, MX_M_VMFUNC,
			MX_M_VMREAD, MX_M_VMWRITE, MX_M_VMPTRLD, MX_M_VMPTRST, MX_M_VMCLEAR, MX_M_VMXON, MX_M_VMRUN, MX_M_VMMCALL, MX_M_VMLOAD, MX_M_VMSAVE, MX_M_STGI,
			MX_M_CLGI, MX_M_SKINIT, MX_M_INVLPGA, MX_M_ENCLS, MX_M_ENCLU, MX_M_PREFETCH, MX_M_PREFETCHW, MX_M_PREFETCHNTA, MX_M_PREFETCHT0, MX_M_PREFETCHT1,
			MX_M_PREFETCHT2, MX_M_ENDBR32, MX_M_ENDBR64, MX_M_FXSAVE, MX_M_FXRSTOR, MX_M_FXSAVE64, MX_M_FXRSTOR64, MX_M_LDMXCSR, MX_M_STMXCSR, MX_M_XSAVE,
			MX_M_XRSTOR, MX_M_XSAVEOPT, MX_M_XSAVE64, MX_M_XRSTOR64, MX_M_XSAVEOPT64, MX_M_XSAVEC, MX_M_XSAVES, MX_M_XRSTORS, MX_M_XSAVEC64, MX_M_XSAVES64,
			MX_M_XRSTORS64, MX_M_CLFLUSH, MX_M_CLFLUSHOPT, MX_M_CLWB, MX_M_LFENCE, MX_M_MFENCE, MX_M_SFENCE, MX_M_RDFSBASE, MX_M_RDGSBASE, MX_M_WRFSBASE,
			MX_M_WRGSBASE, MX_M_CRC32, MX_M_ADCX, MX_M_ADOX, MX_M_ANDN, MX_M_BEXTR, MX_M_BLSI, MX_M_BLSMSK, MX_M_BLSR, MX_M_BZHI, MX_M_MULX, MX_M_PDEP,
			MX_M_PEXT, MX_M_RORX, MX_M_SARX, MX_M_SHLX, MX_M_SHRX, MX_M_INCSSPD, MX_M_INCSSPQ, MX_M_RDSSPD, MX_M_RDSSPQ, MX_M_SAVEPREVSSP, MX_M_RSTORSSP,
			MX_M_SETSSBSY, MX_M_CLRSSBSY, MX_M_WRSSD, MX_M_WRSSQ, MX_M_WRUSSD, MX_M_WRUSSQ, MX_M_PCONFIG, MX_M_ENCLV, MX_M_INVPCID, MX_M_INVEPT, MX_M_INVVPID,
			MX_M_WBNOINVD, MX_M_UMONITOR, MX_M_UMWAIT, MX_M_TPAUSE, MX_M_CLDEMOTE, MX_M_PTWRITE, MX_M_MOVDIRI, MX_M_MOVDIR64B, MX_M_ENQCMD, MX_M_ENQCMDS,
			MX_M_RDPRU, MX_M_MCOMMIT, MX_M_HRESET, MX_M_UIRET, MX_M_TESTUI, MX_M_CLUI, MX_M_STUI, MX_M_SENDUIPI, MX_M_PREFETCHWT1, MX_M_PREFETCHIT0,
			MX_M_PREFETCHIT1, MX_M_INVLPGB, MX_M_TLBSYNC, MX_M_WRMSRNS, MX_M_XSUSLDTRK, MX_M_XRESLDTRK, MX_M_PSMASH, MX_M_PVALIDATE, MX_M_RMPADJUST,
			MX_M_RMPUPDATE, MX_M_ERETS, MX_M_ERETU, MX_M_RDMSRLIST, MX_M_WRMSRLIST, MX_M_PBNDKB, MX_M_SEAMCALL, MX_M_SEAMRET, MX_M_SEAMOPS, MX_M_TDCALL,
			MX_M_VMGEXIT, MX_M_RMPQUERY, MX_M_XSTORE, MX_M_XCRYPTECB, MX_M_XCRYPTCBC, MX_M_XCRYPTCTR, MX_M_XCRYPTCFB, MX_M_XCRYPTOFB, MX_M_MONTMUL, MX_M_XSHA1,
			MX_M_XSHA256, MX_M_F2XM1, MX_M_FABS, MX_M_FADD, MX_M_FADDP, MX_M_FBLD, MX_M_FBSTP, MX_M_FCHS, MX_M_FNCLEX, MX_M_FCOM, MX_M_FCOMP, MX_M_FCOMPP,
			MX_M_FCOS, MX_M_FDECSTP, MX_M_FDIV, MX_M_FDIVP, MX_M_FDIVR, MX_M_FDIVRP, MX_M_FFREE, MX_M_FFREEP, MX_M_FIADD, MX_M_FICOM, MX_M_FICOMP, MX_M_FIDIV,
			MX_M_FIDIVR, MX_M_FILD, MX_M_FIMUL, MX_M_FINCSTP, MX_M_FNINIT, MX_M_FIST, MX_M_FISTP, MX_M_FISTTP, MX_M_FISUB, MX_M_FISUBR, MX_M_FLD, MX_M_FLD1,
			MX_M_FLDCW, MX_M_FLDENV, MX_M_FLDL2E, MX_M_FLDL2T, MX_M_FLDLG2, MX_M_FLDLN2, MX_M_FLDPI, MX_M_FLDZ, MX_M_FMUL, MX_M_FMULP, MX_M_FNOP, MX_M_FPATAN,
			MX_M_FPREM, MX_M_FPREM1, MX_M_FPTAN, MX_M_FRNDINT, MX_M_FRSTOR, MX_M_FNSAVE, MX_M_FSCALE, MX_M_FSIN, MX_M_FSINCOS, MX_M_FSQRT, MX_M_FST,
			MX_M_FNSTCW, MX_M_FNSTENV, MX_M_FSTP, MX_M_FNSTSW, MX_M_FSUB, MX_M_FSUBP, MX_M_FSUBR, MX_M_FSUBRP, MX_M_FTST, MX_M_FUCOM, MX_M_FUCOMP,
			MX_M_FUCOMPP, MX_M_FXAM, MX_M_FXCH, MX_M_FXTRACT, MX_M_FYL2X, MX_M_FYL2XP1, MX_M_FNENI, MX_M_FNDISI, MX_M_FNSETPM, MX_M_FSTP1, MX_M_FXCH4,
			MX_M_FXCH7, MX_M_FSTP8, MX_M_FSTP9, MX_M_FCOM2, MX_M_FCOMP3, MX_M_FCOMP5, MX_M_FRSTPM, MX_M_FCOMI, MX_M_FCOMIP, MX_M_FUCOMI, MX_M_FUCOMIP,
			MX_M_FCMOVB, MX_M_FCMOVE, MX_M_FCMOVBE, MX_M_FCMOVU, MX_M_FCMOVNB, MX_M_FCMOVNE, MX_M_FCMOVNBE, MX_M_FCMOVNU,
			MX_M_TOTAL,																				/**< The number of mnemonics. */
		};

		/** Registers (MX_DIS_REGISTER::ui32Id).  IDs below 64 are full registers (usable in MX_DIS_CPU_STATE); the others are parts of them or system registers. */
		enum MX_REGISTERS : uint32_t {
			MX_R_RAX														= 0,					/**< RAX (the general registers are RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI, R8 to R15, in encoding order). */
			MX_R_RIP														= 16,					/**< RIP. */
			MX_R_RFLAGS														= 17,					/**< RFLAGS. */
			MX_R_ES															= 18,					/**< ES (then CS, SS, DS, FS, GS, in encoding order). */
			MX_R_CS															= 19,					/**< CS. */
			MX_R_SS															= 20,					/**< SS. */
			MX_R_DS															= 21,					/**< DS. */
			MX_R_FS															= 22,					/**< FS. */
			MX_R_GS															= 23,					/**< GS. */
			MX_R_ST0														= 24,					/**< ST(0) (then ST(1) to ST(7)). */
			MX_R_EAX														= 64,					/**< EAX (then the other 32-bit general registers, in encoding order). */
			MX_R_AX															= 80,					/**< AX (then the other 16-bit general registers, in encoding order). */
			MX_R_AL															= 96,					/**< AL (then CL, DL, BL, SPL, BPL, SIL, DIL, R8B to R15B). */
			MX_R_AH															= 112,					/**< AH (then CH, DH, BH). */
			MX_R_EIP														= 116,					/**< EIP. */
			MX_R_IP															= 117,					/**< IP. */
			MX_R_EFLAGS														= 118,					/**< EFLAGS. */
			MX_R_FLAGS														= 119,					/**< FLAGS. */
			MX_R_CR0														= 128,					/**< CR0 (then CR1 to CR15). */
			MX_R_DR0														= 144,					/**< DR0 (then DR1 to DR15). */
			MX_R_TR0														= 160,					/**< TR0 (then TR1 to TR7, the 80386/80486 test registers). */
			MX_R_FPCW														= 168,					/**< The x87 control word. */
			MX_R_FPSW														= 169,					/**< The x87 status word. */
			MX_R_FPTW														= 170,					/**< The x87 tag word. */
			MX_R_GDTR														= 172,					/**< GDTR. */
			MX_R_IDTR														= 173,					/**< IDTR. */
			MX_R_LDTR														= 174,					/**< LDTR. */
			MX_R_TR															= 175,					/**< The task register. */
			MX_R_MM0														= 176,					/**< MM0 (then MM1 to MM7). */
			MX_R_XMM0														= 192,					/**< XMM0 (then XMM1 to XMM31). */
			MX_R_YMM0														= 224,					/**< YMM0 (then YMM1 to YMM31). */
			MX_R_ZMM0														= 256,					/**< ZMM0 (then ZMM1 to ZMM31). */
			MX_R_K0															= 288,					/**< K0 (then K1 to K7). */
			MX_R_MXCSR														= 296,					/**< MXCSR. */
			MX_R_TOTAL														= 297,					/**< One more than the largest register ID. */
		};

		/** Operand types of the opcode tables, after the notation of the Intel and AMD manuals. */
		enum MX_OPERAND_TYPES : uint8_t {
			MX_OT_NONE, MX_OT_Eb, MX_OT_Ew, MX_OT_Ed, MX_OT_Eq, MX_OT_Ev, MX_OT_Ey, MX_OT_Ewv, MX_OT_Gb, MX_OT_Gw, MX_OT_Gd, MX_OT_Gv, MX_OT_Gy, MX_OT_Gz,
			MX_OT_M, MX_OT_Mb, MX_OT_Mw, MX_OT_Md, MX_OT_Mq, MX_OT_Mv, MX_OT_My, MX_OT_Mp, MX_OT_Ms, MX_OT_Ma, MX_OT_Mdq, MX_OT_Mfx, MX_OT_Mxs, MX_OT_Ry,
			MX_OT_Ib, MX_OT_Ibs, MX_OT_Iw, MX_OT_Iz, MX_OT_Iv, MX_OT_I1, MX_OT_Jb, MX_OT_Jz, MX_OT_Ap, MX_OT_Ob, MX_OT_Ov, MX_OT_Zb, MX_OT_Zv, MX_OT_Zy,
			MX_OT_Zd64, MX_OT_AL, MX_OT_CL, MX_OT_DX, MX_OT_eAX, MX_OT_ES, MX_OT_CS, MX_OT_SS, MX_OT_DS, MX_OT_FS, MX_OT_GS, MX_OT_Sw, MX_OT_Cd, MX_OT_Dd,
			MX_OT_Td, MX_OT_Xb, MX_OT_Xv, MX_OT_Xz, MX_OT_Yb, MX_OT_Yv, MX_OT_Yz, MX_OT_XLAT, MX_OT_By, MX_OT_Ib8, MX_OT_Ra, MX_OT_Rd, MX_OT_Ga, MX_OT_Gq64, MX_OT_Ez,
			MX_OT_TOTAL,																			/**< The number of operand types. */
		};

		/** Sets of status flags. */
		enum MX_FLAG_SETS : uint32_t {
			MX_FS_ALL														= uint32_t( MX_DSF_CARRY | MX_DSF_PARITY | MX_DSF_HALF_CARRY | MX_DSF_ZERO | MX_DSF_NEGATIVE | MX_DSF_OVERFLOW |
				MX_DSF_DIRECTION | MX_DSF_INTERRUPT | MX_DSF_TRAP | MX_DSF_IOPL | MX_DSF_NESTED_TASK | MX_DSF_RESUME | MX_DSF_VIRTUAL_8086 |
				MX_DSF_ALIGNMENT_CHECK | MX_DSF_VIRTUAL_INTERRUPT | MX_DSF_ID ),									/**< Every flag of RFLAGS. */
		};

		/** Features of an opcode (MX_OPCODE::ui16Flags). */
		enum MX_OPCODE_FLAGS : uint16_t {
			MX_OF_MODRM														= 0x0001,				/**< Has a ModRM byte. */
			MX_OF_I64														= 0x0002,				/**< Invalid in 64-bit mode. */
			MX_OF_O64														= 0x0004,				/**< Valid only in 64-bit mode. */
			MX_OF_D64														= 0x0008,				/**< The operand size is 64 bits by default in 64-bit mode. */
			MX_OF_F64														= 0x0010,				/**< The operand size is always 64 bits in 64-bit mode. */
			MX_OF_LOCK														= 0x0020,				/**< Accepts LOCK when the destination is memory. */
			MX_OF_REP														= 0x0040,				/**< Accepts REP prefixes (string instructions). */
			MX_OF_GROUP														= 0x0080,				/**< The instruction is chosen by ModRM.reg from the group in MX_OPCODE::ui8Ext. */
			MX_OF_SPECIAL													= 0x0100,				/**< Decoded by special code (MX_SPECIALS in MX_OPCODE::ui8Ext). */
			MX_OF_UNDOC														= 0x0200,				/**< Undocumented. */
			MX_OF_SIZES														= 0x0400,				/**< The mnemonics that follow are the 32-bit and 64-bit forms (chosen by the operand size). */
			MX_OF_ASIZES													= 0x0800,				/**< The mnemonics that follow are the 32-bit and 64-bit forms (chosen by the address size). */
			MX_OF_SIMD														= 0x1000,				/**< A SIMD instruction. */
			MX_OF_PRIV														= 0x2000,				/**< Privileged. */
			MX_OF_IO														= 0x4000,				/**< Port I/O. */
			MX_OF_MEMONLY													= 0x8000,				/**< The ModRM operand must be memory. */
		};

		/** Groups of opcodes selected by ModRM.reg (MX_OPCODE::ui8Ext with MX_OF_GROUP). */
		enum MX_GROUPS : uint8_t {
			MX_G_1,																					/**< 80 to 83: ADD, OR, ADC, SBB, AND, SUB, XOR, CMP. */
			MX_G_1A,																				/**< 8F: POP. */
			MX_G_2,																					/**< C0, C1, D0 to D3: rotates and shifts. */
			MX_G_3B,																				/**< F6: TEST, NOT, NEG, MUL, IMUL, DIV, IDIV (bytes). */
			MX_G_3V,																				/**< F7: TEST, NOT, NEG, MUL, IMUL, DIV, IDIV. */
			MX_G_4,																					/**< FE: INC, DEC (bytes). */
			MX_G_5,																					/**< FF: INC, DEC, CALL, CALLF, JMP, JMPF, PUSH. */
			MX_G_6,																					/**< 0F 00: SLDT, STR, LLDT, LTR, VERR, VERW. */
			MX_G_8,																					/**< 0F BA: BT, BTS, BTR, BTC. */
			MX_G_P,																					/**< 0F 0D: PREFETCH, PREFETCHW. */
			MX_G_TOTAL,																				/**< The number of groups. */
		};

		/** Opcodes decoded by special code (MX_OPCODE::ui8Ext with MX_OF_SPECIAL). */
		enum MX_SPECIALS : uint8_t {
			MX_S_NONE,																				/**< None. */
			MX_S_X87,																				/**< D8 to DF: x87. */
			MX_S_GRP7,																				/**< 0F 01. */
			MX_S_GRP9,																				/**< 0F C7. */
			MX_S_GRP15,																				/**< 0F AE. */
			MX_S_GRP16,																				/**< 0F 18: prefetches and hint NOPs. */
			MX_S_NOP_HINT,																			/**< 0F 19 to 0F 1E: hint NOPs (and ENDBR32/ENDBR64). */
			MX_S_ESC38,																				/**< 0F 38. */
			MX_S_ESC3A,																				/**< 0F 3A. */
			MX_S_AMD3DNOW,																			/**< 0F 0F: 3DNow!. */
			MX_S_VEX_C4,																			/**< C4: 3-byte VEX, or LES. */
			MX_S_VEX_C5,																			/**< C5: 2-byte VEX, or LDS. */
			MX_S_EVEX,																				/**< 62: EVEX, or BOUND. */
			MX_S_XOP,																				/**< 8F: XOP, or POP. */
			MX_S_NOP90,																				/**< 90: NOP, PAUSE, or XCHG with R8. */
			MX_S_B8POPCNT,																			/**< 0F B8: POPCNT. */
			MX_S_BCTZCNT,																			/**< 0F BC: BSF or TZCNT. */
			MX_S_BDLZCNT,																			/**< 0F BD: BSR or LZCNT. */
			MX_S_C7GRP11,																			/**< C7: MOV or XBEGIN. */
			MX_S_C6GRP11,																			/**< C6: MOV or XABORT. */
			MX_S_MOVSXD,																			/**< 63: MOVSXD or ARPL. */
			MX_S_SIMD,																				/**< A SIMD instruction with a ModRM byte. */
			MX_S_SIMD_IB,																			/**< A SIMD instruction with a ModRM byte and an 8-bit immediate. */
			MX_S_FEMMS,																				/**< A SIMD instruction without a ModRM byte (EMMS, FEMMS). */
		};

		/** Sizes of x87 memory operands (MX_X87::ui8Info of memory forms). */
		enum MX_X87_SIZES : uint8_t {
			MX_XS_NONE,																				/**< Invalid. */
			MX_XS_R4,																				/**< 32-bit real. */
			MX_XS_R8,																				/**< 64-bit real. */
			MX_XS_R10,																				/**< 80-bit real. */
			MX_XS_I2,																				/**< 16-bit integer. */
			MX_XS_I4,																				/**< 32-bit integer. */
			MX_XS_I8,																				/**< 64-bit integer. */
			MX_XS_BCD,																				/**< 80-bit packed BCD. */
			MX_XS_W,																				/**< A 16-bit word (control or status word). */
			MX_XS_ENV,																				/**< The environment (14 or 28 bytes). */
			MX_XS_STATE,																			/**< The state (94 or 108 bytes). */
		};

		/** Operands of x87 register forms (MX_X87::ui8Info of register forms). */
		enum MX_X87_FORMS : uint8_t {
			MX_XF_NONE,																				/**< No operands. */
			MX_XF_ST0_STI,																			/**< ST(0), ST(i). */
			MX_XF_STI_ST0,																			/**< ST(i), ST(0). */
			MX_XF_STI,																				/**< ST(i). */
			MX_XF_AX,																				/**< AX. */
		};


		// == Types.
		/** An opcode. */
		struct MX_OPCODE {
			uint16_t														ui16Mnemonic;											/**< MX_MNEMONICS. */
			uint8_t															ui8Operands[4];											/**< MX_OPERAND_TYPES. */
			uint16_t														ui16Flags;												/**< MX_OPCODE_FLAGS. */
			uint8_t															ui8Ext;													/**< MX_GROUPS or MX_SPECIALS. */
		};

		/** An x87 instruction. */
		struct MX_X87 {
			uint16_t														ui16Mnemonic;											/**< MX_MNEMONICS. */
			uint8_t															ui8Info;												/**< MX_X87_SIZES (memory forms) or MX_X87_FORMS (register forms). */
		};

		/** What a mnemonic does. */
		struct MX_SEMANTICS {
			uint64_t														ui64Groups;												/**< MX_DIS_GROUPS. */
			uint32_t														ui32FlagsRead;											/**< MX_DIS_STATUS_FLAGS read. */
			uint32_t														ui32FlagsWritten;										/**< MX_DIS_STATUS_FLAGS written. */
			uint32_t														ui32FlagsSet;											/**< MX_DIS_STATUS_FLAGS set. */
			uint32_t														ui32FlagsCleared;										/**< MX_DIS_STATUS_FLAGS cleared. */
			uint32_t														ui32FlagsUndefined;										/**< MX_DIS_STATUS_FLAGS left undefined. */
			uint8_t															ui8Flow;												/**< MX_DIS_FLOW. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64.
		 **/
		virtual uint32_t													Architecture() const override { return m_ui32Architecture; }

		/**
		 * Decodes an instruction.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where and how to decode (MX_DIS_CONTEXT::ui32Mode may give the default operand and address sizes).
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if an instruction was decoded without errors.
		 **/
		virtual bool														Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Determines whether bytes are padding (NOP forms, INT3).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where and how to decode.
		 * \param _ui32Align The alignment the padding leads up to, or 0.
		 * \return Returns the length of the padding instruction, or 0.
		 **/
		virtual size_t														IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Describes a register.
		 *
		 * \param _ui32Id The MX_REGISTERS ID.
		 * \return Returns the register (with ui32Id MX_DV_NO_REGISTER if _ui32Id is not a register).
		 **/
		static MX_DIS_REGISTER												Register( uint32_t _ui32Id );

		/**
		 * Gets a general register by number and size.
		 *
		 * \param _ui32Index The number (0 to 15).
		 * \param _ui32Bits The size (8, 16, 32, or 64).
		 * \param _bRex True if a REX prefix is present (8-bit numbers 4 to 7 are then SPL, BPL, SIL, DIL rather than AH, CH, DH, BH).
		 * \return Returns the MX_REGISTERS ID.
		 **/
		static uint32_t														Gpr( uint32_t _ui32Index, uint32_t _ui32Bits, bool _bRex );

		/**
		 * Gets the condition tested by a condition code (the low 4 bits of Jcc, SETcc, and CMOVcc opcodes).
		 *
		 * \param _ui32Code The condition code.
		 * \return Returns the MX_DIS_CONDITION.
		 **/
		static uint8_t														Condition( uint32_t _ui32Code );

		/**
		 * Gets the semantics of a mnemonic.
		 *
		 * \param _ui32Mnemonic The MX_MNEMONICS value.
		 * \return Returns the semantics.
		 **/
		static const MX_SEMANTICS &											Semantics( uint32_t _ui32Mnemonic ) { return m_sSemantics[_ui32Mnemonic < MX_M_TOTAL ? _ui32Mnemonic : 0]; }


	protected :
		// == Types.
		struct MX_STATE;


		// == Members.
		/** The instruction set (MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64). */
		uint32_t															m_ui32Architecture;
		/** The one-byte opcode map. */
		static const MX_OPCODE												m_oOneByte[256];
		/** The two-byte (0F) opcode map. */
		static const MX_OPCODE												m_oTwoByte[256];
		/** The groups selected by ModRM.reg. */
		static const MX_OPCODE												m_oGroups[MX_G_TOTAL][8];
		/** The x87 memory forms. */
		static const MX_X87													m_xX87Memory[8][8];
		/** The x87 register forms. */
		static const MX_X87													m_xX87Register[8][64];
		/** What each mnemonic does. */
		static const MX_SEMANTICS											m_sSemantics[MX_M_TOTAL];

		// == Functions.
		/**
		 * Reads the prefixes.
		 *
		 * \param _sState The decoding state.
		 * \param _diInstruction The instruction (receives the prefixes).
		 **/
		static void															DecodePrefixes( MX_STATE &_sState, MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Reads the ModRM byte, if it has not been read.
		 *
		 * \param _sState The decoding state.
		 * \return Returns false if the bytes ran out.
		 **/
		static bool															ReadModRm( MX_STATE &_sState );

		/**
		 * Reads the SIB byte and displacement of a ModRM memory operand and builds the memory reference.
		 *
		 * \param _sState The decoding state (the ModRM byte must have been read and ModRM.mod must not be 3).
		 * \return Returns false if the bytes ran out.
		 **/
		static bool															ReadAddress( MX_STATE &_sState );

		/**
		 * Computes the operand and address sizes once the opcode is known.
		 *
		 * \param _sState The decoding state.
		 * \param _ui16Flags MX_OPCODE_FLAGS of the opcode.
		 **/
		static void															ComputeSizes( MX_STATE &_sState, uint16_t _ui16Flags );

		/**
		 * Finds the opcode (reading escapes, groups, and special encodings).
		 *
		 * \param _sState The decoding state.
		 * \param _dcContext Where and how to decode.
		 * \param _oOp Receives the opcode.
		 * \param _ui32Map Receives the opcode map.
		 * \param _bDone Set to true if the instruction was decoded completely (SIMD instructions and x87 instructions).
		 * \param _diInstruction The instruction.
		 * \return Returns true if a valid opcode was found.
		 **/
		bool																SelectOpcode( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Decodes an opcode marked MX_OF_SPECIAL.
		 *
		 * \param _sState The decoding state.
		 * \param _dcContext Where and how to decode.
		 * \param _oOp The opcode (receives the opcode to decode generically).
		 * \param _ui32Map The opcode map (updated for escapes).
		 * \param _bDone Set to true if the instruction was decoded completely.
		 * \param _diInstruction The instruction.
		 * \return Returns true if a valid instruction was found.
		 **/
		bool																Special( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Decodes an x87 instruction (D8 to DF).
		 *
		 * \param _sState The decoding state.
		 * \param _bDone Set to true when the instruction has been decoded.
		 * \param _diInstruction The instruction.
		 * \return Returns true if the instruction is valid.
		 **/
		bool																DecodeX87( MX_STATE &_sState, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Decodes the VEX (C4, C5), EVEX (62), and XOP (8F) encodings, or the instructions that share their opcodes (LES, LDS, BOUND, POP).
		 *
		 * \param _sState The decoding state.
		 * \param _dcContext Where and how to decode.
		 * \param _oOp The opcode (receives the opcode to decode generically).
		 * \param _ui32Map Receives the opcode map.
		 * \param _bDone Set to true if the instruction was decoded completely.
		 * \param _diInstruction The instruction.
		 * \return Returns true if a valid instruction was found.
		 **/
		bool																DecodeVex( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Builds the operands of a generically decoded opcode.
		 *
		 * \param _sState The decoding state.
		 * \param _dcContext Where and how to decode.
		 * \param _oOp The opcode.
		 * \param _diInstruction The instruction.
		 **/
		void																BuildOperands( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Finishes an instruction: its length, bytes, PC-relative addresses, destinations, flow, flags, warnings, and (at MX_DDL_FULL) the
		 *	registers read and written.
		 *
		 * \param _sState The decoding state.
		 * \param _dcContext Where and how to decode.
		 * \param _oOp The opcode.
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction The instruction.
		 **/
		void																Finish( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, const MX_OPCODE &_oOp, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Gets the access of an explicit operand.
		 *
		 * \param _ui32Mnemonic The mnemonic.
		 * \param _ui32Index The index of the operand.
		 * \param _ui32Count The number of explicit operands.
		 * \return Returns the MX_DIS_ACCESS.
		 **/
		static uint8_t														AccessOf( uint32_t _ui32Mnemonic, uint32_t _ui32Index, uint32_t _ui32Count );

		/**
		 * Gets the number of size forms of a mnemonic marked MX_OF_SIZES or MX_OF_ASIZES (the 16-bit form, then the 32-bit and 64-bit forms).
		 *
		 * \param _ui32Mnemonic The mnemonic of the 16-bit form.
		 * \return Returns 2 or 3.
		 **/
		static uint32_t														SizeForms( uint32_t _ui32Mnemonic );

		/**
		 * Determines whether the bytes ran out because of the 15-byte limit rather than because no more were given.
		 *
		 * \param _sState The decoding state.
		 * \return Returns true if 15 bytes were available.
		 **/
		static bool															SizeLimited( const MX_STATE &_sState );

		/**
		 * Adds the x87 stack registers an x87 instruction uses implicitly.
		 *
		 * \param _diInstruction The instruction.
		 **/
		static void															X87Registers( MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Adjusts a two-byte (0F) opcode for its mandatory prefixes and the encodings that share it.
		 *
		 * \param _sState The decoding state.
		 * \param _ui8Opcode The second byte of the opcode.
		 * \param _oOp The opcode (adjusted).
		 * \param _bDone Set to true if the instruction was decoded completely.
		 * \return Returns false if the encoding is not valid.
		 **/
		static bool															Adjust0F( MX_STATE &_sState, uint8_t _ui8Opcode, MX_OPCODE &_oOp, bool &_bDone );
	};

}	// namespace mx
