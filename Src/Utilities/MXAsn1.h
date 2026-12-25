#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CAsn1
	 * \brief A bounded BER/DER parser that keeps every element (with its file offset) in a flat tree, decodes common primitive types, and names
	 *	the object identifiers used by X.509, CMS, Authenticode, and catalogs.
	 **/
	class CAsn1 {
	public :
		// == Enumerations.
		/** Tag classes. */
		enum MX_CLASS : uint8_t {
			MX_CL_UNIVERSAL,
			MX_CL_APPLICATION,
			MX_CL_CONTEXT,
			MX_CL_PRIVATE,
		};

		/** Universal tags. */
		enum MX_TAG : uint32_t {
			MX_T_EOC													= 0,
			MX_T_BOOLEAN												= 1,
			MX_T_INTEGER												= 2,
			MX_T_BIT_STRING												= 3,
			MX_T_OCTET_STRING											= 4,
			MX_T_NULL													= 5,
			MX_T_OID													= 6,
			MX_T_ENUMERATED												= 10,
			MX_T_UTF8_STRING											= 12,
			MX_T_SEQUENCE												= 16,
			MX_T_SET													= 17,
			MX_T_PRINTABLE_STRING										= 19,
			MX_T_T61_STRING												= 20,
			MX_T_IA5_STRING												= 22,
			MX_T_UTC_TIME												= 23,
			MX_T_GENERALIZED_TIME										= 24,
			MX_T_VISIBLE_STRING											= 26,
			MX_T_UNIVERSAL_STRING										= 28,
			MX_T_BMP_STRING												= 30,
		};

		/** Known object identifiers. */
		enum MX_OID : uint32_t {
			MX_OID_UNKNOWN,
			MX_OID_RSA,
			MX_OID_MD5_RSA,
			MX_OID_SHA1_RSA,
			MX_OID_SHA256_RSA,
			MX_OID_SHA384_RSA,
			MX_OID_SHA512_RSA,
			MX_OID_RSA_PSS,
			MX_OID_EC_PUBLIC_KEY,
			MX_OID_ECDSA_SHA1,
			MX_OID_ECDSA_SHA256,
			MX_OID_ECDSA_SHA384,
			MX_OID_ECDSA_SHA512,
			MX_OID_P256,
			MX_OID_P384,
			MX_OID_P521,
			MX_OID_DSA,
			MX_OID_DSA_SHA1,
			MX_OID_MD5,
			MX_OID_SHA1,
			MX_OID_SHA256,
			MX_OID_SHA384,
			MX_OID_SHA512,
			MX_OID_SHA224,
			MX_OID_DATA,
			MX_OID_SIGNED_DATA,
			MX_OID_CONTENT_TYPE,
			MX_OID_MESSAGE_DIGEST,
			MX_OID_SIGNING_TIME,
			MX_OID_COUNTER_SIGNATURE,
			MX_OID_TST_INFO,
			MX_OID_SIGNING_CERTIFICATE,
			MX_OID_SIGNING_CERTIFICATE_V2,
			MX_OID_SMIME_CAPABILITIES,
			MX_OID_CMS_ALGORITHM_PROTECTION,
			MX_OID_SPC_INDIRECT_DATA,
			MX_OID_SPC_PE_IMAGE_DATA,
			MX_OID_SPC_SP_OPUS_INFO,
			MX_OID_SPC_STATEMENT_TYPE,
			MX_OID_SPC_INDIVIDUAL,
			MX_OID_SPC_COMMERCIAL,
			MX_OID_SPC_NESTED_SIGNATURE,
			MX_OID_SPC_RFC3161,
			MX_OID_SPC_SIPINFO,
			MX_OID_SPC_CAB_DATA,
			MX_OID_SPC_LINK,
			MX_OID_CTL,
			MX_OID_CATALOG_LIST,
			MX_OID_CATALOG_LIST_MEMBER,
			MX_OID_CATALOG_LIST_MEMBER2,
			MX_OID_CAT_NAME_VALUE,
			MX_OID_CAT_MEMBER_INFO,
			MX_OID_CAT_MEMBER_INFO2,
			MX_OID_MS_PLATFORM_MANIFEST,
			MX_OID_MS_SEAL,
			MX_OID_CN,
			MX_OID_SURNAME,
			MX_OID_SERIAL_NUMBER,
			MX_OID_C,
			MX_OID_L,
			MX_OID_ST,
			MX_OID_STREET,
			MX_OID_O,
			MX_OID_OU,
			MX_OID_TITLE,
			MX_OID_BUSINESS_CATEGORY,
			MX_OID_POSTAL_CODE,
			MX_OID_GIVEN_NAME,
			MX_OID_EMAIL,
			MX_OID_DC,
			MX_OID_JURISDICTION_C,
			MX_OID_JURISDICTION_ST,
			MX_OID_JURISDICTION_L,
			MX_OID_SKI,
			MX_OID_KEY_USAGE,
			MX_OID_SAN,
			MX_OID_BASIC_CONSTRAINTS,
			MX_OID_CRL_DP,
			MX_OID_CERT_POLICIES,
			MX_OID_AKI,
			MX_OID_EKU,
			MX_OID_AIA,
			MX_OID_EKU_SERVER_AUTH,
			MX_OID_EKU_CLIENT_AUTH,
			MX_OID_EKU_CODE_SIGNING,
			MX_OID_EKU_EMAIL,
			MX_OID_EKU_TIME_STAMPING,
			MX_OID_EKU_OCSP_SIGNING,
			MX_OID_EKU_ANY,
			MX_OID_EKU_MS_LIFETIME,
			MX_OID_EKU_MS_KERNEL_MODE,
			MX_OID_EKU_MS_WHQL,
			MX_OID_EKU_MS_SYSTEM_COMPONENT,
			MX_OID_EKU_MS_EARLY_LAUNCH,
			MX_OID_EKU_MS_DOCUMENT_SIGNING,
			MX_OID_EKU_MS_TIMESTAMP,
			MX_OID_EKU_MS_HAL,
			MX_OID_EKU_MS_PROTECTED_PROCESS,
			MX_OID_TOTAL
		};

		/** No node. */
		static constexpr uint32_t										MX_NONE = 0xFFFFFFFF;


		// == Types.
		/** An element. */
		struct MX_NODE {
			uint64_t													ui64Offset = 0;								/**< The offset of the tag in the buffer. */
			uint32_t													ui32Header = 0;								/**< The size of the tag and length. */
			uint64_t													ui64Length = 0;								/**< The size of the content (without end-of-contents for indefinite lengths). */
			uint32_t													ui32Tag = 0;								/**< The tag number. */
			uint8_t														ui8Class = MX_CL_UNIVERSAL;					/**< The class (MX_CLASS). */
			bool														bConstructed = false;						/**< True for a constructed element. */
			bool														bIndefinite = false;						/**< True for an indefinite length. */
			bool														bEncapsulated = false;						/**< True for a primitive string whose content was parsed as DER children. */
			uint16_t													ui16Depth = 0;								/**< The depth (0 for top-level elements). */
			uint32_t													ui32Parent = MX_NONE;						/**< The parent. */
			uint32_t													ui32FirstChild = MX_NONE;					/**< The first child. */
			uint32_t													ui32Next = MX_NONE;							/**< The next sibling. */
			uint32_t													ui32Children = 0;							/**< The number of children. */
		};


		// == Functions.
		/**
		 * Parses a buffer.
		 *
		 * \param _pui8Data The data (copied).
		 * \param _sSize The size of the data.
		 * \param _ui64Base The file offset of the first byte.
		 * \param _ui32MaxDepth The deepest nesting allowed.
		 * \param _sMaxNodes The most elements allowed.
		 * \return Returns true if at least one element was parsed without errors.
		 **/
		bool															Parse( const uint8_t * _pui8Data, size_t _sSize, uint64_t _ui64Base, uint32_t _ui32MaxDepth = 48, size_t _sMaxNodes = 400000 );

		/**
		 * Gets the elements.
		 *
		 * \return Returns the elements in document order.
		 **/
		const std::vector<MX_NODE> &									Nodes() const { return m_vNodes; }

		/**
		 * Gets an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the element, or an empty element if the index is invalid.
		 **/
		const MX_NODE &													Node( uint32_t _ui32Node ) const;

		/**
		 * Determines whether an element index is valid.
		 *
		 * \param _ui32Node The element.
		 * \return Returns true if the element exists.
		 **/
		bool															Valid( uint32_t _ui32Node ) const { return _ui32Node < m_vNodes.size(); }

		/**
		 * Gets a child.
		 *
		 * \param _ui32Node The element.
		 * \param _ui32Index The child index.
		 * \return Returns the child, or MX_NONE.
		 **/
		uint32_t														Child( uint32_t _ui32Node, uint32_t _ui32Index ) const;

		/**
		 * Gets the next sibling.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the next sibling, or MX_NONE.
		 **/
		uint32_t														Next( uint32_t _ui32Node ) const { return Valid( _ui32Node ) ? m_vNodes[_ui32Node].ui32Next : MX_NONE; }

		/**
		 * Determines whether an element has a given tag.
		 *
		 * \param _ui32Node The element.
		 * \param _ui8Class The class (MX_CLASS).
		 * \param _ui32Tag The tag number.
		 * \return Returns true if the element exists and has the tag.
		 **/
		bool															Is( uint32_t _ui32Node, uint8_t _ui8Class, uint32_t _ui32Tag ) const;

		/**
		 * Gets a pointer to the content of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the content, or nullptr.
		 **/
		const uint8_t *													Content( uint32_t _ui32Node ) const;

		/**
		 * Gets the content size of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the size of the content.
		 **/
		size_t															ContentSize( uint32_t _ui32Node ) const { return Valid( _ui32Node ) ? size_t( m_vNodes[_ui32Node].ui64Length ) : 0; }

		/**
		 * Gets the complete encoding of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the tag, length, and content.
		 **/
		std::vector<uint8_t>											Encoding( uint32_t _ui32Node ) const;

		/**
		 * Gets the size of the complete encoding of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the size in bytes (including end-of-contents for indefinite lengths).
		 **/
		uint64_t														EncodedSize( uint32_t _ui32Node ) const;

		/**
		 * Gets the content of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the content bytes.
		 **/
		std::vector<uint8_t>											ContentBytes( uint32_t _ui32Node ) const;

		/**
		 * Gets the file offset of an element.
		 *
		 * \param _ui32Node The element.
		 * \return Returns the file offset of its tag.
		 **/
		uint64_t														FileOffset( uint32_t _ui32Node ) const { return m_ui64Base + Node( _ui32Node ).ui64Offset; }

		/**
		 * Gets the buffer.
		 *
		 * \return Returns the parsed bytes.
		 **/
		const std::vector<uint8_t> &									Data() const { return m_vData; }

		/**
		 * Gets the file offset of the buffer.
		 *
		 * \return Returns the base offset.
		 **/
		uint64_t														Base() const { return m_ui64Base; }

		/**
		 * Gets the number of bytes covered by complete top-level elements.
		 *
		 * \return Returns the size of the parsed elements.
		 **/
		uint64_t														Consumed() const { return m_ui64Consumed; }

		/**
		 * Gets the parse error.
		 *
		 * \return Returns the error, or an empty string.
		 **/
		const std::wstring &											Error() const { return m_wsError; }

		/**
		 * Gets the buffer offset of the parse error.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														ErrorOffset() const { return m_ui64ErrorOffset; }

		/**
		 * Gets the deepest nesting found.
		 *
		 * \return Returns the depth.
		 **/
		uint32_t														MaxDepth() const { return m_ui32Deepest; }

		/**
		 * Identifies an object identifier element.
		 *
		 * \param _ui32Node The OID element.
		 * \return Returns the OID (MX_OID).
		 **/
		uint32_t														Oid( uint32_t _ui32Node ) const;

		/**
		 * Gets the dotted form of an object identifier element.
		 *
		 * \param _ui32Node The OID element.
		 * \return Returns the dotted text.
		 **/
		std::wstring													OidText( uint32_t _ui32Node ) const;

		/**
		 * Gets the content of an INTEGER without leading zero bytes.
		 *
		 * \param _ui32Node The INTEGER element.
		 * \return Returns the magnitude bytes (big-endian).
		 **/
		std::vector<uint8_t>											IntegerBytes( uint32_t _ui32Node ) const;

		/**
		 * Gets a small INTEGER.
		 *
		 * \param _ui32Node The INTEGER element.
		 * \param _i64Value Receives the value.
		 * \return Returns true if the element is an INTEGER that fits.
		 **/
		bool															Integer( uint32_t _ui32Node, int64_t &_i64Value ) const;

		/**
		 * Decodes a time.
		 *
		 * \param _ui32Node The UTCTime or GeneralizedTime element.
		 * \param _i64Unix Receives the time in seconds since 1970 (UTC).
		 * \return Returns true if the time was decoded.
		 **/
		bool															Time( uint32_t _ui32Node, int64_t &_i64Unix ) const;

		/**
		 * Decodes a string element (UTF8String, PrintableString, IA5String, BMPString, and so on).
		 *
		 * \param _ui32Node The element.
		 * \return Returns the text.
		 **/
		std::wstring													String( uint32_t _ui32Node ) const;

		/**
		 * Formats a distinguished name.
		 *
		 * \param _ui32Node The Name (SEQUENCE OF RelativeDistinguishedName) element.
		 * \param _wsCommonName Receives the common name (or the organization if there is none).
		 * \return Returns the name (for example "CN=Example, O=Example Corp, C=US").
		 **/
		std::wstring													NameText( uint32_t _ui32Node, std::wstring &_wsCommonName ) const;

		/**
		 * Describes an element's tag (for example "SEQUENCE" or "[0]").
		 *
		 * \param _ui32Node The element.
		 * \return Returns the description.
		 **/
		std::wstring													TagText( uint32_t _ui32Node ) const;

		/**
		 * Describes an element's value briefly (for the structure viewer).
		 *
		 * \param _ui32Node The element.
		 * \return Returns the description, or an empty string.
		 **/
		std::wstring													ValueText( uint32_t _ui32Node ) const;

		/**
		 * Gets the name of an object identifier.
		 *
		 * \param _ui32Oid The OID (MX_OID).
		 * \return Returns the name.
		 **/
		static std::wstring												OidName( uint32_t _ui32Oid );

		/**
		 * Gets the short attribute name used in distinguished names.
		 *
		 * \param _ui32Oid The OID (MX_OID).
		 * \return Returns the short name (for example "CN"), or an empty string.
		 **/
		static std::wstring												AttributeShortName( uint32_t _ui32Oid );

		/**
		 * Gets the DER content of a known object identifier.
		 *
		 * \param _ui32Oid The OID (MX_OID).
		 * \return Returns the content bytes.
		 **/
		static std::vector<uint8_t>										OidBytes( uint32_t _ui32Oid );

		/**
		 * Formats a time in seconds since 1970 as "YYYY-MM-DD hh:mm:ss UTC".
		 *
		 * \param _i64Unix The time.
		 * \return Returns the text.
		 **/
		static std::wstring												TimeText( int64_t _i64Unix );

		/**
		 * Formats bytes as uppercase hexadecimal.
		 *
		 * \param _pui8Data The bytes.
		 * \param _sSize The number of bytes.
		 * \param _wcSeparator The separator between bytes, or 0 for none.
		 * \return Returns the text.
		 **/
		static std::wstring												Hex( const uint8_t * _pui8Data, size_t _sSize, wchar_t _wcSeparator = 0 );


	protected :
		// == Members.
		/** The bytes. */
		std::vector<uint8_t>											m_vData;
		/** The elements. */
		std::vector<MX_NODE>											m_vNodes;
		/** The file offset of the first byte. */
		uint64_t														m_ui64Base = 0;
		/** The bytes covered by complete top-level elements. */
		uint64_t														m_ui64Consumed = 0;
		/** The error. */
		std::wstring													m_wsError;
		/** The offset of the error. */
		uint64_t														m_ui64ErrorOffset = 0;
		/** The deepest nesting found. */
		uint32_t														m_ui32Deepest = 0;
		/** The deepest nesting allowed. */
		uint32_t														m_ui32MaxDepth = 48;
		/** The most elements allowed. */
		size_t															m_sMaxNodes = 400000;


		// == Functions.
		/**
		 * Parses the elements in a range.
		 *
		 * \param _ui64Start The first byte.
		 * \param _ui64End The end of the range.
		 * \param _ui32Parent The parent, or MX_NONE.
		 * \param _ui32Depth The depth of the elements.
		 * \param _bIndefinite True if the range ends at an end-of-contents marker.
		 * \param _ui64Used Receives the bytes used (including the end-of-contents marker).
		 * \return Returns true if the range was parsed.
		 **/
		bool															ParseRange( uint64_t _ui64Start, uint64_t _ui64End, uint32_t _ui32Parent, uint32_t _ui32Depth, bool _bIndefinite, uint64_t &_ui64Used );

		/**
		 * Checks whether a primitive string holds exactly one DER element (so it can be shown as encapsulated content).
		 *
		 * \param _ui64Start The start of the content.
		 * \param _ui64End The end of the content.
		 * \return Returns true if the content looks like DER.
		 **/
		bool															LooksEncapsulated( uint64_t _ui64Start, uint64_t _ui64End ) const;

		/**
		 * Sets the error if none is set.
		 *
		 * \param _wsError The error.
		 * \param _ui64Offset The offset.
		 * \return Returns false.
		 **/
		bool															Fail( const std::wstring &_wsError, uint64_t _ui64Offset );
	};

}	// namespace mx
