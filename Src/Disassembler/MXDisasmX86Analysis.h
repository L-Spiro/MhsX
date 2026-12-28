#pragma once

#include "../MXMhsX.h"
#include "MXDisasmAnalysis.h"


namespace mx {

	/**
	 * Class CDisasmX86Analysis
	 * \brief What the analysis needs to know about x86 code: the forms of jumps through tables that compilers generate.
	 *
	 * Recognizes jmp [table+index*size] (32-bit and 64-bit code, optionally through a table of byte indices), and jumps to a register
	 *	loaded from a table of 32-bit offsets that are added to a base (the image base for MSVC x64, the table for GCC and Clang).  The
	 *	number of entries comes from the cmp index, n / ja default that guards the jump.
	 **/
	class CDisasmX86Analysis : public CDisasmAnalysis::CHelper {
	public :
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
		virtual bool														JumpTable( const CDisasmAnalysis &_daAnalysis, const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sHistory,
			const MX_DIS_INSTRUCTION &_diJump, CDisasmAnalysis::MX_JUMP_TABLE &_jtTable ) const override;


	protected :
		// == Enumerations.
		/** Kinds of values (MX_VALUE::ui8Kind). */
		enum MX_VALUE_KINDS : uint8_t {
			MX_VK_UNKNOWN,																			/**< Not known. */
			MX_VK_CONSTANT,																			/**< A constant (MX_VALUE::ui64Value). */
			MX_VK_LOAD,																				/**< A value loaded from a table, plus MX_VALUE::ui64Value. */
		};


		// == Types.
		/** What is known of the value of a register. */
		struct MX_VALUE {
			uint64_t														ui64Value = 0;											/**< The constant, or the amount added to a loaded value. */
			uint64_t														ui64Table = 0;											/**< The address of the table a value was loaded from. */
			uint32_t														ui32Index = MX_DV_NO_REGISTER;							/**< The full register holding the index into the table. */
			uint32_t														ui32Position = 0;										/**< The position in the history of the load. */
			uint8_t															ui8Bytes = 0;											/**< The size of each entry, in bytes. */
			uint8_t															ui8Kind = MX_VK_UNKNOWN;								/**< MX_VALUE_KINDS. */
			bool															bSigned = false;										/**< The entries are sign-extended. */
		};

		/** A history of instructions. */
		struct MX_HISTORY {
			const MX_DIS_INSTRUCTION *										pdiInstructions = nullptr;								/**< The instructions, oldest first. */
			size_t															sCount = 0;												/**< The number of instructions. */
			uint32_t														ui32AddressBits = 64;									/**< The size of addresses. */
		};


		// == Functions.
		/**
		 * Finds what is known of a register before a position in the history.
		 *
		 * \param _hHistory The history.
		 * \param _sPosition The position (the instructions before it are searched).
		 * \param _ui32Register The full register.
		 * \param _ui32Depth The depth of recursion.
		 * \return Returns the value.
		 **/
		static MX_VALUE														Evaluate( const MX_HISTORY &_hHistory, size_t _sPosition, uint32_t _ui32Register, uint32_t _ui32Depth );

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
		static bool															Bound( const CDisasmAnalysis &_daAnalysis, const MX_HISTORY &_hHistory, size_t _sPosition, uint32_t _ui32Register,
			CDisasmAnalysis::MX_JUMP_TABLE &_jtTable );

		/**
		 * Gets the full register an operand writes, if its first operand is a register that it writes.
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns the parent register, or MX_DV_NO_REGISTER.
		 **/
		static uint32_t														Destination( const MX_DIS_INSTRUCTION &_diInstruction );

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
		static bool															ConstantPart( const MX_HISTORY &_hHistory, size_t _sPosition, const MX_DIS_MEMORY &_dmMemory, uint32_t _ui32Depth,
			uint64_t &_ui64Address );
	};

}	// namespace mx
