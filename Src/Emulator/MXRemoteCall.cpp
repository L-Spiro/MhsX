#include "MXRemoteCall.h"

#include "../Strings/MXStringDecoder.h"
#include "../System/MXSystem.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/**
		 * The x64 stub.  The thread parameter (RCX) points to the parameter block:  +0x00 the function, +0x08 through +0x20 the four
		 *	arguments, +0x28 the return value.  The stack is aligned to 16 bytes at the call, with 32 bytes of shadow space.
		 **/
		const uint8_t													g_ui8StubX64[] = {
			0x53,
			0x48, 0x83, 0xEC, 0x20,
			0x48, 0x89, 0xCB,
			0x48, 0x8B, 0x4B, 0x08,
			0x48, 0x8B, 0x53, 0x10,
			0x4C, 0x8B, 0x43, 0x18,
			0x4C, 0x8B, 0x4B, 0x20,
			0xFF, 0x13,
			0x48, 0x89, 0x43, 0x28,
			0x31, 0xC0,
			0x48, 0x83, 0xC4, 0x20,
			0x5B,
			0xC3,
		};

		/**
		 * The x86 stub.  The thread parameter ([ESP+4], __stdcall) points to the parameter block:  +0x00 the function, +0x04 the number
		 *	of argument dwords, +0x08 and +0x0C the return value (EAX, EDX), +0x10 the argument dwords in order.  The dwords are pushed
		 *	last to first, the function is called (__cdecl), and the stack is restored from EBP.
		 **/
		const uint8_t													g_ui8StubX86[] = {
			0x55,
			0x89, 0xE5,
			0x53,
			0x56,
			0x8B, 0x5D, 0x08,
			0x8B, 0x4B, 0x04,
			0x8D, 0x73, 0x10,
			0x85, 0xC9,
			0x74, 0x07,
			0xFF, 0x74, 0x8E, 0xFC,
			0x49,
			0xEB, 0xF5,
			0xFF, 0x13,
			0x89, 0x43, 0x08,
			0x89, 0x53, 0x0C,
			0x31, 0xC0,
			0x8D, 0x65, 0xF8,
			0x5E,
			0x5B,
			0x5D,
			0xC2, 0x04, 0x00,
		};

		/** The value written over the return slot before a call, so that a stub that never ran is not mistaken for a result. */
		constexpr uint64_t												MX_RET_SENTINEL = 0xCDCDCDCDCDCDCDCDULL;

	}	// namespace

	CRemoteCall::~CRemoteCall() {
		Close();
	}

	// == Functions.
	/**
	 * Opens a process and prepares the stub and the remote memory.
	 *
	 * \param _dwPid The ID of the process.
	 * \param _swsError Receives the reason on failure.
	 * \return Returns true if calls can be made.
	 **/
	bool CRemoteCall::Open( DWORD _dwPid, CSecureWString &_swsError ) {
		Close();
		HANDLE hProc = CSystem::OpenProcess( PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE |
			PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, _dwPid );
		if ( !lsw::LSW_HANDLE::Valid( hProc ) ) {
			_swsError = _DEC_WS_212A99E2_The_process_could_not_be_opened_with_the_access_needed_to_call_its_functions__creating_threads_and_reading_and_writing_its_memory____Running_MHS_X_as_an_administrator_may_help_;
			return false;
		}
		m_hProcess.hHandle = hProc;
		m_dwPid = _dwPid;

		BOOL bTargetWow = FALSE;
		if ( !CSystem::IsWow64Process( hProc, &bTargetWow ) ) { bTargetWow = FALSE; }
		if constexpr ( sizeof( void * ) == 8 ) {
			m_bTarget32 = bTargetWow != FALSE;
		}
		else {
			if ( CSystem::IsWow64Process() && !bTargetWow ) {
				_swsError = _DEC_WS_5606BD01_The_process_is_64_bit___Use_the_64_bit_build_of_MHS_X_to_use_it_as_an_emulator_;
				Close();
				return false;
			}
			m_bTarget32 = true;
		}

		size_t sStub = 0;
		const uint8_t * pui8Stub = m_bTarget32 ? StubX86( sStub ) : StubX64( sStub );
		LPVOID pvCode = CSystem::VirtualAllocEx( hProc, NULL, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE );
		LPVOID pvData = CSystem::VirtualAllocEx( hProc, NULL, MX_PARAM_SIZE + MX_SCRATCH_SIZE + MX_TRANSFER_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE );
		m_ui64Code = MX_PTR2UINT( pvCode );
		m_ui64Data = MX_PTR2UINT( pvData );
		if ( !pvCode || !pvData ) {
			_swsError = _DEC_WS_8ABF222F_Memory_could_not_be_allocated_in_the_process_;
			Close();
			return false;
		}
		DWORD dwOld = 0;
		if ( !Write( m_ui64Code, pui8Stub, sStub ) ||
			!CSystem::VirtualProtectEx( hProc, pvCode, 0x1000, PAGE_EXECUTE_READ, &dwOld ) ) {
			_swsError = _DEC_WS_60713F28_The_calling_code_could_not_be_prepared_in_the_process__it_may_not_allow_code_to_be_added__;
			Close();
			return false;
		}
		return true;
	}

	/**
	 * Releases the remote memory (unless a call might still be using it) and closes the process.
	 **/
	void CRemoteCall::Close() {
		if ( m_hPending.Valid() ) {
			if ( ::WaitForSingleObject( m_hPending.hHandle, 250 ) == WAIT_OBJECT_0 ) { m_hPending.Reset(); }
			else { m_bAbandoned = true; }
		}
		FreeRemote();
		m_hPending.Reset();
		m_hProcess.Reset();
		m_dwPid = 0;
		m_bAbandoned = false;
	}

	/**
	 * Determines whether the target process has exited.
	 *
	 * \return Returns true if the target has exited (or is not open).
	 **/
	bool CRemoteCall::Exited() const {
		if ( !m_hProcess.Valid() ) { return true; }
		return ::WaitForSingleObject( m_hProcess.hHandle, 0 ) == WAIT_OBJECT_0;
	}

	/**
	 * Determines whether a call that timed out is still running.
	 *
	 * \return Returns true if a timed-out call has not finished.
	 **/
	bool CRemoteCall::Busy() {
		if ( !m_hPending.Valid() ) { return false; }
		if ( ::WaitForSingleObject( m_hPending.hHandle, 0 ) == WAIT_OBJECT_0 ) {
			m_hPending.Reset();
			return false;
		}
		return true;
	}

	/**
	 * Calls a function in the target.
	 *
	 * \param _ui64Func The address of the function in the target.
	 * \param _paArgs The arguments.
	 * \param _sArgs The number of arguments (at most 4).
	 * \param _ui64Ret Receives the return value (RAX on x64, EDX:EAX on x86).  Narrow it according to the function's return type.
	 * \param _dwTimeout The longest time to wait, in milliseconds.
	 * \return Returns the result of the call.
	 **/
	CRemoteCall::MX_STATUS CRemoteCall::Call( uint64_t _ui64Func, const MX_ARG * _paArgs, size_t _sArgs, uint64_t &_ui64Ret, DWORD _dwTimeout ) {
		_ui64Ret = 0;
		if ( !IsOpen() || !_ui64Func || _sArgs > 4 || (_sArgs && !_paArgs) ) { return MX_S_FAILED; }
		if ( Busy() ) { return MX_S_BUSY; }
		if ( Exited() ) { return MX_S_EXITED; }

		uint8_t ui8Block[MX_PARAM_SIZE] = {};
		size_t sRetOff = 0;
		if ( m_bTarget32 ) {
			if ( _ui64Func > 0xFFFFFFFFULL ) { return MX_S_FAILED; }
			uint32_t ui32Dwords[MX_MAX_X86_DWORDS] = {};
			uint32_t ui32Count = 0;
			for ( size_t I = 0; I < _sArgs; ++I ) {
				if ( _paArgs[I].atType == MX_AT_U64 ) {
					if ( ui32Count + 2 > MX_MAX_X86_DWORDS ) { return MX_S_FAILED; }
					ui32Dwords[ui32Count++] = uint32_t( _paArgs[I].ui64Value );
					ui32Dwords[ui32Count++] = uint32_t( _paArgs[I].ui64Value >> 32 );
				}
				else {
					if ( _paArgs[I].atType == MX_AT_PTR && _paArgs[I].ui64Value > 0xFFFFFFFFULL ) { return MX_S_FAILED; }
					if ( ui32Count + 1 > MX_MAX_X86_DWORDS ) { return MX_S_FAILED; }
					ui32Dwords[ui32Count++] = uint32_t( _paArgs[I].ui64Value );
				}
			}
			const uint32_t ui32Func = uint32_t( _ui64Func );
			std::memcpy( &ui8Block[0x00], &ui32Func, sizeof( ui32Func ) );
			std::memcpy( &ui8Block[0x04], &ui32Count, sizeof( ui32Count ) );
			std::memcpy( &ui8Block[0x08], &MX_RET_SENTINEL, sizeof( MX_RET_SENTINEL ) );
			std::memcpy( &ui8Block[0x10], ui32Dwords, sizeof( ui32Dwords ) );
			sRetOff = 0x08;
		}
		else {
			std::memcpy( &ui8Block[0x00], &_ui64Func, sizeof( _ui64Func ) );
			for ( size_t I = 0; I < _sArgs; ++I ) {
				uint64_t ui64Val = _paArgs[I].ui64Value;
				if ( _paArgs[I].atType == MX_AT_U32 ) { ui64Val &= 0xFFFFFFFFULL; }
				std::memcpy( &ui8Block[0x08+I*8], &ui64Val, sizeof( ui64Val ) );
			}
			std::memcpy( &ui8Block[0x28], &MX_RET_SENTINEL, sizeof( MX_RET_SENTINEL ) );
			sRetOff = 0x28;
		}
		if ( !Write( m_ui64Data, ui8Block, sizeof( ui8Block ) ) ) { return MX_S_FAILED; }

		DWORD dwTid = 0;
		lsw::LSW_HANDLE hThread( CSystem::CreateRemoteThread( m_hProcess.hHandle, NULL, 0,
			reinterpret_cast<LPTHREAD_START_ROUTINE>(static_cast<uintptr_t>(m_ui64Code)), reinterpret_cast<LPVOID>(static_cast<uintptr_t>(m_ui64Data)), 0, &dwTid ) );
		if ( !hThread.Valid() ) { return Exited() ? MX_S_EXITED : MX_S_FAILED; }
		const DWORD dwWait = ::WaitForSingleObject( hThread.hHandle, _dwTimeout );
		if ( dwWait != WAIT_OBJECT_0 ) {
			m_hPending.hHandle = hThread.hHandle;
			hThread.hHandle = NULL;
			return MX_S_TIMEOUT;
		}
		DWORD dwExit = 1;
		if ( !CSystem::GetExitCodeThread( hThread.hHandle, &dwExit ) || dwExit != 0 ) { return MX_S_FAILED; }
		uint64_t ui64Ret = 0;
		if ( !Read( m_ui64Data + sRetOff, &ui64Ret, sizeof( ui64Ret ) ) || ui64Ret == MX_RET_SENTINEL ) { return MX_S_FAILED; }
		_ui64Ret = ui64Ret;
		return MX_S_OK;
	}

	/**
	 * Reads memory of the target.
	 *
	 * \param _ui64Addr The address in the target.
	 * \param _pvDst The buffer that receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CRemoteCall::Read( uint64_t _ui64Addr, void * _pvDst, size_t _sSize ) const {
		if ( !m_hProcess.Valid() || !_pvDst ) { return false; }
		if ( !_sSize ) { return true; }
		SIZE_T stRead = 0;
		if ( !CSystem::ReadProcessMemory( m_hProcess.hHandle, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(_ui64Addr)), _pvDst, _sSize, &stRead ) ) { return false; }
		return stRead == _sSize;
	}

	/**
	 * Writes memory of the target.
	 *
	 * \param _ui64Addr The address in the target.
	 * \param _pvSrc The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if every byte was written.
	 **/
	bool CRemoteCall::Write( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) {
		if ( !m_hProcess.Valid() || !_pvSrc ) { return false; }
		if ( !_sSize ) { return true; }
		SIZE_T stWritten = 0;
		if ( !CSystem::WriteProcessMemory( m_hProcess.hHandle, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(_ui64Addr)), _pvSrc, _sSize, &stWritten ) ) { return false; }
		return stWritten == _sSize;
	}

	/**
	 * Gets the machine code of the x64 stub.
	 *
	 * \param _sSize Receives the size of the code.
	 * \return Returns the code.
	 **/
	const uint8_t * CRemoteCall::StubX64( size_t &_sSize ) {
		_sSize = sizeof( g_ui8StubX64 );
		return g_ui8StubX64;
	}

	/**
	 * Gets the machine code of the x86 stub.
	 *
	 * \param _sSize Receives the size of the code.
	 * \return Returns the code.
	 **/
	const uint8_t * CRemoteCall::StubX86( size_t &_sSize ) {
		_sSize = sizeof( g_ui8StubX86 );
		return g_ui8StubX86;
	}

	/**
	 * Frees the remote memory, if nothing could still be using it.
	 **/
	void CRemoteCall::FreeRemote() {
		if ( m_hProcess.Valid() && !m_bAbandoned && !Exited() ) {
			if ( m_ui64Code ) { CSystem::VirtualFreeEx( m_hProcess.hHandle, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(m_ui64Code)), 0, MEM_RELEASE ); }
			if ( m_ui64Data ) { CSystem::VirtualFreeEx( m_hProcess.hHandle, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(m_ui64Data)), 0, MEM_RELEASE ); }
		}
		m_ui64Code = 0;
		m_ui64Data = 0;
	}

}	// namespace mx
