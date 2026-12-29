#pragma once

#include "../MXMhsX.h"
#include "MXLsCode.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmDataFlow
	 * \brief Follows the values of registers, stack slots, and memory through a function by running its LS-code abstractly.
	 *
	 * Each value is unknown, a constant, or the stack pointer at the entry of the function plus a constant.  States meet where paths
	 *	join (values that differ become unknown) and the function is run until nothing changes.  From this come the height of the stack
	 *	before each instruction (stack-pointer tracking), the registers whose values are known, the targets of indirect jumps and calls
	 *	whose operands are known, and, where the context models a mapper (the NES), which bank is mapped.
	 *
	 * Nothing here depends on an operating system: the context gives the translations, constant memory, and what calls do.
	 **/
	class CDisasmDataFlow {
	public :
		// == Enumerations.
		/** Kinds of values. */
		enum MX_VALUE_KINDS : uint8_t {
			MX_VK_UNKNOWN,																			/**< Not known. */
			MX_VK_CONSTANT,																			/**< A constant. */
			MX_VK_STACK,																			/**< The stack pointer at the entry plus a constant. */
		};

		/** Kinds of resolved targets. */
		enum MX_TARGET_KINDS : uint8_t {
			MX_TK_NONE,																				/**< None. */
			MX_TK_JUMP,																				/**< An indirect jump. */
			MX_TK_CALL,																				/**< An indirect call. */
			MX_TK_RETURN,																			/**< A return to a known address (an address pushed and returned to). */
		};

		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_L_PASSES														= 48,					/**< Each instruction is run at most this many times. */
			MX_L_INNER														= 512,					/**< The most operations run within one instruction. */
			MX_L_SLOTS														= 256,					/**< The most stack slots or memory cells tracked. */
			MX_L_INSTRUCTIONS												= 65536,				/**< The most instructions of a function. */
		};


		// == Types.
		/** A value. */
		struct MX_VALUE {
			uint64_t														ui64Value = 0;											/**< The constant, or the offset from the stack pointer at the entry. */
			uint8_t															ui8Kind = MX_VK_UNKNOWN;								/**< MX_VALUE_KINDS. */
			uint8_t															ui8Bytes = 8;											/**< The number of low bytes of a constant that are known. */


			// == Operators.
			/**
			 * Compares values.
			 *
			 * \param _vOther The other value.
			 * \return Returns true if the values are the same.
			 **/
			bool															operator == ( const MX_VALUE &_vOther ) const {
				return ui8Kind == _vOther.ui8Kind && (ui8Kind == MX_VK_UNKNOWN || (ui64Value == _vOther.ui64Value && (ui8Kind != MX_VK_CONSTANT || ui8Bytes == _vOther.ui8Bytes)));
			}

			/**
			 * Compares values.
			 *
			 * \param _vOther The other value.
			 * \return Returns true if the values differ.
			 **/
			bool															operator != ( const MX_VALUE &_vOther ) const { return !((*this) == _vOther); }
		};

		/** The state of a bank mapper. */
		struct MX_BANK {
			uint64_t														ui64State = 0;											/**< The state (the meaning belongs to the context). */
			bool															bKnown = false;											/**< True if the state is known. */


			// == Operators.
			/**
			 * Compares states.
			 *
			 * \param _bOther The other state.
			 * \return Returns true if the states are the same.
			 **/
			bool															operator == ( const MX_BANK &_bOther ) const { return bKnown == _bOther.bKnown && (!bKnown || ui64State == _bOther.ui64State); }
		};

		/** A register whose value is known. */
		struct MX_KNOWN {
			uint32_t														ui32Register = 0;										/**< The index in CLsLifter::Registers(). */
			uint64_t														ui64Value = 0;											/**< The value. */
			uint8_t															ui8Bytes = 8;											/**< The number of low bytes known. */
		};

		/** What is known before and during one instruction. */
		struct MX_STEP {
			uint64_t														ui64Address = 0;										/**< The instruction. */
			int64_t															i64Stack = 0;											/**< The stack pointer before the instruction, less the stack pointer at the entry. */
			uint64_t														ui64Target = 0;											/**< The resolved target (if ui8Target). */
			MX_BANK															bBankBefore;											/**< The mapper before the instruction. */
			MX_BANK															bBankAfter;												/**< The mapper when the instruction transfers control (before a call is made). */
			MX_BANK															bBankOut;												/**< The mapper when the instruction is done (after a call returns). */
			std::vector<MX_KNOWN>											vKnown;													/**< General registers with known values before the instruction. */
			uint8_t															ui8Target = MX_TK_NONE;									/**< MX_TARGET_KINDS. */
			bool															bStack = false;											/**< True if i64Stack is known. */
			bool															bMapper = false;										/**< True if the instruction writes a register of the mapper. */
		};

		/** The results for a function. */
		struct MX_RESULT {
			std::vector<MX_STEP>											vSteps;													/**< The instructions reached, sorted by address. */
			int64_t															i64Lowest = 0;											/**< The lowest stack height reached (the size of the frame, negated). */
			uint32_t														ui32Purge = 0;											/**< The bytes of arguments the function removes from the stack when it returns. */
			bool															bBalanced = true;										/**< False if the stack differs between returns or is unknown at one. */
			bool															bReturns = false;										/**< True if a return was reached. */
			bool															bComplete = false;										/**< True if the run finished (it was not cut short). */


			// == Functions.
			/**
			 * Finds the step of an instruction.
			 *
			 * \param _ui64Address The address of the instruction.
			 * \return Returns the step, or nullptr.
			 **/
			const MX_STEP *													Step( uint64_t _ui64Address ) const;
		};

		/**
		 * Class CContext
		 * \brief What the run needs to know about the program.
		 **/
		class CContext {
		public :
			virtual ~CContext() {}


			// == Functions.
			/**
			 * Translates an instruction into LS-code.
			 *
			 * \param _ui64Address The address.
			 * \param _tTranslation Receives the translation.
			 * \return Returns true if the instruction was translated.
			 **/
			virtual bool													Lift( uint64_t _ui64Address, CLsCode::MX_TRANSLATION &_tTranslation ) const = 0;

			/**
			 * Determines whether an address is an instruction of the function being run.
			 *
			 * \param _ui64Address The address.
			 * \return Returns true if the run may continue there.
			 **/
			virtual bool													Member( uint64_t _ui64Address ) const = 0;

			/**
			 * Reads memory that does not change (ROM).
			 *
			 * \param _ui64Address The address.
			 * \param _ui32Size The size, in bytes (1 to 8).
			 * \param _bBank The mapper.
			 * \param _ui64Value Receives the little-endian value.
			 * \return Returns true if the memory is constant and was read.
			 **/
			virtual bool													ReadConstant( uint64_t /*_ui64Address*/, uint32_t /*_ui32Size*/, const MX_BANK &/*_bBank*/, uint64_t &/*_ui64Value*/ ) const { return false; }

			/**
			 * Applies a write to a register of the mapper.
			 *
			 * \param _ui64Address The address written.
			 * \param _vValue The value written.
			 * \param _bBank The mapper, updated.
			 * \return Returns true if the address belongs to the mapper (and is not memory).
			 **/
			virtual bool													MapperWrite( uint64_t /*_ui64Address*/, const MX_VALUE &/*_vValue*/, MX_BANK &/*_bBank*/ ) const { return false; }

			/**
			 * Applies the effect of a call on the mapper.
			 *
			 * \param _ui64Callee The function called.
			 * \param _vRegisters The registers at the call.
			 * \param _bBank The mapper, updated.
			 * \return Returns true if the effect is known (otherwise the mapper becomes unknown).
			 **/
			virtual bool													CallMapper( uint64_t /*_ui64Callee*/, const std::vector<MX_VALUE> &/*_vRegisters*/, MX_BANK &/*_bBank*/ ) const { return true; }

			/**
			 * Gets the bytes of arguments a function removes from the stack when it returns.
			 *
			 * \param _ui64Callee The function.
			 * \param _ui32Purge Receives the bytes.
			 * \return Returns true if the function is known.
			 **/
			virtual bool													Purge( uint64_t /*_ui64Callee*/, uint32_t &_ui32Purge ) const {
				_ui32Purge = 0;
				return false;
			}

			/**
			 * Determines whether a function of unknown cleanup leaves its arguments for the caller to remove (true for most conventions;
			 *	false where callees usually remove them and the caller does not adjust the stack after the call).
			 *
			 * \param _ui64Next The instruction after the call.
			 * \return Returns true if the caller removes the arguments.
			 **/
			virtual bool													CallerCleans( uint64_t /*_ui64Next*/ ) const { return true; }

			/**
			 * Determines whether a call never returns.
			 *
			 * \param _ui64Call The address of the call.
			 * \return Returns true if the code after the call is not reached through it.
			 **/
			virtual bool													NoReturn( uint64_t /*_ui64Call*/ ) const { return false; }

			/**
			 * Gets the targets of an indirect jump found by other means (a jump table).
			 *
			 * \param _ui64Jump The jump.
			 * \param _vTargets Receives the targets.
			 **/
			virtual void													IndirectTargets( uint64_t /*_ui64Jump*/, std::vector<uint64_t> &/*_vTargets*/ ) const {}
		};


		// == Functions.
		/**
		 * Runs a function.
		 *
		 * \param _llLifter The translator of the instruction set.
		 * \param _cContext The context.
		 * \param _ui64Entry The entry of the function.
		 * \param _bEntryBank The mapper at the entry.
		 * \param _rResult Receives the results.
		 * \return Returns false if the function could not be run (no stack pointer, or memory ran out).
		 **/
		static bool															Run( const CLsLifter &_llLifter, const CContext &_cContext, uint64_t _ui64Entry, const MX_BANK &_bEntryBank, MX_RESULT &_rResult );
	};

}	// namespace mx
