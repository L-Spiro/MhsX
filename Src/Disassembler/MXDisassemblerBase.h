#pragma once

#include "../MXMhsX.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmIsa.h"
#include "MXDisasmTypes.h"


namespace mx {

	/**
	 * Class CDisassemblerBase
	 * \brief The base of instruction decoders.  Each instance has its own options, and Decode() keeps no state, so one instance can
	 *	decode on many threads and any number of instances can exist at once.
	 *
	 * Decoding fills an MX_DIS_INSTRUCTION with everything known about an instruction (at least everything OllyDbg's Disasm() reports):
	 *	its length, bytes, prefixes, mnemonic, operands, flow, destinations, conditions, registers and flags read and written, effects,
	 *	errors, warnings, encoding fields, relocatable spans, and timing.  Text is made from it by a CDisasmFormatterBase.
	 **/
	class CDisassemblerBase {
	public :
		CDisassemblerBase();
		virtual ~CDisassemblerBase();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns an MX_DIS_ARCHITECTURE value.
		 **/
		virtual uint32_t											Architecture() const = 0;

		/**
		 * Decodes one instruction (OllyDbg Disasm()).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.  Fewer bytes than the instruction needs gives MX_DER_TRUNCATED.
		 * \param _dcContext Where and how to decode.
		 * \param _ui8Level How much to work out (MX_DIS_DECODE_LEVEL).
		 * \param _diInstruction Receives the instruction.  Its ui8Size is at least 1 (or the smallest instruction) whenever _sSize is not 0,
		 *	even for bytes that do not form an instruction, so that callers can step past them.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		virtual bool												Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const = 0;

		/**
		 * Gets the properties of the instruction set.
		 *
		 * \return Returns the properties.
		 **/
		virtual const MX_DIS_ISA_INFO &								IsaInfo() const;

		/**
		 * Gets the length of an instruction.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where and how to decode.
		 * \return Returns the length in bytes (at least the smallest instruction, but no more than _sSize), or 0 if _sSize is 0.
		 **/
		virtual size_t												Length( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext ) const;

		/**
		 * Determines whether bytes are padding used to align code (OllyDbg Isfilling()).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext Where and how to decode.
		 * \param _ui32Align The alignment the padding leads up to (a power of 2), or 0.
		 * \return Returns the length of the padding instruction, or 0 if the bytes are not padding.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const;

		/**
		 * Evaluates a condition (OllyDbg Checkcondition()).  The base class evaluates conditions on status flags; instruction sets with
		 *	other kinds of conditions override it.
		 *
		 * \param _ui8Condition The condition (MX_DIS_CONDITION).
		 * \param _dcsState What is known of the CPU.
		 * \return Returns an MX_DIS_CONDITION_RESULT value.
		 **/
		virtual uint8_t												EvaluateCondition( uint8_t _ui8Condition, const MX_DIS_CPU_STATE &_dcsState ) const;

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
		virtual uint64_t											Backward( const uint8_t * _pui8Block, uint64_t _ui64Base, size_t _sSize, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const;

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
		virtual uint64_t											Forward( const uint8_t * _pui8Block, uint64_t _ui64Base, size_t _sSize, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const;

		/**
		 * Decodes the instruction at an address of memory, at the level set in the options.
		 *
		 * \param _dmMemory The memory.
		 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) and how to decode.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		bool														DecodeAt( const CDisasmMemory &_dmMemory, const MX_DIS_CONTEXT &_dcContext, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Finds the address of the instruction a number of instructions before an address of memory.
		 *
		 * \param _dmMemory The memory.
		 * \param _ui64Address The address to step back from.
		 * \param _sCount The number of instructions to step back (at most MX_DL_MAX_BACK).
		 * \param _dcContext How to decode.
		 * \return Returns the address found.
		 **/
		uint64_t													BackwardInMemory( const CDisasmMemory &_dmMemory, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const;

		/**
		 * Finds the address of the instruction a number of instructions after an address of memory.
		 *
		 * \param _dmMemory The memory.
		 * \param _ui64Address The address to step forward from.
		 * \param _sCount The number of instructions to step forward.
		 * \param _dcContext How to decode.
		 * \return Returns the address found (the end of readable memory if it was reached).
		 **/
		uint64_t													ForwardInMemory( const CDisasmMemory &_dmMemory, uint64_t _ui64Address, size_t _sCount, const MX_DIS_CONTEXT &_dcContext ) const;

		/**
		 * Evaluates the condition of an instruction.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dcsState What is known of the CPU.
		 * \return Returns an MX_DIS_CONDITION_RESULT value.
		 **/
		uint8_t														EvaluateCondition( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_CPU_STATE &_dcsState ) const;

		/**
		 * Gets the most bytes one instruction can have.
		 *
		 * \return Returns the most bytes (at most MX_DL_MAX_BYTES).
		 **/
		size_t														MaxBytes() const { return CDisasmIsa::MaxBytes( IsaInfo() ); }

		/**
		 * Gets the fewest bytes one instruction can have.
		 *
		 * \return Returns the fewest bytes (at least 1).
		 **/
		size_t														MinBytes() const { return CDisasmIsa::MinBytes( IsaInfo() ); }

		/**
		 * Gets the options.
		 *
		 * \return Returns the options.
		 **/
		inline const MX_DIS_DECODE_OPTIONS &						Options() const { return m_ddoOptions; }

		/**
		 * Sets the options.
		 *
		 * \param _ddoOptions The new options.
		 **/
		inline void													SetOptions( const MX_DIS_DECODE_OPTIONS &_ddoOptions ) { m_ddoOptions = _ddoOptions; }

		/**
		 * Prepares an instruction for decoding: clears it and fills in the address, mode, and instruction set.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dcContext Where and how it is decoded.
		 * \param _ui32Architecture The instruction set.
		 **/
		static void													Reset( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Architecture );

		/**
		 * Adds an operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _doOperand The operand.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddOperand( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_OPERAND &_doOperand );

		/**
		 * Adds a prefix (and its bit in MX_DIS_INSTRUCTION::ui64Prefixes).
		 *
		 * \param _diInstruction The instruction.
		 * \param _dpPrefix The prefix.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddPrefix( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_PREFIX &_dpPrefix );

		/**
		 * Adds a register to the registers read, unless it is already there.
		 *
		 * \param _diInstruction The instruction.
		 * \param _drRegister The register.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddRead( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_REGISTER &_drRegister );

		/**
		 * Adds a register to the registers written, unless it is already there.
		 *
		 * \param _diInstruction The instruction.
		 * \param _drRegister The register.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddWritten( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_REGISTER &_drRegister );

		/**
		 * Adds an encoding field.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfField The field.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddField( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FIELD &_dfField );

		/**
		 * Adds a relocatable span (and MX_DOF_RELOCATABLE to its operand).
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfFixup The span.
		 * \return Returns false if there is no room or the span is outside of the instruction.
		 **/
		static bool													AddFixup( MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FIXUP &_dfFixup );

		/**
		 * Adds a control-flow destination (and MX_DFF_TARGET_KNOWN), unless it is already there.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui64Target The destination.
		 * \return Returns false if there is no room.
		 **/
		static bool													AddTarget( MX_DIS_INSTRUCTION &_diInstruction, uint64_t _ui64Target );

		/**
		 * Reads an unsigned value of up to 8 bytes.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sBytes The number of bytes (1 to 8).
		 * \param _ui8Endian The byte order (MX_DIS_ENDIAN; MX_DE_BI_BIG and MX_DE_BIG read big-endian, anything else little-endian).
		 * \return Returns the value.
		 **/
		static uint64_t												ReadValue( const uint8_t * _pui8Bytes, size_t _sBytes, uint8_t _ui8Endian );

		/**
		 * Sign-extends a value.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Bits The number of bits of the value (1 to 64).
		 * \return Returns the sign-extended value.
		 **/
		static int64_t												SignExtend( uint64_t _ui64Value, uint32_t _ui32Bits );


	protected :
		// == Members.
		/** The options. */
		MX_DIS_DECODE_OPTIONS										m_ddoOptions;


		// == Functions.
		/**
		 * Gets the condition of a flag.
		 *
		 * \param _dcsState What is known of the CPU.
		 * \param _ui64Flag The flag (MX_DIS_STATUS_FLAGS).
		 * \param _bValue Receives the value of the flag.
		 * \return Returns true if the value of the flag is known.
		 **/
		static bool													Flag( const MX_DIS_CPU_STATE &_dcsState, uint64_t _ui64Flag, bool &_bValue );
	};

}	// namespace mx
