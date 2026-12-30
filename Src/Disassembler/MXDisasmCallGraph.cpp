#include "MXDisasmCallGraph.h"

#include <algorithm>


namespace mx {

	// == Functions.
	/**
	 * Finds every call of an analysis.
	 *
	 * \param _daAnalysis The analysis.
	 * \return Returns false if memory ran out.
	 **/
	bool CDisasmCallGraph::Build( const CDisasmAnalysis &_daAnalysis ) {
		Clear();
		try {
			struct MX_RAW {
				uint64_t													ui64Site;
				uint64_t													ui64To;
				uint32_t													ui32From;
				uint32_t													ui32To;
				uint8_t														ui8Kind;
			};
			const auto & vFuncs = _daAnalysis.Functions();
			m_ui32Functions = uint32_t( vFuncs.size() );
			std::vector<MX_RAW> vRaw;
			for ( const auto & xRef : _daAnalysis.Xrefs() ) {
				uint8_t ui8Kind;
				switch ( xRef.ui8Kind ) {
					case CDisasmAnalysis::MX_XK_CALL : { ui8Kind = MX_CK_CALL; break; }
					case CDisasmAnalysis::MX_XK_TAIL_CALL : {}
					case CDisasmAnalysis::MX_XK_INDIRECT : { ui8Kind = MX_CK_TAIL; break; }
					case CDisasmAnalysis::MX_XK_POINTER : {
						if ( !(_daAnalysis.Flags( xRef.ui64To ) & CDisasmAnalysis::MX_F_POINTER) ) { continue; }
						ui8Kind = MX_CK_POINTER;
						break;
					}
					default : { continue; }
				}
				const uint32_t ui32From = _daAnalysis.FunctionAt( xRef.ui64From );
				if ( ui32From == CDisasmAnalysis::MX_AV_NO_FUNCTION || ui32From >= m_ui32Functions ) { continue; }
				MX_RAW rRaw;
				rRaw.ui64Site = xRef.ui64From;
				rRaw.ui64To = xRef.ui64To;
				rRaw.ui32From = ui32From;
				rRaw.ui32To = UINT32_MAX;
				rRaw.ui8Kind = ui8Kind;
				if ( ui8Kind != MX_CK_POINTER ) {
					const uint32_t ui32To = _daAnalysis.FunctionStartingAt( xRef.ui64To );
					if ( ui32To != CDisasmAnalysis::MX_AV_NO_FUNCTION && ui32To < m_ui32Functions ) {
						if ( ui8Kind == MX_CK_TAIL && ui32To == ui32From ) { continue; }
						rRaw.ui32To = ui32To;
					}
					else if ( ui8Kind != MX_CK_CALL ) { continue; }
				}
				if ( rRaw.ui32To == UINT32_MAX ) { m_vOutside.push_back( xRef.ui64To ); }
				vRaw.push_back( rRaw );
			}
			std::sort( m_vOutside.begin(), m_vOutside.end() );
			m_vOutside.erase( std::unique( m_vOutside.begin(), m_vOutside.end() ), m_vOutside.end() );
			const size_t sNodes = size_t( m_ui32Functions ) + m_vOutside.size();
			m_vCallees.resize( sNodes );
			m_vCallers.resize( sNodes );
			for ( const auto & rRaw : vRaw ) {
				uint32_t ui32To = rRaw.ui32To;
				if ( ui32To == UINT32_MAX ) {
					const auto aIt = std::lower_bound( m_vOutside.begin(), m_vOutside.end(), rRaw.ui64To );
					if ( aIt == m_vOutside.end() || (*aIt) != rRaw.ui64To ) { continue; }
					ui32To = m_ui32Functions + uint32_t( aIt - m_vOutside.begin() );
				}
				AddCall( m_vCallees[rRaw.ui32From], ui32To, rRaw.ui64Site, rRaw.ui8Kind );
				AddCall( m_vCallers[ui32To], rRaw.ui32From, rRaw.ui64Site, rRaw.ui8Kind );
			}
			return true;
		}
		catch ( ... ) {
			Clear();
			return false;
		}
	}

	/**
	 * Forgets every call.
	 **/
	void CDisasmCallGraph::Clear() {
		m_ui32Functions = 0;
		m_vOutside.clear();
		m_vCallees.clear();
		m_vCallers.clear();
	}

	/**
	 * Gets the address of a node.
	 *
	 * \param _daAnalysis The analysis the calls were found in.
	 * \param _ui32Node The node.
	 * \return Returns the start of the function, or the outside address.
	 **/
	uint64_t CDisasmCallGraph::Address( const CDisasmAnalysis &_daAnalysis, uint32_t _ui32Node ) const {
		if ( _ui32Node < m_ui32Functions ) { return _ui32Node < _daAnalysis.Functions().size() ? _daAnalysis.Functions()[_ui32Node].ui64Start : 0; }
		const size_t sOutside = size_t( _ui32Node - m_ui32Functions );
		return sOutside < m_vOutside.size() ? m_vOutside[sOutside] : 0;
	}

	/**
	 * Gets the calls a node makes, sorted by the node called.
	 *
	 * \param _ui32Node The node.
	 * \return Returns the calls.
	 **/
	const std::vector<CDisasmCallGraph::MX_CALL> & CDisasmCallGraph::Callees( uint32_t _ui32Node ) const {
		static const std::vector<MX_CALL> vNone;
		return _ui32Node < m_vCallees.size() ? m_vCallees[_ui32Node] : vNone;
	}

	/**
	 * Gets the calls made to a node, sorted by the calling node.
	 *
	 * \param _ui32Node The node.
	 * \return Returns the calls (MX_CALL::ui32Node is the caller).
	 **/
	const std::vector<CDisasmCallGraph::MX_CALL> & CDisasmCallGraph::Callers( uint32_t _ui32Node ) const {
		static const std::vector<MX_CALL> vNone;
		return _ui32Node < m_vCallers.size() ? m_vCallers[_ui32Node] : vNone;
	}

	/**
	 * Gets the neighborhood of a node: its callers and callees to some depth, and every call between them.
	 *
	 * \param _ui32Center The node in the center.
	 * \param _oOptions What to include.
	 * \param _vNodes Receives the nodes (the center first).
	 * \param _vEdges Receives the calls between the nodes.
	 * \return Returns false if the center is not a node or memory ran out.
	 **/
	bool CDisasmCallGraph::Neighborhood( uint32_t _ui32Center, const MX_OPTIONS &_oOptions, std::vector<MX_GRAPH_NODE> &_vNodes, std::vector<MX_GRAPH_EDGE> &_vEdges ) const {
		_vNodes.clear();
		_vEdges.clear();
		if ( _ui32Center >= Nodes() ) { return false; }
		try {
			const size_t sMax = std::clamp<size_t>( _oOptions.ui32MaxNodes, 1, MX_CL_MAX_NODES );
			const uint32_t ui32Down = std::min<uint32_t>( _oOptions.ui32CalleeDepth, MX_CL_MAX_DEPTH );
			const uint32_t ui32Up = std::min<uint32_t>( _oOptions.ui32CallerDepth, MX_CL_MAX_DEPTH );
			std::vector<uint32_t> vIndex( Nodes(), UINT32_MAX );
			auto fShown = [&]( uint32_t _ui32Node ) { return _oOptions.bOutside || IsFunction( _ui32Node ); };
			MX_GRAPH_NODE gnCenter;
			gnCenter.ui32Node = _ui32Center;
			_vNodes.push_back( gnCenter );
			vIndex[_ui32Center] = 0;
			for ( int iDir = 0; iDir < 2; ++iDir ) {
				const bool bDown = iDir == 0;
				const uint32_t ui32Depth = bDown ? ui32Down : ui32Up;
				std::vector<uint32_t> vFrontier( 1, _ui32Center ), vNext;
				for ( uint32_t D = 1; D <= ui32Depth && !vFrontier.empty(); ++D ) {
					vNext.clear();
					for ( uint32_t ui32Node : vFrontier ) {
						for ( const auto & cCall : (bDown ? Callees( ui32Node ) : Callers( ui32Node )) ) {
							if ( !fShown( cCall.ui32Node ) || vIndex[cCall.ui32Node] != UINT32_MAX ) { continue; }
							if ( _vNodes.size() >= sMax ) { break; }
							MX_GRAPH_NODE gnNode;
							gnNode.ui32Node = cCall.ui32Node;
							gnNode.i32Depth = bDown ? int32_t( D ) : -int32_t( D );
							vIndex[cCall.ui32Node] = uint32_t( _vNodes.size() );
							_vNodes.push_back( gnNode );
							vNext.push_back( cCall.ui32Node );
						}
					}
					vFrontier.swap( vNext );
				}
			}
			for ( auto & gnNode : _vNodes ) {
				if ( gnNode.i32Depth >= 0 ) {
					for ( const auto & cCall : Callees( gnNode.ui32Node ) ) {
						if ( fShown( cCall.ui32Node ) && vIndex[cCall.ui32Node] == UINT32_MAX ) {
							gnNode.bMore = true;
							break;
						}
					}
				}
				if ( gnNode.i32Depth <= 0 && !gnNode.bMore ) {
					for ( const auto & cCall : Callers( gnNode.ui32Node ) ) {
						if ( vIndex[cCall.ui32Node] == UINT32_MAX ) {
							gnNode.bMore = true;
							break;
						}
					}
				}
			}
			for ( uint32_t I = 0; I < uint32_t( _vNodes.size() ) && _vEdges.size() < MX_CL_MAX_EDGES; ++I ) {
				for ( const auto & cCall : Callees( _vNodes[I].ui32Node ) ) {
					const uint32_t ui32To = vIndex[cCall.ui32Node];
					if ( ui32To == UINT32_MAX ) { continue; }
					if ( _vEdges.size() >= MX_CL_MAX_EDGES ) { break; }
					MX_GRAPH_EDGE geEdge;
					geEdge.ui32From = I;
					geEdge.ui32To = ui32To;
					geEdge.ui32Count = cCall.ui32Count;
					geEdge.ui8Kind = cCall.ui8Kind;
					_vEdges.push_back( geEdge );
				}
			}
			return true;
		}
		catch ( ... ) {
			_vNodes.clear();
			_vEdges.clear();
			return false;
		}
	}

	/**
	 * Adds a call to a sorted list of calls, or counts it if the list already has a call to the same node.
	 *
	 * \param _vCalls The list.
	 * \param _ui32Node The other node.
	 * \param _ui64Site The place that makes the call.
	 * \param _ui8Kind The MX_CALL_KINDS value.
	 **/
	void CDisasmCallGraph::AddCall( std::vector<MX_CALL> &_vCalls, uint32_t _ui32Node, uint64_t _ui64Site, uint8_t _ui8Kind ) {
		auto aIt = std::lower_bound( _vCalls.begin(), _vCalls.end(), _ui32Node, []( const MX_CALL &_cL, uint32_t _ui32N ) { return _cL.ui32Node < _ui32N; } );
		if ( aIt != _vCalls.end() && aIt->ui32Node == _ui32Node ) {
			if ( aIt->ui32Count < UINT32_MAX ) { ++aIt->ui32Count; }
			aIt->ui64Site = std::min( aIt->ui64Site, _ui64Site );
			if ( _ui8Kind == MX_CK_CALL ) { aIt->ui8Kind = MX_CK_CALL; }
			return;
		}
		MX_CALL cCall;
		cCall.ui32Node = _ui32Node;
		cCall.ui32Count = 1;
		cCall.ui64Site = _ui64Site;
		cCall.ui8Kind = _ui8Kind;
		_vCalls.insert( aIt, cCall );
	}

}	// namespace mx
