#pragma once

#include "../MXMhsX.h"
#include "MXDisasmAnalysis.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmCallGraph
	 * \brief Who calls whom: for every function of an analysis, the functions (and outside addresses, such as imports) it calls and
	 *	the functions that call it, and the neighborhood of a function drawn as a call graph.
	 *
	 * Nodes are numbered with the functions first (a node below Functions() is the index of a function), then the addresses outside
	 *	every function that are called (imports, and calls to code that is not a function).
	 **/
	class CDisasmCallGraph {
	public :
		// == Enumerations.
		/** Kinds of calls. */
		enum MX_CALL_KINDS : uint8_t {
			MX_CK_CALL,																				/**< A call. */
			MX_CK_TAIL,																				/**< A jump to the start of another function (a tail call, or a jump through a known pointer). */
			MX_CK_POINTER,																			/**< A call or jump through a pointer (an import slot). */
		};

		/** Limits. */
		enum MX_CALL_LIMITS : uint32_t {
			MX_CL_MAX_NODES													= 400,					/**< The most nodes of a neighborhood. */
			MX_CL_MAX_EDGES													= 2000,					/**< The most edges of a neighborhood. */
			MX_CL_MAX_DEPTH													= 8,					/**< The deepest a neighborhood reaches. */
		};


		// == Types.
		/** A call from one node to another (in the list of either). */
		struct MX_CALL {
			uint32_t														ui32Node = 0;											/**< The other node. */
			uint32_t														ui32Count = 0;											/**< The number of places that make the call. */
			uint64_t														ui64Site = 0;											/**< The first place that makes the call. */
			uint8_t															ui8Kind = MX_CK_CALL;									/**< MX_CALL_KINDS. */
		};

		/** What a neighborhood includes. */
		struct MX_OPTIONS {
			uint32_t														ui32CallerDepth = 1;									/**< How many levels of callers are shown. */
			uint32_t														ui32CalleeDepth = 2;									/**< How many levels of callees are shown. */
			uint32_t														ui32MaxNodes = 120;										/**< The most nodes. */
			bool															bOutside = true;										/**< True to show calls to imports and to code outside functions. */
		};

		/** A node of a neighborhood. */
		struct MX_GRAPH_NODE {
			uint32_t														ui32Node = 0;											/**< The node. */
			int32_t															i32Depth = 0;											/**< Negative for callers, positive for callees, 0 for the center. */
			bool															bMore = false;											/**< True if the node has callers or callees that are not shown. */
		};

		/** An edge of a neighborhood. */
		struct MX_GRAPH_EDGE {
			uint32_t														ui32From = 0;											/**< The index of the calling node in the neighborhood. */
			uint32_t														ui32To = 0;												/**< The index of the called node in the neighborhood. */
			uint32_t														ui32Count = 0;											/**< The number of places that make the call. */
			uint8_t															ui8Kind = MX_CK_CALL;									/**< MX_CALL_KINDS. */
		};


		// == Functions.
		/**
		 * Finds every call of an analysis.
		 *
		 * \param _daAnalysis The analysis.
		 * \return Returns false if memory ran out.
		 **/
		bool																Build( const CDisasmAnalysis &_daAnalysis );

		/**
		 * Forgets every call.
		 **/
		void																Clear();

		/**
		 * Gets the number of nodes.
		 *
		 * \return Returns the number of functions and outside addresses.
		 **/
		uint32_t															Nodes() const { return m_ui32Functions + uint32_t( m_vOutside.size() ); }

		/**
		 * Gets the number of functions.
		 *
		 * \return Returns the number of functions (the nodes below it are functions).
		 **/
		uint32_t															Functions() const { return m_ui32Functions; }

		/**
		 * Determines whether a node is a function.
		 *
		 * \param _ui32Node The node.
		 * \return Returns true for a function, false for an outside address.
		 **/
		bool																IsFunction( uint32_t _ui32Node ) const { return _ui32Node < m_ui32Functions; }

		/**
		 * Gets the address of a node.
		 *
		 * \param _daAnalysis The analysis the calls were found in.
		 * \param _ui32Node The node.
		 * \return Returns the start of the function, or the outside address.
		 **/
		uint64_t															Address( const CDisasmAnalysis &_daAnalysis, uint32_t _ui32Node ) const;

		/**
		 * Gets the calls a node makes, sorted by the node called.
		 *
		 * \param _ui32Node The node.
		 * \return Returns the calls.
		 **/
		const std::vector<MX_CALL> &										Callees( uint32_t _ui32Node ) const;

		/**
		 * Gets the calls made to a node, sorted by the calling node.
		 *
		 * \param _ui32Node The node.
		 * \return Returns the calls (MX_CALL::ui32Node is the caller).
		 **/
		const std::vector<MX_CALL> &										Callers( uint32_t _ui32Node ) const;

		/**
		 * Gets the neighborhood of a node: its callers and callees to some depth, and every call between them.
		 *
		 * \param _ui32Center The node in the center.
		 * \param _oOptions What to include.
		 * \param _vNodes Receives the nodes (the center first).
		 * \param _vEdges Receives the calls between the nodes.
		 * \return Returns false if the center is not a node or memory ran out.
		 **/
		bool																Neighborhood( uint32_t _ui32Center, const MX_OPTIONS &_oOptions, std::vector<MX_GRAPH_NODE> &_vNodes, std::vector<MX_GRAPH_EDGE> &_vEdges ) const;


	protected :
		// == Members.
		/** The number of functions. */
		uint32_t															m_ui32Functions = 0;
		/** The outside addresses that are called, sorted. */
		std::vector<uint64_t>												m_vOutside;
		/** The calls each node makes. */
		std::vector<std::vector<MX_CALL>>									m_vCallees;
		/** The calls made to each node. */
		std::vector<std::vector<MX_CALL>>									m_vCallers;


		// == Functions.
		/**
		 * Adds a call to a sorted list of calls, or counts it if the list already has a call to the same node.
		 *
		 * \param _vCalls The list.
		 * \param _ui32Node The other node.
		 * \param _ui64Site The place that makes the call.
		 * \param _ui8Kind The MX_CALL_KINDS value.
		 **/
		static void															AddCall( std::vector<MX_CALL> &_vCalls, uint32_t _ui32Node, uint64_t _ui64Site, uint8_t _ui8Kind );
	};

}	// namespace mx
