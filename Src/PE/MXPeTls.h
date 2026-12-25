#pragma once

#include "MXPeRelocations.h"
#include "MXPeStructs.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeTls
	 * \brief Reads the TLS directory (IMAGE_DIRECTORY_ENTRY_TLS): its fields, the initialization template, the index storage, the callback array, and the
	 *	base relocations that patch them.
	 **/
	class CPeTls {
	public :
		// == Enumerations.
		/** The fields of IMAGE_TLS_DIRECTORY. */
		enum MX_FIELD_ID : uint32_t {
			MX_F_START,
			MX_F_END,
			MX_F_INDEX,
			MX_F_CALLBACKS,
			MX_F_ZERO_FILL,
			MX_F_CHARACTERISTICS,
			MX_F_TOTAL
		};

		/** Field types. */
		enum MX_TYPE : uint32_t {
			MX_T_VA,													/**< A virtual address. */
			MX_T_SIZE,													/**< A size. */
			MX_T_BITFIELD,												/**< Flags. */
		};

		/** Callback status. */
		enum MX_CALLBACK_STATUS : uint32_t {
			MX_CS_EXECUTABLE,											/**< In an executable section. */
			MX_CS_NOT_EXECUTABLE,										/**< In the image, but not in an executable section. */
			MX_CS_OUTSIDE,												/**< Outside the image. */
			MX_CS_TERMINATOR,											/**< The null terminator. */
		};

		/** Relocation status. */
		enum MX_RELOC_STATUS : uint32_t {
			MX_RS_FOUND,												/**< A relocation patches the value. */
			MX_RS_MISSING,												/**< No relocation patches the value. */
			MX_RS_WIDTH,												/**< A relocation exists but patches a different width. */
			MX_RS_NOT_NEEDED,											/**< The value is null. */
			MX_RS_TEMPLATE,												/**< A relocation found inside the template. */
		};

		/** The validation checks. */
		enum MX_CHECKS : uint32_t {
			MX_C_TRUNCATED,
			MX_C_DIRECTORY,
			MX_C_TEMPLATE_ORDER,
			MX_C_TEMPLATE_RANGE,
			MX_C_SIZE_OVERFLOW,
			MX_C_ALIGNMENT,
			MX_C_RESERVED,
			MX_C_INDEX_POINTER,
			MX_C_INDEX_WRITABLE,
			MX_C_CALLBACK_POINTER,
			MX_C_TERMINATOR,
			MX_C_CALLBACK_RANGE,
			MX_C_CALLBACK_EXECUTABLE,
			MX_C_MISALIGNED,
			MX_C_RELOCATIONS,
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

		/** Reference kinds. */
		enum MX_REFERENCE_KIND : uint32_t {
			MX_RK_ABSOLUTE,												/**< The preferred VA stored as a pointer. */
			MX_RK_RELOCATION,											/**< A relocated pointer to the address. */
			MX_RK_RIP_RELATIVE,											/**< A 32-bit RIP-relative displacement (heuristic). */
		};

		/** Limits. */
		static constexpr uint32_t										MX_MAX_CALLBACKS = 4096;
		static constexpr uint64_t										MX_MAX_TEMPLATE = 64ULL * 1024 * 1024;
		static constexpr size_t											MX_MAX_REFERENCES = 1000;


		// == Types.
		/** A resolved address. */
		struct MX_TARGET {
			bool														bValid = false;								/**< True if the address is inside the image. */
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			bool														bFile = false;								/**< True if the address has a file offset. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			size_t														sSection = SIZE_MAX;						/**< The section, or SIZE_MAX. */
		};

		/** A field of the directory. */
		struct MX_FIELD {
			std::wstring												wsName;										/**< The name. */
			uint32_t													ui32Offset = 0;								/**< The offset in the directory. */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint32_t													ui32Type = MX_T_VA;							/**< The type (MX_TYPE). */
			bool														bAvailable = false;							/**< True if the field was read. */
			uint8_t														ui8Bytes[8] = {};							/**< The stored bytes. */
			uint64_t													ui64Value = 0;								/**< The value. */
			MX_TARGET													tTarget;									/**< The target (MX_T_VA). */
			bool														bExclusive = false;							/**< True for an exclusive end boundary. */
			std::wstring												wsDescription;								/**< A short description. */
			std::wstring												wsInterpretation;							/**< A detailed interpretation. */
			std::vector<std::wstring>									vProblems;									/**< Problems. */
		};

		/** A callback-array element. */
		struct MX_CALLBACK {
			uint32_t													ui32Index = 0;								/**< The index in the array. */
			uint32_t													ui32SlotRva = 0;							/**< The RVA of the pointer. */
			bool														bSlotFile = false;							/**< True if the pointer has a file offset. */
			uint64_t													ui64SlotOffset = 0;							/**< The file offset of the pointer. */
			uint8_t														ui8Bytes[8] = {};							/**< The stored bytes. */
			uint64_t													ui64Value = 0;								/**< The stored VA. */
			MX_TARGET													tTarget;									/**< The callback. */
			uint32_t													ui32Status = MX_CS_TERMINATOR;				/**< The status (MX_CALLBACK_STATUS). */
			std::string													sSymbol;									/**< The symbol, or empty. */
		};

		/** A relocation cross-reference. */
		struct MX_RELOC_ROW {
			std::wstring												wsName;										/**< The field or slot. */
			uint32_t													ui32StorageRva = 0;							/**< The RVA of the stored VA. */
			uint32_t													ui32Width = 0;								/**< The width of the stored VA. */
			uint64_t													ui64Value = 0;								/**< The stored VA. */
			MX_TARGET													tTarget;									/**< Its target. */
			size_t														sEntry = SIZE_MAX;							/**< The relocation entry, or SIZE_MAX. */
			std::wstring												wsType;										/**< The relocation type. */
			uint32_t													ui32Status = MX_RS_MISSING;					/**< The status (MX_RELOC_STATUS). */
			uint32_t													ui32Field = MX_F_TOTAL;						/**< The field (MX_FIELD_ID), or MX_F_TOTAL. */
			size_t														sCallback = SIZE_MAX;						/**< The callback, or SIZE_MAX. */
		};

		/** A reference to an address. */
		struct MX_REFERENCE {
			uint32_t													ui32Rva = 0;								/**< The RVA of the reference. */
			uint32_t													ui32Kind = MX_RK_ABSOLUTE;					/**< The kind (MX_REFERENCE_KIND). */
			size_t														sSection = SIZE_MAX;						/**< The section. */
		};

		/** The result of a check. */
		struct MX_CHECK {
			uint32_t													ui32Result = MX_R_NOT_APPLICABLE;			/**< The result (MX_RESULT). */
			size_t														sCount = 0;									/**< The number of problems. */
			std::wstring												wsDetails;									/**< A description. */
		};


		// == Functions.
		/**
		 * Reads the TLS directory.
		 *
		 * \param _poPe The PE file, which must remain valid while the object is used.
		 * \return Returns true if the directory exists.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Resolves symbols again (after debugging symbols are loaded or released).
		 **/
		void															ResolveSymbols();

		/**
		 * Determines whether the directory exists.
		 *
		 * \return Returns true if the data directory is set.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Gets the fields.
		 *
		 * \return Returns the six fields.
		 **/
		const std::vector<MX_FIELD> &									Fields() const { return m_vFields; }

		/**
		 * Gets the callback array, including the terminator if one was found.
		 *
		 * \return Returns the elements in array order.
		 **/
		const std::vector<MX_CALLBACK> &								Callbacks() const { return m_vCallbacks; }

		/**
		 * Gets the number of callbacks, excluding the terminator.
		 *
		 * \return Returns the number of callback functions.
		 **/
		size_t															CallbackCount() const;

		/**
		 * Determines whether the callback array ends with a null pointer.
		 *
		 * \return Returns true if a terminator was found.
		 **/
		bool															Terminated() const { return m_bTerminated; }

		/**
		 * Gets the relocation cross-references.
		 *
		 * \return Returns the rows.
		 **/
		const std::vector<MX_RELOC_ROW> &								Relocations() const { return m_vRelocs; }

		/**
		 * Gets the base relocations of the image.
		 *
		 * \return Returns the parsed relocation directory.
		 **/
		const CPeRelocations &											BaseRelocations() const { return m_rRelocs; }

		/**
		 * Gets a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the check.
		 **/
		const MX_CHECK &												Check( uint32_t _ui32Check ) const { return m_cChecks[_ui32Check < MX_C_TOTAL ? _ui32Check : 0]; }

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
		 * Gets the size of the structure for the image's format.
		 *
		 * \return Returns 24 or 40.
		 **/
		uint32_t														StructureSize() const { return m_bIs64 ? 40 : 24; }

		/**
		 * Gets the directory bytes that could be read.
		 *
		 * \return Returns the bytes.
		 **/
		const std::vector<uint8_t> &									Bytes() const { return m_vBytes; }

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
		 * Determines whether the image is PE32+.
		 *
		 * \return Returns true for PE32+.
		 **/
		bool															Is64() const { return m_bIs64; }

		/**
		 * Gets the pointer width.
		 *
		 * \return Returns 4 or 8.
		 **/
		uint32_t														PointerSize() const { return m_bIs64 ? 8 : 4; }

		/**
		 * Gets the preferred image base.
		 *
		 * \return Returns the image base.
		 **/
		uint64_t														ImageBase() const { return m_ui64ImageBase; }

		/**
		 * Gets the size of the initialized template.
		 *
		 * \return Returns EndAddressOfRawData - StartAddressOfRawData, or 0 if the end precedes the start.
		 **/
		uint64_t														TemplateSize() const { return m_ui64TemplateSize; }

		/**
		 * Gets the template bytes that could be read (bytes beyond the section's raw data read as zero).
		 *
		 * \return Returns the bytes.
		 **/
		const std::vector<uint8_t> &									Template() const { return m_vTemplate; }

		/**
		 * Gets the number of template bytes backed by the file.
		 *
		 * \return Returns the file-backed prefix of the template.
		 **/
		uint64_t														TemplateFileBytes() const { return m_ui64TemplateFile; }

		/**
		 * Gets the size of the zero fill.
		 *
		 * \return Returns SizeOfZeroFill.
		 **/
		uint32_t														ZeroFill() const;

		/**
		 * Gets the logical size of the TLS block of each thread.
		 *
		 * \return Returns the template size plus the zero fill (saturated).
		 **/
		uint64_t														BlockSize() const { return m_ui64TemplateSize > ~0ULL - ZeroFill() ? ~0ULL : m_ui64TemplateSize + ZeroFill(); }

		/**
		 * Gets the requested alignment.
		 *
		 * \param _ui64Alignment Receives the alignment in bytes (0 if unspecified).
		 * \return Returns true if the encoding is valid.
		 **/
		bool															Alignment( uint64_t &_ui64Alignment ) const;

		/**
		 * Gets the characteristics bits that are not the alignment field.
		 *
		 * \return Returns the reserved bits.
		 **/
		uint32_t														ReservedBits() const;

		/**
		 * Gets the index storage.
		 *
		 * \return Returns the target of AddressOfIndex.
		 **/
		const MX_TARGET &												IndexTarget() const { return m_vFields[MX_F_INDEX].tTarget; }

		/**
		 * Gets the on-disk value of the index storage.
		 *
		 * \param _ui32Value Receives the DWORD stored in the file.
		 * \return Returns true if the value was read.
		 **/
		bool															IndexValue( uint32_t &_ui32Value ) const { _ui32Value = m_ui32IndexValue; return m_bIndexRead; }

		/**
		 * Gets the symbol of the index storage.
		 *
		 * \return Returns the symbol, or empty.
		 **/
		const std::string &												IndexSymbol() const { return m_sIndexSymbol; }

		/**
		 * Gets the relocation row of a field.
		 *
		 * \param _ui32Field The field (MX_FIELD_ID).
		 * \return Returns the row, or nullptr.
		 **/
		const MX_RELOC_ROW *											FieldRelocation( uint32_t _ui32Field ) const;

		/**
		 * Gets the relocation row of a callback slot.
		 *
		 * \param _sCallback The callback.
		 * \return Returns the row, or nullptr.
		 **/
		const MX_RELOC_ROW *											CallbackRelocation( size_t _sCallback ) const;

		/**
		 * Determines whether the image expects base relocations (ASLR-capable and not stripped).
		 *
		 * \return Returns true if missing relocations are errors.
		 **/
		bool															ExpectsRelocations() const;

		/**
		 * Finds references to an RVA in the file-backed bytes of the image.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns up to MX_MAX_REFERENCES references.
		 **/
		std::vector<MX_REFERENCE>										FindReferences( uint32_t _ui32Rva ) const;

		/**
		 * Resolves a VA.
		 *
		 * \param _ui64Va The VA.
		 * \return Returns the target.
		 **/
		MX_TARGET														ResolveVa( uint64_t _ui64Va ) const;

		/**
		 * Resolves an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the target.
		 **/
		MX_TARGET														ResolveRva( uint64_t _ui64Rva ) const;

		/**
		 * Gets the symbol at an RVA from exports or loaded debugging symbols.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the symbol, or empty.
		 **/
		std::string														SymbolAt( uint32_t _ui32Rva ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or an empty string.
		 **/
		std::wstring													SectionName( size_t _sSection ) const;

		/**
		 * Determines whether a section is executable.
		 *
		 * \param _sSection The section.
		 * \return Returns true if the section holds code.
		 **/
		bool															SectionIsCode( size_t _sSection ) const;

		/**
		 * Determines whether a section is writable.
		 *
		 * \param _sSection The section.
		 * \return Returns true if the section is writable.
		 **/
		bool															SectionIsWritable( size_t _sSection ) const;

		/**
		 * Gets the name of a type.
		 *
		 * \param _ui32Type The type (MX_TYPE).
		 * \return Returns the name.
		 **/
		static std::wstring												TypeName( uint32_t _ui32Type );

		/**
		 * Gets the name of a callback status.
		 *
		 * \param _ui32Status The status (MX_CALLBACK_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												CallbackStatusName( uint32_t _ui32Status );

		/**
		 * Gets the name of a relocation status.
		 *
		 * \param _ui32Status The status (MX_RELOC_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												RelocStatusName( uint32_t _ui32Status );

		/**
		 * Gets the name of a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the name.
		 **/
		static std::wstring												CheckName( uint32_t _ui32Check );

		/**
		 * Describes an alignment encoding.
		 *
		 * \param _ui32Code The value of bits 23-20.
		 * \return Returns the alignment text.
		 **/
		static std::wstring												AlignmentText( uint32_t _ui32Code );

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
		/** The fields. */
		std::vector<MX_FIELD>											m_vFields;
		/** The callback array. */
		std::vector<MX_CALLBACK>										m_vCallbacks;
		/** The relocation cross-references. */
		std::vector<MX_RELOC_ROW>										m_vRelocs;
		/** The base relocations. */
		CPeRelocations													m_rRelocs;
		/** The checks. */
		MX_CHECK														m_cChecks[MX_C_TOTAL];
		/** The directory bytes. */
		std::vector<uint8_t>											m_vBytes;
		/** The template bytes. */
		std::vector<uint8_t>											m_vTemplate;
		/** Export names by RVA. */
		std::map<uint32_t, std::string>									m_mExports;
		/** The symbol of the index storage. */
		std::string														m_sIndexSymbol;
		/** The sections. */
		std::vector<MX_IMAGE_SECTION_HEADER>							m_vSections;
		/** True if the directory is set. */
		bool															m_bPresent = false;
		/** True for PE32+. */
		bool															m_bIs64 = false;
		/** True if the callback array ends with a null pointer. */
		bool															m_bTerminated = false;
		/** True if the callback traversal stopped at the limit. */
		bool															m_bCallbackLimit = false;
		/** True if the directory has a file offset. */
		bool															m_bDirFile = false;
		/** True if the index storage was read. */
		bool															m_bIndexRead = false;
		/** The on-disk index. */
		uint32_t														m_ui32IndexValue = 0;
		/** The directory RVA. */
		uint32_t														m_ui32DirRva = 0;
		/** The directory size. */
		uint32_t														m_ui32DirSize = 0;
		/** The file offset of the directory. */
		uint64_t														m_ui64DirOffset = 0;
		/** The section of the directory. */
		size_t															m_sDirSection = SIZE_MAX;
		/** The preferred image base. */
		uint64_t														m_ui64ImageBase = 0;
		/** The size of the image. */
		uint32_t														m_ui32SizeOfImage = 0;
		/** The template size. */
		uint64_t														m_ui64TemplateSize = 0;
		/** The file-backed template bytes. */
		uint64_t														m_ui64TemplateFile = 0;
		/** The machine. */
		uint16_t														m_ui16Machine = 0;


		// == Functions.
		/**
		 * Reads the fields.
		 **/
		void															ReadFields();

		/**
		 * Reads the template.
		 **/
		void															ReadTemplate();

		/**
		 * Reads the callback array.
		 **/
		void															ReadCallbacks();

		/**
		 * Builds the relocation cross-references.
		 **/
		void															CrossReference();

		/**
		 * Fills the checks.
		 **/
		void															Validate();

		/**
		 * Sets a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \param _ui32Result The result (MX_RESULT).
		 * \param _sCount The number of problems.
		 * \param _wsDetails The description.
		 **/
		void															SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails );

		/**
		 * Gets the value of a field.
		 *
		 * \param _ui32Field The field (MX_FIELD_ID).
		 * \return Returns the value, or 0 if the field was not read.
		 **/
		uint64_t														FieldValue( uint32_t _ui32Field ) const;
	};

}	// namespace mx
