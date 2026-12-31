#pragma once

#include "../MXMhsX.h"
#include "MXDisasmTypes.h"
#include "MXDisassemblerBase.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmAnalysis
	 * \brief Finds the code, functions, labels, and cross references of a snapshot of an address space by recursive traversal.
	 *
	 * Traversal starts at the entry points (reset/interrupt vectors, user-marked code and functions) and follows every branch, jump,
	 *	and call.  Bytes that are never reached stay undefined (shown as data).  The snapshot is kept so that the listing shows exactly
	 *	what was analyzed.  Jumps through tables (switch statements) are followed when the instruction set's helper recognizes them, and
	 *	calls to functions that never return (named in the input, or found to have no path to a return) are not followed past.
	 **/
	class CDisasmAnalysis {
	public :
		// == Enumerations.
		/** Per-byte flags. */
		enum MX_FLAGS : uint8_t {
			MX_F_READABLE													= (1U << 0),			/**< The byte could be read. */
			MX_F_CODE_START													= (1U << 1),			/**< The first byte of an instruction. */
			MX_F_CODE														= (1U << 2),			/**< A later byte of an instruction. */
			MX_F_DATA														= (1U << 3),			/**< Data (marked by the user, or a vector). */
			MX_F_LABEL														= (1U << 4),			/**< Something refers to the byte. */
			MX_F_FUNCTION													= (1U << 5),			/**< The start of a function. */
			MX_F_POINTER													= (1U << 6),			/**< The first byte of a code pointer (a vector or an import slot; MX_INPUT::ui8PointerBytes long). */
			MX_F_ENTRY														= (1U << 7),			/**< An entry point (a vector target). */
		};

		/** Kinds of cross references. */
		enum MX_XREF_KINDS : uint8_t {
			MX_XK_CALL,																				/**< A call (JSR). */
			MX_XK_JUMP,																				/**< A jump (JMP). */
			MX_XK_BRANCH,																			/**< A conditional branch. */
			MX_XK_READ,																				/**< A read of data. */
			MX_XK_WRITE,																			/**< A write of data. */
			MX_XK_READ_WRITE,																		/**< A read-modify-write of data. */
			MX_XK_POINTER,																			/**< A read of a pointer (JMP (ind), (zp,X), (zp),Y, CALL [mem]). */
			MX_XK_INDIRECT,																			/**< A jump through a pointer whose value is known. */
			MX_XK_VECTOR,																			/**< A vector. */
			MX_XK_OFFSET,																			/**< The address is used as a number (LEA, PUSH OFFSET). */
			MX_XK_CASE,																				/**< A case of a jump table (switch). */
			MX_XK_TAIL_CALL,																		/**< A jump to the start of another function (a tail call). */
			MX_XK_TOTAL																				/**< The number of kinds. */
		};

		/** User overrides. */
		enum MX_OVERRIDES : uint8_t {
			MX_O_NONE,																				/**< No override. */
			MX_O_CODE,																				/**< Start decoding here. */
			MX_O_DATA,																				/**< Never decode here. */
			MX_O_FUNCTION,																			/**< A function starts here. */
			MX_O_CODE_ALT,																			/**< Start decoding here in the alternate instruction set (ARM Thumb). */
			MX_O_FUNCTION_ALT,																		/**< A function in the alternate instruction set (ARM Thumb) starts here. */
		};

		/** Kinds of entry points. */
		enum MX_ENTRY_KINDS : uint8_t {
			MX_EK_RESET,																			/**< The reset vector. */
			MX_EK_NMI,																				/**< The NMI vector. */
			MX_EK_IRQ,																				/**< The IRQ/BRK vector. */
			MX_EK_OTHER,																			/**< Another entry point. */
			MX_EK_NONE														= 0xFF,					/**< Not an entry point. */
		};

		/** Kinds of thunks. */
		enum MX_THUNK_KINDS : uint8_t {
			MX_TK_NONE,																				/**< Not a thunk. */
			MX_TK_DIRECT,																			/**< A jump to an address. */
			MX_TK_POINTER,																			/**< A jump through a pointer (an import slot). */
		};

		/** Encodings of strings. */
		enum MX_STRING_ENCODINGS : uint8_t {
			MX_SE_ASCII,																			/**< 7-bit ASCII. */
			MX_SE_UTF8,																				/**< UTF-8 (with at least one multi-byte character). */
			MX_SE_UTF16,																			/**< Little-endian UTF-16. */
		};

		/** Where strings are searched for. */
		enum MX_STRING_SEARCH : uint8_t {
			MX_SS_NONE,																				/**< Strings are not searched for. */
			MX_SS_REFERENCED,																		/**< Only where something refers. */
			MX_SS_ALL,																				/**< Everywhere outside code (unreferenced strings must be longer). */
		};

		/** Special values. */
		enum MX_ANALYSIS_VALUES : uint32_t {
			MX_AV_NO_FUNCTION												= 0xFFFFFFFFU,			/**< No function. */
			MX_AV_MAX_SIZE													= 64 * 1024 * 1024,		/**< The largest space that is analyzed. */
			MX_AV_HISTORY													= 16,					/**< The instructions before an indirect jump given to CHelper::JumpTable(). */
			MX_AV_MAX_CASES													= 4096,					/**< The most entries of a jump table. */
			MX_AV_MAX_STRING												= 4096,					/**< The most bytes of a string. */
			MX_AV_PROMOTE_PASSES											= 4,					/**< The most times functions are rebuilt after shared tails become functions. */
		};


		// == Types.
		/** A cross reference. */
		struct MX_XREF {
			uint64_t														ui64From = 0;											/**< The address of the instruction (or vector) that refers. */
			uint64_t														ui64To = 0;												/**< The address referred to. */
			uint8_t															ui8Kind = MX_XK_READ;									/**< MX_XREF_KINDS. */
			uint8_t															ui8Size = 0;											/**< The size of the data accessed, in bytes (0 if unknown). */
			bool															bIndexed = false;										/**< True if the address is the base of an indexed access (a table). */
		};

		/** An entry point. */
		struct MX_ENTRY {
			uint64_t														ui64Address = 0;										/**< The address of the code. */
			uint64_t														ui64Vector = UINT64_MAX;								/**< The address of the vector that holds ui64Address, or UINT64_MAX. */
			uint8_t															ui8Kind = MX_EK_OTHER;									/**< MX_ENTRY_KINDS. */
			uint32_t														ui32Mode = 0;											/**< The MX_DIS_MODE the code runs in (MX_DM_THUMB for Thumb code). */
		};

		/** A function. */
		struct MX_FUNCTION {
			uint64_t														ui64Start = 0;											/**< The entry. */
			uint64_t														ui64End = 0;											/**< One past the last byte of its last instruction. */
			uint32_t														ui32Instructions = 0;									/**< The number of instructions. */
			uint32_t														ui32Callers = 0;										/**< The number of calls to the function. */
			uint64_t														ui64Thunk = 0;											/**< The target of a thunk (or the pointer it jumps through). */
			uint8_t															ui8Entry = MX_EK_NONE;									/**< MX_ENTRY_KINDS if the function is an entry point. */
			uint8_t															ui8Thunk = MX_TK_NONE;									/**< MX_THUNK_KINDS. */
			bool															bNoReturn = false;										/**< The function never returns. */
		};

		/** A string found in data. */
		struct MX_STRING {
			uint64_t														ui64Address = 0;										/**< The first byte. */
			uint32_t														ui32Bytes = 0;											/**< The size in bytes, including the terminator. */
			uint32_t														ui32Chars = 0;											/**< The number of characters, without the terminator. */
			uint8_t															ui8Encoding = MX_SE_ASCII;								/**< MX_STRING_ENCODINGS. */
		};

		/** A jump table (the targets of a switch). */
		struct MX_JUMP_TABLE {
			uint64_t														ui64Jump = 0;											/**< The address of the jump through the table. */
			uint64_t														ui64Table = 0;											/**< The address of the first entry. */
			uint64_t														ui64Base = 0;											/**< Added to each entry to make the target (0 for tables of addresses). */
			uint64_t														ui64IndexTable = 0;										/**< The address of a table of byte indices into the table, or 0. */
			uint32_t														ui32Count = 0;											/**< The number of entries (0 if unknown, in which case entries are read while they are valid). */
			uint32_t														ui32IndexCount = 0;										/**< The number of byte indices. */
			uint8_t															ui8EntryBytes = 4;										/**< The size of each entry, in bytes (1 to 8). */
			bool															bSigned = false;										/**< Entries are sign-extended. */
			bool															bCode = false;											/**< Each entry is an instruction that is jumped to (ARM ADD PC, PC, Rn, LSL #2 followed by branches), not an address. */
			bool															bKeepMode = false;										/**< The jump does not change the state, whatever bit 0 of an entry (Thumb MOV PC, Rn), so the entries run in the state of the jump. */
		};

		/**
		 * Class CHelper
		 * \brief Knowledge of an instruction set that the analysis uses: recognizing jump tables.
		 **/
		/** What is known of registers along one path, for CHelper::Track(). */
		struct MX_TRACK {
			uint64_t														ui64Values[64] = {};									/**< Register values, numbered by the helper. */
			uint64_t														ui64Known = 0;											/**< One bit per ui64Values[] value that is known. */
			uint64_t														ui64Global[4] = {};										/**< Values that hold for the whole program (such as a global pointer). */
			uint32_t														ui32GlobalKnown = 0;									/**< One bit per ui64Global[] value that is known. */
			uint32_t														ui32Pending = 0;										/**< Effects of a branch that happen after its delay slot, numbered by the helper. */
			uint32_t														ui32PendingRegister = 0;								/**< The register a pending effect writes. */
			uint64_t														ui64PendingValue = 0;									/**< The value a pending effect writes. */
		};

		class CHelper {
		public :
			virtual ~CHelper() {}


			// == Functions.
			/**
			 * Recognizes a jump through a table from the instructions that lead to it.
			 *
			 * \param _daAnalysis The analysis (for reading memory).
			 * \param _pdiHistory The instructions decoded before the jump in the same run (oldest first).
			 * \param _sHistory The number of instructions in _pdiHistory.
			 * \param _diJump The indirect jump.
			 * \param _jtTable Receives the table.
			 * \return Returns true if the jump is through a table.
			 **/
			virtual bool													JumpTable( const CDisasmAnalysis &_daAnalysis, const MX_DIS_INSTRUCTION * _pdiHistory, size_t _sHistory,
				const MX_DIS_INSTRUCTION &_diJump, MX_JUMP_TABLE &_jtTable ) const = 0;

			/**
			 * Starts following a new path (forgets what is known of registers, keeping values known for the whole program).
			 *
			 * \param _tTrack The state.
			 **/
			virtual void													Begin( MX_TRACK &_tTrack ) const {
				_tTrack.ui64Known = 0;
				_tTrack.ui32Pending = 0;
			}

			/**
			 * Follows an instruction along a path, filling in the addresses it uses when registers holding them are known (MIPS
			 *	LUI/ADDIU pairs, global-pointer accesses, and jumps through registers).
			 *
			 * \param _daAnalysis The analysis (for reading memory).
			 * \param _tTrack The state, updated.
			 * \param _diInstruction The instruction, to which addresses may be added (as implicit immediates, known memory addresses, and
			 *	destinations).
			 **/
			virtual void													Track( const CDisasmAnalysis &/*_daAnalysis*/, MX_TRACK &/*_tTrack*/, MX_DIS_INSTRUCTION &/*_diInstruction*/ ) const {}

			/**
			 * Converts a code address read from memory (a pointer, a table entry, or a value an interworking branch jumps to) to the
			 *	address and the state it runs in (ARM pointers with bit 0 set are Thumb code).
			 *
			 * \param _ui64Address The address, changed in place.
			 * \param _ui32Mode The MX_DIS_MODE of the code that jumps, changed in place to the mode of the target.
			 **/
			virtual void													CodeAddress( uint64_t &/*_ui64Address*/, uint32_t &/*_ui32Mode*/ ) const {}
		};

		/** What to analyze. */
		struct MX_INPUT {
			uint64_t														ui64Base = 0;											/**< The address of vBytes[0]. */
			std::vector<uint8_t>											vBytes;													/**< The snapshot. */
			std::vector<uint8_t>											vReadable;												/**< Nonzero for each byte of vBytes that could be read. */
			std::vector<MX_ENTRY>											vEntries;												/**< The entry points. */
			std::map<uint64_t, uint8_t>										mOverrides;												/**< MX_OVERRIDES by address. */
			std::vector<uint64_t>											vPointers;												/**< Addresses of code pointers that are data (import slots), which are not followed. */
			std::vector<uint64_t>											vNoReturn;												/**< Functions that never return, and pointers (import slots) to them. */
			const CHelper *													pHelper = nullptr;										/**< Knowledge of the instruction set, or nullptr. */
			std::vector<uint64_t>											vExecuted;												/**< Addresses known to have been executed (such as the program counter of a running CPU).  Every instruction from each of them up to the first change of flow is decoded whatever it is, but only where nothing else has been decoded. */
			uint64_t														ui64TrustFirst = 0;										/**< The first address whose pointers are trusted (ROM). */
			uint64_t														ui64TrustEnd = 0;										/**< One past the last address whose pointers are trusted. */
			std::vector<std::pair<uint64_t, uint64_t>>						vData;													/**< Ranges the user defined as data (first address, size), which are never decoded. */
			std::vector<uint64_t>											vNoFollow;												/**< Calls and jumps whose targets are not followed (they reach code in another bank). */
			uint32_t														ui32Accept = MX_DAC_ALL & ~(MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE);	/**< MX_DIS_ACCEPT of instructions followed. */
			uint8_t															ui8PointerBytes = 2;									/**< The size of a code pointer (vectors and pointers read by indirect jumps), in bytes (1 to 8). */
			uint8_t															ui8Strings = MX_SS_REFERENCED;							/**< MX_STRING_SEARCH. */
			uint8_t															ui8MinString = 4;										/**< The fewest characters of a referenced string (unreferenced strings need one more). */
		};

		/** Totals. */
		struct MX_STATS {
			uint64_t														ui64Readable = 0;										/**< Readable bytes. */
			uint64_t														ui64Code = 0;											/**< Bytes of instructions. */
			uint64_t														ui64Instructions = 0;									/**< Instructions. */
			uint64_t														ui64Conflicts = 0;										/**< Paths that ran into the middle of an instruction or into data. */
			uint64_t														ui64Tables = 0;											/**< Jump tables found. */
			uint64_t														ui64NoReturn = 0;										/**< Functions found never to return (besides those named in the input). */
			uint64_t														ui64Strings = 0;										/**< Strings found. */
			uint64_t														ui64Thunks = 0;											/**< Thunks found. */
			uint64_t														ui64TailCalls = 0;										/**< Tail calls found. */
		};


		// == Functions.
		/**
		 * Analyzes a snapshot.
		 *
		 * \param _dbDecoder The decoder of the instruction set.
		 * \param _iInput The snapshot, entry points, and overrides (moved into the analysis).
		 * \return Returns false if the snapshot is too large or memory ran out (the analysis is then empty).
		 **/
		bool																Analyze( const CDisassemblerBase &_dbDecoder, MX_INPUT &&_iInput );

		/**
		 * Forgets the snapshot and everything found in it.
		 **/
		void																Clear();

		/**
		 * Gets the size of a code pointer.
		 *
		 * \return Returns the size, in bytes.
		 **/
		uint32_t															PointerBytes() const { return m_iInput.ui8PointerBytes; }

		/**
		 * Reads a code pointer (little-endian, PointerBytes() long) from the snapshot.
		 *
		 * \param _ui64Address The address of the pointer.
		 * \param _ui64Value Receives the pointer.
		 * \return Returns true if every byte of the pointer could be read.
		 **/
		bool																ReadPointer( uint64_t _ui64Address, uint64_t &_ui64Value ) const;

		/**
		 * Gets the address of the first byte.
		 *
		 * \return Returns the address of the first byte.
		 **/
		uint64_t															Base() const { return m_iInput.ui64Base; }

		/**
		 * Gets the number of bytes.
		 *
		 * \return Returns the number of bytes in the snapshot.
		 **/
		uint64_t															Size() const { return m_iInput.vBytes.size(); }

		/**
		 * Gets the snapshot.
		 *
		 * \return Returns the bytes, starting at Base().
		 **/
		const std::vector<uint8_t> &										Snapshot() const { return m_iInput.vBytes; }

		/**
		 * Gets the MX_FLAGS of every byte of the snapshot.
		 *
		 * \return Returns the flags, starting at Base().
		 **/
		const std::vector<uint8_t> &										FlagBytes() const { return m_vFlags; }

		/**
		 * Determines whether an address is in the snapshot.
		 *
		 * \param _ui64Address The address.
		 * \return Returns true if the address is in the snapshot.
		 **/
		bool																Contains( uint64_t _ui64Address ) const { return _ui64Address >= Base() && _ui64Address - Base() < Size(); }

		/**
		 * Gets the flags of a byte.
		 *
		 * \param _ui64Address The address.
		 * \return Returns MX_FLAGS (0 outside of the snapshot).
		 **/
		uint8_t																Flags( uint64_t _ui64Address ) const { return Contains( _ui64Address ) ? m_vFlags[size_t( _ui64Address - Base() )] : uint8_t( 0 ); }

		/**
		 * Gets the state code at an address is decoded in (instruction sets with two, such as ARM and Thumb).
		 *
		 * \param _ui64Address The address.
		 * \return Returns MX_DM_THUMB for Thumb code, otherwise 0.
		 **/
		uint32_t															ModeAt( uint64_t _ui64Address ) const {
			if ( m_vAlternate.empty() || !Contains( _ui64Address ) ) { return 0; }
			const size_t sOff = size_t( _ui64Address - Base() );
			return (m_vAlternate[sOff>>6] >> (sOff & 63)) & 1 ? uint32_t( MX_DM_THUMB ) : uint32_t( 0 );
		}

		/**
		 * Determines whether the analysis keeps a state for each address (the instruction set has two).
		 *
		 * \return Returns true if ModeAt() can return MX_DM_THUMB.
		 **/
		inline bool															HasModes() const { return !m_vAlternate.empty(); }

		/**
		 * Reads bytes from the snapshot.
		 *
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of readable bytes copied from the start.
		 **/
		size_t																Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const;

		/**
		 * Decodes the instruction at an address of the snapshot.
		 *
		 * \param _dbDecoder The decoder.
		 * \param _ui64Address The address.
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		bool																Decode( const CDisassemblerBase &_dbDecoder, uint64_t _ui64Address, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Decodes the instruction at an address for following control flow through delay slots: a branch with delay slots is made to
		 *	continue to its slot, and the last instruction of the slot takes the branch's flow (its destinations, condition, and
		 *	fall-through), so walking instruction by instruction visits the slot as part of the branch.
		 *
		 * \param _dbDecoder The decoder.
		 * \param _ui64Address The address.
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \param _ui64FlowFrom Receives the address of the instruction whose flow _diInstruction has (the branch, for a delay slot).
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		bool																DecodeFlow( const CDisassemblerBase &_dbDecoder, uint64_t _ui64Address, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction,
			uint64_t &_ui64FlowFrom ) const;

		/**
		 * Gets the cross references to an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the range [first, second) of indices into Xrefs().
		 **/
		std::pair<size_t, size_t>											XrefsTo( uint64_t _ui64Address ) const;

		/**
		 * Gets the cross references from an instruction.
		 *
		 * \param _ui64Address The address of the instruction.
		 * \param _vXrefs Receives the cross references.
		 **/
		void																XrefsFrom( uint64_t _ui64Address, std::vector<MX_XREF> &_vXrefs ) const;

		/**
		 * Gets every cross reference, sorted by the address referred to.
		 *
		 * \return Returns the cross references.
		 **/
		const std::vector<MX_XREF> &										Xrefs() const { return m_vXrefs; }

		/**
		 * Gets the functions, sorted by address.
		 *
		 * \return Returns the functions.
		 **/
		const std::vector<MX_FUNCTION> &									Functions() const { return m_vFunctions; }

		/**
		 * Finds the function an address belongs to.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the function, or MX_AV_NO_FUNCTION.
		 **/
		uint32_t															FunctionAt( uint64_t _ui64Address ) const;

		/**
		 * Finds the function that starts at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the function, or MX_AV_NO_FUNCTION.
		 **/
		uint32_t															FunctionStartingAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the kind of entry point at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns an MX_ENTRY_KINDS value (MX_EK_NONE if the address is not an entry point).
		 **/
		uint8_t																EntryAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the kind of vector at an address.
		 *
		 * \param _ui64Address The address of the vector.
		 * \return Returns an MX_ENTRY_KINDS value (MX_EK_NONE if the address is not a vector).
		 **/
		uint8_t																VectorAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the size of the largest access to an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the size, in bytes (0 if no instruction accesses the address with a known size).
		 **/
		uint8_t																AccessSize( uint64_t _ui64Address ) const;

		/**
		 * Gets the entry points.
		 *
		 * \return Returns the entry points.
		 **/
		const std::vector<MX_ENTRY> &										Entries() const { return m_iInput.vEntries; }

		/**
		 * Gets the totals.
		 *
		 * \return Returns the totals.
		 **/
		const MX_STATS &													Stats() const { return m_sStats; }

		/**
		 * Gets the readable bytes from an address up to the end of the readable run.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the number of readable bytes starting at _ui64Address.
		 **/
		uint64_t															ReadableRun( uint64_t _ui64Address ) const;

		/**
		 * Gets the unreadable bytes from an address up to the next readable byte.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the number of unreadable bytes starting at _ui64Address.
		 **/
		uint64_t															UnreadableRun( uint64_t _ui64Address ) const;

		/**
		 * Determines whether two inputs would give the same analysis (every field is equal).
		 *
		 * \param _iA One input.
		 * \param _iB The other input.
		 * \return Returns true if the inputs are the same.
		 **/
		static bool															SameInput( const MX_INPUT &_iA, const MX_INPUT &_iB );

		/**
		 * Determines whether the snapshot equals another snapshot.
		 *
		 * \param _vBytes The bytes of the other snapshot.
		 * \param _vReadable The readability of the other snapshot.
		 * \return Returns true if they are the same.
		 **/
		bool																SameBytes( const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vReadable ) const {
			return _vBytes == m_iInput.vBytes && _vReadable == m_iInput.vReadable;
		}

		/**
		 * Replaces the bytes of the snapshot if none of the changes can change the analysis (no byte of an instruction and no
		 *	trusted pointer changed, and the same bytes are readable).
		 *
		 * \param _vBytes The new bytes.
		 * \param _vReadable The readability of the new bytes.
		 * \return Returns true if the bytes were replaced; false means the snapshot must be analyzed again.
		 **/
		bool																PatchBytes( const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vReadable );

		/**
		 * Replaces the bytes of the snapshot where one range changed and decodes the instructions in that range again, without
		 *	analyzing again: references made by the changed instructions are not updated.  Nothing changes, and false is returned, when
		 *	only a new analysis can be right: the new instructions reach past the end of the code, jump or call somewhere that is not
		 *	already an instruction, or cover the start of a function, a label, a pointer, a table, or a string.
		 *
		 * \param _dbDecoder The decoder.
		 * \param _vBytes The new bytes (the snapshot with the range changed).
		 * \param _vReadable The readability of the new bytes.
		 * \param _ui64Address The first address that changed.
		 * \param _ui64Size The number of bytes that changed.
		 * \return Returns true if the snapshot was updated.
		 **/
		bool																PatchCode( const CDisassemblerBase &_dbDecoder, const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vReadable,
			uint64_t _ui64Address, uint64_t _ui64Size );

		/**
		 * Determines whether a function, or a pointer to one, never returns.
		 *
		 * \param _ui64Address The address of the function or of the pointer.
		 * \return Returns true if calls to it never return.
		 **/
		bool																NoReturn( uint64_t _ui64Address ) const;

		/**
		 * Gets the jump tables, sorted by the address of the table.
		 *
		 * \return Returns the tables.
		 **/
		const std::vector<MX_JUMP_TABLE> &									JumpTables() const { return m_vTables; }

		/**
		 * Finds the jump table that holds an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the table, or nullptr.
		 **/
		const MX_JUMP_TABLE *												TableAt( uint64_t _ui64Address ) const;

		/**
		 * Finds the jump table used by a jump.
		 *
		 * \param _ui64Jump The address of the jump.
		 * \return Returns the table, or nullptr.
		 **/
		const MX_JUMP_TABLE *												TableOfJump( uint64_t _ui64Jump ) const;

		/**
		 * Reads an entry of a jump table and makes its target.
		 *
		 * \param _jtTable The table.
		 * \param _ui32Index The index of the entry.
		 * \param _ui64Target Receives the target.
		 * \return Returns true if the entry could be read.
		 **/
		bool																TableTarget( const MX_JUMP_TABLE &_jtTable, uint32_t _ui32Index, uint64_t &_ui64Target ) const;

		/**
		 * Gets the target of an entry of a jump table and the state it runs in.
		 *
		 * \param _jtTable The table.
		 * \param _ui32Index The index of the entry.
		 * \param _ui64Target Receives the target.
		 * \param _ui32Mode Receives the MX_DIS_MODE of the target (MX_DM_THUMB for Thumb code).
		 * \return Returns true if the entry could be read.
		 **/
		bool																TableTarget( const MX_JUMP_TABLE &_jtTable, uint32_t _ui32Index, uint64_t &_ui64Target, uint32_t &_ui32Mode ) const;

		/**
		 * Gets the size of a jump table, in bytes.
		 *
		 * \param _jtTable The table.
		 * \return Returns ui32Count * ui8EntryBytes.
		 **/
		static uint64_t														TableBytes( const MX_JUMP_TABLE &_jtTable ) { return uint64_t( _jtTable.ui32Count ) * _jtTable.ui8EntryBytes; }

		/**
		 * Gets the strings found, sorted by address.
		 *
		 * \return Returns the strings.
		 **/
		const std::vector<MX_STRING> &										Strings() const { return m_vStrings; }

		/**
		 * Gets the string that holds an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the string, or nullptr.
		 **/
		const MX_STRING *													StringAt( uint64_t _ui64Address ) const;

		/**
		 * Determines whether a jump is a tail call (a jump to the start of another function, or through an import slot).
		 *
		 * \param _ui64Address The address of the jump.
		 * \return Returns true if the jump is a tail call.
		 **/
		bool																TailCall( uint64_t _ui64Address ) const { return std::binary_search( m_vTailCalls.begin(), m_vTailCalls.end(), _ui64Address ); }

		/**
		 * Reads a string as text (control characters are written as C escapes).
		 *
		 * \param _sString The string.
		 * \param _sMaxChars The most characters returned (an ellipsis follows if the string is longer).
		 * \return Returns the text.
		 **/
		std::wstring														StringText( const MX_STRING &_sString, size_t _sMaxChars ) const;

		/**
		 * Examines bytes for a string.
		 *
		 * \param _ui64Address The first byte.
		 * \param _ui32MinChars The fewest characters.
		 * \param _bAligned True for a string nothing refers to: UTF-16 strings must start at an even address, and only Latin
		 *	characters are accepted (referenced strings may use one other script).
		 * \param _sString Receives the string.
		 * \return Returns true if a terminated string of at least _ui32MinChars characters starts at _ui64Address.
		 **/
		bool																ProbeString( uint64_t _ui64Address, uint32_t _ui32MinChars, bool _bAligned, MX_STRING &_sString ) const;


	protected :
		// == Types.
		/** A run of instructions that belong to one function. */
		struct MX_CHUNK {
			uint64_t														ui64Start = 0;											/**< The first address. */
			uint64_t														ui64End = 0;											/**< One past the last address. */
			uint32_t														ui32Function = MX_AV_NO_FUNCTION;						/**< The function. */
		};


		// == Members.
		/** The input. */
		MX_INPUT															m_iInput;
		/** The flags of each byte. */
		std::vector<uint8_t>												m_vFlags;
		/** One bit per byte that is decoded in the alternate state (Thumb); empty for instruction sets with one state. */
		std::vector<uint64_t>												m_vAlternate;
		/** The cross references, sorted by ui64To. */
		std::vector<MX_XREF>												m_vXrefs;
		/** The cross references, sorted by ui64From (indices into m_vXrefs). */
		std::vector<uint32_t>												m_vXrefsFrom;
		/** The functions, sorted by ui64Start. */
		std::vector<MX_FUNCTION>											m_vFunctions;
		/** The chunks, sorted by ui64Start. */
		std::vector<MX_CHUNK>												m_vChunks;
		/** The entry points that are not MX_EK_OTHER, sorted by address. */
		std::vector<MX_ENTRY>												m_vNamedEntries;
		/** The entry points that have vectors, sorted by the address of the vector. */
		std::vector<MX_ENTRY>												m_vVectors;
		/** The totals. */
		MX_STATS															m_sStats;
		/** Functions that never return and pointers to them, sorted. */
		std::vector<uint64_t>												m_vNoReturn;
		/** The jump tables, sorted by ui64Table. */
		std::vector<MX_JUMP_TABLE>											m_vTables;
		/** The addresses of the jumps through tables and the indices of their tables, sorted by address. */
		std::vector<std::pair<uint64_t, uint32_t>>							m_vTableJumps;
		/** The strings, sorted by address. */
		std::vector<MX_STRING>												m_vStrings;
		/** The addresses of tail calls, sorted. */
		std::vector<uint64_t>												m_vTailCalls;


		// == Functions.
		/**
		 * Determines whether a byte can be read.
		 *
		 * \param _ui64Address The address.
		 * \return Returns true if the byte is in the snapshot and readable.
		 **/
		inline bool															Readable( uint64_t _ui64Address ) const { return (Flags( _ui64Address ) & MX_F_READABLE) != 0; }

		/**
		 * Adds a flag to a byte (if it is in the snapshot).
		 *
		 * \param _ui64Address The address.
		 * \param _ui8Flag The flag.
		 **/
		inline void															AddFlag( uint64_t _ui64Address, uint8_t _ui8Flag ) { if ( Contains( _ui64Address ) ) { m_vFlags[size_t( _ui64Address - Base() )] |= _ui8Flag; } }

		/**
		 * Sets the state code at an address is decoded in (if the address is in the snapshot and the instruction set has two).
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Mode The MX_DIS_MODE (only MX_DM_THUMB matters).
		 **/
		inline void															SetMode( uint64_t _ui64Address, uint32_t _ui32Mode ) {
			if ( m_vAlternate.empty() || !Contains( _ui64Address ) ) { return; }
			const size_t sOff = size_t( _ui64Address - Base() );
			if ( _ui32Mode & MX_DM_THUMB ) { m_vAlternate[sOff>>6] |= 1ULL << (sOff & 63); }
			else { m_vAlternate[sOff>>6] &= ~(1ULL << (sOff & 63)); }
		}

		/**
		 * Follows code from the entry points.
		 *
		 * \param _dbDecoder The decoder.
		 **/
		void																Traverse( const CDisassemblerBase &_dbDecoder );

		/**
		 * Finds the instructions of each function.
		 *
		 * \param _dbDecoder The decoder.
		 **/
		void																BuildFunctions( const CDisassemblerBase &_dbDecoder );

		/**
		 * Finds the instructions of each function once, and gets the shared tails that should become functions.
		 *
		 * \param _dbDecoder The decoder.
		 * \param _vPromote Receives the addresses of code that is only jumped to, by more than one function.
		 **/
		void																BuildFunctionsOnce( const CDisassemblerBase &_dbDecoder, std::vector<uint64_t> &_vPromote );

		/**
		 * Marks thunks and tail calls.
		 *
		 * \param _dbDecoder The decoder.
		 **/
		void																FindThunks( const CDisassemblerBase &_dbDecoder );

		/**
		 * Finds strings in data.
		 **/
		void																FindStrings();

		/**
		 * Gets a character of a string candidate.
		 *
		 * \param _ui64Address The address.
		 * \param _bUtf16 True for UTF-16.
		 * \param _ui32Char Receives the character.
		 * \param _ui32Bytes Receives the number of bytes it takes.
		 * \return Returns false if the bytes cannot be part of a string (a terminator returns true with _ui32Char 0).
		 **/
		bool																StringChar( uint64_t _ui64Address, bool _bUtf16, uint32_t &_ui32Char, uint32_t &_ui32Bytes ) const;

		/**
		 * Forgets what traversal found, keeping the input and the readable bytes.
		 **/
		void																ResetFound();

		/**
		 * Finds functions that never return (no path from the start reaches a return) and adds them to m_vNoReturn.
		 *
		 * \param _dbDecoder The decoder.
		 * \return Returns true if a function was found that code was followed past a call to (so the analysis must be repeated).
		 **/
		bool																FindNoReturn( const CDisassemblerBase &_dbDecoder );

		/**
		 * Adds a jump table found by traversal: marks its bytes as data, adds its cross references, and gets its targets.
		 *
		 * \param _jtTable The table (ui32Count is set to the number of entries accepted).
		 * \param _vTargets Receives the targets.
		 * \return Returns true if the table has at least one entry.
		 **/
		bool																AddTable( MX_JUMP_TABLE &_jtTable, std::vector<uint64_t> &_vTargets );
	};

}	// namespace mx
