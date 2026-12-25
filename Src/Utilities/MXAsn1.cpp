#include "MXAsn1.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>

namespace mx {

	namespace {

		struct MX_OID_DEF {
			uint32_t													ui32Id;
			uint8_t														ui8Len;
			uint8_t														ui8Bytes[12];
		};

		const MX_OID_DEF												g_odOids[] = {
			{ CAsn1::MX_OID_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01 } },
			{ CAsn1::MX_OID_MD5_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x04 } },
			{ CAsn1::MX_OID_SHA1_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x05 } },
			{ CAsn1::MX_OID_SHA256_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0B } },
			{ CAsn1::MX_OID_SHA384_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0C } },
			{ CAsn1::MX_OID_SHA512_RSA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0D } },
			{ CAsn1::MX_OID_RSA_PSS, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0A } },
			{ CAsn1::MX_OID_EC_PUBLIC_KEY, 7, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01 } },
			{ CAsn1::MX_OID_ECDSA_SHA1, 7, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x01 } },
			{ CAsn1::MX_OID_ECDSA_SHA256, 8, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02 } },
			{ CAsn1::MX_OID_ECDSA_SHA384, 8, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x03 } },
			{ CAsn1::MX_OID_ECDSA_SHA512, 8, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x04 } },
			{ CAsn1::MX_OID_P256, 8, { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07 } },
			{ CAsn1::MX_OID_P384, 5, { 0x2B, 0x81, 0x04, 0x00, 0x22 } },
			{ CAsn1::MX_OID_P521, 5, { 0x2B, 0x81, 0x04, 0x00, 0x23 } },
			{ CAsn1::MX_OID_DSA, 7, { 0x2A, 0x86, 0x48, 0xCE, 0x38, 0x04, 0x01 } },
			{ CAsn1::MX_OID_DSA_SHA1, 7, { 0x2A, 0x86, 0x48, 0xCE, 0x38, 0x04, 0x03 } },
			{ CAsn1::MX_OID_MD5, 8, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x02, 0x05 } },
			{ CAsn1::MX_OID_SHA1, 5, { 0x2B, 0x0E, 0x03, 0x02, 0x1A } },
			{ CAsn1::MX_OID_SHA256, 9, { 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01 } },
			{ CAsn1::MX_OID_SHA384, 9, { 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x02 } },
			{ CAsn1::MX_OID_SHA512, 9, { 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x03 } },
			{ CAsn1::MX_OID_SHA224, 9, { 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x04 } },
			{ CAsn1::MX_OID_DATA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x07, 0x01 } },
			{ CAsn1::MX_OID_SIGNED_DATA, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x07, 0x02 } },
			{ CAsn1::MX_OID_CONTENT_TYPE, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x03 } },
			{ CAsn1::MX_OID_MESSAGE_DIGEST, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x04 } },
			{ CAsn1::MX_OID_SIGNING_TIME, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x05 } },
			{ CAsn1::MX_OID_COUNTER_SIGNATURE, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x06 } },
			{ CAsn1::MX_OID_TST_INFO, 11, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x10, 0x01, 0x04 } },
			{ CAsn1::MX_OID_SIGNING_CERTIFICATE, 11, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x10, 0x02, 0x0C } },
			{ CAsn1::MX_OID_SIGNING_CERTIFICATE_V2, 11, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x10, 0x02, 0x2F } },
			{ CAsn1::MX_OID_SMIME_CAPABILITIES, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x0F } },
			{ CAsn1::MX_OID_CMS_ALGORITHM_PROTECTION, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x34 } },
			{ CAsn1::MX_OID_SPC_INDIRECT_DATA, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x04 } },
			{ CAsn1::MX_OID_SPC_PE_IMAGE_DATA, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x0F } },
			{ CAsn1::MX_OID_SPC_SP_OPUS_INFO, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x0C } },
			{ CAsn1::MX_OID_SPC_STATEMENT_TYPE, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x0B } },
			{ CAsn1::MX_OID_SPC_INDIVIDUAL, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x15 } },
			{ CAsn1::MX_OID_SPC_COMMERCIAL, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x16 } },
			{ CAsn1::MX_OID_SPC_NESTED_SIGNATURE, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x04, 0x01 } },
			{ CAsn1::MX_OID_SPC_RFC3161, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x03, 0x03, 0x01 } },
			{ CAsn1::MX_OID_SPC_SIPINFO, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x1E } },
			{ CAsn1::MX_OID_SPC_CAB_DATA, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x19 } },
			{ CAsn1::MX_OID_SPC_LINK, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x01, 0x1C } },
			{ CAsn1::MX_OID_CTL, 9, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x01 } },
			{ CAsn1::MX_OID_CATALOG_LIST, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x01, 0x01 } },
			{ CAsn1::MX_OID_CATALOG_LIST_MEMBER, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x01, 0x02 } },
			{ CAsn1::MX_OID_CATALOG_LIST_MEMBER2, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x01, 0x03 } },
			{ CAsn1::MX_OID_CAT_NAME_VALUE, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x02, 0x01 } },
			{ CAsn1::MX_OID_CAT_MEMBER_INFO, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x02, 0x02 } },
			{ CAsn1::MX_OID_CAT_MEMBER_INFO2, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0C, 0x02, 0x03 } },
			{ CAsn1::MX_OID_MS_PLATFORM_MANIFEST, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x28 } },
			{ CAsn1::MX_OID_MS_SEAL, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x06, 0x01 } },
			{ CAsn1::MX_OID_CN, 3, { 0x55, 0x04, 0x03 } },
			{ CAsn1::MX_OID_SURNAME, 3, { 0x55, 0x04, 0x04 } },
			{ CAsn1::MX_OID_SERIAL_NUMBER, 3, { 0x55, 0x04, 0x05 } },
			{ CAsn1::MX_OID_C, 3, { 0x55, 0x04, 0x06 } },
			{ CAsn1::MX_OID_L, 3, { 0x55, 0x04, 0x07 } },
			{ CAsn1::MX_OID_ST, 3, { 0x55, 0x04, 0x08 } },
			{ CAsn1::MX_OID_STREET, 3, { 0x55, 0x04, 0x09 } },
			{ CAsn1::MX_OID_O, 3, { 0x55, 0x04, 0x0A } },
			{ CAsn1::MX_OID_OU, 3, { 0x55, 0x04, 0x0B } },
			{ CAsn1::MX_OID_TITLE, 3, { 0x55, 0x04, 0x0C } },
			{ CAsn1::MX_OID_BUSINESS_CATEGORY, 3, { 0x55, 0x04, 0x0F } },
			{ CAsn1::MX_OID_POSTAL_CODE, 3, { 0x55, 0x04, 0x11 } },
			{ CAsn1::MX_OID_GIVEN_NAME, 3, { 0x55, 0x04, 0x2A } },
			{ CAsn1::MX_OID_EMAIL, 9, { 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x01 } },
			{ CAsn1::MX_OID_DC, 10, { 0x09, 0x92, 0x26, 0x89, 0x93, 0xF2, 0x2C, 0x64, 0x01, 0x19 } },
			{ CAsn1::MX_OID_JURISDICTION_C, 11, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3C, 0x02, 0x01, 0x03 } },
			{ CAsn1::MX_OID_JURISDICTION_ST, 11, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3C, 0x02, 0x01, 0x02 } },
			{ CAsn1::MX_OID_JURISDICTION_L, 11, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3C, 0x02, 0x01, 0x01 } },
			{ CAsn1::MX_OID_SKI, 3, { 0x55, 0x1D, 0x0E } },
			{ CAsn1::MX_OID_KEY_USAGE, 3, { 0x55, 0x1D, 0x0F } },
			{ CAsn1::MX_OID_SAN, 3, { 0x55, 0x1D, 0x11 } },
			{ CAsn1::MX_OID_BASIC_CONSTRAINTS, 3, { 0x55, 0x1D, 0x13 } },
			{ CAsn1::MX_OID_CRL_DP, 3, { 0x55, 0x1D, 0x1F } },
			{ CAsn1::MX_OID_CERT_POLICIES, 3, { 0x55, 0x1D, 0x20 } },
			{ CAsn1::MX_OID_AKI, 3, { 0x55, 0x1D, 0x23 } },
			{ CAsn1::MX_OID_EKU, 3, { 0x55, 0x1D, 0x25 } },
			{ CAsn1::MX_OID_AIA, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x01, 0x01 } },
			{ CAsn1::MX_OID_EKU_SERVER_AUTH, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01 } },
			{ CAsn1::MX_OID_EKU_CLIENT_AUTH, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x02 } },
			{ CAsn1::MX_OID_EKU_CODE_SIGNING, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x03 } },
			{ CAsn1::MX_OID_EKU_EMAIL, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x04 } },
			{ CAsn1::MX_OID_EKU_TIME_STAMPING, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x08 } },
			{ CAsn1::MX_OID_EKU_OCSP_SIGNING, 8, { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x09 } },
			{ CAsn1::MX_OID_EKU_ANY, 4, { 0x55, 0x1D, 0x25, 0x00 } },
			{ CAsn1::MX_OID_EKU_MS_LIFETIME, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x0D } },
			{ CAsn1::MX_OID_EKU_MS_KERNEL_MODE, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3D, 0x01, 0x01 } },
			{ CAsn1::MX_OID_EKU_MS_WHQL, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x05 } },
			{ CAsn1::MX_OID_EKU_MS_SYSTEM_COMPONENT, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x06 } },
			{ CAsn1::MX_OID_EKU_MS_EARLY_LAUNCH, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3D, 0x04, 0x01 } },
			{ CAsn1::MX_OID_EKU_MS_DOCUMENT_SIGNING, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x0C } },
			{ CAsn1::MX_OID_EKU_MS_TIMESTAMP, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x02 } },
			{ CAsn1::MX_OID_EKU_MS_HAL, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x3D, 0x05, 0x01 } },
			{ CAsn1::MX_OID_EKU_MS_PROTECTED_PROCESS, 10, { 0x2B, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x0A, 0x03, 0x16 } },
		};

		const MX_OID_DEF *												FindOid( uint32_t _ui32Id ) {
			for ( const auto & aDef : g_odOids ) {
				if ( aDef.ui32Id == _ui32Id ) { return &aDef; }
			}
			return nullptr;
		}

		int64_t															DaysFromCivil( int64_t _i64Y, uint32_t _ui32M, uint32_t _ui32D ) {
			_i64Y -= _ui32M <= 2 ? 1 : 0;
			const int64_t i64Era = (_i64Y >= 0 ? _i64Y : _i64Y - 399) / 400;
			const uint32_t ui32Yoe = uint32_t( _i64Y - i64Era * 400 );
			const uint32_t ui32Doy = (153 * (_ui32M + (_ui32M > 2 ? uint32_t( -3 ) : 9)) + 2) / 5 + _ui32D - 1;
			const uint32_t ui32Doe = ui32Yoe * 365 + ui32Yoe / 4 - ui32Yoe / 100 + ui32Doy;
			return i64Era * 146097 + int64_t( ui32Doe ) - 719468;
		}

		void															AppendDec( std::wstring &_wsOut, uint64_t _ui64Value, size_t _sMinDigits ) {
			wchar_t wcBuf[24];
			size_t sLen = 0;
			do {
				wcBuf[sLen++] = wchar_t( L'0' + (_ui64Value % 10) );
				_ui64Value /= 10;
			} while ( _ui64Value && sLen < 24 );
			while ( sLen < _sMinDigits && sLen < 24 ) { wcBuf[sLen++] = L'0'; }
			while ( sLen ) { _wsOut.push_back( wcBuf[--sLen] ); }
		}

	}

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
	bool CAsn1::Parse( const uint8_t * _pui8Data, size_t _sSize, uint64_t _ui64Base, uint32_t _ui32MaxDepth, size_t _sMaxNodes ) {
		m_vNodes.clear();
		m_wsError.clear();
		m_ui64ErrorOffset = 0;
		m_ui32Deepest = 0;
		m_ui64Consumed = 0;
		m_ui64Base = _ui64Base;
		m_ui32MaxDepth = _ui32MaxDepth;
		m_sMaxNodes = _sMaxNodes;
		if ( !_pui8Data || !_sSize ) {
			m_vData.clear();
			return Fail( _DEC_WS_DC324F7E_There_is_no_data_, 0 );
		}
		m_vData.assign( _pui8Data, _pui8Data + _sSize );
		uint64_t ui64Used = 0;
		const bool bOk = ParseRange( 0, m_vData.size(), MX_NONE, 0, false, ui64Used );
		return bOk && !m_vNodes.empty();
	}

	/**
	 * Gets an element.
	 *
	 * \param _ui32Node The element.
	 * \return Returns the element, or an empty element if the index is invalid.
	 **/
	const CAsn1::MX_NODE & CAsn1::Node( uint32_t _ui32Node ) const {
		static const MX_NODE s_nEmpty;
		return Valid( _ui32Node ) ? m_vNodes[_ui32Node] : s_nEmpty;
	}

	/**
	 * Gets a child.
	 *
	 * \param _ui32Node The element.
	 * \param _ui32Index The child index.
	 * \return Returns the child, or MX_NONE.
	 **/
	uint32_t CAsn1::Child( uint32_t _ui32Node, uint32_t _ui32Index ) const {
		if ( !Valid( _ui32Node ) ) { return MX_NONE; }
		uint32_t ui32C = m_vNodes[_ui32Node].ui32FirstChild;
		while ( ui32C != MX_NONE && _ui32Index-- ) { ui32C = m_vNodes[ui32C].ui32Next; }
		return ui32C;
	}

	/**
	 * Determines whether an element has a given tag.
	 *
	 * \param _ui32Node The element.
	 * \param _ui8Class The class (MX_CLASS).
	 * \param _ui32Tag The tag number.
	 * \return Returns true if the element exists and has the tag.
	 **/
	bool CAsn1::Is( uint32_t _ui32Node, uint8_t _ui8Class, uint32_t _ui32Tag ) const {
		return Valid( _ui32Node ) && m_vNodes[_ui32Node].ui8Class == _ui8Class && m_vNodes[_ui32Node].ui32Tag == _ui32Tag;
	}

	/**
	 * Gets a pointer to the content of an element.
	 *
	 * \param _ui32Node The element.
	 * \return Returns the content, or nullptr.
	 **/
	const uint8_t * CAsn1::Content( uint32_t _ui32Node ) const {
		if ( !Valid( _ui32Node ) ) { return nullptr; }
		const uint64_t ui64Start = m_vNodes[_ui32Node].ui64Offset + m_vNodes[_ui32Node].ui32Header;
		return ui64Start <= m_vData.size() ? m_vData.data() + ui64Start : nullptr;
	}

	/**
	 * Gets the complete encoding of an element.
	 *
	 * \param _ui32Node The element.
	 * \return Returns the tag, length, and content.
	 **/
	std::vector<uint8_t> CAsn1::Encoding( uint32_t _ui32Node ) const {
		if ( !Valid( _ui32Node ) ) { return std::vector<uint8_t>(); }
		const uint64_t ui64Start = m_vNodes[_ui32Node].ui64Offset;
		const uint64_t ui64End = std::min<uint64_t>( ui64Start + EncodedSize( _ui32Node ), m_vData.size() );
		return std::vector<uint8_t>( m_vData.begin() + size_t( ui64Start ), m_vData.begin() + size_t( ui64End ) );
	}

	/**
	 * Gets the size of the complete encoding of an element.
	 *
	 * \param _ui32Node The element.
	 * \return Returns the size in bytes (including end-of-contents for indefinite lengths).
	 **/
	uint64_t CAsn1::EncodedSize( uint32_t _ui32Node ) const {
		if ( !Valid( _ui32Node ) ) { return 0; }
		const MX_NODE & nNode = m_vNodes[_ui32Node];
		return nNode.ui32Header + nNode.ui64Length + (nNode.bIndefinite ? 2 : 0);
	}

	/**
	 * Gets the content of an element.
	 *
	 * \param _ui32Node The element.
	 * \return Returns the content bytes.
	 **/
	std::vector<uint8_t> CAsn1::ContentBytes( uint32_t _ui32Node ) const {
		const uint8_t * pui8C = Content( _ui32Node );
		if ( !pui8C ) { return std::vector<uint8_t>(); }
		return std::vector<uint8_t>( pui8C, pui8C + ContentSize( _ui32Node ) );
	}

	/**
	 * Identifies an object identifier element.
	 *
	 * \param _ui32Node The OID element.
	 * \return Returns the OID (MX_OID).
	 **/
	uint32_t CAsn1::Oid( uint32_t _ui32Node ) const {
		if ( !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_OID ) ) { return MX_OID_UNKNOWN; }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = ContentSize( _ui32Node );
		for ( const auto & aDef : g_odOids ) {
			if ( aDef.ui8Len == sLen && std::equal( pui8C, pui8C + sLen, aDef.ui8Bytes ) ) { return aDef.ui32Id; }
		}
		return MX_OID_UNKNOWN;
	}

	/**
	 * Gets the dotted form of an object identifier element.
	 *
	 * \param _ui32Node The OID element.
	 * \return Returns the dotted text.
	 **/
	std::wstring CAsn1::OidText( uint32_t _ui32Node ) const {
		std::wstring wsRet;
		if ( !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_OID ) ) { return wsRet; }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = ContentSize( _ui32Node );
		uint64_t ui64V = 0;
		bool bFirst = true;
		for ( size_t I = 0; I < sLen && I < 256; ++I ) {
			if ( ui64V > (uint64_t( 1 ) << 56) ) { return wsRet + std::wstring( 1, wchar_t( 0x2026 ) ); }
			ui64V = (ui64V << 7) | (pui8C[I] & 0x7F);
			if ( pui8C[I] & 0x80 ) { continue; }
			if ( bFirst ) {
				const uint64_t ui64A = ui64V < 80 ? ui64V / 40 : 2;
				AppendDec( wsRet, ui64A, 1 );
				wsRet.push_back( L'.' );
				AppendDec( wsRet, ui64V - ui64A * 40, 1 );
				bFirst = false;
			}
			else {
				wsRet.push_back( L'.' );
				AppendDec( wsRet, ui64V, 1 );
			}
			ui64V = 0;
		}
		return wsRet;
	}

	/**
	 * Gets the content of an INTEGER without leading zero bytes.
	 *
	 * \param _ui32Node The INTEGER element.
	 * \return Returns the magnitude bytes (big-endian).
	 **/
	std::vector<uint8_t> CAsn1::IntegerBytes( uint32_t _ui32Node ) const {
		std::vector<uint8_t> vRet = ContentBytes( _ui32Node );
		size_t sStart = 0;
		while ( sStart + 1 < vRet.size() && vRet[sStart] == 0 ) { ++sStart; }
		vRet.erase( vRet.begin(), vRet.begin() + sStart );
		return vRet;
	}

	/**
	 * Gets a small INTEGER.
	 *
	 * \param _ui32Node The INTEGER element.
	 * \param _i64Value Receives the value.
	 * \return Returns true if the element is an INTEGER that fits.
	 **/
	bool CAsn1::Integer( uint32_t _ui32Node, int64_t &_i64Value ) const {
		if ( !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_INTEGER ) && !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_ENUMERATED ) ) { return false; }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = ContentSize( _ui32Node );
		if ( !sLen || sLen > 8 ) { return false; }
		int64_t i64V = (pui8C[0] & 0x80) ? -1 : 0;
		for ( size_t I = 0; I < sLen; ++I ) { i64V = int64_t( (uint64_t( i64V ) << 8) | pui8C[I] ); }
		_i64Value = i64V;
		return true;
	}

	/**
	 * Decodes a time.
	 *
	 * \param _ui32Node The UTCTime or GeneralizedTime element.
	 * \param _i64Unix Receives the time in seconds since 1970 (UTC).
	 * \return Returns true if the time was decoded.
	 **/
	bool CAsn1::Time( uint32_t _ui32Node, int64_t &_i64Unix ) const {
		const bool bUtc = Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_UTC_TIME );
		if ( !bUtc && !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_GENERALIZED_TIME ) ) { return false; }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = ContentSize( _ui32Node );
		size_t sPos = 0;
		auto fNum = [&]( size_t _sDigits, uint32_t &_ui32Out ) {
			_ui32Out = 0;
			for ( size_t I = 0; I < _sDigits; ++I ) {
				if ( sPos >= sLen || pui8C[sPos] < '0' || pui8C[sPos] > '9' ) { return false; }
				_ui32Out = _ui32Out * 10 + uint32_t( pui8C[sPos++] - '0' );
			}
			return true;
		};
		uint32_t ui32Y = 0, ui32Mo = 0, ui32D = 0, ui32H = 0, ui32Mi = 0, ui32S = 0;
		if ( !fNum( bUtc ? 2 : 4, ui32Y ) || !fNum( 2, ui32Mo ) || !fNum( 2, ui32D ) || !fNum( 2, ui32H ) || !fNum( 2, ui32Mi ) ) { return false; }
		if ( sPos < sLen && pui8C[sPos] >= '0' && pui8C[sPos] <= '9' && !fNum( 2, ui32S ) ) { return false; }
		if ( sPos < sLen && (pui8C[sPos] == '.' || pui8C[sPos] == ',') ) {
			++sPos;
			while ( sPos < sLen && pui8C[sPos] >= '0' && pui8C[sPos] <= '9' ) { ++sPos; }
		}
		int64_t i64Offset = 0;
		if ( sPos < sLen && (pui8C[sPos] == '+' || pui8C[sPos] == '-') ) {
			const bool bNeg = pui8C[sPos++] == '-';
			uint32_t ui32Oh = 0, ui32Om = 0;
			if ( !fNum( 2, ui32Oh ) || !fNum( 2, ui32Om ) ) { return false; }
			i64Offset = (int64_t( ui32Oh ) * 3600 + int64_t( ui32Om ) * 60) * (bNeg ? -1 : 1);
		}
		else if ( sPos < sLen && pui8C[sPos] == 'Z' ) { ++sPos; }
		if ( bUtc ) { ui32Y += ui32Y < 50 ? 2000 : 1900; }
		if ( ui32Mo < 1 || ui32Mo > 12 || ui32D < 1 || ui32D > 31 || ui32H > 23 || ui32Mi > 59 || ui32S > 60 ) { return false; }
		_i64Unix = DaysFromCivil( ui32Y, ui32Mo, ui32D ) * 86400 + int64_t( ui32H ) * 3600 + int64_t( ui32Mi ) * 60 + ui32S - i64Offset;
		return true;
	}

	/**
	 * Decodes a string element (UTF8String, PrintableString, IA5String, BMPString, and so on).
	 *
	 * \param _ui32Node The element.
	 * \return Returns the text.
	 **/
	std::wstring CAsn1::String( uint32_t _ui32Node ) const {
		std::wstring wsRet;
		if ( !Valid( _ui32Node ) ) { return wsRet; }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = std::min<size_t>( ContentSize( _ui32Node ), 64 * 1024 );
		const MX_NODE & nNode = m_vNodes[_ui32Node];
		if ( nNode.ui8Class == MX_CL_UNIVERSAL && nNode.ui32Tag == MX_T_BMP_STRING ) {
			for ( size_t I = 0; I + 1 < sLen; I += 2 ) { wsRet.push_back( wchar_t( (uint16_t( pui8C[I] ) << 8) | pui8C[I+1] ) ); }
			return wsRet;
		}
		if ( nNode.ui8Class == MX_CL_UNIVERSAL && nNode.ui32Tag == MX_T_UNIVERSAL_STRING ) {
			for ( size_t I = 0; I + 3 < sLen; I += 4 ) {
				uint32_t ui32Cp = (uint32_t( pui8C[I] ) << 24) | (uint32_t( pui8C[I+1] ) << 16) | (uint32_t( pui8C[I+2] ) << 8) | pui8C[I+3];
				if ( ui32Cp > 0x10FFFF ) { ui32Cp = 0xFFFD; }
				if ( ui32Cp > 0xFFFF ) {
					ui32Cp -= 0x10000;
					wsRet.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
					wsRet.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
				}
				else { wsRet.push_back( wchar_t( ui32Cp ) ); }
			}
			return wsRet;
		}
		for ( size_t I = 0; I < sLen; ) {
			const uint8_t ui8B = pui8C[I];
			uint32_t ui32Len = 1, ui32Cp = ui8B;
			if ( ui8B >= 0xC2 && ui8B <= 0xDF ) { ui32Len = 2; ui32Cp = ui8B & 0x1F; }
			else if ( ui8B >= 0xE0 && ui8B <= 0xEF ) { ui32Len = 3; ui32Cp = ui8B & 0x0F; }
			else if ( ui8B >= 0xF0 && ui8B <= 0xF4 ) { ui32Len = 4; ui32Cp = ui8B & 0x07; }
			bool bOk = I + ui32Len <= sLen;
			for ( uint32_t J = 1; J < ui32Len && bOk; ++J ) {
				bOk = (pui8C[I+J] & 0xC0) == 0x80;
				ui32Cp = (ui32Cp << 6) | (pui8C[I+J] & 0x3F);
			}
			if ( !bOk ) {
				wsRet.push_back( ui8B < 0x80 ? wchar_t( ui8B ) : wchar_t( ui8B ) );
				++I;
				continue;
			}
			if ( ui32Cp > 0xFFFF && ui32Cp <= 0x10FFFF ) {
				ui32Cp -= 0x10000;
				wsRet.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
				wsRet.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
			}
			else { wsRet.push_back( wchar_t( ui32Cp ) ); }
			I += ui32Len;
		}
		return wsRet;
	}

	/**
	 * Formats a distinguished name.
	 *
	 * \param _ui32Node The Name (SEQUENCE OF RelativeDistinguishedName) element.
	 * \param _wsCommonName Receives the common name (or the organization if there is none).
	 * \return Returns the name (for example "CN=Example, O=Example Corp, C=US").
	 **/
	std::wstring CAsn1::NameText( uint32_t _ui32Node, std::wstring &_wsCommonName ) const {
		std::wstring wsRet, wsOrg;
		_wsCommonName.clear();
		if ( !Is( _ui32Node, MX_CL_UNIVERSAL, MX_T_SEQUENCE ) ) { return wsRet; }
		std::vector<std::wstring> vParts;
		for ( uint32_t ui32Rdn = Child( _ui32Node, 0 ); ui32Rdn != MX_NONE && vParts.size() < 64; ui32Rdn = Next( ui32Rdn ) ) {
			for ( uint32_t ui32Atv = Child( ui32Rdn, 0 ); ui32Atv != MX_NONE && vParts.size() < 64; ui32Atv = Next( ui32Atv ) ) {
				const uint32_t ui32Type = Child( ui32Atv, 0 );
				const uint32_t ui32Value = Child( ui32Atv, 1 );
				const uint32_t ui32Oid = Oid( ui32Type );
				std::wstring wsShort = AttributeShortName( ui32Oid );
				if ( wsShort.empty() ) { wsShort = OidText( ui32Type ); }
				const std::wstring wsValue = String( ui32Value );
				if ( ui32Oid == MX_OID_CN && _wsCommonName.empty() ) { _wsCommonName = wsValue; }
				if ( ui32Oid == MX_OID_O && wsOrg.empty() ) { wsOrg = wsValue; }
				vParts.push_back( wsShort + std::wstring( 1, L'=' ) + wsValue );
			}
		}
		std::reverse( vParts.begin(), vParts.end() );
		for ( size_t I = 0; I < vParts.size(); ++I ) {
			if ( I ) {
				wsRet.push_back( L',' );
				wsRet.push_back( L' ' );
			}
			wsRet += vParts[I];
		}
		if ( _wsCommonName.empty() ) { _wsCommonName = wsOrg.size() ? wsOrg : wsRet; }
		return wsRet;
	}

	/**
	 * Describes an element's tag (for example "SEQUENCE" or "[0]").
	 *
	 * \param _ui32Node The element.
	 * \return Returns the description.
	 **/
	std::wstring CAsn1::TagText( uint32_t _ui32Node ) const {
		if ( !Valid( _ui32Node ) ) { return std::wstring(); }
		const MX_NODE & nNode = m_vNodes[_ui32Node];
		std::wstring wsNum;
		AppendDec( wsNum, nNode.ui32Tag, 1 );
		if ( nNode.ui8Class == MX_CL_CONTEXT ) { return std::wstring( 1, L'[' ) + wsNum + std::wstring( 1, L']' ); }
		if ( nNode.ui8Class == MX_CL_APPLICATION ) { return _DEC_WS_31150759__APPLICATION_ + wsNum + std::wstring( 1, L']' ); }
		if ( nNode.ui8Class == MX_CL_PRIVATE ) { return _DEC_WS_961B832E__PRIVATE_ + wsNum + std::wstring( 1, L']' ); }
		switch ( nNode.ui32Tag ) {
			case MX_T_EOC : { return _DEC_WS_82860E9A_END_OF_CONTENTS; }
			case MX_T_BOOLEAN : { return _DEC_WS_B5C07672_BOOLEAN; }
			case MX_T_INTEGER : { return _DEC_WS_654A5511_INTEGER; }
			case MX_T_BIT_STRING : { return _DEC_WS_CAA11A9B_BIT_STRING; }
			case MX_T_OCTET_STRING : { return _DEC_WS_9327E156_OCTET_STRING; }
			case MX_T_NULL : { return _DEC_WS_135E11FB_NULL; }
			case MX_T_OID : { return _DEC_WS_B5860E10_OBJECT_IDENTIFIER; }
			case MX_T_ENUMERATED : { return _DEC_WS_1CB71595_ENUMERATED; }
			case MX_T_UTF8_STRING : { return _DEC_WS_CFA70363_UTF8String; }
			case MX_T_SEQUENCE : { return _DEC_WS_94B54B67_SEQUENCE; }
			case MX_T_SET : { return _DEC_WS_70B36756_SET; }
			case MX_T_PRINTABLE_STRING : { return _DEC_WS_6E1FD80A_PrintableString; }
			case MX_T_T61_STRING : { return _DEC_WS_ACD1E6F4_T61String; }
			case MX_T_IA5_STRING : { return _DEC_WS_A384FF48_IA5String; }
			case MX_T_UTC_TIME : { return _DEC_WS_8A2F9971_UTCTime; }
			case MX_T_GENERALIZED_TIME : { return _DEC_WS_B55A3E08_GeneralizedTime; }
			case MX_T_VISIBLE_STRING : { return _DEC_WS_5D5D8A57_VisibleString; }
			case MX_T_UNIVERSAL_STRING : { return _DEC_WS_0D0C7712_UniversalString; }
			case MX_T_BMP_STRING : { return _DEC_WS_AFF01798_BMPString; }
			default : { return _DEC_WS_0E3498AA_UNIVERSAL_ + wsNum; }
		}
	}

	/**
	 * Describes an element's value briefly (for the structure viewer).
	 *
	 * \param _ui32Node The element.
	 * \return Returns the description, or an empty string.
	 **/
	std::wstring CAsn1::ValueText( uint32_t _ui32Node ) const {
		if ( !Valid( _ui32Node ) ) { return std::wstring(); }
		const MX_NODE & nNode = m_vNodes[_ui32Node];
		if ( nNode.ui8Class != MX_CL_UNIVERSAL || nNode.bConstructed ) { return std::wstring(); }
		const uint8_t * pui8C = Content( _ui32Node );
		const size_t sLen = ContentSize( _ui32Node );
		switch ( nNode.ui32Tag ) {
			case MX_T_BOOLEAN : { return (sLen && pui8C[0]) ? _DEC_WS_CB69A139_TRUE : _DEC_WS_DC99AA80_FALSE; }
			case MX_T_ENUMERATED : {}		MX_FALLTHROUGH
			case MX_T_INTEGER : {
				int64_t i64V = 0;
				if ( Integer( _ui32Node, i64V ) && i64V >= -1000000000 && i64V <= 1000000000 ) {
					std::wstring wsRet;
					if ( i64V < 0 ) { wsRet.push_back( L'-' ); }
					AppendDec( wsRet, uint64_t( i64V < 0 ? -i64V : i64V ), 1 );
					return wsRet;
				}
				std::wstring wsRet = Hex( pui8C, std::min<size_t>( sLen, 32 ), 0 );
				if ( sLen > 32 ) { wsRet.push_back( wchar_t( 0x2026 ) ); }
				return wsRet;
			}
			case MX_T_OID : {
				const uint32_t ui32Oid = Oid( _ui32Node );
				const std::wstring wsDotted = OidText( _ui32Node );
				return ui32Oid != MX_OID_UNKNOWN ? (OidName( ui32Oid ) + _DEC_WS_E1E89EA7___ + wsDotted + std::wstring( 1, L')' )) : wsDotted;
			}
			case MX_T_UTC_TIME : {}		MX_FALLTHROUGH
			case MX_T_GENERALIZED_TIME : {
				int64_t i64T = 0;
				return Time( _ui32Node, i64T ) ? TimeText( i64T ) : String( _ui32Node );
			}
			case MX_T_UTF8_STRING : {}		MX_FALLTHROUGH
			case MX_T_PRINTABLE_STRING : {}	MX_FALLTHROUGH
			case MX_T_T61_STRING : {}		MX_FALLTHROUGH
			case MX_T_IA5_STRING : {}		MX_FALLTHROUGH
			case MX_T_VISIBLE_STRING : {}	MX_FALLTHROUGH
			case MX_T_UNIVERSAL_STRING : {}	MX_FALLTHROUGH
			case MX_T_BMP_STRING : {
				std::wstring wsRet = String( _ui32Node );
				if ( wsRet.size() > 120 ) {
					wsRet.resize( 120 );
					wsRet.push_back( wchar_t( 0x2026 ) );
				}
				return wsRet;
			}
			case MX_T_NULL : { return std::wstring(); }
			default : {
				if ( nNode.bEncapsulated || !sLen ) { return std::wstring(); }
				std::wstring wsRet = Hex( pui8C, std::min<size_t>( sLen, 24 ), L' ' );
				if ( sLen > 24 ) { wsRet.push_back( wchar_t( 0x2026 ) ); }
				return wsRet;
			}
		}
	}

	/**
	 * Gets the name of an object identifier.
	 *
	 * \param _ui32Oid The OID (MX_OID).
	 * \return Returns the name.
	 **/
	std::wstring CAsn1::OidName( uint32_t _ui32Oid ) {
		switch ( _ui32Oid ) {
			case MX_OID_RSA : { return _DEC_WS_00345C5D_RSA; }
			case MX_OID_MD5_RSA : { return _DEC_WS_FCFF2E93_md5WithRSAEncryption; }
			case MX_OID_SHA1_RSA : { return _DEC_WS_FF550210_sha1WithRSAEncryption; }
			case MX_OID_SHA256_RSA : { return _DEC_WS_3CDCB63A_sha256WithRSAEncryption; }
			case MX_OID_SHA384_RSA : { return _DEC_WS_6B4476C0_sha384WithRSAEncryption; }
			case MX_OID_SHA512_RSA : { return _DEC_WS_3F58CA4D_sha512WithRSAEncryption; }
			case MX_OID_RSA_PSS : { return _DEC_WS_50272EC3_RSASSA_PSS; }
			case MX_OID_EC_PUBLIC_KEY : { return _DEC_WS_D8988232_EC_public_key; }
			case MX_OID_ECDSA_SHA1 : { return _DEC_WS_618BF555_ecdsa_with_SHA1; }
			case MX_OID_ECDSA_SHA256 : { return _DEC_WS_240F3580_ecdsa_with_SHA256; }
			case MX_OID_ECDSA_SHA384 : { return _DEC_WS_7E6D40D6_ecdsa_with_SHA384; }
			case MX_OID_ECDSA_SHA512 : { return _DEC_WS_42412218_ecdsa_with_SHA512; }
			case MX_OID_P256 : { return _DEC_WS_3A780877_NIST_P_256; }
			case MX_OID_P384 : { return _DEC_WS_601A7D21_NIST_P_384; }
			case MX_OID_P521 : { return _DEC_WS_EE121D96_NIST_P_521; }
			case MX_OID_DSA : { return _DEC_WS_189F839F_DSA; }
			case MX_OID_DSA_SHA1 : { return _DEC_WS_3829E1AA_dsa_with_SHA1; }
			case MX_OID_MD5 : { return _DEC_WS_45A589A3_MD5; }
			case MX_OID_SHA1 : { return _DEC_WS_E79D8FF6_SHA_1; }
			case MX_OID_SHA256 : { return _DEC_WS_11F5C49E_SHA_256; }
			case MX_OID_SHA384 : { return _DEC_WS_4B97B1C8_SHA_384; }
			case MX_OID_SHA512 : { return _DEC_WS_77BBD306_SHA_512; }
			case MX_OID_SHA224 : { return _DEC_WS_B0BA3375_SHA_224; }
			case MX_OID_DATA : { return _DEC_WS_ADF3F363_data; }
			case MX_OID_SIGNED_DATA : { return _DEC_WS_179D332D_signedData; }
			case MX_OID_CONTENT_TYPE : { return _DEC_WS_D46CB718_contentType; }
			case MX_OID_MESSAGE_DIGEST : { return _DEC_WS_7F20B6F3_messageDigest; }
			case MX_OID_SIGNING_TIME : { return _DEC_WS_35F6D066_signingTime; }
			case MX_OID_COUNTER_SIGNATURE : { return _DEC_WS_4E5EBD80_counterSignature; }
			case MX_OID_TST_INFO : { return _DEC_WS_CF4EC63D_id_ct_TSTInfo; }
			case MX_OID_SIGNING_CERTIFICATE : { return _DEC_WS_7B80BAA1_signingCertificate; }
			case MX_OID_SIGNING_CERTIFICATE_V2 : { return _DEC_WS_F9471517_signingCertificateV2; }
			case MX_OID_SMIME_CAPABILITIES : { return _DEC_WS_ACA25F4D_smimeCapabilities; }
			case MX_OID_CMS_ALGORITHM_PROTECTION : { return _DEC_WS_A527C962_cmsAlgorithmProtection; }
			case MX_OID_SPC_INDIRECT_DATA : { return _DEC_WS_8A1250BC_SPC_INDIRECT_DATA; }
			case MX_OID_SPC_PE_IMAGE_DATA : { return _DEC_WS_8E336D78_SPC_PE_IMAGE_DATA; }
			case MX_OID_SPC_SP_OPUS_INFO : { return _DEC_WS_2234B33E_SPC_SP_OPUS_INFO; }
			case MX_OID_SPC_STATEMENT_TYPE : { return _DEC_WS_EBAFDC82_SPC_STATEMENT_TYPE; }
			case MX_OID_SPC_INDIVIDUAL : { return _DEC_WS_B460A450_Individual_code_signing; }
			case MX_OID_SPC_COMMERCIAL : { return _DEC_WS_B8553226_Commercial_code_signing; }
			case MX_OID_SPC_NESTED_SIGNATURE : { return _DEC_WS_289DD87D_Nested_signature; }
			case MX_OID_SPC_RFC3161 : { return _DEC_WS_90CA8561_RFC_3161_timestamp; }
			case MX_OID_SPC_SIPINFO : { return _DEC_WS_86F73693_SPC_SIPINFO; }
			case MX_OID_SPC_CAB_DATA : { return _DEC_WS_977728C6_SPC_CAB_DATA; }
			case MX_OID_SPC_LINK : { return _DEC_WS_8FAC497A_SPC_LINK; }
			case MX_OID_CTL : { return _DEC_WS_2C14FDD5_Certificate_trust_list; }
			case MX_OID_CATALOG_LIST : { return _DEC_WS_52CEE488_Catalog_list; }
			case MX_OID_CATALOG_LIST_MEMBER : { return _DEC_WS_92FAD1AB_Catalog_list_member; }
			case MX_OID_CATALOG_LIST_MEMBER2 : { return _DEC_WS_FFE0E9D2_Catalog_list_member__v2_; }
			case MX_OID_CAT_NAME_VALUE : { return _DEC_WS_5DC5EB6E_Catalog_name_value; }
			case MX_OID_CAT_MEMBER_INFO : { return _DEC_WS_2D6D232A_Catalog_member_info; }
			case MX_OID_CAT_MEMBER_INFO2 : { return _DEC_WS_C408B2DE_Catalog_member_info__v2_; }
			case MX_OID_MS_PLATFORM_MANIFEST : { return _DEC_WS_15E95747_Platform_manifest_binary_ID; }
			case MX_OID_MS_SEAL : { return _DEC_WS_017501CB_Microsoft_seal; }
			case MX_OID_CN : { return _DEC_WS_13A59E5E_Common_name; }
			case MX_OID_SURNAME : { return _DEC_WS_28CBA293_Surname; }
			case MX_OID_SERIAL_NUMBER : { return _DEC_WS_A4CA65D5_Serial_number; }
			case MX_OID_C : { return _DEC_WS_9CCEF0FA_Country; }
			case MX_OID_L : { return _DEC_WS_18A0DAB0_Locality; }
			case MX_OID_ST : { return _DEC_WS_44470754_State_or_province; }
			case MX_OID_STREET : { return _DEC_WS_F742D6EE_Street; }
			case MX_OID_O : { return _DEC_WS_D9DFB884_Organization; }
			case MX_OID_OU : { return _DEC_WS_299CEA27_Organizational_unit; }
			case MX_OID_TITLE : { return _DEC_WS_EAF7576F_Title; }
			case MX_OID_BUSINESS_CATEGORY : { return _DEC_WS_0FC529A9_Business_category; }
			case MX_OID_POSTAL_CODE : { return _DEC_WS_17861BBF_Postal_code; }
			case MX_OID_GIVEN_NAME : { return _DEC_WS_50C55831_Given_name; }
			case MX_OID_EMAIL : { return _DEC_WS_39A5606D_E_mail_address; }
			case MX_OID_DC : { return _DEC_WS_BFF3D671_Domain_component; }
			case MX_OID_JURISDICTION_C : { return _DEC_WS_D53C1910_Jurisdiction_country; }
			case MX_OID_JURISDICTION_ST : { return _DEC_WS_A837AB3F_Jurisdiction_state; }
			case MX_OID_JURISDICTION_L : { return _DEC_WS_5836233F_Jurisdiction_locality; }
			case MX_OID_SKI : { return _DEC_WS_7F6BE905_Subject_key_identifier; }
			case MX_OID_KEY_USAGE : { return _DEC_WS_4A501E08_Key_usage; }
			case MX_OID_SAN : { return _DEC_WS_5E74DF10_Subject_alternative_name; }
			case MX_OID_BASIC_CONSTRAINTS : { return _DEC_WS_6A1D1215_Basic_constraints; }
			case MX_OID_CRL_DP : { return _DEC_WS_1645FFF6_CRL_distribution_points; }
			case MX_OID_CERT_POLICIES : { return _DEC_WS_C3548F37_Certificate_policies; }
			case MX_OID_AKI : { return _DEC_WS_CEB91B8F_Authority_key_identifier; }
			case MX_OID_EKU : { return _DEC_WS_792344C7_Extended_key_usage; }
			case MX_OID_AIA : { return _DEC_WS_A5CA045E_Authority_information_access; }
			case MX_OID_EKU_SERVER_AUTH : { return _DEC_WS_32B81421_Server_authentication; }
			case MX_OID_EKU_CLIENT_AUTH : { return _DEC_WS_1A6BB79B_Client_authentication; }
			case MX_OID_EKU_CODE_SIGNING : { return _DEC_WS_A5B43E12_Code_signing; }
			case MX_OID_EKU_EMAIL : { return _DEC_WS_4A7AC2D8_Secure_e_mail; }
			case MX_OID_EKU_TIME_STAMPING : { return _DEC_WS_C1A034FD_Time_stamping; }
			case MX_OID_EKU_OCSP_SIGNING : { return _DEC_WS_C2B1725F_OCSP_signing; }
			case MX_OID_EKU_ANY : { return _DEC_WS_33F2384D_Any_purpose; }
			case MX_OID_EKU_MS_LIFETIME : { return _DEC_WS_9C185746_Lifetime_signing; }
			case MX_OID_EKU_MS_KERNEL_MODE : { return _DEC_WS_A45AC727_Kernel_mode_code_signing; }
			case MX_OID_EKU_MS_WHQL : { return _DEC_WS_E920FCD7_Windows_Hardware_Driver_Verification; }
			case MX_OID_EKU_MS_SYSTEM_COMPONENT : { return _DEC_WS_68B2CD8C_Windows_System_Component_Verification; }
			case MX_OID_EKU_MS_EARLY_LAUNCH : { return _DEC_WS_B2DA65DD_Early_Launch_Antimalware_Driver; }
			case MX_OID_EKU_MS_DOCUMENT_SIGNING : { return _DEC_WS_36727CD7_Document_signing; }
			case MX_OID_EKU_MS_TIMESTAMP : { return _DEC_WS_F5D93A52_Microsoft_time_stamping; }
			case MX_OID_EKU_MS_HAL : { return _DEC_WS_A98D5EFA_HAL_extension; }
			case MX_OID_EKU_MS_PROTECTED_PROCESS : { return _DEC_WS_10CA4B96_Protected_Process_Light_verification; }
			default : { return _DEC_WS_629B9E5B_Unknown; }
		}
	}

	/**
	 * Gets the short attribute name used in distinguished names.
	 *
	 * \param _ui32Oid The OID (MX_OID).
	 * \return Returns the short name (for example "CN"), or an empty string.
	 **/
	std::wstring CAsn1::AttributeShortName( uint32_t _ui32Oid ) {
		switch ( _ui32Oid ) {
			case MX_OID_CN : { return _DEC_WS_0BE962AE_CN; }
			case MX_OID_SURNAME : { return _DEC_WS_412B70FF_SN; }
			case MX_OID_SERIAL_NUMBER : { return _DEC_WS_E9C9BC18_SERIALNUMBER; }
			case MX_OID_C : { return _DEC_WS_3DD7FFA7_C; }
			case MX_OID_L : { return _DEC_WS_AD68E236_L; }
			case MX_OID_ST : { return _DEC_WS_2060EFC3_S; }
			case MX_OID_STREET : { return _DEC_WS_0016145E_STREET; }
			case MX_OID_O : { return _DEC_WS_3461B38C_O; }
			case MX_OID_OU : { return _DEC_WS_2D39E44E_OU; }
			case MX_OID_TITLE : { return _DEC_WS_BE047A60_T; }
			case MX_OID_BUSINESS_CATEGORY : { return _DEC_WS_D64121A7_businessCategory; }
			case MX_OID_POSTAL_CODE : { return _DEC_WS_8AB5C409_PostalCode; }
			case MX_OID_GIVEN_NAME : { return _DEC_WS_3ABA3BBE_G; }
			case MX_OID_EMAIL : { return _DEC_WS_D4B45A92_E; }
			case MX_OID_DC : { return _DEC_WS_3A1988D4_DC; }
			case MX_OID_JURISDICTION_C : { return _DEC_WS_1C10C99D_jurisdictionC; }
			case MX_OID_JURISDICTION_ST : { return _DEC_WS_7A649701_jurisdictionST; }
			case MX_OID_JURISDICTION_L : { return _DEC_WS_8CAFD40C_jurisdictionL; }
			default : { return std::wstring(); }
		}
	}

	/**
	 * Gets the DER content of a known object identifier.
	 *
	 * \param _ui32Oid The OID (MX_OID).
	 * \return Returns the content bytes.
	 **/
	std::vector<uint8_t> CAsn1::OidBytes( uint32_t _ui32Oid ) {
		const MX_OID_DEF * podDef = FindOid( _ui32Oid );
		if ( !podDef ) { return std::vector<uint8_t>(); }
		return std::vector<uint8_t>( podDef->ui8Bytes, podDef->ui8Bytes + podDef->ui8Len );
	}

	/**
	 * Formats a time in seconds since 1970 as "YYYY-MM-DD hh:mm:ss UTC".
	 *
	 * \param _i64Unix The time.
	 * \return Returns the text.
	 **/
	std::wstring CAsn1::TimeText( int64_t _i64Unix ) {
		int64_t i64Days = _i64Unix >= 0 ? _i64Unix / 86400 : -((-_i64Unix + 86399) / 86400);
		int64_t i64Secs = _i64Unix - i64Days * 86400;
		i64Days += 719468;
		const int64_t i64Era = (i64Days >= 0 ? i64Days : i64Days - 146096) / 146097;
		const uint32_t ui32Doe = uint32_t( i64Days - i64Era * 146097 );
		const uint32_t ui32Yoe = (ui32Doe - ui32Doe / 1460 + ui32Doe / 36524 - ui32Doe / 146096) / 365;
		int64_t i64Y = int64_t( ui32Yoe ) + i64Era * 400;
		const uint32_t ui32Doy = ui32Doe - (365 * ui32Yoe + ui32Yoe / 4 - ui32Yoe / 100);
		const uint32_t ui32Mp = (5 * ui32Doy + 2) / 153;
		const uint32_t ui32D = ui32Doy - (153 * ui32Mp + 2) / 5 + 1;
		const uint32_t ui32M = ui32Mp < 10 ? ui32Mp + 3 : ui32Mp - 9;
		i64Y += ui32M <= 2 ? 1 : 0;
		std::wstring wsRet;
		if ( i64Y < 0 ) { return _DEC_WS_E1EC0FDB_Invalid_time; }
		AppendDec( wsRet, uint64_t( i64Y ), 4 );
		wsRet.push_back( L'-' );
		AppendDec( wsRet, ui32M, 2 );
		wsRet.push_back( L'-' );
		AppendDec( wsRet, ui32D, 2 );
		wsRet.push_back( L' ' );
		AppendDec( wsRet, uint64_t( i64Secs / 3600 ), 2 );
		wsRet.push_back( L':' );
		AppendDec( wsRet, uint64_t( (i64Secs / 60) % 60 ), 2 );
		wsRet.push_back( L':' );
		AppendDec( wsRet, uint64_t( i64Secs % 60 ), 2 );
		return wsRet + _DEC_WS_DA031403__UTC;
	}

	/**
	 * Formats bytes as uppercase hexadecimal.
	 *
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes.
	 * \param _wcSeparator The separator between bytes, or 0 for none.
	 * \return Returns the text.
	 **/
	std::wstring CAsn1::Hex( const uint8_t * _pui8Data, size_t _sSize, wchar_t _wcSeparator ) {
		std::wstring wsRet;
		if ( !_pui8Data ) { return wsRet; }
		wsRet.reserve( _sSize * 3 );
		for ( size_t I = 0; I < _sSize; ++I ) {
			if ( I && _wcSeparator ) { wsRet.push_back( _wcSeparator ); }
			const uint32_t ui32Hi = _pui8Data[I] >> 4, ui32Lo = _pui8Data[I] & 0xF;
			wsRet.push_back( wchar_t( ui32Hi < 10 ? L'0' + ui32Hi : L'A' + (ui32Hi - 10) ) );
			wsRet.push_back( wchar_t( ui32Lo < 10 ? L'0' + ui32Lo : L'A' + (ui32Lo - 10) ) );
		}
		return wsRet;
	}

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
	bool CAsn1::ParseRange( uint64_t _ui64Start, uint64_t _ui64End, uint32_t _ui32Parent, uint32_t _ui32Depth, bool _bIndefinite, uint64_t &_ui64Used ) {
		_ui64Used = 0;
		if ( _ui32Depth > m_ui32MaxDepth ) { return Fail( _DEC_WS_E7C35C9D_The_ASN_1_nesting_is_deeper_than_the_limit_, _ui64Start ); }
		m_ui32Deepest = std::max( m_ui32Deepest, _ui32Depth );
		uint64_t ui64Pos = _ui64Start;
		uint32_t ui32Prev = MX_NONE;
		while ( ui64Pos < _ui64End ) {
			if ( _bIndefinite && ui64Pos + 2 <= _ui64End && m_vData[size_t( ui64Pos )] == 0 && m_vData[size_t( ui64Pos + 1 )] == 0 ) {
				_ui64Used = ui64Pos + 2 - _ui64Start;
				return true;
			}
			if ( _ui32Parent == MX_NONE && m_vData[size_t( ui64Pos )] == 0 ) {
				bool bZeros = true;
				for ( uint64_t I = ui64Pos; I < _ui64End && bZeros; ++I ) { bZeros = m_vData[size_t( I )] == 0; }
				if ( bZeros ) { break; }
			}
			if ( m_vNodes.size() >= m_sMaxNodes ) { return Fail( _DEC_WS_7E9E66DB_The_ASN_1_data_has_more_elements_than_the_limit_, ui64Pos ); }
			MX_NODE nNode;
			nNode.ui64Offset = ui64Pos;
			nNode.ui16Depth = uint16_t( std::min<uint32_t>( _ui32Depth, 0xFFFF ) );
			nNode.ui32Parent = _ui32Parent;
			uint64_t ui64P = ui64Pos;
			const uint8_t ui8Id = m_vData[size_t( ui64P++ )];
			nNode.ui8Class = uint8_t( ui8Id >> 6 );
			nNode.bConstructed = (ui8Id & 0x20) != 0;
			uint32_t ui32Tag = ui8Id & 0x1F;
			if ( ui32Tag == 0x1F ) {
				ui32Tag = 0;
				uint32_t ui32Bytes = 0;
				while ( true ) {
					if ( ui64P >= _ui64End ) { return Fail( _DEC_WS_15DC9AEB_A_tag_runs_past_the_end_of_the_data_, ui64Pos ); }
					const uint8_t ui8B = m_vData[size_t( ui64P++ )];
					ui32Tag = (ui32Tag << 7) | (ui8B & 0x7F);
					if ( ++ui32Bytes > 4 ) { return Fail( _DEC_WS_48EFCFDD_A_tag_number_is_too_large_, ui64Pos ); }
					if ( !(ui8B & 0x80) ) { break; }
				}
			}
			nNode.ui32Tag = ui32Tag;
			if ( ui64P >= _ui64End ) { return Fail( _DEC_WS_0E39F7BA_A_length_runs_past_the_end_of_the_data_, ui64Pos ); }
			const uint8_t ui8Len = m_vData[size_t( ui64P++ )];
			uint64_t ui64Len = 0;
			if ( ui8Len == 0x80 ) {
				if ( !nNode.bConstructed ) { return Fail( _DEC_WS_4BC53482_A_primitive_element_has_an_indefinite_length_, ui64Pos ); }
				nNode.bIndefinite = true;
			}
			else if ( ui8Len & 0x80 ) {
				const uint32_t ui32N = ui8Len & 0x7F;
				if ( ui32N > 8 || ui32N == 0x7F ) { return Fail( _DEC_WS_91F8E035_A_length_field_is_too_large_, ui64Pos ); }
				for ( uint32_t I = 0; I < ui32N; ++I ) {
					if ( ui64P >= _ui64End ) { return Fail( _DEC_WS_0E39F7BA_A_length_runs_past_the_end_of_the_data_, ui64Pos ); }
					ui64Len = (ui64Len << 8) | m_vData[size_t( ui64P++ )];
				}
			}
			else { ui64Len = ui8Len; }
			nNode.ui32Header = uint32_t( ui64P - ui64Pos );
			if ( !nNode.bIndefinite && ui64Len > _ui64End - ui64P ) { return Fail( _DEC_WS_3A9C9074_An_element_extends_past_the_end_of_its_container_, ui64Pos ); }
			const uint32_t ui32Index = uint32_t( m_vNodes.size() );
			nNode.ui64Length = ui64Len;
			m_vNodes.push_back( nNode );
			if ( ui32Prev != MX_NONE ) { m_vNodes[ui32Prev].ui32Next = ui32Index; }
			else if ( _ui32Parent != MX_NONE ) { m_vNodes[_ui32Parent].ui32FirstChild = ui32Index; }
			if ( _ui32Parent != MX_NONE ) { ++m_vNodes[_ui32Parent].ui32Children; }
			ui32Prev = ui32Index;
			uint64_t ui64Elem = 0;
			if ( nNode.bConstructed ) {
				uint64_t ui64ChildUsed = 0;
				if ( !ParseRange( ui64P, nNode.bIndefinite ? _ui64End : ui64P + ui64Len, ui32Index, _ui32Depth + 1, nNode.bIndefinite, ui64ChildUsed ) ) { return false; }
				if ( nNode.bIndefinite ) {
					if ( ui64ChildUsed < 2 ) { return Fail( _DEC_WS_7F90DC60_An_indefinite_length_element_has_no_end_of_contents_marker_, ui64Pos ); }
					m_vNodes[ui32Index].ui64Length = ui64ChildUsed - 2;
					ui64Elem = nNode.ui32Header + ui64ChildUsed;
				}
				else { ui64Elem = nNode.ui32Header + ui64Len; }
			}
			else {
				ui64Elem = nNode.ui32Header + ui64Len;
				if ( nNode.ui8Class == MX_CL_UNIVERSAL && nNode.ui32Tag == MX_T_OCTET_STRING && LooksEncapsulated( ui64P, ui64P + ui64Len ) ) {
					const size_t sSaved = m_vNodes.size();
					uint64_t ui64ChildUsed = 0;
					const std::wstring wsSavedError = m_wsError;
					if ( ParseRange( ui64P, ui64P + ui64Len, ui32Index, _ui32Depth + 1, false, ui64ChildUsed ) && m_vNodes.size() > sSaved ) { m_vNodes[ui32Index].bEncapsulated = true; }
					else {
						m_vNodes.resize( sSaved );
						m_vNodes[ui32Index].ui32FirstChild = MX_NONE;
						m_vNodes[ui32Index].ui32Children = 0;
						m_wsError = wsSavedError;
					}
				}
			}
			ui64Pos += ui64Elem;
			if ( _ui32Parent == MX_NONE ) { m_ui64Consumed = ui64Pos; }
		}
		if ( _bIndefinite ) { return Fail( _DEC_WS_7F90DC60_An_indefinite_length_element_has_no_end_of_contents_marker_, _ui64Start ); }
		_ui64Used = ui64Pos - _ui64Start;
		return true;
	}

	/**
	 * Checks whether a primitive string holds exactly one DER element (so it can be shown as encapsulated content).
	 *
	 * \param _ui64Start The start of the content.
	 * \param _ui64End The end of the content.
	 * \return Returns true if the content looks like DER.
	 **/
	bool CAsn1::LooksEncapsulated( uint64_t _ui64Start, uint64_t _ui64End ) const {
		if ( _ui64End - _ui64Start < 2 ) { return false; }
		const uint8_t ui8Id = m_vData[size_t( _ui64Start )];
		if ( ui8Id != 0x30 && ui8Id != 0x31 ) { return false; }
		uint64_t ui64P = _ui64Start + 1;
		const uint8_t ui8Len = m_vData[size_t( ui64P++ )];
		uint64_t ui64Len = 0;
		if ( ui8Len & 0x80 ) {
			const uint32_t ui32N = ui8Len & 0x7F;
			if ( !ui32N || ui32N > 4 || ui64P + ui32N > _ui64End ) { return false; }
			for ( uint32_t I = 0; I < ui32N; ++I ) { ui64Len = (ui64Len << 8) | m_vData[size_t( ui64P++ )]; }
		}
		else { ui64Len = ui8Len; }
		return ui64P + ui64Len == _ui64End;
	}

	/**
	 * Sets the error if none is set.
	 *
	 * \param _wsError The error.
	 * \param _ui64Offset The offset.
	 * \return Returns false.
	 **/
	bool CAsn1::Fail( const std::wstring &_wsError, uint64_t _ui64Offset ) {
		if ( m_wsError.empty() ) {
			m_wsError = _wsError;
			m_ui64ErrorOffset = _ui64Offset;
		}
		return false;
	}

}	// namespace mx
