#include "MXHashes.h"

#include <cstring>

namespace mx {

	namespace {

		/**
		 * Rotates a 32-bit value left.
		 *
		 * \param _ui32Val The value.
		 * \param _ui32Shift The number of bits by which to rotate (1-31).
		 * \return Returns the rotated value.
		 **/
		inline uint32_t												Rol32( uint32_t _ui32Val, uint32_t _ui32Shift ) {
			return (_ui32Val << _ui32Shift) | (_ui32Val >> (32 - _ui32Shift));
		}

		/**
		 * Rotates a 32-bit value right.
		 *
		 * \param _ui32Val The value.
		 * \param _ui32Shift The number of bits by which to rotate (1-31).
		 * \return Returns the rotated value.
		 **/
		inline uint32_t												Ror32( uint32_t _ui32Val, uint32_t _ui32Shift ) {
			return (_ui32Val >> _ui32Shift) | (_ui32Val << (32 - _ui32Shift));
		}

		/**
		 * Reads a little-endian 32-bit value.
		 *
		 * \param _pui8Src The bytes.
		 * \return Returns the value.
		 **/
		inline uint32_t												Le32( const uint8_t * _pui8Src ) {
			return uint32_t( _pui8Src[0] ) | (uint32_t( _pui8Src[1] ) << 8) | (uint32_t( _pui8Src[2] ) << 16) | (uint32_t( _pui8Src[3] ) << 24);
		}

		/**
		 * Reads a big-endian 32-bit value.
		 *
		 * \param _pui8Src The bytes.
		 * \return Returns the value.
		 **/
		inline uint32_t												Be32( const uint8_t * _pui8Src ) {
			return (uint32_t( _pui8Src[0] ) << 24) | (uint32_t( _pui8Src[1] ) << 16) | (uint32_t( _pui8Src[2] ) << 8) | uint32_t( _pui8Src[3] );
		}

		/**
		 * Writes a big-endian 32-bit value.
		 *
		 * \param _pui8Dst The destination.
		 * \param _ui32Val The value.
		 **/
		inline void													PutBe32( uint8_t * _pui8Dst, uint32_t _ui32Val ) {
			_pui8Dst[0] = uint8_t( _ui32Val >> 24 );
			_pui8Dst[1] = uint8_t( _ui32Val >> 16 );
			_pui8Dst[2] = uint8_t( _ui32Val >> 8 );
			_pui8Dst[3] = uint8_t( _ui32Val );
		}

		/**
		 * Writes a little-endian 32-bit value.
		 *
		 * \param _pui8Dst The destination.
		 * \param _ui32Val The value.
		 **/
		inline void													PutLe32( uint8_t * _pui8Dst, uint32_t _ui32Val ) {
			_pui8Dst[0] = uint8_t( _ui32Val );
			_pui8Dst[1] = uint8_t( _ui32Val >> 8 );
			_pui8Dst[2] = uint8_t( _ui32Val >> 16 );
			_pui8Dst[3] = uint8_t( _ui32Val >> 24 );
		}

		/**
		 * Feeds bytes into a 64-byte block buffer and hashes each block as it fills.
		 *
		 * \param _pui8Block The block buffer.
		 * \param _sBlockLen The number of bytes in the block buffer (updated).
		 * \param _ui64Bits The number of bits hashed so far (updated).
		 * \param _pui8Data The data.
		 * \param _sSize The number of bytes to which _pui8Data points.
		 * \param _fTransform The block function.
		 **/
		template <typename _tFunc>
		inline void													FeedBlocks( uint8_t * _pui8Block, size_t &_sBlockLen, uint64_t &_ui64Bits,
			const uint8_t * _pui8Data, size_t _sSize, _tFunc _fTransform ) {
			_ui64Bits += uint64_t( _sSize ) * 8;
			if ( _sBlockLen ) {
				size_t sTake = 64 - _sBlockLen;
				if ( sTake > _sSize ) { sTake = _sSize; }
				std::memcpy( _pui8Block + _sBlockLen, _pui8Data, sTake );
				_sBlockLen += sTake;
				_pui8Data += sTake;
				_sSize -= sTake;
				if ( _sBlockLen < 64 ) { return; }
				_fTransform( _pui8Block );
				_sBlockLen = 0;
			}
			while ( _sSize >= 64 ) {
				_fTransform( _pui8Data );
				_pui8Data += 64;
				_sSize -= 64;
			}
			if ( _sSize ) {
				std::memcpy( _pui8Block, _pui8Data, _sSize );
				_sBlockLen = _sSize;
			}
		}

		/**
		 * Pads the final block (0x80, zeros, and the bit count) and hashes the remaining blocks.
		 *
		 * \param _pui8Block The block buffer.
		 * \param _sBlockLen The number of bytes in the block buffer.
		 * \param _ui64Bits The number of bits hashed.
		 * \param _bBigEndian If true, the bit count is stored big-endian; otherwise little-endian.
		 * \param _fTransform The block function.
		 **/
		template <typename _tFunc>
		inline void													PadBlocks( uint8_t * _pui8Block, size_t _sBlockLen, uint64_t _ui64Bits, bool _bBigEndian, _tFunc _fTransform ) {
			_pui8Block[_sBlockLen++] = 0x80;
			if ( _sBlockLen > 56 ) {
				std::memset( _pui8Block + _sBlockLen, 0, 64 - _sBlockLen );
				_fTransform( _pui8Block );
				_sBlockLen = 0;
			}
			std::memset( _pui8Block + _sBlockLen, 0, 56 - _sBlockLen );
			for ( size_t I = 0; I < 8; ++I ) {
				_pui8Block[56+I] = _bBigEndian ? uint8_t( _ui64Bits >> (56 - I * 8) ) : uint8_t( _ui64Bits >> (I * 8) );
			}
			_fTransform( _pui8Block );
		}

	}	// namespace

	// == MD5.
	/**
	 * Starts a new hash.
	 **/
	void CHashes::MX_MD5::Reset() {
		m_ui32State[0] = 0x67452301;
		m_ui32State[1] = 0xEFCDAB89;
		m_ui32State[2] = 0x98BADCFE;
		m_ui32State[3] = 0x10325476;
		m_ui64Bits = 0;
		m_sBlockLen = 0;
	}

	/**
	 * Adds data to the hash.
	 *
	 * \param _pui8Data The data.
	 * \param _sSize The number of bytes to which _pui8Data points.
	 **/
	void CHashes::MX_MD5::Update( const uint8_t * _pui8Data, size_t _sSize ) {
		if ( !_pui8Data || !_sSize ) { return; }
		FeedBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, _pui8Data, _sSize, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
	}

	/**
	 * Finishes the hash.  Reset() must be called before the object is used again.
	 *
	 * \param _pui8Digest Receives the 16-byte digest.
	 **/
	void CHashes::MX_MD5::Final( uint8_t _pui8Digest[16] ) {
		PadBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, false, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
		for ( size_t I = 0; I < 4; ++I ) { PutLe32( _pui8Digest + I * 4, m_ui32State[I] ); }
	}

	/**
	 * Hashes one 64-byte block.
	 *
	 * \param _pui8Block The block.
	 **/
	void CHashes::MX_MD5::Transform( const uint8_t * _pui8Block ) {
		static const uint32_t s_ui32K[64] = {
			0xD76AA478, 0xE8C7B756, 0x242070DB, 0xC1BDCEEE, 0xF57C0FAF, 0x4787C62A, 0xA8304613, 0xFD469501,
			0x698098D8, 0x8B44F7AF, 0xFFFF5BB1, 0x895CD7BE, 0x6B901122, 0xFD987193, 0xA679438E, 0x49B40821,
			0xF61E2562, 0xC040B340, 0x265E5A51, 0xE9B6C7AA, 0xD62F105D, 0x02441453, 0xD8A1E681, 0xE7D3FBC8,
			0x21E1CDE6, 0xC33707D6, 0xF4D50D87, 0x455A14ED, 0xA9E3E905, 0xFCEFA3F8, 0x676F02D9, 0x8D2A4C8A,
			0xFFFA3942, 0x8771F681, 0x6D9D6122, 0xFDE5380C, 0xA4BEEA44, 0x4BDECFA9, 0xF6BB4B60, 0xBEBFBC70,
			0x289B7EC6, 0xEAA127FA, 0xD4EF3085, 0x04881D05, 0xD9D4D039, 0xE6DB99E5, 0x1FA27CF8, 0xC4AC5665,
			0xF4292244, 0x432AFF97, 0xAB9423A7, 0xFC93A039, 0x655B59C3, 0x8F0CCC92, 0xFFEFF47D, 0x85845DD1,
			0x6FA87E4F, 0xFE2CE6E0, 0xA3014314, 0x4E0811A1, 0xF7537E82, 0xBD3AF235, 0x2AD7D2BB, 0xEB86D391,
		};
		static const uint32_t s_ui32S[64] = {
			7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
			5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
			4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
			6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
		};
		uint32_t ui32M[16];
		for ( size_t I = 0; I < 16; ++I ) { ui32M[I] = Le32( _pui8Block + I * 4 ); }
		uint32_t ui32A = m_ui32State[0], ui32B = m_ui32State[1], ui32C = m_ui32State[2], ui32D = m_ui32State[3];
		for ( uint32_t I = 0; I < 64; ++I ) {
			uint32_t ui32F, ui32G;
			if ( I < 16 ) {
				ui32F = (ui32B & ui32C) | (~ui32B & ui32D);
				ui32G = I;
			}
			else if ( I < 32 ) {
				ui32F = (ui32D & ui32B) | (~ui32D & ui32C);
				ui32G = (5 * I + 1) & 15;
			}
			else if ( I < 48 ) {
				ui32F = ui32B ^ ui32C ^ ui32D;
				ui32G = (3 * I + 5) & 15;
			}
			else {
				ui32F = ui32C ^ (ui32B | ~ui32D);
				ui32G = (7 * I) & 15;
			}
			const uint32_t ui32Tmp = ui32D;
			ui32D = ui32C;
			ui32C = ui32B;
			ui32B = ui32B + Rol32( ui32A + ui32F + s_ui32K[I] + ui32M[ui32G], s_ui32S[I] );
			ui32A = ui32Tmp;
		}
		m_ui32State[0] += ui32A;
		m_ui32State[1] += ui32B;
		m_ui32State[2] += ui32C;
		m_ui32State[3] += ui32D;
	}

	// == SHA-1.
	/**
	 * Starts a new hash.
	 **/
	void CHashes::MX_SHA1::Reset() {
		m_ui32State[0] = 0x67452301;
		m_ui32State[1] = 0xEFCDAB89;
		m_ui32State[2] = 0x98BADCFE;
		m_ui32State[3] = 0x10325476;
		m_ui32State[4] = 0xC3D2E1F0;
		m_ui64Bits = 0;
		m_sBlockLen = 0;
	}

	/**
	 * Adds data to the hash.
	 *
	 * \param _pui8Data The data.
	 * \param _sSize The number of bytes to which _pui8Data points.
	 **/
	void CHashes::MX_SHA1::Update( const uint8_t * _pui8Data, size_t _sSize ) {
		if ( !_pui8Data || !_sSize ) { return; }
		FeedBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, _pui8Data, _sSize, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
	}

	/**
	 * Finishes the hash.  Reset() must be called before the object is used again.
	 *
	 * \param _pui8Digest Receives the 20-byte digest.
	 **/
	void CHashes::MX_SHA1::Final( uint8_t _pui8Digest[20] ) {
		PadBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, true, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
		for ( size_t I = 0; I < 5; ++I ) { PutBe32( _pui8Digest + I * 4, m_ui32State[I] ); }
	}

	/**
	 * Hashes one 64-byte block.
	 *
	 * \param _pui8Block The block.
	 **/
	void CHashes::MX_SHA1::Transform( const uint8_t * _pui8Block ) {
		uint32_t ui32W[80];
		for ( size_t I = 0; I < 16; ++I ) { ui32W[I] = Be32( _pui8Block + I * 4 ); }
		for ( size_t I = 16; I < 80; ++I ) { ui32W[I] = Rol32( ui32W[I-3] ^ ui32W[I-8] ^ ui32W[I-14] ^ ui32W[I-16], 1 ); }
		uint32_t ui32A = m_ui32State[0], ui32B = m_ui32State[1], ui32C = m_ui32State[2], ui32D = m_ui32State[3], ui32E = m_ui32State[4];
		for ( size_t I = 0; I < 80; ++I ) {
			uint32_t ui32F, ui32K;
			if ( I < 20 ) {
				ui32F = (ui32B & ui32C) | (~ui32B & ui32D);
				ui32K = 0x5A827999;
			}
			else if ( I < 40 ) {
				ui32F = ui32B ^ ui32C ^ ui32D;
				ui32K = 0x6ED9EBA1;
			}
			else if ( I < 60 ) {
				ui32F = (ui32B & ui32C) | (ui32B & ui32D) | (ui32C & ui32D);
				ui32K = 0x8F1BBCDC;
			}
			else {
				ui32F = ui32B ^ ui32C ^ ui32D;
				ui32K = 0xCA62C1D6;
			}
			const uint32_t ui32Tmp = Rol32( ui32A, 5 ) + ui32F + ui32E + ui32K + ui32W[I];
			ui32E = ui32D;
			ui32D = ui32C;
			ui32C = Rol32( ui32B, 30 );
			ui32B = ui32A;
			ui32A = ui32Tmp;
		}
		m_ui32State[0] += ui32A;
		m_ui32State[1] += ui32B;
		m_ui32State[2] += ui32C;
		m_ui32State[3] += ui32D;
		m_ui32State[4] += ui32E;
	}

	// == SHA-256.
	/**
	 * Starts a new hash.
	 **/
	void CHashes::MX_SHA256::Reset() {
		m_ui32State[0] = 0x6A09E667;
		m_ui32State[1] = 0xBB67AE85;
		m_ui32State[2] = 0x3C6EF372;
		m_ui32State[3] = 0xA54FF53A;
		m_ui32State[4] = 0x510E527F;
		m_ui32State[5] = 0x9B05688C;
		m_ui32State[6] = 0x1F83D9AB;
		m_ui32State[7] = 0x5BE0CD19;
		m_ui64Bits = 0;
		m_sBlockLen = 0;
	}

	/**
	 * Adds data to the hash.
	 *
	 * \param _pui8Data The data.
	 * \param _sSize The number of bytes to which _pui8Data points.
	 **/
	void CHashes::MX_SHA256::Update( const uint8_t * _pui8Data, size_t _sSize ) {
		if ( !_pui8Data || !_sSize ) { return; }
		FeedBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, _pui8Data, _sSize, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
	}

	/**
	 * Finishes the hash.  Reset() must be called before the object is used again.
	 *
	 * \param _pui8Digest Receives the 32-byte digest.
	 **/
	void CHashes::MX_SHA256::Final( uint8_t _pui8Digest[32] ) {
		PadBlocks( m_ui8Block, m_sBlockLen, m_ui64Bits, true, [this]( const uint8_t * _pui8B ) { Transform( _pui8B ); } );
		for ( size_t I = 0; I < 8; ++I ) { PutBe32( _pui8Digest + I * 4, m_ui32State[I] ); }
	}

	/**
	 * Hashes one 64-byte block.
	 *
	 * \param _pui8Block The block.
	 **/
	void CHashes::MX_SHA256::Transform( const uint8_t * _pui8Block ) {
		static const uint32_t s_ui32K[64] = {
			0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5,
			0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
			0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA,
			0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
			0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85,
			0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3, 0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
			0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3,
			0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2,
		};
		uint32_t ui32W[64];
		for ( size_t I = 0; I < 16; ++I ) { ui32W[I] = Be32( _pui8Block + I * 4 ); }
		for ( size_t I = 16; I < 64; ++I ) {
			const uint32_t ui32S0 = Ror32( ui32W[I-15], 7 ) ^ Ror32( ui32W[I-15], 18 ) ^ (ui32W[I-15] >> 3);
			const uint32_t ui32S1 = Ror32( ui32W[I-2], 17 ) ^ Ror32( ui32W[I-2], 19 ) ^ (ui32W[I-2] >> 10);
			ui32W[I] = ui32W[I-16] + ui32S0 + ui32W[I-7] + ui32S1;
		}
		uint32_t ui32V[8];
		for ( size_t I = 0; I < 8; ++I ) { ui32V[I] = m_ui32State[I]; }
		for ( size_t I = 0; I < 64; ++I ) {
			const uint32_t ui32S1 = Ror32( ui32V[4], 6 ) ^ Ror32( ui32V[4], 11 ) ^ Ror32( ui32V[4], 25 );
			const uint32_t ui32Ch = (ui32V[4] & ui32V[5]) ^ (~ui32V[4] & ui32V[6]);
			const uint32_t ui32T1 = ui32V[7] + ui32S1 + ui32Ch + s_ui32K[I] + ui32W[I];
			const uint32_t ui32S0 = Ror32( ui32V[0], 2 ) ^ Ror32( ui32V[0], 13 ) ^ Ror32( ui32V[0], 22 );
			const uint32_t ui32Maj = (ui32V[0] & ui32V[1]) ^ (ui32V[0] & ui32V[2]) ^ (ui32V[1] & ui32V[2]);
			const uint32_t ui32T2 = ui32S0 + ui32Maj;
			ui32V[7] = ui32V[6];
			ui32V[6] = ui32V[5];
			ui32V[5] = ui32V[4];
			ui32V[4] = ui32V[3] + ui32T1;
			ui32V[3] = ui32V[2];
			ui32V[2] = ui32V[1];
			ui32V[1] = ui32V[0];
			ui32V[0] = ui32T1 + ui32T2;
		}
		for ( size_t I = 0; I < 8; ++I ) { m_ui32State[I] += ui32V[I]; }
	}

}	// namespace mx
