#pragma once

#include "MXLsCode.h"

#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Class CLsLifter6502
	 * \brief Translates the NMOS 6502 family (the MOS 6502 with decimal mode and the Ricoh 2A03 without it) into LS-code, including
	 *	every undocumented opcode.
	 *
	 * The register space holds A, X, Y, S, PC, and one byte for each of the flags C, Z, I, D, V, and N (0 or 1).  The status register
	 *	P exists only when it is pushed (PHP, BRK) or pulled (PLP, RTI).
	 **/
	class CLsLifter6502 : public CLsLifter {
	public :
		CLsLifter6502( uint32_t _ui32Architecture );


		// == Enumerations.
		/** Offsets in the register space. */
		enum MX_REGISTER_OFFSETS : uint32_t {
			MX_RO_A															= 0,					/**< A. */
			MX_RO_X															= 1,					/**< X. */
			MX_RO_Y															= 2,					/**< Y. */
			MX_RO_S															= 3,					/**< S. */
			MX_RO_PC														= 4,					/**< PC (2 bytes). */
			MX_RO_C															= 6,					/**< The carry flag. */
			MX_RO_Z															= 7,					/**< The zero flag. */
			MX_RO_I															= 8,					/**< The interrupt-disable flag. */
			MX_RO_D															= 9,					/**< The decimal flag. */
			MX_RO_V															= 10,					/**< The overflow flag. */
			MX_RO_N															= 11,					/**< The negative flag. */
		};

		/** Constants of unstable undocumented opcodes. */
		enum MX_UNSTABLE : uint8_t {
			MX_U_MAGIC														= 0xEE,					/**< The value ORed into A by XAA (ANE) and LAX #imm (LXA). */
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
		 * Gets the name of an intrinsic.
		 *
		 * \param _ui32Intrinsic The intrinsic.
		 * \return Returns the name.
		 **/
		virtual std::wstring												IntrinsicName( uint32_t _ui32Intrinsic ) const override { return CLsCode::SharedIntrinsicName( _ui32Intrinsic ); }

		/**
		 * Gets the size of memory addresses.
		 *
		 * \return Returns 2.
		 **/
		virtual uint32_t													AddressBytes() const override { return 2; }

		/**
		 * Determines whether status flags carry values into and out of subroutines.
		 *
		 * \return Returns true (6502 routines often return results in C or Z).
		 **/
		virtual bool														FlagsLiveAcrossCalls() const override { return true; }

		/**
		 * Determines whether ADC and SBC honor the decimal flag.
		 *
		 * \return Returns true for the MOS 6502.
		 **/
		bool																Decimal() const { return m_bDecimal; }


	protected :
		// == Members.
		/** The registers. */
		std::vector<CLsCode::MX_REGISTER>									m_vRegisters;
		/** True if ADC and SBC honor the decimal flag. */
		bool																m_bDecimal;
	};

}	// namespace mx
