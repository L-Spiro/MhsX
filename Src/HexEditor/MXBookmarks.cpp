#include "MXBookmarks.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <string>

namespace mx {

	// == Functions.
	/**
	 * Gets the name of a type ("uchar", "int", etc.).
	 *
	 * \param _ui32Type The type (an MX_TYPES value).
	 * \return Returns the name.
	 **/
	CSecureWString CBookmarks::TypeName( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_T_UCHAR : { return _DEC_WS_5AAA1021_uchar; }
			case MX_T_CHAR : { return _DEC_WS_8CFE579F_char; }
			case MX_T_USHORT : { return _DEC_WS_A3275A6E_ushort; }
			case MX_T_SHORT : { return _DEC_WS_8F2890A2_short; }
			case MX_T_UINT : { return _DEC_WS_96B58C11_uint; }
			case MX_T_INT : { return _DEC_WS_1451DAB1_int; }
			case MX_T_UINT64 : { return _DEC_WS_5EA60D91_uint64; }
			case MX_T_INT64 : { return _DEC_WS_72A9C75D_int64; }
			case MX_T_FLOAT : { return _DEC_WS_C9A55E95_float; }
			case MX_T_DOUBLE : { return _DEC_WS_DAE7F2EF_double; }
		}
		return CSecureWString();
	}

	/**
	 * Gets the size of one element of a type.
	 *
	 * \param _ui32Type The type (an MX_TYPES value).
	 * \return Returns the size in bytes.
	 **/
	uint32_t CBookmarks::TypeSize( uint32_t _ui32Type ) {
		switch ( _ui32Type ) {
			case MX_T_UCHAR : {}							MX_FALLTHROUGH
			case MX_T_CHAR : { return 1; }
			case MX_T_USHORT : {}							MX_FALLTHROUGH
			case MX_T_SHORT : { return 2; }
			case MX_T_UINT : {}								MX_FALLTHROUGH
			case MX_T_INT : {}								MX_FALLTHROUGH
			case MX_T_FLOAT : { return 4; }
			case MX_T_UINT64 : {}							MX_FALLTHROUGH
			case MX_T_INT64 : {}							MX_FALLTHROUGH
			case MX_T_DOUBLE : { return 8; }
		}
		return 1;
	}

	/**
	 * Describes the value of a bookmark ("uint[4] = 1, 2, 3, 4"), showing at most a few elements.
	 *
	 * \param _bBookmark The bookmark.
	 * \param _vData The bytes of the bookmark (as many as could be read).
	 * \return Returns the description.
	 **/
	CSecureWString CBookmarks::ValueText( const MX_BOOKMARK &_bBookmark, const std::vector<uint8_t> &_vData ) {
		CSecureWString swsText;
		try {
			swsText = TypeName( _bBookmark.ui32Type );
			if ( _bBookmark.ui32ArraySize ) {
				swsText.push_back( L'[' );
				swsText += std::to_wstring( _bBookmark.ui32ArraySize );
				swsText.push_back( L']' );
			}
			const size_t sElem = TypeSize( _bBookmark.ui32Type );
			const size_t sCount = std::min<size_t>( _bBookmark.ui32ArraySize ? _bBookmark.ui32ArraySize : 1, _vData.size() / sElem );
			if ( !sCount ) { return swsText; }
			swsText.push_back( L' ' );
			swsText.push_back( L'=' );
			swsText.push_back( L' ' );
			const size_t sShown = std::min<size_t>( sCount, 8 );
			for ( size_t I = 0; I < sShown; ++I ) {
				if ( I ) {
					swsText.push_back( L',' );
					swsText.push_back( L' ' );
				}
				uint8_t ui8Bytes[8] = {};
				std::memcpy( ui8Bytes, _vData.data() + I * sElem, sElem );
				if ( _bBookmark.bBigEndian ) { std::reverse( ui8Bytes, ui8Bytes + sElem ); }
				char cBuffer[64];
				std::to_chars_result tcrRes = { cBuffer, std::errc() };
				switch ( _bBookmark.ui32Type ) {
					case MX_T_UCHAR : { tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), ui8Bytes[0] ); break; }
					case MX_T_CHAR : { tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), int32_t( int8_t( ui8Bytes[0] ) ) ); break; }
					case MX_T_USHORT : {
						uint16_t ui16Val;
						std::memcpy( &ui16Val, ui8Bytes, sizeof( ui16Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), ui16Val );
						break;
					}
					case MX_T_SHORT : {
						int16_t i16Val;
						std::memcpy( &i16Val, ui8Bytes, sizeof( i16Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), i16Val );
						break;
					}
					case MX_T_UINT : {
						uint32_t ui32Val;
						std::memcpy( &ui32Val, ui8Bytes, sizeof( ui32Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), ui32Val );
						break;
					}
					case MX_T_INT : {
						int32_t i32Val;
						std::memcpy( &i32Val, ui8Bytes, sizeof( i32Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), i32Val );
						break;
					}
					case MX_T_UINT64 : {
						uint64_t ui64Val;
						std::memcpy( &ui64Val, ui8Bytes, sizeof( ui64Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), ui64Val );
						break;
					}
					case MX_T_INT64 : {
						int64_t i64Val;
						std::memcpy( &i64Val, ui8Bytes, sizeof( i64Val ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), i64Val );
						break;
					}
					case MX_T_FLOAT : {
						float fVal;
						std::memcpy( &fVal, ui8Bytes, sizeof( fVal ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), fVal );
						break;
					}
					case MX_T_DOUBLE : {
						double dVal;
						std::memcpy( &dVal, ui8Bytes, sizeof( dVal ) );
						tcrRes = std::to_chars( cBuffer, cBuffer + sizeof( cBuffer ), dVal );
						break;
					}
				}
				if ( tcrRes.ec == std::errc() ) {
					for ( const char * pcThis = cBuffer; pcThis < tcrRes.ptr; ++pcThis ) { swsText.push_back( wchar_t( static_cast<uint8_t>(*pcThis) ) ); }
				}
			}
			if ( sShown < sCount || sCount < (_bBookmark.ui32ArraySize ? _bBookmark.ui32ArraySize : 1) ) {
				swsText.push_back( L',' );
				swsText.push_back( L' ' );
				swsText.push_back( L'.' );
				swsText.push_back( L'.' );
				swsText.push_back( L'.' );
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
