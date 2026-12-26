#include "MXPeResourceFormats.h"

#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>

namespace mx {

	// == Functions.
	/**
	 * Gets the name of a standard resource type.
	 *
	 * \param _ui16Type The type.
	 * \return Returns the name (such as "Icon Group"), or an empty string for unknown types.
	 **/
	std::wstring CPeResourceFormats::TypeName( uint16_t _ui16Type ) {
		switch ( _ui16Type ) {
			case MX_RT_CURSOR : { return _DEC_WS_C2D36FB8_Cursor; }
			case MX_RT_BITMAP : { return _DEC_WS_EFC15B9A_Bitmap; }
			case MX_RT_ICON : { return _DEC_WS_C5A686E5_Icon; }
			case MX_RT_MENU : { return _DEC_WS_DD3795AD_Menu; }
			case MX_RT_DIALOG : { return _DEC_WS_42CDDD54_Dialog; }
			case MX_RT_STRING : { return _DEC_WS_01A19F33_String_Table; }
			case MX_RT_FONTDIR : { return _DEC_WS_A306858B_Font_Directory; }
			case MX_RT_FONT : { return _DEC_WS_70A6A7EC_Font; }
			case MX_RT_ACCELERATOR : { return _DEC_WS_A045E74B_Accelerator; }
			case MX_RT_RCDATA : { return _DEC_WS_55F5EB0D_RCDATA; }
			case MX_RT_MESSAGETABLE : { return _DEC_WS_8144AB48_Message_Table; }
			case MX_RT_GROUP_CURSOR : { return _DEC_WS_977C1D94_Cursor_Group; }
			case MX_RT_GROUP_ICON : { return _DEC_WS_5B06E538_Icon_Group; }
			case MX_RT_VERSION : { return _DEC_WS_B9182E8B_Version_Info; }
			case MX_RT_DLGINCLUDE : { return _DEC_WS_2A15AEAC_Dialog_Include; }
			case MX_RT_PLUGPLAY : { return _DEC_WS_5F8A682C_Plug_and_Play; }
			case MX_RT_VXD : { return _DEC_WS_0127FD67_VxD; }
			case MX_RT_ANICURSOR : { return _DEC_WS_4C0F35BC_Animated_Cursor; }
			case MX_RT_ANIICON : { return _DEC_WS_AD46C4B9_Animated_Icon; }
			case MX_RT_HTML : { return _DEC_WS_2EEC1551_HTML; }
			case MX_RT_MANIFEST : { return _DEC_WS_5F8C0A16_Manifest; }
			default : { return std::wstring(); }
		}
	}

	/**
	 * Gets the RT_ constant of a standard resource type.
	 *
	 * \param _ui16Type The type.
	 * \return Returns the constant (such as "RT_GROUP_ICON"), or an empty string for unknown types.
	 **/
	std::wstring CPeResourceFormats::TypeConstant( uint16_t _ui16Type ) {
		switch ( _ui16Type ) {
			case MX_RT_CURSOR : { return _DEC_WS_3A191597_RT_CURSOR; }
			case MX_RT_BITMAP : { return _DEC_WS_170B21B5_RT_BITMAP; }
			case MX_RT_ICON : { return _DEC_WS_763F2E68_RT_ICON; }
			case MX_RT_MENU : { return _DEC_WS_6EAE3D20_RT_MENU; }
			case MX_RT_DIALOG : { return _DEC_WS_BA07A77B_RT_DIALOG; }
			case MX_RT_STRING : { return _DEC_WS_61D8CDB0_RT_STRING; }
			case MX_RT_FONTDIR : { return _DEC_WS_54E7A8BC_RT_FONTDIR; }
			case MX_RT_FONT : { return _DEC_WS_C33F0F61_RT_FONT; }
			case MX_RT_ACCELERATOR : { return _DEC_WS_505FA5F5_RT_ACCELERATOR; }
			case MX_RT_RCDATA : { return _DEC_WS_5A6B5392_RT_RCDATA; }
			case MX_RT_MESSAGETABLE : { return _DEC_WS_0DEF1B7D_RT_MESSAGETABLE; }
			case MX_RT_GROUP_CURSOR : { return _DEC_WS_D632F43B_RT_GROUP_CURSOR; }
			case MX_RT_GROUP_ICON : { return _DEC_WS_D783A4CF_RT_GROUP_ICON; }
			case MX_RT_VERSION : { return _DEC_WS_E0E63DB4_RT_VERSION; }
			case MX_RT_DLGINCLUDE : { return _DEC_WS_ECB25DFB_RT_DLGINCLUDE; }
			case MX_RT_PLUGPLAY : { return _DEC_WS_7F046058_RT_PLUGPLAY; }
			case MX_RT_VXD : { return _DEC_WS_C59B7E77_RT_VXD; }
			case MX_RT_ANICURSOR : { return _DEC_WS_8BC58A05_RT_ANICURSOR; }
			case MX_RT_ANIICON : { return _DEC_WS_0D5BFB89_RT_ANIICON; }
			case MX_RT_HTML : { return _DEC_WS_0BD2FF56_RT_HTML; }
			case MX_RT_MANIFEST : { return _DEC_WS_53AA56F9_RT_MANIFEST; }
			default : { return std::wstring(); }
		}
	}

	/**
	 * Reads the header of an icon or cursor image.
	 *
	 * \param _vData The RT_ICON or RT_CURSOR payload.
	 * \param _bCursor True for RT_CURSOR (the payload starts with the hotspot).
	 * \return Returns the information.
	 **/
	CPeResourceFormats::MX_IMAGE_INFO CPeResourceFormats::ParseImage( const std::vector<uint8_t> &_vData, bool _bCursor ) {
		MX_IMAGE_INFO iiInfo;
		size_t sBase = 0;
		if ( _bCursor ) {
			if ( !U16( _vData, 0, iiInfo.ui16HotX ) || !U16( _vData, 2, iiInfo.ui16HotY ) ) { return iiInfo; }
			sBase = 4;
		}
		if ( _vData.size() >= sBase + 24 && _vData[sBase] == 0x89 && _vData[sBase+1] == 'P' && _vData[sBase+2] == 'N' && _vData[sBase+3] == 'G' ) {
			iiInfo.bPng = true;
			const uint8_t * pui8Ihdr = &_vData[sBase+16];
			iiInfo.ui32Width = (uint32_t( pui8Ihdr[0] ) << 24) | (uint32_t( pui8Ihdr[1] ) << 16) | (uint32_t( pui8Ihdr[2] ) << 8) | pui8Ihdr[3];
			iiInfo.ui32Height = (uint32_t( _vData[sBase+20] ) << 24) | (uint32_t( _vData[sBase+21] ) << 16) | (uint32_t( _vData[sBase+22] ) << 8) | _vData[sBase+23];
			if ( _vData.size() >= sBase + 26 ) {
				const uint8_t ui8Depth = _vData[sBase+24], ui8Color = _vData[sBase+25];
				uint32_t ui32Channels = 1;
				switch ( ui8Color ) {
					case 2 : { ui32Channels = 3; break; }
					case 4 : { ui32Channels = 2; iiInfo.bAlpha = true; break; }
					case 6 : { ui32Channels = 4; iiInfo.bAlpha = true; break; }
					default : {}
				}
				iiInfo.ui16BitCount = uint16_t( std::min<uint32_t>( ui8Depth * ui32Channels, 0xFFFF ) );
			}
			iiInfo.bValid = iiInfo.ui32Width && iiInfo.ui32Height;
			return iiInfo;
		}
		uint32_t ui32Size = 0, ui32W = 0, ui32H = 0, ui32Comp = 0, ui32Colors = 0;
		uint16_t ui16Bits = 0;
		if ( !U32( _vData, sBase, ui32Size ) || ui32Size < 40 || !U32( _vData, sBase + 4, ui32W ) || !U32( _vData, sBase + 8, ui32H ) ||
			!U16( _vData, sBase + 14, ui16Bits ) || !U32( _vData, sBase + 16, ui32Comp ) || !U32( _vData, sBase + 32, ui32Colors ) ) { return iiInfo; }
		const int32_t i32W = int32_t( ui32W ), i32H = int32_t( ui32H );
		if ( i32W <= 0 || i32W > 0x8000 || i32H == 0 || i32H > 0x10000 || i32H < -0x10000 ) { return iiInfo; }
		iiInfo.ui32Width = uint32_t( i32W );
		iiInfo.ui32Height = uint32_t( (i32H < 0 ? -i32H : i32H) / 2 );
		iiInfo.ui16BitCount = ui16Bits;
		iiInfo.ui32Compression = ui32Comp;
		iiInfo.ui32Colors = ui32Colors ? ui32Colors : (ui16Bits <= 8 ? (1U << ui16Bits) : 0);
		iiInfo.bAlpha = ui16Bits == 32;
		iiInfo.bMask = true;
		iiInfo.bValid = iiInfo.ui32Height != 0;
		return iiInfo;
	}

	/**
	 * Reads an icon or cursor group.
	 *
	 * \param _vData The RT_GROUP_ICON or RT_GROUP_CURSOR payload.
	 * \param _bCursor True for RT_GROUP_CURSOR.
	 * \param _vEntries Receives the entries.
	 * \return Returns false if the header is malformed (the entries read so far are kept).
	 **/
	bool CPeResourceFormats::ParseGroup( const std::vector<uint8_t> &_vData, bool _bCursor, std::vector<MX_GROUP_ENTRY> &_vEntries ) {
		_vEntries.clear();
		uint16_t ui16Reserved = 0, ui16Type = 0, ui16Count = 0;
		if ( !U16( _vData, 0, ui16Reserved ) || !U16( _vData, 2, ui16Type ) || !U16( _vData, 4, ui16Count ) ) { return false; }
		bool bRet = ui16Reserved == 0 && ui16Type == (_bCursor ? 2 : 1);
		for ( uint32_t I = 0; I < ui16Count; ++I ) {
			const size_t sOff = 6 + size_t( I ) * 14;
			if ( sOff + 14 > _vData.size() ) { return false; }
			MX_GROUP_ENTRY geEntry;
			if ( _bCursor ) {
				uint16_t ui16W, ui16H;
				U16( _vData, sOff, ui16W );
				U16( _vData, sOff + 2, ui16H );
				geEntry.ui32Width = ui16W;
				geEntry.ui32Height = ui16H / 2;
			}
			else {
				geEntry.ui32Width = _vData[sOff] ? _vData[sOff] : 256;
				geEntry.ui32Height = _vData[sOff+1] ? _vData[sOff+1] : 256;
				geEntry.ui8Colors = _vData[sOff+2];
			}
			U16( _vData, sOff + 4, geEntry.ui16Planes );
			U16( _vData, sOff + 6, geEntry.ui16BitCount );
			U32( _vData, sOff + 8, geEntry.ui32Bytes );
			U16( _vData, sOff + 12, geEntry.ui16Id );
			_vEntries.push_back( geEntry );
		}
		return bRet;
	}

	/**
	 * Writes an icon or cursor group.
	 *
	 * \param _vEntries The entries.
	 * \param _bCursor True for RT_GROUP_CURSOR.
	 * \return Returns the payload.
	 **/
	std::vector<uint8_t> CPeResourceFormats::BuildGroup( const std::vector<MX_GROUP_ENTRY> &_vEntries, bool _bCursor ) {
		std::vector<uint8_t> vOut;
		PutU16( vOut, 0 );
		PutU16( vOut, _bCursor ? 2 : 1 );
		PutU16( vOut, uint16_t( std::min<size_t>( _vEntries.size(), 0xFFFF ) ) );
		for ( size_t I = 0; I < _vEntries.size() && I < 0xFFFF; ++I ) {
			const MX_GROUP_ENTRY & geEntry = _vEntries[I];
			if ( _bCursor ) {
				PutU16( vOut, uint16_t( geEntry.ui32Width ) );
				PutU16( vOut, uint16_t( geEntry.ui32Height * 2 ) );
			}
			else {
				vOut.push_back( geEntry.ui32Width >= 256 ? 0 : uint8_t( geEntry.ui32Width ) );
				vOut.push_back( geEntry.ui32Height >= 256 ? 0 : uint8_t( geEntry.ui32Height ) );
				vOut.push_back( geEntry.ui8Colors );
				vOut.push_back( 0 );
			}
			PutU16( vOut, geEntry.ui16Planes );
			PutU16( vOut, geEntry.ui16BitCount );
			PutU32( vOut, geEntry.ui32Bytes );
			PutU16( vOut, geEntry.ui16Id );
		}
		return vOut;
	}

	/**
	 * Reads an ICO or CUR file.
	 *
	 * \param _vFile The file.
	 * \param _bCursor Receives true for a CUR file.
	 * \param _vImages Receives the images.
	 * \return Returns false if the file is not a valid ICO or CUR file.
	 **/
	bool CPeResourceFormats::ParseIcoFile( const std::vector<uint8_t> &_vFile, bool &_bCursor, std::vector<MX_ICO_IMAGE> &_vImages ) {
		_vImages.clear();
		uint16_t ui16Reserved = 0, ui16Type = 0, ui16Count = 0;
		if ( !U16( _vFile, 0, ui16Reserved ) || !U16( _vFile, 2, ui16Type ) || !U16( _vFile, 4, ui16Count ) ) { return false; }
		if ( ui16Reserved != 0 || (ui16Type != 1 && ui16Type != 2) || ui16Count == 0 ) { return false; }
		_bCursor = ui16Type == 2;
		for ( uint32_t I = 0; I < ui16Count; ++I ) {
			const size_t sOff = 6 + size_t( I ) * 16;
			if ( sOff + 16 > _vFile.size() ) { return false; }
			MX_ICO_IMAGE iiImage;
			iiImage.ui32Width = _vFile[sOff] ? _vFile[sOff] : 256;
			iiImage.ui32Height = _vFile[sOff+1] ? _vFile[sOff+1] : 256;
			iiImage.ui8Colors = _vFile[sOff+2];
			uint32_t ui32Bytes = 0, ui32Offset = 0;
			U16( _vFile, sOff + 4, iiImage.ui16PlanesOrHotX );
			U16( _vFile, sOff + 6, iiImage.ui16BitCountOrHotY );
			U32( _vFile, sOff + 8, ui32Bytes );
			U32( _vFile, sOff + 12, ui32Offset );
			if ( !ui32Bytes || ui32Offset > _vFile.size() || _vFile.size() - ui32Offset < ui32Bytes ) { return false; }
			iiImage.vData.assign( _vFile.begin() + ui32Offset, _vFile.begin() + ui32Offset + ui32Bytes );
			const MX_IMAGE_INFO iiInfo = ParseImage( iiImage.vData, false );
			if ( iiInfo.bValid ) {
				iiImage.ui32Width = iiInfo.ui32Width;
				iiImage.ui32Height = iiInfo.ui32Height;
			}
			_vImages.push_back( std::move( iiImage ) );
		}
		return true;
	}

	/**
	 * Writes an ICO or CUR file.
	 *
	 * \param _vImages The images.
	 * \param _bCursor True for a CUR file.
	 * \return Returns the file.
	 **/
	std::vector<uint8_t> CPeResourceFormats::BuildIcoFile( const std::vector<MX_ICO_IMAGE> &_vImages, bool _bCursor ) {
		std::vector<uint8_t> vOut;
		const size_t sCount = std::min<size_t>( _vImages.size(), 0xFFFF );
		PutU16( vOut, 0 );
		PutU16( vOut, _bCursor ? 2 : 1 );
		PutU16( vOut, uint16_t( sCount ) );
		uint32_t ui32Offset = uint32_t( 6 + sCount * 16 );
		for ( size_t I = 0; I < sCount; ++I ) {
			const MX_ICO_IMAGE & iiImage = _vImages[I];
			vOut.push_back( iiImage.ui32Width >= 256 ? 0 : uint8_t( iiImage.ui32Width ) );
			vOut.push_back( iiImage.ui32Height >= 256 ? 0 : uint8_t( iiImage.ui32Height ) );
			vOut.push_back( iiImage.ui8Colors );
			vOut.push_back( 0 );
			PutU16( vOut, iiImage.ui16PlanesOrHotX );
			PutU16( vOut, iiImage.ui16BitCountOrHotY );
			PutU32( vOut, uint32_t( iiImage.vData.size() ) );
			PutU32( vOut, ui32Offset );
			ui32Offset += uint32_t( iiImage.vData.size() );
		}
		for ( size_t I = 0; I < sCount; ++I ) { vOut.insert( vOut.end(), _vImages[I].vData.begin(), _vImages[I].vData.end() ); }
		return vOut;
	}

	/**
	 * Creates the group entry that describes an image.
	 *
	 * \param _iiImage The image (from an ICO or CUR file).
	 * \param _bCursor True for cursors.
	 * \param _ui16Id The ID of the image resource.
	 * \return Returns the entry.
	 **/
	CPeResourceFormats::MX_GROUP_ENTRY CPeResourceFormats::EntryForImage( const MX_ICO_IMAGE &_iiImage, bool _bCursor, uint16_t _ui16Id ) {
		MX_GROUP_ENTRY geEntry;
		const MX_IMAGE_INFO iiInfo = ParseImage( _iiImage.vData, false );
		geEntry.ui32Width = iiInfo.bValid ? iiInfo.ui32Width : _iiImage.ui32Width;
		geEntry.ui32Height = iiInfo.bValid ? iiInfo.ui32Height : _iiImage.ui32Height;
		geEntry.ui8Colors = _bCursor ? 0 : _iiImage.ui8Colors;
		geEntry.ui16Planes = 1;
		geEntry.ui16BitCount = iiInfo.bValid && iiInfo.ui16BitCount ? iiInfo.ui16BitCount : (_bCursor ? 1 : _iiImage.ui16BitCountOrHotY);
		geEntry.ui32Bytes = uint32_t( _iiImage.vData.size() + (_bCursor ? 4 : 0) );
		geEntry.ui16Id = _ui16Id;
		return geEntry;
	}

	/**
	 * Converts an image from an ICO or CUR file to its resource payload (cursors gain the hotspot prefix).
	 *
	 * \param _iiImage The image.
	 * \param _bCursor True for cursors.
	 * \return Returns the payload.
	 **/
	std::vector<uint8_t> CPeResourceFormats::PayloadForImage( const MX_ICO_IMAGE &_iiImage, bool _bCursor ) {
		std::vector<uint8_t> vOut;
		if ( _bCursor ) {
			PutU16( vOut, _iiImage.ui16PlanesOrHotX );
			PutU16( vOut, _iiImage.ui16BitCountOrHotY );
		}
		vOut.insert( vOut.end(), _iiImage.vData.begin(), _iiImage.vData.end() );
		return vOut;
	}

	/**
	 * Converts an icon or cursor resource payload to an image for an ICO or CUR file.
	 *
	 * \param _vData The payload.
	 * \param _bCursor True for cursors.
	 * \param _pgeEntry The group entry that refers to the image, or nullptr to derive the fields from the image.
	 * \return Returns the image.
	 **/
	CPeResourceFormats::MX_ICO_IMAGE CPeResourceFormats::ImageForPayload( const std::vector<uint8_t> &_vData, bool _bCursor, const MX_GROUP_ENTRY * _pgeEntry ) {
		MX_ICO_IMAGE iiImage;
		const MX_IMAGE_INFO iiInfo = ParseImage( _vData, _bCursor );
		const size_t sSkip = (_bCursor && _vData.size() >= 4) ? 4 : 0;
		iiImage.vData.assign( _vData.begin() + sSkip, _vData.end() );
		iiImage.ui32Width = iiInfo.bValid ? iiInfo.ui32Width : (_pgeEntry ? _pgeEntry->ui32Width : 0);
		iiImage.ui32Height = iiInfo.bValid ? iiInfo.ui32Height : (_pgeEntry ? _pgeEntry->ui32Height : 0);
		if ( _bCursor ) {
			iiImage.ui16PlanesOrHotX = iiInfo.ui16HotX;
			iiImage.ui16BitCountOrHotY = iiInfo.ui16HotY;
		}
		else {
			iiImage.ui8Colors = _pgeEntry ? _pgeEntry->ui8Colors : uint8_t( iiInfo.ui32Colors < 256 ? iiInfo.ui32Colors : 0 );
			iiImage.ui16PlanesOrHotX = _pgeEntry && _pgeEntry->ui16Planes ? _pgeEntry->ui16Planes : 1;
			iiImage.ui16BitCountOrHotY = _pgeEntry && _pgeEntry->ui16BitCount ? _pgeEntry->ui16BitCount : iiInfo.ui16BitCount;
		}
		return iiImage;
	}

	/**
	 * Reads the header of a DIB.
	 *
	 * \param _vData The DIB (RT_BITMAP payload).
	 * \return Returns the information.
	 **/
	CPeResourceFormats::MX_DIB_INFO CPeResourceFormats::ParseDib( const std::vector<uint8_t> &_vData ) {
		MX_DIB_INFO diInfo;
		uint32_t ui32Size = 0;
		if ( !U32( _vData, 0, ui32Size ) ) { return diInfo; }
		uint32_t ui32ColorsUsed = 0;
		uint32_t ui32EntrySize = 4;
		if ( ui32Size == 12 ) {
			uint16_t ui16W, ui16H;
			if ( !U16( _vData, 4, ui16W ) || !U16( _vData, 6, ui16H ) || !U16( _vData, 10, diInfo.ui16BitCount ) ) { return diInfo; }
			diInfo.i32Width = ui16W;
			diInfo.i32Height = ui16H;
			ui32EntrySize = 3;
		}
		else if ( ui32Size >= 40 && ui32Size <= 0x1000 ) {
			uint32_t ui32W, ui32H;
			if ( !U32( _vData, 4, ui32W ) || !U32( _vData, 8, ui32H ) || !U16( _vData, 14, diInfo.ui16BitCount ) || !U32( _vData, 16, diInfo.ui32Compression ) ||
				!U32( _vData, 20, diInfo.ui32ImageSize ) || !U32( _vData, 32, ui32ColorsUsed ) ) { return diInfo; }
			diInfo.i32Width = int32_t( ui32W );
			diInfo.i32Height = int32_t( ui32H );
			if ( diInfo.ui32Compression == 3 || diInfo.ui32Compression == 6 ) {
				const uint32_t ui32Count = diInfo.ui32Compression == 6 ? 4 : 3;
				if ( ui32Size == 40 ) { diInfo.ui32MasksSize = ui32Count * 4; }
				for ( uint32_t I = 0; I < ui32Count; ++I ) { U32( _vData, 40 + I * 4, diInfo.ui32Masks[I] ); }
			}
			else if ( ui32Size >= 56 ) {
				for ( uint32_t I = 0; I < 4; ++I ) { U32( _vData, 40 + I * 4, diInfo.ui32Masks[I] ); }
			}
		}
		else { return diInfo; }
		if ( diInfo.i32Width <= 0 || diInfo.i32Width > 0x10000 || diInfo.i32Height == 0 || diInfo.i32Height > 0x10000 || diInfo.i32Height < -0x10000 ) { return diInfo; }
		diInfo.ui32HeaderSize = ui32Size;
		if ( diInfo.ui16BitCount <= 8 && diInfo.ui16BitCount ) {
			diInfo.ui32PaletteEntries = ui32ColorsUsed ? std::min<uint32_t>( ui32ColorsUsed, 1U << diInfo.ui16BitCount ) : (1U << diInfo.ui16BitCount);
		}
		else { diInfo.ui32PaletteEntries = std::min<uint32_t>( ui32ColorsUsed, 256 ); }
		const uint64_t ui64Bits = uint64_t( ui32Size ) + diInfo.ui32MasksSize + uint64_t( diInfo.ui32PaletteEntries ) * ui32EntrySize;
		if ( ui64Bits > _vData.size() ) { return diInfo; }
		diInfo.ui32BitsOffset = uint32_t( ui64Bits );
		diInfo.bValid = true;
		return diInfo;
	}

	/**
	 * Adds a BITMAPFILEHEADER to a DIB.
	 *
	 * \param _vDib The DIB.
	 * \return Returns the BMP file, or an empty vector if the DIB is malformed.
	 **/
	std::vector<uint8_t> CPeResourceFormats::BuildBmpFile( const std::vector<uint8_t> &_vDib ) {
		const MX_DIB_INFO diInfo = ParseDib( _vDib );
		std::vector<uint8_t> vOut;
		if ( !diInfo.bValid || _vDib.size() > 0xFFFFFFF0ULL ) { return vOut; }
		vOut.push_back( 'B' );
		vOut.push_back( 'M' );
		PutU32( vOut, uint32_t( _vDib.size() + 14 ) );
		PutU32( vOut, 0 );
		PutU32( vOut, diInfo.ui32BitsOffset + 14 );
		vOut.insert( vOut.end(), _vDib.begin(), _vDib.end() );
		return vOut;
	}

	/**
	 * Removes the BITMAPFILEHEADER from a BMP file.
	 *
	 * \param _vFile The BMP file.
	 * \param _vDib Receives the DIB.
	 * \return Returns false if the file is not a BMP file.
	 **/
	bool CPeResourceFormats::DibFromBmpFile( const std::vector<uint8_t> &_vFile, std::vector<uint8_t> &_vDib ) {
		if ( _vFile.size() < 14 + 12 || _vFile[0] != 'B' || _vFile[1] != 'M' ) { return false; }
		_vDib.assign( _vFile.begin() + 14, _vFile.end() );
		return ParseDib( _vDib ).bValid;
	}

	/**
	 * Reads a string-table block.
	 *
	 * \param _vData The RT_STRING payload.
	 * \param _vStrings Receives the 16 strings (missing entries are empty).
	 * \return Returns false if the block is truncated.
	 **/
	bool CPeResourceFormats::ParseStringBlock( const std::vector<uint8_t> &_vData, std::vector<std::wstring> &_vStrings ) {
		_vStrings.assign( 16, std::wstring() );
		size_t sOff = 0;
		for ( size_t I = 0; I < 16; ++I ) {
			uint16_t ui16Len = 0;
			if ( !U16( _vData, sOff, ui16Len ) ) { return false; }
			sOff += 2;
			if ( sOff + size_t( ui16Len ) * 2 > _vData.size() ) { return false; }
			_vStrings[I].reserve( ui16Len );
			for ( size_t J = 0; J < ui16Len; ++J ) { _vStrings[I].push_back( wchar_t( _vData[sOff+J*2] | (uint16_t( _vData[sOff+J*2+1] ) << 8) ) ); }
			sOff += size_t( ui16Len ) * 2;
		}
		return true;
	}

	/**
	 * Writes a string-table block.
	 *
	 * \param _vStrings The 16 strings (extra strings are ignored, missing ones are empty).
	 * \return Returns the payload.
	 **/
	std::vector<uint8_t> CPeResourceFormats::BuildStringBlock( const std::vector<std::wstring> &_vStrings ) {
		std::vector<uint8_t> vOut;
		for ( size_t I = 0; I < 16; ++I ) {
			const std::wstring wsText = I < _vStrings.size() ? _vStrings[I].substr( 0, 0xFFFF ) : std::wstring();
			PutU16( vOut, uint16_t( wsText.size() ) );
			for ( wchar_t wcChar : wsText ) { PutU16( vOut, uint16_t( wcChar ) ); }
		}
		return vOut;
	}

	/**
	 * Formats a string-table block as CSV (ID,Value with a header row; UTF-8 with a byte-order mark).
	 *
	 * \param _ui16Block The block ID.
	 * \param _vStrings The 16 strings.
	 * \return Returns the file.
	 **/
	std::vector<uint8_t> CPeResourceFormats::StringBlockToCsv( uint16_t _ui16Block, const std::vector<std::wstring> &_vStrings ) {
		std::wstring wsText = _DEC_WS_894E12A5_ID_Value;
		wsText.push_back( L'\r' );
		wsText.push_back( L'\n' );
		const uint32_t ui32First = _ui16Block ? (uint32_t( _ui16Block ) - 1) << 4 : 0;
		for ( size_t I = 0; I < 16 && I < _vStrings.size(); ++I ) {
			wsText += Dec( ui32First + I );
			wsText.push_back( L',' );
			wsText.push_back( L'"' );
			for ( wchar_t wcChar : _vStrings[I] ) {
				if ( wcChar == L'"' ) { wsText.push_back( L'"' ); }
				wsText.push_back( wcChar );
			}
			wsText.push_back( L'"' );
			wsText.push_back( L'\r' );
			wsText.push_back( L'\n' );
		}
		return EncodeText( wsText, MX_TE_UTF8_BOM );
	}

	/**
	 * Reads a CSV file written by StringBlockToCsv() (or any two-column ID,Value file) into a block.
	 *
	 * \param _vFile The file.
	 * \param _ui16Block The block the IDs must belong to.
	 * \param _vStrings Receives the 16 strings.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the file was read.
	 **/
	bool CPeResourceFormats::StringBlockFromCsv( const std::vector<uint8_t> &_vFile, uint16_t _ui16Block, std::vector<std::wstring> &_vStrings, std::wstring &_wsError ) {
		_vStrings.assign( 16, std::wstring() );
		MX_TEXT_ENCODING teEnc;
		const std::wstring wsText = DecodeText( _vFile, teEnc );
		const uint32_t ui32First = _ui16Block ? (uint32_t( _ui16Block ) - 1) << 4 : 0;
		std::vector<std::vector<std::wstring>> vRows;
		std::vector<std::wstring> vRow;
		std::wstring wsField;
		bool bQuoted = false, bFieldStarted = false;
		for ( size_t I = 0; I <= wsText.size(); ++I ) {
			const wchar_t wcChar = I < wsText.size() ? wsText[I] : L'\n';
			if ( bQuoted ) {
				if ( wcChar == L'"' ) {
					if ( I + 1 < wsText.size() && wsText[I+1] == L'"' ) {
						wsField.push_back( L'"' );
						++I;
					}
					else { bQuoted = false; }
				}
				else if ( I < wsText.size() ) { wsField.push_back( wcChar ); }
				else {
					_wsError = _DEC_WS_F9050001_A_quoted_field_is_not_closed_;
					return false;
				}
				continue;
			}
			if ( wcChar == L'"' && !bFieldStarted ) {
				bQuoted = true;
				bFieldStarted = true;
			}
			else if ( wcChar == L',' ) {
				vRow.push_back( wsField );
				wsField.clear();
				bFieldStarted = false;
			}
			else if ( wcChar == L'\n' || wcChar == L'\r' ) {
				if ( bFieldStarted || vRow.size() ) {
					vRow.push_back( wsField );
					vRows.push_back( vRow );
				}
				vRow.clear();
				wsField.clear();
				bFieldStarted = false;
			}
			else {
				wsField.push_back( wcChar );
				bFieldStarted = true;
			}
			if ( vRows.size() > 4096 ) { break; }
		}
		for ( size_t I = 0; I < vRows.size(); ++I ) {
			const auto & vCols = vRows[I];
			if ( vCols.size() < 2 ) { continue; }
			uint64_t ui64Id = 0;
			bool bNumber = vCols[0].size() && vCols[0].size() <= 6;
			for ( wchar_t wcChar : vCols[0] ) {
				if ( wcChar < L'0' || wcChar > L'9' ) { bNumber = false; break; }
				ui64Id = ui64Id * 10 + uint64_t( wcChar - L'0' );
			}
			if ( !bNumber ) {
				if ( I == 0 ) { continue; }
				_wsError = _DEC_WS_58DB5BD1_Row_ + Dec( I + 1 ) + _DEC_WS_9DB087D8__does_not_start_with_a_numeric_string_ID_;
				return false;
			}
			if ( ui64Id < ui32First || ui64Id >= ui32First + 16 ) {
				_wsError = _DEC_WS_85532EF0_String_ID_ + Dec( ui64Id ) + _DEC_WS_66F3512F__does_not_belong_to_this_block__ + Dec( ui32First ) + _DEC_WS_07A28769____ + Dec( ui32First + 15 ) + _DEC_WS_D94980DB___;
				return false;
			}
			std::wstring wsValue = vCols[1];
			for ( size_t J = 2; J < vCols.size(); ++J ) {
				wsValue.push_back( L',' );
				wsValue += vCols[J];
			}
			_vStrings[size_t( ui64Id - ui32First )] = wsValue.substr( 0, 0xFFFF );
		}
		return true;
	}

	/**
	 * Reads an accelerator table.
	 *
	 * \param _vData The RT_ACCELERATOR payload.
	 * \param _vAccels Receives the accelerators.
	 * \return Returns false if the table is truncated.
	 **/
	bool CPeResourceFormats::ParseAccelerators( const std::vector<uint8_t> &_vData, std::vector<MX_ACCEL> &_vAccels ) {
		_vAccels.clear();
		for ( size_t sOff = 0; sOff + 8 <= _vData.size() && _vAccels.size() < 0x10000; sOff += 8 ) {
			MX_ACCEL aAccel;
			U16( _vData, sOff, aAccel.ui16Flags );
			U16( _vData, sOff + 2, aAccel.ui16Key );
			U16( _vData, sOff + 4, aAccel.ui16Id );
			const bool bLast = (aAccel.ui16Flags & 0x80) != 0;
			aAccel.ui16Flags &= uint16_t( ~0x80 );
			_vAccels.push_back( aAccel );
			if ( bLast ) { return true; }
		}
		return false;
	}

	/**
	 * Describes the key combination of an accelerator.
	 *
	 * \param _aAccel The accelerator.
	 * \return Returns the text (such as "Ctrl+Shift+S").
	 **/
	std::wstring CPeResourceFormats::AcceleratorText( const MX_ACCEL &_aAccel ) {
		std::wstring wsText;
		const bool bVirt = (_aAccel.ui16Flags & 0x01) != 0;
		if ( _aAccel.ui16Flags & 0x08 ) { wsText += _DEC_WS_0FAD839A_Ctrl_; }
		if ( _aAccel.ui16Flags & 0x04 ) { wsText += _DEC_WS_7F01ADDF_Shift_; }
		if ( _aAccel.ui16Flags & 0x10 ) { wsText += _DEC_WS_A4CE97B2_Alt_; }
		const uint16_t ui16Key = _aAccel.ui16Key;
		if ( !bVirt ) {
			if ( ui16Key < 0x20 ) {
				wsText += _DEC_WS_0FAD839A_Ctrl_;
				wsText.push_back( wchar_t( L'@' + ui16Key ) );
			}
			else {
				wsText.push_back( wchar_t( 0x2018 ) );
				wsText.push_back( wchar_t( ui16Key ) );
				wsText.push_back( wchar_t( 0x2019 ) );
			}
			return wsText;
		}
		if ( (ui16Key >= '0' && ui16Key <= '9') || (ui16Key >= 'A' && ui16Key <= 'Z') ) {
			wsText.push_back( wchar_t( ui16Key ) );
			return wsText;
		}
		if ( ui16Key >= 0x70 && ui16Key <= 0x87 ) { return wsText + _DEC_WS_4DBD0B28_F + Dec( ui16Key - 0x6F ); }
		if ( ui16Key >= 0x60 && ui16Key <= 0x69 ) { return wsText + _DEC_WS_E3886F8B_Num_ + Dec( ui16Key - 0x60 ); }
		switch ( ui16Key ) {
			case 0x08 : { return wsText + _DEC_WS_3D1100CC_Backspace; }
			case 0x09 : { return wsText + _DEC_WS_4BAE05EC_Tab; }
			case 0x0D : { return wsText + _DEC_WS_78B1EF6A_Enter; }
			case 0x13 : { return wsText + _DEC_WS_165BBDE9_Pause; }
			case 0x1B : { return wsText + _DEC_WS_59B98CEE_Esc; }
			case 0x20 : { return wsText + _DEC_WS_E8B3EE3E_Space; }
			case 0x21 : { return wsText + _DEC_WS_F57FD897_Page_Up; }
			case 0x22 : { return wsText + _DEC_WS_C27AD662_Page_Down; }
			case 0x23 : { return wsText + _DEC_WS_38B17551_End; }
			case 0x24 : { return wsText + _DEC_WS_D1E4A3EE_Home; }
			case 0x25 : { return wsText + _DEC_WS_DA554856_Left; }
			case 0x26 : { return wsText + _DEC_WS_D610CAD2_Up; }
			case 0x27 : { return wsText + _DEC_WS_750B5A10_Right; }
			case 0x28 : { return wsText + _DEC_WS_BCCD3F05_Down; }
			case 0x2C : { return wsText + _DEC_WS_D636618E_Print_Screen; }
			case 0x2D : { return wsText + _DEC_WS_C2609BC3_Insert; }
			case 0x2E : { return wsText + _DEC_WS_3DBE79B1_Delete; }
			case 0x6A : { return wsText + _DEC_WS_7330F49C_Num__; }
			case 0x6B : { return wsText + _DEC_WS_0437C40A_Num__; }
			case 0x6D : { return wsText + _DEC_WS_ED54613F_Num__; }
			case 0x6E : { return wsText + _DEC_WS_745D3085_Num__; }
			case 0x6F : { return wsText + _DEC_WS_035A0013_Num__; }
			case 0xBA : { return wsText + _DEC_WS_630906A9__; }
			case 0xBB : { return wsText + _DEC_WS_8A6AA39C__; }
			case 0xBC : { return wsText + _DEC_WS_E0DA836E__; }
			case 0xBD : { return wsText + _DEC_WS_97DDB3F8__; }
			case 0xBE : { return wsText + _DEC_WS_0ED4E242__; }
			case 0xBF : { return wsText + _DEC_WS_79D3D2D4__; }
			case 0xC0 : { return wsText + _DEC_WS_9FB08ED5__; }
			case 0xDB : { return wsText + _DEC_WS_2EBB67F1__; }
			case 0xDC : { return wsText + _DEC_WS_B0DFF252__; }
			case 0xDD : { return wsText + _DEC_WS_C7D8C2C4__; }
			case 0xDE : { return wsText + _DEC_WS_77085AE6__; }
			default : { return wsText + _DEC_WS_BF933D16_VK_ + Hex( ui16Key, 2 ); }
		}
	}

	/**
	 * Describes the flags of an accelerator.
	 *
	 * \param _ui16Flags The flags.
	 * \return Returns the text (such as "VIRTKEY, CONTROL").
	 **/
	std::wstring CPeResourceFormats::AcceleratorFlags( uint16_t _ui16Flags ) {
		std::wstring wsText = (_ui16Flags & 0x01) ? _DEC_WS_10F46C38_VIRTKEY : _DEC_WS_266E1849_ASCII;
		if ( _ui16Flags & 0x02 ) { wsText += _DEC_WS_0966D426___NOINVERT; }
		if ( _ui16Flags & 0x04 ) { wsText += _DEC_WS_06A08748___SHIFT; }
		if ( _ui16Flags & 0x08 ) { wsText += _DEC_WS_34480A60___CONTROL; }
		if ( _ui16Flags & 0x10 ) { wsText += _DEC_WS_23B3E835___ALT; }
		return wsText;
	}

	/**
	 * Reads a menu template (standard or extended).
	 *
	 * \param _vData The RT_MENU payload.
	 * \param _mMenu Receives the menu.
	 * \return Returns false if the header is not recognized.
	 **/
	bool CPeResourceFormats::ParseMenu( const std::vector<uint8_t> &_vData, MX_MENU &_mMenu ) {
		_mMenu = MX_MENU();
		uint16_t ui16Version = 0, ui16Offset = 0;
		if ( !U16( _vData, 0, ui16Version ) || !U16( _vData, 2, ui16Offset ) ) { return false; }
		if ( ui16Version == 0 ) {
			size_t sOff = 4 + size_t( ui16Offset );
			uint32_t ui32Depth = 0;
			std::vector<bool> vEnds;
			while ( sOff < _vData.size() && _mMenu.vItems.size() < 0x10000 ) {
				uint16_t ui16Flags = 0;
				if ( !U16( _vData, sOff, ui16Flags ) ) { break; }
				sOff += 2;
				MX_MENU_ITEM miItem;
				miItem.ui32Level = ui32Depth;
				miItem.bPopup = (ui16Flags & 0x10) != 0;
				if ( !miItem.bPopup ) {
					uint16_t ui16Id = 0;
					if ( !U16( _vData, sOff, ui16Id ) ) {
						_mMenu.bTruncated = true;
						break;
					}
					miItem.ui32Id = ui16Id;
					sOff += 2;
				}
				if ( !Sz( _vData, sOff, miItem.wsText ) ) {
					_mMenu.bTruncated = true;
					break;
				}
				miItem.ui32Type = ui16Flags & ~uint32_t( 0x80 | 0x0B | 0x10 );
				miItem.ui32State = ui16Flags & uint32_t( 0x0B );
				miItem.bSeparator = !miItem.bPopup && miItem.ui32Id == 0 && miItem.wsText.empty();
				if ( ui16Flags & 0x800 ) { miItem.bSeparator = true; }
				_mMenu.vItems.push_back( miItem );
				const bool bEnd = (ui16Flags & 0x80) != 0;
				if ( miItem.bPopup ) {
					vEnds.push_back( bEnd );
					++ui32Depth;
					if ( ui32Depth > 64 ) { _mMenu.bTruncated = true; break; }
				}
				else if ( bEnd ) {
					if ( ui32Depth == 0 ) { return true; }
					--ui32Depth;
					while ( vEnds.size() ) {
						const bool bParentEnd = vEnds.back();
						vEnds.pop_back();
						if ( !bParentEnd ) { break; }
						if ( ui32Depth == 0 ) { return true; }
						--ui32Depth;
					}
				}
			}
			if ( ui32Depth ) { _mMenu.bTruncated = true; }
			return true;
		}
		if ( ui16Version != 1 ) { return false; }
		_mMenu.bExtended = true;
		U32( _vData, 4, _mMenu.ui32HelpId );
		size_t sOff = 4 + size_t( ui16Offset );
		std::vector<bool> vEnds;
		uint32_t ui32Depth = 0;
		while ( sOff < _vData.size() && _mMenu.vItems.size() < 0x10000 ) {
			sOff = (sOff + 3) & ~size_t( 3 );
			MX_MENU_ITEM miItem;
			uint16_t ui16ResInfo = 0;
			if ( !U32( _vData, sOff, miItem.ui32Type ) || !U32( _vData, sOff + 4, miItem.ui32State ) || !U32( _vData, sOff + 8, miItem.ui32Id ) || !U16( _vData, sOff + 12, ui16ResInfo ) ) {
				_mMenu.bTruncated = true;
				break;
			}
			sOff += 14;
			if ( !Sz( _vData, sOff, miItem.wsText ) ) {
				_mMenu.bTruncated = true;
				break;
			}
			sOff = (sOff + 3) & ~size_t( 3 );
			miItem.ui32Level = ui32Depth;
			miItem.bPopup = (ui16ResInfo & 0x01) != 0;
			miItem.bSeparator = (miItem.ui32Type & 0x800) != 0;
			if ( miItem.bPopup ) {
				if ( !U32( _vData, sOff, miItem.ui32HelpId ) ) {
					_mMenu.bTruncated = true;
					break;
				}
				sOff += 4;
			}
			_mMenu.vItems.push_back( miItem );
			const bool bEnd = (ui16ResInfo & 0x80) != 0;
			if ( miItem.bPopup ) {
				vEnds.push_back( bEnd );
				++ui32Depth;
				if ( ui32Depth > 64 ) { _mMenu.bTruncated = true; break; }
			}
			else if ( bEnd ) {
				if ( ui32Depth == 0 ) { return true; }
				--ui32Depth;
				while ( vEnds.size() ) {
					const bool bParentEnd = vEnds.back();
					vEnds.pop_back();
					if ( !bParentEnd ) { break; }
					if ( ui32Depth == 0 ) { return true; }
					--ui32Depth;
				}
			}
		}
		if ( ui32Depth ) { _mMenu.bTruncated = true; }
		return true;
	}

	/**
	 * Reads a dialog template (standard or extended).
	 *
	 * \param _vData The RT_DIALOG payload.
	 * \param _dDialog Receives the dialog.
	 * \return Returns false if the header is malformed (the controls read so far are kept).
	 **/
	bool CPeResourceFormats::ParseDialog( const std::vector<uint8_t> &_vData, MX_DIALOG &_dDialog ) {
		_dDialog = MX_DIALOG();
		uint16_t ui16Ver = 0, ui16Sig = 0;
		if ( !U16( _vData, 0, ui16Ver ) || !U16( _vData, 2, ui16Sig ) ) { return false; }
		size_t sOff = 0;
		uint16_t ui16Count = 0;
		auto fI16 = [&]( size_t _sAt, int16_t &_i16Val ) {
			uint16_t ui16Tmp = 0;
			const bool bOk = U16( _vData, _sAt, ui16Tmp );
			_i16Val = int16_t( ui16Tmp );
			return bOk;
		};
		if ( ui16Ver == 1 && ui16Sig == 0xFFFF ) {
			_dDialog.bExtended = true;
			if ( !U32( _vData, 4, _dDialog.ui32HelpId ) || !U32( _vData, 8, _dDialog.ui32ExStyle ) || !U32( _vData, 12, _dDialog.ui32Style ) || !U16( _vData, 16, ui16Count ) ||
				!fI16( 18, _dDialog.i16X ) || !fI16( 20, _dDialog.i16Y ) || !fI16( 22, _dDialog.i16Cx ) || !fI16( 24, _dDialog.i16Cy ) ) { return false; }
			sOff = 26;
		}
		else {
			if ( !U32( _vData, 0, _dDialog.ui32Style ) || !U32( _vData, 4, _dDialog.ui32ExStyle ) || !U16( _vData, 8, ui16Count ) ||
				!fI16( 10, _dDialog.i16X ) || !fI16( 12, _dDialog.i16Y ) || !fI16( 14, _dDialog.i16Cx ) || !fI16( 16, _dDialog.i16Cy ) ) { return false; }
			sOff = 18;
		}
		_dDialog.ui32DeclaredItems = ui16Count;
		if ( !SzOrOrd( _vData, sOff, _dDialog.sooMenu ) || !SzOrOrd( _vData, sOff, _dDialog.sooClass ) || !Sz( _vData, sOff, _dDialog.wsTitle ) ) { return false; }
		if ( _dDialog.ui32Style & 0x40 ) {
			_dDialog.bFont = true;
			if ( !U16( _vData, sOff, _dDialog.ui16PointSize ) ) { return false; }
			sOff += 2;
			if ( _dDialog.bExtended ) {
				if ( !U16( _vData, sOff, _dDialog.ui16Weight ) || sOff + 4 > _vData.size() ) { return false; }
				_dDialog.ui8Italic = _vData[sOff+2];
				_dDialog.ui8CharSet = _vData[sOff+3];
				sOff += 4;
			}
			if ( !Sz( _vData, sOff, _dDialog.wsFace ) ) { return false; }
		}
		for ( uint32_t I = 0; I < ui16Count; ++I ) {
			sOff = (sOff + 3) & ~size_t( 3 );
			MX_DIALOG_ITEM diItem;
			if ( _dDialog.bExtended ) {
				if ( !U32( _vData, sOff, diItem.ui32HelpId ) || !U32( _vData, sOff + 4, diItem.ui32ExStyle ) || !U32( _vData, sOff + 8, diItem.ui32Style ) ||
					!fI16( sOff + 12, diItem.i16X ) || !fI16( sOff + 14, diItem.i16Y ) || !fI16( sOff + 16, diItem.i16Cx ) || !fI16( sOff + 18, diItem.i16Cy ) ||
					!U32( _vData, sOff + 20, diItem.ui32Id ) ) { return false; }
				sOff += 24;
			}
			else {
				uint16_t ui16Id = 0;
				if ( !U32( _vData, sOff, diItem.ui32Style ) || !U32( _vData, sOff + 4, diItem.ui32ExStyle ) || !fI16( sOff + 8, diItem.i16X ) || !fI16( sOff + 10, diItem.i16Y ) ||
					!fI16( sOff + 12, diItem.i16Cx ) || !fI16( sOff + 14, diItem.i16Cy ) || !U16( _vData, sOff + 16, ui16Id ) ) { return false; }
				diItem.ui32Id = ui16Id;
				sOff += 18;
			}
			if ( !SzOrOrd( _vData, sOff, diItem.sooClass ) || !SzOrOrd( _vData, sOff, diItem.sooTitle ) || !U16( _vData, sOff, diItem.ui16ExtraBytes ) ) { return false; }
			sOff += 2;
			if ( sOff + diItem.ui16ExtraBytes > _vData.size() ) { return false; }
			sOff += diItem.ui16ExtraBytes;
			_dDialog.vItems.push_back( diItem );
		}
		return true;
	}

	/**
	 * Gets the name of a predefined control class atom.
	 *
	 * \param _ui16Atom The atom (0x80 to 0x85).
	 * \return Returns the class name, or "#atom".
	 **/
	std::wstring CPeResourceFormats::ClassAtomName( uint16_t _ui16Atom ) {
		switch ( _ui16Atom ) {
			case 0x80 : { return _DEC_WS_3DAAA90B_Button; }
			case 0x81 : { return _DEC_WS_21077124_Edit; }
			case 0x82 : { return _DEC_WS_876C2D13_Static; }
			case 0x83 : { return _DEC_WS_A4B6E4FD_ListBox; }
			case 0x84 : { return _DEC_WS_ED267367_ScrollBar; }
			case 0x85 : { return _DEC_WS_44B62E5F_ComboBox; }
			default : { return _DEC_WS_70659EFF__ + Dec( _ui16Atom ); }
		}
	}

	/**
	 * Formats a string-or-ordinal field.
	 *
	 * \param _sooField The field.
	 * \return Returns the text, or "#ordinal".
	 **/
	std::wstring CPeResourceFormats::SzOrOrdText( const MX_SZ_OR_ORD &_sooField ) {
		if ( _sooField.bOrdinal ) { return _DEC_WS_70659EFF__ + Dec( _sooField.ui16Ordinal ); }
		return _sooField.wsText;
	}

	/**
	 * Reads a version resource into a tree.
	 *
	 * \param _vData The RT_VERSION payload.
	 * \param _vnRoot Receives the root (VS_VERSION_INFO).
	 * \return Returns false if the root is malformed.
	 **/
	bool CPeResourceFormats::ParseVersion( const std::vector<uint8_t> &_vData, MX_VERSION_NODE &_vnRoot ) {
		_vnRoot = MX_VERSION_NODE();
		return ParseVersionNode( _vData, 0, _vData.size(), _vnRoot, 0 ) != 0;
	}

	/**
	 * Writes a version tree.
	 *
	 * \param _vnRoot The root.
	 * \return Returns the payload.
	 **/
	std::vector<uint8_t> CPeResourceFormats::BuildVersion( const MX_VERSION_NODE &_vnRoot ) {
		std::vector<uint8_t> vOut;
		BuildVersionNode( _vnRoot, vOut );
		return vOut;
	}

	/**
	 * Reads VS_FIXEDFILEINFO from a version tree.
	 *
	 * \param _vnRoot The root.
	 * \return Returns the fixed information.
	 **/
	CPeResourceFormats::MX_FIXED_VERSION CPeResourceFormats::FixedVersion( const MX_VERSION_NODE &_vnRoot ) {
		MX_FIXED_VERSION fvInfo;
		if ( _vnRoot.vValue.size() < 52 ) { return fvInfo; }
		for ( size_t I = 0; I < 13; ++I ) { U32( _vnRoot.vValue, I * 4, fvInfo.ui32Values[I] ); }
		fvInfo.bValid = fvInfo.ui32Values[0] == 0xFEEF04BD;
		return fvInfo;
	}

	/**
	 * Writes the file and product versions into VS_FIXEDFILEINFO.
	 *
	 * \param _vnRoot The root.
	 * \param _ui16File The file version (4 parts).
	 * \param _ui16Product The product version (4 parts).
	 * \return Returns false if the tree has no fixed information.
	 **/
	bool CPeResourceFormats::SetFixedVersion( MX_VERSION_NODE &_vnRoot, const uint16_t _ui16File[4], const uint16_t _ui16Product[4] ) {
		if ( !FixedVersion( _vnRoot ).bValid ) { return false; }
		auto fPut = [&]( size_t _sIndex, uint32_t _ui32Val ) {
			for ( size_t I = 0; I < 4; ++I ) { _vnRoot.vValue[_sIndex*4+I] = uint8_t( _ui32Val >> (I * 8) ); }
		};
		fPut( 2, (uint32_t( _ui16File[0] ) << 16) | _ui16File[1] );
		fPut( 3, (uint32_t( _ui16File[2] ) << 16) | _ui16File[3] );
		fPut( 4, (uint32_t( _ui16Product[0] ) << 16) | _ui16Product[1] );
		fPut( 5, (uint32_t( _ui16Product[2] ) << 16) | _ui16Product[3] );
		return true;
	}

	/**
	 * Gets every string of every StringFileInfo table.
	 *
	 * \param _vnRoot The root.
	 * \return Returns the strings, in order.
	 **/
	std::vector<CPeResourceFormats::MX_VERSION_STRING> CPeResourceFormats::VersionStrings( const MX_VERSION_NODE &_vnRoot ) {
		std::vector<MX_VERSION_STRING> vRet;
		const std::wstring wsSfi = _DEC_WS_719F5ADE_StringFileInfo;
		for ( auto & aChild : _vnRoot.vChildren ) {
			if ( aChild.wsKey != wsSfi ) { continue; }
			for ( auto & aTable : aChild.vChildren ) {
				for ( auto & aString : aTable.vChildren ) {
					MX_VERSION_STRING vsString;
					vsString.wsTable = aTable.wsKey;
					vsString.wsKey = aString.wsKey;
					vsString.wsValue = NodeText( aString );
					vRet.push_back( vsString );
				}
			}
		}
		return vRet;
	}

	/**
	 * Changes the value of an existing string, or adds it to its table (creating the table if needed).
	 *
	 * \param _vnRoot The root.
	 * \param _vsString The table, key, and new value.
	 * \return Returns true if the tree was changed.
	 **/
	bool CPeResourceFormats::SetVersionString( MX_VERSION_NODE &_vnRoot, const MX_VERSION_STRING &_vsString ) {
		const std::wstring wsSfi = _DEC_WS_719F5ADE_StringFileInfo;
		auto fValue = [&]( MX_VERSION_NODE &_vnNode ) {
			std::vector<uint8_t> vValue;
			for ( wchar_t wcChar : _vsString.wsValue ) { PutU16( vValue, uint16_t( wcChar ) ); }
			PutU16( vValue, 0 );
			if ( vValue == _vnNode.vValue && _vnNode.ui16Type == 1 ) { return false; }
			_vnNode.vValue = vValue;
			_vnNode.ui16Type = 1;
			_vnNode.bDirty = true;
			return true;
		};
		MX_VERSION_NODE * pvnSfi = nullptr;
		for ( auto & aChild : _vnRoot.vChildren ) {
			if ( aChild.wsKey == wsSfi ) {
				pvnSfi = &aChild;
				break;
			}
		}
		if ( !pvnSfi ) {
			MX_VERSION_NODE vnSfi;
			vnSfi.wsKey = wsSfi;
			vnSfi.ui16Type = 1;
			_vnRoot.vChildren.insert( _vnRoot.vChildren.begin(), vnSfi );
			pvnSfi = &_vnRoot.vChildren[0];
		}
		MX_VERSION_NODE * pvnTable = nullptr;
		for ( auto & aTable : pvnSfi->vChildren ) {
			if ( aTable.wsKey == _vsString.wsTable ) {
				pvnTable = &aTable;
				break;
			}
		}
		if ( !pvnTable ) {
			MX_VERSION_NODE vnTable;
			vnTable.wsKey = _vsString.wsTable;
			vnTable.ui16Type = 1;
			pvnSfi->vChildren.push_back( vnTable );
			pvnTable = &pvnSfi->vChildren.back();
		}
		for ( auto & aString : pvnTable->vChildren ) {
			if ( aString.wsKey == _vsString.wsKey ) { return fValue( aString ); }
		}
		MX_VERSION_NODE vnString;
		vnString.wsKey = _vsString.wsKey;
		fValue( vnString );
		pvnTable->vChildren.push_back( vnString );
		return true;
	}

	/**
	 * Gets the language/code-page pairs of VarFileInfo\Translation.
	 *
	 * \param _vnRoot The root.
	 * \return Returns the pairs (language in the low 16 bits, code page in the high 16 bits).
	 **/
	std::vector<uint32_t> CPeResourceFormats::VersionTranslations( const MX_VERSION_NODE &_vnRoot ) {
		std::vector<uint32_t> vRet;
		const std::wstring wsVfi = _DEC_WS_8E3B96A3_VarFileInfo, wsTrans = _DEC_WS_32F5CAB8_Translation;
		for ( auto & aChild : _vnRoot.vChildren ) {
			if ( aChild.wsKey != wsVfi ) { continue; }
			for ( auto & aVar : aChild.vChildren ) {
				if ( aVar.wsKey != wsTrans ) { continue; }
				for ( size_t I = 0; I + 4 <= aVar.vValue.size() && vRet.size() < 256; I += 4 ) {
					uint32_t ui32Pair = 0;
					U32( aVar.vValue, I, ui32Pair );
					vRet.push_back( ui32Pair );
				}
			}
		}
		return vRet;
	}

	/**
	 * Formats a version resource as a report.
	 *
	 * \param _vnRoot The root.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourceFormats::VersionReport( const MX_VERSION_NODE &_vnRoot ) {
		std::wstring wsText;
		auto fLine = [&]( const std::wstring &_wsLabel, const std::wstring &_wsValue ) {
			wsText += _wsLabel;
			if ( _wsValue.size() ) {
				wsText += _DEC_WS_5F1EEC4E___;
				wsText += _wsValue;
			}
			wsText.push_back( L'\r' );
			wsText.push_back( L'\n' );
		};
		const MX_FIXED_VERSION fvInfo = FixedVersion( _vnRoot );
		fLine( _DEC_WS_1A8A9F7D_VS_FIXEDFILEINFO, std::wstring() );
		if ( fvInfo.bValid ) {
			fLine( _DEC_WS_78A5C3D7___FileVersion, VersionText( fvInfo.ui32Values[2], fvInfo.ui32Values[3] ) );
			fLine( _DEC_WS_847043D1___ProductVersion, VersionText( fvInfo.ui32Values[4], fvInfo.ui32Values[5] ) );
			fLine( _DEC_WS_05760842___FileFlagsMask, Hex( fvInfo.ui32Values[6], 8 ) );
			fLine( _DEC_WS_D8A3DD2D___FileFlags, Hex( fvInfo.ui32Values[7], 8 ) );
			fLine( _DEC_WS_A4A56A1A___FileOS, Hex( fvInfo.ui32Values[8], 8 ) );
			fLine( _DEC_WS_FCB63B4E___FileType, Hex( fvInfo.ui32Values[9], 8 ) );
			fLine( _DEC_WS_92D235B6___FileSubtype, Hex( fvInfo.ui32Values[10], 8 ) );
			fLine( _DEC_WS_DAF65B1D___FileDate, Hex( (uint64_t( fvInfo.ui32Values[11] ) << 32) | fvInfo.ui32Values[12], 16 ) );
		}
		else { fLine( _DEC_WS_72AF3671____not_present_, std::wstring() ); }
		std::wstring wsTable;
		for ( auto & aString : VersionStrings( _vnRoot ) ) {
			if ( aString.wsTable != wsTable ) {
				wsTable = aString.wsTable;
				fLine( _DEC_WS_8876AFCC_StringFileInfo_ + wsTable, std::wstring() );
			}
			fLine( _DEC_WS_EF331695___ + aString.wsKey, aString.wsValue );
		}
		const std::vector<uint32_t> vTrans = VersionTranslations( _vnRoot );
		if ( vTrans.size() ) {
			std::wstring wsPairs;
			for ( auto aPair : vTrans ) {
				if ( wsPairs.size() ) { wsPairs += _DEC_WS_43865999___; }
				wsPairs += Hex( aPair & 0xFFFF, 4 ) + _DEC_WS_79D3D2D4__ + Dec( aPair >> 16 );
			}
			fLine( _DEC_WS_3AD8992E_VarFileInfo_Translation, wsPairs );
		}
		return wsText;
	}

	/**
	 * Formats a version number held in two DWORDs.
	 *
	 * \param _ui32Ms The high DWORD.
	 * \param _ui32Ls The low DWORD.
	 * \return Returns the text (a.b.c.d).
	 **/
	std::wstring CPeResourceFormats::VersionText( uint32_t _ui32Ms, uint32_t _ui32Ls ) {
		return Dec( _ui32Ms >> 16 ) + _DEC_WS_0ED4E242__ + Dec( _ui32Ms & 0xFFFF ) + _DEC_WS_0ED4E242__ + Dec( _ui32Ls >> 16 ) + _DEC_WS_0ED4E242__ + Dec( _ui32Ls & 0xFFFF );
	}

	/**
	 * Decodes text, detecting its encoding.
	 *
	 * \param _vData The bytes.
	 * \param _teEncoding Receives the encoding.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourceFormats::DecodeText( const std::vector<uint8_t> &_vData, MX_TEXT_ENCODING &_teEncoding ) {
		std::wstring wsText;
		size_t sLen = _vData.size();
		if ( sLen >= 2 && _vData[0] == 0xFF && _vData[1] == 0xFE ) {
			_teEncoding = MX_TE_UTF16LE;
			for ( size_t I = 2; I + 1 < sLen; I += 2 ) { wsText.push_back( wchar_t( _vData[I] | (uint16_t( _vData[I+1] ) << 8) ) ); }
		}
		else if ( sLen >= 2 && _vData[0] == 0xFE && _vData[1] == 0xFF ) {
			_teEncoding = MX_TE_UTF16BE;
			for ( size_t I = 2; I + 1 < sLen; I += 2 ) { wsText.push_back( wchar_t( (uint16_t( _vData[I] ) << 8) | _vData[I+1] ) ); }
		}
		else if ( sLen >= 3 && _vData[0] == 0xEF && _vData[1] == 0xBB && _vData[2] == 0xBF ) {
			_teEncoding = MX_TE_UTF8_BOM;
			wsText = Utf8ToWide( _vData.data() + 3, sLen - 3 );
		}
		else if ( sLen >= 4 && (sLen % 2) == 0 && _vData[1] == 0 && _vData[3] == 0 && _vData[0] && _vData[2] ) {
			_teEncoding = MX_TE_UTF16LE_NOBOM;
			for ( size_t I = 0; I + 1 < sLen; I += 2 ) { wsText.push_back( wchar_t( _vData[I] | (uint16_t( _vData[I+1] ) << 8) ) ); }
		}
		else {
			_teEncoding = MX_TE_UTF8;
			wsText = Utf8ToWide( _vData.data(), sLen );
		}
		while ( wsText.size() && wsText.back() == 0 ) { wsText.pop_back(); }
		return wsText;
	}

	/**
	 * Encodes text.
	 *
	 * \param _wsText The text.
	 * \param _teEncoding The encoding.
	 * \return Returns the bytes.
	 **/
	std::vector<uint8_t> CPeResourceFormats::EncodeText( const std::wstring &_wsText, MX_TEXT_ENCODING _teEncoding ) {
		std::vector<uint8_t> vOut;
		switch ( _teEncoding ) {
			case MX_TE_UTF16LE : {
				vOut.push_back( 0xFF );
				vOut.push_back( 0xFE );
				for ( wchar_t wcChar : _wsText ) { PutU16( vOut, uint16_t( wcChar ) ); }
				break;
			}
			case MX_TE_UTF16LE_NOBOM : {
				for ( wchar_t wcChar : _wsText ) { PutU16( vOut, uint16_t( wcChar ) ); }
				break;
			}
			case MX_TE_UTF16BE : {
				vOut.push_back( 0xFE );
				vOut.push_back( 0xFF );
				for ( wchar_t wcChar : _wsText ) {
					vOut.push_back( uint8_t( uint16_t( wcChar ) >> 8 ) );
					vOut.push_back( uint8_t( wcChar ) );
				}
				break;
			}
			default : {
				if ( _teEncoding == MX_TE_UTF8_BOM ) {
					vOut.push_back( 0xEF );
					vOut.push_back( 0xBB );
					vOut.push_back( 0xBF );
				}
				const std::string sUtf8 = WideToUtf8( _wsText );
				vOut.insert( vOut.end(), sUtf8.begin(), sUtf8.end() );
			}
		}
		return vOut;
	}

	/**
	 * Converts UTF-8 to UTF-16 (invalid sequences become U+FFFD).
	 *
	 * \param _pui8Data The bytes.
	 * \param _sLen The number of bytes.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourceFormats::Utf8ToWide( const uint8_t * _pui8Data, size_t _sLen ) {
		std::wstring wsText;
		wsText.reserve( _sLen );
		size_t I = 0;
		while ( I < _sLen ) {
			const uint8_t ui8Lead = _pui8Data[I];
			uint32_t ui32Cp = 0;
			size_t sExtra = 0;
			if ( ui8Lead < 0x80 ) { ui32Cp = ui8Lead; }
			else if ( (ui8Lead & 0xE0) == 0xC0 ) { ui32Cp = ui8Lead & 0x1F; sExtra = 1; }
			else if ( (ui8Lead & 0xF0) == 0xE0 ) { ui32Cp = ui8Lead & 0x0F; sExtra = 2; }
			else if ( (ui8Lead & 0xF8) == 0xF0 ) { ui32Cp = ui8Lead & 0x07; sExtra = 3; }
			else {
				wsText.push_back( wchar_t( 0xFFFD ) );
				++I;
				continue;
			}
			bool bOk = I + sExtra < _sLen + (sExtra ? 0 : 1);
			for ( size_t J = 1; J <= sExtra && bOk; ++J ) {
				if ( I + J >= _sLen || (_pui8Data[I+J] & 0xC0) != 0x80 ) { bOk = false; }
				else { ui32Cp = (ui32Cp << 6) | (_pui8Data[I+J] & 0x3F); }
			}
			if ( !bOk || ui32Cp > 0x10FFFF || (sExtra == 1 && ui32Cp < 0x80) || (sExtra == 2 && ui32Cp < 0x800) || (sExtra == 3 && ui32Cp < 0x10000) ) {
				wsText.push_back( wchar_t( 0xFFFD ) );
				++I;
				continue;
			}
			if ( ui32Cp >= 0x10000 ) {
				ui32Cp -= 0x10000;
				wsText.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
				wsText.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
			}
			else { wsText.push_back( wchar_t( ui32Cp ) ); }
			I += sExtra + 1;
		}
		return wsText;
	}

	/**
	 * Converts UTF-16 to UTF-8.
	 *
	 * \param _wsText The text.
	 * \return Returns the bytes.
	 **/
	std::string CPeResourceFormats::WideToUtf8( const std::wstring &_wsText ) {
		std::string sOut;
		sOut.reserve( _wsText.size() );
		for ( size_t I = 0; I < _wsText.size(); ++I ) {
			uint32_t ui32Cp = uint16_t( _wsText[I] );
			if ( ui32Cp >= 0xD800 && ui32Cp <= 0xDBFF && I + 1 < _wsText.size() && uint16_t( _wsText[I+1] ) >= 0xDC00 && uint16_t( _wsText[I+1] ) <= 0xDFFF ) {
				ui32Cp = 0x10000 + ((ui32Cp - 0xD800) << 10) + (uint16_t( _wsText[I+1] ) - 0xDC00);
				++I;
			}
			else if ( ui32Cp >= 0xD800 && ui32Cp <= 0xDFFF ) { ui32Cp = 0xFFFD; }
			if ( ui32Cp < 0x80 ) { sOut.push_back( char( ui32Cp ) ); }
			else if ( ui32Cp < 0x800 ) {
				sOut.push_back( char( 0xC0 | (ui32Cp >> 6) ) );
				sOut.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
			else if ( ui32Cp < 0x10000 ) {
				sOut.push_back( char( 0xE0 | (ui32Cp >> 12) ) );
				sOut.push_back( char( 0x80 | ((ui32Cp >> 6) & 0x3F) ) );
				sOut.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
			else {
				sOut.push_back( char( 0xF0 | (ui32Cp >> 18) ) );
				sOut.push_back( char( 0x80 | ((ui32Cp >> 12) & 0x3F) ) );
				sOut.push_back( char( 0x80 | ((ui32Cp >> 6) & 0x3F) ) );
				sOut.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
		}
		return sOut;
	}

	/**
	 * Gets the name of an encoding.
	 *
	 * \param _teEncoding The encoding.
	 * \return Returns the name.
	 **/
	std::wstring CPeResourceFormats::EncodingName( MX_TEXT_ENCODING _teEncoding ) {
		switch ( _teEncoding ) {
			case MX_TE_UTF8_BOM : { return _DEC_WS_FD496BEC_UTF_8_with_BOM; }
			case MX_TE_UTF16LE : { return _DEC_WS_A55A792C_UTF_16_LE_with_BOM; }
			case MX_TE_UTF16LE_NOBOM : { return _DEC_WS_B87F7EBD_UTF_16_LE; }
			case MX_TE_UTF16BE : { return _DEC_WS_F72C522A_UTF_16_BE_with_BOM; }
			default : { return _DEC_WS_0E813C50_UTF_8; }
		}
	}

	/**
	 * Reads the settings of a manifest.
	 *
	 * \param _wsXml The manifest.
	 * \return Returns the settings.
	 **/
	CPeResourceFormats::MX_MANIFEST_INFO CPeResourceFormats::ParseManifest( const std::wstring &_wsXml ) {
		MX_MANIFEST_INFO miInfo;
		size_t sPos = 0;
		miInfo.wsExecutionLevel = XmlAttribute( _wsXml, _DEC_WS_D5CA6B1D_requestedExecutionLevel, _DEC_WS_9AEACC13_level, sPos );
		sPos = 0;
		miInfo.wsUiAccess = XmlAttribute( _wsXml, _DEC_WS_D5CA6B1D_requestedExecutionLevel, _DEC_WS_2FBBC66A_uiAccess, sPos );
		const size_t sDependency = FindElement( _wsXml, _DEC_WS_2F585505_dependency, 0 );
		sPos = 0;
		const std::wstring wsName = XmlAttribute( _wsXml, _DEC_WS_363E9FD1_assemblyIdentity, _DEC_WS_5E237E06_name, sPos );
		if ( sPos != std::wstring::npos && (sDependency == std::wstring::npos || sPos < sDependency) ) {
			miInfo.wsIdentityName = wsName;
			size_t sVer = sPos;
			miInfo.wsIdentityVersion = XmlAttribute( _wsXml, _DEC_WS_363E9FD1_assemblyIdentity, _DEC_WS_BF1CD3C3_version, sVer );
		}
		miInfo.wsDpiAware = XmlText( _wsXml, _DEC_WS_08AF39F9_dpiAware );
		miInfo.wsDpiAwareness = XmlText( _wsXml, _DEC_WS_8E2FF372_dpiAwareness );
		miInfo.wsLongPathAware = XmlText( _wsXml, _DEC_WS_984E2A5D_longPathAware );
		size_t sFrom = 0;
		while ( miInfo.vSupportedOs.size() < 32 ) {
			size_t sAt = sFrom;
			std::wstring wsId = XmlAttribute( _wsXml, _DEC_WS_B1377807_supportedOS, _DEC_WS_2ABD43F2_Id, sAt );
			if ( sAt == std::wstring::npos ) { break; }
			std::wstring wsLower = wsId;
			for ( auto & aChar : wsLower ) {
				if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar - L'A' + L'a' ); }
			}
			wsLower.erase( std::remove_if( wsLower.begin(), wsLower.end(), []( wchar_t _wcChar ) { return _wcChar == L'{' || _wcChar == L'}' || _wcChar == L' '; } ), wsLower.end() );
			if ( wsLower == _DEC_WS_ABC50A45_e2011457_1546_43c5_a5fe_008deee3d3f0 ) { wsId = _DEC_WS_3D9798AD_Windows_Vista; }
			else if ( wsLower == _DEC_WS_3717B004_35138b9a_5d96_4fbd_8e2d_a2440225f93a ) { wsId = _DEC_WS_E176D668_Windows_7; }
			else if ( wsLower == _DEC_WS_4BD75C39_4a2f28e3_53b9_4441_ba9c_d69d4a4a6e38 ) { wsId = _DEC_WS_71C9CBF9_Windows_8; }
			else if ( wsLower == _DEC_WS_5BAB3436_1f676c76_80e1_4239_95bb_83d0f6d0da78 ) { wsId = _DEC_WS_D2C82BEC_Windows_8_1; }
			else if ( wsLower == _DEC_WS_402D7727_8e0f7a12_bfb3_4fe8_b9a5_48fd50a15a9a ) { wsId = _DEC_WS_A1BA752F_Windows_10_and_11; }
			miInfo.vSupportedOs.push_back( wsId );
			const size_t sGt = _wsXml.find( L'>', sAt );
			sFrom = sGt == std::wstring::npos ? std::wstring::npos : sGt + 1;
			if ( sFrom == std::wstring::npos ) { break; }
		}
		sFrom = sDependency;
		while ( sFrom != std::wstring::npos && miInfo.vDependencies.size() < 32 ) {
			size_t sAt = sFrom;
			const std::wstring wsDep = XmlAttribute( _wsXml, _DEC_WS_363E9FD1_assemblyIdentity, _DEC_WS_5E237E06_name, sAt );
			if ( sAt == std::wstring::npos ) { break; }
			size_t sVer = sAt;
			const std::wstring wsVer = XmlAttribute( _wsXml, _DEC_WS_363E9FD1_assemblyIdentity, _DEC_WS_BF1CD3C3_version, sVer );
			miInfo.vDependencies.push_back( wsVer.size() ? wsDep + _DEC_WS_E96CCF45__ + wsVer : wsDep );
			const size_t sGt = _wsXml.find( L'>', sAt );
			sFrom = sGt == std::wstring::npos ? std::wstring::npos : sGt + 1;
		}
		return miInfo;
	}

	/**
	 * Checks that XML is well formed (balanced elements, quoted attributes, and terminated comments and declarations).
	 *
	 * \param _wsXml The XML.
	 * \param _wsError Receives the problem and its line on failure.
	 * \return Returns true if the XML is well formed.
	 **/
	bool CPeResourceFormats::CheckXml( const std::wstring &_wsXml, std::wstring &_wsError ) {
		std::vector<std::wstring> vStack;
		size_t I = 0;
		bool bRoot = false;
		auto fLine = [&]( size_t _sAt ) {
			size_t sLine = 1;
			for ( size_t J = 0; J < _sAt && J < _wsXml.size(); ++J ) {
				if ( _wsXml[J] == L'\n' ) { ++sLine; }
			}
			return _DEC_WS_C26F1A7C___line_ + Dec( sLine ) + _DEC_WS_90B077E1__;
		};
		auto fFail = [&]( const std::wstring &_wsWhat, size_t _sAt ) {
			_wsError = _wsWhat + fLine( _sAt );
			return false;
		};
		auto fNameChar = []( wchar_t _wcChar ) {
			return (_wcChar >= L'a' && _wcChar <= L'z') || (_wcChar >= L'A' && _wcChar <= L'Z') || (_wcChar >= L'0' && _wcChar <= L'9') ||
				_wcChar == L'_' || _wcChar == L':' || _wcChar == L'-' || _wcChar == L'.' || _wcChar >= 0x80;
		};
		while ( I < _wsXml.size() ) {
			if ( _wsXml[I] != L'<' ) {
				if ( vStack.empty() && _wsXml[I] > L' ' && _wsXml[I] != 0xFEFF ) { return fFail( _DEC_WS_AD09F473_Text_outside_the_root_element, I ); }
				++I;
				continue;
			}
			const size_t sStart = I;
			if ( _wsXml.compare( I, 4, _DEC_WS_C7C3B248_____ ) == 0 ) {
				const size_t sEnd = _wsXml.find( _DEC_WS_2E9F4BE5____, I + 4 );
				if ( sEnd == std::wstring::npos ) { return fFail( _DEC_WS_FA5919F6_A_comment_is_not_closed, sStart ); }
				I = sEnd + 3;
				continue;
			}
			if ( _wsXml.compare( I, 9, _DEC_WS_437B31AA____CDATA_ ) == 0 ) {
				const size_t sEnd = _wsXml.find( _DEC_WS_55515A43____, I + 9 );
				if ( sEnd == std::wstring::npos ) { return fFail( _DEC_WS_37FB20E4_A_CDATA_section_is_not_closed, sStart ); }
				I = sEnd + 3;
				continue;
			}
			if ( _wsXml.compare( I, 2, _DEC_WS_844C463D___ ) == 0 ) {
				const size_t sEnd = _wsXml.find( _DEC_WS_D8662568___, I + 2 );
				if ( sEnd == std::wstring::npos ) { return fFail( _DEC_WS_3CCFA83B_A_processing_instruction_is_not_closed, sStart ); }
				I = sEnd + 2;
				continue;
			}
			if ( _wsXml.compare( I, 2, _DEC_WS_7E437B5E___ ) == 0 ) {
				const size_t sEnd = _wsXml.find( L'>', I + 2 );
				if ( sEnd == std::wstring::npos ) { return fFail( _DEC_WS_4D16A5C5_A_declaration_is_not_closed, sStart ); }
				I = sEnd + 1;
				continue;
			}
			const bool bClose = I + 1 < _wsXml.size() && _wsXml[I+1] == L'/';
			I += bClose ? 2 : 1;
			const size_t sNameStart = I;
			while ( I < _wsXml.size() && fNameChar( _wsXml[I] ) ) { ++I; }
			if ( I == sNameStart ) { return fFail( _DEC_WS_EA457D82_An_element_has_no_name, sStart ); }
			const std::wstring wsName = _wsXml.substr( sNameStart, I - sNameStart );
			bool bSelf = false;
			while ( true ) {
				while ( I < _wsXml.size() && (_wsXml[I] == L' ' || _wsXml[I] == L'\t' || _wsXml[I] == L'\r' || _wsXml[I] == L'\n') ) { ++I; }
				if ( I >= _wsXml.size() ) { return fFail( _DEC_WS_CB12E6C6_A_tag_is_not_closed, sStart ); }
				if ( _wsXml[I] == L'>' ) {
					++I;
					break;
				}
				if ( _wsXml[I] == L'/' && !bClose && I + 1 < _wsXml.size() && _wsXml[I+1] == L'>' ) {
					bSelf = true;
					I += 2;
					break;
				}
				if ( bClose ) { return fFail( _DEC_WS_884838EE_A_closing_tag_has_extra_content, sStart ); }
				const size_t sAttr = I;
				while ( I < _wsXml.size() && fNameChar( _wsXml[I] ) ) { ++I; }
				if ( I == sAttr ) { return fFail( _DEC_WS_C995FE3B_An_attribute_name_is_not_valid, sAttr ); }
				while ( I < _wsXml.size() && _wsXml[I] == L' ' ) { ++I; }
				if ( I >= _wsXml.size() || _wsXml[I] != L'=' ) { return fFail( _DEC_WS_C3CD7874_An_attribute_has_no_value, sAttr ); }
				++I;
				while ( I < _wsXml.size() && _wsXml[I] == L' ' ) { ++I; }
				if ( I >= _wsXml.size() || (_wsXml[I] != L'"' && _wsXml[I] != L'\'') ) { return fFail( _DEC_WS_5E1C28F1_An_attribute_value_is_not_quoted, sAttr ); }
				const wchar_t wcQuote = _wsXml[I];
				const size_t sEnd = _wsXml.find( wcQuote, I + 1 );
				if ( sEnd == std::wstring::npos ) { return fFail( _DEC_WS_78BD6817_An_attribute_value_is_not_closed, sAttr ); }
				if ( _wsXml.find( L'<', I + 1 ) < sEnd ) { return fFail( _DEC_WS_0DBCB058_An_attribute_value_contains________, sAttr ); }
				I = sEnd + 1;
			}
			if ( bClose ) {
				if ( vStack.empty() || vStack.back() != wsName ) {
					return fFail( vStack.empty() ? (_DEC_WS_6377F7DE_Unexpected_closing_tag___ + wsName + _DEC_WS_1363F226__) : (_DEC_WS_99FB5659___ + wsName + _DEC_WS_49975957___does_not_match__ + vStack.back() + _DEC_WS_1363F226__), sStart );
				}
				vStack.pop_back();
			}
			else if ( !bSelf ) {
				if ( vStack.empty() && bRoot ) { return fFail( _DEC_WS_9489E1A3_More_than_one_root_element, sStart ); }
				vStack.push_back( wsName );
				bRoot = true;
				if ( vStack.size() > 256 ) { return fFail( _DEC_WS_E5C6F83E_Elements_are_nested_too_deeply, sStart ); }
			}
			else if ( vStack.empty() ) {
				if ( bRoot ) { return fFail( _DEC_WS_9489E1A3_More_than_one_root_element, sStart ); }
				bRoot = true;
			}
		}
		if ( vStack.size() ) { return fFail( _DEC_WS_FD6D930A__ + vStack.back() + _DEC_WS_791BFEF9___is_not_closed, _wsXml.size() ); }
		if ( !bRoot ) {
			_wsError = _DEC_WS_29BAAC38_There_is_no_root_element;
			return false;
		}
		return true;
	}

	/**
	 * Reads a message table.
	 *
	 * \param _vData The RT_MESSAGETABLE payload.
	 * \param _vMessages Receives the messages.
	 * \return Returns false if the table is malformed (the messages read so far are kept).
	 **/
	bool CPeResourceFormats::ParseMessageTable( const std::vector<uint8_t> &_vData, std::vector<MX_MESSAGE> &_vMessages ) {
		_vMessages.clear();
		uint32_t ui32Blocks = 0;
		if ( !U32( _vData, 0, ui32Blocks ) || ui32Blocks > 0x10000 ) { return false; }
		bool bRet = true;
		for ( uint32_t I = 0; I < ui32Blocks; ++I ) {
			uint32_t ui32Low = 0, ui32High = 0, ui32Off = 0;
			if ( !U32( _vData, 4 + size_t( I ) * 12, ui32Low ) || !U32( _vData, 8 + size_t( I ) * 12, ui32High ) || !U32( _vData, 12 + size_t( I ) * 12, ui32Off ) ) { return false; }
			if ( ui32High < ui32Low ) {
				bRet = false;
				continue;
			}
			size_t sOff = ui32Off;
			for ( uint64_t ui64Id = ui32Low; ui64Id <= ui32High && _vMessages.size() < 0x10000; ++ui64Id ) {
				uint16_t ui16Len = 0, ui16Flags = 0;
				if ( !U16( _vData, sOff, ui16Len ) || !U16( _vData, sOff + 2, ui16Flags ) || ui16Len < 4 || sOff + ui16Len > _vData.size() ) {
					bRet = false;
					break;
				}
				MX_MESSAGE mMsg;
				mMsg.ui32Id = uint32_t( ui64Id );
				mMsg.ui16Length = ui16Len;
				mMsg.ui32Block = I;
				mMsg.bUnicode = (ui16Flags & 1) != 0;
				if ( mMsg.bUnicode ) {
					for ( size_t J = sOff + 4; J + 1 < sOff + ui16Len; J += 2 ) {
						const wchar_t wcChar = wchar_t( _vData[J] | (uint16_t( _vData[J+1] ) << 8) );
						if ( !wcChar ) { break; }
						mMsg.wsText.push_back( wcChar );
					}
				}
				else {
					size_t sEnd = sOff + 4;
					while ( sEnd < sOff + ui16Len && _vData[sEnd] ) { ++sEnd; }
					mMsg.wsText = Utf8ToWide( &_vData[sOff+4], sEnd - (sOff + 4) );
				}
				while ( mMsg.wsText.size() && (mMsg.wsText.back() == L'\n' || mMsg.wsText.back() == L'\r') ) { mMsg.wsText.pop_back(); }
				_vMessages.push_back( mMsg );
				sOff += ui16Len;
			}
		}
		return bRet;
	}

	/**
	 * Infers the format of a payload from its first bytes.
	 *
	 * \param _vData The payload.
	 * \return Returns the format (MX_DATA_FORMAT).
	 **/
	CPeResourceFormats::MX_DATA_FORMAT CPeResourceFormats::DetectFormat( const std::vector<uint8_t> &_vData ) {
		const size_t sLen = _vData.size();
		if ( !sLen ) { return MX_DF_EMPTY; }
		auto fStarts = [&]( const uint8_t * _pui8Sig, size_t _sSigLen ) { return sLen >= _sSigLen && std::memcmp( _vData.data(), _pui8Sig, _sSigLen ) == 0; };
		const uint8_t ui8Png[] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
		const uint8_t ui8Jpeg[] = { 0xFF, 0xD8, 0xFF };
		const uint8_t ui8Gif[] = { 'G', 'I', 'F', '8' };
		const uint8_t ui8Zip[] = { 'P', 'K', 0x03, 0x04 };
		const uint8_t ui87z[] = { '7', 'z', 0xBC, 0xAF, 0x27, 0x1C };
		const uint8_t ui8Rar[] = { 'R', 'a', 'r', '!', 0x1A, 0x07 };
		const uint8_t ui8Gz[] = { 0x1F, 0x8B };
		const uint8_t ui8Cab[] = { 'M', 'S', 'C', 'F' };
		const uint8_t ui8Ico[] = { 0, 0, 1, 0 };
		if ( fStarts( ui8Png, sizeof( ui8Png ) ) ) { return MX_DF_PNG; }
		if ( fStarts( ui8Jpeg, sizeof( ui8Jpeg ) ) ) { return MX_DF_JPEG; }
		if ( fStarts( ui8Gif, sizeof( ui8Gif ) ) ) { return MX_DF_GIF; }
		if ( fStarts( ui8Zip, sizeof( ui8Zip ) ) ) { return MX_DF_ZIP; }
		if ( fStarts( ui87z, sizeof( ui87z ) ) ) { return MX_DF_7Z; }
		if ( fStarts( ui8Rar, sizeof( ui8Rar ) ) ) { return MX_DF_RAR; }
		if ( fStarts( ui8Gz, sizeof( ui8Gz ) ) ) { return MX_DF_GZIP; }
		if ( fStarts( ui8Cab, sizeof( ui8Cab ) ) ) { return MX_DF_CAB; }
		if ( sLen >= 64 && _vData[0] == 'M' && _vData[1] == 'Z' ) { return MX_DF_PE; }
		if ( sLen >= 26 && _vData[0] == 'B' && _vData[1] == 'M' ) { return MX_DF_BMP; }
		if ( sLen >= 22 && fStarts( ui8Ico, sizeof( ui8Ico ) ) && (_vData[4] || _vData[5]) ) { return MX_DF_ICO; }
		MX_TEXT_ENCODING teEnc;
		const std::vector<uint8_t> vHead( _vData.begin(), _vData.begin() + std::min<size_t>( sLen, 4096 ) );
		const std::wstring wsText = DecodeText( vHead, teEnc );
		if ( wsText.empty() ) { return MX_DF_BINARY; }
		size_t sBad = 0;
		for ( wchar_t wcChar : wsText ) {
			if ( (wcChar < 0x20 && wcChar != L'\t' && wcChar != L'\r' && wcChar != L'\n') || wcChar == 0xFFFD ) { ++sBad; }
		}
		if ( sBad * 20 > wsText.size() ) { return MX_DF_BINARY; }
		size_t sFirst = 0;
		while ( sFirst < wsText.size() && (wsText[sFirst] == L' ' || wsText[sFirst] == L'\t' || wsText[sFirst] == L'\r' || wsText[sFirst] == L'\n' || wsText[sFirst] == 0xFEFF) ) { ++sFirst; }
		if ( sFirst < wsText.size() ) {
			if ( wsText[sFirst] == L'<' ) { return MX_DF_XML; }
			if ( wsText[sFirst] == L'{' || wsText[sFirst] == L'[' ) { return MX_DF_JSON; }
		}
		return MX_DF_TEXT;
	}

	/**
	 * Gets the name of an inferred format.
	 *
	 * \param _dfFormat The format.
	 * \return Returns the name.
	 **/
	std::wstring CPeResourceFormats::FormatName( MX_DATA_FORMAT _dfFormat ) {
		switch ( _dfFormat ) {
			case MX_DF_EMPTY : { return _DEC_WS_A90612C0_Empty; }
			case MX_DF_TEXT : { return _DEC_WS_9BB908F9_Text; }
			case MX_DF_XML : { return _DEC_WS_A7539AE9_XML; }
			case MX_DF_JSON : { return _DEC_WS_5D92C8F1_JSON; }
			case MX_DF_PE : { return _DEC_WS_C9DFE1FF_Executable_image__MZ_; }
			case MX_DF_PNG : { return _DEC_WS_2D533884_PNG_image; }
			case MX_DF_JPEG : { return _DEC_WS_FC22CF63_JPEG_image; }
			case MX_DF_GIF : { return _DEC_WS_49401591_GIF_image; }
			case MX_DF_BMP : { return _DEC_WS_8393F7D0_BMP_image; }
			case MX_DF_ICO : { return _DEC_WS_50EF4955_ICO_CUR_file; }
			case MX_DF_ZIP : { return _DEC_WS_508DB9E4_ZIP_archive; }
			case MX_DF_7Z : { return _DEC_WS_0546FE98_7_Zip_archive; }
			case MX_DF_RAR : { return _DEC_WS_D76F30D3_RAR_archive; }
			case MX_DF_GZIP : { return _DEC_WS_2105A74A_gzip_stream; }
			case MX_DF_CAB : { return _DEC_WS_EF164557_Cabinet_archive; }
			default : { return _DEC_WS_59B487DB_Unknown_binary_data; }
		}
	}

	/**
	 * Gets the file extension of an inferred format (including the dot).
	 *
	 * \param _dfFormat The format.
	 * \return Returns the extension (".bin" for unknown formats).
	 **/
	std::wstring CPeResourceFormats::FormatExtension( MX_DATA_FORMAT _dfFormat ) {
		switch ( _dfFormat ) {
			case MX_DF_TEXT : { return _DEC_WS_82DF8146__txt; }
			case MX_DF_XML : { return _DEC_WS_AF1C0660__xml; }
			case MX_DF_JSON : { return _DEC_WS_F2909C21__json; }
			case MX_DF_PE : { return _DEC_WS_F58B68F3__exe; }
			case MX_DF_PNG : { return _DEC_WS_1DF0DD93__png; }
			case MX_DF_JPEG : { return _DEC_WS_D800C4EA__jpg; }
			case MX_DF_GIF : { return _DEC_WS_3CDFCE37__gif; }
			case MX_DF_BMP : { return _DEC_WS_AAAC7C89__bmp; }
			case MX_DF_ICO : { return _DEC_WS_B572B313__ico; }
			case MX_DF_ZIP : { return _DEC_WS_DCF54B45__zip; }
			case MX_DF_7Z : { return _DEC_WS_ED458AEE__7z; }
			case MX_DF_RAR : { return _DEC_WS_F431F1D9__rar; }
			case MX_DF_GZIP : { return _DEC_WS_57FED7BA__gz; }
			case MX_DF_CAB : { return _DEC_WS_F46228FA__cab; }
			default : { return _DEC_WS_34CF84EE__bin; }
		}
	}

	/**
	 * Formats a value as hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeResourceFormats::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsDigits;
		do {
			const uint32_t ui32Nibble = uint32_t( _ui64Value & 0xF );
			wsDigits.push_back( wchar_t( ui32Nibble < 10 ? L'0' + ui32Nibble : L'A' + ui32Nibble - 10 ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsDigits.size() < _ui32Digits ) { wsDigits.push_back( L'0' ); }
		std::reverse( wsDigits.begin(), wsDigits.end() );
		return _DEC_WS_C041DD02_0x + wsDigits;
	}

	/**
	 * Formats a value as decimal.
	 *
	 * \param _ui64Value The value.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourceFormats::Dec( uint64_t _ui64Value ) {
		std::wstring wsDigits;
		do {
			wsDigits.push_back( wchar_t( L'0' + _ui64Value % 10 ) );
			_ui64Value /= 10;
		} while ( _ui64Value );
		std::reverse( wsDigits.begin(), wsDigits.end() );
		return wsDigits;
	}

	/**
	 * Escapes control characters (\n, \r, \t, and \\) so that a string fits on one line.
	 *
	 * \param _wsText The text.
	 * \return Returns the escaped text.
	 **/
	std::wstring CPeResourceFormats::Escape( const std::wstring &_wsText ) {
		std::wstring wsOut;
		for ( wchar_t wcChar : _wsText ) {
			switch ( wcChar ) {
				case L'\\' : { wsOut.push_back( L'\\' ); wsOut.push_back( L'\\' ); break; }
				case L'\n' : { wsOut.push_back( L'\\' ); wsOut.push_back( L'n' ); break; }
				case L'\r' : { wsOut.push_back( L'\\' ); wsOut.push_back( L'r' ); break; }
				case L'\t' : { wsOut.push_back( L'\\' ); wsOut.push_back( L't' ); break; }
				default : { wsOut.push_back( wcChar ); }
			}
		}
		return wsOut;
	}

	/**
	 * Reverses Escape().
	 *
	 * \param _wsText The escaped text.
	 * \return Returns the text.
	 **/
	std::wstring CPeResourceFormats::Unescape( const std::wstring &_wsText ) {
		std::wstring wsOut;
		for ( size_t I = 0; I < _wsText.size(); ++I ) {
			if ( _wsText[I] != L'\\' || I + 1 >= _wsText.size() ) {
				wsOut.push_back( _wsText[I] );
				continue;
			}
			const wchar_t wcNext = _wsText[++I];
			switch ( wcNext ) {
				case L'n' : { wsOut.push_back( L'\n' ); break; }
				case L'r' : { wsOut.push_back( L'\r' ); break; }
				case L't' : { wsOut.push_back( L'\t' ); break; }
				case L'\\' : { wsOut.push_back( L'\\' ); break; }
				default : {
					wsOut.push_back( L'\\' );
					wsOut.push_back( wcNext );
				}
			}
		}
		return wsOut;
	}

	/**
	 * Reads a little-endian WORD.
	 *
	 * \param _vData The bytes.
	 * \param _sOff The offset.
	 * \param _ui16Val Receives the value.
	 * \return Returns false if the bytes are out of range.
	 **/
	bool CPeResourceFormats::U16( const std::vector<uint8_t> &_vData, size_t _sOff, uint16_t &_ui16Val ) {
		if ( _sOff > _vData.size() || _vData.size() - _sOff < 2 ) { return false; }
		_ui16Val = uint16_t( _vData[_sOff] | (uint16_t( _vData[_sOff+1] ) << 8) );
		return true;
	}

	/**
	 * Reads a little-endian DWORD.
	 *
	 * \param _vData The bytes.
	 * \param _sOff The offset.
	 * \param _ui32Val Receives the value.
	 * \return Returns false if the bytes are out of range.
	 **/
	bool CPeResourceFormats::U32( const std::vector<uint8_t> &_vData, size_t _sOff, uint32_t &_ui32Val ) {
		if ( _sOff > _vData.size() || _vData.size() - _sOff < 4 ) { return false; }
		_ui32Val = uint32_t( _vData[_sOff] ) | (uint32_t( _vData[_sOff+1] ) << 8) | (uint32_t( _vData[_sOff+2] ) << 16) | (uint32_t( _vData[_sOff+3] ) << 24);
		return true;
	}

	/**
	 * Reads a null-terminated UTF-16 string.
	 *
	 * \param _vData The bytes.
	 * \param _sOff The offset; receives the offset after the terminator.
	 * \param _wsText Receives the text.
	 * \return Returns false if no terminator was found.
	 **/
	bool CPeResourceFormats::Sz( const std::vector<uint8_t> &_vData, size_t &_sOff, std::wstring &_wsText ) {
		_wsText.clear();
		while ( true ) {
			uint16_t ui16Char = 0;
			if ( !U16( _vData, _sOff, ui16Char ) ) { return false; }
			_sOff += 2;
			if ( !ui16Char ) { return true; }
			if ( _wsText.size() < 0x10000 ) { _wsText.push_back( wchar_t( ui16Char ) ); }
		}
	}

	/**
	 * Reads a string-or-ordinal field of a dialog template.
	 *
	 * \param _vData The bytes.
	 * \param _sOff The offset; receives the offset after the field.
	 * \param _sooField Receives the field.
	 * \return Returns false if the field is truncated.
	 **/
	bool CPeResourceFormats::SzOrOrd( const std::vector<uint8_t> &_vData, size_t &_sOff, MX_SZ_OR_ORD &_sooField ) {
		_sooField = MX_SZ_OR_ORD();
		uint16_t ui16First = 0;
		if ( !U16( _vData, _sOff, ui16First ) ) { return false; }
		if ( ui16First == 0xFFFF ) {
			_sooField.bOrdinal = true;
			if ( !U16( _vData, _sOff + 2, _sooField.ui16Ordinal ) ) { return false; }
			_sOff += 4;
			return true;
		}
		return Sz( _vData, _sOff, _sooField.wsText );
	}

	/**
	 * Appends a little-endian WORD.
	 *
	 * \param _vData The bytes.
	 * \param _ui16Val The value.
	 **/
	void CPeResourceFormats::PutU16( std::vector<uint8_t> &_vData, uint16_t _ui16Val ) {
		_vData.push_back( uint8_t( _ui16Val ) );
		_vData.push_back( uint8_t( _ui16Val >> 8 ) );
	}

	/**
	 * Appends a little-endian DWORD.
	 *
	 * \param _vData The bytes.
	 * \param _ui32Val The value.
	 **/
	void CPeResourceFormats::PutU32( std::vector<uint8_t> &_vData, uint32_t _ui32Val ) {
		for ( size_t I = 0; I < 4; ++I ) { _vData.push_back( uint8_t( _ui32Val >> (I * 8) ) ); }
	}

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
	size_t CPeResourceFormats::ParseVersionNode( const std::vector<uint8_t> &_vData, size_t _sOff, size_t _sEnd, MX_VERSION_NODE &_vnNode, uint32_t _ui32Depth ) {
		if ( _ui32Depth > 16 || _sEnd > _vData.size() ) { return 0; }
		uint16_t ui16Length = 0;
		if ( !U16( _vData, _sOff, ui16Length ) || !U16( _vData, _sOff + 2, _vnNode.ui16ValueLength ) || !U16( _vData, _sOff + 4, _vnNode.ui16Type ) ) { return 0; }
		if ( ui16Length < 6 || _sOff + ui16Length > _sEnd ) { return 0; }
		const size_t sNodeEnd = _sOff + ui16Length;
		size_t sPos = _sOff + 6;
		_vnNode.wsKey.clear();
		while ( true ) {
			uint16_t ui16Char = 0;
			if ( sPos + 2 > sNodeEnd || !U16( _vData, sPos, ui16Char ) ) { return 0; }
			sPos += 2;
			if ( !ui16Char ) { break; }
			_vnNode.wsKey.push_back( wchar_t( ui16Char ) );
		}
		sPos = (sPos + 3) & ~size_t( 3 );
		const size_t sValueBytes = _vnNode.ui16Type == 1 ? size_t( _vnNode.ui16ValueLength ) * 2 : size_t( _vnNode.ui16ValueLength );
		const size_t sValueEnd = std::min( sPos + sValueBytes, sNodeEnd );
		if ( sPos < sValueEnd ) { _vnNode.vValue.assign( _vData.begin() + sPos, _vData.begin() + sValueEnd ); }
		sPos = (std::max( sPos, sValueEnd ) + 3) & ~size_t( 3 );
		while ( sPos + 6 <= sNodeEnd && _vnNode.vChildren.size() < 4096 ) {
			MX_VERSION_NODE vnChild;
			const size_t sChild = ParseVersionNode( _vData, sPos, sNodeEnd, vnChild, _ui32Depth + 1 );
			if ( !sChild ) { break; }
			_vnNode.vChildren.push_back( std::move( vnChild ) );
			sPos = (sPos + sChild + 3) & ~size_t( 3 );
		}
		return ui16Length;
	}

	/**
	 * Writes one version node.
	 *
	 * \param _vnNode The node.
	 * \param _vData The bytes to which to append (aligned to 4 bytes).
	 **/
	void CPeResourceFormats::BuildVersionNode( const MX_VERSION_NODE &_vnNode, std::vector<uint8_t> &_vData ) {
		while ( _vData.size() & 3 ) { _vData.push_back( 0 ); }
		const size_t sStart = _vData.size();
		PutU16( _vData, 0 );
		uint16_t ui16ValueLength = _vnNode.ui16ValueLength;
		if ( _vnNode.bDirty ) { ui16ValueLength = uint16_t( _vnNode.ui16Type == 1 ? _vnNode.vValue.size() / 2 : _vnNode.vValue.size() ); }
		PutU16( _vData, ui16ValueLength );
		PutU16( _vData, _vnNode.ui16Type );
		for ( wchar_t wcChar : _vnNode.wsKey ) { PutU16( _vData, uint16_t( wcChar ) ); }
		PutU16( _vData, 0 );
		while ( _vData.size() & 3 ) { _vData.push_back( 0 ); }
		_vData.insert( _vData.end(), _vnNode.vValue.begin(), _vnNode.vValue.end() );
		for ( auto & aChild : _vnNode.vChildren ) { BuildVersionNode( aChild, _vData ); }
		const size_t sLen = std::min<size_t>( _vData.size() - sStart, 0xFFFF );
		_vData[sStart] = uint8_t( sLen );
		_vData[sStart+1] = uint8_t( sLen >> 8 );
	}

	/**
	 * Gets the text of a text node.
	 *
	 * \param _vnNode The node.
	 * \return Returns the text without its terminator.
	 **/
	std::wstring CPeResourceFormats::NodeText( const MX_VERSION_NODE &_vnNode ) {
		std::wstring wsText;
		for ( size_t I = 0; I + 1 < _vnNode.vValue.size(); I += 2 ) {
			const wchar_t wcChar = wchar_t( _vnNode.vValue[I] | (uint16_t( _vnNode.vValue[I+1] ) << 8) );
			if ( !wcChar ) { break; }
			wsText.push_back( wcChar );
		}
		return wsText;
	}

	/**
	 * Gets the value of an attribute of the first element with a given name.
	 *
	 * \param _wsXml The XML.
	 * \param _wsElement The element name (without a namespace prefix).
	 * \param _wsAttribute The attribute.
	 * \param _sStart The offset at which to start; receives the offset of the element found.
	 * \return Returns the value, or an empty string.
	 **/
	std::wstring CPeResourceFormats::XmlAttribute( const std::wstring &_wsXml, const std::wstring &_wsElement, const std::wstring &_wsAttribute, size_t &_sStart ) {
		const size_t sAt = FindElement( _wsXml, _wsElement, _sStart );
		_sStart = sAt;
		if ( sAt == std::wstring::npos ) { return std::wstring(); }
		const size_t sEnd = _wsXml.find( L'>', sAt );
		if ( sEnd == std::wstring::npos ) { return std::wstring(); }
		const std::wstring wsTag = _wsXml.substr( sAt, sEnd - sAt );
		size_t sPos = 0;
		while ( (sPos = wsTag.find( _wsAttribute, sPos )) != std::wstring::npos ) {
			const bool bBoundary = sPos > 0 && (wsTag[sPos-1] == L' ' || wsTag[sPos-1] == L'\t' || wsTag[sPos-1] == L'\r' || wsTag[sPos-1] == L'\n' || wsTag[sPos-1] == L':');
			size_t sEq = sPos + _wsAttribute.size();
			while ( sEq < wsTag.size() && wsTag[sEq] == L' ' ) { ++sEq; }
			if ( bBoundary && sEq < wsTag.size() && wsTag[sEq] == L'=' ) {
				size_t sQ = sEq + 1;
				while ( sQ < wsTag.size() && wsTag[sQ] == L' ' ) { ++sQ; }
				if ( sQ < wsTag.size() && (wsTag[sQ] == L'"' || wsTag[sQ] == L'\'') ) {
					const size_t sClose = wsTag.find( wsTag[sQ], sQ + 1 );
					if ( sClose != std::wstring::npos ) { return wsTag.substr( sQ + 1, sClose - sQ - 1 ); }
				}
			}
			sPos += _wsAttribute.size();
		}
		return std::wstring();
	}

	/**
	 * Gets the text of the first element with a given name.
	 *
	 * \param _wsXml The XML.
	 * \param _wsElement The element name (without a namespace prefix).
	 * \return Returns the trimmed text, or an empty string.
	 **/
	std::wstring CPeResourceFormats::XmlText( const std::wstring &_wsXml, const std::wstring &_wsElement ) {
		const size_t sAt = FindElement( _wsXml, _wsElement, 0 );
		if ( sAt == std::wstring::npos ) { return std::wstring(); }
		const size_t sOpenEnd = _wsXml.find( L'>', sAt );
		if ( sOpenEnd == std::wstring::npos || _wsXml[sOpenEnd-1] == L'/' ) { return std::wstring(); }
		const size_t sClose = _wsXml.find( L'<', sOpenEnd );
		if ( sClose == std::wstring::npos ) { return std::wstring(); }
		std::wstring wsText = _wsXml.substr( sOpenEnd + 1, sClose - sOpenEnd - 1 );
		while ( wsText.size() && (wsText.back() == L' ' || wsText.back() == L'\r' || wsText.back() == L'\n' || wsText.back() == L'\t') ) { wsText.pop_back(); }
		while ( wsText.size() && (wsText[0] == L' ' || wsText[0] == L'\r' || wsText[0] == L'\n' || wsText[0] == L'\t') ) { wsText.erase( wsText.begin() ); }
		return wsText;
	}

	/**
	 * Finds the next start tag with a given local name.
	 *
	 * \param _wsXml The XML.
	 * \param _wsElement The local name.
	 * \param _sFrom The offset at which to start.
	 * \return Returns the offset of the '<', or std::wstring::npos.
	 **/
	size_t CPeResourceFormats::FindElement( const std::wstring &_wsXml, const std::wstring &_wsElement, size_t _sFrom ) {
		size_t sPos = _sFrom;
		while ( sPos < _wsXml.size() && (sPos = _wsXml.find( _wsElement, sPos )) != std::wstring::npos ) {
			const size_t sAfter = sPos + _wsElement.size();
			const bool bEndOk = sAfter < _wsXml.size() && (_wsXml[sAfter] == L' ' || _wsXml[sAfter] == L'>' || _wsXml[sAfter] == L'/' || _wsXml[sAfter] == L'\t' || _wsXml[sAfter] == L'\r' || _wsXml[sAfter] == L'\n');
			size_t sLt = sPos;
			while ( sLt > 0 && _wsXml[sLt-1] != L'<' && _wsXml[sLt-1] != L' ' && _wsXml[sLt-1] != L'>' && _wsXml[sLt-1] != L'/' && sPos - sLt < 64 ) { --sLt; }
			if ( bEndOk && sLt > 0 && _wsXml[sLt-1] == L'<' && (sLt == sPos || _wsXml[sPos-1] == L':') ) { return sLt - 1; }
			sPos = sAfter;
		}
		return std::wstring::npos;
	}

}	// namespace mx
