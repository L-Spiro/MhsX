#pragma once

#include "MXPeExceptions.h"
#include "MXPeStructs.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeLoadConfig
	 * \brief Parses and validates IMAGE_LOAD_CONFIG_DIRECTORY32/64, the tables it references, and the mitigations it declares.
	 *
	 * Description: Fields are described by a layout table (in 32-bit and 64-bit variants) and are reported as present, zero, absent, or not
	 *	applicable.  Bytes beyond the known layout are kept as unknown trailing data.  The engine has no user interface so that other parts of
	 *	MHS X can use the guard tables and mitigation facts.
	 **/
	class CPeLoadConfig {
	public :
		// == Enumerations.
		/** Field groups. */
		enum MX_GROUP : uint32_t {
			MX_G_GENERAL,												/**< General / Legacy. */
			MX_G_COOKIE,												/**< Cookie / SafeSEH. */
			MX_G_CFG,													/**< Control Flow Guard. */
			MX_G_CODE_INTEGRITY,										/**< Code Integrity. */
			MX_G_DYNAMIC_RF,											/**< Dynamic Relocations / RF. */
			MX_G_METADATA,												/**< CHPE / Other Metadata. */
			MX_G_EH_XFG,												/**< EH Continuation / XFG. */
			MX_G_OTHER,													/**< Other / Newer Fields. */
			MX_G_TOTAL
		};

		/** Field types. */
		enum MX_TYPE : uint32_t {
			MX_T_INTEGER,
			MX_T_COUNT,
			MX_T_SIZE,
			MX_T_BITFIELD,
			MX_T_VA,
			MX_T_RVA,
			MX_T_SECTION_OFFSET,
			MX_T_SECTION_INDEX,
			MX_T_TIMESTAMP,
			MX_T_RESERVED,
		};

		/** Field states. */
		enum MX_STATE : uint32_t {
			MX_FS_PRESENT,												/**< Present and nonzero. */
			MX_FS_ZERO,													/**< Present and zero. */
			MX_FS_NOT_PRESENT,											/**< Beyond the end of the structure. */
			MX_FS_NA,													/**< Not applicable to this image. */
			MX_FS_WARNING,												/**< Potentially inconsistent. */
			MX_FS_INVALID,												/**< Cannot be interpreted safely. */
		};

		/** The referenced tables. */
		enum MX_TABLE_ID : uint32_t {
			MX_TB_GFIDS,
			MX_TB_IAT,
			MX_TB_LONGJUMP,
			MX_TB_EHCONT,
			MX_TB_SAFESEH,
			MX_TB_TOTAL,
			MX_TB_NONE													= 0xFFFFFFFF,
		};

		/** Mitigation results. */
		enum MX_MITIGATION_STATUS : uint32_t {
			MX_MS_YES,													/**< Declared or present. */
			MX_MS_NO,													/**< Not declared. */
			MX_MS_PARTIAL,												/**< Inconsistent or incomplete. */
			MX_MS_NA,													/**< Not applicable. */
		};

		/** The validation checks. */
		enum MX_CHECKS : uint32_t {
			MX_C_DIRECTORY,
			MX_C_SIZES,
			MX_C_TRUNCATED,
			MX_C_POINTERS,
			MX_C_TABLE_SIZES,
			MX_C_TABLE_CONSISTENCY,
			MX_C_RESERVED,
			MX_C_GUARD_FLAGS,
			MX_C_SORTED,
			MX_C_CFG_TARGETS,
			MX_C_IAT_ENTRIES,
			MX_C_SAFESEH,
			MX_C_SLOT_SECTIONS,
			MX_C_HEADER,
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

		/** Guard flags. */
		enum MX_GUARD_FLAGS : uint32_t {
			MX_GF_CF_INSTRUMENTED										= 0x00000100,
			MX_GF_CFW_INSTRUMENTED										= 0x00000200,
			MX_GF_CF_FUNCTION_TABLE_PRESENT								= 0x00000400,
			MX_GF_SECURITY_COOKIE_UNUSED								= 0x00000800,
			MX_GF_PROTECT_DELAYLOAD_IAT									= 0x00001000,
			MX_GF_DELAYLOAD_IAT_IN_ITS_OWN_SECTION						= 0x00002000,
			MX_GF_CF_EXPORT_SUPPRESSION_INFO_PRESENT					= 0x00004000,
			MX_GF_CF_ENABLE_EXPORT_SUPPRESSION							= 0x00008000,
			MX_GF_CF_LONGJUMP_TABLE_PRESENT								= 0x00010000,
			MX_GF_RF_INSTRUMENTED										= 0x00020000,
			MX_GF_RF_ENABLE												= 0x00040000,
			MX_GF_RF_STRICT												= 0x00080000,
			MX_GF_RETPOLINE_PRESENT										= 0x00100000,
			MX_GF_EH_CONTINUATION_TABLE_PRESENT							= 0x00400000,
			MX_GF_XFG_ENABLED											= 0x00800000,
			MX_GF_CASTGUARD_PRESENT										= 0x01000000,
			MX_GF_MEMCPY_PRESENT										= 0x02000000,
			MX_GF_CF_FUNCTION_TABLE_SIZE_MASK							= 0xF0000000,
		};

		/** Limits. */
		static constexpr size_t											MX_MAX_TABLE_ENTRIES = 1000000;


		// == Types.
		/** The result of a check. */
		struct MX_CHECK {
			uint32_t													ui32Result = MX_R_NOT_APPLICABLE;			/**< The result (MX_RESULT). */
			size_t														sCount = 0;									/**< The number of problems. */
			std::wstring												wsDetails;									/**< A description. */
		};

		/** A resolved address. */
		struct MX_TARGET {
			bool														bValid = false;								/**< True if the address is inside the image. */
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			bool														bFile = false;								/**< True if the address has file bytes. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			size_t														sSection = SIZE_MAX;						/**< The section. */
			std::string													sSymbol;									/**< The symbol (export, import slot, or function range). */
		};

		/** A field. */
		struct MX_FIELD {
			std::wstring												wsName;										/**< The member name. */
			uint32_t													ui32Group = MX_G_GENERAL;					/**< The group (MX_GROUP). */
			uint32_t													ui32Type = MX_T_INTEGER;					/**< The type (MX_TYPE). */
			uint32_t													ui32Offset = 0;								/**< The offset in the structure. */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint32_t													ui32Available = 0;							/**< The bytes of the field inside the structure (less than ui32Size when truncated). */
			uint8_t														ui8Bytes[8] = {};							/**< The stored bytes. */
			uint64_t													ui64Value = 0;								/**< The stored value. */
			uint32_t													ui32State = MX_FS_NOT_PRESENT;				/**< The state (MX_STATE). */
			bool														bNested = false;							/**< True for members of CodeIntegrity. */
			bool														bSlot = false;								/**< True if the pointer refers to a function-pointer slot. */
			uint32_t													ui32Table = MX_TB_NONE;						/**< The referenced table (MX_TABLE_ID). */
			MX_TARGET													tTarget;									/**< The target of a VA or RVA field. */
			uint64_t													ui64SlotValue = 0;							/**< The VA stored in the slot (bSlot). */
			bool														bSlotRead = false;							/**< True if ui64SlotValue was read. */
			MX_TARGET													tSlotTarget;								/**< The target of the slot's VA. */
			std::wstring												wsDescription;								/**< What the field means. */
			std::wstring												wsInterpretation;							/**< What the stored value means. */
			std::vector<std::wstring>									vProblems;									/**< Problems with the field. */
		};

		/** A referenced-table entry. */
		struct MX_TABLE_ENTRY {
			uint32_t													ui32Index = 0;								/**< The index. */
			uint32_t													ui32EntryRva = 0;							/**< The RVA of the entry. */
			bool														bEntryFile = false;							/**< True if the entry has a file offset. */
			uint64_t													ui64EntryOffset = 0;						/**< The file offset of the entry. */
			MX_TARGET													tTarget;									/**< The target. */
			uint32_t													ui32TargetRva = 0;							/**< The stored target RVA. */
			std::vector<uint8_t>										vMetadata;									/**< The extra metadata bytes. */
			std::wstring												wsMetadata;									/**< The decoded metadata. */
			size_t														sImport = SIZE_MAX;							/**< The import function (address-taken IAT entries). */
			bool														bProblem = false;							/**< True if the entry failed validation. */
		};

		/** A referenced table. */
		struct MX_TABLE {
			uint32_t													ui32Id = MX_TB_NONE;						/**< The table (MX_TABLE_ID). */
			bool														bApplicable = true;							/**< False if the table does not apply to the architecture. */
			bool														bPresent = false;							/**< True if the pointer and count are nonzero. */
			uint64_t													ui64Va = 0;									/**< The table address as stored. */
			MX_TARGET													tTable;										/**< The resolved table address. */
			uint64_t													ui64Count = 0;								/**< The count as stored. */
			uint32_t													ui32Stride = 4;								/**< The entry size. */
			bool														bOverflow = false;							/**< True if Count * Stride overflows. */
			uint64_t													ui64TotalSize = 0;							/**< Count * Stride. */
			bool														bTruncated = false;							/**< True if not every entry could be read. */
			std::vector<MX_TABLE_ENTRY>									vEntries;									/**< The entries read. */
			size_t														sUnsorted = 0;								/**< Entries not in ascending order. */
			size_t														sDuplicates = 0;							/**< Duplicate targets. */
			size_t														sOutside = 0;								/**< Targets outside the image or not in code. */
			size_t														sUnrecognized = 0;							/**< IAT entries that match no import. */
		};

		/** A mitigation. */
		struct MX_MITIGATION {
			std::wstring												wsName;										/**< The mitigation. */
			uint32_t													ui32Status = MX_MS_NO;						/**< The result (MX_MITIGATION_STATUS). */
			std::wstring												wsResult;									/**< The result as text. */
			std::wstring												wsEvidence;									/**< The facts used. */
		};


		// == Functions.
		/**
		 * Reads and validates the load configuration directory.
		 *
		 * \param _poPe The PE file, which must remain valid while the object is used.
		 * \return Returns true if the directory exists.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Gets the fields.
		 *
		 * \return Returns every recognized field in structure order.
		 **/
		const std::vector<MX_FIELD> &									Fields() const { return m_vFields; }

		/**
		 * Gets a referenced table.
		 *
		 * \param _ui32Table The table (MX_TABLE_ID).
		 * \return Returns the table.
		 **/
		const MX_TABLE &												Table( uint32_t _ui32Table ) const { return m_tTables[_ui32Table < MX_TB_TOTAL ? _ui32Table : 0]; }

		/**
		 * Gets the mitigations.
		 *
		 * \return Returns the mitigations.
		 **/
		const std::vector<MX_MITIGATION> &								Mitigations() const { return m_vMitigations; }

		/**
		 * Gets a validation check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the check.
		 **/
		const MX_CHECK &												Check( uint32_t _ui32Check ) const { return m_cChecks[_ui32Check < MX_C_TOTAL ? _ui32Check : 0]; }

		/**
		 * Gets the structure bytes that could be read.
		 *
		 * \return Returns the bytes (up to the declared size).
		 **/
		const std::vector<uint8_t> &									Bytes() const { return m_vBytes; }

		/**
		 * Determines whether the directory exists.
		 *
		 * \return Returns true if the directory entry is declared and not empty.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Gets the directory RVA.
		 *
		 * \return Returns the RVA.
		 **/
		uint32_t														DirectoryRva() const { return m_ui32DirRva; }

		/**
		 * Gets the size in the data directory.
		 *
		 * \return Returns the size.
		 **/
		uint32_t														DirectorySize() const { return m_ui32DirSize; }

		/**
		 * Gets the Size member.
		 *
		 * \return Returns the declared size, or 0 if it could not be read.
		 **/
		uint32_t														DeclaredSize() const { return m_ui32Declared; }

		/**
		 * Gets the size of the structure as interpreted.
		 *
		 * \return Returns the number of bytes treated as part of the structure.
		 **/
		uint32_t														StructureSize() const { return m_ui32StructSize; }

		/**
		 * Gets the size of the layout PE Works knows.
		 *
		 * \return Returns the size of the known layout.
		 **/
		uint32_t														KnownSize() const { return m_ui32KnownSize; }

		/**
		 * Determines whether the directory has a file offset.
		 *
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the directory maps to the file.
		 **/
		bool															DirectoryOffset( uint64_t &_ui64Offset ) const { _ui64Offset = m_ui64DirOffset; return m_bDirFile; }

		/**
		 * Gets the section that holds the directory.
		 *
		 * \return Returns the section index, or SIZE_MAX.
		 **/
		size_t															DirectorySection() const { return m_sDirSection; }

		/**
		 * Determines whether the image is PE32+.
		 *
		 * \return Returns true for PE32+.
		 **/
		bool															Is64() const { return m_bIs64; }

		/**
		 * Determines whether SafeSEH applies (IA-32 images).
		 *
		 * \return Returns true for IA-32.
		 **/
		bool															IsX86() const { return m_ui16Machine == 0x014C; }

		/**
		 * Gets the machine.
		 *
		 * \return Returns the Machine field.
		 **/
		uint16_t														Machine() const { return m_ui16Machine; }

		/**
		 * Gets the preferred image base.
		 *
		 * \return Returns ImageBase.
		 **/
		uint64_t														ImageBase() const { return m_ui64ImageBase; }

		/**
		 * Gets GuardFlags.
		 *
		 * \return Returns GuardFlags, or 0 if it is not present.
		 **/
		uint32_t														GuardFlags() const { return m_ui32GuardFlags; }

		/**
		 * Gets the exception data used to name code targets.
		 *
		 * \return Returns the parsed exception directory.
		 **/
		const CPeExceptions &											Exceptions() const { return m_eExceptions; }

		/**
		 * Gets the entry size of the guard tables.
		 *
		 * \return Returns 4 plus the extra metadata bytes encoded in GuardFlags.
		 **/
		uint32_t														GuardStride() const { return 4 + (m_ui32GuardFlags >> 28); }

		/**
		 * Finds a field by name.
		 *
		 * \param _wsName The name.
		 * \return Returns the index, or SIZE_MAX.
		 **/
		size_t															FindField( const std::wstring &_wsName ) const;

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
		 * Gets the name of a group.
		 *
		 * \param _ui32Group The group (MX_GROUP).
		 * \return Returns the name.
		 **/
		static std::wstring												GroupName( uint32_t _ui32Group );

		/**
		 * Gets the name of a type.
		 *
		 * \param _ui32Type The type (MX_TYPE).
		 * \return Returns the name.
		 **/
		static std::wstring												TypeName( uint32_t _ui32Type );

		/**
		 * Gets the name of a state.
		 *
		 * \param _ui32State The state (MX_STATE).
		 * \return Returns the name.
		 **/
		static std::wstring												StateName( uint32_t _ui32State );

		/**
		 * Gets the name of a table.
		 *
		 * \param _ui32Table The table (MX_TABLE_ID).
		 * \return Returns the name.
		 **/
		static std::wstring												TableName( uint32_t _ui32Table );

		/**
		 * Gets the name of a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the name.
		 **/
		static std::wstring												CheckName( uint32_t _ui32Check );

		/**
		 * Gets the number of guard flags.
		 *
		 * \return Returns the number of recognized flags (excluding the stride mask).
		 **/
		static size_t													GuardFlagCount() { return 17; }

		/**
		 * Gets a guard flag.
		 *
		 * \param _sIndex The index (less than GuardFlagCount()).
		 * \param _wsName Receives the name without the IMAGE_GUARD_ prefix.
		 * \param _wsMeaning Receives the meaning.
		 * \return Returns the mask.
		 **/
		static uint32_t													GuardFlag( size_t _sIndex, std::wstring &_wsName, std::wstring &_wsMeaning );

		/**
		 * Describes the metadata byte of a guard-table entry.
		 *
		 * \param _ui8Flags The first metadata byte.
		 * \return Returns the flag names, or an empty string.
		 **/
		static std::wstring												GfidsFlagsText( uint8_t _ui8Flags );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The exception directory (to name code targets). */
		CPeExceptions													m_eExceptions;
		/** The fields. */
		std::vector<MX_FIELD>											m_vFields;
		/** The tables. */
		MX_TABLE														m_tTables[MX_TB_TOTAL];
		/** The mitigations. */
		std::vector<MX_MITIGATION>										m_vMitigations;
		/** The checks. */
		MX_CHECK														m_cChecks[MX_C_TOTAL];
		/** The structure bytes. */
		std::vector<uint8_t>											m_vBytes;
		/** Exported names by RVA. */
		std::map<uint32_t, std::string>									m_mSymbols;
		/** Import names by IAT slot RVA (with the index in ImportFunctions()). */
		std::map<uint64_t, std::pair<std::string, size_t>>				m_mImports;
		/** The sections. */
		std::vector<MX_IMAGE_SECTION_HEADER>							m_vSections;
		/** True if the directory exists. */
		bool															m_bPresent = false;
		/** True for PE32+. */
		bool															m_bIs64 = false;
		/** True if the directory has a file offset. */
		bool															m_bDirFile = false;
		/** The directory RVA. */
		uint32_t														m_ui32DirRva = 0;
		/** The directory size. */
		uint32_t														m_ui32DirSize = 0;
		/** The Size member. */
		uint32_t														m_ui32Declared = 0;
		/** The bytes treated as the structure. */
		uint32_t														m_ui32StructSize = 0;
		/** The size of the known layout. */
		uint32_t														m_ui32KnownSize = 0;
		/** The directory file offset. */
		uint64_t														m_ui64DirOffset = 0;
		/** The directory section. */
		size_t															m_sDirSection = SIZE_MAX;
		/** The machine. */
		uint16_t														m_ui16Machine = 0;
		/** ImageBase. */
		uint64_t														m_ui64ImageBase = 0;
		/** SizeOfImage. */
		uint32_t														m_ui32SizeOfImage = 0;
		/** GuardFlags. */
		uint32_t														m_ui32GuardFlags = 0;


		// == Functions.
		/**
		 * Builds the field layout for the image's format.
		 **/
		void															BuildLayout();

		/**
		 * Reads the field values and resolves pointers.
		 **/
		void															ReadFields();

		/**
		 * Reads a referenced table.
		 *
		 * \param _ui32Table The table (MX_TABLE_ID).
		 * \param _wsPointer The name of the pointer field.
		 * \param _wsCount The name of the count field.
		 **/
		void															ReadTable( uint32_t _ui32Table, const std::wstring &_wsPointer, const std::wstring &_wsCount );

		/**
		 * Builds the mitigation list.
		 **/
		void															BuildMitigations();

		/**
		 * Fills the checks.
		 **/
		void															Validate();

		/**
		 * Gets the value of a present field.
		 *
		 * \param _wsName The name.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the field is present.
		 **/
		bool															Value( const std::wstring &_wsName, uint64_t &_ui64Value ) const;

		/**
		 * Sets the result of a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \param _ui32Result The result (MX_RESULT).
		 * \param _sCount The number of problems.
		 * \param _wsDetails The description.
		 **/
		void															SetCheck( uint32_t _ui32Check, uint32_t _ui32Result, size_t _sCount, const std::wstring &_wsDetails );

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
	};

}	// namespace mx
