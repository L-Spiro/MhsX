#pragma once
#include "../MXMhsX.h"

#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Colors given to ranges of addresses in a Hex Editor view (Find results, bookmarks, etc.).  Ranges are kept in layers; a later
	 *	layer is drawn over an earlier one, and within a layer a later range is drawn over an earlier one.  Each layer is flattened
	 *	into sorted, non-overlapping segments so that the color of an address is found with a binary search.
	 **/
	class CAddressColors {
	public :
		// == Enumerations.
		/** The layers, from bottom to top. */
		enum MX_LAYERS : uint32_t {
			MX_L_FIND,												/**< Find results. */
			MX_L_BOOKMARKS,											/**< Bookmarks. */
			MX_L_TOTAL
		};


		// == Types.
		/** A colored range of addresses. */
		struct MX_RANGE {
			uint64_t												ui64Start = 0;									/**< The first address. */
			uint64_t												ui64Size = 0;									/**< The number of addresses. */
			COLORREF												crFore = 0;										/**< The text color (MX_RGBA()). */
			COLORREF												crBack = 0;										/**< The background color (MX_RGBA(); alpha below 0xFF blends). */
			const COLORREF *										pcrFore = nullptr;								/**< If not nullptr, the text color is read from here when drawn (a theme color; alpha 0 means none). */
			const COLORREF *										pcrBack = nullptr;								/**< If not nullptr, the background color is read from here when drawn (a theme color; alpha 0 means none). */
			bool													bFore = false;									/**< crFore (or pcrFore) is used. */
			bool													bBack = false;									/**< crBack (or pcrBack) is used. */
		};


		// == Functions.
		/**
		 * Replaces the ranges of a layer.
		 *
		 * \param _lLayer The layer.
		 * \param _vRanges The ranges; later ones are drawn over earlier ones.
		 * \return Returns false if memory ran out (the layer is then empty).
		 **/
		bool														SetLayer( MX_LAYERS _lLayer, const std::vector<MX_RANGE> &_vRanges );

		/**
		 * Removes the ranges of a layer.
		 *
		 * \param _lLayer The layer.
		 **/
		void														ClearLayer( MX_LAYERS _lLayer );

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
		bool														GetColors( uint64_t _ui64Address, COLORREF &_crFore, bool &_bFore, COLORREF &_crBack, bool &_bBack ) const;

		/**
		 * Determines whether any layer has ranges.
		 *
		 * \return Returns true if there are no colored ranges.
		 **/
		bool														Empty() const;


	protected :
		// == Types.
		/** A part of a layer covered by one range. */
		struct MX_SEGMENT {
			uint64_t												ui64Start = 0;									/**< The first address. */
			uint64_t												ui64End = 0;									/**< One past the last address. */
			COLORREF												crFore = 0;										/**< The text color. */
			COLORREF												crBack = 0;										/**< The background color. */
			const COLORREF *										pcrFore = nullptr;								/**< If not nullptr, the text color is read from here. */
			const COLORREF *										pcrBack = nullptr;								/**< If not nullptr, the background color is read from here. */
			bool													bFore = false;									/**< A text color is used. */
			bool													bBack = false;									/**< A background color is used. */
		};


		// == Members.
		/** The segments of each layer, sorted and not overlapping. */
		std::vector<MX_SEGMENT>										m_vLayers[MX_L_TOTAL];


		// == Functions.
		/**
		 * Finds the segment of a layer that covers an address.
		 *
		 * \param _lLayer The layer.
		 * \param _ui64Address The address.
		 * \return Returns the segment or nullptr.
		 **/
		const MX_SEGMENT *											Find( MX_LAYERS _lLayer, uint64_t _ui64Address ) const;
	};

}	// namespace mx
