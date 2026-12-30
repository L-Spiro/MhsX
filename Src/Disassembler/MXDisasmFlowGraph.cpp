#include "MXDisasmFlowGraph.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>


namespace mx {

	/**
	 * Builds the graph of the function that holds an address.
	 *
	 * \param _ddDoc The document.
	 * \param _ui64Address The address.
	 * \return Returns an MX_BUILD_RESULTS value.
	 **/
	uint8_t CDisasmFlowGraph::Build( const CDisasmDocument &_ddDoc, uint64_t _ui64Address ) {
		Clear();
		try {
			const CDisasmAnalysis & daAnalysis = _ddDoc.Analysis();
			if ( !_ddDoc.Source() || !_ddDoc.IsCodeSpace() || !_ddDoc.Arch() ) { return MX_BR_NO_FUNCTION; }
			const uint32_t ui32Func = daAnalysis.FunctionAt( _ui64Address );
			if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION || ui32Func >= daAnalysis.Functions().size() ) { return MX_BR_NO_FUNCTION; }
			const uint64_t ui64Start = daAnalysis.Functions()[ui32Func].ui64Start;
			auto fInternal = [&]( uint64_t _ui64Addr ) {
				return (daAnalysis.Flags( _ui64Addr ) & CDisasmAnalysis::MX_F_CODE_START) != 0 && daAnalysis.FunctionAt( _ui64Addr ) == ui32Func;
			};

			std::map<uint64_t, MX_INSTR> mInstrs;
			std::vector<uint64_t> vStack;
			vStack.push_back( ui64Start );
			MX_DIS_INSTRUCTION diInstr;
			uint64_t ui64From = 0;
			while ( !vStack.empty() ) {
				const uint64_t ui64Addr = vStack.back();
				vStack.pop_back();
				if ( mInstrs.count( ui64Addr ) || !fInternal( ui64Addr ) ) { continue; }
				if ( !_ddDoc.DecodeFlow( ui64Addr, diInstr, ui64From ) ) { continue; }
				if ( mInstrs.size() >= MX_FL_MAX_INSTRUCTIONS ) {
					Clear();
					m_ui32Function = ui32Func;
					m_ui64Start = ui64Start;
					return MX_BR_TOO_LARGE;
				}
				MX_INSTR iInstr;
				iInstr.ui64Next = diInstr.ui64NextAddress;
				iInstr.ui64FlagsRead = diInstr.ui64FlagsRead;
				iInstr.ui64FlagsWritten = diInstr.ui64FlagsWritten;
				iInstr.ui64Groups = diInstr.ui64Groups;
				iInstr.ui8Condition = diInstr.ui8Condition;
				const uint8_t ui8Targets = std::min<uint8_t>( diInstr.ui8TargetCount, uint8_t( MX_DL_MAX_TARGETS ) );
				switch ( diInstr.ui8Flow ) {
					case MX_DFL_CALL : {
						bool bNoRet = false;
						for ( uint8_t I = 0; I < ui8Targets; ++I ) { bNoRet = bNoRet || daAnalysis.NoReturn( diInstr.ui64Targets[I] ); }
						if ( !ui8Targets && diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
							(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) ) { bNoRet = daAnalysis.NoReturn( diInstr.oOperands[0].mMemory.ui64Address ); }
						if ( bNoRet ) {
							iInstr.bEnds = true;
							iInstr.bFalls = false;
							iInstr.ui8EndFlags = MX_BF_NO_RETURN;
						}
						break;
					}
					case MX_DFL_NONE : {}
					case MX_DFL_REPEAT : {}
					case MX_DFL_CALL_COND : {}
					case MX_DFL_SKIP : { break; }
					case MX_DFL_LOOP : {}
					case MX_DFL_JUMP_COND : {
						iInstr.bEnds = true;
						iInstr.ui8Kind = MX_EK_TRUE;
						for ( uint8_t I = 0; I < ui8Targets; ++I ) { iInstr.vTargets.emplace_back( diInstr.ui64Targets[I], 0 ); }
						if ( !ui8Targets ) {
							const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = daAnalysis.TableOfJump( ui64From );
							if ( pjtTable ) {
								iInstr.ui8Kind = MX_EK_CASE;
								for ( uint32_t I = 0; I < pjtTable->ui32Count && I < CDisasmAnalysis::MX_AV_MAX_CASES; ++I ) {
									uint64_t ui64Target;
									if ( daAnalysis.TableTarget( (*pjtTable), I, ui64Target ) ) { iInstr.vTargets.emplace_back( ui64Target, I ); }
								}
							}
						}
						break;
					}
					case MX_DFL_RETURN_COND : {
						iInstr.bEnds = true;
						break;
					}
					case MX_DFL_JUMP : {
						iInstr.bEnds = true;
						iInstr.bFalls = false;
						iInstr.ui8Kind = MX_EK_JUMP;
						for ( uint8_t I = 0; I < ui8Targets; ++I ) { iInstr.vTargets.emplace_back( diInstr.ui64Targets[I], 0 ); }
						if ( !ui8Targets ) {
							const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = daAnalysis.TableOfJump( ui64From );
							if ( pjtTable ) {
								iInstr.ui8Kind = MX_EK_CASE;
								for ( uint32_t I = 0; I < pjtTable->ui32Count && I < CDisasmAnalysis::MX_AV_MAX_CASES; ++I ) {
									uint64_t ui64Target;
									if ( daAnalysis.TableTarget( (*pjtTable), I, ui64Target ) ) { iInstr.vTargets.emplace_back( ui64Target, I ); }
								}
							}
							if ( iInstr.vTargets.empty() ) { iInstr.ui8EndFlags = MX_BF_INDIRECT; }
						}
						break;
					}
					default : {
						if ( diInstr.ui32FlowFlags & MX_DFF_FALLS_THROUGH ) { break; }
						iInstr.bEnds = true;
						iInstr.bFalls = false;
						iInstr.ui8EndFlags = (diInstr.ui8Flow == MX_DFL_RETURN || diInstr.ui8Flow == MX_DFL_RETURN_INTERRUPT) ? MX_BF_RETURN : MX_BF_STOP;
					}
				}
				if ( iInstr.bFalls ) { vStack.push_back( iInstr.ui64Next ); }
				for ( const auto & pTarget : iInstr.vTargets ) { vStack.push_back( pTarget.first ); }
				mInstrs.emplace( ui64Addr, std::move( iInstr ) );
			}
			if ( mInstrs.empty() ) { return MX_BR_NO_FUNCTION; }
			m_ui32Function = ui32Func;
			m_ui64Start = ui64Start;
			m_sInstructions = mInstrs.size();

			std::set<uint64_t> sLeaders;
			sLeaders.insert( ui64Start );
			for ( const auto & pInstr : mInstrs ) {
				for ( const auto & pTarget : pInstr.second.vTargets ) {
					if ( mInstrs.count( pTarget.first ) ) { sLeaders.insert( pTarget.first ); }
				}
				if ( pInstr.second.bEnds && pInstr.second.bFalls && mInstrs.count( pInstr.second.ui64Next ) ) { sLeaders.insert( pInstr.second.ui64Next ); }
			}

			bool bOpen = false, bPrevEnds = false;
			uint64_t ui64PrevNext = 0;
			for ( const auto & pInstr : mInstrs ) {
				if ( bOpen && (bPrevEnds || pInstr.first != ui64PrevNext || sLeaders.count( pInstr.first )) ) { bOpen = false; }
				if ( !bOpen ) {
					if ( m_vBlocks.size() >= MX_FL_MAX_BLOCKS ) {
						const size_t sInstrs = m_sInstructions;
						Clear();
						m_ui32Function = ui32Func;
						m_ui64Start = ui64Start;
						m_sInstructions = sInstrs;
						return MX_BR_TOO_LARGE;
					}
					MX_BLOCK bBlock;
					bBlock.ui64Start = pInstr.first;
					if ( pInstr.first == ui64Start ) {
						bBlock.ui8Flags |= MX_BF_ENTRY;
						m_sEntry = m_vBlocks.size();
					}
					MX_RANGE rRange;
					rRange.ui64Start = pInstr.first;
					rRange.ui32Block = uint32_t( m_vBlocks.size() );
					m_vRanges.push_back( rRange );
					m_vBlocks.push_back( bBlock );
					bOpen = true;
				}
				m_vBlocks.back().vInstructions.push_back( pInstr.first );
				m_vBlocks.back().ui64End = pInstr.second.ui64Next;
				m_vRanges.back().ui64End = pInstr.second.ui64Next;
				bPrevEnds = pInstr.second.bEnds;
				ui64PrevNext = pInstr.second.ui64Next;
			}
			if ( m_sEntry == SIZE_MAX ) { m_sEntry = 0; }

			std::map<uint64_t, uint32_t> mExternal;
			auto fBlockAt = [&]( uint64_t _ui64Addr ) -> uint32_t {
				auto aIt = std::lower_bound( m_vRanges.begin(), m_vRanges.end(), _ui64Addr, []( const MX_RANGE &_rR, uint64_t _ui64A ) { return _rR.ui64Start < _ui64A; } );
				return (aIt != m_vRanges.end() && aIt->ui64Start == _ui64Addr) ? aIt->ui32Block : UINT32_MAX;
			};
			auto fTarget = [&]( uint64_t _ui64Addr ) -> uint32_t {
				const uint32_t ui32Block = fBlockAt( _ui64Addr );
				if ( ui32Block != UINT32_MAX ) { return ui32Block; }
				auto aIt = mExternal.find( _ui64Addr );
				if ( aIt != mExternal.end() ) { return aIt->second; }
				MX_BLOCK bBlock;
				bBlock.ui64Start = _ui64Addr;
				bBlock.ui64End = _ui64Addr;
				bBlock.ui8Flags = MX_BF_EXTERNAL;
				const uint32_t ui32New = uint32_t( m_vBlocks.size() );
				m_vBlocks.push_back( bBlock );
				mExternal.emplace( _ui64Addr, ui32New );
				return ui32New;
			};
			auto fAdd = [&]( size_t _sFirst, uint32_t _ui32From, uint32_t _ui32To, uint8_t _ui8Kind, uint32_t _ui32Case ) {
				for ( size_t I = _sFirst; I < m_vEdges.size(); ++I ) {
					MX_EDGE & eEdge = m_vEdges[I];
					if ( eEdge.ui32To != _ui32To ) { continue; }
					if ( _ui8Kind == MX_EK_CASE && eEdge.ui8Kind == MX_EK_CASE ) { eEdge.vCases.push_back( _ui32Case ); }
					else if ( eEdge.ui8Kind != _ui8Kind ) {
						eEdge.ui8Kind = MX_EK_JUMP;
						eEdge.vCases.clear();
					}
					return;
				}
				MX_EDGE eEdge;
				eEdge.ui32From = _ui32From;
				eEdge.ui32To = _ui32To;
				eEdge.ui8Kind = _ui8Kind;
				if ( _ui8Kind == MX_EK_CASE ) { eEdge.vCases.push_back( _ui32Case ); }
				m_vEdges.push_back( eEdge );
			};

			const size_t sInternal = m_vRanges.size();
			for ( size_t B = 0; B < sInternal; ++B ) {
				const uint32_t ui32Block = m_vRanges[B].ui32Block;
				auto aLast = mInstrs.find( m_vBlocks[ui32Block].vInstructions.back() );
				if ( aLast == mInstrs.end() ) { continue; }
				const MX_INSTR & iLast = aLast->second;
				m_vBlocks[ui32Block].ui8Flags |= iLast.ui8EndFlags;
				const size_t sFirst = m_vEdges.size();
				for ( const auto & pTarget : iLast.vTargets ) { fAdd( sFirst, ui32Block, fTarget( pTarget.first ), iLast.ui8Kind, pTarget.second ); }
				if ( iLast.bFalls ) {
					uint32_t ui32To = UINT32_MAX;
					if ( mInstrs.count( iLast.ui64Next ) ) { ui32To = fBlockAt( iLast.ui64Next ); }
					else if ( daAnalysis.Flags( iLast.ui64Next ) & CDisasmAnalysis::MX_F_CODE_START ) { ui32To = fTarget( iLast.ui64Next ); }
					if ( ui32To != UINT32_MAX ) { fAdd( sFirst, ui32Block, ui32To, iLast.bEnds ? MX_EK_FALSE : MX_EK_NEXT, 0 ); }
				}
				for ( size_t I = sFirst; I < m_vEdges.size(); ++I ) {
					if ( m_vEdges[I].ui8Kind == MX_EK_CASE ) { CaseLabel( m_vEdges[I] ); }
				}
			}

			std::vector<uint32_t> vPreds( m_vBlocks.size(), 0 ), vPred( m_vBlocks.size(), UINT32_MAX );
			for ( const auto & eEdge : m_vEdges ) {
				++vPreds[eEdge.ui32To];
				vPred[eEdge.ui32To] = eEdge.ui32From;
			}
			for ( size_t I = 0; I < m_vEdges.size(); ) {
				const uint32_t ui32Block = m_vEdges[I].ui32From;
				size_t sEnd = I;
				bool bCond = false;
				while ( sEnd < m_vEdges.size() && m_vEdges[sEnd].ui32From == ui32Block ) {
					if ( m_vEdges[sEnd].ui8Kind == MX_EK_TRUE || m_vEdges[sEnd].ui8Kind == MX_EK_FALSE ) { bCond = true; }
					++sEnd;
				}
				if ( bCond ) {
					std::wstring wsTrue, wsFalse;
					ConditionLabels( _ddDoc, mInstrs, ui32Block, vPreds, vPred, wsTrue, wsFalse );
					for ( size_t J = I; J < sEnd; ++J ) {
						if ( m_vEdges[J].ui8Kind == MX_EK_TRUE ) { m_vEdges[J].wsLabel = wsTrue; }
						else if ( m_vEdges[J].ui8Kind == MX_EK_FALSE ) { m_vEdges[J].wsLabel = wsFalse; }
					}
				}
				I = sEnd;
			}
			return MX_BR_OK;
		}
		catch ( ... ) {
			Clear();
			return MX_BR_FAILED;
		}
	}

	/**
	 * Uses any graph (a call graph, or a graph with collapsed groups) instead of building one.  Edges with blocks that do not exist
	 *	are left out.
	 *
	 * \param _vBlocks The blocks (only ui64Start, ui64End, vInstructions, and ui8Flags are used).
	 * \param _vEdges The edges (only ui32From, ui32To, ui8Kind, wsLabel, and vCases are used).
	 * \param _sEntry The block drawn at the top (if nothing leads to it), or SIZE_MAX.
	 **/
	void CDisasmFlowGraph::SetGraph( std::vector<MX_BLOCK> &&_vBlocks, std::vector<MX_EDGE> &&_vEdges, size_t _sEntry ) {
		Clear();
		try {
			m_vBlocks = std::move( _vBlocks );
			const uint32_t ui32Blocks = uint32_t( std::min<size_t>( m_vBlocks.size(), UINT32_MAX ) );
			m_vEdges.reserve( _vEdges.size() );
			for ( auto & eEdge : _vEdges ) {
				if ( eEdge.ui32From >= ui32Blocks || eEdge.ui32To >= ui32Blocks ) { continue; }
				eEdge.vPoints.clear();
				eEdge.bBack = false;
				m_vEdges.push_back( std::move( eEdge ) );
			}
			for ( auto & bBlock : m_vBlocks ) {
				bBlock.ui32Layer = 0;
				bBlock.i32X = bBlock.i32Y = 0;
				m_sInstructions += bBlock.vInstructions.size();
			}
			m_sEntry = _sEntry < m_vBlocks.size() ? _sEntry : SIZE_MAX;
			if ( m_sEntry != SIZE_MAX ) { m_ui64Start = m_vBlocks[m_sEntry].ui64Start; }
		}
		catch ( ... ) { Clear(); }
	}

	/**
	 * Makes the graph that is drawn when groups of blocks are collapsed: each collapsed group becomes one block (placed where its
	 *	first member was), edges inside a group are left out, and edges that enter or leave a group connect to its block (with
	 *	duplicates merged).  A block in more than one collapsed group belongs to the first.
	 *
	 * \param _vBlocks The blocks.
	 * \param _vEdges The edges.
	 * \param _sEntry The entry block.
	 * \param _vGroups The groups.
	 * \param _vOutBlocks Receives the blocks drawn.
	 * \param _vOutEdges Receives the edges drawn.
	 * \param _sOutEntry Receives the entry block drawn (SIZE_MAX if _sEntry is not a block).
	 * \param _vShownAs Receives, for each block of _vBlocks, the block drawn for it.
	 * \param _vGroupOf Receives, for each block drawn, the index of the collapsed group it stands for, or UINT32_MAX.
	 * \return Returns false if memory ran out.
	 **/
	bool CDisasmFlowGraph::Collapse( const std::vector<MX_BLOCK> &_vBlocks, const std::vector<MX_EDGE> &_vEdges, size_t _sEntry, const std::vector<MX_GROUP> &_vGroups,
		std::vector<MX_BLOCK> &_vOutBlocks, std::vector<MX_EDGE> &_vOutEdges, size_t &_sOutEntry, std::vector<uint32_t> &_vShownAs, std::vector<uint32_t> &_vGroupOf ) {
		_vOutBlocks.clear();
		_vOutEdges.clear();
		_vShownAs.clear();
		_vGroupOf.clear();
		_sOutEntry = SIZE_MAX;
		try {
			const size_t sBlocks = _vBlocks.size();
			std::vector<uint32_t> vGroupOfBlock( sBlocks, UINT32_MAX );
			for ( uint32_t G = 0; G < uint32_t( _vGroups.size() ); ++G ) {
				if ( !_vGroups[G].bCollapsed ) { continue; }
				for ( uint32_t ui32Member : _vGroups[G].vMembers ) {
					if ( ui32Member < sBlocks && vGroupOfBlock[ui32Member] == UINT32_MAX ) { vGroupOfBlock[ui32Member] = G; }
				}
			}
			std::vector<uint32_t> vGroupBlock( _vGroups.size(), UINT32_MAX );
			std::vector<uint8_t> vAllExternal;
			_vShownAs.assign( sBlocks, UINT32_MAX );
			for ( size_t B = 0; B < sBlocks; ++B ) {
				const MX_BLOCK & bBlock = _vBlocks[B];
				const uint32_t ui32Group = vGroupOfBlock[B];
				if ( ui32Group == UINT32_MAX ) {
					_vShownAs[B] = uint32_t( _vOutBlocks.size() );
					_vOutBlocks.push_back( bBlock );
					_vGroupOf.push_back( UINT32_MAX );
					vAllExternal.push_back( 0 );
					continue;
				}
				if ( vGroupBlock[ui32Group] == UINT32_MAX ) {
					vGroupBlock[ui32Group] = uint32_t( _vOutBlocks.size() );
					MX_BLOCK bGroup;
					bGroup.ui64Start = bBlock.ui64Start;
					bGroup.ui64End = bBlock.ui64End;
					_vOutBlocks.push_back( bGroup );
					_vGroupOf.push_back( ui32Group );
					vAllExternal.push_back( 1 );
				}
				const uint32_t ui32Out = vGroupBlock[ui32Group];
				_vShownAs[B] = ui32Out;
				MX_BLOCK & bGroup = _vOutBlocks[ui32Out];
				bGroup.ui64Start = std::min( bGroup.ui64Start, bBlock.ui64Start );
				bGroup.ui64End = std::max( bGroup.ui64End, bBlock.ui64End );
				bGroup.vInstructions.insert( bGroup.vInstructions.end(), bBlock.vInstructions.begin(), bBlock.vInstructions.end() );
				bGroup.ui8Flags |= uint8_t( bBlock.ui8Flags & ~MX_BF_EXTERNAL );
				if ( !(bBlock.ui8Flags & MX_BF_EXTERNAL) ) { vAllExternal[ui32Out] = 0; }
			}
			for ( size_t B = 0; B < _vOutBlocks.size(); ++B ) {
				if ( _vGroupOf[B] == UINT32_MAX ) { continue; }
				std::sort( _vOutBlocks[B].vInstructions.begin(), _vOutBlocks[B].vInstructions.end() );
				if ( vAllExternal[B] ) { _vOutBlocks[B].ui8Flags |= MX_BF_EXTERNAL; }
			}
			for ( const auto & eEdge : _vEdges ) {
				if ( eEdge.ui32From >= sBlocks || eEdge.ui32To >= sBlocks ) { continue; }
				const uint32_t ui32GFrom = vGroupOfBlock[eEdge.ui32From], ui32GTo = vGroupOfBlock[eEdge.ui32To];
				if ( ui32GFrom != UINT32_MAX && ui32GFrom == ui32GTo ) { continue; }
				MX_EDGE eOut;
				eOut.ui32From = _vShownAs[eEdge.ui32From];
				eOut.ui32To = _vShownAs[eEdge.ui32To];
				eOut.ui8Kind = eEdge.ui8Kind;
				eOut.wsLabel = eEdge.wsLabel;
				eOut.vCases = eEdge.vCases;
				if ( ui32GFrom != UINT32_MAX || ui32GTo != UINT32_MAX ) {
					bool bMerged = false;
					for ( auto & eOld : _vOutEdges ) {
						if ( eOld.ui32From != eOut.ui32From || eOld.ui32To != eOut.ui32To ) { continue; }
						if ( eOld.ui8Kind != eOut.ui8Kind ) { eOld.ui8Kind = MX_EK_JUMP; }
						if ( eOld.wsLabel != eOut.wsLabel ) { eOld.wsLabel.clear(); }
						eOld.vCases.clear();
						bMerged = true;
						break;
					}
					if ( bMerged ) { continue; }
				}
				_vOutEdges.push_back( std::move( eOut ) );
			}
			if ( _sEntry < sBlocks ) { _sOutEntry = _vShownAs[_sEntry]; }
			return true;
		}
		catch ( ... ) {
			_vOutBlocks.clear();
			_vOutEdges.clear();
			_vShownAs.clear();
			_vGroupOf.clear();
			_sOutEntry = SIZE_MAX;
			return false;
		}
	}

	/**
	 * Forgets the graph.
	 **/
	void CDisasmFlowGraph::Clear() {
		m_vBlocks.clear();
		m_vEdges.clear();
		m_vRanges.clear();
		m_sEntry = SIZE_MAX;
		m_ui32Function = CDisasmAnalysis::MX_AV_NO_FUNCTION;
		m_ui64Start = 0;
		m_sInstructions = 0;
		m_i32Width = 0;
		m_i32Height = 0;
	}

	/**
	 * Sets the size of a block (before Layout()).
	 *
	 * \param _sBlock The index of the block.
	 * \param _i32Width The width.
	 * \param _i32Height The height.
	 **/
	void CDisasmFlowGraph::SetBlockSize( size_t _sBlock, int32_t _i32Width, int32_t _i32Height ) {
		if ( _sBlock >= m_vBlocks.size() ) { return; }
		m_vBlocks[_sBlock].i32Width = std::clamp<int32_t>( _i32Width, 1, 1 << 20 );
		m_vBlocks[_sBlock].i32Height = std::clamp<int32_t>( _i32Height, 1, 1 << 24 );
	}

	/**
	 * Sets the width of the label of an edge (before Layout()).
	 *
	 * \param _sEdge The index of the edge.
	 * \param _i32Width The width.
	 **/
	void CDisasmFlowGraph::SetLabelWidth( size_t _sEdge, int32_t _i32Width ) {
		if ( _sEdge < m_vEdges.size() ) { m_vEdges[_sEdge].i32LabelWidth = std::clamp<int32_t>( _i32Width, 0, 1 << 16 ); }
	}

	/**
	 * Places the blocks and routes the edges.
	 *
	 * \param _mMetrics The sizes to use.
	 **/
	void CDisasmFlowGraph::Layout( const MX_METRICS &_mMetrics ) {
		m_i32Width = 0;
		m_i32Height = 0;
		const size_t sBlocks = m_vBlocks.size();
		if ( !sBlocks ) { return; }
		try {
			std::vector<uint32_t> vRank;
			FindLayers( vRank );
			uint32_t ui32Layers = 0;
			for ( const auto & bBlock : m_vBlocks ) { ui32Layers = std::max( ui32Layers, bBlock.ui32Layer + 1 ); }

			std::vector<MX_NODE> vNodes( sBlocks );
			std::vector<double> vKey( sBlocks );
			for ( size_t I = 0; I < sBlocks; ++I ) {
				vNodes[I].dWidth = double( std::max<int32_t>( m_vBlocks[I].i32Width, 1 ) );
				vNodes[I].ui32Layer = m_vBlocks[I].ui32Layer;
				vKey[I] = double( vRank[I] );
			}
			std::vector<std::vector<uint32_t>> vChains( m_vEdges.size() );
			for ( size_t E = 0; E < m_vEdges.size(); ++E ) {
				const MX_EDGE & eEdge = m_vEdges[E];
				std::vector<uint32_t> & vChain = vChains[E];
				vChain.push_back( eEdge.ui32From );
				if ( !eEdge.bBack ) {
					for ( uint32_t L = m_vBlocks[eEdge.ui32From].ui32Layer + 1; L < m_vBlocks[eEdge.ui32To].ui32Layer; ++L ) {
						MX_NODE nDummy;
						nDummy.bDummy = true;
						nDummy.dWidth = double( std::max<int32_t>( _mMetrics.i32LaneGap, 1 ) );
						nDummy.ui32Layer = L;
						vChain.push_back( uint32_t( vNodes.size() ) );
						vNodes.push_back( nDummy );
						vKey.push_back( double( vRank[eEdge.ui32From] ) + 0.5 );
					}
				}
				vChain.push_back( eEdge.ui32To );
				if ( !eEdge.bBack ) {
					for ( size_t I = 1; I < vChain.size(); ++I ) {
						vNodes[vChain[I-1]].vDown.push_back( vChain[I] );
						vNodes[vChain[I]].vUp.push_back( vChain[I-1] );
					}
				}
			}

			std::vector<std::vector<uint32_t>> vLayers( ui32Layers );
			for ( uint32_t N = 0; N < uint32_t( vNodes.size() ); ++N ) { vLayers[vNodes[N].ui32Layer].push_back( N ); }
			for ( auto & vLayer : vLayers ) {
				std::stable_sort( vLayer.begin(), vLayer.end(), [&]( uint32_t _ui32A, uint32_t _ui32B ) { return vKey[_ui32A] < vKey[_ui32B]; } );
				for ( size_t I = 0; I < vLayer.size(); ++I ) { vNodes[vLayer[I]].ui32Pos = uint32_t( I ); }
			}
			OrderLayers( vNodes, vLayers );
			PlaceLayers( vNodes, vLayers, _mMetrics );

			double dMin = std::numeric_limits<double>::max();
			for ( const auto & nNode : vNodes ) { dMin = std::min( dMin, nNode.dX ); }
			const double dShift = double( _mMetrics.i32Margin + _mMetrics.i32LabelWidth / 2 ) - dMin;
			for ( auto & nNode : vNodes ) { nNode.dX = std::round( nNode.dX + dShift ); }
			auto fLeft = [&]( uint32_t _ui32N ) { return int32_t( vNodes[_ui32N].dX ); };
			auto fWidth = [&]( uint32_t _ui32N ) { return int32_t( std::lround( vNodes[_ui32N].dWidth ) ); };
			auto fCenter = [&]( uint32_t _ui32N ) { return fLeft( _ui32N ) + fWidth( _ui32N ) / 2; };

			std::vector<int32_t> vLane( m_vEdges.size(), 0 );
			{
				std::vector<uint32_t> vBack;
				for ( uint32_t E = 0; E < uint32_t( m_vEdges.size() ); ++E ) {
					if ( m_vEdges[E].bBack ) { vBack.push_back( E ); }
				}
				std::stable_sort( vBack.begin(), vBack.end(), [&]( uint32_t _ui32A, uint32_t _ui32B ) {
					const uint32_t ui32SpanA = m_vBlocks[m_vEdges[_ui32A].ui32From].ui32Layer - m_vBlocks[m_vEdges[_ui32A].ui32To].ui32Layer;
					const uint32_t ui32SpanB = m_vBlocks[m_vEdges[_ui32B].ui32From].ui32Layer - m_vBlocks[m_vEdges[_ui32B].ui32To].ui32Layer;
					return ui32SpanA < ui32SpanB;
				} );
				struct MX_LANE {
					int32_t													i32X;
					uint32_t												ui32Top;
					uint32_t												ui32Bottom;
				};
				std::vector<MX_LANE> vUsed;
				const int32_t i32Clear = std::max( _mMetrics.i32LaneGap, 1 );
				for ( uint32_t E : vBack ) {
					const uint32_t ui32Top = m_vBlocks[m_vEdges[E].ui32To].ui32Layer, ui32Bottom = std::min( m_vBlocks[m_vEdges[E].ui32From].ui32Layer, ui32Layers - 1 );
					int32_t i32X = fLeft( m_vEdges[E].ui32From ) + fWidth( m_vEdges[E].ui32From ) + i32Clear;
					for ( bool bMoved = true; bMoved; ) {
						bMoved = false;
						for ( uint32_t L = ui32Top; L <= ui32Bottom; ++L ) {
							for ( uint32_t N : vLayers[L] ) {
								const int32_t i32L = fLeft( N ) - i32Clear, i32R = fLeft( N ) + fWidth( N ) + i32Clear;
								if ( i32X > i32L && i32X < i32R ) {
									i32X = i32R;
									bMoved = true;
								}
							}
						}
						for ( const auto & lLane : vUsed ) {
							if ( lLane.ui32Top > ui32Bottom || lLane.ui32Bottom < ui32Top ) { continue; }
							if ( std::abs( lLane.i32X - i32X ) < _mMetrics.i32LaneGap ) {
								i32X = lLane.i32X + _mMetrics.i32LaneGap;
								bMoved = true;
							}
						}
					}
					vLane[E] = i32X;
					vUsed.push_back( { i32X, ui32Top, ui32Bottom } );
				}
			}

			std::vector<std::vector<uint32_t>> vOuts( sBlocks ), vIns( sBlocks );
			for ( uint32_t E = 0; E < uint32_t( m_vEdges.size() ); ++E ) {
				vOuts[m_vEdges[E].ui32From].push_back( E );
				vIns[m_vEdges[E].ui32To].push_back( E );
			}
			std::vector<int32_t> vOutX( m_vEdges.size(), 0 ), vInX( m_vEdges.size(), 0 );
			auto fPorts = [&]( uint32_t _ui32Block, std::vector<uint32_t> &_vEdges, const std::vector<int32_t> &_vKeys, std::vector<int32_t> &_vX, bool _bSpread ) {
				const size_t sCount = _vEdges.size();
				if ( !sCount ) { return; }
				std::stable_sort( _vEdges.begin(), _vEdges.end(), [&]( uint32_t _ui32A, uint32_t _ui32B ) { return _vKeys[_ui32A] < _vKeys[_ui32B]; } );
				const int32_t i32Left = fLeft( _ui32Block ), i32W = fWidth( _ui32Block );
				const int32_t i32Inset = std::min( _mMetrics.i32PortInset, i32W / 2 );
				if ( sCount == 1 ) {
					_vX[_vEdges[0]] = std::clamp( _vKeys[_vEdges[0]], i32Left + i32Inset, i32Left + i32W - i32Inset );
					return;
				}
				if ( _bSpread ) {
					const int32_t i32Span = std::max( i32W - i32Inset * 2, 0 );
					for ( size_t I = 0; I < sCount; ++I ) { _vX[_vEdges[I]] = i32Left + i32Inset + int32_t( (int64_t( i32Span ) * int64_t( I )) / int64_t( sCount - 1 ) ); }
					return;
				}
				for ( size_t I = 0; I < sCount; ++I ) { _vX[_vEdges[I]] = i32Left + int32_t( (int64_t( i32W ) * int64_t( I + 1 )) / int64_t( sCount + 1 ) ); }
			};
			{
				std::vector<int32_t> vKeys( m_vEdges.size(), 0 );
				for ( size_t E = 0; E < m_vEdges.size(); ++E ) { vKeys[E] = m_vEdges[E].bBack ? vLane[E] : fCenter( vChains[E][1] ); }
				for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) { fPorts( B, vOuts[B], vKeys, vOutX, true ); }
				for ( size_t E = 0; E < m_vEdges.size(); ++E ) {
					const std::vector<uint32_t> & vChain = vChains[E];
					if ( m_vEdges[E].bBack ) { vKeys[E] = vLane[E]; }
					else { vKeys[E] = vChain.size() > 2 ? fCenter( vChain[vChain.size()-2] ) : vOutX[E]; }
				}
				for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) { fPorts( B, vIns[B], vKeys, vInX, false ); }
			}

			const int32_t i32LabelStep = _mMetrics.i32LabelHeight + std::max( _mMetrics.i32TrackGap / 2, 1 );
			std::vector<uint32_t> vLabelRow( m_vEdges.size(), 0 );
			std::vector<uint32_t> vRows( ui32Layers + 1, 0 );
			for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) {
				std::vector<uint32_t> vLabeled;
				for ( uint32_t E : vOuts[B] ) {
					if ( !m_vEdges[E].wsLabel.empty() ) { vLabeled.push_back( E ); }
				}
				std::stable_sort( vLabeled.begin(), vLabeled.end(), [&]( uint32_t _ui32A, uint32_t _ui32B ) { return vOutX[_ui32A] < vOutX[_ui32B]; } );
				std::vector<int32_t> vRowEnd;
				for ( uint32_t E : vLabeled ) {
					const int32_t i32W = m_vEdges[E].i32LabelWidth > 0 ? m_vEdges[E].i32LabelWidth : _mMetrics.i32LabelWidth;
					const int32_t i32L = vOutX[E] - i32W / 2;
					size_t sRow = 0;
					while ( sRow < vRowEnd.size() && vRowEnd[sRow] + _mMetrics.i32TrackGap / 2 > i32L ) { ++sRow; }
					if ( sRow == vRowEnd.size() ) { vRowEnd.push_back( i32L + i32W ); }
					else { vRowEnd[sRow] = i32L + i32W; }
					vLabelRow[E] = uint32_t( sRow );
				}
				const uint32_t ui32Below = m_vBlocks[B].ui32Layer + 1;
				vRows[ui32Below] = std::max( vRows[ui32Below], uint32_t( vRowEnd.size() ) );
			}

			const uint32_t ui32Channels = ui32Layers + 1;
			std::vector<std::vector<MX_SEGMENT>> vChannels( ui32Channels );
			std::vector<std::vector<uint32_t>> vHopTrack( m_vEdges.size() );
			auto fHopX = [&]( size_t _sEdge, size_t _sHop ) {
				const std::vector<uint32_t> & vChain = vChains[_sEdge];
				if ( _sHop == 0 ) { return vOutX[_sEdge]; }
				if ( _sHop + 1 == vChain.size() ) { return vInX[_sEdge]; }
				return fCenter( vChain[_sHop] );
			};
			for ( uint32_t E = 0; E < uint32_t( m_vEdges.size() ); ++E ) {
				const MX_EDGE & eEdge = m_vEdges[E];
				const std::vector<uint32_t> & vChain = vChains[E];
				vHopTrack[E].assign( std::max<size_t>( vChain.size(), 2 ), UINT32_MAX );
				const uint32_t ui32Below = m_vBlocks[eEdge.ui32From].ui32Layer + 1;
				if ( eEdge.bBack ) {
					MX_SEGMENT sSeg;
					sSeg.ui32Edge = E;
					sSeg.ui32Hop = 0;
					sSeg.i32Min = std::min( vOutX[E], vLane[E] );
					sSeg.i32Max = std::max( vOutX[E], vLane[E] );
					vChannels[ui32Below].push_back( sSeg );
					sSeg.ui32Hop = 1;
					sSeg.i32Min = std::min( vInX[E], vLane[E] );
					sSeg.i32Max = std::max( vInX[E], vLane[E] );
					vChannels[m_vBlocks[eEdge.ui32To].ui32Layer].push_back( sSeg );
					continue;
				}
				for ( size_t J = 1; J < vChain.size(); ++J ) {
					const int32_t i32A = fHopX( E, J - 1 ), i32B = fHopX( E, J );
					if ( i32A == i32B ) { continue; }
					MX_SEGMENT sSeg;
					sSeg.ui32Edge = E;
					sSeg.ui32Hop = uint32_t( J );
					sSeg.i32Min = std::min( i32A, i32B );
					sSeg.i32Max = std::max( i32A, i32B );
					vChannels[vNodes[vChain[J]].ui32Layer].push_back( sSeg );
				}
			}
			std::vector<int32_t> vChanTop( ui32Channels, 0 ), vPadTop( ui32Channels, 0 ), vChanH( ui32Channels, 0 );
			for ( uint32_t C = 0; C < ui32Channels; ++C ) {
				std::vector<MX_SEGMENT> & vSegs = vChannels[C];
				std::stable_sort( vSegs.begin(), vSegs.end(), []( const MX_SEGMENT &_sA, const MX_SEGMENT &_sB ) { return _sA.i32Min < _sB.i32Min; } );
				std::vector<int32_t> vTrackEnd;
				for ( auto & sSeg : vSegs ) {
					size_t sTrack = 0;
					while ( sTrack < vTrackEnd.size() && vTrackEnd[sTrack] + _mMetrics.i32TrackGap > sSeg.i32Min ) { ++sTrack; }
					if ( sTrack == vTrackEnd.size() ) { vTrackEnd.push_back( sSeg.i32Max ); }
					else { vTrackEnd[sTrack] = sSeg.i32Max; }
					sSeg.ui32Track = uint32_t( sTrack );
					if ( sSeg.ui32Hop < vHopTrack[sSeg.ui32Edge].size() ) { vHopTrack[sSeg.ui32Edge][sSeg.ui32Hop] = uint32_t( sTrack ); }
				}
				vPadTop[C] = _mMetrics.i32TrackGap + (vRows[C] ? int32_t( vRows[C] ) * i32LabelStep + _mMetrics.i32TrackGap / 2 : 0);
				const int32_t i32Tracks = int32_t( vTrackEnd.size() );
				int32_t i32H = vPadTop[C] + std::max( i32Tracks - 1, 0 ) * _mMetrics.i32TrackGap + _mMetrics.i32Arrow + _mMetrics.i32TrackGap;
				if ( C > 0 && C < ui32Layers ) { i32H = std::max( i32H, _mMetrics.i32LayerGap ); }
				else if ( !i32Tracks && !vRows[C] ) { i32H = _mMetrics.i32Margin; }
				else { i32H = std::max( i32H, _mMetrics.i32Margin ) + (C == ui32Layers ? _mMetrics.i32Margin : 0); }
				vChanH[C] = i32H;
			}
			std::vector<int32_t> vLayerTop( ui32Layers, 0 ), vLayerH( ui32Layers, 0 );
			for ( size_t B = 0; B < sBlocks; ++B ) { vLayerH[m_vBlocks[B].ui32Layer] = std::max( vLayerH[m_vBlocks[B].ui32Layer], std::max<int32_t>( m_vBlocks[B].i32Height, 1 ) ); }
			int32_t i32Y = 0;
			for ( uint32_t C = 0; C < ui32Channels; ++C ) {
				vChanTop[C] = i32Y;
				i32Y += vChanH[C];
				if ( C < ui32Layers ) {
					vLayerTop[C] = i32Y;
					i32Y += vLayerH[C];
				}
			}
			m_i32Height = i32Y;
			for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) {
				m_vBlocks[B].i32X = fLeft( B );
				m_vBlocks[B].i32Y = vLayerTop[m_vBlocks[B].ui32Layer];
				m_vBlocks[B].i32Width = fWidth( B );
				m_vBlocks[B].i32Height = std::max<int32_t>( m_vBlocks[B].i32Height, 1 );
			}
			auto fTrackY = [&]( uint32_t _ui32Channel, uint32_t _ui32Track ) {
				return vChanTop[_ui32Channel] + vPadTop[_ui32Channel] + int32_t( _ui32Track == UINT32_MAX ? 0 : _ui32Track ) * _mMetrics.i32TrackGap;
			};

			int32_t i32Right = 0;
			for ( uint32_t N = 0; N < uint32_t( vNodes.size() ); ++N ) { i32Right = std::max( i32Right, fLeft( N ) + fWidth( N ) ); }
			for ( size_t E = 0; E < m_vEdges.size(); ++E ) {
				MX_EDGE & eEdge = m_vEdges[E];
				const MX_BLOCK & bFrom = m_vBlocks[eEdge.ui32From];
				const MX_BLOCK & bTo = m_vBlocks[eEdge.ui32To];
				const uint32_t ui32Below = std::min( bFrom.ui32Layer + 1, ui32Channels - 1 );
				eEdge.vPoints.clear();
				eEdge.vPoints.push_back( { vOutX[E], bFrom.i32Y + bFrom.i32Height } );
				if ( eEdge.bBack ) {
					const int32_t i32A = fTrackY( ui32Below, vHopTrack[E][0] ), i32B = fTrackY( bTo.ui32Layer, vHopTrack[E][1] );
					eEdge.vPoints.push_back( { vOutX[E], i32A } );
					eEdge.vPoints.push_back( { vLane[E], i32A } );
					eEdge.vPoints.push_back( { vLane[E], i32B } );
					eEdge.vPoints.push_back( { vInX[E], i32B } );
					i32Right = std::max( i32Right, vLane[E] );
				}
				else {
					const std::vector<uint32_t> & vChain = vChains[E];
					for ( size_t J = 1; J < vChain.size(); ++J ) {
						const int32_t i32A = fHopX( E, J - 1 ), i32B = fHopX( E, J );
						if ( i32A == i32B ) { continue; }
						const int32_t i32T = fTrackY( vNodes[vChain[J]].ui32Layer, vHopTrack[E][J] );
						eEdge.vPoints.push_back( { i32A, i32T } );
						eEdge.vPoints.push_back( { i32B, i32T } );
					}
				}
				eEdge.vPoints.push_back( { vInX[E], bTo.i32Y } );
				Simplify( eEdge.vPoints );
				eEdge.pLabel.i32X = vOutX[E];
				eEdge.pLabel.i32Y = vChanTop[ui32Below] + _mMetrics.i32TrackGap + int32_t( vLabelRow[E] ) * i32LabelStep + _mMetrics.i32LabelHeight / 2;
			}
			m_i32Width = i32Right + _mMetrics.i32Margin + _mMetrics.i32LabelWidth / 2;
		}
		catch ( ... ) {
			m_i32Width = 0;
			m_i32Height = 0;
			for ( auto & eEdge : m_vEdges ) { eEdge.vPoints.clear(); }
		}
	}

	/**
	 * Finds the block that holds an instruction of the function.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the block, or SIZE_MAX.
	 **/
	size_t CDisasmFlowGraph::BlockOf( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vRanges.begin(), m_vRanges.end(), _ui64Address, []( uint64_t _ui64A, const MX_RANGE &_rR ) { return _ui64A < _rR.ui64Start; } );
		if ( aIt == m_vRanges.begin() ) { return SIZE_MAX; }
		--aIt;
		return _ui64Address < aIt->ui64End ? size_t( aIt->ui32Block ) : SIZE_MAX;
	}

	/**
	 * Makes the labels of the two edges of a conditional branch.  The instruction that sets the flags the branch tests is looked
	 *	for in the block, then in the blocks that lead to it while each has one predecessor.
	 *
	 * \param _ddDoc The document.
	 * \param _mInstrs The instructions of the function.
	 * \param _ui32Block The block that ends with the branch.
	 * \param _vPreds The number of predecessors of each block.
	 * \param _vPred A predecessor of each block.
	 * \param _wsTrue Receives the label of the edge taken.
	 * \param _wsFalse Receives the label of the edge not taken.
	 **/
	void CDisasmFlowGraph::ConditionLabels( const CDisasmDocument &_ddDoc, const std::map<uint64_t, MX_INSTR> &_mInstrs, uint32_t _ui32Block,
		const std::vector<uint32_t> &_vPreds, const std::vector<uint32_t> &_vPred, std::wstring &_wsTrue, std::wstring &_wsFalse ) const {
		_wsTrue.clear();
		_wsFalse.clear();
		if ( _ui32Block >= m_vBlocks.size() || m_vBlocks[_ui32Block].vInstructions.empty() ) { return; }
		const MX_BLOCK & bBlock = m_vBlocks[_ui32Block];
		auto aBranch = _mInstrs.find( bBlock.vInstructions.back() );
		if ( aBranch == _mInstrs.end() ) { return; }
		const MX_INSTR & iBranch = aBranch->second;
		const uint8_t ui8Cond = iBranch.ui8Condition;
		const bool b6502 = _ddDoc.Arch() && (_ddDoc.Arch()->Architecture() == MX_DA_6502 || _ddDoc.Arch()->Architecture() == MX_DA_2A03);
		constexpr wchar_t wcNe = wchar_t( 0x2260 ), wcLe = wchar_t( 0x2264 ), wcGe = wchar_t( 0x2265 );
		auto fNegate = [&]( wchar_t _wcRel ) -> wchar_t {
			switch ( _wcRel ) {
				case L'=' : { return wcNe; }
				case wcNe : { return L'='; }
				case L'<' : { return wcGe; }
				case wcGe : { return L'<'; }
				case L'>' : { return wcLe; }
				case wcLe : { return L'>'; }
				default : { return 0; }
			}
		};
		auto fShort = []( const std::wstring &_wsText ) {
			if ( _wsText.size() <= MX_FL_MAX_OPERAND ) { return _wsText; }
			std::wstring wsRet = _wsText.substr( 0, MX_FL_MAX_OPERAND - 1 );
			wsRet.push_back( wchar_t( 0x2026 ) );
			return wsRet;
		};
		auto fSet = [&]( const std::wstring &_wsPrefix, wchar_t _wcRel, const std::wstring &_wsRight ) {
			_wsTrue = _wsPrefix;
			_wsTrue.push_back( _wcRel );
			_wsTrue.push_back( L' ' );
			_wsTrue += _wsRight;
			_wsFalse = _wsPrefix;
			_wsFalse.push_back( fNegate( _wcRel ) );
			_wsFalse.push_back( L' ' );
			_wsFalse += _wsRight;
		};
		auto fResult = [&]( uint8_t _ui8C ) -> wchar_t {
			switch ( _ui8C ) {
				case MX_DC_EQ : { return L'='; }
				case MX_DC_NE : { return wcNe; }
				case MX_DC_MI : {}
				case MX_DC_LT : { return L'<'; }
				case MX_DC_PL : {}
				case MX_DC_GE : { return wcGe; }
				case MX_DC_GT : { return L'>'; }
				case MX_DC_LE : { return wcLe; }
				default : { return 0; }
			}
		};
		auto fCompare = [&]( uint8_t _ui8C ) -> wchar_t {
			switch ( _ui8C ) {
				case MX_DC_EQ : { return L'='; }
				case MX_DC_NE : { return wcNe; }
				case MX_DC_LO : {}
				case MX_DC_LT : { return L'<'; }
				case MX_DC_HS : {}
				case MX_DC_GE : { return wcGe; }
				case MX_DC_HI : {}
				case MX_DC_GT : { return L'>'; }
				case MX_DC_LS : {}
				case MX_DC_LE : { return wcLe; }
				case MX_DC_CS : { return b6502 ? wcGe : L'<'; }
				case MX_DC_CC : { return b6502 ? L'<' : wcGe; }
				default : { return 0; }
			}
		};

		if ( ui8Cond >= MX_DC_REG_EQ && ui8Cond <= MX_DC_REG_NOT_ZERO && _ddDoc.Arch() ) {
			const size_t sInstrs = bBlock.vInstructions.size();
			for ( size_t I = 0; I < 2 && I < sInstrs; ++I ) {
				MX_DIS_INSTRUCTION diBranch;
				if ( !_ddDoc.Decode( bBlock.vInstructions[sInstrs-1-I], diBranch ) || diBranch.ui8Condition != ui8Cond || !diBranch.IsFlow() ) { continue; }
				if ( !diBranch.ui8OperandCount || diBranch.oOperands[0].ui8Kind != MX_DOK_REGISTER ) { break; }
				const std::wstring wsLeft = _ddDoc.Arch()->RegisterName( diBranch.oOperands[0].rRegister.ui32Id, MX_DCA_LOWER ) + std::wstring( 1, L' ' );
				std::wstring wsRight( 1, L'0' );
				const bool bTwo = ui8Cond <= MX_DC_REG_GEU;
				if ( bTwo && diBranch.ui8OperandCount > 1 && diBranch.oOperands[1].ui8Kind == MX_DOK_REGISTER && diBranch.oOperands[1].rRegister.ui8Class != MX_DRC_ZERO ) {
					wsRight = _ddDoc.Arch()->RegisterName( diBranch.oOperands[1].rRegister.ui32Id, MX_DCA_LOWER );
				}
				wchar_t wcRel = 0;
				switch ( ui8Cond ) {
					case MX_DC_REG_EQ : {}
					case MX_DC_REG_ZERO : { wcRel = L'='; break; }
					case MX_DC_REG_NE : {}
					case MX_DC_REG_NOT_ZERO : { wcRel = wcNe; break; }
					case MX_DC_REG_LT : {}
					case MX_DC_REG_LTU : {}
					case MX_DC_REG_LTZ : { wcRel = L'<'; break; }
					case MX_DC_REG_GE : {}
					case MX_DC_REG_GEU : {}
					case MX_DC_REG_GEZ : { wcRel = wcGe; break; }
					case MX_DC_REG_LEZ : { wcRel = wcLe; break; }
					case MX_DC_REG_GTZ : { wcRel = L'>'; break; }
					default : {}
				}
				if ( wcRel ) {
					fSet( fShort( wsLeft ), wcRel, fShort( wsRight ) );
					return;
				}
				break;
			}
		}

		if ( iBranch.ui64FlagsRead ) {
			const std::map<uint64_t, MX_INSTR>::const_iterator aEnd = _mInstrs.end();
			std::map<uint64_t, MX_INSTR>::const_iterator aWriter = aEnd;
			uint64_t ui64Writer = 0;
			uint32_t ui32Search = _ui32Block;
			size_t sFrom = bBlock.vInstructions.size() - 1;
			for ( uint32_t D = 0; D < MX_FL_MAX_FLAG_SEARCH && aWriter == aEnd; ++D ) {
				const std::vector<uint64_t> & vInstrs = m_vBlocks[ui32Search].vInstructions;
				for ( size_t I = std::min( sFrom, vInstrs.size() ); I--; ) {
					auto aIt = _mInstrs.find( vInstrs[I] );
					if ( aIt != aEnd && (aIt->second.ui64FlagsWritten & iBranch.ui64FlagsRead) ) {
						aWriter = aIt;
						ui64Writer = vInstrs[I];
						break;
					}
				}
				if ( aWriter != aEnd ) { break; }
				if ( _vPreds[ui32Search] != 1 ) { break; }
				const uint32_t ui32Prev = _vPred[ui32Search];
				if ( ui32Prev >= m_vBlocks.size() || ui32Prev == _ui32Block || (m_vBlocks[ui32Prev].ui8Flags & MX_BF_EXTERNAL) ) { break; }
				ui32Search = ui32Prev;
				sFrom = m_vBlocks[ui32Search].vInstructions.size();
			}
			if ( aWriter != aEnd ) {
				const uint64_t ui64Groups = aWriter->second.ui64Groups;
				const bool bCompare = (ui64Groups & MX_DG_COMPARE) != 0;
				const bool bOther = (ui64Groups & (MX_DG_BIT | MX_DG_EXCHANGE | MX_DG_STRING)) != 0;
				const bool bLogic = (ui64Groups & MX_DG_LOGIC) != 0;
				std::wstring wsLeft, wsRight;
				if ( bCompare && !bOther && !bLogic ) {
					const wchar_t wcRel = fCompare( ui8Cond );
					if ( wcRel && SplitOperands( _ddDoc, ui64Writer, wsLeft, wsRight ) && !wsRight.empty() ) {
						fSet( std::wstring(), wcRel, fShort( wsRight ) );
						return;
					}
				}
				else if ( bCompare && bLogic && !bOther ) {
					const wchar_t wcRel = fResult( ui8Cond );
					if ( wcRel && SplitOperands( _ddDoc, ui64Writer, wsLeft, wsRight ) ) {
						if ( wsLeft.empty() || wsLeft == wsRight ) {
							fSet( std::wstring(), wcRel, std::wstring( 1, L'0' ) );
							return;
						}
						if ( wcRel == L'=' || wcRel == wcNe ) {
							std::wstring wsPrefix( 1, L'&' );
							wsPrefix.push_back( L' ' );
							wsPrefix += fShort( wsRight );
							wsPrefix.push_back( L' ' );
							fSet( wsPrefix, wcRel, std::wstring( 1, L'0' ) );
							return;
						}
					}
				}
				else if ( !bCompare && !bOther ) {
					const wchar_t wcRel = fResult( ui8Cond );
					if ( wcRel ) {
						fSet( std::wstring(), wcRel, std::wstring( 1, L'0' ) );
						return;
					}
				}
			}
		}

		wchar_t wcFlag = 0;
		bool bSet = true;
		switch ( ui8Cond ) {
			case MX_DC_LO : {}
			case MX_DC_CS : { wcFlag = L'C'; break; }
			case MX_DC_HS : {}
			case MX_DC_CC : { wcFlag = L'C'; bSet = false; break; }
			case MX_DC_EQ : { wcFlag = L'Z'; break; }
			case MX_DC_NE : { wcFlag = L'Z'; bSet = false; break; }
			case MX_DC_MI : { wcFlag = L'N'; break; }
			case MX_DC_PL : { wcFlag = L'N'; bSet = false; break; }
			case MX_DC_VS : { wcFlag = L'V'; break; }
			case MX_DC_VC : { wcFlag = L'V'; bSet = false; break; }
			case MX_DC_PE : { wcFlag = L'P'; break; }
			case MX_DC_PO : { wcFlag = L'P'; bSet = false; break; }
			default : {}
		}
		if ( wcFlag ) {
			const wchar_t wcName[4] = { wcFlag, L' ', L'=', L' ' };
			_wsTrue.assign( wcName, 4 );
			_wsFalse = _wsTrue;
			_wsTrue.push_back( bSet ? L'1' : L'0' );
			_wsFalse.push_back( bSet ? L'0' : L'1' );
			return;
		}
		_wsTrue = _DEC_WS_FDFC4C8D_true;
		_wsFalse = _DEC_WS_2BCD6830_false;
	}

	/**
	 * Gets the text of the operands of an instruction, split at the last comma that is not inside brackets.
	 *
	 * \param _ddDoc The document.
	 * \param _ui64Address The address of the instruction.
	 * \param _wsLeft Receives the text before the comma (empty if there is no comma).
	 * \param _wsRight Receives the text after the comma (all of the operands if there is no comma), without a leading #.
	 * \return Returns true if the instruction has operands.
	 **/
	bool CDisasmFlowGraph::SplitOperands( const CDisasmDocument &_ddDoc, uint64_t _ui64Address, std::wstring &_wsLeft, std::wstring &_wsRight ) {
		_wsLeft.clear();
		_wsRight.clear();
		const size_t sLine = _ddDoc.LineOf( _ui64Address );
		CDisasmDocument::MX_LINE_TEXT ltText;
		if ( sLine == SIZE_MAX || !_ddDoc.LineText( sLine, ltText ) || ltText.wsOperands.empty() ) { return false; }
		const std::wstring & wsOps = ltText.wsOperands;
		int32_t i32Depth = 0;
		size_t sComma = std::wstring::npos;
		bool bQuote = false;
		for ( size_t I = 0; I < wsOps.size(); ++I ) {
			const wchar_t wcC = wsOps[I];
			if ( wcC == L'\'' || wcC == L'\"' ) { bQuote = !bQuote; }
			if ( bQuote ) { continue; }
			if ( wcC == L'[' || wcC == L'(' || wcC == L'{' ) { ++i32Depth; }
			else if ( wcC == L']' || wcC == L')' || wcC == L'}' ) { i32Depth = std::max( i32Depth - 1, 0 ); }
			else if ( wcC == L',' && !i32Depth ) { sComma = I; }
		}
		auto fTrim = []( const std::wstring &_wsText ) {
			size_t sA = 0, sB = _wsText.size();
			while ( sA < sB && _wsText[sA] == L' ' ) { ++sA; }
			while ( sB > sA && _wsText[sB-1] == L' ' ) { --sB; }
			return _wsText.substr( sA, sB - sA );
		};
		if ( sComma == std::wstring::npos ) { _wsRight = fTrim( wsOps ); }
		else {
			_wsLeft = fTrim( wsOps.substr( 0, sComma ) );
			_wsRight = fTrim( wsOps.substr( sComma + 1 ) );
		}
		if ( !_wsRight.empty() && _wsRight[0] == L'#' ) { _wsRight.erase( 0, 1 ); }
		return true;
	}

	/**
	 * Makes the labels of the cases of an edge.
	 *
	 * \param _eEdge The edge.
	 **/
	void CDisasmFlowGraph::CaseLabel( MX_EDGE &_eEdge ) {
		std::vector<uint32_t> & vCases = _eEdge.vCases;
		std::sort( vCases.begin(), vCases.end() );
		vCases.erase( std::unique( vCases.begin(), vCases.end() ), vCases.end() );
		_eEdge.wsLabel = _DEC_WS_EE7903C5_case_;
		size_t sShown = 0;
		for ( size_t I = 0; I < vCases.size(); ) {
			size_t sEnd = I;
			while ( sEnd + 1 < vCases.size() && vCases[sEnd+1] == vCases[sEnd] + 1 ) { ++sEnd; }
			if ( sShown == MX_FL_MAX_CASES_SHOWN ) {
				_eEdge.wsLabel.push_back( L',' );
				_eEdge.wsLabel.push_back( L' ' );
				_eEdge.wsLabel.push_back( wchar_t( 0x2026 ) );
				break;
			}
			if ( sShown ) {
				_eEdge.wsLabel.push_back( L',' );
				_eEdge.wsLabel.push_back( L' ' );
			}
			_eEdge.wsLabel += std::to_wstring( vCases[I] );
			if ( sEnd > I ) {
				_eEdge.wsLabel.push_back( sEnd == I + 1 ? L',' : wchar_t( 0x2013 ) );
				if ( sEnd == I + 1 ) { _eEdge.wsLabel.push_back( L' ' ); }
				_eEdge.wsLabel += std::to_wstring( vCases[sEnd] );
			}
			++sShown;
			I = sEnd + 1;
		}
	}

	/**
	 * Finds the back edges (by depth-first search from the entry) and the layer of each block (the longest path from the entry).
	 *
	 * \param _vRank Receives the order in which the search reached each block.
	 **/
	void CDisasmFlowGraph::FindLayers( std::vector<uint32_t> &_vRank ) {
		const size_t sBlocks = m_vBlocks.size();
		std::vector<std::vector<uint32_t>> vOut( sBlocks );
		for ( uint32_t E = 0; E < uint32_t( m_vEdges.size() ); ++E ) {
			m_vEdges[E].bBack = false;
			vOut[m_vEdges[E].ui32From].push_back( E );
		}
		std::vector<uint8_t> vState( sBlocks, 0 );
		_vRank.assign( sBlocks, 0 );
		uint32_t ui32Next = 0;
		std::vector<std::pair<uint32_t, size_t>> vStack;
		auto fVisit = [&]( uint32_t _ui32Root ) {
			if ( vState[_ui32Root] ) { return; }
			vState[_ui32Root] = 1;
			_vRank[_ui32Root] = ui32Next++;
			vStack.emplace_back( _ui32Root, 0 );
			while ( !vStack.empty() ) {
				const uint32_t ui32Node = vStack.back().first;
				if ( vStack.back().second < vOut[ui32Node].size() ) {
					MX_EDGE & eEdge = m_vEdges[vOut[ui32Node][vStack.back().second++]];
					const uint32_t ui32To = eEdge.ui32To;
					if ( vState[ui32To] == 1 ) { eEdge.bBack = true; }
					else if ( vState[ui32To] == 0 ) {
						vState[ui32To] = 1;
						_vRank[ui32To] = ui32Next++;
						vStack.emplace_back( ui32To, 0 );
					}
				}
				else {
					vState[ui32Node] = 2;
					vStack.pop_back();
				}
			}
		};
		if ( m_sEntry < sBlocks ) { fVisit( uint32_t( m_sEntry ) ); }
		for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) { fVisit( B ); }

		std::vector<uint32_t> vInDegree( sBlocks, 0 );
		for ( const auto & eEdge : m_vEdges ) {
			if ( !eEdge.bBack ) { ++vInDegree[eEdge.ui32To]; }
		}
		for ( auto & bBlock : m_vBlocks ) { bBlock.ui32Layer = 0; }
		std::vector<uint32_t> vQueue;
		for ( uint32_t B = 0; B < uint32_t( sBlocks ); ++B ) {
			if ( !vInDegree[B] ) { vQueue.push_back( B ); }
		}
		for ( size_t Q = 0; Q < vQueue.size(); ++Q ) {
			const uint32_t ui32Node = vQueue[Q];
			for ( uint32_t E : vOut[ui32Node] ) {
				const MX_EDGE & eEdge = m_vEdges[E];
				if ( eEdge.bBack ) { continue; }
				m_vBlocks[eEdge.ui32To].ui32Layer = std::max( m_vBlocks[eEdge.ui32To].ui32Layer, m_vBlocks[ui32Node].ui32Layer + 1 );
				if ( !--vInDegree[eEdge.ui32To] ) { vQueue.push_back( eEdge.ui32To ); }
			}
		}
	}

	/**
	 * Orders the nodes of each layer to cross few edges.
	 *
	 * \param _vNodes The nodes.
	 * \param _vLayers The nodes of each layer, ordered on return.
	 **/
	void CDisasmFlowGraph::OrderLayers( std::vector<MX_NODE> &_vNodes, std::vector<std::vector<uint32_t>> &_vLayers ) {
		const size_t sLayers = _vLayers.size();
		if ( sLayers < 2 ) { return; }
		auto fTotal = [&]() {
			uint64_t ui64Total = 0;
			for ( size_t L = 0; L + 1 < sLayers; ++L ) { ui64Total += Crossings( _vNodes, _vLayers[L], _vLayers[L+1] ); }
			return ui64Total;
		};
		auto fSort = [&]( std::vector<uint32_t> &_vLayer, bool _bUp ) {
			std::vector<std::pair<double, uint32_t>> vKeys;
			vKeys.reserve( _vLayer.size() );
			for ( uint32_t N : _vLayer ) {
				const std::vector<uint32_t> & vNbr = _bUp ? _vNodes[N].vUp : _vNodes[N].vDown;
				double dKey = double( _vNodes[N].ui32Pos );
				if ( !vNbr.empty() ) {
					double dSum = 0.0;
					for ( uint32_t M : vNbr ) { dSum += double( _vNodes[M].ui32Pos ); }
					dKey = dSum / double( vNbr.size() );
				}
				vKeys.emplace_back( dKey, N );
			}
			std::stable_sort( vKeys.begin(), vKeys.end(), []( const std::pair<double, uint32_t> &_pA, const std::pair<double, uint32_t> &_pB ) { return _pA.first < _pB.first; } );
			for ( size_t I = 0; I < vKeys.size(); ++I ) {
				_vLayer[I] = vKeys[I].second;
				_vNodes[vKeys[I].second].ui32Pos = uint32_t( I );
			}
		};
		std::vector<std::vector<uint32_t>> vBest = _vLayers;
		uint64_t ui64Best = fTotal();
		for ( uint32_t I = 0; I < 16 && ui64Best; ++I ) {
			if ( !(I & 1) ) {
				for ( size_t L = 1; L < sLayers; ++L ) { fSort( _vLayers[L], true ); }
			}
			else {
				for ( size_t L = sLayers - 1; L--; ) { fSort( _vLayers[L], false ); }
			}
			const uint64_t ui64Now = fTotal();
			if ( ui64Now < ui64Best ) {
				ui64Best = ui64Now;
				vBest = _vLayers;
			}
		}
		_vLayers = std::move( vBest );
		for ( const auto & vLayer : _vLayers ) {
			for ( size_t I = 0; I < vLayer.size(); ++I ) { _vNodes[vLayer[I]].ui32Pos = uint32_t( I ); }
		}
	}

	/**
	 * Counts the edges that cross between two layers.
	 *
	 * \param _vNodes The nodes.
	 * \param _vUpper The upper layer.
	 * \param _vLower The lower layer.
	 * \return Returns the number of crossings.
	 **/
	uint64_t CDisasmFlowGraph::Crossings( const std::vector<MX_NODE> &_vNodes, const std::vector<uint32_t> &_vUpper, const std::vector<uint32_t> &_vLower ) {
		std::vector<std::pair<uint32_t, uint32_t>> vPairs;
		for ( uint32_t U : _vUpper ) {
			for ( uint32_t V : _vNodes[U].vDown ) { vPairs.emplace_back( _vNodes[U].ui32Pos, _vNodes[V].ui32Pos ); }
		}
		if ( vPairs.size() < 2 ) { return 0; }
		std::sort( vPairs.begin(), vPairs.end() );
		const size_t sSize = _vLower.size() + 1;
		std::vector<uint32_t> vTree( sSize + 1, 0 );
		uint64_t ui64Count = 0;
		uint64_t ui64Seen = 0;
		for ( const auto & pPair : vPairs ) {
			const size_t sPos = std::min<size_t>( pPair.second + 1, sSize );
			uint64_t ui64NotAbove = 0;
			for ( size_t I = sPos; I; I -= I & (~I + 1) ) { ui64NotAbove += vTree[I]; }
			ui64Count += ui64Seen - ui64NotAbove;
			for ( size_t I = sPos; I <= sSize; I += I & (~I + 1) ) { ++vTree[I]; }
			++ui64Seen;
		}
		return ui64Count;
	}

	/**
	 * Places the nodes of each layer horizontally, near the nodes they connect to and without overlapping.
	 *
	 * \param _vNodes The nodes.
	 * \param _vLayers The ordered layers.
	 * \param _mMetrics The sizes to use.
	 **/
	void CDisasmFlowGraph::PlaceLayers( std::vector<MX_NODE> &_vNodes, const std::vector<std::vector<uint32_t>> &_vLayers, const MX_METRICS &_mMetrics ) {
		for ( const auto & vLayer : _vLayers ) {
			double dX = 0.0;
			for ( size_t I = 0; I < vLayer.size(); ++I ) {
				_vNodes[vLayer[I]].dX = dX;
				dX += _vNodes[vLayer[I]].dWidth + (I + 1 < vLayer.size() ? Gap( _vNodes[vLayer[I]], _vNodes[vLayer[I+1]], _mMetrics ) : 0.0);
			}
			const double dHalf = dX / 2.0;
			for ( uint32_t N : vLayer ) { _vNodes[N].dX -= dHalf; }
		}
		std::vector<double> vWant, vWeight;
		auto fPass = [&]( const std::vector<uint32_t> &_vLayer, bool _bUp, bool _bDown ) {
			vWant.assign( _vLayer.size(), 0.0 );
			vWeight.assign( _vLayer.size(), 1.0 );
			for ( size_t I = 0; I < _vLayer.size(); ++I ) {
				const MX_NODE & nNode = _vNodes[_vLayer[I]];
				double dSum = 0.0;
				size_t sCount = 0;
				if ( _bUp ) {
					for ( uint32_t M : nNode.vUp ) { dSum += _vNodes[M].dX + _vNodes[M].dWidth / 2.0; }
					sCount += nNode.vUp.size();
				}
				if ( _bDown ) {
					for ( uint32_t M : nNode.vDown ) { dSum += _vNodes[M].dX + _vNodes[M].dWidth / 2.0; }
					sCount += nNode.vDown.size();
				}
				vWant[I] = sCount ? dSum / double( sCount ) : nNode.dX + nNode.dWidth / 2.0;
				vWeight[I] = nNode.bDummy ? 4.0 : double( std::max<size_t>( sCount, 1 ) );
			}
			PlaceLayer( _vNodes, _vLayer, vWant, vWeight, _mMetrics );
		};
		const size_t sLayers = _vLayers.size();
		for ( uint32_t I = 0; I < 8; ++I ) {
			for ( size_t L = 1; L < sLayers; ++L ) { fPass( _vLayers[L], true, false ); }
			for ( size_t L = sLayers - 1; L--; ) { fPass( _vLayers[L], false, true ); }
		}
		for ( size_t L = 0; L < sLayers; ++L ) { fPass( _vLayers[L], true, true ); }
	}

	/**
	 * Places the nodes of one layer at the positions nearest to the ones they want without overlapping (weighted isotonic regression).
	 *
	 * \param _vNodes The nodes.
	 * \param _vLayer The ordered layer.
	 * \param _vWant The wanted centers.
	 * \param _vWeight The weights.
	 * \param _mMetrics The sizes to use.
	 **/
	void CDisasmFlowGraph::PlaceLayer( std::vector<MX_NODE> &_vNodes, const std::vector<uint32_t> &_vLayer, const std::vector<double> &_vWant,
		const std::vector<double> &_vWeight, const MX_METRICS &_mMetrics ) {
		const size_t sCount = _vLayer.size();
		if ( !sCount ) { return; }
		std::vector<double> vOffset( sCount, 0.0 );
		for ( size_t I = 1; I < sCount; ++I ) {
			vOffset[I] = vOffset[I-1] + _vNodes[_vLayer[I-1]].dWidth + Gap( _vNodes[_vLayer[I-1]], _vNodes[_vLayer[I]], _mMetrics );
		}
		struct MX_POOL {
			double															dSum;
			double															dWeight;
			size_t															sCount;
		};
		std::vector<MX_POOL> vPools;
		vPools.reserve( sCount );
		for ( size_t I = 0; I < sCount; ++I ) {
			const double dTarget = _vWant[I] - _vNodes[_vLayer[I]].dWidth / 2.0 - vOffset[I];
			const double dWeight = std::max( _vWeight[I], 1e-6 );
			vPools.push_back( { dTarget * dWeight, dWeight, 1 } );
			while ( vPools.size() >= 2 ) {
				const MX_POOL & pB = vPools[vPools.size()-1];
				const MX_POOL & pA = vPools[vPools.size()-2];
				if ( pA.dSum / pA.dWeight <= pB.dSum / pB.dWeight ) { break; }
				const MX_POOL pMerged = { pA.dSum + pB.dSum, pA.dWeight + pB.dWeight, pA.sCount + pB.sCount };
				vPools.pop_back();
				vPools.back() = pMerged;
			}
		}
		size_t sIdx = 0;
		for ( const auto & pPool : vPools ) {
			const double dValue = pPool.dSum / pPool.dWeight;
			for ( size_t I = 0; I < pPool.sCount && sIdx < sCount; ++I, ++sIdx ) { _vNodes[_vLayer[sIdx]].dX = dValue + vOffset[sIdx]; }
		}
	}

	/**
	 * Gets the space between two neighboring nodes.
	 *
	 * \param _nLeft The left node.
	 * \param _nRight The right node.
	 * \param _mMetrics The sizes to use.
	 * \return Returns the space.
	 **/
	double CDisasmFlowGraph::Gap( const MX_NODE &_nLeft, const MX_NODE &_nRight, const MX_METRICS &_mMetrics ) {
		if ( _nLeft.bDummy && _nRight.bDummy ) { return double( _mMetrics.i32LaneGap ); }
		if ( _nLeft.bDummy || _nRight.bDummy ) { return double( std::max( _mMetrics.i32LaneGap, _mMetrics.i32NodeGap / 2 ) ); }
		return double( _mMetrics.i32NodeGap );
	}

	/**
	 * Removes points of a route that lie on a straight line between their neighbors.
	 *
	 * \param _vPoints The route.
	 **/
	void CDisasmFlowGraph::Simplify( std::vector<MX_POINT> &_vPoints ) {
		std::vector<MX_POINT> vOut;
		vOut.reserve( _vPoints.size() );
		for ( const auto & pPoint : _vPoints ) {
			if ( !vOut.empty() && vOut.back().i32X == pPoint.i32X && vOut.back().i32Y == pPoint.i32Y ) { continue; }
			if ( vOut.size() >= 2 ) {
				const MX_POINT & pA = vOut[vOut.size()-2];
				const MX_POINT & pB = vOut.back();
				if ( (pA.i32X == pB.i32X && pB.i32X == pPoint.i32X) || (pA.i32Y == pB.i32Y && pB.i32Y == pPoint.i32Y) ) { vOut.back() = pPoint; continue; }
			}
			vOut.push_back( pPoint );
		}
		_vPoints = std::move( vOut );
	}

}	// namespace mx
