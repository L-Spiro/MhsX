#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <cstdint>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmEnums
	 * \brief Enumerations for showing operands by name: parsing them from C-like text, writing them back, and naming values.
	 *
	 * The text is a list of C enumerations, such as "enum PPUCTRL { NMI = 0x80, SPRITE_8x16 = 0x20 };".  An enumeration preceded by
	 *	"flags" (or whose values are all single bits) names a value as the members it is made of, joined by |.  Values may be numbers
	 *	(0x1F, $1F, 1Fh, 0b101, 31, 'A'), earlier members, and expressions of them (| & ^ << >> + - * / % ~ and parentheses).
	 **/
	class CDisasmEnums {
	public :
		// == Types.
		/** A member of an enumeration. */
		struct MX_MEMBER {
			CSecureWString													swsName;												/**< The name. */
			uint64_t														ui64Value = 0;											/**< The value. */
		};

		/** An enumeration. */
		struct MX_ENUM {
			CSecureWString													swsName;												/**< The name. */
			std::vector<MX_MEMBER>											vMembers;												/**< The members, in the order written. */
			bool															bFlags = false;											/**< True if values are combinations of members. */
		};


		// == Functions.
		/**
		 * Parses enumerations.
		 *
		 * \param _wsText The text.
		 * \param _vEnums Receives the enumerations (unchanged if the text has an error).
		 * \param _wsError Receives a description of the first error.
		 * \param _sLine Receives the line (from 1) of the first error.
		 * \return Returns true if the text was parsed.
		 **/
		static bool															Parse( const std::wstring &_wsText, std::vector<MX_ENUM> &_vEnums, std::wstring &_wsError, size_t &_sLine );

		/**
		 * Writes enumerations as text that Parse() reads back.
		 *
		 * \param _vEnums The enumerations.
		 * \return Returns the text.
		 **/
		static std::wstring													Text( const std::vector<MX_ENUM> &_vEnums );

		/**
		 * Names a value with the members of an enumeration.
		 *
		 * \param _eEnum The enumeration.
		 * \param _ui64Value The value.
		 * \param _ui32Bits The size of the value, in bits.
		 * \param _wsText Receives the name (a member, or members joined by | with any bits left over in hexadecimal).
		 * \return Returns false if no member describes the value.
		 **/
		static bool															Format( const MX_ENUM &_eEnum, uint64_t _ui64Value, uint32_t _ui32Bits, std::wstring &_wsText );

		/**
		 * Finds an enumeration by name.
		 *
		 * \param _vEnums The enumerations.
		 * \param _wsName The name.
		 * \return Returns the index, or SIZE_MAX.
		 **/
		static size_t														Find( const std::vector<MX_ENUM> &_vEnums, const std::wstring &_wsName );


	protected :
		// == Functions.
		/**
		 * Determines whether a value has exactly one bit set.
		 *
		 * \param _ui64Value The value.
		 * \return Returns true for powers of 2.
		 **/
		static bool															SingleBit( uint64_t _ui64Value ) { return _ui64Value && !(_ui64Value & (_ui64Value - 1)); }
	};

}	// namespace mx
