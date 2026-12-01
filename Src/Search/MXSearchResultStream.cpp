#include "MXSearchResultStream.h"

#include <algorithm>
#include <cstring>


namespace mx {

	CSearchResultStream::CSearchResultStream() :
		m_hFile( INVALID_HANDLE_VALUE ),
		m_pui8Buffer( nullptr ),
		m_sBufferFill( 0 ),
		m_sBufferPos( 0 ),
		m_ui64FileSize( 0 ),
		m_ui64Pos( 0 ),
		m_pi64Progress( nullptr ),
		m_plHurry( nullptr ),
		m_bUncached( false ),
		m_bWriting( false ),
		m_bBackground( false ) {
	}
	CSearchResultStream::~CSearchResultStream() {
		Close();
		if ( m_pui8Buffer ) {
			::VirtualFree( m_pui8Buffer, 0, MEM_RELEASE );
			m_pui8Buffer = nullptr;
		}
		if ( m_bBackground ) {
			::SetThreadPriority( ::GetCurrentThread(), THREAD_MODE_BACKGROUND_END );
			m_bBackground = false;
		}
	}

	// == Functions.
	/**
	 * Creates a file (replacing any existing file) and opens it for writing.
	 *
	 * \param _pwcPath The path of the file.
	 * \return Returns true if the file was created.
	 **/
	bool CSearchResultStream::OpenForWrite( const wchar_t * _pwcPath ) {
		Close();
		if ( !_pwcPath || !AllocBuffer() ) { return false; }
		m_hFile = ::CreateFileW( _pwcPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING, NULL );
		m_bUncached = m_hFile != INVALID_HANDLE_VALUE;
		if ( !m_bUncached ) {
			m_hFile = ::CreateFileW( _pwcPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL );
		}
		if ( m_hFile == INVALID_HANDLE_VALUE ) { return false; }
		m_bWriting = true;
		return true;
	}

	/**
	 * Opens an existing file for reading.
	 *
	 * \param _pwcPath The path of the file.
	 * \return Returns true if the file was opened.
	 **/
	bool CSearchResultStream::OpenForRead( const wchar_t * _pwcPath ) {
		Close();
		if ( !_pwcPath || !AllocBuffer() ) { return false; }
		m_hFile = ::CreateFileW( _pwcPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
		m_bUncached = m_hFile != INVALID_HANDLE_VALUE;
		if ( !m_bUncached ) {
			m_hFile = ::CreateFileW( _pwcPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
		}
		if ( m_hFile == INVALID_HANDLE_VALUE ) { return false; }
		LARGE_INTEGER liSize;
		if ( !::GetFileSizeEx( m_hFile, &liSize ) || liSize.QuadPart < 0 ) {
			Close();
			return false;
		}
		m_ui64FileSize = static_cast<uint64_t>(liSize.QuadPart);
		m_bWriting = false;
		return true;
	}

	/**
	 * Writes bytes.  The bytes are buffered and reach the disk in large blocks.
	 *
	 * \param _pvData The bytes to write.
	 * \param _ui64Size The number of bytes to write.
	 * \return Returns true if the bytes were written.  Returns false on an error or if the write was cancelled.
	 **/
	bool CSearchResultStream::Write( const void * _pvData, uint64_t _ui64Size ) {
		if ( !m_bWriting || m_hFile == INVALID_HANDLE_VALUE || !m_pui8Buffer ) { return false; }
		if ( !_ui64Size ) { return true; }
		if ( !_pvData ) { return false; }
		const uint8_t * pui8Src = static_cast<const uint8_t *>(_pvData);
		while ( _ui64Size ) {
			const size_t sCopy = static_cast<size_t>(std::min<uint64_t>( _ui64Size, MX_BUFFER_SIZE - m_sBufferFill ));
			std::memcpy( m_pui8Buffer + m_sBufferFill, pui8Src, sCopy );
			m_sBufferFill += sCopy;
			pui8Src += sCopy;
			_ui64Size -= sCopy;
			m_ui64Pos += sCopy;
			if ( m_sBufferFill == MX_BUFFER_SIZE ) {
				if ( !FlushBuffer( false ) ) { return false; }
			}
		}
		return true;
	}

	/**
	 * Reads bytes.  The disk is read in large blocks.
	 *
	 * \param _pvData Receives the bytes.
	 * \param _ui64Size The number of bytes to read.
	 * \return Returns true if all of the bytes were read.
	 **/
	bool CSearchResultStream::Read( void * _pvData, uint64_t _ui64Size ) {
		if ( m_bWriting || m_hFile == INVALID_HANDLE_VALUE || !m_pui8Buffer ) { return false; }
		if ( !_ui64Size ) { return true; }
		if ( !_pvData ) { return false; }
		uint8_t * pui8Dst = static_cast<uint8_t *>(_pvData);
		while ( _ui64Size ) {
			if ( m_sBufferPos == m_sBufferFill ) {
				if ( !FillBuffer() ) { return false; }
			}
			const size_t sCopy = static_cast<size_t>(std::min<uint64_t>( _ui64Size, m_sBufferFill - m_sBufferPos ));
			std::memcpy( pui8Dst, m_pui8Buffer + m_sBufferPos, sCopy );
			m_sBufferPos += sCopy;
			pui8Dst += sCopy;
			_ui64Size -= sCopy;
			m_ui64Pos += sCopy;
		}
		return true;
	}

	/**
	 * Writes any buffered bytes and sets the final size of a file that is being written.  Must be called before closing a file that was
	 *	written, or the end of the data is lost.
	 *
	 * \return Returns true if everything was written.
	 **/
	bool CSearchResultStream::Finish() {
		if ( !m_bWriting || m_hFile == INVALID_HANDLE_VALUE ) { return false; }
		const uint64_t ui64Size = m_ui64Pos;
		if ( !FlushBuffer( true ) ) { return false; }
		if ( m_bUncached ) {
			FILE_END_OF_FILE_INFO eofiInfo;
			eofiInfo.EndOfFile.QuadPart = static_cast<LONGLONG>(ui64Size);
			::SetFileInformationByHandle( m_hFile, FileEndOfFileInfo, &eofiInfo, sizeof( eofiInfo ) );
		}
		return true;
	}

	/**
	 * Closes the file without writing buffered bytes.
	 **/
	void CSearchResultStream::Close() {
		if ( m_hFile != INVALID_HANDLE_VALUE ) {
			::CloseHandle( m_hFile );
			m_hFile = INVALID_HANDLE_VALUE;
		}
		m_sBufferFill = 0;
		m_sBufferPos = 0;
		m_ui64FileSize = 0;
		m_ui64Pos = 0;
		m_bWriting = false;
		m_bUncached = false;
	}

	/**
	 * Gets the number of bytes that can still be read.
	 *
	 * \return Returns the number of bytes between the read position and the end of the file.
	 **/
	uint64_t CSearchResultStream::Remaining() const {
		if ( m_bWriting ) { return 0; }
		return (m_ui64Pos <= m_ui64FileSize) ? (m_ui64FileSize - m_ui64Pos) : 0;
	}

	/**
	 * Puts the calling thread into background mode (low CPU and disk priority) until the given flag becomes non-zero, at which point the
	 *	thread leaves background mode and raises its priority before writing its next block.
	 *
	 * \param _plHurry The flag that ends background mode.
	 **/
	void CSearchResultStream::SetBackgroundMode( volatile LONG * _plHurry ) {
		m_plHurry = _plHurry;
		if ( !m_bBackground && _plHurry && !(*_plHurry) ) {
			m_bBackground = ::SetThreadPriority( ::GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN ) != FALSE;
		}
	}

	/**
	 * Allocates the buffer.
	 *
	 * \return Returns true if the buffer exists.
	 **/
	bool CSearchResultStream::AllocBuffer() {
		if ( !m_pui8Buffer ) {
			m_pui8Buffer = static_cast<uint8_t *>(::VirtualAlloc( NULL, MX_BUFFER_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE ));
		}
		return m_pui8Buffer != nullptr;
	}

	/**
	 * Writes the buffered bytes to the disk.  When writing uncached, the bytes are padded to the alignment first.
	 *
	 * \param _bFinal If true, the buffer may be partial (the end of the file).
	 * \return Returns true if the bytes were written.
	 **/
	bool CSearchResultStream::FlushBuffer( bool _bFinal ) {
		if ( !m_sBufferFill ) { return true; }
		if ( m_pi64Progress && ::InterlockedCompareExchange64( m_pi64Progress, 0, 0 ) < 0 ) { return false; }
		CheckHurry();
		size_t sToWrite = m_sBufferFill;
		if ( m_bUncached ) {
			if ( !_bFinal && (sToWrite % MX_ALIGN) ) { return false; }
			const size_t sPadded = (sToWrite + MX_ALIGN - 1) / MX_ALIGN * MX_ALIGN;
			if ( sPadded > MX_BUFFER_SIZE ) { return false; }
			std::memset( m_pui8Buffer + sToWrite, 0, sPadded - sToWrite );
			sToWrite = sPadded;
		}
		DWORD dwWritten = 0;
		if ( !::WriteFile( m_hFile, m_pui8Buffer, static_cast<DWORD>(sToWrite), &dwWritten, NULL ) || dwWritten != sToWrite ) { return false; }
		if ( m_pi64Progress ) { ::InterlockedExchangeAdd64( m_pi64Progress, static_cast<LONG64>(m_sBufferFill) ); }
		m_sBufferFill = 0;
		return true;
	}

	/**
	 * Loads the next block of the file into the buffer.
	 *
	 * \return Returns true if at least one byte was loaded.
	 **/
	bool CSearchResultStream::FillBuffer() {
		m_sBufferPos = 0;
		m_sBufferFill = 0;
		DWORD dwRead = 0;
		if ( !::ReadFile( m_hFile, m_pui8Buffer, static_cast<DWORD>(MX_BUFFER_SIZE), &dwRead, NULL ) ) { return false; }
		m_sBufferFill = dwRead;
		return dwRead != 0;
	}

	/**
	 * Leaves background mode if it was asked to.
	 **/
	void CSearchResultStream::CheckHurry() {
		if ( m_bBackground && m_plHurry && (*m_plHurry) ) {
			::SetThreadPriority( ::GetCurrentThread(), THREAD_MODE_BACKGROUND_END );
			::SetThreadPriority( ::GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL );
			m_bBackground = false;
		}
	}

}	// namespace mx
