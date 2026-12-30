#pragma once

#include "../MXMhsX.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasmPs2Vu
	 * \brief Decodes PlayStation 2 Vector Unit microcode (VU0 and VU1 micro mode).
	 *
	 * Description: Each instruction is a 64-bit pair: the lower instruction (load/store, integer, branch, and elementary-function
	 *	operations) in the first 32 bits and the upper instruction (floating-point vector operations) in the next 32 bits.  The
	 *	tables and operand builders are shared with the Emotion Engine decoder, whose COP2 macro mode runs the same operations on VU0.
	 */
	class CDisasmPs2Vu : public CDisassemblerBase {
	public :
		CDisasmPs2Vu();
		virtual ~CDisasmPs2Vu();


		// == Enumerations.
		/** Mnemonics (upper and lower operations share one list). */
		enum MX_MNEMONICS : uint8_t {
			MX_M_INVALID,																			/**< Not an instruction. */
			MX_M_ADD, MX_M_SUB, MX_M_MADD, MX_M_MSUB, MX_M_MAX, MX_M_MINI, MX_M_MUL, MX_M_OPMSUB,
			MX_M_ADDA, MX_M_SUBA, MX_M_MADDA, MX_M_MSUBA, MX_M_MULA, MX_M_OPMULA,
			MX_M_ITOF0, MX_M_ITOF4, MX_M_ITOF12, MX_M_ITOF15, MX_M_FTOI0, MX_M_FTOI4, MX_M_FTOI12, MX_M_FTOI15,
			MX_M_ABS, MX_M_CLIP, MX_M_NOP,
			MX_M_LQ, MX_M_SQ, MX_M_ILW, MX_M_ISW, MX_M_IADDIU, MX_M_ISUBIU,
			MX_M_FCEQ, MX_M_FCSET, MX_M_FCAND, MX_M_FCOR, MX_M_FSEQ, MX_M_FSSET, MX_M_FSAND, MX_M_FSOR,
			MX_M_FMEQ, MX_M_FMAND, MX_M_FMOR, MX_M_FCGET,
			MX_M_B, MX_M_BAL, MX_M_JR, MX_M_JALR, MX_M_IBEQ, MX_M_IBNE, MX_M_IBLTZ, MX_M_IBGTZ, MX_M_IBLEZ, MX_M_IBGEZ,
			MX_M_IADD, MX_M_ISUB, MX_M_IADDI, MX_M_IAND, MX_M_IOR,
			MX_M_MOVE, MX_M_MR32, MX_M_LQI, MX_M_SQI, MX_M_LQD, MX_M_SQD, MX_M_DIV, MX_M_SQRT, MX_M_RSQRT, MX_M_WAITQ,
			MX_M_MTIR, MX_M_MFIR, MX_M_ILWR, MX_M_ISWR, MX_M_RNEXT, MX_M_RGET, MX_M_RINIT, MX_M_RXOR,
			MX_M_MFP, MX_M_XTOP, MX_M_XITOP, MX_M_XGKICK,
			MX_M_ESADD, MX_M_ERSADD, MX_M_ELENG, MX_M_ERLENG, MX_M_EATANXY, MX_M_EATANXZ, MX_M_ESUM,
			MX_M_ERCPR, MX_M_ESQRT, MX_M_ERSQRT, MX_M_ESIN, MX_M_EATAN, MX_M_EEXP, MX_M_WAITP,
			MX_M_LOI, MX_M_CALLMS, MX_M_CALLMSR,
			MX_M_TOTAL,																				/**< The number of mnemonics. */
		};

		/** Operand layouts. */
		enum MX_FORMS : uint8_t {
			MX_F_NONE,																				/**< No operands. */
			MX_F_U_BC,																				/**< fd, fs, ft with a broadcast field. */
			MX_F_U_Q,																				/**< fd, fs, Q. */
			MX_F_U_I,																				/**< fd, fs, I. */
			MX_F_U_REG,																				/**< fd, fs, ft. */
			MX_F_UA_BC,																				/**< ACC, fs, ft with a broadcast field. */
			MX_F_UA_Q,																				/**< ACC, fs, Q. */
			MX_F_UA_I,																				/**< ACC, fs, I. */
			MX_F_UA_REG,																			/**< ACC, fs, ft. */
			MX_F_U_FT_FS,																			/**< ft, fs (conversions, ABS). */
			MX_F_U_CLIP,																			/**< fs, ft.w (CLIPw.xyz). */
			MX_F_L_LQ,																				/**< ft, imm11(is). */
			MX_F_L_SQ,																				/**< fs, imm11(it). */
			MX_F_L_ILW,																				/**< it, imm11(is) (ILW, ISW). */
			MX_F_L_IMM15,																			/**< it, is, imm15. */
			MX_F_L_IMM5,																			/**< it, is, imm5. */
			MX_F_L_REG3,																			/**< id, is, it. */
			MX_F_L_FC24,																			/**< vi1, imm24 (FCEQ, FCAND, FCOR). */
			MX_F_L_IMM24,																			/**< imm24 (FCSET). */
			MX_F_L_IT,																				/**< it (FCGET, XTOP, XITOP). */
			MX_F_L_FS12,																			/**< it, imm12 (FSEQ, FSAND, FSOR). */
			MX_F_L_IMM12,																			/**< imm12 (FSSET). */
			MX_F_L_FM,																				/**< it, is (FMEQ, FMAND, FMOR). */
			MX_F_L_B,																				/**< Destination (B). */
			MX_F_L_BAL,																				/**< it, destination (BAL). */
			MX_F_L_JR,																				/**< is (JR). */
			MX_F_L_JALR,																			/**< it, is (JALR). */
			MX_F_L_IB2,																				/**< it, is, destination (IBEQ, IBNE). */
			MX_F_L_IB1,																				/**< is, destination (IBLTZ and friends). */
			MX_F_L_MOVE,																			/**< ft, fs (MOVE, MR32). */
			MX_F_L_LQI,																				/**< ft, (is++). */
			MX_F_L_SQI,																				/**< fs, (it++). */
			MX_F_L_LQD,																				/**< ft, (--is). */
			MX_F_L_SQD,																				/**< fs, (--it). */
			MX_F_L_DIV,																				/**< Q, fs.fsf, ft.ftf (DIV, RSQRT). */
			MX_F_L_SQRT,																			/**< Q, ft.ftf. */
			MX_F_L_MTIR,																			/**< it, fs.fsf. */
			MX_F_L_MFIR,																			/**< ft, is. */
			MX_F_L_ILWR,																			/**< it, (is) (ILWR, ISWR). */
			MX_F_L_RGET,																			/**< ft, R (RNEXT, RGET). */
			MX_F_L_RINIT,																			/**< R, fs.fsf (RINIT, RXOR). */
			MX_F_L_MFP,																				/**< ft, P. */
			MX_F_L_IS,																				/**< is (XGKICK). */
			MX_F_L_EFU_V,																			/**< P, fs (vector elementary functions). */
			MX_F_L_EFU_S,																			/**< P, fs.fsf (scalar elementary functions). */
			MX_F_L_LOI,																				/**< A 32-bit float loaded into I. */
			MX_F_L_CALLMS,																			/**< A microprogram address (VCALLMS). */
			MX_F_L_CALLMSR,																			/**< CMSAR0 (VCALLMSR). */
			MX_F_TOTAL,																				/**< The number of forms. */
		};

		/** Register IDs (shared with the Emotion Engine's COP2 registers). */
		enum MX_REGISTERS : uint32_t {
			MX_R_VF0													= 0x100,				/**< VF00 (always 0, 0, 0, 1); VF01-VF31 follow. */
			MX_R_VI0													= 0x120,				/**< VI00 (always 0); VI01-VI15 follow, then the control registers. */
			MX_R_STATUS													= 0x130,				/**< The status flag (control register 16). */
			MX_R_MAC													= 0x131,				/**< The MAC flag (control register 17). */
			MX_R_CLIP													= 0x132,				/**< The clipping flag (control register 18). */
			MX_R_R														= 0x134,				/**< R, the random-number register (control register 20). */
			MX_R_I														= 0x135,				/**< I (control register 21). */
			MX_R_Q														= 0x136,				/**< Q (control register 22). */
			MX_R_TPC													= 0x13A,				/**< The program counter where VU0 stopped (control register 26). */
			MX_R_CMSAR0													= 0x13B,				/**< The microprogram start address of VCALLMSR (control register 27). */
			MX_R_FBRST													= 0x13C,				/**< VU reset and force-break control (control register 28). */
			MX_R_VPU_STAT												= 0x13D,				/**< VU status (control register 29). */
			MX_R_CMSAR1													= 0x13F,				/**< VU1's microprogram start address (control register 31). */
			MX_R_ACC													= 0x140,				/**< The accumulator. */
			MX_R_P														= 0x141,				/**< P, the elementary-function result. */
			MX_R_PC														= 0x142,				/**< The microprogram counter. */
		};

		/** Bits of the upper instruction. */
		enum MX_UPPER_BITS : uint32_t {
			MX_U_I														= (1U << 31),			/**< The lower word is a float loaded into I. */
			MX_U_E														= (1U << 30),			/**< The microprogram ends after the next instruction. */
			MX_U_M														= (1U << 29),			/**< Ends the interlock with COP2 macro instructions (VU0). */
			MX_U_D														= (1U << 28),			/**< Debug break. */
			MX_U_T														= (1U << 27),			/**< Debug halt (trace). */
		};

		/** Encodings worth naming. */
		enum MX_ENCODINGS : uint32_t {
			MX_E_UPPER_NOP												= 0x000002FF,			/**< The upper NOP. */
			MX_E_LOWER_NOP												= 0x8000033C,			/**< The lower NOP (MOVE with no destination fields). */
		};


		// == Types.
		/** An operation. */
		struct MX_OP {
			uint8_t														ui8Mnemonic = MX_M_INVALID;	/**< MX_MNEMONICS. */
			uint8_t														ui8Form = MX_F_NONE;		/**< MX_FORMS. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_PS2_VU.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_PS2_VU; }

		/**
		 * Decodes one 64-bit instruction pair.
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
		 * Determines whether bytes are padding (NOP pairs).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context.
		 * \param _ui32Align The alignment being filled.
		 * \return Returns the number of bytes of padding, or 0.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Finds the upper operation of a word (also the operations of COP2 macro instructions below 48 and their special forms).
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation (MX_M_INVALID if there is none).
		 **/
		static MX_OP												UpperOp( uint32_t _ui32Word );

		/**
		 * Finds the lower operation of a micro-mode word.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation (MX_M_INVALID if there is none).
		 **/
		static MX_OP												LowerOp( uint32_t _ui32Word );

		/**
		 * Finds the operation of the low 25 bits of a COP2 macro instruction (bit 25 set).
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation (MX_M_INVALID if there is none).
		 **/
		static MX_OP												MacroOp( uint32_t _ui32Word );

		/**
		 * Determines whether an operation is an upper (floating-point vector) operation.
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \return Returns true for upper operations.
		 **/
		static bool													IsUpper( uint8_t _ui8Mnemonic ) { return _ui8Mnemonic >= MX_M_ADD && _ui8Mnemonic <= MX_M_NOP; }

		/**
		 * Determines whether an operation has a destination mask (a .xyzw suffix).
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \return Returns true if the operation has a destination mask.
		 **/
		static bool													HasDest( uint8_t _ui8Mnemonic );

		/**
		 * Determines whether the destination mask of an operation is allowed (OPMULA, OPMSUB, and CLIP write exactly x, y, and z;
		 *	ILW, ISW, ILWR, and ISWR select exactly one field).
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \param _ui32Word The word.
		 * \return Returns false if the mask is reserved.
		 **/
		static bool													DestValid( uint8_t _ui8Mnemonic, uint32_t _ui32Word );

		/**
		 * Adds the operands, registers, groups, and flow of an operation to an instruction.
		 *
		 * \param _ui32Word The word holding the operation.
		 * \param _oOp The operation.
		 * \param _ui64Address The address of the instruction (for branches).
		 * \param _bMacro True for a COP2 macro instruction (VU0 run from the Emotion Engine).
		 * \param _diInstruction The instruction.
		 **/
		static void													AddOperation( uint32_t _ui32Word, const MX_OP &_oOp, uint64_t _ui64Address, bool _bMacro, MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets a register.
		 *
		 * \param _ui32Id The MX_REGISTERS ID (VF and VI registers are numbered from MX_R_VF0 and MX_R_VI0).
		 * \return Returns the register.
		 **/
		static MX_DIS_REGISTER										Register( uint32_t _ui32Id );

		/**
		 * Gets the destination mask of a word (bit 3: x, bit 2: y, bit 1: z, bit 0: w).
		 *
		 * \param _ui32Word The word.
		 * \return Returns the mask.
		 **/
		static uint8_t												Dest( uint32_t _ui32Word ) { return uint8_t( (_ui32Word >> 21) & 0xF ); }


	protected :
		// == Members.
		/** Upper operations by function (0-47). */
		static const MX_OP											m_oUpper[48];
		/** Upper operations of functions 60-63 by (fd << 2) | (function & 3), 0-47. */
		static const MX_OP											m_oUpperSpecial[48];
		/** Lower operations by bits 31-25. */
		static const MX_OP											m_oLower[128];
		/** Lower operations of functions 60-63 by (fd << 2) | (function & 3). */
		static const MX_OP											m_oLowerSpecial[128];


		// == Functions.
		/**
		 * Makes a VF register operand.
		 *
		 * \param _ui32Index The register number.
		 * \param _ui8Access The MX_DIS_ACCESS.
		 * \param _i16Lane The selected field (0 = x through 3 = w), or -1 for the whole register.
		 * \return Returns the operand.
		 **/
		static MX_DIS_OPERAND										VfOperand( uint32_t _ui32Index, uint8_t _ui8Access, int16_t _i16Lane );

		/**
		 * Makes a register operand.
		 *
		 * \param _ui32Id The register ID.
		 * \param _ui8Access The MX_DIS_ACCESS.
		 * \return Returns the operand.
		 **/
		static MX_DIS_OPERAND										RegOperand( uint32_t _ui32Id, uint8_t _ui8Access );

		/**
		 * Adds an operand, and the register it reads or writes.
		 *
		 * \param _diInstruction The instruction.
		 * \param _doOperand The operand.
		 **/
		static void													Add( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_OPERAND &_doOperand );
	};

}	// namespace mx
