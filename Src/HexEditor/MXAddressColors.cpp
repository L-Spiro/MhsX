#include "MXAddressColors.h"

#include <algorithm>
#include <queue>

namespace mx {

	// == Functions.
	/**
	 * Replaces the ranges of a layer.
	 *
	 * \param _lLayer The layer.
	 * \param _vRanges The ranges; later ones are drawn over earlier ones.
	 * \return Returns false if memory ran out (the layer is then empty).
	 **/
	bool CAddressColors::SetLayer( MX_LAYERS _lLayer, const std::vector<MX_RANGE> &_vRanges ) {
		if ( _lLayer >= MX_L_TOTAL ) { return false; }
		std::vector<MX_SEGMENT> & vSegs = m_vLayers[_lLayer];
		vSegs.clear();
		try {
			std::vector<size_t> vOrder;
			vOrder.reserve( _vRanges.size() );
			for ( size_t I = 0; I < _vRanges.size(); ++I ) {
				if ( _vRanges[I].ui64Size && (_vRanges[I].bFore || _vRanges[I].bBack) ) { vOrder.push_back( I ); }
			}
			std::stable_sort( vOrder.begin(), vOrder.end(), [&]( size_t _sA, size_t _sB ) { return _vRanges[_sA].ui64Start < _vRanges[_sB].ui64Start; } );
			auto fEnd = [&]( size_t _sIdx ) {
				const MX_RANGE & rThis = _vRanges[_sIdx];
				return (UINT64_MAX - rThis.ui64Start < rThis.ui64Size) ? UINT64_MAX : rThis.ui64Start + rThis.ui64Size;
			};

			std::priority_queue<size_t> pqActive;
			size_t sNext = 0;
			uint64_t ui64Pos = 0;
			while ( sNext < vOrder.size() || !pqActive.empty() ) {
				if ( pqActive.empty() ) { ui64Pos = std::max( ui64Pos, _vRanges[vOrder[sNext]].ui64Start ); }
				while ( sNext < vOrder.size() && _vRanges[vOrder[sNext]].ui64Start <= ui64Pos ) {
					if ( fEnd( vOrder[sNext] ) > ui64Pos ) { pqActive.push( vOrder[sNext] ); }
					++sNext;
				}
				while ( !pqActive.empty() && fEnd( pqActive.top() ) <= ui64Pos ) { pqActive.pop(); }
				if ( pqActive.empty() ) { continue; }

				const size_t sTop = pqActive.top();
				uint64_t ui64Stop = fEnd( sTop );
				if ( sNext < vOrder.size() ) { ui64Stop = std::min( ui64Stop, _vRanges[vOrder[sNext]].ui64Start ); }
				if ( ui64Stop <= ui64Pos ) { break; }

				const MX_RANGE & rTop = _vRanges[sTop];
				if ( vSegs.size() && vSegs.back().ui64End == ui64Pos &&
					vSegs.back().bFore == rTop.bFore && vSegs.back().bBack == rTop.bBack &&
					vSegs.back().crFore == rTop.crFore && vSegs.back().crBack == rTop.crBack &&
					vSegs.back().pcrFore == rTop.pcrFore && vSegs.back().pcrBack == rTop.pcrBack ) {
					vSegs.back().ui64End = ui64Stop;
				}
				else {
					MX_SEGMENT sSeg;
					sSeg.ui64Start = ui64Pos;
					sSeg.ui64End = ui64Stop;
					sSeg.crFore = rTop.crFore;
					sSeg.crBack = rTop.crBack;
					sSeg.pcrFore = rTop.pcrFore;
					sSeg.pcrBack = rTop.pcrBack;
					sSeg.bFore = rTop.bFore;
					sSeg.bBack = rTop.bBack;
					vSegs.push_back( sSeg );
				}
				if ( ui64Stop == UINT64_MAX ) { break; }
				ui64Pos = ui64Stop;
			}
		}
		catch ( ... ) {
			vSegs.clear();
			vSegs.shrink_to_fit();
			return false;
		}
		return true;
	}

	/**
	 * Removes the ranges of a layer.
	 *
	 * \param _lLayer The layer.
	 **/
	void CAddressColors::ClearLayer( MX_LAYERS _lLayer ) {
		if ( _lLayer >= MX_L_TOTAL ) { return; }
		m_vLayers[_lLayer].clear();
		m_vLayers[_lLayer].shrink_to_fit();
	}

	/**
	 * Gets the colors of an address.  The top-most layer that gives a text color gives the text color, and the top-most layer
	 *	that gives a background color gives the background color.
	 *
	 * \param _ui64Address The address.
	 * \param _crFore Receives the text color if _bFore is set to true.
	 * \param _bFore Receives true if an address range gives a text color.
	 * \param _crBack Receives the background color if _bBack is set to true.
	 * \param _bBack Receives true if an address range gives a background color.
	 * \return Returns true if any range covers the address.
	 **/
	bool CAddressColors::GetColors( uint64_t _ui64Address, COLORREF &_crFore, bool &_bFore, COLORREF &_crBack, bool &_bBack ) const {
		_bFore = _bBack = false;
		bool bAny = false;
		for ( size_t I = MX_L_TOTAL; I--; ) {
			const MX_SEGMENT * psSeg = Find( static_cast<MX_LAYERS>(I), _ui64Address );
			if ( !psSeg ) { continue; }
			bAny = true;
			if ( !_bFore && (*psSeg).bFore ) {
				const COLORREF crThis = (*psSeg).pcrFore ? (*(*psSeg).pcrFore) : (*psSeg).crFore;
				if ( !(*psSeg).pcrFore || (crThis >> 24) ) {
					_crFore = crThis;
					_bFore = true;
				}
			}
			if ( !_bBack && (*psSeg).bBack ) {
				const COLORREF crThis = (*psSeg).pcrBack ? (*(*psSeg).pcrBack) : (*psSeg).crBack;
				if ( !(*psSeg).pcrBack || (crThis >> 24) ) {
					_crBack = crThis;
					_bBack = true;
				}
			}
			if ( _bFore && _bBack ) { break; }
		}
		return bAny;
	}

	/**
	 * Determines whether any layer has ranges.
	 *
	 * \return Returns true if there are no colored ranges.
	 **/
	bool CAddressColors::Empty() const {
		for ( size_t I = 0; I < MX_L_TOTAL; ++I ) {
			if ( !m_vLayers[I].empty() ) { return false; }
		}
		return true;
	}

	/**
	 * Finds the segment of a layer that covers an address.
	 *
	 * \param _lLayer The layer.
	 * \param _ui64Address The address.
	 * \return Returns the segment or nullptr.
	 **/
	const CAddressColors::MX_SEGMENT * CAddressColors::Find( MX_LAYERS _lLayer, uint64_t _ui64Address ) const {
		const std::vector<MX_SEGMENT> & vSegs = m_vLayers[_lLayer];
		if ( vSegs.empty() ) { return nullptr; }
		auto aIt = std::upper_bound( vSegs.begin(), vSegs.end(), _ui64Address, []( uint64_t _ui64Addr, const MX_SEGMENT &_sSeg ) { return _ui64Addr < _sSeg.ui64Start; } );
		if ( aIt == vSegs.begin() ) { return nullptr; }
		--aIt;
		return _ui64Address < (*aIt).ui64End ? &(*aIt) : nullptr;
	}

}	// namespace mx
