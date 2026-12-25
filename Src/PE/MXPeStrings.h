#pragma once

#include "MXPeRelocations.h"
#include "MXPeStructs.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeStrings
	 * \brief Extracts printable strings (ASCII, UTF-8, and UTF-16LE) from a PE file, classifies them, attributes them to the structures that hold them,
	 *	and finds the code and data that refer to them.  Scan() is thread-safe; it reads the file through its own handle.
	 **/
	class CPeStrings {
	public :
		// == Enumerations.
		/** Encodings. */
		enum MX_ENCODING : uint8_t {
			MX_E_ASCII,													/**< 7-bit ASCII. */
			MX_E_UTF8,													/**< UTF-8 with at least one multibyte character. */
			MX_E_UTF16,													/**< UTF-16 little-endian. */
			MX_E_TOTAL
		};

		/** Content categories. */
		enum MX_CATEGORY : uint8_t {
			MX_C_URL,													/**< A URL. */
			MX_C_EMAIL,													/**< An e-mail address. */
			MX_C_IP,													/**< An IPv4 address. */
			MX_C_REGISTRY,												/**< A registry key. */
			MX_C_PATH,													/**< A file path or file name. */
			MX_C_GUID,													/**< A GUID. */
			MX_C_FORMAT,												/**< A printf-style format string. */
			MX_C_BASE64,												/**< Base64 data. */
			MX_C_HEX,													/**< A long hexadecimal number or blob. */
			MX_C_VERSION,												/**< A version number. */
			MX_C_IDENTIFIER,											/**< An identifier (API, symbol, or decorated name). */
			MX_C_TEXT,													/**< Readable text. */
			MX_C_OTHER,													/**< Anything else. */
			MX_C_TOTAL
		};

		/** The structures that hold strings. */
		enum MX_ORIGIN : uint8_t {
			MX_O_NONE,													/**< Not attributed. */
			MX_O_IMPORT_MODULE,											/**< The name of an imported DLL. */
			MX_O_IMPORT_NAME,											/**< The name of an imported function. */
			MX_O_EXPORT_MODULE,											/**< The name of the exporting module. */
			MX_O_EXPORT_NAME,											/**< The name of an exported function. */
			MX_O_SECTION_NAME,											/**< A section name in the section table. */
			MX_O_PDB_PATH,												/**< The PDB path of a CodeView record. */
			MX_O_RESOURCES,												/**< Inside the resource section data. */
			MX_O_CLR,													/**< Inside the .NET metadata. */
			MX_O_DEBUG,													/**< Inside the debug directory. */
			MX_O_CERTIFICATE,											/**< Inside the Authenticode certificate table. */
			MX_O_HEADERS,												/**< Inside the headers (other than section names). */
			MX_O_TOTAL
		};

		/** String flags. */
		enum MX_STRING_FLAGS : uint8_t {
			MX_SF_TERMINATED											= 1 << 0,	/**< Followed by a null character. */
			MX_SF_TRUNCATED												= 1 << 1,	/**< The stored text is shorter than the string. */
			MX_SF_NOISE													= 1 << 2,	/**< Probably not a real string. */
			MX_SF_INTERESTING											= 1 << 3,	/**< An indicator worth reviewing (URL, path, registry key, and so on). */
		};

		/** Locations that are not sections. */
		enum MX_LOCATION : uint16_t {
			MX_L_HEADERS												= 0xFFFD,	/**< The headers. */
			MX_L_OVERLAY												= 0xFFFE,	/**< Data after the last section. */
			MX_L_UNMAPPED												= 0xFFFF,	/**< Between sections, not mapped. */
		};

		/** Reference kinds. */
		enum MX_REFERENCE_KIND : uint8_t {
			MX_RK_RELOCATION,											/**< A pointer patched by a base relocation. */
			MX_RK_ABSOLUTE,												/**< A pointer-aligned absolute address in data. */
			MX_RK_IMMEDIATE,											/**< A 32-bit immediate in code (push or mov). */
			MX_RK_RIP_RELATIVE,											/**< A RIP-relative lea or mov in code. */
		};

		/** Limits. */
		static constexpr size_t											MX_MAX_STRINGS = 1000000;
		static constexpr size_t											MX_MAX_TEXT_POOL = 48 * 1024 * 1024;
		static constexpr uint32_t										MX_MAX_STORED_CHARS = 1024;
		static constexpr size_t											MX_MAX_REFERENCES = 2000;
		static constexpr uint8_t										MX_NOISE_THRESHOLD = 60;


		// == Types.
		/** A string. */
		struct MX_STRING {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Bytes = 0;								/**< The size in bytes (without the terminator). */
			uint32_t													ui32Chars = 0;								/**< The number of characters. */
			uint32_t													ui32TextStart = 0;							/**< The start of the stored text in MX_RESULT::vText. */
			uint32_t													ui32TextLen = 0;							/**< The number of stored characters. */
			uint32_t													ui32OriginIndex = 0;						/**< The import function, import module, or export entry (origin-specific). */
			uint16_t													ui16Location = MX_L_UNMAPPED;				/**< The section index, or MX_LOCATION. */
			uint8_t														ui8Encoding = MX_E_ASCII;					/**< The encoding (MX_ENCODING). */
			uint8_t														ui8Category = MX_C_OTHER;					/**< The category (MX_CATEGORY). */
			uint8_t														ui8Origin = MX_O_NONE;						/**< The origin (MX_ORIGIN). */
			uint8_t														ui8Flags = 0;								/**< MX_STRING_FLAGS. */
			uint8_t														ui8Quality = 0;								/**< 0 (garbage) to 100 (clearly a string). */
		};

		/** The raw extent of a section. */
		struct MX_SECTION_RANGE {
			uint64_t													ui64RawStart = 0;							/**< PointerToRawData. */
			uint64_t													ui64RawEnd = 0;								/**< PointerToRawData + SizeOfRawData, clamped to the file. */
		};

		/** A string start known from a structure. */
		struct MX_KNOWN {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint8_t														ui8Origin = MX_O_NONE;						/**< The origin (MX_ORIGIN). */
			uint32_t													ui32Index = 0;								/**< The origin-specific index. */
		};

		/** A file range that belongs to a structure. */
		struct MX_REGION {
			uint64_t													ui64Start = 0;								/**< The first file offset. */
			uint64_t													ui64End = 0;								/**< The end (exclusive). */
			uint8_t														ui8Origin = MX_O_NONE;						/**< The origin (MX_ORIGIN). */
		};

		/** What the scanner needs to know about the file (built on the caller's thread). */
		struct MX_LAYOUT {
			uint64_t													ui64FileSize = 0;							/**< The size of the file. */
			uint64_t													ui64HeaderEnd = 0;							/**< The end of the headers. */
			uint64_t													ui64OverlayStart = 0;						/**< The start of the overlay (the file size if none). */
			std::vector<MX_SECTION_RANGE>								vSections;									/**< The sections. */
			std::vector<bool>											vCode;										/**< True for each executable section. */
			std::vector<MX_KNOWN>										vKnown;										/**< Known string starts, sorted by offset. */
			std::vector<MX_REGION>										vRegions;									/**< Structure ranges. */
		};

		/** Scan options. */
		struct MX_OPTIONS {
			uint32_t													ui32MinLength = 4;							/**< The minimum number of characters. */
			bool														bAscii = true;								/**< Find ASCII strings. */
			bool														bUtf8 = true;								/**< Find UTF-8 strings. */
			bool														bUtf16 = true;								/**< Find UTF-16LE strings. */
			bool														bWideCjk = false;							/**< Accept CJK and Hangul characters in UTF-16 strings. */
		};

		/** The result of a scan. */
		struct MX_RESULT {
			std::vector<MX_STRING>										vStrings;									/**< The strings, sorted by offset. */
			std::vector<wchar_t>										vText;										/**< The text pool. */
			bool														bLimit = false;								/**< True if a limit stopped the scan. */
			bool														bCancelled = false;							/**< True if the scan was cancelled. */
			bool														bReadError = false;							/**< True if the file could not be read completely. */
			uint64_t													ui64Scanned = 0;							/**< The number of bytes scanned. */
			uint64_t													ui64Milliseconds = 0;						/**< The time taken. */
			MX_OPTIONS													oOptions;									/**< The options used. */
		};

		/** A reference to a string. */
		struct MX_REFERENCE {
			uint32_t													ui32Rva = 0;								/**< The RVA of the reference. */
			uint8_t														ui8Kind = MX_RK_ABSOLUTE;					/**< The kind (MX_REFERENCE_KIND). */
			size_t														sSection = SIZE_MAX;						/**< The section. */
		};


		// == Functions.
		/**
		 * Builds the layout of a PE file.
		 *
		 * \param _poPe The PE file.
		 * \return Returns the layout.
		 **/
		static MX_LAYOUT												BuildLayout( const CPeObject &_poPe );

		/**
		 * Scans a file for strings.
		 *
		 * \param _wsPath The file.
		 * \param _oOptions The options.
		 * \param _lLayout The layout of the file.
		 * \param _abCancel Set by another thread to stop the scan.
		 * \param _aui64Progress Receives the number of bytes scanned so far.
		 * \param _rResult Receives the strings.
		 * \return Returns true if the file was scanned (completely or up to a limit).
		 **/
		static bool														Scan( const std::wstring &_wsPath, const MX_OPTIONS &_oOptions, const MX_LAYOUT &_lLayout, const std::atomic<bool> &_abCancel,
																			std::atomic<uint64_t> &_aui64Progress, MX_RESULT &_rResult );

		/**
		 * Classifies text.
		 *
		 * \param _pwcText The text.
		 * \param _sLen The number of characters.
		 * \param _ui8Quality Receives the quality (0 to 100).
		 * \return Returns the category (MX_CATEGORY).
		 **/
		static uint8_t													Classify( const wchar_t * _pwcText, size_t _sLen, uint8_t &_ui8Quality );

		/**
		 * Determines whether a category is an indicator worth reviewing.
		 *
		 * \param _ui8Category The category (MX_CATEGORY).
		 * \return Returns true for URLs, e-mail and IP addresses, registry keys, paths, GUIDs, and Base64 data.
		 **/
		static bool														IsInteresting( uint8_t _ui8Category );

		/**
		 * Gets the stored text of a string.
		 *
		 * \param _rResult The result.
		 * \param _sString The string.
		 * \return Returns the text (possibly truncated; see MX_SF_TRUNCATED).
		 **/
		static std::wstring												Text( const MX_RESULT &_rResult, const MX_STRING &_sString );

		/**
		 * Decodes the bytes of a string.
		 *
		 * \param _ui8Encoding The encoding (MX_ENCODING).
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the text.
		 **/
		static std::wstring												Decode( uint8_t _ui8Encoding, const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Finds code and data that refer to an RVA.
		 *
		 * \param _poPe The PE file.
		 * \param _rRelocs The base relocations of the file.
		 * \param _ui32Rva The RVA.
		 * \return Returns up to MX_MAX_REFERENCES references, sorted by RVA.
		 **/
		static std::vector<MX_REFERENCE>								FindReferences( const CPeObject &_poPe, const CPeRelocations &_rRelocs, uint32_t _ui32Rva );

		/**
		 * Escapes text as a C string literal body.
		 *
		 * \param _wsText The text.
		 * \return Returns the escaped text without quotes.
		 **/
		static std::wstring												Escape( const std::wstring &_wsText );

		/**
		 * Gets the name of an encoding.
		 *
		 * \param _ui8Encoding The encoding (MX_ENCODING).
		 * \return Returns the name.
		 **/
		static std::wstring												EncodingName( uint8_t _ui8Encoding );

		/**
		 * Gets the name of a category.
		 *
		 * \param _ui8Category The category (MX_CATEGORY).
		 * \return Returns the name.
		 **/
		static std::wstring												CategoryName( uint8_t _ui8Category );

		/**
		 * Gets the name of an origin.
		 *
		 * \param _ui8Origin The origin (MX_ORIGIN).
		 * \return Returns the name.
		 **/
		static std::wstring												OriginName( uint8_t _ui8Origin );

		/**
		 * Gets the name of a reference kind.
		 *
		 * \param _ui8Kind The kind (MX_REFERENCE_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												ReferenceKindName( uint8_t _ui8Kind );

		/**
		 * Determines whether a UTF-16 code unit can be part of a string.
		 *
		 * \param _ui16Unit The unit.
		 * \param _bCjk True to accept CJK and Hangul.
		 * \return Returns true if the unit is accepted.
		 **/
		static bool														Utf16Accepted( uint16_t _ui16Unit, bool _bCjk );
	};

}	// namespace mx
