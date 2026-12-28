#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmAnalysis.h"
#include "MXDisasmArch.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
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
		};


		// == Types.
		/** A line of the listing. */
		struct MX_LINE {
			uint64_t														ui64Address = 0;										/**< The first address. */
			uint64_t														ui64Size = 0;											/**< The number of addresses (0 for labels and separators). */
			uint8_t															ui8Kind = MX_LK_DATA;									/**< MX_LINE_KINDS. */
		};

		/** The text of a line. */
		struct MX_LINE_TEXT {
			std::wstring													wsAddress;												/**< The address. */
			std::wstring													wsBytes;												/**< The bytes. */
			std::wstring													wsMnemonic;												/**< The mnemonic (or directive, or label). */
			std::wstring													wsOperands;												/**< The operands. */
			std::vector<MX_DIS_TOKEN>										vTokens;												/**< The tokens of wsOperands. */
			std::wstring													wsComment;												/**< The comment. */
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
		 * \return Returns false if _sLine is invalid.
		 **/
		bool																LineText( size_t _sLine, MX_LINE_TEXT &_ltText ) const;

		/**
		 * Decodes the instruction at an address (from the snapshot).
		 *
		 * \param _ui64Address The address.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if an instruction was decoded.
		 **/
		bool																Decode( uint64_t _ui64Address, MX_DIS_INSTRUCTION &_diInstruction ) const;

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
		/** The prefixes of automatic names (sub_, loc_, byte_, word_, dword_, qword_, jpt_). */
		CSecureWString														m_swsPrefixes[7];
		/** The names of the entry points (Reset, NMI, IRQ, Entry). */
		CSecureWString														m_swsEntries[4];
		/** The names of the kinds of cross references. */
		std::vector<CSecureWString>											m_vXrefKinds;
		/** The names of the NES hardware registers ($2000-$2007 then $4000-$4017; empty where unused). */
		std::vector<CSecureWString>											m_vHardware;
		/** Text used in comments (vector, undocumented, unreadable, more, import, does not return, switch, cases, case, entry). */
		CSecureWString														m_swsCommentText[10];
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


		// == Functions.
		/**
		 * Builds the lines of the listing.
		 **/
		void																BuildLines();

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
	};

}	// namespace mx
