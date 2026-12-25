#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Class CPublicKey
	 * \brief Verifies RSA (PKCS #1 v1.5) and ECDSA (P-256, P-384, and P-521) signatures without the operating system's cryptographic providers, so that
	 *	signatures can be checked independently of the certificate stores and trust policies.
	 **/
	class CPublicKey {
	public :
		// == Enumerations.
		/** Results. */
		enum MX_RESULT : uint32_t {
			MX_R_VALID,													/**< The signature is valid. */
			MX_R_INVALID,												/**< The signature does not match. */
			MX_R_UNSUPPORTED,											/**< The key type or parameters are not supported. */
			MX_R_MALFORMED,												/**< The key or signature is malformed. */
		};

		/** Supported curves. */
		enum MX_CURVE : uint32_t {
			MX_EC_P256,													/**< NIST P-256 (prime256v1). */
			MX_EC_P384,													/**< NIST P-384 (secp384r1). */
			MX_EC_P521,													/**< NIST P-521 (secp521r1). */
			MX_EC_UNKNOWN,
		};


		// == Functions.
		/**
		 * Verifies an RSA PKCS #1 v1.5 signature.
		 *
		 * \param _pui8Modulus The big-endian modulus.
		 * \param _sModulus The size of the modulus.
		 * \param _pui8Exponent The big-endian public exponent.
		 * \param _sExponent The size of the exponent.
		 * \param _pui8Signature The big-endian signature.
		 * \param _sSignature The size of the signature.
		 * \param _vDigestInfo Receives the recovered DigestInfo (the DER after the padding) when the padding is valid.
		 * \return Returns MX_R_VALID if the padding is valid (the caller compares the DigestInfo), MX_R_INVALID if the padding is wrong, or another result.
		 **/
		static uint32_t													RecoverRsaPkcs1( const uint8_t * _pui8Modulus, size_t _sModulus, const uint8_t * _pui8Exponent, size_t _sExponent,
																			const uint8_t * _pui8Signature, size_t _sSignature, std::vector<uint8_t> &_vDigestInfo );

		/**
		 * Verifies an ECDSA signature.
		 *
		 * \param _ui32Curve The curve (MX_CURVE).
		 * \param _pui8Point The public point (uncompressed 04 || X || Y, or compressed 02/03 || X).
		 * \param _sPoint The size of the point.
		 * \param _pui8R The big-endian r value.
		 * \param _sR The size of r.
		 * \param _pui8S The big-endian s value.
		 * \param _sS The size of s.
		 * \param _pui8Hash The message hash.
		 * \param _sHash The size of the hash.
		 * \return Returns the result (MX_RESULT).
		 **/
		static uint32_t													VerifyEcdsa( uint32_t _ui32Curve, const uint8_t * _pui8Point, size_t _sPoint, const uint8_t * _pui8R, size_t _sR,
																			const uint8_t * _pui8S, size_t _sS, const uint8_t * _pui8Hash, size_t _sHash );

		/**
		 * Gets the number of significant bits in a big-endian integer.
		 *
		 * \param _pui8Value The value.
		 * \param _sSize The size of the value.
		 * \return Returns the bit length.
		 **/
		static uint32_t													BitLength( const uint8_t * _pui8Value, size_t _sSize );

		/**
		 * Gets the size of a curve's coordinates.
		 *
		 * \param _ui32Curve The curve (MX_CURVE).
		 * \return Returns the size in bits, or 0.
		 **/
		static uint32_t													CurveBits( uint32_t _ui32Curve );
	};

}	// namespace mx
