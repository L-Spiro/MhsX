#include "MXDisasmPica200.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/** Shorthand for table entries. */
		using MX_OP = CDisasmPica200::MX_OP;

		/** An invalid entry. */
		constexpr MX_OP												oBad = { CDisasmPica200::MX_M_INVALID, CDisasmPica200::MX_F_NONE };

		/**
		 * Gets the groups of a mnemonic.
		 *
		 * \param _ui8Mnemonic The CDisasmPica200::MX_MNEMONICS value.
		 * \return Returns the MX_DIS_GROUPS.
		 **/
		uint64_t													Groups( uint8_t _ui8Mnemonic ) {
			constexpr uint64_t ui64Vec = MX_DG_VECTOR | MX_DG_VECTOR_FLOAT | MX_DG_FPU;
			switch ( _ui8Mnemonic ) {
				case CDisasmPica200::MX_M_ADD : {}
				case CDisasmPica200::MX_M_DST : {}
				case CDisasmPica200::MX_M_DSTI : {}
				case CDisasmPica200::MX_M_EX2 : {}
				case CDisasmPica200::MX_M_LG2 : {}
				case CDisasmPica200::MX_M_LITP : {}
				case CDisasmPica200::MX_M_MAX : {}
				case CDisasmPica200::MX_M_MIN : { return ui64Vec; }
				case CDisasmPica200::MX_M_DP3 : {}
				case CDisasmPica200::MX_M_DP4 : {}
				case CDisasmPica200::MX_M_DPH : {}
				case CDisasmPica200::MX_M_DPHI : {}
				case CDisasmPica200::MX_M_MAD : {}
				case CDisasmPica200::MX_M_MADI : { return ui64Vec | MX_DG_MULTIPLY_ACCUMULATE; }
				case CDisasmPica200::MX_M_MUL : { return ui64Vec | MX_DG_MULTIPLY; }
				case CDisasmPica200::MX_M_RCP : {}
				case CDisasmPica200::MX_M_RSQ : { return ui64Vec | MX_DG_DIVIDE; }
				case CDisasmPica200::MX_M_SGE : {}
				case CDisasmPica200::MX_M_SLT : {}
				case CDisasmPica200::MX_M_SGEI : {}
				case CDisasmPica200::MX_M_SLTI : {}
				case CDisasmPica200::MX_M_CMP : { return ui64Vec | MX_DG_COMPARE; }
				case CDisasmPica200::MX_M_FLR : { return ui64Vec | MX_DG_CONVERT; }
				case CDisasmPica200::MX_M_MOV : { return MX_DG_VECTOR | MX_DG_MOVE; }
				case CDisasmPica200::MX_M_MOVA : { return MX_DG_VECTOR | MX_DG_MOVE | MX_DG_CONVERT; }
				case CDisasmPica200::MX_M_NOP : { return MX_DG_NOP; }
				case CDisasmPica200::MX_M_EMIT : {}
				case CDisasmPica200::MX_M_SETEMIT : { return MX_DG_SYSTEM; }
				case CDisasmPica200::MX_M_LOOP : { return MX_DG_LOOP; }
				case CDisasmPica200::MX_M_BREAK : { return MX_DG_BRANCH | MX_DG_LOOP; }
				case CDisasmPica200::MX_M_BREAKC : { return MX_DG_BRANCH | MX_DG_LOOP | MX_DG_CONDITIONAL; }
				case CDisasmPica200::MX_M_CALLC : {}
				case CDisasmPica200::MX_M_CALLU : {}
				case CDisasmPica200::MX_M_IFC : {}
				case CDisasmPica200::MX_M_IFU : {}
				case CDisasmPica200::MX_M_JMPC : {}
				case CDisasmPica200::MX_M_JMPU : { return MX_DG_BRANCH | MX_DG_CONDITIONAL; }
				case CDisasmPica200::MX_M_CALL : {}
				case CDisasmPica200::MX_M_END : { return MX_DG_BRANCH; }
				default : { return 0; }
			}
		}

	}	// namespace

	// == Members.
	/** Operations by opcode (bits 31-26). */
	const CDisasmPica200::MX_OP CDisasmPica200::m_oOps[64] = {
		{ MX_M_ADD, MX_F_1 }, { MX_M_DP3, MX_F_1 }, { MX_M_DP4, MX_F_1 }, { MX_M_DPH, MX_F_1 },
		{ MX_M_DST, MX_F_1 }, { MX_M_EX2, MX_F_1U }, { MX_M_LG2, MX_F_1U }, { MX_M_LITP, MX_F_1U },
		{ MX_M_MUL, MX_F_1 }, { MX_M_SGE, MX_F_1 }, { MX_M_SLT, MX_F_1 }, { MX_M_FLR, MX_F_1U },
		{ MX_M_MAX, MX_F_1 }, { MX_M_MIN, MX_F_1 }, { MX_M_RCP, MX_F_1U }, { MX_M_RSQ, MX_F_1U },
		oBad, oBad, { MX_M_MOVA, MX_F_MOVA }, { MX_M_MOV, MX_F_1U },
		oBad, oBad, oBad, oBad,
		{ MX_M_DPHI, MX_F_1I }, { MX_M_DSTI, MX_F_1I }, { MX_M_SGEI, MX_F_1I }, { MX_M_SLTI, MX_F_1I },
		oBad, oBad, oBad, oBad,
		{ MX_M_BREAK, MX_F_NONE }, { MX_M_NOP, MX_F_NONE }, { MX_M_END, MX_F_NONE }, { MX_M_BREAKC, MX_F_BREAKC },
		{ MX_M_CALL, MX_F_CALL }, { MX_M_CALLC, MX_F_CALLC }, { MX_M_CALLU, MX_F_CALLU }, { MX_M_IFU, MX_F_IFU },
		{ MX_M_IFC, MX_F_IFC }, { MX_M_LOOP, MX_F_LOOP }, { MX_M_EMIT, MX_F_NONE }, { MX_M_SETEMIT, MX_F_SETEMIT },
		{ MX_M_JMPC, MX_F_JMPC }, { MX_M_JMPU, MX_F_JMPU }, { MX_M_CMP, MX_F_CMP }, { MX_M_CMP, MX_F_CMP },
		{ MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI },
		{ MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI }, { MX_M_MADI, MX_F_MADI },
		{ MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD },
		{ MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD }, { MX_M_MAD, MX_F_MAD },
	};

	CDisasmPica200::CDisasmPica200() {
	}
	CDisasmPica200::~CDisasmPica200() {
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
	bool CDisasmPica200::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, MX_DA_PICA200 );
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
		const uint32_t ui32W = uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24);
		_diInstruction.ui32Opcode = ui32W;
		if ( _dcContext.ui64Address & 3 ) { _diInstruction.ui32Errors |= MX_DER_MISALIGNED; }

		const MX_OP oOp = Op( ui32W );
		if ( oOp.ui8Mnemonic == MX_M_INVALID ) {
			_diInstruction.ui32Errors |= MX_DER_BAD_OPCODE;
			return false;
		}
		_diInstruction.ui32Mnemonic = oOp.ui8Mnemonic;
		_diInstruction.ui32Form = oOp.ui8Form;
		_diInstruction.ui64Groups = Groups( oOp.ui8Mnemonic );

		const uint32_t ui32IdxBits = DescriptorIndexBits( oOp.ui8Form );
		const uint32_t ui32Desc = ui32IdxBits ? (ui32W & ((1U << ui32IdxBits) - 1)) : 0;
		bool bKnown = false;
		MX_DESCRIPTOR dDesc;
		if ( ui32IdxBits && m_pdddData && ui32Desc < m_pdddData->vWords.size() ) {
			bKnown = true;
			dDesc = SplitDescriptor( m_pdddData->vWords[ui32Desc] );
		}
		auto fReserved = [&]( uint32_t _ui32Bits ) {
			if ( ui32W & _ui32Bits ) { _diInstruction.ui64Warnings |= MX_DW_RESERVED_BITS; }
		};
		const uint32_t ui32Dst = (ui32W >> 10) & 0xFFF;
		const uint32_t ui32Num = ui32W & 0xFF;
		auto fFlow = [&]( uint8_t _ui8Flow, uint32_t _ui32Flags ) {
			_diInstruction.ui8Flow = _ui8Flow;
			_diInstruction.ui32FlowFlags |= _ui32Flags;
			if ( _ui8Flow == MX_DFL_JUMP_COND || _ui8Flow == MX_DFL_CALL_COND || _ui8Flow == MX_DFL_CALL ) { _diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH; }
			if ( _diInstruction.ui8TargetCount ) { _diInstruction.ui32FlowFlags |= MX_DFF_TARGET_KNOWN; }
		};

		switch ( oOp.ui8Form ) {
			case MX_F_NONE : {
				fReserved( 0x03FFFFFF );
				if ( oOp.ui8Mnemonic == MX_M_END ) { fFlow( MX_DFL_HALT, 0 ); }
				else if ( oOp.ui8Mnemonic == MX_M_BREAK ) { fFlow( MX_DFL_JUMP, MX_DFF_INDIRECT ); }
				break;
			}
			case MX_F_1 : {}
			case MX_F_1U : {
				AddDestination( _diInstruction, DestinationId( (ui32W >> 21) & 0x1F ), bKnown, dDesc.ui8Mask );
				AddSource( _diInstruction, (ui32W >> 12) & 0x7F, (ui32W >> 19) & 3, bKnown, dDesc.ui8Swizzle[0], dDesc.bNegate[0] );
				if ( oOp.ui8Form == MX_F_1 ) { AddSource( _diInstruction, (ui32W >> 7) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[1], dDesc.bNegate[1] ); }
				else { fReserved( 0x1F << 7 ); }
				break;
			}
			case MX_F_1I : {
				AddDestination( _diInstruction, DestinationId( (ui32W >> 21) & 0x1F ), bKnown, dDesc.ui8Mask );
				AddSource( _diInstruction, (ui32W >> 14) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[0], dDesc.bNegate[0] );
				AddSource( _diInstruction, (ui32W >> 7) & 0x7F, (ui32W >> 19) & 3, bKnown, dDesc.ui8Swizzle[1], dDesc.bNegate[1] );
				break;
			}
			case MX_F_MOVA : {
				AddDestination( _diInstruction, MX_R_A0, bKnown, uint8_t( dDesc.ui8Mask & 0xC ) );
				AddSource( _diInstruction, (ui32W >> 12) & 0x7F, (ui32W >> 19) & 3, bKnown, dDesc.ui8Swizzle[0], dDesc.bNegate[0] );
				fReserved( (0x1FU << 21) | (0x1FU << 7) );
				break;
			}
			case MX_F_CMP : {
				AddSource( _diInstruction, (ui32W >> 12) & 0x7F, (ui32W >> 19) & 3, bKnown, dDesc.ui8Swizzle[0], dDesc.bNegate[0] );
				const uint32_t ui32X = (ui32W >> 24) & 7, ui32Y = (ui32W >> 21) & 7;
				AddOption( _diInstruction, MX_OK_COMPARE, ui32X );
				AddOption( _diInstruction, MX_OK_COMPARE, ui32Y );
				AddSource( _diInstruction, (ui32W >> 7) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[1], dDesc.bNegate[1] );
				if ( ui32X > 5 || ui32Y > 5 ) { _diInstruction.ui64Warnings |= MX_DW_UNDOCUMENTED; }
				AddWritten( _diInstruction, Register( MX_R_CMPX ) );
				AddWritten( _diInstruction, Register( MX_R_CMPY ) );
				break;
			}
			case MX_F_BREAKC : {
				AddCondition( _diInstruction, ui32W );
				fReserved( 0x003FFFFF );
				fFlow( MX_DFL_JUMP_COND, MX_DFF_INDIRECT );
				break;
			}
			case MX_F_CALL : {
				AddAddress( _diInstruction, ui32Dst, true, true );
				AddImmediate( _diInstruction, ui32Num, 8 );
				fReserved( 0x03C00300 );
				fFlow( MX_DFL_CALL, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_CALLC : {
				AddCondition( _diInstruction, ui32W );
				AddAddress( _diInstruction, ui32Dst, true, true );
				AddImmediate( _diInstruction, ui32Num, 8 );
				fReserved( 0x00000300 );
				fFlow( MX_DFL_CALL_COND, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_CALLU : {
				AddUniform( _diInstruction, MX_R_B0 + ((ui32W >> 22) & 0xF), false );
				AddAddress( _diInstruction, ui32Dst, true, true );
				AddImmediate( _diInstruction, ui32Num, 8 );
				fReserved( 0x00000300 );
				fFlow( MX_DFL_CALL_COND, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_IFC : {}
			case MX_F_IFU : {
				if ( oOp.ui8Form == MX_F_IFC ) { AddCondition( _diInstruction, ui32W ); }
				else { AddUniform( _diInstruction, MX_R_B0 + ((ui32W >> 22) & 0xF), false ); }
				AddAddress( _diInstruction, ui32Dst, true, false );
				if ( ui32Num ) { AddAddress( _diInstruction, (ui32Dst + ui32Num) & 0xFFF, true, false ); }
				fReserved( 0x00000300 );
				fFlow( MX_DFL_JUMP_COND, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_LOOP : {
				AddUniform( _diInstruction, MX_R_I0 + ((ui32W >> 22) & 3), false );
				AddAddress( _diInstruction, ui32Dst, false, false );
				AddWritten( _diInstruction, Register( MX_R_AL ) );
				fReserved( 0x030003FF );
				break;
			}
			case MX_F_JMPC : {
				AddCondition( _diInstruction, ui32W );
				AddAddress( _diInstruction, ui32Dst, true, false );
				fReserved( 0x000003FF );
				fFlow( MX_DFL_JUMP_COND, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_JMPU : {
				AddUniform( _diInstruction, MX_R_B0 + ((ui32W >> 22) & 0xF), (ui32W & 1) != 0 );
				AddAddress( _diInstruction, ui32Dst, true, false );
				fReserved( 0x000003FE );
				fFlow( MX_DFL_JUMP_COND, MX_DFF_ABSOLUTE );
				break;
			}
			case MX_F_SETEMIT : {
				const uint32_t ui32Vtx = (ui32W >> 24) & 3;
				AddImmediate( _diInstruction, ui32Vtx, 2 );
				const uint32_t ui32Flags = ((ui32W >> 23) & 1) | (((ui32W >> 22) & 1) << 1);
				if ( ui32Flags ) { AddOption( _diInstruction, MX_OK_EMIT, ui32Flags ); }
				fReserved( 0x003FFFFF );
				if ( ui32Vtx == 3 ) { _diInstruction.ui64Warnings |= MX_DW_RESERVED_BITS; }
				break;
			}
			case MX_F_MAD : {}
			case MX_F_MADI : {
				const bool bInv = oOp.ui8Form == MX_F_MADI;
				const uint32_t ui32Idx = (ui32W >> 22) & 3;
				AddDestination( _diInstruction, DestinationId( (ui32W >> 24) & 0x1F ), bKnown, dDesc.ui8Mask );
				AddSource( _diInstruction, (ui32W >> 17) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[0], dDesc.bNegate[0] );
				if ( bInv ) {
					AddSource( _diInstruction, (ui32W >> 12) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[1], dDesc.bNegate[1] );
					AddSource( _diInstruction, (ui32W >> 5) & 0x7F, ui32Idx, bKnown, dDesc.ui8Swizzle[2], dDesc.bNegate[2] );
				}
				else {
					AddSource( _diInstruction, (ui32W >> 10) & 0x7F, ui32Idx, bKnown, dDesc.ui8Swizzle[1], dDesc.bNegate[1] );
					AddSource( _diInstruction, (ui32W >> 5) & 0x1F, 0, bKnown, dDesc.ui8Swizzle[2], dDesc.bNegate[2] );
				}
				break;
			}
			default : {}
		}
		if ( ui32IdxBits ) {
			const bool bDest = oOp.ui8Form != MX_F_CMP;
			const uint8_t ui8Used = oOp.ui8Form == MX_F_MOVA ? 0xC : 0xF;
			if ( !bKnown || (bDest && !(dDesc.ui8Mask & ui8Used)) ) { AddOption( _diInstruction, MX_OK_DESCRIPTOR, ui32Desc ); }
		}
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;
		if ( _diInstruction.ui8Flow != MX_DFL_NONE ) { _diInstruction.ui64Groups |= MX_DG_BRANCH; }
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Determines whether bytes are padding (NOP).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext The context.
	 * \param _ui32Align The alignment being filled.
	 * \return Returns the number of bytes of padding, or 0.
	 **/
	size_t CDisasmPica200::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &/*_dcContext*/, uint32_t /*_ui32Align*/ ) const {
		if ( !_pui8Bytes || _sSize < 4 ) { return 0; }
		const uint32_t ui32W = uint32_t( _pui8Bytes[0] ) | (uint32_t( _pui8Bytes[1] ) << 8) | (uint32_t( _pui8Bytes[2] ) << 16) | (uint32_t( _pui8Bytes[3] ) << 24);
		return ui32W == MX_E_NOP ? 4 : 0;
	}

	/**
	 * Gets the operation of a word.
	 *
	 * \param _ui32Word The word.
	 * \return Returns the operation (MX_M_INVALID if there is none).
	 **/
	CDisasmPica200::MX_OP CDisasmPica200::Op( uint32_t _ui32Word ) {
		return m_oOps[(_ui32Word >> 26) & 0x3F];
	}

	/**
	 * Splits an operand descriptor into its fields.
	 *
	 * \param _ui32Descriptor The descriptor.
	 * \return Returns the fields.
	 **/
	CDisasmPica200::MX_DESCRIPTOR CDisasmPica200::SplitDescriptor( uint32_t _ui32Descriptor ) {
		MX_DESCRIPTOR dRet;
		dRet.ui8Mask = uint8_t( _ui32Descriptor & 0xF );
		for ( uint32_t I = 0; I < 3; ++I ) {
			const uint32_t ui32Shift = 4 + I * 9;
			dRet.bNegate[I] = ((_ui32Descriptor >> ui32Shift) & 1) != 0;
			dRet.ui8Swizzle[I] = uint8_t( (_ui32Descriptor >> (ui32Shift + 1)) & 0xFF );
		}
		return dRet;
	}

	/**
	 * Makes an operand descriptor from its fields.
	 *
	 * \param _dDescriptor The fields.
	 * \return Returns the descriptor.
	 **/
	uint32_t CDisasmPica200::JoinDescriptor( const MX_DESCRIPTOR &_dDescriptor ) {
		uint32_t ui32Ret = _dDescriptor.ui8Mask & 0xFU;
		for ( uint32_t I = 0; I < 3; ++I ) {
			const uint32_t ui32Shift = 4 + I * 9;
			if ( _dDescriptor.bNegate[I] ) { ui32Ret |= 1U << ui32Shift; }
			ui32Ret |= uint32_t( _dDescriptor.ui8Swizzle[I] ) << (ui32Shift + 1);
		}
		return ui32Ret;
	}

	/**
	 * Gets the bits of a descriptor an operation uses (the mask and the swizzles and negations of its sources).
	 *
	 * \param _ui8Form The MX_FORMS value.
	 * \return Returns the bits.
	 **/
	uint32_t CDisasmPica200::DescriptorBits( uint8_t _ui8Form ) {
		constexpr uint32_t ui32Mask = 0xF, ui32Src1 = 0x1FF << 4, ui32Src2 = 0x1FFU << 13, ui32Src3 = 0x1FFU << 22;
		switch ( _ui8Form ) {
			case MX_F_1 : {}
			case MX_F_1I : { return ui32Mask | ui32Src1 | ui32Src2; }
			case MX_F_1U : { return ui32Mask | ui32Src1; }
			case MX_F_MOVA : { return 0xC | ui32Src1; }
			case MX_F_CMP : { return ui32Src1 | ui32Src2; }
			case MX_F_MAD : {}
			case MX_F_MADI : { return ui32Mask | ui32Src1 | ui32Src2 | ui32Src3; }
			default : { return 0; }
		}
	}

	/**
	 * Gets the components of a source an operation reads.
	 *
	 * \param _ui8Mnemonic The MX_MNEMONICS value.
	 * \param _ui32Source The source (0-2).
	 * \param _ui8Mask The destination mask (bit 3: x).
	 * \return Returns the components (bit 3: x, bit 2: y, bit 1: z, bit 0: w).
	 **/
	uint8_t CDisasmPica200::SourceComponents( uint8_t _ui8Mnemonic, uint32_t _ui32Source, uint8_t _ui8Mask ) {
		switch ( _ui8Mnemonic ) {
			case MX_M_ADD : {}
			case MX_M_MUL : {}
			case MX_M_SGE : {}
			case MX_M_SLT : {}
			case MX_M_SGEI : {}
			case MX_M_SLTI : {}
			case MX_M_FLR : {}
			case MX_M_MAX : {}
			case MX_M_MIN : {}
			case MX_M_MOV : {}
			case MX_M_MAD : {}
			case MX_M_MADI : { return uint8_t( _ui8Mask & 0xF ); }
			case MX_M_DP3 : { return 0xE; }
			case MX_M_DPH : {}
			case MX_M_DPHI : { return _ui32Source == 0 ? 0xE : 0xF; }
			case MX_M_EX2 : {}
			case MX_M_LG2 : {}
			case MX_M_RCP : {}
			case MX_M_RSQ : { return 0x8; }
			case MX_M_MOVA : { return uint8_t( _ui8Mask & 0xC ); }
			case MX_M_CMP : { return 0xC; }
			default : { return 0xF; }
		}
	}

	/**
	 * Gets the bits of a descriptor that change what an operation does (the mask, and the negations and the swizzle components
	 *	of the sources that are read).
	 *
	 * \param _ui8Mnemonic The MX_MNEMONICS value.
	 * \param _ui8Mask The destination mask (bit 3: x).
	 * \return Returns the bits.
	 **/
	uint32_t CDisasmPica200::UsedBits( uint8_t _ui8Mnemonic, uint8_t _ui8Mask ) {
		uint32_t ui32Op = 0;
		for ( uint32_t I = 0; I < 64; ++I ) {
			if ( m_oOps[I].ui8Mnemonic == _ui8Mnemonic ) {
				ui32Op = I;
				break;
			}
		}
		const uint8_t ui8Form = m_oOps[ui32Op].ui8Form;
		const uint32_t ui32All = DescriptorBits( ui8Form );
		uint32_t ui32Ret = ui32All & 0xF;
		for ( uint32_t S = 0; S < 3; ++S ) {
			const uint32_t ui32Shift = 4 + S * 9;
			if ( !(ui32All & (1U << ui32Shift)) ) { continue; }
			ui32Ret |= 1U << ui32Shift;
			const uint8_t ui8Comps = SourceComponents( _ui8Mnemonic, S, _ui8Mask );
			for ( uint32_t C = 0; C < 4; ++C ) {
				if ( ui8Comps & (8U >> C) ) { ui32Ret |= 3U << (ui32Shift + 1 + (6 - C * 2)); }
			}
		}
		return ui32Ret;
	}

	/**
	 * Gets the number of operand-descriptor index bits of a form (7, 5 for MAD and MADI, or 0).
	 *
	 * \param _ui8Form The MX_FORMS value.
	 * \return Returns the number of bits.
	 **/
	uint32_t CDisasmPica200::DescriptorIndexBits( uint8_t _ui8Form ) {
		switch ( _ui8Form ) {
			case MX_F_1 : {}
			case MX_F_1I : {}
			case MX_F_1U : {}
			case MX_F_MOVA : {}
			case MX_F_CMP : { return 7; }
			case MX_F_MAD : {}
			case MX_F_MADI : { return 5; }
			default : { return 0; }
		}
	}

	/**
	 * Gets a register.
	 *
	 * \param _ui32Id The MX_REGISTERS ID.
	 * \return Returns the register.
	 **/
	MX_DIS_REGISTER CDisasmPica200::Register( uint32_t _ui32Id ) {
		MX_DIS_REGISTER drRet;
		drRet.ui32Id = _ui32Id;
		drRet.ui32Parent = _ui32Id;
		if ( _ui32Id < MX_R_C0 + 96 || (_ui32Id >= MX_R_O0 && _ui32Id < MX_R_O0 + 16) ) {
			drRet.ui8Class = MX_DRC_VECTOR;
			drRet.ui16SizeBits = 96;
			drRet.ui16Index = uint16_t( _ui32Id < MX_R_R0 ? _ui32Id : (_ui32Id < MX_R_C0 ? _ui32Id - MX_R_R0 : (_ui32Id < MX_R_O0 ? _ui32Id - MX_R_C0 : _ui32Id - MX_R_O0)) );
			return drRet;
		}
		switch ( _ui32Id ) {
			case MX_R_A0 : {
				drRet.ui8Class = MX_DRC_INDEX;
				drRet.ui16SizeBits = 16;
				return drRet;
			}
			case MX_R_A0X : {}
			case MX_R_A0Y : {
				drRet.ui8Class = MX_DRC_INDEX;
				drRet.ui16SizeBits = 8;
				drRet.ui32Parent = MX_R_A0;
				drRet.ui16OffsetBits = uint16_t( (_ui32Id - MX_R_A0X) * 8 );
				drRet.ui16Index = uint16_t( _ui32Id - MX_R_A0X );
				return drRet;
			}
			case MX_R_AL : {
				drRet.ui8Class = MX_DRC_INDEX;
				drRet.ui16SizeBits = 8;
				drRet.ui16Index = 2;
				return drRet;
			}
			case MX_R_CMP : {
				drRet.ui8Class = MX_DRC_STATUS;
				drRet.ui16SizeBits = 2;
				return drRet;
			}
			case MX_R_CMPX : {}
			case MX_R_CMPY : {
				drRet.ui8Class = MX_DRC_STATUS;
				drRet.ui16SizeBits = 1;
				drRet.ui32Parent = MX_R_CMP;
				drRet.ui16OffsetBits = uint16_t( _ui32Id - MX_R_CMPX );
				drRet.ui16Index = uint16_t( _ui32Id - MX_R_CMPX );
				return drRet;
			}
			case MX_R_PC : {
				drRet.ui8Class = MX_DRC_PROGRAM_COUNTER;
				drRet.ui16SizeBits = 12;
				return drRet;
			}
			default : {}
		}
		if ( _ui32Id >= MX_R_B0 && _ui32Id < MX_R_B0 + 16 ) {
			drRet.ui8Class = MX_DRC_PREDICATE;
			drRet.ui16SizeBits = 1;
			drRet.ui16Index = uint16_t( _ui32Id - MX_R_B0 );
			return drRet;
		}
		if ( _ui32Id >= MX_R_I0 && _ui32Id < MX_R_I0 + 4 ) {
			drRet.ui8Class = MX_DRC_GENERAL;
			drRet.ui16SizeBits = 32;
			drRet.ui16Index = uint16_t( _ui32Id - MX_R_I0 );
			return drRet;
		}
		drRet.ui32Id = drRet.ui32Parent = MX_DV_NO_REGISTER;
		return drRet;
	}

	/**
	 * Adds a source operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Field The register field.
	 * \param _ui32Index The relative-addressing field (0 for none).
	 * \param _bKnown True if the descriptor is known.
	 * \param _ui8Swizzle The swizzle.
	 * \param _bNegate The negation.
	 **/
	void CDisasmPica200::AddSource( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Field, uint32_t _ui32Index, bool _bKnown, uint8_t _ui8Swizzle, bool _bNegate ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER;
		doOp.rRegister = Register( _ui32Field & 0x7F );
		doOp.ui8Access = MX_DAS_READ;
		doOp.ui32SizeBits = 96;
		doOp.ui32ElementBits = 24;
		doOp.ui16Elements = 4;
		doOp.ui8DataKind = MX_DDK_FLOAT_OTHER;
		doOp.ui64Selector = _bKnown ? (MX_SB_KNOWN | _ui8Swizzle) : uint64_t( MX_SB_IDENTITY );
		if ( _bKnown && _bNegate ) { doOp.ui32Flags |= MX_DOF_NEGATED; }
		if ( _ui32Index & 3 ) {
			doOp.mMemory.rIndex = Register( _ui32Index == 3 ? uint32_t( MX_R_AL ) : uint32_t( MX_R_A0X + _ui32Index - 1 ) );
			doOp.ui32Flags |= MX_DOF_INDEXED;
			AddRead( _diInstruction, doOp.mMemory.rIndex );
			if ( (_ui32Field & 0x7F) < MX_R_C0 ) { _diInstruction.ui64Warnings |= MX_DW_RESERVED_BITS; }
		}
		AddOperand( _diInstruction, doOp );
		AddRead( _diInstruction, doOp.rRegister );
	}

	/**
	 * Adds a destination operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Id The register ID.
	 * \param _bKnown True if the descriptor is known.
	 * \param _ui8Mask The mask.
	 **/
	void CDisasmPica200::AddDestination( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Id, bool _bKnown, uint8_t _ui8Mask ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER;
		doOp.rRegister = Register( _ui32Id );
		doOp.ui8Access = MX_DAS_WRITE;
		doOp.ui32Flags = MX_DOF_DESTINATION;
		if ( _ui32Id == MX_R_A0 ) {
			doOp.ui32SizeBits = 16;
			doOp.ui32ElementBits = 8;
			doOp.ui16Elements = 2;
			doOp.ui8DataKind = MX_DDK_INT;
		}
		else {
			doOp.ui32SizeBits = 96;
			doOp.ui32ElementBits = 24;
			doOp.ui16Elements = 4;
			doOp.ui8DataKind = MX_DDK_FLOAT_OTHER;
		}
		doOp.ui64Selector = _bKnown ? (MX_SB_KNOWN | (_ui8Mask & 0xF)) : 0xFULL;
		AddOperand( _diInstruction, doOp );
		if ( _ui32Id == MX_R_A0 && _bKnown ) {
			if ( _ui8Mask & 0x8 ) { AddWritten( _diInstruction, Register( MX_R_A0X ) ); }
			if ( _ui8Mask & 0x4 ) { AddWritten( _diInstruction, Register( MX_R_A0Y ) ); }
		}
		else if ( !_bKnown || (_ui8Mask & 0xF) ) { AddWritten( _diInstruction, doOp.rRegister ); }
	}

	/**
	 * Adds a register operand that is read.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Id The register ID.
	 * \param _bNegate True for an inverted test (JMPU !b0).
	 **/
	void CDisasmPica200::AddUniform( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Id, bool _bNegate ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_REGISTER;
		doOp.rRegister = Register( _ui32Id );
		doOp.ui8Access = MX_DAS_READ;
		doOp.ui32SizeBits = doOp.rRegister.ui16SizeBits;
		if ( _bNegate ) { doOp.ui32Flags |= MX_DOF_NEGATED; }
		AddOperand( _diInstruction, doOp );
		AddRead( _diInstruction, doOp.rRegister );
	}

	/**
	 * Adds an option operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui8Kind The MX_OPTION_KINDS.
	 * \param _ui64Value The value.
	 **/
	void CDisasmPica200::AddOption( MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Kind, uint64_t _ui64Value ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_OPTION;
		doOp.ui64Value = _ui64Value;
		doOp.ui64Selector = _ui8Kind;
		doOp.ui32SizeBits = 8;
		AddOperand( _diInstruction, doOp );
	}

	/**
	 * Adds a code-address operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Word The instruction index.
	 * \param _bTarget True to record it as a destination.
	 * \param _bCall True for a call destination.
	 **/
	void CDisasmPica200::AddAddress( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Word, bool _bTarget, bool _bCall ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_ADDRESS;
		doOp.ui64Value = uint64_t( _ui32Word ) * 4;
		doOp.ui32SizeBits = 16;
		doOp.ui8ValueBytes = 2;
		doOp.ui32Flags = _bCall ? MX_DOF_CALL_TARGET : MX_DOF_JUMP_TARGET;
		doOp.ui8DataKind = MX_DDK_CODE_POINTER;
		AddOperand( _diInstruction, doOp );
		if ( _bTarget ) { AddTarget( _diInstruction, doOp.ui64Value ); }
	}

	/**
	 * Adds an immediate operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui64Value The value.
	 * \param _ui32Bits The size of the field, in bits.
	 **/
	void CDisasmPica200::AddImmediate( MX_DIS_INSTRUCTION &_diInstruction, uint64_t _ui64Value, uint32_t _ui32Bits ) {
		MX_DIS_OPERAND doOp;
		doOp.ui8Kind = MX_DOK_IMMEDIATE;
		doOp.ui64Value = _ui64Value;
		doOp.ui32SizeBits = _ui32Bits;
		doOp.ui8ValueBytes = 1;
		if ( !_ui64Value ) { doOp.ui32Flags |= MX_DOF_ZERO; }
		AddOperand( _diInstruction, doOp );
	}

	/**
	 * Adds a condition operand and the flags it reads.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Word The word.
	 **/
	void CDisasmPica200::AddCondition( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Word ) {
		const uint32_t ui32Op = (_ui32Word >> 22) & 3;
		const uint32_t ui32Value = (((_ui32Word >> 25) & 1) << 3) | (((_ui32Word >> 24) & 1) << 2) | ui32Op;
		AddOption( _diInstruction, MX_OK_CONDITION, ui32Value );
		if ( ui32Op != MX_CO_Y ) { AddRead( _diInstruction, Register( MX_R_CMPX ) ); }
		if ( ui32Op != MX_CO_X ) { AddRead( _diInstruction, Register( MX_R_CMPY ) ); }
	}

}	// namespace mx
