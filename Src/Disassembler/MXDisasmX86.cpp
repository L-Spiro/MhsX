#include "MXDisasmX86.h"

#include <cstring>


namespace mx {

	/** What is known while one instruction is decoded. */
	struct CDisasmX86::MX_STATE {
		const uint8_t *														pui8Bytes = nullptr;									/**< The bytes. */
		size_t																sSize = 0;												/**< The number of bytes available (at most 15). */
		size_t																sPos = 0;												/**< The next byte to read. */
		uint32_t															ui32Mode = 32;											/**< The code size (16, 32, or 64). */
		uint32_t															ui32OpSize = 32;										/**< The operand size. */
		uint32_t															ui32AddrSize = 32;										/**< The address size. */
		uint32_t															ui32Segment = MX_DV_NO_REGISTER;						/**< The segment override, or MX_DV_NO_REGISTER. */
		uint16_t															ui16Flags = 0;											/**< MX_OPCODE_FLAGS of the opcode. */
		uint8_t																ui8Rex = 0;												/**< The REX prefix (0 if none). */
		uint8_t																ui8LastRep = 0;											/**< The last of F2 and F3 (0 if neither). */
		uint8_t																ui8ModRm = 0;											/**< The ModRM byte. */
		uint8_t																ui8Mod = 0;												/**< ModRM.mod. */
		uint8_t																ui8Reg = 0;												/**< ModRM.reg (with REX.R). */
		uint8_t																ui8Rm = 0;												/**< ModRM.rm (with REX.B for registers). */
		uint8_t																ui8VexV = 0;											/**< VEX.vvvv (not inverted). */
		uint8_t																ui8VexW = 0;											/**< VEX.W. */
		uint8_t																ui8DispBytes = 0;										/**< The size of the displacement. */
		uint8_t																ui8DispPos = 0;											/**< The offset of the displacement. */
		bool																bLock = false;											/**< LOCK is present. */
		bool																bRep = false;											/**< F3 is present. */
		bool																bRepne = false;											/**< F2 is present. */
		bool																bOpSize = false;										/**< 66 is present. */
		bool																bAddrSize = false;										/**< 67 is present. */
		bool																bModRm = false;											/**< The ModRM byte has been read. */
		bool																bMemory = false;										/**< mMemory holds the ModRM memory operand. */
		bool																bVex = false;											/**< A VEX prefix is present. */
		uint8_t																ui8Encoding = 0;										/**< 0: legacy, 1: VEX, 2: EVEX, 3: XOP, 4: 3DNow!. */
		uint8_t																ui8Pp = 0;												/**< VEX.pp/EVEX.pp/XOP.pp. */
		uint8_t																ui8L = 0;												/**< VEX.L/EVEX.L'L/XOP.L. */
		uint8_t																ui8Aaa = 0;												/**< EVEX.aaa (the opmask). */
		uint8_t																ui8EvexRp = 0;											/**< EVEX.R' (not inverted): bit 4 of ModRM.reg. */
		uint8_t																ui8EvexVp = 0;											/**< EVEX.V' (not inverted): bit 4 of VEX.vvvv or of a VSIB index. */
		uint8_t																ui8EvexX = 0;											/**< EVEX.X (not inverted): bit 4 of ModRM.rm for registers. */
		uint8_t																ui8VexVRaw = 0;											/**< VEX.vvvv/EVEX.vvvv (not inverted) before it is limited to 3 bits outside 64-bit mode. */
		uint8_t																ui8Sib = 0;												/**< The SIB byte. */
		uint8_t																ui8ImmByte = 0;											/**< The immediate byte holding a register (/is4) and an imm4. */
		uint8_t																ui8LowOp = 0xFF;										/**< An operand whose low part only is read (MX_SI_LOW8, MX_SI_LOW16, shift counts), or 0xFF. */
		uint8_t																ui8LowBits = 0;											/**< The size of the part of ui8LowOp that is read. */
		bool																bEvexZ = false;											/**< EVEX.z (zeroing). */
		bool																bEvexB = false;											/**< EVEX.b (broadcast, rounding, or SAE). */
		bool																bSib = false;											/**< A SIB byte was read. */
		bool																bImmByte = false;										/**< ui8ImmByte has been read. */
		bool																bZeroIdiom = false;										/**< The instruction is a zeroing idiom. */
		const MX_SIMD *														psSimd = nullptr;										/**< The SIMD encoding, if any. */
		bool																bTruncated = false;										/**< The bytes ran out. */
		MX_DIS_MEMORY														mMemory;												/**< The ModRM memory operand. */


		// == Functions.
		/**
		 * Reads a byte.
		 *
		 * \param _ui8Value Receives the byte.
		 * \return Returns false if the bytes ran out.
		 **/
		bool																Byte( uint8_t &_ui8Value ) {
			if ( sPos >= sSize ) {
				bTruncated = true;
				_ui8Value = 0;
				return false;
			}
			_ui8Value = pui8Bytes[sPos++];
			return true;
		}

		/**
		 * Reads a little-endian value.
		 *
		 * \param _ui32Bytes The size, in bytes (1 to 8).
		 * \param _ui64Value Receives the value.
		 * \return Returns false if the bytes ran out.
		 **/
		bool																Value( uint32_t _ui32Bytes, uint64_t &_ui64Value ) {
			_ui64Value = 0;
			if ( sPos + _ui32Bytes > sSize ) {
				bTruncated = true;
				sPos = sSize;
				return false;
			}
			for ( uint32_t I = _ui32Bytes; I--; ) { _ui64Value = (_ui64Value << 8) | pui8Bytes[sPos+I]; }
			sPos += _ui32Bytes;
			return true;
		}

		/**
		 * Gets the REX.W bit.
		 *
		 * \return Returns true if REX.W (or VEX.W in 64-bit mode) is set.
		 **/
		bool																RexW() const { return (ui8Rex & 0x08) != 0; }
	};

	CDisasmX86::CDisasmX86( uint32_t _ui32Architecture ) :
		m_ui32Architecture( (_ui32Architecture == MX_DA_X86_16 || _ui32Architecture == MX_DA_X86_32) ? _ui32Architecture : uint32_t( MX_DA_X86_64 ) ) {
	}
	CDisasmX86::~CDisasmX86() {
	}

	// == Functions.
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
	bool CDisasmX86::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, m_ui32Architecture );
		_diInstruction.ui8Level = _ui8Level;
		if ( !_pui8Bytes || !_sSize ) {
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		MX_STATE sState;
		sState.pui8Bytes = _pui8Bytes;
		sState.sSize = _sSize < 15 ? _sSize : 15;
		sState.ui32Mode = m_ui32Architecture == MX_DA_X86_16 ? 16 : (m_ui32Architecture == MX_DA_X86_32 ? 32 : 64);
		if ( _dcContext.ui32Mode & MX_DM_LONG ) { sState.ui32Mode = 64; }
		else if ( _dcContext.ui32Mode & (MX_DM_OPERAND_16 | MX_DM_REAL | MX_DM_VIRTUAL_8086) ) { sState.ui32Mode = 16; }
		else if ( _dcContext.ui32Mode & MX_DM_OPERAND_32 ) { sState.ui32Mode = 32; }

		DecodePrefixes( sState, _diInstruction );
		MX_OPCODE oOp;
		uint32_t ui32Map = 0;
		bool bDone = false;
		if ( !SelectOpcode( sState, _dcContext, oOp, ui32Map, bDone, _diInstruction ) ) {
			if ( !_diInstruction.ui32Errors && !sState.bTruncated ) { _diInstruction.ui32Errors = MX_DER_BAD_OPCODE; }
		}
		if ( !bDone && !_diInstruction.ui32Errors ) {
			BuildOperands( sState, _dcContext, oOp, _diInstruction );
		}
		else if ( bDone && _diInstruction.ui32Mnemonic == MX_M_INVALID ) { _diInstruction.ui32Mnemonic = oOp.ui16Mnemonic; }
		Finish( sState, _dcContext, oOp, _ui8Level, _diInstruction );
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Determines whether bytes are padding (NOP forms, INT3).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext Where and how to decode.
	 * \param _ui32Align The alignment the padding leads up to, or 0.
	 * \return Returns the length of the padding instruction, or 0.
	 **/
	size_t CDisasmX86::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t /*_ui32Align*/ ) const {
		if ( !_pui8Bytes || !_sSize ) { return 0; }
		if ( _pui8Bytes[0] == 0xCC ) { return 1; }
		MX_DIS_INSTRUCTION diInstr;
		if ( !Decode( _pui8Bytes, _sSize, _dcContext, MX_DDL_INFO, diInstr ) ) { return 0; }
		if ( diInstr.ui32Mnemonic == MX_M_NOP ) { return diInstr.ui8Size; }
		if ( diInstr.ui32Mnemonic == MX_M_XCHG && diInstr.ui8OperandCount == 2 && diInstr.oOperands[0].ui8Kind == MX_DOK_REGISTER &&
			diInstr.oOperands[1].ui8Kind == MX_DOK_REGISTER && diInstr.oOperands[0].rRegister.ui32Id == diInstr.oOperands[1].rRegister.ui32Id ) { return diInstr.ui8Size; }
		if ( diInstr.ui32Mnemonic == MX_M_LEA && diInstr.ui8OperandCount == 2 && diInstr.oOperands[1].ui8Kind == MX_DOK_MEMORY ) {
			const MX_DIS_MEMORY & dmMem = diInstr.oOperands[1].mMemory;
			if ( dmMem.i64Displacement == 0 && dmMem.rBase.Valid() && !dmMem.rIndex.Valid() && dmMem.rBase.ui32Id == diInstr.oOperands[0].rRegister.ui32Id ) { return diInstr.ui8Size; }
		}
		return 0;
	}

	/**
	 * Describes a register.
	 *
	 * \param _ui32Id The MX_REGISTERS ID.
	 * \return Returns the register (with ui32Id MX_DV_NO_REGISTER if _ui32Id is not a register).
	 **/
	MX_DIS_REGISTER CDisasmX86::Register( uint32_t _ui32Id ) {
		MX_DIS_REGISTER drReg;
		if ( _ui32Id >= MX_R_TOTAL ) { return drReg; }
		drReg.ui32Id = _ui32Id;
		drReg.ui32Parent = _ui32Id;
		auto fGpr = [&]( uint32_t _ui32Index, uint16_t _ui16Bits, uint16_t _ui16Offset ) {
			drReg.ui32Parent = MX_R_RAX + _ui32Index;
			drReg.ui16SizeBits = _ui16Bits;
			drReg.ui16OffsetBits = _ui16Offset;
			drReg.ui16Index = uint16_t( _ui32Index );
			drReg.ui8Class = (_ui32Index == 4) ? uint8_t( MX_DRC_STACK_POINTER ) : uint8_t( MX_DRC_GENERAL );
		};
		if ( _ui32Id < MX_R_RAX + 16 ) { fGpr( _ui32Id - MX_R_RAX, 64, 0 ); }
		else if ( _ui32Id == MX_R_RIP ) {
			drReg.ui16SizeBits = 64;
			drReg.ui8Class = MX_DRC_PROGRAM_COUNTER;
		}
		else if ( _ui32Id == MX_R_RFLAGS ) {
			drReg.ui16SizeBits = 64;
			drReg.ui8Class = MX_DRC_STATUS;
		}
		else if ( _ui32Id >= MX_R_ES && _ui32Id < MX_R_ES + 6 ) {
			drReg.ui16SizeBits = 16;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_ES );
			drReg.ui8Class = MX_DRC_SEGMENT;
		}
		else if ( _ui32Id >= MX_R_ST0 && _ui32Id < MX_R_ST0 + 8 ) {
			drReg.ui16SizeBits = 80;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_ST0 );
			drReg.ui8Class = MX_DRC_FPU;
		}
		else if ( _ui32Id >= MX_R_EAX && _ui32Id < MX_R_EAX + 16 ) { fGpr( _ui32Id - MX_R_EAX, 32, 0 ); }
		else if ( _ui32Id >= MX_R_AX && _ui32Id < MX_R_AX + 16 ) { fGpr( _ui32Id - MX_R_AX, 16, 0 ); }
		else if ( _ui32Id >= MX_R_AL && _ui32Id < MX_R_AL + 16 ) { fGpr( _ui32Id - MX_R_AL, 8, 0 ); }
		else if ( _ui32Id >= MX_R_AH && _ui32Id < MX_R_AH + 4 ) { fGpr( _ui32Id - MX_R_AH, 8, 8 ); }
		else if ( _ui32Id == MX_R_EIP || _ui32Id == MX_R_IP ) {
			drReg.ui32Parent = MX_R_RIP;
			drReg.ui16SizeBits = _ui32Id == MX_R_EIP ? 32 : 16;
			drReg.ui8Class = MX_DRC_PROGRAM_COUNTER;
		}
		else if ( _ui32Id == MX_R_EFLAGS || _ui32Id == MX_R_FLAGS ) {
			drReg.ui32Parent = MX_R_RFLAGS;
			drReg.ui16SizeBits = _ui32Id == MX_R_EFLAGS ? 32 : 16;
			drReg.ui8Class = MX_DRC_STATUS;
		}
		else if ( _ui32Id >= MX_R_CR0 && _ui32Id < MX_R_CR0 + 16 ) {
			drReg.ui16SizeBits = 64;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_CR0 );
			drReg.ui8Class = MX_DRC_CONTROL;
		}
		else if ( _ui32Id >= MX_R_DR0 && _ui32Id < MX_R_DR0 + 16 ) {
			drReg.ui16SizeBits = 64;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_DR0 );
			drReg.ui8Class = MX_DRC_DEBUG;
		}
		else if ( _ui32Id >= MX_R_TR0 && _ui32Id < MX_R_TR0 + 8 ) {
			drReg.ui16SizeBits = 32;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_TR0 );
			drReg.ui8Class = MX_DRC_TEST;
		}
		else if ( _ui32Id >= MX_R_FPCW && _ui32Id <= MX_R_FPTW ) {
			drReg.ui16SizeBits = 16;
			drReg.ui8Class = MX_DRC_FPU_CONTROL;
		}
		else if ( _ui32Id >= MX_R_GDTR && _ui32Id <= MX_R_TR ) {
			drReg.ui16SizeBits = (_ui32Id <= MX_R_IDTR) ? 80 : 16;
			drReg.ui8Class = MX_DRC_DESCRIPTOR_TABLE;
		}
		else if ( _ui32Id >= MX_R_MM0 && _ui32Id < MX_R_MM0 + 8 ) {
			drReg.ui16SizeBits = 64;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_MM0 );
			drReg.ui8Class = MX_DRC_MMX;
		}
		else if ( _ui32Id >= MX_R_XMM0 && _ui32Id < MX_R_ZMM0 + 32 ) {
			const uint32_t ui32Bank = (_ui32Id - MX_R_XMM0) / 32;
			drReg.ui32Parent = MX_R_ZMM0 + (_ui32Id - MX_R_XMM0) % 32;
			drReg.ui16SizeBits = uint16_t( 128 << ui32Bank );
			drReg.ui16Index = uint16_t( (_ui32Id - MX_R_XMM0) % 32 );
			drReg.ui8Class = MX_DRC_VECTOR;
		}
		else if ( _ui32Id >= MX_R_K0 && _ui32Id < MX_R_K0 + 8 ) {
			drReg.ui16SizeBits = 64;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_K0 );
			drReg.ui8Class = MX_DRC_MASK;
		}
		else if ( _ui32Id == MX_R_MXCSR ) {
			drReg.ui16SizeBits = 32;
			drReg.ui8Class = MX_DRC_VECTOR_CONTROL;
		}
		else if ( _ui32Id >= MX_R_TMM0 && _ui32Id < MX_R_TMM0 + 8 ) {
			drReg.ui16SizeBits = 8192;
			drReg.ui16Index = uint16_t( _ui32Id - MX_R_TMM0 );
			drReg.ui8Class = MX_DRC_TILE;
		}
		else { return MX_DIS_REGISTER(); }
		return drReg;
	}

	/**
	 * Gets a general register by number and size.
	 *
	 * \param _ui32Index The number (0 to 15).
	 * \param _ui32Bits The size (8, 16, 32, or 64).
	 * \param _bRex True if a REX prefix is present (8-bit numbers 4 to 7 are then SPL, BPL, SIL, DIL rather than AH, CH, DH, BH).
	 * \return Returns the MX_REGISTERS ID.
	 **/
	uint32_t CDisasmX86::Gpr( uint32_t _ui32Index, uint32_t _ui32Bits, bool _bRex ) {
		_ui32Index &= 15;
		switch ( _ui32Bits ) {
			case 8 : {
				if ( !_bRex && _ui32Index >= 4 && _ui32Index < 8 ) { return MX_R_AH + (_ui32Index - 4); }
				return MX_R_AL + _ui32Index;
			}
			case 16 : { return MX_R_AX + _ui32Index; }
			case 32 : { return MX_R_EAX + _ui32Index; }
			default : { return MX_R_RAX + _ui32Index; }
		}
	}

	/**
	 * Gets the condition tested by a condition code (the low 4 bits of Jcc, SETcc, and CMOVcc opcodes).
	 *
	 * \param _ui32Code The condition code.
	 * \return Returns the MX_DIS_CONDITION.
	 **/
	uint8_t CDisasmX86::Condition( uint32_t _ui32Code ) {
		static const uint8_t ui8Map[16] = {
			MX_DC_VS, MX_DC_VC, MX_DC_LO, MX_DC_HS, MX_DC_EQ, MX_DC_NE, MX_DC_LS, MX_DC_HI,
			MX_DC_MI, MX_DC_PL, MX_DC_PE, MX_DC_PO, MX_DC_LT, MX_DC_GE, MX_DC_LE, MX_DC_GT,
		};
		return ui8Map[_ui32Code & 15];
	}

	/**
	 * Reads the prefixes.
	 *
	 * \param _sState The decoding state.
	 * \param _diInstruction The instruction (receives the prefixes).
	 **/
	void CDisasmX86::DecodePrefixes( MX_STATE &_sState, MX_DIS_INSTRUCTION &_diInstruction ) {
		while ( _sState.sPos < _sState.sSize ) {
			const uint8_t ui8B = _sState.pui8Bytes[_sState.sPos];
			MX_DIS_PREFIX dpPrefix;
			dpPrefix.ui8Offset = uint8_t( _sState.sPos );
			dpPrefix.ui8Bytes = 1;
			dpPrefix.ui32Value = ui8B;
			switch ( ui8B ) {
				case 0xF0 : {
					_sState.bLock = true;
					dpPrefix.ui8Kind = MX_DPK_LOCK;
					break;
				}
				case 0xF2 : {
					_sState.bRepne = true;
					_sState.ui8LastRep = ui8B;
					dpPrefix.ui8Kind = MX_DPK_REPNE;
					break;
				}
				case 0xF3 : {
					_sState.bRep = true;
					_sState.ui8LastRep = ui8B;
					dpPrefix.ui8Kind = MX_DPK_REP;
					break;
				}
				case 0x26 : {}
				case 0x2E : {}
				case 0x36 : {}
				case 0x3E : {
					dpPrefix.ui8Kind = MX_DPK_SEGMENT;
					dpPrefix.ui32Value = MX_R_ES + ((ui8B >> 3) & 3);
					if ( _sState.ui32Mode == 64 ) { dpPrefix.bIgnored = true; }
					else { _sState.ui32Segment = dpPrefix.ui32Value; }
					break;
				}
				case 0x64 : {}
				case 0x65 : {
					dpPrefix.ui8Kind = MX_DPK_SEGMENT;
					dpPrefix.ui32Value = MX_R_ES + 4 + (ui8B - 0x64);
					_sState.ui32Segment = dpPrefix.ui32Value;
					break;
				}
				case 0x66 : {
					_sState.bOpSize = true;
					dpPrefix.ui8Kind = MX_DPK_OPERAND_SIZE;
					break;
				}
				case 0x67 : {
					_sState.bAddrSize = true;
					dpPrefix.ui8Kind = MX_DPK_ADDRESS_SIZE;
					break;
				}
				default : {
					if ( _sState.ui32Mode == 64 && (ui8B & 0xF0) == 0x40 ) {
						_sState.ui8Rex = ui8B;
						dpPrefix.ui8Kind = MX_DPK_REX;
						AddPrefix( _diInstruction, dpPrefix );
						++_sState.sPos;
						if ( _sState.sPos < _sState.sSize ) {
							const uint8_t ui8N = _sState.pui8Bytes[_sState.sPos];
							const bool bLegacy = ui8N == 0xF0 || ui8N == 0xF2 || ui8N == 0xF3 || ui8N == 0x26 || ui8N == 0x2E || ui8N == 0x36 || ui8N == 0x3E ||
								ui8N == 0x64 || ui8N == 0x65 || ui8N == 0x66 || ui8N == 0x67 || (ui8N & 0xF0) == 0x40;
							if ( bLegacy ) {
								_diInstruction.pPrefixes[_diInstruction.ui8PrefixCount-1].bIgnored = true;
								_sState.ui8Rex = 0;
								continue;
							}
						}
						return;
					}
					return;
				}
			}
			AddPrefix( _diInstruction, dpPrefix );
			++_sState.sPos;
		}
	}

	/**
	 * Reads the ModRM byte, if it has not been read.
	 *
	 * \param _sState The decoding state.
	 * \return Returns false if the bytes ran out.
	 **/
	bool CDisasmX86::ReadModRm( MX_STATE &_sState ) {
		if ( _sState.bModRm ) { return true; }
		if ( !_sState.Byte( _sState.ui8ModRm ) ) { return false; }
		_sState.bModRm = true;
		_sState.ui8Mod = uint8_t( _sState.ui8ModRm >> 6 );
		_sState.ui8Reg = uint8_t( ((_sState.ui8ModRm >> 3) & 7) | ((_sState.ui8Rex & 0x04) << 1) );
		_sState.ui8Rm = uint8_t( (_sState.ui8ModRm & 7) | ((_sState.ui8Rex & 0x01) << 3) );
		return true;
	}

	/**
	 * Reads the SIB byte and displacement of a ModRM memory operand and builds the memory reference.
	 *
	 * \param _sState The decoding state (the ModRM byte must have been read and ModRM.mod must not be 3).
	 * \return Returns false if the bytes ran out.
	 **/
	bool CDisasmX86::ReadAddress( MX_STATE &_sState ) {
		if ( _sState.bMemory || !_sState.bModRm || _sState.ui8Mod == 3 ) { return true; }
		MX_DIS_MEMORY & dmMem = _sState.mMemory;
		dmMem = MX_DIS_MEMORY();
		dmMem.ui16AddressBits = uint16_t( _sState.ui32AddrSize );
		_sState.bMemory = true;
		uint32_t ui32DefaultSeg = MX_R_DS;
		uint32_t ui32DispBytes = 0;
		const uint8_t ui8Rm = uint8_t( _sState.ui8ModRm & 7 );
		if ( _sState.ui32AddrSize == 16 ) {
			static const int8_t i8Base[8] = { 3, 3, 5, 5, 6, 7, 5, 3 };
			static const int8_t i8Index[8] = { 6, 7, 6, 7, -1, -1, -1, -1 };
			if ( _sState.ui8Mod == 0 && ui8Rm == 6 ) {
				ui32DispBytes = 2;
				dmMem.ui32Flags |= MX_DMF_ABSOLUTE;
			}
			else {
				dmMem.rBase = Register( MX_R_AX + uint32_t( i8Base[ui8Rm] ) );
				dmMem.ui32Flags |= MX_DMF_BASE;
				if ( i8Index[ui8Rm] >= 0 ) {
					dmMem.rIndex = Register( MX_R_AX + uint32_t( i8Index[ui8Rm] ) );
					dmMem.ui8Scale = 1;
					dmMem.ui32Flags |= MX_DMF_INDEX;
				}
				if ( i8Base[ui8Rm] == 5 ) { ui32DefaultSeg = MX_R_SS; }
				ui32DispBytes = _sState.ui8Mod == 1 ? 1 : (_sState.ui8Mod == 2 ? 2 : 0);
			}
		}
		else {
			const uint32_t ui32Bits = _sState.ui32AddrSize;
			if ( ui8Rm == 4 ) {
				uint8_t ui8Sib;
				if ( !_sState.Byte( ui8Sib ) ) { return false; }
				_sState.ui8Sib = ui8Sib;
				_sState.bSib = true;
				const uint32_t ui32Scale = uint32_t( 1 ) << (ui8Sib >> 6);
				const uint32_t ui32Index = ((ui8Sib >> 3) & 7) | ((_sState.ui8Rex & 0x02) << 2);
				const uint32_t ui32Base = (ui8Sib & 7) | ((_sState.ui8Rex & 0x01) << 3);
				if ( ui32Index != 4 ) {
					dmMem.rIndex = Register( Gpr( ui32Index, ui32Bits, true ) );
					dmMem.ui8Scale = uint8_t( ui32Scale );
					dmMem.ui32Flags |= MX_DMF_INDEX;
				}
				if ( (ui8Sib & 7) == 5 && _sState.ui8Mod == 0 ) {
					ui32DispBytes = 4;
					if ( ui32Index == 4 ) { dmMem.ui32Flags |= MX_DMF_ABSOLUTE; }
				}
				else {
					dmMem.rBase = Register( Gpr( ui32Base, ui32Bits, true ) );
					dmMem.ui32Flags |= MX_DMF_BASE;
					if ( (ui32Base & 7) == 4 || (ui32Base & 7) == 5 ) { ui32DefaultSeg = MX_R_SS; }
					ui32DispBytes = _sState.ui8Mod == 1 ? 1 : (_sState.ui8Mod == 2 ? 4 : 0);
				}
			}
			else if ( ui8Rm == 5 && _sState.ui8Mod == 0 ) {
				ui32DispBytes = 4;
				if ( _sState.ui32Mode == 64 ) {
					dmMem.rBase = Register( ui32Bits == 64 ? uint32_t( MX_R_RIP ) : uint32_t( MX_R_EIP ) );
					dmMem.ui32Flags |= MX_DMF_PC_RELATIVE;
				}
				else { dmMem.ui32Flags |= MX_DMF_ABSOLUTE; }
			}
			else {
				dmMem.rBase = Register( Gpr( _sState.ui8Rm, ui32Bits, true ) );
				dmMem.ui32Flags |= MX_DMF_BASE;
				if ( (_sState.ui8Rm & 7) == 5 ) { ui32DefaultSeg = MX_R_SS; }
				ui32DispBytes = _sState.ui8Mod == 1 ? 1 : (_sState.ui8Mod == 2 ? 4 : 0);
			}
		}
		if ( ui32DispBytes ) {
			_sState.ui8DispPos = uint8_t( _sState.sPos );
			_sState.ui8DispBytes = uint8_t( ui32DispBytes );
			uint64_t ui64Disp;
			if ( !_sState.Value( ui32DispBytes, ui64Disp ) ) { return false; }
			dmMem.i64Displacement = SignExtend( ui64Disp, ui32DispBytes * 8 );
			if ( (dmMem.ui32Flags & MX_DMF_ABSOLUTE) && _sState.ui32AddrSize < 64 ) {
				dmMem.i64Displacement = int64_t( uint64_t( dmMem.i64Displacement ) & ((uint64_t( 1 ) << _sState.ui32AddrSize) - 1) );
			}
			dmMem.ui8DisplacementBytes = uint8_t( ui32DispBytes );
			dmMem.ui32Flags |= MX_DMF_DISPLACEMENT;
		}
		if ( _sState.ui32Segment != MX_DV_NO_REGISTER ) {
			dmMem.rSegment = Register( _sState.ui32Segment );
			dmMem.ui32Flags |= MX_DMF_SEGMENT_OVERRIDE;
			if ( _sState.ui32Segment == ui32DefaultSeg ) { dmMem.ui32Flags |= MX_DMF_DEFAULT_SEGMENT; }
		}
		else {
			dmMem.rSegment = Register( ui32DefaultSeg );
			dmMem.ui32Flags |= MX_DMF_DEFAULT_SEGMENT;
		}
		return true;
	}

	/**
	 * Computes the operand and address sizes once the opcode is known.
	 *
	 * \param _sState The decoding state.
	 * \param _ui16Flags MX_OPCODE_FLAGS of the opcode.
	 **/
	void CDisasmX86::ComputeSizes( MX_STATE &_sState, uint16_t _ui16Flags ) {
		_sState.ui16Flags = _ui16Flags;
		if ( _sState.ui32Mode == 64 ) {
			_sState.ui32AddrSize = _sState.bAddrSize ? 32 : 64;
			if ( _ui16Flags & MX_OF_F64 ) { _sState.ui32OpSize = 64; }
			else if ( _sState.RexW() ) { _sState.ui32OpSize = 64; }
			else if ( _ui16Flags & MX_OF_D64 ) { _sState.ui32OpSize = _sState.bOpSize ? 16 : 64; }
			else { _sState.ui32OpSize = _sState.bOpSize ? 16 : 32; }
		}
		else {
			const bool b16 = _sState.ui32Mode == 16;
			_sState.ui32AddrSize = (b16 != _sState.bAddrSize) ? 16 : 32;
			_sState.ui32OpSize = (b16 != _sState.bOpSize) ? 16 : 32;
		}
	}

	/**
	 * Finds the opcode (reading escapes, groups, and special encodings).
	 *
	 * \param _sState The decoding state.
	 * \param _dcContext Where and how to decode.
	 * \param _oOp Receives the opcode.
	 * \param _ui32Map Receives the opcode map (0: one-byte, 1: 0F, 2: 0F 38, 3: 0F 3A, 4 and up: VEX/EVEX/XOP maps).
	 * \param _bDone Set to true if the instruction was decoded completely (SIMD instructions and x87 instructions).
	 * \param _diInstruction The instruction.
	 * \return Returns true if a valid opcode was found.
	 **/
	bool CDisasmX86::SelectOpcode( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const {
		_oOp = m_oOneByte[0x00];
		_oOp.ui16Mnemonic = MX_M_INVALID;
		uint8_t ui8B;
		_diInstruction.ui8OpcodeOffset = uint8_t( _sState.sPos );
		if ( !_sState.Byte( ui8B ) ) { return false; }
		uint32_t ui32Opcode = ui8B;
		const MX_OPCODE * poEntry = &m_oOneByte[ui8B];
		_ui32Map = 0;
		if ( ui8B == 0x0F ) {
			if ( !_sState.Byte( ui8B ) ) { return false; }
			ui32Opcode = 0x0F00 | ui8B;
			poEntry = &m_oTwoByte[ui8B];
			_ui32Map = 1;
		}
		_oOp = (*poEntry);
		_diInstruction.ui32Opcode = ui32Opcode;
		_diInstruction.ui8OpcodeBytes = uint8_t( _sState.sPos - _diInstruction.ui8OpcodeOffset );
		ComputeSizes( _sState, _oOp.ui16Flags );
		if ( _ui32Map == 1 && (ui8B == 0x78 || ui8B == 0x79) && (_sState.bOpSize || _sState.ui8LastRep) ) {
			return DecodeSimd( _sState, MX_SM_LEG_0F, ui8B, _oOp, _bDone, _diInstruction );
		}

		if ( _oOp.ui16Flags & MX_OF_SPECIAL ) {
			if ( !Special( _sState, _dcContext, _oOp, _ui32Map, _bDone, _diInstruction ) ) { return false; }
			if ( _bDone ) { return true; }
			ComputeSizes( _sState, _oOp.ui16Flags );
		}
		if ( _oOp.ui16Flags & MX_OF_GROUP ) {
			if ( !ReadModRm( _sState ) ) { return false; }
			if ( _oOp.ui8Ext >= MX_G_TOTAL ) { return false; }
			if ( _oOp.ui8Ext == MX_G_P && _sState.ui8Mod == 3 ) {
				_oOp.ui16Mnemonic = MX_M_NOP;
				_oOp.ui8Operands[0] = MX_OT_Ev;
				_oOp.ui8Operands[1] = MX_OT_Gv;
				_oOp.ui16Flags = uint16_t( (_oOp.ui16Flags & ~MX_OF_GROUP) | MX_OF_MODRM );
				ComputeSizes( _sState, _oOp.ui16Flags );
				return true;
			}
			const MX_OPCODE & oGroup = m_oGroups[_oOp.ui8Ext][(_sState.ui8ModRm >> 3) & 7];
			_oOp.ui16Mnemonic = oGroup.ui16Mnemonic;
			_oOp.ui16Flags = uint16_t( (_oOp.ui16Flags | oGroup.ui16Flags) & ~MX_OF_GROUP );
			if ( oGroup.ui8Operands[0] != MX_OT_NONE ) { std::memcpy( _oOp.ui8Operands, oGroup.ui8Operands, sizeof( _oOp.ui8Operands ) ); }
			ComputeSizes( _sState, _oOp.ui16Flags );
		}
		if ( _ui32Map == 1 && !Adjust0F( _sState, uint8_t( _diInstruction.ui32Opcode ), _oOp, _bDone ) ) { return false; }
		if ( _bDone ) { return true; }
		if ( _oOp.ui16Mnemonic == MX_M_INVALID ) { return false; }
		if ( (_oOp.ui16Flags & MX_OF_I64) && _sState.ui32Mode == 64 ) {
			_diInstruction.ui32Errors |= MX_DER_MODE;
			return false;
		}
		if ( (_oOp.ui16Flags & MX_OF_O64) && _sState.ui32Mode != 64 ) {
			_diInstruction.ui32Errors |= MX_DER_MODE;
			return false;
		}
		if ( _oOp.ui16Flags & MX_OF_MODRM ) {
			if ( !ReadModRm( _sState ) ) { return false; }
			bool bRegisterOnly = false;
			for ( uint32_t I = 0; I < 4; ++I ) {
				if ( _oOp.ui8Operands[I] == MX_OT_Ry || _oOp.ui8Operands[I] == MX_OT_Ra || _oOp.ui8Operands[I] == MX_OT_Rd ) { bRegisterOnly = true; }
			}
			if ( bRegisterOnly ) { _sState.ui8Mod = 3; }
			else if ( _sState.ui8Mod != 3 && !ReadAddress( _sState ) ) { return false; }
		}
		return true;
	}

	/**
	 * Adjusts a two-byte (0F) opcode for its mandatory prefixes and the encodings that share it.
	 *
	 * \param _sState The decoding state.
	 * \param _ui8Opcode The second byte of the opcode.
	 * \param _oOp The opcode (adjusted).
	 * \param _bDone Set to true if the instruction was decoded completely.
	 * \return Returns false if the encoding is not valid.
	 **/
	bool CDisasmX86::Adjust0F( MX_STATE &_sState, uint8_t _ui8Opcode, MX_OPCODE &_oOp, bool &_bDone ) {
		const uint8_t ui8Op = _ui8Opcode;
		const uint8_t ui8Last = _sState.ui8LastRep;
		switch ( ui8Op ) {
			case 0x09 : {
				if ( ui8Last == 0xF3 ) { _oOp.ui16Mnemonic = MX_M_WBNOINVD; }
				return true;
			}
			case 0x37 : { return ui8Last == 0 && !_sState.bOpSize; }
			case 0xC3 : { return ui8Last == 0 && !_sState.bOpSize; }
			case 0xA6 : {}
			case 0xA7 : {
				if ( !ReadModRm( _sState ) || _sState.ui8Mod != 3 ) { return false; }
				if ( ui8Op == 0xA6 ) {
					if ( ui8Last != 0xF3 ) { return false; }
					switch ( (_sState.ui8ModRm >> 3) & 7 ) {
						case 0 : { _oOp.ui16Mnemonic = MX_M_MONTMUL; break; }
						case 1 : { _oOp.ui16Mnemonic = MX_M_XSHA1; break; }
						case 2 : { _oOp.ui16Mnemonic = MX_M_XSHA256; break; }
						default : { return false; }
					}
				}
				else {
					static const uint16_t ui16Via[6] = { MX_M_XSTORE, MX_M_XCRYPTECB, MX_M_XCRYPTCBC, MX_M_XCRYPTCTR, MX_M_XCRYPTCFB, MX_M_XCRYPTOFB };
					const uint32_t ui32I = (_sState.ui8ModRm >> 3) & 7;
					if ( ui32I >= 6 ) { return false; }
					if ( ui32I && ui8Last != 0xF3 ) { return false; }
					_oOp.ui16Mnemonic = ui16Via[ui32I];
				}
				_oOp.ui16Flags = MX_OF_REP;
				_bDone = true;
				return true;
			}
			default : { return true; }
		}
	}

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
	bool CDisasmX86::Special( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const {
		auto fSet = [&]( uint16_t _ui16Mnemonic, uint8_t _ui8Op0 = MX_OT_NONE, uint8_t _ui8Op1 = MX_OT_NONE, uint8_t _ui8Op2 = MX_OT_NONE, uint16_t _ui16Flags = 0 ) {
			_oOp.ui16Mnemonic = _ui16Mnemonic;
			_oOp.ui8Operands[0] = _ui8Op0;
			_oOp.ui8Operands[1] = _ui8Op1;
			_oOp.ui8Operands[2] = _ui8Op2;
			_oOp.ui8Operands[3] = MX_OT_NONE;
			_oOp.ui16Flags = uint16_t( _ui16Flags | (_oOp.ui16Flags & ~(MX_OF_SPECIAL | MX_OF_GROUP)) );
			const uint8_t ui8Ops[] = { _ui8Op0, _ui8Op1, _ui8Op2 };
			for ( uint8_t ui8O : ui8Ops ) {
				if ( (ui8O >= MX_OT_Eb && ui8O <= MX_OT_Ry) || (ui8O >= MX_OT_Ra && ui8O <= MX_OT_Ez) || ui8O == MX_OT_Sw || ui8O == MX_OT_Cd || ui8O == MX_OT_Dd || ui8O == MX_OT_Td ) { _oOp.ui16Flags |= MX_OF_MODRM; }
			}
			return true;
		};
		const uint8_t ui8Last = _sState.ui8LastRep;
		switch ( _oOp.ui8Ext ) {
			case MX_S_X87 : {
				return DecodeX87( _sState, _bDone, _diInstruction );
			}
			case MX_S_GRP7 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
				if ( _sState.ui8Mod != 3 ) {
					switch ( ui8R ) {
						case 0 : { return fSet( MX_M_SGDT, MX_OT_Ms ); }
						case 1 : { return fSet( MX_M_SIDT, MX_OT_Ms ); }
						case 2 : { return fSet( MX_M_LGDT, MX_OT_Ms, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 3 : { return fSet( MX_M_LIDT, MX_OT_Ms, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 4 : { return fSet( MX_M_SMSW, MX_OT_Mw ); }
						case 5 : {
							if ( ui8Last == 0xF3 ) { return fSet( MX_M_RSTORSSP, MX_OT_Mq ); }
							return false;
						}
						case 6 : { return fSet( MX_M_LMSW, MX_OT_Mw, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 7 : { return fSet( MX_M_INVLPG, MX_OT_Mb, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						default : { return false; }
					}
				}
				if ( ui8R == 4 ) { return fSet( MX_M_SMSW, MX_OT_Ewv ); }
				if ( ui8R == 6 ) { return fSet( MX_M_LMSW, MX_OT_Ew, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
				switch ( _sState.ui8ModRm ) {
					case 0xD8 : { return fSet( MX_M_VMRUN ); }
					case 0xD9 : { return fSet( ui8Last ? MX_M_VMGEXIT : MX_M_VMMCALL ); }
					case 0xDA : { return fSet( MX_M_VMLOAD ); }
					case 0xDB : { return fSet( MX_M_VMSAVE ); }
					case 0xDC : { return fSet( MX_M_STGI ); }
					case 0xDD : { return fSet( MX_M_CLGI ); }
					case 0xDE : { return fSet( MX_M_SKINIT ); }
					case 0xDF : { return fSet( MX_M_INVLPGA ); }
					case 0xF8 : { return fSet( MX_M_SWAPGS, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
					case 0xF9 : { return fSet( MX_M_RDTSCP ); }
					case 0xFC : { return fSet( MX_M_CLZERO ); }
					default : { break; }
				}
				if ( _sState.bOpSize && !ui8Last ) {
					switch ( _sState.ui8ModRm ) {
						case 0xCC : { return fSet( MX_M_TDCALL, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xCD : { return fSet( MX_M_SEAMRET, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xCE : { return fSet( MX_M_SEAMOPS, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xCF : { return fSet( MX_M_SEAMCALL, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						default : { return false; }
					}
				}
				if ( _sState.bOpSize ) { return false; }
				if ( ui8Last == 0xF3 ) {
					switch ( _sState.ui8ModRm ) {
						case 0xC6 : { return fSet( MX_M_WRMSRLIST, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 0xCA : { return fSet( MX_M_ERETU, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xE8 : { return fSet( MX_M_SETSSBSY, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 0xEA : { return fSet( MX_M_SAVEPREVSSP ); }
						case 0xEC : { return fSet( MX_M_UIRET, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
						case 0xED : { return fSet( MX_M_TESTUI, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
						case 0xEE : { return fSet( MX_M_CLUI, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
						case 0xEF : { return fSet( MX_M_STUI, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
						case 0xFA : { return fSet( MX_M_MCOMMIT ); }
						case 0xFD : { return fSet( MX_M_RMPQUERY, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
						case 0xFE : { return fSet( MX_M_RMPADJUST, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xFF : { return fSet( MX_M_PSMASH, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						default : { return false; }
					}
				}
				if ( ui8Last == 0xF2 ) {
					switch ( _sState.ui8ModRm ) {
						case 0xC6 : { return fSet( MX_M_RDMSRLIST, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						case 0xCA : { return fSet( MX_M_ERETS, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xE8 : { return fSet( MX_M_XSUSLDTRK ); }
						case 0xE9 : { return fSet( MX_M_XRESLDTRK ); }
						case 0xFE : { return fSet( MX_M_RMPUPDATE, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 | MX_OF_PRIV ); }
						case 0xFF : { return fSet( MX_M_PVALIDATE, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
						default : { return false; }
					}
				}
				switch ( _sState.ui8ModRm ) {
					case 0xC0 : { return fSet( MX_M_ENCLV, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xC1 : { return fSet( MX_M_VMCALL ); }
					case 0xC2 : { return fSet( MX_M_VMLAUNCH ); }
					case 0xC3 : { return fSet( MX_M_VMRESUME ); }
					case 0xC4 : { return fSet( MX_M_VMXOFF ); }
					case 0xC5 : { return fSet( MX_M_PCONFIG, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xC6 : { return fSet( MX_M_WRMSRNS, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xC7 : { return fSet( MX_M_PBNDKB, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
					case 0xC8 : { return fSet( MX_M_MONITOR ); }
					case 0xC9 : { return fSet( MX_M_MWAIT ); }
					case 0xCA : { return fSet( MX_M_CLAC, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xCB : { return fSet( MX_M_STAC, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xCF : { return fSet( MX_M_ENCLS ); }
					case 0xD0 : { return fSet( MX_M_XGETBV ); }
					case 0xD1 : { return fSet( MX_M_XSETBV, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xD4 : { return fSet( MX_M_VMFUNC ); }
					case 0xD5 : { return fSet( MX_M_XEND ); }
					case 0xD6 : { return fSet( MX_M_XTEST ); }
					case 0xD7 : { return fSet( MX_M_ENCLU ); }
					case 0xE8 : { return fSet( MX_M_SERIALIZE ); }
					case 0xEE : { return fSet( MX_M_RDPKRU ); }
					case 0xEF : { return fSet( MX_M_WRPKRU ); }
					case 0xFA : { return fSet( MX_M_MONITORX ); }
					case 0xFB : { return fSet( MX_M_MWAITX ); }
					case 0xFD : { return fSet( MX_M_RDPRU ); }
					case 0xFE : { return fSet( MX_M_INVLPGB, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					case 0xFF : { return fSet( MX_M_TLBSYNC, MX_OT_NONE, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					default : { return false; }
				}
			}
			case MX_S_GRP9 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
				if ( _sState.ui8Mod != 3 ) {
					switch ( ui8R ) {
						case 1 : {
							if ( _sState.RexW() ) { return fSet( MX_M_CMPXCHG16B, MX_OT_Mdq, MX_OT_NONE, MX_OT_NONE, MX_OF_LOCK ); }
							return fSet( MX_M_CMPXCHG8B, MX_OT_Mq, MX_OT_NONE, MX_OT_NONE, MX_OF_LOCK );
						}
						case 3 : {}
						case 4 : {}
						case 5 : {
							if ( ui8Last || _sState.bOpSize ) { return false; }
							static const uint16_t ui16Xs[2][3] = { { MX_M_XRSTORS, MX_M_XSAVEC, MX_M_XSAVES }, { MX_M_XRSTORS64, MX_M_XSAVEC64, MX_M_XSAVES64 } };
							return fSet( ui16Xs[_sState.RexW()?1:0][ui8R-3], MX_OT_Mxs );
						}
						case 6 : {
							if ( ui8Last == 0xF3 ) { return fSet( MX_M_VMXON, MX_OT_Mq ); }
							if ( ui8Last ) { return false; }
							if ( _sState.bOpSize ) { return fSet( MX_M_VMCLEAR, MX_OT_Mq ); }
							return fSet( MX_M_VMPTRLD, MX_OT_Mq );
						}
						case 7 : {
							if ( ui8Last || _sState.bOpSize ) { return false; }
							return fSet( MX_M_VMPTRST, MX_OT_Mq );
						}
						default : { return false; }
					}
				}
				if ( ui8R == 6 && ui8Last == 0 ) { return fSet( MX_M_RDRAND, MX_OT_Ev ); }
				if ( ui8R == 6 && ui8Last == 0xF3 && !_sState.bOpSize ) { return fSet( MX_M_SENDUIPI, MX_OT_Ry, MX_OT_NONE, MX_OT_NONE, MX_OF_O64 ); }
				if ( ui8R == 7 ) {
					if ( ui8Last == 0xF3 ) {
						_oOp.ui16Flags |= MX_OF_D64;
						return fSet( MX_M_RDPID, MX_OT_Ry );
					}
					if ( ui8Last == 0 ) { return fSet( MX_M_RDSEED, MX_OT_Ev ); }
				}
				return false;
			}
			case MX_S_GRP15 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
				if ( ui8Last == 0xF3 && !_sState.bOpSize && ui8R == 4 ) { return fSet( MX_M_PTWRITE, MX_OT_Ey ); }
				if ( _sState.ui8Mod != 3 ) {
					if ( ui8Last == 0xF3 && !_sState.bOpSize && ui8R == 6 ) { return fSet( MX_M_CLRSSBSY, MX_OT_Mq, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV ); }
					if ( _sState.bOpSize && !ui8Last ) {
						if ( ui8R == 6 ) { return fSet( MX_M_CLWB, MX_OT_Mb ); }
						if ( ui8R == 7 ) { return fSet( MX_M_CLFLUSHOPT, MX_OT_Mb ); }
						return false;
					}
					if ( ui8Last ) { return false; }
					const bool bW = _sState.RexW();
					switch ( ui8R ) {
						case 0 : { return fSet( bW ? MX_M_FXSAVE64 : MX_M_FXSAVE, MX_OT_Mfx ); }
						case 1 : { return fSet( bW ? MX_M_FXRSTOR64 : MX_M_FXRSTOR, MX_OT_Mfx ); }
						case 2 : { return fSet( MX_M_LDMXCSR, MX_OT_Md ); }
						case 3 : { return fSet( MX_M_STMXCSR, MX_OT_Md ); }
						case 4 : { return fSet( bW ? MX_M_XSAVE64 : MX_M_XSAVE, MX_OT_Mxs ); }
						case 5 : { return fSet( bW ? MX_M_XRSTOR64 : MX_M_XRSTOR, MX_OT_Mxs ); }
						case 6 : { return fSet( bW ? MX_M_XSAVEOPT64 : MX_M_XSAVEOPT, MX_OT_Mxs ); }
						default : { return fSet( MX_M_CLFLUSH, MX_OT_Mb ); }
					}
				}
				if ( ui8Last == 0xF3 && !_sState.bOpSize ) {
					static const uint16_t ui16Base[4] = { MX_M_RDFSBASE, MX_M_RDGSBASE, MX_M_WRFSBASE, MX_M_WRGSBASE };
					if ( ui8R < 4 && _sState.ui32Mode == 64 ) { return fSet( ui16Base[ui8R], MX_OT_Ey ); }
					if ( ui8R == 5 ) { return fSet( _sState.RexW() ? MX_M_INCSSPQ : MX_M_INCSSPD, MX_OT_Ey ); }
					if ( ui8R == 6 ) { return fSet( MX_M_UMONITOR, MX_OT_Ra ); }
					return false;
				}
				if ( ui8R == 6 && ui8Last == 0xF2 && !_sState.bOpSize ) { return fSet( MX_M_UMWAIT, MX_OT_Rd ); }
				if ( ui8R == 6 && !ui8Last && _sState.bOpSize ) { return fSet( MX_M_TPAUSE, MX_OT_Rd ); }
				if ( ui8Last || _sState.bOpSize ) { return false; }
				if ( ui8R == 5 ) { return fSet( MX_M_LFENCE ); }
				if ( ui8R == 6 ) { return fSet( MX_M_MFENCE ); }
				if ( ui8R == 7 ) { return fSet( MX_M_SFENCE ); }
				return false;
			}
			case MX_S_GRP16 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
				if ( _sState.ui8Mod != 3 && ui8R < 4 ) {
					static const uint16_t ui16Pre[4] = { MX_M_PREFETCHNTA, MX_M_PREFETCHT0, MX_M_PREFETCHT1, MX_M_PREFETCHT2 };
					return fSet( ui16Pre[ui8R], MX_OT_Mb );
				}
				if ( _sState.ui8Mod != 3 && ui8R >= 6 && _sState.ui32Mode == 64 && !ui8Last ) { return fSet( ui8R == 7 ? MX_M_PREFETCHIT0 : MX_M_PREFETCHIT1, MX_OT_Mb ); }
				return fSet( MX_M_NOP, MX_OT_Ev, MX_OT_Gv );
			}
			case MX_S_NOP_HINT : {
				if ( !ReadModRm( _sState ) ) { return false; }
				const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
				if ( _diInstruction.ui32Opcode == 0x0F1E && ui8Last == 0xF3 ) {
					if ( _sState.ui8ModRm == 0xFA ) { return fSet( MX_M_ENDBR64 ); }
					if ( _sState.ui8ModRm == 0xFB ) { return fSet( MX_M_ENDBR32 ); }
					if ( _sState.ui8Mod == 3 && ui8R == 1 ) { return fSet( _sState.RexW() ? MX_M_RDSSPQ : MX_M_RDSSPD, MX_OT_Ey ); }
				}
				if ( _diInstruction.ui32Opcode == 0x0F1C && !ui8Last && !_sState.bOpSize && _sState.ui8Mod != 3 && ui8R == 0 ) { return fSet( MX_M_CLDEMOTE, MX_OT_Mb ); }
				if ( _diInstruction.ui32Opcode == 0x0F1F && ui8R == 0 ) { return fSet( MX_M_NOP, MX_OT_Ev ); }
				return fSet( MX_M_NOP, MX_OT_Ev, MX_OT_Gv );
			}
			case MX_S_ESC38 : {
				uint8_t ui8B;
				if ( !_sState.Byte( ui8B ) ) { return false; }
				_diInstruction.ui32Opcode = 0x0F3800 | ui8B;
				_diInstruction.ui8OpcodeBytes = 3;
				_ui32Map = 2;
				const bool bMod3 = _sState.sPos < _sState.sSize && (_sState.pui8Bytes[_sState.sPos] & 0xC0) == 0xC0;
				const bool bNoPrefix = !ui8Last && !_sState.bOpSize;
				switch ( ui8B ) {
					case 0x80 : {}
					case 0x81 : {}
					case 0x82 : {
						if ( !_sState.bOpSize || ui8Last || bMod3 ) { break; }
						static const uint16_t ui16Inv[3] = { MX_M_INVEPT, MX_M_INVVPID, MX_M_INVPCID };
						_oOp.ui16Flags |= MX_OF_F64;
						return fSet( ui16Inv[ui8B-0x80], MX_OT_Gq64, MX_OT_Mdq, MX_OT_NONE, MX_OF_PRIV );
					}
					case 0xF5 : {
						if ( _sState.bOpSize && !ui8Last && !bMod3 ) { return fSet( _sState.RexW() ? MX_M_WRUSSQ : MX_M_WRUSSD, MX_OT_My, MX_OT_Gy, MX_OT_NONE, MX_OF_PRIV ); }
						break;
					}
					case 0xF6 : {
						if ( bNoPrefix && !bMod3 ) { return fSet( _sState.RexW() ? MX_M_WRSSQ : MX_M_WRSSD, MX_OT_My, MX_OT_Gy ); }
						break;
					}
					case 0xF8 : {
						if ( bMod3 ) { return false; }
						if ( ui8Last == 0xF2 ) { return fSet( MX_M_ENQCMD, MX_OT_Ga, MX_OT_M ); }
						if ( ui8Last == 0xF3 ) { return fSet( MX_M_ENQCMDS, MX_OT_Ga, MX_OT_M, MX_OT_NONE, MX_OF_PRIV ); }
						if ( _sState.bOpSize ) { return fSet( MX_M_MOVDIR64B, MX_OT_Ga, MX_OT_M ); }
						return false;
					}
					case 0xF9 : {
						if ( bNoPrefix && !bMod3 ) { return fSet( MX_M_MOVDIRI, MX_OT_My, MX_OT_Gy ); }
						break;
					}
					default : { break; }
				}
				if ( ui8B == 0xF0 || ui8B == 0xF1 ) {
					if ( ui8Last == 0xF2 ) {
						return fSet( MX_M_CRC32, MX_OT_Gy, ui8B == 0xF0 ? uint8_t( MX_OT_Eb ) : uint8_t( MX_OT_Ev ) );
					}
					if ( ui8Last == 0 ) {
						if ( bMod3 ) { return false; }
						return ui8B == 0xF0 ? fSet( MX_M_MOVBE, MX_OT_Gv, MX_OT_Mv ) : fSet( MX_M_MOVBE, MX_OT_Mv, MX_OT_Gv );
					}
					return false;
				}
				if ( ui8B == 0xF6 ) {
					if ( _sState.bOpSize && !ui8Last ) { return fSet( MX_M_ADCX, MX_OT_Gy, MX_OT_Ey ); }
					if ( ui8Last == 0xF3 && !_sState.bOpSize ) { return fSet( MX_M_ADOX, MX_OT_Gy, MX_OT_Ey ); }
				}
				return DecodeSimd( _sState, MX_SM_LEG_0F38, ui8B, _oOp, _bDone, _diInstruction );
			}
			case MX_S_ESC3A : {
				uint8_t ui8B;
				if ( !_sState.Byte( ui8B ) ) { return false; }
				_diInstruction.ui32Opcode = 0x0F3A00 | ui8B;
				_diInstruction.ui8OpcodeBytes = 3;
				_ui32Map = 3;
				if ( ui8B == 0xF0 && ui8Last == 0xF3 && !_sState.bOpSize && _sState.sPos < _sState.sSize && _sState.pui8Bytes[_sState.sPos] == 0xC0 ) {
					if ( !ReadModRm( _sState ) ) { return false; }
					return fSet( MX_M_HRESET, MX_OT_Ib, MX_OT_NONE, MX_OT_NONE, MX_OF_PRIV );
				}
				return DecodeSimd( _sState, MX_SM_LEG_0F3A, ui8B, _oOp, _bDone, _diInstruction );
			}
			case MX_S_AMD3DNOW : {
				return DecodeSimd( _sState, MX_SM_3DNOW, 0, _oOp, _bDone, _diInstruction );
			}
			case MX_S_FEMMS : {}
			case MX_S_SIMD : {}
			case MX_S_SIMD_IB : {
				return DecodeSimd( _sState, MX_SM_LEG_0F, uint8_t( _diInstruction.ui32Opcode ), _oOp, _bDone, _diInstruction );
			}
			case MX_S_VEX_C4 : {}
			case MX_S_VEX_C5 : {}
			case MX_S_EVEX : {}
			case MX_S_XOP : {
				return DecodeVex( _sState, _dcContext, _oOp, _ui32Map, _bDone, _diInstruction );
			}
			case MX_S_NOP90 : {
				if ( ui8Last == 0xF3 ) { return fSet( MX_M_PAUSE ); }
				if ( _sState.ui8Rex & 0x01 ) { return fSet( MX_M_XCHG, MX_OT_Zv, MX_OT_eAX ); }
				return fSet( MX_M_NOP );
			}
			case MX_S_B8POPCNT : {
				if ( ui8Last == 0xF3 ) { return fSet( MX_M_POPCNT, MX_OT_Gv, MX_OT_Ev ); }
				return false;
			}
			case MX_S_BCTZCNT : {
				if ( ui8Last == 0xF3 ) { return fSet( MX_M_TZCNT, MX_OT_Gv, MX_OT_Ev ); }
				return fSet( MX_M_BSF, MX_OT_Gv, MX_OT_Ev );
			}
			case MX_S_BDLZCNT : {
				if ( ui8Last == 0xF3 ) { return fSet( MX_M_LZCNT, MX_OT_Gv, MX_OT_Ev ); }
				return fSet( MX_M_BSR, MX_OT_Gv, MX_OT_Ev );
			}
			case MX_S_C6GRP11 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				if ( _sState.ui8ModRm == 0xF8 ) { return fSet( MX_M_XABORT, MX_OT_Ib8 ); }
				if ( (_sState.ui8ModRm & 0x38) == 0 ) { return fSet( MX_M_MOV, MX_OT_Eb, MX_OT_Ib ); }
				return false;
			}
			case MX_S_C7GRP11 : {
				if ( !ReadModRm( _sState ) ) { return false; }
				if ( _sState.ui8ModRm == 0xF8 ) { return fSet( MX_M_XBEGIN, MX_OT_Jz ); }
				if ( (_sState.ui8ModRm & 0x38) == 0 ) { return fSet( MX_M_MOV, MX_OT_Ev, MX_OT_Iz ); }
				return false;
			}
			case MX_S_MOVSXD : {
				if ( _sState.ui32Mode == 64 ) { return fSet( MX_M_MOVSXD, MX_OT_Gv, MX_OT_Ez ); }
				return fSet( MX_M_ARPL, MX_OT_Ew, MX_OT_Gw );
			}
			default : { return false; }
		}
	}

	/**
	 * Decodes an x87 instruction (D8 to DF).
	 *
	 * \param _sState The decoding state.
	 * \param _bDone Set to true when the instruction has been decoded.
	 * \param _diInstruction The instruction.
	 * \return Returns true if the instruction is valid.
	 **/
	bool CDisasmX86::DecodeX87( MX_STATE &_sState, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const uint32_t ui32Op = (_diInstruction.ui32Opcode & 0xFF) - 0xD8;
		if ( ui32Op >= 8 || !ReadModRm( _sState ) ) { return false; }
		const uint8_t ui8R = uint8_t( (_sState.ui8ModRm >> 3) & 7 );
		if ( _sState.ui8Mod != 3 ) {
			const MX_X87 & xEntry = m_xX87Memory[ui32Op][ui8R];
			if ( xEntry.ui16Mnemonic == MX_M_INVALID ) { return false; }
			if ( !ReadAddress( _sState ) ) { return false; }
			_diInstruction.ui32Mnemonic = xEntry.ui16Mnemonic;
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.mMemory = _sState.mMemory;
			doOp.ui8Access = MX_DAS_READ;
			switch ( xEntry.ui8Info ) {
				case MX_XS_R4 : { doOp.ui32SizeBits = 32; doOp.ui8DataKind = MX_DDK_FLOAT32; break; }
				case MX_XS_R8 : { doOp.ui32SizeBits = 64; doOp.ui8DataKind = MX_DDK_FLOAT64; break; }
				case MX_XS_R10 : { doOp.ui32SizeBits = 80; doOp.ui8DataKind = MX_DDK_FLOAT80; break; }
				case MX_XS_I2 : { doOp.ui32SizeBits = 16; doOp.ui8DataKind = MX_DDK_INT; break; }
				case MX_XS_I4 : { doOp.ui32SizeBits = 32; doOp.ui8DataKind = MX_DDK_INT; break; }
				case MX_XS_I8 : { doOp.ui32SizeBits = 64; doOp.ui8DataKind = MX_DDK_INT; break; }
				case MX_XS_BCD : { doOp.ui32SizeBits = 80; doOp.ui8DataKind = MX_DDK_BCD_PACKED; break; }
				case MX_XS_W : { doOp.ui32SizeBits = 16; doOp.ui8DataKind = MX_DDK_UINT; break; }
				case MX_XS_ENV : { doOp.ui32SizeBits = (_sState.ui32OpSize == 16 ? 14 : 28) * 8; doOp.ui8DataKind = MX_DDK_FPU_ENVIRONMENT; break; }
				case MX_XS_STATE : { doOp.ui32SizeBits = (_sState.ui32OpSize == 16 ? 94 : 108) * 8; doOp.ui8DataKind = MX_DDK_FPU_STATE; break; }
				default : { break; }
			}
			switch ( xEntry.ui16Mnemonic ) {
				case MX_M_FST : {}
				case MX_M_FSTP : {}
				case MX_M_FIST : {}
				case MX_M_FISTP : {}
				case MX_M_FISTTP : {}
				case MX_M_FBSTP : {}
				case MX_M_FNSTCW : {}
				case MX_M_FNSTENV : {}
				case MX_M_FNSAVE : {}
				case MX_M_FNSTSW : {
					doOp.ui8Access = MX_DAS_WRITE;
					break;
				}
				default : { break; }
			}
			doOp.ui8EncodedOffset = _sState.ui8DispBytes ? _sState.ui8DispPos : uint8_t( _sState.sPos - 1 );
			doOp.ui8EncodedBytes = _sState.ui8DispBytes;
			AddOperand( _diInstruction, doOp );
			_diInstruction.ui8ExplicitOperands = 1;
			_bDone = true;
			return true;
		}
		const MX_X87 & xEntry = m_xX87Register[ui32Op][_sState.ui8ModRm & 0x3F];
		if ( xEntry.ui16Mnemonic == MX_M_INVALID ) { return false; }
		_diInstruction.ui32Mnemonic = xEntry.ui16Mnemonic;
		auto fSt = [&]( uint32_t _ui32I, uint8_t _ui8Access ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			doOp.rRegister = Register( MX_R_ST0 + (_ui32I & 7) );
			doOp.ui32SizeBits = 80;
			doOp.ui8DataKind = MX_DDK_FLOAT80;
			doOp.ui8Access = _ui8Access;
			doOp.ui32Flags = MX_DOF_FPU_STACK;
			AddOperand( _diInstruction, doOp );
		};
		const uint32_t ui32I = _sState.ui8ModRm & 7;
		switch ( xEntry.ui8Info ) {
			case MX_XF_ST0_STI : {
				const uint16_t ui16M = xEntry.ui16Mnemonic;
				if ( ui16M >= MX_M_FCMOVB && ui16M <= MX_M_FCMOVNU ) {
					fSt( 0, MX_DAS_CONDITIONAL_WRITE );
					fSt( ui32I, MX_DAS_CONDITIONAL_READ );
				}
				else if ( ui16M == MX_M_FCOMI || ui16M == MX_M_FCOMIP || ui16M == MX_M_FUCOMI || ui16M == MX_M_FUCOMIP ) {
					fSt( 0, MX_DAS_READ );
					fSt( ui32I, MX_DAS_READ );
				}
				else {
					fSt( 0, MX_DAS_READ_WRITE );
					fSt( ui32I, MX_DAS_READ );
				}
				break;
			}
			case MX_XF_STI_ST0 : {
				fSt( ui32I, MX_DAS_READ_WRITE );
				fSt( 0, MX_DAS_READ );
				break;
			}
			case MX_XF_STI : {
				switch ( xEntry.ui16Mnemonic ) {
					case MX_M_FST : {}
					case MX_M_FSTP : {}
					case MX_M_FSTP1 : {}
					case MX_M_FSTP8 : {}
					case MX_M_FSTP9 : {
						fSt( ui32I, MX_DAS_WRITE );
						break;
					}
					case MX_M_FXCH : {}
					case MX_M_FXCH4 : {}
					case MX_M_FXCH7 : {
						fSt( ui32I, MX_DAS_READ_WRITE );
						break;
					}
					case MX_M_FFREE : {}
					case MX_M_FFREEP : {
						fSt( ui32I, MX_DAS_NONE );
						break;
					}
					default : {
						fSt( ui32I, MX_DAS_READ );
						break;
					}
				}
				break;
			}
			case MX_XF_AX : {
				MX_DIS_OPERAND doOp;
				doOp.ui8Kind = MX_DOK_REGISTER;
				doOp.rRegister = Register( MX_R_AX );
				doOp.ui32SizeBits = 16;
				doOp.ui8Access = MX_DAS_WRITE;
				AddOperand( _diInstruction, doOp );
				break;
			}
			default : { break; }
		}
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;
		_bDone = true;
		return true;
	}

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
	bool CDisasmX86::DecodeVex( MX_STATE &_sState, const MX_DIS_CONTEXT &/*_dcContext*/, MX_OPCODE &_oOp, uint32_t &_ui32Map, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const uint8_t ui8Lead = uint8_t( _diInstruction.ui32Opcode );
		const bool b64 = _sState.ui32Mode == 64;
		const uint8_t ui8Next = _sState.sPos < _sState.sSize ? _sState.pui8Bytes[_sState.sPos] : 0;
		if ( _sState.sPos >= _sState.sSize ) {
			_sState.bTruncated = true;
			return false;
		}
		auto fLegacy = [&]( uint16_t _ui16Mnemonic, uint8_t _ui8Op0, uint8_t _ui8Op1, uint16_t _ui16Flags ) {
			_oOp.ui16Mnemonic = _ui16Mnemonic;
			_oOp.ui8Operands[0] = _ui8Op0;
			_oOp.ui8Operands[1] = _ui8Op1;
			_oOp.ui8Operands[2] = MX_OT_NONE;
			_oOp.ui8Operands[3] = MX_OT_NONE;
			_oOp.ui16Flags = uint16_t( _ui16Flags | MX_OF_MODRM );
			return true;
		};
		if ( ui8Lead == 0x8F ) {
			if ( (ui8Next & 0x1F) < 8 ) {
				_oOp = m_oOneByte[0x8F];
				_oOp.ui16Flags = MX_OF_GROUP | MX_OF_MODRM | MX_OF_D64;
				_oOp.ui8Ext = MX_G_1A;
				_oOp.ui8Operands[0] = MX_OT_Ev;
				return true;
			}
		}
		else if ( !b64 && (ui8Next & 0xC0) != 0xC0 ) {
			if ( ui8Lead == 0xC4 ) { return fLegacy( MX_M_LES, MX_OT_Gz, MX_OT_Mp, MX_OF_I64 ); }
			if ( ui8Lead == 0xC5 ) { return fLegacy( MX_M_LDS, MX_OT_Gz, MX_OT_Mp, MX_OF_I64 ); }
			return fLegacy( MX_M_BOUND, MX_OT_Gv, MX_OT_Ma, MX_OF_I64 );
		}
		if ( _sState.bLock || _sState.bOpSize || _sState.ui8LastRep || _sState.ui8Rex ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_PREFIX;
		}
		MX_DIS_PREFIX dpPrefix;
		dpPrefix.ui8Offset = uint8_t( _sState.sPos - 1 );
		uint32_t ui32Map = 1;
		uint8_t ui8Pp = 0, ui8L = 0, ui8W = 0, ui8V = 0, ui8R = 0, ui8X = 0, ui8B = 0;
		bool bReserved = false;
		if ( ui8Lead == 0xC5 ) {
			uint8_t ui8P0;
			if ( !_sState.Byte( ui8P0 ) ) { return false; }
			ui8R = uint8_t( (~ui8P0 >> 7) & 1 );
			ui8V = uint8_t( (~ui8P0 >> 3) & 15 );
			ui8L = uint8_t( (ui8P0 >> 2) & 1 );
			ui8Pp = uint8_t( ui8P0 & 3 );
			dpPrefix.ui8Kind = MX_DPK_VEX2;
			dpPrefix.ui8Bytes = 2;
		}
		else if ( ui8Lead == 0xC4 || ui8Lead == 0x8F ) {
			uint8_t ui8P0, ui8P1;
			if ( !_sState.Byte( ui8P0 ) || !_sState.Byte( ui8P1 ) ) { return false; }
			ui8R = uint8_t( (~ui8P0 >> 7) & 1 );
			ui8X = uint8_t( (~ui8P0 >> 6) & 1 );
			ui8B = uint8_t( (~ui8P0 >> 5) & 1 );
			ui32Map = ui8P0 & 0x1F;
			ui8W = uint8_t( ui8P1 >> 7 );
			ui8V = uint8_t( (~ui8P1 >> 3) & 15 );
			ui8L = uint8_t( (ui8P1 >> 2) & 1 );
			ui8Pp = uint8_t( ui8P1 & 3 );
			dpPrefix.ui8Kind = ui8Lead == 0xC4 ? uint8_t( MX_DPK_VEX3 ) : uint8_t( MX_DPK_XOP );
			dpPrefix.ui8Bytes = 3;
			if ( ui8Lead == 0x8F ) { ui32Map += 0x100; }
		}
		else {
			uint8_t ui8P0, ui8P1, ui8P2;
			if ( !_sState.Byte( ui8P0 ) || !_sState.Byte( ui8P1 ) || !_sState.Byte( ui8P2 ) ) { return false; }
			ui8R = uint8_t( (~ui8P0 >> 7) & 1 );
			ui8X = uint8_t( (~ui8P0 >> 6) & 1 );
			ui8B = uint8_t( (~ui8P0 >> 5) & 1 );
			ui32Map = ui8P0 & 0x07;
			ui8W = uint8_t( ui8P1 >> 7 );
			ui8V = uint8_t( (~ui8P1 >> 3) & 15 );
			ui8Pp = uint8_t( ui8P1 & 3 );
			ui8L = uint8_t( (ui8P2 >> 5) & 3 );
			_sState.ui8EvexRp = uint8_t( (~ui8P0 >> 4) & 1 );
			_sState.ui8EvexX = ui8X;
			_sState.ui8EvexVp = uint8_t( (~ui8P2 >> 3) & 1 );
			_sState.ui8Aaa = uint8_t( ui8P2 & 7 );
			_sState.bEvexZ = (ui8P2 & 0x80) != 0;
			_sState.bEvexB = (ui8P2 & 0x10) != 0;
			bReserved = (ui8P0 & 0x08) != 0 || (ui8P1 & 0x04) == 0;
			dpPrefix.ui8Kind = MX_DPK_EVEX;
			dpPrefix.ui8Bytes = 4;
			ui32Map += 0x200;
		}
		dpPrefix.ui32Value = ui8Lead;
		AddPrefix( _diInstruction, dpPrefix );
		_sState.ui8VexVRaw = ui8V;
		if ( !b64 ) {
			if ( ui8Lead == 0x62 && _sState.ui8EvexVp ) { bReserved = true; }
			ui8R = 0;
			ui8X = 0;
			ui8B = 0;
			ui8V &= 7;
			_sState.ui8EvexRp = 0;
			_sState.ui8EvexX = 0;
			_sState.ui8EvexVp = 0;
		}
		_sState.bVex = true;
		_sState.ui8Encoding = uint8_t( ui8Lead == 0x62 ? 2 : (ui8Lead == 0x8F ? 3 : 1) );
		_sState.ui8Pp = ui8Pp;
		_sState.ui8L = ui8L;
		_sState.ui8VexV = ui8V;
		_sState.ui8VexW = ui8W;
		_sState.ui8Rex = uint8_t( 0x40 | (ui8W << 3) | (ui8R << 2) | (ui8X << 1) | ui8B );
		if ( !b64 ) { _sState.ui8Rex = 0; }
		uint8_t ui8Op;
		_diInstruction.ui8OpcodeOffset = uint8_t( _sState.sPos );
		if ( !_sState.Byte( ui8Op ) ) { return false; }
		_diInstruction.ui32Opcode = (ui32Map << 8) | ui8Op;
		_diInstruction.ui8OpcodeBytes = 1;
		_ui32Map = 4 + (ui32Map & 0xFF) + ((ui32Map >> 8) << 4);

		if ( ui8Lead == 0xC4 || ui8Lead == 0xC5 ) {
			auto fBmi = [&]( uint16_t _ui16Mnemonic, uint8_t _ui8Op0, uint8_t _ui8Op1, uint8_t _ui8Op2 ) {
				_oOp.ui16Mnemonic = _ui16Mnemonic;
				_oOp.ui8Operands[0] = _ui8Op0;
				_oOp.ui8Operands[1] = _ui8Op1;
				_oOp.ui8Operands[2] = _ui8Op2;
				_oOp.ui8Operands[3] = MX_OT_NONE;
				_oOp.ui16Flags = MX_OF_MODRM;
				_sState.ui32OpSize = (b64 && ui8W) ? 64 : 32;
				if ( !ReadModRm( _sState ) ) { return false; }
				if ( _sState.ui8Mod != 3 && !ReadAddress( _sState ) ) { return false; }
				return true;
			};
			if ( ui32Map == 2 && ui8L == 0 ) {
				switch ( ui8Op ) {
					case 0xF2 : {
						if ( ui8Pp == 0 ) { return fBmi( MX_M_ANDN, MX_OT_Gy, MX_OT_By, MX_OT_Ey ); }
						break;
					}
					case 0xF3 : {
						if ( ui8Pp == 0 && _sState.sPos < _sState.sSize ) {
							const uint8_t ui8Reg = uint8_t( (_sState.pui8Bytes[_sState.sPos] >> 3) & 7 );
							if ( ui8Reg == 1 ) { return fBmi( MX_M_BLSR, MX_OT_By, MX_OT_Ey, MX_OT_NONE ); }
							if ( ui8Reg == 2 ) { return fBmi( MX_M_BLSMSK, MX_OT_By, MX_OT_Ey, MX_OT_NONE ); }
							if ( ui8Reg == 3 ) { return fBmi( MX_M_BLSI, MX_OT_By, MX_OT_Ey, MX_OT_NONE ); }
						}
						break;
					}
					case 0xF5 : {
						if ( ui8Pp == 0 ) { return fBmi( MX_M_BZHI, MX_OT_Gy, MX_OT_Ey, MX_OT_By ); }
						if ( ui8Pp == 2 ) { return fBmi( MX_M_PEXT, MX_OT_Gy, MX_OT_By, MX_OT_Ey ); }
						if ( ui8Pp == 3 ) { return fBmi( MX_M_PDEP, MX_OT_Gy, MX_OT_By, MX_OT_Ey ); }
						break;
					}
					case 0xF6 : {
						if ( ui8Pp == 3 ) { return fBmi( MX_M_MULX, MX_OT_Gy, MX_OT_By, MX_OT_Ey ); }
						break;
					}
					case 0xF7 : {
						if ( ui8Pp == 0 ) { return fBmi( MX_M_BEXTR, MX_OT_Gy, MX_OT_Ey, MX_OT_By ); }
						if ( ui8Pp ) {
							_sState.ui8LowOp = 2;
							_sState.ui8LowBits = 8;
						}
						if ( ui8Pp == 1 ) { return fBmi( MX_M_SHLX, MX_OT_Gy, MX_OT_Ey, MX_OT_By ); }
						if ( ui8Pp == 2 ) { return fBmi( MX_M_SARX, MX_OT_Gy, MX_OT_Ey, MX_OT_By ); }
						if ( ui8Pp == 3 ) { return fBmi( MX_M_SHRX, MX_OT_Gy, MX_OT_Ey, MX_OT_By ); }
						break;
					}
					default : { break; }
				}
			}
			if ( ui32Map == 3 && ui8L == 0 && ui8Op == 0xF0 && ui8Pp == 3 ) { return fBmi( MX_M_RORX, MX_OT_Gy, MX_OT_Ey, MX_OT_Ib ); }
		}

		const uint32_t ui32M = ui32Map & 0xFF;
		uint32_t ui32SimdMap = MX_SM_TOTAL;
		switch ( ui32Map >> 8 ) {
			case 0 : {
				if ( ui32M >= 1 && ui32M <= 3 ) { ui32SimdMap = MX_SM_VEX_0F + (ui32M - 1); }
				break;
			}
			case 1 : {
				if ( ui32M >= 8 && ui32M <= 10 ) { ui32SimdMap = MX_SM_XOP_8 + (ui32M - 8); }
				break;
			}
			default : {
				if ( ui32M >= 1 && ui32M <= 3 ) { ui32SimdMap = MX_SM_EVEX_0F + (ui32M - 1); }
				else if ( ui32M == 5 || ui32M == 6 ) { ui32SimdMap = MX_SM_EVEX_MAP5 + (ui32M - 5); }
				break;
			}
		}
		_bDone = true;
		_oOp.ui16Mnemonic = MX_M_INVALID;
		_oOp.ui16Flags = MX_OF_SIMD;
		if ( ui32SimdMap == MX_SM_TOTAL || bReserved ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			return false;
		}
		return DecodeSimd( _sState, ui32SimdMap, ui8Op, _oOp, _bDone, _diInstruction );
	}

	/**
	 * Gets the access of an explicit operand.
	 *
	 * \param _ui32Mnemonic The mnemonic.
	 * \param _ui32Index The index of the operand.
	 * \param _ui32Count The number of explicit operands.
	 * \return Returns the MX_DIS_ACCESS.
	 **/
	uint8_t CDisasmX86::AccessOf( uint32_t _ui32Mnemonic, uint32_t _ui32Index, uint32_t _ui32Count ) {
		if ( _ui32Mnemonic >= MX_M_SETO && _ui32Mnemonic <= MX_M_SETG ) { return _ui32Index == 0 ? uint8_t( MX_DAS_WRITE ) : uint8_t( MX_DAS_READ ); }
		if ( _ui32Mnemonic >= MX_M_CMOVO && _ui32Mnemonic <= MX_M_CMOVG ) { return _ui32Index == 0 ? uint8_t( MX_DAS_CONDITIONAL_READ | MX_DAS_CONDITIONAL_WRITE ) : uint8_t( MX_DAS_READ ); }
		if ( _ui32Mnemonic == MX_M_NOP || _ui32Mnemonic == MX_M_UD0 || _ui32Mnemonic == MX_M_UD1 ) { return MX_DAS_NONE; }
		switch ( _ui32Mnemonic ) {
			case MX_M_MOV : {}
			case MX_M_MOVZX : {}
			case MX_M_MOVSX : {}
			case MX_M_MOVSXD : {}
			case MX_M_MOVBE : {}
			case MX_M_MOVNTI : {}
			case MX_M_LEA : {}
			case MX_M_POP : {}
			case MX_M_LDS : {}
			case MX_M_LES : {}
			case MX_M_LFS : {}
			case MX_M_LGS : {}
			case MX_M_LSS : {}
			case MX_M_IN : {}
			case MX_M_POPCNT : {}
			case MX_M_LZCNT : {}
			case MX_M_TZCNT : {}
			case MX_M_LAR : {}
			case MX_M_LSL : {}
			case MX_M_SLDT : {}
			case MX_M_STR : {}
			case MX_M_SGDT : {}
			case MX_M_SIDT : {}
			case MX_M_SMSW : {}
			case MX_M_RDRAND : {}
			case MX_M_RDSEED : {}
			case MX_M_RDPID : {}
			case MX_M_RDFSBASE : {}
			case MX_M_RDGSBASE : {}
			case MX_M_VMREAD : {}
			case MX_M_ANDN : {}
			case MX_M_BEXTR : {}
			case MX_M_BLSI : {}
			case MX_M_BLSMSK : {}
			case MX_M_BLSR : {}
			case MX_M_BZHI : {}
			case MX_M_PDEP : {}
			case MX_M_PEXT : {}
			case MX_M_RORX : {}
			case MX_M_SARX : {}
			case MX_M_SHLX : {}
			case MX_M_SHRX : {}
			case MX_M_INSB : {}
			case MX_M_INSW : {}
			case MX_M_INSD : {}
			case MX_M_STOSB : {}
			case MX_M_STOSW : {}
			case MX_M_STOSD : {}
			case MX_M_STOSQ : {}
			case MX_M_LODSB : {}
			case MX_M_LODSW : {}
			case MX_M_LODSD : {}
			case MX_M_LODSQ : {}
			case MX_M_MOVSB : {}
			case MX_M_MOVSW : {}
			case MX_M_MOVSD : {}
			case MX_M_MOVSQ : {}
			case MX_M_FXSAVE : {}
			case MX_M_FXSAVE64 : {}
			case MX_M_STMXCSR : {}
			case MX_M_XSAVE : {}
			case MX_M_XSAVE64 : {}
			case MX_M_XSAVEOPT : {}
			case MX_M_XSAVEOPT64 : {}
			case MX_M_XSAVEC : {}
			case MX_M_XSAVES : {}
			case MX_M_VMPTRST : {}
			case MX_M_RDSSPD : {}
			case MX_M_RDSSPQ : {}
			case MX_M_WRSSD : {}
			case MX_M_WRSSQ : {}
			case MX_M_WRUSSD : {}
			case MX_M_WRUSSQ : {}
			case MX_M_MOVDIRI : {}
			case MX_M_MOVDIR64B : {}
			case MX_M_ENQCMD : {}
			case MX_M_ENQCMDS : {}
			case MX_M_XSAVEC64 : {}
			case MX_M_XSAVES64 : {
				if ( _ui32Mnemonic == MX_M_MOVDIR64B || _ui32Mnemonic == MX_M_ENQCMD || _ui32Mnemonic == MX_M_ENQCMDS ) { return MX_DAS_READ; }
				return _ui32Index == 0 ? uint8_t( MX_DAS_WRITE ) : uint8_t( MX_DAS_READ );
			}
			case MX_M_INCSSPD : {}
			case MX_M_INCSSPQ : {}
			case MX_M_PTWRITE : {}
			case MX_M_UMONITOR : {}
			case MX_M_UMWAIT : {}
			case MX_M_TPAUSE : {}
			case MX_M_SENDUIPI : {}
			case MX_M_CLRSSBSY : {}
			case MX_M_RSTORSSP : {}
			case MX_M_INVEPT : {}
			case MX_M_INVVPID : {}
			case MX_M_INVPCID : {}
			case MX_M_HRESET : {}
			case MX_M_CLDEMOTE : {}
			case MX_M_PREFETCHWT1 : {}
			case MX_M_PREFETCHIT0 : {}
			case MX_M_PREFETCHIT1 : {}
			case MX_M_XRSTORS64 : {
				return MX_DAS_READ;
			}
			case MX_M_BSF : {}
			case MX_M_BSR : {
				return _ui32Index == 0 ? uint8_t( MX_DAS_CONDITIONAL_WRITE ) : uint8_t( MX_DAS_READ );
			}
			case MX_M_IMUL : {
				if ( _ui32Count == 3 ) { return _ui32Index == 0 ? uint8_t( MX_DAS_WRITE ) : uint8_t( MX_DAS_READ ); }
				if ( _ui32Count == 1 ) { return MX_DAS_READ; }
				return _ui32Index == 0 ? uint8_t( MX_DAS_READ_WRITE ) : uint8_t( MX_DAS_READ );
			}
			case MX_M_MULX : {
				return _ui32Index <= 1 ? uint8_t( MX_DAS_WRITE ) : uint8_t( MX_DAS_READ );
			}
			case MX_M_XCHG : {}
			case MX_M_XADD : {
				return MX_DAS_READ_WRITE;
			}
			case MX_M_CMP : {}
			case MX_M_TEST : {}
			case MX_M_PUSH : {}
			case MX_M_BT : {}
			case MX_M_JMP : {}
			case MX_M_JMPF : {}
			case MX_M_CALL : {}
			case MX_M_CALLF : {}
			case MX_M_OUT : {}
			case MX_M_BOUND : {}
			case MX_M_VERR : {}
			case MX_M_VERW : {}
			case MX_M_LLDT : {}
			case MX_M_LTR : {}
			case MX_M_LGDT : {}
			case MX_M_LIDT : {}
			case MX_M_LMSW : {}
			case MX_M_INVLPG : {}
			case MX_M_PREFETCH : {}
			case MX_M_PREFETCHW : {}
			case MX_M_PREFETCHNTA : {}
			case MX_M_PREFETCHT0 : {}
			case MX_M_PREFETCHT1 : {}
			case MX_M_PREFETCHT2 : {}
			case MX_M_CLFLUSH : {}
			case MX_M_CLFLUSHOPT : {}
			case MX_M_CLWB : {}
			case MX_M_INT : {}
			case MX_M_RET : {}
			case MX_M_RETF : {}
			case MX_M_ENTER : {}
			case MX_M_CMPSB : {}
			case MX_M_CMPSW : {}
			case MX_M_CMPSD : {}
			case MX_M_CMPSQ : {}
			case MX_M_SCASB : {}
			case MX_M_SCASW : {}
			case MX_M_SCASD : {}
			case MX_M_SCASQ : {}
			case MX_M_OUTSB : {}
			case MX_M_OUTSW : {}
			case MX_M_OUTSD : {}
			case MX_M_XLAT : {}
			case MX_M_FXRSTOR : {}
			case MX_M_FXRSTOR64 : {}
			case MX_M_LDMXCSR : {}
			case MX_M_XRSTOR : {}
			case MX_M_XRSTOR64 : {}
			case MX_M_XRSTORS : {}
			case MX_M_VMWRITE : {}
			case MX_M_VMPTRLD : {}
			case MX_M_VMCLEAR : {}
			case MX_M_VMXON : {}
			case MX_M_WRFSBASE : {}
			case MX_M_WRGSBASE : {}
			case MX_M_AAM : {}
			case MX_M_AAD : {}
			case MX_M_XABORT : {}
			case MX_M_XBEGIN : {}
			case MX_M_LOOP : {}
			case MX_M_LOOPE : {}
			case MX_M_LOOPNE : {}
			case MX_M_JCXZ : {}
			case MX_M_JECXZ : {}
			case MX_M_JRCXZ : {}
			case MX_M_MUL : {}
			case MX_M_DIV : {}
			case MX_M_IDIV : {
				return MX_DAS_READ;
			}
			default : {}
		}
		if ( _ui32Mnemonic >= MX_M_JO && _ui32Mnemonic <= MX_M_JG ) { return MX_DAS_READ; }
		return _ui32Index == 0 ? uint8_t( MX_DAS_READ_WRITE ) : uint8_t( MX_DAS_READ );
	}

	/**
	 * Gets the number of size forms of a mnemonic marked MX_OF_SIZES or MX_OF_ASIZES (the 16-bit form, then the 32-bit and 64-bit forms).
	 *
	 * \param _ui32Mnemonic The mnemonic of the 16-bit form.
	 * \return Returns 2 or 3.
	 **/
	uint32_t CDisasmX86::SizeForms( uint32_t _ui32Mnemonic ) {
		switch ( _ui32Mnemonic ) {
			case MX_M_PUSHA : {}
			case MX_M_POPA : {}
			case MX_M_INSW : {}
			case MX_M_OUTSW : { return 2; }
			default : { return 3; }
		}
	}

	/**
	 * Builds the operands of a generically decoded opcode.
	 *
	 * \param _sState The decoding state.
	 * \param _dcContext Where and how to decode.
	 * \param _oOp The opcode.
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmX86::BuildOperands( MX_STATE &_sState, const MX_DIS_CONTEXT &/*_dcContext*/, MX_OPCODE &_oOp, MX_DIS_INSTRUCTION &_diInstruction ) const {
		uint32_t ui32Mnemonic = _oOp.ui16Mnemonic;
		if ( _oOp.ui16Flags & MX_OF_SIZES ) {
			uint32_t ui32Form = _sState.ui32OpSize == 16 ? 0 : (_sState.ui32OpSize == 32 ? 1 : 2);
			if ( ui32Form >= SizeForms( ui32Mnemonic ) ) { ui32Form = SizeForms( ui32Mnemonic ) - 1; }
			ui32Mnemonic += ui32Form;
		}
		else if ( _oOp.ui16Flags & MX_OF_ASIZES ) {
			ui32Mnemonic += _sState.ui32AddrSize == 16 ? 0 : (_sState.ui32AddrSize == 32 ? 1 : 2);
		}
		_diInstruction.ui32Mnemonic = ui32Mnemonic;
		const bool bRex = _sState.ui8Rex != 0;
		const uint32_t ui32Os = _sState.ui32OpSize;
		const uint32_t ui32Ys = (_sState.ui32Mode == 64 && (_sState.RexW() || (_oOp.ui16Flags & (MX_OF_D64 | MX_OF_F64)))) ? 64 : 32;
		auto fReg = [&]( uint32_t _ui32Id, uint32_t _ui32Bits ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			doOp.rRegister = Register( _ui32Id );
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = MX_DDK_UINT;
			return doOp;
		};
		auto fMem = [&]( uint32_t _ui32Bits ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.mMemory = _sState.mMemory;
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = MX_DDK_UINT;
			doOp.ui8EncodedOffset = _sState.ui8DispBytes ? _sState.ui8DispPos : 0;
			doOp.ui8EncodedBytes = _sState.ui8DispBytes;
			if ( doOp.mMemory.rBase.Valid() || doOp.mMemory.rIndex.Valid() ) { doOp.ui32Flags |= MX_DOF_INDEXED; }
			return doOp;
		};
		auto fRm = [&]( uint32_t _ui32Bits, uint32_t _ui32MemBits ) {
			if ( _sState.ui8Mod == 3 ) { return fReg( Gpr( _sState.ui8Rm, _ui32Bits, bRex ), _ui32Bits ); }
			return fMem( _ui32MemBits );
		};
		auto fImm = [&]( uint32_t _ui32Bytes, uint32_t _ui32Bits, bool _bSigned ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_IMMEDIATE;
			doOp.ui8EncodedOffset = uint8_t( _sState.sPos );
			uint64_t ui64V = 0;
			_sState.Value( _ui32Bytes, ui64V );
			doOp.ui8EncodedBytes = uint8_t( _ui32Bytes );
			doOp.ui8ValueBytes = uint8_t( _ui32Bytes );
			if ( _bSigned && _ui32Bits > _ui32Bytes * 8 ) {
				ui64V = uint64_t( SignExtend( ui64V, _ui32Bytes * 8 ) );
				if ( _ui32Bits < 64 ) { ui64V &= (uint64_t( 1 ) << _ui32Bits) - 1; }
				doOp.ui32Flags |= MX_DOF_SIGN_EXTENDED;
			}
			doOp.ui64Value = ui64V;
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = MX_DDK_UINT;
			if ( !ui64V ) { doOp.ui32Flags |= MX_DOF_ZERO; }
			return doOp;
		};
		auto fRel = [&]( uint32_t _ui32Bytes ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_ADDRESS;
			doOp.ui8EncodedOffset = uint8_t( _sState.sPos );
			uint64_t ui64V = 0;
			_sState.Value( _ui32Bytes, ui64V );
			doOp.ui8EncodedBytes = uint8_t( _ui32Bytes );
			doOp.ui8ValueBytes = uint8_t( _ui32Bytes );
			doOp.ui64Value = uint64_t( SignExtend( ui64V, _ui32Bytes * 8 ) );
			doOp.ui32Flags |= MX_DOF_SIGNED;
			doOp.ui32SizeBits = _ui32Bytes * 8;
			doOp.ui8DataKind = MX_DDK_CODE_POINTER;
			return doOp;
		};
		auto fString = [&]( bool _bDest, uint32_t _ui32Bits ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = MX_DDK_UINT;
			doOp.mMemory.ui16AddressBits = uint16_t( _sState.ui32AddrSize );
			doOp.mMemory.rBase = Register( Gpr( _bDest ? 7 : 6, _sState.ui32AddrSize, true ) );
			doOp.mMemory.ui32Flags = MX_DMF_BASE;
			if ( _bDest ) {
				doOp.mMemory.rSegment = Register( MX_R_ES );
				doOp.mMemory.ui32Flags |= MX_DMF_DEFAULT_SEGMENT;
				doOp.ui32Flags |= MX_DOF_STRING_DESTINATION;
			}
			else {
				const uint32_t ui32Seg = _sState.ui32Segment != MX_DV_NO_REGISTER ? _sState.ui32Segment : uint32_t( MX_R_DS );
				doOp.mMemory.rSegment = Register( ui32Seg );
				if ( _sState.ui32Segment != MX_DV_NO_REGISTER ) { doOp.mMemory.ui32Flags |= MX_DMF_SEGMENT_OVERRIDE; }
				if ( ui32Seg == MX_R_DS ) { doOp.mMemory.ui32Flags |= MX_DMF_DEFAULT_SEGMENT; }
				doOp.ui32Flags |= MX_DOF_STRING_SOURCE;
			}
			doOp.ui32Flags |= MX_DOF_INDEXED;
			return doOp;
		};

		uint32_t ui32Explicit = 0;
		for ( uint32_t I = 0; I < 4 && _oOp.ui8Operands[I] != MX_OT_NONE; ++I ) { ++ui32Explicit; }
		for ( uint32_t I = 0; I < ui32Explicit; ++I ) {
			MX_DIS_OPERAND doOp;
			const uint8_t ui8Type = _oOp.ui8Operands[I];
			const bool bMemType = ui8Type >= MX_OT_M && ui8Type <= MX_OT_Mxs;
			if ( bMemType && _sState.ui8Mod == 3 ) {
				_diInstruction.ui32Errors |= MX_DER_MEMORY_REQUIRED;
				return;
			}
			switch ( ui8Type ) {
				case MX_OT_Eb : { doOp = fRm( 8, 8 ); break; }
				case MX_OT_Ew : { doOp = fRm( 16, 16 ); break; }
				case MX_OT_Ed : { doOp = fRm( 32, 32 ); break; }
				case MX_OT_Eq : { doOp = fRm( 64, 64 ); break; }
				case MX_OT_Ev : { doOp = fRm( ui32Os, ui32Os ); break; }
				case MX_OT_Ey : { doOp = fRm( ui32Ys, ui32Ys ); break; }
				case MX_OT_Ewv : { doOp = fRm( ui32Os, 16 ); break; }
				case MX_OT_Gb : { doOp = fReg( Gpr( _sState.ui8Reg, 8, bRex ), 8 ); break; }
				case MX_OT_Gw : { doOp = fReg( Gpr( _sState.ui8Reg, 16, bRex ), 16 ); break; }
				case MX_OT_Gd : { doOp = fReg( Gpr( _sState.ui8Reg, 32, bRex ), 32 ); break; }
				case MX_OT_Gv : { doOp = fReg( Gpr( _sState.ui8Reg, ui32Os, bRex ), ui32Os ); break; }
				case MX_OT_Gy : { doOp = fReg( Gpr( _sState.ui8Reg, ui32Ys, bRex ), ui32Ys ); break; }
				case MX_OT_Gz : {
					const uint32_t ui32Bits = ui32Os == 16 ? 16 : 32;
					doOp = fReg( Gpr( _sState.ui8Reg, ui32Bits, bRex ), ui32Bits );
					break;
				}
				case MX_OT_M : {
					doOp = fMem( 0 );
					doOp.ui32Flags |= MX_DOF_ADDRESS_ONLY;
					break;
				}
				case MX_OT_Mb : { doOp = fMem( 8 ); break; }
				case MX_OT_Mw : { doOp = fMem( 16 ); break; }
				case MX_OT_Md : { doOp = fMem( 32 ); break; }
				case MX_OT_Mq : { doOp = fMem( 64 ); break; }
				case MX_OT_Mv : { doOp = fMem( ui32Os ); break; }
				case MX_OT_My : { doOp = fMem( ui32Ys ); break; }
				case MX_OT_Mp : {
					doOp = fMem( ui32Os + 16 );
					doOp.ui32Flags |= MX_DOF_FAR_POINTER;
					doOp.ui8DataKind = MX_DDK_FAR_POINTER;
					break;
				}
				case MX_OT_Ms : {
					doOp = fMem( _sState.ui32Mode == 64 ? 80 : 48 );
					doOp.ui32Flags |= MX_DOF_DESCRIPTOR;
					doOp.ui8DataKind = MX_DDK_DESCRIPTOR;
					break;
				}
				case MX_OT_Ma : {
					doOp = fMem( ui32Os * 2 );
					doOp.ui32Flags |= MX_DOF_PAIR;
					break;
				}
				case MX_OT_Mdq : { doOp = fMem( 128 ); break; }
				case MX_OT_Mfx : {
					doOp = fMem( 512 * 8 );
					doOp.ui8DataKind = MX_DDK_EXTENDED_STATE;
					break;
				}
				case MX_OT_Mxs : {
					doOp = fMem( 0 );
					doOp.ui8DataKind = MX_DDK_EXTENDED_STATE;
					break;
				}
				case MX_OT_Ry : {
					const uint32_t ui32Bits = _sState.ui32Mode == 64 ? 64 : 32;
					doOp = fReg( Gpr( _sState.ui8Rm, ui32Bits, true ), ui32Bits );
					break;
				}
				case MX_OT_Ez : {
					const uint32_t ui32Bits = ui32Os == 16 ? 16 : 32;
					doOp = fRm( ui32Bits, ui32Bits );
					break;
				}
				case MX_OT_Ra : { doOp = fReg( Gpr( _sState.ui8Rm, _sState.ui32AddrSize, true ), _sState.ui32AddrSize ); break; }
				case MX_OT_Rd : { doOp = fReg( Gpr( _sState.ui8Rm, 32, true ), 32 ); break; }
				case MX_OT_Ga : { doOp = fReg( Gpr( _sState.ui8Reg, _sState.ui32AddrSize, true ), _sState.ui32AddrSize ); break; }
				case MX_OT_Gq64 : {
					const uint32_t ui32Bits = _sState.ui32Mode == 64 ? 64 : 32;
					doOp = fReg( Gpr( _sState.ui8Reg, ui32Bits, true ), ui32Bits );
					break;
				}
				case MX_OT_Ib : {}
				case MX_OT_Ib8 : { doOp = fImm( 1, 8, false ); break; }
				case MX_OT_Ibs : { doOp = fImm( 1, ui32Os, true ); break; }
				case MX_OT_Iw : { doOp = fImm( 2, 16, false ); break; }
				case MX_OT_Iz : { doOp = fImm( ui32Os == 16 ? 2 : 4, ui32Os, true ); break; }
				case MX_OT_Iv : { doOp = fImm( ui32Os / 8, ui32Os, false ); break; }
				case MX_OT_I1 : {
					doOp.ui8Kind = MX_DOK_IMMEDIATE;
					doOp.ui64Value = 1;
					doOp.ui32SizeBits = 8;
					doOp.ui8DataKind = MX_DDK_UINT;
					break;
				}
				case MX_OT_Jb : { doOp = fRel( 1 ); break; }
				case MX_OT_Jz : { doOp = fRel( (ui32Os == 16 && _sState.ui32Mode != 64) ? 2 : 4 ); break; }
				case MX_OT_Ap : {
					doOp.ui8Kind = MX_DOK_FAR_ADDRESS;
					doOp.ui8EncodedOffset = uint8_t( _sState.sPos );
					uint64_t ui64Off = 0, ui64Sel = 0;
					_sState.Value( ui32Os == 16 ? 2 : 4, ui64Off );
					_sState.Value( 2, ui64Sel );
					doOp.ui8EncodedBytes = uint8_t( _sState.sPos - doOp.ui8EncodedOffset );
					doOp.ui64Value = ui64Off;
					doOp.ui64Selector = ui64Sel;
					doOp.ui32SizeBits = ui32Os + 16;
					doOp.ui8DataKind = MX_DDK_FAR_POINTER;
					break;
				}
				case MX_OT_Ob : {}
				case MX_OT_Ov : {
					doOp.ui8Kind = MX_DOK_MEMORY;
					doOp.ui32SizeBits = ui8Type == MX_OT_Ob ? 8 : ui32Os;
					doOp.ui8DataKind = MX_DDK_UINT;
					doOp.ui8EncodedOffset = uint8_t( _sState.sPos );
					uint64_t ui64Addr = 0;
					_sState.Value( _sState.ui32AddrSize / 8, ui64Addr );
					doOp.ui8EncodedBytes = uint8_t( _sState.ui32AddrSize / 8 );
					MX_DIS_MEMORY & dmMem = doOp.mMemory;
					dmMem.ui16AddressBits = uint16_t( _sState.ui32AddrSize );
					dmMem.i64Displacement = int64_t( ui64Addr );
					dmMem.ui8DisplacementBytes = uint8_t( _sState.ui32AddrSize / 8 );
					dmMem.ui32Flags = MX_DMF_DISPLACEMENT | MX_DMF_ABSOLUTE;
					if ( _sState.ui32Segment != MX_DV_NO_REGISTER ) {
						dmMem.rSegment = Register( _sState.ui32Segment );
						dmMem.ui32Flags |= MX_DMF_SEGMENT_OVERRIDE;
						if ( _sState.ui32Segment == MX_R_DS ) { dmMem.ui32Flags |= MX_DMF_DEFAULT_SEGMENT; }
					}
					else {
						dmMem.rSegment = Register( MX_R_DS );
						dmMem.ui32Flags |= MX_DMF_DEFAULT_SEGMENT;
					}
					break;
				}
				case MX_OT_Zb : { doOp = fReg( Gpr( (_diInstruction.ui32Opcode & 7) | ((_sState.ui8Rex & 1) << 3), 8, bRex ), 8 ); break; }
				case MX_OT_Zv : {}
				case MX_OT_Zd64 : { doOp = fReg( Gpr( (_diInstruction.ui32Opcode & 7) | ((_sState.ui8Rex & 1) << 3), ui32Os, bRex ), ui32Os ); break; }
				case MX_OT_Zy : { doOp = fReg( Gpr( (_diInstruction.ui32Opcode & 7) | ((_sState.ui8Rex & 1) << 3), ui32Os, bRex ), ui32Os ); break; }
				case MX_OT_AL : { doOp = fReg( MX_R_AL, 8 ); break; }
				case MX_OT_CL : {
					doOp = fReg( MX_R_AL + 1, 8 );
					if ( I ) { doOp.ui32Flags |= MX_DOF_SHIFT_COUNT; }
					break;
				}
				case MX_OT_DX : { doOp = fReg( MX_R_AX + 2, 16 ); break; }
				case MX_OT_eAX : {
					const uint32_t ui32Bits = (_diInstruction.ui32Mnemonic == MX_M_IN || _diInstruction.ui32Mnemonic == MX_M_OUT) && ui32Os == 64 ? 32 : ui32Os;
					doOp = fReg( Gpr( 0, ui32Bits, bRex ), ui32Bits );
					break;
				}
				case MX_OT_ES : {}
				case MX_OT_CS : {}
				case MX_OT_SS : {}
				case MX_OT_DS : {}
				case MX_OT_FS : {}
				case MX_OT_GS : { doOp = fReg( MX_R_ES + (ui8Type - MX_OT_ES), 16 ); break; }
				case MX_OT_Sw : {
					const uint32_t ui32Seg = (_sState.ui8ModRm >> 3) & 7;
					if ( ui32Seg > 5 || (I == 0 && ui32Seg == 1) ) {
						_diInstruction.ui32Errors |= MX_DER_BAD_SEGMENT;
						return;
					}
					doOp = fReg( MX_R_ES + ui32Seg, 16 );
					break;
				}
				case MX_OT_Cd : {
					if ( _sState.ui8Reg != 0 && _sState.ui8Reg != 2 && _sState.ui8Reg != 3 && _sState.ui8Reg != 4 && _sState.ui8Reg != 8 ) { _diInstruction.ui32Errors |= MX_DER_BAD_REGISTER; }
					doOp = fReg( MX_R_CR0 + _sState.ui8Reg, _sState.ui32Mode == 64 ? 64 : 32 );
					break;
				}
				case MX_OT_Dd : {
					if ( _sState.ui8Reg > 7 ) { _diInstruction.ui32Errors |= MX_DER_BAD_REGISTER; }
					doOp = fReg( MX_R_DR0 + _sState.ui8Reg, _sState.ui32Mode == 64 ? 64 : 32 );
					break;
				}
				case MX_OT_Td : { doOp = fReg( MX_R_TR0 + (_sState.ui8Reg & 7), 32 ); break; }
				case MX_OT_Xb : { doOp = fString( false, 8 ); break; }
				case MX_OT_Xv : { doOp = fString( false, ui32Os ); break; }
				case MX_OT_Xz : { doOp = fString( false, ui32Os == 16 ? 16 : 32 ); break; }
				case MX_OT_Yb : { doOp = fString( true, 8 ); break; }
				case MX_OT_Yv : { doOp = fString( true, ui32Os ); break; }
				case MX_OT_Yz : { doOp = fString( true, ui32Os == 16 ? 16 : 32 ); break; }
				case MX_OT_XLAT : {
					doOp = fString( false, 8 );
					doOp.mMemory.rBase = Register( Gpr( 3, _sState.ui32AddrSize, true ) );
					doOp.mMemory.rIndex = Register( MX_R_AL );
					doOp.mMemory.ui8Scale = 1;
					doOp.mMemory.ui32Flags |= MX_DMF_INDEX;
					doOp.ui32Flags = (doOp.ui32Flags & ~MX_DOF_STRING_SOURCE) | MX_DOF_TABLE_LOOKUP;
					break;
				}
				case MX_OT_By : {
					const uint32_t ui32Bits = _sState.ui32OpSize;
					doOp = fReg( Gpr( _sState.ui8VexV, ui32Bits, true ), ui32Bits );
					break;
				}
				default : {
					_diInstruction.ui32Errors |= MX_DER_INTERNAL;
					return;
				}
			}
			doOp.ui8Access = AccessOf( ui32Mnemonic, I, ui32Explicit );
			if ( I == 0 && (doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE)) ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
			AddOperand( _diInstruction, doOp );
		}
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;
		if ( _sState.bTruncated ) { _diInstruction.ui32Errors |= MX_DER_TRUNCATED; }
	}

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
	void CDisasmX86::Finish( MX_STATE &_sState, const MX_DIS_CONTEXT &_dcContext, const MX_OPCODE &_oOp, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		if ( _sState.bTruncated ) {
			_diInstruction.ui32Errors |= (SizeLimited( _sState ) ? uint32_t( MX_DER_TOO_LONG ) : uint32_t( MX_DER_TRUNCATED ));
		}
		size_t sLen = _sState.sPos;
		if ( !sLen ) { sLen = 1; }
		if ( _diInstruction.ui32Errors & (MX_DER_BAD_OPCODE | MX_DER_MODE | MX_DER_BAD_SEGMENT | MX_DER_MEMORY_REQUIRED) ) {
			if ( !(_diInstruction.ui32Errors & MX_DER_TRUNCATED) ) { _diInstruction.ui32Mnemonic = MX_M_INVALID; }
		}
		_diInstruction.ui8Size = uint8_t( sLen );
		_diInstruction.ui8Units = uint8_t( sLen );
		std::memcpy( _diInstruction.ui8Bytes, _sState.pui8Bytes, sLen );
		_diInstruction.ui64NextAddress = _dcContext.ui64Address + sLen;
		_diInstruction.ui32Form = _sState.ui32OpSize | (_sState.ui32AddrSize << 8) | (_sState.ui32Mode << 16);
		if ( _ui8Level == MX_DDL_LENGTH && !_diInstruction.ui32Errors ) { return; }
		if ( _diInstruction.ui32Errors ) {
			if ( !(_diInstruction.ui32Errors & MX_DER_TRUNCATED) && _diInstruction.ui32Mnemonic == MX_M_INVALID ) { _diInstruction.ui32Errors |= MX_DER_BAD_OPCODE; }
			return;
		}
		const uint32_t ui32Mnemonic = _diInstruction.ui32Mnemonic;
		const MX_SEMANTICS & sSem = Semantics( ui32Mnemonic );
		const uint64_t ui64Next = _diInstruction.ui64NextAddress;
		const uint64_t ui64AddrMask = _sState.ui32Mode == 64 ? UINT64_MAX : 0xFFFFFFFFULL;

		for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
			MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind == MX_DOK_MEMORY ) {
				MX_DIS_MEMORY & dmMem = doOp.mMemory;
				if ( dmMem.ui32Flags & MX_DMF_PC_RELATIVE ) {
					uint64_t ui64Addr = ui64Next + uint64_t( dmMem.i64Displacement );
					if ( _sState.ui32AddrSize == 32 ) { ui64Addr &= 0xFFFFFFFFULL; }
					dmMem.ui64Address = ui64Addr;
					dmMem.ui32Flags |= MX_DMF_ADDRESS_KNOWN;
					doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
				}
				else if ( !dmMem.rBase.Valid() && !dmMem.rIndex.Valid() && _sState.ui32Mode != 16 ) {
					const uint32_t ui32Seg = dmMem.rSegment.ui32Id;
					if ( ui32Seg != MX_R_FS && ui32Seg != MX_R_GS ) {
						dmMem.ui64Address = uint64_t( dmMem.i64Displacement ) & (_sState.ui32AddrSize == 64 ? UINT64_MAX : 0xFFFFFFFFULL);
						dmMem.ui32Flags |= MX_DMF_ADDRESS_KNOWN;
						doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
					}
				}
				if ( !(doOp.ui32Flags & MX_DOF_ADDRESS_ONLY) && doOp.ui8DataKind != MX_DDK_EXTENDED_STATE ) {
					if ( doOp.ui8Access & (MX_DAS_READ | MX_DAS_CONDITIONAL_READ) ) { _diInstruction.ui32Effects |= MX_DEF_MEMORY_READ; }
					if ( doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE) ) { _diInstruction.ui32Effects |= MX_DEF_MEMORY_WRITE; }
				}
			}
			else if ( doOp.ui8Kind == MX_DOK_ADDRESS ) {
				uint64_t ui64Target = ui64Next + doOp.ui64Value;
				if ( _sState.ui32OpSize == 16 && _sState.ui32Mode != 64 ) {
					const uint64_t ui64Ip = (ui64Target - _dcContext.ui64SegmentBase) & 0xFFFF;
					if ( ((ui64Target - _dcContext.ui64SegmentBase) & ~uint64_t( 0xFFFF )) != 0 && _sState.ui32Mode == 32 ) { _diInstruction.ui64Warnings |= MX_DW_IP_TRUNCATED; }
					ui64Target = _dcContext.ui64SegmentBase + ui64Ip;
				}
				ui64Target &= ui64AddrMask;
				doOp.ui64Value = ui64Target;
				doOp.ui32Flags |= (sSem.ui8Flow == MX_DFL_CALL) ? MX_DOF_CALL_TARGET : MX_DOF_JUMP_TARGET;
				AddTarget( _diInstruction, ui64Target );
				_diInstruction.ui32FlowFlags |= MX_DFF_RELATIVE;
				if ( doOp.ui8ValueBytes == 1 ) { _diInstruction.ui32FlowFlags |= MX_DFF_SHORT; }
				if ( ui64Target == _diInstruction.ui64Address ) { _diInstruction.ui64Warnings |= MX_DW_SELF_BRANCH; }
			}
		}

		_diInstruction.ui64Groups = sSem.ui64Groups;
		_diInstruction.ui8Flow = sSem.ui8Flow;
		_diInstruction.ui64FlagsRead = sSem.ui32FlagsRead;
		_diInstruction.ui64FlagsWritten = sSem.ui32FlagsWritten | sSem.ui32FlagsSet | sSem.ui32FlagsCleared | sSem.ui32FlagsUndefined;
		_diInstruction.ui64FlagsSet = sSem.ui32FlagsSet;
		_diInstruction.ui64FlagsCleared = sSem.ui32FlagsCleared;
		_diInstruction.ui64FlagsUndefined = sSem.ui32FlagsUndefined;
		if ( (_diInstruction.ui64Groups & (MX_DG_SHIFT | MX_DG_ROTATE)) && _diInstruction.ui8ExplicitOperands >= 2 ) {
			const MX_DIS_OPERAND & doCount = _diInstruction.oOperands[_diInstruction.ui8ExplicitOperands-1];
			uint64_t ui64Count = doCount.ui64Value & (_sState.ui32OpSize == 64 ? 0x3F : 0x1F);
			if ( ui32Mnemonic == MX_M_RCL || ui32Mnemonic == MX_M_RCR ) {
				const uint32_t ui32Bits = _diInstruction.oOperands[0].ui32SizeBits;
				if ( ui32Bits == 8 ) { ui64Count %= 9; }
				else if ( ui32Bits == 16 ) { ui64Count %= 17; }
			}
			if ( doCount.ui8Kind == MX_DOK_IMMEDIATE && ui64Count == 0 ) {
				_diInstruction.ui64FlagsRead = _diInstruction.ui64FlagsWritten = _diInstruction.ui64FlagsSet = _diInstruction.ui64FlagsCleared = _diInstruction.ui64FlagsUndefined = 0;
			}
		}
		if ( ui32Mnemonic == MX_M_MOV && _diInstruction.ui8OperandCount == 2 ) {
			const uint8_t ui8C0 = _diInstruction.oOperands[0].rRegister.ui8Class, ui8C1 = _diInstruction.oOperands[1].rRegister.ui8Class;
			if ( _diInstruction.oOperands[0].ui8Kind == MX_DOK_REGISTER && _diInstruction.oOperands[1].ui8Kind == MX_DOK_REGISTER &&
				(ui8C0 == MX_DRC_CONTROL || ui8C0 == MX_DRC_DEBUG || ui8C1 == MX_DRC_CONTROL || ui8C1 == MX_DRC_DEBUG) ) {
				_diInstruction.ui64FlagsUndefined = MX_DSF_CARRY | MX_DSF_PARITY | MX_DSF_HALF_CARRY | MX_DSF_ZERO | MX_DSF_NEGATIVE | MX_DSF_OVERFLOW;
				_diInstruction.ui64FlagsWritten = _diInstruction.ui64FlagsUndefined;
			}
		}
		if ( ui32Mnemonic >= MX_M_JO && ui32Mnemonic <= MX_M_JG ) {
			_diInstruction.ui8RawCondition = uint8_t( ui32Mnemonic - MX_M_JO );
			_diInstruction.ui8Condition = Condition( _diInstruction.ui8RawCondition );
		}
		else if ( ui32Mnemonic >= MX_M_SETO && ui32Mnemonic <= MX_M_SETG ) {
			_diInstruction.ui8RawCondition = uint8_t( ui32Mnemonic - MX_M_SETO );
			_diInstruction.ui8Condition = Condition( _diInstruction.ui8RawCondition );
		}
		else if ( ui32Mnemonic >= MX_M_CMOVO && ui32Mnemonic <= MX_M_CMOVG ) {
			_diInstruction.ui8RawCondition = uint8_t( ui32Mnemonic - MX_M_CMOVO );
			_diInstruction.ui8Condition = Condition( _diInstruction.ui8RawCondition );
		}
		else if ( ui32Mnemonic >= MX_M_FCMOVB && ui32Mnemonic <= MX_M_FCMOVNU ) {
			static const uint8_t ui8Fc[8] = { MX_DC_LO, MX_DC_EQ, MX_DC_LS, MX_DC_PE, MX_DC_HS, MX_DC_NE, MX_DC_HI, MX_DC_PO };
			_diInstruction.ui8Condition = ui8Fc[ui32Mnemonic - MX_M_FCMOVB];
		}
		else if ( ui32Mnemonic >= MX_M_JCXZ && ui32Mnemonic <= MX_M_JRCXZ ) { _diInstruction.ui8Condition = MX_DC_COUNT_ZERO; }
		else if ( ui32Mnemonic == MX_M_LOOP ) { _diInstruction.ui8Condition = MX_DC_COUNT_NOT_ZERO; }
		else if ( ui32Mnemonic == MX_M_LOOPE ) { _diInstruction.ui8Condition = MX_DC_COUNT_NOT_ZERO_EQ; }
		else if ( ui32Mnemonic == MX_M_LOOPNE ) { _diInstruction.ui8Condition = MX_DC_COUNT_NOT_ZERO_NE; }
		else if ( ui32Mnemonic == MX_M_INTO ) { _diInstruction.ui8Condition = MX_DC_VS; }

		switch ( _diInstruction.ui8Flow ) {
			case MX_DFL_JUMP_COND : {}
			case MX_DFL_LOOP : {}
			case MX_DFL_CALL : {}
			case MX_DFL_INTERRUPT_COND : {
				_diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
				break;
			}
			case MX_DFL_INTERRUPT : {
				if ( ui32Mnemonic != MX_M_INT3 && ui32Mnemonic != MX_M_INT1 ) { _diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH; }
				_diInstruction.ui32FlowFlags |= MX_DFF_PRIVILEGE_CHANGE;
				break;
			}
			case MX_DFL_RETURN_INTERRUPT : {
				_diInstruction.ui32FlowFlags |= MX_DFF_PRIVILEGE_CHANGE;
				break;
			}
			default : { break; }
		}
		if ( _diInstruction.ui8OperandCount && (_diInstruction.ui8Flow == MX_DFL_JUMP || _diInstruction.ui8Flow == MX_DFL_CALL) ) {
			MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
			if ( doOp.ui8Kind == MX_DOK_REGISTER || doOp.ui8Kind == MX_DOK_MEMORY ) {
				_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT;
				doOp.ui32Flags |= (_diInstruction.ui8Flow == MX_DFL_CALL) ? MX_DOF_CALL_TARGET : MX_DOF_JUMP_TARGET;
				if ( doOp.ui8Kind == MX_DOK_MEMORY && doOp.mMemory.rIndex.Valid() && !doOp.mMemory.rBase.Valid() && _diInstruction.ui8Flow == MX_DFL_JUMP ) {
					_diInstruction.ui32FlowFlags |= MX_DFF_TABLE;
					_diInstruction.ui64TableAddress = uint64_t( doOp.mMemory.i64Displacement );
					doOp.ui32Flags |= MX_DOF_SWITCH_TABLE;
				}
				if ( !(_diInstruction.ui32FlowFlags & MX_DFF_TARGET_KNOWN) ) { _diInstruction.ui64Warnings |= MX_DW_UNKNOWN_TARGET; }
			}
			if ( doOp.ui8Kind == MX_DOK_FAR_ADDRESS || ui32Mnemonic == MX_M_JMPF || ui32Mnemonic == MX_M_CALLF ) {
				_diInstruction.ui32FlowFlags |= MX_DFF_FAR;
				_diInstruction.ui64Warnings |= MX_DW_FAR;
			}
		}
		if ( ui32Mnemonic == MX_M_RETF ) { _diInstruction.ui64Warnings |= MX_DW_FAR; }

		if ( _oOp.ui16Flags & MX_OF_UNDOC ) {
			_diInstruction.ui64Groups |= MX_DG_UNDOCUMENTED;
			_diInstruction.ui64Warnings |= MX_DW_UNDOCUMENTED;
		}
		switch ( ui32Mnemonic ) {
			case MX_M_FSTP1 : {}
			case MX_M_FXCH4 : {}
			case MX_M_FXCH7 : {}
			case MX_M_FSTP8 : {}
			case MX_M_FSTP9 : {}
			case MX_M_FCOM2 : {}
			case MX_M_FCOMP3 : {}
			case MX_M_FCOMP5 : {
				_diInstruction.ui64Groups |= MX_DG_UNDOCUMENTED;
				_diInstruction.ui64Warnings |= MX_DW_UNDOCUMENTED;
				break;
			}
			case MX_M_HLT : {
				_diInstruction.ui64Warnings |= MX_DW_HALTS;
				_diInstruction.ui32Effects |= MX_DEF_HALT;
				break;
			}
			case MX_M_CLI : {
				_diInstruction.ui64Warnings |= MX_DW_INTERRUPTS;
				_diInstruction.ui32Effects |= MX_DEF_INTERRUPTS_OFF;
				break;
			}
			case MX_M_STI : {
				_diInstruction.ui64Warnings |= MX_DW_INTERRUPTS;
				_diInstruction.ui32Effects |= MX_DEF_INTERRUPTS_ON | MX_DEF_INTERRUPT_SHADOW;
				break;
			}
			case MX_M_NOP : {}
			case MX_M_PAUSE : {
				_diInstruction.ui64Warnings |= MX_DW_FILLER;
				break;
			}
			case MX_M_UD0 : {}
			case MX_M_UD1 : {}
			case MX_M_UD2 : {
				_diInstruction.ui32Effects |= MX_DEF_ALWAYS_FAULTS;
				break;
			}
			case MX_M_LDS : {}
			case MX_M_LES : {}
			case MX_M_LFS : {}
			case MX_M_LGS : {}
			case MX_M_LSS : {
				_diInstruction.ui64Warnings |= MX_DW_SEGMENT_LOAD;
				break;
			}
			default : { break; }
		}
		if ( (ui32Mnemonic == MX_M_MOV || ui32Mnemonic == MX_M_POP) && _diInstruction.ui8OperandCount && _diInstruction.oOperands[0].ui8Kind == MX_DOK_REGISTER &&
			_diInstruction.oOperands[0].rRegister.ui8Class == MX_DRC_SEGMENT ) {
			_diInstruction.ui64Warnings |= MX_DW_SEGMENT_MODIFIED;
			_diInstruction.ui32Effects |= MX_DEF_BANK_CHANGE;
			if ( _diInstruction.oOperands[0].rRegister.ui32Id == MX_R_SS ) { _diInstruction.ui32Effects |= MX_DEF_INTERRUPT_SHADOW; }
		}
		if ( (ui32Mnemonic == MX_M_MOV) && _diInstruction.ui8OperandCount == 2 ) {
			const uint8_t ui8C0 = _diInstruction.oOperands[0].rRegister.ui8Class, ui8C1 = _diInstruction.oOperands[1].rRegister.ui8Class;
			if ( ui8C0 == MX_DRC_CONTROL || ui8C0 == MX_DRC_DEBUG || ui8C0 == MX_DRC_TEST || ui8C1 == MX_DRC_CONTROL || ui8C1 == MX_DRC_DEBUG || ui8C1 == MX_DRC_TEST ) {
				_diInstruction.ui64Groups |= MX_DG_PRIVILEGED | MX_DG_SYSTEM;
				_diInstruction.ui64Warnings |= MX_DW_PRIVILEGED;
			}
		}
		if ( _oOp.ui16Flags & MX_OF_PRIV ) {
			_diInstruction.ui64Groups |= MX_DG_PRIVILEGED;
			_diInstruction.ui64Warnings |= MX_DW_PRIVILEGED;
		}
		if ( _oOp.ui16Flags & MX_OF_IO ) {
			_diInstruction.ui64Warnings |= MX_DW_IO;
			_diInstruction.ui32Effects |= (ui32Mnemonic == MX_M_IN || (ui32Mnemonic >= MX_M_INSB && ui32Mnemonic <= MX_M_INSD)) ? MX_DEF_IO_READ : MX_DEF_IO_WRITE;
		}

		if ( _sState.bLock ) {
			bool bMemDest = _diInstruction.ui8OperandCount && _diInstruction.oOperands[0].ui8Kind == MX_DOK_MEMORY;
			if ( !(_oOp.ui16Flags & MX_OF_LOCK) || !bMemDest ) {
				_diInstruction.ui32Errors |= MX_DER_BAD_LOCK;
				return;
			}
			_diInstruction.ui64Warnings |= MX_DW_LOCK;
			_diInstruction.ui64Groups |= MX_DG_ATOMIC;
			_diInstruction.ui32Effects |= MX_DEF_ATOMIC;
		}
		if ( _sState.ui8LastRep && !(_oOp.ui16Flags & MX_OF_REP) && !(_oOp.ui16Flags & MX_OF_SIMD) ) {
			bool bMandatory = false;
			switch ( ui32Mnemonic ) {
				case MX_M_PAUSE : {}
				case MX_M_POPCNT : {}
				case MX_M_TZCNT : {}
				case MX_M_LZCNT : {}
				case MX_M_ENDBR32 : {}
				case MX_M_ENDBR64 : {}
				case MX_M_RDPID : {}
				case MX_M_RDFSBASE : {}
				case MX_M_RDGSBASE : {}
				case MX_M_WRFSBASE : {}
				case MX_M_WRGSBASE : {}
				case MX_M_CRC32 : {}
				case MX_M_ADOX : {}
				case MX_M_VMXON : {
					bMandatory = true;
					break;
				}
				default : { break; }
			}
			if ( !bMandatory ) { _diInstruction.ui64Warnings |= MX_DW_REP_PREFIX; }
		}
		if ( _oOp.ui16Flags & MX_OF_REP && _sState.ui8LastRep ) {
			_diInstruction.ui8Flow = MX_DFL_REPEAT;
			_diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH;
		}

		const uint32_t ui32StackBits = _sState.ui32Mode;
		const int64_t i64Ptr = int64_t( (_sState.ui32Mode == 64 && (_oOp.ui16Flags & (MX_OF_F64 | MX_OF_D64))) ? (_sState.ui32OpSize == 16 ? 2 : 8) : _sState.ui32OpSize / 8 );
		_diInstruction.bStackKnown = true;
		switch ( ui32Mnemonic ) {
			case MX_M_PUSH : { _diInstruction.i64StackChange = -i64Ptr; break; }
			case MX_M_POP : { _diInstruction.i64StackChange = i64Ptr; break; }
			case MX_M_PUSHF : {}
			case MX_M_PUSHFD : {}
			case MX_M_PUSHFQ : { _diInstruction.i64StackChange = -i64Ptr; break; }
			case MX_M_POPF : {}
			case MX_M_POPFD : {}
			case MX_M_POPFQ : { _diInstruction.i64StackChange = i64Ptr; break; }
			case MX_M_PUSHA : {}
			case MX_M_PUSHAD : { _diInstruction.i64StackChange = -i64Ptr * 8; break; }
			case MX_M_POPA : {}
			case MX_M_POPAD : { _diInstruction.i64StackChange = i64Ptr * 8; break; }
			case MX_M_CALL : { _diInstruction.i64StackChange = -i64Ptr; break; }
			case MX_M_CALLF : { _diInstruction.i64StackChange = -int64_t( _sState.ui32OpSize / 8 ) * 2; break; }
			case MX_M_RET : {
				_diInstruction.i64StackChange = i64Ptr + int64_t( _diInstruction.ui8OperandCount ? _diInstruction.oOperands[0].ui64Value : 0 );
				break;
			}
			case MX_M_RETF : {
				_diInstruction.i64StackChange = int64_t( _sState.ui32OpSize / 8 ) * 2 + int64_t( _diInstruction.ui8OperandCount ? _diInstruction.oOperands[0].ui64Value : 0 );
				break;
			}
			case MX_M_ENTER : {
				if ( _diInstruction.ui8OperandCount == 2 && _diInstruction.oOperands[1].ui64Value == 0 ) { _diInstruction.i64StackChange = -i64Ptr - int64_t( _diInstruction.oOperands[0].ui64Value ); }
				else { _diInstruction.bStackKnown = false; }
				break;
			}
			case MX_M_LEAVE : {}
			case MX_M_INT : {}
			case MX_M_INT3 : {}
			case MX_M_INT1 : {}
			case MX_M_INTO : {}
			case MX_M_IRET : {}
			case MX_M_IRETD : {}
			case MX_M_IRETQ : {}
			case MX_M_SYSCALL : {}
			case MX_M_SYSRET : {}
			case MX_M_SYSENTER : {}
			case MX_M_SYSEXIT : {
				_diInstruction.bStackKnown = false;
				break;
			}
			default : {
				for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
					const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
					if ( doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui32Parent == MX_R_RAX + 4 && (doOp.ui8Access & MX_DAS_WRITE) ) { _diInstruction.bStackKnown = false; }
				}
				break;
			}
		}
		if ( _diInstruction.i64StackChange ) {
			_diInstruction.ui32Effects |= (_diInstruction.i64StackChange < 0) ? MX_DEF_STACK_WRITE : MX_DEF_STACK_READ;
		}
		if ( _diInstruction.ui8Flow == MX_DFL_RETURN ) { _diInstruction.ui32Effects |= MX_DEF_STACK_READ; }
		if ( _ui8Level < MX_DDL_FULL ) { return; }

		const bool bZeroIdiom = (ui32Mnemonic == MX_M_XOR || ui32Mnemonic == MX_M_SUB) && _diInstruction.ui8ExplicitOperands == 2 &&
			_diInstruction.oOperands[0].ui8Kind == MX_DOK_REGISTER && _diInstruction.oOperands[1].ui8Kind == MX_DOK_REGISTER &&
			_diInstruction.oOperands[0].rRegister.ui32Id == _diInstruction.oOperands[1].rRegister.ui32Id;
		if ( bZeroIdiom || _sState.bZeroIdiom ) { _diInstruction.ui32Effects |= MX_DEF_CLEARS_REGISTERS | MX_DEF_DEPENDENCY_BREAKING; }
		for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
			const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind == MX_DOK_REGISTER ) {
				if ( I == _sState.ui8LowOp && _sState.ui8LowBits && (doOp.ui8Access & MX_DAS_READ) ) {
					AddRead( _diInstruction, Register( Gpr( doOp.rRegister.ui16Index, _sState.ui8LowBits, true ) ) );
				}
				else if ( (doOp.ui8Access & (MX_DAS_READ | MX_DAS_CONDITIONAL_READ)) && !bZeroIdiom ) { AddRead( _diInstruction, doOp.rRegister ); }
				if ( doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE) ) { AddWritten( _diInstruction, doOp.rRegister ); }
			}
			else if ( doOp.ui8Kind == MX_DOK_MEMORY && ui32Mnemonic != MX_M_UD0 && ui32Mnemonic != MX_M_UD1 &&
				!(ui32Mnemonic == MX_M_NOP && _diInstruction.ui32Opcode >= 0x0F19 && _diInstruction.ui32Opcode <= 0x0F1F) ) {
				if ( doOp.mMemory.rBase.Valid() && doOp.mMemory.rBase.ui8Class != MX_DRC_PROGRAM_COUNTER ) { AddRead( _diInstruction, doOp.mMemory.rBase ); }
				if ( doOp.mMemory.rIndex.Valid() ) { AddRead( _diInstruction, doOp.mMemory.rIndex ); }
				if ( doOp.mMemory.ui32Flags & MX_DMF_SEGMENT_OVERRIDE ) { AddRead( _diInstruction, doOp.mMemory.rSegment ); }
			}
		}
		const bool bRex = _sState.ui8Rex != 0;
		const uint32_t ui32Os = _sState.ui32OpSize;
		const uint32_t ui32As = _sState.ui32AddrSize;
		auto fR = [&]( uint32_t _ui32Index, uint32_t _ui32Bits ) { AddRead( _diInstruction, Register( Gpr( _ui32Index, _ui32Bits, bRex ) ) ); };
		auto fW = [&]( uint32_t _ui32Index, uint32_t _ui32Bits ) { AddWritten( _diInstruction, Register( Gpr( _ui32Index, _ui32Bits, bRex ) ) ); };
		const bool bByte = _diInstruction.ui8OperandCount && _diInstruction.oOperands[0].ui32SizeBits == 8;
		switch ( ui32Mnemonic ) {
			case MX_M_MUL : {}
			case MX_M_IMUL : {}
			case MX_M_DIV : {}
			case MX_M_IDIV : {
				if ( _diInstruction.ui8ExplicitOperands != 1 ) { break; }
				const bool bDiv = ui32Mnemonic == MX_M_DIV || ui32Mnemonic == MX_M_IDIV;
				if ( bByte ) {
					fR( 0, bDiv ? 16 : 8 );
					fW( 0, 16 );
				}
				else {
					fR( 0, ui32Os );
					if ( bDiv ) { fR( 2, ui32Os ); }
					fW( 0, ui32Os );
					fW( 2, ui32Os );
				}
				break;
			}
			case MX_M_CBW : { fR( 0, 8 ); fW( 0, 16 ); break; }
			case MX_M_CWDE : { fR( 0, 16 ); fW( 0, 32 ); break; }
			case MX_M_CDQE : { fR( 0, 32 ); fW( 0, 64 ); break; }
			case MX_M_CWD : { fR( 0, 16 ); fW( 2, 16 ); break; }
			case MX_M_CDQ : { fR( 0, 32 ); fW( 2, 32 ); break; }
			case MX_M_CQO : { fR( 0, 64 ); fW( 2, 64 ); break; }
			case MX_M_LAHF : { AddWritten( _diInstruction, Register( MX_R_AH ) ); break; }
			case MX_M_SAHF : { AddRead( _diInstruction, Register( MX_R_AH ) ); break; }
			case MX_M_SALC : { fW( 0, 8 ); break; }
			case MX_M_XLAT : { fW( 0, 8 ); break; }
			case MX_M_DAA : {}
			case MX_M_DAS : { fR( 0, 8 ); fW( 0, 8 ); break; }
			case MX_M_AAA : {}
			case MX_M_AAS : {}
			case MX_M_AAD : { fR( 0, 16 ); fW( 0, 16 ); break; }
			case MX_M_AAM : { fR( 0, 8 ); fW( 0, 16 ); break; }
			case MX_M_CPUID : {
				fR( 0, 32 );
				fR( 1, 32 );
				for ( uint32_t I = 0; I < 4; ++I ) { fW( I, _sState.ui32Mode == 64 ? 64 : 32 ); }
				break;
			}
			case MX_M_RDTSC : {}
			case MX_M_RDMSR : {}
			case MX_M_RDPMC : {}
			case MX_M_XGETBV : {}
			case MX_M_RDPKRU : {}
			case MX_M_RDTSCP : {
				if ( ui32Mnemonic != MX_M_RDTSC && ui32Mnemonic != MX_M_RDTSCP ) { fR( 1, 32 ); }
				fW( 0, _sState.ui32Mode == 64 ? 64 : 32 );
				fW( 2, _sState.ui32Mode == 64 ? 64 : 32 );
				if ( ui32Mnemonic == MX_M_RDTSCP ) { fW( 1, _sState.ui32Mode == 64 ? 64 : 32 ); }
				break;
			}
			case MX_M_WRMSR : {}
			case MX_M_XSETBV : {}
			case MX_M_WRPKRU : { fR( 0, 32 ); fR( 1, 32 ); fR( 2, 32 ); break; }
			case MX_M_MONITOR : {}
			case MX_M_MONITORX : { fR( 0, ui32As ); fR( 1, 32 ); fR( 2, 32 ); break; }
			case MX_M_MWAIT : {}
			case MX_M_MWAITX : { fR( 0, 32 ); fR( 1, 32 ); break; }
			case MX_M_MOVSB : {}
			case MX_M_MOVSW : {}
			case MX_M_MOVSD : {}
			case MX_M_MOVSQ : {}
			case MX_M_CMPSB : {}
			case MX_M_CMPSW : {}
			case MX_M_CMPSD : {}
			case MX_M_CMPSQ : { fR( 6, ui32As ); fR( 7, ui32As ); fW( 6, ui32As ); fW( 7, ui32As ); break; }
			case MX_M_STOSB : {}
			case MX_M_STOSW : {}
			case MX_M_STOSD : {}
			case MX_M_STOSQ : {}
			case MX_M_SCASB : {}
			case MX_M_SCASW : {}
			case MX_M_SCASD : {}
			case MX_M_SCASQ : {}
			case MX_M_INSB : {}
			case MX_M_INSW : {}
			case MX_M_INSD : { fR( 7, ui32As ); fW( 7, ui32As ); break; }
			case MX_M_LODSB : {}
			case MX_M_LODSW : {}
			case MX_M_LODSD : {}
			case MX_M_LODSQ : {}
			case MX_M_OUTSB : {}
			case MX_M_OUTSW : {}
			case MX_M_OUTSD : { fR( 6, ui32As ); fW( 6, ui32As ); break; }
			case MX_M_LOOP : {}
			case MX_M_LOOPE : {}
			case MX_M_LOOPNE : { fR( 1, ui32As ); fW( 1, ui32As ); break; }
			case MX_M_JCXZ : {}
			case MX_M_JECXZ : {}
			case MX_M_JRCXZ : { fR( 1, ui32As ); break; }
			case MX_M_CMPXCHG : {
				const uint32_t ui32Bits = _diInstruction.ui8OperandCount ? _diInstruction.oOperands[0].ui32SizeBits : ui32Os;
				fR( 0, ui32Bits );
				fW( 0, ui32Bits );
				break;
			}
			case MX_M_CMPXCHG8B : {}
			case MX_M_CMPXCHG16B : {
				const uint32_t ui32Bits = ui32Mnemonic == MX_M_CMPXCHG16B ? 64 : 32;
				fR( 0, ui32Bits );
				fR( 2, ui32Bits );
				fR( 1, ui32Bits );
				fR( 3, ui32Bits );
				fW( 0, ui32Bits );
				fW( 2, ui32Bits );
				break;
			}
			case MX_M_PUSHA : {}
			case MX_M_PUSHAD : {
				for ( uint32_t I = 0; I < 8; ++I ) { fR( I, ui32Os ); }
				break;
			}
			case MX_M_POPA : {}
			case MX_M_POPAD : {
				for ( uint32_t I = 0; I < 8; ++I ) {
					if ( I != 4 ) { fW( I, ui32Os ); }
				}
				break;
			}
			case MX_M_ENTER : { fR( 4, ui32StackBits ); fW( 4, ui32StackBits ); fR( 5, ui32Os ); fW( 5, ui32Os ); break; }
			case MX_M_LEAVE : { fW( 4, ui32StackBits ); fR( 5, ui32Os ); fW( 5, ui32Os ); break; }
			case MX_M_SYSCALL : {
				if ( _sState.ui32Mode == 64 ) {
					fW( 1, 64 );
					fW( 11, 64 );
				}
				else { fW( 1, 32 ); }
				break;
			}
			case MX_M_SYSENTER : { fW( 4, _sState.ui32Mode == 64 ? 64 : 32 ); break; }
			case MX_M_SYSRET : {
				fR( 1, ui32Os == 64 ? 64 : 32 );
				if ( _sState.ui32Mode == 64 ) { fR( 11, 32 ); }
				AddWritten( _diInstruction, Register( MX_R_CS ) );
				AddWritten( _diInstruction, Register( MX_R_SS ) );
				break;
			}
			case MX_M_SYSEXIT : {
				fR( 1, ui32Os == 64 ? 64 : 32 );
				fR( 2, ui32Os == 64 ? 64 : 32 );
				fW( 4, _sState.ui32Mode == 64 ? 64 : 32 );
				AddWritten( _diInstruction, Register( MX_R_CS ) );
				AddWritten( _diInstruction, Register( MX_R_SS ) );
				break;
			}
			case MX_M_IRET : {}
			case MX_M_IRETD : {}
			case MX_M_IRETQ : {
				fR( 4, ui32StackBits );
				fW( 4, ui32StackBits );
				AddWritten( _diInstruction, Register( MX_R_CS ) );
				if ( _sState.ui32Mode == 64 ) { AddWritten( _diInstruction, Register( MX_R_SS ) ); }
				break;
			}
			case MX_M_UMWAIT : {}
			case MX_M_TPAUSE : { fR( 0, 32 ); fR( 2, 32 ); break; }
			case MX_M_XBEGIN : { fW( 0, 32 ); break; }
			case MX_M_VMFUNC : { fR( 0, 32 ); fR( 1, 32 ); break; }
			case MX_M_VMRUN : {}
			case MX_M_VMLOAD : {}
			case MX_M_VMSAVE : { fR( 0, ui32As ); break; }
			case MX_M_ENCLS : {}
			case MX_M_ENCLU : {}
			case MX_M_ENCLV : {}
			case MX_M_PCONFIG : {
				for ( uint32_t I = 0; I < 4; ++I ) {
					fR( I, 32 );
					fW( I, 32 );
				}
				break;
			}
			case MX_M_RETF : {
				AddWritten( _diInstruction, Register( MX_R_CS ) );
				break;
			}
			case MX_M_LDS : {}
			case MX_M_LES : {}
			case MX_M_LFS : {}
			case MX_M_LGS : {}
			case MX_M_LSS : {
				static const uint8_t ui8Seg[5] = { uint8_t( MX_R_DS ), uint8_t( MX_R_ES ), uint8_t( MX_R_FS ), uint8_t( MX_R_GS ), uint8_t( MX_R_SS ) };
				AddWritten( _diInstruction, Register( ui8Seg[ui32Mnemonic == MX_M_LDS ? 0 : (ui32Mnemonic == MX_M_LES ? 1 : (ui32Mnemonic == MX_M_LFS ? 2 : (ui32Mnemonic == MX_M_LGS ? 3 : 4)))] ) );
				break;
			}
			case MX_M_GETSEC : { fR( 0, 32 ); break; }
			case MX_M_SMSW : {}
			case MX_M_LMSW : {
				AddRead( _diInstruction, Register( MX_R_CR0 ) );
				if ( ui32Mnemonic == MX_M_LMSW ) { AddWritten( _diInstruction, Register( MX_R_CR0 ) ); }
				break;
			}
			case MX_M_XSAVE : {}
			case MX_M_XSAVE64 : {}
			case MX_M_XSAVEOPT : {}
			case MX_M_XSAVEOPT64 : {}
			case MX_M_XSAVEC : {}
			case MX_M_XSAVEC64 : {}
			case MX_M_XSAVES : {}
			case MX_M_XSAVES64 : {}
			case MX_M_XRSTOR : {}
			case MX_M_XRSTOR64 : {}
			case MX_M_XRSTORS : {}
			case MX_M_XRSTORS64 : { fR( 0, 32 ); fR( 2, 32 ); break; }
			case MX_M_CLTS : {
				AddRead( _diInstruction, Register( MX_R_CR0 ) );
				AddWritten( _diInstruction, Register( MX_R_CR0 ) );
				break;
			}
			case MX_M_MULX : { fR( 2, _sState.ui32OpSize ); break; }
			default : {
				if ( _sState.psSimd ) { SimdRegisters( _sState, _diInstruction ); }
				else { X87Registers( _diInstruction ); }
				break;
			}
		}
		if ( _diInstruction.ui8Flow == MX_DFL_REPEAT ) {
			fR( 1, ui32As );
			fW( 1, ui32As );
		}
		if ( (_diInstruction.i64StackChange && ui32Mnemonic != MX_M_ENTER) || _diInstruction.ui8Flow == MX_DFL_RETURN ) {
			fR( 4, ui32StackBits );
			fW( 4, ui32StackBits );
		}
		if ( _diInstruction.ui64FlagsRead ) { AddRead( _diInstruction, Register( MX_R_RFLAGS ) ); }
		if ( _diInstruction.ui64FlagsWritten ) { AddWritten( _diInstruction, Register( MX_R_RFLAGS ) ); }
		if ( _sState.ui32Mode == 64 ) {
			for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount; ++I ) {
				MX_DIS_REGISTER & drReg = _diInstruction.rWritten[I];
				if ( drReg.ui32Id >= MX_R_EAX && drReg.ui32Id < MX_R_EAX + 16 ) { drReg = Register( drReg.ui32Parent ); }
			}
			uint8_t ui8Out = 0;
			for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount; ++I ) {
				bool bDup = false;
				for ( uint8_t J = 0; J < ui8Out; ++J ) {
					if ( _diInstruction.rWritten[J].ui32Id == _diInstruction.rWritten[I].ui32Id ) { bDup = true; }
				}
				if ( !bDup ) { _diInstruction.rWritten[ui8Out++] = _diInstruction.rWritten[I]; }
			}
			_diInstruction.ui8WrittenCount = ui8Out;
		}
	}

	/**
	 * Decodes a SIMD instruction from the SIMD table, once its prefixes, escapes, and opcode byte have been read.
	 *
	 * \param _sState The decoding state.
	 * \param _ui32Map The MX_SIMD_MAPS map.
	 * \param _ui8Opcode The opcode byte.
	 * \param _oOp Receives the opcode flags.
	 * \param _bDone Set to true when the instruction has been decoded.
	 * \param _diInstruction The instruction.
	 * \return Returns true if the encoding is valid.
	 **/
	bool CDisasmX86::DecodeSimd( MX_STATE &_sState, uint32_t _ui32Map, uint8_t _ui8Opcode, MX_OPCODE &_oOp, bool &_bDone, MX_DIS_INSTRUCTION &_diInstruction ) const {
		_bDone = true;
		_oOp.ui16Mnemonic = MX_M_INVALID;
		_oOp.ui16Flags = MX_OF_SIMD;
		std::memset( _oOp.ui8Operands, MX_OT_NONE, sizeof( _oOp.ui8Operands ) );
		if ( _ui32Map >= MX_SM_TOTAL ) { return false; }
		if ( _ui32Map <= MX_SM_LEG_0F3A ) { _sState.ui8Encoding = 0; }
		uint8_t ui8Opcode = _ui8Opcode;
		if ( _ui32Map == MX_SM_3DNOW ) {
			_sState.ui8Encoding = 4;
			if ( !ReadModRm( _sState ) ) { return false; }
			if ( _sState.ui8Mod != 3 && !ReadAddress( _sState ) ) { return false; }
			if ( !_sState.Byte( ui8Opcode ) ) { return false; }
		}
		const uint32_t ui32Slot = _ui32Map * 256 + ui8Opcode;
		const uint32_t ui32First = m_ui16SimdIndex[ui32Slot];
		const uint32_t ui32End = m_ui16SimdIndex[ui32Slot+1];
		if ( ui32First >= ui32End || ui32End > MX_SIMD_TOTAL ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			return false;
		}
		if ( _ui32Map != MX_SM_3DNOW && SimdHasModRm( m_sSimd[ui32First] ) ) {
			if ( !ReadModRm( _sState ) ) { return false; }
		}
		const MX_SIMD * psEntry = FindSimd( _sState, _ui32Map, ui8Opcode, _sState.ui8ModRm );
		if ( !psEntry ) {
			if ( _sState.bModRm && _sState.ui8Mod != 3 ) { ReadAddress( _sState ); }
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			return false;
		}
		if ( _sState.bModRm && _sState.ui8Mod != 3 && !ReadAddress( _sState ) ) { return false; }

		const MX_SIMD & sEntry = (*psEntry);
		bool bUsesV = false, bVsib = false, bMem = false;
		for ( uint32_t I = 0; I < 5; ++I ) {
			switch ( sEntry.ui8Operands[I] ) {
				case MX_SO_H_X : {}
				case MX_SO_H_Y : {}
				case MX_SO_H_Z : {}
				case MX_SO_HP3_X : {}
				case MX_SO_HP3_Z : {}
				case MX_SO_K_V : {}
				case MX_SO_B_D : {}
				case MX_SO_B_Q : {}
				case MX_SO_T_V : {
					bUsesV = true;
					break;
				}
				case MX_SO_VSIB_DX : {}
				case MX_SO_VSIB_DY : {}
				case MX_SO_VSIB_DZ : {}
				case MX_SO_VSIB_QX : {}
				case MX_SO_VSIB_QY : {}
				case MX_SO_VSIB_QZ : {
					bVsib = true;
					bMem = true;
					break;
				}
				case MX_SO_M : {}
				case MX_SO_MSIB : {
					bMem = true;
					break;
				}
				default : {
					if ( _sState.bModRm && _sState.ui8Mod != 3 && (sEntry.ui8Operands[I] == MX_SO_W_X || sEntry.ui8Operands[I] == MX_SO_W_Y ||
						sEntry.ui8Operands[I] == MX_SO_W_Z || sEntry.ui8Operands[I] == MX_SO_Q || sEntry.ui8Operands[I] == MX_SO_K_E ||
						sEntry.ui8Operands[I] == MX_SO_E_D || sEntry.ui8Operands[I] == MX_SO_E_Q) ) { bMem = true; }
					break;
				}
			}
		}
		if ( _sState.ui8Encoding >= 1 && _sState.ui8Encoding <= 3 ) {
			if ( !bUsesV && (_sState.ui8VexVRaw != 0 || (_sState.ui8EvexVp && !bVsib)) ) {
				_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
				return false;
			}
			for ( uint32_t I = 0; I < 5; ++I ) {
				if ( (sEntry.ui8Operands[I] == MX_SO_K_R || sEntry.ui8Operands[I] == MX_SO_K_P1) && (_sState.ui8EvexRp || (_sState.ui8Rex & 0x04)) ) {
					_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
					return false;
				}
			}
		}
		if ( _sState.ui8Encoding == 2 ) {
			bool bBad = false;
			if ( _sState.ui8Aaa && !(sEntry.ui16Flags & MX_SF_MASK) ) { bBad = true; }
			if ( !_sState.ui8Aaa && (sEntry.ui16Flags & MX_SF_MASK_REQUIRED) ) { bBad = true; }
			if ( _sState.bEvexZ && (!(sEntry.ui16Flags & MX_SF_ZEROING) || !_sState.ui8Aaa) ) { bBad = true; }
			if ( _sState.bEvexB ) {
				if ( bMem ) {
					if ( !(sEntry.ui16Flags & MX_SF_BROADCAST) ) { bBad = true; }
				}
				else if ( !(sEntry.ui16Flags & (MX_SF_ROUNDING | MX_SF_SAE)) ) { bBad = true; }
			}
			if ( _sState.ui8L == 3 && !(_sState.bEvexB && !bMem && (sEntry.ui16Flags & (MX_SF_ROUNDING | MX_SF_SAE))) ) { bBad = true; }
			for ( uint32_t I = 0; I < 5; ++I ) {
				if ( (sEntry.ui8Operands[I] == MX_SO_G_D || sEntry.ui8Operands[I] == MX_SO_G_Q) && _sState.ui8EvexRp ) { bBad = true; }
			}
			if ( bBad ) {
				_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
				return false;
			}
		}
		if ( bVsib && (!_sState.bSib || _sState.ui32AddrSize == 16) ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			return false;
		}

		_oOp.ui16Mnemonic = sEntry.ui16Mnemonic;
		if ( Semantics( sEntry.ui16Mnemonic ).ui64Groups & MX_DG_PRIVILEGED ) { _oOp.ui16Flags |= MX_OF_PRIV; }
		_sState.psSimd = psEntry;
		_diInstruction.ui32Mnemonic = sEntry.ui16Mnemonic;
		if ( _sState.ui8Encoding == 0 ) {
			for ( uint8_t I = _diInstruction.ui8PrefixCount; I--; ) {
				MX_DIS_PREFIX & dpPrefix = _diInstruction.pPrefixes[I];
				const bool bRep = dpPrefix.ui8Kind == MX_DPK_REP || dpPrefix.ui8Kind == MX_DPK_REPNE;
				if ( (_sState.ui8LastRep && bRep && dpPrefix.ui32Value == _sState.ui8LastRep) || (!_sState.ui8LastRep && _sState.bOpSize && dpPrefix.ui8Kind == MX_DPK_OPERAND_SIZE) ) {
					if ( sEntry.ui8Prefix != 0 && sEntry.ui8Prefix != 4 ) { dpPrefix.ui8Kind = MX_DPK_MANDATORY; }
					break;
				}
			}
		}
		if ( !BuildSimdOperands( _sState, sEntry, _diInstruction ) ) {
			if ( !_diInstruction.ui32Errors ) { _diInstruction.ui32Errors |= MX_DER_BAD_OPERAND; }
			return false;
		}
		if ( _sState.bEvexZ && _diInstruction.ui8OperandCount && _diInstruction.oOperands[0].ui8Kind == MX_DOK_MEMORY ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPERAND;
			return false;
		}
		return true;
	}

	/**
	 * Finds the SIMD table entry that matches the decoding state.
	 *
	 * \param _sState The decoding state (ModRM.mod, reg, and rm must be known if the entries use them).
	 * \param _ui32Map The MX_SIMD_MAPS map.
	 * \param _ui8Opcode The opcode byte.
	 * \param _ui8ModRm The ModRM byte, if there is one.
	 * \return Returns the entry, or nullptr.
	 **/
	const CDisasmX86::MX_SIMD * CDisasmX86::FindSimd( const MX_STATE &_sState, uint32_t _ui32Map, uint8_t _ui8Opcode, uint8_t _ui8ModRm ) {
		if ( _ui32Map >= MX_SM_TOTAL ) { return nullptr; }
		const uint32_t ui32Slot = _ui32Map * 256 + _ui8Opcode;
		const uint32_t ui32First = m_ui16SimdIndex[ui32Slot];
		const uint32_t ui32End = m_ui16SimdIndex[ui32Slot+1];
		const uint16_t ui16Mode = _sState.ui32Mode == 64 ? uint16_t( MX_SF_MODE64 ) : (_sState.ui32Mode == 32 ? uint16_t( MX_SF_MODE32 ) : uint16_t( MX_SF_MODE16 ));
		uint8_t ui8Pp;
		uint8_t ui8W;
		if ( _sState.ui8Encoding == 0 || _sState.ui8Encoding == 4 ) {
			ui8Pp = _sState.ui8LastRep == 0xF3 ? 2 : (_sState.ui8LastRep == 0xF2 ? 3 : (_sState.bOpSize ? 1 : 0));
			ui8W = _sState.RexW() ? 1 : 0;
		}
		else {
			ui8Pp = _sState.ui8Pp;
			ui8W = _sState.ui8VexW;
		}
		const uint8_t ui8Mod = uint8_t( _ui8ModRm >> 6 );
		const uint8_t ui8Reg = uint8_t( (_ui8ModRm >> 3) & 7 );
		const uint8_t ui8Rm = uint8_t( _ui8ModRm & 7 );
		for ( uint32_t I = ui32First; I < ui32End && I < MX_SIMD_TOTAL; ++I ) {
			const MX_SIMD & sEntry = m_sSimd[I];
			if ( !(sEntry.ui16Flags & ui16Mode) ) { continue; }
			if ( sEntry.ui8Prefix != 4 && sEntry.ui8Prefix != ui8Pp ) { continue; }
			if ( sEntry.ui8W < 2 && sEntry.ui8W != ui8W ) { continue; }
			if ( sEntry.ui8W == 3 && _sState.ui32Mode == 64 && ui8W != 0 ) { continue; }
			if ( _sState.ui8Encoding == 2 && _sState.bEvexB && ui8Mod == 3 && !(sEntry.ui16Flags & (MX_SF_ROUNDING | MX_SF_SAE)) ) { continue; }
			if ( sEntry.ui8L != 0xFF ) {
				uint8_t ui8L = _sState.ui8L;
				if ( _sState.ui8Encoding == 2 && _sState.bEvexB && ui8Mod == 3 && (sEntry.ui16Flags & (MX_SF_ROUNDING | MX_SF_SAE)) ) { ui8L = 2; }
				if ( sEntry.ui8L != ui8L ) { continue; }
			}
			const bool bModRm = SimdHasModRm( sEntry );
			if ( bModRm ) {
				if ( sEntry.ui8Reg != 0xFF && sEntry.ui8Reg != ui8Reg ) { continue; }
				if ( sEntry.ui8Rm != 0xFF && (ui8Mod != 3 || sEntry.ui8Rm != ui8Rm) ) { continue; }
				bool bOk = true;
				for ( uint32_t J = 0; J < 5 && bOk; ++J ) {
					switch ( sEntry.ui8Operands[J] ) {
						case MX_SO_M : {}
						case MX_SO_MSIB : {}
						case MX_SO_VSIB_DX : {}
						case MX_SO_VSIB_DY : {}
						case MX_SO_VSIB_DZ : {}
						case MX_SO_VSIB_QX : {}
						case MX_SO_VSIB_QY : {}
						case MX_SO_VSIB_QZ : {
							if ( ui8Mod == 3 ) { bOk = false; }
							break;
						}
						case MX_SO_U_X : {}
						case MX_SO_U_Y : {}
						case MX_SO_U_Z : {}
						case MX_SO_N : {}
						case MX_SO_K_M : {}
						case MX_SO_R_D : {}
						case MX_SO_R_Q : {}
						case MX_SO_T_M : {
							if ( ui8Mod != 3 ) { bOk = false; }
							break;
						}
						default : { break; }
					}
				}
				if ( !bOk ) { continue; }
			}
			return &sEntry;
		}
		return nullptr;
	}

	/**
	 * Determines whether a SIMD encoding has a ModRM byte.
	 *
	 * \param _sEntry The entry.
	 * \return Returns true if the encoding has a ModRM byte.
	 **/
	bool CDisasmX86::SimdHasModRm( const MX_SIMD &_sEntry ) {
		if ( _sEntry.ui8Reg != 0xFF || _sEntry.ui8Rm != 0xFF ) { return true; }
		for ( uint32_t I = 0; I < 5; ++I ) {
			switch ( _sEntry.ui8Operands[I] ) {
				case MX_SO_NONE : {}
				case MX_SO_IB : {}
				case MX_SO_ID : {}
				case MX_SO_I4 : {}
				case MX_SO_RDI : { break; }
				default : { return true; }
			}
		}
		return false;
	}

	/**
	 * Builds the operands of a SIMD instruction.
	 *
	 * \param _sState The decoding state.
	 * \param _sEntry The entry.
	 * \param _diInstruction The instruction.
	 * \return Returns false if an operand is invalid.
	 **/
	bool CDisasmX86::BuildSimdOperands( MX_STATE &_sState, const MX_SIMD &_sEntry, MX_DIS_INSTRUCTION &_diInstruction ) const {
		const bool b64 = _sState.ui32Mode == 64;
		const bool bEvex = _sState.ui8Encoding == 2;
		const bool bMemForm = _sState.bModRm && _sState.ui8Mod != 3;
		const uint32_t ui32RegIdx = uint32_t( _sState.ui8Reg ) | (uint32_t( _sState.ui8EvexRp ) << 4);
		const uint32_t ui32VIdx = uint32_t( _sState.ui8VexV ) | (uint32_t( _sState.ui8EvexVp ) << 4);
		const uint32_t ui32RmIdx = uint32_t( _sState.ui8Rm ) | (bEvex ? (uint32_t( _sState.ui8EvexX ) << 4) : 0);
		const MX_SIMD_MEMORY & smMem = m_smSimdMemory[_sEntry.ui8Memory < MX_SMS_TOTAL ? _sEntry.ui8Memory : 0];
		const MX_SIMD_MEMORY & smBcst = m_smSimdMemory[_sEntry.ui8Broadcast < MX_SMS_TOTAL ? _sEntry.ui8Broadcast : 0];
		const bool bBroadcast = bEvex && _sState.bEvexB && bMemForm && (_sEntry.ui16Flags & MX_SF_BROADCAST);
		const uint16_t ui16Access = bMemForm ? _sEntry.ui16AccessMem : _sEntry.ui16AccessReg;
		static const uint8_t ui8AccessMap[8] = { MX_DAS_NONE, MX_DAS_READ, MX_DAS_WRITE, MX_DAS_READ_WRITE, MX_DAS_CONDITIONAL_READ, MX_DAS_CONDITIONAL_WRITE,
			uint8_t( MX_DAS_READ | MX_DAS_CONDITIONAL_WRITE ), MX_DAS_NONE };

		auto fVec = [&]( uint32_t _ui32Index, uint32_t _ui32Bits ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			const uint32_t ui32Base = _ui32Bits == 512 ? uint32_t( MX_R_ZMM0 ) : (_ui32Bits == 256 ? uint32_t( MX_R_YMM0 ) : uint32_t( MX_R_XMM0 ));
			doOp.rRegister = Register( ui32Base + (_ui32Index & 31) );
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = smMem.ui16ElementBits ? smMem.ui8DataKind : uint8_t( MX_DDK_UINT );
			doOp.ui32ElementBits = smMem.ui16ElementBits;
			if ( smMem.ui16ElementBits ) { doOp.ui16Elements = uint16_t( _ui32Bits / smMem.ui16ElementBits ); }
			return doOp;
		};
		auto fReg = [&]( uint32_t _ui32Id, uint32_t _ui32Bits ) {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_REGISTER;
			doOp.rRegister = Register( _ui32Id );
			doOp.ui32SizeBits = _ui32Bits;
			doOp.ui8DataKind = MX_DDK_UINT;
			return doOp;
		};
		auto fMem = [&]() {
			MX_DIS_OPERAND doOp;
			doOp.ui8Kind = MX_DOK_MEMORY;
			doOp.mMemory = _sState.mMemory;
			if ( bEvex && _sState.ui8Mod == 1 && _sState.ui8DispBytes == 1 ) {
				const uint32_t ui32Shift = bBroadcast ? uint32_t( _sEntry.ui8Tuple >> 4 ) : uint32_t( _sEntry.ui8Tuple & 0x0F );
				doOp.mMemory.i64Displacement = int64_t( uint64_t( doOp.mMemory.i64Displacement ) << ui32Shift );
			}
			if ( bBroadcast ) {
				doOp.ui32SizeBits = smBcst.ui16Bits;
				doOp.ui32ElementBits = smBcst.ui16ElementBits;
				doOp.ui8DataKind = smBcst.ui8DataKind;
				doOp.ui32Flags |= MX_DOF_BROADCAST;
				uint32_t ui32Vector = 128;
				for ( uint32_t I = 0; I < 5; ++I ) {
					const uint8_t ui8T = _sEntry.ui8Operands[I];
					if ( ui8T == MX_SO_W_Y ) { ui32Vector = 256; }
					else if ( ui8T == MX_SO_W_Z ) { ui32Vector = 512; }
				}
				if ( smBcst.ui16ElementBits ) {
					doOp.ui8Broadcast = uint8_t( ui32Vector / smBcst.ui16ElementBits );
					doOp.ui16Elements = doOp.ui8Broadcast;
				}
			}
			else {
				doOp.ui32SizeBits = smMem.ui16Bits;
				doOp.ui32ElementBits = smMem.ui16ElementBits;
				doOp.ui8DataKind = smMem.ui8DataKind;
				if ( smMem.ui16ElementBits ) { doOp.ui16Elements = uint16_t( smMem.ui16Bits / smMem.ui16ElementBits ); }
			}
			doOp.ui8EncodedOffset = _sState.ui8DispBytes ? _sState.ui8DispPos : 0;
			doOp.ui8EncodedBytes = _sState.ui8DispBytes;
			if ( doOp.mMemory.rBase.Valid() || doOp.mMemory.rIndex.Valid() ) { doOp.ui32Flags |= MX_DOF_INDEXED; }
			return doOp;
		};
		auto fVsib = [&]( uint32_t _ui32IndexBits ) {
			MX_DIS_OPERAND doOp = fMem();
			const uint32_t ui32Index = ((_sState.ui8Sib >> 3) & 7) | ((_sState.ui8Rex & 0x02) << 2) | (uint32_t( _sState.ui8EvexVp ) << 4);
			const uint32_t ui32Base = _ui32IndexBits == 512 ? uint32_t( MX_R_ZMM0 ) : (_ui32IndexBits == 256 ? uint32_t( MX_R_YMM0 ) : uint32_t( MX_R_XMM0 ));
			doOp.mMemory.rIndex = Register( ui32Base + (ui32Index & 31) );
			doOp.mMemory.ui8Scale = uint8_t( 1U << (_sState.ui8Sib >> 6) );
			if ( doOp.mMemory.ui32Flags & MX_DMF_ABSOLUTE ) {
				doOp.mMemory.ui32Flags &= ~uint32_t( MX_DMF_ABSOLUTE );
				if ( doOp.mMemory.ui8DisplacementBytes ) { doOp.mMemory.i64Displacement = SignExtend( uint64_t( doOp.mMemory.i64Displacement ), doOp.mMemory.ui8DisplacementBytes * 8 ); }
			}
			doOp.mMemory.ui32Flags |= MX_DMF_INDEX;
			doOp.ui32Flags |= MX_DOF_INDEXED;
			return doOp;
		};
		auto fImmByte = [&]() {
			if ( !_sState.bImmByte ) {
				_sState.bImmByte = true;
				_sState.Byte( _sState.ui8ImmByte );
			}
			return _sState.ui8ImmByte;
		};

		for ( uint32_t I = 0; I < 5; ++I ) {
			const uint8_t ui8T = _sEntry.ui8Operands[I];
			if ( ui8T == MX_SO_NONE ) { break; }
			MX_DIS_OPERAND doOp;
			switch ( ui8T ) {
				case MX_SO_K_R : {}
				case MX_SO_K_P1 : {}
				case MX_SO_T_R : {
					if ( (_sState.ui8Reg & 8) || _sState.ui8EvexRp ) { return false; }
					break;
				}
				case MX_SO_K_V : {}
				case MX_SO_T_V : {
					if ( (_sState.ui8VexV & 8) || _sState.ui8EvexVp ) { return false; }
					break;
				}
				case MX_SO_T_M : {
					if ( _sState.ui8Rm & 8 ) { return false; }
					break;
				}
				default : { break; }
			}
			switch ( ui8T ) {
				case MX_SO_V_X : { doOp = fVec( ui32RegIdx, 128 ); break; }
				case MX_SO_V_Y : { doOp = fVec( ui32RegIdx, 256 ); break; }
				case MX_SO_V_Z : { doOp = fVec( ui32RegIdx, 512 ); break; }
				case MX_SO_H_X : { doOp = fVec( ui32VIdx, 128 ); break; }
				case MX_SO_H_Y : { doOp = fVec( ui32VIdx, 256 ); break; }
				case MX_SO_H_Z : { doOp = fVec( ui32VIdx, 512 ); break; }
				case MX_SO_HP3_X : { doOp = fVec( ui32VIdx, 128 ); break; }
				case MX_SO_HP3_Z : { doOp = fVec( ui32VIdx, 512 ); break; }
				case MX_SO_W_X : {}
				case MX_SO_W_Y : {}
				case MX_SO_W_Z : {
					if ( bMemForm ) { doOp = fMem(); }
					else { doOp = fVec( ui32RmIdx, ui8T == MX_SO_W_X ? 128 : (ui8T == MX_SO_W_Y ? 256 : 512) ); }
					break;
				}
				case MX_SO_U_X : { doOp = fVec( ui32RmIdx, 128 ); break; }
				case MX_SO_U_Y : { doOp = fVec( ui32RmIdx, 256 ); break; }
				case MX_SO_U_Z : { doOp = fVec( ui32RmIdx, 512 ); break; }
				case MX_SO_L_X : {}
				case MX_SO_L5_X : { doOp = fVec( uint32_t( fImmByte() >> 4 ) & (b64 ? 15 : 7), 128 ); break; }
				case MX_SO_L_Y : {}
				case MX_SO_L5_Y : { doOp = fVec( uint32_t( fImmByte() >> 4 ) & (b64 ? 15 : 7), 256 ); break; }
				case MX_SO_P : { doOp = fReg( MX_R_MM0 + (_sState.ui8Reg & 7), 64 ); break; }
				case MX_SO_Q : {
					doOp = bMemForm ? fMem() : fReg( MX_R_MM0 + (_sState.ui8Rm & 7), 64 );
					break;
				}
				case MX_SO_N : { doOp = fReg( MX_R_MM0 + (_sState.ui8Rm & 7), 64 ); break; }
				case MX_SO_K_R : { doOp = fReg( MX_R_K0 + (_sState.ui8Reg & 7), 64 ); break; }
				case MX_SO_K_P1 : { doOp = fReg( MX_R_K0 + (_sState.ui8Reg & 7), 64 ); break; }
				case MX_SO_K_V : { doOp = fReg( MX_R_K0 + (_sState.ui8VexV & 7), 64 ); break; }
				case MX_SO_K_M : { doOp = fReg( MX_R_K0 + (_sState.ui8Rm & 7), 64 ); break; }
				case MX_SO_K_E : {
					doOp = bMemForm ? fMem() : fReg( MX_R_K0 + (_sState.ui8Rm & 7), 64 );
					break;
				}
				case MX_SO_G_D : { doOp = fReg( Gpr( _sState.ui8Reg, 32, true ), 32 ); break; }
				case MX_SO_G_Q : { doOp = fReg( Gpr( _sState.ui8Reg, 64, true ), 64 ); break; }
				case MX_SO_E_D : {
					doOp = bMemForm ? fMem() : fReg( Gpr( _sState.ui8Rm, 32, true ), 32 );
					break;
				}
				case MX_SO_E_Q : {
					doOp = bMemForm ? fMem() : fReg( Gpr( _sState.ui8Rm, 64, true ), 64 );
					break;
				}
				case MX_SO_B_D : { doOp = fReg( Gpr( _sState.ui8VexV, 32, true ), 32 ); break; }
				case MX_SO_B_Q : { doOp = fReg( Gpr( _sState.ui8VexV, 64, true ), 64 ); break; }
				case MX_SO_R_D : { doOp = fReg( Gpr( _sState.ui8Rm, 32, true ), 32 ); break; }
				case MX_SO_R_Q : { doOp = fReg( Gpr( _sState.ui8Rm, 64, true ), 64 ); break; }
				case MX_SO_T_R : { doOp = fReg( MX_R_TMM0 + (_sState.ui8Reg & 7), 8192 ); break; }
				case MX_SO_T_M : { doOp = fReg( MX_R_TMM0 + (_sState.ui8Rm & 7), 8192 ); break; }
				case MX_SO_T_V : { doOp = fReg( MX_R_TMM0 + (_sState.ui8VexV & 7), 8192 ); break; }
				case MX_SO_M : {}
				case MX_SO_MSIB : {
					if ( !bMemForm ) { return false; }
					doOp = fMem();
					break;
				}
				case MX_SO_VSIB_DX : {}
				case MX_SO_VSIB_QX : { doOp = fVsib( 128 ); break; }
				case MX_SO_VSIB_DY : {}
				case MX_SO_VSIB_QY : { doOp = fVsib( 256 ); break; }
				case MX_SO_VSIB_DZ : {}
				case MX_SO_VSIB_QZ : { doOp = fVsib( 512 ); break; }
				case MX_SO_IB : {}
				case MX_SO_ID : {
					const uint32_t ui32Bytes = ui8T == MX_SO_ID ? 4 : 1;
					doOp.ui8Kind = MX_DOK_IMMEDIATE;
					doOp.ui8EncodedOffset = uint8_t( _sState.sPos );
					uint64_t ui64V = 0;
					_sState.Value( ui32Bytes, ui64V );
					doOp.ui8EncodedBytes = uint8_t( ui32Bytes );
					doOp.ui8ValueBytes = uint8_t( ui32Bytes );
					doOp.ui64Value = ui64V;
					doOp.ui32SizeBits = ui32Bytes * 8;
					doOp.ui8DataKind = MX_DDK_UINT;
					if ( !ui64V ) { doOp.ui32Flags |= MX_DOF_ZERO; }
					break;
				}
				case MX_SO_I4 : {
					doOp.ui8Kind = MX_DOK_IMMEDIATE;
					doOp.ui8EncodedOffset = uint8_t( _sState.sPos ? _sState.sPos - 1 : 0 );
					doOp.ui64Value = fImmByte() & 0x0F;
					doOp.ui8EncodedBytes = 1;
					doOp.ui8ValueBytes = 1;
					doOp.ui32SizeBits = 4;
					doOp.ui8DataKind = MX_DDK_UINT;
					if ( !doOp.ui64Value ) { doOp.ui32Flags |= MX_DOF_ZERO; }
					break;
				}
				case MX_SO_RDI : {
					doOp.ui8Kind = MX_DOK_MEMORY;
					doOp.ui32SizeBits = smMem.ui16Bits;
					doOp.ui8DataKind = smMem.ui8DataKind;
					doOp.mMemory.ui16AddressBits = uint16_t( _sState.ui32AddrSize );
					doOp.mMemory.rBase = Register( Gpr( 7, _sState.ui32AddrSize, true ) );
					doOp.mMemory.ui32Flags = MX_DMF_BASE;
					const uint32_t ui32Seg = _sState.ui32Segment != MX_DV_NO_REGISTER ? _sState.ui32Segment : uint32_t( MX_R_DS );
					doOp.mMemory.rSegment = Register( ui32Seg );
					if ( _sState.ui32Segment != MX_DV_NO_REGISTER ) { doOp.mMemory.ui32Flags |= MX_DMF_SEGMENT_OVERRIDE; }
					if ( ui32Seg == MX_R_DS ) { doOp.mMemory.ui32Flags |= MX_DMF_DEFAULT_SEGMENT; }
					doOp.ui32Flags |= MX_DOF_IMPLICIT | MX_DOF_INDEXED;
					break;
				}
				default : {
					_diInstruction.ui32Errors |= MX_DER_INTERNAL;
					return false;
				}
			}
			doOp.ui8Access = ui8AccessMap[(ui16Access>>(I*3))&7];
			if ( doOp.ui8Kind == MX_DOK_REGISTER && (doOp.rRegister.ui8Class == MX_DRC_GENERAL || doOp.rRegister.ui8Class == MX_DRC_STACK_POINTER) &&
				(_sEntry.ui8Implicit == MX_SI_LOW8 || _sEntry.ui8Implicit == MX_SI_LOW16) &&
				(doOp.ui8Access & MX_DAS_READ) ) {
				_sState.ui8LowOp = _diInstruction.ui8OperandCount;
				_sState.ui8LowBits = _sEntry.ui8Implicit == MX_SI_LOW8 ? 8 : 16;
			}
			AddOperand( _diInstruction, doOp );
		}
		if ( _sState.bTruncated ) {
			_diInstruction.ui32Errors |= MX_DER_TRUNCATED;
			return false;
		}
		if ( _sEntry.ui8Implicit == MX_SI_XMM0_R ) {
			MX_DIS_OPERAND doOp = fVec( 0, 128 );
			doOp.ui8Access = MX_DAS_READ;
			AddOperand( _diInstruction, doOp );
		}
		const uint8_t ui8Explicit = _diInstruction.ui8OperandCount;
		if ( !ui8Explicit ) {
			_diInstruction.ui8ExplicitOperands = 0;
			return true;
		}

		if ( (_sEntry.ui16Flags & (MX_SF_UNIQUE | MX_SF_UNIQUE_DEST)) && ui8Explicit ) {
			uint32_t ui32Regs[8];
			uint32_t ui32Count = 0;
			for ( uint8_t I = 0; I < ui8Explicit; ++I ) {
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
				if ( doOp.ui8Kind == MX_DOK_REGISTER && (doOp.rRegister.ui8Class == MX_DRC_VECTOR || doOp.rRegister.ui8Class == MX_DRC_TILE ||
					doOp.rRegister.ui8Class == MX_DRC_MASK) ) {
					ui32Regs[ui32Count++] = (uint32_t( doOp.rRegister.ui8Class ) << 8) | doOp.rRegister.ui16Index;
				}
				else if ( doOp.ui8Kind == MX_DOK_MEMORY && doOp.mMemory.rIndex.Valid() && doOp.mMemory.rIndex.ui8Class == MX_DRC_VECTOR ) {
					ui32Regs[ui32Count++] = (uint32_t( MX_DRC_VECTOR ) << 8) | doOp.mMemory.rIndex.ui16Index;
				}
			}
			for ( uint32_t I = 0; I < ui32Count; ++I ) {
				for ( uint32_t J = I + 1; J < ui32Count; ++J ) {
					if ( ui32Regs[I] != ui32Regs[J] ) { continue; }
					if ( (_sEntry.ui16Flags & MX_SF_UNIQUE) || I == 0 ) {
						_diInstruction.ui32Errors |= MX_DER_BAD_OPERAND;
						return false;
					}
				}
			}
		}

		if ( _sEntry.ui16Flags & MX_SF_ZERO_IDIOM ) {
			const uint8_t ui8A = _sState.ui8Encoding == 0 ? 0 : 1;
			const uint8_t ui8B = uint8_t( ui8A + 1 );
			if ( ui8B < ui8Explicit && _diInstruction.oOperands[ui8A].ui8Kind == MX_DOK_REGISTER && _diInstruction.oOperands[ui8B].ui8Kind == MX_DOK_REGISTER &&
				_diInstruction.oOperands[ui8A].rRegister.ui32Id == _diInstruction.oOperands[ui8B].rRegister.ui32Id ) {
				_sState.bZeroIdiom = true;
				_diInstruction.oOperands[0].ui8Access = MX_DAS_WRITE;
				_diInstruction.oOperands[ui8A].ui8Access = (ui8A == 0) ? uint8_t( MX_DAS_WRITE ) : uint8_t( MX_DAS_NONE );
				_diInstruction.oOperands[ui8B].ui8Access = MX_DAS_NONE;
			}
		}
		if ( bEvex && _sState.ui8Aaa ) {
			MX_DIS_OPERAND & doDst = _diInstruction.oOperands[0];
			doDst.rMask = Register( MX_R_K0 + _sState.ui8Aaa );
			doDst.ui32Flags |= MX_DOF_MASKED;
			if ( _sState.bEvexZ ) { doDst.ui32Flags |= MX_DOF_ZEROING; }
			else if ( _sEntry.ui16Flags & (MX_SF_MASK_REQUIRED | MX_SF_MASK_SELECTS) ) {}
			else if ( doDst.ui8Kind == MX_DOK_MEMORY ) {
				if ( doDst.ui8Access & MX_DAS_WRITE ) { doDst.ui8Access = uint8_t( (doDst.ui8Access & ~MX_DAS_WRITE) | MX_DAS_CONDITIONAL_WRITE ); }
			}
			else if ( doDst.ui8Kind == MX_DOK_REGISTER && doDst.rRegister.ui8Class == MX_DRC_VECTOR && (doDst.ui8Access & MX_DAS_WRITE) ) {
				if ( doDst.ui32SizeBits == 512 ) { doDst.ui8Access = uint8_t( MX_DAS_READ | MX_DAS_CONDITIONAL_WRITE ); }
				else { doDst.ui8Access = MX_DAS_READ_WRITE; }
			}
		}
		for ( uint8_t I = 0; I < ui8Explicit; ++I ) {
			MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE) ) {
				doOp.ui32Flags |= MX_DOF_DESTINATION;
				break;
			}
		}
		if ( bEvex && _sState.bEvexB && !bMemForm && (_sEntry.ui16Flags & (MX_SF_ROUNDING | MX_SF_SAE)) && !(_sEntry.ui16Flags & MX_SF_ROUNDING_IGNORED) ) {
			MX_DIS_OPERAND doRnd;
			doRnd.ui8Kind = MX_DOK_ROUNDING;
			doRnd.ui8Rounding = (_sEntry.ui16Flags & MX_SF_ROUNDING) ? uint8_t( MX_RND_NEAREST + (_sState.ui8L & 3) ) : uint8_t( MX_RND_SAE );
			AddOperand( _diInstruction, doRnd );
		}
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;
		return true;
	}

	/**
	 * Adds the registers a SIMD instruction reads and writes beyond its operands.
	 *
	 * \param _sState The decoding state.
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmX86::SimdRegisters( const MX_STATE &_sState, MX_DIS_INSTRUCTION &_diInstruction ) {
		if ( !_sState.psSimd ) { return; }
		const MX_SIMD & sEntry = (*_sState.psSimd);
		const bool bVex = _sState.ui8Encoding >= 1 && _sState.ui8Encoding <= 3;
		const uint32_t ui32Vectors = _sState.ui32Mode == 64 ? 16 : 8;
		auto fR = [&]( uint32_t _ui32Id ) { AddRead( _diInstruction, Register( _ui32Id ) ); };
		auto fW = [&]( uint32_t _ui32Id ) { AddWritten( _diInstruction, Register( _ui32Id ) ); };
		auto fXmm0W = [&]() { fW( bVex ? uint32_t( MX_R_ZMM0 ) : uint32_t( MX_R_XMM0 ) ); };
		if ( _diInstruction.ui8OperandCount && (_diInstruction.oOperands[0].ui32Flags & MX_DOF_MASKED) ) { AddRead( _diInstruction, _diInstruction.oOperands[0].rMask ); }
		for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
			const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind != MX_DOK_REGISTER || !(doOp.ui8Access & MX_DAS_READ) ) { continue; }
			if ( sEntry.ui8Operands[I] == MX_SO_HP3_X || sEntry.ui8Operands[I] == MX_SO_HP3_Z ) {
				const uint32_t ui32Base = doOp.rRegister.ui32Id - doOp.rRegister.ui16Index;
				const uint32_t ui32First = doOp.rRegister.ui16Index & ~3U;
				for ( uint32_t J = 0; J < 4; ++J ) {
					if ( ui32First + J != doOp.rRegister.ui16Index ) { fR( ui32Base + ui32First + J ); }
				}
			}
		}
		for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
			const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
			if ( doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui8Class == MX_DRC_MASK && sEntry.ui8Operands[I] == MX_SO_K_P1 ) { fW( MX_R_K0 + (doOp.rRegister.ui16Index ^ 1) ); }
		}
		switch ( sEntry.ui8Implicit ) {
			case MX_SI_XMM0_R : { fR( MX_R_XMM0 ); break; }
			case MX_SI_RDI_R : { fR( Gpr( 7, _sState.ui32AddrSize, true ) ); break; }
			case MX_SI_ESTRI : { fR( MX_R_EAX ); fR( MX_R_EAX + 2 ); fW( MX_R_EAX + 1 ); break; }
			case MX_SI_ESTRI64 : { fR( MX_R_RAX ); fR( MX_R_RAX + 2 ); fW( MX_R_RAX + 1 ); break; }
			case MX_SI_ESTRM : { fR( MX_R_EAX ); fR( MX_R_EAX + 2 ); fXmm0W(); break; }
			case MX_SI_ESTRM64 : { fR( MX_R_RAX ); fR( MX_R_RAX + 2 ); fXmm0W(); break; }
			case MX_SI_ISTRI : { fW( MX_R_EAX + 1 ); break; }
			case MX_SI_ISTRI64 : { fW( MX_R_RAX + 1 ); break; }
			case MX_SI_ISTRM : { fXmm0W(); break; }
			case MX_SI_KL_WIDE : {
				for ( uint32_t I = 0; I < 8; ++I ) { fR( MX_R_XMM0 + I ); }
				for ( uint32_t I = 0; I < 8; ++I ) { fW( MX_R_XMM0 + I ); }
				break;
			}
			case MX_SI_ENCODEKEY128 : {
				fR( MX_R_XMM0 );
				static const uint8_t ui8Out[6] = { 0, 1, 2, 4, 5, 6 };
				for ( uint8_t ui8X : ui8Out ) { fW( MX_R_XMM0 + ui8X ); }
				break;
			}
			case MX_SI_ENCODEKEY256 : {
				fR( MX_R_XMM0 );
				fR( MX_R_XMM0 + 1 );
				for ( uint32_t I = 0; I < 7; ++I ) { fW( MX_R_XMM0 + I ); }
				break;
			}
			case MX_SI_LOADIWKEY : { fR( MX_R_EAX ); fR( MX_R_XMM0 ); break; }
			case MX_SI_TILES_W : {
				for ( uint32_t I = 0; I < 8; ++I ) { fW( MX_R_TMM0 + I ); }
				break;
			}
			case MX_SI_ZEROUPPER : {
				for ( uint32_t I = 0; I < ui32Vectors; ++I ) { fR( MX_R_XMM0 + I ); }
				for ( uint32_t I = 0; I < ui32Vectors; ++I ) { fW( MX_R_ZMM0 + I ); }
				break;
			}
			case MX_SI_ZEROALL : {
				for ( uint32_t I = 0; I < ui32Vectors; ++I ) { fW( MX_R_ZMM0 + I ); }
				break;
			}
			default : { break; }
		}
		if ( _sState.ui8Encoding == 2 && _sState.ui8Aaa && !(_diInstruction.ui64Groups & MX_DG_PREFETCH) ) {
			for ( uint8_t I = 0; I < _diInstruction.ui8ExplicitOperands; ++I ) {
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
				if ( doOp.ui8Kind == MX_DOK_MEMORY && doOp.mMemory.rIndex.ui8Class == MX_DRC_VECTOR ) { fW( MX_R_K0 + _sState.ui8Aaa ); }
			}
		}
		if ( bVex ) {
			uint8_t ui8Out = 0;
			for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount; ++I ) {
				MX_DIS_REGISTER drReg = _diInstruction.rWritten[I];
				if ( drReg.ui8Class == MX_DRC_VECTOR && drReg.ui16SizeBits < 512 ) { drReg = Register( drReg.ui32Parent ); }
				bool bDup = false;
				for ( uint8_t J = 0; J < ui8Out; ++J ) {
					if ( _diInstruction.rWritten[J].ui32Id == drReg.ui32Id ) { bDup = true; }
				}
				if ( !bDup ) { _diInstruction.rWritten[ui8Out++] = drReg; }
			}
			_diInstruction.ui8WrittenCount = ui8Out;
		}
	}

	/**
	 * Adds the x87 stack registers an x87 instruction uses implicitly.
	 *
	 * \param _diInstruction The instruction.
	 **/
	void CDisasmX86::X87Registers( MX_DIS_INSTRUCTION &_diInstruction ) {
		const uint32_t ui32M = _diInstruction.ui32Mnemonic;
		if ( ui32M < MX_M_F2XM1 || ui32M > MX_M_FUCOMIP ) { return; }
		const bool bMem = _diInstruction.ui8ExplicitOperands && _diInstruction.oOperands[0].ui8Kind == MX_DOK_MEMORY;
		const bool bNone = !_diInstruction.ui8ExplicitOperands;
		const bool bOne = _diInstruction.ui8ExplicitOperands == 1 && _diInstruction.oOperands[0].ui8Kind == MX_DOK_REGISTER;
		const MX_DIS_REGISTER drSt0 = Register( MX_R_ST0 ), drSt1 = Register( MX_R_ST0 + 1 );
		auto fR0 = [&]() { AddRead( _diInstruction, drSt0 ); };
		auto fW0 = [&]() { AddWritten( _diInstruction, drSt0 ); };
		switch ( ui32M ) {
			case MX_M_FADD : {}
			case MX_M_FMUL : {}
			case MX_M_FSUB : {}
			case MX_M_FSUBR : {}
			case MX_M_FDIV : {}
			case MX_M_FDIVR : {}
			case MX_M_FIADD : {}
			case MX_M_FIMUL : {}
			case MX_M_FISUB : {}
			case MX_M_FISUBR : {}
			case MX_M_FIDIV : {}
			case MX_M_FIDIVR : {
				if ( bMem ) { fR0(); fW0(); }
				break;
			}
			case MX_M_FCOM : {}
			case MX_M_FCOMP : {}
			case MX_M_FCOM2 : {}
			case MX_M_FCOMP3 : {}
			case MX_M_FCOMP5 : {}
			case MX_M_FUCOM : {}
			case MX_M_FUCOMP : {}
			case MX_M_FICOM : {}
			case MX_M_FICOMP : {}
			case MX_M_FST : {}
			case MX_M_FSTP : {}
			case MX_M_FSTP1 : {}
			case MX_M_FSTP8 : {}
			case MX_M_FSTP9 : {}
			case MX_M_FIST : {}
			case MX_M_FISTP : {}
			case MX_M_FISTTP : {}
			case MX_M_FBSTP : {
				if ( bMem || bOne ) { fR0(); }
				break;
			}
			case MX_M_FXCH : {}
			case MX_M_FXCH4 : {}
			case MX_M_FXCH7 : {
				fR0();
				fW0();
				break;
			}
			case MX_M_FCHS : {}
			case MX_M_FABS : {}
			case MX_M_F2XM1 : {}
			case MX_M_FXTRACT : {}
			case MX_M_FRNDINT : {}
			case MX_M_FSQRT : {}
			case MX_M_FPTAN : {}
			case MX_M_FSINCOS : {}
			case MX_M_FSIN : {}
			case MX_M_FCOS : {
				fR0();
				fW0();
				break;
			}
			case MX_M_FPREM : {}
			case MX_M_FPREM1 : {}
			case MX_M_FSCALE : {
				fR0();
				fW0();
				AddRead( _diInstruction, drSt1 );
				break;
			}
			case MX_M_FYL2X : {}
			case MX_M_FYL2XP1 : {}
			case MX_M_FPATAN : {
				fR0();
				AddRead( _diInstruction, drSt1 );
				AddWritten( _diInstruction, drSt1 );
				break;
			}
			case MX_M_FTST : {}
			case MX_M_FXAM : {
				fR0();
				break;
			}
			case MX_M_FCOMPP : {}
			case MX_M_FUCOMPP : {
				if ( bNone ) {
					fR0();
					AddRead( _diInstruction, drSt1 );
				}
				break;
			}
			case MX_M_FNSAVE : {}
			case MX_M_FRSTOR : {
				for ( uint32_t I = 0; I < 8; ++I ) {
					if ( ui32M == MX_M_FNSAVE ) { AddRead( _diInstruction, Register( MX_R_ST0 + I ) ); }
					else { AddWritten( _diInstruction, Register( MX_R_ST0 + I ) ); }
				}
				for ( uint32_t I = 0; I < 8; ++I ) {
					if ( ui32M == MX_M_FNSAVE ) { AddRead( _diInstruction, Register( MX_R_MM0 + I ) ); }
					else { AddWritten( _diInstruction, Register( MX_R_MM0 + I ) ); }
				}
				break;
			}
			default : { break; }
		}
	}

	/**
	 * Determines whether the bytes ran out because of the 15-byte limit rather than because no more were given.
	 *
	 * \param _sState The decoding state.
	 * \return Returns true if 15 bytes were available.
	 **/
	bool CDisasmX86::SizeLimited( const MX_STATE &_sState ) {
		return _sState.sSize >= 15;
	}

}	// namespace mx
