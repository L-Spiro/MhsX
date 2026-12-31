#include "MXEmulatorSession.h"

#include "../MemHack/MXProcess.h"
#include "../Strings/MXStringDecoder.h"
#include "../System/MXSystem.h"
#include "MhsXEmulatorApi.h"

#include <algorithm>
#include <cstring>
#include <filesystem>


namespace mx {

	namespace {

		/**
		 * Reads memory of a process.
		 *
		 * \param _hProcess The process.
		 * \param _ui64Addr The address.
		 * \param _pvDst The buffer that receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool															ReadExact( HANDLE _hProcess, uint64_t _ui64Addr, void * _pvDst, size_t _sSize ) {
			if ( !_sSize ) { return true; }
			SIZE_T stRead = 0;
			if ( !CSystem::ReadProcessMemory( _hProcess, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(_ui64Addr)), _pvDst, _sSize, &stRead ) ) { return false; }
			return stRead == _sSize;
		}

		/**
		 * Determines whether an address of a process is in executable memory.
		 *
		 * \param _hProcess The process.
		 * \param _ui64Addr The address.
		 * \return Returns true if the page is committed and executable.
		 **/
		bool															IsExecutable( HANDLE _hProcess, uint64_t _ui64Addr ) {
			MEMORY_BASIC_INFORMATION mbiInfo = {};
			if ( !CSystem::VirtualQueryEx( _hProcess, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(_ui64Addr)), &mbiInfo, sizeof( mbiInfo ) ) ) { return false; }
			if ( mbiInfo.State != MEM_COMMIT || (mbiInfo.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ) { return false; }
			return (mbiInfo.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
		}

	}	// namespace

	// == CEmulatorSession::MX_REGION.
	/**
	 * Determines whether the region's metadata says it cannot be written (flags known and MHSX_EMF_WRITE missing).
	 *
	 * \return Returns true if the region is described as read-only.
	 **/
	bool CEmulatorSession::MX_REGION::DescribedReadOnly() const {
		return ui32Flags != 0 && (ui32Flags & MHSX_EMF_WRITE) == 0;
	}

	// == CEmulatorSession.
	CEmulatorSession::~CEmulatorSession() {
		Detach();
	}

	// == Functions.
	/**
	 * Determines whether a process exports ReadEmulatedMemory() from its executable.  Only reads the process's memory.
	 *
	 * \param _dwPid The ID of the process.
	 * \return Returns true if the process can be used as an emulator.
	 **/
	bool CEmulatorSession::ProcessIsEmulator( DWORD _dwPid ) {
		lsw::LSW_HANDLE hProc( CSystem::OpenProcess( PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, _dwPid ) );
		if ( !hProc.Valid() ) { return false; }
		uint64_t ui64Exports[MX_E_TOTAL] = {};
		return FindExports( hProc.hHandle, _dwPid, ui64Exports ) && ui64Exports[MX_E_READ_MEMORY] != 0;
	}

	/**
	 * Attaches to an emulator.
	 *
	 * \param _dwPid The ID of the emulator's process.
	 * \param _swsError Receives the reason on failure.
	 * \return Returns true if the emulator was attached and its regions were discovered.
	 **/
	bool CEmulatorSession::Attach( DWORD _dwPid, CSecureWString &_swsError ) {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		Detach();
		if ( !m_rcCall.Open( _dwPid, _swsError ) ) { return false; }
		if ( !FindExports( m_rcCall.Process(), _dwPid, m_ui64Exports ) ) {
			_swsError = _DEC_WS_08B232E6_The_export_table_of_the_process___s_executable_could_not_be_read_;
			Detach();
			return false;
		}
		if ( !m_ui64Exports[MX_E_READ_MEMORY] ) {
			_swsError = _DEC_WS_FF75ABEC_The_process_does_not_export_ReadEmulatedMemory____so_it_cannot_be_used_as_an_emulator___Emulators_export_the_functions_described_by_MhsXEmulatorApi_h_from_their_executables_;
			Detach();
			return false;
		}
		m_dwPid = _dwPid;
		try {
			wchar_t wcPath[MAX_PATH*4] = {};
			DWORD dwLen = DWORD( std::size( wcPath ) );
			if ( CSystem::QueryFullProcessImageNameW( m_rcCall.Process(), 0, wcPath, &dwLen ) && dwLen ) {
				m_swsProcessPath = std::wstring( wcPath, dwLen );
				m_swsProcessName = std::filesystem::path( std::wstring( wcPath, dwLen ) ).filename().wstring();
			}
		}
		catch ( ... ) {}
		m_sState = MX_ST_READY;
		std::vector<MX_REGION> vRegions;
		if ( !Discover( vRegions ) ) {
			_swsError = _DEC_WS_A6953B5F_The_emulator_did_not_respond_when_asked_for_its_memory_regions_;
			Detach();
			return false;
		}
		m_vRegions = std::move( vRegions );
		++m_ui64Layout;
		return true;
	}

	/**
	 * Detaches from the emulator.
	 **/
	void CEmulatorSession::Detach() {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		m_rcCall.Close();
		std::memset( m_ui64Exports, 0, sizeof( m_ui64Exports ) );
		m_vRegions.clear();
		m_dwPid = 0;
		m_swsProcessName.clear();
		m_swsProcessPath.clear();
		m_sState = MX_ST_DETACHED;
		++m_ui64Layout;
	}

	/**
	 * Discovers the regions again (after a game is loaded or closed, etc.).
	 *
	 * \return Returns true if the regions changed.
	 **/
	bool CEmulatorSession::Refresh( bool _bForce ) {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( m_sState == MX_ST_DETACHED ) { return false; }
		if ( m_sState == MX_ST_EXITED || m_rcCall.Exited() ) {
			m_sState = MX_ST_EXITED;
			if ( m_vRegions.size() ) {
				m_vRegions.clear();
				++m_ui64Layout;
				return true;
			}
			return false;
		}
		if ( !_bForce ) {
			bool bChanged = false;
			if ( !QuickCheck( bChanged ) ) { return false; }
			if ( !bChanged ) {
				m_bPending = false;
				m_vPending.clear();
				return false;
			}
		}
		std::vector<MX_REGION> vRegions;
		if ( !Discover( vRegions ) ) { return false; }
		KeepUserRanges( vRegions );
		if ( vRegions == m_vRegions ) {
			m_bPending = false;
			m_vPending.clear();
			return false;
		}
		if ( !_bForce && (!m_bPending || !(vRegions == m_vPending)) ) {
			m_vPending = std::move( vRegions );
			m_bPending = true;
			return false;
		}
		m_bPending = false;
		m_vPending.clear();
		m_vRegions = std::move( vRegions );
		++m_ui64Layout;
		return true;
	}

	/**
	 * Gets the regions found by the last Attach() or Refresh().
	 *
	 * \return Returns a copy of the regions.
	 **/
	std::vector<CEmulatorSession::MX_REGION> CEmulatorSession::Regions() const {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		try {
			return m_vRegions;
		}
		catch ( ... ) { return std::vector<MX_REGION>(); }
	}

	/**
	 * Sets the range of a region whose range the emulator does not supply.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64First The first address.
	 * \param _ui64Last The last address (inclusive).
	 * \return Returns true if the range was set.
	 **/
	bool CEmulatorSession::SetUserRange( uint32_t _ui32Region, uint64_t _ui64First, uint64_t _ui64Last ) {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( _ui32Region >= m_vRegions.size() || _ui64Last < _ui64First ) { return false; }
		MX_REGION & rRegion = m_vRegions[_ui32Region];
		if ( rRegion.bHasRange && !rRegion.bRangeFromUser ) { return false; }
		rRegion.bHasRange = true;
		rRegion.bRangeFromUser = true;
		rRegion.ui64First = _ui64First;
		rRegion.ui64Last = _ui64Last;
		++m_ui64Layout;
		return true;
	}

	/**
	 * Determines whether an export was found.
	 *
	 * \param _eExport The export.
	 * \return Returns true if the emulator exports the function.
	 **/
	bool CEmulatorSession::HasExport( MX_EXPORTS _eExport ) const {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		return _eExport < MX_E_TOTAL && m_ui64Exports[_eExport] != 0;
	}

	/**
	 * Asks the emulator for its guest processors.  An emulator that does not export TotalEmulatedProcessors() is taken to have one
	 *	processor of unknown type that fetches from region 0.
	 *
	 * \param _vProcessors Receives the processors.
	 * \return Returns false if a call failed.
	 **/
	bool CEmulatorSession::Processors( std::vector<MX_PROCESSOR> &_vProcessors ) {
		_vProcessors.clear();
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		try {
			uint32_t ui32Total = 1;
			uint64_t ui64Ret = 0;
			if ( m_ui64Exports[MX_E_TOTAL_PROCESSORS] ) {
				if ( !CallExport( MX_E_TOTAL_PROCESSORS, nullptr, 0, ui64Ret ) ) { return false; }
				ui32Total = std::min<uint32_t>( uint32_t( ui64Ret ), MX_MAX_PROCESSORS );
			}
			_vProcessors.resize( ui32Total );
			for ( uint32_t I = 0; I < ui32Total; ++I ) {
				MX_PROCESSOR & pProc = _vProcessors[I];
				const CRemoteCall::MX_ARG aIdx = { CRemoteCall::MX_AT_U32, I };
				if ( m_ui64Exports[MX_E_PROCESSOR_TYPE] ) {
					if ( !CallExport( MX_E_PROCESSOR_TYPE, &aIdx, 1, ui64Ret ) ) { return false; }
					if ( m_rcCall.PointerSize() == 4 ) { ui64Ret &= 0xFFFFFFFFULL; }
					ReadRemoteString( ui64Ret, pProc.swsType );
				}
				if ( m_ui64Exports[MX_E_PROCESSOR_NAME] ) {
					if ( !CallExport( MX_E_PROCESSOR_NAME, &aIdx, 1, ui64Ret ) ) { return false; }
					if ( m_rcCall.PointerSize() == 4 ) { ui64Ret &= 0xFFFFFFFFULL; }
					ReadRemoteString( ui64Ret, pProc.swsName );
				}
				if ( m_ui64Exports[MX_E_PROCESSOR_REGION] ) {
					if ( !CallExport( MX_E_PROCESSOR_REGION, &aIdx, 1, ui64Ret ) ) { return false; }
					pProc.ui32Region = (uint32_t( ui64Ret ) == MHSX_EMU_NO_REGION) ? 0 : uint32_t( ui64Ret );
				}
			}
			return true;
		}
		catch ( ... ) {
			_vProcessors.clear();
			return false;
		}
	}

	/**
	 * Reads a register of a guest processor by name.
	 *
	 * \param _ui32Processor The processor.
	 * \param _pcName The NUL-terminated name of the register (A, X, Y, SP, P, PC for a 6502).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the emulator supplied the register.
	 **/
	bool CEmulatorSession::ReadRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) {
		_ui64Value = 0;
		if ( !_pcName ) { return false; }
		size_t sLen = 0;
		while ( sLen < 64 && _pcName[sLen] ) { ++sLen; }
		if ( !sLen || sLen >= 64 ) { return false; }
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !m_ui64Exports[MX_E_READ_REGISTER] ) { return false; }
		char szName[64] = {};
		for ( size_t I = 0; I < sLen; ++I ) { szName[I] = _pcName[I]; }
		const uint64_t ui64Name = m_rcCall.Transfer();
		const uint64_t ui64Value = ui64Name + sizeof( szName );
		const uint64_t ui64Zero = 0;
		if ( !m_rcCall.Write( ui64Name, szName, sizeof( szName ) ) || !m_rcCall.Write( ui64Value, &ui64Zero, sizeof( ui64Zero ) ) ) { return false; }
		const CRemoteCall::MX_ARG aArgs[] = {
			{ CRemoteCall::MX_AT_U32, _ui32Processor },
			{ CRemoteCall::MX_AT_PTR, ui64Name },
			{ CRemoteCall::MX_AT_PTR, ui64Value },
		};
		uint64_t ui64Ret = 0;
		if ( !CallExport( MX_E_READ_REGISTER, aArgs, std::size( aArgs ), ui64Ret ) || !uint32_t( ui64Ret ) ) { return false; }
		return m_rcCall.Read( ui64Value, &_ui64Value, sizeof( _ui64Value ) );
	}

	/**
	 * Asks the emulator which instruction a guest processor is executing (QueryEmulatedInstruction()).  PC (from ReadRegister()) is
	 *	reported as it is on the current cycle, which can be in the middle of an instruction; this gives the address of the instruction.
	 *
	 * \param _ui32Processor The processor.
	 * \param _iInstruction Receives the description.
	 * \return Returns true if the emulator exports QueryEmulatedInstruction() and described the instruction.
	 **/
	bool CEmulatorSession::QueryInstruction( uint32_t _ui32Processor, MX_INSTRUCTION &_iInstruction ) {
		_iInstruction = MX_INSTRUCTION();
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !m_ui64Exports[MX_E_QUERY_INSTRUCTION] ) { return false; }
		MHSX_EMU_INSTRUCTION_STATE isState = {};
		isState.ui32StructSize = sizeof( isState );
		const uint64_t ui64State = m_rcCall.Transfer();
		if ( !m_rcCall.Write( ui64State, &isState, sizeof( isState ) ) ) { return false; }
		const CRemoteCall::MX_ARG aArgs[] = {
			{ CRemoteCall::MX_AT_U32, _ui32Processor },
			{ CRemoteCall::MX_AT_PTR, ui64State },
		};
		uint64_t ui64Ret = 0;
		if ( !CallExport( MX_E_QUERY_INSTRUCTION, aArgs, std::size( aArgs ), ui64Ret ) || !uint32_t( ui64Ret ) ) { return false; }
		if ( !m_rcCall.Read( ui64State, &isState, sizeof( isState ) ) ) { return false; }
		_iInstruction.ui64Address = isState.ui64InstructionAddress;
		_iInstruction.ui64Cycles = isState.ui64Cycles;
		_iInstruction.ui32Flags = isState.ui32Flags;
		return true;
	}

	/**
	 * Describes the span of a region containing an address (QueryEmulatedMemory()): what is mapped there and the storage behind
	 *	it.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The address.
	 * \param _sSpan Receives the span.
	 * \return Returns true if the emulator exports QueryEmulatedMemory() and described a span containing the address.
	 **/
	bool CEmulatorSession::QueryMemory( uint32_t _ui32Region, uint64_t _ui64Address, MX_SPAN &_sSpan ) {
		_sSpan = MX_SPAN();
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !m_ui64Exports[MX_E_QUERY_MEMORY] ) { return false; }
		MHSX_EMU_MEMORY_SPAN emsSpan = {};
		emsSpan.ui32StructSize = sizeof( emsSpan );
		emsSpan.ui32BackingRegion = MHSX_EMU_NO_REGION;
		const uint64_t ui64Span = m_rcCall.Transfer();
		if ( !m_rcCall.Write( ui64Span, &emsSpan, sizeof( emsSpan ) ) ) { return false; }
		const CRemoteCall::MX_ARG aArgs[] = {
			{ CRemoteCall::MX_AT_U32, _ui32Region },
			{ CRemoteCall::MX_AT_U64, _ui64Address },
			{ CRemoteCall::MX_AT_PTR, ui64Span },
		};
		uint64_t ui64Ret = 0;
		if ( !CallExport( MX_E_QUERY_MEMORY, aArgs, std::size( aArgs ), ui64Ret ) || !uint32_t( ui64Ret ) ) { return false; }
		if ( !m_rcCall.Read( ui64Span, &emsSpan, sizeof( emsSpan ) ) ) { return false; }
		if ( emsSpan.ui64FirstAddress > _ui64Address || emsSpan.ui64LastAddress < _ui64Address ) { return false; }
		_sSpan.ui64First = emsSpan.ui64FirstAddress;
		_sSpan.ui64Last = emsSpan.ui64LastAddress;
		_sSpan.ui32Flags = emsSpan.ui32Flags;
		_sSpan.ui32BackingRegion = emsSpan.ui32BackingRegion;
		_sSpan.ui64BackingAddress = emsSpan.ui64BackingAddress;
		return true;
	}

	/**
	 * Gets the counter that changes whenever mappings change (GetEmulatedMemoryMapGeneration()).
	 *
	 * \param _ui64Generation Receives the counter.
	 * \return Returns true if the emulator exports GetEmulatedMemoryMapGeneration() and the call succeeded.
	 **/
	bool CEmulatorSession::MapGeneration( uint64_t &_ui64Generation ) {
		_ui64Generation = 0;
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !m_ui64Exports[MX_E_MAP_GENERATION] ) { return false; }
		uint64_t ui64Ret = 0;
		if ( !CallExport( MX_E_MAP_GENERATION, nullptr, 0, ui64Ret ) ) { return false; }
		_ui64Generation = ui64Ret;
		return true;
	}

	/**
	 * Reads emulated memory.  Reads as much of the contiguous prefix as the emulator supplies, in chunks.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst The buffer that receives the bytes.
	 * \param _ui64Total The number of bytes to read.
	 * \param _bTransportError Receives true if a call failed (rather than the emulator supplying fewer bytes).
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	uint64_t CEmulatorSession::ReadMemory( uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint64_t _ui64Total, bool &_bTransportError ) {
		_bTransportError = false;
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !_pui8Dst || !_ui64Total || !m_ui64Exports[MX_E_READ_MEMORY] ) { return 0; }
		uint64_t ui64Done = 0;
		while ( ui64Done < _ui64Total ) {
			const uint64_t ui64Chunk = std::min<uint64_t>( _ui64Total - ui64Done, CRemoteCall::MX_TRANSFER_SIZE );
			const CRemoteCall::MX_ARG aArgs[] = {
				{ CRemoteCall::MX_AT_U32, _ui32Region },
				{ CRemoteCall::MX_AT_U64, _ui64Address + ui64Done },
				{ CRemoteCall::MX_AT_U64, ui64Chunk },
				{ CRemoteCall::MX_AT_PTR, m_rcCall.Transfer() },
			};
			uint64_t ui64Ret = 0;
			if ( !CallExport( MX_E_READ_MEMORY, aArgs, std::size( aArgs ), ui64Ret ) ) {
				_bTransportError = true;
				break;
			}
			if ( ui64Ret > ui64Chunk ) {
				_bTransportError = true;
				break;
			}
			if ( ui64Ret && !m_rcCall.Read( m_rcCall.Transfer(), _pui8Dst + ui64Done, size_t( ui64Ret ) ) ) {
				_bTransportError = true;
				break;
			}
			ui64Done += ui64Ret;
			if ( ui64Ret < ui64Chunk ) { break; }
			if ( _ui64Address + ui64Done < _ui64Address ) { break; }
		}
		return ui64Done;
	}

	/**
	 * Writes emulated memory.  Writes as much of the contiguous prefix as the emulator accepts, in chunks.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _pui8Src The bytes to write.
	 * \param _ui64Total The number of bytes to write.
	 * \param _bTransportError Receives true if a call failed (rather than the emulator accepting fewer bytes).
	 * \return Returns the number of bytes written from the start of the request.
	 **/
	uint64_t CEmulatorSession::WriteMemory( uint32_t _ui32Region, uint64_t _ui64Address, const uint8_t * _pui8Src, uint64_t _ui64Total, bool &_bTransportError ) {
		_bTransportError = false;
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( !_pui8Src || !_ui64Total || !m_ui64Exports[MX_E_WRITE_MEMORY] ) { return 0; }
		uint64_t ui64Done = 0;
		while ( ui64Done < _ui64Total ) {
			const uint64_t ui64Chunk = std::min<uint64_t>( _ui64Total - ui64Done, CRemoteCall::MX_TRANSFER_SIZE );
			if ( !m_rcCall.Write( m_rcCall.Transfer(), _pui8Src + ui64Done, size_t( ui64Chunk ) ) ) {
				_bTransportError = true;
				break;
			}
			const CRemoteCall::MX_ARG aArgs[] = {
				{ CRemoteCall::MX_AT_U32, _ui32Region },
				{ CRemoteCall::MX_AT_U64, _ui64Address + ui64Done },
				{ CRemoteCall::MX_AT_U64, ui64Chunk },
				{ CRemoteCall::MX_AT_PTR, m_rcCall.Transfer() },
			};
			uint64_t ui64Ret = 0;
			if ( !CallExport( MX_E_WRITE_MEMORY, aArgs, std::size( aArgs ), ui64Ret ) || ui64Ret > ui64Chunk ) {
				_bTransportError = true;
				break;
			}
			ui64Done += ui64Ret;
			if ( ui64Ret < ui64Chunk ) { break; }
			if ( _ui64Address + ui64Done < _ui64Address ) { break; }
		}
		return ui64Done;
	}

	/**
	 * Gets the state of the attachment.
	 *
	 * \return Returns the state.
	 **/
	CEmulatorSession::MX_STATE CEmulatorSession::State() const {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		if ( m_sState != MX_ST_DETACHED && m_rcCall.Exited() ) { return MX_ST_EXITED; }
		return m_sState;
	}

	/**
	 * Gets the number of exports found.
	 *
	 * \return Returns how many of the interface's functions the emulator exports.
	 **/
	uint32_t CEmulatorSession::ExportCount() const {
		std::lock_guard<std::recursive_mutex> lgLock( m_rmLock );
		uint32_t ui32Count = 0;
		for ( auto ui64Addr : m_ui64Exports ) {
			if ( ui64Addr ) { ++ui32Count; }
		}
		return ui32Count;
	}

	/**
	 * Gets the decrypted name of an export.
	 *
	 * \param _eExport The export.
	 * \return Returns the name.
	 **/
	CSecureString CEmulatorSession::ExportName( MX_EXPORTS _eExport ) {
		switch ( _eExport ) {
			case MX_E_READ_MEMORY : { return _DEC_S_6CB8751B_ReadEmulatedMemory; }
			case MX_E_WRITE_MEMORY : { return _DEC_S_2804C751_WriteEmulatedMemory; }
			case MX_E_TOTAL_REGIONS : { return _DEC_S_7740BF8F_TotalMemoryRegions; }
			case MX_E_MEMORY_RANGE : { return _DEC_S_7CC5259F_GetEmulatedMemoryRange; }
			case MX_E_REGION_NAME : { return _DEC_S_5C26AF95_GetEmulatedMemoryRegionName; }
			case MX_E_REGION_FLAGS : { return _DEC_S_62018695_GetEmulatedMemoryRegionFlags; }
			case MX_E_ADDRESS_UNIT_BITS : { return _DEC_S_B8680702_GetEmulatedMemoryAddressUnitBits; }
			case MX_E_QUERY_MEMORY : { return _DEC_S_93E8F138_QueryEmulatedMemory; }
			case MX_E_MAP_GENERATION : { return _DEC_S_46C9AD9B_GetEmulatedMemoryMapGeneration; }
			case MX_E_READ_BUS : { return _DEC_S_0F4B8EDB_ReadEmulatedBus; }
			case MX_E_WRITE_BUS : { return _DEC_S_913E006D_WriteEmulatedBus; }
			case MX_E_TOTAL_PROCESSORS : { return _DEC_S_693D58F2_TotalEmulatedProcessors; }
			case MX_E_PROCESSOR_TYPE : { return _DEC_S_7F0B4CE1_GetEmulatedProcessorType; }
			case MX_E_PROCESSOR_NAME : { return _DEC_S_ADF665CE_GetEmulatedProcessorName; }
			case MX_E_PROCESSOR_REGION : { return _DEC_S_E41C3517_GetEmulatedProcessorMemoryRegion; }
			case MX_E_READ_REGISTER : { return _DEC_S_5525BEEB_ReadEmulatedRegister; }
			case MX_E_WRITE_REGISTER : { return _DEC_S_7ADC8F78_WriteEmulatedRegister; }
			case MX_E_READ_REGISTER_BYTES : { return _DEC_S_2BBB8EB7_ReadEmulatedRegisterBytes; }
			case MX_E_INSTRUCTION_HOOK : { return _DEC_S_0F11719C_SetEmulatedInstructionHook; }
			case MX_E_QUERY_INSTRUCTION : { return _DEC_S_DBBA2007_QueryEmulatedInstruction; }
			default : { return CSecureString(); }
		}
	}

	/**
	 * Finds the interface's exports in a process's executable by reading its export table.
	 *
	 * \param _hProcess The process (with read and query access).
	 * \param _dwPid The ID of the process.
	 * \param _pui64Exports Receives MX_E_TOTAL addresses (0 for exports that were not found).
	 * \return Returns true if the executable's export table was read.
	 **/
	bool CEmulatorSession::FindExports( HANDLE _hProcess, DWORD _dwPid, uint64_t * _pui64Exports ) {
		if ( !_pui64Exports ) { return false; }
		std::memset( _pui64Exports, 0, sizeof( uint64_t ) * MX_E_TOTAL );
		const uint64_t ui64Base = CProcess::GetMainModuleBase_Toolhelp( _dwPid );
		if ( !ui64Base ) { return false; }
		try {
			IMAGE_DOS_HEADER idhDos = {};
			if ( !ReadExact( _hProcess, ui64Base, &idhDos, sizeof( idhDos ) ) || idhDos.e_magic != IMAGE_DOS_SIGNATURE ) { return false; }
			if ( idhDos.e_lfanew <= 0 || idhDos.e_lfanew > 0x10000000 ) { return false; }
			const uint64_t ui64Nt = ui64Base + uint32_t( idhDos.e_lfanew );
			uint8_t ui8Nt[sizeof( IMAGE_NT_HEADERS64 )] = {};
			if ( !ReadExact( _hProcess, ui64Nt, ui8Nt, sizeof( IMAGE_NT_HEADERS32 ) ) ) { return false; }
			const IMAGE_NT_HEADERS32 & inhNt32 = (*reinterpret_cast<const IMAGE_NT_HEADERS32 *>(ui8Nt));
			if ( inhNt32.Signature != IMAGE_NT_SIGNATURE ) { return false; }
			uint32_t ui32SizeOfImage = 0;
			IMAGE_DATA_DIRECTORY iddExport = {};
			if ( inhNt32.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC ) {
				if ( inhNt32.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT ) { return false; }
				ui32SizeOfImage = inhNt32.OptionalHeader.SizeOfImage;
				iddExport = inhNt32.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
			}
			else if ( inhNt32.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC ) {
				if ( !ReadExact( _hProcess, ui64Nt, ui8Nt, sizeof( IMAGE_NT_HEADERS64 ) ) ) { return false; }
				const IMAGE_NT_HEADERS64 & inhNt64 = (*reinterpret_cast<const IMAGE_NT_HEADERS64 *>(ui8Nt));
				if ( inhNt64.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT ) { return false; }
				ui32SizeOfImage = inhNt64.OptionalHeader.SizeOfImage;
				iddExport = inhNt64.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
			}
			else { return false; }
			if ( !iddExport.VirtualAddress || iddExport.Size < sizeof( IMAGE_EXPORT_DIRECTORY ) ) { return true; }
			if ( uint64_t( iddExport.VirtualAddress ) + iddExport.Size > ui32SizeOfImage ) { return false; }
			IMAGE_EXPORT_DIRECTORY iedDir = {};
			if ( !ReadExact( _hProcess, ui64Base + iddExport.VirtualAddress, &iedDir, sizeof( iedDir ) ) ) { return false; }
			const uint32_t ui32Names = std::min<uint32_t>( iedDir.NumberOfNames, 0x10000 );
			const uint32_t ui32Funcs = std::min<uint32_t>( iedDir.NumberOfFunctions, 0x10000 );
			if ( !ui32Names || !ui32Funcs ) { return true; }
			if ( uint64_t( iedDir.AddressOfNames ) + ui32Names * 4ULL > ui32SizeOfImage ||
				uint64_t( iedDir.AddressOfNameOrdinals ) + ui32Names * 2ULL > ui32SizeOfImage ||
				uint64_t( iedDir.AddressOfFunctions ) + ui32Funcs * 4ULL > ui32SizeOfImage ) { return false; }
			std::vector<uint32_t> vNames( ui32Names );
			std::vector<uint16_t> vOrdinals( ui32Names );
			std::vector<uint32_t> vFuncs( ui32Funcs );
			if ( !ReadExact( _hProcess, ui64Base + iedDir.AddressOfNames, vNames.data(), vNames.size() * sizeof( uint32_t ) ) ||
				!ReadExact( _hProcess, ui64Base + iedDir.AddressOfNameOrdinals, vOrdinals.data(), vOrdinals.size() * sizeof( uint16_t ) ) ||
				!ReadExact( _hProcess, ui64Base + iedDir.AddressOfFunctions, vFuncs.data(), vFuncs.size() * sizeof( uint32_t ) ) ) { return false; }

			std::vector<CSecureString> vWanted;
			for ( uint32_t I = 0; I < MX_E_TOTAL; ++I ) { vWanted.push_back( ExportName( MX_EXPORTS( I ) ) ); }
			constexpr size_t sMaxName = 64;
			for ( uint32_t I = 0; I < ui32Names; ++I ) {
				if ( vNames[I] >= ui32SizeOfImage ) { continue; }
				char cName[sMaxName+1] = {};
				const size_t sAvail = std::min<size_t>( sMaxName, ui32SizeOfImage - vNames[I] );
				SIZE_T stRead = 0;
				if ( !CSystem::ReadProcessMemory( _hProcess, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(ui64Base + vNames[I])), cName, sAvail, &stRead ) ) {
					if ( !ReadExact( _hProcess, ui64Base + vNames[I], cName, std::min<size_t>( sAvail, 32 ) ) ) { continue; }
				}
				const size_t sLen = ::strnlen( cName, sMaxName );
				if ( !sLen || sLen >= sMaxName ) { continue; }
				for ( uint32_t J = 0; J < MX_E_TOTAL; ++J ) {
					if ( _pui64Exports[J] || vWanted[J].size() != sLen || std::memcmp( vWanted[J].data(), cName, sLen ) != 0 ) { continue; }
					if ( vOrdinals[I] >= ui32Funcs ) { break; }
					const uint32_t ui32Rva = vFuncs[vOrdinals[I]];
					if ( !ui32Rva || ui32Rva >= ui32SizeOfImage ) { break; }
					if ( ui32Rva >= iddExport.VirtualAddress && ui32Rva < iddExport.VirtualAddress + iddExport.Size ) { break; }
					if ( !IsExecutable( _hProcess, ui64Base + ui32Rva ) ) { break; }
					_pui64Exports[J] = ui64Base + ui32Rva;
					break;
				}
			}
			return true;
		}
		catch ( ... ) {
			std::memset( _pui64Exports, 0, sizeof( uint64_t ) * MX_E_TOTAL );
			return false;
		}
	}

	/**
	 * Calls an export and updates the state.
	 *
	 * \param _eExport The export.
	 * \param _paArgs The arguments.
	 * \param _sArgs The number of arguments.
	 * \param _ui64Ret Receives the return value.
	 * \return Returns true if the function was called and returned.
	 **/
	bool CEmulatorSession::CallExport( MX_EXPORTS _eExport, const CRemoteCall::MX_ARG * _paArgs, size_t _sArgs, uint64_t &_ui64Ret ) {
		_ui64Ret = 0;
		if ( _eExport >= MX_E_TOTAL || !m_ui64Exports[_eExport] ) { return false; }
		switch ( m_rcCall.Call( m_ui64Exports[_eExport], _paArgs, _sArgs, _ui64Ret, MX_CALL_TIMEOUT ) ) {
			case CRemoteCall::MX_S_OK : {
				m_sState = MX_ST_READY;
				return true;
			}
			case CRemoteCall::MX_S_TIMEOUT : {}								MX_FALLTHROUGH
			case CRemoteCall::MX_S_BUSY : {
				m_sState = MX_ST_NOT_RESPONDING;
				return false;
			}
			case CRemoteCall::MX_S_EXITED : {
				m_sState = MX_ST_EXITED;
				return false;
			}
			default : {
				m_sState = MX_ST_FAILED;
				return false;
			}
		}
	}

	/**
	 * Reads a NUL-terminated UTF-8 string from the emulator.
	 *
	 * \param _ui64Addr The address of the string in the emulator.
	 * \param _swsRet Receives the string.
	 * \return Returns true if a valid, non-empty string was read.
	 **/
	bool CEmulatorSession::ReadRemoteString( uint64_t _ui64Addr, CSecureWString &_swsRet ) {
		_swsRet.clear();
		if ( !_ui64Addr ) { return false; }
		char cBuffer[MX_MAX_NAME+1] = {};
		size_t sLen = 0;
		const uint64_t ui64Page = mx::CSystem::GetSystemInfo().dwPageSize ? mx::CSystem::GetSystemInfo().dwPageSize : 0x1000;
		while ( sLen < MX_MAX_NAME ) {
			const uint64_t ui64Addr = _ui64Addr + sLen;
			if ( ui64Addr < _ui64Addr ) { break; }
			const size_t sToPage = size_t( ui64Page - (ui64Addr % ui64Page) );
			const size_t sThis = std::min<size_t>( MX_MAX_NAME - sLen, sToPage );
			if ( !m_rcCall.Read( ui64Addr, cBuffer + sLen, sThis ) ) { break; }
			const size_t sNul = ::strnlen( cBuffer + sLen, sThis );
			sLen += sNul;
			if ( sNul < sThis ) { break; }
		}
		cBuffer[sLen] = '\0';
		if ( !sLen ) { return false; }
		const int iWide = ::MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, cBuffer, int( sLen ), nullptr, 0 );
		if ( iWide <= 0 ) { return false; }
		try {
			std::wstring wsTmp( size_t( iWide ), L'\0' );
			if ( ::MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, cBuffer, int( sLen ), wsTmp.data(), iWide ) != iWide ) { return false; }
			for ( auto & aChar : wsTmp ) {
				if ( aChar < L' ' ) { aChar = L' '; }
			}
			_swsRet = wsTmp;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Asks only for the number of regions and their ranges, and compares them with m_vRegions.
	 *
	 * \param _bChanged Receives true if anything differs.
	 * \return Returns false if a call failed.
	 **/
	bool CEmulatorSession::QuickCheck( bool &_bChanged ) {
		_bChanged = false;
		uint32_t ui32Total = 1;
		uint64_t ui64Ret = 0;
		if ( m_ui64Exports[MX_E_TOTAL_REGIONS] ) {
			if ( !CallExport( MX_E_TOTAL_REGIONS, nullptr, 0, ui64Ret ) ) { return false; }
			ui32Total = std::min<uint32_t>( uint32_t( ui64Ret ), MX_MAX_REGIONS );
		}
		if ( ui32Total != m_vRegions.size() ) {
			_bChanged = true;
			return true;
		}
		if ( !m_ui64Exports[MX_E_MEMORY_RANGE] ) { return true; }
		const uint64_t ui64Out = m_rcCall.Scratch();
		for ( uint32_t I = 0; I < ui32Total; ++I ) {
			const uint64_t ui64Init[2] = { UINT64_MAX, 0 };
			if ( !m_rcCall.Write( ui64Out, ui64Init, sizeof( ui64Init ) ) ) { return false; }
			const CRemoteCall::MX_ARG aArgs[] = {
				{ CRemoteCall::MX_AT_U32, I },
				{ CRemoteCall::MX_AT_PTR, ui64Out },
				{ CRemoteCall::MX_AT_PTR, ui64Out + sizeof( uint64_t ) },
			};
			if ( !CallExport( MX_E_MEMORY_RANGE, aArgs, std::size( aArgs ), ui64Ret ) ) { return false; }
			uint64_t ui64Range[2] = {};
			const bool bHas = uint32_t( ui64Ret ) && m_rcCall.Read( ui64Out, ui64Range, sizeof( ui64Range ) ) && ui64Range[0] <= ui64Range[1];
			const MX_REGION & rRegion = m_vRegions[I];
			if ( rRegion.bRangeFromUser && !bHas ) { continue; }
			if ( bHas != rRegion.bHasRange || (bHas && (ui64Range[0] != rRegion.ui64First || ui64Range[1] != rRegion.ui64Last)) ) {
				_bChanged = true;
				return true;
			}
		}
		return true;
	}

	/**
	 * Keeps the ranges entered by the user for regions that are still the same.
	 *
	 * \param _vRegions The newly discovered regions.
	 **/
	void CEmulatorSession::KeepUserRanges( std::vector<MX_REGION> &_vRegions ) const {
		for ( size_t I = 0; I < _vRegions.size() && I < m_vRegions.size(); ++I ) {
			if ( !_vRegions[I].bHasRange && m_vRegions[I].bRangeFromUser && _vRegions[I].swsName == m_vRegions[I].swsName ) {
				_vRegions[I].bHasRange = true;
				_vRegions[I].bRangeFromUser = true;
				_vRegions[I].ui64First = m_vRegions[I].ui64First;
				_vRegions[I].ui64Last = m_vRegions[I].ui64Last;
			}
		}
	}

	/**
	 * Discovers the regions.
	 *
	 * \param _vRegions Receives the regions.
	 * \return Returns false if a call failed.
	 **/
	bool CEmulatorSession::Discover( std::vector<MX_REGION> &_vRegions ) {
		_vRegions.clear();
		uint32_t ui32Total = 1;
		if ( m_ui64Exports[MX_E_TOTAL_REGIONS] ) {
			uint64_t ui64Ret = 0;
			if ( !CallExport( MX_E_TOTAL_REGIONS, nullptr, 0, ui64Ret ) ) { return false; }
			ui32Total = std::min<uint32_t>( uint32_t( ui64Ret ), MX_MAX_REGIONS );
		}
		try {
			_vRegions.resize( ui32Total );
			for ( uint32_t I = 0; I < ui32Total; ++I ) {
				MX_REGION & rRegion = _vRegions[I];
				const CRemoteCall::MX_ARG aIdx = { CRemoteCall::MX_AT_U32, I };
				uint64_t ui64Ret = 0;
				if ( m_ui64Exports[MX_E_REGION_FLAGS] ) {
					if ( !CallExport( MX_E_REGION_FLAGS, &aIdx, 1, ui64Ret ) ) { return false; }
					rRegion.ui32Flags = uint32_t( ui64Ret );
				}
				if ( m_ui64Exports[MX_E_ADDRESS_UNIT_BITS] ) {
					if ( !CallExport( MX_E_ADDRESS_UNIT_BITS, &aIdx, 1, ui64Ret ) ) { return false; }
					rRegion.ui32UnitBits = uint32_t( ui64Ret ) ? uint32_t( ui64Ret ) : 8;
				}
				if ( m_ui64Exports[MX_E_MEMORY_RANGE] ) {
					const uint64_t ui64Out = m_rcCall.Scratch();
					const uint64_t ui64Init[2] = { UINT64_MAX, 0 };
					if ( !m_rcCall.Write( ui64Out, ui64Init, sizeof( ui64Init ) ) ) { return false; }
					const CRemoteCall::MX_ARG aArgs[] = {
						aIdx,
						{ CRemoteCall::MX_AT_PTR, ui64Out },
						{ CRemoteCall::MX_AT_PTR, ui64Out + sizeof( uint64_t ) },
					};
					if ( !CallExport( MX_E_MEMORY_RANGE, aArgs, std::size( aArgs ), ui64Ret ) ) { return false; }
					uint64_t ui64Range[2] = {};
					if ( uint32_t( ui64Ret ) && m_rcCall.Read( ui64Out, ui64Range, sizeof( ui64Range ) ) && ui64Range[0] <= ui64Range[1] ) {
						rRegion.bHasRange = true;
						rRegion.ui64First = ui64Range[0];
						rRegion.ui64Last = ui64Range[1];
					}
				}
				if ( m_ui64Exports[MX_E_REGION_NAME] ) {
					if ( !CallExport( MX_E_REGION_NAME, &aIdx, 1, ui64Ret ) ) { return false; }
					if ( m_rcCall.PointerSize() == 4 ) { ui64Ret &= 0xFFFFFFFFULL; }
					rRegion.bNamed = ReadRemoteString( ui64Ret, rRegion.swsName );
				}
				if ( !rRegion.bNamed ) {
					rRegion.swsName = _DEC_WS_70885FCE_Memory_;
					rRegion.swsName += std::to_wstring( I );
				}
			}
			return true;
		}
		catch ( ... ) {
			_vRegions.clear();
			return false;
		}
	}

}	// namespace mx
