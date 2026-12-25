#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <LSWWin.h>

#include <string>

namespace mx {

	/**
	 * Text formatting shared by the PE Works pages (numbers, sizes, dates, and versions).
	 **/
	class CPeFormat {
	public :
		// == Functions.
		/**
		 * Formats a number in hexadecimal.
		 *
		 * \param _ui64Value The number.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text.
		 **/
		static CSecureWString											Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a number in decimal with digit grouping.
		 *
		 * \param _ui64Value The number.
		 * \return Returns the text.
		 **/
		static CSecureWString											Dec( uint64_t _ui64Value );

		/**
		 * Formats a non-negative number with a fixed number of decimals.
		 *
		 * \param _dValue The number.
		 * \param _ui32Decimals The number of decimals (0-6).
		 * \return Returns the text.
		 **/
		static CSecureWString											Fixed( double _dValue, uint32_t _ui32Decimals );

		/**
		 * Formats a size in bytes, adding the size in KiB, MiB, or GiB when it is large ("1.21 KiB (1,234 bytes)").
		 *
		 * \param _ui64Bytes The size.
		 * \return Returns the text.
		 **/
		static CSecureWString											SizeText( uint64_t _ui64Bytes );

		/**
		 * Formats a size briefly ("168 B", "138.3 KiB", "2.5 MiB").
		 *
		 * \param _ui64Bytes The size.
		 * \param _ui32Decimals The number of decimals used for KiB and larger.
		 * \return Returns the text.
		 **/
		static CSecureWString											SizeShort( uint64_t _ui64Bytes, uint32_t _ui32Decimals = 1 );

		/**
		 * Appends a number padded with zeros.
		 *
		 * \param _swsText The text to which to append.
		 * \param _ui32Value The number.
		 * \param _ui32Width The minimum number of digits.
		 **/
		static void														AppendPadded( CSecureWString &_swsText, uint32_t _ui32Value, uint32_t _ui32Width );

		/**
		 * Formats a version as major.minor.
		 *
		 * \param _ui32Major The major version.
		 * \param _ui32Minor The minor version.
		 * \return Returns the text.
		 **/
		static CSecureWString											Version2( uint32_t _ui32Major, uint32_t _ui32Minor );

		/**
		 * Formats a 64-bit version (two 32-bit halves) as a.b.c.d.
		 *
		 * \param _ui32Ms The high 32 bits.
		 * \param _ui32Ls The low 32 bits.
		 * \return Returns the text.
		 **/
		static CSecureWString											Version4( uint32_t _ui32Ms, uint32_t _ui32Ls );

		/**
		 * Formats bytes as lowercase hexadecimal with no separators.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sLen The number of bytes.
		 * \return Returns the text.
		 **/
		static CSecureWString											HexBytes( const uint8_t * _pui8Bytes, size_t _sLen );

		/**
		 * Converts a UNIX time stamp to text (UTC).
		 *
		 * \param _ui32Time The time stamp.
		 * \return Returns the text.
		 **/
		static CSecureWString											DateText( uint32_t _ui32Time );

		/**
		 * Gets the current time as a UNIX time stamp.
		 *
		 * \return Returns the current time.
		 **/
		static uint64_t													NowUnix();

		/**
		 * Converts UTF-8 text to UTF-16.
		 *
		 * \param _sText The UTF-8 text.
		 * \return Returns the UTF-16 text.
		 **/
		static CSecureWString											Wide( const std::string &_sText );

		/**
		 * Joins two pieces of text with a separator.
		 *
		 * \param _swsA The first piece.
		 * \param _wcSep The separator character (a space is added after it).
		 * \param _swsB The second piece.
		 * \return Returns the joined text.
		 **/
		static CSecureWString											Join( const CSecureWString &_swsA, wchar_t _wcSep, const CSecureWString &_swsB );


		/**
		 * Gets the name of the machine type.
		 *
		 * \param _ui16Machine The machine type.
		 * \return Returns the name.
		 **/
		static CSecureWString											MachineName( uint16_t _ui16Machine );

		/**
		 * Gets the name of a subsystem.
		 *
		 * \param _ui16Subsystem The subsystem.
		 * \return Returns the name.
		 **/
		static CSecureWString											SubsystemName( uint16_t _ui16Subsystem );

		/**
		 * Gets the name of a data directory.
		 *
		 * \param _ui32Dir The data directory.
		 * \return Returns the name.
		 **/
		static CSecureWString											DirectoryName( uint32_t _ui32Dir );

		/**
		 * Gets a dash used for missing values.
		 *
		 * \return Returns an em dash.
		 **/
		static CSecureWString											Dash() { return CSecureWString( 1, wchar_t( 0x2014 ) ); }

		/**
		 * Gets the separator used between parts of a summary (a middle dot with a space on each side).
		 *
		 * \return Returns the separator.
		 **/
		static CSecureWString											Dot() {
			CSecureWString swsRet;
			swsRet.push_back( L' ' );
			swsRet.push_back( wchar_t( 0x00B7 ) );
			swsRet.push_back( L' ' );
			return swsRet;
		}
	};

}	// namespace mx
