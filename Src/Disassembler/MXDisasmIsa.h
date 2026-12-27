#pragma once

#include "../MXMhsX.h"
#include "MXDisasmTypes.h"


namespace mx {

	/**
	 * Class CDisasmIsa
	 * \brief Properties of every instruction set known to the disassemblers.
	 **/
	class CDisasmIsa {
	public :
		// == Functions.
		/**
		 * Gets the properties of an instruction set.
		 *
		 * \param _ui32Architecture The instruction set (MX_DIS_ARCHITECTURE).
		 * \return Returns the properties, or properties with MX_DA_UNKNOWN as the architecture if the instruction set is not known.
		 **/
		static const MX_DIS_ISA_INFO &								Info( uint32_t _ui32Architecture );

		/**
		 * Gets the number of known instruction sets.
		 *
		 * \return Returns the number of entries At() accepts.
		 **/
		static size_t												Total();

		/**
		 * Gets the properties of an instruction set by index.
		 *
		 * \param _sIdx The index, below Total().
		 * \return Returns the properties, or properties with MX_DA_UNKNOWN as the architecture if _sIdx is out of range.
		 **/
		static const MX_DIS_ISA_INFO &								At( size_t _sIdx );

		/**
		 * Gets the most bytes an instruction of an instruction set can have.
		 *
		 * \param _diiInfo The properties of the instruction set.
		 * \return Returns the most bytes, at most MX_DL_MAX_BYTES (MX_DL_MAX_BYTES if not bounded).
		 **/
		static size_t												MaxBytes( const MX_DIS_ISA_INFO &_diiInfo );

		/**
		 * Gets the fewest bytes an instruction of an instruction set can have.
		 *
		 * \param _diiInfo The properties of the instruction set.
		 * \return Returns the fewest bytes (at least 1).
		 **/
		static size_t												MinBytes( const MX_DIS_ISA_INFO &_diiInfo );

		/**
		 * Gets the number of bytes that store a number of instruction units (units that are not a multiple of 8 bits are stored in the
		 *	fewest whole bytes that hold them, as emulators store them).
		 *
		 * \param _diiInfo The properties of the instruction set.
		 * \param _ui32Units The number of units.
		 * \return Returns the number of bytes.
		 **/
		static size_t												UnitsToBytes( const MX_DIS_ISA_INFO &_diiInfo, uint32_t _ui32Units );
	};

}	// namespace mx
