#include "MXBookmarks.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace mx {

	// == Functions.
	/**
	 * Gets the name of a data type, as data types are named everywhere else.
	 *
	 * \param _ui32Type The type (a CUtilities::MX_DATA_TYPES value).
	 * \param _bDetails If true, the sizes and ranges are added if the data-type options ask for them.
	 * \return Returns the name.
	 **/
	CSecureWString CBookmarks::TypeName( uint32_t _ui32Type, bool _bDetails ) {
		if ( !ValidType( _ui32Type ) ) { return CSecureWString(); }
		try {
			std::wstring wsName;
			const DWORD dwOptions = _bDetails ? CUtilities::Options.dwDataTypeOptions : (CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_CODENAMES);
			CUtilities::PrintDataType( wsName, static_cast<CUtilities::MX_DATA_TYPES>(_ui32Type), dwOptions );
			return CSecureWString( wsName );
		}
		catch ( ... ) { return CSecureWString(); }
	}

	/**
	 * Gets the name of the type of a bookmark, with its array size ("uint32_t[4]").
	 *
	 * \param _bBookmark The bookmark.
	 * \return Returns the text.
	 **/
	CSecureWString CBookmarks::TypeText( const MX_BOOKMARK &_bBookmark ) {
		CSecureWString swsText;
		try {
			swsText = TypeName( _bBookmark.ui32Type );
			if ( _bBookmark.ui32ArraySize ) {
				swsText.push_back( L'[' );
				swsText += std::to_wstring( _bBookmark.ui32ArraySize );
				swsText.push_back( L']' );
			}
		}
		catch ( ... ) {}
		return swsText;
	}

	/**
	 * Gets the size of one element of a type.
	 *
	 * \param _ui32Type The type (a CUtilities::MX_DATA_TYPES value).
	 * \return Returns the size in bytes.
	 **/
	uint32_t CBookmarks::TypeSize( uint32_t _ui32Type ) {
		if ( !ValidType( _ui32Type ) ) { return 1; }
		const DWORD dwSize = CUtilities::DataTypeSize( static_cast<CUtilities::MX_DATA_TYPES>(_ui32Type) );
		return (dwSize >= 1 && dwSize <= 8) ? uint32_t( dwSize ) : 1;
	}

	/**
	 * Describes the value of a bookmark ("1, 2, 3, 4"), showing at most a few elements.  8-bit values that are printable
	 *	characters are followed by the character ("57 '9'").
	 *
	 * \param _bBookmark The bookmark.
	 * \param _vData The bytes of the bookmark (as many as could be read).
	 * \return Returns the description.
	 **/
	CSecureWString CBookmarks::ValueText( const MX_BOOKMARK &_bBookmark, const std::vector<uint8_t> &_vData ) {
		CSecureWString swsText;
		if ( !ValidType( _bBookmark.ui32Type ) ) { return swsText; }
		try {
			const CUtilities::MX_DATA_TYPES dtType = static_cast<CUtilities::MX_DATA_TYPES>(_bBookmark.ui32Type);
			const size_t sElem = TypeSize( _bBookmark.ui32Type );
			const size_t sWanted = _bBookmark.ui32ArraySize ? _bBookmark.ui32ArraySize : 1;
			const size_t sCount = std::min<size_t>( sWanted, _vData.size() / sElem );
			const size_t sShown = std::min<size_t>( sCount, 8 );
			for ( size_t I = 0; I < sShown; ++I ) {
				if ( I ) {
					swsText.push_back( L',' );
					swsText.push_back( L' ' );
				}
				CUtilities::MX_DATA_TYPE dtValue;
				dtValue.u.UInt64 = 0;
				dtValue.dtType = dtType;
				uint8_t ui8Bytes[8] = {};
				std::memcpy( ui8Bytes, _vData.data() + I * sElem, sElem );
				if ( _bBookmark.bBigEndian ) { std::reverse( ui8Bytes, ui8Bytes + sElem ); }
				std::memcpy( &dtValue.u, ui8Bytes, sElem );
				CSecureWString swsValue;
				CUtilities::DataTypeToString( &dtValue, dtType, swsValue );
				swsText += swsValue;
				if ( sElem == 1 && ui8Bytes[0] >= 0x20 && ui8Bytes[0] < 0x7F ) {
					swsText.push_back( L' ' );
					swsText.push_back( L'\'' );
					swsText.push_back( wchar_t( ui8Bytes[0] ) );
					swsText.push_back( L'\'' );
				}
			}
			if ( sShown < sWanted ) {
				if ( sShown ) {
					swsText.push_back( L',' );
					swsText.push_back( L' ' );
				}
				swsText.append( 3, L'.' );
			}
		}
		catch ( ... ) {}
		return swsText;
	}

	/**
	 * Finds the bookmark that covers an address (the last one if several do).
	 *
	 * \param _vBookmarks The bookmarks.
	 * \param _ui64Address The address.
	 * \return Returns the index of the bookmark or SIZE_MAX.
	 **/
	size_t CBookmarks::FindAt( const std::vector<MX_BOOKMARK> &_vBookmarks, uint64_t _ui64Address ) {
		for ( size_t I = _vBookmarks.size(); I--; ) {
			const MX_BOOKMARK & bThis = _vBookmarks[I];
			if ( _ui64Address >= bThis.ui64Start && _ui64Address - bThis.ui64Start < std::max<uint64_t>( bThis.ui64Size, 1 ) ) { return I; }
		}
		return SIZE_MAX;
	}

}	// namespace mx
