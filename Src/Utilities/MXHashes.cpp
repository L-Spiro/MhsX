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

	/**
	 * Starts a new hash.
	 *
	 * \param _b384 True for SHA-384, false for SHA-512.
	 **/
	void CHashes::MX_SHA512::Reset( bool _b384 ) {
		static const uint64_t s_ui64Init512[8] = { 0x6A09E667F3BCC908ULL, 0xBB67AE8584CAA73BULL, 0x3C6EF372FE94F82BULL, 0xA54FF53A5F1D36F1ULL,
			0x510E527FADE682D1ULL, 0x9B05688C2B3E6C1FULL, 0x1F83D9ABFB41BD6BULL, 0x5BE0CD19137E2179ULL };
		static const uint64_t s_ui64Init384[8] = { 0xCBBB9D5DC1059ED8ULL, 0x629A292A367CD507ULL, 0x9159015A3070DD17ULL, 0x152FECD8F70E5939ULL,
			0x67332667FFC00B31ULL, 0x8EB44A8768581511ULL, 0xDB0C2E0D64F98FA7ULL, 0x47B5481DBEFA4FA4ULL };
		m_b384 = _b384;
		for ( size_t I = 0; I < 8; ++I ) { m_ui64State[I] = _b384 ? s_ui64Init384[I] : s_ui64Init512[I]; }
		m_ui64Bytes = 0;
		m_sBlockLen = 0;
	}

	/**
	 * Adds data to the hash.
	 *
	 * \param _pui8Data The data.
	 * \param _sSize The number of bytes to which _pui8Data points.
	 **/
	void CHashes::MX_SHA512::Update( const uint8_t * _pui8Data, size_t _sSize ) {
		if ( !_pui8Data ) { return; }
		m_ui64Bytes += _sSize;
		while ( _sSize ) {
			if ( m_sBlockLen == 0 && _sSize >= 128 ) {
				Transform( _pui8Data );
				_pui8Data += 128;
				_sSize -= 128;
				continue;
			}
			const size_t sCopy = (128 - m_sBlockLen) < _sSize ? (128 - m_sBlockLen) : _sSize;
			std::memcpy( m_ui8Block + m_sBlockLen, _pui8Data, sCopy );
			m_sBlockLen += sCopy;
			_pui8Data += sCopy;
			_sSize -= sCopy;
			if ( m_sBlockLen == 128 ) {
				Transform( m_ui8Block );
				m_sBlockLen = 0;
			}
		}
	}

	/**
	 * Finishes the hash.  Reset() must be called before the object is used again.
	 *
	 * \param _pui8Digest Receives the 64-byte (SHA-512) or 48-byte (SHA-384) digest.
	 **/
	void CHashes::MX_SHA512::Final( uint8_t * _pui8Digest ) {
		const uint64_t ui64Bits = m_ui64Bytes * 8;
		const uint64_t ui64High = m_ui64Bytes >> 61;
		m_ui8Block[m_sBlockLen++] = 0x80;
		if ( m_sBlockLen > 112 ) {
			std::memset( m_ui8Block + m_sBlockLen, 0, 128 - m_sBlockLen );
			Transform( m_ui8Block );
			m_sBlockLen = 0;
		}
		std::memset( m_ui8Block + m_sBlockLen, 0, 112 - m_sBlockLen );
		for ( size_t I = 0; I < 8; ++I ) {
			m_ui8Block[112+I] = uint8_t( ui64High >> (56 - I * 8) );
			m_ui8Block[120+I] = uint8_t( ui64Bits >> (56 - I * 8) );
		}
		Transform( m_ui8Block );
		m_sBlockLen = 0;
		const size_t sWords = m_b384 ? 6 : 8;
		for ( size_t I = 0; I < sWords; ++I ) {
			for ( size_t J = 0; J < 8; ++J ) { _pui8Digest[I*8+J] = uint8_t( m_ui64State[I] >> (56 - J * 8) ); }
		}
	}

	/**
	 * Hashes one 128-byte block.
	 *
	 * \param _pui8Block The block.
	 **/
	void CHashes::MX_SHA512::Transform( const uint8_t * _pui8Block ) {
		static const uint64_t s_ui64K[80] = {
			0x428A2F98D728AE22ULL, 0x7137449123EF65CDULL, 0xB5C0FBCFEC4D3B2FULL, 0xE9B5DBA58189DBBCULL, 0x3956C25BF348B538ULL, 0x59F111F1B605D019ULL, 0x923F82A4AF194F9BULL, 0xAB1C5ED5DA6D8118ULL,
			0xD807AA98A3030242ULL, 0x12835B0145706FBEULL, 0x243185BE4EE4B28CULL, 0x550C7DC3D5FFB4E2ULL, 0x72BE5D74F27B896FULL, 0x80DEB1FE3B1696B1ULL, 0x9BDC06A725C71235ULL, 0xC19BF174CF692694ULL,
			0xE49B69C19EF14AD2ULL, 0xEFBE4786384F25E3ULL, 0x0FC19DC68B8CD5B5ULL, 0x240CA1CC77AC9C65ULL, 0x2DE92C6F592B0275ULL, 0x4A7484AA6EA6E483ULL, 0x5CB0A9DCBD41FBD4ULL, 0x76F988DA831153B5ULL,
			0x983E5152EE66DFABULL, 0xA831C66D2DB43210ULL, 0xB00327C898FB213FULL, 0xBF597FC7BEEF0EE4ULL, 0xC6E00BF33DA88FC2ULL, 0xD5A79147930AA725ULL, 0x06CA6351E003826FULL, 0x142929670A0E6E70ULL,
			0x27B70A8546D22FFCULL, 0x2E1B21385C26C926ULL, 0x4D2C6DFC5AC42AEDULL, 0x53380D139D95B3DFULL, 0x650A73548BAF63DEULL, 0x766A0ABB3C77B2A8ULL, 0x81C2C92E47EDAEE6ULL, 0x92722C851482353BULL,
			0xA2BFE8A14CF10364ULL, 0xA81A664BBC423001ULL, 0xC24B8B70D0F89791ULL, 0xC76C51A30654BE30ULL, 0xD192E819D6EF5218ULL, 0xD69906245565A910ULL, 0xF40E35855771202AULL, 0x106AA07032BBD1B8ULL,
			0x19A4C116B8D2D0C8ULL, 0x1E376C085141AB53ULL, 0x2748774CDF8EEB99ULL, 0x34B0BCB5E19B48A8ULL, 0x391C0CB3C5C95A63ULL, 0x4ED8AA4AE3418ACBULL, 0x5B9CCA4F7763E373ULL, 0x682E6FF3D6B2B8A3ULL,
			0x748F82EE5DEFB2FCULL, 0x78A5636F43172F60ULL, 0x84C87814A1F0AB72ULL, 0x8CC702081A6439ECULL, 0x90BEFFFA23631E28ULL, 0xA4506CEBDE82BDE9ULL, 0xBEF9A3F7B2C67915ULL, 0xC67178F2E372532BULL,
			0xCA273ECEEA26619CULL, 0xD186B8C721C0C207ULL, 0xEADA7DD6CDE0EB1EULL, 0xF57D4F7FEE6ED178ULL, 0x06F067AA72176FBAULL, 0x0A637DC5A2C898A6ULL, 0x113F9804BEF90DAEULL, 0x1B710B35131C471BULL,
			0x28DB77F523047D84ULL, 0x32CAAB7B40C72493ULL, 0x3C9EBE0A15C9BEBCULL, 0x431D67C49C100D4CULL, 0x4CC5D4BECB3E42B6ULL, 0x597F299CFC657E2AULL, 0x5FCB6FAB3AD6FAECULL, 0x6C44198C4A475817ULL,
		};
		auto fRor = []( uint64_t _ui64V, uint32_t _ui32S ) { return (_ui64V >> _ui32S) | (_ui64V << (64 - _ui32S)); };
		uint64_t ui64W[80];
		for ( size_t I = 0; I < 16; ++I ) {
			uint64_t ui64V = 0;
			for ( size_t J = 0; J < 8; ++J ) { ui64V = (ui64V << 8) | _pui8Block[I*8+J]; }
			ui64W[I] = ui64V;
		}
		for ( size_t I = 16; I < 80; ++I ) {
			const uint64_t ui64S0 = fRor( ui64W[I-15], 1 ) ^ fRor( ui64W[I-15], 8 ) ^ (ui64W[I-15] >> 7);
			const uint64_t ui64S1 = fRor( ui64W[I-2], 19 ) ^ fRor( ui64W[I-2], 61 ) ^ (ui64W[I-2] >> 6);
			ui64W[I] = ui64W[I-16] + ui64S0 + ui64W[I-7] + ui64S1;
		}
		uint64_t ui64V[8];
		for ( size_t I = 0; I < 8; ++I ) { ui64V[I] = m_ui64State[I]; }
		for ( size_t I = 0; I < 80; ++I ) {
			const uint64_t ui64S1 = fRor( ui64V[4], 14 ) ^ fRor( ui64V[4], 18 ) ^ fRor( ui64V[4], 41 );
			const uint64_t ui64Ch = (ui64V[4] & ui64V[5]) ^ (~ui64V[4] & ui64V[6]);
			const uint64_t ui64T1 = ui64V[7] + ui64S1 + ui64Ch + s_ui64K[I] + ui64W[I];
			const uint64_t ui64S0 = fRor( ui64V[0], 28 ) ^ fRor( ui64V[0], 34 ) ^ fRor( ui64V[0], 39 );
			const uint64_t ui64Maj = (ui64V[0] & ui64V[1]) ^ (ui64V[0] & ui64V[2]) ^ (ui64V[1] & ui64V[2]);
			const uint64_t ui64T2 = ui64S0 + ui64Maj;
			ui64V[7] = ui64V[6];
			ui64V[6] = ui64V[5];
			ui64V[5] = ui64V[4];
			ui64V[4] = ui64V[3] + ui64T1;
			ui64V[3] = ui64V[2];
			ui64V[2] = ui64V[1];
			ui64V[1] = ui64V[0];
			ui64V[0] = ui64T1 + ui64T2;
		}
		for ( size_t I = 0; I < 8; ++I ) { m_ui64State[I] += ui64V[I]; }
	}

}	// namespace mx
