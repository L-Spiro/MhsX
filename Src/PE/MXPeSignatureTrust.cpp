#include "MXPeSignatureTrust.h"

#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstring>
#include <mscat.h>
#include <softpub.h>
#include <wincrypt.h>
#include <wintrust.h>

namespace mx {

	namespace {

		/** WINTRUST_SIGNATURE_SETTINGS (Windows 8 and later). */
		struct MX_WT_SIGNATURE_SETTINGS {
			DWORD																cbStruct;
			DWORD																dwIndex;
			DWORD																dwFlags;
			DWORD																cSecondarySigs;
			DWORD																dwVerifiedSigIndex;
			void *																pCryptoPolicy;
		};

		/** WINTRUST_DATA including the Windows 8 pSignatureSettings member. */
		struct MX_WT_DATA {
			DWORD																cbStruct;
			LPVOID																pPolicyCallbackData;
			LPVOID																pSIPClientData;
			DWORD																dwUIChoice;
			DWORD																fdwRevocationChecks;
			DWORD																dwUnionChoice;
			LPVOID																pInfo;
			DWORD																dwStateAction;
			HANDLE																hWVTStateData;
			WCHAR *																pwszURLReference;
			DWORD																dwProvFlags;
			DWORD																dwUIContext;
			MX_WT_SIGNATURE_SETTINGS *											pSignatureSettings;
		};

		constexpr DWORD MX_WSS_VERIFY_SPECIFIC = 0x00000001;
		constexpr DWORD MX_REVOCATION_BITS = CERT_TRUST_REVOCATION_STATUS_UNKNOWN | CERT_TRUST_IS_OFFLINE_REVOCATION | CERT_TRUST_IS_REVOKED;
		constexpr DWORD MX_TIME_BITS = CERT_TRUST_IS_NOT_TIME_VALID | CERT_TRUST_IS_NOT_TIME_NESTED;

		/** The result of building a chain with CertGetCertificateChain(). */
		struct MX_CHAIN_EVAL {
			bool																bRan = false;
			DWORD																dwError = 0;
			DWORD																dwPolicy = 0;
			bool																bPolicy = false;
			std::vector<std::vector<uint8_t>>									vElements;
			std::vector<DWORD>													vElementErrors;
		};

		/**
		 * Converts a time to a FILETIME.
		 *
		 * \param _i64Time Seconds since 1970.
		 * \return Returns the FILETIME.
		 **/
		FILETIME ToFileTime( int64_t _i64Time ) {
			const uint64_t ui64T = (uint64_t( _i64Time ) + 11644473600ULL) * 10000000ULL;
			FILETIME ftRet;
			ftRet.dwLowDateTime = DWORD( ui64T );
			ftRet.dwHighDateTime = DWORD( ui64T >> 32 );
			return ftRet;
		}

		/**
		 * Formats a number as 8 hexadecimal digits.
		 *
		 * \param _ui32Val The value.
		 * \return Returns the text.
		 **/
		std::wstring Hex8( uint32_t _ui32Val ) {
			std::wstring wsRet = _DEC_WS_C041DD02_0x;
			for ( int I = 7; I >= 0; --I ) {
				const uint32_t ui32D = (_ui32Val >> (I * 4)) & 0xF;
				wsRet.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
			}
			return wsRet;
		}

		/**
		 * Finds a certificate by its encoding.
		 *
		 * \param _psSigs The signatures.
		 * \param _vDer The encoding.
		 * \return Returns the index, or SIZE_MAX.
		 **/
		size_t FindCert( const CPeSignatures &_psSigs, const std::vector<uint8_t> &_vDer ) {
			const auto & vCerts = _psSigs.Certificates();
			for ( size_t I = 0; I < vCerts.size(); ++I ) {
				if ( vCerts[I].vDer == _vDer ) { return I; }
			}
			return SIZE_MAX;
		}

		/**
		 * Gets the CertGetCertificateChain() flags for the revocation setting.
		 *
		 * \param _sSettings The settings.
		 * \return Returns the flags.
		 **/
		DWORD ChainFlags( const CPeSignatures::MX_SETTINGS &_sSettings ) {
			switch ( _sSettings.ui32Revocation ) {
				case CPeSignatures::MX_RV_ONLINE : { return CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT; }
				case CPeSignatures::MX_RV_NONE : { return CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL; }
				default : { return CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT | CERT_CHAIN_REVOCATION_CHECK_CACHE_ONLY | CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL; }
			}
		}

		/**
		 * Builds a chain with the system's certificate stores.
		 *
		 * \param _psSigs The signatures (every embedded certificate is offered as an intermediate).
		 * \param _cLeaf The leaf certificate.
		 * \param _pi64Time The time to evaluate, or nullptr for now.
		 * \param _sUsage The required extended key usage, or an empty string.
		 * \param _pszPolicy The chain policy to evaluate, or nullptr.
		 * \param _sSettings The settings.
		 * \return Returns the evaluation.
		 **/
		MX_CHAIN_EVAL BuildSystemChain( const CPeSignatures &_psSigs, const CPeSignatures::MX_CERT &_cLeaf, const int64_t * _pi64Time, const std::string &_sUsage,
			LPCSTR _pszPolicy, const CPeSignatures::MX_SETTINGS &_sSettings ) {
			MX_CHAIN_EVAL ceRet;
			if ( _cLeaf.vDer.empty() || _cLeaf.vDer.size() > 0x7FFFFFFF ) { return ceRet; }
			HCERTSTORE hStore = ::CertOpenStore( CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, nullptr );
			if ( !hStore ) { return ceRet; }
			for ( const auto & cCert : _psSigs.Certificates() ) {
				if ( cCert.vDer.empty() || cCert.vDer.size() > 0x7FFFFFFF ) { continue; }
				::CertAddEncodedCertificateToStore( hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, cCert.vDer.data(), DWORD( cCert.vDer.size() ), CERT_STORE_ADD_USE_EXISTING, nullptr );
			}
			PCCERT_CONTEXT pccLeaf = ::CertCreateCertificateContext( X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, _cLeaf.vDer.data(), DWORD( _cLeaf.vDer.size() ) );
			if ( pccLeaf ) {
				std::string sUsage = _sUsage;
				LPSTR pszUsage = sUsage.empty() ? nullptr : &sUsage[0];
				CERT_CHAIN_PARA ccpPara = {};
				ccpPara.cbSize = sizeof( ccpPara );
				ccpPara.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
				ccpPara.RequestedUsage.Usage.cUsageIdentifier = pszUsage ? 1 : 0;
				ccpPara.RequestedUsage.Usage.rgpszUsageIdentifier = pszUsage ? &pszUsage : nullptr;
				FILETIME ftTime = {};
				if ( _pi64Time ) { ftTime = ToFileTime( (*_pi64Time) ); }
				PCCERT_CHAIN_CONTEXT pcccChain = nullptr;
				if ( ::CertGetCertificateChain( nullptr, pccLeaf, _pi64Time ? &ftTime : nullptr, hStore, &ccpPara, ChainFlags( _sSettings ), nullptr, &pcccChain ) && pcccChain ) {
					ceRet.bRan = true;
					ceRet.dwError = pcccChain->TrustStatus.dwErrorStatus;
					if ( pcccChain->cChain && pcccChain->rgpChain[0] ) {
						const CERT_SIMPLE_CHAIN * pscSimple = pcccChain->rgpChain[0];
						for ( DWORD I = 0; I < pscSimple->cElement && I < 32; ++I ) {
							const CERT_CHAIN_ELEMENT * pcceElement = pscSimple->rgpElement[I];
							if ( !pcceElement || !pcceElement->pCertContext ) { continue; }
							const BYTE * pbEnc = pcceElement->pCertContext->pbCertEncoded;
							ceRet.vElements.emplace_back( pbEnc, pbEnc + pcceElement->pCertContext->cbCertEncoded );
							ceRet.vElementErrors.push_back( pcceElement->TrustStatus.dwErrorStatus );
						}
					}
					if ( _pszPolicy ) {
						CERT_CHAIN_POLICY_PARA ccppPara = {};
						ccppPara.cbSize = sizeof( ccppPara );
						CERT_CHAIN_POLICY_STATUS ccpsStatus = {};
						ccpsStatus.cbSize = sizeof( ccpsStatus );
						if ( ::CertVerifyCertificateChainPolicy( _pszPolicy, pcccChain, &ccppPara, &ccpsStatus ) ) {
							ceRet.bPolicy = true;
							ceRet.dwPolicy = ccpsStatus.dwError;
						}
					}
					::CertFreeCertificateChain( pcccChain );
				}
				::CertFreeCertificateContext( pccLeaf );
			}
			::CertCloseStore( hStore, 0 );
			return ceRet;
		}

		/**
		 * Gets the subject name of a chain element.
		 *
		 * \param _vDer The encoding.
		 * \return Returns the common name, or the subject.
		 **/
		std::wstring ElementName( const std::vector<uint8_t> &_vDer ) {
			CPeSignatures::MX_CERT cCert;
			if ( !CPeSignatures::ParseCertificate( _vDer.data(), _vDer.size(), cCert ) ) { return _DEC_WS_EF77E324__undecodable_certificate_; }
			return cCert.wsSubjectName.size() ? cCert.wsSubjectName : cCert.wsSubject;
		}

		/**
		 * Describes a chain's structural trust failure.
		 *
		 * \param _ceChain The chain.
		 * \param _wsState Receives the description.
		 * \return Returns MX_S_PASS or MX_S_FAIL.
		 **/
		uint8_t ChainState( const MX_CHAIN_EVAL &_ceChain, std::wstring &_wsState ) {
			const DWORD dwErr = _ceChain.dwError & ~(MX_REVOCATION_BITS | MX_TIME_BITS | CERT_TRUST_IS_NOT_VALID_FOR_USAGE);
			const std::wstring wsRoot = _ceChain.vElements.size() ? ElementName( _ceChain.vElements.back() ) : std::wstring();
			if ( dwErr & CERT_TRUST_IS_NOT_SIGNATURE_VALID ) {
				_wsState = _DEC_WS_B4EA8A9F_A_certificate_signature_in_the_chain_is_invalid_;
				return CPeSignatures::MX_S_FAIL;
			}
			if ( dwErr & CERT_TRUST_IS_EXPLICIT_DISTRUST ) {
				_wsState = _DEC_WS_2E833625_A_certificate_in_the_chain_is_explicitly_distrusted_on_this_computer_;
				return CPeSignatures::MX_S_FAIL;
			}
			if ( dwErr & CERT_TRUST_IS_UNTRUSTED_ROOT ) {
				_wsState = _DEC_WS_0E3A1A64_The_chain_is_cryptographically_correct__but_it_ends_at_ + wsRoot + _DEC_WS_176B7B52___which_is_not_a_trusted_root_on_this_computer_;
				return CPeSignatures::MX_S_FAIL;
			}
			if ( dwErr & CERT_TRUST_IS_PARTIAL_CHAIN ) {
				_wsState = _DEC_WS_6B30B240_The_chain_could_not_be_built_to_a_root__an_issuer_certificate_is_neither_embedded_nor_in_a_certificate_store_;
				return CPeSignatures::MX_S_FAIL;
			}
			if ( dwErr & CERT_TRUST_IS_CYCLIC ) {
				_wsState = _DEC_WS_68776185_The_chain_is_cyclic_;
				return CPeSignatures::MX_S_FAIL;
			}
			if ( dwErr ) {
				_wsState = _DEC_WS_30047C2B_The_chain_violates_certificate_constraints__trust_status_ + Hex8( dwErr ) + _DEC_WS_D94980DB___;
				return CPeSignatures::MX_S_FAIL;
			}
			_wsState = _DEC_WS_20C703F0_The_chain_ends_at_ + wsRoot + _DEC_WS_FF5B8AED___a_root_trusted_by_this_computer_;
			return CPeSignatures::MX_S_PASS;
		}

		typedef BOOL ( WINAPI * PFN_CATADMINACQUIRECONTEXT2 )( HCATADMIN *, const GUID *, PCWSTR, const void *, DWORD );
		typedef BOOL ( WINAPI * PFN_CATADMINCALCHASH2 )( HCATADMIN, HANDLE, DWORD *, BYTE *, DWORD );

		/**
		 * Finds a function of wintrust.dll that only Windows 8 and later export.
		 *
		 * \param _sName The function name.
		 * \return Returns the function, or nullptr.
		 **/
		FARPROC WinTrustFunction( const std::string &_sName ) {
			HMODULE hModule = ::GetModuleHandleW( std::wstring( _DEC_WS_3141429B_wintrust_dll ).c_str() );
			return hModule ? ::GetProcAddress( hModule, _sName.c_str() ) : nullptr;
		}

		/**
		 * Determines whether an HRESULT is about the chain, time, or revocation rather than the signing policy.
		 *
		 * \param _ui32Result The HRESULT.
		 * \return Returns true for chain, time, and revocation errors.
		 **/
		bool IsChainError( uint32_t _ui32Result ) {
			switch ( _ui32Result ) {
				case uint32_t( CERT_E_UNTRUSTEDROOT ) : {}
				case uint32_t( CERT_E_UNTRUSTEDTESTROOT ) : {}
				case uint32_t( CERT_E_CHAINING ) : {}
				case uint32_t( CERT_E_EXPIRED ) : {}
				case uint32_t( CERT_E_REVOKED ) : {}
				case uint32_t( CRYPT_E_REVOKED ) : {}
				case uint32_t( CERT_E_REVOCATION_FAILURE ) : {}
				case uint32_t( CRYPT_E_NO_REVOCATION_CHECK ) : {}
				case uint32_t( CRYPT_E_REVOCATION_OFFLINE ) : {}
				case uint32_t( TRUST_E_CERT_SIGNATURE ) : {}
				case uint32_t( TRUST_E_EXPLICIT_DISTRUST ) : { return true; }
				default : { return false; }
			}
		}

		/**
		 * Calls WinVerifyTrust().
		 *
		 * \param _bKernel True for the kernel-mode driver policy.
		 * \param _dwChoice WTD_CHOICE_FILE or WTD_CHOICE_CATALOG.
		 * \param _pvInfo The WINTRUST_FILE_INFO or WINTRUST_CATALOG_INFO.
		 * \param _pwssSettings The signature settings, or nullptr.
		 * \param _sSettings The settings.
		 * \return Returns the result.
		 **/
		uint32_t CallWinVerifyTrust( bool _bKernel, DWORD _dwChoice, LPVOID _pvInfo, MX_WT_SIGNATURE_SETTINGS * _pwssSettings, const CPeSignatures::MX_SETTINGS &_sSettings ) {
			GUID gAction = WINTRUST_ACTION_GENERIC_VERIFY_V2;
			GUID gDriver = DRIVER_ACTION_VERIFY;
			DRIVER_VER_INFO dviInfo = {};
			dviInfo.cbStruct = sizeof( dviInfo );
			MX_WT_DATA wdData = {};
			wdData.cbStruct = sizeof( wdData );
			wdData.pPolicyCallbackData = _bKernel ? &dviInfo : nullptr;
			wdData.dwUIChoice = WTD_UI_NONE;
			wdData.fdwRevocationChecks = _sSettings.ui32Revocation == CPeSignatures::MX_RV_NONE ? WTD_REVOKE_NONE : WTD_REVOKE_WHOLECHAIN;
			wdData.dwUnionChoice = _dwChoice;
			wdData.pInfo = _pvInfo;
			wdData.dwStateAction = WTD_STATEACTION_VERIFY;
			wdData.dwProvFlags = _sSettings.ui32Revocation == CPeSignatures::MX_RV_NONE ? (WTD_REVOCATION_CHECK_NONE | WTD_CACHE_ONLY_URL_RETRIEVAL) :
				(_sSettings.ui32Revocation == CPeSignatures::MX_RV_ONLINE ? WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT : (WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT | WTD_CACHE_ONLY_URL_RETRIEVAL));
			wdData.pSignatureSettings = _pwssSettings;
			const LONG lRes = ::WinVerifyTrust( static_cast<HWND>(INVALID_HANDLE_VALUE), _bKernel ? &gDriver : &gAction, &wdData );
			wdData.dwStateAction = WTD_STATEACTION_CLOSE;
			::WinVerifyTrust( static_cast<HWND>(INVALID_HANDLE_VALUE), _bKernel ? &gDriver : &gAction, &wdData );
			if ( dviInfo.pcSignerCertContext ) { ::CertFreeCertificateContext( dviInfo.pcSignerCertContext ); }
			return uint32_t( lRes );
		}

	}	// namespace

	// == Functions.
	/**
	 * The trust hook: completes the chain against the certificate stores, evaluates revocation and the selected policy, and asks WinVerifyTrust
	 *	for the Windows verdict.
	 *
	 * \param _psSigs The signatures.
	 * \param _sSignature The signature being verified.
	 * \param _sSettings The settings.
	 * \param _rResults The results to complete.
	 **/
	void CPeSignatureTrust::Evaluate( const CPeSignatures &_psSigs, size_t _sSignature, const CPeSignatures::MX_SETTINGS &_sSettings, CPeSignatures::MX_RESULTS &_rResults ) {
		using CSigs = CPeSignatures;
		if ( _sSignature >= _psSigs.Signatures().size() || _sSettings.ui32Policy == CSigs::MX_P_INTEGRITY ) { return; }
		const CSigs::MX_SIGNATURE & sSig = _psSigs.Signatures()[_sSignature];
		const auto & vCerts = _psSigs.Certificates();
		const bool bKernel = _sSettings.ui32Policy == CSigs::MX_P_KERNEL;
		const std::string sCodeSigning = _DEC_S_FB7EF3D6_1_3_6_1_5_5_7_3_3;
		const std::string sTimeStamping = _DEC_S_6CAC2A5E_1_3_6_1_5_5_7_3_8;

		const CSigs::MX_TIMESTAMP & tTs = sSig.tTimestamp;
		if ( tTs.ui8Type != CSigs::MX_TS_NONE && _rResults.ui8States[CSigs::MX_CK_TIMESTAMP] == CSigs::MX_S_PASS && tTs.sSigner.sCert < vCerts.size() && tTs.bTime ) {
			const MX_CHAIN_EVAL ceTs = BuildSystemChain( _psSigs, vCerts[tTs.sSigner.sCert], &tTs.i64Time, sTimeStamping, CERT_CHAIN_POLICY_BASE, _sSettings );
			if ( ceTs.bRan ) {
				std::wstring wsText;
				if ( ChainState( ceTs, wsText ) != CSigs::MX_S_PASS ) {
					_rResults.ui8States[CSigs::MX_CK_TIMESTAMP] = CSigs::MX_S_FAIL;
					_rResults.wsDetails[CSigs::MX_CK_TIMESTAMP] = _DEC_WS_611EACEF_The_timestamp_signature_is_valid__but_the_authority_is_not_trusted__ + wsText;
				}
				else if ( ceTs.dwError & CERT_TRUST_IS_REVOKED ) {
					_rResults.ui8States[CSigs::MX_CK_TIMESTAMP] = CSigs::MX_S_FAIL;
					_rResults.wsDetails[CSigs::MX_CK_TIMESTAMP] = _DEC_WS_98511403_The_timestamp_authority___s_certificate_has_been_revoked_;
				}
				else if ( ceTs.dwError & MX_TIME_BITS ) {
					_rResults.ui8States[CSigs::MX_CK_TIMESTAMP] = CSigs::MX_S_FAIL;
					_rResults.wsDetails[CSigs::MX_CK_TIMESTAMP] = _DEC_WS_92649222_A_certificate_in_the_timestamp_authority___s_chain_was_not_valid_at_the_timestamp_;
				}
				else { _rResults.wsDetails[CSigs::MX_CK_TIMESTAMP] += _DEC_WS_DBF429C2___The_authority___s_chain_ends_at_a_trusted_root_; }
				_rResults.vTimestampChain.clear();
				for ( const auto & vE : ceTs.vElements ) {
					size_t sIdx = FindCert( _psSigs, vE );
					if ( sIdx == SIZE_MAX ) {
						CSigs::MX_CERT cExtra;
						if ( !CSigs::ParseCertificate( vE.data(), vE.size(), cExtra ) ) { continue; }
						cExtra.ui8Source = CSigs::MX_CS_STORE;
						_rResults.vExtraCerts.push_back( std::move( cExtra ) );
						sIdx = vCerts.size() + _rResults.vExtraCerts.size() - 1;
					}
					_rResults.vTimestampChain.push_back( sIdx );
				}
			}
		}
		const bool bTsTrusted = tTs.ui8Type != CSigs::MX_TS_NONE && _rResults.ui8States[CSigs::MX_CK_TIMESTAMP] == CSigs::MX_S_PASS && tTs.bTime;

		if ( sSig.sSigner.sCert < vCerts.size() ) {
			const MX_CHAIN_EVAL ceChain = BuildSystemChain( _psSigs, vCerts[sSig.sSigner.sCert], bTsTrusted ? &tTs.i64Time : nullptr,
				_psSigs.IsCatalog() ? std::string() : sCodeSigning, bKernel ? CERT_CHAIN_POLICY_MICROSOFT_ROOT : CERT_CHAIN_POLICY_AUTHENTICODE, _sSettings );
			if ( ceChain.bRan ) {
				_rResults.vChain.clear();
				_rResults.vExtraChain.clear();
				bool bExtra = false;
				for ( const auto & vE : ceChain.vElements ) {
					size_t sIdx = FindCert( _psSigs, vE );
					if ( sIdx == SIZE_MAX ) {
						for ( size_t I = 0; I < _rResults.vExtraCerts.size() && sIdx == SIZE_MAX; ++I ) {
							if ( _rResults.vExtraCerts[I].vDer == vE ) { sIdx = vCerts.size() + I; }
						}
					}
					if ( sIdx == SIZE_MAX ) {
						CSigs::MX_CERT cExtra;
						if ( !CSigs::ParseCertificate( vE.data(), vE.size(), cExtra ) ) { continue; }
						cExtra.ui8Source = CSigs::MX_CS_STORE;
						_rResults.vExtraCerts.push_back( std::move( cExtra ) );
						sIdx = vCerts.size() + _rResults.vExtraCerts.size() - 1;
					}
					if ( sIdx >= vCerts.size() ) {
						bExtra = true;
						_rResults.vExtraChain.push_back( sIdx - vCerts.size() );
					}
					_rResults.vChain.push_back( sIdx );
				}

				std::wstring wsChain;
				const uint8_t ui8Chain = ChainState( ceChain, wsChain );
				_rResults.bTrustedRoot = ui8Chain == CSigs::MX_S_PASS;
				if ( ui8Chain == CSigs::MX_S_PASS && bExtra ) { wsChain += _DEC_WS_58A2378D___Missing_certificates_were_taken_from_the_local_certificate_store_; }
				_rResults.ui8States[CSigs::MX_CK_CERT_CHAIN] = ui8Chain;
				_rResults.wsDetails[CSigs::MX_CK_CERT_CHAIN] = wsChain;

				if ( ceChain.dwError & CERT_TRUST_IS_NOT_TIME_VALID ) {
					std::wstring wsName;
					for ( size_t I = 0; I < ceChain.vElements.size() && wsName.empty(); ++I ) {
						if ( ceChain.vElementErrors[I] & CERT_TRUST_IS_NOT_TIME_VALID ) { wsName = ElementName( ceChain.vElements[I] ); }
					}
					_rResults.ui8States[CSigs::MX_CK_CERT_VALIDITY] = CSigs::MX_S_FAIL;
					_rResults.wsDetails[CSigs::MX_CK_CERT_VALIDITY] = wsName + (bTsTrusted ? _DEC_WS_6598D78C____s_certificate_was_not_valid_at_the_trusted_timestamp_ :
						(tTs.ui8Type != CSigs::MX_TS_NONE ? _DEC_WS_7A6DD61E____s_certificate_has_expired_and_the_timestamp_is_not_trusted_ : _DEC_WS_AB327AD3____s_certificate_has_expired_and_there_is_no_timestamp_));
				}
				else if ( _rResults.ui8States[CSigs::MX_CK_CERT_VALIDITY] != CSigs::MX_S_FAIL ) {
					_rResults.ui8States[CSigs::MX_CK_CERT_VALIDITY] = CSigs::MX_S_PASS;
					_rResults.wsDetails[CSigs::MX_CK_CERT_VALIDITY] = bTsTrusted ? _DEC_WS_EDD2DD74_Every_certificate_in_the_chain_was_valid_at_the_trusted_timestamp_ : _DEC_WS_ECFF6915_Every_certificate_in_the_chain_is_valid_now_;
				}

				if ( _sSettings.ui32Revocation != CSigs::MX_RV_NONE ) {
					std::wstring wsRevoked;
					bool bUnknown = false;
					for ( size_t I = 0; I < ceChain.vElements.size(); ++I ) {
						if ( (ceChain.vElementErrors[I] & CERT_TRUST_IS_REVOKED) && wsRevoked.empty() ) { wsRevoked = ElementName( ceChain.vElements[I] ); }
						if ( ceChain.vElementErrors[I] & (CERT_TRUST_REVOCATION_STATUS_UNKNOWN | CERT_TRUST_IS_OFFLINE_REVOCATION) ) { bUnknown = true; }
					}
					if ( wsRevoked.size() ) {
						_rResults.ui8States[CSigs::MX_CK_REVOCATION] = CSigs::MX_S_FAIL;
						_rResults.wsDetails[CSigs::MX_CK_REVOCATION] = wsRevoked + _DEC_WS_39DE8D15____s_certificate_has_been_revoked_;
					}
					else if ( bUnknown ) {
						_rResults.ui8States[CSigs::MX_CK_REVOCATION] = CSigs::MX_S_UNKNOWN;
						_rResults.wsDetails[CSigs::MX_CK_REVOCATION] = _sSettings.ui32Revocation == CSigs::MX_RV_CACHE ?
							_DEC_WS_9A3480C1_Revocation_information_is_unavailable__it_is_not_in_the_local_cache__and_online_retrieval_is_turned_off_ :
							_DEC_WS_1856B349_Revocation_information_is_unavailable__the_revocation_server_could_not_be_reached_or_did_not_answer_;
					}
					else {
						_rResults.ui8States[CSigs::MX_CK_REVOCATION] = CSigs::MX_S_PASS;
						_rResults.wsDetails[CSigs::MX_CK_REVOCATION] = _sSettings.ui32Revocation == CSigs::MX_RV_CACHE ? _DEC_WS_CF32C90B_No_certificate_in_the_chain_is_revoked__checked_with_cached_revocation_data__ :
							_DEC_WS_F7A791CB_No_certificate_in_the_chain_is_revoked_;
					}
				}

				if ( !bKernel && !_psSigs.IsCatalog() ) {
					if ( ceChain.dwError & CERT_TRUST_IS_NOT_VALID_FOR_USAGE ) {
						_rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] = CSigs::MX_S_FAIL;
						_rResults.wsDetails[CSigs::MX_CK_SIGNING_POLICY] = _DEC_WS_1D3BED61_The_chain_is_not_valid_for_code_signing_;
					}
					else if ( ceChain.bPolicy && ceChain.dwPolicy && !IsChainError( ceChain.dwPolicy ) ) {
						_rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] = CSigs::MX_S_FAIL;
						_rResults.wsDetails[CSigs::MX_CK_SIGNING_POLICY] = _DEC_WS_D28A7E05_The_Authenticode_chain_policy_failed__ + ResultText( ceChain.dwPolicy );
					}
				}
				else if ( bKernel && _rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] != CSigs::MX_S_FAIL ) {
					if ( ceChain.bPolicy && !ceChain.dwPolicy ) {
						_rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] = CSigs::MX_S_PASS;
						_rResults.wsDetails[CSigs::MX_CK_SIGNING_POLICY] = _DEC_WS_5BFA4792_The_chain_ends_at_a_Microsoft_root__as_the_kernel_mode_policy_requires_;
					}
					else {
						_rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] = CSigs::MX_S_FAIL;
						_rResults.wsDetails[CSigs::MX_CK_SIGNING_POLICY] = _DEC_WS_8384AB9B_The_kernel_mode_policy_requires_a_chain_to_a_Microsoft_root__WHQL__attestation__or_a_legacy_cross_signed_chain___this_chain_does_not_end_at_one_;
					}
				}
			}
		}

		uint32_t ui32Index = UINT32_MAX;
		if ( _psSigs.IsCatalog() ) { ui32Index = _sSignature == 0 ? 0 : UINT32_MAX; }
		else if ( sSig.sEntry == 0 && sSig.sSignerIndex == 0 ) {
			if ( sSig.sParent == SIZE_MAX ) { ui32Index = 0; }
			else if ( sSig.ui32Depth == 1 ) {
				const CSigs::MX_SIGNATURE & sParent = _psSigs.Signatures()[sSig.sParent];
				if ( sParent.sParent == SIZE_MAX && sParent.sSignerIndex == 0 ) {
					uint32_t ui32Before = 0;
					for ( size_t I = 0; I < _sSignature; ++I ) {
						const CSigs::MX_SIGNATURE & sOther = _psSigs.Signatures()[I];
						if ( sOther.sParent == sSig.sParent && sOther.ui32Depth == 1 && sOther.sSignerIndex == 0 ) { ++ui32Before; }
					}
					ui32Index = ui32Before + 1;
				}
			}
		}
		if ( ui32Index == UINT32_MAX ) {
			_rResults.bWindows = false;
			_rResults.wsWindows = sSig.sEntry != 0 ? _DEC_WS_6EF60ADE_Windows_evaluates_only_the_first_certificate_table_entry_ : _DEC_WS_D13EA2E5_Windows_evaluates_only_the_first_signer_of_each_signature_;
		}
		else {
			uint32_t ui32Res = 0;
			std::wstring wsText;
			if ( VerifyFile( _psSigs.Path(), ui32Index, _sSettings, ui32Res, wsText ) ) {
				_rResults.bWindows = true;
				_rResults.ui32Windows = ui32Res;
				_rResults.wsWindows = wsText;
				if ( ui32Res == uint32_t( TRUST_E_BAD_DIGEST ) && _rResults.ui8States[CSigs::MX_CK_IMAGE_DIGEST] == CSigs::MX_S_PASS ) {
					_rResults.wsDetails[CSigs::MX_CK_IMAGE_DIGEST] += _DEC_WS_4B0BB52C___Windows_reports_a_digest_mismatch_for_this_signature_;
				}
				if ( _psSigs.IsCatalog() && _rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] == CSigs::MX_S_UNKNOWN ) {
					_rResults.ui8States[CSigs::MX_CK_SIGNING_POLICY] = ui32Res == 0 ? CSigs::MX_S_PASS : (IsChainError( ui32Res ) ? CSigs::MX_S_UNKNOWN : CSigs::MX_S_FAIL);
					_rResults.wsDetails[CSigs::MX_CK_SIGNING_POLICY] = _DEC_WS_01847026_Windows_catalog_policy__ + wsText;
				}
			}
		}
	}

	/**
	 * Searches the installed catalogs for a file.
	 *
	 * \param _wsPath The file.
	 * \param _sSettings The settings (revocation and policy for verifying membership).
	 * \param _abCancel Set by another thread to stop.
	 * \return Returns the catalogs that list the file.
	 **/
	CPeSignatureTrust::MX_CATALOG_SEARCH CPeSignatureTrust::SearchCatalogs( const std::wstring &_wsPath, const CPeSignatures::MX_SETTINGS &_sSettings, const std::atomic<bool> &_abCancel ) {
		MX_CATALOG_SEARCH csRet;
		csRet.bSearched = true;
		HANDLE hFile = ::CreateFileW( _wsPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
		if ( hFile == INVALID_HANDLE_VALUE ) {
			csRet.bError = true;
			csRet.wsError = _DEC_WS_7B2E08AA_The_file_could_not_be_opened__ + ResultText( uint32_t( HRESULT_FROM_WIN32( ::GetLastError() ) ) );
			return csRet;
		}
		const std::wstring wsAlgs[2] = { _DEC_WS_3A9791FB_SHA256, _DEC_WS_3EC9DD56_SHA1 };
		const uint32_t ui32Algs[2] = { CAsn1::MX_OID_SHA256, CAsn1::MX_OID_SHA1 };
		bool bAnyContext = false;
		const PFN_CATADMINACQUIRECONTEXT2 pfnAcquire2 = reinterpret_cast<PFN_CATADMINACQUIRECONTEXT2>(WinTrustFunction( _DEC_S_D4EBBA5A_CryptCATAdminAcquireContext2 ));
		const PFN_CATADMINCALCHASH2 pfnHash2 = reinterpret_cast<PFN_CATADMINCALCHASH2>(WinTrustFunction( _DEC_S_739CAC05_CryptCATAdminCalcHashFromFileHandle2 ));
		const bool bModern = pfnAcquire2 && pfnHash2;
		for ( size_t A = 0; A < 2 && !_abCancel; ++A ) {
			if ( !bModern && ui32Algs[A] != CAsn1::MX_OID_SHA1 ) { continue; }
			HCATADMIN hAdmin = nullptr;
			GUID gDriver = DRIVER_ACTION_VERIFY;
			const BOOL bAcquired = bModern ? pfnAcquire2( &hAdmin, &gDriver, wsAlgs[A].c_str(), nullptr, 0 ) : ::CryptCATAdminAcquireContext( &hAdmin, &gDriver, 0 );
			if ( !bAcquired || !hAdmin ) {
				if ( csRet.wsError.empty() ) { csRet.wsError = _DEC_WS_5D087705_The_catalog_database_could_not_be_opened__ + ResultText( uint32_t( HRESULT_FROM_WIN32( ::GetLastError() ) ) ); }
				continue;
			}
			bAnyContext = true;
			DWORD dwHash = 0;
			std::vector<BYTE> vHash;
			if ( bModern ) { pfnHash2( hAdmin, hFile, &dwHash, nullptr, 0 ); }
			else { ::CryptCATAdminCalcHashFromFileHandle( hFile, &dwHash, nullptr, 0 ); }
			if ( dwHash && dwHash <= 64 ) {
				vHash.resize( dwHash );
				const BOOL bHashed = bModern ? pfnHash2( hAdmin, hFile, &dwHash, vHash.data(), 0 ) : ::CryptCATAdminCalcHashFromFileHandle( hFile, &dwHash, vHash.data(), 0 );
				if ( !bHashed || dwHash > vHash.size() ) { vHash.clear(); }
				else { vHash.resize( dwHash ); }
			}
			if ( vHash.size() ) {
				const std::wstring wsTag = CAsn1::Hex( vHash.data(), vHash.size() );
				HCATINFO hPrev = nullptr;
				size_t sFound = 0;
				for ( ;; ) {
					HCATINFO hCat = ::CryptCATAdminEnumCatalogFromHash( hAdmin, vHash.data(), DWORD( vHash.size() ), 0, &hPrev );
					if ( !hCat ) { break; }
					hPrev = hCat;
					CATALOG_INFO ciInfo = {};
					ciInfo.cbStruct = sizeof( ciInfo );
					if ( ::CryptCATCatalogInfoFromContext( hCat, &ciInfo, 0 ) ) {
						const std::wstring wsCat = ciInfo.wszCatalogFile;
						bool bDup = false;
						for ( const auto & hHit : csRet.vHits ) { bDup = bDup || hHit.wsCatalog == wsCat; }
						if ( !bDup ) {
							MX_CATALOG_HIT chHit;
							chHit.wsCatalog = wsCat;
							chHit.wsMemberTag = wsTag;
							chHit.ui32HashAlg = ui32Algs[A];
							chHit.vHash.assign( vHash.begin(), vHash.end() );
							chHit.ui8State = VerifyCatalogMember( wsCat, _wsPath, wsTag, chHit.vHash, _sSettings, chHit.ui32Result, chHit.wsDetails );
							csRet.vHits.push_back( std::move( chHit ) );
						}
					}
					if ( ++sFound >= 64 || _abCancel ) {
						::CryptCATAdminReleaseCatalogContext( hAdmin, hPrev, 0 );
						hPrev = nullptr;
						break;
					}
				}
			}
			::CryptCATAdminReleaseContext( hAdmin, 0 );
		}
		::CloseHandle( hFile );
		csRet.bError = !bAnyContext;
		return csRet;
	}

	/**
	 * Verifies that a catalog lists a file and that Windows trusts the catalog.
	 *
	 * \param _wsCatalog The catalog file.
	 * \param _wsFile The member file.
	 * \param _wsTag The member tag.
	 * \param _vHash The member hash calculated for the file.
	 * \param _sSettings The settings.
	 * \param _ui32Result Receives the WinVerifyTrust result.
	 * \param _wsDetails Receives the result as text.
	 * \return Returns the state (CPeSignatures::MX_STATE).
	 **/
	uint8_t CPeSignatureTrust::VerifyCatalogMember( const std::wstring &_wsCatalog, const std::wstring &_wsFile, const std::wstring &_wsTag,
		const std::vector<uint8_t> &_vHash, const CPeSignatures::MX_SETTINGS &_sSettings, uint32_t &_ui32Result, std::wstring &_wsDetails ) {
		HANDLE hFile = ::CreateFileW( _wsFile.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
		if ( hFile == INVALID_HANDLE_VALUE ) {
			_ui32Result = uint32_t( HRESULT_FROM_WIN32( ::GetLastError() ) );
			_wsDetails = ResultText( _ui32Result );
			return CPeSignatures::MX_S_UNKNOWN;
		}
		std::vector<BYTE> vHash( _vHash.begin(), _vHash.end() );
		WINTRUST_CATALOG_INFO wciInfo = {};
		wciInfo.cbStruct = sizeof( wciInfo );
		wciInfo.pcwszCatalogFilePath = _wsCatalog.c_str();
		wciInfo.pcwszMemberTag = _wsTag.c_str();
		wciInfo.pcwszMemberFilePath = _wsFile.c_str();
		wciInfo.hMemberFile = hFile;
		wciInfo.pbCalculatedFileHash = vHash.size() ? vHash.data() : nullptr;
		wciInfo.cbCalculatedFileHash = DWORD( vHash.size() );
		_ui32Result = CallWinVerifyTrust( _sSettings.ui32Policy == CPeSignatures::MX_P_KERNEL, WTD_CHOICE_CATALOG, &wciInfo, nullptr, _sSettings );
		::CloseHandle( hFile );
		_wsDetails = ResultText( _ui32Result );
		if ( _ui32Result == 0 ) { return CPeSignatures::MX_S_PASS; }
		if ( _ui32Result == uint32_t( CRYPT_E_REVOCATION_OFFLINE ) || _ui32Result == uint32_t( CRYPT_E_NO_REVOCATION_CHECK ) ) { return CPeSignatures::MX_S_UNKNOWN; }
		return CPeSignatures::MX_S_FAIL;
	}

	/**
	 * Verifies the embedded signature of a file (a PE file or a catalog) with WinVerifyTrust.
	 *
	 * \param _wsPath The file.
	 * \param _ui32Index The signature index (0 = primary, 1 and above = nested signatures).
	 * \param _sSettings The settings.
	 * \param _ui32Result Receives the result.
	 * \param _wsDetails Receives the result as text.
	 * \return Returns true if WinVerifyTrust ran.
	 **/
	bool CPeSignatureTrust::VerifyFile( const std::wstring &_wsPath, uint32_t _ui32Index, const CPeSignatures::MX_SETTINGS &_sSettings, uint32_t &_ui32Result,
		std::wstring &_wsDetails ) {
		if ( _wsPath.empty() ) { return false; }
		WINTRUST_FILE_INFO wfiInfo = {};
		wfiInfo.cbStruct = sizeof( wfiInfo );
		wfiInfo.pcwszFilePath = _wsPath.c_str();
		MX_WT_SIGNATURE_SETTINGS wssSettings = {};
		wssSettings.cbStruct = sizeof( wssSettings );
		wssSettings.dwIndex = _ui32Index;
		wssSettings.dwFlags = MX_WSS_VERIFY_SPECIFIC;
		_ui32Result = CallWinVerifyTrust( _sSettings.ui32Policy == CPeSignatures::MX_P_KERNEL, WTD_CHOICE_FILE, &wfiInfo, _ui32Index ? &wssSettings : nullptr, _sSettings );
		_wsDetails = ResultText( _ui32Result );
		return true;
	}

	/**
	 * Describes a trust result.
	 *
	 * \param _ui32Result The HRESULT.
	 * \return Returns the code and the system's description.
	 **/
	std::wstring CPeSignatureTrust::ResultText( uint32_t _ui32Result ) {
		if ( _ui32Result == 0 ) { return _DEC_WS_5D84C62B_The_signature_is_trusted__0x00000000__; }
		LPWSTR pwszText = nullptr;
		const DWORD dwLen = ::FormatMessageW( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, _ui32Result, 0,
			reinterpret_cast<LPWSTR>(&pwszText), 0, nullptr );
		std::wstring wsText;
		if ( dwLen && pwszText ) { wsText.assign( pwszText, dwLen ); }
		if ( pwszText ) { ::LocalFree( pwszText ); }
		while ( wsText.size() && (wsText.back() == L'\r' || wsText.back() == L'\n' || wsText.back() == L' ' || wsText.back() == L'.') ) { wsText.pop_back(); }
		return wsText.empty() ? Hex8( _ui32Result ) : (wsText + _DEC_WS_E1E89EA7___ + Hex8( _ui32Result ) + _DEC_WS_D94980DB___);
	}

}	// namespace mx
