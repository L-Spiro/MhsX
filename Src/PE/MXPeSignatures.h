#pragma once

#include "../Utilities/MXAsn1.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * Class CPeSignatures
	 * \brief An Authenticode inspector: the attribute certificate table, PKCS #7 signatures (including nested signatures and additional signers),
	 *	certificates, legacy and RFC 3161 timestamps, the Authenticode image hash and its coverage, catalog files, and independent cryptographic
	 *	verification.  The parser does not depend on the operating system's trust APIs; trust-store, revocation, and Windows policy checks are added
	 *	through a hook (see SetTrustHook()).
	 **/
	class CPeSignatures {
	public :
		// == Enumerations.
		/** Verification checks. */
		enum MX_CHECK : uint32_t {
			MX_CK_IMAGE_DIGEST,											/**< The recorded image digest against the calculated digest. */
			MX_CK_CMS_SIGNATURE,										/**< The content digest and the signer's signature. */
			MX_CK_TIMESTAMP,											/**< The timestamp binding and the authority's signature. */
			MX_CK_CERT_VALIDITY,										/**< Certificate validity periods. */
			MX_CK_CERT_CHAIN,											/**< The certificate path and its trust anchor. */
			MX_CK_SIGNING_POLICY,										/**< Key usage and the Windows signing policy. */
			MX_CK_REVOCATION,											/**< Revocation status. */
			MX_CK_TOTAL
		};

		/** Result states. */
		enum MX_STATE : uint8_t {
			MX_S_NOT_CHECKED,											/**< Verification has not been performed. */
			MX_S_PASS,													/**< The check succeeded. */
			MX_S_FAIL,													/**< The check failed. */
			MX_S_UNKNOWN,												/**< Not enough information was available. */
			MX_S_SKIPPED,												/**< The check was explicitly omitted. */
			MX_S_ABSENT,												/**< The optional metadata is not present. */
		};

		/** Verification policies. */
		enum MX_POLICY : uint32_t {
			MX_P_AUTHENTICODE,											/**< Authenticode (user mode). */
			MX_P_KERNEL,												/**< Kernel-mode driver signing. */
			MX_P_INTEGRITY,												/**< Cryptographic integrity only. */
		};

		/** Revocation settings. */
		enum MX_REVOCATION : uint32_t {
			MX_RV_CACHE,												/**< Cache only (offline). */
			MX_RV_ONLINE,												/**< Online retrieval allowed. */
			MX_RV_NONE,													/**< Do not check. */
		};

		/** Overall statuses. */
		enum MX_STATUS : uint8_t {
			MX_ST_NOT_CHECKED,											/**< Not verified. */
			MX_ST_PASSED,												/**< Passed the selected policy. */
			MX_ST_WARNING,												/**< Passed with warnings or incomplete results. */
			MX_ST_FAILED,												/**< At least one check failed. */
			MX_ST_INTEGRITY,											/**< Cryptographically intact; trust was not evaluated. */
			MX_ST_UNSUPPORTED,											/**< The entry cannot be verified. */
		};

		/** Timestamp types. */
		enum MX_TIMESTAMP_TYPE : uint8_t {
			MX_TS_NONE,													/**< No timestamp. */
			MX_TS_LEGACY,												/**< An Authenticode (PKCS #9) countersignature. */
			MX_TS_RFC3161,												/**< An RFC 3161 timestamp token. */
		};

		/** Certificate sources. */
		enum MX_CERT_SOURCE : uint8_t {
			MX_CS_EMBEDDED,												/**< Embedded in the signature. */
			MX_CS_STORE,												/**< From a local certificate store. */
			MX_CS_RETRIEVED,											/**< Retrieved from the network. */
		};

		/** Coverage region kinds. */
		enum MX_REGION_KIND : uint8_t {
			MX_RK_HEADERS,												/**< Hashed header bytes. */
			MX_RK_CHECKSUM,												/**< The excluded CheckSum field. */
			MX_RK_SECURITY_ENTRY,										/**< The excluded security data-directory entry. */
			MX_RK_SECTION,												/**< Hashed section data. */
			MX_RK_EXTRA,												/**< Hashed data after the sections. */
			MX_RK_CERT_TABLE,											/**< The excluded attribute certificate table. */
			MX_RK_GAP,													/**< Not hashed by the specification procedure (gaps between sections). */
			MX_RK_AFTER_TABLE,											/**< Data after the certificate table. */
		};

		/** Raw-byte categories. */
		enum MX_BYTE_KIND : uint8_t {
			MX_BK_HEADER,												/**< The WIN_CERTIFICATE header. */
			MX_BK_TAG,													/**< ASN.1 tags and lengths. */
			MX_BK_OID,													/**< Object identifier content. */
			MX_BK_SIGNED_DATA,											/**< Other SignedData content. */
			MX_BK_CERTIFICATE,											/**< Certificates. */
			MX_BK_SIGNER,												/**< Signer information. */
			MX_BK_SIGNED_ATTR,											/**< Signed attributes. */
			MX_BK_UNSIGNED_ATTR,										/**< Unsigned attributes. */
			MX_BK_NESTED,												/**< Nested signatures. */
			MX_BK_TIMESTAMP,											/**< Timestamp tokens and countersignatures. */
			MX_BK_PADDING,												/**< Alignment padding. */
			MX_BK_TRAILING,												/**< Unrecognized trailing data. */
			MX_BK_TOTAL
		};

		/** Issue severities. */
		enum MX_SEVERITY : uint8_t {
			MX_SV_ERROR,
			MX_SV_WARNING,
			MX_SV_INFO,
		};

		/** Issue kinds. */
		enum MX_ISSUE_KIND : uint8_t {
			MX_IK_STRUCTURE,											/**< Malformed structure. */
			MX_IK_TRUST,												/**< Trust, policy, or verification. */
		};

		/** Limits. */
		static constexpr uint64_t										MX_MAX_TABLE = 64ULL * 1024 * 1024;
		static constexpr uint32_t										MX_MAX_ENTRIES = 256;
		static constexpr uint32_t										MX_MAX_NESTING = 8;
		static constexpr size_t											MX_MAX_SIGNATURES = 256;
		static constexpr size_t											MX_MAX_CERTS = 1024;


		// == Types.
		/** A certificate. */
		struct MX_CERT {
			uint64_t													ui64Offset = 0;								/**< The file offset of the encoding (or 0 if not from the file). */
			bool														bFile = false;								/**< True if ui64Offset is meaningful. */
			std::vector<uint8_t>										vDer;										/**< The encoding. */
			size_t														sTbsOffset = 0;								/**< The offset of tbsCertificate in vDer. */
			size_t														sTbsSize = 0;								/**< The size of tbsCertificate. */
			uint32_t													ui32Version = 1;							/**< The version (1 to 3). */
			std::vector<uint8_t>										vSerial;									/**< The serial number. */
			std::wstring												wsSubject;									/**< The subject. */
			std::wstring												wsSubjectName;								/**< The subject's common name. */
			std::wstring												wsIssuer;									/**< The issuer. */
			std::wstring												wsIssuerName;								/**< The issuer's common name. */
			std::vector<uint8_t>										vSubjectRaw;								/**< The encoded subject. */
			std::vector<uint8_t>										vIssuerRaw;									/**< The encoded issuer. */
			int64_t														i64NotBefore = 0;							/**< The start of the validity period (seconds since 1970). */
			int64_t														i64NotAfter = 0;							/**< The end of the validity period. */
			uint32_t													ui32SigAlg = CAsn1::MX_OID_UNKNOWN;			/**< The signature algorithm. */
			std::wstring												wsSigAlg;									/**< The signature algorithm's name. */
			std::vector<uint8_t>										vSignature;									/**< The signature value. */
			uint32_t													ui32KeyAlg = CAsn1::MX_OID_UNKNOWN;			/**< The public-key algorithm. */
			uint32_t													ui32Curve = CAsn1::MX_OID_UNKNOWN;			/**< The curve (EC keys). */
			uint32_t													ui32KeyBits = 0;							/**< The key size. */
			std::vector<uint8_t>										vKey;										/**< The RSA modulus or the EC point. */
			std::vector<uint8_t>										vExponent;									/**< The RSA exponent. */
			bool														bKeyUsage = false;							/**< True if the key-usage extension is present. */
			uint16_t													ui16KeyUsage = 0;							/**< The key-usage bits (bit 0 = digitalSignature). */
			bool														bEku = false;								/**< True if the extended-key-usage extension is present. */
			std::vector<uint32_t>										vEku;										/**< The extended key usages (CAsn1::MX_OID). */
			std::vector<std::wstring>									vEkuText;									/**< The extended key usages as names. */
			bool														bBasicConstraints = false;					/**< True if basic constraints are present. */
			bool														bCa = false;								/**< True for a CA certificate. */
			int32_t														i32PathLen = -1;							/**< The path-length constraint, or -1. */
			std::vector<uint8_t>										vSki;										/**< The subject key identifier. */
			std::vector<uint8_t>										vAki;										/**< The authority key identifier. */
			uint8_t														ui8Sha1[20] = {};							/**< The SHA-1 fingerprint. */
			uint8_t														ui8Sha256[32] = {};							/**< The SHA-256 fingerprint. */
			bool														bSelfIssued = false;						/**< True if the subject equals the issuer. */
			uint8_t														ui8Source = MX_CS_EMBEDDED;					/**< The source (MX_CERT_SOURCE). */
			bool														bParsed = false;							/**< True if the certificate was decoded. */
		};

		/** A signer. */
		struct MX_SIGNER {
			bool														bValid = false;								/**< True if the SignerInfo was decoded. */
			int64_t														i64Version = 0;								/**< The version. */
			std::vector<uint8_t>										vIssuerRaw;									/**< The issuer of the signing certificate. */
			std::vector<uint8_t>										vSerial;									/**< The serial number of the signing certificate. */
			std::vector<uint8_t>										vSki;										/**< The subject key identifier (version 3). */
			size_t														sCert = SIZE_MAX;							/**< The signing certificate. */
			uint32_t													ui32DigestAlg = CAsn1::MX_OID_UNKNOWN;		/**< The digest algorithm. */
			uint32_t													ui32SigAlg = CAsn1::MX_OID_UNKNOWN;			/**< The signature algorithm. */
			std::vector<uint8_t>										vSignature;									/**< The signature value. */
			uint64_t													ui64SignatureOffset = 0;					/**< The file offset of the signature value. */
			bool														bSignedAttrs = false;						/**< True if signed attributes are present. */
			bool														bAttrsIndefinite = false;					/**< True if the signed attributes use an indefinite length. */
			std::vector<uint8_t>										vSignedAttrs;								/**< The signed attributes re-tagged as a SET (what was signed). */
			std::vector<uint8_t>										vMessageDigest;								/**< The messageDigest attribute. */
			bool														bSigningTime = false;						/**< True if a signingTime attribute is present. */
			int64_t														i64SigningTime = 0;							/**< The signingTime attribute. */
			uint32_t													ui32ContentType = CAsn1::MX_OID_UNKNOWN;	/**< The contentType attribute. */
			std::wstring												wsProgramName;								/**< The program description (SpcSpOpusInfo). */
			std::wstring												wsProgramUrl;								/**< The program information URL (SpcSpOpusInfo). */
			std::vector<std::wstring>									vSignedAttrNames;							/**< The signed attributes. */
			std::vector<std::wstring>									vUnsignedAttrNames;							/**< The unsigned attributes. */
			uint32_t													ui32Node = CAsn1::MX_NONE;					/**< The SignerInfo element. */
			uint32_t													ui32SignedAttrsNode = CAsn1::MX_NONE;		/**< The signed-attributes element. */
			uint32_t													ui32UnsignedAttrsNode = CAsn1::MX_NONE;		/**< The unsigned-attributes element. */
		};

		/** A timestamp. */
		struct MX_TIMESTAMP {
			uint8_t														ui8Type = MX_TS_NONE;						/**< The type (MX_TIMESTAMP_TYPE). */
			bool														bTime = false;								/**< True if the time was decoded. */
			int64_t														i64Time = 0;								/**< The time (seconds since 1970, UTC). */
			uint32_t													ui32DigestAlg = CAsn1::MX_OID_UNKNOWN;		/**< The imprint (RFC 3161) or countersigner digest algorithm. */
			std::vector<uint8_t>										vImprint;									/**< The bound digest (message imprint or messageDigest). */
			MX_SIGNER													sSigner;									/**< The timestamp authority's signer. */
			std::vector<size_t>											vCerts;										/**< The certificates available to the timestamp. */
			std::vector<uint8_t>										vContent;									/**< The signed content (TSTInfo) for RFC 3161 tokens. */
			bool														bContentOctets = false;						/**< True if the content digest covers OCTET STRING content. */
			std::vector<uint8_t>										vSerial;									/**< The TSTInfo serial number. */
			std::wstring												wsPolicy;									/**< The TSA policy. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the token or countersignature. */
			uint64_t													ui64Size = 0;								/**< The encoded size. */
			uint32_t													ui32Node = CAsn1::MX_NONE;					/**< The token or countersignature element. */
		};

		/** Verification results of one signature. */
		struct MX_RESULTS {
			uint8_t														ui8States[MX_CK_TOTAL] = {};				/**< The states (MX_STATE). */
			std::wstring												wsDetails[MX_CK_TOTAL];						/**< The details. */
			std::vector<uint8_t>										vCalculated;								/**< The calculated image digest. */
			bool														bCalculated = false;						/**< True if vCalculated is set. */
			bool														bContiguousMatch = false;					/**< True if only the contiguous procedure matched. */
			std::vector<size_t>											vChain;										/**< The publisher chain (signer first). */
			std::vector<size_t>											vTimestampChain;							/**< The timestamp chain (authority first). */
			std::vector<MX_CERT>										vExtraCerts;								/**< Certificates found outside the signature (store or network). */
			std::vector<size_t>											vExtraChain;								/**< Indices into vExtraCerts appended to the publisher chain. */
			uint32_t													ui32Policy = MX_P_AUTHENTICODE;				/**< The policy used. */
			uint32_t													ui32Revocation = MX_RV_CACHE;				/**< The revocation setting used. */
			uint8_t														ui8Status = MX_ST_NOT_CHECKED;				/**< The overall status (MX_STATUS). */
			std::wstring												wsSummary;									/**< A one-line summary. */
			int64_t														i64VerifiedAt = 0;							/**< When verification ran. */
			bool														bWindows = false;							/**< True if Windows evaluated the signature (WinVerifyTrust). */
			uint32_t													ui32Windows = 0;							/**< The WinVerifyTrust result. */
			std::wstring												wsWindows;									/**< The WinVerifyTrust result as text. */
			bool														bTrustedRoot = false;						/**< True if the chain ends at a root trusted by the operating system. */
		};

		/** A logical signature. */
		struct MX_SIGNATURE {
			size_t														sEntry = 0;									/**< The physical entry. */
			size_t														sParent = SIZE_MAX;							/**< The parent signature (nested signatures). */
			uint32_t													ui32Depth = 0;								/**< The nesting depth. */
			std::wstring												wsPath;										/**< The name (for example "Nested signature 1"). */
			uint32_t													ui32Node = CAsn1::MX_NONE;					/**< The ContentInfo element. */
			uint64_t													ui64Offset = 0;								/**< The file offset of the ContentInfo. */
			uint64_t													ui64Size = 0;								/**< The encoded size of the ContentInfo. */
			int64_t														i64Version = 0;								/**< The SignedData version. */
			std::vector<uint32_t>										vDigestAlgs;								/**< The SignedData digest algorithms. */
			uint32_t													ui32ContentType = CAsn1::MX_OID_UNKNOWN;	/**< The encapsulated content type. */
			std::wstring												wsContentType;								/**< The content type's name. */
			std::vector<uint8_t>										vContent;									/**< The bytes covered by the messageDigest attribute. */
			bool														bPeImage = false;							/**< True for SPC_PE_IMAGE_DATA. */
			uint32_t													ui32ImageDigestAlg = CAsn1::MX_OID_UNKNOWN;	/**< The image digest algorithm. */
			std::vector<uint8_t>										vImageDigest;								/**< The recorded image digest. */
			std::vector<size_t>											vCerts;										/**< The certificates in this SignedData. */
			MX_SIGNER													sSigner;									/**< The signer. */
			size_t														sSignerIndex = 0;							/**< The index of the signer in signerInfos. */
			size_t														sSignerCount = 1;							/**< The number of signers in signerInfos. */
			MX_TIMESTAMP												tTimestamp;									/**< The timestamp. */
			std::vector<size_t>											vChain;										/**< The publisher chain built from embedded certificates. */
			std::vector<size_t>											vTimestampChain;							/**< The timestamp chain built from embedded certificates. */
			MX_RESULTS													rResults;									/**< The verification results. */
			std::vector<std::wstring>									vProblems;									/**< Structural problems. */
		};

		/** A categorized byte range inside an entry's payload. */
		struct MX_RANGE {
			uint64_t													ui64Start = 0;								/**< The offset in the payload. */
			uint64_t													ui64Size = 0;								/**< The size. */
			uint8_t														ui8Kind = MX_BK_SIGNED_DATA;				/**< The category (MX_BYTE_KIND). */
		};

		/** A physical certificate-table entry. */
		struct MX_ENTRY {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Length = 0;								/**< dwLength. */
			uint16_t													ui16Revision = 0;							/**< wRevision. */
			uint16_t													ui16Type = 0;								/**< wCertificateType. */
			bool														bHeader = false;							/**< True if the 8-byte header was read. */
			uint64_t													ui64Available = 0;							/**< The payload bytes available (dwLength - 8, clamped). */
			uint32_t													ui32Padding = 0;							/**< Alignment padding after dwLength. */
			bool														bAligned = true;							/**< True if the entry starts on an 8-byte boundary relative to the table. */
			CAsn1														aTree;										/**< The parsed payload. */
			bool														bParsed = false;							/**< True if the payload parsed as ASN.1. */
			uint64_t													ui64Encoded = 0;							/**< The size of the PKCS #7 object. */
			uint64_t													ui64ZeroPadding = 0;						/**< Zero bytes after the PKCS #7 object. */
			uint64_t													ui64Trailing = 0;							/**< Non-zero bytes after the PKCS #7 object. */
			std::vector<size_t>											vSignatures;								/**< The logical signatures. */
			std::vector<size_t>											vCerts;										/**< The certificates of a WIN_CERT_TYPE_X509 entry. */
			std::vector<MX_RANGE>										vRanges;									/**< Categorized payload ranges. */
			std::vector<std::wstring>									vProblems;									/**< Problems. */
		};

		/** A region of the Authenticode hash. */
		struct MX_REGION {
			uint8_t														ui8Kind = MX_RK_HEADERS;					/**< The kind (MX_REGION_KIND). */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint64_t													ui64Size = 0;								/**< The size. */
			bool														bHashed = false;							/**< True if the specification procedure hashes it. */
			bool														bHashedContiguous = false;					/**< True if the contiguous procedure hashes it. */
			size_t														sSection = SIZE_MAX;						/**< The section (MX_RK_SECTION). */
		};

		/** An issue. */
		struct MX_ISSUE {
			uint8_t														ui8Severity = MX_SV_ERROR;					/**< The severity (MX_SEVERITY). */
			uint8_t														ui8Kind = MX_IK_STRUCTURE;					/**< The kind (MX_ISSUE_KIND). */
			std::wstring												wsText;										/**< The description. */
			bool														bOffset = false;							/**< True if ui64Offset is set. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			size_t														sEntry = SIZE_MAX;							/**< The entry, or SIZE_MAX. */
			size_t														sSignature = SIZE_MAX;						/**< The signature, or SIZE_MAX. */
		};

		/** A catalog member. */
		struct MX_CATALOG_MEMBER {
			std::wstring												wsTag;										/**< The member tag. */
			std::vector<uint8_t>										vIdentifier;								/**< The raw subject identifier. */
			uint32_t													ui32DigestAlg = CAsn1::MX_OID_UNKNOWN;		/**< The digest algorithm. */
			std::vector<uint8_t>										vDigest;									/**< The member digest. */
			uint32_t													ui32SubjectType = CAsn1::MX_OID_UNKNOWN;	/**< The subject type (PE image, cabinet, SIP). */
			std::wstring												wsFile;										/**< The "File" name/value, if present. */
			std::wstring												wsOsAttr;									/**< The "OSAttr" name/value, if present. */
		};

		/** Verification settings. */
		struct MX_SETTINGS {
			uint32_t													ui32Policy = MX_P_AUTHENTICODE;				/**< The policy (MX_POLICY). */
			uint32_t													ui32Revocation = MX_RV_CACHE;				/**< The revocation setting (MX_REVOCATION). */
		};

		/** The trust hook: completes the chain, trust, policy, and revocation checks of a signature. */
		typedef std::function<void ( const CPeSignatures &, size_t, const MX_SETTINGS &, MX_RESULTS & )>	MX_TRUST_HOOK;


		// == Functions.
		/**
		 * Reads the attribute certificate table of a PE file.
		 *
		 * \param _poPe The PE file.
		 * \return Returns true if the table exists.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Reads a catalog (.cat) file.
		 *
		 * \param _wsPath The path (for display).
		 * \param _pui8Data The file contents.
		 * \param _sSize The size of the file.
		 * \return Returns true if the file is a signed catalog.
		 **/
		bool															LoadCatalog( const std::wstring &_wsPath, const uint8_t * _pui8Data, size_t _sSize );

		/**
		 * Verifies a signature.  Thread-safe with respect to other const functions; reads the file through its own handle.
		 *
		 * \param _sSignature The signature.
		 * \param _sSettings The settings.
		 * \param _abCancel Set by another thread to stop.
		 * \return Returns the results.
		 **/
		MX_RESULTS														Verify( size_t _sSignature, const MX_SETTINGS &_sSettings, const std::atomic<bool> &_abCancel ) const;

		/**
		 * Stores verification results.
		 *
		 * \param _sSignature The signature.
		 * \param _rResults The results.
		 **/
		void															SetResults( size_t _sSignature, const MX_RESULTS &_rResults );

		/**
		 * Clears every verification result.
		 **/
		void															ClearResults();

		/**
		 * Sets the hook that evaluates trust with the operating system.
		 *
		 * \param _thHook The hook, or an empty function.
		 **/
		void															SetTrustHook( const MX_TRUST_HOOK &_thHook ) { m_thHook = _thHook; }

		/**
		 * Calculates the Authenticode digest of the PE file.
		 *
		 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
		 * \param _bContiguous True to hash everything except the excluded fields and the certificate table; false for the specification procedure.
		 * \param _vDigest Receives the digest.
		 * \param _abCancel Set by another thread to stop.
		 * \return Returns true if the digest was calculated.
		 **/
		bool															CalculateDigest( uint32_t _ui32Alg, bool _bContiguous, std::vector<uint8_t> &_vDigest, const std::atomic<bool> &_abCancel ) const;

		/**
		 * Finds catalog members that match the PE file.
		 *
		 * \param _csCatalog The catalog (loaded with LoadCatalog()).
		 * \param _abCancel Set by another thread to stop.
		 * \param _vDigests Receives the PE file's digests that were calculated (algorithm, digest).
		 * \return Returns the indices of the matching members.
		 **/
		std::vector<size_t>												MatchCatalog( const CPeSignatures &_csCatalog, const std::atomic<bool> &_abCancel, std::vector<std::pair<uint32_t, std::vector<uint8_t>>> &_vDigests ) const;

		/**
		 * Gets the raw-byte categories of part of an entry.
		 *
		 * \param _sEntry The entry.
		 * \param _ui64Start The offset within the entry (0 = the WIN_CERTIFICATE header).
		 * \param _sCount The number of bytes.
		 * \return Returns one MX_BYTE_KIND per byte.
		 **/
		std::vector<uint8_t>											ByteKinds( size_t _sEntry, uint64_t _ui64Start, size_t _sCount ) const;

		/**
		 * Reads bytes of an entry from the file.
		 *
		 * \param _sEntry The entry.
		 * \param _ui64Start The offset within the entry.
		 * \param _sCount The number of bytes.
		 * \return Returns the bytes that could be read.
		 **/
		std::vector<uint8_t>											EntryBytes( size_t _sEntry, uint64_t _ui64Start, size_t _sCount ) const;

		/**
		 * Gets the encoded PKCS #7 object of an entry (without padding).
		 *
		 * \param _sEntry The entry.
		 * \return Returns the bytes.
		 **/
		std::vector<uint8_t>											Pkcs7( size_t _sEntry ) const;

		/**
		 * Determines whether a security directory is present.
		 *
		 * \return Returns true if IMAGE_DIRECTORY_ENTRY_SECURITY is set.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Determines whether this object holds a catalog.
		 *
		 * \return Returns true after LoadCatalog().
		 **/
		bool															IsCatalog() const { return m_bCatalog; }

		/**
		 * Gets the file offset of the table.
		 *
		 * \return Returns the offset from the data directory.
		 **/
		uint64_t														TableOffset() const { return m_ui64TableOffset; }

		/**
		 * Gets the size of the table.
		 *
		 * \return Returns the size from the data directory.
		 **/
		uint64_t														TableSize() const { return m_ui64TableSize; }

		/**
		 * Gets the file offset of the security data-directory entry.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														DirectoryEntryOffset() const { return m_ui64DirEntry; }

		/**
		 * Gets the entries.
		 *
		 * \return Returns the physical entries.
		 **/
		const std::vector<MX_ENTRY> &									Entries() const { return m_vEntries; }

		/**
		 * Gets the signatures.
		 *
		 * \return Returns the logical signatures.
		 **/
		const std::vector<MX_SIGNATURE> &								Signatures() const { return m_vSignatures; }

		/**
		 * Gets the certificates.
		 *
		 * \return Returns the distinct certificates.
		 **/
		const std::vector<MX_CERT> &									Certificates() const { return m_vCerts; }

		/**
		 * Gets the coverage regions.
		 *
		 * \return Returns the regions in file order.
		 **/
		const std::vector<MX_REGION> &									Regions() const { return m_vRegions; }

		/**
		 * Gets the issues.
		 *
		 * \return Returns structural and verification issues.
		 **/
		std::vector<MX_ISSUE>											Issues() const;

		/**
		 * Gets the catalog members (after LoadCatalog()).
		 *
		 * \return Returns the members.
		 **/
		const std::vector<MX_CATALOG_MEMBER> &							CatalogMembers() const { return m_vMembers; }

		/**
		 * Gets the path of the file.
		 *
		 * \return Returns the path.
		 **/
		const std::wstring &											Path() const { return m_wsPath; }

		/**
		 * Gets the overall status of an entry.
		 *
		 * \param _sEntry The entry.
		 * \return Returns the status (MX_STATUS).
		 **/
		uint8_t															EntryStatus( size_t _sEntry ) const;

		/**
		 * Counts the timestamped signatures.
		 *
		 * \return Returns the number of signatures with a timestamp.
		 **/
		size_t															TimestampedCount() const;

		/**
		 * Gets a certificate of a chain, including certificates found by the trust hook.
		 *
		 * \param _rResults The results that hold extra certificates.
		 * \param _sIndex The index (indices at or above Certificates().size() refer to _rResults.vExtraCerts).
		 * \return Returns the certificate, or nullptr.
		 **/
		const MX_CERT *													ChainCert( const MX_RESULTS &_rResults, size_t _sIndex ) const;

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
		static uint8_t													VerifyWithKey( const MX_CERT &_cCert, uint32_t _ui32SigAlg, uint32_t _ui32DigestAlg, const uint8_t * _pui8Data, size_t _sSize,
																			const std::vector<uint8_t> &_vSignature );

		/**
		 * Decodes a certificate.
		 *
		 * \param _pui8Der The encoding.
		 * \param _sSize The size.
		 * \param _cCert Receives the certificate.
		 * \return Returns true if the certificate was decoded.
		 **/
		static bool														ParseCertificate( const uint8_t * _pui8Der, size_t _sSize, MX_CERT &_cCert );

		/**
		 * Hashes data.
		 *
		 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
		 * \param _pui8Data The data.
		 * \param _sSize The size.
		 * \param _vDigest Receives the digest.
		 * \return Returns true if the algorithm is supported.
		 **/
		static bool														Digest( uint32_t _ui32Alg, const uint8_t * _pui8Data, size_t _sSize, std::vector<uint8_t> &_vDigest );

		/**
		 * Gets the digest algorithm implied by a signature algorithm.
		 *
		 * \param _ui32SigAlg The signature algorithm (CAsn1::MX_OID).
		 * \return Returns the digest algorithm, or MX_OID_UNKNOWN.
		 **/
		static uint32_t													DigestOfSignature( uint32_t _ui32SigAlg );

		/**
		 * Gets the name of a WIN_CERTIFICATE type.
		 *
		 * \param _ui16Type The type.
		 * \return Returns the name.
		 **/
		static std::wstring												TypeName( uint16_t _ui16Type );

		/**
		 * Gets the name of a check.
		 *
		 * \param _ui32Check The check (MX_CHECK).
		 * \return Returns the name.
		 **/
		static std::wstring												CheckName( uint32_t _ui32Check );

		/**
		 * Gets the name of a state.
		 *
		 * \param _ui8State The state (MX_STATE).
		 * \return Returns the name.
		 **/
		static std::wstring												StateName( uint8_t _ui8State );

		/**
		 * Gets the name of a status.
		 *
		 * \param _ui8Status The status (MX_STATUS).
		 * \return Returns the name.
		 **/
		static std::wstring												StatusName( uint8_t _ui8Status );

		/**
		 * Gets the name of a timestamp type.
		 *
		 * \param _ui8Type The type (MX_TIMESTAMP_TYPE).
		 * \return Returns the name.
		 **/
		static std::wstring												TimestampTypeName( uint8_t _ui8Type );

		/**
		 * Gets the name of a region kind.
		 *
		 * \param _ui8Kind The kind (MX_REGION_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												RegionName( uint8_t _ui8Kind );

		/**
		 * Gets the name of a byte category.
		 *
		 * \param _ui8Kind The kind (MX_BYTE_KIND).
		 * \return Returns the name.
		 **/
		static std::wstring												ByteKindName( uint8_t _ui8Kind );

		/**
		 * Describes the key-usage bits.
		 *
		 * \param _ui16Bits The bits.
		 * \return Returns the names.
		 **/
		static std::wstring												KeyUsageText( uint16_t _ui16Bits );

		/**
		 * Describes a public key.
		 *
		 * \param _cCert The certificate.
		 * \return Returns the algorithm and size.
		 **/
		static std::wstring												KeyText( const MX_CERT &_cCert );

		/**
		 * Gets the digest size of an algorithm.
		 *
		 * \param _ui32Alg The digest algorithm (CAsn1::MX_OID).
		 * \return Returns the size in bytes, or 0.
		 **/
		static size_t													DigestSize( uint32_t _ui32Alg );


	protected :
		// == Members.
		/** The path of the file. */
		std::wstring													m_wsPath;
		/** The size of the file. */
		uint64_t														m_ui64FileSize = 0;
		/** True if a security directory is present. */
		bool															m_bPresent = false;
		/** True after LoadCatalog(). */
		bool															m_bCatalog = false;
		/** The table offset. */
		uint64_t														m_ui64TableOffset = 0;
		/** The table size. */
		uint64_t														m_ui64TableSize = 0;
		/** The bytes of the table that are inside the file. */
		uint64_t														m_ui64TableInFile = 0;
		/** The offset of the CheckSum field. */
		uint64_t														m_ui64Checksum = 0;
		/** The offset of the security data-directory entry. */
		uint64_t														m_ui64DirEntry = 0;
		/** True if the directory entry exists in the headers. */
		bool															m_bDirEntry = false;
		/** SizeOfHeaders. */
		uint64_t														m_ui64Headers = 0;
		/** Raw section ranges (offset, size), in table order. */
		std::vector<std::pair<uint64_t, uint64_t>>						m_vSections;
		/** The entries. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The signatures. */
		std::vector<MX_SIGNATURE>										m_vSignatures;
		/** The certificates. */
		std::vector<MX_CERT>											m_vCerts;
		/** The coverage regions. */
		std::vector<MX_REGION>											m_vRegions;
		/** Table-level issues. */
		std::vector<MX_ISSUE>											m_vTableIssues;
		/** Catalog members. */
		std::vector<MX_CATALOG_MEMBER>									m_vMembers;
		/** The catalog bytes (catalogs are read from memory). */
		std::vector<uint8_t>											m_vCatalogData;
		/** The trust hook. */
		MX_TRUST_HOOK													m_thHook;


		// == Functions.
		/**
		 * Decodes a ContentInfo holding SignedData and adds its signatures.
		 *
		 * \param _sEntry The entry.
		 * \param _ui32ContentInfo The ContentInfo element.
		 * \param _sParent The parent signature, or SIZE_MAX.
		 * \param _ui32Depth The nesting depth.
		 * \param _sNestedCounter The counter used to name nested signatures.
		 **/
		void															ParseSignedData( size_t _sEntry, uint32_t _ui32ContentInfo, size_t _sParent, uint32_t _ui32Depth, size_t &_sNestedCounter );

		/**
		 * Decodes a SignerInfo.
		 *
		 * \param _aTree The tree.
		 * \param _ui32Node The SignerInfo element.
		 * \param _vCerts The certificates to search for the signing certificate.
		 * \param _sSigner Receives the signer.
		 * \param _vProblems Receives problems.
		 **/
		void															ParseSigner( const CAsn1 &_aTree, uint32_t _ui32Node, const std::vector<size_t> &_vCerts, MX_SIGNER &_sSigner, std::vector<std::wstring> &_vProblems ) const;

		/**
		 * Adds the certificates of a SignedData certificates element.
		 *
		 * \param _aTree The tree.
		 * \param _ui32Node The [0] certificates element.
		 * \param _vCerts Receives the certificate indices.
		 **/
		void															AddCertificates( const CAsn1 &_aTree, uint32_t _ui32Node, std::vector<size_t> &_vCerts );

		/**
		 * Builds a chain from embedded certificates.
		 *
		 * \param _sLeaf The first certificate.
		 * \param _vCandidates The certificates that may be used.
		 * \return Returns the chain (leaf first).
		 **/
		std::vector<size_t>												BuildChain( size_t _sLeaf, const std::vector<size_t> &_vCandidates ) const;

		/**
		 * Verifies a signer's content digest and signature.
		 *
		 * \param _sSigner The signer.
		 * \param _vContent The signed content.
		 * \param _wsDetails Receives a description.
		 * \return Returns the state (MX_STATE).
		 **/
		uint8_t															VerifySigner( const MX_SIGNER &_sSigner, const std::vector<uint8_t> &_vContent, std::wstring &_wsDetails ) const;

		/**
		 * Builds the coverage regions.
		 **/
		void															BuildRegions();

		/**
		 * Decodes the members of a catalog's certificate trust list.
		 *
		 * \param _sSignature The catalog signature.
		 **/
		void															ParseCtl( size_t _sSignature );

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
		static bool														EncapsulatedContent( const CAsn1 &_aTree, uint32_t _ui32EncapContentInfo, uint32_t &_ui32ContentType, uint32_t &_ui32Content,
																			std::vector<uint8_t> &_vSigned );
	};

}	// namespace mx
