#pragma once

#include "MXDisasmDocument.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CDisasmFlowGraph
	 * \brief The control-flow graph of one function: its basic blocks, the edges between them (with the conditions that choose
	 *	them), and a layered drawing of both with orthogonal edges.
	 *
	 * Build() finds the blocks of the function that holds an address.  The caller then sets the size of each block (SetBlockSize())
	 *	and calls Layout(), which places the blocks in layers (loops go back up along lanes on the right) and routes every edge as a
	 *	run of horizontal and vertical segments.
	 **/
	class CDisasmFlowGraph {
	public :
		// == Enumerations.
		/** Kinds of edges. */
		enum MX_EDGE_KINDS : uint8_t {
			MX_EK_NEXT,																				/**< Execution continues into the next block. */
			MX_EK_JUMP,																				/**< An unconditional jump. */
			MX_EK_TRUE,																				/**< A conditional branch is taken. */
			MX_EK_FALSE,																			/**< A conditional branch is not taken. */
			MX_EK_CASE,																				/**< A case of a jump table (switch). */
		};

		/** Flags of blocks. */
		enum MX_BLOCK_FLAGS : uint8_t {
			MX_BF_ENTRY														= (1U << 0),			/**< The block is the entry of the function. */
			MX_BF_RETURN													= (1U << 1),			/**< The block ends with a return. */
			MX_BF_NO_RETURN													= (1U << 2),			/**< The block ends with a call that never returns. */
			MX_BF_EXTERNAL													= (1U << 3),			/**< The block is outside the function (a jump leaves the function). */
			MX_BF_INDIRECT													= (1U << 4),			/**< The block ends with a jump whose destination is not known. */
			MX_BF_STOP														= (1U << 5),			/**< The block ends with an instruction that stops (halts or always raises an exception). */
		};

		/** Results of Build(). */
		enum MX_BUILD_RESULTS : uint8_t {
			MX_BR_OK,																				/**< The graph was built. */
			MX_BR_NO_FUNCTION,																		/**< No function holds the address. */
			MX_BR_TOO_LARGE,																		/**< The function has too many instructions or blocks to draw. */
			MX_BR_FAILED,																			/**< Memory ran out. */
		};

		/** Limits. */
		enum MX_FLOW_LIMITS : uint32_t {
			MX_FL_MAX_INSTRUCTIONS											= 40000,				/**< The most instructions in a graph. */
			MX_FL_MAX_BLOCKS												= 2000,					/**< The most blocks in a graph. */
			MX_FL_MAX_CASES_SHOWN											= 4,					/**< The most case numbers written on one edge. */
			MX_FL_MAX_OPERAND												= 18,					/**< The most characters of an operand written on an edge. */
			MX_FL_MAX_FLAG_SEARCH											= 4,					/**< The most blocks searched for the instruction that sets the flags a branch tests. */
		};


		// == Types.
		/** A point. */
		struct MX_POINT {
			int32_t															i32X = 0;												/**< The horizontal position. */
			int32_t															i32Y = 0;												/**< The vertical position. */
		};

		/** A basic block. */
		struct MX_BLOCK {
			uint64_t														ui64Start = 0;											/**< The address of the first instruction (the destination, for an external block). */
			uint64_t														ui64End = 0;											/**< One past the last byte of the last instruction. */
			std::vector<uint64_t>											vInstructions;											/**< The addresses of the instructions, in order. */
			uint32_t														ui32Layer = 0;											/**< The layer (row) of the block. */
			int32_t															i32X = 0;												/**< The left of the block. */
			int32_t															i32Y = 0;												/**< The top of the block. */
			int32_t															i32Width = 0;											/**< The width of the block. */
			int32_t															i32Height = 0;											/**< The height of the block. */
			uint8_t															ui8Flags = 0;											/**< MX_BLOCK_FLAGS. */
		};

		/** An edge. */
		struct MX_EDGE {
			uint32_t														ui32From = 0;											/**< The index of the block the edge leaves. */
			uint32_t														ui32To = 0;												/**< The index of the block the edge enters. */
			uint8_t															ui8Kind = MX_EK_NEXT;									/**< MX_EDGE_KINDS. */
			bool															bBack = false;											/**< True if the edge goes back up (a loop). */
			std::wstring													wsLabel;												/**< The condition or cases that choose the edge (can be empty). */
			std::vector<uint32_t>											vCases;													/**< The cases of an MX_EK_CASE edge. */
			std::vector<MX_POINT>											vPoints;												/**< The route, from the bottom of the source to the top of the destination. */
			MX_POINT														pLabel;													/**< The center of the label. */
			int32_t															i32LabelWidth = 0;										/**< The width of the label (0 to use MX_METRICS::i32LabelWidth). */
		};

		/** Sizes used by Layout(). */
		struct MX_METRICS {
			int32_t															i32NodeGap = 36;										/**< The horizontal space between blocks. */
			int32_t															i32LayerGap = 40;										/**< The least vertical space between layers. */
			int32_t															i32TrackGap = 8;										/**< The space between parallel horizontal segments. */
			int32_t															i32LaneGap = 12;										/**< The space between parallel vertical segments. */
			int32_t															i32Margin = 16;											/**< The space around the drawing. */
			int32_t															i32LabelHeight = 16;									/**< The height of a label. */
			int32_t															i32LabelWidth = 48;										/**< The width of the widest label. */
			int32_t															i32Arrow = 8;											/**< The length of an arrowhead. */
			int32_t															i32PortInset = 14;										/**< The least distance between a port and a corner of a block. */
		};


		/** A group of blocks that can be drawn as one block (see Collapse()). */
		struct MX_GROUP {
			std::vector<uint32_t>											vMembers;												/**< The blocks in the group. */
			bool															bCollapsed = true;										/**< True to draw the group as one block. */
		};


		// == Functions.
		/**
		 * Builds the graph of the function that holds an address.
		 *
		 * \param _ddDoc The document.
		 * \param _ui64Address The address.
		 * \return Returns an MX_BUILD_RESULTS value.
		 **/
		uint8_t																Build( const CDisasmDocument &_ddDoc, uint64_t _ui64Address );

		/**
		 * Uses any graph (a call graph, or a graph with collapsed groups) instead of building one.  Edges with blocks that do not exist
		 *	are left out.
		 *
		 * \param _vBlocks The blocks (only ui64Start, ui64End, vInstructions, and ui8Flags are used).
		 * \param _vEdges The edges (only ui32From, ui32To, ui8Kind, wsLabel, and vCases are used).
		 * \param _sEntry The block drawn at the top (if nothing leads to it), or SIZE_MAX.
		 **/
		void																SetGraph( std::vector<MX_BLOCK> &&_vBlocks, std::vector<MX_EDGE> &&_vEdges, size_t _sEntry );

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
		static bool															Collapse( const std::vector<MX_BLOCK> &_vBlocks, const std::vector<MX_EDGE> &_vEdges, size_t _sEntry, const std::vector<MX_GROUP> &_vGroups,
			std::vector<MX_BLOCK> &_vOutBlocks, std::vector<MX_EDGE> &_vOutEdges, size_t &_sOutEntry, std::vector<uint32_t> &_vShownAs, std::vector<uint32_t> &_vGroupOf );

		/**
		 * Forgets the graph.
		 **/
		void																Clear();

		/**
		 * Sets the size of a block (before Layout()).
		 *
		 * \param _sBlock The index of the block.
		 * \param _i32Width The width.
		 * \param _i32Height The height.
		 **/
		void																SetBlockSize( size_t _sBlock, int32_t _i32Width, int32_t _i32Height );

		/**
		 * Sets the width of the label of an edge (before Layout()).
		 *
		 * \param _sEdge The index of the edge.
		 * \param _i32Width The width.
		 **/
		void																SetLabelWidth( size_t _sEdge, int32_t _i32Width );

		/**
		 * Places the blocks and routes the edges.
		 *
		 * \param _mMetrics The sizes to use.
		 **/
		void																Layout( const MX_METRICS &_mMetrics );

		/**
		 * Gets the blocks.
		 *
		 * \return Returns the blocks.
		 **/
		const std::vector<MX_BLOCK> &										Blocks() const { return m_vBlocks; }

		/**
		 * Gets the edges.
		 *
		 * \return Returns the edges.
		 **/
		const std::vector<MX_EDGE> &										Edges() const { return m_vEdges; }

		/**
		 * Finds the block that holds an instruction of the function.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the index of the block, or SIZE_MAX.
		 **/
		size_t																BlockOf( uint64_t _ui64Address ) const;

		/**
		 * Gets the index of the entry block.
		 *
		 * \return Returns the index of the entry block, or SIZE_MAX if the graph is empty.
		 **/
		size_t																Entry() const { return m_sEntry; }

		/**
		 * Gets the function.
		 *
		 * \return Returns the index of the function in CDisasmAnalysis::Functions(), or CDisasmAnalysis::MX_AV_NO_FUNCTION.
		 **/
		uint32_t															Function() const { return m_ui32Function; }

		/**
		 * Gets the entry of the function.
		 *
		 * \return Returns the address of the entry.
		 **/
		uint64_t															Start() const { return m_ui64Start; }

		/**
		 * Gets the number of instructions in the graph.
		 *
		 * \return Returns the number of instructions.
		 **/
		size_t																Instructions() const { return m_sInstructions; }

		/**
		 * Gets the number of blocks of the function (not counting external blocks).
		 *
		 * \return Returns the number of blocks.
		 **/
		size_t																InternalBlocks() const { return m_vRanges.size(); }

		/**
		 * Gets the width of the drawing.
		 *
		 * \return Returns the width.
		 **/
		int32_t																Width() const { return m_i32Width; }

		/**
		 * Gets the height of the drawing.
		 *
		 * \return Returns the height.
		 **/
		int32_t																Height() const { return m_i32Height; }


	protected :
		// == Types.
		/** What is known of an instruction while the graph is built. */
		struct MX_INSTR {
			uint64_t														ui64Next = 0;											/**< The address of the next instruction. */
			uint64_t														ui64FlagsRead = 0;										/**< MX_DIS_STATUS_FLAGS read. */
			uint64_t														ui64FlagsWritten = 0;									/**< MX_DIS_STATUS_FLAGS written. */
			uint64_t														ui64Groups = 0;											/**< MX_DIS_GROUPS. */
			std::vector<std::pair<uint64_t, uint32_t>>						vTargets;												/**< The destinations, with their case numbers (for MX_EK_CASE). */
			uint8_t															ui8Kind = MX_EK_JUMP;									/**< The MX_EDGE_KINDS of the destinations in vTargets. */
			uint8_t															ui8Condition = MX_DC_ALWAYS;							/**< MX_DIS_CONDITION. */
			uint8_t															ui8EndFlags = 0;										/**< MX_BLOCK_FLAGS the instruction gives the block it ends. */
			bool															bEnds = false;											/**< True if the instruction ends its block. */
			bool															bFalls = true;											/**< True if execution can continue to ui64Next. */
		};

		/** The range of an internal block. */
		struct MX_RANGE {
			uint64_t														ui64Start = 0;											/**< The address of the first instruction. */
			uint64_t														ui64End = 0;											/**< One past the last byte. */
			uint32_t														ui32Block = 0;											/**< The index of the block. */
		};

		/** A node of the layout (a block, or a point that a long edge passes through). */
		struct MX_NODE {
			double															dX = 0.0;												/**< The left. */
			double															dWidth = 0.0;											/**< The width. */
			uint32_t														ui32Layer = 0;											/**< The layer. */
			uint32_t														ui32Pos = 0;											/**< The position within the layer. */
			bool															bDummy = false;											/**< True for points of long edges. */
			std::vector<uint32_t>											vUp;													/**< Neighbors in the layer above. */
			std::vector<uint32_t>											vDown;													/**< Neighbors in the layer below. */
		};

		/** A horizontal segment of a route. */
		struct MX_SEGMENT {
			int32_t															i32Min = 0;												/**< The left. */
			int32_t															i32Max = 0;												/**< The right. */
			uint32_t														ui32Edge = 0;											/**< The edge. */
			uint32_t														ui32Hop = 0;											/**< The hop of the edge (or 0/1 for the two horizontals of a back edge). */
			uint32_t														ui32Track = 0;											/**< The track assigned in the channel. */
		};


		// == Members.
		/** The blocks. */
		std::vector<MX_BLOCK>												m_vBlocks;
		/** The edges. */
		std::vector<MX_EDGE>												m_vEdges;
		/** The ranges of the internal blocks, by address. */
		std::vector<MX_RANGE>												m_vRanges;
		/** The entry block. */
		size_t																m_sEntry = SIZE_MAX;
		/** The function. */
		uint32_t															m_ui32Function = CDisasmAnalysis::MX_AV_NO_FUNCTION;
		/** The entry of the function. */
		uint64_t															m_ui64Start = 0;
		/** The number of instructions. */
		size_t																m_sInstructions = 0;
		/** The width of the drawing. */
		int32_t																m_i32Width = 0;
		/** The height of the drawing. */
		int32_t																m_i32Height = 0;


		// == Functions.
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
		void																ConditionLabels( const CDisasmDocument &_ddDoc, const std::map<uint64_t, MX_INSTR> &_mInstrs, uint32_t _ui32Block,
			const std::vector<uint32_t> &_vPreds, const std::vector<uint32_t> &_vPred, std::wstring &_wsTrue, std::wstring &_wsFalse ) const;

		/**
		 * Gets the text of the operands of an instruction, split at the last comma that is not inside brackets.
		 *
		 * \param _ddDoc The document.
		 * \param _ui64Address The address of the instruction.
		 * \param _wsLeft Receives the text before the comma (empty if there is no comma).
		 * \param _wsRight Receives the text after the comma (all of the operands if there is no comma), without a leading #.
		 * \return Returns true if the instruction has operands.
		 **/
		static bool															SplitOperands( const CDisasmDocument &_ddDoc, uint64_t _ui64Address, std::wstring &_wsLeft, std::wstring &_wsRight );

		/**
		 * Makes the labels of the cases of an edge.
		 *
		 * \param _eEdge The edge.
		 **/
		static void															CaseLabel( MX_EDGE &_eEdge );

		/**
		 * Finds the back edges (by depth-first search from the entry) and the layer of each block (the longest path from the entry).
		 *
		 * \param _vRank Receives the order in which the search reached each block.
		 **/
		void																FindLayers( std::vector<uint32_t> &_vRank );

		/**
		 * Orders the nodes of each layer to cross few edges.
		 *
		 * \param _vNodes The nodes.
		 * \param _vLayers The nodes of each layer, ordered on return.
		 **/
		static void															OrderLayers( std::vector<MX_NODE> &_vNodes, std::vector<std::vector<uint32_t>> &_vLayers );

		/**
		 * Counts the edges that cross between two layers.
		 *
		 * \param _vNodes The nodes.
		 * \param _vUpper The upper layer.
		 * \param _vLower The lower layer.
		 * \return Returns the number of crossings.
		 **/
		static uint64_t														Crossings( const std::vector<MX_NODE> &_vNodes, const std::vector<uint32_t> &_vUpper, const std::vector<uint32_t> &_vLower );

		/**
		 * Places the nodes of each layer horizontally, near the nodes they connect to and without overlapping.
		 *
		 * \param _vNodes The nodes.
		 * \param _vLayers The ordered layers.
		 * \param _mMetrics The sizes to use.
		 **/
		static void															PlaceLayers( std::vector<MX_NODE> &_vNodes, const std::vector<std::vector<uint32_t>> &_vLayers, const MX_METRICS &_mMetrics );

		/**
		 * Places the nodes of one layer at the positions nearest to the ones they want without overlapping (weighted isotonic regression).
		 *
		 * \param _vNodes The nodes.
		 * \param _vLayer The ordered layer.
		 * \param _vWant The wanted centers.
		 * \param _vWeight The weights.
		 * \param _mMetrics The sizes to use.
		 **/
		static void															PlaceLayer( std::vector<MX_NODE> &_vNodes, const std::vector<uint32_t> &_vLayer, const std::vector<double> &_vWant,
			const std::vector<double> &_vWeight, const MX_METRICS &_mMetrics );

		/**
		 * Gets the space between two neighboring nodes.
		 *
		 * \param _nLeft The left node.
		 * \param _nRight The right node.
		 * \param _mMetrics The sizes to use.
		 * \return Returns the space.
		 **/
		static double														Gap( const MX_NODE &_nLeft, const MX_NODE &_nRight, const MX_METRICS &_mMetrics );

		/**
		 * Removes points of a route that lie on a straight line between their neighbors.
		 *
		 * \param _vPoints The route.
		 **/
		static void															Simplify( std::vector<MX_POINT> &_vPoints );
	};

}	// namespace mx
