#pragma once

#include "MXPeObject.h"

#include <string>
#include <utility>
#include <vector>

namespace mx {

	/**
	 * Class CPeAddressMap
	 * \brief Converts between file offsets, RVAs, and virtual addresses the way the Windows loader maps an image, and describes what
	 *	lies at an address: the header field, section, data directory, export, COFF symbol, import thunk, resource, and relocation.
	 **/
	class CPeAddressMap {
	public :
		// == Enumerations.
		/** The kinds of address. */
		enum MX_KIND : uint8_t {
			MX_K_OFFSET,												/**< A file offset. */
			MX_K_RVA,													/**< A relative virtual address. */
			MX_K_VA,													/**< A virtual address (image base + RVA). */
			MX_K_AUTO,													/**< Detect the kind (input only). */
		};

		/** Where an address lies. */
		enum MX_REGION : uint8_t {
			MX_R_HEADERS,												/**< In the headers, which are mapped at RVA 0. */
			MX_R_HEADER_PADDING,										/**< In the header page past SizeOfHeaders (zero-filled when loaded). */
			MX_R_SECTION,												/**< In section data that is backed by the file. */
			MX_R_ZERO_FILL,												/**< In the part of a section past its raw data (zero-filled when loaded). */
			MX_R_TRUNCATED,												/**< In section data whose bytes are missing from the end of the file. */
			MX_R_IMAGE_GAP,												/**< Inside SizeOfImage but in no section (reserved, not accessible). */
			MX_R_OUTSIDE_IMAGE,											/**< At or past SizeOfImage. */
			MX_R_BELOW_BASE,											/**< A virtual address below the image base. */
			MX_R_RAW_UNMAPPED,											/**< Raw section data past the mapped virtual size. */
			MX_R_FILE_GAP,												/**< File bytes that belong to no header or section. */
			MX_R_CERTIFICATES,											/**< In the attribute certificate table (never mapped). */
			MX_R_OVERLAY,												/**< In data appended after the image. */
			MX_R_BEYOND_FILE,											/**< At or past the end of the file. */
		};


		// == Types.
		/** A labelled fact about an address. */
		struct MX_FACT {
			std::wstring												wsLabel;									/**< The label. */
			std::wstring												wsValue;									/**< The value. */
		};

		/** Another RVA a file offset maps to. */
		struct MX_ALTERNATE {
			uint64_t													ui64Rva = 0;								/**< The RVA. */
			size_t														sSection = SIZE_MAX;						/**< The section, or SIZE_MAX for the headers. */
		};

		/** The result of a conversion. */
		struct MX_RESULT {
			uint8_t														ui8Kind = MX_K_RVA;							/**< The kind of the input. */
			uint64_t													ui64Input = 0;								/**< The input value. */
			bool														bOffset = false;							/**< True if ui64Offset is valid. */
			bool														bRva = false;								/**< True if ui64Rva is valid. */
			bool														bVa = false;								/**< True if ui64Va is valid. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint64_t													ui64Rva = 0;								/**< The RVA. */
			uint64_t													ui64Va = 0;									/**< The virtual address. */
			uint8_t														ui8Region = MX_R_OUTSIDE_IMAGE;				/**< Where the address lies (MX_REGION). */
			size_t														sSection = SIZE_MAX;						/**< The section, or SIZE_MAX. */
			uint64_t													ui64SectionDelta = 0;						/**< The distance from the start of the section. */
			bool														bField = false;								/**< True if the address is in a header field. */
			std::wstring												wsField;									/**< The header structure and field. */
			uint64_t													ui64FieldOffset = 0;						/**< The file offset of the field. */
			uint32_t													ui32FieldSize = 0;							/**< The size of the field. */
			std::vector<MX_ALTERNATE>									vAlternates;								/**< Other RVAs the file offset maps to. */
			std::vector<MX_FACT>										vContext;									/**< What lies at the address. */
			std::vector<std::wstring>									vNotes;										/**< Loader behavior and warnings. */
		};

		/** A section, as mapped. */
		struct MX_SECTION_MAP {
			std::wstring												wsName;										/**< The name. */
			uint64_t													ui64RawStart = 0;							/**< PointerToRawData. */
			uint64_t													ui64RawSize = 0;							/**< SizeOfRawData. */
			uint64_t													ui64FileSpan = 0;							/**< The number of raw bytes that are mapped. */
			uint64_t													ui64VirtStart = 0;							/**< VirtualAddress. */
			uint64_t													ui64VirtSize = 0;							/**< The mapped size (VirtualSize, or SizeOfRawData, rounded up to SectionAlignment). */
			uint64_t													ui64LoaderRawStart = 0;						/**< PointerToRawData as the loader uses it. */
			uint32_t													ui32Characteristics = 0;					/**< The characteristics. */
		};


		// == Functions.
		/**
		 * Prepares the map of a PE file.
		 *
		 * \param _poPe The PE file, which must remain valid while the map is used.
		 * \return Returns true if the map was prepared.
		 **/
		bool															Prepare( const CPeObject &_poPe );

		/**
		 * Converts an address.
		 *
		 * \param _ui64Value The address.
		 * \param _ui8Kind The kind of the address (MX_KIND; not MX_K_AUTO).
		 * \return Returns the conversion.
		 **/
		MX_RESULT														Convert( uint64_t _ui64Value, uint8_t _ui8Kind ) const;

		/**
		 * Parses an address expression.  Numbers, + and -, parentheses, ImageBase, EntryPoint, SizeOfImage, section names, export
		 *	names, and COFF symbol names are accepted, and a leading va:, rva:, or off: selects the kind.  Symbols take the value of the kind being parsed.
		 *
		 * \param _wsText The expression.
		 * \param _ui8Kind The kind requested (MX_KIND, including MX_K_AUTO).
		 * \param _bHex True if numbers without a prefix or suffix are hexadecimal.
		 * \param _ui64Value Receives the value.
		 * \param _ui8Resolved Receives the kind of the value (never MX_K_AUTO).
		 * \param _wsError Receives the reason the expression is invalid.
		 * \return Returns true if the expression was parsed.
		 **/
		bool															Parse( const std::wstring &_wsText, uint8_t _ui8Kind, bool _bHex, uint64_t &_ui64Value, uint8_t &_ui8Resolved, std::wstring &_wsError ) const;

		/**
		 * Describes where a file offset lies, briefly and quickly: the header field, or the section and distance, or the region.
		 *
		 * \param _ui64Offset The file offset.
		 * \return Returns the description.
		 **/
		std::wstring													Locate( uint64_t _ui64Offset ) const;

		/**
		 * Splits text into the addresses it lists (separated by lines, commas, semicolons, or tabs).
		 *
		 * \param _wsText The text.
		 * \param _sMax The most addresses to return.
		 * \return Returns the trimmed, nonempty items.
		 **/
		static std::vector<std::wstring>								SplitList( const std::wstring &_wsText, size_t _sMax );

		/**
		 * Gets the sections, as mapped.
		 *
		 * \return Returns the sections.
		 **/
		const std::vector<MX_SECTION_MAP> &								SectionMap() const { return m_vSections; }

		/**
		 * Gets the symbols an expression can use.
		 *
		 * \return Returns the names.
		 **/
		std::vector<std::wstring>										SymbolNames() const;

		/**
		 * Formats an address of a kind.
		 *
		 * \param _ui64Value The address.
		 * \param _ui8Kind The kind (MX_KIND).
		 * \return Returns the hexadecimal text.
		 **/
		std::wstring													Format( uint64_t _ui64Value, uint8_t _ui8Kind ) const;

		/**
		 * Gets the name of a kind.
		 *
		 * \param _ui8Kind The kind (MX_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												KindName( uint8_t _ui8Kind );

		/**
		 * Gets the name of a region.
		 *
		 * \param _ui8Region The region (MX_REGION).
		 * \return Returns the name.
		 **/
		static std::wstring												RegionName( uint8_t _ui8Region );

		/**
		 * Determines whether an address in a region is mapped and backed by file data.
		 *
		 * \param _ui8Region The region (MX_REGION).
		 * \return Returns true for headers and section data.
		 **/
		static bool														RegionMapped( uint8_t _ui8Region ) { return _ui8Region == MX_R_HEADERS || _ui8Region == MX_R_SECTION; }

		/**
		 * Formats a value as hexadecimal.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns 0x followed by the digits.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a description of a result as plain text.
		 *
		 * \param _rRes The result.
		 * \return Returns the lines.
		 **/
		std::wstring													ResultText( const MX_RESULT &_rRes ) const;


	protected :
		// == Types.
		/** A named RVA range. */
		struct MX_SPAN {
			uint64_t													ui64Start = 0;								/**< The first RVA. */
			uint64_t													ui64Size = 0;								/**< The size. */
			std::wstring												wsLabel;									/**< What the range is. */
			std::wstring												wsName;										/**< Which one it is. */
		};

		/** An exported RVA. */
		struct MX_EXPORT {
			uint64_t													ui64Rva = 0;								/**< The RVA. */
			std::wstring												wsName;										/**< The name (or #ordinal). */
		};

		/** A relocation fixup. */
		struct MX_FIXUP {
			uint64_t													ui64Rva = 0;								/**< The RVA patched. */
			uint8_t														ui8Width = 0;								/**< The bytes patched. */
			uint8_t														ui8Type = 0;								/**< The relocation type. */
		};

		/** A header field. */
		struct MX_FIELD {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Size = 0;								/**< The size. */
			std::wstring												wsName;										/**< The structure and field. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** The sections, as mapped. */
		std::vector<MX_SECTION_MAP>										m_vSections;
		/** The header fields, sorted by offset. */
		std::vector<MX_FIELD>											m_vFields;
		/** Data directories, import tables, resources, and other named ranges (RVA). */
		std::vector<MX_SPAN>											m_vSpans;
		/** Exports, sorted by RVA. */
		std::vector<MX_EXPORT>											m_vExports;
		/** COFF symbols with addresses, sorted by RVA. */
		std::vector<MX_EXPORT>											m_vCoffSymbols;
		/** Relocation fixups, sorted by RVA. */
		std::vector<MX_FIXUP>											m_vFixups;
		/** The mapped size of the headers. */
		uint64_t														m_ui64HeaderSpan = 0;
		/** The start and size of the certificate table (file offsets). */
		uint64_t														m_ui64CertStart = 0;
		/** The size of the certificate table. */
		uint64_t														m_ui64CertSize = 0;
		/** The end of the last section's raw data. */
		uint64_t														m_ui64RawEnd = 0;
		/** True if SectionAlignment is below the page size (sections are mapped at their file offsets). */
		bool															m_bLowAlignment = false;


		// == Functions.
		/**
		 * Builds the table of header fields.
		 **/
		void															BuildFields();

		/**
		 * Builds the named ranges, exports, and fixups.
		 **/
		void															BuildSpans();

		/**
		 * Fills the region and the other addresses of a result from its RVA.
		 *
		 * \param _rRes The result, with ui64Rva set.
		 **/
		void															FromRva( MX_RESULT &_rRes ) const;

		/**
		 * Fills the region and the other addresses of a result from its file offset.
		 *
		 * \param _rRes The result, with ui64Offset set.
		 **/
		void															FromOffset( MX_RESULT &_rRes ) const;

		/**
		 * Adds what lies at the address to a result.
		 *
		 * \param _rRes The result.
		 **/
		void															Describe( MX_RESULT &_rRes ) const;

		/**
		 * Finds the value of a symbol.
		 *
		 * \param _wsName The name.
		 * \param _ui8Kind The kind being parsed (never MX_K_AUTO).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the symbol exists.
		 **/
		bool															Symbol( const std::wstring &_wsName, uint8_t _ui8Kind, uint64_t &_ui64Value ) const;

		/**
		 * Converts an RVA to the kind being parsed.
		 *
		 * \param _ui64Rva The RVA.
		 * \param _ui8Kind The kind (never MX_K_AUTO).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the RVA has a value of that kind.
		 **/
		bool															RvaAs( uint64_t _ui64Rva, uint8_t _ui8Kind, uint64_t &_ui64Value ) const;

		/**
		 * Gets the name of a section.
		 *
		 * \param _sSection The section.
		 * \return Returns the name, or a placeholder.
		 **/
		std::wstring													SectionLabel( size_t _sSection ) const;

		/**
		 * Formats a distance from a symbol.
		 *
		 * \param _wsName The symbol.
		 * \param _ui64Delta The distance.
		 * \return Returns the name, followed by + and the distance if it is not 0.
		 **/
		static std::wstring												Plus( const std::wstring &_wsName, uint64_t _ui64Delta );

		/**
		 * Converts ASCII text to a wide string.
		 *
		 * \param _sText The text.
		 * \return Returns the wide string (bytes past 0x7E become U+FFFD).
		 **/
		static std::wstring												Wide( const std::string &_sText );
	};

}	// namespace mx
