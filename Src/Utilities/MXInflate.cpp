#include "MXInflate.h"

namespace mx {

	// == Functions.
	/**
	 * Decompresses raw DEFLATE data.
	 *
	 * \param _pui8Src The compressed data.
	 * \param _sSrcLen The number of compressed bytes.
	 * \param _vDst Receives the decompressed data.
	 * \param _sMaxOut The most bytes to produce.
	 * \param _psConsumed If not nullptr, receives the number of input bytes used.
	 * \return Returns the result (MX_RESULT).
	 **/
	uint32_t CInflate::Inflate( const uint8_t * _pui8Src, size_t _sSrcLen, std::vector<uint8_t> &_vDst, size_t _sMaxOut, size_t * _psConsumed ) {
		_vDst.clear();
		if ( _psConsumed ) { (*_psConsumed) = 0; }
		if ( !_pui8Src && _sSrcLen ) { return MX_R_INVALID; }
		MX_STATE sState;
		sState.pui8Src = _pui8Src;
		sState.sSrcLen = _sSrcLen;
		sState.pvDst = &_vDst;
		sState.sMaxOut = _sMaxOut;
		static const uint8_t ui8Order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
		uint32_t ui32Result = MX_R_OK;
		try {
			uint32_t ui32Last = 0;
			do {
				ui32Last = Bits( sState, 1 );
				const uint32_t ui32Type = Bits( sState, 2 );
				if ( sState.bEnd ) { return MX_R_TRUNCATED; }
				if ( ui32Type == 0 ) {
					sState.ui32Bits = 0;
					sState.ui32BitCount = 0;
					if ( sState.sPos + 4 > sState.sSrcLen ) { return MX_R_TRUNCATED; }
					const uint32_t ui32Len = uint32_t( _pui8Src[sState.sPos] ) | (uint32_t( _pui8Src[sState.sPos+1] ) << 8);
					const uint32_t ui32NLen = uint32_t( _pui8Src[sState.sPos+2] ) | (uint32_t( _pui8Src[sState.sPos+3] ) << 8);
					sState.sPos += 4;
					if ( ui32Len != (~ui32NLen & 0xFFFF) ) { return MX_R_INVALID; }
					if ( sState.sPos + ui32Len > sState.sSrcLen ) { return MX_R_TRUNCATED; }
					if ( _vDst.size() + ui32Len > _sMaxOut ) { return MX_R_TOO_LARGE; }
					_vDst.insert( _vDst.end(), _pui8Src + sState.sPos, _pui8Src + sState.sPos + ui32Len );
					sState.sPos += ui32Len;
				}
				else if ( ui32Type == 1 ) {
					static const MX_HUFFMAN hFixedLen = []() {
						MX_HUFFMAN hTable;
						uint8_t ui8Lengths[288];
						for ( uint32_t I = 0; I < 144; ++I ) { ui8Lengths[I] = 8; }
						for ( uint32_t I = 144; I < 256; ++I ) { ui8Lengths[I] = 9; }
						for ( uint32_t I = 256; I < 280; ++I ) { ui8Lengths[I] = 7; }
						for ( uint32_t I = 280; I < 288; ++I ) { ui8Lengths[I] = 8; }
						Build( hTable, ui8Lengths, 288 );
						return hTable;
					}();
					static const MX_HUFFMAN hFixedDist = []() {
						MX_HUFFMAN hTable;
						uint8_t ui8Lengths[30];
						for ( uint32_t I = 0; I < 30; ++I ) { ui8Lengths[I] = 5; }
						Build( hTable, ui8Lengths, 30 );
						return hTable;
					}();
					ui32Result = Codes( sState, hFixedLen, hFixedDist );
					if ( ui32Result != MX_R_OK ) { return ui32Result; }
				}
				else if ( ui32Type == 2 ) {
					const uint32_t ui32NLen = Bits( sState, 5 ) + 257;
					const uint32_t ui32NDist = Bits( sState, 5 ) + 1;
					const uint32_t ui32NCode = Bits( sState, 4 ) + 4;
					if ( sState.bEnd ) { return MX_R_TRUNCATED; }
					if ( ui32NLen > 286 || ui32NDist > 30 ) { return MX_R_INVALID; }
					uint8_t ui8Lengths[320] = {};
					for ( uint32_t I = 0; I < ui32NCode; ++I ) { ui8Lengths[ui8Order[I]] = uint8_t( Bits( sState, 3 ) ); }
					MX_HUFFMAN hCode;
					if ( !Build( hCode, ui8Lengths, 19 ) ) { return MX_R_INVALID; }
					uint32_t ui32Index = 0;
					while ( ui32Index < ui32NLen + ui32NDist ) {
						const int32_t i32Sym = Decode( sState, hCode );
						if ( sState.bEnd ) { return MX_R_TRUNCATED; }
						if ( i32Sym < 0 ) { return MX_R_INVALID; }
						if ( i32Sym < 16 ) {
							ui8Lengths[ui32Index++] = uint8_t( i32Sym );
							continue;
						}
						uint8_t ui8Value = 0;
						uint32_t ui32Repeat = 0;
						if ( i32Sym == 16 ) {
							if ( ui32Index == 0 ) { return MX_R_INVALID; }
							ui8Value = ui8Lengths[ui32Index-1];
							ui32Repeat = 3 + Bits( sState, 2 );
						}
						else if ( i32Sym == 17 ) { ui32Repeat = 3 + Bits( sState, 3 ); }
						else { ui32Repeat = 11 + Bits( sState, 7 ); }
						if ( ui32Index + ui32Repeat > ui32NLen + ui32NDist ) { return MX_R_INVALID; }
						while ( ui32Repeat-- ) { ui8Lengths[ui32Index++] = ui8Value; }
					}
					if ( ui8Lengths[256] == 0 ) { return MX_R_INVALID; }
					MX_HUFFMAN hLen, hDist;
					if ( !Build( hLen, ui8Lengths, ui32NLen ) ) { return MX_R_INVALID; }
					if ( !Build( hDist, ui8Lengths + ui32NLen, ui32NDist ) ) { return MX_R_INVALID; }
					ui32Result = Codes( sState, hLen, hDist );
					if ( ui32Result != MX_R_OK ) { return ui32Result; }
				}
				else { return MX_R_INVALID; }
			} while ( !ui32Last );
		}
		catch ( ... ) { return MX_R_TOO_LARGE; }
		if ( _psConsumed ) { (*_psConsumed) = sState.sPos; }
		return MX_R_OK;
	}

	/**
	 * Reads bits.
	 *
	 * \param _sState The state.
	 * \param _ui32Count The number of bits (at most 16).
	 * \return Returns the bits, least significant first.
	 **/
	uint32_t CInflate::Bits( MX_STATE &_sState, uint32_t _ui32Count ) {
		while ( _sState.ui32BitCount < _ui32Count ) {
			if ( _sState.sPos >= _sState.sSrcLen ) {
				_sState.bEnd = true;
				return 0;
			}
			_sState.ui32Bits |= uint32_t( _sState.pui8Src[_sState.sPos++] ) << _sState.ui32BitCount;
			_sState.ui32BitCount += 8;
		}
		const uint32_t ui32Ret = _sState.ui32Bits & ((1U << _ui32Count) - 1);
		_sState.ui32Bits >>= _ui32Count;
		_sState.ui32BitCount -= _ui32Count;
		return ui32Ret;
	}

	/**
	 * Builds a decoding table.
	 *
	 * \param _hTable Receives the table.
	 * \param _pui8Lengths The code lengths.
	 * \param _ui32Count The number of symbols.
	 * \return Returns true if the code is not over-subscribed.
	 **/
	bool CInflate::Build( MX_HUFFMAN &_hTable, const uint8_t * _pui8Lengths, uint32_t _ui32Count ) {
		for ( auto & aCount : _hTable.ui16Count ) { aCount = 0; }
		for ( uint32_t I = 0; I < _ui32Count; ++I ) {
			if ( _pui8Lengths[I] > 15 ) { return false; }
			++_hTable.ui16Count[_pui8Lengths[I]];
		}
		if ( _hTable.ui16Count[0] == _ui32Count ) { return true; }
		int32_t i32Left = 1;
		for ( uint32_t I = 1; I < 16; ++I ) {
			i32Left <<= 1;
			i32Left -= _hTable.ui16Count[I];
			if ( i32Left < 0 ) { return false; }
		}
		uint16_t ui16Offs[16] = {};
		for ( uint32_t I = 1; I < 15; ++I ) { ui16Offs[I+1] = uint16_t( ui16Offs[I] + _hTable.ui16Count[I] ); }
		for ( uint32_t I = 0; I < _ui32Count; ++I ) {
			if ( _pui8Lengths[I] ) { _hTable.ui16Symbol[ui16Offs[_pui8Lengths[I]]++] = uint16_t( I ); }
		}
		return true;
	}

	/**
	 * Decodes one symbol.
	 *
	 * \param _sState The state.
	 * \param _hTable The table.
	 * \return Returns the symbol, or -1 on error.
	 **/
	int32_t CInflate::Decode( MX_STATE &_sState, const MX_HUFFMAN &_hTable ) {
		int32_t i32Code = 0, i32First = 0, i32Index = 0;
		for ( uint32_t I = 1; I < 16; ++I ) {
			i32Code |= int32_t( Bits( _sState, 1 ) );
			if ( _sState.bEnd ) { return -1; }
			const int32_t i32Count = _hTable.ui16Count[I];
			if ( i32Code - i32Count < i32First ) {
				const int32_t i32Pos = i32Index + (i32Code - i32First);
				return (i32Pos >= 0 && i32Pos < 320) ? int32_t( _hTable.ui16Symbol[i32Pos] ) : -1;
			}
			i32Index += i32Count;
			i32First += i32Count;
			i32First <<= 1;
			i32Code <<= 1;
		}
		return -1;
	}

	/**
	 * Decodes the symbols of a compressed block.
	 *
	 * \param _sState The state.
	 * \param _hLength The literal/length table.
	 * \param _hDistance The distance table.
	 * \return Returns the result (MX_RESULT).
	 **/
	uint32_t CInflate::Codes( MX_STATE &_sState, const MX_HUFFMAN &_hLength, const MX_HUFFMAN &_hDistance ) {
		static const uint16_t ui16LenBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
		static const uint8_t ui8LenExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
		static const uint16_t ui16DistBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
		static const uint8_t ui8DistExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
		std::vector<uint8_t> & vDst = (*_sState.pvDst);
		for ( ;; ) {
			int32_t i32Sym = Decode( _sState, _hLength );
			if ( _sState.bEnd ) { return MX_R_TRUNCATED; }
			if ( i32Sym < 0 ) { return MX_R_INVALID; }
			if ( i32Sym < 256 ) {
				if ( vDst.size() >= _sState.sMaxOut ) { return MX_R_TOO_LARGE; }
				vDst.push_back( uint8_t( i32Sym ) );
				continue;
			}
			if ( i32Sym == 256 ) { return MX_R_OK; }
			i32Sym -= 257;
			if ( i32Sym >= 29 ) { return MX_R_INVALID; }
			const uint32_t ui32Len = ui16LenBase[i32Sym] + Bits( _sState, ui8LenExtra[i32Sym] );
			const int32_t i32DistSym = Decode( _sState, _hDistance );
			if ( _sState.bEnd ) { return MX_R_TRUNCATED; }
			if ( i32DistSym < 0 || i32DistSym >= 30 ) { return MX_R_INVALID; }
			const uint32_t ui32Dist = ui16DistBase[i32DistSym] + Bits( _sState, ui8DistExtra[i32DistSym] );
			if ( _sState.bEnd ) { return MX_R_TRUNCATED; }
			if ( ui32Dist > vDst.size() ) { return MX_R_INVALID; }
			if ( vDst.size() + ui32Len > _sState.sMaxOut ) { return MX_R_TOO_LARGE; }
			const size_t sFrom = vDst.size() - ui32Dist;
			for ( uint32_t I = 0; I < ui32Len; ++I ) {
				const uint8_t ui8Byte = vDst[sFrom+I];
				vDst.push_back( ui8Byte );
			}
		}
	}

}	// namespace mx
