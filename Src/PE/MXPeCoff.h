#pragma once

#include "MXPeObject.h"

#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeCoff
	 * \brief Decodes the COFF parts of an image: the file header and its characteristics, the COFF symbol table with every auxiliary
	 *	record format, the string table, long section names, and the deprecated per-section COFF relocations and line numbers.
	 **/
	class CPeCoff {
	public :
		// == Enumerations.
		/** Finding severities. */
		enum MX_SEVERITY : uint8_t {
			MX_SV_ERROR,
			MX_SV_WARNING,
			MX_SV_INFO,
		};

		/** Auxiliary-record formats. */
		enum MX_AUX_KIND : uint8_t {
			MX_AK_FUNCTION,												/**< Function definition. */
			MX_AK_BF_EF,												/**< .bf and .ef symbols. */
			MX_AK_WEAK,													/**< Weak external. */
			MX_AK_FILE,													/**< File name. */
			MX_AK_SECTION,												/**< Section definition. */
			MX_AK_CLR,													/**< CLR token definition. */
			MX_AK_UNKNOWN,												/**< Not decoded. */
		};

		/** What a symbol is (used for filtering). */
		enum MX_SYMBOL_KIND : uint8_t {
			MX_SK_FUNCTION,												/**< A function. */
			MX_SK_DATA,													/**< A defined external symbol that is not a function. */
			MX_SK_STATIC,												/**< A static symbol or label. */
			MX_SK_SECTION,												/**< A section symbol. */
			MX_SK_FILE,													/**< A source file. */
			MX_SK_UNDEFINED,											/**< An undefined, common, or weak external. */
			MX_SK_ABSOLUTE,												/**< An absolute value. */
			MX_SK_DEBUG,												/**< A debugging symbol. */
			MX_SK_OTHER,												/**< Anything else. */
			MX_SK_TOTAL
		};

		/** Storage classes used by the decoder. */
		enum MX_STORAGE_CLASS : uint8_t {
			MX_SC_EXTERNAL												= 2,
			MX_SC_STATIC												= 3,
			MX_SC_LABEL													= 6,
			MX_SC_FUNCTION												= 101,
			MX_SC_FILE													= 103,
			MX_SC_SECTION												= 104,
			MX_SC_WEAK_EXTERNAL											= 105,
			MX_SC_CLR_TOKEN												= 107,
		};


		// == Types.
		/** An auxiliary symbol record. */
		struct MX_AUX {
			uint8_t														ui8Kind = MX_AK_UNKNOWN;					/**< The format (MX_AUX_KIND). */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint8_t														ui8Raw[18] = {};							/**< The bytes. */
			uint32_t													ui32TagIndex = 0;							/**< Function/weak: the symbol index referred to. */
			uint32_t													ui32TotalSize = 0;							/**< Function: the size of the code. */
			uint32_t													ui32PointerToLinenumber = 0;				/**< Function: the file offset of its line numbers. */
			uint32_t													ui32PointerToNextFunction = 0;				/**< Function/.bf: the index of the next function symbol. */
			uint16_t													ui16Linenumber = 0;							/**< .bf/.ef: the source line. */
			uint32_t													ui32Characteristics = 0;					/**< Weak: the search kind. */
			uint32_t													ui32Length = 0;								/**< Section: the size of the section data. */
			uint16_t													ui16NumberOfRelocations = 0;				/**< Section: relocations. */
			uint16_t													ui16NumberOfLinenumbers = 0;				/**< Section: line numbers. */
			uint32_t													ui32CheckSum = 0;							/**< Section: the COMDAT checksum. */
			uint16_t													ui16Number = 0;								/**< Section: the associated section (1-based). */
			uint8_t														ui8Selection = 0;							/**< Section: the COMDAT selection. */
			uint32_t													ui32ClrIndex = 0;							/**< CLR: the symbol index of the token. */
		};

		/** A symbol. */
		struct MX_SYMBOL {
			uint32_t													ui32Index = 0;								/**< The index in the table. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the record. */
			std::string													sName;										/**< The name (for file symbols, the file name from the aux records). */
			std::string													sRawName;									/**< The name field (short or long). */
			bool														bLongName = false;							/**< True if the name is in the string table. */
			uint32_t													ui32StringOffset = 0;						/**< The string-table offset of a long name. */
			bool														bNameValid = true;							/**< False if a long name's offset is invalid. */
			uint32_t													ui32Value = 0;								/**< Value. */
			int16_t														i16Section = 0;								/**< SectionNumber. */
			uint16_t													ui16Type = 0;								/**< Type. */
			uint8_t														ui8Class = 0;								/**< StorageClass. */
			uint8_t														ui8NumAux = 0;								/**< NumberOfAuxSymbols. */
			std::vector<MX_AUX>											vAux;										/**< The auxiliary records read. */
			uint8_t														ui8Kind = MX_SK_OTHER;						/**< What it is (MX_SYMBOL_KIND). */
			bool														bRva = false;								/**< True if ui32Rva is valid. */
			uint32_t													ui32Rva = 0;								/**< The RVA (section + value). */
			bool														bFileOffset = false;						/**< True if ui64FileOffset is valid. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset of the address. */
		};

		/** A string in the string table. */
		struct MX_STRING {
			uint32_t													ui32Offset = 0;								/**< The offset in the string table. */
			std::string													sText;										/**< The string. */
			bool														bTerminated = true;							/**< False if the table ends inside the string. */
			std::vector<uint32_t>										vSymbols;									/**< The symbols that use it. */
			std::vector<size_t>											vSections;									/**< The sections whose names use it. */
		};

		/** A section name. */
		struct MX_SECTION_NAME {
			std::string													sRaw;										/**< The 8-byte name field. */
			std::string													sResolved;									/**< The name after string-table lookup. */
			bool														bLong = false;								/**< True for a /n name. */
			uint32_t													ui32StringOffset = 0;						/**< The string-table offset of a long name. */
			bool														bValid = true;								/**< False if a long name could not be resolved. */
		};

		/** A COFF relocation in a section. */
		struct MX_RELOCATION {
			size_t														sSection = 0;								/**< The section. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the record. */
			uint32_t													ui32VirtualAddress = 0;						/**< VirtualAddress. */
			uint32_t													ui32SymbolIndex = 0;						/**< SymbolTableIndex. */
			uint16_t													ui16Type = 0;								/**< Type. */
		};

		/** A COFF line number in a section. */
		struct MX_LINE {
			size_t														sSection = 0;								/**< The section. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the record. */
			uint32_t													ui32Address = 0;							/**< VirtualAddress, or the symbol index when ui16Line is 0. */
			uint16_t													ui16Line = 0;								/**< Linenumber. */
		};

		/** A finding. */
		struct MX_FINDING {
			uint8_t														ui8Severity = MX_SV_INFO;					/**< The severity (MX_SEVERITY). */
			std::wstring												wsText;										/**< The text. */
			bool														bOffset = false;							/**< True if ui64Offset is valid. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint64_t													ui64Length = 0;								/**< The number of bytes. */
		};

		/** A characteristics flag. */
		struct MX_FLAG {
			uint16_t													ui16Bit = 0;								/**< The bit. */
			std::wstring												wsName;										/**< The IMAGE_FILE_ name. */
			std::wstring												wsMeaning;									/**< What it means. */
			bool														bDeprecated = false;						/**< True if the flag is deprecated or reserved. */
		};


		// == Functions.
		/**
		 * Decodes the COFF data of a PE file.
		 *
		 * \param _poPe The PE file.
		 * \return Returns true if the header was read (the symbol table may still be absent or damaged).
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Determines whether the image has a symbol table.
		 *
		 * \return Returns true if PointerToSymbolTable and NumberOfSymbols are both nonzero.
		 **/
		bool															HasSymbolTable() const { return m_ui64SymbolTable && m_ui32DeclaredSymbols; }

		/**
		 * Gets the file offset of the symbol table.
		 *
		 * \return Returns PointerToSymbolTable.
		 **/
		uint64_t														SymbolTableOffset() const { return m_ui64SymbolTable; }

		/**
		 * Gets the number of symbol records declared.
		 *
		 * \return Returns NumberOfSymbols.
		 **/
		uint32_t														DeclaredSymbols() const { return m_ui32DeclaredSymbols; }

		/**
		 * Gets the number of 18-byte records present in the file.
		 *
		 * \return Returns the records read.
		 **/
		uint32_t														RecordsRead() const { return m_ui32RecordsRead; }

		/**
		 * Gets the file offset of the string table.
		 *
		 * \return Returns the offset, or 0 if there is none.
		 **/
		uint64_t														StringTableOffset() const { return m_ui64StringTable; }

		/**
		 * Gets the declared size of the string table.
		 *
		 * \return Returns the size field (including itself).
		 **/
		uint32_t														StringTableSize() const { return m_ui32StringTableSize; }

		/**
		 * Gets the symbols.
		 *
		 * \return Returns the symbols (auxiliary records are attached to their symbols).
		 **/
		const std::vector<MX_SYMBOL> &									Symbols() const { return m_vSymbols; }

		/**
		 * Gets the strings of the string table.
		 *
		 * \return Returns the strings.
		 **/
		const std::vector<MX_STRING> &									Strings() const { return m_vStrings; }

		/**
		 * Gets the section names.
		 *
		 * \return Returns one entry per section.
		 **/
		const std::vector<MX_SECTION_NAME> &							SectionNames() const { return m_vSectionNames; }

		/**
		 * Gets the COFF relocations of the sections.
		 *
		 * \return Returns the relocations.
		 **/
		const std::vector<MX_RELOCATION> &								Relocations() const { return m_vRelocations; }

		/**
		 * Gets the COFF line numbers of the sections.
		 *
		 * \return Returns the line numbers.
		 **/
		const std::vector<MX_LINE> &									Lines() const { return m_vLines; }

		/**
		 * Gets the findings.
		 *
		 * \return Returns the findings.
		 **/
		const std::vector<MX_FINDING> &									Findings() const { return m_vFindings; }

		/**
		 * Gets the number of symbols of each kind.
		 *
		 * \param _ui8Kind The kind (MX_SYMBOL_KIND).
		 * \return Returns the count.
		 **/
		size_t															KindCount( uint8_t _ui8Kind ) const { return _ui8Kind < MX_SK_TOTAL ? m_sKindCounts[_ui8Kind] : 0; }

		/**
		 * Finds the symbol whose record contains a table index.
		 *
		 * \param _ui32Index The table index (a symbol or one of its auxiliary records).
		 * \return Returns the position in Symbols(), or SIZE_MAX.
		 **/
		size_t															FindByIndex( uint32_t _ui32Index ) const;

		/**
		 * Gets the characteristics flags.
		 *
		 * \return Returns the 16 flags.
		 **/
		static std::vector<MX_FLAG>										Flags();

		/**
		 * Gets the name of a storage class.
		 *
		 * \param _ui8Class The class.
		 * \return Returns the name.
		 **/
		static std::wstring												StorageClassName( uint8_t _ui8Class );

		/**
		 * Gets the description of a symbol type.
		 *
		 * \param _ui16Type The type.
		 * \return Returns the base type and its derivation.
		 **/
		static std::wstring												TypeName( uint16_t _ui16Type );

		/**
		 * Gets the description of a section number.
		 *
		 * \param _i16Section The section number.
		 * \return Returns UNDEFINED, ABSOLUTE, DEBUG, or the number.
		 **/
		static std::wstring												SectionNumberName( int16_t _i16Section );

		/**
		 * Gets the name of a relocation type.
		 *
		 * \param _ui16Machine The machine.
		 * \param _ui16Type The type.
		 * \return Returns the name.
		 **/
		static std::wstring												RelocationTypeName( uint16_t _ui16Machine, uint16_t _ui16Type );

		/**
		 * Gets the name of an auxiliary-record format.
		 *
		 * \param _ui8Kind The format (MX_AUX_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												AuxKindName( uint8_t _ui8Kind );

		/**
		 * Gets the name of a symbol kind.
		 *
		 * \param _ui8Kind The kind (MX_SYMBOL_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												SymbolKindName( uint8_t _ui8Kind );

		/**
		 * Gets the name of a COMDAT selection.
		 *
		 * \param _ui8Selection The selection.
		 * \return Returns the name.
		 **/
		static std::wstring												SelectionName( uint8_t _ui8Selection );

		/**
		 * Gets the name of a weak-external search kind.
		 *
		 * \param _ui32Characteristics The kind.
		 * \return Returns the name.
		 **/
		static std::wstring												WeakSearchName( uint32_t _ui32Characteristics );

		/**
		 * Converts ASCII or UTF-8 text to a wide string.
		 *
		 * \param _sText The text.
		 * \return Returns the wide string.
		 **/
		static std::wstring												Wide( const std::string &_sText );


	protected :
		// == Members.
		/** PointerToSymbolTable. */
		uint64_t														m_ui64SymbolTable = 0;
		/** NumberOfSymbols. */
		uint32_t														m_ui32DeclaredSymbols = 0;
		/** The records present in the file. */
		uint32_t														m_ui32RecordsRead = 0;
		/** The file offset of the string table. */
		uint64_t														m_ui64StringTable = 0;
		/** The string table's size field. */
		uint32_t														m_ui32StringTableSize = 0;
		/** The string table, including its size field. */
		std::vector<char>												m_vStringTable;
		/** The symbols. */
		std::vector<MX_SYMBOL>											m_vSymbols;
		/** The strings. */
		std::vector<MX_STRING>											m_vStrings;
		/** The section names. */
		std::vector<MX_SECTION_NAME>									m_vSectionNames;
		/** The COFF relocations. */
		std::vector<MX_RELOCATION>										m_vRelocations;
		/** The COFF line numbers. */
		std::vector<MX_LINE>											m_vLines;
		/** The findings. */
		std::vector<MX_FINDING>											m_vFindings;
		/** The symbols of each kind. */
		size_t															m_sKindCounts[MX_SK_TOTAL] = {};


		// == Functions.
		/**
		 * Reads the symbol table and the string table.
		 *
		 * \param _poPe The PE file.
		 **/
		void															ReadSymbols( const CPeObject &_poPe );

		/**
		 * Builds the list of strings and their users.
		 **/
		void															ReadStrings();

		/**
		 * Reads the COFF relocations and line numbers of the sections.
		 *
		 * \param _poPe The PE file.
		 **/
		void															ReadSectionData( const CPeObject &_poPe );

		/**
		 * Checks the header.
		 *
		 * \param _poPe The PE file.
		 **/
		void															CheckHeader( const CPeObject &_poPe );

		/**
		 * Looks up a string-table offset.
		 *
		 * \param _ui32Offset The offset.
		 * \param _sResult Receives the string.
		 * \return Returns true if the offset is inside the table.
		 **/
		bool															StringAt( uint32_t _ui32Offset, std::string &_sResult ) const;

		/**
		 * Adds a finding.
		 *
		 * \param _ui8Severity The severity.
		 * \param _wsText The text.
		 * \param _bOffset True if the finding has a location.
		 * \param _ui64Offset The file offset.
		 * \param _ui64Length The number of bytes.
		 **/
		void															Add( uint8_t _ui8Severity, const std::wstring &_wsText, bool _bOffset = false, uint64_t _ui64Offset = 0, uint64_t _ui64Length = 0 );
	};

}	// namespace mx
