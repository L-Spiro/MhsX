#pragma once

#include "MXPeObject.h"

#include <atomic>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeCompare
	 * \brief Compares two PE files structurally (headers, data directories, sections, imports, exports, resources, version
	 *	information, debug information, Rich headers, signatures, and overlays) and byte by byte.
	 **/
	class CPeCompare {
	public :
		// == Enumerations.
		/** How an item differs.  "Added" means only the other file has it; "removed" means only this file has it. */
		enum MX_STATUS : uint8_t {
			MX_S_CHANGED,
			MX_S_ADDED,
			MX_S_REMOVED,
			MX_S_SAME,
			MX_S_TOTAL
		};

		/** Categories. */
		enum MX_CATEGORY : uint8_t {
			MX_C_FILE,
			MX_C_HEADERS,
			MX_C_DIRECTORIES,
			MX_C_SECTIONS,
			MX_C_IMPORTS,
			MX_C_EXPORTS,
			MX_C_RESOURCES,
			MX_C_VERSION,
			MX_C_DEBUG,
			MX_C_RICH,
			MX_C_SIGNATURES,
			MX_C_OVERLAY,
			MX_C_TOTAL
		};


		// == Types.
		/** A compared item. */
		struct MX_ITEM {
			uint8_t														ui8Category = MX_C_FILE;					/**< The category (MX_CATEGORY). */
			uint8_t														ui8Status = MX_S_SAME;						/**< The status (MX_STATUS). */
			std::wstring												wsItem;										/**< What was compared. */
			std::wstring												wsA;										/**< The value in this file. */
			std::wstring												wsB;										/**< The value in the other file. */
			bool														bOffsetA = false;							/**< True if ui64OffsetA is valid. */
			uint64_t													ui64OffsetA = 0;							/**< The file offset in this file. */
			uint64_t													ui64LengthA = 0;							/**< The length in this file. */
			bool														bOffsetB = false;							/**< True if ui64OffsetB is valid. */
			uint64_t													ui64OffsetB = 0;							/**< The file offset in the other file. */
			uint64_t													ui64LengthB = 0;							/**< The length in the other file. */
			bool														bExpected = false;							/**< True for values that differ on every build (time stamps, checksums, PDB identities). */
			std::wstring												wsNote;										/**< An explanation. */
		};

		/** A section pair. */
		struct MX_SECTION {
			std::wstring												wsName;										/**< The name. */
			size_t														sA = SIZE_MAX;								/**< The section in this file. */
			size_t														sB = SIZE_MAX;								/**< The section in the other file. */
			uint8_t														ui8Status = MX_S_SAME;						/**< The status (MX_STATUS). */
			uint64_t													ui64RawA = 0;								/**< The raw bytes compared in this file. */
			uint64_t													ui64RawB = 0;								/**< The raw bytes compared in the other file. */
			uint64_t													ui64OffsetA = 0;							/**< PointerToRawData in this file. */
			uint64_t													ui64OffsetB = 0;							/**< PointerToRawData in the other file. */
			uint32_t													ui32VirtA = 0;								/**< VirtualSize in this file. */
			uint32_t													ui32VirtB = 0;								/**< VirtualSize in the other file. */
			uint32_t													ui32CharsA = 0;								/**< Characteristics in this file. */
			uint32_t													ui32CharsB = 0;								/**< Characteristics in the other file. */
			bool														bHashEqual = false;							/**< True if the raw data is identical. */
			uint64_t													ui64DiffBytes = 0;							/**< The bytes that differ (including the length difference). */
			bool														bFirstDiff = false;							/**< True if ui64FirstDiff is valid. */
			uint64_t													ui64FirstDiff = 0;							/**< The first differing byte, relative to the section's raw data. */
			double														dSimilarity = 1.0;							/**< 1 - differing / larger size. */
		};

		/** A run of differing bytes at the same file offset in both files. */
		struct MX_RANGE {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint64_t													ui64Length = 0;								/**< The length. */
			uint64_t													ui64Differing = 0;							/**< The bytes in the run that differ (gaps of equal bytes are merged). */
		};

		/** The result of a comparison. */
		struct MX_RESULT {
			bool														bComplete = false;							/**< True if every stage ran. */
			bool														bCancelled = false;							/**< True if cancelled. */
			std::wstring												wsPathA;									/**< This file. */
			std::wstring												wsPathB;									/**< The other file. */
			uint64_t													ui64SizeA = 0;								/**< The size of this file. */
			uint64_t													ui64SizeB = 0;								/**< The size of the other file. */
			uint8_t														ui8ShaA[32] = {};							/**< The SHA-256 of this file. */
			uint8_t														ui8ShaB[32] = {};							/**< The SHA-256 of the other file. */
			bool														bHashed = false;							/**< True if both files were hashed. */
			bool														bIdentical = false;							/**< True if the files are byte-for-byte identical. */
			std::vector<MX_ITEM>										vItems;										/**< The compared items. */
			std::vector<MX_SECTION>										vSections;									/**< The section pairs. */
			std::vector<MX_RANGE>										vRanges;									/**< The differing byte runs within the common length. */
			bool														bRangesCapped = false;						/**< True if there were more runs than kept. */
			uint64_t													ui64DiffBytes = 0;							/**< The differing bytes within the common length. */
			uint64_t													ui64Common = 0;								/**< The common length. */
			size_t														sCounts[MX_S_TOTAL] = {};					/**< The items of each status. */
		};


		// == Functions.
		/**
		 * Compares two PE files.  Both files are read through their objects; neither is executed.
		 *
		 * \param _poA This file.
		 * \param _poB The other file.
		 * \param _abCancel Set to stop.
		 * \param _aui32Progress Receives the progress (0 to 1,000).
		 * \param _rResult Receives the result.
		 * \return Returns true if the comparison finished.
		 **/
		static bool														Compare( const CPeObject &_poA, const CPeObject &_poB, const std::atomic<bool> &_abCancel, std::atomic<uint32_t> &_aui32Progress, MX_RESULT &_rResult );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui8Status The status (MX_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												StatusName( uint8_t _ui8Status );

		/**
		 * Gets the name of a category.
		 *
		 * \param _ui8Category The category (MX_CATEGORY).
		 * \return Returns the name.
		 **/
		static std::wstring												CategoryName( uint8_t _ui8Category );

		/**
		 * Formats a SHA-256 digest.
		 *
		 * \param _pui8Digest The digest.
		 * \param _sBytes The number of bytes to show.
		 * \return Returns lowercase hexadecimal digits.
		 **/
		static std::wstring												HashText( const uint8_t * _pui8Digest, size_t _sBytes );

		/**
		 * Formats a value as hexadecimal.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns 0x followed by the digits.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a number with digit grouping.
		 *
		 * \param _ui64Value The value.
		 * \return Returns the digits.
		 **/
		static std::wstring												Dec( uint64_t _ui64Value );


	protected :
		// == Types.
		/** A header field. */
		struct MX_FIELD {
			std::wstring												wsName;										/**< The structure and field. */
			uint64_t													ui64Value = 0;								/**< The value. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Size = 0;								/**< The size. */
			bool														bExpected = false;							/**< True if it differs on every build. */
		};

		/** A keyed value for set comparisons. */
		struct MX_KEYED {
			std::wstring												wsKey;										/**< The key. */
			std::wstring												wsValue;									/**< The value shown. */
			uint64_t													ui64Offset = 0;								/**< The file offset (0 for none). */
			uint64_t													ui64Length = 0;								/**< The length. */
		};


		// == Functions.
		/**
		 * Gets the header fields of a file.
		 *
		 * \param _poPe The file.
		 * \return Returns the fields.
		 **/
		static std::vector<MX_FIELD>									Fields( const CPeObject &_poPe );

		/**
		 * Compares two keyed lists and adds items.
		 *
		 * \param _rResult The result.
		 * \param _ui8Category The category.
		 * \param _vA This file's entries.
		 * \param _vB The other file's entries.
		 * \param _bReportSame True to add items for equal entries.
		 * \param _wsPrefix Text placed before each key.
		 **/
		static void														CompareKeyed( MX_RESULT &_rResult, uint8_t _ui8Category, std::vector<MX_KEYED> _vA, std::vector<MX_KEYED> _vB, bool _bReportSame, const std::wstring &_wsPrefix );

		/**
		 * Adds an item that compares two values.
		 *
		 * \param _rResult The result.
		 * \param _ui8Category The category.
		 * \param _wsItem What was compared.
		 * \param _wsA This file's value.
		 * \param _wsB The other file's value.
		 * \param _bExpected True if it differs on every build.
		 * \return Returns the item.
		 **/
		static MX_ITEM &												AddPair( MX_RESULT &_rResult, uint8_t _ui8Category, const std::wstring &_wsItem, const std::wstring &_wsA, const std::wstring &_wsB, bool _bExpected = false );

		/**
		 * Hashes and compares the raw data of a section pair.
		 *
		 * \param _poA This file.
		 * \param _poB The other file.
		 * \param _sSection The section pair.
		 * \param _abCancel Set to stop.
		 **/
		static void														CompareSectionData( const CPeObject &_poA, const CPeObject &_poB, MX_SECTION &_sSection, const std::atomic<bool> &_abCancel );

		/**
		 * Compares the files byte by byte and hashes them.
		 *
		 * \param _poA This file.
		 * \param _poB The other file.
		 * \param _rResult The result.
		 * \param _abCancel Set to stop.
		 * \param _aui32Progress Receives the progress.
		 * \param _ui32From The progress at the start.
		 * \param _ui32To The progress at the end.
		 * \return Returns true if the comparison finished.
		 **/
		static bool														CompareBytes( const CPeObject &_poA, const CPeObject &_poB, MX_RESULT &_rResult, const std::atomic<bool> &_abCancel, std::atomic<uint32_t> &_aui32Progress, uint32_t _ui32From, uint32_t _ui32To );

		/**
		 * Converts ASCII text to a wide string.
		 *
		 * \param _sText The text.
		 * \return Returns the wide string.
		 **/
		static std::wstring												Wide( const std::string &_sText );

		/**
		 * Converts text to lower case.
		 *
		 * \param _wsText The text.
		 * \return Returns the lower-case text.
		 **/
		static std::wstring												Lower( const std::wstring &_wsText );
	};

}	// namespace mx
