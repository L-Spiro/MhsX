#include "MXPeDependencies.h"

#include "../Strings/MXStringDecoder.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeFormat.h"
#include "MXPeObject.h"

#include <LSWWin.h>

#include <algorithm>
#include <cstring>

namespace mx {

	// == Functions.
	/**
	 * Analyzes the dependencies of a file.
	 *
	 * \param _wsRoot The file to analyze.
	 * \param _eEnv The target environment.
	 * \param _bIncludeDelay If true, delay-load imports are followed.
	 * \param _abCancel Set to true (from any thread) to stop the analysis.
	 * \param _rResult Receives the result.
	 * \return Returns false if the file could not be analyzed or the analysis was cancelled.
	 **/
	bool CPeDependencies::Analyze( const std::wstring &_wsRoot, const MX_ENVIRONMENT &_eEnv, bool _bIncludeDelay,
		const std::atomic<bool> &_abCancel, MX_RESULT &_rResult ) {
		_rResult = MX_RESULT();
		m_prResult = &_rResult;
		m_pabCancel = &_abCancel;
		m_eEnv = _eEnv;
		m_bIncludeDelay = _bIncludeDelay;
		m_mNodeKeys.clear();
		m_mResolved.clear();
		m_vNodeInfo.clear();
		m_vQueue.clear();
		bool bRet = false;
		try {
			std::shared_ptr<MX_MODULE_INFO> pmiRoot = Load( _wsRoot );
			if ( !pmiRoot || pmiRoot->ui32Error ) {
				m_prResult = nullptr;
				return false;
			}
			m_ui16Machine = _eEnv.ui16Machine ? _eEnv.ui16Machine : pmiRoot->ui16Machine;
			_rResult.ui16Machine = m_ui16Machine;
			BuildSearchOrder( _wsRoot );
			m_sKnownDlls.clear();
			if ( m_eEnv.bKnownDlls ) { LoadKnownDlls(); }
			_rResult.wsSystemDir = m_wsSystemDir;
			std::wstring wsSchema = m_eEnv.wsApiSetSchema;
			if ( wsSchema.empty() ) {
				wchar_t wcDir[MAX_PATH+1] = {};
				std::wstring wsNative;
				BOOL bWow64 = FALSE;
				if ( sizeof( void * ) == 4 && ::IsWow64Process( ::GetCurrentProcess(), &bWow64 ) && bWow64 ) {
					const UINT uiLen = ::GetWindowsDirectoryW( wcDir, MAX_PATH );
					if ( uiLen && uiLen < MAX_PATH ) { wsNative = Join( wcDir, _DEC_WS_B2039504_Sysnative.c_str() ); }
				}
				else {
					const UINT uiLen = ::GetSystemDirectoryW( wcDir, MAX_PATH );
					if ( uiLen && uiLen < MAX_PATH ) { wsNative = wcDir; }
				}
				if ( wsNative.size() ) { wsSchema = Join( wsNative, _DEC_WS_96267C43_apisetschema_dll.c_str() ); }
			}
			LoadApiSetSchema( wsSchema );
			_rResult.wsApiSetSchema = wsSchema;
			_rResult.ui32ApiSetVersion = m_ui32ApiSetVersion;

			MX_NODE nRoot;
			nRoot.ui32Kind = MX_NK_PHYSICAL;
			nRoot.ui32Status = MX_S_ROOT;
			nRoot.wsPath = _wsRoot;
			const size_t sSlash = _wsRoot.find_last_of( _DEC_WS_FC063DFE___.c_str() );
			for ( wchar_t wcChar : (sSlash == std::wstring::npos ? _wsRoot : _wsRoot.substr( sSlash + 1 )) ) { nRoot.sName.push_back( wcChar < 128 ? char( wcChar ) : '?' ); }
			nRoot.ui16Machine = pmiRoot->ui16Machine;
			nRoot.wsVersion = pmiRoot->wsVersion;
			nRoot.ui32Source = MX_SRC_DIRECT;
			AddNode( _DEC_WS_0935B96D_file_.c_str() + LowerW( _wsRoot ), nRoot, pmiRoot );
			m_vQueue.push_back( 0 );

			size_t sNext = 0;
			while ( sNext < m_vQueue.size() ) {
				if ( Cancelled() ) {
					_rResult.bCancelled = true;
					break;
				}
				if ( _rResult.bTruncated ) { break; }
				const size_t sNode = m_vQueue[sNext++];
				const std::shared_ptr<MX_MODULE_INFO> pmiInfo = sNode < m_vNodeInfo.size() ? m_vNodeInfo[sNode] : nullptr;
				if ( !pmiInfo ) { continue; }
				for ( auto & aReq : pmiInfo->vImports ) {
					if ( aReq.bDelay && !m_bIncludeDelay ) { continue; }
					const size_t sChild = Resolve( aReq.sDll, sNode );
					if ( sChild == SIZE_MAX ) { break; }
					const size_t sEdge = GetEdge( sNode, sChild, aReq.bDelay ? MX_R_DELAY : MX_R_NORMAL, aReq.sDll );
					if ( sEdge == SIZE_MAX ) { break; }
					if ( _rResult.vEdges[sEdge].ui32Descriptor == 0xFFFFFFFF ) { _rResult.vEdges[sEdge].ui32Descriptor = aReq.ui32Descriptor; }
					for ( auto & aSym : aReq.vSymbols ) {
						MX_SYMBOL sSym = aSym;
						std::vector<std::string> vChain;
						CheckSymbol( sChild, sSym, 0, vChain );
						_rResult.vEdges[sEdge].vSymbols.push_back( sSym );
					}
				}
			}
			for ( size_t I = sNext; I < m_vQueue.size(); ++I ) {
				const size_t sNode = m_vQueue[I];
				if ( sNode < _rResult.vNodes.size() && _rResult.vNodes[sNode].ui32Status == MX_S_RESOLVED ) { _rResult.vNodes[sNode].ui32Status = MX_S_INCOMPLETE; }
			}

			for ( auto & aEdge : _rResult.vEdges ) {
				aEdge.ui32Missing = 0;
				for ( auto & aSym : aEdge.vSymbols ) {
					if ( aSym.ui32Result != MX_SR_NOT_CHECKED && !aSym.bSatisfied ) { ++aEdge.ui32Missing; }
				}
				if ( aEdge.ui32Missing && aEdge.sTo < _rResult.vNodes.size() ) { _rResult.vNodes[aEdge.sTo].bMissingSymbols = true; }
			}
			for ( size_t I = 1; I < _rResult.vNodes.size(); ++I ) {
				MX_NODE & nNode = _rResult.vNodes[I];
				if ( nNode.ui32Status == MX_S_RESOLVED && nNode.bMissingSymbols ) { nNode.ui32Status = MX_S_MISSING_SYMBOLS; }
				if ( IsProblem( nNode.ui32Status ) || nNode.bMissingSymbols ) { ++_rResult.sProblems; }
				if ( nNode.ui32Kind == MX_NK_APISET ) { ++_rResult.sApiSets; }
			}
			if ( _rResult.vNodes.size() ) { _rResult.sDirect = _rResult.vNodes[0].vOut.size(); }
			bRet = !_rResult.bCancelled;
		}
		catch ( ... ) { bRet = false; }
		m_prResult = nullptr;
		m_pabCancel = nullptr;
		m_vNodeInfo.clear();
		m_vQueue.clear();
		return bRet;
	}

	/**
	 * Gets the shared list of environment profiles (created with defaults on first use).  Use only from the UI thread.
	 *
	 * \return Returns the profiles.
	 **/
	std::vector<CPeDependencies::MX_ENVIRONMENT> & CPeDependencies::Profiles() {
		static std::vector<MX_ENVIRONMENT> s_vProfiles;
		if ( s_vProfiles.empty() ) {
			MX_ENVIRONMENT eDefault;
			eDefault.swsName = _DEC_WS_9BB56DD9_This_computer;
			s_vProfiles.push_back( eDefault );
			MX_ENVIRONMENT eNoPath;
			eNoPath.swsName = _DEC_WS_49E0B04B_This_computer__without_PATH;
			eNoPath.bPath = false;
			s_vProfiles.push_back( eNoPath );
		}
		return s_vProfiles;
	}

	/**
	 * Determines whether a status is a problem.
	 *
	 * \param _ui32Status The status (MX_STATUS).
	 * \return Returns true for missing modules, wrong machines, missing symbols, unresolved API sets, invalid images, denied access, and incomplete analysis.
	 **/
	bool CPeDependencies::IsProblem( uint32_t _ui32Status ) {
		switch ( _ui32Status ) {
			case MX_S_MISSING_MODULE : {}		MX_FALLTHROUGH
			case MX_S_WRONG_MACHINE : {}		MX_FALLTHROUGH
			case MX_S_MISSING_SYMBOLS : {}		MX_FALLTHROUGH
			case MX_S_APISET_UNRESOLVED : {}	MX_FALLTHROUGH
			case MX_S_INVALID_IMAGE : {}		MX_FALLTHROUGH
			case MX_S_ACCESS_DENIED : {}		MX_FALLTHROUGH
			case MX_S_INCOMPLETE : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Determines whether a module name is an API set contract.
	 *
	 * \param _sName The name.
	 * \return Returns true if the name begins with api- or ext-.
	 **/
	bool CPeDependencies::IsApiSetName( const std::string &_sName ) {
		if ( _sName.size() < 5 ) { return false; }
		const std::string sLower = Lower( _sName.substr( 0, 4 ) );
		return sLower == _DEC_S_07CFABB1_api_ || sLower == _DEC_S_79D20142_ext_;
	}

	/**
	 * Parses a module, using the cache when the file is unchanged.
	 *
	 * \param _wsPath The file.
	 * \return Returns the information, or null if the file does not exist.
	 **/
	std::shared_ptr<CPeDependencies::MX_MODULE_INFO> CPeDependencies::Load( const std::wstring &_wsPath ) {
		int64_t i64Time = 0;
		uint64_t ui64Size = 0;
		if ( _wsPath.empty() || !FileStamp( _wsPath, i64Time, ui64Size ) ) { return nullptr; }
		const std::wstring wsKey = LowerW( _wsPath );
		auto aIt = m_mCache.find( wsKey );
		if ( aIt != m_mCache.end() && aIt->second && aIt->second->i64Time == i64Time && aIt->second->ui64Size == ui64Size ) { return aIt->second; }

		std::shared_ptr<MX_MODULE_INFO> pmiInfo = std::make_shared<MX_MODULE_INFO>();
		pmiInfo->i64Time = i64Time;
		pmiInfo->ui64Size = ui64Size;
		HANDLE hFile = ::CreateFileW( _wsPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile == INVALID_HANDLE_VALUE ) {
			const DWORD dwErr = ::GetLastError();
			if ( dwErr == ERROR_FILE_NOT_FOUND || dwErr == ERROR_PATH_NOT_FOUND ) { return nullptr; }
			pmiInfo->ui32Error = (dwErr == ERROR_ACCESS_DENIED || dwErr == ERROR_SHARING_VIOLATION) ? MX_O_ACCESS_DENIED : MX_O_INVALID_IMAGE;
		}
		else {
			::CloseHandle( hFile );
			std::unique_ptr<CPeObject> upPe = std::make_unique<CPeObject>();
			upPe->SetComputeFileStats( false );
			if ( !upPe->LoadImageFromFile( _wsPath.c_str() ) ) { pmiInfo->ui32Error = MX_O_INVALID_IMAGE; }
			else {
				pmiInfo->ui16Machine = upPe->CoffHeader().Machine;
				CPeObject::MX_VERSION_INFO viVersion;
				if ( upPe->GetVersionInfo( viVersion ) && viVersion.bHasFixed ) {
					pmiInfo->wsVersion = CPeFormat::Version4( viVersion.ui32FileVersionMs, viVersion.ui32FileVersionLs ).c_str();
				}
				pmiInfo->ui32Base = upPe->ExportDescriptor() ? upPe->ExportDescriptor()->Base : 0;
				const auto & vEntries = upPe->ExportEntries();
				pmiInfo->vUsed.resize( vEntries.size() );
				pmiInfo->vForwarders.resize( vEntries.size() );
				for ( size_t I = 0; I < vEntries.size(); ++I ) {
					pmiInfo->vUsed[I] = vEntries[I].ui32Rva ? 1 : 0;
					if ( vEntries[I].bForwarder ) { pmiInfo->vForwarders[I] = vEntries[I].sForwarder; }
				}
				for ( auto & aName : upPe->ExportNames() ) {
					if ( aName.bNameRead && aName.ui16EatIndex < vEntries.size() ) { pmiInfo->mNames.emplace( aName.sName, aName.ui16EatIndex ); }
				}
				const auto & vModules = upPe->ImportModules();
				const auto & vFuncs = upPe->ImportFunctions();
				for ( size_t I = 0; I < vModules.size(); ++I ) {
					MX_IMPORT_REQ irReq;
					irReq.sDll = vModules[I].sName;
					irReq.bDelay = vModules[I].bDelay;
					irReq.ui32Descriptor = uint32_t( I );
					if ( irReq.sDll.empty() ) { continue; }
					for ( size_t J = vModules[I].sFirstFunction; J < vModules[I].sFirstFunction + vModules[I].ui32FunctionCount && J < vFuncs.size(); ++J ) {
						const auto & aFunc = vFuncs[J];
						if ( aFunc.bBoundOnly ) { continue; }
						MX_SYMBOL sSym;
						if ( aFunc.bByOrdinal ) {
							sSym.bByOrdinal = true;
							sSym.ui16Ordinal = aFunc.ui16Ordinal;
						}
						else if ( aFunc.sName.size() ) { sSym.sName = aFunc.sName; }
						else { continue; }
						irReq.vSymbols.push_back( sSym );
					}
					pmiInfo->vImports.push_back( std::move( irReq ) );
				}
			}
		}
		if ( m_mCache.size() > 4096 ) { m_mCache.clear(); }
		m_mCache[wsKey] = pmiInfo;
		return pmiInfo;
	}

	/**
	 * Reads the API set schema if it is not already cached.
	 *
	 * \param _wsFile The schema DLL.
	 **/
	void CPeDependencies::LoadApiSetSchema( const std::wstring &_wsFile ) {
		int64_t i64Time = 0;
		uint64_t ui64Size = 0;
		const bool bExists = _wsFile.size() && FileStamp( _wsFile, i64Time, ui64Size );
		if ( bExists && LowerW( _wsFile ) == LowerW( m_wsApiSetFile ) && i64Time == m_i64ApiSetTime ) { return; }
		m_mApiSets.clear();
		m_ui32ApiSetVersion = 0;
		m_wsApiSetFile = _wsFile;
		m_i64ApiSetTime = i64Time;
		if ( !bExists ) { return; }
		try {
			CPeObject poSchema;
			poSchema.SetComputeFileStats( false );
			if ( !poSchema.LoadImageFromFile( _wsFile.c_str() ) ) { return; }
			const std::string sSection = _DEC_S_67EFE5C8__apiset;
			std::vector<uint8_t> vData;
			for ( size_t I = 0; I < poSchema.Sections().size(); ++I ) {
				if ( poSchema.SectionName( I ) != sSection ) { continue; }
				const auto & ishSect = poSchema.Sections()[I];
				const uint32_t ui32Size = std::min<uint32_t>( ishSect.SizeOfRawData, 16 * 1024 * 1024 );
				vData.resize( ui32Size );
				vData.resize( size_t( poSchema.ReadRelocBytes( ishSect.VirtualAddress, vData.data(), ui32Size ) ) );
				break;
			}
			if ( vData.size() < 28 ) { return; }
			auto fU32 = [&]( size_t _sOff, uint32_t &_ui32Val ) -> bool {
				if ( _sOff > vData.size() || vData.size() - _sOff < 4 ) { return false; }
				std::memcpy( &_ui32Val, &vData[_sOff], 4 );
				return true;
			};
			auto fStr = [&]( uint32_t _ui32Off, uint32_t _ui32Len, std::wstring &_wsOut ) -> bool {
				_wsOut.clear();
				if ( (_ui32Len & 1) || _ui32Off > vData.size() || vData.size() - _ui32Off < _ui32Len || _ui32Len > 1024 ) { return false; }
				for ( uint32_t I = 0; I < _ui32Len; I += 2 ) { _wsOut.push_back( wchar_t( vData[_ui32Off+I] | (uint16_t( vData[_ui32Off+I+1] ) << 8) ) ); }
				return true;
			};
			uint32_t ui32Version = 0;
			fU32( 0, ui32Version );
			m_ui32ApiSetVersion = ui32Version;
			if ( ui32Version != 6 ) { return; }
			uint32_t ui32Count = 0, ui32EntryOff = 0;
			if ( !fU32( 12, ui32Count ) || !fU32( 16, ui32EntryOff ) ) { return; }
			ui32Count = std::min<uint32_t>( ui32Count, 0x10000 );
			for ( uint32_t I = 0; I < ui32Count; ++I ) {
				const size_t sEntry = size_t( ui32EntryOff ) + size_t( I ) * 24;
				uint32_t ui32NameOff, ui32NameLen, ui32HashedLen, ui32ValueOff, ui32ValueCount;
				if ( !fU32( sEntry + 4, ui32NameOff ) || !fU32( sEntry + 8, ui32NameLen ) || !fU32( sEntry + 12, ui32HashedLen ) ||
					!fU32( sEntry + 16, ui32ValueOff ) || !fU32( sEntry + 20, ui32ValueCount ) ) { break; }
				MX_APISET asSet;
				if ( !fStr( ui32NameOff, ui32NameLen, asSet.wsName ) ) { continue; }
				const size_t sHashed = std::min<size_t>( ui32HashedLen / 2, asSet.wsName.size() );
				ui32ValueCount = std::min<uint32_t>( ui32ValueCount, 64 );
				for ( uint32_t J = 0; J < ui32ValueCount; ++J ) {
					const size_t sValue = size_t( ui32ValueOff ) + size_t( J ) * 20;
					uint32_t ui32VNameOff, ui32VNameLen, ui32VValueOff, ui32VValueLen;
					if ( !fU32( sValue + 4, ui32VNameOff ) || !fU32( sValue + 8, ui32VNameLen ) || !fU32( sValue + 12, ui32VValueOff ) || !fU32( sValue + 16, ui32VValueLen ) ) { break; }
					std::wstring wsImporter, wsHost;
					if ( !fStr( ui32VValueOff, ui32VValueLen, wsHost ) ) { continue; }
					if ( ui32VNameLen && fStr( ui32VNameOff, ui32VNameLen, wsImporter ) ) { asSet.vImporterHosts.emplace_back( LowerW( wsImporter ), wsHost ); }
					else if ( asSet.wsDefaultHost.empty() ) { asSet.wsDefaultHost = wsHost; }
				}
				if ( asSet.wsDefaultHost.empty() && asSet.vImporterHosts.size() ) { asSet.wsDefaultHost = asSet.vImporterHosts[0].second; }
				m_mApiSets[LowerW( asSet.wsName.substr( 0, sHashed ) )] = asSet;
			}
		}
		catch ( ... ) { m_mApiSets.clear(); }
	}

	/**
	 * Reads the Known DLLs list of this computer.
	 **/
	void CPeDependencies::LoadKnownDlls() {
		HKEY hKey = NULL;
		const CSecureWString swsKey = _DEC_WS_71CC2DFC_SYSTEM_CurrentControlSet_Control_Session_Manager_KnownDLLs;
		if ( ::RegOpenKeyExW( HKEY_LOCAL_MACHINE, swsKey.c_str(), 0, KEY_READ, &hKey ) != ERROR_SUCCESS ) { return; }
		for ( DWORD I = 0; I < 1024; ++I ) {
			wchar_t wcName[256] = {};
			wchar_t wcData[512] = {};
			DWORD dwNameLen = DWORD( (sizeof( wcName ) / sizeof( wcName[0] )) - 1 );
			DWORD dwDataLen = DWORD( sizeof( wcData ) - sizeof( wchar_t ) );
			DWORD dwType = 0;
			const LONG lRes = ::RegEnumValueW( hKey, I, wcName, &dwNameLen, NULL, &dwType, reinterpret_cast<LPBYTE>(wcData), &dwDataLen );
			if ( lRes == ERROR_NO_MORE_ITEMS ) { break; }
			if ( lRes != ERROR_SUCCESS || dwType != REG_SZ ) { continue; }
			std::string sData;
			for ( const wchar_t * pwcChar = wcData; (*pwcChar); ++pwcChar ) { sData.push_back( (*pwcChar) < 128 ? char( (*pwcChar) ) : '?' ); }
			sData = Lower( sData );
			if ( sData.size() > 4 && sData.find( '\\' ) == std::string::npos && sData.find( '%' ) == std::string::npos ) { m_sKnownDlls.insert( sData ); }
		}
		::RegCloseKey( hKey );
	}

	/**
	 * Builds the directory search order.
	 *
	 * \param _wsRoot The analyzed file.
	 **/
	void CPeDependencies::BuildSearchOrder( const std::wstring &_wsRoot ) {
		m_vSearch.clear();
		std::wstring wsApp = m_eEnv.wsAppDir;
		if ( wsApp.empty() ) {
			const size_t sSlash = _wsRoot.find_last_of( _DEC_WS_FC063DFE___.c_str() );
			if ( sSlash != std::wstring::npos ) { wsApp = _wsRoot.substr( 0, sSlash ); }
		}
		wchar_t wcDir[MAX_PATH+1] = {};
		std::wstring wsWin = m_eEnv.wsWindowsDir;
		if ( wsWin.empty() ) {
			const UINT uiLen = ::GetWindowsDirectoryW( wcDir, MAX_PATH );
			if ( uiLen && uiLen < MAX_PATH ) { wsWin = wcDir; }
		}
		std::wstring wsSys = m_eEnv.wsSystemDir;
		if ( wsSys.empty() ) {
			const bool bTarget64 = m_ui16Machine == MX_IMAGE_FILE_MACHINE_AMD64 || m_ui16Machine == MX_IMAGE_FILE_MACHINE_ARM64 || m_ui16Machine == MX_IMAGE_FILE_MACHINE_IA64;
			BOOL bWow64 = FALSE;
			const bool bProcess32 = sizeof( void * ) == 4;
			const bool bOs64 = !bProcess32 || (::IsWow64Process( ::GetCurrentProcess(), &bWow64 ) && bWow64);
			if ( bTarget64 && bProcess32 && bOs64 && wsWin.size() ) { wsSys = Join( wsWin, _DEC_WS_B2039504_Sysnative.c_str() ); }
			else if ( !bTarget64 && bOs64 ) {
				const UINT uiLen = ::GetSystemWow64DirectoryW( wcDir, MAX_PATH );
				if ( uiLen && uiLen < MAX_PATH ) { wsSys = wcDir; }
			}
			if ( wsSys.empty() ) {
				const UINT uiLen = ::GetSystemDirectoryW( wcDir, MAX_PATH );
				if ( uiLen && uiLen < MAX_PATH ) { wsSys = wcDir; }
			}
		}
		m_wsSystemDir = wsSys;
		m_prResult->wsAppDir = wsApp;
		if ( wsApp.size() ) { m_vSearch.emplace_back( MX_SRC_APP_DIR, wsApp ); }
		if ( wsSys.size() && m_eEnv.bSystemDirs ) { m_vSearch.emplace_back( MX_SRC_SYSTEM_DIR, wsSys ); }
		if ( wsWin.size() && m_eEnv.bSystemDirs ) {
			m_vSearch.emplace_back( MX_SRC_SYSTEM16_DIR, Join( wsWin, _DEC_WS_CEE114BD_System.c_str() ) );
			m_vSearch.emplace_back( MX_SRC_WINDOWS_DIR, wsWin );
		}
		for ( auto & aDir : m_eEnv.vExtraDirs ) {
			if ( aDir.size() ) { m_vSearch.emplace_back( MX_SRC_EXTRA_DIR, aDir ); }
		}
		if ( m_eEnv.bPath ) {
			const DWORD dwLen = ::GetEnvironmentVariableW( _DEC_WS_3DC166BB_PATH.c_str(), NULL, 0 );
			if ( dwLen && dwLen < 65536 ) {
				std::wstring wsPath( dwLen, L'\0' );
				const DWORD dwGot = ::GetEnvironmentVariableW( _DEC_WS_3DC166BB_PATH.c_str(), wsPath.data(), dwLen );
				wsPath.resize( std::min<DWORD>( dwGot, dwLen ) );
				size_t sStart = 0;
				while ( sStart <= wsPath.size() && m_vSearch.size() < 512 ) {
					size_t sEnd = wsPath.find( L';', sStart );
					if ( sEnd == std::wstring::npos ) { sEnd = wsPath.size(); }
					std::wstring wsDir = wsPath.substr( sStart, sEnd - sStart );
					while ( wsDir.size() && (wsDir.back() == L' ' || wsDir.back() == L'"') ) { wsDir.pop_back(); }
					while ( wsDir.size() && (wsDir.front() == L' ' || wsDir.front() == L'"') ) { wsDir.erase( wsDir.begin() ); }
					if ( wsDir.size() ) { m_vSearch.emplace_back( MX_SRC_PATH, wsDir ); }
					sStart = sEnd + 1;
				}
			}
		}
	}

	/**
	 * Resolves a module name to a node, creating the node (and, for an API set, its host) if needed.
	 *
	 * \param _sName The requested name.
	 * \param _sRequester The requesting node (used for importer-specific API set hosts).
	 * \return Returns the index of the node, or SIZE_MAX if the analysis is full.
	 **/
	size_t CPeDependencies::Resolve( const std::string &_sName, size_t _sRequester ) {
		const std::string sLower = Lower( _sName );
		if ( IsApiSetName( sLower ) ) {
			std::wstring wsContract = Widen( sLower );
			const std::wstring wsDll = _DEC_WS_A33B6D35__dll.c_str();
			if ( wsContract.size() > wsDll.size() && wsContract.compare( wsContract.size() - wsDll.size(), wsDll.size(), wsDll ) == 0 ) { wsContract.resize( wsContract.size() - wsDll.size() ); }
			const size_t sHyphen = wsContract.rfind( L'-' );
			const std::wstring wsHashed = sHyphen == std::wstring::npos ? wsContract : wsContract.substr( 0, sHyphen );
			auto aIt = m_mApiSets.find( wsHashed );
			std::wstring wsHost;
			if ( aIt != m_mApiSets.end() ) {
				wsHost = aIt->second.wsDefaultHost;
				if ( _sRequester < m_prResult->vNodes.size() ) {
					const std::wstring & wsReqPath = m_prResult->vNodes[_sRequester].wsPath;
					const size_t sSlash = wsReqPath.find_last_of( _DEC_WS_FC063DFE___.c_str() );
					const std::wstring wsReqName = LowerW( sSlash == std::wstring::npos ? wsReqPath : wsReqPath.substr( sSlash + 1 ) );
					for ( auto & aPair : aIt->second.vImporterHosts ) {
						if ( aPair.first == wsReqName ) {
							wsHost = aPair.second;
							break;
						}
					}
				}
			}
			const std::wstring wsKey = _DEC_WS_841C2E76_api_.c_str() + wsContract + L'|' + LowerW( wsHost );
			auto aKey = m_mNodeKeys.find( wsKey );
			if ( aKey != m_mNodeKeys.end() ) { return aKey->second; }
			MX_NODE nNode;
			nNode.ui32Kind = MX_NK_APISET;
			nNode.sName = _sName;
			nNode.ui32Source = MX_SRC_APISET;
			MX_TRACE_STEP tsStep;
			tsStep.ui32Source = MX_SRC_APISET;
			tsStep.wsCandidate = wsContract;
			if ( m_ui32ApiSetVersion != 6 ) {
				tsStep.ui32Outcome = MX_O_UNSUPPORTED;
				nNode.ui32Status = MX_S_APISET_UNRESOLVED;
			}
			else if ( aIt == m_mApiSets.end() ) {
				tsStep.ui32Outcome = MX_O_NO_MAPPING;
				nNode.ui32Status = MX_S_APISET_UNRESOLVED;
			}
			else if ( wsHost.empty() ) {
				tsStep.ui32Outcome = MX_O_APISET_NO_HOST;
				nNode.ui32Status = MX_S_APISET_UNRESOLVED;
			}
			else {
				tsStep.wsCandidate += _DEC_WS_E634FEC8______.c_str() + wsHost;
				tsStep.ui32Outcome = MX_O_APISET_MAPPED;
				nNode.ui32Status = MX_S_APISET_MAPPED;
				for ( wchar_t wcChar : wsHost ) { nNode.sApiSetHost.push_back( wcChar < 128 ? char( wcChar ) : '?' ); }
			}
			nNode.vTrace.push_back( tsStep );
			const size_t sNode = AddNode( wsKey, nNode, nullptr );
			if ( sNode == SIZE_MAX ) { return SIZE_MAX; }
			if ( m_prResult->vNodes[sNode].sApiSetHost.size() ) {
				const std::string sHost = m_prResult->vNodes[sNode].sApiSetHost;
				const size_t sHostNode = Resolve( sHost, _sRequester );
				if ( sHostNode != SIZE_MAX ) { GetEdge( sNode, sHostNode, MX_R_APISET_HOST, sHost ); }
			}
			return sNode;
		}

		auto aCached = m_mResolved.find( sLower );
		if ( aCached != m_mResolved.end() ) { return aCached->second; }

		std::wstring wsFile = Widen( _sName );
		const bool bDirect = wsFile.find_first_of( _DEC_WS_4EF7EF19____.c_str() ) != std::wstring::npos;
		if ( !bDirect && wsFile.find( L'.' ) == std::wstring::npos ) { wsFile += _DEC_WS_A33B6D35__dll.c_str(); }

		MX_NODE nNode;
		nNode.sName = _sName;
		std::shared_ptr<MX_MODULE_INFO> pmiAccepted;
		std::wstring wsAccepted, wsMismatch, wsBad;
		uint16_t ui16MismatchMachine = 0;
		uint32_t ui32Bad = 0, ui32AcceptedSource = MX_SRC_NONE;
		auto fTry = [&]( uint32_t _ui32Source, const std::wstring &_wsCandidate ) -> bool {
			MX_TRACE_STEP tsStep;
			tsStep.ui32Source = _ui32Source;
			tsStep.wsCandidate = _wsCandidate;
			std::shared_ptr<MX_MODULE_INFO> pmiInfo = Load( _wsCandidate );
			if ( !pmiInfo ) { tsStep.ui32Outcome = MX_O_NOT_FOUND; }
			else if ( pmiInfo->ui32Error ) {
				tsStep.ui32Outcome = pmiInfo->ui32Error;
				if ( wsBad.empty() ) {
					wsBad = _wsCandidate;
					ui32Bad = pmiInfo->ui32Error;
				}
			}
			else if ( pmiInfo->ui16Machine != m_ui16Machine ) {
				tsStep.ui32Outcome = MX_O_MACHINE_MISMATCH;
				tsStep.ui16Machine = pmiInfo->ui16Machine;
				if ( wsMismatch.empty() ) {
					wsMismatch = _wsCandidate;
					ui16MismatchMachine = pmiInfo->ui16Machine;
				}
			}
			else {
				tsStep.ui32Outcome = MX_O_ACCEPTED;
				tsStep.ui16Machine = pmiInfo->ui16Machine;
				pmiAccepted = pmiInfo;
				wsAccepted = _wsCandidate;
				ui32AcceptedSource = _ui32Source;
			}
			nNode.vTrace.push_back( tsStep );
			return pmiAccepted != nullptr;
		};

		if ( bDirect ) { fTry( MX_SRC_DIRECT, wsFile ); }
		else {
			bool bDone = false;
			if ( m_eEnv.bKnownDlls ) {
				std::string sFileLower;
				for ( wchar_t wcChar : wsFile ) { sFileLower.push_back( wcChar < 128 ? char( wcChar ) : '?' ); }
				sFileLower = Lower( sFileLower );
				if ( m_sKnownDlls.count( sFileLower ) && m_wsSystemDir.size() ) { bDone = fTry( MX_SRC_KNOWN_DLLS, Join( m_wsSystemDir, wsFile ) ); }
				else {
					MX_TRACE_STEP tsStep;
					tsStep.ui32Source = MX_SRC_KNOWN_DLLS;
					tsStep.ui32Outcome = MX_O_NO_MAPPING;
					nNode.vTrace.push_back( tsStep );
				}
			}
			for ( size_t I = 0; I < m_vSearch.size() && !bDone; ++I ) {
				if ( Cancelled() ) { break; }
				bDone = fTry( m_vSearch[I].first, Join( m_vSearch[I].second, wsFile ) );
			}
		}

		std::wstring wsKey;
		std::shared_ptr<MX_MODULE_INFO> pmiNodeInfo;
		if ( pmiAccepted || wsMismatch.size() || wsBad.size() ) {
			const std::wstring & wsFound = pmiAccepted ? wsAccepted : (wsMismatch.size() ? wsMismatch : wsBad);
			const size_t sSlash = wsFound.find_last_of( _DEC_WS_FC063DFE___.c_str() );
			nNode.sName.clear();
			for ( wchar_t wcChar : (sSlash == std::wstring::npos ? wsFound : wsFound.substr( sSlash + 1 )) ) { nNode.sName.push_back( wcChar < 128 ? char( wcChar ) : '?' ); }
		}
		else if ( !bDirect && wsFile.size() ) {
			nNode.sName.clear();
			for ( wchar_t wcChar : wsFile ) { nNode.sName.push_back( wcChar < 128 ? char( wcChar ) : '?' ); }
		}
		if ( pmiAccepted ) {
			nNode.ui32Kind = MX_NK_PHYSICAL;
			nNode.ui32Status = MX_S_RESOLVED;
			nNode.wsPath = wsAccepted;
			nNode.ui16Machine = pmiAccepted->ui16Machine;
			nNode.wsVersion = pmiAccepted->wsVersion;
			nNode.ui32Source = ui32AcceptedSource;
			wsKey = _DEC_WS_0935B96D_file_.c_str() + LowerW( wsAccepted );
			pmiNodeInfo = pmiAccepted;
		}
		else if ( wsMismatch.size() ) {
			nNode.ui32Kind = MX_NK_PHYSICAL;
			nNode.ui32Status = MX_S_WRONG_MACHINE;
			nNode.wsPath = wsMismatch;
			nNode.ui16Machine = ui16MismatchMachine;
			std::shared_ptr<MX_MODULE_INFO> pmiMismatch = Load( wsMismatch );
			if ( pmiMismatch ) { nNode.wsVersion = pmiMismatch->wsVersion; }
			for ( auto & aStep : nNode.vTrace ) {
				if ( aStep.wsCandidate == wsMismatch ) {
					nNode.ui32Source = aStep.ui32Source;
					break;
				}
			}
			wsKey = _DEC_WS_0935B96D_file_.c_str() + LowerW( wsMismatch );
		}
		else if ( wsBad.size() ) {
			nNode.ui32Kind = MX_NK_PHYSICAL;
			nNode.ui32Status = ui32Bad == MX_O_ACCESS_DENIED ? MX_S_ACCESS_DENIED : MX_S_INVALID_IMAGE;
			nNode.wsPath = wsBad;
			wsKey = _DEC_WS_0935B96D_file_.c_str() + LowerW( wsBad );
		}
		else {
			nNode.ui32Kind = MX_NK_MISSING;
			nNode.ui32Status = MX_S_MISSING_MODULE;
			wsKey = _DEC_WS_EBF1FC34_missing_.c_str() + Widen( sLower );
		}
		auto aKey = m_mNodeKeys.find( wsKey );
		size_t sNode;
		if ( aKey != m_mNodeKeys.end() ) { sNode = aKey->second; }
		else {
			sNode = AddNode( wsKey, nNode, pmiNodeInfo );
			if ( sNode == SIZE_MAX ) { return SIZE_MAX; }
			if ( pmiNodeInfo ) { m_vQueue.push_back( sNode ); }
		}
		m_mResolved[sLower] = sNode;
		return sNode;
	}

	/**
	 * Adds a node.
	 *
	 * \param _wsKey The identity key.
	 * \param _nNode The node.
	 * \param _pmiInfo The parsed module, or null.
	 * \return Returns the index of the node, or SIZE_MAX if the analysis is full.
	 **/
	size_t CPeDependencies::AddNode( const std::wstring &_wsKey, const MX_NODE &_nNode, const std::shared_ptr<MX_MODULE_INFO> &_pmiInfo ) {
		if ( m_prResult->vNodes.size() >= 4096 ) {
			m_prResult->bTruncated = true;
			return SIZE_MAX;
		}
		m_prResult->vNodes.push_back( _nNode );
		m_vNodeInfo.push_back( _pmiInfo );
		m_mNodeKeys[_wsKey] = m_prResult->vNodes.size() - 1;
		return m_prResult->vNodes.size() - 1;
	}

	/**
	 * Gets or adds an edge.
	 *
	 * \param _sFrom The requesting node.
	 * \param _sTo The required node.
	 * \param _ui32Relation The relationship (MX_RELATION).
	 * \param _sName The name as written by the requester.
	 * \return Returns the index of the edge, or SIZE_MAX if the analysis is full.
	 **/
	size_t CPeDependencies::GetEdge( size_t _sFrom, size_t _sTo, uint32_t _ui32Relation, const std::string &_sName ) {
		if ( _sFrom >= m_prResult->vNodes.size() || _sTo >= m_prResult->vNodes.size() ) { return SIZE_MAX; }
		for ( auto aEdge : m_prResult->vNodes[_sFrom].vOut ) {
			const MX_EDGE & eEdge = m_prResult->vEdges[aEdge];
			if ( eEdge.sTo == _sTo && eEdge.ui32Relation == _ui32Relation ) { return aEdge; }
		}
		if ( m_prResult->vEdges.size() >= 65536 ) {
			m_prResult->bTruncated = true;
			return SIZE_MAX;
		}
		MX_EDGE eEdge;
		eEdge.sFrom = _sFrom;
		eEdge.sTo = _sTo;
		eEdge.ui32Relation = _ui32Relation;
		eEdge.sName = _sName;
		m_prResult->vEdges.push_back( eEdge );
		const size_t sEdge = m_prResult->vEdges.size() - 1;
		m_prResult->vNodes[_sFrom].vOut.push_back( sEdge );
		m_prResult->vNodes[_sTo].vIn.push_back( sEdge );
		return sEdge;
	}

	/**
	 * Checks a symbol against a node, following API set hosts and forwarders.
	 *
	 * \param _sNode The node that should export the symbol.
	 * \param _sSymbol The symbol to check (its result fields are filled).
	 * \param _ui32Depth The forwarding depth.
	 * \param _vChain The forwarders already followed (for cycle detection).
	 **/
	void CPeDependencies::CheckSymbol( size_t _sNode, MX_SYMBOL &_sSymbol, uint32_t _ui32Depth, std::vector<std::string> &_vChain ) {
		_sSymbol.bSatisfied = false;
		_sSymbol.ui32Result = MX_SR_NOT_CHECKED;
		if ( _sNode >= m_prResult->vNodes.size() ) { return; }
		if ( m_prResult->vNodes[_sNode].ui32Kind == MX_NK_APISET ) {
			size_t sHost = SIZE_MAX, sHostEdge = SIZE_MAX;
			for ( auto aEdge : m_prResult->vNodes[_sNode].vOut ) {
				if ( m_prResult->vEdges[aEdge].ui32Relation == MX_R_APISET_HOST ) {
					sHost = m_prResult->vEdges[aEdge].sTo;
					sHostEdge = aEdge;
					break;
				}
			}
			if ( sHost == SIZE_MAX ) { return; }
			const std::string sHostName = m_prResult->vNodes[_sNode].sApiSetHost;
			CheckSymbol( sHost, _sSymbol, _ui32Depth, _vChain );
			AddEdgeSymbol( sHostEdge, _sSymbol );
			if ( _sSymbol.ui32Result == MX_SR_FOUND ) {
				_sSymbol.ui32Result = MX_SR_HOST_MAPPED;
				_sSymbol.sDetail = sHostName;
			}
			else if ( _sSymbol.ui32Result != MX_SR_NOT_CHECKED ) { _sSymbol.sDetail = sHostName + (_sSymbol.sDetail.size() ? _DEC_S_5F1EEC4E___ + _sSymbol.sDetail : std::string()); }
			return;
		}
		const MX_MODULE_INFO * pmiInfo = UsableInfo( _sNode );
		if ( !pmiInfo ) { return; }
		size_t sIdx = SIZE_MAX;
		if ( _sSymbol.bByOrdinal ) {
			if ( _sSymbol.ui16Ordinal >= pmiInfo->ui32Base ) {
				const uint64_t ui64Idx = uint64_t( _sSymbol.ui16Ordinal ) - pmiInfo->ui32Base;
				if ( ui64Idx < pmiInfo->vUsed.size() && pmiInfo->vUsed[size_t( ui64Idx )] ) { sIdx = size_t( ui64Idx ); }
			}
		}
		else {
			auto aIt = pmiInfo->mNames.find( _sSymbol.sName );
			if ( aIt != pmiInfo->mNames.end() && aIt->second < pmiInfo->vUsed.size() && pmiInfo->vUsed[aIt->second] ) { sIdx = aIt->second; }
		}
		if ( sIdx == SIZE_MAX ) {
			_sSymbol.ui32Result = MX_SR_MISSING;
			return;
		}
		const std::string sForwarder = sIdx < pmiInfo->vForwarders.size() ? pmiInfo->vForwarders[sIdx] : std::string();
		if ( sForwarder.empty() ) {
			_sSymbol.ui32Result = MX_SR_FOUND;
			_sSymbol.bSatisfied = true;
			return;
		}
		_sSymbol.ui32Result = MX_SR_FORWARDED;
		_sSymbol.sDetail = sForwarder;
		const std::string sKey = Lower( sForwarder );
		if ( _ui32Depth >= 16 || std::find( _vChain.begin(), _vChain.end(), sKey ) != _vChain.end() ) {
			_sSymbol.sDetail += _DEC_S_BA21FB3F___circular_or_too_long_;
			return;
		}
		const size_t sDot = sForwarder.rfind( '.' );
		if ( sDot == std::string::npos || sDot == 0 || sDot + 1 >= sForwarder.size() ) { return; }
		_vChain.push_back( sKey );
		const std::string sModule = sForwarder.substr( 0, sDot );
		const std::string sTarget = sForwarder.substr( sDot + 1 );
		const size_t sTargetNode = Resolve( sModule, _sNode );
		if ( sTargetNode == SIZE_MAX ) { return; }
		const size_t sEdge = GetEdge( _sNode, sTargetNode, MX_R_FORWARDER, sModule );
		MX_SYMBOL sNext;
		if ( sTarget[0] == '#' ) {
			uint32_t ui32Ord = 0;
			bool bValid = sTarget.size() > 1 && sTarget.size() <= 6;
			for ( size_t I = 1; I < sTarget.size() && bValid; ++I ) {
				if ( sTarget[I] < '0' || sTarget[I] > '9' ) { bValid = false; }
				else { ui32Ord = ui32Ord * 10 + uint32_t( sTarget[I] - '0' ); }
			}
			if ( !bValid || ui32Ord > 0xFFFF ) { return; }
			sNext.bByOrdinal = true;
			sNext.ui16Ordinal = uint16_t( ui32Ord );
		}
		else { sNext.sName = sTarget; }
		CheckSymbol( sTargetNode, sNext, _ui32Depth + 1, _vChain );
		_sSymbol.bSatisfied = sNext.bSatisfied;
		if ( sNext.sDetail.size() ) { _sSymbol.sDetail += _DEC_S_E634FEC8______ + sNext.sDetail; }
		if ( sNext.ui32Result == MX_SR_MISSING ) { _sSymbol.sDetail += _DEC_S_9F93299E___missing_; }
		AddEdgeSymbol( sEdge, sNext );
	}

	/**
	 * Adds a checked symbol to an edge unless the edge already lists it.
	 *
	 * \param _sEdge The edge, or SIZE_MAX.
	 * \param _sSymbol The symbol.
	 **/
	void CPeDependencies::AddEdgeSymbol( size_t _sEdge, const MX_SYMBOL &_sSymbol ) {
		if ( _sEdge >= m_prResult->vEdges.size() ) { return; }
		auto & vSyms = m_prResult->vEdges[_sEdge].vSymbols;
		if ( vSyms.size() >= 65536 ) { return; }
		for ( auto & aSym : vSyms ) {
			if ( aSym.bByOrdinal == _sSymbol.bByOrdinal && (aSym.bByOrdinal ? aSym.ui16Ordinal == _sSymbol.ui16Ordinal : aSym.sName == _sSymbol.sName) ) { return; }
		}
		vSyms.push_back( _sSymbol );
	}

	/**
	 * Gets the usable parsed module of a node.
	 *
	 * \param _sNode The node.
	 * \return Returns the information, or null if the node is not a usable file.
	 **/
	const CPeDependencies::MX_MODULE_INFO * CPeDependencies::UsableInfo( size_t _sNode ) const {
		if ( _sNode >= m_vNodeInfo.size() || !m_vNodeInfo[_sNode] ) { return nullptr; }
		return m_vNodeInfo[_sNode].get();
	}

	/**
	 * Gets the modification time and size of a file.
	 *
	 * \param _wsPath The file.
	 * \param _i64Time Receives the modification time.
	 * \param _ui64Size Receives the size.
	 * \return Returns true if the file exists.
	 **/
	bool CPeDependencies::FileStamp( const std::wstring &_wsPath, int64_t &_i64Time, uint64_t &_ui64Size ) {
		WIN32_FILE_ATTRIBUTE_DATA fadData = {};
		if ( !::GetFileAttributesExW( _wsPath.c_str(), GetFileExInfoStandard, &fadData ) ) { return false; }
		if ( fadData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) { return false; }
		_i64Time = int64_t( (uint64_t( fadData.ftLastWriteTime.dwHighDateTime ) << 32) | fadData.ftLastWriteTime.dwLowDateTime );
		_ui64Size = (uint64_t( fadData.nFileSizeHigh ) << 32) | fadData.nFileSizeLow;
		return true;
	}

	/**
	 * Converts a string to lower case (ASCII only).
	 *
	 * \param _sText The text.
	 * \return Returns the lower-case text.
	 **/
	std::string CPeDependencies::Lower( std::string _sText ) {
		for ( auto & aChar : _sText ) {
			if ( aChar >= 'A' && aChar <= 'Z' ) { aChar = char( aChar - 'A' + 'a' ); }
		}
		return _sText;
	}

	/**
	 * Converts a wide string to lower case.
	 *
	 * \param _wsText The text.
	 * \return Returns the lower-case text.
	 **/
	std::wstring CPeDependencies::LowerW( std::wstring _wsText ) {
		if ( _wsText.size() ) { ::CharLowerBuffW( _wsText.data(), DWORD( _wsText.size() ) ); }
		return _wsText;
	}

	/**
	 * Joins a directory and a file name.
	 *
	 * \param _wsDir The directory.
	 * \param _wsFile The file name.
	 * \return Returns the path.
	 **/
	std::wstring CPeDependencies::Join( const std::wstring &_wsDir, const std::wstring &_wsFile ) {
		if ( _wsDir.empty() ) { return _wsFile; }
		std::wstring wsRet = _wsDir;
		if ( wsRet.back() != L'\\' && wsRet.back() != L'/' ) { wsRet.push_back( L'\\' ); }
		return wsRet + _wsFile;
	}

	/**
	 * Converts an ASCII string to a wide string.
	 *
	 * \param _sText The text.
	 * \return Returns the wide text.
	 **/
	std::wstring CPeDependencies::Widen( const std::string &_sText ) {
		std::wstring wsRet;
		wsRet.reserve( _sText.size() );
		for ( char cChar : _sText ) { wsRet.push_back( wchar_t( uint8_t( cChar ) ) ); }
		return wsRet;
	}

}	// namespace mx
