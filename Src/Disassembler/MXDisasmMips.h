#pragma once

#include "../MXMhsX.h"
#include "MXDisasmPs2Vu.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasmMips
	 * \brief Decodes the MIPS processors of the PlayStation and PlayStation 2.
	 *
	 * Description: MX_DA_R5900 is the Emotion Engine core (MIPS III and parts of MIPS IV, the 128-bit multimedia instructions, the
	 *	single-precision FPU, the debug and performance registers of COP0, and VU0 run as COP2 in macro mode).  MX_DA_MIPS_I is the
	 *	R3000A of the PlayStation and of the PlayStation 2's I/O processor (with the PlayStation's geometry engine as COP2).
	 */
	class CDisasmMips : public CDisassemblerBase {
	public :
		CDisasmMips( uint32_t _ui32Architecture = MX_DA_R5900 );
		virtual ~CDisasmMips();


		// == Enumerations.
		/** Mnemonics. */
		enum MX_MNEMONICS : uint16_t {
			MX_M_INVALID,																/**< Not an instruction. */
			MX_M_SLL, MX_M_SRL, MX_M_SRA, MX_M_SLLV, MX_M_SRLV, MX_M_SRAV, MX_M_JR, MX_M_JALR,
			MX_M_MOVZ, MX_M_MOVN, MX_M_SYSCALL, MX_M_BREAK, MX_M_SYNC, MX_M_SYNC_P, MX_M_MFHI, MX_M_MTHI,
			MX_M_MFLO, MX_M_MTLO, MX_M_DSLLV, MX_M_DSRLV, MX_M_DSRAV, MX_M_MULT, MX_M_MULTU, MX_M_DIV,
			MX_M_DIVU, MX_M_ADD, MX_M_ADDU, MX_M_SUB, MX_M_SUBU, MX_M_AND, MX_M_OR, MX_M_XOR,
			MX_M_NOR, MX_M_MFSA, MX_M_MTSA, MX_M_SLT, MX_M_SLTU, MX_M_DADD, MX_M_DADDU, MX_M_DSUB,
			MX_M_DSUBU, MX_M_TGE, MX_M_TGEU, MX_M_TLT, MX_M_TLTU, MX_M_TEQ, MX_M_TNE, MX_M_DSLL,
			MX_M_DSRL, MX_M_DSRA, MX_M_DSLL32, MX_M_DSRL32, MX_M_DSRA32,
			MX_M_BLTZ, MX_M_BGEZ, MX_M_BLTZL, MX_M_BGEZL, MX_M_TGEI, MX_M_TGEIU, MX_M_TLTI, MX_M_TLTIU,
			MX_M_TEQI, MX_M_TNEI, MX_M_BLTZAL, MX_M_BGEZAL, MX_M_BLTZALL, MX_M_BGEZALL, MX_M_MTSAB, MX_M_MTSAH,
			MX_M_J, MX_M_JAL, MX_M_BEQ, MX_M_BNE, MX_M_BLEZ, MX_M_BGTZ, MX_M_ADDI, MX_M_ADDIU,
			MX_M_SLTI, MX_M_SLTIU, MX_M_ANDI, MX_M_ORI, MX_M_XORI, MX_M_LUI, MX_M_BEQL, MX_M_BNEL,
			MX_M_BLEZL, MX_M_BGTZL, MX_M_DADDI, MX_M_DADDIU, MX_M_LDL, MX_M_LDR, MX_M_LQ, MX_M_SQ,
			MX_M_LB, MX_M_LH, MX_M_LWL, MX_M_LW, MX_M_LBU, MX_M_LHU, MX_M_LWR, MX_M_LWU,
			MX_M_SB, MX_M_SH, MX_M_SWL, MX_M_SW, MX_M_SDL, MX_M_SDR, MX_M_SWR, MX_M_CACHE,
			MX_M_LWC1, MX_M_PREF, MX_M_LQC2, MX_M_LD, MX_M_SWC1, MX_M_SQC2, MX_M_SD, MX_M_LWC2,
			MX_M_SWC2,
			MX_M_MADD, MX_M_MADDU, MX_M_PLZCW, MX_M_MFHI1, MX_M_MTHI1, MX_M_MFLO1, MX_M_MTLO1, MX_M_MULT1,
			MX_M_MULTU1, MX_M_DIV1, MX_M_DIVU1, MX_M_MADD1, MX_M_MADDU1, MX_M_PMFHL_LW, MX_M_PMFHL_UW, MX_M_PMFHL_SLW,
			MX_M_PMFHL_LH, MX_M_PMFHL_SH, MX_M_PMTHL_LW, MX_M_PSLLH, MX_M_PSRLH, MX_M_PSRAH, MX_M_PSLLW, MX_M_PSRLW,
			MX_M_PSRAW,
			MX_M_PADDW, MX_M_PSUBW, MX_M_PCGTW, MX_M_PMAXW, MX_M_PADDH, MX_M_PSUBH, MX_M_PCGTH, MX_M_PMAXH,
			MX_M_PADDB, MX_M_PSUBB, MX_M_PCGTB, MX_M_PADDSW, MX_M_PSUBSW, MX_M_PEXTLW, MX_M_PPACW, MX_M_PADDSH,
			MX_M_PSUBSH, MX_M_PEXTLH, MX_M_PPACH, MX_M_PADDSB, MX_M_PSUBSB, MX_M_PEXTLB, MX_M_PPACB, MX_M_PEXT5,
			MX_M_PPAC5,
			MX_M_PABSW, MX_M_PCEQW, MX_M_PMINW, MX_M_PADSBH, MX_M_PABSH, MX_M_PCEQH, MX_M_PMINH, MX_M_PCEQB,
			MX_M_PADDUW, MX_M_PSUBUW, MX_M_PEXTUW, MX_M_PADDUH, MX_M_PSUBUH, MX_M_PEXTUH, MX_M_PADDUB, MX_M_PSUBUB,
			MX_M_PEXTUB, MX_M_QFSRV,
			MX_M_PMADDW, MX_M_PSLLVW, MX_M_PSRLVW, MX_M_PMSUBW, MX_M_PMFHI, MX_M_PMFLO, MX_M_PINTH, MX_M_PMULTW,
			MX_M_PDIVW, MX_M_PCPYLD, MX_M_PMADDH, MX_M_PHMADH, MX_M_PAND, MX_M_PXOR, MX_M_PMSUBH, MX_M_PHMSBH,
			MX_M_PEXEH, MX_M_PREVH, MX_M_PMULTH, MX_M_PDIVBW, MX_M_PEXEW, MX_M_PROT3W,
			MX_M_PMADDUW, MX_M_PSRAVW, MX_M_PMTHI, MX_M_PMTLO, MX_M_PINTEH, MX_M_PMULTUW, MX_M_PDIVUW, MX_M_PCPYUD,
			MX_M_POR, MX_M_PNOR, MX_M_PEXCH, MX_M_PCPYH, MX_M_PEXCW,
			MX_M_MFC0, MX_M_MTC0, MX_M_BC0F, MX_M_BC0T, MX_M_BC0FL, MX_M_BC0TL, MX_M_TLBR, MX_M_TLBWI,
			MX_M_TLBWR, MX_M_TLBP, MX_M_ERET, MX_M_EI, MX_M_DI, MX_M_RFE, MX_M_MFBPC, MX_M_MFIAB,
			MX_M_MFIABM, MX_M_MFDAB, MX_M_MFDABM, MX_M_MFDVB, MX_M_MFDVBM, MX_M_MTBPC, MX_M_MTIAB, MX_M_MTIABM,
			MX_M_MTDAB, MX_M_MTDABM, MX_M_MTDVB, MX_M_MTDVBM, MX_M_MFPS, MX_M_MFPC, MX_M_MTPS, MX_M_MTPC,
			MX_M_MFC1, MX_M_CFC1, MX_M_MTC1, MX_M_CTC1, MX_M_BC1F, MX_M_BC1T, MX_M_BC1FL, MX_M_BC1TL,
			MX_M_ADD_S, MX_M_SUB_S, MX_M_MUL_S, MX_M_DIV_S, MX_M_SQRT_S, MX_M_ABS_S, MX_M_MOV_S, MX_M_NEG_S,
			MX_M_RSQRT_S, MX_M_ADDA_S, MX_M_SUBA_S, MX_M_MULA_S, MX_M_MADD_S, MX_M_MSUB_S, MX_M_MADDA_S, MX_M_MSUBA_S,
			MX_M_CVT_W_S, MX_M_MAX_S, MX_M_MIN_S, MX_M_CVT_S_W,
			MX_M_ADD_D, MX_M_SUB_D, MX_M_MUL_D, MX_M_DIV_D, MX_M_ABS_D, MX_M_MOV_D, MX_M_NEG_D, MX_M_CVT_S_D,
			MX_M_CVT_D_S, MX_M_CVT_D_W, MX_M_CVT_W_D,
			MX_M_C_F_S, MX_M_C_UN_S, MX_M_C_EQ_S, MX_M_C_UEQ_S, MX_M_C_OLT_S, MX_M_C_ULT_S, MX_M_C_OLE_S, MX_M_C_ULE_S,
			MX_M_C_SF_S, MX_M_C_NGLE_S, MX_M_C_SEQ_S, MX_M_C_NGL_S, MX_M_C_LT_S, MX_M_C_NGE_S, MX_M_C_LE_S, MX_M_C_NGT_S,
			MX_M_C_F_D, MX_M_C_UN_D, MX_M_C_EQ_D, MX_M_C_UEQ_D, MX_M_C_OLT_D, MX_M_C_ULT_D, MX_M_C_OLE_D, MX_M_C_ULE_D,
			MX_M_C_SF_D, MX_M_C_NGLE_D, MX_M_C_SEQ_D, MX_M_C_NGL_D, MX_M_C_LT_D, MX_M_C_NGE_D, MX_M_C_LE_D, MX_M_C_NGT_D,
			MX_M_QMFC2, MX_M_CFC2, MX_M_QMTC2, MX_M_CTC2, MX_M_BC2F, MX_M_BC2T, MX_M_BC2FL, MX_M_BC2TL,
			MX_M_MFC2, MX_M_MTC2,
			MX_M_RTPS, MX_M_NCLIP, MX_M_OP, MX_M_DPCS, MX_M_INTPL, MX_M_MVMVA, MX_M_NCDS, MX_M_CDP,
			MX_M_NCDT, MX_M_NCCS, MX_M_CC, MX_M_NCS, MX_M_NCT, MX_M_SQR, MX_M_DCPL, MX_M_DPCT,
			MX_M_AVSZ3, MX_M_AVSZ4, MX_M_RTPT, MX_M_GPF, MX_M_GPL, MX_M_NCCT,
			MX_M_NOP, MX_M_MOVE, MX_M_LI, MX_M_B, MX_M_BAL, MX_M_BEQZ, MX_M_BNEZ, MX_M_BEQZL,
			MX_M_BNEZL, MX_M_NEGU, MX_M_NEG, MX_M_NOT, MX_M_DNEGU, MX_M_DNEG, MX_M_LA,
			MX_M_VU,																				/**< The first VU0 macro operation (MX_M_VU + CDisasmPs2Vu::MX_MNEMONICS). */
			MX_M_TOTAL													= MX_M_VU + CDisasmPs2Vu::MX_M_TOTAL,	/**< The number of mnemonics. */
		};

		/** Operand layouts. */
		enum MX_FORMS : uint8_t {
			MX_F_NONE,																				/**< No operands. */
			MX_F_RD_RS_RT,																			/**< rd, rs, rt. */
			MX_F_RD_RT_RS,																			/**< rd, rt, rs (variable shifts). */
			MX_F_RD_RT_SA,																			/**< rd, rt, sa (shifts). */
			MX_F_RS_RT,																				/**< rs, rt (divisions). */
			MX_F_MULT,																				/**< [rd,] rs, rt (multiplications; rd only on the R5900). */
			MX_F_RS,																				/**< rs. */
			MX_F_RD,																				/**< rd. */
			MX_F_RD_RS,																				/**< rd, rs. */
			MX_F_RD_RT,																				/**< rd, rt. */
			MX_F_JALR,																				/**< [rd,] rs. */
			MX_F_RT_RS_SIMM,																		/**< rt, rs, signed immediate. */
			MX_F_RT_RS_UIMM,																		/**< rt, rs, unsigned immediate. */
			MX_F_RT_UIMM,																			/**< rt, immediate (LUI). */
			MX_F_RS_RT_OFF,																			/**< rs, rt, destination. */
			MX_F_RS_OFF,																			/**< rs, destination. */
			MX_F_RS_SIMM,																			/**< rs, signed immediate (trap immediates). */
			MX_F_RS_UIMM,																			/**< rs, unsigned immediate (MTSAB, MTSAH). */
			MX_F_TARGET,																			/**< A 26-bit destination (J, JAL). */
			MX_F_LOAD,																				/**< rt, offset(base). */
			MX_F_STORE,																				/**< rt, offset(base) (stored). */
			MX_F_FLOAD,																				/**< ft, offset(base) (LWC1). */
			MX_F_FSTORE,																			/**< ft, offset(base) (SWC1). */
			MX_F_VLOAD,																				/**< vft, offset(base) (LQC2). */
			MX_F_VSTORE,																			/**< vft, offset(base) (SQC2). */
			MX_F_GLOAD,																				/**< GTE register, offset(base) (LWC2). */
			MX_F_GSTORE,																			/**< GTE register, offset(base) (SWC2). */
			MX_F_CACHE,																				/**< op, offset(base). */
			MX_F_PREF,																				/**< hint, offset(base). */
			MX_F_CODE,																				/**< An optional code (SYSCALL, BREAK). */
			MX_F_TRAP,																				/**< rs, rt[, code]. */
			MX_F_RT_CP0,																			/**< rt, COP0 register. */
			MX_F_RT_DEBUG,																			/**< rt (MFBPC and friends). */
			MX_F_RT_PERF,																			/**< rt, counter (MFPS, MFPC). */
			MX_F_COP_OFF,																			/**< Destination (BCzF, BCzT). */
			MX_F_RT_FPR,																			/**< rt, fs (MFC1, MTC1). */
			MX_F_RT_FCR,																			/**< rt, fcr (CFC1, CTC1). */
			MX_F_FD_FS_FT,																			/**< fd, fs, ft. */
			MX_F_FD_FS,																				/**< fd, fs. */
			MX_F_FD_FT,																				/**< fd, ft (SQRT.S). */
			MX_F_FS_FT,																				/**< fs, ft (accumulator operations, comparisons). */
			MX_F_RT_VF,																				/**< rt, vf (QMFC2, QMTC2). */
			MX_F_RT_VCR,																			/**< rt, vi or VU control register (CFC2, CTC2). */
			MX_F_RT_GTED,																			/**< rt, GTE data register (MFC2, MTC2). */
			MX_F_RT_GTEC,																			/**< rt, GTE control register (CFC2, CTC2). */
			MX_F_GTE,																				/**< A GTE command. */
			MX_F_VU,																				/**< A VU0 macro operation (bits 8-15 of the form are its CDisasmPs2Vu::MX_FORMS). */
			MX_F_TOTAL,																				/**< The number of forms. */
		};

		/** Register IDs (VU registers use CDisasmPs2Vu's IDs). */
		enum MX_REGISTERS : uint32_t {
			MX_R_ZERO													= 0,					/**< $0 (always 0); the general registers are 0-31. */
			MX_R_AT														= 1,					/**< $1, the assembler temporary. */
			MX_R_V0														= 2,					/**< $2, the first result register. */
			MX_R_V1														= 3,					/**< $3, the second result register. */
			MX_R_A0														= 4,					/**< $4, the first argument register. */
			MX_R_T9														= 25,					/**< $25 (called functions' addresses in PIC code). */
			MX_R_K0														= 26,					/**< $26, reserved for the kernel. */
			MX_R_GP														= 28,					/**< $28, the global pointer. */
			MX_R_SP														= 29,					/**< $29, the stack pointer. */
			MX_R_FP														= 30,					/**< $30, the frame pointer. */
			MX_R_RA														= 31,					/**< $31, the return address. */
			MX_R_HI														= 32,					/**< HI. */
			MX_R_LO														= 33,					/**< LO. */
			MX_R_PC														= 34,					/**< The program counter. */
			MX_R_HI1													= 35,					/**< HI1 (R5900 pipeline 1). */
			MX_R_LO1													= 36,					/**< LO1 (R5900 pipeline 1). */
			MX_R_SA														= 37,					/**< The shift-amount register (R5900). */
			MX_R_FPR0													= 0x40,					/**< $f0; the floating-point registers are 0x40-0x5F. */
			MX_R_FCR0													= 0x60,					/**< FPU control register 0; the control registers are 0x60-0x7F. */
			MX_R_FCR31													= 0x7F,					/**< FPU control/status register 31 (holds the condition flag). */
			MX_R_FACC													= 0x80,					/**< The R5900 FPU accumulator. */
			MX_R_COP0													= 0xA0,					/**< COP0 register 0; the COP0 registers are 0xA0-0xBF. */
			MX_R_BPC													= 0xC0,					/**< The breakpoint control register (R5900). */
			MX_R_IAB													= 0xC1,					/**< The instruction address breakpoint. */
			MX_R_IABM													= 0xC2,					/**< The instruction address breakpoint mask. */
			MX_R_DAB													= 0xC3,					/**< The data address breakpoint. */
			MX_R_DABM													= 0xC4,					/**< The data address breakpoint mask. */
			MX_R_DVB													= 0xC5,					/**< The data value breakpoint. */
			MX_R_DVBM													= 0xC6,					/**< The data value breakpoint mask. */
			MX_R_PCCR													= 0xC8,					/**< The performance counter control register. */
			MX_R_PCR0													= 0xC9,					/**< Performance counter 0. */
			MX_R_PCR1													= 0xCA,					/**< Performance counter 1. */
			MX_R_GTE_DATA												= 0x180,				/**< GTE data register 0; the data registers are 0x180-0x19F. */
			MX_R_GTE_CONTROL											= 0x1A0,				/**< GTE control register 0; the control registers are 0x1A0-0x1BF. */
		};

		/** Instruction sets an operation exists in. */
		enum MX_ISA_BITS : uint8_t {
			MX_I_1														= (1U << 0),			/**< MIPS I (R3000A). */
			MX_I_EE														= (1U << 1),			/**< R5900. */
			MX_I_ALL													= MX_I_1 | MX_I_EE,		/**< Both. */
		};


		// == Types.
		/** An operation. */
		struct MX_OP {
			uint16_t													ui16Mnemonic = MX_M_INVALID;	/**< MX_MNEMONICS. */
			uint8_t														ui8Form = MX_F_NONE;			/**< MX_FORMS. */
			uint8_t														ui8Isa = MX_I_ALL;				/**< MX_ISA_BITS. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_R5900 or MX_DA_MIPS_I.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Decodes one instruction.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context (the address).
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		virtual bool												Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Determines whether bytes are padding (NOPs).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context.
		 * \param _ui32Align The alignment being filled.
		 * \return Returns the number of bytes of padding, or 0.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Finds the operation of a word.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation (MX_M_INVALID if the word is not an instruction of this instruction set).
		 **/
		MX_OP														Find( uint32_t _ui32Word ) const;

		/**
		 * Gets a register.
		 *
		 * \param _ui32Id The MX_REGISTERS (or CDisasmPs2Vu::MX_REGISTERS) ID.
		 * \param _ui32Architecture The instruction set (general registers are 128 bits on the R5900).
		 * \return Returns the register.
		 **/
		static MX_DIS_REGISTER										Register( uint32_t _ui32Id, uint32_t _ui32Architecture = MX_DA_R5900 );

		/**
		 * Determines whether the instruction set is the R5900.
		 *
		 * \return Returns true for the R5900.
		 **/
		inline bool													IsR5900() const { return m_ui32Architecture == MX_DA_R5900; }


	protected :
		// == Members.
		/** The instruction set (MX_DA_R5900 or MX_DA_MIPS_I). */
		uint32_t													m_ui32Architecture;
		/** Operations by opcode (bits 31-26). */
		static const MX_OP											m_oPrimary[64];
		/** SPECIAL operations by function. */
		static const MX_OP											m_oSpecial[64];
		/** REGIMM operations by rt. */
		static const MX_OP											m_oRegimm[32];
		/** MMI operations by function. */
		static const MX_OP											m_oMmi[64];
		/** MMI0 operations by sa. */
		static const MX_OP											m_oMmi0[32];
		/** MMI1 operations by sa. */
		static const MX_OP											m_oMmi1[32];
		/** MMI2 operations by sa. */
		static const MX_OP											m_oMmi2[32];
		/** MMI3 operations by sa. */
		static const MX_OP											m_oMmi3[32];
		/** R5900 single-precision operations by function. */
		static const MX_OP											m_oFpu5900[64];
		/** MIPS I single-precision operations by function (double precision is found from these). */
		static const MX_OP											m_oFpu1[64];
		/** GTE commands by function. */
		static const MX_OP											m_oGte[64];


		// == Functions.
		/**
		 * Finds a COP0 operation.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation.
		 **/
		MX_OP														FindCop0( uint32_t _ui32Word ) const;

		/**
		 * Finds a COP1 operation.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation.
		 **/
		MX_OP														FindCop1( uint32_t _ui32Word ) const;

		/**
		 * Finds a COP2 operation.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation.
		 **/
		MX_OP														FindCop2( uint32_t _ui32Word ) const;

		/**
		 * Adds the operands of an operation.
		 *
		 * \param _ui32Word The word.
		 * \param _oOp The operation.
		 * \param _diInstruction The instruction.
		 **/
		void														AddOperands( uint32_t _ui32Word, const MX_OP &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Adds the groups, flow, and implicit registers of an operation.
		 *
		 * \param _ui32Word The word.
		 * \param _oOp The operation.
		 * \param _diInstruction The instruction.
		 **/
		void														AddSemantics( uint32_t _ui32Word, const MX_OP &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Gets the bits of a word that must be 0 for an operation.
		 *
		 * \param _ui32Word The word.
		 * \param _oOp The operation.
		 * \return Returns the mask of bits that must be 0.
		 **/
		uint32_t													ReservedMask( uint32_t _ui32Word, const MX_OP &_oOp ) const;

		/**
		 * Determines whether the destination mask of a COP2 macro instruction is allowed.
		 *
		 * \param _ui32Word The word.
		 * \param _oOp The operation.
		 * \return Returns false if the destination mask is reserved.
		 **/
		static bool													MacroDestValid( uint32_t _ui32Word, const MX_OP &_oOp );

		/**
		 * Gets the size, in bits, of the general-register data an operation works on.
		 *
		 * \param _ui16Mnemonic The MX_MNEMONICS value.
		 * \return Returns 32, 64, or 128.
		 **/
		uint32_t													DataBits( uint16_t _ui16Mnemonic ) const;
	};

}	// namespace mx
