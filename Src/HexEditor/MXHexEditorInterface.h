#pragma once

#include "../MXMhsX.h"
#include "MXCharSets.h"
#include "MXCopyAs.h"
#include "MXCopyFormatter.h"
#include "MXDataFmt.h"
#include "MXSelection.h"

#include <functional>
#include <memory>
#include <vector>

namespace mx {

	class CHexEditorInterface;

	/**
	 * The data a Paste operation inserts, as resolved by CCopyPasteManager::GetPasteData().
	 */
	struct MX_PASTE_DATA {
		std::shared_ptr<CHexEditorInterface>	spSource;								/**< When set, the raw bytes of spSource's copy in slot sSourceSlot are pasted. */
		size_t									sSourceSlot			= 0;				/**< The clipboard slot of spSource that holds the copy. */
		std::vector<uint8_t>					vBytes;									/**< When spSource is not set, these bytes are pasted. */
		uint64_t								ui64Size			= 0;				/**< The total number of bytes to paste. */
	};

	/**
	 * Class CHexEditorInterface
	 * \brief The data source behind a hex-editor tab.
	 *
	 * Instances are always owned by std::shared_ptr (the tab and, after a Copy, CCopyPasteManager), so an interface can register
	 *	itself with CCopyPasteManager during Copy() via weak_from_this().
	 */
	class CHexEditorInterface : public std::enable_shared_from_this<CHexEditorInterface> {
	public :
		virtual ~CHexEditorInterface() {}
		// == Enumerations.
		// Interface types.
		enum MX_HEX_EDITOR_TYPES {
			MX_HET_NONE,
			MX_HET_FILE,
			MX_HET_PROCESS,
			MX_HET_CUR_PROCESS,
			MX_HET_EMULATOR
		};

		// Undo operations.
		enum MX_UNDO_OP {
			MX_UO_INVALID,
			MX_UO_GROUP_START,
			MX_UO_GROUP_END,
			MX_UO_DELETE,
			MX_UO_INSERT,
		};


		// == Types.
		// Read/write buffer.
		typedef std::vector<uint8_t>		CBuffer;

		/** An Undo edit block. */
		struct MX_UNDO {
			MX_UNDO( CHexEditorInterface * _pheiInterface ) :
				pheiInterface( _pheiInterface ),
				bUndoResult( _pheiInterface && _pheiInterface->BeginUndo() ) {
			}
			~MX_UNDO() {
				if ( Ready() ) {
					pheiInterface->EndUndo();
				}
				pheiInterface = nullptr;
			}


			// == Functions.
			// Returns true if the call to BeginUndo() was successful.
			inline bool						Ready() const { return pheiInterface && bUndoResult; }


			// == Members.
			CHexEditorInterface *			pheiInterface = nullptr;
			bool							bUndoResult = false;
		};


		// == Functions.
		// Gets the text displayed in the tab.
		virtual CSecureWString				TabString() const = 0;

		// Gets the text displayed in the status bar.
		virtual CSecureWString				StatusString() const = 0;

		// Read from the given data stream.
		virtual bool						Read( uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize ) const = 0;

		// Does the given data stream allow insertion and deletion?  Processes return true.
		virtual bool						OverwriteOnly() const = 0;

		// Is the given data stream read-only?  True if the data source cannot be written or Read Only mode is on.
		virtual bool						ReadOnly() const { return m_bReadOnlyMode || SourceReadOnly(); }

		/**
		 * Determines whether the data source itself cannot be written (a file opened read-only, a process opened without write
		 *	access), regardless of Read Only mode.
		 *
		 * \return Returns true if the data source cannot be written.
		 **/
		virtual bool						SourceReadOnly() const { return false; }

		/**
		 * Determines whether the data source itself knows which of its bytes differ from the original data (files do).  If so, the
		 *	hex editor shows exactly those bytes as changed (see BytesChanged()), so a change that is undone stops being shown as
		 *	changed.  Otherwise the hex editor highlights the bytes it sees change.
		 *
		 * \return Returns true if BytesChanged() can be used.
		 **/
		virtual bool						TracksChangedBytes() const { return false; }

		/**
		 * Determines whether any byte in a range differs from the original data (see TracksChangedBytes()).
		 *
		 * \param _ui64Addr The address of the first byte.
		 * \param _ui64Size The number of bytes.
		 * \return Returns true if at least one of the bytes is changed.
		 **/
		virtual bool						BytesChanged( uint64_t /*_ui64Addr*/, uint64_t /*_ui64Size*/ ) const { return false; }

		/**
		 * Turns Read Only mode on or off.  In Read Only mode, edits are refused even if the data source can be written.
		 *
		 * \param _bReadOnly If true, Read Only mode is turned on.
		 **/
		void								SetReadOnlyMode( bool _bReadOnly ) { m_bReadOnlyMode = _bReadOnly; }

		/**
		 * Determines whether Read Only mode is on.
		 *
		 * \return Returns true if Read Only mode is on.
		 **/
		bool								ReadOnlyMode() const { return m_bReadOnlyMode; }

		// Insert bytes at a given address.
		virtual bool						Insert( uint64_t _ui64Addr, const CBuffer &_Src, uint64_t &_ui64Inserted ) = 0;

		// Overwrite bytes at a given address.
		virtual bool						Overwrite( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) = 0;

		// Delets bytes at a given address.
		virtual bool						Delete( uint64_t _ui64Addr, uint64_t _ui64Size, uint64_t &_ui64Deleted ) = 0;

		// Performs a Copy operation using the given selection, saved to the given clipboard index.
		virtual bool						Copy( const MX_SELECTION &_sSelection, uint32_t _ui32BytesPerRow, size_t _sClipIdx, const MX_COPYAS &_csParms, CSecureWString &_swsMsg ) = 0;

		/**
		 * \brief Renders the data held for a clipboard slot by a previous Copy() into one Windows clipboard format.
		 *
		 * Called by CCopyPasteManager for deferred rendering (WM_RENDERFORMAT/WM_RENDERALLFORMATS) and available for Paste.  Sources
		 *	that place their data on the Windows clipboard immediately need not hold anything for slot 0.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _uiFormat The clipboard format to produce (one of CCopyFormatter::Formats() for the copy type).
		 * \param _csSink Receives the rendered bytes.
		 * \param _swsMsg Receives an error message on failure.
		 * \return Returns false if the slot holds nothing from this interface or rendering fails.
		 */
		virtual bool						RenderClipboard( size_t /*_sClipIdx*/, UINT /*_uiFormat*/, CCopySink &/*_csSink*/, CSecureWString &/*_swsMsg*/ ) const { return false; }

		/**
		 * \brief Discards the data held for a clipboard slot.  Called by CCopyPasteManager when the slot stops referring to this interface.
		 *
		 * \param _sClipIdx The clipboard slot.
		 */
		virtual void						ReleaseClipboard( size_t /*_sClipIdx*/ ) {}

		/**
		 * \brief Gets the Copy parameters of the data held for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _caCopyAs Receives the Copy parameters.
		 * \return Returns false if nothing is held for the slot.
		 */
		virtual bool						ClipboardCopyAs( size_t /*_sClipIdx*/, MX_COPYAS &/*_caCopyAs*/ ) const { return false; }

		/**
		 * \brief Gets the number of raw bytes held for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \return Returns the number of bytes, or 0 if nothing is held for the slot.
		 */
		virtual uint64_t					ClipboardBytes( size_t /*_sClipIdx*/ ) const { return 0; }

		/**
		 * \brief Streams the raw bytes held for a clipboard slot, in order, to a callback.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _fChunk Receives each block of bytes; returning false stops the stream.
		 * \return Returns false if nothing is held for the slot, a read failed, or _fChunk returned false.
		 */
		virtual bool						ReadClipboard( size_t /*_sClipIdx*/, const std::function<bool ( const uint8_t *, size_t )> &/*_fChunk*/ ) const { return false; }

		/**
		 * \brief Determines whether Paste() is supported (and the source is writable).
		 *
		 * \return Returns true if Paste() can modify this data source.
		 */
		virtual bool						CanPaste() const { return false; }

		/**
		 * \brief Pastes data at an address.
		 *
		 * In Overwrite mode the pasted bytes replace the bytes at the address (extending the data if they run past the end); otherwise
		 *	they are inserted.  The caller groups this with any deletion of the selection into one Undo operation.
		 *
		 * \param _ui64Addr The address at which to paste.
		 * \param _pdData The data to paste (see CCopyPasteManager::GetPasteData()).
		 * \param _bOverwrite If true, Overwrite mode; otherwise Insert mode.
		 * \param _ui64Pasted Receives the number of bytes pasted.
		 * \param _swsMsg Receives an error message on failure.
		 * \return Returns true if the data was pasted.
		 */
		virtual bool						Paste( uint64_t /*_ui64Addr*/, const MX_PASTE_DATA &/*_pdData*/, bool /*_bOverwrite*/, uint64_t &_ui64Pasted, CSecureWString &/*_swsMsg*/ ) {
			_ui64Pasted = 0;
			return false;
		}

		// Gets the size of the data source.
		virtual uint64_t					Size() const = 0;

		// Gets the interface type.
		virtual MX_HEX_EDITOR_TYPES			Type() const = 0 { return MX_HET_NONE; }

		// Default starting address.
		virtual uint64_t					DefaultAddress() const { return 0; }

		// Sets the default starting address.
		virtual void						SetDefaultAddress( uint64_t /*_ui64Addr*/ ) {}

		// Does the given range of addresses contain anything real-time?
		virtual bool						RangeContainsRealTime( uint64_t _ui64Start, uint64_t _ui64Total ) const { return false; }

		/**
		 * Gets the parts of a range that can be read.  Sources whose every address can be read (files) return false.
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vRanges Receives the readable [start, end) ranges, sorted and merged.
		 * \return Returns true if _vRanges was filled.
		 **/
		virtual bool						ReadableRanges( uint64_t /*_ui64Start*/, uint64_t /*_ui64End*/, std::vector<std::pair<uint64_t, uint64_t>> &/*_vRanges*/ ) const { return false; }

		/**
		 * Gets which bytes of the last Read() hold real data.  Sources whose every byte is real (files, processes) return false.
		 *
		 * \param _ui64Addr The address passed to the last Read().
		 * \param _sSize The size passed to the last Read().
		 * \param _vAvail Receives 1 for each byte that holds real data and 0 for each byte that is unavailable.
		 * \return Returns true if _vAvail was filled.
		 **/
		virtual bool						Availability( uint64_t /*_ui64Addr*/, size_t /*_sSize*/, std::vector<uint8_t> &/*_vAvail*/ ) const { return false; }

		/**
		 * Gets the address shown in the address column for an offset, for sources whose addresses are not their offsets.
		 *
		 * \param _ui64Addr The offset.
		 * \param _ui64Shown Receives the address to show.
		 * \return Returns true if _ui64Shown was set.
		 **/
		virtual bool						DisplayAddress( uint64_t /*_ui64Addr*/, uint64_t &/*_ui64Shown*/ ) const { return false; }

		/**
		 * Gets the largest address DisplayAddress() can return (for sizing the address column).
		 *
		 * \param _ui64Max Receives the largest address.
		 * \return Returns true if _ui64Max was set.
		 **/
		virtual bool						DisplayAddressLimit( uint64_t &/*_ui64Max*/ ) const { return false; }

		/**
		 * Gets the offsets at which the parts of a source made of several parts start (each is marked by a line).
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vStarts Receives the offsets in [_ui64Start, _ui64End) at which a part starts.
		 * \return Returns true if the source has parts.
		 **/
		virtual bool						SegmentStarts( uint64_t /*_ui64Start*/, uint64_t /*_ui64End*/, std::vector<uint64_t> &/*_vStarts*/ ) const { return false; }

		// Begins an Undo sequence.  Call before making multiple delete operations in a row.
		virtual bool						BeginUndo() { return false; }

		// Ends an Undo sequence.  Call when done making modifications.
		virtual bool						EndUndo() { return false; }

		// Determines if there are items to undo.
		virtual bool						HasUndo() const { return false; }

		// Determines if there are items to redo.
		virtual bool						HasRedo() const { return false; }

		// Performs an Undo operation.
		virtual bool						Undo( CSecureWString &/*_swsStatus*/ ) { return false; }

		// Performs an Redo operation.
		virtual bool						Redo( CSecureWString &/*_swsStatus*/ ) { return false; }


	protected :
		// == Members.
		/** If true, edits are refused even if the data source can be written (Edit -> Read Only). */
		bool								m_bReadOnlyMode = false;
	};

}	// namespace mx
