#include "MXDisasmMips.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/** Shorthand for table entries. */
		using MX_OP = CDisasmMips::MX_OP;

		/** An invalid entry (it exists in no instruction set). */
		constexpr MX_OP												oBad = { CDisasmMips::MX_M_INVALID, CDisasmMips::MX_F_NONE, 0 };

		/**
		 * Reads a little-endian 32-bit word.
		 *
		 * \param _pui8Bytes The bytes.
		 * \return Returns the word.
		 **/
		inline uint32_t												Word( const uint8_t * _pui8Bytes ) {
			return uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24);
		}

		/**
		 * Makes an operation.
		 *
		 * \param _ui16Mnemonic The MX_MNEMONICS value.
		 * \param _ui8Form The MX_FORMS value.
		 * \param _ui8Isa The MX_ISA_BITS.
		 * \return Returns the operation.
		 **/
		inline MX_OP												Op( uint16_t _ui16Mnemonic, uint8_t _ui8Form, uint8_t _ui8Isa = CDisasmMips::MX_I_ALL ) {
			MX_OP oRet;
			oRet.ui16Mnemonic = _ui16Mnemonic;
			oRet.ui8Form = _ui8Form;
			oRet.ui8Isa = _ui8Isa;
			return oRet;
		}

		/**
		 * Determines whether a mnemonic is in a range.
		 *
		 * \param _ui16Mnemonic The mnemonic.
		 * \param _ui16First The first mnemonic of the range.
		 * \param _ui16Last The last mnemonic of the range.
		 * \return Returns true if the mnemonic is in the range.
		 **/
		inline bool													In( uint16_t _ui16Mnemonic, uint16_t _ui16First, uint16_t _ui16Last ) {
			return _ui16Mnemonic >= _ui16First && _ui16Mnemonic <= _ui16Last;
		}

	}	// namespace

	// == Members.
	/** Operations by opcode (bits 31-26). */
	const CDisasmMips::MX_OP CDisasmMips::m_oPrimary[64] = {
		oBad, oBad, { MX_M_J, MX_F_TARGET, MX_I_ALL }, { MX_M_JAL, MX_F_TARGET, MX_I_ALL },
		{ MX_M_BEQ, MX_F_RS_RT_OFF, MX_I_ALL }, { MX_M_BNE, MX_F_RS_RT_OFF, MX_I_ALL }, { MX_M_BLEZ, MX_F_RS_OFF, MX_I_ALL }, { MX_M_BGTZ, MX_F_RS_OFF, MX_I_ALL },
		{ MX_M_ADDI, MX_F_RT_RS_SIMM, MX_I_ALL }, { MX_M_ADDIU, MX_F_RT_RS_SIMM, MX_I_ALL }, { MX_M_SLTI, MX_F_RT_RS_SIMM, MX_I_ALL }, { MX_M_SLTIU, MX_F_RT_RS_SIMM, MX_I_ALL },
		{ MX_M_ANDI, MX_F_RT_RS_UIMM, MX_I_ALL }, { MX_M_ORI, MX_F_RT_RS_UIMM, MX_I_ALL }, { MX_M_XORI, MX_F_RT_RS_UIMM, MX_I_ALL }, { MX_M_LUI, MX_F_RT_UIMM, MX_I_ALL },
		oBad, oBad, oBad, oBad,
		{ MX_M_BEQL, MX_F_RS_RT_OFF, MX_I_EE }, { MX_M_BNEL, MX_F_RS_RT_OFF, MX_I_EE }, { MX_M_BLEZL, MX_F_RS_OFF, MX_I_EE }, { MX_M_BGTZL, MX_F_RS_OFF, MX_I_EE },
		{ MX_M_DADDI, MX_F_RT_RS_SIMM, MX_I_EE }, { MX_M_DADDIU, MX_F_RT_RS_SIMM, MX_I_EE }, { MX_M_LDL, MX_F_LOAD, MX_I_EE }, { MX_M_LDR, MX_F_LOAD, MX_I_EE },
		oBad, oBad, { MX_M_LQ, MX_F_LOAD, MX_I_EE }, { MX_M_SQ, MX_F_STORE, MX_I_EE },
		{ MX_M_LB, MX_F_LOAD, MX_I_ALL }, { MX_M_LH, MX_F_LOAD, MX_I_ALL }, { MX_M_LWL, MX_F_LOAD, MX_I_ALL }, { MX_M_LW, MX_F_LOAD, MX_I_ALL },
		{ MX_M_LBU, MX_F_LOAD, MX_I_ALL }, { MX_M_LHU, MX_F_LOAD, MX_I_ALL }, { MX_M_LWR, MX_F_LOAD, MX_I_ALL }, { MX_M_LWU, MX_F_LOAD, MX_I_EE },
		{ MX_M_SB, MX_F_STORE, MX_I_ALL }, { MX_M_SH, MX_F_STORE, MX_I_ALL }, { MX_M_SWL, MX_F_STORE, MX_I_ALL }, { MX_M_SW, MX_F_STORE, MX_I_ALL },
		{ MX_M_SDL, MX_F_STORE, MX_I_EE }, { MX_M_SDR, MX_F_STORE, MX_I_EE }, { MX_M_SWR, MX_F_STORE, MX_I_ALL }, { MX_M_CACHE, MX_F_CACHE, MX_I_EE },
		oBad, { MX_M_LWC1, MX_F_FLOAD, MX_I_ALL }, { MX_M_LWC2, MX_F_GLOAD, MX_I_1 }, { MX_M_PREF, MX_F_PREF, MX_I_EE },
		oBad, oBad, { MX_M_LQC2, MX_F_VLOAD, MX_I_EE }, { MX_M_LD, MX_F_LOAD, MX_I_EE },
		oBad, { MX_M_SWC1, MX_F_FSTORE, MX_I_ALL }, { MX_M_SWC2, MX_F_GSTORE, MX_I_1 }, oBad,
		oBad, oBad, { MX_M_SQC2, MX_F_VSTORE, MX_I_EE }, { MX_M_SD, MX_F_STORE, MX_I_EE },
	};

	/** SPECIAL operations by function. */
	const CDisasmMips::MX_OP CDisasmMips::m_oSpecial[64] = {
		{ MX_M_SLL, MX_F_RD_RT_SA, MX_I_ALL }, oBad, { MX_M_SRL, MX_F_RD_RT_SA, MX_I_ALL }, { MX_M_SRA, MX_F_RD_RT_SA, MX_I_ALL },
		{ MX_M_SLLV, MX_F_RD_RT_RS, MX_I_ALL }, oBad, { MX_M_SRLV, MX_F_RD_RT_RS, MX_I_ALL }, { MX_M_SRAV, MX_F_RD_RT_RS, MX_I_ALL },
		{ MX_M_JR, MX_F_RS, MX_I_ALL }, { MX_M_JALR, MX_F_JALR, MX_I_ALL }, { MX_M_MOVZ, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_MOVN, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_SYSCALL, MX_F_CODE, MX_I_ALL }, { MX_M_BREAK, MX_F_CODE, MX_I_ALL }, oBad, { MX_M_SYNC, MX_F_NONE, MX_I_EE },
		{ MX_M_MFHI, MX_F_RD, MX_I_ALL }, { MX_M_MTHI, MX_F_RS, MX_I_ALL }, { MX_M_MFLO, MX_F_RD, MX_I_ALL }, { MX_M_MTLO, MX_F_RS, MX_I_ALL },
		{ MX_M_DSLLV, MX_F_RD_RT_RS, MX_I_EE }, oBad, { MX_M_DSRLV, MX_F_RD_RT_RS, MX_I_EE }, { MX_M_DSRAV, MX_F_RD_RT_RS, MX_I_EE },
		{ MX_M_MULT, MX_F_MULT, MX_I_ALL }, { MX_M_MULTU, MX_F_MULT, MX_I_ALL }, { MX_M_DIV, MX_F_RS_RT, MX_I_ALL }, { MX_M_DIVU, MX_F_RS_RT, MX_I_ALL },
		oBad, oBad, oBad, oBad,
		{ MX_M_ADD, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_ADDU, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_SUB, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_SUBU, MX_F_RD_RS_RT, MX_I_ALL },
		{ MX_M_AND, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_OR, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_XOR, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_NOR, MX_F_RD_RS_RT, MX_I_ALL },
		{ MX_M_MFSA, MX_F_RD, MX_I_EE }, { MX_M_MTSA, MX_F_RS, MX_I_EE }, { MX_M_SLT, MX_F_RD_RS_RT, MX_I_ALL }, { MX_M_SLTU, MX_F_RD_RS_RT, MX_I_ALL },
		{ MX_M_DADD, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_DADDU, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_DSUB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_DSUBU, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_TGE, MX_F_TRAP, MX_I_EE }, { MX_M_TGEU, MX_F_TRAP, MX_I_EE }, { MX_M_TLT, MX_F_TRAP, MX_I_EE }, { MX_M_TLTU, MX_F_TRAP, MX_I_EE },
		{ MX_M_TEQ, MX_F_TRAP, MX_I_EE }, oBad, { MX_M_TNE, MX_F_TRAP, MX_I_EE }, oBad,
		{ MX_M_DSLL, MX_F_RD_RT_SA, MX_I_EE }, oBad, { MX_M_DSRL, MX_F_RD_RT_SA, MX_I_EE }, { MX_M_DSRA, MX_F_RD_RT_SA, MX_I_EE },
		{ MX_M_DSLL32, MX_F_RD_RT_SA, MX_I_EE }, oBad, { MX_M_DSRL32, MX_F_RD_RT_SA, MX_I_EE }, { MX_M_DSRA32, MX_F_RD_RT_SA, MX_I_EE },
	};

	/** REGIMM operations by rt. */
	const CDisasmMips::MX_OP CDisasmMips::m_oRegimm[32] = {
		{ MX_M_BLTZ, MX_F_RS_OFF, MX_I_ALL }, { MX_M_BGEZ, MX_F_RS_OFF, MX_I_ALL }, { MX_M_BLTZL, MX_F_RS_OFF, MX_I_EE }, { MX_M_BGEZL, MX_F_RS_OFF, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_TGEI, MX_F_RS_SIMM, MX_I_EE }, { MX_M_TGEIU, MX_F_RS_SIMM, MX_I_EE }, { MX_M_TLTI, MX_F_RS_SIMM, MX_I_EE }, { MX_M_TLTIU, MX_F_RS_SIMM, MX_I_EE },
		{ MX_M_TEQI, MX_F_RS_SIMM, MX_I_EE }, oBad, { MX_M_TNEI, MX_F_RS_SIMM, MX_I_EE }, oBad,
		{ MX_M_BLTZAL, MX_F_RS_OFF, MX_I_ALL }, { MX_M_BGEZAL, MX_F_RS_OFF, MX_I_ALL }, { MX_M_BLTZALL, MX_F_RS_OFF, MX_I_EE }, { MX_M_BGEZALL, MX_F_RS_OFF, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_MTSAB, MX_F_RS_SIMM, MX_I_EE }, { MX_M_MTSAH, MX_F_RS_SIMM, MX_I_EE }, oBad, oBad,
		oBad, oBad, oBad, oBad,
	};

	/** MMI operations by function. */
	const CDisasmMips::MX_OP CDisasmMips::m_oMmi[64] = {
		{ MX_M_MADD, MX_F_MULT, MX_I_EE }, { MX_M_MADDU, MX_F_MULT, MX_I_EE }, oBad, oBad,
		{ MX_M_PLZCW, MX_F_RD_RS, MX_I_EE }, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_MFHI1, MX_F_RD, MX_I_EE }, { MX_M_MTHI1, MX_F_RS, MX_I_EE }, { MX_M_MFLO1, MX_F_RD, MX_I_EE }, { MX_M_MTLO1, MX_F_RS, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_MULT1, MX_F_MULT, MX_I_EE }, { MX_M_MULTU1, MX_F_MULT, MX_I_EE }, { MX_M_DIV1, MX_F_RS_RT, MX_I_EE }, { MX_M_DIVU1, MX_F_RS_RT, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_MADD1, MX_F_MULT, MX_I_EE }, { MX_M_MADDU1, MX_F_MULT, MX_I_EE }, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_PSLLH, MX_F_RD_RT_SA, MX_I_EE }, oBad, { MX_M_PSRLH, MX_F_RD_RT_SA, MX_I_EE }, { MX_M_PSRAH, MX_F_RD_RT_SA, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_PSLLW, MX_F_RD_RT_SA, MX_I_EE }, oBad, { MX_M_PSRLW, MX_F_RD_RT_SA, MX_I_EE }, { MX_M_PSRAW, MX_F_RD_RT_SA, MX_I_EE },
	};

	/** MMI0 operations by sa. */
	const CDisasmMips::MX_OP CDisasmMips::m_oMmi0[32] = {
		{ MX_M_PADDW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PCGTW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PMAXW, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PADDH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PCGTH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PMAXH, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PADDB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PCGTB, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_PADDSW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBSW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTLW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PPACW, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PADDSH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBSH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTLH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PPACH, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PADDSB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBSB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTLB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PPACB, MX_F_RD_RS_RT, MX_I_EE },
		oBad, oBad, { MX_M_PEXT5, MX_F_RD_RT, MX_I_EE }, { MX_M_PPAC5, MX_F_RD_RT, MX_I_EE },
	};

	/** MMI1 operations by sa. */
	const CDisasmMips::MX_OP CDisasmMips::m_oMmi1[32] = {
		oBad, { MX_M_PABSW, MX_F_RD_RT, MX_I_EE }, { MX_M_PCEQW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PMINW, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PADSBH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PABSH, MX_F_RD_RT, MX_I_EE }, { MX_M_PCEQH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PMINH, MX_F_RD_RS_RT, MX_I_EE },
		oBad, oBad, { MX_M_PCEQB, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_PADDUW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBUW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTUW, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		{ MX_M_PADDUH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBUH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTUH, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		{ MX_M_PADDUB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PSUBUB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PEXTUB, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_QFSRV, MX_F_RD_RS_RT, MX_I_EE },
		oBad, oBad, oBad, oBad,
	};

	/** MMI2 operations by sa. */
	const CDisasmMips::MX_OP CDisasmMips::m_oMmi2[32] = {
		{ MX_M_PMADDW, MX_F_RD_RS_RT, MX_I_EE }, oBad, { MX_M_PSLLVW, MX_F_RD_RT_RS, MX_I_EE }, { MX_M_PSRLVW, MX_F_RD_RT_RS, MX_I_EE },
		{ MX_M_PMSUBW, MX_F_RD_RS_RT, MX_I_EE }, oBad, oBad, oBad,
		{ MX_M_PMFHI, MX_F_RD, MX_I_EE }, { MX_M_PMFLO, MX_F_RD, MX_I_EE }, { MX_M_PINTH, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		{ MX_M_PMULTW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PDIVW, MX_F_RS_RT, MX_I_EE }, { MX_M_PCPYLD, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		{ MX_M_PMADDH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PHMADH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PAND, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PXOR, MX_F_RD_RS_RT, MX_I_EE },
		{ MX_M_PMSUBH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PHMSBH, MX_F_RD_RS_RT, MX_I_EE }, oBad, oBad,
		oBad, oBad, { MX_M_PEXEH, MX_F_RD_RT, MX_I_EE }, { MX_M_PREVH, MX_F_RD_RT, MX_I_EE },
		{ MX_M_PMULTH, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PDIVBW, MX_F_RS_RT, MX_I_EE }, { MX_M_PEXEW, MX_F_RD_RT, MX_I_EE }, { MX_M_PROT3W, MX_F_RD_RT, MX_I_EE },
	};

	/** MMI3 operations by sa. */
	const CDisasmMips::MX_OP CDisasmMips::m_oMmi3[32] = {
		{ MX_M_PMADDUW, MX_F_RD_RS_RT, MX_I_EE }, oBad, oBad, { MX_M_PSRAVW, MX_F_RD_RT_RS, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_PMTHI, MX_F_RS, MX_I_EE }, { MX_M_PMTLO, MX_F_RS, MX_I_EE }, { MX_M_PINTEH, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		{ MX_M_PMULTUW, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PDIVUW, MX_F_RS_RT, MX_I_EE }, { MX_M_PCPYUD, MX_F_RD_RS_RT, MX_I_EE }, oBad,
		oBad, oBad, { MX_M_POR, MX_F_RD_RS_RT, MX_I_EE }, { MX_M_PNOR, MX_F_RD_RS_RT, MX_I_EE },
		oBad, oBad, oBad, oBad,
		oBad, oBad, { MX_M_PEXCH, MX_F_RD_RT, MX_I_EE }, { MX_M_PCPYH, MX_F_RD_RT, MX_I_EE },
		oBad, oBad, { MX_M_PEXCW, MX_F_RD_RT, MX_I_EE }, oBad,
	};

	/** R5900 single-precision operations by function. */
	const CDisasmMips::MX_OP CDisasmMips::m_oFpu5900[64] = {
		{ MX_M_ADD_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_SUB_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_MUL_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_DIV_S, MX_F_FD_FS_FT, MX_I_EE },
		{ MX_M_SQRT_S, MX_F_FD_FT, MX_I_EE }, { MX_M_ABS_S, MX_F_FD_FS, MX_I_EE }, { MX_M_MOV_S, MX_F_FD_FS, MX_I_EE }, { MX_M_NEG_S, MX_F_FD_FS, MX_I_EE },
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, { MX_M_RSQRT_S, MX_F_FD_FS_FT, MX_I_EE }, oBad,
		{ MX_M_ADDA_S, MX_F_FS_FT, MX_I_EE }, { MX_M_SUBA_S, MX_F_FS_FT, MX_I_EE }, { MX_M_MULA_S, MX_F_FS_FT, MX_I_EE }, oBad,
		{ MX_M_MADD_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_MSUB_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_MADDA_S, MX_F_FS_FT, MX_I_EE }, { MX_M_MSUBA_S, MX_F_FS_FT, MX_I_EE },
		oBad, oBad, oBad, oBad,
		{ MX_M_CVT_W_S, MX_F_FD_FS, MX_I_EE }, oBad, oBad, oBad,
		{ MX_M_MAX_S, MX_F_FD_FS_FT, MX_I_EE }, { MX_M_MIN_S, MX_F_FD_FS_FT, MX_I_EE }, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_C_F_S, MX_F_FS_FT, MX_I_EE }, oBad, { MX_M_C_EQ_S, MX_F_FS_FT, MX_I_EE }, oBad,
		{ MX_M_C_LT_S, MX_F_FS_FT, MX_I_EE }, oBad, { MX_M_C_LE_S, MX_F_FS_FT, MX_I_EE }, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
	};

	/** MIPS I single-precision operations by function. */
	const CDisasmMips::MX_OP CDisasmMips::m_oFpu1[64] = {
		{ MX_M_ADD_S, MX_F_FD_FS_FT, MX_I_1 }, { MX_M_SUB_S, MX_F_FD_FS_FT, MX_I_1 }, { MX_M_MUL_S, MX_F_FD_FS_FT, MX_I_1 }, { MX_M_DIV_S, MX_F_FD_FS_FT, MX_I_1 },
		oBad, { MX_M_ABS_S, MX_F_FD_FS, MX_I_1 }, { MX_M_MOV_S, MX_F_FD_FS, MX_I_1 }, { MX_M_NEG_S, MX_F_FD_FS, MX_I_1 },
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, { MX_M_CVT_D_S, MX_F_FD_FS, MX_I_1 }, oBad, oBad,
		{ MX_M_CVT_W_S, MX_F_FD_FS, MX_I_1 }, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_C_F_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_UN_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_EQ_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_UEQ_S, MX_F_FS_FT, MX_I_1 },
		{ MX_M_C_OLT_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_ULT_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_OLE_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_ULE_S, MX_F_FS_FT, MX_I_1 },
		{ MX_M_C_SF_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_NGLE_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_SEQ_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_NGL_S, MX_F_FS_FT, MX_I_1 },
		{ MX_M_C_LT_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_NGE_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_LE_S, MX_F_FS_FT, MX_I_1 }, { MX_M_C_NGT_S, MX_F_FS_FT, MX_I_1 },
	};

	/** GTE commands by function. */
	const CDisasmMips::MX_OP CDisasmMips::m_oGte[64] = {
		oBad, { MX_M_RTPS, MX_F_GTE, MX_I_1 }, oBad, oBad,
		oBad, oBad, { MX_M_NCLIP, MX_F_GTE, MX_I_1 }, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_OP, MX_F_GTE, MX_I_1 }, oBad, oBad, oBad,
		{ MX_M_DPCS, MX_F_GTE, MX_I_1 }, { MX_M_INTPL, MX_F_GTE, MX_I_1 }, { MX_M_MVMVA, MX_F_GTE, MX_I_1 }, { MX_M_NCDS, MX_F_GTE, MX_I_1 },
		{ MX_M_CDP, MX_F_GTE, MX_I_1 }, oBad, { MX_M_NCDT, MX_F_GTE, MX_I_1 }, oBad,
		oBad, oBad, oBad, { MX_M_NCCS, MX_F_GTE, MX_I_1 },
		{ MX_M_CC, MX_F_GTE, MX_I_1 }, oBad, { MX_M_NCS, MX_F_GTE, MX_I_1 }, oBad,
		{ MX_M_NCT, MX_F_GTE, MX_I_1 }, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_SQR, MX_F_GTE, MX_I_1 }, { MX_M_DCPL, MX_F_GTE, MX_I_1 }, { MX_M_DPCT, MX_F_GTE, MX_I_1 }, oBad,
		oBad, { MX_M_AVSZ3, MX_F_GTE, MX_I_1 }, { MX_M_AVSZ4, MX_F_GTE, MX_I_1 }, oBad,
		{ MX_M_RTPT, MX_F_GTE, MX_I_1 }, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad,
		oBad, { MX_M_GPF, MX_F_GTE, MX_I_1 }, { MX_M_GPL, MX_F_GTE, MX_I_1 }, { MX_M_NCCT, MX_F_GTE, MX_I_1 },
	};
	CDisasmMips::CDisasmMips( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_MIPS_I ? uint32_t( MX_DA_MIPS_I ) : uint32_t( MX_DA_R5900 ) ) {
	}
	CDisasmMips::~CDisasmMips() {
	}

	// == Functions.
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
	bool CDisasmMips::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, m_ui32Architecture );
		_diInstruction.ui8Level = _ui8Level;
		if ( !_pui8Bytes || _sSize < 4 ) {
			const size_t sCopy = _pui8Bytes ? std::min<size_t>( _sSize, 4 ) : 0;
			if ( sCopy ) { std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, sCopy ); }
			_diInstruction.ui8Size = uint8_t( sCopy );
			_diInstruction.ui64NextAddress = _dcContext.ui64Address + sCopy;
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, 4 );
		_diInstruction.ui8Size = 4;
		_diInstruction.ui8Units = 1;
		_diInstruction.ui8OpcodeBytes = 4;
		_diInstruction.ui64NextAddress = _dcContext.ui64Address + 4;
		const uint32_t ui32Word = Word( _pui8Bytes );
		const MX_OP oOp = Find( ui32Word );
		_diInstruction.ui32Opcode = ui32Word;
		_diInstruction.ui32Mnemonic = oOp.ui16Mnemonic;
		_diInstruction.ui32Form = oOp.ui8Form;
		if ( oOp.ui8Form == MX_F_VU ) { _diInstruction.ui32Form |= uint32_t( CDisasmPs2Vu::MacroOp( ui32Word ).ui8Form ) << 8; }
		if ( oOp.ui16Mnemonic == MX_M_INVALID ) { _diInstruction.ui32Errors |= MX_DER_BAD_OPCODE; }
		if ( _dcContext.ui64Address & 3 ) { _diInstruction.ui32Errors |= MX_DER_MISALIGNED; }
		if ( _ui8Level == MX_DDL_LENGTH || (_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) ) { return _diInstruction.ui32Errors == MX_DER_NONE; }

		if ( (ui32Word & ReservedMask( ui32Word, oOp )) || !MacroDestValid( ui32Word, oOp ) ) {
			_diInstruction.ui32Errors |= MX_DER_RESERVED;
			_diInstruction.ui64Warnings |= MX_DW_RESERVED_BITS;
		}
		AddOperands( ui32Word, oOp, _diInstruction );
		AddSemantics( ui32Word, oOp, _diInstruction );
		if ( (_diInstruction.ui64Groups & MX_DG_PRIVILEGED) ) {
			_diInstruction.ui64Warnings |= MX_DW_PRIVILEGED;
			if ( !(m_ddoOptions.ui32Accept & MX_DAC_PRIVILEGED) ) { _diInstruction.ui32Errors |= MX_DER_NOT_ACCEPTED; }
		}
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Determines whether bytes are padding (NOPs).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext The context.
	 * \param _ui32Align The alignment being filled.
	 * \return Returns the number of bytes of padding, or 0.
	 **/
	size_t CDisasmMips::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const {
		if ( !_pui8Bytes || _sSize < 4 ) { return 0; }
		if ( _ui32Align > 4 && (_dcContext.ui64Address & (_ui32Align - 1)) == 0 ) { return 0; }
		return Word( _pui8Bytes ) == 0 ? 4 : 0;
	}

	/**
	 * Finds the operation of a word.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation (MX_M_INVALID if the word is not an instruction of this instruction set).
	 **/
	CDisasmMips::MX_OP CDisasmMips::Find( uint32_t _ui32Word ) const {
		const uint32_t ui32Op = _ui32Word >> 26;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Sa = (_ui32Word >> 6) & 0x1F;
		const uint32_t ui32Fn = _ui32Word & 0x3F;
		MX_OP oOp;
		switch ( ui32Op ) {
			case 0 : {
				oOp = m_oSpecial[ui32Fn];
				if ( oOp.ui16Mnemonic == MX_M_SYNC && ui32Sa == 0x10 ) { oOp.ui16Mnemonic = MX_M_SYNC_P; }
				break;
			}
			case 1 : {
				oOp = m_oRegimm[ui32Rt];
				break;
			}
			case 16 : {
				oOp = FindCop0( _ui32Word );
				break;
			}
			case 17 : {
				oOp = FindCop1( _ui32Word );
				break;
			}
			case 18 : {
				oOp = FindCop2( _ui32Word );
				break;
			}
			case 28 : {
				switch ( ui32Fn ) {
					case 8 : {
						oOp = m_oMmi0[ui32Sa];
						break;
					}
					case 9 : {
						oOp = m_oMmi2[ui32Sa];
						break;
					}
					case 40 : {
						oOp = m_oMmi1[ui32Sa];
						break;
					}
					case 41 : {
						oOp = m_oMmi3[ui32Sa];
						break;
					}
					case 48 : {
						oOp = ui32Sa <= 4 ? Op( uint16_t( MX_M_PMFHL_LW + ui32Sa ), MX_F_RD, MX_I_EE ) : oBad;
						break;
					}
					case 49 : {
						oOp = ui32Sa == 0 ? Op( MX_M_PMTHL_LW, MX_F_RS, MX_I_EE ) : oBad;
						break;
					}
					default : {
						oOp = m_oMmi[ui32Fn];
						break;
					}
				}
				break;
			}
			default : {
				oOp = m_oPrimary[ui32Op];
				break;
			}
		}
		if ( !(oOp.ui8Isa & (IsR5900() ? MX_I_EE : MX_I_1)) ) { return oBad; }
		return oOp;
	}

	/**
	 * Gets a register.
	 *
	 * \param _ui32Id The MX_REGISTERS (or CDisasmPs2Vu::MX_REGISTERS) ID.
	 * \param _ui32Architecture The instruction set (general registers are 128 bits on the R5900).
	 * \return Returns the register.
	 **/
	MX_DIS_REGISTER CDisasmMips::Register( uint32_t _ui32Id, uint32_t _ui32Architecture ) {
		if ( _ui32Id >= CDisasmPs2Vu::MX_R_VF0 && _ui32Id <= CDisasmPs2Vu::MX_R_PC ) { return CDisasmPs2Vu::Register( _ui32Id ); }
		const bool bEe = _ui32Architecture == MX_DA_R5900;
		MX_DIS_REGISTER drReg;
		drReg.ui32Id = _ui32Id;
		drReg.ui32Parent = _ui32Id;
		drReg.ui16SizeBits = 32;
		if ( _ui32Id < 32 ) {
			drReg.ui16Index = uint16_t( _ui32Id );
			drReg.ui16SizeBits = bEe ? 128 : 32;
			switch ( _ui32Id ) {
				case MX_R_ZERO : { drReg.ui8Class = MX_DRC_ZERO; break; }
				case MX_R_SP : { drReg.ui8Class = MX_DRC_STACK_POINTER; break; }
				case MX_R_FP : { drReg.ui8Class = MX_DRC_FRAME_POINTER; break; }
				case MX_R_RA : { drReg.ui8Class = MX_DRC_LINK; break; }
				default : { drReg.ui8Class = MX_DRC_GENERAL; break; }
			}
			return drReg;
		}
		switch ( _ui32Id ) {
			case MX_R_HI : {}
			case MX_R_LO : {}
			case MX_R_HI1 : {}
			case MX_R_LO1 : {
				drReg.ui16Index = uint16_t( _ui32Id - MX_R_HI );
				drReg.ui16SizeBits = bEe ? 64 : 32;
				drReg.ui8Class = MX_DRC_HI_LO;
				return drReg;
			}
			case MX_R_PC : {
				drReg.ui8Class = MX_DRC_PROGRAM_COUNTER;
				return drReg;
			}
			case MX_R_SA : {
				drReg.ui8Class = MX_DRC_SYSTEM;
				return drReg;
			}
			case MX_R_FACC : {
				drReg.ui8Class = MX_DRC_ACCUMULATOR;
				return drReg;
			}
			default : {}
		}
		if ( _ui32Id >= MX_R_FPR0 && _ui32Id < MX_R_FPR0 + 32 ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_FPR0 );
			drReg.ui8Class = MX_DRC_FPU;
		}
		else if ( _ui32Id >= MX_R_FCR0 && _ui32Id < MX_R_FCR0 + 32 ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_FCR0 );
			drReg.ui8Class = MX_DRC_FPU_CONTROL;
		}
		else if ( _ui32Id >= MX_R_COP0 && _ui32Id < MX_R_COP0 + 32 ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_COP0 );
			drReg.ui8Class = MX_DRC_SYSTEM;
		}
		else if ( _ui32Id >= MX_R_BPC && _ui32Id <= MX_R_DVBM ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_BPC );
			drReg.ui8Class = MX_DRC_DEBUG;
		}
		else if ( _ui32Id >= MX_R_PCCR && _ui32Id <= MX_R_PCR1 ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_PCCR );
			drReg.ui8Class = MX_DRC_SYSTEM;
		}
		else if ( _ui32Id >= MX_R_GTE_DATA && _ui32Id < MX_R_GTE_CONTROL + 32 ) {
			drReg.ui16Index = uint16_t( (_ui32Id - MX_R_GTE_DATA) & 0x1F );
			drReg.ui8Class = MX_DRC_COPROCESSOR;
		}
		else { return MX_DIS_REGISTER(); }
		return drReg;
	}

	/**
	 * Finds a COP0 operation.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation.
	 **/
	CDisasmMips::MX_OP CDisasmMips::FindCop0( uint32_t _ui32Word ) const {
		const uint32_t ui32Rs = (_ui32Word >> 21) & 0x1F;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Rd = (_ui32Word >> 11) & 0x1F;
		const uint32_t ui32Fn = _ui32Word & 0x3F;
		switch ( ui32Rs ) {
			case 0 : {}
			case 4 : {
				const bool bTo = ui32Rs == 4;
				if ( IsR5900() && ui32Rd == 24 ) {
					const uint32_t ui32Low = _ui32Word & 0x7FF;
					if ( ui32Low == 1 || ui32Low > 7 ) { return oBad; }
					static const uint16_t ui16From[8] = { MX_M_MFBPC, MX_M_INVALID, MX_M_MFIAB, MX_M_MFIABM, MX_M_MFDAB, MX_M_MFDABM, MX_M_MFDVB, MX_M_MFDVBM };
					static const uint16_t ui16To[8] = { MX_M_MTBPC, MX_M_INVALID, MX_M_MTIAB, MX_M_MTIABM, MX_M_MTDAB, MX_M_MTDABM, MX_M_MTDVB, MX_M_MTDVBM };
					return Op( bTo ? ui16To[ui32Low] : ui16From[ui32Low], MX_F_RT_DEBUG, MX_I_EE );
				}
				if ( IsR5900() && ui32Rd == 25 ) {
					if ( (_ui32Word & 0x7C0) ) { return oBad; }
					if ( _ui32Word & 1 ) { return Op( bTo ? MX_M_MTPC : MX_M_MFPC, MX_F_RT_PERF, MX_I_EE ); }
					return Op( bTo ? MX_M_MTPS : MX_M_MFPS, MX_F_RT_PERF, MX_I_EE );
				}
				return Op( bTo ? MX_M_MTC0 : MX_M_MFC0, MX_F_RT_CP0 );
			}
			case 8 : {
				switch ( ui32Rt ) {
					case 0 : { return Op( MX_M_BC0F, MX_F_COP_OFF ); }
					case 1 : { return Op( MX_M_BC0T, MX_F_COP_OFF ); }
					case 2 : { return Op( MX_M_BC0FL, MX_F_COP_OFF, MX_I_EE ); }
					case 3 : { return Op( MX_M_BC0TL, MX_F_COP_OFF, MX_I_EE ); }
					default : { return oBad; }
				}
			}
			default : {}
		}
		if ( ui32Rs < 16 ) { return oBad; }
		switch ( ui32Fn ) {
			case 1 : { return Op( MX_M_TLBR, MX_F_NONE ); }
			case 2 : { return Op( MX_M_TLBWI, MX_F_NONE ); }
			case 6 : { return Op( MX_M_TLBWR, MX_F_NONE ); }
			case 8 : { return Op( MX_M_TLBP, MX_F_NONE ); }
			case 16 : { return Op( MX_M_RFE, MX_F_NONE, MX_I_1 ); }
			case 24 : { return Op( MX_M_ERET, MX_F_NONE, MX_I_EE ); }
			case 56 : { return Op( MX_M_EI, MX_F_NONE, MX_I_EE ); }
			case 57 : { return Op( MX_M_DI, MX_F_NONE, MX_I_EE ); }
			default : { return oBad; }
		}
	}

	/**
	 * Finds a COP1 operation.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation.
	 **/
	CDisasmMips::MX_OP CDisasmMips::FindCop1( uint32_t _ui32Word ) const {
		const uint32_t ui32Rs = (_ui32Word >> 21) & 0x1F;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Fn = _ui32Word & 0x3F;
		switch ( ui32Rs ) {
			case 0 : { return Op( MX_M_MFC1, MX_F_RT_FPR ); }
			case 2 : { return Op( MX_M_CFC1, MX_F_RT_FCR ); }
			case 4 : { return Op( MX_M_MTC1, MX_F_RT_FPR ); }
			case 6 : { return Op( MX_M_CTC1, MX_F_RT_FCR ); }
			case 8 : {
				switch ( ui32Rt ) {
					case 0 : { return Op( MX_M_BC1F, MX_F_COP_OFF ); }
					case 1 : { return Op( MX_M_BC1T, MX_F_COP_OFF ); }
					case 2 : { return Op( MX_M_BC1FL, MX_F_COP_OFF, MX_I_EE ); }
					case 3 : { return Op( MX_M_BC1TL, MX_F_COP_OFF, MX_I_EE ); }
					default : { return oBad; }
				}
			}
			case 16 : { return IsR5900() ? m_oFpu5900[ui32Fn] : m_oFpu1[ui32Fn]; }
			case 17 : {
				if ( IsR5900() ) { return oBad; }
				if ( ui32Fn >= 48 ) { return Op( uint16_t( MX_M_C_F_D + (ui32Fn - 48) ), MX_F_FS_FT, MX_I_1 ); }
				switch ( ui32Fn ) {
					case 0 : { return Op( MX_M_ADD_D, MX_F_FD_FS_FT, MX_I_1 ); }
					case 1 : { return Op( MX_M_SUB_D, MX_F_FD_FS_FT, MX_I_1 ); }
					case 2 : { return Op( MX_M_MUL_D, MX_F_FD_FS_FT, MX_I_1 ); }
					case 3 : { return Op( MX_M_DIV_D, MX_F_FD_FS_FT, MX_I_1 ); }
					case 5 : { return Op( MX_M_ABS_D, MX_F_FD_FS, MX_I_1 ); }
					case 6 : { return Op( MX_M_MOV_D, MX_F_FD_FS, MX_I_1 ); }
					case 7 : { return Op( MX_M_NEG_D, MX_F_FD_FS, MX_I_1 ); }
					case 32 : { return Op( MX_M_CVT_S_D, MX_F_FD_FS, MX_I_1 ); }
					case 36 : { return Op( MX_M_CVT_W_D, MX_F_FD_FS, MX_I_1 ); }
					default : { return oBad; }
				}
			}
			case 20 : {
				if ( ui32Fn == 32 ) { return Op( MX_M_CVT_S_W, MX_F_FD_FS ); }
				if ( ui32Fn == 33 ) { return Op( MX_M_CVT_D_W, MX_F_FD_FS, MX_I_1 ); }
				return oBad;
			}
			default : { return oBad; }
		}
	}

	/**
	 * Finds a COP2 operation.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation.
	 **/
	CDisasmMips::MX_OP CDisasmMips::FindCop2( uint32_t _ui32Word ) const {
		const uint32_t ui32Rs = (_ui32Word >> 21) & 0x1F;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		if ( IsR5900() ) {
			switch ( ui32Rs ) {
				case 1 : { return Op( MX_M_QMFC2, MX_F_RT_VF, MX_I_EE ); }
				case 2 : { return Op( MX_M_CFC2, MX_F_RT_VCR, MX_I_EE ); }
				case 5 : { return Op( MX_M_QMTC2, MX_F_RT_VF, MX_I_EE ); }
				case 6 : { return Op( MX_M_CTC2, MX_F_RT_VCR, MX_I_EE ); }
				case 8 : {
					switch ( ui32Rt ) {
						case 0 : { return Op( MX_M_BC2F, MX_F_COP_OFF, MX_I_EE ); }
						case 1 : { return Op( MX_M_BC2T, MX_F_COP_OFF, MX_I_EE ); }
						case 2 : { return Op( MX_M_BC2FL, MX_F_COP_OFF, MX_I_EE ); }
						case 3 : { return Op( MX_M_BC2TL, MX_F_COP_OFF, MX_I_EE ); }
						default : { return oBad; }
					}
				}
				default : {}
			}
			if ( ui32Rs < 16 ) { return oBad; }
			const CDisasmPs2Vu::MX_OP oVu = CDisasmPs2Vu::MacroOp( _ui32Word );
			if ( oVu.ui8Mnemonic == CDisasmPs2Vu::MX_M_INVALID ) { return oBad; }
			return Op( uint16_t( MX_M_VU + oVu.ui8Mnemonic ), MX_F_VU, MX_I_EE );
		}
		switch ( ui32Rs ) {
			case 0 : { return Op( MX_M_MFC2, MX_F_RT_GTED, MX_I_1 ); }
			case 2 : { return Op( MX_M_CFC2, MX_F_RT_GTEC, MX_I_1 ); }
			case 4 : { return Op( MX_M_MTC2, MX_F_RT_GTED, MX_I_1 ); }
			case 6 : { return Op( MX_M_CTC2, MX_F_RT_GTEC, MX_I_1 ); }
			case 8 : {
				if ( ui32Rt == 0 ) { return Op( MX_M_BC2F, MX_F_COP_OFF, MX_I_1 ); }
				if ( ui32Rt == 1 ) { return Op( MX_M_BC2T, MX_F_COP_OFF, MX_I_1 ); }
				return oBad;
			}
			default : {}
		}
		if ( ui32Rs < 16 ) { return oBad; }
		return m_oGte[_ui32Word & 0x3F];
	}

	/**
	 * Gets the bits of a word that must be 0 for an operation.
	 *
	 * \param _ui32Word The word.
	 * \param _oOp The operation.
	 * \return Returns the mask of bits that must be 0.
	 **/
	uint32_t CDisasmMips::ReservedMask( uint32_t _ui32Word, const MX_OP &_oOp ) const {
		constexpr uint32_t ui32Rs = 0x03E00000;
		constexpr uint32_t ui32Rt = 0x001F0000;
		constexpr uint32_t ui32Rd = 0x0000F800;
		constexpr uint32_t ui32Sa = 0x000007C0;
		const uint32_t ui32Op = _ui32Word >> 26;
		const uint16_t ui16M = _oOp.ui16Mnemonic;
		const bool bMmiSub = ui32Op == 28 && ((_ui32Word & 0x3F) == 8 || (_ui32Word & 0x3F) == 9 || (_ui32Word & 0x3F) == 40 ||
			(_ui32Word & 0x3F) == 41 || (_ui32Word & 0x3F) == 48 || (_ui32Word & 0x3F) == 49);
		const uint32_t ui32NoSa = bMmiSub ? 0 : ui32Sa;
		switch ( _oOp.ui8Form ) {
			case MX_F_RD_RS_RT : {}
			case MX_F_RD_RT_RS : { return ui32NoSa; }
			case MX_F_RD_RT_SA : { return ui32Rs; }
			case MX_F_RS_RT : { return ui32Rd | ui32NoSa; }
			case MX_F_MULT : { return IsR5900() ? ui32Sa : (ui32Rd | ui32Sa); }
			case MX_F_RS : { return ui32Rt | ui32Rd | ui32NoSa; }
			case MX_F_RD : { return ui32Rs | ui32Rt | ui32NoSa; }
			case MX_F_RD_RS : { return ui32Rt | ui32NoSa; }
			case MX_F_RD_RT : { return ui32Rs | ui32NoSa; }
			case MX_F_JALR : { return ui32Rt | ui32Sa; }
			case MX_F_RT_UIMM : { return ui32Rs; }
			case MX_F_RS_OFF : { return (ui32Op == 6 || ui32Op == 7 || ui32Op == 22 || ui32Op == 23) ? ui32Rt : 0; }
			case MX_F_NONE : {
				if ( ui16M == MX_M_SYNC ) { return ui32Rs | ui32Rt | ui32Rd | ((_ui32Word & ui32Sa) ? ui32Sa : 0); }
				if ( ui16M == MX_M_SYNC_P ) { return ui32Rs | ui32Rt | ui32Rd; }
				if ( ui32Op == 16 ) { return 0x01FFFFC0; }
				return 0;
			}
			case MX_F_RT_CP0 : {}
			case MX_F_RT_FPR : {}
			case MX_F_RT_FCR : {}
			case MX_F_RT_GTED : {}
			case MX_F_RT_GTEC : { return 0x7FF; }
			case MX_F_RT_VF : {}
			case MX_F_RT_VCR : { return 0x7FE; }
			case MX_F_FD_FS : { return ui32Rt; }
			case MX_F_FD_FT : { return ui32Rd; }
			case MX_F_FS_FT : { return ui32Sa; }
			case MX_F_VU : {
				const CDisasmPs2Vu::MX_OP oVu = CDisasmPs2Vu::MacroOp( _ui32Word );
				switch ( oVu.ui8Form ) {
					case CDisasmPs2Vu::MX_F_U_Q : {}
					case CDisasmPs2Vu::MX_F_U_I : {}
					case CDisasmPs2Vu::MX_F_UA_Q : {}
					case CDisasmPs2Vu::MX_F_UA_I : { return ui32Rt; }
					default : {}
				}
				switch ( ui16M - MX_M_VU ) {
					case CDisasmPs2Vu::MX_M_NOP : {}
					case CDisasmPs2Vu::MX_M_WAITQ : { return 0x01FFF800; }
					case CDisasmPs2Vu::MX_M_SQRT : { return ui32Rd | 0x00600000; }
					case CDisasmPs2Vu::MX_M_RNEXT : {}
					case CDisasmPs2Vu::MX_M_RGET : { return ui32Rd; }
					case CDisasmPs2Vu::MX_M_RINIT : {}
					case CDisasmPs2Vu::MX_M_RXOR : { return ui32Rt | 0x01800000; }
					case CDisasmPs2Vu::MX_M_MTIR : { return 0x01800000; }
					default : {}
				}
				switch ( ui16M - MX_M_VU ) {
					case CDisasmPs2Vu::MX_M_IADD : {}
					case CDisasmPs2Vu::MX_M_ISUB : {}
					case CDisasmPs2Vu::MX_M_IAND : {}
					case CDisasmPs2Vu::MX_M_IOR : { return 0x01E00000 | (1U << 20) | (1U << 15) | (1U << 10); }
					case CDisasmPs2Vu::MX_M_IADDI : { return 0x01E00000 | (1U << 20) | (1U << 15); }
					case CDisasmPs2Vu::MX_M_CALLMS : { return 0x01E00000; }
					case CDisasmPs2Vu::MX_M_CALLMSR : { return 0x01FFFFC0; }
					default : { return 0; }
				}
			}
			default : { return 0; }
		}
	}

	/**
	 * Determines whether the destination mask of a COP2 macro instruction is allowed.
	 *
	 * \param _ui32Word The word.
	 * \param _oOp The operation.
	 * \return Returns false if the destination mask is reserved.
	 **/
	bool CDisasmMips::MacroDestValid( uint32_t _ui32Word, const MX_OP &_oOp ) {
		if ( _oOp.ui8Form != MX_F_VU || _oOp.ui16Mnemonic < MX_M_VU ) { return true; }
		return CDisasmPs2Vu::DestValid( uint8_t( _oOp.ui16Mnemonic - MX_M_VU ), _ui32Word );
	}

	/**
	 * Gets the size, in bits, of the general-register data an operation works on.
	 *
	 * \param _ui16Mnemonic The MX_MNEMONICS value.
	 * \return Returns 32, 64, or 128.
	 **/
	uint32_t CDisasmMips::DataBits( uint16_t _ui16Mnemonic ) const {
		if ( !IsR5900() ) { return 32; }
		if ( In( _ui16Mnemonic, MX_M_PMFHL_LW, MX_M_PEXCW ) || _ui16Mnemonic == MX_M_LQ || _ui16Mnemonic == MX_M_SQ ||
			_ui16Mnemonic == MX_M_QMFC2 || _ui16Mnemonic == MX_M_QMTC2 ) { return 128; }
		switch ( _ui16Mnemonic ) {
			case MX_M_DSLLV : {}
			case MX_M_DSRLV : {}
			case MX_M_DSRAV : {}
			case MX_M_DADD : {}
			case MX_M_DADDU : {}
			case MX_M_DSUB : {}
			case MX_M_DSUBU : {}
			case MX_M_DSLL : {}
			case MX_M_DSRL : {}
			case MX_M_DSRA : {}
			case MX_M_DSLL32 : {}
			case MX_M_DSRL32 : {}
			case MX_M_DSRA32 : {}
			case MX_M_DADDI : {}
			case MX_M_DADDIU : {}
			case MX_M_LDL : {}
			case MX_M_LDR : {}
			case MX_M_LD : {}
			case MX_M_SDL : {}
			case MX_M_SDR : {}
			case MX_M_SD : {}
			case MX_M_LWU : {}
			case MX_M_MOVZ : {}
			case MX_M_MOVN : {}
			case MX_M_MFHI : {}
			case MX_M_MFLO : {}
			case MX_M_MTHI : {}
			case MX_M_MTLO : {}
			case MX_M_MFHI1 : {}
			case MX_M_MFLO1 : {}
			case MX_M_MTHI1 : {}
			case MX_M_MTLO1 : {}
			case MX_M_PLZCW : { return 64; }
			default : { return 32; }
		}
	}

	/**
	 * Adds the operands of an operation.
	 *
	 * \param _ui32Word The word.
	 * \param _oOp The operation.
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmMips::AddOperands( uint32_t _ui32Word, const MX_OP &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const uint32_t ui32Rs = (_ui32Word >> 21) & 0x1F;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Rd = (_ui32Word >> 11) & 0x1F;
		const uint32_t ui32Sa = (_ui32Word >> 6) & 0x1F;
		const uint32_t ui32Imm = _ui32Word & 0xFFFF;
		const int64_t i64Simm = SignExtend( ui32Imm, 16 );
		const uint16_t ui16M = _oOp.ui16Mnemonic;
		const uint32_t ui32Bits = DataBits( ui16M );
		const uint64_t ui64Pc = _diInstruction.ui64Address;
		const uint32_t ui32Arch = m_ui32Architecture;

		auto fAdd = [&]( const MX_DIS_OPERAND &_doOp ) {
			AddOperand( _diInstruction, _doOp );
			if ( _doOp.ui8Kind != MX_DOK_REGISTER || _doOp.rRegister.ui32Id == MX_R_ZERO ) { return; }
			if ( _doOp.ui8Access & MX_DAS_READ ) { AddRead( _diInstruction, _doOp.rRegister ); }
			if ( _doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE) ) { AddWritten( _diInstruction, _doOp.rRegister ); }
		};
		auto fReg = [&]( uint32_t _ui32Id, uint8_t _ui8Access, uint32_t _ui32SizeBits, uint8_t _ui8Kind ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			doOp.rRegister = Register( _ui32Id, ui32Arch );
			doOp.ui8Access = _ui8Access;
			doOp.ui32SizeBits = _ui32SizeBits;
			doOp.ui8DataKind = _ui8Kind;
			if ( _ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE) ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
			if ( _ui32Id == MX_R_ZERO ) { doOp.ui32Flags |= MX_DOF_ZERO; }
			fAdd( doOp );
		};
		auto fGpr = [&]( uint32_t _ui32Index, uint8_t _ui8Access ) { fReg( _ui32Index, _ui8Access, ui32Bits, MX_DDK_INT ); };
		auto fFpr = [&]( uint32_t _ui32Index, uint8_t _ui8Access ) {
			const bool bDouble = (In( ui16M, MX_M_ADD_D, MX_M_CVT_W_D ) && ui16M != MX_M_CVT_D_S && ui16M != MX_M_CVT_D_W) || In( ui16M, MX_M_C_F_D, MX_M_C_NGT_D );
			fReg( MX_R_FPR0 + _ui32Index, _ui8Access, bDouble ? 64 : 32, bDouble ? MX_DDK_FLOAT64 : MX_DDK_FLOAT32 );
		};
		auto fImplicit = [&]( uint32_t _ui32Id, uint8_t _ui8Access ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			doOp.rRegister = Register( _ui32Id, ui32Arch );
			doOp.ui8Access = _ui8Access;
			doOp.ui32SizeBits = doOp.rRegister.ui16SizeBits;
			doOp.ui32Flags = MX_DOF_IMPLICIT;
			if ( _ui8Access & MX_DAS_WRITE ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
			fAdd( doOp );
		};
		auto fImm = [&]( uint64_t _ui64Value, uint8_t _ui8Bytes, bool _bSigned, uint32_t _ui32Flags ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_IMMEDIATE;
			doOp.ui64Value = _ui64Value;
			doOp.ui8ValueBytes = _ui8Bytes;
			doOp.ui32SizeBits = uint32_t( _ui8Bytes ) * 8;
			doOp.ui8Access = MX_DAS_READ;
			doOp.ui8DataKind = _bSigned ? MX_DDK_INT : MX_DDK_UINT;
			doOp.ui32Flags = _ui32Flags;
			if ( _bSigned ) { doOp.ui32Flags |= MX_DOF_SIGNED | MX_DOF_SIGN_EXTENDED; }
			if ( !_ui64Value ) { doOp.ui32Flags |= MX_DOF_ZERO; }
			doOp.ui8EncodedBytes = _ui8Bytes;
			AddOperand( _diInstruction, doOp );
		};
		auto fOption = [&]( uint64_t _ui64Value ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_OPTION;
			doOp.ui64Value = _ui64Value;
			AddOperand( _diInstruction, doOp );
		};
		auto fMem = [&]( uint8_t _ui8Access, uint32_t _ui32SizeBits, uint8_t _ui8Kind, uint32_t _ui32Flags ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.ui8Access = _ui8Access;
			doOp.ui32SizeBits = _ui32SizeBits;
			doOp.ui8DataKind = _ui8Kind;
			doOp.ui32Flags = MX_DOF_INDEXED | _ui32Flags;
			doOp.mMemory.rBase = Register( ui32Rs, ui32Arch );
			doOp.mMemory.i64Displacement = i64Simm;
			doOp.mMemory.ui16AddressBits = 32;
			doOp.mMemory.ui8DisplacementBytes = 2;
			doOp.mMemory.ui32Flags = MX_DMF_BASE | MX_DMF_DISPLACEMENT;
			if ( ui32Rs == MX_R_SP ) { doOp.mMemory.ui32Flags |= MX_DMF_STACK_RELATIVE; }
			if ( ui32Rs == MX_R_ZERO ) {
				doOp.mMemory.ui32Flags = MX_DMF_ABSOLUTE | MX_DMF_DISPLACEMENT | MX_DMF_ADDRESS_KNOWN;
				doOp.mMemory.ui64Address = uint64_t( i64Simm ) & 0xFFFFFFFFULL;
				doOp.ui32Flags = (doOp.ui32Flags & ~uint32_t( MX_DOF_INDEXED )) | MX_DOF_CONSTANT_ADDRESS;
			}
			if ( _ui8Access & MX_DAS_WRITE ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
			if ( ui32Rs == MX_R_SP ) { doOp.ui32Flags |= MX_DOF_STACK; }
			doOp.ui8EncodedBytes = 2;
			AddOperand( _diInstruction, doOp );
			if ( ui32Rs != MX_R_ZERO ) { AddRead( _diInstruction, doOp.mMemory.rBase ); }
			if ( _ui8Access & MX_DAS_WRITE ) {
				_diInstruction.ui32Effects |= MX_DEF_MEMORY_WRITE;
				_diInstruction.ui64Groups |= MX_DG_STORE;
			}
			else if ( _ui8Access & MX_DAS_READ ) {
				_diInstruction.ui32Effects |= MX_DEF_MEMORY_READ;
				_diInstruction.ui64Groups |= MX_DG_LOAD;
			}
			if ( ui32Rs == MX_R_SP && _ui8Access ) { _diInstruction.ui32Effects |= (_ui8Access & MX_DAS_WRITE) ? MX_DEF_STACK_WRITE : MX_DEF_STACK_READ; }
		};
		auto fTarget = [&]( uint64_t _ui64Target, uint32_t _ui32Flags ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_ADDRESS;
			doOp.ui64Value = _ui64Target & 0xFFFFFFFFULL;
			doOp.ui8ValueBytes = 4;
			doOp.ui32SizeBits = 32;
			doOp.ui32Flags = _ui32Flags;
			doOp.ui8DataKind = MX_DDK_CODE_POINTER;
			AddOperand( _diInstruction, doOp );
			AddTarget( _diInstruction, doOp.ui64Value );
			_diInstruction.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
			if ( doOp.ui64Value == (ui64Pc & 0xFFFFFFFFULL) ) { _diInstruction.ui64Warnings |= MX_DW_SELF_BRANCH; }
		};
		auto fMemBits = [&]() -> uint32_t {
			switch ( ui16M ) {
				case MX_M_LB : {}
				case MX_M_LBU : {}
				case MX_M_SB : { return 8; }
				case MX_M_LH : {}
				case MX_M_LHU : {}
				case MX_M_SH : { return 16; }
				case MX_M_LD : {}
				case MX_M_LDL : {}
				case MX_M_LDR : {}
				case MX_M_SD : {}
				case MX_M_SDL : {}
				case MX_M_SDR : { return 64; }
				case MX_M_LQ : {}
				case MX_M_SQ : {}
				case MX_M_LQC2 : {}
				case MX_M_SQC2 : { return 128; }
				default : { return 32; }
			}
		};
		const bool bBranchLink = ui16M == MX_M_JAL || ui16M == MX_M_JALR || ui16M == MX_M_BLTZAL || ui16M == MX_M_BGEZAL || ui16M == MX_M_BLTZALL || ui16M == MX_M_BGEZALL;
		const uint32_t ui32BranchFlags = bBranchLink ? uint32_t( MX_DOF_CALL_TARGET ) : uint32_t( MX_DOF_JUMP_TARGET );
		const uint64_t ui64Rel = uint64_t( int64_t( ui64Pc ) + 4 + i64Simm * 4 );
		const bool bMoveFrom = ui16M == MX_M_MFC0 || ui16M == MX_M_MFC1 || ui16M == MX_M_CFC1 || ui16M == MX_M_QMFC2 || ui16M == MX_M_CFC2 || ui16M == MX_M_MFC2 ||
			In( ui16M, MX_M_MFBPC, MX_M_MFDVBM ) || ui16M == MX_M_MFPS || ui16M == MX_M_MFPC;

		switch ( _oOp.ui8Form ) {
			case MX_F_RD_RS_RT : {
				fGpr( ui32Rd, (ui16M == MX_M_MOVZ || ui16M == MX_M_MOVN) ? uint8_t( MX_DAS_CONDITIONAL_WRITE ) : uint8_t( MX_DAS_WRITE ) );
				fGpr( ui32Rs, MX_DAS_READ );
				fGpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_RD_RT_RS : {
				fGpr( ui32Rd, MX_DAS_WRITE );
				fGpr( ui32Rt, MX_DAS_READ );
				fGpr( ui32Rs, MX_DAS_READ );
				break;
			}
			case MX_F_RD_RT_SA : {
				fGpr( ui32Rd, MX_DAS_WRITE );
				fGpr( ui32Rt, MX_DAS_READ );
				fImm( ui32Sa, 1, false, MX_DOF_SHIFT_COUNT );
				break;
			}
			case MX_F_RS_RT : {
				fGpr( ui32Rs, MX_DAS_READ );
				fGpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_MULT : {
				if ( IsR5900() && ui32Rd ) { fGpr( ui32Rd, MX_DAS_WRITE ); }
				fGpr( ui32Rs, MX_DAS_READ );
				fGpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_RS : {
				fGpr( ui32Rs, MX_DAS_READ );
				break;
			}
			case MX_F_RD : {
				fGpr( ui32Rd, MX_DAS_WRITE );
				break;
			}
			case MX_F_RD_RS : {
				fGpr( ui32Rd, MX_DAS_WRITE );
				fGpr( ui32Rs, MX_DAS_READ );
				break;
			}
			case MX_F_RD_RT : {
				fGpr( ui32Rd, MX_DAS_WRITE );
				fGpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_JALR : {
				if ( ui32Rd != MX_R_RA ) { fGpr( ui32Rd, MX_DAS_WRITE ); }
				fGpr( ui32Rs, MX_DAS_READ );
				if ( ui32Rd == MX_R_RA ) { fImplicit( MX_R_RA, MX_DAS_WRITE ); }
				break;
			}
			case MX_F_RT_RS_SIMM : {
				fGpr( ui32Rt, MX_DAS_WRITE );
				fGpr( ui32Rs, MX_DAS_READ );
				fImm( uint64_t( i64Simm ), 2, true, 0 );
				break;
			}
			case MX_F_RT_RS_UIMM : {
				fGpr( ui32Rt, MX_DAS_WRITE );
				fGpr( ui32Rs, MX_DAS_READ );
				fImm( ui32Imm, 2, false, 0 );
				break;
			}
			case MX_F_RT_UIMM : {
				fGpr( ui32Rt, MX_DAS_WRITE );
				fImm( ui32Imm, 2, false, 0 );
				break;
			}
			case MX_F_RS_RT_OFF : {
				fGpr( ui32Rs, MX_DAS_READ );
				fGpr( ui32Rt, MX_DAS_READ );
				fTarget( ui64Rel, ui32BranchFlags | MX_DOF_SIGNED );
				break;
			}
			case MX_F_RS_OFF : {
				fGpr( ui32Rs, MX_DAS_READ );
				fTarget( ui64Rel, ui32BranchFlags | MX_DOF_SIGNED );
				if ( bBranchLink ) { fImplicit( MX_R_RA, MX_DAS_WRITE ); }
				break;
			}
			case MX_F_RS_SIMM : {
				fGpr( ui32Rs, MX_DAS_READ );
				fImm( uint64_t( i64Simm ), 2, true, 0 );
				break;
			}
			case MX_F_RS_UIMM : {
				fGpr( ui32Rs, MX_DAS_READ );
				fImm( ui32Imm, 2, false, 0 );
				break;
			}
			case MX_F_TARGET : {
				fTarget( (((ui64Pc + 4) & 0xF0000000ULL) | (uint64_t( _ui32Word & 0x3FFFFFF ) << 2)), ui32BranchFlags );
				if ( ui16M == MX_M_JAL ) { fImplicit( MX_R_RA, MX_DAS_WRITE ); }
				break;
			}
			case MX_F_LOAD : {
				const bool bMerge = ui16M == MX_M_LWL || ui16M == MX_M_LWR || ui16M == MX_M_LDL || ui16M == MX_M_LDR;
				fGpr( ui32Rt, bMerge ? uint8_t( MX_DAS_READ_WRITE ) : uint8_t( MX_DAS_WRITE ) );
				fMem( MX_DAS_READ, fMemBits(), MX_DDK_UINT, 0 );
				break;
			}
			case MX_F_STORE : {
				fGpr( ui32Rt, MX_DAS_READ );
				fMem( MX_DAS_WRITE, fMemBits(), MX_DDK_UINT, 0 );
				break;
			}
			case MX_F_FLOAD : {
				fReg( MX_R_FPR0 + ui32Rt, MX_DAS_WRITE, 32, MX_DDK_FLOAT32 );
				fMem( MX_DAS_READ, 32, MX_DDK_FLOAT32, 0 );
				break;
			}
			case MX_F_FSTORE : {
				fReg( MX_R_FPR0 + ui32Rt, MX_DAS_READ, 32, MX_DDK_FLOAT32 );
				fMem( MX_DAS_WRITE, 32, MX_DDK_FLOAT32, 0 );
				break;
			}
			case MX_F_VLOAD : {
				fReg( CDisasmPs2Vu::MX_R_VF0 + ui32Rt, MX_DAS_WRITE, 128, MX_DDK_FLOAT32 );
				fMem( MX_DAS_READ, 128, MX_DDK_FLOAT32, 0 );
				break;
			}
			case MX_F_VSTORE : {
				fReg( CDisasmPs2Vu::MX_R_VF0 + ui32Rt, MX_DAS_READ, 128, MX_DDK_FLOAT32 );
				fMem( MX_DAS_WRITE, 128, MX_DDK_FLOAT32, 0 );
				break;
			}
			case MX_F_GLOAD : {
				fReg( MX_R_GTE_DATA + ui32Rt, MX_DAS_WRITE, 32, MX_DDK_UINT );
				fMem( MX_DAS_READ, 32, MX_DDK_UINT, 0 );
				break;
			}
			case MX_F_GSTORE : {
				fReg( MX_R_GTE_DATA + ui32Rt, MX_DAS_READ, 32, MX_DDK_UINT );
				fMem( MX_DAS_WRITE, 32, MX_DDK_UINT, 0 );
				break;
			}
			case MX_F_CACHE : {}
			case MX_F_PREF : {
				fOption( ui32Rt );
				fMem( MX_DAS_NONE, 0, MX_DDK_UNKNOWN, MX_DOF_ADDRESS_ONLY );
				break;
			}
			case MX_F_CODE : {
				if ( ui16M == MX_M_SYSCALL ) {
					const uint32_t ui32Code = (_ui32Word >> 6) & 0xFFFFF;
					if ( ui32Code ) { fImm( ui32Code, 3, false, 0 ); }
				}
				else {
					const uint32_t ui32Code1 = (_ui32Word >> 16) & 0x3FF;
					const uint32_t ui32Code2 = (_ui32Word >> 6) & 0x3FF;
					if ( ui32Code1 || ui32Code2 ) { fImm( ui32Code1, 2, false, 0 ); }
					if ( ui32Code2 ) { fImm( ui32Code2, 2, false, 0 ); }
				}
				break;
			}
			case MX_F_TRAP : {
				fGpr( ui32Rs, MX_DAS_READ );
				fGpr( ui32Rt, MX_DAS_READ );
				const uint32_t ui32Code = (_ui32Word >> 6) & 0x3FF;
				if ( ui32Code ) { fImm( ui32Code, 2, false, 0 ); }
				break;
			}
			case MX_F_RT_CP0 : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( MX_R_COP0 + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_UINT );
				break;
			}
			case MX_F_RT_DEBUG : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				static const uint32_t ui32Regs[8] = { MX_R_BPC, MX_R_BPC, MX_R_IAB, MX_R_IABM, MX_R_DAB, MX_R_DABM, MX_R_DVB, MX_R_DVBM };
				fImplicit( ui32Regs[_ui32Word & 7], bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE );
				break;
			}
			case MX_F_RT_PERF : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				const uint32_t ui32Counter = (_ui32Word >> 1) & 0x1F;
				fImm( ui32Counter, 1, false, 0 );
				const bool bPc = ui16M == MX_M_MFPC || ui16M == MX_M_MTPC;
				fImplicit( bPc ? (ui32Counter ? uint32_t( MX_R_PCR1 ) : uint32_t( MX_R_PCR0 )) : uint32_t( MX_R_PCCR ), bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE );
				break;
			}
			case MX_F_COP_OFF : {
				fTarget( ui64Rel, MX_DOF_JUMP_TARGET | MX_DOF_SIGNED );
				break;
			}
			case MX_F_RT_FPR : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( MX_R_FPR0 + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_FLOAT32 );
				break;
			}
			case MX_F_RT_FCR : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( MX_R_FCR0 + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_UINT );
				break;
			}
			case MX_F_FD_FS_FT : {
				fFpr( ui32Sa, MX_DAS_WRITE );
				fFpr( ui32Rd, MX_DAS_READ );
				fFpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_FD_FS : {
				fFpr( ui32Sa, MX_DAS_WRITE );
				fFpr( ui32Rd, MX_DAS_READ );
				break;
			}
			case MX_F_FD_FT : {
				fFpr( ui32Sa, MX_DAS_WRITE );
				fFpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_FS_FT : {
				fFpr( ui32Rd, MX_DAS_READ );
				fFpr( ui32Rt, MX_DAS_READ );
				break;
			}
			case MX_F_RT_VF : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 128, MX_DDK_UINT );
				fReg( CDisasmPs2Vu::MX_R_VF0 + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 128, MX_DDK_FLOAT32 );
				break;
			}
			case MX_F_RT_VCR : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( CDisasmPs2Vu::MX_R_VI0 + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_UINT );
				break;
			}
			case MX_F_RT_GTED : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( MX_R_GTE_DATA + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_UINT );
				break;
			}
			case MX_F_RT_GTEC : {
				fReg( ui32Rt, bMoveFrom ? MX_DAS_WRITE : MX_DAS_READ, 32, MX_DDK_UINT );
				fReg( MX_R_GTE_CONTROL + ui32Rd, bMoveFrom ? MX_DAS_READ : MX_DAS_WRITE, 32, MX_DDK_UINT );
				break;
			}
			case MX_F_GTE : {
				fOption( _ui32Word & 0x1FFFFFF );
				break;
			}
			case MX_F_VU : {
				CDisasmPs2Vu::AddOperation( _ui32Word, CDisasmPs2Vu::MacroOp( _ui32Word ), ui64Pc, true, _diInstruction );
				break;
			}
			default : {}
		}
		_diInstruction.ui8ExplicitOperands = 0;
		for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
			if ( !(_diInstruction.oOperands[I].ui32Flags & MX_DOF_IMPLICIT) ) { _diInstruction.ui8ExplicitOperands = uint8_t( I + 1 ); }
		}
	}

	/**
	 * Adds the groups, flow, and implicit registers of an operation.
	 *
	 * \param _ui32Word The word.
	 * \param _oOp The operation.
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmMips::AddSemantics( uint32_t _ui32Word, const MX_OP &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const uint32_t ui32Rs = (_ui32Word >> 21) & 0x1F;
		const uint32_t ui32Rt = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Rd = (_ui32Word >> 11) & 0x1F;
		const uint16_t ui16M = _oOp.ui16Mnemonic;
		const uint32_t ui32Arch = m_ui32Architecture;
		auto fRead = [&]( uint32_t _ui32Id ) { AddRead( _diInstruction, Register( _ui32Id, ui32Arch ) ); };
		auto fWrite = [&]( uint32_t _ui32Id ) { AddWritten( _diInstruction, Register( _ui32Id, ui32Arch ) ); };
		auto fFlow = [&]( uint8_t _ui8Flow, uint8_t _ui8Condition, uint32_t _ui32Flags ) {
			_diInstruction.ui8Flow = _ui8Flow;
			_diInstruction.ui8Condition = _ui8Condition;
			_diInstruction.ui32FlowFlags |= _ui32Flags | MX_DFF_DELAYED;
			_diInstruction.ui8DelaySlots = 1;
			_diInstruction.ui64Groups |= MX_DG_BRANCH;
			if ( _ui8Condition != MX_DC_ALWAYS ) { _diInstruction.ui64Groups |= MX_DG_CONDITIONAL; }
		};
		auto fHiLo = [&]( bool _bPipe1, bool _bRead, bool _bWrite ) {
			const uint32_t ui32Hi = _bPipe1 ? MX_R_HI1 : MX_R_HI;
			const uint32_t ui32Lo = _bPipe1 ? MX_R_LO1 : MX_R_LO;
			if ( _bRead ) {
				fRead( ui32Hi );
				fRead( ui32Lo );
			}
			if ( _bWrite ) {
				fWrite( ui32Hi );
				fWrite( ui32Lo );
			}
		};
		const bool bLikely = ui16M == MX_M_BEQL || ui16M == MX_M_BNEL || ui16M == MX_M_BLEZL || ui16M == MX_M_BGTZL || ui16M == MX_M_BLTZL || ui16M == MX_M_BGEZL ||
			ui16M == MX_M_BLTZALL || ui16M == MX_M_BGEZALL || ui16M == MX_M_BC0FL || ui16M == MX_M_BC0TL || ui16M == MX_M_BC1FL || ui16M == MX_M_BC1TL ||
			ui16M == MX_M_BC2FL || ui16M == MX_M_BC2TL;
		const uint32_t ui32Cond = MX_DFF_RELATIVE | MX_DFF_FALLS_THROUGH | (bLikely ? uint32_t( MX_DFF_ANNULLED ) : uint32_t( 0 ));

		if ( _oOp.ui8Form == MX_F_VU ) { return; }
		if ( In( ui16M, MX_M_PMFHL_LW, MX_M_PEXCW ) || ui16M == MX_M_PLZCW ) {
			_diInstruction.ui64Groups |= MX_DG_VECTOR | MX_DG_VECTOR_INTEGER;
		}
		switch ( ui16M ) {
			case MX_M_SLL : {
				_diInstruction.ui64Groups |= (_ui32Word == 0) ? uint64_t( MX_DG_NOP ) : uint64_t( MX_DG_SHIFT );
				if ( _ui32Word == 0 ) { _diInstruction.ui64Warnings |= MX_DW_FILLER; }
				break;
			}
			case MX_M_SRL : {}
			case MX_M_SRA : {}
			case MX_M_SLLV : {}
			case MX_M_SRLV : {}
			case MX_M_SRAV : {}
			case MX_M_DSLLV : {}
			case MX_M_DSRLV : {}
			case MX_M_DSRAV : {}
			case MX_M_DSLL : {}
			case MX_M_DSRL : {}
			case MX_M_DSRA : {}
			case MX_M_DSLL32 : {}
			case MX_M_DSRL32 : {}
			case MX_M_DSRA32 : {}
			case MX_M_PSLLH : {}
			case MX_M_PSRLH : {}
			case MX_M_PSRAH : {}
			case MX_M_PSLLW : {}
			case MX_M_PSRLW : {}
			case MX_M_PSRAW : {}
			case MX_M_PSLLVW : {}
			case MX_M_PSRLVW : {}
			case MX_M_PSRAVW : {
				_diInstruction.ui64Groups |= MX_DG_SHIFT;
				break;
			}
			case MX_M_QFSRV : {
				_diInstruction.ui64Groups |= MX_DG_SHIFT;
				fRead( MX_R_SA );
				break;
			}
			case MX_M_JR : {
				if ( ui32Rs == MX_R_RA ) { fFlow( MX_DFL_RETURN, MX_DC_ALWAYS, MX_DFF_INDIRECT ); }
				else {
					fFlow( MX_DFL_JUMP, MX_DC_ALWAYS, MX_DFF_INDIRECT );
					_diInstruction.ui64Warnings |= MX_DW_UNKNOWN_TARGET;
				}
				break;
			}
			case MX_M_JALR : {
				fFlow( MX_DFL_CALL, MX_DC_ALWAYS, MX_DFF_INDIRECT | MX_DFF_LINK | MX_DFF_FALLS_THROUGH );
				_diInstruction.ui64Warnings |= MX_DW_UNKNOWN_TARGET;
				break;
			}
			case MX_M_J : {
				fFlow( MX_DFL_JUMP, MX_DC_ALWAYS, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_M_JAL : {
				fFlow( MX_DFL_CALL, MX_DC_ALWAYS, MX_DFF_ABSOLUTE | MX_DFF_LINK | MX_DFF_FALLS_THROUGH );
				break;
			}
			case MX_M_BEQ : {}
			case MX_M_BEQL : {
				if ( ui32Rs == ui32Rt ) { fFlow( MX_DFL_JUMP, MX_DC_ALWAYS, MX_DFF_RELATIVE | (bLikely ? uint32_t( MX_DFF_ANNULLED ) : uint32_t( 0 )) ); }
				else { fFlow( MX_DFL_JUMP_COND, MX_DC_REG_EQ, ui32Cond ); }
				break;
			}
			case MX_M_BNE : {}
			case MX_M_BNEL : {
				fFlow( MX_DFL_JUMP_COND, ui32Rs == ui32Rt ? uint8_t( MX_DC_NEVER ) : uint8_t( MX_DC_REG_NE ), ui32Cond );
				break;
			}
			case MX_M_BLEZ : {}
			case MX_M_BLEZL : {
				if ( ui32Rs == MX_R_ZERO ) { fFlow( MX_DFL_JUMP, MX_DC_ALWAYS, MX_DFF_RELATIVE | (bLikely ? uint32_t( MX_DFF_ANNULLED ) : uint32_t( 0 )) ); }
				else { fFlow( MX_DFL_JUMP_COND, MX_DC_REG_LEZ, ui32Cond ); }
				break;
			}
			case MX_M_BGEZ : {}
			case MX_M_BGEZL : {
				if ( ui32Rs == MX_R_ZERO ) { fFlow( MX_DFL_JUMP, MX_DC_ALWAYS, MX_DFF_RELATIVE | (bLikely ? uint32_t( MX_DFF_ANNULLED ) : uint32_t( 0 )) ); }
				else { fFlow( MX_DFL_JUMP_COND, MX_DC_REG_GEZ, ui32Cond ); }
				break;
			}
			case MX_M_BGTZ : {}
			case MX_M_BGTZL : {
				fFlow( MX_DFL_JUMP_COND, ui32Rs == MX_R_ZERO ? uint8_t( MX_DC_NEVER ) : uint8_t( MX_DC_REG_GTZ ), ui32Cond );
				break;
			}
			case MX_M_BLTZ : {}
			case MX_M_BLTZL : {
				fFlow( MX_DFL_JUMP_COND, ui32Rs == MX_R_ZERO ? uint8_t( MX_DC_NEVER ) : uint8_t( MX_DC_REG_LTZ ), ui32Cond );
				break;
			}
			case MX_M_BGEZAL : {}
			case MX_M_BGEZALL : {
				if ( ui32Rs == MX_R_ZERO ) { fFlow( MX_DFL_CALL, MX_DC_ALWAYS, MX_DFF_RELATIVE | MX_DFF_LINK | MX_DFF_FALLS_THROUGH ); }
				else { fFlow( MX_DFL_CALL_COND, MX_DC_REG_GEZ, ui32Cond | MX_DFF_LINK ); }
				break;
			}
			case MX_M_BLTZAL : {}
			case MX_M_BLTZALL : {
				fFlow( MX_DFL_CALL_COND, ui32Rs == MX_R_ZERO ? uint8_t( MX_DC_NEVER ) : uint8_t( MX_DC_REG_LTZ ), ui32Cond | MX_DFF_LINK );
				break;
			}
			case MX_M_BC1F : {}
			case MX_M_BC1FL : {
				fFlow( MX_DFL_JUMP_COND, MX_DC_FP_FALSE, ui32Cond );
				fRead( MX_R_FCR31 );
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_M_BC1T : {}
			case MX_M_BC1TL : {
				fFlow( MX_DFL_JUMP_COND, MX_DC_FP_TRUE, ui32Cond );
				fRead( MX_R_FCR31 );
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_M_BC0F : {}
			case MX_M_BC0T : {}
			case MX_M_BC0FL : {}
			case MX_M_BC0TL : {}
			case MX_M_BC2F : {}
			case MX_M_BC2T : {}
			case MX_M_BC2FL : {}
			case MX_M_BC2TL : {
				fFlow( MX_DFL_JUMP_COND, MX_DC_COPROCESSOR, ui32Cond );
				_diInstruction.ui8RawCondition = uint8_t( ui32Rt & 1 );
				_diInstruction.ui64Groups |= MX_DG_COPROCESSOR;
				break;
			}
			case MX_M_SYSCALL : {
				_diInstruction.ui8Flow = MX_DFL_INTERRUPT;
				_diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH | MX_DFF_PRIVILEGE_CHANGE;
				_diInstruction.ui64Groups |= MX_DG_INTERRUPT;
				if ( IsR5900() ) { fRead( MX_R_V1 ); }
				break;
			}
			case MX_M_BREAK : {
				_diInstruction.ui8Flow = MX_DFL_INTERRUPT;
				_diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
				_diInstruction.ui64Groups |= MX_DG_INTERRUPT | MX_DG_DEBUG;
				break;
			}
			case MX_M_TGE : {}
			case MX_M_TGEU : {}
			case MX_M_TLT : {}
			case MX_M_TLTU : {}
			case MX_M_TEQ : {}
			case MX_M_TNE : {}
			case MX_M_TGEI : {}
			case MX_M_TGEIU : {}
			case MX_M_TLTI : {}
			case MX_M_TLTIU : {}
			case MX_M_TEQI : {}
			case MX_M_TNEI : {
				_diInstruction.ui8Flow = MX_DFL_INTERRUPT_COND;
				_diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
				_diInstruction.ui64Groups |= MX_DG_INTERRUPT | MX_DG_COMPARE | MX_DG_CONDITIONAL;
				_diInstruction.ui32Effects |= MX_DEF_MAY_FAULT;
				break;
			}
			case MX_M_SYNC : {}
			case MX_M_SYNC_P : {
				_diInstruction.ui64Groups |= MX_DG_BARRIER;
				_diInstruction.ui32Effects |= MX_DEF_SERIALIZING;
				break;
			}
			case MX_M_MFHI : {}
			case MX_M_MFLO : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fRead( ui16M == MX_M_MFHI ? MX_R_HI : MX_R_LO );
				break;
			}
			case MX_M_MFHI1 : {}
			case MX_M_MFLO1 : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fRead( ui16M == MX_M_MFHI1 ? MX_R_HI1 : MX_R_LO1 );
				break;
			}
			case MX_M_MTHI : {}
			case MX_M_MTLO : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fWrite( ui16M == MX_M_MTHI ? MX_R_HI : MX_R_LO );
				break;
			}
			case MX_M_MTHI1 : {}
			case MX_M_MTLO1 : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fWrite( ui16M == MX_M_MTHI1 ? MX_R_HI1 : MX_R_LO1 );
				break;
			}
			case MX_M_PMFHI : {}
			case MX_M_PMFLO : {}
			case MX_M_PMFHL_LW : {}
			case MX_M_PMFHL_UW : {}
			case MX_M_PMFHL_SLW : {}
			case MX_M_PMFHL_LH : {}
			case MX_M_PMFHL_SH : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fHiLo( false, true, false );
				fHiLo( true, true, false );
				break;
			}
			case MX_M_PMTHI : {}
			case MX_M_PMTLO : {}
			case MX_M_PMTHL_LW : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fHiLo( false, false, true );
				fHiLo( true, false, true );
				break;
			}
			case MX_M_MFSA : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fRead( MX_R_SA );
				break;
			}
			case MX_M_MTSA : {}
			case MX_M_MTSAB : {}
			case MX_M_MTSAH : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				fWrite( MX_R_SA );
				break;
			}
			case MX_M_MULT : {}
			case MX_M_MULTU : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY;
				fHiLo( false, false, true );
				break;
			}
			case MX_M_MULT1 : {}
			case MX_M_MULTU1 : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY;
				fHiLo( true, false, true );
				break;
			}
			case MX_M_MADD : {}
			case MX_M_MADDU : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE;
				fHiLo( false, true, true );
				break;
			}
			case MX_M_MADD1 : {}
			case MX_M_MADDU1 : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE;
				fHiLo( true, true, true );
				break;
			}
			case MX_M_DIV : {}
			case MX_M_DIVU : {
				_diInstruction.ui64Groups |= MX_DG_DIVIDE;
				fHiLo( false, false, true );
				break;
			}
			case MX_M_DIV1 : {}
			case MX_M_DIVU1 : {
				_diInstruction.ui64Groups |= MX_DG_DIVIDE;
				fHiLo( true, false, true );
				break;
			}
			case MX_M_PMULTW : {}
			case MX_M_PMULTUW : {}
			case MX_M_PMULTH : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY;
				fHiLo( false, false, true );
				fHiLo( true, false, true );
				break;
			}
			case MX_M_PMADDW : {}
			case MX_M_PMADDUW : {}
			case MX_M_PMSUBW : {}
			case MX_M_PMADDH : {}
			case MX_M_PHMADH : {}
			case MX_M_PMSUBH : {}
			case MX_M_PHMSBH : {
				_diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE;
				const bool bAcc = ui16M != MX_M_PHMADH && ui16M != MX_M_PHMSBH;
				fHiLo( false, bAcc, true );
				fHiLo( true, bAcc, true );
				break;
			}
			case MX_M_PDIVW : {}
			case MX_M_PDIVUW : {}
			case MX_M_PDIVBW : {
				_diInstruction.ui64Groups |= MX_DG_DIVIDE;
				fHiLo( false, false, true );
				fHiLo( true, false, true );
				break;
			}
			case MX_M_ADD : {}
			case MX_M_SUB : {}
			case MX_M_ADDI : {}
			case MX_M_DADD : {}
			case MX_M_DSUB : {}
			case MX_M_DADDI : {
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC;
				_diInstruction.ui32Effects |= MX_DEF_MAY_FAULT;
				break;
			}
			case MX_M_ADDU : {}
			case MX_M_SUBU : {}
			case MX_M_ADDIU : {}
			case MX_M_DADDU : {}
			case MX_M_DSUBU : {}
			case MX_M_DADDIU : {
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC;
				if ( (ui16M == MX_M_ADDIU || ui16M == MX_M_DADDIU) && ui32Rs == MX_R_SP && ui32Rt == MX_R_SP ) {
					_diInstruction.bStackKnown = true;
					_diInstruction.i64StackChange = SignExtend( _ui32Word & 0xFFFF, 16 );
				}
				break;
			}
			case MX_M_AND : {}
			case MX_M_OR : {}
			case MX_M_XOR : {}
			case MX_M_NOR : {}
			case MX_M_ANDI : {}
			case MX_M_ORI : {}
			case MX_M_XORI : {}
			case MX_M_PAND : {}
			case MX_M_POR : {}
			case MX_M_PXOR : {}
			case MX_M_PNOR : {
				_diInstruction.ui64Groups |= MX_DG_LOGIC;
				if ( (ui16M == MX_M_XOR || ui16M == MX_M_PXOR) && ui32Rs == ui32Rt ) { _diInstruction.ui32Effects |= MX_DEF_DEPENDENCY_BREAKING | MX_DEF_CLEARS_REGISTERS; }
				break;
			}
			case MX_M_LUI : {
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_M_SLT : {}
			case MX_M_SLTU : {}
			case MX_M_SLTI : {}
			case MX_M_SLTIU : {}
			case MX_M_PCGTW : {}
			case MX_M_PCGTH : {}
			case MX_M_PCGTB : {}
			case MX_M_PCEQW : {}
			case MX_M_PCEQH : {}
			case MX_M_PCEQB : {}
			case MX_M_PMAXW : {}
			case MX_M_PMAXH : {}
			case MX_M_PMINW : {}
			case MX_M_PMINH : {
				_diInstruction.ui64Groups |= MX_DG_COMPARE;
				break;
			}
			case MX_M_MOVZ : {}
			case MX_M_MOVN : {
				_diInstruction.ui64Groups |= MX_DG_MOVE | MX_DG_CONDITIONAL;
				break;
			}
			case MX_M_PADDSW : {}
			case MX_M_PSUBSW : {}
			case MX_M_PADDSH : {}
			case MX_M_PSUBSH : {}
			case MX_M_PADDSB : {}
			case MX_M_PSUBSB : {}
			case MX_M_PADDUW : {}
			case MX_M_PSUBUW : {}
			case MX_M_PADDUH : {}
			case MX_M_PSUBUH : {}
			case MX_M_PADDUB : {}
			case MX_M_PSUBUB : {
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC | MX_DG_SATURATING;
				break;
			}
			case MX_M_PADDW : {}
			case MX_M_PSUBW : {}
			case MX_M_PADDH : {}
			case MX_M_PSUBH : {}
			case MX_M_PADDB : {}
			case MX_M_PSUBB : {}
			case MX_M_PABSW : {}
			case MX_M_PABSH : {}
			case MX_M_PADSBH : {
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC;
				break;
			}
			case MX_M_PLZCW : {
				_diInstruction.ui64Groups |= MX_DG_BIT;
				break;
			}
			case MX_M_CACHE : {
				_diInstruction.ui64Groups |= MX_DG_CACHE | MX_DG_PRIVILEGED;
				_diInstruction.ui32Effects |= MX_DEF_CACHE;
				break;
			}
			case MX_M_PREF : {
				_diInstruction.ui64Groups |= MX_DG_PREFETCH;
				break;
			}
			case MX_M_ERET : {
				_diInstruction.ui8Flow = MX_DFL_RETURN_INTERRUPT;
				_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_PRIVILEGE_CHANGE;
				_diInstruction.ui64Groups |= MX_DG_BRANCH | MX_DG_SYSTEM | MX_DG_PRIVILEGED;
				_diInstruction.ui32Effects |= MX_DEF_PRIVILEGE_CHANGE;
				break;
			}
			case MX_M_EI : {}
			case MX_M_DI : {
				_diInstruction.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED;
				_diInstruction.ui32Effects |= ui16M == MX_M_EI ? MX_DEF_INTERRUPTS_ON : MX_DEF_INTERRUPTS_OFF;
				_diInstruction.ui64Warnings |= MX_DW_INTERRUPTS;
				fRead( MX_R_COP0 + 12 );
				fWrite( MX_R_COP0 + 12 );
				break;
			}
			case MX_M_RFE : {
				_diInstruction.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED;
				_diInstruction.ui32Effects |= MX_DEF_PRIVILEGE_CHANGE;
				fRead( MX_R_COP0 + 12 );
				fWrite( MX_R_COP0 + 12 );
				break;
			}
			case MX_M_TLBR : {}
			case MX_M_TLBWI : {}
			case MX_M_TLBWR : {}
			case MX_M_TLBP : {
				_diInstruction.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED | MX_DG_CACHE;
				_diInstruction.ui32Effects |= MX_DEF_CACHE;
				break;
			}
			case MX_M_MFC0 : {}
			case MX_M_MTC0 : {}
			case MX_M_MFBPC : {}
			case MX_M_MFIAB : {}
			case MX_M_MFIABM : {}
			case MX_M_MFDAB : {}
			case MX_M_MFDABM : {}
			case MX_M_MFDVB : {}
			case MX_M_MFDVBM : {}
			case MX_M_MTBPC : {}
			case MX_M_MTIAB : {}
			case MX_M_MTIABM : {}
			case MX_M_MTDAB : {}
			case MX_M_MTDABM : {}
			case MX_M_MTDVB : {}
			case MX_M_MTDVBM : {}
			case MX_M_MFPS : {}
			case MX_M_MFPC : {}
			case MX_M_MTPS : {}
			case MX_M_MTPC : {
				_diInstruction.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED | MX_DG_MOVE;
				if ( ui16M == MX_M_MTC0 && ui32Rd == 12 ) { _diInstruction.ui64Warnings |= MX_DW_INTERRUPTS; }
				break;
			}
			case MX_M_MFC1 : {}
			case MX_M_MTC1 : {}
			case MX_M_CFC1 : {}
			case MX_M_CTC1 : {
				_diInstruction.ui64Groups |= MX_DG_FPU | MX_DG_MOVE;
				break;
			}
			case MX_M_LWC1 : {}
			case MX_M_SWC1 : {
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_M_QMFC2 : {}
			case MX_M_QMTC2 : {}
			case MX_M_CFC2 : {}
			case MX_M_CTC2 : {}
			case MX_M_MFC2 : {}
			case MX_M_MTC2 : {
				_diInstruction.ui64Groups |= MX_DG_COPROCESSOR | MX_DG_MOVE | (IsR5900() ? uint64_t( MX_DG_VECTOR ) : uint64_t( 0 ));
				break;
			}
			case MX_M_LQC2 : {}
			case MX_M_SQC2 : {}
			case MX_M_LWC2 : {}
			case MX_M_SWC2 : {
				_diInstruction.ui64Groups |= MX_DG_COPROCESSOR | (IsR5900() ? uint64_t( MX_DG_VECTOR ) : uint64_t( 0 ));
				break;
			}
			default : {
				if ( _oOp.ui8Form == MX_F_GTE ) {
					_diInstruction.ui64Groups |= MX_DG_COPROCESSOR | MX_DG_VECTOR | MX_DG_GRAPHICS;
				}
				else if ( In( ui16M, MX_M_ADD_S, MX_M_CVT_S_W ) || In( ui16M, MX_M_ADD_D, MX_M_C_NGT_D ) ) {
					_diInstruction.ui64Groups |= MX_DG_FPU;
					if ( In( ui16M, MX_M_C_F_S, MX_M_C_NGT_D ) ) {
						_diInstruction.ui64Groups |= MX_DG_COMPARE;
						fWrite( MX_R_FCR31 );
					}
					else if ( ui16M == MX_M_CVT_W_S || ui16M == MX_M_CVT_S_W || In( ui16M, MX_M_CVT_S_D, MX_M_CVT_W_D ) ) { _diInstruction.ui64Groups |= MX_DG_CONVERT; }
					else if ( ui16M == MX_M_MOV_S || ui16M == MX_M_MOV_D ) { _diInstruction.ui64Groups |= MX_DG_MOVE; }
					else if ( ui16M == MX_M_MUL_S || ui16M == MX_M_MULA_S || ui16M == MX_M_MUL_D ) { _diInstruction.ui64Groups |= MX_DG_MULTIPLY; }
					else if ( ui16M == MX_M_DIV_S || ui16M == MX_M_DIV_D || ui16M == MX_M_RSQRT_S ) { _diInstruction.ui64Groups |= MX_DG_DIVIDE; }
					else if ( In( ui16M, MX_M_MADD_S, MX_M_MSUBA_S ) ) { _diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE; }
					else if ( ui16M == MX_M_MAX_S || ui16M == MX_M_MIN_S ) { _diInstruction.ui64Groups |= MX_DG_COMPARE; }
					else { _diInstruction.ui64Groups |= MX_DG_ARITHMETIC; }
					switch ( ui16M ) {
						case MX_M_MADD_S : {}
						case MX_M_MSUB_S : {
							fRead( MX_R_FACC );
							break;
						}
						case MX_M_MADDA_S : {}
						case MX_M_MSUBA_S : {
							fRead( MX_R_FACC );
							fWrite( MX_R_FACC );
							break;
						}
						case MX_M_ADDA_S : {}
						case MX_M_SUBA_S : {}
						case MX_M_MULA_S : {
							fWrite( MX_R_FACC );
							break;
						}
						default : {}
					}
				}
				else if ( _diInstruction.ui64Groups & MX_DG_VECTOR ) { _diInstruction.ui64Groups |= MX_DG_MOVE; }
				break;
			}
		}
	}

}	// namespace mx
