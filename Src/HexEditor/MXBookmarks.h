#pragma once
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "../Utilities/MXUtilities.h"

#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Bookmarks of the Hex Editor (Find -> Add/Edit Bookmark, Toggle Bookmark, etc.).  A bookmark marks a range of bytes with a
	 *	color; it has an optional name and a data type (with an optional array size) that decide its size and how its value is shown.
	 **/
	class CBookmarks {
	public :
		// == Types.
		/** A bookmark. */
		struct MX_BOOKMARK {
			CSecureWString											swsName;										/**< The name (may be empty). */
			uint64_t												ui64Start = 0;									/**< The first byte. */
			uint64_t												ui64Size = 1;									/**< The number of bytes. */
			uint32_t												ui32Type = CUtilities::MX_DT_UINT8;				/**< The data type (a CUtilities::MX_DATA_TYPES value). */
			uint32_t												ui32ArraySize = 0;								/**< The number of elements, or 0 if it is not an array. */
			bool													bMoveWithCursor = false;						/**< The bookmark moves to the caret whenever the caret moves. */
			bool													bCustomColor = false;							/**< crFore and crBack are used rather than the Bookmarks color. */
			COLORREF												crFore = RGB( 0x00, 0x00, 0x00 );				/**< The custom text color. */
			COLORREF												crBack = RGB( 0x80, 0xFF, 0xFF );				/**< The custom background color. */
			bool													bBigEndian = false;								/**< The value is big-endian. */
		};


		// == Functions.
		/**
		 * Determines whether a number is a data type a bookmark can have.
		 *
		 * \param _ui32Type The type.
		 * \return Returns true if the type is a CUtilities::MX_DATA_TYPES value other than MX_DT_VOID.
		 **/
		static bool													ValidType( uint32_t _ui32Type ) { return _ui32Type < CUtilities::MX_DT_VOID; }

		/**
		 * Gets the name of a data type, as data types are named everywhere else.
		 *
		 * \param _ui32Type The type (a CUtilities::MX_DATA_TYPES value).
		 * \param _bDetails If true, the sizes and ranges are added if the data-type options ask for them.
		 * \return Returns the name.
		 **/
		static CSecureWString										TypeName( uint32_t _ui32Type, bool _bDetails = false );

		/**
		 * Gets the name of the type of a bookmark, with its array size ("uint32_t[4]").
		 *
		 * \param _bBookmark The bookmark.
		 * \return Returns the text.
		 **/
		static CSecureWString										TypeText( const MX_BOOKMARK &_bBookmark );

		/**
		 * Gets the size of one element of a type.
		 *
		 * \param _ui32Type The type (a CUtilities::MX_DATA_TYPES value).
		 * \return Returns the size in bytes.
		 **/
		static uint32_t												TypeSize( uint32_t _ui32Type );

		/**
		 * Gets the number of bytes covered by a type and array size.
		 *
		 * \param _ui32Type The type (a CUtilities::MX_DATA_TYPES value).
		 * \param _ui32ArraySize The number of elements, or 0 if it is not an array.
		 * \return Returns the size in bytes.
		 **/
		static uint64_t												SizeOf( uint32_t _ui32Type, uint32_t _ui32ArraySize ) {
			return uint64_t( TypeSize( _ui32Type ) ) * (_ui32ArraySize ? _ui32ArraySize : 1);
		}

		/**
		 * Describes the value of a bookmark ("1, 2, 3, 4"), showing at most a few elements.  8-bit values that are printable
		 *	characters are followed by the character ("57 '9'").
		 *
		 * \param _bBookmark The bookmark.
		 * \param _vData The bytes of the bookmark (as many as could be read).
		 * \return Returns the description.
		 **/
		static CSecureWString										ValueText( const MX_BOOKMARK &_bBookmark, const std::vector<uint8_t> &_vData );

		/**
		 * Finds the bookmark that covers an address (the last one if several do).
		 *
		 * \param _vBookmarks The bookmarks.
		 * \param _ui64Address The address.
		 * \return Returns the index of the bookmark or SIZE_MAX.
		 **/
		static size_t												FindAt( const std::vector<MX_BOOKMARK> &_vBookmarks, uint64_t _ui64Address );
	};

}	// namespace mx
