#include "MXHexEditorEmulator.h"

#include "../Emulator/MhsXEmulatorApi.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <filesystem>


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

	}	// namespace

	CHexEditorEmulator::CHexEditorEmulator( const std::shared_ptr<CEmulatorSession> &_spSession ) :
		m_spSession( _spSession ) {
		BuildLayout();
	}
	CHexEditorEmulator::~CHexEditorEmulator() {
	}

	// == Functions.
	/**
	 * Selects the region to show, or MX_V_STACKED for every region.
	 *
	 * \param _ui32View The region or MX_V_STACKED.
	 **/
	void CHexEditorEmulator::SetView( uint32_t _ui32View ) {
		if ( m_ui32View == _ui32View ) { return; }
		m_ui32View = _ui32View;
		m_puUndo.Reset();
		BuildLayout();
	}

	/**
	 * Rebuilds the layout if the emulator's regions changed.
	 *
	 * \return Returns true if the layout changed.
	 **/
	bool CHexEditorEmulator::SyncLayout() {
		if ( !m_spSession || m_spSession->Layout() == m_ui64Layout ) { return false; }
		const std::vector<MX_SEGMENT> vOld = m_vSegments;
		const uint64_t ui64OldSize = m_ui64Size;
		BuildLayout();
		if ( ui64OldSize == m_ui64Size && vOld.size() == m_vSegments.size() ) {
			bool bSame = true;
			for ( size_t I = 0; I < vOld.size() && bSame; ++I ) {
				bSame = vOld[I].ui32Region == m_vSegments[I].ui32Region && vOld[I].ui64Offset == m_vSegments[I].ui64Offset &&
					vOld[I].ui64Size == m_vSegments[I].ui64Size && vOld[I].ui64First == m_vSegments[I].ui64First &&
					vOld[I].ui32Flags == m_vSegments[I].ui32Flags && vOld[I].swsName == m_vSegments[I].swsName;
			}
			if ( bSame ) { return false; }
		}
		m_puUndo.Reset();
		return true;
	}

	/**
	 * Finds the region and address of an offset in the view.
	 *
	 * \param _ui64Offset The offset.
	 * \param _sSegment Receives the index of the segment.
	 * \param _ui64Address Receives the address in the region.
	 * \return Returns true if the offset is inside a region (not in the space between stacked regions).
	 **/
	bool CHexEditorEmulator::Locate( uint64_t _ui64Offset, size_t &_sSegment, uint64_t &_ui64Address ) const {
		auto aIt = std::upper_bound( m_vSegments.begin(), m_vSegments.end(), _ui64Offset, []( uint64_t _ui64V, const MX_SEGMENT &_sSeg ) { return _ui64V < _sSeg.ui64Offset; } );
		if ( aIt == m_vSegments.begin() ) { return false; }
		--aIt;
		const uint64_t ui64Delta = _ui64Offset - aIt->ui64Offset;
		_sSegment = size_t( aIt - m_vSegments.begin() );
		_ui64Address = aIt->ui64First + ui64Delta;
		return ui64Delta < aIt->ui64Size;
	}

	/**
	 * Gets the offset in the view of an address of a region.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The address.
	 * \param _ui64Offset Receives the offset.
	 * \return Returns true if the address is in the view.
	 **/
	bool CHexEditorEmulator::OffsetOf( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t &_ui64Offset ) const {
		for ( const auto & sSeg : m_vSegments ) {
			if ( sSeg.ui32Region != _ui32Region || _ui64Address < sSeg.ui64First || _ui64Address - sSeg.ui64First >= sSeg.ui64Size ) { continue; }
			_ui64Offset = sSeg.ui64Offset + (_ui64Address - sSeg.ui64First);
			return true;
		}
		return false;
	}

	/**
	 * Describes an offset of the view (region and address).
	 *
	 * \param _ui64Offset The offset.
	 * \return Returns the region's name and the address, such as CPU Bus:$8000.
	 **/
	CSecureWString CHexEditorEmulator::DescribeOffset( uint64_t _ui64Offset ) const {
		size_t sSeg = 0;
		uint64_t ui64Addr = 0;
		if ( !Locate( _ui64Offset, sSeg, ui64Addr ) ) { return _DEC_WS_F7696282__between_regions_; }
		const MX_SEGMENT & sThis = m_vSegments[sSeg];
		CSecureWString swsRet = sThis.swsName;
		swsRet += _DEC_WS_58732857___;
		swsRet += HexDigits( ui64Addr, DigitsFor( sThis.ui64First + (sThis.ui64Size - 1) ) );
		return swsRet;
	}

	/**
	 * Gets the text displayed in the tab.
	 *
	 * \return Returns the emulator, its process ID, and the region shown.
	 **/
	CSecureWString CHexEditorEmulator::TabString() const {
		CSecureWString swsRet = _DEC_WS_0C887B88_Emulated__;
		if ( m_spSession ) {
			swsRet += m_spSession->ProcessName();
			swsRet += _DEC_WS_E1E89EA7___;
			swsRet += std::to_wstring( m_spSession->ProcessId() );
			swsRet += _DEC_WS_90B077E1__;
		}
		swsRet += _DEC_WS_E96CCF45__;
		swsRet.push_back( wchar_t( 0x00B7 ) );
		swsRet += _DEC_WS_E96CCF45__;
		if ( m_ui32View == MX_V_STACKED ) { swsRet += _DEC_WS_040D1CCA_All_Regions; }
		else if ( m_vSegments.size() ) { swsRet += m_vSegments[0].swsName; }
		else { swsRet += _DEC_WS_8F231253_No_Region; }
		return swsRet;
	}

	/**
	 * Gets the text displayed in the status bar.
	 *
	 * \return Returns the same text as TabString().
	 **/
	CSecureWString CHexEditorEmulator::StatusString() const {
		return TabString();
	}

	/**
	 * Reads bytes of the view, stopping at the end of the view.  Bytes the emulator does not supply read as 0xFF and are marked
	 *	unavailable (see Availability()).
	 *
	 * \param _ui64Addr The offset of the first byte.
	 * \param _bDst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns false only if memory could not be allocated.
	 **/
	bool CHexEditorEmulator::Read( uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize ) const {
		_sSize = _ui64Addr >= m_ui64Size ? 0 : size_t( std::min<uint64_t>( _sSize, m_ui64Size - _ui64Addr ) );
		try {
			const uint64_t ui64Now = ::GetTickCount64();
			if ( m_bLastValid && m_ui64LastAddr == _ui64Addr && m_bLastData.size() == _sSize && ui64Now - m_ui64LastTick < 16 ) {
				_bDst = m_bLastData;
				return true;
			}
			_bDst.assign( _sSize, 0 );
			m_vLastAvail.assign( _sSize, 0 );
			m_bLastValid = false;
			m_bLastReadFailed = false;
			m_ui64LastAddr = _ui64Addr;
			uint32_t ui32Probes = MX_L_MAX_PROBES;
			const uint64_t ui64Deadline = ui64Now + MX_L_PROBE_MS;
			const uint64_t ui64End = (_ui64Addr + _sSize < _ui64Addr) ? UINT64_MAX : (_ui64Addr + _sSize);
			for ( const auto & sSeg : m_vSegments ) {
				if ( !m_spSession ) { break; }
				const uint64_t ui64SegEnd = sSeg.ui64Offset + sSeg.ui64Size;
				if ( ui64SegEnd <= _ui64Addr ) { continue; }
				if ( sSeg.ui64Offset >= ui64End ) { break; }
				const uint64_t ui64From = std::max( sSeg.ui64Offset, _ui64Addr );
				const uint64_t ui64To = std::min( ui64SegEnd, ui64End );
				if ( ui64To <= ui64From ) { continue; }
				const size_t sDstOff = size_t( ui64From - _ui64Addr );
				if ( !ReadRegion( sSeg.ui32Region, sSeg.ui64First + (ui64From - sSeg.ui64Offset), _bDst.data() + sDstOff, m_vLastAvail.data() + sDstOff, ui64To - ui64From, ui32Probes, ui64Deadline ) ) {
					m_bLastReadFailed = true;
					break;
				}
			}
			for ( size_t I = 0; I < _sSize; ++I ) {
				if ( !m_vLastAvail[I] ) { _bDst[I] = 0xFF; }
			}
			m_bLastData = _bDst;
			m_ui64LastTick = ui64Now;
			m_bLastValid = !m_bLastReadFailed;
			return true;
		}
		catch ( ... ) {
			m_bLastValid = false;
			m_vLastAvail.clear();
			return false;
		}
	}

	/**
	 * Determines whether emulated memory cannot be written (no WriteEmulatedMemory() export, or every region shown is read-only).
	 *
	 * \return Returns true if the view cannot be written.
	 **/
	bool CHexEditorEmulator::SourceReadOnly() const {
		if ( !m_spSession || !m_spSession->CanWrite() ) { return true; }
		for ( const auto & sSeg : m_vSegments ) {
			if ( !sSeg.bReadOnly ) { return false; }
		}
		return true;
	}

	/**
	 * Overwrites bytes of the view, stopping at the first byte the emulator does not accept.
	 *
	 * \param _ui64Addr The offset of the first byte.
	 * \param _pvSrc The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if every byte was written.
	 **/
	bool CHexEditorEmulator::Overwrite( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) {
		if ( !_sSize ) { return true; }
		if ( !_pvSrc || SourceReadOnly() ) { return false; }
		CBuffer bOld;
		bool bHaveOld = false;
		try {
			m_bLastValid = false;
			bHaveOld = Read( _ui64Addr, bOld, _sSize ) && std::all_of( m_vLastAvail.begin(), m_vLastAvail.end(), []( uint8_t _ui8V ) { return _ui8V != 0; } );
		}
		catch ( ... ) { bHaveOld = false; }
		const size_t sWritten = WritePrefix( _ui64Addr, _pvSrc, _sSize );
		m_bLastValid = false;
		if ( sWritten && bHaveOld ) {
			bOld.resize( sWritten );
			m_puUndo.AddOverwrite( _ui64Addr, std::move( bOld ), _pvSrc, sWritten );
		}
		return sWritten == _sSize;
	}

	/**
	 * Copies the selection, capturing the bytes now (emulated memory can change at any moment).
	 *
	 * \param _sSelection The selection.
	 * \param _ui32BytesPerRow The bytes per row of the view.
	 * \param _sClipIdx The clipboard slot.
	 * \param _csParms How the bytes are copied.
	 * \param _swsMsg Receives an error message on failure.
	 * \return Returns true if the bytes were copied.
	 **/
	bool CHexEditorEmulator::Copy( const MX_SELECTION &_sSelection, uint32_t _ui32BytesPerRow, size_t _sClipIdx, const MX_COPYAS &_csParms, CSecureWString &_swsMsg ) {
		if ( _sClipIdx >= CCopyPasteManager::TotalClipboards ) {
			_swsMsg = _DEC_WS_1468A1DF_Internal_error_;
			return false;
		}
		try {
			CCopyFormatter::MX_COPY_SOURCE csSource;
			csSource.fRead = [this]( uint64_t _ui64Addr, std::vector<uint8_t> &_vDst, size_t _sSize ) {
				return Read( _ui64Addr, _vDst, _sSize );
			};
			csSource.sSelection = _sSelection;
			csSource.ui32BytesPerRow = _ui32BytesPerRow;
			csSource.caCopyAs = _csParms;
			csSource.ui64Size = Size();
			if ( csSource.caCopyAs.wsName.empty() && m_spSession ) {
				csSource.caCopyAs.wsName = std::filesystem::path( std::wstring( m_spSession->ProcessName() ) ).stem().wstring();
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
	 * \return Returns false if nothing is captured for the slot or rendering fails.
	 */
	bool CHexEditorEmulator::RenderClipboard( size_t _sClipIdx, UINT _uiFormat, CCopySink &_csSink, CSecureWString &_swsMsg ) const {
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
	void CHexEditorEmulator::ReleaseClipboard( size_t _sClipIdx ) {
		if ( _sClipIdx >= CCopyPasteManager::TotalClipboards ) { return; }
		m_ccClipBoards[_sClipIdx].Reset();
	}

	/**
	 * Determines whether a range of the view can change by itself (anything but ROM).
	 *
	 * \param _ui64Start The offset of the first byte.
	 * \param _ui64Total The number of bytes.
	 * \return Returns true if any region in the range can change while the guest runs.
	 **/
	bool CHexEditorEmulator::RangeContainsRealTime( uint64_t _ui64Start, uint64_t _ui64Total ) const {
		const uint64_t ui64End = (_ui64Start + _ui64Total < _ui64Start) ? UINT64_MAX : (_ui64Start + _ui64Total);
		for ( const auto & sSeg : m_vSegments ) {
			if ( sSeg.ui64Offset + sSeg.ui64Size <= _ui64Start || sSeg.ui64Offset >= ui64End ) { continue; }
			const bool bStatic = (sSeg.ui32Flags & MHSX_EMF_ROM) && !(sSeg.ui32Flags & (MHSX_EMF_VOLATILE | MHSX_EMF_RAM | MHSX_EMF_IO | MHSX_EMF_BUS));
			if ( !bStatic ) { return true; }
		}
		return false;
	}

	/**
	 * Gets the parts of a range that hold emulated memory (the space between stacked regions is excluded).
	 *
	 * \param _ui64Start The start of the range.
	 * \param _ui64End The end of the range.
	 * \param _vRanges Receives the [start, end) ranges, sorted and merged.
	 * \return Returns true.
	 **/
	bool CHexEditorEmulator::ReadableRanges( uint64_t _ui64Start, uint64_t _ui64End, std::vector<std::pair<uint64_t, uint64_t>> &_vRanges ) const {
		_vRanges.clear();
		try {
			for ( const auto & sSeg : m_vSegments ) {
				const uint64_t ui64From = std::max( sSeg.ui64Offset, _ui64Start );
				const uint64_t ui64To = std::min( sSeg.ui64Offset + sSeg.ui64Size, _ui64End );
				if ( ui64To <= ui64From ) { continue; }
				if ( _vRanges.size() && _vRanges.back().second == ui64From ) { _vRanges.back().second = ui64To; }
				else { _vRanges.push_back( { ui64From, ui64To } ); }
			}
		}
		catch ( ... ) { _vRanges.clear(); }
		return true;
	}

	/**
	 * Gets which bytes of the last Read() were supplied by the emulator.
	 *
	 * \param _ui64Addr The address passed to the last Read().
	 * \param _sSize The size passed to the last Read().
	 * \param _vAvail Receives 1 for each byte that was supplied and 0 for each that was not.
	 * \return Returns true if _vAvail was filled (the range matches the last Read()).
	 **/
	bool CHexEditorEmulator::Availability( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vAvail ) const {
		if ( _ui64Addr != m_ui64LastAddr || _sSize < m_vLastAvail.size() ) { return false; }
		try {
			_vAvail = m_vLastAvail;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the address shown for an offset (the address in its region).
	 *
	 * \param _ui64Addr The offset.
	 * \param _ui64Shown Receives the address to show.
	 * \return Returns true.
	 **/
	bool CHexEditorEmulator::DisplayAddress( uint64_t _ui64Addr, uint64_t &_ui64Shown ) const {
		size_t sSeg = 0;
		uint64_t ui64Addr = 0;
		if ( m_vSegments.empty() ) {
			_ui64Shown = _ui64Addr;
			return true;
		}
		if ( !Locate( _ui64Addr, sSeg, ui64Addr ) && _ui64Addr < m_vSegments[0].ui64Offset ) { ui64Addr = _ui64Addr; }
		_ui64Shown = ui64Addr;
		return true;
	}

	/**
	 * Gets the largest address shown (for sizing the address column).
	 *
	 * \param _ui64Max Receives the largest address.
	 * \return Returns true if there is at least one region.
	 **/
	bool CHexEditorEmulator::DisplayAddressLimit( uint64_t &_ui64Max ) const {
		if ( m_vSegments.empty() ) { return false; }
		_ui64Max = 0;
		for ( const auto & sSeg : m_vSegments ) {
			_ui64Max = std::max( _ui64Max, sSeg.ui64First + (sSeg.ui64Size - 1) );
		}
		return true;
	}

	/**
	 * Gets the offsets at which stacked regions start.
	 *
	 * \param _ui64Start The start of the range.
	 * \param _ui64End The end of the range.
	 * \param _vStarts Receives the offsets in [_ui64Start, _ui64End) at which a region (other than the first) starts.
	 * \return Returns true if the view is stacked.
	 **/
	bool CHexEditorEmulator::SegmentStarts( uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint64_t> &_vStarts ) const {
		_vStarts.clear();
		if ( m_ui32View != MX_V_STACKED ) { return false; }
		try {
			for ( size_t I = 1; I < m_vSegments.size(); ++I ) {
				if ( m_vSegments[I].ui64Offset >= _ui64Start && m_vSegments[I].ui64Offset < _ui64End ) { _vStarts.push_back( m_vSegments[I].ui64Offset ); }
			}
		}
		catch ( ... ) { _vStarts.clear(); }
		return true;
	}

	/**
	 * Performs an Undo operation.
	 *
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns true if the operation succeeded (or there was nothing to undo).
	 **/
	bool CHexEditorEmulator::Undo( CSecureWString &_swsStatus ) {
		return m_puUndo.Undo( [this]( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) { return WritePrefix( _ui64Addr, _pvSrc, _sSize ) == _sSize; }, _swsStatus );
	}

	/**
	 * Performs a Redo operation.
	 *
	 * \param _swsStatus Receives the text for the status bar.
	 * \return Returns true if the operation succeeded (or there was nothing to redo).
	 **/
	bool CHexEditorEmulator::Redo( CSecureWString &_swsStatus ) {
		return m_puUndo.Redo( [this]( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) { return WritePrefix( _ui64Addr, _pvSrc, _sSize ) == _sSize; }, _swsStatus );
	}

	/**
	 * Builds the layout from the session's regions.
	 **/
	void CHexEditorEmulator::BuildLayout() {
		m_vSegments.clear();
		m_ui64Size = 0;
		m_bLastValid = false;
		m_vLastAvail.clear();
		if ( !m_spSession ) { return; }
		m_ui64Layout = m_spSession->Layout();
		try {
			const std::vector<CEmulatorSession::MX_REGION> vRegions = m_spSession->Regions();
			for ( uint32_t I = 0; I < uint32_t( vRegions.size() ); ++I ) {
				const CEmulatorSession::MX_REGION & rRegion = vRegions[I];
				if ( m_ui32View != MX_V_STACKED && m_ui32View != I ) { continue; }
				if ( !rRegion.Viewable() ) { continue; }
				MX_SEGMENT sSeg;
				sSeg.ui32Region = I;
				sSeg.ui64First = rRegion.ui64First;
				sSeg.ui32Flags = rRegion.ui32Flags;
				sSeg.bReadOnly = rRegion.DescribedReadOnly();
				sSeg.swsName = rRegion.swsName;
				if ( m_ui32View == MX_V_STACKED ) {
					const uint64_t ui64Start = (m_ui64Size + (MX_L_STACK_ALIGN - 1)) / MX_L_STACK_ALIGN * MX_L_STACK_ALIGN;
					if ( ui64Start < m_ui64Size ) { break; }
					const uint64_t ui64Size = std::min<uint64_t>( rRegion.Size(), MX_L_STACK_MAX_REGION );
					if ( UINT64_MAX - ui64Start < ui64Size ) { break; }
					sSeg.ui64Offset = ui64Start;
					sSeg.ui64Size = ui64Size;
				}
				else {
					sSeg.ui64Offset = 0;
					sSeg.ui64Size = rRegion.Size();
				}
				m_ui64Size = sSeg.ui64Offset + sSeg.ui64Size;
				m_vSegments.push_back( sSeg );
			}
		}
		catch ( ... ) {
			m_vSegments.clear();
			m_ui64Size = 0;
		}
	}

	/**
	 * Reads part of one region, reading past unreadable bytes when possible.
	 *
	 * \param _ui32Region The region.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _pui8Avail Receives 1 for each byte read.
	 * \param _ui64Size The number of bytes.
	 * \param _ui32Probes The reads remaining for reading past unreadable bytes.
	 * \param _ui64Deadline The GetTickCount64() time after which no more reads are made past unreadable bytes.
	 * \return Returns false if a call failed.
	 **/
	bool CHexEditorEmulator::ReadRegion( uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint8_t * _pui8Avail, uint64_t _ui64Size, uint32_t &_ui32Probes, uint64_t _ui64Deadline ) const {
		uint64_t ui64Done = 0;
		uint64_t ui64Stride = 16;
		while ( ui64Done < _ui64Size ) {
			bool bTransport = false;
			const uint64_t ui64Read = m_spSession->ReadMemory( _ui32Region, _ui64Address + ui64Done, _pui8Dst + ui64Done, _ui64Size - ui64Done, bTransport );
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
	 * Writes bytes, stopping at the first byte that cannot be written.
	 *
	 * \param _ui64Addr The offset in the view.
	 * \param _pvSrc The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CHexEditorEmulator::WritePrefix( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) {
		if ( !m_spSession || !_pvSrc ) { return 0; }
		m_bLastValid = false;
		const uint8_t * pui8Src = static_cast<const uint8_t *>(_pvSrc);
		size_t sDone = 0;
		while ( sDone < _sSize ) {
			size_t sSeg = 0;
			uint64_t ui64Addr = 0;
			if ( !Locate( _ui64Addr + sDone, sSeg, ui64Addr ) ) { break; }
			const MX_SEGMENT & sThis = m_vSegments[sSeg];
			if ( sThis.bReadOnly ) { break; }
			const uint64_t ui64Left = sThis.ui64Size - (ui64Addr - sThis.ui64First);
			const size_t sThisSize = size_t( std::min<uint64_t>( ui64Left, _sSize - sDone ) );
			bool bTransport = false;
			const uint64_t ui64Written = m_spSession->WriteMemory( sThis.ui32Region, ui64Addr, pui8Src + sDone, sThisSize, bTransport );
			sDone += size_t( std::min<uint64_t>( ui64Written, sThisSize ) );
			if ( ui64Written < sThisSize || bTransport ) { break; }
		}
		return sDone;
	}

}	// namespace mx
