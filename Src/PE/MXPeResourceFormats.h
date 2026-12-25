#pragma once

#include "../MXMhsX.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Decoders, encoders, and file converters for the standard Windows resource formats.  Every function works on byte buffers,
	 *	validates every offset and length, and never throws for malformed input (it returns false or a partial result instead).
	 *	Text is held in std::wstring as UTF-16 code units.
	 **/
	class CPeResourceFormats {
	public :
		// == Enumerations.
		/** The standard resource types. */
		enum MX_RESOURCE_TYPES : uint16_t {
			MX_RT_CURSOR												= 1,
			MX_RT_BITMAP												= 2,
			MX_RT_ICON													= 3,
			MX_RT_MENU													= 4,
			MX_RT_DIALOG												= 5,
			MX_RT_STRING												= 6,
			MX_RT_FONTDIR												= 7,
			MX_RT_FONT													= 8,
			MX_RT_ACCELERATOR											= 9,
			MX_RT_RCDATA												= 10,
			MX_RT_MESSAGETABLE											= 11,
			MX_RT_GROUP_CURSOR											= 12,
			MX_RT_GROUP_ICON											= 14,
			MX_RT_VERSION												= 16,
			MX_RT_DLGINCLUDE											= 17,
			MX_RT_PLUGPLAY												= 19,
			MX_RT_VXD													= 20,
			MX_RT_ANICURSOR												= 21,
			MX_RT_ANIICON												= 22,
			MX_RT_HTML													= 23,
			MX_RT_MANIFEST												= 24,
		};

		/** Text encodings. */
		enum MX_TEXT_ENCODING : uint32_t {
			MX_TE_UTF8,													/**< UTF-8 without a byte-order mark. */
			MX_TE_UTF8_BOM,												/**< UTF-8 with a byte-order mark. */
			MX_TE_UTF16LE,												/**< UTF-16 little endian with a byte-order mark. */
			MX_TE_UTF16LE_NOBOM,										/**< UTF-16 little endian without a byte-order mark. */
			MX_TE_UTF16BE,												/**< UTF-16 big endian with a byte-order mark. */
		};

		/** Inferred payload formats. */
		enum MX_DATA_FORMAT : uint32_t {
			MX_DF_EMPTY,												/**< No bytes. */
			MX_DF_BINARY,												/**< Unrecognized binary data. */
			MX_DF_TEXT,													/**< Plain text. */
			MX_DF_XML,													/**< XML. */
			MX_DF_JSON,													/**< JSON. */
			MX_DF_PE,													/**< An executable image (MZ). */
			MX_DF_PNG,													/**< A PNG image. */
			MX_DF_JPEG,													/**< A JPEG image. */
			MX_DF_GIF,													/**< A GIF image. */
			MX_DF_BMP,													/**< A BMP file. */
			MX_DF_ICO,													/**< An ICO file. */
			MX_DF_ZIP,													/**< A ZIP archive. */
			MX_DF_7Z,													/**< A 7-Zip archive. */
			MX_DF_RAR,													/**< A RAR archive. */
			MX_DF_GZIP,													/**< A gzip stream. */
			MX_DF_CAB,													/**< A cabinet file. */
		};


		// == Types.
		/** Information about an icon or cursor image (RT_ICON or RT_CURSOR). */
		struct MX_IMAGE_INFO {
			bool														bValid = false;								/**< True if the image header was understood. */
			bool														bPng = false;								/**< True for a PNG image. */
			uint32_t													ui32Width = 0;								/**< The width in pixels. */
			uint32_t													ui32Height = 0;								/**< The height in pixels (without the AND mask). */
			uint16_t													ui16BitCount = 0;							/**< The bits per pixel. */
			uint32_t													ui32Compression = 0;						/**< The DIB compression. */
			uint32_t													ui32Colors = 0;								/**< The palette entries. */
			bool														bAlpha = false;								/**< True if the image has an alpha channel. */
			bool														bMask = false;								/**< True if an AND mask follows the color data. */
			uint16_t													ui16HotX = 0;								/**< The hotspot (cursors). */
			uint16_t													ui16HotY = 0;								/**< The hotspot (cursors). */
		};

		/** An entry of an icon or cursor group (GRPICONDIRENTRY or the cursor equivalent). */
		struct MX_GROUP_ENTRY {
			uint32_t													ui32Width = 0;								/**< The width (0 in the file means 256 for icons). */
			uint32_t													ui32Height = 0;								/**< The height (the image height, not the doubled DIB height). */
			uint8_t														ui8Colors = 0;								/**< The palette colors (icons). */
			uint16_t													ui16Planes = 0;								/**< The planes. */
			uint16_t													ui16BitCount = 0;							/**< The bits per pixel. */
			uint32_t													ui32Bytes = 0;								/**< The size of the image resource. */
			uint16_t													ui16Id = 0;									/**< The ID of the RT_ICON or RT_CURSOR resource. */
		};

		/** An image read from an ICO or CUR file. */
		struct MX_ICO_IMAGE {
			uint32_t													ui32Width = 0;								/**< The width. */
			uint32_t													ui32Height = 0;								/**< The height. */
			uint8_t														ui8Colors = 0;								/**< The palette colors. */
			uint16_t													ui16PlanesOrHotX = 0;						/**< The planes (icons) or the hotspot X (cursors). */
			uint16_t													ui16BitCountOrHotY = 0;						/**< The bit count (icons) or the hotspot Y (cursors). */
			std::vector<uint8_t>										vData;										/**< The image data (a DIB or a PNG). */
		};

		/** Information about a DIB (RT_BITMAP). */
		struct MX_DIB_INFO {
			bool														bValid = false;								/**< True if the header was understood. */
			uint32_t													ui32HeaderSize = 0;							/**< The size of the header. */
			int32_t														i32Width = 0;								/**< The width. */
			int32_t														i32Height = 0;								/**< The height (negative for top-down). */
			uint16_t													ui16BitCount = 0;							/**< The bits per pixel. */
			uint32_t													ui32Compression = 0;						/**< The compression. */
			uint32_t													ui32ImageSize = 0;							/**< The declared size of the pixel data. */
			uint32_t													ui32PaletteEntries = 0;						/**< The palette entries actually present. */
			uint32_t													ui32MasksSize = 0;							/**< The size of the bit masks after a 40-byte header. */
			uint32_t													ui32BitsOffset = 0;							/**< The offset of the pixel data from the start of the DIB. */
			uint32_t													ui32Masks[4] = {};							/**< The red, green, blue, and alpha masks, when present. */
		};

		/** An accelerator. */
		struct MX_ACCEL {
			uint16_t													ui16Flags = 0;								/**< The flags. */
			uint16_t													ui16Key = 0;								/**< The key (a virtual key or a character). */
			uint16_t													ui16Id = 0;									/**< The command. */
		};

		/** A menu item. */
		struct MX_MENU_ITEM {
			uint32_t													ui32Level = 0;								/**< The nesting depth. */
			std::wstring												wsText;										/**< The text. */
			uint32_t													ui32Id = 0;									/**< The command. */
			uint32_t													ui32Type = 0;								/**< The type flags (MFT_*, or MF_* for standard menus). */
			uint32_t													ui32State = 0;								/**< The state flags (MFS_*, or MF_* for standard menus). */
			uint32_t													ui32HelpId = 0;								/**< The help ID of a popup (extended menus). */
			bool														bPopup = false;								/**< True if the item opens a submenu. */
			bool														bSeparator = false;							/**< True for a separator. */
		};

		/** A menu template. */
		struct MX_MENU {
			bool														bExtended = false;							/**< True for MENUEX templates. */
			uint32_t													ui32HelpId = 0;								/**< The help ID of the menu (extended menus). */
			std::vector<MX_MENU_ITEM>									vItems;										/**< The items, depth first. */
			bool														bTruncated = false;							/**< True if the template ended early. */
		};

		/** A string-or-ordinal field of a dialog template. */
		struct MX_SZ_OR_ORD {
			bool														bOrdinal = false;							/**< True if the field is an ordinal. */
			uint16_t													ui16Ordinal = 0;							/**< The ordinal. */
			std::wstring												wsText;										/**< The string. */
		};

		/** A dialog control. */
		struct MX_DIALOG_ITEM {
			uint32_t													ui32Style = 0;								/**< The window style. */
			uint32_t													ui32ExStyle = 0;							/**< The extended window style. */
			uint32_t													ui32HelpId = 0;								/**< The help ID (extended templates). */
			int16_t														i16X = 0;									/**< The position in dialog units. */
			int16_t														i16Y = 0;									/**< The position in dialog units. */
			int16_t														i16Cx = 0;									/**< The size in dialog units. */
			int16_t														i16Cy = 0;									/**< The size in dialog units. */
			uint32_t													ui32Id = 0;									/**< The control ID. */
			MX_SZ_OR_ORD												sooClass;									/**< The window class (an atom or a name). */
			MX_SZ_OR_ORD												sooTitle;									/**< The text (or a resource ordinal). */
			uint16_t													ui16ExtraBytes = 0;							/**< The size of the creation data. */
		};

		/** A dialog template. */
		struct MX_DIALOG {
			bool														bExtended = false;							/**< True for DLGTEMPLATEEX. */
			uint32_t													ui32Style = 0;								/**< The style. */
			uint32_t													ui32ExStyle = 0;							/**< The extended style. */
			uint32_t													ui32HelpId = 0;								/**< The help ID. */
			int16_t														i16X = 0;									/**< The position in dialog units. */
			int16_t														i16Y = 0;									/**< The position in dialog units. */
			int16_t														i16Cx = 0;									/**< The size in dialog units. */
			int16_t														i16Cy = 0;									/**< The size in dialog units. */
			MX_SZ_OR_ORD												sooMenu;									/**< The menu. */
			MX_SZ_OR_ORD												sooClass;									/**< The window class. */
			std::wstring												wsTitle;									/**< The caption. */
			bool														bFont = false;								/**< True if a font is specified. */
			uint16_t													ui16PointSize = 0;							/**< The font size. */
			uint16_t													ui16Weight = 0;								/**< The font weight. */
			uint8_t														ui8Italic = 0;								/**< True for italic. */
			uint8_t														ui8CharSet = 0;								/**< The character set. */
			std::wstring												wsFace;										/**< The typeface. */
			uint32_t													ui32DeclaredItems = 0;						/**< The number of controls the header declares. */
			std::vector<MX_DIALOG_ITEM>									vItems;										/**< The controls read. */
		};

		/** A node of a version resource. */
		struct MX_VERSION_NODE {
			std::wstring												wsKey;										/**< The key. */
			uint16_t													ui16Type = 0;								/**< 1 for text values, 0 for binary values. */
			uint16_t													ui16ValueLength = 0;						/**< The wValueLength field as stored. */
			std::vector<uint8_t>										vValue;										/**< The value bytes. */
			std::vector<MX_VERSION_NODE>								vChildren;									/**< The children. */
			bool														bDirty = false;								/**< True if the value was changed (wValueLength is recomputed). */
		};

		/** The fixed file information of a version resource. */
		struct MX_FIXED_VERSION {
			bool														bValid = false;								/**< True if VS_FIXEDFILEINFO was found. */
			uint32_t													ui32Values[13] = {};						/**< The 13 DWORDs of VS_FIXEDFILEINFO. */
		};

		/** A string of a StringFileInfo table. */
		struct MX_VERSION_STRING {
			std::wstring												wsTable;									/**< The table key (language and code page, such as 040904b0). */
			std::wstring												wsKey;										/**< The property. */
			std::wstring												wsValue;									/**< The value. */
		};

		/** A message of a message table. */
		struct MX_MESSAGE {
			uint32_t													ui32Id = 0;									/**< The ID. */
			std::wstring												wsText;										/**< The text. */
			bool														bUnicode = false;							/**< True if the entry is UTF-16. */
			uint16_t													ui16Length = 0;								/**< The size of the entry. */
			uint32_t													ui32Block = 0;								/**< The block that holds the entry. */
		};

		/** Settings read from a manifest. */
		struct MX_MANIFEST_INFO {
			std::wstring												wsExecutionLevel;							/**< requestedExecutionLevel level. */
			std::wstring												wsUiAccess;									/**< requestedExecutionLevel uiAccess. */
			std::wstring												wsIdentityName;								/**< The application's assemblyIdentity name. */
			std::wstring												wsIdentityVersion;							/**< The application's assemblyIdentity version. */
			std::wstring												wsDpiAware;									/**< The dpiAware element. */
			std::wstring												wsDpiAwareness;								/**< The dpiAwareness element. */
			std::wstring												wsLongPathAware;							/**< The longPathAware element. */
			std::vector<std::wstring>									vSupportedOs;								/**< The supportedOS declarations (names where known). */
			std::vector<std::wstring>									vDependencies;								/**< The dependent assemblies. */
		};


		// == Functions.
		/**
		 * Gets the name of a standard resource type.
		 *
		 * \param _ui16Type The type.
		 * \return Returns the name (such as "Icon Group"), or an empty string for unknown types.
		 **/
		static std::wstring												TypeName( uint16_t _ui16Type );

		/**
		 * Gets the RT_ constant of a standard resource type.
		 *
		 * \param _ui16Type The type.
		 * \return Returns the constant (such as "RT_GROUP_ICON"), or an empty string for unknown types.
		 **/
		static std::wstring												TypeConstant( uint16_t _ui16Type );

		/**
		 * Reads the header of an icon or cursor image.
		 *
		 * \param _vData The RT_ICON or RT_CURSOR payload.
		 * \param _bCursor True for RT_CURSOR (the payload starts with the hotspot).
		 * \return Returns the information.
		 **/
		static MX_IMAGE_INFO											ParseImage( const std::vector<uint8_t> &_vData, bool _bCursor );

		/**
		 * Reads an icon or cursor group.
		 *
		 * \param _vData The RT_GROUP_ICON or RT_GROUP_CURSOR payload.
		 * \param _bCursor True for RT_GROUP_CURSOR.
		 * \param _vEntries Receives the entries.
		 * \return Returns false if the header is malformed (the entries read so far are kept).
		 **/
		static bool														ParseGroup( const std::vector<uint8_t> &_vData, bool _bCursor, std::vector<MX_GROUP_ENTRY> &_vEntries );

		/**
		 * Writes an icon or cursor group.
		 *
		 * \param _vEntries The entries.
		 * \param _bCursor True for RT_GROUP_CURSOR.
		 * \return Returns the payload.
		 **/
		static std::vector<uint8_t>										BuildGroup( const std::vector<MX_GROUP_ENTRY> &_vEntries, bool _bCursor );

		/**
		 * Reads an ICO or CUR file.
		 *
		 * \param _vFile The file.
		 * \param _bCursor Receives true for a CUR file.
		 * \param _vImages Receives the images.
		 * \return Returns false if the file is not a valid ICO or CUR file.
		 **/
		static bool														ParseIcoFile( const std::vector<uint8_t> &_vFile, bool &_bCursor, std::vector<MX_ICO_IMAGE> &_vImages );

		/**
		 * Writes an ICO or CUR file.
		 *
		 * \param _vImages The images.
		 * \param _bCursor True for a CUR file.
		 * \return Returns the file.
		 **/
		static std::vector<uint8_t>										BuildIcoFile( const std::vector<MX_ICO_IMAGE> &_vImages, bool _bCursor );

		/**
		 * Creates the group entry that describes an image.
		 *
		 * \param _iiImage The image (from an ICO or CUR file).
		 * \param _bCursor True for cursors.
		 * \param _ui16Id The ID of the image resource.
		 * \return Returns the entry.
		 **/
		static MX_GROUP_ENTRY											EntryForImage( const MX_ICO_IMAGE &_iiImage, bool _bCursor, uint16_t _ui16Id );

		/**
		 * Converts an image from an ICO or CUR file to its resource payload (cursors gain the hotspot prefix).
		 *
		 * \param _iiImage The image.
		 * \param _bCursor True for cursors.
		 * \return Returns the payload.
		 **/
		static std::vector<uint8_t>										PayloadForImage( const MX_ICO_IMAGE &_iiImage, bool _bCursor );

		/**
		 * Converts an icon or cursor resource payload to an image for an ICO or CUR file.
		 *
		 * \param _vData The payload.
		 * \param _bCursor True for cursors.
		 * \param _pgeEntry The group entry that refers to the image, or nullptr to derive the fields from the image.
		 * \return Returns the image.
		 **/
		static MX_ICO_IMAGE												ImageForPayload( const std::vector<uint8_t> &_vData, bool _bCursor, const MX_GROUP_ENTRY * _pgeEntry );

		/**
		 * Reads the header of a DIB.
		 *
		 * \param _vData The DIB (RT_BITMAP payload).
		 * \return Returns the information.
		 **/
		static MX_DIB_INFO												ParseDib( const std::vector<uint8_t> &_vData );

		/**
		 * Adds a BITMAPFILEHEADER to a DIB.
		 *
		 * \param _vDib The DIB.
		 * \return Returns the BMP file, or an empty vector if the DIB is malformed.
		 **/
		static std::vector<uint8_t>										BuildBmpFile( const std::vector<uint8_t> &_vDib );

		/**
		 * Removes the BITMAPFILEHEADER from a BMP file.
		 *
		 * \param _vFile The BMP file.
		 * \param _vDib Receives the DIB.
		 * \return Returns false if the file is not a BMP file.
		 **/
		static bool														DibFromBmpFile( const std::vector<uint8_t> &_vFile, std::vector<uint8_t> &_vDib );

		/**
		 * Reads a string-table block.
		 *
		 * \param _vData The RT_STRING payload.
		 * \param _vStrings Receives the 16 strings (missing entries are empty).
		 * \return Returns false if the block is truncated.
		 **/
		static bool														ParseStringBlock( const std::vector<uint8_t> &_vData, std::vector<std::wstring> &_vStrings );

		/**
		 * Writes a string-table block.
		 *
		 * \param _vStrings The 16 strings (extra strings are ignored, missing ones are empty).
		 * \return Returns the payload.
		 **/
		static std::vector<uint8_t>										BuildStringBlock( const std::vector<std::wstring> &_vStrings );

		/**
		 * Formats a string-table block as CSV (ID,Value with a header row; UTF-8 with a byte-order mark).
		 *
		 * \param _ui16Block The block ID.
		 * \param _vStrings The 16 strings.
		 * \return Returns the file.
		 **/
		static std::vector<uint8_t>										StringBlockToCsv( uint16_t _ui16Block, const std::vector<std::wstring> &_vStrings );

		/**
		 * Reads a CSV file written by StringBlockToCsv() (or any two-column ID,Value file) into a block.
		 *
		 * \param _vFile The file.
		 * \param _ui16Block The block the IDs must belong to.
		 * \param _vStrings Receives the 16 strings.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the file was read.
		 **/
		static bool														StringBlockFromCsv( const std::vector<uint8_t> &_vFile, uint16_t _ui16Block, std::vector<std::wstring> &_vStrings, std::wstring &_wsError );

		/**
		 * Reads an accelerator table.
		 *
		 * \param _vData The RT_ACCELERATOR payload.
		 * \param _vAccels Receives the accelerators.
		 * \return Returns false if the table is truncated.
		 **/
		static bool														ParseAccelerators( const std::vector<uint8_t> &_vData, std::vector<MX_ACCEL> &_vAccels );

		/**
		 * Describes the key combination of an accelerator.
		 *
		 * \param _aAccel The accelerator.
		 * \return Returns the text (such as "Ctrl+Shift+S").
		 **/
		static std::wstring												AcceleratorText( const MX_ACCEL &_aAccel );

		/**
		 * Describes the flags of an accelerator.
		 *
		 * \param _ui16Flags The flags.
		 * \return Returns the text (such as "VIRTKEY, CONTROL").
		 **/
		static std::wstring												AcceleratorFlags( uint16_t _ui16Flags );

		/**
		 * Reads a menu template (standard or extended).
		 *
		 * \param _vData The RT_MENU payload.
		 * \param _mMenu Receives the menu.
		 * \return Returns false if the header is not recognized.
		 **/
		static bool														ParseMenu( const std::vector<uint8_t> &_vData, MX_MENU &_mMenu );

		/**
		 * Reads a dialog template (standard or extended).
		 *
		 * \param _vData The RT_DIALOG payload.
		 * \param _dDialog Receives the dialog.
		 * \return Returns false if the header is malformed (the controls read so far are kept).
		 **/
		static bool														ParseDialog( const std::vector<uint8_t> &_vData, MX_DIALOG &_dDialog );

		/**
		 * Gets the name of a predefined control class atom.
		 *
		 * \param _ui16Atom The atom (0x80 to 0x85).
		 * \return Returns the class name, or "#atom".
		 **/
		static std::wstring												ClassAtomName( uint16_t _ui16Atom );

		/**
		 * Formats a string-or-ordinal field.
		 *
		 * \param _sooField The field.
		 * \return Returns the text, or "#ordinal".
		 **/
		static std::wstring												SzOrOrdText( const MX_SZ_OR_ORD &_sooField );

		/**
		 * Reads a version resource into a tree.
		 *
		 * \param _vData The RT_VERSION payload.
		 * \param _vnRoot Receives the root (VS_VERSION_INFO).
		 * \return Returns false if the root is malformed.
		 **/
		static bool														ParseVersion( const std::vector<uint8_t> &_vData, MX_VERSION_NODE &_vnRoot );

		/**
		 * Writes a version tree.
		 *
		 * \param _vnRoot The root.
		 * \return Returns the payload.
		 **/
		static std::vector<uint8_t>										BuildVersion( const MX_VERSION_NODE &_vnRoot );

		/**
		 * Reads VS_FIXEDFILEINFO from a version tree.
		 *
		 * \param _vnRoot The root.
		 * \return Returns the fixed information.
		 **/
		static MX_FIXED_VERSION											FixedVersion( const MX_VERSION_NODE &_vnRoot );

		/**
		 * Writes the file and product versions into VS_FIXEDFILEINFO.
		 *
		 * \param _vnRoot The root.
		 * \param _ui16File The file version (4 parts).
		 * \param _ui16Product The product version (4 parts).
		 * \return Returns false if the tree has no fixed information.
		 **/
		static bool														SetFixedVersion( MX_VERSION_NODE &_vnRoot, const uint16_t _ui16File[4], const uint16_t _ui16Product[4] );

		/**
		 * Gets every string of every StringFileInfo table.
		 *
		 * \param _vnRoot The root.
		 * \return Returns the strings, in order.
		 **/
		static std::vector<MX_VERSION_STRING>							VersionStrings( const MX_VERSION_NODE &_vnRoot );

		/**
		 * Changes the value of an existing string, or adds it to its table (creating the table if needed).
		 *
		 * \param _vnRoot The root.
		 * \param _vsString The table, key, and new value.
		 * \return Returns true if the tree was changed.
		 **/
		static bool														SetVersionString( MX_VERSION_NODE &_vnRoot, const MX_VERSION_STRING &_vsString );

		/**
		 * Gets the language/code-page pairs of VarFileInfo\Translation.
		 *
		 * \param _vnRoot The root.
		 * \return Returns the pairs (language in the low 16 bits, code page in the high 16 bits).
		 **/
		static std::vector<uint32_t>									VersionTranslations( const MX_VERSION_NODE &_vnRoot );

		/**
		 * Formats a version resource as a report.
		 *
		 * \param _vnRoot The root.
		 * \return Returns the text.
		 **/
		static std::wstring												VersionReport( const MX_VERSION_NODE &_vnRoot );

		/**
		 * Formats a version number held in two DWORDs.
		 *
		 * \param _ui32Ms The high DWORD.
		 * \param _ui32Ls The low DWORD.
		 * \return Returns the text (a.b.c.d).
		 **/
		static std::wstring												VersionText( uint32_t _ui32Ms, uint32_t _ui32Ls );

		/**
		 * Decodes text, detecting its encoding.
		 *
		 * \param _vData The bytes.
		 * \param _teEncoding Receives the encoding.
		 * \return Returns the text.
		 **/
		static std::wstring												DecodeText( const std::vector<uint8_t> &_vData, MX_TEXT_ENCODING &_teEncoding );

		/**
		 * Encodes text.
		 *
		 * \param _wsText The text.
		 * \param _teEncoding The encoding.
		 * \return Returns the bytes.
		 **/
		static std::vector<uint8_t>										EncodeText( const std::wstring &_wsText, MX_TEXT_ENCODING _teEncoding );

		/**
		 * Converts UTF-8 to UTF-16 (invalid sequences become U+FFFD).
		 *
		 * \param _pui8Data The bytes.
		 * \param _sLen The number of bytes.
		 * \return Returns the text.
		 **/
		static std::wstring												Utf8ToWide( const uint8_t * _pui8Data, size_t _sLen );

		/**
		 * Converts UTF-16 to UTF-8.
		 *
		 * \param _wsText The text.
		 * \return Returns the bytes.
		 **/
		static std::string												WideToUtf8( const std::wstring &_wsText );

		/**
		 * Gets the name of an encoding.
		 *
		 * \param _teEncoding The encoding.
		 * \return Returns the name.
		 **/
		static std::wstring												EncodingName( MX_TEXT_ENCODING _teEncoding );

		/**
		 * Reads the settings of a manifest.
		 *
		 * \param _wsXml The manifest.
		 * \return Returns the settings.
		 **/
		static MX_MANIFEST_INFO											ParseManifest( const std::wstring &_wsXml );

		/**
		 * Checks that XML is well formed (balanced elements, quoted attributes, and terminated comments and declarations).
		 *
		 * \param _wsXml The XML.
		 * \param _wsError Receives the problem and its line on failure.
		 * \return Returns true if the XML is well formed.
		 **/
		static bool														CheckXml( const std::wstring &_wsXml, std::wstring &_wsError );

		/**
		 * Reads a message table.
		 *
		 * \param _vData The RT_MESSAGETABLE payload.
		 * \param _vMessages Receives the messages.
		 * \return Returns false if the table is malformed (the messages read so far are kept).
		 **/
		static bool														ParseMessageTable( const std::vector<uint8_t> &_vData, std::vector<MX_MESSAGE> &_vMessages );

		/**
		 * Infers the format of a payload from its first bytes.
		 *
		 * \param _vData The payload.
		 * \return Returns the format (MX_DATA_FORMAT).
		 **/
		static MX_DATA_FORMAT											DetectFormat( const std::vector<uint8_t> &_vData );

		/**
		 * Gets the name of an inferred format.
		 *
		 * \param _dfFormat The format.
		 * \return Returns the name.
		 **/
		static std::wstring												FormatName( MX_DATA_FORMAT _dfFormat );

		/**
		 * Gets the file extension of an inferred format (including the dot).
		 *
		 * \param _dfFormat The format.
		 * \return Returns the extension (".bin" for unknown formats).
		 **/
		static std::wstring												FormatExtension( MX_DATA_FORMAT _dfFormat );

		/**
		 * Determines whether a format is text.
		 *
		 * \param _dfFormat The format.
		 * \return Returns true for text, XML, and JSON.
		 **/
		static bool														IsTextFormat( MX_DATA_FORMAT _dfFormat ) { return _dfFormat == MX_DF_TEXT || _dfFormat == MX_DF_XML || _dfFormat == MX_DF_JSON; }

		/**
		 * Formats a value as hexadecimal.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text with a 0x prefix.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Formats a value as decimal.
		 *
		 * \param _ui64Value The value.
		 * \return Returns the text.
		 **/
		static std::wstring												Dec( uint64_t _ui64Value );

		/**
		 * Escapes control characters (\n, \r, \t, and \\) so that a string fits on one line.
		 *
		 * \param _wsText The text.
		 * \return Returns the escaped text.
		 **/
		static std::wstring												Escape( const std::wstring &_wsText );

		/**
		 * Reverses Escape().
		 *
		 * \param _wsText The escaped text.
		 * \return Returns the text.
		 **/
		static std::wstring												Unescape( const std::wstring &_wsText );


	protected :
		// == Functions.
		/**
		 * Reads a little-endian WORD.
		 *
		 * \param _vData The bytes.
		 * \param _sOff The offset.
		 * \param _ui16Val Receives the value.
		 * \return Returns false if the bytes are out of range.
		 **/
		static bool														U16( const std::vector<uint8_t> &_vData, size_t _sOff, uint16_t &_ui16Val );

		/**
		 * Reads a little-endian DWORD.
		 *
		 * \param _vData The bytes.
		 * \param _sOff The offset.
		 * \param _ui32Val Receives the value.
		 * \return Returns false if the bytes are out of range.
		 **/
		static bool														U32( const std::vector<uint8_t> &_vData, size_t _sOff, uint32_t &_ui32Val );

		/**
		 * Reads a null-terminated UTF-16 string.
		 *
		 * \param _vData The bytes.
		 * \param _sOff The offset; receives the offset after the terminator.
		 * \param _wsText Receives the text.
		 * \return Returns false if no terminator was found.
		 **/
		static bool														Sz( const std::vector<uint8_t> &_vData, size_t &_sOff, std::wstring &_wsText );

		/**
		 * Reads a string-or-ordinal field of a dialog template.
		 *
		 * \param _vData The bytes.
		 * \param _sOff The offset; receives the offset after the field.
		 * \param _sooField Receives the field.
		 * \return Returns false if the field is truncated.
		 **/
		static bool														SzOrOrd( const std::vector<uint8_t> &_vData, size_t &_sOff, MX_SZ_OR_ORD &_sooField );

		/**
		 * Appends a little-endian WORD.
		 *
		 * \param _vData The bytes.
		 * \param _ui16Val The value.
		 **/
		static void														PutU16( std::vector<uint8_t> &_vData, uint16_t _ui16Val );

		/**
		 * Appends a little-endian DWORD.
		 *
		 * \param _vData The bytes.
		 * \param _ui32Val The value.
		 **/
		static void														PutU32( std::vector<uint8_t> &_vData, uint32_t _ui32Val );

		/**
		 * Reads one version node.
		 *
		 * \param _vData The bytes.
		 * \param _sOff The offset of the node.
		 * \param _sEnd The end of the parent.
		 * \param _vnNode Receives the node.
		 * \param _ui32Depth The depth.
		 * \return Returns the size of the node, or 0 if it is malformed.
		 **/
		static size_t													ParseVersionNode( const std::vector<uint8_t> &_vData, size_t _sOff, size_t _sEnd, MX_VERSION_NODE &_vnNode, uint32_t _ui32Depth );

		/**
		 * Writes one version node.
		 *
		 * \param _vnNode The node.
		 * \param _vData The bytes to which to append (aligned to 4 bytes).
		 **/
		static void														BuildVersionNode( const MX_VERSION_NODE &_vnNode, std::vector<uint8_t> &_vData );

		/**
		 * Gets the text of a text node.
		 *
		 * \param _vnNode The node.
		 * \return Returns the text without its terminator.
		 **/
		static std::wstring												NodeText( const MX_VERSION_NODE &_vnNode );

		/**
		 * Gets the value of an attribute of the first element with a given name.
		 *
		 * \param _wsXml The XML.
		 * \param _wsElement The element name (without a namespace prefix).
		 * \param _wsAttribute The attribute.
		 * \param _sStart The offset at which to start; receives the offset of the element found.
		 * \return Returns the value, or an empty string.
		 **/
		static std::wstring												XmlAttribute( const std::wstring &_wsXml, const std::wstring &_wsElement, const std::wstring &_wsAttribute, size_t &_sStart );

		/**
		 * Gets the text of the first element with a given name.
		 *
		 * \param _wsXml The XML.
		 * \param _wsElement The element name (without a namespace prefix).
		 * \return Returns the trimmed text, or an empty string.
		 **/
		static std::wstring												XmlText( const std::wstring &_wsXml, const std::wstring &_wsElement );

		/**
		 * Finds the next start tag with a given local name.
		 *
		 * \param _wsXml The XML.
		 * \param _wsElement The local name.
		 * \param _sFrom The offset at which to start.
		 * \return Returns the offset of the '<', or std::wstring::npos.
		 **/
		static size_t													FindElement( const std::wstring &_wsXml, const std::wstring &_wsElement, size_t _sFrom );
	};

}	// namespace mx
