#pragma once

#include "MXDisasmTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CLsCode
	 * \brief LS-code (L. Spiro Code): the universal language every instruction set is translated into.
	 *
	 * An instruction becomes a short list of operations.  Each operation reads up to MX_LS_MAX_INPUTS values and writes at most
	 *	one.  A value (a varnode) is a sized run of bytes in a space: a constant, a register (each instruction set lays out its
	 *	registers in one register space, with partial registers as parts of their parents and each status flag as its own byte), a
	 *	temporary of the instruction, a fixed memory address, or the I/O space.  Branches whose destination is a constant are
	 *	relative to the operation within the same instruction; branches to memory leave the instruction.
	 **/
	class CLsCode {
	public :
		// == Enumerations.
		/** Spaces of varnodes. */
		enum MX_SPACES : uint8_t {
			MX_LS_NONE,																				/**< No varnode. */
			MX_LS_CONSTANT,																			/**< A constant (the offset is the value). */
			MX_LS_REGISTER,																			/**< The register space. */
			MX_LS_TEMP,																				/**< A temporary of the instruction. */
			MX_LS_MEMORY,																			/**< Memory at a fixed address (also the destination of branches that leave the instruction). */
			MX_LS_IO,																				/**< The I/O space (x86 ports). */
		};

		/** Operations. */
		enum MX_OPCODES : uint8_t {
			MX_LO_COPY,																				/**< out = in0. */
			MX_LO_LOAD,																				/**< out = [in0] in the space MX_OP::ui8Space. */
			MX_LO_STORE,																			/**< [in0] = in1 in the space MX_OP::ui8Space. */
			MX_LO_BRANCH,																			/**< Goes to in0. */
			MX_LO_CBRANCH,																			/**< Goes to in0 if in1 is not 0. */
			MX_LO_BRANCHIND,																		/**< Goes to the address held in in0. */
			MX_LO_CALL,																				/**< Calls in0. */
			MX_LO_CALLIND,																			/**< Calls the address held in in0. */
			MX_LO_RETURN,																			/**< Returns to the address held in in0. */
			MX_LO_INT_EQUAL,																		/**< out = in0 == in1. */
			MX_LO_INT_NOTEQUAL,																		/**< out = in0 != in1. */
			MX_LO_INT_SLESS,																		/**< out = in0 < in1 (signed). */
			MX_LO_INT_SLESSEQUAL,																	/**< out = in0 <= in1 (signed). */
			MX_LO_INT_LESS,																			/**< out = in0 < in1 (unsigned). */
			MX_LO_INT_LESSEQUAL,																	/**< out = in0 <= in1 (unsigned). */
			MX_LO_INT_ZEXT,																			/**< out = in0 zero-extended. */
			MX_LO_INT_SEXT,																			/**< out = in0 sign-extended. */
			MX_LO_INT_ADD,																			/**< out = in0 + in1. */
			MX_LO_INT_SUB,																			/**< out = in0 - in1. */
			MX_LO_INT_CARRY,																		/**< out = in0 + in1 carries out (unsigned). */
			MX_LO_INT_SCARRY,																		/**< out = in0 + in1 overflows (signed). */
			MX_LO_INT_SBORROW,																		/**< out = in0 - in1 overflows (signed). */
			MX_LO_INT_NEG,																			/**< out = -in0. */
			MX_LO_INT_NOT,																			/**< out = ~in0. */
			MX_LO_INT_XOR,																			/**< out = in0 ^ in1. */
			MX_LO_INT_AND,																			/**< out = in0 & in1. */
			MX_LO_INT_OR,																			/**< out = in0 | in1. */
			MX_LO_INT_LEFT,																			/**< out = in0 << in1. */
			MX_LO_INT_RIGHT,																		/**< out = in0 >> in1 (unsigned). */
			MX_LO_INT_SRIGHT,																		/**< out = in0 >> in1 (signed). */
			MX_LO_INT_MULT,																			/**< out = in0 * in1. */
			MX_LO_INT_DIV,																			/**< out = in0 / in1 (unsigned). */
			MX_LO_INT_SDIV,																			/**< out = in0 / in1 (signed). */
			MX_LO_INT_REM,																			/**< out = in0 % in1 (unsigned). */
			MX_LO_INT_SREM,																			/**< out = in0 % in1 (signed). */
			MX_LO_BOOL_NOT,																			/**< out = !in0. */
			MX_LO_BOOL_XOR,																			/**< out = in0 ^^ in1. */
			MX_LO_BOOL_AND,																			/**< out = in0 && in1. */
			MX_LO_BOOL_OR,																			/**< out = in0 || in1. */
			MX_LO_FLOAT_EQUAL,																		/**< out = in0 == in1 (floating-point). */
			MX_LO_FLOAT_NOTEQUAL,																	/**< out = in0 != in1 (floating-point). */
			MX_LO_FLOAT_LESS,																		/**< out = in0 < in1 (floating-point). */
			MX_LO_FLOAT_LESSEQUAL,																	/**< out = in0 <= in1 (floating-point). */
			MX_LO_FLOAT_NAN,																		/**< out = in0 is NaN. */
			MX_LO_FLOAT_ADD,																		/**< out = in0 + in1 (floating-point). */
			MX_LO_FLOAT_SUB,																		/**< out = in0 - in1 (floating-point). */
			MX_LO_FLOAT_MULT,																		/**< out = in0 * in1 (floating-point). */
			MX_LO_FLOAT_DIV,																		/**< out = in0 / in1 (floating-point). */
			MX_LO_FLOAT_NEG,																		/**< out = -in0 (floating-point). */
			MX_LO_FLOAT_ABS,																		/**< out = |in0| (floating-point). */
			MX_LO_FLOAT_SQRT,																		/**< out = the square root of in0. */
			MX_LO_FLOAT_INT2FLOAT,																	/**< out = in0 (a signed integer) converted to floating-point. */
			MX_LO_FLOAT_FLOAT2FLOAT,																/**< out = in0 converted to another floating-point size. */
			MX_LO_FLOAT_TRUNC,																		/**< out = in0 converted to a signed integer, rounding toward 0. */
			MX_LO_FLOAT_CEIL,																		/**< out = in0 rounded up. */
			MX_LO_FLOAT_FLOOR,																		/**< out = in0 rounded down. */
			MX_LO_FLOAT_ROUND,																		/**< out = in0 rounded to the nearest integer (ties to even). */
			MX_LO_PIECE,																			/**< out = in0 (high) concatenated with in1 (low). */
			MX_LO_SUBPIECE,																			/**< out = the bytes of in0 starting at byte in1. */
			MX_LO_POPCOUNT,																			/**< out = the number of 1 bits of in0. */
			MX_LO_LZCOUNT,																			/**< out = the number of leading 0 bits of in0. */
			MX_LO_INTRINSIC,																		/**< out = an operation of the instruction set that LS-code does not spell out (MX_OP::ui32Intrinsic). */
			MX_LO_MULTIEQUAL,																		/**< out = the input of the predecessor control arrived from (SSA). */
			MX_LO_TOTAL,																			/**< The number of operations. */
		};

		/** Roles of registers. */
		enum MX_REGISTER_ROLES : uint8_t {
			MX_RR_GENERAL,																			/**< A general register. */
			MX_RR_FLAG,																				/**< A status flag (dead across calls and returns). */
			MX_RR_PROGRAM_COUNTER,																	/**< The program counter. */
			MX_RR_STACK_POINTER,																	/**< The stack pointer. */
			MX_RR_SEGMENT,																			/**< A segment or segment base. */
			MX_RR_VECTOR,																			/**< A vector or floating-point register. */
			MX_RR_SYSTEM,																			/**< A control, debug, or other system register. */
		};

		/** Special values. */
		enum MX_LS_VALUES : uint32_t {
			MX_LS_MAX_INPUTS												= 6,					/**< The most inputs of an operation. */
			MX_LS_MAX_BYTES													= 64,					/**< The largest varnode, in bytes. */
			MX_LS_NO_ID														= 0xFFFFFFFFU,			/**< No register ID. */
		};

		/** Intrinsics shared by every instruction set (MX_OP::ui32Intrinsic values from MX_LI_FIRST_SHARED up). */
		enum MX_SHARED_INTRINSICS : uint32_t {
			MX_LI_FIRST_SHARED												= 0x00FF0000U,			/**< The first shared intrinsic. */
			MX_LI_UNSUPPORTED												= MX_LI_FIRST_SHARED,	/**< The instruction could not be translated. */
			MX_LI_HALT,																				/**< The CPU stops. */
			MX_LI_TRAP,																				/**< An exception is raised. */
			MX_LI_DIVIDE_ERROR,																		/**< A division faults. */
			MX_LI_INTERRUPT,																		/**< A software interrupt. */
			MX_LI_UNDEFINED,																		/**< A value the instruction set leaves undefined. */
			MX_LI_END_SHARED,																		/**< One past the last shared intrinsic. */
		};


		// == Types.
		/** A varnode: a sized run of bytes in a space. */
		struct MX_VARNODE {
			uint64_t														ui64Offset = 0;											/**< The offset in the space (the value of a constant). */
			uint32_t														ui32Size = 0;											/**< The size, in bytes. */
			uint32_t														ui32Version = 0;										/**< The SSA version (0 outside SSA). */
			uint8_t															ui8Space = MX_LS_NONE;									/**< MX_SPACES. */


			// == Functions.
			/**
			 * Determines whether this is a varnode.
			 *
			 * \return Returns true if the space is not MX_LS_NONE.
			 **/
			bool															Valid() const { return ui8Space != MX_LS_NONE; }

			/**
			 * Determines whether this is a constant.
			 *
			 * \return Returns true for constants.
			 **/
			bool															IsConstant() const { return ui8Space == MX_LS_CONSTANT; }

			/**
			 * Determines whether two varnodes are the same storage (and version).
			 *
			 * \param _vOther The other varnode.
			 * \return Returns true if the varnodes are the same.
			 **/
			bool															operator == ( const MX_VARNODE &_vOther ) const {
				return ui8Space == _vOther.ui8Space && ui64Offset == _vOther.ui64Offset && ui32Size == _vOther.ui32Size && ui32Version == _vOther.ui32Version;
			}

			/**
			 * Determines whether two varnodes differ.
			 *
			 * \param _vOther The other varnode.
			 * \return Returns true if the varnodes differ.
			 **/
			bool															operator != ( const MX_VARNODE &_vOther ) const { return !((*this) == _vOther); }
		};

		/** An operation. */
		struct MX_OP {
			MX_VARNODE														vOut;													/**< The output (invalid if none). */
			MX_VARNODE														vIn[MX_LS_MAX_INPUTS];									/**< The inputs. */
			uint64_t														ui64Address = 0;										/**< The address of the instruction. */
			uint32_t														ui32Intrinsic = 0;										/**< The intrinsic of MX_LO_INTRINSIC. */
			uint8_t															ui8Opcode = MX_LO_COPY;									/**< MX_OPCODES. */
			uint8_t															ui8Inputs = 0;											/**< The number of inputs. */
			uint8_t															ui8Space = MX_LS_MEMORY;								/**< The space of MX_LO_LOAD and MX_LO_STORE. */
		};

		/** The translation of one instruction. */
		struct MX_TRANSLATION {
			std::vector<MX_OP>												vOps;													/**< The operations. */
			uint64_t														ui64Address = 0;										/**< The address of the instruction. */
			uint64_t														ui64Next = 0;											/**< The address of the next instruction. */
			uint32_t														ui32TempBytes = 0;										/**< The bytes of temporaries used. */
			bool															bExact = true;											/**< False if part of the instruction is an intrinsic or was left out. */
		};

		/** A register of a register space. */
		struct MX_REGISTER {
			std::wstring													wsName;													/**< The name. */
			uint64_t														ui64Offset = 0;											/**< The offset in the register space. */
			uint32_t														ui32Size = 0;											/**< The size, in bytes. */
			uint32_t														ui32Id = MX_LS_NO_ID;									/**< The ID of the register in its instruction set, or MX_LS_NO_ID. */
			uint8_t															ui8Role = MX_RR_GENERAL;								/**< MX_REGISTER_ROLES. */
		};


		// == Functions.
		/**
		 * Makes a constant.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the varnode.
		 **/
		static MX_VARNODE													Const( uint64_t _ui64Value, uint32_t _ui32Size );

		/**
		 * Makes a register varnode.
		 *
		 * \param _ui64Offset The offset in the register space.
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the varnode.
		 **/
		static MX_VARNODE													Reg( uint64_t _ui64Offset, uint32_t _ui32Size );

		/**
		 * Makes a varnode at a fixed memory address.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the varnode.
		 **/
		static MX_VARNODE													Ram( uint64_t _ui64Address, uint32_t _ui32Size );

		/**
		 * Gets the number of inputs an operation takes (or the least, for MX_LO_INTRINSIC and MX_LO_MULTIEQUAL).
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \return Returns the number of inputs.
		 **/
		static uint32_t														InputCount( uint8_t _ui8Opcode );

		/**
		 * Determines whether an operation changes the flow of execution.
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \return Returns true for branches, calls, and returns.
		 **/
		static bool															IsFlow( uint8_t _ui8Opcode ) { return _ui8Opcode >= MX_LO_BRANCH && _ui8Opcode <= MX_LO_RETURN; }

		/**
		 * Determines whether an operation has effects besides writing its output (and so cannot be removed when the output is unused).
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \return Returns true for stores, flow, and intrinsics.
		 **/
		static bool															HasEffects( uint8_t _ui8Opcode ) { return _ui8Opcode == MX_LO_STORE || IsFlow( _ui8Opcode ) || _ui8Opcode == MX_LO_INTRINSIC || _ui8Opcode == MX_LO_LOAD; }

		/**
		 * Gets the name of a shared intrinsic.
		 *
		 * \param _ui32Intrinsic The MX_SHARED_INTRINSICS value.
		 * \return Returns the name, or an empty string.
		 **/
		static std::wstring													SharedIntrinsicName( uint32_t _ui32Intrinsic );
	};


	/**
	 * Class CLsLifter
	 * \brief Translates the instructions of one instruction set into LS-code and describes its register space.
	 **/
	class CLsLifter {
	public :
		virtual ~CLsLifter() {}


		// == Functions.
		/**
		 * Translates an instruction.
		 *
		 * \param _diInstruction The instruction, decoded at MX_DDL_FULL.
		 * \param _tTranslation Receives the translation.
		 * \return Returns false if the instruction is not valid.
		 **/
		virtual bool														Lift( const MX_DIS_INSTRUCTION &_diInstruction, CLsCode::MX_TRANSLATION &_tTranslation ) const = 0;

		/**
		 * Gets the registers of the register space (full registers and flags, not their parts).
		 *
		 * \return Returns the registers.
		 **/
		virtual const std::vector<CLsCode::MX_REGISTER> &					Registers() const = 0;

		/**
		 * Gets the name of an intrinsic.
		 *
		 * \param _ui32Intrinsic The intrinsic.
		 * \return Returns the name.
		 **/
		virtual std::wstring												IntrinsicName( uint32_t _ui32Intrinsic ) const = 0;

		/**
		 * Gets the size of memory addresses.
		 *
		 * \return Returns the size, in bytes.
		 **/
		virtual uint32_t													AddressBytes() const = 0;

		/**
		 * Gets the name of a part of the register space.
		 *
		 * \param _vVar The register varnode.
		 * \return Returns the name (a parent name with a byte range if the part has no name of its own).
		 **/
		virtual std::wstring												RegisterName( const CLsCode::MX_VARNODE &_vVar ) const;

		/**
		 * Determines whether status flags carry values into and out of subroutines (6502 routines often return results in C or Z).
		 *
		 * \return Returns true if flags stay live across calls and returns.
		 **/
		virtual bool														FlagsLiveAcrossCalls() const { return false; }

		/**
		 * Gets the size of the return address a call pushes.
		 *
		 * \return Returns the size, in bytes.
		 **/
		virtual uint32_t													ReturnAddressBytes() const { return AddressBytes(); }

		/**
		 * Determines whether a called function leaves a register as it was (a callee-saved register of the usual calling convention).
		 *
		 * \param _rReg The register.
		 * \return Returns true if calls preserve the register (the stack pointer and segment registers by default).
		 **/
		virtual bool														CalleeSaved( const CLsCode::MX_REGISTER &_rReg ) const {
			return _rReg.ui8Role == CLsCode::MX_RR_STACK_POINTER || _rReg.ui8Role == CLsCode::MX_RR_SEGMENT;
		}

		/**
		 * Gets the size of the register space.
		 *
		 * \return Returns the size, in bytes.
		 **/
		uint64_t															RegisterBytes() const;

		/**
		 * Finds the full register (or flag) that holds a part of the register space.
		 *
		 * \param _vVar The register varnode.
		 * \return Returns the index in Registers(), or SIZE_MAX.
		 **/
		size_t																ParentOf( const CLsCode::MX_VARNODE &_vVar ) const;
	};


	/**
	 * Class CLsBuilder
	 * \brief Appends operations to a translation: temporaries, labels within the instruction, and shorthands for common operations.
	 **/
	class CLsBuilder {
	public :
		CLsBuilder( CLsCode::MX_TRANSLATION &_tTranslation, uint64_t _ui64Address, uint64_t _ui64Next );


		// == Functions.
		/**
		 * Makes a new temporary.
		 *
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the varnode.
		 **/
		CLsCode::MX_VARNODE													Temp( uint32_t _ui32Size );

		/**
		 * Appends an operation.
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \param _vOut The output (invalid for none).
		 * \param _vA The first input.
		 * \param _vB The second input.
		 * \param _vC The third input.
		 * \return Returns the index of the operation.
		 **/
		size_t																Op( uint8_t _ui8Opcode, const CLsCode::MX_VARNODE &_vOut, const CLsCode::MX_VARNODE &_vA = CLsCode::MX_VARNODE(),
			const CLsCode::MX_VARNODE &_vB = CLsCode::MX_VARNODE(), const CLsCode::MX_VARNODE &_vC = CLsCode::MX_VARNODE() );

		/**
		 * Appends an operation with one input and a new temporary output.
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \param _ui32Size The size of the output.
		 * \param _vA The input.
		 * \return Returns the output.
		 **/
		CLsCode::MX_VARNODE													Unary( uint8_t _ui8Opcode, uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vA );

		/**
		 * Appends an operation with two inputs and a new temporary output.
		 *
		 * \param _ui8Opcode The MX_OPCODES value.
		 * \param _ui32Size The size of the output.
		 * \param _vA The first input.
		 * \param _vB The second input.
		 * \return Returns the output.
		 **/
		CLsCode::MX_VARNODE													Binary( uint8_t _ui8Opcode, uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB );

		/**
		 * Appends a copy.
		 *
		 * \param _vOut The output.
		 * \param _vIn The input.
		 **/
		void																Copy( const CLsCode::MX_VARNODE &_vOut, const CLsCode::MX_VARNODE &_vIn );

		/**
		 * Appends a load into a new temporary.
		 *
		 * \param _ui32Size The size of the value.
		 * \param _vAddress The address.
		 * \param _ui8Space The space (MX_LS_MEMORY or MX_LS_IO).
		 * \return Returns the value.
		 **/
		CLsCode::MX_VARNODE													Load( uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vAddress, uint8_t _ui8Space = CLsCode::MX_LS_MEMORY );

		/**
		 * Appends a store.
		 *
		 * \param _vAddress The address.
		 * \param _vValue The value.
		 * \param _ui8Space The space (MX_LS_MEMORY or MX_LS_IO).
		 **/
		void																Store( const CLsCode::MX_VARNODE &_vAddress, const CLsCode::MX_VARNODE &_vValue, uint8_t _ui8Space = CLsCode::MX_LS_MEMORY );

		/**
		 * Appends an intrinsic.
		 *
		 * \param _ui32Intrinsic The intrinsic.
		 * \param _vOut The output (invalid for none).
		 * \param _vInputs The inputs (at most CLsCode::MX_LS_MAX_INPUTS are kept).
		 * \return Returns the index of the operation.
		 **/
		size_t																Intrinsic( uint32_t _ui32Intrinsic, const CLsCode::MX_VARNODE &_vOut, const std::vector<CLsCode::MX_VARNODE> &_vInputs );

		/**
		 * Makes a label within the instruction (bound later with Bind()).
		 *
		 * \return Returns the label.
		 **/
		size_t																Label();

		/**
		 * Binds a label to the next operation.
		 *
		 * \param _sLabel The label.
		 **/
		void																Bind( size_t _sLabel );

		/**
		 * Appends a branch to a label.
		 *
		 * \param _sLabel The label.
		 **/
		void																Goto( size_t _sLabel );

		/**
		 * Appends a conditional branch to a label.
		 *
		 * \param _sLabel The label.
		 * \param _vCond The condition.
		 **/
		void																GotoIf( size_t _sLabel, const CLsCode::MX_VARNODE &_vCond );

		/**
		 * Resolves the labels.  Call once, after the last operation.
		 **/
		void																Finish();

		/**
		 * Gets the address of the instruction.
		 *
		 * \return Returns the address.
		 **/
		uint64_t															Address() const { return m_ui64Address; }

		/**
		 * Gets the address of the next instruction.
		 *
		 * \return Returns the address.
		 **/
		uint64_t															Next() const { return m_ui64Next; }

		/**
		 * Marks the translation as not exact.
		 **/
		void																Inexact() { m_ptTranslation->bExact = false; }


	protected :
		// == Members.
		/** The translation. */
		CLsCode::MX_TRANSLATION *											m_ptTranslation;
		/** The address of the instruction. */
		uint64_t															m_ui64Address;
		/** The address of the next instruction. */
		uint64_t															m_ui64Next;
		/** The operation each label is bound to (SIZE_MAX if not bound). */
		std::vector<size_t>													m_vLabels;
		/** Branches to labels: the operation and the label. */
		std::vector<std::pair<size_t, size_t>>								m_vFixups;
	};


	/**
	 * Class CLsPrinter
	 * \brief Writes LS-code as text.
	 **/
	class CLsPrinter {
	public :
		// == Functions.
		/**
		 * Writes a varnode.
		 *
		 * \param _vVar The varnode.
		 * \param _plLifter The lifter (for register names), or nullptr.
		 * \param _wsOut Receives the text (appended).
		 **/
		static void															Varnode( const CLsCode::MX_VARNODE &_vVar, const CLsLifter * _plLifter, std::wstring &_wsOut );

		/**
		 * Writes an operation.
		 *
		 * \param _oOp The operation.
		 * \param _plLifter The lifter (for register and intrinsic names), or nullptr.
		 * \param _wsOut Receives the text (appended).
		 **/
		static void															Op( const CLsCode::MX_OP &_oOp, const CLsLifter * _plLifter, std::wstring &_wsOut );

		/**
		 * Writes a translation, one operation per line.
		 *
		 * \param _tTranslation The translation.
		 * \param _plLifter The lifter, or nullptr.
		 * \param _vLines Receives the lines.
		 **/
		static void															Translation( const CLsCode::MX_TRANSLATION &_tTranslation, const CLsLifter * _plLifter, std::vector<std::wstring> &_vLines );

		/**
		 * Appends a hexadecimal number (0x1F).
		 *
		 * \param _wsOut The text to append to.
		 * \param _ui64Value The value.
		 **/
		static void															Hex( std::wstring &_wsOut, uint64_t _ui64Value );

		/**
		 * Appends a branch to a block of a function as text ("goto B3" or "if c goto B3").
		 *
		 * \param _oOp The BRANCH or CBRANCH operation.
		 * \param _ui32Block The index of the destination block.
		 * \param _plLifter The lifter used to name registers, or nullptr.
		 * \param _wsOut The text to append to.
		 **/
		static void															BlockBranch( const CLsCode::MX_OP &_oOp, uint32_t _ui32Block, const CLsLifter * _plLifter, std::wstring &_wsOut );


	protected :
		// == Enumerations.
		/** Words of the printer. */
		enum MX_WORDS : uint32_t {
			MX_W_GOTO,																				/**< goto. */
			MX_W_IF,																				/**< if. */
			MX_W_CALL,																				/**< call. */
			MX_W_RETURN,																			/**< return. */
			MX_W_ZEXT,																				/**< zext. */
			MX_W_SEXT,																				/**< sext. */
			MX_W_CARRY,																				/**< carry. */
			MX_W_SCARRY,																			/**< scarry. */
			MX_W_SBORROW,																			/**< sborrow. */
			MX_W_POPCOUNT,																			/**< popcount. */
			MX_W_LZCOUNT,																			/**< lzcount. */
			MX_W_CONCAT,																			/**< concat. */
			MX_W_NAN,																				/**< nan. */
			MX_W_FNEG,																				/**< fneg. */
			MX_W_FABS,																				/**< fabs. */
			MX_W_SQRT,																				/**< sqrt. */
			MX_W_FLOAT,																				/**< float. */
			MX_W_FCONVERT,																			/**< fconvert. */
			MX_W_TRUNC,																				/**< trunc. */
			MX_W_CEIL,																				/**< ceil. */
			MX_W_FLOOR,																				/**< floor. */
			MX_W_ROUND,																				/**< round. */
			MX_W_PHI,																				/**< phi. */
			MX_W_IO,																				/**< io. */
			MX_W_TOTAL,																				/**< The number of words. */
		};


		// == Functions.
		/**
		 * Gets a word.
		 *
		 * \param _ui32Word The MX_WORDS value.
		 * \return Returns the word.
		 **/
		static const std::wstring &											Word( uint32_t _ui32Word );
	};

}	// namespace mx
