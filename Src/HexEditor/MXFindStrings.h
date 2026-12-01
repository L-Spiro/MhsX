#pragma once
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXHexFind.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * The Hex Editor's Find Strings (Find -> Find Strings...).  Finds runs of characters of chosen kinds (letters, numbers, symbols,
	 *	etc.) that are at least a given number of characters long, in single-byte (ASCII/ANSI), UTF-8, or UTF-16 text.
	 **/
	class CFindStrings {
	public :
		// == Enumerations.
		/** The kinds of strings searched for (the String Type list). */
		enum MX_STRING_TYPE : uint32_t {
			MX_ST_ASCII,											/**< Single-byte (ASCII/ANSI) strings. */
			MX_ST_UTF8,												/**< UTF-8 strings. */
			MX_ST_UNICODE,											/**< UTF-16 strings (in the byte order of the view). */
			MX_ST_ASCII_UNICODE,									/**< Single-byte strings and UTF-16 strings. */
			MX_ST_TOTAL
		};

		/** How the characters of a string are stored. */
		enum MX_ENCODING : uint32_t {
			MX_E_ANSI,												/**< One byte per character (Windows-1252). */
			MX_E_UTF8,												/**< UTF-8. */
			MX_E_UTF16LE,											/**< Little-endian UTF-16. */
			MX_E_UTF16BE,											/**< Big-endian UTF-16. */
		};


		// == Types.
		/** The settings of Find Strings. */
		struct MX_PARMS {
			uint32_t												ui32MinLen = 5;									/**< The fewest characters a string has. */
			MX_STRING_TYPE											stType = MX_ST_ASCII;							/**< The kinds of strings searched for. */
			bool													bSelection = false;								/**< Only the selection is searched. */
			bool													bShowAdvanced = true;							/**< The advanced options are shown in the dialog. */
			bool													bRequireNull = false;							/**< A string must be followed by a 0 character. */
			bool													bLetters = true;								/**< A to Z and a to z are matched. */
			bool													bNumbers = true;								/**< 0 to 9 are matched. */
			bool													bUnderscores = true;							/**< '_' is matched. */
			bool													bSymbols = true;								/**< The other printable ASCII characters are matched. */
			bool													bIntlLetters = false;							/**< Letters outside of ASCII are matched. */
			bool													bIntlNumbers = false;							/**< Digits outside of ASCII are matched. */
			bool													bSpaces = true;									/**< Spaces and tabs are matched. */
			bool													bLinefeeds = false;								/**< Carriage returns and line feeds are matched. */
			bool													bCustom = false;								/**< The characters in swsCustom are matched. */
			CSecureWString											swsCustom;										/**< More characters to match. */
		};


		// == Functions.
		/**
		 * Prepares a search: decides which characters are matched.
		 *
		 * \param _pParms The settings.
		 * \param _swsError Receives a description of the problem on failure.
		 * \return Returns true if the search can be done.
		 **/
		bool														Prepare( const MX_PARMS &_pParms, CSecureWString &_swsError );

		/**
		 * Finds every string in a range.
		 *
		 * \param _eEncoding How the characters are stored.
		 * \param _rReader Reads the data.
		 * \param _ui64RangeStart The start of the range searched.
		 * \param _ui64RangeEnd The end of the range searched.
		 * \param _ui64Limit The most strings to find (0 = no limit).
		 * \param _vMatches Receives the strings, in order of address.
		 * \param _bTooMany Receives true if the limit was reached.
		 * \param _pProgress Optional progress callback.
		 * \return Returns false if the search was stopped, data could not be read, or memory ran out.
		 **/
		bool														Find( MX_ENCODING _eEncoding, const CHexFind::CReader &_rReader, uint64_t _ui64RangeStart, uint64_t _ui64RangeEnd,
			uint64_t _ui64Limit, std::vector<CHexFind::MX_FIND_MATCH> &_vMatches, bool &_bTooMany, const CHexFind::CProgress &_pProgress );

		/**
		 * Gets the name of a kind of string (as shown in the String Type list).
		 *
		 * \param _stType The kind of string.
		 * \return Returns the name.
		 **/
		static CSecureWString										TypeName( MX_STRING_TYPE _stType );

		/**
		 * Converts the bytes of a string to text (for the Find Results).  Control characters become spaces.
		 *
		 * \param _eEncoding How the characters are stored.
		 * \param _vBytes The bytes.
		 * \param _wsText Receives the text.
		 **/
		static void													Decode( MX_ENCODING _eEncoding, const std::vector<uint8_t> &_vBytes, std::wstring &_wsText );


	protected :
		// == Members.
		/** For each character from 0 to 0xFFFF: 1 if it is matched. */
		std::vector<uint8_t>										m_vBmp;
		/** For each byte of a single-byte string: 1 if it is matched. */
		std::vector<uint8_t>										m_vAnsi;
		/** Characters above 0xFFFF are matched. */
		bool														m_bAstral = false;
		/** The fewest characters a string has. */
		uint32_t													m_ui32MinLen = 1;
		/** A string must be followed by a 0 character. */
		bool														m_bRequireNull = false;


		// == Functions.
		/**
		 * Determines whether a character is matched.
		 *
		 * \param _c32Char The character.
		 * \return Returns true if the character can be part of a string.
		 **/
		inline bool													Matches( char32_t _c32Char ) const {
			return (_c32Char <= 0xFFFF) ? m_vBmp[_c32Char] != 0 : (_c32Char <= 0x10FFFF && m_bAstral);
		}

		/**
		 * Reads one character.
		 *
		 * \param _eEncoding How the characters are stored.
		 * \param _pui8Data The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _c32Char Receives the character.
		 * \param _sLen Receives the number of bytes the character uses (at least 1).
		 * \return Returns true if the bytes are a valid character; false if they are not or if more bytes are needed (_sLen is then 0).
		 **/
		bool														DecodeChar( MX_ENCODING _eEncoding, const uint8_t * _pui8Data, size_t _sSize, char32_t &_c32Char, size_t &_sLen ) const;

		/**
		 * Finds every string in a range, starting at a given address (UTF-16 is searched once at even and once at odd addresses).
		 *
		 * \param _eEncoding How the characters are stored.
		 * \param _rReader Reads the data.
		 * \param _ui64From The address where reading starts.
		 * \param _ui64RangeEnd The end of the range searched.
		 * \param _ui64Limit The most strings to find (0 = no limit).
		 * \param _vMatches Receives the strings.
		 * \param _bTooMany Receives true if the limit was reached.
		 * \param _pProgress Optional progress callback.
		 * \param _dProgressBase The progress at the start of this pass.
		 * \param _dProgressScale The share of the progress this pass covers.
		 * \return Returns false if the search was stopped, data could not be read, or memory ran out.
		 **/
		bool														FindPass( MX_ENCODING _eEncoding, const CHexFind::CReader &_rReader, uint64_t _ui64From, uint64_t _ui64RangeEnd,
			uint64_t _ui64Limit, std::vector<CHexFind::MX_FIND_MATCH> &_vMatches, bool &_bTooMany, const CHexFind::CProgress &_pProgress,
			double _dProgressBase, double _dProgressScale );
	};

}	// namespace mx
