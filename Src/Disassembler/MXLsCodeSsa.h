#pragma once

#include "MXDisasmDocument.h"
#include "MXLsCode.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CLsFunction
	 * \brief A function translated into LS-code in SSA form, simplified.
	 *
	 * Build() translates every instruction of the function (the blocks of CDisasmFlowGraph), rewrites partial registers as parts of
	 *	their parents, splits blocks at branches within instructions (repeated string operations), places MULTIEQUAL (phi) operations
	 *	where values flow together (semi-pruned SSA), and renames every register and temporary so that each version is written once.
	 *	Simplify() then folds constants, propagates copies, applies algebraic identities, merges repeated computations (common
	 *	subexpressions, using the dominator tree), and removes operations whose results are never observed.  At calls and exits the registers (and, if the lifter says so, the flags) are observable.
	 *	Within a function, a BRANCH or CBRANCH to a constant names the index of its destination block (MX_FL_NO_BLOCK if it leaves).
	 **/
	class CLsFunction {
	public :
		// == Enumerations.
		/** Results of Build(). */
		enum MX_BUILD_RESULTS : uint8_t {
			MX_FR_OK,																				/**< The function was built. */
			MX_FR_NO_FUNCTION,																		/**< No function holds the address. */
			MX_FR_NO_LIFTER,																		/**< The instruction set has no translation into LS-code. */
			MX_FR_TOO_LARGE,																		/**< The function is too large. */
			MX_FR_FAILED,																			/**< Memory ran out. */
		};

		/** Limits. */
		enum MX_FUNCTION_LIMITS : uint32_t {
			MX_FL_MAX_OPS													= 4000000,				/**< The most operations of a function. */
			MX_FL_MAX_PASSES												= 24,					/**< The most rounds of simplification. */
			MX_FL_NO_BLOCK													= 0xFFFFFFFFU,			/**< No block. */
		};


		// == Types.
		/** An operation in SSA form. */
		struct MX_SSA_OP {
			CLsCode::MX_OP													oOp;													/**< The operation (MULTIEQUAL keeps its inputs in vPhi). */
			std::vector<CLsCode::MX_VARNODE>								vPhi;													/**< The inputs of a MULTIEQUAL, one per predecessor. */
			std::vector<CLsCode::MX_VARNODE>								vLive;													/**< Values a call may read, one per Observable() register. */
		};

		/** A block in SSA form. */
		struct MX_SSA_BLOCK {
			std::vector<MX_SSA_OP>											vOps;													/**< The operations. */
			std::vector<uint32_t>											vSucc;													/**< The successors. */
			std::vector<uint32_t>											vPred;													/**< The predecessors. */
			std::vector<CLsCode::MX_VARNODE>								vExitLive;												/**< Values observable when the block leaves the function, one per Observable() register. */
			uint64_t														ui64Address = 0;										/**< The address of the first instruction. */
			uint32_t														ui32Idom = MX_FL_NO_BLOCK;								/**< The immediate dominator. */
			bool															bExit = false;											/**< True if the block leaves the function. */
		};

		/** Totals. */
		struct MX_STATS {
			size_t															sInstructions = 0;										/**< Instructions translated. */
			size_t															sInexact = 0;											/**< Instructions translated with intrinsics or not translated. */
			size_t															sOpsLifted = 0;											/**< Operations after translation (with partial registers rewritten). */
			size_t															sOpsFinal = 0;											/**< Operations after simplification. */
			size_t															sPhis = 0;												/**< MULTIEQUAL operations after simplification. */
			size_t															sPasses = 0;											/**< Rounds of simplification run. */
		};


		// == Functions.
		/**
		 * Builds the SSA form of the function that holds an address.
		 *
		 * \param _ddDoc The document.
		 * \param _ui64Address The address.
		 * \return Returns an MX_BUILD_RESULTS value.
		 **/
		uint8_t																Build( const CDisasmDocument &_ddDoc, uint64_t _ui64Address );

		/**
		 * Simplifies the function.
		 **/
		void																Simplify();

		/**
		 * Checks the rules of SSA form (each version written once, every use reached by its definition, one MULTIEQUAL input per predecessor).
		 *
		 * \param _pwsError Receives a description of the first problem, or nullptr.
		 * \return Returns true if the function is in valid SSA form.
		 **/
		bool																Verify( std::wstring * _pwsError ) const;

		/**
		 * Writes the function as text.
		 *
		 * \param _vLines Receives the lines.
		 **/
		void																Print( std::vector<std::wstring> &_vLines ) const;

		/**
		 * Gets the blocks.
		 *
		 * \return Returns the blocks (block 0 is the entry).
		 **/
		const std::vector<MX_SSA_BLOCK> &									Blocks() const { return m_vBlocks; }

		/**
		 * Gets the lifter.
		 *
		 * \return Returns the lifter, or nullptr.
		 **/
		const CLsLifter *													Lifter() const { return m_pllLifter; }

		/**
		 * Gets the totals.
		 *
		 * \return Returns the totals.
		 **/
		const MX_STATS &													Stats() const { return m_sStats; }

		/**
		 * Gets the entry of the function.
		 *
		 * \return Returns the address.
		 **/
		uint64_t															Start() const { return m_ui64Start; }

		/**
		 * Gets the registers observable at calls and exits.  The values in MX_SSA_OP::vLive and MX_SSA_BLOCK::vExitLive are in the same order.
		 *
		 * \return Returns the registers.
		 **/
		const std::vector<CLsCode::MX_VARNODE> &							Observable() const { return m_vObservable; }


	protected :
		// == Types.
		/** An operation while blocks are formed. */
		struct MX_FLAT_OP {
			CLsCode::MX_OP													oOp;													/**< The operation. */
			size_t															sTarget = SIZE_MAX;										/**< The flat index a branch within the instruction goes to. */
			uint64_t														ui64Next = 0;											/**< The address of the next instruction. */
			bool															bLastOfInstruction = false;							/**< True for the last operation of an instruction. */
		};


		// == Members.
		/** The blocks. */
		std::vector<MX_SSA_BLOCK>											m_vBlocks;
		/** The lifter. */
		const CLsLifter *													m_pllLifter = nullptr;
		/** The totals. */
		MX_STATS															m_sStats;
		/** The entry of the function. */
		uint64_t															m_ui64Start = 0;
		/** The variables observable at calls and exits. */
		std::vector<CLsCode::MX_VARNODE>									m_vObservable;
		/** The number of variables. */
		uint32_t															m_ui32Vars = 0;
		/** The reachable blocks in reverse postorder. */
		std::vector<uint32_t>												m_vOrder;
		/** The preorder number of each block in the dominator tree. */
		std::vector<uint32_t>												m_vDomIn;
		/** The postorder number of each block in the dominator tree. */
		std::vector<uint32_t>												m_vDomOut;


		// == Functions.
		/**
		 * Rewrites the partial registers of an operation as parts of their parents and appends the result.
		 *
		 * \param _oOp The operation.
		 * \param _vOut Receives the operations.
		 * \param _ui64TempBase The offset added to temporaries.
		 * \param _ui64NextTemp The next free temporary offset (updated).
		 **/
		void																Normalize( const CLsCode::MX_OP &_oOp, std::vector<CLsCode::MX_OP> &_vOut, uint64_t _ui64TempBase, uint64_t &_ui64NextTemp ) const;

		/**
		 * Computes the immediate dominators.
		 *
		 * \param _vOrder Receives the blocks in reverse postorder.
		 **/
		void																Dominators( std::vector<uint32_t> &_vOrder );

		/**
		 * Determines whether one block dominates another (after Dominators()).
		 *
		 * \param _ui32A The block that may dominate.
		 * \param _ui32B The block that may be dominated.
		 * \return Returns true if every path from the entry to _ui32B passes through _ui32A.
		 **/
		bool																Dominates( uint32_t _ui32A, uint32_t _ui32B ) const {
			return _ui32A < m_vDomIn.size() && _ui32B < m_vDomIn.size() && m_vDomIn[_ui32A] <= m_vDomIn[_ui32B] && m_vDomOut[_ui32B] <= m_vDomOut[_ui32A];
		}

		/**
		 * Builds SSA form: places MULTIEQUAL operations and renames variables.
		 *
		 * \param _vOrder The blocks in reverse postorder.
		 **/
		void																ToSsa( const std::vector<uint32_t> &_vOrder );

		/**
		 * Determines whether a varnode is an SSA variable (a register or a temporary).
		 *
		 * \param _vVar The varnode.
		 * \return Returns true for registers and temporaries.
		 **/
		static bool															IsVar( const CLsCode::MX_VARNODE &_vVar ) { return _vVar.ui8Space == CLsCode::MX_LS_REGISTER || _vVar.ui8Space == CLsCode::MX_LS_TEMP; }

		/**
		 * Makes the key of a variable and version.
		 *
		 * \param _vVar The varnode.
		 * \return Returns the key.
		 **/
		static uint64_t														Key( const CLsCode::MX_VARNODE &_vVar ) { return (_vVar.ui64Offset << 25) ^ (uint64_t( _vVar.ui8Space ) << 62) ^ _vVar.ui32Version; }

		/**
		 * Propagates constants and copies and applies identities once over the function.
		 *
		 * \return Returns true if anything changed.
		 **/
		bool																Propagate();

		/**
		 * Removes operations whose results are never observed.
		 *
		 * \return Returns true if anything was removed.
		 **/
		bool																RemoveDead();

		/**
		 * Determines whether an operation must be kept even if its output is unused.
		 *
		 * \param _soOp The operation.
		 * \return Returns true for operations with effects or that touch memory or I/O.
		 **/
		static bool															Effectful( const MX_SSA_OP &_soOp );
	};

}	// namespace mx
