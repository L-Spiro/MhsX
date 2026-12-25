#include "MXPublicKey.h"

#include <algorithm>

namespace mx {

	namespace {

		const uint32_t g_ui32P256P[8] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000000, 0x00000000, 0x00000000, 0x00000001, 0xFFFFFFFF };
		const uint32_t g_ui32P256B[8] = { 0x27D2604B, 0x3BCE3C3E, 0xCC53B0F6, 0x651D06B0, 0x769886BC, 0xB3EBBD55, 0xAA3A93E7, 0x5AC635D8 };
		const uint32_t g_ui32P256N[8] = { 0xFC632551, 0xF3B9CAC2, 0xA7179E84, 0xBCE6FAAD, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF };
		const uint32_t g_ui32P256GX[8] = { 0xD898C296, 0xF4A13945, 0x2DEB33A0, 0x77037D81, 0x63A440F2, 0xF8BCE6E5, 0xE12C4247, 0x6B17D1F2 };
		const uint32_t g_ui32P256GY[8] = { 0x37BF51F5, 0xCBB64068, 0x6B315ECE, 0x2BCE3357, 0x7C0F9E16, 0x8EE7EB4A, 0xFE1A7F9B, 0x4FE342E2 };
		const uint32_t g_ui32P384P[12] = { 0xFFFFFFFF, 0x00000000, 0x00000000, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
		const uint32_t g_ui32P384B[12] = { 0xD3EC2AEF, 0x2A85C8ED, 0x8A2ED19D, 0xC656398D, 0x5013875A, 0x0314088F, 0xFE814112, 0x181D9C6E, 0xE3F82D19, 0x988E056B, 0xE23EE7E4, 0xB3312FA7 };
		const uint32_t g_ui32P384N[12] = { 0xCCC52973, 0xECEC196A, 0x48B0A77A, 0x581A0DB2, 0xF4372DDF, 0xC7634D81, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
		const uint32_t g_ui32P384GX[12] = { 0x72760AB7, 0x3A545E38, 0xBF55296C, 0x5502F25D, 0x82542A38, 0x59F741E0, 0x8BA79B98, 0x6E1D3B62, 0xF320AD74, 0x8EB1C71E, 0xBE8B0537, 0xAA87CA22 };
		const uint32_t g_ui32P384GY[12] = { 0x90EA0E5F, 0x7A431D7C, 0x1D7E819D, 0x0A60B1CE, 0xB5F0B8C0, 0xE9DA3113, 0x289A147C, 0xF8F41DBD, 0x9292DC29, 0x5D9E98BF, 0x96262C6F, 0x3617DE4A };
		const uint32_t g_ui32P521P[17] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x000001FF };
		const uint32_t g_ui32P521B[17] = { 0x6B503F00, 0xEF451FD4, 0x3D2C34F1, 0x3573DF88, 0x3BB1BF07, 0x1652C0BD, 0xEC7E937B, 0x56193951, 0x8EF109E1, 0xB8B48991, 0x99B315F3, 0xA2DA725B, 0xB68540EE, 0x929A21A0, 0x8E1C9A1F, 0x953EB961, 0x00000051 };
		const uint32_t g_ui32P521N[17] = { 0x91386409, 0xBB6FB71E, 0x899C47AE, 0x3BB5C9B8, 0xF709A5D0, 0x7FCC0148, 0xBF2F966B, 0x51868783, 0xFFFFFFFA, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x000001FF };
		const uint32_t g_ui32P521GX[17] = { 0xC2E5BD66, 0xF97E7E31, 0x856A429B, 0x3348B3C1, 0xA2FFA8DE, 0xFE1DC127, 0xEFE75928, 0xA14B5E77, 0x6B4D3DBA, 0xF828AF60, 0x053FB521, 0x9C648139, 0x2395B442, 0x9E3ECB66, 0x0404E9CD, 0x858E06B7, 0x000000C6 };
		const uint32_t g_ui32P521GY[17] = { 0x9FD16650, 0x88BE9476, 0xA272C240, 0x353C7086, 0x3FAD0761, 0xC550B901, 0x5EF42640, 0x97EE7299, 0x273E662C, 0x17AFBD17, 0x579B4468, 0x98F54449, 0x2C7D1BD9, 0x5C8A5FB4, 0x9A3BC004, 0x39296A78, 0x00000118 };

		typedef std::vector<uint32_t>									MX_LIMBS;

		MX_LIMBS														FromBytes( const uint8_t * _pui8Data, size_t _sSize, size_t _sLimbs ) {
			MX_LIMBS lRet( _sLimbs, 0 );
			for ( size_t I = 0; I < _sSize; ++I ) {
				const size_t sBit = (_sSize - 1 - I) * 8;
				if ( sBit / 32 < _sLimbs ) { lRet[sBit/32] |= uint32_t( _pui8Data[I] ) << (sBit % 32); }
			}
			return lRet;
		}

		size_t															SignificantBytes( const uint8_t * _pui8Data, size_t _sSize ) {
			size_t sStart = 0;
			while ( sStart < _sSize && _pui8Data[sStart] == 0 ) { ++sStart; }
			return _sSize - sStart;
		}

		int																Compare( const uint32_t * _pui32A, const uint32_t * _pui32B, size_t _sN ) {
			for ( size_t I = _sN; I-- > 0; ) {
				if ( _pui32A[I] != _pui32B[I] ) { return _pui32A[I] < _pui32B[I] ? -1 : 1; }
			}
			return 0;
		}

		bool															IsZero( const MX_LIMBS &_lA ) {
			for ( uint32_t ui32L : _lA ) {
				if ( ui32L ) { return false; }
			}
			return true;
		}

		uint32_t														SubInPlace( uint32_t * _pui32A, const uint32_t * _pui32B, size_t _sN ) {
			uint64_t ui64Borrow = 0;
			for ( size_t I = 0; I < _sN; ++I ) {
				const uint64_t ui64D = uint64_t( _pui32A[I] ) - _pui32B[I] - ui64Borrow;
				_pui32A[I] = uint32_t( ui64D );
				ui64Borrow = (ui64D >> 63) & 1;
			}
			return uint32_t( ui64Borrow );
		}

		uint32_t														AddInPlace( uint32_t * _pui32A, const uint32_t * _pui32B, size_t _sN ) {
			uint64_t ui64Carry = 0;
			for ( size_t I = 0; I < _sN; ++I ) {
				const uint64_t ui64S = uint64_t( _pui32A[I] ) + _pui32B[I] + ui64Carry;
				_pui32A[I] = uint32_t( ui64S );
				ui64Carry = ui64S >> 32;
			}
			return uint32_t( ui64Carry );
		}

		struct MX_MONT {
			size_t														sN = 0;
			MX_LIMBS													lMod;
			uint32_t													ui32Inv = 0;
			MX_LIMBS													lR2;
			MX_LIMBS													lOne;

			bool														Init( const MX_LIMBS &_lMod ) {
				lMod = _lMod;
				while ( lMod.size() > 1 && lMod.back() == 0 ) { lMod.pop_back(); }
				sN = lMod.size();
				if ( !sN || !(lMod[0] & 1) || (sN == 1 && lMod[0] < 3) ) { return false; }
				uint32_t ui32X = 1;
				for ( int I = 0; I < 5; ++I ) { ui32X *= 2 - lMod[0] * ui32X; }
				ui32Inv = uint32_t( 0 - ui32X );
				MX_LIMBS lR( sN, 0 );
				lR[0] = 1;
				for ( size_t I = 0; I < sN * 64; ++I ) {
					uint32_t ui32Carry = 0;
					for ( size_t J = 0; J < sN; ++J ) {
						const uint32_t ui32Next = lR[J] >> 31;
						lR[J] = (lR[J] << 1) | ui32Carry;
						ui32Carry = ui32Next;
					}
					if ( ui32Carry || Compare( lR.data(), lMod.data(), sN ) >= 0 ) { SubInPlace( lR.data(), lMod.data(), sN ); }
					if ( I + 1 == sN * 32 ) { lOne = lR; }
				}
				lR2 = lR;
				return true;
			}

			void														Mul( const uint32_t * _pui32A, const uint32_t * _pui32B, uint32_t * _pui32Out ) const {
				std::vector<uint32_t> vT( sN + 2, 0 );
				for ( size_t I = 0; I < sN; ++I ) {
					uint64_t ui64C = 0;
					for ( size_t J = 0; J < sN; ++J ) {
						const uint64_t ui64V = uint64_t( vT[J] ) + uint64_t( _pui32A[J] ) * _pui32B[I] + ui64C;
						vT[J] = uint32_t( ui64V );
						ui64C = ui64V >> 32;
					}
					uint64_t ui64V = uint64_t( vT[sN] ) + ui64C;
					vT[sN] = uint32_t( ui64V );
					vT[sN+1] = uint32_t( ui64V >> 32 );
					const uint32_t ui32M = vT[0] * ui32Inv;
					ui64C = (uint64_t( vT[0] ) + uint64_t( ui32M ) * lMod[0]) >> 32;
					for ( size_t J = 1; J < sN; ++J ) {
						ui64V = uint64_t( vT[J] ) + uint64_t( ui32M ) * lMod[J] + ui64C;
						vT[J-1] = uint32_t( ui64V );
						ui64C = ui64V >> 32;
					}
					ui64V = uint64_t( vT[sN] ) + ui64C;
					vT[sN-1] = uint32_t( ui64V );
					vT[sN] = vT[sN+1] + uint32_t( ui64V >> 32 );
				}
				if ( vT[sN] || Compare( vT.data(), lMod.data(), sN ) >= 0 ) { SubInPlace( vT.data(), lMod.data(), sN ); }
				std::copy( vT.begin(), vT.begin() + sN, _pui32Out );
			}

			MX_LIMBS													Mul( const MX_LIMBS &_lA, const MX_LIMBS &_lB ) const {
				MX_LIMBS lRet( sN );
				Mul( _lA.data(), _lB.data(), lRet.data() );
				return lRet;
			}

			MX_LIMBS													To( const MX_LIMBS &_lA ) const { return Mul( _lA, lR2 ); }

			MX_LIMBS													From( const MX_LIMBS &_lA ) const {
				MX_LIMBS lUnit( sN, 0 );
				lUnit[0] = 1;
				return Mul( _lA, lUnit );
			}

			MX_LIMBS													Add( const MX_LIMBS &_lA, const MX_LIMBS &_lB ) const {
				MX_LIMBS lRet = _lA;
				const uint32_t ui32Carry = AddInPlace( lRet.data(), _lB.data(), sN );
				if ( ui32Carry || Compare( lRet.data(), lMod.data(), sN ) >= 0 ) { SubInPlace( lRet.data(), lMod.data(), sN ); }
				return lRet;
			}

			MX_LIMBS													Sub( const MX_LIMBS &_lA, const MX_LIMBS &_lB ) const {
				MX_LIMBS lRet = _lA;
				if ( SubInPlace( lRet.data(), _lB.data(), sN ) ) { AddInPlace( lRet.data(), lMod.data(), sN ); }
				return lRet;
			}

			MX_LIMBS													Pow( const MX_LIMBS &_lBaseMont, const MX_LIMBS &_lExp ) const {
				MX_LIMBS lRet = lOne;
				bool bStarted = false;
				for ( size_t I = _lExp.size() * 32; I-- > 0; ) {
					if ( bStarted ) { lRet = Mul( lRet, lRet ); }
					if ( (_lExp[I/32] >> (I % 32)) & 1 ) {
						lRet = bStarted ? Mul( lRet, _lBaseMont ) : _lBaseMont;
						bStarted = true;
					}
				}
				return lRet;
			}
		};

		struct MX_CURVE_DEF {
			size_t														sLimbs;
			uint32_t													ui32Bits;
			const uint32_t *											pui32P;
			const uint32_t *											pui32B;
			const uint32_t *											pui32N;
			const uint32_t *											pui32Gx;
			const uint32_t *											pui32Gy;
		};

		bool															Curve( uint32_t _ui32Curve, MX_CURVE_DEF &_cdDef ) {
			switch ( _ui32Curve ) {
				case CPublicKey::MX_EC_P256 : { _cdDef = { 8, 256, g_ui32P256P, g_ui32P256B, g_ui32P256N, g_ui32P256GX, g_ui32P256GY }; return true; }
				case CPublicKey::MX_EC_P384 : { _cdDef = { 12, 384, g_ui32P384P, g_ui32P384B, g_ui32P384N, g_ui32P384GX, g_ui32P384GY }; return true; }
				case CPublicKey::MX_EC_P521 : { _cdDef = { 17, 521, g_ui32P521P, g_ui32P521B, g_ui32P521N, g_ui32P521GX, g_ui32P521GY }; return true; }
				default : { return false; }
			}
		}

		struct MX_POINT {
			MX_LIMBS													lX;
			MX_LIMBS													lY;
			MX_LIMBS													lZ;
			bool														bInfinity = true;
		};

		struct MX_EC {
			MX_MONT														mP;
			MX_LIMBS													lThree;

			MX_POINT													Double( const MX_POINT &_pA ) const {
				if ( _pA.bInfinity || IsZero( _pA.lY ) ) { return MX_POINT(); }
				const MX_LIMBS lDelta = mP.Mul( _pA.lZ, _pA.lZ );
				const MX_LIMBS lGamma = mP.Mul( _pA.lY, _pA.lY );
				const MX_LIMBS lBeta = mP.Mul( _pA.lX, lGamma );
				const MX_LIMBS lAlpha = mP.Mul( lThree, mP.Mul( mP.Sub( _pA.lX, lDelta ), mP.Add( _pA.lX, lDelta ) ) );
				MX_POINT pRet;
				pRet.bInfinity = false;
				const MX_LIMBS lBeta2 = mP.Add( lBeta, lBeta );
				const MX_LIMBS lBeta4 = mP.Add( lBeta2, lBeta2 );
				const MX_LIMBS lBeta8 = mP.Add( lBeta4, lBeta4 );
				pRet.lX = mP.Sub( mP.Mul( lAlpha, lAlpha ), lBeta8 );
				const MX_LIMBS lYZ = mP.Add( _pA.lY, _pA.lZ );
				pRet.lZ = mP.Sub( mP.Sub( mP.Mul( lYZ, lYZ ), lGamma ), lDelta );
				const MX_LIMBS lGamma2 = mP.Mul( lGamma, lGamma );
				MX_LIMBS lG8 = mP.Add( lGamma2, lGamma2 );
				lG8 = mP.Add( lG8, lG8 );
				lG8 = mP.Add( lG8, lG8 );
				pRet.lY = mP.Sub( mP.Mul( lAlpha, mP.Sub( lBeta4, pRet.lX ) ), lG8 );
				return pRet;
			}

			MX_POINT													Add( const MX_POINT &_pA, const MX_POINT &_pB ) const {
				if ( _pA.bInfinity ) { return _pB; }
				if ( _pB.bInfinity ) { return _pA; }
				const MX_LIMBS lZ1Z1 = mP.Mul( _pA.lZ, _pA.lZ );
				const MX_LIMBS lZ2Z2 = mP.Mul( _pB.lZ, _pB.lZ );
				const MX_LIMBS lU1 = mP.Mul( _pA.lX, lZ2Z2 );
				const MX_LIMBS lU2 = mP.Mul( _pB.lX, lZ1Z1 );
				const MX_LIMBS lS1 = mP.Mul( _pA.lY, mP.Mul( _pB.lZ, lZ2Z2 ) );
				const MX_LIMBS lS2 = mP.Mul( _pB.lY, mP.Mul( _pA.lZ, lZ1Z1 ) );
				const MX_LIMBS lH = mP.Sub( lU2, lU1 );
				const MX_LIMBS lSd = mP.Sub( lS2, lS1 );
				if ( IsZero( lH ) ) {
					if ( IsZero( lSd ) ) { return Double( _pA ); }
					return MX_POINT();
				}
				const MX_LIMBS lH2 = mP.Add( lH, lH );
				const MX_LIMBS lI = mP.Mul( lH2, lH2 );
				const MX_LIMBS lJ = mP.Mul( lH, lI );
				const MX_LIMBS lR = mP.Add( lSd, lSd );
				const MX_LIMBS lV = mP.Mul( lU1, lI );
				MX_POINT pRet;
				pRet.bInfinity = false;
				pRet.lX = mP.Sub( mP.Sub( mP.Mul( lR, lR ), lJ ), mP.Add( lV, lV ) );
				const MX_LIMBS lS1J = mP.Mul( lS1, lJ );
				pRet.lY = mP.Sub( mP.Mul( lR, mP.Sub( lV, pRet.lX ) ), mP.Add( lS1J, lS1J ) );
				const MX_LIMBS lZs = mP.Add( _pA.lZ, _pB.lZ );
				pRet.lZ = mP.Mul( mP.Sub( mP.Sub( mP.Mul( lZs, lZs ), lZ1Z1 ), lZ2Z2 ), lH );
				return pRet;
			}
		};

		bool															Bit( const MX_LIMBS &_lV, size_t _sBit ) { return _sBit / 32 < _lV.size() && ((_lV[_sBit/32] >> (_sBit % 32)) & 1); }

		MX_LIMBS														MinusSmall( const MX_LIMBS &_lV, uint32_t _ui32Small ) {
			MX_LIMBS lRet = _lV;
			MX_LIMBS lSmall( lRet.size(), 0 );
			lSmall[0] = _ui32Small;
			SubInPlace( lRet.data(), lSmall.data(), lRet.size() );
			return lRet;
		}

	}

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
	uint32_t CPublicKey::RecoverRsaPkcs1( const uint8_t * _pui8Modulus, size_t _sModulus, const uint8_t * _pui8Exponent, size_t _sExponent,
		const uint8_t * _pui8Signature, size_t _sSignature, std::vector<uint8_t> &_vDigestInfo ) {
		_vDigestInfo.clear();
		if ( !_pui8Modulus || !_pui8Exponent || !_pui8Signature ) { return MX_R_MALFORMED; }
		const size_t sModBytes = SignificantBytes( _pui8Modulus, _sModulus );
		const size_t sExpBytes = SignificantBytes( _pui8Exponent, _sExponent );
		if ( sModBytes < 64 || sModBytes > 2048 || !sExpBytes || sExpBytes > sModBytes ) { return sModBytes > 2048 ? MX_R_UNSUPPORTED : MX_R_MALFORMED; }
		const uint8_t * pui8Mod = _pui8Modulus + (_sModulus - sModBytes);
		if ( !(pui8Mod[sModBytes-1] & 1) ) { return MX_R_MALFORMED; }
		const size_t sSigBytes = SignificantBytes( _pui8Signature, _sSignature );
		if ( sSigBytes > sModBytes ) { return MX_R_INVALID; }
		const size_t sLimbs = (sModBytes + 3) / 4;
		MX_MONT mMont;
		if ( !mMont.Init( FromBytes( pui8Mod, sModBytes, sLimbs ) ) ) { return MX_R_MALFORMED; }
		const MX_LIMBS lSig = FromBytes( _pui8Signature + (_sSignature - sSigBytes), sSigBytes, sLimbs );
		if ( Compare( lSig.data(), mMont.lMod.data(), sLimbs ) >= 0 ) { return MX_R_INVALID; }
		const MX_LIMBS lExp = FromBytes( _pui8Exponent + (_sExponent - sExpBytes), sExpBytes, (sExpBytes + 3) / 4 );
		const MX_LIMBS lRes = mMont.From( mMont.Pow( mMont.To( lSig ), lExp ) );
		std::vector<uint8_t> vEm( sModBytes, 0 );
		for ( size_t I = 0; I < sModBytes; ++I ) {
			const size_t sBit = (sModBytes - 1 - I) * 8;
			vEm[I] = uint8_t( lRes[sBit/32] >> (sBit % 32) );
		}
		if ( vEm.size() < 11 || vEm[0] != 0x00 || vEm[1] != 0x01 ) { return MX_R_INVALID; }
		size_t sPos = 2;
		while ( sPos < vEm.size() && vEm[sPos] == 0xFF ) { ++sPos; }
		if ( sPos - 2 < 8 || sPos >= vEm.size() || vEm[sPos] != 0x00 ) { return MX_R_INVALID; }
		_vDigestInfo.assign( vEm.begin() + sPos + 1, vEm.end() );
		return MX_R_VALID;
	}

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
	uint32_t CPublicKey::VerifyEcdsa( uint32_t _ui32Curve, const uint8_t * _pui8Point, size_t _sPoint, const uint8_t * _pui8R, size_t _sR,
		const uint8_t * _pui8S, size_t _sS, const uint8_t * _pui8Hash, size_t _sHash ) {
		MX_CURVE_DEF cdDef;
		if ( !Curve( _ui32Curve, cdDef ) ) { return MX_R_UNSUPPORTED; }
		if ( !_pui8Point || !_pui8R || !_pui8S || !_pui8Hash ) { return MX_R_MALFORMED; }
		const size_t sCoord = (cdDef.ui32Bits + 7) / 8;
		const size_t sL = cdDef.sLimbs;
		const MX_LIMBS lP( cdDef.pui32P, cdDef.pui32P + sL );
		const MX_LIMBS lN( cdDef.pui32N, cdDef.pui32N + sL );
		MX_EC ecCurve;
		MX_MONT mN;
		if ( !ecCurve.mP.Init( lP ) || !mN.Init( lN ) || ecCurve.mP.sN != sL || mN.sN != sL ) { return MX_R_UNSUPPORTED; }
		{
			MX_LIMBS lThree( sL, 0 );
			lThree[0] = 3;
			ecCurve.lThree = ecCurve.mP.To( lThree );
		}
		const size_t sRb = SignificantBytes( _pui8R, _sR ), sSb = SignificantBytes( _pui8S, _sS );
		if ( !sRb || !sSb || sRb > sCoord || sSb > sCoord ) { return MX_R_INVALID; }
		const MX_LIMBS lR = FromBytes( _pui8R + (_sR - sRb), sRb, sL );
		const MX_LIMBS lS = FromBytes( _pui8S + (_sS - sSb), sSb, sL );
		if ( Compare( lR.data(), lN.data(), sL ) >= 0 || Compare( lS.data(), lN.data(), sL ) >= 0 ) { return MX_R_INVALID; }

		MX_LIMBS lQx, lQy;
		const MX_LIMBS lB = ecCurve.mP.To( MX_LIMBS( cdDef.pui32B, cdDef.pui32B + sL ) );
		if ( _sPoint == 1 + sCoord * 2 && _pui8Point[0] == 0x04 ) {
			lQx = FromBytes( _pui8Point + 1, sCoord, sL );
			lQy = FromBytes( _pui8Point + 1 + sCoord, sCoord, sL );
			if ( Compare( lQx.data(), lP.data(), sL ) >= 0 || Compare( lQy.data(), lP.data(), sL ) >= 0 ) { return MX_R_MALFORMED; }
			lQx = ecCurve.mP.To( lQx );
			lQy = ecCurve.mP.To( lQy );
		}
		else if ( _sPoint == 1 + sCoord && (_pui8Point[0] == 0x02 || _pui8Point[0] == 0x03) ) {
			lQx = FromBytes( _pui8Point + 1, sCoord, sL );
			if ( Compare( lQx.data(), lP.data(), sL ) >= 0 ) { return MX_R_MALFORMED; }
			lQx = ecCurve.mP.To( lQx );
			const MX_LIMBS lRhs = ecCurve.mP.Add( ecCurve.mP.Sub( ecCurve.mP.Mul( ecCurve.mP.Mul( lQx, lQx ), lQx ), ecCurve.mP.Mul( ecCurve.lThree, lQx ) ), lB );
			MX_LIMBS lExp = lP;
			MX_LIMBS lOneL( sL, 0 );
			lOneL[0] = 1;
			AddInPlace( lExp.data(), lOneL.data(), sL );
			for ( size_t I = 0; I < 2; ++I ) {
				for ( size_t J = 0; J < sL; ++J ) { lExp[J] = (lExp[J] >> 1) | (J + 1 < sL ? (lExp[J+1] << 31) : 0); }
			}
			lQy = ecCurve.mP.Pow( lRhs, lExp );
			if ( Compare( ecCurve.mP.Mul( lQy, lQy ).data(), lRhs.data(), sL ) != 0 ) { return MX_R_MALFORMED; }
			const MX_LIMBS lYNorm = ecCurve.mP.From( lQy );
			if ( (lYNorm[0] & 1) != uint32_t( _pui8Point[0] & 1 ) ) { lQy = ecCurve.mP.Sub( MX_LIMBS( sL, 0 ), lQy ); }
		}
		else { return MX_R_MALFORMED; }
		{
			const MX_LIMBS lLhs = ecCurve.mP.Mul( lQy, lQy );
			const MX_LIMBS lRhs = ecCurve.mP.Add( ecCurve.mP.Sub( ecCurve.mP.Mul( ecCurve.mP.Mul( lQx, lQx ), lQx ), ecCurve.mP.Mul( ecCurve.lThree, lQx ) ), lB );
			if ( Compare( lLhs.data(), lRhs.data(), sL ) != 0 ) { return MX_R_MALFORMED; }
		}

		MX_LIMBS lE( sL, 0 );
		{
			const uint32_t ui32NBits = cdDef.ui32Bits;
			const size_t sHashBits = _sHash * 8;
			const size_t sUseBytes = std::min<size_t>( _sHash, (ui32NBits + 7) / 8 );
			lE = FromBytes( _pui8Hash, sUseBytes, sL );
			if ( sHashBits > ui32NBits && sUseBytes * 8 > ui32NBits ) {
				const uint32_t ui32Shift = uint32_t( sUseBytes * 8 - ui32NBits );
				for ( size_t J = 0; J < sL; ++J ) { lE[J] = (lE[J] >> ui32Shift) | (J + 1 < sL ? (lE[J+1] << (32 - ui32Shift)) : 0); }
			}
			if ( Compare( lE.data(), lN.data(), sL ) >= 0 ) { SubInPlace( lE.data(), lN.data(), sL ); }
		}
		const MX_LIMBS lW = mN.Pow( mN.To( lS ), MinusSmall( lN, 2 ) );
		const MX_LIMBS lU1 = mN.From( mN.Mul( mN.To( lE ), lW ) );
		const MX_LIMBS lU2 = mN.From( mN.Mul( mN.To( lR ), lW ) );

		MX_POINT pG, pQ;
		pG.bInfinity = pQ.bInfinity = false;
		pG.lX = ecCurve.mP.To( MX_LIMBS( cdDef.pui32Gx, cdDef.pui32Gx + sL ) );
		pG.lY = ecCurve.mP.To( MX_LIMBS( cdDef.pui32Gy, cdDef.pui32Gy + sL ) );
		pG.lZ = ecCurve.mP.lOne;
		pQ.lX = lQx;
		pQ.lY = lQy;
		pQ.lZ = ecCurve.mP.lOne;
		const MX_POINT pGQ = ecCurve.Add( pG, pQ );
		MX_POINT pAcc;
		for ( size_t I = sL * 32; I-- > 0; ) {
			pAcc = ecCurve.Double( pAcc );
			const bool b1 = Bit( lU1, I ), b2 = Bit( lU2, I );
			if ( b1 && b2 ) { pAcc = ecCurve.Add( pAcc, pGQ ); }
			else if ( b1 ) { pAcc = ecCurve.Add( pAcc, pG ); }
			else if ( b2 ) { pAcc = ecCurve.Add( pAcc, pQ ); }
		}
		if ( pAcc.bInfinity ) { return MX_R_INVALID; }
		const MX_LIMBS lZInv = ecCurve.mP.Pow( pAcc.lZ, MinusSmall( lP, 2 ) );
		MX_LIMBS lX = ecCurve.mP.From( ecCurve.mP.Mul( pAcc.lX, ecCurve.mP.Mul( lZInv, lZInv ) ) );
		while ( Compare( lX.data(), lN.data(), sL ) >= 0 ) { SubInPlace( lX.data(), lN.data(), sL ); }
		return Compare( lX.data(), lR.data(), sL ) == 0 ? MX_R_VALID : MX_R_INVALID;
	}

	/**
	 * Gets the number of significant bits in a big-endian integer.
	 *
	 * \param _pui8Value The value.
	 * \param _sSize The size of the value.
	 * \return Returns the bit length.
	 **/
	uint32_t CPublicKey::BitLength( const uint8_t * _pui8Value, size_t _sSize ) {
		if ( !_pui8Value ) { return 0; }
		size_t sStart = 0;
		while ( sStart < _sSize && _pui8Value[sStart] == 0 ) { ++sStart; }
		if ( sStart == _sSize ) { return 0; }
		uint32_t ui32Bits = uint32_t( (_sSize - sStart) * 8 );
		uint8_t ui8Top = _pui8Value[sStart];
		while ( !(ui8Top & 0x80) ) {
			ui8Top <<= 1;
			--ui32Bits;
		}
		return ui32Bits;
	}

	/**
	 * Gets the size of a curve's coordinates.
	 *
	 * \param _ui32Curve The curve (MX_CURVE).
	 * \return Returns the size in bits, or 0.
	 **/
	uint32_t CPublicKey::CurveBits( uint32_t _ui32Curve ) {
		switch ( _ui32Curve ) {
			case MX_EC_P256 : { return 256; }
			case MX_EC_P384 : { return 384; }
			case MX_EC_P521 : { return 521; }
			default : { return 0; }
		}
	}

}	// namespace mx
