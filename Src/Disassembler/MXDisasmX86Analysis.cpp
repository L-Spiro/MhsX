#include "MXDisasmX86Analysis.h"
#include "MXDisasmX86.h"

#include <algorithm>


namespace mx {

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
	bool CDisasmX86Analysis::JumpTable( const CDisasmAnalysis &_daAnalysis, const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sHistory,
		const MX_DIS_INSTRUCTION &_diJump, CDisasmAnalysis::MX_JUMP_TABLE &_jtTable ) const {
		_jtTable = CDisasmAnalysis::MX_JUMP_TABLE();
		if ( !_diJump.ui8ExplicitOperands || _diJump.ui32Mnemonic != CDisasmX86::MX_M_JMP || (!_pdiHistory && _sHistory) ) { return false; }
		const uint32_t ui32Ptr = _daAnalysis.PointerBytes();
		if ( ui32Ptr != 4 && ui32Ptr != 8 ) { return false; }
		MX_HISTORY hHistory;
		hHistory.pdiInstructions = _pdiHistory;
		hHistory.sCount = _sHistory;
		hHistory.ui32AddressBits = ui32Ptr * 8;
		const MX_DIS_OPERAND & doOp = _diJump.oOperands[0];
		if ( doOp.ui8Kind == MX_DOK_MEMORY ) {
			const MX_DIS_MEMORY & dmMem = doOp.mMemory;
			if ( !dmMem.rIndex.Valid() || dmMem.rIndex.ui8Class != MX_DRC_GENERAL || dmMem.ui8Scale != ui32Ptr || (dmMem.ui32Flags & MX_DMF_PC_RELATIVE) ) { return false; }
			if ( (dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT) ) { return false; }
			uint64_t ui64Table = 0;
			if ( !ConstantPart( hHistory, _sHistory, dmMem, 0, ui64Table ) ) { return false; }
			_jtTable.ui64Table = ui64Table;
			_jtTable.ui8EntryBytes = uint8_t( ui32Ptr );
			_jtTable.ui64Base = 0;
			_jtTable.bSigned = false;
			return Bound( _daAnalysis, hHistory, _sHistory, dmMem.rIndex.ui32Parent, _jtTable );
		}
		if ( doOp.ui8Kind == MX_DOK_REGISTER && (doOp.rRegister.ui8Class == MX_DRC_GENERAL || doOp.rRegister.ui8Class == MX_DRC_STACK_POINTER) ) {
			const MX_VALUE vValue = Evaluate( hHistory, _sHistory, doOp.rRegister.ui32Parent, 0 );
			if ( vValue.ui8Kind != MX_VK_LOAD ) { return false; }
			if ( vValue.ui8Bytes != 4 && vValue.ui8Bytes != 8 ) { return false; }
			if ( vValue.ui8Bytes < ui32Ptr && !vValue.ui64Value ) { return false; }
			_jtTable.ui64Table = vValue.ui64Table;
			_jtTable.ui8EntryBytes = vValue.ui8Bytes;
			_jtTable.ui64Base = vValue.ui64Value;
			_jtTable.bSigned = vValue.bSigned;
			return Bound( _daAnalysis, hHistory, vValue.ui32Position, vValue.ui32Index, _jtTable );
		}
		return false;
	}

	/**
	 * Finds what is known of a register before a position in the history.
	 *
	 * \param _hHistory The history.
	 * \param _sPosition The position (the instructions before it are searched).
	 * \param _ui32Register The full register.
	 * \param _ui32Depth The depth of recursion.
	 * \return Returns the value.
	 **/
	CDisasmX86Analysis::MX_VALUE CDisasmX86Analysis::Evaluate( const MX_HISTORY &_hHistory, size_t _sPosition, uint32_t _ui32Register, uint32_t _ui32Depth ) {
		MX_VALUE vRet;
		if ( _ui32Depth > 8 || _ui32Register == MX_DV_NO_REGISTER ) { return vRet; }
		const uint64_t ui64Mask = _hHistory.ui32AddressBits >= 64 ? UINT64_MAX : ((uint64_t( 1 ) << _hHistory.ui32AddressBits) - 1);
		for ( size_t sPos = std::min( _sPosition, _hHistory.sCount ); sPos--; ) {
			const MX_DIS_INSTRUCTION & diI = _hHistory.pdiInstructions[sPos];
			if ( diI.ui8Flow == MX_DFL_CALL || diI.ui8Flow == MX_DFL_INTERRUPT ) { return vRet; }
			if ( Destination( diI ) != _ui32Register ) { continue; }
			const MX_DIS_OPERAND & doDst = diI.oOperands[0];
			const MX_DIS_OPERAND * pdoSrc = diI.ui8ExplicitOperands >= 2 ? &diI.oOperands[1] : nullptr;
			switch ( diI.ui32Mnemonic ) {
				case CDisasmX86::MX_M_MOV : {}
				case CDisasmX86::MX_M_MOVZX : {}
				case CDisasmX86::MX_M_MOVSX : {}
				case CDisasmX86::MX_M_MOVSXD : {
					if ( !pdoSrc ) { return vRet; }
					const bool bSigned = diI.ui32Mnemonic == CDisasmX86::MX_M_MOVSX || diI.ui32Mnemonic == CDisasmX86::MX_M_MOVSXD;
					if ( pdoSrc->ui8Kind == MX_DOK_IMMEDIATE ) {
						vRet.ui8Kind = MX_VK_CONSTANT;
						vRet.ui64Value = pdoSrc->ui64Value & ui64Mask;
						return vRet;
					}
					if ( pdoSrc->ui8Kind == MX_DOK_REGISTER ) {
						if ( pdoSrc->rRegister.ui8Class != MX_DRC_GENERAL && pdoSrc->rRegister.ui8Class != MX_DRC_STACK_POINTER ) { return vRet; }
						vRet = Evaluate( _hHistory, sPos, pdoSrc->rRegister.ui32Parent, _ui32Depth + 1 );
						if ( vRet.ui8Kind == MX_VK_LOAD && bSigned ) { vRet.bSigned = true; }
						return vRet;
					}
					if ( pdoSrc->ui8Kind == MX_DOK_MEMORY ) {
						const MX_DIS_MEMORY & dmMem = pdoSrc->mMemory;
						const uint32_t ui32Bytes = pdoSrc->ui32SizeBits / 8;
						if ( !dmMem.rIndex.Valid() || dmMem.rIndex.ui8Class != MX_DRC_GENERAL || dmMem.ui8Scale != ui32Bytes ) { return vRet; }
						if ( (dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT) ) { return vRet; }
						uint64_t ui64Table = 0;
						if ( !ConstantPart( _hHistory, sPos, dmMem, _ui32Depth + 1, ui64Table ) ) { return vRet; }
						vRet.ui8Kind = MX_VK_LOAD;
						vRet.ui64Table = ui64Table;
						vRet.ui32Index = dmMem.rIndex.ui32Parent;
						vRet.ui32Position = uint32_t( sPos );
						vRet.ui8Bytes = uint8_t( ui32Bytes );
						vRet.bSigned = bSigned && doDst.ui32SizeBits > pdoSrc->ui32SizeBits;
						vRet.ui64Value = 0;
						return vRet;
					}
					return vRet;
				}
				case CDisasmX86::MX_M_LEA : {
					if ( !pdoSrc || pdoSrc->ui8Kind != MX_DOK_MEMORY || pdoSrc->mMemory.rIndex.Valid() ) { return vRet; }
					uint64_t ui64Addr = 0;
					if ( !ConstantPart( _hHistory, sPos, pdoSrc->mMemory, _ui32Depth + 1, ui64Addr ) ) { return vRet; }
					vRet.ui8Kind = MX_VK_CONSTANT;
					vRet.ui64Value = ui64Addr;
					return vRet;
				}
				case CDisasmX86::MX_M_ADD : {
					if ( !pdoSrc ) { return vRet; }
					const MX_VALUE vA = Evaluate( _hHistory, sPos, _ui32Register, _ui32Depth + 1 );
					MX_VALUE vB;
					if ( pdoSrc->ui8Kind == MX_DOK_IMMEDIATE ) {
						vB.ui8Kind = MX_VK_CONSTANT;
						vB.ui64Value = pdoSrc->ui64Value;
					}
					else if ( pdoSrc->ui8Kind == MX_DOK_REGISTER ) { vB = Evaluate( _hHistory, sPos, pdoSrc->rRegister.ui32Parent, _ui32Depth + 1 ); }
					if ( vA.ui8Kind == MX_VK_CONSTANT && vB.ui8Kind == MX_VK_CONSTANT ) {
						vRet = vA;
						vRet.ui64Value = (vA.ui64Value + vB.ui64Value) & ui64Mask;
						return vRet;
					}
					if ( vA.ui8Kind == MX_VK_LOAD && vB.ui8Kind == MX_VK_CONSTANT ) {
						vRet = vA;
						vRet.ui64Value = (vA.ui64Value + vB.ui64Value) & ui64Mask;
						return vRet;
					}
					if ( vA.ui8Kind == MX_VK_CONSTANT && vB.ui8Kind == MX_VK_LOAD ) {
						vRet = vB;
						vRet.ui64Value = (vA.ui64Value + vB.ui64Value) & ui64Mask;
						return vRet;
					}
					return MX_VALUE();
				}
				case CDisasmX86::MX_M_XOR : {
					if ( pdoSrc && pdoSrc->ui8Kind == MX_DOK_REGISTER && pdoSrc->rRegister.ui32Parent == _ui32Register ) {
						vRet.ui8Kind = MX_VK_CONSTANT;
						vRet.ui64Value = 0;
					}
					return vRet;
				}
				default : { return vRet; }
			}
		}
		return vRet;
	}

	/**
	 * Finds the number of entries from the comparison that guards a jump through a table, and a table of byte indices if there is one.
	 *
	 * \param _daAnalysis The analysis.
	 * \param _hHistory The history.
	 * \param _sPosition The position of the instruction that uses the index.
	 * \param _ui32Register The full register holding the index.
	 * \param _jtTable The table (ui32Count, ui64IndexTable, and ui32IndexCount are set).
	 * \return Returns false if the table must not be used (a table of indices without a known size).
	 **/
	bool CDisasmX86Analysis::Bound( const CDisasmAnalysis &_daAnalysis, const MX_HISTORY &_hHistory, size_t _sPosition, uint32_t _ui32Register,
		CDisasmAnalysis::MX_JUMP_TABLE &_jtTable ) {
		uint32_t ui32Regs[8];
		uint32_t ui32RegCount = 0;
		ui32Regs[ui32RegCount++] = _ui32Register;
		auto fHas = [&]( uint32_t _ui32R ) {
			for ( uint32_t I = 0; I < ui32RegCount; ++I ) {
				if ( ui32Regs[I] == _ui32R ) { return true; }
			}
			return false;
		};
		bool bIndexTable = false;
		uint32_t ui32Bound = 0;
		for ( size_t sPos = std::min( _sPosition, _hHistory.sCount ); sPos--; ) {
			const MX_DIS_INSTRUCTION & diI = _hHistory.pdiInstructions[sPos];
			if ( diI.ui8Flow == MX_DFL_CALL ) { break; }
			if ( diI.ui32Mnemonic == CDisasmX86::MX_M_JA || diI.ui32Mnemonic == CDisasmX86::MX_M_JAE ) {
				const bool bAbove = diI.ui32Mnemonic == CDisasmX86::MX_M_JA;
				for ( size_t Q = sPos; Q-- && Q + 3 >= sPos; ) {
					const MX_DIS_INSTRUCTION & diC = _hHistory.pdiInstructions[Q];
					if ( diC.ui32Mnemonic == CDisasmX86::MX_M_CMP && diC.ui8ExplicitOperands >= 2 && diC.oOperands[0].ui8Kind == MX_DOK_REGISTER &&
						diC.oOperands[1].ui8Kind == MX_DOK_IMMEDIATE && fHas( diC.oOperands[0].rRegister.ui32Parent ) ) {
						const uint64_t ui64Mask = diC.oOperands[0].ui32SizeBits >= 64 ? UINT64_MAX : ((uint64_t( 1 ) << diC.oOperands[0].ui32SizeBits) - 1);
						const uint64_t ui64Limit = (diC.oOperands[1].ui64Value & ui64Mask) + (bAbove ? 1 : 0);
						if ( ui64Limit && ui64Limit <= CDisasmAnalysis::MX_AV_MAX_CASES ) { ui32Bound = uint32_t( ui64Limit ); }
						break;
					}
					if ( diC.ui64FlagsWritten ) { break; }
				}
				break;
			}
			const uint32_t ui32Dst = Destination( diI );
			if ( ui32Dst == MX_DV_NO_REGISTER || !fHas( ui32Dst ) ) { continue; }
			const MX_DIS_OPERAND * pdoSrc = diI.ui8ExplicitOperands >= 2 ? &diI.oOperands[1] : nullptr;
			const bool bMove = diI.ui32Mnemonic == CDisasmX86::MX_M_MOV || diI.ui32Mnemonic == CDisasmX86::MX_M_MOVZX || diI.ui32Mnemonic == CDisasmX86::MX_M_MOVSX ||
				diI.ui32Mnemonic == CDisasmX86::MX_M_MOVSXD;
			if ( diI.ui32Mnemonic == CDisasmX86::MX_M_CDQE || diI.ui32Mnemonic == CDisasmX86::MX_M_CWDE ) { continue; }
			if ( bMove && pdoSrc && pdoSrc->ui8Kind == MX_DOK_REGISTER ) {
				if ( ui32RegCount < 8 ) { ui32Regs[ui32RegCount++] = pdoSrc->rRegister.ui32Parent; }
				continue;
			}
			if ( diI.ui32Mnemonic == CDisasmX86::MX_M_MOVZX && pdoSrc && pdoSrc->ui8Kind == MX_DOK_MEMORY && pdoSrc->ui32SizeBits == 8 && !bIndexTable ) {
				const MX_DIS_MEMORY & dmMem = pdoSrc->mMemory;
				uint64_t ui64Index = 0;
				uint32_t ui32Index = MX_DV_NO_REGISTER;
				if ( dmMem.rIndex.Valid() && dmMem.ui8Scale == 1 ) {
					if ( !ConstantPart( _hHistory, sPos, dmMem, 0, ui64Index ) ) { break; }
					ui32Index = dmMem.rIndex.ui32Parent;
				}
				else if ( !dmMem.rIndex.Valid() && dmMem.rBase.Valid() && (dmMem.rBase.ui8Class == MX_DRC_GENERAL || dmMem.rBase.ui8Class == MX_DRC_STACK_POINTER) ) {
					ui64Index = uint64_t( dmMem.i64Displacement ) & (_hHistory.ui32AddressBits >= 64 ? UINT64_MAX : ((uint64_t( 1 ) << _hHistory.ui32AddressBits) - 1));
					ui32Index = dmMem.rBase.ui32Parent;
				}
				else { break; }
				bIndexTable = true;
				_jtTable.ui64IndexTable = ui64Index;
				ui32RegCount = 0;
				ui32Regs[ui32RegCount++] = ui32Index;
				continue;
			}
			break;
		}
		if ( !bIndexTable ) {
			_jtTable.ui32Count = ui32Bound;
			return true;
		}
		if ( !ui32Bound ) { return false; }
		uint32_t ui32Max = 0;
		for ( uint32_t I = 0; I < ui32Bound; ++I ) {
			uint8_t ui8V = 0;
			if ( _daAnalysis.Read( _jtTable.ui64IndexTable + I, &ui8V, 1 ) != 1 ) { return false; }
			ui32Max = std::max<uint32_t>( ui32Max, ui8V );
		}
		_jtTable.ui32IndexCount = ui32Bound;
		_jtTable.ui32Count = ui32Max + 1;
		return true;
	}

	/**
	 * Gets the full register an operand writes, if its first operand is a register that it writes.
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns the parent register, or MX_DV_NO_REGISTER.
	 **/
	uint32_t CDisasmX86Analysis::Destination( const MX_DIS_INSTRUCTION &_diInstruction ) {
		if ( !_diInstruction.ui8ExplicitOperands ) { return MX_DV_NO_REGISTER; }
		const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
		if ( doOp.ui8Kind != MX_DOK_REGISTER || !(doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE)) ) { return MX_DV_NO_REGISTER; }
		if ( doOp.rRegister.ui8Class != MX_DRC_GENERAL && doOp.rRegister.ui8Class != MX_DRC_STACK_POINTER ) { return MX_DV_NO_REGISTER; }
		return doOp.rRegister.ui32Parent;
	}

	/**
	 * Gets the address in a memory operand made of an optional constant base and a displacement.
	 *
	 * \param _hHistory The history.
	 * \param _sPosition The position of the instruction.
	 * \param _dmMemory The memory operand.
	 * \param _ui32Depth The depth of recursion.
	 * \param _ui64Address Receives the address (not counting the index).
	 * \return Returns false if the base is not a known constant.
	 **/
	bool CDisasmX86Analysis::ConstantPart( const MX_HISTORY &_hHistory, size_t _sPosition, const MX_DIS_MEMORY &_dmMemory, uint32_t _ui32Depth,
		uint64_t &_ui64Address ) {
		const uint64_t ui64Mask = _hHistory.ui32AddressBits >= 64 ? UINT64_MAX : ((uint64_t( 1 ) << _hHistory.ui32AddressBits) - 1);
		if ( _dmMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN ) {
			if ( _dmMemory.rIndex.Valid() && (_dmMemory.ui32Flags & MX_DMF_PC_RELATIVE) ) { return false; }
			_ui64Address = _dmMemory.ui64Address & ui64Mask;
			return true;
		}
		uint64_t ui64Base = 0;
		if ( _dmMemory.rBase.Valid() ) {
			if ( _dmMemory.rBase.ui8Class != MX_DRC_GENERAL && _dmMemory.rBase.ui8Class != MX_DRC_STACK_POINTER ) { return false; }
			const MX_VALUE vBase = Evaluate( _hHistory, _sPosition, _dmMemory.rBase.ui32Parent, _ui32Depth + 1 );
			if ( vBase.ui8Kind != MX_VK_CONSTANT ) { return false; }
			ui64Base = vBase.ui64Value;
		}
		_ui64Address = (ui64Base + uint64_t( _dmMemory.i64Displacement )) & ui64Mask;
		return true;
	}

}	// namespace mx
