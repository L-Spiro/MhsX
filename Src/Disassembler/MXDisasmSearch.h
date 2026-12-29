#pragma once

#include "../MXMhsX.h"
#include "MXDisasmDocument.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmSearch
	 * \brief Searching what the Disassembler shows: byte patterns (with wildcards), text in any encoding, the text of the listing, and
	 *	names (by fuzzy matching, for jumping anywhere).
	 **/
	class CDisasmSearch {
	public :
		// == Enumerations.
		/** What to search for. */
		enum MX_SEARCH_KINDS : uint8_t {
			MX_SK_BYTES,																			/**< A byte pattern (hexadecimal, ? wildcards, and quoted text). */
			MX_SK_TEXT,																				/**< Text encoded as ASCII or UTF-8. */
			MX_SK_TEXT16,																			/**< Text encoded as little-endian UTF-16. */
			MX_SK_TEXT_ANY,																			/**< Text encoded as ASCII, UTF-8, or UTF-16. */
			MX_SK_LISTING,																			/**< Text in the listing (instructions, operands, labels, and comments). */
			MX_SK_TOTAL,																			/**< The number of kinds. */
		};

		/** Limits. */
		enum MX_SEARCH_LIMITS : uint32_t {
			MX_SL_MAX_PATTERN												= 4096,					/**< The longest pattern, in bytes. */
			MX_SL_MAX_HITS													= 100000,				/**< The most matches listed. */
			MX_SL_CHUNK														= 1U << 20,				/**< The bytes read at a time from other spaces. */
		};


		// == Types.
		/** A byte pattern. */
		struct MX_PATTERN {
			std::vector<uint8_t>											vBytes;													/**< The bytes. */
			std::vector<uint8_t>											vMask;													/**< The bits of each byte that must match. */
			std::vector<uint8_t>											vFold;													/**< Nonzero for bytes that match letters of either case. */


			// == Functions.
			/**
			 * Gets the length of the pattern.
			 *
			 * \return Returns the number of bytes.
			 **/
			size_t															Size() const { return vBytes.size(); }

			/**
			 * Adds a byte.
			 *
			 * \param _ui8Byte The byte.
			 * \param _ui8Mask The bits that must match.
			 * \param _bFold True if a letter matches either case.
			 **/
			void															Add( uint8_t _ui8Byte, uint8_t _ui8Mask = 0xFF, bool _bFold = false ) {
				vBytes.push_back( uint8_t( _ui8Byte & _ui8Mask ) );
				vMask.push_back( _ui8Mask );
				vFold.push_back( _bFold ? uint8_t( 1 ) : uint8_t( 0 ) );
			}
		};

		/** A match. */
		struct MX_HIT {
			uint64_t														ui64Address = 0;										/**< The first address. */
			uint32_t														ui32Size = 0;											/**< The number of bytes that matched (0 for lines). */
			size_t															sSpace = 0;												/**< The index of the space. */
			size_t															sLine = SIZE_MAX;										/**< The line (listing searches), or SIZE_MAX. */
		};

		/** A search of the listing that is done a part at a time (see BeginListingScan() and StepListingScan()). */
		struct MX_LISTING_SCAN {
			std::wstring													wsText;													/**< The text to find. */
			std::vector<MX_HIT>												vHits;													/**< The lines found. */
			size_t															sMax = MX_SL_MAX_HITS;									/**< The most lines to find. */
			size_t															sNext = 0;												/**< The next line to read. */
			size_t															sDone = 0;												/**< The number of lines read. */
			size_t															sTotal = 0;												/**< The number of lines to read. */
			bool															bCase = false;											/**< True if letters must match in case. */
			bool															bBackward = false;										/**< True to search toward the start. */
			bool															bFindAll = false;										/**< True to find every line rather than the first. */
			bool															bWrapped = false;										/**< True once the search wrapped around. */
			bool															bFinished = false;										/**< True once the search is done. */
			bool															bTruncated = false;										/**< True if more lines matched than sMax. */
		};

		/** A search. */
		struct MX_QUERY {
			std::wstring													wsText;													/**< What to search for. */
			uint8_t															ui8Kind = MX_SK_BYTES;									/**< MX_SEARCH_KINDS. */
			bool															bCase = false;											/**< True if letters must match in case. */
			bool															bBackward = false;										/**< True to search toward lower addresses. */
			bool															bAllSpaces = false;										/**< True to list matches in every space. */
			bool															bFindAll = false;										/**< True to list every match. */
		};


		// == Functions.
		/**
		 * Parses a byte pattern: hexadecimal bytes (48 8B 05 or 488B05), ? or ?? for any byte, ? for any digit (4? or ?F), and quoted
		 *	text ("abc" as UTF-8, L"abc" or u"abc" as UTF-16, with \" \\ \n \r \t \0 and \xHH escapes).
		 *
		 * \param _wsText The pattern.
		 * \param _pPattern Receives the pattern.
		 * \param _wsError Receives the reason the pattern is wrong.
		 * \return Returns true if the pattern was parsed.
		 **/
		static bool															ParsePattern( const std::wstring &_wsText, MX_PATTERN &_pPattern, std::wstring &_wsError );

		/**
		 * Makes the pattern of text in an encoding.
		 *
		 * \param _wsText The text.
		 * \param _bUtf16 True for little-endian UTF-16, false for UTF-8.
		 * \param _bCase True if letters must match in case.
		 * \param _pPattern Receives the pattern.
		 **/
		static void															TextPattern( const std::wstring &_wsText, bool _bUtf16, bool _bCase, MX_PATTERN &_pPattern );

		/**
		 * Makes the byte patterns of a search (every kind but MX_SK_LISTING).
		 *
		 * \param _qQuery The search.
		 * \param _vPatterns Receives the patterns (one per encoding).
		 * \param _wsError Receives the reason the search is wrong.
		 * \return Returns true if the patterns were made.
		 **/
		static bool															Compile( const MX_QUERY &_qQuery, std::vector<MX_PATTERN> &_vPatterns, std::wstring &_wsError );

		/**
		 * Determines whether bytes match a pattern.
		 *
		 * \param _pui8Data The bytes (at least _pPattern.Size() of them).
		 * \param _pPattern The pattern.
		 * \return Returns true if the bytes match.
		 **/
		static bool															Matches( const uint8_t * _pui8Data, const MX_PATTERN &_pPattern );

		/**
		 * Finds a pattern in bytes.
		 *
		 * \param _pui8Data The bytes.
		 * \param _sSize The number of bytes.
		 * \param _pPattern The pattern.
		 * \param _sFrom Where to start (the first offset tried).
		 * \param _bBackward True to search toward the start.
		 * \param _pui8Readable If not nullptr, nonzero for each byte that can match (bytes that could be read).
		 * \return Returns the offset of the match, or SIZE_MAX.
		 **/
		static size_t														Find( const uint8_t * _pui8Data, size_t _sSize, const MX_PATTERN &_pPattern, size_t _sFrom, bool _bBackward, const uint8_t * _pui8Readable = nullptr );

		/**
		 * Finds the nearest match of any of several patterns in the space being viewed, wrapping around at the end.
		 *
		 * \param _ddDoc The document.
		 * \param _vPatterns The patterns.
		 * \param _ui64From The first address tried.
		 * \param _bBackward True to search toward lower addresses.
		 * \param _hHit Receives the match.
		 * \param _bWrapped Receives true if the search wrapped around.
		 * \return Returns true if something matched.
		 **/
		static bool															FindInDocument( const CDisasmDocument &_ddDoc, const std::vector<MX_PATTERN> &_vPatterns, uint64_t _ui64From, bool _bBackward, MX_HIT &_hHit, bool &_bWrapped );

		/**
		 * Lists every match of several patterns in the space being viewed.
		 *
		 * \param _ddDoc The document.
		 * \param _vPatterns The patterns.
		 * \param _sMax The most matches to list.
		 * \param _vHits Receives the matches, sorted by address.
		 * \return Returns false if there were more matches than _sMax.
		 **/
		static bool															FindAllInDocument( const CDisasmDocument &_ddDoc, const std::vector<MX_PATTERN> &_vPatterns, size_t _sMax, std::vector<MX_HIT> &_vHits );

		/**
		 * Lists every match of several patterns in a space of a source (reading the space a piece at a time).
		 *
		 * \param _dsSource The source.
		 * \param _sSpace The index of the space.
		 * \param _vPatterns The patterns.
		 * \param _sMax The most matches to list.
		 * \param _vHits The list to which to append the matches.
		 * \return Returns false if there were more matches than _sMax.
		 **/
		static bool															FindAllInSpace( const CDisasmSource &_dsSource, size_t _sSpace, const std::vector<MX_PATTERN> &_vPatterns, size_t _sMax, std::vector<MX_HIT> &_vHits );

		/**
		 * Determines whether a line of the listing contains text.
		 *
		 * \param _ddDoc The document.
		 * \param _sLine The line.
		 * \param _wsText The text.
		 * \param _bCase True if letters must match in case.
		 * \return Returns true if the address, instruction, label, or comment of the line contains the text.
		 **/
		static bool															LineMatches( const CDisasmDocument &_ddDoc, size_t _sLine, const std::wstring &_wsText, bool _bCase );

		/**
		 * Finds the nearest line of the listing that contains text, wrapping around at the end.
		 *
		 * \param _ddDoc The document.
		 * \param _wsText The text.
		 * \param _bCase True if letters must match in case.
		 * \param _sFrom The first line tried.
		 * \param _bBackward True to search toward the start.
		 * \param _hHit Receives the match.
		 * \param _bWrapped Receives true if the search wrapped around.
		 * \return Returns true if a line matched.
		 **/
		static bool															FindInListing( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sFrom, bool _bBackward, MX_HIT &_hHit, bool &_bWrapped );

		/**
		 * Starts a search of the listing that can be done a part at a time.
		 *
		 * \param _ddDoc The document.
		 * \param _wsText The text.
		 * \param _bCase True if letters must match in case.
		 * \param _sFrom The first line tried (ignored when finding every line).
		 * \param _bBackward True to search toward the start (ignored when finding every line).
		 * \param _bFindAll True to find every line, false to stop at the first.
		 * \param _lsScan Receives the search.
		 **/
		static void															BeginListingScan( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sFrom, bool _bBackward, bool _bFindAll, MX_LISTING_SCAN &_lsScan );

		/**
		 * Continues a search of the listing.
		 *
		 * \param _ddDoc The document (unchanged since the search started).
		 * \param _lsScan The search.
		 * \param _sLines The most lines to read.
		 * \return Returns true once the search is done.
		 **/
		static bool															StepListingScan( const CDisasmDocument &_ddDoc, MX_LISTING_SCAN &_lsScan, size_t _sLines );

		/**
		 * Lists every line of the listing that contains text.
		 *
		 * \param _ddDoc The document.
		 * \param _wsText The text.
		 * \param _bCase True if letters must match in case.
		 * \param _sMax The most matches to list.
		 * \param _vHits Receives the matches, in order.
		 * \return Returns false if there were more matches than _sMax.
		 **/
		static bool															FindAllInListing( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sMax, std::vector<MX_HIT> &_vHits );

		/**
		 * Determines whether text contains other text.
		 *
		 * \param _wsHay The text to search.
		 * \param _wsNeedle The text to find.
		 * \param _bCase True if letters must match in case.
		 * \return Returns true if _wsHay contains _wsNeedle.
		 **/
		static bool															Contains( const std::wstring &_wsHay, const std::wstring &_wsNeedle, bool _bCase );

		/**
		 * Scores how well a name matches what was typed: exact matches score highest, then prefixes, then other substrings (more if they
		 *	start a word), then the letters in order (more if they start words or follow each other).  Case is ignored.
		 *
		 * \param _wsQuery What was typed.
		 * \param _wsName The name.
		 * \return Returns the score, or a negative number if the name does not match.
		 **/
		static int32_t														FuzzyScore( const std::wstring &_wsQuery, const std::wstring &_wsName );


	protected :
		// == Functions.
		/**
		 * Lowercases a character (ASCII and the rest of the Basic Multilingual Plane).
		 *
		 * \param _wcChar The character.
		 * \return Returns the lowercase character.
		 **/
		static wchar_t														Lower( wchar_t _wcChar );

		/**
		 * Determines whether a character of a name starts a word (it follows _ . @ ? $ : or a space, is an uppercase letter after a
		 *	lowercase letter, or is a digit after a letter).
		 *
		 * \param _wsName The name.
		 * \param _sIndex The index of the character.
		 * \return Returns true if the character starts a word.
		 **/
		static bool															WordStart( const std::wstring &_wsName, size_t _sIndex );

		/**
		 * Gets the next code point of text (joining UTF-16 surrogate pairs).
		 *
		 * \param _wsText The text.
		 * \param _sIndex The index of the next character; advanced past the code point.
		 * \return Returns the code point.
		 **/
		static uint32_t														NextCodePoint( const std::wstring &_wsText, size_t &_sIndex );

		/**
		 * Appends the bytes of a code point to a pattern.
		 *
		 * \param _pPattern The pattern.
		 * \param _ui32Code The code point.
		 * \param _bUtf16 True for little-endian UTF-16, false for UTF-8.
		 * \param _bFold True if letters match either case.
		 **/
		static void															AppendCodePoint( MX_PATTERN &_pPattern, uint32_t _ui32Code, bool _bUtf16, bool _bFold );
	};

}	// namespace mx
