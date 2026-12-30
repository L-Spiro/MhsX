#pragma once

#include "../MXMhsX.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasmArm
	 * \brief Decodes the ARM processors of the Nintendo 3DS (and of the DS and Game Boy Advance): the ARM and Thumb instruction sets
	 *	of ARMv4T, ARMv5TE, and ARMv6K, with VFPv2.
	 *
	 * Description: The model picks the processor: MX_AM_ARMV6K is the ARM11 MPCore of the 3DS application processor (ARMv6K with VFPv2),
	 *	MX_AM_ARMV5TE is the ARM946E-S of the 3DS and DS security processor, and MX_AM_ARMV4T is the ARM7TDMI of the DS and the Game Boy
	 *	Advance.  The decoder is MX_DA_ARM_A32; MX_DM_THUMB in MX_DIS_CONTEXT::ui32Mode selects Thumb state.  Instructions the model lacks
	 *	are still decoded, with MX_DER_MODEL.
	 */
	class CDisasmArm : public CDisassemblerBase {
	public :
		CDisasmArm( uint32_t _ui32Model = MX_AM_ARMV6K );
		virtual ~CDisasmArm();


		// == Enumerations.
		/** Models. */
		enum MX_MODELS : uint32_t {
			MX_AM_ARMV6K,																			/**< ARMv6K with VFPv2 (ARM11 MPCore: 3DS). */
			MX_AM_ARMV5TE,																			/**< ARMv5TE (ARM946E-S: 3DS and DS ARM9). */
			MX_AM_ARMV4T,																			/**< ARMv4T (ARM7TDMI: DS ARM7, Game Boy Advance). */
		};

		/** Architecture levels an instruction needs. */
		enum MX_ISA_BITS : uint8_t {
			MX_I_4														= 0,					/**< ARMv4. */
			MX_I_4T														= 1,					/**< ARMv4T (BX and Thumb). */
			MX_I_5T														= 2,					/**< ARMv5T (BLX, CLZ, BKPT, LDC2 and the like). */
			MX_I_5TE													= 3,					/**< ARMv5TE (DSP multiplies, saturating arithmetic, LDRD, PLD, MCRR). */
			MX_I_6														= 4,					/**< ARMv6 (media instructions, exclusives, CPS, SETEND, RFE, SRS). */
			MX_I_6K														= 5,					/**< ARMv6K (byte, halfword, and doubleword exclusives, CLREX, hints). */
			MX_I_VFP2													= 6,					/**< VFPv2. */
			MX_I_VFP3													= 7,					/**< VFPv3 (D16 through D31, which no processor of the 3DS has). */
		};

		/** Mnemonics. */
		enum MX_MNEMONICS : uint16_t {
			MX_M_INVALID, MX_M_AND, MX_M_EOR, MX_M_SUB, MX_M_RSB, MX_M_ADD, MX_M_ADC, MX_M_SBC, MX_M_RSC, MX_M_TST, MX_M_TEQ, MX_M_CMP, MX_M_CMN, MX_M_ORR,
			MX_M_MOV, MX_M_BIC, MX_M_MVN, MX_M_LSL, MX_M_LSR, MX_M_ASR, MX_M_ROR, MX_M_RRX, MX_M_NOP, MX_M_MUL, MX_M_MLA, MX_M_UMAAL, MX_M_UMULL, MX_M_UMLAL,
			MX_M_SMULL, MX_M_SMLAL, MX_M_SMLABB, MX_M_SMLATB, MX_M_SMLABT, MX_M_SMLATT, MX_M_SMLAWB, MX_M_SMLAWT, MX_M_SMULWB, MX_M_SMULWT, MX_M_SMLALBB,
			MX_M_SMLALTB, MX_M_SMLALBT, MX_M_SMLALTT, MX_M_SMULBB, MX_M_SMULTB, MX_M_SMULBT, MX_M_SMULTT, MX_M_MRS, MX_M_MSR, MX_M_BX, MX_M_BXJ, MX_M_BLX,
			MX_M_CLZ, MX_M_QADD, MX_M_QSUB, MX_M_QDADD, MX_M_QDSUB, MX_M_BKPT, MX_M_SWP, MX_M_SWPB, MX_M_LDREX, MX_M_STREX, MX_M_LDREXB, MX_M_STREXB,
			MX_M_LDREXH, MX_M_STREXH, MX_M_LDREXD, MX_M_STREXD, MX_M_LDR, MX_M_STR, MX_M_LDRB, MX_M_STRB, MX_M_LDRT, MX_M_STRT, MX_M_LDRBT, MX_M_STRBT,
			MX_M_LDRH, MX_M_STRH, MX_M_LDRSB, MX_M_LDRSH, MX_M_LDRD, MX_M_STRD, MX_M_LDM, MX_M_LDMIB, MX_M_LDMDA, MX_M_LDMDB, MX_M_STM, MX_M_STMIB,
			MX_M_STMDA, MX_M_STMDB, MX_M_PUSH, MX_M_POP, MX_M_B, MX_M_BL, MX_M_SVC, MX_M_CDP, MX_M_CDP2, MX_M_LDC, MX_M_LDC2, MX_M_STC, MX_M_STC2, MX_M_LDCL,
			MX_M_LDC2L, MX_M_STCL, MX_M_STC2L, MX_M_MCR, MX_M_MCR2, MX_M_MRC, MX_M_MRC2, MX_M_MCRR, MX_M_MCRR2, MX_M_MRRC, MX_M_MRRC2, MX_M_PLD, MX_M_CPSIE,
			MX_M_CPSID, MX_M_CPS, MX_M_SETEND, MX_M_RFEIA, MX_M_RFEIB, MX_M_RFEDA, MX_M_RFEDB, MX_M_SRSIA, MX_M_SRSIB, MX_M_SRSDA, MX_M_SRSDB, MX_M_CLREX,
			MX_M_YIELD, MX_M_WFE, MX_M_WFI, MX_M_SEV, MX_M_PKHBT, MX_M_PKHTB, MX_M_SSAT, MX_M_USAT, MX_M_SSAT16, MX_M_USAT16, MX_M_REV, MX_M_REV16,
			MX_M_REVSH, MX_M_SEL, MX_M_SXTAB16, MX_M_SXTB16, MX_M_SXTAB, MX_M_SXTB, MX_M_SXTAH, MX_M_SXTH, MX_M_UXTAB16, MX_M_UXTB16, MX_M_UXTAB, MX_M_UXTB,
			MX_M_UXTAH, MX_M_UXTH, MX_M_SADD16, MX_M_SASX, MX_M_SSAX, MX_M_SSUB16, MX_M_SADD8, MX_M_SSUB8, MX_M_QADD16, MX_M_QASX, MX_M_QSAX, MX_M_QSUB16,
			MX_M_QADD8, MX_M_QSUB8, MX_M_SHADD16, MX_M_SHASX, MX_M_SHSAX, MX_M_SHSUB16, MX_M_SHADD8, MX_M_SHSUB8, MX_M_UADD16, MX_M_UASX, MX_M_USAX,
			MX_M_USUB16, MX_M_UADD8, MX_M_USUB8, MX_M_UQADD16, MX_M_UQASX, MX_M_UQSAX, MX_M_UQSUB16, MX_M_UQADD8, MX_M_UQSUB8, MX_M_UHADD16, MX_M_UHASX,
			MX_M_UHSAX, MX_M_UHSUB16, MX_M_UHADD8, MX_M_UHSUB8, MX_M_SMLAD, MX_M_SMLADX, MX_M_SMUAD, MX_M_SMUADX, MX_M_SMLSD, MX_M_SMLSDX, MX_M_SMUSD,
			MX_M_SMUSDX, MX_M_SMLALD, MX_M_SMLALDX, MX_M_SMLSLD, MX_M_SMLSLDX, MX_M_SMMLA, MX_M_SMMLAR, MX_M_SMMUL, MX_M_SMMULR, MX_M_SMMLS, MX_M_SMMLSR,
			MX_M_USAD8, MX_M_USADA8, MX_M_UDF, MX_M_VMLA, MX_M_VMLS, MX_M_VNMLS, MX_M_VNMLA, MX_M_VMUL, MX_M_VNMUL, MX_M_VADD, MX_M_VSUB, MX_M_VDIV,
			MX_M_VMOV, MX_M_VABS, MX_M_VNEG, MX_M_VSQRT, MX_M_VCMP, MX_M_VCMPE, MX_M_VCVT, MX_M_VCVTR, MX_M_VMRS, MX_M_VMSR, MX_M_VLDR, MX_M_VSTR,
			MX_M_VLDMIA, MX_M_VLDMDB, MX_M_VSTMIA, MX_M_VSTMDB, MX_M_VPUSH, MX_M_VPOP, MX_M_FLDMIAX, MX_M_FLDMDBX, MX_M_FSTMIAX, MX_M_FSTMDBX, MX_M_NEG,
			MX_M_ADR,
			MX_M_TOTAL																				/**< The number of mnemonics. */
		};

		/** Encoding forms (MX_DIS_INSTRUCTION::ui32Form; Thumb forms start at MX_F_T_SHIFT). */
		enum MX_FORMS : uint8_t {
			MX_F_NONE,																				/**< No operands. */
			MX_F_DP,																				/**< Rd, Rn, operand 2. */
			MX_F_DP_MOV,																			/**< Rd, operand 2. */
			MX_F_DP_CMP,																			/**< Rn, operand 2. */
			MX_F_SHIFT,																				/**< Rd, Rm, shift (MOV with a shift, written as LSL and the like). */
			MX_F_MUL,																				/**< Rd, Rm, Rs. */
			MX_F_MLA,																				/**< Rd, Rm, Rs, Rn. */
			MX_F_MULL,																				/**< RdLo, RdHi, Rm, Rs. */
			MX_F_QADD,																				/**< Rd, Rm, Rn. */
			MX_F_CLZ,																				/**< Rd, Rm. */
			MX_F_SWP,																				/**< Rd, Rm, [Rn]. */
			MX_F_LDREX,																				/**< Rd, [Rn]. */
			MX_F_STREX,																				/**< Rd, Rm, [Rn]. */
			MX_F_LDREXD,																			/**< Rd, Rd+1, [Rn]. */
			MX_F_STREXD,																			/**< Rd, Rm, Rm+1, [Rn]. */
			MX_F_MRS,																				/**< Rd, PSR. */
			MX_F_MSR,																				/**< PSR fields, Rm or immediate. */
			MX_F_BX,																				/**< Rm. */
			MX_F_BKPT,																				/**< 16-bit immediate. */
			MX_F_SVC,																				/**< 24-bit immediate. */
			MX_F_BRANCH,																			/**< Branch target. */
			MX_F_LS,																				/**< Rd, addressing mode 2 (word and unsigned byte). */
			MX_F_LS3,																				/**< Rd, addressing mode 3 (halfword and signed byte). */
			MX_F_LSD,																				/**< Rd, Rd+1, addressing mode 3 (doubleword). */
			MX_F_PLD,																				/**< Addressing mode 2. */
			MX_F_LSM,																				/**< Rn{!}, register list{^}. */
			MX_F_STACK,																				/**< Register list (PUSH, POP). */
			MX_F_CDP,																				/**< Coprocessor, opcode, CRd, CRn, CRm, opcode 2. */
			MX_F_MCR,																				/**< Coprocessor, opcode, Rd, CRn, CRm, opcode 2. */
			MX_F_MCRR,																				/**< Coprocessor, opcode, Rd, Rn, CRm. */
			MX_F_LDC,																				/**< Coprocessor, CRd, addressing mode 5. */
			MX_F_CPS,																				/**< Interrupt flags, mode. */
			MX_F_SETEND,																			/**< Endianness. */
			MX_F_RFE,																				/**< Rn{!}. */
			MX_F_SRS,																				/**< SP{!}, mode. */
			MX_F_MEDIA3,																			/**< Rd, Rn, Rm. */
			MX_F_MEDIA_MUL,																			/**< Rd, Rn, Rm (multiplies with Rd in bits 19-16). */
			MX_F_MEDIA_MLA,																			/**< Rd, Rn, Rm, Ra. */
			MX_F_MEDIA_MLAL,																		/**< RdLo, RdHi, Rn, Rm. */
			MX_F_EXT,																				/**< Rd, Rm{, ROR}. */
			MX_F_EXTA,																				/**< Rd, Rn, Rm{, ROR}. */
			MX_F_PKH,																				/**< Rd, Rn, Rm{, shift}. */
			MX_F_SAT,																				/**< Rd, saturation, Rm{, shift}. */
			MX_F_SAT16,																				/**< Rd, saturation, Rm. */
			MX_F_REV,																				/**< Rd, Rm. */
			MX_F_UDF,																				/**< 16-bit immediate. */
			MX_F_V3,																				/**< VFP Vd, Vn, Vm. */
			MX_F_V2,																				/**< VFP Vd, Vm. */
			MX_F_VCMPZ,																				/**< VFP Vd, #0. */
			MX_F_VCVT,																				/**< VFP conversion Vd, Vm. */
			MX_F_VMOV_SR,																			/**< VMOV between a single-precision and a core register. */
			MX_F_VMOV_DR,																			/**< VMOV between half of a double-precision and a core register. */
			MX_F_VMRS,																				/**< VMRS Rt, system register. */
			MX_F_VMSR,																				/**< VMSR system register, Rt. */
			MX_F_VMOV_RRD,																			/**< VMOV between a double-precision and two core registers. */
			MX_F_VMOV_RRS,																			/**< VMOV between two single-precision and two core registers. */
			MX_F_VLDR,																				/**< VFP Vd, [Rn, offset]. */
			MX_F_VLDM,																				/**< VFP Rn{!}, register list. */
			MX_F_VSTACK,																			/**< VFP register list (VPUSH, VPOP). */
			MX_F_T_SHIFT,																			/**< Thumb Rd, Rm, immediate shift. */
			MX_F_T_ADD3,																			/**< Thumb Rd, Rn, Rm. */
			MX_F_T_ADDI3,																			/**< Thumb Rd, Rn, 3-bit immediate. */
			MX_F_T_IMM8,																			/**< Thumb Rd, 8-bit immediate. */
			MX_F_T_ALU,																				/**< Thumb Rd, Rm (data processing). */
			MX_F_T_HI,																				/**< Thumb Rd, Rm with high registers. */
			MX_F_T_BX,																				/**< Thumb Rm. */
			MX_F_T_LDR_PC,																			/**< Thumb Rd, [PC, immediate]. */
			MX_F_T_LS_REG,																			/**< Thumb Rd, [Rn, Rm]. */
			MX_F_T_LS_IMM,																			/**< Thumb Rd, [Rn, immediate]. */
			MX_F_T_LS_SP,																			/**< Thumb Rd, [SP, immediate]. */
			MX_F_T_ADR,																				/**< Thumb Rd, PC or SP, immediate. */
			MX_F_T_SP,																				/**< Thumb SP, immediate. */
			MX_F_T_STACK,																			/**< Thumb register list (PUSH, POP). */
			MX_F_T_LSM,																				/**< Thumb Rn!, register list. */
			MX_F_T_BCOND,																			/**< Thumb conditional branch. */
			MX_F_T_SVC,																				/**< Thumb 8-bit immediate (SVC, BKPT). */
			MX_F_T_B,																				/**< Thumb branch. */
			MX_F_T_BL,																				/**< Thumb BL or BLX (a 32-bit pair). */
			MX_F_T_CPS,																				/**< Thumb interrupt flags. */
			MX_F_T_SETEND,																			/**< Thumb endianness. */
			MX_F_T_EXT,																				/**< Thumb Rd, Rm (extends and reverses). */
			MX_F_T_NONE,																			/**< Thumb, no operands. */
			MX_F_TOTAL																				/**< The number of forms. */
		};

		/** Registers. */
		enum MX_REGISTERS : uint32_t {
			MX_R_R0														= 0,					/**< R0 (R13 is SP, R14 is LR, R15 is PC). */
			MX_R_SP														= 13,					/**< The stack pointer. */
			MX_R_LR														= 14,					/**< The link register. */
			MX_R_PC														= 15,					/**< The program counter. */
			MX_R_CPSR													= 16,					/**< The current program status register. */
			MX_R_SPSR													= 17,					/**< The saved program status register. */
			MX_R_APSR_NZCV												= 18,					/**< The N, Z, C, and V flags (VMRS APSR_nzcv, FPSCR). */
			MX_R_S0														= 0x20,					/**< S0 through S31. */
			MX_R_D0														= 0x40,					/**< D0 through D15 (D16 through D31 are VFPv3). */
			MX_R_FPSID													= 0x60,					/**< VFP system registers (0x60 plus the register number: FPSID, FPSCR, MVFR1, MVFR0, FPEXC, FPINST, FPINST2). */
			MX_R_FPSCR													= 0x61,					/**< The VFP status and control register. */
			MX_R_FPEXC													= 0x68,					/**< The VFP exception register. */
			MX_R_CR0													= 0x80,					/**< Coprocessor registers C0 through C15. */
		};

		/** Kinds of option operands (MX_DIS_OPERAND::ui64Selector of MX_DOK_OPTION operands). */
		enum MX_OPTION_KINDS : uint8_t {
			MX_OK_COPROCESSOR,																		/**< A coprocessor number (p15). */
			MX_OK_OPCODE,																			/**< A coprocessor opcode. */
			MX_OK_PSR_FIELDS,																		/**< MSR field mask (c, x, s, f). */
			MX_OK_IFLAGS,																			/**< CPS interrupt flags (a, i, f). */
			MX_OK_MODE,																				/**< A processor mode number. */
			MX_OK_ENDIAN,																			/**< SETEND (0: LE, 1: BE). */
			MX_OK_ROTATE,																			/**< The rotation of an extend (ROR #8, #16, #24). */
			MX_OK_SATURATE,																			/**< The bit position of SSAT and USAT. */
			MX_OK_LDC_OPTION,																		/**< The option of an unindexed LDC or STC ({option}). */
		};

		/** VFP data types (bits 8-15 of ui32Form for MX_F_VCVT and other VFP forms). */
		enum MX_VFP_TYPES : uint8_t {
			MX_VT_F32,																				/**< .f32. */
			MX_VT_F64,																				/**< .f64. */
			MX_VT_S32,																				/**< .s32. */
			MX_VT_U32,																				/**< .u32. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_ARM_A32.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_ARM_A32; }

		/**
		 * Decodes one instruction (ARM, or Thumb if MX_DM_THUMB is in _dcContext.ui32Mode).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context (the address and the state).
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		virtual bool												Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Gets the properties of the instruction set (instructions are 2-byte aligned because of Thumb).
		 *
		 * \return Returns the properties.
		 **/
		virtual const MX_DIS_ISA_INFO &								IsaInfo() const override;

		/**
		 * Determines whether bytes are padding (NOPs, MOV R0, R0, MOV R8, R8, or zeros).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context.
		 * \param _ui32Align The alignment being filled.
		 * \return Returns the number of bytes of padding, or 0.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Gets the model.
		 *
		 * \return Returns an MX_MODELS value.
		 **/
		inline uint32_t												Model() const { return m_ui32Model; }

		/**
		 * Gets a register.
		 *
		 * \param _ui32Id The MX_REGISTERS ID.
		 * \return Returns the register.
		 **/
		static MX_DIS_REGISTER										Register( uint32_t _ui32Id );

		/**
		 * Converts an ARM condition code to an MX_DIS_CONDITION.
		 *
		 * \param _ui32Cond The condition (0 through 15).
		 * \return Returns the MX_DIS_CONDITION.
		 **/
		static uint8_t												Condition( uint32_t _ui32Cond );

		/**
		 * Expands an ARM modified immediate (an 8-bit value rotated right by twice a 4-bit amount).
		 *
		 * \param _ui32Imm12 The 12 bits.
		 * \return Returns the value.
		 **/
		static inline uint32_t										ExpandImmediate( uint32_t _ui32Imm12 ) {
			const uint32_t ui32Rot = (_ui32Imm12 >> 7) & 0x1E;
			const uint32_t ui32V = _ui32Imm12 & 0xFF;
			return ui32Rot ? ((ui32V >> ui32Rot) | (ui32V << (32 - ui32Rot))) : ui32V;
		}

		/**
		 * Determines whether a model has the instructions of an architecture level.
		 *
		 * \param _ui32Model The MX_MODELS value.
		 * \param _ui8Isa The MX_ISA_BITS value.
		 * \return Returns true if the model has them.
		 **/
		static bool													ModelHas( uint32_t _ui32Model, uint8_t _ui8Isa );


	protected :
		// == Types.
		/** Decoding state shared by the parts of one decode. */
		struct MX_STATE {
			MX_DIS_INSTRUCTION *									pdiInstr = nullptr;		/**< The instruction being built. */
			uint64_t												ui64Address = 0;		/**< The address of the instruction. */
			uint32_t												ui32Word = 0;			/**< The instruction (ARM), or the halfword or pair (Thumb). */
			uint32_t												ui32Pc = 0;				/**< The value PC reads as. */
			uint8_t													ui8Isa = MX_I_4;		/**< The level needed. */
			bool													bThumb = false;			/**< True in Thumb state. */
		};


		// == Members.
		/** The model. */
		uint32_t													m_ui32Model;


		// == Functions.
		/**
		 * Decodes an ARM instruction.
		 *
		 * \param _sState The state.
		 **/
		void														DecodeArm( MX_STATE &_sState ) const;

		/**
		 * Decodes an instruction whose condition is 1111.
		 *
		 * \param _sState The state.
		 **/
		void														DecodeArmUnconditional( MX_STATE &_sState ) const;

		/**
		 * Decodes data processing, multiplies, miscellaneous instructions, and extra loads and stores (bits 27-25 are 000 or 001).
		 *
		 * \param _sState The state.
		 **/
		void														DecodeArmDataProcessing( MX_STATE &_sState ) const;

		/**
		 * Decodes the media instructions (bits 27-25 are 011 and bit 4 is 1).
		 *
		 * \param _sState The state.
		 **/
		void														DecodeArmMedia( MX_STATE &_sState ) const;

		/**
		 * Decodes coprocessor instructions and VFP (bits 27-26 are 11).
		 *
		 * \param _sState The state.
		 **/
		void														DecodeArmCoprocessor( MX_STATE &_sState ) const;

		/**
		 * Decodes a VFP instruction.
		 *
		 * \param _sState The state.
		 * \return Returns true if the instruction is VFP.
		 **/
		bool														DecodeVfp( MX_STATE &_sState ) const;

		/**
		 * Decodes a Thumb instruction.
		 *
		 * \param _sState The state.
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 **/
		void														DecodeThumb( MX_STATE &_sState, const uint8_t * _pui8Bytes, size_t _sSize ) const;

		/**
		 * Adds the effects common to every instruction once the operands are known: registers read and written, condition flags, and
		 *	the flow of instructions that write the PC.
		 *
		 * \param _sState The state.
		 **/
		void														Finish( MX_STATE &_sState ) const;

		/**
		 * Adds a register operand.
		 *
		 * \param _sState The state.
		 * \param _ui32Id The register.
		 * \param _ui8Access The MX_DIS_ACCESS.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddReg( MX_STATE &_sState, uint32_t _ui32Id, uint8_t _ui8Access );

		/**
		 * Adds an immediate operand.
		 *
		 * \param _sState The state.
		 * \param _ui64Value The value.
		 * \param _ui32Bits The size of the value, in bits.
		 * \param _ui32Flags MX_DIS_OPERAND_FLAGS.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddImm( MX_STATE &_sState, uint64_t _ui64Value, uint32_t _ui32Bits, uint32_t _ui32Flags = 0 );

		/**
		 * Adds an option operand.
		 *
		 * \param _sState The state.
		 * \param _ui8Kind The MX_OPTION_KINDS.
		 * \param _ui64Value The value.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddOption( MX_STATE &_sState, uint8_t _ui8Kind, uint64_t _ui64Value );

		/**
		 * Adds a branch target operand.
		 *
		 * \param _sState The state.
		 * \param _ui64Target The target.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddTargetOp( MX_STATE &_sState, uint64_t _ui64Target );

		/**
		 * Adds a register list operand.
		 *
		 * \param _sState The state.
		 * \param _ui32First The first register of the class (MX_R_R0, MX_R_S0, or MX_R_D0).
		 * \param _ui64List The registers, one bit each.
		 * \param _ui8Access The MX_DIS_ACCESS.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddList( MX_STATE &_sState, uint32_t _ui32First, uint64_t _ui64List, uint8_t _ui8Access );

		/**
		 * Adds a memory operand.
		 *
		 * \param _sState The state.
		 * \param _ui32Base The base register.
		 * \param _ui32Index The index register, or MX_DV_NO_REGISTER.
		 * \param _i64Disp The displacement (signed).
		 * \param _bPre True for pre-indexed (or offset) addressing.
		 * \param _bWriteback True if the base is written back.
		 * \param _bSubtract True if the index register is subtracted.
		 * \param _ui32SizeBits The size of the access, in bits.
		 * \param _ui8Access The MX_DIS_ACCESS.
		 * \return Returns the operand index.
		 **/
		static uint8_t												AddMem( MX_STATE &_sState, uint32_t _ui32Base, uint32_t _ui32Index, int64_t _i64Disp, bool _bPre, bool _bWriteback,
			bool _bSubtract, uint32_t _ui32SizeBits, uint8_t _ui8Access );

		/**
		 * Adds a shift to an operand.
		 *
		 * \param _sState The state.
		 * \param _ui8Op The operand.
		 * \param _ui32Type The ARM shift type (0 LSL, 1 LSR, 2 ASR, 3 ROR).
		 * \param _ui32Amount The amount as encoded (0 means 32 for LSR and ASR, and RRX for ROR).
		 * \param _ui32Register The register holding the amount, or MX_DV_NO_REGISTER.
		 **/
		static void													AddShift( MX_STATE &_sState, uint8_t _ui8Op, uint32_t _ui32Type, uint32_t _ui32Amount, uint32_t _ui32Register );

		/**
		 * Sets the mnemonic and form.
		 *
		 * \param _sState The state.
		 * \param _ui16Mnemonic The MX_MNEMONICS.
		 * \param _ui8Form The MX_FORMS.
		 * \param _ui8Isa The MX_ISA_BITS needed.
		 * \param _ui64Groups MX_DIS_GROUPS.
		 **/
		static void													Set( MX_STATE &_sState, uint16_t _ui16Mnemonic, uint8_t _ui8Form, uint8_t _ui8Isa, uint64_t _ui64Groups );

		/**
		 * Marks the instruction as having bits set that must be 0 or clear that must be 1.
		 *
		 * \param _sState The state.
		 **/
		static void													Reserved( MX_STATE &_sState );

		/**
		 * Marks the instruction as not one.
		 *
		 * \param _sState The state.
		 **/
		static void													Undefined( MX_STATE &_sState );
	};

}	// namespace mx
