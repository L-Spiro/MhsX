#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmAnalysis.h"
#include "MXDisasmArch.h"
#include "MXDisasmCallGraph.h"
#include "MXDisasmDataFlow.h"
#include "MXDisasmEnums.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmPatches.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmDocument
	 * \brief A disassembly: a source, the analysis of the space being viewed, the lines of the listing, and the user's names,
	 *	comments, and overrides.
	 *
	 * Names, comments, and overrides are kept by space, bank, and address, so they follow banked code as banks are switched.
	 **/
	class CDisasmDocument : public CDisasmSymbols {
	public :
		CDisasmDocument();
		virtual ~CDisasmDocument();


		// == Enumerations.
		/** Results of Patch(). */
		enum MX_PATCH_RESULTS : uint32_t {
			MX_PR_OK,																				/**< The bytes were changed. */
			MX_PR_NOT_PATCHABLE,																	/**< The bytes cannot be changed (they do not come from the file, or memory cannot be written). */
			MX_PR_WRITE_FAILED,																		/**< Writing stopped part of the way (what was written is recorded). */
			MX_PR_TOO_MANY,																			/**< The list of changes is full. */
			MX_PR_NOTHING,																			/**< The bytes were already the same. */
		};

		/** Kinds of lines. */
		enum MX_LINE_KINDS : uint8_t {
			MX_LK_GAP,																				/**< A run of unreadable addresses. */
			MX_LK_SEPARATOR,																		/**< The rule above a function. */
			MX_LK_LABEL,																			/**< A label. */
			MX_LK_CODE,																				/**< An instruction. */
			MX_LK_DATA,																				/**< Bytes. */
			MX_LK_POINTER,																			/**< A code pointer (a vector or an import slot). */
			MX_LK_FILL,																				/**< A run of one repeated byte. */
			MX_LK_TABLE,																			/**< An entry of a jump table. */
			MX_LK_DEFINED,																			/**< Defined data (MX_LINE::ui8Type is an MX_DATA_TYPES value). */
			MX_LK_STRING,																			/**< A string (MX_LINE::ui8Type is a CDisasmAnalysis::MX_STRING_ENCODINGS value). */
		};

		/** Types of defined data. */
		enum MX_DATA_TYPES : uint8_t {
			MX_DT_NONE,																				/**< Not defined. */
			MX_DT_BYTE,																				/**< Bytes. */
			MX_DT_WORD,																				/**< 16-bit words. */
			MX_DT_DWORD,																			/**< 32-bit words. */
			MX_DT_QWORD,																			/**< 64-bit words. */
			MX_DT_FLOAT,																			/**< Single-precision floats. */
			MX_DT_DOUBLE,																			/**< Double-precision floats. */
			MX_DT_POINTER,																			/**< Pointers (the size of a code pointer). */
			MX_DT_STRING,																			/**< A string of bytes (ASCII or UTF-8). */
			MX_DT_STRING16,																			/**< A little-endian UTF-16 string. */
			MX_DT_TOTAL,																			/**< The number of types. */
		};

		/** Ways to show an operand. */
		enum MX_OPERAND_KINDS : uint8_t {
			MX_OK_DEFAULT,																			/**< As the options say. */
			MX_OK_HEX,																				/**< Hexadecimal. */
			MX_OK_DECIMAL,																			/**< Decimal. */
			MX_OK_BINARY,																			/**< Binary. */
			MX_OK_OCTAL,																			/**< Octal. */
			MX_OK_CHAR,																				/**< A character constant. */
			MX_OK_OFFSET,																			/**< The name of the address it holds. */
			MX_OK_ENUM,																				/**< Members of an enumeration. */
		};

		/** Analysis options. */
		enum MX_OPTIONS : uint32_t {
			MX_O_UNDOCUMENTED												= (1U << 0),			/**< Follow undocumented opcodes. */
			MX_O_LOWERCASE													= (1U << 1),			/**< Lowercase mnemonics and registers. */
			MX_O_HARDWARE_NAMES												= (1U << 2),			/**< Name hardware registers. */
		};

		/** Results of refreshing a live source. */
		enum MX_REFRESH : uint32_t {
			MX_R_NONE,																				/**< Nothing changed. */
			MX_R_BYTES,																				/**< Only bytes that do not change the analysis changed. */
			MX_R_ANALYSIS,																			/**< The space was analyzed again (the lines may have changed). */
		};

		/** Limits. */
		enum MX_DOCUMENT_LIMITS : uint32_t {
			MX_DL_CPU_REGISTERS												= 48,					/**< The most registers MX_CPU holds. */
			MX_DL_FLOW_CACHE												= 1024,					/**< The most functions whose data flow is kept. */
			MX_DL_FLOW_EAGER												= 200000,				/**< The most instructions for which every function's data flow is found when analyzing (banked spaces). */
			MX_DL_STRING_CHARS												= 4096,					/**< The most characters of a defined string. */
			MX_DL_COMMENT_CHARS												= 60,					/**< The most characters of a string shown in a comment. */
			MX_DL_NAME_CHARS												= 24,					/**< The most characters of a string used in its name. */
			MX_DL_PATCH_REANALYZE											= 0x200000,				/**< The largest space analyzed again after each change of its bytes (larger ones decode only the changed instructions when they can). */
			MX_DL_LIVE_CACHE												= 8,					/**< The most analyses of live memory kept for reuse (one per mapping seen recently). */
			MX_DL_LIVE_CACHE_BYTES											= 0x40000,				/**< The largest live space whose analyses are kept for reuse. */
			MX_DL_BANK_FUNCTIONS											= 0x10000,				/**< The most functions remembered in banks of live memory. */
		};


		/** Kinds of names (MX_NAME::ui8Kind). */
		enum MX_NAME_KINDS : uint8_t {
			MX_NK_LABEL,																			/**< A name the user gave. */
			MX_NK_FUNCTION,																			/**< A function. */
			MX_NK_THUNK,																			/**< A function that only jumps to another. */
			MX_NK_ENTRY,																			/**< An entry point. */
			MX_NK_IMPORT,																			/**< An import slot. */
			MX_NK_DATA,																				/**< Data the source names. */
			MX_NK_STRING,																			/**< A string. */
			MX_NK_HARDWARE,																			/**< A hardware register. */
			MX_NK_TOTAL,																			/**< The number of kinds. */
		};

		/** What the bytes of a part of the overview are (see Overview()). */
		enum MX_OVERVIEW_CLASSES : uint8_t {
			MX_OC_UNREADABLE,																		/**< Bytes that could not be read. */
			MX_OC_UNEXPLORED,																		/**< Bytes nothing is known about. */
			MX_OC_DATA,																				/**< Data (defined, or referred to). */
			MX_OC_STRING,																			/**< Strings. */
			MX_OC_POINTER,																			/**< Code pointers (vectors and import slots). */
			MX_OC_CODE,																				/**< Instructions outside functions. */
			MX_OC_FUNCTION,																			/**< Instructions of functions. */
			MX_OC_TOTAL,																			/**< The number of classes. */
		};


		// == Types.
		/** A name in the space being viewed (see Names()). */
		struct MX_NAME {
			CSecureWString													swsName;												/**< The name. */
			uint64_t														ui64Address = 0;										/**< The address. */
			uint8_t															ui8Kind = MX_NK_LABEL;									/**< MX_NAME_KINDS. */
		};

		/** A line of the listing. */
		struct MX_LINE {
			uint64_t														ui64Address = 0;										/**< The first address. */
			uint64_t														ui64Size = 0;											/**< The number of addresses (0 for labels and separators). */
			uint8_t															ui8Kind = MX_LK_DATA;									/**< MX_LINE_KINDS. */
			uint8_t															ui8Type = 0;											/**< The data type or encoding of MX_LK_DEFINED and MX_LK_STRING lines. */
		};

		/** The text of a line. */
		struct MX_LINE_TEXT {
			std::wstring													wsAddress;												/**< The address. */
			std::wstring													wsBytes;												/**< The bytes. */
			std::wstring													wsMnemonic;												/**< The mnemonic (or directive, or label). */
			std::wstring													wsOperands;												/**< The operands. */
			std::vector<MX_DIS_TOKEN>										vTokens;												/**< The tokens of wsOperands. */
			std::wstring													wsComment;												/**< The comment. */
			std::wstring													wsStack;												/**< The stack height before an instruction (empty if unknown). */
			uint64_t														ui64Target = 0;											/**< The address the line refers to (if bTarget). */
			uint8_t															ui8Highlight = MX_DHL_PLAIN;							/**< MX_DIS_HIGHLIGHT of the mnemonic. */
			uint8_t															ui8Flow = MX_DFL_NONE;									/**< MX_DIS_FLOW of an instruction. */
			bool															bTarget = false;										/**< True if ui64Target is set. */
			bool															bUserComment = false;									/**< True if the comment was written by the user. */
			bool															bUndocumented = false;									/**< True for undocumented opcodes. */
		};

		/** A key for user data. */
		struct MX_KEY {
			uint32_t														ui32Space = 0;											/**< The source's number for the space. */
			uint32_t														ui32Bank = 0;											/**< The bank (CDisasmSource::MX_SV_NO_BANK if not banked). */
			uint64_t														ui64Address = 0;										/**< The address. */


			// == Operators.
			/**
			 * Compares keys.
			 *
			 * \param _kOther The other key.
			 * \return Returns true if this key sorts before _kOther.
			 **/
			bool															operator < ( const MX_KEY &_kOther ) const {
				if ( ui32Space != _kOther.ui32Space ) { return ui32Space < _kOther.ui32Space; }
				if ( ui32Bank != _kOther.ui32Bank ) { return ui32Bank < _kOther.ui32Bank; }
				return ui64Address < _kOther.ui64Address;
			}
		};

		/** Data the user defined. */
		struct MX_DATA_DEF {
			uint32_t														ui32Count = 1;											/**< The number of elements (characters, including the terminator, for strings). */
			uint8_t															ui8Type = MX_DT_BYTE;									/**< MX_DATA_TYPES. */
		};

		/** How the user chose to show an operand. */
		struct MX_OPERAND_FORMAT {
			CSecureWString													swsEnum;												/**< The enumeration (MX_OK_ENUM). */
			uint8_t															ui8Kind = MX_OK_DEFAULT;								/**< MX_OPERAND_KINDS. */
		};

		/** An analysis of live memory kept for reuse when the same bytes (the same mapping) come back. */
		struct MX_LIVE_ANALYSIS {
			CDisasmAnalysis::MX_INPUT										iInput;													/**< What was analyzed. */
			CDisasmAnalysis													daAnalysis;												/**< The analysis. */
		};

		/** A call or jump that reaches code in another bank (found by tracking the mapper). */
		struct MX_FAR_REF {
			uint64_t														ui64From = 0;											/**< The call or jump. */
			uint64_t														ui64To = 0;												/**< The target. */
			uint32_t														ui32Bank = 0;											/**< The bank mapped when it is reached. */
		};

		/** The registers of the CPU (for the Registers pane), in the order of CDisasmArch::Registers(). */
		struct MX_CPU {
			uint64_t														ui64Values[MX_DL_CPU_REGISTERS] = {};					/**< The values. */
			bool															bValid[MX_DL_CPU_REGISTERS] = {};						/**< True for the registers that were read. */
			uint32_t														ui32Count = 0;											/**< The number of registers. */
			uint32_t														ui32Pc = UINT32_MAX;									/**< The index of the program counter, or UINT32_MAX. */
			CDisasmSource::MX_INSTRUCTION									iInstruction;											/**< The instruction being executed (valid if bInstruction). */
			bool															bInstruction = false;									/**< True if the source told where the instruction being executed starts. */


			// == Functions.
			/**
			 * Gets the address of the instruction being executed: where it starts if the source knows it, otherwise PC (which can be in the
			 *	middle of an instruction).
			 *
			 * \param _ui64Address Receives the address.
			 * \param _bExact Receives true if the address is known to be the start of the instruction.
			 * \return Returns true if the address is known.
			 **/
			bool															CurrentInstruction( uint64_t &_ui64Address, bool &_bExact ) const {
				_bExact = false;
				if ( bInstruction && !(iInstruction.ui32Flags & CDisasmSource::MX_IF_RESET) ) {
					_ui64Address = iInstruction.ui64Address;
					_bExact = true;
					return true;
				}
				if ( ui32Pc >= ui32Count || ui32Pc >= MX_DL_CPU_REGISTERS || !bValid[ui32Pc] ) { return false; }
				_ui64Address = ui64Values[ui32Pc];
				return true;
			}
		};


		// == Functions.
		/**
		 * Sets the source (taking ownership) and analyzes its first code space.
		 *
		 * \param _upSource The source.
		 **/
		void																SetSource( std::unique_ptr<CDisasmSource> _upSource );

		/**
		 * Gets the source.
		 *
		 * \return Returns the source, or nullptr.
		 **/
		CDisasmSource *														Source() const { return m_upSource.get(); }

		/**
		 * Closes the source and forgets everything.
		 **/
		void																Close();

		/**
		 * Gets the space being viewed.
		 *
		 * \return Returns the index of the space.
		 **/
		size_t																SpaceIndex() const { return m_sSpace; }

		/**
		 * Gets the space being viewed.
		 *
		 * \return Returns the space.
		 **/
		const CDisasmSource::MX_SPACE &										Space() const { return m_sSpaceInfo; }

		/**
		 * Views another space.
		 *
		 * \param _sSpace The index of the space.
		 * \return Returns true if the space is valid.
		 **/
		bool																SetSpace( size_t _sSpace );

		/**
		 * Selects a bank of the space being viewed and analyzes again.
		 *
		 * \param _ui32Bank The bank.
		 * \return Returns true if the bank was selected.
		 **/
		bool																SetBank( uint32_t _ui32Bank );

		/**
		 * Reads the source again and analyzes the space being viewed.
		 **/
		void																Reanalyze();

		/**
		 * Reads a live source again and analyzes again if anything that matters changed.
		 *
		 * \return Returns an MX_REFRESH value.
		 **/
		uint32_t															RefreshLive();

		/**
		 * Gets the options.
		 *
		 * \return Returns MX_OPTIONS.
		 **/
		uint32_t															Options() const { return m_ui32Options; }

		/**
		 * Sets the options (and analyzes again if needed).
		 *
		 * \param _ui32Options MX_OPTIONS.
		 **/
		void																SetOptions( uint32_t _ui32Options );

		/**
		 * Gets the instruction set of the space being viewed (or, for a space that holds no code, of the source's code).
		 *
		 * \return Returns the architecture, or nullptr.
		 **/
		const CDisasmArch *													Arch() const { return m_upArch.get(); }

		/**
		 * Gets the analysis of the space being viewed.
		 *
		 * \return Returns the analysis.
		 **/
		const CDisasmAnalysis &												Analysis() const { return m_daAnalysis; }

		/**
		 * Determines whether the space being viewed holds code that can be decoded.
		 *
		 * \return Returns true if the space is code of a supported instruction set.
		 **/
		bool																IsCodeSpace() const { return m_bCode; }

		/**
		 * Gets the lines of the listing.
		 *
		 * \return Returns the lines.
		 **/
		const std::vector<MX_LINE> &										Lines() const { return m_vLines; }

		/**
		 * Gets a number that changes whenever the lines change.
		 *
		 * \return Returns the revision.
		 **/
		uint64_t															Revision() const { return m_ui64Revision; }

		/**
		 * Finds the line that shows an address (the instruction, data, or gap line, not a label).
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the line, or SIZE_MAX.
		 **/
		size_t																LineOf( uint64_t _ui64Address ) const;

		/**
		 * Finds the first line at an address (including the separator and label lines above it).
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the line, or SIZE_MAX.
		 **/
		size_t																FirstLineOf( uint64_t _ui64Address ) const;

		/**
		 * Gets the text of a line.
		 *
		 * \param _sLine The index of the line.
		 * \param _ltText Receives the text.
		 * \param _bFlow If false, nothing found by following the data flow of the function is shown (the height of the stack, targets
		 *	found by tracking registers, and bank changes), which is much faster when many lines are read.
		 * \return Returns false if _sLine is invalid.
		 **/
		bool																LineText( size_t _sLine, MX_LINE_TEXT &_ltText, bool _bFlow = true ) const;

		/**
		 * Decodes the instruction at an address (from the snapshot).
		 *
		 * \param _ui64Address The address.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if an instruction was decoded.
		 **/
		bool																Decode( uint64_t _ui64Address, MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Decodes the instruction at an address for following control flow (a delay slot takes the flow of its branch; see
		 *	CDisasmAnalysis::DecodeFlow()).
		 *
		 * \param _ui64Address The address.
		 * \param _diInstruction Receives the instruction.
		 * \param _ui64FlowFrom Receives the address of the instruction whose flow _diInstruction has.
		 * \return Returns true if an instruction was decoded.
		 **/
		bool																DecodeFlow( uint64_t _ui64Address, MX_DIS_INSTRUCTION &_diInstruction, uint64_t &_ui64FlowFrom ) const;

		/**
		 * Translates the instruction at an address into LS-code.
		 *
		 * \param _ui64Address The address.
		 * \param _tTranslation Receives the translation.
		 * \return Returns false if there is no instruction or the instruction set has no translation.
		 **/
		bool																Lift( uint64_t _ui64Address, CLsCode::MX_TRANSLATION &_tTranslation ) const;

		/**
		 * Formats an instruction.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dtText Receives the text.
		 * \return Returns true if the instruction was formatted.
		 **/
		bool																Format( const MX_DIS_INSTRUCTION &_diInstruction, MX_DIS_TEXT &_dtText ) const;

		/**
		 * Describes the form of an instruction (its addressing mode, or its operand and address sizes).
		 *
		 * \param _diInstruction The instruction.
		 * \return Returns the description.
		 **/
		CSecureWString														FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Gets the key of user data at an address of the space being viewed.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the key.
		 **/
		MX_KEY																KeyOf( uint64_t _ui64Address ) const;

		/**
		 * Gets the user's label at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the label, or an empty string.
		 **/
		CSecureWString														UserLabel( uint64_t _ui64Address ) const;

		/**
		 * Sets or removes (with an empty name) the user's label at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsName The name.
		 * \return Returns false if the name is not a valid label.
		 **/
		bool																SetUserLabel( uint64_t _ui64Address, const CSecureWString &_swsName );

		/**
		 * Gets the user's comment at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the comment, or an empty string.
		 **/
		CSecureWString														UserComment( uint64_t _ui64Address ) const;

		/**
		 * Sets or removes (with empty text) the user's comment at an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsText The comment.
		 **/
		void																SetUserComment( uint64_t _ui64Address, const CSecureWString &_swsText );

		/**
		 * Sets or removes (with CDisasmAnalysis::MX_O_NONE) an override at an address and analyzes again.
		 *
		 * \param _ui64Address The address.
		 * \param _ui8Override CDisasmAnalysis::MX_OVERRIDES.
		 **/
		void																SetOverride( uint64_t _ui64Address, uint8_t _ui8Override );

		/**
		 * Gets the override at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the CDisasmAnalysis::MX_OVERRIDES value (MX_O_NONE if there is none).
		 **/
		uint8_t																Override( uint64_t _ui64Address ) const;

		/**
		 * Makes sure an address is decoded as code (for example, the address the CPU is executing), without marking it as a
		 *	user override.  The space is analyzed again if the address was not code.
		 *
		 * \param _ui64Address The address.
		 * \param _bExecuted True if the address is known to be the start of an instruction the CPU executed (the instructions from it are
		 *	then decoded whatever they are), false if it is only a hint (such as a PC that may be in the middle of an instruction), which
		 *	is decoded only as far as ordinary instructions go.
		 * \return Returns true if the listing changed.
		 **/
		bool																EnsureCode( uint64_t _ui64Address, bool _bExecuted = true );

		/**
		 * Finds where the program starts: the entry point the source gives, the reset vector, or the first entry point or function.
		 *
		 * \param _ui64Address Receives the address.
		 * \return Returns true if an address was found.
		 **/
		bool																EntryPoint( uint64_t &_ui64Address ) const;

		/**
		 * Gets the user's labels of the space being viewed (and its banks).
		 *
		 * \param _vLabels Receives the addresses and names.
		 **/
		void																UserLabels( std::vector<std::pair<uint64_t, CSecureWString>> &_vLabels ) const;

		/**
		 * Gets the user's comments of the space being viewed (and its banks).
		 *
		 * \param _vComments Receives the addresses and comments, sorted by address.
		 **/
		void																UserComments( std::vector<std::pair<uint64_t, CSecureWString>> &_vComments ) const;

		/**
		 * Gets the user's data definitions of the space being viewed (and its banks).
		 *
		 * \param _vDefs Receives the addresses and definitions, sorted by address.
		 **/
		void																DataDefs( std::vector<std::pair<uint64_t, MX_DATA_DEF>> &_vDefs ) const;

		/**
		 * Gets the name of a function.
		 *
		 * \param _ui32Function The index of the function.
		 * \return Returns the name.
		 **/
		CSecureWString														FunctionName( uint32_t _ui32Function ) const;

		/**
		 * Gets the name of an entry point.
		 *
		 * \param _ui8Kind The CDisasmAnalysis::MX_ENTRY_KINDS value.
		 * \return Returns the name.
		 **/
		CSecureWString														EntryName( uint8_t _ui8Kind ) const;

		/**
		 * Gets the name the source gives an address (an export, an import, or the entry point).
		 *
		 * \param _ui64Address The address.
		 * \return Returns the name, or an empty string.
		 **/
		CSecureWString														SourceName( uint64_t _ui64Address ) const;

		/**
		 * Gets the name of a kind of cross reference.
		 *
		 * \param _ui8Kind The CDisasmAnalysis::MX_XREF_KINDS value.
		 * \return Returns the name.
		 **/
		CSecureWString														XrefKindName( uint8_t _ui8Kind ) const;

		/**
		 * Gets the name of an address (a symbol) or its address as text.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the text.
		 **/
		std::wstring														AddressName( uint64_t _ui64Address ) const;

		/**
		 * Gets an address as hexadecimal text, padded to the width of the space.
		 *
		 * \param _ui64Address The address.
		 * \param _bMarked If true, the number is marked the way the instruction set marks hexadecimal numbers ($1234, 1234h).
		 * \return Returns the text.
		 **/
		std::wstring														AddressText( uint64_t _ui64Address, bool _bMarked ) const;

		/**
		 * Gets the number of hexadecimal digits of addresses of the space being viewed.
		 *
		 * \return Returns 4, 6, 8, or 16.
		 **/
		uint32_t															AddressDigits() const;

		/**
		 * Converts text to an address: a symbol, or an expression of the expression evaluator in which numbers are hexadecimal ($1234,
		 *	0x1234, 1234h, and 1234 are all the same) and names are symbols and (when _pcCpu is given) registers, such as sub_8000+3,
		 *	PC-2, or u16[0xFFFC].
		 *
		 * \param _wsText The text.
		 * \param _ui64Address Receives the address.
		 * \param _pcCpu The registers to use for register names, or nullptr.
		 * \param _bAnySpace If true, the address can be outside the space being viewed (in another space of the source).
		 * \return Returns true if the text names an address of the space being viewed (or, with _bAnySpace, any address).
		 **/
		bool																ParseAddress( const std::wstring &_wsText, uint64_t &_ui64Address, const MX_CPU * _pcCpu = nullptr, bool _bAnySpace = false ) const;

		/**
		 * Finds the space that holds an address, preferring the space being viewed and then spaces that hold code.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the space, or SIZE_MAX.
		 **/
		size_t																SpaceOf( uint64_t _ui64Address ) const;

		/**
		 * Gets the value of a name used in an expression: a register of the CPU (any register of CDisasmArch::Registers(), in any case,
		 *	when _pcCpu is given and holds it) or a symbol of the space being viewed.
		 *
		 * \param _sName The name (UTF-8).
		 * \param _pcCpu The registers, or nullptr.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the name is known.
		 **/
		bool																ResolveIdentifier( const std::string &_sName, const MX_CPU * _pcCpu, uint64_t &_ui64Value ) const;

		/**
		 * Reads bytes of the space being viewed (from the snapshot that was analyzed).
		 *
		 * \param _ui64Address The address of the first byte.
		 * \param _pvDst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool																ReadMemory( uint64_t _ui64Address, void * _pvDst, size_t _sSize ) const;

		/**
		 * Reads the registers of the CPU of the space being viewed.
		 *
		 * \param _cCpu Receives the registers.
		 * \return Returns true if any register was read.
		 **/
		bool																ReadCpu( MX_CPU &_cCpu ) const;

		/**
		 * Gets the name of an address (implements CDisasmSymbols).
		 *
		 * \param _ui64Address The address.
		 * \param _swsName Receives the name.
		 * \param _i64Offset Receives the offset from the named address.
		 * \return Returns true if the address has a name.
		 **/
		virtual bool														AddressToSymbol( uint64_t _ui64Address, CSecureWString &_swsName, int64_t &_i64Offset ) const override;

		/**
		 * Gets the user's comment at an address (implements CDisasmSymbols).
		 *
		 * \param _ui64Address The address.
		 * \param _swsComment Receives the comment.
		 * \return Returns true if there is a comment.
		 **/
		virtual bool														AddressComment( uint64_t _ui64Address, CSecureWString &_swsComment ) const override;

		/**
		 * Gets the address of a name (implements CDisasmSymbols).
		 *
		 * \param _swsName The name.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the name is known.
		 **/
		virtual bool														SymbolToAddress( const CSecureWString &_swsName, uint64_t &_ui64Address ) const override;

		/**
		 * Appends hexadecimal digits.
		 *
		 * \param _wsDst The text to which to append.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 **/
		static void															AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Determines whether text is a valid label (a letter, _, ., or @ followed by letters, digits, _, ., or @).
		 *
		 * \param _wsName The text.
		 * \return Returns true if the text is a valid label.
		 **/
		static bool															ValidLabel( const std::wstring &_wsName );

		/**
		 * Gets the size of an element of defined data.
		 *
		 * \param _ui8Type The MX_DATA_TYPES value.
		 * \param _ui32PointerBytes The size of a pointer.
		 * \return Returns the size, in bytes (0 for MX_DT_NONE).
		 **/
		static uint32_t														DataTypeSize( uint8_t _ui8Type, uint32_t _ui32PointerBytes );

		/**
		 * Defines data (replacing definitions it overlaps) and analyzes again.
		 *
		 * \param _ui64Address The first address.
		 * \param _ui8Type The MX_DATA_TYPES value.
		 * \param _ui32Count The number of elements, or 0 for one element (or, for strings, up to and including the terminator).
		 * \return Returns true if the data was defined.
		 **/
		bool																SetDataDef( uint64_t _ui64Address, uint8_t _ui8Type, uint32_t _ui32Count );

		/**
		 * Removes the definition that holds an address and analyzes again.
		 *
		 * \param _ui64Address The address.
		 * \return Returns true if a definition was removed.
		 **/
		bool																RemoveDataDef( uint64_t _ui64Address );

		/**
		 * Gets the definition the user made that holds an address.
		 *
		 * \param _ui64Address The address.
		 * \param _ui64Start Receives the first address of the definition.
		 * \param _ddDef Receives the definition.
		 * \return Returns true if the address is in a definition.
		 **/
		bool																DataDefAt( uint64_t _ui64Address, uint64_t &_ui64Start, MX_DATA_DEF &_ddDef ) const;

		/**
		 * Gets the type of the data item that holds an address: the user's definition, a string found by the analysis, or the size the
		 *	code reads it with.
		 *
		 * \param _ui64Address The address.
		 * \param _ui64Start Receives the first address of the item.
		 * \param _ui32Count Receives the number of elements.
		 * \return Returns an MX_DATA_TYPES value (MX_DT_NONE if the address is not a data item).
		 **/
		uint8_t																DataTypeAt( uint64_t _ui64Address, uint64_t &_ui64Start, uint32_t &_ui32Count ) const;

		/**
		 * Sets how an operand is shown.
		 *
		 * \param _ui64Instruction The address of the instruction.
		 * \param _ui8Operand The index of the operand.
		 * \param _ui8Kind The MX_OPERAND_KINDS value.
		 * \param _swsEnum The enumeration (MX_OK_ENUM).
		 **/
		void																SetOperandFormat( uint64_t _ui64Instruction, uint8_t _ui8Operand, uint8_t _ui8Kind, const CSecureWString &_swsEnum = CSecureWString() );

		/**
		 * Gets how an operand is shown.
		 *
		 * \param _ui64Instruction The address of the instruction.
		 * \param _ui8Operand The index of the operand.
		 * \return Returns the format.
		 **/
		MX_OPERAND_FORMAT													OperandFormatAt( uint64_t _ui64Instruction, uint8_t _ui8Operand ) const;

		/**
		 * Finds the operand of an instruction whose display can be changed (the first immediate, else the first displacement).
		 *
		 * \param _ui64Instruction The address of the instruction.
		 * \param _ui8Operand Receives the index of the operand.
		 * \param _ui64Value Receives the value shown.
		 * \param _ui32Bits Receives the size of the value, in bits.
		 * \return Returns false if the instruction has no such operand.
		 **/
		bool																FormattableOperand( uint64_t _ui64Instruction, uint8_t &_ui8Operand, uint64_t &_ui64Value, uint32_t &_ui32Bits ) const;

		/**
		 * Gets the enumerations.
		 *
		 * \return Returns the enumerations.
		 **/
		const std::vector<CDisasmEnums::MX_ENUM> &							Enums() const { return m_vEnums; }

		/**
		 * Replaces the enumerations.
		 *
		 * \param _vEnums The enumerations.
		 **/
		void																SetEnums( std::vector<CDisasmEnums::MX_ENUM> &&_vEnums );

		/**
		 * Gets the data flow of a function (found when first asked for and kept until the analysis changes).
		 *
		 * \param _ui32Function The index of the function.
		 * \return Returns the results, or nullptr if the instruction set has no translation into LS-code.
		 **/
		const CDisasmDataFlow::MX_RESULT *									FunctionFlow( uint32_t _ui32Function ) const;

		/**
		 * Gets what the data flow knows before an instruction.
		 *
		 * \param _ui64Address The address of the instruction.
		 * \return Returns the step, or nullptr.
		 **/
		const CDisasmDataFlow::MX_STEP *									FlowAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the bank a state of the mapper selects.
		 *
		 * \param _bBank The state.
		 * \return Returns the bank, or CDisasmSource::MX_SV_NO_BANK if it is unknown.
		 **/
		uint32_t															FlowBank( const CDisasmDataFlow::MX_BANK &_bBank ) const;

		/**
		 * Gets the calls and jumps found to reach code in other banks.
		 *
		 * \return Returns them, sorted by the address of the call or jump.
		 **/
		const std::vector<MX_FAR_REF> &										FarRefs() const { return m_vFarRefs; }

		/**
		 * Finds a call or jump that reaches code in another bank.
		 *
		 * \param _ui64From The address of the call or jump.
		 * \return Returns the reference, or nullptr.
		 **/
		const MX_FAR_REF *													FarRef( uint64_t _ui64From ) const;

		/**
		 * Gets a stack height as text (the way the instruction set writes numbers, with a sign).
		 *
		 * \param _i64Stack The height.
		 * \return Returns the text.
		 **/
		std::wstring														StackText( int64_t _i64Stack ) const;

		/**
		 * Gets the bytes of arguments a function removes from the stack when it returns (from its returns).
		 *
		 * \param _ui64Function The address of the function.
		 * \param _ui32Purge Receives the bytes.
		 * \return Returns true if the address is a function of the analysis.
		 **/
		bool																FunctionPurge( uint64_t _ui64Function, uint32_t &_ui32Purge ) const;

		/**
		 * Finds the effect of a call on the mapper by running the function called with the values known at the call (twice, with the
		 *	unknown values filled differently; the effect is known only if both runs agree).
		 *
		 * \param _ui64Callee The function called.
		 * \param _vRegisters The registers at the call.
		 * \param _bBank The mapper, updated.
		 * \return Returns true if the effect is known.
		 **/
		bool																CallBankEffect( uint64_t _ui64Callee, const std::vector<CDisasmDataFlow::MX_VALUE> &_vRegisters, CDisasmDataFlow::MX_BANK &_bBank ) const;

		/**
		 * Reads memory that does not change while the program runs (ROM), as seen with a state of the mapper.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Size The size, in bytes (1 to 8).
		 * \param _bBank The mapper.
		 * \param _ui64Value Receives the little-endian value.
		 * \return Returns false if the memory may change, depends on an unknown bank, or cannot be read.
		 **/
		bool																ReadConstant( uint64_t _ui64Address, uint32_t _ui32Size, const CDisasmDataFlow::MX_BANK &_bBank, uint64_t &_ui64Value ) const;

		/**
		 * Determines whether the space being viewed has a mapper whose writes are modeled.
		 *
		 * \return Returns true if banks are tracked.
		 **/
		bool																TracksBanks() const { return m_bMapper; }

		/**
		 * Gets the names in the space being viewed: the user's labels, the names the source knows, entry points, thunks, strings, and
		 *	hardware registers, and optionally every function.  Automatic names made from addresses (loc_1234) are left out.
		 *
		 * \param _vNames Receives the names, sorted by address.
		 * \param _bAllFunctions If true, functions with automatic names (sub_1234) are included.
		 **/
		void																Names( std::vector<MX_NAME> &_vNames, bool _bAllFunctions ) const;

		/**
		 * Determines whether a name is the automatic name of an address (sub_1234, loc_1234, byte_1234, and so on).
		 *
		 * \param _swsName The name.
		 * \param _ui64Address The address.
		 * \return Returns true if the name is made from the address.
		 **/
		bool																AutomaticName( const CSecureWString &_swsName, uint64_t _ui64Address ) const;

		/**
		 * Summarizes the space being viewed for an overview: divides the bytes of the snapshot into parts and finds what most of the
		 *	bytes of each part are.
		 *
		 * \param _sParts The number of parts (at most 65,536).
		 * \param _vClasses Receives an MX_OVERVIEW_CLASSES value for each part.
		 * \param _ui64First Receives the first address summarized.
		 * \param _ui64Size Receives the number of addresses summarized.
		 **/
		void																Overview( size_t _sParts, std::vector<uint8_t> &_vClasses, uint64_t &_ui64First, uint64_t &_ui64Size ) const;

		/**
		 * Gets the overview class of one byte.
		 *
		 * \param _ui64Address The address.
		 * \return Returns an MX_OVERVIEW_CLASSES value.
		 **/
		uint8_t																OverviewClass( uint64_t _ui64Address ) const;

		/**
		 * Gets the text of the characters of a string as they are written between quotes.
		 *
		 * \param _ui64Address The first byte.
		 * \param _ui64Bytes The number of bytes (a terminator at the end is left out).
		 * \param _bUtf16 True for UTF-16.
		 * \param _sMaxChars The most characters (an ellipsis follows if there are more).
		 * \return Returns the text.
		 **/
		std::wstring														StringText( uint64_t _ui64Address, uint64_t _ui64Bytes, bool _bUtf16, size_t _sMaxChars ) const { return StringLiteral( _ui64Address, _ui64Bytes, _bUtf16, _sMaxChars ); }

		/**
		 * Gets who calls whom in the space being viewed (found again when the document changes).
		 *
		 * \return Returns the calls.
		 **/
		const CDisasmCallGraph &											Calls() const;

		/**
		 * Gets the changes made to the source's bytes.
		 *
		 * \return Returns the changes.
		 **/
		const CDisasmPatches &												Patches() const { return m_dpPatches; }

		/**
		 * Determines how the bytes of the space being viewed can be changed.
		 *
		 * \return Returns a CDisasmSource::MX_PATCH_TARGETS value.
		 **/
		uint8_t																PatchTarget() const { return m_upSource ? m_upSource->PatchTarget( m_sSpace ) : uint8_t( CDisasmSource::MX_PT_NONE ); }

		/**
		 * Determines whether every byte of a range can be changed.
		 *
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if Patch() can change the range.
		 **/
		bool																CanPatch( uint64_t _ui64Address, size_t _sSize ) const;

		/**
		 * Changes bytes of the space being viewed (in the source's copy of the file, or in live memory), records the change, and
		 *	analyzes again.
		 *
		 * \param _ui64Address The first address.
		 * \param _vBytes The new bytes.
		 * \param _swsText What was written (the instructions), for the list of changes.
		 * \return Returns an MX_PATCH_RESULTS value.
		 **/
		uint32_t															Patch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText );

		/**
		 * Puts back the bytes a change replaced.
		 *
		 * \param _ui32Id The ID of the change.
		 * \return Returns true if the bytes were put back.
		 **/
		bool																RevertPatch( uint32_t _ui32Id );

		/**
		 * Puts back the bytes of every change.
		 *
		 * \return Returns the number of changes undone.
		 **/
		size_t																RevertAllPatches();

		/**
		 * Determines whether any byte of a range of the space being viewed is changed.
		 *
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a byte is changed.
		 **/
		bool																Patched( uint64_t _ui64Address, size_t _sSize ) const;

		/**
		 * Gets where a change is seen in the space being viewed.
		 *
		 * \param _pPatch The change.
		 * \param _ui64Address Receives the address of its first byte.
		 * \return Returns true if the change is in the space being viewed.
		 **/
		bool																PatchAddress( const CDisasmPatches::MX_PATCH &_pPatch, uint64_t &_ui64Address ) const;

		/**
		 * Determines whether the loader changes any byte of a range of the space being viewed (base relocations).
		 *
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a relocation touches the range.
		 **/
		bool																Relocated( uint64_t _ui64Address, size_t _sSize ) const { return m_upSource && m_upSource->Relocated( m_sSpace, _ui64Address, _sSize ); }

		/**
		 * Assembles one instruction at an address of the space being viewed.  Names in the document can be used, and the encoding
		 *	already at the address is preferred when it is one of the results.
		 *
		 * \param _wsText The instruction.
		 * \param _ui64Address The address.
		 * \param _vModels Receives the encodings, the preferred one first.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if at least one encoding was made.
		 **/
		bool																Assemble( const std::wstring &_wsText, uint64_t _ui64Address, std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Gets instructions that do nothing, to fill a space.
		 *
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \param _vBytes Receives the bytes.
		 * \return Returns true if the instruction set can fill the space exactly.
		 **/
		bool																Filler( uint64_t _ui64Address, size_t _sSize, std::vector<uint8_t> &_vBytes ) const;

		/**
		 * Determines whether the instruction set of the space being viewed has an assembler.
		 *
		 * \return Returns true if Assemble() can work.
		 **/
		bool																CanAssemble() const { return m_upArch && m_upArch->Assembler() && m_bCode; }

		/**
		 * Gets the file with every change, ready to save.  The checksum of a PE file that has one is recomputed.
		 *
		 * \param _vFile Receives the file.
		 * \param _bChecksum Receives true if a checksum was recomputed.
		 * \return Returns false if the source has no file.
		 **/
		bool																PatchedFile( std::vector<uint8_t> &_vFile, bool &_bChecksum ) const;

		/**
		 * Determines whether the file has changes that have not been saved.
		 *
		 * \return Returns true if changes to the file have not been saved.
		 **/
		bool																UnsavedPatches() const { return !m_bPatchesSaved && m_dpPatches.Count( CDisasmSource::MX_PT_FILE ) != 0; }

		/**
		 * Determines whether bytes were changed without analyzing again (large spaces), so references can be out of date until
		 *	Reanalyze() is called.
		 *
		 * \return Returns true if the analysis is out of date.
		 **/
		bool																AnalysisStale() const { return m_bAnalysisStale; }

		/**
		 * Records that the changes to the file were saved (or that they need saving again).
		 *
		 * \param _bSaved True if they were saved.
		 **/
		void																SetPatchesSaved( bool _bSaved ) { m_bPatchesSaved = _bSaved; }

		/**
		 * Writes the changes to the file as an IPS patch.
		 *
		 * \param _vIps Receives the patch.
		 * \return Returns false if there are no changes to the file or a change lies past 16 MiB.
		 **/
		bool																ExportIps( std::vector<uint8_t> &_vIps ) const;

		/**
		 * Writes the changes in the space being viewed as an x64dbg .1337 patch (x86 only).
		 *
		 * \param _swsText Receives the patch.
		 * \return Returns the number of bytes in the patch.
		 **/
		size_t																Export1337( CSecureWString &_swsText ) const;

		/**
		 * Applies an IPS patch to the file and records each record as a change.
		 *
		 * \param _vIps The patch.
		 * \param _sApplied Receives the number of records applied.
		 * \param _sSkipped Receives the number of records past the end of the file.
		 * \return Returns false if the patch is not valid or the source has no file.
		 **/
		bool																ImportIps( const std::vector<uint8_t> &_vIps, size_t &_sApplied, size_t &_sSkipped );

		/**
		 * Applies an x64dbg .1337 patch to the space being viewed.  Bytes whose old value does not match are left alone.
		 *
		 * \param _swsText The patch.
		 * \param _sApplied Receives the number of bytes changed.
		 * \param _sMismatched Receives the number of bytes whose old value did not match (or that could not be changed).
		 * \return Returns false if the patch is not valid.
		 **/
		bool																Import1337( const CSecureWString &_swsText, size_t &_sApplied, size_t &_sMismatched );

		/**
		 * Gets how an operand is shown (implements CDisasmSymbols).
		 *
		 * \param _ui64Instruction The address of the instruction.
		 * \param _ui8Operand The index of the operand.
		 * \param _ui64Value The value shown.
		 * \param _ui32Bits The size of the value, in bits.
		 * \param _dofFormat Receives the format.
		 * \return Returns true if the operand is not shown the default way.
		 **/
		virtual bool														OperandFormat( uint64_t _ui64Instruction, uint8_t _ui8Operand, uint64_t _ui64Value, uint32_t _ui32Bits, MX_DIS_OPERAND_FORMAT &_dofFormat ) const override;


	protected :
		// == Members.
		/** The source. */
		std::unique_ptr<CDisasmSource>										m_upSource;
		/** The index of the space being viewed. */
		size_t																m_sSpace = 0;
		/** The space being viewed. */
		CDisasmSource::MX_SPACE												m_sSpaceInfo;
		/** True if the space being viewed is decoded as code. */
		bool																m_bCode = false;
		/** True if hardware registers are named. */
		bool																m_bHardware = false;
		/** The instruction set. */
		std::unique_ptr<CDisasmArch>										m_upArch;
		/** The formatting options. */
		MX_DIS_FORMAT_OPTIONS												m_dfoOptions;
		/** The analysis. */
		CDisasmAnalysis														m_daAnalysis;
		/** Analyses of live memory kept for reuse, the most recently used first. */
		std::vector<MX_LIVE_ANALYSIS>										m_vLiveCache;
		/** The source's MappingRevision() when the space was last analyzed. */
		uint64_t															m_ui64MapRevision = 0;
		/** Functions found in banks of live memory (by bank), with the MX_DIS_MODE of each, so they are known again whenever the bank is seen. */
		std::map<MX_KEY, uint32_t>											m_mBankFunctions;
		/** The lines. */
		std::vector<MX_LINE>												m_vLines;
		/** The revision of the lines. */
		uint64_t															m_ui64Revision = 1;
		/** The options. */
		uint32_t															m_ui32Options = MX_O_HARDWARE_NAMES;
		/** The first address given an automatic data name (CPU RAM and registers below it keep their numbers). */
		uint64_t															m_ui64DataNamesFirst = 0;
		/** The user's labels. */
		std::map<MX_KEY, CSecureWString>									m_mLabels;
		/** The user's comments. */
		std::map<MX_KEY, CSecureWString>									m_mComments;
		/** The user's overrides. */
		std::map<MX_KEY, uint8_t>											m_mOverrides;
		/** Instructions the CPU was seen executing, with the banks they were in (cleared when the space changes). */
		std::set<MX_KEY>													m_sKnownCode;
		/** Addresses that are probably code from watching the CPU, with the banks they were in (cleared when the space changes). */
		std::set<MX_KEY>													m_sHintCode;
		/** The prefixes of automatic names (sub_, loc_, byte_, word_, dword_, qword_, jpt_, flt_, dbl_, off_, asc_). */
		CSecureWString														m_swsPrefixes[11];
		/** The prefix of the names of thunks (j_) and of strings (a). */
		CSecureWString														m_swsDataPrefixes[2];
		/** The user's data definitions. */
		std::map<MX_KEY, MX_DATA_DEF>										m_mData;
		/** How the user chose to show operands, by instruction and operand. */
		std::map<std::pair<MX_KEY, uint8_t>, MX_OPERAND_FORMAT>				m_mOperands;
		/** The enumerations. */
		std::vector<CDisasmEnums::MX_ENUM>									m_vEnums;
		/** The automatic names of strings, by address. */
		std::map<uint64_t, CSecureWString>									m_mStringNames;
		/** The addresses of the automatic names of strings. */
		std::map<CSecureWString, uint64_t>									m_mStringAddresses;
		/** The data flow of functions, by index. */
		mutable std::map<uint32_t, CDisasmDataFlow::MX_RESULT>				m_mFlows;
		/** The bytes of arguments functions remove, by address. */
		mutable std::map<uint64_t, uint32_t>								m_mPurges;
		/** Calls and jumps that reach code in other banks, sorted by ui64From. */
		std::vector<MX_FAR_REF>												m_vFarRefs;
		/** Functions that write to the mapper (or call functions that do), sorted. */
		std::vector<uint64_t>												m_vBankers;
		/** True if the space being viewed has a mapper whose writes are modeled. */
		bool																m_bMapper = false;
		/** The names of the entry points (Reset, NMI, IRQ, Entry). */
		CSecureWString														m_swsEntries[4];
		/** The names of the kinds of cross references. */
		std::vector<CSecureWString>											m_vXrefKinds;
		/** The names of the NES hardware registers ($2000-$2007 then $4000-$4017; empty where unused). */
		std::vector<CSecureWString>											m_vHardware;
		/** Text used in comments (vector, undocumented, unreadable, more, import, does not return, switch, cases, case, entry, tail call,
		 *	bank, thunk). */
		CSecureWString														m_swsCommentText[13];
		/** The names of functions that never return. */
		std::vector<CSecureWString>											m_vNoReturnNames;
		/** The import prefix (__imp_) and the parts of MSVC decorated names of functions that never return. */
		std::vector<CSecureWString>											m_vNoReturnMangled;
		/** The names the source knows in the space being viewed, by address. */
		std::map<uint64_t, CSecureWString>									m_mSourceNames;
		/** The addresses of the names the source knows in the space being viewed. */
		std::map<CSecureWString, uint64_t>									m_mSourceAddresses;
		/** The symbols the source knows in the space being viewed. */
		std::vector<CDisasmSource::MX_SYMBOL>								m_vSourceSymbols;
		/** The changes made to the source's bytes. */
		CDisasmPatches														m_dpPatches;
		/** True if the changes to the file have been saved. */
		bool																m_bPatchesSaved = true;
		/** True if bytes were changed without analyzing again, so references can be out of date. */
		bool																m_bAnalysisStale = false;
		/** Who calls whom (see Calls()). */
		mutable CDisasmCallGraph											m_dcgCalls;
		/** The revision m_dcgCalls was found for (0 if never). */
		mutable uint64_t													m_ui64CallsRevision = 0;


		// == Functions.
		/**
		 * Builds the lines of the listing.
		 **/
		void																BuildLines();

		/**
		 * Changes bytes of the space being viewed and records the change, without analyzing again.
		 *
		 * \param _ui64Address The first address.
		 * \param _vBytes The new bytes.
		 * \param _swsText What was written.
		 * \return Returns an MX_PATCH_RESULTS value.
		 **/
		uint32_t															ApplyPatch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText );

		/**
		 * Shows bytes of the space being viewed that were just changed: small spaces are analyzed again, and in large ones only the
		 *	changed instructions are decoded again when that is enough (see CDisasmAnalysis::PatchCode()).
		 *
		 * \param _ui64Address The first address that changed.
		 * \param _sSize The number of bytes that changed.
		 **/
		void																RefreshPatched( uint64_t _ui64Address, size_t _sSize );

		/**
		 * Finds the index of the space a change to memory belongs to.
		 *
		 * \param _pPatch The change.
		 * \return Returns the index of the space, or SIZE_MAX.
		 **/
		size_t																SpaceOf( const CDisasmPatches::MX_PATCH &_pPatch ) const;

		/**
		 * Reads the space being viewed.
		 *
		 * \param _vBytes Receives the bytes.
		 * \param _vReadable Receives the readability of each byte.
		 **/
		void																Snapshot( std::vector<uint8_t> &_vBytes, std::vector<uint8_t> &_vReadable ) const;

		/**
		 * Analyzes a snapshot of the space being viewed.
		 *
		 * \param _vBytes The bytes.
		 * \param _vReadable The readability of each byte.
		 **/
		void																Analyze( std::vector<uint8_t> &&_vBytes, std::vector<uint8_t> &&_vReadable );

		/**
		 * Gets the automatic name of an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsName Receives the name.
		 * \return Returns true if the address has an automatic name.
		 **/
		bool																AutoName( uint64_t _ui64Address, CSecureWString &_swsName ) const;

		/**
		 * Gets the name of a hardware register.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the name, or nullptr.
		 **/
		const CSecureWString *												HardwareName( uint64_t _ui64Address ) const;

		/**
		 * Determines whether a line break is needed before an address in a run of data.
		 *
		 * \param _ui64Address The address.
		 * \return Returns true if the address starts a new line.
		 **/
		bool																BreaksData( uint64_t _ui64Address ) const;

		/**
		 * Gets the bytes of a range as hexadecimal text.
		 *
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns the text.
		 **/
		std::wstring														BytesText( uint64_t _ui64Address, size_t _sSize ) const;

		/**
		 * Reads a byte of the space being viewed (from the snapshot).
		 *
		 * \param _ui64Address The address.
		 * \param _ui8Value Receives the byte.
		 * \return Returns true if the byte could be read.
		 **/
		bool																ReadByte( uint64_t _ui64Address, uint8_t &_ui8Value ) const;

		/**
		 * Reads the names the source knows in the space being viewed.
		 **/
		void																LoadSourceSymbols();

		/**
		 * Applies the case options to the formatting options.
		 **/
		void																ApplyCaseOptions();

		/**
		 * Appends a byte written the way the instruction set writes numbers.
		 *
		 * \param _wsDst The text to which to append.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 **/
		void																AppendNumber( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) const;

		/**
		 * Splits a string at | characters.
		 *
		 * \param _swsText The text.
		 * \param _vParts Receives the parts ("-" becomes an empty part).
		 **/
		static void															Split( const CSecureWString &_swsText, std::vector<CSecureWString> &_vParts );

		/**
		 * Determines whether a symbol names a function that never returns (ExitProcess, exit, abort, __stack_chk_fail, ...).  Module
		 *	names (KERNEL32.), import prefixes (__imp_), leading underscores, and stdcall decorations (@4) are ignored.
		 *
		 * \param _swsName The name.
		 * \return Returns true if the function never returns.
		 **/
		bool																NoReturnName( const CSecureWString &_swsName ) const;

		/**
		 * Makes the automatic names of strings.
		 **/
		void																NameStrings();

		/**
		 * Makes a name for a string from its text ("aHelloWorld").
		 *
		 * \param _wsText The text.
		 * \return Returns the name, or an empty string if the text has no letters or digits.
		 **/
		std::wstring														StringName( const std::wstring &_wsText ) const;

		/**
		 * Gets the text of the characters of a string as they are written between quotes.
		 *
		 * \param _ui64Address The first byte.
		 * \param _ui64Bytes The number of bytes (a terminator at the end is left out).
		 * \param _bUtf16 True for UTF-16.
		 * \param _sMaxChars The most characters (an ellipsis follows if there are more).
		 * \return Returns the text.
		 **/
		std::wstring														StringLiteral( uint64_t _ui64Address, uint64_t _ui64Bytes, bool _bUtf16, size_t _sMaxChars ) const;

		/**
		 * Gets the bytes a defined string takes, up to and including its terminator.
		 *
		 * \param _ui64Address The first byte.
		 * \param _bUtf16 True for UTF-16.
		 * \return Returns the number of characters, including the terminator (0 if no terminator is found).
		 **/
		uint32_t															StringLength( uint64_t _ui64Address, bool _bUtf16 ) const;

		/**
		 * Appends one element of defined data to the operands of a line.
		 *
		 * \param _ltText The text of the line.
		 * \param _ui8Type The MX_DATA_TYPES value.
		 * \param _ui64Address The address of the element.
		 **/
		void																AppendElement( MX_LINE_TEXT &_ltText, uint8_t _ui8Type, uint64_t _ui64Address ) const;

		/**
		 * Gets the name of the thunk function that starts at an address.
		 *
		 * \param _ui32Function The index of the function.
		 * \param _ui32Depth The number of thunks already followed.
		 * \param _swsName Receives the name.
		 * \return Returns true if the function is a thunk whose target has a name.
		 **/
		bool																ThunkName( uint32_t _ui32Function, uint32_t _ui32Depth, CSecureWString &_swsName ) const;

		/**
		 * Gets the state of the mapper at the entry of a function (the bank being viewed if the function is in switchable memory).
		 *
		 * \param _ui64Entry The entry.
		 * \return Returns the state.
		 **/
		CDisasmDataFlow::MX_BANK											EntryBank( uint64_t _ui64Entry ) const;

		/**
		 * Remembers, by bank, the functions the analysis found in banked live memory, so they are entry points whenever their bank is
		 *	seen again (mapped in, or in a bank view).
		 **/
		void																RememberBankFunctions();

		/**
		 * Finds the functions that write to the mapper (or call functions that do).
		 **/
		void																FindBankers();

		/**
		 * Runs the data flow of every function of a banked space and finds the calls and jumps that reach other banks, and the targets of
		 *	indirect jumps and calls that become known.
		 *
		 * \param _vNoFollow Receives the calls and jumps whose targets are in another bank.
		 * \param _vCode Receives the newly known targets that should be decoded, with the CDisasmAnalysis::MX_OVERRIDES value to give each.
		 **/
		void																FindFarRefs( std::vector<uint64_t> &_vNoFollow, std::vector<std::pair<uint64_t, uint8_t>> &_vCode );
	};

}	// namespace mx
