#include "MXSearchResultBase.h"

#include <algorithm>


namespace mx {

	CSearchResultBase::CSearchResultBase() {
	}
	CSearchResultBase::~CSearchResultBase() {
	}

	// == Functions.
	/**
	 * Sets the regions of the results (in emulation mode) and the layout of the address space they were made in.
	 *
	 * \param _vRuns The runs, in result order, which are moved into this object.  Their counts must add up to TotalResults(), or the
	 *	results are left without regions.
	 * \param _ui64SpaceKey The CProcess::SearchSpaceKey() of the address space the results were made in.
	 **/
	void CSearchResultBase::SetRegionRuns( std::vector<MX_REGION_RUN> &_vRuns, uint64_t _ui64SpaceKey ) {
		m_ui64SpaceKey = _ui64SpaceKey;
		m_vRegionRuns.clear();
		m_vRunStarts.clear();
		try {
			uint64_t ui64Total = 0;
			std::vector<uint64_t> vStarts;
			vStarts.reserve( _vRuns.size() );
			for ( const auto & rrRun : _vRuns ) {
				if ( !rrRun.ui64Count || UINT64_MAX - ui64Total < rrRun.ui64Count ) { return; }
				vStarts.push_back( ui64Total );
				ui64Total += rrRun.ui64Count;
			}
			if ( ui64Total != TotalResults() ) { return; }
			m_vRegionRuns.swap( _vRuns );
			m_vRunStarts.swap( vStarts );
		}
		catch ( ... ) {
			m_vRegionRuns.clear();
			m_vRunStarts.clear();
		}
	}

	/**
	 * Copies the regions and layout key of other results with the same addresses in the same order.
	 *
	 * \param _srbOther The results to copy.
	 * \return Returns true if the regions were copied.
	 **/
	bool CSearchResultBase::CopyRegionRuns( const CSearchResultBase &_srbOther ) {
		try {
			std::vector<MX_REGION_RUN> vRuns = _srbOther.m_vRegionRuns;
			SetRegionRuns( vRuns, _srbOther.m_ui64SpaceKey );
			return HasRegions() == _srbOther.HasRegions();
		}
		catch ( ... ) {
			m_vRegionRuns.clear();
			m_vRunStarts.clear();
			m_ui64SpaceKey = _srbOther.m_ui64SpaceKey;
			return false;
		}
	}

	/**
	 * Gets the region of a result and its address in that region.
	 *
	 * \param _ui64Index The index of the result.
	 * \param _ui64Address The address of the result.
	 * \param _ui32Region Receives the region, or MX_NO_REGION.
	 * \param _ui64RegionAddress Receives the address in the region (_ui64Address when there is no region).
	 * \return Returns true if the result is in a region.
	 **/
	bool CSearchResultBase::RegionOf( uint64_t _ui64Index, uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64RegionAddress ) const {
		_ui32Region = MX_NO_REGION;
		_ui64RegionAddress = _ui64Address;
		if ( m_vRunStarts.empty() ) { return false; }
		auto aIt = std::upper_bound( m_vRunStarts.begin(), m_vRunStarts.end(), _ui64Index );
		if ( aIt == m_vRunStarts.begin() ) { return false; }
		const size_t sRun = size_t( (aIt - m_vRunStarts.begin()) - 1 );
		const MX_REGION_RUN & rrRun = m_vRegionRuns[sRun];
		if ( _ui64Index - m_vRunStarts[sRun] >= rrRun.ui64Count ) { return false; }
		if ( rrRun.ui32Region == MX_NO_REGION ) { return false; }
		_ui32Region = rrRun.ui32Region;
		_ui64RegionAddress = _ui64Address - rrRun.ui64Base;
		return true;
	}

	/**
	 * Gets the number of bytes SaveRegions() writes.
	 *
	 * \return Returns the number of bytes SaveRegions() writes.
	 **/
	uint64_t CSearchResultBase::RegionsSaveSize() const {
		return sizeof( uint64_t ) * 2 + uint64_t( m_vRegionRuns.size() ) * (sizeof( uint64_t ) * 2 + sizeof( uint32_t ));
	}

	/**
	 * Writes the regions and layout key to a backup stream.
	 *
	 * \param _srsStream The stream, opened for writing.
	 * \return Returns true if the regions were written.
	 **/
	bool CSearchResultBase::SaveRegions( CSearchResultStream &_srsStream ) const {
		const uint64_t ui64Runs = m_vRegionRuns.size();
		if ( !_srsStream.WriteValue( m_ui64SpaceKey ) || !_srsStream.WriteValue( ui64Runs ) ) { return false; }
		for ( const auto & rrRun : m_vRegionRuns ) {
			if ( !_srsStream.WriteValue( rrRun.ui64Count ) || !_srsStream.WriteValue( rrRun.ui64Base ) || !_srsStream.WriteValue( rrRun.ui32Region ) ) { return false; }
		}
		return true;
	}

	/**
	 * Reads regions written by SaveRegions().  Call after LoadFromFile(), since the runs are checked against TotalResults().
	 *
	 * \param _srsStream The stream, opened for reading and positioned at the regions.
	 * \return Returns true if the regions were read.
	 **/
	bool CSearchResultBase::LoadRegions( CSearchResultStream &_srsStream ) {
		m_vRegionRuns.clear();
		m_vRunStarts.clear();
		m_ui64SpaceKey = 0;
		try {
			uint64_t ui64Key = 0, ui64Runs = 0;
			if ( !_srsStream.ReadValue( ui64Key ) || !_srsStream.ReadValue( ui64Runs ) ) { return false; }
			if ( ui64Runs > TotalResults() ) { return false; }
			std::vector<MX_REGION_RUN> vRuns;
			vRuns.resize( size_t( ui64Runs ) );
			for ( auto & rrRun : vRuns ) {
				if ( !_srsStream.ReadValue( rrRun.ui64Count ) || !_srsStream.ReadValue( rrRun.ui64Base ) || !_srsStream.ReadValue( rrRun.ui32Region ) ) { return false; }
			}
			SetRegionRuns( vRuns, ui64Key );
			return HasRegions() == (ui64Runs != 0);
		}
		catch ( ... ) { return false; }
	}

}	// namespace mx
