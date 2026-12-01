#pragma once
#include "../MXMhsX.h"
#include "../Files/MXFile.h"

#include <cstring>

namespace mx {

	class CSearchResultBase {
	public :
		CSearchResultBase();
		virtual ~CSearchResultBase();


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
		 * Writes the results to a file.  The results must not change while they are written.
		 *
		 * \param _fFile The file, opened for writing.
		 * \param _pi64Progress If not nullptr, the number of bytes written is added to it as they are written.
		 * \return Returns true if the results were written.
		 **/
		virtual bool						SaveToFile( CFile &_fFile, volatile LONG64 * _pi64Progress ) const { return false; }

		/**
		 * Replaces the results with results written by SaveToFile().
		 *
		 * \param _fFile The file, opened for reading and positioned at the results.
		 * \return Returns true if the results were read.  On failure the object holds no results or partial results and should be discarded.
		 **/
		virtual bool						LoadFromFile( CFile &_fFile ) { return false; }

		/**
		 * Writes bytes to a file in pieces small enough for the file API.
		 *
		 * \param _fFile The file, opened for writing.
		 * \param _pvData The bytes to write.
		 * \param _ui64Size The number of bytes to write.
		 * \param _pi64Progress If not nullptr, the number of bytes written is added to it as they are written.  If it is negative, writing
		 *	stops (the backup was cancelled).
		 * \return Returns true if all of the bytes were written.
		 **/
		static bool							WriteBytes( CFile &_fFile, const void * _pvData, uint64_t _ui64Size, volatile LONG64 * _pi64Progress );

		/**
		 * Reads bytes from a file in pieces small enough for the file API.
		 *
		 * \param _fFile The file, opened for reading.
		 * \param _pvData Receives the bytes.
		 * \param _ui64Size The number of bytes to read.
		 * \return Returns true if all of the bytes were read.
		 **/
		static bool							ReadBytes( CFile &_fFile, void * _pvData, uint64_t _ui64Size );

		/**
		 * Gets the number of bytes left in a file after its current position.
		 *
		 * \param _fFile The file.
		 * \return Returns the number of bytes after the current position.
		 **/
		static uint64_t						Remaining( CFile &_fFile );

		/**
		 * Writes a value to a file.
		 *
		 * \param _fFile The file, opened for writing.
		 * \param _tValue The value to write.
		 * \param _pi64Progress If not nullptr, the number of bytes written is added to it.
		 * \return Returns true if the value was written.
		 **/
		template <typename _tType>
		static bool							WriteValue( CFile &_fFile, const _tType &_tValue, volatile LONG64 * _pi64Progress ) {
			return WriteBytes( _fFile, &_tValue, sizeof( _tValue ), _pi64Progress );
		}

		/**
		 * Reads a value from a file.
		 *
		 * \param _fFile The file, opened for reading.
		 * \param _tValue Receives the value.
		 * \return Returns true if the value was read.
		 **/
		template <typename _tType>
		static bool							ReadValue( CFile &_fFile, _tType &_tValue ) {
			return ReadBytes( _fFile, &_tValue, sizeof( _tValue ) );
		}


	protected :

	};

}	// namespace mx
