#include "MXDisasmPs2Vu.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/** Shorthand for table entries. */
		using MX_OP = CDisasmPs2Vu::MX_OP;

		/** An invalid entry. */
		constexpr MX_OP												oBad = { CDisasmPs2Vu::MX_M_INVALID, CDisasmPs2Vu::MX_F_NONE };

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
		 * Determines whether an operation writes the MAC and status flags.
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \return Returns true if the flags are updated.
		 **/
		inline bool													UpdatesMac( uint8_t _ui8Mnemonic ) {
			return (_ui8Mnemonic >= CDisasmPs2Vu::MX_M_ADD && _ui8Mnemonic <= CDisasmPs2Vu::MX_M_MSUB) ||
				(_ui8Mnemonic >= CDisasmPs2Vu::MX_M_MUL && _ui8Mnemonic <= CDisasmPs2Vu::MX_M_OPMULA);
		}

	}	// namespace

	// == Members.
	/** Upper operations by function (0-47). */
	const CDisasmPs2Vu::MX_OP CDisasmPs2Vu::m_oUpper[48] = {
		{ MX_M_ADD, MX_F_U_BC }, { MX_M_ADD, MX_F_U_BC }, { MX_M_ADD, MX_F_U_BC }, { MX_M_ADD, MX_F_U_BC },
		{ MX_M_SUB, MX_F_U_BC }, { MX_M_SUB, MX_F_U_BC }, { MX_M_SUB, MX_F_U_BC }, { MX_M_SUB, MX_F_U_BC },
		{ MX_M_MADD, MX_F_U_BC }, { MX_M_MADD, MX_F_U_BC }, { MX_M_MADD, MX_F_U_BC }, { MX_M_MADD, MX_F_U_BC },
		{ MX_M_MSUB, MX_F_U_BC }, { MX_M_MSUB, MX_F_U_BC }, { MX_M_MSUB, MX_F_U_BC }, { MX_M_MSUB, MX_F_U_BC },
		{ MX_M_MAX, MX_F_U_BC }, { MX_M_MAX, MX_F_U_BC }, { MX_M_MAX, MX_F_U_BC }, { MX_M_MAX, MX_F_U_BC },
		{ MX_M_MINI, MX_F_U_BC }, { MX_M_MINI, MX_F_U_BC }, { MX_M_MINI, MX_F_U_BC }, { MX_M_MINI, MX_F_U_BC },
		{ MX_M_MUL, MX_F_U_BC }, { MX_M_MUL, MX_F_U_BC }, { MX_M_MUL, MX_F_U_BC }, { MX_M_MUL, MX_F_U_BC },
		{ MX_M_MUL, MX_F_U_Q }, { MX_M_MAX, MX_F_U_I }, { MX_M_MUL, MX_F_U_I }, { MX_M_MINI, MX_F_U_I },
		{ MX_M_ADD, MX_F_U_Q }, { MX_M_MADD, MX_F_U_Q }, { MX_M_ADD, MX_F_U_I }, { MX_M_MADD, MX_F_U_I },
		{ MX_M_SUB, MX_F_U_Q }, { MX_M_MSUB, MX_F_U_Q }, { MX_M_SUB, MX_F_U_I }, { MX_M_MSUB, MX_F_U_I },
		{ MX_M_ADD, MX_F_U_REG }, { MX_M_MADD, MX_F_U_REG }, { MX_M_MUL, MX_F_U_REG }, { MX_M_MAX, MX_F_U_REG },
		{ MX_M_SUB, MX_F_U_REG }, { MX_M_MSUB, MX_F_U_REG }, { MX_M_OPMSUB, MX_F_U_REG }, { MX_M_MINI, MX_F_U_REG },
	};

	/** Upper operations of functions 60-63 by (fd << 2) | (function & 3), 0-47. */
	const CDisasmPs2Vu::MX_OP CDisasmPs2Vu::m_oUpperSpecial[48] = {
		{ MX_M_ADDA, MX_F_UA_BC }, { MX_M_ADDA, MX_F_UA_BC }, { MX_M_ADDA, MX_F_UA_BC }, { MX_M_ADDA, MX_F_UA_BC },
		{ MX_M_SUBA, MX_F_UA_BC }, { MX_M_SUBA, MX_F_UA_BC }, { MX_M_SUBA, MX_F_UA_BC }, { MX_M_SUBA, MX_F_UA_BC },
		{ MX_M_MADDA, MX_F_UA_BC }, { MX_M_MADDA, MX_F_UA_BC }, { MX_M_MADDA, MX_F_UA_BC }, { MX_M_MADDA, MX_F_UA_BC },
		{ MX_M_MSUBA, MX_F_UA_BC }, { MX_M_MSUBA, MX_F_UA_BC }, { MX_M_MSUBA, MX_F_UA_BC }, { MX_M_MSUBA, MX_F_UA_BC },
		{ MX_M_ITOF0, MX_F_U_FT_FS }, { MX_M_ITOF4, MX_F_U_FT_FS }, { MX_M_ITOF12, MX_F_U_FT_FS }, { MX_M_ITOF15, MX_F_U_FT_FS },
		{ MX_M_FTOI0, MX_F_U_FT_FS }, { MX_M_FTOI4, MX_F_U_FT_FS }, { MX_M_FTOI12, MX_F_U_FT_FS }, { MX_M_FTOI15, MX_F_U_FT_FS },
		{ MX_M_MULA, MX_F_UA_BC }, { MX_M_MULA, MX_F_UA_BC }, { MX_M_MULA, MX_F_UA_BC }, { MX_M_MULA, MX_F_UA_BC },
		{ MX_M_MULA, MX_F_UA_Q }, { MX_M_ABS, MX_F_U_FT_FS }, { MX_M_MULA, MX_F_UA_I }, { MX_M_CLIP, MX_F_U_CLIP },
		{ MX_M_ADDA, MX_F_UA_Q }, { MX_M_MADDA, MX_F_UA_Q }, { MX_M_ADDA, MX_F_UA_I }, { MX_M_MADDA, MX_F_UA_I },
		{ MX_M_SUBA, MX_F_UA_Q }, { MX_M_MSUBA, MX_F_UA_Q }, { MX_M_SUBA, MX_F_UA_I }, { MX_M_MSUBA, MX_F_UA_I },
		{ MX_M_ADDA, MX_F_UA_REG }, { MX_M_MADDA, MX_F_UA_REG }, { MX_M_MULA, MX_F_UA_REG }, oBad,
		{ MX_M_SUBA, MX_F_UA_REG }, { MX_M_MSUBA, MX_F_UA_REG }, { MX_M_OPMULA, MX_F_UA_REG }, { MX_M_NOP, MX_F_NONE },
	};

	/** Lower operations by bits 31-25. */
	const CDisasmPs2Vu::MX_OP CDisasmPs2Vu::m_oLower[128] = {
		{ MX_M_LQ, MX_F_L_LQ }, { MX_M_SQ, MX_F_L_SQ }, oBad, oBad,
		{ MX_M_ILW, MX_F_L_ILW }, { MX_M_ISW, MX_F_L_ILW }, oBad, oBad,
		{ MX_M_IADDIU, MX_F_L_IMM15 }, { MX_M_ISUBIU, MX_F_L_IMM15 }, oBad, oBad,
		oBad, oBad, oBad, oBad,
		{ MX_M_FCEQ, MX_F_L_FC24 }, { MX_M_FCSET, MX_F_L_IMM24 }, { MX_M_FCAND, MX_F_L_FC24 }, { MX_M_FCOR, MX_F_L_FC24 },
		{ MX_M_FSEQ, MX_F_L_FS12 }, { MX_M_FSSET, MX_F_L_IMM12 }, { MX_M_FSAND, MX_F_L_FS12 }, { MX_M_FSOR, MX_F_L_FS12 },
		{ MX_M_FMEQ, MX_F_L_FM }, oBad, { MX_M_FMAND, MX_F_L_FM }, { MX_M_FMOR, MX_F_L_FM },
		{ MX_M_FCGET, MX_F_L_IT }, oBad, oBad, oBad,
		{ MX_M_B, MX_F_L_B }, { MX_M_BAL, MX_F_L_BAL }, oBad, oBad,
		{ MX_M_JR, MX_F_L_JR }, { MX_M_JALR, MX_F_L_JALR }, oBad, oBad,
		{ MX_M_IBEQ, MX_F_L_IB2 }, { MX_M_IBNE, MX_F_L_IB2 }, oBad, oBad,
		{ MX_M_IBLTZ, MX_F_L_IB1 }, { MX_M_IBGTZ, MX_F_L_IB1 }, { MX_M_IBLEZ, MX_F_L_IB1 }, { MX_M_IBGEZ, MX_F_L_IB1 },
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
	};

	/** Lower operations of functions 60-63 by (fd << 2) | (function & 3). */
	const CDisasmPs2Vu::MX_OP CDisasmPs2Vu::m_oLowerSpecial[128] = {
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		{ MX_M_MOVE, MX_F_L_MOVE }, { MX_M_MR32, MX_F_L_MOVE }, oBad, oBad,
		{ MX_M_LQI, MX_F_L_LQI }, { MX_M_SQI, MX_F_L_SQI }, { MX_M_LQD, MX_F_L_LQD }, { MX_M_SQD, MX_F_L_SQD },
		{ MX_M_DIV, MX_F_L_DIV }, { MX_M_SQRT, MX_F_L_SQRT }, { MX_M_RSQRT, MX_F_L_DIV }, { MX_M_WAITQ, MX_F_NONE },
		{ MX_M_MTIR, MX_F_L_MTIR }, { MX_M_MFIR, MX_F_L_MFIR }, { MX_M_ILWR, MX_F_L_ILWR }, { MX_M_ISWR, MX_F_L_ILWR },
		{ MX_M_RNEXT, MX_F_L_RGET }, { MX_M_RGET, MX_F_L_RGET }, { MX_M_RINIT, MX_F_L_RINIT }, { MX_M_RXOR, MX_F_L_RINIT },
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad, oBad,
		{ MX_M_MFP, MX_F_L_MFP }, oBad, oBad, oBad,
		{ MX_M_XTOP, MX_F_L_IT }, { MX_M_XITOP, MX_F_L_IT }, oBad, oBad,
		{ MX_M_XGKICK, MX_F_L_IS }, oBad, oBad, oBad,
		{ MX_M_ESADD, MX_F_L_EFU_V }, { MX_M_ERSADD, MX_F_L_EFU_V }, { MX_M_ELENG, MX_F_L_EFU_V }, { MX_M_ERLENG, MX_F_L_EFU_V },
		{ MX_M_EATANXY, MX_F_L_EFU_V }, { MX_M_EATANXZ, MX_F_L_EFU_V }, { MX_M_ESUM, MX_F_L_EFU_V }, oBad,
		{ MX_M_ESQRT, MX_F_L_EFU_S }, { MX_M_ERSQRT, MX_F_L_EFU_S }, { MX_M_ERCPR, MX_F_L_EFU_S }, { MX_M_WAITP, MX_F_NONE },
		{ MX_M_ESIN, MX_F_L_EFU_S }, { MX_M_EATAN, MX_F_L_EFU_S }, { MX_M_EEXP, MX_F_L_EFU_S }, oBad,
	};

	CDisasmPs2Vu::CDisasmPs2Vu() {
	}
	CDisasmPs2Vu::~CDisasmPs2Vu() {
	}

	// == Functions.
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
	bool CDisasmPs2Vu::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, MX_DA_PS2_VU );
		_diInstruction.ui8Level = _ui8Level;
		if ( !_pui8Bytes || _sSize < 8 ) {
			const size_t sCopy = _pui8Bytes ? std::min<size_t>( _sSize, 8 ) : 0;
			if ( sCopy ) { std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, sCopy ); }
			_diInstruction.ui8Size = uint8_t( sCopy );
			_diInstruction.ui64NextAddress = _dcContext.ui64Address + sCopy;
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, 8 );
		_diInstruction.ui8Size = 8;
		_diInstruction.ui8Units = 1;
		_diInstruction.ui64NextAddress = _dcContext.ui64Address + 8;
		_diInstruction.ui8OpcodeBytes = 8;
		_diInstruction.ui8BundleSlots = 2;
		const uint32_t ui32Lower = Word( _pui8Bytes );
		const uint32_t ui32Upper = Word( _pui8Bytes + 4 );
		const MX_OP oUp = UpperOp( ui32Upper );
		MX_OP oLow;
		if ( ui32Upper & MX_U_I ) {
			oLow.ui8Mnemonic = MX_M_LOI;
			oLow.ui8Form = MX_F_L_LOI;
		}
		else { oLow = LowerOp( ui32Lower ); }
		_diInstruction.ui32Opcode = ui32Upper;
		_diInstruction.ui32Mnemonic = oUp.ui8Mnemonic;
		if ( oUp.ui8Mnemonic == MX_M_INVALID || oLow.ui8Mnemonic == MX_M_INVALID ) { _diInstruction.ui32Errors |= MX_DER_BAD_OPCODE; }
		if ( _dcContext.ui64Address & 7 ) { _diInstruction.ui32Errors |= MX_DER_MISALIGNED; }
		if ( !(_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) && (!DestValid( oUp.ui8Mnemonic, ui32Upper ) || (!(ui32Upper & MX_U_I) && !DestValid( oLow.ui8Mnemonic, ui32Lower ))) ) {
			_diInstruction.ui32Errors |= MX_DER_RESERVED;
			_diInstruction.ui64Warnings |= MX_DW_RESERVED_BITS;
		}
		if ( _ui8Level == MX_DDL_LENGTH || (_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) ) {
			_diInstruction.ui32Form = uint32_t( oUp.ui8Form ) | (uint32_t( oLow.ui8Form ) << 8) | (uint32_t( oLow.ui8Mnemonic ) << 24);
			return _diInstruction.ui32Errors == MX_DER_NONE;
		}
		AddOperation( ui32Upper, oUp, _dcContext.ui64Address, false, _diInstruction );
		const uint32_t ui32UpperOps = _diInstruction.ui8OperandCount;
		const uint8_t ui8UpperFlow = _diInstruction.ui8Flow;
		AddOperation( ui32Lower, oLow, _dcContext.ui64Address, false, _diInstruction );
		if ( ui8UpperFlow != MX_DFL_NONE && _diInstruction.ui8Flow == MX_DFL_NONE ) { _diInstruction.ui8Flow = ui8UpperFlow; }
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;
		_diInstruction.ui32Form = uint32_t( oUp.ui8Form ) | (uint32_t( oLow.ui8Form ) << 8) | (ui32UpperOps << 16) | (uint32_t( oLow.ui8Mnemonic ) << 24);

		if ( (ui32Upper & MX_U_E) && _diInstruction.ui8Flow == MX_DFL_NONE ) {
			_diInstruction.ui8Flow = MX_DFL_RETURN;
			_diInstruction.ui8DelaySlots = 1;
			_diInstruction.ui32FlowFlags |= MX_DFF_DELAYED;
			_diInstruction.ui64Groups |= MX_DG_BRANCH;
		}
		if ( oUp.ui8Mnemonic == MX_M_NOP && oLow.ui8Mnemonic == MX_M_MOVE && !Dest( ui32Lower ) && !(ui32Upper & (MX_U_E | MX_U_D | MX_U_T)) ) {
			_diInstruction.ui64Groups = MX_DG_NOP;
		}
		if ( ui32Upper & (MX_U_D | MX_U_T) ) { _diInstruction.ui64Groups |= MX_DG_DEBUG; }
		if ( _diInstruction.ui8Flow != MX_DFL_NONE && _diInstruction.ui8TargetCount && _diInstruction.ui64Targets[0] == _dcContext.ui64Address ) {
			_diInstruction.ui64Warnings |= MX_DW_SELF_BRANCH;
		}
		if ( _diInstruction.ui8Flow != MX_DFL_NONE ) { _diInstruction.ui8DelaySlots = 1; }
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Determines whether bytes are padding (NOP pairs).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext The context.
	 * \param _ui32Align The alignment being filled.
	 * \return Returns the number of bytes of padding, or 0.
	 **/
	size_t CDisasmPs2Vu::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const {
		if ( !_pui8Bytes || _sSize < 8 ) { return 0; }
		if ( _ui32Align > 8 && (_dcContext.ui64Address & (_ui32Align - 1)) == 0 ) { return 0; }
		return (Word( _pui8Bytes ) == MX_E_LOWER_NOP && Word( _pui8Bytes + 4 ) == MX_E_UPPER_NOP) ? 8 : 0;
	}

	/**
	 * Finds the upper operation of a word (also the operations of COP2 macro instructions below 48 and their special forms).
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation (MX_M_INVALID if there is none).
	 **/
	CDisasmPs2Vu::MX_OP CDisasmPs2Vu::UpperOp( uint32_t _ui32Word ) {
		const uint32_t ui32Func = _ui32Word & 0x3F;
		if ( ui32Func < 48 ) { return m_oUpper[ui32Func]; }
		if ( ui32Func >= 60 ) {
			const uint32_t ui32Idx = ((_ui32Word >> 4) & 0x7C) | (ui32Func & 3);
			if ( ui32Idx < 48 ) { return m_oUpperSpecial[ui32Idx]; }
		}
		return oBad;
	}

	/**
	 * Finds the lower operation of a micro-mode word.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation (MX_M_INVALID if there is none).
	 **/
	CDisasmPs2Vu::MX_OP CDisasmPs2Vu::LowerOp( uint32_t _ui32Word ) {
		const uint32_t ui32Top = _ui32Word >> 25;
		if ( ui32Top != 0x40 ) { return m_oLower[ui32Top & 0x7F]; }
		const uint32_t ui32Func = _ui32Word & 0x3F;
		switch ( ui32Func ) {
			case 0x30 : { return { MX_M_IADD, MX_F_L_REG3 }; }
			case 0x31 : { return { MX_M_ISUB, MX_F_L_REG3 }; }
			case 0x32 : { return { MX_M_IADDI, MX_F_L_IMM5 }; }
			case 0x34 : { return { MX_M_IAND, MX_F_L_REG3 }; }
			case 0x35 : { return { MX_M_IOR, MX_F_L_REG3 }; }
			case 0x3C : {}
			case 0x3D : {}
			case 0x3E : {}
			case 0x3F : {
				const uint32_t ui32Idx = ((_ui32Word >> 4) & 0x7C) | (ui32Func & 3);
				return m_oLowerSpecial[ui32Idx & 0x7F];
			}
			default : { return oBad; }
		}
	}

	/**
	 * Finds the operation of the low 25 bits of a COP2 macro instruction (bit 25 set).
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation (MX_M_INVALID if there is none).
	 **/
	CDisasmPs2Vu::MX_OP CDisasmPs2Vu::MacroOp( uint32_t _ui32Word ) {
		const uint32_t ui32Func = _ui32Word & 0x3F;
		if ( ui32Func < 48 ) { return m_oUpper[ui32Func]; }
		switch ( ui32Func ) {
			case 48 : { return { MX_M_IADD, MX_F_L_REG3 }; }
			case 49 : { return { MX_M_ISUB, MX_F_L_REG3 }; }
			case 50 : { return { MX_M_IADDI, MX_F_L_IMM5 }; }
			case 52 : { return { MX_M_IAND, MX_F_L_REG3 }; }
			case 53 : { return { MX_M_IOR, MX_F_L_REG3 }; }
			case 56 : { return { MX_M_CALLMS, MX_F_L_CALLMS }; }
			case 57 : { return { MX_M_CALLMSR, MX_F_L_CALLMSR }; }
			case 60 : {}
			case 61 : {}
			case 62 : {}
			case 63 : {
				const uint32_t ui32Idx = ((_ui32Word >> 4) & 0x7C) | (ui32Func & 3);
				if ( ui32Idx < 48 ) { return m_oUpperSpecial[ui32Idx]; }
				if ( ui32Idx < 68 ) { return m_oLowerSpecial[ui32Idx]; }
				return oBad;
			}
			default : { return oBad; }
		}
	}

	/**
	 * Determines whether an operation has a destination mask (a .xyzw suffix).
	 *
	 * \param _ui8Mnemonic The MX_MNEMONICS value.
	 * \return Returns true if the operation has a destination mask.
	 **/
	bool CDisasmPs2Vu::HasDest( uint8_t _ui8Mnemonic ) {
		if ( IsUpper( _ui8Mnemonic ) ) { return _ui8Mnemonic != MX_M_NOP; }
		switch ( _ui8Mnemonic ) {
			case MX_M_LQ : {}
			case MX_M_SQ : {}
			case MX_M_ILW : {}
			case MX_M_ISW : {}
			case MX_M_MOVE : {}
			case MX_M_MR32 : {}
			case MX_M_LQI : {}
			case MX_M_SQI : {}
			case MX_M_LQD : {}
			case MX_M_SQD : {}
			case MX_M_MFIR : {}
			case MX_M_ILWR : {}
			case MX_M_ISWR : {}
			case MX_M_RNEXT : {}
			case MX_M_RGET : {}
			case MX_M_MFP : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Determines whether the destination mask of an operation is allowed (OPMULA, OPMSUB, and CLIP write exactly x, y, and z;
	 *	ILW, ISW, ILWR, and ISWR select exactly one field).
	 *
	 * \param _ui8Mnemonic The MX_MNEMONICS value.
	 * \param _ui32Word The word.
	 * \return Returns false if the mask is reserved.
	 **/
	bool CDisasmPs2Vu::DestValid( uint8_t _ui8Mnemonic, uint32_t _ui32Word ) {
		const uint8_t ui8Dest = Dest( _ui32Word );
		switch ( _ui8Mnemonic ) {
			case MX_M_OPMULA : {}
			case MX_M_OPMSUB : {}
			case MX_M_CLIP : { return ui8Dest == 0xE; }
			case MX_M_ILW : {}
			case MX_M_ISW : {}
			case MX_M_ILWR : {}
			case MX_M_ISWR : { return ui8Dest == 1 || ui8Dest == 2 || ui8Dest == 4 || ui8Dest == 8; }
			default : { return true; }
		}
	}

	/**
	 * Adds the operands, registers, groups, and flow of an operation to an instruction.
	 *
	 * \param _ui32Word The word holding the operation.
	 * \param _oOp The operation.
	 * \param _ui64Address The address of the instruction (for branches).
	 * \param _bMacro True for a COP2 macro instruction (VU0 run from the Emotion Engine).
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmPs2Vu::AddOperation( uint32_t _ui32Word, const MX_OP &_oOp, uint64_t _ui64Address, bool _bMacro, MX_DIS_INSTRUCTION &_diInstruction ) {
		const uint32_t ui32Ft = (_ui32Word >> 16) & 0x1F;
		const uint32_t ui32Fs = (_ui32Word >> 11) & 0x1F;
		const uint32_t ui32Fd = (_ui32Word >> 6) & 0x1F;
		const uint32_t ui32It = ui32Ft & 0xF;
		const uint32_t ui32Is = ui32Fs & 0xF;
		const uint32_t ui32Id = ui32Fd & 0xF;
		const int16_t i16Bc = int16_t( _ui32Word & 3 );
		const int16_t i16Fsf = int16_t( (_ui32Word >> 21) & 3 );
		const int16_t i16Ftf = int16_t( (_ui32Word >> 23) & 3 );
		const int64_t i64Imm11 = SignExtend( _ui32Word & 0x7FF, 11 );
		const uint8_t ui8M = _oOp.ui8Mnemonic;
		auto fVi = [&]( uint32_t _ui32Index, uint8_t _ui8Access ) { Add( _diInstruction, RegOperand( MX_R_VI0 + _ui32Index, _ui8Access ) ); };
		auto fVf = [&]( uint32_t _ui32Index, uint8_t _ui8Access, int16_t _i16Lane ) { Add( _diInstruction, VfOperand( _ui32Index, _ui8Access, _i16Lane ) ); };
		auto fReg = [&]( uint32_t _ui32IdReg, uint8_t _ui8Access ) { Add( _diInstruction, RegOperand( _ui32IdReg, _ui8Access ) ); };
		auto fImm = [&]( uint64_t _ui64Value, uint8_t _ui8Bytes, bool _bSigned ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_IMMEDIATE;
			doOp.ui64Value = _ui64Value;
			doOp.ui8ValueBytes = _ui8Bytes;
			doOp.ui32SizeBits = uint32_t( _ui8Bytes ) * 8;
			doOp.ui8Access = MX_DAS_READ;
			doOp.ui8DataKind = _bSigned ? MX_DDK_INT : MX_DDK_UINT;
			if ( _bSigned ) { doOp.ui32Flags |= MX_DOF_SIGNED | MX_DOF_SIGN_EXTENDED; }
			if ( !_ui64Value ) { doOp.ui32Flags |= MX_DOF_ZERO; }
			AddOperand( _diInstruction, doOp );
		};
		auto fMem = [&]( uint32_t _ui32Base, int64_t _i64Disp, uint8_t _ui8Access, uint32_t _ui32Bits, uint32_t _ui32Flags ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.ui8Access = _ui8Access;
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = _ui32Bits == 128 ? uint8_t( MX_DDK_FLOAT32 ) : uint8_t( MX_DDK_UINT );
			if ( _ui32Bits == 128 ) {
				doOp.ui32ElementBits = 32;
				doOp.ui16Elements = 4;
			}
			doOp.mMemory.rBase = Register( MX_R_VI0 + _ui32Base );
			doOp.mMemory.i64Displacement = _i64Disp;
			doOp.mMemory.ui16AddressBits = 16;
			doOp.mMemory.ui8DisplacementBytes = (_ui32Flags & MX_DMF_DISPLACEMENT) ? 2 : 0;
			doOp.mMemory.ui32Flags = MX_DMF_BASE | _ui32Flags;
			doOp.mMemory.ui8Increment = (_ui32Flags & (MX_DMF_POST_INCREMENT | MX_DMF_PRE_DECREMENT)) ? 1 : 0;
			doOp.ui32Flags |= MX_DOF_INDEXED;
			if ( _ui8Access & MX_DAS_WRITE ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
			AddOperand( _diInstruction, doOp );
			AddRead( _diInstruction, doOp.mMemory.rBase );
			if ( _ui32Flags & (MX_DMF_POST_INCREMENT | MX_DMF_PRE_DECREMENT) ) { AddWritten( _diInstruction, doOp.mMemory.rBase ); }
			_diInstruction.ui32Effects |= (_ui8Access & MX_DAS_WRITE) ? uint32_t( MX_DEF_MEMORY_WRITE ) : uint32_t( MX_DEF_MEMORY_READ );
			_diInstruction.ui64Groups |= (_ui8Access & MX_DAS_WRITE) ? uint64_t( MX_DG_STORE ) : uint64_t( MX_DG_LOAD );
		};
		auto fBranch = [&]( uint8_t _ui8Flow, uint8_t _ui8Condition ) {
			uint64_t ui64Target = uint64_t( int64_t( _ui64Address ) + 8 + i64Imm11 * 8 );
			if ( _ui64Address < 0x4000 ) { ui64Target &= 0x3FFF; }
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_ADDRESS;
			doOp.ui64Value = ui64Target;
			doOp.ui8ValueBytes = 2;
			doOp.ui32SizeBits = 16;
			doOp.ui32Flags = (_ui8Flow == MX_DFL_CALL ? MX_DOF_CALL_TARGET : MX_DOF_JUMP_TARGET) | MX_DOF_SIGNED;
			doOp.ui8DataKind = MX_DDK_CODE_POINTER;
			AddOperand( _diInstruction, doOp );
			AddTarget( _diInstruction, ui64Target );
			_diInstruction.ui8Flow = _ui8Flow;
			_diInstruction.ui8Condition = _ui8Condition;
			_diInstruction.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_DELAYED | MX_DFF_TARGET_KNOWN;
			if ( _ui8Flow != MX_DFL_JUMP ) { _diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH; }
			_diInstruction.ui64Groups |= MX_DG_BRANCH;
			_diInstruction.ui8DelaySlots = 1;
		};

		const bool bUpper = IsUpper( ui8M );
		if ( bUpper ) {
			_diInstruction.ui64Groups |= MX_DG_VECTOR | MX_DG_VECTOR_FLOAT;
			if ( _bMacro ) { _diInstruction.ui64Groups |= MX_DG_COPROCESSOR; }
			switch ( ui8M ) {
				case MX_M_MADD : {}
				case MX_M_MSUB : {}
				case MX_M_MADDA : {}
				case MX_M_MSUBA : {
					_diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE;
					AddRead( _diInstruction, Register( MX_R_ACC ) );
					break;
				}
				case MX_M_OPMSUB : {
					_diInstruction.ui64Groups |= MX_DG_MULTIPLY_ACCUMULATE;
					AddRead( _diInstruction, Register( MX_R_ACC ) );
					break;
				}
				case MX_M_MUL : {}
				case MX_M_MULA : {}
				case MX_M_OPMULA : { _diInstruction.ui64Groups |= MX_DG_MULTIPLY; break; }
				case MX_M_MAX : {}
				case MX_M_MINI : {}
				case MX_M_CLIP : { _diInstruction.ui64Groups |= MX_DG_COMPARE; break; }
				case MX_M_NOP : {
					_diInstruction.ui64Groups &= ~uint64_t( MX_DG_VECTOR | MX_DG_VECTOR_FLOAT );
					if ( _bMacro ) { _diInstruction.ui64Groups |= MX_DG_NOP; }
					break;
				}
				case MX_M_ITOF0 : {}
				case MX_M_ITOF4 : {}
				case MX_M_ITOF12 : {}
				case MX_M_ITOF15 : {}
				case MX_M_FTOI0 : {}
				case MX_M_FTOI4 : {}
				case MX_M_FTOI12 : {}
				case MX_M_FTOI15 : { _diInstruction.ui64Groups |= MX_DG_CONVERT; break; }
				default : { _diInstruction.ui64Groups |= MX_DG_ARITHMETIC; break; }
			}
			if ( UpdatesMac( ui8M ) ) {
				AddWritten( _diInstruction, Register( MX_R_MAC ) );
				AddWritten( _diInstruction, Register( MX_R_STATUS ) );
			}
		}

		switch ( _oOp.ui8Form ) {
			case MX_F_U_BC : {
				fVf( ui32Fd, MX_DAS_WRITE, -1 );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fVf( ui32Ft, MX_DAS_READ, i16Bc );
				break;
			}
			case MX_F_U_Q : {}
			case MX_F_U_I : {
				fVf( ui32Fd, MX_DAS_WRITE, -1 );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fReg( _oOp.ui8Form == MX_F_U_Q ? MX_R_Q : MX_R_I, MX_DAS_READ );
				break;
			}
			case MX_F_U_REG : {
				fVf( ui32Fd, MX_DAS_WRITE, -1 );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fVf( ui32Ft, MX_DAS_READ, -1 );
				break;
			}
			case MX_F_UA_BC : {
				fReg( MX_R_ACC, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fVf( ui32Ft, MX_DAS_READ, i16Bc );
				break;
			}
			case MX_F_UA_Q : {}
			case MX_F_UA_I : {
				fReg( MX_R_ACC, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fReg( _oOp.ui8Form == MX_F_UA_Q ? MX_R_Q : MX_R_I, MX_DAS_READ );
				break;
			}
			case MX_F_UA_REG : {
				fReg( MX_R_ACC, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fVf( ui32Ft, MX_DAS_READ, -1 );
				break;
			}
			case MX_F_U_FT_FS : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				break;
			}
			case MX_F_U_CLIP : {
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fVf( ui32Ft, MX_DAS_READ, 3 );
				AddRead( _diInstruction, Register( MX_R_CLIP ) );
				AddWritten( _diInstruction, Register( MX_R_CLIP ) );
				break;
			}
			case MX_F_L_LQ : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fMem( ui32Is, i64Imm11, MX_DAS_READ, 128, MX_DMF_DISPLACEMENT );
				break;
			}
			case MX_F_L_SQ : {
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fMem( ui32It, i64Imm11, MX_DAS_WRITE, 128, MX_DMF_DISPLACEMENT );
				break;
			}
			case MX_F_L_ILW : {
				const bool bStore = ui8M == MX_M_ISW;
				fVi( ui32It, bStore ? MX_DAS_READ : MX_DAS_WRITE );
				fMem( ui32Is, i64Imm11, bStore ? MX_DAS_WRITE : MX_DAS_READ, 16, MX_DMF_DISPLACEMENT );
				break;
			}
			case MX_F_L_IMM15 : {
				fVi( ui32It, MX_DAS_WRITE );
				fVi( ui32Is, MX_DAS_READ );
				fImm( ((_ui32Word >> 10) & 0x7800) | (_ui32Word & 0x7FF), 2, false );
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC;
				break;
			}
			case MX_F_L_IMM5 : {
				fVi( ui32It, MX_DAS_WRITE );
				fVi( ui32Is, MX_DAS_READ );
				fImm( uint64_t( SignExtend( ui32Fd, 5 ) ), 1, true );
				_diInstruction.ui64Groups |= MX_DG_ARITHMETIC;
				break;
			}
			case MX_F_L_REG3 : {
				fVi( ui32Id, MX_DAS_WRITE );
				fVi( ui32Is, MX_DAS_READ );
				fVi( ui32It, MX_DAS_READ );
				_diInstruction.ui64Groups |= (ui8M == MX_M_IAND || ui8M == MX_M_IOR) ? uint64_t( MX_DG_LOGIC ) : uint64_t( MX_DG_ARITHMETIC );
				break;
			}
			case MX_F_L_FC24 : {
				fVi( 1, MX_DAS_WRITE );
				fImm( _ui32Word & 0xFFFFFF, 3, false );
				AddRead( _diInstruction, Register( MX_R_CLIP ) );
				_diInstruction.ui64Groups |= MX_DG_FLAGS;
				break;
			}
			case MX_F_L_IMM24 : {
				fImm( _ui32Word & 0xFFFFFF, 3, false );
				AddWritten( _diInstruction, Register( MX_R_CLIP ) );
				_diInstruction.ui64Groups |= MX_DG_FLAGS;
				break;
			}
			case MX_F_L_IT : {
				fVi( ui32It, MX_DAS_WRITE );
				if ( ui8M == MX_M_FCGET ) {
					AddRead( _diInstruction, Register( MX_R_CLIP ) );
					_diInstruction.ui64Groups |= MX_DG_FLAGS;
				}
				else { _diInstruction.ui64Groups |= MX_DG_SYSTEM; }
				break;
			}
			case MX_F_L_FS12 : {
				fVi( ui32It, MX_DAS_WRITE );
				fImm( ((_ui32Word >> 10) & 0x800) | (_ui32Word & 0x7FF), 2, false );
				AddRead( _diInstruction, Register( MX_R_STATUS ) );
				_diInstruction.ui64Groups |= MX_DG_FLAGS;
				break;
			}
			case MX_F_L_IMM12 : {
				fImm( ((_ui32Word >> 10) & 0x800) | (_ui32Word & 0x7FF), 2, false );
				AddWritten( _diInstruction, Register( MX_R_STATUS ) );
				_diInstruction.ui64Groups |= MX_DG_FLAGS;
				break;
			}
			case MX_F_L_FM : {
				fVi( ui32It, MX_DAS_WRITE );
				fVi( ui32Is, MX_DAS_READ );
				AddRead( _diInstruction, Register( MX_R_MAC ) );
				_diInstruction.ui64Groups |= MX_DG_FLAGS;
				break;
			}
			case MX_F_L_B : {
				fBranch( MX_DFL_JUMP, MX_DC_ALWAYS );
				break;
			}
			case MX_F_L_BAL : {
				fVi( ui32It, MX_DAS_WRITE );
				fBranch( MX_DFL_CALL, MX_DC_ALWAYS );
				_diInstruction.ui32FlowFlags |= MX_DFF_LINK;
				break;
			}
			case MX_F_L_JR : {
				fVi( ui32Is, MX_DAS_READ );
				_diInstruction.ui8Flow = MX_DFL_RETURN;
				_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_DELAYED;
				_diInstruction.ui64Groups |= MX_DG_BRANCH;
				_diInstruction.ui8DelaySlots = 1;
				break;
			}
			case MX_F_L_JALR : {
				fVi( ui32It, MX_DAS_WRITE );
				fVi( ui32Is, MX_DAS_READ );
				_diInstruction.ui8Flow = MX_DFL_CALL;
				_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_DELAYED | MX_DFF_LINK | MX_DFF_FALLS_THROUGH;
				_diInstruction.ui64Groups |= MX_DG_BRANCH;
				_diInstruction.ui8DelaySlots = 1;
				break;
			}
			case MX_F_L_IB2 : {
				fVi( ui32It, MX_DAS_READ );
				fVi( ui32Is, MX_DAS_READ );
				fBranch( MX_DFL_JUMP_COND, ui8M == MX_M_IBEQ ? uint8_t( MX_DC_REG_EQ ) : uint8_t( MX_DC_REG_NE ) );
				break;
			}
			case MX_F_L_IB1 : {
				fVi( ui32Is, MX_DAS_READ );
				uint8_t ui8Cond = MX_DC_REG_GEZ;
				switch ( ui8M ) {
					case MX_M_IBLTZ : { ui8Cond = MX_DC_REG_LTZ; break; }
					case MX_M_IBGTZ : { ui8Cond = MX_DC_REG_GTZ; break; }
					case MX_M_IBLEZ : { ui8Cond = MX_DC_REG_LEZ; break; }
					default : {}
				}
				fBranch( MX_DFL_JUMP_COND, ui8Cond );
				break;
			}
			case MX_F_L_MOVE : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_F_L_LQI : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fMem( ui32Is, 0, MX_DAS_READ, 128, MX_DMF_POST_INCREMENT );
				break;
			}
			case MX_F_L_SQI : {
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fMem( ui32It, 0, MX_DAS_WRITE, 128, MX_DMF_POST_INCREMENT );
				break;
			}
			case MX_F_L_LQD : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fMem( ui32Is, 0, MX_DAS_READ, 128, MX_DMF_PRE_DECREMENT );
				break;
			}
			case MX_F_L_SQD : {
				fVf( ui32Fs, MX_DAS_READ, -1 );
				fMem( ui32It, 0, MX_DAS_WRITE, 128, MX_DMF_PRE_DECREMENT );
				break;
			}
			case MX_F_L_DIV : {
				fReg( MX_R_Q, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, i16Fsf );
				fVf( ui32Ft, MX_DAS_READ, i16Ftf );
				_diInstruction.ui64Groups |= MX_DG_DIVIDE | MX_DG_FPU;
				break;
			}
			case MX_F_L_SQRT : {
				fReg( MX_R_Q, MX_DAS_WRITE );
				fVf( ui32Ft, MX_DAS_READ, i16Ftf );
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_F_L_MTIR : {
				fVi( ui32It, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, i16Fsf );
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_F_L_MFIR : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fVi( ui32Is, MX_DAS_READ );
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_F_L_ILWR : {
				const bool bStore = ui8M == MX_M_ISWR;
				fVi( ui32It, bStore ? MX_DAS_READ : MX_DAS_WRITE );
				fMem( ui32Is, 0, bStore ? MX_DAS_WRITE : MX_DAS_READ, 16, 0 );
				break;
			}
			case MX_F_L_RGET : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fReg( MX_R_R, ui8M == MX_M_RNEXT ? MX_DAS_READ_WRITE : MX_DAS_READ );
				_diInstruction.ui64Groups |= MX_DG_RANDOM;
				break;
			}
			case MX_F_L_RINIT : {
				fReg( MX_R_R, ui8M == MX_M_RXOR ? MX_DAS_READ_WRITE : MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, i16Fsf );
				_diInstruction.ui64Groups |= MX_DG_RANDOM;
				break;
			}
			case MX_F_L_MFP : {
				fVf( ui32Ft, MX_DAS_WRITE, -1 );
				fReg( MX_R_P, MX_DAS_READ );
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_F_L_IS : {
				fVi( ui32Is, MX_DAS_READ );
				_diInstruction.ui64Groups |= MX_DG_IO | MX_DG_GRAPHICS;
				_diInstruction.ui32Effects |= MX_DEF_IO_WRITE;
				break;
			}
			case MX_F_L_EFU_V : {
				fReg( MX_R_P, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, -1 );
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_F_L_EFU_S : {
				fReg( MX_R_P, MX_DAS_WRITE );
				fVf( ui32Fs, MX_DAS_READ, i16Fsf );
				_diInstruction.ui64Groups |= MX_DG_FPU;
				break;
			}
			case MX_F_L_LOI : {
				MX_DIS_OPERAND doOp;
				doOp.ui8Kind = MX_DOK_IMMEDIATE;
				doOp.ui64Value = _ui32Word;
				doOp.ui8ValueBytes = 4;
				doOp.ui32SizeBits = 32;
				doOp.ui8Access = MX_DAS_READ;
				doOp.ui8DataKind = MX_DDK_FLOAT32;
				AddOperand( _diInstruction, doOp );
				AddWritten( _diInstruction, Register( MX_R_I ) );
				_diInstruction.ui64Groups |= MX_DG_MOVE;
				break;
			}
			case MX_F_L_CALLMS : {
				fImm( ((_ui32Word >> 6) & 0x7FFF) * 8, 3, false );
				_diInstruction.ui64Groups |= MX_DG_COPROCESSOR;
				break;
			}
			case MX_F_L_CALLMSR : {
				fReg( MX_R_CMSAR0, MX_DAS_READ );
				_diInstruction.ui64Groups |= MX_DG_COPROCESSOR;
				break;
			}
			default : {
				if ( ui8M == MX_M_WAITQ ) {
					AddRead( _diInstruction, Register( MX_R_Q ) );
					_diInstruction.ui64Groups |= MX_DG_SYSTEM;
				}
				else if ( ui8M == MX_M_WAITP ) {
					AddRead( _diInstruction, Register( MX_R_P ) );
					_diInstruction.ui64Groups |= MX_DG_SYSTEM;
				}
				break;
			}
		}
		if ( _bMacro && !bUpper ) { _diInstruction.ui64Groups |= MX_DG_COPROCESSOR; }
	}

	/**
	 * Gets a register.
	 *
	 * \param _ui32Id The MX_REGISTERS ID (VF and VI registers are numbered from MX_R_VF0 and MX_R_VI0).
	 * \return Returns the register.
	 **/
	MX_DIS_REGISTER CDisasmPs2Vu::Register( uint32_t _ui32Id ) {
		MX_DIS_REGISTER drReg;
		if ( _ui32Id < MX_R_VF0 || _ui32Id > MX_R_PC ) { return drReg; }
		drReg.ui32Id = _ui32Id;
		drReg.ui32Parent = _ui32Id;
		if ( _ui32Id < MX_R_VI0 ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_VF0 );
			drReg.ui16SizeBits = 128;
			drReg.ui8Class = MX_DRC_VECTOR;
		}
		else if ( _ui32Id < MX_R_STATUS ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_VI0 );
			drReg.ui16SizeBits = 16;
			drReg.ui8Class = drReg.ui16Index ? uint8_t( MX_DRC_GENERAL ) : uint8_t( MX_DRC_ZERO );
		}
		else if ( _ui32Id < MX_R_ACC ) {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_VI0 );
			drReg.ui16SizeBits = 32;
			switch ( _ui32Id ) {
				case MX_R_STATUS : {}
				case MX_R_MAC : {}
				case MX_R_CLIP : { drReg.ui8Class = MX_DRC_VECTOR_CONTROL; break; }
				case MX_R_I : {}
				case MX_R_Q : {}
				case MX_R_R : { drReg.ui8Class = MX_DRC_FPU; break; }
				default : { drReg.ui8Class = MX_DRC_SYSTEM; break; }
			}
		}
		else {
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_ACC );
			switch ( _ui32Id ) {
				case MX_R_ACC : {
					drReg.ui16SizeBits = 128;
					drReg.ui8Class = MX_DRC_VECTOR;
					break;
				}
				case MX_R_P : {
					drReg.ui16SizeBits = 32;
					drReg.ui8Class = MX_DRC_FPU;
					break;
				}
				default : {
					drReg.ui16SizeBits = 16;
					drReg.ui8Class = MX_DRC_PROGRAM_COUNTER;
					break;
				}
			}
		}
		return drReg;
	}

	/**
	 * Makes a VF register operand.
	 *
	 * \param _ui32Index The register number.
	 * \param _ui8Access The MX_DIS_ACCESS.
	 * \param _i16Lane The selected field (0 = x through 3 = w), or -1 for the whole register.
	 * \return Returns the operand.
	 **/
	MX_DIS_OPERAND CDisasmPs2Vu::VfOperand( uint32_t _ui32Index, uint8_t _ui8Access, int16_t _i16Lane ) {
		MX_DIS_OPERAND doOp = RegOperand( MX_R_VF0 + (_ui32Index & 0x1F), _ui8Access );
		doOp.ui8DataKind = MX_DDK_FLOAT32;
		doOp.ui32ElementBits = 32;
		doOp.i16Lane = _i16Lane;
		if ( _i16Lane >= 0 ) {
			doOp.ui32SizeBits = 32;
			doOp.ui16Elements = 1;
		}
		else {
			doOp.ui32SizeBits = 128;
			doOp.ui16Elements = 4;
		}
		return doOp;
	}

	/**
	 * Makes a register operand.
	 *
	 * \param _ui32Id The register ID.
	 * \param _ui8Access The MX_DIS_ACCESS.
	 * \return Returns the operand.
	 **/
	MX_DIS_OPERAND CDisasmPs2Vu::RegOperand( uint32_t _ui32Id, uint8_t _ui8Access ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER;
		doOp.rRegister = Register( _ui32Id );
		doOp.ui8Access = _ui8Access;
		doOp.ui32SizeBits = doOp.rRegister.ui16SizeBits;
		doOp.ui8DataKind = MX_DDK_UINT;
		if ( _ui8Access & MX_DAS_WRITE ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
		return doOp;
	}

	/**
	 * Adds an operand, and the register it reads or writes.
	 *
	 * \param _diInstruction The instruction.
	 * \param _doOperand The operand.
	 **/
	void CDisasmPs2Vu::Add( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_OPERAND &_doOperand ) {
		AddOperand( _diInstruction, _doOperand );
		if ( _doOperand.ui8Kind != MX_DOK_REGISTER ) { return; }
		if ( _doOperand.ui8Access & MX_DAS_READ ) { AddRead( _diInstruction, _doOperand.rRegister ); }
		if ( _doOperand.ui8Access & MX_DAS_WRITE ) { AddWritten( _diInstruction, _doOperand.rRegister ); }
	}

}	// namespace mx
