#include "MXDisasmBankMap.h"

#include <algorithm>


namespace mx {

	// == Functions.
	/**
	 * Replaces the spans with what is mapped now and remembers what was seen.
	 *
	 * \param _vSpans The spans, sorted by address and not overlapping.
	 * \return Returns true if the spans changed.
	 **/
	bool CDisasmBankMap::SetSpans( const std::vector<MX_SPAN> &_vSpans ) {
		try {
			std::vector<MX_SPAN> vNew;
			vNew.reserve( std::min<size_t>( _vSpans.size(), MX_V_MAX_SPANS ) );
			for ( const auto & sSpan : _vSpans ) {
				if ( vNew.size() >= MX_V_MAX_SPANS ) { break; }
				if ( sSpan.ui64Last < sSpan.ui64First ) { continue; }
				if ( vNew.size() && sSpan.ui64First <= vNew.back().ui64Last ) { continue; }
				vNew.push_back( sSpan );
			}
			++m_ui64Clock;
			for ( const auto & sSpan : vNew ) { Remember( sSpan ); }
			if ( vNew == m_vSpans ) { return false; }
			m_vSpans = std::move( vNew );
			return true;
		}
		catch ( ... ) { return ClearSpans(); }
	}

	/**
	 * Forgets the spans (keeping what was seen).
	 *
	 * \return Returns true if there were spans.
	 **/
	bool CDisasmBankMap::ClearSpans() {
		const bool bHad = !m_vSpans.empty();
		m_vSpans.clear();
		return bHad;
	}

	/**
	 * Finds the span containing an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the span, or nullptr.
	 **/
	const CDisasmBankMap::MX_SPAN * CDisasmBankMap::SpanAt( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vSpans.begin(), m_vSpans.end(), _ui64Address, []( uint64_t _ui64A, const MX_SPAN &_sS ) { return _ui64A < _sS.ui64First; } );
		if ( aIt == m_vSpans.begin() ) { return nullptr; }
		--aIt;
		return _ui64Address <= aIt->ui64Last ? &(*aIt) : nullptr;
	}

	/**
	 * Gets the bank (mapping) seen at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the bank number, or CDisasmSource::MX_SV_NO_BANK if the address has no simple backing.
	 **/
	uint32_t CDisasmBankMap::BankAt( uint64_t _ui64Address ) const {
		const MX_SPAN * psSpan = SpanAt( _ui64Address );
		if ( !psSpan || !psSpan->Backed() ) { return CDisasmSource::MX_SV_NO_BANK; }
		return BankId( psSpan->ui32BackingRegion, psSpan->ui64BackingAddress - psSpan->ui64First );
	}

	/**
	 * Finds the backing storage of an address.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Region Receives the backing region.
	 * \param _ui64Backing Receives the backing address.
	 * \return Returns true if the address has a simple backing.
	 **/
	bool CDisasmBankMap::BackingOf( uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64Backing ) const {
		const MX_SPAN * psSpan = SpanAt( _ui64Address );
		if ( !psSpan || !psSpan->Backed() ) {
			_ui32Region = MX_V_NO_REGION;
			_ui64Backing = 0;
			return false;
		}
		_ui32Region = psSpan->ui32BackingRegion;
		_ui64Backing = psSpan->ui64BackingAddress + (_ui64Address - psSpan->ui64First);
		return true;
	}

	/**
	 * Gets what has been seen of a backing region.
	 *
	 * \param _ui32Region The backing region.
	 * \return Returns the history, or nullptr if the region was never seen.
	 **/
	const CDisasmBankMap::MX_HISTORY * CDisasmBankMap::History( uint32_t _ui32Region ) const {
		auto aIt = m_mHistory.find( _ui32Region );
		return aIt == m_mHistory.end() ? nullptr : &aIt->second;
	}

	/**
	 * Finds where a backing address was last seen mapped.
	 *
	 * \param _ui32Region The backing region.
	 * \param _ui64Backing The backing address.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the backing address was seen.
	 **/
	bool CDisasmBankMap::LastSeenAt( uint32_t _ui32Region, uint64_t _ui64Backing, uint64_t &_ui64Address ) const {
		const MX_HISTORY * phHistory = History( _ui32Region );
		if ( !phHistory ) { return false; }
		const MX_SEEN * psBest = nullptr;
		for ( const auto & sSeen : phHistory->vSeen ) {
			if ( _ui64Backing < sSeen.ui64Backing || _ui64Backing - sSeen.ui64Backing >= sSeen.ui64Size ) { continue; }
			if ( !psBest || sSeen.ui64When > psBest->ui64When ) { psBest = &sSeen; }
		}
		if ( !psBest ) { return false; }
		_ui64Address = psBest->ui64Address + (_ui64Backing - psBest->ui64Backing);
		return true;
	}

	/**
	 * Gets the bank number of a mapping.
	 *
	 * \param _ui32Region The backing region.
	 * \param _ui64Delta The backing address minus the address (modulo 2^64).
	 * \return Returns the bank number (never CDisasmSource::MX_SV_NO_BANK).
	 **/
	uint32_t CDisasmBankMap::BankId( uint32_t _ui32Region, uint64_t _ui64Delta ) {
		const uint32_t ui32Id = ((_ui32Region & 0xFFU) << 24) | uint32_t( (_ui64Delta >> 8) & 0xFFFFFFULL );
		return ui32Id == CDisasmSource::MX_SV_NO_BANK ? ui32Id - 1 : ui32Id;
	}

	/**
	 * Gets the largest power of 2 not above a value.
	 *
	 * \param _ui64Value The value (at least 1).
	 * \return Returns the power of 2.
	 **/
	uint64_t CDisasmBankMap::FloorPow2( uint64_t _ui64Value ) {
		if ( !_ui64Value ) { return 1; }
		uint64_t ui64Ret = 1ULL << 63;
		while ( !(ui64Ret & _ui64Value) ) { ui64Ret >>= 1; }
		return ui64Ret;
	}

	/**
	 * Remembers a backed span.
	 *
	 * \param _sSpan The span.
	 **/
	void CDisasmBankMap::Remember( const MX_SPAN &_sSpan ) {
		if ( !_sSpan.Backed() ) { return; }
		const uint64_t ui64Size = _sSpan.Size();
		if ( ui64Size == UINT64_MAX || ui64Size < MX_V_MIN_WINDOW ) { return; }
		MX_HISTORY & hHistory = m_mHistory[_sSpan.ui32BackingRegion];
		hHistory.ui64Lo = std::min( hHistory.ui64Lo, _sSpan.ui64First );
		hHistory.ui64Hi = std::max( hHistory.ui64Hi, _sSpan.ui64Last );
		const uint64_t ui64Window = std::min( { FloorPow2( ui64Size ), LowBit( _sSpan.ui64BackingAddress ), LowBit( _sSpan.ui64First ) } );
		if ( ui64Window >= MX_V_MIN_WINDOW ) {
			hHistory.ui64Window = hHistory.ui64Window ? std::min( hHistory.ui64Window, ui64Window ) : ui64Window;
		}
		for ( auto & sSeen : hHistory.vSeen ) {
			if ( sSeen.ui64Backing == _sSpan.ui64BackingAddress && sSeen.ui64Address == _sSpan.ui64First && sSeen.ui64Size == ui64Size ) {
				sSeen.ui64When = m_ui64Clock;
				return;
			}
		}
		if ( hHistory.vSeen.size() >= MX_V_MAX_SEEN ) {
			auto aOldest = std::min_element( hHistory.vSeen.begin(), hHistory.vSeen.end(), []( const MX_SEEN &_sA, const MX_SEEN &_sB ) { return _sA.ui64When < _sB.ui64When; } );
			hHistory.vSeen.erase( aOldest );
		}
		MX_SEEN sSeen;
		sSeen.ui64Backing = _sSpan.ui64BackingAddress;
		sSeen.ui64Address = _sSpan.ui64First;
		sSeen.ui64Size = ui64Size;
		sSeen.ui64When = m_ui64Clock;
		hHistory.vSeen.push_back( sSeen );
	}

}	// namespace mx
