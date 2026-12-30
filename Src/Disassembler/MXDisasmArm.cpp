#include "MXDisasmArm.h"

#include <cstring>


namespace mx {

	namespace {

		/** Data-processing mnemonics by opcode (bits 24-21). */
		constexpr uint16_t											g_ui16DataOps[16] = {
			CDisasmArm::MX_M_AND, CDisasmArm::MX_M_EOR, CDisasmArm::MX_M_SUB, CDisasmArm::MX_M_RSB, CDisasmArm::MX_M_ADD, CDisasmArm::MX_M_ADC, CDisasmArm::MX_M_SBC, CDisasmArm::MX_M_RSC,
			CDisasmArm::MX_M_TST, CDisasmArm::MX_M_TEQ, CDisasmArm::MX_M_CMP, CDisasmArm::MX_M_CMN, CDisasmArm::MX_M_ORR, CDisasmArm::MX_M_MOV, CDisasmArm::MX_M_BIC, CDisasmArm::MX_M_MVN,
		};

		/** Parallel add and subtract mnemonics by prefix (bits 22-20, 1-3 and 5-7 as 0-5) and operation (bits 7-5, 0-4 and 7 as 0-5). */
		constexpr uint16_t											g_ui16Parallel[6][6] = {
			{ CDisasmArm::MX_M_SADD16, CDisasmArm::MX_M_SASX, CDisasmArm::MX_M_SSAX, CDisasmArm::MX_M_SSUB16, CDisasmArm::MX_M_SADD8, CDisasmArm::MX_M_SSUB8 },
			{ CDisasmArm::MX_M_QADD16, CDisasmArm::MX_M_QASX, CDisasmArm::MX_M_QSAX, CDisasmArm::MX_M_QSUB16, CDisasmArm::MX_M_QADD8, CDisasmArm::MX_M_QSUB8 },
			{ CDisasmArm::MX_M_SHADD16, CDisasmArm::MX_M_SHASX, CDisasmArm::MX_M_SHSAX, CDisasmArm::MX_M_SHSUB16, CDisasmArm::MX_M_SHADD8, CDisasmArm::MX_M_SHSUB8 },
			{ CDisasmArm::MX_M_UADD16, CDisasmArm::MX_M_UASX, CDisasmArm::MX_M_USAX, CDisasmArm::MX_M_USUB16, CDisasmArm::MX_M_UADD8, CDisasmArm::MX_M_USUB8 },
			{ CDisasmArm::MX_M_UQADD16, CDisasmArm::MX_M_UQASX, CDisasmArm::MX_M_UQSAX, CDisasmArm::MX_M_UQSUB16, CDisasmArm::MX_M_UQADD8, CDisasmArm::MX_M_UQSUB8 },
			{ CDisasmArm::MX_M_UHADD16, CDisasmArm::MX_M_UHASX, CDisasmArm::MX_M_UHSAX, CDisasmArm::MX_M_UHSUB16, CDisasmArm::MX_M_UHADD8, CDisasmArm::MX_M_UHSUB8 },
		};

		/**
		 * Gets the bits of a field.
		 *
		 * \param _ui32Word The word.
		 * \param _ui32Hi The highest bit of the field.
		 * \param _ui32Lo The lowest bit of the field.
		 * \return Returns the field.
		 **/
		inline uint32_t												Bits( uint32_t _ui32Word, uint32_t _ui32Hi, uint32_t _ui32Lo ) {
			return (_ui32Word >> _ui32Lo) & ((2U << (_ui32Hi - _ui32Lo)) - 1);
		}

		/**
		 * Gets one bit.
		 *
		 * \param _ui32Word The word.
		 * \param _ui32Bit The bit.
		 * \return Returns true if the bit is set.
		 **/
		inline bool													Bit( uint32_t _ui32Word, uint32_t _ui32Bit ) {
			return ((_ui32Word >> _ui32Bit) & 1) != 0;
		}

		/**
		 * Counts the bits of a register list.
		 *
		 * \param _ui64List The list.
		 * \return Returns the number of bits set.
		 **/
		inline uint32_t												CountBits( uint64_t _ui64List ) {
			uint32_t ui32Count = 0;
			while ( _ui64List ) {
				_ui64List &= _ui64List - 1;
				++ui32Count;
			}
			return ui32Count;
		}

	}	// namespace

	CDisasmArm::CDisasmArm( uint32_t _ui32Model ) :
		m_ui32Model( _ui32Model <= MX_AM_ARMV4T ? _ui32Model : uint32_t( MX_AM_ARMV6K ) ) {
	}
	CDisasmArm::~CDisasmArm() {
	}

	// == Functions.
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
	bool CDisasmArm::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, MX_DA_ARM_A32 );
		_diInstruction.ui8Level = _ui8Level;
		const bool bThumb = (_dcContext.ui32Mode & MX_DM_THUMB) != 0;
		const bool bBig = (_dcContext.ui32Mode & MX_DM_BIG_ENDIAN) != 0;
		const size_t sNeed = bThumb ? 2 : 4;
		if ( !_pui8Bytes || _sSize < sNeed ) {
			const size_t sCopy = _pui8Bytes ? std::min<size_t>( _sSize, sNeed ) : 0;
			if ( sCopy ) { std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, sCopy ); }
			_diInstruction.ui8Size = uint8_t( sCopy );
			_diInstruction.ui64NextAddress = _dcContext.ui64Address + sCopy;
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		MX_STATE sState;
		sState.pdiInstr = &_diInstruction;
		sState.ui64Address = _dcContext.ui64Address;
		sState.bThumb = bThumb;
		if ( bThumb ) {
			sState.ui32Pc = uint32_t( _dcContext.ui64Address + 4 );
			DecodeThumb( sState, _pui8Bytes, _sSize );
			if ( _dcContext.ui64Address & 1 ) { _diInstruction.ui32Errors |= MX_DER_MISALIGNED; }
		}
		else {
			std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, 4 );
			_diInstruction.ui8Size = 4;
			_diInstruction.ui8Units = 1;
			_diInstruction.ui8OpcodeBytes = 4;
			_diInstruction.ui64NextAddress = _dcContext.ui64Address + 4;
			sState.ui32Word = bBig ? ((uint32_t( _pui8Bytes[0] ) << 24) | (uint32_t( _pui8Bytes[1] ) << 16) | (uint32_t( _pui8Bytes[2] ) << 8) | _pui8Bytes[3]) :
				(uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24));
			sState.ui32Pc = uint32_t( _dcContext.ui64Address + 8 );
			_diInstruction.ui32Opcode = sState.ui32Word;
			DecodeArm( sState );
			if ( _dcContext.ui64Address & 3 ) { _diInstruction.ui32Errors |= MX_DER_MISALIGNED; }
		}
		if ( _diInstruction.ui32Mnemonic == MX_M_INVALID ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			_diInstruction.ui8OperandCount = _diInstruction.ui8ExplicitOperands = 0;
			_diInstruction.ui8ReadCount = _diInstruction.ui8WrittenCount = 0;
			_diInstruction.ui8TargetCount = 0;
			_diInstruction.ui8Flow = MX_DFL_NONE;
			_diInstruction.ui32FlowFlags = 0;
			_diInstruction.ui64Groups = 0;
			return false;
		}
		_diInstruction.ui32Extension = sState.ui8Isa;
		if ( !ModelHas( m_ui32Model, sState.ui8Isa ) ) { _diInstruction.ui32Errors |= MX_DER_MODEL; }
		Finish( sState );
		if ( _diInstruction.ui64Groups & MX_DG_PRIVILEGED ) {
			_diInstruction.ui64Warnings |= MX_DW_PRIVILEGED;
			if ( !(m_ddoOptions.ui32Accept & MX_DAC_PRIVILEGED) ) { _diInstruction.ui32Errors |= MX_DER_NOT_ACCEPTED; }
		}
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Gets the properties of the instruction set (instructions are 2-byte aligned because of Thumb).
	 *
	 * \return Returns the properties.
	 **/
	const MX_DIS_ISA_INFO & CDisasmArm::IsaInfo() const {
		static const MX_DIS_ISA_INFO diiInfo = [&]() {
			MX_DIS_ISA_INFO diiRet = CDisassemblerBase::IsaInfo();
			diiRet.ui32Flags |= MX_DIF_VARIABLE_LENGTH | MX_DIF_INTERWORKING;
			diiRet.ui8UnitBits = 16;
			diiRet.ui8MinUnits = 1;
			diiRet.ui8MaxUnits = 2;
			diiRet.ui8Alignment = 2;
			return diiRet;
		}();
		return diiInfo;
	}

	/**
	 * Determines whether bytes are padding (NOPs, MOV R0, R0, MOV R8, R8, or zeros).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext The context.
	 * \param _ui32Align The alignment being filled.
	 * \return Returns the number of bytes of padding, or 0.
	 **/
	size_t CDisasmArm::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const {
		if ( !_pui8Bytes ) { return 0; }
		if ( _dcContext.ui32Mode & MX_DM_THUMB ) {
			if ( _sSize < 2 ) { return 0; }
			if ( _ui32Align > 2 && (_dcContext.ui64Address & (_ui32Align - 1)) == 0 ) { return 0; }
			const uint32_t ui32H = uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8);
			return (ui32H == 0x46C0 || ui32H == 0xBF00 || ui32H == 0x0000) ? 2 : 0;
		}
		if ( _sSize < 4 ) { return 0; }
		if ( _ui32Align > 4 && (_dcContext.ui64Address & (_ui32Align - 1)) == 0 ) { return 0; }
		const uint32_t ui32W = uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24);
		return (ui32W == 0xE1A00000 || ui32W == 0xE320F000 || ui32W == 0x00000000) ? 4 : 0;
	}

	/**
	 * Gets a register.
	 *
	 * \param _ui32Id The MX_REGISTERS ID.
	 * \return Returns the register.
	 **/
	MX_DIS_REGISTER CDisasmArm::Register( uint32_t _ui32Id ) {
		MX_DIS_REGISTER drRet;
		drRet.ui32Id = _ui32Id;
		drRet.ui32Parent = _ui32Id;
		drRet.ui16SizeBits = 32;
		if ( _ui32Id < 16 ) {
			drRet.ui16Index = uint16_t( _ui32Id );
			drRet.ui8Class = (_ui32Id == MX_R_SP) ? uint8_t( MX_DRC_STACK_POINTER ) : (_ui32Id == MX_R_LR) ? uint8_t( MX_DRC_LINK ) :
				(_ui32Id == MX_R_PC) ? uint8_t( MX_DRC_PROGRAM_COUNTER ) : uint8_t( MX_DRC_GENERAL );
		}
		else if ( _ui32Id == MX_R_CPSR || _ui32Id == MX_R_SPSR || _ui32Id == MX_R_APSR_NZCV ) {
			drRet.ui8Class = MX_DRC_STATUS;
		}
		else if ( _ui32Id >= MX_R_S0 && _ui32Id < MX_R_S0 + 32 ) {
			const uint32_t ui32N = _ui32Id - MX_R_S0;
			drRet.ui16Index = uint16_t( ui32N );
			drRet.ui8Class = MX_DRC_FPU;
			drRet.ui32Parent = MX_R_D0 + (ui32N >> 1);
			drRet.ui16OffsetBits = uint16_t( (ui32N & 1) * 32 );
		}
		else if ( _ui32Id >= MX_R_D0 && _ui32Id < MX_R_D0 + 32 ) {
			drRet.ui16Index = uint16_t( _ui32Id - MX_R_D0 );
			drRet.ui8Class = MX_DRC_FPU;
			drRet.ui16SizeBits = 64;
		}
		else if ( _ui32Id >= MX_R_FPSID && _ui32Id < MX_R_FPSID + 16 ) {
			drRet.ui16Index = uint16_t( _ui32Id - MX_R_FPSID );
			drRet.ui8Class = MX_DRC_FPU_CONTROL;
		}
		else if ( _ui32Id >= MX_R_CR0 && _ui32Id < MX_R_CR0 + 16 ) {
			drRet.ui16Index = uint16_t( _ui32Id - MX_R_CR0 );
			drRet.ui8Class = MX_DRC_COPROCESSOR;
		}
		else {
			drRet.ui32Id = drRet.ui32Parent = MX_DV_NO_REGISTER;
			drRet.ui16SizeBits = 0;
		}
		return drRet;
	}

	/**
	 * Converts an ARM condition code to an MX_DIS_CONDITION.
	 *
	 * \param _ui32Cond The condition (0 through 15).
	 * \return Returns the MX_DIS_CONDITION.
	 **/
	uint8_t CDisasmArm::Condition( uint32_t _ui32Cond ) {
		static const uint8_t ui8Map[16] = {
			MX_DC_EQ, MX_DC_NE, MX_DC_HS, MX_DC_LO, MX_DC_MI, MX_DC_PL, MX_DC_VS, MX_DC_VC,
			MX_DC_HI, MX_DC_LS, MX_DC_GE, MX_DC_LT, MX_DC_GT, MX_DC_LE, MX_DC_ALWAYS, MX_DC_ALWAYS,
		};
		return ui8Map[_ui32Cond & 15];
	}

	/**
	 * Determines whether a model has the instructions of an architecture level.
	 *
	 * \param _ui32Model The MX_MODELS value.
	 * \param _ui8Isa The MX_ISA_BITS value.
	 * \return Returns true if the model has them.
	 **/
	bool CDisasmArm::ModelHas( uint32_t _ui32Model, uint8_t _ui8Isa ) {
		switch ( _ui32Model ) {
			case MX_AM_ARMV5TE : { return _ui8Isa <= MX_I_5TE; }
			case MX_AM_ARMV4T : { return _ui8Isa <= MX_I_4T; }
			default : { return _ui8Isa <= MX_I_VFP2; }
		}
	}

	/**
	 * Decodes an ARM instruction.
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::DecodeArm( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const uint32_t ui32Cond = ui32W >> 28;
		diInstr.ui8RawCondition = uint8_t( ui32Cond );
		diInstr.ui8Condition = Condition( ui32Cond );
		if ( ui32Cond == 15 ) {
			DecodeArmUnconditional( _sState );
			return;
		}
		switch ( Bits( ui32W, 27, 25 ) ) {
			case 0 : {}
			case 1 : {
				DecodeArmDataProcessing( _sState );
				break;
			}
			case 2 : {}
			case 3 : {
				if ( Bit( ui32W, 25 ) && Bit( ui32W, 4 ) ) {
					DecodeArmMedia( _sState );
					break;
				}
				const bool bReg = Bit( ui32W, 25 );
				const bool bP = Bit( ui32W, 24 ), bU = Bit( ui32W, 23 ), bB = Bit( ui32W, 22 ), bW = Bit( ui32W, 21 ), bL = Bit( ui32W, 20 );
				const uint32_t ui32Rn = Bits( ui32W, 19, 16 ), ui32Rd = Bits( ui32W, 15, 12 );
				const bool bT = !bP && bW;
				uint16_t ui16Mn;
				if ( bL ) { ui16Mn = bB ? (bT ? MX_M_LDRBT : MX_M_LDRB) : (bT ? MX_M_LDRT : MX_M_LDR); }
				else { ui16Mn = bB ? (bT ? MX_M_STRBT : MX_M_STRB) : (bT ? MX_M_STRT : MX_M_STR); }
				Set( _sState, ui16Mn, MX_F_LS, MX_I_4, bL ? MX_DG_LOAD : MX_DG_STORE );
				AddReg( _sState, ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ );
				uint8_t ui8Mem;
				if ( bReg ) {
					ui8Mem = AddMem( _sState, ui32Rn, Bits( ui32W, 3, 0 ), 0, bP, bP ? bW : true, !bU, bB ? 8 : 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
					AddShift( _sState, ui8Mem, Bits( ui32W, 6, 5 ), Bits( ui32W, 11, 7 ), MX_DV_NO_REGISTER );
				}
				else {
					const int64_t i64Off = bU ? int64_t( Bits( ui32W, 11, 0 ) ) : -int64_t( Bits( ui32W, 11, 0 ) );
					ui8Mem = AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, i64Off, bP, bP ? bW : true, false, bB ? 8 : 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
				}
				(void)ui8Mem;
				if ( bL && ui32Rd == MX_R_PC ) {
					if ( ui32Rn == MX_R_SP && !bP && bU && !bReg && Bits( ui32W, 11, 0 ) == 4 ) {
						diInstr.ui8Flow = MX_DFL_RETURN;
						diInstr.ui64Groups |= MX_DG_STACK;
					}
					else {
						diInstr.ui8Flow = MX_DFL_JUMP;
						diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
					}
					diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
				}
				if ( ui32Rn == MX_R_SP && !bReg && ((bP && bW) || !bP) ) {
					diInstr.i64StackChange = bU ? int64_t( Bits( ui32W, 11, 0 ) ) : -int64_t( Bits( ui32W, 11, 0 ) );
					diInstr.bStackKnown = true;
					diInstr.ui64Groups |= MX_DG_STACK;
				}
				if ( (bP ? bW : true) && (ui32Rn == MX_R_PC || (ui32Rn == ui32Rd && bL)) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				if ( bReg && Bits( ui32W, 3, 0 ) == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				break;
			}
			case 4 : {
				const bool bP = Bit( ui32W, 24 ), bU = Bit( ui32W, 23 ), bS = Bit( ui32W, 22 ), bW = Bit( ui32W, 21 ), bL = Bit( ui32W, 20 );
				const uint32_t ui32Rn = Bits( ui32W, 19, 16 );
				const uint64_t ui64List = ui32W & 0xFFFF;
				static const uint16_t ui16Ldm[4] = { MX_M_LDMDA, MX_M_LDM, MX_M_LDMDB, MX_M_LDMIB };
				static const uint16_t ui16Stm[4] = { MX_M_STMDA, MX_M_STM, MX_M_STMDB, MX_M_STMIB };
				const uint32_t ui32Pu = (bP ? 2 : 0) | (bU ? 1 : 0);
				Set( _sState, bL ? ui16Ldm[ui32Pu] : ui16Stm[ui32Pu], MX_F_LSM, MX_I_4, bL ? MX_DG_LOAD : MX_DG_STORE );
				const uint8_t ui8Base = AddReg( _sState, ui32Rn, bW ? MX_DAS_READ_WRITE : MX_DAS_READ );
				if ( bW ) { diInstr.oOperands[ui8Base].ui32Flags |= MX_DOF_WRITEBACK; }
				AddList( _sState, MX_R_R0, ui64List, bL ? MX_DAS_WRITE : MX_DAS_READ );
				const uint32_t ui32Count = CountBits( ui64List );
				MX_DIS_OPERAND doMem;
				doMem.ui8Kind = MX_DOK_MEMORY;
				doMem.ui32Flags = MX_DOF_IMPLICIT;
				doMem.mMemory.rBase = Register( ui32Rn );
				doMem.mMemory.ui32Flags = MX_DMF_BASE | MX_DMF_MULTIPLE | (ui32Rn == MX_R_SP ? uint32_t( MX_DMF_STACK_RELATIVE ) : uint32_t( 0 ));
				doMem.mMemory.ui16AddressBits = 32;
				doMem.ui32SizeBits = ui32Count * 32;
				doMem.ui8Access = bL ? MX_DAS_READ : MX_DAS_WRITE;
				AddOperand( diInstr, doMem );
				if ( !ui64List ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				if ( ui32Rn == MX_R_SP ) {
					diInstr.ui64Groups |= MX_DG_STACK;
					if ( bW ) {
						diInstr.i64StackChange = bU ? int64_t( ui32Count * 4 ) : -int64_t( ui32Count * 4 );
						diInstr.bStackKnown = true;
					}
				}
				if ( bS ) {
					if ( !(bL && (ui64List & 0x8000)) ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED | MX_DG_SYSTEM; }
				}
				if ( bL && (ui64List & 0x8000) ) {
					if ( bS ) {
						diInstr.ui8Flow = MX_DFL_RETURN_INTERRUPT;
						diInstr.ui64Groups |= MX_DG_PRIVILEGED;
					}
					else if ( ui32Rn == MX_R_SP && bW && bU && !bP ) { diInstr.ui8Flow = MX_DFL_RETURN; }
					else {
						diInstr.ui8Flow = MX_DFL_JUMP;
						diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
					}
					diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
				}
				if ( bW && ui32Rn == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				break;
			}
			case 5 : {
				const bool bLink = Bit( ui32W, 24 );
				Set( _sState, bLink ? MX_M_BL : MX_M_B, MX_F_BRANCH, MX_I_4, MX_DG_BRANCH );
				const uint32_t ui32Target = _sState.ui32Pc + uint32_t( SignExtend( Bits( ui32W, 23, 0 ), 24 ) << 2 );
				AddTargetOp( _sState, ui32Target );
				diInstr.ui8Flow = bLink ? MX_DFL_CALL : MX_DFL_JUMP;
				diInstr.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_TARGET_KNOWN | (bLink ? uint32_t( MX_DFF_LINK ) : uint32_t( 0 ));
				if ( bLink ) { AddWritten( diInstr, Register( MX_R_LR ) ); }
				break;
			}
			default : {
				DecodeArmCoprocessor( _sState );
				break;
			}
		}
	}

	/**
	 * Decodes an instruction whose condition is 1111.
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::DecodeArmUnconditional( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		diInstr.ui8Condition = MX_DC_ALWAYS;
		if ( Bits( ui32W, 27, 25 ) == 5 ) {
			Set( _sState, MX_M_BLX, MX_F_BRANCH, MX_I_5T, MX_DG_BRANCH );
			const uint32_t ui32Target = _sState.ui32Pc + uint32_t( SignExtend( Bits( ui32W, 23, 0 ), 24 ) << 2 ) + (Bit( ui32W, 24 ) ? 2 : 0);
			AddTargetOp( _sState, ui32Target );
			diInstr.ui8Flow = MX_DFL_CALL;
			diInstr.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_TARGET_KNOWN | MX_DFF_LINK | MX_DFF_INTERWORKING;
			diInstr.ui32Effects |= MX_DEF_ISA_SWITCH;
			diInstr.ui32ModeAfter = diInstr.ui32Mode | MX_DM_THUMB;
			AddWritten( diInstr, Register( MX_R_LR ) );
			return;
		}
		if ( (ui32W & 0x0D70F000) == 0x0550F000 ) {
			const bool bReg = Bit( ui32W, 25 ), bU = Bit( ui32W, 23 );
			if ( bReg && Bit( ui32W, 4 ) ) {
				Undefined( _sState );
				return;
			}
			Set( _sState, MX_M_PLD, MX_F_PLD, MX_I_5TE, MX_DG_PREFETCH );
			const uint32_t ui32Rn = Bits( ui32W, 19, 16 );
			if ( bReg ) {
				const uint8_t ui8Mem = AddMem( _sState, ui32Rn, Bits( ui32W, 3, 0 ), 0, true, false, !bU, 8, MX_DAS_NONE );
				AddShift( _sState, ui8Mem, Bits( ui32W, 6, 5 ), Bits( ui32W, 11, 7 ), MX_DV_NO_REGISTER );
			}
			else {
				AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, bU ? int64_t( Bits( ui32W, 11, 0 ) ) : -int64_t( Bits( ui32W, 11, 0 ) ), true, false, false, 8, MX_DAS_NONE );
			}
			return;
		}
		if ( (ui32W & 0x0FF10020) == 0x01000000 ) {
			const uint32_t ui32Imod = Bits( ui32W, 19, 18 );
			const bool bM = Bit( ui32W, 17 );
			if ( ui32Imod == 1 || (ui32Imod == 0 && !bM) ) {
				Undefined( _sState );
				return;
			}
			Set( _sState, ui32Imod == 2 ? MX_M_CPSIE : (ui32Imod == 3 ? MX_M_CPSID : MX_M_CPS), MX_F_CPS, MX_I_6, MX_DG_SYSTEM | MX_DG_PRIVILEGED | MX_DG_FLAGS );
			if ( ui32Imod >= 2 ) { AddOption( _sState, MX_OK_IFLAGS, Bits( ui32W, 8, 6 ) ); }
			if ( bM ) { AddOption( _sState, MX_OK_MODE, Bits( ui32W, 4, 0 ) ); }
			diInstr.ui32Effects |= (ui32Imod == 2) ? MX_DEF_INTERRUPTS_ON : (ui32Imod == 3 ? uint32_t( MX_DEF_INTERRUPTS_OFF ) : uint32_t( 0 ));
			if ( bM ) { diInstr.ui32Effects |= MX_DEF_PRIVILEGE_CHANGE; }
			AddRead( diInstr, Register( MX_R_CPSR ) );
			AddWritten( diInstr, Register( MX_R_CPSR ) );
			if ( (ui32W & 0x0000FE00) || (ui32Imod >= 2 && !Bits( ui32W, 8, 6 )) || (!bM && Bits( ui32W, 4, 0 )) ) { Reserved( _sState ); }
			return;
		}
		if ( (ui32W & 0x0FFFFDFF) == 0x01010000 ) {
			Set( _sState, MX_M_SETEND, MX_F_SETEND, MX_I_6, MX_DG_SYSTEM );
			AddOption( _sState, MX_OK_ENDIAN, Bit( ui32W, 9 ) ? 1 : 0 );
			diInstr.ui32Effects |= MX_DEF_ENDIAN_CHANGE;
			diInstr.ui64FlagsWritten |= MX_DSF_ENDIAN;
			return;
		}
		if ( (ui32W & 0x0E50FFFF) == 0x08100A00 ) {
			static const uint16_t ui16Rfe[4] = { MX_M_RFEDA, MX_M_RFEIA, MX_M_RFEDB, MX_M_RFEIB };
			Set( _sState, ui16Rfe[(Bit( ui32W, 24 ) ? 2 : 0) | (Bit( ui32W, 23 ) ? 1 : 0)], MX_F_RFE, MX_I_6, MX_DG_SYSTEM | MX_DG_PRIVILEGED );
			const uint8_t ui8Op = AddReg( _sState, Bits( ui32W, 19, 16 ), Bit( ui32W, 21 ) ? MX_DAS_READ_WRITE : MX_DAS_READ );
			if ( Bit( ui32W, 21 ) ) { diInstr.oOperands[ui8Op].ui32Flags |= MX_DOF_WRITEBACK; }
			diInstr.ui8Flow = MX_DFL_RETURN_INTERRUPT;
			AddWritten( diInstr, Register( MX_R_CPSR ) );
			AddWritten( diInstr, Register( MX_R_PC ) );
			return;
		}
		if ( (ui32W & 0x0E5FFFE0) == 0x084D0500 ) {
			static const uint16_t ui16Srs[4] = { MX_M_SRSDA, MX_M_SRSIA, MX_M_SRSDB, MX_M_SRSIB };
			Set( _sState, ui16Srs[(Bit( ui32W, 24 ) ? 2 : 0) | (Bit( ui32W, 23 ) ? 1 : 0)], MX_F_SRS, MX_I_6, MX_DG_SYSTEM | MX_DG_PRIVILEGED | MX_DG_STORE | MX_DG_STACK );
			const uint8_t ui8Op = AddReg( _sState, MX_R_SP, Bit( ui32W, 21 ) ? MX_DAS_READ_WRITE : MX_DAS_READ );
			if ( Bit( ui32W, 21 ) ) { diInstr.oOperands[ui8Op].ui32Flags |= MX_DOF_WRITEBACK; }
			AddOption( _sState, MX_OK_MODE, Bits( ui32W, 4, 0 ) );
			AddRead( diInstr, Register( MX_R_LR ) );
			AddRead( diInstr, Register( MX_R_SPSR ) );
			return;
		}
		if ( ui32W == 0xF57FF01F ) {
			Set( _sState, MX_M_CLREX, MX_F_NONE, MX_I_6K, MX_DG_ATOMIC );
			return;
		}
		if ( Bits( ui32W, 27, 25 ) == 6 || Bits( ui32W, 27, 24 ) == 0xE ) {
			DecodeArmCoprocessor( _sState );
			return;
		}
		Undefined( _sState );
	}

	/**
	 * Decodes data processing, multiplies, miscellaneous instructions, and extra loads and stores (bits 27-25 are 000 or 001).
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::DecodeArmDataProcessing( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const bool bImm = Bit( ui32W, 25 );
		const uint32_t ui32Op = Bits( ui32W, 24, 21 );
		const bool bS = Bit( ui32W, 20 );
		const uint32_t ui32Rn = Bits( ui32W, 19, 16 ), ui32Rd = Bits( ui32W, 15, 12 ), ui32Rs = Bits( ui32W, 11, 8 ), ui32Rm = Bits( ui32W, 3, 0 );

		if ( !bImm && Bit( ui32W, 4 ) && Bit( ui32W, 7 ) ) {
			const uint32_t ui32Sh = Bits( ui32W, 6, 5 );
			if ( ui32Sh == 0 ) {
				if ( !Bit( ui32W, 24 ) ) {
					const uint32_t ui32Mop = Bits( ui32W, 23, 21 );
					switch ( ui32Mop ) {
						case 0 : {}
						case 1 : {
							Set( _sState, ui32Mop ? MX_M_MLA : MX_M_MUL, ui32Mop ? MX_F_MLA : MX_F_MUL, MX_I_4, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | (ui32Mop ? uint64_t( MX_DG_MULTIPLY_ACCUMULATE ) : uint64_t( 0 )) );
							AddReg( _sState, ui32Rn, MX_DAS_WRITE );
							AddReg( _sState, ui32Rm, MX_DAS_READ );
							AddReg( _sState, ui32Rs, MX_DAS_READ );
							if ( ui32Mop ) { AddReg( _sState, ui32Rd, MX_DAS_READ ); }
							else if ( ui32Rd ) { Reserved( _sState ); }
							if ( bS ) { diInstr.ui64FlagsWritten |= MX_DSF_NEGATIVE | MX_DSF_ZERO; }
							if ( ui32Rn == MX_R_PC || ui32Rm == MX_R_PC || ui32Rs == MX_R_PC || (ui32Mop && ui32Rd == MX_R_PC) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
							return;
						}
						case 2 : {
							if ( bS ) { break; }
							Set( _sState, MX_M_UMAAL, MX_F_MULL, MX_I_6, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_MULTIPLY_ACCUMULATE );
							AddReg( _sState, ui32Rd, MX_DAS_READ_WRITE );
							AddReg( _sState, ui32Rn, MX_DAS_READ_WRITE );
							AddReg( _sState, ui32Rm, MX_DAS_READ );
							AddReg( _sState, ui32Rs, MX_DAS_READ );
							return;
						}
						case 3 : { break; }
						default : {
							static const uint16_t ui16Long[4] = { MX_M_UMULL, MX_M_UMLAL, MX_M_SMULL, MX_M_SMLAL };
							const bool bAcc = (ui32Mop & 1) != 0;
							Set( _sState, ui16Long[ui32Mop-4], MX_F_MULL, MX_I_4, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | (bAcc ? uint64_t( MX_DG_MULTIPLY_ACCUMULATE ) : uint64_t( 0 )) );
							AddReg( _sState, ui32Rd, bAcc ? MX_DAS_READ_WRITE : MX_DAS_WRITE );
							AddReg( _sState, ui32Rn, bAcc ? MX_DAS_READ_WRITE : MX_DAS_WRITE );
							AddReg( _sState, ui32Rm, MX_DAS_READ );
							AddReg( _sState, ui32Rs, MX_DAS_READ );
							if ( bS ) { diInstr.ui64FlagsWritten |= MX_DSF_NEGATIVE | MX_DSF_ZERO; }
							if ( ui32Rd == ui32Rn || ui32Rd == MX_R_PC || ui32Rn == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
							return;
						}
					}
					Undefined( _sState );
					return;
				}
				if ( !Bit( ui32W, 23 ) ) {
					if ( Bits( ui32W, 21, 20 ) != 0 ) {
						Undefined( _sState );
						return;
					}
					Set( _sState, Bit( ui32W, 22 ) ? MX_M_SWPB : MX_M_SWP, MX_F_SWP, MX_I_4, MX_DG_EXCHANGE | MX_DG_ATOMIC | MX_DG_LOAD | MX_DG_STORE | MX_DG_DEPRECATED );
					AddReg( _sState, ui32Rd, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, 0, true, false, false, Bit( ui32W, 22 ) ? 8 : 32, MX_DAS_READ_WRITE );
					if ( ui32Rs ) { Reserved( _sState ); }
					return;
				}
				const uint32_t ui32Type = Bits( ui32W, 22, 21 );
				const bool bL = Bit( ui32W, 20 );
				static const uint16_t ui16Ld[4] = { MX_M_LDREX, MX_M_LDREXD, MX_M_LDREXB, MX_M_LDREXH };
				static const uint16_t ui16St[4] = { MX_M_STREX, MX_M_STREXD, MX_M_STREXB, MX_M_STREXH };
				static const uint32_t ui32Bits[4] = { 32, 64, 8, 16 };
				const uint8_t ui8Isa = ui32Type ? MX_I_6K : MX_I_6;
				if ( bL ) {
					Set( _sState, ui16Ld[ui32Type], ui32Type == 1 ? MX_F_LDREXD : MX_F_LDREX, ui8Isa, MX_DG_LOAD | MX_DG_ATOMIC );
					AddReg( _sState, ui32Rd, MX_DAS_WRITE );
					if ( ui32Type == 1 ) { AddReg( _sState, (ui32Rd + 1) & 15, MX_DAS_WRITE ); }
					if ( (ui32W & 0xF0F) != 0xF0F ) { Reserved( _sState ); }
				}
				else {
					Set( _sState, ui16St[ui32Type], ui32Type == 1 ? MX_F_STREXD : MX_F_STREX, ui8Isa, MX_DG_STORE | MX_DG_ATOMIC );
					AddReg( _sState, ui32Rd, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					if ( ui32Type == 1 ) { AddReg( _sState, (ui32Rm + 1) & 15, MX_DAS_READ ); }
					if ( (ui32W & 0xF00) != 0xF00 ) { Reserved( _sState ); }
				}
				AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, 0, true, false, false, ui32Bits[ui32Type], bL ? MX_DAS_READ : MX_DAS_WRITE );
				return;
			}
			const bool bP = Bit( ui32W, 24 ), bU = Bit( ui32W, 23 ), bI = Bit( ui32W, 22 ), bW = Bit( ui32W, 21 ), bL = Bit( ui32W, 20 );
			uint16_t ui16Mn = MX_M_INVALID;
			uint32_t ui32Size = 16;
			bool bDouble = false;
			uint8_t ui8Isa = MX_I_4;
			bool bLoad = bL;
			if ( bL ) {
				static const uint16_t ui16L[4] = { MX_M_INVALID, MX_M_LDRH, MX_M_LDRSB, MX_M_LDRSH };
				ui16Mn = ui16L[ui32Sh];
				ui32Size = ui32Sh == 2 ? 8 : 16;
			}
			else if ( ui32Sh == 1 ) { ui16Mn = MX_M_STRH; }
			else {
				ui16Mn = ui32Sh == 2 ? MX_M_LDRD : MX_M_STRD;
				bLoad = ui32Sh == 2;
				bDouble = true;
				ui32Size = 64;
				ui8Isa = MX_I_5TE;
			}
			Set( _sState, ui16Mn, bDouble ? MX_F_LSD : MX_F_LS3, ui8Isa, bLoad ? MX_DG_LOAD : MX_DG_STORE );
			AddReg( _sState, ui32Rd, bLoad ? MX_DAS_WRITE : MX_DAS_READ );
			if ( bDouble ) {
				AddReg( _sState, (ui32Rd + 1) & 15, bLoad ? MX_DAS_WRITE : MX_DAS_READ );
				if ( (ui32Rd & 1) || ui32Rd == 14 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			}
			if ( bI ) {
				const uint32_t ui32Off = (ui32Rs << 4) | ui32Rm;
				AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, bU ? int64_t( ui32Off ) : -int64_t( ui32Off ), bP, bP ? bW : true, false, ui32Size, bLoad ? MX_DAS_READ : MX_DAS_WRITE );
				if ( ui32Rn == MX_R_SP && (!bP || bW) ) {
					diInstr.i64StackChange = bU ? int64_t( ui32Off ) : -int64_t( ui32Off );
					diInstr.bStackKnown = true;
				}
			}
			else {
				AddMem( _sState, ui32Rn, ui32Rm, 0, bP, bP ? bW : true, !bU, ui32Size, bLoad ? MX_DAS_READ : MX_DAS_WRITE );
				if ( ui32Rs ) { Reserved( _sState ); }
			}
			if ( !bP && bW ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			if ( (!bP || bW) && (ui32Rn == MX_R_PC || (bLoad && (ui32Rn == ui32Rd || (bDouble && ui32Rn == ((ui32Rd + 1) & 15))))) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			if ( !bI && ui32Rm == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			if ( bLoad && ui32Rd == MX_R_PC ) {
				diInstr.ui8Flow = MX_DFL_JUMP;
				diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
				diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE;
			}
			return;
		}

		if ( Bits( ui32W, 24, 23 ) == 2 && !bS ) {
			if ( bImm ) {
				if ( !Bit( ui32W, 21 ) ) {
					Undefined( _sState );
					return;
				}
				const bool bR = Bit( ui32W, 22 );
				const uint32_t ui32Mask = Bits( ui32W, 19, 16 );
				if ( !bR && !ui32Mask ) {
					const uint32_t ui32Hint = ui32W & 0xFF;
					static const uint16_t ui16Hints[5] = { MX_M_NOP, MX_M_YIELD, MX_M_WFE, MX_M_WFI, MX_M_SEV };
					Set( _sState, ui32Hint < 5 ? ui16Hints[ui32Hint] : uint16_t( MX_M_NOP ), MX_F_NONE, MX_I_6K, ui32Hint == 0 || ui32Hint >= 5 ? MX_DG_NOP : MX_DG_SYSTEM );
					if ( ui32Hint >= 5 ) { AddImm( _sState, ui32Hint, 8 ); }
					if ( ui32Hint == 3 || ui32Hint == 2 ) {
						diInstr.ui32Effects |= MX_DEF_WAIT;
						diInstr.ui64Groups |= MX_DG_POWER;
					}
					if ( Bits( ui32W, 15, 8 ) != 0xF0 ) { Reserved( _sState ); }
					return;
				}
				Set( _sState, MX_M_MSR, MX_F_MSR, MX_I_4, MX_DG_SYSTEM | MX_DG_FLAGS );
				AddReg( _sState, bR ? MX_R_SPSR : MX_R_CPSR, MX_DAS_WRITE );
				AddOption( _sState, MX_OK_PSR_FIELDS, ui32Mask );
				AddImm( _sState, ExpandImmediate( ui32W & 0xFFF ), 32 );
				if ( bR || (ui32Mask & 7) ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED; }
				if ( Bits( ui32W, 15, 12 ) != 15 ) { Reserved( _sState ); }
				if ( !ui32Mask ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				return;
			}
			const uint32_t ui32Op2 = Bits( ui32W, 6, 4 );
			const uint32_t ui32Op1 = Bits( ui32W, 22, 21 );
			if ( Bit( ui32W, 7 ) ) {
				if ( Bit( ui32W, 4 ) ) {
					Undefined( _sState );
					return;
				}
				const uint32_t ui32Xy = Bits( ui32W, 6, 5 );
				switch ( ui32Op1 ) {
					case 0 : {
						static const uint16_t ui16Mn[4] = { MX_M_SMLABB, MX_M_SMLATB, MX_M_SMLABT, MX_M_SMLATT };
						Set( _sState, ui16Mn[ui32Xy], MX_F_MLA, MX_I_5TE, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_MULTIPLY_ACCUMULATE | MX_DG_DSP );
						AddReg( _sState, ui32Rn, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddReg( _sState, ui32Rs, MX_DAS_READ );
						AddReg( _sState, ui32Rd, MX_DAS_READ );
						diInstr.ui64FlagsWritten |= MX_DSF_SATURATION;
						break;
					}
					case 1 : {
						const bool bMul = Bit( ui32W, 5 );
						const bool bTop = Bit( ui32W, 6 );
						Set( _sState, bMul ? (bTop ? MX_M_SMULWT : MX_M_SMULWB) : (bTop ? MX_M_SMLAWT : MX_M_SMLAWB), bMul ? MX_F_MUL : MX_F_MLA, MX_I_5TE,
							MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_DSP | (bMul ? uint64_t( 0 ) : uint64_t( MX_DG_MULTIPLY_ACCUMULATE )) );
						AddReg( _sState, ui32Rn, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddReg( _sState, ui32Rs, MX_DAS_READ );
						if ( !bMul ) {
							AddReg( _sState, ui32Rd, MX_DAS_READ );
							diInstr.ui64FlagsWritten |= MX_DSF_SATURATION;
						}
						else if ( ui32Rd ) { Reserved( _sState ); }
						break;
					}
					case 2 : {
						static const uint16_t ui16Mn[4] = { MX_M_SMLALBB, MX_M_SMLALTB, MX_M_SMLALBT, MX_M_SMLALTT };
						Set( _sState, ui16Mn[ui32Xy], MX_F_MULL, MX_I_5TE, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_MULTIPLY_ACCUMULATE | MX_DG_DSP );
						AddReg( _sState, ui32Rd, MX_DAS_READ_WRITE );
						AddReg( _sState, ui32Rn, MX_DAS_READ_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddReg( _sState, ui32Rs, MX_DAS_READ );
						break;
					}
					default : {
						static const uint16_t ui16Mn[4] = { MX_M_SMULBB, MX_M_SMULTB, MX_M_SMULBT, MX_M_SMULTT };
						Set( _sState, ui16Mn[ui32Xy], MX_F_MUL, MX_I_5TE, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_DSP );
						AddReg( _sState, ui32Rn, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddReg( _sState, ui32Rs, MX_DAS_READ );
						if ( ui32Rd ) { Reserved( _sState ); }
						break;
					}
				}
				return;
			}
			switch ( ui32Op2 ) {
				case 0 : {
					if ( !(ui32Op1 & 1) ) {
						Set( _sState, MX_M_MRS, MX_F_MRS, MX_I_4, MX_DG_SYSTEM | MX_DG_FLAGS );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, (ui32Op1 & 2) ? MX_R_SPSR : MX_R_CPSR, MX_DAS_READ );
						if ( ui32Op1 & 2 ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED; }
						if ( ui32Rn != 15 || (ui32W & 0xFFF) ) { Reserved( _sState ); }
					}
					else {
						const uint32_t ui32Mask = ui32Rn;
						Set( _sState, MX_M_MSR, MX_F_MSR, MX_I_4, MX_DG_SYSTEM | MX_DG_FLAGS );
						AddReg( _sState, (ui32Op1 & 2) ? MX_R_SPSR : MX_R_CPSR, MX_DAS_WRITE );
						AddOption( _sState, MX_OK_PSR_FIELDS, ui32Mask );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						if ( (ui32Op1 & 2) || (ui32Mask & 7) ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED; }
						if ( ui32Rd != 15 || Bits( ui32W, 11, 8 ) ) { Reserved( _sState ); }
						if ( !ui32Mask ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
					}
					return;
				}
				case 1 : {
					if ( ui32Op1 == 1 ) {
						Set( _sState, MX_M_BX, MX_F_BX, MX_I_4T, MX_DG_BRANCH );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						if ( ui32Rm == MX_R_LR ) { diInstr.ui8Flow = MX_DFL_RETURN; }
						else if ( ui32Rm == MX_R_PC ) {
							diInstr.ui8Flow = MX_DFL_JUMP;
							AddTarget( diInstr, _sState.ui32Pc );
							diInstr.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
						}
						else {
							diInstr.ui8Flow = MX_DFL_JUMP;
							diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
						}
						diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
						if ( (ui32W & 0x000FFF00) != 0x000FFF00 ) { Reserved( _sState ); }
						return;
					}
					if ( ui32Op1 == 3 ) {
						Set( _sState, MX_M_CLZ, MX_F_CLZ, MX_I_5T, MX_DG_BIT );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						if ( ui32Rn != 15 || ui32Rs != 15 ) { Reserved( _sState ); }
						return;
					}
					break;
				}
				case 2 : {
					if ( ui32Op1 == 1 ) {
						Set( _sState, MX_M_BXJ, MX_F_BX, MX_I_6, MX_DG_BRANCH | MX_DG_RARE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						diInstr.ui8Flow = MX_DFL_JUMP;
						diInstr.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_INTERWORKING;
						if ( (ui32W & 0x000FFF00) != 0x000FFF00 ) { Reserved( _sState ); }
						return;
					}
					break;
				}
				case 3 : {
					if ( ui32Op1 == 1 ) {
						Set( _sState, MX_M_BLX, MX_F_BX, MX_I_5T, MX_DG_BRANCH );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						diInstr.ui8Flow = MX_DFL_CALL;
						diInstr.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_LINK | MX_DFF_INTERWORKING;
						AddWritten( diInstr, Register( MX_R_LR ) );
						if ( ui32Rm == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
						if ( (ui32W & 0x000FFF00) != 0x000FFF00 ) { Reserved( _sState ); }
						return;
					}
					break;
				}
				case 5 : {
					static const uint16_t ui16Mn[4] = { MX_M_QADD, MX_M_QSUB, MX_M_QDADD, MX_M_QDSUB };
					Set( _sState, ui16Mn[ui32Op1], MX_F_QADD, MX_I_5TE, MX_DG_ARITHMETIC | MX_DG_SATURATING | MX_DG_DSP );
					AddReg( _sState, ui32Rd, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddReg( _sState, ui32Rn, MX_DAS_READ );
					diInstr.ui64FlagsWritten |= MX_DSF_SATURATION;
					if ( ui32Rs ) { Reserved( _sState ); }
					return;
				}
				case 7 : {
					if ( ui32Op1 == 1 ) {
						Set( _sState, MX_M_BKPT, MX_F_BKPT, MX_I_5T, MX_DG_DEBUG | MX_DG_INTERRUPT );
						AddImm( _sState, (Bits( ui32W, 19, 8 ) << 4) | ui32Rm, 16 );
						diInstr.ui8Flow = MX_DFL_INTERRUPT;
						diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
						if ( Bits( ui32W, 31, 28 ) != 14 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
						return;
					}
					break;
				}
				default : {}
			}
			Undefined( _sState );
			return;
		}

		const uint16_t ui16Mn = g_ui16DataOps[ui32Op];
		const bool bCompare = ui32Op >= 8 && ui32Op <= 11;
		const bool bMove = ui32Op == 13 || ui32Op == 15;
		const bool bArith = (ui32Op >= 2 && ui32Op <= 7) || ui32Op == 10 || ui32Op == 11;
		uint64_t ui64Groups = bCompare ? MX_DG_COMPARE : (bArith ? MX_DG_ARITHMETIC : (bMove ? MX_DG_MOVE : MX_DG_LOGIC));
		uint8_t ui8Form = bCompare ? MX_F_DP_CMP : (bMove ? MX_F_DP_MOV : MX_F_DP);
		uint16_t ui16Final = ui16Mn;
		const uint32_t ui32ShiftType = Bits( ui32W, 6, 5 );
		const uint32_t ui32ShiftImm = Bits( ui32W, 11, 7 );
		const bool bRegShift = !bImm && Bit( ui32W, 4 );
		if ( ui32Op == 13 && !bImm && (bRegShift || ui32ShiftImm || ui32ShiftType) ) {
			static const uint16_t ui16Shifts[4] = { MX_M_LSL, MX_M_LSR, MX_M_ASR, MX_M_ROR };
			ui16Final = (ui32ShiftType == 3 && !bRegShift && !ui32ShiftImm) ? uint16_t( MX_M_RRX ) : ui16Shifts[ui32ShiftType];
			ui8Form = MX_F_SHIFT;
			ui64Groups = (ui32ShiftType == 3) ? MX_DG_ROTATE : MX_DG_SHIFT;
		}
		Set( _sState, ui16Final, ui8Form, MX_I_4, ui64Groups );
		if ( !bCompare ) { AddReg( _sState, ui32Rd, MX_DAS_WRITE ); }
		if ( !bMove ) { AddReg( _sState, ui32Rn, MX_DAS_READ ); }
		if ( bImm ) {
			const uint32_t ui32Value = ExpandImmediate( ui32W & 0xFFF );
			const uint8_t ui8Op = AddImm( _sState, ui32Value, 32 );
			diInstr.oOperands[ui8Op].ui8ValueBytes = 1;
			if ( ui32Rn == MX_R_PC && (ui32Op == 4 || ui32Op == 2) ) {
				const uint32_t ui32Addr = (ui32Op == 4) ? _sState.ui32Pc + ui32Value : _sState.ui32Pc - ui32Value;
				MX_DIS_OPERAND doAddr;
				doAddr.ui8Kind = MX_DOK_IMMEDIATE;
				doAddr.ui64Value = ui32Addr;
				doAddr.ui32SizeBits = 32;
				doAddr.ui8ValueBytes = 4;
				doAddr.ui32Flags = MX_DOF_IMPLICIT | MX_DOF_ADDRESS_ONLY;
				AddOperand( diInstr, doAddr );
				diInstr.ui64Groups |= MX_DG_ADDRESS;
			}
		}
		else if ( ui8Form == MX_F_SHIFT ) {
			AddReg( _sState, ui32Rm, MX_DAS_READ );
			if ( bRegShift ) { AddReg( _sState, ui32Rs, MX_DAS_READ ); }
			else if ( ui16Final != MX_M_RRX ) { AddImm( _sState, ui32ShiftImm ? ui32ShiftImm : 32, 8, MX_DOF_SHIFT_COUNT ); }
			const uint8_t ui8Last = uint8_t( diInstr.ui8OperandCount - 1 );
			(void)ui8Last;
		}
		else {
			const uint8_t ui8Op = AddReg( _sState, ui32Rm, MX_DAS_READ );
			AddShift( _sState, ui8Op, ui32ShiftType, ui32ShiftImm, bRegShift ? ui32Rs : MX_DV_NO_REGISTER );
		}
		if ( bRegShift && (ui32Rd == MX_R_PC || ui32Rn == MX_R_PC || ui32Rm == MX_R_PC || ui32Rs == MX_R_PC) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
		if ( bMove && ui32Rn ) { Reserved( _sState ); }
		if ( bCompare && ui32Rd ) { Reserved( _sState ); }
		const bool bShiftCarry = !bImm ? (bRegShift || ui32ShiftImm || ui32ShiftType) : ((ui32W & 0xF00) != 0);
		if ( bS ) {
			diInstr.ui64FlagsWritten |= MX_DSF_NEGATIVE | MX_DSF_ZERO;
			if ( bArith ) { diInstr.ui64FlagsWritten |= MX_DSF_CARRY | MX_DSF_OVERFLOW; }
			else if ( bShiftCarry ) { diInstr.ui64FlagsWritten |= MX_DSF_CARRY; }
		}
		if ( ui32Op == 5 || ui32Op == 6 || ui32Op == 7 ) { diInstr.ui64FlagsRead |= MX_DSF_CARRY; }
		if ( !bImm && !bRegShift && ui32ShiftType == 3 && !ui32ShiftImm ) { diInstr.ui64FlagsRead |= MX_DSF_CARRY; }
		if ( !bCompare && ui32Rd == MX_R_PC ) {
			if ( bS ) {
				diInstr.ui8Flow = MX_DFL_RETURN_INTERRUPT;
				diInstr.ui64Groups |= MX_DG_PRIVILEGED;
				diInstr.ui64FlagsWritten = 0;
				AddRead( diInstr, Register( MX_R_SPSR ) );
				AddWritten( diInstr, Register( MX_R_CPSR ) );
			}
			else if ( ui32Op == 13 && !bImm && ui32Rm == MX_R_LR && !bRegShift && !ui32ShiftImm && !ui32ShiftType ) { diInstr.ui8Flow = MX_DFL_RETURN; }
			else {
				diInstr.ui8Flow = MX_DFL_JUMP;
				diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
				if ( ui32Op == 4 && !bImm && ui32Rn == MX_R_PC && !bRegShift ) { diInstr.ui32FlowFlags |= MX_DFF_TABLE; }
			}
		}
		if ( ui32Rd == MX_R_SP && !bCompare && bImm && ui32Rn == MX_R_SP && (ui32Op == 4 || ui32Op == 2) ) {
			const int64_t i64V = int64_t( ExpandImmediate( ui32W & 0xFFF ) );
			diInstr.i64StackChange = ui32Op == 4 ? i64V : -i64V;
			diInstr.bStackKnown = true;
			diInstr.ui64Groups |= MX_DG_STACK;
		}
		else if ( ui32Rd == MX_R_SP && !bCompare ) { diInstr.ui64Groups |= MX_DG_STACK; }
	}

	/**
	 * Decodes the media instructions (bits 27-25 are 011 and bit 4 is 1).
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::DecodeArmMedia( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const uint32_t ui32Op1 = Bits( ui32W, 24, 20 ), ui32Op2 = Bits( ui32W, 7, 5 );
		const uint32_t ui32Rn = Bits( ui32W, 19, 16 ), ui32Rd = Bits( ui32W, 15, 12 ), ui32Rs = Bits( ui32W, 11, 8 ), ui32Rm = Bits( ui32W, 3, 0 );
		auto fThree = [&]( uint16_t _ui16Mn, uint64_t _ui64Groups ) {
			Set( _sState, _ui16Mn, MX_F_MEDIA3, MX_I_6, _ui64Groups );
			AddReg( _sState, ui32Rd, MX_DAS_WRITE );
			AddReg( _sState, ui32Rn, MX_DAS_READ );
			AddReg( _sState, ui32Rm, MX_DAS_READ );
			if ( ui32Rs != 15 ) { Reserved( _sState ); }
			if ( ui32Rd == MX_R_PC || ui32Rn == MX_R_PC || ui32Rm == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
		};
		switch ( ui32Op1 >> 3 ) {
			case 0 : {
				const uint32_t ui32Pre = ui32Op1 & 7;
				static const int8_t i8Pre[8] = { -1, 0, 1, 2, -1, 3, 4, 5 };
				static const int8_t i8Ops[8] = { 0, 1, 2, 3, 4, -1, -1, 5 };
				if ( i8Pre[ui32Pre] < 0 || i8Ops[ui32Op2] < 0 ) { break; }
				fThree( g_ui16Parallel[i8Pre[ui32Pre]][i8Ops[ui32Op2]], MX_DG_ARITHMETIC | MX_DG_VECTOR | MX_DG_VECTOR_INTEGER | (ui32Pre == 2 || ui32Pre == 6 ? uint64_t( MX_DG_SATURATING ) : uint64_t( 0 )) );
				if ( ui32Pre == 1 || ui32Pre == 5 ) { diInstr.ui64FlagsWritten |= MX_DSF_GE; }
				return;
			}
			case 1 : {
				const uint32_t ui32Low = ui32Op1 & 7;
				if ( !(ui32Op2 & 1) ) {
					if ( ui32Low == 0 ) {
						const bool bTb = Bit( ui32W, 6 );
						Set( _sState, bTb ? MX_M_PKHTB : MX_M_PKHBT, MX_F_PKH, MX_I_6, MX_DG_MOVE | MX_DG_SHIFT );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rn, MX_DAS_READ );
						const uint8_t ui8Op = AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddShift( _sState, ui8Op, bTb ? 2 : 0, Bits( ui32W, 11, 7 ), MX_DV_NO_REGISTER );
						return;
					}
					if ( (ui32Low & 6) == 2 || (ui32Low & 6) == 6 ) {
						const bool bU = (ui32Low & 4) != 0;
						Set( _sState, bU ? MX_M_USAT : MX_M_SSAT, MX_F_SAT, MX_I_6, MX_DG_ARITHMETIC | MX_DG_SATURATING );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddOption( _sState, MX_OK_SATURATE, Bits( ui32W, 20, 16 ) + (bU ? 0 : 1) );
						const uint8_t ui8Op = AddReg( _sState, ui32Rm, MX_DAS_READ );
						AddShift( _sState, ui8Op, Bit( ui32W, 6 ) ? 2 : 0, Bits( ui32W, 11, 7 ), MX_DV_NO_REGISTER );
						diInstr.ui64FlagsWritten |= MX_DSF_SATURATION;
						return;
					}
					break;
				}
				switch ( (ui32Low << 3) | ui32Op2 ) {
					case (0 << 3) | 3 : {}
					case (2 << 3) | 3 : {}
					case (3 << 3) | 3 : {}
					case (4 << 3) | 3 : {}
					case (6 << 3) | 3 : {}
					case (7 << 3) | 3 : {
						static const uint16_t ui16Acc[8] = { MX_M_SXTAB16, MX_M_INVALID, MX_M_SXTAB, MX_M_SXTAH, MX_M_UXTAB16, MX_M_INVALID, MX_M_UXTAB, MX_M_UXTAH };
						static const uint16_t ui16Ext[8] = { MX_M_SXTB16, MX_M_INVALID, MX_M_SXTB, MX_M_SXTH, MX_M_UXTB16, MX_M_INVALID, MX_M_UXTB, MX_M_UXTH };
						const bool bAcc = ui32Rn != 15;
						Set( _sState, bAcc ? ui16Acc[ui32Low] : ui16Ext[ui32Low], bAcc ? MX_F_EXTA : MX_F_EXT, MX_I_6, MX_DG_CONVERT | (bAcc ? uint64_t( MX_DG_ARITHMETIC ) : uint64_t( 0 )) );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						if ( bAcc ) { AddReg( _sState, ui32Rn, MX_DAS_READ ); }
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						const uint32_t ui32Rot = Bits( ui32W, 11, 10 );
						if ( ui32Rot ) { AddOption( _sState, MX_OK_ROTATE, ui32Rot * 8 ); }
						if ( Bits( ui32W, 9, 8 ) ) { Reserved( _sState ); }
						if ( ui32Rd == MX_R_PC || ui32Rm == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
						return;
					}
					case (0 << 3) | 5 : {
						fThree( MX_M_SEL, MX_DG_MOVE | MX_DG_VECTOR | MX_DG_VECTOR_INTEGER );
						diInstr.ui64FlagsRead |= MX_DSF_GE;
						return;
					}
					case (2 << 3) | 1 : {}
					case (6 << 3) | 1 : {
						const bool bU = ui32Low == 6;
						Set( _sState, bU ? MX_M_USAT16 : MX_M_SSAT16, MX_F_SAT16, MX_I_6, MX_DG_ARITHMETIC | MX_DG_SATURATING | MX_DG_VECTOR | MX_DG_VECTOR_INTEGER );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddOption( _sState, MX_OK_SATURATE, Bits( ui32W, 19, 16 ) + (bU ? 0 : 1) );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						diInstr.ui64FlagsWritten |= MX_DSF_SATURATION;
						if ( ui32Rs != 15 ) { Reserved( _sState ); }
						return;
					}
					case (3 << 3) | 1 : {}
					case (3 << 3) | 5 : {}
					case (7 << 3) | 5 : {
						const uint16_t ui16Mn = ui32Low == 7 ? MX_M_REVSH : (ui32Op2 == 1 ? MX_M_REV : MX_M_REV16);
						Set( _sState, ui16Mn, MX_F_REV, MX_I_6, MX_DG_MOVE );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm, MX_DAS_READ );
						if ( ui32Rn != 15 || ui32Rs != 15 ) { Reserved( _sState ); }
						return;
					}
					default : {}
				}
				break;
			}
			case 2 : {
				const uint32_t ui32Low = ui32Op1 & 7;
				const bool bX = Bit( ui32W, 5 );
				if ( ui32Low == 0 && ui32Op2 < 4 ) {
					const bool bSub = (ui32Op2 & 2) != 0;
					const bool bAcc = ui32Rd != 15;
					uint16_t ui16Mn;
					if ( bSub ) { ui16Mn = bAcc ? (bX ? MX_M_SMLSDX : MX_M_SMLSD) : (bX ? MX_M_SMUSDX : MX_M_SMUSD); }
					else { ui16Mn = bAcc ? (bX ? MX_M_SMLADX : MX_M_SMLAD) : (bX ? MX_M_SMUADX : MX_M_SMUAD); }
					Set( _sState, ui16Mn, bAcc ? MX_F_MEDIA_MLA : MX_F_MEDIA_MUL, MX_I_6, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_DSP | (bAcc ? uint64_t( MX_DG_MULTIPLY_ACCUMULATE ) : uint64_t( 0 )) );
					AddReg( _sState, ui32Rn, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddReg( _sState, ui32Rs, MX_DAS_READ );
					if ( bAcc ) { AddReg( _sState, ui32Rd, MX_DAS_READ ); }
					if ( !bSub || bAcc ) { diInstr.ui64FlagsWritten |= MX_DSF_SATURATION; }
					return;
				}
				if ( ui32Low == 4 && ui32Op2 < 4 ) {
					const bool bSub = (ui32Op2 & 2) != 0;
					Set( _sState, bSub ? (bX ? MX_M_SMLSLDX : MX_M_SMLSLD) : (bX ? MX_M_SMLALDX : MX_M_SMLALD), MX_F_MEDIA_MLAL, MX_I_6,
						MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_MULTIPLY_ACCUMULATE | MX_DG_DSP );
					AddReg( _sState, ui32Rd, MX_DAS_READ_WRITE );
					AddReg( _sState, ui32Rn, MX_DAS_READ_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddReg( _sState, ui32Rs, MX_DAS_READ );
					return;
				}
				if ( ui32Low == 5 && (ui32Op2 < 2 || ui32Op2 >= 6) ) {
					const bool bSub = ui32Op2 >= 6;
					const bool bAcc = ui32Rd != 15;
					uint16_t ui16Mn;
					if ( bSub ) { ui16Mn = bX ? MX_M_SMMLSR : MX_M_SMMLS; }
					else if ( bAcc ) { ui16Mn = bX ? MX_M_SMMLAR : MX_M_SMMLA; }
					else { ui16Mn = bX ? MX_M_SMMULR : MX_M_SMMUL; }
					const bool bFour = bSub || bAcc;
					Set( _sState, ui16Mn, bFour ? MX_F_MEDIA_MLA : MX_F_MEDIA_MUL, MX_I_6, MX_DG_ARITHMETIC | MX_DG_MULTIPLY | MX_DG_DSP | (bFour ? uint64_t( MX_DG_MULTIPLY_ACCUMULATE ) : uint64_t( 0 )) );
					AddReg( _sState, ui32Rn, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddReg( _sState, ui32Rs, MX_DAS_READ );
					if ( bFour ) { AddReg( _sState, ui32Rd, MX_DAS_READ ); }
					if ( bSub && ui32Rd == 15 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
					return;
				}
				break;
			}
			default : {
				if ( ui32Op1 == 0x18 && ui32Op2 == 0 ) {
					const bool bAcc = ui32Rd != 15;
					Set( _sState, bAcc ? MX_M_USADA8 : MX_M_USAD8, bAcc ? MX_F_MEDIA_MLA : MX_F_MEDIA_MUL, MX_I_6, MX_DG_ARITHMETIC | MX_DG_VECTOR | MX_DG_VECTOR_INTEGER );
					AddReg( _sState, ui32Rn, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm, MX_DAS_READ );
					AddReg( _sState, ui32Rs, MX_DAS_READ );
					if ( bAcc ) { AddReg( _sState, ui32Rd, MX_DAS_READ ); }
					return;
				}
				if ( ui32Op1 == 0x1F && ui32Op2 == 7 && Bits( ui32W, 31, 28 ) == 14 ) {
					Set( _sState, MX_M_UDF, MX_F_UDF, MX_I_4, MX_DG_INTERRUPT );
					AddImm( _sState, (Bits( ui32W, 19, 8 ) << 4) | ui32Rm, 16 );
					diInstr.ui8Flow = MX_DFL_EXCEPTION;
					diInstr.ui32Effects |= MX_DEF_ALWAYS_FAULTS;
					return;
				}
			}
		}
		Undefined( _sState );
	}

	/**
	 * Decodes coprocessor instructions and VFP (bits 27-26 are 11).
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::DecodeArmCoprocessor( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const bool bUncond = (ui32W >> 28) == 15;
		const uint32_t ui32Cp = Bits( ui32W, 11, 8 );
		if ( Bits( ui32W, 27, 24 ) == 15 ) {
			if ( bUncond ) {
				Undefined( _sState );
				return;
			}
			Set( _sState, MX_M_SVC, MX_F_SVC, MX_I_4, MX_DG_INTERRUPT | MX_DG_SYSTEM );
			AddImm( _sState, ui32W & 0x00FFFFFF, 32 );
			diInstr.ui8Flow = MX_DFL_INTERRUPT;
			diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
			return;
		}
		if ( ui32Cp == 10 || ui32Cp == 11 ) {
			if ( bUncond || !DecodeVfp( _sState ) ) { Undefined( _sState ); }
			return;
		}
		const uint32_t ui32Rn = Bits( ui32W, 19, 16 ), ui32Rd = Bits( ui32W, 15, 12 ), ui32Rm = Bits( ui32W, 3, 0 );
		auto fPriv = [&]( uint32_t _ui32CRn, uint32_t _ui32Opc1, uint32_t _ui32CRm, uint32_t _ui32Opc2 ) {
			if ( ui32Cp != 15 ) { return; }
			diInstr.ui64Groups |= MX_DG_SYSTEM;
			if ( _ui32CRn == 7 ) { diInstr.ui64Groups |= MX_DG_CACHE; }
			const bool bUser = (_ui32CRn == 13 && _ui32Opc1 == 0 && _ui32CRm == 0 && (_ui32Opc2 == 2 || _ui32Opc2 == 3)) ||
				(_ui32CRn == 7 && _ui32Opc1 == 0 && ((_ui32CRm == 10 && (_ui32Opc2 == 4 || _ui32Opc2 == 5)) || (_ui32CRm == 5 && _ui32Opc2 == 4)));
			if ( _ui32CRn == 7 && _ui32Opc1 == 0 && ((_ui32CRm == 10 && (_ui32Opc2 == 4 || _ui32Opc2 == 5)) || (_ui32CRm == 5 && _ui32Opc2 == 4)) ) { diInstr.ui64Groups |= MX_DG_BARRIER; }
			if ( !bUser ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED; }
		};
		if ( Bits( ui32W, 27, 25 ) == 6 ) {
			if ( Bits( ui32W, 24, 21 ) == 2 ) {
				const bool bL = Bit( ui32W, 20 );
				Set( _sState, bL ? (bUncond ? MX_M_MRRC2 : MX_M_MRRC) : (bUncond ? MX_M_MCRR2 : MX_M_MCRR), MX_F_MCRR, bUncond ? MX_I_6 : MX_I_5TE, MX_DG_COPROCESSOR );
				AddOption( _sState, MX_OK_COPROCESSOR, ui32Cp );
				AddOption( _sState, MX_OK_OPCODE, Bits( ui32W, 7, 4 ) );
				AddReg( _sState, ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ );
				AddReg( _sState, ui32Rn, bL ? MX_DAS_WRITE : MX_DAS_READ );
				AddReg( _sState, MX_R_CR0 + ui32Rm, bL ? MX_DAS_READ : MX_DAS_WRITE );
				if ( ui32Cp == 15 ) { diInstr.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED; }
				if ( ui32Rd == MX_R_PC || ui32Rn == MX_R_PC || (bL && ui32Rd == ui32Rn) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				return;
			}
			const bool bP = Bit( ui32W, 24 ), bU = Bit( ui32W, 23 ), bN = Bit( ui32W, 22 ), bW = Bit( ui32W, 21 ), bL = Bit( ui32W, 20 );
			if ( !bP && !bU && !bW ) {
				Undefined( _sState );
				return;
			}
			uint16_t ui16Mn;
			if ( bL ) { ui16Mn = bUncond ? (bN ? MX_M_LDC2L : MX_M_LDC2) : (bN ? MX_M_LDCL : MX_M_LDC); }
			else { ui16Mn = bUncond ? (bN ? MX_M_STC2L : MX_M_STC2) : (bN ? MX_M_STCL : MX_M_STC); }
			Set( _sState, ui16Mn, MX_F_LDC, bUncond ? MX_I_5T : MX_I_4, MX_DG_COPROCESSOR | (bL ? MX_DG_LOAD : MX_DG_STORE) );
			AddOption( _sState, MX_OK_COPROCESSOR, ui32Cp );
			AddReg( _sState, MX_R_CR0 + ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ );
			const uint32_t ui32Off = (ui32W & 0xFF) * 4;
			if ( !bP && !bW ) {
				AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, 0, true, false, false, 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
				AddOption( _sState, MX_OK_LDC_OPTION, ui32W & 0xFF );
			}
			else {
				AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, bU ? int64_t( ui32Off ) : -int64_t( ui32Off ), bP, bW || !bP, false, 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
			}
			if ( ui32Cp == 15 ) { diInstr.ui64Groups |= MX_DG_SYSTEM | MX_DG_PRIVILEGED; }
			return;
		}
		const uint32_t ui32Opc2 = Bits( ui32W, 7, 5 );
		if ( !Bit( ui32W, 4 ) ) {
			Set( _sState, bUncond ? MX_M_CDP2 : MX_M_CDP, MX_F_CDP, bUncond ? MX_I_5T : MX_I_4, MX_DG_COPROCESSOR );
			AddOption( _sState, MX_OK_COPROCESSOR, ui32Cp );
			AddOption( _sState, MX_OK_OPCODE, Bits( ui32W, 23, 20 ) );
			AddReg( _sState, MX_R_CR0 + ui32Rd, MX_DAS_WRITE );
			AddReg( _sState, MX_R_CR0 + ui32Rn, MX_DAS_READ );
			AddReg( _sState, MX_R_CR0 + ui32Rm, MX_DAS_READ );
			AddOption( _sState, MX_OK_OPCODE, ui32Opc2 );
			fPriv( ui32Rn, Bits( ui32W, 23, 20 ), ui32Rm, ui32Opc2 );
			return;
		}
		const bool bL = Bit( ui32W, 20 );
		Set( _sState, bL ? (bUncond ? MX_M_MRC2 : MX_M_MRC) : (bUncond ? MX_M_MCR2 : MX_M_MCR), MX_F_MCR, bUncond ? MX_I_5T : MX_I_4, MX_DG_COPROCESSOR | MX_DG_MOVE );
		AddOption( _sState, MX_OK_COPROCESSOR, ui32Cp );
		AddOption( _sState, MX_OK_OPCODE, Bits( ui32W, 23, 21 ) );
		if ( bL && ui32Rd == MX_R_PC ) {
			AddReg( _sState, MX_R_APSR_NZCV, MX_DAS_WRITE );
			diInstr.ui64FlagsWritten |= MX_DSF_NEGATIVE | MX_DSF_ZERO | MX_DSF_CARRY | MX_DSF_OVERFLOW;
		}
		else { AddReg( _sState, ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ ); }
		AddReg( _sState, MX_R_CR0 + ui32Rn, bL ? MX_DAS_READ : MX_DAS_WRITE );
		AddReg( _sState, MX_R_CR0 + ui32Rm, MX_DAS_NONE );
		AddOption( _sState, MX_OK_OPCODE, ui32Opc2 );
		fPriv( ui32Rn, Bits( ui32W, 23, 21 ), ui32Rm, ui32Opc2 );
	}

	/**
	 * Decodes a VFP instruction.
	 *
	 * \param _sState The state.
	 * \return Returns true if the instruction is VFP.
	 **/
	bool CDisasmArm::DecodeVfp( MX_STATE &_sState ) const {
		const uint32_t ui32W = _sState.ui32Word;
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const bool bDouble = Bits( ui32W, 11, 8 ) == 11;
		const uint32_t ui32Fn = Bits( ui32W, 19, 16 ), ui32Fd = Bits( ui32W, 15, 12 ), ui32Fm = Bits( ui32W, 3, 0 );
		const uint32_t ui32D = Bit( ui32W, 22 ) ? 1 : 0, ui32N = Bit( ui32W, 7 ) ? 1 : 0, ui32M = Bit( ui32W, 5 ) ? 1 : 0;
		bool bV3 = false;
		auto fSingle = []( uint32_t _ui32F, uint32_t _ui32X ) { return MX_R_S0 + ((_ui32F << 1) | _ui32X); };
		auto fDouble = [&]( uint32_t _ui32F, uint32_t _ui32X ) {
			if ( _ui32X ) { bV3 = true; }
			return MX_R_D0 + ((_ui32X << 4) | _ui32F);
		};
		auto fV = [&]( bool _bDouble, uint32_t _ui32F, uint32_t _ui32X ) { return _bDouble ? fDouble( _ui32F, _ui32X ) : fSingle( _ui32F, _ui32X ); };
		auto fType = [&]( uint32_t _ui32Dst, uint32_t _ui32Src ) {
			diInstr.ui32Form |= (_ui32Dst << 8) | (_ui32Src << 12);
		};
		const uint32_t ui32Ft = bDouble ? MX_VT_F64 : MX_VT_F32;
		if ( Bits( ui32W, 27, 24 ) == 14 && !Bit( ui32W, 4 ) ) {
			const uint32_t ui32Opc = (Bit( ui32W, 23 ) ? 8 : 0) | (Bit( ui32W, 21 ) ? 4 : 0) | (Bit( ui32W, 20 ) ? 2 : 0) | (Bit( ui32W, 6 ) ? 1 : 0);
			if ( ui32Opc <= 8 ) {
				static const uint16_t ui16Mn[9] = { MX_M_VMLA, MX_M_VMLS, MX_M_VNMLS, MX_M_VNMLA, MX_M_VMUL, MX_M_VNMUL, MX_M_VADD, MX_M_VSUB, MX_M_VDIV };
				const bool bAcc = ui32Opc < 4;
				Set( _sState, ui16Mn[ui32Opc], MX_F_V3, MX_I_VFP2, MX_DG_FPU | MX_DG_ARITHMETIC | (ui32Opc == 8 ? uint64_t( MX_DG_DIVIDE ) : uint64_t( 0 )) | ((ui32Opc < 6) ? uint64_t( MX_DG_MULTIPLY ) : uint64_t( 0 )) | (bAcc ? uint64_t( MX_DG_MULTIPLY_ACCUMULATE ) : uint64_t( 0 )) );
				fType( ui32Ft, ui32Ft );
				AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), bAcc ? MX_DAS_READ_WRITE : MX_DAS_WRITE );
				AddReg( _sState, fV( bDouble, ui32Fn, ui32N ), MX_DAS_READ );
				AddReg( _sState, fV( bDouble, ui32Fm, ui32M ), MX_DAS_READ );
				AddRead( diInstr, Register( MX_R_FPSCR ) );
				if ( bV3 ) { _sState.ui8Isa = MX_I_VFP3; }
				return true;
			}
			if ( ui32Opc != 15 ) { return false; }
			const uint32_t ui32Ext = (ui32Fn << 1) | ui32N;
			switch ( ui32Ext ) {
				case 0 : {}
				case 1 : {}
				case 2 : {}
				case 3 : {
					static const uint16_t ui16Mn[4] = { MX_M_VMOV, MX_M_VABS, MX_M_VNEG, MX_M_VSQRT };
					Set( _sState, ui16Mn[ui32Ext], MX_F_V2, MX_I_VFP2, MX_DG_FPU | (ui32Ext == 0 ? MX_DG_MOVE : MX_DG_ARITHMETIC) );
					fType( ui32Ft, ui32Ft );
					AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), MX_DAS_WRITE );
					AddReg( _sState, fV( bDouble, ui32Fm, ui32M ), MX_DAS_READ );
					break;
				}
				case 8 : {}
				case 9 : {
					Set( _sState, ui32Ext == 8 ? MX_M_VCMP : MX_M_VCMPE, MX_F_V2, MX_I_VFP2, MX_DG_FPU | MX_DG_COMPARE );
					fType( ui32Ft, ui32Ft );
					AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), MX_DAS_READ );
					AddReg( _sState, fV( bDouble, ui32Fm, ui32M ), MX_DAS_READ );
					AddWritten( diInstr, Register( MX_R_FPSCR ) );
					break;
				}
				case 10 : {}
				case 11 : {
					Set( _sState, ui32Ext == 10 ? MX_M_VCMP : MX_M_VCMPE, MX_F_VCMPZ, MX_I_VFP2, MX_DG_FPU | MX_DG_COMPARE );
					fType( ui32Ft, ui32Ft );
					AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), MX_DAS_READ );
					AddImm( _sState, 0, 32 );
					AddWritten( diInstr, Register( MX_R_FPSCR ) );
					if ( ui32Fm || ui32M ) { Reserved( _sState ); }
					break;
				}
				case 15 : {
					Set( _sState, MX_M_VCVT, MX_F_VCVT, MX_I_VFP2, MX_DG_FPU | MX_DG_CONVERT );
					fType( bDouble ? MX_VT_F32 : MX_VT_F64, ui32Ft );
					AddReg( _sState, fV( !bDouble, ui32Fd, ui32D ), MX_DAS_WRITE );
					AddReg( _sState, fV( bDouble, ui32Fm, ui32M ), MX_DAS_READ );
					break;
				}
				case 16 : {}
				case 17 : {
					Set( _sState, MX_M_VCVT, MX_F_VCVT, MX_I_VFP2, MX_DG_FPU | MX_DG_CONVERT );
					fType( ui32Ft, ui32Ext == 16 ? MX_VT_U32 : MX_VT_S32 );
					AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), MX_DAS_WRITE );
					AddReg( _sState, fSingle( ui32Fm, ui32M ), MX_DAS_READ );
					break;
				}
				case 24 : {}
				case 25 : {}
				case 26 : {}
				case 27 : {
					const bool bZ = (ui32Ext & 1) != 0;
					Set( _sState, bZ ? MX_M_VCVT : MX_M_VCVTR, MX_F_VCVT, MX_I_VFP2, MX_DG_FPU | MX_DG_CONVERT );
					fType( ui32Ext < 26 ? MX_VT_U32 : MX_VT_S32, ui32Ft );
					AddReg( _sState, fSingle( ui32Fd, ui32D ), MX_DAS_WRITE );
					AddReg( _sState, fV( bDouble, ui32Fm, ui32M ), MX_DAS_READ );
					break;
				}
				default : { return false; }
			}
			AddRead( diInstr, Register( MX_R_FPSCR ) );
			if ( bV3 ) { _sState.ui8Isa = MX_I_VFP3; }
			return true;
		}
		if ( Bits( ui32W, 27, 24 ) == 14 ) {
			const uint32_t ui32Opc1 = Bits( ui32W, 23, 21 );
			const bool bL = Bit( ui32W, 20 );
			if ( !bDouble && ui32Opc1 == 0 ) {
				Set( _sState, MX_M_VMOV, MX_F_VMOV_SR, MX_I_VFP2, MX_DG_FPU | MX_DG_MOVE );
				if ( bL ) {
					AddReg( _sState, ui32Fd, MX_DAS_WRITE );
					AddReg( _sState, fSingle( ui32Fn, ui32N ), MX_DAS_READ );
				}
				else {
					AddReg( _sState, fSingle( ui32Fn, ui32N ), MX_DAS_WRITE );
					AddReg( _sState, ui32Fd, MX_DAS_READ );
				}
				if ( ui32W & 0x6F ) { Reserved( _sState ); }
				if ( ui32Fd == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				return true;
			}
			if ( !bDouble && ui32Opc1 == 7 ) {
				const uint32_t ui32Sys = MX_R_FPSID + ui32Fn;
				if ( bL ) {
					Set( _sState, MX_M_VMRS, MX_F_VMRS, MX_I_VFP2, MX_DG_FPU | MX_DG_MOVE | MX_DG_SYSTEM );
					if ( ui32Fd == MX_R_PC ) {
						AddReg( _sState, MX_R_APSR_NZCV, MX_DAS_WRITE );
						diInstr.ui64FlagsWritten |= MX_DSF_NEGATIVE | MX_DSF_ZERO | MX_DSF_CARRY | MX_DSF_OVERFLOW;
					}
					else { AddReg( _sState, ui32Fd, MX_DAS_WRITE ); }
					AddReg( _sState, ui32Sys, MX_DAS_READ );
				}
				else {
					Set( _sState, MX_M_VMSR, MX_F_VMSR, MX_I_VFP2, MX_DG_FPU | MX_DG_MOVE | MX_DG_SYSTEM );
					AddReg( _sState, ui32Sys, MX_DAS_WRITE );
					AddReg( _sState, ui32Fd, MX_DAS_READ );
					if ( ui32Fd == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				}
				if ( ui32Fn != 1 && ui32Fn != 0 ) { diInstr.ui64Groups |= MX_DG_PRIVILEGED; }
				if ( ui32W & 0xEF ) { Reserved( _sState ); }
				return true;
			}
			if ( bDouble && ui32Opc1 <= 1 ) {
				Set( _sState, MX_M_VMOV, MX_F_VMOV_DR, MX_I_VFP2, MX_DG_FPU | MX_DG_MOVE );
				const uint32_t ui32Dn = fDouble( ui32Fn, ui32N );
				if ( bL ) {
					AddReg( _sState, ui32Fd, MX_DAS_WRITE );
					const uint8_t ui8Op = AddReg( _sState, ui32Dn, MX_DAS_READ );
					diInstr.oOperands[ui8Op].i16Lane = int16_t( ui32Opc1 );
				}
				else {
					const uint8_t ui8Op = AddReg( _sState, ui32Dn, MX_DAS_READ_WRITE );
					diInstr.oOperands[ui8Op].i16Lane = int16_t( ui32Opc1 );
					AddReg( _sState, ui32Fd, MX_DAS_READ );
				}
				if ( ui32W & 0x6F ) { Reserved( _sState ); }
				if ( bV3 ) { _sState.ui8Isa = MX_I_VFP3; }
				return true;
			}
			return false;
		}
		if ( Bits( ui32W, 27, 21 ) == 0x62 ) {
			if ( Bits( ui32W, 7, 6 ) || !Bit( ui32W, 4 ) ) { return false; }
			const bool bL = Bit( ui32W, 20 );
			Set( _sState, MX_M_VMOV, bDouble ? MX_F_VMOV_RRD : MX_F_VMOV_RRS, MX_I_VFP2, MX_DG_FPU | MX_DG_MOVE );
			const uint32_t ui32Rt = ui32Fd, ui32Rt2 = ui32Fn;
			auto fRegs = [&]( uint8_t _ui8Access ) {
				if ( bDouble ) { AddReg( _sState, fDouble( ui32Fm, ui32M ), _ui8Access ); }
				else {
					const uint32_t ui32S = (ui32Fm << 1) | ui32M;
					AddReg( _sState, MX_R_S0 + ui32S, _ui8Access );
					AddReg( _sState, MX_R_S0 + ((ui32S + 1) & 31), _ui8Access );
					if ( ui32S == 31 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
				}
			};
			if ( bL ) {
				AddReg( _sState, ui32Rt, MX_DAS_WRITE );
				AddReg( _sState, ui32Rt2, MX_DAS_WRITE );
				fRegs( MX_DAS_READ );
				if ( ui32Rt == ui32Rt2 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			}
			else {
				fRegs( MX_DAS_WRITE );
				AddReg( _sState, ui32Rt, MX_DAS_READ );
				AddReg( _sState, ui32Rt2, MX_DAS_READ );
			}
			if ( ui32Rt == MX_R_PC || ui32Rt2 == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
			if ( bV3 ) { _sState.ui8Isa = MX_I_VFP3; }
			return true;
		}
		const bool bP = Bit( ui32W, 24 ), bU = Bit( ui32W, 23 ), bW = Bit( ui32W, 21 ), bL = Bit( ui32W, 20 );
		const uint32_t ui32Off = ui32W & 0xFF;
		const uint32_t ui32Rn = ui32Fn;
		if ( bP && !bW ) {
			Set( _sState, bL ? MX_M_VLDR : MX_M_VSTR, MX_F_VLDR, MX_I_VFP2, MX_DG_FPU | (bL ? MX_DG_LOAD : MX_DG_STORE) );
			fType( ui32Ft, ui32Ft );
			AddReg( _sState, fV( bDouble, ui32Fd, ui32D ), bL ? MX_DAS_WRITE : MX_DAS_READ );
			AddMem( _sState, ui32Rn, MX_DV_NO_REGISTER, bU ? int64_t( ui32Off * 4 ) : -int64_t( ui32Off * 4 ), true, false, false, bDouble ? 64 : 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
			if ( bV3 ) { _sState.ui8Isa = MX_I_VFP3; }
			return true;
		}
		const bool bIa = !bP && bU;
		const bool bDb = bP && !bU && bW;
		if ( !bIa && !bDb ) { return false; }
		const bool bX = bDouble && (ui32Off & 1);
		uint16_t ui16Mn;
		if ( bX ) { ui16Mn = bL ? (bIa ? MX_M_FLDMIAX : MX_M_FLDMDBX) : (bIa ? MX_M_FSTMIAX : MX_M_FSTMDBX); }
		else { ui16Mn = bL ? (bIa ? MX_M_VLDMIA : MX_M_VLDMDB) : (bIa ? MX_M_VSTMIA : MX_M_VSTMDB); }
		Set( _sState, ui16Mn, MX_F_VLDM, MX_I_VFP2, MX_DG_FPU | (bL ? MX_DG_LOAD : MX_DG_STORE) );
		const uint8_t ui8Base = AddReg( _sState, ui32Rn, bW ? MX_DAS_READ_WRITE : MX_DAS_READ );
		if ( bW ) { diInstr.oOperands[ui8Base].ui32Flags |= MX_DOF_WRITEBACK; }
		const uint32_t ui32First = bDouble ? ((ui32D << 4) | ui32Fd) : ((ui32Fd << 1) | ui32D);
		const uint32_t ui32Count = bDouble ? (ui32Off >> 1) : ui32Off;
		uint64_t ui64List = 0;
		for ( uint32_t I = 0; I < ui32Count && ui32First + I < 32; ++I ) { ui64List |= 1ULL << (ui32First + I); }
		AddList( _sState, bDouble ? MX_R_D0 : MX_R_S0, ui64List, bL ? MX_DAS_WRITE : MX_DAS_READ );
		if ( !ui32Count || ui32First + ui32Count > (bDouble ? 16U : 32U) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
		if ( bDouble && ui32First + ui32Count > 16 ) { _sState.ui8Isa = MX_I_VFP3; }
		if ( ui32Rn == MX_R_SP ) {
			diInstr.ui64Groups |= MX_DG_STACK;
			if ( bW ) {
				diInstr.i64StackChange = bU ? int64_t( ui32Off * 4 ) : -int64_t( ui32Off * 4 );
				diInstr.bStackKnown = true;
			}
		}
		if ( ui32Rn == MX_R_PC && bW ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
		return true;
	}

	/**
	 * Decodes a Thumb instruction.
	 *
	 * \param _sState The state.
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes.
	 **/
	void CDisasmArm::DecodeThumb( MX_STATE &_sState, const uint8_t * _pui8Bytes, size_t _sSize ) const {
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		const bool bBig = (diInstr.ui32Mode & MX_DM_BIG_ENDIAN) != 0;
		auto fHalf = [&]( size_t _sOff ) {
			return bBig ? ((uint32_t( _pui8Bytes[_sOff] ) << 8) | _pui8Bytes[_sOff+1]) : (uint32_t( _pui8Bytes[_sOff] ) | (uint32_t( _pui8Bytes[_sOff+1] ) << 8));
		};
		const uint32_t ui32H = fHalf( 0 );
		std::memcpy( diInstr.ui8Bytes, _pui8Bytes, 2 );
		diInstr.ui8Size = 2;
		diInstr.ui8Units = 1;
		diInstr.ui8OpcodeBytes = 2;
		diInstr.ui64NextAddress = _sState.ui64Address + 2;
		diInstr.ui32Opcode = ui32H;
		_sState.ui32Word = ui32H;
		const uint32_t ui32Rd = ui32H & 7, ui32Rm3 = Bits( ui32H, 5, 3 ), ui32Rn6 = Bits( ui32H, 8, 6 );
		const uint64_t ui64Nzcv = MX_DSF_NEGATIVE | MX_DSF_ZERO | MX_DSF_CARRY | MX_DSF_OVERFLOW;
		const uint32_t ui32Pc = _sState.ui32Pc;
		auto fFlags = [&]( uint64_t _ui64Flags ) { diInstr.ui64FlagsWritten |= _ui64Flags; };
		switch ( ui32H >> 13 ) {
			case 0 : {
				const uint32_t ui32Op = Bits( ui32H, 12, 11 );
				if ( ui32Op != 3 ) {
					const uint32_t ui32Imm = Bits( ui32H, 10, 6 );
					if ( ui32Op == 0 && ui32Imm == 0 ) {
						Set( _sState, MX_M_MOV, MX_F_T_ALU, MX_I_4T, MX_DG_MOVE );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm3, MX_DAS_READ );
						fFlags( MX_DSF_NEGATIVE | MX_DSF_ZERO );
						return;
					}
					static const uint16_t ui16Mn[3] = { MX_M_LSL, MX_M_LSR, MX_M_ASR };
					Set( _sState, ui16Mn[ui32Op], MX_F_T_SHIFT, MX_I_4T, MX_DG_SHIFT );
					AddReg( _sState, ui32Rd, MX_DAS_WRITE );
					AddReg( _sState, ui32Rm3, MX_DAS_READ );
					AddImm( _sState, ui32Imm ? ui32Imm : 32, 8, MX_DOF_SHIFT_COUNT );
					fFlags( MX_DSF_NEGATIVE | MX_DSF_ZERO | MX_DSF_CARRY );
					return;
				}
				const bool bSub = Bit( ui32H, 9 );
				const bool bImm = Bit( ui32H, 10 );
				Set( _sState, bSub ? MX_M_SUB : MX_M_ADD, bImm ? MX_F_T_ADDI3 : MX_F_T_ADD3, MX_I_4T, MX_DG_ARITHMETIC );
				AddReg( _sState, ui32Rd, MX_DAS_WRITE );
				AddReg( _sState, ui32Rm3, MX_DAS_READ );
				if ( bImm ) { AddImm( _sState, ui32Rn6, 8 ); }
				else { AddReg( _sState, ui32Rn6, MX_DAS_READ ); }
				fFlags( ui64Nzcv );
				return;
			}
			case 1 : {
				static const uint16_t ui16Mn[4] = { MX_M_MOV, MX_M_CMP, MX_M_ADD, MX_M_SUB };
				const uint32_t ui32Op = Bits( ui32H, 12, 11 );
				const uint32_t ui32R = Bits( ui32H, 10, 8 );
				Set( _sState, ui16Mn[ui32Op], MX_F_T_IMM8, MX_I_4T, ui32Op == 0 ? MX_DG_MOVE : (ui32Op == 1 ? MX_DG_COMPARE : MX_DG_ARITHMETIC) );
				AddReg( _sState, ui32R, ui32Op == 0 ? MX_DAS_WRITE : (ui32Op == 1 ? MX_DAS_READ : MX_DAS_READ_WRITE) );
				AddImm( _sState, ui32H & 0xFF, 8 );
				fFlags( ui32Op == 0 ? (MX_DSF_NEGATIVE | MX_DSF_ZERO) : ui64Nzcv );
				return;
			}
			case 2 : {
				if ( Bits( ui32H, 12, 10 ) == 0 ) {
					static const uint16_t ui16Mn[16] = { MX_M_AND, MX_M_EOR, MX_M_LSL, MX_M_LSR, MX_M_ASR, MX_M_ADC, MX_M_SBC, MX_M_ROR,
						MX_M_TST, MX_M_NEG, MX_M_CMP, MX_M_CMN, MX_M_ORR, MX_M_MUL, MX_M_BIC, MX_M_MVN };
					const uint32_t ui32Op = Bits( ui32H, 9, 6 );
					const bool bCmp = ui32Op == 8 || ui32Op == 10 || ui32Op == 11;
					uint64_t ui64G = MX_DG_LOGIC;
					if ( ui32Op >= 2 && ui32Op <= 4 ) { ui64G = MX_DG_SHIFT; }
					else if ( ui32Op == 7 ) { ui64G = MX_DG_ROTATE; }
					else if ( ui32Op == 5 || ui32Op == 6 || ui32Op == 9 ) { ui64G = MX_DG_ARITHMETIC; }
					else if ( bCmp ) { ui64G = MX_DG_COMPARE; }
					else if ( ui32Op == 13 ) { ui64G = MX_DG_ARITHMETIC | MX_DG_MULTIPLY; }
					else if ( ui32Op == 15 ) { ui64G = MX_DG_MOVE; }
					Set( _sState, ui16Mn[ui32Op], MX_F_T_ALU, MX_I_4T, ui64G );
					const bool bWriteOnly = ui32Op == 9 || ui32Op == 15;
					AddReg( _sState, ui32Rd, bCmp ? MX_DAS_READ : (bWriteOnly ? MX_DAS_WRITE : MX_DAS_READ_WRITE) );
					AddReg( _sState, ui32Rm3, MX_DAS_READ );
					if ( ui32Op == 9 ) { AddImm( _sState, 0, 8, MX_DOF_IMPLICIT ); }
					switch ( ui32Op ) {
						case 5 : {}
						case 6 : {
							diInstr.ui64FlagsRead |= MX_DSF_CARRY;
							fFlags( ui64Nzcv );
							break;
						}
						case 9 : {}
						case 10 : {}
						case 11 : {
							fFlags( ui64Nzcv );
							break;
						}
						case 2 : {}
						case 3 : {}
						case 4 : {}
						case 7 : {
							fFlags( MX_DSF_NEGATIVE | MX_DSF_ZERO | MX_DSF_CARRY );
							break;
						}
						default : {
							fFlags( MX_DSF_NEGATIVE | MX_DSF_ZERO );
						}
					}
					return;
				}
				if ( Bits( ui32H, 12, 10 ) == 1 ) {
					const uint32_t ui32Op = Bits( ui32H, 9, 8 );
					const uint32_t ui32D = (Bit( ui32H, 7 ) ? 8 : 0) | ui32Rd;
					const uint32_t ui32M = Bits( ui32H, 6, 3 );
					if ( ui32Op == 3 ) {
						const bool bLink = Bit( ui32H, 7 );
						Set( _sState, bLink ? MX_M_BLX : MX_M_BX, MX_F_T_BX, bLink ? MX_I_5T : MX_I_4T, MX_DG_BRANCH );
						AddReg( _sState, ui32M, MX_DAS_READ );
						if ( bLink ) {
							diInstr.ui8Flow = MX_DFL_CALL;
							diInstr.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_LINK;
							AddWritten( diInstr, Register( MX_R_LR ) );
							if ( ui32M == MX_R_PC ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
						}
						else if ( ui32M == MX_R_LR ) { diInstr.ui8Flow = MX_DFL_RETURN; }
						else if ( ui32M == MX_R_PC ) {
							diInstr.ui8Flow = MX_DFL_JUMP;
							AddTarget( diInstr, ui32Pc & ~3U );
							diInstr.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
							diInstr.ui32Effects |= MX_DEF_ISA_SWITCH;
							diInstr.ui32ModeAfter = diInstr.ui32Mode & ~uint32_t( MX_DM_THUMB );
						}
						else {
							diInstr.ui8Flow = MX_DFL_JUMP;
							diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
						}
						diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
						if ( ui32Rd ) { Reserved( _sState ); }
						return;
					}
					static const uint16_t ui16Mn[3] = { MX_M_ADD, MX_M_CMP, MX_M_MOV };
					Set( _sState, ui16Mn[ui32Op], MX_F_T_HI, MX_I_4T, ui32Op == 0 ? MX_DG_ARITHMETIC : (ui32Op == 1 ? MX_DG_COMPARE : MX_DG_MOVE) );
					AddReg( _sState, ui32D, ui32Op == 0 ? MX_DAS_READ_WRITE : (ui32Op == 1 ? MX_DAS_READ : MX_DAS_WRITE) );
					AddReg( _sState, ui32M, MX_DAS_READ );
					if ( ui32Op == 1 ) { fFlags( ui64Nzcv ); }
					if ( ui32Op != 2 && ui32D < 8 && ui32M < 8 ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
					if ( ui32Op == 1 && (ui32D == MX_R_PC || ui32M == MX_R_PC) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
					if ( ui32D == MX_R_PC && ui32Op != 1 ) {
						if ( ui32Op == 2 && ui32M == MX_R_LR ) { diInstr.ui8Flow = MX_DFL_RETURN; }
						else {
							diInstr.ui8Flow = MX_DFL_JUMP;
							diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
							if ( ui32Op == 0 ) { diInstr.ui32FlowFlags |= MX_DFF_TABLE; }
						}
					}
					if ( ui32D == MX_R_SP && ui32Op != 1 ) { diInstr.ui64Groups |= MX_DG_STACK; }
					if ( ui32Op == 2 && ui32D == 8 && ui32M == 8 ) { diInstr.ui64Groups |= MX_DG_NOP; }
					return;
				}
				if ( Bits( ui32H, 12, 11 ) == 1 ) {
					Set( _sState, MX_M_LDR, MX_F_T_LDR_PC, MX_I_4T, MX_DG_LOAD );
					AddReg( _sState, Bits( ui32H, 10, 8 ), MX_DAS_WRITE );
					AddMem( _sState, MX_R_PC, MX_DV_NO_REGISTER, int64_t( (ui32H & 0xFF) * 4 ), true, false, false, 32, MX_DAS_READ );
					return;
				}
				static const uint16_t ui16Mn[8] = { MX_M_STR, MX_M_STRH, MX_M_STRB, MX_M_LDRSB, MX_M_LDR, MX_M_LDRH, MX_M_LDRB, MX_M_LDRSH };
				static const uint32_t ui32Sizes[8] = { 32, 16, 8, 8, 32, 16, 8, 16 };
				const uint32_t ui32Op = Bits( ui32H, 11, 9 );
				const bool bLoad = ui32Op >= 3;
				Set( _sState, ui16Mn[ui32Op], MX_F_T_LS_REG, MX_I_4T, bLoad ? MX_DG_LOAD : MX_DG_STORE );
				AddReg( _sState, ui32Rd, bLoad ? MX_DAS_WRITE : MX_DAS_READ );
				AddMem( _sState, ui32Rm3, ui32Rn6, 0, true, false, false, ui32Sizes[ui32Op], bLoad ? MX_DAS_READ : MX_DAS_WRITE );
				return;
			}
			case 3 : {
				const bool bByte = Bit( ui32H, 12 ), bL = Bit( ui32H, 11 );
				const uint32_t ui32Imm = Bits( ui32H, 10, 6 );
				Set( _sState, bL ? (bByte ? MX_M_LDRB : MX_M_LDR) : (bByte ? MX_M_STRB : MX_M_STR), MX_F_T_LS_IMM, MX_I_4T, bL ? MX_DG_LOAD : MX_DG_STORE );
				AddReg( _sState, ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ );
				AddMem( _sState, ui32Rm3, MX_DV_NO_REGISTER, int64_t( bByte ? ui32Imm : ui32Imm * 4 ), true, false, false, bByte ? 8 : 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
				return;
			}
			case 4 : {
				const bool bL = Bit( ui32H, 11 );
				if ( !Bit( ui32H, 12 ) ) {
					Set( _sState, bL ? MX_M_LDRH : MX_M_STRH, MX_F_T_LS_IMM, MX_I_4T, bL ? MX_DG_LOAD : MX_DG_STORE );
					AddReg( _sState, ui32Rd, bL ? MX_DAS_WRITE : MX_DAS_READ );
					AddMem( _sState, ui32Rm3, MX_DV_NO_REGISTER, int64_t( Bits( ui32H, 10, 6 ) * 2 ), true, false, false, 16, bL ? MX_DAS_READ : MX_DAS_WRITE );
					return;
				}
				Set( _sState, bL ? MX_M_LDR : MX_M_STR, MX_F_T_LS_SP, MX_I_4T, (bL ? MX_DG_LOAD : MX_DG_STORE) | MX_DG_STACK );
				AddReg( _sState, Bits( ui32H, 10, 8 ), bL ? MX_DAS_WRITE : MX_DAS_READ );
				AddMem( _sState, MX_R_SP, MX_DV_NO_REGISTER, int64_t( (ui32H & 0xFF) * 4 ), true, false, false, 32, bL ? MX_DAS_READ : MX_DAS_WRITE );
				return;
			}
			case 5 : {
				if ( !Bit( ui32H, 12 ) ) {
					const bool bSp = Bit( ui32H, 11 );
					Set( _sState, MX_M_ADD, MX_F_T_ADR, MX_I_4T, bSp ? MX_DG_ARITHMETIC : (MX_DG_ARITHMETIC | MX_DG_ADDRESS) );
					AddReg( _sState, Bits( ui32H, 10, 8 ), MX_DAS_WRITE );
					AddReg( _sState, bSp ? MX_R_SP : MX_R_PC, MX_DAS_READ );
					AddImm( _sState, (ui32H & 0xFF) * 4, 16 );
					if ( !bSp ) {
						MX_DIS_OPERAND doAddr;
						doAddr.ui8Kind = MX_DOK_IMMEDIATE;
						doAddr.ui64Value = (ui32Pc & ~3U) + (ui32H & 0xFF) * 4;
						doAddr.ui32SizeBits = 32;
						doAddr.ui8ValueBytes = 4;
						doAddr.ui32Flags = MX_DOF_IMPLICIT | MX_DOF_ADDRESS_ONLY;
						AddOperand( diInstr, doAddr );
					}
					return;
				}
				const uint32_t ui32Op = Bits( ui32H, 11, 8 );
				switch ( ui32Op ) {
					case 0 : {
						const bool bSub = Bit( ui32H, 7 );
						const uint32_t ui32Imm = (ui32H & 0x7F) * 4;
						Set( _sState, bSub ? MX_M_SUB : MX_M_ADD, MX_F_T_SP, MX_I_4T, MX_DG_ARITHMETIC | MX_DG_STACK );
						AddReg( _sState, MX_R_SP, MX_DAS_READ_WRITE );
						AddImm( _sState, ui32Imm, 16 );
						diInstr.i64StackChange = bSub ? -int64_t( ui32Imm ) : int64_t( ui32Imm );
						diInstr.bStackKnown = true;
						return;
					}
					case 2 : {
						static const uint16_t ui16Mn[4] = { MX_M_SXTH, MX_M_SXTB, MX_M_UXTH, MX_M_UXTB };
						Set( _sState, ui16Mn[Bits( ui32H, 7, 6 )], MX_F_T_EXT, MX_I_6, MX_DG_CONVERT );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm3, MX_DAS_READ );
						return;
					}
					case 4 : {}
					case 5 : {}
					case 12 : {}
					case 13 : {
						const bool bPop = Bit( ui32H, 11 );
						uint64_t ui64List = ui32H & 0xFF;
						if ( Bit( ui32H, 8 ) ) { ui64List |= bPop ? (1ULL << MX_R_PC) : (1ULL << MX_R_LR); }
						Set( _sState, bPop ? MX_M_POP : MX_M_PUSH, MX_F_T_STACK, MX_I_4T, MX_DG_STACK | (bPop ? MX_DG_LOAD : MX_DG_STORE) );
						AddList( _sState, MX_R_R0, ui64List, bPop ? MX_DAS_WRITE : MX_DAS_READ );
						MX_DIS_OPERAND doMem;
						doMem.ui8Kind = MX_DOK_MEMORY;
						doMem.ui32Flags = MX_DOF_IMPLICIT;
						doMem.mMemory.rBase = Register( MX_R_SP );
						doMem.mMemory.ui32Flags = MX_DMF_BASE | MX_DMF_MULTIPLE | MX_DMF_STACK_RELATIVE;
						doMem.mMemory.ui16AddressBits = 32;
						doMem.ui32SizeBits = CountBits( ui64List ) * 32;
						doMem.ui8Access = bPop ? MX_DAS_READ : MX_DAS_WRITE;
						AddOperand( diInstr, doMem );
						AddRead( diInstr, Register( MX_R_SP ) );
						AddWritten( diInstr, Register( MX_R_SP ) );
						diInstr.i64StackChange = bPop ? int64_t( CountBits( ui64List ) * 4 ) : -int64_t( CountBits( ui64List ) * 4 );
						diInstr.bStackKnown = true;
						if ( !ui64List ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
						if ( bPop && (ui64List & (1ULL << MX_R_PC)) ) {
							diInstr.ui8Flow = MX_DFL_RETURN;
							diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
						}
						return;
					}
					case 6 : {
						if ( (ui32H & 0xFFF7) == 0xB650 ) {
							Set( _sState, MX_M_SETEND, MX_F_T_SETEND, MX_I_6, MX_DG_SYSTEM );
							AddOption( _sState, MX_OK_ENDIAN, Bit( ui32H, 3 ) ? 1 : 0 );
							diInstr.ui32Effects |= MX_DEF_ENDIAN_CHANGE;
							diInstr.ui64FlagsWritten |= MX_DSF_ENDIAN;
							return;
						}
						if ( (ui32H & 0xFFE8) == 0xB660 ) {
							const bool bDisable = Bit( ui32H, 4 );
							Set( _sState, bDisable ? MX_M_CPSID : MX_M_CPSIE, MX_F_T_CPS, MX_I_6, MX_DG_SYSTEM | MX_DG_PRIVILEGED | MX_DG_FLAGS );
							AddOption( _sState, MX_OK_IFLAGS, ui32H & 7 );
							diInstr.ui32Effects |= bDisable ? MX_DEF_INTERRUPTS_OFF : MX_DEF_INTERRUPTS_ON;
							AddRead( diInstr, Register( MX_R_CPSR ) );
							AddWritten( diInstr, Register( MX_R_CPSR ) );
							if ( !(ui32H & 7) ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
							return;
						}
						break;
					}
					case 10 : {
						const uint32_t ui32Op2 = Bits( ui32H, 7, 6 );
						if ( ui32Op2 == 2 ) { break; }
						Set( _sState, ui32Op2 == 0 ? MX_M_REV : (ui32Op2 == 1 ? MX_M_REV16 : MX_M_REVSH), MX_F_T_EXT, MX_I_6, MX_DG_MOVE );
						AddReg( _sState, ui32Rd, MX_DAS_WRITE );
						AddReg( _sState, ui32Rm3, MX_DAS_READ );
						return;
					}
					case 14 : {
						Set( _sState, MX_M_BKPT, MX_F_T_SVC, MX_I_5T, MX_DG_DEBUG | MX_DG_INTERRUPT );
						AddImm( _sState, ui32H & 0xFF, 8 );
						diInstr.ui8Flow = MX_DFL_INTERRUPT;
						diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
						return;
					}
					case 15 : {
						if ( (ui32H & 0x0F) == 0 && (ui32H & 0xF0) <= 0x40 ) {
							static const uint16_t ui16Hints[5] = { MX_M_NOP, MX_M_YIELD, MX_M_WFE, MX_M_WFI, MX_M_SEV };
							const uint32_t ui32Hint = (ui32H >> 4) & 0xF;
							Set( _sState, ui16Hints[ui32Hint], MX_F_T_NONE, MX_I_6K, ui32Hint == 0 ? MX_DG_NOP : MX_DG_SYSTEM );
							if ( ui32Hint == 2 || ui32Hint == 3 ) {
								diInstr.ui32Effects |= MX_DEF_WAIT;
								diInstr.ui64Groups |= MX_DG_POWER;
							}
							return;
						}
						break;
					}
					default : {}
				}
				Undefined( _sState );
				return;
			}
			case 6 : {
				if ( !Bit( ui32H, 12 ) ) {
					const bool bL = Bit( ui32H, 11 );
					const uint32_t ui32Rn = Bits( ui32H, 10, 8 );
					const uint64_t ui64List = ui32H & 0xFF;
					const bool bWb = !bL || !(ui64List & (1ULL << ui32Rn));
					Set( _sState, bL ? MX_M_LDM : MX_M_STM, MX_F_T_LSM, MX_I_4T, bL ? MX_DG_LOAD : MX_DG_STORE );
					const uint8_t ui8Base = AddReg( _sState, ui32Rn, bWb ? MX_DAS_READ_WRITE : MX_DAS_READ );
					if ( bWb ) { diInstr.oOperands[ui8Base].ui32Flags |= MX_DOF_WRITEBACK; }
					AddList( _sState, MX_R_R0, ui64List, bL ? MX_DAS_WRITE : MX_DAS_READ );
					MX_DIS_OPERAND doMem;
					doMem.ui8Kind = MX_DOK_MEMORY;
					doMem.ui32Flags = MX_DOF_IMPLICIT;
					doMem.mMemory.rBase = Register( ui32Rn );
					doMem.mMemory.ui32Flags = MX_DMF_BASE | MX_DMF_MULTIPLE;
					doMem.mMemory.ui16AddressBits = 32;
					doMem.ui32SizeBits = CountBits( ui64List ) * 32;
					doMem.ui8Access = bL ? MX_DAS_READ : MX_DAS_WRITE;
					AddOperand( diInstr, doMem );
					if ( !ui64List ) { diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE; }
					return;
				}
				const uint32_t ui32Cond = Bits( ui32H, 11, 8 );
				if ( ui32Cond == 14 ) {
					Undefined( _sState );
					return;
				}
				if ( ui32Cond == 15 ) {
					Set( _sState, MX_M_SVC, MX_F_T_SVC, MX_I_4T, MX_DG_INTERRUPT | MX_DG_SYSTEM );
					AddImm( _sState, ui32H & 0xFF, 8 );
					diInstr.ui8Flow = MX_DFL_INTERRUPT;
					diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
					return;
				}
				Set( _sState, MX_M_B, MX_F_T_BCOND, MX_I_4T, MX_DG_BRANCH );
				diInstr.ui8RawCondition = uint8_t( ui32Cond );
				diInstr.ui8Condition = Condition( ui32Cond );
				AddTargetOp( _sState, ui32Pc + uint32_t( SignExtend( ui32H & 0xFF, 8 ) << 1 ) );
				diInstr.ui8Flow = MX_DFL_JUMP;
				diInstr.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_TARGET_KNOWN | MX_DFF_SHORT;
				return;
			}
			default : {
				const uint32_t ui32Kind = Bits( ui32H, 12, 11 );
				if ( ui32Kind == 0 ) {
					Set( _sState, MX_M_B, MX_F_T_B, MX_I_4T, MX_DG_BRANCH );
					AddTargetOp( _sState, ui32Pc + uint32_t( SignExtend( ui32H & 0x7FF, 11 ) << 1 ) );
					diInstr.ui8Flow = MX_DFL_JUMP;
					diInstr.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_TARGET_KNOWN;
					return;
				}
				if ( ui32Kind != 2 || _sSize < 4 ) {
					Undefined( _sState );
					if ( ui32Kind == 2 && _sSize < 4 ) {
						diInstr.ui32Errors |= MX_DER_TRUNCATED;
						diInstr.ui32Mnemonic = MX_M_BL;
					}
					return;
				}
				const uint32_t ui32H2 = fHalf( 2 );
				const uint32_t ui32K2 = ui32H2 >> 11;
				if ( ui32K2 != 0x1F && ui32K2 != 0x1D ) {
					Undefined( _sState );
					return;
				}
				const bool bBlx = ui32K2 == 0x1D;
				std::memcpy( diInstr.ui8Bytes, _pui8Bytes, 4 );
				diInstr.ui8Size = 4;
				diInstr.ui8Units = 2;
				diInstr.ui8OpcodeBytes = 4;
				diInstr.ui64NextAddress = _sState.ui64Address + 4;
				diInstr.ui32Opcode = (ui32H << 16) | ui32H2;
				_sState.ui32Word = diInstr.ui32Opcode;
				const int64_t i64Off = SignExtend( ((ui32H & 0x7FF) << 12) | ((ui32H2 & 0x7FF) << 1), 23 );
				Set( _sState, bBlx ? MX_M_BLX : MX_M_BL, MX_F_T_BL, bBlx ? MX_I_5T : MX_I_4T, MX_DG_BRANCH );
				uint32_t ui32Target = ui32Pc + uint32_t( i64Off );
				if ( bBlx ) { ui32Target &= ~3U; }
				AddTargetOp( _sState, ui32Target );
				diInstr.ui8Flow = MX_DFL_CALL;
				diInstr.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_TARGET_KNOWN | MX_DFF_LINK;
				AddWritten( diInstr, Register( MX_R_LR ) );
				if ( bBlx ) {
					diInstr.ui32FlowFlags |= MX_DFF_INTERWORKING;
					diInstr.ui32Effects |= MX_DEF_ISA_SWITCH;
					diInstr.ui32ModeAfter = diInstr.ui32Mode & ~uint32_t( MX_DM_THUMB );
					if ( ui32H2 & 1 ) {
						diInstr.ui32Errors |= MX_DER_UNDEFINED;
						diInstr.ui64Warnings |= MX_DW_UNPREDICTABLE;
					}
				}
				return;
			}
		}
	}

	/**
	 * Adds the effects common to every instruction once the operands are known: registers read and written, condition flags, and
	 *	the flow of instructions that write the PC.
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::Finish( MX_STATE &_sState ) const {
		MX_DIS_INSTRUCTION & diInstr = (*_sState.pdiInstr);
		uint8_t ui8Explicit = 0;
		bool bImplicit = false;
		bool bWritesPc = false;
		for ( uint8_t I = 0; I < diInstr.ui8OperandCount; ++I ) {
			const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
			if ( doOp.ui32Flags & MX_DOF_IMPLICIT ) { bImplicit = true; }
			else if ( !bImplicit ) { ui8Explicit = uint8_t( I + 1 ); }
			switch ( doOp.ui8Kind ) {
				case MX_DOK_REGISTER : {
					if ( doOp.ui8Access == MX_DAS_READ || doOp.ui8Access == MX_DAS_READ_WRITE ) { AddRead( diInstr, doOp.rRegister ); }
					if ( doOp.ui8Access == MX_DAS_WRITE || doOp.ui8Access == MX_DAS_READ_WRITE ) {
						AddWritten( diInstr, doOp.rRegister );
						if ( doOp.rRegister.ui32Id == MX_R_PC ) { bWritesPc = true; }
					}
					if ( doOp.sShift.rAmount.Valid() ) { AddRead( diInstr, doOp.sShift.rAmount ); }
					break;
				}
				case MX_DOK_MEMORY : {
					const MX_DIS_MEMORY & dmMem = doOp.mMemory;
					if ( dmMem.rBase.Valid() ) {
						AddRead( diInstr, dmMem.rBase );
						if ( doOp.ui32Flags & MX_DOF_WRITEBACK ) { AddWritten( diInstr, dmMem.rBase ); }
					}
					if ( dmMem.rIndex.Valid() ) { AddRead( diInstr, dmMem.rIndex ); }
					break;
				}
				case MX_DOK_REGISTER_LIST : {
					const uint32_t ui32First = doOp.rRegister.ui32Id;
					for ( uint32_t J = 0; J < 32; ++J ) {
						if ( !(doOp.ui64RegisterList & (1ULL << J)) ) { continue; }
						const MX_DIS_REGISTER drReg = Register( ui32First + J );
						if ( doOp.ui8Access == MX_DAS_READ ) { AddRead( diInstr, drReg ); }
						else {
							AddWritten( diInstr, drReg );
							if ( drReg.ui32Id == MX_R_PC ) { bWritesPc = true; }
						}
					}
					break;
				}
				default : {}
			}
		}
		diInstr.ui8ExplicitOperands = ui8Explicit;
		if ( diInstr.ui8Condition != MX_DC_ALWAYS ) {
			diInstr.ui64Groups |= MX_DG_CONDITIONAL;
			switch ( diInstr.ui8RawCondition >> 1 ) {
				case 0 : { diInstr.ui64FlagsRead |= MX_DSF_ZERO; break; }
				case 1 : { diInstr.ui64FlagsRead |= MX_DSF_CARRY; break; }
				case 2 : { diInstr.ui64FlagsRead |= MX_DSF_NEGATIVE; break; }
				case 3 : { diInstr.ui64FlagsRead |= MX_DSF_OVERFLOW; break; }
				case 4 : { diInstr.ui64FlagsRead |= MX_DSF_CARRY | MX_DSF_ZERO; break; }
				case 5 : { diInstr.ui64FlagsRead |= MX_DSF_NEGATIVE | MX_DSF_OVERFLOW; break; }
				default : { diInstr.ui64FlagsRead |= MX_DSF_ZERO | MX_DSF_NEGATIVE | MX_DSF_OVERFLOW; break; }
			}
		}
		if ( bWritesPc && diInstr.ui8Flow == MX_DFL_NONE ) {
			diInstr.ui8Flow = MX_DFL_JUMP;
			diInstr.ui32FlowFlags |= MX_DFF_INDIRECT;
		}
		if ( diInstr.ui8Condition != MX_DC_ALWAYS ) {
			switch ( diInstr.ui8Flow ) {
				case MX_DFL_JUMP : {
					diInstr.ui8Flow = MX_DFL_JUMP_COND;
					break;
				}
				case MX_DFL_RETURN : {
					diInstr.ui8Flow = MX_DFL_RETURN_COND;
					diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
					break;
				}
				case MX_DFL_RETURN_INTERRUPT : {}
				case MX_DFL_EXCEPTION : {}
				case MX_DFL_INTERRUPT : {
					diInstr.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
					break;
				}
				default : {}
			}
		}
		if ( diInstr.ui8Flow != MX_DFL_NONE ) { diInstr.ui64Groups |= MX_DG_BRANCH; }
	}

	/**
	 * Adds a register operand.
	 *
	 * \param _sState The state.
	 * \param _ui32Id The register.
	 * \param _ui8Access The MX_DIS_ACCESS.
	 * \return Returns the operand index.
	 **/
	uint8_t CDisasmArm::AddReg( MX_STATE &_sState, uint32_t _ui32Id, uint8_t _ui8Access ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER;
		doOp.rRegister = Register( _ui32Id );
		doOp.ui8Access = _ui8Access;
		doOp.ui32SizeBits = doOp.rRegister.ui16SizeBits;
		AddOperand( (*_sState.pdiInstr), doOp );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

	/**
	 * Adds an immediate operand.
	 *
	 * \param _sState The state.
	 * \param _ui64Value The value.
	 * \param _ui32Bits The size of the value, in bits.
	 * \param _ui32Flags MX_DIS_OPERAND_FLAGS.
	 * \return Returns the operand index.
	 **/
	uint8_t CDisasmArm::AddImm( MX_STATE &_sState, uint64_t _ui64Value, uint32_t _ui32Bits, uint32_t _ui32Flags ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_IMMEDIATE;
		doOp.ui64Value = _ui64Value;
		doOp.ui32SizeBits = _ui32Bits;
		doOp.ui8ValueBytes = uint8_t( (_ui32Bits + 7) / 8 > 2 ? 2 : (_ui32Bits + 7) / 8 );
		doOp.ui32Flags = _ui32Flags;
		AddOperand( (*_sState.pdiInstr), doOp );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

	/**
	 * Adds an option operand.
	 *
	 * \param _sState The state.
	 * \param _ui8Kind The MX_OPTION_KINDS.
	 * \param _ui64Value The value.
	 * \return Returns the operand index.
	 **/
	uint8_t CDisasmArm::AddOption( MX_STATE &_sState, uint8_t _ui8Kind, uint64_t _ui64Value ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_OPTION;
		doOp.ui64Value = _ui64Value;
		doOp.ui64Selector = _ui8Kind;
		doOp.ui32SizeBits = 8;
		AddOperand( (*_sState.pdiInstr), doOp );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

	/**
	 * Adds a branch target operand.
	 *
	 * \param _sState The state.
	 * \param _ui64Target The target.
	 * \return Returns the operand index.
	 **/
	uint8_t CDisasmArm::AddTargetOp( MX_STATE &_sState, uint64_t _ui64Target ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_ADDRESS;
		doOp.ui64Value = _ui64Target & 0xFFFFFFFFULL;
		doOp.ui32SizeBits = 32;
		doOp.ui32Flags = MX_DOF_JUMP_TARGET;
		AddOperand( (*_sState.pdiInstr), doOp );
		AddTarget( (*_sState.pdiInstr), _ui64Target & 0xFFFFFFFFULL );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

	/**
	 * Adds a register list operand.
	 *
	 * \param _sState The state.
	 * \param _ui32First The first register of the class (MX_R_R0, MX_R_S0, or MX_R_D0).
	 * \param _ui64List The registers, one bit each.
	 * \param _ui8Access The MX_DIS_ACCESS.
	 * \return Returns the operand index.
	 **/
	uint8_t CDisasmArm::AddList( MX_STATE &_sState, uint32_t _ui32First, uint64_t _ui64List, uint8_t _ui8Access ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER_LIST;
		doOp.rRegister = Register( _ui32First );
		doOp.ui64RegisterList = _ui64List;
		doOp.ui16Elements = uint16_t( CountBits( _ui64List ) );
		doOp.ui8Access = _ui8Access;
		doOp.ui32SizeBits = doOp.rRegister.ui16SizeBits * doOp.ui16Elements;
		AddOperand( (*_sState.pdiInstr), doOp );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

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
	uint8_t CDisasmArm::AddMem( MX_STATE &_sState, uint32_t _ui32Base, uint32_t _ui32Index, int64_t _i64Disp, bool _bPre, bool _bWriteback,
		bool _bSubtract, uint32_t _ui32SizeBits, uint8_t _ui8Access ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_MEMORY;
		doOp.ui8Access = _ui8Access;
		doOp.ui32SizeBits = _ui32SizeBits;
		MX_DIS_MEMORY & dmMem = doOp.mMemory;
		dmMem.rBase = Register( _ui32Base );
		dmMem.ui16AddressBits = 32;
		dmMem.i64Displacement = _i64Disp;
		dmMem.ui32Flags = MX_DMF_BASE | (_bPre ? MX_DMF_PRE_INDEXED : MX_DMF_POST_INDEXED);
		if ( _i64Disp ) {
			dmMem.ui32Flags |= MX_DMF_DISPLACEMENT;
			dmMem.ui8DisplacementBytes = 2;
		}
		if ( _ui32Index != MX_DV_NO_REGISTER ) {
			dmMem.rIndex = Register( _ui32Index );
			dmMem.ui32Flags |= MX_DMF_INDEX;
			dmMem.ui8Scale = 1;
			if ( _bSubtract ) { doOp.ui32Flags |= MX_DOF_NEGATED; }
		}
		if ( _bWriteback ) { doOp.ui32Flags |= MX_DOF_WRITEBACK; }
		if ( _ui32Base == MX_R_SP ) { dmMem.ui32Flags |= MX_DMF_STACK_RELATIVE; }
		if ( _ui32Base == MX_R_PC && _ui32Index == MX_DV_NO_REGISTER && _bPre && !_bWriteback ) {
			const uint32_t ui32Pc = _sState.bThumb ? (_sState.ui32Pc & ~3U) : _sState.ui32Pc;
			dmMem.ui64Address = uint32_t( ui32Pc + uint32_t( _i64Disp ) );
			dmMem.ui32Flags |= MX_DMF_PC_RELATIVE | MX_DMF_ADDRESS_KNOWN;
		}
		AddOperand( (*_sState.pdiInstr), doOp );
		return uint8_t( _sState.pdiInstr->ui8OperandCount - 1 );
	}

	/**
	 * Adds a shift to an operand.
	 *
	 * \param _sState The state.
	 * \param _ui8Op The operand.
	 * \param _ui32Type The ARM shift type (0 LSL, 1 LSR, 2 ASR, 3 ROR).
	 * \param _ui32Amount The amount as encoded (0 means 32 for LSR and ASR, and RRX for ROR).
	 * \param _ui32Register The register holding the amount, or MX_DV_NO_REGISTER.
	 **/
	void CDisasmArm::AddShift( MX_STATE &_sState, uint8_t _ui8Op, uint32_t _ui32Type, uint32_t _ui32Amount, uint32_t _ui32Register ) {
		if ( _ui8Op >= _sState.pdiInstr->ui8OperandCount ) { return; }
		MX_DIS_SHIFT & dsShift = _sState.pdiInstr->oOperands[_ui8Op].sShift;
		static const uint8_t ui8Kinds[4] = { MX_DSH_LSL, MX_DSH_LSR, MX_DSH_ASR, MX_DSH_ROR };
		if ( _ui32Register != MX_DV_NO_REGISTER ) {
			dsShift.ui8Kind = ui8Kinds[_ui32Type & 3];
			dsShift.rAmount = Register( _ui32Register );
			return;
		}
		if ( _ui32Amount == 0 ) {
			switch ( _ui32Type & 3 ) {
				case 0 : { return; }
				case 3 : {
					dsShift.ui8Kind = MX_DSH_RRX;
					dsShift.ui8Amount = 1;
					_sState.pdiInstr->ui64FlagsRead |= MX_DSF_CARRY;
					return;
				}
				default : {
					dsShift.ui8Kind = ui8Kinds[_ui32Type & 3];
					dsShift.ui8Amount = 32;
					return;
				}
			}
		}
		dsShift.ui8Kind = ui8Kinds[_ui32Type & 3];
		dsShift.ui8Amount = uint8_t( _ui32Amount );
	}

	/**
	 * Sets the mnemonic and form.
	 *
	 * \param _sState The state.
	 * \param _ui16Mnemonic The MX_MNEMONICS.
	 * \param _ui8Form The MX_FORMS.
	 * \param _ui8Isa The MX_ISA_BITS needed.
	 * \param _ui64Groups MX_DIS_GROUPS.
	 **/
	void CDisasmArm::Set( MX_STATE &_sState, uint16_t _ui16Mnemonic, uint8_t _ui8Form, uint8_t _ui8Isa, uint64_t _ui64Groups ) {
		_sState.pdiInstr->ui32Mnemonic = _ui16Mnemonic;
		_sState.pdiInstr->ui32Form = _ui8Form;
		_sState.pdiInstr->ui64Groups |= _ui64Groups;
		_sState.ui8Isa = _ui8Isa;
	}

	/**
	 * Marks the instruction as having bits set that must be 0 or clear that must be 1.
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::Reserved( MX_STATE &_sState ) {
		_sState.pdiInstr->ui64Warnings |= MX_DW_RESERVED_BITS;
		_sState.pdiInstr->ui32Errors |= MX_DER_RESERVED;
	}

	/**
	 * Marks the instruction as not one.
	 *
	 * \param _sState The state.
	 **/
	void CDisasmArm::Undefined( MX_STATE &_sState ) {
		_sState.pdiInstr->ui32Mnemonic = MX_M_INVALID;
		_sState.pdiInstr->ui32Form = MX_F_NONE;
	}

}	// namespace mx
