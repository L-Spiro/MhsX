#pragma once

#include "MXPeStructs.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeDebugInfo
	 * \brief Reads the debug directory (IMAGE_DIRECTORY_ENTRY_DEBUG), its payloads, and decodes the known record types.
	 **/
	class CPeDebugInfo {
	public :
		// == Enumerations.
		/** Where a payload is stored. */
		enum MX_STORAGE : uint32_t {
			MX_ST_MAPPED,												/**< Mapped into the image (AddressOfRawData is set). */
			MX_ST_FILE_ONLY,											/**< Only in the file (PointerToRawData is set, AddressOfRawData is 0). */
			MX_ST_NONE,													/**< No payload. */
		};

		/** Record status. */
		enum MX_STATUS : uint32_t {
			MX_S_OK,													/**< The record and payload passed validation. */
			MX_S_FILE_ONLY,												/**< Valid; the payload is only in the file. */
			MX_S_MARKER,												/**< Valid; the record has no payload. */
			MX_S_WARNING,												/**< Potentially inconsistent. */
			MX_S_INVALID,												/**< Cannot be interpreted safely. */
			MX_S_UNSUPPORTED,											/**< No decoder for the type. */
		};

		/** CodeView formats. */
		enum MX_CODEVIEW_FORMAT : uint32_t {
			MX_CV_NONE,
			MX_CV_RSDS,													/**< PDB 7.0. */
			MX_CV_NB10,													/**< PDB 2.0. */
			MX_CV_PORTABLE,												/**< Portable PDB (RSDS with version 0x0100/0x504D). */
			MX_CV_OTHER,												/**< Embedded CodeView (NB09, NB11) or unknown. */
		};

		/** Kinds of byte ranges in payloads. */
		enum MX_SEGMENT_KIND : uint32_t {
			MX_SK_HEADER,												/**< A field of IMAGE_DEBUG_DIRECTORY. */
			MX_SK_SIGNATURE,											/**< A signature. */
			MX_SK_GUID,													/**< A GUID or identifier. */
			MX_SK_AGE,													/**< An age, count, or small field. */
			MX_SK_TEXT,													/**< A string. */
			MX_SK_ADDRESS,												/**< An address or offset. */
			MX_SK_SIZE,													/**< A size or length. */
			MX_SK_DATA,													/**< Hashes, digests, flags, and other data. */
			MX_SK_PADDING,												/**< Padding. */
			MX_SK_UNKNOWN,												/**< Bytes no decoder describes. */
		};

		/** The validation checks. */
		enum MX_CHECKS : uint32_t {
			MX_C_DIRECTORY,
			MX_C_SIZE_MULTIPLE,
			MX_C_TRUNCATED,
			MX_C_PAYLOAD_BOUNDS,
			MX_C_RVA_OFFSET,
			MX_C_CODEVIEW_SIGNATURE,
			MX_C_CODEVIEW_FIELDS,
			MX_C_PDB_PATH,
			MX_C_SYMBOL_IDENTITY,
			MX_C_SYMBOL_CHECKSUM,
			MX_C_POGO,
			MX_C_OMAP,
			MX_C_PORTABLE_PDB,
			MX_C_UNKNOWN_TYPES,
			MX_C_REPRO_HASH,
			MX_C_TOTAL
		};

		/** The results of checks. */
		enum MX_RESULT : uint32_t {
			MX_R_PASS,
			MX_R_INFO,
			MX_R_WARNING,
			MX_R_FAIL,
			MX_R_NOT_APPLICABLE,
		};

		/** Debug types. */
		enum MX_DEBUG_TYPE : uint32_t {
			MX_DT_UNKNOWN												= 0,
			MX_DT_COFF													= 1,
			MX_DT_CODEVIEW												= 2,
			MX_DT_FPO													= 3,
			MX_DT_MISC													= 4,
			MX_DT_EXCEPTION												= 5,
			MX_DT_FIXUP													= 6,
			MX_DT_OMAP_TO_SRC											= 7,
			MX_DT_OMAP_FROM_SRC											= 8,
			MX_DT_BORLAND												= 9,
			MX_DT_RESERVED10											= 10,
			MX_DT_CLSID													= 11,
			MX_DT_VC_FEATURE											= 12,
			MX_DT_POGO													= 13,
			MX_DT_ILTCG													= 14,
			MX_DT_MPX													= 15,
			MX_DT_REPRO													= 16,
			MX_DT_EMBEDDED_PORTABLE_PDB									= 17,
			MX_DT_SPGO													= 18,
			MX_DT_PDB_CHECKSUM											= 19,
			MX_DT_EX_DLLCHARACTERISTICS									= 20,
		};

		/** Limits. */
		static constexpr uint32_t										MX_ENTRY_SIZE = 28;
		static constexpr uint32_t										MX_MAX_ENTRIES = 4096;
		static constexpr uint32_t										MX_MAX_PAYLOAD = 64 * 1024 * 1024;
		static constexpr size_t											MX_MAX_DECOMPRESSED = 256 * 1024 * 1024;
		static constexpr size_t											MX_MAX_ROWS = 200000;


		// == Types.
		/** A decoded property. */
		struct MX_PROPERTY {
			std::wstring												wsLabel;									/**< The label. */
			std::wstring												wsValue;									/**< The value. */
			bool														bMono = false;								/**< True to show the value in a fixed-width font. */
		};

		/** A labeled range of payload bytes. */
		struct MX_SEGMENT {
			uint32_t													ui32Start = 0;								/**< The offset in the payload (or header). */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint32_t													ui32Kind = MX_SK_UNKNOWN;					/**< The kind (MX_SEGMENT_KIND). */
			std::wstring												wsLabel;									/**< The label. */
		};

		/** A row of a decoded table. */
		struct MX_ROW {
			std::vector<std::wstring>									vCells;										/**< The cells. */
			std::vector<uint64_t>										vKeys;										/**< Sort keys (0 to sort by text). */
			uint32_t													ui32Rva = 0;								/**< The RVA of the range (bRange). */
			uint32_t													ui32Size = 0;								/**< The size of the range (bRange). */
			bool														bRange = false;								/**< True if the row describes an image range. */
			bool														bProblem = false;							/**< True if the row failed validation. */
		};

		/** A decoded table. */
		struct MX_TABLE {
			std::wstring												wsTitle;									/**< The title. */
			std::vector<std::wstring>									vColumns;									/**< The column titles. */
			std::vector<MX_ROW>											vRows;										/**< The rows. */
			size_t														sTotal = 0;									/**< The number of records (rows may be capped). */
		};

		/** CodeView information. */
		struct MX_CODEVIEW {
			uint32_t													ui32Format = MX_CV_NONE;					/**< The format (MX_CODEVIEW_FORMAT). */
			uint32_t													ui32Signature = 0;							/**< The 4-byte signature. */
			uint8_t														ui8Guid[16] = {};							/**< The GUID (RSDS and portable). */
			uint32_t													ui32PdbSignature = 0;						/**< The PDB signature/timestamp (NB10). */
			uint32_t													ui32Offset = 0;								/**< The offset field (NB10). */
			uint32_t													ui32Age = 0;								/**< The age. */
			std::string													sPath;										/**< The recorded path (UTF-8). */
			bool														bTerminated = false;						/**< True if the path is null-terminated inside the payload. */
			uint32_t													ui32TimeDateStamp = 0;						/**< The TimeDateStamp of the record (part of portable PDB identities). */
		};

		/** A PDB checksum. */
		struct MX_CHECKSUM {
			bool														bValid = false;								/**< True if decoded. */
			std::string													sAlgorithm;									/**< The algorithm name. */
			std::vector<uint8_t>										vDigest;									/**< The digest. */
		};

		/** A debug-directory entry. */
		struct MX_ENTRY {
			uint32_t													ui32Index = 0;								/**< The index in the directory. */
			uint32_t													ui32RecordRva = 0;							/**< The RVA of the 28-byte record. */
			bool														bRecordFile = false;						/**< True if the record has a file offset. */
			uint64_t													ui64RecordOffset = 0;						/**< The file offset of the record. */
			uint8_t														ui8Header[MX_ENTRY_SIZE] = {};				/**< The record bytes. */
			MX_IMAGE_DEBUG_DIRECTORY									iddDir = {};								/**< The record. */
			uint32_t													ui32Storage = MX_ST_NONE;					/**< Where the payload is (MX_STORAGE). */
			size_t														sSection = SIZE_MAX;						/**< The section that holds the payload. */
			bool														bPayloadFile = false;						/**< True if the payload has a file offset. */
			uint64_t													ui64PayloadOffset = 0;						/**< The file offset of the payload. */
			std::vector<uint8_t>										vPayload;									/**< The payload bytes read. */
			bool														bPayloadComplete = false;					/**< True if every payload byte was read. */
			uint32_t													ui32Status = MX_S_OK;						/**< The status (MX_STATUS). */
			std::vector<std::wstring>									vProblems;									/**< Problems. */
			bool														bInvalid = false;							/**< True if a problem makes the record unsafe to interpret. */
			bool														bDecoded = false;							/**< True if a decoder exists for the type. */
			std::wstring												wsDescription;								/**< A summary. */
			std::wstring												wsDecodedTitle;								/**< The title of the decoded data. */
			std::vector<MX_PROPERTY>									vDecoded;									/**< Decoded properties. */
			MX_TABLE													tTable;										/**< A decoded table. */
			std::vector<MX_SEGMENT>										vSegments;									/**< Labeled payload ranges. */
			MX_CODEVIEW													cvCodeView;									/**< CodeView information (MX_DT_CODEVIEW). */
			MX_CHECKSUM													cChecksum;									/**< The checksum (MX_DT_PDB_CHECKSUM). */
			std::vector<uint8_t>										vDecompressed;								/**< The decompressed Portable PDB (MX_DT_EMBEDDED_PORTABLE_PDB). */
			bool														bPdbId = false;								/**< True if ui8PdbId was read from the #Pdb stream. */
			uint8_t														ui8PdbId[20] = {};							/**< The Portable PDB ID (GUID and stamp). */
		};

		/** The result of a check. */
		struct MX_CHECK {
			uint32_t													ui32Result = MX_R_NOT_APPLICABLE;			/**< The result (MX_RESULT). */
			size_t														sCount = 0;									/**< The number of problems. */
			std::wstring												wsDetails;									/**< A description. */
		};


		// == Functions.
		/**
		 * Reads and decodes the debug directory.
		 *
		 * \param _poPe The PE file, which must remain valid while the object is used.
		 * \return Returns true if the directory exists.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Gets the entries.
		 *
		 * \return Returns the entries in directory order.
		 **/
		const std::vector<MX_ENTRY> &									Entries() const { return m_vEntries; }

		/**
		 * Gets a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the check.
		 **/
		const MX_CHECK &												Check( uint32_t _ui32Check ) const { return m_cChecks[_ui32Check < MX_C_TOTAL ? _ui32Check : 0]; }

		/**
		 * Sets a check (used for the symbol-file checks, which depend on the files found).
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \param _ui32Result The result (MX_RESULT).
		 * \param _sCount The number of problems.
		 * \param _wsDetails The description.
		 **/
		void															SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails );

		/**
		 * Determines whether the directory exists.
		 *
		 * \return Returns true if the data directory is set.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Gets the directory RVA.
		 *
		 * \return Returns the RVA.
		 **/
		uint32_t														DirectoryRva() const { return m_ui32DirRva; }

		/**
		 * Gets the directory size.
		 *
		 * \return Returns the size from the data directory.
		 **/
		uint32_t														DirectorySize() const { return m_ui32DirSize; }

		/**
		 * Gets the file offset of the directory.
		 *
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the directory has a file offset.
		 **/
		bool															DirectoryOffset( uint64_t &_ui64Offset ) const { _ui64Offset = m_ui64DirOffset; return m_bDirFile; }

		/**
		 * Gets the section that holds the directory.
		 *
		 * \return Returns the section, or SIZE_MAX.
		 **/
		size_t															DirectorySection() const { return m_sDirSection; }

		/**
		 * Gets the image base.
		 *
		 * \return Returns the preferred image base.
		 **/
		uint64_t														ImageBase() const { return m_ui64ImageBase; }

		/**
		 * Determines whether the image is PE32+.
		 *
		 * \return Returns true for PE32+.
		 **/
		bool															Is64() const { return m_bIs64; }

		/**
		 * Gets the first decoded CodeView record.
		 *
		 * \return Returns the entry, or nullptr.
		 **/
		const MX_ENTRY *												CodeViewEntry() const;

		/**
		 * Gets the first decoded PDB checksum.
		 *
		 * \return Returns the entry, or nullptr.
		 **/
		const MX_ENTRY *												ChecksumEntry() const;

		/**
		 * Determines whether a REPRO record is present.
		 *
		 * \return Returns true if the image declares a reproducible build.
		 **/
		bool															Reproducible() const { return m_bRepro; }

		/**
		 * Gets the extended DLL characteristics.
		 *
		 * \param _ui32Flags Receives the flags.
		 * \return Returns true if an EX_DLLCHARACTERISTICS record was decoded.
		 **/
		bool															ExDllCharacteristics( uint32_t &_ui32Flags ) const { _ui32Flags = m_ui32ExDll; return m_bExDll; }

		/**
		 * Gets the total payload size.
		 *
		 * \return Returns the sum of SizeOfData.
		 **/
		uint64_t														PayloadBytes() const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or an empty string.
		 **/
		std::wstring													SectionName( size_t _sSection ) const;

		/**
		 * Finds the section that contains an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the section, or SIZE_MAX.
		 **/
		size_t															SectionForRva( uint64_t _ui64Rva ) const;

		/**
		 * Determines whether a section is executable.
		 *
		 * \param _sSection The section.
		 * \return Returns true if the section holds code.
		 **/
		bool															SectionIsCode( size_t _sSection ) const;

		/**
		 * Gets the name of a debug type.
		 *
		 * \param _ui32Type The type.
		 * \return Returns the symbolic name (such as CODEVIEW).
		 **/
		static std::wstring												TypeName( uint32_t _ui32Type );

		/**
		 * Gets a description of a debug type.
		 *
		 * \param _ui32Type The type.
		 * \return Returns what the type contains.
		 **/
		static std::wstring												TypeMeaning( uint32_t _ui32Type );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui32Status The status (MX_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												StatusName( uint32_t _ui32Status );

		/**
		 * Gets the name of a storage class.
		 *
		 * \param _ui32Storage The storage (MX_STORAGE).
		 * \return Returns the name.
		 **/
		static std::wstring												StorageName( uint32_t _ui32Storage );

		/**
		 * Gets the name of a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the name.
		 **/
		static std::wstring												CheckName( uint32_t _ui32Check );

		/**
		 * Formats a GUID stored in little-endian Windows layout.
		 *
		 * \param _pui8Guid The 16 bytes.
		 * \return Returns the GUID (such as 6F22B8D1-A7C2-4D3E-9A5B-64C203E64CF9).
		 **/
		static std::wstring												GuidText( const uint8_t * _pui8Guid );

		/**
		 * Gets the symbol-store key of a CodeView record.
		 *
		 * \param _cvCodeView The record.
		 * \return Returns the key, or an empty string.
		 **/
		static std::wstring												SymbolStoreKey( const MX_CODEVIEW &_cvCodeView );

		/**
		 * Gets the file name of a recorded PDB path.
		 *
		 * \param _sPath The path (UTF-8).
		 * \return Returns the part after the last slash or backslash.
		 **/
		static std::wstring												PdbFileName( const std::string &_sPath );

		/**
		 * Converts UTF-8 to UTF-16.
		 *
		 * \param _sText The text.
		 * \return Returns the text, with invalid sequences replaced by U+FFFD.
		 **/
		static std::wstring												Utf8( const std::string &_sText );

		/**
		 * Formats a timestamp.
		 *
		 * \param _ui32Stamp Seconds since 1970-01-01 UTC.
		 * \return Returns the date and time.
		 **/
		static std::wstring												DateText( uint32_t _ui32Stamp );

		/**
		 * Suggests a file extension for extracted data.
		 *
		 * \param _eEntry The entry.
		 * \return Returns the extension with its dot.
		 **/
		static std::wstring												ExtensionFor( const MX_ENTRY &_eEntry );

		/**
		 * Formats bytes as hexadecimal pairs without separators.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sLen The number of bytes.
		 * \return Returns the text.
		 **/
		static std::wstring												HexString( const uint8_t * _pui8Bytes, size_t _sLen );

		/**
		 * Formats a number in hexadecimal.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text with a 0x prefix.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a number in decimal.
		 *
		 * \param _ui64Value The value.
		 * \return Returns the text.
		 **/
		static std::wstring												Dec( uint64_t _ui64Value );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The entries. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The checks. */
		MX_CHECK														m_cChecks[MX_C_TOTAL];
		/** Problem counts per check. */
		size_t															m_sCheckCounts[MX_C_TOTAL] = {};
		/** The first problem text per check. */
		std::wstring													m_wsCheckFirst[MX_C_TOTAL];
		/** True if a check found a failure (not only warnings). */
		bool															m_bCheckFail[MX_C_TOTAL] = {};
		/** True if a check had something to examine. */
		bool															m_bCheckUsed[MX_C_TOTAL] = {};
		/** True if the directory is set. */
		bool															m_bPresent = false;
		/** The directory RVA. */
		uint32_t														m_ui32DirRva = 0;
		/** The directory size. */
		uint32_t														m_ui32DirSize = 0;
		/** True if the directory has a file offset. */
		bool															m_bDirFile = false;
		/** The file offset of the directory. */
		uint64_t														m_ui64DirOffset = 0;
		/** The section of the directory. */
		size_t															m_sDirSection = SIZE_MAX;
		/** The directory bytes that could be read. */
		uint32_t														m_ui32DirRead = 0;
		/** The preferred image base. */
		uint64_t														m_ui64ImageBase = 0;
		/** The size of the image. */
		uint32_t														m_ui32SizeOfImage = 0;
		/** True for PE32+. */
		bool															m_bIs64 = false;
		/** True if a REPRO record is present. */
		bool															m_bRepro = false;
		/** True if an EX_DLLCHARACTERISTICS record was decoded. */
		bool															m_bExDll = false;
		/** The extended DLL characteristics. */
		uint32_t														m_ui32ExDll = 0;
		/** The sections. */
		std::vector<MX_IMAGE_SECTION_HEADER>							m_vSections;


		// == Functions.
		/**
		 * Reads the payload of an entry and classifies its storage.
		 *
		 * \param _eEntry The entry.
		 **/
		void															ReadPayload( MX_ENTRY &_eEntry );

		/**
		 * Decodes the payload of an entry.
		 *
		 * \param _eEntry The entry.
		 **/
		void															Decode( MX_ENTRY &_eEntry );

		/**
		 * Decodes a CodeView record.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeCodeView( MX_ENTRY &_eEntry );

		/**
		 * Decodes a POGO record.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodePogo( MX_ENTRY &_eEntry );

		/**
		 * Decodes a REPRO record.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeRepro( MX_ENTRY &_eEntry );

		/**
		 * Decodes a PDB checksum.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeChecksum( MX_ENTRY &_eEntry );

		/**
		 * Decodes extended DLL characteristics.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeExDll( MX_ENTRY &_eEntry );

		/**
		 * Decodes Visual C++ feature counts.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeVcFeature( MX_ENTRY &_eEntry );

		/**
		 * Decodes FPO records.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeFpo( MX_ENTRY &_eEntry );

		/**
		 * Decodes an OMAP table.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeOmap( MX_ENTRY &_eEntry );

		/**
		 * Decodes a MISC record.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeMisc( MX_ENTRY &_eEntry );

		/**
		 * Decodes COFF symbols.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodeCoff( MX_ENTRY &_eEntry );

		/**
		 * Decodes an embedded Portable PDB.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodePortablePdb( MX_ENTRY &_eEntry );

		/**
		 * Records a problem.
		 *
		 * \param _eEntry The entry.
		 * \param _ui32Check The check (MX_CHECKS).
		 * \param _bInvalid True if the record cannot be interpreted safely.
		 * \param _wsText The description.
		 **/
		void															Problem( MX_ENTRY &_eEntry, uint32_t _ui32Check, bool _bInvalid, const std::wstring &_wsText );

		/**
		 * Fills the checks.
		 **/
		void															Validate();

		/**
		 * Adds a property.
		 *
		 * \param _eEntry The entry.
		 * \param _wsLabel The label.
		 * \param _wsValue The value.
		 * \param _bMono True for a fixed-width value.
		 **/
		static void														Prop( MX_ENTRY &_eEntry, const std::wstring &_wsLabel, const std::wstring &_wsValue, bool _bMono );

		/**
		 * Adds a segment.
		 *
		 * \param _eEntry The entry.
		 * \param _ui32Start The offset.
		 * \param _ui32Size The size.
		 * \param _ui32Kind The kind (MX_SEGMENT_KIND).
		 * \param _wsLabel The label.
		 **/
		static void														Segment( MX_ENTRY &_eEntry, uint32_t _ui32Start, uint32_t _ui32Size, uint32_t _ui32Kind, const std::wstring &_wsLabel );

		/**
		 * Reads a little-endian 32-bit value from the payload.
		 *
		 * \param _vBytes The bytes.
		 * \param _sOffset The offset.
		 * \return Returns the value, or 0 if it is out of range.
		 **/
		static uint32_t													U32( const std::vector<uint8_t> &_vBytes, size_t _sOffset );

		/**
		 * Reads a little-endian 16-bit value from the payload.
		 *
		 * \param _vBytes The bytes.
		 * \param _sOffset The offset.
		 * \return Returns the value, or 0 if it is out of range.
		 **/
		static uint16_t													U16( const std::vector<uint8_t> &_vBytes, size_t _sOffset );
	};

}	// namespace mx
