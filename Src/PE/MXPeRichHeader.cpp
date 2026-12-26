#include "MXPeRichHeader.h"

#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeRichHeader											R;

		struct MX_PRODUCT {
			uint8_t														ui8Kind;
			uint16_t													ui16Ver;
			uint8_t														ui8Sub;
			uint8_t														ui8P;
			uint8_t														ui8Variant;
		};

		const MX_PRODUCT g_pProducts[] = {
			{ 0, 0, 0, 0, 0 },
			{ 1, 0, 0, 0, 0 },
			{ 2, 510, 0, 0, 0 },
			{ 3, 510, 0, 0, 0 },
			{ 2, 600, 0, 0, 0 },
			{ 3, 600, 0, 0, 0 },
			{ 4, 500, 0, 0, 0 },
			{ 5, 11, 0, 0, 1 },
			{ 5, 11, 0, 0, 2 },
			{ 5, 12, 0, 0, 1 },
			{ 5, 12, 0, 0, 2 },
			{ 5, 12, 0, 0, 3 },
			{ 6, 60, 0, 0, 0 },
			{ 7, 60, 0, 0, 0 },
			{ 8, 613, 0, 0, 0 },
			{ 8, 710, 0, 0, 0 },
			{ 2, 511, 0, 0, 0 },
			{ 3, 511, 0, 0, 0 },
			{ 8, 614, 0, 0, 0 },
			{ 2, 512, 0, 0, 0 },
			{ 3, 512, 0, 0, 0 },
			{ 5, 12, 0, 0, 4 },
			{ 5, 12, 0, 0, 5 },
			{ 5, 12, 0, 0, 6 },
			{ 5, 12, 0, 0, 7 },
			{ 9, 700, 0, 0, 0 },
			{ 3, 700, 0, 0, 0 },
			{ 5, 13, 0, 0, 1 },
			{ 5, 13, 0, 0, 2 },
			{ 5, 13, 0, 0, 3 },
			{ 2, 610, 0, 0, 0 },
			{ 3, 610, 0, 0, 0 },
			{ 2, 601, 0, 0, 0 },
			{ 3, 601, 0, 0, 0 },
			{ 5, 12, 1, 0, 1 },
			{ 5, 12, 1, 0, 2 },
			{ 5, 12, 1, 0, 3 },
			{ 2, 620, 0, 0, 0 },
			{ 3, 620, 0, 0, 0 },
			{ 6, 70, 0, 0, 0 },
			{ 2, 621, 0, 0, 0 },
			{ 3, 621, 0, 0, 0 },
			{ 8, 615, 0, 0, 0 },
			{ 5, 13, 0, 0, 8 },
			{ 5, 13, 0, 0, 9 },
			{ 8, 620, 0, 0, 0 },
			{ 12, 100, 0, 0, 0 },
			{ 5, 12, 2, 0, 1 },
			{ 5, 12, 2, 0, 2 },
			{ 5, 12, 2, 0, 3 },
			{ 5, 12, 2, 0, 4 },
			{ 5, 12, 2, 0, 5 },
			{ 5, 12, 2, 0, 6 },
			{ 5, 12, 2, 0, 7 },
			{ 9, 622, 0, 0, 0 },
			{ 3, 622, 0, 0, 0 },
			{ 4, 501, 0, 0, 0 },
			{ 5, 13, 0, 0, 4 },
			{ 5, 13, 0, 0, 5 },
			{ 11, 1300, 0, 0, 0 },
			{ 2, 622, 0, 0, 0 },
			{ 2, 700, 0, 0, 0 },
			{ 10, 622, 0, 0, 0 },
			{ 10, 700, 0, 0, 0 },
			{ 8, 700, 0, 0, 0 },
			{ 5, 13, 0, 0, 11 },
			{ 5, 13, 0, 0, 12 },
			{ 5, 13, 0, 0, 13 },
			{ 5, 13, 0, 0, 14 },
			{ 4, 700, 0, 0, 0 },
			{ 4, 710, 0, 1, 0 },
			{ 2, 710, 0, 1, 0 },
			{ 3, 710, 0, 1, 0 },
			{ 10, 710, 0, 1, 0 },
			{ 9, 710, 0, 1, 0 },
			{ 8, 710, 0, 1, 0 },
			{ 5, 1310, 0, 1, 2 },
			{ 5, 1310, 0, 1, 3 },
			{ 5, 1310, 0, 1, 4 },
			{ 5, 1310, 0, 1, 5 },
			{ 5, 1310, 0, 1, 8 },
			{ 5, 1310, 0, 1, 9 },
			{ 5, 1310, 0, 1, 11 },
			{ 5, 1310, 0, 1, 12 },
			{ 5, 1310, 0, 1, 13 },
			{ 5, 1310, 0, 1, 14 },
			{ 2, 624, 0, 0, 0 },
			{ 3, 624, 0, 0, 0 },
			{ 10, 624, 0, 0, 0 },
			{ 9, 624, 0, 0, 0 },
			{ 2, 710, 0, 0, 0 },
			{ 3, 710, 0, 0, 0 },
			{ 10, 710, 0, 0, 0 },
			{ 9, 710, 0, 0, 0 },
			{ 4, 710, 0, 0, 0 },
			{ 5, 1310, 0, 0, 2 },
			{ 5, 1310, 0, 0, 3 },
			{ 5, 1310, 0, 0, 4 },
			{ 5, 1310, 0, 0, 5 },
			{ 5, 1310, 0, 0, 8 },
			{ 5, 1310, 0, 0, 9 },
			{ 5, 1310, 0, 0, 11 },
			{ 5, 1310, 0, 0, 12 },
			{ 5, 1310, 0, 0, 13 },
			{ 5, 1310, 0, 0, 14 },
			{ 6, 710, 0, 0, 0 },
			{ 6, 710, 0, 1, 0 },
			{ 11, 1310, 0, 0, 0 },
			{ 11, 1310, 0, 1, 0 },
			{ 5, 1400, 0, 0, 2 },
			{ 5, 1400, 0, 0, 3 },
			{ 5, 1400, 0, 0, 4 },
			{ 5, 1400, 0, 0, 5 },
			{ 5, 1400, 0, 0, 8 },
			{ 5, 1400, 0, 0, 9 },
			{ 5, 1400, 0, 0, 11 },
			{ 5, 1400, 0, 0, 12 },
			{ 5, 1400, 0, 0, 13 },
			{ 5, 1400, 0, 0, 14 },
			{ 11, 1400, 0, 0, 0 },
			{ 2, 800, 0, 0, 0 },
			{ 3, 800, 0, 0, 0 },
			{ 10, 800, 0, 0, 0 },
			{ 9, 800, 0, 0, 0 },
			{ 4, 800, 0, 0, 0 },
			{ 8, 800, 0, 0, 0 },
			{ 6, 800, 0, 0, 0 },
			{ 15, 0, 0, 0, 0 },
			{ 5, 1400, 0, 0, 15 },
			{ 5, 1400, 0, 0, 16 },
			{ 5, 1400, 0, 0, 10 },
			{ 5, 1500, 0, 0, 2 },
			{ 5, 1500, 0, 0, 3 },
			{ 5, 1500, 0, 0, 4 },
			{ 5, 1500, 0, 0, 5 },
			{ 5, 1500, 0, 0, 15 },
			{ 5, 1500, 0, 0, 16 },
			{ 5, 1500, 0, 0, 8 },
			{ 5, 1500, 0, 0, 9 },
			{ 5, 1500, 0, 0, 10 },
			{ 5, 1500, 0, 0, 11 },
			{ 5, 1500, 0, 0, 12 },
			{ 5, 1500, 0, 0, 13 },
			{ 5, 1500, 0, 0, 14 },
			{ 11, 1500, 0, 0, 0 },
			{ 2, 900, 0, 0, 0 },
			{ 10, 900, 0, 0, 0 },
			{ 9, 900, 0, 0, 0 },
			{ 4, 900, 0, 0, 0 },
			{ 8, 900, 0, 0, 0 },
			{ 6, 900, 0, 0, 0 },
			{ 14, 0, 0, 0, 0 },
			{ 6, 1000, 0, 0, 0 },
			{ 11, 1600, 0, 0, 0 },
			{ 4, 1000, 0, 0, 0 },
			{ 10, 1000, 0, 0, 0 },
			{ 9, 1000, 0, 0, 0 },
			{ 2, 1000, 0, 0, 0 },
			{ 8, 1000, 0, 0, 0 },
			{ 13, 1600, 0, 0, 2 },
			{ 13, 1600, 0, 0, 3 },
			{ 13, 1600, 0, 0, 15 },
			{ 13, 1600, 0, 0, 16 },
			{ 13, 1600, 0, 0, 8 },
			{ 13, 1600, 0, 0, 9 },
			{ 13, 1600, 0, 0, 10 },
			{ 13, 1600, 0, 0, 11 },
			{ 13, 1600, 0, 0, 12 },
			{ 13, 1600, 0, 0, 13 },
			{ 13, 1600, 0, 0, 14 },
			{ 5, 1600, 0, 0, 2 },
			{ 5, 1600, 0, 0, 3 },
			{ 5, 1600, 0, 0, 15 },
			{ 5, 1600, 0, 0, 16 },
			{ 5, 1600, 0, 0, 8 },
			{ 5, 1600, 0, 0, 9 },
			{ 5, 1600, 0, 0, 10 },
			{ 5, 1600, 0, 0, 11 },
			{ 5, 1600, 0, 0, 12 },
			{ 5, 1600, 0, 0, 13 },
			{ 5, 1600, 0, 0, 14 },
			{ 6, 1010, 0, 0, 0 },
			{ 11, 1610, 0, 0, 0 },
			{ 4, 1010, 0, 0, 0 },
			{ 10, 1010, 0, 0, 0 },
			{ 9, 1010, 0, 0, 0 },
			{ 2, 1010, 0, 0, 0 },
			{ 8, 1010, 0, 0, 0 },
			{ 5, 1610, 0, 0, 2 },
			{ 5, 1610, 0, 0, 3 },
			{ 5, 1610, 0, 0, 15 },
			{ 5, 1610, 0, 0, 16 },
			{ 5, 1610, 0, 0, 8 },
			{ 5, 1610, 0, 0, 9 },
			{ 5, 1610, 0, 0, 10 },
			{ 5, 1610, 0, 0, 11 },
			{ 5, 1610, 0, 0, 12 },
			{ 5, 1610, 0, 0, 13 },
			{ 5, 1610, 0, 0, 14 },
			{ 6, 1100, 0, 0, 0 },
			{ 11, 1700, 0, 0, 0 },
			{ 4, 1100, 0, 0, 0 },
			{ 10, 1100, 0, 0, 0 },
			{ 9, 1100, 0, 0, 0 },
			{ 2, 1100, 0, 0, 0 },
			{ 8, 1100, 0, 0, 0 },
			{ 5, 1700, 0, 0, 2 },
			{ 5, 1700, 0, 0, 3 },
			{ 5, 1700, 0, 0, 15 },
			{ 5, 1700, 0, 0, 16 },
			{ 5, 1700, 0, 0, 8 },
			{ 5, 1700, 0, 0, 9 },
			{ 5, 1700, 0, 0, 10 },
			{ 5, 1700, 0, 0, 11 },
			{ 5, 1700, 0, 0, 12 },
			{ 5, 1700, 0, 0, 13 },
			{ 5, 1700, 0, 0, 14 },
			{ 6, 1200, 0, 0, 0 },
			{ 11, 1800, 0, 0, 0 },
			{ 4, 1200, 0, 0, 0 },
			{ 10, 1200, 0, 0, 0 },
			{ 9, 1200, 0, 0, 0 },
			{ 2, 1200, 0, 0, 0 },
			{ 8, 1200, 0, 0, 0 },
			{ 5, 1800, 0, 0, 2 },
			{ 5, 1800, 0, 0, 3 },
			{ 5, 1800, 0, 0, 15 },
			{ 5, 1800, 0, 0, 16 },
			{ 5, 1800, 0, 0, 8 },
			{ 5, 1800, 0, 0, 9 },
			{ 5, 1800, 0, 0, 10 },
			{ 5, 1800, 0, 0, 11 },
			{ 5, 1800, 0, 0, 12 },
			{ 5, 1800, 0, 0, 13 },
			{ 5, 1800, 0, 0, 14 },
			{ 6, 1210, 0, 0, 0 },
			{ 11, 1810, 0, 0, 0 },
			{ 4, 1210, 0, 0, 0 },
			{ 10, 1210, 0, 0, 0 },
			{ 9, 1210, 0, 0, 0 },
			{ 2, 1210, 0, 0, 0 },
			{ 8, 1210, 0, 0, 0 },
			{ 5, 1810, 0, 0, 2 },
			{ 5, 1810, 0, 0, 3 },
			{ 5, 1810, 0, 0, 15 },
			{ 5, 1810, 0, 0, 16 },
			{ 5, 1810, 0, 0, 8 },
			{ 5, 1810, 0, 0, 9 },
			{ 5, 1810, 0, 0, 10 },
			{ 5, 1810, 0, 0, 11 },
			{ 5, 1810, 0, 0, 12 },
			{ 5, 1810, 0, 0, 13 },
			{ 5, 1810, 0, 0, 14 },
			{ 6, 1400, 0, 0, 0 },
			{ 11, 1900, 0, 0, 0 },
			{ 4, 1400, 0, 0, 0 },
			{ 10, 1400, 0, 0, 0 },
			{ 9, 1400, 0, 0, 0 },
			{ 2, 1400, 0, 0, 0 },
			{ 8, 1400, 0, 0, 0 },
			{ 5, 1900, 0, 0, 2 },
			{ 5, 1900, 0, 0, 3 },
			{ 5, 1900, 0, 0, 15 },
			{ 5, 1900, 0, 0, 16 },
			{ 5, 1900, 0, 0, 8 },
			{ 5, 1900, 0, 0, 9 },
			{ 5, 1900, 0, 0, 10 },
			{ 5, 1900, 0, 0, 11 },
			{ 5, 1900, 0, 0, 12 },
			{ 5, 1900, 0, 0, 13 },
			{ 5, 1900, 0, 0, 14 },
		};

		struct MX_MODERN {
			uint16_t													ui16Build;
			uint8_t														ui8Product;
			uint8_t														ui8Minor;
			uint8_t														ui8ClMinor;
		};

		const MX_MODERN g_mModern[] = {
			{ 23026, 0, 0, 0 }, { 23506, 0, 1, 0 }, { 23918, 0, 2, 0 }, { 24210, 0, 3, 0 },
			{ 25017, 1, 0, 10 }, { 25506, 1, 3, 11 }, { 25830, 1, 5, 12 }, { 26128, 1, 6, 13 }, { 26428, 1, 7, 14 }, { 26726, 1, 8, 15 }, { 27023, 1, 9, 16 },
			{ 27508, 2, 0, 20 }, { 27702, 2, 1, 21 }, { 27905, 2, 2, 22 }, { 28105, 2, 3, 23 }, { 28314, 2, 4, 24 }, { 28610, 2, 5, 25 }, { 28805, 2, 6, 26 },
			{ 29110, 2, 7, 27 }, { 29333, 2, 8, 28 }, { 29910, 2, 9, 28 }, { 30037, 2, 10, 29 }, { 30133, 2, 11, 29 },
			{ 30705, 3, 0, 30 }, { 31104, 3, 1, 31 }, { 31328, 3, 2, 32 }, { 31629, 3, 3, 33 }, { 31933, 3, 4, 34 }, { 32215, 3, 5, 35 }, { 32532, 3, 6, 36 },
			{ 32822, 3, 7, 37 }, { 33130, 3, 8, 38 }, { 33519, 3, 9, 39 }, { 33808, 3, 10, 40 }, { 34120, 3, 11, 41 }, { 34433, 3, 12, 42 }, { 34808, 3, 13, 43 },
			{ 35207, 3, 14, 44 },
		};

		struct MX_CLASSIC {
			uint16_t													ui16Family;
			uint16_t													ui16Build;
			uint8_t														ui8Type;
			uint8_t														ui8Number;
		};

		const MX_CLASSIC g_cClassic[] = {
			{ 600, 8168, 0, 0 }, { 600, 8447, 1, 5 }, { 600, 8804, 1, 6 },
			{ 710, 3077, 0, 0 }, { 710, 6030, 1, 1 },
			{ 900, 21022, 0, 0 }, { 900, 30729, 1, 1 },
			{ 1000, 30319, 0, 0 }, { 1000, 40219, 1, 1 },
			{ 1100, 50727, 0, 0 }, { 1100, 51106, 2, 1 }, { 1100, 60315, 2, 2 }, { 1100, 60610, 2, 3 }, { 1100, 61030, 2, 4 },
			{ 1200, 21005, 0, 0 }, { 1200, 30501, 2, 2 }, { 1200, 31101, 2, 4 }, { 1200, 40629, 2, 5 },
		};

		uint32_t														Rol( uint32_t _ui32V, uint32_t _ui32N ) {
			_ui32N &= 31;
			return _ui32N ? ((_ui32V << _ui32N) | (_ui32V >> (32 - _ui32N))) : _ui32V;
		}

		uint32_t														Le32( const uint8_t * _pui8P ) { return uint32_t( _pui8P[0] ) | (uint32_t( _pui8P[1] ) << 8) | (uint32_t( _pui8P[2] ) << 16) | (uint32_t( _pui8P[3] ) << 24); }

		std::wstring													Hex32( uint32_t _ui32V ) {
			std::wstring wsRet = _DEC_WS_C041DD02_0x;
			for ( int I = 7; I >= 0; --I ) {
				const uint32_t ui32D = (_ui32V >> (I * 4)) & 0xF;
				wsRet.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
			}
			return wsRet;
		}

		std::wstring													Two( uint32_t _ui32V ) {
			std::wstring wsRet = std::to_wstring( _ui32V % 100 );
			if ( wsRet.size() < 2 ) { wsRet.insert( wsRet.begin(), L'0' ); }
			return wsRet;
		}

		const MX_MODERN *												Modern( uint16_t _ui16Build ) {
			const MX_MODERN * pmRet = nullptr;
			for ( const auto & aM : g_mModern ) {
				if ( aM.ui16Build <= _ui16Build ) { pmRet = &aM; }
			}
			return pmRet;
		}

	}	// namespace

	// == Functions.
	/**
	 * Decodes the Rich header of a PE file.
	 *
	 * \param _poPe The PE file.
	 * \return Returns true if a Rich header was found.
	 **/
	bool CPeRichHeader::Load( const CPeObject &_poPe ) {
		(*this) = CPeRichHeader();
		uint8_t ui8Lfanew[4] = {};
		if ( _poPe.FileSize() < 0x40 || !_poPe.ReadFileBytes( 0x3C, ui8Lfanew, 4 ) ) { return false; }
		const uint32_t ui32Pe = Le32( ui8Lfanew );
		const uint32_t ui32Read = uint32_t( std::min<uint64_t>( std::min<uint64_t>( ui32Pe, _poPe.FileSize() ), 0x10000 ) );
		if ( ui32Read < 0x40 ) {
			m_ui32PeOffset = ui32Pe;
			return false;
		}
		std::vector<uint8_t> vData( ui32Read );
		if ( !_poPe.ReadFileBytes( 0, vData.data(), ui32Read ) ) { return false; }
		const bool bRet = Parse( vData.data(), vData.size(), ui32Pe );
		CrossCheck( _poPe );
		return bRet;
	}

	/**
	 * Decodes a Rich header from the bytes before the PE header.
	 *
	 * \param _pui8Data The bytes from file offset 0.
	 * \param _sSize The number of bytes (normally e_lfanew).
	 * \param _ui32PeOffset The PE header offset (e_lfanew).
	 * \return Returns true if a Rich header was found.
	 **/
	bool CPeRichHeader::Parse( const uint8_t * _pui8Data, size_t _sSize, uint32_t _ui32PeOffset ) {
		(*this) = CPeRichHeader();
		m_ui32PeOffset = _ui32PeOffset;
		if ( !_pui8Data || _sSize < 0x40 ) { return false; }
		const size_t sLimit = std::min<size_t>( _sSize, _ui32PeOffset ? _ui32PeOffset : _sSize );
		{
			size_t sBest = 0, sBestLen = 0, sRun = 0;
			const size_t sStubEnd = std::min<size_t>( sLimit, 0x200 );
			for ( size_t I = 0x40; I <= sStubEnd; ++I ) {
				const bool bPrint = I < sStubEnd && _pui8Data[I] >= 0x20 && _pui8Data[I] < 0x7F;
				if ( bPrint ) {
					++sRun;
					continue;
				}
				if ( sRun > sBestLen ) {
					sBestLen = sRun;
					sBest = I - sRun;
				}
				sRun = 0;
			}
			if ( sBestLen >= 8 ) {
				for ( size_t I = 0; I < sBestLen; ++I ) { m_wsStub.push_back( wchar_t( _pui8Data[sBest+I] ) ); }
			}
		}
		size_t sRich = SIZE_MAX;
		for ( size_t I = 0x40; I + 8 <= sLimit; I += 4 ) {
			if ( Le32( _pui8Data + I ) == 0x68636952 ) {
				sRich = I;
				break;
			}
		}
		if ( sRich == SIZE_MAX ) { return false; }
		const uint32_t ui32Key = Le32( _pui8Data + sRich + 4 );
		size_t sDanS = SIZE_MAX;
		for ( size_t I = sRich; I >= 0x44 && sDanS == SIZE_MAX; ) {
			I -= 4;
			if ( (Le32( _pui8Data + I ) ^ ui32Key) == 0x536E6144 ) { sDanS = I; }
		}
		if ( sDanS == SIZE_MAX ) {
			AddFinding( MX_S_ERROR, _DEC_WS_B28B7174_A____Rich____marker_was_found__but_no____DanS____start_marker_decodes_with_its_key__the_header_is_damaged_, true, sRich );
			return false;
		}
		m_bPresent = true;
		m_ui64DanS = sDanS;
		m_ui64Rich = sRich;
		m_ui32Key = ui32Key;
		m_vRaw.assign( _pui8Data + sDanS, _pui8Data + sRich + 8 );
		for ( size_t I = sDanS; I < sRich; I += 4 ) {
			const uint32_t ui32D = Le32( _pui8Data + I ) ^ ui32Key;
			for ( int B = 0; B < 4; ++B ) { m_vClear.push_back( uint8_t( ui32D >> (B * 8) ) ); }
		}
		auto fDword = [&]( size_t _sOff, const std::wstring &_wsMeaning ) {
			MX_DWORD dDword;
			dDword.ui64Offset = _sOff;
			dDword.ui32Encoded = Le32( _pui8Data + _sOff );
			dDword.ui32Decoded = (_sOff >= sRich) ? dDword.ui32Encoded : (dDword.ui32Encoded ^ ui32Key);
			dDword.wsMeaning = _wsMeaning;
			m_vDwords.push_back( dDword );
		};
		fDword( sDanS, _DEC_WS_D607B39F____DanS____start_marker );
		for ( size_t I = 1; I <= 3 && sDanS + I * 4 < sRich; ++I ) {
			const uint32_t ui32Pad = Le32( _pui8Data + sDanS + I * 4 ) ^ ui32Key;
			m_bPaddingValid = m_bPaddingValid && ui32Pad == 0;
			fDword( sDanS + I * 4, _DEC_WS_A8447D5E_Padding__should_decode_to_0_ );
		}
		if ( sDanS + 16 > sRich ) { m_bPaddingValid = false; }
		for ( size_t I = sDanS + 16; I + 8 <= sRich; I += 8 ) {
			MX_ENTRY eEntry;
			eEntry.ui64Offset = I;
			eEntry.ui32EncodedCompId = Le32( _pui8Data + I );
			eEntry.ui32EncodedCount = Le32( _pui8Data + I + 4 );
			eEntry.ui32CompId = eEntry.ui32EncodedCompId ^ ui32Key;
			eEntry.ui32Count = eEntry.ui32EncodedCount ^ ui32Key;
			m_vEntries.push_back( eEntry );
			fDword( I, _DEC_WS_62AB1EAB_Comp_ID_ + Hex32( eEntry.ui32CompId ) + _DEC_WS_5F1EEC4E___ + ProductName( eEntry.ProdId() ) + _DEC_WS_4D5454A4___build_ + std::to_wstring( eEntry.Build() ) );
			fDword( I + 4, _DEC_WS_4DF91343_Count_ + std::to_wstring( eEntry.ui32Count ) );
		}
		if ( sDanS + 16 <= sRich && ((sRich - sDanS - 16) % 8) != 0 ) {
			AddFinding( MX_S_WARNING, _DEC_WS_13DF77D9_The_records_do_not_end_on_an_8_byte_boundary_before____Rich_____the_last_4_bytes_are_not_part_of_any_record_, true, sRich - 4 );
		}
		fDword( sRich, _DEC_WS_D99EA882____Rich____end_marker );
		fDword( sRich + 4, _DEC_WS_6DED1454_XOR_key__checksum_ );
		m_ui32Checksum = CalculateChecksum( _pui8Data, uint32_t( sDanS ), m_vEntries );
		for ( size_t I = sRich + 8; I < sLimit; ++I ) { m_sTrailing += _pui8Data[I] ? 1 : 0; }

		if ( !ChecksumValid() ) {
			AddFinding( MX_S_ERROR, _DEC_WS_7E10F220_The_stored_key_ + Hex32( m_ui32Key ) + _DEC_WS_F2BCF4D1__does_not_match_the_checksum_ + Hex32( m_ui32Checksum ) +
				_DEC_WS_2F4F513D__of_the_DOS_header__DOS_stub__and_records___The_header__the_DOS_stub__or_the_records_were_changed_after_linking__or_the_Rich_header_was_copied_from_another_file_, true, sRich + 4 );
		}
		if ( !m_bPaddingValid ) { AddFinding( MX_S_WARNING, _DEC_WS_D14B057C_The_three_dwords_after____DanS____do_not_decode_to_zero__Microsoft___s_linker_always_writes_zeros_there_, true, sDanS + 4 ); }
		if ( m_vEntries.empty() ) { AddFinding( MX_S_WARNING, _DEC_WS_F3586CAA_The_Rich_header_contains_no_records_, true, sDanS ); }
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			const MX_ENTRY & eE = m_vEntries[I];
			for ( size_t J = 0; J < I; ++J ) {
				if ( m_vEntries[J].ui32CompId == eE.ui32CompId ) {
					AddFinding( MX_S_WARNING, _DEC_WS_62AB1EAB_Comp_ID_ + Hex32( eE.ui32CompId ) + _DEC_WS_2E7F6614__appears_more_than_once__the_linker_writes_each_comp_id_once_, true, eE.ui64Offset );
					break;
				}
			}
			if ( !eE.ui32Count ) { AddFinding( MX_S_WARNING, _DEC_WS_C8083658_The_record_for_ + ProductName( eE.ProdId() ) + _DEC_WS_9E663C93__has_a_count_of_0_, true, eE.ui64Offset ); }
			if ( !Known( eE.ProdId() ) ) {
				AddFinding( MX_S_INFO, _DEC_WS_7A9EAE96_Product_ID_ + Hex32( eE.ProdId() ).substr( 6 ) + _DEC_WS_91D7829D__is_not_in_the_table_of_known_tools__it_may_come_from_a_newer_toolset__or_the_record_may_be_forged_, true, eE.ui64Offset );
			}
		}
		const size_t sLinker = LinkerEntry();
		if ( m_vEntries.size() && sLinker == SIZE_MAX ) { AddFinding( MX_S_WARNING, _DEC_WS_E9BF457F_There_is_no_linker_record__Microsoft___s_linker_always_records_itself_, true, sDanS ); }
		else if ( sLinker != SIZE_MAX ) {
			const uint64_t ui64Link = ToolsetRank( m_vEntries[sLinker].ProdId(), m_vEntries[sLinker].Build() );
			for ( const auto & aE : m_vEntries ) {
				const uint8_t ui8Cat = Category( aE.ProdId() );
				if ( ui8Cat > MX_C_ASSEMBLER ) { continue; }
				const uint64_t ui64Obj = ToolsetRank( aE.ProdId(), aE.Build() );
				if ( ui64Link && ui64Obj > ui64Link ) {
					AddFinding( MX_S_WARNING, _DEC_WS_3C7F4F4D_Objects_from_ + ProductName( aE.ProdId() ) + _DEC_WS_1BC323AA__build_ + std::to_wstring( aE.Build() ) + _DEC_WS_6CBBFB9C__are_newer_than_the_linker__build_ +
						std::to_wstring( m_vEntries[sLinker].Build() ) + _DEC_WS_B5E60917____a_linker_cannot_normally_read_objects_from_a_newer_compiler_, true, aE.ui64Offset );
					break;
				}
			}
		}
		{
			std::vector<uint64_t> vFamilies;
			for ( const auto & aE : m_vEntries ) {
				const uint32_t ui32F = Family( aE.ProdId() );
				if ( ui32F && Category( aE.ProdId() ) <= MX_C_ASSEMBLER && std::find( vFamilies.begin(), vFamilies.end(), ui32F ) == vFamilies.end() ) { vFamilies.push_back( ui32F ); }
			}
			if ( vFamilies.size() > 1 ) { AddFinding( MX_S_INFO, _DEC_WS_CAB5E155_Code_objects_come_from_ + std::to_wstring( vFamilies.size() ) + _DEC_WS_06B4688F__different_toolset_generations__which_usually_means_prebuilt_static_libraries_were_linked_in_ ); }
		}
		if ( m_sTrailing ) { AddFinding( MX_S_WARNING, std::to_wstring( m_sTrailing ) + _DEC_WS_859E8D3C__nonzero_bytes_lie_between_the_Rich_header_and_the_PE_header__the_linker_fills_this_space_with_zeros_, true, sRich + 8 ); }
		if ( sDanS != 0x80 ) { AddFinding( MX_S_INFO, _DEC_WS_502EC4E4_The_Rich_header_starts_at_ + Hex32( uint32_t( sDanS ) ) + _DEC_WS_4280405A__instead_of_the_usual_0x00000080__so_the_DOS_stub_is_not_the_standard_one_, true, sDanS ); }
		return true;
	}

	/**
	 * Adds cross-checks against the rest of the PE file (imports and resources).
	 *
	 * \param _poPe The PE file.
	 **/
	void CPeRichHeader::CrossCheck( const CPeObject &_poPe ) {
		if ( !m_bPresent ) { return; }
		uint64_t ui64Imports = 0;
		bool bImportRecord = false, bResRecord = false;
		for ( const auto & aE : m_vEntries ) {
			if ( Kind( aE.ProdId() ) == MX_K_IMPORT ) {
				ui64Imports += aE.ui32Count;
				bImportRecord = true;
			}
			if ( Kind( aE.ProdId() ) == MX_K_CVTRES || Kind( aE.ProdId() ) == MX_K_RESOURCE ) { bResRecord = true; }
		}
		const size_t sFunctions = _poPe.ImportFunctions().size();
		if ( bImportRecord ) {
			if ( !sFunctions && !_poPe.DelayImportDllCount() ) { AddFinding( MX_S_WARNING, _DEC_WS_109550C5_The_Rich_header_records_ + std::to_wstring( ui64Imports ) + _DEC_WS_93308A70__imported_symbols__but_the_file_has_no_imports_ ); }
			else {
				AddFinding( MX_S_INFO, _DEC_WS_109550C5_The_Rich_header_records_ + std::to_wstring( ui64Imports ) + _DEC_WS_C330F0EA__symbols_resolved_through_import_libraries__the_import_table_names_ + std::to_wstring( sFunctions ) +
					_DEC_WS_552B54D7__functions__delay_loaded_and_data_imports_account_for_differences__ );
			}
		}
		const bool bResources = _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_RESOURCE && _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress &&
			_poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].Size;
		if ( bResRecord && !bResources ) { AddFinding( MX_S_WARNING, _DEC_WS_70C74B52_The_Rich_header_records_a_resource_object__but_the_file_has_no_resource_directory__the_resources_were_removed_after_linking_ ); }
		else if ( !bResRecord && bResources && m_vEntries.size() ) { AddFinding( MX_S_INFO, _DEC_WS_73316A9D_The_file_has_resources__but_the_Rich_header_records_no_resource_object__the_resources_were_probably_added_after_linking_ ); }
	}

	/**
	 * Adds a finding.
	 *
	 * \param _ui8Severity The severity (MX_SEVERITY).
	 * \param _wsText The description.
	 * \param _bOffset True if _ui64Offset is meaningful.
	 * \param _ui64Offset A related file offset.
	 **/
	void CPeRichHeader::AddFinding( uint8_t _ui8Severity, const std::wstring &_wsText, bool _bOffset, uint64_t _ui64Offset ) {
		MX_FINDING fFind;
		fFind.ui8Severity = _ui8Severity;
		fFind.wsText = _wsText;
		fFind.bOffset = _bOffset;
		fFind.ui64Offset = _ui64Offset;
		m_vFindings.push_back( fFind );
	}

	/**
	 * Gets the sum of all counts.
	 *
	 * \return Returns the total.
	 **/
	uint64_t CPeRichHeader::TotalCount() const {
		uint64_t ui64Ret = 0;
		for ( const auto & aE : m_vEntries ) { ui64Ret += aE.ui32Count; }
		return ui64Ret;
	}

	/**
	 * Gets the sum of the counts of object-producing records (everything except imported symbols and the linker).
	 *
	 * \return Returns the total.
	 **/
	uint64_t CPeRichHeader::ObjectCount() const {
		uint64_t ui64Ret = 0;
		for ( const auto & aE : m_vEntries ) {
			const uint8_t ui8Cat = Category( aE.ProdId() );
			if ( ui8Cat != MX_C_IMPORTS && ui8Cat != MX_C_LINKER ) { ui64Ret += aE.ui32Count; }
		}
		return ui64Ret;
	}

	/**
	 * Gets the index of the linker record.
	 *
	 * \return Returns the record, or SIZE_MAX.
	 **/
	size_t CPeRichHeader::LinkerEntry() const {
		size_t sRet = SIZE_MAX;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( Kind( m_vEntries[I].ProdId() ) == MX_K_LINKER ) { sRet = I; }
		}
		return sRet;
	}

	/**
	 * Determines whether a product ID is known.
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns true if the product ID is in the table.
	 **/
	bool CPeRichHeader::Known( uint16_t _ui16ProdId ) { return _ui16ProdId < std::size( g_pProducts ); }

	/**
	 * Gets the kind of a product.
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the kind (MX_KIND).
	 **/
	uint8_t CPeRichHeader::Kind( uint16_t _ui16ProdId ) { return Known( _ui16ProdId ) ? g_pProducts[_ui16ProdId].ui8Kind : MX_K_UNKNOWN; }

	/**
	 * Gets the variant of a product.
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the variant (MX_VARIANT).
	 **/
	uint8_t CPeRichHeader::Variant( uint16_t _ui16ProdId ) { return Known( _ui16ProdId ) ? g_pProducts[_ui16ProdId].ui8Variant : MX_V_NONE; }

	/**
	 * Gets the category of a product.
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the category (MX_CATEGORY).
	 **/
	uint8_t CPeRichHeader::Category( uint16_t _ui16ProdId ) {
		switch ( Kind( _ui16ProdId ) ) {
			case MX_K_UTC : {}
			case MX_K_PHX : {
				switch ( Variant( _ui16ProdId ) ) {
					case MX_V_C : {}
					case MX_V_C_STD : {}
					case MX_V_C_BOOK : {}
					case MX_V_CVTCIL_C : { return MX_C_C; }
					case MX_V_CPP : {}
					case MX_V_CPP_STD : {}
					case MX_V_CPP_BOOK : {}
					case MX_V_CVTCIL_CPP : { return MX_C_CPP; }
					case MX_V_LTCG_C : {}
					case MX_V_LTCG_CPP : {}
					case MX_V_LTCG_MSIL : { return MX_C_LTCG; }
					case MX_V_POGO_I_C : {}
					case MX_V_POGO_I_CPP : {}
					case MX_V_POGO_O_C : {}
					case MX_V_POGO_O_CPP : { return MX_C_PGO; }
					default : { return MX_C_OTHER; }
				}
			}
			case MX_K_MASM : { return MX_C_ASSEMBLER; }
			case MX_K_CVTRES : {}
			case MX_K_RESOURCE : { return MX_C_RESOURCES; }
			case MX_K_IMPLIB : {}
			case MX_K_EXPORT : { return MX_C_IMPORT_LIBRARIES; }
			case MX_K_IMPORT : { return MX_C_IMPORTS; }
			case MX_K_LINKER : { return MX_C_LINKER; }
			default : { return MX_C_OTHER; }
		}
	}

	/**
	 * Gets Microsoft's internal name of a product (for example "Utc1900_CPP").
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the name.
	 **/
	std::wstring CPeRichHeader::ProductName( uint16_t _ui16ProdId ) {
		if ( !Known( _ui16ProdId ) ) { return _DEC_WS_22FCE68F_Unknown_product_ + Hex32( _ui16ProdId ).substr( 6 ); }
		const MX_PRODUCT & pProd = g_pProducts[_ui16ProdId];
		const std::wstring wsKinds[MX_K_TOTAL] = { _DEC_WS_629B9E5B_Unknown, _DEC_WS_9AE2CB2B_Import, _DEC_WS_6480558B_Linker, _DEC_WS_9DC8A65F_Cvtomf, _DEC_WS_2C32F89F_Cvtres, _DEC_WS_0ADEB959_Utc, _DEC_WS_BF4A7F08_AliasObj, _DEC_WS_3E8DCCEF_VisualBasic, _DEC_WS_363EC93B_Masm,
			_DEC_WS_C5460BB9_Implib, _DEC_WS_452013A2_Export, _DEC_WS_9E53CBB4_Cvtpgd, _DEC_WS_044AFA87_ILAsm, _DEC_WS_6007EF03_Phx, _DEC_WS_45E79640_Resource, _DEC_WS_2E0C54A0_PhoenixPrerelease };
		const std::wstring wsVariants[MX_V_TOTAL] = { std::wstring(), _DEC_WS_51B85A57_Basic, _DEC_WS_3DD7FFA7_C, _DEC_WS_5C4DE62B_CPP, _DEC_WS_2569432A_C_Std, _DEC_WS_200AE108_CPP_Std, _DEC_WS_C8DE5268_C_Book, _DEC_WS_1DBB702E_CPP_Book, _DEC_WS_2A493F98_LTCG_C, _DEC_WS_9FF71939_LTCG_CPP,
			_DEC_WS_8B6BFD55_LTCG_MSIL, _DEC_WS_746A2479_POGO_I_C, _DEC_WS_52F74C5B_POGO_I_CPP, _DEC_WS_70E758CB_POGO_O_C, _DEC_WS_DDB7B9FB_POGO_O_CPP, _DEC_WS_47139C30_CVTCIL_C, _DEC_WS_B6F6B0D0_CVTCIL_CPP };
		std::wstring wsRet = wsKinds[std::min<uint8_t>( pProd.ui8Kind, MX_K_TOTAL - 1 )];
		const bool bVersioned = pProd.ui8Kind != MX_K_UNKNOWN && pProd.ui8Kind != MX_K_RESOURCE && pProd.ui8Kind != MX_K_PHOENIX_PRERELEASE;
		if ( bVersioned ) { wsRet += std::to_wstring( pProd.ui16Ver ); }
		if ( pProd.ui8Sub ) {
			wsRet.push_back( L'_' );
			wsRet += std::to_wstring( pProd.ui8Sub );
		}
		if ( pProd.ui8P ) { wsRet.push_back( L'p' ); }
		if ( pProd.ui8Variant ) {
			wsRet.push_back( L'_' );
			wsRet += wsVariants[std::min<uint8_t>( pProd.ui8Variant, MX_V_TOTAL - 1 )];
		}
		return wsRet;
	}

	/**
	 * Gets a description of a product (for example "C++ compiler").
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the description.
	 **/
	std::wstring CPeRichHeader::ToolName( uint16_t _ui16ProdId ) {
		if ( _ui16ProdId == 0 ) { return _DEC_WS_7444BC66_Unmarked_objects__no_comp_id_; }
		switch ( Kind( _ui16ProdId ) ) {
			case MX_K_IMPORT : { return _DEC_WS_A06B17B0_Imported_symbols__import_libraries_; }
			case MX_K_LINKER : { return _DEC_WS_3AFA9AA4_Linker__LINK_; }
			case MX_K_CVTOMF : { return _DEC_WS_D9889EE5_OMF_to_COFF_converter; }
			case MX_K_CVTRES : { return _DEC_WS_F05C229A_Resource_object__CVTRES_; }
			case MX_K_ALIASOBJ : { return _DEC_WS_183A26F2_Alias_object; }
			case MX_K_VISUALBASIC : { return _DEC_WS_3D6D519E_Visual_Basic_native_compiler; }
			case MX_K_MASM : { return _DEC_WS_BD57B375_Assembler__MASM_; }
			case MX_K_IMPLIB : { return _DEC_WS_24F921D2_Import_library__LIB_; }
			case MX_K_EXPORT : { return _DEC_WS_ACB5796A_Export_file__LIB__DEF_; }
			case MX_K_CVTPGD : { return _DEC_WS_C9FD920A_Profile_database_converter__PGO_; }
			case MX_K_ILASM : { return _DEC_WS_BEAFA5FF_IL_assembler; }
			case MX_K_RESOURCE : { return _DEC_WS_F2B4DF4A_Resource_object; }
			case MX_K_PHOENIX_PRERELEASE : { return _DEC_WS_659B964A_Phoenix_compiler__prerelease_; }
			case MX_K_UTC : {}
			case MX_K_PHX : {
				const std::wstring wsBase = Kind( _ui16ProdId ) == MX_K_PHX ? _DEC_WS_605AC836_Phoenix_ : std::wstring();
				switch ( Variant( _ui16ProdId ) ) {
					case MX_V_BASIC : { return wsBase + _DEC_WS_AD25ED09_Basic_compiler; }
					case MX_V_C : { return wsBase + _DEC_WS_DBB63456_C_compiler; }
					case MX_V_CPP : { return wsBase + _DEC_WS_6399B358_C___compiler; }
					case MX_V_C_STD : { return wsBase + _DEC_WS_49668824_C_compiler__Standard_Edition_; }
					case MX_V_CPP_STD : { return wsBase + _DEC_WS_A4894420_C___compiler__Standard_Edition_; }
					case MX_V_C_BOOK : { return wsBase + _DEC_WS_EF35DD15_C_compiler__Learning_Edition_; }
					case MX_V_CPP_BOOK : { return wsBase + _DEC_WS_02DA1111_C___compiler__Learning_Edition_; }
					case MX_V_LTCG_C : { return wsBase + _DEC_WS_C48058EB_C_compiler__link_time_code_generation; }
					case MX_V_LTCG_CPP : { return wsBase + _DEC_WS_7C2109D7_C___compiler__link_time_code_generation; }
					case MX_V_LTCG_MSIL : { return wsBase + _DEC_WS_39F06FAD_Link_time_code_generation__MSIL_; }
					case MX_V_POGO_I_C : { return wsBase + _DEC_WS_6D60576F_C_compiler__PGO_instrumented; }
					case MX_V_POGO_I_CPP : { return wsBase + _DEC_WS_3A2F73EF_C___compiler__PGO_instrumented; }
					case MX_V_POGO_O_C : { return wsBase + _DEC_WS_9033BFC5_C_compiler__PGO_optimized; }
					case MX_V_POGO_O_CPP : { return wsBase + _DEC_WS_7D125348_C___compiler__PGO_optimized; }
					case MX_V_CVTCIL_C : { return wsBase + _DEC_WS_F51E57D8_C_compiler__CIL_converted_to_native; }
					case MX_V_CVTCIL_CPP : { return wsBase + _DEC_WS_6D4C0289_C___compiler__CIL_converted_to_native; }
					default : { return wsBase + _DEC_WS_5314DF1F_Compiler; }
				}
			}
			default : { return _DEC_WS_B2850FAD_Unknown_tool; }
		}
	}

	/**
	 * Explains what the count of a product means.
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the explanation.
	 **/
	std::wstring CPeRichHeader::CountMeaning( uint16_t _ui16ProdId ) {
		if ( _ui16ProdId == 0 ) { return _DEC_WS_5302714A_Objects_that_carry_no_comp_id__such_as_objects_from_compilers_older_than_Visual_C___5_0_or_from_other_vendors_; }
		switch ( Kind( _ui16ProdId ) ) {
			case MX_K_IMPORT : { return _DEC_WS_544F5A0A_The_count_is_the_number_of_imported_symbols_resolved_through_import_libraries__not_a_number_of_object_files_; }
			case MX_K_LINKER : { return _DEC_WS_D8E148D8_The_linker_records_itself_once__its_build_is_the_build_of_LINK_EXE_that_produced_the_image_; }
			case MX_K_CVTRES : {}
			case MX_K_RESOURCE : { return _DEC_WS_9E06D310_Compiled_resources___res__are_converted_to_one_object__the_count_is_normally_1_; }
			case MX_K_IMPLIB : {}
			case MX_K_EXPORT : { return _DEC_WS_AF10CC83_The_count_is_the_number_of_import_library_members__or_export_objects__that_were_linked_; }
			case MX_K_MASM : { return _DEC_WS_A8604DEA_The_count_is_the_number_of_objects_assembled_by_MASM_; }
			case MX_K_UTC : {}
			case MX_K_PHX : { return _DEC_WS_1747B78D_The_count_is_the_number_of_object_files_compiled_by_this_compiler_build__including_objects_inside_static_libraries_; }
			default : { return _DEC_WS_B0916B4F_The_count_is_the_number_of_objects_this_tool_produced_; }
		}
	}

	/**
	 * Gets the toolset family of a product (for example 1400 for Visual Studio 2015 and later).
	 *
	 * \param _ui16ProdId The product ID.
	 * \return Returns the family, or 0 if unknown.
	 **/
	uint32_t CPeRichHeader::Family( uint16_t _ui16ProdId ) {
		if ( !Known( _ui16ProdId ) ) { return _ui16ProdId > 0x010E ? 1400 : 0; }
		const MX_PRODUCT & pProd = g_pProducts[_ui16ProdId];
		const uint32_t ui32V = pProd.ui16Ver;
		switch ( pProd.ui8Kind ) {
			case MX_K_UNKNOWN : {}
			case MX_K_IMPORT : {}
			case MX_K_PHOENIX_PRERELEASE : { return 0; }
			case MX_K_RESOURCE : { return 900; }
			case MX_K_ILASM : { return 700; }
			case MX_K_UTC : {}
			case MX_K_CVTPGD : {}
			case MX_K_PHX : {
				switch ( ui32V ) {
					case 11 : { return 500; }
					case 12 : { return 600; }
					case 13 : {}
					case 1300 : { return 700; }
					case 1310 : { return 710; }
					case 1400 : { return 800; }
					case 1500 : { return 900; }
					case 1600 : { return 1000; }
					case 1610 : { return 1010; }
					case 1700 : { return 1100; }
					case 1800 : { return 1200; }
					case 1810 : { return 1210; }
					case 1900 : { return 1400; }
					default : { return 0; }
				}
			}
			default : {
				if ( ui32V < 100 ) { return ui32V * 10; }
				if ( ui32V < 700 ) { return (ui32V / 100) * 100; }
				return ui32V;
			}
		}
	}

	/**
	 * Identifies the Visual Studio release of a record.
	 *
	 * \param _ui16ProdId The product ID.
	 * \param _ui16Build The build number.
	 * \param _bExact Receives true if the build matches a known release exactly.
	 * \return Returns the release name, or an empty string.
	 **/
	std::wstring CPeRichHeader::ToolsetName( uint16_t _ui16ProdId, uint16_t _ui16Build, bool &_bExact ) {
		_bExact = false;
		const uint32_t ui32F = Family( _ui16ProdId );
		if ( ui32F == 1400 ) {
			const std::wstring wsProducts[4] = { _DEC_WS_89440227_Visual_Studio_2015, _DEC_WS_674A630B_Visual_Studio_2017, _DEC_WS_80F24E0C_Visual_Studio_2019, _DEC_WS_3C0DC447_Visual_Studio_2022 };
			const MX_MODERN * pmRel = Modern( _ui16Build );
			if ( !pmRel ) { return _DEC_WS_70E07B0A_Visual_Studio_2015__prerelease_; }
			_bExact = _ui16Build - pmRel->ui16Build < 40;
			std::wstring wsRet = wsProducts[pmRel->ui8Product];
			if ( pmRel->ui8Product == 0 ) { wsRet += pmRel->ui8Minor ? (_DEC_WS_79AF48A3__Update_ + std::to_wstring( pmRel->ui8Minor )) : std::wstring( _DEC_WS_38F42F81__RTM ); }
			else { wsRet += std::wstring( 1, L' ' ) + std::to_wstring( 14 + pmRel->ui8Product ) + std::wstring( 1, L'.' ) + std::to_wstring( pmRel->ui8Minor ); }
			if ( pmRel == &g_mModern[std::size( g_mModern ) - 1] && _ui16Build - pmRel->ui16Build >= 400 ) { wsRet += _DEC_WS_3B49A57A__or_later; }
			return wsRet;
		}
		std::wstring wsRet;
		switch ( ui32F ) {
			case 500 : { wsRet = _DEC_WS_2764CE86_Visual_C___5_0; break; }
			case 600 : { wsRet = _DEC_WS_252270DF_Visual_C___6_0; break; }
			case 700 : { wsRet = _DEC_WS_02A04D51_Visual_Studio__NET_2002; break; }
			case 710 : { wsRet = _DEC_WS_75A77DC7_Visual_Studio__NET_2003; break; }
			case 800 : { wsRet = _DEC_WS_905F3366_Visual_Studio_2005; break; }
			case 900 : { wsRet = _DEC_WS_EEEE4FDB_Visual_Studio_2008; break; }
			case 1000 : { wsRet = _DEC_WS_F92EF6A8_Visual_Studio_2010; break; }
			case 1010 : { wsRet = _DEC_WS_F219C0B9_Visual_Studio_2010_SP1; break; }
			case 1100 : { wsRet = _DEC_WS_17209784_Visual_Studio_2012; break; }
			case 1200 : { wsRet = _DEC_WS_6027A712_Visual_Studio_2013; break; }
			case 1210 : { wsRet = _DEC_WS_85A94CB1_Visual_C___November_2013_CTP; break; }
			default : { return std::wstring(); }
		}
		const MX_CLASSIC * pcRel = nullptr;
		for ( const auto & aC : g_cClassic ) {
			if ( aC.ui16Family == ui32F && aC.ui16Build <= _ui16Build ) { pcRel = &aC; }
		}
		if ( pcRel ) {
			_bExact = pcRel->ui16Build == _ui16Build;
			if ( pcRel->ui8Type == 1 ) { wsRet += _DEC_WS_3DF1C091__SP + std::to_wstring( pcRel->ui8Number ); }
			else if ( pcRel->ui8Type == 2 ) { wsRet += _DEC_WS_79AF48A3__Update_ + std::to_wstring( pcRel->ui8Number ); }
		}
		return wsRet;
	}

	/**
	 * Gets the version of the tool that wrote a record (for example "19.40.33808").
	 *
	 * \param _ui16ProdId The product ID.
	 * \param _ui16Build The build number.
	 * \return Returns the version, or an empty string.
	 **/
	std::wstring CPeRichHeader::ToolVersion( uint16_t _ui16ProdId, uint16_t _ui16Build ) {
		if ( !Known( _ui16ProdId ) || !_ui16ProdId ) { return std::wstring(); }
		const MX_PRODUCT & pProd = g_pProducts[_ui16ProdId];
		if ( pProd.ui8Kind == MX_K_IMPORT || pProd.ui8Kind == MX_K_RESOURCE || pProd.ui8Kind == MX_K_PHOENIX_PRERELEASE ) { return std::wstring(); }
		const bool bCompiler = pProd.ui8Kind == MX_K_UTC || pProd.ui8Kind == MX_K_CVTPGD || pProd.ui8Kind == MX_K_PHX;
		const std::wstring wsDot( 1, L'.' );
		if ( Family( _ui16ProdId ) == 1400 ) {
			const MX_MODERN * pmRel = Modern( _ui16Build );
			const uint32_t ui32Minor = pmRel ? pmRel->ui8ClMinor : 0;
			return std::to_wstring( bCompiler ? 19 : 14 ) + wsDot + Two( ui32Minor ) + wsDot + std::to_wstring( _ui16Build );
		}
		const uint32_t ui32V = pProd.ui16Ver;
		const uint32_t ui32Major = ui32V >= 100 ? ui32V / 100 : (ui32V >= 20 ? ui32V / 10 : ui32V);
		const uint32_t ui32Minor = ui32V >= 100 ? ui32V % 100 : (ui32V >= 20 ? (ui32V % 10) * 10 : 0);
		return std::to_wstring( ui32Major ) + wsDot + Two( ui32Minor ) + wsDot + std::to_wstring( _ui16Build );
	}

	/**
	 * Gets a sortable rank of a record's toolset (the family, then the build).
	 *
	 * \param _ui16ProdId The product ID.
	 * \param _ui16Build The build number.
	 * \return Returns the rank, or 0 if unknown.
	 **/
	uint64_t CPeRichHeader::ToolsetRank( uint16_t _ui16ProdId, uint16_t _ui16Build ) {
		const uint32_t ui32F = Family( _ui16ProdId );
		return ui32F ? (uint64_t( ui32F ) << 16) | _ui16Build : 0;
	}

	/**
	 * Gets the name of a category.
	 *
	 * \param _ui8Category The category (MX_CATEGORY).
	 * \return Returns the name.
	 **/
	std::wstring CPeRichHeader::CategoryName( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case MX_C_C : { return _DEC_WS_3DD7FFA7_C; }
			case MX_C_CPP : { return _DEC_WS_5751EEA2_C__; }
			case MX_C_LTCG : { return _DEC_WS_E8ACE09C_Link_time_code_generation; }
			case MX_C_PGO : { return _DEC_WS_5588BD41_Profile_guided_optimization; }
			case MX_C_ASSEMBLER : { return _DEC_WS_9F47F004_Assembler; }
			case MX_C_RESOURCES : { return _DEC_WS_6D97690D_Resources; }
			case MX_C_IMPORT_LIBRARIES : { return _DEC_WS_7761447D_Import_libraries; }
			case MX_C_IMPORTS : { return _DEC_WS_6930E99B_Imported_symbols; }
			case MX_C_LINKER : { return _DEC_WS_6480558B_Linker; }
			default : { return _DEC_WS_18991A24_Other; }
		}
	}

	/**
	 * Calculates the Rich header checksum.
	 *
	 * \param _pui8Data The bytes from file offset 0 up to "DanS".
	 * \param _ui32DanS The offset of "DanS".
	 * \param _vEntries The decoded records.
	 * \return Returns the checksum.
	 **/
	uint32_t CPeRichHeader::CalculateChecksum( const uint8_t * _pui8Data, uint32_t _ui32DanS, const std::vector<MX_ENTRY> &_vEntries ) {
		uint32_t ui32Sum = _ui32DanS;
		for ( uint32_t I = 0; I < _ui32DanS; ++I ) {
			if ( I >= 0x3C && I < 0x40 ) { continue; }
			ui32Sum += Rol( _pui8Data[I], I );
		}
		for ( const auto & aE : _vEntries ) { ui32Sum += Rol( aE.ui32CompId, aE.ui32Count ); }
		return ui32Sum;
	}

}	// namespace mx
