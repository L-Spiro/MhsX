#pragma once

#include "MXLsCode.h"

#include <cstdint>

namespace mx {

	/**
	 * Class CLsValue
	 * \brief A value of up to CLsCode::MX_LS_MAX_BYTES bytes, and the evaluation of LS-code operations on such values.
	 **/
	class CLsValue {
	public :
		// == Enumerations.
		/** Sizes. */
		enum MX_VALUE_SIZES : uint32_t {
			MX_VS_LIMBS														= CLsCode::MX_LS_MAX_BYTES / 8,	/**< The number of 64-bit limbs. */
		};


		// == Members.
		/** The limbs, least significant first. */
		uint64_t															ui64Limbs[MX_VS_LIMBS] = {};


		// == Functions.
		/**
		 * Makes a value from a 64-bit number.
		 *
		 * \param _ui64Value The number.
		 * \return Returns the value.
		 **/
		static CLsValue														FromU64( uint64_t _ui64Value );

		/**
		 * Makes a value from little-endian bytes.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes (at most CLsCode::MX_LS_MAX_BYTES are used).
		 * \return Returns the value.
		 **/
		static CLsValue														FromBytes( const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Writes the value as little-endian bytes.
		 *
		 * \param _pui8Bytes Receives the bytes.
		 * \param _sSize The number of bytes.
		 **/
		void																ToBytes( uint8_t * _pui8Bytes, size_t _sSize ) const;

		/**
		 * Gets the low 64 bits.
		 *
		 * \return Returns the low 64 bits.
		 **/
		uint64_t															Low() const { return ui64Limbs[0]; }

		/**
		 * Clears the bits above a size.
		 *
		 * \param _ui32Size The size, in bytes.
		 **/
		void																Mask( uint32_t _ui32Size );

		/**
		 * Determines whether the value is 0.
		 *
		 * \return Returns true if every bit is 0.
		 **/
		bool																IsZero() const;

		/**
		 * Gets the sign bit at a size.
		 *
		 * \param _ui32Size The size, in bytes.
		 * \return Returns true if the top bit of the size is set.
		 **/
		bool																Sign( uint32_t _ui32Size ) const;

		/**
		 * Sign-extends the value from a size to the full width.
		 *
		 * \param _ui32Size The size, in bytes.
		 **/
		void																SignExtend( uint32_t _ui32Size );

		/**
		 * Evaluates an operation that is not a load, store, branch, call, return, or intrinsic.
		 *
		 * \param _ui8Opcode The CLsCode::MX_OPCODES value.
		 * \param _pvIn The inputs.
		 * \param _pui32Sizes The sizes of the inputs, in bytes.
		 * \param _sInputs The number of inputs.
		 * \param _ui32OutSize The size of the output, in bytes.
		 * \param _vOut Receives the output.
		 * \return Returns false if the operation cannot be evaluated (division by 0, an unsupported floating-point size, or a bad operation).
		 **/
		static bool															Evaluate( uint8_t _ui8Opcode, const CLsValue * _pvIn, const uint32_t * _pui32Sizes, size_t _sInputs, uint32_t _ui32OutSize, CLsValue &_vOut );
	};

}	// namespace mx
