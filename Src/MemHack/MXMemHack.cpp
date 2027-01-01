#include "MXMemHack.h"
#include "../Files/MXFile.h"
#include "../MainWindow/MXMhsMainWindow.h"
#include "../Utilities/MXUtilities.h"

#include <Base/LSWBase.h>
#include <EEExpEval.h>

#include <shellapi.h>

// TEMP.
/*#include "../Search/MXSearcher.h"
#include "../System/MXSystem.h"*/

namespace mx {

	CMemHack::CMemHack() :
		m_sSearcher( &m_pProcess ) {
		m_vPrograms.push_back( MX_PROGRAM() );
		m_vPrograms.push_back( MX_PROGRAM() );
		m_vPrograms[0].wsMenuName = _DEC_WS_E1053BE4_Windows_C_alculator___;
		m_vPrograms[0].wsPath = _DEC_WS_9A9A2865_Calc_exe;
		m_vPrograms[1].wsMenuName = _DEC_WS_A16E1680_Windows__Notepad___;
		m_vPrograms[1].wsPath = _DEC_WS_6DAC8A48_Notepad_exe;
	}
	CMemHack::~CMemHack() {
		Detach( TRUE );
	}

	// == Functions.
	// Open a process by its ID.
	bool CMemHack::OpenProcess( DWORD _dwId ) {
		Detach( TRUE );

		const CProcess::MX_OPEN_PROC_MODE opmMode = CProcess::MX_OPM_FIXED;
		switch ( opmMode ) {
			case CProcess::MX_OPM_FIXED : {
				// PROCESS_CREATE_THREAD: CreateThread()
				// PROCESS_VM_READ: ReadProcessMemory()
				// PROCESS_VM_WRITE: WriteProcessMemory()
				// PROCESS_VM_OPERATION: VirtualProtectEx(), WriteProcessMemory()
				// PROCESS_QUERY_INFORMATION: OpenProcessToken(), GetProcessMemoryInfo()
				// PROCESS_SUSPEND_RESUME: NtSuspendProcess(), NtResumeProcess()
				// PROCESS_QUERY_LIMITED_INFORMATION: GetProcessMemoryInfo()

				DWORD dwAttempts[] = {
					PROCESS_CREATE_THREAD |											// The full range of what we might want to do.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION |
						PROCESS_SUSPEND_RESUME,
					PROCESS_CREATE_THREAD |											// Maybe we can live without suspending the process.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,

					PROCESS_QUERY_INFORMATION,										// The bare minimum.
					/*PROCESS_CREATE_THREAD |											// Maybe we can live without suspending the process.
						PROCESS_VM_READ | PROCESS_VM_WRITE |
						PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,*/
				};
				for ( size_t I = 0; I < std::size( dwAttempts ); ++I ) {
					if ( m_pProcess.OpenProc( _dwId, opmMode, dwAttempts[I] ) ) {
						break;
					}
				}
				break;
			}
			default : {
				m_pProcess.OpenProc( _dwId, opmMode, 0 );
			}
		}

		if ( !m_pProcess.ProcIsOpened() ) {
			FailedToOpenProcess( _dwId );
			return false;
		}
		
		OpenedProcess();
		return true;
	}

	// Opened a process.
	void CMemHack::OpenedProcess() {
		CSecureWString wsPath = m_pProcess.QueryProcessImageName();
		CUtilities::AddOrMove( m_oOptions.vProcessHistory, wsPath, CMhsMainWindow::MX_R_RECENT_PROCESSES_SIZE );

		// Remember how to find this process again if it closes.
		m_dwReattachId = m_pProcess.ProcId();
		m_wsReattachPath = wsPath;
		m_wsReattachName = wsPath.size() ? CSecureWString( CUtilities::GetFileName( wsPath ) ) : ProcessNameById( m_dwReattachId );
		m_bReattachPending = false;
		m_sReattachSkip.clear();

		FoundAddressManager()->ProcessOpened();
	}

	// Failed to open a process.
	void CMemHack::FailedToOpenProcess( DWORD _dwId ) {
	}

	// Detach from the current process.
	void CMemHack::Detach( BOOL _bCallProcessDetach ) {
		if ( _bCallProcessDetach ) {
			m_pProcess.Detach();
		}
		//m_hProc.Reset();
	}

	/**
	 * Called (on the main thread) when the attached process closes on its own.  Detaches from it and marks it as waiting to be re-attached
	 *	(see CanSearchForReattach()).
	 *
	 * \param _dwId The ID of the process that closed.
	 * \return Returns true if _dwId is the attached process and it was detached.  Returns false if the notification is stale.
	 */
	bool CMemHack::ProcessClosed( DWORD _dwId ) {
		// The notification is posted, so another process may have been opened since.
		if ( _dwId == DWINVALID || m_pProcess.ProcId() != _dwId || m_pProcess.ProcIsOpened() ) { return false; }
		m_bReattachPending = (m_dwReattachId == _dwId);
		m_sReattachSkip.clear();
		Detach( TRUE );
		return true;
	}

	/**
	 * Determines whether the closed process should be searched for now: it closed and nothing has been opened since, the automatic re-attach
	 *	option is enabled, no process is open, and its path or file name is known.  The information needed for the search is kept whether
	 *	or not the option is enabled, so enabling the option later starts the search.
	 *
	 * \return Returns true if FindReattachProcess() should be called periodically.
	 */
	bool CMemHack::CanSearchForReattach() const {
		return m_bReattachPending && m_oOptions.bAutoReattach && m_wsReattachName.size() && !m_pProcess.ProcIsOpened();
	}

	/**
	 * Searches the running processes for the closed process.  If the Open Process "Path" option is enabled and the closed process's full
	 *	path is known, a process matches by full path (only processes with the same file name are opened to check their paths).  Otherwise
	 *	a process matches by file name alone (no process is opened).
	 *
	 * \return Returns the ID of the first matching process or DWINVALID if there is none.
	 */
	DWORD CMemHack::FindReattachProcess() {
		if ( !CanSearchForReattach() ) { return DWINVALID; }
		// Getting the paths of other processes means opening them, which the "Path" option allows.
		const bool bByPath = (m_oOptions.dwOpenProc & MX_OP_SHOW_PATH) && m_wsReattachPath.size();

		LSW_HANDLE hSnap = CSystem::CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
		if ( !hSnap.Valid() ) { return DWINVALID; }
		PROCESSENTRY32W peEntry = { sizeof( peEntry ) };
		if ( !CSystem::Process32FirstW( hSnap.hHandle, &peEntry ) ) { return DWINVALID; }

		std::set<DWORD> sRunning;
		DWORD dwFound = DWINVALID;
		do {
			sRunning.insert( peEntry.th32ProcessID );
			if ( dwFound != DWINVALID ) { continue; }
			if ( m_sReattachSkip.find( peEntry.th32ProcessID ) != m_sReattachSkip.end() ) { continue; }
			if ( !EqualNoCase( peEntry.szExeFile, m_wsReattachName ) ) { continue; }
			if ( !bByPath ) {
				dwFound = peEntry.th32ProcessID;
				continue;
			}
			LSW_HANDLE hProc( CSystem::OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, peEntry.th32ProcessID ) );
			if ( hProc.Valid() && EqualNoCase( ImagePath( hProc.hHandle ), m_wsReattachPath ) ) {
				dwFound = peEntry.th32ProcessID;
			}
		} while ( CSystem::Process32NextW( hSnap.hHandle, &peEntry ) );

		// A skipped process that has exited no longer needs skipping (and its ID can be reused by a new instance).
		for ( auto I = m_sReattachSkip.begin(); I != m_sReattachSkip.end(); ) {
			if ( sRunning.find( (*I) ) == sRunning.end() ) { I = m_sReattachSkip.erase( I ); }
			else { ++I; }
		}
		return dwFound;
	}

	/**
	 * Records that a process found by FindReattachProcess() could not be opened, so that the search skips it from then on.
	 *
	 * \param _dwId The ID of the process that could not be opened.
	 */
	void CMemHack::ReattachFailed( DWORD _dwId ) {
		m_sReattachSkip.insert( _dwId );
	}

	/**
	 * Finds a running process by the full path of its executable.  Only processes with the same file name are opened (with
	 *	PROCESS_QUERY_LIMITED_INFORMATION access) to check their paths.
	 *
	 * \param _wsPath The full path of the executable.
	 * \return Returns the ID of the first matching process or DWINVALID if there is none.
	 */
	DWORD CMemHack::FindProcessByPath( const std::wstring &_wsPath ) {
		if ( _wsPath.empty() ) { return DWINVALID; }
		try {
			const std::wstring wsName = CUtilities::GetFileName( _wsPath );
			if ( wsName.empty() ) { return DWINVALID; }

			LSW_HANDLE hSnap = CSystem::CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
			if ( !hSnap.Valid() ) { return DWINVALID; }
			PROCESSENTRY32W peEntry = { sizeof( peEntry ) };
			if ( !CSystem::Process32FirstW( hSnap.hHandle, &peEntry ) ) { return DWINVALID; }
			const DWORD dwSelf = ::GetCurrentProcessId();
			do {
				if ( peEntry.th32ProcessID == dwSelf || peEntry.th32ProcessID == 0 ) { continue; }
				if ( !EqualNoCase( peEntry.szExeFile, wsName ) ) { continue; }
				LSW_HANDLE hProc( CSystem::OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, peEntry.th32ProcessID ) );
				if ( hProc.Valid() && EqualNoCase( ImagePath( hProc.hHandle ), _wsPath ) ) { return peEntry.th32ProcessID; }
			} while ( CSystem::Process32NextW( hSnap.hHandle, &peEntry ) );
		}
		catch ( ... ) {}
		return DWINVALID;
	}

	/**
	 * Gets the file name of a running process from a process snapshot (the process is not opened).
	 *
	 * \param _dwId The ID of the process.
	 * \return Returns the process's file name or an empty string if it is not found.
	 */
	CSecureWString CMemHack::ProcessNameById( DWORD _dwId ) {
		if ( _dwId == DWINVALID ) { return CSecureWString(); }
		LSW_HANDLE hSnap = CSystem::CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
		if ( !hSnap.Valid() ) { return CSecureWString(); }
		PROCESSENTRY32W peEntry = { sizeof( peEntry ) };
		if ( !CSystem::Process32FirstW( hSnap.hHandle, &peEntry ) ) { return CSecureWString(); }
		do {
			if ( peEntry.th32ProcessID == _dwId ) { return CSecureWString( peEntry.szExeFile ); }
		} while ( CSystem::Process32NextW( hSnap.hHandle, &peEntry ) );
		return CSecureWString();
	}

	/**
	 * Gets the full path of a process.
	 *
	 * \param _hProcess A handle to the process with PROCESS_QUERY_LIMITED_INFORMATION access.
	 * \return Returns the full path of the process or an empty string on failure.
	 */
	CSecureWString CMemHack::ImagePath( HANDLE _hProcess ) {
		CSecureWString wsPath;
		for ( DWORD dwSize = MAX_PATH; dwSize <= 32 * 1024; dwSize *= 2 ) {
			wsPath.resize( dwSize );
			DWORD dwLen = dwSize;
			if ( CSystem::QueryFullProcessImageNameW( _hProcess, 0, wsPath.data(), &dwLen ) ) {
				wsPath.resize( dwLen );
				return wsPath;
			}
			if ( ::GetLastError() != ERROR_INSUFFICIENT_BUFFER ) { break; }
		}
		return CSecureWString();
	}

	/**
	 * Compares two strings ordinally, ignoring case (as the file system compares file names).
	 *
	 * \param _pwcLeft The left string.
	 * \param _wsRight The right string.
	 * \return Returns true if the strings are equal, ignoring case.
	 */
	bool CMemHack::EqualNoCase( const wchar_t * _pwcLeft, const std::wstring &_wsRight ) {
		return ::CompareStringOrdinal( _pwcLeft, -1, _wsRight.c_str(), static_cast<int>(_wsRight.size()), TRUE ) == CSTR_EQUAL;
	}

	/**
	 * Compares two strings ordinally, ignoring case (as the file system compares file names).
	 *
	 * \param _wsLeft The left string.
	 * \param _wsRight The right string.
	 * \return Returns true if the strings are equal, ignoring case.
	 */
	bool CMemHack::EqualNoCase( const std::wstring &_wsLeft, const std::wstring &_wsRight ) {
		return ::CompareStringOrdinal( _wsLeft.c_str(), static_cast<int>(_wsLeft.size()), _wsRight.c_str(), static_cast<int>(_wsRight.size()), TRUE ) == CSTR_EQUAL;
	}

	// Gets the options.
	const MX_OPTIONS & CMemHack::Options() const {
		// Gather system-wide options into our structure.
		m_oOptions.bDataTypesAsCodeNames = (CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_CODENAMES) ? TRUE : FALSE;
		m_oOptions.bDataTypeRanges = (CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_SHOWRANGES) ? TRUE : FALSE;
		m_oOptions.bDataTypeSizes = (CUtilities::Options.dwDataTypeOptions & CUtilities::MX_DTO_SHOWSIZES) ? TRUE : FALSE;
		m_oOptions.bUse0x = CUtilities::Options.bUse0xForHex;
		m_oOptions.bUse0o = CUtilities::Options.bUse0oForOct;
		m_oOptions.bShortEnums = CUtilities::Options.bShortenEnumNames;
		return m_oOptions;
	}

	// Gets the Floating-Point Studio options for read and write.
	MX_FLOAT_STUDIO_OPTIONS & CMemHack::FloatStudioOptions() {
		return m_fsoOptions;
	}

	// Sets the options.
	void CMemHack::SetOptions( const MX_OPTIONS &_oOptions ) {
		m_oOptions = _oOptions;
		// Disperse options across the system.
		DWORD dwDataTypeOpts = 0;
		dwDataTypeOpts |= m_oOptions.bDataTypesAsCodeNames ? CUtilities::MX_DTO_CODENAMES : 0;
		dwDataTypeOpts |= m_oOptions.bDataTypeRanges ? CUtilities::MX_DTO_SHOWRANGES : 0;
		dwDataTypeOpts |= m_oOptions.bDataTypeSizes ? CUtilities::MX_DTO_SHOWSIZES : 0;
		CUtilities::Options.dwDataTypeOptions = dwDataTypeOpts;
		CUtilities::Options.bUse0xForHex = m_oOptions.bUse0x;
		CUtilities::Options.bUse0oForOct = m_oOptions.bUse0o;
		CUtilities::Options.bShortenEnumNames = m_oOptions.bShortEnums;
	}

	// Applies the lock to all timer-based locked Found Addresses.
	void CMemHack::ApplyFoundAddressLocks( bool _bAllLocked ) {
		auto famMan = FoundAddressManager();
		famMan->ApplyTimerLocks();
	}

	// Executes a program by index.
	bool CMemHack::ExecuteProgramByIdx( size_t _stIdx ) {
		if ( _stIdx >= m_vPrograms.size() ) { return false; }
		HINSTANCE hReturn = ::ShellExecuteW( NULL,
			L"open",
			m_vPrograms[_stIdx].wsPath.c_str(),
			m_vPrograms[_stIdx].wsArgs.c_str(),
			m_vPrograms[_stIdx].wsWorkingDir.c_str(),
			m_vPrograms[_stIdx].iShowCmd );
		return reinterpret_cast<INT_PTR>(hReturn) > 32;
	}

	//// Saves all program settings.
	//bool CMemHack::SaveSettings( const std::wstring &_wsPath, bool _bAsJson ) const {
	//	CSecureWString wsFinalPath = CSystem::GetSelfPathW();
	//	if ( _wsPath.size() ) {
	//		wsFinalPath += _wsPath;
	//	}
	//	else {
	//		wsFinalPath += _bAsJson ? _DEC_WS_3F15B0CA_config_json : _DEC_WS_7B969963_app_config;
	//	}
	//	std::vector<uint8_t> vBuffer;
	//	if ( _bAsJson ) {
	//		lson::CJson::LSON_ELEMENT eRoot;
	//		lson::CJson::CreateObjectElement( "", eRoot );
	//		if ( !SaveSettings( &eRoot, nullptr, Options() ) ) { return false; }
	//		if ( !lson::CJson::WriteElement( eRoot, vBuffer, 0 ) ) { return false; }
	//		/*vBuffer.push_back( 0 );
	//		::OutputDebugStringA( reinterpret_cast<LPCSTR>(vBuffer.data()) );*/
	//	}
	//	else {
	//		
	//		CStream sStream( vBuffer );
	//		if ( !SaveSettings( nullptr, &sStream, Options() ) ) { return false; }
	//	}
	//	
	//	CFile fFile;
	//	if ( !fFile.CreateNewFile( wsFinalPath.c_str(), FALSE ) ) { return false; }
	//	if ( !fFile.Write( vBuffer.data(), static_cast<DWORD>(vBuffer.size()) ) ) { return false; }
	//	
	//	return true;
	//}

	//// Loads all program settings.
	//bool CMemHack::LoadSettings( const std::wstring &_wsPath, bool _bAsJson ) {
	//	CSecureWString wsFinalPath = CSystem::GetSelfPathW();
	//	if ( _wsPath.size() ) {
	//		wsFinalPath += _wsPath;
	//	}
	//	else {
	//		wsFinalPath += _bAsJson ? _DEC_WS_3F15B0CA_config_json : _DEC_WS_7B969963_app_config;
	//	}
	//	std::vector<uint8_t> vBuffer;
	//	CFile fFile;
	//	fFile.LoadToMemory( wsFinalPath.c_str(), vBuffer );
	//	if ( vBuffer.size() == 0 ) { return false; }

	//	if ( _bAsJson ) {
	//		lson::CJson jSon;
	//		vBuffer.push_back( 0 );

	//		if ( !jSon.SetJson( reinterpret_cast<const char *>(vBuffer.data()) ) ) { return false; }
	//		if ( !LoadSettings( &jSon, nullptr, m_oOptions ) ) { return false; }
	//	}
	//	else {
	//		CStream sStream( vBuffer );
	//		if ( !LoadSettings( nullptr, &sStream, m_oOptions ) ) { return false; }
	//	}
	//	SetOptions( m_oOptions );

	//	return true;
	//}

	// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
	bool CMemHack::SaveSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary, const MX_OPTIONS &_oOptions ) const {
		if ( _peJson == nullptr && nullptr == _psBinary ) { return false; }
		try {
			// 2: Added MX_OPTIONS::bAutoReattach to the open-process settings.
			uint32_t ui32Version = 5;
			if ( _peJson ) {
				MX_JSON_NUMBER( _DEC_S_70A1EA5F_Version, ui32Version, _peJson );

				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateObjectElement( _DEC_S_01940FD6_General, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
				if ( !SaveGeneralSettings( _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get(), _psBinary, _oOptions ) ) { return false; }

				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateObjectElement( _DEC_S_AD6A7CD0_OpenProc, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
				if ( !SaveOpenProcSettings( _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get(), _psBinary, _oOptions ) ) { return false; }

				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateObjectElement( _DEC_S_28CEB4AC_SearchSettings, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
				if ( !SaveSearchSettings( _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get(), _psBinary, _oOptions ) ) { return false; }

				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateObjectElement( _DEC_S_CAB443AC_EditSettings, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
				if ( !SaveEditSettings( _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get(), _psBinary, _oOptions ) ) { return false; }
			}
			else {
				_psBinary->WriteUi32( ui32Version );
				if ( !SaveGeneralSettings( nullptr, _psBinary, _oOptions ) ) { return false; }
				if ( !SaveOpenProcSettings( nullptr, _psBinary, _oOptions ) ) { return false; }
				if ( !SaveSearchSettings( nullptr, _psBinary, _oOptions ) ) { return false; }
				if ( !SaveEditSettings( nullptr, _psBinary, _oOptions ) ) { return false; }
			}
		}
		catch ( ... ) {
			return false;
		}
		return true;
	}

	// Loads settings from either a JSON object or a byte buffer.
	bool CMemHack::LoadSettings( lson::CJson * _pjJson, CStream * _psBinary, MX_OPTIONS &_oOptions ) {
		if ( nullptr == _pjJson && nullptr == _psBinary ) { return false; }
		if ( _pjJson ) {
			if ( !_pjJson->GetContainer() ) { return false; }
			size_t stRoot = _pjJson->GetContainer()->GetRoot();
			const lson::CJsonContainer::LSON_JSON_VALUE & jvRoot = _pjJson->GetContainer()->GetValue( stRoot );

			const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal = _pjJson->GetContainer()->GetMemberByName( jvRoot, _DEC_S_70A1EA5F_Version );
			if ( !pjvVal ) { return false; }
			if ( pjvVal->vtType != lson::CJsonContainer::LSON_VT_DECIMAL ) { return false; }
			uint32_t ui32Version = static_cast<uint32_t>(pjvVal->u.dDecimal);

			pjvVal = _pjJson->GetContainer()->GetMemberByName( jvRoot, _DEC_S_01940FD6_General );
			if ( !pjvVal || !LoadGeneralSettings( pjvVal, _pjJson->GetContainer(), nullptr, _oOptions, ui32Version ) ) { return false; }

			pjvVal = _pjJson->GetContainer()->GetMemberByName( jvRoot, _DEC_S_AD6A7CD0_OpenProc );
			if ( !pjvVal || !LoadOpenProcSettings( pjvVal, _pjJson->GetContainer(), nullptr, _oOptions, ui32Version ) ) { return false; }

			pjvVal = _pjJson->GetContainer()->GetMemberByName( jvRoot, _DEC_S_28CEB4AC_SearchSettings );
			if ( !pjvVal || !LoadSearchSettings( pjvVal, _pjJson->GetContainer(), nullptr, _oOptions, ui32Version ) ) { return false; }

			pjvVal = _pjJson->GetContainer()->GetMemberByName( jvRoot, _DEC_S_CAB443AC_EditSettings );
			if ( !pjvVal || !LoadEditSettings( pjvVal, _pjJson->GetContainer(), nullptr, _oOptions, ui32Version ) ) { return false; }
		}
		else {
			uint32_t ui32Version;
			if ( !_psBinary->ReadUi32( ui32Version ) ) { return false; }

			if ( !LoadGeneralSettings( nullptr, nullptr, _psBinary, _oOptions, ui32Version ) ) { return false; }
			if ( !LoadOpenProcSettings( nullptr, nullptr, _psBinary, _oOptions, ui32Version ) ) { return false; }
			if ( !LoadSearchSettings( nullptr, nullptr, _psBinary, _oOptions, ui32Version ) ) { return false; }
			if ( !LoadEditSettings( nullptr, nullptr, _psBinary, _oOptions, ui32Version ) ) { return false; }
		}
		return true;
	}

	// The address reader for expressions.
	bool __stdcall CMemHack::ExpAddressHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData, ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		CMemHack * _mhMemHack = reinterpret_cast<CMemHack *>(_uiptrData);
		size_t sOffset;
		CUtilities::MX_BYTESWAP bsByteSwap = static_cast<CUtilities::MX_BYTESWAP>(_mhMemHack->Options().bsByteswap);
		switch ( _ctType ) {
			case ee::EE_CT_INT8 : {
				_rResult.ncType = ee::EE_NC_SIGNED;
				int8_t i8Val;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &i8Val, sizeof( i8Val ), sOffset, bsByteSwap, NULL ) ) {
					_rResult.u.i64Val = i8Val;
					return true;
				}
				break;
			}
			case ee::EE_CT_INT16 : {
				_rResult.ncType = ee::EE_NC_SIGNED;
				int16_t i16Val;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &i16Val, sizeof( i16Val ), sOffset, bsByteSwap, NULL ) ) {
					_rResult.u.i64Val = i16Val;
					return true;
				}
				break;
			}
			case ee::EE_CT_INT32 : {
				_rResult.ncType = ee::EE_NC_SIGNED;
				int32_t i32Val;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &i32Val, sizeof( i32Val ), sOffset, bsByteSwap, NULL ) ) {
					_rResult.u.i64Val = i32Val;
					return true;
				}
				break;
			}
			case ee::EE_CT_INT64 : {
				_rResult.ncType = ee::EE_NC_SIGNED;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.i64Val, sizeof( _rResult.u.i64Val ), sOffset, bsByteSwap, NULL ) ) {
					return true;
				}
				break;
			}

			case ee::EE_CT_UINT8 : {
				_rResult.ncType = ee::EE_NC_UNSIGNED;
				_rResult.u.ui64Val = 0;
				return _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.ui64Val, sizeof( uint8_t ), sOffset, bsByteSwap, NULL );
			}
			case ee::EE_CT_UINT16 : {
				_rResult.ncType = ee::EE_NC_UNSIGNED;
				_rResult.u.ui64Val = 0;
				return _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.ui64Val, sizeof( uint16_t ), sOffset, bsByteSwap, NULL );
			}
			case ee::EE_CT_UINT32 : {
				_rResult.ncType = ee::EE_NC_UNSIGNED;
				_rResult.u.ui64Val = 0;
				return _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.ui64Val, sizeof( uint32_t ), sOffset, bsByteSwap, NULL );
			}
			case ee::EE_CT_UINT64 : {
				_rResult.ncType = ee::EE_NC_UNSIGNED;
				_rResult.u.ui64Val = 0;
				return _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.ui64Val, sizeof( uint64_t ), sOffset, bsByteSwap, NULL );
			}


			case ee::EE_CT_FLOAT16 : {
				_rResult.ncType = ee::EE_NC_FLOATING;
				uint16_t ui16Val = 0;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &ui16Val, sizeof( ui16Val ), sOffset, bsByteSwap, NULL ) ) {
					_rResult.u.dVal = ee::CFloat16( ui16Val ).Value();
					return true;
				}
				break;
			}
			case ee::EE_CT_FLOAT : {
				_rResult.ncType = ee::EE_NC_FLOATING;
				float fVal = 0.0f;
				if ( _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &fVal, sizeof( fVal ), sOffset, bsByteSwap, NULL ) ) {
					_rResult.u.dVal = fVal;
					return true;
				}
				break;
			}
			case ee::EE_CT_DOUBLE : {
				_rResult.ncType = ee::EE_NC_FLOATING;
				_rResult.u.dVal = 0;
				return _mhMemHack->Process().ReadProcessMemory_PreProcessed( _ui64Address, &_rResult.u.dVal, sizeof( _rResult.u.dVal ), sOffset, bsByteSwap, NULL );
			}
		}
		_rResult.ncType = ee::EE_NC_INVALID;
		return false;
	}

	// The address writer for expressions.
	bool __stdcall CMemHack::ExpAddressWriteHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData, ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		CMemHack * _mhMemHack = reinterpret_cast<CMemHack *>(_uiptrData);
		switch ( _rResult.ncType ) {
			case ee::EE_NC_UNSIGNED : {
				switch ( _ctType ) {
#define MX_SIGNED( BITS )																																\
	case ee::EE_CT_INT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_SIGNED;																												\
		int ## BITS ## _t iVal = static_cast<int ## BITS ## _t>(_rResult.u.ui64Val);																	\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.i64Val = iVal;																													\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_SIGNED( 8 )
					MX_SIGNED( 16 )
					MX_SIGNED( 32 )
					MX_SIGNED( 64 )
#undef MX_SIGNED

#define MX_UNSIGNED( BITS )																																\
	case ee::EE_CT_UINT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_UNSIGNED;																											\
		uint ## BITS ## _t iVal = static_cast<uint ## BITS ## _t>(_rResult.u.ui64Val);																	\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.ui64Val = iVal;																													\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_UNSIGNED( 8 )
					MX_UNSIGNED( 16 )
					MX_UNSIGNED( 32 )
					MX_UNSIGNED( 64 )
#undef MX_UNSIGNED

					case ee::EE_CT_FLOAT : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						float fVal = static_cast<float>(_rResult.u.ui64Val);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &fVal, sizeof( fVal ), NULL ) ) {
							_rResult.u.dVal = fVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_DOUBLE : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						double dVal = static_cast<double>(_rResult.u.ui64Val);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &dVal, sizeof( dVal ), NULL ) ) {
							_rResult.u.dVal = dVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_FLOAT16 : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						ee::CFloat16 f16Val = ee::CFloat16( static_cast<double>(_rResult.u.ui64Val) );
						uint16_t uiVal = f16Val.RawValue();
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &uiVal, sizeof( uiVal ), NULL ) ) {
							_rResult.u.dVal = f16Val.Value();
							return true;
						}
						break;
					}
				}
			}
			case ee::EE_NC_SIGNED : {
				switch ( _ctType ) {
#define MX_SIGNED( BITS )																																\
	case ee::EE_CT_INT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_SIGNED;																												\
		int ## BITS ## _t iVal = static_cast<int ## BITS ## _t>(_rResult.u.i64Val);																		\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.i64Val = iVal;																													\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_SIGNED( 8 )
					MX_SIGNED( 16 )
					MX_SIGNED( 32 )
					MX_SIGNED( 64 )
#undef MX_SIGNED

#define MX_UNSIGNED( BITS )																																\
	case ee::EE_CT_UINT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_UNSIGNED;																											\
		uint ## BITS ## _t iVal = static_cast<uint ## BITS ## _t>(_rResult.u.i64Val);																	\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.i64Val = iVal;																													\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_UNSIGNED( 8 )
					MX_UNSIGNED( 16 )
					MX_UNSIGNED( 32 )
					MX_UNSIGNED( 64 )
#undef MX_UNSIGNED

					case ee::EE_CT_FLOAT : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						float fVal = static_cast<float>(_rResult.u.i64Val);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &fVal, sizeof( fVal ), NULL ) ) {
							_rResult.u.dVal = fVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_DOUBLE : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						double dVal = static_cast<double>(_rResult.u.i64Val);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &dVal, sizeof( dVal ), NULL ) ) {
							_rResult.u.dVal = dVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_FLOAT16 : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						ee::CFloat16 f16Val = ee::CFloat16( static_cast<double>(_rResult.u.i64Val) );
						uint16_t uiVal = f16Val.RawValue();
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &uiVal, sizeof( uiVal ), NULL ) ) {
							_rResult.u.dVal = f16Val.Value();
							return true;
						}
						break;
					}
				}
			}
			case ee::EE_NC_FLOATING : {
				switch ( _ctType ) {
#define MX_SIGNED( BITS )																																\
	case ee::EE_CT_INT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_SIGNED;																												\
		int ## BITS ## _t iVal = static_cast<int ## BITS ## _t>(_rResult.u.dVal);																		\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.i64Val = iVal;																													\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_SIGNED( 8 )
					MX_SIGNED( 16 )
					MX_SIGNED( 32 )
					MX_SIGNED( 64 )
#undef MX_SIGNED

#define MX_UNSIGNED( BITS )																																\
	case ee::EE_CT_UINT ## BITS : {																														\
		_rResult.ncType = ee::EE_NC_UNSIGNED;																											\
		uint ## BITS ## _t iVal = static_cast<uint ## BITS ## _t>(_rResult.u.dVal);																		\
		if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &iVal, sizeof( iVal ), NULL ) ) {												\
			_rResult.u.dVal = iVal;																														\
			return true;																																\
		}																																				\
		break;																																			\
	}
					MX_UNSIGNED( 8 )
					MX_UNSIGNED( 16 )
					MX_UNSIGNED( 32 )
					MX_UNSIGNED( 64 )
#undef MX_UNSIGNED

					case ee::EE_CT_FLOAT : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						float fVal = static_cast<float>(_rResult.u.dVal);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &fVal, sizeof( fVal ), NULL ) ) {
							_rResult.u.dVal = fVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_DOUBLE : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						double dVal = static_cast<double>(_rResult.u.dVal);
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &dVal, sizeof( dVal ), NULL ) ) {
							_rResult.u.dVal = dVal;
							return true;
						}
						break;
					}
					case ee::EE_CT_FLOAT16 : {
						_rResult.ncType = ee::EE_NC_FLOATING;
						ee::CFloat16 f16Val = ee::CFloat16( static_cast<double>(_rResult.u.dVal) );
						uint16_t uiVal = f16Val.RawValue();
						if ( _mhMemHack->WriteProcessMemory_PreProcessed( _ui64Address, &uiVal, sizeof( uiVal ), NULL ) ) {
							_rResult.u.dVal = f16Val.Value();
							return true;
						}
						break;
					}
				}
			}
		}

		_rResult.ncType = ee::EE_NC_INVALID;
		return false;
	}

	// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
	bool CMemHack::SaveGeneralSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary, const MX_OPTIONS &_oOptions ) const {
		if ( _peJson ) {
			MX_JSON_NUMBER( _DEC_S_A28FE3CD_FoundAddressRate, _oOptions.dwFoundAddressRefresh, _peJson );
			MX_JSON_NUMBER( _DEC_S_CD01A1C1_MainRefreshRate, _oOptions.dwMainRefresh, _peJson );
			MX_JSON_NUMBER( _DEC_S_6BC41969_LockedRefreshRate, _oOptions.dwLockedRefresh, _peJson );
			MX_JSON_NUMBER( _DEC_S_07F2BA28_ExpressionRefreshRate, _oOptions.dwExpressionRefresh, _peJson );

			MX_JSON_BOOL( _DEC_S_9385205C_DataAsCodeName, _oOptions.bDataTypesAsCodeNames, _peJson );
			MX_JSON_BOOL( _DEC_S_13C49137_DataSizes, _oOptions.bDataTypeSizes, _peJson );
			MX_JSON_BOOL( _DEC_S_98EB9780_DataRanges, _oOptions.bDataTypeRanges, _peJson );
			MX_JSON_BOOL( _DEC_S_2DFB9F4D_UseXx, _oOptions.bUse0x, _peJson );
			MX_JSON_BOOL( _DEC_S_ABAB9E1C_UseOo, _oOptions.bUse0o, _peJson );
			MX_JSON_BOOL( _DEC_S_B412829D_ShortEnums, _oOptions.bShortEnums, _peJson );
		}
		else {
			if ( !_psBinary->Write( _oOptions.dwFoundAddressRefresh ) ) { return false; }
			if ( !_psBinary->Write( _oOptions.dwMainRefresh ) ) { return false; }
			if ( !_psBinary->Write( _oOptions.dwLockedRefresh ) ) { return false; }
			if ( !_psBinary->Write( _oOptions.dwExpressionRefresh ) ) { return false; }

			if ( !_psBinary->WriteUi8( _oOptions.bDataTypesAsCodeNames ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bDataTypeSizes ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bDataTypeRanges ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bUse0x ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bUse0o ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bShortEnums ? TRUE : FALSE ) ) { return false; }
		}
		return true;
	}

	// Loads general settings from either a JSON object or a byte buffer.
	bool CMemHack::LoadGeneralSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjJson, lson::CJsonContainer * _pjcContainer, CStream * _psBinary, MX_OPTIONS &_oOptions, uint32_t /*_ui32Version*/ ) {
		if ( nullptr == _pjJson && _psBinary == nullptr ) { return false; }
		if ( _pjJson ) {
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;
			MX_JSON_GET_NUMBER( _DEC_S_A28FE3CD_FoundAddressRate, _oOptions.dwFoundAddressRefresh, DWORD, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_CD01A1C1_MainRefreshRate, _oOptions.dwMainRefresh, DWORD, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_6BC41969_LockedRefreshRate, _oOptions.dwLockedRefresh, DWORD, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_07F2BA28_ExpressionRefreshRate, _oOptions.dwExpressionRefresh, DWORD, pjvVal, _pjJson );

			MX_JSON_GET_BOOL( _DEC_S_9385205C_DataAsCodeName, _oOptions.bDataTypesAsCodeNames, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_13C49137_DataSizes, _oOptions.bDataTypeSizes, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_98EB9780_DataRanges, _oOptions.bDataTypeRanges, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_2DFB9F4D_UseXx, _oOptions.bUse0x, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_ABAB9E1C_UseOo, _oOptions.bUse0o, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_B412829D_ShortEnums, _oOptions.bShortEnums, pjvVal, _pjJson );
		}
		else {
			if ( !_psBinary->Read( _oOptions.dwFoundAddressRefresh ) ) { return false; }
			if ( !_psBinary->Read( _oOptions.dwMainRefresh ) ) { return false; }
			if ( !_psBinary->Read( _oOptions.dwLockedRefresh ) ) { return false; }
			if ( !_psBinary->Read( _oOptions.dwExpressionRefresh ) ) { return false; }
			uint8_t ui8Tmp;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bDataTypesAsCodeNames = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bDataTypeSizes = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bDataTypeRanges = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bUse0x = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bUse0o = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bShortEnums = ui8Tmp ? TRUE : FALSE;

		}
		return true;
	}

	// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
	bool CMemHack::SaveOpenProcSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary, const MX_OPTIONS &_oOptions ) const {
		if ( _peJson ) {
			MX_JSON_NUMBER( _DEC_S_3C318291_OpenProcFlags, _oOptions.dwOpenProc, _peJson );
			MX_JSON_BOOL( _DEC_S_8534E73B_AutoReAttach, _oOptions.bAutoReattach, _peJson );
		}
		else {
			if ( !_psBinary->Write( _oOptions.dwOpenProc ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bAutoReattach ? TRUE : FALSE ) ) { return false; }
		}
		return true;
	}

	// Loads open-process settings from either a JSON object or a byte buffer.
	bool CMemHack::LoadOpenProcSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjJson, lson::CJsonContainer * _pjcContainer, CStream * _psBinary, MX_OPTIONS &_oOptions, uint32_t _ui32Version ) {
		if ( nullptr == _pjJson && _psBinary == nullptr ) { return false; }
		if ( _pjJson ) {
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;
			MX_JSON_GET_NUMBER( _DEC_S_3C318291_OpenProcFlags, _oOptions.dwOpenProc, DWORD, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_8534E73B_AutoReAttach, _oOptions.bAutoReattach, pjvVal, _pjJson );
		}
		else {
			if ( !_psBinary->Read( _oOptions.dwOpenProc ) ) { return false; }
			if ( _ui32Version >= 2 ) {
				uint8_t ui8Tmp;
				if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
				_oOptions.bAutoReattach = ui8Tmp ? TRUE : FALSE;
			}
		}
		return true;
	}

	// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
	bool CMemHack::SaveSearchSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary, const MX_OPTIONS &_oOptions ) const {
		if ( _peJson ) {
			MX_JSON_BOOL( _DEC_S_7880ABD5_MemImage, _oOptions.bMemImage, _peJson );
			MX_JSON_BOOL( _DEC_S_5503B2D4_MemPrivate, _oOptions.bMemPrivate, _peJson );
			MX_JSON_BOOL( _DEC_S_C1B1C624_MemMapped, _oOptions.bMemMapped, _peJson );

			MX_JSON_NUMBER( _DEC_S_9346CF9D_ThreadPriority, _oOptions.iThreadPriority, _peJson );
			MX_JSON_NUMBER( _DEC_S_908E909C_BufferSize, _oOptions.ui64BufferSize, _peJson );

			MX_JSON_BOOL( _DEC_S_9C78FB44_PauseTarget, _oOptions.bPauseTarget, _peJson );
			MX_JSON_BOOL( _DEC_S_017D084F_UseEpsilon, _oOptions.bUseEpsilon, _peJson );
			MX_JSON_BOOL( _DEC_S_8FF5F221_SmartEpsilon, _oOptions.bSmartEpsilon, _peJson );
			MX_JSON_NUMBER( _DEC_S_7183A384_Epsilon, _oOptions.dEpsilon, _peJson );
			MX_JSON_NUMBER( _DEC_S_AE3F9CFF_Alignment, _oOptions.ui32Alignment, _peJson );
			MX_JSON_BOOL( _DEC_S_22E9689D_Aligned, _oOptions.bAligned, _peJson );

			MX_JSON_BOOL( _DEC_S_13EE0CBD_MatchCase, _oOptions.bMatchCase, _peJson );
			MX_JSON_BOOL( _DEC_S_E2A98D3C_WholeWord, _oOptions.bWholeWord, _peJson );
			MX_JSON_BOOL( _DEC_S_D29678C3_IsHex, _oOptions.bIsHex, _peJson );
			MX_JSON_BOOL( _DEC_S_0769B140_ResolveEscapes, _oOptions.bResolveEscapes, _peJson );
			MX_JSON_BOOL( _DEC_S_220D47BC_Wildcards, _oOptions.bWildcard, _peJson );
			MX_JSON_BOOL( _DEC_S_87690053_LingIgnoreCase, _oOptions.bLingIgnoreCase, _peJson );
			MX_JSON_BOOL( _DEC_S_4AAB5CCD_LinkIgnoreDiacritic, _oOptions.bLingIgnoreDiacritic, _peJson );
			MX_JSON_BOOL( _DEC_S_D24B1BCF_IgnoreKana, _oOptions.bIgnoreKana, _peJson );
			MX_JSON_BOOL( _DEC_S_CEB15581_IgnoreNoSpace, _oOptions.bIgnoreNoSpace, _peJson );
			MX_JSON_BOOL( _DEC_S_80E4546E_IgnoreSymbols, _oOptions.bIgnoreSymbols, _peJson );
			MX_JSON_BOOL( _DEC_S_C0E4A373_IgnoreWidth, _oOptions.bIgnoreWidth, _peJson );
			MX_JSON_BOOL( _DEC_S_2937FA36_RegexSingleLine, _oOptions.bRegexSingleLine, _peJson );
			MX_JSON_BOOL( _DEC_S_4F5DA621_RegexMultiLine, _oOptions.bRegexMultiLine, _peJson );
			MX_JSON_BOOL( _DEC_S_6AE0CEA2_RegexExtended, _oOptions.bRegexExtended, _peJson );
			MX_JSON_BOOL( _DEC_S_3EE2DC3A_RegexFindLongest, _oOptions.bRegexFindLongest, _peJson );
			MX_JSON_BOOL( _DEC_S_AA86E6A0_RegexNegateSingleLine, _oOptions.bRegexNegateSingleLine, _peJson );
			
			MX_JSON_NUMBER( _DEC_S_095E5602_RegexFlavor, _oOptions.uiRegexFlavor, _peJson );
			MX_JSON_NUMBER( _DEC_S_12EECDA8_ByteSwap, _oOptions.bsByteswap, _peJson );
			{
				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateStringElement( _DEC_S_19280E4E_From, ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.wsFromText ) ), (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			}
			{
				CSecureWString swsTmp = CUtilities::EscapeNonJson( _oOptions.wsToText, false );
				_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
				lson::CJson::CreateStringElement( _DEC_S_4203F666_To, ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.wsToText ) ), (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_1A995A53_FromHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vFromHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vFromHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_B517206A_ToHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vToHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vToHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

		}
		else {
			if ( !_psBinary->WriteUi8( _oOptions.bMemImage ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bMemPrivate ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bMemMapped ? TRUE : FALSE ) ) { return false; }

			if ( !_psBinary->WriteI32( _oOptions.iThreadPriority ) ) { return false; }
			if ( !_psBinary->WriteUi64( _oOptions.ui64BufferSize ) ) { return false; }

			if ( !_psBinary->WriteUi8( _oOptions.bPauseTarget ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bUseEpsilon ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bSmartEpsilon ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteF64( _oOptions.dEpsilon ) ) { return false; }
			if ( !_psBinary->WriteUi32( _oOptions.ui32Alignment ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bAligned ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( FALSE ) ) { return false; }

			if ( !_psBinary->WriteUi8( _oOptions.bMatchCase ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bWholeWord ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bIsHex ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bResolveEscapes ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bWildcard ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bLingIgnoreCase ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bLingIgnoreDiacritic ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bIgnoreKana ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bIgnoreNoSpace ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bIgnoreSymbols ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bIgnoreWidth ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bRegexSingleLine ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bRegexMultiLine ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bRegexExtended ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bRegexFindLongest ? TRUE : FALSE ) ) { return false; }
			if ( !_psBinary->WriteUi8( _oOptions.bRegexNegateSingleLine ? TRUE : FALSE ) ) { return false; }

			if ( !_psBinary->WriteUi32( _oOptions.uiRegexFlavor ) ) { return false; }
			if ( !_psBinary->WriteUi32( _oOptions.bsByteswap ) ) { return false; }

			if ( !_psBinary->WriteStringU16( _oOptions.wsFromText ) ) { return false; }
			if ( !_psBinary->WriteStringU16( _oOptions.wsToText ) ) { return false; }

			if ( !_psBinary->WriteUi32( _oOptions.vFromHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vFromHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vFromHistory[I] ) ) { return false; }
			}
			if ( !_psBinary->WriteUi32( _oOptions.vToHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vToHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vToHistory[I] ) ) { return false; }
			}

		}
		return true;
	}

	// Loads search settings from either a JSON object or a byte buffer.
	bool CMemHack::LoadSearchSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjJson, lson::CJsonContainer * _pjcContainer, CStream * _psBinary, MX_OPTIONS &_oOptions, uint32_t _ui32Version ) {
		if ( nullptr == _pjJson && _psBinary == nullptr ) { return false; }
		if ( _pjJson ) {
			const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;
			MX_JSON_GET_BOOL( _DEC_S_7880ABD5_MemImage, _oOptions.bMemImage, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_5503B2D4_MemPrivate, _oOptions.bMemPrivate, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_C1B1C624_MemMapped, _oOptions.bMemMapped, pjvVal, _pjJson );

			MX_JSON_GET_NUMBER( _DEC_S_9346CF9D_ThreadPriority, _oOptions.iThreadPriority, INT, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_908E909C_BufferSize, _oOptions.ui64BufferSize, UINT64, pjvVal, _pjJson );

			MX_JSON_GET_BOOL( _DEC_S_9C78FB44_PauseTarget, _oOptions.bPauseTarget, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_017D084F_UseEpsilon, _oOptions.bUseEpsilon, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_8FF5F221_SmartEpsilon, _oOptions.bSmartEpsilon, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_7183A384_Epsilon, _oOptions.dEpsilon, DOUBLE, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_AE3F9CFF_Alignment, _oOptions.ui32Alignment, UINT32, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_22E9689D_Aligned, _oOptions.bAligned, pjvVal, _pjJson );

			MX_JSON_GET_BOOL( _DEC_S_13EE0CBD_MatchCase, _oOptions.bMatchCase, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_E2A98D3C_WholeWord, _oOptions.bWholeWord, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_D29678C3_IsHex, _oOptions.bIsHex, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_0769B140_ResolveEscapes, _oOptions.bResolveEscapes, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_220D47BC_Wildcards, _oOptions.bWildcard, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_87690053_LingIgnoreCase, _oOptions.bLingIgnoreCase, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_4AAB5CCD_LinkIgnoreDiacritic, _oOptions.bLingIgnoreDiacritic, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_D24B1BCF_IgnoreKana, _oOptions.bIgnoreKana, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_CEB15581_IgnoreNoSpace, _oOptions.bIgnoreNoSpace, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_80E4546E_IgnoreSymbols, _oOptions.bIgnoreSymbols, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_C0E4A373_IgnoreWidth, _oOptions.bIgnoreWidth, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_2937FA36_RegexSingleLine, _oOptions.bRegexSingleLine, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_4F5DA621_RegexMultiLine, _oOptions.bRegexMultiLine, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_6AE0CEA2_RegexExtended, _oOptions.bRegexExtended, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_3EE2DC3A_RegexFindLongest, _oOptions.bRegexFindLongest, pjvVal, _pjJson );
			MX_JSON_GET_BOOL( _DEC_S_AA86E6A0_RegexNegateSingleLine, _oOptions.bRegexNegateSingleLine, pjvVal, _pjJson );
			
			MX_JSON_GET_NUMBER( _DEC_S_095E5602_RegexFlavor, _oOptions.uiRegexFlavor, UINT32, pjvVal, _pjJson );
			MX_JSON_GET_NUMBER( _DEC_S_12EECDA8_ByteSwap, _oOptions.bsByteswap, UINT32, pjvVal, _pjJson );

			MX_JSON_GET_STRING( _DEC_S_19280E4E_From, _oOptions.wsFromText, pjvVal, _pjJson );
			MX_JSON_GET_STRING( _DEC_S_4203F666_To, _oOptions.wsToText, pjvVal, _pjJson )


			pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_1A995A53_FromHistory );
			if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
				for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
					const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
					if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
						CSecureString ssTmp;
						CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
						_oOptions.vFromHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
					}
				}
			}

			pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_B517206A_ToHistory );
			if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
				for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
					const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
					if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
						CSecureString ssTmp;
						CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
						_oOptions.vToHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
					}
				}
			}
		}
		else {
			uint8_t ui8Tmp;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bMemImage = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bMemPrivate = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bMemMapped = ui8Tmp ? TRUE : FALSE;

			if ( !_psBinary->ReadI32( _oOptions.iThreadPriority ) ) { return false; }
			if ( !_psBinary->ReadUi64( _oOptions.ui64BufferSize ) ) { return false; }

			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bPauseTarget = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bUseEpsilon = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bSmartEpsilon = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadF64( _oOptions.dEpsilon ) ) { return false; }
			if ( !_psBinary->ReadUi32( _oOptions.ui32Alignment ) ) { return false; }
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bAligned = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }

			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bMatchCase = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bWholeWord = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bIsHex = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bResolveEscapes = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bWildcard = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bLingIgnoreCase = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bLingIgnoreDiacritic = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bIgnoreKana = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bIgnoreNoSpace = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bIgnoreSymbols = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bIgnoreWidth = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bRegexSingleLine = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bRegexMultiLine = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bRegexExtended = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bRegexFindLongest = ui8Tmp ? TRUE : FALSE;
			if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
			_oOptions.bRegexNegateSingleLine = ui8Tmp ? TRUE : FALSE;

			if ( !_psBinary->ReadUi32( _oOptions.uiRegexFlavor ) ) { return false; }
			if ( !_psBinary->ReadUi32( _oOptions.bsByteswap ) ) { return false; }

			if ( !_psBinary->ReadStringU16( _oOptions.wsFromText ) ) { return false; }
			if ( !_psBinary->ReadStringU16( _oOptions.wsToText ) ) { return false; }

			uint32_t ui32Tmp;
			if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
			for ( size_t I = 0; I < ui32Tmp; ++I ) {
				CSecureWString wsTmp;
				if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
				_oOptions.vFromHistory.push_back( wsTmp );
			}
			if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
			for ( size_t I = 0; I < ui32Tmp; ++I ) {
				CSecureWString wsTmp;
				if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
				_oOptions.vToHistory.push_back( wsTmp );
			}
			
		}
		return true;
	}

	// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
	bool CMemHack::SaveEditSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary, const MX_OPTIONS &_oOptions ) const {
		if ( _peJson ) {
			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_D9701309_EditDescrHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditDescriptionHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditDescriptionHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_5D257711_EditCurValHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditCurValHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditCurValHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_EAA4CEA0_EditArrayLenHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditArrayLengthHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditArrayLengthHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_E812A96B_EditArrayStrideHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditArrayStrideHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditArrayStrideHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_606FA739_EditLockedLeftHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditLockedLeftHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditLockedLeftHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_356C0745_EditLockedRightHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditLockedRightHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEditLockedRightHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_5B6DE347_AddDescHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vAddValDescriptionHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vAddValDescriptionHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}
			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_008F947E_AddAddressHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vAddValAddrHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vAddValAddrHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_4943A68F_MoveAddrFrom, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vMoveAddrSourceHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vMoveAddrSourceHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}
			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_F0F861F1_MoveAddrTo, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vMoveAddrTargetHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vMoveAddrTargetHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}
			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_18B46177_MoveAddrBy, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vMoveAddrByHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vMoveAddrByHistory[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}


			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_2C1B6B5E_ColorHistory, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEditColorHistory.size(); ++I ) {
					{
						peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
						lson::CJson::CreateNumberElement( std::to_string( I ), _oOptions.vEditColorHistory[I], (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
					}
				}
			}

			MX_JSON_NUMBER( _DEC_S_80D7DCF3_EmuDisasm, _oOptions.ui32EmuDisasm, _peJson );
			_peJson->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
			lson::CJson::CreateArrayElement( _DEC_S_48F6084C_EmuDisasmSystems, (*_peJson->vObjectMembers[_peJson->vObjectMembers.size()-1]) );
			{
				lson::CJson::LSON_ELEMENT * peArray = _peJson->vObjectMembers[_peJson->vObjectMembers.size()-1].get();
				for ( size_t I = 0; I < _oOptions.vEmuDisasmSystems.size(); ++I ) {
					peArray->vObjectMembers.push_back( std::make_unique<lson::CJson::LSON_ELEMENT>() );
					lson::CJson::CreateStringElement( std::to_string( I ), ee::CExpEval::ToJsonString( ee::CExpEval::ToUtf8( _oOptions.vEmuDisasmSystems[I] ) ), (*peArray->vObjectMembers[peArray->vObjectMembers.size()-1]) );
				}
			}
		}
		else {
			if ( !_psBinary->WriteUi32( _oOptions.vEditDescriptionHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditDescriptionHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditDescriptionHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vEditCurValHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditCurValHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditCurValHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vEditArrayLengthHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditArrayLengthHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditArrayLengthHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vEditArrayStrideHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditArrayStrideHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditArrayStrideHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vEditLockedLeftHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditLockedLeftHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditLockedLeftHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vEditLockedRightHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditLockedRightHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEditLockedRightHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vAddValDescriptionHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vAddValDescriptionHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vAddValDescriptionHistory[I] ) ) { return false; }
			}
			if ( !_psBinary->WriteUi32( _oOptions.vAddValAddrHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vAddValAddrHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vAddValAddrHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.vMoveAddrSourceHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vMoveAddrSourceHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vMoveAddrSourceHistory[I] ) ) { return false; }
			}
			if ( !_psBinary->WriteUi32( _oOptions.vMoveAddrTargetHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vMoveAddrTargetHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vMoveAddrTargetHistory[I] ) ) { return false; }
			}
			if ( !_psBinary->WriteUi32( _oOptions.vMoveAddrByHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vMoveAddrByHistory.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vMoveAddrByHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi8( _oOptions.vEditColorHistory.size() ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEditColorHistory.size(); ++I ) {
				if ( !_psBinary->WriteUi32( _oOptions.vEditColorHistory[I] ) ) { return false; }
			}

			if ( !_psBinary->WriteUi32( _oOptions.ui32EmuDisasm ) ) { return false; }
			if ( !_psBinary->WriteUi32( uint32_t( _oOptions.vEmuDisasmSystems.size() ) ) ) { return false; }
			for ( size_t I = 0; I < _oOptions.vEmuDisasmSystems.size(); ++I ) {
				if ( !_psBinary->WriteStringU16( _oOptions.vEmuDisasmSystems[I] ) ) { return false; }
			}
		}
		return true;
	}

	// Loads edit settings from either a JSON object or a byte buffer.
	bool CMemHack::LoadEditSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjJson, lson::CJsonContainer * _pjcContainer, CStream * _psBinary, MX_OPTIONS &_oOptions, uint32_t _ui32Version ) {
		if ( nullptr == _pjJson && _psBinary == nullptr ) { return false; }
		try {
			if ( _pjJson ) {
				const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;
				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_D9701309_EditDescrHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditDescriptionHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_5D257711_EditCurValHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditCurValHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_EAA4CEA0_EditArrayLenHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditArrayLengthHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_E812A96B_EditArrayStrideHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditArrayStrideHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_606FA739_EditLockedLeftHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditLockedLeftHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_356C0745_EditLockedRightHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEditLockedRightHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}

				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_5B6DE347_AddDescHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vAddValDescriptionHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}
				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_008F947E_AddAddressHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vAddValAddrHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}


				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_4943A68F_MoveAddrFrom );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vMoveAddrSourceHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}
				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_F0F861F1_MoveAddrTo );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vMoveAddrTargetHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}
				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_18B46177_MoveAddrBy );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vMoveAddrByHistory.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}


				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_2C1B6B5E_ColorHistory );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
							_oOptions.vEditColorHistory.push_back( COLORREF( std::round( jvArrayVal.u.dDecimal ) ) );
						}
					}
				}

				MX_JSON_GET_NUMBER( _DEC_S_80D7DCF3_EmuDisasm, _oOptions.ui32EmuDisasm, uint32_t, pjvVal, _pjJson );
				if ( _oOptions.ui32EmuDisasm > MX_ED_DONT_OPEN ) { _oOptions.ui32EmuDisasm = MX_ED_ASK; }
				pjvVal = _pjcContainer->GetMemberByName( (*_pjJson), _DEC_S_48F6084C_EmuDisasmSystems );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					for ( size_t I = 0; I < pjvVal->vArray.size() && I < 4096; ++I ) {
						const lson::CJsonContainer::LSON_JSON_VALUE & jvArrayVal = _pjcContainer->GetValue( pjvVal->vArray[I] );
						if ( jvArrayVal.vtType == lson::CJsonContainer::LSON_VT_STRING ) {
							CSecureString ssTmp;
							CUtilities::ResolveAllEscapes( _pjcContainer->GetString( jvArrayVal.u.stString ), ssTmp, true );
							_oOptions.vEmuDisasmSystems.push_back( ee::CExpEval::ToUtf16( ssTmp ) );
						}
					}
				}
			}
			else {
				uint32_t ui32Tmp;
				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditDescriptionHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditCurValHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditArrayLengthHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditArrayStrideHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditLockedLeftHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vEditLockedRightHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vAddValDescriptionHistory.push_back( wsTmp );
				}
				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vAddValAddrHistory.push_back( wsTmp );
				}

				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vMoveAddrSourceHistory.push_back( wsTmp );
				}
				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vMoveAddrTargetHistory.push_back( wsTmp );
				}
				if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
				for ( size_t I = 0; I < ui32Tmp; ++I ) {
					CSecureWString wsTmp;
					if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
					_oOptions.vMoveAddrByHistory.push_back( wsTmp );
				}

				if ( _ui32Version >= 4 ) {
					uint8_t ui8Tmp;
					if ( !_psBinary->ReadUi8( ui8Tmp ) ) { return false; }
					for ( size_t I = 0; I < ui8Tmp; ++I ) {
						if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
						_oOptions.vEditColorHistory.push_back( ui32Tmp );
					}
				}
				if ( _ui32Version >= 5 ) {
					if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
					_oOptions.ui32EmuDisasm = ui32Tmp <= MX_ED_DONT_OPEN ? ui32Tmp : uint32_t( MX_ED_ASK );
					if ( !_psBinary->ReadUi32( ui32Tmp ) ) { return false; }
					for ( size_t I = 0; I < ui32Tmp && I < 4096; ++I ) {
						CSecureWString wsTmp;
						if ( !_psBinary->ReadStringU16( wsTmp ) ) { return false; }
						_oOptions.vEmuDisasmSystems.push_back( wsTmp );
					}
				}
			}
		}
		catch ( ... ) { return false; }
		return true;
	}

}	// namespace mx
