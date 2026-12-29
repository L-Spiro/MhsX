#pragma once

#include "MXLsCode.h"

#include <cstdint>
#include <map>
#include <vector>

namespace mx {

	/**
	 * Class CLsLifterX86
	 * \brief Translates x86 (16-, 32-, and 64-bit code) into LS-code.
	 *
	 * The general-purpose instruction set is translated exactly, flags included (flags an instruction leaves undefined become the
	 *	shared intrinsic MX_LI_UNDEFINED), as are string instructions with their repeat prefixes, the stack, control flow, BMI, ADX,
	 *	port I/O, and the common SSE moves, logic, and scalar floating-point operations.  Every other instruction becomes intrinsics
	 *	named after its mnemonic whose inputs and outputs follow the decoder's operands, registers, and flags, so data flow stays
	 *	correct.  The register space holds every full register of the decoder (partial registers are parts of them; XMM and YMM are
	 *	parts of ZMM), one byte per flag, and the FS and GS bases.
	 **/
	class CLsLifterX86 : public CLsLifter {
	public :
		CLsLifterX86( uint32_t _ui32Architecture );


		// == Enumerations.
		/** Flags of the register space. */
		enum MX_FLAGS : uint32_t {
			MX_F_CF,																				/**< Carry. */
			MX_F_PF,																				/**< Parity. */
			MX_F_AF,																				/**< Auxiliary carry. */
			MX_F_ZF,																				/**< Zero. */
			MX_F_SF,																				/**< Sign. */
			MX_F_TF,																				/**< Trap. */
			MX_F_IF,																				/**< Interrupt enable. */
			MX_F_DF,																				/**< Direction. */
			MX_F_OF,																				/**< Overflow. */
			MX_F_AC,																				/**< Alignment check. */
			MX_F_ID,																				/**< CPUID available. */
			MX_F_TOTAL,																				/**< The number of flags. */
		};


		// == Functions.
		/**
		 * Translates an instruction.
		 *
		 * \param _diInstruction The instruction, decoded at MX_DDL_FULL.
		 * \param _tTranslation Receives the translation.
		 * \return Returns false if the instruction is not valid.
		 **/
		virtual bool														Lift( const MX_DIS_INSTRUCTION &_diInstruction, CLsCode::MX_TRANSLATION &_tTranslation ) const override;

		/**
		 * Gets the registers of the register space.
		 *
		 * \return Returns the registers.
		 **/
		virtual const std::vector<CLsCode::MX_REGISTER> &					Registers() const override { return m_vRegisters; }

		/**
		 * Gets the name of an intrinsic (the mnemonic it stands for).
		 *
		 * \param _ui32Intrinsic The intrinsic.
		 * \return Returns the name.
		 **/
		virtual std::wstring												IntrinsicName( uint32_t _ui32Intrinsic ) const override;

		/**
		 * Gets the size of memory addresses.
		 *
		 * \return Returns 8.
		 **/
		virtual uint32_t													AddressBytes() const override { return 8; }

		/**
		 * Gets the name of a part of the register space.
		 *
		 * \param _vVar The register varnode.
		 * \return Returns the name.
		 **/
		virtual std::wstring												RegisterName( const CLsCode::MX_VARNODE &_vVar ) const override;

		/**
		 * Gets the size of the return address a near call pushes.
		 *
		 * \return Returns 2, 4, or 8.
		 **/
		virtual uint32_t													ReturnAddressBytes() const override { return m_ui32Architecture == MX_DA_X86_16 ? 2 : (m_ui32Architecture == MX_DA_X86_32 ? 4 : 8); }

		/**
		 * Determines whether a called function leaves a register as it was (RBX, RBP, RSI, RDI, and R12 to R15 in the Microsoft conventions,
		 *	and the stack pointer and segment registers).
		 *
		 * \param _rReg The register.
		 * \return Returns true if calls preserve the register.
		 **/
		virtual bool														CalleeSaved( const CLsCode::MX_REGISTER &_rReg ) const override;

		/**
		 * Gets the varnode of a register of the decoder.
		 *
		 * \param _drReg The register.
		 * \return Returns the varnode (invalid if the register has no place in the register space).
		 **/
		CLsCode::MX_VARNODE													Var( const MX_DIS_REGISTER &_drReg ) const;

		/**
		 * Gets the varnode of a register of the decoder by ID.
		 *
		 * \param _ui32Id The CDisasmX86::MX_REGISTERS value.
		 * \return Returns the varnode.
		 **/
		CLsCode::MX_VARNODE													VarById( uint32_t _ui32Id ) const;

		/**
		 * Gets the varnode of a flag.
		 *
		 * \param _ui32Flag The MX_FLAGS value.
		 * \return Returns the varnode.
		 **/
		CLsCode::MX_VARNODE													Flag( uint32_t _ui32Flag ) const { return CLsCode::Reg( m_ui64FlagBase + _ui32Flag, 1 ); }

		/**
		 * Gets the varnode of the FS base (_bGs false) or the GS base.
		 *
		 * \param _bGs True for the GS base.
		 * \return Returns the varnode.
		 **/
		CLsCode::MX_VARNODE													SegmentBase( bool _bGs ) const { return CLsCode::Reg( m_ui64FsBase + (_bGs ? 8 : 0), 8 ); }

		/**
		 * Gets the offset of a full register in the register space.
		 *
		 * \param _ui32Id The CDisasmX86::MX_REGISTERS value of a full register.
		 * \return Returns the offset, or UINT64_MAX.
		 **/
		uint64_t															Offset( uint32_t _ui32Id ) const { return _ui32Id < m_vOffsets.size() ? m_vOffsets[_ui32Id] : UINT64_MAX; }


	protected :
		// == Members.
		/** The registers. */
		std::vector<CLsCode::MX_REGISTER>									m_vRegisters;
		/** The offset of each full register (UINT64_MAX for none), by ID. */
		std::vector<uint64_t>												m_vOffsets;
		/** Register IDs by offset and size (offset << 16 | size). */
		std::map<uint64_t, uint32_t>										m_mNames;
		/** The offset of the first flag. */
		uint64_t															m_ui64FlagBase = 0;
		/** The offset of the FS base (the GS base follows). */
		uint64_t															m_ui64FsBase = 0;
		/** The instruction set. */
		uint32_t															m_ui32Architecture;
	};

}	// namespace mx
