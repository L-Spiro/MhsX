#pragma once

#include "../MemHack/MXEmulatedProcess.h"
#include "../MXMhsX.h"
#include "MXCopyPasteManager.h"
#include "MXHexEditorInterface.h"
#include "MXHexEditorProcess.h"


namespace mx {

	class CHexEditorCurProcess : public CHexEditorInterface {
	public :
		CHexEditorCurProcess( CEmulatedProcess &_pProcess );
		virtual ~CHexEditorCurProcess();


		// == Functions.
		/**
		 * Gets MHS X's process, through which its own memory or its emulated memory is used (as set for all of MHS X).
		 *
		 * \return Returns the process.
		 **/
		const CEmulatedProcess &			Process() const { return m_pProcess; }

		/**
		 * Gets MHS X's process, through which its own memory or its emulated memory is used (as set for all of MHS X).
		 *
		 * \return Returns the process.
		 **/
		CEmulatedProcess &					Process() { return m_pProcess; }

		// Resets the object back to scratch.
		void								Reset();

		// Gets the text displayed in the tab.
		virtual CSecureWString				TabString() const;

		// Gets the text displayed in the status bar.
		virtual CSecureWString				StatusString() const;

		// Read from the given data stream.
		virtual bool						Read( uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize ) const;

		// Does the given data stream allow insertion and deletion?  Processes return true.
		virtual bool						OverwriteOnly() const { return true; }

		// Is the process itself read-only (regardless of Read Only mode)?
		virtual bool						SourceReadOnly() const { return m_pProcess.IsEmulated() ? !m_pProcess.CanWriteEmulatedMemory() : !m_pProcess.Writeable(); }

		// Insert bytes at a given address.
		virtual bool						Insert( uint64_t /*_ui64Addr*/, const CBuffer &/*_Src*/, uint64_t &/*_ui64Inserted*/ ) { return false; }

		// Overwrite bytes at a given address.
		virtual bool						Overwrite( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize );

		// Delets bytes at a given address.
		virtual bool						Delete( uint64_t _ui64Addr, uint64_t _ui64Size, uint64_t &_ui64Deleted );

		// Performs a Copy operation using the given selection, saved to the given clipboard index.
		virtual bool						Copy( const MX_SELECTION &_sSelection, uint32_t _ui32BytesPerRow, size_t _sClipIdx, const MX_COPYAS &_csParms, CSecureWString &_swsMsg );

		/**
		 * \brief Renders the bytes captured for a clipboard slot by a previous Copy() into one Windows clipboard format.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _uiFormat The clipboard format to produce.
		 * \param _csSink Receives the rendered bytes.
		 * \param _swsMsg Receives an error message on failure.
		 * \return Returns false if nothing is captured for the slot (slot 0 is never captured) or rendering fails.
		 */
		virtual bool						RenderClipboard( size_t _sClipIdx, UINT _uiFormat, CCopySink &_csSink, CSecureWString &_swsMsg ) const override;

		/**
		 * \brief Discards the bytes captured for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 */
		virtual void						ReleaseClipboard( size_t _sClipIdx ) override;

		/**
		 * \brief Gets the Copy parameters of the data held for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _caCopyAs Receives the Copy parameters.
		 * \return Returns false if nothing is held for the slot.
		 */
		virtual bool						ClipboardCopyAs( size_t _sClipIdx, MX_COPYAS &_caCopyAs ) const override;

		/**
		 * \brief Gets the number of raw bytes held for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \return Returns the number of bytes, or 0 if nothing is held for the slot.
		 */
		virtual uint64_t					ClipboardBytes( size_t _sClipIdx ) const override;

		/**
		 * \brief Streams the raw bytes held for a clipboard slot, in order, to a callback.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _fChunk Receives each block of bytes; returning false stops the stream.
		 * \return Returns false if nothing is held for the slot, a read failed, or _fChunk returned false.
		 */
		virtual bool						ReadClipboard( size_t _sClipIdx, const std::function<bool ( const uint8_t *, size_t )> &_fChunk ) const override;

		// Gets the size of the data source.
		virtual uint64_t					Size() const;

		// Gets the interface type.
		virtual MX_HEX_EDITOR_TYPES			Type() const { return MX_HET_CUR_PROCESS; }

		// Default starting address.
		virtual uint64_t					DefaultAddress() const override;

		// Sets the default starting address.
		virtual void						SetDefaultAddress( uint64_t _ui64Addr ) override { m_ui64StartAddress = _ui64Addr; }

		// Does the given range of addresses contain anything real-time?
		virtual bool						RangeContainsRealTime( uint64_t _ui64Start, uint64_t _ui64Total ) const override;

		/**
		 * Gets the parts of a range that can be read (committed pages that are not guard or no-access pages).
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vRanges Receives the readable [start, end) ranges, sorted and merged.
		 * \return Returns true (the gaps between the ranges cannot be read).
		 **/
		virtual bool						ReadableRanges( uint64_t _ui64Start, uint64_t _ui64End, std::vector<std::pair<uint64_t, uint64_t>> &_vRanges ) const override {
			return CHexEditorProcess::GatherReadableRanges( Process(), _ui64Start, _ui64End, _vRanges );
		}

		/**
		 * Gets which bytes of the last Read() were supplied by the emulator.
		 *
		 * \param _ui64Addr The address passed to the last Read().
		 * \param _sSize The size passed to the last Read().
		 * \param _vAvail Receives 1 for each byte that was supplied and 0 for each that was not.
		 * \return Returns true if _vAvail was filled (emulation mode, and the range matches the last Read()).
		 **/
		virtual bool						Availability( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vAvail ) const override {
			return CHexEditorProcess::AvailabilityOf( m_pProcess, _ui64Addr, _sSize, m_ui64LastAddr, m_vLastAvail, _vAvail );
		}

		/**
		 * Gets the address shown for an address (its address in its region when every emulated region is shown).
		 *
		 * \param _ui64Addr The address.
		 * \param _ui64Shown Receives the address to show.
		 * \return Returns true if the address shown differs.
		 **/
		virtual bool						DisplayAddress( uint64_t _ui64Addr, uint64_t &_ui64Shown ) const override { return m_pProcess.DisplayAddress( _ui64Addr, _ui64Shown ); }

		/**
		 * Gets the largest address DisplayAddress() can return.
		 *
		 * \param _ui64Max Receives the largest address.
		 * \return Returns true if DisplayAddress() is used.
		 **/
		virtual bool						DisplayAddressLimit( uint64_t &_ui64Max ) const override { return m_pProcess.DisplayAddressLimit( _ui64Max ); }

		/**
		 * Gets the addresses at which emulated regions start when every region is shown.
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vStarts Receives the addresses.
		 * \return Returns true if every region is shown.
		 **/
		virtual bool						SegmentStarts( uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint64_t> &_vStarts ) const override { return m_pProcess.SegmentStarts( _ui64Start, _ui64End, _vStarts ); }

		// Begins an Undo sequence.  Call before making multiple overwrite operations in a row.
		virtual bool						BeginUndo() { return m_puUndo.BeginUndo(); }

		// Ends an Undo sequence.  Call when done making modifications.
		virtual bool						EndUndo() { return m_puUndo.EndUndo(); }

		// Determines if there are items to undo.
		virtual bool						HasUndo() const;

		// Determines if there are items to redo.
		virtual bool						HasRedo() const;

		// Performs an Undo operation.
		virtual bool						Undo( CSecureWString &_swsStatus );

		// Performs an Redo operation.
		virtual bool						Redo( CSecureWString &_swsStatus );


	protected :
		// == Members.
		// The target process.
		CEmulatedProcess &					m_pProcess;
		// The starting address.
		uint64_t							m_ui64StartAddress = UINT64_MAX;
		/** The bytes captured by Copy() for each internal clipboard slot (slot 0 goes straight to the Windows clipboard). */
		CCopyCapture						m_ccClipBoards[CCopyPasteManager::TotalClipboards];
		/** The Undo/Redo stack of the edits made to the process's memory. */
		CProcessUndo						m_puUndo;
		/** The ID of the process the Undo/Redo stack belongs to (the current process can change). */
		DWORD								m_dwUndoProcId = 0;
		/** The layout of the address space the Undo/Redo stack belongs to (switching to or from emulated memory changes it). */
		uint64_t							m_ui64UndoLayout = 0;
		/** The address of the last Read(). */
		mutable uint64_t					m_ui64LastAddr = 0;
		/** Which bytes of the last Read() were supplied by the emulator (emulation mode only). */
		mutable std::vector<uint8_t>		m_vLastAvail;


		// == Functions.
		/**
		 * Discards the Undo/Redo stack if the current process, or the layout of its address space, is no longer the one it was made for.
		 *
		 * \return Returns true if the stack belongs to the current process and layout.
		 **/
		bool								CheckUndoProcess();
		
	};

}	// namespace mx
