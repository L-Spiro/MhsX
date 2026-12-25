#pragma once

#include "MXPeStructs.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeRelocations
	 * \brief Parses, validates, and simulates the base relocations of a PE image without changing it.
	 *
	 * Description: The engine reads the base relocation directory, decodes each Type/Offset slot according to the machine, pairs compound
	 *	records, checks the structure and targets, and applies a relocation delta to a copy of every affected field.
	 **/
	class CPeRelocations {
	public :
		// == Enumerations.
		/** The relocation type numbers. */
		enum MX_TYPES : uint8_t {
			MX_RT_ABSOLUTE												= 0,
			MX_RT_HIGH													= 1,
			MX_RT_LOW													= 2,
			MX_RT_HIGHLOW												= 3,
			MX_RT_HIGHADJ												= 4,
			MX_RT_MACHINE_5												= 5,
			MX_RT_RESERVED												= 6,
			MX_RT_MACHINE_7												= 7,
			MX_RT_MACHINE_8												= 8,
			MX_RT_MACHINE_9												= 9,
			MX_RT_DIR64													= 10,
		};

		/** How a slot is applied. */
		enum MX_KIND : uint32_t {
			MX_K_SKIP,													/**< ABSOLUTE: nothing is changed. */
			MX_K_HIGH,													/**< The high 16 bits of a 32-bit value. */
			MX_K_LOW,													/**< The low 16 bits of a 32-bit value. */
			MX_K_HIGHLOW,												/**< A 32-bit value. */
			MX_K_HIGHADJ,												/**< The high 16 bits, adjusted with the low 16 bits from the next slot. */
			MX_K_DIR64,													/**< A 64-bit value. */
			MX_K_ARM_MOV32,												/**< An ARM MOVW/MOVT pair. */
			MX_K_THUMB_MOV32,											/**< A Thumb-2 MOVW/MOVT pair. */
			MX_K_UNSUPPORTED,											/**< A machine-specific or unknown type that is not simulated. */
		};

		/** The simulation result of an entry. */
		enum MX_STATUS : uint32_t {
			MX_S_ADJUSTED,												/**< The field changes. */
			MX_S_UNCHANGED,												/**< The field does not change (the delta is 0 or cancels out). */
			MX_S_SKIPPED,												/**< ABSOLUTE padding. */
			MX_S_UNSUPPORTED,											/**< The type is not simulated. */
			MX_S_INVALID,												/**< The entry cannot be applied. */
		};

		/** Problems of an entry (combined). */
		enum MX_PROBLEMS : uint32_t {
			MX_P_UNSUPPORTED											= 1 << 0,	/**< The type is not simulated. */
			MX_P_INAPPROPRIATE											= 1 << 1,	/**< The type is unusual for this image. */
			MX_P_MISSING_PARAMETER										= 1 << 2,	/**< A HIGHADJ slot has no parameter slot. */
			MX_P_TARGET_RANGE											= 1 << 3,	/**< The field extends beyond SizeOfImage. */
			MX_P_VIRTUAL_ONLY											= 1 << 4,	/**< The field is mapped but has no file bytes (zero-filled). */
			MX_P_INACCESSIBLE											= 1 << 5,	/**< The field is in the image but outside every section. */
			MX_P_DUPLICATE												= 1 << 6,	/**< Another slot patches the same field. */
			MX_P_OVERLAP												= 1 << 7,	/**< Another slot patches part of the same bytes. */
			MX_P_BAD_INSTRUCTION										= 1 << 8,	/**< The instruction pair is not MOVW/MOVT. */
			MX_P_WRAPPED												= 1 << 9,	/**< The simulated value wrapped around the field width. */
			MX_P_PAGE_OFFSET											= 1 << 10,	/**< The block's page is not 4 KiB aligned. */
		};

		/** The validation checks. */
		enum MX_CHECKS : uint32_t {
			MX_C_DIRECTORY_BOUNDS,
			MX_C_HEADER_BOUNDS,
			MX_C_BLOCK_SIZE,
			MX_C_BLOCK_ALIGNMENT,
			MX_C_PAGE_RVA,
			MX_C_SLOT_BOUNDS,
			MX_C_TYPE,
			MX_C_COMPOUND,
			MX_C_TARGET_RANGE,
			MX_C_FILE_BACKING,
			MX_C_DUPLICATES,
			MX_C_ARITHMETIC,
			MX_C_TOTAL
		};

		/** The results of checks. */
		enum MX_RESULT : uint32_t {
			MX_R_PASS,													/**< Passed. */
			MX_R_INFO,													/**< Passed with a note. */
			MX_R_WARNING,												/**< A problem that does not stop the loader. */
			MX_R_FAIL,													/**< A problem that makes entries unusable. */
			MX_R_NOT_APPLICABLE,										/**< Nothing to check. */
		};

		/** Limits. */
		static constexpr uint32_t										MX_MAX_DIRECTORY = 32 * 1024 * 1024;
		static constexpr size_t											MX_MAX_ENTRIES = 2000000;


		// == Types.
		/** The result of a check. */
		struct MX_CHECK {
			uint32_t													ui32Result = MX_R_NOT_APPLICABLE;			/**< The result (MX_RESULT). */
			size_t														sCount = 0;									/**< The number of problems found. */
			std::wstring												wsDetails;									/**< A description. */
		};

		/** A relocation block. */
		struct MX_BLOCK {
			uint32_t													ui32HeaderRva = 0;							/**< The RVA of IMAGE_BASE_RELOCATION. */
			bool														bHeaderFile = false;						/**< True if the header has a file offset. */
			uint64_t													ui64HeaderOffset = 0;						/**< The file offset of the header. */
			uint8_t														ui8Header[8] = {};							/**< The raw header. */
			uint32_t													ui32PageRva = 0;							/**< VirtualAddress. */
			uint32_t													ui32SizeOfBlock = 0;						/**< SizeOfBlock. */
			uint32_t													ui32SlotsDeclared = 0;						/**< The slots SizeOfBlock describes. */
			uint32_t													ui32SlotsRead = 0;							/**< The slots present in the directory. */
			size_t														sFirstEntry = 0;							/**< The first entry. */
			size_t														sEntryCount = 0;							/**< The number of entries (a HIGHADJ pair is one entry). */
			size_t														sActionable = 0;							/**< Entries that patch a field. */
			size_t														sAbsolute = 0;								/**< ABSOLUTE slots. */
			size_t														sSection = SIZE_MAX;						/**< The section that holds the target page. */
			bool														bAligned = true;							/**< True if the header is 32-bit aligned. */
			bool														bTruncated = false;							/**< True if SizeOfBlock extends beyond the directory. */
			bool														bOddSize = false;							/**< True if the slot array has a partial slot. */
			bool														bBadSize = false;							/**< True if SizeOfBlock is smaller than the header. */
			bool														bPageAligned = true;						/**< True if VirtualAddress is 4 KiB aligned. */
			bool														bPageInImage = true;						/**< True if the page starts inside SizeOfImage. */
			std::vector<std::pair<uint8_t, size_t>>						vTypeCounts;								/**< Slot counts by type (HIGHADJ parameters excluded). */
		};

		/** An entry (one slot, or two for HIGHADJ). */
		struct MX_ENTRY {
			size_t														sBlock = 0;									/**< The block. */
			uint32_t													ui32Slot = 0;								/**< The slot index within the block. */
			uint32_t													ui32GlobalSlot = 0;							/**< The slot index within the directory. */
			uint16_t													ui16Word = 0;								/**< The Type/Offset word. */
			uint16_t													ui16Parameter = 0;							/**< The parameter slot of HIGHADJ. */
			bool														bParameter = false;							/**< True if ui16Parameter is valid. */
			uint8_t														ui8Type = 0;								/**< The type (high 4 bits). */
			uint16_t													ui16Offset = 0;								/**< The page offset (low 12 bits). */
			uint32_t													ui32Kind = MX_K_SKIP;						/**< How the entry is applied (MX_KIND). */
			uint32_t													ui32RecordRva = 0;							/**< The RVA of the slot. */
			bool														bRecordFile = false;						/**< True if the slot has a file offset. */
			uint64_t													ui64RecordOffset = 0;						/**< The file offset of the slot. */
			uint32_t													ui32RecordBytes = 2;						/**< The bytes the record uses (4 for HIGHADJ). */
			uint64_t													ui64TargetRva = 0;							/**< The RVA of the field. */
			uint32_t													ui32Width = 0;								/**< The bytes patched. */
			bool														bTargetFile = false;						/**< True if every byte of the field is in the file. */
			uint64_t													ui64TargetOffset = 0;						/**< The file offset of the field. */
			size_t														sTargetSection = SIZE_MAX;					/**< The section that holds the field. */
			uint8_t														ui8Original[8] = {};						/**< The field before the simulation. */
			uint8_t														ui8Rebased[8] = {};							/**< The field after the simulation. */
			uint64_t													ui64Original = 0;							/**< The value before the simulation. */
			uint64_t													ui64Rebased = 0;							/**< The value after the simulation. */
			uint32_t													ui32Status = MX_S_SKIPPED;					/**< The simulation result (MX_STATUS). */
			uint32_t													ui32Problems = 0;							/**< Problems (MX_PROBLEMS). */
			bool														bPointer = false;							/**< True if the original value points into the image. */
			uint32_t													ui32PointerRva = 0;							/**< The RVA the original value points to. */
			size_t														sPointerSection = SIZE_MAX;					/**< The section the value points into. */
		};

		/** Simulation statistics. */
		struct MX_STATS {
			size_t														sChanged = 0;								/**< Values that change. */
			size_t														sUnchanged = 0;								/**< Values that stay the same. */
			size_t														sSkipped = 0;								/**< ABSOLUTE slots. */
			size_t														sUnsupported = 0;							/**< Unsupported types. */
			size_t														sInaccessible = 0;							/**< Targets outside the mapping or every section. */
			size_t														sConflicts = 0;								/**< Duplicate or overlapping fixups. */
			size_t														sInvalid = 0;								/**< Other entries that cannot be applied. */
			size_t														sWrapped = 0;								/**< Values that wrapped around. */

			/**
			 * Gets the number of errors.
			 *
			 * \return Returns the number of entries that cannot be simulated correctly.
			 **/
			size_t														Errors() const { return sUnsupported + sInaccessible + sConflicts + sInvalid; }
		};


		// == Functions.
		/**
		 * Reads and validates the base relocations of a PE file and simulates them at the preferred base.
		 *
		 * \param _poPe The PE file, which must remain valid while the object is used.
		 * \return Returns true if the directory exists (it may still have problems).
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Gets the blocks.
		 *
		 * \return Returns the blocks in directory order.
		 **/
		const std::vector<MX_BLOCK> &									Blocks() const { return m_vBlocks; }

		/**
		 * Gets the entries.
		 *
		 * \return Returns the entries in directory order.
		 **/
		const std::vector<MX_ENTRY> &									Entries() const { return m_vEntries; }

		/**
		 * Gets a validation check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the check.
		 **/
		const MX_CHECK &												Check( uint32_t _ui32Check ) const { return m_cChecks[_ui32Check < MX_C_TOTAL ? _ui32Check : 0]; }

		/**
		 * Determines whether the image has a base relocation directory.
		 *
		 * \return Returns true if the directory entry is declared and not empty.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Gets the RVA of the directory.
		 *
		 * \return Returns the RVA.
		 **/
		uint32_t														DirectoryRva() const { return m_ui32DirRva; }

		/**
		 * Gets the declared size of the directory.
		 *
		 * \return Returns the size.
		 **/
		uint32_t														DirectorySize() const { return m_ui32DirSize; }

		/**
		 * Gets the number of directory bytes that could be read.
		 *
		 * \return Returns the number of bytes.
		 **/
		uint32_t														DirectoryBytesRead() const { return m_ui32DirRead; }

		/**
		 * Gets the total number of Type/Offset slots.
		 *
		 * \return Returns the number of slots.
		 **/
		size_t															SlotCount() const { return m_sSlots; }

		/**
		 * Gets the number of entries that patch a field.
		 *
		 * \return Returns the number of entries.
		 **/
		size_t															ActionableCount() const { return m_sActionable; }

		/**
		 * Gets the number of ABSOLUTE slots.
		 *
		 * \return Returns the number of slots.
		 **/
		size_t															AbsoluteCount() const { return m_sAbsolute; }

		/**
		 * Determines whether entries were dropped because of MX_MAX_ENTRIES.
		 *
		 * \return Returns true if the list is incomplete.
		 **/
		bool															Limited() const { return m_bLimited; }

		/**
		 * Determines whether the image is PE32+.
		 *
		 * \return Returns true for PE32+.
		 **/
		bool															Is64() const { return m_bIs64; }

		/**
		 * Gets the machine.
		 *
		 * \return Returns the Machine field of the COFF header.
		 **/
		uint16_t														Machine() const { return m_ui16Machine; }

		/**
		 * Gets the preferred image base.
		 *
		 * \return Returns ImageBase from the optional header.
		 **/
		uint64_t														PreferredBase() const { return m_ui64Preferred; }

		/**
		 * Gets the simulated image base.
		 *
		 * \return Returns the base of the last successful simulation.
		 **/
		uint64_t														SimulatedBase() const { return m_ui64Simulated; }

		/**
		 * Gets the relocation delta of the last successful simulation.
		 *
		 * \return Returns SimulatedBase() - PreferredBase() (truncated to 32 bits for PE32).
		 **/
		uint64_t														Delta() const;

		/**
		 * Determines whether the relocation delta is negative.
		 *
		 * \return Returns true if the simulated base is below the preferred base.
		 **/
		bool															DeltaNegative() const { return m_ui64Simulated < m_ui64Preferred; }

		/**
		 * Gets the statistics of the last simulation.
		 *
		 * \return Returns the statistics.
		 **/
		const MX_STATS &												Stats() const { return m_sStats; }

		/**
		 * Gets SizeOfImage.
		 *
		 * \return Returns SizeOfImage.
		 **/
		uint32_t														SizeOfImage() const { return m_ui32SizeOfImage; }

		/**
		 * Determines whether the COFF header says the relocations were stripped.
		 *
		 * \return Returns true if IMAGE_FILE_RELOCS_STRIPPED is set.
		 **/
		bool															Stripped() const { return m_bStripped; }

		/**
		 * Determines whether the image opts in to ASLR.
		 *
		 * \return Returns true if IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE is set.
		 **/
		bool															DynamicBase() const { return m_bDynamicBase; }

		/**
		 * Checks a simulated image base.
		 *
		 * \param _ui64Base The base.
		 * \param _wsError Receives the reason the base is invalid.
		 * \return Returns true if the base is valid.
		 **/
		bool															ValidateBase( uint64_t _ui64Base, std::wstring &_wsError ) const;

		/**
		 * Simulates the relocations at a new image base.  An invalid base keeps the previous simulation.
		 *
		 * \param _ui64Base The base.
		 * \param _wsError Receives the reason the base is invalid.
		 * \return Returns true if the simulation was performed.
		 **/
		bool															Simulate( uint64_t _ui64Base, std::wstring &_wsError );

		/**
		 * Gets the types present, in ascending order.
		 *
		 * \return Returns the types.
		 **/
		std::vector<uint8_t>											TypesPresent() const;

		/**
		 * Gets the name of a type for the image's machine.
		 *
		 * \param _ui8Type The type.
		 * \return Returns the short name (such as DIR64).
		 **/
		std::wstring													TypeName( uint8_t _ui8Type ) const;

		/**
		 * Gets the constant of a type for the image's machine.
		 *
		 * \param _ui8Type The type.
		 * \return Returns the constant (such as IMAGE_REL_BASED_DIR64).
		 **/
		std::wstring													TypeConstant( uint8_t _ui8Type ) const;

		/**
		 * Gets how a type is applied for the image's machine.
		 *
		 * \param _ui8Type The type.
		 * \return Returns the kind (MX_KIND).
		 **/
		uint32_t														TypeKind( uint8_t _ui8Type ) const;

		/**
		 * Gets the bytes a kind patches.
		 *
		 * \param _ui32Kind The kind (MX_KIND).
		 * \return Returns the width, or 0 if unknown.
		 **/
		static uint32_t													KindWidth( uint32_t _ui32Kind );

		/**
		 * Determines whether the value of a kind can be a pointer.
		 *
		 * \param _ui32Kind The kind (MX_KIND).
		 * \return Returns true for kinds that hold a complete address.
		 **/
		static bool														KindIsAddress( uint32_t _ui32Kind );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui32Status The status (MX_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												StatusName( uint32_t _ui32Status );

		/**
		 * Gets the name of a check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the name.
		 **/
		static std::wstring												CheckName( uint32_t _ui32Check );

		/**
		 * Describes the problems of an entry.
		 *
		 * \param _ui32Problems The problems (MX_PROBLEMS).
		 * \return Returns one description per problem.
		 **/
		static std::vector<std::wstring>								ProblemTexts( uint32_t _ui32Problems );

		/**
		 * Finds the section that holds an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the index of the section, or SIZE_MAX.
		 **/
		size_t															SectionForRva( uint64_t _ui64Rva ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The index of the section (SIZE_MAX for none).
		 * \return Returns the name, "headers" for RVAs below SizeOfHeaders when _ui64Rva is given, or an empty string.
		 **/
		std::wstring													SectionName( size_t _sSection ) const;

		/**
		 * Determines whether a section is executable.
		 *
		 * \param _sSection The index of the section.
		 * \return Returns true if the section has IMAGE_SCN_MEM_EXECUTE or IMAGE_SCN_CNT_CODE.
		 **/
		bool															SectionIsCode( size_t _sSection ) const;

		/**
		 * Gets the sections.
		 *
		 * \return Returns the section headers.
		 **/
		const std::vector<MX_IMAGE_SECTION_HEADER> &					Sections() const { return m_vSections; }

		/**
		 * Gets the number of hex digits used for values of an entry.
		 *
		 * \param _eEntry The entry.
		 * \return Returns 4, 8, or 16.
		 **/
		static uint32_t													ValueDigits( const MX_ENTRY &_eEntry );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The blocks. */
		std::vector<MX_BLOCK>											m_vBlocks;
		/** The entries. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The checks. */
		MX_CHECK														m_cChecks[MX_C_TOTAL];
		/** The section headers. */
		std::vector<MX_IMAGE_SECTION_HEADER>							m_vSections;
		/** The statistics of the last simulation. */
		MX_STATS														m_sStats;
		/** The preferred image base. */
		uint64_t														m_ui64Preferred = 0;
		/** The simulated image base. */
		uint64_t														m_ui64Simulated = 0;
		/** The directory RVA. */
		uint32_t														m_ui32DirRva = 0;
		/** The declared directory size. */
		uint32_t														m_ui32DirSize = 0;
		/** The directory bytes read. */
		uint32_t														m_ui32DirRead = 0;
		/** SizeOfImage. */
		uint32_t														m_ui32SizeOfImage = 0;
		/** SizeOfHeaders. */
		uint32_t														m_ui32SizeOfHeaders = 0;
		/** The total slots. */
		size_t															m_sSlots = 0;
		/** The actionable entries. */
		size_t															m_sActionable = 0;
		/** The ABSOLUTE slots. */
		size_t															m_sAbsolute = 0;
		/** The machine. */
		uint16_t														m_ui16Machine = 0;
		/** True if the directory exists. */
		bool															m_bPresent = false;
		/** True for PE32+. */
		bool															m_bIs64 = false;
		/** True if entries were dropped. */
		bool															m_bLimited = false;
		/** True if IMAGE_FILE_RELOCS_STRIPPED is set. */
		bool															m_bStripped = false;
		/** True if IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE is set. */
		bool															m_bDynamicBase = false;


		// == Functions.
		/**
		 * Parses the directory into blocks and entries.
		 **/
		void															Parse();

		/**
		 * Resolves the target of every entry and reads the original bytes.
		 **/
		void															ResolveTargets();

		/**
		 * Flags duplicate and overlapping targets.
		 **/
		void															FindConflicts();

		/**
		 * Applies the current delta to every entry and fills m_sStats.
		 **/
		void															Apply();

		/**
		 * Applies the current delta to one entry.
		 *
		 * \param _eEntry The entry.
		 **/
		void															ApplyEntry( MX_ENTRY &_eEntry ) const;

		/**
		 * Fills the checks that depend on the simulation.
		 **/
		void															FinishChecks();

		/**
		 * Sets the result of a check, keeping the most severe result.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \param _ui32Result The result (MX_RESULT).
		 * \param _wsDetails The description (replaces the current one if the result is at least as severe).
		 **/
		void															Report( uint32_t _ui32Check, uint32_t _ui32Result, const std::wstring &_wsDetails );

		/**
		 * Reads a little-endian value.
		 *
		 * \param _pui8Data The bytes.
		 * \param _ui32Size The size (up to 8).
		 * \return Returns the value.
		 **/
		static uint64_t													ReadLe( const uint8_t * _pui8Data, uint32_t _ui32Size );

		/**
		 * Writes a little-endian value.
		 *
		 * \param _pui8Data The bytes.
		 * \param _ui32Size The size (up to 8).
		 * \param _ui64Value The value.
		 **/
		static void														WriteLe( uint8_t * _pui8Data, uint32_t _ui32Size, uint64_t _ui64Value );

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
