#pragma once

#include "MXPeObject.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeRichHeader
	 * \brief Decodes the undocumented "Rich" header that Microsoft's linker writes between the DOS stub and the PE header: the XOR key, the
	 *	checksum, and one record per tool and build that contributed objects (comp.id and count).  Identifies the tools and toolsets, checks
	 *	the header for signs of editing, and calculates fingerprints.
	 **/
	class CPeRichHeader {
	public :
		// == Enumerations.
		/** Tool kinds. */
		enum MX_KIND : uint8_t {
			MX_K_UNKNOWN,
			MX_K_IMPORT,
			MX_K_LINKER,
			MX_K_CVTOMF,
			MX_K_CVTRES,
			MX_K_UTC,
			MX_K_ALIASOBJ,
			MX_K_VISUALBASIC,
			MX_K_MASM,
			MX_K_IMPLIB,
			MX_K_EXPORT,
			MX_K_CVTPGD,
			MX_K_ILASM,
			MX_K_PHX,
			MX_K_RESOURCE,
			MX_K_PHOENIX_PRERELEASE,
			MX_K_TOTAL
		};

		/** Variants of compiler records. */
		enum MX_VARIANT : uint8_t {
			MX_V_NONE,
			MX_V_BASIC,
			MX_V_C,
			MX_V_CPP,
			MX_V_C_STD,
			MX_V_CPP_STD,
			MX_V_C_BOOK,
			MX_V_CPP_BOOK,
			MX_V_LTCG_C,
			MX_V_LTCG_CPP,
			MX_V_LTCG_MSIL,
			MX_V_POGO_I_C,
			MX_V_POGO_I_CPP,
			MX_V_POGO_O_C,
			MX_V_POGO_O_CPP,
			MX_V_CVTCIL_C,
			MX_V_CVTCIL_CPP,
			MX_V_TOTAL
		};

		/** Categories used to summarize the composition of an image. */
		enum MX_CATEGORY : uint8_t {
			MX_C_C,														/**< C compiler. */
			MX_C_CPP,													/**< C++ compiler. */
			MX_C_LTCG,													/**< Link-time code generation. */
			MX_C_PGO,													/**< Profile-guided optimization. */
			MX_C_ASSEMBLER,												/**< MASM. */
			MX_C_RESOURCES,												/**< Resource objects. */
			MX_C_IMPORT_LIBRARIES,										/**< Import libraries and export files. */
			MX_C_IMPORTS,												/**< Imported symbols. */
			MX_C_LINKER,												/**< The linker. */
			MX_C_OTHER,													/**< Everything else. */
			MX_C_TOTAL
		};

		/** Severities of findings. */
		enum MX_SEVERITY : uint8_t {
			MX_S_ERROR,
			MX_S_WARNING,
			MX_S_INFO,
		};


		// == Types.
		/** One record. */
		struct MX_ENTRY {
			uint32_t													ui32CompId = 0;								/**< The decoded comp.id (product ID << 16 | build). */
			uint32_t													ui32Count = 0;								/**< The decoded count. */
			uint32_t													ui32EncodedCompId = 0;						/**< The comp.id as stored. */
			uint32_t													ui32EncodedCount = 0;						/**< The count as stored. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the record. */

			/**
			 * Gets the product ID.
			 *
			 * \return Returns the high 16 bits of the comp.id.
			 **/
			uint16_t													ProdId() const { return uint16_t( ui32CompId >> 16 ); }

			/**
			 * Gets the build number.
			 *
			 * \return Returns the low 16 bits of the comp.id.
			 **/
			uint16_t													Build() const { return uint16_t( ui32CompId ); }
		};

		/** A finding. */
		struct MX_FINDING {
			uint8_t														ui8Severity = MX_S_INFO;					/**< The severity (MX_SEVERITY). */
			std::wstring												wsText;										/**< The description. */
			bool														bOffset = false;							/**< True if ui64Offset is meaningful. */
			uint64_t													ui64Offset = 0;								/**< A related file offset. */
		};

		/** A decoded dword of the header. */
		struct MX_DWORD {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Encoded = 0;							/**< The stored value. */
			uint32_t													ui32Decoded = 0;							/**< The value after removing the key. */
			std::wstring												wsMeaning;									/**< What the dword is. */
		};


		// == Functions.
		/**
		 * Decodes the Rich header of a PE file.
		 *
		 * \param _poPe The PE file.
		 * \return Returns true if a Rich header was found.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Decodes a Rich header from the bytes before the PE header.
		 *
		 * \param _pui8Data The bytes from file offset 0.
		 * \param _sSize The number of bytes (normally e_lfanew).
		 * \param _ui32PeOffset The PE header offset (e_lfanew).
		 * \return Returns true if a Rich header was found.
		 **/
		bool															Parse( const uint8_t * _pui8Data, size_t _sSize, uint32_t _ui32PeOffset );

		/**
		 * Determines whether a Rich header was found.
		 *
		 * \return Returns true if there is a Rich header.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Gets the file offset of "DanS".
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														Offset() const { return m_ui64DanS; }

		/**
		 * Gets the file offset of "Rich".
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														RichOffset() const { return m_ui64Rich; }

		/**
		 * Gets the size of the header from "DanS" through the key.
		 *
		 * \return Returns the size in bytes.
		 **/
		uint64_t														Size() const { return m_bPresent ? m_ui64Rich + 8 - m_ui64DanS : 0; }

		/**
		 * Gets the PE header offset.
		 *
		 * \return Returns e_lfanew.
		 **/
		uint32_t														PeOffset() const { return m_ui32PeOffset; }

		/**
		 * Gets the XOR key stored after "Rich".
		 *
		 * \return Returns the key.
		 **/
		uint32_t														Key() const { return m_ui32Key; }

		/**
		 * Gets the checksum calculated from the DOS header, the DOS stub, and the records.
		 *
		 * \return Returns the checksum.
		 **/
		uint32_t														Checksum() const { return m_ui32Checksum; }

		/**
		 * Determines whether the checksum equals the key.
		 *
		 * \return Returns true if the header is consistent.
		 **/
		bool															ChecksumValid() const { return m_bPresent && m_ui32Checksum == m_ui32Key; }

		/**
		 * Determines whether the three dwords after "DanS" decode to zero.
		 *
		 * \return Returns true if the padding is zero.
		 **/
		bool															PaddingValid() const { return m_bPaddingValid; }

		/**
		 * Gets the records.
		 *
		 * \return Returns the records in file order.
		 **/
		const std::vector<MX_ENTRY> &									Entries() const { return m_vEntries; }

		/**
		 * Gets the decoded dwords from "DanS" through the key.
		 *
		 * \return Returns the dwords.
		 **/
		const std::vector<MX_DWORD> &									Dwords() const { return m_vDwords; }

		/**
		 * Gets the findings.
		 *
		 * \return Returns the findings.
		 **/
		const std::vector<MX_FINDING> &									Findings() const { return m_vFindings; }

		/**
		 * Gets the decoded bytes from "DanS" up to "Rich" (the data the Rich header hash is calculated from).
		 *
		 * \return Returns the bytes.
		 **/
		const std::vector<uint8_t> &									ClearData() const { return m_vClear; }

		/**
		 * Gets the stored bytes from "DanS" through the key.
		 *
		 * \return Returns the bytes.
		 **/
		const std::vector<uint8_t> &									RawData() const { return m_vRaw; }

		/**
		 * Gets the sum of all counts.
		 *
		 * \return Returns the total.
		 **/
		uint64_t														TotalCount() const;

		/**
		 * Gets the sum of the counts of object-producing records (everything except imported symbols and the linker).
		 *
		 * \return Returns the total.
		 **/
		uint64_t														ObjectCount() const;

		/**
		 * Gets the offset just after the last nonzero byte between the key and the PE header.
		 *
		 * \return Returns the number of nonzero bytes found there.
		 **/
		size_t															TrailingNonZero() const { return m_sTrailing; }

		/**
		 * Gets the printable text of the DOS stub (normally "This program cannot be run in DOS mode.").
		 *
		 * \return Returns the text, or an empty string.
		 **/
		const std::wstring &											StubText() const { return m_wsStub; }

		/**
		 * Gets the index of the linker record.
		 *
		 * \return Returns the record, or SIZE_MAX.
		 **/
		size_t															LinkerEntry() const;

		/**
		 * Adds cross-checks against the rest of the PE file (imports and resources).
		 *
		 * \param _poPe The PE file.
		 **/
		void															CrossCheck( const CPeObject &_poPe );

		/**
		 * Determines whether a product ID is known.
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns true if the product ID is in the table.
		 **/
		static bool														Known( uint16_t _ui16ProdId );

		/**
		 * Gets the kind of a product.
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the kind (MX_KIND).
		 **/
		static uint8_t													Kind( uint16_t _ui16ProdId );

		/**
		 * Gets the variant of a product.
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the variant (MX_VARIANT).
		 **/
		static uint8_t													Variant( uint16_t _ui16ProdId );

		/**
		 * Gets the category of a product.
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the category (MX_CATEGORY).
		 **/
		static uint8_t													Category( uint16_t _ui16ProdId );

		/**
		 * Gets Microsoft's internal name of a product (for example "Utc1900_CPP").
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the name.
		 **/
		static std::wstring												ProductName( uint16_t _ui16ProdId );

		/**
		 * Gets a description of a product (for example "C++ compiler").
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the description.
		 **/
		static std::wstring												ToolName( uint16_t _ui16ProdId );

		/**
		 * Explains what the count of a product means.
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the explanation.
		 **/
		static std::wstring												CountMeaning( uint16_t _ui16ProdId );

		/**
		 * Gets the toolset family of a product (for example 1400 for Visual Studio 2015 and later).
		 *
		 * \param _ui16ProdId The product ID.
		 * \return Returns the family, or 0 if unknown.
		 **/
		static uint32_t													Family( uint16_t _ui16ProdId );

		/**
		 * Identifies the Visual Studio release of a record.
		 *
		 * \param _ui16ProdId The product ID.
		 * \param _ui16Build The build number.
		 * \param _bExact Receives true if the build matches a known release exactly.
		 * \return Returns the release name, or an empty string.
		 **/
		static std::wstring												ToolsetName( uint16_t _ui16ProdId, uint16_t _ui16Build, bool &_bExact );

		/**
		 * Gets the version of the tool that wrote a record (for example "19.40.33808").
		 *
		 * \param _ui16ProdId The product ID.
		 * \param _ui16Build The build number.
		 * \return Returns the version, or an empty string.
		 **/
		static std::wstring												ToolVersion( uint16_t _ui16ProdId, uint16_t _ui16Build );

		/**
		 * Gets a sortable rank of a record's toolset (the family, then the build).
		 *
		 * \param _ui16ProdId The product ID.
		 * \param _ui16Build The build number.
		 * \return Returns the rank, or 0 if unknown.
		 **/
		static uint64_t													ToolsetRank( uint16_t _ui16ProdId, uint16_t _ui16Build );

		/**
		 * Gets the name of a category.
		 *
		 * \param _ui8Category The category (MX_CATEGORY).
		 * \return Returns the name.
		 **/
		static std::wstring												CategoryName( uint8_t _ui8Category );

		/**
		 * Calculates the Rich header checksum.
		 *
		 * \param _pui8Data The bytes from file offset 0 up to "DanS".
		 * \param _ui32DanS The offset of "DanS".
		 * \param _vEntries The decoded records.
		 * \return Returns the checksum.
		 **/
		static uint32_t													CalculateChecksum( const uint8_t * _pui8Data, uint32_t _ui32DanS, const std::vector<MX_ENTRY> &_vEntries );


	protected :
		// == Members.
		/** True if a Rich header was found. */
		bool															m_bPresent = false;
		/** The offset of "DanS". */
		uint64_t														m_ui64DanS = 0;
		/** The offset of "Rich". */
		uint64_t														m_ui64Rich = 0;
		/** The PE header offset. */
		uint32_t														m_ui32PeOffset = 0;
		/** The key. */
		uint32_t														m_ui32Key = 0;
		/** The calculated checksum. */
		uint32_t														m_ui32Checksum = 0;
		/** True if the padding after "DanS" decodes to zero. */
		bool															m_bPaddingValid = true;
		/** The records. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The decoded dwords. */
		std::vector<MX_DWORD>											m_vDwords;
		/** The findings. */
		std::vector<MX_FINDING>											m_vFindings;
		/** The decoded bytes from "DanS" up to "Rich". */
		std::vector<uint8_t>											m_vClear;
		/** The stored bytes from "DanS" through the key. */
		std::vector<uint8_t>											m_vRaw;
		/** The number of nonzero bytes between the key and the PE header. */
		size_t															m_sTrailing = 0;
		/** The DOS stub text. */
		std::wstring													m_wsStub;


		// == Functions.
		/**
		 * Adds a finding.
		 *
		 * \param _ui8Severity The severity (MX_SEVERITY).
		 * \param _wsText The description.
		 * \param _bOffset True if _ui64Offset is meaningful.
		 * \param _ui64Offset A related file offset.
		 **/
		void															AddFinding( uint8_t _ui8Severity, const std::wstring &_wsText, bool _bOffset = false, uint64_t _ui64Offset = 0 );
	};

}	// namespace mx
