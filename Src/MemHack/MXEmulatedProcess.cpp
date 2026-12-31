#include "MXEmulatedProcess.h"

#include "../Emulator/MhsXEmulatorApi.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		/**
		 * Formats a number as hexadecimal with at least a given number of digits.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the digits.
		 **/
		std::wstring													HexDigits( uint64_t _ui64Value, uint32_t _ui32Digits ) {
			std::wstring wsRet;
			do {
				const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
				wsRet.insert( wsRet.begin(), wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) ) );
				_ui64Value >>= 4;
			} while ( _ui64Value );
			while ( wsRet.size() < _ui32Digits ) { wsRet.insert( wsRet.begin(), L'0' ); }
			return wsRet;
		}

		/**
		 * Gets the number of hexadecimal digits needed for a value (at least 4).
		 *
		 * \param _ui64Value The value.
		 * \return Returns the number of digits.
		 **/
		uint32_t														DigitsFor( uint64_t _ui64Value ) {
			uint32_t ui32Digits = 1;
			while ( _ui64Value >>= 4 ) { ++ui32Digits; }
			return std::max( ui32Digits, 4U );
		}

		/**
		 * Gets the end of a range, saturating at UINT64_MAX.
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64Size The size of the range.
		 * \return Returns the end of the range.
		 **/
		uint64_t														RangeEnd( uint64_t _ui64Start, uint64_t _ui64Size ) {
			return (UINT64_MAX - _ui64Start < _ui64Size) ? UINT64_MAX : (_ui64Start + _ui64Size);
		}

	}	// namespace

	CEmulatedProcess::CEmulatedProcess() :
		m_upSearchSpace( std::make_unique<CEmulatedSearchSpace>( this ) ) {
	}
	CEmulatedProcess::~CEmulatedProcess() {
		LSW_ENT_CRIT( m_csCrit );
		DropEmulation();
	}

	// == Functions.
	/**
	 * Opens a process.  If emulation mode was on when the previous process was detached, it is turned back on when the new process is
	 *	an emulator.
	 *
	 * \param _dwId The ID of the process.
	 * \param _opmMode How the process is opened.
	 * \param _dwFlags The flags used with MX_OPM_FIXED.
	 * \return Returns true if the process was opened.
	 **/
	bool CEmulatedProcess::OpenProc( DWORD _dwId, MX_OPEN_PROC_MODE _opmMode, DWORD _dwFlags ) {
		LSW_ENT_CRIT( m_csCrit );
		const bool bWant = m_bWantEmulated;
		if ( !CProcess::OpenProc( _dwId, _opmMode, _dwFlags ) ) { return false; }
		m_bWantEmulated = bWant;
		m_ui64OpenTick = ::GetTickCount64();
		if ( m_bWantEmulated && IsEmulator() ) {
			SetEmulated( true, nullptr );
			m_bWantEmulated = true;
		}
		return true;
	}

	/**
	 * Detaches from the process and from its emulator.
	 **/
	void CEmulatedProcess::Detach() {
		LSW_ENT_CRIT( m_csCrit );
		DropEmulation();
		m_dwEmulatorCheckId = DWINVALID;
		m_bEmulatorCheck = false;
		CProcess::Detach();
	}

	/**
	 * Reads memory.  The entire area must be readable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer Receives the bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
	 * \return Returns true if every byte was read.
	 **/
	bool CEmulatedProcess::ReadProcessMemory( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const {
		if ( !IsEmulated() ) { return CProcess::ReadProcessMemory( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesRead ); }
		return ReadSegments( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesRead, false );
	}

	/**
	 * Writes memory.  The entire area must be writable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer The bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
	 * \return Returns true if every byte was written.
	 **/
	bool CEmulatedProcess::WriteProcessMemory( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten ) {
		if ( !IsEmulated() ) { return CProcess::WriteProcessMemory( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesWritten ); }
		return WriteSegments( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesWritten, false );
	}

	/**
	 * Reads memory of the address space or of SearchSpace().
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer Receives the bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
	 * \param _bSearch True to read SearchSpace().
	 * \return Returns true if every byte was read.
	 **/
	bool CEmulatedProcess::ReadSegments( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead, bool _bSearch ) const {
		if ( _lpNumberOfBytesRead ) { (*_lpNumberOfBytesRead) = 0; }
		if ( !_nSize ) { return true; }
		if ( !_lpBuffer ) { return false; }
		try {
			std::vector<MX_SEGMENT> vSegs;
			std::shared_ptr<CEmulatorSession> spSession = SegmentsIn( _ui64BaseAddress, _nSize, vSegs, _bSearch );
			if ( !spSession ) { return false; }
			uint8_t * pui8Dst = static_cast<uint8_t *>(_lpBuffer);
			uint64_t ui64Cur = _ui64BaseAddress;
			const uint64_t ui64End = RangeEnd( _ui64BaseAddress, _nSize );
			if ( ui64End - _ui64BaseAddress != _nSize ) { return false; }
			for ( const auto & sSeg : vSegs ) {
				if ( ui64Cur >= ui64End ) { break; }
				if ( sSeg.ui64Offset > ui64Cur ) { break; }
				const uint64_t ui64SegEnd = sSeg.ui64Offset + sSeg.ui64Size;
				if ( ui64SegEnd <= ui64Cur ) { continue; }
				const uint64_t ui64To = std::min( ui64SegEnd, ui64End );
				bool bTransport = false;
				const uint64_t ui64Want = ui64To - ui64Cur;
				const uint64_t ui64Read = spSession->ReadMemory( sSeg.ui32Region, sSeg.ui64First + (ui64Cur - sSeg.ui64Offset), pui8Dst + (ui64Cur - _ui64BaseAddress), ui64Want, bTransport );
				ui64Cur += std::min( ui64Read, ui64Want );
				if ( ui64Read < ui64Want || bTransport ) { break; }
			}
			if ( _lpNumberOfBytesRead ) { (*_lpNumberOfBytesRead) = SIZE_T( ui64Cur - _ui64BaseAddress ); }
			return ui64Cur == ui64End;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Writes memory of the address space or of SearchSpace().
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer The bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
	 * \param _bSearch True to write SearchSpace().
	 * \return Returns true if every byte was written.
	 **/
	bool CEmulatedProcess::WriteSegments( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten, bool _bSearch ) {
		if ( _lpNumberOfBytesWritten ) { (*_lpNumberOfBytesWritten) = 0; }
		if ( !_nSize ) { return true; }
		if ( !_lpBuffer ) { return false; }
		try {
			std::vector<MX_SEGMENT> vSegs;
			std::shared_ptr<CEmulatorSession> spSession = SegmentsIn( _ui64BaseAddress, _nSize, vSegs, _bSearch );
			if ( !spSession || !spSession->CanWrite() ) { return false; }
			{
				LSW_ENT_CRIT( m_csCrit );
				m_bCacheValid = false;
			}
			const uint8_t * pui8Src = static_cast<const uint8_t *>(_lpBuffer);
			uint64_t ui64Cur = _ui64BaseAddress;
			const uint64_t ui64End = RangeEnd( _ui64BaseAddress, _nSize );
			if ( ui64End - _ui64BaseAddress != _nSize ) { return false; }
			for ( const auto & sSeg : vSegs ) {
				if ( ui64Cur >= ui64End ) { break; }
				if ( sSeg.ui64Offset > ui64Cur || sSeg.bReadOnly ) { break; }
				const uint64_t ui64SegEnd = sSeg.ui64Offset + sSeg.ui64Size;
				if ( ui64SegEnd <= ui64Cur ) { continue; }
				const uint64_t ui64To = std::min( ui64SegEnd, ui64End );
				bool bTransport = false;
				const uint64_t ui64Want = ui64To - ui64Cur;
				const uint64_t ui64Written = spSession->WriteMemory( sSeg.ui32Region, sSeg.ui64First + (ui64Cur - sSeg.ui64Offset), pui8Src + (ui64Cur - _ui64BaseAddress), ui64Want, bTransport );
				ui64Cur += std::min( ui64Written, ui64Want );
				if ( ui64Written < ui64Want || bTransport ) { break; }
			}
			{
				LSW_ENT_CRIT( m_csCrit );
				m_bCacheValid = false;
			}
			if ( _lpNumberOfBytesWritten ) { (*_lpNumberOfBytesWritten) = SIZE_T( ui64Cur - _ui64BaseAddress ); }
			return ui64Cur == ui64End;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Changes the protection of pages.  Emulated memory has no protection to change, so in emulation mode nothing is changed.
	 *
	 * \param _ui64Address The address.
	 * \param _dwSize The number of bytes.
	 * \param _flNewProtect The new protection.
	 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
	 * \return Returns true in emulation mode if the address is mapped.
	 **/
	bool CEmulatedProcess::VirtualProtectEx( uint64_t _ui64Address, SIZE_T _dwSize, DWORD _flNewProtect, PDWORD _lpflOldProtect ) {
		if ( !IsEmulated() ) { return CProcess::VirtualProtectEx( _ui64Address, _dwSize, _flNewProtect, _lpflOldProtect ); }
		LSW_ENT_CRIT( m_csCrit );
		const size_t sSeg = FindSegment( _ui64Address );
		if ( sSeg == SIZE_MAX ) { return false; }
		if ( _lpflOldProtect ) { (*_lpflOldProtect) = SegmentProtect( m_vSegments[sSeg] ); }
		return true;
	}

	/**
	 * Makes a range readable.  In emulation mode nothing is changed.
	 *
	 * \param _ui64Address The address.
	 * \param _dwSize The number of bytes.
	 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
	 * \return Returns true in emulation mode if the address is mapped.
	 **/
	bool CEmulatedProcess::SetReadable( uint64_t _ui64Address, SIZE_T _dwSize, PDWORD _lpflOldProtect ) {
		if ( !IsEmulated() ) { return CProcess::SetReadable( _ui64Address, _dwSize, _lpflOldProtect ); }
		return VirtualProtectEx( _ui64Address, _dwSize, PAGE_READONLY, _lpflOldProtect );
	}

	/**
	 * Makes a range writable.  In emulation mode nothing is changed and nothing needs to be restored.
	 *
	 * \param _ui64Address The address.
	 * \param _stSize The number of bytes.
	 * \param _vOldProtects Receives the protections to restore (none in emulation mode).
	 * \return Returns true in emulation mode if the address is mapped.
	 **/
	bool CEmulatedProcess::SetWriteableRanges( uint64_t _ui64Address, SIZE_T _stSize, std::vector<MX_PROT_RANGE> &_vOldProtects ) {
		if ( !IsEmulated() ) { return CProcess::SetWriteableRanges( _ui64Address, _stSize, _vOldProtects ); }
		_vOldProtects.clear();
		LSW_ENT_CRIT( m_csCrit );
		return FindSegment( _ui64Address ) != SIZE_MAX;
	}

	/**
	 * Describes the memory at an address.  In emulation mode, each mapped region is reported as committed private memory (read-only
	 *	if the emulator describes it so) and the space between regions as free.
	 *
	 * \param _ui64Address The address.
	 * \param _lpBuffer Receives the description.
	 * \return Returns false if the address is beyond the address space.
	 **/
	bool CEmulatedProcess::VirtualQueryEx( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const {
		if ( !IsEmulated() ) { return CProcess::VirtualQueryEx( _ui64Address, _lpBuffer ); }
		return QuerySegments( _ui64Address, _lpBuffer, false );
	}

	/**
	 * Describes the memory at an address of the address space or of SearchSpace().
	 *
	 * \param _ui64Address The address.
	 * \param _lpBuffer Receives the description.
	 * \param _bSearch True to describe SearchSpace().
	 * \return Returns false if the address is beyond the space.
	 **/
	bool CEmulatedProcess::QuerySegments( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer, bool _bSearch ) const {
		if ( !_lpBuffer ) { return false; }
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		const std::vector<MX_SEGMENT> & vSegments = _bSearch ? m_vSearchSegments : m_vSegments;
		const uint64_t ui64Size = _bSearch ? m_ui64SearchSize : m_ui64Size;
		if ( _ui64Address >= ui64Size ) { return false; }
		std::memset( _lpBuffer, 0, sizeof( (*_lpBuffer) ) );
		auto aIt = std::upper_bound( vSegments.begin(), vSegments.end(), _ui64Address, []( uint64_t _ui64V, const MX_SEGMENT &_sSeg ) { return _ui64V < _sSeg.ui64Offset; } );
		if ( aIt != vSegments.begin() ) {
			const MX_SEGMENT & sSeg = (*(aIt - 1));
			if ( _ui64Address - sSeg.ui64Offset < sSeg.ui64Size ) {
				(*_lpBuffer).BaseAddress = sSeg.ui64Offset;
				(*_lpBuffer).AllocationBase = sSeg.ui64Offset;
				(*_lpBuffer).RegionSize = sSeg.ui64Size;
				(*_lpBuffer).State = MEM_COMMIT;
				(*_lpBuffer).Protect = SegmentProtect( sSeg );
				(*_lpBuffer).AllocationProtect = (*_lpBuffer).Protect;
				(*_lpBuffer).Type = MEM_PRIVATE;
				return true;
			}
		}
		const uint64_t ui64Base = (aIt == vSegments.begin()) ? 0 : ((aIt - 1)->ui64Offset + (aIt - 1)->ui64Size);
		const uint64_t ui64Next = (aIt == vSegments.end()) ? ui64Size : aIt->ui64Offset;
		if ( ui64Next <= _ui64Address ) { return false; }
		(*_lpBuffer).BaseAddress = ui64Base;
		(*_lpBuffer).RegionSize = ui64Next - ui64Base;
		(*_lpBuffer).State = MEM_FREE;
		(*_lpBuffer).Protect = PAGE_NOACCESS;
		return true;
	}

	/**
	 * Pauses the process.  In emulation mode the process is not paused, because the emulator must answer calls.
	 *
	 * \return Returns STATUS_SUCCESS if the process was paused.
	 **/
	LONG CEmulatedProcess::SuspendProcess() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( IsEmulated() ) { return STATUS_ABANDONED; }
		const LONG lRet = CProcess::SuspendProcess();
		if ( lRet == STATUS_SUCCESS ) { ++m_i32Suspends; }
		return lRet;
	}

	/**
	 * Resumes the process.  A process paused before emulation mode was turned on is always resumed.
	 *
	 * \return Returns STATUS_SUCCESS if the process was resumed.
	 **/
	LONG CEmulatedProcess::ResumeProcess() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( m_i32Suspends > 0 ) {
			--m_i32Suspends;
			return CProcess::ResumeProcess();
		}
		if ( IsEmulated() ) { return STATUS_ABANDONED; }
		return CProcess::ResumeProcess();
	}

	/**
	 * Determines whether the process exports the MHS X emulator interface (ReadEmulatedMemory() at least).
	 *
	 * \return Returns true if the process is an emulator.
	 **/
	bool CEmulatedProcess::IsEmulator() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( m_spSession ) { return true; }
		if ( !ProcIsOpened() ) { return false; }
		const DWORD dwId = ProcId();
		const uint64_t ui64Now = ::GetTickCount64();
		if ( dwId != m_dwEmulatorCheckId || (!m_bEmulatorCheck && ui64Now - m_ui64EmulatorCheckTick >= MX_L_RECHECK_MS) ) {
			m_bEmulatorCheck = CEmulatorSession::ProcessIsEmulator( dwId );
			m_dwEmulatorCheckId = dwId;
			m_ui64EmulatorCheckTick = ui64Now;
		}
		return m_bEmulatorCheck;
	}

	/**
	 * Determines whether reads, writes, and queries go to the emulated memory.
	 *
	 * \return Returns true in emulation mode.
	 **/
	bool CEmulatedProcess::IsEmulated() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_bEmulated;
	}

	/**
	 * Switches between the process's own memory and its emulated memory.
	 *
	 * \param _bEmulated True for the emulated memory.
	 * \param _pswsError Receives the reason on failure, if not nullptr.
	 * \return Returns true if the process now uses the requested memory.
	 **/
	bool CEmulatedProcess::SetEmulated( bool _bEmulated, CSecureWString * _pswsError ) {
		LSW_ENT_CRIT( m_csCrit );
		if ( !_bEmulated ) {
			DropEmulation();
			m_bWantEmulated = false;
			return true;
		}
		if ( m_bEmulated ) { return true; }
		if ( !ProcIsOpened() ) {
			if ( _pswsError ) { (*_pswsError) = _DEC_WS_6079DD97_No_process_is_open_; }
			return false;
		}
		if ( m_i32Suspends > 0 ) {
			if ( _pswsError ) { (*_pswsError) = _DEC_WS_F465B834_The_process_is_paused___Emulated_memory_can_be_used_once_it_is_resumed_; }
			return false;
		}
		try {
			std::shared_ptr<CEmulatorSession> spSession = std::make_shared<CEmulatorSession>();
			CSecureWString swsError;
			if ( !spSession->Attach( ProcId(), swsError ) ) {
				if ( _pswsError ) { (*_pswsError) = swsError; }
				return false;
			}
			m_spSession = spSession;
			m_bEmulated = true;
			m_bWantEmulated = true;
			m_dwEmulatorCheckId = ProcId();
			m_bEmulatorCheck = true;
			const std::vector<CEmulatorSession::MX_REGION> vRegions = m_spSession->Regions();
			if ( m_i32Region != MX_ALL_REGIONS && (uint32_t( m_i32Region ) >= vRegions.size() || !vRegions[size_t( m_i32Region )].Viewable()) ) {
				m_i32Region = MX_ALL_REGIONS;
			}
			BuildLayout();
			ClearModuleCache();
			return true;
		}
		catch ( ... ) {
			DropEmulation();
			if ( _pswsError ) { (*_pswsError) = _DEC_WS_F39F91A5_Out_of_memory_; }
			return false;
		}
	}

	/**
	 * Gets the state of the attachment to the emulator.
	 *
	 * \return Returns MX_ES_NONE outside of emulation mode.
	 **/
	CProcess::MX_EMULATOR_STATE CEmulatedProcess::EmulatorState() const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return MX_ES_NONE; }
		switch ( spSession->State() ) {
			case CEmulatorSession::MX_ST_READY : { return MX_ES_READY; }
			case CEmulatorSession::MX_ST_NOT_RESPONDING : { return MX_ES_NOT_RESPONDING; }
			case CEmulatorSession::MX_ST_EXITED : { return MX_ES_EXITED; }
			case CEmulatorSession::MX_ST_FAILED : {}
			case CEmulatorSession::MX_ST_DETACHED : {}
			default : { return MX_ES_FAILED; }
		}
	}

	/**
	 * Gets a counter that changes whenever the layout of the address space changes.
	 *
	 * \return Returns the layout counter.
	 **/
	uint64_t CEmulatedProcess::EmulatorLayout() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_ui64Layout;
	}

	/**
	 * Checks whether the emulator's regions changed and updates the layout if so.
	 *
	 * \param _bForce If true, everything is discovered again and applied immediately.
	 * \return Returns true if the layout changed.
	 **/
	bool CEmulatedProcess::RefreshEmulator( bool _bForce ) {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		spSession->Refresh( _bForce );
		LSW_ENT_CRIT( m_csCrit );
		if ( m_spSession != spSession ) { return true; }
		return SyncLayout();
	}

	/**
	 * Gets the active region, or MX_ALL_REGIONS.
	 *
	 * \return Returns the active region.
	 **/
	int32_t CEmulatedProcess::ActiveRegion() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_i32Region;
	}

	/**
	 * Selects the active region, or MX_ALL_REGIONS for every region one after the other.
	 *
	 * \param _i32Region The region or MX_ALL_REGIONS.
	 * \return Returns true if the region can be shown and is now active.
	 **/
	bool CEmulatedProcess::SetActiveRegion( int32_t _i32Region ) {
		LSW_ENT_CRIT( m_csCrit );
		if ( _i32Region < MX_ALL_REGIONS ) { return false; }
		if ( _i32Region != MX_ALL_REGIONS ) {
			CEmulatorSession::MX_REGION rRegion;
			if ( !RegionAt( uint32_t( _i32Region ), rRegion ) || !rRegion.Viewable() ) { return false; }
		}
		if ( m_i32Region == _i32Region ) { return true; }
		m_i32Region = _i32Region;
		BuildLayout();
		ClearModuleCache();
		return true;
	}

	/**
	 * Gets every region of the emulator.
	 *
	 * \return Returns the regions, or none outside of emulation mode.
	 **/
	std::vector<CEmulatorSession::MX_REGION> CEmulatedProcess::EmulatedRegions() const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return std::vector<CEmulatorSession::MX_REGION>(); }
		try {
			return spSession->Regions();
		}
		catch ( ... ) { return std::vector<CEmulatorSession::MX_REGION>(); }
	}

	/**
	 * Gets the guest processors of the emulator.
	 *
	 * \return Returns the processors, or an empty vector outside of emulation mode.
	 **/
	std::vector<CEmulatorSession::MX_PROCESSOR> CEmulatedProcess::EmulatedProcessors() const {
		std::vector<CEmulatorSession::MX_PROCESSOR> vRet;
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return vRet; }
		spSession->Processors( vRet );
		return vRet;
	}

	/**
	 * Reads a register of a guest processor by name.
	 *
	 * \param _ui32Processor The processor.
	 * \param _pcName The NUL-terminated name of the register.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the emulator supplied the register.
	 **/
	bool CEmulatedProcess::ReadEmulatedRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) const {
		_ui64Value = 0;
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		return spSession->ReadRegister( _ui32Processor, _pcName, _ui64Value );
	}

	/**
	 * Asks the emulator which instruction a guest processor is executing.  PC is reported as it is on the current cycle, which can be
	 *	in the middle of an instruction; this gives the address of the instruction.
	 *
	 * \param _ui32Processor The processor.
	 * \param _iInstruction Receives the description.
	 * \return Returns true if the emulator described the instruction.
	 **/
	bool CEmulatedProcess::QueryEmulatedInstruction( uint32_t _ui32Processor, CEmulatorSession::MX_INSTRUCTION &_iInstruction ) const {
		_iInstruction = CEmulatorSession::MX_INSTRUCTION();
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		return spSession->QueryInstruction( _ui32Processor, _iInstruction );
	}

	/**
	 * Describes the span of an emulated region containing an address: what is mapped there and the storage behind it
	 *	(QueryEmulatedMemory()).
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The address.
	 * \param _sSpan Receives the span.
	 * \return Returns true if the emulator described the span.
	 **/
	bool CEmulatedProcess::QueryEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, CEmulatorSession::MX_SPAN &_sSpan ) const {
		_sSpan = CEmulatorSession::MX_SPAN();
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		return spSession->QueryMemory( _ui32Region, _ui64Address, _sSpan );
	}

	/**
	 * Gets the counter that changes whenever the emulator's mappings change (GetEmulatedMemoryMapGeneration()).
	 *
	 * \param _ui64Generation Receives the counter.
	 * \return Returns true if the emulator supplied the counter.
	 **/
	bool CEmulatedProcess::EmulatedMapGeneration( uint64_t &_ui64Generation ) const {
		_ui64Generation = 0;
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		return spSession->MapGeneration( _ui64Generation );
	}

	/**
	 * Sets the range of a region whose range the emulator does not supply.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64First The first address.
	 * \param _ui64Last The last address (inclusive).
	 * \return Returns true if the range was set.
	 **/
	bool CEmulatedProcess::SetEmulatedRegionRange( uint32_t _ui32Region, uint64_t _ui64First, uint64_t _ui64Last ) {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession || !spSession->SetUserRange( _ui32Region, _ui64First, _ui64Last ) ) { return false; }
		LSW_ENT_CRIT( m_csCrit );
		SyncLayout();
		return true;
	}

	/**
	 * Determines whether emulated memory can be written (WriteEmulatedMemory() is exported).
	 *
	 * \return Returns true if writes can be attempted.
	 **/
	bool CEmulatedProcess::CanWriteEmulatedMemory() const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		return spSession && spSession->CanWrite();
	}

	/**
	 * Determines whether a call into the emulator failed during the last ReadWithAvailability().
	 *
	 * \return Returns true if a call failed.
	 **/
	bool CEmulatedProcess::EmulatorReadFailed() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_bEmulated && m_bLastReadFailed;
	}

	/**
	 * Gets the number of the emulator's regions.
	 *
	 * \return Returns the number of regions.
	 **/
	uint32_t CEmulatedProcess::TotalMemoryRegions() const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return CProcess::TotalMemoryRegions(); }
		try {
			return uint32_t( spSession->Regions().size() );
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Gets the inclusive bounds of a region.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64First Receives the first address.
	 * \param _ui64Last Receives the last address.
	 * \return Returns true if the bounds are known.
	 **/
	bool CEmulatedProcess::GetEmulatedMemoryRange( uint32_t _ui32Region, uint64_t &_ui64First, uint64_t &_ui64Last ) const {
		CEmulatorSession::MX_REGION rRegion;
		if ( !RegionAt( _ui32Region, rRegion ) || !rRegion.bHasRange ) { return false; }
		_ui64First = rRegion.ui64First;
		_ui64Last = rRegion.ui64Last;
		return true;
	}

	/**
	 * Gets the name of a region.
	 *
	 * \param _ui32Region The region.
	 * \return Returns the name.
	 **/
	CSecureWString CEmulatedProcess::GetEmulatedMemoryRegionName( uint32_t _ui32Region ) const {
		CEmulatorSession::MX_REGION rRegion;
		if ( !RegionAt( _ui32Region, rRegion ) ) { return CSecureWString(); }
		return rRegion.swsName;
	}

	/**
	 * Gets the capabilities of a region.
	 *
	 * \param _ui32Region The region.
	 * \return Returns MHSX_EMU_MEMORY_FLAGS values, or 0 if unknown.
	 **/
	uint32_t CEmulatedProcess::GetEmulatedMemoryRegionFlags( uint32_t _ui32Region ) const {
		CEmulatorSession::MX_REGION rRegion;
		if ( !RegionAt( _ui32Region, rRegion ) ) { return 0; }
		return rRegion.ui32Flags;
	}

	/**
	 * Gets the bits in one native address unit of a region.
	 *
	 * \param _ui32Region The region.
	 * \return Returns the bits per address unit.
	 **/
	uint32_t CEmulatedProcess::GetEmulatedMemoryAddressUnitBits( uint32_t _ui32Region ) const {
		CEmulatorSession::MX_REGION rRegion;
		if ( !RegionAt( _ui32Region, rRegion ) ) { return CProcess::GetEmulatedMemoryAddressUnitBits( _ui32Region ); }
		return rRegion.ui32UnitBits;
	}

	/**
	 * Reads emulated memory.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _ui64Total The number of bytes.
	 * \param _pvDst Receives the bytes.
	 * \return Returns the number of bytes read from the start.
	 **/
	uint64_t CEmulatedProcess::ReadEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t _ui64Total, void * _pvDst ) const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession || !_pvDst ) { return 0; }
		bool bTransport = false;
		return std::min( spSession->ReadMemory( _ui32Region, _ui64Address, static_cast<uint8_t *>(_pvDst), _ui64Total, bTransport ), _ui64Total );
	}

	/**
	 * Writes emulated memory.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _ui64Total The number of bytes.
	 * \param _pvSrc The bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	uint64_t CEmulatedProcess::WriteEmulatedMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t _ui64Total, const void * _pvSrc ) {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession || !_pvSrc || !spSession->CanWrite() ) { return 0; }
		{
			LSW_ENT_CRIT( m_csCrit );
			m_bCacheValid = false;
		}
		bool bTransport = false;
		const uint64_t ui64Ret = std::min( spSession->WriteMemory( _ui32Region, _ui64Address, static_cast<const uint8_t *>(_pvSrc), _ui64Total, bTransport ), _ui64Total );
		LSW_ENT_CRIT( m_csCrit );
		m_bCacheValid = false;
		return ui64Ret;
	}

	/**
	 * Gets the size of the address space.
	 *
	 * \return Returns the end of the last mapped region in emulation mode.
	 **/
	uint64_t CEmulatedProcess::AddressSpaceSize() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return CProcess::AddressSpaceSize(); }
		return m_ui64Size;
	}

	/**
	 * Gets the address viewers start at.
	 *
	 * \return Returns the start of the first mapped region in emulation mode.
	 **/
	uint64_t CEmulatedProcess::DefaultAddress() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return CProcess::DefaultAddress(); }
		return m_vSegments.size() ? m_vSegments[0].ui64Offset : 0;
	}

	/**
	 * Reads bytes for display, noting which bytes could be read.  Bytes that cannot be read are 0xFF.  In emulation mode, reading continues
	 *	past bytes the emulator does not supply, within limits of time and calls.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives _sSize bytes.
	 * \param _sSize The number of bytes.
	 * \param _pui8Avail If not nullptr, receives _sSize values: 1 for each byte that was read and 0 for each that was not.
	 * \return Returns false if a call into the emulator failed.
	 **/
	bool CEmulatedProcess::ReadWithAvailability( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize, uint8_t * _pui8Avail ) const {
		if ( !IsEmulated() ) { return CProcess::ReadWithAvailability( _ui64Address, _pui8Dst, _sSize, _pui8Avail ); }
		if ( !_sSize ) { return true; }
		if ( !_pui8Dst ) { return false; }
		try {
			const uint64_t ui64Now = ::GetTickCount64();
			uint64_t ui64Layout = 0;
			{
				LSW_ENT_CRIT( m_csCrit );
				ui64Layout = m_ui64Layout;
				if ( m_bCacheValid && m_ui64CacheAddr == _ui64Address && m_vCacheData.size() == _sSize && m_ui64CacheLayout == ui64Layout && ui64Now - m_ui64CacheTick < MX_L_CACHE_MS ) {
					std::memcpy( _pui8Dst, m_vCacheData.data(), _sSize );
					if ( _pui8Avail ) { std::memcpy( _pui8Avail, m_vCacheAvail.data(), _sSize ); }
					return true;
				}
			}
			std::vector<uint8_t> vAvail( _sSize, 0 );
			std::memset( _pui8Dst, 0xFF, _sSize );
			std::vector<MX_SEGMENT> vSegs;
			std::shared_ptr<CEmulatorSession> spSession = SegmentsIn( _ui64Address, _sSize, vSegs );
			bool bFailed = false;
			uint32_t ui32Probes = MX_L_MAX_PROBES;
			const uint64_t ui64Deadline = ui64Now + MX_L_PROBE_MS;
			const uint64_t ui64End = RangeEnd( _ui64Address, _sSize );
			for ( const auto & sSeg : vSegs ) {
				if ( !spSession ) { break; }
				const uint64_t ui64From = std::max( sSeg.ui64Offset, _ui64Address );
				const uint64_t ui64To = std::min( sSeg.ui64Offset + sSeg.ui64Size, ui64End );
				if ( ui64To <= ui64From ) { continue; }
				const size_t sDstOff = size_t( ui64From - _ui64Address );
				if ( !ReadRegion( (*spSession), sSeg.ui32Region, sSeg.ui64First + (ui64From - sSeg.ui64Offset), _pui8Dst + sDstOff, vAvail.data() + sDstOff, ui64To - ui64From, ui32Probes, ui64Deadline ) ) {
					bFailed = true;
					break;
				}
			}
			for ( size_t I = 0; I < _sSize; ++I ) {
				if ( !vAvail[I] ) { _pui8Dst[I] = 0xFF; }
			}
			if ( _pui8Avail ) { std::memcpy( _pui8Avail, vAvail.data(), _sSize ); }
			LSW_ENT_CRIT( m_csCrit );
			m_bLastReadFailed = bFailed;
			m_bCacheValid = false;
			if ( !bFailed && m_ui64Layout == ui64Layout ) {
				m_vCacheData.assign( _pui8Dst, _pui8Dst + _sSize );
				m_vCacheAvail.swap( vAvail );
				m_ui64CacheAddr = _ui64Address;
				m_ui64CacheLayout = ui64Layout;
				m_ui64CacheTick = ui64Now;
				m_bCacheValid = true;
			}
			return !bFailed;
		}
		catch ( ... ) {
			LSW_ENT_CRIT( m_csCrit );
			m_bCacheValid = false;
			std::memset( _pui8Dst, 0xFF, _sSize );
			if ( _pui8Avail ) { std::memset( _pui8Avail, 0, _sSize ); }
			return true;
		}
	}

	/**
	 * Finds the region and region address of an address of the address space.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Region Receives the region.
	 * \param _ui64RegionAddress Receives the address in the region.
	 * \return Returns true if the address is mapped.
	 **/
	bool CEmulatedProcess::LocateAddress( uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64RegionAddress ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		const size_t sSeg = FindSegment( _ui64Address );
		if ( sSeg == SIZE_MAX ) { return false; }
		_ui32Region = m_vSegments[sSeg].ui32Region;
		_ui64RegionAddress = m_vSegments[sSeg].ui64First + (_ui64Address - m_vSegments[sSeg].ui64Offset);
		return true;
	}

	/**
	 * Gets the address in the address space of an address of a region.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64RegionAddress The address in the region.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the address is mapped.
	 **/
	bool CEmulatedProcess::AddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		for ( const auto & sSeg : m_vSegments ) {
			if ( sSeg.ui32Region != _ui32Region || _ui64RegionAddress < sSeg.ui64First || _ui64RegionAddress - sSeg.ui64First >= sSeg.ui64Size ) { continue; }
			_ui64Address = sSeg.ui64Offset + (_ui64RegionAddress - sSeg.ui64First);
			return true;
		}
		return false;
	}

	/**
	 * Describes an address of the address space.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the region's name and the address, such as CPU Bus:$8000, or an empty string outside of emulation mode.
	 **/
	CSecureWString CEmulatedProcess::DescribeAddress( uint64_t _ui64Address ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return CSecureWString(); }
		try {
			const size_t sSeg = FindSegment( _ui64Address );
			if ( sSeg == SIZE_MAX ) { return _DEC_WS_F7696282__between_regions_; }
			const MX_SEGMENT & sThis = m_vSegments[sSeg];
			CSecureWString swsRet = sThis.swsName;
			swsRet += _DEC_WS_58732857___;
			swsRet += HexDigits( sThis.ui64First + (_ui64Address - sThis.ui64Offset), DigitsFor( sThis.ui64First + (sThis.ui64Size - 1) ) );
			return swsRet;
		}
		catch ( ... ) { return CSecureWString(); }
	}

	/**
	 * Gets the address shown for an address of the address space when every region is active.
	 *
	 * \param _ui64Address The address.
	 * \param _ui64Shown Receives the address in its region.
	 * \return Returns true if every region is active.
	 **/
	bool CEmulatedProcess::DisplayAddress( uint64_t _ui64Address, uint64_t &_ui64Shown ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || m_i32Region != MX_ALL_REGIONS ) { return false; }
		if ( m_vSegments.empty() ) {
			_ui64Shown = _ui64Address;
			return true;
		}
		auto aIt = std::upper_bound( m_vSegments.begin(), m_vSegments.end(), _ui64Address, []( uint64_t _ui64V, const MX_SEGMENT &_sSeg ) { return _ui64V < _sSeg.ui64Offset; } );
		if ( aIt == m_vSegments.begin() ) {
			_ui64Shown = _ui64Address;
			return true;
		}
		--aIt;
		_ui64Shown = aIt->ui64First + (_ui64Address - aIt->ui64Offset);
		return true;
	}

	/**
	 * Gets the largest address DisplayAddress() can return.
	 *
	 * \param _ui64Max Receives the largest address.
	 * \return Returns true if every region is active and at least one is mapped.
	 **/
	bool CEmulatedProcess::DisplayAddressLimit( uint64_t &_ui64Max ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || m_i32Region != MX_ALL_REGIONS || m_vSegments.empty() ) { return false; }
		_ui64Max = 0;
		for ( const auto & sSeg : m_vSegments ) {
			_ui64Max = std::max( _ui64Max, sSeg.ui64First + (sSeg.ui64Size - 1) );
		}
		return true;
	}

	/**
	 * Gets the addresses at which regions start when every region is active.
	 *
	 * \param _ui64Start The start of the range.
	 * \param _ui64End The end of the range.
	 * \param _vStarts Receives the addresses in [_ui64Start, _ui64End) at which a region (other than the first) starts.
	 * \return Returns true if every region is active.
	 **/
	bool CEmulatedProcess::SegmentStarts( uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint64_t> &_vStarts ) const {
		_vStarts.clear();
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || m_i32Region != MX_ALL_REGIONS ) { return false; }
		try {
			for ( size_t I = 1; I < m_vSegments.size(); ++I ) {
				if ( m_vSegments[I].ui64Offset >= _ui64Start && m_vSegments[I].ui64Offset < _ui64End ) { _vStarts.push_back( m_vSegments[I].ui64Offset ); }
			}
		}
		catch ( ... ) { _vStarts.clear(); }
		return true;
	}

	/**
	 * Gets the address space searches use: in emulation mode, every region the emulator shows, one after the other in region order,
	 *	whichever region is active.
	 *
	 * \return Returns the search space in emulation mode, otherwise this object.
	 **/
	CProcess * CEmulatedProcess::SearchSpace() {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || !m_upSearchSpace ) { return this; }
		return m_upSearchSpace.get();
	}

	/**
	 * Gets the address space searches use (see SearchSpace()).
	 *
	 * \return Returns the search space in emulation mode, otherwise this object.
	 **/
	const CProcess * CEmulatedProcess::SearchSpace() const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || !m_upSearchSpace ) { return this; }
		return m_upSearchSpace.get();
	}

	/**
	 * Gets a value that changes whenever the layout of SearchSpace() changes.
	 *
	 * \return Returns a nonzero value in emulation mode, otherwise 0.
	 **/
	uint64_t CEmulatedProcess::SearchSpaceKey() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_bEmulated ? m_ui64SearchKey : 0;
	}

	/**
	 * Finds the region that holds an address of SearchSpace().
	 *
	 * \param _ui64Address The address in SearchSpace().
	 * \param _ssSegment Receives the region's place in SearchSpace().
	 * \return Returns true if the address is in a region.
	 **/
	bool CEmulatedProcess::SearchSpaceSegment( uint64_t _ui64Address, MX_SPACE_SEGMENT &_ssSegment ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		const size_t sSeg = FindSegment( _ui64Address, true );
		if ( sSeg == SIZE_MAX ) { return false; }
		const MX_SEGMENT & sThis = m_vSearchSegments[sSeg];
		_ssSegment.ui32Region = sThis.ui32Region;
		_ssSegment.ui64Offset = sThis.ui64Offset;
		_ssSegment.ui64Size = sThis.ui64Size;
		_ssSegment.ui64First = sThis.ui64First;
		return true;
	}

	/**
	 * Gets the address in SearchSpace() of an address of a region.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64RegionAddress The address in the region.
	 * \param _ui64Address Receives the address in SearchSpace().
	 * \return Returns true if the region is in SearchSpace() and holds the address.
	 **/
	bool CEmulatedProcess::SearchSpaceAddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		for ( const auto & sSeg : m_vSearchSegments ) {
			if ( sSeg.ui32Region != _ui32Region ) { continue; }
			if ( _ui64RegionAddress < sSeg.ui64First || _ui64RegionAddress - sSeg.ui64First >= sSeg.ui64Size ) { return false; }
			_ui64Address = sSeg.ui64Offset + (_ui64RegionAddress - sSeg.ui64First);
			return true;
		}
		return false;
	}

	/**
	 * Gets the parts of SearchSpace() a new search covers: the addresses from _ui64From up to (not including) _ui64To of the active
	 *	region, or of every region when every region is active.
	 *
	 * \param _ui64From The first region address.
	 * \param _ui64To The region address after the last.
	 * \param _vRanges Receives the ranges of SearchSpace(), in order.
	 * \return Returns true in emulation mode.
	 **/
	bool CEmulatedProcess::SearchSpaceRanges( uint64_t _ui64From, uint64_t _ui64To, std::vector<MX_ADDRESS_RANGE> &_vRanges ) const {
		_vRanges.clear();
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) { return false; }
		try {
			for ( const auto & sSeg : m_vSearchSegments ) {
				if ( m_i32Region != MX_ALL_REGIONS && sSeg.ui32Region != uint32_t( m_i32Region ) ) { continue; }
				const uint64_t ui64SegEnd = RangeEnd( sSeg.ui64First, sSeg.ui64Size );
				const uint64_t ui64Lo = std::max( _ui64From, sSeg.ui64First );
				const uint64_t ui64Hi = std::min( _ui64To, ui64SegEnd );
				if ( ui64Hi <= ui64Lo ) { continue; }
				MX_ADDRESS_RANGE arRange;
				arRange.ui64Start = sSeg.ui64Offset + (ui64Lo - sSeg.ui64First);
				arRange.ui64Size = ui64Hi - ui64Lo;
				_vRanges.push_back( arRange );
			}
		}
		catch ( ... ) {
			_vRanges.clear();
			return false;
		}
		return true;
	}

	/**
	 * Gets the default range of a new search.  In emulation mode this is from the lowest first address to just past the highest last
	 *	address of the active region, or of every region when every region is active.
	 *
	 * \param _ui64From Receives the first address.
	 * \param _ui64To Receives the address after the last.
	 **/
	void CEmulatedProcess::DefaultSearchRange( uint64_t &_ui64From, uint64_t &_ui64To ) const {
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated ) {
			CProcess::DefaultSearchRange( _ui64From, _ui64To );
			return;
		}
		_ui64From = UINT64_MAX;
		_ui64To = 0;
		for ( const auto & sSeg : m_vSearchSegments ) {
			if ( m_i32Region != MX_ALL_REGIONS && sSeg.ui32Region != uint32_t( m_i32Region ) ) { continue; }
			_ui64From = std::min( _ui64From, sSeg.ui64First );
			_ui64To = std::max( _ui64To, RangeEnd( sSeg.ui64First, sSeg.ui64Size ) );
		}
		if ( _ui64From > _ui64To ) {
			_ui64From = 0;
			_ui64To = 0;
		}
	}

	/**
	 * Reads memory of SearchSpace().  The entire area must be readable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer Receives the bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
	 * \return Returns true if every byte was read.
	 **/
	bool CEmulatedProcess::ReadSearchSpace( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const {
		return ReadSegments( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesRead, true );
	}

	/**
	 * Writes memory of SearchSpace().  The entire area must be writable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer The bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
	 * \return Returns true if every byte was written.
	 **/
	bool CEmulatedProcess::WriteSearchSpace( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten ) {
		return WriteSegments( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesWritten, true );
	}

	/**
	 * Describes the memory at an address of SearchSpace().
	 *
	 * \param _ui64Address The address.
	 * \param _lpBuffer Receives the description.
	 * \return Returns false if the address is beyond SearchSpace() or outside of emulation mode.
	 **/
	bool CEmulatedProcess::QuerySearchSpace( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const {
		return QuerySegments( _ui64Address, _lpBuffer, true );
	}

	/**
	 * Determines whether emulation mode should be turned back on but has not been yet: emulation mode was on when the previous process
	 *	closed, and the process opened since (within MX_L_RETRY_MS) has not yet been found to be an emulator.  A process that was just
	 *	started may not show its exports until it has finished loading.
	 *
	 * \return Returns true if RetryEmulation() should be called again.
	 **/
	bool CEmulatedProcess::EmulationPending() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_bWantEmulated && !m_bEmulated && ProcIsOpened() && ::GetTickCount64() - m_ui64OpenTick < MX_L_RETRY_MS;
	}

	/**
	 * Tries again to turn emulation mode back on (see EmulationPending()).
	 *
	 * \return Returns true if emulation mode was turned on.
	 **/
	bool CEmulatedProcess::RetryEmulation() {
		LSW_ENT_CRIT( m_csCrit );
		if ( !EmulationPending() || !IsEmulator() ) { return false; }
		return SetEmulated( true, nullptr );
	}

	/**
	 * Gets the mapped regions.
	 *
	 * \return Returns a copy of the segments, in order.
	 **/
	std::vector<CEmulatedProcess::MX_SEGMENT> CEmulatedProcess::Segments() const {
		LSW_ENT_CRIT( m_csCrit );
		try {
			return m_vSegments;
		}
		catch ( ... ) { return std::vector<MX_SEGMENT>(); }
	}

	/**
	 * Gets the attachment to the emulator.
	 *
	 * \return Returns the session, or nullptr outside of emulation mode.
	 **/
	std::shared_ptr<CEmulatorSession> CEmulatedProcess::Session() const {
		LSW_ENT_CRIT( m_csCrit );
		return m_spSession;
	}

	/**
	 * Builds the layout from the session's regions.  Call with m_csCrit held.
	 **/
	void CEmulatedProcess::BuildLayout() {
		m_vSegments.clear();
		m_ui64Size = 0;
		m_vSearchSegments.clear();
		m_ui64SearchSize = 0;
		m_ui64SearchKey = 0;
		m_bCacheValid = false;
		++m_ui64Layout;
		if ( !m_spSession ) {
			m_ui64SessionLayout = UINT64_MAX;
			return;
		}
		m_ui64SessionLayout = m_spSession->Layout();
		try {
			const std::vector<CEmulatorSession::MX_REGION> vRegions = m_spSession->Regions();
			if ( m_i32Region != MX_ALL_REGIONS && (uint32_t( m_i32Region ) >= vRegions.size() || !vRegions[size_t( m_i32Region )].Viewable()) ) {
				m_i32Region = MX_ALL_REGIONS;
			}
			uint64_t ui64Key = 0xCBF29CE484222325ULL;
			auto Hash = [&ui64Key]( uint64_t _ui64Value ) {
				for ( uint32_t J = 0; J < 8; ++J ) {
					ui64Key ^= (_ui64Value >> (J * 8)) & 0xFF;
					ui64Key *= 0x00000100000001B3ULL;
				}
			};
			for ( uint32_t I = 0; I < uint32_t( vRegions.size() ); ++I ) {
				const CEmulatorSession::MX_REGION & rRegion = vRegions[I];
				if ( !rRegion.Viewable() ) { continue; }
				MX_SEGMENT sSeg;
				sSeg.ui32Region = I;
				sSeg.ui64First = rRegion.ui64First;
				sSeg.ui32Flags = rRegion.ui32Flags;
				sSeg.bReadOnly = rRegion.DescribedReadOnly();
				sSeg.swsName = rRegion.swsName;

				const uint64_t ui64Start = (m_ui64SearchSize + (MX_L_STACK_ALIGN - 1)) / MX_L_STACK_ALIGN * MX_L_STACK_ALIGN;
				const uint64_t ui64StackSize = std::min<uint64_t>( rRegion.Size(), MX_L_STACK_MAX_REGION );
				const bool bStacks = ui64Start >= m_ui64SearchSize && UINT64_MAX - ui64Start >= ui64StackSize;
				if ( bStacks ) {
					MX_SEGMENT sStacked = sSeg;
					sStacked.ui64Offset = ui64Start;
					sStacked.ui64Size = ui64StackSize;
					m_ui64SearchSize = sStacked.ui64Offset + sStacked.ui64Size;
					Hash( sStacked.ui32Region );
					Hash( sStacked.ui64Offset );
					Hash( sStacked.ui64Size );
					Hash( sStacked.ui64First );
					m_vSearchSegments.push_back( sStacked );
				}

				if ( m_i32Region == MX_ALL_REGIONS ) {
					if ( !bStacks ) { continue; }
					m_vSegments.push_back( m_vSearchSegments.back() );
					m_ui64Size = m_ui64SearchSize;
				}
				else if ( uint32_t( m_i32Region ) == I ) {
					sSeg.ui64Offset = rRegion.ui64First;
					sSeg.ui64Size = std::min<uint64_t>( rRegion.Size(), UINT64_MAX - rRegion.ui64First );
					if ( !sSeg.ui64Size ) { continue; }
					m_ui64Size = sSeg.ui64Offset + sSeg.ui64Size;
					m_vSegments.push_back( sSeg );
				}
			}
			m_ui64SearchKey = ui64Key ? ui64Key : 1;
		}
		catch ( ... ) {
			m_vSegments.clear();
			m_ui64Size = 0;
			m_vSearchSegments.clear();
			m_ui64SearchSize = 0;
			m_ui64SearchKey = 0;
		}
	}

	/**
	 * Rebuilds the layout if the session's regions changed.  Call with m_csCrit held.
	 *
	 * \return Returns true if the layout changed.
	 **/
	bool CEmulatedProcess::SyncLayout() {
		if ( !m_spSession || m_spSession->Layout() == m_ui64SessionLayout ) { return false; }
		try {
			const std::vector<MX_SEGMENT> vOld = m_vSegments;
			const uint64_t ui64OldSize = m_ui64Size;
			const uint64_t ui64OldLayout = m_ui64Layout;
			BuildLayout();
			if ( ui64OldSize == m_ui64Size && vOld.size() == m_vSegments.size() ) {
				bool bSame = true;
				for ( size_t I = 0; I < vOld.size() && bSame; ++I ) {
					bSame = vOld[I].ui32Region == m_vSegments[I].ui32Region && vOld[I].ui64Offset == m_vSegments[I].ui64Offset &&
						vOld[I].ui64Size == m_vSegments[I].ui64Size && vOld[I].ui64First == m_vSegments[I].ui64First &&
						vOld[I].ui32Flags == m_vSegments[I].ui32Flags && vOld[I].bReadOnly == m_vSegments[I].bReadOnly && vOld[I].swsName == m_vSegments[I].swsName;
				}
				if ( bSame ) {
					m_ui64Layout = ui64OldLayout;
					return false;
				}
			}
		}
		catch ( ... ) {
			BuildLayout();
		}
		ClearModuleCache();
		return true;
	}

	/**
	 * Leaves emulation mode and forgets the emulator.  Call with m_csCrit held.
	 **/
	void CEmulatedProcess::DropEmulation() {
		const bool bWas = m_bEmulated || m_spSession;
		m_spSession.reset();
		m_bEmulated = false;
		m_bLastReadFailed = false;
		m_vSegments.clear();
		m_ui64Size = 0;
		m_vSearchSegments.clear();
		m_ui64SearchSize = 0;
		m_ui64SearchKey = 0;
		m_ui64SessionLayout = UINT64_MAX;
		m_bCacheValid = false;
		if ( bWas ) {
			++m_ui64Layout;
			ClearModuleCache();
		}
	}

	/**
	 * Finds the segment that holds an address.  Call with m_csCrit held.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the segment, or SIZE_MAX if the address is not mapped.
	 **/
	size_t CEmulatedProcess::FindSegment( uint64_t _ui64Address, bool _bSearch ) const {
		const std::vector<MX_SEGMENT> & vSegments = _bSearch ? m_vSearchSegments : m_vSegments;
		auto aIt = std::upper_bound( vSegments.begin(), vSegments.end(), _ui64Address, []( uint64_t _ui64V, const MX_SEGMENT &_sSeg ) { return _ui64V < _sSeg.ui64Offset; } );
		if ( aIt == vSegments.begin() ) { return SIZE_MAX; }
		--aIt;
		if ( _ui64Address - aIt->ui64Offset >= aIt->ui64Size ) { return SIZE_MAX; }
		return size_t( aIt - vSegments.begin() );
	}

	/**
	 * Gets the segments that overlap a range, and the session.
	 *
	 * \param _ui64Address The start of the range.
	 * \param _ui64Size The size of the range.
	 * \param _vSegments Receives the segments, in order.
	 * \param _bSearch True to look in SearchSpace() instead of the address space.
	 * \return Returns the session, or nullptr outside of emulation mode.
	 **/
	std::shared_ptr<CEmulatorSession> CEmulatedProcess::SegmentsIn( uint64_t _ui64Address, uint64_t _ui64Size, std::vector<MX_SEGMENT> &_vSegments, bool _bSearch ) const {
		_vSegments.clear();
		LSW_ENT_CRIT( m_csCrit );
		if ( !m_bEmulated || !m_spSession ) { return nullptr; }
		const std::vector<MX_SEGMENT> & vSegments = _bSearch ? m_vSearchSegments : m_vSegments;
		const uint64_t ui64End = RangeEnd( _ui64Address, _ui64Size );
		auto aIt = std::upper_bound( vSegments.begin(), vSegments.end(), _ui64Address, []( uint64_t _ui64V, const MX_SEGMENT &_sSeg ) { return _ui64V < _sSeg.ui64Offset; } );
		if ( aIt != vSegments.begin() ) { --aIt; }
		for ( ; aIt != vSegments.end(); ++aIt ) {
			if ( aIt->ui64Offset >= ui64End ) { break; }
			if ( aIt->ui64Offset + aIt->ui64Size <= _ui64Address ) { continue; }
			_vSegments.push_back( (*aIt) );
		}
		return m_spSession;
	}

	/**
	 * Gets a copy of one region.
	 *
	 * \param _ui32Region The region.
	 * \param _rRegion Receives the region.
	 * \return Returns true if the region exists.
	 **/
	bool CEmulatedProcess::RegionAt( uint32_t _ui32Region, CEmulatorSession::MX_REGION &_rRegion ) const {
		std::shared_ptr<CEmulatorSession> spSession = Session();
		if ( !spSession ) { return false; }
		try {
			const std::vector<CEmulatorSession::MX_REGION> vRegions = spSession->Regions();
			if ( _ui32Region >= vRegions.size() ) { return false; }
			_rRegion = vRegions[_ui32Region];
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Reads part of one region, reading past unreadable bytes when possible.
	 *
	 * \param _spSession The session.
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _pui8Avail Receives 1 for each byte read.
	 * \param _ui64Size The number of bytes.
	 * \param _ui32Probes The reads remaining for reading past unreadable bytes.
	 * \param _ui64Deadline The GetTickCount64() time after which no more reads are made past unreadable bytes.
	 * \return Returns false if a call failed.
	 **/
	bool CEmulatedProcess::ReadRegion( CEmulatorSession &_spSession, uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint8_t * _pui8Avail, uint64_t _ui64Size, uint32_t &_ui32Probes, uint64_t _ui64Deadline ) {
		uint64_t ui64Done = 0;
		uint64_t ui64Stride = 16;
		while ( ui64Done < _ui64Size ) {
			bool bTransport = false;
			const uint64_t ui64Read = _spSession.ReadMemory( _ui32Region, _ui64Address + ui64Done, _pui8Dst + ui64Done, _ui64Size - ui64Done, bTransport );
			if ( ui64Read > _ui64Size - ui64Done ) { return false; }
			std::fill( _pui8Avail + ui64Done, _pui8Avail + ui64Done + ui64Read, uint8_t( 1 ) );
			ui64Done += ui64Read;
			if ( bTransport ) { return false; }
			if ( ui64Done >= _ui64Size ) { break; }
			if ( ui64Read ) { ui64Stride = 16; }
			if ( !_ui32Probes || ::GetTickCount64() >= _ui64Deadline ) { break; }
			--_ui32Probes;
			const uint64_t ui64Addr = _ui64Address + ui64Done;
			uint64_t ui64Skip = ui64Stride - (ui64Addr % ui64Stride);
			ui64Skip = std::min( ui64Skip, _ui64Size - ui64Done );
			ui64Done += ui64Skip;
			ui64Stride = std::min<uint64_t>( ui64Stride * 2, 0x1000 );
		}
		return true;
	}

	/**
	 * Gets the protection reported for a segment.
	 *
	 * \param _sSegment The segment.
	 * \return Returns a PAGE_* value.
	 **/
	DWORD CEmulatedProcess::SegmentProtect( const MX_SEGMENT &_sSegment ) {
		const bool bExec = (_sSegment.ui32Flags & MHSX_EMF_EXECUTE) != 0;
		if ( _sSegment.bReadOnly ) { return bExec ? PAGE_EXECUTE_READ : PAGE_READONLY; }
		return bExec ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
	}


	// == CEmulatedSearchSpace.
	CEmulatedSearchSpace::CEmulatedSearchSpace( CEmulatedProcess * _pepOwner ) :
		m_pepOwner( _pepOwner ) {
	}
	CEmulatedSearchSpace::~CEmulatedSearchSpace() {
	}

	// == Functions.
	/**
	 * Reads memory.  The entire area must be readable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer Receives the bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesRead If not nullptr, receives the number of bytes read from the start.
	 * \return Returns true if every byte was read.
	 **/
	bool CEmulatedSearchSpace::ReadProcessMemory( uint64_t _ui64BaseAddress, LPVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesRead ) const {
		if ( _lpNumberOfBytesRead ) { (*_lpNumberOfBytesRead) = 0; }
		return m_pepOwner && m_pepOwner->ReadSearchSpace( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesRead );
	}

	/**
	 * Writes memory.  The entire area must be writable or the operation fails.
	 *
	 * \param _ui64BaseAddress The address of the first byte.
	 * \param _lpBuffer The bytes.
	 * \param _nSize The number of bytes.
	 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written from the start.
	 * \return Returns true if every byte was written.
	 **/
	bool CEmulatedSearchSpace::WriteProcessMemory( uint64_t _ui64BaseAddress, LPCVOID _lpBuffer, SIZE_T _nSize, SIZE_T * _lpNumberOfBytesWritten ) {
		if ( _lpNumberOfBytesWritten ) { (*_lpNumberOfBytesWritten) = 0; }
		return m_pepOwner && m_pepOwner->WriteSearchSpace( _ui64BaseAddress, _lpBuffer, _nSize, _lpNumberOfBytesWritten );
	}

	/**
	 * Changes the protection of pages.  Emulated memory has no protection to change.
	 *
	 * \param _ui64Address The address.
	 * \param _dwSize The number of bytes.
	 * \param _flNewProtect The new protection.
	 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
	 * \return Returns true if the address is mapped.
	 **/
	bool CEmulatedSearchSpace::VirtualProtectEx( uint64_t _ui64Address, SIZE_T /*_dwSize*/, DWORD /*_flNewProtect*/, PDWORD _lpflOldProtect ) {
		MEMORY_BASIC_INFORMATION64 mbiInfo;
		if ( !VirtualQueryEx( _ui64Address, &mbiInfo ) || mbiInfo.State != MEM_COMMIT ) { return false; }
		if ( _lpflOldProtect ) { (*_lpflOldProtect) = mbiInfo.Protect; }
		return true;
	}

	/**
	 * Makes a range readable.  Nothing is changed.
	 *
	 * \param _ui64Address The address.
	 * \param _dwSize The number of bytes.
	 * \param _lpflOldProtect If not nullptr, receives the protection reported by VirtualQueryEx().
	 * \return Returns true if the address is mapped.
	 **/
	bool CEmulatedSearchSpace::SetReadable( uint64_t _ui64Address, SIZE_T _dwSize, PDWORD _lpflOldProtect ) {
		return VirtualProtectEx( _ui64Address, _dwSize, PAGE_READONLY, _lpflOldProtect );
	}

	/**
	 * Makes a range writable.  Nothing is changed and nothing needs to be restored.
	 *
	 * \param _ui64Address The address.
	 * \param _stSize The number of bytes.
	 * \param _vOldProtects Receives the protections to restore (none).
	 * \return Returns true if the address is mapped.
	 **/
	bool CEmulatedSearchSpace::SetWriteableRanges( uint64_t _ui64Address, SIZE_T _stSize, std::vector<MX_PROT_RANGE> &_vOldProtects ) {
		_vOldProtects.clear();
		return VirtualProtectEx( _ui64Address, _stSize, PAGE_READWRITE, nullptr );
	}

	/**
	 * Describes the memory at an address.  Each region is reported as committed private memory and the space between regions as free.
	 *
	 * \param _ui64Address The address.
	 * \param _lpBuffer Receives the description.
	 * \return Returns false if the address is beyond the address space.
	 **/
	bool CEmulatedSearchSpace::VirtualQueryEx( uint64_t _ui64Address, PMEMORY_BASIC_INFORMATION64 _lpBuffer ) const {
		return m_pepOwner && m_pepOwner->QuerySearchSpace( _ui64Address, _lpBuffer );
	}

	/**
	 * Determines whether the emulator process is running under WOW64.
	 *
	 * \return Returns the answer of the owner.
	 **/
	bool CEmulatedSearchSpace::IsWow64Process() const {
		return m_pepOwner && m_pepOwner->IsWow64Process();
	}

	/**
	 * Determines whether the emulator process uses a 32-bit address space.
	 *
	 * \return Returns the answer of the owner.
	 **/
	bool CEmulatedSearchSpace::Is32Bit() const {
		return m_pepOwner && m_pepOwner->Is32Bit();
	}

	/**
	 * Determines whether this is emulated memory.
	 *
	 * \return Returns true while the owner is in emulation mode.
	 **/
	bool CEmulatedSearchSpace::IsEmulated() const {
		return m_pepOwner && m_pepOwner->IsEmulated();
	}

	/**
	 * Gets the size of the address space.
	 *
	 * \return Returns the end of the last region.
	 **/
	uint64_t CEmulatedSearchSpace::AddressSpaceSize() const {
		uint64_t ui64Size = 0;
		MEMORY_BASIC_INFORMATION64 mbiInfo;
		uint64_t ui64Addr = 0;
		while ( VirtualQueryEx( ui64Addr, &mbiInfo ) && mbiInfo.RegionSize ) {
			ui64Size = mbiInfo.BaseAddress + mbiInfo.RegionSize;
			if ( ui64Size <= ui64Addr ) { break; }
			ui64Addr = ui64Size;
		}
		return ui64Size;
	}

	/**
	 * Gets a value that changes whenever the layout of the address space changes.
	 *
	 * \return Returns the owner's SearchSpaceKey().
	 **/
	uint64_t CEmulatedSearchSpace::SearchSpaceKey() const {
		return m_pepOwner ? m_pepOwner->SearchSpaceKey() : 0;
	}

	/**
	 * Finds the region that holds an address.
	 *
	 * \param _ui64Address The address.
	 * \param _ssSegment Receives the region's place in the address space.
	 * \return Returns true if the address is in a region.
	 **/
	bool CEmulatedSearchSpace::SearchSpaceSegment( uint64_t _ui64Address, MX_SPACE_SEGMENT &_ssSegment ) const {
		return m_pepOwner && m_pepOwner->SearchSpaceSegment( _ui64Address, _ssSegment );
	}

	/**
	 * Gets the address of an address of a region.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64RegionAddress The address in the region.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the region holds the address.
	 **/
	bool CEmulatedSearchSpace::SearchSpaceAddressOf( uint32_t _ui32Region, uint64_t _ui64RegionAddress, uint64_t &_ui64Address ) const {
		return m_pepOwner && m_pepOwner->SearchSpaceAddressOf( _ui32Region, _ui64RegionAddress, _ui64Address );
	}

}	// namespace mx
