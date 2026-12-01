#include "MXSearchResultBase.h"

#include <algorithm>

namespace mx {

	CSearchResultBase::CSearchResultBase() {
	}
	CSearchResultBase::~CSearchResultBase() {
	}

	// == Functions.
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
	bool CSearchResultBase::WriteBytes( CFile &_fFile, const void * _pvData, uint64_t _ui64Size, volatile LONG64 * _pi64Progress ) {
		if ( !_ui64Size ) { return true; }
		if ( !_pvData ) { return false; }
		const uint8_t * pui8Src = static_cast<const uint8_t *>(_pvData);
		constexpr uint64_t ui64Piece = 16ULL * 1024ULL * 1024ULL;
		while ( _ui64Size ) {
			if ( _pi64Progress && ::InterlockedCompareExchange64( _pi64Progress, 0, 0 ) < 0 ) { return false; }
			const DWORD dwThis = static_cast<DWORD>(std::min( _ui64Size, ui64Piece ));
			DWORD dwWritten = 0;
			if ( !_fFile.Write( pui8Src, dwThis, &dwWritten ) || dwWritten != dwThis ) { return false; }
			pui8Src += dwThis;
			_ui64Size -= dwThis;
			if ( _pi64Progress ) { ::InterlockedExchangeAdd64( _pi64Progress, static_cast<LONG64>(dwThis) ); }
		}
		return true;
	}

	/**
	 * Reads bytes from a file in pieces small enough for the file API.
	 *
	 * \param _fFile The file, opened for reading.
	 * \param _pvData Receives the bytes.
	 * \param _ui64Size The number of bytes to read.
	 * \return Returns true if all of the bytes were read.
	 **/
	bool CSearchResultBase::ReadBytes( CFile &_fFile, void * _pvData, uint64_t _ui64Size ) {
		if ( !_ui64Size ) { return true; }
		if ( !_pvData ) { return false; }
		uint8_t * pui8Dst = static_cast<uint8_t *>(_pvData);
		constexpr uint64_t ui64Piece = 16ULL * 1024ULL * 1024ULL;
		while ( _ui64Size ) {
			const DWORD dwThis = static_cast<DWORD>(std::min( _ui64Size, ui64Piece ));
			DWORD dwRead = 0;
			if ( !_fFile.Read( pui8Dst, dwThis, &dwRead ) || dwRead != dwThis ) { return false; }
			pui8Dst += dwThis;
			_ui64Size -= dwThis;
		}
		return true;
	}

	/**
	 * Gets the number of bytes left in a file after its current position.
	 *
	 * \param _fFile The file.
	 * \return Returns the number of bytes after the current position.
	 **/
	uint64_t CSearchResultBase::Remaining( CFile &_fFile ) {
		const uint64_t ui64Size = _fFile.Size();
		const uint64_t ui64Pos = _fFile.MovePointerBy( 0 );
		return (ui64Pos <= ui64Size) ? (ui64Size - ui64Pos) : 0;
	}

}	// namespace mx
