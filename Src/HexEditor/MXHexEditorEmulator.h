#pragma once

#include "../Emulator/MXEmulatorSession.h"
#include "../MXMhsX.h"
#include "MXCopyPasteManager.h"
#include "MXHexEditorInterface.h"
#include "MXHexEditorProcess.h"

#include <memory>
#include <vector>


namespace mx {

	/**
	 * Class CHexEditorEmulator
	 * \brief The emulated memory of an emulator, as a hex-editor data source.
	 *
	 * Shows one region of the emulator (offset 0 is the region's first address) or every region stacked one after the other (each
	 *	region starts on a multiple of 256 bytes, and the addresses shown start over at each region).  Bytes the emulator does not
	 *	supply are shown as unavailable rather than as values.
	 **/
	class CHexEditorEmulator : public CHexEditorInterface {
	public :
		CHexEditorEmulator( const std::shared_ptr<CEmulatorSession> &_spSession );
		virtual ~CHexEditorEmulator();


		// == Enumerations.
		/** Views. */
		enum MX_VIEWS : uint32_t {
			MX_V_STACKED												= 0xFFFFFFFF,			/**< Every region, stacked. */
		};

		/** Layout constants. */
		enum MX_LAYOUT : uint64_t {
			MX_L_STACK_ALIGN											= 0x100,				/**< Each stacked region starts on a multiple of this. */
			MX_L_STACK_MAX_REGION										= 0x0001000000000000ULL,	/**< The most bytes of one region shown in the stacked view. */
			MX_L_MAX_PROBES												= 32,					/**< The most reads made past unreadable bytes in one Read(). */
			MX_L_PROBE_MS												= 100,					/**< The longest time, in milliseconds, one Read() spends reading past unreadable bytes. */
		};


		// == Types.
		/** One region's place in the view. */
		struct MX_SEGMENT {
			uint32_t													ui32Region = 0;			/**< The region. */
			uint64_t													ui64Offset = 0;			/**< The offset of the region's first address in the view. */
			uint64_t													ui64Size = 0;			/**< The number of bytes of the region in the view. */
			uint64_t													ui64First = 0;			/**< The region's first address. */
			uint32_t													ui32Flags = 0;			/**< The region's flags. */
			bool														bReadOnly = false;		/**< True if the region is described as read-only. */
			CSecureWString												swsName;				/**< The region's name. */
		};


		// == Functions.
		/**
		 * Gets the emulator.
		 *
		 * \return Returns the session.
		 **/
		const std::shared_ptr<CEmulatorSession> &						Session() const { return m_spSession; }

		/**
		 * Selects the region to show, or MX_V_STACKED for every region.
		 *
		 * \param _ui32View The region or MX_V_STACKED.
		 **/
		void															SetView( uint32_t _ui32View );

		/**
		 * Gets the region shown, or MX_V_STACKED.
		 *
		 * \return Returns the view.
		 **/
		uint32_t														View() const { return m_ui32View; }

		/**
		 * Rebuilds the layout if the emulator's regions changed.
		 *
		 * \return Returns true if the layout changed.
		 **/
		bool															SyncLayout();

		/**
		 * Gets the regions in the view.
		 *
		 * \return Returns the segments, in order.
		 **/
		const std::vector<MX_SEGMENT> &									Segments() const { return m_vSegments; }

		/**
		 * Finds the region and address of an offset in the view.
		 *
		 * \param _ui64Offset The offset.
		 * \param _sSegment Receives the index of the segment.
		 * \param _ui64Address Receives the address in the region.
		 * \return Returns true if the offset is inside a region (not in the space between stacked regions).
		 **/
		bool															Locate( uint64_t _ui64Offset, size_t &_sSegment, uint64_t &_ui64Address ) const;

		/**
		 * Gets the offset in the view of an address of a region.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the address is in the view.
		 **/
		bool															OffsetOf( uint32_t _ui32Region, uint64_t _ui64Address, uint64_t &_ui64Offset ) const;

		/**
		 * Describes an offset of the view (region and address).
		 *
		 * \param _ui64Offset The offset.
		 * \return Returns the region's name and the address, such as CPU Bus:$8000.
		 **/
		CSecureWString													DescribeOffset( uint64_t _ui64Offset ) const;

		/**
		 * Determines whether the last Read() failed because the emulator stopped responding.
		 *
		 * \return Returns true if a call failed during the last Read().
		 **/
		bool															LastReadFailed() const { return m_bLastReadFailed; }

		/**
		 * Gets the text displayed in the tab.
		 *
		 * \return Returns the emulator, its process ID, and the region shown.
		 **/
		virtual CSecureWString											TabString() const override;

		/**
		 * Gets the text displayed in the status bar.
		 *
		 * \return Returns the same text as TabString().
		 **/
		virtual CSecureWString											StatusString() const override;

		/**
		 * Reads bytes of the view, stopping at the end of the view.  Bytes the emulator does not supply read as 0xFF and are marked
		 *	unavailable (see Availability()).
		 *
		 * \param _ui64Addr The offset of the first byte.
		 * \param _bDst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns false only if memory could not be allocated.
		 **/
		virtual bool													Read( uint64_t _ui64Addr, CBuffer &_bDst, size_t _sSize ) const override;

		/**
		 * Determines whether bytes can only be overwritten (emulated memory cannot grow or shrink).
		 *
		 * \return Returns true.
		 **/
		virtual bool													OverwriteOnly() const override { return true; }

		/**
		 * Determines whether emulated memory cannot be written (no WriteEmulatedMemory() export, or every region shown is read-only).
		 *
		 * \return Returns true if the view cannot be written.
		 **/
		virtual bool													SourceReadOnly() const override;

		/**
		 * Inserts bytes.  Emulated memory cannot grow, so nothing is inserted.
		 *
		 * \param _ui64Addr Unused.
		 * \param _Src Unused.
		 * \param _ui64Inserted Receives 0.
		 * \return Returns false.
		 **/
		virtual bool													Insert( uint64_t /*_ui64Addr*/, const CBuffer &/*_Src*/, uint64_t &_ui64Inserted ) override { _ui64Inserted = 0; return false; }

		/**
		 * Overwrites bytes of the view, stopping at the first byte the emulator does not accept.
		 *
		 * \param _ui64Addr The offset of the first byte.
		 * \param _pvSrc The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if every byte was written.
		 **/
		virtual bool													Overwrite( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize ) override;

		/**
		 * Deletes bytes.  Emulated memory cannot shrink, so nothing is deleted.
		 *
		 * \param _ui64Addr Unused.
		 * \param _ui64Size Unused.
		 * \param _ui64Deleted Receives 0.
		 * \return Returns false.
		 **/
		virtual bool													Delete( uint64_t /*_ui64Addr*/, uint64_t /*_ui64Size*/, uint64_t &_ui64Deleted ) override { _ui64Deleted = 0; return false; }

		/**
		 * Copies the selection, capturing the bytes now (emulated memory can change at any moment).
		 *
		 * \param _sSelection The selection.
		 * \param _ui32BytesPerRow The bytes per row of the view.
		 * \param _sClipIdx The clipboard slot.
		 * \param _csParms How the bytes are copied.
		 * \param _swsMsg Receives an error message on failure.
		 * \return Returns true if the bytes were copied.
		 **/
		virtual bool													Copy( const MX_SELECTION &_sSelection, uint32_t _ui32BytesPerRow, size_t _sClipIdx, const MX_COPYAS &_csParms, CSecureWString &_swsMsg ) override;

		/**
		 * \brief Renders the bytes captured for a clipboard slot by a previous Copy() into one Windows clipboard format.
		 *
		 * \param _sClipIdx The clipboard slot.
		 * \param _uiFormat The clipboard format to produce.
		 * \param _csSink Receives the rendered bytes.
		 * \param _swsMsg Receives an error message on failure.
		 * \return Returns false if nothing is captured for the slot or rendering fails.
		 */
		virtual bool													RenderClipboard( size_t _sClipIdx, UINT _uiFormat, CCopySink &_csSink, CSecureWString &_swsMsg ) const override;

		/**
		 * \brief Discards the bytes captured for a clipboard slot.
		 *
		 * \param _sClipIdx The clipboard slot.
		 */
		virtual void													ReleaseClipboard( size_t _sClipIdx ) override;

		/**
		 * Gets the size of the view.
		 *
		 * \return Returns the number of bytes in the view.
		 **/
		virtual uint64_t												Size() const override { return m_ui64Size; }

		/**
		 * Gets the kind of data source.
		 *
		 * \return Returns MX_HET_EMULATOR.
		 **/
		virtual MX_HEX_EDITOR_TYPES										Type() const override { return MX_HET_EMULATOR; }

		/**
		 * Determines whether a range of the view can change by itself (anything but ROM).
		 *
		 * \param _ui64Start The offset of the first byte.
		 * \param _ui64Total The number of bytes.
		 * \return Returns true if any region in the range can change while the guest runs.
		 **/
		virtual bool													RangeContainsRealTime( uint64_t _ui64Start, uint64_t _ui64Total ) const override;

		/**
		 * Gets the parts of a range that hold emulated memory (the space between stacked regions is excluded).
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vRanges Receives the [start, end) ranges, sorted and merged.
		 * \return Returns true.
		 **/
		virtual bool													ReadableRanges( uint64_t _ui64Start, uint64_t _ui64End, std::vector<std::pair<uint64_t, uint64_t>> &_vRanges ) const override;

		/**
		 * Gets which bytes of the last Read() were supplied by the emulator.
		 *
		 * \param _ui64Addr The address passed to the last Read().
		 * \param _sSize The size passed to the last Read().
		 * \param _vAvail Receives 1 for each byte that was supplied and 0 for each that was not, for the bytes the last Read() returned.
		 * \return Returns true if _vAvail was filled (the range matches the last Read()).
		 **/
		virtual bool													Availability( uint64_t _ui64Addr, size_t _sSize, std::vector<uint8_t> &_vAvail ) const override;

		/**
		 * Gets the address shown for an offset (the address in its region).
		 *
		 * \param _ui64Addr The offset.
		 * \param _ui64Shown Receives the address to show.
		 * \return Returns true.
		 **/
		virtual bool													DisplayAddress( uint64_t _ui64Addr, uint64_t &_ui64Shown ) const override;

		/**
		 * Gets the largest address shown (for sizing the address column).
		 *
		 * \param _ui64Max Receives the largest address.
		 * \return Returns true if there is at least one region.
		 **/
		virtual bool													DisplayAddressLimit( uint64_t &_ui64Max ) const override;

		/**
		 * Gets the offsets at which stacked regions start.
		 *
		 * \param _ui64Start The start of the range.
		 * \param _ui64End The end of the range.
		 * \param _vStarts Receives the offsets in [_ui64Start, _ui64End) at which a region (other than the first) starts.
		 * \return Returns true if the view is stacked.
		 **/
		virtual bool													SegmentStarts( uint64_t _ui64Start, uint64_t _ui64End, std::vector<uint64_t> &_vStarts ) const override;

		/**
		 * Begins an Undo group.
		 *
		 * \return Returns true if the group was begun.
		 **/
		virtual bool													BeginUndo() override { return m_puUndo.BeginUndo(); }

		/**
		 * Ends an Undo group.
		 *
		 * \return Returns true if a group was open.
		 **/
		virtual bool													EndUndo() override { return m_puUndo.EndUndo(); }

		/**
		 * Determines if there are items to undo.
		 *
		 * \return Returns true if Undo() would undo something.
		 **/
		virtual bool													HasUndo() const override { return m_puUndo.HasUndo(); }

		/**
		 * Determines if there are items to redo.
		 *
		 * \return Returns true if Redo() would redo something.
		 **/
		virtual bool													HasRedo() const override { return m_puUndo.HasRedo(); }

		/**
		 * Performs an Undo operation.
		 *
		 * \param _swsStatus Receives the text for the status bar.
		 * \return Returns true if the operation succeeded (or there was nothing to undo).
		 **/
		virtual bool													Undo( CSecureWString &_swsStatus ) override;

		/**
		 * Performs a Redo operation.
		 *
		 * \param _swsStatus Receives the text for the status bar.
		 * \return Returns true if the operation succeeded (or there was nothing to redo).
		 **/
		virtual bool													Redo( CSecureWString &_swsStatus ) override;


	protected :
		// == Members.
		/** The emulator. */
		std::shared_ptr<CEmulatorSession>								m_spSession;
		/** The regions in the view. */
		std::vector<MX_SEGMENT>											m_vSegments;
		/** The size of the view. */
		uint64_t														m_ui64Size = 0;
		/** The region shown, or MX_V_STACKED. */
		uint32_t														m_ui32View = MX_V_STACKED;
		/** The session's layout counter when the layout was built. */
		uint64_t														m_ui64Layout = UINT64_MAX;
		/** The address of the last Read(). */
		mutable uint64_t												m_ui64LastAddr = 0;
		/** The bytes of the last Read(). */
		mutable CBuffer													m_bLastData;
		/** Which bytes of the last Read() were supplied. */
		mutable std::vector<uint8_t>									m_vLastAvail;
		/** When the last Read() was made (GetTickCount64()). */
		mutable uint64_t												m_ui64LastTick = 0;
		/** True if m_bLastData can be reused. */
		mutable bool													m_bLastValid = false;
		/** True if a call failed during the last Read(). */
		mutable bool													m_bLastReadFailed = false;
		/** The bytes captured by Copy() for each internal clipboard slot. */
		CCopyCapture													m_ccClipBoards[CCopyPasteManager::TotalClipboards];
		/** The Undo/Redo stack. */
		CProcessUndo													m_puUndo;


		// == Functions.
		/**
		 * Builds the layout from the session's regions.
		 **/
		void															BuildLayout();

		/**
		 * Reads part of one region, reading past unreadable bytes when possible.
		 *
		 * \param _ui32Region The region.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _pui8Avail Receives 1 for each byte read.
		 * \param _ui64Size The number of bytes.
		 * \param _ui32Probes The reads remaining for reading past unreadable bytes.
		 * \param _ui64Deadline The GetTickCount64() time after which no more reads are made past unreadable bytes.
		 * \return Returns false if a call failed.
		 **/
		bool															ReadRegion( uint32_t _ui32Region, uint64_t _ui64Address, uint8_t * _pui8Dst, uint8_t * _pui8Avail, uint64_t _ui64Size, uint32_t &_ui32Probes, uint64_t _ui64Deadline ) const;

		/**
		 * Writes bytes, stopping at the first byte that cannot be written.
		 *
		 * \param _ui64Addr The offset in the view.
		 * \param _pvSrc The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes written from the start.
		 **/
		size_t															WritePrefix( uint64_t _ui64Addr, const void * _pvSrc, size_t _sSize );
	};

}	// namespace mx
