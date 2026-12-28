#include "MXDisassemblerBase.h"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>


namespace mx {

	CDisassemblerBase::CDisassemblerBase() {
	}
	CDisassemblerBase::~CDisassemblerBase() {
	}

	// == Functions.
	/**
	 * Gets the properties of the instruction set.
	 *
	 * \return Returns the properties.
	 **/
	const MX_DIS_ISA_INFO & CDisassemblerBase::IsaInfo() const {
		return CDisasmIsa::Info( Architecture() );
	}

	/**
	 * Gets the length of an instruction.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext Where and how to decode.
	 * \return Returns the length in bytes (at least the smallest instruction, but no more than _sSize), or 0 if _sSize is 0.
	 **/
	size_t CDisassemblerBase::Length( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext ) const {
		if ( !_pui8Bytes || !_sSize ) { return 0; }
		try {
			std::unique_ptr<MX_DIS_INSTRUCTION> upInstr = std::make_unique<MX_DIS_INSTRUCTION>();
			Decode( _pui8Bytes, _sSize, _dcContext, MX_DDL_LENGTH, (*upInstr) );
			size_t sLen = (*upInstr).ui8Size;
			if ( !sLen ) { sLen = MinBytes(); }
			return std::min( sLen, _sSize );
		}
		catch ( ... ) { return std::min( MinBytes(), _sSize ); }
	}

	/**
	 * Determines whether bytes are padding used to align code (OllyDbg Isfilling()).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext Where and how to decode.
	 * \param _ui32Align The alignment the padding leads up to (a power of 2), or 0.
	 * \return Returns the length of the padding instruction, or 0 if the bytes are not padding.
	 **/
	size_t CDisassemblerBase::IsFiller( const uint8_t * /*_pui8Bytes*/, size_t /*_sSize*/, const MX_DIS_CONTEXT &/*_dcContext*/, uint32_t /*_ui32Align*/ ) const {
		return 0;
	}

	/**
	 * Evaluates a condition (OllyDbg Checkcondition()).  The base class evaluates conditions on status flags; instruction sets with
	 *	other kinds of conditions override it.
	 *
	 * \param _ui8Condition The condition (MX_DIS_CONDITION).
	 * \param _dcsState What is known of the CPU.
	 * \return Returns an MX_DIS_CONDITION_RESULT value.
	 **/
	uint8_t CDisassemblerBase::EvaluateCondition( uint8_t _ui8Condition, const MX_DIS_CPU_STATE &_dcsState ) const {
		bool bC = false, bZ = false, bN = false, bV = false, bP = false, bH = false;
		const bool bBorrow = (IsaInfo().ui32Flags & MX_DIF_CARRY_IS_BORROW) != 0;
		auto Result = []( bool _bValue ) { return uint8_t( _bValue ? MX_DCR_TRUE : MX_DCR_FALSE ); };
		switch ( _ui8Condition ) {
			case MX_DC_ALWAYS : { return MX_DCR_TRUE; }
			case MX_DC_NEVER : { return MX_DCR_FALSE; }
			case MX_DC_EQ : {}
			case MX_DC_NE : {
				if ( !Flag( _dcsState, MX_DSF_ZERO, bZ ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_EQ) == bZ );
			}
			case MX_DC_CS : {}
			case MX_DC_CC : {
				if ( !Flag( _dcsState, MX_DSF_CARRY, bC ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_CS) == bC );
			}
			case MX_DC_HS : {}
			case MX_DC_LO : {
				if ( !Flag( _dcsState, MX_DSF_CARRY, bC ) ) { return MX_DCR_UNKNOWN; }
				const bool bLower = bBorrow ? bC : !bC;
				return Result( (_ui8Condition == MX_DC_LO) == bLower );
			}
			case MX_DC_HI : {}
			case MX_DC_LS : {
				if ( !Flag( _dcsState, MX_DSF_CARRY, bC ) || !Flag( _dcsState, MX_DSF_ZERO, bZ ) ) { return MX_DCR_UNKNOWN; }
				const bool bHigher = (bBorrow ? !bC : bC) && !bZ;
				return Result( (_ui8Condition == MX_DC_HI) == bHigher );
			}
			case MX_DC_MI : {}
			case MX_DC_PL : {
				if ( !Flag( _dcsState, MX_DSF_NEGATIVE, bN ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_MI) == bN );
			}
			case MX_DC_VS : {}
			case MX_DC_VC : {
				if ( !Flag( _dcsState, MX_DSF_OVERFLOW, bV ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_VS) == bV );
			}
			case MX_DC_GE : {}
			case MX_DC_LT : {
				if ( !Flag( _dcsState, MX_DSF_NEGATIVE, bN ) || !Flag( _dcsState, MX_DSF_OVERFLOW, bV ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_GE) == (bN == bV) );
			}
			case MX_DC_GT : {}
			case MX_DC_LE : {
				if ( !Flag( _dcsState, MX_DSF_NEGATIVE, bN ) || !Flag( _dcsState, MX_DSF_OVERFLOW, bV ) || !Flag( _dcsState, MX_DSF_ZERO, bZ ) ) { return MX_DCR_UNKNOWN; }
				const bool bGreater = !bZ && (bN == bV);
				return Result( (_ui8Condition == MX_DC_GT) == bGreater );
			}
			case MX_DC_PE : {}
			case MX_DC_PO : {
				if ( !Flag( _dcsState, MX_DSF_PARITY, bP ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_PE) == bP );
			}
			case MX_DC_HC_SET : {}
			case MX_DC_HC_CLEAR : {
				if ( !Flag( _dcsState, MX_DSF_HALF_CARRY, bH ) ) { return MX_DCR_UNKNOWN; }
				return Result( (_ui8Condition == MX_DC_HC_SET) == bH );
			}
			default : { return MX_DCR_UNKNOWN; }
		}
	}

	/**
	 * Finds the address of the instruction a number of instructions before an address (OllyDbg Disassembleback()).  Variable-length
	 *	code is decoded forward from a distance before the address, so the result is a best guess.
	 *
	 * \param _pui8Block The bytes of a block of code.
	 * \param _ui64Base The address of the first byte of the block.
	 * \param _sSize The size of the block.
	 * \param _ui64Address The address to step back from.
	 * \param _sCount The number of instructions to step back (at most MX_DL_MAX_BACK).
	 * \param _dcContext How to decode.
	 * \return Returns the address found, or _ui64Base if the start of the block was reached.
	 **/
	uint64_t CDisassemblerBase::Backward( const uint8_t * _pui8Block, uint64_t _ui64Base, size_t _sSize, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const {
		if ( !_pui8Block || !_sSize ) { return _ui64Address; }
		_sCount = std::min<size_t>( _sCount, MX_DL_MAX_BACK );
		const uint64_t ui64End = (UINT64_MAX - _ui64Base < _sSize) ? UINT64_MAX : (_ui64Base + _sSize);
		if ( _ui64Address > ui64End ) { _ui64Address = ui64End; }
		if ( !_sCount ) { return _ui64Address; }
		if ( _ui64Address <= _ui64Base ) { return _ui64Base; }

		const uint64_t ui64Avail = _ui64Address - _ui64Base;
		if ( !(IsaInfo().ui32Flags & MX_DIF_VARIABLE_LENGTH) ) {
			const uint64_t ui64Back = uint64_t( MinBytes() ) * _sCount;
			return (ui64Avail < ui64Back) ? _ui64Base : (_ui64Address - ui64Back);
		}

		try {
			uint64_t ui64Back = uint64_t( MaxBytes() ) * (_sCount + 3);
			if ( ui64Back > ui64Avail ) { ui64Back = ui64Avail; }
			uint64_t ui64Addr = _ui64Address - ui64Back;

			constexpr size_t sRing = MX_DL_MAX_BACK + 1;
			std::array<uint64_t, sRing> aRing = {};
			std::unique_ptr<MX_DIS_INSTRUCTION> upInstr = std::make_unique<MX_DIS_INSTRUCTION>();
			MX_DIS_CONTEXT dcContext = _dcContext;
			size_t I = 0;
			for ( ; ui64Addr < _ui64Address; ++I ) {
				aRing[I%sRing] = ui64Addr;
				const size_t sOff = size_t( ui64Addr - _ui64Base );
				dcContext.ui64Address = ui64Addr;
				Decode( _pui8Block + sOff, _sSize - sOff, dcContext, MX_DDL_LENGTH, (*upInstr) );
				size_t sLen = (*upInstr).ui8Size;
				if ( !sLen ) { sLen = MinBytes(); }
				if ( ((*upInstr).ui32Effects & MX_DEF_MODE_CHANGE) && (*upInstr).ui32ModeAfter ) { dcContext.ui32Mode = (*upInstr).ui32ModeAfter; }
				ui64Addr += sLen;
			}
			if ( I < _sCount ) { return aRing[0]; }
			return aRing[(I-_sCount)%sRing];
		}
		catch ( ... ) { return _ui64Address; }
	}

	/**
	 * Finds the address of the instruction a number of instructions after an address (OllyDbg Disassembleforward()).
	 *
	 * \param _pui8Block The bytes of a block of code.
	 * \param _ui64Base The address of the first byte of the block.
	 * \param _sSize The size of the block.
	 * \param _ui64Address The address to step forward from.
	 * \param _sCount The number of instructions to step forward.
	 * \param _dcContext How to decode.
	 * \return Returns the address found, or the end of the block if it was reached.
	 **/
	uint64_t CDisassemblerBase::Forward( const uint8_t * _pui8Block, uint64_t _ui64Base, size_t _sSize, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const {
		if ( !_pui8Block || !_sSize ) { return _ui64Address; }
		const uint64_t ui64End = (UINT64_MAX - _ui64Base < _sSize) ? UINT64_MAX : (_ui64Base + _sSize);
		uint64_t ui64Addr = std::clamp( _ui64Address, _ui64Base, ui64End );
		try {
			std::unique_ptr<MX_DIS_INSTRUCTION> upInstr = std::make_unique<MX_DIS_INSTRUCTION>();
			MX_DIS_CONTEXT dcContext = _dcContext;
			for ( size_t I = 0; I < _sCount && ui64Addr < ui64End; ++I ) {
				const size_t sOff = size_t( ui64Addr - _ui64Base );
				dcContext.ui64Address = ui64Addr;
				Decode( _pui8Block + sOff, _sSize - sOff, dcContext, MX_DDL_LENGTH, (*upInstr) );
				size_t sLen = std::min<size_t>( (*upInstr).ui8Size ? (*upInstr).ui8Size : MinBytes(), _sSize - sOff );
				if ( ((*upInstr).ui32Effects & MX_DEF_MODE_CHANGE) && (*upInstr).ui32ModeAfter ) { dcContext.ui32Mode = (*upInstr).ui32ModeAfter; }
				ui64Addr += sLen;
			}
		}
		catch ( ... ) {}
		return ui64Addr;
	}

	/**
	 * Decodes the instruction at an address of memory, at the level set in the options.
	 *
	 * \param _dmMemory The memory.
	 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) and how to decode.
	 * \param _diInstruction Receives the instruction.
	 * \return Returns true if the instruction was decoded without errors.
	 **/
	bool CDisassemblerBase::DecodeAt( const CDisasmMemory &_dmMemory, const MX_DIS_CONTEXT &_dcContext, MX_DIS_INSTRUCTION &_diInstruction ) const {
		uint8_t ui8Buffer[MX_DL_MAX_BYTES];
		const size_t sWant = std::min<size_t>( MaxBytes(), sizeof( ui8Buffer ) );
		const size_t sRead = std::min( _dmMemory.Read( _dcContext.ui64Address, ui8Buffer, sWant ), sWant );
		if ( !sRead ) {
			Reset( _diInstruction, _dcContext, Architecture() );
			_diInstruction.ui32Errors = MX_DER_NO_MEMORY;
			return false;
		}
		return Decode( ui8Buffer, sRead, _dcContext, m_ddoOptions.ui8Level, _diInstruction );
	}

	/**
	 * Finds the address of the instruction a number of instructions before an address of memory.
	 *
	 * \param _dmMemory The memory.
	 * \param _ui64Address The address to step back from.
	 * \param _sCount The number of instructions to step back (at most MX_DL_MAX_BACK).
	 * \param _dcContext How to decode.
	 * \return Returns the address found.
	 **/
	uint64_t CDisassemblerBase::BackwardInMemory( const CDisasmMemory &_dmMemory, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const {
		_sCount = std::min<size_t>( _sCount, MX_DL_MAX_BACK );
		if ( !_sCount ) { return _ui64Address; }
		try {
			const uint64_t ui64Back = uint64_t( MaxBytes() ) * (_sCount + 3);
			uint64_t ui64Start = (_ui64Address >= ui64Back) ? (_ui64Address - ui64Back) : 0;
			const size_t sAfter = MaxBytes();
			std::vector<uint8_t> vBytes;
			size_t sRead = 0;
			while ( ui64Start < _ui64Address ) {
				const size_t sWindow = size_t( _ui64Address - ui64Start ) + sAfter;
				vBytes.resize( sWindow );
				sRead = std::min( _dmMemory.Read( ui64Start, vBytes.data(), sWindow ), sWindow );
				if ( sRead >= size_t( _ui64Address - ui64Start ) ) { break; }
				ui64Start += (_ui64Address - ui64Start + 1) / 2;
			}
			if ( ui64Start >= _ui64Address || !sRead ) { return _ui64Address; }
			return Backward( vBytes.data(), ui64Start, sRead, _ui64Address, _sCount, _dcContext );
		}
		catch ( ... ) { return _ui64Address; }
	}

	/**
	 * Finds the address of the instruction a number of instructions after an address of memory.
	 *
	 * \param _dmMemory The memory.
	 * \param _ui64Address The address to step forward from.
	 * \param _sCount The number of instructions to step forward.
	 * \param _dcContext How to decode.
	 * \return Returns the address found (the end of readable memory if it was reached).
	 **/
	uint64_t CDisassemblerBase::ForwardInMemory( const CDisasmMemory &_dmMemory, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const {
		uint64_t ui64Addr = _ui64Address;
		try {
			std::unique_ptr<MX_DIS_INSTRUCTION> upInstr = std::make_unique<MX_DIS_INSTRUCTION>();
			MX_DIS_CONTEXT dcContext = _dcContext;
			uint8_t ui8Buffer[MX_DL_MAX_BYTES];
			const size_t sWant = std::min<size_t>( MaxBytes(), sizeof( ui8Buffer ) );
			for ( size_t I = 0; I < _sCount; ++I ) {
				const size_t sRead = std::min( _dmMemory.Read( ui64Addr, ui8Buffer, sWant ), sWant );
				if ( !sRead ) { break; }
				dcContext.ui64Address = ui64Addr;
				Decode( ui8Buffer, sRead, dcContext, MX_DDL_LENGTH, (*upInstr) );
				const size_t sLen = std::min<size_t>( (*upInstr).ui8Size ? (*upInstr).ui8Size : MinBytes(), sRead );
				if ( ((*upInstr).ui32Effects & MX_DEF_MODE_CHANGE) && (*upInstr).ui32ModeAfter ) { dcContext.ui32Mode = (*upInstr).ui32ModeAfter; }
				if ( UINT64_MAX - ui64Addr < sLen ) { break; }
				ui64Addr += sLen;
			}
		}
		catch ( ... ) {}
		return ui64Addr;
	}

	/**
	 * Evaluates the condition of an instruction.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dcsState What is known of the CPU.
	 * \return Returns an MX_DIS_CONDITION_RESULT value.
	 **/
	uint8_t CDisassemblerBase::EvaluateCondition( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_CPU_STATE &_dcsState ) const {
		return EvaluateCondition( _diInstruction.ui8Condition, _dcsState );
	}

	/**
	 * Prepares an instruction for decoding: clears it and fills in the address, mode, and instruction set.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dcContext Where and how it is decoded.
	 * \param _ui32Architecture The instruction set.
	 **/
	void CDisassemblerBase::Reset( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Architecture ) {
		static const MX_DIS_INSTRUCTION diDefault;
		_diInstruction = diDefault;
		_diInstruction.ui64Address = _dcContext.ui64Address;
		_diInstruction.ui64NextAddress = _dcContext.ui64Address;
		_diInstruction.ui32Architecture = _ui32Architecture;
		_diInstruction.ui32Mode = _dcContext.ui32Mode;
		_diInstruction.ui32ModeAfter = _dcContext.ui32Mode;
		_diInstruction.ui8BundleSlot = _dcContext.ui8BundleSlot;
	}

	/**
	 * Adds an operand.
	 *
	 * \param _diInstruction The instruction.
	 * \param _doOperand The operand.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddOperand( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_OPERAND &_doOperand ) {
		if ( _diInstruction.ui8OperandCount >= MX_DL_MAX_OPERANDS ) { return false; }
		_diInstruction.oOperands[_diInstruction.ui8OperandCount++] = _doOperand;
		return true;
	}

	/**
	 * Adds a prefix (and its bit in MX_DIS_INSTRUCTION::ui64Prefixes).
	 *
	 * \param _diInstruction The instruction.
	 * \param _dpPrefix The prefix.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddPrefix( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_PREFIX &_dpPrefix ) {
		if ( _diInstruction.ui8PrefixCount >= MX_DL_MAX_PREFIXES ) { return false; }
		_diInstruction.pPrefixes[_diInstruction.ui8PrefixCount++] = _dpPrefix;
		if ( _dpPrefix.ui8Kind < 64 ) { _diInstruction.ui64Prefixes |= (1ULL << _dpPrefix.ui8Kind); }
		return true;
	}

	/**
	 * Adds a register to the registers read, unless it is already there.
	 *
	 * \param _diInstruction The instruction.
	 * \param _drRegister The register.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddRead( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_REGISTER &_drRegister ) {
		if ( !_drRegister.Valid() ) { return true; }
		for ( uint8_t I = 0; I < _diInstruction.ui8ReadCount; ++I ) {
			if ( _diInstruction.rRead[I].ui32Id == _drRegister.ui32Id ) { return true; }
		}
		if ( _diInstruction.ui8ReadCount >= MX_DL_MAX_REGISTERS ) { return false; }
		_diInstruction.rRead[_diInstruction.ui8ReadCount++] = _drRegister;
		return true;
	}

	/**
	 * Adds a register to the registers written, unless it is already there.
	 *
	 * \param _diInstruction The instruction.
	 * \param _drRegister The register.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddWritten( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_REGISTER &_drRegister ) {
		if ( !_drRegister.Valid() ) { return true; }
		for ( uint8_t I = 0; I < _diInstruction.ui8WrittenCount; ++I ) {
			if ( _diInstruction.rWritten[I].ui32Id == _drRegister.ui32Id ) { return true; }
		}
		if ( _diInstruction.ui8WrittenCount >= MX_DL_MAX_REGISTERS ) { return false; }
		_diInstruction.rWritten[_diInstruction.ui8WrittenCount++] = _drRegister;
		return true;
	}

	/**
	 * Adds an encoding field.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfField The field.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddField( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FIELD &_dfField ) {
		if ( _diInstruction.ui8FieldCount >= MX_DL_MAX_FIELDS ) { return false; }
		_diInstruction.fFields[_diInstruction.ui8FieldCount++] = _dfField;
		return true;
	}

	/**
	 * Adds a relocatable span (and MX_DOF_RELOCATABLE to its operand).
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfFixup The span.
	 * \return Returns false if there is no room or the span is outside of the instruction.
	 **/
	bool CDisassemblerBase::AddFixup( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FIXUP &_dfFixup ) {
		if ( _diInstruction.ui8FixupCount >= MX_DL_MAX_FIXUPS ) { return false; }
		if ( !_dfFixup.ui8Bytes || size_t( _dfFixup.ui8Offset ) + _dfFixup.ui8Bytes > MX_DL_MAX_BYTES ) { return false; }
		_diInstruction.fFixups[_diInstruction.ui8FixupCount++] = _dfFixup;
		if ( _dfFixup.ui8Operand < _diInstruction.ui8OperandCount && _dfFixup.ui8Operand < MX_DL_MAX_OPERANDS ) {
			_diInstruction.oOperands[_dfFixup.ui8Operand].ui32Flags |= MX_DOF_RELOCATABLE;
		}
		return true;
	}

	/**
	 * Adds a control-flow destination (and MX_DFF_TARGET_KNOWN), unless it is already there.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui64Target The destination.
	 * \return Returns false if there is no room.
	 **/
	bool CDisassemblerBase::AddTarget( MX_DIS_INSTRUCTION &_diInstruction, uint64_t _ui64Target ) {
		for ( uint8_t I = 0; I < _diInstruction.ui8TargetCount; ++I ) {
			if ( _diInstruction.ui64Targets[I] == _ui64Target ) { return true; }
		}
		if ( _diInstruction.ui8TargetCount >= MX_DL_MAX_TARGETS ) { return false; }
		_diInstruction.ui64Targets[_diInstruction.ui8TargetCount++] = _ui64Target;
		_diInstruction.ui32FlowFlags |= MX_DFF_TARGET_KNOWN;
		return true;
	}

	/**
	 * Reads an unsigned value of up to 8 bytes.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sBytes The number of bytes (1 to 8).
	 * \param _ui8Endian The byte order (MX_DIS_ENDIAN; MX_DE_BI_BIG and MX_DE_BIG read big-endian, anything else little-endian).
	 * \return Returns the value.
	 **/
	uint64_t CDisassemblerBase::ReadValue( const uint8_t * _pui8Bytes, size_t _sBytes, uint8_t _ui8Endian ) {
		if ( !_pui8Bytes ) { return 0; }
		_sBytes = std::min<size_t>( _sBytes, sizeof( uint64_t ) );
		uint64_t ui64Ret = 0;
		const bool bBig = _ui8Endian == MX_DE_BIG || _ui8Endian == MX_DE_BI_BIG;
		for ( size_t I = 0; I < _sBytes; ++I ) {
			const uint64_t ui64Byte = _pui8Bytes[bBig ? I : (_sBytes - 1 - I)];
			ui64Ret = (ui64Ret << 8) | ui64Byte;
		}
		return ui64Ret;
	}

	/**
	 * Sign-extends a value.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Bits The number of bits of the value (1 to 64).
	 * \return Returns the sign-extended value.
	 **/
	int64_t CDisassemblerBase::SignExtend( uint64_t _ui64Value, uint32_t _ui32Bits ) {
		if ( !_ui32Bits ) { return 0; }
		if ( _ui32Bits >= 64 ) { return int64_t( _ui64Value ); }
		const uint64_t ui64Mask = (1ULL << _ui32Bits) - 1ULL;
		const uint64_t ui64Sign = 1ULL << (_ui32Bits - 1);
		_ui64Value &= ui64Mask;
		return int64_t( (_ui64Value ^ ui64Sign) - ui64Sign );
	}

	/**
	 * Gets the condition of a flag.
	 *
	 * \param _dcsState What is known of the CPU.
	 * \param _ui64Flag The flag (MX_DIS_STATUS_FLAGS).
	 * \param _bValue Receives the value of the flag.
	 * \return Returns true if the value of the flag is known.
	 **/
	bool CDisassemblerBase::Flag( const MX_DIS_CPU_STATE &_dcsState, uint64_t _ui64Flag, bool &_bValue ) {
		if ( (_dcsState.ui64FlagsKnown & _ui64Flag) != _ui64Flag ) { return false; }
		_bValue = (_dcsState.ui64Flags & _ui64Flag) != 0;
		return true;
	}

}	// namespace mx
