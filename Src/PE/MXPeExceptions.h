#pragma once

#include "MXPeStructs.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeExceptions
	 * \brief Parses and validates the exception directory (runtime-function entries and unwind information) of a PE image.
	 *
	 * Description: AMD64, ARM64, and ARM (Thumb-2) records are decoded, including unwind operations, epilog scopes, packed unwind data,
	 *	language-specific handlers, and chained unwind information.  The results are independent of any user interface so that other parts of
	 *	MHS X (such as a disassembler) can use the function boundaries and frame information.
	 **/
	class CPeExceptions {
	public :
		// == Enumerations.
		/** The architectures. */
		enum MX_ARCH : uint32_t {
			MX_A_AMD64,													/**< AMD64 (RUNTIME_FUNCTION and UNWIND_INFO). */
			MX_A_ARM64,													/**< ARM64 (packed or .xdata unwind information). */
			MX_A_ARM,													/**< ARM Thumb-2 (packed or .xdata unwind information). */
			MX_A_IA32,													/**< IA-32 (no table-based exception handling). */
			MX_A_OTHER,													/**< Another machine (no decoder). */
		};

		/** Entry status. */
		enum MX_STATUS : uint32_t {
			MX_S_OK,													/**< Passed validation. */
			MX_S_WARNING,												/**< Readable but suspicious. */
			MX_S_INVALID,												/**< Invalid or inconsistent. */
			MX_S_UNSUPPORTED,											/**< Not supported by the decoder. */
		};

		/** Unwind flags (AMD64 values; ARM records map their X bit to MX_UF_EHANDLER). */
		enum MX_UNWIND_FLAGS : uint8_t {
			MX_UF_EHANDLER												= 1,
			MX_UF_UHANDLER												= 2,
			MX_UF_CHAININFO												= 4,
		};

		/** Kinds of stack-layout items. */
		enum MX_STACK_KIND : uint32_t {
			MX_SK_ALLOCATION,											/**< Local stack allocation. */
			MX_SK_GPR,													/**< A saved general-purpose register. */
			MX_SK_SIMD,													/**< A saved SIMD register. */
			MX_SK_RETURN,												/**< The return address. */
			MX_SK_MACHINE_FRAME,										/**< A machine frame. */
			MX_SK_UNKNOWN,												/**< A region the unwind data does not describe. */
		};

		/** Kinds of raw-byte segments. */
		enum MX_SEGMENT_KIND : uint32_t {
			MX_SG_RECORD,												/**< A runtime-function field. */
			MX_SG_HEADER,												/**< The unwind-information header. */
			MX_SG_OPERATION,											/**< An unwind operation. */
			MX_SG_OPERAND,												/**< Additional operand slots. */
			MX_SG_PADDING,												/**< Alignment padding. */
			MX_SG_HANDLER,												/**< The handler RVA. */
			MX_SG_CHAIN,												/**< An embedded chained runtime-function record. */
			MX_SG_LSDA,													/**< Language-specific handler data. */
			MX_SG_EPILOG,												/**< An epilog scope. */
		};

		/** Language-specific data formats. */
		enum MX_LSDA_KIND : uint32_t {
			MX_LK_NONE,													/**< No handler. */
			MX_LK_UNKNOWN,												/**< Not recognized. */
			MX_LK_C_SCOPE_TABLE,										/**< __C_specific_handler scope table. */
			MX_LK_CXX_FH3,												/**< __CxxFrameHandler3 FuncInfo. */
			MX_LK_CXX_FH4,												/**< __CxxFrameHandler4 FuncInfo4. */
			MX_LK_GS,													/**< __GSHandlerCheck GS data. */
			MX_LK_GS_SEH,												/**< __GSHandlerCheck_SEH scope table and GS data. */
			MX_LK_GS_EH,												/**< __GSHandlerCheck_EH FuncInfo and GS data. */
		};

		/** Problems (combined). */
		enum MX_PROBLEMS : uint32_t {
			MX_P_TRUNCATED_RECORD										= 1 << 0,
			MX_P_BAD_RANGE												= 1 << 1,
			MX_P_UNSORTED												= 1 << 2,
			MX_P_OVERLAP												= 1 << 3,
			MX_P_BAD_UNWIND_ADDRESS										= 1 << 4,
			MX_P_VERSION												= 1 << 5,
			MX_P_FLAGS													= 1 << 6,
			MX_P_ALIGNMENT												= 1 << 7,
			MX_P_CODES_TRUNCATED										= 1 << 8,
			MX_P_OPCODE													= 1 << 9,
			MX_P_REGISTER												= 1 << 10,
			MX_P_HANDLER												= 1 << 11,
			MX_P_CHAIN_BROKEN											= 1 << 12,
			MX_P_CHAIN_CYCLE											= 1 << 13,
			MX_P_CHAIN_FRAME											= 1 << 14,
			MX_P_NOT_CODE												= 1 << 15,
			MX_P_PROLOG													= 1 << 16,
		};

		/** The validation checks. */
		enum MX_CHECKS : uint32_t {
			MX_C_DIRECTORY_BOUNDS,
			MX_C_TRUNCATED_RECORDS,
			MX_C_RECORD_SIZE,
			MX_C_SORTED,
			MX_C_ADDRESSES,
			MX_C_OVERLAP,
			MX_C_UNWIND_ADDRESS,
			MX_C_VERSION,
			MX_C_FLAGS,
			MX_C_ALIGNMENT,
			MX_C_CODES_TRUNCATED,
			MX_C_OPCODES,
			MX_C_REGISTERS,
			MX_C_HANDLERS,
			MX_C_CHAIN_REFERENCES,
			MX_C_CHAIN_CYCLES,
			MX_C_CHAIN_FRAMES,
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

		/** Limits. */
		static constexpr size_t											MX_MAX_ENTRIES = 1000000;
		static constexpr uint32_t										MX_MAX_CHAIN = 32;


		// == Types.
		/** The result of a check. */
		struct MX_CHECK {
			uint32_t													ui32Result = MX_R_NOT_APPLICABLE;			/**< The result (MX_RESULT). */
			size_t														sCount = 0;									/**< The number of problems. */
			std::wstring												wsDetails;									/**< A description. */
		};

		/** A decoded unwind operation. */
		struct MX_OPERATION {
			uint32_t													ui32Phase = 0;								/**< 0 for the prolog, otherwise the 1-based epilog scope. */
			uint32_t													ui32Index = 0;								/**< The slot (AMD64) or byte (ARM) index in the code array. */
			uint32_t													ui32Slots = 1;								/**< Slots (AMD64) or bytes (ARM) used. */
			uint32_t													ui32CodeOffset = 0;							/**< The prolog offset after the instruction (AMD64). */
			uint8_t														ui8Opcode = 0;								/**< The opcode (AMD64) or first byte (ARM). */
			uint8_t														ui8Info = 0;								/**< The operation info (AMD64). */
			bool														bValid = true;								/**< False for invalid or reserved opcodes. */
			std::wstring												wsName;										/**< The symbolic name (such as UWOP_PUSH_NONVOL or save_reg_x). */
			std::wstring												wsText;										/**< The interpretation. */
			std::wstring												wsBytes;									/**< The bytes (ARM). */
		};

		/** A stack-layout item (offsets are relative to the stack pointer at the end of the prolog). */
		struct MX_STACK_ITEM {
			uint32_t													ui32Offset = 0;								/**< The offset. */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint32_t													ui32Kind = MX_SK_UNKNOWN;					/**< The kind (MX_STACK_KIND). */
			std::wstring												wsLabel;									/**< The label. */
		};

		/** A raw-byte segment. */
		struct MX_SEGMENT {
			std::wstring												wsLabel;									/**< The label. */
			uint32_t													ui32Start = 0;								/**< The offset within the structure's bytes. */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint32_t													ui32Kind = MX_SG_RECORD;					/**< The kind (MX_SEGMENT_KIND). */
		};

		/** An epilog scope (ARM64 and ARM). */
		struct MX_EPILOG {
			uint32_t													ui32StartOffset = 0;						/**< The offset of the epilog from the start of the function. */
			uint32_t													ui32StartIndex = 0;							/**< The index of its first unwind code. */
			uint32_t													ui32Condition = 0xE;						/**< The condition (ARM). */
		};

		/** An unwind-information record (shared by every entry that refers to it). */
		struct MX_UNWIND {
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			bool														bFile = false;								/**< True if the record has a file offset. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			bool														bReadable = false;							/**< True if the header could be read. */
			std::vector<uint8_t>										vBytes;										/**< The bytes of the record (up to its known extent). */
			std::vector<MX_SEGMENT>										vSegments;									/**< The parts of vBytes. */
			uint8_t														ui8Version = 0;								/**< The version. */
			uint8_t														ui8Flags = 0;								/**< The flags (MX_UNWIND_FLAGS). */
			uint8_t														ui8SizeOfProlog = 0;						/**< SizeOfProlog (AMD64). */
			uint8_t														ui8CountOfCodes = 0;						/**< CountOfCodes (AMD64). */
			uint8_t														ui8FrameRegister = 0;						/**< FrameRegister (AMD64). */
			uint8_t														ui8FrameOffset = 0;							/**< FrameOffset (AMD64, scaled by 16). */
			uint32_t													ui32FunctionLength = 0;						/**< FunctionLength (ARM64 and ARM .xdata). */
			uint32_t													ui32CodeBytes = 0;							/**< The size of the code array in bytes (ARM64 and ARM). */
			uint32_t													ui32EpilogCount = 0;						/**< EpilogCount (ARM64 and ARM). */
			bool														bE = false;									/**< E: one packed epilog (ARM64 and ARM). */
			bool														bF = false;									/**< F: fragment without a prolog (ARM). */
			std::vector<MX_EPILOG>										vEpilogs;									/**< The epilog scopes. */
			std::vector<MX_OPERATION>									vOperations;								/**< The decoded operations. */
			size_t														sPrologOperations = 0;						/**< Operations in the prolog. */
			bool														bHandler = false;							/**< True if a language-specific handler follows. */
			uint32_t													ui32HandlerRva = 0;							/**< The handler. */
			uint32_t													ui32HandlerDataRva = 0;						/**< The handler data. */
			std::string													sHandlerName;								/**< The handler's name, if known. */
			uint32_t													ui32LsdaKind = MX_LK_NONE;					/**< The handler data format (MX_LSDA_KIND). */
			std::vector<std::pair<std::wstring, std::wstring>>			vLsda;										/**< The decoded handler data. */
			bool														bChain = false;								/**< True if a chained RUNTIME_FUNCTION follows. */
			uint32_t													ui32ChainRecordRva = 0;						/**< The RVA of the chained record. */
			uint32_t													ui32ChainBegin = 0;							/**< The chained BeginAddress. */
			uint32_t													ui32ChainEnd = 0;							/**< The chained EndAddress. */
			uint32_t													ui32ChainUnwind = 0;						/**< The chained UnwindData. */
			std::vector<MX_STACK_ITEM>									vStack;										/**< The stack layout after the prolog (AMD64). */
			uint32_t													ui32StackSize = 0;							/**< The stack pointer adjustment of the prolog, including the return address. */
			bool														bFramePointer = false;						/**< True if a frame pointer is established. */
			uint32_t													ui32FramePointerOffset = 0;					/**< The frame pointer as an offset from the stack pointer. */
			size_t														sReferences = 0;							/**< Entries that refer to this record. */
			uint32_t													ui32Problems = 0;							/**< Problems (MX_PROBLEMS). */
		};

		/** A runtime-function entry. */
		struct MX_ENTRY {
			uint32_t													ui32Index = 0;								/**< The index in the directory. */
			uint32_t													ui32RecordRva = 0;							/**< The RVA of the record. */
			bool														bRecordFile = false;						/**< True if the record has a file offset. */
			uint64_t													ui64RecordOffset = 0;						/**< The file offset of the record. */
			uint8_t														ui8Record[12] = {};							/**< The raw record. */
			uint32_t													ui32Begin = 0;								/**< The first RVA of the code range. */
			uint32_t													ui32End = 0;								/**< The exclusive end RVA. */
			uint32_t													ui32UnwindField = 0;						/**< The UnwindData field as stored. */
			uint32_t													ui32UnwindRva = 0;							/**< The unwind-information RVA (0 for packed data). */
			bool														bPacked = false;							/**< True for packed ARM64 or ARM unwind data. */
			uint32_t													ui32PackedFlag = 0;							/**< The Flag field of packed data (1 normal, 2 fragment). */
			bool														bIndirect = false;							/**< True if UnwindData points to another RUNTIME_FUNCTION (AMD64, low bit set). */
			size_t														sUnwind = SIZE_MAX;							/**< The unwind record (index in Unwinds()). */
			size_t														sSection = SIZE_MAX;						/**< The section that holds BeginAddress. */
			size_t														sPrimary = SIZE_MAX;						/**< The primary entry at the end of the chain. */
			size_t														sChainNext = SIZE_MAX;						/**< The entry the chained record refers to. */
			uint32_t													ui32ChainDepth = 0;							/**< The number of chained links to the primary entry. */
			uint8_t														ui8Flags = 0;								/**< The effective flags (MX_UNWIND_FLAGS). */
			std::string													sSymbol;									/**< The exported name of BeginAddress. */
			uint32_t													ui32Status = MX_S_OK;						/**< The status (MX_STATUS). */
			uint32_t													ui32Problems = 0;							/**< Problems (MX_PROBLEMS). */
			std::vector<std::pair<std::wstring, std::wstring>>			vPacked;									/**< Decoded packed fields. */
			std::vector<MX_OPERATION>									vDerived;									/**< The prolog (phase 0) and epilog (phase 1) implied by packed data, last instruction first. */
		};


		// == Functions.
		/**
		 * Reads and validates the exception directory.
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
		 * Gets the unwind records.
		 *
		 * \return Returns the distinct unwind records.
		 **/
		const std::vector<MX_UNWIND> &									Unwinds() const { return m_vUnwinds; }

		/**
		 * Gets a validation check.
		 *
		 * \param _ui32Check The check (MX_CHECKS).
		 * \return Returns the check.
		 **/
		const MX_CHECK &												Check( uint32_t _ui32Check ) const { return m_cChecks[_ui32Check < MX_C_TOTAL ? _ui32Check : 0]; }

		/**
		 * Gets the architecture.
		 *
		 * \return Returns the architecture (MX_ARCH).
		 **/
		uint32_t														Arch() const { return m_ui32Arch; }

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
		 * Gets the declared directory size.
		 *
		 * \return Returns the size.
		 **/
		uint32_t														DirectorySize() const { return m_ui32DirSize; }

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
		 * Gets the size of a runtime-function record.
		 *
		 * \return Returns 12 for AMD64, 8 for ARM64 and ARM, or 0.
		 **/
		uint32_t														RecordSize() const;

		/**
		 * Determines whether entries were dropped because of MX_MAX_ENTRIES.
		 *
		 * \return Returns true if the list is incomplete.
		 **/
		bool															Limited() const { return m_bLimited; }

		/**
		 * Gets the preferred image base.
		 *
		 * \return Returns ImageBase.
		 **/
		uint64_t														ImageBase() const { return m_ui64ImageBase; }

		/**
		 * Determines whether the image is PE32+.
		 *
		 * \return Returns true for PE32+.
		 **/
		bool															Is64() const { return m_bIs64; }

		/**
		 * Gets the name of the architecture.
		 *
		 * \return Returns the name (such as AMD64).
		 **/
		std::wstring													ArchName() const;

		/**
		 * Gets the name of the record format.
		 *
		 * \return Returns the name (such as RUNTIME_FUNCTION).
		 **/
		std::wstring													FormatName() const;

		/**
		 * Finds the entry whose range contains an RVA.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the index of the entry, or SIZE_MAX.
		 **/
		size_t															FindByRva( uint32_t _ui32Rva ) const;

		/**
		 * Finds the entry that begins at an RVA.
		 *
		 * \param _ui32Begin The RVA.
		 * \return Returns the index of the entry, or SIZE_MAX.
		 **/
		size_t															FindByBegin( uint32_t _ui32Begin ) const;

		/**
		 * Gets the entries that use an unwind record.
		 *
		 * \param _sUnwind The unwind record.
		 * \return Returns the entries.
		 **/
		std::vector<size_t>												EntriesForUnwind( size_t _sUnwind ) const;

		/**
		 * Finds the name of an RVA (exports).
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the name, or an empty string.
		 **/
		std::string														SymbolForRva( uint32_t _ui32Rva ) const;

		/**
		 * Finds the section that holds an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \return Returns the section index, or SIZE_MAX.
		 **/
		size_t															SectionForRva( uint64_t _ui64Rva ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section index.
		 * \return Returns the name, or an empty string.
		 **/
		std::wstring													SectionName( size_t _sSection ) const;

		/**
		 * Determines whether a section is executable.
		 *
		 * \param _sSection The section index.
		 * \return Returns true for code sections.
		 **/
		bool															SectionIsCode( size_t _sSection ) const;

		/**
		 * Gets the name of an AMD64 general-purpose register.
		 *
		 * \param _ui32Reg The register number (0-15).
		 * \return Returns the name.
		 **/
		static std::wstring												Amd64Register( uint32_t _ui32Reg );

		/**
		 * Gets the name of an AMD64 unwind opcode.
		 *
		 * \param _ui8Opcode The opcode.
		 * \param _ui8Version The unwind version.
		 * \return Returns the name.
		 **/
		static std::wstring												Amd64OpcodeName( uint8_t _ui8Opcode, uint8_t _ui8Version );

		/**
		 * Describes flags.
		 *
		 * \param _ui8Flags The flags (MX_UNWIND_FLAGS).
		 * \return Returns names separated by spaces, or an empty string.
		 **/
		std::wstring													FlagsText( uint8_t _ui8Flags ) const;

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
		 * Gets the name of a handler-data format.
		 *
		 * \param _ui32Kind The format (MX_LSDA_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												LsdaName( uint32_t _ui32Kind );

		/**
		 * Describes problems.
		 *
		 * \param _ui32Problems The problems (MX_PROBLEMS).
		 * \return Returns one description per problem.
		 **/
		static std::vector<std::wstring>								ProblemTexts( uint32_t _ui32Problems );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The entries. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The unwind records. */
		std::vector<MX_UNWIND>											m_vUnwinds;
		/** Unwind records by RVA. */
		std::map<uint32_t, size_t>										m_mUnwindByRva;
		/** Entries sorted by BeginAddress. */
		std::vector<size_t>												m_vByBegin;
		/** Exported names by RVA. */
		std::map<uint32_t, std::string>									m_mSymbols;
		/** The checks. */
		MX_CHECK														m_cChecks[MX_C_TOTAL];
		/** The sections. */
		std::vector<MX_IMAGE_SECTION_HEADER>							m_vSections;
		/** The architecture. */
		uint32_t														m_ui32Arch = MX_A_OTHER;
		/** The machine. */
		uint16_t														m_ui16Machine = 0;
		/** True if the directory exists. */
		bool															m_bPresent = false;
		/** True for PE32+. */
		bool															m_bIs64 = false;
		/** True if entries were dropped. */
		bool															m_bLimited = false;
		/** True if the directory has a file offset. */
		bool															m_bDirFile = false;
		/** The directory RVA. */
		uint32_t														m_ui32DirRva = 0;
		/** The directory size. */
		uint32_t														m_ui32DirSize = 0;
		/** The directory file offset. */
		uint64_t														m_ui64DirOffset = 0;
		/** The section of the directory. */
		size_t															m_sDirSection = SIZE_MAX;
		/** SizeOfImage. */
		uint32_t														m_ui32SizeOfImage = 0;
		/** ImageBase. */
		uint64_t														m_ui64ImageBase = 0;


		// == Functions.
		/**
		 * Reads bytes at an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _pvDst The destination.
		 * \param _ui32Size The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool															Read( uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Reads a 32-bit value at an RVA.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui32Value Receives the value.
		 * \return Returns true if the value was read.
		 **/
		bool															Read32( uint64_t _ui64Rva, uint32_t &_ui32Value ) const;

		/**
		 * Gets (or decodes) the unwind record at an RVA.
		 *
		 * \param _ui32Rva The RVA.
		 * \return Returns the index in m_vUnwinds.
		 **/
		size_t															UnwindAt( uint32_t _ui32Rva );

		/**
		 * Decodes an AMD64 UNWIND_INFO record.
		 *
		 * \param _uUnwind The record (ui32Rva is set).
		 **/
		void															DecodeAmd64( MX_UNWIND &_uUnwind ) const;

		/**
		 * Decodes ARM64 or ARM .xdata.
		 *
		 * \param _uUnwind The record (ui32Rva is set).
		 **/
		void															DecodeXdata( MX_UNWIND &_uUnwind ) const;

		/**
		 * Decodes ARM64 unwind codes.
		 *
		 * \param _pui8Codes The code bytes.
		 * \param _ui32Size The number of bytes.
		 * \param _ui32Start The first byte to decode.
		 * \param _ui32Phase The phase (0 for the prolog).
		 * \param _vOut Receives the operations (decoding stops at an end code).
		 * \return Returns true if every code was valid.
		 **/
		static bool														DecodeArm64Codes( const uint8_t * _pui8Codes, uint32_t _ui32Size, uint32_t _ui32Start, uint32_t _ui32Phase, std::vector<MX_OPERATION> &_vOut );

		/**
		 * Decodes ARM unwind codes.
		 *
		 * \param _pui8Codes The code bytes.
		 * \param _ui32Size The number of bytes.
		 * \param _ui32Start The first byte to decode.
		 * \param _ui32Phase The phase (0 for the prolog).
		 * \param _vOut Receives the operations (decoding stops at an end code).
		 * \return Returns true if every code was valid.
		 **/
		static bool														DecodeArmCodes( const uint8_t * _pui8Codes, uint32_t _ui32Size, uint32_t _ui32Start, uint32_t _ui32Phase, std::vector<MX_OPERATION> &_vOut );

		/**
		 * Decodes packed ARM64 or ARM unwind data into an entry.
		 *
		 * \param _eEntry The entry.
		 **/
		void															DecodePacked( MX_ENTRY &_eEntry ) const;

		/**
		 * Builds the AMD64 stack layout of a record.
		 *
		 * \param _uUnwind The record.
		 **/
		static void														BuildStack( MX_UNWIND &_uUnwind );

		/**
		 * Reads the handler of a record and decodes its data.
		 *
		 * \param _uUnwind The record.
		 * \param _ui32HandlerFieldRva The RVA of the handler field.
		 **/
		void															DecodeHandler( MX_UNWIND &_uUnwind, uint32_t _ui32HandlerFieldRva ) const;

		/**
		 * Finds the imported name a handler stub jumps to.
		 *
		 * \param _ui32Rva The handler RVA.
		 * \return Returns the name, or an empty string.
		 **/
		std::string														ThunkName( uint32_t _ui32Rva ) const;

		/**
		 * Resolves chains and fills the checks.
		 **/
		void															Validate();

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
		 * \param _i64Value The value.
		 * \return Returns the text.
		 **/
		static std::wstring												Dec( int64_t _i64Value );

		/**
		 * Converts ASCII text to a wide string.
		 *
		 * \param _sText The text.
		 * \return Returns the wide text.
		 **/
		static std::wstring												Widen( const std::string &_sText );
	};

}	// namespace mx
