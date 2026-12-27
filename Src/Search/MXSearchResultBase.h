#pragma once
#include "../Files/MXFile.h"
#include "../MXMhsX.h"
#include "MXSearchResultStream.h"

#include <cstring>
#include <vector>

namespace mx {

	class CSearchResultBase {
	public :
		CSearchResultBase();
		virtual ~CSearchResultBase();


		// == Enumerations.
		/** Region values. */
		enum MX_REGION_VALUES : uint32_t {
			MX_NO_REGION													= UINT32_MAX,			/**< The results are not in an emulated region (process memory). */
		};


		// == Types.
		/**
		 * A run of results that lie in the same emulated region: the region applies to the next ui64Count results, in result order.
		 **/
		struct MX_REGION_RUN {
			uint64_t														ui64Count = 0;			/**< The number of results the run covers. */
			uint64_t														ui64Base = 0;			/**< Subtracted from the address of a result to get its address in the region. */
			uint32_t														ui32Region = MX_NO_REGION;	/**< The region, or MX_NO_REGION. */
		};


		// == Functions.
		// Add a value.
		virtual bool						Add( uint64_t _ui64Address, uint8_t * _pui8Value, uint64_t _ui64Size ) { return false; }

		// Add a reference to a value.
		virtual bool						Add( uint64_t _ui64Address, uint64_t _ui64Size, uint16_t _ui16Data ) { return false; }

		// Finalize the list after a search.
		virtual void						Finalize() {}

		// Gets the total number of results.
		virtual uint64_t					TotalResults() const { return 0; }

		// Locks for reading a value quickly.  Unlock when done with the returned pointer.
		virtual void						Lock() const {}

		// Gets a result by index.  Does not copy the result into a buffer, instead giving back a pointer directly to its internal storage,
		//	which means the caller must finish using the data before the search results are updated in any way.
		virtual bool						GetResultFast( size_t _stIdx, uint64_t &_ui64Address, const uint8_t * &_pui8Value ) const { return false; }

		// Gets a result under the assumption that the object is locked.
		virtual bool						GetResultFast_Locked( size_t _stIdx, uint64_t &_ui64Address, const uint8_t * &_pui8Value,
			size_t &_stSearchIndex, uint64_t &_ui64SearchAccumulator ) const { return false; }

		// Gets the address of a result under the assumption that the object is locked.
		virtual bool						GetResultFast_Locked( size_t _stIdx, uint64_t &_ui64Address,
			size_t &_stSearchIndex, uint64_t &_ui64SearchAccumulator ) const { return false; }

		// Unlocks after done with the buffer returned by GetResultFast().
		virtual void						Unlock() const {}

		// Gets the first and last address.  The last address is the first address that is outside the range of the final item in the list, meaning the final item's address plus the size of that item.
		//	In other words, these addresses represent the entire range of addresses that fully encapsulates all values in the results.
		virtual bool						GetEncapsulatingAddresses( uint64_t &_ui64Start, uint64_t &_ui64End ) const { return false; }

		// Gets the index of the last result whose address is equal to or above the given address.
		virtual uint64_t					GetIndexOfFirstItemWithAddressOrAbove( uint64_t _ui64Address ) const { return static_cast<uint64_t>(-1); }

		// Are copies if the data stored within the results?  If not, relative subsearches cannot be made since there is no "previous" value.
		virtual bool						StoresValues() const { return false; }


		/**
		 * Finds the stored value at an address.  Lookups must be made in ascending address order with the same cursor, which lets each
		 *	lookup continue where the previous one stopped.  The results must not change between lookups.
		 *
		 * \param _ui64Address The address to find.
		 * \param _pui8Value Receives a pointer to the stored value.
		 * \param _ui16Size Receives the size of the stored value.
		 * \param _stCursor The cursor; set it to 0 before the first lookup.
		 * \return Returns true if the address is in the results.
		 **/
		virtual bool						FindValue( uint64_t _ui64Address, const uint8_t * &_pui8Value, uint16_t &_ui16Size, size_t &_stCursor ) const { return false; }

		/** The kinds of search results (stored in backup files). */
		enum MX_RESULT_TYPES : uint32_t {
			MX_RT_NONE,																/**< No results. */
			MX_RT_ADDRESS_VALUE,													/**< CSearchResult1. */
			MX_RT_CHUNKS,															/**< CSearchResult2. */
			MX_RT_REFERENCES,														/**< CSearchResultRef. */
		};

		/**
		 * Gets the kind of results.
		 *
		 * \return Returns one of the MX_RESULT_TYPES values.
		 **/
		virtual uint32_t					ResultType() const { return MX_RT_NONE; }

		/**
		 * Gets the number of bytes SaveToFile() writes.
		 *
		 * \return Returns the number of bytes SaveToFile() writes.
		 **/
		virtual uint64_t					SaveSize() const { return 0; }

		/**
		 * Writes the results to a backup stream.  The results must not change while they are written.
		 *
		 * \param _srsStream The stream, opened for writing.
		 * \return Returns true if the results were written.
		 **/
		virtual bool						SaveToFile( CSearchResultStream &_srsStream ) const { return false; }

		/**
		 * Replaces the results with results written by SaveToFile().
		 *
		 * \param _srsStream The stream, opened for reading and positioned at the results.
		 * \return Returns true if the results were read.  On failure the object holds no results or partial results and should be discarded.
		 **/
		virtual bool						LoadFromFile( CSearchResultStream &_srsStream ) { return false; }

		/**
		 * Sets the regions of the results (in emulation mode) and the layout of the address space they were made in.
		 *
		 * \param _vRuns The runs, in result order, which are moved into this object.  Their counts must add up to TotalResults(), or the
		 *	results are left without regions.
		 * \param _ui64SpaceKey The CProcess::SearchSpaceKey() of the address space the results were made in.
		 **/
		void								SetRegionRuns( std::vector<MX_REGION_RUN> &_vRuns, uint64_t _ui64SpaceKey );

		/**
		 * Copies the regions and layout key of other results with the same addresses in the same order.
		 *
		 * \param _srbOther The results to copy.
		 * \return Returns true if the regions were copied.
		 **/
		bool								CopyRegionRuns( const CSearchResultBase &_srbOther );

		/**
		 * Determines whether the results have regions (they were made in emulation mode).
		 *
		 * \return Returns true if the results have regions.
		 **/
		inline bool							HasRegions() const { return !m_vRegionRuns.empty(); }

		/**
		 * Gets the CProcess::SearchSpaceKey() of the address space the results were made in.
		 *
		 * \return Returns the key (0 for process memory).
		 **/
		inline uint64_t						SpaceKey() const { return m_ui64SpaceKey; }

		/**
		 * Gets the runs of regions.
		 *
		 * \return Returns the runs, in result order.
		 **/
		inline const std::vector<MX_REGION_RUN> &
											RegionRuns() const { return m_vRegionRuns; }

		/**
		 * Gets the region of a result and its address in that region.
		 *
		 * \param _ui64Index The index of the result.
		 * \param _ui64Address The address of the result.
		 * \param _ui32Region Receives the region, or MX_NO_REGION.
		 * \param _ui64RegionAddress Receives the address in the region (_ui64Address when there is no region).
		 * \return Returns true if the result is in a region.
		 **/
		bool								RegionOf( uint64_t _ui64Index, uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64RegionAddress ) const;

		/**
		 * Gets the number of bytes SaveRegions() writes.
		 *
		 * \return Returns the number of bytes SaveRegions() writes.
		 **/
		uint64_t							RegionsSaveSize() const;

		/**
		 * Writes the regions and layout key to a backup stream.
		 *
		 * \param _srsStream The stream, opened for writing.
		 * \return Returns true if the regions were written.
		 **/
		bool								SaveRegions( CSearchResultStream &_srsStream ) const;

		/**
		 * Reads regions written by SaveRegions().  Call after LoadFromFile(), since the runs are checked against TotalResults().
		 *
		 * \param _srsStream The stream, opened for reading and positioned at the regions.
		 * \return Returns true if the regions were read.
		 **/
		bool								LoadRegions( CSearchResultStream &_srsStream );


	protected :
		// == Members.
		/** The runs of regions, in result order (empty for process memory). */
		std::vector<MX_REGION_RUN>			m_vRegionRuns;
		/** The index of the first result of each run. */
		std::vector<uint64_t>				m_vRunStarts;
		/** The CProcess::SearchSpaceKey() of the address space the results were made in. */
		uint64_t							m_ui64SpaceKey = 0;
	};

}	// namespace mx
