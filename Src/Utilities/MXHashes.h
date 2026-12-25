#pragma once

#include <cstddef>
#include <cstdint>

namespace mx {

	/**
	 * Streaming MD5, SHA-1, and SHA-256 hashes.  Data is fed in any number of pieces with Update(), then Final() gives the digest.
	 *	The three hashes can be run side by side over the same data with CHashes::MX_ALL.
	 **/
	class CHashes {
	public :
		// == Types.
		/** An MD5 hash in progress. */
		class MX_MD5 {
		public :
			MX_MD5() { Reset(); }


			// == Functions.
			/**
			 * Starts a new hash.
			 **/
			void													Reset();

			/**
			 * Adds data to the hash.
			 *
			 * \param _pui8Data The data.
			 * \param _sSize The number of bytes to which _pui8Data points.
			 **/
			void													Update( const uint8_t * _pui8Data, size_t _sSize );

			/**
			 * Finishes the hash.  Reset() must be called before the object is used again.
			 *
			 * \param _pui8Digest Receives the 16-byte digest.
			 **/
			void													Final( uint8_t _pui8Digest[16] );


		protected :
			// == Members.
			uint32_t												m_ui32State[4];								/**< The hash state. */
			uint64_t												m_ui64Bits;									/**< The number of bits hashed so far. */
			uint8_t													m_ui8Block[64];								/**< The partial block. */
			size_t													m_sBlockLen;								/**< The number of bytes in m_ui8Block. */


			// == Functions.
			/**
			 * Hashes one 64-byte block.
			 *
			 * \param _pui8Block The block.
			 **/
			void													Transform( const uint8_t * _pui8Block );
		};

		/** A SHA-1 hash in progress. */
		class MX_SHA1 {
		public :
			MX_SHA1() { Reset(); }


			// == Functions.
			/**
			 * Starts a new hash.
			 **/
			void													Reset();

			/**
			 * Adds data to the hash.
			 *
			 * \param _pui8Data The data.
			 * \param _sSize The number of bytes to which _pui8Data points.
			 **/
			void													Update( const uint8_t * _pui8Data, size_t _sSize );

			/**
			 * Finishes the hash.  Reset() must be called before the object is used again.
			 *
			 * \param _pui8Digest Receives the 20-byte digest.
			 **/
			void													Final( uint8_t _pui8Digest[20] );


		protected :
			// == Members.
			uint32_t												m_ui32State[5];								/**< The hash state. */
			uint64_t												m_ui64Bits;									/**< The number of bits hashed so far. */
			uint8_t													m_ui8Block[64];								/**< The partial block. */
			size_t													m_sBlockLen;								/**< The number of bytes in m_ui8Block. */


			// == Functions.
			/**
			 * Hashes one 64-byte block.
			 *
			 * \param _pui8Block The block.
			 **/
			void													Transform( const uint8_t * _pui8Block );
		};

		/** A SHA-256 hash in progress. */
		class MX_SHA256 {
		public :
			MX_SHA256() { Reset(); }


			// == Functions.
			/**
			 * Starts a new hash.
			 **/
			void													Reset();

			/**
			 * Adds data to the hash.
			 *
			 * \param _pui8Data The data.
			 * \param _sSize The number of bytes to which _pui8Data points.
			 **/
			void													Update( const uint8_t * _pui8Data, size_t _sSize );

			/**
			 * Finishes the hash.  Reset() must be called before the object is used again.
			 *
			 * \param _pui8Digest Receives the 32-byte digest.
			 **/
			void													Final( uint8_t _pui8Digest[32] );


		protected :
			// == Members.
			uint32_t												m_ui32State[8];								/**< The hash state. */
			uint64_t												m_ui64Bits;									/**< The number of bits hashed so far. */
			uint8_t													m_ui8Block[64];								/**< The partial block. */
			size_t													m_sBlockLen;								/**< The number of bytes in m_ui8Block. */


			// == Functions.
			/**
			 * Hashes one 64-byte block.
			 *
			 * \param _pui8Block The block.
			 **/
			void													Transform( const uint8_t * _pui8Block );
		};

		/** MD5, SHA-1, and SHA-256 run side by side. */
		class MX_SHA512 {
		public :
			MX_SHA512( bool _b384 = false ) { Reset( _b384 ); }


			// == Functions.
			/**
			 * Starts a new hash.
			 *
			 * \param _b384 True for SHA-384, false for SHA-512.
			 **/
			void													Reset( bool _b384 = false );

			/**
			 * Adds data to the hash.
			 *
			 * \param _pui8Data The data.
			 * \param _sSize The number of bytes to which _pui8Data points.
			 **/
			void													Update( const uint8_t * _pui8Data, size_t _sSize );

			/**
			 * Finishes the hash.  Reset() must be called before the object is used again.
			 *
			 * \param _pui8Digest Receives the 64-byte (SHA-512) or 48-byte (SHA-384) digest.
			 **/
			void													Final( uint8_t * _pui8Digest );

			/**
			 * Gets the size of the digest.
			 *
			 * \return Returns 48 for SHA-384 or 64 for SHA-512.
			 **/
			size_t													DigestSize() const { return m_b384 ? 48 : 64; }


		protected :
			// == Members.
			uint64_t												m_ui64State[8];								/**< The hash state. */
			uint64_t												m_ui64Bytes;								/**< The number of bytes hashed so far. */
			uint8_t													m_ui8Block[128];							/**< The partial block. */
			size_t													m_sBlockLen;								/**< The number of bytes in m_ui8Block. */
			bool													m_b384;										/**< True for SHA-384. */


			// == Functions.
			/**
			 * Hashes one 128-byte block.
			 *
			 * \param _pui8Block The block.
			 **/
			void													Transform( const uint8_t * _pui8Block );
		};

		struct MX_ALL {
			MX_MD5													mMd5;										/**< The MD5 hash. */
			MX_SHA1													sSha1;										/**< The SHA-1 hash. */
			MX_SHA256												sSha256;									/**< The SHA-256 hash. */


			// == Functions.
			/**
			 * Starts new hashes.
			 **/
			void													Reset() {
				mMd5.Reset();
				sSha1.Reset();
				sSha256.Reset();
			}

			/**
			 * Adds data to all of the hashes.
			 *
			 * \param _pui8Data The data.
			 * \param _sSize The number of bytes to which _pui8Data points.
			 **/
			void													Update( const uint8_t * _pui8Data, size_t _sSize ) {
				mMd5.Update( _pui8Data, _sSize );
				sSha1.Update( _pui8Data, _sSize );
				sSha256.Update( _pui8Data, _sSize );
			}
		};
	};

}	// namespace mx
