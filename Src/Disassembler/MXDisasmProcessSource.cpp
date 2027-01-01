#include "MXDisasmProcessSource.h"
#include "../Emulator/MhsXEmulatorApi.h"
#include "../MemHack/MXProcess.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmArm.h"

#include <algorithm>
#include <map>
#include <string>


namespace mx {

	CDisasmProcessSource::CDisasmProcessSource( CProcess * _ppProcess ) :
		m_ppProcess( _ppProcess ) {
		Refresh();
	}

	// == Functions.
	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmProcessSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		if ( _sSpace >= m_vSpaces.size() ) {
			_sSpaceInfo = MX_SPACE();
			return false;
		}
		_sSpaceInfo = m_vSpaces[_sSpace];
		return true;
	}

	/**
	 * Reads bytes from an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmProcessSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || !_sSize || _sSpace >= m_vSpaces.size() || !Attached() ) { return 0; }
		if ( const MX_VIEW * pvView = View( _sSpace ) ) {
			uint64_t ui64Start, ui64Window;
			if ( !ViewWindow( _sSpace, ui64Start, ui64Window ) || _ui64Address < ui64Start || _ui64Address - ui64Start >= ui64Window ) { return 0; }
			const uint64_t ui64Size = std::min<uint64_t>( _sSize, ui64Window - (_ui64Address - ui64Start) );
			const uint64_t ui64Backing = uint64_t( pvView->ui32Bank ) * ui64Window + (_ui64Address - ui64Start);
			try {
				return size_t( m_ppProcess->ReadEmulatedMemory( pvView->ui32Backing, ui64Backing, ui64Size, _pui8Dst ) );
			}
			catch ( ... ) { return 0; }
		}
		const MX_SPACE & sSpace = m_vSpaces[_sSpace];
		if ( !sSpace.Contains( _ui64Address ) ) { return 0; }
		const uint64_t ui64Max = sSpace.Last() - _ui64Address + 1;
		const uint64_t ui64Size = (ui64Max == 0) ? uint64_t( _sSize ) : std::min<uint64_t>( _sSize, ui64Max );
		try {
			return size_t( m_ppProcess->ReadEmulatedMemory( sSpace.ui32Region, _ui64Address, ui64Size, _pui8Dst ) );
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Determines how the bytes of a space can be patched.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns MX_PT_MEMORY if the emulator lets its memory be written.
	 **/
	uint8_t CDisasmProcessSource::PatchTarget( size_t _sSpace ) const {
		try {
			if ( _sSpace < m_sBaseSpaces && Attached() && m_ppProcess->CanWriteEmulatedMemory() ) { return MX_PT_MEMORY; }
		}
		catch ( ... ) {}
		return MX_PT_NONE;
	}

	/**
	 * Writes emulated memory.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address of the first byte.
	 * \param _pui8Src The new bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CDisasmProcessSource::WriteMemory( size_t _sSpace, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || !_sSize || PatchTarget( _sSpace ) != MX_PT_MEMORY ) { return 0; }
		const MX_SPACE & sSpace = m_vSpaces[_sSpace];
		if ( !sSpace.Contains( _ui64Address ) ) { return 0; }
		const uint64_t ui64Max = sSpace.Last() - _ui64Address + 1;
		const uint64_t ui64Size = (ui64Max == 0) ? uint64_t( _sSize ) : std::min<uint64_t>( _sSize, ui64Max );
		try {
			return size_t( m_ppProcess->WriteEmulatedMemory( sSpace.ui32Region, _ui64Address, ui64Size, _pui8Src ) );
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Updates the spaces if the emulator's memory layout changed.
	 *
	 * \return Returns true if the spaces changed.
	 **/
	bool CDisasmProcessSource::Refresh() {
		try {
			if ( !Attached() ) {
				const bool bChanged = !m_vSpaces.empty();
				m_vSpaces.clear();
				m_vProcessors.clear();
				m_vRegions.clear();
				m_sBaseSpaces = 0;
				for ( auto & mMap : m_mMaps ) { mMap.second.ClearSpans(); }
				m_bHaveLayout = false;
				m_bHaveGeneration = false;
				return bChanged;
			}
			bool bChanged = false;
			const uint64_t ui64Layout = m_ppProcess->EmulatorLayout();
			if ( !m_bHaveLayout || ui64Layout != m_ui64Layout ) {
				m_ui64Layout = ui64Layout;
				m_bHaveLayout = true;
				m_bHaveGeneration = false;
				m_vRegions = m_ppProcess->EmulatedRegions();
				m_vProcessors = m_ppProcess->EmulatedProcessors();
				m_vSpaces.clear();
				for ( uint32_t I = 0; I < uint32_t( m_vRegions.size() ); ++I ) {
					const CEmulatorSession::MX_REGION & rRegion = m_vRegions[I];
					if ( !rRegion.Viewable() ) { continue; }
					MX_SPACE sSpace;
					sSpace.swsName = rRegion.swsName;
					sSpace.ui64First = rRegion.ui64First;
					sSpace.ui64Size = rRegion.Size();
					sSpace.ui32Region = I;
					sSpace.ui32Flags = MX_SF_LIVE | (rRegion.DescribedReadOnly() ? 0 : MX_SF_WRITABLE);
					for ( const auto & pProc : m_vProcessors ) {
						const uint32_t ui32Arch = ArchitectureOf( pProc );
						if ( pProc.ui32Region == I && ui32Arch != MX_DA_UNKNOWN ) {
							sSpace.ui32Architecture = ui32Arch;
							if ( ui32Arch == MX_DA_ARM_A32 ) { sSpace.ui32Model = ModelOf( pProc ); }
							sSpace.ui32Flags |= MX_SF_CODE | MX_SF_CPU_BUS;
							if ( (ui32Arch == MX_DA_2A03 || ui32Arch == MX_DA_6502) && sSpace.ui64First == 0 && sSpace.ui64Size >= 0x10000 ) {
								sSpace.ui64TrustFirst = 0x8000;
								sSpace.ui64TrustEnd = 0x10000;
							}
							break;
						}
					}
					m_vSpaces.push_back( sSpace );
				}
				m_sBaseSpaces = m_vSpaces.size();
				std::vector<MX_VIEW> vViews;
				vViews.swap( m_vViews );
				for ( const auto & vView : vViews ) {
					MX_SPACE sView;
					if ( m_vViews.size() < MX_L_MAX_VIEWS && MakeViewSpace( vView, sView ) ) {
						m_vViews.push_back( vView );
						m_vSpaces.push_back( sView );
					}
				}
				m_swsName = _DEC_WS_1ADE6B73_Emulated_Process;
				for ( const auto & pProc : m_vProcessors ) {
					if ( ArchitectureOf( pProc ) != MX_DA_UNKNOWN && !pProc.swsName.empty() ) {
						m_swsName = pProc.swsName;
						break;
					}
				}
				++m_ui64MapRevision;
				bChanged = true;
			}
			UpdateMaps();
			return bChanged;
		}
		catch ( ... ) {
			m_vSpaces.clear();
			m_vProcessors.clear();
			m_vRegions.clear();
			m_vViews.clear();
			m_sBaseSpaces = 0;
			m_bHaveLayout = false;
			m_bHaveGeneration = false;
			return true;
		}
	}

	/**
	 * Gets the number of banks that can be selected in a space.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns the number of banks of a bank view (1 for other spaces).
	 **/
	uint32_t CDisasmProcessSource::Banks( size_t _sSpace ) const {
		const MX_VIEW * pvView = View( _sSpace );
		const CDisasmBankMap * pbmMap = pvView ? Map( pvView->ui32BusRegion ) : nullptr;
		if ( !pbmMap || pvView->ui32Backing >= m_vRegions.size() ) { return 1; }
		const CDisasmBankMap::MX_HISTORY * phHistory = pbmMap->History( pvView->ui32Backing );
		const uint64_t ui64Size = m_vRegions[pvView->ui32Backing].Size();
		if ( !phHistory || !phHistory->ui64Window || !ui64Size ) { return 1; }
		const uint64_t ui64Banks = ui64Size / phHistory->ui64Window + ((ui64Size % phHistory->ui64Window) ? 1 : 0);
		return uint32_t( std::clamp<uint64_t>( ui64Banks, 1, MX_L_MAX_BANKS ) );
	}

	/**
	 * Gets the selected bank of a space.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns the bank shown by a bank view (0 for other spaces).
	 **/
	uint32_t CDisasmProcessSource::Bank( size_t _sSpace ) const {
		const MX_VIEW * pvView = View( _sSpace );
		return pvView ? std::min( pvView->ui32Bank, Banks( _sSpace ) - 1 ) : 0;
	}

	/**
	 * Selects the bank shown by a bank view.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui32Bank The bank.
	 * \return Returns true if the bank was selected.
	 **/
	bool CDisasmProcessSource::SetBank( size_t _sSpace, uint32_t _ui32Bank ) {
		if ( !View( _sSpace ) ) { return _ui32Bank == 0; }
		if ( _ui32Bank >= Banks( _sSpace ) ) { return false; }
		m_vViews[_sSpace-m_sBaseSpaces].ui32Bank = _ui32Bank;
		return true;
	}

	/**
	 * Gets the bank (mapping) seen at an address.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \return Returns the bank, or MX_SV_NO_BANK if the address has no simple backing.
	 **/
	uint32_t CDisasmProcessSource::BankAt( size_t _sSpace, uint64_t _ui64Address ) const {
		if ( const MX_VIEW * pvView = View( _sSpace ) ) {
			uint64_t ui64Start, ui64Window;
			if ( !ViewWindow( _sSpace, ui64Start, ui64Window ) || _ui64Address < ui64Start || _ui64Address - ui64Start >= ui64Window ) { return MX_SV_NO_BANK; }
			return CDisasmBankMap::BankId( pvView->ui32Backing, uint64_t( Bank( _sSpace ) ) * ui64Window - ui64Start );
		}
		const CDisasmBankMap * pbmMap = _sSpace < m_sBaseSpaces ? Map( m_vSpaces[_sSpace].ui32Region ) : nullptr;
		return pbmMap ? pbmMap->BankAt( _ui64Address ) : uint32_t( MX_SV_NO_BANK );
	}

	/**
	 * Describes the bank seen at an address for the user (such as "PRG-ROM bank 05").
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address.
	 * \param _swsText Receives the text.
	 * \return Returns false if the address has no simple backing.
	 **/
	bool CDisasmProcessSource::BankText( size_t _sSpace, uint64_t _ui64Address, CSecureWString &_swsText ) const {
		_swsText.clear();
		try {
			uint32_t ui32Region = CDisasmBankMap::MX_V_NO_REGION;
			uint64_t ui64Backing = 0, ui64Window = 0;
			if ( const MX_VIEW * pvView = View( _sSpace ) ) {
				uint64_t ui64Start;
				if ( !ViewWindow( _sSpace, ui64Start, ui64Window ) || _ui64Address < ui64Start || _ui64Address - ui64Start >= ui64Window ) { return false; }
				ui32Region = pvView->ui32Backing;
				ui64Backing = uint64_t( Bank( _sSpace ) ) * ui64Window + (_ui64Address - ui64Start);
			}
			else {
				const CDisasmBankMap * pbmMap = _sSpace < m_sBaseSpaces ? Map( m_vSpaces[_sSpace].ui32Region ) : nullptr;
				if ( !pbmMap || !pbmMap->BackingOf( _ui64Address, ui32Region, ui64Backing ) ) { return false; }
				const CDisasmBankMap::MX_HISTORY * phHistory = pbmMap->History( ui32Region );
				if ( phHistory ) { ui64Window = phHistory->ui64Window; }
			}
			_swsText = RegionName( ui32Region );
			if ( ui64Window ) {
				_swsText += CSecureWString( _DEC_WS_29286450__bank_ );
				AppendHex( _swsText, ui64Backing / ui64Window, 2 );
			}
			else {
				_swsText += CSecureWString( _DEC_WS_4694500F__0x );
				AppendHex( _swsText, ui64Backing, 4 );
			}
			return true;
		}
		catch ( ... ) {
			_swsText.clear();
			return false;
		}
	}

	/**
	 * Gets the segments of a space: what is mapped where (when the emulator describes its mappings), the window of a bank view,
	 *	or the whole space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSegments Receives the segments.
	 **/
	void CDisasmProcessSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		try {
			if ( View( _sSpace ) ) {
				uint64_t ui64Start, ui64Window;
				if ( !ViewWindow( _sSpace, ui64Start, ui64Window ) ) { return; }
				MX_SEGMENT sSeg;
				BankText( _sSpace, ui64Start, sSeg.swsName );
				sSeg.ui64First = ui64Start;
				sSeg.ui64Size = ui64Window;
				sSeg.ui32Flags = MX_GF_READ | MX_GF_EXECUTE | MX_GF_CODE | MX_GF_SWITCHABLE;
				sSeg.ui32Bank = Bank( _sSpace );
				_vSegments.push_back( sSeg );
				return;
			}
			const CDisasmBankMap * pbmMap = _sSpace < m_sBaseSpaces ? Map( m_vSpaces[_sSpace].ui32Region ) : nullptr;
			if ( !pbmMap || pbmMap->Spans().empty() ) {
				CDisasmSource::Segments( _sSpace, _vSegments );
				return;
			}
			for ( const auto & sSpan : pbmMap->Spans() ) {
				MX_SEGMENT sSeg;
				sSeg.ui64First = sSpan.ui64First;
				sSeg.ui64Size = sSpan.Size() == UINT64_MAX ? 0 : sSpan.Size();
				if ( sSpan.Backed() ) { BankText( _sSpace, sSpan.ui64First, sSeg.swsName ); }
				else if ( !sSpan.ui32Flags ) { sSeg.swsName = _DEC_WS_DECEA565_Unmapped; }
				else if ( sSpan.ui32Flags & MHSX_EMF_IO ) { sSeg.swsName = _DEC_WS_B2A68129_I_O_registers; }
				else if ( sSpan.ui32Flags & MHSX_EMF_ROM ) { sSeg.swsName = _DEC_WS_EFF54D2B_ROM; }
				else if ( sSpan.ui32Flags & MHSX_EMF_RAM ) { sSeg.swsName = _DEC_WS_717660A5_RAM; }
				else { sSeg.swsName = m_vSpaces[_sSpace].swsName; }
				if ( sSpan.ui32Flags & MHSX_EMF_READ ) { sSeg.ui32Flags |= MX_GF_READ; }
				if ( sSpan.ui32Flags & MHSX_EMF_WRITE ) { sSeg.ui32Flags |= MX_GF_WRITE; }
				if ( sSpan.ui32Flags & MHSX_EMF_EXECUTE ) { sSeg.ui32Flags |= MX_GF_EXECUTE | MX_GF_CODE; }
				else if ( sSpan.ui32Flags ) { sSeg.ui32Flags |= MX_GF_DATA; }
				if ( sSpan.ui32Flags & MHSX_EMF_IO ) { sSeg.ui32Flags |= MX_GF_HARDWARE; }
				sSeg.ui32Bank = pbmMap->BankAt( sSpan.ui64First );
				_vSegments.push_back( sSeg );
			}
		}
		catch ( ... ) { _vSegments.clear(); }
	}

	/**
	 * Reads what is mapped into the code spaces if it may have changed, and makes a bank view for each storage region newly seen
	 *	behind one.
	 **/
	void CDisasmProcessSource::UpdateMaps() {
		if ( !Attached() ) { return; }
		uint64_t ui64Generation = 0;
		const bool bGeneration = m_ppProcess->EmulatedMapGeneration( ui64Generation );
		if ( bGeneration && m_bHaveGeneration && ui64Generation == m_ui64Generation ) { return; }
		bool bChanged = false;
		std::vector<CDisasmBankMap::MX_SPAN> vSpans;
		for ( size_t I = 0; I < m_sBaseSpaces; ++I ) {
			const MX_SPACE & sSpace = m_vSpaces[I];
			if ( !(sSpace.ui32Flags & MX_SF_CODE) ) { continue; }
			if ( !QuerySpans( sSpace, vSpans ) ) {
				auto aIt = m_mMaps.find( sSpace.ui32Region );
				if ( aIt != m_mMaps.end() && aIt->second.ClearSpans() ) { bChanged = true; }
				continue;
			}
			if ( m_mMaps[sSpace.ui32Region].SetSpans( vSpans ) ) { bChanged = true; }
		}
		m_ui64Generation = ui64Generation;
		m_bHaveGeneration = bGeneration;
		if ( bChanged ) { ++m_ui64MapRevision; }

		for ( size_t I = 0; I < m_sBaseSpaces && m_vViews.size() < MX_L_MAX_VIEWS; ++I ) {
			const MX_SPACE & sBus = m_vSpaces[I];
			const CDisasmBankMap * pbmMap = Map( sBus.ui32Region );
			if ( !pbmMap ) { continue; }
			for ( const auto & hHistory : pbmMap->Histories() ) {
				const uint32_t ui32Backing = hHistory.first;
				if ( ui32Backing == sBus.ui32Region || ui32Backing >= m_vRegions.size() || !hHistory.second.ui64Window ) { continue; }
				const CEmulatorSession::MX_REGION & rBacking = m_vRegions[ui32Backing];
				if ( (rBacking.ui32Flags & MHSX_EMF_RAM) && !(rBacking.ui32Flags & MHSX_EMF_ROM) ) { continue; }
				if ( rBacking.Size() <= hHistory.second.ui64Window ) { continue; }
				bool bHave = false;
				for ( const auto & vView : m_vViews ) {
					if ( vView.ui32BusRegion == sBus.ui32Region && vView.ui32Backing == ui32Backing ) {
						bHave = true;
						break;
					}
				}
				if ( bHave ) { continue; }
				MX_VIEW vView;
				vView.ui32BusRegion = sBus.ui32Region;
				vView.ui32Backing = ui32Backing;
				vView.ui64First = hHistory.second.ui64Lo & ~(hHistory.second.ui64Window - 1);
				vView.ui64Last = hHistory.second.ui64Hi;
				uint64_t ui64Backing = 0;
				uint32_t ui32Region = CDisasmBankMap::MX_V_NO_REGION;
				const uint64_t ui64Caret = vView.ui64First;
				if ( pbmMap->BackingOf( ui64Caret, ui32Region, ui64Backing ) && ui32Region == ui32Backing ) {
					vView.ui32Bank = uint32_t( std::min<uint64_t>( ui64Backing / hHistory.second.ui64Window, MX_L_MAX_BANKS - 1 ) );
				}
				MX_SPACE sView;
				if ( !MakeViewSpace( vView, sView ) ) { continue; }
				m_vViews.push_back( vView );
				m_vSpaces.push_back( sView );
				if ( m_vViews.size() >= MX_L_MAX_VIEWS ) { break; }
			}
		}
	}

	/**
	 * Asks the emulator what is mapped into a space.
	 *
	 * \param _sSpace The space.
	 * \param _vSpans Receives the spans, sorted by address.
	 * \return Returns false if the emulator does not describe its mappings.
	 **/
	bool CDisasmProcessSource::QuerySpans( const MX_SPACE &_sSpace, std::vector<CDisasmBankMap::MX_SPAN> &_vSpans ) const {
		_vSpans.clear();
		if ( !_sSpace.ui64Size ) { return false; }
		uint64_t ui64Address = _sSpace.ui64First;
		const uint64_t ui64Last = _sSpace.Last();
		while ( _vSpans.size() < CDisasmBankMap::MX_V_MAX_SPANS ) {
			CEmulatorSession::MX_SPAN sEmu;
			if ( !m_ppProcess->QueryEmulatedMemory( _sSpace.ui32Region, ui64Address, sEmu ) ) { return !_vSpans.empty(); }
			CDisasmBankMap::MX_SPAN sSpan;
			sSpan.ui64First = std::max( sEmu.ui64First, ui64Address );
			sSpan.ui64Last = std::min( sEmu.ui64Last, ui64Last );
			sSpan.ui32Flags = sEmu.ui32Flags;
			if ( sEmu.ui32BackingRegion != MHSX_EMU_NO_REGION && sEmu.ui32Flags ) {
				sSpan.ui32BackingRegion = sEmu.ui32BackingRegion;
				sSpan.ui64BackingAddress = sEmu.ui64BackingAddress + (sSpan.ui64First - sEmu.ui64First);
				if ( sSpan.ui32BackingRegion == _sSpace.ui32Region && sSpan.ui64BackingAddress == sSpan.ui64First ) { sSpan.ui32BackingRegion = CDisasmBankMap::MX_V_NO_REGION; }
			}
			_vSpans.push_back( sSpan );
			if ( sSpan.ui64Last >= ui64Last ) { break; }
			ui64Address = sSpan.ui64Last + 1;
		}
		return true;
	}

	/**
	 * Makes the space of a bank view.
	 *
	 * \param _vView The view.
	 * \param _sSpace Receives the space.
	 * \return Returns false if the bus space or the backing region is gone.
	 **/
	bool CDisasmProcessSource::MakeViewSpace( const MX_VIEW &_vView, MX_SPACE &_sSpace ) const {
		_sSpace = MX_SPACE();
		if ( _vView.ui32Backing >= m_vRegions.size() || _vView.ui64Last < _vView.ui64First ) { return false; }
		const MX_SPACE * psBus = nullptr;
		for ( size_t I = 0; I < m_sBaseSpaces; ++I ) {
			if ( m_vSpaces[I].ui32Region == _vView.ui32BusRegion && (m_vSpaces[I].ui32Flags & MX_SF_CODE) ) {
				psBus = &m_vSpaces[I];
				break;
			}
		}
		if ( !psBus || !psBus->Contains( _vView.ui64First ) || !psBus->Contains( _vView.ui64Last ) ) { return false; }
		_sSpace.swsName = RegionName( _vView.ui32Backing );
		_sSpace.swsName += CSecureWString( _DEC_WS_0F823EE5___by_bank__in_ );
		_sSpace.swsName += psBus->swsName;
		_sSpace.swsName.push_back( L')' );
		_sSpace.ui64First = _vView.ui64First;
		_sSpace.ui64Size = _vView.ui64Last - _vView.ui64First + 1;
		_sSpace.ui32Architecture = psBus->ui32Architecture;
		_sSpace.ui32Model = psBus->ui32Model;
		_sSpace.ui32Flags = MX_SF_CODE | MX_SF_BANKED | MX_SF_BANK_VIEW | (psBus->ui32Flags & MX_SF_CPU_BUS);
		_sSpace.ui32Region = psBus->ui32Region;
		_sSpace.ui64TrustFirst = _sSpace.ui64First;
		_sSpace.ui64TrustEnd = _vView.ui64Last + 1;
		return true;
	}

	/**
	 * Gets the window of a bank view: the size of a bank and the addresses the selected bank is shown at.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Start Receives the first address of the window.
	 * \param _ui64Size Receives the size of a bank.
	 * \return Returns false if the space is not a bank view or its bank size is not known.
	 **/
	bool CDisasmProcessSource::ViewWindow( size_t _sSpace, uint64_t &_ui64Start, uint64_t &_ui64Size ) const {
		_ui64Start = _ui64Size = 0;
		const MX_VIEW * pvView = View( _sSpace );
		const CDisasmBankMap * pbmMap = pvView ? Map( pvView->ui32BusRegion ) : nullptr;
		if ( !pbmMap ) { return false; }
		const CDisasmBankMap::MX_HISTORY * phHistory = pbmMap->History( pvView->ui32Backing );
		if ( !phHistory || !phHistory->ui64Window ) { return false; }
		const uint64_t ui64Window = phHistory->ui64Window;
		if ( pvView->ui64Last - pvView->ui64First < ui64Window - 1 ) { return false; }
		uint64_t ui64Start = pvView->ui64First;
		uint64_t ui64Seen = 0;
		if ( pbmMap->LastSeenAt( pvView->ui32Backing, uint64_t( Bank( _sSpace ) ) * ui64Window, ui64Seen ) &&
			ui64Seen >= pvView->ui64First && ui64Seen <= pvView->ui64Last && pvView->ui64Last - ui64Seen >= ui64Window - 1 ) { ui64Start = ui64Seen; }
		_ui64Start = ui64Start;
		_ui64Size = ui64Window;
		return true;
	}

	/**
	 * Gets the map of a space.
	 *
	 * \param _ui32Region The region of the space.
	 * \return Returns the map of a code space made from a region, or nullptr.
	 **/
	const CDisasmBankMap * CDisasmProcessSource::Map( uint32_t _ui32Region ) const {
		auto aIt = m_mMaps.find( _ui32Region );
		return aIt == m_mMaps.end() ? nullptr : &aIt->second;
	}

	/**
	 * Gets the name of a region.
	 *
	 * \param _ui32Region The region.
	 * \return Returns the name, or a general name.
	 **/
	CSecureWString CDisasmProcessSource::RegionName( uint32_t _ui32Region ) const {
		if ( _ui32Region < m_vRegions.size() && !m_vRegions[_ui32Region].swsName.empty() ) { return m_vRegions[_ui32Region].swsName; }
		CSecureWString swsRet = _DEC_WS_9FB84021_Region_;
		swsRet += CSecureWString( std::to_wstring( _ui32Region ).c_str() );
		return swsRet;
	}

	/**
	 * Appends a number in hexadecimal.
	 *
	 * \param _swsDst The text to append to.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The fewest digits.
	 **/
	void CDisasmProcessSource::AppendHex( CSecureWString &_swsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) {
		wchar_t wcBuffer[16];
		uint32_t ui32Len = 0;
		do {
			const uint32_t ui32Digit = uint32_t( _ui64Value & 0xF );
			wcBuffer[ui32Len++] = wchar_t( ui32Digit < 10 ? L'0' + ui32Digit : L'A' + ui32Digit - 10 );
			_ui64Value >>= 4;
		} while ( _ui64Value && ui32Len < 16 );
		for ( uint32_t I = ui32Len; I < _ui32Digits && I < 16; ++I ) { _swsDst.push_back( L'0' ); }
		while ( ui32Len ) { _swsDst.push_back( wcBuffer[--ui32Len] ); }
	}

	/**
	 * Gets the space a processor sees.
	 *
	 * \param _ui32Processor The processor.
	 * \return Returns the index of the space, or SIZE_MAX if it is not known.
	 **/
	size_t CDisasmProcessSource::ProcessorSpace( uint32_t _ui32Processor ) const {
		if ( _ui32Processor >= m_vProcessors.size() ) { return SIZE_MAX; }
		for ( size_t I = 0; I < m_sBaseSpaces && I < m_vSpaces.size(); ++I ) {
			if ( m_vSpaces[I].ui32Region == m_vProcessors[_ui32Processor].ui32Region ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Reads a register of a processor.
	 *
	 * \param _ui32Processor The processor.
	 * \param _pcName The name of the register.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the register was read.
	 **/
	bool CDisasmProcessSource::ReadRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) const {
		_ui64Value = 0;
		if ( !Attached() || _ui32Processor >= m_vProcessors.size() ) { return false; }
		try {
			return m_ppProcess->ReadEmulatedRegister( _ui32Processor, _pcName, _ui64Value );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the instruction a processor is executing (QueryEmulatedInstruction()).
	 *
	 * \param _ui32Processor The processor.
	 * \param _iInstruction Receives the description.
	 * \return Returns true if the emulator described the instruction.
	 **/
	bool CDisasmProcessSource::QueryInstruction( uint32_t _ui32Processor, MX_INSTRUCTION &_iInstruction ) const {
		_iInstruction = MX_INSTRUCTION();
		if ( !Attached() || _ui32Processor >= m_vProcessors.size() ) { return false; }
		try {
			CEmulatorSession::MX_INSTRUCTION iEmu;
			if ( !m_ppProcess->QueryEmulatedInstruction( _ui32Processor, iEmu ) ) { return false; }
			_iInstruction.ui64Address = iEmu.ui64Address;
			_iInstruction.ui64Cycles = iEmu.ui64Cycles;
			if ( iEmu.ui32Flags & MHSX_EIF_MID_INSTRUCTION ) { _iInstruction.ui32Flags |= MX_IF_MID_INSTRUCTION; }
			if ( iEmu.ui32Flags & MHSX_EIF_INTERRUPT ) { _iInstruction.ui32Flags |= MX_IF_INTERRUPT; }
			if ( iEmu.ui32Flags & MHSX_EIF_RESET ) { _iInstruction.ui32Flags |= MX_IF_RESET; }
			if ( iEmu.ui32Flags & MHSX_EIF_HALTED ) { _iInstruction.ui32Flags |= MX_IF_HALTED; }
			if ( iEmu.ui32Flags & MHSX_EIF_STALLED ) { _iInstruction.ui32Flags |= MX_IF_STALLED; }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Determines whether the process is still in emulation mode.
	 *
	 * \return Returns true if emulated memory can be read.
	 **/
	bool CDisasmProcessSource::Attached() const {
		return m_ppProcess && m_ppProcess->IsEmulated();
	}

	/**
	 * Determines the instruction set of a processor from its type and name.
	 *
	 * \param _pProcessor The processor.
	 * \return Returns an MX_DIS_ARCHITECTURE value, or MX_DA_UNKNOWN.
	 **/
	uint32_t CDisasmProcessSource::ArchitectureOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor ) {
		try {
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_C1353869_6502 ) ) {
				if ( _pProcessor.swsName.find( CSecureWString( _DEC_WS_1715A604_2A0 ) ) != std::wstring::npos ) { return MX_DA_2A03; }
				return MX_DA_6502;
			}
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_6AA85F24_2A03 ) ) { return MX_DA_2A03; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_9121BB65_R5900 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_CA611CA0_EE ) ) { return MX_DA_R5900; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_BB9BDF36_R3000 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_1CD890CD_R3000A ) ||
				_pProcessor.swsType == CSecureWString( _DEC_WS_9C806D63_IOP ) || _pProcessor.swsType == CSecureWString( _DEC_WS_6894C0F4_MIPS_I ) ) { return MX_DA_MIPS_I; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_B6394D56_VU ) || _pProcessor.swsType == CSecureWString( _DEC_WS_766512AD_VU0 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_0162223B_VU1 ) ) { return MX_DA_PS2_VU; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_7465470D_PICA200 ) ) { return MX_DA_PICA200; }
			if ( ModelOf( _pProcessor ) != UINT32_MAX ) { return MX_DA_ARM_A32; }
		}
		catch ( ... ) {}
		return MX_DA_UNKNOWN;
	}

	/**
	 * Determines the ARM model of a processor from its type.
	 *
	 * \param _pProcessor The processor.
	 * \return Returns a CDisasmArm::MX_MODELS value, or UINT32_MAX if the processor is not an ARM.
	 **/
	uint32_t CDisasmProcessSource::ModelOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor ) {
		try {
			const CSecureWString & swsType = _pProcessor.swsType;
			if ( swsType == CSecureWString( _DEC_WS_0EF93C1E_ARM ) || swsType == CSecureWString( _DEC_WS_2D7458D6_ARM11 ) || swsType == CSecureWString( _DEC_WS_C8201BF7_ARM11MPCore ) ||
				swsType == CSecureWString( _DEC_WS_660579AE_ARMv6K ) ) { return CDisasmArm::MX_AM_ARMV6K; }
			if ( swsType == CSecureWString( _DEC_WS_7706A3DA_ARM9 ) || swsType == CSecureWString( _DEC_WS_1BB2193C_ARM946E_S ) || swsType == CSecureWString( _DEC_WS_2AA061C3_ARMv5TE ) ) { return CDisasmArm::MX_AM_ARMV5TE; }
			if ( swsType == CSecureWString( _DEC_WS_90BE8EDD_ARM7 ) || swsType == CSecureWString( _DEC_WS_EDB3ED35_ARM7TDMI ) || swsType == CSecureWString( _DEC_WS_D93B16D9_ARMv4T ) ) { return CDisasmArm::MX_AM_ARMV4T; }
		}
		catch ( ... ) {}
		return UINT32_MAX;
	}


	/**
	 * Determines whether the disassembler recognizes any of an emulator's processors, and whether disassembling what they run is
	 *	quick: every recognized processor is an 8- or 16-bit CPU (up to the 68000) fetching from a region of at most
	 *	MX_L_QUICK_SIZE bytes.
	 *
	 * \param _vProcessors The processors.
	 * \param _vRegions The regions.
	 * \param _bQuick Receives true if disassembling is quick.
	 * \param _ui64CodeSize Receives the total size of the regions the recognized processors fetch from.
	 * \return Returns true if at least one processor is recognized and fetches from a region that can be viewed.
	 **/
	bool CDisasmProcessSource::Recognized( const std::vector<CEmulatorSession::MX_PROCESSOR> &_vProcessors, const std::vector<CEmulatorSession::MX_REGION> &_vRegions,
		bool &_bQuick, uint64_t &_ui64CodeSize ) {
		_bQuick = true;
		_ui64CodeSize = 0;
		bool bAny = false;
		std::vector<uint32_t> vCounted;
		for ( const auto & pProc : _vProcessors ) {
			const uint32_t ui32Arch = ArchitectureOf( pProc );
			if ( ui32Arch == MX_DA_UNKNOWN || pProc.ui32Region >= _vRegions.size() || !_vRegions[pProc.ui32Region].Viewable() ) { continue; }
			bAny = true;
			const bool bSmallCpu = (ui32Arch >= MX_DA_8080 && ui32Arch < MX_DA_68000) || ui32Arch == MX_DA_68000 || ui32Arch == MX_DA_X86_16 || ui32Arch == MX_DA_V30;
			const uint64_t ui64Size = _vRegions[pProc.ui32Region].Size();
			if ( !bSmallCpu || ui64Size > MX_L_QUICK_SIZE ) { _bQuick = false; }
			if ( std::find( vCounted.begin(), vCounted.end(), pProc.ui32Region ) == vCounted.end() ) {
				vCounted.push_back( pProc.ui32Region );
				_ui64CodeSize = (UINT64_MAX - _ui64CodeSize < ui64Size) ? UINT64_MAX : _ui64CodeSize + ui64Size;
			}
		}
		if ( !bAny ) { _bQuick = false; }
		return bAny;
	}


	// == CDisasmMhsProcessAccess.
	/**
	 * Determines whether the process can still be read.
	 *
	 * \return Returns true if a process is open for reading and is not viewed through an emulator.
	 **/
	bool CDisasmMhsProcessAccess::Attached() const {
		return m_ppProcess && m_ppProcess->ProcIsOpened() && m_ppProcess->Readable() && !m_ppProcess->IsEmulated();
	}

	/**
	 * Gets the ID of the process.
	 *
	 * \return Returns the ID.
	 **/
	uint32_t CDisasmMhsProcessAccess::ProcessId() const {
		return m_ppProcess ? uint32_t( m_ppProcess->ProcId() ) : 0;
	}

	/**
	 * Determines whether the process is 32-bit.
	 *
	 * \return Returns true for a 32-bit process.
	 **/
	bool CDisasmMhsProcessAccess::Is32Bit() const {
		return m_ppProcess && m_ppProcess->Is32Bit();
	}

	/**
	 * Gets the name of the process (its file name).
	 *
	 * \return Returns the name.
	 **/
	CSecureWString CDisasmMhsProcessAccess::Name() const {
		CSecureWString swsRet;
		if ( !m_ppProcess ) { return swsRet; }
		try {
			const CSecureWString swsPath = m_ppProcess->QueryProcessImageName();
			for ( wchar_t wcC : swsPath ) {
				if ( wcC == L'\\' || wcC == L'/' ) { swsRet.clear(); }
				else { swsRet.push_back( wcC ); }
			}
		}
		catch ( ... ) { swsRet.clear(); }
		return swsRet;
	}

	/**
	 * Gets the address of the main module (the EXE).
	 *
	 * \return Returns the address, or 0 if it is not known.
	 **/
	uint64_t CDisasmMhsProcessAccess::MainModuleBase() const {
		return m_ppProcess ? m_ppProcess->GetMainModuleBase_PEB() : 0;
	}

	/**
	 * Lists the loaded modules.
	 *
	 * \param _vModules Receives the modules.
	 * \return Returns false if the modules could not be listed.
	 **/
	bool CDisasmMhsProcessAccess::Modules( std::vector<CDisasmNativeSource::MX_MODULE> &_vModules ) const {
		_vModules.clear();
		if ( !Attached() ) { return false; }
		try {
			std::map<CProcess::MX_ADDRESS_RANGE, MODULEENTRY32W> mModules;
			if ( !CProcess::GatherStaticAddressRangesByPid( m_ppProcess->ProcId(), mModules ) ) { return false; }
			for ( const auto & mEntry : mModules ) {
				CDisasmNativeSource::MX_MODULE mModule;
				mModule.ui64Base = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(mEntry.second.modBaseAddr));
				mModule.ui64Size = mEntry.second.modBaseSize;
				mModule.swsName = mEntry.second.szModule;
				mModule.swsPath = mEntry.second.szExePath;
				_vModules.push_back( mModule );
			}
			return true;
		}
		catch ( ... ) {
			_vModules.clear();
			return false;
		}
	}

	/**
	 * Reads memory.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes read from the start (fewer at the first page that cannot be read).
	 **/
	size_t CDisasmMhsProcessAccess::Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || !_sSize || !Attached() ) { return 0; }
		try {
			SIZE_T stRead = 0;
			if ( m_ppProcess->ReadProcessMemory( _ui64Address, _pui8Dst, _sSize, &stRead ) && stRead == _sSize ) { return _sSize; }
			std::vector<uint8_t> vAvail( _sSize );
			if ( !m_ppProcess->ReadWithAvailability( _ui64Address, _pui8Dst, _sSize, vAvail.data() ) ) { return 0; }
			size_t sGot = 0;
			while ( sGot < _sSize && vAvail[sGot] ) { ++sGot; }
			return sGot;
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Determines whether memory can be written.
	 *
	 * \return Returns true if the process is open.
	 **/
	bool CDisasmMhsProcessAccess::Writable() const {
		return Attached();
	}

	/**
	 * Writes memory, making read-only pages writable for the moment.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Src The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CDisasmMhsProcessAccess::Write( uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || !_sSize || !Attached() ) { return 0; }
		try {
			std::vector<CProcess::MX_PROT_RANGE> vOld;
			const bool bProtected = m_ppProcess->SetWriteableRanges( _ui64Address, _sSize, vOld );
			SIZE_T stWritten = 0;
			const bool bOk = m_ppProcess->WriteProcessMemory( _ui64Address, _pui8Src, _sSize, &stWritten );
			if ( bProtected ) { m_ppProcess->RestoreProtectRanges( vOld ); }
			return bOk ? size_t( std::min<SIZE_T>( stWritten, _sSize ) ) : 0;
		}
		catch ( ... ) { return 0; }
	}

}	// namespace mx
