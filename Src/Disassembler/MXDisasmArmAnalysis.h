#pragma once

#include "../MXMhsX.h"
#include "MXDisasmAnalysis.h"


namespace mx {

	/**
	 * Class CDisasmArmAnalysis
	 * \brief Knowledge of ARM and Thumb code for the analysis: literal pools, addresses built in registers, branches through registers
	 *	whose values are known (with the Thumb bit), and jump tables (LDR PC tables, ADD PC tables of branches, and Thumb tables loaded
	 *	into a register).
	 */
	class CDisasmArmAnalysis : public CDisasmAnalysis::CHelper {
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

		/**
		 * Follows an instruction along a path, filling in the addresses it uses when registers holding them are known and the values
		 *	loaded from literal pools.
		 *
		 * \param _daAnalysis The analysis (for reading memory).
		 * \param _tTrack The state, updated.
		 * \param _diInstruction The instruction, to which addresses and destinations may be added.
		 **/
		virtual void														Track( const CDisasmAnalysis &_daAnalysis, CDisasmAnalysis::MX_TRACK &_tTrack, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Converts a code address read from memory to the address and the state it runs in (bit 0 set means Thumb).
		 *
		 * \param _ui64Address The address, changed in place.
		 * \param _ui32Mode The MX_DIS_MODE, changed in place.
		 **/
		virtual void														CodeAddress( uint64_t &_ui64Address, uint32_t &_ui32Mode ) const override;

		/**
		 * Reads a 32-bit little-endian word from the snapshot.
		 *
		 * \param _daAnalysis The analysis.
		 * \param _ui64Address The address.
		 * \param _ui32Value Receives the word.
		 * \return Returns true if the 4 bytes could be read.
		 **/
		static bool															ReadWord( const CDisasmAnalysis &_daAnalysis, uint64_t _ui64Address, uint32_t &_ui32Value );
	};

}	// namespace mx
