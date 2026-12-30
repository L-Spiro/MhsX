#pragma once

#include "../MXMhsX.h"
#include "MXDisasmAnalysis.h"


namespace mx {

	/**
	 * Class CDisasmMipsAnalysis
	 * \brief Knowledge of MIPS code for the analysis: addresses built with LUI and ADDIU/ORI or reached through the global pointer,
	 *	jumps through registers whose values are known, and jump tables (sltiu/sll/lui/addu/lw/jr).
	 */
	class CDisasmMipsAnalysis : public CDisasmAnalysis::CHelper {
	public :
		// == Enumerations.
		/** Indices of CDisasmAnalysis::MX_TRACK::ui64Global[]. */
		enum MX_GLOBALS : uint32_t {
			MX_G_GP																	= 0,				/**< The global pointer ($gp). */
		};

		/** Pending effects (CDisasmAnalysis::MX_TRACK::ui32Pending). */
		enum MX_PENDING : uint32_t {
			MX_P_NONE																= 0,				/**< None. */
			MX_P_CALL																= 1,				/**< A call: caller-saved registers are lost after the delay slot. */
		};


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

		/**
		 * Starts following a new path (the global pointer stays known once it has been set).
		 *
		 * \param _tTrack The state.
		 **/
		virtual void														Begin( CDisasmAnalysis::MX_TRACK &_tTrack ) const override;

		/**
		 * Follows an instruction along a path, filling in the addresses it uses when registers holding them are known.
		 *
		 * \param _daAnalysis The analysis (for reading memory).
		 * \param _tTrack The state, updated.
		 * \param _diInstruction The instruction, to which addresses may be added.
		 **/
		virtual void														Track( const CDisasmAnalysis &_daAnalysis, CDisasmAnalysis::MX_TRACK &_tTrack, MX_DIS_INSTRUCTION &_diInstruction ) const override;


	protected :
		// == Types.
		/** A value in terms of a constant and one unknown register (for jump tables). */
		struct MX_VALUE {
			uint64_t														ui64Constant = 0;										/**< The constant part. */
			uint32_t														ui32Index = UINT32_MAX;									/**< The register whose unknown value is scaled and added, or UINT32_MAX. */
			uint32_t														ui32Scale = 0;											/**< The scale of the index. */
			bool															bValid = false;											/**< True if the value could be expressed. */
		};


		// == Functions.
		/**
		 * Expresses a register's value before an instruction of the history.
		 *
		 * \param _pdiHistory The instructions, oldest first.
		 * \param _sPosition The instruction before which the value is wanted.
		 * \param _ui32Register The register.
		 * \param _ui32Depth The recursion depth.
		 * \return Returns the value.
		 **/
		static MX_VALUE														Evaluate( const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sPosition, uint32_t _ui32Register, uint32_t _ui32Depth );

		/**
		 * Gets the general register an instruction writes as its first operand.
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns the register (0-31), or UINT32_MAX.
		 **/
		static uint32_t														Destination( const MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets a general register operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Operand The operand.
		 * \return Returns the register (0-31), or UINT32_MAX if the operand is not a general register.
		 **/
		static uint32_t														Gpr( const MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Operand );
	};

}	// namespace mx
