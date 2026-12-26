#include "MXPeSignatures.h"

#include "../Files/MXFile.h"
#include "../Utilities/MXHashes.h"
#include "../Utilities/MXPublicKey.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>
#include <ctime>

namespace mx {

	namespace {

		typedef CAsn1													A;

		class CDigester {
		public :
			bool														Init( uint32_t _ui32Alg ) {
				m_ui32Alg = _ui32Alg;
				switch ( _ui32Alg ) {
					case A::MX_OID_MD5 : { m_mMd5.Reset(); return true; }
					case A::MX_OID_SHA1 : { m_sSha1.Reset(); return true; }
					case A::MX_OID_SHA256 : { m_sSha256.Reset(); return true; }
					case A::MX_OID_SHA384 : { m_sSha512.Reset( true ); return true; }
					case A::MX_OID_SHA512 : { m_sSha512.Reset( false ); return true; }
					default : { return false; }
				}
			}

			void														Update( const uint8_t * _pui8Data, size_t _sSize ) {
				switch ( m_ui32Alg ) {
					case A::MX_OID_MD5 : { m_mMd5.Update( _pui8Data, _sSize ); break; }
					case A::MX_OID_SHA1 : { m_sSha1.Update( _pui8Data, _sSize ); break; }
					case A::MX_OID_SHA256 : { m_sSha256.Update( _pui8Data, _sSize ); break; }
					case A::MX_OID_SHA384 : {}		MX_FALLTHROUGH
					case A::MX_OID_SHA512 : { m_sSha512.Update( _pui8Data, _sSize ); break; }
					default : {}
				}
			}

			void														Final( std::vector<uint8_t> &_vDigest ) {
				uint8_t ui8Buf[64] = {};
				size_t sSize = 0;
				switch ( m_ui32Alg ) {
					case A::MX_OID_MD5 : { m_mMd5.Final( ui8Buf ); sSize = 16; break; }
					case A::MX_OID_SHA1 : { m_sSha1.Final( ui8Buf ); sSize = 20; break; }
					case A::MX_OID_SHA256 : { m_sSha256.Final( ui8Buf ); sSize = 32; break; }
					case A::MX_OID_SHA384 : {}		MX_FALLTHROUGH
					case A::MX_OID_SHA512 : { m_sSha512.Final( ui8Buf ); sSize = m_sSha512.DigestSize(); break; }
					default : {}
				}
				_vDigest.assign( ui8Buf, ui8Buf + sSize );
			}


		protected :
			uint32_t													m_ui32Alg = A::MX_OID_UNKNOWN;
			CHashes::MX_MD5												m_mMd5;
			CHashes::MX_SHA1											m_sSha1;
			CHashes::MX_SHA256											m_sSha256;
			CHashes::MX_SHA512											m_sSha512;
		};

		bool															ReadAt( const std::wstring &_wsPath, uint64_t _ui64Offset, size_t _sSize, std::vector<uint8_t> &_vOut ) {
			_vOut.clear();
			if ( _wsPath.empty() || !_sSize || _sSize > 0x7FFFFFFF ) { return false; }
			CFile fFile;
			if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) { return false; }
			if ( fFile.MovePointerTo( _ui64Offset ) != _ui64Offset ) { return false; }
			_vOut.resize( _sSize );
			const DWORD dwGot = fFile.Read( _vOut.data(), DWORD( _sSize ) );
			_vOut.resize( dwGot );
			return dwGot == _sSize;
		}

		uint16_t														Le16( const uint8_t * _pui8P ) { return uint16_t( _pui8P[0] | (uint16_t( _pui8P[1] ) << 8) ); }

		uint32_t														Le32( const uint8_t * _pui8P ) { return uint32_t( _pui8P[0] ) | (uint32_t( _pui8P[1] ) << 8) | (uint32_t( _pui8P[2] ) << 16) | (uint32_t( _pui8P[3] ) << 24); }

		std::wstring													Dec( uint64_t _ui64V ) {
			std::wstring wsRet;
			do {
				wsRet.insert( wsRet.begin(), wchar_t( L'0' + (_ui64V % 10) ) );
				_ui64V /= 10;
			} while ( _ui64V );
			return wsRet;
		}

		std::wstring													HexNum( uint64_t _ui64V, size_t _sDigits ) {
			std::wstring wsRet;
			do {
				const uint32_t ui32D = uint32_t( _ui64V & 0xF );
				wsRet.insert( wsRet.begin(), wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + (ui32D - 10) ) );
				_ui64V >>= 4;
			} while ( _ui64V );
			while ( wsRet.size() < _sDigits ) { wsRet.insert( wsRet.begin(), L'0' ); }
			return std::wstring( 1, L'0' ) + std::wstring( 1, L'x' ) + wsRet;
		}

		std::wstring													OidLabel( const CAsn1 &_aTree, uint32_t _ui32Node ) {
			const uint32_t ui32Oid = _aTree.Oid( _ui32Node );
			return ui32Oid != A::MX_OID_UNKNOWN ? CAsn1::OidName( ui32Oid ) : _aTree.OidText( _ui32Node );
		}

		int64_t															Now() { return int64_t( std::time( nullptr ) ); }

	}

	// == Functions.
	/**
	 * Hashes data.
	 *
	 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
	 * \param _pui8Data The data.
	 * \param _sSize The size.
	 * \param _vDigest Receives the digest.
	 * \return Returns true if the algorithm is supported.
	 **/
	bool CPeSignatures::Digest( uint32_t _ui32Alg, const uint8_t * _pui8Data, size_t _sSize, std::vector<uint8_t> &_vDigest ) {
		CDigester dDig;
		if ( !dDig.Init( _ui32Alg ) ) {
			_vDigest.clear();
			return false;
		}
		if ( _pui8Data && _sSize ) { dDig.Update( _pui8Data, _sSize ); }
		dDig.Final( _vDigest );
		return true;
	}

	/**
	 * Gets the digest size of an algorithm.
	 *
	 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
	 * \return Returns the size in bytes, or 0.
	 **/
	size_t CPeSignatures::DigestSize( uint32_t _ui32Alg ) {
		switch ( _ui32Alg ) {
			case A::MX_OID_MD5 : { return 16; }
			case A::MX_OID_SHA1 : { return 20; }
			case A::MX_OID_SHA256 : { return 32; }
			case A::MX_OID_SHA384 : { return 48; }
			case A::MX_OID_SHA512 : { return 64; }
			default : { return 0; }
		}
	}

	/**
	 * Gets the digest algorithm implied by a signature algorithm.
	 *
	 * \param _ui32SigAlg The signature algorithm (CAsn1::MX_OID).
	 * \return Returns the digest algorithm, or MX_OID_UNKNOWN.
	 **/
	uint32_t CPeSignatures::DigestOfSignature( uint32_t _ui32SigAlg ) {
		switch ( _ui32SigAlg ) {
			case A::MX_OID_MD5_RSA : { return A::MX_OID_MD5; }
			case A::MX_OID_SHA1_RSA : {}		MX_FALLTHROUGH
			case A::MX_OID_ECDSA_SHA1 : {}		MX_FALLTHROUGH
			case A::MX_OID_DSA_SHA1 : { return A::MX_OID_SHA1; }
			case A::MX_OID_SHA256_RSA : {}		MX_FALLTHROUGH
			case A::MX_OID_ECDSA_SHA256 : { return A::MX_OID_SHA256; }
			case A::MX_OID_SHA384_RSA : {}		MX_FALLTHROUGH
			case A::MX_OID_ECDSA_SHA384 : { return A::MX_OID_SHA384; }
			case A::MX_OID_SHA512_RSA : {}		MX_FALLTHROUGH
			case A::MX_OID_ECDSA_SHA512 : { return A::MX_OID_SHA512; }
			default : { return A::MX_OID_UNKNOWN; }
		}
	}

	/**
	 * Decodes a certificate.
	 *
	 * \param _pui8Der The encoding.
	 * \param _sSize The size.
	 * \param _cCert Receives the certificate.
	 * \return Returns true if the certificate was decoded.
	 **/
	bool CPeSignatures::ParseCertificate( const uint8_t * _pui8Der, size_t _sSize, MX_CERT &_cCert ) {
		_cCert.vDer.assign( _pui8Der, _pui8Der + _sSize );
		Digest( A::MX_OID_SHA1, _pui8Der, _sSize, _cCert.vSerial );
		if ( _cCert.vSerial.size() == 20 ) { std::copy( _cCert.vSerial.begin(), _cCert.vSerial.end(), _cCert.ui8Sha1 ); }
		Digest( A::MX_OID_SHA256, _pui8Der, _sSize, _cCert.vSerial );
		if ( _cCert.vSerial.size() == 32 ) { std::copy( _cCert.vSerial.begin(), _cCert.vSerial.end(), _cCert.ui8Sha256 ); }
		_cCert.vSerial.clear();
		CAsn1 aTree;
		if ( !aTree.Parse( _pui8Der, _sSize, 0, 32, 20000 ) ) { return false; }
		const uint32_t ui32Cert = 0;
		const uint32_t ui32Tbs = aTree.Child( ui32Cert, 0 );
		const uint32_t ui32SigAlg = aTree.Child( ui32Cert, 1 );
		const uint32_t ui32Sig = aTree.Child( ui32Cert, 2 );
		if ( !aTree.Is( ui32Cert, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) || !aTree.Is( ui32Tbs, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ||
			!aTree.Is( ui32Sig, A::MX_CL_UNIVERSAL, A::MX_T_BIT_STRING ) ) { return false; }
		_cCert.sTbsOffset = size_t( aTree.Node( ui32Tbs ).ui64Offset );
		_cCert.sTbsSize = size_t( aTree.EncodedSize( ui32Tbs ) );
		_cCert.ui32SigAlg = aTree.Oid( aTree.Child( ui32SigAlg, 0 ) );
		_cCert.wsSigAlg = OidLabel( aTree, aTree.Child( ui32SigAlg, 0 ) );
		{
			const std::vector<uint8_t> vBits = aTree.ContentBytes( ui32Sig );
			if ( !vBits.empty() ) { _cCert.vSignature.assign( vBits.begin() + 1, vBits.end() ); }
		}
		uint32_t ui32Field = aTree.Child( ui32Tbs, 0 );
		if ( aTree.Is( ui32Field, A::MX_CL_CONTEXT, 0 ) ) {
			int64_t i64V = 0;
			if ( aTree.Integer( aTree.Child( ui32Field, 0 ), i64V ) ) { _cCert.ui32Version = uint32_t( std::clamp<int64_t>( i64V + 1, 1, 3 ) ); }
			ui32Field = aTree.Next( ui32Field );
		}
		_cCert.vSerial = aTree.IntegerBytes( ui32Field );
		ui32Field = aTree.Next( ui32Field );
		ui32Field = aTree.Next( ui32Field );
		const uint32_t ui32Issuer = ui32Field;
		_cCert.vIssuerRaw = aTree.Encoding( ui32Issuer );
		_cCert.wsIssuer = aTree.NameText( ui32Issuer, _cCert.wsIssuerName );
		ui32Field = aTree.Next( ui32Field );
		aTree.Time( aTree.Child( ui32Field, 0 ), _cCert.i64NotBefore );
		aTree.Time( aTree.Child( ui32Field, 1 ), _cCert.i64NotAfter );
		ui32Field = aTree.Next( ui32Field );
		_cCert.vSubjectRaw = aTree.Encoding( ui32Field );
		_cCert.wsSubject = aTree.NameText( ui32Field, _cCert.wsSubjectName );
		_cCert.bSelfIssued = _cCert.vSubjectRaw == _cCert.vIssuerRaw;
		ui32Field = aTree.Next( ui32Field );
		const uint32_t ui32Spki = ui32Field;
		{
			const uint32_t ui32Alg = aTree.Child( ui32Spki, 0 );
			_cCert.ui32KeyAlg = aTree.Oid( aTree.Child( ui32Alg, 0 ) );
			_cCert.ui32Curve = aTree.Oid( aTree.Child( ui32Alg, 1 ) );
			const std::vector<uint8_t> vBits = aTree.ContentBytes( aTree.Child( ui32Spki, 1 ) );
			if ( vBits.size() > 1 ) {
				if ( _cCert.ui32KeyAlg == A::MX_OID_RSA ) {
					CAsn1 aKey;
					if ( aKey.Parse( vBits.data() + 1, vBits.size() - 1, 0, 4, 16 ) ) {
						_cCert.vKey = aKey.IntegerBytes( aKey.Child( 0, 0 ) );
						_cCert.vExponent = aKey.IntegerBytes( aKey.Child( 0, 1 ) );
						_cCert.ui32KeyBits = CPublicKey::BitLength( _cCert.vKey.data(), _cCert.vKey.size() );
					}
				}
				else {
					_cCert.vKey.assign( vBits.begin() + 1, vBits.end() );
					if ( _cCert.ui32KeyAlg == A::MX_OID_EC_PUBLIC_KEY ) {
						_cCert.ui32KeyBits = _cCert.ui32Curve == A::MX_OID_P256 ? 256 : (_cCert.ui32Curve == A::MX_OID_P384 ? 384 : (_cCert.ui32Curve == A::MX_OID_P521 ? 521 : 0));
					}
				}
			}
		}
		for ( ui32Field = aTree.Next( ui32Spki ); ui32Field != A::MX_NONE; ui32Field = aTree.Next( ui32Field ) ) {
			if ( !aTree.Is( ui32Field, A::MX_CL_CONTEXT, 3 ) ) { continue; }
			const uint32_t ui32Exts = aTree.Child( ui32Field, 0 );
			for ( uint32_t ui32Ext = aTree.Child( ui32Exts, 0 ); ui32Ext != A::MX_NONE; ui32Ext = aTree.Next( ui32Ext ) ) {
				const uint32_t ui32Id = aTree.Oid( aTree.Child( ui32Ext, 0 ) );
				uint32_t ui32Value = aTree.Child( ui32Ext, 1 );
				if ( aTree.Is( ui32Value, A::MX_CL_UNIVERSAL, A::MX_T_BOOLEAN ) ) { ui32Value = aTree.Next( ui32Value ); }
				if ( !aTree.Is( ui32Value, A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) ) { continue; }
				const std::vector<uint8_t> vValue = aTree.ContentBytes( ui32Value );
				CAsn1 aExt;
				if ( vValue.empty() || !aExt.Parse( vValue.data(), vValue.size(), 0, 16, 4096 ) ) { continue; }
				switch ( ui32Id ) {
					case A::MX_OID_KEY_USAGE : {
						const std::vector<uint8_t> vKu = aExt.ContentBytes( 0 );
						if ( vKu.size() >= 2 ) {
							_cCert.bKeyUsage = true;
							uint16_t ui16Bits = 0;
							for ( size_t I = 1; I < vKu.size() && I < 3; ++I ) {
								for ( uint32_t B = 0; B < 8; ++B ) {
									if ( vKu[I] & (0x80 >> B) ) { ui16Bits |= uint16_t( 1U << ((I - 1) * 8 + B) ); }
								}
							}
							_cCert.ui16KeyUsage = ui16Bits;
						}
						break;
					}
					case A::MX_OID_EKU : {
						_cCert.bEku = true;
						for ( uint32_t ui32P = aExt.Child( 0, 0 ); ui32P != A::MX_NONE; ui32P = aExt.Next( ui32P ) ) {
							_cCert.vEku.push_back( aExt.Oid( ui32P ) );
							_cCert.vEkuText.push_back( OidLabel( aExt, ui32P ) );
						}
						break;
					}
					case A::MX_OID_BASIC_CONSTRAINTS : {
						_cCert.bBasicConstraints = true;
						for ( uint32_t ui32P = aExt.Child( 0, 0 ); ui32P != A::MX_NONE; ui32P = aExt.Next( ui32P ) ) {
							if ( aExt.Is( ui32P, A::MX_CL_UNIVERSAL, A::MX_T_BOOLEAN ) ) { _cCert.bCa = aExt.ContentSize( ui32P ) && aExt.Content( ui32P )[0]; }
							int64_t i64V = 0;
							if ( aExt.Integer( ui32P, i64V ) ) { _cCert.i32PathLen = int32_t( std::clamp<int64_t>( i64V, 0, 0x7FFFFFFF ) ); }
						}
						break;
					}
					case A::MX_OID_SKI : {
						_cCert.vSki = aExt.ContentBytes( 0 );
						break;
					}
					case A::MX_OID_AKI : {
						for ( uint32_t ui32P = aExt.Child( 0, 0 ); ui32P != A::MX_NONE; ui32P = aExt.Next( ui32P ) ) {
							if ( aExt.Is( ui32P, A::MX_CL_CONTEXT, 0 ) ) { _cCert.vAki = aExt.ContentBytes( ui32P ); }
						}
						break;
					}
					default : {}
				}
			}
		}
		_cCert.bParsed = true;
		return true;
	}

	/**
	 * Verifies a signature value with a certificate's public key.
	 *
	 * \param _cCert The certificate.
	 * \param _ui32SigAlg The signature algorithm (CAsn1::MX_OID).
	 * \param _ui32DigestAlg The digest algorithm, or MX_OID_UNKNOWN to derive it from _ui32SigAlg.
	 * \param _pui8Data The signed data.
	 * \param _sSize The size of the data.
	 * \param _vSignature The signature.
	 * \return Returns MX_S_PASS, MX_S_FAIL, or MX_S_UNKNOWN.
	 **/
	uint8_t CPeSignatures::VerifyWithKey( const MX_CERT &_cCert, uint32_t _ui32SigAlg, uint32_t _ui32DigestAlg, const uint8_t * _pui8Data, size_t _sSize,
		const std::vector<uint8_t> &_vSignature ) {
		const uint32_t ui32Digest = _ui32DigestAlg != A::MX_OID_UNKNOWN ? _ui32DigestAlg : DigestOfSignature( _ui32SigAlg );
		std::vector<uint8_t> vHash;
		if ( !Digest( ui32Digest, _pui8Data, _sSize, vHash ) || _vSignature.empty() ) { return MX_S_UNKNOWN; }
		if ( _cCert.ui32KeyAlg == A::MX_OID_RSA ) {
			if ( _ui32SigAlg == A::MX_OID_RSA_PSS || _cCert.vKey.empty() || _cCert.vExponent.empty() ) { return MX_S_UNKNOWN; }
			std::vector<uint8_t> vInfo;
			const uint32_t ui32Res = CPublicKey::RecoverRsaPkcs1( _cCert.vKey.data(), _cCert.vKey.size(), _cCert.vExponent.data(), _cCert.vExponent.size(),
				_vSignature.data(), _vSignature.size(), vInfo );
			if ( ui32Res == CPublicKey::MX_R_UNSUPPORTED ) { return MX_S_UNKNOWN; }
			if ( ui32Res != CPublicKey::MX_R_VALID ) { return MX_S_FAIL; }
			CAsn1 aInfo;
			if ( !aInfo.Parse( vInfo.data(), vInfo.size(), 0, 4, 16 ) || aInfo.Consumed() != vInfo.size() ) { return MX_S_FAIL; }
			const uint32_t ui32Alg = aInfo.Oid( aInfo.Child( aInfo.Child( 0, 0 ), 0 ) );
			const uint32_t ui32Oct = aInfo.Child( 0, 1 );
			if ( ui32Alg != ui32Digest || !aInfo.Is( ui32Oct, A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) ) { return MX_S_FAIL; }
			return aInfo.ContentBytes( ui32Oct ) == vHash ? MX_S_PASS : MX_S_FAIL;
		}
		if ( _cCert.ui32KeyAlg == A::MX_OID_EC_PUBLIC_KEY ) {
			uint32_t ui32Curve = CPublicKey::MX_EC_UNKNOWN;
			if ( _cCert.ui32Curve == A::MX_OID_P256 ) { ui32Curve = CPublicKey::MX_EC_P256; }
			else if ( _cCert.ui32Curve == A::MX_OID_P384 ) { ui32Curve = CPublicKey::MX_EC_P384; }
			else if ( _cCert.ui32Curve == A::MX_OID_P521 ) { ui32Curve = CPublicKey::MX_EC_P521; }
			if ( ui32Curve == CPublicKey::MX_EC_UNKNOWN ) { return MX_S_UNKNOWN; }
			CAsn1 aSig;
			if ( !aSig.Parse( _vSignature.data(), _vSignature.size(), 0, 4, 16 ) ) { return MX_S_FAIL; }
			const uint32_t ui32R = aSig.Child( 0, 0 ), ui32S = aSig.Child( 0, 1 );
			if ( !aSig.Is( ui32R, A::MX_CL_UNIVERSAL, A::MX_T_INTEGER ) || !aSig.Is( ui32S, A::MX_CL_UNIVERSAL, A::MX_T_INTEGER ) ) { return MX_S_FAIL; }
			const std::vector<uint8_t> vR = aSig.IntegerBytes( ui32R ), vS = aSig.IntegerBytes( ui32S );
			const uint32_t ui32Res = CPublicKey::VerifyEcdsa( ui32Curve, _cCert.vKey.data(), _cCert.vKey.size(), vR.data(), vR.size(), vS.data(), vS.size(), vHash.data(), vHash.size() );
			if ( ui32Res == CPublicKey::MX_R_UNSUPPORTED ) { return MX_S_UNKNOWN; }
			return ui32Res == CPublicKey::MX_R_VALID ? MX_S_PASS : MX_S_FAIL;
		}
		return MX_S_UNKNOWN;
	}

	/**
	 * Reads the attribute certificate table of a PE file.
	 *
	 * \param _poPe The PE file.
	 * \return Returns true if the table exists.
	 **/
	bool CPeSignatures::Load( const CPeObject &_poPe ) {
		const MX_TRUST_HOOK thHook = m_thHook;
		(*this) = CPeSignatures();
		m_thHook = thHook;
		m_wsPath = _poPe.GetPath();
		m_ui64FileSize = _poPe.FileSize();
		m_ui64Headers = std::min<uint64_t>( _poPe.SizeOfHeaders(), m_ui64FileSize );
		m_ui64Checksum = uint64_t( _poPe.WinHeaderOffset() ) + 64;
		const auto & vDirs = _poPe.DataDirectory();
		m_bDirEntry = vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_SECURITY;
		m_ui64DirEntry = uint64_t( _poPe.DataDirsOffset() ) + uint64_t( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) * 8;
		for ( auto & aSect : _poPe.Sections() ) { m_vSections.push_back( { aSect.PointerToRawData, aSect.SizeOfRawData } ); }
		if ( m_bDirEntry ) {
			m_ui64TableOffset = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			m_ui64TableSize = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size;
		}
		m_bPresent = m_ui64TableOffset != 0 || m_ui64TableSize != 0;
		auto fIssue = [&]( uint8_t _ui8Severity, const std::wstring &_wsText, bool _bOffset, uint64_t _ui64Offset ) {
			MX_ISSUE iIssue;
			iIssue.ui8Severity = _ui8Severity;
			iIssue.wsText = _wsText;
			iIssue.bOffset = _bOffset;
			iIssue.ui64Offset = _ui64Offset;
			m_vTableIssues.push_back( iIssue );
		};
		if ( m_bPresent ) {
			if ( !m_ui64TableOffset || !m_ui64TableSize ) { fIssue( MX_SV_ERROR, _DEC_WS_D8774C35_The_security_directory_has_a_zero_offset_or_a_zero_size_, false, 0 ); }
			else if ( m_ui64TableOffset >= m_ui64FileSize ) { fIssue( MX_SV_ERROR, _DEC_WS_090A391C_The_certificate_table_starts_beyond_the_end_of_the_file_, true, m_ui64TableOffset ); }
			else {
				if ( m_ui64TableOffset < m_ui64Headers ) { fIssue( MX_SV_ERROR, _DEC_WS_00F9262D_The_certificate_table_overlaps_the_headers_, true, m_ui64TableOffset ); }
				if ( m_ui64TableOffset & 7 ) { fIssue( MX_SV_WARNING, _DEC_WS_40E0C5CF_The_certificate_table_does_not_start_on_an_8_byte_boundary_, true, m_ui64TableOffset ); }
				if ( m_ui64TableOffset + m_ui64TableSize > m_ui64FileSize ) { fIssue( MX_SV_ERROR, _DEC_WS_D4AC12AA_The_certificate_table_extends_beyond_the_end_of_the_file_, true, m_ui64TableOffset ); }
				else if ( m_ui64TableOffset + m_ui64TableSize < m_ui64FileSize ) {
					fIssue( MX_SV_WARNING, Dec( m_ui64FileSize - m_ui64TableOffset - m_ui64TableSize ) + _DEC_WS_3452DF0C__bytes_follow_the_certificate_table__Authenticode_expects_the_table_at_the_end_of_the_file_, true, m_ui64TableOffset + m_ui64TableSize );
				}
				for ( size_t I = 0; I < m_vSections.size(); ++I ) {
					const uint64_t ui64S = m_vSections[I].first, ui64E = ui64S + m_vSections[I].second;
					if ( m_vSections[I].second && m_ui64TableOffset < ui64E && m_ui64TableOffset + m_ui64TableSize > ui64S ) {
						fIssue( MX_SV_ERROR, _DEC_WS_12950335_The_certificate_table_overlaps_the_raw_data_of_section_ + Dec( I + 1 ) + _DEC_WS_0ED4E242__, true, m_ui64TableOffset );
						break;
					}
				}
				m_ui64TableInFile = std::min( m_ui64TableSize, m_ui64FileSize - m_ui64TableOffset );
			}
		}
		if ( m_ui64TableInFile > MX_MAX_TABLE ) {
			fIssue( MX_SV_WARNING, _DEC_WS_F95AF6A6_The_certificate_table_is_larger_than_64_MiB__only_the_first_64_MiB_were_examined_, true, m_ui64TableOffset );
			m_ui64TableInFile = MX_MAX_TABLE;
		}
		std::vector<uint8_t> vTable;
		if ( m_ui64TableInFile && !ReadAt( m_wsPath, m_ui64TableOffset, size_t( m_ui64TableInFile ), vTable ) && vTable.empty() ) {
			fIssue( MX_SV_ERROR, _DEC_WS_E3044D09_The_certificate_table_could_not_be_read_, true, m_ui64TableOffset );
		}
		uint64_t ui64Pos = 0;
		while ( ui64Pos + 8 <= vTable.size() && m_vEntries.size() < MX_MAX_ENTRIES ) {
			MX_ENTRY eEntry;
			eEntry.ui64Offset = m_ui64TableOffset + ui64Pos;
			eEntry.ui32Length = Le32( vTable.data() + ui64Pos );
			eEntry.ui16Revision = Le16( vTable.data() + ui64Pos + 4 );
			eEntry.ui16Type = Le16( vTable.data() + ui64Pos + 6 );
			eEntry.bHeader = true;
			eEntry.bAligned = (ui64Pos & 7) == 0;
			if ( eEntry.ui32Length < 8 ) {
				eEntry.vProblems.push_back( _DEC_WS_13BC32FC_dwLength__ + Dec( eEntry.ui32Length ) + _DEC_WS_DEAEDEE0___is_smaller_than_the_8_byte_header__the_table_cannot_be_walked_further_ );
				m_vEntries.push_back( std::move( eEntry ) );
				break;
			}
			if ( ui64Pos + eEntry.ui32Length > m_ui64TableSize ) { eEntry.vProblems.push_back( _DEC_WS_40811E4F_dwLength_extends_beyond_the_size_in_the_security_directory_ ); }
			eEntry.ui64Available = std::min<uint64_t>( eEntry.ui32Length - 8, vTable.size() - ui64Pos - 8 );
			if ( eEntry.ui64Available < uint64_t( eEntry.ui32Length ) - 8 ) { eEntry.vProblems.push_back( _DEC_WS_DDA5FF5F_The_entry_is_truncated__only_ + Dec( eEntry.ui64Available ) + _DEC_WS_CA3410D6__of_ + Dec( eEntry.ui32Length - 8 ) + _DEC_WS_F6F77F65__payload_bytes_are_in_the_file_ ); }
			if ( eEntry.ui16Revision != 0x0100 && eEntry.ui16Revision != 0x0200 ) { eEntry.vProblems.push_back( _DEC_WS_E8344251_wRevision_ + HexNum( eEntry.ui16Revision, 4 ) + _DEC_WS_B8970C3F__is_not_a_defined_revision__0x0100_or_0x0200__ ); }
			if ( eEntry.ui16Type < 1 || eEntry.ui16Type > 4 ) { eEntry.vProblems.push_back( _DEC_WS_3FE298B5_wCertificateType_ + HexNum( eEntry.ui16Type, 4 ) + _DEC_WS_18A8F5E9__is_not_a_defined_type_ ); }
			const uint64_t ui64Next = ui64Pos + ((uint64_t( eEntry.ui32Length ) + 7) & ~7ULL);
			eEntry.ui32Padding = uint32_t( ((uint64_t( eEntry.ui32Length ) + 7) & ~7ULL) - eEntry.ui32Length );
			const uint8_t * pui8Payload = vTable.data() + ui64Pos + 8;
			const size_t sEntryIndex = m_vEntries.size();
			if ( eEntry.ui64Available && (eEntry.ui16Type == 2 || eEntry.ui16Type == 1) ) {
				uint64_t ui64Encoded = eEntry.ui64Available;
				if ( eEntry.ui64Available >= 2 && pui8Payload[1] != 0x80 ) {
					uint64_t ui64Len = 0, ui64Hdr = 2;
					if ( pui8Payload[1] & 0x80 ) {
						const uint32_t ui32N = pui8Payload[1] & 0x7F;
						if ( ui32N <= 8 && 2 + ui32N <= eEntry.ui64Available ) {
							for ( uint32_t I = 0; I < ui32N; ++I ) { ui64Len = (ui64Len << 8) | pui8Payload[2+I]; }
							ui64Hdr = 2 + ui32N;
						}
					}
					else { ui64Len = pui8Payload[1]; }
					if ( ui64Hdr + ui64Len <= eEntry.ui64Available ) { ui64Encoded = ui64Hdr + ui64Len; }
				}
				eEntry.bParsed = eEntry.aTree.Parse( pui8Payload, size_t( ui64Encoded ), eEntry.ui64Offset + 8, 64, 400000 );
				eEntry.ui64Encoded = eEntry.bParsed ? std::min<uint64_t>( eEntry.aTree.EncodedSize( 0 ), ui64Encoded ) : ui64Encoded;
				if ( !eEntry.bParsed || eEntry.aTree.Error().size() ) {
					eEntry.vProblems.push_back( _DEC_WS_2349FE87_Malformed_ASN_1__ + eEntry.aTree.Error() + _DEC_WS_023D25E6___at_file_offset_ + HexNum( eEntry.aTree.Base() + eEntry.aTree.ErrorOffset(), 8 ) + _DEC_WS_D94980DB___ );
				}
				if ( eEntry.aTree.MaxDepth() > 40 ) { eEntry.vProblems.push_back( _DEC_WS_91B72AF6_The_ASN_1_nesting_is_unusually_deep__ + Dec( eEntry.aTree.MaxDepth() ) + _DEC_WS_094C5ACC__levels__ ); }
				for ( uint64_t I = eEntry.ui64Encoded; I < eEntry.ui64Available; ++I ) {
					if ( pui8Payload[I] ) { ++eEntry.ui64Trailing; }
				}
				eEntry.ui64ZeroPadding = eEntry.ui64Available - eEntry.ui64Encoded - eEntry.ui64Trailing;
				if ( eEntry.ui64Trailing ) { eEntry.vProblems.push_back( Dec( eEntry.ui64Trailing ) + _DEC_WS_C8EDAB94__non_zero_bytes_follow_the_encoded_object_inside_the_entry_ ); }
				if ( eEntry.ui64Available - eEntry.ui64Encoded > 7 && !eEntry.ui64Trailing ) { eEntry.vProblems.push_back( _DEC_WS_FB638FA8_The_entry_contains_ + Dec( eEntry.ui64Available - eEntry.ui64Encoded ) + _DEC_WS_BA67A7E2__bytes_of_zero_padding__more_than_alignment_requires__ ); }
			}
			else if ( eEntry.ui16Type == 3 || eEntry.ui16Type == 4 ) { eEntry.vProblems.push_back( TypeName( eEntry.ui16Type ) + _DEC_WS_5A424AC5__entries_are_not_supported_by_the_Authenticode_verifier__they_are_shown_for_structural_inspection_only_ ); }
			for ( uint64_t I = ui64Pos + eEntry.ui32Length; I < ui64Next && I < vTable.size(); ++I ) {
				if ( vTable[size_t( I )] ) {
					eEntry.vProblems.push_back( _DEC_WS_CF2C773C_The_alignment_padding_after_the_entry_is_not_zero_ );
					break;
				}
			}
			m_vEntries.push_back( std::move( eEntry ) );
			MX_ENTRY & eRef = m_vEntries.back();
			if ( eRef.bParsed && eRef.ui16Type == 2 ) {
				eRef.vRanges.clear();
				size_t sNested = 0;
				ParseSignedData( sEntryIndex, 0, SIZE_MAX, 0, sNested );
			}
			else if ( eRef.bParsed && eRef.ui16Type == 1 ) {
				const std::vector<uint8_t> vDer = eRef.aTree.Encoding( 0 );
				MX_CERT cCert;
				if ( ParseCertificate( vDer.data(), vDer.size(), cCert ) ) {
					cCert.ui64Offset = eRef.ui64Offset + 8;
					cCert.bFile = true;
					m_vCerts.push_back( std::move( cCert ) );
					m_vEntries.back().vCerts.push_back( m_vCerts.size() - 1 );
				}
			}
			if ( ui64Next <= ui64Pos ) { break; }
			ui64Pos = ui64Next;
		}
		if ( m_vEntries.size() >= MX_MAX_ENTRIES ) { fIssue( MX_SV_WARNING, _DEC_WS_373BF3B4_The_table_has_more_than_256_entries__the_rest_were_not_examined_, true, m_ui64TableOffset ); }
		if ( ui64Pos < vTable.size() && ui64Pos + 8 > vTable.size() ) {
			bool bZero = true;
			for ( uint64_t I = ui64Pos; I < vTable.size(); ++I ) { bZero = bZero && !vTable[size_t( I )]; }
			if ( !bZero ) { fIssue( MX_SV_WARNING, Dec( vTable.size() - ui64Pos ) + _DEC_WS_16F0C0B7__unexpected_bytes_follow_the_last_entry_, true, m_ui64TableOffset + ui64Pos ); }
		}
		if ( m_bPresent && m_vEntries.empty() && vTable.size() ) { fIssue( MX_SV_ERROR, _DEC_WS_5EFA0F99_The_certificate_table_holds_no_complete_WIN_CERTIFICATE_entry_, true, m_ui64TableOffset ); }
		BuildRegions();
		return m_bPresent;
	}

	/**
	 * Finds the encapsulated content and the bytes covered by messageDigest.
	 *
	 * \param _aTree The tree.
	 * \param _ui32EncapContentInfo The EncapsulatedContentInfo element.
	 * \param _ui32ContentType Receives the content type.
	 * \param _ui32Content Receives the content element (the SEQUENCE, also when it is wrapped in an OCTET STRING).
	 * \param _vSigned Receives the bytes covered by messageDigest.
	 * \return Returns true if content is present.
	 **/
	bool CPeSignatures::EncapsulatedContent( const CAsn1 &_aTree, uint32_t _ui32EncapContentInfo, uint32_t &_ui32ContentType, uint32_t &_ui32Content,
		std::vector<uint8_t> &_vSigned ) {
		_ui32ContentType = _aTree.Oid( _aTree.Child( _ui32EncapContentInfo, 0 ) );
		_ui32Content = A::MX_NONE;
		_vSigned.clear();
		const uint32_t ui32Explicit = _aTree.Child( _ui32EncapContentInfo, 1 );
		if ( !_aTree.Is( ui32Explicit, A::MX_CL_CONTEXT, 0 ) ) { return false; }
		const uint32_t ui32Inner = _aTree.Child( ui32Explicit, 0 );
		if ( !_aTree.Valid( ui32Inner ) ) { return false; }
		_ui32Content = ui32Inner;
		_vSigned = _aTree.ContentBytes( ui32Inner );
		if ( _aTree.Is( ui32Inner, A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) && _aTree.Node( ui32Inner ).bEncapsulated && _aTree.Valid( _aTree.Child( ui32Inner, 0 ) ) ) { _ui32Content = _aTree.Child( ui32Inner, 0 ); }
		return true;
	}

	/**
	 * Adds the certificates of a SignedData certificates element.
	 *
	 * \param _aTree The tree.
	 * \param _ui32Node The [0] certificates element.
	 * \param _vCerts Receives the certificate indices.
	 **/
	void CPeSignatures::AddCertificates( const CAsn1 &_aTree, uint32_t _ui32Node, std::vector<size_t> &_vCerts ) {
		for ( uint32_t ui32C = _aTree.Child( _ui32Node, 0 ); ui32C != A::MX_NONE; ui32C = _aTree.Next( ui32C ) ) {
			if ( !_aTree.Is( ui32C, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) { continue; }
			const std::vector<uint8_t> vDer = _aTree.Encoding( ui32C );
			std::vector<uint8_t> vFp;
			Digest( A::MX_OID_SHA256, vDer.data(), vDer.size(), vFp );
			size_t sFound = SIZE_MAX;
			for ( size_t I = 0; I < m_vCerts.size() && sFound == SIZE_MAX; ++I ) {
				if ( std::equal( vFp.begin(), vFp.end(), m_vCerts[I].ui8Sha256 ) ) { sFound = I; }
			}
			if ( sFound == SIZE_MAX ) {
				if ( m_vCerts.size() >= MX_MAX_CERTS ) { break; }
				MX_CERT cCert;
				ParseCertificate( vDer.data(), vDer.size(), cCert );
				cCert.ui64Offset = _aTree.FileOffset( ui32C );
				cCert.bFile = !m_bCatalog;
				m_vCerts.push_back( std::move( cCert ) );
				sFound = m_vCerts.size() - 1;
			}
			if ( std::find( _vCerts.begin(), _vCerts.end(), sFound ) == _vCerts.end() ) { _vCerts.push_back( sFound ); }
		}
	}

	/**
	 * Decodes a SignerInfo.
	 *
	 * \param _aTree The tree.
	 * \param _ui32Node The SignerInfo element.
	 * \param _vCerts The certificates to search for the signing certificate.
	 * \param _sSigner Receives the signer.
	 * \param _vProblems Receives problems.
	 **/
	void CPeSignatures::ParseSigner( const CAsn1 &_aTree, uint32_t _ui32Node, const std::vector<size_t> &_vCerts, MX_SIGNER &_sSigner, std::vector<std::wstring> &_vProblems ) const {
		_sSigner = MX_SIGNER();
		_sSigner.ui32Node = _ui32Node;
		if ( !_aTree.Is( _ui32Node, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) {
			_vProblems.push_back( _DEC_WS_77DC87E6_A_SignerInfo_is_not_a_SEQUENCE_ );
			return;
		}
		uint32_t ui32F = _aTree.Child( _ui32Node, 0 );
		_aTree.Integer( ui32F, _sSigner.i64Version );
		ui32F = _aTree.Next( ui32F );
		if ( _aTree.Is( ui32F, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) {
			_sSigner.vIssuerRaw = _aTree.Encoding( _aTree.Child( ui32F, 0 ) );
			_sSigner.vSerial = _aTree.IntegerBytes( _aTree.Child( ui32F, 1 ) );
		}
		else if ( _aTree.Is( ui32F, A::MX_CL_CONTEXT, 0 ) ) { _sSigner.vSki = _aTree.ContentBytes( ui32F ); }
		else { _vProblems.push_back( _DEC_WS_9C0487F9_The_signer_identifier_is_malformed_ ); }
		ui32F = _aTree.Next( ui32F );
		_sSigner.ui32DigestAlg = _aTree.Oid( _aTree.Child( ui32F, 0 ) );
		if ( !DigestSize( _sSigner.ui32DigestAlg ) ) { _vProblems.push_back( _DEC_WS_241A8E76_Unsupported_signer_digest_algorithm__ + OidLabel( _aTree, _aTree.Child( ui32F, 0 ) ) + _DEC_WS_0ED4E242__ ); }
		ui32F = _aTree.Next( ui32F );
		auto fAttrName = [&]( uint32_t _ui32Oid ) { return OidLabel( _aTree, _ui32Oid ); };
		if ( _aTree.Is( ui32F, A::MX_CL_CONTEXT, 0 ) ) {
			_sSigner.bSignedAttrs = true;
			_sSigner.ui32SignedAttrsNode = ui32F;
			_sSigner.bAttrsIndefinite = _aTree.Node( ui32F ).bIndefinite;
			_sSigner.vSignedAttrs = _aTree.Encoding( ui32F );
			if ( !_sSigner.vSignedAttrs.empty() ) { _sSigner.vSignedAttrs[0] = 0x31; }
			for ( uint32_t ui32A = _aTree.Child( ui32F, 0 ); ui32A != A::MX_NONE; ui32A = _aTree.Next( ui32A ) ) {
				const uint32_t ui32Type = _aTree.Child( ui32A, 0 );
				const uint32_t ui32Val = _aTree.Child( _aTree.Child( ui32A, 1 ), 0 );
				_sSigner.vSignedAttrNames.push_back( fAttrName( ui32Type ) );
				switch ( _aTree.Oid( ui32Type ) ) {
					case A::MX_OID_CONTENT_TYPE : { _sSigner.ui32ContentType = _aTree.Oid( ui32Val ); break; }
					case A::MX_OID_MESSAGE_DIGEST : { _sSigner.vMessageDigest = _aTree.ContentBytes( ui32Val ); break; }
					case A::MX_OID_SIGNING_TIME : { _sSigner.bSigningTime = _aTree.Time( ui32Val, _sSigner.i64SigningTime ); break; }
					case A::MX_OID_SPC_SP_OPUS_INFO : {
						for ( uint32_t ui32O = _aTree.Child( ui32Val, 0 ); ui32O != A::MX_NONE; ui32O = _aTree.Next( ui32O ) ) {
							const uint32_t ui32Choice = _aTree.Child( ui32O, 0 );
							if ( _aTree.Is( ui32O, A::MX_CL_CONTEXT, 0 ) ) {
								const std::vector<uint8_t> vS = _aTree.ContentBytes( ui32Choice );
								if ( _aTree.Is( ui32Choice, A::MX_CL_CONTEXT, 0 ) ) {
									for ( size_t I = 0; I + 1 < vS.size(); I += 2 ) { _sSigner.wsProgramName.push_back( wchar_t( (uint16_t( vS[I] ) << 8) | vS[I+1] ) ); }
								}
								else { for ( uint8_t ui8C : vS ) { _sSigner.wsProgramName.push_back( wchar_t( ui8C ) ); } }
							}
							else if ( _aTree.Is( ui32O, A::MX_CL_CONTEXT, 1 ) && _aTree.Is( ui32Choice, A::MX_CL_CONTEXT, 0 ) ) {
								for ( uint8_t ui8C : _aTree.ContentBytes( ui32Choice ) ) { _sSigner.wsProgramUrl.push_back( wchar_t( ui8C ) ); }
							}
						}
						break;
					}
					default : {}
				}
			}
			if ( _sSigner.vMessageDigest.empty() ) { _vProblems.push_back( _DEC_WS_17EAE994_The_signed_attributes_have_no_messageDigest_attribute_ ); }
			ui32F = _aTree.Next( ui32F );
		}
		_sSigner.ui32SigAlg = _aTree.Oid( _aTree.Child( ui32F, 0 ) );
		ui32F = _aTree.Next( ui32F );
		if ( _aTree.Is( ui32F, A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) ) {
			_sSigner.vSignature = _aTree.ContentBytes( ui32F );
			_sSigner.ui64SignatureOffset = _aTree.FileOffset( ui32F ) + _aTree.Node( ui32F ).ui32Header;
		}
		else { _vProblems.push_back( _DEC_WS_30C59916_The_signature_value_is_missing_ ); }
		ui32F = _aTree.Next( ui32F );
		if ( _aTree.Is( ui32F, A::MX_CL_CONTEXT, 1 ) ) {
			_sSigner.ui32UnsignedAttrsNode = ui32F;
			for ( uint32_t ui32A = _aTree.Child( ui32F, 0 ); ui32A != A::MX_NONE; ui32A = _aTree.Next( ui32A ) ) { _sSigner.vUnsignedAttrNames.push_back( fAttrName( _aTree.Child( ui32A, 0 ) ) ); }
		}
		for ( size_t sIdx : _vCerts ) {
			const MX_CERT & cCert = m_vCerts[sIdx];
			if ( (_sSigner.vSki.size() && cCert.vSki == _sSigner.vSki) || (_sSigner.vSerial.size() && cCert.vSerial == _sSigner.vSerial && cCert.vIssuerRaw == _sSigner.vIssuerRaw) ) {
				_sSigner.sCert = sIdx;
				break;
			}
		}
		if ( _sSigner.sCert == SIZE_MAX ) { _vProblems.push_back( _DEC_WS_29E9EE7F_The_signing_certificate_is_not_among_the_embedded_certificates_ ); }
		_sSigner.bValid = true;
	}

	/**
	 * Decodes a ContentInfo holding SignedData and adds its signatures.
	 *
	 * \param _sEntry The entry.
	 * \param _ui32ContentInfo The ContentInfo element.
	 * \param _sParent The parent signature, or SIZE_MAX.
	 * \param _ui32Depth The nesting depth.
	 * \param _sNestedCounter The counter used to name nested signatures.
	 **/
	void CPeSignatures::ParseSignedData( size_t _sEntry, uint32_t _ui32ContentInfo, size_t _sParent, uint32_t _ui32Depth, size_t &_sNestedCounter ) {
		if ( m_vSignatures.size() >= MX_MAX_SIGNATURES ) { return; }
		const CAsn1 & aTree = m_vEntries[_sEntry].aTree;
		auto fRange = [&]( uint32_t _ui32Node, uint8_t _ui8Kind ) {
			if ( !aTree.Valid( _ui32Node ) ) { return; }
			MX_RANGE rRange;
			rRange.ui64Start = aTree.Node( _ui32Node ).ui64Offset;
			rRange.ui64Size = aTree.EncodedSize( _ui32Node );
			rRange.ui8Kind = _ui8Kind;
			m_vEntries[_sEntry].vRanges.push_back( rRange );
		};
		auto fProblem = [&]( const std::wstring &_wsText ) { m_vEntries[_sEntry].vProblems.push_back( _wsText ); };
		if ( _ui32Depth > MX_MAX_NESTING ) {
			fProblem( _DEC_WS_F472E4EC_Nested_signatures_are_deeper_than_the_limit__8_levels__ );
			return;
		}
		if ( aTree.Oid( aTree.Child( _ui32ContentInfo, 0 ) ) != A::MX_OID_SIGNED_DATA ) {
			fProblem( _ui32Depth ? _DEC_WS_62720396_A_nested_signature_is_not_a_PKCS__7_SignedData_object_ : _DEC_WS_6A7863AA_The_payload_is_not_a_PKCS__7_SignedData_object_ );
			return;
		}
		if ( _ui32Depth ) { fRange( _ui32ContentInfo, MX_BK_NESTED ); }
		const uint32_t ui32Sd = aTree.Child( aTree.Child( _ui32ContentInfo, 1 ), 0 );
		if ( !aTree.Is( ui32Sd, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) {
			fProblem( _DEC_WS_F35BD50A_The_SignedData_structure_is_missing_or_malformed_ );
			return;
		}
		MX_SIGNATURE sBase;
		sBase.sEntry = _sEntry;
		sBase.sParent = _sParent;
		sBase.ui32Depth = _ui32Depth;
		sBase.ui32Node = _ui32ContentInfo;
		sBase.ui64Offset = aTree.FileOffset( _ui32ContentInfo );
		sBase.ui64Size = aTree.EncodedSize( _ui32ContentInfo );
		uint32_t ui32F = aTree.Child( ui32Sd, 0 );
		aTree.Integer( ui32F, sBase.i64Version );
		ui32F = aTree.Next( ui32F );
		for ( uint32_t ui32D = aTree.Child( ui32F, 0 ); ui32D != A::MX_NONE; ui32D = aTree.Next( ui32D ) ) { sBase.vDigestAlgs.push_back( aTree.Oid( aTree.Child( ui32D, 0 ) ) ); }
		ui32F = aTree.Next( ui32F );
		const uint32_t ui32Encap = ui32F;
		uint32_t ui32Content = A::MX_NONE;
		if ( !EncapsulatedContent( aTree, ui32Encap, sBase.ui32ContentType, ui32Content, sBase.vContent ) ) { sBase.vProblems.push_back( _DEC_WS_48E7CD6A_The_SignedData_has_no_encapsulated_content_ ); }
		sBase.wsContentType = OidLabel( aTree, aTree.Child( ui32Encap, 0 ) );
		if ( sBase.ui32ContentType == A::MX_OID_SPC_INDIRECT_DATA && aTree.Valid( ui32Content ) ) {
			const uint32_t ui32Data = aTree.Child( ui32Content, 0 );
			const uint32_t ui32Digest = aTree.Child( ui32Content, 1 );
			sBase.bPeImage = aTree.Oid( aTree.Child( ui32Data, 0 ) ) == A::MX_OID_SPC_PE_IMAGE_DATA;
			sBase.ui32ImageDigestAlg = aTree.Oid( aTree.Child( aTree.Child( ui32Digest, 0 ), 0 ) );
			sBase.vImageDigest = aTree.ContentBytes( aTree.Child( ui32Digest, 1 ) );
			if ( !sBase.bPeImage && !m_bCatalog ) { sBase.vProblems.push_back( _DEC_WS_BFCB4616_The_indirect_data_is_not_SPC_PE_IMAGE_DATA__ + OidLabel( aTree, aTree.Child( ui32Data, 0 ) ) + _DEC_WS_D94980DB___ ); }
			if ( !DigestSize( sBase.ui32ImageDigestAlg ) ) { sBase.vProblems.push_back( _DEC_WS_90FC5059_Unsupported_image_digest_algorithm__ + OidLabel( aTree, aTree.Child( aTree.Child( ui32Digest, 0 ), 0 ) ) + _DEC_WS_0ED4E242__ ); }
			else if ( sBase.vImageDigest.size() != DigestSize( sBase.ui32ImageDigestAlg ) ) { sBase.vProblems.push_back( _DEC_WS_18D25277_The_recorded_image_digest_has_the_wrong_size_for_its_algorithm_ ); }
		}
		else if ( !m_bCatalog && sBase.ui32ContentType != A::MX_OID_SPC_INDIRECT_DATA ) { sBase.vProblems.push_back( _DEC_WS_D9A95953_The_content_type_is_not_SPC_INDIRECT_DATA__ + sBase.wsContentType + _DEC_WS_D94980DB___ ); }
		ui32F = aTree.Next( ui32F );
		uint32_t ui32SignerInfos = A::MX_NONE;
		for ( ; ui32F != A::MX_NONE; ui32F = aTree.Next( ui32F ) ) {
			if ( aTree.Is( ui32F, A::MX_CL_CONTEXT, 0 ) ) {
				fRange( ui32F, MX_BK_CERTIFICATE );
				AddCertificates( aTree, ui32F, sBase.vCerts );
			}
			else if ( aTree.Is( ui32F, A::MX_CL_UNIVERSAL, A::MX_T_SET ) ) { ui32SignerInfos = ui32F; }
		}
		if ( ui32SignerInfos == A::MX_NONE || !aTree.Node( ui32SignerInfos ).ui32Children ) {
			fProblem( _DEC_WS_8A110C22_The_SignedData_has_no_SignerInfo_ );
			return;
		}
		const size_t sSigners = aTree.Node( ui32SignerInfos ).ui32Children;
		const size_t sNestedNumber = _ui32Depth ? ++_sNestedCounter : 0;
		size_t sSignerIndex = 0;
		for ( uint32_t ui32Si = aTree.Child( ui32SignerInfos, 0 ); ui32Si != A::MX_NONE && sSignerIndex < 16; ui32Si = aTree.Next( ui32Si ), ++sSignerIndex ) {
			if ( m_vSignatures.size() >= MX_MAX_SIGNATURES ) { return; }
			MX_SIGNATURE sSig = sBase;
			sSig.sSignerIndex = sSignerIndex;
			sSig.sSignerCount = sSigners;
			if ( m_bCatalog ) { sSig.wsPath = _DEC_WS_7D540713_Catalog_signature; }
			else if ( !_ui32Depth ) { sSig.wsPath = sSignerIndex ? (_DEC_WS_DE3BBAB8_Additional_signer_ + Dec( sSignerIndex + 1 )) : _DEC_WS_4DF25049_Primary_signature; }
			else { sSig.wsPath = _DEC_WS_C7F05F1C_Nested_signature_ + Dec( sNestedNumber ) + (sSignerIndex ? (_DEC_WS_11518A71___signer_ + Dec( sSignerIndex + 1 )) : std::wstring()); }
			fRange( ui32Si, MX_BK_SIGNER );
			ParseSigner( aTree, ui32Si, sSig.vCerts, sSig.sSigner, sSig.vProblems );
			fRange( sSig.sSigner.ui32SignedAttrsNode, MX_BK_SIGNED_ATTR );
			fRange( sSig.sSigner.ui32UnsignedAttrsNode, MX_BK_UNSIGNED_ATTR );
			if ( sSig.sSigner.bSignedAttrs && sSig.sSigner.ui32ContentType != A::MX_OID_UNKNOWN && sSig.sSigner.ui32ContentType != sSig.ui32ContentType ) {
				sSig.vProblems.push_back( _DEC_WS_E7C2207B_The_contentType_attribute_does_not_match_the_encapsulated_content_type_ );
			}
			std::vector<uint32_t> vNested;
			for ( uint32_t ui32A = aTree.Child( sSig.sSigner.ui32UnsignedAttrsNode, 0 ); ui32A != A::MX_NONE; ui32A = aTree.Next( ui32A ) ) {
				const uint32_t ui32Type = aTree.Oid( aTree.Child( ui32A, 0 ) );
				const uint32_t ui32Set = aTree.Child( ui32A, 1 );
				if ( ui32Type == A::MX_OID_SPC_NESTED_SIGNATURE ) {
					for ( uint32_t ui32V = aTree.Child( ui32Set, 0 ); ui32V != A::MX_NONE; ui32V = aTree.Next( ui32V ) ) { vNested.push_back( ui32V ); }
				}
				else if ( ui32Type == A::MX_OID_COUNTER_SIGNATURE && sSig.tTimestamp.ui8Type == MX_TS_NONE ) {
					const uint32_t ui32V = aTree.Child( ui32Set, 0 );
					MX_TIMESTAMP & tTs = sSig.tTimestamp;
					tTs.ui8Type = MX_TS_LEGACY;
					tTs.ui32Node = ui32V;
					tTs.ui64Offset = aTree.FileOffset( ui32V );
					tTs.ui64Size = aTree.EncodedSize( ui32V );
					tTs.vCerts = sSig.vCerts;
					fRange( ui32V, MX_BK_TIMESTAMP );
					std::vector<std::wstring> vTsProblems;
					ParseSigner( aTree, ui32V, tTs.vCerts, tTs.sSigner, vTsProblems );
					for ( auto & aP : vTsProblems ) { sSig.vProblems.push_back( _DEC_WS_0A97C28D_Countersignature__ + aP ); }
					tTs.ui32DigestAlg = tTs.sSigner.ui32DigestAlg;
					tTs.vImprint = tTs.sSigner.vMessageDigest;
					tTs.bTime = tTs.sSigner.bSigningTime;
					tTs.i64Time = tTs.sSigner.i64SigningTime;
				}
				else if ( ui32Type == A::MX_OID_SPC_RFC3161 && sSig.tTimestamp.ui8Type == MX_TS_NONE ) {
					const uint32_t ui32V = aTree.Child( ui32Set, 0 );
					MX_TIMESTAMP & tTs = sSig.tTimestamp;
					tTs.ui8Type = MX_TS_RFC3161;
					tTs.ui32Node = ui32V;
					tTs.ui64Offset = aTree.FileOffset( ui32V );
					tTs.ui64Size = aTree.EncodedSize( ui32V );
					fRange( ui32V, MX_BK_TIMESTAMP );
					const uint32_t ui32TsSd = aTree.Child( aTree.Child( ui32V, 1 ), 0 );
					if ( aTree.Oid( aTree.Child( ui32V, 0 ) ) != A::MX_OID_SIGNED_DATA || !aTree.Is( ui32TsSd, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) {
						sSig.vProblems.push_back( _DEC_WS_51DACD6A_The_RFC_3161_timestamp_token_is_not_a_SignedData_object_ );
						continue;
					}
					uint32_t ui32T = aTree.Child( ui32TsSd, 2 );
					uint32_t ui32TsType = A::MX_OID_UNKNOWN, ui32TsContent = A::MX_NONE;
					EncapsulatedContent( aTree, ui32T, ui32TsType, ui32TsContent, tTs.vContent );
					tTs.bContentOctets = aTree.Is( aTree.Child( aTree.Child( ui32T, 1 ), 0 ), A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING );
					if ( ui32TsType != A::MX_OID_TST_INFO ) { sSig.vProblems.push_back( _DEC_WS_6A2F86F5_The_timestamp_token_does_not_contain_TSTInfo_ ); }
					uint32_t ui32TsSigners = A::MX_NONE;
					for ( ui32T = aTree.Next( ui32T ); ui32T != A::MX_NONE; ui32T = aTree.Next( ui32T ) ) {
						if ( aTree.Is( ui32T, A::MX_CL_CONTEXT, 0 ) ) { AddCertificates( aTree, ui32T, tTs.vCerts ); }
						else if ( aTree.Is( ui32T, A::MX_CL_UNIVERSAL, A::MX_T_SET ) ) { ui32TsSigners = ui32T; }
					}
					for ( size_t sC : sSig.vCerts ) {
						if ( std::find( tTs.vCerts.begin(), tTs.vCerts.end(), sC ) == tTs.vCerts.end() ) { tTs.vCerts.push_back( sC ); }
					}
					std::vector<std::wstring> vTsProblems;
					ParseSigner( aTree, aTree.Child( ui32TsSigners, 0 ), tTs.vCerts, tTs.sSigner, vTsProblems );
					for ( auto & aP : vTsProblems ) { sSig.vProblems.push_back( _DEC_WS_D12E9A7F_Timestamp__ + aP ); }
					CAsn1 aTst;
					if ( tTs.vContent.size() && aTst.Parse( tTs.vContent.data(), tTs.vContent.size(), 0, 16, 4096 ) ) {
						uint32_t ui32X = aTst.Child( 0, 0 );
						ui32X = aTst.Next( ui32X );
						tTs.wsPolicy = aTst.OidText( ui32X );
						ui32X = aTst.Next( ui32X );
						tTs.ui32DigestAlg = aTst.Oid( aTst.Child( aTst.Child( ui32X, 0 ), 0 ) );
						tTs.vImprint = aTst.ContentBytes( aTst.Child( ui32X, 1 ) );
						ui32X = aTst.Next( ui32X );
						tTs.vSerial = aTst.IntegerBytes( ui32X );
						ui32X = aTst.Next( ui32X );
						tTs.bTime = aTst.Time( ui32X, tTs.i64Time );
					}
					else { sSig.vProblems.push_back( _DEC_WS_67D896C6_The_TSTInfo_structure_could_not_be_decoded_ ); }
				}
			}
			if ( sSig.sSigner.sCert != SIZE_MAX ) { sSig.vChain = BuildChain( sSig.sSigner.sCert, sSig.vCerts ); }
			if ( sSig.tTimestamp.sSigner.sCert != SIZE_MAX ) { sSig.vTimestampChain = BuildChain( sSig.tTimestamp.sSigner.sCert, sSig.tTimestamp.vCerts ); }
			if ( sSig.sSigner.ui32DigestAlg == A::MX_OID_MD5 || sSig.ui32ImageDigestAlg == A::MX_OID_MD5 ) { sSig.vProblems.push_back( _DEC_WS_B85FA557_MD5_is_a_broken_digest_algorithm__Windows_does_not_accept_MD5_Authenticode_signatures_ ); }
			const size_t sIndex = m_vSignatures.size();
			m_vSignatures.push_back( std::move( sSig ) );
			m_vEntries[_sEntry].vSignatures.push_back( sIndex );
			for ( uint32_t ui32N : vNested ) { ParseSignedData( _sEntry, ui32N, sIndex, _ui32Depth + 1, _sNestedCounter ); }
		}
	}

	/**
	 * Builds a chain from embedded certificates.
	 *
	 * \param _sLeaf The first certificate.
	 * \param _vCandidates The certificates that may be used.
	 * \return Returns the chain (leaf first).
	 **/
	std::vector<size_t> CPeSignatures::BuildChain( size_t _sLeaf, const std::vector<size_t> &_vCandidates ) const {
		std::vector<size_t> vRet;
		if ( _sLeaf >= m_vCerts.size() ) { return vRet; }
		vRet.push_back( _sLeaf );
		while ( vRet.size() < 16 ) {
			const MX_CERT & cCur = m_vCerts[vRet.back()];
			if ( cCur.bSelfIssued ) { break; }
			size_t sBest = SIZE_MAX;
			for ( size_t sC : _vCandidates ) {
				if ( std::find( vRet.begin(), vRet.end(), sC ) != vRet.end() ) { continue; }
				const MX_CERT & cCand = m_vCerts[sC];
				if ( cCand.vSubjectRaw != cCur.vIssuerRaw ) { continue; }
				if ( cCur.vAki.size() && cCand.vSki.size() && cCur.vAki != cCand.vSki ) { continue; }
				sBest = sC;
				if ( VerifyWithKey( cCand, cCur.ui32SigAlg, A::MX_OID_UNKNOWN, cCur.vDer.data() + cCur.sTbsOffset, cCur.sTbsSize, cCur.vSignature ) == MX_S_PASS ) { break; }
			}
			if ( sBest == SIZE_MAX ) { break; }
			vRet.push_back( sBest );
		}
		return vRet;
	}

	/**
	 * Reads a catalog (.cat) file.
	 *
	 * \param _wsPath The path (for display).
	 * \param _pui8Data The file contents.
	 * \param _sSize The size of the file.
	 * \return Returns true if the file is a signed catalog.
	 **/
	bool CPeSignatures::LoadCatalog( const std::wstring &_wsPath, const uint8_t * _pui8Data, size_t _sSize ) {
		const MX_TRUST_HOOK thHook = m_thHook;
		(*this) = CPeSignatures();
		m_thHook = thHook;
		m_bCatalog = true;
		m_wsPath = _wsPath;
		m_ui64FileSize = _sSize;
		if ( !_pui8Data || !_sSize || _sSize > MX_MAX_TABLE ) { return false; }
		m_vCatalogData.assign( _pui8Data, _pui8Data + _sSize );
		MX_ENTRY eEntry;
		eEntry.ui64Offset = 0;
		eEntry.ui32Length = uint32_t( _sSize );
		eEntry.ui16Type = 2;
		eEntry.ui16Revision = 0x0200;
		eEntry.ui64Available = _sSize;
		eEntry.bParsed = eEntry.aTree.Parse( _pui8Data, _sSize, 0, 64, 2000000 );
		eEntry.ui64Encoded = eEntry.bParsed ? eEntry.aTree.EncodedSize( 0 ) : 0;
		if ( !eEntry.bParsed ) { eEntry.vProblems.push_back( _DEC_WS_519304A5_The_file_is_not_valid_ASN_1__ + eEntry.aTree.Error() ); }
		m_vEntries.push_back( std::move( eEntry ) );
		m_bPresent = true;
		if ( !m_vEntries[0].bParsed ) { return false; }
		size_t sNested = 0;
		ParseSignedData( 0, 0, SIZE_MAX, 0, sNested );
		if ( m_vSignatures.empty() ) { return false; }
		if ( m_vSignatures[0].ui32ContentType != A::MX_OID_CTL ) { m_vSignatures[0].vProblems.push_back( _DEC_WS_8C9619BE_The_content_is_not_a_certificate_trust_list__this_does_not_look_like_a_catalog_file_ ); }
		ParseCtl( 0 );
		return true;
	}

	/**
	 * Decodes the members of a catalog's certificate trust list.
	 *
	 * \param _sSignature The catalog signature.
	 **/
	void CPeSignatures::ParseCtl( size_t _sSignature ) {
		const MX_SIGNATURE & sSig = m_vSignatures[_sSignature];
		const CAsn1 & aTree = m_vEntries[sSig.sEntry].aTree;
		const uint32_t ui32Sd = aTree.Child( aTree.Child( sSig.ui32Node, 1 ), 0 );
		uint32_t ui32Ctl = aTree.Child( aTree.Child( aTree.Child( ui32Sd, 2 ), 1 ), 0 );
		if ( aTree.Is( ui32Ctl, A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) ) { ui32Ctl = aTree.Child( ui32Ctl, 0 ); }
		if ( !aTree.Is( ui32Ctl, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) { return; }
		uint32_t ui32Subjects = A::MX_NONE;
		for ( uint32_t ui32F = aTree.Child( ui32Ctl, 0 ); ui32F != A::MX_NONE; ui32F = aTree.Next( ui32F ) ) {
			if ( !aTree.Is( ui32F, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) ) { continue; }
			const uint32_t ui32First = aTree.Child( ui32F, 0 );
			if ( aTree.Is( ui32First, A::MX_CL_UNIVERSAL, A::MX_T_SEQUENCE ) && aTree.Is( aTree.Child( ui32First, 0 ), A::MX_CL_UNIVERSAL, A::MX_T_OCTET_STRING ) ) { ui32Subjects = ui32F; }
		}
		const std::wstring wsFileName = _DEC_WS_2CAD992E_File, wsOsAttr = _DEC_WS_B577FF37_OSAttr;
		for ( uint32_t ui32S = aTree.Child( ui32Subjects, 0 ); ui32S != A::MX_NONE && m_vMembers.size() < 500000; ui32S = aTree.Next( ui32S ) ) {
			MX_CATALOG_MEMBER cmMember;
			const uint32_t ui32Id = aTree.Child( ui32S, 0 );
			cmMember.vIdentifier = aTree.ContentBytes( ui32Id );
			bool bWide = cmMember.vIdentifier.size() >= 4 && (cmMember.vIdentifier.size() % 2) == 0;
			for ( size_t I = 1; I < cmMember.vIdentifier.size() && bWide; I += 2 ) { bWide = cmMember.vIdentifier[I] == 0 || (I + 1 == cmMember.vIdentifier.size()); }
			if ( bWide ) {
				for ( size_t I = 0; I + 1 < cmMember.vIdentifier.size(); I += 2 ) {
					const wchar_t wcC = wchar_t( cmMember.vIdentifier[I] | (uint16_t( cmMember.vIdentifier[I+1] ) << 8) );
					if ( wcC ) { cmMember.wsTag.push_back( wcC ); }
				}
			}
			else { cmMember.wsTag = CAsn1::Hex( cmMember.vIdentifier.data(), cmMember.vIdentifier.size() ); }
			for ( uint32_t ui32A = aTree.Child( aTree.Child( ui32S, 1 ), 0 ); ui32A != A::MX_NONE; ui32A = aTree.Next( ui32A ) ) {
				const uint32_t ui32Type = aTree.Oid( aTree.Child( ui32A, 0 ) );
				const uint32_t ui32V = aTree.Child( aTree.Child( ui32A, 1 ), 0 );
				if ( ui32Type == A::MX_OID_SPC_INDIRECT_DATA ) {
					cmMember.ui32SubjectType = aTree.Oid( aTree.Child( aTree.Child( ui32V, 0 ), 0 ) );
					const uint32_t ui32Di = aTree.Child( ui32V, 1 );
					cmMember.ui32DigestAlg = aTree.Oid( aTree.Child( aTree.Child( ui32Di, 0 ), 0 ) );
					cmMember.vDigest = aTree.ContentBytes( aTree.Child( ui32Di, 1 ) );
				}
				else if ( ui32Type == A::MX_OID_CAT_NAME_VALUE ) {
					const std::wstring wsName = aTree.String( aTree.Child( ui32V, 0 ) );
					const std::vector<uint8_t> vVal = aTree.ContentBytes( aTree.Child( ui32V, 2 ) );
					std::wstring wsValue;
					for ( size_t I = 0; I + 1 < vVal.size(); I += 2 ) {
						const wchar_t wcC = wchar_t( vVal[I] | (uint16_t( vVal[I+1] ) << 8) );
						if ( wcC ) { wsValue.push_back( wcC ); }
					}
					if ( wsName == wsFileName ) { cmMember.wsFile = wsValue; }
					else if ( wsName == wsOsAttr ) { cmMember.wsOsAttr = wsValue; }
				}
			}
			m_vMembers.push_back( std::move( cmMember ) );
		}
	}

	/**
	 * Verifies a signer's content digest and signature.
	 *
	 * \param _sSigner The signer.
	 * \param _vContent The signed content.
	 * \param _wsDetails Receives a description.
	 * \return Returns the state (MX_STATE).
	 **/
	uint8_t CPeSignatures::VerifySigner( const MX_SIGNER &_sSigner, const std::vector<uint8_t> &_vContent, std::wstring &_wsDetails ) const {
		if ( !_sSigner.bValid ) {
			_wsDetails = _DEC_WS_2FF2DBA1_The_SignerInfo_could_not_be_decoded_;
			return MX_S_FAIL;
		}
		if ( _sSigner.sCert >= m_vCerts.size() ) {
			_wsDetails = _DEC_WS_E0DD9DFD_The_signing_certificate_is_not_embedded__so_the_signature_value_cannot_be_checked_;
			return MX_S_UNKNOWN;
		}
		std::vector<uint8_t> vContentDigest;
		if ( !Digest( _sSigner.ui32DigestAlg, _vContent.data(), _vContent.size(), vContentDigest ) ) {
			_wsDetails = _DEC_WS_AC5AED31_The_signer___s_digest_algorithm_is_not_supported_;
			return MX_S_UNKNOWN;
		}
		const MX_CERT & cCert = m_vCerts[_sSigner.sCert];
		uint8_t ui8Sig = MX_S_UNKNOWN;
		if ( _sSigner.bSignedAttrs ) {
			if ( _sSigner.vMessageDigest != vContentDigest ) {
				_wsDetails = _DEC_WS_C4248910_The_messageDigest_attribute_does_not_match_the_signed_content_;
				return MX_S_FAIL;
			}
			if ( _sSigner.bAttrsIndefinite ) {
				_wsDetails = _DEC_WS_428C3543_The_signed_attributes_use_an_indefinite_length__so_the_signed_encoding_cannot_be_reproduced_;
				return MX_S_UNKNOWN;
			}
			ui8Sig = VerifyWithKey( cCert, _sSigner.ui32SigAlg, _sSigner.ui32DigestAlg, _sSigner.vSignedAttrs.data(), _sSigner.vSignedAttrs.size(), _sSigner.vSignature );
		}
		else { ui8Sig = VerifyWithKey( cCert, _sSigner.ui32SigAlg, _sSigner.ui32DigestAlg, _vContent.data(), _vContent.size(), _sSigner.vSignature ); }
		switch ( ui8Sig ) {
			case MX_S_PASS : { _wsDetails = _DEC_WS_1469851B_The_content_digest_matches_and_the_signature_verifies_with_the_signer___s_ + KeyText( cCert ) + _DEC_WS_87F36EA0__key_; break; }
			case MX_S_FAIL : { _wsDetails = _DEC_WS_A89990B8_The_signature_value_does_not_verify_with_the_signer___s_public_key_; break; }
			default : { _wsDetails = _DEC_WS_0349747D_The_signature_algorithm_or_key_type_is_not_supported_by_the_independent_verifier_; }
		}
		return ui8Sig;
	}

	/**
	 * Verifies a signature.  Thread-safe with respect to other const functions; reads the file through its own handle.
	 *
	 * \param _sSignature The signature.
	 * \param _sSettings The settings.
	 * \param _abCancel Set by another thread to stop.
	 * \return Returns the results.
	 **/
	CPeSignatures::MX_RESULTS CPeSignatures::Verify( size_t _sSignature, const MX_SETTINGS &_sSettings, const std::atomic<bool> &_abCancel ) const {
		MX_RESULTS rRes;
		rRes.ui32Policy = _sSettings.ui32Policy;
		rRes.ui32Revocation = _sSettings.ui32Revocation;
		rRes.i64VerifiedAt = Now();
		if ( _sSignature >= m_vSignatures.size() ) { return rRes; }
		const MX_SIGNATURE & sSig = m_vSignatures[_sSignature];
		const bool bIntegrity = _sSettings.ui32Policy == MX_P_INTEGRITY;
		auto fSet = [&]( uint32_t _ui32Check, uint8_t _ui8State, const std::wstring &_wsText ) {
			rRes.ui8States[_ui32Check] = _ui8State;
			rRes.wsDetails[_ui32Check] = _wsText;
		};

		if ( m_bCatalog ) { fSet( MX_CK_IMAGE_DIGEST, MX_S_ABSENT, _DEC_WS_40731F17_A_catalog_has_no_image_digest__its_members_are_matched_on_the_Catalogs_tab_ ); }
		else if ( !sSig.bPeImage ) { fSet( MX_CK_IMAGE_DIGEST, MX_S_UNKNOWN, _DEC_WS_925F5B82_The_signed_content_is_not_a_PE_image_digest_ ); }
		else if ( !DigestSize( sSig.ui32ImageDigestAlg ) ) { fSet( MX_CK_IMAGE_DIGEST, MX_S_UNKNOWN, _DEC_WS_D785CD85_The_image_digest_algorithm_is_not_supported_ ); }
		else {
			std::vector<uint8_t> vSpec;
			if ( !CalculateDigest( sSig.ui32ImageDigestAlg, false, vSpec, _abCancel ) ) {
				fSet( MX_CK_IMAGE_DIGEST, MX_S_UNKNOWN, _abCancel ? _DEC_WS_4470437A_Cancelled_ : _DEC_WS_160C0446_The_file_could_not_be_read_to_calculate_the_digest_ );
			}
			else {
				rRes.vCalculated = vSpec;
				rRes.bCalculated = true;
				if ( vSpec == sSig.vImageDigest ) { fSet( MX_CK_IMAGE_DIGEST, MX_S_PASS, _DEC_WS_DA3A4E7A_The_calculated_Authenticode_digest_matches_the_recorded_digest_ ); }
				else {
					std::vector<uint8_t> vContig;
					if ( CalculateDigest( sSig.ui32ImageDigestAlg, true, vContig, _abCancel ) && vContig == sSig.vImageDigest ) {
						rRes.vCalculated = vContig;
						rRes.bContiguousMatch = true;
						fSet( MX_CK_IMAGE_DIGEST, MX_S_PASS, _DEC_WS_17B5DB3C_The_digest_matches_when_bytes_between_sections_are_hashed__the_contiguous_procedure_used_by_signing_tools___not_with_the_specification___s_section_by_section_procedure_ );
					}
					else { fSet( MX_CK_IMAGE_DIGEST, MX_S_FAIL, _DEC_WS_78DD38F7_The_file___s_calculated_digest_no_longer_matches_the_recorded_digest__the_file_was_modified_after_it_was_signed_ ); }
				}
			}
		}
		if ( _abCancel ) { return rRes; }

		{
			std::wstring wsText;
			const uint8_t ui8State = VerifySigner( sSig.sSigner, sSig.vContent, wsText );
			fSet( MX_CK_CMS_SIGNATURE, ui8State, wsText );
		}

		const MX_TIMESTAMP & tTs = sSig.tTimestamp;
		if ( tTs.ui8Type == MX_TS_NONE ) {
			fSet( MX_CK_TIMESTAMP, MX_S_ABSENT, sSig.sSigner.bSigningTime ? _DEC_WS_80DB427C_No_timestamp___The_signer___s_signingTime_attribute_is_not_a_trusted_timestamp_ : _DEC_WS_B8DFE64E_No_timestamp_ );
		}
		else {
			std::wstring wsText;
			uint8_t ui8State = MX_S_UNKNOWN;
			if ( tTs.ui8Type == MX_TS_LEGACY ) { ui8State = VerifySigner( tTs.sSigner, sSig.sSigner.vSignature, wsText ); }
			else {
				std::vector<uint8_t> vBound;
				if ( !Digest( tTs.ui32DigestAlg, sSig.sSigner.vSignature.data(), sSig.sSigner.vSignature.size(), vBound ) ) {
					wsText = _DEC_WS_C78337FC_The_message_imprint_algorithm_is_not_supported_;
				}
				else if ( vBound != tTs.vImprint ) {
					ui8State = MX_S_FAIL;
					wsText = _DEC_WS_4E0EDEAD_The_message_imprint_does_not_match_the_signer___s_signature_value__the_timestamp_is_not_bound_to_this_signature_;
				}
				else { ui8State = VerifySigner( tTs.sSigner, tTs.vContent, wsText ); }
			}
			if ( ui8State == MX_S_PASS ) {
				wsText = _DEC_WS_B3E1E23D_The_timestamp_is_bound_to_the_signature_value_and_the_authority___s_signature_verifies_;
				if ( tTs.sSigner.sCert < m_vCerts.size() ) {
					const MX_CERT & cTsa = m_vCerts[tTs.sSigner.sCert];
					const bool bStamp = !cTsa.bEku || std::find( cTsa.vEku.begin(), cTsa.vEku.end(), uint32_t( A::MX_OID_EKU_TIME_STAMPING ) ) != cTsa.vEku.end() ||
						std::find( cTsa.vEku.begin(), cTsa.vEku.end(), uint32_t( A::MX_OID_EKU_MS_TIMESTAMP ) ) != cTsa.vEku.end();
					if ( !bStamp ) {
						ui8State = MX_S_FAIL;
						wsText = _DEC_WS_1311AACD_The_timestamp_verifies__but_the_authority___s_certificate_is_not_valid_for_time_stamping_;
					}
					else if ( tTs.bTime && (tTs.i64Time < cTsa.i64NotBefore || tTs.i64Time > cTsa.i64NotAfter) ) {
						ui8State = MX_S_FAIL;
						wsText = _DEC_WS_AE214D51_The_timestamp_time_is_outside_the_authority_certificate___s_validity_period_;
					}
				}
			}
			else if ( ui8State == MX_S_FAIL && wsText.find( _DEC_WS_E4DC41B7_imprint ) == std::wstring::npos ) { wsText = _DEC_WS_B1076DD7_The_timestamp_authority___s_signature_is_invalid__ + wsText; }
			fSet( MX_CK_TIMESTAMP, ui8State, wsText );
		}
		const bool bTsValid = rRes.ui8States[MX_CK_TIMESTAMP] == MX_S_PASS && tTs.bTime;
		const int64_t i64Now = Now();
		const int64_t i64Ref = bTsValid ? tTs.i64Time : i64Now;

		rRes.vChain = sSig.vChain;
		rRes.vTimestampChain = sSig.vTimestampChain;
		{
			bool bLinksOk = true, bRoot = false;
			std::wstring wsBroken;
			for ( size_t I = 0; I < sSig.vChain.size(); ++I ) {
				const MX_CERT & cCert = m_vCerts[sSig.vChain[I]];
				const MX_CERT * pcIssuer = (I + 1 < sSig.vChain.size()) ? &m_vCerts[sSig.vChain[I+1]] : (cCert.bSelfIssued ? &cCert : nullptr);
				if ( !pcIssuer ) { break; }
				const uint8_t ui8Link = VerifyWithKey( (*pcIssuer), cCert.ui32SigAlg, A::MX_OID_UNKNOWN, cCert.vDer.data() + cCert.sTbsOffset, cCert.sTbsSize, cCert.vSignature );
				if ( ui8Link == MX_S_FAIL ) {
					bLinksOk = false;
					wsBroken = cCert.wsSubjectName;
					break;
				}
				if ( ui8Link == MX_S_UNKNOWN ) { bLinksOk = false; }
				if ( pcIssuer == &cCert ) { bRoot = true; }
			}
			if ( sSig.vChain.empty() ) { fSet( MX_CK_CERT_CHAIN, MX_S_UNKNOWN, _DEC_WS_D1A9415C_There_is_no_signing_certificate_to_build_a_chain_from_ ); }
			else if ( !wsBroken.empty() ) { fSet( MX_CK_CERT_CHAIN, MX_S_FAIL, _DEC_WS_EBB8AE1C_The_signature_on_ + wsBroken + _DEC_WS_4E66AB0D____s_certificate_does_not_verify_with_its_issuer___s_key_ ); }
			else if ( bIntegrity ) {
				if ( bLinksOk && bRoot ) { fSet( MX_CK_CERT_CHAIN, MX_S_PASS, _DEC_WS_8053A58F_Every_link_verifies_up_to_a_self_signed_root___Trust_was_not_evaluated_ ); }
				else { fSet( MX_CK_CERT_CHAIN, MX_S_UNKNOWN, _DEC_WS_27387104_The_embedded_certificates_do_not_reach_a_self_signed_root__so_the_chain_could_not_be_completed_ ); }
			}
			else if ( bLinksOk && bRoot ) { fSet( MX_CK_CERT_CHAIN, MX_S_UNKNOWN, _DEC_WS_E887493B_The_embedded_chain_verifies_to_a_self_signed_root__but_a_root_included_in_a_signature_is_not_automatically_trusted__it_must_be_checked_against_a_certificate_store_ ); }
			else { fSet( MX_CK_CERT_CHAIN, MX_S_UNKNOWN, _DEC_WS_AF6DBAA6_The_embedded_certificates_do_not_reach_a_root__the_chain_must_be_completed_from_a_certificate_store_ ); }
		}

		{
			std::wstring wsBad;
			bool bNotYet = false;
			bool bExpiredNow = false;
			for ( size_t sC : sSig.vChain ) {
				const MX_CERT & cCert = m_vCerts[sC];
				if ( i64Ref < cCert.i64NotBefore || i64Ref > cCert.i64NotAfter ) {
					if ( wsBad.empty() ) { wsBad = cCert.wsSubjectName; }
					bNotYet = bNotYet || i64Ref < cCert.i64NotBefore;
				}
				bExpiredNow = bExpiredNow || i64Now > cCert.i64NotAfter;
			}
			if ( sSig.vChain.empty() ) { fSet( MX_CK_CERT_VALIDITY, MX_S_UNKNOWN, _DEC_WS_5F574094_There_are_no_certificates_to_check_ ); }
			else if ( wsBad.size() ) {
				if ( bNotYet ) { fSet( MX_CK_CERT_VALIDITY, MX_S_FAIL, wsBad + (bTsValid ? _DEC_WS_91038CCE____s_certificate_was_not_yet_valid_at_the_timestamp_ : _DEC_WS_1761F5ED____s_certificate_is_not_yet_valid_) ); }
				else { fSet( MX_CK_CERT_VALIDITY, MX_S_FAIL, wsBad + (bTsValid ? _DEC_WS_CE2A37B8____s_certificate_had_expired_at_the_timestamp_ : _DEC_WS_6A3F35CE____s_certificate_has_expired_and_there_is_no_valid_timestamp_) ); }
			}
			else if ( bTsValid && bExpiredNow ) { fSet( MX_CK_CERT_VALIDITY, MX_S_PASS, _DEC_WS_98D1E52C_A_certificate_has_expired_since__but_every_certificate_was_valid_at_the_trusted_timestamp_ ); }
			else { fSet( MX_CK_CERT_VALIDITY, MX_S_PASS, bTsValid ? _DEC_WS_2B771BD8_Every_certificate_was_valid_at_the_timestamp_ : _DEC_WS_3F64CF5F_Every_certificate_is_valid_now_ ); }
		}

		if ( bIntegrity ) { fSet( MX_CK_SIGNING_POLICY, MX_S_SKIPPED, _DEC_WS_2494C619_Not_evaluated__the_policy_checks_cryptographic_integrity_only_ ); }
		else if ( sSig.sSigner.sCert >= m_vCerts.size() ) { fSet( MX_CK_SIGNING_POLICY, MX_S_UNKNOWN, _DEC_WS_BBE077A3_The_signing_certificate_is_not_embedded_ ); }
		else {
			const MX_CERT & cSigner = m_vCerts[sSig.sSigner.sCert];
			const bool bCode = !cSigner.bEku || std::find( cSigner.vEku.begin(), cSigner.vEku.end(), uint32_t( A::MX_OID_EKU_CODE_SIGNING ) ) != cSigner.vEku.end() ||
				std::find( cSigner.vEku.begin(), cSigner.vEku.end(), uint32_t( A::MX_OID_EKU_ANY ) ) != cSigner.vEku.end();
			const bool bDigital = !cSigner.bKeyUsage || (cSigner.ui16KeyUsage & 1);
			if ( !bCode && m_bCatalog ) { fSet( MX_CK_SIGNING_POLICY, MX_S_UNKNOWN, _DEC_WS_027536EA_The_catalog_signer_uses_Windows_specific_key_usages__the_catalog_policy_requires_Windows_to_evaluate_ ); }
			else if ( !bCode ) { fSet( MX_CK_SIGNING_POLICY, MX_S_FAIL, _DEC_WS_73241914_The_signing_certificate___s_extended_key_usage_does_not_include_code_signing_ ); }
			else if ( !bDigital ) { fSet( MX_CK_SIGNING_POLICY, MX_S_FAIL, _DEC_WS_B8AD9BD8_The_signing_certificate___s_key_usage_does_not_allow_digital_signatures_ ); }
			else if ( sSig.sSigner.ui32DigestAlg == A::MX_OID_MD5 || sSig.ui32ImageDigestAlg == A::MX_OID_MD5 ) { fSet( MX_CK_SIGNING_POLICY, MX_S_FAIL, _DEC_WS_910B30C0_Windows_rejects_MD5_Authenticode_signatures_ ); }
			else if ( _sSettings.ui32Policy == MX_P_KERNEL ) { fSet( MX_CK_SIGNING_POLICY, MX_S_UNKNOWN, _DEC_WS_B0746AC9_Key_usage_permits_code_signing__the_kernel_mode_policy__Microsoft_rooted_or_cross_signed_chains__requires_Windows_to_evaluate_ ); }
			else { fSet( MX_CK_SIGNING_POLICY, MX_S_PASS, _DEC_WS_EF25A174_The_signing_certificate_permits_code_signing_ ); }
		}

		if ( bIntegrity ) { fSet( MX_CK_REVOCATION, MX_S_SKIPPED, _DEC_WS_2494C619_Not_evaluated__the_policy_checks_cryptographic_integrity_only_ ); }
		else if ( _sSettings.ui32Revocation == MX_RV_NONE ) { fSet( MX_CK_REVOCATION, MX_S_SKIPPED, _DEC_WS_1EA650FB_Skipped__revocation_checking_is_turned_off_ ); }
		else { fSet( MX_CK_REVOCATION, MX_S_UNKNOWN, _DEC_WS_AB036FED_Revocation_information_is_not_available_to_the_independent_verifier_ ); }

		if ( m_thHook && !bIntegrity && !_abCancel ) {
			try {
				m_thHook( (*this), _sSignature, _sSettings, rRes );
			}
			catch ( ... ) {}
		}

		bool bFail = false, bUnknown = false;
		for ( uint32_t I = 0; I < MX_CK_TOTAL; ++I ) {
			bFail = bFail || rRes.ui8States[I] == MX_S_FAIL;
			bUnknown = bUnknown || rRes.ui8States[I] == MX_S_UNKNOWN;
		}
		if ( bFail ) {
			rRes.ui8Status = MX_ST_FAILED;
			for ( uint32_t I = 0; I < MX_CK_TOTAL; ++I ) {
				if ( rRes.ui8States[I] == MX_S_FAIL ) {
					rRes.wsSummary = CheckName( I ) + _DEC_WS_716526C2__failed__ + rRes.wsDetails[I];
					break;
				}
			}
		}
		else if ( bIntegrity ) {
			const bool bCore = rRes.ui8States[MX_CK_CMS_SIGNATURE] == MX_S_PASS && (rRes.ui8States[MX_CK_IMAGE_DIGEST] == MX_S_PASS || rRes.ui8States[MX_CK_IMAGE_DIGEST] == MX_S_ABSENT);
			rRes.ui8Status = bCore ? MX_ST_INTEGRITY : MX_ST_WARNING;
			rRes.wsSummary = bCore ? _DEC_WS_E0E44740_Cryptographically_intact__publisher_trust_was_not_evaluated_ : _DEC_WS_9FCB1195_Integrity_could_not_be_fully_established_;
		}
		else if ( bUnknown ) {
			rRes.ui8Status = MX_ST_WARNING;
			for ( uint32_t I = 0; I < MX_CK_TOTAL; ++I ) {
				if ( rRes.ui8States[I] == MX_S_UNKNOWN ) {
					rRes.wsSummary = CheckName( I ) + _DEC_WS_D90F3782__is_incomplete__ + rRes.wsDetails[I];
					break;
				}
			}
		}
		else {
			rRes.ui8Status = MX_ST_PASSED;
			rRes.wsSummary = rRes.ui8States[MX_CK_TIMESTAMP] == MX_S_ABSENT ? _DEC_WS_24F255EA_Passed__no_timestamp__the_signature_becomes_invalid_when_the_certificate_expires__ : _DEC_WS_29B2D5FC_Passed_;
		}
		return rRes;
	}

	/**
	 * Stores verification results.
	 *
	 * \param _sSignature The signature.
	 * \param _rResults The results.
	 **/
	void CPeSignatures::SetResults( size_t _sSignature, const MX_RESULTS &_rResults ) {
		if ( _sSignature < m_vSignatures.size() ) { m_vSignatures[_sSignature].rResults = _rResults; }
	}

	/**
	 * Clears every verification result.
	 **/
	void CPeSignatures::ClearResults() {
		for ( auto & aSig : m_vSignatures ) { aSig.rResults = MX_RESULTS(); }
	}

	/**
	 * Gets a certificate of a chain, including certificates found by the trust hook.
	 *
	 * \param _rResults The results that hold extra certificates.
	 * \param _sIndex The index (indices at or above Certificates().size() refer to _rResults.vExtraCerts).
	 * \return Returns the certificate, or nullptr.
	 **/
	const CPeSignatures::MX_CERT * CPeSignatures::ChainCert( const MX_RESULTS &_rResults, size_t _sIndex ) const {
		if ( _sIndex < m_vCerts.size() ) { return &m_vCerts[_sIndex]; }
		const size_t sExtra = _sIndex - m_vCerts.size();
		return sExtra < _rResults.vExtraCerts.size() ? &_rResults.vExtraCerts[sExtra] : nullptr;
	}

	/**
	 * Builds the coverage regions.
	 **/
	void CPeSignatures::BuildRegions() {
		m_vRegions.clear();
		if ( m_bCatalog || !m_ui64FileSize ) { return; }
		const uint64_t ui64End = m_ui64FileSize;
		const uint64_t ui64TableStart = (m_bPresent && m_ui64TableOffset < ui64End) ? m_ui64TableOffset : ui64End;
		const uint64_t ui64TableEnd = (m_bPresent && m_ui64TableOffset < ui64End) ? std::min( ui64End, m_ui64TableOffset + m_ui64TableSize ) : ui64End;
		std::vector<std::pair<uint64_t, uint64_t>> vSorted;
		uint64_t ui64Sum = m_ui64Headers;
		for ( auto & aS : m_vSections ) {
			if ( !aS.second ) { continue; }
			vSorted.push_back( aS );
			ui64Sum += aS.second;
		}
		std::sort( vSorted.begin(), vSorted.end() );
		const uint64_t ui64TableBytes = ui64TableEnd - ui64TableStart;
		const uint64_t ui64Extra = ui64End > ui64Sum + ui64TableBytes ? ui64End - ui64Sum - ui64TableBytes : 0;
		std::vector<uint64_t> vCuts = { 0, ui64End, m_ui64Headers, ui64TableStart, ui64TableEnd };
		if ( m_ui64Checksum + 4 <= m_ui64Headers ) {
			vCuts.push_back( m_ui64Checksum );
			vCuts.push_back( m_ui64Checksum + 4 );
		}
		if ( m_bDirEntry && m_ui64DirEntry + 8 <= m_ui64Headers ) {
			vCuts.push_back( m_ui64DirEntry );
			vCuts.push_back( m_ui64DirEntry + 8 );
		}
		for ( auto & aS : vSorted ) {
			vCuts.push_back( std::min( aS.first, ui64End ) );
			vCuts.push_back( std::min( aS.first + aS.second, ui64End ) );
		}
		if ( ui64Extra ) {
			vCuts.push_back( std::min( ui64Sum, ui64End ) );
			vCuts.push_back( std::min( ui64Sum + ui64Extra, ui64End ) );
		}
		std::sort( vCuts.begin(), vCuts.end() );
		vCuts.erase( std::unique( vCuts.begin(), vCuts.end() ), vCuts.end() );
		uint64_t ui64LastSection = m_ui64Headers;
		for ( auto & aS : vSorted ) { ui64LastSection = std::max( ui64LastSection, std::min( aS.first + aS.second, ui64End ) ); }
		for ( size_t I = 0; I + 1 < vCuts.size(); ++I ) {
			const uint64_t ui64A = vCuts[I], ui64B = vCuts[I+1];
			if ( ui64A >= ui64B || ui64A >= ui64End ) { continue; }
			MX_REGION rReg;
			rReg.ui64Offset = ui64A;
			rReg.ui64Size = ui64B - ui64A;
			const bool bChecksum = m_ui64Checksum + 4 <= m_ui64Headers && ui64A >= m_ui64Checksum && ui64A < m_ui64Checksum + 4;
			const bool bDirEntry = m_bDirEntry && m_ui64DirEntry + 8 <= m_ui64Headers && ui64A >= m_ui64DirEntry && ui64A < m_ui64DirEntry + 8;
			const bool bTable = ui64A >= ui64TableStart && ui64A < ui64TableEnd;
			size_t sSection = SIZE_MAX;
			for ( size_t S = 0; S < m_vSections.size() && sSection == SIZE_MAX; ++S ) {
				if ( m_vSections[S].second && ui64A >= m_vSections[S].first && ui64A < m_vSections[S].first + m_vSections[S].second ) { sSection = S; }
			}
			const bool bInExtra = ui64Extra && ui64A >= ui64Sum && ui64A < ui64Sum + ui64Extra;
			if ( bChecksum ) { rReg.ui8Kind = MX_RK_CHECKSUM; }
			else if ( bDirEntry ) { rReg.ui8Kind = MX_RK_SECURITY_ENTRY; }
			else if ( bTable ) { rReg.ui8Kind = MX_RK_CERT_TABLE; }
			else if ( ui64A < m_ui64Headers ) { rReg.ui8Kind = MX_RK_HEADERS; }
			else if ( sSection != SIZE_MAX ) {
				rReg.ui8Kind = MX_RK_SECTION;
				rReg.sSection = sSection;
			}
			else if ( ui64A >= ui64TableEnd && m_bPresent ) { rReg.ui8Kind = MX_RK_AFTER_TABLE; }
			else if ( ui64A >= ui64LastSection ) { rReg.ui8Kind = MX_RK_EXTRA; }
			else { rReg.ui8Kind = MX_RK_GAP; }
			const bool bExcluded = bChecksum || bDirEntry || bTable;
			rReg.bHashed = !bExcluded && (ui64A < m_ui64Headers || sSection != SIZE_MAX || bInExtra);
			rReg.bHashedContiguous = !bExcluded;
			if ( m_vRegions.size() && m_vRegions.back().ui8Kind == rReg.ui8Kind && m_vRegions.back().sSection == rReg.sSection && m_vRegions.back().bHashed == rReg.bHashed &&
				m_vRegions.back().bHashedContiguous == rReg.bHashedContiguous && m_vRegions.back().ui64Offset + m_vRegions.back().ui64Size == ui64A ) {
				m_vRegions.back().ui64Size += rReg.ui64Size;
			}
			else { m_vRegions.push_back( rReg ); }
		}
	}

	/**
	 * Calculates the Authenticode digest of the PE file.
	 *
	 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
	 * \param _bContiguous True to hash everything except the excluded fields and the certificate table; false for the specification procedure.
	 * \param _vDigest Receives the digest.
	 * \param _abCancel Set by another thread to stop.
	 * \return Returns true if the digest was calculated.
	 **/
	bool CPeSignatures::CalculateDigest( uint32_t _ui32Alg, bool _bContiguous, std::vector<uint8_t> &_vDigest, const std::atomic<bool> &_abCancel ) const {
		_vDigest.clear();
		if ( m_bCatalog || m_wsPath.empty() || !m_ui64FileSize ) { return false; }
		CDigester dDig;
		if ( !dDig.Init( _ui32Alg ) ) { return false; }
		const uint64_t ui64End = m_ui64FileSize;
		const uint64_t ui64TableStart = (m_bPresent && m_ui64TableOffset < ui64End) ? m_ui64TableOffset : ui64End;
		const uint64_t ui64TableEnd = (m_bPresent && m_ui64TableOffset < ui64End) ? std::min( ui64End, m_ui64TableOffset + m_ui64TableSize ) : ui64End;
		std::vector<std::pair<uint64_t, uint64_t>> vRanges;
		auto fAdd = [&]( uint64_t _ui64A, uint64_t _ui64B ) {
			_ui64B = std::min( _ui64B, ui64End );
			if ( _ui64A < _ui64B ) { vRanges.push_back( { _ui64A, _ui64B } ); }
		};
		std::vector<uint64_t> vSkip;
		const uint64_t ui64Headers = std::max<uint64_t>( m_ui64Headers, std::max( m_ui64Checksum + 4, m_bDirEntry ? m_ui64DirEntry + 8 : 0 ) );
		{
			uint64_t ui64P = 0;
			std::vector<std::pair<uint64_t, uint64_t>> vEx;
			vEx.push_back( { m_ui64Checksum, m_ui64Checksum + 4 } );
			if ( m_bDirEntry ) { vEx.push_back( { m_ui64DirEntry, m_ui64DirEntry + 8 } ); }
			std::sort( vEx.begin(), vEx.end() );
			for ( auto & aE : vEx ) {
				fAdd( ui64P, aE.first );
				ui64P = std::max( ui64P, aE.second );
			}
			fAdd( ui64P, _bContiguous ? ui64TableStart : ui64Headers );
			if ( _bContiguous ) { fAdd( ui64TableEnd, ui64End ); }
		}
		if ( !_bContiguous ) {
			std::vector<std::pair<uint64_t, uint64_t>> vSorted;
			uint64_t ui64Sum = ui64Headers;
			for ( auto & aS : m_vSections ) {
				if ( !aS.second ) { continue; }
				vSorted.push_back( aS );
				ui64Sum += aS.second;
			}
			std::sort( vSorted.begin(), vSorted.end() );
			for ( auto & aS : vSorted ) { fAdd( aS.first, aS.first + aS.second ); }
			const uint64_t ui64TableBytes = ui64TableEnd - ui64TableStart;
			if ( ui64End > ui64Sum + ui64TableBytes ) { fAdd( ui64Sum, ui64End - ui64TableBytes ); }
		}
		CFile fFile;
		if ( !fFile.OpenFile( m_wsPath.c_str(), TRUE ) ) { return false; }
		std::vector<uint8_t> vBuffer( 1024 * 1024 );
		for ( auto & aR : vRanges ) {
			if ( fFile.MovePointerTo( aR.first ) != aR.first ) { return false; }
			uint64_t ui64Left = aR.second - aR.first;
			while ( ui64Left ) {
				if ( _abCancel ) { return false; }
				const DWORD dwWant = DWORD( std::min<uint64_t>( ui64Left, vBuffer.size() ) );
				const DWORD dwGot = fFile.Read( vBuffer.data(), dwWant );
				if ( dwGot != dwWant ) { return false; }
				dDig.Update( vBuffer.data(), dwGot );
				ui64Left -= dwGot;
			}
		}
		dDig.Final( _vDigest );
		return true;
	}

	/**
	 * Finds catalog members that match the PE file.
	 *
	 * \param _csCatalog The catalog (loaded with LoadCatalog()).
	 * \param _abCancel Set by another thread to stop.
	 * \param _vDigests Receives the PE file's digests that were calculated (algorithm, digest).
	 * \return Returns the indices of the matching members.
	 **/
	std::vector<size_t> CPeSignatures::MatchCatalog( const CPeSignatures &_csCatalog, const std::atomic<bool> &_abCancel, std::vector<std::pair<uint32_t, std::vector<uint8_t>>> &_vDigests ) const {
		std::vector<size_t> vRet;
		_vDigests.clear();
		std::vector<uint32_t> vAlgs;
		for ( auto & aM : _csCatalog.CatalogMembers() ) {
			if ( DigestSize( aM.ui32DigestAlg ) && std::find( vAlgs.begin(), vAlgs.end(), aM.ui32DigestAlg ) == vAlgs.end() ) { vAlgs.push_back( aM.ui32DigestAlg ); }
		}
		if ( vAlgs.empty() ) { vAlgs = { A::MX_OID_SHA256, A::MX_OID_SHA1 }; }
		for ( uint32_t ui32Alg : vAlgs ) {
			for ( int I = 0; I < 2; ++I ) {
				std::vector<uint8_t> vD;
				if ( CalculateDigest( ui32Alg, I == 1, vD, _abCancel ) ) { _vDigests.push_back( { ui32Alg, vD } ); }
				if ( _abCancel ) { return vRet; }
			}
		}
		const auto & vMembers = _csCatalog.CatalogMembers();
		for ( size_t I = 0; I < vMembers.size(); ++I ) {
			for ( auto & aD : _vDigests ) {
				const bool bDigest = vMembers[I].ui32DigestAlg == aD.first && vMembers[I].vDigest == aD.second;
				const bool bId = vMembers[I].vIdentifier == aD.second || vMembers[I].wsTag == CAsn1::Hex( aD.second.data(), aD.second.size() );
				if ( bDigest || bId ) {
					vRet.push_back( I );
					break;
				}
			}
		}
		return vRet;
	}

	/**
	 * Gets the raw-byte categories of part of an entry.
	 *
	 * \param _sEntry The entry.
	 * \param _ui64Start The offset within the entry (0 = the WIN_CERTIFICATE header).
	 * \param _sCount The number of bytes.
	 * \return Returns one MX_BYTE_KIND per byte.
	 **/
	std::vector<uint8_t> CPeSignatures::ByteKinds( size_t _sEntry, uint64_t _ui64Start, size_t _sCount ) const {
		std::vector<uint8_t> vRet( _sCount, MX_BK_SIGNED_DATA );
		if ( _sEntry >= m_vEntries.size() ) { return vRet; }
		const MX_ENTRY & eEntry = m_vEntries[_sEntry];
		const uint64_t ui64Header = m_bCatalog ? 0 : 8;
		auto fMark = [&]( uint64_t _ui64A, uint64_t _ui64Size, uint8_t _ui8Kind ) {
			const uint64_t ui64A = std::max( _ui64A, _ui64Start );
			const uint64_t ui64B = std::min( _ui64A + _ui64Size, _ui64Start + _sCount );
			for ( uint64_t I = ui64A; I < ui64B; ++I ) { vRet[size_t( I - _ui64Start )] = _ui8Kind; }
		};
		fMark( 0, ui64Header, MX_BK_HEADER );
		const uint64_t ui64PayEnd = ui64Header + eEntry.ui64Encoded;
		fMark( ui64PayEnd, uint64_t( -1 ) / 2, MX_BK_PADDING );
		if ( eEntry.ui64Trailing ) {
			const std::vector<uint8_t> vBytes = EntryBytes( _sEntry, std::max( _ui64Start, ui64PayEnd ), _sCount );
			for ( size_t I = 0; I < vBytes.size(); ++I ) {
				const uint64_t ui64Off = std::max( _ui64Start, ui64PayEnd ) + I;
				if ( vBytes[I] && ui64Off < ui64Header + eEntry.ui64Available ) { fMark( ui64Off, 1, MX_BK_TRAILING ); }
			}
		}
		static const uint8_t s_ui8Order[] = { MX_BK_SIGNER, MX_BK_SIGNED_ATTR, MX_BK_UNSIGNED_ATTR, MX_BK_CERTIFICATE, MX_BK_NESTED, MX_BK_TIMESTAMP };
		for ( uint8_t ui8Kind : s_ui8Order ) {
			for ( auto & aR : eEntry.vRanges ) {
				if ( aR.ui8Kind == ui8Kind ) { fMark( ui64Header + aR.ui64Start, aR.ui64Size, ui8Kind ); }
			}
		}
		const auto & vNodes = eEntry.aTree.Nodes();
		for ( size_t I = 0; I < vNodes.size(); ++I ) {
			const uint64_t ui64A = ui64Header + vNodes[I].ui64Offset;
			if ( ui64A >= _ui64Start + _sCount ) { continue; }
			const uint64_t ui64Enc = vNodes[I].ui32Header + vNodes[I].ui64Length + (vNodes[I].bIndefinite ? 2 : 0);
			if ( ui64A + ui64Enc <= _ui64Start ) { continue; }
			fMark( ui64A, vNodes[I].ui32Header, MX_BK_TAG );
			if ( vNodes[I].bIndefinite ) { fMark( ui64A + vNodes[I].ui32Header + vNodes[I].ui64Length, 2, MX_BK_TAG ); }
			if ( vNodes[I].ui8Class == A::MX_CL_UNIVERSAL && vNodes[I].ui32Tag == A::MX_T_OID ) { fMark( ui64A + vNodes[I].ui32Header, vNodes[I].ui64Length, MX_BK_OID ); }
		}
		return vRet;
	}

	/**
	 * Reads bytes of an entry from the file.
	 *
	 * \param _sEntry The entry.
	 * \param _ui64Start The offset within the entry.
	 * \param _sCount The number of bytes.
	 * \return Returns the bytes that could be read.
	 **/
	std::vector<uint8_t> CPeSignatures::EntryBytes( size_t _sEntry, uint64_t _ui64Start, size_t _sCount ) const {
		std::vector<uint8_t> vRet;
		if ( _sEntry >= m_vEntries.size() || !_sCount ) { return vRet; }
		const MX_ENTRY & eEntry = m_vEntries[_sEntry];
		if ( m_bCatalog ) {
			if ( _ui64Start >= m_vCatalogData.size() ) { return vRet; }
			const size_t sN = size_t( std::min<uint64_t>( _sCount, m_vCatalogData.size() - _ui64Start ) );
			return std::vector<uint8_t>( m_vCatalogData.begin() + size_t( _ui64Start ), m_vCatalogData.begin() + size_t( _ui64Start ) + sN );
		}
		const uint64_t ui64EntryEnd = std::min<uint64_t>( eEntry.ui64Offset + ((uint64_t( eEntry.ui32Length ) + 7) & ~7ULL), m_ui64FileSize );
		const uint64_t ui64A = eEntry.ui64Offset + _ui64Start;
		if ( ui64A >= ui64EntryEnd ) { return vRet; }
		const size_t sN = size_t( std::min<uint64_t>( _sCount, ui64EntryEnd - ui64A ) );
		ReadAt( m_wsPath, ui64A, sN, vRet );
		return vRet;
	}

	/**
	 * Gets the encoded PKCS #7 object of an entry (without padding).
	 *
	 * \param _sEntry The entry.
	 * \return Returns the bytes.
	 **/
	std::vector<uint8_t> CPeSignatures::Pkcs7( size_t _sEntry ) const {
		if ( _sEntry >= m_vEntries.size() || !m_vEntries[_sEntry].bParsed ) { return std::vector<uint8_t>(); }
		return m_vEntries[_sEntry].aTree.Encoding( 0 );
	}

	/**
	 * Gets the issues.
	 *
	 * \return Returns structural and verification issues.
	 **/
	std::vector<CPeSignatures::MX_ISSUE> CPeSignatures::Issues() const {
		std::vector<MX_ISSUE> vRet = m_vTableIssues;
		auto fAdd = [&]( uint8_t _ui8Severity, uint8_t _ui8Kind, const std::wstring &_wsText, bool _bOffset, uint64_t _ui64Offset, size_t _sEntry, size_t _sSig ) {
			MX_ISSUE iIssue;
			iIssue.ui8Severity = _ui8Severity;
			iIssue.ui8Kind = _ui8Kind;
			iIssue.wsText = _wsText;
			iIssue.bOffset = _bOffset;
			iIssue.ui64Offset = _ui64Offset;
			iIssue.sEntry = _sEntry;
			iIssue.sSignature = _sSig;
			vRet.push_back( iIssue );
		};
		for ( size_t E = 0; E < m_vEntries.size(); ++E ) {
			const MX_ENTRY & eEntry = m_vEntries[E];
			const std::wstring wsPrefix = _DEC_WS_BEEE9AD2_Entry_ + Dec( E + 1 ) + _DEC_WS_5F1EEC4E___;
			if ( !eEntry.bAligned ) { fAdd( MX_SV_WARNING, MX_IK_STRUCTURE, wsPrefix + _DEC_WS_87D3C050_the_entry_does_not_start_on_an_8_byte_boundary_, !m_bCatalog, eEntry.ui64Offset, E, SIZE_MAX ); }
			for ( auto & aP : eEntry.vProblems ) { fAdd( MX_SV_ERROR, MX_IK_STRUCTURE, wsPrefix + aP, !m_bCatalog, eEntry.ui64Offset, E, SIZE_MAX ); }
			if ( eEntry.ui16Type == 2 && eEntry.bParsed && eEntry.vSignatures.empty() ) { fAdd( MX_SV_ERROR, MX_IK_STRUCTURE, wsPrefix + _DEC_WS_24152ADF_no_signature_could_be_decoded_, !m_bCatalog, eEntry.ui64Offset, E, SIZE_MAX ); }
		}
		for ( size_t S = 0; S < m_vSignatures.size(); ++S ) {
			const MX_SIGNATURE & sSig = m_vSignatures[S];
			const std::wstring wsPrefix = sSig.wsPath + _DEC_WS_5F1EEC4E___;
			for ( auto & aP : sSig.vProblems ) {
				const bool bWeak = aP.find( _DEC_WS_45A589A3_MD5 ) != std::wstring::npos;
				fAdd( bWeak ? MX_SV_WARNING : MX_SV_ERROR, MX_IK_STRUCTURE, wsPrefix + aP, !m_bCatalog, sSig.ui64Offset, sSig.sEntry, S );
			}
			if ( sSig.tTimestamp.ui8Type == MX_TS_NONE ) { fAdd( MX_SV_WARNING, MX_IK_TRUST, wsPrefix + _DEC_WS_F8E6F65D_no_timestamp__the_signature_stops_being_valid_when_the_signing_certificate_expires_, false, 0, sSig.sEntry, S ); }
			const MX_RESULTS & rRes = sSig.rResults;
			for ( uint32_t C = 0; C < MX_CK_TOTAL; ++C ) {
				if ( rRes.ui8States[C] == MX_S_FAIL ) { fAdd( MX_SV_ERROR, MX_IK_TRUST, wsPrefix + CheckName( C ) + _DEC_WS_5F1EEC4E___ + rRes.wsDetails[C], false, 0, sSig.sEntry, S ); }
				else if ( rRes.ui8States[C] == MX_S_UNKNOWN && (C == MX_CK_REVOCATION || C == MX_CK_CERT_CHAIN) ) { fAdd( MX_SV_INFO, MX_IK_TRUST, wsPrefix + CheckName( C ) + _DEC_WS_5F1EEC4E___ + rRes.wsDetails[C], false, 0, sSig.sEntry, S ); }
			}
		}
		return vRet;
	}

	/**
	 * Gets the overall status of an entry.
	 *
	 * \param _sEntry The entry.
	 * \return Returns the status (MX_STATUS).
	 **/
	uint8_t CPeSignatures::EntryStatus( size_t _sEntry ) const {
		if ( _sEntry >= m_vEntries.size() ) { return MX_ST_NOT_CHECKED; }
		const MX_ENTRY & eEntry = m_vEntries[_sEntry];
		if ( eEntry.vSignatures.empty() ) { return MX_ST_UNSUPPORTED; }
		bool bAny = false, bAll = true, bFail = false, bWarn = false, bIntegrity = false;
		for ( size_t S : eEntry.vSignatures ) {
			const uint8_t ui8St = m_vSignatures[S].rResults.ui8Status;
			bAny = bAny || ui8St != MX_ST_NOT_CHECKED;
			bAll = bAll && ui8St != MX_ST_NOT_CHECKED;
			bFail = bFail || ui8St == MX_ST_FAILED;
			bWarn = bWarn || ui8St == MX_ST_WARNING;
			bIntegrity = bIntegrity || ui8St == MX_ST_INTEGRITY;
		}
		if ( bFail ) { return MX_ST_FAILED; }
		if ( !bAny ) { return MX_ST_NOT_CHECKED; }
		if ( bWarn || !bAll ) { return MX_ST_WARNING; }
		return bIntegrity ? MX_ST_INTEGRITY : MX_ST_PASSED;
	}

	/**
	 * Counts the timestamped signatures.
	 *
	 * \return Returns the number of signatures with a timestamp.
	 **/
	size_t CPeSignatures::TimestampedCount() const {
		size_t sRet = 0;
		for ( auto & aS : m_vSignatures ) { sRet += aS.tTimestamp.ui8Type != MX_TS_NONE ? 1 : 0; }
		return sRet;
	}

	/**
	 * Gets the name of a WIN_CERTIFICATE type.
	 *
	 * \param _ui16Type The type.
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::TypeName( uint16_t _ui16Type ) {
		switch ( _ui16Type ) {
			case 1 : { return _DEC_WS_38CA04CC_WIN_CERT_TYPE_X509; }
			case 2 : { return _DEC_WS_972BCCF8_WIN_CERT_TYPE_PKCS_SIGNED_DATA; }
			case 3 : { return _DEC_WS_C27C72D8_WIN_CERT_TYPE_RESERVED_1; }
			case 4 : { return _DEC_WS_C8F98CBF_WIN_CERT_TYPE_TS_STACK_SIGNED; }
			default : { return _DEC_WS_F273C258_Unknown_type_ + HexNum( _ui16Type, 4 ); }
		}
	}

	/**
	 * Gets the name of a check.
	 *
	 * \param _ui32Check The check (MX_CHECK).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::CheckName( uint32_t _ui32Check ) {
		switch ( _ui32Check ) {
			case MX_CK_IMAGE_DIGEST : { return _DEC_WS_F34973A5_PE_Image_Digest; }
			case MX_CK_CMS_SIGNATURE : { return _DEC_WS_8241C713_CMS_Signature_Value; }
			case MX_CK_TIMESTAMP : { return _DEC_WS_2727649D_Timestamp; }
			case MX_CK_CERT_VALIDITY : { return _DEC_WS_82A96D0C_Certificate_Validity; }
			case MX_CK_CERT_CHAIN : { return _DEC_WS_8DB36A85_Certificate_Chain; }
			case MX_CK_SIGNING_POLICY : { return _DEC_WS_B70C3BBF_Signing_Policy; }
			default : { return _DEC_WS_9E5881A9_Revocation; }
		}
	}

	/**
	 * Gets the name of a state.
	 *
	 * \param _ui8State The state (MX_STATE).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::StateName( uint8_t _ui8State ) {
		switch ( _ui8State ) {
			case MX_S_PASS : { return _DEC_WS_6E427B1A_Pass; }
			case MX_S_FAIL : { return _DEC_WS_26158477_Fail; }
			case MX_S_UNKNOWN : { return _DEC_WS_629B9E5B_Unknown; }
			case MX_S_SKIPPED : { return _DEC_WS_14DB349E_Skipped; }
			case MX_S_ABSENT : { return _DEC_WS_0DB4A9F2_Absent; }
			default : { return _DEC_WS_AB03498A_Not_checked; }
		}
	}

	/**
	 * Gets the name of a status.
	 *
	 * \param _ui8Status The status (MX_STATUS).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::StatusName( uint8_t _ui8Status ) {
		switch ( _ui8Status ) {
			case MX_ST_PASSED : { return _DEC_WS_64761471_Passed; }
			case MX_ST_WARNING : { return _DEC_WS_1A8A7D51_Warning___incomplete; }
			case MX_ST_FAILED : { return _DEC_WS_9927A641_Failed; }
			case MX_ST_INTEGRITY : { return _DEC_WS_DA1203DA_Integrity_only; }
			case MX_ST_UNSUPPORTED : { return _DEC_WS_B8E48841_Not_verifiable; }
			default : { return _DEC_WS_AB03498A_Not_checked; }
		}
	}

	/**
	 * Gets the name of a timestamp type.
	 *
	 * \param _ui8Type The type (MX_TIMESTAMP_TYPE).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::TimestampTypeName( uint8_t _ui8Type ) {
		switch ( _ui8Type ) {
			case MX_TS_LEGACY : { return _DEC_WS_A73C6F5C_Authenticode_countersignature; }
			case MX_TS_RFC3161 : { return _DEC_WS_90CA8561_RFC_3161_timestamp; }
			default : { return _DEC_WS_DFA2AFF1_None; }
		}
	}

	/**
	 * Gets the name of a region kind.
	 *
	 * \param _ui8Kind The kind (MX_REGION_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::RegionName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_RK_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			case MX_RK_CHECKSUM : { return _DEC_WS_0DA2E18C_Optional_header_CheckSum; }
			case MX_RK_SECURITY_ENTRY : { return _DEC_WS_A2DC297D_Security_data_directory_entry; }
			case MX_RK_SECTION : { return _DEC_WS_4BFEB38E_Section_data; }
			case MX_RK_EXTRA : { return _DEC_WS_08883B64_Data_after_the_last_section; }
			case MX_RK_CERT_TABLE : { return _DEC_WS_FB9FC03D_Attribute_certificate_table; }
			case MX_RK_GAP : { return _DEC_WS_E9C93F23_Gap_between_sections; }
			default : { return _DEC_WS_0574C11F_Data_after_the_certificate_table; }
		}
	}

	/**
	 * Gets the name of a byte category.
	 *
	 * \param _ui8Kind The kind (MX_BYTE_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeSignatures::ByteKindName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_BK_HEADER : { return _DEC_WS_5CFBF755_WIN_CERTIFICATE_header; }
			case MX_BK_TAG : { return _DEC_WS_C213BB5E_ASN_1_tag_and_length; }
			case MX_BK_OID : { return _DEC_WS_47C8BE19_Object_identifier; }
			case MX_BK_SIGNED_DATA : { return _DEC_WS_58C030FD_SignedData; }
			case MX_BK_CERTIFICATE : { return _DEC_WS_951720A7_Certificates; }
			case MX_BK_SIGNER : { return _DEC_WS_E80C9FFC_Signer_information; }
			case MX_BK_SIGNED_ATTR : { return _DEC_WS_C6240252_Signed_attributes; }
			case MX_BK_UNSIGNED_ATTR : { return _DEC_WS_6546883B_Unsigned_attributes; }
			case MX_BK_NESTED : { return _DEC_WS_289DD87D_Nested_signature; }
			case MX_BK_TIMESTAMP : { return _DEC_WS_2727649D_Timestamp; }
			case MX_BK_PADDING : { return _DEC_WS_CA491992_Padding; }
			default : { return _DEC_WS_30473405_Unrecognized_trailing_data; }
		}
	}

	/**
	 * Describes the key-usage bits.
	 *
	 * \param _ui16Bits The bits.
	 * \return Returns the names.
	 **/
	std::wstring CPeSignatures::KeyUsageText( uint16_t _ui16Bits ) {
		const std::wstring wsNames[9] = { _DEC_WS_6C872EFA_Digital_signature, _DEC_WS_C26EBB25_Non_repudiation, _DEC_WS_82C72F6D_Key_encipherment, _DEC_WS_C2237012_Data_encipherment, _DEC_WS_E79F52BE_Key_agreement,
			_DEC_WS_F60564BD_Certificate_signing, _DEC_WS_3522F706_CRL_signing, _DEC_WS_E6E470B4_Encipher_only, _DEC_WS_4AE00D3F_Decipher_only };
		std::wstring wsRet;
		for ( uint32_t I = 0; I < 9; ++I ) {
			if ( !(_ui16Bits & (1U << I)) ) { continue; }
			if ( wsRet.size() ) { wsRet += _DEC_WS_43865999___; }
			wsRet += wsNames[I];
		}
		return wsRet.empty() ? _DEC_WS_DFA2AFF1_None : wsRet;
	}

	/**
	 * Describes a public key.
	 *
	 * \param _cCert The certificate.
	 * \return Returns the algorithm and size.
	 **/
	std::wstring CPeSignatures::KeyText( const MX_CERT &_cCert ) {
		if ( _cCert.ui32KeyAlg == A::MX_OID_RSA ) { return _DEC_WS_FCB6D650_RSA_ + Dec( _cCert.ui32KeyBits ) + _DEC_WS_DB18D27A__bit; }
		if ( _cCert.ui32KeyAlg == A::MX_OID_EC_PUBLIC_KEY ) { return _DEC_WS_598419EA_ECDSA_ + (_cCert.ui32Curve != A::MX_OID_UNKNOWN ? CAsn1::OidName( _cCert.ui32Curve ) : _DEC_WS_9BF69CC4__unknown_curve_); }
		return CAsn1::OidName( _cCert.ui32KeyAlg );
	}

}	// namespace mx
