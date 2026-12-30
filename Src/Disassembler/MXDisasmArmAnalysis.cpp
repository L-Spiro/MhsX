#include "MXDisasmArmAnalysis.h"
#include "MXDisasmArm.h"


namespace mx {

	namespace {

		/** Registers that a call may change (R0 through R3, R12, LR). */
		constexpr uint64_t												ui64CallerSaved = 0x500F;

		/**
		 * Gets the register of an operand.
		 *
		 * \param _diInstr The instruction.
		 * \param _ui8Op The operand.
		 * \return Returns the core register (0-15), or UINT32_MAX.
		 **/
		inline uint32_t													Reg( const MX_DIS_INSTRUCTION &_diInstr, uint8_t _ui8Op ) {
			if ( _ui8Op >= _diInstr.ui8OperandCount || _diInstr.oOperands[_ui8Op].ui8Kind != MX_DOK_REGISTER ) { return UINT32_MAX; }
			const uint32_t ui32Id = _diInstr.oOperands[_ui8Op].rRegister.ui32Id;
			return ui32Id < 16 ? ui32Id : UINT32_MAX;
		}

		/**
		 * Determines whether an operand is a plain immediate.
		 *
		 * \param _diInstr The instruction.
		 * \param _ui8Op The operand.
		 * \return Returns true for an immediate.
		 **/
		inline bool														IsImm( const MX_DIS_INSTRUCTION &_diInstr, uint8_t _ui8Op ) {
			return _ui8Op < _diInstr.ui8OperandCount && _diInstr.oOperands[_ui8Op].ui8Kind == MX_DOK_IMMEDIATE;
		}

		/**
		 * Determines whether an operand is a register without a shift.
		 *
		 * \param _diInstr The instruction.
		 * \param _ui8Op The operand.
		 * \return Returns true for an unshifted core register.
		 **/
		inline bool														IsPlainReg( const MX_DIS_INSTRUCTION &_diInstr, uint8_t _ui8Op ) {
			return Reg( _diInstr, _ui8Op ) != UINT32_MAX && _diInstr.oOperands[_ui8Op].sShift.ui8Kind == MX_DSH_NONE;
		}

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
	bool CDisasmArmAnalysis::JumpTable( const CDisasmAnalysis &_daAnalysis, const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sHistory,
		const MX_DIS_INSTRUCTION &_diJump, CDisasmAnalysis::MX_JUMP_TABLE &_jtTable ) const {
		_jtTable = CDisasmAnalysis::MX_JUMP_TABLE();
		if ( _diJump.ui32Architecture != MX_DA_ARM_A32 ) { return false; }
		auto fCount = [&]( uint32_t _ui32Index, uint8_t _ui8Cond, bool _bHaveCond, size_t _sFrom ) -> uint32_t {
			for ( size_t I = _sFrom; I--; ) {
				const MX_DIS_INSTRUCTION & diI = _pdiHistory[I];
				if ( diI.ui32Mnemonic == CDisasmArm::MX_M_CMP && Reg( diI, 0 ) == _ui32Index && IsImm( diI, 1 ) && diI.ui8Condition == MX_DC_ALWAYS ) {
					const uint32_t ui32N = uint32_t( diI.oOperands[1].ui64Value );
					uint8_t ui8Cond = _ui8Cond;
					if ( !_bHaveCond ) {
						for ( size_t J = I + 1; J < _sHistory; ++J ) {
							const MX_DIS_INSTRUCTION & diB = _pdiHistory[J];
							if ( diB.ui8Flow == MX_DFL_JUMP_COND ) {
								ui8Cond = diB.ui8Condition;
								break;
							}
						}
						if ( ui8Cond == MX_DC_HI ) { ui8Cond = MX_DC_LS; }
						else if ( ui8Cond == MX_DC_HS ) { ui8Cond = MX_DC_LO; }
						else { return 0; }
					}
					if ( ui8Cond == MX_DC_LS ) { return ui32N + 1; }
					if ( ui8Cond == MX_DC_LO ) { return ui32N; }
					return 0;
				}
				for ( uint8_t W = 0; W < diI.ui8WrittenCount; ++W ) {
					if ( diI.rWritten[W].ui32Id == _ui32Index ) { return 0; }
				}
			}
			return 0;
		};
		const bool bCond = _diJump.ui8Condition != MX_DC_ALWAYS;
		if ( _diJump.ui32Mnemonic == CDisasmArm::MX_M_LDR && _diJump.ui8OperandCount >= 2 && _diJump.oOperands[1].ui8Kind == MX_DOK_MEMORY ) {
			const MX_DIS_OPERAND & doMem = _diJump.oOperands[1];
			const MX_DIS_MEMORY & dmMem = doMem.mMemory;
			if ( !dmMem.rIndex.Valid() || dmMem.rBase.ui32Id != CDisasmArm::MX_R_PC || (doMem.ui32Flags & (MX_DOF_NEGATED | MX_DOF_WRITEBACK)) ) { return false; }
			if ( doMem.sShift.ui8Kind != MX_DSH_LSL || doMem.sShift.ui8Amount != 2 || (_diJump.ui32Mode & MX_DM_THUMB) ) { return false; }
			const uint32_t ui32Count = fCount( dmMem.rIndex.ui32Id, _diJump.ui8Condition, bCond, _sHistory );
			if ( !ui32Count ) { return false; }
			_jtTable.ui64Table = (_diJump.ui64Address + 8) & 0xFFFFFFFFULL;
			_jtTable.ui8EntryBytes = 4;
			_jtTable.ui32Count = ui32Count;
			return true;
		}
		if ( _diJump.ui32Mnemonic == CDisasmArm::MX_M_ADD && (_diJump.ui32FlowFlags & MX_DFF_TABLE) && !(_diJump.ui32Mode & MX_DM_THUMB) && _diJump.ui8OperandCount >= 3 ) {
			const MX_DIS_OPERAND & doIdx = _diJump.oOperands[2];
			if ( Reg( _diJump, 1 ) != CDisasmArm::MX_R_PC || doIdx.ui8Kind != MX_DOK_REGISTER || doIdx.sShift.ui8Kind != MX_DSH_LSL || doIdx.sShift.ui8Amount != 2 || doIdx.sShift.rAmount.Valid() ) { return false; }
			const uint32_t ui32Count = fCount( doIdx.rRegister.ui32Id, _diJump.ui8Condition, bCond, _sHistory );
			if ( !ui32Count ) { return false; }
			_jtTable.ui64Table = (_diJump.ui64Address + 8) & 0xFFFFFFFFULL;
			_jtTable.ui8EntryBytes = 4;
			_jtTable.ui32Count = ui32Count;
			_jtTable.bCode = true;
			return true;
		}
		uint32_t ui32Src = UINT32_MAX;
		if ( (_diJump.ui32Mnemonic == CDisasmArm::MX_M_MOV || _diJump.ui32Mnemonic == CDisasmArm::MX_M_BX) && _diJump.ui8OperandCount ) {
			ui32Src = Reg( _diJump, _diJump.ui32Mnemonic == CDisasmArm::MX_M_MOV ? 1 : 0 );
		}
		if ( ui32Src == UINT32_MAX ) { return false; }
		for ( size_t I = _sHistory; I--; ) {
			const MX_DIS_INSTRUCTION & diI = _pdiHistory[I];
			bool bWrites = false;
			for ( uint8_t W = 0; W < diI.ui8WrittenCount; ++W ) {
				if ( diI.rWritten[W].ui32Id == ui32Src ) { bWrites = true; }
			}
			if ( !bWrites ) { continue; }
			if ( diI.ui32Mnemonic != CDisasmArm::MX_M_LDR || Reg( diI, 0 ) != ui32Src || diI.ui8OperandCount < 2 || diI.oOperands[1].ui8Kind != MX_DOK_MEMORY ) { return false; }
			const MX_DIS_OPERAND & doMem = diI.oOperands[1];
			if ( !(doMem.mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) || !doMem.mMemory.rIndex.Valid() ) {
				if ( !doMem.mMemory.rIndex.Valid() ) { return false; }
			}
			uint32_t ui32Base = UINT32_MAX;
			uint32_t ui32Index = doMem.mMemory.rIndex.ui32Id;
			uint32_t ui32Scale = doMem.sShift.ui8Kind == MX_DSH_LSL ? doMem.sShift.ui8Amount : 0;
			ui32Base = doMem.mMemory.rBase.ui32Id;
			uint64_t ui64Table = UINT64_MAX;
			uint32_t ui32ShiftIndex = UINT32_MAX;
			size_t sShiftAt = I;
			for ( size_t J = I; J--; ) {
				const MX_DIS_INSTRUCTION & diJ = _pdiHistory[J];
				bool bW = false;
				for ( uint8_t W = 0; W < diJ.ui8WrittenCount; ++W ) {
					if ( diJ.rWritten[W].ui32Id == ui32Base ) { bW = true; }
				}
				if ( bW && ui64Table == UINT64_MAX ) {
					if ( diJ.ui32Mnemonic == CDisasmArm::MX_M_LDR && diJ.ui8OperandCount >= 2 && (diJ.oOperands[1].mMemory.ui32Flags & MX_DMF_PC_RELATIVE) ) {
						uint32_t ui32V = 0;
						if ( !ReadWord( _daAnalysis, diJ.oOperands[1].mMemory.ui64Address, ui32V ) ) { return false; }
						ui64Table = ui32V;
					}
					else {
						bool bFound = false;
						for ( uint8_t K = 0; K < diJ.ui8OperandCount; ++K ) {
							if ( diJ.oOperands[K].ui8Kind == MX_DOK_IMMEDIATE && (diJ.oOperands[K].ui32Flags & MX_DOF_ADDRESS_ONLY) ) {
								ui64Table = diJ.oOperands[K].ui64Value;
								bFound = true;
							}
						}
						if ( !bFound ) { return false; }
					}
				}
				if ( ui32Scale == 0 && ui32ShiftIndex == UINT32_MAX && (diJ.ui32Mnemonic == CDisasmArm::MX_M_LSL) && Reg( diJ, 0 ) == ui32Index && IsImm( diJ, 2 ) && diJ.oOperands[2].ui64Value == 2 ) {
					ui32ShiftIndex = Reg( diJ, 1 );
					sShiftAt = J;
				}
			}
			if ( ui64Table == UINT64_MAX ) { return false; }
			const uint32_t ui32Idx = ui32Scale == 2 ? ui32Index : ui32ShiftIndex;
			if ( ui32Idx == UINT32_MAX ) { return false; }
			const uint32_t ui32Count = fCount( ui32Idx, MX_DC_ALWAYS, false, ui32Scale == 2 ? I : sShiftAt );
			if ( !ui32Count || !_daAnalysis.Contains( ui64Table ) ) { return false; }
			_jtTable.ui64Table = ui64Table;
			_jtTable.ui8EntryBytes = 4;
			_jtTable.ui32Count = ui32Count;
			_jtTable.bKeepMode = _diJump.ui32Mnemonic == CDisasmArm::MX_M_MOV;
			return true;
		}
		return false;
	}

	/**
	 * Follows an instruction along a path, filling in the addresses it uses when registers holding them are known and the values
	 *	loaded from literal pools.
	 *
	 * \param _daAnalysis The analysis (for reading memory).
	 * \param _tTrack The state, updated.
	 * \param _diInstruction The instruction, to which addresses and destinations may be added.
	 **/
	void CDisasmArmAnalysis::Track( const CDisasmAnalysis &_daAnalysis, CDisasmAnalysis::MX_TRACK &_tTrack, MX_DIS_INSTRUCTION &_diInstruction ) const {
		if ( _diInstruction.ui32Architecture != MX_DA_ARM_A32 ) { return; }
		if ( !_diInstruction.Valid() ) {
			_tTrack.ui64Known = 0;
			return;
		}
		auto fKnown = [&]( uint32_t _ui32Reg ) { return _ui32Reg < 15 && (_tTrack.ui64Known & (1ULL << _ui32Reg)); };
		auto fValue = [&]( uint32_t _ui32Reg ) { return _ui32Reg < 15 ? uint32_t( _tTrack.ui64Values[_ui32Reg] ) : uint32_t( 0 ); };
		const bool bThumb = (_diInstruction.ui32Mode & MX_DM_THUMB) != 0;
		const uint32_t ui32Pc = uint32_t( _diInstruction.ui64Address + (bThumb ? 4 : 8) );

		for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
			MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind != MX_DOK_MEMORY || !(doOp.mMemory.ui32Flags & MX_DMF_BASE) || (doOp.mMemory.ui32Flags & (MX_DMF_ADDRESS_KNOWN | MX_DMF_MULTIPLE)) ) { continue; }
			const uint32_t ui32Base = doOp.mMemory.rBase.ui32Id;
			if ( !fKnown( ui32Base ) ) { continue; }
			uint32_t ui32Addr = fValue( ui32Base );
			if ( doOp.mMemory.ui32Flags & MX_DMF_PRE_INDEXED ) {
				if ( doOp.mMemory.rIndex.Valid() ) {
					const uint32_t ui32Idx = doOp.mMemory.rIndex.ui32Id;
					if ( !fKnown( ui32Idx ) || doOp.sShift.ui8Kind != MX_DSH_NONE ) { continue; }
					ui32Addr = (doOp.ui32Flags & MX_DOF_NEGATED) ? ui32Addr - fValue( ui32Idx ) : ui32Addr + fValue( ui32Idx );
				}
				else { ui32Addr += uint32_t( doOp.mMemory.i64Displacement ); }
			}
			if ( !_daAnalysis.Contains( ui32Addr ) ) { continue; }
			doOp.mMemory.ui64Address = ui32Addr;
			doOp.mMemory.ui32Flags |= MX_DMF_ADDRESS_KNOWN;
			doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
		}

		const uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
		const bool bAlways = _diInstruction.ui8Condition == MX_DC_ALWAYS;
		if ( (ui32Mn == CDisasmArm::MX_M_BX || ui32Mn == CDisasmArm::MX_M_BLX) && !_diInstruction.ui8TargetCount && (_diInstruction.ui32FlowFlags & MX_DFF_INDIRECT) ) {
			const uint32_t ui32Src = Reg( _diInstruction, 0 );
			if ( fKnown( ui32Src ) && ui32Src != CDisasmArm::MX_R_LR ) {
				uint64_t ui64Target = fValue( ui32Src );
				uint32_t ui32Mode = _diInstruction.ui32Mode;
				CodeAddress( ui64Target, ui32Mode );
				if ( _daAnalysis.Contains( ui64Target ) ) {
					CDisassemblerBase::AddTarget( _diInstruction, ui64Target );
					_diInstruction.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
					if ( (ui32Mode ^ _diInstruction.ui32Mode) & MX_DM_THUMB ) {
						_diInstruction.ui32Effects |= MX_DEF_ISA_SWITCH;
						_diInstruction.ui32ModeAfter = ui32Mode;
					}
				}
			}
		}

		bool bResult = false;
		uint32_t ui32Dst = UINT32_MAX;
		uint32_t ui32Result = 0;
		bool bLiteral = false;
		const uint8_t ui8Form = uint8_t( _diInstruction.ui32Form & 0xFF );
		auto fOp2 = [&]( uint8_t _ui8Op, uint32_t &_ui32V ) {
			if ( IsImm( _diInstruction, _ui8Op ) ) {
				_ui32V = uint32_t( _diInstruction.oOperands[_ui8Op].ui64Value );
				return true;
			}
			if ( IsPlainReg( _diInstruction, _ui8Op ) ) {
				const uint32_t ui32R = Reg( _diInstruction, _ui8Op );
				if ( ui32R == CDisasmArm::MX_R_PC ) {
					_ui32V = ui32Pc;
					return true;
				}
				if ( fKnown( ui32R ) ) {
					_ui32V = fValue( ui32R );
					return true;
				}
			}
			return false;
		};
		switch ( ui32Mn ) {
			case CDisasmArm::MX_M_LDR : {
				if ( _diInstruction.ui8OperandCount >= 2 && _diInstruction.oOperands[1].ui8Kind == MX_DOK_MEMORY && (_diInstruction.oOperands[1].mMemory.ui32Flags & MX_DMF_PC_RELATIVE) ) {
					uint32_t ui32V = 0;
					if ( ReadWord( _daAnalysis, _diInstruction.oOperands[1].mMemory.ui64Address, ui32V ) ) {
						ui32Dst = Reg( _diInstruction, 0 );
						ui32Result = ui32V;
						bResult = true;
						bLiteral = true;
					}
				}
				break;
			}
			case CDisasmArm::MX_M_MOV : {}
			case CDisasmArm::MX_M_MVN : {
				const uint8_t ui8Src = (ui8Form == CDisasmArm::MX_F_DP_MOV || ui8Form == CDisasmArm::MX_F_T_IMM8 || ui8Form == CDisasmArm::MX_F_T_ALU || ui8Form == CDisasmArm::MX_F_T_HI) ? 1 : 0xFF;
				uint32_t ui32V = 0;
				if ( ui8Src != 0xFF && fOp2( ui8Src, ui32V ) ) {
					ui32Dst = Reg( _diInstruction, 0 );
					ui32Result = ui32Mn == CDisasmArm::MX_M_MVN ? ~ui32V : ui32V;
					bResult = true;
				}
				break;
			}
			case CDisasmArm::MX_M_ADD : {}
			case CDisasmArm::MX_M_SUB : {}
			case CDisasmArm::MX_M_ORR : {}
			case CDisasmArm::MX_M_EOR : {}
			case CDisasmArm::MX_M_BIC : {}
			case CDisasmArm::MX_M_AND : {
				uint32_t ui32A = 0, ui32B = 0;
				bool bOk = false;
				if ( ui8Form == CDisasmArm::MX_F_DP || ui8Form == CDisasmArm::MX_F_T_ADD3 || ui8Form == CDisasmArm::MX_F_T_ADDI3 || ui8Form == CDisasmArm::MX_F_T_ADR ) {
					bOk = fOp2( 1, ui32A ) && fOp2( 2, ui32B );
					if ( ui8Form == CDisasmArm::MX_F_T_ADR && Reg( _diInstruction, 1 ) == CDisasmArm::MX_R_PC ) { ui32A &= ~3U; }
				}
				else if ( ui8Form == CDisasmArm::MX_F_T_IMM8 || ui8Form == CDisasmArm::MX_F_T_ALU || ui8Form == CDisasmArm::MX_F_T_HI ) {
					bOk = fOp2( 0, ui32A ) && fOp2( 1, ui32B );
				}
				if ( bOk ) {
					switch ( ui32Mn ) {
						case CDisasmArm::MX_M_ADD : { ui32Result = ui32A + ui32B; break; }
						case CDisasmArm::MX_M_SUB : { ui32Result = ui32A - ui32B; break; }
						case CDisasmArm::MX_M_ORR : { ui32Result = ui32A | ui32B; break; }
						case CDisasmArm::MX_M_EOR : { ui32Result = ui32A ^ ui32B; break; }
						case CDisasmArm::MX_M_BIC : { ui32Result = ui32A & ~ui32B; break; }
						default : { ui32Result = ui32A & ui32B; break; }
					}
					ui32Dst = Reg( _diInstruction, 0 );
					bResult = true;
				}
				break;
			}
			case CDisasmArm::MX_M_LSL : {
				uint32_t ui32A = 0;
				if ( (ui8Form == CDisasmArm::MX_F_SHIFT || ui8Form == CDisasmArm::MX_F_T_SHIFT) && fOp2( 1, ui32A ) && IsImm( _diInstruction, 2 ) ) {
					const uint32_t ui32S = uint32_t( _diInstruction.oOperands[2].ui64Value );
					ui32Result = ui32S >= 32 ? 0 : (ui32A << ui32S);
					ui32Dst = Reg( _diInstruction, 0 );
					bResult = true;
				}
				break;
			}
			default : {}
		}
		for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount && I < MX_DL_MAX_REGISTERS; ++I ) {
			if ( _diInstruction.rWritten[I].ui32Id < 15 ) { _tTrack.ui64Known &= ~(1ULL << _diInstruction.rWritten[I].ui32Id); }
		}
		if ( bResult && bAlways && ui32Dst < 15 ) {
			_tTrack.ui64Values[ui32Dst] = ui32Result;
			_tTrack.ui64Known |= 1ULL << ui32Dst;
			const uint32_t ui32Addr = ui32Result & ~1U;
			if ( (bLiteral || ui32Dst != CDisasmArm::MX_R_SP) && _daAnalysis.Contains( ui32Addr ) && _diInstruction.ui8OperandCount < MX_DL_MAX_OPERANDS ) {
				bool bHas = false;
				for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
					if ( _diInstruction.oOperands[I].ui8Kind == MX_DOK_IMMEDIATE && _diInstruction.oOperands[I].ui64Value == ui32Addr && _diInstruction.oOperands[I].ui8ValueBytes >= 4 ) { bHas = true; }
				}
				if ( !bHas && (bLiteral || !(ui32Result & 1)) ) {
					MX_DIS_OPERAND doImm;
					doImm.ui8Kind = MX_DOK_IMMEDIATE;
					doImm.ui64Value = (ui32Result & 1) ? ui32Result : ui32Addr;
					doImm.ui8ValueBytes = 4;
					doImm.ui32SizeBits = 32;
					doImm.ui8DataKind = MX_DDK_POINTER;
					doImm.ui32Flags = MX_DOF_IMPLICIT;
					if ( !(ui32Result & 1) ) { CDisassemblerBase::AddOperand( _diInstruction, doImm ); }
				}
			}
		}
		if ( _diInstruction.ui8Flow == MX_DFL_CALL || _diInstruction.ui8Flow == MX_DFL_CALL_COND ) {
			_tTrack.ui64Known &= ~ui64CallerSaved;
		}
	}

	/**
	 * Converts a code address read from memory to the address and the state it runs in (bit 0 set means Thumb).
	 *
	 * \param _ui64Address The address, changed in place.
	 * \param _ui32Mode The MX_DIS_MODE, changed in place.
	 **/
	void CDisasmArmAnalysis::CodeAddress( uint64_t &_ui64Address, uint32_t &_ui32Mode ) const {
		if ( _ui64Address & 1 ) {
			_ui64Address &= ~uint64_t( 1 );
			_ui32Mode |= MX_DM_THUMB;
		}
		else { _ui32Mode &= ~uint32_t( MX_DM_THUMB ); }
	}

	/**
	 * Reads a 32-bit little-endian word from the snapshot.
	 *
	 * \param _daAnalysis The analysis.
	 * \param _ui64Address The address.
	 * \param _ui32Value Receives the word.
	 * \return Returns true if the 4 bytes could be read.
	 **/
	bool CDisasmArmAnalysis::ReadWord( const CDisasmAnalysis &_daAnalysis, uint64_t _ui64Address, uint32_t &_ui32Value ) {
		uint8_t ui8B[4];
		if ( _daAnalysis.Read( _ui64Address, ui8B, 4 ) != 4 ) { return false; }
		_ui32Value = uint32_t( ui8B[0] ) | (uint32_t( ui8B[1] ) << 8) | (uint32_t( ui8B[2] ) << 16) | (uint32_t( ui8B[3] ) << 24);
		return true;
	}

}	// namespace mx
