#pragma once
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Bookmarks of the Hex Editor (Find -> Add/Edit Bookmark, Toggle Bookmark, etc.).  A bookmark marks a range of bytes with a
	 *	color; it has an optional name and a type (with an optional array size) that decide its size and how its value is shown.
	 **/
	class CBookmarks {
	public :
		// == Enumerations.
		/** The types of bookmarks. */
		enum MX_TYPES : uint32_t {
			MX_T_UCHAR,												/**< An unsigned 8-bit integer. */
			MX_T_CHAR,												/**< A signed 8-bit integer. */
			MX_T_USHORT,											/**< An unsigned 16-bit integer. */
			MX_T_SHORT,												/**< A signed 16-bit integer. */
			MX_T_UINT,												/**< An unsigned 32-bit integer. */
			MX_T_INT,												/**< A signed 32-bit integer. */
			MX_T_UINT64,											/**< An unsigned 64-bit integer. */
			MX_T_INT64,												/**< A signed 64-bit integer. */
			MX_T_FLOAT,												/**< A 32-bit floating-point number. */
			MX_T_DOUBLE,											/**< A 64-bit floating-point number. */
			MX_T_TOTAL
		};


		// == Types.
		/** A bookmark. */
		struct MX_BOOKMARK {
			CSecureWString											swsName;										/**< The name (may be empty). */
			uint64_t												ui64Start = 0;									/**< The first byte. */
			uint64_t												ui64Size = 1;									/**< The number of bytes. */
			uint32_t												ui32Type = MX_T_UCHAR;							/**< The type (an MX_TYPES value). */
			uint32_t												ui32ArraySize = 0;								/**< The number of elements, or 0 if it is not an array. */
			bool													bMoveWithCursor = false;						/**< The bookmark moves to the caret whenever the caret moves. */
			bool													bCustomColor = false;							/**< crFore and crBack are used rather than the Bookmarks color. */
			COLORREF												crFore = RGB( 0x00, 0x00, 0x00 );				/**< The custom text color. */
			COLORREF												crBack = RGB( 0x80, 0xFF, 0xFF );				/**< The custom background color. */
			bool													bBigEndian = false;								/**< The value is big-endian. */
		};


		// == Functions.
		/**
		 * Gets the name of a type ("uchar", "int", etc.).
		 *
		 * \param _ui32Type The type (an MX_TYPES value).
		 * \return Returns the name.
		 **/
		static CSecureWString										TypeName( uint32_t _ui32Type );

		/**
		 * Gets the size of one element of a type.
		 *
		 * \param _ui32Type The type (an MX_TYPES value).
		 * \return Returns the size in bytes.
		 **/
		static uint32_t												TypeSize( uint32_t _ui32Type );

		/**
		 * Gets the number of bytes covered by a type and array size.
		 *
		 * \param _ui32Type The type (an MX_TYPES value).
		 * \param _ui32ArraySize The number of elements, or 0 if it is not an array.
		 * \return Returns the size in bytes.
		 **/
		static uint64_t												SizeOf( uint32_t _ui32Type, uint32_t _ui32ArraySize ) {
			return uint64_t( TypeSize( _ui32Type ) ) * (_ui32ArraySize ? _ui32ArraySize : 1);
		}

		/**
		 * Describes the value of a bookmark ("uint[4] = 1, 2, 3, 4"), showing at most a few elements.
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
