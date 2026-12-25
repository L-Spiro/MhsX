#pragma once

#include "MXPeSignatures.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeSignatureTrust
	 * \brief Evaluates Authenticode signatures with the Windows trust APIs (WinVerifyTrust, CertGetCertificateChain, CertVerifyCertificateChainPolicy,
	 *	and the catalog administrator).  CPeSignatures does not depend on this class; it is connected with CPeSignatures::SetTrustHook().
	 **/
	class CPeSignatureTrust {
	public :
		// == Types.
		/** A catalog that lists a file. */
		struct MX_CATALOG_HIT {
			std::wstring												wsCatalog;									/**< The path of the catalog file. */
			std::wstring												wsMemberTag;								/**< The member tag searched for. */
			uint32_t													ui32HashAlg = CAsn1::MX_OID_UNKNOWN;		/**< The hash algorithm used to find the member. */
			std::vector<uint8_t>										vHash;										/**< The file hash calculated by Windows. */
			uint8_t														ui8State = CPeSignatures::MX_S_NOT_CHECKED;	/**< The catalog verification state (CPeSignatures::MX_STATE). */
			uint32_t													ui32Result = 0;								/**< The WinVerifyTrust result. */
			std::wstring												wsDetails;									/**< The verification result as text. */
		};

		/** The result of a catalog search. */
		struct MX_CATALOG_SEARCH {
			bool														bSearched = false;							/**< True if the search ran. */
			bool														bError = false;								/**< True if the catalog database could not be opened. */
			std::wstring												wsError;									/**< The error. */
			std::vector<MX_CATALOG_HIT>									vHits;										/**< The catalogs that list the file. */
		};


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
		static void														Evaluate( const CPeSignatures &_psSigs, size_t _sSignature, const CPeSignatures::MX_SETTINGS &_sSettings, CPeSignatures::MX_RESULTS &_rResults );

		/**
		 * Searches the installed catalogs for a file.
		 *
		 * \param _wsPath The file.
		 * \param _sSettings The settings (revocation and policy for verifying membership).
		 * \param _abCancel Set by another thread to stop.
		 * \return Returns the catalogs that list the file.
		 **/
		static MX_CATALOG_SEARCH										SearchCatalogs( const std::wstring &_wsPath, const CPeSignatures::MX_SETTINGS &_sSettings, const std::atomic<bool> &_abCancel );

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
		static uint8_t													VerifyCatalogMember( const std::wstring &_wsCatalog, const std::wstring &_wsFile, const std::wstring &_wsTag,
																			const std::vector<uint8_t> &_vHash, const CPeSignatures::MX_SETTINGS &_sSettings, uint32_t &_ui32Result, std::wstring &_wsDetails );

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
		static bool														VerifyFile( const std::wstring &_wsPath, uint32_t _ui32Index, const CPeSignatures::MX_SETTINGS &_sSettings, uint32_t &_ui32Result,
																			std::wstring &_wsDetails );

		/**
		 * Describes a trust result.
		 *
		 * \param _ui32Result The HRESULT.
		 * \return Returns the code and the system's description.
		 **/
		static std::wstring												ResultText( uint32_t _ui32Result );
	};

}	// namespace mx
