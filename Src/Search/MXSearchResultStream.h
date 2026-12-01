#pragma once
#include "../MXMhsX.h"

#include <cstdint>

namespace mx {

	/**
	 * Reads or writes a search-results backup file sequentially through one large aligned buffer.  The file is opened without system
	 *	caching when possible so that backing up or loading gigabytes of results does not fill RAM with cached file data, and the disk is
	 *	accessed only in large blocks no matter how small the individual reads and writes are.
	 **/
	class CSearchResultStream {
	public :
		CSearchResultStream();
		~CSearchResultStream();


		// == Functions.
		/**
		 * Creates a file (replacing any existing file) and opens it for writing.
		 *
		 * \param _pwcPath The path of the file.
		 * \return Returns true if the file was created.
		 **/
		bool								OpenForWrite( const wchar_t * _pwcPath );

		/**
		 * Opens an existing file for reading.
		 *
		 * \param _pwcPath The path of the file.
		 * \return Returns true if the file was opened.
		 **/
		bool								OpenForRead( const wchar_t * _pwcPath );

		/**
		 * Writes bytes.  The bytes are buffered and reach the disk in large blocks.
		 *
		 * \param _pvData The bytes to write.
		 * \param _ui64Size The number of bytes to write.
		 * \return Returns true if the bytes were written.  Returns false on an error or if the write was cancelled.
		 **/
		bool								Write( const void * _pvData, uint64_t _ui64Size );

		/**
		 * Reads bytes.  The disk is read in large blocks.
		 *
		 * \param _pvData Receives the bytes.
		 * \param _ui64Size The number of bytes to read.
		 * \return Returns true if all of the bytes were read.
		 **/
		bool								Read( void * _pvData, uint64_t _ui64Size );

		/**
		 * Writes any buffered bytes and sets the final size of a file that is being written.  Must be called before closing a file that was
		 *	written, or the end of the data is lost.
		 *
		 * \return Returns true if everything was written.
		 **/
		bool								Finish();

		/**
		 * Closes the file without writing buffered bytes.
		 **/
		void								Close();

		/**
		 * Gets the number of bytes that can still be read.
		 *
		 * \return Returns the number of bytes between the read position and the end of the file.
		 **/
		uint64_t							Remaining() const;

		/**
		 * Sets the counter to which the number of bytes written is added as blocks reach the disk.  If the counter becomes negative, writing
		 *	stops (the write was cancelled).
		 *
		 * \param _pi64Progress The counter, or nullptr.
		 **/
		void								SetProgress( volatile LONG64 * _pi64Progress ) { m_pi64Progress = _pi64Progress; }

		/**
		 * Puts the calling thread into background mode (low CPU and disk priority) until the given flag becomes non-zero, at which point the
		 *	thread leaves background mode and raises its priority before writing its next block.
		 *
		 * \param _plHurry The flag that ends background mode.
		 **/
		void								SetBackgroundMode( volatile LONG * _plHurry );

		/**
		 * Writes a value.
		 *
		 * \param _tValue The value to write.
		 * \return Returns true if the value was written.
		 **/
		template <typename _tType>
		bool								WriteValue( const _tType &_tValue ) { return Write( &_tValue, sizeof( _tValue ) ); }

		/**
		 * Reads a value.
		 *
		 * \param _tValue Receives the value.
		 * \return Returns true if the value was read.
		 **/
		template <typename _tType>
		bool								ReadValue( _tType &_tValue ) { return Read( &_tValue, sizeof( _tValue ) ); }


	protected :
		// == Members.
		/** The file. */
		HANDLE								m_hFile;
		/** The buffer (aligned for uncached disk access). */
		uint8_t *							m_pui8Buffer;
		/** Bytes waiting in the buffer (writing) or bytes loaded into the buffer (reading). */
		size_t								m_sBufferFill;
		/** The read position inside the buffer. */
		size_t								m_sBufferPos;
		/** The size of the file when it was opened for reading. */
		uint64_t							m_ui64FileSize;
		/** The number of bytes read or written so far. */
		uint64_t							m_ui64Pos;
		/** Receives the number of bytes written; writing stops if it becomes negative. */
		volatile LONG64 *					m_pi64Progress;
		/** Ends background mode when it becomes non-zero. */
		volatile LONG *						m_plHurry;
		/** Is the file open without system caching? */
		bool								m_bUncached;
		/** Is the file open for writing? */
		bool								m_bWriting;
		/** Is the thread in background mode? */
		bool								m_bBackground;

		/** The size of the buffer: a multiple of every sector size that uncached access may require. */
		static constexpr size_t				MX_BUFFER_SIZE = 16 * 1024 * 1024;
		/** The alignment of uncached writes. */
		static constexpr size_t				MX_ALIGN = 64 * 1024;


		// == Functions.
		/**
		 * Allocates the buffer.
		 *
		 * \return Returns true if the buffer exists.
		 **/
		bool								AllocBuffer();

		/**
		 * Writes the buffered bytes to the disk.  When writing uncached, the bytes are padded to the alignment first.
		 *
		 * \param _bFinal If true, the buffer may be partial (the end of the file).
		 * \return Returns true if the bytes were written.
		 **/
		bool								FlushBuffer( bool _bFinal );

		/**
		 * Loads the next block of the file into the buffer.
		 *
		 * \return Returns true if at least one byte was loaded.
		 **/
		bool								FillBuffer();

		/**
		 * Leaves background mode if it was asked to.
		 **/
		void								CheckHurry();
	};

}	// namespace mx
