#include "MXSymbolManager.h"
#include "MXSymbolServer.h"
#include "../PE/MXPeDebugInfo.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <filesystem>

namespace mx {

	// == Functions.
	/**
	 * Finds the symbol that contains or precedes an RVA.
	 *
	 * \param _ui32Rva The RVA.
	 * \param _ui32Displacement Receives the distance from the symbol.
	 * \param _bExactOnly If true, only a symbol that starts at the RVA or whose known size covers it is returned.
	 * \return Returns the symbol, or nullptr.
	 **/
	const CPdbFile::MX_SYMBOL * CSymbolManager::MX_SYMBOL_SET::Find( uint32_t _ui32Rva, uint32_t &_ui32Displacement, bool _bExactOnly ) const {
		_ui32Displacement = 0;
		auto aIt = std::upper_bound( vSymbols.begin(), vSymbols.end(), _ui32Rva, []( uint32_t _ui32V, const CPdbFile::MX_SYMBOL &_sSym ) { return _ui32V < _sSym.ui32Rva; } );
		const CPdbFile::MX_SYMBOL * psBest = nullptr;
		size_t sSteps = 0;
		while ( aIt != vSymbols.begin() && sSteps++ < 64 ) {
			--aIt;
			const CPdbFile::MX_SYMBOL & sSym = (*aIt);
			const bool bCovers = sSym.ui32Rva == _ui32Rva || (sSym.bSizeKnown && _ui32Rva - sSym.ui32Rva < sSym.ui32Size);
			if ( bCovers ) {
				if ( !psBest || (psBest->ui32Kind == CPdbFile::MX_SK_LABEL && sSym.ui32Kind != CPdbFile::MX_SK_LABEL) ||
					(sSym.ui32Kind == CPdbFile::MX_SK_FUNCTION && psBest->ui32Kind != CPdbFile::MX_SK_FUNCTION && psBest->ui32Rva == sSym.ui32Rva) ) { psBest = &sSym; }
				if ( psBest->ui32Kind == CPdbFile::MX_SK_FUNCTION ) { break; }
				continue;
			}
			if ( psBest ) { break; }
			if ( !_bExactOnly && !sSym.bSizeKnown ) {
				psBest = &sSym;
				break;
			}
			if ( sSym.bSizeKnown ) { break; }
		}
		if ( psBest ) { _ui32Displacement = _ui32Rva - psBest->ui32Rva; }
		return psBest;
	}

	/**
	 * Gets the service.
	 *
	 * \return Returns the single instance.
	 **/
	CSymbolManager & CSymbolManager::Instance() {
		static CSymbolManager smManager;
		return smManager;
	}

	/**
	 * Stops every search and waits for the worker threads.  Call before the program exits.
	 **/
	void CSymbolManager::Shutdown() {
		std::vector<std::thread> vThreads;
		{
			std::lock_guard<std::mutex> lgLock( m_mLock );
			for ( auto & aWeak : m_vSearches ) {
				if ( auto aState = aWeak.lock() ) { aState->bCancel = true; }
			}
			m_vSearches.clear();
			vThreads.swap( m_vThreads );
		}
		for ( auto & aThread : vThreads ) {
			if ( aThread.joinable() ) { aThread.join(); }
		}
		std::lock_guard<std::mutex> lgLock( m_mLock );
		m_mSets.clear();
		m_vListeners.clear();
	}

	/**
	 * Gets the cache folder in effect.
	 *
	 * \return Returns the configured folder, or the default.
	 **/
	std::wstring CSymbolManager::CacheDir() const {
		return m_sSettings.wsCacheDir.size() ? m_sSettings.wsCacheDir : CSymbolServer::DefaultCacheDir();
	}

	/**
	 * Gets the servers in effect, in search order.
	 *
	 * \return Returns the server URLs.
	 **/
	std::vector<std::wstring> CSymbolManager::Servers() const {
		std::vector<std::wstring> vRet;
		if ( m_sSettings.bMicrosoftServer ) { vRet.push_back( _DEC_WS_7599E24D_https___msdl_microsoft_com_download_symbols ); }
		for ( auto & aServer : m_sSettings.vServers ) {
			if ( aServer.size() ) { vRet.push_back( aServer ); }
		}
		if ( m_sSettings.wsPrivateServer.size() ) { vRet.push_back( m_sSettings.wsPrivateServer ); }
		return vRet;
	}

	/**
	 * Starts a search on a worker thread.
	 *
	 * \param _eExpected The expected identity.
	 * \param _ui32Sources The sources (MX_SEARCH_SOURCES).
	 * \return Returns the state to poll, or nullptr if the thread could not start.
	 **/
	std::shared_ptr<CSymbolManager::MX_SEARCH_STATE> CSymbolManager::BeginSearch( const MX_EXPECTED &_eExpected, uint32_t _ui32Sources ) {
		try {
			auto pssState = std::make_shared<MX_SEARCH_STATE>();
			std::lock_guard<std::mutex> lgLock( m_mLock );
			bool bAnyLive = false;
			for ( auto & aWeak : m_vSearches ) {
				if ( auto aState = aWeak.lock() ) { bAnyLive = bAnyLive || !aState->bDone; }
			}
			if ( !bAnyLive ) {
				for ( auto & aThread : m_vThreads ) {
					if ( aThread.joinable() ) { aThread.join(); }
				}
				m_vThreads.clear();
			}
			m_vSearches.erase( std::remove_if( m_vSearches.begin(), m_vSearches.end(), []( const std::weak_ptr<MX_SEARCH_STATE> &_wpState ) {
				auto aState = _wpState.lock();
				return !aState || aState->bDone;
			} ), m_vSearches.end() );
			m_vThreads.emplace_back( RunSearch, pssState, _eExpected, _ui32Sources, m_sSettings, CacheDir(), Servers() );
			m_vSearches.push_back( pssState );
			return pssState;
		}
		catch ( ... ) { return nullptr; }
	}

	/**
	 * Examines a file and compares its identity with the expected identity.
	 *
	 * \param _wsPath The file.
	 * \param _ui32Source Where it was found (MX_SOURCE).
	 * \param _wsSourceText The folder or server.
	 * \param _eExpected The expected identity.
	 * \param _ui32ChecksumMode The checksum policy (MX_CHECKSUM_MODE).
	 * \return Returns the candidate.
	 **/
	CSymbolManager::MX_CANDIDATE CSymbolManager::Examine( const std::wstring &_wsPath, uint32_t _ui32Source, const std::wstring &_wsSourceText, const MX_EXPECTED &_eExpected, uint32_t _ui32ChecksumMode ) {
		MX_CANDIDATE cRet;
		cRet.wsPath = _wsPath;
		cRet.ui32Source = _ui32Source;
		cRet.wsSourceText = _wsSourceText;
		if ( !CPdbFile::ReadIdentity( _wsPath, cRet.iIdentity ) ) {
			cRet.ui32Match = MX_M_UNREADABLE;
			cRet.wsDetails = cRet.iIdentity.wsError.size() ? cRet.iIdentity.wsError : _DEC_WS_E22C602B_The_file_is_not_a_readable_symbol_file_;
			return cRet;
		}
		const CPdbFile::MX_IDENTITY & iId = cRet.iIdentity;
		const bool bFormatOk = (_eExpected.ui32Format == CPdbFile::MX_F_MSF7 && iId.ui32Format == CPdbFile::MX_F_MSF7) ||
			(_eExpected.ui32Format == CPdbFile::MX_F_PORTABLE && iId.ui32Format == CPdbFile::MX_F_PORTABLE) ||
			(_eExpected.ui32Format == CPdbFile::MX_F_MSF2 && (iId.ui32Format == CPdbFile::MX_F_MSF2 || iId.ui32Format == CPdbFile::MX_F_MSF7));
		if ( !bFormatOk ) {
			cRet.ui32Match = MX_M_WRONG_FORMAT;
			cRet.wsDetails = _DEC_WS_6AB31675_The_file_is_a_ + CPdbFile::FormatName( iId.ui32Format ) + _DEC_WS_D301AD23___the_image_expects_a_ + CPdbFile::FormatName( _eExpected.ui32Format ) + _DEC_WS_0ED4E242__;
			return cRet;
		}
		if ( _eExpected.ui32Format == CPdbFile::MX_F_MSF2 ) {
			cRet.bGuid = iId.ui32Signature == _eExpected.ui32Signature;
			cRet.bAge = iId.ui32Age == _eExpected.ui32Age;
		}
		else if ( _eExpected.ui32Format == CPdbFile::MX_F_PORTABLE ) {
			cRet.bGuid = std::equal( iId.ui8Guid, iId.ui8Guid + 16, _eExpected.ui8Guid );
			cRet.bAge = iId.ui32Stamp == _eExpected.ui32Stamp;
		}
		else {
			cRet.bGuid = std::equal( iId.ui8Guid, iId.ui8Guid + 16, _eExpected.ui8Guid );
			cRet.bAge = iId.ui32Age == _eExpected.ui32Age || (iId.bDbiAge && iId.ui32DbiAge == _eExpected.ui32Age);
		}
		if ( !cRet.bGuid || !cRet.bAge ) {
			cRet.ui32Match = MX_M_MISMATCH;
			const std::wstring wsWhat = _eExpected.ui32Format == CPdbFile::MX_F_PORTABLE ? _DEC_WS_554E9F08_stamp : _DEC_WS_A13010B2_age;
			if ( !cRet.bGuid && !cRet.bAge ) { cRet.wsDetails = (_eExpected.ui32Format == CPdbFile::MX_F_MSF2 ? _DEC_WS_2C7983E2_Signature : _DEC_WS_1DFA2206_GUID) + _DEC_WS_FCCF203E__and_ + wsWhat + _DEC_WS_813F42DC__differ__this_is_a_different_build_; }
			else if ( !cRet.bGuid ) { cRet.wsDetails = (_eExpected.ui32Format == CPdbFile::MX_F_MSF2 ? _DEC_WS_BF4C0B5C_The_signature_differs : _DEC_WS_51F5F122_The_GUID_differs) + _DEC_WS_C7F0327B___this_is_a_different_build_; }
			else { cRet.wsDetails = _DEC_WS_000B625B_The_ + wsWhat + _DEC_WS_32555F7D__differs__ + CPeDebugInfo::Dec( _eExpected.ui32Format == CPdbFile::MX_F_PORTABLE ? iId.ui32Stamp : iId.ui32Age ) + _DEC_WS_FB834069__instead_of_ +
				CPeDebugInfo::Dec( _eExpected.ui32Format == CPdbFile::MX_F_PORTABLE ? _eExpected.ui32Stamp : _eExpected.ui32Age ) + _DEC_WS_6B9DCF24____the_file_was_rebuilt_or_relinked_; }
			return cRet;
		}
		cRet.ui32Match = MX_M_MATCH;
		cRet.wsDetails = _eExpected.ui32Format == CPdbFile::MX_F_PORTABLE ? _DEC_WS_12DD044F_GUID_and_stamp_match_ : (_eExpected.ui32Format == CPdbFile::MX_F_MSF2 ? _DEC_WS_F2F98B46_Signature_and_age_match_ : _DEC_WS_35081E83_GUID_and_age_match_);
		if ( _ui32ChecksumMode != MX_CM_IGNORE && _eExpected.vChecksum.size() ) {
			std::string sAlg;
			for ( char cC : _eExpected.sChecksumAlgorithm ) { sAlg.push_back( (cC >= 'a' && cC <= 'z') ? char( cC - 32 ) : cC ); }
			if ( sAlg == _DEC_S_3A9791FB_SHA256 ) {
				std::vector<uint8_t> vDigest;
				if ( CPdbFile::Sha256( _wsPath, iId, vDigest ) ) {
					cRet.bChecksumChecked = true;
					cRet.bChecksumMatch = vDigest == _eExpected.vChecksum;
					if ( cRet.bChecksumMatch ) { cRet.wsDetails += _DEC_WS_500CA387___The_SHA256_checksum_matches_; }
					else {
						cRet.ui32Match = MX_M_CHECKSUM;
						cRet.wsDetails += iId.ui32Format == CPdbFile::MX_F_PORTABLE ? _DEC_WS_88F0AEDF___The_SHA256_checksum_does_not_match__the_file_was_modified_ :
							_DEC_WS_3EE73100___The_SHA256_checksum_does_not_match_the_whole_file_;
					}
				}
			}
			else { cRet.wsDetails += _DEC_WS_2685A109___The_checksum_algorithm_ + CPeDebugInfo::Utf8( _eExpected.sChecksumAlgorithm ) + _DEC_WS_07B27605__is_not_supported__so_it_was_not_verified_; }
		}
		cRet.bLoadable = cRet.ui32Match == MX_M_MATCH || (cRet.ui32Match == MX_M_CHECKSUM && _ui32ChecksumMode != MX_CM_REQUIRE);
		return cRet;
	}

	/**
	 * Loads the symbols of a candidate for an image.  Fails if the candidate is not loadable.
	 *
	 * \param _cCandidate The candidate.
	 * \param _wsImagePath The image.
	 * \param _vSections The sections of the image.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the symbols were loaded.
	 **/
	bool CSymbolManager::Load( const MX_CANDIDATE &_cCandidate, const std::wstring &_wsImagePath, const std::vector<MX_IMAGE_SECTION_HEADER> &_vSections, std::wstring &_wsError ) {
		_wsError.clear();
		if ( !_cCandidate.bLoadable ) {
			_wsError = _DEC_WS_A45804E2_The_symbol_file_does_not_match_the_image__so_it_was_not_loaded_;
			return false;
		}
		try {
			CPdbFile pfFile;
			if ( !pfFile.Load( _cCandidate.wsPath, _vSections ) ) {
				_wsError = pfFile.Identity().wsError.size() ? pfFile.Identity().wsError : _DEC_WS_49F03BCF_The_symbol_file_could_not_be_read_;
				return false;
			}
			if ( pfFile.Identity().ui32Format != _cCandidate.iIdentity.ui32Format || !std::equal( pfFile.Identity().ui8Guid, pfFile.Identity().ui8Guid + 16, _cCandidate.iIdentity.ui8Guid ) ||
				pfFile.Identity().ui32Signature != _cCandidate.iIdentity.ui32Signature || pfFile.Identity().ui32Age != _cCandidate.iIdentity.ui32Age ) {
				_wsError = _DEC_WS_57CE928C_The_symbol_file_changed_after_it_was_examined_;
				return false;
			}
			auto pssSet = std::make_shared<MX_SYMBOL_SET>();
			pssSet->wsImagePath = _wsImagePath;
			pssSet->wsPdbPath = _cCandidate.wsPath;
			pssSet->ui32Source = _cCandidate.ui32Source;
			pssSet->iIdentity = pfFile.Identity();
			pssSet->vSymbols = pfFile.Symbols();
			pssSet->sModules = pfFile.ModuleCount();
			pssSet->wsWarning = pfFile.Warning();
			pssSet->bChecksumWarning = _cCandidate.ui32Match == MX_M_CHECKSUM;
			{
				std::lock_guard<std::mutex> lgLock( m_mLock );
				m_mSets[Key( _wsImagePath )] = pssSet;
			}
			Notify( _wsImagePath );
			return true;
		}
		catch ( ... ) {
			_wsError = _DEC_WS_7F098598_Not_enough_memory_to_load_the_symbols_;
			return false;
		}
	}

	/**
	 * Registers an embedded symbol file (with no native symbols) for an image.
	 *
	 * \param _wsImagePath The image.
	 * \param _iIdentity The identity of the embedded file.
	 **/
	void CSymbolManager::LoadEmbedded( const std::wstring &_wsImagePath, const CPdbFile::MX_IDENTITY &_iIdentity ) {
		try {
			auto pssSet = std::make_shared<MX_SYMBOL_SET>();
			pssSet->wsImagePath = _wsImagePath;
			pssSet->wsPdbPath = _wsImagePath;
			pssSet->ui32Source = MX_SRC_EMBEDDED;
			pssSet->iIdentity = _iIdentity;
			pssSet->wsWarning = _DEC_WS_E55FDA85_The_embedded_Portable_PDB_describes_managed_code_by_metadata_token__it_has_no_native_symbol_addresses_;
			{
				std::lock_guard<std::mutex> lgLock( m_mLock );
				m_mSets[Key( _wsImagePath )] = pssSet;
			}
			Notify( _wsImagePath );
		}
		catch ( ... ) {}
	}

	/**
	 * Releases the symbols of an image.
	 *
	 * \param _wsImagePath The image.
	 * \return Returns true if symbols were loaded.
	 **/
	bool CSymbolManager::Unload( const std::wstring &_wsImagePath ) {
		bool bRet = false;
		{
			std::lock_guard<std::mutex> lgLock( m_mLock );
			bRet = m_mSets.erase( Key( _wsImagePath ) ) != 0;
		}
		if ( bRet ) { Notify( _wsImagePath ); }
		return bRet;
	}

	/**
	 * Gets the symbols of an image.
	 *
	 * \param _wsImagePath The image.
	 * \return Returns the symbols, or nullptr.
	 **/
	std::shared_ptr<const CSymbolManager::MX_SYMBOL_SET> CSymbolManager::Find( const std::wstring &_wsImagePath ) const {
		std::lock_guard<std::mutex> lgLock( m_mLock );
		auto aIt = m_mSets.find( Key( _wsImagePath ) );
		return aIt == m_mSets.end() ? nullptr : aIt->second;
	}

	/**
	 * Resolves an RVA in an image to a symbol name.
	 *
	 * \param _wsImagePath The image.
	 * \param _ui32Rva The RVA.
	 * \param _sName Receives the name.
	 * \param _ui32Displacement Receives the distance from the symbol.
	 * \return Returns true if a symbol contains the RVA.
	 **/
	bool CSymbolManager::Resolve( const std::wstring &_wsImagePath, uint32_t _ui32Rva, std::string &_sName, uint32_t &_ui32Displacement ) const {
		auto pssSet = Find( _wsImagePath );
		if ( !pssSet ) { return false; }
		const CPdbFile::MX_SYMBOL * psSym = pssSet->Find( _ui32Rva, _ui32Displacement, true );
		if ( !psSym ) { return false; }
		_sName = psSym->sName;
		return true;
	}

	/**
	 * Adds a function called (on the user-interface thread) when the symbols of an image are loaded or released.
	 *
	 * \param _fFunc The function (image path).
	 * \return Returns an ID for RemoveListener().
	 **/
	size_t CSymbolManager::AddListener( const std::function<void ( const std::wstring & )> &_fFunc ) {
		std::lock_guard<std::mutex> lgLock( m_mLock );
		const size_t sId = m_sNextListener++;
		m_vListeners.push_back( { sId, _fFunc } );
		return sId;
	}

	/**
	 * Removes a listener.
	 *
	 * \param _sId The ID from AddListener().
	 **/
	void CSymbolManager::RemoveListener( size_t _sId ) {
		std::lock_guard<std::mutex> lgLock( m_mLock );
		m_vListeners.erase( std::remove_if( m_vListeners.begin(), m_vListeners.end(), [_sId]( const std::pair<size_t, std::function<void ( const std::wstring & )>> &_pThis ) { return _pThis.first == _sId; } ), m_vListeners.end() );
	}

	/**
	 * Gets the name of a source.
	 *
	 * \param _ui32Source The source (MX_SOURCE).
	 * \return Returns the name.
	 **/
	std::wstring CSymbolManager::SourceName( uint32_t _ui32Source ) {
		switch ( _ui32Source ) {
			case MX_SRC_IMAGE_DIR : { return _DEC_WS_41AE2C3F_Image_folder; }
			case MX_SRC_LOCAL_PATH : { return _DEC_WS_E9C15072_Local_folder; }
			case MX_SRC_CACHE : { return _DEC_WS_26C7094D_Symbol_cache; }
			case MX_SRC_RECORDED : { return _DEC_WS_758C7453_Recorded_build_path; }
			case MX_SRC_SERVER : { return _DEC_WS_6C091F62_Symbol_server; }
			case MX_SRC_EMBEDDED : { return _DEC_WS_3C34231D_Embedded_in_image; }
			default : { return _DEC_WS_C07299E0_Chosen_file; }
		}
	}

	/**
	 * Gets the name of a match result.
	 *
	 * \param _ui32Match The result (MX_MATCH).
	 * \return Returns the name.
	 **/
	std::wstring CSymbolManager::MatchName( uint32_t _ui32Match ) {
		switch ( _ui32Match ) {
			case MX_M_MATCH : { return _DEC_WS_BB9AEA01_Match; }
			case MX_M_MISMATCH : { return _DEC_WS_F85B4C14_Mismatch; }
			case MX_M_CHECKSUM : { return _DEC_WS_FB18B89F_Checksum_mismatch; }
			case MX_M_WRONG_FORMAT : { return _DEC_WS_5BDED857_Wrong_format; }
			default : { return _DEC_WS_8CAEB9C5_Unreadable; }
		}
	}

	/**
	 * Normalizes a path for use as a key (lowercase, backslashes).
	 *
	 * \param _wsPath The path.
	 * \return Returns the key.
	 **/
	std::wstring CSymbolManager::Key( const std::wstring &_wsPath ) {
		std::wstring wsRet = _wsPath;
		for ( auto & aChar : wsRet ) {
			if ( aChar == L'/' ) { aChar = L'\\'; }
			else if ( aChar >= L'A' && aChar <= L'Z' ) { aChar = wchar_t( aChar + 32 ); }
		}
		return wsRet;
	}

	/**
	 * Joins two path parts.
	 *
	 * \param _wsLeft The folder.
	 * \param _wsRight The name.
	 * \return Returns the path.
	 **/
	std::wstring CSymbolManager::Join( const std::wstring &_wsLeft, const std::wstring &_wsRight ) {
		if ( _wsLeft.empty() ) { return _wsRight; }
		std::wstring wsRet = _wsLeft;
		const bool bForward = wsRet.find( L'/' ) != std::wstring::npos && wsRet.find( L'\\' ) == std::wstring::npos;
		if ( wsRet.back() != L'\\' && wsRet.back() != L'/' ) { wsRet.push_back( bForward ? L'/' : L'\\' ); }
		return wsRet + _wsRight;
	}

	/**
	 * Runs a search (on a worker thread).
	 *
	 * \param _pssState The shared state.
	 * \param _eExpected The expected identity.
	 * \param _ui32Sources The sources (MX_SEARCH_SOURCES).
	 * \param _sSettings A copy of the settings.
	 * \param _wsCache The cache folder.
	 * \param _vServers The servers.
	 **/
	void CSymbolManager::RunSearch( std::shared_ptr<MX_SEARCH_STATE> _pssState, MX_EXPECTED _eExpected, uint32_t _ui32Sources, MX_SETTINGS _sSettings,
		std::wstring _wsCache, std::vector<std::wstring> _vServers ) {
		try {
			std::vector<std::wstring> vSeen;
			auto fLog = [&]( const std::wstring &_wsText ) {
				std::lock_guard<std::mutex> lgLock( _pssState->mLock );
				_pssState->vLog.push_back( _wsText );
			};
			auto fStatus = [&]( const std::wstring &_wsText ) {
				std::lock_guard<std::mutex> lgLock( _pssState->mLock );
				_pssState->wsStatus = _wsText;
			};
			auto fTry = [&]( const std::wstring &_wsPath, uint32_t _ui32Source, const std::wstring &_wsSourceText ) {
				if ( _pssState->bCancel ) { return false; }
				const std::wstring wsKey = Key( _wsPath );
				if ( std::find( vSeen.begin(), vSeen.end(), wsKey ) != vSeen.end() ) { return false; }
				if ( !FileExists( _wsPath ) ) { return false; }
				vSeen.push_back( wsKey );
				MX_CANDIDATE cCand = Examine( _wsPath, _ui32Source, _wsSourceText, _eExpected, _sSettings.ui32ChecksumMode );
				const bool bMatch = cCand.bLoadable;
				std::lock_guard<std::mutex> lgLock( _pssState->mLock );
				_pssState->vCandidates.push_back( std::move( cCand ) );
				return bMatch;
			};
			const std::wstring wsName = _eExpected.wsPdbName;
			if ( wsName.empty() ) {
				fLog( _DEC_WS_642E228C_The_image_records_no_PDB_file_name__so_there_is_nothing_to_search_for_ );
				_pssState->bDone = true;
				return;
			}
			const bool bLocal = _ui32Sources == MX_SS_LOCAL || _ui32Sources == MX_SS_ALL;
			const bool bRecorded = _ui32Sources == MX_SS_RECORDED || _ui32Sources == MX_SS_ALL;
			const bool bServers = _ui32Sources == MX_SS_SERVERS || _ui32Sources == MX_SS_ALL;
			bool bFound = false;
			if ( bLocal ) {
				fStatus( _DEC_WS_CE37F1E9_Searching_local_folders + std::wstring( 1, wchar_t( 0x2026 ) ) );
				std::wstring wsDir = _eExpected.wsImagePath;
				const size_t sSlash = wsDir.find_last_of( std::wstring( { L'\\', L'/' } ) );
				wsDir = sSlash == std::wstring::npos ? std::wstring() : wsDir.substr( 0, sSlash );
				if ( wsDir.size() ) {
					fLog( _DEC_WS_3518EB3F_Image_folder__ + wsDir );
					bFound = fTry( Join( wsDir, wsName ), MX_SRC_IMAGE_DIR, wsDir ) || bFound;
				}
				for ( auto & aPath : _sSettings.vSearchPaths ) {
					if ( aPath.empty() ) { continue; }
					if ( IsNetworkPath( aPath ) ) {
						fLog( _DEC_WS_FECFAA32_Skipped_ + aPath + _DEC_WS_BE7BA1AC___network_folders_are_searched_only_as_configured_servers__ );
						continue;
					}
					fLog( _DEC_WS_297C4F0F_Local_folder__ + aPath );
					bFound = fTry( Join( aPath, wsName ), MX_SRC_LOCAL_PATH, aPath ) || bFound;
					if ( _eExpected.wsKey.size() ) { bFound = fTry( Join( Join( Join( aPath, wsName ), _eExpected.wsKey ), wsName ), MX_SRC_LOCAL_PATH, aPath ) || bFound; }
				}
				if ( _wsCache.size() && _eExpected.wsKey.size() ) {
					fLog( _DEC_WS_63154365_Symbol_cache__ + _wsCache );
					bFound = fTry( Join( Join( Join( _wsCache, wsName ), _eExpected.wsKey ), wsName ), MX_SRC_CACHE, _wsCache ) || bFound;
				}
			}
			if ( bRecorded && !_pssState->bCancel ) {
				const std::wstring & wsRec = _eExpected.wsRecordedPath;
				if ( wsRec.empty() ) { fLog( _DEC_WS_E946A69D_No_build_path_is_recorded_ ); }
				else if ( IsNetworkPath( wsRec ) ) { fLog( _DEC_WS_5AAAE8D9_Skipped_the_recorded_path_ + wsRec + _DEC_WS_FA31FB1D___paths_stored_in_images_are_untrusted__so_network_locations_are_never_opened_automatically_ ); }
				else {
					fLog( _DEC_WS_99E02270_Recorded_build_path__ + wsRec );
					bFound = fTry( wsRec, MX_SRC_RECORDED, wsRec ) || bFound;
				}
			}
			if ( bServers && !_pssState->bCancel ) {
				if ( _sSettings.bOffline ) { fLog( _DEC_WS_6FE4D7E9_Offline_mode_is_on__so_no_servers_were_contacted_ ); }
				else if ( _vServers.empty() ) { fLog( _DEC_WS_8D98D521_No_symbol_servers_are_configured_ ); }
				else if ( _wsCache.empty() || _eExpected.wsKey.empty() ) { fLog( _DEC_WS_2DC18410_Servers_need_a_cache_folder_and_a_symbol_store_key_ ); }
				else if ( _ui32Sources == MX_SS_ALL && bFound ) { fLog( _DEC_WS_2B2C9BDC_A_matching_file_was_found_locally__so_servers_were_not_contacted_ ); }
				else {
					const std::wstring wsCacheFile = Join( Join( Join( _wsCache, wsName ), _eExpected.wsKey ), wsName );
					if ( fTry( wsCacheFile, MX_SRC_CACHE, _wsCache ) ) { bFound = true; }
					for ( size_t I = 0; I < _vServers.size() && !bFound && !_pssState->bCancel; ++I ) {
						std::wstring wsServer = _vServers[I];
						while ( wsServer.size() && (wsServer.back() == L'/' || wsServer.back() == L'\\') ) { wsServer.pop_back(); }
						const std::wstring wsUrl = wsServer + _DEC_WS_79D3D2D4__ + wsName + _DEC_WS_79D3D2D4__ + _eExpected.wsKey + _DEC_WS_79D3D2D4__ + wsName;
						fStatus( _DEC_WS_0E268AE4_Downloading_from_ + wsServer + std::wstring( 1, wchar_t( 0x2026 ) ) );
						const uint64_t ui64Limit = uint64_t( std::max<uint32_t>( _sSettings.ui32CacheLimitMb, 1 ) ) * 1024 * 1024;
						const uint64_t ui64Used = DirectorySize( _wsCache );
						if ( ui64Used >= ui64Limit ) {
							fLog( _DEC_WS_0B8D7C03_The_symbol_cache_is_full__ + CPeDebugInfo::Dec( ui64Used / (1024 * 1024) ) + _DEC_WS_D39C8E16__MiB___raise_the_limit_or_clear_the_cache_to_download_ );
							break;
						}
						std::error_code ecErr;
						const std::wstring wsFolder = Join( Join( _wsCache, wsName ), _eExpected.wsKey );
						std::filesystem::create_directories( std::filesystem::path( wsFolder ), ecErr );
						const std::wstring wsTmp = wsCacheFile + _DEC_WS_BEB5A087__partial;
						std::wstring wsError;
						if ( CSymbolServer::Download( wsUrl, wsTmp, _sSettings.ui32TimeoutSec, _pssState->bCancel, ui64Limit - ui64Used, wsError ) ) {
							std::filesystem::rename( std::filesystem::path( wsTmp ), std::filesystem::path( wsCacheFile ), ecErr );
							if ( ecErr ) {
								fLog( _DEC_WS_1BD0AC1B_The_download_from_ + wsServer + _DEC_WS_4C692633__could_not_be_stored_in_the_cache_ );
								std::filesystem::remove( std::filesystem::path( wsTmp ), ecErr );
								continue;
							}
							MX_CANDIDATE cCand = Examine( wsCacheFile, MX_SRC_SERVER, wsServer, _eExpected, _sSettings.ui32ChecksumMode );
							if ( cCand.ui32Match == MX_M_MISMATCH || cCand.ui32Match == MX_M_UNREADABLE || cCand.ui32Match == MX_M_WRONG_FORMAT ) {
								fLog( _DEC_WS_69E0FBA6_Discarded_the_file_from_ + wsServer + _DEC_WS_5F1EEC4E___ + cCand.wsDetails );
								std::filesystem::remove( std::filesystem::path( wsCacheFile ), ecErr );
							}
							else {
								fLog( _DEC_WS_3587D476_Downloaded_from_ + wsServer + _DEC_WS_0ED4E242__ );
								bFound = cCand.bLoadable;
								vSeen.push_back( Key( wsCacheFile ) );
							}
							std::lock_guard<std::mutex> lgLock( _pssState->mLock );
							_pssState->vCandidates.push_back( std::move( cCand ) );
						}
						else {
							std::filesystem::remove( std::filesystem::path( wsTmp ), ecErr );
							fLog( wsServer + _DEC_WS_5F1EEC4E___ + wsError );
						}
					}
				}
			}
			if ( _pssState->bCancel ) { fLog( _DEC_WS_4B9FFFB8_The_search_was_cancelled_ ); }
		}
		catch ( ... ) {
			std::lock_guard<std::mutex> lgLock( _pssState->mLock );
			_pssState->vLog.push_back( _DEC_WS_0D2AA1C5_The_search_stopped_because_of_an_error_ );
		}
		{
			std::lock_guard<std::mutex> lgLock( _pssState->mLock );
			_pssState->wsStatus.clear();
		}
		_pssState->bDone = true;
	}

	/**
	 * Calls the listeners.
	 *
	 * \param _wsImagePath The image.
	 **/
	void CSymbolManager::Notify( const std::wstring &_wsImagePath ) {
		std::vector<std::function<void ( const std::wstring & )>> vCopy;
		{
			std::lock_guard<std::mutex> lgLock( m_mLock );
			for ( auto & aListener : m_vListeners ) { vCopy.push_back( aListener.second ); }
		}
		for ( auto & aFunc : vCopy ) {
			try {
				if ( aFunc ) { aFunc( _wsImagePath ); }
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Determines whether a file exists.
	 *
	 * \param _wsPath The path.
	 * \return Returns true if the path is a regular file.
	 **/
	bool CSymbolManager::FileExists( const std::wstring &_wsPath ) {
		std::error_code ecErr;
		return std::filesystem::is_regular_file( std::filesystem::path( _wsPath ), ecErr );
	}

	/**
	 * Determines whether a path names a network location.
	 *
	 * \param _wsPath The path.
	 * \return Returns true for UNC paths and URLs.
	 **/
	bool CSymbolManager::IsNetworkPath( const std::wstring &_wsPath ) {
		if ( _wsPath.size() >= 2 && (_wsPath[0] == L'\\' || _wsPath[0] == L'/') && (_wsPath[1] == L'\\' || _wsPath[1] == L'/') ) { return true; }
		return _wsPath.find( _DEC_WS_6F70BC60____ ) != std::wstring::npos;
	}

	/**
	 * Gets the size of a folder tree.
	 *
	 * \param _wsDir The folder.
	 * \return Returns the total size of its files.
	 **/
	uint64_t CSymbolManager::DirectorySize( const std::wstring &_wsDir ) {
		uint64_t ui64Total = 0;
		std::error_code ecErr;
		std::filesystem::recursive_directory_iterator rdiIt( std::filesystem::path( _wsDir ), std::filesystem::directory_options::skip_permission_denied, ecErr );
		const std::filesystem::recursive_directory_iterator rdiEnd;
		size_t sCount = 0;
		while ( !ecErr && rdiIt != rdiEnd && sCount++ < 1000000 ) {
			std::error_code ecFile;
			if ( rdiIt->is_regular_file( ecFile ) ) {
				const uint64_t ui64Size = rdiIt->file_size( ecFile );
				if ( !ecFile ) { ui64Total += ui64Size; }
			}
			rdiIt.increment( ecErr );
		}
		return ui64Total;
	}

}	// namespace mx
