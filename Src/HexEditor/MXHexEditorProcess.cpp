#include "MXHexEditorProcess.h"

#include "../Emulator/MhsXEmulatorApi.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"

#include <algorithm>
#include <filesystem>


namespace mx {

	// == CProcessUndo.
	/**
	 * Begins an Undo group.  At the outermost level, a new (possibly empty) group is added and anything that could be redone
	 *	is discarded.
	 *
	 * \return Returns true if the group was begun.
	 **/
	bool CProcessUndo::BeginUndo() {
		if ( m_i32Depth == 0 ) {
			try {
				m_vGroups.resize( m_sApplied );
				m_vGroups.emplace_back();
			}
			catch ( ... ) { return false; }
			++m_sApplied;
		}
		++m_i32Depth;
		return true;
	}

	/**
	 * Ends an Undo group begun with BeginUndo().
	 *
	 * \return Returns true if a group was open.
	 **/
	bool CProcessUndo::EndUndo() {
		if ( m_i32Depth == 0 ) { return false; }
		--m_i32Depth;
		return true;
	}

	/**
	 * Records an overwrite.  Outside of a group, the overwrite is a group of its own.
	 *
	 * \param _ui64Addr The address that was written.
	 * \param _bOld The bytes that were there before.  Moved from.
	 * \param _pvNew The bytes that were written.
	 * \param _sSize The number of bytes at _pvNew (and in _bOld).
	 * \return Returns true if the item was recorded.
	 **/
	bool CProcessUndo::AddOverwrite( uint64_t _ui64Addr, CHexEditorInterface::CBuffer &&_bOld, const void * _pvNew, size_t _sSize ) {
		if ( !_sSize ) { return true; }
		const bool bOwnGroup = m_i32Depth == 0;
		if ( bOwnGroup && !BeginUndo() ) { return false; }
		bool bRet = false;
		try {
			MX_OVERWRITE oItem;
			oItem.ui64Addr = _ui64Addr;
			oItem.bOld = std::move( _bOld );
			oItem.bOld.resize( _sSize, 0xFF );
			const uint8_t * pui8New = static_cast<const uint8_t *>(_pvNew);
			oItem.bNew.assign( pui8New, pui8New + _sSize );
			m_vGroups[m_sApplied-1].push_back( std::move( oItem ) );
			bRet = true;
		}
		catch ( ... ) {}
		if ( bOwnGroup ) { EndUndo(); }
		return bRet;
	}

	/**
	 * Undoes the last group by writing back the bytes that were there before it.
	 *
	 * \param _pfWrite Writes the bytes.
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns false if a group is still open.  Returns true if there was nothing to undo.
	 **/
	bool CProcessUndo::Undo( const PfWrite &_pfWrite, CSecureWString &_swsStatus ) {
		if ( GroupOpen() ) {
			_swsStatus = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		if ( !HasUndo() ) { return true; }
		const MX_GROUP &gGroup = m_vGroups[m_sApplied-1];
		// Last write first, so that overlapping writes end with the oldest bytes.
		for ( size_t I = gGroup.size(); I--; ) {
			_pfWrite( gGroup[I].ui64Addr, gGroup[I].bOld.data(), gGroup[I].bOld.size() );
		}
		--m_sApplied;
		_swsStatus = _DEC_WS_08D60FD3_Undo_Operation__;
		if ( gGroup.size() ) { _swsStatus += _DEC_WS_2EDB73F7____Overwrite___; }
		else { _swsStatus += _DEC_WS_DFA2AFF1_None; }
		return true;
	}

	/**
	 * Redoes the last undone group by writing its bytes again.
	 *
	 * \param _pfWrite Writes the bytes.
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns false if a group is still open.  Returns true if there was nothing to redo.
	 **/
	bool CProcessUndo::Redo( const PfWrite &_pfWrite, CSecureWString &_swsStatus ) {
		if ( GroupOpen() ) {
			_swsStatus = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		if ( !HasRedo() ) { return true; }
		const MX_GROUP &gGroup = m_vGroups[m_sApplied];
		for ( size_t I = 0; I < gGroup.size(); ++I ) {
			_pfWrite( gGroup[I].ui64Addr, gGroup[I].bNew.data(), gGroup[I].bNew.size() );
		}
		++m_sApplied;
		_swsStatus = _DEC_WS_2BDB5158_Redo_Operation__;
		if ( gGroup.size() ) { _swsStatus += _DEC_WS_2EDB73F7____Overwrite___; }
		else { _swsStatus += _DEC_WS_DFA2AFF1_None; }
		return true;
	}

	/**
	 * Discards every item (if no group is open).
	 **/
	void CProcessUndo::Reset() {
		if ( GroupOpen() ) { return; }
		m_vGroups = std::vector<MX_GROUP>();
		m_sApplied = 0;
	}


	// == CHexEditorProcess.
	CHexEditorProcess::CHexEditorProcess() {
		m_ui64UndoLayout = m_pProcess.EmulatorLayout();
	}
	CHexEditorProcess::~CHexEditorProcess() {
	}

	// == Functions.
	// Sets the target process.
	bool CHexEditorProcess::SetProcess( DWORD _dwId, CProcess::MX_OPEN_PROC_MODE _opmMode, DWORD _dwFlags ) {
		return m_pProcess.OpenProc( _dwId, _opmMode, _dwFlags );
	}

	// Gets the text displayed in the tab.
	CSecureWString CHexEditorProcess::TabString() const {
		return ProcessTabString( m_pProcess );
	}

	/**
	 * Gets the text shown in a tab for a process.
	 *
	 * \param _epProcess The process.
	 * \return Returns the name and ID of the process, and in emulation mode the active region.
	 **/
	CSecureWString CHexEditorProcess::ProcessTabString( const CEmulatedProcess &_epProcess ) {
		try {
			const bool bEmulated = _epProcess.IsEmulated();
			CSecureWString swsTmp = bEmulated ? _DEC_WS_0C887B88_Emulated__ : _DEC_WS_E9985D3A_Process__;
			std::filesystem::path pPath = _epProcess.QueryProcessImageName( 0 );
			if ( !pPath.has_filename() ) {
				swsTmp += std::to_wstring( _epProcess.ProcId() );
			}
			else {
				swsTmp += pPath.filename();
				swsTmp += L" (";
				swsTmp += std::to_wstring( _epProcess.ProcId() );
				swsTmp += L")";
			}
			if ( bEmulated ) {
				swsTmp.push_back( L' ' );
				swsTmp.push_back( wchar_t( 0x00B7 ) );
				swsTmp.push_back( L' ' );
				const int32_t i32Region = _epProcess.ActiveRegion();
				if ( i32Region == CProcess::MX_ALL_REGIONS ) { swsTmp += _DEC_WS_040D1CCA_All_Regions; }
				else { swsTmp += _epProcess.GetEmulatedMemoryRegionName( uint32_t( i32Region ) ); }
			}
			return swsTmp;
		}
		catch ( ... ) { return CSecureWString(); }
	}

	// Gets the text displayed in the status bar.
	CSecureWString CHexEditorProcess::StatusString() const {
		return TabString();
	}

	// Resets the object back to scratch.
	void CHexEditorProcess::Reset() {
		m_pProcess.Reset();
		m_puUndo.Reset();
		m_ui64UndoLayout = m_pProcess.EmulatorLayout();
	}

	// Read from the given data stream.
	bool CHexEditorProcess::Read( uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize ) const {
		return ReadFromProcess( m_pProcess, _ui64Addr, _bDst, _sSize, m_ui64LastAddr, m_vLastAvail );
	}

	/**
	 * Reads bytes from a process for display.  In emulation mode, the read stops at the end of the address space and which bytes the
	 *	emulator supplied is kept.
	 *
	 * \param _epProcess The process.
	 * \param _ui64Addr The address of the first byte.
	 * \param _bDst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \param _ui64LastAddr Receives the address read, in emulation mode.
	 * \param _vLastAvail Receives which bytes were supplied in emulation mode, and is cleared otherwise.
	 * \return Returns false only if memory could not be allocated.
	 **/
	bool CHexEditorProcess::ReadFromProcess( const CEmulatedProcess &_epProcess, uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize, uint64_t &_ui64LastAddr, std::vector<uint8_t> &_vLastAvail ) {
		try {
			if ( _epProcess.IsEmulated() ) {
				const uint64_t ui64Size = _epProcess.AddressSpaceSize();
				_sSize = (_ui64Addr >= ui64Size) ? 0 : size_t( std::min<uint64_t>( _sSize, ui64Size - _ui64Addr ) );
				_bDst.resize( _sSize );
				_vLastAvail.resize( _sSize );
				_ui64LastAddr = _ui64Addr;
				_epProcess.ReadWithAvailability( _ui64Addr, _bDst.data(), _sSize, _vLastAvail.data() );
				return true;
			}
			_vLastAvail.clear();
			_bDst.resize( _sSize );
			_epProcess.ReadWithAvailability( _ui64Addr, _bDst.data(), _sSize, nullptr );
			return true;
		}
		catch ( ... ) {
			_vLastAvail.clear();
			return false;
		}
	}

	/**
	 * Gets which bytes of the last read of a process were supplied by its emulator.
	 *
	 * \param _epProcess The process.
	 * \param _ui64Addr The address passed to the last read.
	 * \param _sSize The size passed to the last read.
	 * \param _ui64LastAddr The address of the last read.
	 * \param _vLastAvail Which bytes of the last read were supplied.
	 * \param _vAvail Receives 1 for each byte that was supplied and 0 for each that was not.
	 * \return Returns true if _vAvail was filled (emulation mode, and the range matches the last read).
	 **/
	bool CHexEditorProcess::AvailabilityOf( const CEmulatedProcess &_epProcess, uint64_t _ui64Addr, size_t _sSize, uint64_t _ui64LastAddr, const std::vector<uint8_t> &_vLastAvail, std::vector<uint8_t> &_vAvail ) {
		if ( !_epProcess.IsEmulated() || _ui64Addr != _ui64LastAddr || _sSize < _vLastAvail.size() ) { return false; }
		try {
			_vAvail = _vLastAvail;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Determines whether a range of a process's memory can change by itself.
	 *
	 * \param _epProcess The process.
	 * \param _ui64Start The first address.
	 * \param _ui64Total The number of bytes.
	 * \return Returns true if any writable memory (or, in emulation mode, any memory but ROM) is in the range.
	 **/
	bool CHexEditorProcess::RealTimeInRange( const CEmulatedProcess &_epProcess, uint64_t _ui64Start, uint64_t _ui64Total ) {
		const uint64_t ui64End = (UINT64_MAX - _ui64Start < _ui64Total) ? UINT64_MAX : (_ui64Start + _ui64Total);
		if ( _epProcess.IsEmulated() ) {
			const std::vector<CEmulatedProcess::MX_SEGMENT> vSegs = _epProcess.Segments();
			for ( const auto & sSeg : vSegs ) {
				if ( sSeg.ui64Offset + sSeg.ui64Size <= _ui64Start || sSeg.ui64Offset >= ui64End ) { continue; }
				const bool bStatic = (sSeg.ui32Flags & MHSX_EMF_ROM) && !(sSeg.ui32Flags & (MHSX_EMF_VOLATILE | MHSX_EMF_RAM | MHSX_EMF_IO | MHSX_EMF_BUS));
				if ( !bStatic ) { return true; }
			}
			return false;
		}
		const uint64_t ui64Page = mx::CSystem::GetSystemInfo().dwPageSize;
		for ( uint64_t I = _ui64Start / ui64Page * ui64Page; I < ui64End; I += ui64Page ) {
			if ( _epProcess.IsWritableByQuery( I ) ) { return true; }
			if ( UINT64_MAX - I < ui64Page ) { break; }
		}
		return false;
	}

	/**
	 * Discards the Undo/Redo stack if the layout of the address space changed since it was made.
	 *
	 * \return Returns true if the stack belongs to the current layout.
	 **/
	bool CHexEditorProcess::CheckUndoLayout() {
		const uint64_t ui64Layout = m_pProcess.EmulatorLayout();
		if ( ui64Layout == m_ui64UndoLayout ) { return true; }
		if ( m_puUndo.GroupOpen() ) { return true; }
		m_puUndo.Reset();
		m_ui64UndoLayout = ui64Layout;
		return false;
	}

	// Overwrite bytes at a given address.
	bool CHexEditorProcess::Overwrite( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) {
		CheckUndoLayout();
		// The bytes being replaced are kept for Undo (unreadable bytes read as 0xFF, and writing them back does nothing).
		CBuffer bOld;
		const bool bHaveOld = Read( _ui64Addr, bOld, _sSize );
		if ( !WriteToProcess( m_pProcess, _ui64Addr, _pvSrc, _sSize ) ) { return false; }
		if ( bHaveOld ) { m_puUndo.AddOverwrite( _ui64Addr, std::move( bOld ), _pvSrc, _sSize ); }
		return true;
	}

	/**
	 * Writes bytes to a process, changing the protection of the pages temporarily if they cannot otherwise be written.
	 *
	 * \param _pProcess The process.
	 * \param _ui64Addr The address to write.
	 * \param _pvSrc The bytes to write.
	 * \param _sSize The number of bytes to write.
	 * \return Returns false on a memory failure.  Pages that cannot be written are skipped.
	 **/
	bool CHexEditorProcess::WriteToProcess( CProcess &_pProcess, uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) {
		const auto siInfo = mx::CSystem::GetSystemInfo();
		// Read in chunks of siInfo.dwPageSize.
		
		try {
			const uint8_t * pui8Src = reinterpret_cast<const uint8_t *>(_pvSrc);


			while ( _sSize ) {
				uint64_t ui64Start = _ui64Addr / siInfo.dwPageSize * siInfo.dwPageSize;
				uint64_t ui64End = (_ui64Addr / siInfo.dwPageSize + 1) * siInfo.dwPageSize;
				_ui64Addr = std::max( _ui64Addr, ui64Start );
				size_t sSize = size_t( ui64End - _ui64Addr );
				sSize = std::min( sSize, _sSize );

				if ( !_pProcess.WriteProcessMemory( _ui64Addr, pui8Src, sSize, nullptr ) ) {
					// _pProcess re-opens the process with new permissions, but maybe try changing the writability
					if ( !_pProcess.IsEmulated() && _pProcess.IsReadableByQuery( _ui64Addr ) /*|| _pProcess.IsAddressReadable( _ui64Addr )*/ ) {
						std::vector<CProcess::MX_PROT_RANGE> vRestoreMe;
						
						CProcess::MX_PAUSE_RESUME prPauseMe( _pProcess );
						if ( _pProcess.SetWriteableRanges( _ui64Addr, sSize, vRestoreMe ) ) {
							_pProcess.WriteProcessMemory( _ui64Addr, pui8Src, sSize, nullptr );	// Failure doesn’t matter.
							_pProcess.RestoreProtectRanges( vRestoreMe );							// Restore old flags.
						}
					}
					
				}

				_ui64Addr += sSize;
				pui8Src += sSize;
				_sSize -= sSize;
			}
			return true;
		}
		catch ( ... ) {
			// Failed to allocate.
			return false;
		}
	}

	// Delets bytes at a given address.
	bool CHexEditorProcess::Delete( uint64_t _ui64Addr, uint64_t _ui64Size, uint64_t &_ui64Deleted ) {
		_ui64Deleted = 0;
		return false;
	}

	// Performs a Copy operation using the given selection, saved to the given clipboard index.
	bool CHexEditorProcess::Copy( const MX_SELECTION &_sSelection, uint32_t _ui32BytesPerRow, size_t _sClipIdx, const MX_COPYAS &_csParms, CSecureWString &_swsMsg ) {
		if ( _sClipIdx >= CCopyPasteManager::TotalClipboards ) {
			_swsMsg = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		try {
			// Process memory can change at any moment, so the data is taken now rather than when it is pasted.
			CCopyFormatter::MX_COPY_SOURCE csSource;
			csSource.fRead = [this]( uint64_t _ui64Addr, std::vector<uint8_t> &_vDst, size_t _sSize ) {
				return Read( _ui64Addr, _vDst, _sSize );
			};
			csSource.sSelection = _sSelection;
			csSource.ui32BytesPerRow = _ui32BytesPerRow;
			csSource.caCopyAs = _csParms;
			csSource.ui64Size = Size();
			if ( csSource.caCopyAs.wsName.empty() ) {
				std::filesystem::path pPath = m_pProcess.QueryProcessImageName( 0 );
				csSource.caCopyAs.wsName = pPath.filename().wstring();
			}
			return CCopyPasteManager::CopyLiveSource( weak_from_this().lock(), csSource, _sClipIdx, m_ccClipBoards[_sClipIdx], _swsMsg );
		}
		catch ( ... ) {
			_swsMsg = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * \brief Renders the bytes captured for a clipboard slot by a previous Copy() into one Windows clipboard format.
	 *
	 * \param _sClipIdx The clipboard slot.
	 * \param _uiFormat The clipboard format to produce.
	 * \param _csSink Receives the rendered bytes.
	 * \param _swsMsg Receives an error message on failure.
	 * \return Returns false if nothing is captured for the slot (slot 0 is never captured) or rendering fails.
	 */
	bool CHexEditorProcess::RenderClipboard( size_t _sClipIdx, UINT _uiFormat, CCopySink &_csSink, CSecureWString &_swsMsg ) const {
		if ( _sClipIdx >= CCopyPasteManager::TotalClipboards ) {
			_swsMsg = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		return m_ccClipBoards[_sClipIdx].Render( _uiFormat, _csSink, _swsMsg );
	}

	/**
	 * \brief Discards the bytes captured for a clipboard slot.
	 *
	 * \param _sClipIdx The clipboard slot.
	 */
	void CHexEditorProcess::ReleaseClipboard( size_t _sClipIdx ) {
		if ( _sClipIdx >= CCopyPasteManager::TotalClipboards ) { return; }
		m_ccClipBoards[_sClipIdx].Reset();
	}

	/**
	 * Performs an Undo operation.
	 *
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns true if the operation succeeded (or there was nothing to undo).
	 **/
	bool CHexEditorProcess::Undo( CSecureWString &_swsStatus ) {
		if ( !CheckUndoLayout() ) { return true; }
		return m_puUndo.Undo( [this]( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) { return WriteToProcess( m_pProcess, _ui64Addr, _pvSrc, _sSize ); }, _swsStatus );
	}

	/**
	 * Performs a Redo operation.
	 *
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns true if the operation succeeded (or there was nothing to redo).
	 **/
	bool CHexEditorProcess::Redo( CSecureWString &_swsStatus ) {
		if ( !CheckUndoLayout() ) { return true; }
		return m_puUndo.Redo( [this]( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) { return WriteToProcess( m_pProcess, _ui64Addr, _pvSrc, _sSize ); }, _swsStatus );
	}

	// Gets the size of the data source.
	uint64_t CHexEditorProcess::Size() const {
		return m_pProcess.AddressSpaceSize();
	}

	// Default starting address.
	uint64_t CHexEditorProcess::DefaultAddress() const {
		return m_pProcess.DefaultAddress();
	}

	// Does the given range of addresses contain anything real-time?
	bool CHexEditorProcess::RangeContainsRealTime( uint64_t _ui64Start, uint64_t _ui64Total ) const {
		return RealTimeInRange( m_pProcess, _ui64Start, _ui64Total );
	}

	/**
	 * Gets the parts of a range of a process's memory that can be read (committed pages that are not guard or no-access pages).
	 *
	 * \param _pProcess The process.
	 * \param _ui64Start The start of the range.
	 * \param _ui64End The end of the range.
	 * \param _vRanges Receives the readable [start, end) ranges, sorted and merged.
	 * \return Returns true (the gaps between the ranges cannot be read).
	 **/
	bool CHexEditorProcess::GatherReadableRanges( const CProcess &_pProcess, uint64_t _ui64Start, uint64_t _ui64End, std::vector<std::pair<uint64_t, uint64_t>> &_vRanges ) {
		_vRanges.clear();
		if ( !_pProcess.ProcIsOpened() ) { return true; }
		try {
			uint64_t ui64Addr = _ui64Start;
			for ( size_t I = 0; I < 0x400000 && ui64Addr < _ui64End; ++I ) {
				MEMORY_BASIC_INFORMATION64 mbiInfo = {};
				if ( !_pProcess.VirtualQueryEx( ui64Addr, &mbiInfo ) ) { break; }
				const uint64_t ui64RegStart = mbiInfo.BaseAddress;
				const uint64_t ui64RegEnd = mbiInfo.BaseAddress + mbiInfo.RegionSize;
				if ( !mbiInfo.RegionSize || ui64RegEnd <= ui64Addr ) { break; }
				if ( mbiInfo.State == MEM_COMMIT && mbiInfo.Protect && !(mbiInfo.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ) {
					const uint64_t ui64From = std::max( ui64RegStart, _ui64Start );
					const uint64_t ui64To = std::min( ui64RegEnd, _ui64End );
					if ( ui64To > ui64From ) {
						if ( _vRanges.size() && _vRanges.back().second == ui64From ) { _vRanges.back().second = ui64To; }
						else { _vRanges.push_back( { ui64From, ui64To } ); }
					}
				}
				ui64Addr = ui64RegEnd;
			}
		}
		catch ( ... ) {
			_vRanges.clear();
		}
		return true;
	}

}	// namespace mx
