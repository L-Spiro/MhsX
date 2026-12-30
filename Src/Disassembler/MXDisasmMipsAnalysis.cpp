#include "MXDisasmMipsAnalysis.h"
#include "MXDisasmMips.h"


namespace mx {

	namespace {

		/** Registers a call may change (at, v0-v1, a0-a3, t0-t9, k0-k1, ra). */
		constexpr uint64_t											ui64CallerSaved = 0x8F00FFFEULL;

		/** The most instructions followed back when expressing a value. */
		constexpr uint32_t											ui32MaxDepth = 8;

	}	// namespace

	// == Functions.
	/**
	 * Recognizes a jump through a table from the instructions that lead to it.
	 *
	 * \param _daAnalysis The analysis (for reading memory).
	 * \param _pdiHistory The instructions decoded before the jump in the same run (oldest first).
	 * \param _sHistory The number of instructions in _pdiHistory.
	 * \param _diJump The indirect jump.
	 * \param _jtTable Receives the table.
	 * \return Returns true if the jump is through a table.
	 **/
	bool CDisasmMipsAnalysis::JumpTable( const CDisasmAnalysis &_daAnalysis, const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sHistory,
		const MX_DIS_INSTRUCTION &_diJump, CDisasmAnalysis::MX_JUMP_TABLE &_jtTable ) const {
		if ( !_pdiHistory || !_sHistory || _diJump.ui32Mnemonic != CDisasmMips::MX_M_JR ) { return false; }
		const uint32_t ui32Target = Gpr( _diJump, 0 );
		if ( ui32Target == UINT32_MAX || ui32Target == CDisasmMips::MX_R_ZERO ) { return false; }
		size_t sLoad = SIZE_MAX;
		for ( size_t I = _sHistory; I--; ) {
			if ( Destination( _pdiHistory[I] ) == ui32Target ) {
				sLoad = I;
				break;
			}
		}
		if ( sLoad == SIZE_MAX ) { return false; }
		const MX_DIS_INSTRUCTION & diLoad = _pdiHistory[sLoad];
		if ( diLoad.ui32Mnemonic != CDisasmMips::MX_M_LW || diLoad.ui8OperandCount < 2 || diLoad.oOperands[1].ui8Kind != MX_DOK_MEMORY ) { return false; }
		const MX_DIS_MEMORY & dmMem = diLoad.oOperands[1].mMemory;
		if ( !(dmMem.ui32Flags & MX_DMF_BASE) || dmMem.rBase.ui32Id >= 32 ) { return false; }
		const MX_VALUE vBase = Evaluate( _pdiHistory, sLoad, dmMem.rBase.ui32Id, 0 );
		if ( !vBase.bValid || vBase.ui32Index == UINT32_MAX || vBase.ui32Scale != 4 ) { return false; }
		const uint64_t ui64Table = (vBase.ui64Constant + uint64_t( dmMem.i64Displacement )) & 0xFFFFFFFFULL;
		if ( !_daAnalysis.Contains( ui64Table ) || (ui64Table & 3) ) { return false; }
		uint32_t ui32Count = 0;
		for ( size_t I = sLoad; I--; ) {
			const MX_DIS_INSTRUCTION & diI = _pdiHistory[I];
			if ( diI.ui32Mnemonic == CDisasmMips::MX_M_SLTIU && diI.ui8OperandCount >= 3 && Gpr( diI, 1 ) == vBase.ui32Index &&
				diI.oOperands[2].ui8Kind == MX_DOK_IMMEDIATE ) {
				const uint64_t ui64Bound = diI.oOperands[2].ui64Value & 0xFFFFFFFFULL;
				if ( ui64Bound && ui64Bound <= CDisasmAnalysis::MX_AV_MAX_CASES ) { ui32Count = uint32_t( ui64Bound ); }
				break;
			}
			if ( Destination( diI ) == vBase.ui32Index ) { break; }
		}
		_jtTable.ui64Table = ui64Table;
		_jtTable.ui64Base = 0;
		_jtTable.ui8EntryBytes = 4;
		_jtTable.bSigned = false;
		_jtTable.ui32Count = ui32Count;
		return true;
	}

	/**
	 * Starts following a new path (the global pointer stays known once it has been set).
	 *
	 * \param _tTrack The state.
	 **/
	void CDisasmMipsAnalysis::Begin( CDisasmAnalysis::MX_TRACK &_tTrack ) const {
		_tTrack.ui64Known = 0;
		_tTrack.ui32Pending = MX_P_NONE;
		if ( _tTrack.ui32GlobalKnown & (1U << MX_G_GP) ) {
			_tTrack.ui64Values[CDisasmMips::MX_R_GP] = _tTrack.ui64Global[MX_G_GP];
			_tTrack.ui64Known |= (1ULL << CDisasmMips::MX_R_GP) | (1ULL << (32 + CDisasmMips::MX_R_GP));
		}
	}

	/**
	 * Follows an instruction along a path, filling in the addresses it uses when registers holding them are known.
	 *
	 * \param _daAnalysis The analysis (for reading memory).
	 * \param _tTrack The state, updated.
	 * \param _diInstruction The instruction, to which addresses may be added.
	 **/
	void CDisasmMipsAnalysis::Track( const CDisasmAnalysis &_daAnalysis, CDisasmAnalysis::MX_TRACK &_tTrack, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const uint32_t ui32Pending = _tTrack.ui32Pending;
		_tTrack.ui32Pending = MX_P_NONE;
		if ( _diInstruction.ui32Architecture != MX_DA_R5900 && _diInstruction.ui32Architecture != MX_DA_MIPS_I ) { return; }
		auto fKnown = [&]( uint32_t _ui32Reg ) { return _ui32Reg == 0 || (_ui32Reg < 32 && (_tTrack.ui64Known & (1ULL << _ui32Reg))); };
		auto fAddr = [&]( uint32_t _ui32Reg ) { return _ui32Reg && _ui32Reg < 32 && (_tTrack.ui64Known & (1ULL << (32 + _ui32Reg))); };
		auto fValue = [&]( uint32_t _ui32Reg ) { return (_ui32Reg && _ui32Reg < 32) ? _tTrack.ui64Values[_ui32Reg] : uint64_t( 0 ); };
		auto fForget = [&]( uint32_t _ui32Reg ) {
			if ( _ui32Reg && _ui32Reg < 32 ) { _tTrack.ui64Known &= ~((1ULL << _ui32Reg) | (1ULL << (32 + _ui32Reg))); }
		};

		if ( !_diInstruction.Valid() ) {
			_tTrack.ui64Known = 0;
			return;
		}
		for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
			MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind != MX_DOK_MEMORY || !(doOp.mMemory.ui32Flags & MX_DMF_BASE) ) { continue; }
			const uint32_t ui32Base = doOp.mMemory.rBase.ui32Id;
			if ( ui32Base >= 32 || !fKnown( ui32Base ) || !fAddr( ui32Base ) ) { continue; }
			doOp.mMemory.ui64Address = (fValue( ui32Base ) + uint64_t( doOp.mMemory.i64Displacement )) & 0xFFFFFFFFULL;
			doOp.mMemory.ui32Flags |= MX_DMF_ADDRESS_KNOWN;
			doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
		}
		const uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
		if ( (ui32Mn == CDisasmMips::MX_M_JR && _diInstruction.ui8Flow == MX_DFL_JUMP) || ui32Mn == CDisasmMips::MX_M_JALR ) {
			uint32_t ui32Src = UINT32_MAX;
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) {
				if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_REGISTER && (_diInstruction.oOperands[I].ui8Access & MX_DAS_READ) ) { ui32Src = Gpr( _diInstruction, I ); }
			}
			if ( ui32Src != UINT32_MAX && fKnown( ui32Src ) && fAddr( ui32Src ) && !_diInstruction.ui8TargetCount ) {
				const uint64_t ui64Target = fValue( ui32Src );
				if ( _daAnalysis.Contains( ui64Target ) && !(ui64Target & 3) ) {
					CDisassemblerBase::AddTarget( _diInstruction, ui64Target );
					_diInstruction.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
					_diInstruction.ui64Warnings &= ~uint64_t( MX_DW_UNKNOWN_TARGET );
				}
			}
		}

		bool bResult = false;
		uint32_t ui32Dst = UINT32_MAX;
		uint64_t ui64Result = 0;
		bool bAddress = false;
		auto fImm = [&]( uint8_t _ui8Op ) { return _diInstruction.oOperands[_ui8Op].ui64Value; };
		switch ( ui32Mn ) {
			case CDisasmMips::MX_M_LUI : {
				ui32Dst = Gpr( _diInstruction, 0 );
				ui64Result = (fImm( 1 ) & 0xFFFF) << 16;
				bResult = true;
				bAddress = true;
				break;
			}
			case CDisasmMips::MX_M_ADDIU : {}
			case CDisasmMips::MX_M_ADDI : {}
			case CDisasmMips::MX_M_DADDIU : {}
			case CDisasmMips::MX_M_DADDI : {
				ui32Dst = Gpr( _diInstruction, 0 );
				const uint32_t ui32Src = Gpr( _diInstruction, 1 );
				if ( fKnown( ui32Src ) ) {
					ui64Result = fValue( ui32Src ) + fImm( 2 );
					bResult = true;
					bAddress = fAddr( ui32Src );
				}
				break;
			}
			case CDisasmMips::MX_M_ORI : {
				ui32Dst = Gpr( _diInstruction, 0 );
				const uint32_t ui32Src = Gpr( _diInstruction, 1 );
				if ( fKnown( ui32Src ) ) {
					ui64Result = fValue( ui32Src ) | (fImm( 2 ) & 0xFFFF);
					bResult = true;
					bAddress = fAddr( ui32Src );
				}
				break;
			}
			case CDisasmMips::MX_M_ADDU : {}
			case CDisasmMips::MX_M_DADDU : {}
			case CDisasmMips::MX_M_OR : {
				ui32Dst = Gpr( _diInstruction, 0 );
				const uint32_t ui32A = Gpr( _diInstruction, 1 );
				const uint32_t ui32B = Gpr( _diInstruction, 2 );
				if ( fKnown( ui32A ) && fKnown( ui32B ) ) {
					ui64Result = ui32Mn == CDisasmMips::MX_M_OR ? (fValue( ui32A ) | fValue( ui32B )) : (fValue( ui32A ) + fValue( ui32B ));
					bResult = true;
					bAddress = fAddr( ui32A ) || fAddr( ui32B );
				}
				break;
			}
			default : {}
		}
		for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount && I < MX_DL_MAX_REGISTERS; ++I ) {
			if ( _diInstruction.rWritten[I].ui32Id < 32 ) { fForget( _diInstruction.rWritten[I].ui32Id ); }
		}
		if ( bResult && ui32Dst < 32 && ui32Dst ) {
			ui64Result &= 0xFFFFFFFFULL;
			_tTrack.ui64Values[ui32Dst] = ui64Result;
			_tTrack.ui64Known |= 1ULL << ui32Dst;
			if ( bAddress ) { _tTrack.ui64Known |= 1ULL << (32 + ui32Dst); }
			if ( bAddress && ui32Mn != CDisasmMips::MX_M_LUI && _daAnalysis.Contains( ui64Result ) && _diInstruction.ui8OperandCount < MX_DL_MAX_OPERANDS ) {
				MX_DIS_OPERAND doImm;
				doImm.ui8Kind = MX_DOK_IMMEDIATE;
				doImm.ui64Value = ui64Result;
				doImm.ui8ValueBytes = 4;
				doImm.ui32SizeBits = 32;
				doImm.ui8DataKind = MX_DDK_POINTER;
				doImm.ui32Flags = MX_DOF_IMPLICIT;
				CDisassemblerBase::AddOperand( _diInstruction, doImm );
			}
			if ( bAddress && ui32Dst == CDisasmMips::MX_R_GP && !(_tTrack.ui32GlobalKnown & (1U << MX_G_GP)) && ui32Mn != CDisasmMips::MX_M_LUI ) {
				_tTrack.ui64Global[MX_G_GP] = ui64Result;
				_tTrack.ui32GlobalKnown |= 1U << MX_G_GP;
			}
		}
		if ( _diInstruction.ui8Flow == MX_DFL_CALL || _diInstruction.ui8Flow == MX_DFL_CALL_COND ) { _tTrack.ui32Pending = MX_P_CALL; }
		if ( ui32Pending == MX_P_CALL ) {
			for ( uint32_t I = 1; I < 32; ++I ) {
				if ( ui64CallerSaved & (1ULL << I) ) { fForget( I ); }
			}
		}
	}

	/**
	 * Expresses a register's value before an instruction of the history.
	 *
	 * \param _pdiHistory The instructions, oldest first.
	 * \param _sPosition The instruction before which the value is wanted.
	 * \param _ui32Register The register.
	 * \param _ui32Depth The recursion depth.
	 * \return Returns the value.
	 **/
	CDisasmMipsAnalysis::MX_VALUE CDisasmMipsAnalysis::Evaluate( const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sPosition, uint32_t _ui32Register, uint32_t _ui32Depth ) {
		MX_VALUE vRet;
		vRet.bValid = true;
		if ( _ui32Register == CDisasmMips::MX_R_ZERO ) { return vRet; }
		size_t sWriter = SIZE_MAX;
		if ( _ui32Depth < ui32MaxDepth ) {
			for ( size_t I = _sPosition; I--; ) {
				if ( Destination( _pdiHistory[I] ) == _ui32Register ) {
					sWriter = I;
					break;
				}
			}
		}
		auto fUnknown = [&]() {
			vRet.ui32Index = _ui32Register;
			vRet.ui32Scale = 1;
			return vRet;
		};
		if ( sWriter == SIZE_MAX ) { return fUnknown(); }
		const MX_DIS_INSTRUCTION & diW = _pdiHistory[sWriter];
		auto fImm = [&]( uint8_t _ui8Op ) { return diW.ui8OperandCount > _ui8Op ? diW.oOperands[_ui8Op].ui64Value : uint64_t( 0 ); };
		switch ( diW.ui32Mnemonic ) {
			case CDisasmMips::MX_M_LUI : {
				vRet.ui64Constant = (fImm( 1 ) & 0xFFFF) << 16;
				return vRet;
			}
			case CDisasmMips::MX_M_ADDIU : {}
			case CDisasmMips::MX_M_DADDIU : {
				MX_VALUE vSrc = Evaluate( _pdiHistory, sWriter, Gpr( diW, 1 ), _ui32Depth + 1 );
				vSrc.ui64Constant += fImm( 2 );
				return vSrc;
			}
			case CDisasmMips::MX_M_ORI : {
				MX_VALUE vSrc = Evaluate( _pdiHistory, sWriter, Gpr( diW, 1 ), _ui32Depth + 1 );
				if ( vSrc.ui32Index != UINT32_MAX ) { return fUnknown(); }
				vSrc.ui64Constant |= fImm( 2 ) & 0xFFFF;
				return vSrc;
			}
			case CDisasmMips::MX_M_ADDU : {}
			case CDisasmMips::MX_M_DADDU : {
				const MX_VALUE vA = Evaluate( _pdiHistory, sWriter, Gpr( diW, 1 ), _ui32Depth + 1 );
				const MX_VALUE vB = Evaluate( _pdiHistory, sWriter, Gpr( diW, 2 ), _ui32Depth + 1 );
				if ( vA.ui32Index != UINT32_MAX && vB.ui32Index != UINT32_MAX ) { return fUnknown(); }
				vRet.ui64Constant = vA.ui64Constant + vB.ui64Constant;
				vRet.ui32Index = vA.ui32Index != UINT32_MAX ? vA.ui32Index : vB.ui32Index;
				vRet.ui32Scale = vA.ui32Index != UINT32_MAX ? vA.ui32Scale : vB.ui32Scale;
				return vRet;
			}
			case CDisasmMips::MX_M_SLL : {
				if ( diW.ui8OperandCount < 3 ) { return fUnknown(); }
				const uint32_t ui32Shift = uint32_t( fImm( 2 ) & 0x1F );
				MX_VALUE vSrc = Evaluate( _pdiHistory, sWriter, Gpr( diW, 1 ), _ui32Depth + 1 );
				vSrc.ui64Constant <<= ui32Shift;
				if ( vSrc.ui32Index != UINT32_MAX ) { vSrc.ui32Scale <<= ui32Shift; }
				return vSrc;
			}
			default : { return fUnknown(); }
		}
	}

	/**
	 * Gets the general register an instruction writes as its first operand.
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns the register (0-31), or UINT32_MAX.
	 **/
	uint32_t CDisasmMipsAnalysis::Destination( const MX_DIS_INSTRUCTION &_diInstruction ) {
		if ( !_diInstruction.ui8OperandCount ) { return UINT32_MAX; }
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
		if ( doOp.ui8Kind != MX_DOK_REGISTER || !(doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE)) || doOp.rRegister.ui32Id >= 32 ) { return UINT32_MAX; }
		return doOp.rRegister.ui32Id;
	}

	/**
	 * Gets a general register operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Operand The operand.
	 * \return Returns the register (0-31), or UINT32_MAX if the operand is not a general register.
	 **/
	uint32_t CDisasmMipsAnalysis::Gpr( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Operand ) {
		if ( _ui8Operand >= _diInstruction.ui8OperandCount || _ui8Operand >= MX_DL_MAX_OPERANDS ) { return UINT32_MAX; }
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[_ui8Operand];
		if ( doOp.ui8Kind != MX_DOK_REGISTER || doOp.rRegister.ui32Id >= 32 ) { return UINT32_MAX; }
		return doOp.rRegister.ui32Id;
	}

}	// namespace mx
